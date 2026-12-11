# R3 audit lane -- notes and open questions

## Calls made where nothing was ruled

- **No face picks locks.** `GuiseAct::Pick` is new (appended, value 9) and none of the four
  faces carries it in `guises.json`. REMAN-ARTIFACTS section 9 rules "a dockhand who picks
  locks" breaks the illusion, and the nearest face to a lockpick would be a watchman -- but a
  watchman kneeling at a strange guest's box is a thief, not the Watch, so he breaks too. Seen
  (anyone in the room's sight rule), the face drops out of character; unseen, nothing moves.
  A priest of the Flame in sight pierces it instead, same as every other act.
  *Question: should any face ever carry a pick (say a shopkeeper at his own strongbox)?*
- **The playthrough buys Brann's knife, not a cutlass.** The audit asked for the cutlass
  "from Brann", but Brann's (`shops.json`) doesn't stock one -- Fenner's does, at 43C. A fresh
  DEVIN has 40C, and the Gull's room is 12C, so the cutlass and the night's bed don't both fit
  (a haggle holding the room back gets Fenner to 36C, which leaves 4C). The knife is on
  Brann's shelf at 4 royals and fights identically (`items.json`: edged, 11-13, one-handed
  grip timing), so the playthrough buys that, with the room's price held back, and the bed
  gets slept in. A separate test still buys the cutlass at Fenner's with a real haggle.
- **The duel's hand.** `duelFoe` now plays off the pose the renderer shows (`tellOf`: up and
  ready, drawn back, reeling, down), read a quarter second late (15 steps), and turns at most
  a full turn a second. The tell shows for the last 30 steps of every swing, never while a foe
  is still closing. Walking between fights (`walkBodyTo`) still turns freely; that's
  navigation, not reflexes.

## Things the real paths turned up

- **Nobody's ever on the Gull's guest floor.** No Gull actor's schedule climbs the stair, and
  the notice rule is same-floor only, so a pick upstairs is never seen at any hour. The pick
  check under a face is wired (`beginPick` / `probeLock` -> `notePickUnderPersona`) and the
  table half is tested, but "a dockhand picking in front of a witness" can't actually happen
  in the game yet. The test says so with a WARN instead of passing quietly. Needs somebody
  upstairs (a maid, a guest going to bed) -- that's a design call.
- **A shakedown or a caught hand on the street used to vanish.** `chooseWardTopic` returned
  early on any refused reply, so a lean the mark stared down (offence, crime set) never
  reached the crime ledger or the face -- the taproom always booked it. Fixed: the street
  books it the same way now. Neither twin talks on the street, both hashes held.
- **A fresh DEVIN can't have the cutlass and a bed.** 40C in the purse, 43C on Fenner's
  ticket, 12C for a room. No prices were touched. Worth a look: if the cutlass is meant to be
  the first-morning blade, the purse or the ticket wants a nudge.

## Wiring owed by another lane

- `src/client/main.cpp`'s run_client applies a confirmed `CreationResult` in two inline
  blocks (#84, #92). `render::applyCreationResult` (playthrough.hpp) is the same thing as a
  library call, so the playthrough and the real boot can't drift. The creation lane should
  swap the inline blocks for the call. This lane didn't touch main.cpp.
