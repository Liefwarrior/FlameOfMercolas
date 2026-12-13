// The justice desk -- the taproom's arrest, plea and sentence glue, on a bare
// crime ledger with no room around it. What the Godot front end calls through
// native/godot/gdext_justice.cpp, and what Tavern now calls for its own.
//
// test_court.cpp already holds the ROOM to the old behaviour through the
// Tavern (the arrest that opens a hearing, the door's fast path, the plea
// training the tongue, the sentence served, the rope); this file holds the
// desk itself: the same answers with nothing but a ledger, a purse and a draw.

#include <doctest/doctest.h>

#include <cstdint>

#include "granadad/sim/contraband.hpp"
#include "granadad/sim/crime.hpp"
#include "granadad/sim/justice.hpp"
#include "granadad/sim/justice_desk.hpp"
#include "granadad/sim/watch.hpp"

using namespace granadad::sim;

namespace {

/// A ledger with paper out: a seen lift after a seen lift until the warrant.
CrimeLedger wanted() {
    CrimeLedger crimes;
    while (!crimes.warrant()) {
        crimes.commit(Crime::Lift, true);
    }
    return crimes;
}

}  // namespace

TEST_CASE("justice desk: the house's grace is the old rule, clamped") {
    CHECK(bouncerGraceSeconds(0, 0, false, false) == kGraceSeconds);
    CHECK(bouncerGraceSeconds(50, 0, false, false) == kGraceSeconds + 10);
    CHECK(bouncerGraceSeconds(0, 0, true, false) == kGraceSeconds + kGraceTokenSeconds);
    CHECK(bouncerGraceSeconds(0, 0, false, true) == kGraceSeconds - kGraceWarrantSeconds);
    CHECK(bouncerGraceSeconds(0, 100, false, true) == kGraceSecondsFloor);
    CHECK(bouncerGraceSeconds(100, 0, true, false) == kGraceSecondsCeiling);
}

TEST_CASE("justice desk: how readily a face is known") {
    CHECK(recognisePermilleFor(false, false, false, false) == 0);
    CHECK(recognisePermilleFor(false, false, false, true) == kRecognisePermille);
    CHECK(recognisePermilleFor(false, false, true, false) == kCondemnedRecognisePermille);
    // Under a face only that face's paper counts: the man's own sheet is hidden.
    CHECK(recognisePermilleFor(true, false, true, true) == 0);
    CHECK(recognisePermilleFor(true, true, false, false) == kRecognisePermille);
}

TEST_CASE("justice desk: taken with paper opens the hearing and writes nothing else") {
    CrimeLedger crimes = wanted();
    const std::int32_t arrests = crimes.arrests();
    Accused accused;
    accused.streetwise = 12;
    accused.templeStanding = 5;
    const CustodyTaken taken = takeIntoCustody(crimes, accused, 30, 0x1234567ULL, "Sergeant Vess");
    CHECK(taken.tier == Sentence::Held);
    CHECK(taken.hearingOpened);
    CHECK(taken.fine == 0);
    CHECK(taken.purseAfter == 30);
    CHECK(taken.barkTable == "watch.held");
    CHECK(crimes.hearing().awaitingPlea());
    CHECK(crimes.hearing().officer == "Sergeant Vess");
    CHECK(crimes.hearing().sheet.streetwise == 12);
    CHECK(crimes.hearing().sheet.templeStanding == 5);
    CHECK(crimes.hearing().sheet.since[static_cast<int>(Crime::Lift)] == crimes.tally(Crime::Lift));
    // The record waits on the bench.
    CHECK(crimes.arrests() == arrests);
    CHECK(crimes.warrant());
}

TEST_CASE("justice desk: a skyrunner's paper asks for the hand, then the rope") {
    CrimeLedger crimes = wanted();
    Accused roofs;
    roofs.skyrunner = true;
    CHECK(chargeOf(crimes, roofs).tier == Sentence::Maimed);
    const CustodyTaken first = takeIntoCustody(crimes, roofs, 0, 7, "Cull");
    CHECK(first.barkTable == "watch.maimed");
    CHECK(pleadAtBench(crimes, Plea::Guilty).heard);
    const SentenceTerms served = termsToServe(crimes, 0);
    REQUIRE(served.served);
    closeSentence(crimes, served);
    CHECK_FALSE(crimes.hearingPending());
    CHECK(crimes.arrests() == 1);
    while (!crimes.warrant()) {
        crimes.commit(Crime::Lift, true);
    }
    CHECK(chargeOf(crimes, roofs).tier == Sentence::Condemned);
    CHECK(arrestBarkTable(Sentence::Condemned) == "watch.condemned");
}

TEST_CASE("justice desk: no paper is the search at the door, fined and out") {
    CrimeLedger crimes;
    REQUIRE(crimes.stash().add(Contraband::Moonshine, 4) == 4);
    const CustodyTaken taken = takeIntoCustody(crimes, Accused{}, 50, 99, "Cull");
    CHECK(taken.tier == Sentence::Fined);
    CHECK_FALSE(taken.hearingOpened);
    CHECK(taken.unitsSeized == 4);
    CHECK(taken.fine == fineFor(0, 4));
    CHECK(taken.purseAfter == 50 - taken.fine);
    CHECK(taken.barkTable == "watch.fined");
    CHECK_FALSE(crimes.hearingPending());
    CHECK(crimes.stash().illicitUnits() == 0);
    CHECK(crimes.lastSentence() == Sentence::Fined);
}

TEST_CASE("justice desk: the plea is refused with nobody at the bench, and trains the tongue") {
    CrimeLedger crimes;
    CHECK_FALSE(pleadAtBench(crimes, Plea::Guilty).heard);
    CHECK_FALSE(termsToServe(crimes, 10).served);
    crimes = wanted();
    (void)takeIntoCustody(crimes, Accused{}, 10, 3, "Vess");
    const Arraignment answer = pleadAtBench(crimes, Plea::Guilty);
    CHECK(answer.heard);
    CHECK(pleaTrainsTongue(answer));
    CHECK(crimes.hearing().judged());
    // Asked again, the bench has already answered.
    CHECK_FALSE(pleadAtBench(crimes, Plea::NotGuilty).heard);
    Arraignment nothing;
    nothing.heard = true;
    nothing.plea = Plea::NoPlea;
    CHECK_FALSE(pleaTrainsTongue(nothing));
}

TEST_CASE("justice desk: the desk serves what the rules price, the same both ways") {
    CrimeLedger crimes = wanted();
    (void)takeIntoCustody(crimes, Accused{}, 40, 0xABCDEFULL, "Vess");
    (void)pleadAtBench(crimes, Plea::Guilty);
    const SentenceTerms terms = termsToServe(crimes, 40);
    const SentenceTerms rules = sentenceTerms(crimes.hearing(), 40);
    CHECK(terms.served == rules.served);
    CHECK(terms.judgment == rules.judgment);
    CHECK(terms.finePaid == rules.finePaid);
    CHECK(terms.hours == rules.hours);
    CHECK(terms.days == rules.days);
    const std::int32_t served = crimes.daysServed();
    closeSentence(crimes, terms);
    CHECK_FALSE(crimes.hearingPending());
    CHECK(crimes.daysServed() == served + terms.days);
    CHECK(crimes.heat() == kHeatAfterSentence);
    CHECK_FALSE(crimes.warrant());
}

TEST_CASE("justice desk: the rope is the end, written off the record") {
    CrimeLedger crimes;
    crimes.markMurderer(3);
    REQUIRE(crimes.warrant());
    const CustodyTaken taken = takeIntoCustody(crimes, Accused{}, 0, 0, "Vess");
    CHECK(taken.tier == Sentence::Condemned);
    const Arraignment answer = pleadAtBench(crimes, Plea::NotGuilty);
    CHECK(answer.heard);
    const SentenceTerms terms = termsToServe(crimes, 0);
    if (terms.rope) {
        const RunEnd named = ropeEnd(crimes.hearing(), "Cannic", 3, 3600);
        CHECK(named.ended);
        CHECK(named.place == kRopePlace);
        CHECK(named.reason == "Cannic");
        CHECK(named.day == 3);
        const RunEnd nameless = ropeEnd(crimes.hearing(), "", 3, 3600);
        CHECK(nameless.reason == kRopeForSecondRung);
        closeSentence(crimes, terms);
        CHECK(crimes.executed());
        CHECK_FALSE(termsToServe(crimes, 0).served);
    } else {
        CHECK(terms.judgment == Judgment::Commuted);
        closeSentence(crimes, terms);
        CHECK(crimes.commuted());
        CHECK(crimes.maimed());
    }
}
