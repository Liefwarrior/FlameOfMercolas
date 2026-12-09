# Phase 12b -- Conversation Page and Layout Frames

Proof captures for Phase 12b (`OBLIVION-PLAN.md` section 8.6 Layout): the Morrowind-style conversation page, inline keyword highlighting and inverted-fill cursor, dim `NEW` marks on newly learned topics, widow-free keyword-safe wrapping, and scrolling reply history inside the top band.

- **Base commit ("before"):** `6cbdf2ef` (`origin/main`)
- **Branch code commit ("after" & dialogue frames):** `11629962` (`phase/12b-dialogue-page`)

## Conversation Page Frames (`--dialogue-page=<mode>`)

All five were shot at `1280x720` (`--width=1280 --height=720 --scale=1`) through the real `Session` verbs (`Session::interact`, `Session::chooseTopic`, `Session::moveKeywordCursor`, `Session::scrollReplyHistory`):

- `dialogue-keywords.png` -- `--dialogue-page=keywords --width=1280 --height=720 --scale=1`:
  Master Venn asked `"the-bloodletter"`. Shows three inline keywords (`THE OUTFALL GRATE`, `THE MISSION`, `BODY`) in the page accent with the inverted-fill cursor on `THE MISSION`, the top-right `^` scroll mark, clean widow-free wrap (`IN FOR RITES.`), dim `NEW` marks on `THE MISSION BODY`, `MISSION OF THE FLAME`, and `THE OUTFALL` (while `THE BLOODLETTER` has already cleared its `NEW` mark), and an unobstructed centre view.
- `dialogue-person-a.png` -- `--dialogue-page=person-a --width=1280 --height=720 --scale=1`:
  Father Maell asked `"the-bloodletter"` (Tier 1 personal answer). Shows his distinct reply with `THE OUTFALL GRATE` under the inverted-fill cursor, `FLAGSTONES` highlighted, and `BLACK ICHOR   NEW` in the topic list.
- `dialogue-person-b.png` -- `--dialogue-page=person-b --width=1280 --height=720 --scale=1`:
  Master Venn asked the exact same topic `"the-bloodletter"` (Tier 4 general rumor). Shows a different answer from a different person on the same topic, with `THE OUTFALL GRATE` under the cursor and `THE MISSION` / `BODY` highlighted.
- `dialogue-deflection.png` -- `--dialogue-page=deflection --width=1280 --height=720 --scale=1`:
  Master Venn asked `"black-ichor"` (Tier 5 voiced deflection). Shows his greeting, a one-row blank paragraph gap, and his deflection line (`MY BOOKS TALLY COIN AND STOCK, NOT DOCKYARD GHOSTS.`) with focus cleanly back on the topic list.
- `dialogue-scrolled.png` -- `--dialogue-page=scrolled --width=1280 --height=720 --scale=1`:
  Multi-reply conversation with Master Venn scrolled up two rows. Shows the older reply (`THE SEWER GRATE IN THE SEAWALL...`) inside the top band plus both `^` and `v` scroll indicators at the top-right of the reply pane.

What these frames do NOT show on their own: live key-by-key wrap-around, `Enter`/`PadA` asking the focused keyword, `1`-`9` topic selection, `NEW` clearing on `markSeen`, and `PageUp`/`PageDown` / `LB`/`RB` scrolling both ways. Those are verified by `--dialogue-page=drive-kb`, `--dialogue-page=drive-pad`, and `native/tests/test_dialogue_page.cpp`.

## Standard Before / After Pairs

Shot with identical flags on base `6cbdf2ef` (`before-*.png`) and branch `11629962` (`after-*.png`) to confirm no unintended changes outside the conversation page:

- `before-street-morning.png` / `after-street-morning.png` -- `--smoke=0 --hold --time=8`
- `before-street-dusk.png` / `after-street-dusk.png` -- `--smoke=0 --hold --time=19`
- `before-street-night.png` / `after-street-night.png` -- `--smoke=0 --hold --time=22`
- `before-gull.png` / `after-gull.png` -- `--threshold=gull --time=20`
- `before-piers.png` / `after-piers.png` -- `--threshold=piers --time=9`
- `before-pitch-up.png` / `after-pitch-up.png` -- `--smoke=0 --hold --time=8 --pitch=45`
- `before-pitch-down.png` / `after-pitch-down.png` -- `--smoke=0 --hold --time=8 --pitch=-45`
