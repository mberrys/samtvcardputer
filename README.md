![Samsung universal TV remote for M5Stack Cardputer](docs/hero.png)

# Samsung universal TV remote for Cardputer

Turn your M5Stack Cardputer into an infrared remote for Samsung TVs. No pairing, Wi-Fi or setup on the TV: point it and press a key.

## Install

1. Install [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html).
2. Connect the Cardputer by USB.
3. Download and flash the firmware:

   ```sh
   git clone https://github.com/mberrys/samtvcardputer.git
   cd samtvcardputer
   pio run -t upload
   ```

If the screen stays blank after flashing, let go of `G0` and turn the Cardputer off and on.

## Use

Point the Cardputer's infrared LED at the TV.

| Key | Does |
|---|---|
| `P` | Power |
| `W` `A` `S` `D` | Move |
| `Space` or `Enter` | OK |
| `Backspace` | Back (hold to exit) |
| `H` | Home |
| `-` `=` | Volume down / up |
| `,` `.` | Channel down / up |
| `M` | Mute |
| `X` | Source |
| `0`–`9` | Enter a channel number |
| `fn` + `1`–`4` | HDMI 1–4 |
| `Tab` | Next screen |

**Power not working?** Hold `P` for a moment. That sends the code older Samsung TVs use.

## Screens

Press `Tab` to switch between them. The last one lists every shortcut, so there's nothing to memorize.

| Remote | Smart | Keys |
|:---:|:---:|:---:|
| ![Remote screen with arrows, volume, channel and power](docs/shots/page0_remote.png) | ![Smart screen with HDMI inputs, apps and color keys](docs/shots/page1_smart.png) | ![Keys screen listing every shortcut](docs/shots/page2_keys.png) |
| Everyday controls | Inputs, apps and modes | Every shortcut |

## More

- [Development notes](docs/DEVELOPMENT.md): all key codes, code layout, serial console and tests
- [MIT license](LICENSE)

Not affiliated with Samsung or M5Stack.
