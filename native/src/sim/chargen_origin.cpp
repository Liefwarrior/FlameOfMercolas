#include "granadad/sim/chargen_origin.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <system_error>

#include <nlohmann/json.hpp>

#include "granadad/sim/barks.hpp"  // foldToAscii
#include "granadad/sim/chargen.hpp"
#include "granadad/sim/faction.hpp"
#include "granadad/sim/social.hpp"

namespace granadad::sim {

namespace {

[[nodiscard]] nlohmann::json readJson(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return nlohmann::json{};
    }
    std::ostringstream text;
    text << file.rdbuf();
    nlohmann::json document = nlohmann::json::parse(text.str(), nullptr, false);
    if (document.is_discarded()) {
        return nlohmann::json{};
    }
    return document;
}

/// Folded on the way in, the same funnel chargen_raws.cpp keeps: every string
/// here ends up on the creation screens and the 4x6 font has no em-dash.
[[nodiscard]] std::string stringField(const nlohmann::json& node, const char* key) {
    const auto found = node.find(key);
    if (found == node.end() || !found->is_string()) {
        return {};
    }
    return foldToAscii(found->get<std::string>());
}

[[nodiscard]] bool isFlame(const SkillTrack& skills, std::string_view id) noexcept {
    const SkillTrack::Entry* entry = skills.find(id);
    return entry != nullptr && entry->aptitudeTier == AptitudeTier::Flame;
}

}  // namespace

std::filesystem::path homelandRawsDir(const std::filesystem::path& contentDir) {
    return contentDir / "raws" / "chargen" / "homelands";
}

std::filesystem::path omenRawsPath(const std::filesystem::path& contentDir) {
    return contentDir / "raws" / "chargen" / "omens.json";
}

std::filesystem::path specialisationRawsPath(const std::filesystem::path& contentDir) {
    return contentDir / "raws" / "chargen" / "specialisations.json";
}

// ---------------------------------------------------------------------------
// homelands
// ---------------------------------------------------------------------------

HomelandRegistry HomelandRegistry::load(const std::filesystem::path& contentDir,
                                        const SkillTrack& skills,
                                        const FactionRegistry& factions) {
    return loadFromDir(homelandRawsDir(contentDir), skills, factions);
}

HomelandRegistry HomelandRegistry::loadFromDir(const std::filesystem::path& dir,
                                               const SkillTrack& skills,
                                               const FactionRegistry& factions) {
    HomelandRegistry out;
    std::error_code ec;
    if (!std::filesystem::is_directory(dir, ec)) {
        return out;
    }
    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (entry.is_regular_file(ec) && entry.path().extension() == ".json") {
            files.push_back(entry.path());
        }
    }
    // The folder's own order, whatever the OS hands back.
    std::sort(files.begin(), files.end(), [](const auto& a, const auto& b) {
        return a.filename().string() < b.filename().string();
    });

    for (const std::filesystem::path& file : files) {
        const std::string where = "homelands/" + file.filename().string();
        const nlohmann::json node = readJson(file);
        if (!node.is_object()) {
            out.errors_.push_back(where + ": not a JSON object");
            continue;
        }
        Homeland land;
        land.id = stringField(node, "id");
        land.land = stringField(node, "land");
        land.people = stringField(node, "people");
        land.oneLine = stringField(node, "oneLine");
        land.canon = stringField(node, "canon");
        if (land.id.empty() || land.land.empty() || land.people.empty() || land.oneLine.empty() ||
            land.canon.empty()) {
            out.errors_.push_back(where + ": needs id, land, people, oneLine and canon");
            continue;
        }
        if (out.find(land.id) != nullptr) {
            out.errors_.push_back(where + ": duplicate homeland id " + land.id);
            continue;
        }
        bool bad = false;
        if (const auto lean = node.find("attributes"); lean != node.end()) {
            if (!lean->is_object()) {
                out.errors_.push_back(where + ": attributes is not an object");
                bad = true;
            } else {
                for (auto it = lean->begin(); it != lean->end(); ++it) {
                    const std::optional<AttributeId> attribute = attributeFromRaw(it.key());
                    if (!attribute.has_value() || !it->is_number_integer()) {
                        out.errors_.push_back(where + ": bad attribute leaning " + it.key());
                        bad = true;
                        continue;
                    }
                    const auto amount = it->get<std::int32_t>();
                    if (amount == 0 || amount > kHomelandAttributeLeanMax ||
                        amount < -kHomelandAttributeLeanMax) {
                        out.errors_.push_back(where + ": attribute leaning past its cap " +
                                              it.key());
                        bad = true;
                        continue;
                    }
                    land.attributeLean[static_cast<std::size_t>(*attribute)] = amount;
                }
            }
        }
        if (const auto lean = node.find("skills"); lean != node.end()) {
            if (!lean->is_object()) {
                out.errors_.push_back(where + ": skills is not an object");
                bad = true;
            } else {
                for (auto it = lean->begin(); it != lean->end(); ++it) {
                    if (skills.find(it.key()) == nullptr || isFlame(skills, it.key()) ||
                        !it->is_number_integer()) {
                        out.errors_.push_back(where + ": bad skill leaning " + it.key());
                        bad = true;
                        continue;
                    }
                    const auto amount = it->get<std::int32_t>();
                    if (amount == 0 || amount > kHomelandSkillLeanMax ||
                        amount < -kHomelandSkillLeanMax) {
                        out.errors_.push_back(where + ": skill leaning past its cap " + it.key());
                        bad = true;
                        continue;
                    }
                    land.skillLean.emplace_back(it.key(), amount);
                }
                std::sort(land.skillLean.begin(), land.skillLean.end());
            }
        }
        const auto trait = node.find("trait");
        if (trait == node.end() || !trait->is_object()) {
            out.errors_.push_back(where + ": no trait");
            continue;
        }
        land.trait.name = stringField(*trait, "name");
        land.trait.text = stringField(*trait, "text");
        land.trait.canon = stringField(*trait, "canon");
        if (land.trait.name.empty() || land.trait.text.empty() || land.trait.canon.empty()) {
            out.errors_.push_back(where + ": trait needs name, text and canon");
            continue;
        }
        const auto effects = trait->find("effects");
        if (effects == trait->end() || !effects->is_array() || effects->size() != 1U) {
            out.errors_.push_back(where + ": a trait carries exactly one effect");
            continue;
        }
        for (const nlohmann::json& e : *effects) {
            ChargenEffect effect;
            const std::optional<ChargenEffectKind> kind =
                chargenEffectKindFromId(stringField(e, "kind"));
            effect.target = stringField(e, "target");
            const auto amount = e.find("amount");
            if (!kind.has_value() || amount == e.end() || !amount->is_number_integer()) {
                out.errors_.push_back(where + ": bad trait effect");
                bad = true;
                continue;
            }
            effect.kind = *kind;
            effect.amount = amount->get<std::int32_t>();
            switch (effect.kind) {
                case ChargenEffectKind::SkillDelta:
                    if (skills.find(effect.target) == nullptr || isFlame(skills, effect.target) ||
                        effect.amount == 0 || effect.amount > kHomelandTraitSkillMax ||
                        effect.amount < -kHomelandTraitSkillMax) {
                        out.errors_.push_back(where + ": bad trait skill " + effect.target);
                        bad = true;
                    }
                    break;
                case ChargenEffectKind::FactionStanding:
                    if (factions.indexOf(effect.target) < 0 || effect.amount == 0) {
                        out.errors_.push_back(where + ": bad trait faction " + effect.target);
                        bad = true;
                    }
                    break;
                case ChargenEffectKind::CoinDelta:
                case ChargenEffectKind::Heat:
                case ChargenEffectKind::HpMax:
                    if (!effect.target.empty() || effect.amount == 0) {
                        out.errors_.push_back(where + ": bad trait effect target or amount");
                        bad = true;
                    }
                    break;
                case ChargenEffectKind::ActorDisposition:
                case ChargenEffectKind::DaggerPoints:
                default:
                    out.errors_.push_back(where + ": a homeland trait may not carry " +
                                          std::string(chargenEffectKindId(effect.kind)));
                    bad = true;
                    break;
            }
            land.trait.effects.push_back(std::move(effect));
        }
        if (bad) {
            continue;
        }
        out.homelands_.push_back(std::move(land));
    }
    return out;
}

const Homeland* HomelandRegistry::find(std::string_view id) const noexcept {
    for (const Homeland& land : homelands_) {
        if (land.id == id) {
            return &land;
        }
    }
    return nullptr;
}

AttributeBlock leanAttributes(const Homeland& homeland, AttributeBlock sheet) noexcept {
    for (std::size_t i = 0; i < kAttributeCount; ++i) {
        const auto attribute = static_cast<AttributeId>(i);
        if (homeland.attributeLean[i] != 0) {
            sheet.setValue(attribute, sheet.value(attribute) + homeland.attributeLean[i]);
        }
    }
    return sheet;
}

void foldHomeland(ChargenEffects& into, const Homeland& homeland) {
    std::vector<ChargenEffect> effects;
    effects.reserve(homeland.skillLean.size() + homeland.trait.effects.size());
    for (const auto& [skill, amount] : homeland.skillLean) {
        ChargenEffect effect;
        effect.kind = ChargenEffectKind::SkillDelta;
        effect.target = skill;
        effect.amount = amount;
        effects.push_back(std::move(effect));
    }
    for (const ChargenEffect& effect : homeland.trait.effects) {
        effects.push_back(effect);
    }
    accumulateEffects(into, effects);
}

// ---------------------------------------------------------------------------
// omens
// ---------------------------------------------------------------------------

OmenRegistry OmenRegistry::load(const std::filesystem::path& contentDir) {
    return loadFromFile(omenRawsPath(contentDir));
}

OmenRegistry OmenRegistry::loadFromFile(const std::filesystem::path& file) {
    OmenRegistry out;
    const nlohmann::json document = readJson(file);
    if (!document.is_object()) {
        return out;
    }
    const auto rows = document.find("omens");
    if (rows == document.end() || !rows->is_array()) {
        out.errors_.push_back("omens.json: no omens array");
        return out;
    }
    for (const nlohmann::json& node : *rows) {
        OmenText text;
        text.id = stringField(node, "id");
        const std::optional<Omen> omen = omenFromId(text.id);
        if (!omen.has_value()) {
            out.errors_.push_back("omens.json: no rule in this build for omen '" + text.id + "'");
            continue;
        }
        if (out.find(*omen) != nullptr) {
            out.errors_.push_back("omens.json: duplicate omen " + text.id);
            continue;
        }
        text.omen = *omen;
        text.name = stringField(node, "name");
        text.oneLine = stringField(node, "oneLine");
        text.gift = stringField(node, "gift");
        text.giftText = stringField(node, "giftText");
        text.firedLine = stringField(node, "firedLine");
        text.canon = stringField(node, "canon");
        if (text.name.empty() || text.oneLine.empty() || text.gift.empty() ||
            text.giftText.empty() || text.firedLine.empty() || text.canon.empty()) {
            out.errors_.push_back("omens.json: " + text.id + " is missing a field");
            continue;
        }
        out.omens_.push_back(std::move(text));
    }
    // A rule with no words would be a gift the screen cannot offer.
    for (std::size_t i = 1; i < kOmenCount; ++i) {
        if (out.find(static_cast<Omen>(i)) == nullptr) {
            out.errors_.push_back("omens.json: no words for omen '" +
                                  std::string(omenId(static_cast<Omen>(i))) + "'");
        }
    }
    return out;
}

const OmenText* OmenRegistry::find(Omen omen) const noexcept {
    for (const OmenText& text : omens_) {
        if (text.omen == omen) {
            return &text;
        }
    }
    return nullptr;
}

// ---------------------------------------------------------------------------
// the registers
// ---------------------------------------------------------------------------

SpecialisationRegistry SpecialisationRegistry::load(const std::filesystem::path& contentDir,
                                                    const SkillTrack& skills) {
    return loadFromFile(specialisationRawsPath(contentDir), skills);
}

SpecialisationRegistry SpecialisationRegistry::loadFromFile(const std::filesystem::path& file,
                                                            const SkillTrack& skills) {
    SpecialisationRegistry out;
    const nlohmann::json document = readJson(file);
    if (!document.is_object()) {
        return out;
    }
    const auto rows = document.find("registers");
    if (rows == document.end() || !rows->is_array()) {
        out.errors_.push_back("specialisations.json: no registers array");
        return out;
    }
    std::array<bool, kChargenAxisCount> seen{};
    for (const nlohmann::json& node : *rows) {
        const std::optional<ChargenAxis> axis = chargenAxisFromCode(stringField(node, "axis"));
        if (!axis.has_value() || seen[static_cast<std::size_t>(*axis)]) {
            out.errors_.push_back("specialisations.json: bad or repeated axis code");
            continue;
        }
        seen[static_cast<std::size_t>(*axis)] = true;
        out.meaning_[static_cast<std::size_t>(*axis)] = stringField(node, "meaning");
        const auto list = node.find("skills");
        if (list == node.end() || !list->is_array()) {
            out.errors_.push_back("specialisations.json: a register with no skills");
            continue;
        }
        for (const nlohmann::json& id : *list) {
            const std::string skill = id.is_string() ? id.get<std::string>() : std::string();
            if (skills.find(skill) == nullptr || isFlame(skills, skill)) {
                out.errors_.push_back("specialisations.json: bad skill '" + skill + "'");
                continue;
            }
            if (out.registerOf(skill).has_value()) {
                out.errors_.push_back("specialisations.json: '" + skill + "' in two registers");
                continue;
            }
            out.skills_[static_cast<std::size_t>(*axis)].push_back(skill);
        }
    }
    for (std::size_t i = 0; i < kChargenAxisCount; ++i) {
        if (!seen[i]) {
            out.errors_.push_back("specialisations.json: a register is missing");
        }
    }
    for (const SkillTrack::Entry& entry : skills.entries()) {
        if (entry.aptitudeTier != AptitudeTier::Flame && !out.registerOf(entry.id).has_value()) {
            out.errors_.push_back("specialisations.json: '" + entry.id + "' has no register");
        }
    }
    out.loaded_ = true;
    return out;
}

std::optional<ChargenAxis> SpecialisationRegistry::registerOf(
    std::string_view skillId) const noexcept {
    for (std::size_t i = 0; i < kChargenAxisCount; ++i) {
        for (const std::string& id : skills_[i]) {
            if (id == skillId) {
                return static_cast<ChargenAxis>(i);
            }
        }
    }
    return std::nullopt;
}

// ---------------------------------------------------------------------------
// the custom calling
// ---------------------------------------------------------------------------

bool CustomCalling::isFavoured(AttributeId attribute) const noexcept {
    return std::find(favoured_.begin(), favoured_.end(), attribute) != favoured_.end();
}

bool CustomCalling::toggleFavoured(AttributeId attribute) {
    const auto at = std::find(favoured_.begin(), favoured_.end(), attribute);
    if (at != favoured_.end()) {
        favoured_.erase(at);
        return true;
    }
    if (static_cast<std::int32_t>(favoured_.size()) >= kCustomFavouredCount) {
        return false;
    }
    favoured_.push_back(attribute);
    return true;
}

bool CustomCalling::isMajor(std::string_view skillId) const noexcept {
    return std::find(majors_.begin(), majors_.end(), skillId) != majors_.end();
}

bool CustomCalling::toggleMajor(std::string_view skillId, const SkillTrack& skills) {
    const auto at = std::find(majors_.begin(), majors_.end(), skillId);
    if (at != majors_.end()) {
        majors_.erase(at);
        return true;
    }
    if (static_cast<std::int32_t>(majors_.size()) >= kCustomMajorCount ||
        skills.find(skillId) == nullptr || isFlame(skills, skillId)) {
        return false;
    }
    majors_.emplace_back(skillId);
    return true;
}

CustomProblem CustomCalling::problem() const noexcept {
    if (!specialisation_.has_value()) {
        return CustomProblem::NoSpecialisation;
    }
    if (static_cast<std::int32_t>(favoured_.size()) < kCustomFavouredCount) {
        return CustomProblem::FavouredShort;
    }
    if (static_cast<std::int32_t>(majors_.size()) < kCustomMajorCount) {
        return CustomProblem::MajorsShort;
    }
    return CustomProblem::None;
}

std::int32_t CustomCalling::startOf(std::string_view skillId,
                                    const SpecialisationRegistry& registers) const noexcept {
    if (!isMajor(skillId)) {
        return 0;
    }
    const bool inRegister =
        specialisation_.has_value() && registers.registerOf(skillId) == specialisation_;
    return kCustomMajorStart + (inRegister ? kCustomRegisterBonus : 0);
}

AttributeBlock CustomCalling::apply(SkillTrack& track,
                                    const SpecialisationRegistry& registers) const {
    for (const std::string& skill : majors_) {
        (void)track.setLevel(skill, startOf(skill, registers));
    }
    AttributeBlock sheet;
    for (const AttributeId attribute : favoured_) {
        sheet.setValue(attribute, kAttributeBase + kCustomFavouredBonus);
    }
    return sheet;
}

}  // namespace granadad::sim
