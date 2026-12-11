# Lane H (the HUD) -- notes and open questions

Phase 15+ UI rework, branch `lane/p15p-hud`. Everything below is a call I made where no ruling
covered it. I picked the most canon-faithful option and built that; each one is a question for
the owner.

## Questions for the owner

1. **Weapon wear doesn't exist in the sim.** R7(a) says the weapon plate shows wear, but no
   item carries wear or condition: `ItemDef` has no such field, and OBLIVION-PLAN 8.3 names
   per-part wear as a v2 ceiling. I built the plate's wear bar (`HudState::weaponWear`, 0..100,
   drawn as a slim bar under the name), but Session feeds it -1, so it never draws. Inventing
   hashed wear state would move the twin baselines and touch sim files this lane doesn't own.
   Should wear land as its own sim lane?

2. **Lock tiers in words.** The reticle names a lock's tier off its wards (`sim::Lock::wards`,
   the one field `pickStrain` reads): 0 PLAIN LOCK, 1 WARDED LOCK, 2 STOUT LOCK,
   3 MASTER'S LOCK (`lockTierName`, `lockpick.hpp`). "Wards" is the sim's own word. The
   register comes from lockpick.hpp's "A captain's strongbox is not a cellar hasp". Are these
   the words, or would you rather have HASP / BOX / STRONGBOX?

3. **There are no locked doors in the ward.** Doors are open gaps, and the only locks are the
   Gilded Gull's guest strongboxes (`Tavern::strongboxLock`). The "locked door with its tier"
   frame is a strongbox instead: rooms 1-2 read STOUT LOCK, the rest WARDED LOCK. When a lane
   adds locked doors, `lockTierName` is ready for them.

4. **The quick wheel shows all 10 slots, not 8.** R9(b) keeps the bar and makes the wheel a
   view of the same slots, so all ten are on it. Hold Q or D-pad down (both were unbound in the
   world). The mouse or the right stick leans toward a slot, and letting go takes it up through
   `selectQuickSlot`, the number row's own path. The new action is `QuickRadial`
   ("quick_ring" in the settings file, appended after Screenshot). I didn't reuse the retired
   `quick_wheel` name.

5. **The wheel doesn't pause the world.** It dims it and stops the mouse turning the head, but
   the ward keeps moving, like Oblivion's favourites wheel in real time. Should it slow time or
   pause instead?

6. **Vitals auto-fade option.** It's on by default. `SessionConfig::hudAutoFade` and
   `--hud-fade=off` pin the bars up. Lane F: please add an OPTIONS row ("HEALTH AND WIND BARS:
   FADE WHEN CALM / ALWAYS SHOWN") bound to `hudAutoFade`. I didn't touch the options page. It
   isn't saved yet either: a new optional tagged section, if it should persist.

7. **An effect's length isn't stored.** The sim keeps only the step a hold lapses on
   (`ActiveHold::expiresAt`). The ring's whole is the most seconds the hold has ever had left,
   which is its length from the step it was laid, and its new length if a recast refreshes it.
   That's exact in play. If you want it exact across a load, the hold needs a `laidAt` field
   (a sim change).

8. **The readied link moved off the top right.** The CAST row is blanked when the plate carries
   the link, so it isn't said twice. The plate dims the link's name while it cools, and lights
   it left to right as the cooling runs out.

9. **Effect names in a menu.** There's no pointer to hover with on the HUD, so the tooltip is
   the pause card: while it's up, each ring is named beside itself.

10. **The compass's place walk lives in Lane J's file.** `composePullHud`
    (`session_casebook.cpp`) still builds `placeTickBams` with a vector `push_back` every
    frame. My session code replaces those ticks with its own cached, fixed-array ticks and
    clears the vector, but the allocation happens before I clear it. Lane J: the walk can go
    once `compassTicks` lands.

11. **Main.cpp: the fast GPU.** On this laptop Windows gave `granadad.exe` the Intel iGPU, with
    the RTX 5090 idle. I added the drivers' documented opt-in exports (`NvOptimusEnablement`,
    `AmdPowerXpressRequestHighPerformance`) in a delimited block at the top of main.cpp. This
    affects every lane's 60 fps number, so it needs landing first.

12. **The round-3 director fixes (silent reticle, aim cone, layout pass).**
    - The reticle says nothing unless it names a thing. "E - LOOK" over cobbles and
      "E - LOWER HANDS" over a skin are gone; the key still works, the crosshair just stops
      announcing it. A swing's charge ticks still draw.
    - A person is named only when they stand inside 24 degrees of the eye (the taproom roster
      answers by distance, so HEMP CAT got named over the bottles). On the street it's the same
      `inFrontOf` test `wardAddressee()` asks first. Question: should the resolver itself
      (`session_interact.cpp`, not mine) need facing before E talks? Right now E can still
      start a talk the reticle didn't announce.
    - The prompt always gets a quiet plate now (0.42 floor, more over bright ground), a unit of
      air between its two rows and a unit more off the reticle. It still lands over the hands
      when the viewmodel is raised into the middle (dng-entry); the plate keeps it readable,
      but the clean fix is the viewmodel lane keeping the hands out of the aim box.
    - FISTS UP left the bottom band. Hands up turns the weapon plate's name gold and its note
      UP, so nothing stacks onto the voice or alert plates. The band also buys a spare unit of
      air over the alert and voice plates when it has room.
    - The compass tape is near-solid (0.90 with a solid rail), so a lantern behind it reads as
      behind it. It's a turning tape now: 240 degrees on the strip, astern off it, the followed
      bearing pegged to an end when it's behind you. The place ticks stand on top of the rail
      (5 units, so hollow and filled read apart) and the centre mark sits in the rail, so
      nothing touches the letters.
    - Never a cut line: the wheel's cells wrap a long name onto a second row. The dialogue
      reveal (`dialogue_view.cpp`, the coordinator handed it to me for this) draws the whole
      line in a ghost ink from the first frame and lights the words as they arrive, so a frame
      caught mid-reveal never shows "MIND THE GULL MESS ON...".

13. **60 fps.** The HUD's draw is about half a millisecond over an empty overlay at 1080p
    after an empty-pixel fast path in `framebuffer.cpp` (`blend` and `fillRect`; same bytes,
    the tests agree). The 3D scene is most of the frame on the street and in the Gull and
    isn't mine. Numbers are in the frames README. Question for whoever owns the overlay: the
    HUD's `clearTransparent()` also clears a depth buffer the overlay never reads -- about
    0.9 ms of the remaining clear at 1080p.

14. **Shared files I touched for round 3, all in delimited or commented hunks.**
    `signage_renderer.*` (a second exclusion box, the compass block -- a sign's name sat on
    the bearing label), `dialogue_view.cpp` (the reveal), `framebuffer.cpp` (the fast path),
    `test_controls.cpp` (Q and D-pad down now hold the ring, one more action in the count).
    Still open: at very small windows (320x180) the band can run out of slots and the voice
    line falls back to the old ".." cut. At 1280x720 and up it always wraps.

15. **The round-3 player notes.** D13 (E - LOOK over nothing) is the silent reticle above.
    D14: a reticle note now goes whole, or just its last clause, or not at all, so
    "WATCH - NO BLOW REACHE.." reads "NO BLOW REACHES THEM" when the type won't fit. That
    note is also the answer to c71 (E - TALK next to NOBODY IN REACH): the street still can't
    be hit until the street-senses work lands, and the reticle says so before the swing.
    **Hit-direction flash:** `Session::flashHit(HitSide)` (Ahead/Right/Behind/Left, in
    `hud_feel.hpp`) lights that edge of the frame blood red for 24 steps. The HUD owns the
    drawing; the r3-play lane calls it from wherever a blow lands with the side relative to
    the eye. Nothing calls it yet.

## Canon and word choices

- LIFT for a steal: the sim's own name for the act (`Tavern::lift`, `sim::kLiftReachQ8`).
  PICKPOCKET is still the resolver's word for `interactPrompt()`; only the crosshair shows LIFT.
- PICK THE LOCK, TAKE, OPEN, TALK: the resolver's verbs, unchanged except for the two above.
- The attitude glyph reads `sim::Attitude` through `attitudeToward()` (street_voice.hpp), which
  is the voice lane's own disposition read. It never shows a number (DECISIONS.md: standing is
  never shown as a number).
- No Magicka, no third bar, no levels, no quest markers. The compass shows only place ticks
  (filled = stood in, hollow = only heard of) and the one followed bearing (amber).
