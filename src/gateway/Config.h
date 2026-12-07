#pragma once
// Build switches for the gateway, set per environment in platformio.ini
// (-D GW_DISPLAY=0 there wins; #ifndef below only gives the default).

// 1: draw the board on the ILI9341 and read touch (env:gateway).
// 0: headless, serial only (env:gateway_headless), for a bare N16R8.
#ifndef GW_DISPLAY
#define GW_DISPLAY 1
#endif

// ESP-NOW channel until the router join (spec: WiFi channel) is added with
// the hourly upload in step g. Nodes scan 1..13, so any channel works.
#ifndef GW_CHANNEL
#define GW_CHANNEL 1
#endif

// Speaker for the voice clips (src/gateway/Sound.h):
// 0 none, 1 MAX98357A I2S amplifier on GPIO 4/5/6 (N16R8), 2 the Cardputer's own speaker.
#ifndef GW_SOUND
#define GW_SOUND 1
#endif

// Loudness of the clips: 0 silent .. 256 full. Half is plenty with a 3 W speaker.
#ifndef GW_VOLUME
#define GW_VOLUME 128
#endif
