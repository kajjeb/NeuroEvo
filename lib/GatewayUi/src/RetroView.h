#pragma once
// The gateway screen in a retro arcade style, 320x240 landscape (steps 1f and 1h):
// a header, the board and the two fighters of the match on top, and below them
// the standings of up to five players or the playoff bracket. Draws only through
// Canvas, so the whole screen can be checked on the PC. It takes a View (plain
// data the firmware fills) and repaints only the parts that changed.
#include <stdint.h>

#include "Canvas.h"

namespace gwui {

struct Rect {
    int16_t x, y, w, h;   // top-left corner, width, height, in pixels
    bool contains(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

// Screen positions in pixels. "k" in front of a name marks a constant.
namespace layout {
constexpr int kWidth = 320, kHeight = 240;
constexpr int kCell = 44;                       // 3 x 44 = 132 px board
constexpr int kBoardX = 6, kBoardY = 30;        // top-left corner of the board
constexpr int kFighterX = 148;                  // left edge of the two fighters' panel
constexpr Rect kBox = {4, 168, 268, 70};        // standings or bracket
constexpr Rect kNewButton = {276, 172, 40, 30};
constexpr Rect kModeButton = {276, 206, 40, 30};
}  // namespace layout

enum class Button : int8_t { kNone = -1, kNew = 0, kMode = 1 };

constexpr int kRows = 5;        // players in the standings
constexpr int kTree = 16;       // places in the bracket tree (see tttgw::Bracket)
constexpr int kNameLen = 13;    // 12 characters and the end mark

struct Row {
    char name[kNameLen];
    uint16_t points, wins, draws, losses, generation;
    uint8_t rank;       // 0 until the tournament is over
    int8_t seat;        // 0 or 1 = on court (left or right fighter), -1 = not playing
    bool withdrawn;
};

// Everything the screen shows. Value-initialise it (View v{}): unused fields must be zero,
// because two Views are compared byte by byte to find what changed.
struct View {
    enum Screen : uint8_t { kLobby, kDuel, kPrelim, kPlayoff, kChampion };
    Screen screen;
    char title[32];              // top right: "PRELIM ROUND 3/5", "SEMIFINAL", ...
    char status[34];             // second header line
    char version[12];
    // the match on screen
    int8_t board[9];             // +1 X, -1 O, 0 empty
    int8_t lastMove, winLine;    // -1 = none
    char fighter[2][kNameLen];
    int8_t mark[2];              // +1 X, -1 O
    uint16_t score[2];           // match points: win 2, draw 1
    uint16_t game, games;        // games played of the match
    char speed[24];
    // standings (lobby, prelims, champion)
    Row rows[kRows];
    uint8_t nRows;
    char resting[kNameLen];
    // playoffs
    char tree[kTree][8];         // name at each place, "" = empty or not decided
    uint8_t seed[kTree];         // where a player enters: seed number (1 = best), else 0
    uint8_t treeSize;            // 4 or 8 starting places
    uint8_t live;                // place the match in progress feeds, 0 = none
};

class RetroView {
public:
    static Rect cellRect(int cell);
    // Cell under a screen point, or -1.
    static int cellAt(int x, int y);
    static Button buttonAt(int x, int y);

    // Paints what differs from the last call; everything on the first call,
    // after invalidate(), or when the screen or title changes.
    void draw(Canvas& c, const View& v);
    void invalidate() { drawn_ = false; }

private:
    View prev_{};
    bool drawn_ = false;
};

}  // namespace gwui
