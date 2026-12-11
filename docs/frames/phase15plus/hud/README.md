# HUD frames -- phase 15+

The HUD should feel like Oblivion's: quiet, readable, tucked into the corners. Two bars, a
plate for the hand, rings for what's held, a compass that turns, a reticle that only talks
when it has something to name, and a ring of quick slots you hold open.

Every frame is 1280x720, shot on the hidden desktop with the content dir pointed at this
tree. Each line below is the exact command:

    granadad.exe <flags> --width=1280 --height=720 --scale=1 --screenshot=docs/frames/phase15plus/hud/<name>.png

## The six things

| frame | flags | what to look at |
|---|---|---|
| calm-street.png | `--smoke=0 --hold --time=19` | Nothing's happening, so the bars and the plate have faded out. The reticle's quiet too. |
| fight-trail.png | `--kit=dr` | Ox's blow just landed: the pale trail on the health bar is what he took, draining after a beat. FISTS UP is the plate now (gold name, UP), not a row in the band. |
| effect.png | `--flame --held=set_the_shoulders,steady_the_hand` | Two holds as rings, top right, draining clockwise. The plate carries the readied link (STEADY THE HAND). |
| effect-names.png | `--flame --held=set_the_shoulders,steady_the_hand --wait` | Any pause-stack card names the rings -- that's the tooltip, since there's no pointer. |
| compass.png | `--trail=weighhouse --follow-end=street --time=9` | The turning tape. Filled ticks are places you've stood in, hollow ones you've only heard of, amber is the one you're following. No quest markers. |
| aim-item.png | `--kit=take` | ROPE, its weight, E - TAKE. |
| aim-owned.png | `--kit=theirs` | Somebody else's lantern: the name and the verb go red. |
| aim-lock.png | `--spawn=149,68,20 --yaw=270 --pitch=-55 --time=14` | The strongbox: room, STOUT LOCK in words, E - PICK THE LOCK in red. There are no locked doors in the ward, so the box stands in for one. |
| aim-npc.png | `--spawn=153,64,19 --yaw=240 --time=8` | Jessa in front of the reticle: her mark (the dash is neutral), name, trade, E - TALK. |
| wheel.png | `--flame --quickbar --radial=3` | Q held: the ten quick slots in a ring, the world dimmed, slot 3 leaned toward and named big in the middle. A long name wraps in its cell instead of getting cut. |

## The round-3 director notes, fixed on the same scenes

The before frames are the director's own, in `fom-p15-notes/critic-r3-director/`.

| frame | flags | was | now |
|---|---|---|---|
| r3-std-taproom.png | `--threshold=gull --time=20` | HEMP CAT / E - TALK over the bottles, the reticle on the E | Silent. She's off to the side, so the reticle doesn't name her. |
| r3-std-street-08.png | `--smoke=0 --hold --time=8` | PETRA BARNACRE SERF / E - TALK with Petra off at the left | Silent, same reason. Her line runs whole along the bottom. |
| r3-dng-escape-skin.png | `--dungeon=escape-skin` | E - LOWER HANDS over a skin, FISTS UP butting the voice plate | No subjectless prompt. FISTS UP lives in the plate. |
| r3-dng-entry.png | `--dungeon=entry` | A lantern poking into the compass, the prompt bare over the hand | The tape's solid, so the lantern's behind it. The prompt has its own plate now. |
| r3-fight-block.png | `--block=1 --settle-steps=20` | GUARD UP sitting on the voice plate | Every row keeps clear air off the next one (the band's layout pass). |
| r3-talk-street.png | `--smoke=0 --hold --time=8 --talk` | MORNING. MIND THE GULL MESS ON... | The reveal never cuts. The whole line's there in a ghost ink and the words light up as they land. |
| r3-sign-and-compass.png | `--spawn=154,64,19 --yaw=235 --time=8` | (new catch) THE GILDED GULL's sign laid over the bearing label | Signs step around the compass block now, same as they step around the prompt. |

## 60 fps

1920x1080, 600 frames held still, `--bench-frames=600 --bench-hud`, HUD on vs `--nohud`, on
the laptop's RTX 5090 (the exe now asks the driver for the fast GPU -- before that Windows put
it on the Intel chip at 8.8 fps):

| scene | flags | HUD on: min / avg fps, HUD draw | HUD off: min / avg fps, overlay clear |
|---|---|---|---|
| street, crowd | `--smoke=0 --hold --time=19` | 8.2 / 19.3, 1.79 ms | 8.3 / 18.9, 1.28 ms |
| taproom | `--threshold=gull --time=20` | 1.8 / 14.2, 1.72 ms | 5.7 / 13.3, 1.21 ms |
| dungeon | `--dungeon=entry` | 128.3 / 172.8, 1.46 ms | 111.2 / 186.6, 0.91 ms |

So the HUD costs about half a millisecond a frame over an empty overlay (the empty-pixel fast
path in the framebuffer took it down from 2-3 ms). The street and the Gull miss 60 with the
HUD off too -- that's the 3D scene, and it isn't the HUD's to fix. The min column swings
run to run because other builds were sharing the machine; the averages and the draw times are
the numbers to trust.
