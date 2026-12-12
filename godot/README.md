# godot/ -- the new front end

Granadad is moving off the hand-built renderer and onto Godot 4. The sim stays C++ and gets
wired in underneath. This folder is the Godot project.

Right now it's the look test: Synty's own demo scenes, read straight out of the Unity project
and rebuilt here, so the same art can be judged in a real engine.

## Run it

Godot 4.8. Point it at this folder:

    godot --path godot                                                     walk the Knights town
    godot --path godot -- --mood=noon                                      noon | gold | dusk | cave
    godot --path godot -- --look=toon                                      banded light
    godot --path godot -- --scene=res://licensed/scenes/dungeon_01.json --mood=cave

WASD, mouse, Shift to run, Space to jump, F11 fullscreen, Esc lets go of the mouse (Esc again quits).

## Getting a scene in

The art is licensed. It lives in `godot/licensed/` and never goes in git.

    python godot/tools/unity_scene_to_json.py <Unity>/Assets/Synty <scene.unity> godot/licensed/scenes/<name>.json --stage godot/licensed/synty
    godot --headless --path godot --import

The first line flattens the Unity scene into a placement list and copies only the models and
textures that scene uses. The second lets Godot import them.

## Shots

    godot --path godot -- --shots=C:/some/dir             one PNG per camera in the scene, then quits
    godot --path godot -- --shots=C:/some/dir --eye=x,y,z,yaw,pitch
