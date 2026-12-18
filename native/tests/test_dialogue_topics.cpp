// Phase 12a (OBLIVION-PLAN section 8.6): Morrowind-style keyword dialogue --
// shipped 25-topic catalog & content linter, negative linter checks, inline
// {id|surface} marker parsing, 5-tier deterministic answer resolution,
// LearnedTopics + TD v1 save codec, Tavern/Session wiring (leads + letters),
// and conditional LT12 hash fold + determinism proof.

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/barks.hpp"
#include "granadad/sim/casebook.hpp"
#include "granadad/sim/dialogue.hpp"
#include "granadad/sim/dialogue_topics.hpp"
#include "granadad/sim/faction.hpp"
#include "granadad/sim/letters.hpp"
#include "granadad/sim/notables.hpp"
#include "granadad/sim/tavern.hpp"
#include "granadad/sim/world_hash.hpp"

namespace content = granadad::content;
namespace render = granadad::render;
using namespace granadad::sim;

namespace {

bool hasIssueContaining(const std::vector<DialogueLintIssue>& issues, std::string_view needle) {
    for (const DialogueLintIssue& issue : issues) {
        if (issue.message.find(needle) != std::string_view::npos ||
            issue.subject.find(needle) != std::string_view::npos ||
            issue.file.find(needle) != std::string_view::npos) {
            return true;
        }
    }
    return false;
}

std::string makeBaseDeflectionsJson() {
    static constexpr const char* kAttitudes[] = {"hostile", "cold", "neutral",
                                                 "warm",    "friend", "kin"};
    static constexpr const char* kTones[] = {"polite", "normal", "blunt"};
    std::string json = R"({"id":"test_deflect","deflections":[)";
    bool first = true;
    for (const char* att : kAttitudes) {
        for (const char* tn : kTones) {
            if (!first) {
                json += ",";
            }
            first = false;
            json += R"({"attitude":")";
            json += att;
            json += R"(","tone":")";
            json += tn;
            json += R"(","text":"Nothing on that.","canon":"test","provenance":"test"})";
        }
    }
    json += "]}";
    return json;
}

Speaker makeSpeaker(std::string notableId, JobFamily family, std::string factionId,
                    std::int32_t actorId = 100, std::string name = "Test Speaker",
                    bool beast = false) {
    Speaker s;
    s.actorId = actorId;
    s.name = std::move(name);
    s.notableId = std::move(notableId);
    s.family = family;
    s.factionId = std::move(factionId);
    s.beast = beast;
    return s;
}

}  // namespace

TEST_CASE("Shipped Phase 12a dialogue catalog loads and passes linter with zero issues") {
    const auto dir = content::contentDir();
    const TopicCatalog catalog = TopicCatalog::load(dir);
    const NotableRegistry notables = NotableRegistry::load(dir);
    const FactionRegistry factions = FactionRegistry::load(dir);
    const CasebookRaws casebook = CasebookRaws::load(dir);
    const LetterRaws letters = LetterRaws::load(dir);

    REQUIRE(catalog.loaded());
    REQUIRE(notables.loaded());
    REQUIRE(factions.loaded());
    REQUIRE(casebook.loaded());
    REQUIRE(letters.loaded());

    CHECK(catalog.size() == 25U);
    CHECK_FALSE(catalog.personAnswers().empty());
    CHECK_FALSE(catalog.jobAnswers().empty());
    CHECK_FALSE(catalog.factionAnswers().empty());
    CHECK(catalog.deflections().size() >= 18U);

    const std::vector<DialogueLintIssue> issues =
        lintDialogueCatalog(catalog, notables, factions, casebook, letters);
    for (const DialogueLintIssue& issue : issues) {
        INFO("[", issue.file, "] ", issue.subject, ": ", issue.message);
        CHECK(false);
    }
    CHECK(issues.empty());
}

TEST_CASE("the prose check refuses asmodeus, and keeps the bare 'seventh' to dialogue") {
    // AUDIT ROUND 5 (A20): asmodeus joined the list (61830831) with no test.
    const auto dir = content::contentDir();
    const NotableRegistry notables = NotableRegistry::load(dir);
    const FactionRegistry factions = FactionRegistry::load(dir);
    const CasebookRaws casebook = CasebookRaws::load(dir);
    const LetterRaws letters = LetterRaws::load(dir);
    const std::string topics = R"({
        "topics": [
            {"id":"alpha","title":"ALPHA","publicRumor":true,"general":"They say Asmodeus walks the Tarwalk.","canon":"c","provenance":"p"}
        ]
    })";
    const TopicCatalog cat =
        TopicCatalog::loadFromStrings(topics, R"({"answers":[]})", R"({"answers":[]})",
                                      R"({"answers":[]})", makeBaseDeflectionsJson());
    const auto issues = lintDialogueCatalog(cat, notables, factions, casebook, letters);
    CHECK(hasIssueContaining(issues, "forbidden canon term 'asmodeus'"));

    // The term itself, both scopes, any case.
    CHECK(forbiddenCanonTerm("ASMODEUS KNOWS", false) == "asmodeus");
    CHECK(forbiddenCanonTerm("asmodeus knows", true) == "asmodeus");
    CHECK(forbiddenCanonTerm("THE Y'MARR'S ECLIPSE", false) == "y'marr");
    CHECK(forbiddenCanonTerm("ONE OF THE SEVEN POWERS", false) == "seven powers");
    // "seventh" as a plain ordinal is fine outside a conversation, and still
    // forbidden in one -- the rule's old scope, kept.
    CHECK(forbiddenCanonTerm("THE SEVENTH SLOT", false).empty());
    CHECK(forbiddenCanonTerm("ON THE SEVENTH NIGHT", false).empty());
    CHECK(forbiddenCanonTerm("THE SEVENTH SLOT", true) == "seventh");
    CHECK(forbiddenCanonTerm("A BOWL KEPT BACK FOR YOU", true).empty());
}

TEST_CASE("Negative dialogue linter cases catch malformed markers, missing answers, broken refs, bad glyphs, and canon breaks") {
    const auto dir = content::contentDir();
    const NotableRegistry notables = NotableRegistry::load(dir);
    const FactionRegistry factions = FactionRegistry::load(dir);
    const CasebookRaws casebook = CasebookRaws::load(dir);
    const LetterRaws letters = LetterRaws::load(dir);
    const std::string baseDeflect = makeBaseDeflectionsJson();

    const std::string validTopics = R"({
        "topics": [
            {"id":"alpha","title":"ALPHA","publicRumor":true,"general":"About {beta|Beta}.","canon":"c","provenance":"p"},
            {"id":"beta","title":"BETA","publicRumor":true,"general":"Beta news.","canon":"c","provenance":"p"}
        ]
    })";

    SUBCASE("unclosed, stray, nested, and multi-pipe markers") {
        const std::string badTopics = R"({
            "topics": [
                {"id":"t1","title":"T1","publicRumor":true,"general":"Unclosed {alpha","canon":"c","provenance":"p"},
                {"id":"t2","title":"T2","publicRumor":true,"general":"Stray } brace","canon":"c","provenance":"p"},
                {"id":"t3","title":"T3","publicRumor":true,"general":"Nested {a{b}}","canon":"c","provenance":"p"},
                {"id":"t4","title":"T4","publicRumor":true,"general":"Pipe {t1|a|b}","canon":"c","provenance":"p"},
                {"id":"t5","title":"T5","publicRumor":true,"general":"Unknown {missing-topic}","canon":"c","provenance":"p"}
            ]
        })";
        const TopicCatalog cat =
            TopicCatalog::loadFromStrings(badTopics, R"({"answers":[]})", R"({"answers":[]})",
                                          R"({"answers":[]})", baseDeflect);
        const auto issues = lintDialogueCatalog(cat, notables, factions, casebook, letters);
        CHECK(hasIssueContaining(issues, "unclosed"));
        CHECK(hasIssueContaining(issues, "stray"));
        CHECK(hasIssueContaining(issues, "nested"));
        CHECK(hasIssueContaining(issues, "multiple '|'"));
        CHECK(hasIssueContaining(issues, "unknown topic"));
    }

    SUBCASE("topic with zero answers, missing canon/provenance, and broken cross-references") {
        const std::string badTopics = R"({
            "topics": [
                {"id":"empty-topic","title":"EMPTY","rumorHistory":"bad-hist","linkedLead":"bad-lead","linkedLetter":"bad-letter"},
                {"id":"unreachable-gen","title":"UNREACH","publicRumor":false,"general":"Hidden.","canon":"c","provenance":"p"},
                {"id":"both-gates","title":"BOTH","rumorHistory":"vess-brakk-rivalry","publicRumor":true,"general":"Both.","canon":"c","provenance":"p"},
                {"id":"pub-no-gen","title":"NOGEN","publicRumor":true,"canon":"c","provenance":"p"}
            ]
        })";
        const std::string badPerson = R"({"answers":[
            {"topic":"unreachable-gen","person":"no-such-person","text":"Hi","canon":"","provenance":""}
        ]})";
        const std::string badJob = R"({"answers":[
            {"topic":"unreachable-gen","job":"astronaut","text":"Undrawable [text]_","canon":"c","provenance":"p"}
        ]})";
        const std::string badFaction = R"({"answers":[
            {"topic":"unreachable-gen","faction":"no-guild","minAttitude":"warm","text":"Seven systems and Y'marr","canon":"c","provenance":"p"}
        ]})";
        const TopicCatalog cat =
            TopicCatalog::loadFromStrings(badTopics, badPerson, badJob, badFaction, baseDeflect);
        const auto issues = lintDialogueCatalog(cat, notables, factions, casebook, letters);
        CHECK(hasIssueContaining(issues, "no non-deflection answer"));
        CHECK(hasIssueContaining(issues, "missing canon"));
        CHECK(hasIssueContaining(issues, "missing provenance"));
        CHECK(hasIssueContaining(issues, "unknown rumorHistory"));
        CHECK(hasIssueContaining(issues, "unknown linkedLead"));
        CHECK(hasIssueContaining(issues, "unknown linkedLetter"));
        CHECK(hasIssueContaining(issues, "unreachable"));
        CHECK(hasIssueContaining(issues, "contradictory Tier 4 gate"));
        CHECK(hasIssueContaining(issues, "publicRumor set without a general answer"));
        CHECK(hasIssueContaining(issues, "unknown notable person"));
        CHECK(hasIssueContaining(issues, "unknown speaking job family"));
        CHECK(hasIssueContaining(issues, "unknown faction"));
        CHECK(hasIssueContaining(issues, "undrawable character"));
        CHECK(hasIssueContaining(issues, "forbidden canon term"));
    }

    SUBCASE("self-links, self-teaches, and shadowed faction answers") {
        const std::string selfTopics = R"({
            "topics": [
                {"id":"alpha","title":"ALPHA","publicRumor":true,"teaches":["alpha"],"general":"Loop {alpha|here}.","canon":"c","provenance":"p"}
            ]
        })";
        const std::string jobRow = R"({"answers":[
            {"topic":"alpha","job":"watch","text":"Watch handles this.","canon":"c","provenance":"p"}
        ]})";
        const std::string factionRow = R"({"answers":[
            {"topic":"alpha","faction":"watch","minAttitude":"neutral","text":"Shadowed Watch line.","canon":"c","provenance":"p"}
        ]})";
        const TopicCatalog cat = TopicCatalog::loadFromStrings(
            selfTopics, R"({"answers":[]})", jobRow, factionRow, baseDeflect);
        const auto issues = lintDialogueCatalog(cat, notables, factions, casebook, letters);
        CHECK(hasIssueContaining(issues, "self-link marker"));
        CHECK(hasIssueContaining(issues, "topic teaches itself"));
        CHECK(hasIssueContaining(issues, "completely shadowed by answers_job.json"));
    }

    SUBCASE("duplicate topic id and missing deflection cell") {
        const std::string dupTopics = R"({
            "topics": [
                {"id":"alpha","title":"ALPHA","publicRumor":true,"general":"One.","canon":"c","provenance":"p"},
                {"id":"alpha","title":"ALPHA","publicRumor":true,"general":"Two.","canon":"c","provenance":"p"}
            ]
        })";
        const std::string incompleteDeflect = R"({"deflections":[
            {"attitude":"neutral","tone":"normal","text":"Only one.","canon":"c","provenance":"p"}
        ]})";
        const TopicCatalog cat = TopicCatalog::loadFromStrings(
            dupTopics, R"({"answers":[]})", R"({"answers":[]})", R"({"answers":[]})",
            incompleteDeflect);
        const auto issues = lintDialogueCatalog(cat, notables, factions, casebook, letters);
        CHECK(hasIssueContaining(issues, "duplicate topic id"));
        CHECK(hasIssueContaining(issues, "missing base deflection coverage"));
    }
}

TEST_CASE("parseTopicMarkers extracts {id} and {id|surface} byte spans cleanly") {
    const TopicCatalog cat = TopicCatalog::load(content::contentDir());
    REQUIRE(cat.loaded());

    const ParsedTopicText p = parseTopicMarkers(
        "Check {the-outfall} and ask about {weighed|the weighhouse} tonight.", &cat);
    REQUIRE(p.valid);
    REQUIRE(p.spans.size() == 2U);
    CHECK(p.plainText == "Check THE OUTFALL and ask about the weighhouse tonight.");
    CHECK(p.spans[0].topicId == "the-outfall");
    CHECK(p.plainText.substr(p.spans[0].start, p.spans[0].length) == "THE OUTFALL");
    CHECK(p.spans[1].topicId == "weighed");
    CHECK(p.plainText.substr(p.spans[1].start, p.spans[1].length) == "the weighhouse");

    CHECK_FALSE(parseTopicMarkers("Bad {unclosed", &cat).valid);
    CHECK_FALSE(parseTopicMarkers("Bad } stray", &cat).valid);
    CHECK_FALSE(parseTopicMarkers("Bad {a{b}}", &cat).valid);
    CHECK_FALSE(parseTopicMarkers("Bad {a|b|c}", &cat).valid);
    CHECK_FALSE(parseTopicMarkers("Bad {}", &cat).valid);
    CHECK_FALSE(parseTopicMarkers("Bad {|x}", &cat).valid);
    CHECK_FALSE(parseTopicMarkers("Bad {x|}", &cat).valid);
}

TEST_CASE("5-tier answer resolution respects Person > Job > Faction > General > Deflection without RNG or persuasion checks") {
    const auto dir = content::contentDir();
    const TopicCatalog cat = TopicCatalog::load(dir);
    const NotableRegistry notables = NotableRegistry::load(dir);
    REQUIRE(cat.loaded());
    REQUIRE(notables.loaded());

    // Tier 1: Person beats Job, Faction, General, Deflection.
    const Speaker maell = makeSpeaker("maell", JobFamily::Clergy, "temple", 10, "Father Maell");
    const ResolvedTopicAnswer t1 = cat.resolveAnswer(
        maell, Attitude::Neutral, Attitude::Neutral, Tone::Normal, "the-bloodletter", notables);
    CHECK(t1.tier == TopicAnswerTier::Person);
    CHECK(t1.rawText.find("flagstones") != std::string::npos);

    // Tier 2: Job beats Faction, General, Deflection (unnamed Watchman).
    const Speaker unnamedWatch =
        makeSpeaker("", JobFamily::Watch, "watch", 11, "Saltgate Watchman");
    const ResolvedTopicAnswer t2 = cat.resolveAnswer(
        unnamedWatch, Attitude::Warm, Attitude::Warm, Tone::Normal, "the-bloodletter", notables);
    CHECK(t2.tier == TopicAnswerTier::Job);

    // Tier 3: Faction band gated deterministically by toneAttitude(), using real faction/job pairs.
    const Speaker watchMember = makeSpeaker("", JobFamily::Watch, "watch", 12, "Saltgate Guard");
    const ResolvedTopicAnswer fNeutral = cat.resolveAnswer(
        watchMember, Attitude::Neutral, Attitude::Neutral, Tone::Normal, "saltgate-watch",
        notables);
    CHECK(fNeutral.tier == TopicAnswerTier::Faction);
    CHECK(fNeutral.rawText.find("king's peace") != std::string::npos);

    const ResolvedTopicAnswer fWarm = cat.resolveAnswer(
        watchMember, Attitude::Neutral, Attitude::Warm, Tone::Polite, "saltgate-watch", notables);
    CHECK(fWarm.tier == TopicAnswerTier::Faction);
    CHECK(fWarm.rawText.find("Harl's Yard") != std::string::npos);

    const Speaker skyrunnerMember =
        makeSpeaker("", JobFamily::Wastrel, "skyrunners", 18, "Roof Runner");
    const ResolvedTopicAnswer sCold = cat.resolveAnswer(
        skyrunnerMember, Attitude::Cold, Attitude::Cold, Tone::Normal, "the-skyrunners", notables);
    CHECK(sCold.tier == TopicAnswerTier::Faction);
    CHECK(sCold.rawText.find("high slates") != std::string::npos);
    const ResolvedTopicAnswer sWarm = cat.resolveAnswer(
        skyrunnerMember, Attitude::Neutral, Attitude::Warm, Tone::Polite, "the-skyrunners",
        notables);
    CHECK(sWarm.tier == TopicAnswerTier::Faction);
    CHECK(sWarm.rawText.find("roof-trust") != std::string::npos);

    const Speaker merchantMember =
        makeSpeaker("", JobFamily::Trade, "merchants", 19, "Row Merchant");
    const ResolvedTopicAnswer mNeutral = cat.resolveAnswer(
        merchantMember, Attitude::Neutral, Attitude::Neutral, Tone::Normal, "weighhouse-ledger",
        notables);
    CHECK(mNeutral.tier == TopicAnswerTier::Faction);
    CHECK(mNeutral.rawText.find("Merchant Row") != std::string::npos);
    const ResolvedTopicAnswer mWarm = cat.resolveAnswer(
        merchantMember, Attitude::Neutral, Attitude::Warm, Tone::Polite, "weighhouse-ledger",
        notables);
    CHECK(mWarm.tier == TopicAnswerTier::Faction);
    CHECK(mWarm.rawText.find("guild-friends") != std::string::npos);

    // Tier 4a: rumorHistory-gated General (sedge is a knower of gilt-crell-erasure; venn is not).
    const Speaker sedge = makeSpeaker("sedge", JobFamily::Trade, "", 13, "Widow Sedge");
    const Speaker venn = makeSpeaker("venn", JobFamily::Trade, "", 14, "Master Venn");
    const ResolvedTopicAnswer rLicensed = cat.resolveAnswer(
        sedge, Attitude::Neutral, Attitude::Neutral, Tone::Normal, "vanished-clerk", notables);
    CHECK(rLicensed.tier == TopicAnswerTier::Person);  // sedge has a Tier 1 row on vanished-clerk

    // Use harls-yard (rumorHistory = harl-quayward-silence; dagny is a knower, venn is not).
    const Speaker dagny = makeSpeaker("dagny", JobFamily::Trade, "", 15, "Dagny");
    const ResolvedTopicAnswer rKnower = cat.resolveAnswer(
        dagny, Attitude::Neutral, Attitude::Neutral, Tone::Normal, "harls-yard", notables);
    CHECK(rKnower.tier == TopicAnswerTier::General);
    const ResolvedTopicAnswer rUnlicensed = cat.resolveAnswer(
        venn, Attitude::Neutral, Attitude::Neutral, Tone::Normal, "harls-yard", notables);
    CHECK(rUnlicensed.tier == TopicAnswerTier::Deflection);

    // Tier 4b: publicRumor gated by non-beast + toneAttitude >= Neutral.
    const Speaker neutralSerf = makeSpeaker("", JobFamily::Serf, "", 16, "Dock Serf");
    const ResolvedTopicAnswer pubNeutral = cat.resolveAnswer(
        neutralSerf, Attitude::Neutral, Attitude::Neutral, Tone::Normal, "the-flame", notables);
    CHECK(pubNeutral.tier == TopicAnswerTier::General);
    const ResolvedTopicAnswer pubCold = cat.resolveAnswer(
        neutralSerf, Attitude::Cold, Attitude::Cold, Tone::Normal, "the-flame", notables);
    CHECK(pubCold.tier == TopicAnswerTier::Deflection);

    // Tier 5: All 18 (attitude, tone) base cells + job family overrides.
    const Speaker jobWatch = makeSpeaker("", JobFamily::Watch, "", 17, "Guard");
    const ResolvedTopicAnswer defWatch = cat.resolveAnswer(
        jobWatch, Attitude::Neutral, Attitude::Neutral, Tone::Normal, "black-ichor", notables);
    CHECK(defWatch.tier == TopicAnswerTier::Deflection);
    CHECK(defWatch.rawText.find("Saltgate") != std::string::npos);

    for (std::uint8_t a = 0; a < 6; ++a) {
        for (std::uint8_t t = 0; t < 3; ++t) {
            const ResolvedTopicAnswer d = cat.resolveAnswer(
                neutralSerf, static_cast<Attitude>(a), static_cast<Attitude>(a),
                static_cast<Tone>(t), "black-ichor", notables);
            CHECK(d.tier == TopicAnswerTier::Deflection);
            CHECK_FALSE(d.rawText.empty());
        }
    }
}

TEST_CASE("Learning from replies, leads, and letters, NEW badge, non-overwrite, and asking any non-beast speaker") {
    const auto dir = content::contentDir();
    DialogueDirector talk = DialogueDirector::load(dir);

    // Learning from lead sets Notes source, NEW badge true, and never overwrites on repeat.
    const std::vector<std::string> leadAdded = talk.learnFromLead("mission-backroom", 42);
    REQUIRE(leadAdded.size() == 2U);
    CHECK(talk.learnedTopics().knows("the-bloodletter"));
    CHECK(talk.learnedTopics().knows("mission-body"));
    CHECK(talk.learnedTopics().isNew("the-bloodletter"));
    CHECK(talk.learnedTopics().find("the-bloodletter")->source == LearnedSource::Notes);
    CHECK(talk.learnedTopics().find("the-bloodletter")->learnedTurn == 42);

    CHECK(talk.learnFromLead("mission-backroom", 99).empty());
    CHECK(talk.learnedTopics().find("the-bloodletter")->learnedTurn == 42);

    // Open conversation with unnamed street speaker: Keyword topics appear.
    const Speaker dockWorker = makeSpeaker("", JobFamily::Serf, "", 200, "Dock Hand");
    REQUIRE(talk.open(dockWorker, 8 * 3600));
    bool sawBloodletterTopic = false;
    for (const Topic& top : talk.topics()) {
        if (top.kind == TopicKind::Keyword && top.arg == "the-bloodletter") {
            sawBloodletterTopic = true;
            break;
        }
    }
    CHECK(sawBloodletterTopic);

    // Asking the topic clears its NEW badge and teaches linked keywords recursively.
    const Reply rep = talk.askTopic("the-bloodletter", 55);
    CHECK(rep.ok);
    CHECK(rep.kind == TopicKind::Keyword);
    CHECK(rep.matchedTopicId == "the-bloodletter");
    CHECK_FALSE(talk.learnedTopics().isNew("the-bloodletter"));
    CHECK(talk.learnedTopics().knows("the-outfall"));
    CHECK(talk.learnedTopics().find("the-outfall")->source == LearnedSource::Reply);
    CHECK(talk.learnedTopics().find("the-outfall")->learnedFromName == "Dock Hand");
    CHECK(talk.learnedTopics().find("the-outfall")->learnedTurn == 55);
    talk.close();

    // Beast speakers never expose Keyword topics and askTopic refuses them.
    const Speaker gullRat = makeSpeaker("", JobFamily::Beast, "", 201, "Quay Gull", true);
    REQUIRE(talk.open(gullRat, 8 * 3600));
    for (const Topic& top : talk.topics()) {
        CHECK(top.kind != TopicKind::Keyword);
    }
    CHECK_FALSE(talk.askTopic("the-bloodletter", 60).ok);
    talk.close();

    // Session integration: examining mission-backroom learns lead topics; opening
    // maell-letter-1 learns letter topics.
    const CasebookRaws cbRaws = CasebookRaws::load(dir);
    const std::int32_t missionIdx = cbRaws.indexOf("mission-backroom");
    const std::int32_t flagstonesIdx = cbRaws.indexOf("mission-flagstones");
    REQUIRE(missionIdx >= 0);
    REQUIRE(flagstonesIdx >= 0);
    const LeadSite backroomSite = cbRaws.leads()[static_cast<std::size_t>(missionIdx)].site;
    const LeadSite flagstoneSite = cbRaws.leads()[static_cast<std::size_t>(flagstonesIdx)].site;

    render::SessionConfig cfg;
    cfg.contentDir = dir;
    cfg.timeOfDay = 8 * 3600;
    cfg.spawnX = backroomSite.x;
    cfg.spawnY = backroomSite.y;
    cfg.spawnBand = backroomSite.band;
    render::Session session(cfg);
    session.stepMany(MoveInput{}, 2);

    session.examine();
    CHECK(session.tavern().dialogue().learnedTopics().knows("the-bloodletter"));
    CHECK(session.tavern().dialogue().learnedTopics().knows("mission-body"));

    // Read flagstones via casebook so maell-letter-1 unlocks, then open it via Letters UI.
    (void)session.casebook().look(flagstoneSite.x, flagstoneSite.y, flagstoneSite.band);
    session.toggleLetters();
    REQUIRE(session.lettersOpen());
    REQUIRE_FALSE(session.dialogueView().topics.empty());
    session.chooseVisibleTopic(0);
    CHECK(session.tavern().dialogue().learnedTopics().knows("black-ichor"));
    CHECK(session.tavern().dialogue().learnedTopics().find("black-ichor")->source ==
          LearnedSource::Letter);
    session.closeConversation();

    // End-to-end Session conversation on the street AND in the Gull: pick TopicKind::Keyword
    // through Session::chooseTopic / chooseVisibleTopic and verify reply, NEW badge, taught
    // keywords, and valid cursor.
    auto findKeywordTopicIndex = [&](std::string_view id) -> int {
        const auto& topics = session.tavern().dialogue().topics();
        for (std::size_t i = 0; i < topics.size(); ++i) {
            if (topics[i].kind == TopicKind::Keyword && topics[i].arg == id) {
                return static_cast<int>(i);
            }
        }
        return -1;
    };

    // Street ward conversation
    const WardActor* wardTarget = nullptr;
    for (const WardActor& a : session.people().actors()) {
        if (a.visible() && isPerson(a.type) && !a.dead && !a.floored() &&
            a.band == session.body().band()) {
            wardTarget = &a;
            break;
        }
    }
    REQUIRE(wardTarget != nullptr);
    session.body().placeAt(wardTarget->x, wardTarget->y, wardTarget->band);
    session.stepMany(MoveInput{}, 1);
    session.interact();
    REQUIRE(session.talking());
    const int wardIdx = findKeywordTopicIndex("the-bloodletter");
    REQUIRE(wardIdx >= 0);
    REQUIRE(session.tavern().dialogue().learnedTopics().isNew("the-bloodletter"));
    (void)session.chooseTopic(static_cast<std::size_t>(wardIdx));
    {
        const render::DialogueViewState dv = session.dialogueView();
        CHECK(dv.open);
        CHECK_FALSE(dv.line.empty());
        CHECK(dv.line.find('{') == std::string::npos);
        CHECK(dv.line.find('}') == std::string::npos);
        CHECK_FALSE(session.tavern().dialogue().learnedTopics().isNew("the-bloodletter"));
        CHECK(session.tavern().dialogue().learnedTopics().knows("the-outfall"));
        CHECK(findKeywordTopicIndex("the-outfall") >= 0);
        CHECK(dv.cursor >= 0);
        CHECK(dv.cursor < static_cast<int>(dv.topics.size()));
    }
    session.closeConversation();

    // Gull tavern conversation
    const Actor* gullTarget = nullptr;
    for (const Actor& a : session.tavern().actors()) {
        if (a.present() && a.role() != ActorRole::Vermin) {
            gullTarget = &a;
            break;
        }
    }
    REQUIRE(gullTarget != nullptr);
    session.body().placeAt(gullTarget->tileX(), gullTarget->tileY(), gullTarget->band());
    session.stepMany(MoveInput{}, 1);
    REQUIRE(session.tavern().talkTo());
    const int gullIdx = findKeywordTopicIndex("mission-body");
    REQUIRE(gullIdx >= 0);
    (void)session.chooseTopic(static_cast<std::size_t>(gullIdx));
    {
        const render::DialogueViewState dv = session.dialogueView();
        CHECK(dv.open);
        CHECK_FALSE(dv.line.empty());
        CHECK(dv.line.find('{') == std::string::npos);
        CHECK(dv.line.find('}') == std::string::npos);
        CHECK_FALSE(session.tavern().dialogue().learnedTopics().isNew("mission-body"));
        CHECK(dv.cursor >= 0);
        CHECK(dv.cursor < static_cast<int>(dv.topics.size()));
    }
    session.closeConversation();
}

TEST_CASE("TD v1 codec and Tavern::encodeDialogueTopics round-trip and reject malformed/duplicate/unknown payloads atomically") {
    const TopicCatalog cat = TopicCatalog::load(content::contentDir());
    REQUIRE(cat.loaded());

    LearnedTopics src;
    REQUIRE(src.learn("the-bloodletter", 12, 5, "Father Maell", LearnedSource::Reply));
    REQUIRE(src.learn("black-ichor", 30, -1, "LETTER", LearnedSource::Letter));
    src.markSeen("the-bloodletter");

    const std::vector<std::uint8_t> bytes = src.encode();
    LearnedTopics dst;
    REQUIRE(LearnedTopics::decode(bytes.data(), bytes.size(), dst, &cat));
    CHECK(dst.encode() == bytes);
    CHECK_FALSE(dst.isNew("the-bloodletter"));
    CHECK(dst.isNew("black-ichor"));
    CHECK(dst.find("black-ichor")->source == LearnedSource::Letter);

    // Malformed payloads must fail AND leave `dst` unmodified.
    const std::vector<std::uint8_t> expectedBytes = dst.encode();
    {
        auto badMagic = bytes;
        badMagic[0] = 'X';
        CHECK_FALSE(LearnedTopics::decode(badMagic.data(), badMagic.size(), dst, &cat));
        CHECK(dst.encode() == expectedBytes);
    }
    {
        auto badVer = bytes;
        badVer[2] = 2;
        CHECK_FALSE(LearnedTopics::decode(badVer.data(), badVer.size(), dst, &cat));
        CHECK(dst.encode() == expectedBytes);
    }
    {
        auto badFlags = bytes;
        badFlags[3] = 1;
        CHECK_FALSE(LearnedTopics::decode(badFlags.data(), badFlags.size(), dst, &cat));
        CHECK(dst.encode() == expectedBytes);
    }
    {
        auto truncated = bytes;
        truncated.pop_back();
        CHECK_FALSE(LearnedTopics::decode(truncated.data(), truncated.size(), dst, &cat));
        CHECK(dst.encode() == expectedBytes);
    }
    {
        auto trailing = bytes;
        trailing.push_back(0);
        CHECK_FALSE(LearnedTopics::decode(trailing.data(), trailing.size(), dst, &cat));
        CHECK(dst.encode() == expectedBytes);
    }
    {
        LearnedTopics unknown;
        unknown.learn("not-in-catalog", 1, -1, "NONE", LearnedSource::Notes);
        const auto badTopicBytes = unknown.encode();
        CHECK_FALSE(LearnedTopics::decode(badTopicBytes.data(), badTopicBytes.size(), dst, &cat));
        CHECK(dst.encode() == expectedBytes);
    }
    {
        // Duplicate topic record crafted directly.
        LearnedTopics one;
        one.learn("the-outfall", 1, -1, "A", LearnedSource::Notes);
        auto dup = one.encode();
        dup[4] = 2;  // count = 2
        dup.insert(dup.end(), dup.begin() + 8, dup.end());
        CHECK_FALSE(LearnedTopics::decode(dup.data(), dup.size(), dst, &cat));
        CHECK(dst.encode() == expectedBytes);
    }
    {
        // Negative learnedTurn (-1) rejected atomically.
        LearnedTopics negTurn;
        negTurn.learn("the-outfall", -1, 0, "Maell", LearnedSource::Reply);
        const auto bad = negTurn.encode();
        CHECK_FALSE(LearnedTopics::decode(bad.data(), bad.size(), dst, &cat));
        CHECK(dst.encode() == expectedBytes);
    }
    {
        // Invalid learnedFromId (< -1) rejected atomically.
        LearnedTopics badFrom;
        badFrom.learn("the-outfall", 1, -2, "Maell", LearnedSource::Reply);
        const auto bad = badFrom.encode();
        CHECK_FALSE(LearnedTopics::decode(bad.data(), bad.size(), dst, &cat));
        CHECK(dst.encode() == expectedBytes);
    }
    {
        // Non-drawable / control byte in learnedFromName rejected atomically.
        LearnedTopics ctrlName;
        ctrlName.learn("the-outfall", 1, 0, "Bad\x01Name", LearnedSource::Reply);
        const auto bad = ctrlName.encode();
        CHECK_FALSE(LearnedTopics::decode(bad.data(), bad.size(), dst, &cat));
        CHECK(dst.encode() == expectedBytes);
    }

    // Tavern wrapper round-trip.
    render::SessionConfig tavCfg;
    tavCfg.contentDir = content::contentDir();
    tavCfg.timeOfDay = 8 * 3600;
    render::Session tavSess(tavCfg);
    Tavern& tavern = tavSess.tavern();
    REQUIRE(tavern.dialogue().learnFromLead("mission-backroom", 7).size() == 2U);
    const std::vector<std::uint8_t> encoded = tavern.encodeDialogueTopics();
    tavern.dialogue().learnedTopics().clear();
    REQUIRE(tavern.dialogue().learnedTopics().empty());
    REQUIRE(tavern.decodeDialogueTopics(encoded.data(), encoded.size()));
    CHECK(tavern.dialogue().learnedTopics().knows("the-bloodletter"));
    CHECK(tavern.dialogue().learnedTopics().knows("mission-body"));
}

TEST_CASE("Conditional LT12 hash fold leaves zero-talk baselines unmoved and is deterministic") {
    // 1. Empty LearnedTopics emits zero bytes into HashSink.
    HashSink emptySink(0x12345678ULL);
    const LearnedTopics emptyTopics;
    emptyTopics.hashInto(emptySink);
    CHECK(emptySink.total_bytes() == 0U);

    // 2. Non-empty LearnedTopics folds "LT12" and moves Tavern::hash_into.
    const auto dir = content::contentDir();
    render::SessionConfig hashCfg;
    hashCfg.contentDir = dir;
    hashCfg.timeOfDay = 8 * 3600;
    render::Session baseSess(hashCfg);
    render::Session activeSess(hashCfg);
    Tavern& baseTavern = baseSess.tavern();
    Tavern& activeTavern = activeSess.tavern();
    HashSink sBase(1ULL);
    HashSink sActiveBefore(1ULL);
    baseTavern.hash_into(sBase);
    activeTavern.hash_into(sActiveBefore);
    CHECK(sBase.finished() == sActiveBefore.finished());

    REQUIRE_FALSE(activeTavern.dialogue().learnFromLead("mission-backroom", 10).empty());
    HashSink sActiveAfter(1ULL);
    activeTavern.hash_into(sActiveAfter);
    CHECK(sBase.finished() != sActiveAfter.finished());

    // 3. Same-process twin Session determinism across lead, letter, and keyword ask.
    const CasebookRaws cbRaws = CasebookRaws::load(dir);
    const std::int32_t missionIdx = cbRaws.indexOf("mission-backroom");
    REQUIRE(missionIdx >= 0);
    const LeadSite backroomSite = cbRaws.leads()[static_cast<std::size_t>(missionIdx)].site;

    auto runScript = [&]() {
        render::SessionConfig cfg;
        cfg.contentDir = dir;
        cfg.timeOfDay = 8 * 3600;
        cfg.spawnX = backroomSite.x;
        cfg.spawnY = backroomSite.y;
        cfg.spawnBand = backroomSite.band;
        render::Session s(cfg);
        s.stepMany(MoveInput{}, 2);
        s.examine();
        (void)s.tavern().dialogue().learnFromLetter("maell-letter-1", 5);
        const Speaker maell =
            makeSpeaker("maell", JobFamily::Clergy, "temple", 10, "Father Maell");
        REQUIRE(s.tavern().dialogue().open(maell, 8 * 3600));
        (void)s.tavern().dialogue().askTopic("the-bloodletter", 12);
        s.tavern().dialogue().close();
        HashSink hs(0xCAFEULL);
        s.tavern().hash_into(hs);
        return std::pair<std::uint64_t, std::vector<std::uint8_t>>{
            hs.finished(), s.tavern().encodeDialogueTopics()};
    };

    const auto [h1, enc1] = runScript();
    const auto [h2, enc2] = runScript();
    CHECK(h1 == h2);
    CHECK(enc1 == enc2);
    CHECK_FALSE(enc1.empty());
}

TEST_CASE("the _more, _short and _said pages land: every row in them is what the catalog serves") {
    // The Godot pages' rewrites sit in *_more.json beside the raws they rewrite, the 2026-12-13
    // shortening in *_short.json after those, the 2026-12-17 pass on how people say it in
    // *_said.json after that, and both front ends lay them over the originals in that order. If one stopped parsing or stopped matching, the old words would come back with
    // nothing saying so -- this is the something. A row on a later page beats the same row on an
    // earlier one, so each key is checked against the last page that has it.
    const std::filesystem::path dir = content::contentDir() / "raws" / "dialogue";
    const TopicCatalog cat = TopicCatalog::load(content::contentDir());
    const auto doc = [&](const std::string& name) {
        std::ifstream in(dir / name, std::ios::binary);
        REQUIRE_MESSAGE(in, name);
        std::ostringstream ss;
        ss << in.rdbuf();
        const nlohmann::json j = nlohmann::json::parse(ss.str(), nullptr, false);
        REQUIRE_MESSAGE(!j.is_discarded(), name);
        return j;
    };
    const auto lastText = [&](const char* base, const char* list, const char* field,
                              const std::function<std::string(const nlohmann::json&)>& key) {
        std::map<std::string, std::string> want;
        for (const char* page : {"_more.json", "_short.json", "_said.json"}) {
            const std::string name = std::string(base) + page;
            if (!std::filesystem::exists(dir / name)) {
                continue;
            }
            const nlohmann::json pageDoc = doc(name);
            for (const nlohmann::json& r : pageDoc.at(list)) {
                if (r.contains(field)) {
                    want[key(r)] = r[field].get<std::string>();
                }
            }
        }
        return want;
    };
    const auto str = [](const nlohmann::json& r, const char* k) {
        return r.contains(k) ? r[k].get<std::string>() : std::string{};
    };
    std::int32_t rows = 0;
    for (const auto& [k, text] : lastText("answers_person", "answers", "text", [&](const nlohmann::json& r) {
             return str(r, "topic") + "|" + str(r, "person");
         })) {
        const auto hit = std::find_if(cat.personAnswers().begin(), cat.personAnswers().end(),
                                      [&](const auto& a) { return a.topic + "|" + a.person == k; });
        REQUIRE_MESSAGE(hit != cat.personAnswers().end(), k);
        CHECK_MESSAGE(hit->text == text, k);
        ++rows;
    }
    for (const auto& [k, text] : lastText("answers_job", "answers", "text", [&](const nlohmann::json& r) {
             return str(r, "topic") + "|" + str(r, "job");
         })) {
        const auto hit = std::find_if(cat.jobAnswers().begin(), cat.jobAnswers().end(),
                                      [&](const auto& a) { return a.topic + "|" + a.job == k; });
        REQUIRE_MESSAGE(hit != cat.jobAnswers().end(), k);
        CHECK_MESSAGE(hit->text == text, k);
        ++rows;
    }
    for (const auto& [k, text] : lastText("topics", "topics", "general",
                                          [&](const nlohmann::json& r) { return str(r, "id"); })) {
        const auto hit = std::find_if(cat.topics().begin(), cat.topics().end(),
                                      [&](const auto& t) { return t.id == k; });
        REQUIRE_MESSAGE(hit != cat.topics().end(), k);
        CHECK_MESSAGE(hit->general == text, k);
        ++rows;
    }
    for (const auto& [k, text] : lastText("answers_faction", "answers", "text", [&](const nlohmann::json& r) {
             return str(r, "topic") + "|" + str(r, "faction") + "|" + str(r, "minAttitude");
         })) {
        const auto hit = std::find_if(cat.factionAnswers().begin(), cat.factionAnswers().end(), [&](const auto& a) {
            return a.topic + "|" + a.faction + "|" + a.minAttitudeRaw == k;
        });
        REQUIRE_MESSAGE(hit != cat.factionAnswers().end(), k);
        CHECK_MESSAGE(hit->text == text, k);
        ++rows;
    }
    for (const auto& [k, text] : lastText("deflections", "deflections", "text", [&](const nlohmann::json& r) {
             return str(r, "attitude") + "|" + str(r, "tone") + "|" + str(r, "family");
         })) {
        const auto hit = std::find_if(cat.deflections().begin(), cat.deflections().end(), [&](const auto& d) {
            return d.attitudeRaw + "|" + d.toneRaw + "|" + d.family == k;
        });
        REQUIRE_MESSAGE(hit != cat.deflections().end(), k);
        CHECK_MESSAGE(hit->text == text, k);
        ++rows;
    }
    CHECK(rows > 0);
}
