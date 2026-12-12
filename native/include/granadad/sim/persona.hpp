#pragma once

// THE RING OF ILLUSION, AND THE FACE THE STREET SEES. Phase 15, lane R.
//
// The Persona seam (DECISIONS 2026-07-12, the Identity row): a body carries a
// TRUE identity and a PRESENTED one, the presented one defaults to the true
// one, every social system reads the presented one, and the Flame can see
// through it. Until now that seam was one bool (playerPresentsAsWielder) that
// nothing ever set. The owner's ruling of 2026-12-10 (REMAN-ARTIFACTS.md
// section 9) gives it its first real user: a Reman ring that wraps the wearer
// in a generic face -- a dockhand, a watchman, a priest of the Flame or a
// shopkeeper.
//
// WHAT THIS FILE IS. The rules and the state, nothing that draws:
//
//   GUISE        the four faces (and None, which is the MC's own).
//   GUISE TABLE  content/raws/persona/guises.json -- what each face is called,
//                what the ring says when you pick it, which acts FIT it, whether
//                the Watch frisks it, and how the street makes way for it. Data,
//                not branches: a new face or a re-ruled act is a raws edit.
//   PERSONA      the player's presented face, plus what the Watch has heard
//                about each face (its own heat, cooling like the ledger's), plus
//                how many times the illusion has been broken.
//   THE VERDICT  judgeAct(): for one act, witnessed or not, who the report goes
//                against (nobody, the face, or the man under it) and whether the
//                illusion drops.
//
// THE TWO BREAKS, the owner's ruling verbatim in rule form:
//   - THE FLAME'S PIERCE. A priest of the Flame (and the Wielder) sees the true
//     man under any face. Being SEEN by one costs nothing -- a priest walking
//     past doesn't shout -- but a crime a priest witnesses is reported against
//     the true man, and the face drops.
//   - OUT OF CHARACTER. An act that doesn't fit the face, done in front of a
//     witness, drops it: a dockhand picking a lock, a watchman lifting a purse.
//     An act that DOES fit is reported against the face, and the MC walks away
//     clean when he takes the ring off.
// People who KNOW the MC don't see through it. Nothing here reads a ledger of
// acquaintances, on purpose.
//
// IT'S A VERB, NEVER A STAT. The ring adds no number to any roll. No cost past
// its rarity (the owner dropped R3's cold-room refill).
//
// THE BASELINES DON'T MOVE. A Persona that's never been worn hashes zero bytes
// (hashInto writes nothing until active()), and the twin workloads never put
// the ring on.
//
// INTEGERS ONLY. Append-only enums. Little-endian codec, atomic decode.

#include <array>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "granadad/sim/crime.hpp"
#include "granadad/sim/world_hash.hpp"

namespace granadad::sim {

// ---------------------------------------------------------------------------
// the faces
// ---------------------------------------------------------------------------

/// The presented face. Append-only: the ordinal is hashed and saved. None is
/// the MC's own face -- no illusion up.
enum class Guise : std::uint8_t {
    None = 0,
    /// A hand off the quays: a serf, a docker, nobody.
    Dockhand = 1,
    /// A Militia watchman, mace and all.
    Watchman = 2,
    /// A priest of the Flame.
    Priest = 3,
    /// Somebody who keeps a counter.
    Shopkeeper = 4,
    /// One of the Skyrunners off the roofs: the face a wire in a lock fits
    /// (PICK), which no other face carries.
    Skyrunner = 5,
};
inline constexpr std::size_t kGuiseCount = 6;
/// How many faces there were before the Skyrunner, for a save from then.
inline constexpr std::size_t kGuiseCountV1 = 5;

/// The raws' spelling: "none", "dockhand", "watchman", "priest", "shopkeeper",
/// "skyrunner".
[[nodiscard]] std::string_view guiseSymbol(Guise guise) noexcept;
[[nodiscard]] bool guiseFromSymbol(std::string_view symbol, Guise& out) noexcept;

/// What a body DOES that a face can or can't carry. The six crimes in
/// crime.hpp's own order, then the three acts that aren't on that list.
/// Append-only.
enum class GuiseAct : std::uint8_t {
    Lift = 0,
    Burgle = 1,
    Smuggle = 2,
    Fence = 3,
    Extort = 4,
    RoofRun = 5,
    /// A landed blow under brawl or lethal rules that didn't kill.
    Brawl = 6,
    /// A blade out where the Watch told you to put it away.
    Steel = 7,
    /// A body that won't get up. Fits no face, ever.
    Killing = 8,
    /// R3: a wire in somebody else's lock -- beginPick, every probe after.
    /// The owner's own example of the ring breaking is "a dockhand who picks
    /// locks" (REMAN-ARTIFACTS section 9), and no face in guises.json carries
    /// it: a watchman doesn't pick a lock (he's "a watchman who steals"), and
    /// neither does a priest or a shopkeeper. Nothing at all when nobody sees.
    Pick = 9,
};
inline constexpr std::size_t kGuiseActCount = 10;

/// "lift", "burgle", ... "killing" -- the raws' spelling.
[[nodiscard]] std::string_view guiseActSymbol(GuiseAct act) noexcept;
[[nodiscard]] bool guiseActFromSymbol(std::string_view symbol, GuiseAct& out) noexcept;
/// The act a crime is. One to one, in order.
[[nodiscard]] constexpr GuiseAct guiseActOf(Crime crime) noexcept {
    return static_cast<GuiseAct>(static_cast<std::uint8_t>(crime));
}

/// How the street makes way for a face. Append-only.
enum class StreetPosture : std::uint8_t {
    /// Nobody steps aside for a dockhand.
    None = 0,
    /// THE STREET PARTING: people keep a step off him. The Watch's own.
    Part = 1,
    /// REVERENCE: the street parts AND bows its head. The Flame's.
    Revere = 2,
};
[[nodiscard]] std::string_view streetPostureSymbol(StreetPosture posture) noexcept;
[[nodiscard]] bool streetPostureFromSymbol(std::string_view symbol, StreetPosture& out) noexcept;

/// Who's looking. The pierce is a property of the eyes, not of the face.
enum class Seer : std::uint8_t {
    /// Anybody without the Flame in them -- the Watch included.
    Stranger = 0,
    /// A priest of the Flame.
    Priest = 1,
    /// The Wielder. Not in the world yet (the companion seam ships empty), so
    /// this is the seam the day Gabri walks the quay beside you.
    Wielder = 2,
};
/// The pierce, ruled: priests and the Wielder see the true man.
[[nodiscard]] constexpr bool seesTrue(Seer seer) noexcept {
    return seer == Seer::Priest || seer == Seer::Wielder;
}

// ---------------------------------------------------------------------------
// the table
// ---------------------------------------------------------------------------

/// One face, out of the raws.
struct GuiseRow {
    Guise guise = Guise::None;
    /// What the pack and the HUD call it: "WATCHMAN".
    std::string name;
    /// What the ring says when you take this face. Caps, the street's voice.
    std::string line;
    /// Bit i set: GuiseAct(i) fits this face.
    std::uint32_t fits = 0;
    /// Whether the Watch frisks this face for a sack. A watchman doesn't turn
    /// out a brother's pockets, and nobody turns out a priest's.
    bool frisked = true;
    /// Whether the Watch counts this face as one of its own: it doesn't close
    /// on him for a blow or a blade (a killing it still does).
    bool watchKin = false;
    StreetPosture posture = StreetPosture::None;
};

/// content/raws/persona/guises.json, then guises_extra.json's faces after it
/// (the raws are add-only, so a new face comes in its own file). Tolerant, never throwing: a missing or
/// half-typed file is an empty table, and an empty table means the ring has
/// no faces to give -- the game boots exactly as before.
class GuiseTable {
public:
    [[nodiscard]] static GuiseTable load(const std::filesystem::path& contentDir);
    [[nodiscard]] static GuiseTable fromJson(std::string_view json);
    /// Another file's faces after these: its "guises" only, a face already
    /// here is refused as listed twice. Returns how many it added.
    std::size_t addJson(std::string_view json);

    [[nodiscard]] bool loaded() const noexcept { return !rows_.empty(); }
    /// The row for a face, or nullptr (always nullptr for None).
    [[nodiscard]] const GuiseRow* row(Guise guise) const noexcept;
    /// The faces the table holds, in the raws' order.
    [[nodiscard]] const std::vector<GuiseRow>& rows() const noexcept { return rows_; }
    /// True when the act fits the face. Everything fits your own face.
    [[nodiscard]] bool fits(Guise guise, GuiseAct act) const noexcept;
    /// The registry id of the ring ("ring_of_illusion").
    [[nodiscard]] const std::string& ringId() const noexcept { return ringId_; }
    /// The line over the guise menu.
    [[nodiscard]] const std::string& menuLine() const noexcept { return menuLine_; }
    /// What the street sees when the face drops for each reason.
    [[nodiscard]] const std::string& breakLine() const noexcept { return breakLine_; }
    [[nodiscard]] const std::string& pierceLine() const noexcept { return pierceLine_; }
    [[nodiscard]] const std::string& benchLine() const noexcept { return benchLine_; }
    /// Rows the loader refused, for a report.
    [[nodiscard]] const std::vector<std::string>& warnings() const noexcept { return warnings_; }

private:
    std::vector<GuiseRow> rows_;
    std::string ringId_;
    std::string menuLine_;
    std::string breakLine_;
    std::string pierceLine_;
    std::string benchLine_;
    std::vector<std::string> warnings_;
};

/// content/raws/persona/guises.json.
[[nodiscard]] std::filesystem::path guiseRawsPath(const std::filesystem::path& contentDir);

// ---------------------------------------------------------------------------
// the verdict
// ---------------------------------------------------------------------------

/// Who an act is reported against.
enum class ActReport : std::uint8_t {
    /// Nobody saw it. Nothing rises, nothing drops.
    Nobody = 0,
    /// The face. Its own heat rises; the MC's ledger doesn't.
    Guise = 1,
    /// The man. The MC's ledger, exactly as without the ring.
    True = 2,
};

/// Why a face dropped.
enum class GuiseBreak : std::uint8_t {
    None = 0,
    /// An act the face doesn't carry, seen.
    OutOfCharacter = 1,
    /// A priest (or the Wielder) saw the act and the man under it.
    Pierced = 2,
    /// The Watch took him to the Mission and the bench looked through it.
    Bench = 3,
};

struct ActVerdict {
    ActReport report = ActReport::Nobody;
    GuiseBreak breaks = GuiseBreak::None;
};

/// THE ONE RULE. `presented` is the face up right now (None without the
/// ring), `witnessed` whether anybody saw the act, `seer` the sharpest eyes
/// among them. Pure: no state, no draw.
///
///   no face up          -> True if seen, Nobody if not (the shipped path)
///   unseen              -> Nobody, nothing drops
///   seen by the Flame   -> True, Pierced
///   seen, fits the face -> Guise
///   seen, doesn't fit   -> True, OutOfCharacter
[[nodiscard]] ActVerdict judgeAct(Guise presented, const GuiseTable& table, GuiseAct act,
                                  bool witnessed, Seer seer) noexcept;

// ---------------------------------------------------------------------------
// the state
// ---------------------------------------------------------------------------

/// The player's presented face and what the ward knows about each face.
class Persona {
public:
    [[nodiscard]] Guise presented() const noexcept { return presented_; }
    [[nodiscard]] bool disguised() const noexcept { return presented_ != Guise::None; }
    /// Puts a face up (None takes it down). No checks: whether the ring is on
    /// is the room's to ask.
    void put(Guise guise) noexcept { presented_ = guise; }
    void drop() noexcept { presented_ = Guise::None; }
    /// The face drops and the ward remembers it dropped.
    void breakIllusion() noexcept;
    [[nodiscard]] std::int32_t breaks() const noexcept { return breaks_; }

    /// What the Watch has heard about a face -- the same 0..kHeatMax scale
    /// as the ledger's, with the same paper line. 0 for None: the MC's own
    /// heat is the ledger's.
    [[nodiscard]] std::int32_t heat(Guise guise) const noexcept;
    void addHeat(Guise guise, std::int32_t delta) noexcept;
    /// Paper out on the face: heat past kWarrantAt, lapsing under
    /// kWarrantLapsesAt -- the ledger's own hysteresis.
    [[nodiscard]] bool wanted(Guise guise) const noexcept;
    /// Takes a face's heat off it and hands it back (the bench's transfer).
    std::int32_t clearHeat(Guise guise) noexcept;
    /// The ledger's own forgetting: a point every kHeatCoolSeconds of
    /// `tick`, idempotent per second, honest across a clock jump.
    void cool(std::int64_t tick) noexcept;

    /// True once anything here isn't the default: a face up, heat on a face,
    /// or a break on record. Nothing is hashed or saved until then.
    [[nodiscard]] bool active() const noexcept;

    /// Nothing while !active(); then the marker "PRSN" and every field.
    void hashInto(HashSink& sink) const;
    /// "PR" v1: the face, the breaks, the cooling anchor, then kGuiseCount
    /// heats and kGuiseCount warrants.
    void encodeSave(std::vector<std::uint8_t>& out) const;
    /// Atomic: false and untouched on a wrong head, a short or long image, a
    /// face this build doesn't know, or a heat out of range.
    [[nodiscard]] bool decodeSave(std::span<const std::uint8_t> in);

    [[nodiscard]] bool operator==(const Persona& other) const noexcept = default;

private:
    Guise presented_ = Guise::None;
    std::int32_t breaks_ = 0;
    std::int64_t cooledAtTick_ = 0;
    std::array<std::int32_t, kGuiseCount> heat_{};
    std::array<bool, kGuiseCount> warrant_{};
};

}  // namespace granadad::sim
