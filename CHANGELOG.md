[简体中文](CHANGELOG.zh_CN.md) · **English**

# Local application changelog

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
