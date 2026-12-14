#include "granadad/render/duel_feel.hpp"

#include <algorithm>
#include <cmath>

#include "granadad/render/framebuffer.hpp"
#include "granadad/render/hud.hpp"

namespace granadad::render {

namespace {

const Rgb kGuardRed{0.86F, 0.16F, 0.10F};
const Rgb kOpenGold{0.98F, 0.78F, 0.26F};
const Rgb kClashWhite{1.0F, 0.97F, 0.88F};
const Rgb kRatAmber{0.95F, 0.62F, 0.12F};
const Rgb kInk{0.93F, 0.89F, 0.78F};
const Rgb kRingShadow{0.0F, 0.0F, 0.0F};

/// A ring of square dots round the reticle, the font's own pixel grain.
void drawRing(Framebuffer& target, int cx, int cy, int radius, int dot, const Rgb& colour,
              float alpha) {
    constexpr int kDots = 32;
    for (int i = 0; i < kDots; ++i) {
        const double a = 6.283185307179586 * static_cast<double>(i) / kDots;
        const int x = cx + static_cast<int>(std::lround(std::cos(a) * radius)) - dot / 2;
        const int y = cy + static_cast<int>(std::lround(std::sin(a) * radius)) - dot / 2;
        target.fillRect(x + 1, y + 1, dot, dot, kRingShadow, alpha * 0.6F);
        target.fillRect(x, y, dot, dot, colour, alpha);
    }
}

void drawWarnEdge(Framebuffer& target, int side, float fade) {
    const int w = target.width();
    const int h = target.height();
    const int depth = std::max(4, std::min(w, h) / 20);
    constexpr int kBands = 8;
    for (int i = 0; i < kBands; ++i) {
        const int a = depth * i / kBands;
        const int b = depth * (i + 1) / kBands;
        const float alpha =
            0.6F * fade * (1.0F - static_cast<float>(i) / static_cast<float>(kBands));
        switch (side) {
            case 0:  // under the frame: the bottom edge
                target.fillRect(0, h - b, w, b - a, kRatAmber, alpha);
                break;
            case 1:
                target.fillRect(w - b, 0, b - a, h, kRatAmber, alpha);
                break;
            case 3:
                target.fillRect(a, 0, b - a, h, kRatAmber, alpha);
                break;
            default:  // behind: the bottom and both lower flanks
                target.fillRect(0, h - b, w, b - a, kRatAmber, alpha);
                target.fillRect(a, h / 2, b - a, h / 2, kRatAmber, alpha);
                target.fillRect(w - b, h / 2, b - a, h / 2, kRatAmber, alpha);
                break;
        }
    }
}

}  // namespace

void drawDuelCue(Framebuffer& target, const DuelCue& cue) {
    const int w = target.width();
    const int h = target.height();
    const int unit = hudScale(h);
    if (cue.warnSide >= 0 && cue.warnFade > 0.0F) {
        drawWarnEdge(target, cue.warnSide, std::clamp(cue.warnFade, 0.0F, 1.0F));
    }
    if (cue.ring != 0 || cue.clash > 0.0F) {
        const int cx = w / 2;
        const int cy = h / 2;
        const int dot = std::max(1, unit);
        const int radius = 9 * dot;
        const float pulse = std::clamp(cue.ringPulse, 0.0F, 1.0F);
        if (cue.ring == 1) {
            drawRing(target, cx, cy, radius, dot, kGuardRed, 0.55F + 0.4F * pulse);
        } else if (cue.ring == 2) {
            drawRing(target, cx, cy, radius, dot, kOpenGold, 0.65F + 0.35F * pulse);
        }
        if (cue.clash > 0.0F) {
            const float c = std::clamp(cue.clash, 0.0F, 1.0F);
            drawRing(target, cx, cy, radius + static_cast<int>((1.0F - c) * 4.0F) * dot, dot,
                     kClashWhite, 0.9F * c);
        }
    }
    const float fade = std::clamp(cue.teachFade, 0.0F, 1.0F);
    if (fade > 0.0F && !cue.teachHead.empty()) {
        const int scale = std::max(1, unit);
        const int headW = textWidth(cue.teachHead, scale * 2);
        const int bodyW = cue.teachBody.empty() ? 0 : textWidth(cue.teachBody, scale);
        const int innerW = std::max(headW, bodyW);
        const int pad = 4 * scale;
        const int rowHead = 7 * scale * 2;
        const int rowBody = cue.teachBody.empty() ? 0 : 7 * scale + 2 * scale;
        const int plateW = std::min(w - 4 * scale, innerW + 2 * pad);
        const int plateH = rowHead + rowBody + 2 * pad;
        const int x0 = (w - plateW) / 2;
        // AUDIT ROUND 5: AT THE TOP, UNDER THE COMPASS. Under the reticle
        // it sat on the bottom band (the strip, the street line and GUARD UP
        // printed through its foot); lifted clear of the band it covered his
        // torso at 720p while telling you to read him. Up here his whole
        // body and your hands are clear. It starts under the case / place
        // plate's lowest reach (hudAnnounceFloor -- walking into the Parlour
        // can put a place plate up on the fight's first frame), a unit of
        // air below it, and ends well above the reticle's name label
        // (test_duel_feel pins both).
        const int y0 = hudAnnounceFloor(w, h) + scale;
        drawTextPlate(target, x0, y0, x0 + plateW, y0 + plateH, std::max(1, scale / 2), fade);
        const Rgb headColour = cue.ring == 2 ? kOpenGold : (cue.ring == 1 ? kGuardRed : kInk);
        (void)drawText(target, (w - headW) / 2, y0 + pad, cue.teachHead, headColour, fade,
                       scale * 2);
        if (!cue.teachBody.empty()) {
            (void)drawText(target, (w - bodyW) / 2, y0 + pad + rowHead + scale, cue.teachBody,
                           kInk, fade, scale);
        }
    }
}

}  // namespace granadad::render
