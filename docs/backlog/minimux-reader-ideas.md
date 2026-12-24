# MiniMux on the reader: ideas, most promising first (2026-12-24)

What MiniMux has to work with on CrossMux today: the text around your position (Ask), per-book stats (reading time,
recent pace, skimmed pages, start and finish dates, time of day and day of week), bookmarks, dictionary lookups, the library index (title, author, series, genre), and now your reactions (loved it .. didn't like
it, did not finish, a note). On the brain side it knows your life: memory facts, to-dos, calendar, projects, the
watch and the pod. The best ideas join those two.

Each idea: what it is, what MiniMux learns about you, what it needs, and why it ranks where it does.

## The owner's rules (2026-12-24)

- **Books read on another reader:** much of the library was moved over from the X4 already read. Long-press a book in
  the Library: Mark as Finished, then the rating opens by itself; "Rate this book" rates any book, any time, and shows
  the current rating. Rated books count as read even if not marked finished. Built.
- **New books:** the rating opens by itself at the end of a book, once per book. Built.
- **No highlights:** the owner does not highlight, so nothing here depends on highlights.
- **Recommendations:** always the next book of the series being read, plus a change of pace (a different kind of
  book). Once a series is complete, anything, favouring a change of style. Built (brain library.js, seriesPlan).

## 1. A reading memory per book: "story so far", people and places

- **What:** the brain keeps a spoiler-safe running summary for each book, plus a short list of characters, places and
  terms with one line each, built only from text you have already read. "Who is Loken again?" works instantly, with
  no passage needed. Coming back after 7+ days, opening the book shows a 5-line "Previously" page before your spot.
- **Learns:** which books you lose track of (you ask "who is this" a lot: big casts), and how long you leave books
  before returning.
- **Needs:** the reader sends each finished chapter's text, or a digest of it, on the next network boot (you already
  send up to 12 KB per Ask). The brain summarises it once per chapter and stores it in D1 per book. The cost is one
  cheap model call per chapter.
- **Why first:** it makes every Ask better and cheaper (a summary instead of 12 KB of passage), and it solves the
  biggest problem with long series like the Horus Heresy, keeping track. It also builds on what is already there.

## 2. Learning taste from how you read, not only from ratings

- **What:** a "reader model" from signals the T5 already records: pace per book (fast means hooked), skimmed pages
  (where you skim tells what bores you: description, battles, politics), sessions per day, books opened and not
  continued, time to finish, re-reads, dictionary lookups (how hard the prose was for you).
  Ratings then confirm or correct it.
- **Learns:** what actually holds your attention, often different from what you would say. For example, you may
  read action twice as fast as politics, or drop books with slow first chapters.
- **Needs:** add pace and skim count to the library sync (small). The brain keeps a few derived
  numbers per book, and the recommendation prompt gets one line per book ("read in 9 days, fast, few skims").
- **Why high:** no extra effort from you, and it makes "What should I read next?" much sharper. Recommendations can
  explain themselves: "you flew through X".

## 3. Better check-ins: tiny, at natural moments

- **What:** replace the single end rating with moments that cost one tap:
  - end of a chapter, now and then: "Hooked / OK / Dragging" as a strip on the chapter page, ignorable;
  - end of book: the rating (built now), plus one optional question picked by MiniMux ("Would you read the next one
    in the series?", "Was the ending worth it?");
  - a book untouched for 3 weeks: on the next Ask, "Still reading Y, or drop it?";
  - the pod or the watch can ask too: "How's Dune going?" while you are away from the reader.
- **Learns:** where books lose you, which series you continue, and your opinions in your own words (the memory
  model already turns words into facts).
- **Needs:** a small chapter-end strip in the reader and a "pending questions" list in the brain, which the reader
  and the watch pick up.
- **Why high:** you asked for this; each answer is quick to give and worth a lot to the model.

## 4. The next book shows up by itself

- **What:** following the rule above: when the next book of a series is not on the reader, MiniMux says so and,
  where you have it, fetches it. Plus a "want to read" shelf on the reader and MiniMux picks. MiniMux finds candidates in sources you
  control (your Calibre/OPDS server, Standard Ebooks or Gutenberg for free classics) and the next network boot
  downloads them into `/Buks/MiniMux picks`, with one line on why each was picked.
- **Learns:** whether you open what it picks, which teaches it more than any rating.
- **Needs:** the OPDS client already exists on the reader; MiniMux needs a catalogue search, and a pick list the
  reader fetches. Legal sources only.
- **Why middle:** high payoff, but it depends on good sources and on taste data from 1-3 first.

## 5. Reading with the rest of your day

- **What:**
  - the morning brief: "27 min left in the chapter, 3 h to finish the book at your pace";
  - the pod and the watch know the current book and the story so far ("Where was I in Dune?");
  - travel or an event on the calendar: "you have a 4 h flight Friday; Book X fits it";
  - bedtime: lighter books suggested late at night if your pace drops after 23:00.
- **Learns:** your rhythms: when and how long you read, and how reading fits your days.
- **Needs:** reading stats in the library sync (time-of-day buckets already exist); the brief and calendar already
  exist.
- **Why middle:** nice touches that make MiniMux feel present, but each is small.

## 6. Talking about the book after you finish it

- **What:** an end-of-book conversation on the reader or the pod: themes, what the ending meant, how it compares to
  others you read, and spoilers allowed now. A book club of one. Two readers in one home, each with their own brain, could share a
  \"we both read it\" discussion while keeping each person's memory private.
- **Learns:** deep opinions, the best signal for taste and for knowing you.
- **Needs:** a "finished" mode for Ask that lifts the spoiler guard, plus the reading memory from 1.
- **Why middle:** high value for books you loved; less used otherwise.

## 7. Words and languages

- **What:** dictionary lookups become a word list. A short quiz on the watch, and "words you looked up this month".
  For Spanish books: explain a sentence, or compare it with an English translation.
- **Learns:** your vocabulary and how comfortable you are in each language.
- **Needs:** dictionary history is already recorded; add it to the sync and a watch card.
- **Why lower:** useful if you read in both languages or hard prose; otherwise a curiosity.

## 8. Pictures on e-ink: maps, family trees, timelines

- **What:** the brain draws a character map, family tree or timeline, spoiler-safe and from the reading memory, and
  the T5 shows it as a page (the reader already shows BMP images).
- **Learns:** little; this is a helper.
- **Needs:** image rendering on the brain (SVG to 1-bit BMP) and an image viewer page (exists).
- **Why lower:** impressive for epics, but heavier to build, and the text version from 1 gets most of the value.

## 9. A face that remembers

- **What:** MiniMux's face on the sleep screen, with a line of what it noticed ("3 days in a row. 41% of Dune.")
  or a question for tomorrow.
- **Learns:** whether nudges help you read more (streaks) or annoy you (ignored).
- **Needs:** the sleep screen already supports custom content; the brain sends a line with each sync.
- **Why last:** charming, small, and it depends on everything above for something good to say.

## What MiniMux would know, and how to keep it yours

Taken together: your taste (genres, pace, endings, series loyalty), your attention patterns, your rhythms, your
vocabulary, and, through ratings, notes and conversation, your values and interests. That is very personal, so:

- all of it stays in your private brain (D1), never in git;
- MiniMux Link gets a "What MiniMux knows about my reading" page, with delete per book or per item;
- nudges are rare and easy to turn off;
- the costs show (the cost log and screen now exist), so each feature can be judged by what it costs.

## Suggested order

The rules above are built. Then 1, 2 and 3 together make the core: MiniMux knows the story, knows how you read, and
asks the right small questions. Then 4 once there is enough taste data.
