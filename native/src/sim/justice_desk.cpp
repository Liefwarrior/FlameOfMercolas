#include "granadad/sim/justice_desk.hpp"

#include <algorithm>
#include <string>

namespace granadad::sim {

std::int32_t bouncerGraceSeconds(std::int32_t watchInfluence, std::int32_t roofsInfluence,
                                 bool graceToken, bool warrant) noexcept {
    // Divided by five so the whole 0..100 influence scale is worth twenty
    // seconds of rope either way, and clamped so a house never gives none and
    // never gives all night.
    std::int32_t swing = (watchInfluence - roofsInfluence) / 5;
    // S5. `grace` is the Watch's second rung, and until now it was a token with
    // no reader -- the S4 review found it, and found the trap in it too: the
    // swing above reads INFLUENCE, the ward's balance of power, which has
    // nothing to do with the token that happens to share the word. Now the
    // token means what it says. A house gives a watchman longer to finish his
    // drink, because the house would rather not explain itself later.
    if (graceToken) {
        swing += kGraceTokenSeconds;
    }
    // And it gives a wanted man none of it: heat is what the ward has HEARD,
    // and a bouncer hears everything.
    if (warrant) {
        swing -= kGraceWarrantSeconds;
    }
    return std::clamp(kGraceSeconds + swing, kGraceSecondsFloor, kGraceSecondsCeiling);
}

std::int32_t recognisePermilleFor(bool guised, bool faceWanted, bool condemned,
                                  bool warrant) noexcept {
    // PHASE 15 (Lane R): under another face the Watch checks the PRESENTED
    // face's warrant, not the man's true sheet. A CONDEMNED FACE IS KNOWN:
    // there is no paper to connect any more -- the ward passed sentence in
    // public and every watchman was told who he was.
    if (guised) {
        return faceWanted ? kRecognisePermille : 0;
    }
    if (condemned) {
        return kCondemnedRecognisePermille;
    }
    return warrant ? kRecognisePermille : 0;
}

ChargeSheet chargeOf(const CrimeLedger& crimes, const Accused& accused) {
    return crimes.charge(accused.skyrunner, accused.streetwise, accused.templeStanding,
                         accused.reputation);
}

std::string_view arrestBarkTable(Sentence tier) noexcept {
    switch (tier) {
        case Sentence::Held:
            return "watch.held";
        case Sentence::Maimed:
            return "watch.maimed";
        case Sentence::Condemned:
            return "watch.condemned";
        case Sentence::None:
        case Sentence::Fined:
            break;
    }
    return "watch.fined";
}

CustodyTaken takeIntoCustody(CrimeLedger& crimes, const Accused& accused, std::int32_t purse,
                             std::uint64_t draw, std::string_view officer) {
    // THE CHARGE SHEET FIRST, draw-free, off the ledger: what the paper asks
    // for (the shipped ladder, the murder override with it), the worst line
    // since the bench last heard you, and the three plea inputs the priest
    // reads, captured now because nothing between the arrest and the plea
    // changes the charge. charge() is const, so reading it after the caller
    // spent the draw reads the same sheet it would have before.
    const ChargeSheet sheet = chargeOf(crimes, accused);
    CustodyTaken out;
    out.tier = sheet.tier;
    out.purseAfter = purse;
    if (sheet.tier == Sentence::Fined) {
        // NO PAPER, SO NO CELL FOR YOU. The search at the door is the
        // pre-court fast path exactly as shipped: the jars to the impound, a
        // charge for his evening, the heat untouched, and out.
        const CrimeLedger::ArrestOutcome outcome = crimes.arrest(accused.skyrunner, purse, draw);
        out.purseAfter = std::max(0, purse - outcome.fine);
        out.unitsSeized = outcome.unitsSeized;
        out.fine = outcome.fine;
        out.heldHours = outcome.heldHours;
    } else {
        // WITH PAPER: the impound, and then the Mission. The sack is emptied
        // here because seized cargo is the Watch's job whatever the bench
        // says; the fine, the nights and the record are the court's, so none
        // of them is written yet and no clock jumps. The plea is a stepped
        // input and the sentence waits on it.
        out.unitsSeized = crimes.seizeAtArrest();
        crimes.openHearing(sheet, out.unitsSeized, draw, officer);
        out.hearingOpened = true;
    }
    out.barkTable = arrestBarkTable(sheet.tier);
    out.barkIndex = crimes.arrests() + out.unitsSeized;
    return out;
}

Arraignment pleadAtBench(CrimeLedger& crimes, Plea plea) {
    if (!crimes.hearing().awaitingPlea()) {
        return Arraignment{};
    }
    return crimes.plead(plea);
}

bool pleaTrainsTongue(const Arraignment& answer) noexcept {
    return answer.heard && answer.plea != Plea::NoPlea;
}

SentenceTerms termsToServe(const CrimeLedger& crimes, std::int32_t purse) noexcept {
    if (!crimes.hearing().judged() || crimes.executed()) {
        // Nothing judged, or a man already hanged: nothing to serve.
        return SentenceTerms{};
    }
    return sentenceTerms(crimes.hearing(), purse);
}

void closeSentence(CrimeLedger& crimes, const SentenceTerms& terms) {
    if (!terms.served) {
        return;
    }
    // THE RECORD, AFTER THE SKIP: the prior, the hand, the blood served or the
    // face remembered, and the heat the ward keeps -- kHeatAfterSentence, live
    // because nothing cools it afterwards. THE ROPE sets the corpse's bit and
    // serves no days.
    if (terms.rope) {
        crimes.sentence(Judgment::TheRope, 0);
        return;
    }
    crimes.sentence(terms.judgment, terms.days);
}

RunEnd ropeEnd(const HearingState& hearing, std::string_view slain, std::int32_t day,
               std::int32_t secondOfDay) {
    // THE ONE TRUE GAME OVER, and none of it is a defeat: no blow landed, no
    // rise, no quay, no clock, no coin. Written from what is already on the
    // record -- the place the ward hangs a man, the corpse the sheet was for
    // or the ladder's own rope, and the clock face at the drop.
    RunEnd end;
    end.ended = true;
    end.place = std::string(kRopePlace);
    end.blood = hearing.sheet.blood;
    end.day = day;
    end.secondOfDay = secondOfDay;
    if (hearing.sheet.blood) {
        end.reason = std::string(slain);
    }
    if (end.reason.empty()) {
        end.reason = std::string(kRopeForSecondRung);
    }
    return end;
}

}  // namespace granadad::sim
