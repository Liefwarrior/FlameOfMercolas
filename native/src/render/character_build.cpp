#include "granadad/render/character_build.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>

#include "granadad/render/session.hpp"
#include "granadad/sim/chargen_origin.hpp"
#include "granadad/sim/chargen_raws.hpp"
#include "granadad/sim/faction.hpp"
#include "granadad/sim/social.hpp"

namespace granadad::render {

void onCharacterCreated(Session& session, const CharacterBuildSpec& spec) {
    // ---------------------------------------------------------------- the sheet
    //
    // #84's block, moved here whole. The sheet the door built reaches the SAME
    // SkillTrack every mechanic reads (the dialogue director's, shared by the
    // taproom and the whole ward), and the AttributeBlock reaches the room and
    // the body together through Session::applyPlayerAttributes.
    sim::SkillTrack& playerSkills = session.tavern().dialogue().skills();
    sim::AttributeBlock sheet;
    if (spec.companion.loaded()) {
        const std::int32_t matched = spec.companion.applyStartingSkills(playerSkills);
        for (std::size_t i = 0; i < sim::kAttributeCount; ++i) {
            const auto attribute = static_cast<sim::AttributeId>(i);
            sheet.setValue(attribute, spec.companion.derivedAttribute(attribute));
        }
        std::printf("granadad: %s's sheet set %d skill(s)\n", spec.companion.name().c_str(),
                    static_cast<int>(matched));
    } else if (spec.custom.has_value()) {
        // A CUSTOM CALLING: seven majors at their resolved starts, the
        // favoured pair's block -- written through the raws' own setter, the
        // same one every sheet uses.
        std::int32_t matched = 0;
        for (const auto& [skill, start] : spec.custom->starts) {
            if (playerSkills.setLevel(skill, start)) {
                ++matched;
            }
        }
        sheet = spec.custom->attributes;
        std::printf("granadad: custom calling set %d skill(s)\n", static_cast<int>(matched));
    } else {
        sheet = spec.chargen.apply(playerSkills);
        std::printf("granadad: custom sheet set %d skill(s)\n",
                    static_cast<int>(spec.chargen.picks().size()));
    }
    // THE HOMELAND'S LEANINGS, on top of whichever sheet that was.
    if (spec.homeland.has_value()) {
        sheet = sim::leanAttributes(*spec.homeland, sheet);
    }
    session.applyPlayerAttributes(sheet);
    std::printf("granadad: attributes crossed: MGT %d AGI %d VIG %d WIT %d -- fatigue %d\n",
                static_cast<int>(sheet.value(sim::AttributeId::Might)),
                static_cast<int>(sheet.value(sim::AttributeId::Agility)),
                static_cast<int>(sheet.value(sim::AttributeId::Vigor)),
                static_cast<int>(sheet.value(sim::AttributeId::Wit)),
                static_cast<int>(session.tavern().playerFatigue().maxPoints()));

    // -------------------------------------------------------------- the effects
    //
    // #92's block, moved here whole. The homeland's skill leanings and its
    // trait fold into the SAME accumulator the biography filled, so a faction
    // row both touch is seeded once with the sum (seedStanding is a direct row
    // write; two writes would let the second win). A quick start's effects are
    // the default no-op and it has no homeland, so every branch below stays
    // the no-op it always was.
    sim::ChargenEffects fx = spec.effects;
    if (spec.homeland.has_value()) {
        sim::foldHomeland(fx, *spec.homeland);
    }
    sim::DialogueDirector& talk = session.tavern().dialogue();

    const std::int32_t skillsTouched = sim::applySkillDeltas(playerSkills, fx);

    // The dagger. At zero points this computes EXACTLY the neutral 256.
    playerSkills.setAdvanceMultiplierQ8(sim::daggerMultiplierQ8ForPoints(fx.daggerPoints));

    if (fx.coinDelta != 0) {
        session.tavern().setPlayerCoin(std::max(0, session.tavern().playerCoin() + fx.coinDelta));
    }

    std::int32_t factionRows = 0;
    if (!fx.factionStandings.empty() && talk.standings().registry() != nullptr) {
        for (const auto& [factionId, delta] : fx.factionStandings) {
            const std::int32_t index = talk.standings().registry()->indexOf(factionId);
            if (index >= 0 && delta != 0) {
                // Rows are zero at boot, so the authored delta IS the seeded
                // standing.
                talk.standings().seedStanding(index, delta);
                ++factionRows;
            }
        }
    }

    // The seeds name notables.json ids; the ledger keys ward actor ids, joined
    // once at boot through the roster's own binding.
    std::int32_t seeded = 0;
    for (const auto& [notableId, disposition] : fx.dispositionSeeds) {
        for (const sim::WardActor& actor : session.people().actors()) {
            if (session.people().identity(actor.id).notableId == notableId) {
                talk.ledger().seed(actor.id, disposition);
                ++seeded;
                break;
            }
        }
    }

    if (fx.heat != 0) {
        talk.crimes().addHeat(fx.heat);
    }

    if (fx.hpMaxDelta != 0) {
        const std::int32_t hpMax = std::max(1, session.tavern().playerHpMax() + fx.hpMaxDelta);
        session.tavern().setPlayerHealth(hpMax, hpMax);
    }

    if (skillsTouched > 0 || fx.coinDelta != 0 || factionRows > 0 || seeded > 0 || fx.heat != 0 ||
        fx.hpMaxDelta != 0 || fx.daggerPoints != 0) {
        std::printf(
            "granadad: biography applied -- %d skill delta(s), coin %+d, "
            "%d faction row(s), %d seed(s), heat %+d, hpMax %+d, dagger q8=%d\n",
            static_cast<int>(skillsTouched), static_cast<int>(fx.coinDelta),
            static_cast<int>(factionRows), static_cast<int>(seeded), static_cast<int>(fx.heat),
            static_cast<int>(fx.hpMaxDelta), static_cast<int>(playerSkills.advanceMultiplierQ8()));
    }

    // ---------------------------------------------------------- where you're from
    //
    // The run's record of the homeland and the omen's gift. NOT touched for a
    // quick start: an untouched PlayerOrigin hashes and saves nothing.
    if (spec.homeland.has_value() || spec.omen != sim::Omen::None) {
        session.tavern().origin().bestow(spec.homeland.has_value() ? spec.homeland->id : "",
                                         spec.omen);
        std::printf("granadad: born %s, under %s\n",
                    spec.homeland.has_value() ? spec.homeland->people.c_str() : "nowhere",
                    spec.omen != sim::Omen::None ? std::string(sim::omenId(spec.omen)).c_str()
                                                 : "nothing");
    }
}

const std::string& omenFiredLine(const std::filesystem::path& contentDir, sim::Omen omen) {
    // Loaded once per content directory and KEPT: a gift fires mid-step, and a
    // JSON read on that path would be a per-frame file open.
    struct Cache {
        std::filesystem::path dir;
        bool loaded = false;
        std::array<std::string, sim::kOmenCount> lines{};
    };
    static Cache cache;
    if (!cache.loaded || cache.dir != contentDir) {
        cache.dir = contentDir;
        cache.loaded = true;
        cache.lines.fill(std::string("THE OMEN HOLDS."));
        const sim::OmenRegistry registry = sim::OmenRegistry::load(contentDir);
        for (const sim::OmenText& text : registry.omens()) {
            cache.lines[static_cast<std::size_t>(text.omen)] = text.firedLine;
        }
    }
    return cache.lines[static_cast<std::size_t>(omen) % sim::kOmenCount];
}

}  // namespace granadad::render
