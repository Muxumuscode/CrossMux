# MuxInk (formerly CrossMux) - Metalio E-Ink 4 Plus

Planned December 17, 2026. Device expected January 2027. This is a planning record. The rename, hardware specifications, toolchain requirements and reader APIs below still need verification.

**When the device arrives, confirm the exact board revision and frontlight variant. Back up the full factory flash before writing anything.** Never use LilyGO T5 S3 Pro Lite or standard 3.97-inch Metalio E-Ink 4 binaries or pinouts on the Plus.

## Before arrival

- [ ] Rename `Muxumuscode/CrossMux` to `Muxumuscode/MuxInk` to avoid confusion with `0x1abin/crossmux`. Once renamed, update the local remote with `git remote set-url origin https://github.com/Muxumuscode/MuxInk.git`.
- [ ] Review GitHub Actions, artifact names, build targets, PlatformIO environment names and CMake project names for old branding. Keep simulator docs, engineering notes, `AGENTS.md` and `CLAUDE.md` consistent.
- [ ] Check [CloudZao/Metalio-E-INK4-Plus](https://github.com/CloudZao/Metalio-E-INK4-Plus) for board definitions, LVGL, I2S, Bluetooth AT commands and `mcp_server.cc`. Confirm the reported MIT license before reusing code.
- [ ] Review CrossPoint Reader PR #4277 (`feat-metalio-eink4plus`) for ED047TC2, TPS65185 and 16-level grayscale sleep rendering.
- [ ] Add a 684 x 1216 portrait profile in the adjacent SDL2 simulator and a matching firmware simulator environment. Preview menus, bezel keys and reading pages. Try 20-28 pt TTF and `.cpfont` defaults at 297 PPI.

## Hardware assumptions to check

| Component | Working specification |
| --- | --- |
| MCU and memory | ESP32-S31 RISC-V, 16 MB flash, 16 MB octal PSRAM at 200 MHz |
| Build | ESP-IDF 6.1+, PlatformIO Core 6.2+, bootloader at `0x2000`. Verify S31 toolchain support and the generated flash map before use. |
| Display | 4.7-inch parallel ED047TC2_1216, 684 x 1216, 297 PPI, 16 gray levels, EPDiy and TPS65185 PMIC |
| Input | FT6336U touch at I2C `0x38`, virtual bezel keys, power and volume via TCA9555 at `0x20` |
| Frontlight | Optional warm and cool channels on GPIO6/7, YX6016N EN/PWM |
| Audio | 16 kHz duplex I2S, speaker and mic, external Bluetooth audio chip controlled by UART AT commands on GPIO39/38. Do not assume native Classic Bluetooth. |
| Power and sensors | 2,000 mAh battery, BQ27220 gauge, CX25601N charger, PCF8563 RTC, SC7A20H accelerometer |
| Storage and USB | Four-bit SDMMC microSD up to 256 GB, USB-C mass storage, ANA_SW on GPIO36 |

## Device bring-up

- [ ] Use a reliable USB-C data cable. Confirm flash capacity, read the full expected 16 MB from address zero twice, compare checksums and keep a private backup off the device before flashing.
- [ ] Create a dedicated S31 target. Keep board-specific changes behind the HAL and capability checks. Preserve the existing reader and UI paths.
- [ ] Verify panel power sequencing and VCOM against the actual panel. Test full and partial refresh, grayscale sleep images and wake.
- [ ] Map touch and bezel keys, debounce physical buttons and test both frontlight channels where fitted.
- [ ] Test SDMMC reads, USB mass storage handoff, safe eject and reopening a book.
- [ ] Measure stock standby drain before replacing the firmware. Compare overnight deep sleep under matching conditions, check peripheral shutdown and verify wake returns to the saved page. Use stock or comparable CrossPoint readings as the benchmark.

## Read aloud

- [ ] Bring up I2S speaker output and external Bluetooth pairing and playback.
- [ ] On request, send visible page text over Wi-Fi to a TTS service using HTTPS or secure WebSocket. Stream PCM first, then evaluate MP3 decoding. Test stopping playback, turning pages and losing Wi-Fi.
- [ ] If offline reading needs speech, evaluate eFlower or DuoReader-style SD voice packs. Measure peak PSRAM usage alongside rendering and audio buffers.

## Ask AI About This Book

- [ ] Verify where the reader exposes the book title, chapter, visible text and reading position. Open a question card with a long press or side button. Start with typed input and consider push-to-talk through the I2S mic.
- [ ] Send only the requested context to an authenticated proxy such as a Cloudflare Worker. Keep the OpenRouter key on the server. Configure the prompt and a fast, inexpensive model remotely. Use `https://openrouter.ai/api/v1/chat/completions`.

```json
{
  "book": "<title>",
  "chapter": "<chapter>",
  "page_text": "<current page>",
  "question": "Who is this character again?"
}
```

- [ ] Limit any retrieved passages to the current reading position. Instruct the model to answer from supplied evidence only and say when the answer is unknown. Test with a character whose identity is revealed later. A prompt alone cannot guarantee spoiler-free answers.
- [ ] Display the answer in an e-ink popup with optional read-aloud. Explore offline retrieval lessons from Bugout Kit and MiniMux if earlier chapters are needed.
