# Granadad: The Darkstreets

*(project codename: Flame of Mercolas. The engine's marketing name is the **Mercolas Engine** —
a name only: nothing in the source tree is called that, and nothing should be renamed for it.)*

A first-person investigation **sandbox** set in the Docks district of **Granadad**, capital of
Trojia, from the novel *Lord of Trojia*. The player is canonically Devin but plays as whoever
they choose, on the trail of a hidden bloodletter, with Elder-Scrolls-style freedom. Whoever you
pick -- a calling, your own sheet, or the Hesk and Devin quick starts -- you're Gabri's
apprentice, never Gabri.

Underneath it is a deterministic tile simulation of the district and the ~692 people in it, who
have jobs, homes, relationships and an economy, and who carry on whether the player is watching
or not.

## Where the code is

The game is being rewritten in C++. **`native/` is the live tree**; read
[`native/README.md`](native/README.md) for the two ways to build it and what the gate covers.

```
.\scripts\gate.ps1                         # reproducible build -> dist/, commit stamped
.\dist\granadad.exe                        # the game
.\dist\granadad.exe --smoke=120 --screenshot=frame.png   # a frame (this build opens a window for one frame; the Linux build opens none: Mesa llvmpipe, no GPU)
.\dist\granadad.exe --nemesis --screenshot=rival.png    # lose three fights, watch him rise
.\dist\granadad.exe --ward                # the compounds, two years, as text
.\scripts\verify-windows.ps1               # finishes the cross-toolchain determinism gate
.\dist\granadad-workbench.exe              # the WORKBENCH: a Unity-shaped editor over the live ward
```

**The workbench** (`docs/WORKBENCH.md`, added 2026-10-09) holds one running world and
shows it six ways at once -- the ward from above, what the player sees, every person,
place, errand and carried thing, an inspector and a console -- driven by the mouse, a
command line, a `--script`, or `--serve=DIR`, where any number of agent workflows drop
command files into one shared world and all see the same picture.

`gate.ps1` (`gate.sh` off Windows) is `docker compose run --rm --build build` with
`GRANADAD_REVISION` set to the commit you are on, `-dirty` appended if tracked files differ
from it, so `dist\GATE-STAMP.txt` and `granadad.exe --version` name the tree that was built.
Type the compose command by hand and it builds exactly the same; the stamp just says `unknown`.

`granadad.exe --help` lists every scripted line the build plays back with no window:
`--trail`, `--flame`, `--skyrun`, `--contract`, `--roofs`, `--nemesis`, `--burgle`,
`--dungeon=<entry|parlour|escape|merle>` (`escape` is the Parlour after the Thin Fellow's
got away: the gap, and Tam Sedge's skin by it), `--guise=<menu|dockhand|watchman|priest|shopkeeper>`,
`--epilogue`, `--credits`, `--pause=settings`, and `--playthrough[=DIR]` (creation to ending
with a mid-run save and reload).

**Start here: [`PLAY.md`](PLAY.md)** -- how to launch it, what to try in the first ten
minutes, and an honest account of what is and is not fun yet.

You spawn on the Tarwalk looking west down the working quay, with the frontage and door lamp
of the Gilded Gull -- the captains' tavern -- filling the left of the frame and the harbour
open on the right. It is eight in the morning and the street has people on it: between
eighteen and thirty of the ward's six hundred and sixty-one are drawn in that first frame,
depending on the hour. You have a case open and one lead in it: a body came up against the
outfall grate at low tide. `E` talks to anybody standing in front of you, in the street or in
the taproom (use `TAB` or the arrows to step across inline keywords in a reply, `ENTER` to ask,
`PgUp`/`PgDn` to scroll reply history). `MOUSE1` swings at whoever is in front of you, `J`
opens your notes (`I` for the journal index), `M` the ward map, `T` waits, and `ESC` pauses
(with SAVE, LOAD, CONTROLS, and SETTINGS for volume, effects, music, and day length). The
surface trail runs from the Mission's back room to the Drowned Hold, which reopens the sawn
outfall grate into a nine-room dungeon under the Docks -- ending in a confrontation with the
Thin Fellow, a fight with Merle at his lift floor for the Ring of Illusion, and an epilogue
that lets you keep playing in the ward.

**It moves like a game made this decade.** WASD and the mouse, shift to sprint and ctrl to
crouch (both work as a hold *or* a tap), space to jump, a gamepad if one is plugged in, and
every key rebindable and remembered between runs. **There is no climb key: walk into a ledge
and you climb it.** The physical numbers are anchored to a real human being through one
metres-per-tile constant -- 5 m/s at a jog, 7 sprinting, a half-metre jump that gets you onto
nothing, and a fall curve that is `sqrt(2gh)` rather than a table, so one storey is a knock,
two is a serious injury and three is more than a person has.

**The district has people in it.** Six hundred and sixty-one of them, on top of the
Gull's own seventeen -- against the Java build's 692. They sleep in the compounds and the hovels,
work twenty-eight of the thirty-five K-sites, get hungry, draw their larders down and eat.
The Watch changes shift at six: a day beat on the Tarwalk and the quay, and a night roster
of seven who walk the Ropewynd and the Rise until dawn. Urchins work the bins from seven at
night, thieves come out at ten, and the Eel-Pots are lit when nothing else is. Walk the same
street at `--time=8` and `--time=2` and it is not the same street.

Walk into the Gull: `E` talks and does business, `F` throws a punch, `R` sleeps in a room you
have rented. There are sixteen people in there who keep hours, and two of them will put you
out of the door if you make them.

Lose a fist fight in there and the man who put you on the floor gets something for it: a rung
on his own guild's ladder, weight in the ward that its rival loses, and -- if you keep going
back -- a trade house of his own with a permanent cut of what a mug costs you, and his name on
the compound roll as the Den Duke of the Gullet. You get up on the quay a few hours later. He
keeps all of it.

The Java tree has shrunk to `sim-core/` and `tools/`, kept for what neither has a C++
replacement for yet: `sim-core`'s `WorldSaver` is the only writer of the `.trojsav` format,
and `tools`' Tiled importer is the only way to bake an authored map into one — plus the
golden-vector generator that `native/tests/golden_java_vectors.hpp` is checked against.
`client-observer/` and `headless/`, the old Java client and CLI runner, are gone; `native/`
is the client now.

| Directory | What it is |
|---|---|
| `native/` | The C++ game: format reader, simulation, the 3D first-person renderer (raylib on OpenGL 3.3, hand-written GLSL), SDL3 audio and gamepad. |
| `content/` | **The owner's authored canon. Read-only.** Raws, barks, notables, names, rumors, factions, skills, spells, jobs, quests, the Tiled sources and the baked worlds, and the art packs. |
| `docs/design/` | Binding rulings (`DECISIONS.md`), the setting bible (`DOCKS-GAZETTEER.md`), the feel bar (`COMBAT-FEEL-REFERENCE.md`). |
| `ARCHITECTURE.md` | The 2026-07-12 design, reconciled against the code on 2026-07-31. Every claim is marked BUILT / PARTIAL / NOT BUILT / SUPERSEDED. **Trust the markings.** |

## The constraints that are not negotiable

- **No float or double in simulation state, or in any math that affects it.** Integers and
  fixed-point only. Floats are legal in the renderer and nowhere else. This is what makes the
  world hash identical across toolchains, and it is proven across two of them on every build.
- **The player's position is sub-tile fixed-point and lives in the simulation** — `(tile << 8) | sub`,
  256 steps across a tile. Never client-only float state. Ruled by Eli 2026-07-31 after a
  frame-by-frame Barony study; the reasoning is in `docs/design/COMBAT-FEEL-REFERENCE.md` §2.
- **No `std::unordered_map` or friends anywhere in `native/`.** Iteration order would become a
  property of the standard library, and the twin-run gate is structurally blind to that. Enforced
  by grep in the build.
- **`content/` is never modified.** New files may be added; nothing existing is edited or deleted.

## Design north star

> Social power is maxed from the start; physical power starts near zero and grows through
> exploitable systems — never through levels. Authority and law are first-class domain concepts.

Visually: **the original 2006 *Oblivion*, roughly** (ruled 2026-11-12, `docs/design/DECISIONS.md`:
"Real 3D renderer"; the plan is `docs/design/OBLIVION-PLAN.md`). Free first-person walking with true
mouse-look, solid 3D streets built from the ward's tile data over the authoritative tile
simulation, committed dark — torchlit pools against near-black, architecture as silhouette,
harbour fog. ~~Barony-grade, sharper~~ is superseded.

**One renderer.** The world is drawn by `render3d` through raylib on OpenGL 3.3: the district is
meshed by chunk from the tile data, every surface is lit per pixel by the simulation's own lamp
curve plus a sun and a moon from the clock, with a shadow map, a sky and water shader, distance
fog, bloom and a grade, and the people, their hands and their weapons are low-poly figures built
in code. The terminal-register HUD, the name signs and every page are a software overlay
(`render::Session::drawFrame`) composited over that frame, so the interface stays pixel-exact
whatever the GPU does. There is no second world renderer: the software raycaster this build began
with, and its `--2d` flag, were retired in phase 7 of `docs/design/OBLIVION-PLAN.md`. On Linux
(and in the docker gate) the same GLSL runs headless on Mesa's llvmpipe, which is what
`--screenshot` and the frame tests draw with; on Windows it is the player's GPU. The
`granadad-workbench` game pane is the same frame.

## Canon

Lore lives in `Lore\` in this repo and in the sibling repo `..\LordOfTrojia-MVP` (read-only
reference; the novel always wins; the `Lore\*.html` files are non-canon). Derived game data in
this repo carries provenance notes.

## Sound

Every sound the game makes is mapped by event in `content/raws/audio/sound_map.json` -- edit it
(or drop files in a folder it names) and a running game swaps the new sounds in within a second,
no rebuild. The committed pack under `content/audio/little-robot/` is what a fresh checkout hears;
the Kenney and LOT trees are licensed, gitignored, and layered on top where they're mirrored in.

**Credits.** Sound effects in part by Little Robot Sound Factory -- www.littlerobotsoundfactory.com
-- from the "Fantasy Sound Effects Library", used under CC-BY 3.0
(https://creativecommons.org/licenses/by/3.0/). Details and the list of changes are in
`content/audio/little-robot/CREDITS.txt`. Further sound by Kenney (CC0).
