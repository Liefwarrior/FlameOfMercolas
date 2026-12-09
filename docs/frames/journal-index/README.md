# Phase 13 -- journal and topic index frames

Proof shots for Phase 13 (OBLIVION-PLAN 8.6, "Journal and topic index"): the index built from what
you've actually been told, the entry pages, search, and the way back to the person who told you.

- **Base ("before"):** `7bc41b47` (origin/main, 12b merged)
- **Branch ("after" and the journal shots):** `213d09a7` (`phase/13-journal-index`)

Every shot went through the real verbs, 1280x720 (`--width=1280 --height=720 --scale=1`), on the
hidden desktop, with `GRANADAD_CONTENT_DIR` pointing at that tree's `content`. The journal flags
set the clock to 20:00 themselves and script the same three asks (the bloodletter of Father Maell
and of Master Venn, black ichor of Venn, who turns you down).

## Journal shots

- `journal-index.png` -- `--journal-index`. The index, all 8 entries, cursor on row 1, the preview
  up top.
- `journal-entry-bloodletter.png` -- `--journal-entry=the-bloodletter`. A topic entry: where it
  first came up, both people who told you and when, links out by kind.
- `journal-entry-venn.png` -- `--journal-entry=master-venn`. A person entry: what he told you, what
  he turned down.
- `journal-search-ichor.png` -- `--journal-search=ichor`. Search narrowing the list to one row.
- `journal-talk-venn.png` -- `--journal-talk=master-venn`. Link back with Venn in reach: his real
  conversation page opens.
- `journal-talk-maell.png` -- `--journal-talk=father-maell`. Link back with Maell out of reach:
  the ward map opens on where you last met him.
- `journal-away-maell.png` -- `--journal-away=father-maell`. Walks out to the docks first, so the
  "LAST MET" banner shows from somewhere else.
- `journal-book.png` -- `--journal-book`. The casebook page with the INDEX key, the way in.

## Standard before / after pairs

Same flags on base and branch. All seven are byte-identical -- nobody opens the journal on these
lines.

- `before-street-morning.png` / `after-street-morning.png` -- `--smoke=0 --hold --time=8`
- `before-street-dusk.png` / `after-street-dusk.png` -- `--smoke=0 --hold --time=19`
- `before-street-night.png` / `after-street-night.png` -- `--smoke=0 --hold --time=22`
- `before-gull.png` / `after-gull.png` -- `--threshold=gull --time=20`
- `before-piers.png` / `after-piers.png` -- `--threshold=piers --time=9`
- `before-pitch-up.png` / `after-pitch-up.png` -- `--smoke=0 --hold --time=8 --pitch=45`
- `before-pitch-down.png` / `after-pitch-down.png` -- `--smoke=0 --hold --time=8 --pitch=-45`

## Known rough edge

The entry's reading column is narrow, and it splits a highlighted keyword mid-word
(`THE OUTFALL GRAT` / `E.`). Owed as a follow-up, see the PR.
