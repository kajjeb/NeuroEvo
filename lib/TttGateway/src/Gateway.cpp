#include "Gateway.h"

#include <string.h>

#include "Nicknames.h"

namespace tttgw {

using namespace tttlink;

Gateway::Gateway(Radio& radio, Events& events, const Settings& settings, uint16_t firstSeq)
    : radio_(radio), events_(events), settings_(settings),
      ackSeq_(uint16_t(firstSeq + 0x8000)) {
    // Separate seq ranges per node only to make logs easier to read; the
    // protocol compares seqs per peer.
    for (int i = 0; i < kMaxPlayers; i++) nodes_[i].out = Outbox(uint16_t(firstSeq + i * 0x2000));
    nextTickMs_ = settings_.tickMs;
}

int Gateway::slotOf(const Mac& mac) const {
    for (int i = 0; i < kMaxPlayers; i++)
        if (nodes_[i].used && nodes_[i].mac == mac) return i;
    return -1;
}

// ---------------------------------------------------------------------------
// Receiving

void Gateway::onReceive(const Mac& from, const uint8_t* buf, size_t len, uint32_t nowMs) {
    now_ = nowMs;
    Header h;
    if (!peekHeader(buf, len, h)) return;   // foreign traffic or another protocol version
    int slot = slotOf(from);
    if (slot >= 0) nodes_[slot].lastSeenMs = nowMs;

    if (h.type == uint8_t(Type::Ack)) {
        Ack a;
        if (slot >= 0 && decode(buf, len, a)) nodes_[slot].out.answered(a.ackSeq);
        return;
    }
    if (slot >= 0 && nodes_[slot].in.isRepeat(h.seq)) {   // our answer was lost: same answer again
        traffic_.sends++;
        traffic_.retries++;
        radio_.send(from, nodes_[slot].in.answer(), nodes_[slot].in.answerLen());
        return;
    }
    StatusReport s;
    MoveReply r;
    if (decode(buf, len, s)) {
        if (slot < 0) {   // discovery: a node's boot broadcast
            int limit = settings_.maxPlayers < kMaxPlayers ? settings_.maxPlayers : kMaxPlayers;
            slot = -1;
            for (int i = 0; i < limit; i++)
                if (!nodes_[i].used) { slot = i; break; }
            if (slot < 0) {
                events_.nodeRefused(from);
                return;
            }
            Node& n = nodes_[slot];
            n.used = true;
            n.mac = from;
            n.lastSeenMs = nowMs;
            radio_.addPeer(from);
            setName(n, s);
            events_.nodeJoined(slot, n);
        }
        onStatus(slot, s);
    } else if (slot >= 0 && decode(buf, len, r)) {
        onMoveReply(slot, r);
    }
}

// A known board shows under its nickname; any other board under the name it sends.
void Gateway::setName(Node& n, const StatusReport& s) {
    const char* nick = nicknameFor(n.mac);
    if (nick) {
        strncpy(n.name, nick, sizeof n.name - 1);
        n.name[sizeof n.name - 1] = 0;
    } else {
        memcpy(n.name, s.name, sizeof s.name);
        n.name[sizeof s.name] = 0;
    }
}

void Gateway::onStatus(int slot, const StatusReport& s) {
    Node& n = nodes_[slot];
    n.last = s;
    setName(n, s);
    if (phase_ == Phase::Idle && slot < 2) lane_[0].match.setName(slot, n.name);   // so the screen shows the names before a game
    sendAck(slot, s.h.seq, Type::StatusReport, AckCode::Ok, 0, 0);
    events_.statusReceived(slot, n);
}

int Gateway::laneOfSlot(int slot) const {
    for (int l = 0; l < lanes_; l++)
        if (lane_[l].phase != Phase::Idle && (slot == lane_[l].seat[0] || slot == lane_[l].seat[1])) return l;
    return -1;
}

void Gateway::onMoveReply(int slot, const MoveReply& r) {
    Node& n = nodes_[slot];
    int l = laneOfSlot(slot);
    AckCode code = AckCode::Ok;
    if (l < 0 || !(lane_[l].phase == Phase::Playing || lane_[l].phase == Phase::GameOver)) {
        code = AckCode::WrongMode;
        l = l < 0 ? 0 : l;
    } else if (!lane_[l].awaitingMove || r.gameId != lane_[l].match.gameId() || r.ply != lane_[l].match.ply()) {
        code = AckCode::Stale;   // a late retry for an earlier move or game
    } else if (slot != moverSlot(l)) {
        // Right game and move number but from the side not on move: a bug in
        // that node. Refused; the game goes on and waits for the mover.
        code = AckCode::IllegalMove;
    } else if (r.reqSeq != n.out.seq()) {
        code = AckCode::Stale;
    }
    Lane& ln = lane_[l];
    if (code != AckCode::Ok) {
        traffic_.rejected++;
        sendAck(slot, r.h.seq, Type::MoveReply, code, uint8_t(ln.match.status()),
                ln.match.status() == ttt::kPlaying ? ln.match.toMove() : 0);
        events_.rejected(slot, code);
        return;
    }

    n.out.answered(r.reqSeq);
    ln.awaitingMove = false;
    n.missedInRow = 0;
    int before = ln.match.lastMove();
    if (ln.match.play(r.cell) != gwui::Match::kOk) {
        ln.match.forfeit();   // taken cell: the mover loses (spec: refereeing)
        code = AckCode::IllegalMove;
    }
    bool over = ln.match.status() != ttt::kPlaying;
    sendAck(slot, r.h.seq, Type::MoveReply, code, uint8_t(ln.match.status()), over ? 0 : ln.match.toMove());
    if (code != AckCode::Ok) { traffic_.rejected++; events_.rejected(slot, code); }
    else events_.moved(ln.match, before);
    if (over) {
        finishGame(l);
    } else {
        ln.requestPending = true;
        ln.nextActionMs = now_ + settings_.moveGapMs;
    }
}

// ---------------------------------------------------------------------------
// Sending

void Gateway::sendAck(int slot, uint16_t seq, Type type, AckCode code, uint8_t game, int8_t nextTurn) {
    Ack a = {};
    a.ackSeq = seq;
    a.ackType = uint8_t(type);
    a.code = uint8_t(code);
    a.game = game;
    a.nextTurn = nextTurn;
    uint8_t buf[sizeof(Ack)];
    size_t n = encode(a, ackSeq_++, buf, sizeof buf);
    nodes_[slot].in.remember(seq, buf, n);
    traffic_.sends++;
    radio_.send(nodes_[slot].mac, buf, n);
}

template <typename T>
void Gateway::post(int slot, const T& msg) {
    Outbox& o = nodes_[slot].out;
    o.cancel();
    o.post(msg);
    if (o.due(now_)) { traffic_.sends++; radio_.send(nodes_[slot].mac, o.buf(), o.len()); }   // first try at once
}

void Gateway::postMoveRequest(int slot, int lane) {
    const Lane& ln = lane_[lane];
    MoveRequest r = {};
    r.gameId = ln.match.gameId();
    r.ply = uint8_t(ln.match.ply());
    r.you = ln.match.markOf(seatOf(lane, slot));
    r.game = uint8_t(ln.match.status());
    memcpy(r.board, ln.match.board(), 9);
    traffic_.moveRequests++;
    post(slot, r);
}

// ---------------------------------------------------------------------------
// Step 1h: schedule, matches, withdrawals

bool Gateway::allIdle() const {
    for (int i = 0; i < np_; i++)
        if (nodes_[part_[i]].out.busy()) return false;
    return true;
}

int Gateway::activeCount() const {
    int c = 0;
    for (int i = 0; i < np_; i++) c += !nodes_[part_[i]].withdrawn;
    return c;
}

void Gateway::withdraw(int slot) {
    Node& n = nodes_[slot];
    if (n.withdrawn) return;
    n.withdrawn = true;
    inPlay_[slot] = false;
    events_.nodeWithdrawn(slot);
}

int Gateway::wipeNodes(uint32_t nowMs) {
    now_ = nowMs;
    if (phase_ != Phase::Idle) return -1;
    int sent = 0;
    for (int i = 0; i < kMaxPlayers; i++) {
        if (!nodes_[i].used || nodes_[i].out.busy()) continue;
        ModeCommand m = {};
        m.mode = kModeWipe;
        m.tournamentId = kWipeKey;
        m.tick = tick_;
        post(i, m);
        wipePosted_[i] = true;
        inPlay_[i] = false;
        sent++;
    }
    return sent;
}

// Sends the mode commands a new match needs: the two players play, everyone else trains.
// Only nodes whose mode changes get a packet.
void Gateway::setModes() {
    for (int i = 0; i < kMaxPlayers; i++) posted_[i] = false;
    for (int i = 0; i < np_; i++) {
        int slot = part_[i];
        if (nodes_[slot].withdrawn) continue;
        bool want = false;
        for (int l = 0; l < lanes_; l++) want = want || slot == lane_[l].seat[0] || slot == lane_[l].seat[1];
        if (want == inPlay_[slot]) continue;
        ModeCommand m = {};
        m.mode = uint8_t(want ? Mode::Play : Mode::Train);
        m.tournamentId = tournamentId_;
        m.tick = tick_;
        post(slot, m);
        posted_[slot] = true;
        inPlay_[slot] = want;
    }
}

// Is participant i ranked above j after the prelims? Points, then points in the games between
// the tied players, then wins, then fewer games lost by silence, then the younger network
// (fewer generations: the underdog), then the join order, so the answer never changes.
bool Gateway::better(int i, int j) const {
    const Node& a = nodes_[part_[i]];
    const Node& b = nodes_[part_[j]];
    if (a.points != b.points) return a.points > b.points;
    int mini[2] = {0, 0};
    for (int k = 0; k < np_; k++) {
        if (nodes_[part_[k]].points != a.points) continue;
        if (k != i) mini[0] += h2h_[i][k];
        if (k != j) mini[1] += h2h_[j][k];
    }
    if (mini[0] != mini[1]) return mini[0] > mini[1];
    if (a.wins != b.wins) return a.wins > b.wins;
    if (a.missedTotal != b.missedTotal) return a.missedTotal < b.missedTotal;
    if (a.last.generation != b.last.generation) return a.last.generation < b.last.generation;
    return i < j;
}

void Gateway::startPlayoffs() {
    int order[kMaxPlayers], n = 0;
    for (int i = 0; i < np_; i++) {
        partSeed_[i] = -1;
        if (!nodes_[part_[i]].withdrawn) order[n++] = i;
    }
    for (int x = 1; x < n; x++)   // insertion sort, best first
        for (int y = x; y > 0 && better(order[y], order[y - 1]); y--) { int t = order[y]; order[y] = order[y - 1]; order[y - 1] = t; }
    for (int s = 0; s < n; s++) { seedPart_[s] = order[s]; partSeed_[order[s]] = s; }
    stage_ = Stage::Playoff;
    bracket_.start(n);
}

// The next match to play, or false when the tournament has no more. Prelims first, round by round.
bool Gateway::pickMatch(Pair& p, uint16_t& games) {
    if (stage_ == Stage::Prelim) {
        for (;;) {
            pairIdx_++;
            if (pairIdx_ >= round_.count) {
                roundIdx_++;
                pairIdx_ = -1;
                if (roundIdx_ >= roundCount(np_)) break;   // prelims over
                round_ = roundOf(np_, roundIdx_);
                continue;
            }
            p = round_.pairs[pairIdx_];
            games = np_ == 2 ? settings_.games : settings_.gamesPerMatch;
            return true;
        }
        if (np_ < 3 || !settings_.playoffs || activeCount() < 2) return false;
        startPlayoffs();
    }
    Pair sp;
    if (!bracket_.next(sp)) return false;
    p = {uint8_t(seedPart_[sp.a]), uint8_t(seedPart_[sp.b])};   // a = the better seed
    games = settings_.gamesPerPlayoffMatch;
    return true;
}

// Sets up the next match (or ends the tournament). A match with a withdrawn player is skipped in the
// prelims and won by the other player in the playoffs. With parallelMatches, a prelim round with two
// pairs puts both on their own lane and starts them together.
void Gateway::beginNextMatch() {
    for (;;) {
        Pair p;
        uint16_t games;
        if (activeCount() < 2) { endTournament(false); return; }
        if (!pickMatch(p, games)) { endTournament(true); return; }
        int sa = part_[p.a], sb = part_[p.b];
        bool wa = nodes_[sa].withdrawn, wb = nodes_[sb].withdrawn;
        if (wa || wb) {
            if (stage_ == Stage::Playoff) {
                int winner = wa && wb ? p.a : wa ? p.b : p.a;
                bracket_.report(partSeed_[winner]);
            }
            continue;
        }
        lanes_ = 1;
        lane_[1].phase = Phase::Idle;
        auto set = [&](int l, Pair q, uint16_t g) {
            Lane& ln = lane_[l];
            ln.cur = q;
            ln.seat[0] = part_[q.a];
            ln.seat[1] = part_[q.b];
            ln.matchGames = 0;
            ln.matchTarget = g;
            ln.matchPts[0] = ln.matchPts[1] = 0;
            ln.awaitingMove = ln.requestPending = false;
            ln.phase = Phase::Starting;
            events_.matchStarted(stage_ == Stage::Playoff ? 1 : 0, stage_ == Stage::Playoff ? 0 : roundIdx_ + 1,
                                 ln.seat[0], ln.seat[1], g);
        };
        set(0, p, games);
        // The second pair of the same prelim round, if both of its players are still in.
        if (settings_.parallelMatches && stage_ == Stage::Prelim && np_ > 2 && pairIdx_ + 1 < round_.count) {
            Pair q = round_.pairs[pairIdx_ + 1];
            if (!nodes_[part_[q.a]].withdrawn && !nodes_[part_[q.b]].withdrawn) {
                pairIdx_++;
                lanes_ = 2;
                set(1, q, games);
                traffic_.parallelRounds++;
            }
        }
        if (lanes_ > traffic_.maxGamesAtOnce) traffic_.maxGamesAtOnce = uint8_t(lanes_);
        phase_ = Phase::Starting;
        setModes();
        return;
    }
}

// The match on a lane is over. winnerSlot is the node that won it, or -1 when the match was played
// out and the points decide (the playoffs then pick the higher points, the better seed on a tie).
void Gateway::finishMatch(int l, int winnerSlot) {
    Lane& ln = lane_[l];
    int w = winnerSlot;
    if (stage_ == Stage::Playoff) {
        if (w < 0) w = ln.matchPts[1] > ln.matchPts[0] ? ln.seat[1] : ln.seat[0];   // seat 0 = the better seed
        bracket_.report(partSeed_[w == ln.seat[0] ? ln.cur.a : ln.cur.b]);
    }
    events_.matchEnded(ln.seat[0], ln.seat[1], stage_ == Stage::Playoff ? w : -1);
}

// A lane's match is finished. One lane: the next match starts at once, as before. Two lanes: this
// lane waits (its nodes train again only when the round is over); when both are done the next round starts.
void Gateway::laneMatchOver(int l, int winnerSlot) {
    finishMatch(l, winnerSlot);
    lane_[l].phase = Phase::Idle;
    for (int k = 0; k < lanes_; k++)
        if (lane_[k].phase != Phase::Idle) return;
    beginNextMatch();
}

// ---------------------------------------------------------------------------
// Tournament flow

bool Gateway::startTournament(uint32_t nowMs) {
    now_ = nowMs;
    if (phase_ != Phase::Idle || nodeCount() < 2) return false;
    for (bool w : wipePosted_)
        if (w) return false;   // a wipe order is still being answered: its packet must not be replaced
    nextTickMs_ = nowMs + settings_.tickMs;
    tournamentId_++;
    gamesThisTournament_ = 0;
    np_ = 0;
    for (int i = 0; i < kMaxPlayers; i++) {
        Node& n = nodes_[i];
        n.games = n.wins = n.draws = n.losses = 0;
        n.points = n.missedTotal = 0;
        n.rank = 0;
        n.missedInRow = 0;
        n.withdrawn = false;
        inPlay_[i] = false;
        if (n.used) part_[np_++] = i;
        for (int j = 0; j < kMaxPlayers; j++) h2h_[i][j] = 0;
    }
    traffic_ = Traffic();
    lanes_ = 1;
    lane_[0].phase = lane_[1].phase = Phase::Idle;
    stage_ = Stage::Prelim;
    roundIdx_ = 0;
    pairIdx_ = -1;
    round_ = roundOf(np_, 0);
    stopRequested_ = false;
    tournamentStartMs_ = nowMs;
    events_.tournamentStarted(tournamentId_);
    if (np_ > 2) events_.powerModeStarted(np_);
    beginNextMatch();
    return true;
}

void Gateway::startGame(int l) {
    Lane& ln = lane_[l];
    ln.match.setName(0, nodes_[ln.seat[0]].name);
    ln.match.setName(1, nodes_[ln.seat[1]].name);
    ln.match.newGame();
    ln.phase = Phase::Playing;
    ln.awaitingMove = false;
    ln.requestPending = true;
    ln.nextActionMs = now_;
    events_.gameStarted(ln.match);
}

void Gateway::finishGame(int l) {
    Lane& ln = lane_[l];
    ln.awaitingMove = ln.requestPending = false;
    gamesThisTournament_++;
    ln.matchGames++;
    traffic_.games++;
    if (traffic_.games == 1) traffic_.firstMs = now_;
    traffic_.lastMs = now_;
    ttt::Status st = ln.match.status();
    for (int seat = 0; seat < 2; seat++) {
        Node& n = nodes_[ln.seat[seat]];
        n.games++;
        int pts = 0;
        if (st == ttt::kDraw) { n.draws++; pts = 1; }
        else if ((st == ttt::kXWins ? 1 : -1) == ln.match.markOf(seat)) { n.wins++; pts = 2; }
        else n.losses++;
        n.points += pts;
        ln.matchPts[seat] += pts;
        if (stage_ == Stage::Prelim) h2h_[seat == 0 ? ln.cur.a : ln.cur.b][seat == 0 ? ln.cur.b : ln.cur.a] += pts;
    }
    ln.phase = Phase::GameOver;
    ln.nextActionMs = now_ + settings_.gameGapMs;
    events_.gameEnded(ln.match);
    if (settings_.fuller)
        for (int seat = 0; seat < 2; seat++) postMoveRequest(ln.seat[seat], l);   // end-of-game notice, final board
}

// Final places once a tournament has run to its end: with two players by wins (a tie shares rank 1,
// as before step 1h); otherwise the champion first, then the bracket round each player went out in,
// then the prelim seed; withdrawn players last.
void Gateway::placeAll() {
    if (np_ == 2) {
        Node& a = nodes_[part_[0]];
        Node& b = nodes_[part_[1]];
        a.rank = a.wins >= b.wins ? 1 : 2;
        b.rank = b.wins >= a.wins ? 1 : 2;
        return;
    }
    int order[kMaxPlayers], n = 0;
    for (int i = 0; i < np_; i++) order[n++] = i;
    auto score = [&](int i) {   // bigger = better
        if (stage_ != Stage::Playoff) return 0;   // prelims only: the prelim ranking is the result
        if (nodes_[part_[i]].withdrawn || partSeed_[i] < 0) return -1;
        int s = partSeed_[i];
        return s == bracket_.champion() ? 100 : bracket_.lostInRound(s);
    };
    auto above = [&](int i, int j) {
        int x = score(i), y = score(j);
        if (x != y) return x > y;
        return better(i, j);
    };
    for (int x = 1; x < n; x++)
        for (int y = x; y > 0 && above(order[y], order[y - 1]); y--) { int t = order[y]; order[y] = order[y - 1]; order[y - 1] = t; }
    for (int k = 0; k < n; k++) nodes_[part_[order[k]]].rank = uint8_t(k + 1);
}

void Gateway::endTournament(bool completed) {
    for (Lane& ln : lane_) { ln.awaitingMove = ln.requestPending = false; ln.phase = Phase::Idle; }
    completed_ = completed;
    if (completed) placeAll();
    for (int i = 0; i < kMaxPlayers; i++) posted_[i] = false;
    for (int i = 0; i < np_; i++) {
        int slot = part_[i];
        const Node& n = nodes_[slot];
        ModeCommand m = {};
        m.mode = uint8_t(Mode::Train);
        m.tournamentId = tournamentId_;
        m.tick = tick_;
        if (settings_.fuller && completed) {
            m.hasSummary = 1;
            m.games = n.games;
            m.wins = n.wins;
            m.draws = n.draws;
            m.losses = n.losses;
            m.rank = n.rank;
        }
        post(slot, m);
        inPlay_[slot] = false;
    }
    phase_ = Phase::Ending;
}

// The tournament cycle, one step per call. "(int32_t)(nowMs - nextMs) >= 0"
// means "the time has come"; written this way it stays right when millis()
// wraps back to 0 after about 49 days.
void Gateway::poll(uint32_t nowMs) {
    now_ = nowMs;
    for (Node& n : nodes_)
        if (n.used && n.out.due(nowMs)) {
            traffic_.sends++;
            traffic_.retries++;
            radio_.send(n.mac, n.out.buf(), n.out.len());
        }
    for (int i = 0; i < kMaxPlayers; i++) {   // a wipe order is done when it is answered or out of tries
        if (!wipePosted_[i] || nodes_[i].out.busy()) continue;
        wipePosted_[i] = false;
        events_.wipeAnswered(i, !nodes_[i].out.failed());
    }

    if (phase_ == Phase::Idle) {
        if (settings_.autoTick && (int32_t)(nowMs - nextTickMs_) >= 0) {
            tick_++;
            if (nodeCount() < 2) {
                nextTickMs_ = nowMs + settings_.tickMs;
                events_.tournamentSkipped("waiting for two nodes");
            } else {
                startTournament(nowMs);
            }
        }
        return;
    }
    if (phase_ == Phase::Ending) {
        if (!allIdle()) return;
        phase_ = Phase::Idle;
        events_.tournamentEnded(tournamentId_, completed_);
        return;
    }

    // Matches are on. Every lane starts together: the round's mode commands must all be answered first.
    if (lane_[0].phase == Phase::Starting) {
        if (!allIdle()) return;
        // A mode command that ran out of tries: that node is gone for this tournament.
        bool lost[2] = {false, false};
        for (int i = 0; i < np_; i++) {
            int slot = part_[i];
            if (posted_[slot] && nodes_[slot].out.failed()) {
                withdraw(slot);
                for (int l = 0; l < lanes_; l++)
                    if (slot == lane_[l].seat[0] || slot == lane_[l].seat[1]) lost[l] = true;
            }
            posted_[slot] = false;
        }
        if (activeCount() < 2) { endTournament(false); return; }
        bool any = false;
        for (int l = 0; l < lanes_; l++) {
            if (lost[l]) {
                Lane& ln = lane_[l];
                int winner = nodes_[ln.seat[0]].withdrawn ? (nodes_[ln.seat[1]].withdrawn ? -1 : ln.seat[1]) : ln.seat[0];
                finishMatch(l, winner);
                ln.phase = Phase::Idle;
            } else {
                startGame(l);
                any = true;
            }
        }
        if (!any) beginNextMatch();   // every lane lost a player: on to the next round
        if (phase_ != Phase::Ending) phase_ = lane_[0].phase != Phase::Idle ? lane_[0].phase : Phase::Playing;
        return;
    }

    for (int l = 0; l < lanes_; l++) {
        Lane& ln = lane_[l];
        if (ln.phase == Phase::Playing) {
            Node& mover = nodes_[moverSlot(l)];
            if (ln.requestPending && (int32_t)(nowMs - ln.nextActionMs) >= 0) {
                ln.requestPending = false;
                ln.awaitingMove = true;
                postMoveRequest(moverSlot(l), l);
            } else if (ln.awaitingMove && !mover.out.busy() && mover.out.failed()) {
                mover.missedInRow++;   // no answer after every retry: the mover loses
                mover.missedTotal++;
                traffic_.forfeits++;
                ln.match.forfeit();
                finishGame(l);
            }
        } else if (ln.phase == Phase::GameOver) {
            if (!pairIdle(l) || (int32_t)(nowMs - ln.nextActionMs) < 0) continue;
            bool timeUp = nowMs - tournamentStartMs_ >= settings_.timeLimitMs;
            int silent = -1;
            for (int seat = 0; seat < 2; seat++)
                if (nodes_[ln.seat[seat]].missedInRow >= settings_.maxMissedInRow) silent = ln.seat[seat];
            if (silent >= 0) {
                withdraw(silent);
                if (activeCount() < 2) { endTournament(false); break; }
                laneMatchOver(l, silent == ln.seat[0] ? ln.seat[1] : ln.seat[0]);
            } else if (timeUp || stopRequested_) {
                // With two players this ends the tournament as complete (as before step 1h); with more the
                // bracket is unfinished, so no places are given. With two lanes the other lane's game is cut off.
                endTournament(np_ == 2);
            } else if (ln.matchGames >= ln.matchTarget) {
                laneMatchOver(l, -1);
            } else {
                startGame(l);
            }
            if (phase_ == Phase::Ending || lane_[0].phase == Phase::Starting) break;   // the lanes were reset: stop for this poll
        }
    }
    if (phase_ != Phase::Ending && phase_ != Phase::Idle)
        phase_ = lane_[0].phase != Phase::Idle ? lane_[0].phase : Phase::Playing;
}

}  // namespace tttgw
