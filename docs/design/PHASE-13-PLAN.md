# Phase 13 plan: journal and topic index

Issue: Uncbox #33. Spec: OBLIVION-PLAN section 8.6 ("Journal and topic index"). Base: main at
`7bc41b47` (12a and 12b merged). Built on `phase/13-journal-index`; the decisions are at the
bottom.

## What's already there

- `LearnedTopics` (12a): per topic, the turn learned, who said it (id and name), the source
  (reply, letter, notes), a seen flag. `TD v1` codec, conditional `LT12` hash fold.
- 25 topics in `content/raws/dialogue/topics.json`, each with a category (case 5, place 9,
  harbour 6, faction 3, person 2), `teaches`, `linkedLead`, `linkedLetter`, and `{id|surface}`
  markers in the answer text. Answers resolve person > job > faction > general > deflection.
- The casebook: `Casebook`, `casebook_page.cpp` with a three-tab page, `journalPanelView()` for
  the J-ring Journal tile, `Session::mapPlaceForLead`.

## What's missing (the gaps the plan names)

1. **No record of what was said.** `LearnedTopics` keeps the first teller only. A deflection
   isn't logged at all, so "the topics they refused" can't be shown.
2. **No index.** Nothing builds people, places and leads as entries, or cross-links them.
3. **No search, no filter, no alphabetical order** on the Journal tile.
4. **No way back** from an entry to the person who told you.

## Design

### Sim (new state, integers and short strings, like `LearnedTopics`)

`JournalLog`: an append-only log of asks, one row per `askTopic` that resolved
(`turn`, `actorId`, `speakerName`, `topicId`, `tier`, `deflected`, `text`). Capped at 256 rows;
past the cap the oldest repeat ask is dropped, never a first answer or a first deflection for
a (person, topic) pair. Lives next to `learnedTopics_` in `DialogueDirector`.

- Written from the one place that already resolves a keyword ask (`dialogue.cpp` around the
  `learn(...)` call), plus the letter and notes paths 12a already routes through
  `LearnedSource`.
- `EL v1` little-endian codec with atomic rejection of malformed payloads, same shape as
  `TD v1`, and a round-trip test (OBLIVION-PLAN 8.1 rule 2). Codec only; nothing saves yet.
- Conditional `EL13` hash fold: zero bytes when the log is empty, the Phase 8 and 11 pattern.
  The twin workloads never ask a keyword topic, so both baselines stay unmoved. I'll show them
  unchanged, twice each, and move nothing without your yes.

### Derived index (no state)

`JournalIndex`, a pure function of `LearnedTopics`, `JournalLog`, `TopicCatalog`, the
`Casebook` and the `NotableRegistry`. Four entry kinds:

| Kind | Source | Entry shows |
|---|---|---|
| TOPIC | learned topic (category case or harbour) | who told you and when, what they said, links out |
| PERSON | a speaker in the log, plus person-category topics | what you learned from them, what they refused |
| PLACE | learned topic with category place | who told you, leads and topics that mention it |
| LEAD | casebook leads the player has heard | the existing lead text, plus a CASEBOOK link |

Links come from three things that already exist: `teaches`, `linkedLead`, and the `{id|surface}`
spans in the text. Backlinks are the same graph reversed, so every link has a way back (a test
pins that). Sort is alphabetical on the title; the HUD font is uppercase, so the sort key is
ASCII-folded and stable.

### Page (existing terminal-panel register, no new widget family)

- The Journal tile opens on an **INDEX** page: a master list, alphabetical, with the Chart
  page's tab grammar for the filter (ALL / TOPICS / PEOPLE / PLACES / LEADS) on `< >` and LB RB.
- **Entry** page: title and kind above, the "told you" lines in the wide pane, the links as a
  numbered list below. Enter follows a link, Back pops. NEW marks stay from 12a.
- **Search**: `/` opens a one-line filter, typed letters narrow the list, Backspace edits, Esc
  clears. (A bare letter can't start it; J, M, L and C are all taken in the ring.)
- **Back to the conversation**: on a TOPIC or PERSON entry, a TALK row. If the speaker is within
  talk reach it opens their page through the real `talkToWard` / `Tavern::talkTo` path. If not,
  the row reads where they were last met and offers the map (`mapPlaceForLead`'s place rule).
- The casebook is untouched. It stays a page of its own; LEAD entries link into it.
- Centre of the screen stays empty under every state (`test_hud_diet`).

### Files

New: `native/include/granadad/sim/journal_index.hpp`, `native/src/sim/journal_index.cpp`,
`native/tests/test_journal_index.cpp`, `native/tests/test_journal_page.cpp`.
Touched: `dialogue.hpp/.cpp` (the log and the one write), `tavern.cpp` (the fold and the codec
hook, same spots as `LT12`), `render/session_panels.cpp` and `session_casebook.cpp` (the page),
`render/session.hpp`, `render/controls.cpp` (the verbs), `render/main.cpp` (capture flags),
`CMakeLists.txt`, the standard docs rows. No `content/` file changes, so the dialogue linter
needs one added rule only: every `{id}` marker target and `teaches` target must be reachable as
an index entry (it already checks they exist).

## Tests (the section 9 proof: "index built from a scripted conversation; link-back test")

1. **Log**: records answers and deflections; first-answer rows survive the cap; deterministic
   across two runs; hash fold writes zero bytes when empty.
2. **Codec**: round trip, plus truncated, bad magic, bad version, over-cap, control chars, an
   unknown topic when a catalog is passed. All rejected without touching the output.
3. **Index**: the scripted conversation (ask the-bloodletter of a docker, ask it of a watchman,
   get one deflection) builds exactly the expected entries, kinds, links and backlinks; every
   link target exists; alphabetical and filtered orders are stable.
4. **Search**: narrows to the right entries, empty string restores, no match shows the empty
   state, case folds.
5. **Link-back**: through the real `Session::interact()`; reach opens the speaker's page, out of
   reach shows the place row and the map offer.
6. **Page**: `test_hud_diet` centre-empty case for index, entry and search; every visible choice
   has a key on keyboard and pad.

## Captures (all through the real verbs, hidden desktop only)

Three new flags, same style as `--spell=`: `--journal-index`, `--journal-entry=<topic>`,
`--journal-search=<text>`. Shots: the index, a topic entry with its links, a person entry showing
a refusal, a search narrowing the list, and the link-back. Plus the standard set before and after
(they should be byte-identical, nobody opens the Journal on those lines).

## Gates, usage and order

One branch, `phase/13-journal-index`, one PR, two commits (sim and tests, then page and
captures). Docker gate and `verify-windows` once on the final commit, plus both twin gates twice.
One short sim-only ctest run in between so the page work doesn't sit on a bad log. Three critics
once, one fix round at most. About 1,100 lines of C++, 500 of tests, no art, no content.

## Decisions (taken)

1. **12b has landed.** It's on main now, so 13 sits on top of it. The index uses the 12b page
   for everything it draws, and link-back opens the speaker's real 12b page.
2. **Store the text.** The log keeps the raw answer line, markers and all, so an entry shows
   what they actually said, not what they'd say today. Same precedent as `LearnedTopics`
   keeping the teller's name.
3. **Search is `/` on the keyboard.** The pad gets the filter tabs (LT RT, D-pad sides),
   bumper paging and Y to jump to the next letter, no typing. The pad's foot says
   "/ SEARCH (KEYBOARD)" so nobody wonders where it went.
4. **Out of reach shows where you met them.** The row reads something like "MASTER VENN WAS
   AT THE GILDED GULL" and takes you to that place on the ward map, with "MASTER VENN --
   LAST MET: THE GILDED GULL" across the map's header while it's showing that place. In
   reach it's TALK TO, and that goes through the real `interact()`, same as pressing E.
5. **Baselines don't move.** The `EL13` fold writes zero bytes while the log is empty, and the
   twin workloads never ask a keyword topic. If the twin gates disagree I stop and ask before
   re-blessing anything.

### Where it ended up different from the plan above

- **The index sits over the casebook page, it doesn't replace it.** J still opens the book
  like always. From the book, I (or Y on the pad) opens the index, and `/` goes straight into a
  search. Esc walks back out a step at a time. Swapping the Journal tile's default would've
  broken the book's own nav and every casebook capture for no real gain.
- **Letters and notes aren't in the log.** `LearnedTopics` already says a topic came from a
  letter or your notes, and the entry shows it ("HEARD FROM A LETTER"). The log is only for
  things people said to your face.
- **The page code is its own file**, `render/session_journal.cpp`, not split across
  `session_panels.cpp` and `session_casebook.cpp`. The routing is `Session::routeJournalKey`,
  the 12b `routeTalkingKey` shape, so the tests and the window drive the same router.
- **Sort drops a leading THE**, so THE OUTFALL files under O.
- **No linter rule added.** Every marker and `teaches` target is a topic, and every learned
  topic is an entry, so the extra rule had nothing left to check.
- **Two more capture flags**, `--journal-talk=<key>` and `--journal-away=<key>` (walk out
  onto the street first), for the link-back shots.
- **The codec isn't a save yet.** `EL v1` is a codec and its round trip, same as `TD v1`. No
  save path calls either one; that's phase 14's job.
- **People are keyed by who they are, not their name**, so two people whose names look the
  same stay two entries.
- **The page, after the first critic round:** the list's row is highlighted and the pane
  above previews it (what it is, who told you and when, the gist). An entry shows every ask
  behind it, dated, and scrolls with `[` `]` (LB RB) and the same ^ v marks the conversation
  uses. A person's entry groups TOLD YOU and TURNED YOU DOWN. Links say their kind and come
  grouped, people first, with the way back (TALK TO or WAS AT) on top. Keys sit on a foot
  in the casebook's key-cap style, and the commit verb is the row's (TALK, SHOW ON MAP,
  FOLLOW). The filter and the search line sit on the list's rule. The casebook's own foot
  gets an INDEX key once somebody's told you something.
