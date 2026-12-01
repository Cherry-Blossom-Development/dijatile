#pragma once
// The ring of 12 WS2812B-2020 RGB LEDs on GPIO 0 (pins::LEDS). Driven by the
// Arduino core's RMT API (rmtInit / rmtWrite), no extra library.
//
// For now it only runs a test: a green comet goes round, one LED every 250 ms.
// The head is at full brightness and the three LEDs behind it at 75, 50 and 25%.

#include <stdint.h>

namespace leds {

void begin();
// Call every loop; advances the chase.
void poll(uint32_t now);
// Serial console: "leds" (status), "leds off", "leds chase", "leds <r> <g> <b>"
// (every LED that colour, 0-255). False if the line isn't a leds command.
bool command(const char *line);

}  // namespace leds
