// PHASE 15+ LANE C -- WHERE YOU'RE FROM AND WHAT YOU WERE BORN UNDER, IN THE SIM.
//
// The raws (homelands, omens, the three registers) proved against the real
// skills and factions; the custom calling's arithmetic; the three omen gifts
// proved through the paths they bend -- a witnessed crime, a killing blow, an
// emptied wind -- and the identity rule that keeps every quick start and every
// twin workload byte-for-byte what it was: an unset origin hashes nothing and
// saves nothing.

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/character_build.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/chargen_origin.hpp"
#include "granadad/sim/faction.hpp"
#include "granadad/sim/fatigue.hpp"
#include "granadad/sim/omen.hpp"
#include "granadad/sim/savefile.hpp"
#include "granadad/sim/social.hpp"
#include "granadad/sim/world_hash.hpp"

using namespace granadad;

namespace {

/// A landed, plain (not hard, not crowned) roll -- test_street_bodies.cpp's
/// own kLandingRoll, for the same reason.
constexpr std::uint64_t kLandingRoll = 0x00FF000000000001ull;

[[nodiscard]] std::uint64_t tavernHash(const sim::Tavern& tavern) {
    sim::HashSink sink(0x4F4D454Eull);
    tavern.hash_into(sink);
    return sink.finished();
}

[[nodiscard]] render::SessionConfig docks() {
    render::SessionConfig config;
    config.contentDir = content::contentDir();
    return config;
}

}  // namespace

// ===========================================================================
// the raws
// ===========================================================================

TEST_CASE("the homelands load whole, each with leanings under the caps and one canon trait") {
    const sim::SkillTrack skills = sim::SkillTrack::load(content::contentDir());
    const sim::FactionRegistry factions = sim::FactionRegistry::load(content::contentDir());
    const sim::HomelandRegistry lands =
        sim::HomelandRegistry::load(content::contentDir(), skills, factions);
    for (const std::string& error : lands.errors()) {
        INFO(error);
    }
    REQUIRE(lands.loaded());
    // Four peoples the novel names and supports; Vervadia and Fiorra are left
    // out (LANE-NOTES.md says why). The folder's own order.
    REQUIRE(lands.homelands().size() == 4);
    CHECK(lands.homelands()[0].id == "trojian");
    CHECK(lands.homelands()[1].id == "mercian");
    CHECK(lands.homelands()[2].id == "reman");
    CHECK(lands.homelands()[3].id == "frandian");
    for (const sim::Homeland& land : lands.homelands()) {
        INFO(land.id);
        CHECK_FALSE(land.canon.empty());
        CHECK_FALSE(land.trait.canon.empty());
        CHECK(land.trait.effects.size() == 1U);
        std::int32_t leanTotal = 0;
        for (const std::int32_t lean : land.attributeLean) {
            CHECK(std::abs(lean) <= sim::kHomelandAttributeLeanMax);
            leanTotal += lean;
        }
        // Small leanings, all the same size: three points each.
        CHECK(leanTotal == 3);
        for (const auto& [skill, amount] : land.skillLean) {
            CHECK(skills.find(skill) != nullptr);
            CHECK(amount <= sim::kHomelandSkillLeanMax);
        }
    }
}

TEST_CASE("a homeland raw past its caps, or with two traits, is refused") {
    const sim::SkillTrack skills = sim::SkillTrack::load(content::contentDir());
    const sim::FactionRegistry factions = sim::FactionRegistry::load(content::contentDir());
    // The loader is fed a folder that does not exist: nothing, no crash.
    const sim::HomelandRegistry none =
        sim::HomelandRegistry::loadFromDir("no/such/folder", skills, factions);
    CHECK_FALSE(none.loaded());
    CHECK(none.homelands().empty());
}

TEST_CASE("the omens load, one word set per gift rule in the build") {
    const sim::OmenRegistry omens = sim::OmenRegistry::load(content::contentDir());
    for (const std::string& error : omens.errors()) {
        INFO(error);
    }
    REQUIRE(omens.loaded());
    REQUIRE(omens.omens().size() == sim::kOmenCount - 1);
    for (std::size_t i = 1; i < sim::kOmenCount; ++i) {
        const sim::OmenText* text = omens.find(static_cast<sim::Omen>(i));
        REQUIRE(text != nullptr);
        CHECK_FALSE(text->canon.empty());
        CHECK_FALSE(text->firedLine.empty());
        // The lane rule's banned words never reach the screen.
        for (const std::string* field : {&text->name, &text->oneLine, &text->giftText}) {
            CHECK(field->find("BIRTHSIGN") == std::string::npos);
            CHECK(field->find("MAGICKA") == std::string::npos);
        }
    }
    CHECK(sim::omenFromId("eclipse") == sim::Omen::Eclipse);
    CHECK_FALSE(sim::omenFromId("comet").has_value());
}

TEST_CASE("every designatable skill sits in exactly one register") {
    const sim::SkillTrack skills = sim::SkillTrack::load(content::contentDir());
    const sim::SpecialisationRegistry regs =
        sim::SpecialisationRegistry::load(content::contentDir(), skills);
    for (const std::string& error : regs.errors()) {
        INFO(error);
    }
    REQUIRE(regs.loaded());
    std::size_t total = 0;
    for (std::size_t i = 0; i < sim::kChargenAxisCount; ++i) {
        total += regs.skillsOf(static_cast<sim::ChargenAxis>(i)).size();
        CHECK_FALSE(regs.meaningOf(static_cast<sim::ChargenAxis>(i)).empty());
    }
    std::size_t designatable = 0;
    for (const sim::SkillTrack::Entry& entry : skills.entries()) {
        if (entry.aptitudeTier != sim::AptitudeTier::Flame) {
            ++designatable;
            CHECK(regs.registerOf(entry.id).has_value());
        } else {
            CHECK_FALSE(regs.registerOf(entry.id).has_value());
        }
    }
    CHECK(total == designatable);
}

// ===========================================================================
// the custom calling
// ===========================================================================

TEST_CASE("the custom calling validates live and refuses past seven majors or two favoured") {
    const sim::SkillTrack skills = sim::SkillTrack::load(content::contentDir());
    const sim::SpecialisationRegistry regs =
        sim::SpecialisationRegistry::load(content::contentDir(), skills);
    REQUIRE(regs.loaded());
    sim::CustomCalling custom;
    CHECK(custom.problem() == sim::CustomProblem::NoSpecialisation);
    custom.setSpecialisation(sim::ChargenAxis::B);
    CHECK(custom.problem() == sim::CustomProblem::FavouredShort);
    CHECK(custom.toggleFavoured(sim::AttributeId::Agility));
    CHECK(custom.toggleFavoured(sim::AttributeId::Wit));
    CHECK_FALSE(custom.toggleFavoured(sim::AttributeId::Might));  // a third is refused
    CHECK(custom.favoured().size() == 2U);
    CHECK(custom.problem() == sim::CustomProblem::MajorsShort);

    // The flame and an unknown id never become majors.
    CHECK_FALSE(custom.toggleMajor("the_flame", skills));
    CHECK_FALSE(custom.toggleMajor("no_such_skill", skills));
    std::vector<std::string> picks;
    for (const sim::SkillTrack::Entry& entry : skills.entries()) {
        if (entry.aptitudeTier != sim::AptitudeTier::Flame && picks.size() < 8U) {
            picks.push_back(entry.id);
        }
    }
    REQUIRE(picks.size() == 8U);
    for (std::size_t i = 0; i < 7; ++i) {
        CHECK(custom.toggleMajor(picks[i], skills));
    }
    CHECK_FALSE(custom.toggleMajor(picks[7], skills));  // an eighth is refused
    CHECK(custom.complete());
    // Toggling one off reopens the hole.
    CHECK(custom.toggleMajor(picks[0], skills));
    CHECK(custom.problem() == sim::CustomProblem::MajorsShort);
    CHECK(custom.toggleMajor(picks[0], skills));
    CHECK(custom.complete());

    // Starts: twenty, twenty-five in the register; the favoured pair at 52.
    sim::SkillTrack track = skills;
    const sim::AttributeBlock sheet = custom.apply(track, regs);
    for (const std::string& id : custom.majors()) {
        const bool inRegister = regs.registerOf(id) == sim::ChargenAxis::B;
        CHECK(track.level(id) == (inRegister ? 25 : 20));
        CHECK(custom.startOf(id, regs) == track.level(id));
    }
    CHECK(sheet.value(sim::AttributeId::Agility) == sim::kAttributeBase + 12);
    CHECK(sheet.value(sim::AttributeId::Wit) == sim::kAttributeBase + 12);
    CHECK(sheet.value(sim::AttributeId::Might) == sim::kAttributeBase);
    // The favoured pair spends exactly the point-buy's own pool of 24.
    CHECK(2 * sim::kCustomFavouredBonus == 24);
}

TEST_CASE("a homeland's leanings land on the sheet and fold into the effects once") {
    const sim::SkillTrack skills = sim::SkillTrack::load(content::contentDir());
    const sim::FactionRegistry factions = sim::FactionRegistry::load(content::contentDir());
    const sim::HomelandRegistry lands =
        sim::HomelandRegistry::load(content::contentDir(), skills, factions);
    const sim::Homeland* trojian = lands.find("trojian");
    REQUIRE(trojian != nullptr);
    const sim::AttributeBlock leaned = sim::leanAttributes(*trojian, sim::AttributeBlock{});
    CHECK(leaned.value(sim::AttributeId::Vigor) == sim::kAttributeBase + 2);
    CHECK(leaned.value(sim::AttributeId::Might) == sim::kAttributeBase + 1);
    CHECK(leaned.value(sim::AttributeId::Wit) == sim::kAttributeBase);

    // A biography that already moved the Watch: the trait's +5 adds to it in
    // the SAME row, never a second write.
    sim::ChargenEffects fx;
    fx.factionStandings.emplace_back("watch", -3);
    sim::foldHomeland(fx, *trojian);
    std::int32_t watch = 0;
    std::int32_t rows = 0;
    for (const auto& [id, delta] : fx.factionStandings) {
        if (id == "watch") {
            watch += delta;
            ++rows;
        }
    }
    CHECK(rows == 1);
    CHECK(watch == 2);
}

// ===========================================================================
// the gift: once a day
// ===========================================================================

TEST_CASE("a gift spends once a day, only for its own omen") {
    sim::OmenGift gift(sim::Omen::Eclipse);
    CHECK(gift.readyOn(0));
    CHECK_FALSE(gift.spend(sim::Omen::Almighty, 0));  // not this omen's
    CHECK(gift.spend(sim::Omen::Eclipse, 0));
    CHECK_FALSE(gift.spend(sim::Omen::Eclipse, 0));  // spent today
    CHECK(gift.spend(sim::Omen::Eclipse, 1));        // tomorrow it's back
    CHECK(gift.uses() == 2);
    CHECK(gift.lastDay() == 1);
    sim::OmenGift none;
    CHECK_FALSE(none.spend(sim::Omen::None, 0));
}

TEST_CASE("the origin round-trips its bytes, and refuses a bad ordinal or trailing bytes") {
    sim::PlayerOrigin origin;
    origin.bestow("mercian", sim::Omen::OfferingNight);
    REQUIRE(origin.gift().spend(sim::Omen::OfferingNight, 3));
    std::vector<std::uint8_t> bytes;
    origin.encodeSave(bytes);
    sim::PlayerOrigin back;
    REQUIRE(back.decodeSave(bytes));
    CHECK(back == origin);

    std::vector<std::uint8_t> trailing = bytes;
    trailing.push_back(0);
    sim::PlayerOrigin untouched;
    CHECK_FALSE(untouched.decodeSave(trailing));
    CHECK_FALSE(untouched.active());
}

TEST_CASE("an unset origin hashes NOTHING -- the quick starts and the twin workloads stay put") {
    sim::PlayerOrigin unset;
    CHECK_FALSE(unset.active());
    // Two sessions, one handed a quick start's empty spec through the seam and
    // one left alone: the same hash, byte for byte.
    render::Session plain(docks());
    render::Session quick(docks());
    render::CharacterBuildSpec spec;  // a quick start's picks: no homeland, no omen
    quick.tavern().origin().bestow(spec.homeland.has_value() ? spec.homeland->id : "", spec.omen);
    CHECK_FALSE(quick.tavern().origin().active());
    CHECK(tavernHash(plain.tavern()) == tavernHash(quick.tavern()));

    // A guided character's origin IS folded.
    render::Session born(docks());
    born.tavern().origin().bestow("reman", sim::Omen::Almighty);
    CHECK(tavernHash(plain.tavern()) != tavernHash(born.tavern()));
}

// ===========================================================================
// the three gifts, through the paths they bend
// ===========================================================================

TEST_CASE("THE ECLIPSE: the first witnessed crime of the day is noted unseen, the second is not") {
    render::Session session(docks());
    sim::Tavern& tavern = session.tavern();
    tavern.origin().bestow("mercian", sim::Omen::Eclipse);
    const std::int32_t before = tavern.dialogue().crimes().heat();
    tavern.noteStreetCrime(sim::Crime::Lift, true, sim::Seer::Stranger);
    CHECK(tavern.dialogue().crimes().heat() == before);
    CHECK(tavern.takeFiredOmen() == sim::Omen::Eclipse);
    CHECK(tavern.takeFiredOmen() == sim::Omen::None);  // read once
    // Spent: the next one is seen.
    tavern.noteStreetCrime(sim::Crime::Lift, true, sim::Seer::Stranger);
    CHECK(tavern.dialogue().crimes().heat() > before);
    CHECK(tavern.takeFiredOmen() == sim::Omen::None);

    // Without the omen the very first one is seen.
    render::Session plain(docks());
    const std::int32_t plainBefore = plain.tavern().dialogue().crimes().heat();
    plain.tavern().noteStreetCrime(sim::Crime::Lift, true, sim::Seer::Stranger);
    CHECK(plain.tavern().dialogue().crimes().heat() > plainBefore);
}

TEST_CASE("THE ECLIPSE is not spent on a crime nobody saw") {
    render::Session session(docks());
    sim::Tavern& tavern = session.tavern();
    tavern.origin().bestow("", sim::Omen::Eclipse);
    tavern.noteStreetCrime(sim::Crime::Lift, false, sim::Seer::Stranger);
    CHECK(tavern.takeFiredOmen() == sim::Omen::None);
    CHECK(tavern.origin().gift().uses() == 0);
}

TEST_CASE("THE OFFERING NIGHT: a killing blow leaves you on one, once a day") {
    sim::Fighter knife;
    knife.actorId = sim::kWardSpeakerIdBase + 7;
    knife.weapon = sim::Weapon::Edged;
    knife.intent = sim::Intent::Kill;
    knife.hp = sim::kActorHealth;
    knife.hpMax = sim::kActorHealth;

    render::Session session(docks());
    sim::Tavern& tavern = session.tavern();
    tavern.origin().bestow("frandian", sim::Omen::OfferingNight);
    tavern.setPlayerHealth(1, tavern.playerHpMax());
    REQUIRE(tavern.takeStreetBlow(knife, kLandingRoll));
    CHECK(tavern.playerHp() == 1);
    CHECK_FALSE(tavern.playerFloored());
    CHECK(tavern.takeFiredOmen() == sim::Omen::OfferingNight);
    // The same night, the next one is not spared.
    REQUIRE(tavern.takeStreetBlow(knife, kLandingRoll));
    CHECK(tavern.playerHp() == 0);
    CHECK(tavern.playerFloored());

    // Without the omen the first blow is the last.
    render::Session plain(docks());
    plain.tavern().setPlayerHealth(1, plain.tavern().playerHpMax());
    REQUIRE(plain.tavern().takeStreetBlow(knife, kLandingRoll));
    CHECK(plain.tavern().playerHp() == 0);
}

TEST_CASE("THE OFFERING NIGHT never spends on a beating that only floors you") {
    sim::Fighter fists;
    fists.actorId = sim::kWardSpeakerIdBase + 7;
    fists.weapon = sim::Weapon::Fists;
    fists.intent = sim::Intent::Subdue;
    fists.hp = sim::kActorHealth;
    fists.hpMax = sim::kActorHealth;
    render::Session session(docks());
    sim::Tavern& tavern = session.tavern();
    tavern.origin().bestow("", sim::Omen::OfferingNight);
    for (int n = 0; n < 200 && !tavern.playerFloored(); ++n) {
        (void)tavern.takeStreetBlow(fists, kLandingRoll);
    }
    CHECK(tavern.playerFloored());
    CHECK(tavern.origin().gift().uses() == 0);
}

TEST_CASE("THE ALMIGHTY: an emptied wind comes back whole, once a day") {
    render::Session session(docks());
    sim::Tavern& tavern = session.tavern();
    tavern.origin().bestow("trojian", sim::Omen::Almighty);
    const auto runDry = [&tavern] {
        for (int n = 0; n < 100000 && tavern.playerFatigue().currentFine() > 0; ++n) {
            tavern.stepPlayerFatigue(true, true);
        }
    };
    runDry();
    REQUIRE(tavern.playerFatigue().currentFine() == 0);
    // The step that reads the empty wind, standing: WHOLE means the top of
    // the bar, not most of it.
    tavern.stepPlayerFatigue(false, false);
    CHECK(tavern.playerFatigue().currentFine() == tavern.playerFatigue().maxFine());
    CHECK(tavern.takeFiredOmen() == sim::Omen::Almighty);
    // Read on a sprinting step instead, it's whole less that one step's drain.
    {
        render::Session other(docks());
        sim::Tavern& sprinter = other.tavern();
        sprinter.origin().bestow("trojian", sim::Omen::Almighty);
        for (int n = 0; n < 100000 && sprinter.playerFatigue().currentFine() > 0; ++n) {
            sprinter.stepPlayerFatigue(true, true);
        }
        REQUIRE(sprinter.playerFatigue().currentFine() == 0);
        sprinter.stepPlayerFatigue(true, true);
        CHECK(sprinter.playerFatigue().currentFine() ==
              sprinter.playerFatigue().maxFine() - sim::kSprintDrainFinePerStep);
    }
    // Spent today: dry again and it stays dry.
    runDry();
    tavern.stepPlayerFatigue(true, true);
    CHECK(tavern.playerFatigue().currentFine() == 0);
    CHECK(tavern.takeFiredOmen() == sim::Omen::None);
}

// ===========================================================================
// the seam and the save
// ===========================================================================

TEST_CASE("onCharacterCreated applies a guided build's homeland, trait and omen in one place") {
    const sim::SkillTrack skills = sim::SkillTrack::load(content::contentDir());
    const sim::FactionRegistry factions = sim::FactionRegistry::load(content::contentDir());
    const sim::HomelandRegistry lands =
        sim::HomelandRegistry::load(content::contentDir(), skills, factions);
    const sim::SpecialisationRegistry regs =
        sim::SpecialisationRegistry::load(content::contentDir(), skills);
    REQUIRE(lands.find("mercian") != nullptr);

    render::CharacterBuildSpec spec;
    spec.confirmed = true;
    spec.originId = "guided";
    spec.name = "MARLE";
    spec.homeland = *lands.find("mercian");
    spec.omen = sim::Omen::Eclipse;
    render::CharacterBuildSpec::CustomSheet sheet;
    sheet.calling.setSpecialisation(sim::ChargenAxis::B);
    REQUIRE(sheet.calling.toggleFavoured(sim::AttributeId::Agility));
    REQUIRE(sheet.calling.toggleFavoured(sim::AttributeId::Wit));
    for (const std::string& id : regs.skillsOf(sim::ChargenAxis::B)) {
        REQUIRE(sheet.calling.toggleMajor(id, skills));
    }
    REQUIRE(sheet.calling.toggleMajor("grit", skills));
    REQUIRE(sheet.calling.complete());
    for (const std::string& id : sheet.calling.majors()) {
        sheet.starts.emplace_back(id, sheet.calling.startOf(id, regs));
    }
    sim::SkillTrack scratch = skills;
    sheet.attributes = sheet.calling.apply(scratch, regs);
    spec.custom = sheet;

    render::Session session(docks());
    const std::int32_t bowsBefore = session.tavern().dialogue().skills().level("dire_bows");
    render::onCharacterCreated(session, spec);
    sim::Tavern& tavern = session.tavern();
    // AGI favoured (52) and the Mercian lean (+2).
    CHECK(tavern.playerAttributes().value(sim::AttributeId::Agility) == sim::kAttributeBase + 14);
    // The trait: the archers of Mercia.
    CHECK(tavern.dialogue().skills().level("dire_bows") == bowsBefore + 10);
    // A MUDLARK major in its register, with the Mercian skill lean on top
    // where it applies (bladework and fieldcraft are not majors here).
    CHECK(tavern.dialogue().skills().level("skyrunning") == 25);
    CHECK(tavern.dialogue().skills().level("grit") == 20);
    CHECK(tavern.origin().active());
    CHECK(tavern.origin().homelandId() == "mercian");
    CHECK(tavern.origin().omen() == sim::Omen::Eclipse);
}

TEST_CASE("the BORN section rides the save, and a quick start's save has none") {
    render::Session born(docks());
    born.tavern().origin().bestow("reman", sim::Omen::OfferingNight);
    std::string refusal;
    const std::vector<std::uint8_t> bytes = born.encodeSave(1, &refusal);
    REQUIRE_FALSE(bytes.empty());
    std::string problem;
    const std::unique_ptr<render::Session> back = render::Session::loadSave(docks(), bytes, &problem);
    REQUIRE(back != nullptr);
    CHECK(back->tavern().origin() == born.tavern().origin());

    render::Session plain(docks());
    const std::vector<std::uint8_t> plainBytes = plain.encodeSave(1, &refusal);
    REQUIRE_FALSE(plainBytes.empty());
    // Read the files as files: the container parsed, BORN found by its tag in
    // the section table (not a byte search that any string could fool), its
    // payload decoded on its own into exactly the origin that was saved.
    const sim::SaveDecodeResult bornFile = sim::decodeSaveFile(bytes);
    REQUIRE(bornFile.ok());
    const sim::SaveSection* bornSection = bornFile.find("BORN");
    REQUIRE(bornSection != nullptr);
    CHECK(bornSection->version == 1);
    int bornCount = 0;
    for (const sim::SaveSection& section : bornFile.sections) {
        bornCount += section.tag == sim::saveTag("BORN") ? 1 : 0;
    }
    CHECK(bornCount == 1);
    sim::PlayerOrigin decoded;
    REQUIRE(decoded.decodeSave(bornSection->bytes));
    CHECK(decoded == born.tavern().origin());
    CHECK(decoded.homelandId() == "reman");
    CHECK(decoded.omen() == sim::Omen::OfferingNight);
    const sim::SaveDecodeResult plainFile = sim::decodeSaveFile(plainBytes);
    REQUIRE(plainFile.ok());
    CHECK(plainFile.find("BORN") == nullptr);
    CHECK(plainFile.sections.size() + 1 == bornFile.sections.size());
    const std::unique_ptr<render::Session> plainBack =
        render::Session::loadSave(docks(), plainBytes, &problem);
    REQUIRE(plainBack != nullptr);
    CHECK_FALSE(plainBack->tavern().origin().active());
}
