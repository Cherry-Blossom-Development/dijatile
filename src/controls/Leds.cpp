#include "Leds.h"

#include <Arduino.h>
#include <Preferences.h>
#include <stdio.h>
#include <string.h>

#include "pins.h"

namespace leds {
namespace {

constexpr int COUNT = 12;
constexpr uint8_t GREEN = 40;  // of 255: bright enough to see, easy on USB power

// Flip if the dot goes round the opposite way to the knob.
constexpr bool RING_REVERSED = false;

// Boot comet: one LED every STEP_MS. The head goes once round (LEDs 0-11), then
// the tail runs off the end: COUNT + 3 steps.
constexpr uint32_t STEP_MS = 250;
constexpr uint8_t TAIL_PCT[] = {100, 75, 50, 25};
constexpr int TAIL = sizeof(TAIL_PCT);
constexpr int INTRO_STEPS = COUNT + TAIL - 1;

// The position is saved once the knob has been still this long (spares the flash).
constexpr uint32_t SAVE_AFTER_MS = 2000;
constexpr const char *NVS_NS = "controls";
constexpr const char *NVS_KEY = "ring1";

// RMT at 10 MHz: one tick is 100 ns. The LEDs are WS2812B-2020, whose datasheet
// is stricter than the classic WS2812: T0H 220-380 ns, T1H and T0L/T1L 580-1000 ns,
// reset >280 us low. The classic 400 ns T0H reads as a 1 on these (every LED
// full white), so the bits sit mid-window: 0 = 300 ns high + 900 ns low,
// 1 = 700 ns high + 600 ns low. The gap between frames covers the reset.
constexpr uint32_t RMT_HZ = 10000000;
rmt_data_t bits[COUNT * 24];
bool ok = false;

enum class Mode : uint8_t { Intro, Position, Fixed };  // Fixed: set from the console
Mode mode = Mode::Intro;
int introStep = 0;
uint32_t stepMs = 0;
int pos = 0;
bool redraw = true;
bool unsaved = false;
uint32_t changedMs = 0;

void show(const uint8_t (*grb)[3]) {
  if (!ok) return;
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

// Logical LED (0-11, clockwise with the knob) -> its place on the data chain.
int led(int i) { return RING_REVERSED ? (COUNT - i) % COUNT : i; }

void showIntro(int head) {
  uint8_t grb[COUNT][3] = {};
  for (int t = 0; t < TAIL; t++) {
    int i = head - t;
    if (i >= 0 && i < COUNT) grb[led(i)][0] = GREEN * TAIL_PCT[t] / 100;
  }
  show(grb);
}

void showPosition() {
  uint8_t grb[COUNT][3] = {};
  grb[led(pos)][0] = GREEN;
  show(grb);
}

void startIntro() {
  mode = Mode::Intro;
  introStep = -1;  // the first poll draws step 0
}

}  // namespace

void begin() {
  Preferences prefs;
  if (prefs.begin(NVS_NS, true)) {
    pos = prefs.getUChar(NVS_KEY, 0) % COUNT;
    prefs.end();
  }
  ok = rmtInit(pins::LEDS, RMT_TX_MODE, RMT_MEM_NUM_BLOCKS_1, RMT_HZ);
  Serial.printf("[leds] RMT init on GPIO %d: %s, position %d\n", pins::LEDS, ok ? "ok" : "FAILED", pos);
  startIntro();
}

void turn(int detents) {
  pos = ((pos + detents) % COUNT + COUNT) % COUNT;
  redraw = true;
  unsaved = true;
  changedMs = millis();
}

int position() { return pos; }

void poll(uint32_t now) {
  if (mode == Mode::Intro) {
    if (introStep < 0 || now - stepMs >= STEP_MS) {
      stepMs = now;
      if (++introStep < INTRO_STEPS) {
        showIntro(introStep);
      } else {
        mode = Mode::Position;
        redraw = true;
      }
    }
  }
  if (mode == Mode::Position && redraw) {
    redraw = false;
    showPosition();
  }
  if (unsaved && now - changedMs >= SAVE_AFTER_MS) {
    unsaved = false;
    Preferences prefs;
    if (prefs.begin(NVS_NS, false)) {
      prefs.putUChar(NVS_KEY, (uint8_t)pos);
      prefs.end();
    }
  }
}

bool command(const char *line) {
  if (strncmp(line, "leds", 4) != 0 || (line[4] && line[4] != ' ')) return false;
  const char *arg = line[4] ? line + 5 : "";
  int r, g, b;
  if (!*arg) {
    static const char *names[] = {"intro", "position", "fixed"};
    Serial.printf("[leds] GPIO %d, RMT %s, mode %s, position %d%s\n", pins::LEDS, ok ? "ok" : "FAILED",
                  names[(int)mode], pos, unsaved ? " (not saved yet)" : "");
    return true;
  }
  if (!strcmp(arg, "off")) {
    mode = Mode::Fixed;
    fill(0, 0, 0);
  } else if (!strcmp(arg, "on")) {
    mode = Mode::Position;
    redraw = true;
  } else if (!strcmp(arg, "intro")) {
    startIntro();
  } else if (sscanf(arg, "pos %d", &r) == 1) {
    turn(r - pos);
  } else if (sscanf(arg, "%d %d %d", &r, &g, &b) == 3) {
    mode = Mode::Fixed;
    fill(r, g, b);
  } else {
    Serial.println("leds | leds off | leds on | leds intro | leds pos <0-11> | leds <r> <g> <b>");
    return true;
  }
  Serial.printf("[leds] %s\n", arg);
  return true;
}

}  // namespace leds
