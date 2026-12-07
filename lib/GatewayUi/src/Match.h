#pragma once
// The gateway's referee: one board, two named players who swap sides every
// game, and the running score. The gateway owns the board; nodes only ever
// see copies (see doc/espnow-protocol.md).
#include <stdint.h>

#include <TicTacToe.h>

namespace gwui {

class Match {
public:
    // What play() says about a move: accepted, cell number not 0..8, cell
    // already taken, or the game had already ended.
    enum MoveResult : uint8_t { kOk, kOutOfRange, kOccupied, kGameOver };

    Match(const char* nameA, const char* nameB);

    void setName(int player, const char* name);
    // Clears the board; the previous game's X player becomes O.
    void newGame();
    // Places the mark of the side to move. Scores the game when it ends.
    MoveResult play(int cell);
    // Forfeit = losing without playing it out.
    // Ends the game as a loss for the side to move: an illegal move or no
    // answer from that node (spec: refereeing). Ignored once the game is over.
    void forfeit();

    const int8_t* board() const { return board_; }
    int8_t toMove() const { return toMove_; }          // +1 X, -1 O
    ttt::Status status() const { return status_; }
    int ply() const { return ply_; }                   // pieces on the board (a ply = one move by one side)
    uint16_t gameId() const { return gameId_; }        // counts games, so stale messages can be spotted
    int lastMove() const { return lastMove_; }         // -1 before the first move
    bool forfeited() const { return forfeited_; }      // this game ended by forfeit()
    // Index into kLines of the winning three, or -1.
    int winLine() const;

    // player = 0 or 1 (a seat at the table); mark = +1 X or -1 O (the side
    // played this game). Player 0 is X in even games, so each player opens half the games.
    int8_t markOf(int player) const { return ((gameId_ & 1) == 0) == (player == 0) ? 1 : -1; }
    int playerOf(int8_t mark) const { return markOf(0) == mark ? 0 : 1; }
    const char* name(int player) const { return names_[player]; }
    uint16_t wins(int player) const { return wins_[player]; }
    uint16_t draws() const { return draws_; }
    uint16_t finished() const { return finished_; }   // games completed so far

    static const uint8_t kLines[8][3];

private:
    void score();

    char names_[2][12];
    int8_t board_[9];
    int8_t toMove_;
    ttt::Status status_;
    int ply_;
    int lastMove_;
    bool forfeited_;
    uint16_t gameId_;
    uint16_t wins_[2];
    uint16_t draws_;
    uint16_t finished_;
};

}  // namespace gwui
