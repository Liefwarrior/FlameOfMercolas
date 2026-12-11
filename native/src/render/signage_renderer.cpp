#include "granadad/render/signage_renderer.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include "granadad/render/hud.hpp"
#include "granadad/render/vertical.hpp"
#include "granadad/sim/docks_signs.hpp"

namespace granadad::render {

namespace {

/// Above the floor of the level the sign's building stands on. ABSOLUTE tile
/// heights, the same convention every other billboard in this renderer uses
/// (the lamp bracket and tavern flame heights were the precedent) -- a
/// storey is kBandHeight (3) tiles now, and a sign nailed above a doorway
/// does not get taller when the ceiling does.
///
///   2.35  a door sign / shop sign, mounted over the lintel
///   2.05  a street post, lower -- it reads from further along the road, not
///         from standing under it
constexpr float kDoorSignHeight = 2.35F;
constexpr float kWaySignHeight = 2.05F;

/// LAYOUT PASS (P15+): A STREET NAME NEVER FLOATS IN THE SKY. A way sign
/// stands on a post with nothing behind it, so a label hung over the eye
/// line has open sky for a backdrop -- the round-4 director's THE LONG
/// PIERS over the harbour. It is held this far under the eye instead, which
/// puts it below the horizon: on the street, the quay or the water it names.
constexpr float kWayUnderEye = 0.45F;

/// LAYOUT PASS: at most this many names on the screen at once. A doorway
/// with three plates stacked in it is clutter, not information.
constexpr std::size_t kMostLabels = 3;

/// How much slack a projected label's screen box is allowed to overlap
/// another already-drawn one before it is skipped. A few pixels, not zero --
/// two labels whose boxes brush by a pixel of drop-shadow are not actually
/// unreadable, and demanding zero overlap would drop legible signs for no
/// reason on a crowded block like the Tarwalk quay apron.
constexpr int kOverlapSlackPx = 2;

/// The font's advance in units (hud.cpp's kGlyphAdvance), for the air kept
/// between two plates.
constexpr int kGlyphAdvancePx = 5;

struct ScreenRect {
    int x0, y0, x1, y1;
};

[[nodiscard]] bool overlaps(const ScreenRect& a, const ScreenRect& b) noexcept {
    return a.x0 < b.x1 + kOverlapSlackPx && b.x0 < a.x1 + kOverlapSlackPx &&
           a.y0 < b.y1 + kOverlapSlackPx && b.y0 < a.y1 + kOverlapSlackPx;
}

struct Candidate {
    std::string_view text;
    float worldX, worldY, worldZ;
    float distance;
    bool door;
};

[[nodiscard]] bool insideFootprint(const sim::docks::Sign& sign, int tileX, int tileY) noexcept {
    return tileX >= sign.x0 && tileX <= sign.x1 && tileY >= sign.y0 && tileY <= sign.y1;
}

}  // namespace

void drawSignage(Framebuffer& target, const Camera& camera, const SignageSettings& settings) {
    const int width = target.width();
    const int height = target.height();
    const Projection projection = projectionFor(camera, width, height);
    const float focal = projection.focal;
    const float horizon = projection.horizon;
    const float halfWidth = static_cast<float>(width) * 0.5F;

    const float forwardX = std::sin(camera.yaw);
    const float forwardY = -std::cos(camera.yaw);
    const float rightX = std::cos(camera.yaw);
    const float rightY = std::sin(camera.yaw);

    // --- gather every sign that is in range and facing the camera --------
    //
    // LAYOUT PASS (P15+): ONE LABEL SYSTEM, and these are its rules.
    //   * Indoors names nothing. Standing in a building's footprint, the
    //     street outside is not what you are reading -- the round-4 frames had
    //     three plates stacked in the Gull's door, the Gull's own among them.
    //   * You are not told where you stand. A street whose footprint holds the
    //     eye is the compass ribbon's to name, not a plate's.
    //   * One per place, the nearest: the Tarwalk has eight posts and drew two
    //     of them at once, the far one a ghost.
    //   * Doors before ways, then nearest first; at most kMostLabels; boxes
    //     keep a row of air between them, and are held on the screen.
    if (settings.underground) {
        return;  // the table is the street's; see SignageSettings::underground
    }
    const int eyeTileX = static_cast<int>(std::floor(camera.x));
    const int eyeTileY = static_cast<int>(std::floor(camera.y));
    for (const sim::docks::Sign& sign : sim::docks::kSigns) {
        if (sign.kind == sim::docks::SignKind::Door && insideFootprint(sign, eyeTileX, eyeTileY)) {
            return;  // indoors: no street names through the walls or the door
        }
    }
    std::vector<Candidate> candidates;
    candidates.reserve(sim::docks::kSignCount);
    for (const sim::docks::Sign& sign : sim::docks::kSigns) {
        const float relX = sign.anchorX - camera.x;
        const float relY = sign.anchorY - camera.y;
        const float distance = relX * forwardX + relY * forwardY;
        if (distance < settings.minDistance || distance > settings.maxDistance) {
            continue;  // behind the eye, or too far to read
        }
        const bool door = sign.kind == sim::docks::SignKind::Door;
        if (!door && insideFootprint(sign, eyeTileX, eyeTileY)) {
            continue;  // you are on it; the compass says so
        }
        const sim::docks::ResolvedSignLabel resolved = sim::docks::resolveSignLabel(sign);
        float worldZ = bandSurface(sign.band) + (door ? kDoorSignHeight : kWaySignHeight);
        if (!door) {
            worldZ = std::min(worldZ, camera.z - kWayUnderEye);
        }
        candidates.push_back(
            Candidate{resolved.text, sign.anchorX, sign.anchorY, worldZ, distance, door});
    }

    // Doors before ways, then nearest first: when two labels would collide on
    // screen the building's own name, then the nearer, gets the pixels.
    std::sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b) {
        if (a.door != b.door) {
            return a.door;
        }
        return a.distance < b.distance;
    });
    // One per place: the first of each name in that order.
    {
        std::vector<Candidate> unique;
        unique.reserve(candidates.size());
        for (const Candidate& c : candidates) {
            bool seen = false;
            for (const Candidate& kept : unique) {
                seen = seen || kept.text == c.text;
            }
            if (!seen) {
                unique.push_back(c);
            }
        }
        candidates.swap(unique);
    }

    const int scale = std::max(1, hudMinorScale(width, height));
    const int glyphH = 6 * scale;

    std::vector<ScreenRect> drawn;
    drawn.reserve(candidates.size() + 2);
    // THE INTERFACE GOES IN FIRST, as just another box already on the screen.
    // Everything below it is the rule this file already had; it simply could
    // not see the HUD before. See SignageSettings::exclusion.
    if (settings.exclusion.x1 > settings.exclusion.x0 &&
        settings.exclusion.y1 > settings.exclusion.y0) {
        drawn.push_back(ScreenRect{settings.exclusion.x0, settings.exclusion.y0,
                                   settings.exclusion.x1, settings.exclusion.y1});
    }
    if (settings.topExclusion.x1 > settings.topExclusion.x0 &&
        settings.topExclusion.y1 > settings.topExclusion.y0) {
        drawn.push_back(ScreenRect{settings.topExclusion.x0, settings.topExclusion.y0,
                                   settings.topExclusion.x1, settings.topExclusion.y1});
    }

    std::size_t labelsDrawn = 0;
    for (const Candidate& candidate : candidates) {
        // ALREADY SAID, ONCE, BETTER. See SignageSettings::namedByPrompt.
        if (!settings.namedByPrompt.empty() && candidate.text == settings.namedByPrompt) {
            continue;
        }
        const float relX = candidate.worldX - camera.x;
        const float relY = candidate.worldY - camera.y;
        const float lateral = relX * rightX + relY * rightY;
        const float centreX = halfWidth + lateral * focal / candidate.distance;
        const float centreY =
            horizon - (candidate.worldZ - camera.z) * focal / candidate.distance;

        // ---- occlusion: a line of sight to the wall it is nailed to -----
        //
        // Asked at the label's own anchor, on the frame it projects to.
        const int sampleX = static_cast<int>(std::lround(centreX));
        const int sampleY = static_cast<int>(std::lround(centreY));
        if (!target.contains(sampleX, sampleY)) {
            continue;  // projects off the edge of the frame entirely
        }
        if (settings.sightClear &&
            !settings.sightClear(candidate.worldX, candidate.worldY, settings.eyeBand)) {
            continue;  // the wall is behind another wall
        }

        // ---- fade out over the last stretch before maxDistance ----------
        // A short stretch: a plate at half strength mid-street read as a
        // ghost (the round-4 TARWALK), so a name is either there or going.
        const float fadeStart = std::max(settings.minDistance, settings.maxDistance - settings.fadeSpan);
        const float alpha =
            candidate.distance <= fadeStart
                ? 1.0F
                : std::clamp(1.0F - (candidate.distance - fadeStart) / settings.fadeSpan, 0.0F, 1.0F);
        const float shown = alpha * std::clamp(settings.fade, 0.0F, 1.0F);
        if (shown <= 0.02F) {
            continue;
        }

        // ---- held on the screen, then kept clear of everything placed -----
        const int textW = textWidth(candidate.text, scale);
        const int margin = 3 * scale + 1;
        int bx0 = static_cast<int>(std::lround(centreX)) - textW / 2;
        int by0 = static_cast<int>(std::lround(centreY)) - glyphH / 2;
        bx0 = std::clamp(bx0, margin, std::max(margin, width - margin - textW));
        by0 = std::clamp(by0, margin, std::max(margin, height - margin - glyphH));
        const ScreenRect box{bx0, by0, bx0 + textW, by0 + glyphH};
        // A ROW OF AIR, NOT TWO PIXELS: two plates a hair apart read as one
        // stacked sign. Every placed box is kept a glyph row and two glyphs
        // away from the next.
        const ScreenRect roomy{box.x0 - 2 * kGlyphAdvancePx * scale, box.y0 - glyphH,
                               box.x1 + 2 * kGlyphAdvancePx * scale, box.y1 + glyphH};
        bool collides = false;
        for (const ScreenRect& already : drawn) {
            if (overlaps(roomy, already)) {
                collides = true;
                break;
            }
        }
        if (collides) {
            continue;
        }
        if (labelsDrawn >= kMostLabels) {
            break;
        }

        // HARDENING PASS. A SIGN'S BARE TEXT AGAINST ITS OWN BUILDING IS
        // EXACTLY THE S8 "NES POP-UP" PROBLEM, THE WORLD-SPACE HALF OF IT.
        // A real capture confirmed "THE BILGE" nearly unreadable painted
        // straight over a similarly-toned wall behind it, with nothing but
        // the engine's generic 1px drop shadow between the two. Backed now
        // by the identical plate the alert row uses -- see drawTextPlate's
        // own header on where its exact black/bone constants come from --
        // but kept DELIBERATELY LIGHTWEIGHT: a 1-pixel border and a hair of
        // padding, not the full pop-up's 8px+ margins, because a busy block
        // can have several of these on screen at once and they already fade
        // by distance (`alpha`, reused here so the plate recedes with the
        // text it backs rather than staying opaque after the words have
        // faded out).
        // WAVE 2: A UNIT OF BLACK BETWEEN THE RAIL AND THE LETTERS. With the
        // rail a pixel off the glyph box, the capitals' top strokes (the
        // font fills the cell's top row) and the shadow row ran into the
        // bone rail and a sign read as noise at 720p and 1080p alike.
        const int air = scale + 1;
        drawTextPlate(target, box.x0 - air, box.y0 - air, box.x1 + air, box.y1 + air, 1, shown);
        constexpr Rgb kSignInk{0.93F, 0.87F, 0.68F};  // warm parchment, reads on stone and sky alike
        drawText(target, box.x0, box.y0, candidate.text, kSignInk, shown, scale);
        drawn.push_back(box);
        ++labelsDrawn;
    }
}

}  // namespace granadad::render
