// Scripted capture driver: Phase 12b conversation page (--dialogue-page[=MODE]).
//
// Drives real conversations through real Session verbs (Session::interact,
// Session::chooseTopic, Session::moveKeywordCursor, Session::scrollReplyHistory,
// Session::chooseVisibleTopic, Session::moveTopicCursor) so every captured frame
// and drive log exercises the live dialogue page path:
//
//   keywords   -- Master Venn asked "the-bloodletter": 3 inline keywords
//                 highlighted, inverted-fill cursor on keyword #1, NEW marks
//                 on newly learned topics.
//   person-a   -- Father Maell asked "the-bloodletter" (Tier 1 personal answer).
//   person-b   -- Master Venn asked "the-bloodletter" (Tier 4 general answer,
//                 same topic asked of a second person).
//   deflection -- Master Venn asked "black-ichor" (Tier 5 voiced deflection).
//   scrolled   -- Multi-reply conversation with history scrolled up showing
//                 older reply, paragraph spacing, and the top-right up-mark.
//   drive-kb   -- Full keyboard interaction check (Tab/arrows, Enter, 1-9,
//                 NEW mark clear, PageUp/PageDown scroll both ways).
//   drive-pad  -- Full gamepad interaction check (LT/RT/D-pad, A, NEW mark
//                 clear, LB/RB scroll both ways, pad glyph prompts).
#include "scripted.hpp"

#include <algorithm>

namespace granadad::render {

namespace {

int findKeywordTopic(const Session& session, std::string_view topicId) {
    const std::vector<sim::Topic>& topics = session.tavern().dialogue().topics();
    for (std::size_t i = 0; i < topics.size(); ++i) {
        if (topics[i].kind == sim::TopicKind::Keyword && topics[i].arg == topicId) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool openTalkAndFrame(Session& session, std::string_view name) {
    if (!scripted::speakTo(session, name)) {
        return false;
    }
    scripted::standBackFrom(session, name);
    // Advance past the 20-step typewriter reveal and panel slide-in ease so the
    // full reply text, keyword highlights, and settled bands are drawn cleanly.
    session.stepMany(sim::MoveInput{}, 30);
    return session.talking();
}

void settleReply(Session& session) {
    // Advance past the 20-step typewriter reveal so all keywords are visible.
    session.stepMany(sim::MoveInput{}, 25);
}

bool runDriveCheck(Session& session, bool padMode, DialoguePageResult& out) {
    session.noteInputDevice(padMode ? InputDevice::Pad : InputDevice::KeyboardMouse);
    (void)session.tavern().dialogue().learnFromLead("mission-backroom", 1);
    if (!openTalkAndFrame(session, "Master Venn")) {
        return false;
    }
    out.speaker = session.tavern().dialogue().speaker().name;

    const int bloodIdx = findKeywordTopic(session, "the-bloodletter");
    if (bloodIdx < 0) {
        return false;
    }
    const DialogueViewState beforeAsk = session.dialogueView();
    out.newMarkShown = static_cast<std::size_t>(bloodIdx) < beforeAsk.topicIsNew.size() &&
                       beforeAsk.topicIsNew[static_cast<std::size_t>(bloodIdx)];

    // Ask "the-bloodletter" -> 3 inline keywords, NEW clears on markSeen.
    session.chooseTopic(static_cast<std::size_t>(bloodIdx));
    settleReply(session);
    const DialogueViewState afterAsk = session.dialogueView();
    const int bloodIdxAfter = findKeywordTopic(session, "the-bloodletter");
    out.newMarkCleared = bloodIdxAfter >= 0 &&
                         static_cast<std::size_t>(bloodIdxAfter) < afterAsk.topicIsNew.size() &&
                         !afterAsk.topicIsNew[static_cast<std::size_t>(bloodIdxAfter)];

    const std::size_t nKw =
        session.replyHistory().empty() ? 0U : session.replyHistory().back().keywords.size();
    out.keywordCount = static_cast<int>(nKw);
    if (nKw < 2U) {
        return false;
    }

    // 1. Reach every keyword through the REAL key router (routeTalkingKey):
    // Tab + Right + Left on keyboard; PadRightTrigger + PadRight + PadLeft +
    // PadLeftTrigger on gamepad.
    std::vector<bool> visitedTab(nKw, false);
    std::vector<bool> visitedArrows(nKw, false);
    if (session.keywordCursor() >= 0 && static_cast<std::size_t>(session.keywordCursor()) < nKw) {
        visitedTab[static_cast<std::size_t>(session.keywordCursor())] = true;
        visitedArrows[static_cast<std::size_t>(session.keywordCursor())] = true;
    }
    const Key tabKey = padMode ? Key::PadRightTrigger : Key::Tab;
    const Key rightKey = padMode ? Key::PadRight : Key::Right;
    const Key leftKey = padMode ? Key::PadLeft : Key::Left;
    const Key confirmKey = padMode ? Key::PadSouth : Key::Enter;
    const Key scrollUpKey = padMode ? Key::PadLeftBumper : Key::PageUp;
    const Key scrollDownKey = padMode ? Key::PadRightBumper : Key::PageDown;

    for (std::size_t s = 0; s < nKw; ++s) {
        if (!session.routeTalkingKey(tabKey)) {
            return false;
        }
        if (session.keywordCursor() >= 0 &&
            static_cast<std::size_t>(session.keywordCursor()) < nKw) {
            visitedTab[static_cast<std::size_t>(session.keywordCursor())] = true;
        }
    }
    for (std::size_t s = 0; s < nKw; ++s) {
        if (!session.routeTalkingKey(rightKey)) {
            return false;
        }
        if (session.keywordCursor() >= 0 &&
            static_cast<std::size_t>(session.keywordCursor()) < nKw) {
            visitedArrows[static_cast<std::size_t>(session.keywordCursor())] = true;
        }
    }
    // Also verify backward step wraps cleanly (Left / PadLeft / LT).
    const int beforeBack = session.keywordCursor();
    if (!session.routeTalkingKey(leftKey) ||
        session.keywordCursor() != ((beforeBack - 1 + static_cast<int>(nKw)) %
                                    static_cast<int>(nKw))) {
        return false;
    }
    if (padMode) {
        const int beforeLt = session.keywordCursor();
        if (!session.routeTalkingKey(Key::PadLeftTrigger) ||
            session.keywordCursor() != ((beforeLt - 1 + static_cast<int>(nKw)) %
                                        static_cast<int>(nKw))) {
            return false;
        }
    }
    out.allKeywordsReached =
        std::all_of(visitedTab.begin(), visitedTab.end(), [](bool v) { return v; }) &&
        std::all_of(visitedArrows.begin(), visitedArrows.end(), [](bool v) { return v; });

    // 2. Enter / PadSouth asks the keyword under the cursor through routeTalkingKey.
    (void)session.routeTalkingKey(tabKey);
    const std::string pickedTopic =
        session.replyHistory().back().keywords[static_cast<std::size_t>(session.keywordCursor())]
            .topicId;
    const std::size_t histBeforeEnter = session.replyHistory().size();
    if (!session.routeTalkingKey(confirmKey)) {
        return false;
    }
    settleReply(session);
    out.enterAskedCursor = session.replyHistory().size() == histBeforeEnter + 1U &&
                           !session.tavern().dialogue().learnedTopics().isNew(pickedTopic);

    // 3. Existing 1-9 (and topic Up/Down + A on pad) strictly produce a reply (>).
    const std::size_t histBeforeDigit = session.replyHistory().size();
    if (padMode) {
        // Move to topic row 1 ("THE VANISHED CLERK") and confirm with PadSouth.
        if (!session.routeTalkingKey(Key::PadDown) || !session.routeTalkingKey(Key::PadSouth)) {
            return false;
        }
    } else {
        // Press Num2 ("THE VANISHED CLERK", a real non-closing speaking topic).
        if (!session.routeTalkingKey(Key::Num2)) {
            return false;
        }
    }
    settleReply(session);
    out.digitsWork = session.replyHistory().size() > histBeforeDigit;

    // 4. Ask one more topic if needed so history definitely exceeds pane height,
    // then verify scrolling both ways through routeTalkingKey (PageUp/PageDown
    // on keyboard; PadLeftBumper/PadRightBumper on gamepad).
    const int bodyIdx = findKeywordTopic(session, "mission-body");
    if (bodyIdx >= 0) {
        session.chooseTopic(static_cast<std::size_t>(bodyIdx));
        settleReply(session);
    }
    if (!session.routeTalkingKey(scrollUpKey) || !session.routeTalkingKey(scrollUpKey)) {
        return false;
    }
    const int scrolledUp = session.replyScroll();
    if (!session.routeTalkingKey(scrollDownKey) || !session.routeTalkingKey(scrollDownKey)) {
        return false;
    }
    const int scrolledBack = session.replyScroll();
    out.scrollUpAndDown = (scrolledUp > 0) && (scrolledBack == 0);

    out.historyCount = static_cast<int>(session.replyHistory().size());
    out.scrollOffset = session.replyScroll();
    out.keywordCursor = session.keywordCursor();
    out.replyLine = session.tavern().dialogue().lastLine();
    return out.allKeywordsReached && out.enterAskedCursor && out.digitsWork && out.newMarkShown &&
           out.newMarkCleared && out.scrollUpAndDown;
}

}  // namespace

DialoguePageResult runDialoguePageLine(Session& session, const std::string& mode) {
    DialoguePageResult out;
    out.mode = mode.empty() ? "keywords" : mode;

    if (out.mode == "drive-kb") {
        out.ok = runDriveCheck(session, false, out);
        return out;
    }
    if (out.mode == "drive-pad") {
        out.ok = runDriveCheck(session, true, out);
        return out;
    }

    if (out.mode == "keywords") {
        (void)session.tavern().dialogue().learnFromLead("mission-backroom", 1);
        if (!openTalkAndFrame(session, "Master Venn")) {
            return out;
        }
        const int idx = findKeywordTopic(session, "the-bloodletter");
        if (idx < 0) {
            return out;
        }
        session.chooseTopic(static_cast<std::size_t>(idx));
        settleReply(session);
        // Step cursor onto the second keyword so the inverted-fill cursor and
        // non-focused accent keywords are both clearly visible in the frame.
        session.moveKeywordCursor(1);
        // Put the newly learned keyword topics onto the visible bottom page so
        // their dim NEW marks are visible in the same screenshot.
        const int outfallIdx = findKeywordTopic(session, "the-outfall");
        if (outfallIdx >= 0) {
            while (session.topicPage() != topicPageOf(outfallIdx)) {
                session.nextTopicPage();
            }
        }
        out.speaker = session.tavern().dialogue().speaker().name;
        out.replyLine = session.tavern().dialogue().lastLine();
        out.historyCount = static_cast<int>(session.replyHistory().size());
        out.keywordCount = session.replyHistory().empty()
                               ? 0
                               : static_cast<int>(session.replyHistory().back().keywords.size());
        out.keywordCursor = session.keywordCursor();
        out.scrollOffset = session.replyScroll();
        out.ok = session.talking() && out.keywordCount >= 2 && out.keywordCursor >= 0;
        return out;
    }

    if (out.mode == "person-a" || out.mode == "person-b") {
        const std::string_view who = out.mode == "person-a" ? "Father Maell" : "Master Venn";
        (void)session.tavern().dialogue().learnFromLead("mission-backroom", 1);
        if (!openTalkAndFrame(session, who)) {
            return out;
        }
        const int idx = findKeywordTopic(session, "the-bloodletter");
        if (idx < 0) {
            return out;
        }
        session.chooseTopic(static_cast<std::size_t>(idx));
        settleReply(session);
        out.speaker = session.tavern().dialogue().speaker().name;
        out.replyLine = session.tavern().dialogue().lastLine();
        out.historyCount = static_cast<int>(session.replyHistory().size());
        out.keywordCount = session.replyHistory().empty()
                               ? 0
                               : static_cast<int>(session.replyHistory().back().keywords.size());
        out.keywordCursor = session.keywordCursor();
        out.scrollOffset = session.replyScroll();
        out.ok = session.talking() && !out.replyLine.empty();
        return out;
    }

    if (out.mode == "deflection") {
        // Teach "black-ichor" (non-public, outside Master Venn's rumor domain)
        // so asking him triggers a Tier 5 voiced deflection.
        (void)session.tavern().dialogue().learnFromLead("mission-flagstones", 1);
        if (!openTalkAndFrame(session, "Master Venn")) {
            return out;
        }
        const int idx = findKeywordTopic(session, "black-ichor");
        if (idx < 0) {
            return out;
        }
        session.chooseTopic(static_cast<std::size_t>(idx));
        settleReply(session);
        out.speaker = session.tavern().dialogue().speaker().name;
        out.replyLine = session.tavern().dialogue().lastLine();
        out.historyCount = static_cast<int>(session.replyHistory().size());
        out.keywordCount = session.replyHistory().empty()
                               ? 0
                               : static_cast<int>(session.replyHistory().back().keywords.size());
        out.keywordCursor = session.keywordCursor();
        out.scrollOffset = session.replyScroll();
        out.ok = session.talking() && !out.replyLine.empty();
        return out;
    }

    if (out.mode == "scrolled") {
        (void)session.tavern().dialogue().learnFromLead("mission-backroom", 1);
        if (!openTalkAndFrame(session, "Master Venn")) {
            return out;
        }
        const int idx = findKeywordTopic(session, "the-bloodletter");
        if (idx < 0) {
            return out;
        }
        session.chooseTopic(static_cast<std::size_t>(idx));
        settleReply(session);
        // Ask the first inline keyword via Enter (Session::interact).
        session.interact();
        settleReply(session);
        // Ask one more topic so history clearly overflows the top band.
        const int bodyIdx = findKeywordTopic(session, "mission-body");
        if (bodyIdx >= 0) {
            session.chooseTopic(static_cast<std::size_t>(bodyIdx));
            settleReply(session);
        }
        // Let the 4-second worded-reaction dateline fade so all 3 reply-pane
        // rows show history + paragraph spacing cleanly at 1280x720.
        session.stepMany(sim::MoveInput{}, 260);
        session.scrollReplyHistory(2);
        out.speaker = session.tavern().dialogue().speaker().name;
        out.replyLine = session.tavern().dialogue().lastLine();
        out.historyCount = static_cast<int>(session.replyHistory().size());
        out.keywordCount = session.replyHistory().empty()
                               ? 0
                               : static_cast<int>(session.replyHistory().back().keywords.size());
        out.keywordCursor = session.keywordCursor();
        out.scrollOffset = session.replyScroll();
        out.ok = session.talking() && out.historyCount >= 3 && out.scrollOffset > 0;
        return out;
    }

    out.modeValid = false;
    return out;
}

}  // namespace granadad::render
