# Phase 11 frames -- simple spells

Before is `main` at `dedbaf5a` (phase 10, no spells). After is `phase/11-simple-spells` at `ac15cdec`. The docs commit on top of it touches no `native/` or `content/` files, so the exe is the same. All 1280x720, shot on Windows through the hidden-desktop launcher.

Every shot is

    $env:GRANADAD_CONTENT_DIR = '<tree>\content'
    <tree>\dist\granadad.exe <flags> --screenshot=<name>.png

## Standard captures (OBLIVION-PLAN section 9)

All seven pairs match byte for byte. That's what you want from them and it's also all it proves: with nobody casting, the spell code changes nothing about the street, the Gull or the piers. It says nothing about how the spells look. The spell shots below do that.

| name | flags |
| --- | --- |
| `before/morning.png` / `after/morning.png` | `--smoke=0 --hold --time=8` |
| `before/dusk.png` / `after/dusk.png` | `--smoke=0 --hold --time=19` |
| `before/night.png` / `after/night.png` | `--smoke=0 --hold --time=22` |
| `before/gull.png` / `after/gull.png` | `--threshold=gull --time=20` |
| `before/piers.png` / `after/piers.png` | `--threshold=piers --time=9` |
| `before/look-up.png` / `after/look-up.png` | `--smoke=0 --hold --time=8 --pitch=45` |
| `before/look-down.png` / `after/look-down.png` | `--smoke=0 --hold --time=8 --pitch=-45` |

## Spell captures

`--spell=<name>` sets the scene up by hand (it teaches the spell, sets the skill, hurts the player for the heal, binds the slot, places the target) and then casts through the real `Session` verbs and checks the sim moved before it takes the shot. So the setup is staged and the cast is real.

| name | flags | what you can actually see |
| --- | --- | --- |
| `light-before.png` | `--spell=light-before` | Dark Tarwalk corner at 22:00 before the cast. |
| `light.png` | `--spell=light` | Same spot after Lantern Wisp. Biggest change of the set: the wall, crate and cobbles are lit. The pool reads pale and washed out, not warm, and the wisp is a plain pale diamond with no real glow around it. |
| `heal.png` | `--spell=heal` | Knit the Skin on a sunlit street. Gold diamonds float around you and the strip shows the cost and cooldown. This is the weakest shot: the diamonds hang in the air and the HP going from 80 to 81 can't be seen. |
| `bolt.png` | `--spell=bolt` | Spark Bolt loosed at a wastrel in the Quayside plaza. No bolt in flight is visible. What shows is the wastrel lit amber where it landed. |
| `calm.png` | `--spell=calm` | Still the Blood on a sailor at the Long Piers, with the "stands down -- calmed" line. Three cyan crystals hang over the target, partly behind the wolf-helm figure in front. The "MERLE'S BOATS" label sits on top of "E - LOOK". |
| `frenzy.png` | `--spell=frenzy` | Stir the Bile on a bystander, with the "snarls -- frenzied" line. Clearest of the set: three red crystals right over the target. |

## Still owed

The heal and bolt shots need a better angle, and the calm one needs the target in the clear. That's a change to the `--spell` staging, so it wants its own pass and gate, not a quiet README edit.
