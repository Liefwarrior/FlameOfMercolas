# Talk and trade -- the frames

Every frame is `build-talk-win\bin\granadad.exe` (lane/p15p-talk) on the Windows box with
the real GPU, driven by the game's own scripted lines -- nothing staged, nothing painted on.
1920x1080, the HUD drawn at full size (`--scale=1`), the 3D world under it. Run hidden with
`GRANADAD_CONTENT_DIR` pointed at this tree's `content`.

## The frames

| frame | command | what it shows |
|---|---|---|
| `talk-conversation.png` | `granadad.exe --shop=talk --width=1920 --height=1080 --scale=1 --screenshot=talk-conversation.png` | Brann at the chandlery. Name, the attitude word and bar (52), the last two things he said, the topic list with THE VANISHED CLERK dimmed because you've asked it, and the service row -- WARES picked, ESC SAY NO MORE on the right. No persuasion wheel, on purpose. |
| `barter-haggle.png` | `granadad.exe --shop=slide --width=1920 --height=1080 --scale=1 --screenshot=barter-haggle.png` | The barter page mid-haggle. Brann's shelf against your pack, YOU 40C against BRANN HAS 12C, the HAGGLE slider at 40% with his reach post at 43% (Neutral plus the Streetwise gap -- no dice), every price on the shelf shown AT THE SLIDER (green = under his asking), and the visit's running total. |
| `barter-oversell.png` | `granadad.exe --shop=oversell --width=1920 --height=1080 --scale=1 --screenshot=barter-oversell.png` | Selling the lantern to Fenner when he's only got 2C. SELL SHORT? -- he pays what he has, and not a copper more. ENTER sells, ESC keeps it. (The drive takes coin out of Fenner's till first so the box has a reason to come up.) |
| `container-corpse.png` | `granadad.exe --kit=search --width=1920 --height=1080 --scale=1 --screenshot=container-corpse.png` | Ox Gullbane's body in the Gull. ON THE BODY against YOUR PACK, what-kind tabs, drams and worth, your load as a bar and a number, and TAKE ALL. A stack asks TAKE HOW MANY? first. |
| `container-owned.png` | `granadad.exe --burgle=open --width=1920 --height=1080 --scale=1 --screenshot=container-owned.png` | A lodger's strongbox upstairs, picked open. Red frame, red THEIRS side, and the line that tells you what this is: burglary, a crime if you're seen. The box gives up everything at once, so the verb is EMPTY IT. |
| `talk-wenn-before.png` | `granadad.exe --playthrough=<dir>` on the 5baa1a0d build (`02-talk.png`) | The critic's catch: the top band stopped short of the right edge for a clock that isn't there, and Wenn's line caught mid-reveal read "MIND THE GULL MESS ON..." |
| `talk-wenn-after.png` | `granadad.exe --playthrough=<dir>` on this branch (`02-talk.png`) | Same beat, same frame. The band runs the full width (the clock and purse stand down while somebody's talking), and the part of the line still arriving is already there, faint -- the reveal brightens a sentence, it never cuts one. |

## 60 fps

Measured with `--bench-frames=600 --bench-hud` added to each command above: 600 redraws of
the whole frame, and the HUD plus whatever page is open timed on its own (that's the CPU
side, the part these pages own). 1920x1080, full-size HUD, so the worst case.

| screen | where | HUD + page, avg | worst | fps (avg / min) |
|---|---|---|---|---|
| nothing open (`--smoke=0`) | the Tarwalk at 20:00 | 1.83 ms | 3.91 ms | 546 / 256 |
| conversation | the docks, 298 bodies about | 2.30 ms | 4.84 ms | 435 / 207 |
| barter, mid-haggle | the docks | 3.89 ms | 9.20 ms | 257 / 109 |
| barter, sell-short box | the docks | 6.78 ms | 10.73 ms | 148 / 93 |
| the body | the Gull's taproom | 3.38 ms | 5.20 ms | 296 / 192 |
| the strongbox | the Gull's rooms | 4.80 ms | 11.11 ms | 208 / 90 |

First pass was way off -- the barter page cost 32 ms a frame and the conversation 15. Two
fixes, both the same bytes on screen: `fillRect` remembers the last pixel it blended (a page's
ground is one colour end to end on the cleared overlay, so it was doing the same float divide
two million times), and the font lookup is a table instead of a walk of the whole font per
letter. That took every page here from 15-32 ms to 2-7.

The whole frame is another story: the 3D street on this box's Intel graphics runs 5-10 fps at
1920x1080 with nothing of mine open (8.4 fps on the bare street), so the 60 isn't there yet and
it isn't the pages holding it back. Other lanes were running the GPU at the same time too.

## Keys

Conversation: digits or up/down and ENTER pick a topic, the service buttons take a click
(or walk the cursor onto them), ESC says no more. Barter: TAB swaps BUY and SELL, LEFT/RIGHT
move the slider (D-pad on a pad), `< >` change what kind, ENTER deals. Container: ENTER takes
one (or asks how many), T takes all, TAB swaps sides, `< >` what kind, ESC done. Mouse works
on everything: rows, tabs, the slider, the buttons, the boxes.
