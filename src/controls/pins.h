#pragma once
// Controls tile wiring (ESP32-C3). A switch can connect its pin to ground or to
// 3.3 V; Inputs::begin() reads the level each one rests at and treats the other
// level as "pressed". The internal pull-ups are on.
//
// The board is an ESP32-C3 SuperMini, whose silkscreen shows the GPIO numbers
// directly (0-10, 20, 21). All numbers here are GPIO numbers. Every one is in
// use: 0 LED ring, 1 and 2 the IR edge (detector, LED; EDGE_TEST), the rest below.
//
// Strapping pins: GPIO 8 and 9 must be high at reset, or the chip boots into
// download mode instead of the firmware. Encoder contacts rest at whatever the
// knob stopped on, so they can't go there; the OLED's I2C can, because its
// pull-ups hold both lines high when idle. (GPIO 8 also drives the SuperMini's
// blue LED, which flickers faintly with I2C traffic.) GPIO 2 is a strapping pin
// too and should not be pulled low at reset.

namespace pins {

constexpr int OLED_SDA = 8;
constexpr int OLED_SCL = 9;
constexpr uint8_t OLED_ADDR = 0x3C;  // 7-bit

constexpr int BTN_A = 20;
constexpr int BTN_B = 21;

constexpr int ENC1_SW = 10;
constexpr int ENC1_CLK = 7;
constexpr int ENC1_DT = 6;

constexpr int ENC2_SW = 4;
constexpr int ENC2_CLK = 3;
constexpr int ENC2_DT = 5;

// Ring of 12 WS2812B-2020 RGB LEDs round one encoder, data in (src/controls/Leds.cpp).
constexpr int LEDS = 0;

}  // namespace pins

// Flip if an encoder counts the wrong way round.
constexpr bool ENC1_REVERSED = false;
constexpr bool ENC2_REVERSED = false;
