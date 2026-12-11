# lane/p15p-feel -- notes and open questions

The duel-for-a-human pass off the round-4 player critic (P1, P2, P4, P7-P10, c23).
Things I decided without a ruling, so you can overrule them:

- **The duel teaches itself once.** First tell of the first Thin Fellow fight,
  the plate says GUARD and he holds his swing (three seconds at most) till your
  guard's up. His blade turns on yours, the ring goes gold, the plate says NOW
  -- SWING and he holds again till you do. Land it and it says GUARD, THEN
  ANSWER and never comes back. The wording is mine -- swap it in
  `session_duel.cpp` / `session_combat.cpp` if you've got better.
- **The answer is three times a jab at Fair and under, falling to twice at
  the top of the dial.** Mashing at a guard that's up goes on his blade for
  half and never opens him. Numbers are `kAnswerDamageQ8` /
  `kAnswerDamageAtBrutalQ8` in `dungeon.hpp`, tuned off the 250 ms bot table
  (`test_duel_feel.cpp`, skipped by default -- `--no-skip` to see it).
- **A hard NPC swing still breaks your guard and gives no opening.** That's
  the old rule (40 of 256 swings) and I left it: it's what makes Hard hard.
  If you want every caught blade to open him, it's one line in
  `noteGuardCatch`.
- **The aim assist only pulls when your hands are off the head.** Any mouse
  motion or arrow owns the view outright. 40 degree cone, a tenth of the error
  a step, capped. Only with a real window (`duelFeel`), never in a demo.
- **Hard's tell, past A4.** Rebased on audit1 locally and reran the table,
  and found round one's never left FAIR (a loaded save sets its own dial). At
  a real Hard, A4's 26-step tell still lost to the 250 ms hand 0 in 10, so the
  hard side of `foeTellSteps` runs its own curve now: 19 steps at +50 (4 in
  10 won), 15 at +100. The gentle side and 0 are A4's. `test_dial_fight`'s
  fair duel is re-pinned to this lane's duel -- worth a look when A4 and
  this lane meet on main, since both touch it.

Things that need you:

- **The morning trader (first hour) -- logged as your question.** I
  didn't touch the schedule. Turns out it's not the problem: at 08:00 all
  seven counters are open, keepers at their posts (Anchor jobs run seven
  bell to six). From the start tile (156,63), in tiles: Harl's Yard 17,
  Fenner's Pawn 25, the Slop-Chest 31, Squall's Apothecary 42, the Ropewalk
  88, the Hardtack Oven 89, Brann's Chandlery 97. Jorun isn't a keeper, so
  he never had a trade to offer. What was missing was knowing where to go,
  so now the counter's building and its keeper say OPEN TILL SIX BELL (or
  SHUT TILL SEVEN BELL) on the reticle, the map's place page has a TRADE row,
  the journal says it after WAS AT, and the first quiet moment in the street
  says "HARL'S YARD IS OPEN -- E 17. THE COUNTERS KEEP SEVEN BELL TILL SIX."
- **Shared barks across boots (P8/D12) -- left as is, by your call.** The
  content fix instead: Petra Barnacre, Jorun Yardarm and Joss Ashenpier (the
  three serfs standing by the start) have their own cells in
  voice_barks.json -- `pass.who.<name>` five lines each, `farewell.who.<name>`
  two each -- and their own cell is tried first. The Kingsday row moved out
  of pass.serf into Petra's. The family's farewell.serf is the director's
  (sim side) so I left it; the named goodbye swaps in on the voice row only.
  Lines are mine, in the ward's register: check them.
- A stage direction like "(a small shape, gone before you look)" no longer
  gets a colon after the name.
- **"GUARD UP" stands down under the lesson plate.** The guard label printed
  through the plate's body line at 720p; while the plate's up it says GUARD
  itself, so the label waits (`Session::blockLine`).
