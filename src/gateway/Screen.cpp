// Display and touch for the gateway (step a), split out of main.cpp so the
// headless build leaves them out. Only compiled with GW_DISPLAY 1.
#include "Screen.h"

#if GW_DISPLAY

#include <Arduino.h>
#include <Preferences.h>

#include "Display.h"
#include "Xpt2046.h"

// Landscape, 320x240. GUESS: 1 or 3. androidcrypto's sketches run this board
// upright in portrait with rotation 2, so landscape is 1 or 3 depending on
// which way the board is turned. Touch needs no change: calibration follows.
#define DISPLAY_ROTATION 1

// Touch pins from the buyer comment and androidcrypto's sketches (own bus, bit-banged here).
namespace tpins {
constexpr int kClk = 42, kCs = 1, kDin = 2, kDout = 41;
}

namespace screen {

static const uint32_t kTouchPollMs = 15;

static GatewayLcd lcd;
static LcdCanvas canvas(lcd);
static Xpt2046 touch(tpins::kClk, tpins::kCs, tpins::kDin, tpins::kDout);
static gwui::TapDetector taps;
static uint32_t lastPollMs = 0;

static const char* kCalNamespace = "gw_touch";
// One calibration per rotation: turning the screen changes which raw axis is which.
// The two macros turn the number into text, giving the key "cal1" for rotation 1
// (#r makes text of r; the extra step makes it use the value, not the word).
#define CAL_KEY_FOR(r) "cal" #r
#define CAL_KEY_EXPAND(r) CAL_KEY_FOR(r)
static const char* kCalKey = CAL_KEY_EXPAND(DISPLAY_ROTATION);
static gwui::TouchCal touchCal;   // replaced by the saved or new calibration in begin()

static bool loadTouchCal() {
    Preferences p;
    if (!p.begin(kCalNamespace, true)) return false;
    gwui::TouchCal c;
    bool ok = p.getBytesLength(kCalKey) == sizeof c && p.getBytes(kCalKey, &c, sizeof c) == sizeof c;
    p.end();
    // a save from another rotation or an older layout does not fit: recalibrate
    if (!ok || !c.plausible() || c.width != lcd.width() || c.height != lcd.height()) return false;
    touchCal = c;
    return true;
}

static void saveTouchCal() {
    Preferences p;
    if (!p.begin(kCalNamespace, false)) return;
    p.putBytes(kCalKey, &touchCal, sizeof touchCal);
    p.end();
}

// Waits for one firm press and returns its averaged raw position. Samples
// from the first and last moments of a press are the noisiest, so the
// middle of the press is used.
static void waitPressRaw(int& rawX, int& rawY) {
    for (;;) {
        long sx = 0, sy = 0;
        int n = 0, rx, ry, z;
        while (!touch.read(rx, ry, z)) delay(10);
        delay(60);   // let the finger settle
        while (touch.read(rx, ry, z)) {
            if (n < 32) { sx += rx; sy += ry; n++; }
            delay(10);
        }
        delay(150);   // released: wait out the bounce
        if (n >= 4) {
            rawX = (int)(sx / n);
            rawY = (int)(sy / n);
            return;
        }
    }
}

static void drawCrosshair(int x, int y, uint16_t c) {
    lcd.drawFastHLine(x - 12, y, 25, c);
    lcd.drawFastVLine(x, y - 12, 25, c);
    lcd.drawCircle(x, y, 6, c);
}

static void runTouchCalibration() {
    gwui::CalTargets t = gwui::calTargets(lcd.width(), lcd.height());
    for (;;) {
        int rx[3], ry[3];
        lcd.fillScreen(TFT_BLACK);
        lcd.setTextSize(2);
        lcd.setTextColor(TFT_WHITE);
        lcd.setCursor(40, 100);
        lcd.print("Touch calibration");
        lcd.setTextSize(1);
        lcd.setCursor(40, 124);
        lcd.print("Tap the centre of each cross.");
        for (int i = 0; i < 3; i++) {
            drawCrosshair(t.x[i], t.y[i], TFT_YELLOW);
            waitPressRaw(rx[i], ry[i]);
            Serial.printf("cal point %d (%d,%d): raw %d,%d\n", i, t.x[i], t.y[i], rx[i], ry[i]);
            drawCrosshair(t.x[i], t.y[i], TFT_DARKGREY);
        }
        if (gwui::calibrateTouch(rx, ry, lcd.width(), lcd.height(), touchCal)) break;
        lcd.setTextColor(TFT_RED);
        lcd.setCursor(40, 140);
        lcd.print("Taps did not make sense, again...");
        Serial.println("cal: rejected, retrying");
        delay(1500);
    }
    saveTouchCal();
    Serial.printf("cal saved: swapXY %d  x %d..%d  y %d..%d\n", touchCal.swapXY, touchCal.xAt0, touchCal.xAtMax,
                  touchCal.yAt0, touchCal.yAtMax);
}

void begin() {
    lcd.init();
    lcd.setRotation(DISPLAY_ROTATION);
    lcd.setBrightness(200);
    touch.begin();
    int rx, ry, z;
    bool held = touch.read(rx, ry, z);   // finger on the screen at power-up: recalibrate
    if (held || !loadTouchCal()) {
        if (held) {
            lcd.fillScreen(TFT_BLACK);
            lcd.setCursor(40, 110);
            lcd.setTextColor(TFT_WHITE);
            lcd.print("Release to calibrate");
            while (touch.read(rx, ry, z)) delay(10);
            delay(300);
        }
        runTouchCalibration();
    }
}

void drawAll(const gwui::Match& m, const gwui::PanelExtras& e) { gwui::BoardView::drawAll(canvas, m, e); }

void drawMove(const gwui::Match& m, int previousLastMove, const gwui::PanelExtras& e) {
    gwui::BoardView::drawMove(canvas, m, previousLastMove, e);
}

gwui::Button pollTap(uint32_t nowMs) {
    if (nowMs - lastPollMs < kTouchPollMs) return gwui::Button::kNone;
    lastPollMs = nowMs;
    int rawX = 0, rawY = 0, z = 0;
    bool pressed = touch.read(rawX, rawY, z);
    if (!taps.feed(pressed)) return gwui::Button::kNone;
    int x, y;
    touchCal.map(rawX, rawY, x, y);
    Serial.printf("tap raw %d,%d z %d -> screen %d,%d\n", rawX, rawY, z, x, y);
    lcd.fillCircle(x, y, 2, TFT_MAGENTA);   // shows where the tap landed, until the next redraw
    return gwui::BoardView::buttonAt(x, y);
}

}  // namespace screen

#endif  // GW_DISPLAY
