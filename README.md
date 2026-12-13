<p align="center">
  <img src="docs/readme/granadad-banner.svg" alt="GRANADAD: THE DARKSTREETS" width="100%">
</p>

**A first-person investigation sandbox in the Docks of Granadad, capital of Trojia, out of the novel *Lord of Trojia*.**

A body came up against the outfall grate at low tide. Somebody down here knows why.

![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus&logoColor=white)
![Status: in development](https://img.shields.io/badge/status-in%20development-8a5a2b)

![The title screen over the Tarwalk at eight in the evening](docs/frames/phase14-save-load/save-title.png)

<table>
  <tr>
    <td width="50%">
      <img src="docs/frames/phase6-characters-firstperson/after/01-busy-street.png" alt="Noon on the Tarwalk, the street full of people">
      <br><sub>Noon on the Tarwalk. Everybody's got somewhere to be.</sub>
    </td>
    <td width="50%">
      <img src="docs/frames/phase14-save-load/after-street-night.png" alt="The same street at ten at night, lantern lit, stars out">
      <br><sub>Same street, ten at night.</sub>
    </td>
  </tr>
  <tr>
    <td width="50%">
      <img src="docs/frames/phase12b-dialogue-page/dialogue-keywords.png" alt="Master Venn, landlord of the Gilded Gull, talking about the body">
      <br><sub>Master Venn on the body. The lit-up words are things you can ask about next.</sub>
    </td>
    <td width="50%">
      <img src="docs/frames/map/after-ward-1280x720.png" alt="The ward map. The whole district from above, every street and door named">
      <br><sub>Press <code>M</code>. The whole ward, every signed street and door.</sub>
    </td>
  </tr>
</table>

<sub>Every shot is straight out of the game (the old window build's <code>--screenshot</code>; the Godot one takes them with <code>--shots</code>). The busy street is a bare clone
with no licensed art on disk, so every body in it is built in code. The title and night shots had the
art packs installed (see <a href="#art-packs">Art packs</a>).</sub>

## What it is

You're on the trail of a bloodletter hiding somewhere in the Docks. The book's Devin is the canon lead,
but you play whoever you want. Elder-Scrolls-style freedom. Nobody marks the culprit on your map.
Whoever you pick, you're Gabri's apprentice, never Gabri.

Underneath it is a deterministic tile simulation of the whole district. Six hundred and sixty-one people
live in the ward, plus the Gilded Gull's own seventeen. They sleep in the compounds and the hovels, work
their posts, get hungry and eat. The Watch changes shift at six. Urchins work the bins
after seven, thieves come out at ten. They do all of it whether you're watching or not, so the same
street at eight in the morning and two at night is not the same street.

**It moves like a game made this decade.** WASD and the mouse, sprint, crouch, jump, a gamepad if one's
plugged in. There's no climb key. Walk into a ledge and you climb it. The physics
are anchored to a real human body, so one storey is a knock, two is a serious injury and three is more
than a person has.

**Social power is maxed from the start. Physical power starts near zero.** It grows through systems
you can work, never through levels. Skills get better the more you use them.

## What you do in it

- **Investigate.** The casebook (`J`) keeps every lead, who gave it to you and where it points. The
  bloodletter trail runs twelve leads deep, from the Mission's back room to the doors of a warehouse
  that's been condemned for nine years, and two of those leads are dead ends on purpose. It doesn't stop
  at the warehouse. It goes under the Docks, nine rooms of it, and it ends. The ward's still there after,
  and you can keep playing in it. The journal (`I`) indexes everything you've been told, by person and by
  topic, and you can search it.
- **Talk.** `E` on anybody, in the street or the taproom. Ask them about a place, a person, a thing or
  their work. The answer depends on who they are, how they feel about you and what hour it is. Set your
  tone to polite, normal or blunt, and it moves what people are willing to offer.
- **Work.** Take contracts off the three people in the Gull who hand them out, or ask anyone WHO NEEDS A
  HAND? and run the ward's own errands. Buy at Brann's Chandlery and the Slop-Chest, pawn at Fenner's.
  Serve a writ of eviction for a priest of the Flame, or carry it back unserved.
- **Fight.** Real time, first person. Swing, swing hard, guard. Wear what you find. The pack tells you
  what a cutlass or a buckler changes before you put it on. Cast what your grimoire has readied, like
  Spark Bolt, Lantern Wisp or Knit the Skin.
- **Lose.** Get put on the floor in the Gull and the man who did it climbs a rung in his guild. Keep
  going back and he gets a trade house, a cut of every mug you buy, and his name on the compound roll.
  He keeps all of it.
- **Steal.** Crouch in the dark, lift a purse, put a wire in a strongbox and feel for the pins. Picks
  snap. A jammed lock stays jammed, and forcing the lid wakes the house. Work the roofs with the
  Skyrunners. Light, noise and who's facing which way decide who saw you, and the Watch keeps count of
  what it heard.
- **Answer for it.** Get tagged and the Watch walks you to the Mission for a hearing. Plead, deny, pay
  the fine, serve your days. Kill somebody and the paper asks for the rope at the Saltgate post.
- **Make somebody.** Play Devin or Hesk off their fixed sheets, or build your own. Take one of nine
  callings or answer the ward's ten questions, then a twelve-question past that sets your purse, your
  standing and who already knows your face.
- **Save it.** Three slots and an autosave. Save from the pause menu, pick it back up from the title
  screen. Not while you're in custody.

## The world

```text
              /\
             /||\
            / || \
            \ || /
             \||/
              ||
              ||           ,                           ,
              ||         .'|'.                       .'|'.
              ||        /  |  \                     /  |  \
              ||       |___|___|          /\       |___|___|
              ||       |#\ | /#|         |  |      |#\ | /#|
              ||       |#(o|o)#|         |  |      |#(o|o)#|
              ||       |##\_/##|         |  |      |##\_/##|
              ||     __/#######\__       |  |    __/#######\__
              ||   .'#############'.     |  |  .'#############'.
              ||  .-----------------.   o====o.-----------------.
             {==}=|  .-----------.  |    {==}=|  .-----------.  |
              ||  |  |           |  |     ()  |  |           |  |
              ||  |  |   .---.   |  |         |  |   .---.   |  |
              ||  |  |--(  O  )--|  |         |  |--(  O  )--|  |
              ||  |  |   '---'   |  |         |  |   '---'   |  |
              ||  |  |           |  |         |  |           |  |
              ||  |  '-----------'  |         |  '-----------'  |
              ||   '._____________.'           '._____________.'
              ||       |##| |##|                   |##| |##|
              ||       |##| |##|                   |##| |##|
              ||      _|##| |##|_                 _|##| |##|_
             _||_    (____| |____)               (____| |____)
```

<sub>Trojian line infantry. In the book the legions fight in a shield-wall and put their shields over
their heads when the arrows come.</sub>

Trojia is an empire and Granadad is its capital, maybe the biggest city in the world. Behind the inner
wall are the finest buildings and goods anybody has ever seen. Outside it, the suburbs run for miles and
the alleys run with worse. The Docks are the lowest, wettest edge of those suburbs, where everything the
city eats, wears and gets taxed on comes ashore. The book never shows the harbour, so the ward is built
for the game, inside the book's rules.

Nobody owns the ground down here. The Flame holds it, a Den Duke holds the charge on it, and rent is
ground rent. The Mission of the Flame takes in the dead and sits in judgment on the living. The Watch
walks the Tarwalk and the quay by day and the Ropewynd and the Rise by night. The Skyrunners have the
roofs. Five factions climb their own ladders and fight over how much weight they carry in the ward.

Very few people in Granadad know what a bloodletter is. That's the problem.

The novel always wins on canon. The setting bible for the Docks is
[`docs/design/DOCKS-GAZETTEER.md`](docs/design/DOCKS-GAZETTEER.md).

## Play it

There's no download yet. The game is the Godot 4 project in [`godot/`](godot/README.md) now. The old
raylib front end (`granadad.exe`) is gone. Run it with:

```
godot --path godot
```

No launcher, no config file. Title screen, then character creation, then you're on the Tarwalk at eight
in the morning looking west down the quay, the Gilded Gull on your left and the harbour on your right.
The case is open in your notes with one lead in it, and the line under the compass always names the
next place the trail wants you.

| Key | Does |
|---|---|
| `W A S D`, mouse | move, look |
| `LSHIFT` / `LCTRL` / `SPACE` | run / sneak / jump |
| `E` | use whatever's in front of you. Talk, open, lift, pick, rob, look |
| `MOUSE1` / `MOUSE2` | swing (hold it to swing hard) / guard |
| `C` | cast |
| `J` / `I` | your notes. The sheet, the chart, the letters, the casebook, the grimoire / the journal index |
| `TAB`, arrows / `ENTER` / `PgUp` `PgDn` | in a conversation: step across the lit-up words / ask about one / scroll back |
| `M` | the ward map |
| `T` | wait |
| `ESC` | pause. Save, load, settings, keys, quit |

A pad works too. Pause, then Keys, lists every key. You can't rebind them yet.
**[`PLAY.md`](PLAY.md)** is the long version, with what to try in your first ten minutes and an honest
account of what is and isn't fun yet.

## Build it

You need Docker for the native gate. It builds the sim, its tests, the twin-run gate and the tools.
There's no game `.exe` any more -- the raylib front end is gone and Godot is the front end (see
[`godot/README.md`](godot/README.md) for running it and building the sim extension).

```
.\scripts\gate.ps1               # build in a pinned container, test, publish to dist\
.\scripts\verify-windows.ps1     # finish the cross-toolchain check on this machine
```

`gate.ps1` (`scripts/gate.sh` off Windows) is `docker compose run --rm --build build` with
`GRANADAD_REVISION` set to the commit you're on, `-dirty` appended if tracked files differ, so
`dist\GATE-STAMP.txt` names the tree that was built. Type the compose command
by hand and it builds exactly the same. The stamp just says `unknown`. `verify-windows.ps1 -Build` runs
both halves as one command.

There are CMake presets for a faster local loop. They're in [`native/README.md`](native/README.md),
along with everything the gate covers and doesn't.

### Art packs

A fresh clone builds, runs and plays. It won't look like most of the shots up top, but it won't be
silent: a small sound pack is committed (see [Sound](#sound)).

The 3D models and most of the sound come from asset packs. The bought ones (Synty POLYGON, Malbers Animations,
Artsystack and the rest of the Lord of Trojia lane) can't sit in a public repo, so `content/art/lot/`
and `content/art/lot-3d/` are gitignored. The sound effects come from Kenney's all-in-1 pack, which is
free but a gigabyte, so `content/art/kenney-all-in-1/` is ignored too. The game loads all of them at
runtime when they're there. When they aren't, the people are low-poly figures built in code, the
building kit's lanterns and windows don't draw, and you hear only the committed pack. The tests never need any of
it. [`tools/lot-pipeline/`](tools/lot-pipeline/README.md) is how the packs get staged, and
[`docs/asset-manifest-lot.md`](docs/asset-manifest-lot.md) lists every staged file.

### Sound

Every sound the game makes is mapped by event in `content/raws/audio/sound_map.json`. Edit it, or drop
files in a folder it names, and a running game swaps the new sounds in within a second, no rebuild. The
committed pack under `content/audio/little-robot/` is what a fresh clone hears. The Kenney and LOT trees
are layered on top where they're mirrored in.

### Scripted lines

These were the raylib client's flags, and went with it. Kept here as a record. A lot of the game
could be played back with no hands on the keyboard, through exactly the calls a keypress makes.
That's how a feature proved itself with a picture.

```
.\dist\granadad.exe --smoke=120 --screenshot=frame.png      # one frame
.\dist\granadad.exe --trail --screenshot=trail.png          # walk the whole bloodletter trail
.\dist\granadad.exe --burgle=lock --screenshot=burgle.png   # rob the Gull at two in the morning
.\dist\granadad.exe --nemesis --screenshot=rival.png        # lose three fights, watch him rise
.\dist\granadad.exe --ward                                  # the compounds, two years, as text
.\dist\granadad.exe --smoke=0 --hold --court=rope --screenshot=rope.png   # hang for it
.\dist\granadad.exe --dungeon=entry --screenshot=hold.png  # first room under the Docks
.\dist\granadad.exe --playthrough                          # creation to the ending, saved and reloaded midway
```

There were more: `--guise=...`, `--epilogue`, `--credits`, `--pause=settings`.

## Under the hood

The ward is a deterministic simulation, and the build doesn't take that on trust.

- **No floats in the sim.** Integers and fixed-point only. In the Godot game the player is a body
  Godot moves, in floats; what the sim gets is that spot snapped onto a square of the cell's walk map
  (and the light there), and everything it works out from that is integers. Floats are fine in the
  front end and never cross into sim state. The compile lines carry `-fwrapv`, `-ffp-contract=off` and no
  fast-math, and the build reads its own compile lines to check.
- **The twin-run gate.** The same workload runs twice in one process and the world hashes have to
  match. The Gull, the whole ward, the population at different hours, the radiant errands. Then it runs
  them again with the second run saved to disk and loaded back partway, midnight included, and it still
  has to land on the same hash. A separate two-year soak fails the build if the ward's economy can't
  feed itself.
- **Two toolchains, one world.** The `.exe`s come out of mingw-w64 and the tests run on Linux GCC. Both
  sides write a report of what they decoded from the shipped world files (a CRC over every decoded lane,
  histograms over about 2.7 million tiles), plus the world hash and a fixed 240-tick run.
  `verify-windows.ps1` compares the two byte for byte. A difference is a finding, never a flake.
- **Reproducible to the byte.** The base image is pinned by digest and every dependency by full commit
  SHA. Build paths and the PE timestamp are stripped. Two clean `--no-cache` builds came out
  byte-identical.
- **The GPU only draws.** There's no GPU code in `native/` at all now, and a test greps for readback
  calls, so rendering can never decide gameplay. Stealth reads the sim's own integer light field.
- **No `std::unordered_map`.** Its iteration order would quietly become a property of the standard
  library, which the twin-run gate can't see. The build greps all of `native/` for it and fails.

(The raylib renderer this paragraph describes is gone. Godot draws the game now.) The renderer was
raylib on OpenGL 3.3 with hand-written GLSL. The district is meshed by chunk from the
tile data and lit per pixel by the sim's own lamps, plus a sun and a moon off the clock, with a shadow
map, sky and water shaders, fog, bloom and a grade. The HUD and every page are a software overlay on
top, so the interface stays pixel-exact whatever the GPU does.

The constraints that aren't negotiable, and why, are in [`native/README.md`](native/README.md) and
[`docs/BASELINE-WORLD-HASH.md`](docs/BASELINE-WORLD-HASH.md).

## Project map

| Where | What |
|---|---|
| [`native/`](native/) | The sim, in C++20. The world-format reader, the simulation, the 3D scene description, audio, the twin-run gate, the workbench library, and the Godot extension. |
| [`godot/`](godot/README.md) | The front end, in Godot 4. |
| [`content/`](content/) | The authored canon. Raws, barks, notables, names, rumors, factions, skills, spells, jobs, quests, the Tiled sources and the baked worlds. Read-only. New files can be added, nothing existing gets edited. |
| [`docs/design/`](docs/design/) | Binding rulings ([`DECISIONS.md`](docs/design/DECISIONS.md)), the plan ([`OBLIVION-PLAN.md`](docs/design/OBLIVION-PLAN.md)), the setting bible, the controls, the combat feel bar. |
| [`docs/frames/`](docs/frames/) | Proof shots, one folder per feature, each with the command line that took it. |
| [`docs/WORKBENCH.md`](docs/WORKBENCH.md) | The workbench. One live world shown six ways at once, driven by mouse, command line, script or a shared folder. |
| `Lore/` | The novel. It always wins. |
| [`scripts/`](scripts/) | The gate and the Windows check. |
| [`docker/`](docker/) | The pinned build image. |
| [`sim-core/`](sim-core/), [`tools/`](tools/) | What's left of the Java build. The only `.trojsav` writer, the Tiled importer and the golden vectors the C++ is checked against. Plus the art pack pipeline in `tools/lot-pipeline/`. |
| [`ARCHITECTURE.md`](ARCHITECTURE.md) | The original design, with every claim marked BUILT, PARTIAL, NOT BUILT or SUPERSEDED. Trust the markings. |

## Status

Version 0.10.0, early and playable. One district, the bloodletter trail and a couple of smaller cases,
the ward's own errands, and nearly seven hundred people living their lives around you. Phases 1 to 15 of
[`docs/design/OBLIVION-PLAN.md`](docs/design/OBLIVION-PLAN.md) are merged. That's the real 3D renderer,
the pack, weapons and armour, shops, spells, Morrowind-style dialogue, the journal index, save and load,
and the whole loop: creation, the trail, the dungeon under the Docks, an ending, and the ward after it.

Still rough. Fetch errands are half done, the shop stock is placeholder until it gets ruled on, and most
of the look depends on art packs that can't live in a public repo.

What's coming. The next big update is in review.

## Credits

*Granadad: The Darkstreets* and *Lord of Trojia* are Eli's ([Liefwarrior](https://github.com/Liefwarrior)).
The codename is Flame of Mercolas. The engine's marketing name is the Mercolas Engine, which is a name
only. Nothing in the source tree is called that.

Built on [Godot](https://godotengine.org/), [SDL3](https://github.com/libsdl-org/SDL),
[miniz](https://github.com/richgel999/miniz), [nlohmann/json](https://github.com/nlohmann/json),
[doctest](https://github.com/doctest/doctest) and [stb](https://github.com/nothings/stb), the native
ones pinned to a commit. The old front end was built on [raylib](https://github.com/raysan5/raylib).

Sound effects in part by Little Robot Sound Factory ([www.littlerobotsoundfactory.com](https://www.littlerobotsoundfactory.com)),
from the "Fantasy Sound Effects Library", used under
[CC-BY 3.0](https://creativecommons.org/licenses/by/3.0/). Details and the list of changes are in
[`content/audio/little-robot/CREDITS.txt`](content/audio/little-robot/CREDITS.txt).

Art and sound from [Kenney](https://kenney.nl), all CC0. The input prompts, the 1-bit pack and the
light masks are in the repo, the big all-in-1 pack isn't. More art from Synty, Malbers Animations and
Artsystack under their asset-store licenses, and none of that is in the repo.

It owes its bones to Daggerfall, Morrowind and the 2006 *Oblivion*, and the feel of its fists to a
frame-by-frame study of Barony.

```text
    .                          .--.     *              |>               |>
              .       .       (    )                  _|_       |>     _|_
     |>             |>         '--'   v              /   \     _|_    /   \
     |              |                         .      |^ ^|    /   \   |^ ^|
   __|__          __|__   v                          |   |____|^ ^|___|   |
   \___/          \___/                              |   |^^^^|   |^^^|   |
  ___|___        ___|___                   __..--''__|___|____|___|_______|__
  \_____/        \_____/           __..--''   /\                  /       \
     |  \           |   \                    /  \        /\      /_________\
     |   \          |    \                  /____\      /  \     |  ____   |
     |    \         |     \______       _   | [] |     /____\    | |GULL| []|
 ____|_____\________|______\_____/     [*]  |    |     | [] |    |          |
 \   o    o    o    o    o       /      |   | [] |     |    |    | []    [] |
  \_____________________________/    ___|___|____|_____|____|____|__________|
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~  |__|__|__|__|__|__|__|__|__|__|__|__|__|__
  ~~    ~~~~     ~~~    ~~~~  .~~~~.  ~~~    ~~~~     ~~    ~~~~    ~~~
     ~~~     ~~~    ~~~~    ~~~     ~~~~   ~~~    ~~~~   ~~~~    ~~~
```
