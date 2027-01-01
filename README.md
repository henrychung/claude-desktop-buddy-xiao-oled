# Claude Desktop Buddy: XIAO + OLED

A small desk display for the Claude desktop app. It shows what Claude is doing
and lets you approve or deny permission prompts with two buttons.

![Screens](docs/screens.png)

## Parts

- Seeed XIAO ESP32-S3, with its antenna attached
- 0.96" 128x64 OLED, **SPI** version (7 pins), SSD1306
- 2 push buttons, 2 x 10K resistors, 2 x 0.1 uF capacitors

## Wiring

| OLED | XIAO |
| --- | --- |
| GND | GND |
| VCC | 3V3 |
| D0 (SCK) | D8 |
| D1 (MOSI) | D10 |
| RES | D1 |
| DC | D2 |
| CS | D3 |

| Button | XIAO |
| --- | --- |
| Approve | D4 |
| Deny | D5 |

Each button connects its pin to GND. The 10K resistor goes from the pin to 3V3,
and the capacitor from the pin to GND.

## Build and flash

Needs [PlatformIO](https://platformio.org).

```bash
pio run -t upload
```

If the board isn't found, hold BOOT while plugging it in and try again.

If the picture is shifted by 2 pixels, the panel is an SH1106: uncomment
`-DOLED_SH1106` in `platformio.ini`.

## Pair

1. In Claude, choose **Help > Troubleshooting > Enable Developer Mode**.
2. Choose **Developer > Open Hardware Buddy...** and click **Connect**.
3. Pick the `Claude-XXXX` name shown on the OLED.
4. Type the six-digit code from the OLED.

It reconnects by itself after that.

## Use

- When Claude needs you, the screen and the onboard LED flash once a second.
- Press **Approve** or **Deny** to answer. Approve allows that one request only.
  Presses in the first half second of a prompt are ignored.
- "Answer on desktop" means Claude is waiting for something the buttons can't
  answer, such as a question.
- Long text scrolls. Characters the font lacks appear as `?`, and prompts over
  512 characters end in `...`.
- The display dims after a minute without activity.

### Mood and stats

Hold **Approve** for about half a second to open the mood page. Press it again
for the stats page, and once more to close. **Deny** closes either page, and so
does 15 seconds without a press or anything that needs your attention.

- **Mood** goes up when you approve quickly and down when you deny a lot.
- **Fed** fills as Claude writes tokens. Every 50,000 is a level.
- **Tokens** counts only what Claude wrote while the buddy was connected.
  **Today** comes from the desktop app and covers everything since midnight.

Totals survive a restart, apart from up to 5,000 recent tokens.

Folder drops in the Hardware Buddy window aren't supported.

## Test without Claude

The board accepts the same messages over USB. Open `pio device monitor` and
paste this line to see a prompt:

```json
{"total":1,"running":0,"waiting":1,"msg":"approve: Bash","prompt":{"id":"test","tool":"Bash","hint":"rm -rf /tmp/foo"}}
```

A button press prints the reply. The board goes back to "Not connected" after
30 seconds without a message.

## Credits

The BLE code is adapted from claude-desktop-buddy (MIT, see
`LICENSE-claude-desktop-buddy`). The protocol is in [REFERENCE.md](REFERENCE.md).
