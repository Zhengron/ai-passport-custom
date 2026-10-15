[简体中文](CHANGELOG.zh_CN.md) · **English**

# Local application changelog

## 2026-10-15 — Verse-aware poetry layout

- Preserve five/seven-character sentences and variable-length ci clauses by
  breaking on Chinese/ASCII sentence punctuation; wrap only overwide clauses.
- Infer unambiguous unpunctuated five-character text independently of attribution.
- Add pure boundary/pagination tests and real LVGL five/seven/ci previews.
- Affected: network formatter/header, model/UI tests, preview tool and bilingual docs.
- Validation: complete host gate, font/layout/pool and coverage; device test pending.

## 2026-10-15 — Weather, poetry and phonetics

- Default weather to one dated forecast day with a large shaded pixel icon.
- Wrap poetry after seven characters, keeping sentence punctuation with the verse;
  preserve all text/source through six-line pages.
- Add British IPA to 24 offline cards and optional imported-card phonetics;
  migrate previous cached packs and retain review data. Include licensed Noto Sans.
- Affected: suite rendering/UI/cards, network schema/cache, font generator/assets,
  sample phone import, model/UI regression tests and network documentation.
- Validation: complete native host gate, real LVGL/font/32KiB pool, legacy-cache,
  malformed/oversized IPA and poetry boundaries; physical display remains pending.

## 2026-10-15 — Four network applications

- Retain the existing suite and add automatic SNTP/world time, original pixel
  weather, paginated quote history and downloadable/phone-imported flashcards.
- Adapt upstream BLUFI security, add on-demand provisioning and a three-minute
  PIN-protected phone configuration/import page, separate NVS caches and bounded
  verified HTTPS. Do not depend on the unreachable dictionary API.
- Expand exact font coverage to 21,558 glyphs; incoming text is checked against
  the font inventory. A tested 32KiB network LVGL pool leaves more radio RAM.
- Affected: suite menu/UI/rendering, network model/worker/security, configuration,
  font generator/assets, host fault/coverage tests, independent build and docs.
- Native complete gate and WSL parser/adapter tests pass; changed executable
  sources exceed 90% line/branch coverage. Desktop weather/quote probes return
  200; physical provisioning/network/heap/battery acceptance remains pending.
- Output a uniquely named network BIN and matching archive; preserve previous
  stable and diagnostic BIN files without changing their hashes.

## 2026-10-14 — Bounded input diagnostics

- The connected device boot log matches `e527f97` and reports successful button
  initialization. All keys remain unresponsive according to the user; cause is
  unconfirmed without measured ADC/event data.
- Add one-second input diagnostics during the first 60 seconds: calibrated ADC
  voltage, received/dropped/applied keys and UI frame count. Serial output stays
  in the services worker; callbacks only update atomic counters and enqueue.
- Affected: `main/suite_app.c`, host stubs and suite application regression.
  No BSP thresholds, pin assignments or input rules change.

## 2026-10-14 — Startup backlight repair

- Enable the BSP backlight at 100% after the suite screen and frame timer are
  ready. BSP initialization starts PWM at zero; the application omitted the
  explicit enable, leaving the flashed device dark.
- Add successful/failed startup regression checks in
  `tests/racer_host/test_suite_app.c` and the BSP host declaration.
- Windows complete host gate passes, including 64KiB LVGL pool and coverage;
  physical display acceptance remains pending device access.

## 2026-10-13 — Passport Pocket Suite

- Combine the existing car game with local fruit slots, 15×15 Gomoku AI,
  2048, one-to-three dice, 24 original spaced-review flashcards and a background
  Pomodoro timer under a redesigned menu and four animated home themes.
- Add manual date/time calibration, local virtual points, guarded NVS profiles,
  async save retry, audible/screen timer reminders and failure degradation.
- Keep BSP drivers and the original car branch; use a fresh `build/pocket`
  config, disable Bluetooth and budget a tested 64KiB LVGL pool without PSRAM.
- Affected: `main/suite*`, `main/flashcards.c`, component/default configuration,
  shared font assets/generator, host/core/UI/memory tests, validation/build tools,
  paired application/asset documentation and this local history.
- Validation: ESP-IDF 5.5.3 build and merged-image gate; complete native host
  gate (21 upstream platform skips), real LVGL with 331 glyphs and bounded
  layouts, NVS/audio faults, six C files at 100% lines and at least 95% branch
  outcomes, and fixed 64KiB pool regression. Device tests remain NOT RUN.

## 2026-10-10 — Pixel Highway

- Add an offline three-lane game with sports/off-road pixel vehicles, shaded
  road and cone/barrier/rock sprites, steering, pause, collision and retry.
- Rank by distance, count passed obstacles, retain best distance for this boot;
  increase difficulty while keeping an open lane in every spawn row.
- Replace the linked hardware demo menu with application-owned Chinese screens,
  fixed HUD/footer, battery fallback and a licensed 149-glyph font subset.
- Files: `main/racer*`, `main/CMakeLists.txt`, `assets/fonts/racer`, paired asset
  and application docs, `tests/test_racer.c`, `tests/racer_host`, `test_runner.py`,
  font/build/coverage/preview tools, shared validation and Windows test fixes.
- Validation: ESP-IDF 5.5.3 build and merged-image/layout/debug-archive checks;
  native C/RTOS tests, 108 Python tests (21 platform skips), Actionlint 1.7.12,
  real LVGL 9.5.0 offscreen UI and all 149 glyphs with a negative case.
  All three game C sources have 100% line coverage and more than 95% branch
  outcome coverage. USB device tests remain pending explicit flash approval.
- Keep upstream `docs/CHANGELOG*` unchanged. This root log records the local
  derivative as explicitly required by the development instructions.
