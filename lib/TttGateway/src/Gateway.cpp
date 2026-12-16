#include "Gateway.h"

#include <string.h>

#include "Nicknames.h"

namespace tttgw {

using namespace tttlink;

Gateway::Gateway(Radio& radio, Events& events, const Settings& settings, uint16_t firstSeq)
    : radio_(radio), events_(events), settings_(settings), match_("player 1", "player 2"),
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
    if (phase_ == Phase::Idle && slot < 2) match_.setName(slot, n.name);   // so the screen shows the names before a game
    sendAck(slot, s.h.seq, Type::StatusReport, AckCode::Ok, 0, 0);
    events_.statusReceived(slot, n);
}

void Gateway::onMoveReply(int slot, const MoveReply& r) {
    Node& n = nodes_[slot];
    bool inGame = phase_ == Phase::Playing || phase_ == Phase::GameOver;
    AckCode code = AckCode::Ok;
    if (!inGame || (slot != seat_[0] && slot != seat_[1])) {
        code = AckCode::WrongMode;
    } else if (!awaitingMove_ || r.gameId != match_.gameId() || r.ply != match_.ply()) {
        code = AckCode::Stale;   // a late retry for an earlier move or game
    } else if (slot != moverSlot()) {
        // Right game and move number but from the side not on move: a bug in
        // that node. Refused; the game goes on and waits for the mover.
        code = AckCode::IllegalMove;
    } else if (r.reqSeq != n.out.seq()) {
        code = AckCode::Stale;
    }
    if (code != AckCode::Ok) {
        sendAck(slot, r.h.seq, Type::MoveReply, code, uint8_t(match_.status()),
                match_.status() == ttt::kPlaying ? match_.toMove() : 0);
        events_.rejected(slot, code);
        return;
    }

    n.out.answered(r.reqSeq);
    awaitingMove_ = false;
    n.missedInRow = 0;
    int before = match_.lastMove();
    if (match_.play(r.cell) != gwui::Match::kOk) {
        match_.forfeit();   // taken cell: the mover loses (spec: refereeing)
        code = AckCode::IllegalMove;
    }
    bool over = match_.status() != ttt::kPlaying;
    sendAck(slot, r.h.seq, Type::MoveReply, code, uint8_t(match_.status()), over ? 0 : match_.toMove());
    if (code != AckCode::Ok) events_.rejected(slot, code);
    else events_.moved(match_, before);
    if (over) {
        finishGame();
    } else {
        requestPending_ = true;
        nextActionMs_ = now_ + settings_.moveGapMs;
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
    radio_.send(nodes_[slot].mac, buf, n);
}

template <typename T>
void Gateway::post(int slot, const T& msg) {
    Outbox& o = nodes_[slot].out;
    o.cancel();
    o.post(msg);
    if (o.due(now_)) radio_.send(nodes_[slot].mac, o.buf(), o.len());   // first try at once
}

void Gateway::postMoveRequest(int slot) {
    MoveRequest r = {};
    r.gameId = match_.gameId();
    r.ply = uint8_t(match_.ply());
    r.you = match_.markOf(seatOf(slot));
    r.game = uint8_t(match_.status());
    memcpy(r.board, match_.board(), 9);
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
        bool want = slot == seat_[0] || slot == seat_[1];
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
// prelims and won by the other player in the playoffs.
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
        cur_ = p;
        seat_[0] = sa;
        seat_[1] = sb;
        matchGames_ = 0;
        matchTarget_ = games;
        matchPts_[0] = matchPts_[1] = 0;
        events_.matchStarted(stage_ == Stage::Playoff ? 1 : 0, stage_ == Stage::Playoff ? 0 : roundIdx_ + 1, sa, sb, games);
        phase_ = Phase::Starting;
        setModes();
        return;
    }
}

// The current match is over. winnerSlot is the node that won it, or -1 when the match was played
// out and the points decide (the playoffs then pick the higher points, the better seed on a tie).
void Gateway::finishMatch(int winnerSlot) {
    int w = winnerSlot;
    if (stage_ == Stage::Playoff) {
        if (w < 0) w = matchPts_[1] > matchPts_[0] ? seat_[1] : seat_[0];   // seat 0 = the better seed
        bracket_.report(partSeed_[w == seat_[0] ? cur_.a : cur_.b]);
    }
    events_.matchEnded(seat_[0], seat_[1], stage_ == Stage::Playoff ? w : -1);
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

void Gateway::startGame() {
    match_.setName(0, nodes_[seat_[0]].name);
    match_.setName(1, nodes_[seat_[1]].name);
    match_.newGame();
    phase_ = Phase::Playing;
    awaitingMove_ = false;
    requestPending_ = true;
    nextActionMs_ = now_;
    events_.gameStarted(match_);
}

void Gateway::finishGame() {
    awaitingMove_ = requestPending_ = false;
    gamesThisTournament_++;
    matchGames_++;
    ttt::Status st = match_.status();
    for (int seat = 0; seat < 2; seat++) {
        Node& n = nodes_[seat_[seat]];
        n.games++;
        int pts = 0;
        if (st == ttt::kDraw) { n.draws++; pts = 1; }
        else if ((st == ttt::kXWins ? 1 : -1) == match_.markOf(seat)) { n.wins++; pts = 2; }
        else n.losses++;
        n.points += pts;
        matchPts_[seat] += pts;
        if (stage_ == Stage::Prelim) h2h_[seat == 0 ? cur_.a : cur_.b][seat == 0 ? cur_.b : cur_.a] += pts;
    }
    phase_ = Phase::GameOver;
    nextActionMs_ = now_ + settings_.gameGapMs;
    events_.gameEnded(match_);
    if (settings_.fuller)
        for (int seat = 0; seat < 2; seat++) postMoveRequest(seat_[seat]);   // end-of-game notice, final board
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
    awaitingMove_ = requestPending_ = false;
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
        if (n.used && n.out.due(nowMs)) radio_.send(n.mac, n.out.buf(), n.out.len());
    for (int i = 0; i < kMaxPlayers; i++) {   // a wipe order is done when it is answered or out of tries
        if (!wipePosted_[i] || nodes_[i].out.busy()) continue;
        wipePosted_[i] = false;
        events_.wipeAnswered(i, !nodes_[i].out.failed());
    }

    switch (phase_) {
        case Phase::Idle:
            if (settings_.autoTick && (int32_t)(nowMs - nextTickMs_) >= 0) {
                tick_++;
                if (nodeCount() < 2) {
                    nextTickMs_ = nowMs + settings_.tickMs;
                    events_.tournamentSkipped("waiting for two nodes");
                } else {
                    startTournament(nowMs);
                }
            }
            break;
        case Phase::Starting: {
            if (!allIdle()) break;
            // A mode command that ran out of tries: that node is gone for this tournament.
            bool pairLost = false;
            for (int i = 0; i < np_; i++) {
                int slot = part_[i];
                if (posted_[slot] && nodes_[slot].out.failed()) {
                    withdraw(slot);
                    if (slot == seat_[0] || slot == seat_[1]) pairLost = true;
                }
                posted_[slot] = false;
            }
            if (activeCount() < 2) { endTournament(false); break; }
            if (pairLost) {
                int winner = nodes_[seat_[0]].withdrawn ? (nodes_[seat_[1]].withdrawn ? -1 : seat_[1]) : seat_[0];
                finishMatch(winner);
                beginNextMatch();
            } else {
                startGame();
            }
            break;
        }
        case Phase::Playing: {
            Node& mover = nodes_[moverSlot()];
            if (requestPending_ && (int32_t)(nowMs - nextActionMs_) >= 0) {
                requestPending_ = false;
                awaitingMove_ = true;
                postMoveRequest(moverSlot());
            } else if (awaitingMove_ && !mover.out.busy() && mover.out.failed()) {
                mover.missedInRow++;   // no answer after every retry: the mover loses
                mover.missedTotal++;
                match_.forfeit();
                finishGame();
            }
            break;
        }
        case Phase::GameOver: {
            if (!pairIdle() || (int32_t)(nowMs - nextActionMs_) < 0) break;
            bool timeUp = nowMs - tournamentStartMs_ >= settings_.timeLimitMs;
            int silent = -1;
            for (int seat = 0; seat < 2; seat++)
                if (nodes_[seat_[seat]].missedInRow >= settings_.maxMissedInRow) silent = seat_[seat];
            if (silent >= 0) {
                withdraw(silent);
                if (activeCount() < 2) { endTournament(false); break; }
                finishMatch(silent == seat_[0] ? seat_[1] : seat_[0]);
                beginNextMatch();
            } else if (timeUp || stopRequested_) {
                // With two players this ends the tournament as complete (as before step 1h); with more the
                // bracket is unfinished, so no places are given.
                endTournament(np_ == 2);
            } else if (matchGames_ >= matchTarget_) {
                finishMatch(-1);
                beginNextMatch();
            } else {
                startGame();
            }
            break;
        }
        case Phase::Ending:
            if (!allIdle()) break;
            phase_ = Phase::Idle;
            events_.tournamentEnded(tournamentId_, completed_);
            break;
    }
}

}  // namespace tttgw
