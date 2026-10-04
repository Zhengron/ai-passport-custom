<p align="right">
  <a href="car-dodge.zh_CN.md">简体中文</a> · <strong>English</strong>
</p>

# Car Dodge Game — Development Notes

Development checkpoint for the offline car-dodge game on the FoloToy AI Passport.
Branch: `feature/car-dodge`.

## Status

| Check | Result |
| --- | --- |
| Build (ESP-IDF v5.5.3, ESP32-C3) | PASS |
| Host tests (`./tools/validate.sh --static`) | PASS |
| Device tests | PARTIAL — flashed and playable; see Unverified |

- Commit: `06bd305 feat(main): add 3-lane pixel-art car dodge game`
- Firmware: `build/FoloToy-AI-Passport-full.bin`, SHA-256
  `cd8475337da4c3c9d683f055a2575cd92231868aca58a23bb00b95e10ba5cdb5`,
  flash at offset `0x0`.

## Accepted requirements

- 3-lane obstacle dodging; move left/right; distance in metres is the score;
  hitting an obstacle ends the run.
- Two pixel-art car models: sports car / off-road car.
- Three difficulty speeds: slow / medium / fast.

## Controls (three-button device)

| Screen | Up / Down | OK short | OK long |
| --- | --- | --- | --- |
| Title | change focused row value | switch focus (car <-> speed) | start game |
| Game | move left / right | pause / resume | back to title |
| Game over | - | play again | back to title |

## Architecture

- `main/race_model.{h,c}` — pure game model (no ESP-IDF/LVGL): lanes,
  obstacles, spawning, collision, distance. Covered by `tests/test_race_model.c`
  (registered in `tools/validate.sh`).
- `main/race_ui.{h,c}` — redesigned UI: title (car + speed selection), game road
  canvas (I4 indexed), game-over screen. Pixel sprites are drawn programmatically,
  not stored as image assets.
- `main/main.c` — BSP init, input queue, LVGL timer game loop, NVS persistence.
- Reuses only BSP APIs (`bsp_display`, `bsp_button`, `bsp_battery`, `bsp_i2c`).
  The baseline demo menu / `ui_pixel` shell is not built (`main/CMakeLists.txt`).

## Persistence (NVS namespace `race`)

- `car` (u8): 0 = sports, 1 = off-road.
- `speed` (u8): 0 = slow, 1 = medium, 2 = fast.
- `best0` / `best1` / `best2` (u32): per-difficulty best distance.
- Degrades to RAM-only when NVS is unavailable; NVS is never erased.

## Speed -> step interval

- slow = 170 ms, medium = 125 ms (default), fast = 90 ms.

## Fonts (Chinese UI)

- `assets/fonts/app_font_16.c` / `app_font_28.c` generated with
  `lv_font_conv@1.5.3` from Noto Sans SC (OFL 1.1); generator:
  `assets/fonts/generate_fonts.mjs`.
- `app_font_16`: printable ASCII + 47 Chinese characters used by the UI.
- `app_font_28`: printable ASCII + 9 Chinese characters (titles + metre unit).
- `CONFIG_LV_TXT_ENC_UTF8=y` is set in `sdkconfig.defaults`.

## Build and flash (WSL Ubuntu, ESP-IDF v5.5.3)

```bash
source /root/esp/esp-idf-v5.5.3/export.sh
cd /root/ai-passport-game
./tools/validate.sh --static                 # host tests
idf.py build
idf.py merge-bin -o build/FoloToy-AI-Passport-full.bin
python3 tools/verify_firmware.py build
```

Flash (device enumerates as `COM5`):

```bash
python -m esptool --chip esp32c3 -p COM5 -b 460800 write-flash 0x0 build/FoloToy-AI-Passport-full.bin
```

The merged image resets NVS; to keep stored data use segmented flash
(bootloader @ `0x0`, partition-table @ `0x8000`, app @ `0x10000`).

## Environment notes

- Five `passport-*` skills installed under `D:\Claude\claudecode\.agents\skills\`.
- ESP-IDF v5.5.3 in WSL Ubuntu (`/root/esp/esp-idf-v5.5.3`), Python 3.12 via `uv`
  (`/root/.local/share/uv/python/cpython-3.12-linux-x86_64-gnu/bin`).
- ESP32-C3 native USB driver installed (`oem74.inf`); device enumerates as COM5.

## Gotchas

- LVGL I4 canvas buffer layout is `[palette][pixels]`; `db->data` points at the
  palette, so a hand-written fill must skip `LV_COLOR_INDEXED_PALETTE_SIZE(cf)`
  before memsetting pixels — otherwise the palette is cleared to black and the
  whole canvas renders black.

## Unverified / next steps

- Difficulty feel on the real device (slow/medium/fast build not yet flashed).
- NVS persistence across power loss (car / speed / per-difficulty best).
- Battery percentage rendering on the device.
- Long-run memory/heap stability.
- Optional: sound effects, difficulty also affecting obstacle density, per-car
  traits.

## Assumptions

- "Left/right" is mapped to Up/Down because the three-button device has no
  dedicated left/right keys.
- Score unit is metres (distance).
