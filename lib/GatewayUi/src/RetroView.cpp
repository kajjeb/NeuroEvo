#include "RetroView.h"

#include <stdio.h>
#include <string.h>

#include "Match.h"

namespace gwui {

using namespace layout;

namespace {

const uint16_t kSeatColor[2] = {color::kGreen, color::kMagenta};

void textRight(Canvas& c, int right, int y, int size, uint16_t col, const char* s) {
    c.drawText(right - (int)strlen(s) * 6 * size, y, size, col, s);
}
void textCentre(Canvas& c, int mid, int y, int size, uint16_t col, const char* s) {
    c.drawText(mid - (int)strlen(s) * 3 * size, y, size, col, s);
}
// Text with a drop shadow, the arcade title look.
void shadowText(Canvas& c, int x, int y, int size, uint16_t col, uint16_t shadow, const char* s) {
    c.drawText(x + size / 2 + 1, y + size / 2 + 1, size, shadow, s);
    c.drawText(x, y, size, col, s);
}
// An 8-bit window: a two pixel border with the corners cut out.
void window(Canvas& c, const Rect& r, uint16_t col) {
    c.fillRect(r.x + 2, r.y, r.w - 4, 2, col);
    c.fillRect(r.x + 2, r.y + r.h - 2, r.w - 4, 2, col);
    c.fillRect(r.x, r.y + 2, 2, r.h - 4, col);
    c.fillRect(r.x + r.w - 2, r.y + 2, 2, r.h - 4, col);
}
// A picture of square "pixels" u wide; '#' is lit.
void sprite(Canvas& c, int x, int y, const char* const* rows, int n, int u, uint16_t col) {
    for (int j = 0; j < n; j++)
        for (int i = 0; rows[j][i]; i++)
            if (rows[j][i] == '#') c.fillRect(x + i * u, y + j * u, u - 1, u - 1, col);
}

void drawHeader(Canvas& c, const View& v) {
    c.fillRect(0, 0, kWidth, 22, color::kBlack);
    c.fillRect(0, 22, kWidth, 2, color::kOrange);
    c.drawText(6, 4, 1, color::kYellow, v.nRows > 2 ? "TOURNAMENT OF POWER" : "TIC-TAC-TOE ARENA");
    textRight(c, kWidth - 6, 4, 1, color::kCyan, v.title);
    c.drawText(6, 13, 1, color::kDim, v.status);
    textRight(c, kWidth - 6, 13, 1, color::kDim, v.version);
}

void drawCell(Canvas& c, const View& v, int cell) {
    static const char* const kX[5] = {"#...#", ".#.#.", "..#..", ".#.#.", "#...#"};
    static const char* const kO[5] = {".###.", "#...#", "#...#", "#...#", ".###."};
    Rect r = RetroView::cellRect(cell);
    c.fillRect(r.x + 1, r.y + 1, r.w - 2, r.h - 2, color::kBack);   // inside the grid lines
    bool win = false;
    if (v.winLine >= 0)
        for (int i = 0; i < 3; i++) win = win || Match::kLines[v.winLine][i] == cell;
    if (v.board[cell] > 0) sprite(c, r.x + 7, r.y + 7, kX, 5, 6, win ? color::kYellow : color::kGreen);
    else if (v.board[cell] < 0) sprite(c, r.x + 7, r.y + 7, kO, 5, 6, win ? color::kYellow : color::kMagenta);
    if (cell == v.lastMove) c.drawRect(r.x + 3, r.y + 3, r.w - 6, r.h - 6, color::kYellow);
}

void drawGrid(Canvas& c) {
    const int size = 3 * kCell;
    window(c, {kBoardX - 3, kBoardY - 3, size + 6, size + 6}, color::kBlue);
    for (int k = 1; k < 3; k++) {
        c.fillRect(kBoardX + k * kCell - 1, kBoardY, 2, size, color::kBlue);
        c.fillRect(kBoardX, kBoardY + k * kCell - 1, size, 2, color::kBlue);
    }
}

// One fighter: name, mark, a health-bar of blocks filling with match points, and the number.
void drawFighter(Canvas& c, const View& v, int seat) {
    int y = seat ? 82 : 28;
    uint16_t col = kSeatColor[seat];
    c.fillRect(kFighterX, y, kWidth - kFighterX, 33, color::kBack);
    shadowText(c, kFighterX, y + 2, 2, col, color::kBlack, v.fighter[seat]);
    textRight(c, kWidth - 4, y + 2, 2, col, v.mark[seat] > 0 ? "X" : "O");
    const int w = 128, blocks = (w - 4) / 5;
    c.drawRect(kFighterX, y + 21, w, 10, color::kWhite);
    uint32_t most = 2u * v.games;   // every game won
    int on = most ? (int)((uint32_t)v.score[seat] * blocks / most) : 0;
    for (int k = 0; k < on && k < blocks; k++) c.fillRect(kFighterX + 2 + k * 5, y + 23, 4, 6, col);
    char buf[8];
    snprintf(buf, sizeof buf, "%u", (unsigned)v.score[seat]);
    textRight(c, kWidth - 4, y + 20, 2, color::kWhite, buf);
}

void drawProgress(Canvas& c, const View& v) {
    const int w = kWidth - kFighterX - 4;
    c.fillRect(kFighterX, 119, w, 36, color::kBack);
    char buf[24];
    snprintf(buf, sizeof buf, "GAME %u/%u", (unsigned)v.game, (unsigned)v.games);
    c.drawText(kFighterX, 121, 1, color::kWhite, buf);
    textRight(c, kFighterX + w, 121, 1, color::kDim, "win 2 draw 1");
    c.fillRect(kFighterX, 132, w, 4, color::kBlue);
    if (v.games) c.fillRect(kFighterX, 132, (int)((uint32_t)w * v.game / v.games), 4, color::kYellow);
    textCentre(c, kFighterX + w / 2, 144, 1, color::kDim, v.speed);
}

uint16_t rowColor(const Row& r) {
    if (r.withdrawn) return color::kDim;
    return r.seat >= 0 ? kSeatColor[r.seat] : color::kWhite;
}

void drawTable(Canvas& c, const View& v) {
    window(c, kBox, color::kOrange);
    bool lobby = v.screen == View::kLobby;
    c.drawText(12, 173, 1, color::kOrange, lobby ? "#  FIGHTER        GENERATION" : "#  FIGHTER       PTS    W    D    L");
    if (v.nRows == 0) c.drawText(30, 188, 1, color::kDim, "waiting for fighters...");
    for (int k = 0; k < v.nRows && k < kRows; k++) {
        const Row& r = v.rows[k];
        int y = 185 + k * 10;
        uint16_t col = rowColor(r);
        char buf[8];
        snprintf(buf, sizeof buf, "%d", k + 1);
        c.drawText(12, y, 1, col, buf);
        c.drawText(30, y, 1, col, r.name);
        if (lobby) {
            snprintf(buf, sizeof buf, "%u", (unsigned)r.generation);
            textRight(c, 186, y, 1, col, buf);
            continue;
        }
        const uint16_t values[4] = {r.points, r.wins, r.draws, r.losses};
        const int right[4] = {126, 162, 192, 222};
        for (int i = 0; i < 4; i++) {
            snprintf(buf, sizeof buf, "%u", (unsigned)values[i]);
            textRight(c, right[i], y, 1, col, buf);
        }
    }
    if (v.resting[0]) {
        textRight(c, kBox.x + kBox.w - 6, 215, 1, color::kDim, "rest");
        textRight(c, kBox.x + kBox.w - 6, 225, 1, color::kCyan, v.resting);
    }
}

// Where a place of the tree sits: its left edge and top. Columns, left to right: the extra first
// round (only 4th against 5th with five players, places 10 and 11), the semifinals, the final,
// the champion.
struct Spot { int x, y; };
constexpr int kSlotW = 56, kSlotH = 12;
Spot spotOf(int k) {
    if (k == 1) return {212, 197};
    if (k <= 3) return {146, k == 2 ? 184 : 215};
    if (k <= 7) return {78, 173 + (k - 4) * 14 + (k >= 6 ? 8 : 0)};
    return {10, 180 + (k - 10) * 14};
}

void drawBracket(Canvas& c, const View& v) {
    window(c, kBox, color::kOrange);
    // Every match place is drawn; a start place only if a player plays a first-round match there
    // (a player with a bye is written one place further on).
    auto drawn = [&](int k) { return k < v.treeSize || (k < 2 * v.treeSize && v.seed[k]); };
    for (int k = 1; k < v.treeSize; k++) {
        if (!drawn(2 * k) || !drawn(2 * k + 1)) continue;
        Spot to = spotOf(k), a = spotOf(2 * k), b = spotOf(2 * k + 1);
        uint16_t col = v.live == k ? color::kYellow : color::kDim;
        int mid = (a.x + kSlotW + to.x) / 2, ya = a.y + kSlotH / 2, yb = b.y + kSlotH / 2, yt = to.y + kSlotH / 2;
        c.fillRect(a.x + kSlotW, ya, mid - a.x - kSlotW, 1, col);
        c.fillRect(b.x + kSlotW, yb, mid - b.x - kSlotW, 1, col);
        int top = yt < ya ? yt : ya, bottom = yt > yb ? yt : yb;
        c.fillRect(mid, top, 1, bottom - top + 1, col);
        c.fillRect(mid, yt, to.x - mid, 1, col);
    }
    for (int k = 1; k < 2 * v.treeSize && k < kTree; k++) {
        if (!drawn(k)) continue;
        Spot s = spotOf(k);
        bool live = v.live && (k == 2 * v.live || k == 2 * v.live + 1);
        uint16_t col = live ? kSeatColor[k & 1] : k == 1 ? color::kYellow : v.tree[k][0] ? color::kWhite : color::kDim;
        c.drawRect(s.x, s.y, kSlotW, kSlotH, col);
        char buf[12];
        if (v.seed[k]) snprintf(buf, sizeof buf, "%u %.6s", (unsigned)v.seed[k], v.tree[k]);
        else snprintf(buf, sizeof buf, "%.8s", v.tree[k][0] ? v.tree[k] : k == 1 ? "CHAMP?" : "?");
        c.drawText(s.x + 3, s.y + 2, 1, col, buf);
    }
}

void drawBox(Canvas& c, const View& v) {
    c.fillRect(kBox.x, kBox.y, kBox.w, kBox.h, color::kBack);
    if (v.screen == View::kPlayoff) drawBracket(c, v);
    else drawTable(c, v);
}

void drawButtons(Canvas& c) {
    const Rect* bs[2] = {&kNewButton, &kModeButton};
    const char* labels[2] = {"START", "+BOT"};
    for (int i = 0; i < 2; i++) {
        const Rect& r = *bs[i];
        c.fillRect(r.x, r.y, r.w, r.h, color::kBlue);
        window(c, r, color::kWhite);
        textCentre(c, r.x + r.w / 2, r.y + (r.h - 8) / 2, 1, color::kWhite, labels[i]);
    }
}

void drawChampion(Canvas& c, const View& v) {
    static const char* const kCup[7] = {"#########", "#.#####.#", "#.#####.#", ".#######.",
                                        "...###...", "....#....", "..#####.."};
    for (int i = 0; i < kWidth; i += 16) {
        c.fillRect(i, 28, 8, 4, color::kOrange);
        c.fillRect(i + 8, 28, 8, 4, color::kYellow);
    }
    const Row* best = nullptr;
    const Row* second = nullptr;
    for (int i = 0; i < v.nRows; i++) {
        if (v.rows[i].rank != 1) continue;
        if (!best) best = &v.rows[i];
        else second = &v.rows[i];   // two players can tie
    }
    shadowText(c, 160 - 4 * 24, 40, 4, color::kYellow, color::kRed, second ? "DRAWN!  " : "CHAMPION");
    sprite(c, 133, 80, kCup, 7, 6, color::kYellow);
    if (best && !second) shadowText(c, 160 - (int)strlen(best->name) * 9, 128, 3, color::kWhite, color::kBlue, best->name);
    window(c, {40, 158, 240, 66}, color::kCyan);
    for (int i = 0; i < v.nRows && i < kRows; i++) {
        const Row& r = v.rows[i];
        char buf[24];
        snprintf(buf, sizeof buf, "%u. %s", (unsigned)r.rank, r.name);
        int place = r.rank ? r.rank - 1 : i;
        if (second) place = i;
        c.drawText(60 + (place / 3) * 120, 166 + (place % 3) * 11, 1, place == 0 ? color::kYellow : color::kWhite, buf);
    }
    textCentre(c, 160, 206, 1, color::kDim, v.status);
    textCentre(c, 160, 229, 1, color::kDim, "tap to continue");
}

}  // namespace

Rect RetroView::cellRect(int cell) {
    return {(int16_t)(kBoardX + (cell % 3) * kCell), (int16_t)(kBoardY + (cell / 3) * kCell), kCell, kCell};
}

int RetroView::cellAt(int x, int y) {
    for (int i = 0; i < 9; i++)
        if (cellRect(i).contains(x, y)) return i;
    return -1;
}

Button RetroView::buttonAt(int x, int y) {
    if (kNewButton.contains(x, y)) return Button::kNew;
    if (kModeButton.contains(x, y)) return Button::kMode;
    return Button::kNone;
}

// True when a field differs from what is on screen.
#define CHANGED(field) (memcmp(&v.field, &prev_.field, sizeof v.field) != 0)

void RetroView::draw(Canvas& c, const View& v) {
    bool all = !drawn_ || CHANGED(screen) || CHANGED(title) || CHANGED(nRows);
    if (v.screen == View::kChampion) {
        if (all || CHANGED(rows) || CHANGED(status)) {
            c.fillRect(0, 0, kWidth, kHeight, color::kBack);
            drawHeader(c, v);
            drawChampion(c, v);
        }
        prev_ = v;
        drawn_ = true;
        return;
    }
    bool match = v.screen != View::kLobby;
    if (all) {
        c.fillRect(0, 0, kWidth, kHeight, color::kBack);
        drawHeader(c, v);
        drawGrid(c);
        if (match) textCentre(c, kFighterX + 86, 66, 2, color::kOrange, "VS");
        else {
            shadowText(c, kFighterX + 8, 44, 3, color::kYellow, color::kRed, "INSERT");
            shadowText(c, kFighterX + 8, 74, 3, color::kYellow, color::kRed, "FIGHTER");
        }
        drawButtons(c);
    } else if (CHANGED(status) || CHANGED(version)) {
        drawHeader(c, v);
    }
    bool newWin = all || CHANGED(winLine);
    for (int i = 0; i < 9; i++)
        if (newWin || v.board[i] != prev_.board[i] || (CHANGED(lastMove) && (i == v.lastMove || i == prev_.lastMove)))
            drawCell(c, v, i);
    if (match) {
        for (int s = 0; s < 2; s++)
            if (all || CHANGED(fighter[s]) || CHANGED(mark[s]) || CHANGED(score[s]) || CHANGED(games)) drawFighter(c, v, s);
        if (all || CHANGED(game) || CHANGED(games) || CHANGED(speed)) drawProgress(c, v);
    } else if (all || CHANGED(speed)) {
        c.fillRect(kFighterX, 119, kWidth - kFighterX, 36, color::kBack);
        textCentre(c, kFighterX + 84, 144, 1, color::kDim, v.speed);
    }
    if (all || CHANGED(rows) || CHANGED(resting) || CHANGED(tree) || CHANGED(seed) || CHANGED(live)) drawBox(c, v);
    prev_ = v;
    drawn_ = true;
}

#undef CHANGED

}  // namespace gwui
