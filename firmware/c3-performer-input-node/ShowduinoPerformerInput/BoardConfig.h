#pragma once
#include <Arduino.h>

// Proposed ESP32-C3 pins: A and I2C match the Emergency Node source.
// B/C and RGB are new, unverified assignments. Avoid C3 strapping pins 2/8/9.
constexpr uint8_t BUTTON_PINS[] = {4, 7, 3};
constexpr uint8_t OLED_SDA = 5, OLED_SCL = 6, RGB_PIN = 10;
constexpr uint8_t OLED_ADDR = 0x3C, RADIO_CHANNEL = 1;
constexpr uint32_t DEBOUNCE_MS = 30, HELLO_MS = 400, LINK_MS = 1500, ACK_MS = 800;
constexpr uint8_t MAX_BUTTONS = 3;
enum DisplayProfile : uint8_t { NONE, MINI, WIDE32, FULL64 };
