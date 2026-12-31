# Claude Desktop Buddy for XIAO + OLED display
Generate application:

Framework: Arduino
Reference implementation: @file:REFERENCE.md

## Hardware

### MCU
Seeed XIAO EPS32-S3

### Display
0.96" OLED
SPI interface

### Buttons
2 x push buttons
Each button pulled up with 10K resistor
Debounced with .1 uf capacitor

## Wiring

### Display
|Role|OLED pin|XIAO pin|
|---|---|---|
|SCK|D0|D8|
|MOSI|D1|D10|
|RESET|RES|D1|
|DATA COMMAND|DC|D2|
|CHIP SEL|CS|D3|

### Buttons
|Role|XIAO pin|
|Approve|D4|
|Deny|D5|

## Buddy icon
Buddy icon should be minimal to fit the small screen.

## Text
Text should be minimal, but readable. Scroll if necessary

## Alerts
When attention is needed:
* flash the onboard LED
* Flash the screen

