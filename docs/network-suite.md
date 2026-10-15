[简体中文](network-suite.zh_CN.md) · **English**

# Network Pocket Suite

The previous games, local flashcards, Pomodoro timer, home themes and startup
backlight repair remain. This variant adds automatic network time, fixed-offset
world clocks, pixel weather, quote history and network flashcards. The 12-entry
menu scrolls in groups of seven. UP/DOWN select, OK enters, long OK returns.

## Connect and configure

1. Open Network Settings and press OK while disconnected. BLUFI advertises
   `BLUFI_FoloPassport` for three minutes. Use the companion mini-program's
   [exact Chinese search name](development/engineering/wifi-provisioning.zh_CN.md#mini-program-name), or an EspBlufi-compatible app, to provide
   a 2.4GHz Wi-Fi SSID/password. Credentials persist in the Wi-Fi NVS namespace.
2. After Wi-Fi obtains an IP, BLE is stopped before HTTPS work. Saved Wi-Fi
   reconnects on boot, with attempts limited to once every 30 seconds.
3. On the connected Network Settings page press OK. From a phone on the same
   network open the displayed `http://<IP>` address and enter the six-digit code
   shown on the device. The local server and code expire after three minutes.
4. Select Beijing, Shanghai, Guangzhou, Shenzhen, Chengdu, Hangzhou, Wuhan or
   Xi'an. Optionally specify an HTTPS flashcard JSON URL, or upload a JSON file
   directly over local Wi-Fi. The phone page includes an original sample pack.
5. Double OK on Network Settings clears only Wi-Fi credentials. This does not
   erase game progress or downloaded caches. No password appears in logs.

## Applications

| Application | Controls and behavior |
| --- | --- |
| Network time | SNTP updates automatically after connection; home uses Beijing time. Manual time remains a fallback. A cold boot needs synchronization again. |
| World clock | UP/DOWN cycle Beijing, UTC, Tokyo, India and New York **standard** time. New York's fixed UTC-5 display does not apply daylight saving. |
| Pixel weather | UP/DOWN advance through eight cities, OK refreshes. Default single-day view with a large shaded weather icon, current temperature, daily min/max and rain probability; original sun/cloud/rain/snow/lightning sprites. Cached forecasts show their forecast dates. |
| Daily quote | OK fetches a new literary/poetry quote; UP cycles four cached entries, DOWN paginates. Text and source are displayed in six-line pages, five/seven-character verse follows its sentence punctuation, while ci retains variable-length clauses. |
| Network flashcards | UP/DOWN change card. OK cycles front and all answer pages. Double OK downloads the configured HTTPS URL. Phone upload is independent of external dictionary services. Original offline flashcards retain their review records. |

## Flashcard schema and bounds

See [the original sample](../assets/network/example-pack.json). A pack has
`title` and `cards`, each with `word`, `meaning` and optional `example` and `phonetic` (British IPA).
There may be 1–16 cards, at most 8192 response bytes, and at most 16 JSON nesting
levels. UTF-8 field capacities including NUL: title/word 48, meaning 128,
example 160, phonetic 64. Unknown glyphs, unsupported Unicode and invalid schemas are
rejected atomically; the previous cached pack remains available.

Weather, four quotes and one flashcard pack use a separate `pocket_net` NVS
namespace. NVS failures keep volatile data and report it; no automatic erase.
TLS verifies certificates using the ESP-IDF certificate bundle. Requests have
12-second timeouts and bounded bodies, with redirects disabled. Updates are
serialized in an 8KiB worker; button callbacks enqueue only. UI snapshots use a
mutex, and radio callbacks never access LVGL. The local settings server requires
an ephemeral code and closes automatically; it is intended for the local LAN.

## Sources and validation

Weather: [Open-Meteo](https://open-meteo.com/en/docs), non-commercial public API;
respect [terms and commercial licensing](https://open-meteo.com/en/pricing).
Quotes: [Hitokoto](https://developer.hitokoto.cn/sentence/), source shown on-device
and cached to limit requests. Desktop HTTPS probes returned 200 for both on
2026-10-15. The dictionary service timed out, so it is not a required dependency.
Those desktop probes do not establish device network reachability.

BLUFI negotiation comes from upstream reference commit
`9c039cc5127f22072afa83bedb7fa3d8efe635ad`; only the security module is adapted,
with its original license retained. No demo UI or old BSP configuration is copied.

The combined Source Han / Noto Sans font supports 22,130 exact glyphs, including its supported BMP
basic Chinese range U+4E00–U+9FFF and punctuation; incoming text is checked against that exact
inventory. Its OFL license and source hash are retained. The network config uses
a 32KiB LVGL pool, tested under the real 40-row partial renderer (about 21KiB
peak), leaving more internal RAM for Wi-Fi and BLE. No PSRAM is assumed.

Windows complete host gate includes parsers, actual network adapter fault
injection, every existing game, real LVGL layouts/font/input, allocator faults,
upload/PIN/deadline/cache handling and coverage. WSL independently runs the real
parsers and adapter tests. Physical radio, mini-program compatibility, audio,
runtime heap and battery use remain device acceptance checks.

## Build and preserve the previous firmware

Run `tools/build_network.ps1` in the prepared local environment. It uses
`build/network-<commit>` and overlays `sdkconfig.network.defaults` after the base defaults.
It verifies the merged image and matching ELF/MAP archive, then creates
`build/FoloToy-AI-Passport-network-<commit>-full.bin`, refusing to overwrite an
existing file. It never copies to the previous `build/FoloToy-AI-Passport-full.bin`.
The legacy build script refuses this branch to prevent accidental replacement.

## Pending device acceptance

- Authorize one exact image/port before flash; merged images write from 0x0.
- Verify all original games and the three physical buttons on battery power.
- Test correct/wrong Wi-Fi password, unavailable AP, reboot/reconnect and clearing.
- Test BLE expiry/re-entry, successful provisioning and HTTPS after BLE release.
- Confirm automatic time, real weather/quotes, downloaded and phone-uploaded packs.
- Check Chinese glyphs and every pagination page, including 16-card boundary data.
- Confirm bad PIN/expired/oversized inputs cannot replace the existing pack.
- Measure minimum free heap and largest block during provisioning, TLS and upload;
  assess stack high-water marks, battery use and repeated application switching.

## Display and phonetic refinement

The weather layout reserves approximately 100 by 90 display pixels for original
shaded sun, cloud, rain, snow, fog and lightning art. Only the first forecast day
is displayed; the three-day response/cache remains compatible. A cached date
is shown explicitly rather than describing stale forecasts as today.

All 24 offline cards include British IPA on both sides. Imported cards accept
an optional `phonetic` string; the phone example includes it. Missing IPA uses
the matching offline word when available, otherwise displays an explicit missing
pronunciation label. No guessed pronunciation or external dictionary is required.
Legacy cached packs are migrated in memory without changing offline review data.
IPA uses licensed Noto Sans outlines in the generated 16px bitmap; source fonts
and OFL licenses are retained in assets. Physical readability remains to verify.

## Verse-aware poetry layout

Sentence punctuation (Chinese/ASCII comma, period, question mark, exclamation,
semicolon, enumeration comma and colon) ends a line. This preserves five- and
seven-character verse and the variable-length clauses of ci. Only clauses wider
than the screen wrap again; pages contain up to six physical lines. Attribution
is paginated in full. Unpunctuated Chinese text uses five-character lines when
its length unambiguously supports that form, otherwise seven-character fallback.
Lengths compatible with both forms cannot be uniquely classified from the plain
API text; attribution never participates in inference.
