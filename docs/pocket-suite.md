[简体中文](pocket-suite.zh_CN.md) · **English**

# Passport Pocket Suite

This document records the original offline edition. The new integrated variant
is described in [Network Pocket Suite](network-suite.md); previous BIN files are retained.

One offline firmware contains an animated home screen and seven applications:
Pixel Highway, fruit slots, Gomoku, 2048, dice, flashcards and a Pomodoro timer.
It implements the selected play ideas independently, with original code/art and
24 original English cards. It does not use the EDC account, GCOIN or cloud APIs.

## Controls

Input diagnosis: for 60 seconds after boot, the services worker emits `INPUT`
once per second with `adc_mv`, `received`, `dropped`, `applied` and `frames`.
Hold each physical key for two seconds during serial observation. An ADC error
is reported as -1. Compare measurements to BSP voltage windows; do not infer
new thresholds from host tests. Logging then stops automatically.

Startup explicitly enables the BSP backlight after the screen and frame timer
are ready. The October 14 repair corrects the application's omitted enable;
the BSP intentionally initializes PWM at zero. Native and WSL host checks can
verify this call contract, but visible illumination requires device acceptance.


Hold OK from an application to return to the menu. Hold OK in the menu to
return home. Single OK actions use the BSP click event, leaving double-click
and long-press distinct; UP/DOWN use immediate press events.

| Page | UP / DOWN | OK | Double OK |
| --- | --- | --- | --- |
| Home | Rocket, planet, saucer or cat theme | Open app menu | Set date/time |
| Menu | Select one of seven apps | Enter | No action |
| Date/time | Adjust selected year/month/day/hour/minute | Next field, then save | No action |
| Cars | Choose vehicle or steer left/right | Start, pause, resume or retry | Return to vehicle selection |
| Fruit slots | Select stake 1/5/10 while idle | Spin three reels | Refill to 100 if stake exceeds remaining points |
| Gomoku | Move on the current horizontal/vertical axis | Place a black stone; restart after result | Change cursor axis |
| 2048 | Choose left/right/up/down direction | Move and merge | Start a new board |
| Dice | Choose one to three dice while idle | Roll and settle | No action |
| Flashcards | Forgotten / remembered after revealing answer | Flip word/answer | Skip to next card |
| Pomodoro | Choose 15/25/45 minutes while paused in focus mode | Start/pause/resume | Stop and reset focus cycle |

The footer gives the primary controls; hold OK is shared across applications.
Date/time editing is canceled by hold OK. There is no confirmed battery-backed
RTC contract, so the clock starts uncalibrated after reboot. After manual
calibration it advances from monotonic uptime, including month/leap-year rolls.
No guessed date is shown as a calibrated real clock. The editor supports 2026–2099.

## Rules and saved data

- Cars retain the original three lanes, two vehicles, obstacle rendering,
  distance scoring, collision and safe-lane generation. Returning to the menu
  pauses the run. Steering is consumed before collision detection.
- Slots spend only local fictional points. Three matching fruits pay 5/4/8/20
  times the stake; any pair pays 2 times. A spin settles once, even if the
  player leaves the page. Animation does not change the preselected result.
- Gomoku uses a 15×15 freestyle board, black first, five or more in any of four
  axes wins. The computer takes immediate wins, blocks immediate threats, then
  uses line/center heuristics. This is a local opponent, not an online match.
- 2048 merges a tile once per move, adds a random 2/4 only after a changed move,
  detects dead boards and permits continued play after 2048. Values at 65536
  and above use `2^n` so text fits; merges cap at 2^30 and score saturates safely.
- Dice return values 1–6, with a short rolling animation and total points.
- Flashcards contain 24 beginner words and examples. Forgotten words reset
  their box; remembered words advance up to box four. Review scheduling uses
  encounter intervals 1/3/7/15/31 and persisted review counts, not calendar time.
- Pomodoro alternates the selected focus duration with a five-minute break.
  It continues in other apps, counts completed focus sessions, carries elapsed
  time across transitions, and gives a screen banner and 200ms synthesized tone.
  Audio failure leaves a screen indication; a subsequent successful tone clears it.
  Each alarm explicitly wakes the BSP codec before format setup and suspends it
  afterward, so the second alarm is covered rather than only the first boot tone.

NVS namespace `pocket_suite`, blob `profile`, magic `0x50535331` stores theme,
fictional points, race/2048 best scores, completed focus sessions, review count,
card boxes and due encounter counts. It does not save running games, a live
countdown or calibrated wall time. Invalid lengths/magic/ranges are rejected
without partially applying a profile. NVS initialization never erases existing
data on failure. Changes are coalesced every 500ms, written by a worker and
committed; write failure is visible and retried at five-second intervals.
Very recent progress can be lost on power interruption before commit completes.

## Architecture and memory

Before this change, the derivative linked only `racer_app.c`. CMake now selects
`suite_app.c`, the pure `suite.c` model, `suite_render.c`, `flashcards.c` and the
unchanged race model/renderer. Hardware access still uses BSP pin/bus/drivers.
The original race application remains as a reference and a regression target.

The suite keeps one screen, one LVGL timer, one 120×160 RGB565 buffer (38,400
bytes), one model and a fixed pool of 20 labels. It does not create/delete a
screen or timer per game. Buttons only queue events; the LVGL timer owns state
and widgets, while a shared worker handles battery, NVS and alarm audio.
Initialization holds the LVGL lock. No slow I2C/storage/audio work runs in
the button callback or LVGL frame callback.

The BSP retains its 40-row RGB565 draw buffer (19,200 bytes). A native test with
the same partial-render buffer exposed the old 24KiB LVGL budget as inadequate
for image transformation and labels. This application budgets 64KiB for LVGL,
with fail-fast fixed-pool host regression. Radio initialization is absent and
Bluetooth is disabled. No PSRAM or full-screen image framebuffer is required.
Actual system heap, stack high-water marks and sustained frame rate remain
device acceptance measurements; host pool checks do not establish those results.

All Chinese literals and punctuation plus ASCII are collected by
`tools/generate_racer_font.py` into the licensed Source Han Sans SC 16px subset.
Chinese widgets bind that font explicitly; numeric clocks and English word
titles use Montserrat 20. Host tests call actual LVGL glyph callbacks for the
complete inventory and a missing-glyph negative case, render all pages and
assert visible-label bounds. Generated firmware/debug artifacts stay ignored.

## Build and acceptance

Use `.tools/venv/Scripts/python.exe test_runner.py` for the native Windows
equivalent of the upstream static/host gates, plus actual LVGL UI and coverage.
The upstream `tools/validate.sh` retains the pure suite test on POSIX hosts.
`tools/build_racer.ps1` uses ESP-IDF 5.5.3 and a new isolated `build/pocket`
configuration so the old 24KiB local config cannot override the 64KiB defaults.
It builds, merges, validates offsets/partitions, and archives matching ELF/MAP.

Generated visual QA: `build/host/suite-screens.png`. Coverage summary:
`build/coverage/summary.json`, with a 90% line and branch-outcome gate for each
of the six race/suite executable C sources. The card file contains constant data.

Device tests require explicit approval of port, exact image identity and data
impact. A merged image is flashed at `0x0`; do not erase the entire chip.

Validation on 2026-10-13: Build PASS (ESP-IDF 5.5.3); Host tests PASS, with
21 upstream platform-dependent skips. All six race/suite executable C files
reach 100% line coverage and at least 95% branch-outcome coverage. Real LVGL
checks cover 331 glyphs, all app/theme pages, and NVS/audio fault paths.
The native 64KiB pool has 60,960 usable bytes, 41,760 free after the regression,
and a 20,848-byte peak. Native allocator metadata and pointer sizes differ
from ESP32-C3, so these values are a host regression, not device heap readings.
Device tests NOT RUN: only Intel AMT SOL COM3 was enumerated, not a Passport.

## Remaining device acceptance

- Verify the USB target and all Chinese labels at the physical rounded screen edges.
- Exercise single/double/held OK, every app switch, Gomoku axis selection and 2048 directions.
- Run a complete focus/break cycle while driving; observe banner and audible tone.
- Test NVS profile persistence after completed writes; verify no unexpected reset.
- Measure system free heap, largest block, both task stacks and 30-minute play stability.
- Check battery failure and disconnected audio degradation on the intended board.

No web server is part of this firmware, so an HTTP smoke test is not applicable.
