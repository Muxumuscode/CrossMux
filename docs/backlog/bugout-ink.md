# Backlog: "Bugout Ink", the Bugout Kit emergency kit on e-paper (idea, 2026-12-23; not started)

Status: idea only. The other half (the "Ink pack" export) is in the Bugout Kit backlog:
[Muxumuscode/Bugout-Kit `docs/BACKLOG.md`](https://github.com/Muxumuscode/Bugout-Kit/blob/main/docs/BACKLOG.md), section "Bugout Ink".

## Goal

Bugout Kit is an offline emergency kit for PCs, Android phones and a USB drive: 26 checked first-aid and disaster cards in
English and Spanish (`mux/web/cards.json`), emergency numbers for every country (`mux/web/emergency.json`), a Kiwix library,
an on-device AI that cites its sources, a vault, maps and mesh radio.

Most of that is too big for an ESP32 (the smallest offline AI needs about 3 GB of RAM). But the parts that matter most in an
emergency are small text, and e-paper suits them better than a phone:

- **The screen keeps its image with no power.** A dead battery still leaves a CPR card or a family contact sheet readable.
- Weeks of standby, readable in full sun, and the T5 already reads EPUBs with touch, a clock and a battery gauge.

## Shape

The PC does the heavy work; the firmware only shows things.

1. **Bugout writes an "Ink pack"** to the SD card, under `/bugout/`: the cards, the numbers table, the go-bag checklist, an
   optional family sheet, a few survival and medical books converted to EPUB, and a small search index built on the PC.
   Bugout's side is in its own backlog.
2. **A Bugout entry on Home**, with its own icon (below), like Ask MiniMux. It opens a Bugout screen with:
   - **Cards.** Big type, one step per screen, the urgent ones first (bleeding, CPR, choking). One tap from Home; no network
     or AI. Each card shows its "checked" date.
   - **Search.** Type "snake" or "quemadura": the prebuilt keyword index jumps to the right card or book page. It reuses the
     `keys` already in `cards.json`.
   - **Numbers.** Pick a country once; police, ambulance and fire then sit on the Bugout screen.
   - **Go-bag checklist.** Tick boxes saved to SD, with a "last checked" date and a reminder every few months.
   - **Library.** The pack's EPUBs, opened in the normal reader.
   - **Online only:** Ask MiniMux, labeled "online, not verified". It never replaces a card.
3. **Emergency sleep screen.** A new Sleep Screen choice: the family sheet, the CPR card or a "found this device?" note.
   It stays visible with a dead battery.
4. **Shortcut.** "Bugout" joins the shortcut action list (like `ASK_MINIMUX`), so a button combo opens the cards from
   anywhere, even in a book.

## The icon

A rucksack, after the Bugout Android app icon (`android/app/src/main/res/drawable/ic_fg.xml`): a rounded body, a flap with a
curved lower edge, a front pocket and a carry handle. Draw it in code like the MiniMux face (`src/components/MiniMuxFace.h`)
and the Games gamepad, so it needs no bitmap: add `UIIcon::Bugout` and hook it into the Dashboard dock, Lyra and Lyra
Carousel themes next to `UIIcon::MiniMux`. One colour, so it works at 24, 32 and 48 px.

## Safety rules (from Bugout)

- The device never writes medical text of its own: it only shows checked cards and books.
- A search that finds nothing says "Not covered", never a guess.
- The family sheet sits unencrypted on the SD card: opt-in, with a warning to leave IDs and passwords out (those stay in the
  Bugout vault).

## Limits

- The T5 app slot is about 88% full: content lives on SD; the code is a card viewer, an index reader and a checklist.
- Kiwix ZIM files are not read on the device; the PC converts the books to EPUB.
- On the X4 (ESP32-C3, no PSRAM): cards, numbers and EPUBs only.
- Mesh texting later, by pairing over Bluetooth with a Meshtastic radio: a bigger project.

## Order

1. Cards and numbers, reading `cards.json` and `emergency.json` as they are (copy them over USB by hand to start), with the
   Home entry and its icon.
2. The emergency sleep screen.
3. The Ink pack export on Bugout's side, with the search index.
4. Checklist and family sheet.
5. The Bugout shortcut action.
