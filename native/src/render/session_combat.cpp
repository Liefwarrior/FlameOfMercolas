// Session combat: attacks, casting, blocking, defeat and the death ceremony, the watch hooks.
#include "session_internal.hpp"

// THE AUDIO WIRING PASS, as in session.cpp: this file speaks to the audio engine in ids only; see
// setAudio() in session.hpp and the determinism note in audio_engine.hpp.
#include "granadad/audio/audio_engine.hpp"

namespace granadad::render {

void Session::settleDefeat() {
    // THE PLAYER RESPAWNS AS THEMSELVES AND THE WORLD KEEPS THE CONSEQUENCES.
    // Eli ruled 2026-07-31 that the persistent-ward variant -- the city
    // surviving your death while you come back as somebody else -- is not being
    // built from the start. So this is the whole of the respawn: the room gives
    // the hit points back and moves the clock on, and the body wakes up on the
    // quay apron, which is the same two tiles clear of the threshold a man put
    // out of the door ends up on.
    //
    // WHAT IT DOES NOT DO IS UNDO ANYTHING. The rung, the founded house, the
    // toll on every price and the name on the roll all survive this call. That
    // is the design.
    // PHASE 15 G3: put down under the ward is its own settle -- no rise was
    // recorded down there (takeStreetBlow has no roster winner), so the
    // surface's taunt would be a stale one from the last street fight.
    if (inOutfallDungeon()) {
        settleDungeonDefeat();
        return;
    }
    const sim::Rise& rise = tavern_->lastDefeat();
    // ACTION-COMBAT BUILD (section 4.5). A DEFEAT UNDER LETHAL RULES (steel was
    // out -- tavern_->escalated()) is not a plain brawl KO: it earns the
    // OCCASION -- the dip, the epitaph naming killer, weapon and place, the held
    // hush of kDeathHoldSteps, then the reveal of the quay the revive below puts
    // you on. Armed HERE, from where the body fell, before reviveAfterDefeat and
    // placeBodyAt move it; composeDeathCeremony() paces the veil over the frames
    // that follow, render-only, while the sim revives underneath at once. A
    // plain brawl defeat (never escalated) keeps the bare settle it always had.
    if (tavern_->escalated()) {
        armDeathCeremony();
    }
    // AUDIO WIRING: the plan's "knockdown -> ThudHeavy" -- the one call every
    // path to the floor funnels through. THE LOT PASS: fall_land is what
    // ThudHeavy resolves to now, and the DEATH CEREMONY (an escalated
    // defeat, the occasion armed just above) gets the owner's own death vox
    // over it; a plain brawl KO keeps the bare thud.
    if (audio_ != nullptr) {
        audio_->playOneShot(audio::SoundId::ThudHeavy);
        if (tavern_->escalated()) {
            audio_->playOneShot(audio::SoundId::PlayerDown);
        }
    }
    tavern_->reviveAfterDefeat();
    // Through placeBodyAt: waking on the quay apron is a relocation like any
    // other, and the room you were beaten in must not ghost over the street.
    // (Under the ward it's settleDungeonDefeat, above.)
    placeBodyAt(sim::gull::kStreetX, sim::gull::kStreetY, sim::gull::kGroundBand);
    awaitingLanding_ = false;
    syncTavernToBody();
    timeOfDay_ = tavern_->timeOfDay();
    // What he said standing over you, out of the owner's tables -- and the
    // short report of what it made him when there is nothing authored.
    if (!rise.taunt.empty()) {
        sayAs(rise.who, rise.taunt, false);
    } else if (!rise.line.empty()) {
        say(rise.line);
    }
    syncWardToCalendar();
}

namespace {

/// ACTION-COMBAT BUILD (section 4.5). The two eases that bracket the death
/// ceremony's held epitaph: the frame dips to black over kDeathDipInSteps and
/// eases back over kDeathFadeOutSteps, with the sim's kDeathHoldSteps hush
/// between. The eases are one page-ease each; the HOLD is the sim's own number.
constexpr std::int32_t kDeathDipInSteps = kPageEaseSteps;

constexpr std::int32_t kDeathFadeOutSteps = kPageEaseSteps;

}  // namespace

void Session::armDeathCeremony() {
    // From the last defeat, captured before the revive moves the body: the
    // killer's name in the terminal register, a weapon word off his own hand,
    // and the place it happened. Two lines, the veto-blessed epitaph grammar
    // (section 5): "PUT DOWN IN THE GILDED GULL. / BY CANNIC. BY STEEL."
    const sim::Rise& rise = tavern_->lastDefeat();
    const std::string killer = rise.who.empty() ? std::string("THE DARK") : upperAscii(rise.who);
    // The weapon word is honest to what put you down, read off the killer's
    // rival record. A lethal fight is usually steel, but a bloodied man beaten
    // to death by fists is lethal too (B3), so the word follows the hand.
    std::string weaponWord = "STEEL";
    if (const sim::Nemesis* rival = tavern_->nemesis().of(rise.actorId); rival != nullptr) {
        switch (rival->weapon()) {
            case sim::Weapon::Edged:
                weaponWord = "STEEL";
                break;
            case sim::Weapon::Blunt:
            case sim::Weapon::Evictor:
                weaponWord = "THE CUDGEL";
                break;
            case sim::Weapon::Improvised:
                weaponWord = "WHAT CAME TO HAND";
                break;
            case sim::Weapon::Fists:
                weaponWord = "BARE HANDS";
                break;
        }
    }
    // Inside the house it is the Gull by name (the veto's own literal); on the
    // street it is the ground placeLabel() answers for.
    const std::string place =
        tavern_->playerInside() ? std::string("THE GILDED GULL") : placeLabel();
    deathEpitaphTop_ = "PUT DOWN IN " + place + ".";
    deathEpitaphBottom_ = "BY " + killer + ". BY " + weaponWord + ".";
    deathCeremonySteps_ = kDeathDipInSteps + sim::kDeathHoldSteps + kDeathFadeOutSteps;
}

void Session::settleDungeonDefeat() {
    // PHASE 15 G3. PUT DOWN UNDER THE WARD. It used to be a silent cut to the
    // sawn bars. Now it's the surface's occasion: the veil, the epitaph --
    // the room, the one whose blow was last, his weapon -- the hush, then
    // waking somewhere fair and being told where.
    const std::int32_t band = body_->band();
    std::string killer = "THE DARK";
    std::string weaponWord = "STEEL";
    if (dungeonLastHitBy_ >= 0 &&
        static_cast<std::size_t>(dungeonLastHitBy_) < dungeon_.foes().size()) {
        const sim::DungeonFoe& foe = dungeon_.foes()[static_cast<std::size_t>(dungeonLastHitBy_)];
        killer = upperAscii(foe.name);
        switch (foe.kind) {
            case sim::DungeonFoeKind::Rat:
                weaponWord = "TEETH";
                break;
            case sim::DungeonFoeKind::Merle:
                weaponWord = "THE CUDGEL";
                break;
            case sim::DungeonFoeKind::ThinFellow:
            case sim::DungeonFoeKind::SleeveKnife:
                weaponWord = "STEEL";
                break;
        }
    }
    deathEpitaphTop_ = "PUT DOWN IN " + placeLabel() + ".";
    deathEpitaphBottom_ = "BY " + killer + ". BY " + weaponWord + ".";
    deathCeremonySteps_ = kDeathDipInSteps + sim::kDeathHoldSteps + kDeathFadeOutSteps;
    if (audio_ != nullptr) {
        audio_->playOneShot(audio::SoundId::ThudHeavy);
        audio_->playOneShot(audio::SoundId::PlayerDown);
    }
    tavern_->reviveAfterDefeat();
    // WHAT A DEATH KEEPS. The dead stay dead and the knives keep their
    // wounds -- a room you cleared stays cleared, and no death is a reset
    // to farm. The two bosses get their breath back and start from the talk
    // again, so neither duel is won by dying at it (foesStandDown).
    dungeon_.foesStandDown();
    dungeonLastHitBy_ = -1;
    // WHERE YOU WAKE. Below the stair, the crew's bedroll at its head -- one
    // flight from where you fell, and the bedroll mends you again if you lie
    // on it. Above it, by the sawn bars where you came in.
    // R3-PLAY (D9): A LEVEL-2 DEATH WAKES ON LEVEL 2. It used to drag you up
    // the stair to the Holdout's bedroll, a whole level back from the fight.
    // Now: the Parlour's basin once you've got as far as the Parlour (the
    // level's own place to lie up), and before that the foot of the stair --
    // out of the door-keeper's sight, so waking is never a free swing for him
    // and never a way past the Old Stone.
    std::string line;
    if (band == sim::outfall::kLevel2Band) {
        constexpr std::uint32_t kParlourSeenBit = 1U << 7;  // room 8, THE PARLOUR
        if ((dungeon_.roomsSeenMask() & kParlourSeenBit) != 0U) {
            placeBodyAt(sim::outfall::kBasinX, sim::outfall::kBasinY, sim::outfall::kLevel2Band);
            line = "YOU COME TO BY THE PARLOUR BASIN. WHOEVER DROPPED YOU LEFT YOU FOR LATER.";
            faceTheOpen();  // P15+ STAGE: the room, not the corner by the basin
        } else {
            placeBodyAt(sim::outfall::kStairTileX, sim::outfall::kStairTileY,
                        sim::outfall::kLevel2Band);
            line = "YOU COME TO AT THE FOOT OF THE STAIR. SOMEBODY DRAGGED YOU CLEAR.";
            faceTheOpen();
        }
    } else {
        placeBodyAt(sim::outfall::kEntryTileX, sim::outfall::kEntryTileY,
                    sim::outfall::kLevel1Band);
        body_->setYaw(sim::outfall::kEntryYaw);  // R3-PLAY: into the Grate Arm
        line = "YOU COME TO BY THE SAWN BARS. THE RATS LEFT YOU THE BOOTS.";
    }
    awaitingLanding_ = false;
    syncTavernToBody();
    timeOfDay_ = tavern_->timeOfDay();
    say(line);
    // The veil covers the row: the line outlasts it, four seconds in the light.
    messageSteps_ = std::max(messageSteps_, deathCeremonySteps_ + 60 * 4);
    syncWardToCalendar();
}

void Session::faceTheOpen() noexcept {
    // Eight ways out of the tile; the one with the most floor before a wall
    // wins, ties to the first (north, then round clockwise). A woken body
    // looks at the room it's in.
    constexpr std::int32_t kDx[8] = {0, 1, 1, 1, 0, -1, -1, -1};
    constexpr std::int32_t kDy[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
    constexpr std::int32_t kLook = 8;
    const std::int32_t x0 = body_->tileX();
    const std::int32_t y0 = body_->tileY();
    const std::int32_t band = body_->band();
    int best = -1;
    std::int32_t bestRun = -1;
    for (int d = 0; d < 8; ++d) {
        std::int32_t run = 0;
        for (std::int32_t k = 1; k <= kLook; ++k) {
            const std::int32_t x = x0 + kDx[d] * k;
            const std::int32_t y = y0 + kDy[d] * k;
            if (!tiles_->inBounds(x, y, band) || tiles_->solid(x, y, band) || !tiles_->walkable(x, y, band)) {
                break;
            }
            ++run;
        }
        if (run > bestRun) {
            bestRun = run;
            best = d;
        }
    }
    if (best >= 0) {
        body_->setYaw(sim::angle_from_degrees(45 * best));
    }
}

bool Session::pageHoldsTheFight() const noexcept {
    // PHASE 15 G3. Notes, the journal, the map, the keys, the options, the
    // front page, the wait list, a talk: whatever owns the keys owns the
    // clock down there too. The knives don't get free swings at a reader.
    return menuOpen() || pauseOpen() || waitOpen() || talking() || picking();
}

bool Session::restBelow() {
    // PHASE 15 G3. A FAIR WAY BACK UP. Wait mends nothing and Knit the Skin
    // is four points over four seconds, so below the grate a bad fight used
    // to be a slow death. Two places to lie up now, both already set dressed:
    // the crew's bedrolls behind the Holdout's barricade (an hour, at the
    // head of the stair) and the Thin Fellow's own basin in the Parlour
    // (twenty minutes, before the duel). Not with anybody awake and close.
    const std::int32_t x = body_->tileX();
    const std::int32_t y = body_->tileY();
    const std::int32_t band = body_->band();
    // R3-PLAY (D17): and the Grate Arm's sacking, before the first fight --
    // an hour, the bedroll's own terms.
    const bool sacking = sim::OutfallDungeon::atSacking(x, y, band);
    const bool bedroll = sacking || sim::OutfallDungeon::atBedroll(x, y, band);
    if (!bedroll && !sim::OutfallDungeon::atBasin(x, y, band)) {
        return false;
    }
    if (dungeon_.foeAwakeNear(x, y, band, sim::outfall::kRestClearTiles) ||
        tavern_->playerFloored()) {
        say("NOT WITH A KNIFE THIS CLOSE.");
        return true;
    }
    // His own basin, with him in the middle of killing you: no.
    if (!bedroll && dungeon_.thinFellowState() == sim::DungeonBossState::Fighting) {
        say("NOT WITH HIM IN THE ROOM.");
        return true;
    }
    if (tavern_->playerHp() >= tavern_->playerHpMax()) {
        say(sacking   ? "YOU'RE WHOLE. THE SACKING CAN WAIT."
            : bedroll ? "YOU'RE WHOLE. THE BEDROLL CAN WAIT."
                      : "YOU'RE WHOLE. THE WATER'S COLD.");
        return true;
    }
    // The mend is total, sleep's own rule (Tavern::sleepUntil), and the clock
    // pays for it the way a wait does.
    tavern_->setPlayerHealth(tavern_->playerHpMax(), tavern_->playerHpMax());
    skipSeconds(bedroll ? sim::outfall::kBedrollSeconds : sim::outfall::kBasinSeconds);
    say(sacking   ? "AN HOUR ON THE SACKING BY THE BARS. YOU GET UP WHOLE."
        : bedroll ? "AN HOUR ON A STRANGER'S BEDROLL. YOU GET UP WHOLE."
                  : "COLD WATER, A CLEAN RAG, TWENTY MINUTES. YOU'RE WHOLE.");
    return true;
}

void Session::composeDeathCeremony(Framebuffer& target) const {
    if (deathCeremonySteps_ <= 0) {
        return;
    }
    constexpr std::int32_t kTotal =
        kDeathDipInSteps + sim::kDeathHoldSteps + kDeathFadeOutSteps;
    const std::int32_t remaining = deathCeremonySteps_;
    // The veil's strength across the three phases: ramp up as it comes down,
    // full through the hush, ramp back as the quay comes up under it.
    float dip = 1.0F;
    if (remaining > sim::kDeathHoldSteps + kDeathFadeOutSteps) {
        const std::int32_t elapsed = kTotal - remaining;  // 0 .. kDeathDipInSteps
        dip = static_cast<float>(elapsed) / static_cast<float>(kDeathDipInSteps);
    } else if (remaining <= kDeathFadeOutSteps) {
        dip = static_cast<float>(remaining) / static_cast<float>(kDeathFadeOutSteps);
    }
    dip = dip < 0.0F ? 0.0F : (dip > 1.0F ? 1.0F : dip);
    // The veil itself -- the same black-fill primitive dipTravelSeam draws with,
    // over the whole finished frame (HUD included).
    target.fillRect(0, 0, target.width(), target.height(), Rgb{0.0F, 0.0F, 0.0F}, dip);
    // The epitaph, centred, in the plate's own bone register. The black field IS
    // its backing, so it needs no plate of its own; the text alpha rides the dip
    // so the words arrive as the room goes dark and leave as it comes back.
    const int scale = hudScale(target.height());
    const int glyphH = 6 * scale;  // the 4x6 font's own height, drawText's grid
    const int lineStep = glyphH + 2 * scale;
    const int cx = target.width() / 2;
    const int topY = target.height() / 2 - lineStep;
    const Rgb bone{0.86F, 0.82F, 0.72F};
    const auto centre = [&](const std::string& line, int y) {
        if (line.empty()) {
            return;
        }
        const int w = textWidth(line, scale);
        drawText(target, cx - w / 2, y, line, bone, dip, scale);
    };
    centre(deathEpitaphTop_, topY);
    centre(deathEpitaphBottom_, topY + lineStep);
}

void Session::recordWatchOp(WatchOpKind kind, std::int32_t a, bool ok) {
    if (watchTape_ == nullptr || watchDepth_ != 0) {
        return;
    }
    WatchOp op;
    op.kind = kind;
    op.a = a;
    op.ok = ok;
    watchTape_->push_back(op);
}

void Session::watchChapter(std::int32_t index) { recordWatchOp(WatchOpKind::Chapter, index); }

void Session::watchBeatLanded(std::int32_t index, bool ok) {
    recordWatchOp(WatchOpKind::BeatLanded, index, ok);
}

namespace {

/// A landed blow of this many hit points or fewer is a GRAZE -- the light
/// audio band. Fists tap for 3-5 at the base sheet, so this catches the
/// glancing end of a bare-handed swing and lets a solid or hard blow land
/// medium instead. Splits the plan's single PunchMedium by band (section 5,
/// channel 4); presentation-only, no sim number depends on it.
constexpr std::int32_t kGrazeDamageBand = 4;

/// BARKS LANE: the gain of the graze that stands in for a found-body whiff
/// (attackUp). Quieter than any landed blow, so the ear ranks it below one.
constexpr float kFoundBodyWhiffGain = 0.35F;

}  // namespace

void Session::attackDown() {
    if (refusedInCustody()) {
        return;
    }
    // The down-edge. A Punch watch-op is recorded here (case_watch replays it
    // as punch()); dismissOverlays and the sim's hold clock start exactly where
    // the legacy punch() started them.
    recordWatchOp(WatchOpKind::Punch);
    const WatchDepthGuard watchGuard(watchDepth_);
    dismissOverlays();
    tavern_->playerAttackDown();
}

void Session::attackUp() {
    if (refusedInCustody()) {
        return;
    }
    const WatchDepthGuard watchGuard(watchDepth_);
    if (inOutfallDungeon()) {
        // PHASE 15 F2. THE SWING, UNDER THE WARD. The foe on the look-ray at
        // the held grip's reach takes the player's real blow (the head, the
        // one roll, MGT, the wind, the tier -- Tavern::playerAttackUpAt), and
        // the dungeon's rules decide what it means (OutfallDungeon::landOnFoe:
        // steel can't finish the Thin Fellow, Merle down frees the lift).
        // Facing a wall with nobody on the line is a swing at air.
        // R3-PLAY (D1): the foes' own square, in front of you -- what can cut
        // you from the diagonal, you can cut back (OutfallDungeon::foeInSwing).
        const std::int32_t foe = dungeon_.foeInSwing(body_->x(), body_->y(), body_->band(),
                                                     body_->yaw(), tavern_->playerReachQ8());
        sim::Tavern::PlayerSwingResult swing;
        sim::Fighter sheet;
        if (foe >= 0) {
            const auto idx = static_cast<std::size_t>(foe);
            sheet = dungeon_.foeSheet(idx);
            swing = tavern_->playerAttackUpAt(sheet, dungeon_.foes()[idx].name);
        } else {
            swing = tavern_->playerAttackUp();
        }
        if (swing.refused) {
            say("TOO WINDED TO SWING HARD.");
            return;
        }
        if (!swing.swung) {
            return;
        }
        if (swing.hard) {
            hardSwingDipPulse_.trigger();
        }
        viewmodelSwingPending_ = static_cast<std::uint8_t>(swing.hard ? 2 : 1);
        if (audio_ != nullptr && swing.hard) {
            audio_->playOneShot(audio::SoundId::WhooshHard);
        }
        if (foe < 0) {
            say("NOBODY IN REACH.");
            if (audio_ != nullptr && !swing.hard) {
                audio_->playOneShot(audio::SoundId::Whoosh);
            }
            return;
        }
        // G3: the held swing that lands rocks him (and breaks the Thin
        // Fellow's guard) -- landOnFoe's `hard`.
        const sim::DungeonActionResult hit =
            dungeon_.landOnFoe(static_cast<std::size_t>(foe), sheet.hp, sim::DungeonHit::Hand,
                               swing.hard && swing.blow.landed);
        settleDungeonHit(hit);
        // ---- PHASE 15+ FEEL (P4): THE ANSWER LANDS. In under the blade he'd
        // just thrown: the heavy sound, the ring's flash, the head's dip --
        // and the lesson, if this was it, closes. ----
        const bool answered = dungeon_.lastBlowAnswered();
        if (answered) {
            duelFeel_.clashSteps = kDuelClashSteps;
            hardSwingDipPulse_.trigger();
            if (duelFeel_.teachStage == 2) {
                duelFeel_.teachStage = 3;
                duelFeel_.teachHold = 0;
                duelFeel_.teachShow = kDuelTeachShowSteps;
                duelFeel_.teachHead = "GUARD, THEN ANSWER";
                duelFeel_.teachBody = "THAT'S THE WHOLE OF IT. BLEED HIM AND THE EMBER TAKES HIM.";
            }
        }
        if (duelFeel_.teachStage == 2) {
            duelFeel_.teachHold = 0;  // a swing thrown lets the fight go on
        }
        // ---- end PHASE 15+ FEEL ----
        if (audio_ != nullptr) {
            if (answered || swing.blow.downed || sheet.hp <= 0) {
                audio_->playOneShot(audio::SoundId::PunchHeavy);
            } else if (swing.blow.blocked) {
                audio_->playOneShot(audio::SoundId::SwordClash);
            } else if (swing.blow.landed) {
                audio_->playOneShot(swing.blow.damage <= kGrazeDamageBand
                                        ? audio::SoundId::GrazeLight
                                        : audio::SoundId::PunchMedium);
            } else {
                audio_->playOneShot(audio::SoundId::GrazeLight, kFoundBodyWhiffGain);
            }
            audio_->music().noteCombat();
        }
        if (swing.blow.landed) {
            punchLandedPulse_.trigger();
        }
        return;
    }
    // STREET SENSES leg (b) -- THE STREET PICK, the one client hook in the
    // attack path. ONE RULE, TWO ROSTERS: the street's ray is cast with the
    // identical integer projection the Gull's is (WardPopulation::
    // sightlineTarget), and the nearer body ALONG the ray takes the blow --
    // a docker a tile in front of you is hit before a patron three tiles
    // behind him through the Gull's door. The swing itself is the room's
    // (playerAttackUpStreet: the same head, the same one roll, strike(),
    // classifyFight, the deeds, the murder law); the street only supplies the
    // sheet and takes the answer back (applyStreetBlow: the floor, the death,
    // the rout, the fight-back, the crowd). Witnesses are counted BEFORE the
    // body drops, at the Gull's own witness range, so N SAW IT at the bench
    // is the count of who could see it -- the Watch included.
    sim::Tavern::PlayerSwingResult result;
    const sim::WardActor* street = nullptr;
    std::int64_t streetAlong = -1;
    if (people_ != nullptr) {
        // PHASE 9: the street's ray is the swing's too, so it reaches as far
        // as the held grip does (kMeleeReach one-handed, as it always was).
        street = people_->sightlineTarget(body_->x(), body_->y(), body_->band(), body_->yaw(),
                                          &streetAlong, tavern_->playerReachQ8());
    }
    const std::int64_t roomAlong = tavern_->playerSightlineAlong();
    if (street != nullptr && (roomAlong < 0 || streetAlong < roomAlong)) {
        const std::int32_t wardId = street->id;
        sim::Fighter sheet;
        sheet.actorId = sim::kWardSpeakerIdBase + wardId;
        sheet.weapon = sim::Weapon::Fists;
        sheet.intent = sim::Intent::Subdue;
        sheet.hp = street->hp;
        sheet.hpMax = sim::kActorHealth;
        const std::int32_t witnesses = people_->witnessesInSight(
            street->x, street->y, street->band, sim::kWatchSightTiles, wardId);
        result = tavern_->playerAttackUpStreet(sheet, wardId, people_->identity(wardId).name,
                                               witnesses);
        if (result.swung && result.targetId >= 0) {
            (void)people_->applyStreetBlow(wardId, sheet.hp, result.blow, result.lethal);
            // THE ROUTED DOCKER'S LINE (the street's own row, salted register):
            // a man struck and still standing who is not a fighter and not the
            // Watch has just decided to run, and says so once on the alert row.
            // Presentation only: a string, unhashed.
            if (result.blow.landed && !result.blow.downed && !result.killed &&
                !sim::wardTypeFightsBack(street->type)) {
                // R3-PLAY (D12): one row, one mouth (ownedBarkLine).
                const std::string who = people_->identity(wardId).name;
                const std::string said =
                    ownedBarkLine("street.routed", "crowd.flee", who,
                                  static_cast<std::int32_t>(elapsedSeconds_ % 1024) + wardId);
                if (!said.empty()) {
                    sayAs(who, said, false);
                }
            }
        }
    } else {
        result = tavern_->playerAttackUp();
    }
    if (result.refused) {
        // A hard swing the wind would not buy. A winded TAP still swings (its
        // fatigue whiff band is the penalty), so a refusal is only ever the
        // hard tier saying so, once, on the alert row.
        say("TOO WINDED TO SWING HARD.");
        return;
    }
    if (!result.swung) {
        // A release with no charge behind it -- an edge that arrived in
        // recovery or idle. It throws nothing and says nothing.
        return;
    }
    // R3-PLAY (D4): A PUNCH THROWN IS AN ACT. Under a face, in front of
    // anybody, a swing is judged against the coat (a dockhand brawls, a
    // priest doesn't); the slip, if it slips, is said and answered in step().
    if (!inOutfallDungeon()) {
        (void)tavern_->noteSeenActUnderPersona(sim::GuiseAct::Brawl);
    }
    // A committed HARD swing dips the camera forward on release -- render-only,
    // composed in camera() and never written to sim yaw.
    if (result.hard) {
        hardSwingDipPulse_.trigger();
    }
    // 3D BUILD, V LANE. The hands throw the swing the room just resolved,
    // on the next step, at the tier the room read off the hold.
    viewmodelSwingPending_ = static_cast<std::uint8_t>(result.hard ? 2 : 1);
    // THE LOT PASS: the HARD release has its own air (whoosh_strong / swing
    // sword) under whatever it finds -- a body or nothing; a tap at nothing
    // is the plain whoosh set. Spoken before the band below, so the ear gets
    // swing-then-impact in that order on a hard hit.
    if (audio_ != nullptr && result.hard) {
        audio_->playOneShot(audio::SoundId::WhooshHard);
    }
    if (result.targetId < 0) {
        // Committed and paid, but the crosshair passed through nobody. The arm
        // still swung, so the wind is spent and the swing gets its air.
        say("NOBODY IN REACH.");
        if (audio_ != nullptr) {
            if (!result.hard) {
                audio_->playOneShot(audio::SoundId::Whoosh);
            }
            // A blow thrown keeps the combat music alive; it starts nothing.
            audio_->music().noteSwing();
        }
        return;
    }
    // SAY-ROW DIET (section 5, channel 3). The per-blow "HIT X FOR N."/"MISSED
    // X." log is RETIRED -- a landed, taken or blocked blow speaks through the
    // washes, the reticle and the audio below, not the alert row. The row keeps
    // only EVENTS and REFUSALS: a kill, a crowning, a down. The steel-out flip
    // and its SwordDraw are spoken once on the escalation EDGE in step(), not
    // per swing, so a fight that stays lethal does not re-announce itself.
    if (result.killed) {
        // A killing blow under lethal rules -- the register literal, veto-blessed
        // (section 5). Names the man the boards just took.
        say(result.targetName + " DIES ON THE BOARDS.");
    } else if (result.blow.crowned) {
        // THE EVICTOR'S OWN LINE. crowned is downed by construction and never
        // kills (it was forged to put a man OUT), so it reads before the plain
        // fall and only this weapon ever throws one.
        say("CAUGHT " + result.targetName + " ACROSS THE CROWN. OUT COLD.");
    } else if (result.blow.downed) {
        say(result.targetName + " GOES DOWN.");
    } else if (result.blow.landed && result.blow.blocked) {
        // PHASE 9 ROUND 5: AN EVENT, NOT A LOG -- the one blow whose number
        // reads wrong without it. His guard argued the blow down (a maul's
        // 10-16 landing as 7), and the arm recoiled or broke the guard: the
        // cause is said once, on the row, so the smaller mark has a reason
        // on the screen and not only in a summary.
        say(result.targetName + " TAKES IT ON THE GUARD.");
    }
    // AUDIO WIRING (section 5, channel 4). One sound per swing, by blow band:
    // the helmet on a crowning, the heavy on a kill or a knockdown, the light
    // graze on the low damage band and the medium above it (the plan's single
    // PunchMedium split), and the whoosh for a swing that found a body but
    // glanced off nothing worth a mark (a fully absorbed hit). SwordDraw is the
    // Lethal FLIP, wired on the escalation edge in step(), not here.
    if (audio_ != nullptr) {
        // THE LOT PASS re-cut the bands over the Malbers set: hit_grave for
        // the blow that ends a man (a crowning or a kill), the heavy band
        // plus fall_land (ThudHeavy) for a body going down, the clash for a
        // guard that caught it, the medium band for a blow that landed.
        if (result.blow.crowned || result.killed) {
            audio_->playOneShot(audio::SoundId::HitGrave);
        } else if (result.blow.downed) {
            audio_->playOneShot(audio::SoundId::PunchHeavy);
            audio_->playOneShot(audio::SoundId::ThudHeavy);
        } else if (result.blow.blocked) {
            audio_->playOneShot(audio::SoundId::SwordClash);
        } else if (result.blow.landed) {
            audio_->playOneShot(result.blow.damage <= kGrazeDamageBand
                                    ? audio::SoundId::GrazeLight
                                    : audio::SoundId::PunchMedium);
        } else {
            // BARKS LANE (feel/build) -- THE HONEST WHIFF. The reticle
            // promised a body on the line and the die (1-in-8, plus the
            // fatigue band -- kept, the owner's ruling) said the arm found
            // nothing worth a mark. That is NOT the same sound as swinging at
            // air (Whoosh, the targetId < 0 branch above): the fist brushed a
            // coat. The light graze at a third of its gain and no wash --
            // presentation only, zero law contact.
            audio_->playOneShot(audio::SoundId::GrazeLight, kFoundBodyWhiffGain);
        }
        // THE LOT PASS: a blow LANDED is the fight's first edge for the
        // music; a whiff on a body only keeps a running fight alive.
        if (result.blow.landed) {
            audio_->music().noteCombat();
        } else {
            audio_->music().noteSwing();
        }
    }
    // A LANDED SWING FINALLY HAS SOME WEIGHT -- the connecting wash. A whiff on
    // a body that was on the line stays silent on the wash, exactly as a miss
    // always did: this is punctuation for a hit, not for the swing.
    if (result.blow.landed) {
        punchLandedPulse_.trigger();
    }
}

void Session::punch() {
    if (refusedInCustody()) {
        return;
    }
    // ACTION-COMBAT BUILD: a TAP of the new verbs -- down then immediately up
    // with no movement step between, so the sim's charge counter never leaves
    // zero and the swing is always the light (Subdue) tier. The six un-migrated
    // call sites (the scripted drives, case_watch, the render suite) drive real
    // sightline combat through this, the same path a mouse press will.
    attackDown();
    attackUp();
}

void Session::castEquipped() {
    if (refusedInCustody()) {
        return;
    }
    dismissOverlays();
    if (talking() || picking()) {
        // The keyboard is a topic list's (or a lock's) right now. Inert, the
        // same way setCrouched already stands down -- a link opened from
        // inside a conversation would be a fact nobody saw being made.
        return;
    }
    // The room resolves the whole of it -- every refusal included -- and
    // always answers with a line, so the key can never silently do nothing.
    // See sim::Tavern::playerCastEquipped()'s own header.
    const std::int64_t coolingBefore = tavern_->castCooldownLeft();
    // PHASE 15 F2. THE LINK, UNDER THE WARD. A touch crafting with a foe on
    // the look-ray at arm's reach bridges onto him (Tavern::playerCastEquipped
    // At: every refusal, the wind, the one draw, the cooldown). It's a link
    // and only a link (DungeonHit::Link): it floors at 1 and never finishes
    // anybody -- the Flame down here is Gabri's ember (openEmber), the owner's
    // ruling. A self crafting, or nobody on the line, casts exactly as it
    // does on the surface.
    sim::Tavern::CastResult result;
    const sim::Spell* held = tavern_->equippedSpell();
    const std::int32_t foe =
        inOutfallDungeon() && held != nullptr &&
                sim::targetShapeOf(held->target) == sim::TargetShape::Touch
            ? dungeon_.foeInSwing(body_->x(), body_->y(), body_->band(), body_->yaw(),
                                  sim::kMeleeReach)
            : -1;
    if (foe >= 0) {
        const auto idx = static_cast<std::size_t>(foe);
        result = tavern_->playerCastEquippedAt(dungeon_.foes()[idx].name);
        if (result.cast && result.bodyDose < 0) {
            const std::int32_t hpAfter = dungeon_.foes()[idx].hp + result.bodyDose;
            const sim::DungeonActionResult hit =
                dungeon_.landOnFoe(idx, hpAfter, sim::DungeonHit::Link);
            viewmodelCastPending_ = true;
            if (audio_ != nullptr) {
                audio_->playOneShot(audio::SoundId::Whoosh);
                audio_->music().noteCombat();
            }
            if (hit.line.empty()) {
                say(result.line);
            }
            settleDungeonHit(hit);
            return;
        }
    } else {
        result = tavern_->playerCastEquipped();
    }
    say(result.line);
    // 3D BUILD, V LANE. The hand reaches out when the room let it TRY: a
    // link that opened, or one that slipped (a fizzle still starts the
    // recovery clock -- the comparison-not-flag shape lastPlayerHp_ uses,
    // so no sim field is added for a gesture). A refusal moves nothing.
    if (result.cast || tavern_->castCooldownLeft() > coolingBefore) {
        viewmodelCastPending_ = true;
        if (audio_ != nullptr) {
            audio_->playOneShot(result.cast ? audio::SoundId::Whoosh
                                            : audio::SoundId::CastFizzle);  // THE SOUND MAP
        }
    } else if (audio_ != nullptr) {
        audio_->playOneShot(audio::SoundId::UiError);
    }
    // NO NEW PULSE, DELIBERATELY. The restraint note in drawFrame() stands:
    // two real moments got a flash and a cast is not being bolted on as a
    // third -- a landed harmful cast already reads on the target and the
    // alert row, and the punch-taken/blocked pair stays the whole of the
    // wash vocabulary.
}

bool Session::emberTargetReady() const {
    return inOutfallDungeon() && dungeon_.emberHeld() &&
           dungeon_.thinFellowState() == sim::DungeonBossState::Fighting &&
           dungeon_.foeInSwing(body_->x(), body_->y(), body_->band(), body_->yaw(),
                               sim::kMeleeReach) ==
               static_cast<std::int32_t>(sim::outfall::kThinFellowFoe);
}

bool Session::emberSafeToOpen() const {
    return emberTargetReady() && dungeon_.emberWouldCatch();
}

bool Session::openEmber() {
    // PHASE 15 F2. GABRI'S EMBER. The Thin Fellow in front of you, in the
    // fight, at arm's reach: the use key opens the shutter in his face, and
    // that's the Flame catching him (the owner's ruling, 2026-12-10).
    if (!emberTargetReady()) {
        return false;
    }
    const sim::DungeonActionResult hit = dungeon_.openEmberOn(sim::outfall::kThinFellowFoe);
    if (!hit.handled) {
        return false;
    }
    viewmodelCastPending_ = true;
    // PHASE 15 R3-STAGE: the flare's clock and where he was caught (render only).
    if (dungeon_.emberSpent()) {
        const sim::DungeonFoe& caught = dungeon_.foes()[sim::outfall::kThinFellowFoe];
        emberOpenedStep_ = body_->stepCount();
        emberCaughtX_ = caught.x;
        emberCaughtY_ = caught.y;
    }
    if (audio_ != nullptr) {
        audio_->playOneShot(audio::SoundId::EmberOpen);  // THE SOUND MAP: shutter + rush
        audio_->music().noteCombat();
    }
    // PLAY2: TOO SOON, AND WHY -- the first time, in the one line. The
    // shutter slapped to and his swing came straight in; a queued second line
    // would be talked over by that swing, so the why rides the slap itself.
    if (!dungeon_.emberSpent() && !emberWhySaid_) {
        emberWhySaid_ = true;
        sim::DungeonActionResult quiet = hit;
        quiet.line.clear();
        settleDungeonHit(quiet);
        say("\"TOO SOON.\" HE SLAPS IT SHUT. THE EMBER WANTS HIM BLED TO A THIRD, OR HIS GUARD BROKE.");
        return true;
    }
    settleDungeonHit(hit);
    return true;
}

void Session::settleDungeonHit(const sim::DungeonActionResult& hit) {
    if (!hit.handled) {
        return;
    }
    if (!hit.grantItemId.empty()) {
        (void)tavern_->grantItem(hit.grantItemId, 1);
    }
    if (hit.closedCase && !casebook_.closed()) {
        casebook_.markClosed();
    }
    if (!hit.line.empty()) {
        // G1: the climax a sentence at a time -- the escape read whole,
        // the knife included, at the row's own size.
        sayBeats(hit.line);
    }
}

void Session::stepDungeonFoes() {
    if (!inOutfallDungeon() || deathCeremonySteps_ > 0 || pageHoldsTheFight()) {
        return;
    }
    // PHASE 15+ (A4): the tells on the room's own dial, whatever set it.
    dungeon_.setDifficulty(tavern_->difficulty());
    // PHASE 15+ FEEL (P4): the lesson holds the fight still while it asks.
    if (duelFeel_.teachHold > 0) {
        return;
    }
    // G3: crouched, the MC's steps make no sound (only sight wakes a post).
    const bool sneaking = stance() == sim::Stance::Crouched;
    for (const sim::DungeonFoeSwing& thrown :
         dungeon_.stepFoes(*tiles_, body_->x(), body_->y(), body_->band(), sneaking)) {
        // PHASE 15+ FEEL (P4): was the guard up and whole when he threw?
        const bool guardWasUp =
            tavern_->playerBlocking() && tavern_->playerBlockStaggerSteps() <= 0;
        const std::int32_t blockedBefore = tavern_->blowsBlocked();
        // The roll is spent either way; a player who stepped back since is
        // swung at and missed (stepFoes only throws in reach, this step).
        const bool landed = tavern_->takeStreetBlow(dungeon_.foeSheet(thrown.foe), thrown.roll);
        noteGuardCatch(thrown.foe, guardWasUp, blockedBefore, landed);  // PHASE 15+ FEEL
        if (landed) {
            dungeonLastHitBy_ = static_cast<std::int32_t>(thrown.foe);
            // R3-PLAY (D1): which side it came from, for the edge flash.
            const sim::DungeonFoe& from = dungeon_.foes()[thrown.foe];
            noteBlowFrom(sim::q8_tile_centre(from.x), sim::q8_tile_centre(from.y));
        }
    }
}

void Session::noteBlowFrom(std::int32_t fromXQ8, std::int32_t fromYQ8) {
    // R3-PLAY (D1): the side of the eye the blow came from, by the same Q16
    // projection the swing uses -- ahead or behind when it's more along the
    // look than across it, else right or left. Lane H's edge flash draws it.
    const std::int64_t fx = sim::forward_x_q16(body_->yaw());
    const std::int64_t fy = sim::forward_y_q16(body_->yaw());
    const std::int64_t dx = static_cast<std::int64_t>(fromXQ8) - body_->x();
    const std::int64_t dy = static_cast<std::int64_t>(fromYQ8) - body_->y();
    const std::int64_t along = fx * dx + fy * dy;
    const std::int64_t perp = -fy * dx + fx * dy;
    const std::int64_t absAlong = along < 0 ? -along : along;
    const std::int64_t absPerp = perp < 0 ? -perp : perp;
    if (absAlong >= absPerp) {
        flashHit(along >= 0 ? HitSide::Ahead : HitSide::Behind);
    } else {
        flashHit(perp > 0 ? HitSide::Right : HitSide::Left);
    }
}

void Session::setBlocking(bool held) {
    // The EDGE only. What the room is told is derived in step(), every step
    // -- see the comment there on why (a page can open or close mid-hold,
    // and no edge event exists for either moment).
    blockHeld_ = held;
}

void Session::applyPlayerAttributes(const sim::AttributeBlock& attributes) {
    // BOTH HALVES OR NEITHER -- see the declaration. The room takes the
    // sheet (and sizes the fatigue pool off it); the body takes the one
    // reader the room cannot hold for it, AGI's gait multiplier. At the
    // base-40 sheet both halves are exactly the shipped behaviour.
    tavern_->setPlayerAttributes(attributes);
    body_->setSpeedScaleQ8(
        sim::agilitySpeedScaleQ8(attributes.value(sim::AttributeId::Agility)));
}

void Session::restHere() {
    if (refusedInCustody()) {
        return;
    }
    dismissOverlays();
    const sim::ServiceResult slept = tavern_->sleep();
    if (slept == sim::ServiceResult::Served) {
        settleSleep();
        return;
    }
    say(std::string(sim::restRefusal(slept)));
}

}  // namespace granadad::render
