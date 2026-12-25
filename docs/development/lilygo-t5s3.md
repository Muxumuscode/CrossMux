---
title: LilyGo T5 S3 (InkMux)
parent: Development
nav_order: 20
---

# LilyGo T5 S3 (InkMux)

InkMux is CrossInk with a target for the **LilyGo T5-4.7 S3 Pro Lite**
(ESP32-S3R8, 540x960 16-gray ED047TC1 panel, GT911 touch, PWM frontlight,
PCF8563 RTC, BQ27220/BQ25896 battery). It is based on CrossInk
`release/v2.0.0` (RC-3) and builds with `pio run -e lilygo`.

## Repositories

| Repo | Branch | What it holds |
|---|---|---|
| [Muxumuscode/InkMux](https://github.com/Muxumuscode/InkMux) (fork of uxjulia/CrossInk) | `main` | App: T5 build target, tall-screen theme sizing, Dashboard totals + shortcut dock, sleep wiring, dev serial commands |
| [Muxumuscode/freeink-sdk](https://github.com/Muxumuscode/freeink-sdk) (fork of Free-Ink/freeink-sdk) | `t5s3-hw-port` | SDK: T5 hardware fixes ported from the [Aurora fork](https://github.com/jetaudio/crosspoint-aurora) (deep-sleep power, frontlight PWM, GPIO2) |

The `freeink-sdk` submodule points at the SDK fork, so a recursive clone gets
both.

## Set up a Windows machine

1. Install Python 3.11+ and Git.
2. Clone with submodules, into a path **without spaces**:

   ```bash
   git clone --recurse-submodules -b main https://github.com/Muxumuscode/InkMux C:/dev/InkMux
   ```

3. Install PlatformIO Core: `pip install --user platformio==6.1.19`.
4. Keep PlatformIO's data **out of your user folder** if your Windows user name
   has a space (ESP-IDF refuses paths with spaces). In PowerShell:

   ```powershell
   $env:PLATFORMIO_CORE_DIR = "C:\pio"; $env:PYTHONUTF8 = "1"
   ```

   Set these for every build, or add them as user environment variables.
5. Build once from PowerShell (not Git Bash: ESP-IDF's installer rejects MSYS):

   ```powershell
   python -m platformio run -e lilygo
   ```

   The first build downloads ~2 GB of toolchains and compiles the custom ESP-IDF
   libraries (15-25 minutes). It will most likely **fail at the link step** with
   `No module named 'SCons.Tool.FortranCommon'`. That is a pioarduino version
   clash, not a code problem (it happens on Linux too). Fix it once:

   ```powershell
   python scripts\lilygo\fix_pioarduino_scons.py C:\pio
   ```

6. From then on build with the platform's own PlatformIO, so both nested build
   passes agree on SCons:

   ```powershell
   C:\pio\penv\Scripts\pio.exe run -e lilygo                              # build
   C:\pio\penv\Scripts\pio.exe run -e lilygo -t upload --upload-port COM7 # flash
   C:\pio\penv\Scripts\pio.exe run -e default                             # X4 regression check
   ```

   `-e lilygo-prime` builds InkMux Prime, the owner's personal build: the same firmware, with MiniMux talking
   to the owner's brain when `/.crossmux/minimux.json` is on the card (`src/InkMuxBuild.h`). Flash it with `scripts\lilygo\flash_t5.ps1 -Env lilygo-prime`. Its update file is
   `inkmux-prime-t5-app.bin`, the public build's `inkmux-t5-app.bin`, so neither updates itself to the other.

**No USB Drive on the T5.** USB Drive needs pioarduino's prebuilt
`arduino_tinyusb`, which only survives without a `custom_sdkconfig`. Without
`firmware_tuned`'s sdkconfig the T5 loses about 44 KB of internal RAM (171 KB
free at idle drops to 128 KB, the largest block from 131 KB to 86 KB), and long
chapters such as the 375 KB Notes in *An Immense World* then fail with "Chapter
needs too much memory". So `[env:lilygo]` extends `firmware_tuned` on the
`qio_opi` variant with the same sdkconfig as Sticky, and books go over Wi-Fi or
USB serial instead. pioarduino rebuilds that variant *in place* under
`C:\pio\packages\framework-arduinoespressif32-libs`; the X4 Pro uses
`dio_opi`, so it is not affected. If a build ever fails with `'USBMSC' does not
name a type`, move that folder aside and build again: PlatformIO downloads a
clean copy.

The T5 appears as "USB Serial Device (COMx)" (Espressif VID 303A). If flashing
cannot open the port, hold BOOT, tap RST, release BOOT, and retry.

## Dev tools (`scripts/lilygo/`)

All talk to the device over USB serial and need `pip install pyserial pillow`.

| Script | Use |
|---|---|
| `screenshot.py COM7 out.png` | Save the current screen (framebuffer) as a PNG. |
| `theme_shots.py COM7 outdir [suffix]` | Switch through all 8 Home themes and save each. Uses `CMD:THEME:<n>`, which changes the theme in memory only. |
| `crossink_usb.py` | Python client for CrossInk's USB file protocol: list, read, write. File commands only run while the device is on Home. Uploading a book clears its cache but keeps progress and stats. |
| `scan_meta.py <dir>` | Flag EPUBs whose title/author metadata will display badly. |
| `fix_pioarduino_scons.py` | The Windows SCons fix above. |
| `flash_t5.ps1 [-Port COM7]` | Flash the built app over USB: waits for the T5, retries, erases otadata so app0 boots even after an OTA update, then resets. |
| `screen_tour.py COM7 outdir` | Open every `CMD:OPEN` screen, screenshot each, and save a contact sheet (`sheet.png`). |
| `serial_reset.py COM7` | Normal reset over USB (esptool's reset can leave the chip in download mode). |

Serial developer commands added in this fork: `CMD:SCREENSHOT` (existing, made
reliable on the S3's USB CDC), `CMD:THEME:<n>`, and `CMD:SLEEPPREVIEW`, which
draws the sleep screen without sleeping (USB is off once the device really
sleeps). Send `CMD:SLEEPPREVIEW` and `CMD:SCREENSHOT` together, or Home redraws
over the preview first; `CMD:THEME:6` returns to Home.

`CMD:OPEN:<screen>` opens a screen by name and replies `OPEN_OK:<screen>` or
`OPEN_ERR:<screen>`. It is an allowlist of views only (no delete, toggle, sync,
rotate, or network actions): `home`, `controlcenter`, `library`, `files`,
`settings`, `plugins`, `reader`, `drawer0`..`drawer4` (the reader menu on the
Font, Layout, More, Location, or Settings tab), and the in-book views
`contents`, `percent`, `bookstats`, `readeroptions`, `controls`, `bookmarks`,
`clippings`, `lookuphistory`, `statusbar`. Reader screens open the last book
read. `screen_tour.py` walks all of them.

`CMD:THEME`, `CMD:SLEEPPREVIEW`, and `CMD:OPEN` reply `DEV_ERR:busy` and do
nothing while the current screen is busy (Wi-Fi, OTA, a transfer or sync, an
open keyboard: anything that keeps the device awake), so a stray serial line
cannot navigate away mid-update.

Flashing note: after an OTA update the bootloader runs **app1**, so writing
`firmware.bin` to app0 (0x10000) alone changes nothing on the device. Erase
otadata (`esptool erase-region 0xe000 0x2000`) or use `flash_t5.ps1`, which
does it for you.

## What is in the fork

- **T5 target** (`[env:lilygo]` in `platformio.ini`), board bring-up via
  `BoardT5S3::begin()` in `src/main.cpp`.
- **Tall-screen theme sizing**: `src/components/themes/TallScreen.h` provides
  `tallScreenValue(standard, tall)`; every Home theme uses it for its cover,
  tile, and row sizes. Other devices keep their original values.
- **Dashboard extras** on screens taller than 800 px: a row of lifetime totals.
  On the T5 (tall + touch), Home also has a bottom dock of shortcut icons
  (`DashboardTheme::drawHomeDock()`); the swipe gestures still work.
- **Sleep**: the panel PMIC park hook, frontlight latched off, and a
  stuck-power-line retry wake (`src/main.cpp`, `lib/hal/HalPowerManager.cpp`).
- **Windows build fix** in `scripts/git_branch.py` (pioarduino's include
  shortening wrapper ignores middleware patterns).
- **InkMux branding**: the boot logo (`src/images/Logo120.h`, an ink drop in
  an open book, stored rotated like the panel framebuffer), the name under it
  with a "built on CrossInk" line, the default sleep screen name
  (`STR_CROSSINK`), and the web portal's logo, wordmark, titles, and footer.

## Releases and OTA updates

The `lilygo` build checks
`https://api.github.com/repos/Muxumuscode/InkMux/releases/latest` and installs
the release's `inkmux-t5-app.bin` (`inkmux-prime-t5-app.bin` for `lilygo-prime`)
when its tag is newer than the running version. GitHub's "latest" never returns pre-releases, so pre-releases are a safe
way to share test builds; devices only update to full releases.

Versions are the CrossInk base plus an InkMux build number: `2.1.0.1`,
`2.1.0.2`, and so on (`[inkmux] version` in `platformio.ini`, read by
`scripts/git_branch.py`). When InkMux moves to a newer CrossInk base, restart
at `<base>.1`.

To publish an update:

1. Bump `[inkmux] version` in `platformio.ini` and commit.
2. Build both: `pio run -e lilygo` and `pio run -e lilygo-prime`. Each log prints
   `InkMux build version: 2.1.0.N`.
3. Create a GitHub release tagged `v2.1.0.N` (the tag must match the version),
   targeting the full commit hash.
4. Upload each build's `firmware.bin` as `inkmux-t5-app.bin` and
   `inkmux-prime-t5-app.bin` (the names OTA looks for), plus a full image of each,
   `inkmux-t5-full.bin` and `inkmux-prime-t5-full.bin`, for USB installs. A full
   image is `esptool --chip esp32s3 merge-bin -o <out> 0x0 bootloader.bin
   0x8000 partitions.bin 0xe000 <otadata> 0x10000 firmware.bin`, with the
   otadata from `scripts/lilygo/make_otadata.py 0 <otadata>`: blank otadata
   would boot the Games slot instead of the reader.
5. Publish it as a full release. Leave "Set as a pre-release" unticked.

T5s on CrossMux 2.0.0.7 or earlier look for `crossmux-t5-app.bin` at the old
repository name, and the update client does not follow GitHub's rename
redirect, so they need one USB install of 2.1.0.1 or later.

Devices running a build from before this change call themselves `dev` and never
see an update as newer; flash a `2.0.0.1` or later build over USB once.

## Pending SDK patches

A session that cannot push to `Muxumuscode/freeink-sdk` (a cloud session, for
example) leaves its SDK changes as `.patch` files in `scripts/lilygo/sdk-patches/`.
The InkMux gitlink stays on the published SDK commit, so builds keep working.
To take them in:

```powershell
powershell -File scripts\lilygopply_sdk_patches.ps1   # commits onto freeink-sdk t5s3-hw-port
C:\pio\penv\Scripts\pio.exe run -e lilygo -t upload --upload-port COM7
git -C freeink-sdk push <fork remote> t5s3-hw-port       # the remote for Muxumuscode/freeink-sdk
git add freeink-sdk; git commit -m "chore: advance freeink-sdk"
```

Delete the applied `.patch` files in that same commit. None are pending now:
the combined-grayscale display fix (one refresh per anti-aliased page) is in
the SDK as `85df21c`.

## Sleep screen: Custom + Reading Strip

`Settings > Display > Sleep Screen > Custom + Reading Strip` (tall screens only)
draws the custom sleep image (same folder, pinning, and Fit/Crop setting as
Custom) in the band above a 60 px strip, top-aligned. The strip is one line
(`DashboardTheme::drawSleepReadingStrip()`) in the largest face that fits
(Lexend Deca 16, then 14, then the UI font; its glyphs are prewarmed first): the
bold title on the left, then `3h 6m left`, a flame icon with the streak, and the
bold percentage, right-aligned. On long titles the streak drops first, then
time left; the title is only shortened if it cannot fit beside the percentage.
A 6 px progress bar sits 6 px above the bottom edge, clear of the recessed
panel's bezel shadow, with a 1 px track for the unread part. A 480x800 X4 image scales to
exactly 540x900. With no book opened yet the image gets the whole screen. The
strip is drawn into the B/W base only; on the T5's overlay grayscale the gray
passes leave its band blank. Converted images are cached per target size, so
the strip mode and plain Custom keep separate cache files.

## Buttons

The T5's case labels its keys **BOOT**, **IO48**, **PWR**, and **RST**, plus the
capacitive Home key. Only BOOT and IO48 reach the firmware:

| Key | Wiring | In books | Elsewhere |
|---|---|---|---|
| BOOT | GPIO0, the app's power key (`BTN_POWER`) | Tap: Previous Page (default); hold: Sleep/Wake | Tap: Up; hold: Sleep/Wake |
| IO48 | PCA9535 IO12 via the board's button hook, delivered as `BTN_DOWN` | Tap: Next Page | Tap: Down; hold 0.6 s: Select |
| BOOT + IO48 | Both together | Configurable combo, Screenshot by default | Same |
| IO48 held, then BOOT to wake | While asleep | Safe mode (see below) | Same |
| Home | GT911 capacitive key | Configurable (Back/Home by default) | Back/Home |
| PWR | BQ25896 charger /QON, not the ESP32 | Hardware only: a long hold forces a power reset | Same |
| RST | ESP32 EN line | Hardware reset; kept as is | Same |

Implementation: `deviceUsesTwoKeyNavigation()` (`include/DeviceCapabilities.h`)
gates it; `MappedInputManager::updateTwoKeyNavigation()` turns BOOT/IO48 into
one-loop Up/Down/Confirm events outside the reader (taps fire on release, so
holds can mean something else); `src/main.cpp` uses IO48 as the configurable
chord's partner and skips the fixed Power + Down screenshot chord;
`src/ButtonNames.h` supplies the BOOT/IO48 labels. On Dashboard Home the keys
move a highlight across the dock. Reader menus still use the reader mapping.

## Safe mode, crash reports, and installing Games from SD

- **Safe mode.** While the T5 sleeps, hold IO48 and press BOOT to wake it. That
  boot opens Home instead of the last book, keeps plugins off until the next
  restart (the saved setting is untouched), and offers **Reset settings**. The
  reset moves `/.crosspoint/crossink-settings.json` to
  `crossink-settings.safe-mode-backup.json` and restarts with defaults; rename it
  back to undo. Code: `t5SafeModeBoot` in `src/main.cpp`,
  `src/activities/util/SafeModeActivity.cpp`,
  `CrossPointSettings::resetSettingsFileForSafeMode()`.
- **Crash reports** come from upstream: after a panic the next boot writes
  `/crash_report.txt` (version, firmware hash, panic reason, backtrace, recent
  logs) and opens the crash screen.
- **Games from SD.** Copy InkMux Games' `firmware.bin` to the card and pick it
  in Settings > System > SD Card Firmware Update. Images that carry
  `CROSSMUX-GAMES-IMAGE:1` (`firmware_flash::GAMES_IMAGE_TAG`) are written to the
  `games` slot and InkMux keeps running; anything else is a normal InkMux
  update. Needs the games partition table (one USB flash, see Parked).

## Ask MiniMux (MiniMux reading companion)

Ask MiniMux sends a question about the book to a model and shows the answer. Every
build can use an OpenRouter key (below); InkMux Prime uses the owner's MiniMux brain
instead when its setup file is on the card. In a book: reader menu > More > **Ask MiniMux**, then *What's going
on?*, *Explain this page*, *Who are these characters?* or *Type a question*.
On Home (menu and Dashboard dock): **Ask MiniMux** for a typed question with no
book, or the **Last answer**. Under any answer, **Ask more** (touch button, or
Confirm) opens the keyboard for a follow-up about the same book and passage;
on the network screen it goes out on the same Wi-Fi connection, from *Last answer*
it restarts into the network boot first.

**Shortcut:** *Ask MiniMux* is an action in every shortcut list (Settings >
Controls: the BOOT + IO48 combo, the Home key's tap, double tap and long press,
the BOOT key, and Quick Actions). In a book it opens the picker; anywhere else it
goes to Home and opens Ask MiniMux there.

**Look:** the answer is set in the book's font, size, line height and side
margin. The reader saves them with the question (`/.crossmux/ask/look.json`,
per-book settings included); a question from Home uses the global reader settings.
The network boot frees SD fonts for TLS, so the font is loaded after the reply and
freed again before an *Ask more*. The MiniMux face (`src/components/MiniMuxFace.h`,
drawn in code) is the Home icon, thinks while the brain works, and smiles under
the answer.

Setup with an OpenRouter key (every build): open File Transfer, and on the web page's
Settings paste the key under MiniMux > OpenRouter Key. It is stored in
`/.crossmux/openrouter.json` (`src/minimux/Direct.cpp`), never shown on the device, and
the web page only reports whether it is set. Settings > MiniMux > Check Key tests it.
Requests go straight to `openrouter.ai/api/v1/chat/completions`; the story memory is
built on the device (`StoryMemory::directSleep` / `directCatchUp`), at most 2 chapters
a sleep, 40 KB a chapter with PSRAM and 20 KB without.

Setup with the brain (InkMux Prime only): put `/.crossmux/minimux.json` on the SD card. It is never in git:

```json
{ "url": "https://<brain>/ask", "token": "<device token>",
  "header": "x-pod-token", "lang": "en" }
```

`header` names the token header (default `X-Device-Token`); a `url` without
`/ask` gets it appended; `lang` `es` asks for Spanish answers.

How it works:

- TLS needs internal RAM that an open book holds (`CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC`
  is off), so asking restarts into the `ASK_MINI` network boot, like KOReader
  Sync. The reader saves the request to `/.crossmux/ask/request.json` first.
- The passage is the current chapter up to the end of the visible page, read
  back from the section cache, about 12,000 bytes (`lib/MiniMux` `clipPassage`).
  Earlier chapters are not included.
- The brain gets one JSON POST (`buildAskJson`) and answers with `text` or
  `error` (`parseAnswer`). The answer is paged on screen and kept in
  `/.crossmux/ask/answer.txt`; Back returns to the same page (or Home).
- Like the other HTTPS clients here, the certificate is not verified (the
  wolfSSL transport has no CA bundle), so use it on networks you trust.
- Code: `src/minimux/AskMini.*`, `src/activities/network/AskMiniActivity.*`,
  the board-independent core in `lib/MiniMux` (host tests in `test/minimux`).
## Open items

- Text-quality check of upstream's T5 waveform on the glass. Aurora's own
  vendor-waveform port was skipped in favour of upstream's newer driver.
- Aurora's "contact after a polling gap is never a tap" touch fix is ported
  (SDK `89ed17a`); confirm on the glass that slow taps after light sleep no
  longer misfire, then drop this item.
- List-style Home themes (Classic, Lyra, Lyra 3-Covers, RoundedRaff) now fill
  the space below the menu with a stats band (`DashboardTheme::drawHomeStatsBand()`,
  sized from each theme's `buttonMenuHeight()`); check each theme on the glass.
- Power Off (`sleepTimeoutAction`) uses the BQ25896 ship mode from the sleep
  park hook. Confirm on the device that PWR turns it back on, and whether the
  PCF8563 keeps time through it (if not, streaks wait for the next clock sync).
- Move to the final `v2.0.0` tag when CrossInk publishes it.
- **Backlight switching by itself** (seen twice; it switched and stayed).
  Suspect: an accidental Home double-tap, whose default action is Toggle
  Frontlight (`homeButtonDoubleTapAction`). The serial log prints
  `Frontlight toggled on/off by Home key` when that path fires. Mitigated in
  `52884edb`: Home taps under 50 ms are ignored as pad flicker, and the T5's
  Home double-tap now defaults to Ignore (existing settings keep their saved
  value: change it under Settings > Controls > Home button gestures). Light
  sleep polls touch only every ~150 ms, so a flicker during it can still pass;
  watch for a recurrence.
  Recurred while navigating Settings by touch (Home pad untouched). The pad
  shares the GT911 with the screen, so a screen contact near the bottom edge or
  a palm on the bezel can set the key bit. Home taps that start during, or
  within 300 ms after, a screen contact are now ignored and logged as
  `Ignored a Home-key tap that started during a screen touch`. If the light
  still switches, capture a serial log: `Frontlight toggled ... by ...` names
  the trigger, and `FrontlightMgr apply: ... lit=0` with no toggle line before
  it means the change came from somewhere else.

## Parked

- **InkMux Games (built).** A separate Game Boy firmware
  (`repos/CrossMuxGames`) in the `games` factory slot of `partitions_t5.csv`
  (0xC90000, 3.4 MB; it replaces `spiffs`, so the language/hyphenation cache
  lives on the SD card at `/.crosspoint/asset-cache.bin`). Home shows **Games**
  once that slot holds a valid app; Settings > System shows "Games: needs a USB
  update" on T5s that still have the old partition table, because OTA cannot
  change it. Needs one USB flash of the partition table plus the Games app:
  `scripts\lilygo\flash_t5.ps1 -WithPartitions -Games <CrossMuxGames firmware.bin>`.
- **CrossNext features.** [CrossNext](https://github.com/manuelx900/CrossNext)
  (MIT, CrossPoint 2.0.0 + CrossPlay, X4 Pro) is a source of ideas, not code to
  merge. Candidates: Library Collections/Filter (port into InkMux); its games
  could live in the Games slot instead of in the reader.
