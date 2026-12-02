#pragma once
// The ring of 12 WS2812B-2020 RGB LEDs round encoder 1, data on GPIO 0
// (pins::LEDS). Driven by the Arduino core's RMT API (rmtInit / rmtWrite), no
// extra library. Spec: src/specs/controls-tile.md.
//
// At boot a green comet goes once round the ring. After that the ring shows
// encoder 1's position: one green LED, 0-11, one LED per detent, wrapping. The
// position is kept in NVS (written once the knob has been still for a moment).

#include <stdint.h>

namespace leds {

// Loads the saved position and starts the boot comet.
void begin();
// Call every loop: steps the comet, redraws, saves the position.
void poll(uint32_t now);
// Encoder 1 turned by `detents` (signed, clockwise positive).
void turn(int detents);
int position();
// Serial console: "leds" (status), "leds off", "leds on" (back to the position),
// "leds intro" (the boot comet again), "leds pos <0-11>", "leds <r> <g> <b>"
// (every LED that colour, 0-255). False if the line isn't a leds command.
bool command(const char *line);

}  // namespace leds
