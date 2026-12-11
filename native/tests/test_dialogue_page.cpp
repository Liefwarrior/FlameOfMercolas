// Phase 12b (OBLIVION-PLAN section 8.6 Layout): Morrowind-style conversation
// page logic, widow-free keyword-safe wrap over every authored dialogue reply,
// inline keyword cursor, NEW mark lifecycle, history scrolling, and keyboard +
// pad equivalents.

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/controls.hpp"
#include "granadad/render/dialogue_view.hpp"
#include "granadad/render/framebuffer.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/dialogue_topics.hpp"

namespace {

using namespace granadad::render;
using namespace granadad::sim;

int countWords(std::string_view s) {
    int count = 0;
    bool inWord = false;
    for (char c : s) {
        if (c == ' ') {
            inWord = false;
        } else if (!inWord) {
            inWord = true;
            ++count;
        }
    }
    return count;
}

std::vector<DialogueKeywordSpan> toViewSpans(const std::vector<KeywordSpan>& spans) {
    std::vector<DialogueKeywordSpan> out;
    out.reserve(spans.size());
    for (const KeywordSpan& sp : spans) {
        out.push_back(DialogueKeywordSpan{sp.start, sp.length, sp.topicId});
    }
    return out;
}

int replyPaneWidthCells(int width, int height) {
    const PanelMetric metric = panelMetric(width, height);
    const int reservedRight = hudTopRightReserve(width, height);
    const int topCells = std::max(4, metric.cellsIn(width - reservedRight));
    return std::max(1, topCells - 2);
}

int countDiffPixels(const Framebuffer& a, const Framebuffer& b) {
    int diff = 0;
    const auto& pa = a.pixels();
    const auto& pb = b.pixels();
    const std::size_t n = std::min(pa.size(), pb.size());
    for (std::size_t i = 0; i < n; ++i) {
        if (pa[i] != pb[i]) {
            ++diff;
        }
    }
    return diff;
}

}  // namespace

TEST_CASE("phase 12b: widow-free keyword-safe wrap across EVERY authored reply at 720p and 1080p") {
    const std::filesystem::path contentDir = granadad::content::contentDir();
    const TopicCatalog catalog = TopicCatalog::load(contentDir);
    REQUIRE(catalog.loaded());

    struct Sample {
        std::string source;
        std::string raw;
    };
    std::vector<Sample> samples;
    for (const DialogueTopicDef& t : catalog.topics()) {
        if (!t.general.empty()) {
            samples.push_back({"topics.json:" + t.id, t.general});
        }
    }
    for (const PersonAnswerRow& row : catalog.personAnswers()) {
        samples.push_back({"answers_person.json:" + row.topic + "/" + row.person, row.text});
    }
    for (const JobAnswerRow& row : catalog.jobAnswers()) {
        samples.push_back({"answers_job.json:" + row.topic + "/" + row.job, row.text});
    }
    for (const FactionAnswerRow& row : catalog.factionAnswers()) {
        samples.push_back({"answers_faction.json:" + row.topic + "/" + row.faction, row.text});
    }
    for (const DeflectionRow& row : catalog.deflections()) {
        samples.push_back(
            {"deflections.json:" + row.attitudeRaw + "/" + row.toneRaw + "/" + row.family,
             row.text});
    }
    REQUIRE(samples.size() > 50U);

    const std::vector<std::pair<int, int>> sizes = {
        {1280, 720},
        {1920, 1080},
        {640, 360},
    };

    for (const auto& [w, h] : sizes) {
        const std::size_t paneCols = static_cast<std::size_t>(replyPaneWidthCells(w, h));
        CAPTURE(w);
        CAPTURE(h);
        CAPTURE(paneCols);

        for (const Sample& sample : samples) {
            CAPTURE(sample.source);
            const ParsedTopicText parsed = parseTopicMarkers(sample.raw, &catalog);
            REQUIRE(parsed.valid);
            const std::vector<DialogueKeywordSpan> viewSpans = toViewSpans(parsed.spans);
            const std::vector<WrappedDialogueLine> lines =
                wrapDialogueParagraph(parsed.plainText, viewSpans, paneCols, 0);
            REQUIRE(!lines.empty());

            // 1. No line exceeds pane width, and no blank rows inside a reply.
            for (const WrappedDialogueLine& line : lines) {
                CHECK_FALSE(line.blank);
                CHECK(line.text.size() <= paneCols);
            }

            // 2. No widows on the last line of any multi-line paragraph.
            if (lines.size() >= 2) {
                CHECK(countWords(lines.back().text) >= 2);
            }

            // 3. Every keyword span appears intact on a single line (never
            // split across lines since every authored keyword fits in paneCols).
            std::vector<int> spanHits(viewSpans.size(), 0);
            for (const WrappedDialogueLine& line : lines) {
                for (const WrappedKeywordRun& run : line.keywords) {
                    REQUIRE(run.keywordIndex >= 0);
                    REQUIRE(static_cast<std::size_t>(run.keywordIndex) < viewSpans.size());
                    const DialogueKeywordSpan& orig =
                        viewSpans[static_cast<std::size_t>(run.keywordIndex)];
                    REQUIRE(run.colStart + run.colLength <= line.text.size());
                    CHECK(line.text.substr(run.colStart, run.colLength) ==
                          parsed.plainText.substr(orig.start, orig.length));
                    CHECK(run.topicId == orig.topicId);
                    ++spanHits[static_cast<std::size_t>(run.keywordIndex)];
                }
            }
            for (std::size_t k = 0; k < spanHits.size(); ++k) {
                CAPTURE(k);
                CHECK(spanHits[k] == 1);
            }
        }
    }
}

TEST_CASE("phase 12b: widow elimination pulls a word down and keeps multi-word keywords unbroken") {
    // Forced 1-word widow at column 24: "alpha beta gamma delta epsilon" ->
    // greedy would put "epsilon" alone; widow pull brings "delta" down.
    const std::string prose = "alpha beta gamma delta epsilon";
    const auto lines = wrapDialogueParagraph(prose, {}, 24, 0);
    REQUIRE(lines.size() == 2U);
    CHECK(countWords(lines.back().text) >= 2);
    CHECK(lines[0].text == "alpha beta gamma");
    CHECK(lines[1].text == "delta epsilon");

    // Multi-word keyword near wrap edge stays unbroken on one line.
    const std::string withKw = "Ask about the Outfall grate tonight.";
    const std::vector<DialogueKeywordSpan> kw = {{10, 17, "the-outfall"}};
    const auto kwLines = wrapDialogueParagraph(withKw, kw, 22, 0);
    REQUIRE(kwLines.size() >= 2U);
    int kwCount = 0;
    for (const auto& l : kwLines) {
        CHECK(l.text.size() <= 22U);
        for (const auto& r : l.keywords) {
            CHECK(l.text.substr(r.colStart, r.colLength) == "the Outfall grate");
            ++kwCount;
        }
    }
    CHECK(kwCount == 1);

    // Paragraph spacing: exactly one blank row between replies, never inside.
    std::vector<DialogueHistoryEntry> hist = {
        DialogueHistoryEntry{"First reply with two short words.", {}},
        DialogueHistoryEntry{"Second reply with two short words.", {}},
        DialogueHistoryEntry{"Third reply with two short words.", {}},
    };
    const auto wrappedHist = wrapDialogueHistory(hist, 75);
    REQUIRE(wrappedHist.size() == 5U);
    CHECK_FALSE(wrappedHist[0].blank);
    CHECK(wrappedHist[1].blank);
    CHECK_FALSE(wrappedHist[2].blank);
    CHECK(wrappedHist[3].blank);
    CHECK_FALSE(wrappedHist[4].blank);
}

TEST_CASE("phase 12b: keyword cursor, Enter asking, 1-9 unchanged, NEW clears, history scrolls") {
    SessionConfig cfg;
    cfg.contentDir = granadad::content::contentDir();
    cfg.world = "docks_surface";
    cfg.width = 1280;
    cfg.height = 720;
    cfg.timeOfDay = 20 * 3600;
    cfg.hud = true;

    Session session(cfg);
    // Open a real conversation inside the Gilded Gull (or with a nearby speaker)
    // by spawning at the Gull's taproom landlord / patron.
    const Actor* target = nullptr;
    for (const Actor& a : session.tavern().actors()) {
        if (a.present() && a.role() == ActorRole::Patron) {
            target = &a;
            break;
        }
    }
    REQUIRE(target != nullptr);

    // Move right in front of the landlord and open conversation via Session::interact().
    SessionConfig talkCfg = cfg;
    talkCfg.spawnX = target->tileX();
    talkCfg.spawnY = target->tileY() + 1;
    talkCfg.spawnBand = target->band();  // on their floor: E answers the band you stand on
    Session talkSession(talkCfg);
    talkSession.body().setYaw(kFacingNorth);  // he's a tile north: look at him
    talkSession.stepMany(MoveInput{}, 2);

    // Teach "the-bloodletter" through the real sim API (like examining the opening lead).
    const auto taught = talkSession.tavern().dialogue().learnFromLead("mission-backroom", 1);
    REQUIRE(!taught.empty());
    CHECK(talkSession.tavern().dialogue().learnedTopics().isNew("the-bloodletter"));

    talkSession.interact();
    REQUIRE(talkSession.talking());

    // Greeting is in replyHistory with no keywords -> keywordCursor == -1.
    REQUIRE(talkSession.replyHistory().size() == 1U);
    CHECK(talkSession.keywordCursor() == -1);

    // Find "the-bloodletter" in the topic list and verify NEW mark is present.
    int bloodletterIdx = -1;
    const auto& topics0 = talkSession.tavern().dialogue().topics();
    for (std::size_t i = 0; i < topics0.size(); ++i) {
        if (topics0[i].kind == TopicKind::Keyword && topics0[i].arg == "the-bloodletter") {
            bloodletterIdx = static_cast<int>(i);
            break;
        }
    }
    REQUIRE(bloodletterIdx >= 0);

    // PHASE 15+ (LANE T): the view's list is the TALK rows only -- the
    // services (WARES, LEAVE...) are buttons on their own row -- so a sim
    // index maps to the view by counting the talk rows ahead of it.
    const auto viewRowOf = [&talkSession](int simIdx) {
        int row = 0;
        for (int i = 0; i < simIdx; ++i) {
            if (!talkSession.topicIsService(static_cast<std::size_t>(i))) {
                ++row;
            }
        }
        return row;
    };
    const int bloodletterRow = viewRowOf(bloodletterIdx);
    const DialogueViewState viewBefore = talkSession.dialogueView();
    REQUIRE(static_cast<std::size_t>(bloodletterRow) < viewBefore.topicIsNew.size());
    CHECK(viewBefore.topicIsNew[static_cast<std::size_t>(bloodletterRow)] == true);

    // Verify NEW mark shows in dialogueTopicLayout as dim value column.
    DialogueViewState onPage = viewBefore;
    onPage.page = topicPageOf(bloodletterRow);
    const TopicLayout layoutBefore = dialogueTopicLayout(onPage, 1280, 720);
    CHECK(layoutBefore.plan.valueCells > 0);
    const int slotBefore = bloodletterRow % kTopicPageSize;
    REQUIRE(static_cast<std::size_t>(slotBefore) < layoutBefore.options.size());
    CHECK(layoutBefore.options[static_cast<std::size_t>(slotBefore)].value == "NEW");
    CHECK(layoutBefore.options[static_cast<std::size_t>(slotBefore)].valueInk == InkRole::Dim);

    // Ask "the-bloodletter" through chooseTopic -> reply has multiple keywords!
    talkSession.chooseTopic(static_cast<std::size_t>(bloodletterIdx));
    REQUIRE(talkSession.talking());
    REQUIRE(talkSession.replyHistory().size() == 2U);

    // NEW mark cleared by markSeen inside askTopic.
    CHECK_FALSE(talkSession.tavern().dialogue().learnedTopics().isNew("the-bloodletter"));
    const DialogueViewState viewAfter = talkSession.dialogueView();
    int bloodletterIdxAfter = -1;
    const auto& topics1 = talkSession.tavern().dialogue().topics();
    for (std::size_t i = 0; i < topics1.size(); ++i) {
        if (topics1[i].kind == TopicKind::Keyword && topics1[i].arg == "the-bloodletter") {
            bloodletterIdxAfter = static_cast<int>(i);
            break;
        }
    }
    REQUIRE(bloodletterIdxAfter >= 0);
    CHECK(viewAfter.topicIsNew[static_cast<std::size_t>(viewRowOf(bloodletterIdxAfter))] ==
          false);

    // Multiple keywords highlighted, cursor starts at 0.
    const auto& kws = talkSession.replyHistory().back().keywords;
    REQUIRE(kws.size() >= 2U);
    CHECK(talkSession.keywordCursor() == 0);

    // Forward wrap-around through routeTalkingKey with Tab and Right/RT.
    const int nKw = static_cast<int>(kws.size());
    for (int step = 1; step <= nKw; ++step) {
        CHECK(talkSession.routeTalkingKey(Key::Tab));
        CHECK(talkSession.keywordCursor() == (step % nKw));
    }
    // Backward wrap-around with Left and PadLeftTrigger.
    CHECK(talkSession.routeTalkingKey(Key::Left));
    CHECK(talkSession.keywordCursor() == nKw - 1);
    CHECK(talkSession.routeTalkingKey(Key::PadRightTrigger));
    CHECK(talkSession.keywordCursor() == 0);
    CHECK(talkSession.routeTalkingKey(Key::PadLeftTrigger));
    CHECK(talkSession.keywordCursor() == nKw - 1);
    CHECK(talkSession.routeTalkingKey(Key::Right));
    CHECK(talkSession.keywordCursor() == 0);

    // Moving topic cursor via Down hands focus back to topic list (-1), and
    // Tab/PadRight brings it back.
    CHECK(talkSession.routeTalkingKey(Key::Down));
    CHECK(talkSession.keywordCursor() == -1);
    CHECK(talkSession.routeTalkingKey(Key::Tab));
    CHECK(talkSession.keywordCursor() == 0);

    // Enter asks the selected keyword (index 1) through routeTalkingKey.
    CHECK(talkSession.routeTalkingKey(Key::Right));
    const std::string expectedTopic = kws[1].topicId;
    CHECK(talkSession.routeTalkingKey(Key::Enter));
    REQUIRE(talkSession.replyHistory().size() == 3U);
    CHECK_FALSE(talkSession.tavern().dialogue().learnedTopics().isNew(expectedTopic));

    // Existing 1-9 topic pick strictly appends a reply (>).
    const std::size_t histBeforeDigit = talkSession.replyHistory().size();
    CHECK(talkSession.routeTalkingKey(Key::Num2));
    CHECK(talkSession.replyHistory().size() > histBeforeDigit);

    // History scrolls both ways via PageUp/PageDown AND pad LB/RB.
    CHECK(talkSession.routeTalkingKey(Key::PageUp));
    CHECK(talkSession.replyScroll() == 1);
    CHECK(talkSession.routeTalkingKey(Key::PageDown));
    CHECK(talkSession.replyScroll() == 0);
    CHECK(talkSession.routeTalkingKey(Key::PadLeftBumper));
    CHECK(talkSession.replyScroll() == 1);
    CHECK(talkSession.routeTalkingKey(Key::PadRightBumper));
    CHECK(talkSession.replyScroll() == 0);

    talkSession.scrollReplyHistory(100);
    const int maxScroll = talkSession.replyScroll();
    CHECK(maxScroll >= 1);
    talkSession.scrollReplyHistory(-1);
    CHECK(talkSession.replyScroll() == maxScroll - 1);
    talkSession.scrollReplyHistory(-100);
    CHECK(talkSession.replyScroll() == 0);

    // Visual diff check: scrolled vs unscrolled renders different pixels.
    Framebuffer fbUnscrolled(1280, 720);
    fbUnscrolled.clear(Rgb{0.10F, 0.10F, 0.12F});
    drawDialogue(fbUnscrolled, talkSession.dialogueView());

    talkSession.scrollReplyHistory(2);
    Framebuffer fbScrolled(1280, 720);
    fbScrolled.clear(Rgb{0.10F, 0.10F, 0.12F});
    drawDialogue(fbScrolled, talkSession.dialogueView());
    CHECK(countDiffPixels(fbUnscrolled, fbScrolled) > 0);
}

TEST_CASE("phase 12b: keyboard and pad key vocabulary for keywords and history scroll") {
    CHECK(keyName(Key::PageUp) == "PGUP");
    CHECK(keyName(Key::PageDown) == "PGDN");
    CHECK(keyFromName("PGUP") == Key::PageUp);
    CHECK(keyFromName("PGDN") == Key::PageDown);
    CHECK(tabStep(Key::PadLeftTrigger) == -1);
    CHECK(tabStep(Key::PadRightTrigger) == 1);
    CHECK(pageStep(Key::PadLeftBumper) == -1);
    CHECK(pageStep(Key::PadRightBumper) == 1);
}
