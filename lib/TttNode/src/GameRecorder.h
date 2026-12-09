#pragma once
// Follows a real tournament game from the node's side and works out which
// moves the opponent played. Only boards travel over the air (a move request
// on the node's turn, the end-of-game notice at the end), so the opponent's
// move is the one new opponent piece between the board the node left after
// its own move and the next board it is sent. Step e learns from these moves.
// Hardware-free, no allocation.
#include <stdint.h>
#include <string.h>

namespace tttnode {

// One opponent move: the board the opponent saw, and the cell it chose.
struct OpponentMove {
    int8_t before[9];   // +1 X, -1 O, 0 empty (lib/TicTacToe encoding)
    uint8_t cell;       // 0..8, row-major
};

class GameRecorder {
public:
    // Call with every board the gateway sends: each move request (before
    // picking) and the end-of-game notice (gameOver = true). you: +1 X, -1 O.
    // Returns true and fills `move` when the board shows exactly one new
    // opponent piece since the node's last move. A board that does not
    // follow on (a new game, or a message missed) starts the game afresh.
    bool seen(const int8_t* board, int8_t you, bool gameOver, OpponentMove& move) {
        if (!followsOn(board, you)) startGame(board, you);
        bool found = false;
        int newCell = -1, newCount = 0;
        for (int i = 0; i < 9; i++) {
            if (last_[i] != board[i]) {
                newCell = i;
                newCount++;
            }
        }
        if (newCount == 1 && board[newCell] == -you) {
            memcpy(move.before, last_, sizeof last_);
            move.cell = uint8_t(newCell);
            found = true;
        }
        memcpy(last_, board, sizeof last_);
        you_ = you;
        inGame_ = !gameOver;
        return found;
    }

    // Call after the node picked `cell` on `board`, so the next board can be compared.
    void played(const int8_t* board, int cell, int8_t you) {
        memcpy(last_, board, sizeof last_);
        if (cell >= 0 && cell < 9) last_[cell] = you;
        you_ = you;
        inGame_ = true;
    }

private:
    // The board continues the game: same side, every old piece still there,
    // and only opponent pieces added (one, if no message was missed).
    bool followsOn(const int8_t* board, int8_t you) const {
        if (!inGame_ || you != you_) return false;
        for (int i = 0; i < 9; i++) {
            if (last_[i] != 0 && board[i] != last_[i]) return false;
            if (last_[i] == 0 && board[i] == you) return false;
        }
        return true;
    }

    // New game: the opponent can have moved once before the node's first
    // turn (the node plays O), so the "last" board is the empty one when the
    // board has one X on it, and the board itself otherwise (nothing to learn).
    void startGame(const int8_t* board, int8_t you) {
        int pieces = 0;
        for (int i = 0; i < 9; i++) pieces += board[i] != 0;
        if (you == -1 && pieces == 1) memset(last_, 0, sizeof last_);
        else memcpy(last_, board, sizeof last_);
    }

    int8_t last_[9] = {0};
    int8_t you_ = 0;
    bool inGame_ = false;
};

}  // namespace tttnode
