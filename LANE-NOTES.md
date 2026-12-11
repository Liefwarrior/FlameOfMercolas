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

# R3-PLAY -- the player critic's round (lane/p15-r3-play)

## What got picked, and why

- **D1, reach: unified, not foes stepping square.** Your swing now takes the foes' own
  neighbourhood -- anybody whose tile centre is within the grip's reach on both axes, ahead of
  you, inside 45 degrees either side of the crosshair (`OutfallDungeon::foeInSwing`). The
  ray still wins when it's on somebody. Why this way round: in first person you can see a man on
  your diagonal, so you should be able to cut him. Making foes shuffle square first would just
  make them dance. The hit-direction flash uses lane H's `Session::flashHit(HitSide)`. This
  branch carries a stub with the same name and signature that only records the side; delete it
  on the merge (it's marked in session.hpp).
- **D5, the duel.**
  - He paths round furniture now: a short breadth-first search inside his leash box, no
    allocation, fixed neighbour order, no corner-cutting.
  - A held blow only breaks his guard once he's bled to half (`kGuardBreaks*`). Above that,
    "HE TAKES IT ON THE BLADE. HIS GUARD HOLDS." The ember's precondition shape is untouched
    (worn, or the guard broken), so owner question 2 stays open.
  - CONFRONT says his line once, and that same press starts the fight: he's up and drawing,
    even if he couldn't see you round the table. The same goes for Merle.
  - The escape through the gap and the skin are r3-stage's (render side, off the ember's
    moment). Nothing sim-side was needed for it.
- **D4, the face slips through what you do.**
  - Any swing thrown under a face, in front of anybody, is judged as `Brawl`. A bare blade
    held more than a second and a half is judged as `Steel`. Both go through
    `Tavern::noteSeenActUnderPersona`, which checks the room's witnesses indoors and the
    street's sightlines outdoors, and uses the guises.json table as-is.
  - Under that table: a dockhand brawls, a watchman carries steel, a priest and a shopkeeper
    do neither.
  - On the slip, the ward's BLOW alarm goes off (the Watch closes, common folk give room) and
    the nearest common body says a `street.unmasked` line.
  - The reticle's "NO BLOW REACHES THEM" is gone. It was a lie: the street's been hittable
    since STREET SENSES.
- **D6.** Under the ward, everything on the surface is reckoned from the quay grate
  (`Session::reckonPoint`): the map's cursor and marker, the chart's bearings, and the
  casebook's bearings. M refuses down there (see the questions). No street place resolves under a dungeon tile (`bodyPlaceUnder`), and
  map travel says NOT FROM UNDER THE WARD. Lane M's map reads the same two calls.
- **D6, one resolver.** Every surface-name lookup goes through `Session::placeAtTile` --
  the body's own place, the map's cursor, the journal's "last met". A talk's site is written
  as the reckon point when it opens, so the journal never gets handed a dungeon tile to
  misread as a street.
- **The key does what the reticle names (r3-stage's finding).** Under the ward, `interact()`
  doesn't walk its own order any more -- it asks `resolveInteract()` and does the act the
  prompt was built from (`InteractTarget::act`). The Outfall's spots come from one sim
  answer (`OutfallDungeon::interactSpotAt` / `examineSpotAt`), so prompt and key use the
  same order and the same reach. The prompt used to measure Manhattan while the sim measured
  Chebyshev, and a press under "LOOK" five tiles off his table confronted the Thin Fellow.
  When the prompt names nothing, E does nothing. The street walk was already mirrored
  branch for branch, so I left it alone.
- **Arrival facing: south, kept and named** (`outfall::kEntryYaw`). The bars drop you two
  tiles off the Grate Arm's north wall, so south is the one direction that looks down the
  whole room to the Junction door. The grate, the direct world and a level-1 come-to all use
  it now (the come-to used to keep whatever way you fell).
- **D9.** A level-2 death wakes at the Parlour basin once you've seen the Parlour. Before that,
  you wake at the foot of the stair.
- **D11.** A pack row drops its note only when the head carries the row. A worn slot closes up
  to "TRINKET RING OF ILLUSION" instead.
- **D12.** One row, one mouth.
  - The first speaker to say a row owns it for the session: the street voice
    (`StreetVoice::owners_`) and the Session's own barks (defer, routed, the Watch's
    halt/sheathe/offence, unmasked). Somebody else's row is skipped, and a spent table goes
    quiet.
  - The thin tables got more rows. Claims don't survive a reload -- a reloaded street is a
    fresh street.
- **D15.** The NEW GAME line is "GABRI'S APPRENTICE, OFF THE BOAT AT DAWN."
- **D17. A mend point, not a healing wait.** The owner's SLEEP/WAIT line is in the code
  (`Tavern::sleepUntil`: a wait "touches no hit point"), so wait stays as it was. The mend
  goes before the first fight instead: the sack in the Grate Arm (already set
  dressed at 43.6, 48.6) is somewhere to LIE UP, the bedroll's own hour and terms, nobody
  awake near. The Junction's rats were the first thing biting, and the bedroll was past them.
- **Minor.**
  - A held key's auto-repeat no longer confirms a page. The E that opened the epilogue was
    turning its first card.

## Questions for the owner

- The Grate Arm's sack as a lie-up spot: fine as set dressing doing a job, or would you
  rather the first mend be something you write?
- Should a shopkeeper's face survive a punch? The table says no (fits: fence, smuggle). I left
  the table alone.
- The duel on real input (fists, no tell-reading driver) still kills a careless player: he
  swings every 72 steps, and a held guard softens his blows but drains you. Played to his
  tell it's winnable from full (the tests do it). Do you want his cadence slower, or is
  "read him or die" the Parlour you want?
- Under the ward, M doesn't open the street map any more -- it says "THE WARD MAP'S NO USE
  DOWN HERE." and names the room. My re-shoot with the cursor at the grate read "TARWALK -
  HERE", which is the same leak with better manners. A lead shown from the book still opens
  the map (reckoned from the grate). Would you rather have an Outfall plan on M one day?
