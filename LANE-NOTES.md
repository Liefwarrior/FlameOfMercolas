# Lane F -- front door and saves: open questions

Things nobody had ruled on. I picked the most canon-faithful option and kept going; each one is a
one-line change if the call goes the other way.

1. **The title's epigraph.** "OUTSIDE THE INNER WALLS WAS WHERE THE TRUE CHARACTER OF THE CITY WAS."
   -- Lord of Trojia, line 2328. Picked because the whole game lives outside the inner walls. Keep it,
   swap it, or drop the line?
2. **The calling in the save browser.** CreationResult carries the sheet, not the calling's name, so
   the client finds the calling whose three Primary skills the sheet designates (callings.json order).
   A companion shows their epithet (Devin "THE WIELDER'S SECOND", Hesk "GABRI'S APPRENTICE"), a
   hand-built sheet shows "OWN PATH". If Lane C adds the calling id to CreationResult, swap
   `calling_word_for` in main.cpp for it.
3. **Three manual slots kept.** The browser sorts and deletes, but SAVE still offers slots 1-3 plus the
   two autosaves. No ruling on unlimited saves; unlimited would need a new file naming scheme.
4. **Delete keys.** BACKSPACE on the keyboard, X (PadWest) on the pad, pressed twice -- the row turns
   into the question first. Any move takes it back.
5. **Pause row renamed SETTINGS -> OPTIONS** so the row names the page it opens. The keys reference
   stays on CONTROLS.
6. **Difficulty numbers.** Taken: half at -100, double at +100. Dealt: x1.5 at -100, x0.75 at +100.
   The enemy's wind-up (the tell before a blow): x1.5 long at -100, x0.75 at +100. Integer Q8,
   identity at 0, linear between. The pause menu's OPTIONS is the same page as the title's, so the
   dial is on both. A NEW game starts on the last dial set on this machine (controls file,
   `set difficulty N`); a loaded save keeps its own.
7. **Window mode.** WINDOWED / FULL SCREEN (borderless). No resolution list -- raylib's borderless
   toggle is the only mode switch that is safe mid-run on every driver we've seen.
