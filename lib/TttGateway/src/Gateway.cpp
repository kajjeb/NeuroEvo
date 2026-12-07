#include "Gateway.h"

#include <string.h>

namespace tttgw {

using namespace tttlink;

Gateway::Gateway(Radio& radio, Events& events, const Settings& settings, uint16_t firstSeq)
    : radio_(radio), events_(events), settings_(settings), match_("player 1", "player 2"),
      ackSeq_(uint16_t(firstSeq + 0x8000)) {
    // Separate seq ranges per node only to make logs easier to read; the
    // protocol compares seqs per peer.
    nodes_[0].out = Outbox(firstSeq);
    nodes_[1].out = Outbox(uint16_t(firstSeq + 0x4000));
    nextTickMs_ = settings_.tickMs;
}

int Gateway::slotOf(const Mac& mac) const {
    for (int i = 0; i < 2; i++)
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
            slot = !nodes_[0].used ? 0 : !nodes_[1].used ? 1 : -1;
            if (slot < 0) {
                events_.nodeRefused(from);
                return;
            }
            Node& n = nodes_[slot];
            n.used = true;
            n.mac = from;
            n.lastSeenMs = nowMs;
            radio_.addPeer(from);
            memcpy(n.name, s.name, sizeof s.name);
            n.name[sizeof s.name] = 0;
            events_.nodeJoined(slot, n);
        }
        onStatus(slot, s);
    } else if (slot >= 0 && decode(buf, len, r)) {
        onMoveReply(slot, r);
    }
}

void Gateway::onStatus(int slot, const StatusReport& s) {
    Node& n = nodes_[slot];
    n.last = s;
    memcpy(n.name, s.name, sizeof s.name);
    n.name[sizeof s.name] = 0;
    match_.setName(slot, n.name);
    sendAck(slot, s.h.seq, Type::StatusReport, AckCode::Ok, 0, 0);
    events_.statusReceived(slot, n);
}

void Gateway::onMoveReply(int slot, const MoveReply& r) {
    Node& n = nodes_[slot];
    bool inGame = phase_ == Phase::Playing || phase_ == Phase::GameOver;
    AckCode code = AckCode::Ok;
    if (!inGame) {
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
    r.you = match_.markOf(slot);
    r.game = uint8_t(match_.status());
    memcpy(r.board, match_.board(), 9);
    post(slot, r);
}

void Gateway::postMode(Mode mode, bool withSummary) {
    for (int i = 0; i < 2; i++) {
        const Node& n = nodes_[i];
        ModeCommand m = {};
        m.mode = uint8_t(mode);
        m.tournamentId = tournamentId_;
        m.tick = tick_;
        if (withSummary) {
            m.hasSummary = 1;
            m.games = n.games;
            m.wins = n.wins;
            m.draws = n.draws;
            m.losses = n.losses;
            m.rank = n.rank;
        }
        post(i, m);
    }
}

// ---------------------------------------------------------------------------
// Tournament flow

bool Gateway::startTournament(uint32_t nowMs) {
    now_ = nowMs;
    if (phase_ != Phase::Idle || nodeCount() < 2) return false;
    nextTickMs_ = nowMs + settings_.tickMs;
    tournamentId_++;
    gamesThisTournament_ = 0;
    for (Node& n : nodes_) {
        n.games = n.wins = n.draws = n.losses = 0;
        n.rank = 0;
        n.missedInRow = 0;
    }
    stopRequested_ = false;
    tournamentStartMs_ = nowMs;
    phase_ = Phase::Starting;
    events_.tournamentStarted(tournamentId_);
    postMode(Mode::Play, false);
    return true;
}

void Gateway::startGame() {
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
    ttt::Status st = match_.status();
    for (int i = 0; i < 2; i++) {
        Node& n = nodes_[i];
        n.games++;
        if (st == ttt::kDraw) n.draws++;
        else if ((st == ttt::kXWins ? 1 : -1) == match_.markOf(i)) n.wins++;
        else n.losses++;
    }
    phase_ = Phase::GameOver;
    nextActionMs_ = now_ + settings_.gameGapMs;
    events_.gameEnded(match_);
    if (settings_.fuller)
        for (int i = 0; i < 2; i++) postMoveRequest(i);   // end-of-game notice, final board
}

void Gateway::rankNodes() {
    // Both play every game, so the best win percentage is the most wins. A tie shares rank 1.
    nodes_[0].rank = nodes_[0].wins >= nodes_[1].wins ? 1 : 2;
    nodes_[1].rank = nodes_[1].wins >= nodes_[0].wins ? 1 : 2;
}

void Gateway::endTournament(bool completed) {
    awaitingMove_ = requestPending_ = false;
    completed_ = completed;
    if (completed) rankNodes();
    phase_ = Phase::Ending;
    postMode(Mode::Train, settings_.fuller && completed);
}

// The tournament cycle, one step per call. "(int32_t)(nowMs - nextMs) >= 0"
// means "the time has come"; written this way it stays right when millis()
// wraps back to 0 after about 49 days.
void Gateway::poll(uint32_t nowMs) {
    now_ = nowMs;
    for (Node& n : nodes_)
        if (n.used && n.out.due(nowMs)) radio_.send(n.mac, n.out.buf(), n.out.len());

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
        case Phase::Starting:
            if (!bothIdle()) break;
            if (nodes_[0].out.failed() || nodes_[1].out.failed()) endTournament(false);   // a node is gone
            else startGame();
            break;
        case Phase::Playing: {
            Node& mover = nodes_[moverSlot()];
            if (requestPending_ && (int32_t)(nowMs - nextActionMs_) >= 0) {
                requestPending_ = false;
                awaitingMove_ = true;
                postMoveRequest(moverSlot());
            } else if (awaitingMove_ && !mover.out.busy() && mover.out.failed()) {
                mover.missedInRow++;   // no answer after every retry: the mover loses
                match_.forfeit();
                finishGame();
            }
            break;
        }
        case Phase::GameOver: {
            if (!bothIdle() || (int32_t)(nowMs - nextActionMs_) < 0) break;
            bool silent = nodes_[0].missedInRow >= settings_.maxMissedInRow ||
                          nodes_[1].missedInRow >= settings_.maxMissedInRow;
            bool done = gamesThisTournament_ >= settings_.games || nowMs - tournamentStartMs_ >= settings_.timeLimitMs;
            if (silent) endTournament(false);
            else if (done || stopRequested_) endTournament(true);
            else startGame();
            break;
        }
        case Phase::Ending:
            if (!bothIdle()) break;
            phase_ = Phase::Idle;
            events_.tournamentEnded(tournamentId_, completed_);
            break;
    }
}

}  // namespace tttgw
