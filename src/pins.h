#pragma once
#include <Arduino.h>

// SCK (D8) and MOSI (D10) are the XIAO's default hardware SPI pins, so the
// display driver picks them up without being told.
constexpr uint8_t PIN_OLED_RST = D1;
constexpr uint8_t PIN_OLED_DC  = D2;
constexpr uint8_t PIN_OLED_CS  = D3;

// Buttons short to ground; a 10K resistor pulls each one up.
constexpr uint8_t PIN_APPROVE = D4;
constexpr uint8_t PIN_DENY    = D5;

// The XIAO's user LED is wired to 3V3: LOW turns it on.
constexpr uint8_t PIN_LED = LED_BUILTIN;
constexpr uint8_t LED_ON  = LOW;
constexpr uint8_t LED_OFF = HIGH;
