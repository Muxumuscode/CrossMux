# Backlog: "Ask MiniMux", an AI reading companion (idea, 2026-12-23; not started)

Status: text-only beta built on 2026-12-23 for the T5 (see "Ask MiniMux" in `docs/development/lilygo-t5s3.md`); not yet tested against the deployed brain. Written from the MiniMux side, whose backlog holds the other half:
`POCKET_ASSISTANT_BACKLOG.md`, section "MiniMux inside CrossMux", in the owner's private MiniMux repository.

## Goal

CrossMux is the owner's personal build. The owner also runs MiniMux, a personal voice assistant (a small "brain" service plus a
watch, a pod and a phone app) that already remembers who they are. The idea is to make CrossMux another window into that same
brain, in both directions:

1. **Ask while reading.** On a page, press a button and ask (typed, preset or later by voice): "Explain what is going on in this
   section, I am a little lost." The answer uses the page and what MiniMux knows about the reader.
2. **Teach the brain what is being read.** The brain keeps one small "currently reading" note (book, chapter) and short notes about
   what confused or interested the reader, so MiniMux and the other devices get more useful over time.

This is deliberately not an AI built into the firmware: a second assistant inside CrossMux would not know the reader. CrossMux
stays a thin client of the one brain.

## Fit with this repo

- CrossMux is the owner's own project, built on CrossInk only as a baseline. CrossInk's scope and philosophy (`SCOPE.md`) do not
  bind it, so features such as this one need no upstream justification. A separate module is still worth keeping if upstream fixes
  are pulled in later, because it merges cleanly.
- Hardware: the LilyGo T5-4.7 S3 Pro Lite (`env:lilygo`) has touch and Wi-Fi; `docs/development/lilygo-t5s3.md` mentions no
  microphone or speaker, so a first version is text only. A future device with a microphone and speaker could add voice.
- Existing pieces to reuse (read, not built or run): `KeyboardEntryActivity`, `WifiSelectionActivity`, `SecureHttpClient` and the
  TLS free-heap guard used by `StatsUploadClient`, `ClipSelectionActivity` (page text selection), the `*Store` classes for SD
  settings, and `AGENTS.md`'s activity and result-callback rules.

## Beta plan (text only)

1. A new "Ask MiniMux" activity, reachable from the Home dock and a reader quick action.
2. Preset buttons (Explain this page, Who is this character, Summarize so far without spoilers) plus the touch keyboard.
3. Send over Wi-Fi with `SecureHttpClient`: the question plus title, author, chapter, progress and the current page text.
4. Show the answer on a paged full screen.
5. The service address and device token live in a file on the SD card, filled in through the web portal. **Never in git: this
   repository is public.**

## Decisions (2026-12-23) and the request the firmware will send

- "What is going on" sends the LAST ~12,000 characters before the reader's position, plus title and author (chapter and progress
  too), so the brain has context. One-button presets: `going_on`, `explain`, `characters`; a typed question uses the keyboard.
- Access: inside the reader (a Quick Actions slot) AND the Home bottom menu, for when the reader is the only device at hand.
- The firmware is not written yet: it will be built and compiled together with the owner in a local session. The brain side is
  done on its side (not deployed): a JSON POST of
  `{"text": "<optional typed question>", "reading": {"title", "author", "chapter", "progress": 0-100, "text": "<passage>",
  "preset": "going_on|explain|characters", "lang": "en|es"}}` to the brain's `/ask` with the device token header; the reply
  is JSON with `text` (plain text, up to about 1,100 characters).

## Portable core (built 2026-12-23, host-tested, not on a device)

`lib/MiniMux/` is the board-independent part: plain C++17, no Arduino, ArduinoJson or renderer, so it moves unchanged to the
Metalio E-Ink 4 Plus (or any other board) and is tested on a computer (`test/minimux`, 18 GoogleTest cases, also run under the
address and undefined-behavior sanitizers). It holds: `clipPassage` (the last 12,000 bytes, never starting inside a UTF-8
character, preferring a word boundary), `buildAskJson` (typed, preset or spoken question plus the reading context),
`parseAnswer` (reads `text` or `error` from the brain's reply, handles escapes and garbage), `wrapLines` and `paginate`
(screen paging through a `measure` callback, so any font works), `base64Encode`, and the `Question` / `QuestionSource` types.
The firmware will own the board parts only: the touch keyboard, the preset buttons, the Wi-Fi and TLS call, the page text from the
reader, and later a microphone or push-to-talk button as another `QuestionSource`. The library is not included by any firmware
file yet, so it adds nothing to a build until it is used. Not compiled for an ESP32 environment: only on a computer.

## Library and reading sync (idea, not started)

The assistant is more useful if it knows what the reader owns and plans to read. CrossMux would send facts; the assistant learns
reasons from conversation. Send: a library catalogue (title and author from the SD card), reading status with dates (queued, reading,
finished, abandoned), short highlights and clippings, and a "want to read" mark (a queue shelf, since the reader cannot guess
intent). Existing pieces to build on: `ClippingStore`, `BookmarkStore`, reading stats and `StatsUploadClient`. Rules: the catalogue
goes to the owner's private service, never into git; keep highlights short; dedupe messy EPUB metadata on sync; the reader owns
status, conversation owns opinions.

## Generalizing for other CrossMux users (idea, not a priority)

Other readers will not have the owner's assistant. A possible path, none of it built:
- An "assistant provider" setting (endpoint, token, type): the owner's service, any OpenAI-compatible chat endpoint (a hosted one or a
  model on the home network), or a plain webhook. For compatible endpoints the portable core would gain a prompt builder (with a
  spoiler guard).
- Avoid keeping a provider API key on the device: prefer a small reference proxy (a free-tier Worker, an example in this repo) that
  holds the key, so the device keeps only a revocable token.
- Memory without any external service: a local reading journal on the SD card (books, status, dates, short notes), summarized into
  the prompt and exportable, with external memory services as an optional sync target.
- Privacy: off by default, a clear notice that page text leaves the device, no default cloud, no key shipped.
- Fit: for the public build it can be a normal setting-gated feature of CrossMux (the owner is free to choose), or an SD plugin
  (unchecked whether a plugin can add a reader action); translate the presets through the existing i18n system; voice only on
  boards with a microphone.

## Risks and open questions

- TLS needs free heap next to the reader and the page cache; test with a book open and record free heap before and after.
- E-ink refresh makes this a lookup tool, not a live conversation.
- Sending page text is a privacy and copyright choice: small, current page only, personal use.
- Needs Wi-Fi; maybe queue a question for later when offline.
- Spoiler guard: the brain must answer only from what has been read so far (progress is sent with each question).

## Test plan (when built)

Ten lookups in English and Spanish on a real book; time from tap to answer; free heap with a book open; check the brain's reading
memory stays small and correct after a week.
