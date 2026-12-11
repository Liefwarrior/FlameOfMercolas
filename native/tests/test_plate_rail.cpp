// AUDIT ROUND 5 (A15): NO WORDS ON THE RAIL.
//
// At 1280x720 the street's spoken line filled its plate edge to edge -- the
// rail at y=618-619 and 644-645, the glyphs at 620-643 -- and every letter's
// drop shadow broke the bottom rail. The frame's own text audit said
// overlap=0 cut=0, because a rail is not a run and nothing looked. The
// TextProbe records every plate now (TextProbe::borderHits), and these hold
// every plated row in the HUD to a pixel of air inside its rail, ink AND
// shadow, at the capture sizes and both text sizes.

#include <doctest/doctest.h>

#include <array>
#include <string>
#include <utility>

#include "granadad/render/framebuffer.hpp"
#include "granadad/render/hud.hpp"
#include "granadad/render/panel.hpp"

using namespace granadad::render;

namespace {

struct Shot {
    int plates = 0;
    int runs = 0;
    int hits = 0;
    std::string first;
};

[[nodiscard]] Shot audit(int w, int h, const HudState& state) {
    Framebuffer frame(w, h);
    frame.clear(Rgb{0.20F, 0.18F, 0.16F});
    TextProbe probe;
    setTextProbe(&probe);
    drawHud(frame, state);
    setTextProbe(nullptr);
    Shot out;
    out.plates = static_cast<int>(probe.plates.size());
    out.runs = static_cast<int>(probe.runs.size());
    out.hits = probe.borderHits(&out.first);
    return out;
}

/// The voice row alone, at the register the Parlour's Thin Fellow used.
[[nodiscard]] HudState voiceOnly() {
    HudState s;
    s.voiceName = "THE THIN FELLOW";
    s.voiceLine = "GABRI KEEPS THE BOOK. I KEEP THE DOOR.";
    s.voiceFade = 1.0F;
    return s;
}

/// Every plated row the band has, lit at once: the shout, the strip, the
/// voice (two lines), the skill toast, the case plate and the lesson plate.
[[nodiscard]] HudState everyPlate() {
    HudState s;
    s.alert = "KLED TARBECK: THAT IS YOUR ONE. OUT OF THIS HOUSE, OR I PUT YOU OUT.";
    s.voiceName = "FATHER MAELL";
    s.voiceLine = "GO WELL. THERE'S A BOWL KEPT BACK FOR YOU TONIGHT, AND A BED IF THE RAIN "
                  "HOLDS ON PAST THE SEVENTH BELL.";
    s.voiceFade = 1.0F;
    s.quickSlots = {"", "", "CLEAR THE HEAD", "", "STING", "", "", "", "", ""};
    s.quickSelected = 4;
    s.quickEquipped = 2;
    s.quickBarFade = 1.0F;
    s.wheelHint = "WHEEL - STEP";
    s.wheelHintFade = 1.0F;
    s.skillToast = "CRACKSMANSHIP RISES TO 12";
    s.skillToastFade = 1.0F;
    s.casePlate = "A LEAD OPENS: THE GULL'S CELLAR";
    s.casePlateFade = 1.0F;
    s.duel.teachHead = "GUARD";
    s.duel.teachBody = "HE'S DRAWN BACK. HOLD RMB. TAKE IT ON YOURS.";
    s.duel.teachFade = 1.0F;
    return s;
}

constexpr std::array<std::pair<int, int>, 3> kAudited{
    {{1280, 720}, {1600, 900}, {1920, 1080}}};

constexpr std::array<std::pair<int, int>, 7> kEvery{{{320, 180},
                                                     {640, 360},
                                                     {960, 540},
                                                     {1280, 720},
                                                     {1600, 900},
                                                     {1920, 1080},
                                                     {2560, 1440}}};

}  // namespace

TEST_CASE("the probe sees words on a rail: the round-5 720p plate, as it was drawn, is caught") {
    // The auditor's frame, by its numbers: a plate whose rail is two pixels
    // and whose 4x-scale glyphs start on the pixel under the top rail.
    Framebuffer frame(1280, 720);
    TextProbe probe;
    setTextProbe(&probe);
    drawTextPlate(frame, 100, 618, 400, 646, 2, 1.0F);
    (void)drawText(frame, 110, 620, "THE THIN FELLOW:", Rgb{0.8F, 0.6F, 0.3F}, 1.0F, 4);
    setTextProbe(nullptr);
    std::string first;
    CHECK(probe.borderHits(&first) == 1);
    INFO(first);
    CHECK(first.find("THE THIN FELLOW") != std::string::npos);

    // The same words with a pixel of air inside both rails, ink and shadow:
    // clear.
    TextProbe clear;
    setTextProbe(&clear);
    drawTextPlate(frame, 100, 617, 500, 652, 2, 1.0F);
    (void)drawText(frame, 110, 620, "THE THIN FELLOW:", Rgb{0.8F, 0.6F, 0.3F}, 1.0F, 4);
    setTextProbe(nullptr);
    CHECK(clear.borderHits() == 0);

    // A run drawn BEFORE the plate is under it, not on it -- not this check.
    TextProbe under;
    setTextProbe(&under);
    (void)drawText(frame, 110, 620, "UNDER", Rgb{0.8F, 0.6F, 0.3F}, 1.0F, 4);
    drawTextPlate(frame, 100, 618, 400, 646, 2, 1.0F);
    setTextProbe(nullptr);
    CHECK(under.borderHits() == 0);
}

TEST_CASE("the street's line sits inside its plate with air, ink and shadow, at 720p, 900p and "
          "1080p, SUBTITLE SIZE and TEXT SIZE both ways") {
    for (const int textStep : {0, 1}) {
        setPanelTextStep(textStep);
        for (const bool large : {false, true}) {
            for (const auto& [w, h] : kAudited) {
                // Alone, and under a two-line shout and the strip -- the band
                // crowded enough that the row's padded take is refused and it
                // falls back to the thin pad (the 720p Parlour frame).
                HudState alone = voiceOnly();
                alone.voiceLarge = large;
                HudState crowded = everyPlate();
                crowded.voiceName = "THE THIN FELLOW";
                crowded.voiceLine = "GABRI KEEPS THE BOOK. I KEEP THE DOOR.";
                crowded.voiceLarge = large;
                for (const HudState& state : {alone, crowded}) {
                    const Shot shot = audit(w, h, state);
                    INFO(w, "x", h, large ? " SUBTITLE LARGE" : " SUBTITLE SMALL",
                         textStep != 0 ? " TEXT LARGE" : " TEXT NORMAL", " -- ", shot.first);
                    CHECK(shot.plates >= 1);
                    CHECK(shot.hits == 0);
                }
            }
        }
    }
    setPanelTextStep(0);
}

TEST_CASE("every plated row in the band keeps its words off its own rail, at every capture size") {
    for (const bool large : {false, true}) {
        for (const auto& [w, h] : kEvery) {
            HudState state = everyPlate();
            state.voiceLarge = large;
            const Shot shot = audit(w, h, state);
            INFO(w, "x", h, large ? " LARGE" : " SMALL", " -- ", shot.first);
            CHECK(shot.plates >= 2);
            CHECK(shot.hits == 0);
            // And each plated row on its own, so one row's refusal can't hide
            // another's defect.
            HudState toast;
            toast.skillToast = state.skillToast;
            toast.skillToastFade = 1.0F;
            HudState place;
            place.placePlate = "THE GILDED GULL - ROOMS";
            place.placePlateFade = 1.0F;
            HudState lesson;
            lesson.duel = state.duel;
            HudState shout;
            shout.alert = state.alert;
            for (const HudState& one : {toast, place, lesson, shout}) {
                const Shot single = audit(w, h, one);
                INFO(single.first);
                CHECK(single.hits == 0);
            }
        }
    }
}

// AUDIT ROUND 5, FOLLOW-UP: THE LESSON SITS UNDER THE COMPASS. Under the
// reticle it covered the Thin Fellow's torso at 720p while telling you to
// read him. Now it's at the top: wholly above the centre (the foe and your
// hands below it are clear), and nothing else drawn -- the compass, the case
// or place plate at either end of its rise, the reticle's name and prompt --
// shares a pixel with it.
TEST_CASE("the duel lesson sits under the compass, clear of the foe, the reticle label and the "
          "case plate") {
    constexpr std::array<std::pair<int, int>, 4> kSizes{
        {{1280, 720}, {1600, 900}, {1920, 1080}, {2560, 1440}}};
    for (const bool large : {false, true}) {
        for (const auto& [w, h] : kSizes) {
            for (const float drift : {-1.0F, 0.0F, 1.0F}) {
                for (const bool place : {false, true}) {
                    HudState s;
                    s.voiceLarge = large;
                    s.aimKey = "E";
                    s.aimVerb = "OPEN THE EMBER";
                    s.aimSubject = "THE THIN FELLOW";
                    s.aimNote = "WEAR HIM DOWN FIRST";
                    if (place) {
                        s.placePlate = "THE GILDED GULL - THE PARLOUR";
                        s.placePlateFade = 1.0F;
                        s.placePlateDrift = drift;
                    } else {
                        s.casePlate = "A LEAD OPENS: THE GULL'S CELLAR";
                        s.casePlateFade = 1.0F;
                        s.casePlateDrift = drift;
                    }
                    s.duel.teachHead = "GUARD";
                    s.duel.teachBody = "HE'S DRAWN BACK. HOLD RMB. TAKE IT ON YOURS.";
                    s.duel.teachFade = 1.0F;

                    Framebuffer frame(w, h);
                    frame.clear(Rgb{0.20F, 0.18F, 0.16F});
                    TextProbe probe;
                    setTextProbe(&probe);
                    drawHud(frame, s);
                    setTextProbe(nullptr);
                    INFO(w, "x", h, large ? " LARGE" : " SMALL", place ? " place" : " case",
                         " drift ", drift);

                    const TextProbe::Plate* lesson = nullptr;
                    for (const TextProbe::Plate& p : probe.plates) {
                        if (p.firstRun < probe.runs.size() &&
                            probe.runs[p.firstRun].text == "GUARD") {
                            lesson = &p;
                        }
                    }
                    REQUIRE(lesson != nullptr);
                    // Above the centre with the ring's reach and a margin to
                    // spare: his head and shoulders are below this line.
                    CHECK(lesson->y1 < h / 2 - h / 10);
                    // Under the compass, not on it: the ribbon's runs and
                    // the plates are held off it below.
                    CHECK(lesson->y0 > 0);

                    bool sawLabel = false;
                    bool sawAnnounce = false;
                    for (std::size_t i = 0; i < probe.runs.size(); ++i) {
                        const TextProbe::Run& r = probe.runs[i];
                        if (r.text == "THE THIN FELLOW") {
                            sawLabel = true;
                        }
                        if (r.text.find("GULL") != std::string::npos) {
                            sawAnnounce = true;
                        }
                        const bool own = i >= lesson->firstRun &&
                                         (r.text == s.duel.teachHead ||
                                          s.duel.teachBody.find(r.text) != std::string_view::npos);
                        if (own) {
                            continue;
                        }
                        const bool meets = r.x0 < lesson->x1 && r.x1 + r.shadow > lesson->x0 &&
                                           r.y0 < lesson->y1 && r.y1 + r.shadow > lesson->y0;
                        INFO("run '", r.text, "' at y ", r.y0, "-", r.y1, " against the lesson ",
                             lesson->y0, "-", lesson->y1);
                        CHECK_FALSE(meets);
                    }
                    for (const TextProbe::Plate& p : probe.plates) {
                        if (&p == lesson) {
                            continue;
                        }
                        const bool meets = p.x0 < lesson->x1 && p.x1 > lesson->x0 &&
                                           p.y0 < lesson->y1 && p.y1 > lesson->y0;
                        INFO("plate at y ", p.y0, "-", p.y1, " against the lesson ", lesson->y0,
                             "-", lesson->y1);
                        CHECK_FALSE(meets);
                    }
                    CHECK(sawLabel);
                    CHECK(sawAnnounce);
                    CHECK(probe.borderHits() == 0);
                    CHECK(probe.overlaps() == 0);
                }
            }
        }
    }
}
