# SAMTV — Samsung Smart TV IR remote for the M5Stack Cardputer

Turns a Cardputer (ESP32-S3, 240×135 screen, 56-key keyboard, IR LED on GPIO44) into a
fast Samsung TV remote with a keyboard-first "smart" button layout, discrete input
macros, auto-repeat/hold gestures and a quick-drawing three-page UI.

```
REMOTE page                         SMART page                         KEYS page
┌──────────────────────────────┐    ┌──────────────────────────────┐    ┌──────────────────────────────┐
│ SAMTV  REMOTE      ●● ○  ● ▮▮ │    │ SAMTV  SMART      ○● ○  ● ▮▮ │    │ SAMTV  KEYS       ○ ○●  ● ▮▮ │
│ ┌───┐                        │    │ ┌──────┐┌──────┐┌──────┐┌───┐│    │ NAV / TV    MEDIA / APPS  ...│
│ │ ↑W│   ┌──────┐ ┌──┐┌──┐    │    │ │HDMI 1││HDMI 2││HDMI 3││HDMI││    │ W  UP       G  GUIDE        ...│
│ ├───┤   │VOL + =│ │PWR P││MUTE│   │ │fn+1  ││fn+2  ││fn+3  ││fn+4││    │ A  LEFT     I  INFO         ...│
│ │←A│OK│→D│ ├──────┤ ├──┤├──── ┤  │ │ ...  ││ ...  ││ ...  ││ ... ││    │ S  DOWN     T  TOOLS        ...│
│ └───┘   │VOL - -│ │HOME H││BACK│   │ │NETFLIX│PRIME ││AMBIENT│BROWSER│  │ ...                          │
│ │ ↓S│   ├──────┤ ├──┤├──── ┤     │ │ ...                                  │
│ └───┘   │CH +  .│ │SRC X││MENU│   ...                                        │
│ INFO I EXIT E LIST L │CH - ,│ │PLAY K││GUIDE G│   (see screenshots in docs/) │
└──────────────────────────────┘    └──────────────────────────────┘    └──────────────────────────────┘
```

## Features

- **Samsung32 IR transmitter** — 38 kHz carrier on GPIO44, Samsung TV address `0x07`,
  codes verified against Flipper-IRDB captures of Samsung remotes (`BN59-01315B`,
  `BN59-01358C`, `Samsung_TV_Full`). Works with any Samsung TV that accepts standard
  Samsung remote codes.
- **Keyboard-first button assignments** (see table below): WASD D-pad, `-`/`=` volume,
  `,`/`.` channel, letters for TV functions, `0–9` channel entry.
- **Smart layers**
  - `fn` layer: discrete HDMI 1–4 inputs, discrete power off, legacy power, ambient
    mode, Prime Video, browser, picture/sound modes, e-manual.
  - `opt` layer: teletext colour keys (red/green/yellow/blue).
- **Smart gestures**
  - Hold `P` → legacy power code (`0x02`, for older TVs that ignore `0xE6`).
  - Hold `BSP` → Exit (tap is Back).
  - Tap/hold keys (`P`, `BSP`) decide when released: a short press sends the tap
    code on release, a hold (600 ms) sends only the hold code — never both, so a
    long press on `P` can't toggle the TV off and straight back on.
  - Hold arrows / volume / channel / seek → auto-repeat with acceleration.
  - Type channel digits → on-screen pending channel `CH 123_` with countdown bar,
    auto-confirmed with `OK` after 1.3 s; `BSP` (Back) or `E` / hold `BSP` (Exit)
    cancel the entry, any other key confirms it first. A 5th digit confirms the
    first four and starts a new entry.
- **Fast screen UI** — one `M5Canvas` sprite blitted in a single SPI push; redraws
  only when state changes or during short animations (pressed-key flash, IR activity
  LED, command toast, channel countdown). 240×135 px: `REMOTE` (visual remote mirror),
  `SMART` (4×4 tile grid for discrete inputs / apps / modes / colours), `KEYS`
  (cheat-sheet columns generated from `src/keymap.cpp`).
- **Top bar** — page title (or last command toast / pending channel), page dots,
  IR activity LED, battery gauge.

## Button assignments

Base layer (`src/keymap.cpp` is the single source of truth):

| Keys | Action | Samsung code |
|---|---|---|
| `W` `A` `S` `D` | Up / Left / Down / Right (repeat) | `60` `65` `61` `62` |
| `Space` / `Enter` | OK | `68` |
| `BSP` (hold) | Back (`58`) / **Exit** (`2D`) | `58` / `2D` |
| `P` (hold) | Power (`E6`) / **legacy power** (`02`) | `E6` / `02` |
| `M` | Mute | `0F` |
| `H` | Home / Smart Hub | `79` |
| `X` | Source | `01` |
| `O` | Menu / Settings | `1A` |
| `E` | Exit | `2D` |
| `T` | Tools | `4B` |
| `G` | Guide | `4F` |
| `I` | Info | `1F` |
| `=` / `-` | Volume + / − (repeat) | `07` / `0B` |
| `.` / `,` | Channel + / − (repeat) | `12` / `10` |
| `Q` | Previous channel | `13` |
| `L` | Channel list | `6B` |
| `K` | Play / Pause | `B9` |
| `R` / `F` | Rewind / Fast-forward (repeat) | `45` / `48` |
| `;` | Stop | `46` |
| `N` | Netflix | `F3` |
| `Z` | Sleep | `03` |
| `C` | Subtitles / CC | `25` |
| `0`–`9` | Channel digits (auto-OK) | `11 04 05 06 08 09 0A 0C 0D 0E` |
| `Tab` / `]` / `[` | Next / next / previous page | — |

`fn` layer:

| Keys | Action | Code |
|---|---|---|
| `fn`+`1`…`4` | HDMI 1 / 2 / 3 / 4 (discrete) | `E9` `BE` `C2` `C5` |
| `fn`+`0` | Power off only | `98` |
| `fn`+`P` | Legacy power | `02` |
| `fn`+`H` | Ambient mode | `F6` |
| `fn`+`N` | Prime Video | `F4` |
| `fn`+`I` | Internet browser | `37` |
| `fn`+`O` | Picture mode | `28` |
| `fn`+`M` | Sound mode | `2B` |
| `fn`+`T` | E-Manual | `3F` |

`opt` layer: `opt`+`1`…`4` → Red `6C`, Green `14`, Yellow `15`, Blue `16`.

## Build & flash

Requirements: PlatformIO Core, `espressif32` platform (Arduino core 2.x) and the
Cardputer on native USB (`VID_303A:1001`, COM port).

```sh
pio run -e cardputer                          # build
pio run -e cardputer -t upload --upload-port COM4
```

The board is a custom `boards/m5stack-cardputer.json` (StampS3 = ESP32-S3FN8, 8 MB
flash, no PSRAM) with `ARDUINO_USB_MODE=1` + `ARDUINO_USB_CDC_ON_BOOT=1` so `Serial`
is the USB-Serial/JTAG console.

Keyboard and screen tested on a Cardputer ADV (TCA8418 keyboard); `M5Cardputer`
picks the keyboard reader for the original Cardputer or the ADV automatically.

> If the board stays in ROM download mode after flashing (`boot:0x3 DOWNLOAD` on the
> serial console), release the `G0` button and power-cycle or tap Reset — a reset
> with `G0` held always re-enters download mode. `tools/flash.py` recovers from this
> with a watchdog reset.
>
> Opening the port with pyserial's defaults (DTR/RTS asserted, then cleared) is the
> USB-Serial/JTAG reset sequence: it reboots the firmware and can drop it into
> download mode. The tools open the port through `open_port()` in
> `tools/readshot.py`, which sets both lines low before opening; do the same in
> your own scripts.

## Layout

```
src/config.h          name / version constants
src/actions.h/.cpp    Action enum + Samsung code table (single source for labels/codes)
src/samsung_ir.h/.cpp Samsung32 sender via Arduino-IRremote (IR LED GPIO44)
src/keymap.h/.cpp     key bindings (base/fn/opt layers, hold actions) + KEYS page data
src/input.h/.cpp      key normalization (raw matrix codes) + synthetic key injection
src/remote.h/.cpp     edge/layer dispatch, long-press, auto-repeat, channel entry
src/ui.h/.cpp         M5Canvas UI: REMOTE / SMART / KEYS pages, top bar, RLE screenshot dump
src/debug_console.h/.cpp  USB-serial dev console + logf()
src/main.cpp          setup/loop wiring
tools/readshot.py     screenshot over serial -> PNG
tools/e2e_test.py     end-to-end test over serial (keys -> TX codes -> UI -> screenshots)
docs/                 captured screenshots
```

## Developer serial console

The firmware exposes a small line-based console on the USB-Serial/JTAG port
(`115200`, works at any baud since it is native USB):

| Command | Effect |
|---|---|
| `ping` | replies `PONG` |
| `info` | `INFO SAMTV 1.0.0 page=… battery=… tx=… bindings=… display=240x135 frames=…` |
| `keys` | prints every binding (`MAP fn+1 -> HDMI 1`) |
| `keylog on\|off` | logs physical keyboard changes: `HW +<ms> raw=<n> fn=… opt=… keys=…` |
| `tap <combo>` | injects a key press: `tap w`, `tap fn+1`, `tap opt+2`, `tap space`, `tap bsp` |
| `hold <combo> <ms>` | injects a held key: `hold = 900` (drives repeat / long-press) |
| `page <0-2>` | switch UI page |
| `shot` | dumps the live canvas as RLE RGB565 (`SHOTBEG … SHOTEND`) |

Every IR transmission logs a line: `TX <NAME> 0x<CODE>` (plus `repeat`, `ch-commit`,
`ch=<buffer>` markers).

## Tests

```sh
python tools/e2e_test.py COM4 --shots docs/shots
```

Drives the real firmware on the board through the serial console: boots, checks the
keymap table, taps every base/fn/opt binding and compares each transmitted Samsung
code, verifies digit entry + auto-commit + cancel, hold-repeat cadence, long-press
actions (hold sends only the hold code, short press fires on release), page
switching, that the UI does not redraw while idle, and captures screenshots of every
page plus the toast and channel-entry states.

## IR code provenance

Samsung32 codes were cross-checked against the Flipper-IRDB Samsung TV captures
(`TVs/Samsung/Samsung_BN59-01315B.ir`, `Samsung_BN59-01358C.ir`, `Samsung_BN59-01333C.ir`,
`Samsung_TV_Full.ir`). Modern remotes use `0xE6` for power; older TVs accept `0x02`
(available via hold `P`, `fn`+`P`). HDMI 1–4 discrete codes come from `Samsung_TV_Full.ir`.
