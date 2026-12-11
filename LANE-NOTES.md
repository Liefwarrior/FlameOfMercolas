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
- **Audit1's A4 tell windows will shift Hard.** My table was taken with the
  tells as they are on this branch. When A4 lands the Hard row wants a rerun
  (`driver/run-table.ps1`).

Things that need you:

- **The morning trader (first hour).** Jorun isn't a keeper -- he's a ward
  body with a borrowed name -- and whether a counter's keeper is AT the counter
  at 08:00 is the population schedule, which is hashed. Opening a stall in
  the morning moves the population baseline, so I didn't touch it. Say the
  word and say which counter (Brann's is closest to the Tarwalk).
- **Shared barks across boots (P8/D12).** Inside one sitting a row already
  belongs to the first mouth that says it (`StreetVoice::owners_`), so two
  people never share a line in a scene. The critic heard Petra, Jorun and Joss
  say the Kingsday row in three SEPARATE boots, and the owner table starts
  empty every boot. Making it stick across boots means saving it -- render-side,
  not hashed, but it's a save-format change, so it's yours to call. What I did
  fix: a stage direction like "(a small shape, gone before you look)" no
  longer gets a colon after the name, so it reads as something the urchin did,
  not something he said.
- **"GUARD UP" stands down under the lesson plate.** The guard label printed
  through the plate's body line at 720p; while the plate's up it says GUARD
  itself, so the label waits (`Session::blockLine`).
