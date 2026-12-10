// PHASE 15 (Lane C) -- scripted end-to-end playthrough (`--playthrough[=DIR]`).
#include "granadad/render/playthrough.hpp"

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/save_slots.hpp"
#include "granadad/sim/angle.hpp"
#include "granadad/sim/companions.hpp"
#include "granadad/sim/docks.hpp"
#include "granadad/sim/dungeon.hpp"
#include "granadad/sim/persona.hpp"

namespace granadad::render {

namespace {

void settleForShot(Session& session, int steps = 16) {
    session.stepMany(sim::MoveInput{}, steps);
}

void swingUntilSettled(Session& session, auto pred) {
    for (int i = 0; i < 14 && !pred(); ++i) {
        session.attackDown();
        session.stepMany(sim::MoveInput{}, 2);
        session.attackUp();
        session.stepMany(sim::MoveInput{}, 35);
    }
}

}  // namespace

PlaythroughResult runPlaythroughLine(const SessionConfig& baseConfig,
                                     const PlaythroughShutter& onBeat) {
    PlaythroughResult out;
    constexpr std::uint64_t kFixedStamp = 1767268800;

    auto record = [&](std::string name, bool ok, std::string detail, const Session* snap) {
        bool shotOk = true;
        if (ok && snap != nullptr && onBeat) {
            shotOk = onBeat(*snap, name);
        }
        out.beats.push_back(PlaythroughBeat{std::move(name), ok && shotOk, std::move(detail)});
    };

    // --- 1. CREATION + OPENING ON THE CASE ----------------------------------
    SessionConfig surfaceCfg = baseConfig;
    if (surfaceCfg.contentDir.empty()) {
        surfaceCfg.contentDir = content::contentDir();
    }
    surfaceCfg.world = "docks_surface";
    surfaceCfg.timeOfDay = 8 * 3600;
    surfaceCfg.timeOfDayGiven = true;
    surfaceCfg.openingPage = true;
    surfaceCfg.grantStarterSpells = true;

    const sim::CompanionTemplate devin =
        sim::CompanionTemplate::load(surfaceCfg.contentDir, "devin");
    Session session(surfaceCfg);
    bool created = devin.loaded();
    if (created) {
        devin.applyStartingSkills(session.tavern().dialogue().skills());
        // Focus the Character tile so 01-creation.png shows Devin's sheet
        // (attributes, skills, and starting pack) while keeping the tiled Menu open.
        session.toggleCharacter();
    }
    settleForShot(session, 12);
    record("01-creation", created && session.characterOpen(),
           created ? "Devin sheet applied, character tile open" : "devin template missing",
           &session);

    // --- 2. EXPLORING + TALKING ---------------------------------------------
    // Put the Character tile down, take a step forward, then talk to a street actor.
    session.toggleCharacter();
    sim::MoveInput stepForward;
    stepForward.forward = 1;
    session.stepMany(stepForward, 12);
    const bool closedOnWalk = !session.casebookOpen();
    const StreetLineResult spoke = runStreetLine(session, "hand", 0);
    settleForShot(session, 16);
    record("02-talk", closedOnWalk && spoke.opened && session.talking(),
           spoke.opened ? ("spoke to " + spoke.name) : "no street speaker found", &session);
    session.closeConversation();

    // --- 3. TRADING + EQUIPPING ---------------------------------------------
    const ShopLineResult shop = runShopLine(session, "wares");
    const std::int32_t cutlassIdx = session.tavern().items().indexOf("cutlass");
    bool equipped = false;
    if (cutlassIdx >= 0) {
        (void)session.tavern().grantItem("cutlass", 1);
        equipped = session.tavern().wearItem(cutlassIdx).result == sim::ServiceResult::Served;
    }
    settleForShot(session, 16);
    record("03-trade-equip", shop.chandler && shop.wares && equipped,
           equipped ? "Brann's shelf open, cutlass worn" : "shop/equip failed", &session);
    session.closeConversation();

    // --- 4. FIGHTING + CASTING + RESTING ------------------------------------
    session.attackDown();
    session.stepMany(sim::MoveInput{}, 2);
    session.attackUp();
    session.stepMany(sim::MoveInput{}, 10);
    session.castEquipped();
    session.stepMany(sim::MoveInput{}, 10);
    const int hourBefore = session.timeOfDay();
    session.openWait(false);
    session.chooseWaitRow(1);  // +2 hours
    const bool waited = session.timeOfDay() != hourBefore;
    settleForShot(session, 16);
    record("04-fight-cast-rest", waited,
           waited ? "swung, cast, waited +2h" : "wait did not advance clock", &session);

    // --- 5. MID-RUN SAVE + RELOAD INTO FRESH SESSION ------------------------
    const std::filesystem::path saveDir =
        std::filesystem::temp_directory_path() / "granadad-playthrough-saves";
    std::error_code ec;
    std::filesystem::remove_all(saveDir, ec);
    std::filesystem::create_directories(saveDir, ec);
    session.setSaveContext(saveDir, [] { return kFixedStamp; });

    out.hashBeforeReload = session.simHash();
    std::string why;
    const std::vector<std::uint8_t> saveBytes = session.encodeSave(kFixedStamp, &why);
    out.saveBytes = saveBytes.size();
    const std::filesystem::path slotFile = saveSlotPath(saveDir, 1);
    std::unique_ptr<Session> reloaded;
    if (!saveBytes.empty() && writeSaveAtomically(slotFile, saveBytes, &why)) {
        reloaded = Session::loadSaveFile(surfaceCfg, slotFile, &why);
    }
    if (reloaded != nullptr) {
        out.hashAfterReload = reloaded->simHash();
    }
    const bool reloadOk = reloaded != nullptr && out.hashAfterReload == out.hashBeforeReload;
    if (reloadOk) {
        settleForShot(*reloaded, 12);
    }
    record("05-save-reload", reloadOk,
           reloadOk ? ("same-hash reload (" + std::to_string(out.saveBytes) + " B)")
                    : ("reload failed: " + why),
           reloaded.get());

    // Continue on the RELOADED session (or abort cleanly if reload failed).
    if (!reloadOk) {
        out.ok = false;
        out.summary = "playthrough failed at 05-save-reload";
        return out;
    }

    // Reopen `the-outfall` through `drowned-hold` on the reloaded session.
    bool seamOpened = false;
    if (const sim::CasebookRaws* raws = reloaded->casebook().raws(); raws != nullptr) {
        const std::int32_t holdIdx = raws->indexOf("drowned-hold");
        const std::int32_t outIdx = raws->indexOf("the-outfall");
        if (holdIdx >= 0 && outIdx >= 0) {
            (void)reloaded->casebook().hear(outIdx, reloaded->elapsedSeconds());
            const sim::Lead& outLead = raws->leads()[static_cast<std::size_t>(outIdx)];
            (void)reloaded->casebook().look(outLead.site.x, outLead.site.y, outLead.site.band,
                                            reloaded->elapsedSeconds());
            (void)reloaded->casebook().hear(holdIdx, reloaded->elapsedSeconds());
            const sim::Lead& holdLead = raws->leads()[static_cast<std::size_t>(holdIdx)];
            (void)reloaded->casebook().look(holdLead.site.x, holdLead.site.y, holdLead.site.band,
                                            reloaded->elapsedSeconds());
            (void)reloaded->casebook().look(outLead.site.x, outLead.site.y, outLead.site.band,
                                            reloaded->elapsedSeconds());
            seamOpened = reloaded->canEnterOutfall();
        }
    }

    // --- 6. LIVE TRANSITION THROUGH SAWN OUTFALL GRATE -> OUTFALL DUNGEON ---
    reloaded->placeBodyAt(sim::outfall::kSurfaceOutfallX, sim::outfall::kSurfaceOutfallY,
                          sim::docks::kBandQuayside);
    reloaded->interact();
    std::unique_ptr<Session> dungeonPtr = reloaded->executeWorldTransition(surfaceCfg);
    if (dungeonPtr == nullptr) {
        record("06-dungeon-entry", false, "live transition into outfall_dungeon failed", nullptr);
        out.ok = false;
        out.summary = "playthrough failed at 06-dungeon-entry";
        return out;
    }
    Session& dungeon = *dungeonPtr;
    const bool carriedCutlass =
        cutlassIdx >= 0 && dungeon.tavern().kit().count(cutlassIdx) >= 1 &&
        dungeon.tavern().kit().worn(sim::ItemSlot::Hand) == cutlassIdx;
    dungeon.placeBodyAt(46, 45, sim::outfall::kLevel1Band);
    dungeon.body().setYaw(sim::bearingTo(46, 45, 47, 40));
    dungeon.tavern().lowerPlayerHands();
    settleForShot(dungeon, 16);
    record("06-dungeon-entry",
           seamOpened && carriedCutlass && dungeon.inOutfallDungeon() &&
               dungeon.dungeon().entered(),
           "live transition into The Grate Arm carrying cutlass & casebook", &dungeon);

    // Confront the Thin Fellow in The Parlour.
    dungeon.placeBodyAt(62, 58, sim::outfall::kLevel2Band);
    dungeon.body().setYaw(sim::kFacingWest);
    settleForShot(dungeon, 8);
    dungeon.interact();
    const bool parlourStarted =
        dungeon.dungeon().thinFellowState() == sim::DungeonBossState::Fighting;
    settleForShot(dungeon, 16);
    record("07-dungeon-parlour", parlourStarted,
           "The Thin Fellow confronted in The Parlour", &dungeon);

    swingUntilSettled(dungeon, [&] {
        return dungeon.dungeon().thinFellowState() == sim::DungeonBossState::Settled;
    });
    dungeon.examine();  // Tam Sedge's skin.
    const bool thinSettled =
        dungeon.dungeon().thinFellowState() == sim::DungeonBossState::Settled &&
        dungeon.dungeon().sleeveKnifeDropped() && dungeon.casebook().closed();

    // Confront Merle at his lift floor (1 tile east of x=46 so the hanging
    // lantern at (46,46) frames off his shoulder rather than behind his head).
    dungeon.tavern().lowerPlayerHands();
    dungeon.placeBodyAt(47, 50, sim::outfall::kLevel2Band);
    dungeon.body().setYaw(
        sim::bearingTo(47, 50, sim::outfall::kMerleX, sim::outfall::kMerleY));
    dungeon.body().setPitch(-1200);
    settleForShot(dungeon, 8);
    dungeon.interact();
    const bool merleStarted = dungeon.dungeon().merleState() == sim::DungeonBossState::Fighting;
    settleForShot(dungeon, 16);
    record("08-dungeon-merle", thinSettled && merleStarted,
           "Thin Fellow marked + sleeve_knife; Merle confronted at lift floor", &dungeon);

    swingUntilSettled(dungeon, [&] {
        return dungeon.dungeon().merleState() == sim::DungeonBossState::Settled;
    });
    const std::int32_t ringIdx = dungeon.tavern().items().indexOf("ring_of_illusion");
    const std::int32_t knifeIdx = dungeon.tavern().items().indexOf("sleeve_knife");
    bool woreRingAndGuise = false;
    if (ringIdx >= 0 && dungeon.tavern().kit().count(ringIdx) >= 1) {
        (void)dungeon.tavern().wearItem(ringIdx);
        std::string guiseLine;
        woreRingAndGuise = dungeon.tavern().setGuise(sim::Guise::Watchman, &guiseLine);
    }

    // Step up to Merle's lift exit -> live transition back onto docks_surface
    // by the Weighhouse carrying Ring of Illusion & sleeve_knife -> Epilogue -> Credits.
    dungeon.placeBodyAt(sim::outfall::kExitTileX, sim::outfall::kExitTileY,
                        sim::outfall::kLevel2Band);
    dungeon.interact();
    std::unique_ptr<Session> surfaceEndPtr = dungeon.executeWorldTransition(surfaceCfg);
    if (surfaceEndPtr == nullptr) {
        record("09-epilogue", false, "live transition back to docks_surface failed", nullptr);
        out.ok = false;
        out.summary = "playthrough failed at 09-epilogue";
        return out;
    }
    Session& surfaceEnd = *surfaceEndPtr;
    const bool carriedArtifactsBack =
        !surfaceEnd.inOutfallDungeon() &&
        ringIdx >= 0 && surfaceEnd.tavern().kit().count(ringIdx) >= 1 &&
        knifeIdx >= 0 && surfaceEnd.tavern().kit().count(knifeIdx) >= 1 &&
        surfaceEnd.tavern().presentedGuise() == sim::Guise::Watchman;
    const bool epilogueUp = surfaceEnd.epilogueOpen() && woreRingAndGuise && carriedArtifactsBack;
    settleForShot(surfaceEnd, 16);
    record("09-epilogue", epilogueUp,
           "returned to Docks carrying Ring & sleeve_knife as Watchman; Epilogue open",
           &surfaceEnd);

    for (int i = 0; i < 16 && surfaceEnd.epilogueOpen(); ++i) {
        surfaceEnd.choosePause();
    }
    const bool creditsUp = surfaceEnd.creditsOpen();
    settleForShot(surfaceEnd, 16);
    record("10-credits", creditsUp, "Credits open over Docks with Continue / New Game", &surfaceEnd);

    // Choose CONTINUE IN THE DISTRICT -> standing back on docks_surface!
    surfaceEnd.choosePause();
    const bool continued = !surfaceEnd.pauseOpen() && surfaceEnd.epilogueSeen() &&
                           !surfaceEnd.inOutfallDungeon() && carriedArtifactsBack;

    int landed = 0;
    for (const PlaythroughBeat& beat : out.beats) {
        if (beat.ok) {
            ++landed;
        }
    }
    out.ok = continued && landed == static_cast<int>(out.beats.size());
    out.summary = "playthrough " + std::to_string(landed) + "/" +
                  std::to_string(out.beats.size()) + " beats, save=" +
                  std::to_string(out.saveBytes) + "B, sameHash=" +
                  (reloadOk ? "yes" : "NO") + ", continued=" + (continued ? "yes" : "NO");
    std::filesystem::remove_all(saveDir, ec);
    return out;
}

}  // namespace granadad::render
