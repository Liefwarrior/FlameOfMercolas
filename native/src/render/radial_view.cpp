#include "granadad/render/radial_view.hpp"

#include <algorithm>
#include <cmath>

#include "granadad/render/hud.hpp"

namespace granadad::render {

namespace {

constexpr float kTwoPi = 6.2831853F;
constexpr int kGlyphAdvance = 5;  // hud.cpp's own advance (4 wide, 1 of air)
constexpr int kGlyphH = 6;
/// A cell holds a name of this many glyphs at the reading register: the
/// quick bar strip's own cut ("CLEAR THE H.." reads; "CL.." does not).
constexpr int kCellGlyphs = 12;

/// The ten keys' own faces, slot 0 first: the number row, 1 through 0.
constexpr std::array<std::string_view, kRadialSlots> kKeyFace{"1", "2", "3", "4", "5",
                                                              "6", "7", "8", "9", "0"};

const Rgb kBone{0.90F, 0.87F, 0.78F};
const Rgb kGold{0.95F, 0.80F, 0.35F};
const Rgb kDim{0.52F, 0.50F, 0.46F};
const Rgb kBlack{0.0F, 0.0F, 0.0F};

/// The name a cell shows, cut by whole glyphs with the strip's ".." mark when
/// it does not fit. A view into `scratch`, no allocation.
std::string_view fitName(std::string_view name, int glyphs, std::array<char, 32>& scratch) {
    if (static_cast<int>(name.size()) <= glyphs) {
        return name;
    }
    std::size_t n = static_cast<std::size_t>(std::max(0, glyphs - 2));
    n = std::min(n, scratch.size() - 2);
    name.copy(scratch.data(), n);
    while (n > 0 && scratch[n - 1] == ' ') {
        --n;
    }
    scratch[n] = '.';
    scratch[n + 1] = '.';
    return std::string_view(scratch.data(), n + 2);
}

}  // namespace

RadialCell radialCell(int width, int height, int slot) noexcept {
    const int minor = hudMinorScale(width, height);
    RadialCell cell;
    // The key's digit and a glyph of air, then the name's own column.
    cell.w = ((kCellGlyphs + 2) * kGlyphAdvance + 3) * minor;
    cell.h = (2 * (kGlyphH + 2) + 3) * minor;  // a wrapped second row clears the rule
    // The ring: a third of the height tall, half as wide again -- the frame is
    // wider than it is tall and the names run sideways. Pulled in on a narrow
    // frame so no cell ever crosses the edge.
    // WAVE 2: AND WIDE ENOUGH THAT NO TWO CELLS TOUCH. At a third of the
    // height the top and bottom cells sat over their neighbours' corners
    // (1 on 0 and 2, 6 on 5 and 7, at 1280x720 and 1920x1080); a tenth of a
    // turn apart, the ring needs its cell's width and a gap per sin(36deg).
    const float ry = static_cast<float>(height) * 0.33F;
    const float step = kTwoPi / static_cast<float>(kRadialSlots);
    const float clear = static_cast<float>(cell.w + 2 * minor) / std::sin(step);
    const float edge = static_cast<float>(width / 2 - cell.w / 2 - 6 * minor);
    const float rx = std::min(std::max(ry * 1.5F, clear), edge);
    const float angle = step * static_cast<float>(slot);
    cell.cx = width / 2 + static_cast<int>(std::lround(rx * std::sin(angle)));
    cell.cy = height / 2 - static_cast<int>(std::lround(ry * std::cos(angle)));
    // A frame too narrow for that (320x180) lifts the top and bottom cells
    // clear of their neighbours instead, inside the frame.
    if (rx < clear && slot % (kRadialSlots / 2) == 0) {
        const int side = slot == 0 ? -1 : 1;
        const int beside = static_cast<int>(std::lround(ry * std::cos(step)));
        const int out = beside + cell.h + minor;
        cell.cy = std::clamp(height / 2 + side * out, cell.h / 2, height - cell.h / 2);
    }
    return cell;
}

int radialPick(float dx, float dy, float deadZone) noexcept {
    if (dx * dx + dy * dy < deadZone * deadZone) {
        return -1;
    }
    // Bearing from twelve o'clock, clockwise: atan2(x, -y) with +y down.
    float a = std::atan2(dx, -dy);
    if (a < 0.0F) {
        a += kTwoPi;
    }
    const float step = kTwoPi / static_cast<float>(kRadialSlots);
    const int slot = static_cast<int>(std::floor((a + step * 0.5F) / step));
    return slot % kRadialSlots;
}

void radialLean(RadialFeel& feel, float dx, float dy) noexcept {
    feel.leanX += dx;
    feel.leanY += dy;
    const float len = std::sqrt(feel.leanX * feel.leanX + feel.leanY * feel.leanY);
    if (len > kRadialLeanMax) {
        feel.leanX *= kRadialLeanMax / len;
        feel.leanY *= kRadialLeanMax / len;
    }
    const int pick = radialPick(feel.leanX, feel.leanY, kRadialDeadZone);
    if (pick >= 0) {
        feel.hovered = pick;
    }
}

void radialStick(RadialFeel& feel, float x, float y) noexcept {
    const int pick = radialPick(x, y, 0.45F);
    if (pick >= 0) {
        feel.hovered = pick;
        feel.leanX = x * kRadialLeanMax;
        feel.leanY = y * kRadialLeanMax;
    }
}

void drawRadialView(Framebuffer& target, const RadialViewState& state) {
    const float fade = std::clamp(state.fade, 0.0F, 1.0F);
    if (fade <= 0.0F) {
        return;
    }
    const int width = target.width();
    const int height = target.height();
    const int minor = hudMinorScale(width, height);
    const int scale = hudScale(height);

    // THE WORLD DIMS. Not black: the street is still there and still moving
    // behind the choice, it is only not what the eye is for while it is held.
    target.fillRect(0, 0, width, height, kBlack, 0.45F * fade);

    std::array<char, 32> scratch{};
    for (int slot = 0; slot < kRadialSlots; ++slot) {
        const RadialCell cell = radialCell(width, height, slot);
        const int x0 = cell.cx - cell.w / 2;
        const int y0 = cell.cy - cell.h / 2;
        const bool hovered = slot == state.hovered;
        const bool held = slot == state.equipped;
        const std::string_view raw = state.names[static_cast<std::size_t>(slot)];
        const bool empty = raw.empty();
        // The cell: a black field, a bone rule round it -- gold, and a unit
        // heavier, on the one the pointer leans toward.
        const int border = hovered ? 2 * std::max(1, minor / 2) : std::max(1, minor / 2);
        target.fillRect(x0, y0, cell.w, cell.h, kBlack, (hovered ? 0.82F : 0.66F) * fade);
        const Rgb& rule = hovered ? kGold : (empty ? kDim : kBone);
        const float ruleA = (hovered ? 0.95F : (empty ? 0.40F : 0.60F)) * fade;
        target.fillRect(x0, y0, cell.w, border, rule, ruleA);
        target.fillRect(x0, y0 + cell.h - border, cell.w, border, rule, ruleA);
        target.fillRect(x0, y0, border, cell.h, rule, ruleA);
        target.fillRect(x0 + cell.w - border, y0, border, cell.h, rule, ruleA);
        // THE KEY'S FACE, top left: the wheel and the number row are one set
        // of slots, and the digit says which.
        const int tx = x0 + 2 * minor;
        const int keyY = y0 + 2 * minor;
        drawText(target, tx, keyY, kKeyFace[static_cast<std::size_t>(slot)],
                 hovered ? kGold : kDim, 0.95F * fade, minor);
        // IN THE HAND: the cell the hand already holds says so, a gold bar
        // under its digit -- the strip's inverted digit, in a ring.
        if (held) {
            target.fillRect(tx, keyY + (kGlyphH + 1) * minor, textWidth("0", minor), minor, kGold,
                            0.95F * fade);
        }
        // THE NAME beside the digit, WRAPPED and never cut (round 3: no line
        // on the HUD is ever cut). One row when it fits, broken at a word onto
        // the second row when it does not; only a single word longer than
        // the column, which no slot's name is, falls back to the ".." cut.
        const int nameX = tx + 2 * kGlyphAdvance * minor;
        const int row2 = keyY + (kGlyphH + 2) * minor;
        const Rgb& ink = hovered ? kGold : kBone;
        if (empty) {
            drawText(target, nameX, keyY, "--", kDim, 0.70F * fade, minor);
        } else if (static_cast<int>(raw.size()) <= kCellGlyphs) {
            drawText(target, nameX, keyY, raw, ink, 0.95F * fade, minor);
        } else {
            const std::size_t cap = static_cast<std::size_t>(kCellGlyphs);
            const std::size_t space = raw.rfind(' ', cap);
            if (space == std::string_view::npos || space == 0) {
                drawText(target, nameX, keyY, fitName(raw, kCellGlyphs, scratch), ink,
                         0.95F * fade, minor);
            } else {
                drawText(target, nameX, keyY, raw.substr(0, space), ink, 0.95F * fade, minor);
                drawText(target, nameX, row2, fitName(raw.substr(space + 1), kCellGlyphs, scratch),
                         ink, 0.95F * fade, minor);
            }
        }
    }

    // THE MIDDLE: the leaned-toward name whole, at the glance register, so a
    // name the cell had to cut is read in full before the key is let go.
    if (state.hovered >= 0 && state.hovered < kRadialSlots) {
        const std::string_view name = state.names[static_cast<std::size_t>(state.hovered)];
        if (!name.empty()) {
            // Cut by whole glyphs to the ring's inside, never past it.
            const RadialCell left = radialCell(width, height, 7);
            const int room = std::max(0, 2 * (width / 2 - (left.cx + left.w / 2)) - 4 * scale);
            const int fits = std::max(0, (room + scale) / (kGlyphAdvance * scale));
            const std::string_view shown =
                name.substr(0, std::min(name.size(), static_cast<std::size_t>(fits)));
            const int w = textWidth(shown, scale);
            const int x = (width - w) / 2;
            const int y = height / 2 - (kGlyphH * scale) / 2;
            target.fillRect(x - 2 * scale, y - 2 * scale, w + 4 * scale, (kGlyphH + 4) * scale,
                            kBlack, 0.70F * fade);
            drawText(target, x, y, shown, kGold, 0.98F * fade, scale);
        }
    }
}

}  // namespace granadad::render
