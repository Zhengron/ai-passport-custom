<p align="right">
  <a href="README.zh_CN.md">简体中文</a> · <strong>English</strong>
</p>

# Assets

This directory stores reusable fonts, images, music, and sound effects, organized by asset type.

Keep each asset in the matching subdirectory and document its destination, naming, integration method, and source/license. Do not mix binary assets with Markdown documentation.

## Fonts

Pixel Highway uses `fonts/racer/SourceHanSansSC-Regular.otf` from Adobe's
[Source Han Sans release](https://github.com/adobe-fonts/source-han-sans/tree/release/OTF/SimplifiedChinese),
under the included SIL OFL 1.1 `fonts/racer/LICENSE.txt`.
`python tools/generate_racer_font.py` uses Pillow 11.3.0 and fontTools 4.60.1
to generate the 16px, 1bpp LVGL font `racer_font_16.c` and inventory `glyphs.txt`.
Source SHA256: `f1d8611151880c6c336aabeac4640ef434fa13cbfbf1ffe82d0a71b2a5637256`.
The shared subset now includes Pocket Suite labels, punctuation and original
flashcard meanings. All fixed Chinese UI text and printable ASCII is included; only the small
subset enters firmware, while the licensed source remains reproducible.

Store reusable font files and generated font sources in `fonts/`.

- Use descriptive names that include the family, weight, size, and format when relevant.
- Document the source, license, character range, conversion command, and expected destination.
- Check Flash and internal-RAM impact before adding a font; the ESP32-C3 has no PSRAM.
- Do not commit fonts whose license does not permit redistribution.

The network edition contains 22,130 exact glyphs. The generator also writes `main/network_glyphs.h` so online text is checked against actual font coverage. Glyphs use the licensed 16px, 1bpp Source Han source and reside in Flash. Source license and hash remain intact.

## Images

Store reusable source images and generated display assets in `images/`.

| File | Dimensions and format | Use and source |
| --- | --- | --- |
| [`images/home.jpg`](images/home.jpg) | 3840 × 2160, JPEG | Product hero image embedded in both project README files to foreground AI Passport and its open, maker-oriented identity. |
| [`images/readme-hardware-specs.png`](images/readme-hardware-specs.png) | 2172 × 724, PNG RGBA | Optional technical infographic retained as a reference asset; it is no longer used as the homepage hero. Generated for this repository with the built-in image generation tool on 2026-09-17; the six labels and values were checked against the documented hardware contract. |
| [`images/logo-wordmark.png`](images/logo-wordmark.png) | 1648 × 336, PNG RGBA | Transparent black wordmark extracted from the repository's original `images/logo.png`; embedded in both project README files for light backgrounds. |
| [`images/logo-wordmark-dark.png`](images/logo-wordmark-dark.png) | 1648 × 336, PNG RGBA | White version of the extracted wordmark, used by the README `<picture>` element when GitHub is in dark mode. |

- Use descriptive names and document dimensions, pixel format, conversion steps, and destination.
- Prefer formats suitable for the 240 × 320 RGB565 display and account for Flash and internal RAM.
- Preserve editable sources where licensing permits, and record the source and license.
- Never commit device QR secrets, credentials, or personal data in images.

## Music and sound effects

Store reusable music and sound-effect sources in `music/`.

- Document the source, license, sample rate, bit depth, channels, conversion command, and destination.
- Prefer 16 kHz, 16-bit mono PCM when it matches the current BSP audio path.
- Check Flash and internal-RAM cost before embedding audio; stream or chunk long recordings.
- Do not commit media without redistribution permission.

## Phonetic font supplement

Noto Sans variable TTF from the official google/fonts `ofl/notosans` directory,
SIL OFL 1.1; see `fonts/racer/NotoSans-OFL.txt`. SHA256: `bfb7bb691513f12e734dc346c03a03f784912432d7e3fa8e56efcf906fe86b3d`.
The generator supplements Source Han with Latin/IPA/modifier/combining outlines,
and renders IPA at 16px into the shared 1bpp LVGL font. No raster AI generation.
Source: https://github.com/google/fonts/tree/main/ofl/notosans
