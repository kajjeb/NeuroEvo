#pragma once
// The few drawing calls the gateway screen needs. The firmware forwards them
// to LovyanGFX; the PC tests record them. Colours are RGB565: 16 bits,
// 5 for red, 6 for green, 5 for blue (0xF800 = full red).
// "virtual ... = 0" makes Canvas an interface: the firmware and the tests
// each fill in these functions their own way.
#include <stdint.h>

namespace gwui {

namespace color {
constexpr uint16_t kBlack = 0x0000;
constexpr uint16_t kBack = 0x0845;      // very dark navy, the background
constexpr uint16_t kWhite = 0xF79E;
constexpr uint16_t kDim = 0x73D5;       // grey-blue, for small print
constexpr uint16_t kBlue = 0x2214;
constexpr uint16_t kGreen = 0x378C;
constexpr uint16_t kMagenta = 0xFA18;
constexpr uint16_t kRed = 0xF9C7;
constexpr uint16_t kYellow = 0xFEC0;
constexpr uint16_t kOrange = 0xFC60;
constexpr uint16_t kCyan = 0x075F;
}  // namespace color

class Canvas {
public:
    virtual ~Canvas() = default;
    virtual void fillRect(int x, int y, int w, int h, uint16_t c) = 0;
    virtual void drawRect(int x, int y, int w, int h, uint16_t c) = 0;
    virtual void drawLine(int x0, int y0, int x1, int y1, uint16_t c) = 0;
    virtual void drawCircle(int cx, int cy, int r, uint16_t c) = 0;
    // size 1 = 6x8 pixels per character, size 2 = 12x16.
    virtual void drawText(int x, int y, int size, uint16_t c, const char* s) = 0;
};

}  // namespace gwui
