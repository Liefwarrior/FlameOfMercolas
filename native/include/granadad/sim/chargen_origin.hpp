#pragma once

// THE GUIDED CREATION'S CONTENT: HOMELANDS, OMENS, THE THREE REGISTERS AND THE
// CUSTOM CALLING. Phase 15+ lane C.
//
// Where chargen_raws.hpp loads the Daggerfall flow's callings, quiz and
// biography, this file loads what the owner's 2026-12-10 rulings added on top:
//
//   HOMELAND (content/raws/chargen/homelands/*.json, one file per land). Where
//     you are from, among the novel's own peoples -- small attribute and skill
//     LEANINGS and ONE canon trait, every name and trait carrying the novel
//     line it stands on. A land canon does not support is not in the folder.
//
//   OMEN (content/raws/chargen/omens.json). What you were born under. The
//     words and citations live in the raws; the RULE each gift performs lives
//     in sim/omen.hpp and the Tavern, because a verb is code, not data. The
//     loader refuses an omen id the build has no rule for, and refuses a build
//     whose rule has no words.
//
//   THE REGISTERS (content/raws/chargen/specialisations.json). The game's own
//     three words for what a person IS -- THE HAND, THE MUDLARK, THE DISCIPLE,
//     the quiz's axes -- each owning a set of skills, every designatable skill
//     in exactly one. What a custom calling's specialisation means.
//
//   THE CUSTOM CALLING. A specialisation, two favoured attributes and seven
//     major skills, validated live. Applied through the real SkillTrack's own
//     setter, like every sheet: each major starts at kCustomMajorStart, with
//     kCustomRegisterBonus more when it sits in the specialisation's register;
//     each favoured attribute takes kCustomFavouredBonus over the base. The
//     totals sit beside the nine authored callings' (see the constants).
//
// NOT SIMULATION STATE. Like Chargen, everything here is a calculator the
// creation seam applies once. The only piece that lives on is PlayerOrigin
// (sim/omen.hpp).

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "granadad/sim/attributes.hpp"
#include "granadad/sim/chargen_raws.hpp"
#include "granadad/sim/omen.hpp"

namespace granadad::sim {

class SkillTrack;
class FactionRegistry;

// ---------------------------------------------------------------------------
// homelands
// ---------------------------------------------------------------------------

/// The most any one leaning may move a number. A leaning is a LEANING: small
/// enough that no homeland ever decides a build, loud enough to be felt.
inline constexpr std::int32_t kHomelandAttributeLeanMax = 3;
inline constexpr std::int32_t kHomelandSkillLeanMax = 5;
/// A trait is the land's ONE signature, so it may reach further than a lean.
inline constexpr std::int32_t kHomelandTraitSkillMax = 10;

struct HomelandTrait {
    /// "THE ARCHERS OF MERCIA" -- shown.
    std::string name;
    /// One sentence, the game's voice.
    std::string text;
    /// The novel line(s) it stands on. Never shown; the audit trail.
    std::string canon;
    /// Exactly one effect, in chargen_raws.hpp's closed vocabulary. Never an
    /// actorDisposition or dagger effect (a homeland does not know anybody).
    std::vector<ChargenEffect> effects;
};

struct Homeland {
    std::string id;
    /// "MERCIA" -- the land.
    std::string land;
    /// "MERCIAN" -- the people, which is what the review calls you.
    std::string people;
    /// The card's line, the game's voice.
    std::string oneLine;
    std::string canon;
    /// Indexed by AttributeId; each within +-kHomelandAttributeLeanMax.
    std::array<std::int32_t, kAttributeCount> attributeLean{};
    /// Ascending by skill id; each within +-kHomelandSkillLeanMax.
    std::vector<std::pair<std::string, std::int32_t>> skillLean;
    HomelandTrait trait;
};

/// Every file in content/raws/chargen/homelands/, in ascending FILE NAME order
/// (so the roster order is the folder's, stable on every OS). Refuses a file,
/// by name, on: no id, a duplicate id, an unknown attribute or skill, THE
/// FLAME, a leaning past its cap, a trait without exactly one effect, an
/// unknown faction, or a trait effect kind a homeland may not carry.
class HomelandRegistry {
public:
    [[nodiscard]] static HomelandRegistry load(const std::filesystem::path& contentDir,
                                               const SkillTrack& skills,
                                               const FactionRegistry& factions);
    [[nodiscard]] static HomelandRegistry loadFromDir(const std::filesystem::path& dir,
                                                      const SkillTrack& skills,
                                                      const FactionRegistry& factions);

    [[nodiscard]] bool loaded() const noexcept { return !homelands_.empty() && errors_.empty(); }
    [[nodiscard]] const std::vector<std::string>& errors() const noexcept { return errors_; }
    [[nodiscard]] const std::vector<Homeland>& homelands() const noexcept { return homelands_; }
    [[nodiscard]] const Homeland* find(std::string_view id) const noexcept;

private:
    std::vector<Homeland> homelands_;
    std::vector<std::string> errors_;
};

/// The sheet with the homeland's attribute leanings laid on. Pure.
[[nodiscard]] AttributeBlock leanAttributes(const Homeland& homeland, AttributeBlock sheet) noexcept;

/// Folds the homeland's skill leanings AND its trait's effect into `into`,
/// through the same summing/sorting accumulateEffects the biography uses --
/// so a homeland's +5 Watch and a biography's -5 Watch meet as one seeded row,
/// never as two writes where the second wins.
void foldHomeland(ChargenEffects& into, const Homeland& homeland);

// ---------------------------------------------------------------------------
// omens
// ---------------------------------------------------------------------------

struct OmenText {
    Omen omen = Omen::None;
    std::string id;
    /// "THE ECLIPSE"
    std::string name;
    /// The card's line: what you were born under, in the game's voice.
    std::string oneLine;
    /// The gift's own name, a verb phrase: "NOBODY TELLS".
    std::string gift;
    /// What the gift does, plainly, for the card and the review.
    std::string giftText;
    /// The line the world says when the gift fires.
    std::string firedLine;
    std::string canon;
};

/// content/raws/chargen/omens.json. Refuses the file on an omen id this build
/// has no rule for, a duplicate, a missing field, or a rule with no words.
class OmenRegistry {
public:
    [[nodiscard]] static OmenRegistry load(const std::filesystem::path& contentDir);
    [[nodiscard]] static OmenRegistry loadFromFile(const std::filesystem::path& file);

    [[nodiscard]] bool loaded() const noexcept { return !omens_.empty() && errors_.empty(); }
    [[nodiscard]] const std::vector<std::string>& errors() const noexcept { return errors_; }
    /// In the raws' authored order.
    [[nodiscard]] const std::vector<OmenText>& omens() const noexcept { return omens_; }
    [[nodiscard]] const OmenText* find(Omen omen) const noexcept;

private:
    std::vector<OmenText> omens_;
    std::vector<std::string> errors_;
};

// ---------------------------------------------------------------------------
// the three registers, and the custom calling
// ---------------------------------------------------------------------------

/// content/raws/chargen/specialisations.json: each axis's skills. Every
/// designatable skill (skills.json minus THE FLAME) sits in exactly one --
/// refused otherwise, so no major ever has no register to argue about.
class SpecialisationRegistry {
public:
    [[nodiscard]] static SpecialisationRegistry load(const std::filesystem::path& contentDir,
                                                     const SkillTrack& skills);
    [[nodiscard]] static SpecialisationRegistry loadFromFile(const std::filesystem::path& file,
                                                             const SkillTrack& skills);

    [[nodiscard]] bool loaded() const noexcept { return loaded_ && errors_.empty(); }
    [[nodiscard]] const std::vector<std::string>& errors() const noexcept { return errors_; }
    /// The register a skill sits in. std::nullopt for an unknown id or THE FLAME.
    [[nodiscard]] std::optional<ChargenAxis> registerOf(std::string_view skillId) const noexcept;
    /// One register's skills, in the raws' order.
    [[nodiscard]] const std::vector<std::string>& skillsOf(ChargenAxis axis) const noexcept {
        return skills_[static_cast<std::size_t>(axis)];
    }
    /// The register's one-line meaning, the draft's own register words.
    [[nodiscard]] const std::string& meaningOf(ChargenAxis axis) const noexcept {
        return meaning_[static_cast<std::size_t>(axis)];
    }

private:
    std::array<std::vector<std::string>, kChargenAxisCount> skills_{};
    std::array<std::string, kChargenAxisCount> meaning_{};
    bool loaded_ = false;
    std::vector<std::string> errors_;
};

inline constexpr std::int32_t kCustomMajorCount = 7;
inline constexpr std::int32_t kCustomFavouredCount = 2;
/// Every major starts here (placeholder / needs-blessing, the same status as
/// chargen.hpp's 30/15/5)...
inline constexpr std::int32_t kCustomMajorStart = 20;
/// ...and this much more inside the specialisation's register.
inline constexpr std::int32_t kCustomRegisterBonus = 5;
/// Each favoured attribute's bonus over kAttributeBase. Two of them spend the
/// whole 24-point pool an authored calling spends, inside its 15 cap.
inline constexpr std::int32_t kCustomFavouredBonus = 12;

/// What is still wrong with a custom calling, in the order the screen asks.
enum class CustomProblem : std::uint8_t {
    None = 0,
    NoSpecialisation = 1,
    FavouredShort = 2,
    MajorsShort = 3,
};

class CustomCalling {
public:
    [[nodiscard]] const std::optional<ChargenAxis>& specialisation() const noexcept {
        return specialisation_;
    }
    void setSpecialisation(ChargenAxis axis) noexcept { specialisation_ = axis; }

    [[nodiscard]] const std::vector<AttributeId>& favoured() const noexcept { return favoured_; }
    [[nodiscard]] bool isFavoured(AttributeId attribute) const noexcept;
    /// Toggles. Refused (false, nothing changed) when adding a third.
    bool toggleFavoured(AttributeId attribute);

    /// In pick order.
    [[nodiscard]] const std::vector<std::string>& majors() const noexcept { return majors_; }
    [[nodiscard]] bool isMajor(std::string_view skillId) const noexcept;
    /// Toggles. Refused when adding an eighth, an unknown skill or THE FLAME.
    bool toggleMajor(std::string_view skillId, const SkillTrack& skills);

    [[nodiscard]] CustomProblem problem() const noexcept;
    [[nodiscard]] bool complete() const noexcept { return problem() == CustomProblem::None; }

    /// Where `skillId` would start: 0 when it is not a major.
    [[nodiscard]] std::int32_t startOf(std::string_view skillId,
                                       const SpecialisationRegistry& registers) const noexcept;

    /// Writes every major's start through SkillTrack::setLevel and returns the
    /// attribute block. Idempotent, like Chargen::apply. Safe on an incomplete
    /// calling (it writes what there is) -- the screen is what refuses BEGIN.
    [[nodiscard]] AttributeBlock apply(SkillTrack& track,
                                       const SpecialisationRegistry& registers) const;

    [[nodiscard]] bool operator==(const CustomCalling& other) const = default;

private:
    std::optional<ChargenAxis> specialisation_;
    std::vector<AttributeId> favoured_;
    std::vector<std::string> majors_;
};

[[nodiscard]] std::filesystem::path homelandRawsDir(const std::filesystem::path& contentDir);
[[nodiscard]] std::filesystem::path omenRawsPath(const std::filesystem::path& contentDir);
[[nodiscard]] std::filesystem::path specialisationRawsPath(const std::filesystem::path& contentDir);

}  // namespace granadad::sim
