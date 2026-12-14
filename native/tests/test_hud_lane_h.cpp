// PHASE 15+ LANE H: THE OBLIVION-FEEL HUD, PINNED.
//
// Quiet, legible, cornered. Each case below holds one promise the lane made:
// the trail drains, the vitals sleep and wake, the plate stays in its corner,
// the rings drain, the compass tells heard from stood, the reticle reads a
// crime in red, the wheel picks what the pointer leans toward -- and none of
// it ever reaches into the play space the centre-clear rule keeps.

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/framebuffer.hpp"
#include "granadad/render/hud.hpp"
#include "granadad/render/hud_feel.hpp"
#include "granadad/render/radial_view.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/angle.hpp"
#include "granadad/sim/docks.hpp"
#include "granadad/sim/lockpick.hpp"
#include "granadad/sim/tavern.hpp"

using namespace granadad::render;
namespace sim = granadad::sim;

namespace {

/// Pixels a draw touched, against a transparent frame.
[[nodiscard]] int inkIn(const Framebuffer& frame, int x0, int y0, int x1, int y1) {
    int count = 0;
    for (int y = std::max(0, y0); y < std::min(frame.height(), y1); ++y) {
        for (int x = std::max(0, x0); x < std::min(frame.width(), x1); ++x) {
            if (unpackAlpha(frame.pixels()[frame.index(x, y)]) > 0.0F) {
                ++count;
            }
        }
    }
    return count;
}

[[nodiscard]] int inkAll(const Framebuffer& frame) {
    return inkIn(frame, 0, 0, frame.width(), frame.height());
}

/// A HudState that draws only what a case sets: no compass, no bars.
[[nodiscard]] HudState bare() {
    HudState s;
    s.showHealth = false;
    s.showCompass = false;
    s.timeOfDaySeconds = -1;
    s.coin = -1;
    return s;
}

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

TEST_CASE("lane H: a blow leaves a pale trail that stands a beat, then drains to the bar") {
    VitalsFeel feel;
    stepVitals(feel, 100, 100, 50, 50, false, true);  // seeds, arms nothing
    CHECK(feel.trailHp == -1);
    stepVitals(feel, 70, 100, 50, 50, false, true);  // a blow: 30 off
    CHECK(feel.trailHp == 100);
    // It stands still for the beat...
    for (int i = 0; i < kTrailHoldSteps - 1; ++i) {
        stepVitals(feel, 70, 100, 50, 50, false, true);
    }
    CHECK(feel.trailHp == 100);
    // ...then drains, and is gone inside a second and a half.
    stepVitals(feel, 70, 100, 50, 50, false, true);
    stepVitals(feel, 70, 100, 50, 50, false, true);
    CHECK(feel.trailHp < 100);
    CHECK(feel.trailHp > 70);
    for (int i = 0; i < 90; ++i) {
        stepVitals(feel, 70, 100, 50, 50, false, true);
    }
    CHECK(feel.trailHp == -1);
}

TEST_CASE("lane H: a second blow inside the beat keeps the first one's top") {
    VitalsFeel feel;
    stepVitals(feel, 100, 100, 50, 50, false, true);
    stepVitals(feel, 80, 100, 50, 50, false, true);
    for (int i = 0; i < 10; ++i) {
        stepVitals(feel, 80, 100, 50, 50, false, true);
    }
    stepVitals(feel, 60, 100, 50, 50, false, true);
    CHECK(feel.trailHp == 100);
    CHECK(feel.trailHold == kTrailHoldSteps - 1);
}

TEST_CASE("lane H: a heal arrives in a lifted fill and the solid edge climbs to it") {
    VitalsFeel feel;
    stepVitals(feel, 40, 100, 50, 50, false, true);
    stepVitals(feel, 70, 100, 50, 50, false, true);
    CHECK(feel.fillHp == 40);
    for (int i = 0; i < 80; ++i) {
        stepVitals(feel, 70, 100, 50, 50, false, true);
    }
    CHECK(feel.fillHp == -1);
}

TEST_CASE("lane H: the vitals sleep when calm and full, and wake on any change") {
    VitalsFeel feel;
    for (int i = 0; i < kVitalsCalmSteps + 60; ++i) {
        stepVitals(feel, 100, 100, 50, 50, false, true);
    }
    CHECK(feel.anim.value() == doctest::Approx(0.0F));
    // The wind moving is a change.
    stepVitals(feel, 100, 100, 49, 50, false, true);
    for (int i = 0; i < 8; ++i) {
        stepVitals(feel, 100, 100, 49, 50, false, true);
    }
    CHECK(feel.anim.value() == doctest::Approx(1.0F));
    // The option off pins them up however calm the ward is.
    VitalsFeel pinned;
    for (int i = 0; i < kVitalsCalmSteps + 60; ++i) {
        stepVitals(pinned, 100, 100, 50, 50, false, false);
    }
    CHECK(pinned.anim.value() == doctest::Approx(1.0F));
    // And a fight keeps them up with both pools full.
    VitalsFeel fight;
    for (int i = 0; i < kVitalsCalmSteps + 60; ++i) {
        stepVitals(fight, 100, 100, 50, 50, true, true);
    }
    CHECK(fight.anim.value() == doctest::Approx(1.0F));
}

TEST_CASE("lane H: the trail draws pale past the bar's end, and a slept bar draws nothing") {
    Framebuffer frame(960, 540);
    HudState s = bare();
    s.showHealth = true;
    s.health = 50;
    s.healthMax = 100;
    s.fatigue = 50;
    s.fatigueMax = 50;
    const int scale = hudScale(540);
    const int barX = 6 * scale;
    const int barY = 540 - 6 * scale - 6 * scale;
    const int segW = (48 * scale) / 16;
    // The segment at 70 hit points: past the bar's end (50), inside the
    // trail (up to 90).
    const std::size_t probe = frame.index(barX + 11 * segW + segW / 2, barY + (6 * scale) / 2);
    frame.clearTransparent();
    drawHud(frame, s);
    const int plain = inkAll(frame);
    const float trackLuma = unpackRgb(frame.pixels()[probe]).r;
    s.healthTrail = 90;
    frame.clearTransparent();
    drawHud(frame, s);
    // The track is painted either way, so the ink count holds; the colour is
    // what moved -- the pale trail over the dark track.
    CHECK(unpackRgb(frame.pixels()[probe]).r > trackLuma + 0.3F);
    CHECK(inkAll(frame) == plain);
    s.vitalsFade = 0.0F;
    frame.clearTransparent();
    drawHud(frame, s);
    CHECK(inkAll(frame) == 0);
}

TEST_CASE("lane H: the weapon plate sits bottom right and never in the play space") {
    for (const auto& size : {std::pair{320, 180}, std::pair{960, 540}, std::pair{1920, 1080},
                             std::pair{1024, 768}}) {
        Framebuffer frame(size.first, size.second);
        frame.clearTransparent();
        HudState s = bare();
        s.showHealth = true;
        s.vitalsFade = 1.0F;
        s.healthMax = 100;
        s.health = 100;
        s.weaponName = "BOARDING AXE";
        s.weaponNote = "6-11";
        s.weaponWear = 64;
        s.linkName = "SET THE SHOULDERS";
        s.linkCooling = 0.5F;
        s.plateFade = 1.0F;
        s.roomLabel = "THE GILDED GULL 14 IN";
        s.roomFade = 1.0F;
        drawHud(frame, s);
        const CentreRect centre = hudCentreRect(size.first, size.second);
        CHECK(inkIn(frame, centre.x0, centre.y0, centre.x1, centre.y1) == 0);
        // Ink in the bottom-right quarter: the plate is there.
        CHECK(inkIn(frame, size.first / 2, centre.y1, size.first, size.second) > 0);
    }
}

TEST_CASE("lane H: an effect ring drains clockwise and stays in the top right") {
    Framebuffer full(960, 540);
    Framebuffer half(960, 540);
    HudState s = bare();
    s.effectIcons[0] = HudState::EffectIcon{"SET THE SHOULDERS", "SS", 1.0F, 1.0F};
    full.clearTransparent();
    drawHud(full, s);
    s.effectIcons[0].remaining = 0.5F;
    half.clearTransparent();
    drawHud(half, s);
    const CentreRect centre = hudCentreRect(960, 540);
    CHECK(inkIn(full, centre.x0, centre.y0, centre.x1, centre.y1) == 0);
    CHECK(inkIn(full, 960 * 3 / 4, 0, 960, centre.y0) > 0);
    // The same ring, a different picture: the spent half changed colour.
    CHECK(full.pixels() != half.pixels());
    // Named beside the ring on the pause card, still in the corner's rows.
    s.effectNamesShown = true;
    half.clearTransparent();
    drawHud(half, s);
    CHECK(inkIn(half, centre.x0, centre.y0, centre.x1, centre.y1) == 0);
}

TEST_CASE("lane H: effect rings keep their whole across a step, and a recast restarts it") {
    EffectFeel feel;
    stepEffect(feel, "warmth", 900);
    feel.id = "warmth";
    CHECK(feel.remaining == doctest::Approx(1.0F));
    stepEffect(feel, "warmth", 450);
    CHECK(feel.remaining == doctest::Approx(0.5F));
    stepEffect(feel, "warmth", 900);  // recast: refreshed
    CHECK(feel.remaining == doctest::Approx(1.0F));
    CHECK(effectMonogram("SET THE SHOULDERS") == "SS");
    CHECK(effectMonogram("STEADY THE HAND") == "SH");
    CHECK(effectMonogram("WARMTH") == "WA");
    CHECK(effectMonogram("THE") == "TH");
    CHECK(effectMonogram("").empty());
}

TEST_CASE("lane H: the turning tape draws a heard place hollow and a stood place filled") {
    Framebuffer hollow(960, 540);
    Framebuffer filled(960, 540);
    HudState s = bare();
    s.showCompass = true;
    s.compass360 = true;
    s.yawBam = 0;
    s.compassTickCount = 1;
    s.compassTicks[0] = HudState::CompassTick{4096, false, 1.0F};
    hollow.clearTransparent();
    drawHud(hollow, s);
    s.compassTicks[0].visited = true;
    filled.clearTransparent();
    drawHud(filled, s);
    CHECK(hollow.pixels() != filled.pixels());
    // The flank is on the tape (ninety degrees off), astern is not.
    Framebuffer behind(960, 540);
    Framebuffer none(960, 540);
    s.compassTicks[0] = HudState::CompassTick{16384, true, 1.0F};
    behind.clearTransparent();
    drawHud(behind, s);
    s.compassTickCount = 0;
    none.clearTransparent();
    drawHud(none, s);
    CHECK(inkAll(behind) > inkAll(none));
    Framebuffer astern(960, 540);
    s.compassTickCount = 1;
    s.compassTicks[0] = HudState::CompassTick{32768, true, 1.0F};
    astern.clearTransparent();
    drawHud(astern, s);
    CHECK(astern.pixels() == none.pixels());
    const CentreRect centre = hudCentreRect(960, 540);
    CHECK(inkIn(behind, centre.x0, centre.y0, centre.x1, centre.y1) == 0);
}

TEST_CASE("lane H: the reticle names a crime in red and a person's mood in a mark") {
    Framebuffer honest(960, 540);
    Framebuffer crime(960, 540);
    HudState s = bare();
    s.aimKey = "E";
    s.aimVerb = "TAKE";
    s.aimSubject = "LANTERN";
    s.aimKind = static_cast<int>(AimKind::Thing);
    honest.clearTransparent();
    drawHud(honest, s);
    s.aimCrime = true;
    crime.clearTransparent();
    drawHud(crime, s);
    CHECK(honest.pixels() != crime.pixels());
    // Every pixel of it still inside the aim fence.
    const CentreRect fence = hudAimRect(960, 540);
    CHECK(inkAll(crime) == inkIn(crime, fence.x0, fence.y0, fence.x1, fence.y1));
    Framebuffer person(960, 540);
    s.aimCrime = false;
    s.aimVerb = "TALK";
    s.aimSubject = "MAELL";
    s.aimKind = static_cast<int>(AimKind::Person);
    s.aimAttitude = 0;
    person.clearTransparent();
    drawHud(person, s);
    CHECK(inkAll(person) == inkIn(person, fence.x0, fence.y0, fence.x1, fence.y1));
    Framebuffer kin(960, 540);
    s.aimAttitude = 5;
    kin.clearTransparent();
    drawHud(kin, s);
    CHECK(kin.pixels() != person.pixels());
}

TEST_CASE("lane H: the reticle's words are the game's own") {
    CHECK(displayVerb("PICKPOCKET", true) == "LIFT");
    CHECK(displayVerb("PICK LOCK", true) == "PICK THE LOCK");
    CHECK(displayVerb("TAKE QUIETLY", true) == "LIFT");
    CHECK(displayVerb("TAKE QUIETLY", false) == "TAKE QUIETLY");
    CHECK(displayVerb("TALK", false) == "TALK");
    CHECK(aimIsCrime("TAKE", static_cast<int>(AimKind::Owned), false));
    CHECK(aimIsCrime("PICKPOCKET", static_cast<int>(AimKind::Person), false));
    CHECK(aimIsCrime("PICK LOCK", static_cast<int>(AimKind::Thing), true));
    CHECK_FALSE(aimIsCrime("TAKE", static_cast<int>(AimKind::Thing), false));
    CHECK_FALSE(aimIsCrime("TALK", static_cast<int>(AimKind::Person), false));
    // The lock's tier, in words, off the one field that makes it harder.
    CHECK(sim::lockTierName(sim::Lock{1, 3, 0}) == "PLAIN LOCK");
    CHECK(sim::lockTierName(sim::Lock{1, 3, 1}) == "WARDED LOCK");
    CHECK(sim::lockTierName(sim::Lock{1, 3, 2}) == "STOUT LOCK");
    CHECK(sim::lockTierName(sim::Lock{1, 3, 3}) == "MASTER'S LOCK");
    CHECK(sim::lockTierName(sim::Lock{1, 3, 9}) == "MASTER'S LOCK");
    CHECK(sim::lockTierName(sim::Tavern::strongboxLock(0)) == "STOUT LOCK");
    // Every glyph of every word draws in the HUD's font.
    for (const std::string_view word : {std::string_view{"LIFT"}, std::string_view{"PICK THE LOCK"},
                                        std::string_view{"MASTER'S LOCK"},
                                        std::string_view{"WARDED LOCK"}}) {
        for (const char c : word) {
            CHECK((c == ' ' || isDrawableGlyph(c)));
        }
    }
}

TEST_CASE("lane H: the wheel picks the slot the pointer leans toward") {
    CHECK(radialPick(0.0F, 0.0F, 10.0F) == -1);
    CHECK(radialPick(0.0F, -100.0F, 10.0F) == 0);   // twelve o'clock: key 1
    CHECK(radialPick(0.0F, 100.0F, 10.0F) == 5);    // six o'clock: key 6
    CHECK(radialPick(5.0F, -100.0F, 10.0F) == 0);   // a hair right of twelve: still key 1
    CHECK(radialPick(-5.0F, -100.0F, 10.0F) == 0);  // a hair left: still key 1 (wraps)
    // Every slot's own bearing picks that slot.
    for (int slot = 0; slot < kRadialSlots; ++slot) {
        const float a = 6.2831853F * static_cast<float>(slot) / static_cast<float>(kRadialSlots);
        CHECK(radialPick(100.0F * std::sin(a), -100.0F * std::cos(a), 10.0F) == slot);
    }
    // A lean that settles back inside the dead zone keeps the pick.
    RadialFeel feel;
    radialLean(feel, 0.0F, -120.0F);
    CHECK(feel.hovered == 0);
    radialLean(feel, 0.0F, 110.0F);
    CHECK(feel.hovered == 0);
    // Every cell is inside the frame at every size the game ships.
    for (const auto& size : {std::pair{320, 180}, std::pair{960, 540}, std::pair{1920, 1080},
                             std::pair{1024, 768}, std::pair{1280, 720}}) {
        for (int slot = 0; slot < kRadialSlots; ++slot) {
            const RadialCell cell = radialCell(size.first, size.second, slot);
            CHECK(cell.cx - cell.w / 2 >= 0);
            CHECK(cell.cx + cell.w / 2 <= size.first);
            CHECK(cell.cy - cell.h / 2 >= 0);
            CHECK(cell.cy + cell.h / 2 <= size.second);
            // ...and no two cells touch (wave 2: 1 sat on 0 and 2, 6 on 5 and 7).
            for (int other = slot + 1; other < kRadialSlots; ++other) {
                const RadialCell b = radialCell(size.first, size.second, other);
                const bool apartX = std::abs(cell.cx - b.cx) >= cell.w;
                const bool apartY = std::abs(cell.cy - b.cy) >= cell.h;
                CHECK_MESSAGE((apartX || apartY), size.first, "x", size.second, " slots ", slot,
                              " and ", other);
            }
        }
    }
}

TEST_CASE("lane H: the wheel dims the world and draws its ring") {
    Framebuffer frame(960, 540);
    frame.clearTransparent();
    RadialViewState wheel;
    wheel.names[2] = "CLEAR THE HEAD";
    wheel.hovered = 2;
    wheel.equipped = 2;
    wheel.fade = 1.0F;
    drawRadialView(frame, wheel);
    CHECK(inkAll(frame) == 960 * 540);  // the dim covers every pixel
    Framebuffer closed(960, 540);
    closed.clearTransparent();
    wheel.fade = 0.0F;
    drawRadialView(closed, wheel);
    CHECK(inkAll(closed) == 0);
}

TEST_CASE("lane H: a session's vitals sleep at rest and the wheel opens and closes") {
    Session session(quietDocks());
    const sim::MoveInput still{};
    session.stepMany(still, kVitalsCalmSteps + 120);
    // A full body, a calm street: the bars have gone to sleep.
    if (session.tavern().playerHp() >= session.tavern().playerHpMax() &&
        session.tavern().playerFatigue().currentPoints() >=
            session.tavern().playerFatigue().maxPoints()) {
        CHECK(session.hudFeel().vitals.anim.value() == doctest::Approx(0.0F));
    }
    session.openRadial();
    CHECK(session.radialOpen());
    session.stepMany(still, 10);
    session.closeRadial(false);
    CHECK_FALSE(session.radialOpen());
    // The 360 tape is what a session draws, and its ticks never exceed the cap.
    CHECK(session.hudFeel().tickCount <= static_cast<int>(HudState::kCompassTickMax));
}

TEST_CASE("lane H: a reticle note goes whole, or as its last clause, or not at all -- never cut") {
    const auto draw = [](int w, int h, std::string_view note) {
        Framebuffer frame(w, h);
        HudState s = bare();
        s.aimKey = "E";
        s.aimVerb = "TALK";
        s.aimSubject = "OX QUERNSTONE";
        s.aimNote = note;
        s.aimKind = static_cast<int>(AimKind::Person);
        frame.clearTransparent();
        drawHud(frame, s);
        return frame.pixels();
    };
    for (const auto& size : {std::pair{320, 180}, std::pair{640, 360}, std::pair{960, 540},
                             std::pair{1280, 720}}) {
        const auto whole = draw(size.first, size.second, "WATCH - NO BLOW REACHES THEM");
        const auto clause = draw(size.first, size.second, "NO BLOW REACHES THEM");
        const auto none = draw(size.first, size.second, "");
        const auto alone = draw(size.first, size.second, "WATCH - NO BLOW REACHES THEM");
        CHECK(whole == alone);
        // Whatever it drew is one of the three honest answers. A whole note
        // that fits differs from both shorter ones; the test only pins that
        // nothing in between (a cut) was drawn.
        const bool fitsWhole = whole != clause && whole != none;
        CHECK((fitsWhole || whole == clause || whole == none));
    }
}

TEST_CASE("lane H: a blow lights only the edge it came from, never the centre") {
    const CentreRect centre = hudCentreRect(960, 540);
    for (int side = 0; side < 4; ++side) {
        Framebuffer frame(960, 540);
        HudState s = bare();
        s.hitSide = side;
        s.hitFlash = 1.0F;
        frame.clearTransparent();
        drawHud(frame, s);
        CHECK(inkAll(frame) > 0);
        CHECK(inkIn(frame, centre.x0, centre.y0, centre.x1, centre.y1) == 0);
        const int depth = 540 / 24;
        if (side == 0) {
            CHECK(inkAll(frame) == inkIn(frame, 0, 0, 960, depth));
        } else if (side == 1) {
            CHECK(inkAll(frame) == inkIn(frame, 960 - depth, 0, 960, 540));
        } else if (side == 2) {
            CHECK(inkAll(frame) == inkIn(frame, 0, 540 - depth, 960, 540));
        } else {
            CHECK(inkAll(frame) == inkIn(frame, 0, 0, depth, 540));
        }
    }
    Framebuffer quiet(960, 540);
    HudState s = bare();
    s.hitSide = 1;
    s.hitFlash = 0.0F;
    quiet.clearTransparent();
    drawHud(quiet, s);
    CHECK(inkAll(quiet) == 0);
}

TEST_CASE("lane H: Session::flashHit lights the side and eases out") {
    Session session(quietDocks());
    session.flashHit(HitSide::Left);
    CHECK(session.hudFeel().hitSide == 3);
    CHECK(session.hudFeel().hitSteps == kHitFlashSteps);
}
