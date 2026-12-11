// UI-EA (LANE HUD): THE LAW OF EARNED TEXT, PINNED.
//
// The brief is a measurable target -- half the words -- and the spec's street
// budgets bind the AT-REST frame: rest #11 is EIGHT words, and everything
// that used to be furniture (clock, purse, case row, room, guild, objective,
// the street sub-label, the build stamp) either sleeps until its own event or
// is gone outright. A diet with no scale regresses one row at a time, which
// is exactly how the HUD grew to twenty-four words in the first place; these
// cases are the scale.
//
// TWO LAYERS, DELIBERATELY. The word counts are asserted at the HudState
// level with the census's own token law (a whitespace-delimited token
// containing an alphanumeric is a word; glyphs are free), because that is
// the level the budget binds and the level a regression lands at. The WAKE
// MACHINERY -- edges arming countdowns, countdowns expiring -- is asserted
// on a real Session through the *Wanted() accessors, the exact pattern
// test_place_plate.cpp already holds the threshold plate to.

#include <doctest/doctest.h>

#include "scratch_dir.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/framebuffer.hpp"
#include "granadad/render/hud.hpp"
#include "granadad/render/pull.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/angle.hpp"
#include "granadad/sim/casebook.hpp"
#include "granadad/sim/docks.hpp"
#include "granadad/sim/player.hpp"

using namespace granadad::render;
namespace sim = granadad::sim;

namespace {

/// The census's own measurement law: a WORD is a whitespace-delimited token
/// containing at least one alphanumeric ("5/10" is one word; "T" is a word);
/// bars, bullets and bare punctuation are glyphs and count zero.
[[nodiscard]] int wordsIn(std::string_view text) {
    int words = 0;
    bool inToken = false;
    bool tokenCounts = false;
    for (const char c : text) {
        if (c == ' ' || c == '\t' || c == '\n') {
            if (inToken && tokenCounts) {
                ++words;
            }
            inToken = false;
            tokenCounts = false;
            continue;
        }
        inToken = true;
        if (std::isalnum(static_cast<unsigned char>(c)) != 0) {
            tokenCounts = true;
        }
    }
    if (inToken && tokenCounts) {
        ++words;
    }
    return words;
}

/// Every word drawHud would put on the frame for this state, counted through
/// the same gates drawHud draws through (a row at zero fade or with an empty
/// label costs nothing). The compass is charged at its worst case -- five
/// point labels in the 180-degree window -- and the clock at one word, the
/// purse at two, exactly what they print.
[[nodiscard]] int hudWordCount(const HudState& s) {
    int words = 0;
    if (s.showCompass) {
        words += 5;  // worst-case visible points: e.g. W NW N NE E
    }
    if (s.timeOfDaySeconds >= 0 && s.clockFade > 0.0F) {
        words += 1;  // "20:02"
    }
    if (s.coin >= 0 && s.purseFade > 0.0F) {
        words += 2;  // "120 C"
    }
    const auto row = [&](std::string_view label, float fade) {
        if (!label.empty() && fade > 0.0F) {
            words += wordsIn(label);
        }
    };
    row(s.standingLabel, s.standingFade);
    row(s.heatLabel, s.heatFade);
    row(s.stashLabel, s.stashFade);
    row(s.spellLabel, s.spellFade);
    for (std::size_t i = 0; i < s.effectLabels.size(); ++i) {
        row(s.effectLabels[i], s.effectFades[i]);
    }
    row(s.stealthLabel, s.stealthFade);
    row(s.lockLabel, s.lockFade);
    row(s.blockLabel, s.blockFade);
    row(s.handsLabel, s.handsFade);
    row(s.turnLabel, s.turnFade);
    row(s.caseLabel, s.caseFade);
    row(s.roomLabel, s.roomFade);
    row(s.guildLabel, s.guildFade);
    row(s.objectiveLabel, s.objectiveFade);
    row(s.rivalLabel, s.rivalFade);
    row(s.wheelHint, s.wheelHintFade);
    if (s.showAlert && s.alertFade > 0.0F) {
        row(s.alert, 1.0F);
    }
    row(s.placePlate, s.placePlateFade);
    row(s.casePlate, s.casePlateFade);
    // THE PULL PACK: the followed lead's line is STATE tier (up whenever a
    // lead is followed, drawn with the compass), the toast is EVENT tier.
    if (s.showCompass) {
        row(s.pullLabel, 1.0F);
    }
    row(s.skillToast, s.skillToastFade);
    if (s.quickBarFade > 0.0F) {
        words += 10;  // the ten slot digits
        if (s.quickSelected >= 0 &&
            s.quickSelected < static_cast<int>(s.quickSlots.size())) {
            words += wordsIn(s.quickSlots[static_cast<std::size_t>(s.quickSelected)]);
        }
    }
    if (!s.aimVerb.empty() && s.interactFade > 0.0F) {
        words += wordsIn(s.aimKey) + wordsIn(s.aimVerb) + wordsIn(s.aimSubject) +
                 wordsIn(s.aimNote);
    }
    return words;
}

/// The rest street, exactly as a settled session assembles it: compass and
/// bars up, the LOOK verb on the reticle, every reference row asleep. This is
/// the state the wake tests below prove a real Session settles into.
[[nodiscard]] HudState restStreet() {
    HudState rest;
    rest.health = 100;
    rest.fatigue = 160;
    rest.fatigueMax = 160;
    rest.yawBam = sim::kFacingNorth;
    rest.timeOfDaySeconds = 20 * 3600;
    rest.clockFade = 0.0F;  // asleep: no tick, no charge, no priced page
    rest.coin = 120;
    rest.purseFade = 0.0F;  // asleep: no delta
    rest.caseLabel = "CASE 0/1 > MISSION OF THE FLAME";
    rest.caseFade = 0.0F;   // asleep: no beat moved, no book closed
    rest.aimKey = "E";
    rest.aimVerb = "LOOK";
    return rest;
}

/// hud.cpp's own kGlyphH, restated: the 4x6 font is six rows tall, and the
/// ribbon strip is one glyph row plus a scale unit of air plus its shadow.
constexpr int kGlyphHeightForTests = 6;

SessionConfig quietDocks(int hour = 20) {
    SessionConfig config;
    config.contentDir = granadad::content::contentDir();
    config.world = sim::docks::kWorldName;
    config.timeOfDay = hour * 3600;
    config.spawnYaw = sim::kFacingNorth;
    config.spawnYawGiven = true;
    config.width = 320;
    config.height = 180;
    return config;
}

}  // namespace

TEST_CASE("the rest street holds the spec's eight-word budget") {
    // UI-EA-SPEC 1.2 #11: rest = 8. Compass (worst case five letters) plus
    // the reticle's own "E - LOOK" is seven; everything else is asleep.
    const HudState rest = restStreet();
    const int words = hudWordCount(rest);
    INFO("rest street words: ", words);
    CHECK(words <= 8);

    // And the rest frame DRAWS that way: the clock, the purse and the case
    // row put zero ink on the frame at zero fade, so the counted budget and
    // the rendered frame are one fact.
    Framebuffer bare(640, 360);
    bare.clear(Rgb{0.10F, 0.12F, 0.14F});
    Framebuffer awake(640, 360);
    awake.clear(Rgb{0.10F, 0.12F, 0.14F});
    HudState lit = rest;
    lit.clockFade = 1.0F;
    lit.purseFade = 1.0F;
    lit.caseFade = 1.0F;
    drawHud(awake, lit);
    Framebuffer asleep(640, 360);
    asleep.clear(Rgb{0.10F, 0.12F, 0.14F});
    drawHud(asleep, rest);
    std::size_t awakeInk = 0;
    std::size_t asleepInk = 0;
    for (std::size_t i = 0; i < bare.pixels().size(); ++i) {
        awakeInk += bare.pixels()[i] != awake.pixels()[i] ? 1U : 0U;
        asleepInk += bare.pixels()[i] != asleep.pixels()[i] ? 1U : 0U;
    }
    INFO("ink awake ", awakeInk, ", asleep ", asleepInk);
    CHECK(awakeInk > asleepInk);  // the three woken rows really draw...
    CHECK(asleepInk > 0);         // ...and the rest frame still has its compass and bars
}

TEST_CASE("the followed lead is the one line the rest budget grew by, and it is never more than seven words") {
    // UI-EA-SPEC 1.2 #11, amended by the PULL PACK: rest = 8, plus the
    // followed lead's line -- bearing and paces (2), the place in the sign's
    // own words (the article kept: MISSION OF THE FLAME, 4), BELOW or ABOVE
    // off-plane (1) -- while a lead is followed. The longest line any
    // authored lead can print is pinned here across all three case files
    // from one fixed spot on three bands, so a renamed place cannot quietly
    // grow the street.
    const sim::CasebookRaws bloodletter = sim::CasebookRaws::load(granadad::content::contentDir());
    const sim::CasebookRaws courier =
        sim::CasebookRaws::loadFile(sim::missionSheetRawsPath(granadad::content::contentDir()));
    const sim::CasebookRaws eviction =
        sim::CasebookRaws::loadFile(sim::evictionRawsPath(granadad::content::contentDir()));
    int widest = 0;
    std::string widestLine;
    for (const sim::CasebookRaws* file : {&bloodletter, &courier, &eviction}) {
        for (const sim::Lead& lead : file->leads()) {
            // From the Mission's back room, on the surface band AND from a
            // body a plane up or down -- so every lead prints its BELOW or
            // ABOVE word somewhere in the sweep, the way the street words
            // it (the book keeps the band number; that form is the page's).
            for (const std::int32_t band : {19, 20, 18}) {
                const std::string line = pullLine(
                    pullBearing(126, 110, band, lead.site, false, BandWord::Relative),
                    lead.place);
                INFO("line: ", line);
                CHECK(wordsIn(line) <= 7);
                if (static_cast<int>(line.size()) > widest) {
                    widest = static_cast<int>(line.size());
                    widestLine = line;
                }
            }
        }
    }
    HudState rest = restStreet();
    rest.pullLabel = widestLine;
    const int words = hudWordCount(rest);
    INFO("rest street with the followed lead: ", words, " words (", widestLine, ")");
    CHECK(words <= 8 + 7);
    // And with no lead followed the old budget is untouched.
    CHECK(hudWordCount(restStreet()) <= 8);
}

TEST_CASE("the followed-lead strip is pinned at 320x180 and 1920x1080: whole, under the ribbon, clear of the corner and the play space") {
    // The one line the diet put back has to fit where the old sub-label
    // lived at the two sizes the game runs at the ends of, with the corner
    // FULL (clock, purse, standing, heat) -- the two are in one band and a
    // centred line that ran under a right-anchored corner would be the lock
    // row through the guild row again. The line yields to the corner (it
    // sheds the article, then clips the place), so it is measured on the
    // frame the corner is actually on.
    for (const auto& size : {std::pair{320, 180}, std::pair{1920, 1080}}) {
        Framebuffer bare(size.first, size.second);
        bare.clear(Rgb{0.10F, 0.12F, 0.14F});

        // THE CORNER ALONE, so its ink can be told apart.
        HudState cornerOnly;
        cornerOnly.showCompass = false;
        cornerOnly.showHealth = false;
        cornerOnly.timeOfDaySeconds = 20 * 3600;
        cornerOnly.clockFade = 1.0F;
        cornerOnly.coin = 120;
        cornerOnly.purseFade = 1.0F;
        cornerOnly.standingLabel = "WELL SPOKEN OF";
        cornerOnly.heatLabel = "HEAT 12  WANTED";
        Framebuffer corner(size.first, size.second);
        corner.clear(Rgb{0.10F, 0.12F, 0.14F});
        drawHud(corner, cornerOnly);

        // THE WHOLE STREET WITH THE CORNER FULL, without and with the line.
        HudState street = restStreet();
        street.clockFade = 1.0F;
        street.purseFade = 1.0F;
        street.standingLabel = cornerOnly.standingLabel;
        street.heatLabel = cornerOnly.heatLabel;
        Framebuffer without(size.first, size.second);
        without.clear(Rgb{0.10F, 0.12F, 0.14F});
        drawHud(without, street);
        HudState lined = street;
        lined.pullLabel = "SW 120  THE DROWNED-NAME WALL  BELOW";
        Framebuffer with(size.first, size.second);
        with.clear(Rgb{0.10F, 0.12F, 0.14F});
        drawHud(with, lined);

        const CentreRect centre = hudCentreRect(size.first, size.second);
        const int scale = hudScale(size.second);
        const int stripBottom = 3 * scale + (kGlyphHeightForTests + 1) * scale + scale;
        std::size_t lineInk = 0;
        int minX = size.first;
        int maxX = -1;
        for (int y = 0; y < size.second; ++y) {
            for (int x = 0; x < size.first; ++x) {
                const std::size_t i = with.index(x, y);
                const bool lineDrew = with.pixels()[i] != without.pixels()[i];
                const bool cornerDrew = corner.pixels()[i] != bare.pixels()[i];
                if (!lineDrew) {
                    continue;
                }
                ++lineInk;
                minX = std::min(minX, x);
                maxX = std::max(maxX, x);
                INFO("line ink at ", x, ",", y, " (", size.first, "x", size.second, ")");
                // Under the ribbon, above the play space...
                CHECK(y >= stripBottom);
                CHECK(y < centre.y0);
                // ...and never on a pixel the full corner painted.
                CHECK_FALSE(cornerDrew);
            }
        }
        CHECK(lineInk > 0);
        // Whole: both ends inside the frame with a margin of air.
        CHECK(minX >= 6 * scale);
        CHECK(maxX < size.first - 6 * scale);
    }
}

TEST_CASE("the crosshair-prompt surface holds its fourteen-word budget") {
    // UI-EA-SPEC 1.2 #13: actor plate + rank + verb + compass = 14. The
    // standing row is the "rank 3" the spec keeps up; case, clock, street
    // and stamp are the cut.
    HudState aimed = restStreet();
    aimed.aimSubject = "GERTA SALTCOTTE";
    aimed.aimNote = "BARTENDER";
    aimed.aimVerb = "TALK";
    aimed.standingLabel = "WELL SPOKEN OF";
    const int words = hudWordCount(aimed);
    INFO("crosshair surface words: ", words);
    CHECK(words <= 14);
}

TEST_CASE("a fresh session settles into the rest state: every reference row asleep") {
    Session session(quietDocks());
    // Settle well past any boot bookkeeping. Nobody presses anything, so the
    // first-run gate holds the courier and nothing else is scheduled.
    session.stepMany(sim::MoveInput{}, 60);
    CHECK_FALSE(session.clockWanted());
    CHECK_FALSE(session.purseWanted());
    CHECK_FALSE(session.caseRowWanted());
    CHECK_FALSE(session.roomRowWanted());
    CHECK_FALSE(session.guildRowWanted());
    CHECK_FALSE(session.objectiveRowWanted());
    CHECK_FALSE(session.wheelHintWanted());
    CHECK_FALSE(session.placePlateWanted());
    CHECK_FALSE(session.casePlateWanted());
    CHECK(session.wheelHintLabel().empty());
}

TEST_CASE("a time charge wakes the clock, and the clock goes back to sleep") {
    Session session(quietDocks());
    session.stepMany(sim::MoveInput{}, 5);
    REQUIRE_FALSE(session.clockWanted());

    // A charge: the wait machinery jumps the hour, the same skipSeconds every
    // travel and every wait pick spends.
    session.skipToHour(21);
    session.stepMany(sim::MoveInput{}, 1);
    CHECK(session.clockWanted());

    // ~2.5 seconds later it is furniture no more.
    session.stepMany(sim::MoveInput{}, 160);
    CHECK_FALSE(session.clockWanted());
}

TEST_CASE("closing the casebook wakes the case row briefly -- the recap, then sleep") {
    Session session(quietDocks());
    session.stepMany(sim::MoveInput{}, 5);
    REQUIRE_FALSE(session.caseRowWanted());

    session.toggleCasebook();
    session.stepMany(sim::MoveInput{}, 2);
    session.toggleCasebook();
    session.stepMany(sim::MoveInput{}, 1);
    CHECK(session.caseRowWanted());

    session.stepMany(sim::MoveInput{}, 160);
    CHECK_FALSE(session.caseRowWanted());
}

TEST_CASE("the quick bar's step toast rides the first two risings and then retires") {
    Session session(quietDocks());
    session.stepMany(sim::MoveInput{}, 5);
    REQUIRE_FALSE(session.wheelHintWanted());

    // First rising: a number press brings the bar up, and the toast teaches
    // the STEP in the keyboard's own words -- nine and the sticks cut the
    // QuickWheel hold, so the wheel is what there is to teach.
    session.selectQuickSlot(0);
    session.stepMany(sim::MoveInput{}, 1);
    CHECK(session.wheelHintWanted());
    CHECK(session.wheelHintLabel() == "WHEEL - STEP");

    // The pair go down together.
    session.stepMany(sim::MoveInput{}, 130);
    REQUIRE_FALSE(session.quickBarWanted());
    CHECK_FALSE(session.wheelHintWanted());

    // Second rising: taught once more.
    session.selectQuickSlot(1);
    session.stepMany(sim::MoveInput{}, 1);
    CHECK(session.wheelHintWanted());
    session.stepMany(sim::MoveInput{}, 130);
    REQUIRE_FALSE(session.wheelHintWanted());

    // Third rising: the bar comes up, the toast does not. Two showings is
    // teaching; three is nagging.
    session.selectQuickSlot(2);
    session.stepMany(sim::MoveInput{}, 1);
    CHECK(session.quickBarWanted());
    CHECK_FALSE(session.wheelHintWanted());
}

TEST_CASE("the quick bar strip is snapped fully open, not mid-ease, the instant a slot is "
          "chosen -- the --quickbar shutter's own sequence, with no step() to close the gap") {
    // KITFIX LANE. A capture off SmokeRunConfig::quickbar (Grimoire open, a
    // crafting walked onto a slot, the page closed, the number pressed, all
    // with --settle-steps=0) showed no strip at all. quickBarWanted() was
    // already proven true by the case above; the missing half of the promise
    // is the drawn VALUE, and this pins it directly rather than through a
    // screenshot.
    Session session(quietDocks());

    // Put the strip through one full rise and most of a fall with NOTHING
    // else touching it, so quickBarFadeValue() lands on a genuine mid-ease
    // number rather than the dead stop showQuickBar()'s old guard already
    // handled. quickBarAnim_ eases over kPageEaseSteps (8) either way: 120
    // steps exhausts the show countdown, four more spend half the fall.
    session.selectQuickSlot(0);
    session.stepMany(sim::MoveInput{}, 124);
    REQUIRE_FALSE(session.quickBarWanted());
    REQUIRE(session.quickBarFadeValue() == doctest::Approx(0.5F));

    // The --quickbar shutter's own four calls, back to back, NOT ONE step()
    // between them -- exactly what --settle-steps=0 photographs. Closing the
    // Grimoire before the press is the smoke script's own order (see
    // SmokeRunConfig::quickbar's header in session.cpp): the page is down by
    // the time the number lands, so conversingNow() is false and nothing
    // stands the strip back down again.
    session.toggleGrimoire();
    REQUIRE(session.grimoireOpen());
    session.closeConversation();
    REQUIRE_FALSE(session.grimoireOpen());
    session.selectQuickSlot(1);

    CHECK(session.quickBarWanted());
    // THE FIX ITSELF: snapped, not resumed from the 0.5 it was mid-falling
    // through. Under the old guard (snapTo only from a dead stop) this stays
    // 0.5F and the assertion below is the one that catches it.
    CHECK(session.quickBarFadeValue() == 1.0F);
}

namespace {

/// The pixels two frames of one size disagree on, and the rows they disagree
/// on -- so a case can say "something drew" and "only inside the band".
struct FrameDiff {
    std::size_t pixels = 0;
    int minY = 1 << 30;
    int maxY = -1;
};

[[nodiscard]] FrameDiff frameDiff(const Framebuffer& a, const Framebuffer& b, int w, int h) {
    FrameDiff out;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const std::size_t i = a.index(x, y);
            if (a.pixels()[i] != b.pixels()[i]) {
                ++out.pixels;
                out.minY = std::min(out.minY, y);
                out.maxY = std::max(out.maxY, y);
            }
        }
    }
    return out;
}

}  // namespace

TEST_CASE("the quick bar strip is never the row the band drops, and its four cell states are "
          "four different shapes") {
    // THE CELLS PASS (2026-09-26). The auditor's line on the reshot frames:
    // at 960x540, 1280x720 and 2560x1440 the --flame --quickbar shutter showed
    // NO STRIP AT ALL. The voice lane's street line took its band slot ahead
    // of the strip, and the row of air the kitfix bought for the strip
    // (band.pad(rowHeight(minor)), always) then had no slot left above the
    // play-space floor: a four-slot band -- the alert's two, the voice line's
    // one -- refused the padded take, and the feature under test was not
    // drawn. The strip is taken ahead of the voice line now (hand-on feedback
    // outranks a bark it can share the band with) and the air is bought only
    // when the band is empty and given back when the take is refused. Pinned
    // with all three lit at every capture size, 1600x900 included.
    HudState lit;
    lit.alert = "KLED TARBECK: THAT IS YOUR ONE. OUT OF THIS HOUSE, OR I PUT YOU OUT.";
    lit.voiceName = "FATHER MAELL";
    lit.voiceLine = "GO WELL. THERE'S A BOWL KEPT BACK FOR YOU TONIGHT.";
    lit.voiceFade = 1.0F;
    lit.quickSlots = {"", "", "CLEAR THE HEAD", "", "STING", "", "", "", "", ""};
    lit.quickSelected = 4;
    lit.quickEquipped = 2;
    lit.quickBarFade = 1.0F;
    // And the wheel's tutor toast, which rides the strip's own plate and
    // costs the band no slot.
    lit.wheelHint = "WHEEL - STEP";
    lit.wheelHintFade = 1.0F;

    const auto drawn = [](int w, int h, const HudState& state) {
        Framebuffer frame(w, h);
        frame.clear(Rgb{0.20F, 0.18F, 0.16F});
        drawHud(frame, state);
        return frame;
    };

    for (const auto& [w, h] : {std::pair{320, 180}, std::pair{640, 360}, std::pair{960, 540},
                               std::pair{1280, 720}, std::pair{1600, 900},
                               std::pair{1920, 1080}, std::pair{2560, 1440}}) {
        INFO("at ", w, "x", h);
        const Framebuffer all = drawn(w, h, lit);

        // The strip drew: the frame without it differs, and only in the band.
        HudState noStrip = lit;
        noStrip.quickBarFade = 0.0F;
        const FrameDiff strip = frameDiff(all, drawn(w, h, noStrip), w, h);
        CHECK(strip.pixels > 0);
        CHECK(strip.minY >= hudCentreRect(w, h).y1);

        // The hint drew, on the strip's plate.
        HudState noHint = lit;
        noHint.wheelHintFade = 0.0F;
        CHECK(frameDiff(all, drawn(w, h, noHint), w, h).pixels > 0);

        // And it did not evict the street's line or the alert to get there
        // -- except at 320x180, the smoke size, where the band is three
        // slots and the third cannot seat the line's plate whole: a row is
        // dropped rather than drawn under its own rail (BottomBand::take's
        // clearance; the player critic read "FAIHER HAELL" off the clamped
        // rail this replaced).
        //
        // AUDIT ROUND 5 (A15): and at 2560x1440, where the shout drawn at
        // scale 7 spends two slots, the strip and the line both hold their
        // letters AND their shadows inside their rails now, with the band's
        // air between the plates -- the three no longer fit, and the line,
        // last in priority, is the row that goes whole. Every other size
        // seats all three.
        //
        // ROUND 5 (the director's gutter audit): and at 1920x1080 too, now
        // the band keeps the gutter between plates (8 px at 1080) and the
        // shout's plate its whole overhang -- a bouncer's warning and the
        // strip at once is a moment the street's bark can sit out.
        HudState noVoice = lit;
        noVoice.voiceFade = 0.0F;
        if (h > 180 && h < 1080) {
            CHECK(frameDiff(all, drawn(w, h, noVoice), w, h).pixels > 0);
        } else {
            CHECK(frameDiff(all, drawn(w, h, noVoice), w, h).pixels == 0);
        }
        HudState noAlert = lit;
        noAlert.alert = {};
        CHECK(frameDiff(all, drawn(w, h, noAlert), w, h).pixels > 0);

        // FOUR STATES, FOUR SHAPES: emptying the loaded-but-unselected slot,
        // un-equipping, and un-selecting each change the drawn strip, so a
        // player can tell them apart before a digit is read.
        HudState emptied = lit;
        emptied.quickSlots[4] = "";
        CHECK(frameDiff(all, drawn(w, h, emptied), w, h).pixels > 0);
        HudState unequipped = lit;
        unequipped.quickEquipped = -1;
        CHECK(frameDiff(all, drawn(w, h, unequipped), w, h).pixels > 0);
        HudState unselected = lit;
        unselected.quickSelected = -1;
        CHECK(frameDiff(all, drawn(w, h, unselected), w, h).pixels > 0);
    }
}

TEST_CASE("the tutor band holds, yields, and spends its countdown once a step") {
    // The cross-lane contract (c): this lane lands the countdown/toggle
    // helper, PAGES instantiates one per band, FLOW raises it on wake
    // events. These are the semantics the other two lanes build against.
    TutorBand band;
    band.anim.snapTo(false);
    CHECK_FALSE(band.wanted());
    CHECK(band.value() == 0.0F);

    // An event raises it in full for the tutor hold.
    band.raise();
    CHECK(band.wanted());
    band.sync(false);
    for (int i = 0; i < kTutorHoldSteps; ++i) {
        band.sync(false);  // re-asserted many times a step, like every toggle
        band.advance();
    }
    CHECK_FALSE(band.wanted());

    // A raise extends a live hold and never shortens one.
    band.raise(100);
    band.raise(10);
    CHECK(band.showSteps == 100);
    band.raise(120);
    CHECK(band.showSteps == 120);

    // Suppression puts the band down without spending the countdown -- a page
    // over the top does not eat the hold.
    band.sync(true);
    CHECK_FALSE(band.anim.target());
    band.sync(false);
    CHECK(band.anim.target());

    // cancel() is the page closing: down now, nothing left to show.
    band.cancel();
    CHECK_FALSE(band.wanted());
}

TEST_CASE("the lead-opened notice keeps the case row down -- one piece of news, once") {
    // UI-EA-SPEC 1.2 #16: "case row asleep -- the notice IS the case news."
    // Reading Crell's ledger opens three leads: the plate fires AND the case
    // row's own text changes on the same step, and the row must lose.
    const sim::CasebookRaws raws = sim::CasebookRaws::load(granadad::content::contentDir());
    const std::int32_t ledger = raws.indexOf("weighhouse-ledger");
    if (ledger < 0) {
        return;  // no authored case in this content dir; nothing to announce
    }
    const sim::Lead& lead = raws.leads()[static_cast<std::size_t>(ledger)];
    SessionConfig config = quietDocks(8);
    config.spawnX = lead.site.x;
    config.spawnY = lead.site.y;
    config.spawnBand = lead.site.band;
    Session session(config);
    session.stepMany(sim::MoveInput{}, 2);
    REQUIRE(session.casebook().hear(ledger));
    session.examine();
    CHECK(session.casePlateWanted());
    CHECK_FALSE(session.caseRowWanted());
}

TEST_CASE("PHASE 9 ROUND 5: the health bar shows the first point lost and the last one held") {
    // The bar used to round its sixteen segments UP: five points off a
    // hundred drew a full bar under ARMOUR TURNS 4. Whole segments round
    // down now and the remainder fills the next one part-way.
    const auto draw = [](int health) {
        Framebuffer frame(640, 360);
        HudState hud;
        hud.health = health;
        hud.healthMax = 100;
        drawHud(frame, hud);
        return frame;
    };
    const Framebuffer full = draw(100);
    const Framebuffer scratched = draw(99);
    const Framebuffer hurt = draw(95);
    const Framebuffer last = draw(1);
    const Framebuffer gone = draw(0);
    CHECK(full.pixels() != scratched.pixels());
    CHECK(scratched.pixels() != hurt.pixels());
    CHECK(full.pixels() != hurt.pixels());
    // One point still draws a sliver; nothing draws none.
    CHECK(last.pixels() != gone.pixels());
}

TEST_CASE("PHASE 11 (N3/S6): Grimoire rows and quick-bar stay compact with all five core spells known") {
    SessionConfig config = quietDocks(14);
    Session session(config);
    session.stepMany(sim::MoveInput{}, 2);

    sim::Tavern& tavern = session.tavern();
    const char* coreIds[] = {"knit_the_skin", "lantern_wisp", "spark_bolt", "still_the_blood",
                             "stir_the_bile"};
    for (int i = 0; i < 5; ++i) {
        const sim::Spell* def = tavern.spellbook().find(coreIds[i]);
        REQUIRE(def != nullptr);
        REQUIRE(tavern.dialogue().grimoire().learn(*def));
        REQUIRE(tavern.bindSpellToSlot(i, coreIds[i]));
    }

    // Grimoire rows must carry real per-spell wind cost (ROUND 5: the cooldown
    // went -- it was ticks printed as seconds) and fit comfortably inside stripCard width without anchor-suffix bloat.
    session.toggleGrimoire();
    session.stepMany(sim::MoveInput{}, 2);
    const std::vector<std::string> rows = session.grimoireRows();
    REQUIRE(rows.size() == 5U);
    bool sawHigherWind = false;
    for (const std::string& row : rows) {
        CAPTURE(row);
        CHECK(row.size() <= 46U);
        CHECK(row.find("NEEDS") == std::string::npos);
        // ROUND 5: "14 WIND", not "W14" (the director: plain words).
        if (row.find("14 WIND") != std::string::npos || row.find("12 WIND") != std::string::npos) {
            sawHigherWind = true;
        }
    }
    CHECK(sawHigherWind);

    // Grimoire page draws cleanly across resolutions with all five spells known.
    for (const auto& [w, h] : {std::pair{640, 360}, std::pair{960, 540}, std::pair{1280, 720}}) {
        Framebuffer frame(w, h);
        frame.clear(Rgb{0.18F, 0.16F, 0.14F});
        session.drawFrame(frame);
        CHECK(frame.width() == w);
    }

    // Quick-bar strip draws cleanly with Spark Bolt selected (real W14 & WIT-scaled cooldown).
    session.toggleGrimoire();
    session.selectQuickSlot(2);  // spark_bolt
    session.stepMany(sim::MoveInput{}, 2);
    CHECK(session.quickBarWanted());
    CHECK(session.spellLine().find("SPARK BOLT") != std::string::npos);
    for (const auto& [w, h] : {std::pair{640, 360}, std::pair{960, 540}, std::pair{1280, 720}}) {
        Framebuffer frame(w, h);
        frame.clear(Rgb{0.18F, 0.16F, 0.14F});
        session.drawFrame(frame);
        CHECK(frame.width() == w);
    }
}

TEST_CASE("phase 12b: dialogue page with keywords, cursor, NEW marks, and scroll keeps centre clear") {
    // Every new DialogueViewState field (replyHistory, keywordCursor,
    // replyScroll, topicIsNew) must respect hudCentreRect(w, h) at all
    // standard resolutions without growing the top band into the centre.
    DialogueViewState base;
    base.open = true;
    base.speaker = "FATHER MAELL";
    base.epithet = "PRIEST OF THE MISSION OF THE FLAME";
    base.attitude = "WARM";
    base.replyHistory = {
        DialogueHistoryEntry{
            "The corpse lay above the Outfall grate, bled dry of more than claws explain. Look at "
            "the flagstones inside.",
            {
                DialogueKeywordSpan{21, 17, "the-outfall"},
                DialogueKeywordSpan{89, 10, "black-ichor"},
            }},
        DialogueHistoryEntry{
            "A bled corpse washed against the Outfall grate; the Mission took the body in for "
            "rites.",
            {
                DialogueKeywordSpan{29, 17, "the-outfall"},
                DialogueKeywordSpan{48, 11, "mission-of-the-flame"},
                DialogueKeywordSpan{69, 4, "mission-body"},
            }},
    };
    base.topics = {
        "THE BLOODLETTER",
        "THE OUTFALL",
        "BLACK ICHOR",
        "THE MISSION BODY",
        "WEIGHHOUSE LEDGER",
        "SAY NO MORE",
    };
    base.topicIsNew = {false, true, true, true, false, false};

    for (const auto& [w, h] : {std::pair{640, 360}, std::pair{1280, 720}, std::pair{1920, 1080}}) {
        const CentreRect centre = hudCentreRect(w, h);
        const Rgb ground{0.16F, 0.14F, 0.12F};

        for (int kwCursor : {-1, 0, 1, 2}) {
            for (int scroll : {0, 1, 3}) {
                DialogueViewState st = base;
                st.keywordCursor = kwCursor;
                st.replyScroll = scroll;

                Framebuffer clean(w, h);
                clean.clear(ground);
                Framebuffer drawnFrame(w, h);
                drawnFrame.clear(ground);
                drawDialogue(drawnFrame, st);

                int centreDirty = 0;
                for (int y = centre.y0; y < centre.y1; ++y) {
                    for (int x = centre.x0; x < centre.x1; ++x) {
                        const std::size_t off = drawnFrame.index(x, y);
                        if (drawnFrame.pixels()[off] != clean.pixels()[off]) {
                            ++centreDirty;
                        }
                    }
                }
                CAPTURE(w);
                CAPTURE(h);
                CAPTURE(kwCursor);
                CAPTURE(scroll);
                CHECK(centreDirty == 0);
            }
        }
    }
}

TEST_CASE("phase 13: the journal index, an entry and a search keep the centre clear") {
    // The index is drawn on the conversation surface, so it has to keep the
    // conversation's rule: two bands, the middle of the frame the street's.
    // The views are the Session's own, built from a scripted conversation.
    SessionConfig cfg;
    cfg.contentDir = granadad::content::contentDir();
    cfg.timeOfDay = 20 * 3600;
    Session session(cfg);
    sim::DialogueDirector& talk = session.tavern().dialogue();
    (void)talk.learnFromLead("mission-backroom", 1);
    (void)talk.learnFromLead("mission-flagstones", 1);
    sim::Speaker maell;
    maell.actorId = 10;
    maell.name = "Father Maell";
    maell.notableId = "maell";
    maell.family = sim::JobFamily::Clergy;
    maell.factionId = "temple";
    REQUIRE(talk.open(maell, 20 * 3600));
    (void)talk.askTopic("the-bloodletter", 5);
    (void)talk.askTopic("black-ichor", 6);
    talk.close();
    sim::Speaker venn;
    venn.actorId = 11;
    venn.name = "Master Venn";
    venn.family = sim::JobFamily::Trade;
    venn.factionId = "merchants";
    REQUIRE(talk.open(venn, 20 * 3600));
    (void)talk.askTopic("the-bloodletter", 7);
    (void)talk.askTopic("black-ichor", 8);
    talk.close();

    session.toggleCasebook();
    REQUIRE(session.routeJournalKey(Key::I));
    REQUIRE(session.journalIndexOpen());

    std::vector<std::pair<std::string, DialogueViewState>> views;
    for (const InputDevice dev : {InputDevice::KeyboardMouse, InputDevice::Pad}) {
        session.noteInputDevice(dev);
        views.emplace_back("index", session.journalIndexView());
        REQUIRE(session.openJournalEntry(sim::JournalEntryKind::Person, "@10"));
        views.emplace_back("person", session.journalIndexView());
        REQUIRE(session.openJournalEntry(sim::JournalEntryKind::Topic, "the-bloodletter"));
        views.emplace_back("topic", session.journalIndexView());
        (void)session.routeJournalKey(Key::RightBracket);  // the detail pane, scrolled
        views.emplace_back("topic-scrolled", session.journalIndexView());
        REQUIRE(session.routeJournalKey(Key::Escape));
        REQUIRE(session.routeJournalKey(Key::Escape));
        REQUIRE_FALSE(session.journalEntryOpen());
    }
    session.noteInputDevice(InputDevice::KeyboardMouse);
    REQUIRE(session.routeJournalKey(Key::Slash));
    for (const Key k : {Key::T, Key::H, Key::E}) {
        REQUIRE(session.routeJournalKey(k));
    }
    views.emplace_back("search", session.journalIndexView());
    REQUIRE(session.routeJournalKey(Key::Z));
    views.emplace_back("search-empty", session.journalIndexView());

    for (const auto& [w, h] : {std::pair{640, 360}, std::pair{1280, 720}, std::pair{1920, 1080}}) {
        const CentreRect centre = hudCentreRect(w, h);
        const Rgb ground{0.16F, 0.14F, 0.12F};
        for (const auto& [name, view] : views) {
            Framebuffer clean(w, h);
            clean.clear(ground);
            Framebuffer drawn(w, h);
            drawn.clear(ground);
            DialogueViewState settled = view;
            settled.openAmount = 1.0F;
            drawDialogue(drawn, settled);
            int centreDirty = 0;
            for (int y = centre.y0; y < centre.y1; ++y) {
                for (int x = centre.x0; x < centre.x1; ++x) {
                    const std::size_t off = drawn.index(x, y);
                    if (drawn.pixels()[off] != clean.pixels()[off]) {
                        ++centreDirty;
                    }
                }
            }
            CAPTURE(w);
            CAPTURE(h);
            CAPTURE(name);
            CHECK(centreDirty == 0);
            // An open entry's asks are drawn: down the left gutter, beside
            // the centre, where the frame had nothing.
            if (!view.sideColumn.empty()) {
                int gutterDrawn = 0;
                for (int y = centre.y0; y < centre.y1; ++y) {
                    for (int x = 0; x < centre.x0; ++x) {
                        const std::size_t off = drawn.index(x, y);
                        if (drawn.pixels()[off] != clean.pixels()[off]) {
                            ++gutterDrawn;
                        }
                    }
                }
                CHECK(gutterDrawn > 0);
            }
        }
    }
}

TEST_CASE("phase 14: the front pages -- menu, title, SAVE, LOAD and their questions -- keep the centre clear") {
    // All four faces of the pause page draw as front pages: two bands, the
    // middle of the frame the street's. One slot written so the lists carry
    // a full row, an empty row and (on LOAD) the dim ones; every armed
    // question drawn as well. And no row pokes out of the frame or into the
    // band's edge line.
    const std::filesystem::path dir =
        granadad::testing::scratchPath("granadad-hud-diet-p14");
    std::filesystem::remove_all(dir);
    SessionConfig cfg;
    cfg.contentDir = granadad::content::contentDir();
    cfg.timeOfDay = 20 * 3600;
    Session session(cfg);
    session.setSaveContext(dir, [] { return std::uint64_t{1767268800}; });
    REQUIRE(session.saveToSlot(1));

    std::vector<std::pair<std::string, FrontPageState>> views;
    for (const InputDevice dev : {InputDevice::KeyboardMouse, InputDevice::Pad}) {
        session.noteInputDevice(dev);
        session.togglePause();
        REQUIRE(session.pauseOpen());
        REQUIRE(session.frontPageOpen());
        views.emplace_back("menu", session.frontPageView());
        for (int i = 0; i < 6; ++i) {
            session.movePauseCursor(1);
        }
        session.choosePause();  // QUIT, half-pressed
        views.emplace_back("menu-quit-armed", session.frontPageView());
        session.closeConversation();  // disarms
        session.openSaveList();
        REQUIRE(session.saveListOpen());
        views.emplace_back("save", session.frontPageView());
        session.chooseVisibleTopic(0);  // slot 1 is full: the question
        views.emplace_back("save-armed", session.frontPageView());
        session.closeConversation();
        session.closeConversation();
        session.openLoadList();
        REQUIRE(session.saveListOpen());
        views.emplace_back("load", session.frontPageView());
        session.stepMany(sim::MoveInput{}, 120);  // play that isn't saved
        session.choosePause();
        views.emplace_back("load-armed", session.frontPageView());
        session.closeConversation();
        session.closeConversation();
        session.closeConversation();
        REQUIRE_FALSE(session.pauseOpen());
    }
    // The title last: it has no BACK (ESC only takes back a half-pressed
    // QUIT), so once it's up it stays up -- which is the point of it.
    for (const InputDevice dev : {InputDevice::KeyboardMouse, InputDevice::Pad}) {
        session.noteInputDevice(dev);
        session.openTitle();
        REQUIRE(session.titleOpen());
        views.emplace_back("title", session.frontPageView());
        session.movePauseCursor(1);
        views.emplace_back("title-moved", session.frontPageView());
        session.closeConversation();
        REQUIRE(session.titleOpen());
    }
    // PHASE 15 (Lane A): epilogue and credits front pages keep the centre clear too.
    for (const InputDevice dev : {InputDevice::KeyboardMouse, InputDevice::Pad}) {
        session.noteInputDevice(dev);
        session.openEpilogue();
        REQUIRE(session.epilogueOpen());
        views.emplace_back("epilogue", session.frontPageView());
        session.openCredits();
        REQUIRE(session.creditsOpen());
        views.emplace_back("credits", session.frontPageView());
    }
    // PHASE 15 (Lane R): Ring of Illusion guise picker keeps the centre clear.
    if (const std::int32_t ringIdx =
            session.tavern().items().indexOf(session.tavern().guises().ringId());
        ringIdx >= 0) {
        (void)session.tavern().grantItem(session.tavern().guises().ringId(), 1);
        (void)session.tavern().wearItem(ringIdx);
        for (const InputDevice dev : {InputDevice::KeyboardMouse, InputDevice::Pad}) {
            session.noteInputDevice(dev);
            session.openGuiseMenu();
            REQUIRE(session.guiseMenuOpen());
            views.emplace_back("guise-menu", session.frontPageView());
        }
    }
    std::filesystem::remove_all(dir);

    for (const auto& [w, h] : {std::pair{640, 360}, std::pair{1280, 720}, std::pair{1920, 1080}}) {
        const CentreRect centre = hudCentreRect(w, h);
        const Rgb ground{0.16F, 0.14F, 0.12F};
        for (const auto& [name, view] : views) {
            Framebuffer clean(w, h);
            clean.clear(ground);
            Framebuffer drawn(w, h);
            drawn.clear(ground);
            FrontPageState settled = view;
            settled.openAmount = 1.0F;
            drawFrontPage(drawn, settled);
            int centreDirty = 0;
            for (int y = centre.y0; y < centre.y1; ++y) {
                for (int x = centre.x0; x < centre.x1; ++x) {
                    const std::size_t off = drawn.index(x, y);
                    if (drawn.pixels()[off] != clean.pixels()[off]) {
                        ++centreDirty;
                    }
                }
            }
            CAPTURE(w);
            CAPTURE(h);
            CAPTURE(name);
            CHECK(centreDirty == 0);
            const FrontPageLayout layout = frontPageLayout(settled, w, h);
            REQUIRE(layout.usable);
            CHECK(layout.rows.size() == settled.rows.size());
            for (const FrontPageRowRect& r : layout.rows) {
                CAPTURE(r.index);
                // Inside the frame, clear of the bottom band's top edge.
                CHECK(r.x >= 0);
                CHECK(r.x + r.w <= w);
                CHECK(r.y > layout.bottomY);
                CHECK(r.y + r.h <= h);
                // Every row reachable by the pointer at its own middle.
                CHECK(frontPageRowAt(settled, w, h, r.x + r.w / 2, r.y + r.h / 2) == r.index);
            }
            for (const FrontPageLine& line : layout.lines) {
                CHECK(line.x >= 0);
                CHECK(line.y >= 0);
                CHECK(line.y + 6 * line.scale <= layout.topHeight);
            }
        }
    }
}

TEST_CASE("the SUBTITLE SIZE row at LARGE seats the street's line clear of the alert or drops it "
          "whole, at every capture size") {
    // LAYOUT PASS (P15+, the round-4 player): the options page grew a text
    // size for the subtitles, and a text size must not break the band at any
    // step. The band's allocator is what promises it; this holds it to that
    // with the large register lit beside a two-line shout.
    HudState lit;
    lit.alert = "KLED TARBECK: THAT IS YOUR ONE. OUT OF THIS HOUSE, OR I PUT YOU OUT.";
    lit.voiceName = "FATHER MAELL";
    lit.voiceLine = "GO WELL. THERE'S A BOWL KEPT BACK FOR YOU TONIGHT.";
    lit.voiceFade = 1.0F;
    const auto drawn = [](int w, int h, const HudState& state) {
        Framebuffer frame(w, h);
        frame.clear(Rgb{0.20F, 0.18F, 0.16F});
        drawHud(frame, state);
        return frame;
    };
    for (const bool large : {false, true}) {
        for (const auto& [w, h] :
             {std::pair{320, 180}, std::pair{640, 360}, std::pair{960, 540}, std::pair{1280, 720},
              std::pair{1600, 900}, std::pair{1920, 1080}, std::pair{2560, 1440}}) {
            INFO("at ", w, "x", h, large ? " LARGE" : " SMALL");
            HudState state = lit;
            state.voiceLarge = large;
            const Framebuffer all = drawn(w, h, state);
            HudState noVoice = state;
            noVoice.voiceFade = 0.0F;
            HudState none = noVoice;
            none.alert = {};
            const FrameDiff voice = frameDiff(all, drawn(w, h, noVoice), w, h);
            const FrameDiff alert = frameDiff(drawn(w, h, noVoice), drawn(w, h, none), w, h);
            REQUIRE(alert.pixels > 0);
            if (voice.pixels == 0) {
                continue;  // dropped whole: allowed, never squeezed
            }
            CHECK(voice.minY >= hudCentreRect(w, h).y1);
            CHECK((voice.maxY < alert.minY || voice.minY > alert.maxY));
        }
    }
}
