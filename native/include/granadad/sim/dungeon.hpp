#pragma once

// PHASE 15 (Lane D) -- THE OUTFALL DUNGEON (docs/design/DUNGEON-DRAFT.md).
//
// Nine rooms on two dry, lit levels baked into content/maps/baked/outfall_dungeon.trojsav
// via the Java TiledWorldImporter (`tools/scripts/gen_outfall_dungeon.py`), entered through
// `dungeon_seam_outfall` once the Drowned Hold reopens `the-outfall` and exited up through
// Merle's lift floor (`dungeon_seam_merles_floor`) after beating Merle for the Ring of Illusion.
//
// PURE INTEGER STATE. Zero bytes hashed or saved while !active(), so every surface run and
// both twin baselines stay byte-identical.

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "granadad/sim/angle.hpp"
#include "granadad/sim/brawl.hpp"
#include "granadad/sim/tile_query.hpp"
#include "granadad/sim/world_hash.hpp"

namespace granadad::sim {

namespace outfall {

inline constexpr std::int32_t kLevel1Band = 9;
inline constexpr std::int32_t kLevel2Band = 8;

inline constexpr std::int32_t kEntryTileX = 47;
inline constexpr std::int32_t kEntryTileY = 42;
/// R3-PLAY: THE FACING YOU LAND ON. The sawn bars drop you two tiles off the
/// Grate Arm's north wall (the room runs 42..52 by 40..50), so SOUTH is the
/// one that looks into the first room -- its whole length, the lamp, and the
/// door to the Junction square at the far end. Every way in (the grate, the
/// direct world, coming to after a level-1 death) lands on it.
inline constexpr Angle kEntryYaw = kFacingSouth;

inline constexpr std::int32_t kStairTileX = 104;
inline constexpr std::int32_t kStairTileY = 60;

inline constexpr std::int32_t kSmugglersX = 66;
inline constexpr std::int32_t kSmugglersY = 58;

inline constexpr std::int32_t kHoldoutX = 94;
inline constexpr std::int32_t kHoldoutY = 58;

inline constexpr std::int32_t kThinFellowX = 60;
inline constexpr std::int32_t kThinFellowY = 58;

inline constexpr std::int32_t kMerleX = 46;
inline constexpr std::int32_t kMerleY = 47;

inline constexpr std::int32_t kExitTileX = 46;
inline constexpr std::int32_t kExitTileY = 44;

// Surface coordinates in docks_surface.trojsav (global = local + 32, 32, 8).
inline constexpr std::int32_t kSurfaceOutfallX = 203;
inline constexpr std::int32_t kSurfaceOutfallY = 59;
// Where the way out actually comes up: Merle's lift floor in K20, his boathouse,
// at the `dungeon_seam_merles_floor` marker (local 87,21 z11).
inline constexpr std::int32_t kMerleFloorX = 119;
inline constexpr std::int32_t kMerleFloorY = 53;
inline constexpr std::int32_t kMerleFloorBand = 19;
inline constexpr std::int32_t kMerleFloorYaw = 0;  // north, up the boathouse
// The open quay apron along the Tarwalk the --epilogue/--credits captures stand on
// (piers, sunset, lanterns). A camera spot, not the exit.
inline constexpr std::int32_t kEndingVistaCameraX = 152;
inline constexpr std::int32_t kEndingVistaCameraY = 59;
inline constexpr std::int32_t kEndingVistaCameraBand = 19;

// G3: 36 -> 48. He's the ward's nemesis and the ember needs him worn to a
// third: two cutlass blows used to do it. Now it's a duel -- four or five
// clean blows under his quicker swing, or a held blow that breaks his guard.
inline constexpr std::int32_t kThinFellowMaxHp = 48;
// G3: 30 -> 40. He's the last door out and he's crew, burn and all; with
// his slower, heavier swing (foeSwingEvery) that's a hard fight, not an
// execution.
inline constexpr std::int32_t kMerleMaxHp = 40;
inline constexpr std::int32_t kReachTiles = 4;

// F2 -- THE FIGHT. Everybody down here who means you harm is a body on a tile:
// it wakes, closes, faces you and swings on its own clock, and it takes the
// player's real blow off the look-ray (VETO 1) at the held grip's reach. Steps
// are the session's 60-a-second movement steps.
//
// G3 -- THE FOOT OF THE STAIR WAS A DEATH TRAP: three knives and a rat woke on
// the stair's last tread, all at once, from every side, and swung every 0.9 s
// each -- a full bar gone in 2.5 s standing still. Now a foe SEES you only in
// front of him (kWakeTiles, the half of the room he's facing), HEARS you only
// close (kHearTiles), and a fight a few tiles off brings the rest in one at a
// time, each a beat behind the last (kRallyTiles, kRallyDelaySteps). He takes
// a beat to turn when he wakes (kFoeNoticeSteps), winds up before his first
// swing (the tell), and swings on his own kind's clock.
/// A foe on its post wakes when he can see you this close on his band
/// (Chebyshev), in the half of the room he's facing.
inline constexpr std::int32_t kWakeTiles = 6;
/// Or hears you this close, whichever way he's facing.
inline constexpr std::int32_t kHearTiles = 2;
/// A fight this close to a foe still on his post brings him in...
inline constexpr std::int32_t kRallyTiles = 4;
/// ...this many steps later, plus the same again for every one already
/// coming, so the pack arrives one at a time.
inline constexpr std::int32_t kRallyDelaySteps = 90;
/// And won't be drawn further than this from its post.
inline constexpr std::int32_t kLeashTiles = 8;
/// Steps between a closing foe's tile moves (a walk, not a sprint).
inline constexpr std::int32_t kFoeStepEvery = 16;
/// The beat a foe takes to turn and draw when he wakes, before his first move.
inline constexpr std::int32_t kFoeNoticeSteps = 30;
/// Steps from coming into reach to the first swing -- the beat you get to
/// raise a guard or step back. Each kind's own cadence is foeSwingEvery().
inline constexpr std::int32_t kFoeWindUpSteps = 36;
/// R3: THE TELL. For the last this-many steps before his swing a foe is
/// visibly drawn back -- the pose the renderer draws for him (actor_instances
/// reads OutfallDungeon::tellOf), and the one thing a player can read to get
/// the guard up in time. Half a second. It sits under kFoeWindUpSteps, so a
/// foe still closing on you never shows it.
///
/// PHASE 15+ (A4): BOTH ARE ON THE DIFFICULTY DIAL. The wind-up and the
/// gentle side of the tell go through the same scaleTellSteps the Gull's
/// wind-ups use; the HARD side of the tell doesn't any more -- feel r2 gave
/// it its own steeper curve (19 steps at +50, 15 at +100; foeTellSteps in
/// dungeon.cpp), so the dial runs two hard curves, the Gull's and this one.
/// A harder dial is a shorter read and a quicker first swing, a gentler one
/// longer. At 0 they're these numbers exactly, and the tell stays under the
/// wind-up at every stop. See foeTellSteps / foeWindUpSteps.
inline constexpr std::int32_t kFoeTellSteps = 30;
/// A HARD blow that lands staggers a foe this long: no swing, no step.
inline constexpr std::int32_t kStaggerSteps = 36;
/// THE THIN FELLOW'S GUARD BROKEN: a hard blow staggers him this long, and in
/// that window Gabri's ember catches him whatever he's got left.
inline constexpr std::int32_t kGuardBrokenSteps = 90;
/// WORN DOWN: at or under this share of his blood (hp * den <= hpMax * num)
/// the ember catches him any time. Steel and fists take him to 1 and no
/// further (he grins); the ember needs a third.
inline constexpr std::int32_t kWornNumerator = 1;
inline constexpr std::int32_t kWornDenominator = 3;
/// R3-PLAY (D5): HIS GUARD ONLY BREAKS ONCE HE'S BLED. A held blow used to
/// break the Thin Fellow's guard at full blood, so one hard swing and the use
/// key ended the duel in a second. Now a hard blow that lands on him while
/// he's above this share of his blood is taken on the blade -- it cuts for
/// half, it doesn't rock him, and the ember's window stays shut. Bleed him to half
/// and the same blow breaks the guard. The ember's precondition itself
/// (worn, or the guard broken) is unchanged; this only says what a broken
/// guard costs.
inline constexpr std::int32_t kGuardBreaksNumerator = 1;
inline constexpr std::int32_t kGuardBreaksDenominator = 2;

// P15+ FEEL -- GUARD, THEN ANSWER. The duel a human can read: he winds (the
// tell), you guard, his blow turns on it and he's OPEN, you strike. The open
// window is the answer's; a blow that lands in it lands double and rocks him.
// The client opens it (OutfallDungeon::openFoe) when a swing meets a raised
// guard, at kAnswerOpenSteps scaled by the dial the way a tell is.
/// Steps a foe stays open after his blow turns on your guard (0.9 s at FAIR):
/// a 250 ms read of the opening and a tap still land well inside it.
inline constexpr std::int32_t kAnswerOpenSteps = 54;
/// The answer that lands rocks him this long: no step, no swing.
inline constexpr std::int32_t kAnswerReelSteps = 30;
/// An answer lands this many times over (the blow he couldn't cover), in Q8:
/// three times at FAIR and gentler, less on the hard half of the dial -- the
/// client sets it (OutfallDungeon::setAnswerScaleQ8), never saved, never
/// hashed. The 250 ms human's table (tests/test_duel_feel.cpp) is tuned off it.
inline constexpr std::int32_t kAnswerDamageQ8 = 768;
/// What it falls to at the top of the dial.
inline constexpr std::int32_t kAnswerDamageAtBrutalQ8 = 512;

// G3 -- RECOVERY BELOW. Two places to lie up while nobody's awake near you:
// a crew bedroll in the Holdout (level 1, up the stair from the Old Stone)
// and the Thin Fellow's own basin in the Parlour. Each mends the sheet and
// costs the clock. A fight on below puts you down at the bedroll, not the
// grate.
inline constexpr std::int32_t kBedrollX = 95;
inline constexpr std::int32_t kBedrollY = 64;
inline constexpr std::int32_t kBasinX = 55;
inline constexpr std::int32_t kBasinY = 54;
/// R3-PLAY (D17): A MEND BEFORE THE FIRST FIGHT. The Junction's rats are the
/// first thing that bites, and the bedroll is past them. The sack
/// in the Grate Arm (set dressed at 43.6, 48.6) is somewhere to lie up the
/// same hour the bedroll gives -- a wait still mends nothing (the owner's
/// SLEEP/WAIT ruling, Tavern::sleepUntil).
inline constexpr std::int32_t kSackingX = 43;
inline constexpr std::int32_t kSackingY = 48;
inline constexpr std::int32_t kRestReachTiles = 2;
/// Nobody awake within this of you, or you don't lie down.
inline constexpr std::int32_t kRestClearTiles = 8;
inline constexpr std::int32_t kBedrollSeconds = 3600;
inline constexpr std::int32_t kBasinSeconds = 1200;
/// The roster's fixed order: the two bosses first, then the Old Stone's
/// sleeve-knives, then the rats.
inline constexpr std::size_t kThinFellowFoe = 0;
inline constexpr std::size_t kMerleFoe = 1;

// F2 -- GABRI'S EMBER (the owner's ruling, 2026-12-10). The MC has no Flame of
// their own (MAGIC-CANON 5.5). Before they go under the grate, Gabri hands
// over a shuttered lantern lit off the Flame; opened on the Thin Fellow, that
// IS the Flame catching him. Nothing else is. The beat is said on its own,
// after the ruled entry line, the once (OutfallDungeon::handOverEmber).
inline constexpr std::string_view kGabriEmberBeat =
    "GABRI'S AT THE BARS. HE PUTS A SHUTTERED LANTERN IN YOUR HAND, LIT OFF THE "
    "FLAME.";
inline constexpr std::string_view kGabriEmberLine = "FOR THE THIN FELLOW. OPEN IT IN HIS FACE.";

}  // namespace outfall

struct DungeonRoomDef {
    std::int32_t id = 0;
    std::string name;
    std::int32_t x0 = 0;
    std::int32_t y0 = 0;
    std::int32_t x1 = 0;
    std::int32_t y1 = 0;
    std::int32_t band = 0;
};

struct DungeonClueDef {
    std::string id;
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t band = 0;
    std::string line;
};

class OutfallDungeonRaws {
public:
    [[nodiscard]] static OutfallDungeonRaws load(const std::filesystem::path& contentDir);
    [[nodiscard]] static OutfallDungeonRaws fromJson(std::string_view json);

    [[nodiscard]] bool loaded() const noexcept { return !rooms_.empty(); }
    [[nodiscard]] const std::string& entryLine() const noexcept { return entryLine_; }
    [[nodiscard]] const std::string& smugglersLine() const noexcept { return smugglersLine_; }
    [[nodiscard]] const std::string& holdoutLine() const noexcept { return holdoutLine_; }
    [[nodiscard]] const std::string& thinFellowOpen() const noexcept { return thinFellowOpen_; }
    [[nodiscard]] const std::string& thinFellowEscape() const noexcept { return thinFellowEscape_; }
    [[nodiscard]] const std::string& tamSkinLine() const noexcept { return tamSkinLine_; }
    [[nodiscard]] const std::string& merleOpen() const noexcept { return merleOpen_; }
    [[nodiscard]] const std::string& merleDefeated() const noexcept { return merleDefeated_; }
    [[nodiscard]] const std::string& exitLockedLine() const noexcept { return exitLockedLine_; }
    [[nodiscard]] const std::string& exitLine() const noexcept { return exitLine_; }
    /// F1: the lift won't take you out while the Thin Fellow is still down here.
    [[nodiscard]] const std::string& exitUnfinishedLine() const noexcept {
        return exitUnfinishedLine_;
    }
    /// F1: the grate once you've come out through Merle's floor.
    [[nodiscard]] const std::string& grateSealedLine() const noexcept { return grateSealedLine_; }
    /// F1: climbing back up the sawn bars, out the way you came in.
    [[nodiscard]] const std::string& grateUpLine() const noexcept { return grateUpLine_; }
    [[nodiscard]] const std::vector<DungeonRoomDef>& rooms() const noexcept { return rooms_; }
    [[nodiscard]] const std::vector<DungeonClueDef>& clues() const noexcept { return clues_; }

private:
    std::string entryLine_;
    std::string smugglersLine_;
    std::string holdoutLine_;
    std::string thinFellowOpen_;
    std::string thinFellowEscape_;
    std::string tamSkinLine_;
    std::string merleOpen_;
    std::string merleDefeated_;
    std::string exitLockedLine_;
    std::string exitLine_;
    std::string exitUnfinishedLine_;
    std::string grateSealedLine_;
    std::string grateUpLine_;
    std::vector<DungeonRoomDef> rooms_;
    std::vector<DungeonClueDef> clues_;
};

[[nodiscard]] std::filesystem::path outfallDungeonRawsPath(const std::filesystem::path& contentDir);

enum class DungeonBossState : std::uint8_t {
    Waiting = 0,
    Fighting = 1,
    Settled = 2,
};

/// R3-PLAY: THE ONE ANSWER TO "WHAT IS THE USE KEY ON, DOWN HERE". What
/// interactAt / examineAt would act on from a tile, asked read-only, so the
/// reticle's prompt (Session::resolveInteract) and the key name the same
/// thing by construction -- they used to walk two copies of the order with
/// two different reaches (the prompt Manhattan, the sim Chebyshev), and a
/// press five tiles off the Thin Fellow's table confronted him under a
/// prompt that said LOOK.
enum class DungeonSpot : std::uint8_t {
    None = 0,
    Smugglers = 1,
    Holdout = 2,
    ThinFellow = 3,
    LiftFloor = 4,
    Merle = 5,
    TamSkin = 6,
    Clue = 7,
};

struct DungeonSpotAt {
    DungeonSpot spot = DungeonSpot::None;
    /// The clue's index when spot is Clue, else -1.
    std::int32_t clue = -1;
};

struct DungeonActionResult {
    bool handled = false;
    std::string line;
    std::string grantItemId;
    bool closedCase = false;
    bool exitedDungeon = false;
};

// --- F2: the fight ------------------------------------------------------------

/// Who's down here with a blade or teeth. Append-only.
enum class DungeonFoeKind : std::uint8_t {
    ThinFellow = 0,
    Merle = 1,
    SleeveKnife = 2,
    Rat = 3,
};

/// What caught a foe. Append-only. A HAND is any swing -- steel, cudgel or
/// fist. THE FLAME is Gabri's ember opened on him (openEmberOn), and nothing
/// else. A LINK is a harmful crafting of the Source bridged onto him -- sting,
/// scald -- and like every link it floors at 1 and never kills.
enum class DungeonHit : std::uint8_t {
    Hand = 0,
    Flame = 1,
    Link = 2,
};

/// One body in the fight. Position in whole tiles, the ward's own grain.
struct DungeonFoe {
    DungeonFoeKind kind = DungeonFoeKind::Rat;
    std::string name;
    std::int32_t postX = 0;
    std::int32_t postY = 0;
    std::int32_t band = 0;
    std::int32_t x = 0;
    std::int32_t y = 0;
    Angle facing = 0;
    std::int32_t hp = 1;
    std::int32_t hpMax = 1;
    Weapon weapon = Weapon::Fists;
    Intent intent = Intent::Subdue;
    bool awake = false;
    /// Down for good (or, for the Thin Fellow, gone through the gap).
    bool down = false;
    std::int32_t swingIn = 0;
    std::int32_t stepIn = 0;
    std::uint32_t swingSeq = 0;
    /// G3: steps left reeling from a hard blow -- no swing, no step. On the
    /// Thin Fellow it's his guard broken, the ember's window.
    std::int32_t staggerIn = 0;
    /// G3: asleep on his post but he's heard the fight; he comes when this
    /// runs out (0 = he hasn't).
    std::int32_t rallyIn = 0;
    /// P15+ FEEL: steps left OPEN after his blow turned on the MC's guard --
    /// the answer's window (kAnswerOpenSteps). Saved (OD version 5).
    std::int32_t openIn = 0;
};

/// R3: what a foe LOOKS like he's doing -- the player-visible half of his
/// state, all a player (or a bot playing fair) gets to read. Not hashed, not
/// saved: it's a pure function of DungeonFoe. Append-only.
enum class FoeTell : std::uint8_t {
    /// Down for good, or gone through the gap.
    Down = 0,
    /// Asleep on his post.
    Posted = 1,
    /// Up, guard up, closing or circling -- no swing coming yet.
    Ready = 2,
    /// Drawn back for the blow (kFoeTellSteps before it lands).
    WindUp = 3,
    /// Rocked by a hard blow: no swing, no step.
    Reeling = 4,
    /// P15+ FEEL: his blow turned on your guard and he's open -- the answer's
    /// window (DungeonFoe::openIn).
    Open = 5,
};
/// PHASE 15+ (A4): the tell and the wind-up at a dial (kFoeTellSteps and
/// kFoeWindUpSteps at 0, to the step).
[[nodiscard]] std::int32_t foeTellSteps(std::int32_t dial) noexcept;
[[nodiscard]] std::int32_t foeWindUpSteps(std::int32_t dial) noexcept;
/// The pose at difficulty `dial` (0, the tuned game, unless said).
[[nodiscard]] FoeTell foeTellOf(const DungeonFoe& foe, std::int32_t dial = 0) noexcept;

/// G3: each kind's own swing clock, in steps. The knives are quick and many,
/// Merle's cudgel is slow and heavy, the Thin Fellow is quicker than his crew.
[[nodiscard]] constexpr std::int32_t foeSwingEvery(DungeonFoeKind kind) noexcept {
    switch (kind) {
        case DungeonFoeKind::ThinFellow:
            // R3-PLAY (D5): 90, was 72. His guard now holds above half blood,
            // so the duel runs to several exchanges -- and at 72 a fresh MC
            // reading every tell still bled out before the ember was ready.
            // A beat between his blows long enough to read the tell, guard,
            // and answer with a tap.
            return 90;
        case DungeonFoeKind::Merle:
            return 96;
        case DungeonFoeKind::SleeveKnife:
            return 90;
        case DungeonFoeKind::Rat:
            return 66;
    }
    return 90;
}

/// G3: the Thin Fellow is worn down -- the ember catches him any time now.
[[nodiscard]] constexpr bool thinFellowWorn(std::int32_t hp, std::int32_t hpMax) noexcept {
    return hp * outfall::kWornDenominator <= hpMax * outfall::kWornNumerator;
}

/// R3-PLAY (D5): a hard blow landing now would break the Thin Fellow's guard.
[[nodiscard]] constexpr bool thinFellowGuardBreaks(std::int32_t hp, std::int32_t hpMax) noexcept {
    return hp * outfall::kGuardBreaksDenominator <= hpMax * outfall::kGuardBreaksNumerator;
}

/// R3-PLAY (D1): THE SWING'S SHAPE IS THE FOE'S SHAPE. A foe swings at you
/// when your position is within kMeleeReach of his tile centre on BOTH axes
/// (Chebyshev, stepFoes). The player's blow used to need the foe on a
/// half-tile-wide ray -- so a foe on the diagonal (362 Q8 off) could cut you
/// and never be cut back. Now the player reaches the same square
/// neighbourhood, at the held grip's reach, in front of him: the foe's centre
/// must lie ahead (along > 0) and inside this cone either side of the look
/// (|perp| * kSwingConeDen <= along * kSwingConeNum: 45 degrees, the half of
/// the world in front of your face -- so facing a foe square on, the two on
/// his diagonals are in it too, as they are for him, and nothing behind).
inline constexpr std::int64_t kSwingConeNum = 1;
inline constexpr std::int64_t kSwingConeDen = 1;
/// P15+ FEEL (c23): AT YOUR FEET. A foe whose tile centre is this close (Q8
/// Chebyshev, about five eighths of a tile) is in the swing whatever the
/// cone says, unless he's more than kAtFeetBehindQ8 behind the look -- a rat
/// under the frame used to bite and bite and every swing said NOBODY IN
/// REACH.
inline constexpr std::int64_t kAtFeetQ8 = 160;
inline constexpr std::int64_t kAtFeetBehindQ8 = 48;

/// A swing a foe threw this step; the roll is its own, and the client lands
/// it on the player's sheet (Tavern::takeStreetBlow) -- the guard, the floor,
/// the defeat seam.
struct DungeonFoeSwing {
    std::size_t foe = 0;
    std::uint64_t roll = 0;
};

class OutfallDungeon {
public:
    void bind(const OutfallDungeonRaws& raws) noexcept { raws_ = &raws; }

    /// Enters through the cut grate; returns the ruled entry line, alone.
    [[nodiscard]] std::string enter();
    /// G1: Gabri puts the ember in your hand -- true the once it's handed
    /// (not held, not spent), false every time after. The caller says his
    /// beat on its own, after the ruled line has had its moment.
    [[nodiscard]] bool handOverEmber() noexcept;
    /// Updates visited-room mask for (x, y, band) and returns room name (empty if outside).
    [[nodiscard]] std::string_view visit(std::int32_t x, std::int32_t y, std::int32_t band) noexcept;
    [[nodiscard]] std::string_view roomNameAt(std::int32_t x, std::int32_t y,
                                              std::int32_t band) const noexcept;

    /// R3-PLAY: what interactAt would act on from here (None, or one of
    /// Smugglers..Merle), in its own order and at its own reach.
    [[nodiscard]] DungeonSpotAt interactSpotAt(std::int32_t x, std::int32_t y,
                                               std::int32_t band) const noexcept;
    /// R3-PLAY: what examineAt would read from here (None, TamSkin or Clue).
    [[nodiscard]] DungeonSpotAt examineSpotAt(std::int32_t x, std::int32_t y,
                                              std::int32_t band) const noexcept;
    /// Examine nearby clue (d1..d6) or Tam Sedge's shed skin after the Thin Fellow escapes.
    [[nodiscard]] DungeonActionResult examineAt(std::int32_t x, std::int32_t y, std::int32_t band);
    /// Interact with smugglers, holdout, Thin Fellow, Merle, or Merle's lift-floor exit.
    [[nodiscard]] DungeonActionResult interactAt(std::int32_t x, std::int32_t y, std::int32_t band);
    // --- F2: the fight ---
    [[nodiscard]] const std::vector<DungeonFoe>& foes() const noexcept { return foes_; }
    /// R3: foe `foe`'s tell (foeTellOf), Down for an index out of range.
    [[nodiscard]] FoeTell tellOf(std::size_t foe) const noexcept {
        return foe < foes_.size() ? foeTellOf(foes_[foe], difficulty_) : FoeTell::Down;
    }
    /// PHASE 15+ (A4): the difficulty dial the foes' tells and wind-ups are
    /// read at. The Session keeps it in step with the Tavern's own dial (the
    /// one the hash folds, so it isn't hashed or saved again here); 0 is the
    /// tuned fight to the step.
    void setDifficulty(std::int32_t dial) noexcept;
    [[nodiscard]] std::int32_t difficulty() const noexcept { return difficulty_; }
    /// The foe on the player's look-ray within `reachQ8` -- WardPopulation::
    /// sightlineTarget's projection exactly (along and perp in Q16 >> 16, half
    /// a cell either side, nearest along wins) -- or -1. Facing decides it.
    [[nodiscard]] std::int32_t foeOnLine(std::int32_t xQ8, std::int32_t yQ8, std::int32_t band,
                                         Angle yaw, std::int32_t reachQ8,
                                         std::int64_t* alongOut = nullptr) const noexcept;
    /// R3-PLAY (D1): the foe the player's swing reaches -- the one on the
    /// look-ray first (foeOnLine), else the one in the foes' own square
    /// neighbourhood (Chebyshev <= reachQ8 from his tile centre) inside the
    /// facing cone (kSwingConeNum / kSwingConeDen) that sits nearest the
    /// crosshair -- or -1. Whatever can swing at you from in front, you can
    /// swing back at.
    [[nodiscard]] std::int32_t foeInSwing(std::int32_t xQ8, std::int32_t yQ8, std::int32_t band,
                                          Angle yaw, std::int32_t reachQ8) const noexcept;
    /// The sheet strike() reads, for the player's blow and for the foe's own.
    [[nodiscard]] Fighter foeSheet(std::size_t foe) const noexcept;
    /// A blow or a link landed on foe `foe`, leaving `hpAfter` by the arithmetic.
    /// The rules live here: steel, fists and links can't finish the Thin
    /// Fellow; a link never kills anybody (MAGIC-CANON); Merle down frees the
    /// lift and drops the ring. DungeonHit::Flame here is openEmberOn's.
    /// Returns the event line, the drop and the case close, if any.
    /// G3: `hard` is the player's held swing -- if it lands it staggers him
    /// (kStaggerSteps; on the Thin Fellow it breaks his guard, the ember's
    /// window). A blow on a foe who never saw you coming lands twice over.
    [[nodiscard]] DungeonActionResult landOnFoe(std::size_t foe, std::int32_t hpAfter,
                                                DungeonHit hit, bool hard = false);
    /// Gabri's ember opened on foe `foe`. On the Thin Fellow in the fight
    /// that IS the Flame catching him: the ember's spent, he sheds Tam Sedge
    /// and goes through the gap south, marked, and the case closes. Not held,
    /// not him, or not fighting yet: nothing happens (handled false).
    /// G3: and only once he's WORN DOWN (thinFellowWorn) or his guard's
    /// broken (staggerIn). Fresh, he knocks the shutter to: a line, his free
    /// swing, and the ember stays held (handled, nothing spent).
    [[nodiscard]] DungeonActionResult openEmberOn(std::size_t foe);
    /// P15+ FEEL: foe `foe`'s blow just turned on the MC's raised guard -- he's
    /// OPEN for `steps` (the answer's window). Not a rat (teeth don't turn on
    /// a guard), not one who's down or asleep. True when it opened him.
    bool openFoe(std::size_t foe, std::int32_t steps) noexcept;
    /// P15+ FEEL: the last blow landOnFoe took was an answer (it came in the
    /// open, landed double and rocked him). Read by the client for the
    /// feedback; reset by every landOnFoe.
    [[nodiscard]] bool lastBlowAnswered() const noexcept { return lastBlowAnswered_; }
    /// P15+ FEEL: how many times over an answer lands, Q8 (kAnswerDamageQ8
    /// by default). Presentation-side tuning off the dial: never saved,
    /// never hashed -- the client sets it every step.
    void setAnswerScaleQ8(std::int32_t q8) noexcept { answerScaleQ8_ = q8 < 256 ? 256 : q8; }
    [[nodiscard]] std::int32_t answerScaleQ8() const noexcept { return answerScaleQ8_; }
    /// G3: the ember would catch him right now (worn down or guard broken).
    [[nodiscard]] bool emberWouldCatch() const noexcept;
    /// One movement step of everybody awake: wake, face, close, swing. The
    /// swings thrown come back for the client to land. G3: `sneaking` is the
    /// MC crouched -- a crouched step makes no sound, so only sight wakes.
    [[nodiscard]] std::vector<DungeonFoeSwing> stepFoes(const TileQuery& tiles,
                                                        std::int32_t playerXQ8,
                                                        std::int32_t playerYQ8,
                                                        std::int32_t band,
                                                        bool sneaking = false);
    /// The MC went down: everybody still up goes back to their post and
    /// settles. G3: the dead stay dead and the knives keep their wounds, so a
    /// death never undoes a room you cleared; the two bosses get their breath
    /// back (full blood, back to talking first), so neither duel can be won by
    /// dying at it.
    void foesStandDown() noexcept;
    /// G3: somebody awake down here within `tiles` of (x, y) on `band`.
    [[nodiscard]] bool foeAwakeNear(std::int32_t x, std::int32_t y, std::int32_t band,
                                    std::int32_t tiles) const noexcept;
    /// G3: the bedroll (level 1) or the basin (level 2) is at hand.
    [[nodiscard]] static bool atBedroll(std::int32_t x, std::int32_t y,
                                        std::int32_t band) noexcept;
    [[nodiscard]] static bool atBasin(std::int32_t x, std::int32_t y, std::int32_t band) noexcept;
    /// R3-PLAY (D17): the Grate Arm's sacking (level 1) is at hand.
    [[nodiscard]] static bool atSacking(std::int32_t x, std::int32_t y,
                                        std::int32_t band) noexcept;

    [[nodiscard]] bool entered() const noexcept { return entered_; }
    [[nodiscard]] std::uint32_t roomsSeenMask() const noexcept { return roomsSeenMask_; }
    [[nodiscard]] std::uint32_t cluesReadMask() const noexcept { return cluesReadMask_; }
    [[nodiscard]] DungeonBossState thinFellowState() const noexcept { return thinFellow_; }
    [[nodiscard]] std::int32_t thinFellowHp() const noexcept {
        return foes_[outfall::kThinFellowFoe].hp;
    }
    [[nodiscard]] DungeonBossState merleState() const noexcept { return merle_; }
    [[nodiscard]] std::int32_t merleHp() const noexcept { return foes_[outfall::kMerleFoe].hp; }
    [[nodiscard]] bool sleeveKnifeDropped() const noexcept { return sleeveKnifeDropped_; }
    [[nodiscard]] bool ringDropped() const noexcept { return ringDropped_; }
    [[nodiscard]] bool exitedThroughMerle() const noexcept { return exitedThroughMerle_; }
    /// F2: Gabri's ember is in the MC's hand (handed over at enter()).
    [[nodiscard]] bool emberHeld() const noexcept { return emberHeld_; }
    /// F2: the ember was used and the Thin Fellow escaped through it -- the
    /// one flag the escape staging and the HUD read.
    [[nodiscard]] bool emberSpent() const noexcept { return emberSpent_; }
    [[nodiscard]] bool active() const noexcept;

    void hashInto(HashSink& sink) const;
    void encodeSave(std::vector<std::uint8_t>& out) const;
    [[nodiscard]] bool decodeSave(std::span<const std::uint8_t> in);

private:
    const OutfallDungeonRaws* raws_ = nullptr;
    bool entered_ = false;
    std::uint32_t roomsSeenMask_ = 0;
    std::uint32_t cluesReadMask_ = 0;
    bool smugglersSpoken_ = false;
    bool holdoutSpoken_ = false;
    DungeonBossState thinFellow_ = DungeonBossState::Waiting;
    DungeonBossState merle_ = DungeonBossState::Waiting;
    bool sleeveKnifeDropped_ = false;
    bool ringDropped_ = false;
    bool exitedThroughMerle_ = false;
    // F2: Gabri's ember -- held from the grate, spent on the Thin Fellow.
    bool emberHeld_ = false;
    /// PHASE 15+ (A4): see setDifficulty. Never hashed or saved here.
    std::int32_t difficulty_ = 0;
    bool emberSpent_ = false;
    // P15+ FEEL: the last landOnFoe was an answer. Feedback only -- not
    // hashed, not saved, rewritten by the next blow.
    bool lastBlowAnswered_ = false;
    std::int32_t answerScaleQ8_ = outfall::kAnswerDamageQ8;
    // F2: the bosses' hit points live on their rows here.
    [[nodiscard]] static std::vector<DungeonFoe> castFoes();
    [[nodiscard]] bool foesStirred() const noexcept;
    std::vector<DungeonFoe> foes_ = castFoes();
};

}  // namespace granadad::sim
