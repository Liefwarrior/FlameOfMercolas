# lane/p15p-layout -- notes and open questions

The text-and-label pass off the round-4 director (V1-V3, V9, V12, V16, V19).
Things I decided without a ruling, so you can overrule them:

- **The map footer always says its words now.** UI-EA's law of earned text had
  the map's nav band at bare keycaps (`+ -`, `< >`, `L`, `M`) until the tutor
  tier raised the verbs. The director called that a cipher, so the words stay
  up. Only the map page changed -- every other band was already worded. Want
  the law back on the map? It's one call in `map_view.cpp`.
- **The notes and the map keep the tight grid at 720p.** Every other page got a
  unit of leading over each row. The sheet's skills column needs 26 rows and at
  720p the leading would cost it STREETWISE and THE FLAME, so the notes (and
  the map, which shares their bounds) stay tight there. 1080p is leaded.
- **Street barks stop at the door.** Inside a building's footprint the street
  passers-by aren't heard, and a passer-by needs a sight line to be heard at
  all. Taproom talk (the overheard channel) is untouched.
- **The entry line is said at the bars only.** "THE BARS ARE SAWN THROUGH" is
  about the way in, so a boot that lands in another room of the Outfall (a
  save, a shot) doesn't say it there. The ember hand-over is untouched.
- **A plain wall gets no prompt.** The building is named by its sign already;
  `E - LOOK` only shows up over something with a line to give.
- **Street names sit under the eye line.** A way sign's label hangs a little
  below the horizon so it lands on the street or the water it names, never the
  sky. Door signs stay where they hang.

Then the round-4 player's list came in on the same lane:

- **Pages hide the street's rows.** The case line, the rival, the guild and
  the objective wait under the map and the notes, so CASE 0/1 never lands on
  a page's footer again.
- **A page's note sits above its rule.** "THE COMPASS HOLDS ..." gets its own
  row under the panes, and the foot's rule moved down to make room. No body
  row was spent.
- **The quiz and YOUR PAST show their answers whole.** The stubs law
  ("NO ONE. THE..") is gone: the answers wrap as blocks in the list, and the
  pane still prints the picked one over what it costs. Want stubs back? It's
  `answerStub` and two `Blocks` in `creation.cpp`.
- **Creation is one frame now.** It fills the window on every step instead of
  sizing to each step's content, so nothing jumps between NAME and REVIEW. A
  list may widen its half until no label is cut.
- **A stage direction has no mouth.** A line in brackets -- "(a small shape,
  gone before you look)" -- goes up as narration, no name on it.
- **The save browser shows your clock.** Times are moved onto the local zone
  when they're drawn. The file still keeps UTC and the sim never sees either.
- **The VIDEO tab grew four rows:** WINDOW SIZE (as opened, or 720p up to
  1440p, windowed only), BRIGHTNESS (0-10, 5 is the ward as lit; a gamma on
  the 3D picture, never the HUD), SUBTITLES (the street's lines on or off --
  the game's own news stays up) and SUBTITLE SIZE (small or large). All in the
  controls file, none in a save.
- **The 720p HEARING page and anything at 320x180 stay tight.** Leading is
  dropped wherever it would cost a page its rows.
- **Question: the word diet on the quiz and YOUR PAST.** Whole answers in the
  list cost words the stubs saved: the quiz's worst page is 135 words (the
  diet asked for 90, the census was 148) and the past's is 98 (asked 80,
  census 123). I took the duplicate answer out of the pane to pay some of it
  back. The ceilings now sit on the counts (135 and 98): the words added are
  the player's own answers, not chrome, so any new chrome still trips them.
  Say if the diet wins instead.

Round two on the lane:

- **TEXT SIZE (VIDEO tab): NORMAL or LARGE.** LARGE sets every page one whole
  pixel step up -- the notes, talk, trade, a chest, options, creation, the
  ward and local maps' names, the front pages. 720p reads at 1080p's letters.
  It never goes past the page the game composes at 320x180. At LARGE nothing
  is cut or drawn on anything else at 720p or 1080p: a page that runs long
  turns over (MORE), a list scrolls, a sentence wraps. The sheet goes a column
  a page (THE BODY, SKILLS, STANDING on the sub-tabs), the talk band rises to
  hold a whole page of topics, the trade's deal line turns over onto a third
  detail row, and the save list puts each save's facts on a second line under
  its name. A test drives every page at both sizes and audits each word drawn.
- **Question: the two ledgers at 720p LARGE.** Trade and a chest need 64
  columns for two lists side by side. At 720p the large letters leave 60 even
  with the margins given up, so those two pages stay at the window's letters
  there (1080p goes large). The other way is one ledger at a time with TAB
  between them. Say if you want that.
- **The quick ring hides the street's names** as it opens (c13), and they
  come back as it closes. The crosshair's name and E - TAKE don't print over
  a trade or a chest any more.
- **The options page is 0.7 ms of HUD now (was 3.4-3.8), min 140 fps.** It
  wasn't the text: the page is painted once and kept. The cost was clearing
  and laying a full 1080p layer over the frame every frame. Held still, the
  page owns the overlay and copies itself in one pass, and the depth buffer
  isn't cleared when nothing wrote it.
