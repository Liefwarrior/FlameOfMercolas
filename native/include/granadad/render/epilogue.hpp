#pragma once

// PHASE 15 -- THE ENDING (plan 8.8). What the ward says after the outfall case
// closes, a card a line, then the credits, then CONTINUE IN THE DISTRICT or
// NEW GAME. The pages themselves ride the pause page like the title does
// (Session's PauseMode::Epilogue and ::Credits, session_save.cpp); this file
// is only the words, so a case can read them without a window.
//
// THE CANON IT HAS TO SAY (owner's rulings 2026-12-10, DUNGEON-DRAFT.md 9):
//   - the agent got away -- "the Thin Fellow", always, marked by the Flame
//   - the skin it shed in the Parlour was Tam Sedge's, the clerk
//   - Merle was crew, burn and all
// and "Bloodletter" is only ever in a priest's mouth, so nobody here says it.
// Maell writes it; we don't read it.
//
// DRIVEN BY THE RUN, NOT A SLIDESHOW. Who told you about the Thin Fellow
// (Tarry Jek, if you hired him), whether you know Tam as the clerk who
// stopped coming to work (the Weighhouse ledger), whether you know Maell's
// three letters (the flagstones), and what the quay calls you now (the
// legend's best track) each pick their own line. Pure function of the book
// and the legend: the same run reads the same epilogue.
//
// SIZED FOR THE TITLE FACE. Every line wraps to two rows at 1280x720 (the
// front page's header band holds the big heading, the subheading, two detail
// rows and the keys). test_epilogue.cpp holds every variant to that.

#include <string>
#include <string_view>
#include <vector>

#include "granadad/sim/casebook.hpp"
#include "granadad/sim/legend.hpp"

namespace granadad::render {

/// True when lead `id` is in the book and has been stood over.
[[nodiscard]] inline bool epilogueLeadRead(const sim::Casebook& book, std::string_view id) {
    if (book.raws() == nullptr) {
        return false;
    }
    const sim::LeadState state = book.state(book.raws()->indexOf(id));
    return state == sim::LeadState::Cold || state == sim::LeadState::Followed;
}

/// What the quay calls you now, by the track you're highest on.
[[nodiscard]] inline std::string epilogueLegendLine(const sim::Legend& legend) {
    if (legend.totalRungs() == 0) {
        return "THE QUAY STILL CALLS YOU NOBODY. GABRI SAYS GOOD -- NOBODY GETS FOLLOWED HOME.";
    }
    const std::string called = "THE QUAY CALLS YOU " + std::string(legend.title()) + " NOW";
    switch (legend.best()) {
        case sim::LegendTrack::Wire:
            return called + ", AND KEEPS A HAND ON ITS PURSE WHEN YOU PASS.";
        case sim::LegendTrack::Roofs:
            return called + ". NOBODY SEES YOU COME, AND NOBODY SEES YOU GO.";
        case sim::LegendTrack::Flame:
            return called + ". GABRI SAYS DON'T LET IT GO TO YOUR HEAD. HE SAYS IT TWICE.";
        case sim::LegendTrack::Trade:
            return called + ". HALF THE WARD OWES YOU COIN AND THE OTHER HALF OWES YOU A FAVOUR.";
        case sim::LegendTrack::Law:
            return called + ", AND THE WATCH NODS WHEN YOU PASS. THE GULLET DOESN'T.";
    }
    return called + ".";
}

/// The epilogue, in reading order: the one that got away, the skin, the
/// floor, the priest, and you.
[[nodiscard]] inline std::vector<std::string> epilogueLines(const sim::Casebook& book,
                                                            const sim::Legend& legend) {
    std::vector<std::string> out;
    out.emplace_back(
        epilogueLeadRead(book, "tarry-jek")
            ? "TARRY JEK SLEEPS UNDER A ROOF AGAIN. HE SAYS THE THIN FELLOW WENT OVER THE "
              "ROPEWYND ROOFS WITH THE FLAME'S MARK ACROSS HIS FACE."
            : "THE GULLET SAYS A THIN FELLOW WITH A BURNT FACE WAS ON THE ROPEWYND ROOFS LAST "
              "NIGHT. THE GULLET SAYS A LOT.");
    out.emplace_back(
        epilogueLeadRead(book, "weighhouse-ledger")
            ? "THE SKIN IN THE PARLOUR WAS TAM SEDGE'S -- THE CLERK WHO STOPPED COMING TO WORK. "
              "HIS AUNT BURIES IT IN HIS GOOD COAT."
            : "THE SKIN IN THE PARLOUR WAS TAM SEDGE'S, A COUNTING-HOUSE CLERK. HIS AUNT BURIES "
              "IT IN HIS GOOD COAT.");
    out.emplace_back(
        "MERLE'S LIFT FLOOR IS NAILED DOWN. HE WAS CREW, BURN AND ALL. NOBODY ON THE QUAY WILL "
        "SAY HIS NAME.");
    out.emplace_back(
        epilogueLeadRead(book, "mission-flagstones")
            ? "FATHER MAELL WRITES A FOURTH LETTER TO THE MONASTERY. THIS TIME HE USES THE WORD."
            : "FATHER MAELL WRITES TO THE MONASTERY. HE USES THE WORD NOBODY ON THE QUAY WILL.");
    out.push_back(epilogueLegendLine(legend));
    return out;
}

/// The credits card. Two lines, the title face's room.
[[nodiscard]] inline std::vector<std::string> creditLines() {
    return {
        "MADE BY LIEFWARRIOR, AFTER THE NOVEL LORD OF TROJIA.",
        "SOUND AND ART IN PART BY KENNEY. THANKS FOR WALKING THE DOCKS.",
    };
}

}  // namespace granadad::render
