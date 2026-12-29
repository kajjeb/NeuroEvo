#pragma once
// The gateway screen: the retro view (lib/GatewayUi/RetroView) on the ILI9341, taps from
// the XPT2046. With GW_DISPLAY 0 every call is an empty inline, so main.cpp
// needs no #if of its own.
#include <GatewayUi.h>

#include "Config.h"

namespace screen {
#if GW_DISPLAY
// Starts the panel and touch; runs touch calibration on the first boot or
// when the screen is held at power-up.
void begin();
// Paints what changed since the last call.
void draw(const gwui::View& v);
// Call every few ms. True on a tap, with the screen point in x, y.
bool pollTap(uint32_t nowMs, int& x, int& y);
#else
inline void begin() {}
inline void draw(const gwui::View&) {}
inline bool pollTap(uint32_t, int&, int&) { return false; }
#endif
}  // namespace screen
