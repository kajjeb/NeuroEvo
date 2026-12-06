#pragma once
// The gateway screen: the board, score and buttons on the ILI9341, taps from
// the XPT2046. With GW_DISPLAY 0 every call is an empty inline, so main.cpp
// needs no #if of its own.
#include <GatewayUi.h>

#include "Config.h"

namespace screen {
#if GW_DISPLAY
// Starts the panel and touch; runs touch calibration on the first boot or
// when the screen is held at power-up.
void begin();
void drawAll(const gwui::Match& m, const gwui::PanelExtras& e);
void drawMove(const gwui::Match& m, int previousLastMove, const gwui::PanelExtras& e);
// Call every few ms. Returns the button tapped, or kNone.
gwui::Button pollTap(uint32_t nowMs);
#else
inline void begin() {}
inline void drawAll(const gwui::Match&, const gwui::PanelExtras&) {}
inline void drawMove(const gwui::Match&, int, const gwui::PanelExtras&) {}
inline gwui::Button pollTap(uint32_t) { return gwui::Button::kNone; }
#endif
}  // namespace screen
