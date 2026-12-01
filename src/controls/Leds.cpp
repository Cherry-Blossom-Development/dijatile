#include "Leds.h"

#include <Arduino.h>
#include <stdio.h>
#include <string.h>

#include "pins.h"

namespace leds {
namespace {

constexpr int COUNT = 12;
constexpr uint32_t STEP_MS = 250;
constexpr uint8_t GREEN = 40;  // of 255: bright enough to see, easy on USB power

// RMT at 10 MHz: one tick is 100 ns. The LEDs are WS2812B-2020, whose datasheet
// is stricter than the classic WS2812: T0H 220-380 ns, T1H and T0L/T1L 580-1000 ns,
// reset >280 us low. The classic 400 ns T0H reads as a 1 on these (every LED
// full white), so the bits sit mid-window: 0 = 300 ns high + 900 ns low,
// 1 = 700 ns high + 600 ns low. The gap between frames covers the reset.
constexpr uint32_t RMT_HZ = 10000000;
rmt_data_t bits[COUNT * 24];
bool ok = false;
bool chase = true;  // false: a console command set a fixed colour
int lit = -1;
uint32_t stepMs = 0;

void show(const uint8_t (*grb)[3]) {
  int n = 0;
  for (int i = 0; i < COUNT; i++)
    for (int c = 0; c < 3; c++)
      for (int b = 7; b >= 0; b--) {
        bool one = grb[i][c] & (1 << b);
        bits[n].level0 = 1;
        bits[n].duration0 = one ? 7 : 3;
        bits[n].level1 = 0;
        bits[n].duration1 = one ? 6 : 9;
        n++;
      }
  rmtWrite(pins::LEDS, bits, n, RMT_WAIT_FOR_EVER);
}

void fill(uint8_t r, uint8_t g, uint8_t b) {
  uint8_t grb[COUNT][3];
  for (auto &p : grb) p[0] = g, p[1] = r, p[2] = b;
  show(grb);
}

}  // namespace

void begin() {
  ok = rmtInit(pins::LEDS, RMT_TX_MODE, RMT_MEM_NUM_BLOCKS_1, RMT_HZ);
  Serial.printf("[leds] RMT init on GPIO %d: %s\n", pins::LEDS, ok ? "ok" : "FAILED");
}

void poll(uint32_t now) {
  if (!ok || !chase || (lit >= 0 && now - stepMs < STEP_MS)) return;
  stepMs = now;
  lit = (lit + 1) % COUNT;
  // Comet: the head at full green, the three LEDs behind it at 75, 50 and 25%.
  static const uint8_t TAIL_PCT[] = {100, 75, 50, 25};
  uint8_t grb[COUNT][3] = {};
  for (int t = 0; t < 4; t++) grb[(lit - t + COUNT) % COUNT][0] = GREEN * TAIL_PCT[t] / 100;
  show(grb);
}

bool command(const char *line) {
  if (strncmp(line, "leds", 4) != 0 || (line[4] && line[4] != ' ')) return false;
  const char *arg = line[4] ? line + 5 : "";
  int r, g, b;
  if (!*arg) {
    Serial.printf("[leds] GPIO %d, RMT %s, %s, lit %d\n", pins::LEDS, ok ? "ok" : "FAILED",
                  chase ? "chase" : "fixed", lit);
    return true;
  }
  if (!strcmp(arg, "off")) {
    chase = false;
    fill(0, 0, 0);
  } else if (!strcmp(arg, "chase")) {
    chase = true;
    lit = -1;
  } else if (sscanf(arg, "%d %d %d", &r, &g, &b) == 3) {
    chase = false;
    fill(r, g, b);
  } else {
    Serial.println("leds | leds off | leds chase | leds <r> <g> <b>");
    return true;
  }
  Serial.printf("[leds] %s\n", arg);
  return true;
}

}  // namespace leds
