# Phase 15 -- handoff

> **STANDING GOAL (the owner, 2026-12-10): read `C:\repositories\fom-p15-notes\GOAL.md` FIRST,
> every tick.** Phase 15+ is a persistent goal: a checklist of "done when" boxes, guardrails, a
> work loop and a ledger. Work the highest unblocked box, check a box only with evidence, and
> append to its Ledger. PR #23 being open is NOT done. Mark the baton `done` only when every box
> is checked. Expect the long haul: performance needs serious work.

This is the live state of Phase 15 (Uncbox#35, OBLIVION-PLAN 8.8), so anyone can pick it up
cold and keep going. It gets updated at every milestone. If what's here disagrees with
`git log`, trust the log and fix this file.

## The baton -- who's working right now (READ THIS FIRST)

Two sessions, A and B, trade this phase overnight. They're never
both working the tree at once. Who's working lives in `C:\repositories\fom-baton.json`
(outside git), and `scripts\baton.ps1` reads and writes it.

1. **Every 20 minutes, each side checks:**
   `pwsh -NoProfile -File C:\repositories\fom-p15\scripts\baton.ps1 status -Who <claude|gemini>`
   - `VERDICT: WAIT` -- the other side is working. Do nothing and touch nothing.
   - `VERDICT: TAKE` -- nobody's working: the holder released it, or went quiet, meaning its
     lease ran out AND no file in the tree changed for 45 min. Run `take -Who <you>`, then
     work from this file.
   - `VERDICT: DONE` -- the phase is finished. Stop checking.
2. **While you hold it**, run `beat -Who <you>` at every step. That gives a 45 min lease.
   - Before a long step, beat with a longer lease: the gate is `-Minutes 30`, verify-windows
     is `-Minutes 90`.
   - Builders editing files count as alive on their own.
3. **When you stop**, whether at a clean milestone or near your usage limit:
   - commit and push what's finished
   - put the rest in this file's Log ("left uncommitted: ...")
   - run `release -Who <you> -Note "where I stopped"`
   - If you just run out mid-step, the lease runs out and the other side takes over on its
     own within about an hour.
4. **When you take over:**
   - `git fetch` first.
   - Read the baton's note, this file's Log, and `git status` to see the uncommitted work the
     last holder left. Finish it rather than redoing it.
   - Uncommitted edits in the tree are the last holder's work, not junk. Never reset or
     clean them.
5. **When the PR is open**, run `done -Who <you> -Note "<PR url>"`.

## Independent review of #23 and its fix rounds (2026-12-10)

Fresh critics on 8bb1d2d4 scored **director 5, auditor 6, player 3**, so the phase sits at 3
(lowest governs, bar 8). The full reviews are in the session scratch folder. The ranked list
below is what fix round 1 is about.

### F1 -- reachable, ordered, persistent (sim, map, save)
1. **HARD DEAD END: the level-2 stair climbs UP onto a ledge.**
   - `vertical()` tries the climb before the drop, and the generator puts walkable floor over
     the whole footprint.
   - Fix: solid rock at z+2 above both levels (this also fixes #2), a down-stair that drops,
     and a "DOWN THE STAIR" prompt. Re-bake with the Java importer.
   - PROVE IT WITH A REAL BODY WALK: a pad script from the grate to the exit. No teleports.
2. **Roof softlock.** Level-1 walls auto-climb onto open sky.
3. **Sequence break.** Merle's lift opens without the Thin Fellow being met. Lock the lift
   until he's escaped.
4. **Crossing the grate rebuilds the world.**
   - Re-entry respawns the bosses and the ring.
   - Continuing after the credits resets the district and the rented room.
   - The courier hail re-arms.
   - Fix: carry or persist the dungeon state, the ward and the Gull, or refuse re-entry,
     and keep the surface state across the round trip.
5. **The case closes on the surface** (the `drowned-hold` lead has `"close": true`). It must
   close in the dungeon -- the Parlour, per the draft.
6. **The exit isn't at Merle's floor.** It must come up at the `dungeon_seam_merles_floor`
   area, about (119,53,z19), and the text must stop saying "BY THE WEIGHHOUSE".
7. **Save rules.**
   - SESS was bumped to v2. Put it back to v1 and append the new field instead.
   - New data rides untagged on the tavern and people sections. Move it to its own optional
     tagged sections.
   - The Phase 14 compatibility test is synthetic. Use a REAL save made with the 383b1018 exe:
     `C:\repositories\fom-p13-base\dist\granadad.exe` is that build.
8. **The playthrough skips the trail** with direct casebook calls. Make the dungeon half walk
   for real, or stop claiming "real verbs" in the frame README.

### F2 -- fights and the ring (combat, persona)
1. **The bosses are HP counters.** `strikeAt` ignores facing and its 4-tile reach, and
   neither boss hits back. Make them real combat actors.
   - The Thin Fellow's shed and escape happen only when the FLAME catches him, per the draft.
   - **The owner's ruling, 2026-12-10: an EMBER FROM GABRI.** The MC has no Flame of their own
     (MAGIC-CANON 5.5).
     - Before the MC goes under, Gabri (the Wielder, the MC's master) hands over a lantern lit
       from the Flame. It's guaranteed and can't be missed.
     - Opening it on the Thin Fellow IS the Flame catching him: the shed skin, the escape, and
       the mark across his face.
     - Maell's harmful links (sting, scald) no longer count as the Flame. They're just links.
     - With the ember guaranteed, nobody can be stranded behind the lift lock.
   - Steel and fists alone can't finish him.
   - "The Flame catches him" plays only on a Flame hit.
2. **The Old Stone has nothing in it.** Give it a few of the agent's people (sleeve-knives,
   one or two wrist scars) and rats, as real hostiles, if the combat actors allow it.
3. **The ring's out-of-character break skips street pickpocketing and leaning.**
   `session_dialogue.cpp:1015` sends PICK THEIR POCKET and LEAN ON THEM to the true identity.
   The owner's own example, a watchman lifting a purse, must break the guise.

### F3 -- staging and the ending (art, HUD, text)
1. **The Parlour isn't a scene.** Dress it as a front room: chair, table, lamp, basin. Leave
   Tam Sedge's SKIN as a prop, cut a visible gap, and stage the escape.
2. **Level 2 doesn't read as a crypt edge.**
   - Stone vault ceilings instead of the tavern planks, and no flat yellow pillar.
   - Iron grate bars with one cut short.
   - One prop for each clue line.
   - Hung figures in the Hanging Hall.
3. **Looks.** Pin a look for each dungeon actor: no barbarian pelt hood, and Merle not in a
   Watch kettle-cap. Raise the lantern hangs so heads don't clip them.
4. **The epilogue doesn't close the case.**
   - Card 1 says who the dead man was and why he died.
   - Add a BIG CASE card: the second crate went up Saltgate Rise.
   - Fuller credits.
   - Clear the wall slab out of the left of the vista.
5. **Guises don't read on screen.** A sleeve tint and badge colour for each guise, plus a
   deference bark.
6. **Leftovers.**
   - Underground, the tracker says "MISSION OF THE FLAME".
   - Cloned NPCs in playthrough frames 02 and 04.
   - The OPTIONS page mixes in the keybinds, and the footer hints have no labels.

### Hygiene (last)
- `PLAY.md:522` lets you pick Gabri. The MC is Gabri's apprentice, so fix the wording.
- The `DECISIONS.md:90` row sits outside the table.
- Stale comments: `test_dungeon.cpp:319,330` and `casebook.hpp:311`.
- `test_casebook.cpp:280` compares the code to itself. Compare it to the authored text.
- Note the `barter.cpp:95` reserve-price change in the baselines doc.
- **Before the PR is final**, drop `docs/design/PHASE-15-HANDOFF.md` and `scripts/baton.ps1`
  from the branch. They name the two sessions' tools, and repo text never says how it was made. Keep copies
  outside the repo.

## Next: Phase 15+ -- a full UI rework with Oblivion's feel (queued 2026-12-10)

The owner asked for this once the current round lands. It's a UI rework so the game FEELS
like Oblivion's UX:
- **A.** A start screen with Continue, New Game, Load (a save browser with name, level,
  class, place, playtime, time and thumbnail), Options (video/audio, a difficulty slider,
  rebinding) and Quit.
- **B.** A stepped character creation: name and sex, people, sign, class or custom class,
  then a review.
- **C.** HUD:
  - vital bars that trail damage, plus an auto-fade
  - the weapon and the spell bottom right, timed effects top right
  - a 360-degree compass with point-of-interest and quest markers
  - a context reticle (name, verb, red for a crime, lock tier, disposition)
  - an 8-slot quick wheel
- **D.** A 5-tab paused journal: Stats, Inventory (tabs, sortable columns, weight against the
  limit, a compare diff), Magic, Map (local and world, plus fast travel) and Quests.
- **E.** A dialogue overlay with a disposition bar, dimmed asked topics and service buttons,
  plus a persuasion wheel.
- **F.** A container split view with Take All, and a barter screen with both panes, the
  merchant's gold, a haggle slider and a buy/sell toggle.

**Rules for it:**
- Inspiration for FEEL, not a copy. The game uses its own words and canon. Nothing is named
  "Birthsign" or "Magicka" unless the novel has it.
- Every place the spec clashes with canon gets an owner ruling FIRST: races and signs, the
  MC having no Flame, fast travel, quest markers in an investigation game, difficulty,
  persuasion against the dialogue sim.
- The scout's gap map is in the session scratch at `p15plus/ui-gap-map.md`. Across 26 items:
  3 exist, 19 are partial, 4 are missing. It has a 6-lane parallel build order.

**The owner's rulings (2026-12-10, binding):**
1. **Race becomes HOMELAND, from the novel.** You pick where you're from among the novel's
   peoples and lands (Trojian, Mercian, others with provenance). Each gets small attribute
   and skill leanings and one canon trait. No fantasy races.
2. **Birthsign becomes a CANON OMEN.** You're born under something the novel has, such as
   the eclipse or a heartstone omen (cite it). It grants one small verb-like ability, never a
   stat bonus.
3. **TWO vital bars only: health and fatigue.** No Magicka and no third bar. Links stay as
   they are. NO LEVELS either (OBLIVION-PLAN ruling 5 stands).
4. **Fast travel is PAID PASSAGE only.** A boat or cart between known places, with a fare
   and travel hours. No click-anywhere fast travel.
5. **Difficulty is a REAL SIM DIAL, -100 to +100.**
   - Keep the default workloads' hashes UNMOVED: at 0 it's the identity and folds into the
     hash only when it's non-zero, the way OD15 does.
   - If any baseline would move anyway, STOP and ask the owner.
   - It's saved with the game.
6. **The compass keeps D8 and adds place ticks.** A 360-degree strip with hollow and filled
   ticks for undiscovered and discovered places, plus the one followed bearing. NO quest
   markers pointing at answers.
7. **No persuasion wheel.** Disposition moves only through deeds (DECISIONS.md:42 stands).
8. **It goes in the SAME PR, #23, on this branch.** It starts after the current round
   (HESK, gate, verify, critics round 3) lands.
9. **Everything else in the spec gets built in the game's own words:**
   - the start screen and save browser
   - stepped creation with a review
   - the HUD trail and fade, the weapon and effects corners
   - the context reticle
   - the 8-slot quick wheel
   - the 5-tab journal
   - the dialogue overlay without persuasion
   - the container split view and the barter screen
   Nothing is named "Magicka" or "Birthsign". Anything unruled goes in this file as a
   question, never invented.
10. **Sounds (owner, 2026-12-10):** replace "the weird beeps and such" with a sound pack the
    owner is sending. **WAITING:** his message arrived without the attachment, so we still
    need the link, path or name. When it comes:
    - treat it like the licensed art: mirror it in and keep it gitignored, never committed
    - map every beep or placeholder cue to a real sound, by event
    - **Owner follow-up: "hot swap them in".** Don't wait for the pack.
      - Replace every synthesized beep or placeholder tone NOW with real sounds from the
        licensed audio already mirrored in (`content/art/kenney-all-in-1/Audio`,
        `content/art/lot/audio`).
      - Go through a data-driven sound map in raws, so a new pack drops in by editing the map
        or the folder, with no rebuild.
      - Audio is outside the sim, so no hash may move.
      - Runs as its own lane AFTER this round's gate and verify-windows.
    - **The pack (the owner approved it, 2026-12-10):** Little Robot Sound Factory's "Fantasy
      Sound Effects Library", downloaded from opengameart.org.
      - License: CC-BY 3.0. Credit: "Little Robot Sound Factory -- www.littlerobotsoundfactory.com".
      - Location: `C:\repositories\fom-sounds-dl\x\Fantasy Sound Library\` (Mp3/ and Wav/). It has
        45 sounds: footsteps on dirt and water, inventory open, menu select, gold pickups,
        spells, traps, jingles, a cave ambience, goblin voices and dragon growls.
      - **Owner ruling:** COMMIT ONLY THE FILES THE GAME MAPS TO. Put them under `content/audio/`,
        with the license text and the credit beside them. Add the credit to the in-game credits
        pages and the README. Never commit the rest of the pack.
      - Prefer the WAVs if the audio engine can't decode MP3; check sound_bank and audio_engine
        first.

## Phase 15+ sprints (the owner's 4-5 sprint ask, 2026-12-10)

Six lanes run in parallel, one worktree each (`C:\repositories\fom-p15p-<lane>`, branch
`lane/p15p-<lane>` off phase/15-full-loop). They merge back into phase/15-full-loop, with
critics at 9 after every merge wave.

**Sprint 1, the Oblivion-feel UI** (from the scout's gap map, file ownership per lane):
- **F, front door:** the title screen, a save browser with its metadata and a thumbnail, the
  options page (video, audio, rebinding), and the difficulty dial (a sim dial that is the
  identity at 0).
- **C, creation:** stepped flow -- name and look, HOMELAND, OMEN, calling (preset or custom),
  review, then the build spec.
- **H, HUD:** vitals with the catch-up trail and the fade, the weapon plate and the effects
  strip, the 360-degree compass with ticks (D8), the context reticle, the radial wheel.
- **J, journal:** the 5 tabs on Tab (Stats, Inventory, Magic, Map shell, Quests).
- **M, map:** the local map with fog and markers, the ward map, PAID PASSAGE.
- **T, talk and trade:** the dialogue overlay, the container split view, the barter screen.
- **S, sound:** the Little Robot pack and the licensed audio replace every synth beep,
  through a data-driven sound map.

**Sprint 2, integration polish:** merge waves. Critics at 9 on every screen. A first-hour pass
(onboarding, the first case, readability), and every screen driven by pad and keyboard.

**Sprint 3, audio and feel:**
- footsteps per surface, ambience beds per place, UI sounds on every control
- combat hit feedback (hit-stop, flinch, sound)
- the camera and the hands

**Sprint 4, a playtest-ready build:**
- the packaging, first-run settings, save robustness and recovery, the crash log
- performance on a mid-range GPU
- accessibility: subtitles, text size, colour-safe palettes, the full rebinding

**Sprint 5, depth:** the ward cases and the nemesis contact points, the Hiring Pin, the second
Docks case. These need the owner's rulings first, so they get written up as wizard questions
and are not built blind.

## Where it lives

- **Branch:** `phase/15-full-loop`, off `origin/main` at `383b1018` (Phase 14 merged).
- **Worktree:** `C:\repositories\fom-p15`. Never work in `C:\repositories\FlameOfMercolas-MVP`;
  that's the live tree.
- **Licensed art:** `content/art/kenney-all-in-1/Audio`, `content/art/lot` and
  `content/art/lot-3d` are mirrored in with robocopy and gitignored. Never commit them. A new
  worktree needs the same three copied from the MVP tree before the gate.
- **Base for the "before" shots:** `C:\repositories\fom-p13-base`, detached at `383b1018`, gated
  green (129/129 suites, 1,704 cases). The before shots are in the session's scratch folder. If
  you need them again, re-shoot them with `fom-p13-base\dist\granadad.exe`; the command lines
  are below.

## The ask

From the ticket, Uncbox#35:

> A first-hour playthrough from the start of the case through exploring, talking, trading,
> equipping, fighting, casting, resting, saving and loading should work end to end with no dead
> ends. Fix the rough edges you find, tune balance, polish the HUD and menus, and update
> PLAY.md with an honest account of what is fun now. Screenshots of each step in the PR.

Plan 8.8 adds:

- an ending (epilogue page, credits, then continue in the district or start a new game)
- the one dungeon
- the band-18 leads proven reachable by a walking test
- door sounds
- settings for volume, music and day length
- refreshed README/PLAY key tables
- a scripted `--playthrough` that plays creation to ending to save and load, photographing
  each beat, with a reload mid-run

## The owner's rulings, all 2026-12-10

These are binding. Read the files for the detail.

1. **The dungeon brief:** `docs/design/DUNGEON-BRIEF.md`. Build it now, behind the outfall
   grate, in the July shape (smuggler cellars, then the sewer outfall, then a drowned crypt
   edge), two levels, lit and dry, canon-plausible.
2. **The dungeon draft, approved:** `docs/design/DUNGEON-DRAFT.md`, section 9 has the rulings.
   - Nine rooms, as drafted.
   - The first line is "THE BARS ARE SAWN THROUGH AND SET BACK IN RUST-PASTE. NOT A GRATE. A DOOR."
   - The drowned-hold lead's last sentence becomes option A ("...IT WAS CUT."), and
     `the-outfall` stops being a dead end.
   - The exit is Merle's floor, and Merle is crew, so the way out is a fight.
   - The skin in the Parlour is Tam Sedge's, which answers the Vanished Clerk.
   - The agent is always "the Thin Fellow".
3. **Canon:**
   - Gabri is the MC's MASTER; the player is the MC.
   - Each ward has a set of cases. Cases are the contact points for a Shadow-of-War-style
     nemesis system, and they move the BIG CASE.
   - The heart of the Docks is the Docks' own agent, not the Bloodletter. In this dungeon it
     escapes, marked, and survives as the ward's nemesis.
   - "Bloodletter" appears only in a priest's mouth, or the MC's. The MC knows the word as
     Gabri's apprentice (owner, 2026-12-10), so the casebook's "THE BLOODLETTER" case title
     stays. Commoners never say it.
   - "The trail goes down" appears nowhere.
4. **Reman artifacts:** very rare enemies carry Reman magical artifacts, intensely magical
   like the Key Vallech uses early in the novel.
   - Each one is a VERB that changes how the world treats someone: employment, debt, tenure,
     testimony, loyalty, a grudge. Never a stat bonus like "+5 fire damage".
   - Each draws on one of the novel's magic systems (`LordOfTrojia-MVP/Lore/Lord of Trojia
     (indexable).txt`, `Documentation/WorldBible.md`).
   - Eli's example: reverse-pickpocket one onto an enemy and they become employed by the player.
   - The design draft is `docs/design/REMAN-ARTIFACTS.md`, waiting on the owner's picks.
   - **Scope:** ONE artifact and its carrier land in the outfall dungeon in Phase 15. The rest
     get their own phase later.
   - **Picked: the RING OF ILLUSION, carried by Merle** (REMAN-ARTIFACTS.md section 9).
     - It drives the act-as/Persona system (DECISIONS 2026-07-12) with four guises:
       dockhand/serf, watchman, priest, shopkeeper.
     - It's broken by the Flame's pierce, or by acting out of character.
     - Phase 15 builds the ring plus CORE act-as: the Watch, witnesses, crime and street
       deference read the presented identity. Dialogue and factions come later.
     - The Persona seam is mostly NOT in the code yet: only a few `presentedWielder` bools
       exist, see tavern.hpp:1638. That makes this an L build.
5. **No difficulty setting and no second inn yet.** Nobody has given a design for either. The
   settings builder writes up what each would take, for the owner to rule on.

## The work, split three ways

Every lane commits on this branch, in this worktree. Each lane keeps its `session.hpp` and
`client/main.cpp` edits in ONE commented block, and its CMake lines in their own commented
group, so the lanes don't collide.

| Lane | Scope | Status |
|---|---|---|
| **B -- settings** | MASTER, EFFECTS and MUSIC volume plus DAY LENGTH on the options page, persisted in `granadad-controls.cfg`; door open/close sounds on the interior threshold; `tests/test_settings.cpp`; an `--options` capture | DONE, 7115429a. The four rows are on the pause settings page (`--pause=settings` captures it; there's no `--options` flag). Day length is per machine, in the cfg as `day_minutes`, and SESS is untouched. 13 cases in test_settings. Write-ups for difficulty and a second inn are in the Log below |
| **A -- ending** (the dungeon map is a later lane, D) | The epilogue page and credits, continue or new game, and the won/epilogue-seen state in the save; the casebook rewrite; seam for the dungeon | DONE. `PauseMode::Epilogue` & `::Credits`, `epilogue.hpp`, `SESS` v1 (bumped to v2 here, put back to v1 in F1 with the new data in optional sections), `finishOutfallCase()`, `--epilogue`/`--credits`, `casebook.json` rewrite (`IT WAS CUT.` + `the-outfall` reopening `dungeon_seam_outfall`), `test_epilogue.cpp` + `test_hud_diet.cpp` centre pins. |
| **R -- ring + core act-as** | The ring of illusion; a Persona on the player; the Watch, witnesses, crime and deference read the presented identity; the pierce and out-of-character breaks; a guise capture flag | DONE. `persona.hpp/.cpp`, `content/raws/persona/guises.json`, `content/raws/items/items_artifacts.json` (`ring_of_illusion`), `Tavern` Watch frisk/warrant/watchKin + crime routing + Flame pierce + OOC break + bench pierce + conditional `"PRSN"` hash/save, `WardPopulation` Watch-kin + street deference (`Part`/`Revere`) + `seerInSight` + conditional `"WPRS"` hash/save, `PauseMode::Guise` picker + HUD `AS <GUISE>` + `--guise=<name>`, `test_persona.cpp` + `test_hud_diet.cpp` pins. Both twin baselines unmoved (`0x8C76EB3C5DA2BEB8`, `0x499B2D62A49840B5`). |
| **D -- the dungeon** | The nine rooms from DUNGEON-DRAFT.md, baked through the Java importer; the Thin Fellow fight and escape; Merle's floor fight, with Merle dropping the ring | DONE. `tools/scripts/gen_outfall_dungeon.py`, `content/maps/src/outfall_dungeon.tmx` (0 errors/0 warnings), `content/maps/baked/outfall_dungeon.trojsav` + `.lamps.json` (13 lanterns, zero water), `content/raws/quests/dungeon_outfall.json`, `sleeve_knife` in `items_artifacts.json`, `dungeon.hpp/.cpp`, Session wiring (`"DUNG"` save section, melee/spell/examine/interact hooks, 3D dungeon cast in `actor_instances.cpp`), `--dungeon=<entry|parlour|merle>`, `test_dungeon.cpp`. Targeted tests `61/61` green, both twin baselines unmoved (`0x8C76EB3C5DA2BEB8`, `0x499B2D62A49840B5`). |
| **C -- playthrough + docs** | `--playthrough` (scripted/playthrough.cpp) through every beat with a reload mid-run; the band-18 walking test (`branns-grayledger` at 60,103,18 and `tarry-jek` at 164,50,18, which need a z-aware walk); README and PLAY.md key tables and the honest PLAY.md account; frames under `docs/frames/phase15-*` | DONE. `playthrough.hpp`, `scripted/playthrough.cpp`, `--playthrough[=DIR]`, `test_playthrough.cpp` (10-beat playthrough + identical-hash mid-run reload + determinism + on-foot z-aware walk to both band-18 leads `branns-grayledger` and `tarry-jek`), refreshed `README.md`, `PLAY.md`, `DECISIONS.md`, `BASELINE-WORLD-HASH.md`, and committed proof frames under `docs/frames/phase15-full-loop/`. |

### Traps the scout found

- **The save version.** `Reader::head` (`sim/save_bytes.hpp:97`) matches a section version
  EXACTLY, so bumping SESS (`kSessionVersion = 1`, `session_save.cpp:38`) refuses every Phase 14
  save. Either append new fields to the end of SESS and keep version 1, or accept both 1 and 2
  in all three readers (`decodeSessionSection` and the two peeks at ~:393 and ~:639).
- **The case close is already saved.** `casebook_.closed()` rides CASE, so "won" needs no new
  field. Only "epilogue seen" or "continuing" does.
- **Day length** (`clockScale`) moves hashed state when it isn't the default. At the default,
  nothing moves.
- **Doors** are open gaps, not objects. The door sound hooks the inside/outside flip
  (`tavern_->playerInside()`, ~session_step.cpp:735).
- **The audio files aren't in git.** A fresh checkout is silent. Plan 7.5 wants generated audio
  in `content/audio/`; it isn't done.

## How to prove it -- the gate

1. **The Docker gate.** In the worktree, run `pwsh -NoProfile -File scripts\gate.ps1`, about
   10-15 minutes. Docker Desktop must be up. Read the log's own `% tests passed` line, not the
   wrapper's exit code. The stamp is `dist\GATE-STAMP.txt`.
2. **Windows.** `scripts\verify-windows.ps1`, through the hidden-desktop launcher:
   `pwsh -NoProfile -File C:\repositories\fom-s1\scripts\run-hidden.ps1 -Exe <pwsh.exe> -Arguments:'-NoProfile -ExecutionPolicy Bypass -File C:\repositories\fom-p15\scripts\verify-windows.ps1' -Log <log> -TimeoutSec 3600`.
   - Its last step checks that the gate stamp matches the tree, so don't edit while it runs.
   - It's heavy -- ask the owner before starting it if he's using the PC.
   - `wsl --shutdown` hands back the 17 GB the Docker VM keeps afterwards.
3. **The twin baselines, twice each, on `dist\granadad-twin-gate.exe`.** These must not move:
   - `--tavern --ticks 900` gives `0x8C76EB3C5DA2BEB8`.
   - `--population --population-hour 16 --ticks 7200` gives `0x499B2D62A49840B5`.
   - The save-load run is `--tavern --ward --population --population-hour 1 --ticks 2400 --save-at 2000`.
   - Sim baselines move only with the owner's yes in chat. Say which hash moves and why.
4. **Shots.** NEVER launch `granadad.exe` on the owner's screen. Always go through the launcher:
   `-Exe C:\repositories\fom-p15\dist\granadad.exe -Arguments:'<flags> --width=1280 --height=720 --scale=1 --screenshot=<png>'`,
   with `GRANADAD_CONTENT_DIR` set to the worktree's `content`.
   - The 7 standard shots must stay byte-identical to the before set:
     - `--smoke=0 --hold --time=8`
     - `--smoke=0 --hold --time=19`
     - `--smoke=0 --hold --time=22`
     - `--threshold=gull --time=20`
     - `--threshold=piers --time=9`
     - `--smoke=0 --hold --time=8 --pitch=45`
     - `--smoke=0 --hold --time=8 --pitch=-45`
   - The before set also has `--pause`, `--title` and `--trail=hold`.
5. **Critics.** Three run in parallel: a director on the screenshots, a player on real drives,
   and an auditor on the claims and tests. Each scores 1-10 against "a complete AAA launch
   feature", and the lowest score governs. **Since 2026-12-10 the bar is 9** (see the Log).
   - The bar is 8.
   - At most two fix rounds. If it's still under 8, open the PR anyway with the scores at the top.
6. **The PR.**
   - Title: "Phase 15: Full loop and polish (OBLIVION-PLAN)" on Liefwarrior/FlameOfMercolas.
   - The body covers: what changed, the proof the section 9 row asks for, the gate stamp,
     verify-windows, GPU frame rates, critic scores, the baseline statement, and what's owed.
   - Commit the frames under `docs/frames/phase15-*/`, with a README in the owner's voice.
   - Comment the PR link on Uncbox#35 and don't close it. Don't merge; the owner merges.

## House rules

- **Sim:** integers only. No `std::unordered_*`. Append-only enums. Little-endian codecs with
  atomic decode. GCC `-Werror`.
- **Docs and repo text:** the owner's voice -- casual, `--` not em-dashes, no word on who or what
  wrote it.
- **Before every commit or push:** `git fetch` and check for foreign commits. More than one
  agent works these phases.
- **Commit trailer:** whatever the current attribution line is.
- **Never** post `@liefwarrior-bot go` on an issue.

## Log

- 2026-12-11 12:45 local: **Wave 4 closed at 94cb5f06: perf3, audit2 (code and docs), main.**
  - perf3: the far crowd's shadows posed once, shadow cell rebuilds capped. Shadow pass back to ~0.3 ms of card. 14 scenes byte-identical before and after.
  - audit2: plates keep their text off the rail (the text probe checks it now), GUARD UP gone under the lesson, the lesson saved (`LESN`, optional), the forbidden words checked in barks, letters, quests, notables and items, the lesson plate under the compass, no street sign under the ward.
  - Frame rate, worst of three on a quiet machine: 1% low >= 85 everywhere, eight of eleven scenes pass, three miss the min on one frame each. The table and what the frames are: PLAY.md 7b. The 60 fps box stays open.
  - Baselines unmoved (tavern, population, save-load H1).
- 2026-12-11 11:20 local: **Round 5 auditor: 6/10 (bar 9), on 7e2831a7. Docs pass (audit2-docs) lands.**
  - Held at 6 by three things: 60 fps unmet on the merged tree (at e460f086, worst of 3, 5 of 11 perf-check scenes under), a clipped 720p subtitle row, and docs that trailed the code.
  - Done properly: the Session-level container, barter and theft tests; the dial on the dungeon tells, proved at -100, 0 and +100.
  - Baselines unmoved, each run A == run B (tavern `0x8C76EB3C5DA2BEB8`, population `0x499B2D62A49840B5`, save-load H1 `0xD440A8C8FAE7E98E`).
  - This pass: PLAY.md rewritten against the code, BASELINE-WORLD-HASH has a Phase 15+ section and DUNG v5, this Log caught up, the feel lane's questions are in here and `LANE-NOTES.md` is gone. Frame rate is being re-measured worst-of-3; PLAY.md 7b has a `PERF-TABLE-PENDING` marker for the numbers.
- 2026-12-11 09:51 local: **Merged lane/p15p-feel (7e2831a7): the duel for a human.**
  - The duel centres on him at the first frame, teaches itself once (GUARD, then NOW -- SWING), and has an answer: his blow turns on your guard, he stands open, your blow lands three times over (twice at the top of the dial). DUNG v5 (the open window).
  - Rats at your feet get a telegraph (amber edge, a squeak) and the keyboard can pitch (PgUp, PgDn).
  - Open and shut hours on counters, doors and the map ("OPEN TILL SIX BELL"); Petra, Jorun and Joss have their own barks.
  - Hard's tell has its own curve: 19 steps at +50, 15 at +100. A4's 26 steps let the 250 ms hand win 10 in 10 at Hard. At 19 steps ten screen-driver tries won 4 (no SHA kept for them).
  - `test_dial_fight`'s fair-duel pin re-pinned, because the duel changed. Its questions are under "Lane feel" below.
- 2026-12-11 09:31 local: **Content check: asmodeus is a forbidden in-world word** (61830831). The hidden eighth is Asmodeus and nobody in the ward knows the name; it joins seventh, y'marr, zradist and bledhreft in the prose check. The lore it cites is on main, not in this tree yet.
- 2026-12-11 09:15 local: **Merged phase/15-full-loop (main's README) into wave 4** (58a1cdf6).
- 2026-12-11 08:50 local: **Merged lane/p15p-perf2 (e460f086):** a per-frame `cpu` column in the perf log, shadow cells kept while the view moves (the walk's first-five-seconds cost), and the forecast waiting on its in-flight tick. The auditor's smoke at this commit still had the walk at 25.8 min, so "the walk is fixed" didn't hold.
- 2026-12-11 08:50 local: **Merged lane/p15p-layout (bbdd0b10):** one ledger row and one place-label system, the band per room, TEXT SIZE LARGE, the quick ring fading street labels, a cheap options page, local save times, VIDEO options (window size, brightness, subtitles). Its LANE-NOTES are folded in under "Lane layout".
- 2026-12-11 08:33 local: **Merged lane/p15p-climax (f78b62a0):** named heads, the ease stance, the flooding flare, Gabri's reach, the lantern in hand, the eye off walls, the creation bust. Its notes are under "Lane climax".
- 2026-12-11 08:21 local: **Docs: the handoff points at audit1's and dress's open items** (0f1d2b90).
- 2026-12-11 08:21 local: **Merged lane/p15p-dress (195e935d):** dungeon kit, roofs, the Gull, grate and piers, dusk (`lit-dusk.png` re-blessed on purpose), half-size setts. Its open items are under "Lane dress".
- 2026-12-11 08:21 local: **Merged lane/p15p-audit1 (837c80c8):** containers take things back (bodies only; the optional STSH section), the dial on the dungeon tells, the forecast's hit count, CREDITS on the title, the Outfall's floors read UPPER/LOWER, an honest perf-check (journal, barter, walk and a fight with blows, worst of three).

- 2026-12-10 23:35 local: **60 FPS MINIMUM (owner): "don't forget 60fps minimum."** It's a
  hard bar for every merge: 1920x1080, the street with the crowd, the taproom and the
  dungeon. Measured min/avg goes in every lane report and in the PR body.
- 2026-12-10 23:20 local: **SCOPE (owner): "a solid 4-5 entire sprints worth of work for a dev
  team of 6 people. Truly, bust ass."** Keep polishing. The sprint plan is in
  "Phase 15+ sprints" below. Sleeve dye readback fixed at 755e0e24.
- Rulings the gap map left open, taken by the scout's recommendation (the owner can overturn):
  - R5: no levels anywhere. Save rows show calling, hours, place and Legend rank.
  - R6: FIVE full-screen tabs on Tab (the spec), retiring the tiles.
  - R7: no third bar. The existing wind/fatigue stays, and the weapon plate shows wear, not
    charge.
  - R9: the wheel is a hold-to-open radial view of the existing quick slots.
  - R10: the game's own words in-world.
  - OPEN for the owner: does creation ask sex/pronouns? Until he says, it's name plus look,
    and the text stays neutral.
- 2026-12-10 23:10 local: **THE BAR GOES UP (owner).** "Extremely high quality, to the degree
  that you'd make me so confident in this game's eventual success that I can quit my day job."
  From now on, for Phase 15 and 15+:
  - **The critic bar is 9, not 8.** Lowest still governs. The two-fix-round cap is lifted:
    keep iterating until it's 9, or until something needs an owner ruling.
  - **The player critic also scores "would a stranger buy this and keep playing past the
    first hour"**, and names the exact moment they'd quit.
  - **No proof by shortcut.** Every claim is shown on a real drive or a real frame.
  - The fix-round-2 gate failed on `granadad-no-gpu-readback`: the sleeve dye read the arm
    texture back. A builder is redoing the dye from vertex data, then re-gate.
- 2026-12-10 21:50 local: **G1: the big moments.** Commits 14ebf0e4, 32fa5bea, 4bc55496, 0d56bcac (not pushed).
  - The ruled line lands alone at full size (split at its sentences: "...RUST-PASTE." then "NOT A GRATE. A DOOR."), then GABRI'S AT THE BARS as its own beat, once. Back down the grate he isn't there again. Pinned in test_dungeon_fight.
  - The ending is the dusk quay vista (152,59, yaw 295, 20h), empty, in play and in `--epilogue`/`--credits`; playthrough 09 shows it.
  - Flame rung 3 is GABRI'S RIGHT HAND. Rung and crowd plates wait out the dungeon and the ending's pages.
  - Climax lines go a sentence at a time; the escape reads whole. Tam Sedge's skin is a flat, empty hide.
  - Level 2: no slab beams or cornice trim, so it's stone all through. The dungeon cast wear the licensed rigs, Merle bareheaded.
  - Skinned hands under every guise and with the ember; the sleeve is dyed per face; the lantern hangs from the left fist.
  - Sheet rows drop their note whole instead of cutting it ("42 TO.."). `--guise=<face>-street` shoots the deference bark.
  - Twins unmoved (tavern 900 0x8C76EB3C5DA2BEB8, population 16/7200 0x499B2D62A49840B5). The 7 standard shots are byte-identical. Linux -Werror build green.
  - Left for G2: `test_dungeon.cpp:195` wants `lastMessage() == "THE BARS ARE SAWN THROUGH AND SET BACK IN RUST-PASTE."` and `queuedLines().front() == "NOT A GRATE. A DOOR."`. `native/README.md:106` still says `called=WIELDER OF THE FLAME`.
  - Still open: playthrough 02's green pair are figures in kit (a gear key forces the placeholder), not twins of a rig. The grate view behind the bars is still dark.

- 2026-12-10 21:20 local: **G2: old saves, the clock, tests, hygiene, docs.** Commits 26407804, a748012d, ea9a0ede, bc5aff33 (not pushed).
  - A Phase 14 save that finished the trail loads with the case open: `Session::loadSave` calls `Casebook::reopenOldTrailClose` once DUNG is in. Pinned on the real 383b1018 fixture (its CK says closed; the load says open, the Outfall Open, then one look opens the bars).
  - More than a day below winds the ward on a day at a time (new G2 case in test_outfall_walk: 27 hours down, the ward's hour and day match the run's).
  - test_dungeon pins 4 bottles; test_casebook checks each look against the raws' `found`/`reopenFound`.
  - PLAY.md: never Gabri, the ember, NOT YET, Merle's floor, an honest "what works now". README: `--dungeon=escape`. DECISIONS: the Phase 15 row back in the table and current; the Title/Companion/Opening rows carry the MC ruling. BASELINE-WORLD-HASH: SESS v1, PRSN/WPRS, DUNG v3, SURF (not hashed), the rebake's WRLD, `barter.cpp:95`.
  - Linux build-g2: both twin baselines unmoved twice each; affected suites green, and the full doctest run 1,660/1,660 (on the shared tree).
  - Heads-up: G3's in-tree work bumps DUNG to v4 -- the docs say v3, so whoever lands that updates them. The chargen row still reads GABRI (code, not touched).
- 2026-12-10 21:05 local: **G3: the fight plays fair.** Commits 4c0b5a40, 73e76942, a0709306 (not pushed).
  - The stair's foot wakes nobody. Foes see the half they face (6 tiles), hear only close
    (2 tiles, not crouched), turn slowly, and a fight brings the rest one at a time. The
    knives are posted in the far half. A blow from behind lands twice.
  - Swing clocks per kind (all were 54): knives 90, Thin Fellow 72, Merle 96, rats 66.
    Wind-up 24 -> 36. A landed held blow staggers for 36 steps.
  - Thin Fellow 36 -> 48. The ember takes him only once he's worn to a third, or his guard
    is broken (90 steps). Too soon gets a line and his free swing, and the ember's kept.
    Merle 30 -> 40.
  - Death below gets the veil and an epitaph (room, foe, weapon), then the crew bedroll or
    the sawn bars. The dead stay dead and the knives keep their wounds. The bosses reset to
    full and wait. Bedroll and basin mend you. Any page holds the fight.
  - DUNG v4; v3 and v2 still load. Post-ember save round trip fixed in loadSave.
  - Playthrough top-up removed. `test_outfall_fight.cpp`: a fresh 100 HP MC, no top-ups:
    cutlass 89 / 63 / 80, fists 43 / 33 / 67, never put down.
  - Twin baselines unmoved.
  - `test_dungeon.cpp:195` fails only on G1's uncommitted line split.
- 2026-12-10 21:00 local: **Round 2 critics on 3c320030: director 6, auditor 7. Player still pending.**
  - Gate green: 136/136, 1,748 cases. Both twin baselines unmoved, twice each.
  - verify-windows failed on one case: the fixture path. Fixed in 65a8bac6, re-run owed.
  - **Fix round 2 running.**
    - G1, the big moments: the ruled first line shown alone, and Gabri's beat once only; the
      real ending on the quay vista; no "WIELDER" toast for the MC, and toasts held
      underground; an empty skin, not a corpse; level 2 fully crypt; the cast's real art;
      skinned hands; visible deference.
    - G2: Phase 14 saves load with the case open; the clock below; tighter tests; the hygiene
      list; docs matched to the code.
  - Still owed after that: the gate, verify-windows, a fresh frame set, the PR body and frame
    README, and dropping this file and baton.ps1.
- 2026-12-10 19:40 local: **F3: staging and the ending.** Commits a27e63b5, 43b27b35, e82e4f8f, c0840249, ced1254e, 32dc4037, b3c2f4cd and the bark-count test (not pushed). Level 2 has laid-stone vaults over a dark backing, the glowstone is ashlar with the light in its crack, furniture cells draw as props on a real floor. Bars at the grate (two sawn short, drag marks) and the drain, a prop for each clue line, three of the missing hung by the feet in the Hanging Hall. The Parlour is a front room (rug, table, stools, lamp, mug, basin, a shelf of bottles) with a gap in the south wall that holds the outfall's cold glimmer; once `emberSpent()`, Tam Sedge's skin lies by it (`--dungeon=escape` shoots it). Dungeon bodies wear pinned looks: smuggler in a knit cap, the holdout half-mad with a crossbow on his crate, Merle in a flat cap and apron; lanterns down there hang higher. Gabri's ember is in the left hand from the grate until it's spent (`ViewmodelShield::Lantern`), raised on a block. Epilogue: card 1 closes the case, a BIG CASE card follows the second crate up Saltgate Rise, no MOVE/PICK row, credits are four pages, the vista turned to 295. Guises: the sleeve and the AS row wear the face's colour; `street.defer.*` barks when the crowd makes way. Underground the tracker names the next unseen room. Licensed rigs are worn once per near view (no twins in playthrough 02/04). OPTIONS: settings are their own screen, the foot is worded, DAY LENGTH 24 HOURS. The 7 standard shots are byte-identical, both twin baselines unmoved, playthrough 10/10.
- 2026-12-10 18:20 local: **F2: Gabri's ember.** Commits 49920a70, 2a82a9da (not pushed). The first drop under the grate puts Gabri's shuttered lantern in your hand, as part of the entry line: GABRI'S AT THE BARS. HE PUTS A SHUTTERED LANTERN IN YOUR HAND, LIT OFF THE FLAME. "FOR THE THIN ONE. OPEN IT IN HIS FACE." Every way into the dungeon hands it over, and only once. OPEN THE EMBER (the use key, facing the Thin Fellow in the fight, at arm's reach) is the Flame catching him. Sting and scald are just links now ("HE TAKES THE LINK ACROSS THE CHEEK AND LAUGHS. IT ISN'T THE FLAME."). OutfallDungeon::emberHeld()/emberSpent() is the state flag; the DUNG section is now version 3 and version 2 still loads. Both twin baselines unmoved. The commit also puts back the blocks 01af9bdd landed out of place in dungeon.hpp/.cpp, session_interact.cpp and session.hpp.
- 2026-12-10 19:05 local: **F1: reachable, ordered, persistent.** Commits b6cad1ec, 5e9cba78, 01af9bdd, ef3cae41, a4ebc81d (not pushed). 01af9bdd landed a few blocks out of place in dungeon.hpp/.cpp, session_interact.cpp and session.hpp (a zero-context partial stage); F2's 49920a70 put them back and I re-read the lot: the logic's intact. Level 1 has a rock roof, so the stair goes down and no wall climbs onto open sky; under the ward the use key takes the stair ("GO DOWN THE STAIR") and there's no walking up walls. Merle's lift says NOT YET until Gabri's ember is spent (he's got away), and the case closes the moment he does, in the Parlour; the Drowned Hold only ENDS the surface trail now (`endsTrail`). The lift comes up at Merle's floor in his boathouse (119,53,19). Going down stashes the surface (SURF); coming up loads it back, wound on by the time below, so the ward, the Gull, the dead and the shops are the ones you left, the bosses stay settled, the courier never follows you down, and the grate's wired shut once you're out. The sawn bars go both ways until then (optional now the ember's guaranteed). SESS is version 1 again with epilogueSeen appended; the Persona and the street guise left the TVRN/PEOP tails for optional PRSN/WPRS sections. A real Phase 14 save (383b1018, hidden launcher, `--trail=hold`) is at `native/tests/fixtures/` and loads. `test_outfall_walk` (7 cases) walks the REAL body from the grate down the stair to the Parlour, Merle and out the lift with every step checked against the last; `--playthrough` walks the trail, the quay and the whole dungeon on foot (it still tops the sheet up before each leg, and says so). Linux build: targeted files green, both twin baselines unmoved, `docks_surface.trojsav` untouched. Still open: test_dungeon's no-Table/Mug/Shelf/Bottle check fails on F3's static_pieces work in the tree; the 09/10 frames need retaking at Merle's floor; kMerleFloorYaw (north) is a guess.
- 2026-12-10 18:15 local: **A took the baton again after the 14:05 limit.** F2's commits are pushed. Owner ruling: **the ember from Gabri** (see F2 item 1). F2 builds the ember. F1 and F3 resume their uncommitted work.
- 2026-12-10 13:56 local: **F2: fights and the ring.** Commits b03566e5, 670bd29b, b3c4aade, 54f4a8fb, a9825079 (not pushed). The outfall's fighters are bodies now: the Thin Fellow, Merle, three sleeve-knives in the Old Stone (one and two wrist scars) and three rats wake on sight, close on the sim's tiles, face you and swing back through the street-blow path. Your blow lands on whoever's on the look-ray at the grip's reach. Steel and fists floor the Thin Fellow at 1 ("STEEL AND FISTS WON'T FINISH IT. IT JUST GRINS."); a link on him worn down plays the shed-skin escape; a link on a fresh one only stings. The roster rides DUNG v2 and the hash only once the fight's started. Both twin baselines unmoved (Linux build). PICK THEIR POCKET / LEAN ON THEM now read the presented face: a watchman lifting a purse in front of the street breaks the ring, a priest still sees through any face. 8 cases in test_dungeon_fight, all green. **Owner question:** the MC has no Flame (MAGIC-CANON 5.5, no spell row) and starts with knit_the_skin only, so they can reach the Parlour without anything that counts as the Flame. For now a harmful TOUCH link (sting, scald, from Father Maell) stands in for it; with F1's lift lock that can strand a player who hasn't learned one. Left for F1: playthrough's TF beat and test_dungeon's epilogue-on-exit check; test_epilogue's SESS v1 and close-at-the-Hold checks fail on the shared tree (F1's save/close work).
- 2026-12-10 13:45 local: **A took the baton back (forced).** B ran out of usage after editing the tree from 09:42 to about 10:40. It left about 1,060 uncommitted lines over 23 files, across F1, F2 and F3, and wrote no Log entry. The F1, F2 and F3 builders resumed on top of that tree: re-read, compile, finish, commit. b6cad1ec (F1, solid rock over level 1) isn't pushed yet.
- 2026-12-10 09:40 local: **Independent review: director 5, auditor 6, player 3.** The fix list is above. F1, F2 and F3 have started.
- 2026-12-10 09:15 local: **A took the baton back for an independent review of #23.** The owner asked for it, plus more improvement rounds. Three fresh critics (director, player, auditor) are scoring 8bb1d2d4. Fix rounds follow on this branch. The baton is `working` again, so B's checks WAIT.
- 2026-12-10 07:23 local: **Polish Pass 5 landed (`e95bbf94`) and gated green.** Positioned dedicated `--epilogue` and `--credits` captures onto the dusk sunset harbour waterfront vista `(152, 59, 19)` WNW (`smoke.cpp`), switched The Thin Fellow's combat pose to `ActorClip::Block` eliminating low-poly elbow joint detachment (`actor_instances.cpp`), and added contextual `EXAMINE` reticles for Tam Sedge's shed skin and all 6 Outfall Dungeon clues (`THE SAWN BARS` etc. with `ALREADY READ`, `session_interact.cpp`, pinned in `test_dungeon.cpp`). Docker gate: `134/134`, `21,735,099 / 21,735,099` assertions, `1,730` ctest cases, `native/` digest `1d41ab47c075072a8a364c3e0a9bd89195c33ff6fe1ec4abc01de1fea70e7b34`. `verify-windows.ps1`: PASS. Both twin baselines unmoved twice each (`0x8C76EB3C5DA2BEB8`, `0x499B2D62A49840B5`). `STANDARD_DIFFS=0`. Refreshed `docs/frames/phase15-full-loop/` to `e95bbf94` and running Round 6 critics.
- 2026-12-10 06:44 local: **Polish Pass 4 landed (`9de83ac2`) and gated green.** Kept underground `outfall_dungeon` lantern glass cores and flame halos lit 24/7 regardless of the surface sun clock (`world_scene.cpp`), stepped Merle's surface lift return onto the wide open harbour quay `(152, 59, 19)` angled `280°` WNW framing the sunset waterfront, piers, and docks crane cleanly, and tightened `test_dungeon.cpp` faction carry-over to `REQUIRE(standings().size() > 0)`. Docker gate: `134/134`, `21,735,097 / 21,735,097` assertions, `1,730` ctest cases, `native/` digest `d900a4cfdce664c4582d3d0caa044e494cf4c876fc3bb60bd3946d6b20c1c750`. `verify-windows.ps1`: PASS. Both twin baselines unmoved twice each (`0x8C76EB3C5DA2BEB8`, `0x499B2D62A49840B5`). `STANDARD_DIFFS=0`. Refreshed `docs/frames/phase15-full-loop/` to `9de83ac2` and running final Round 5 critics.
- 2026-12-10 06:04 local: **Polish Passes 2 & 3 landed (`4c9120b1` + `ba8169bb`), gated green & Round 4 critics PASSED.** Added full surface ledger carry-over (`DialogueDirector` factions/crimes/stash/skills/social/contracts/topics/journal + full `Persona` heat/warrants/breaks) across `Session::executeWorldTransition`, fixed `authorCutlass` tip centroid, hid weapon viewmodel on `tradeOpen()`, added contextual Outfall Dungeon & grate reticles (silent during boss fights), moved Merle's surface return to the dusk-lit harbour quay `(152, 60, 19)`, offset Merle's chamber camera to `(47, 50, 8)` to clear the lantern-head tangent, focused Devin's Character tile on `01-creation.png`, labeled dungeon shutter logs `the Outfall`, and fixed the pre-existing `barter.cpp` `std::clamp` UB and `test_lamps.cpp` `[[nodiscard]]` GCC 15 warnings. Docker gate: `134/134`, `21,735,095 / 21,735,095` assertions, `1,730` ctest cases, `native/` digest `179b331d1b14f10d62815ae5bdeaccc554e3506b362424e398ce13d96dc01b54`. `verify-windows.ps1`: PASS. Both twin baselines unmoved twice each (`0x8C76EB3C5DA2BEB8`, `0x499B2D62A49840B5`). `STANDARD_DIFFS=0`. Round 4 critic scores: **Director 8/10 PASS**, **Player 9/10 PASS**. Refreshed `docs/frames/phase15-full-loop/` to `ba8169bb`.
- 2026-12-10 04:04 local: **Clean-HEAD `11540745` gated green & Round 2 critics PASSED (B).** Docker gate: `100% tests passed, 0 tests failed out of 134`, `21,735,079 / 21,735,079` assertions, `1,730` ctest cases (floor `537`), `native/` digest `55f55657444c21234832d56a313f99b568bc68d51f9aa069076c2cf77ce7f868` (`467` files). `verify-windows.ps1`: PASS (byte-identical Linux/GCC vs Windows/MinGW reports across all 4 baked worlds). Windows twin baselines run twice each: tavern `0x8C76EB3C5DA2BEB8` (`3,153` B) and population `0x499B2D62A49840B5` (`23,419` B) UNMOVED; Save-load H1 `0xD440A8C8FAE7E98E` IDENTICAL. Standard 7 before/after shots: `STANDARD_DIFFS=0`. `--playthrough`: `10/10 beats, save=178763B, sameHash=yes, continued=yes`. GPU bench: `39.502 ms avg, 65.948 ms worst, 25.3 fps`. Round 2 critic scores: **Director 8/10 PASS**, **Player 8/10 PASS**, **Auditor 9/10 PASS** (lowest 8/10 >= bar 8). Committed proof frames under `docs/frames/phase15-full-loop/` (docs-only, `native/` untouched so gate stamp stays valid), opening PR and commenting on Uncbox#35 next.
- 2026-12-10 02:49 local: **Critic Fix Round 1 landed (B).** Round 1 scores: Auditor 9/10 PASS, Director 6.5/10, Player 6/10. Fixed all cited points: live bidirectional world transitions (`Session::executeWorldTransition` + `session_interact.cpp` + `main.cpp` + `playthrough.cpp` carrying full kit/skills/grimoire/casebook/guise into `outfall_dungeon` and back out onto `docks_surface` by the Weighhouse for Epilogue/Credits/Continue); bespoke Outfall Dungeon props in `static_pieces.cpp` (suppressed tavern dining tables/mugs/shelves, added sawn iron grate bars at The Grate Arm, wall-hugging smuggler crates/barrels clear of both bosses, and Merle's four-post timber lift frame); hid weapon viewmodel on Epilogue/Credits/Guise/Title overlays (`scene_rig.cpp`); cleared dungeon surface compass pull in `pullLineNow()`; column-aligned OPTIONS values with context-sensitive `LEFT/RIGHT ADJUSTS.` hint (`session_panels.cpp`); tightened Linux/GCC baseline wording in `DECISIONS.md`. Re-running full Docker gate, `verify-windows.ps1`, shots, and re-running Director & Player critics.
- 2026-12-10 01:12 local: **Lane C landed (B).** `--playthrough[=DIR]` (`playthrough.hpp`, `scripted/playthrough.cpp`), `test_playthrough.cpp` (`2/2`, 36 assertions -- 10-beat playthrough with identical-hash mid-run reload + determinism + real on-foot z-aware walk from band 19 to band 18 for both `branns-grayledger` and `tarry-jek`), refreshed `README.md`, `PLAY.md`, `DECISIONS.md`, `BASELINE-WORLD-HASH.md`. Starting full Docker gate (`scripts\gate.ps1`) next, then `verify-windows.ps1`, shots, and 3 independent critics.
- 2026-12-10 01:06 local: **Lane D landed (B).** Nine-room Outfall Dungeon baked via Java `TiledWorldImporter` (`outfall_dungeon.trojsav` + 13 baked lanterns, zero water), `dungeon_outfall.json`, `sleeve_knife`, `dungeon.hpp/.cpp`, Session + 3D cast wiring, `--dungeon=<entry|parlour|merle>`, `test_dungeon.cpp` (`61/61` green, both twin baselines unmoved). Moving on to Lane C (`--playthrough`, band-18 z-aware walking test, refreshed `README.md`/`PLAY.md`/`DECISIONS.md`/`BASELINE-WORLD-HASH.md`).
- 2026-12-10 00:48 local: **Lane R landed (B).** Ring of Illusion + core act-as Persona (`persona.hpp/.cpp`, `guises.json`, `items_artifacts.json`, `Tavern` & `WardPopulation` Watch/witness/crime/deference/pierce/break wiring, `PauseMode::Guise`, `--guise=<name>`, `test_persona.cpp`). Targeted tests green (`99/99`) and both twin baselines unmoved (`0x8C76EB3C5DA2BEB8` / `3,153` B, `0x499B2D62A49840B5` / `23,419` B). Moving on to Lane D (the nine-room outfall dungeon) and Lane C (`--playthrough`, band-18 walk, docs).
- 2026-12-10 00:32 local: **Lane A landed (B took baton after 55m quiet).** Epilogue cards (`epilogue.hpp`), credits, continue/new-game flow, `SESS` v2/v1 save compat, `finishOutfallCase()` seam, `drowned-hold` reopening `the-outfall` -> `dungeon_seam_outfall`, `--epilogue`/`--credits`, `test_epilogue.cpp` + `test_hud_diet.cpp` pins (`78/78` + `39/39` targeted Linux tests green, dialogue linter clean). Moving on to Lane R (`persona.hpp/.cpp` already drafted in working tree).
- 2026-12-09 23:45 local: **Lane B landed as 7115429a.**
  - **Difficulty** needs a hashed integer in SessionConfig that combat and Watch detection
    read, saved in SESS, plus the owner's call on what it scales. Not built.
  - **A second inn** needs an owner-picked building, a keeper with a RENT topic, and a saved
    rental record. The Gull's rooms are hardcoded tiles. Not built.
  - Two problems that were already there, both under WSL GCC 15 only (the Docker gate's GCC
    passes them; the base gate was 129/129):
    - `test_lamps.cpp:137` fails `-Werror=unused-result`.
    - `test_shops.cpp` aborts on a debug check in a sim `std::clamp` -- lo > hi somewhere,
      so it's worth a look.
  - Lanes A and R started.
- 2026-12-09 23:15 local: the baton went up (`scripts/baton.ps1`). A holds it. Lane B is
  still building in the tree, uncommitted.
- 2026-12-10: Branch made; Uncbox#35 claimed. Base gated green. Before set shot. Scout map done.
  Dungeon brief and draft written and approved. Lane B started. REMAN-ARTIFACTS.md drafted (10 artifacts; the proposed first slice is the Hiring Pin, carried by the Crimp), waiting on the owner's picks.

## Questions for the owner

Every open call from the lanes, grouped by lane. Merge wave 1 (2026-12-11) folded each lane's
`LANE-NOTES.md` in here; nothing below has been changed while it waits for a ruling. Wave 4's
feel lane's notes are in here too ("Lane feel"); the root `LANE-NOTES.md` is gone.

### R3 audit (2026-12-11)

Two things the audit flagged that are calls only the owner can make. Nothing's been changed
for either -- both still play the way they do today.

#### 1. HESK's look blurs the PRIEST guise

HESK (the GABRI quick start, renamed) still carries Gabri's `appearanceType:
priest_of_the_flame` (`content/raws/companions/hesk.json`). Gabri's white is the Wielder's;
Hesk's only his apprentice. So a HESK player already looks like a priest of the Flame, and the
ring's PRIEST face shows nothing new on him -- the street reads the same body either way.

Provenance: the name HESK is the owner's own, given in the chargen wizard on 2026-12-10 (the
MC is Gabri's apprentice, never Gabri). The look is a leftover of the old GABRI sheet, not a
ruling.

- **A.** Give Hesk one of the existing non-priest looks (a dockhand's or a serf's). Cheap, the
  PRIEST face reads clean again, and an apprentice in work clothes fits "no Flame of your own
  yet".
- **B.** Keep the white on Hesk and make it mean something: the street treats him as the
  Wielder's household, and the PRIEST face is just disallowed for him. More design, and it puts
  Hesk a step closer to Gabri than the ruling does.
- **C.** A look of his own (apprentice's leathers). Best fit, needs new art.

**Recommendation: A now, C when there's art for it.**

#### 2. The ember only takes a worn or broken Thin Fellow

The ruling is that only Gabri's ember finishes the Thin Fellow. G3 added a precondition nobody
ruled: the ember only catches once he's worn to a third or his guard's broken. Open it sooner
and he slaps the shutter shut ("TOO SOON, APPRENTICE.") and gets a free swing; the ember's
still yours to try again. The crosshair tells you which (`NOW -- HE'S OPEN` / `WEAR HIM DOWN
FIRST`).

- **A.** Keep it as built. The steel matters, the ember's the finisher, and the crosshair
  says when.
- **B.** Drop the precondition: the ember works the moment you're in his face. Closest to the
  bare ruling, but the fight before it stops mattering.
- **C.** Keep the precondition, drop the punishment: too soon just doesn't open (NOT YET),
  no free swing.

**Recommendation: A.** It's the only one where the fight is a fight and the ember still ends it.

#### 3. Smaller R3 calls

- **Should any face ever carry a pick?** `GuiseAct::Pick` is new; none of the four faces has
  it, so a seen pick under any face breaks it (REMAN-ARTIFACTS sec. 9). A shopkeeper at his own
  strongbox, say?
- **Nobody is ever on the Gull's guest floor**, so a pick upstairs is never seen. Wants someone
  upstairs (a maid, a guest going to bed) -- a design call.
- **A fresh DEVIN can't have Fenner's cutlass (43C) and a bed (12C)** on 40C. The playthrough
  buys Brann's knife instead. Nudge the purse or the ticket if the cutlass is meant to be the
  first-morning blade.

### Lane S -- sound

1. **Death jingle:** Jingle_Lose plays only when the LOT death voice is missing. Every death, or
   never?
2. **Case-close jingle:** the LOT sting wins when present. Prefer Little Robot's achievement
   jingle?
3. **Trap_00 on a lock opening** (fresh checkout only): keep, or silence?
4. **Spells:** nothing in the pack fits a grounded working. A cast sound per working from
   another pack?
5. **Wood/metal steps on a fresh checkout** are silent. OK, or commit a wood set?

### Lane F -- front door and saves

1. **Title epigraph:** "Outside the inner walls..." (Lord of Trojia L2328). Keep, swap, drop?
2. **Calling in the save browser** is inferred from the sheet's three Primary skills (companions
   show their epithet, a hand-built sheet "OWN PATH"). Carry the calling id in the spec instead?
3. **Three manual slots** plus two autosaves kept. Unlimited saves wants a new naming scheme.
4. **Delete:** BACKSPACE / pad X, pressed twice. OK?
5. **Pause row SETTINGS renamed OPTIONS.** OK?
6. **Difficulty numbers:** taken x0.5..x2, dealt x1.5..x0.75, foe wind-up x1.5..x0.75 across
   -100..+100, identity at 0. A new game starts on the machine's last dial; a load keeps its own.
7. **Window mode:** WINDOWED / FULL SCREEN (borderless) only, no resolution list. OK?

### Lane C -- character creation

1. **Vervadia and Fiorra left out** (horselords L143, pegii riders L144; the ward has neither
   animal). Want them in with a non-animal trait?
2. **Homeland traits are numbers, omens are verbs.** Make the traits verbs too?
3. **The three omens** (the eclipse, the offering night, the druids' almighty), once a day. Right
   three, right rhythm?
4. **Custom calling numbers:** seven majors at 20 (25 in your register), favoured pair +12 each.
   The old 3/3/6 sheet and its dagger are gone from the door. Bless?
5. **YOUR PAST is optional**, a row on REVIEW. Right?
6. **Sex and pronouns still unasked**, text neutral, per the rule. Flagged for a later ruling.
7. **THE EMPIRE'S OWN gives Watch +5.** Does a Trojian-born gutter rat get a warmer Watch?
8. **HESK's past in Gabri's voice:** shows `hesk.json`'s bio as is. A Gabri line you write goes
   in `hesk.json`, no code change.
9. **Word ceilings raised** for creation's feet labels and band. Right trade?
10. **Mercian trait line** trimmed to "Your hands know a bowstring. You still have the draw."

### Lane M -- maps and passage

1. **Which guise forbids passage?** A Watch-kin face is refused ("NO WATERMAN ROWS THE WATCH.").
   Refuse the Priest's robe too, or let the Watch ride at a higher fare?
2. **Does Merle still row after his floor fight?** The boats keep running today.
3. **Fares and hours:** boat 3C + 1/40 tiles, 1h + 1/90; cart 2C + 1/40, 1h + 1/60. A ride is
   slower than walking on a ward this size. Intended (hurt or laden), or shorter hours?
4. **Learning stops:** standing at a stage makes every stop of that kind "heard of"; leads still
   do too. OK?
5. **Underground floor names:** the map's FLOOR row reads UPPER / LOWER (the game has no levels). A canon name for the outfall's runs?
6. **Walk-time TRAVEL** is unbound (T/X are passage); its code stays for its tests. Delete it in a
   follow-up?

### R3 bodies -- viewmodel, dress, crowd looks

1. **Merle's "burn and all"** (DUNGEON-DRAFT 8) read as how deep he's in, so no burn scar on him.
   If it's a real burn, where?
2. **Brann's look:** broad, moss-green coat over linen, no apron or cap, so he never reads as Merle
   or the Thin Fellow. Overrule?
3. **The smuggler:** the prisoner's sacking dyed sea-grey under a knit cap (no licensed sailor's
   shirt without the bear hood). A sailor's smock rig from the asset lane would be better.
4. Seen on the way: the Outfall entry's plank stack still half-reads as a hand (r3-stage); the
   Gull-wall queue is still single file (crowd-flow); `--guise=dockhand-street` and
   `shopkeeper-street` never land -- `--guise=dockhand --hands-up` is the sleeves' frame.

### R3 stage -- the Outfall

1. **Gabri's body:** R3-stage stood him on the townsman rig; at the merge he took R3-bodies' dress
   -- the Flame's white to the shin (a 17th coat dye) -- so he no longer shares a tunic with the
   Thin Fellow and Merle. The black leather under it (under 6, legs 2) doesn't read at the bars:
   sleeves and legs come out tan under the lamp. A robed rig (`knight.glb` is mapped to nobody)
   would still be better.
2. **The prompt is aimed, the key isn't.** CLIMB / GO DOWN / EXAMINE and the clue prompts show only
   when you look at the thing, but `interact()` / `examine()` act on whatever's in reach. Key
   follows the reticle too?
3. **You arrive facing south**, back to the bars. Facing the bars is a DUNG facing (save) change.
4. **The culvert behind the bars** is new geometry with no canon name.
5. **Moved, no canon touched:** the Old Stone's glowstone to 101,57; the 13 lamps off the walk
   lines, half scale, 0.02 under the vault (sidecar rebaked).
6. **The quay checker** in `docks_surface.trojsav` is paved over render-only (the population twin
   walks that map). Fix it in `gen_docks_surface.py` on any rebake and drop `floorMaterial()`.
7. **No sky underground** now (own fill, carried light). A critic who still sees a hole sees black
   -- send the spot.
8. **The journal still names surface places underground** (`journalPlaceAt` has no world on an
   entry). Lane J's fix.

### Lane H -- the HUD

1. **Weapon wear isn't in the sim.** The plate's wear bar is built but fed -1, so it never draws.
   Its own sim lane (it'd move the twins)?
2. **Lock tiers:** PLAIN / WARDED / STOUT / MASTER'S LOCK off the wards. Or HASP / BOX / STRONGBOX?
3. **No locked doors exist** -- the only locks are the Gull's strongboxes, so the "locked door"
   reticle frame is a strongbox. `lockTierName` is ready when doors get locks.
4. **The quick wheel shows all ten slots**, held on Q or D-pad down, new action `QuickRadial`
   ("quick_ring", appended). OK?
5. **The wheel doesn't pause the world** -- it dims it, the ward keeps moving. Slow or pause?
6. **Vitals auto-fade** is on by default (`--hud-fade=off` pins them). Wants an OPTIONS row and a
   saved setting -- lane F's page.
7. **An effect's ring length isn't stored** (only `expiresAt`); exact in play, approximate across
   a load unless the hold gets a `laidAt` (sim change).
8. **The readied link moved to the weapon plate**, dimmed while it cools. OK?
9. **Effect names show on the pause card** (no pointer on the HUD). OK?
10. **The compass place walk** (`composePullHud`) still pushes a vector every frame before lane H
    clears it -- lane J can drop it once `compassTicks` is in.
11. **The fast GPU:** lane H added the `NvOptimusEnablement` / `AmdPowerXpressRequestHighPerformance`
    exports (this laptop gave the exe the iGPU). Every lane's fps number moves with it.
12. **E can still start a talk the reticle didn't name** (people are named inside 24 degrees; the
    resolver doesn't ask for facing). Should the resolver need facing?
13. **The HUD's `clearTransparent()` also clears an unread depth buffer**, ~0.9 ms at 1080p. Owner
    of the overlay: drop it?
14. **Tiny windows (320x180):** the bottom band can run out and the voice line falls back to "..".
15. **`Session::flashHit(HitSide)`** lights the struck edge red for 24 steps; nothing calls it yet
    -- r3-play should, wherever a blow lands.
16. Words: LIFT on the crosshair for a steal (the sim's own); no Magicka, no third bar, no levels,
    no quest markers; the compass shows place ticks and the one followed bearing only.

### Lane J -- the notes

1. **COND %** reads 100% on anything wearable (no wear in the sim yet). Hide the column until then?
2. **MAJOR / MINOR** on the SHEET is read back from levels (six best = MAJOR), since the save keeps
   levels, not tiers. Fixed for life wants an optional `SKTR` section. Say the word?
3. **Tab opens the notes**, and J (the Menu binding) still does. Move the default back to Tab?
4. **E flips tabs inside the notes**; ENTER / A confirms. OK?
5. **HOLDING NOW** for active effects (MAGIC-CANON's "a hold"). Or ACTIVE?
6. **Letters live under CASEBOOK** as its third sub-tab.
7. **A new game opens on the CASEBOOK tab** and the world isn't held there (walking puts it down);
   everywhere else the world waits under the notes.
8. **START over the notes** opens the pause menu on top. Should it close the notes first?
9. **The map's foot prints TAB** for its views, but Tab closes the notes; on the MAP tab the views
   are on 1-4 and LT/RT. Drop TAB from the map foot, or let Tab page views on that tab?
10. **No world under any notes tab** (~13 ms a frame saved); the margin is page-black now.

### Lane T -- talk and trade

1. **No mend or recharge service exists** -- the service row shows only what's real (WARES, PAWN,
   LEARN, COMPOSE, HAGGLE, BUY, SELL WHAT YOU TOOK). A mender, and who?
2. **Nothing goes back into a container** (no slot in the sim). A put-back, and saved?
3. **A strongbox empties at once** (`crackStrongbox`), so its button says EMPTY IT. One at a time
   is a burglary sim change.
4. **No dungeon stashes**; the page serves a searched body and a picked strongbox. Stashes?
5. **"A LODGER'S STRONGBOX" / "NOT YOUR ROOM"** -- a novel word for the boxes?
6. **Asked topics dim for the visit, not the save.** Keep them across a load (optional SESS
   section)?
7. **Haggle reach:** attitude (Hostile 0 .. Kin 100) plus half the Streetwise gap (-30..+20),
   clamped; pushing past half the reach is HaggledHard. Tuning is yours.
8. **The old H-key argument is gone from the page** (still in the sim and its tests). Keep or
   retire?
9. **`--shop=oversell` drains Fenner's till first** (capture plumbing); the confirm is the real
   path.
10. **Clock and purse stand down in a conversation**, so the top band runs full width. Purse back?
11. Shared-file edits for the 60: `framebuffer.cpp` (now one path with lanes C and H) and
    `hud.cpp` (a 256-entry font table).

### Lane P -- perf

1. **Every windowed exe asks for the discrete GPU** (`gpu_preference.cpp`, linked into `granadad`
   and the workbench). Lane H had the same two exports in `main.cpp`; the merge keeps the one file.
2. **`perf-check.ps1` looks for `run-hidden.ps1`** beside itself, then in `fom-s1`. Drop the
   fallback when sprint/s1's launcher lands.
3. **The crowd is lit with bind-pose normals and always was** (raylib's CPU skin wrote the posed
   normals to the colour slot). The GPU skin keeps that look; posing them is one shader line but a
   look call. The wave 3 merge skins R3's dress layers the same way, so a coat and its body agree.
4. **The room cull's rule:** a roofed cell's room is every roofed non-wall cell reached without
   crossing a wall/floor/ceiling; doors, posts and furniture don't close it, window glass does
   (drawn opaque). See-through glass would need the window roles as portals (`seeThroughRole`).
   Rooms over 1536 cells or 48 openings aren't culled.
5. **The ward's tick runs ahead on one worker** (`ward_forecast.hpp`): the next tick's route
   searches are worked out on a copy and the real tick takes an exact-match memo, same order,
   same thread -- the twins can't move (`--forecast` on the gate, `test_ward_forecast.cpp`). No
   render-thread pipeline: it'd only hide ~5 ms and add a frame of lag.
6. **Don't start a thread mid-play** -- a thread per second gave a repeatable ~60 ms GL stall; one
   thread started with the world doesn't. Measured, not proved (likely the NVIDIA driver attaching).
7. **The one-frame misses are the CPU blocked in the driver**, not the card: GPU timestamps
   (`capture.cpp`, `--perf-log` only) show ~2.5 ms of card per frame and the card idle for the
   whole stall. Most likely the hidden desktop's present path. Needs a ruling: a run on the real
   screen, or vsync/fullscreen as a settings call.

### R3 play -- the player critic's round

1. **The Grate Arm's sack as the first lie-up** (D17): the owner's SLEEP/WAIT line says a wait
   touches no hit point, so the wait stayed as it was and the mend went before the first fight --
   the sack already dressed at 43.6, 48.6 lies up like the bedroll. Fine as set dressing doing a
   job, or would you rather write the first mend?
2. **A shopkeeper's face doesn't survive a punch** (D4): the guises table says no (fence,
   smuggle). Left alone. Under the table as it stands a dockhand brawls and a watchman carries
   steel; a priest and a shopkeeper do neither. A slip sets off the ward's BLOW alarm and a
   common body says a `street.unmasked` line.
3. **The duel: "read him or die"?** He swings every 90 steps now (was 72), a held guard only
   softens it, and his guard breaks only once he's bled to half. At the wave 3 merge it was played
   on real keys at the default dial, off the critic's full-blood save at the Parlour door, by a driver that only
   reads the screen (his pose for the tell, the blood bar, the reticle's note) at about 13 looks a
   second: four tries out of four won -- guard up on the tell, two jabs after each blow, E when the
   note went to NOW -- HE'S OPEN -- ending on 19%, 36%, 30% and 30% blood, about 14 seconds each.
   Standing still and doing nothing, he's got you to the last cell in about 12. So it's winnable and readable,
   but tight. Two things a player will feel: he comes in on your front-right diagonal, so you read
   the tell on his head and shoulder at the edge of the frame, and a missed tell costs about a
   quarter of your blood. Cadence slower, or is "read him or die" the Parlour you want?
4. **M under the ward** (D6): r3-play had M refuse down there; at the merge lane M's local map
   answers it instead -- the Outfall's own rooms by name, no ward map to swap to, the cursor
   still reckoned from the quay grate. That's the "Outfall plan on M" r3-play asked about, so
   the old `d6-00-m-says-no.png` was stale and has been taken out of `r3/play/after/`.
5. **Settled at the merge, from R3 stage's list:** under the ward the key now does exactly what the
   prompt names (R3 stage's question 2) -- so the bars climb, a clue reads and the skin's looked at
   only while you're looking at them, and when the prompt's blank E does nothing. You still land
   facing south, now named `outfall::kEntryYaw` (question 3). The journal's places come through the
   one resolver, `Session::placeAtTile`, and a talk's site is written as the reckon point
   (question 8).
6. **One aimed target, and the street key.** The reticle's attitude glyph and its off-axis silence
   now read the target `resolveInteract()` picked (speaker and cone ride on it) instead of
   finding somebody again -- which under the ward could find a street body. But on the street the
   key still talks to a person the reticle won't name because he's off its 24-degree cone. Making
   the key obey the cone too broke fifteen suites of scripted talks that press E beside somebody
   without facing him, so it's left as it was. Should E follow the reticle on the street as well?
   And under the ward a person's prompt has no cone at all: from the Parlour door the reticle says
   CONFRONT THE THIN FELLOW with the crosshair on the doorway and him at the frame's edge (the key
   agrees -- it's the sim's reach -- but it doesn't read as aimed).
7. **The hit-direction flash** is lane H's `Session::flashHit`; r3-play's stub is gone and its
   blows call the real one.

### Lane audit1 -- the round-4 auditor's fixes
No LANE-NOTES this time; the lane's own write-up is `docs/frames/phase15plus/audit1/README.md`.
1. **The perf gate fails now, and it's right to.** `scripts\perf-check.ps1` runs pages, a moving
   camera and a real fight, worst of three. At audit1's merge, taproom, barter and walk-19 came in
   UNDER 60 min. Barter's the first to fix (a 12.6 ms tick as Brann's page opens, then 4-5 ms of page
   HUD). Update: after perf2 the round-5 auditor still had 5 of 11 scenes under; the merged tree is
   being re-measured, and PLAY.md 7b gets the numbers.
2. **Bodies take things back; strongboxes don't.** The STSH section is optional and SESS stays 1. A
   body keeps what you put on it and you can take it again. A lodger's strongbox gives up everything
   at once and refuses with NOTHING GOES IN. **Should strongboxes take things too?** It reads fine
   as a rule (a box you've emptied is shut), but a player who wants to stash loot in a lodging box
   has no way to. Say which.
3. The tells ride the difficulty dial; CREDITS is on the title; the Outfall's floors read UPPER/LOWER.

### Lane dress -- round two
No LANE-NOTES; see `docs/frames/phase15plus/dress/README.md` ("What's still open").
1. `native/tests/golden/lit-dusk.png` was re-blessed on purpose (V15, dusk at seven reads as
   dusk) -- old and new side by side in `golden-lit-dusk-old-new.png`. Render-only; the twins
   don't move.
2. Still open: the Gull's bar is a full-height block, so Gerta behind it never shows; V17's
   knots are render-only (the sim still files them one to a cell); the water by Merle's shed
   sits 0.9 m under the deck by design.

### Lane climax -- cast and the creation bust

1. **Creation bust costumes** are picks, not canon. Homeland: Trojian red cloak and bronze pin,
   Mercian green hood down with a bow strap, Reman faded blue scarf, Frandian sheepskin collar.
   Calling: dockhand smock and hook, deckhand striped jersey and rope, watch runner tabard and
   whistle, netter's net, mudlark rags and probe, roof tenant patched coat and candle,
   almsbearer's bowl, stallkeep green apron and purse, copy clerk black coat and quill. Omen:
   Eclipse a dark crescent under the eye and a black disc on a cord, Offering Night soot on the
   cheek and an ember charm, Almighty six beads. Keep, or rule what each wears?
2. **Gabri** is drawn in the Flame's white to the shin over black leather (gabri.json bio, L2340),
   red hair to the shoulders. Is the leather meant to show (sleeves, breeches) or only under it?
3. **Gabri's prompt note** reads YOUR MASTER. Has he an epithet you'd rather it said?
4. **Eye colours** on the cast are drawn from the dress key (mostly brown, some grey, blue,
   green). Any named face with a canon eye colour?
5. **Notes from the lane, for whoever picks them up:**
   - The beige lump at the Grate Arm (player critic P5) isn't the hands: it's `prop_sack`, the
     mend-point sack stack, untinted cream 4.8 m out on the floor, lined up on the fist and
     the lantern from the default eye. Tint it hessian or move it off the eye line (dress's).
   - `buildShedSkin` in `actor_instances.cpp` is dead now (the stage builds its own hide).
   - The CPU fallback `drawActor` doesn't draw the head pieces (cut / beard / hat).
   - Brows and eyes only on the townsman and townswoman heads so far (`dressFaceDepth`).
   - At the hand-over the in-hand lantern sits half under the subtitle row; any higher and
     it crosses the bars. Tam's skin is still on the pale side under the flare.
   - `--guise=*-street` lands, but frames whoever made way -- often a wastrel in a doorway.
   - The boathouse post is just close to `--spawn=46,46,8`; move the spawn if the frame matters.

### Lane layout -- text, labels and the band
The round-4 director's text-and-label pass plus the player's list. Picks you can overrule:
1. **The map footer always says its words** (the earned-text law had it at bare keycaps). One
   call in `map_view.cpp` brings the law back.
2. **Notes and map keep the tight grid at 720p** -- leading would cost the sheet STREETWISE
   and THE FLAME. 1080p is leaded. Same for the 720p HEARING page and anything at 320x180.
3. **Street barks stop at the door**, and a passer-by needs a sight line to be heard. Taproom
   talk untouched.
4. **The entry line** ("THE BARS ARE SAWN THROUGH") is said at the bars only.
5. **A plain wall gets no prompt**; `E - LOOK` only over something with a line to give.
6. **Street names hang under the eye line**, on the street or water they name, never the sky.
7. **The quiz and YOUR PAST show whole answers** (no stubs). The word ceilings now sit on the
   counts: quiz 135 (asked 90), past 98 (asked 80). Say if the diet wins instead.
8. **TEXT SIZE LARGE at 720p:** trade and a chest need 64 columns side by side and get 60, so
   those two stay at the window's letters at 720p (1080p goes large). The other way is one
   ledger at a time with TAB between. Want that?
9. Also in: one ledger row for every page, pages hide the street's rows, creation is one frame
   on every step, a bracketed line goes up as narration, local save times, VIDEO grew WINDOW
   SIZE / BRIGHTNESS / SUBTITLES / SUBTITLE SIZE (controls file, never a save), the quick ring
   fades the street's names, and the held options page is 0.7 ms of HUD (was 3.4-3.8).
10. Gabri's prompt at the bars is the reticle's (climax's `GabriBeat` target); the place labels
    are layout's signs. One source each, nothing drawn twice.

### Lane feel -- the duel for a human

The duel-for-a-human pass off the round-4 player critic. Things decided without a ruling, so you can
overrule them:

1. **The duel teaches itself once.** The first tell of the first Thin Fellow fight: the plate says
   GUARD and he holds his swing (three seconds at most) till your guard's up. His blade turns on
   yours, the ring goes gold, the plate says NOW -- SWING and he holds again till you do. Land it
   and it says GUARD, THEN ANSWER and never comes back. The wording is a pick (`session_duel.cpp`,
   `session_combat.cpp`). The lesson isn't saved, so it replays after a load.
2. **The answer is three times a jab at Fair and under, falling to twice at the top of the dial.**
   Mashing at a guard that's up goes on his blade for half and never opens him. Numbers are
   `kAnswerDamageQ8` / `kAnswerDamageAtBrutalQ8` in `dungeon.hpp`, tuned off the 250 ms bot table
   (`test_duel_feel.cpp`, skipped by default -- `--no-skip` to see it).
3. **A hard NPC swing still breaks your guard and gives no opening.** That's the old rule (40 of 256
   swings) and it stays: it's what makes Hard hard. If you want every caught blade to open him, it's
   one line in `noteGuardCatch`.
4. **The aim assist only pulls when your hands are off the head.** Any mouse motion or arrow owns
   the view outright. 40 degree cone, a tenth of the error a step, capped. Only with a real window
   (`duelFeel`), never in a demo. It sets yaw, so it is not "never hashed" (the comment at the top of
   `session_duel.cpp` says it is).
5. **Hard's tell has two curves now.** The dungeon's `foeTellSteps` on the hard side runs its own
   (19 steps at +50, 15 at +100) because A4's 26 steps let the 250 ms hand win 10 in 10. The Gull's
   NPC wind-up still follows A4's single curve. One dial, two hard curves: **do you want one?** The
   +50 "4 in 10 won" is ten screen-driver tries with no SHA kept, and there is no gated Hard band
   in the duel-feel test.
6. **The morning trader (first hour).** The schedule wasn't touched, and it isn't the problem: at
   08:00 all seven counters are open with keepers at their posts. From the start tile (156,63), in
   tiles: Harl's Yard 17, Fenner's Pawn 25, the Slop-Chest 31, Squall's Apothecary 42, the Ropewalk 88,
   the Hardtack Oven 89, Brann's Chandlery 97. Jorun isn't a keeper, so he never had a trade to
   offer. What was missing was knowing where to go: now the counter's building and its keeper say
   OPEN TILL SIX BELL (or SHUT TILL SEVEN BELL) on the reticle, the map's place page has a TRADE
   row, the journal says it after WAS AT, and the first quiet moment in the street says "HARL'S YARD
   IS OPEN -- E 17. THE COUNTERS KEEP SEVEN BELL TILL SIX." Is that enough, or should somebody walk
   you there?
7. **Shared barks across boots -- left as is, by your call.** The content fix instead: Petra
   Barnacre, Jorun Yardarm and Joss Ashenpier (the three serfs standing by the start) have their own
   cells in `voice_barks.json` -- `pass.who.<name>` five lines each, `farewell.who.<name>` two each --
   and their own cell is tried first. The Kingsday row moved out of pass.serf into Petra's. The
   family's `farewell.serf` is the sim side's, so it's untouched; the named goodbye swaps in on the
   voice row only. The lines are picks in the ward's register: check them.
8. A stage direction like "(a small shape, gone before you look)" no longer gets a colon after the
   name.
9. **"GUARD UP" stands down under the lesson plate** (`Session::blockLine`). The round-5 auditor
   found the committed proof frame (`feel/02-teach-now-swing.png`) still shows it printed through the
   plate's body line, and the row is an eased toggle, so it fades out over the plate rather than
   going. Not fixed by this pass.

### Lane audit2-docs -- for the owner

1. **Is the Fair Parlour duel meant to be one exchange?** The pinned duel is now 1 guard, 1 answer
   and about a second of ward clock (`test_dial_fight.cpp`: it was 3 swings, 1 guard, 11 hp and 2 s
   before feel). Round 3's real-key duels ran about 14 s. The answer's triple damage plus the open
   window did that. If the climax should take longer at Fair, the knobs are `kAnswerDamageQ8`,
   `kAnswerOpenSteps` and `kThinFellowMaxHp`, all in `dungeon.hpp`.
2. **Should strongboxes take things?** See Lane audit1, item 2.
3. **Comments that disagree with the code**, found by the round-5 auditor and not touched by a docs
   pass: `session_duel.cpp` lines 1-4 say "never hashed" (the open window is hashed and saved, and
   the assist sets yaw); `test_dial_fight.cpp` near line 194 calls its Fair pin the pre-dial numbers
   (it was re-pinned); `dungeon.hpp` lines 122-127 say the dungeon tell uses the Gull's curve (on Hard
   it has its own); `dialogue_topics.cpp` near line 826 cites MAGIC-CANON 5.0, which is on main and
   not in this tree.

### Lane audit2 -- for the owner

1. **The Fair duel question above is answered.** One exchange was the pinned test duel. Real keys
   on Fair in the Parlour: 4-6 guards, 2-4 answers, the ember 7-11 s in, three tries, three won.
2. **Hard: which number do we tune to?** A hand that never slips wins 28 of 40 on Hard in the sim
   test. The screen driver with a 250 ms hand won 4 of 10. The test gates what the bot does
   (50-85%, and under Fair). If Hard should be a coin flip for a person, the screen driver is the
   one to chase.
3. **At 2560x1440 a shout, the strip and the street line don't all fit** now the plates have
   padding, so the street line is dropped whole while the other two are up. Fine, or shrink
   something?
4. **Trade, container and oversell pages don't take TEXT SIZE: LARGE at 720p.** At scale 4 the
   window is 60x16 cells and they need 64x18. They grow at 1080p. Pinned as it is; a narrower
   layout is the fix if you want it.
5. **The lesson plate sits under the compass** (it was over the Thin Fellow's chest at 720p).
   Say if you'd rather it lived somewhere else.
6. The comments in audit2-docs item 3 are fixed.

Build notes: the clang Windows build needs `GRANADAD_WERROR` off (`-Wmaybe-uninitialized` is
GCC's); WSL wants `-DSDL_UNIX_CONSOLE_BUILD=ON -DPLATFORM=SDL -DOPENGL_VERSION=3.3`.

### Lane perf3 -- the far crowd's shadows
1. **What grew in wave 4 was the shadow pass, and it was the far crowd.** Climax V5 made every
   crowd body a full glb rig with head pieces (hat, hair, beard), and every one of them was
   skinned in the depth shader, 64 bones a vertex, ~200 bodies into the shadow map: 2.5-3 ms of
   card a frame, spikes to 16 ms on the walk. Not the cobbles -- dress V14's 4x cobbles are 1.9M
   of the shadow pass's triangles and cost ~0.1 ms of card there; they cost in the main pass
   (twice the triangles, `pieces` CPU 0.8 -> 2.5 ms).
2. **The fix: far bodies' shadows are posed once** (`castFor`, `skin_gpu.cpp`). A far body
   stands in its rig's rest pose with its dress's hidden bones, so every one of a kind sends the
   same vertices. Each (mesh, pose) is summed on the CPU once -- the skin shader's sum, bone for
   bone -- kept as a plain mesh and drawn through the plain depth shader. Head pieces the same
   (`DressSkin` keeps its bind pose, bones and weights for it). Six built a frame after the
   first two frames; until one's built, it skins on the card like before. Near (animated)
   bodies and the colour pass don't change.
3. **The walk's hitches were the shadow cells' rebuilds.** Pieces come and go at the view's
   edge as you walk, so cells rebuild, and with V14's cobbles (2,600 vertices apiece, four times
   as many) four rebuilds a frame was 9-15 ms. Rebuilds now stop at 120k vertices a frame
   (`kCellBuildVertexBudget`, `shadow_batch.cpp`); a cell that waits draws what it holds from its
   batches and the newcomers one by one, same depth. Walk-19's frames over 12 ms went 70 -> 2.
   Dropping the cobbles from the shadow map instead was tried and turned down: 0.85% of the
   16:00 street changes (the cobbles shade each other at a low sun).
4. **The look doesn't move.** 1080p shots of every perf-check scene plus piers at dusk, the grate
   and a crowd-facing street came out byte-identical to the wave 4 exe. No golden re-blessed.
5. **How it was measured, so you can do it again:**
   - Interleaved A/B (A, B, B, A ...) on the hidden desktop, same content dir for both, worst of
     three per scene, the machine's CPU % logged beside every run. `scripts\perf-check.ps1`
     runs one exe; for an A/B run it once per exe per round with `-Exe` swapped.
   - The perf log's `gpu_shadows` column is the card's time in the shadow pass (timestamps,
     `capture.cpp`); `cpu` is the frame's CPU. Read those before you guess.
   - Builds: Windows is llvm-mingw clang, `RelWithDebInfo`, Ninja. WSL is GCC `Debug` with
     `-DGRANADAD_WERROR=ON -DPLATFORM=SDL -DOPENGL_VERSION=3.3 -DSDL_UNIX_CONSOLE_BUILD=ON`
     (the console build skips SDL's X11/Wayland check), then `ctest -j 16`.
   - Twins on the lane's own `granadad-twin-gate.exe` with `GRANADAD_CONTENT_DIR` set: tavern 900,
     population hour 16 x 7200, and population again with `--forecast` (same hash).

### For the owner when he's back: one 60 fps check only he can run
On the hidden desktop the dusk and night streets take a 20-30 ms frame in roughly one run in
ten (94cb5f06: 3 runs of 26 had one). The thread isn't working through it -- about 5 ms of
`cpu` in the frame -- and the card sits idle. It lands at a different moment every time, so
nothing in the world sets it off. Our best guess is still the hidden desktop's present path.
We can't run on your screen, so please run `scripts\perf-check.ps1` yourself, once windowed
and once fullscreen. If it's clean, the 60 fps box is done. If not, the perf log names the frame.
