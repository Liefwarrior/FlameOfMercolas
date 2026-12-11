#pragma once

// PAID PASSAGE -- the one way to get across the ward without walking it.
//
// The owner's ruling (PHASE-15-HANDOFF.md, Phase 15+ ruling 4): "Fast travel
// is PAID PASSAGE only. A boat or cart between known places, with a fare and
// travel hours. No click-anywhere fast travel."
//
// So this is not a teleport with a price tag. It's a hire: a waterman rows you
// from one stair to another, a carter lets you ride the back of his dray along
// his round. Both are the ward's own trades (DOCKS-GAZETTEER K20 "Boathouse
// and waterman's hire"; the carter rounds of section 2.7), so the stages are
// where those trades already stop, read from raws/passage/stages.json.
//
// WHAT THIS FILE IS: the rules, as plain integer functions over plain data.
// Where the stages are, what a leg costs in coin and hours, and every reason a
// hand says no. It touches no world state and hashes nothing -- Session spends
// the quote (the clock, the purse, the body) only when the player confirms
// one, so the twin baselines can't see this file unless passage is used.
//
// Integers only. No floats, no std::unordered_*. Append-only enums.

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace granadad::sim {

/// How a leg is made. Append-only: a mode is written into nothing yet, but the
/// rule holds for every enum in the sim.
enum class PassageMode : std::uint8_t {
    /// A waterman's boat, stair to stair across the harbour.
    Boat = 0,
    /// The back of a carter's dray, along his round.
    Cart = 1,
};
inline constexpr std::size_t kPassageModeCount = 2;

/// "boat", "cart" -- the raws' spelling.
[[nodiscard]] std::string_view passageModeSymbol(PassageMode mode) noexcept;
[[nodiscard]] bool passageModeFromSymbol(std::string_view symbol, PassageMode& out) noexcept;

/// One place a hand will take you on, and put you down. A boat stage only
/// trades with boat stages, a cart stage with cart stages.
struct PassageStage {
    std::string id;
    /// The ward map's own place name, exactly as the .tmx authored it -- the
    /// map cursor and the stage are matched on it.
    std::string place;
    PassageMode mode = PassageMode::Boat;
    /// Where you stand to board, and where you're set down. World tiles.
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t band = 0;
    /// Who runs it, in the city register: "A WATERMAN AT MERLE'S STAIR".
    std::string hand;
};

/// The coin and the clock for one mode. Whole numbers only.
///   fare  = fareBase  + tiles / farePerTiles
///   hours = hoursBase + tiles / hoursPerTiles
/// `tiles` is the Chebyshev distance between the two stands. The divisions
/// truncate: a short hop costs the base and no more.
struct PassageRule {
    std::int32_t fareBase = 1;
    std::int32_t farePerTiles = 40;
    std::int32_t hoursBase = 1;
    std::int32_t hoursPerTiles = 100;
};

/// The stages and the rules, off raws/passage/stages.json.
class PassageRaws {
public:
    [[nodiscard]] static PassageRaws load(const std::filesystem::path& contentDir);
    [[nodiscard]] static PassageRaws fromJson(std::string_view json);

    [[nodiscard]] bool loaded() const noexcept { return !stages_.empty(); }
    [[nodiscard]] const std::vector<PassageStage>& stages() const noexcept { return stages_; }
    [[nodiscard]] const PassageRule& rule(PassageMode mode) const noexcept;
    /// What the raws got wrong, one line each. A row with a problem is dropped.
    [[nodiscard]] const std::vector<std::string>& warnings() const noexcept { return warnings_; }

    /// The stage set at this ward-map place name, or -1.
    [[nodiscard]] int stageAtPlace(std::string_view place) const noexcept;

    /// For tests: a table built by hand.
    void addStage(PassageStage stage) { stages_.push_back(std::move(stage)); }
    void setRule(PassageMode mode, PassageRule rule) noexcept;

private:
    std::vector<PassageStage> stages_;
    PassageRule rules_[kPassageModeCount]{};
    std::vector<std::string> warnings_;
};

[[nodiscard]] std::filesystem::path passageRawsPath(const std::filesystem::path& contentDir);

/// How far you have to be from a stand to hail its hand, Chebyshev, tiles.
inline constexpr std::int32_t kPassageHailTiles = 4;
/// ...and how far off the stand's own band.
inline constexpr std::int32_t kPassageHailBands = 1;

/// The stage whose stand (x, y, band) is within hail of this tile, nearest
/// first (ties by table order), or -1.
[[nodiscard]] int passageStageInHail(const PassageRaws& raws, std::int32_t x, std::int32_t y,
                                     std::int32_t band) noexcept;

/// The nearest stage of `mode` to this tile, by Chebyshev distance (ties by
/// table order), or -1 when the table has none of that mode. What the refusal
/// names when you ask for a boat from the middle of the street.
[[nodiscard]] int passageNearestStage(const PassageRaws& raws, PassageMode mode, std::int32_t x,
                                      std::int32_t y) noexcept;

/// The price of one leg.
struct PassageQuote {
    /// False when there is no such leg (a stage to itself, a boat to a cart
    /// stand, an index out of the table).
    bool exists = false;
    PassageMode mode = PassageMode::Boat;
    std::int32_t tiles = 0;
    std::int32_t fare = 0;
    std::int32_t hours = 0;
};

[[nodiscard]] PassageQuote passageQuote(const PassageRaws& raws, int from, int to) noexcept;

/// Every reason a hand says no, in the order they're asked. Append-only.
enum class PassageRefusal : std::uint8_t {
    None = 0,
    /// Under the ward. No boat, no cart, no stage.
    Underground,
    /// Fists up, a blade out, somebody hostile in reach.
    InCombat,
    /// Wearing a face the hands won't carry (see passageRefusal's note).
    Guise,
    /// The destination isn't a stage at all.
    NotAStage,
    /// Not standing at a stage.
    NoStageHere,
    /// Already standing at it.
    AlreadyHere,
    /// A boat stage asked for a cart stand, or the other way round.
    WrongMode,
    /// The destination isn't a place you know -- you can't ask to be rowed
    /// somewhere you've never heard of.
    Unknown,
    /// Not enough coin for the fare.
    Broke,
};

/// Everything the refusal reads, gathered by the caller.
struct PassageAsk {
    /// The stage you're standing at (passageStageInHail), or -1.
    int from = -1;
    /// The stage you asked for, or -1 when the place has none.
    int to = -1;
    std::int32_t coin = 0;
    bool underground = false;
    bool inCombat = false;
    /// The presented face is one the Watch counts as its own
    /// (Tavern::presentedWatchKin).
    bool watchKin = false;
    /// The destination's place is known: stood in, or named by a heard lead.
    bool destinationKnown = false;
};

/// THE ONE ORDER, so the page and the key never disagree about which reason
/// they print. Underground first (there is no stage to talk to), then the
/// fight, then the face, then the geography (is it a stage, are you at one,
/// are you at it already, does your hand go there, do you know it), then the
/// purse last -- being broke is the one refusal worth telling a player who
/// could otherwise go.
///
/// THE FACE (the canon pick, LANE-NOTES.md Q2): the watermen and carters are
/// the ward's quiet freight -- Merle's boathouse is "smuggler infrastructure:
/// false floor, night tide-runs" (DOCKS-GAZETTEER K20), Carter Weyland "knows
/// the weight of every crate -- including the ones he was paid not to weigh"
/// (gazetteer, the notables table), and the Watch's own idle is "check carts
/// at the Rise chokepoint". Nobody on either trade gives the Watch a ride. So
/// a face the Watch counts as kin (the Ring's watchman) is refused; every
/// other face, and your own, pays like anybody.
[[nodiscard]] PassageRefusal passageRefusal(const PassageRaws& raws, const PassageAsk& ask) noexcept;

/// The refusal as the hand says it, in the city register. `mode` is the
/// stage's (the one you stand at, or the one asked for), so a boat refusal
/// sounds like the water. None answers empty.
[[nodiscard]] std::string passageRefusalLine(PassageRefusal refusal, PassageMode mode,
                                             std::string_view nearestStage);

/// "6 C" -- the purse's own unit, as the HUD prints it.
[[nodiscard]] std::string passageFareText(std::int32_t fare);
/// "1 HOUR", "3 HOURS".
[[nodiscard]] std::string passageHoursText(std::int32_t hours);

}  // namespace granadad::sim
