# Phase 15+ -- the layout pass

Round 4's director capped the build at 5 for overlapping and clipped text, and
the player found the rest. This is the pass that fixes the words: where they
sit, what they sit on, and what they never sit on again.

Every pair is `<name>-before.png` and `<name>-after.png`. The afters and the
`-large` frames were re-shot on the ui2 follow-up with wave 4 merged (gutters, padded fills, the
header off the strip), so they match the game as it is now -- see
`../ui2/` for what that round changed and why. The befores are the
critics' own frames off 79a7a26c (round 4), the afters are this lane's exe with
the same flags plus `--scale=1 --screenshot=<file>`, shot on a hidden desktop
with `GRANADAD_CONTENT_DIR` on this tree's `content`. Names ending `-720` are
1280x720; the rest are 1920x1080.

Round 6 re-shoot: `j-casebook-720-large.png`'s picked entry reads "DAY 1
20:01 OPEN / TARRY JEK" because that lead isn't the one you follow any more
(play2: the compass follows only a lead you picked), so there's no "THE
COMPASS" to show -- the entry is whole, and the audit now fails any picked
entry drawn short. `hud-fight-after.png`: every band row stands on a plate;
with the warning and Gerta's line up the band has no room left for COAT
TURNS 2, so it goes rather than the plates.

## One row for every page (V1, V2, V12)

Every list -- barter, container, options, notes, talk, creation -- walks the
same ledger row now: a fixed pitch with a unit of air, the highlight inside its
own row, nothing drawn under it, values off the frame lines. The panels are a
leather ledger: heavy brass rules with a shadow, studs at the joins, ruled
lines where the dotted fields were.

- `oversell` -- LOAD 35/240 had the LANTERN highlight on it. Load and weight
  have their own row.
- `barter-720`, `container-720` -- ROPE and BOOTS were clipped by the row above
  them. Not any more.
- `options-controls-720` -- INVERT Y cut, `+9` sitting on the frame line. It
  says `12 MORE` on its own ground now.
- `j-map` -- the footer keys say their words (+ - ZOOM, < > NOTES, L LOCAL,
  M CLOSE) and the OVERVIEW fill stops before the 2.
- `j-casebook`, `j-sheet-720`, `talk-720` -- the notes and the talk page on the
  ledger. At 720p the notes keep the tight grid so the sheet keeps STREETWISE
  and THE FLAME.
- `title` -- CONT INUE was a bad I. It's a serif I now.

## Place labels (V3)

One label system: one label per place, doors first, clamped on screen, kept
apart, three at most, none from inside a doorway, and street names hang under
the eye line so they land on the street, not the sky.

- `st-08` -- the ghost TARWALK plate is gone.
- `piers` -- LONG PIERS was cut at the left edge.
- `grate-quay` -- THE LONG PIERS sat in the sky.
- `taproom-out`, `hud-fight` -- three labels stacked in the Gull's door.

## The band follows the room (V9)

- `junction-n` -- THE BARS ARE SAWN THROUGH... followed you into every room of
  the Outfall. It's said at the bars and clears when you leave the room.
- `taproom` -- the street carts' barks don't carry inside the Gull.

## No prompt on a plain wall (V16)

- `st-22-s`, `piers-epi` -- E - LOOK over plain planks is gone. The sign
  already names the building.

## The player's list

- `j-map-case-720` -- CASE 0/1 > THE GILDED GULL was drawn over the map's
  footer. Pages hide the street's rows now.
- `j-casebook-note-720` -- THE COMPASS HOLDS... landed on the footer keys. The
  page's note has its own row above the rule now (empty in the after, which is
  the point: there's air between the panes and the foot).
- `cr-review-720`, `cr-homeland-720` -- HOMEL.., YOUR.. cut with half the page
  empty. The list widens until nothing's cut, and the frame is the same frame
  on every step, so nothing jumps between NAME and REVIEW.
- `cr-past-720` (and `cr-quiz-720`, after only) -- NO ONE. THE.. is gone. The
  answers are whole in the list, wrapped, and the pane carries what they cost.
- `load-720` -- the browser said 11 DEC 11:04 at six in the morning. It shows
  your own clock now. The save still keeps UTC and the sim never sees either.
- `options-video` (and `options-video-720`, after only) -- WINDOW SIZE,
  BRIGHTNESS, SUBTITLES and SUBTITLE SIZE, all in the controls file.

A bracketed stage direction ("(a small shape, gone before you look)") goes up
as narration now, with no name on it. There's no frame for it here; the bark is
too rare to catch on a fixed drive.

## TEXT SIZE LARGE (round two)

VIDEO > TEXT SIZE > LARGE, every page at 720p. Each frame's words were audited
as they were drawn: nothing cut, nothing on anything else, nothing off the
frame.

- `j-sheet-720-large` -- the sheet goes a column a page (THE BODY, SKILLS,
  STANDING on the arrows), each at the full width.
- `j-pack-720-large`, `j-casebook-720-large` -- names whole in the list; the
  columns that won't fit step out, and the detail turns its lines over.
- `talk-720-large` -- the band rises to hold a whole page of topics, so
  TELL ME ABO.. is gone and MORE only ever turns a real page.
- `barter-720-large`, `container-720-large` -- at 720p the two ledgers can't
  set 64 columns at the large letters even with their margins given up, so
  they stay at the window's own letters (1080p goes large). Nothing cut.
- `load-720-large` -- each save's facts sit on a line under its name, and
  the keys turn over onto a second line.
- `local-map-large` -- the bearing's name turns over under its column.
- `options-video-720-large`, `cr-quiz-720-large`, `ward-map-720-large`,
  `title-720-large`.

## The quick ring and the street's names

The ring used to open over the signs' names (c13). They fade out as it opens
and back as it closes (`test_signage`, the quick ring case). No frame here:
the drive's spot has no sign in reach of the ring.
