# Showduino Performer Input — STOMP / TRIGGER v0.1

**Experimental isolated bench prototype. Not integrated with P4, Comms, Director or Studio. No production cue execution.** One ESP32-C3 sketch supports TRIGGER 1 and STOMP 1/2/3, or a separate test receiver mode on a second C3. No existing firmware is changed.

## Hardware

| GPIO | Function |
|---|---|
| 4 | A momentary normally-open button to GND |
| 7 | B momentary normally-open button to GND |
| 3 | C momentary normally-open button to GND |
| 5 | OLED I2C SDA |
| 6 | OLED I2C SCL |
| 10 | Optional 1–3 addressable status LEDs (WS2812B, level-shifted) |

All button inputs use internal pull-ups, active LOW. For long wiring, use appropriate external pull-ups, ESD protection and filtering. OLED I2C is 3.3 V, address 0x3C; confirm module supply requirements. WS2812 5 V supply, common ground, 74AHCT125 level shifter, 330 ohm series data resistor, suitable bulk capacitor and power supply. Do not power external LEDs from 3.3 V GPIO. Keep GPIO2/8/9 boot strapping pins unused. A/SDA/SCL follow the current Emergency Node BoardConfig, whose GPIO acceptance flag is still zero; B/C/RGB are proposed and unverified. GPIO10 must be exposed and free on the actual board.

Only use a **spare, decommissioned and clearly relabelled** Emergency-board assembly for TRIGGER 1; never repurpose a live or required emergency station. Verify actual switch polarity. A cue button must not look like an emergency actuator. Preserve the independent P4 emergency input and all existing safety systems.

## Display profiles

| Serial setting | Controller | Visible layout |
|---|---|---|
| OLED 32 | SSD1306 128x32 (default) | status, A/B/C labels in columns |
| OLED MINI | Existing mini Emergency-board OLED | 128x64 controller with 96x38 visible viewport at x=28, y=2 after hardware remap; status + compact button rows |
| OLED 64 | SSD1306 128x64 | status and labels |
| OLED NONE | no display | USB serial and optional pixels |

MINI copies the current EmergencyDisplay.cpp remap and viewport calculation (64 - 24 - 38 = 2), not a guessed 128x32 geometry. Check physical alignment on the board. Button count and display profile are independent. Names are deliberately limited to six printable ASCII characters to fit three columns on 128x32. Optional pixels default OFF. The current status palette is used where meaningful; green is not used to imply output execution.

## Build and isolated test

Install Arduino-ESP32 3.x (IDF 5.x receive callback API), Adafruit GFX Library, Adafruit SSD1306 and Adafruit NeoPixel from Arduino Library Manager. Open ShowduinoPerformerInput/ShowduinoPerformerInput.ino. Select ESP32C3 Dev Module (or actual C3 board), USB CDC On Boot enabled where applicable. FQBN matching existing C3 node: esp32:esp32:esp32c3:CDCOnBoot=cdc,FlashMode=dio. No separate production repository libraries required. Arduino compilation has not yet been verified.

Flash two spare C3 boards, open serial at 115200, and use STATUS to obtain each station MAC. On each board enter PEER followed by the other board's MAC as printed. On the receiver enter MODE RX. On the controller enter MODE TX, COUNT 1 (or 2/3), OLED MINI (or 32/64/NONE), and RGB ON only if fitted. REBOOT each board to apply saved settings. Receiver starts locked every boot. Enter ARM on the receiver to permit bench button acceptance. A successful press logs ACCEPT on receiver and ACK on controller; no real cue is executed. LOCK and EMERGENCY simulate P4 gates; ARM explicitly changes the simulated gate. Use HELP for available commands and NAME A/B/C followed by a six-character maximum label.

## Acceptance checklist

- Cold boot with a held button produces no event; release then press.
- Test each switch and contact bounce with all three count settings.
- A press while unpaired, locked or disconnected is discarded.
- Receiver logs one acceptance per press; holding does not repeat.
- Simulated EMERGENCY blocks acceptance. Release and re-press after an explicit ARM.
- Unplug receiver; link expires, no queued event is replayed on return.
- Receiver reboot starts locked. Controller reboot requires a fresh link.
- Test mini viewport, 128x32, 128x64 and no OLED.
- Verify optional pixels, supply and signal levels.
- Test wireless range and interference, and measure press-to-ack latency.
- Compile and inspect serial logs before declaring even bench acceptance.

## Next phase: production integration (not implemented)

Use the repository's current 116-byte ShowduinoNodePacket protocol with a new performer role, rather than impersonating EMERGENCY or a Director. Add Comms routing and P4-owned identity approval, explicit show/session binding, button-to-action assignment, expiry, duplicate protection and authoritative acknowledgements. Add authenticated peer provisioning; this prototype is unencrypted and MAC filtering alone is not authentication. Bench protocol is deliberately distinct and must never be interpreted as a production command. Add Director discovery/status and Studio configuration once the P4 gate is tested.

Keep V1 as press-only; double, hold, release and toggle behaviour require explicit design for timing and fail-safe outputs. A production acknowledgement must distinguish receipt, accepted request and completed action. Never automatically retry an uncertain effect or replay stale requests. Emergency has priority, and performer input must never clear or bypass it. Independent certified venue safety systems remain required.

This folder is a development candidate, not a hardware-accepted release.
