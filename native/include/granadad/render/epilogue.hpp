#pragma once

// PHASE 15 -- THE ENDING (plan 8.8). What the ward says after the outfall case
// closes, a card a line, then the credits, then CONTINUE IN THE DISTRICT or
// NEW GAME. The pages themselves ride the pause page like the title does
// (Session's PauseMode::Epilogue and ::Credits, session_save.cpp); this file
// is only the words, so a case can read them without a window.
//
// THE CANON IT HAS TO SAY (owner's rulings 2026-12-10, DUNGEON-DRAFT.md 9):
//   - the dead man was crew who refused the burn, on his way to the Mission;
//     the Thin Fellow fed on him and the crew put him in the drain for the ebb
//   - the second crate went up Saltgate Rise (the big case)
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

/// The case closed: who the dead man in the grate was and why he died.
inline constexpr std::string_view kEpilogueCaseLine =
    "HE WAS CREW. HE REFUSED THE BURN AND WAS GOING TO THE MISSION, SO THE THIN FELLOW FED ON "
    "HIM AND THE CREW TIPPED HIM IN THE DRAIN FOR THE EBB.";

/// The big case: the crate that didn't stay on the quay.
inline constexpr std::string_view kEpilogueBigCaseLine =
    "THE SECOND CRATE WENT UP SALTGATE RISE THAT NIGHT. THE GATE NEVER ASKED, AND WHOEVER SIGNED "
    "FOR IT DOESN'T DRINK ON THE QUAY.";

/// The epilogue, in reading order: the dead man, the one that got away, the
/// skin, the floor, the crate that went up the Rise, the priest, and you.
[[nodiscard]] inline std::vector<std::string> epilogueLines(const sim::Casebook& book,
                                                            const sim::Legend& legend) {
    std::vector<std::string> out;
    out.emplace_back(kEpilogueCaseLine);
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
    out.emplace_back(kEpilogueBigCaseLine);
    out.emplace_back(
        epilogueLeadRead(book, "mission-flagstones")
            ? "FATHER MAELL WRITES A FOURTH LETTER TO THE MONASTERY. THIS TIME HE USES THE WORD."
            : "FATHER MAELL WRITES TO THE MONASTERY. HE USES THE WORD NOBODY ON THE QUAY WILL.");
    out.push_back(epilogueLegendLine(legend));
    return out;
}

/// The credits, a card a page, two lines each (the title face's room),
/// paged on the page keys. Who made it first, and thanks last.
[[nodiscard]] inline std::vector<std::vector<std::string>> creditPages() {
    return {
        {"MADE BY LIEFWARRIOR, AFTER THE NOVEL LORD OF TROJIA.",
         "THE WARD, THE CASE AND EVERY WORD SAID ON THE QUAY."},
        {"THE WARD BUILT FROM SYNTY STUDIOS' POLYGON PACKS.", "THE BODIES MOVE ON MALBERS ANIMATIONS."},
        {"SOUND, ART AND KEY PROMPTS IN PART BY KENNEY.",
         "ICONS BY ARTSYSTACK. THE FLAME'S FIRE BY PILOTO STUDIO."},
        // THE SOUND MAP: CC-BY 3.0 asks for the credit where the credits are.
        {"SOUND EFFECTS IN PART BY LITTLE ROBOT SOUND FACTORY.",
         "WWW.LITTLEROBOTSOUNDFACTORY.COM -- CC-BY 3.0."},
        // PHASE 15+ (A8): the licence named in full, and where to read it.
        {"THOSE SOUNDS ARE UNDER CREATIVE COMMONS ATTRIBUTION 3.0.",
         // Lower case here so it reads right copied out; the font shouts it.
         "creativecommons.org/licenses/by/3.0/"},
        {"THE OUTFALL CASE IS SHUT. SALTGATE RISE ISN'T.", "THANKS FOR WALKING THE DOCKS."},
    };
}

/// The first credits card.
[[nodiscard]] inline std::vector<std::string> creditLines() { return creditPages().front(); }

}  // namespace granadad::render
