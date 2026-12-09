# Phase 13 plan: journal and topic index

Issue: Uncbox #33. Spec: OBLIVION-PLAN section 8.6 ("Journal and topic index"). Base: main at
`7bc41b47` (12a and 12b merged). Built on `phase/13-journal-index`.

This is what shipped, after two critic rounds. The gaps below are what was missing going in;
everything from Design down describes the thing as it is now. The decisions, and the places it
moved off the first plan, are at the bottom.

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

### Page (the 12b conversation surface, no new widget family)

- **Over the casebook page, not instead of it.** J opens the book like always. Once somebody
  has told you something the book's foot shows an INDEX key: I on the keyboard, Y on the pad.
  `/` from the book goes straight into a search.
- **The list**: alphabetical (a leading THE doesn't count), filter tabs ALL / TOPICS / PEOPLE /
  PLACES / LEADS on Tab, `< >` or the triggers and the D-pad's sides. The row under the
  cursor is highlighted and the top band previews it: its title and kind, where it first came
  up, who turned you down on it, and the gist (the latest real answer and who said it).
  PERSON rows say TURNED DOWN when they did. The filter, the count and the search line sit on
  the list's rule; PAGE shows on the foot when the list runs past one page.
- **An entry**: the top band says what it is in a line or two. A topic or place says where it
  first came up, once ("FIRST CAME UP IN YOUR NOTES, DAY 1 20:00.") and names whoever turned
  you down. A person says what they told you, what they wouldn't, and where you last met. Every
  ask behind the entry runs down a reading column in the left gutter, dated on the case clock
  ("DAY 1 20:00 -- MASTER VENN TOLD YOU: ..."), a person's grouped TOLD YOU before TURNED YOU
  DOWN. The column turns a page at a time on `[` `]` (LB RB), never opens a page on a blank or
  strands a paragraph's first line at the foot, and reads "1/3" with the ^ v marks when
  there's more. Below, the ways on: the way back first, then links with their kind, grouped
  people first, refusals marked.
- **Search**: `/` opens the line, letters narrow the list, Backspace erases, Enter keeps, Esc
  clears. The pad doesn't type: its Y jumps the list to the next letter and the foot says
  which ("Y TO M"). There's no keyboard-only search hint on a pad, and Y does nothing on an
  entry.
- **The way back**: TALK TO them when they're in reach, through the real `interact()`. Out of
  reach the row reads "MASTER VENN WAS AT THE GILDED GULL" and opens the ward map on that
  place, with "MASTER VENN -- LAST MET: THE GILDED GULL" across the map's header while it
  shows that place.
- **Keys** sit on a foot under the list in the casebook's key-cap style, KEY then VERB, and the
  commit verb is the row's (TALK, SHOW ON MAP, OPEN IN BOOK, FOLLOW).
- The centre of the screen stays clear under every state at every size (`test_hud_diet`): two
  bands and the left gutter, nothing in the middle.

### Files

New: `sim/journal_index.hpp/.cpp`, `render/session_journal.cpp`, `render/scripted/journal.cpp`,
`tests/test_journal_index.cpp`, `tests/test_journal_page.cpp`.
Touched: `dialogue.hpp/.cpp` (the log and its one write), `tavern.hpp/.cpp` (the fold, the codec
and the talk clock), `render/dialogue_view.hpp/.cpp` (top-anchored history, the band subject,
the key foot, the side column), `casebook_page` and `session_casebook.cpp` (the INDEX key),
`session_dialogue.cpp` and `session_interact.cpp` (the case clock into every ask and every
learned topic), `session_map.cpp` and `map_view.cpp` (the banner, a bearing that fits),
`main.cpp` and `scripted/smoke.cpp` (capture flags), the standard docs rows. No `content/`
changes.

## Tests (the section 9 proof: "index built from a scripted conversation; link-back test")

`test_journal_index.cpp` (sim):

1. **Log**: keeps answers and refusals; every cap branch, including
   the one where every row is a first and the new ask is a repeat (it's dropped).
2. **Codec**: golden bytes for a one-row `EL v1` log; round trip; truncation, bad header, bad
   rows and an unknown topic against the catalog all rejected without touching the log.
3. **Hash fold**: zero bytes when the log is empty, moves when it isn't.
4. **Index**: built from a conversation with two speakers; people keyed by actor id, so two
   whose names fold the same stay two; links and backlinks both ways.
5. **A real casebook**: `CasebookRaws::load` and `Casebook::begin`, a lead heard, and the
   LEAD entry with its topic and lead links both ways.

`test_journal_page.cpp` (the page, through `Session::routeJournalKey`, the window's router):

6. **Link back**: through the real `interact()`. In reach opens their page; out of reach opens
   the map with the LAST MET banner, which clears when the map closes.
7. **Keyboard and pad**: filters, search, paging, letter jump; every key on the foot is one the
   device has; Y names its letter and does nothing on an entry.
8. **Master and detail**: the highlighted row and its preview; the source said once; who
   turned you down named; every ask in the column; the column turns a page at a time.
9. **The clock**: a session started at 20:00 dates its asks DAY 1 20:00, and an ask a minute
   later dates later.
10. **The column**: sits in the left gutter at all three sizes with room for six lines or
    more, and its pages turn on whole thoughts.

`test_hud_diet.cpp`: the index, a person, a topic, a topic turned a page, a search and an empty
search keep the centre clear at 640x360, 1280x720 and 1920x1080, on keyboard and pad, and an
open entry's column really draws.

## Captures (all through the real verbs, hidden desktop only)

`--journal-index`, `--journal-entry=<key>`, `--journal-search=<text>`, `--journal-talk=<key>`,
`--journal-away=<key>` (walk out to the street first, for the banner) and `--journal-book` (the
casebook page with its INDEX key). Each plays the same scripted conversation first: Maell and
Venn on the Bloodletter, Venn turning down black ichor. Plus the standard set before and after,
byte-identical (nobody opens the journal on those lines).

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
   bumper paging and Y to jump to the next letter, no typing. Its foot names the letter Y goes
   to and offers nothing a pad can't press.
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
  letter or your notes, and the entry shows it ("FIRST CAME UP IN A LETTER"). The log is only for
  things people said to your face.
- **The page code is its own file**, `render/session_journal.cpp`, not split across
  `session_panels.cpp` and `session_casebook.cpp`. The routing is `Session::routeJournalKey`,
  the 12b `routeTalkingKey` shape, so the tests and the window drive the same router.
- **Sort drops a leading THE**, so THE OUTFALL files under O.
- **No linter rule added.** Every marker and `teaches` target is a topic, and every learned
  topic is an entry, so the extra rule had nothing left to check.
- **Three more capture flags**, `--journal-talk=<key>` and `--journal-away=<key>` (walk out
  onto the street first) for the link-back shots, and `--journal-book` for the way in.
- **The codec isn't a save yet.** `EL v1` is a codec and its round trip, same as `TD v1`. No
  save path calls either one; that's phase 14's job.
- **People are keyed by who they are, not their name**, so two people whose names look the
  same stay two entries.
- **One clock.** Asks and learned topics were stamped with seconds since the session
  started, so a run that began at 20:00 read DAY 1 00:00. They carry the casebook's case
  clock now (start hour plus everything since). Only runs that learn a topic write different
  bytes, and the twin workloads don't.
- **The entry reads down a column.** Two rows of top band cut answers off mid-sentence, so
  the asks moved to a reading column in the left gutter, beside the centre and clear of it.
- **The page, after the first critic round:** the list's row is highlighted and the pane
  above previews it (what it is, who told you and when, the gist). An entry shows every ask
  behind it, dated, and scrolls with `[` `]` (LB RB) and the same ^ v marks the conversation
  uses. A person's entry groups TOLD YOU and TURNED YOU DOWN. Links say their kind and come
  grouped, people first, with the way back (TALK TO or WAS AT) on top. Keys sit on a foot
  in the casebook's key-cap style, and the commit verb is the row's (TALK, SHOW ON MAP,
  FOLLOW). The filter and the search line sit on the list's rule. The casebook's own foot
  gets an INDEX key once somebody's told you something.
