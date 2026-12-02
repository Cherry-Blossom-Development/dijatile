# Controls tile (`TheControlsOne`)

The source of truth for the Controls tile firmware (`src/controls/`). The README has
the user-facing summary. The ESP-NOW messages are in `docs/protocols.md` §4 (Controls
link); the IR edge bench test is in `docs/edge-detection.md`.

## 1. Hardware

ESP32-C3 SuperMini with native USB (Serial/JTAG on GPIO 18/19). Its silkscreen shows
GPIO numbers directly. Fitted parts:

- 0.96" SSD1306 OLED, 128x64, I2C address 0x3C.
- Two rotary encoders with push switches.
- Two buttons, A and B.
- A ring of 12 WS2812B-2020 RGB LEDs round encoder 1.
- An IR LED and phototransistor for the east edge (bench test, `EDGE_TEST`).

### 1.1 Pins (`src/controls/pins.h`)

All 13 usable GPIOs are taken.

| GPIO | Use |
|---|---|
| 0 | LED ring data in |
| 1 | IR detector (ADC), `EDGE_TEST` |
| 2 | IR LED, `EDGE_TEST` |
| 3, 4, 5 | Encoder 2 CLK, SW, DT |
| 6, 7 | Encoder 1 DT, CLK |
| 8, 9 | OLED SDA, SCL |
| 10 | Encoder 1 SW |
| 20, 21 | Buttons A, B |

**Strapping pins.** The C3 samples GPIO 8 and 9 at reset. GPIO 9 low (with 8 high)
starts the ROM download mode instead of the firmware, so both must be high at reset.

- **Encoders can't use them.** An encoder's contacts rest wherever the knob stopped.
  Encoder 1 was first wired to 8/9, and the board then failed to boot in some knob
  positions. It was moved to 6/7.
- **The OLED's I2C sits there instead.** The module's pull-ups hold both lines high
  while idle.
- **Side effect:** GPIO 8 also drives the SuperMini's blue LED, which flickers faintly
  with I2C traffic.
- **GPIO 2 is a strapping pin too** and should not be pulled low at reset. If the
  board fails to boot only with the IR board fitted, swap the IR LED (2) with the LED
  ring (0): the ring's data input doesn't load the pin.

Flip `ENC1_REVERSED` / `ENC2_REVERSED` in `pins.h` if a knob counts backwards.

## 2. Boot

The firmware starts things in this order:

1. `Serial` (115200, `setTxTimeoutMs(0)`: logging never blocks).
2. The OLED: it shows "CONTROLS".
3. The inputs (§3).
4. The LED ring (§5): it loads the saved position and starts the boot comet.
5. ESP-NOW with identity `TileKind::Controls`, `BOARD_CONTROLS_C3`.

The `EDGE_TEST` build also starts the edge service on the east edge.

## 3. Inputs (`Inputs.cpp`, `EncoderDecoder.h`)

**Encoders.** Decoded in pin-change interrupts, so a fast spin isn't lost while the
OLED redraws. The decoder reports a step only after a full, valid Gray-code cycle,
which gives one step per detent and ignores bounce and half-turns. `poll()` turns the
pending steps into `ENC1_TURN` / `ENC2_TURN` events of at most ±127 detents each,
clockwise positive.

**Switches** (encoder pushes, A, B). Polled and debounced over 18 ms. Each switch may
be wired to ground or to 3.3 V. At boot, a majority vote over about 30 ms learns the
level each one rests at, and the other level counts as pressed. Keep hands off the
buttons while the tile boots.

**Where events go.** Every event marks the OLED for a redraw. `ENC1_TURN` also moves
the ring position (§5). While paired, every event is sent to the display tile as
`INPUT`.

## 4. Pairing and the OLED (`main.cpp`)

The tile is in one of three states: Idle, Incoming or Paired. The rules are in
`docs/protocols.md` §4.

- **Idle.** The OLED shows the tile's name, up to three nearby display tiles, the
  running turn totals (`E1 ±n  E2 ±n`) and live button state for checking the wiring,
  and "waiting to pair". The `EDGE_TEST` build shows the east edge's detector level
  and recent events instead.
- **Incoming.** A display tile asked to pair. A accepts and B declines. After 12 s
  with no answer, the tile declines.
- **Paired.**
  - The OLED shows the display app's title and what each control does (from
    `STATE`), with a level bar.
  - The tile sends a heartbeat every 400 ms and drops the pairing after 4 s without
    hearing from the display tile.
  - Holding A and B together for 1.5 s unpairs. This works only once both buttons
    have been released since pairing, so the A press that accepted doesn't start it.

Every 2 s, the serial log prints a `[timing]` line (worst OLED draw time and loop
gap) and a `[status]` line (state, link age, send counts, peer count, buttons).

## 5. LED ring (`Leds.cpp`)

**Driver.** The ring is driven through the Arduino core's RMT API (`rmtInit` /
`rmtWrite`) at 10 MHz, with no extra library. Each frame is 12 × 24 bits, GRB order,
MSB first.

**Bit timing.** The WS2812B-2020 is stricter than the classic WS2812:

| | Datasheet | Sent |
|---|---|---|
| T0H | 220–380 ns | 300 ns |
| T0L | 580–1000 ns | 900 ns |
| T1H | 580–1000 ns | 700 ns |
| T1L | 580–1000 ns | 600 ns |
| Reset (latch) | > 280 µs low | the gap between frames |

The classic WS2812 timing (T0H 400 ns) reads as all 1s on these parts, and every LED
lit full white.

**Brightness.** Green is 40 of 255, to keep the current low on USB power.

**Boot comet.** It runs once at power-up:

- One step every 250 ms.
- The head lights LED 0 to 11 in turn at full green.
- The three LEDs behind the head are at 75%, 50% and 25% (linear PWM values, no gamma
  correction).
- After the head passes LED 11 the tail runs off, so the comet takes 15 steps (3.75 s).
- Then the ring switches to the position display.
- Encoder turns during the comet still move the position.

**Position display.** One green LED shows encoder 1's position, 0–11:

- Each detent moves it one LED. It wraps round, so the knob is endless.
- Clockwise is +1.
- If the dot runs against the knob, flip `RING_REVERSED` in `Leds.cpp`.
- LED 0 is the first LED on the data chain.

**Saving.** The position is kept in NVS (`Preferences` namespace `controls`, key
`ring1`, one byte). It is written once the knob has been still for 2 s, so a spin
doesn't wear the flash. At boot, the stored value is read and taken modulo 12; a
missing value reads as 0.

## 6. Serial console

One command per line, on every build:

| Command | Effect |
|---|---|
| `leds` | Status: RMT ok, mode (intro / position / fixed), position, unsaved |
| `leds off` | All LEDs off (fixed mode) |
| `leds on` | Back to the position display |
| `leds intro` | Run the boot comet again |
| `leds pos <0-11>` | Set the position (saved as if the knob had turned) |
| `leds <r> <g> <b>` | Every LED one colour, 0–255 each (fixed mode) |
| `edge ...` | `EDGE_TEST` only: the edge service's commands |

## 7. Constants

| Where | Name | Value |
|---|---|---|
| `main.cpp` | `INCOMING_TIMEOUT_MS` | 12000 |
| `main.cpp` | `UNPAIR_HOLD_MS` | 1500 |
| `main.cpp` | `REDRAW_MS` | 100 |
| `Inputs.h` | `DEBOUNCE_MS` | 18 |
| `Leds.cpp` | `COUNT` | 12 |
| `Leds.cpp` | `GREEN` | 40 |
| `Leds.cpp` | `STEP_MS` | 250 |
| `Leds.cpp` | `TAIL_PCT` | 100, 75, 50, 25 |
| `Leds.cpp` | `SAVE_AFTER_MS` | 2000 |
| `Leds.cpp` | `RING_REVERSED` | false |
