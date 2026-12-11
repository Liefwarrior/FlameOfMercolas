# Character creation -- MAKE YOUR OWN, and the quick starts fixed up

Lane C. Creation is three doors now: MAKE YOUR OWN, HESK and DEVIN. MAKE YOUR
OWN walks five steps under a bar you can go back and forth on (Q/E, PAGE
UP/DOWN, LB/RB, or click a tab): NAME, HOMELAND, OMEN, CALLING, REVIEW.

Every frame here is a real drive of the game, through `--creation=<step>`. I ran
each one on the hidden desktop like this (only the step and the size change):

```
$env:GRANADAD_CONTENT_DIR = 'C:\repositories\fom-p15p-create\content'
pwsh -NoProfile -File C:\repositories\fom-s1\scripts\run-hidden.ps1 `
  -Exe C:\repositories\fom-p15p-create\build-create-win\bin\granadad.exe `
  -Arguments:'--creation=<step> --width=1280 --height=720 --screenshot=<file>.png' -Log <file>.log
```

`-1080` frames use `--width=1920 --height=1080`. The hidden desktop runs at
200% scale, so the PNG comes out at twice the window size. The page is drawn at
window size and pixel-doubled on the way out, so halving it with
nearest-neighbour gives back the exact frame. Every file here is that, at the
window's own size.

## HESK, before and after

The director's round 3 called the HESK sheet a debug terminal. Here's what it
was and what it is now:

- `hesk-before-720.png`, `hesk-before-1080.png` -- the director's frames off
  5baa1a0d (`--creation=hesk`). Empty band, a ROOM 16 row, a dotted noise
  field, bare keycaps in the footer, the lit row sitting on the row under it,
  and at 1080 a thin strip with black all round.
- `hesk-720.png`, `hesk-1080.png` -- now. The band has Hesk's own line, the
  pane has his past (the bio from `hesk.json`, the owner's words) and him
  standing there in his priest's look. The footer says what every key does, and
  SPEND is gone because a fixed sheet doesn't spend. The lit row stops at the
  glyph, so it never touches the next one. The page takes 90% of the window
  both ways at every size.
- `devin-720.png`, `devin-1080.png` -- same fixes. DEVIN's file has no look,
  so there's no figure. That's honest, not a bug.

## The steps

| Frame | Step | What it shows |
|---|---|---|
| `origin-720/1080` | `origin` | the three doors, the band line, your figure on MAKE YOUR OWN |
| `name-720/1080` | `name` | NAME and LOOK, typing, the figure in the picked look |
| `osk-720` | `osk` | the pad's on-screen keyboard on the NAME step |
| `input-pad-720` | `input-pad` | the NAME step with the pad's feet (LB RB STEP) |
| `homeland-720/1080` | `homeland` | the four peoples, Rema hovered, Mercia taken |
| `omen-720/1080` | `omen` | the three omens and their gifts |
| `calling-720` | `calling` | the nine trades plus ANSWER FOR YOURSELF and MAKE YOUR OWN |
| `calling-own-1080` | `calling-own` | the roster with MAKE YOUR OWN hovered |
| `custom-720` | `custom` | the custom calling, empty: PICK A REGISTER |
| `custom-mid-720/1080` | `custom-mid` | half built, the header saying FAVOUR ONE MORE ATTRIBUTE |
| `custom-take-720` | `custom-take` | six majors in, TAKE IT telling you NAME 1 MORE MAJOR |
| `quiz-720` | `quiz` | ANSWER FOR YOURSELF, mid-quiz |
| `verdict-1080` | `verdict` | the quiz's verdict |
| `background-720` | `background` | YOUR PAST, the optional twelve, off REVIEW |
| `review-missing-720` | `review-missing` | REVIEW with holes. BEGIN takes you to the first one |
| `review-720/1080` | `review` | REVIEW, whole, with homeland trait and omen gift spelled out |
| `review-own-1080` | `review-own` | REVIEW with a custom calling |

## Frame rate

`--creation-hold=10` holds a step on screen for 10 seconds after a 1-second
warm-up, vsync off, and prints the frame times. Add `--creation-hold-churn` and
it rebuilds, redraws and re-uploads the page every single frame, which is the
held-arrow-key worst case. (The lane's longer table was in a root notes file that has since been folded away; the short version below is what was kept.)

```
granadad.exe --creation=hesk --creation-hold=10 --width=1920 --height=1080
granadad.exe --creation=hesk --creation-hold=10 --width=1920 --height=1080 --creation-hold-churn
```

Short version at 1920x1080: a settled page averages 1,200-1,900 fps and costs
nothing to draw, because it doesn't redraw. Churning every frame it averages
155-185 fps, with the page draw at about 4 ms average and 18 ms at its worst.
It was 48 ms before. The full-screen ground fill was doing a float lerp on
every pixel, and now it reuses the answer for runs of the same pixel.
