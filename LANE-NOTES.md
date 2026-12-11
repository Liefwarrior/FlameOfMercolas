# Lane J (the notes) -- open questions for the owner

Things the rulings didn't settle. I took the most canon-faithful option for each and wrote it down here so you can overturn it in one line.

1. **Condition %.** The sim keeps no wear on anything yet. R7 says the weapon plate shows wear, so it's coming, but it isn't in the tree. The PACK's COND column reads 100% for anything you can wear or hold and stays blank for things you can't (a loaf doesn't wear out). It's one function, `conditionPercent()` in `session_notes.cpp`, so the day wear lands the column reads it and nothing else changes. Want the column hidden until then instead?

2. **Major and minor skills.** Creation designates Primary / Major / Minor, but the tiers aren't kept past the sheet it writes, and a save carries levels, not tiers. So the SHEET reads them back the way a stranger would: your six best skills are MAJOR, the rest you've worked at are MINOR. On a fresh character that's exactly the designation (Primary starts at 30, Major at 15, Minor at 5). Later it drifts toward "what you've become good at". If you want the designation fixed for life, it's a small new optional save section (`SKTR`) and a seam at boot. Say the word.

3. **Tab.** Tab opens the notes from the world as a raw key, and J (the Menu binding) still does too. I didn't move the Menu binding back to Tab, because the controls migration deliberately moved it Tab -> J and old settings files lean on that. Should the default go back to Tab?

4. **E inside the notes.** Your ruling says Q/E flip the tabs, so E does that while the notes are up, even though E is USE everywhere else. ENTER (and A on a pad) is the confirm in the notes.

5. **The word for active effects.** The GRIMOIRE's fifth sub-tab is HOLDING NOW, from MAGIC-CANON's own "a hold" (the time-shape the forge calls a hold). ACTIVE reads like a UI word. Happy to swap.

6. **Letters.** The Letters tile retired with the others, so letters live under CASEBOOK as its third sub-tab, in the parchment ink they've always been read in.

7. **The opening page.** A new game still opens on the casebook, now as the CASEBOOK tab. The world isn't held still under that one, because walking is what puts it down (the tutorial beat). Every other time the notes are up, the world waits.

8. **START over the notes.** The pause menu can open over the notes. Under the pause menu the docks keep running, same as ever. Should START close the notes first?

9. **TAB on the map.** The ward map's foot still prints TAB for its views (Lane M's file, I didn't touch it). Inside the notes Tab closes them, per your ruling, so on the MAP tab the views live on the digits 1-4 and LT/RT. Lane M should probably drop TAB from that foot, or you tell me Tab should page the map's views while the map tab is up.

10. **The world under the page.** Every notes tab is drawn on an opaque ground now and the 3D world isn't drawn under it at all (it was costing ~13 ms a frame for pixels nobody could see). The only visible change is the few pixels of margin round the frame, which are page-black instead of a sliver of street.
