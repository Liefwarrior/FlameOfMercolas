// PHASE 14 -- the save container and the codecs that fill it.
//
//   CONTAINER  .granasav round trip, its golden bytes, and every way it says
//              no: a flipped bit, a short file, a newer build, a tag twice,
//              junk at the end, not a save at all. Never a partial load.
//   CODECS     every new encodeSave/decodeSave pair: the image round-trips
//              (same bytes out, same hash), a bumped version is refused, and
//              a bad image -- short, long, wrong magic -- leaves the target
//              exactly as it was. That last one is the promise the Tavern's
//              own decode leans on.
//
// The Gull and the body are proved in test_save_tavern.cpp, against the
// real Docks.

#include <doctest/doctest.h>

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/content/crc32c.hpp"
#include "granadad/sim/actor.hpp"
#include "granadad/sim/attributes.hpp"
#include "granadad/sim/barter.hpp"
#include "granadad/sim/casebook.hpp"
#include "granadad/sim/contract.hpp"
#include "granadad/sim/dialogue.hpp"
#include "granadad/sim/fatigue.hpp"
#include "granadad/sim/items.hpp"
#include "granadad/sim/lockpick.hpp"
#include "granadad/sim/questline.hpp"
#include "granadad/sim/radiant_quest.hpp"
#include "granadad/sim/save_bytes.hpp"
#include "granadad/sim/savefile.hpp"
#include "granadad/sim/social.hpp"
#include "granadad/sim/spellforge.hpp"
#include "granadad/sim/stealth.hpp"
#include "granadad/sim/world_hash.hpp"

using namespace granadad::sim;
namespace content = granadad::content;

namespace {

using Bytes = std::vector<std::uint8_t>;

template <typename T>
Bytes imageOf(const T& value) {
    Bytes out;
    value.encodeSave(out);
    return out;
}

template <typename T>
std::uint64_t digestOf(const T& value) {
    HashSink sink(0x5A5A5A5Aull);
    if constexpr (requires { value.hashInto(sink); }) {
        value.hashInto(sink);
    } else {
        const Bytes image = imageOf(value);
        sink.put_bytes(image);
    }
    return sink.finished();
}

/// Decodes `source`'s image onto `fresh`: it lands, it re-encodes to the
/// same bytes, and it hashes the same as the thing it was taken from.
template <typename T>
void checkRoundTrip(const T& source, T fresh) {
    const Bytes image = imageOf(source);
    REQUIRE(fresh.decodeSave(image));
    CHECK(imageOf(fresh) == image);
    CHECK(digestOf(fresh) == digestOf(source));
}

/// Every way a bad image can come in, each against a target that holds
/// something else: refused, and the target is byte-for-byte what it was.
template <typename T>
void checkRefusals(const T& source, T target) {
    const Bytes good = imageOf(source);
    const Bytes before = imageOf(target);
    REQUIRE(good != before);

    Bytes bumped = good;
    bumped[2] = static_cast<std::uint8_t>(bumped[2] + 1U);
    CHECK_FALSE(target.decodeSave(bumped));
    CHECK(imageOf(target) == before);

    Bytes magic = good;
    magic[0] = static_cast<std::uint8_t>(magic[0] ^ 0xFFU);
    CHECK_FALSE(target.decodeSave(magic));
    CHECK(imageOf(target) == before);

    // Short by one byte at the very end: every field but the last has been
    // read by then, so a codec that committed as it went would show it here.
    Bytes cut = good;
    cut.pop_back();
    CHECK_FALSE(target.decodeSave(cut));
    CHECK(imageOf(target) == before);

    Bytes longer = good;
    longer.push_back(0);
    CHECK_FALSE(target.decodeSave(longer));
    CHECK(imageOf(target) == before);

    CHECK_FALSE(target.decodeSave(std::span<const std::uint8_t>{}));
    CHECK(imageOf(target) == before);
}

SaveHeader goldenHeader() {
    SaveHeader header;
    header.revision = "r14";
    header.day = 3;
    header.secondOfDay = 77700;
    header.place = "GULL";
    header.realTimeSeconds = 1765000000ull;
    return header;
}

SaveSection section(std::string_view tag, std::uint8_t version, Bytes bytes) {
    SaveSection out;
    out.tag = saveTag(tag);
    out.version = version;
    out.bytes = std::move(bytes);
    return out;
}

}  // namespace

// ===========================================================================
// CONTAINER
// ===========================================================================

TEST_CASE("a .granasav round-trips its header and every section, in order") {
    const std::vector<SaveSection> sections{
        section("TVRN", 1, Bytes{1, 2, 3, 4, 5}),
        section("BODY", 7, Bytes{}),
        section("CASE", 1, Bytes(300, 0x5A)),
    };
    const Bytes file = encodeSaveFile(goldenHeader(), sections);
    const SaveDecodeResult result = decodeSaveFile(file);
    REQUIRE(result.ok());
    CHECK(result.error == SaveError::None);
    CHECK(result.header.formatVersion == kSaveFormatVersion);
    CHECK(result.header.revision == "r14");
    CHECK(result.header.day == 3);
    CHECK(result.header.secondOfDay == 77700);
    CHECK(result.header.place == "GULL");
    CHECK(result.header.realTimeSeconds == 1765000000ull);
    REQUIRE(result.sections.size() == 3);
    for (std::size_t i = 0; i < sections.size(); ++i) {
        CHECK(result.sections[i].tag == sections[i].tag);
        CHECK(result.sections[i].version == sections[i].version);
        CHECK(result.sections[i].bytes == sections[i].bytes);
    }
    REQUIRE(result.find("BODY") != nullptr);
    CHECK(result.find("BODY")->version == 7);
    CHECK(result.find("NOPE") == nullptr);
    // Sealing the same thing twice is the same bytes.
    CHECK(encodeSaveFile(goldenHeader(), sections) == file);
}

TEST_CASE("the golden bytes of a one-section save") {
    // Pinned by hand: magic, u16 version 1, "r14", day 3, second 77700,
    // "GULL", real time 1765000000, one section, the header CRC32C; then
    // "TEST" v2, four bytes, the section CRC32C. Every byte little-endian. A
    // change here is a change to the FORMAT, and bumps kSaveFormatVersion.
    const Bytes golden{
        0x47, 0x52, 0x41, 0x4E, 0x41, 0x53, 0x41, 0x56, 0x01, 0x00, 0x03, 0x00,
        0x00, 0x00, 0x72, 0x31, 0x34, 0x03, 0x00, 0x00, 0x00, 0x84, 0x2F, 0x01,
        0x00, 0x04, 0x00, 0x00, 0x00, 0x47, 0x55, 0x4C, 0x4C, 0x40, 0xC3, 0x33,
        0x69, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0xC3, 0xE7, 0xF2,
        0x87, 0x54, 0x45, 0x53, 0x54, 0x02, 0x04, 0x00, 0x00, 0x00, 0xDE, 0xAD,
        0xBE, 0xEF, 0x41, 0xEA, 0xE9, 0x94,
    };
    const Bytes file =
        encodeSaveFile(goldenHeader(), {section("TEST", 2, Bytes{0xDE, 0xAD, 0xBE, 0xEF})});
    CHECK(file == golden);
    const SaveDecodeResult result = decodeSaveFile(golden);
    REQUIRE(result.ok());
    REQUIRE(result.sections.size() == 1);
    CHECK(result.sections[0].bytes == Bytes{0xDE, 0xAD, 0xBE, 0xEF});
    // The two checksums are the CRC32C the content reader already uses.
    CHECK(content::crc32c(std::span<const std::uint8_t>(golden.data(), 45)) == 0x87F2E7C3u);
}

TEST_CASE("a flipped bit anywhere is refused whole") {
    const Bytes file = encodeSaveFile(
        goldenHeader(), {section("TVRN", 1, Bytes{9, 8, 7, 6}), section("BODY", 1, Bytes{1})});
    // Every byte after the magic and the version, one at a time. The two
    // checksums between them cover all of it, so not one flip gets through
    // -- and no flip ever hands back a section.
    for (std::size_t i = kSaveMagic.size() + 2U; i < file.size(); ++i) {
        Bytes bent = file;
        bent[i] = static_cast<std::uint8_t>(bent[i] ^ 0x01U);
        const SaveDecodeResult result = decodeSaveFile(bent);
        CAPTURE(i);
        CHECK_FALSE(result.ok());
        CHECK(result.sections.empty());
    }
    // And the plain cases name the checksum.
    Bytes payload = file;
    payload[file.size() - 10U] = static_cast<std::uint8_t>(payload[file.size() - 10U] ^ 0x40U);
    CHECK(decodeSaveFile(payload).error == SaveError::BadCrc);
    Bytes place = file;
    place[29] = static_cast<std::uint8_t>(place[29] ^ 0x20U);  // the "G" of GULL
    CHECK(decodeSaveFile(place).error == SaveError::BadCrc);
    CHECK_FALSE(decodeSaveFile(place).message.empty());
}

TEST_CASE("a save cut short at any length is refused as cut short") {
    const Bytes file = encodeSaveFile(goldenHeader(), {section("TVRN", 1, Bytes{1, 2, 3})});
    for (std::size_t length = 0; length < file.size(); ++length) {
        const SaveDecodeResult result =
            decodeSaveFile(std::span<const std::uint8_t>(file.data(), length));
        CAPTURE(length);
        CHECK(result.error == SaveError::Truncated);
        CHECK(result.sections.empty());
    }
}

TEST_CASE("a newer format, a stranger and a doubled tag are all refused") {
    const Bytes file = encodeSaveFile(goldenHeader(), {section("TVRN", 1, Bytes{1})});

    Bytes newer = file;
    newer[8] = static_cast<std::uint8_t>(kSaveFormatVersion + 1U);
    CHECK(decodeSaveFile(newer).error == SaveError::NewerFormat);
    CHECK(decodeSaveFile(newer).sections.empty());

    Bytes stranger = file;
    stranger[7] = 'X';
    CHECK(decodeSaveFile(stranger).error == SaveError::BadMagic);
    const Bytes text{'h', 'e', 'l', 'l', 'o', ' ', 'w', 'o', 'r', 'l', 'd'};
    CHECK(decodeSaveFile(text).error == SaveError::BadMagic);

    const Bytes doubled = encodeSaveFile(
        goldenHeader(), {section("TVRN", 1, Bytes{1}), section("TVRN", 1, Bytes{2})});
    CHECK(decodeSaveFile(doubled).error == SaveError::DuplicateTag);
    CHECK(decodeSaveFile(doubled).sections.empty());

    Bytes junk = file;
    junk.push_back(0);
    CHECK(decodeSaveFile(junk).error == SaveError::TrailingBytes);
}

// ===========================================================================
// CODECS
// ===========================================================================

TEST_CASE("SkillTrack: the dagger and every level by id") {
    const SkillTrack raws = SkillTrack::load(content::contentDir());
    REQUIRE(raws.loaded());
    SkillTrack track = raws;
    REQUIRE(track.setLevel(kHaggleSkill, 7));
    (void)track.use(kThieverySkill);
    (void)track.use(kThieverySkill);
    track.setAdvanceMultiplierQ8(400);
    checkRoundTrip(track, raws);
    checkRefusals(track, raws);
    // A save that names a skill the raws do not have is refused, not trimmed.
    SkillTrack empty;
    CHECK_FALSE(empty.decodeSave(imageOf(track)));
}

TEST_CASE("AttributeBlock, PlayerFatigue, StealthState: the sheet, the wind, the stance") {
    AttributeBlock sheet;
    sheet.setValue(AttributeId::Might, 61);
    sheet.setValue(AttributeId::Wit, 22);
    checkRoundTrip(sheet, AttributeBlock{});
    checkRefusals(sheet, AttributeBlock{});

    PlayerFatigue wind;
    wind.resetFor(sheet);
    wind.drain(37);
    checkRoundTrip(wind, PlayerFatigue{});
    checkRefusals(wind, PlayerFatigue{});

    StealthState stealth;
    stealth.setStance(Stance::Crouched);
    stealth.setMotion(true, false);
    stealth.makeNoise(40);
    stealth.step();
    checkRoundTrip(stealth, StealthState{});
    checkRefusals(stealth, StealthState{});
}

TEST_CASE("Lockpicking: a half-picked lock resumes where the wire was") {
    Lockpicking wire;
    wire.begin(Lock{3, 4, 2}, 0x4752414E41444144ull, 12);
    wire.moveDepth(2);
    std::int32_t picks = 5;
    (void)wire.probe(picks);
    checkRoundTrip(wire, Lockpicking{});
    checkRefusals(wire, Lockpicking{});
}

TEST_CASE("QuestJournal: rows and the lines the player read") {
    const QuestBook book = QuestBook::load(content::contentDir());
    REQUIRE(book.loaded());
    QuestJournal journal;
    const Questline& line = book.lines().front();
    journal.start(line.id);
    (void)journal.advance(line);
    journal.start("zz-not-a-line");
    journal.bumpCounter("zz-not-a-line", 2);
    checkRoundTrip(journal, QuestJournal{});
    checkRefusals(journal, QuestJournal{});
}

TEST_CASE("ContractBoard and RadiantBoard: every row stored whole") {
    using namespace savebytes;
    // The boards are built by hand here -- a radiant row needs a whole ward
    // to generate, and what is under test is the codec, not the generator.
    Bytes contracts;
    putHead(contracts, 'C', 'B', 1);
    putI32(contracts, 4);   // day
    putI32(contracts, 2);   // paid
    putI32(contracts, 1);   // failed
    putI32(contracts, 90);  // earned
    putU32(contracts, 2);
    for (std::int32_t id : {16, 18}) {
        putI32(contracts, id);
        putStr(contracts, "offer.scalps");
        putStr(contracts, "broker");
        putStr(contracts, "patron");
        putStr(contracts, "source");
        putStr(contracts, "SCALPS FOR THE FLAME");
        putStr(contracts, "Three scalps, by the dusk bell.");
        putStr(contracts, id == 18 ? "a cup with two names filed off" : "");
        putI32(contracts, id == 18 ? 1 : 0);
        putU8(contracts, static_cast<std::uint32_t>(Contraband::Scalp));
        putI32(contracts, 3);
        putI32(contracts, 45);
        putI32(contracts, 4);
        putI32(contracts, 6);
        putU8(contracts, static_cast<std::uint32_t>(id == 18 ? ContractState::Taken
                                                            : ContractState::Offered));
        putBool(contracts, id == 18);
    }
    ContractBoard board;
    REQUIRE(board.decodeSave(contracts));
    CHECK(imageOf(board) == contracts);
    CHECK(board.day() == 4);
    CHECK(board.takenCount() == 1);
    checkRoundTrip(board, ContractBoard{});
    checkRefusals(board, ContractBoard{});

    Bytes errands;
    putHead(errands, 'R', 'B', 1);
    putI32(errands, 2);
    putI32(errands, 1);
    putI32(errands, 30);
    putU32(errands, 1);
    putI32(errands, 9);
    putStr(errands, "fetch.dust");
    putU8(errands, static_cast<std::uint32_t>(RadiantKind::Fetch));
    putStr(errands, "fetch");
    putI32(errands, 112);
    putStr(errands, "Old Hesk");
    putStr(errands, "the Tarwalk");
    putI32(errands, 340);
    putStr(errands, "Mother Sallow");
    putStr(errands, "the fish steps");
    putU8(errands, static_cast<std::uint32_t>(Contraband::Dust));
    putI32(errands, 2);
    putStr(errands, "Two twists of dust off Mother Sallow.");
    putI32(errands, 25);
    putI32(errands, 2);
    putU8(errands, static_cast<std::uint32_t>(RadiantState::Taken));
    RadiantBoard radiant;
    REQUIRE(radiant.decodeSave(errands));
    CHECK(imageOf(radiant) == errands);
    REQUIRE(radiant.objectives().size() == 1);
    CHECK(radiant.objectives()[0].giverName == "Old Hesk");
    checkRoundTrip(radiant, RadiantBoard{});
    checkRefusals(radiant, RadiantBoard{});

    // Rows out of id order are a lie about the board.
    Bytes backwards = contracts;
    backwards[23] = 99;  // first row's id, now above the second's
    ContractBoard untouched;
    CHECK_FALSE(untouched.decodeSave(backwards));
    CHECK(untouched.contracts().empty());
}

TEST_CASE("ForgeBench, Haggle, CorpseLoot: the small ones") {
    ForgeBench bench;
    bench.active = true;
    bench.field = 3;
    bench.axis = EffectKind::Morale;
    bench.mode = EffectMode::OverTime;
    bench.magnitude = 4;
    bench.durationTicks = 120;
    bench.target = TargetShape::Bolt;
    checkRoundTrip(bench, ForgeBench{});
    checkRefusals(bench, ForgeBench{});

    HaggleTerms terms;
    terms.basePrice = 12;
    terms.attitude = Attitude::Warm;
    terms.playerSkill = 5;
    terms.merchantSkill = 20;
    terms.goods = Goods::Drink;
    Haggle haggle;
    haggle.open(terms);
    (void)haggle.offer(6);
    checkRoundTrip(haggle, Haggle{});
    checkRefusals(haggle, Haggle{});

    CorpseLoot loot;
    loot.actorId = 17;
    loot.takenMask = 0x5U;
    checkRoundTrip(loot, CorpseLoot{});
    checkRefusals(loot, CorpseLoot{});
}

TEST_CASE("Casebook: the notes, never the raws") {
    const CasebookRaws raws = CasebookRaws::load(content::contentDir());
    REQUIRE(raws.leads().size() >= 2);
    Casebook book;
    book.begin(raws, 10);
    (void)book.hear(1, 75);
    Casebook fresh;
    fresh.begin(raws, 0);
    checkRoundTrip(book, fresh);
    checkRefusals(book, fresh);
    // A bound book's notes do not land on an unbound one.
    Casebook unbound;
    CHECK_FALSE(unbound.decodeSave(imageOf(book)));
    CHECK_FALSE(unbound.active());
}

TEST_CASE("Actor: what moved, onto the roster's own body") {
    Actor tarn(3, "TARN", "THE TALL", ActorRole::Patron, 150, 70, 19);
    tarn.setActivity(Activity::Brawling);
    tarn.setHealth(9, 24);
    tarn.setCoin(17);
    tarn.setWeapon(Weapon::Blunt);
    tarn.setIntent(Intent::Harm);
    tarn.setFacing(4000);
    tarn.setNpcSwingTimer(5);
    tarn.setNpcWindup(2);
    tarn.setNpcGuard(true);
    tarn.setNpcPendingRoll(0x0123456789ABCDEFull);
    tarn.setRouting(true);
    tarn.setDestination(152, 72, 19);
    const Actor rostered(3, "TARN", "THE TALL", ActorRole::Patron, 140, 60, 19);
    checkRoundTrip(tarn, rostered);
    checkRefusals(tarn, rostered);
    // Never onto somebody else.
    Actor other(4, "TARN", "THE TALL", ActorRole::Patron, 140, 60, 19);
    const Bytes before = imageOf(other);
    CHECK_FALSE(other.decodeSave(imageOf(tarn)));
    CHECK(imageOf(other) == before);
    Actor bouncer(3, "TARN", "THE TALL", ActorRole::Bouncer, 140, 60, 19);
    CHECK_FALSE(bouncer.decodeSave(imageOf(tarn)));
}

TEST_CASE("DialogueDirector: every ledger it carries, conversation closed") {
    const DialogueDirector loaded = DialogueDirector::load(content::contentDir());
    DialogueDirector talk = loaded;
    (void)talk.ledger().record(2, Deed::Struck);
    (void)talk.ledger().record(5, Deed::BoughtDrink);
    REQUIRE(talk.skills().setLevel(kHaggleSkill, 9));
    talk.noteCrime(Crime::Lift, true);
    talk.postContracts(2, 0xC0FFEEull);
    for (const Contract& row : talk.contracts().contracts()) {
        if (row.state == ContractState::Offered) {
            REQUIRE(talk.contracts().take(row.id) == TakeResult::Taken);
            break;
        }
    }
    talk.setTone(Tone::Blunt);
    talk.journal().start("zz-a-line");
    checkRoundTrip(talk, loaded);
    checkRefusals(talk, loaded);
}
