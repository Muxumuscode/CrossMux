# CrossMux backlog

The one live backlog for CrossMux (the LilyGo T5-4.7 S3 build) and its MiniMux reading companion. It replaces the separate
files that were in `docs/backlog/` (merged here on 2026-12-24; git history keeps them) and the private audit plan. Items were
checked against the code on 2026-12-24; `[checked]` marks a status read from the code, not remembered.

The MiniMux brain is the owner's private service; its own backlog lives with it. Bugout Kit's half of Bugout Ink is in
[Muxumuscode/Bugout-Kit `docs/BACKLOG.md`](https://github.com/Muxumuscode/Bugout-Kit/blob/main/docs/BACKLOG.md).

## 1. Next up

1. **Merge CrossInk 2.1.0.** It was released on 2026-12-23 (tag `v2.1.0` on `upstream`) [checked]. CrossMux is on 2.0.0, and
   the plan was to wait for 2.1 and then port only what is still missing. Merge it directly with v2.0.0 as the base, plus its
   SDK gitlink commit from Free-Ink `origin/main` into `t5s3-hw-port`. Things to handle at the merge:
   - **Reading speed** (section 4): keep CrossMux's recent pace for time left, take CrossInk's words per minute next to it.
   - **CrossPoint 2.1 features** that may now come with it: vocabulary history (`/Vocabulary.txt`), faster page rendering on
     PSRAM readers, smaller built-in font tables (the T5 app slot is about 88% full), side buttons in landscape, reused EPUB
     handles, no hyphenation in headings, Hide New Files in Recent, Show File Extensions, skip `/fonts` and `/sleep` in the
     Library, SD card size in About, bookmark sync and Sync On Sleep. After the merge, check which arrived and port only the
     rest.
   - Re-check the flash budget after the merge (`Flash: [...] xx%` in the build log); stop adding firmware features at about
     95%.
2. **Try on the T5 what is built but not seen** (merged in CrossMux#4): hearts on rated Library rows, *Mark as Finished*
   asking where the book was read, and Library plus Browse Files both in the Dashboard dock.
3. **Small follow-ups to the ratings work** (not built) [checked]:
   - Books marked *read on another device* show no finished mark in the Library and are not hidden by *Hide Finished
     Books*, because those read the reader's own completion flag.
   - Hearts show in the Library list only, not the grid.
   - Ask MiniMux is in the EPUB reader only, not the XTC reader.
4. **CI:** every pull request fails `build (eego_a4)` in `scripts/test_build_identity.py`: three tests pass a plain string
   where `git_branch.py`'s `add_build_info_defines` expects a SCons node (`node.srcnode()`). `main` skips the build jobs, so
   it looks green. Fix the test stubs (or let the middleware accept a path string) so PR checks mean something again.

## 2. MiniMux reading companion

Built and live [checked]: Ask MiniMux (presets, typed questions, Ask more, shortcut, answers in the book's look, cost line),
book ratings, the library sync (after each Ask and at sleep), and *What should I read next?* (next in the series, then a change
of pace; anything once a series is done).

The owner's rules: books read on another reader are marked and rated from the Library; new books are rated at the end of the
book; nothing depends on highlights (the owner does not highlight); recommendations always offer the next book of the series
plus a change of pace.

Ideas, most promising first (none built):
1. **A reading memory per book:** a spoiler-safe "story so far" plus characters, places and terms, built one chapter at a
   time from text already read. "Who is this again?" answers instantly, and a "Previously" page shows when a book is opened
   after a week or more. Also makes each Ask cheaper (a summary instead of 12 KB of passage). The sleep sync is the natural
   carrier for each finished chapter's text.
2. **Taste from how you read:** pace, skimmed pages, dropped books, re-reads and dictionary lookups, sent with the library
   sync; ratings confirm or correct it.
3. **Tiny check-ins at natural moments:** an ignorable "Hooked / OK / Dragging" strip at some chapter ends, one question
   picked by MiniMux at the end of a book, "Still reading this?" after three weeks untouched. A "pending questions" list on
   the brain that the reader picks up with each sync.
4. **The next book shows up by itself:** when the next book of a series is not on the reader, say so and fetch it from the
   owner's own Calibre/OPDS server or a free catalogue (legal sources only), into a "MiniMux picks" folder.
5. **Reading in the rest of the day:** time left in the chapter or book in the morning brief, books that fit a trip on the
   calendar, lighter picks late at night.
6. **Talking about a book after finishing it:** spoilers allowed. Two readers in one home, each with their own brain, could
   share a "we both read it" discussion while keeping each person's memory private.
7. **Words and languages:** dictionary lookups as a word list and short quizzes; help with Spanish passages.
8. **Pictures on e-ink:** character maps, family trees and timelines drawn by the brain as pages.
9. **A face that remembers:** the MiniMux face on the sleep screen with one line it noticed.

Keep it private: everything stays in the owner's brain, MiniMux Link gets a "What MiniMux knows about my reading" page with
delete, nudges are rare and can be turned off, and the cost log shows what each feature costs.

Open questions and checks:
- Not measured: free heap with a book open during an Ask (the Ask restarts into a network mode, so the reader's RAM is free).
- No offline queue: a question asked without Wi-Fi is not saved for later.
- Test plan not run: ten lookups in English and Spanish on a real book, time from tap to answer, and the brain's reading
  memory checked after a week.

**For other CrossMux users** (not a priority): an "assistant provider" setting (the owner's service, any OpenAI-compatible
endpoint such as OpenRouter, or a webhook), a small reference proxy so the device holds only a revocable token, a local reading
journal on the SD card for memory without any service, off by default with a clear notice that page text leaves the device.
Voice only on boards with a microphone (the Metalio E-Ink 4 Plus is a candidate; check its specs).

## 3. Bugout Ink: the Bugout Kit emergency kit on e-paper (idea, not started) [checked: no Bugout code]

Bugout Kit is an offline emergency kit for PCs, Android phones and a USB drive: checked first-aid and disaster cards in
English and Spanish (`mux/web/cards.json`), emergency numbers for every country (`mux/web/emergency.json`), a Kiwix library,
an on-device AI that cites its sources, a vault, maps and mesh radio. Most of it is too big for an ESP32, but the parts that
matter most in an emergency are small text, and e-paper keeps its image with no power: a dead battery still leaves a CPR card
or a family contact sheet readable.

Shape: the PC does the heavy work; the reader only shows things.
1. **Bugout writes an "Ink pack"** to `/bugout/` on the SD card: the cards, the numbers table, the go-bag checklist, an
   optional family sheet, a few survival and medical books as EPUB, and a keyword index built on the PC.
2. **A Bugout entry on Home** with its own icon. It opens: **Cards** (big type, one step per screen, urgent ones first, each
   with its checked date; no network or AI); **Search** ("snake", "quemadura") through the prebuilt index, reusing the cards'
   `keys`; **Numbers** for a chosen country; a **go-bag checklist** saved to SD with a "last checked" reminder; the pack's
   **books** in the normal reader; and Ask MiniMux only when online, labeled "online, not verified".
3. **Emergency sleep screen:** the family sheet, the CPR card or a "found this device?" note.
4. **Shortcut:** "Bugout" in the shortcut action list, so a button combo opens the cards from anywhere.

The icon: a rucksack after the Bugout Android app icon (`android/app/src/main/res/drawable/ic_fg.xml`), drawn in code like
the MiniMux face (`src/components/MiniMuxFace.h`), as `UIIcon::Bugout` in the Dashboard dock, Lyra and Lyra Carousel themes.
One colour, so it works at 24, 32 and 48 px. The dock holds 9 icons and the most it needs today is 9, so Bugout needs the
dock capacity raised to 10 and a check that the icons still fit.

Safety rules: the device never writes medical text of its own; a search that finds nothing says "Not covered"; the family
sheet is unencrypted on the card, so it is opt-in with a warning to leave IDs and passwords out.

Limits: content lives on SD (the app slot is about 88% full); Kiwix ZIM files are not read on the device; on the X4 (no
PSRAM), cards, numbers and EPUBs only; mesh texting over Bluetooth later.

Order: cards and numbers from `cards.json` and `emergency.json` copied by hand, with the Home entry and icon; the emergency
sleep screen; the Ink pack export on Bugout's side; the checklist and family sheet; the shortcut.

## 4. Reading pace and speed

Built in 2.0.0.7 [checked]: a recent pace (`ReadingPace::nextMillis`: warm-up 3 pages, adapt 1/25, clamp 1/3x to 3x) that
drives time left, a steady time-left display (`ReadingPace::steadySeconds`: counts down by the minute, only rises past 5% or
a minute), and the Dashboard title readout with an arrow past 10% from the lifetime average.

Open:
- **Persist the stable-page-number pace** (`StableReadingPace` still resets on every open). Needs a stats format change;
  fold it into the CrossInk 2.1 stats format change below, so the format changes once.
- **At the CrossInk 2.1 merge:** CrossInk added words per minute (`BookReadingSpeed`, stats slots 8 to 11), display only.
  1. Keep CrossMux's recent pace for time left; resolve `EpubReaderActivity.cpp`, `BookReadingStats`, `ReadingPace.h`, the
     host tests and `SimulatorSmokeTest.cpp` in CrossMux's favour on the pace and time-left paths, and take CrossInk's word
     counting and `BookReadingSpeed` alongside.
  2. Show CrossInk's Est. WPM in the Dashboard stats row; keep two-decimal pages/min in Book Stats.
  3. Switch the title readout to a recent words per minute (same 1/25 nudge) with the arrow against the lifetime WPM; fall
     back to pages per minute where WPM is off (CJK and Thai).
  4. Re-test on the T5: time left steady across reopen, WPM after the warm-up, the arrow.

## 5. Device checks still to do

- **Power Off and the clock:** power off overnight, then check whether the PCF8563 kept time. If it resets, show "Clock not
  set" and offer NTP.
- **Waveform:** confirm upstream's T5 waveform on the glass; compare with Aurora's vendor waveform if text looks soft.
- **Home-pad guard:** the 300 ms guard after a screen contact also drops a real Home tap right after a page turn. If Home
  feels unresponsive, drop it to 150-200 ms (the log line `Ignored a Home-key tap...` shows it happening).
- **CrossMux Games:** Continue after quitting shows a broken screen in *Big2Small* (save-state restore with that game's
  raster effects; battery saves are fine). Real-finger touch, speed and ghosting not checked yet.
- **Flip case:** designed (OpenSCAD, TPU bumper and a reversible rigid lid), not printed. Test print, then tune `fit` and
  `snap_ridge`.

## 6. Feature ideas (not started)

Ranked by usefulness per KB of flash. [checked 2026-12-24: none of these has code yet.]
- **Reading goals:** a yearly book goal and daily minutes, as a ring on the Dashboard totals row and the sleep strip.
  `GlobalReadingStats` has the numbers; mostly UI.
- **Word Deck:** flashcards from the dictionary lookup history (`LookedUpWordsActivity`), spaced repetition, a streak next
  to the reading streak. Pairs with CrossInk 2.1's vocabulary history.
- **Morning wake card:** the PCF8563 alarm wakes the T5 at a set time for about 2 s to redraw the sleep screen with the date,
  streak and pages left in the chapter. Optional Wi-Fi extra: a weather line and today's calendar.
- **Standby-days estimate** on the Battery screen from the gauge's average current, plus last night's sleep drain.
- **Night schedule:** dim the frontlight or switch on Night Mode after a set hour.
- **CBZ/CBR comics and manga:** the 16-gray 960x540 panel suits them; PSRAM-decoded JPEG pages with tap zones and zoom.
- **Library collections:** shelves ("Spanish", "To read") instead of one long list.
- **Partner progress:** with another CrossPoint-family reader on the same book, "on chapter 12 (64%)" and "Jump to their
  page", using the existing nearby sync.
- **Grayscale photo frame** sleep mode from `/photos/`.
- **E-ink-native games** in CrossMux Games (sudoku, chess, minesweeper, solitaire, nonograms): no CrossMux flash.
- **Read-later articles** as an SD plugin (Wallabag, Instapaper or RSS to EPUB).
- **BLE page-turn remote:** large (+150-250 KB for NimBLE), only if flash allows.
- **Dock items cached** in `onEnter()` instead of rebuilt on every `loop()` and `render()` (tidiness, not speed).

Dropped: highlight-based ideas (a highlight quote sleep screen, highlights export), because the owner does not highlight. USB
Drive mode on the T5 (it cost 44 KB of internal RAM and long chapters failed).

## Done (for reference)

- 2026-12-24, CrossMux#4: Ask MiniMux; book ratings with hearts; *Mark as Finished* on this or another device; library sync
  after each Ask and at sleep; *What should I read next?*; the cost line; Library and Browse Files in the dock; the
  ink-drop charging badge. The KOSync Auto-push plugin was checked working next to the sleep sync.
- 2.0.0.7: the recent reading pace and steady time left.
- 2.0.0.5: Year in Reading. 2.0.0.4 and later: safe mode, installing CrossMux Games from SD, the Games slot and Home entry,
  Power Off on auto-sleep, the Battery screen, list themes filling the tall screen, Spanish strings, a Games line in About.
- Audit fixes: serial screen commands only on Home, the default branch is `main`, the old cloud branch is gone, the touch
  fix is in the SDK fork, the sleep preview restores inversion, release builds log at level 1 [all checked].
