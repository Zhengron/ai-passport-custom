[简体中文](pixel-highway.zh_CN.md) · **English**

# Pixel Highway

This document describes the original single-game branch. The current
[Pocket Suite](pocket-suite.md) branch integrates it into a shared menu and
persists its best distance; use the suite controls and build guide on that branch.

An offline three-lane obstacle game for the existing ESP32-C3 Passport BSP.
The application has its own vehicle selection, road, pause and collision screens.
The baseline hardware test files remain as references and are not linked.

## Controls and scoring

| Screen | UP | DOWN | OK | Hold OK |
| --- | --- | --- | --- | --- |
| Vehicle selection | Change vehicle | Change vehicle | Start | Selection |
| Driving | Left lane | Right lane | Pause | Selection |
| Paused | No action | No action | Resume | Selection |
| Collision | No action | No action | Retry same vehicle | Selection |

Sports and off-road vehicles differ visually, with equal collision dimensions
and speed for fair scoring. Driving distance in meters determines the result;
each obstacle completely passed adds one point. Collision ends the run immediately.
The best distance lasts for this boot only. There is no network or persistent
record format. The battery indicator uses BSP readings and shows `--%` on failure.

Difficulty increases every 150 meters, capped at eight increments. Each spawn
row has one or two obstacles and at least one open lane. The frame step is 20ms;
delays are capped at 100ms to prevent unplayable jumps after a blocked render.
Pause and selection freeze the simulation. A held OK first performs its press
action, then returns to selection at the BSP long-press threshold.

## Architecture and memory

Before this change, `main/main.c` ran a hardware test menu. Now CMake selects
`racer_app.c`, `racer.c` and `racer_render.c`, retaining BSP and its pin contracts.
The C-only state model and clipped renderer have no LVGL/ESP-IDF dependencies.
The renderer uses a 120×160 RGB565 buffer (38,400 bytes), enlarged exactly 2×
without antialiasing; sprites are layered bodywork, glazing, tires and shadows.
No full-size bitmap framebuffer, PSRAM, radio, audio or storage task is needed.
Button callbacks enqueue only. The LVGL timer owns game/UI mutations; initial
screen construction holds the BSP LVGL lock. Battery I2C polling runs separately.
The application uses a single lifetime screen/timer, avoiding page deletion races.

Chinese uses a licensed Source Han Sans SC 16px subset, bound explicitly on every
label. The generator checks all requested codepoints and a missing-codepoint
negative case. On-device font appearance, clipped corners and motion remain
physical acceptance checks.

## Local environment and validation

Dependencies are kept under `.tools`, and five reviewed Passport skills under
`.agents/skills`; installation copied files without modifying global configuration.
Source and installed skill hashes were compared. The native Windows gate is
`python test_runner.py`; the upstream POSIX gate remains `tools/validate.sh`.
Build with ESP-IDF 5.5.3 only. `tools/build_racer.ps1` activates project paths,
builds an isolated configuration, merges, verifies and archives the image.
Firmware and compiler output under `build`/`.tools` are not committed.

## Device acceptance / pending checks

Local validation on 2026-10-10: Build PASS (ESP-IDF 5.5.3); Host tests PASS
(native Windows equivalent of the shared static/firmware gates, 21 explicit
platform-dependent skips); Device tests NOT RUN. Actionlint and real LVGL
9.5.0 screens pass, including the 149-glyph inventory and negative case.
Game C line coverage is 100%; branch outcomes are 95.45% for the model, 95%
for drawing and above 95% for the application UI. Coverage scope is these
three game C files; no device timing claim follows from host coverage.
Only Intel AMT SOL COM3 was enumerated, which is not a Passport target.

- Verify both vehicle silhouettes, all three obstacles and road pixel detailing.
- Check every Chinese label, pause, result and seven-digit distance layout.
- Test immediate left/right movement, lane clamps, collision and passed points.
- Pause for 30 seconds: distance must remain unchanged, then resume normally.
- Observe 30 minutes of play, free heap, largest block and sustained frame time.
- Reboot: best distance resets; unavailable battery must not prevent playing.
- Flash only after explicit approval of port, image identity and data impact.

Web smoke testing is not applicable to the device firmware; a browser preview
is not supplied. `build/host/screens.png` is a contact sheet from actual LVGL
rendering and cannot validate the real display, buttons or memory timing.
