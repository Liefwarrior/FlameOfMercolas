# godot/ -- the new front end

Granadad is moving off the hand-built renderer and onto Godot 4. The sim stays C++ and gets
wired in underneath. This folder is the Godot project.

The world gets built here first, for looks. Then the sim comes in underneath and runs on
whatever ground the cell ended up with -- not the other way round.

## Run it

Godot 4.8. Point it at this folder:

    godot --path godot -- --scene=res://licensed/scenes/tarwalk_gull.json  walk the first real cell
    godot --path godot                                                     walk Synty's Knights town
    godot --path godot -- --mood=noon                                      noon | gold | dusk | cave
    godot --path godot -- --look=toon                                      banded light

WASD, mouse, Shift to run, Space to jump, F11 fullscreen, Esc lets go of the mouse (Esc again quits).

## Cells

A cell is one Morrowind-style chunk of Granadad. It's a Python file in `cells/` that places kit
pieces by name -- so the file in git is only names and numbers, no art.

    python godot/cells/tarwalk_gull.py        writes godot/licensed/scenes/tarwalk_gull.json

`tools/cellkit.py` is what a cell is written with: `put` a piece, `box` and `ramp` for ground,
`lamp`, `smoke`, `camera`, and `place` for the named spots the sim will be told about (doors,
gates, pier heads, where you come ashore).

Before the first cell, once per machine:

    python godot/tools/kit_index.py <Unity>/Assets/Synty godot/licensed/kit/index.json --stage godot/licensed/synty "^SM_"
    godot --headless --path godot --import
    godot --headless --path godot --script res://tools/kit_catalog.gd

That indexes every prefab in the packs, copies the models in, and measures them. When you don't
know what a piece looks like, `tools/kit_sheet.py` lays a pile of them out with labels.

First cell is `tarwalk_gull`: the Tarwalk at the foot of Saltgate Rise -- the Gilded Gull and its
plaza, the Weighhouse and the crane, the Rise up through Ropewynd to the Inner Wall gate.

## People

People are Synty's rigged characters, standing in a cell and moving on clips made for a different
rig. Once per machine, after the kit steps above:

    python godot/tools/kit_people.py <Unity>/Assets/Synty godot/licensed/kit/people.json --stage godot/licensed/synty --clips "<Unity>/Assets/Malbers Animations" godot/licensed/anims
    godot --headless --path godot --import
    godot --headless --path godot --script res://tools/clip_bake.gd

The first line indexes every character prefab (which bodies are switched on, what they wear) and
copies the rigs, their textures and the motion clips in. The last one retargets the clips onto
each Synty rig and writes one clip library per rig into `licensed/anims/baked/`. The clips were
made on a rig that rests with its arms down and Synty's rests with them out, so the baker carries
each limb over by where it points, not by raw joint angles.

In a cell it's one line a head:

    c.person("SM_Chr_Soldier_01_Black", x, y, z, face=(x2, z2), clip="stand", name="Sergeant Vess")

`name` is for the sim's book -- nothing draws it. Clips: idle, idle_look, idle_yawn, stand, walk,
jog, sprint, sit, reach, shake_hands, pick_up, spear_guard. The loader drops everybody onto
whatever is really under their feet, so `y` only has to be close.

`tools/people_sheet.py <sheet name> <name regex>...` lines a pile of them up with labels when you
need to pick by eye. `tools/rig_probe.gd` prints a rig's bones, rest pose and clip tracks.

## Checking a cell without playing it

    godot --path godot -- --scene=... --spawn=saltgate.foot --drive=ropewynd.crossing,saltgate.gate

`--drive` walks the player from place to place and prints when it gets there, then the frame rate
over the walk (average, 1% low, frames under 60). `--spawn` starts you at any named place.

## Getting one of Synty's own scenes in

The art is licensed. It lives in `godot/licensed/` and never goes in git.

    python godot/tools/unity_scene_to_json.py <Unity>/Assets/Synty <scene.unity> godot/licensed/scenes/<name>.json --stage godot/licensed/synty
    godot --headless --path godot --import

The first line flattens the Unity scene into a placement list and copies only the models and
textures that scene uses. The second lets Godot import them.

## Shots

    godot --path godot -- --shots=C:/some/dir             one PNG per camera in the scene, then quits
    godot --path godot -- --shots=C:/some/dir --eye=x,y,z,yaw,pitch

## Where it's at

Newest first. Keep this short -- it's so anybody picking the branch up cold knows where to start.

- The Tarwalk cell is walkable and has 22 people standing in it on idle clips: the watch, Venn at
  the Gull, Crell at the Weighhouse, stallholders, dockhands. Nobody walks yet and nobody talks.
- NEXT, in this order: talk to people (look, prompt, a dialogue panel, the opening rewritten),
  the casebook and a marker for the lead; doors and the first interiors; the Mission cell, where
  the case starts; then the sim underneath (walk grid baked off the cell, the C++ sim as a
  GDExtension) so people keep their own hours.
- Known rough: Realms and dwarf characters are missing hair, hoods and beards (those are loose
  meshes hung off bones in Unity, the indexer doesn't carry them yet). The hero kit wears one
  ready-made colour atlas instead of the pack's recolour shader. Two idle clips (scratch, kick)
  don't bake because their files import as a skeleton, not a node tree.
- Not decided: the sim baselines for a Godot-authored map (they only move on a yes).

