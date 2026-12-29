// Gateway screen tests: refereeing, touch mapping, tap detection, layout and
// drawing (recorded, not shown). No display, no touch chip.
#include <stdio.h>
#include <initializer_list>

#include <GatewayUi.h>
#include <unity.h>

using namespace gwui;

void setUp() {}
void tearDown() {}

// Records every primitive's bounding box, so tests can check where drawing lands.
struct RecordingCanvas : Canvas {
    struct Box { int x0, y0, x1, y1; uint16_t c; };   // inclusive corners
    Box boxes[2000];
    int n = 0;
    void add(int x0, int y0, int x1, int y1, uint16_t c) {
        if (n < 2000) boxes[n++] = {x0 < x1 ? x0 : x1, y0 < y1 ? y0 : y1, x0 > x1 ? x0 : x1, y0 > y1 ? y0 : y1, c};
    }
    void fillRect(int x, int y, int w, int h, uint16_t c) override { add(x, y, x + w - 1, y + h - 1, c); }
    void drawRect(int x, int y, int w, int h, uint16_t c) override { add(x, y, x + w - 1, y + h - 1, c); }
    void drawLine(int x0, int y0, int x1, int y1, uint16_t c) override { add(x0, y0, x1, y1, c); }
    void drawCircle(int cx, int cy, int r, uint16_t c) override { add(cx - r, cy - r, cx + r, cy + r, c); }
    void drawText(int x, int y, int size, uint16_t c, const char* s) override {
        int len = 0;
        while (s[len]) len++;
        add(x, y, x + len * 6 * size - 1, y + 8 * size - 1, c);
    }
    bool anyColorIn(uint16_t c, const Rect& r) const {
        for (int i = 0; i < n; i++)
            if (boxes[i].c == c && r.contains(boxes[i].x0, boxes[i].y0) && r.contains(boxes[i].x1, boxes[i].y1)) return true;
        return false;
    }
};

static void play(Match& m, std::initializer_list<int> cells) {
    for (int c : cells) TEST_ASSERT_EQUAL(Match::kOk, m.play(c));
}

static void test_match_scores_a_win_for_the_right_player() {
    Match m("Vegeta", "Goku");
    TEST_ASSERT_EQUAL_INT8(1, m.markOf(0));   // player 0 opens game 0
    play(m, {0, 3, 1, 4, 2});                  // X takes the top row
    TEST_ASSERT_EQUAL(ttt::kXWins, m.status());
    TEST_ASSERT_EQUAL(0, m.winLine());
    TEST_ASSERT_EQUAL(1, m.wins(0));
    TEST_ASSERT_EQUAL(0, m.wins(1));
    TEST_ASSERT_EQUAL(1, m.finished());
    TEST_ASSERT_EQUAL(Match::kGameOver, m.play(8));

    m.newGame();                               // sides swap
    TEST_ASSERT_EQUAL_INT8(-1, m.markOf(0));
    play(m, {0, 3, 1, 4, 2});                  // X (player 1 now) wins
    TEST_ASSERT_EQUAL(1, m.wins(1));
    TEST_ASSERT_EQUAL(1, m.wins(0));
}

static void test_match_rejects_bad_moves_and_counts_draws() {
    Match m("A", "B");
    TEST_ASSERT_EQUAL(Match::kOutOfRange, m.play(9));
    TEST_ASSERT_EQUAL(Match::kOutOfRange, m.play(-1));
    play(m, {4});
    TEST_ASSERT_EQUAL(Match::kOccupied, m.play(4));
    TEST_ASSERT_EQUAL_INT8(-1, m.toMove());   // a refused move does not pass the turn
    play(m, {0, 2, 6, 3, 5, 1, 7, 8});
    TEST_ASSERT_EQUAL(ttt::kDraw, m.status());
    TEST_ASSERT_EQUAL(-1, m.winLine());
    TEST_ASSERT_EQUAL(1, m.draws());
    TEST_ASSERT_EQUAL(9, m.ply());
}

static void test_forfeit_scores_a_loss_for_the_side_to_move() {
    Match m("A", "B");
    m.newGame();                      // game 1: B is X
    TEST_ASSERT_EQUAL(Match::kOk, m.play(4));
    m.forfeit();                      // O (A) to move gives up
    TEST_ASSERT_EQUAL(ttt::kXWins, m.status());
    TEST_ASSERT_TRUE(m.forfeited());
    TEST_ASSERT_EQUAL(1, m.wins(1));
    TEST_ASSERT_EQUAL(0, m.wins(0));
    m.forfeit();                      // over already: no second score
    TEST_ASSERT_EQUAL(1, m.finished());
    m.newGame();
    TEST_ASSERT_FALSE(m.forfeited());
}

static void test_names_are_truncated_safely() {
    Match m("AVeryLongPlayerName", "B");
    TEST_ASSERT_EQUAL_STRING("AVeryLongPl", m.name(0));
}

static void test_touch_calibration_maps_edges_and_clamps() {
    TouchCal cal;
    cal.swapXY = false;
    cal.xAt0 = 200; cal.xAtMax = 3900;
    cal.yAt0 = 3900; cal.yAtMax = 200;         // Y runs backwards
    int x, y;
    cal.map(200, 3900, x, y);
    TEST_ASSERT_EQUAL(0, x);
    TEST_ASSERT_EQUAL(0, y);
    cal.map(3900, 200, x, y);
    TEST_ASSERT_EQUAL(319, x);
    TEST_ASSERT_EQUAL(239, y);
    cal.map(50, 0, x, y);                      // beyond the range: clamped
    TEST_ASSERT_EQUAL(0, x);
    TEST_ASSERT_EQUAL(239, y);
    cal.swapXY = true;                         // the chip's Y reading now drives screen X
    cal.map(3900, 200, x, y);
    TEST_ASSERT_EQUAL(0, x);
    TEST_ASSERT_EQUAL(0, y);
}

// A made-up panel: screen X comes from the chip's Y reading, backwards;
// screen Y from the chip's X reading. Raw readings for a screen point:
static void fakePanel(int sx, int sy, int& rawX, int& rawY) {
    rawY = 3860 - sx * (3860 - 365) / 319;
    rawX = 408 + sy * (3741 - 408) / 239;
}

static void test_three_tap_calibration_recovers_the_panel() {
    CalTargets t = calTargets(320, 240);
    int rx[3], ry[3];
    for (int i = 0; i < 3; i++) fakePanel(t.x[i], t.y[i], rx[i], ry[i]);
    TouchCal cal;
    TEST_ASSERT_TRUE(calibrateTouch(rx, ry, 320, 240, cal));
    TEST_ASSERT_TRUE(cal.swapXY);
    const int pts[5][2] = {{0, 0}, {319, 239}, {160, 120}, {300, 10}, {12, 230}};
    for (auto& p : pts) {
        int rawX, rawY, x, y;
        fakePanel(p[0], p[1], rawX, rawY);
        cal.map(rawX, rawY, x, y);
        TEST_ASSERT_INT_WITHIN(2, p[0], x);
        TEST_ASSERT_INT_WITHIN(2, p[1], y);
    }
}

static void test_bad_calibration_taps_are_refused() {
    TouchCal cal;
    cal.xAt0 = 1234;                           // marker: must stay untouched
    int same[3] = {2000, 2000, 2000};
    TEST_ASSERT_FALSE(calibrateTouch(same, same, 320, 240, cal));
    // across and down both moved the same raw axis: cannot be a real panel
    int rx[3] = {400, 3700, 3700}, ry[3] = {400, 420, 380};
    TEST_ASSERT_FALSE(calibrateTouch(rx, ry, 320, 240, cal));
    TEST_ASSERT_EQUAL(1234, cal.xAt0);
}

static void test_tap_fires_once_per_press() {
    TapDetector t;
    TEST_ASSERT_FALSE(t.feed(true));           // one sample could be noise
    TEST_ASSERT_TRUE(t.feed(true));
    for (int i = 0; i < 20; i++) TEST_ASSERT_FALSE(t.feed(true));   // held finger
    TEST_ASSERT_FALSE(t.feed(false));
    TEST_ASSERT_FALSE(t.feed(true));           // bounce: not released long enough
    TEST_ASSERT_FALSE(t.feed(true));
    for (int i = 0; i < 3; i++) t.feed(false);
    TEST_ASSERT_FALSE(t.feed(true));
    TEST_ASSERT_TRUE(t.feed(true));
}

static void test_cell_and_button_hit_tests() {
    for (int i = 0; i < 9; i++) {
        Rect r = RetroView::cellRect(i);
        TEST_ASSERT_EQUAL(i, RetroView::cellAt(r.x + r.w / 2, r.y + r.h / 2));
    }
    TEST_ASSERT_EQUAL(-1, RetroView::cellAt(200, 100));   // the fighters' panel
    const Rect& nb = layout::kNewButton;
    const Rect& mb = layout::kModeButton;
    TEST_ASSERT_EQUAL((int)Button::kNew, (int)RetroView::buttonAt(nb.x + 5, nb.y + 5));
    TEST_ASSERT_EQUAL((int)Button::kMode, (int)RetroView::buttonAt(mb.x + 5, mb.y + 5));
    TEST_ASSERT_EQUAL((int)Button::kNone, (int)RetroView::buttonAt(100, 100));
}

// A full view with the longest names and biggest numbers, for the given screen.
static View crowded(View::Screen screen) {
    View v{};
    v.screen = screen;
    v.nRows = 5;
    snprintf(v.title, sizeof v.title, "PRELIM ROUND 5/5");
    snprintf(v.status, sizeof v.status, "nodes 5/5  ch13");
    snprintf(v.version, sizeof v.version, "fw 10.8.345");
    snprintf(v.speed, sizeof v.speed, "WATCH 60s (tap: max)");
    snprintf(v.resting, sizeof v.resting, "WWWWWWWWWWWW");
    for (int i = 0; i < 9; i++) v.board[i] = i % 2 ? 1 : -1;
    v.lastMove = 8;
    v.winLine = 7;
    for (int s = 0; s < 2; s++) {
        snprintf(v.fighter[s], sizeof v.fighter[s], "WWWWWWWWWWWW");
        v.mark[s] = 1;
        v.score[s] = 1000;
    }
    v.game = v.games = 500;
    for (int i = 0; i < 5; i++) {
        Row& r = v.rows[i];
        snprintf(r.name, sizeof r.name, "WWWWWWWWWWWW");
        r.points = r.wins = r.draws = r.losses = r.generation = 65535;
        r.rank = uint8_t(i + 1);
        r.seat = -1;
    }
    v.treeSize = 8;
    v.live = 1;
    for (int k = 1; k < 16; k++) snprintf(v.tree[k], sizeof v.tree[k], "WWWWWWW");
    for (int k : {4, 6, 7, 10, 11}) v.seed[k] = 5;
    return v;
}

static void test_every_screen_stays_on_the_screen() {
    Rect screen = {0, 0, layout::kWidth, layout::kHeight};
    for (int s = View::kLobby; s <= View::kChampion; s++) {
        static RecordingCanvas c;
        c.n = 0;
        RetroView view;
        view.draw(c, crowded(View::Screen(s)));
        TEST_ASSERT_TRUE(c.n > 0 && c.n < 2000);
        for (int i = 0; i < c.n; i++) {
            const auto& b = c.boxes[i];
TEST_ASSERT_TRUE_MESSAGE(screen.contains(b.x0, b.y0) && screen.contains(b.x1, b.y1), "drawn off screen");
        }
    }
}

static void test_only_what_changed_is_repainted() {
    static RecordingCanvas c;
    RetroView view;
    View v = crowded(View::kPrelim);
    v.winLine = v.lastMove = -1;
    for (int i = 0; i < 9; i++) v.board[i] = 0;
    c.n = 0;
    view.draw(c, v);
    c.n = 0;
    view.draw(c, v);
    TEST_ASSERT_EQUAL(0, c.n);   // nothing changed, nothing drawn
    v.board[4] = 1;
    view.draw(c, v);
    TEST_ASSERT_TRUE(c.n > 0);
    Rect cell = RetroView::cellRect(4);
    for (int i = 0; i < c.n; i++)
        TEST_ASSERT_TRUE(cell.contains(c.boxes[i].x0, c.boxes[i].y0) && cell.contains(c.boxes[i].x1, c.boxes[i].y1));
    TEST_ASSERT_TRUE(c.anyColorIn(color::kGreen, cell));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_match_scores_a_win_for_the_right_player);
    RUN_TEST(test_match_rejects_bad_moves_and_counts_draws);
    RUN_TEST(test_forfeit_scores_a_loss_for_the_side_to_move);
    RUN_TEST(test_names_are_truncated_safely);
    RUN_TEST(test_touch_calibration_maps_edges_and_clamps);
    RUN_TEST(test_three_tap_calibration_recovers_the_panel);
    RUN_TEST(test_bad_calibration_taps_are_refused);
    RUN_TEST(test_tap_fires_once_per_press);
    RUN_TEST(test_cell_and_button_hit_tests);
    RUN_TEST(test_every_screen_stays_on_the_screen);
    RUN_TEST(test_only_what_changed_is_repainted);
    return UNITY_END();
}
