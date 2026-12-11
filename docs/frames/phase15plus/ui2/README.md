# Phase 15+ -- ui2, the gutters and the edges

Round 2's director and player found words touching things: the screen's
edge, a frame rule, another plate, another highlight. This pass fixes the
ones they shot and makes the text probe catch the whole class, so the next
one fails a test instead of a review.

Every pair is `<name>-before.png` (the director's own frame off 547e6d1f's
wave) and `<name>-after.png` (this lane's exe, same flags plus
`--scale=1 --screenshot=<file>`, hidden desktop, `GRANADAD_CONTENT_DIR` on
this tree's `content`). `-720` is 1280x720, `-large` is TEXT SIZE LARGE, the
rest are 1920x1080.

The afters were re-shot on the follow-up with wave 4 merged in: whole lines
and a padded fill in the casebook, the header's gutter at LARGE, no
straight bearing ray on the local map, the far hail's TOO FAR on the
reticle's plate, and the case / rival / guild / errand rows on plates.

## What the probe checks now

`test_layout_audit.cpp` draws every page and HUD state at 1280x720,
1600x900, 1920x1080 and 2560x1440, NORMAL and LARGE, ward map tabs
included, and fails on any of:

- two plates or rows closer than the gutter (8 px at 1080, scaled);
- text or a plate on the screen's edge or on a frame rule;
- a highlight on a highlight;
- a talk band that's dropped the head of the newest line;
- a ".." cut while the row still has three cells free;
- a tab bar that's lost a tab (the title and the readout give way first).

## The pairs

- `talk-720-large` -- the band starts on the line's first row and pages
  down; it used to show "WAS ENOUGH." alone.
- `j-casebook-720-large` -- tabs off the top edge, OPEN's fill clear of
  CASEBOOK's, the log entry's fill has air round DAY 1.
- `options-video-720-large` -- ESC BACK is back; WINDOWED has a lip past
  its last letter.
- `options-controls-720` -- keys sit by their words; "14 MORE BELOW" isn't
  over TABS.
- `wanted-720` -- WANTED FOR BLOOD breaks onto two rows on a plate, a
  gutter under the compass.
- `block-720` -- GUARD UP is on the hand's plate, bottom right. Nothing
  mid-screen.
- `fight-720` -- a boot in the Thin Fellow's room. No "GABRI'S AT THE
  BARS." -- that's said at the bars only.
- `title-720` -- CONTINUE reads who, when and where, not a street toast.
- `credits-3-720` -- the CC-BY line always shows; the picture note wraps.
- `local-map-720`, `ward-map-720` -- footer keys have their words; the
  name under the cursor is drawn big enough to read.
- `cr-calling-own-720` -- CALLING keeps its tab.
- `taproom-720` -- SEEN LIT 99 QUIET stands on a plate.
- `save` -- no "NO PIC.." in the slot rows.

Not shot here: the ember prompt (WEAR HIM DOWN FIRST, no key, until he's
open) and the skin's prompt only on the skin are pinned by
`test_outfall_fight.cpp` G3 and `test_dungeon.cpp`.
