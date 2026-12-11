#include "granadad/render/panel.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string>

#include "granadad/render/dialogue_view.hpp"
#include "granadad/render/hud.hpp"

namespace granadad::render {

namespace {

// THE CELL, AND WHY THE NUMBERS ARE HERE RATHER THAN INCLUDED.
//
// hud.cpp's font is 4 pixels wide on a 5-pixel advance, 6 rows tall, with one
// row of drop shadow under it -- so a cell is 5 x 7 at scale 1. Those constants
// live in hud.cpp's anonymous namespace and are not exported, and exporting
// them would have been a change to the font's own file, which this pass does
// not make (see panel.hpp's header on why).
//
// So they are restated here and PINNED BY A CASE rather than by a comment:
// test_panel.cpp's "the panel grid is the font's own grid" asks textWidth() and
// hudMinorScale() what they think and fails if this file ever disagrees with
// them. A restated constant that nothing checks is a bug waiting; a restated
// constant with a case over it is a contract.
constexpr int kAdvance = 5;
constexpr int kGlyphRows = 6;
constexpr int kRowRows = 7;
static_assert(kRowRows == kGlyphRows + 1, "a row is the glyph plus its drop shadow");
static_assert(kAdvance == 5, "the cell is the font's own advance");

constexpr Rgb kShadow{0.02F, 0.02F, 0.03F};

/// THE SEVEN GLYPHS THE GRAMMAR NEEDS AND THE FONT DOES NOT HAVE.
///
/// Same 4x6 cell, same bit order (bit 3 leftmost), same everything as
/// hud.cpp's kGlyphs -- these are simply not in it, and putting them in it
/// would have been editing the font the owner asked to be left alone.
///
/// `|` versus the font's own `!` is the whole texture: the bang has a gap at
/// row 4 and the bar does not, so a border alternating them flickers by exactly
/// one pixel per row. That is what reads as a terminal rather than as a modern
/// hard border.
///
/// `~` puts its ink on rows 2 and 3 -- the rows the font's own `-` occupies --
/// so a rule alternating the two reads as one continuous line with texture in
/// it rather than as two lines at different heights.
struct MotifGlyph {
    std::array<std::uint8_t, kGlyphRows> rows;
};

constexpr MotifGlyph kTilde{{0x0, 0x0, 0xC, 0x3, 0x0, 0x0}};
constexpr MotifGlyph kBar{{0x4, 0x4, 0x4, 0x4, 0x4, 0x4}};
constexpr MotifGlyph kDiamond{{0x0, 0x6, 0xF, 0x6, 0x0, 0x0}};
constexpr MotifGlyph kDot{{0x0, 0x0, 0x6, 0x6, 0x0, 0x0}};
constexpr MotifGlyph kRing{{0x0, 0x6, 0x9, 0x6, 0x0, 0x0}};
// THE KEYCAP MOTIFS (UI-EA-SPEC sec. 5). Solid arrowheads on the diamond's own
// rows -- a 2-wide apex, because a 4-wide cell has no centre column and a
// 1-wide point reads lopsided. The return hook is the classic bent arrow:
// stem down the right, shaft across, a 2-pixel head at the left. The cross is
// the d-pad read as a heavy plus.
constexpr MotifGlyph kArrowUp{{0x0, 0x6, 0xF, 0xF, 0x0, 0x0}};
constexpr MotifGlyph kArrowDown{{0x0, 0xF, 0xF, 0x6, 0x0, 0x0}};
constexpr MotifGlyph kArrowLeft{{0x0, 0x3, 0xF, 0x3, 0x0, 0x0}};
constexpr MotifGlyph kArrowRight{{0x0, 0xC, 0xF, 0xC, 0x0, 0x0}};
constexpr MotifGlyph kReturn{{0x0, 0x1, 0x5, 0xF, 0x4, 0x0}};
constexpr MotifGlyph kCross{{0x0, 0x6, 0xF, 0xF, 0x6, 0x0}};

void blitMotif(Framebuffer& target, int x, int y, const MotifGlyph& glyph, const Rgb& colour,
               float alpha, int scale, float shadowAlpha) {
    for (int row = 0; row < kGlyphRows; ++row) {
        for (int col = 0; col < 4; ++col) {
            const bool on = (glyph.rows[static_cast<std::size_t>(row)] >> (3 - col)) & 1U;
            if (!on) {
                continue;
            }
            // The identical one-pixel drop shadow drawText gives every glyph,
            // in the identical order (shadow first, ink over it), so a motif
            // glyph and a font glyph side by side are indistinguishable in
            // treatment.
            target.fillRect(x + col * scale + scale, y + row * scale + scale, scale, scale, kShadow,
                            shadowAlpha);
            target.fillRect(x + col * scale, y + row * scale, scale, scale, colour, alpha);
        }
    }
}

// THE KEYCAP SENTINELS ARE GLYPHS OF THE FONT NOW (hud.cpp's kGlyphs carries
// the six bitmaps above under the bytes controls.hpp declares), so drawText
// draws them in every run -- the panel drawers below no longer overlay them
// after the fact, and the knockout pass picks them up through its own mask
// exactly as it does every other glyph. The border-motif table keeps the same
// bitmaps for the frames it draws (see Motif::ArrowUp .. Motif::Cross).

/// Uppercased, because the font draws lowercase as uppercase anyway and every
/// surface in this build prints in caps. Doing it here means a caller can pass
/// authored prose straight through.
[[nodiscard]] std::string shout(std::string_view text) {
    std::string out(text);
    for (char& c : out) {
        if (c >= 'a' && c <= 'z') {
            c = static_cast<char>(c - 'a' + 'A');
        }
    }
    return out;
}

/// Width of a string in whole cells. One glyph is one cell.
[[nodiscard]] int cellsOf(std::string_view text) noexcept {
    return static_cast<int>(text.size());
}

const PanelInk kInk{};

}  // namespace

// ---------------------------------------------------------------------------
// grid and geometry
// ---------------------------------------------------------------------------

int PanelMetric::cellsIn(int pixels) const noexcept {
    return pixels <= 0 ? 0 : pixels / cellW();
}

int PanelMetric::rowsIn(int pixels) const noexcept {
    return pixels <= 0 ? 0 : pixels / cellH();
}

PanelMetric panelMetric(int frameWidth, int frameHeight) noexcept {
    // LAYOUT PASS (P15+): a composed page is LEADED -- one unit of air over
    // every row (PanelMetric::lead), so a highlight is confined to its row.
    // Not at scale 1: a one-pixel lead buys nothing a reader can see and
    // costs the smallest windows whole rows.
    const int scale = panelScaleFor(frameWidth, frameHeight, panelTextStep());
    return PanelMetric{scale, scale >= 2 ? 1 : 0};
}

namespace {
int gPanelTextStep = 0;
}  // namespace

void setPanelTextStep(int step) noexcept { gPanelTextStep = std::clamp(step, 0, 1); }

int panelTextStep() noexcept { return gPanelTextStep; }

PanelMetric panelMetricAt(int frameWidth, int frameHeight, int step) noexcept {
    const int scale = panelScaleFor(frameWidth, frameHeight, step);
    return PanelMetric{scale, scale >= 2 ? 1 : 0};
}

int panelScaleFor(int frameWidth, int frameHeight, int step) noexcept {
    const int w = std::max(1, frameWidth);
    const int h = std::max(1, frameHeight);
    const int base = std::max(1, hudMinorScale(w, h));
    // The ceiling: the scale at which the frame is still 320x180 units.
    const int ceiling = std::max(1, std::min(h / 180, w / 320));
    return std::max(base, std::min(base + std::max(0, step), ceiling));
}

PanelMetric panelMetricFitting(int frameWidth, int frameHeight, int rowsWanted) noexcept {
    const PanelMetric leaded = panelMetric(frameWidth, frameHeight);
    if (leaded.lead > 0 && leaded.rowsIn(frameHeight) < rowsWanted) {
        return PanelMetric{leaded.scale, 0};
    }
    return leaded;
}

int panelEdgeInset(int frameHeight, const PanelMetric& metric) noexcept {
    return TextProbe::edgeFor(frameHeight) + std::max(1, metric.scale);
}

std::string clipColumns(std::string_view label, int cells, int scale) {
    const int fit = std::max(0, cells);
    if (static_cast<int>(label.size()) <= fit) {
        return std::string(label);
    }
    std::size_t cut = std::string_view::npos;
    for (std::size_t at = label.find("  "); at != std::string_view::npos;
         at = label.find("  ", at + 1)) {
        if (static_cast<int>(at) > fit) {
            break;
        }
        cut = at;
    }
    if (cut != std::string_view::npos && static_cast<int>(cut) * 4 >= fit * 3) {
        std::string out(label.substr(0, cut));
        while (!out.empty() && out.back() == ' ') {
            out.pop_back();
        }
        return out;
    }
    return clipToWidth(label, PanelMetric{std::max(1, scale)}.widthOf(fit), std::max(1, scale));
}

int panelSeatY(int frameHeight, int panelHeight) noexcept {
    const int spare = std::max(0, frameHeight - panelHeight);
    return (spare * kPanelSeatAbove) / 100;
}

int panelSeatX(int frameWidth, int panelWidth) noexcept {
    // The identical arithmetic to panelSeatY, on the other axis -- one
    // judgement, two applications, and a case pins that they stay in step.
    const int spare = std::max(0, frameWidth - panelWidth);
    return (spare * kPanelSeatLeft) / 100;
}

int panelMeasureCells(int windowCells, int wantCells) noexcept {
    if (windowCells <= kPanelMeasureFloorCells) {
        // The floor is a composition judgement, not a licence to overrun a
        // window smaller than it. 320x180 comes out here full-width, exactly
        // as it always did.
        return std::max(0, windowCells);
    }
    return std::clamp(wantCells, kPanelMeasureFloorCells, windowCells);
}

PanelRect PanelRect::inset(int dx, int dy) const noexcept {
    PanelRect out{x + dx, y + dy, w - 2 * dx, h - 2 * dy};
    if (out.w < 0) {
        out.w = 0;
    }
    if (out.h < 0) {
        out.h = 0;
    }
    return out;
}

namespace {

/// The one arithmetic both splits share: hand out `total` grid units among
/// spans, fixed first and the remainder by weight, with what does not divide
/// evenly going to the LAST weighted span so the answer is deterministic.
[[nodiscard]] std::vector<int> shareUnits(const std::vector<Span>& spans, int total) {
    std::vector<int> out(spans.size(), 0);
    if (spans.empty() || total <= 0) {
        return out;
    }
    int fixed = 0;
    int weightTotal = 0;
    for (const Span& span : spans) {
        fixed += std::max(0, span.cells);
        weightTotal += std::max(0, span.weight);
    }
    // A composition that asks for more fixed units than the window has gets
    // them trimmed from the END rather than silently overlapping: the last
    // bands to be declared are the first to go, which is the same priority a
    // caller wrote them in.
    int remaining = total;
    for (std::size_t i = 0; i < spans.size(); ++i) {
        const int want = std::max(0, spans[i].cells);
        const int give = std::min(want, std::max(0, remaining));
        out[i] = give;
        remaining -= give;
    }
    if (weightTotal <= 0 || remaining <= 0) {
        return out;
    }
    std::size_t last = spans.size();
    int handed = 0;
    for (std::size_t i = 0; i < spans.size(); ++i) {
        const int weight = std::max(0, spans[i].weight);
        if (weight <= 0) {
            continue;
        }
        const int give = remaining * weight / weightTotal;
        out[i] += give;
        handed += give;
        last = i;
    }
    if (last < spans.size()) {
        out[last] += remaining - handed;
    }
    return out;
}

}  // namespace

std::vector<PanelRect> splitRows(const PanelRect& bounds, const PanelMetric& metric,
                                 const std::vector<Span>& spans) {
    const std::vector<int> units = shareUnits(spans, metric.rowsIn(bounds.h));
    std::vector<PanelRect> out;
    out.reserve(spans.size());
    int y = bounds.y;
    for (const int rows : units) {
        out.push_back(PanelRect{bounds.x, y, bounds.w, metric.heightOf(rows)});
        y += metric.heightOf(rows);
    }
    return out;
}

std::vector<PanelRect> splitColumns(const PanelRect& bounds, const PanelMetric& metric,
                                    const std::vector<Span>& spans) {
    const std::vector<int> units = shareUnits(spans, metric.cellsIn(bounds.w));
    std::vector<PanelRect> out;
    out.reserve(spans.size());
    int x = bounds.x;
    for (const int cells : units) {
        out.push_back(PanelRect{x, bounds.y, metric.widthOf(cells), bounds.h});
        x += metric.widthOf(cells);
    }
    return out;
}

// ---------------------------------------------------------------------------
// colour roles
// ---------------------------------------------------------------------------

const PanelInk& panelInk() noexcept { return kInk; }

Rgb inkFor(InkRole role) noexcept {
    switch (role) {
        case InkRole::Dim:
            return kInk.dim;
        case InkRole::Key:
            return kInk.key;
        case InkRole::Number:
            return kInk.number;
        case InkRole::Accent:
            return kInk.accent;
        case InkRole::Rule:
            return kInk.rule;
        case InkRole::Prose:
        default:
            return kInk.prose;
    }
}

// ---------------------------------------------------------------------------
// the motif glyphs
// ---------------------------------------------------------------------------

void drawMotif(Framebuffer& target, int x, int y, Motif motif, const Rgb& colour, float alpha,
               int scale, float shadowAlpha);

void drawMotif(Framebuffer& target, int x, int y, Motif motif, const Rgb& colour, float alpha,
               int scale) {
    drawMotif(target, x, y, motif, colour, alpha, scale, alpha * 0.75F);
}

void drawMotif(Framebuffer& target, int x, int y, Motif motif, const Rgb& colour, float alpha,
               int scale, float shadowAlpha) {
    if (alpha <= 0.0F || scale <= 0) {
        return;
    }
    switch (motif) {
        // THE TWO THE FONT ALREADY HAS go through the font, so there is exactly
        // one `!` and one `+` in this build and they cannot drift apart.
        case Motif::Bang:
            drawText(target, x, y, "!", colour, alpha, scale, shadowAlpha);
            return;
        case Motif::Plus:
            drawText(target, x, y, "+", colour, alpha, scale, shadowAlpha);
            return;
        case Motif::Tilde:
            blitMotif(target, x, y, kTilde, colour, alpha, scale, shadowAlpha);
            return;
        case Motif::Bar:
            blitMotif(target, x, y, kBar, colour, alpha, scale, shadowAlpha);
            return;
        case Motif::Diamond:
            blitMotif(target, x, y, kDiamond, colour, alpha, scale, shadowAlpha);
            return;
        case Motif::Dot:
            blitMotif(target, x, y, kDot, colour, alpha, scale, shadowAlpha);
            return;
        case Motif::Ring:
            blitMotif(target, x, y, kRing, colour, alpha, scale, shadowAlpha);
            return;
        case Motif::ArrowUp:
            blitMotif(target, x, y, kArrowUp, colour, alpha, scale, shadowAlpha);
            return;
        case Motif::ArrowDown:
            blitMotif(target, x, y, kArrowDown, colour, alpha, scale, shadowAlpha);
            return;
        case Motif::ArrowLeft:
            blitMotif(target, x, y, kArrowLeft, colour, alpha, scale, shadowAlpha);
            return;
        case Motif::ArrowRight:
            blitMotif(target, x, y, kArrowRight, colour, alpha, scale, shadowAlpha);
            return;
        case Motif::Return:
            blitMotif(target, x, y, kReturn, colour, alpha, scale, shadowAlpha);
            return;
        case Motif::Cross:
            blitMotif(target, x, y, kCross, colour, alpha, scale, shadowAlpha);
            return;
    }
}

bool motifForSentinel(char c, Motif& out) noexcept {
    switch (c) {
        case kSentinelArrowUp:
            out = Motif::ArrowUp;
            return true;
        case kSentinelArrowDown:
            out = Motif::ArrowDown;
            return true;
        case kSentinelArrowLeft:
            out = Motif::ArrowLeft;
            return true;
        case kSentinelArrowRight:
            out = Motif::ArrowRight;
            return true;
        case kSentinelReturn:
            out = Motif::Return;
            return true;
        case kSentinelCross:
            out = Motif::Cross;
            return true;
        default:
            return false;
    }
}

void drawRuleRun(Framebuffer& target, int x, int y, int cells, const PanelMetric& metric,
                 Motif junction, const Rgb& colour, float alpha, float shadowAlpha,
                 const std::vector<int>& interiorJunctions) {
    if (alpha <= 0.0F || cells <= 0) {
        return;
    }
    for (int i = 0; i < cells; ++i) {
        const int cx = x + i * metric.cellW();
        const bool isEnd = i == 0 || i == cells - 1;
        const bool isJoin =
            isEnd || std::find(interiorJunctions.begin(), interiorJunctions.end(), i) !=
                         interiorJunctions.end();
        if (isJoin) {
            drawMotif(target, cx, y, junction, colour, alpha, metric.scale, shadowAlpha);
        } else if ((i % 2) == 1) {
            drawMotif(target, cx, y, Motif::Tilde, colour, alpha, metric.scale, shadowAlpha);
        } else {
            drawText(target, cx, y, "-", colour, alpha, metric.scale, shadowAlpha);
        }
    }
}

void drawStipple(Framebuffer& target, const PanelRect& rect, const PanelMetric& metric,
                 const Rgb& colour, float alpha) {
    if (alpha <= 0.0F || rect.empty()) {
        return;
    }
    // LAYOUT PASS (P15+): THE LEDGER'S RULING, NOT A FIELD OF DOTS. The
    // round-4 director read the dotted grounds as "one generic terminal --
    // empty dotted panels". A casebook's blank page is RULED: one hairline
    // under every row, faint, in the frame's own rule colour -- so dead space
    // reads as a page waiting to be written on rather than as a screen door,
    // and the lines land exactly where a row of text would sit.
    //
    // Thin rects, not glyphs: a 1080p pane of these is a few dozen fills, a
    // fraction of what the old per-cell field cost.
    const int rows = metric.rowsIn(rect.h);
    const int hair = std::max(1, metric.scale / 2);
    // A ledger line sits on the row's floor, under the shadow row.
    for (int row = 0; row < rows; ++row) {
        const int y = rect.y + (row + 1) * metric.cellH() - hair;
        target.fillRect(rect.x, y, rect.w, hair, colour, alpha * 0.30F);
    }
}

// ---------------------------------------------------------------------------
// the frame
// ---------------------------------------------------------------------------

PanelFrame::PanelFrame(Framebuffer& target, const PanelRect& bounds, const PanelMetric& metric,
                       const FrameStyle& style)
    : target_(&target), bounds_(bounds), metric_(metric), style_(style) {
    cellsWide_ = metric_.cellsIn(bounds_.w);
    const int rowsTall = metric_.rowsIn(bounds_.h);
    // The border spends the outer row top and bottom and the outer cell left
    // and right. A frame too small to hold a border AND a content row has no
    // interior at all, and says so rather than producing a negative one.
    rows_ = std::max(0, rowsTall - 2);
    const int interiorCells = std::max(0, cellsWide_ - 2);
    interior_ = PanelRect{bounds_.x + metric_.cellW(), bounds_.y + metric_.cellH(),
                          metric_.widthOf(interiorCells), metric_.heightOf(rows_)};
}

void PanelFrame::addRule(int r) {
    if (r < 0 || r >= rows_) {
        return;
    }
    rules_.push_back(r);
}

void PanelFrame::addDivider(int c, int first, int count) {
    if (c < 0 || count <= 0) {
        return;
    }
    dividers_.push_back(Divider{c, std::max(0, first), count});
}

int PanelFrame::rowY(int r) const noexcept { return interior_.y + r * metric_.cellH(); }

PanelRect PanelFrame::band(int first, int count) const {
    const int start = std::clamp(first, 0, rows_);
    const int end = std::clamp(first + count, start, rows_);
    return PanelRect{interior_.x, rowY(start), interior_.w, metric_.heightOf(end - start)};
}

Motif PanelFrame::edgeAt(int r) const noexcept {
    // The reference's first content row wears `!`, and the alternation runs
    // from there. rowPhase lets a nested frame start where its parent left off
    // rather than restarting the flicker mid-screen.
    return ((r + style_.rowPhase) % 2) == 0 ? Motif::Bang : Motif::Bar;
}

namespace {

/// A small gilt stud -- a four-pointed diamond three units across -- centred
/// on (cx, cy). The tooled corner and junction of the ledger frame.
void drawStud(Framebuffer& target, int cx, int cy, int unit, const Rgb& colour, float alpha) {
    target.fillRect(cx - unit / 2, cy - unit - unit / 2, unit, 3 * unit, colour, alpha);
    target.fillRect(cx - unit - unit / 2, cy - unit / 2, 3 * unit, unit, colour, alpha);
}

}  // namespace

void PanelFrame::draw() {
    if (style_.alpha <= 0.0F || cellsWide_ < 2 || rows_ <= 0) {
        return;
    }
    Framebuffer& target = *target_;
    const int cw = metric_.cellW();
    const int ch = metric_.cellH();
    const int unit = std::max(1, metric_.scale);
    const int hair = std::max(1, unit / 2);
    const float a = style_.alpha;
    // The lines' shadow: the style's own if it set one, the font's three
    // quarters of the ink otherwise (FrameStyle::shadowAlpha).
    const float shadow = style_.shadowAlpha >= 0.0F ? style_.shadowAlpha : 0.75F * a;
    const int fullW = metric_.widthOf(cellsWide_);
    const int fullH = metric_.heightOf(rows_ + 2);

    target.fillRect(bounds_.x, bounds_.y, fullW, fullH, style_.ground, style_.groundAlpha * a);
    // LAYOUT PASS (P15+): a frame's solid ground hides whatever words were
    // under it -- a question over a page is a layer, not an overlap.
    if (TextProbe* probe = textProbe(); probe != nullptr && style_.groundAlpha * a >= 0.9F) {
        probe->cover(bounds_.x, bounds_.y, bounds_.x + fullW, bounds_.y + fullH);
    }
    if (style_.stipple) {
        drawStipple(target, interior_, metric_, style_.rule, kPaneStippleAlpha * a);
    }

    // LAYOUT PASS (P15+): THE LEDGER FRAME, NOT THE TERMINAL'S. The `+~-~-`
    // rules and the `|`/`!` edges were glyphs of the font standing in for
    // lines, and that is exactly what read as a terminal. A casebook's cover
    // is TOOLED: a heavy rule and a hairline inside it, gilt studs at the
    // corners, and the pages' own rules as single lines. Same geometry as
    // before -- the border still spends the outer cell and row, a rule still
    // spends its row, a divider its cell -- so no screen moves, only the ink.
    //
    // Each line is laid over a unit of dark shadow, down and right, so it
    // reads pressed into the ground rather than painted on it.
    const Rgb dark{0.02F, 0.015F, 0.01F};
    const auto line = [&](int x, int y, int w, int h) {
        if (w <= 0 || h <= 0) {
            return;
        }
        target.fillRect(x + unit, y + unit, w, h, dark, shadow * 0.8F);
        target.fillRect(x, y, w, h, style_.rule, a);
        probeRule(x, y, x + w, y + h, "page rule");
    };
    probeFrame(bounds_.x, bounds_.y, bounds_.x + fullW, bounds_.y + fullH, "page");

    // The heavy rule hugs the outside of the border cell; the hairline sits
    // two units inside it, top and bottom only -- the covers' tooling. The
    // sides are the heavy rule alone, so a right-aligned value keeps five
    // units of air to the edge (the director's DRAMS and 12C).
    const int left = bounds_.x;
    const int top = bounds_.y + (ch - 3 * unit) / 2;
    // (Its shadow falls a unit right, so the rule itself sits a unit in: the
    // frame's ink ends on its last pixel, never past it.)
    const int right = bounds_.x + fullW - 2 * unit;
    const int bottomRow = rowY(rows_);
    const int bottom = bottomRow + (ch - 3 * unit) / 2 + 2 * unit;
    // heavy
    line(left, top, fullW, unit);
    line(left, bottom, fullW, unit);
    line(left, top, unit, bottom - top + unit);
    line(right, top, unit, bottom - top + unit);
    // hairline
    const int inL = left + 2 * unit;
    const int inR = right - 2 * unit;
    const int inT = top + 2 * unit;
    const int inB = bottom - 2 * unit;
    line(inL, inT, inR - inL + hair, hair);
    line(inL, inB, inR - inL + hair, hair);

    const bool studs = style_.junction == Motif::Diamond;
    if (studs) {
        drawStud(target, left, top, unit, style_.rule, a);
        drawStud(target, right, top, unit, style_.rule, a);
        drawStud(target, left, bottom, unit, style_.rule, a);
        drawStud(target, right, bottom, unit, style_.rule, a);
    }

    // The pages' rules: one line through the middle of the row each spends,
    // from hairline to hairline.
    const auto ruleY = [&](int r) { return rowY(r) + (ch - hair) / 2; };
    for (const int r : rules_) {
        line(inL, ruleY(r), inR - inL + hair, hair);
        if (studs) {
            drawStud(target, inL, ruleY(r), unit, style_.rule, a);
            drawStud(target, inR, ruleY(r), unit, style_.rule, a);
        }
    }
    // Dividers: a line down the middle of the cell each spends, joined to
    // the rule or border it runs into.
    for (const Divider& d : dividers_) {
        const int x = interior_.x + d.cell * cw + (cw - hair) / 2;
        const int first = std::clamp(d.first, 0, rows_);
        const int end = std::clamp(d.first + d.count, first, rows_);
        if (end <= first) {
            continue;
        }
        const int y0 = first == 0 ? inT : rowY(first);
        const bool meetsRule = std::find(rules_.begin(), rules_.end(), end) != rules_.end();
        const int y1 = end >= rows_ ? inB : (meetsRule ? ruleY(end) : rowY(end));
        const bool fromRule = first > 0 &&
                              std::find(rules_.begin(), rules_.end(), first - 1) != rules_.end();
        const int yStart = fromRule ? ruleY(first - 1) : y0;
        // ROUND 5: joined to a rule or the border it runs into; stopped a
        // pixel short of a row of words under it (the LOAD readout's row at
        // LARGE had the divider's last hairline through its cap line).
        const bool joins = end >= rows_ || meetsRule;
        line(x, yStart, hair, y1 - yStart + (joins ? hair : -1));
        if (studs) {
            drawStud(target, x + hair / 2, yStart, unit, style_.rule, a);
            drawStud(target, x + hair / 2, y1, unit, style_.rule, a);
        }
    }
}

// ---------------------------------------------------------------------------
// text on the grid
// ---------------------------------------------------------------------------

int drawCellText(Framebuffer& target, const PanelRect& rect, const PanelMetric& metric, int cell,
                 int row, std::string_view text, const Rgb& colour, float alpha) {
    return drawCellText(target, rect, metric, cell, row, text, colour, alpha, alpha * 0.75F);
}

int drawCellText(Framebuffer& target, const PanelRect& rect, const PanelMetric& metric, int cell,
                 int row, std::string_view text, const Rgb& colour, float alpha,
                 float shadowAlpha) {
    if (alpha <= 0.0F || text.empty() || rect.empty()) {
        return 0;
    }
    const int cells = metric.cellsIn(rect.w) - cell;
    if (cells <= 0 || row < 0 || row >= metric.rowsIn(rect.h) || cell < 0) {
        if (TextProbe* probe = textProbe(); probe != nullptr) {
            ++probe->droppedRows;
        }
        return 0;
    }
    // EVERY LINE GOES THROUGH THE CLIPPER, which is the rule hud.hpp's
    // clipToWidth already states: a line that runs off its pane is drawn cut
    // mid-glyph and reads as a rendering bug rather than as a line that was too
    // long. The pane knows its own width; this takes it.
    const std::string cut = clipToWidth(shout(text), metric.widthOf(cells), metric.scale);
    const int x = rect.x + cell * metric.cellW();
    const int y = rect.y + row * metric.cellH() + metric.textDrop();
    // The keycap motifs are glyphs of the font -- drawText draws them.
    drawText(target, x, y, cut, colour, alpha, metric.scale, shadowAlpha);
    return cellsOf(cut);
}

int drawCellTextRight(Framebuffer& target, const PanelRect& rect, const PanelMetric& metric,
                      int cellFromRight, int row, std::string_view text, const Rgb& colour,
                      float alpha) {
    const std::string shouted = shout(text);
    const int cells = metric.cellsIn(rect.w);
    const int start = cells - cellFromRight - cellsOf(shouted);
    if (start < 0) {
        return drawCellText(target, rect, metric, 0, row, shouted, colour, alpha);
    }
    return drawCellText(target, rect, metric, start, row, shouted, colour, alpha);
}

void drawRuleLabelRight(Framebuffer& target, const PanelRect& rect, const PanelMetric& metric,
                        int cellFromRight, std::string_view text, const Rgb& colour, float alpha) {
    if (alpha <= 0.0F || rect.empty() || text.empty()) {
        return;
    }
    const std::string shouted = shout(text);
    const int cells = metric.cellsIn(rect.w);
    const int start = std::max(0, cells - cellFromRight - cellsOf(shouted));
    const int x = rect.x + metric.widthOf(start - 1);
    target.fillRect(x, rect.y, metric.widthOf(cellsOf(shouted) + 2), metric.cellH(), kInk.ground,
                    alpha);
    probeGround(x, rect.y, x + metric.widthOf(cellsOf(shouted) + 2), rect.y + metric.cellH());
    drawCellText(target, rect, metric, start, 0, shouted, colour, alpha);
}

void drawInvertedFill(Framebuffer& target, const PanelRect& rect, const PanelMetric& metric,
                      int cell, int row, int cells, const Rgb& accent, float alpha) {
    if (alpha <= 0.0F || cells <= 0) {
        return;
    }
    const int room = metric.cellsIn(rect.w) - cell;
    const int wide = std::min(cells, room);
    if (wide <= 0 || row < 0 || row >= metric.rowsIn(rect.h)) {
        return;
    }
    const int x = rect.x + cell * metric.cellW();
    const int y = rect.y + row * metric.cellH();
    const int w = metric.widthOf(wide);
    if (metric.lead > 0) {
        // LAYOUT PASS (P15+): A LEADED ROW OWNS ITS OWN HEIGHT, and the fill
        // is exactly that: the unit of air on top (so knocked-out capitals
        // keep their top strokes), the glyphs, their shadow row. It never
        // reaches the row above or the row below -- the round-4 director's
        // ROPE, BOOTS and INVERT Y were all a fill eating its neighbour's top
        // strokes. A unit to the left keeps the first column's strokes.
        const int lip = std::max(1, metric.scale);
        target.fillRect(x - lip, y, w + lip, metric.cellH(), accent, alpha);
        probeHighlight(x - lip, y, x + w, y + metric.cellH(), "selection");
        return;
    }
    // A HAIRLINE OF THE ACCENT ABOVE AND BELOW THE BLOCK, and this is the one
    // piece of pure eye candy in the vocabulary.
    //
    // Every reference frame's selection is a hard rectangle and this does not
    // change that: the block itself is untouched, the same solid fill at the
    // same alpha on the same cells. What is added is one scaled pixel of the
    // SAME accent at a fifth strength on the two long edges -- so the row reads
    // as lit rather than as pasted on, and a selection moving down a list
    // leaves a suggestion of the light it carried rather than snapping between
    // two states of a checkbox.
    //
    // ONE PIXEL, ONE FIFTH, AND ONLY THE LONG EDGES. Not a blur, not a bloom,
    // not a second ring: the terminal register is crisp and a soft halo would
    // read as a rendering fault rather than as depth. Drawn BEFORE the block so
    // it can never lighten the block's own edge.
    //
    // NOT CLIPPED TO `rect`, DELIBERATELY, and this was found by looking. A
    // block list hands this function the block's OWN rect, so its first row's
    // top edge and its last row's bottom edge ARE the rect's edges -- a guard
    // against leaving the rect suppressed the halo on exactly the selection it
    // was written for. The row above and the row below belong to the same pane;
    // one scaled pixel at a fifth strength on them is the point.
    const int lip = std::max(1, metric.scale);
    const float halo = alpha * 0.20F;
    if (halo > 0.0F) {
        target.fillRect(x, y + metric.cellH(), w, lip, accent, halo);
    }
    // The fill covers the glyph box and the row of shadow under it, so a
    // knocked-out row is a solid block rather than a block with a dark seam
    // along the bottom of every glyph.
    //
    // WAVE 2: AND THE UNIT ABOVE AND TO THE LEFT AT FULL STRENGTH (what
    // drawInvertedFillPadded does). The glyphs touch the cell's top row and
    // first column, so with the top edge at a fifth every knocked-out capital
    // lost its top stroke into the dark -- the notes' tabs and rows, the
    // trade and container headings, the map's badge all read as noise. The
    // unit above is the row above's shadow row and the unit left a cell's air
    // column, so no neighbour's ink is ever covered.
    target.fillRect(x - lip, y - lip, w + lip, metric.cellH() + lip, accent, alpha);
    probeHighlight(x - lip, y - lip, x + w, y + metric.cellH(), "selection");
}

void drawInvertedFillPadded(Framebuffer& target, const PanelRect& rect,
                            const PanelMetric& metric, int cell, int row, int cells,
                            const Rgb& accent, float alpha) {
    if (alpha <= 0.0F || cells <= 0 || cell < 0) {
        return;
    }
    const int room = metric.cellsIn(rect.w) - cell;
    const int wide = std::min(cells, room);
    if (wide <= 0 || row < 0 || row >= metric.rowsIn(rect.h)) {
        return;
    }
    // THE GLYPHS TOUCH THE CELL'S TOP ROW AND ITS FIRST COLUMN. A knocked-out
    // capital on a block cut to the cell loses exactly those strokes into the
    // ground outside -- an E reads as a [ and a row of them reads as noise. One
    // font unit of accent above and to the left gives every letter its edge
    // back; the shadow row under the glyphs is already the unit below.
    const int lip = std::max(1, metric.scale);
    if (metric.lead > 0) {
        // A leaded row already has its unit of air on top: the fill stays in
        // its row (see drawInvertedFill).
        target.fillRect(rect.x + cell * metric.cellW() - lip, rect.y + row * metric.cellH(),
                        metric.widthOf(wide) + lip, metric.cellH(), accent, alpha);
        probeHighlight(rect.x + cell * metric.cellW() - lip, rect.y + row * metric.cellH(),
                       rect.x + cell * metric.cellW() + metric.widthOf(wide),
                       rect.y + (row + 1) * metric.cellH(), "selection");
        return;
    }
    target.fillRect(rect.x + cell * metric.cellW() - lip, rect.y + row * metric.cellH() - lip,
                    metric.widthOf(wide) + lip, metric.cellH() + lip, accent, alpha);
    probeHighlight(rect.x + cell * metric.cellW() - lip, rect.y + row * metric.cellH() - lip,
                   rect.x + cell * metric.cellW() + metric.widthOf(wide),
                   rect.y + (row + 1) * metric.cellH(), "selection");
}

int drawCellTextKnockout(Framebuffer& target, const PanelRect& rect, const PanelMetric& metric,
                         int cell, int row, std::string_view text, const Rgb& colour,
                         float alpha) {
    if (alpha <= 0.0F || text.empty() || rect.empty()) {
        return 0;
    }
    const int cells = metric.cellsIn(rect.w) - cell;
    if (cells <= 0 || row < 0 || row >= metric.rowsIn(rect.h) || cell < 0) {
        return 0;
    }
    const std::string cut = clipToWidth(shout(text), metric.widthOf(cells), metric.scale);
    if (cut.empty()) {
        return 0;
    }
    // The real font, the real drawText, into a scratch surface -- then only the
    // pixels the INK pass lit come back. See the header on why the shadow has
    // to go and why the font itself is not the place to fix it.
    const int scale = metric.scale;
    const int w = textWidth(cut, scale) + scale;
    const int h = kRowRows * scale;
    Framebuffer scratch(std::max(1, w), std::max(1, h));
    scratch.clear(Rgb{0.0F, 0.0F, 0.0F});
    TextProbe* const probe = textProbe();
    setTextProbe(nullptr);  // the scratch pass is not on the page
    drawText(scratch, 0, 0, cut, Rgb{1.0F, 1.0F, 1.0F}, 1.0F, scale);
    setTextProbe(probe);
    const int originX = rect.x + cell * metric.cellW();
    const int originY = rect.y + row * metric.cellH() + metric.textDrop();
    if (probe != nullptr) {
        probe->runs.push_back(TextProbe::Run{originX, originY, originX + w - 2 * scale,
                                             originY + 6 * scale, cut, scale});
    }
    for (int py = 0; py < h; ++py) {
        for (int px = 0; px < w; ++px) {
            // The ink pass wrote white; the shadow pass wrote kShadow at 0.75
            // over black, which lands near 4/255. Half brightness separates them
            // with an enormous margin.
            if ((scratch.pixels()[scratch.index(px, py)] & 0xFFU) < 128U) {
                continue;
            }
            target.fillRect(originX + px, originY + py, 1, 1, colour, alpha);
        }
    }
    // The keycap motifs came through the mask with the rest of the run: they
    // are glyphs of the font now, so the scratch pass drew them in white too.
    return cellsOf(cut);
}

// ---------------------------------------------------------------------------
// the breadcrumb / instruction header
// ---------------------------------------------------------------------------

int drawBreadcrumb(Framebuffer& target, const PanelRect& row, const PanelMetric& metric,
                   const std::vector<std::string>& crumbs, const Rgb& leafInk, float alpha) {
    if (alpha <= 0.0F || crumbs.empty() || row.empty()) {
        return 0;
    }
    const int cells = metric.cellsIn(row.w);
    const int maxRows = metric.rowsIn(row.h);
    if (cells <= 0 || maxRows <= 0) {
        return 0;
    }
    // A SINGLE CRUMB IS AN INSTRUCTION, not a path -- the reference's own
    // "Select a tile of the Pearl Lands to preach the word of Xaleon to". It
    // takes the leaf colour whole and wraps like the prose it is.
    if (crumbs.size() == 1) {
        const std::vector<std::string> lines =
            wrapText(shout(crumbs.front()), static_cast<std::size_t>(cells));
        int used = 0;
        for (const std::string& line : lines) {
            if (used >= maxRows) {
                break;
            }
            drawCellText(target, row, metric, 0, used, line, leafInk, alpha);
            ++used;
        }
        return used;
    }
    // A PATH. Dim ancestors, the leaf in the colour of what is being looked at,
    // slashes between. Laid out cell by cell so the leaf's colour change lands
    // exactly on the glyph and never a pixel out.
    int cell = 0;
    int used = 1;
    for (std::size_t i = 0; i < crumbs.size(); ++i) {
        const bool leaf = i + 1 == crumbs.size();
        const std::string text = shout(crumbs[i]);
        if (i > 0) {
            if (cell + 3 > cells) {
                break;
            }
            drawCellText(target, row, metric, cell, used - 1, " / ", kInk.dim, alpha);
            cell += 3;
        }
        if (cell >= cells) {
            break;
        }
        cell += drawCellText(target, row, metric, cell, used - 1, text, leaf ? leafInk : kInk.dim,
                             alpha);
    }
    return used;
}

int breadcrumbCells(const std::vector<std::string>& crumbs) noexcept {
    // The same costing the path branch of drawBreadcrumb spends cell by cell:
    // every crumb whole, ` / ` (three cells) between each pair.
    int cells = 0;
    for (std::size_t i = 0; i < crumbs.size(); ++i) {
        if (i > 0) {
            cells += 3;
        }
        cells += cellsOf(crumbs[i]);
    }
    return cells;
}

// ---------------------------------------------------------------------------
// the tab row
// ---------------------------------------------------------------------------

namespace {

/// One placed piece of a tab row: the text as it will print, where it starts
/// in cells, whether it is the inverted current tab, and WHICH TAB it is
/// (-1 for the title). Shared by the drawing and the hit-test below, so the
/// two cannot disagree about where a tab landed -- the same one-walk rule
/// optionListAt states for lists.
struct TabPiece {
    std::string text;
    bool inverted = false;
    /// Index into `tabs`, or -1 for the title.
    int tab = -1;
    /// Left edge, in cells from the row's left.
    int cell = 0;
    int wide = 0;
};

/// ROUND 5 (the player): A TAB BAR NEVER LOSES A TAB TO ITS FURNITURE.
/// Creation's YOUR PAST pages dropped CALLING the moment "TIES 3" joined the
/// readout. What gives way now, in order: the title (the page's own name --
/// the lit tab says where you are), then the readout's figures from the left
/// (it's split on its double spaces; the newest figure is the rightmost),
/// and only then a sibling tab. Returns whether the title stays and what of
/// the readout does.
struct TabRowFurniture {
    bool title = true;
    std::string readout;
};

[[nodiscard]] TabRowFurniture fitTabRowFurniture(int cells, std::string_view title,
                                                 const std::vector<PanelTab>& tabs,
                                                 std::string_view readout) {
    TabRowFurniture out;
    out.readout = shout(readout);
    int tabsWant = 0;
    for (const PanelTab& tab : tabs) {
        std::string text = shout(tab.key);
        if (!tab.name.empty()) {
            if (!text.empty()) {
                text += " - ";
            }
            text += shout(tab.name);
        }
        tabsWant += cellsOf(text) + 2;
    }
    const std::string titleText = shout(title);
    const int titleWant = titleText.empty() ? 0 : cellsOf(titleText) + 2;
    const auto readoutWant = [&out]() {
        return out.readout.empty() ? 0 : cellsOf(out.readout) + 3;
    };
    if (tabsWant + titleWant + readoutWant() <= cells) {
        return out;
    }
    if (titleWant > 0) {
        out.title = false;
    }
    while (!out.readout.empty() && tabsWant + readoutWant() > cells) {
        const std::size_t cut = out.readout.find("  ");
        if (cut == std::string::npos) {
            out.readout.clear();
            break;
        }
        std::size_t next = cut;
        while (next < out.readout.size() && out.readout[next] == ' ') {
            ++next;
        }
        out.readout.erase(0, next);
    }
    return out;
}

/// THE PLACEMENT WALK drawTabRow has always made -- cost each piece, drop
/// siblings from the right (the current tab and the title survive longest),
/// then seat left to right -- extracted so the pointer pass's inverse is the
/// SAME walk rather than a second description of it.
[[nodiscard]] std::vector<TabPiece> placeTabRow(const PanelRect& row, const PanelMetric& metric,
                                                std::string_view title,
                                                const std::vector<PanelTab>& tabs, int current,
                                                std::string_view readout) {
    std::vector<TabPiece> placed;
    if (row.empty()) {
        return placed;
    }
    const int cells = metric.cellsIn(row.w);
    if (cells <= 0) {
        return placed;
    }
    const TabRowFurniture furniture = fitTabRowFurniture(cells, title, tabs, readout);
    if (!furniture.title) {
        title = {};
    }
    const std::string& readoutText = furniture.readout;
    const int readoutCells = readoutText.empty() ? 0 : cellsOf(readoutText);
    const int roomForLeft = cells - (readoutCells > 0 ? readoutCells + 3 : 0);
    if (roomForLeft <= 0) {
        return placed;
    }

    // Cost each piece before placing any of it, so nothing is placed and then
    // discovered not to fit. The title goes first, then tabs left to right;
    // the CURRENT tab is never dropped.
    const std::string titleText = shout(title);
    std::vector<TabPiece> pieces;
    int want = 0;
    if (!titleText.empty()) {
        TabPiece piece;
        piece.text = titleText;
        pieces.push_back(std::move(piece));
        want += cellsOf(titleText) + 2;
    }
    for (std::size_t i = 0; i < tabs.size(); ++i) {
        std::string text = shout(tabs[i].key);
        if (!tabs[i].name.empty()) {
            // A TAB WITH NO KEY IS ITS NAME AND NOTHING ELSE. The reference
            // prints `d - Dominions` because `d` is a key you can actually
            // press; a row that shows WHERE YOU ARE in a flow rather than a
            // view you may switch to has no key to promise, and printing
            // ` - ORIGIN` with a leading separator would be advertising one
            // that is not there. Same reason keys_page.cpp drops the hotkey
            // column off the bindings list: never draw an affordance that
            // does not exist.
            if (!text.empty()) {
                text += " - ";
            }
            text += shout(tabs[i].name);
        }
        TabPiece piece;
        piece.text = std::move(text);
        piece.inverted = static_cast<int>(i) == current;
        piece.tab = static_cast<int>(i);
        pieces.push_back(std::move(piece));
        want += cellsOf(pieces.back().text) + 2;
    }
    // Drop siblings from the right while it does not fit; then, only if it
    // still does not, drop the title. The current tab survives both.
    while (want > roomForLeft && pieces.size() > 1) {
        std::size_t victim = pieces.size();
        for (std::size_t i = pieces.size(); i-- > 0;) {
            if (!pieces[i].inverted && !(i == 0 && !titleText.empty())) {
                victim = i;
                break;
            }
        }
        if (victim == pieces.size()) {
            victim = 0;
        }
        want -= cellsOf(pieces[victim].text) + 2;
        pieces.erase(pieces.begin() + static_cast<std::ptrdiff_t>(victim));
    }

    int cell = 0;
    for (TabPiece& piece : pieces) {
        const int wide = cellsOf(piece.text);
        if (cell + wide > roomForLeft) {
            break;
        }
        piece.cell = cell;
        piece.wide = wide;
        placed.push_back(std::move(piece));
        cell += wide + 2;
    }
    return placed;
}

}  // namespace

void drawTabRow(Framebuffer& target, const PanelRect& row, const PanelMetric& metric,
                std::string_view title, const std::vector<PanelTab>& tabs, int current,
                std::string_view readout, const Rgb& accent, float alpha) {
    if (alpha <= 0.0F || row.empty()) {
        return;
    }
    // The readout is right-aligned; what of it the tabs leave room for
    // (fitTabRowFurniture -- the tabs come first now).
    const std::string readoutText =
        fitTabRowFurniture(metric.cellsIn(row.w), title, tabs, readout).readout;
    if (!readoutText.empty() && metric.cellsIn(row.w) > 0) {
        // ONE CELL OF AIR BEFORE THE EDGE. Flush against the border, the last
        // glyph of the readout sits immediately left of the frame's own `|`/`!`
        // and the eye reads the two together -- a first capture of the creation
        // flow had a readout that said "NAMELESS!". The edge is furniture; it
        // must not be able to punctuate a sentence.
        drawCellTextRight(target, row, metric, 1, 0, readoutText, kInk.number, alpha);
    }
    for (const TabPiece& piece : placeTabRow(row, metric, title, tabs, current, readout)) {
        if (piece.inverted) {
            // THE CURRENT TAB IS AN INVERTED FILL. Not a bracket, not an
            // arrow. One cell of padding either side so the fill reads as a
            // block and not as a tight box round the letters.
            // LAYOUT PASS (P15+): three units of padding either side, not a
            // cell -- a cell each side ran the block into the next tab's first
            // glyph (the director's OVERVIEW eating PEOPLE's "2").
            const int u = std::max(1, metric.scale);
            const int fx = row.x + metric.widthOf(piece.cell) - 3 * u;
            const int fw = metric.widthOf(piece.wide) + 5 * u;
            target.fillRect(std::max(row.x, fx), row.y, fw - std::max(0, row.x - fx),
                            metric.cellH(), accent, alpha);
            drawCellTextKnockout(target, row, metric, piece.cell, 0, piece.text, kInk.knockout,
                                 alpha);
        } else {
            drawCellText(target, row, metric, piece.cell, 0, piece.text, kInk.key, alpha);
        }
    }
}

int tabRowTabAt(const PanelRect& row, const PanelMetric& metric, std::string_view title,
                const std::vector<PanelTab>& tabs, int current, std::string_view readout, int px,
                int py) {
    // THE POINTER PASS. Which tab a pixel lands on -- the inverse of
    // drawTabRow, running the identical placement walk (placeTabRow) so the
    // answer is where the tab actually printed, not a re-derivation of it.
    // The title and the readout answer -1: they are furniture, not views.
    if (row.empty() || py < row.y || py >= row.y + metric.cellH()) {
        return -1;
    }
    for (const TabPiece& piece : placeTabRow(row, metric, title, tabs, current, readout)) {
        if (piece.tab < 0) {
            continue;
        }
        // One cell of grace either side -- the exact span the current tab's
        // inverted fill paints, granted to every tab so the target does not
        // grow and shrink as the selection moves. Pieces sit two cells apart,
        // so the grace regions touch and never overlap.
        const int x0 = row.x + metric.widthOf(std::max(0, piece.cell - 1));
        const int x1 = row.x + metric.widthOf(piece.cell + piece.wide + 1);
        if (px >= x0 && px < x1) {
            return piece.tab;
        }
    }
    return -1;
}

int tabRowCells(std::string_view title, const std::vector<PanelTab>& tabs,
                std::string_view readout) noexcept {
    // THE SAME COSTING drawTabRow MAKES before it starts dropping siblings --
    // title plus two, every tab (key, ` - ` when it has both halves, name)
    // plus two, and the readout with its three cells of air and margin. A
    // frame at least this wide sheds nothing.
    int want = 0;
    if (!title.empty()) {
        want += cellsOf(title) + 2;
    }
    for (const PanelTab& tab : tabs) {
        int wide = cellsOf(tab.key);
        if (!tab.name.empty()) {
            if (wide > 0) {
                wide += 3;
            }
            wide += cellsOf(tab.name);
        }
        want += wide + 2;
    }
    if (!readout.empty()) {
        want += cellsOf(readout) + 3;
    }
    return want;
}

// ---------------------------------------------------------------------------
// the numbered option list
// ---------------------------------------------------------------------------

namespace {

struct OptionWidths {
    int key = 0;
    int label = 0;
    int value = 0;
};

[[nodiscard]] OptionWidths measure(const std::vector<PanelOption>& options,
                                   const OptionListStyle& style) {
    OptionWidths out;
    for (const PanelOption& option : options) {
        if (style.showKeys) {
            out.key = std::max(out.key, cellsOf(option.key));
        }
        out.label = std::max(out.label, cellsOf(option.label));
        if (style.alignValues) {
            out.value = std::max(out.value, cellsOf(option.value));
        }
    }
    return out;
}

}  // namespace

OptionListPlan planOptionList(const std::vector<PanelOption>& options, const PanelRect& rect,
                              const PanelMetric& metric, const OptionListStyle& style) {
    OptionListPlan plan;
    plan.leadedRows = style.leadedRows;
    const int cells = metric.cellsIn(rect.w);
    const int pitch = optionListPitch(plan, metric);
    const int rows = pitch > 0 ? std::max(0, rect.h) / pitch : 0;
    plan.rows = std::max(0, style.minRows);
    if (cells <= 0 || rows <= 0) {
        return plan;
    }
    const OptionWidths widths = measure(options, style);
    // One cell between the key and the label, two between the label and the
    // value -- the same gutter the whole vocabulary uses, so a value column in
    // a list lines up with a value column in a facts block beside it.
    const int keyCells = widths.key > 0 ? widths.key + 1 : 0;
    const int valueCells = widths.value > 0 ? widths.value + 2 : 0;
    const int entryCells = keyCells + widths.label + valueCells;

    // COLUMN COUNT FOLLOWS CONTENT. How many entry-widths plus gutters fit
    // across, capped by maxColumns, by the number of entries, and by the
    // height (there is no point in four columns of one row each).
    const int wide = std::max(1, entryCells);
    int columns = 1;
    for (int candidate = 2; candidate <= std::max(1, style.maxColumns); ++candidate) {
        const int need = candidate * wide + (candidate - 1) * style.gutterCells;
        if (need > cells) {
            break;
        }
        columns = candidate;
    }
    const int count = static_cast<int>(options.size());
    if (count > 0) {
        columns = std::min(columns, count);
    }
    columns = std::max(1, columns);

    int perColumn = count <= 0 ? 0 : (count + columns - 1) / columns;
    // Having decided the columns, do not leave a ragged tail: with 10 entries
    // in 3 columns that is 4/4/2 rather than 4/4/4-with-two-empty, which is
    // the same thing, but it means the pane's height is honest.
    plan.rows = std::max(perColumn, std::max(0, style.minRows));
    if (plan.rows > rows) {
        plan.rows = rows;
    }
    // Says so out loud rather than silently dropping the tail: a caller with an
    // overflowed list wants a taller pane, a shorter list or a page turn, and
    // the only way it can know is if this tells it.
    plan.overflowed = columns * plan.rows < count;
    plan.columns = columns;
    const int gutters = (columns - 1) * style.gutterCells;
    const int share = std::max(1, (cells - gutters) / columns);
    // THE COLUMN IS AS WIDE AS ITS CONTENT, not as wide as its share of the
    // pane. A row's fill then hugs its own text and the value column sits a
    // gutter past the longest label -- rather than the value being flung to the
    // right margin of a wide pane with forty cells of nothing in front of it,
    // which is what the first capture of the converted controls page did at
    // 1920x1080.
    plan.columnCells = std::max(1, std::min(entryCells, share));
    // ...and the columns are then SPREAD, so the last one's content still ends
    // at the pane's right edge and the gutters between them are even.
    plan.stride = columns > 1 ? (cells - plan.columnCells) / (columns - 1) : 0;
    plan.keyCells = keyCells;
    plan.valueCells = std::min(valueCells, std::max(0, plan.columnCells - keyCells - 1));
    plan.labelCells = std::max(0, plan.columnCells - keyCells - plan.valueCells);
    return plan;
}

void drawOptionList(Framebuffer& target, const PanelRect& rect, const PanelMetric& metric,
                    const std::vector<PanelOption>& options, int selected,
                    const OptionListStyle& style, float alpha) {
    drawOptionListPlanned(target, rect, metric, options, selected,
                          planOptionList(options, rect, metric, style), alpha);
}

void drawOptionListPlanned(Framebuffer& target, const PanelRect& rect, const PanelMetric& metric,
                           const std::vector<PanelOption>& options, int selected,
                           const OptionListPlan& plan, float alpha) {
    if (alpha <= 0.0F || rect.empty() || options.empty()) {
        return;
    }
    if (plan.rows <= 0 || plan.columns <= 0) {
        return;
    }
    const int count = static_cast<int>(options.size());
    // THE COLUMN STRIDE IS THE PANE'S HELD HEIGHT, not ceil(count/columns).
    // That is what keeps the geometry still: a list that loses entries -- a
    // page of it, a filter, a row that got acquired -- keeps every remaining
    // row exactly where it was instead of resettling into shorter columns.
    const int stride = plan.rows;
    for (int i = 0; i < count; ++i) {
        // COLUMN-MAJOR: the printed keys read DOWN each column, so the
        // numbering runs continuously across the layout and the selection
        // model underneath stays one flat list.
        const int column = i / stride;
        const int row = i % stride;
        if (column >= plan.columns || row >= plan.rows) {
            break;
        }
        const PanelOption& option = options[static_cast<std::size_t>(i)];
        const int cell = column * plan.stride;
        const bool picked = i == selected && option.selectable;
        // A LEADED ROW is drawn as row 0 of its own one-row band, one font unit
        // below the band's top; an unleaded one is row `row` of the pane.
        // (A metric that is leaded already -- every composed page now --
        // has the unit on every row, and the list's own leading stands down.)
        const bool leaded = plan.leadedRows && metric.lead == 0;
        const int lip = std::max(1, metric.scale);
        const int bandY = rect.y + row * optionListPitch(plan, metric);
        const PanelRect at0 =
            leaded ? PanelRect{rect.x, bandY + lip, rect.w, metric.cellH()} : rect;
        const int line = leaded ? 0 : row;

        if (picked) {
            // SELECTION IS AN INVERTED FILL IN THE ENTITY'S OWN ACCENT. Not an
            // arrow, not a bracket. It spans the whole column width including
            // the value, so an affordable row and its price light up together.
            if (leaded) {
                // The whole band: the lead unit above the glyphs, the glyphs,
                // the shadow row -- and one unit to the left, for the first
                // column's strokes. The neighbours' letters stay a unit away.
                target.fillRect(rect.x + metric.widthOf(cell) - lip, bandY,
                                metric.widthOf(plan.columnCells) + lip,
                                optionListPitch(plan, metric), option.accent, alpha);
            } else {
                drawInvertedFill(target, rect, metric, cell, row, plan.columnCells, option.accent,
                                 alpha);
                // ROUND 5 (the director): a unit of fill past the value's
                // last stroke, as the label has before its first -- WINDOWED
                // sat flush on the block's right edge.
                if (!option.value.empty() && plan.valueCells > 0 &&
                    cell + plan.columnCells < metric.cellsIn(rect.w)) {
                    const int x1 = rect.x + metric.widthOf(cell + plan.columnCells);
                    const int y = rect.y + metric.heightOf(row);
                    target.fillRect(x1, metric.lead > 0 ? y : y - lip, lip,
                                    metric.cellH() + (metric.lead > 0 ? 0 : lip), option.accent,
                                    alpha);
                }
            }
        }
        int at = cell;
        if (plan.keyCells > 0) {
            if (picked) {
                drawCellTextKnockout(target, at0, metric, at, line, option.key, kInk.knockout,
                                     alpha);
            } else {
                drawCellText(target, at0, metric, at, line, option.key, kInk.key, alpha);
            }
            at += plan.keyCells;
        }
        // ROUND 5 (the player): A LABEL CUT ONLY WHEN ITS OWN ROW IS FULL. The
        // value column is sized for the list's longest value (SHOPKEEPER), and
        // a row whose value is WATCH cut "ASKOLD COLDQ.." with ten free cells
        // before it. The values keep their shared right edge; a label may run
        // on into the part of the column its own value doesn't use.
        int labelRoom = plan.labelCells;
        if (plan.valueCells > 0) {
            const int own = option.value.empty() ? 0 : cellsOf(shout(option.value)) + 2;
            labelRoom = std::max(labelRoom, plan.columnCells - plan.keyCells - own);
        }
        const std::string label = clipColumns(shout(option.label), labelRoom, metric.scale);
        if (picked) {
            drawCellTextKnockout(target, at0, metric, at, line, label, kInk.knockout, alpha);
        } else {
            const Rgb labelInk = option.labelTakesAccent
                                     ? option.accent
                                     : (option.selectable ? kInk.prose : kInk.dim);
            drawCellText(target, at0, metric, at, line, label, labelInk, alpha);
        }
        if (!option.value.empty() && plan.valueCells > 0) {
            // THE COMMON VALUE COLUMN. Right-aligned inside the column so
            // every price, key or state label in the list shares one edge --
            // and so a row that DROPS its value (because it is now owned)
            // leaves the column exactly where it was for everybody else.
            const std::string value = shout(option.value);
            const int start = std::max(at, cell + plan.columnCells - cellsOf(value));
            if (picked) {
                drawCellTextKnockout(target, at0, metric, start, line, value, kInk.knockout,
                                     alpha);
            } else {
                drawCellText(target, at0, metric, start, line, value, inkFor(option.valueInk),
                             alpha);
            }
        }
    }
}

int optionListPitch(const OptionListPlan& plan, const PanelMetric& metric) noexcept {
    return metric.cellH() + (plan.leadedRows && metric.lead == 0 ? std::max(1, metric.scale) : 0);
}

int optionListGridRows(const OptionListPlan& plan, const PanelMetric& metric) noexcept {
    const int cellH = metric.cellH();
    if (plan.rows <= 0 || cellH <= 0) {
        return std::max(0, plan.rows);
    }
    return (plan.rows * optionListPitch(plan, metric) + cellH - 1) / cellH;
}

int optionListNaturalCells(const OptionListPlan& plan, int gutterCells) noexcept {
    if (plan.columns <= 0 || plan.columnCells <= 0) {
        return 0;
    }
    // Every column at its CONTENT width -- columnCells is already that, see
    // planOptionList -- and the style's own gutter between each pair. This is
    // the width at which the spread rule has nothing left to spread.
    return plan.columns * plan.columnCells + (plan.columns - 1) * std::max(0, gutterCells);
}

int optionListAt(const PanelRect& rect, const PanelMetric& metric, const OptionListPlan& plan,
                 int count, int px, int py) noexcept {
    if (rect.empty() || plan.rows <= 0 || plan.columns <= 0 || count <= 0) {
        return -1;
    }
    // THE INVERSE OF drawOptionListPlanned, and deliberately written as the
    // same walk rather than as arithmetic solved backwards: solved backwards it
    // would be a second description of the layout, and a second description is
    // a thing that can drift. Walking the entries means the only way this can
    // disagree with what was drawn is if the loop above changes and this one
    // does not, which is one file and one review away rather than two.
    const int stride = plan.rows;
    for (int i = 0; i < count; ++i) {
        const int column = i / stride;
        const int row = i % stride;
        if (column >= plan.columns || row >= plan.rows) {
            break;
        }
        const int x0 = rect.x + metric.widthOf(column * plan.stride);
        const int y0 = rect.y + row * optionListPitch(plan, metric);
        if (px >= x0 && px < x0 + metric.widthOf(plan.columnCells) && py >= y0 &&
            py < y0 + optionListPitch(plan, metric)) {
            return i;
        }
    }
    return -1;
}

// ---------------------------------------------------------------------------
// the key grid
// ---------------------------------------------------------------------------

KeyGridPlan planKeyGrid(const std::vector<PanelOption>& keys, const PanelRect& rect,
                        const PanelMetric& metric, const KeyGridStyle& style) {
    KeyGridPlan plan;
    const int count = static_cast<int>(keys.size());
    const int cells = metric.cellsIn(rect.w);
    const int rowsAvailable = metric.rowsIn(rect.h);
    if (count <= 0 || cells <= 0 || rowsAvailable <= 0) {
        return plan;
    }
    // THE CAP IS SIZED FOR THE WIDEST KEY, so every advance is equal even when
    // one cell of the grid is `<` and another is a two-glyph label.
    int glyph = 1;
    for (const PanelOption& key : keys) {
        glyph = std::max(glyph, cellsOf(shout(key.label)));
    }
    plan.columns = std::clamp(style.columns, 1, count);
    plan.rows = (count + plan.columns - 1) / plan.columns;
    plan.strideRows = 1 + std::max(0, style.rowGapRows);

    // THE ADVANCE IS THE WIDEST THE PANE CAN AFFORD, and this is the whole
    // difference from planOptionList: the block is not stretched to the pane,
    // the pane is spent on the block until it runs out.
    //
    // WHAT GETS SQUEEZED, IN ORDER. Padding first -- a key with no air inside
    // it is still a key. Then the gap, down to nothing, because the alternative
    // at a very small window is to draw FEWER COLUMNS than the caller's cursor
    // walks, and a grid whose shape disagrees with the cursor puts the fill on
    // a different glyph than the pane names. Letters shoulder to shoulder is
    // what a terminal does when it runs out of room, and only one key is ever
    // filled, so no two fills touch.
    int pad = std::max(0, style.padCells);
    int gap = std::max(0, style.gapCells);
    const auto widthAt = [&](int p, int g) {
        return plan.columns * (glyph + 2 * p) + (plan.columns - 1) * g;
    };
    while (pad > 0 && widthAt(pad, gap) > cells) {
        --pad;
    }
    while (gap > 0 && widthAt(pad, gap) > cells) {
        --gap;
    }
    plan.padCells = pad;
    plan.capCells = glyph + 2 * pad;
    plan.strideCells = plan.capCells + gap;
    plan.usable = widthAt(pad, gap) <= cells &&
                  (plan.rows - 1) * plan.strideRows + 1 <= rowsAvailable;
    return plan;
}

void drawKeyGrid(Framebuffer& target, const PanelRect& rect, const PanelMetric& metric,
                 const std::vector<PanelOption>& keys, int selected, const KeyGridPlan& plan,
                 float alpha) {
    if (alpha <= 0.0F || rect.empty() || keys.empty() || !plan.usable) {
        return;
    }
    const int count = static_cast<int>(keys.size());
    for (int i = 0; i < count; ++i) {
        // ROW-MAJOR: reading order is draw order. See KeyGridStyle's header.
        const int row = i / plan.columns;
        const int column = i % plan.columns;
        if (row >= plan.rows) {
            break;
        }
        const PanelOption& key = keys[static_cast<std::size_t>(i)];
        const int cell = column * plan.strideCells;
        const int gridRow = row * plan.strideRows;
        const bool picked = i == selected && key.selectable;
        if (picked) {
            // SELECTION IS AN INVERTED FILL IN THE ENTITY'S OWN ACCENT, and it
            // spans the whole cap rather than the one glyph, which is what
            // makes a pressed key read as a key.
            // With a gap row between the caps there is a free unit above
            // the cap, so it takes the padded block and its letter keeps its
            // top stroke; packed caps keep the plain one.
            if (plan.strideRows > 1) {
                drawInvertedFillPadded(target, rect, metric, cell, gridRow, plan.capCells,
                                       key.accent, alpha);
            } else {
                drawInvertedFill(target, rect, metric, cell, gridRow, plan.capCells, key.accent,
                                 alpha);
            }
            drawCellTextKnockout(target, rect, metric, cell + plan.padCells, gridRow, key.label,
                                 kInk.knockout, alpha);
        } else {
            const Rgb glyphInk =
                key.labelTakesAccent ? key.accent : (key.selectable ? kInk.prose : kInk.dim);
            drawCellText(target, rect, metric, cell + plan.padCells, gridRow, key.label, glyphInk,
                         alpha);
        }
    }
}

int keyGridAt(const PanelRect& rect, const PanelMetric& metric, const KeyGridPlan& plan, int count,
              int px, int py) noexcept {
    if (rect.empty() || count <= 0 || !plan.usable) {
        return -1;
    }
    // The same walk as the drawing, for the same reason optionListAt is: solved
    // backwards it would be a second description of the layout.
    for (int i = 0; i < count; ++i) {
        const int row = i / plan.columns;
        const int column = i % plan.columns;
        if (row >= plan.rows) {
            break;
        }
        const int x0 = rect.x + metric.widthOf(column * plan.strideCells);
        const int y0 = rect.y + metric.heightOf(row * plan.strideRows);
        // The click target is the cap PLUS its gap, so the cell between two
        // keys belongs to the key on its left rather than to nothing -- a
        // one-cell dead lane between every pair of keys is a mouse that misses.
        if (px >= x0 && px < x0 + metric.widthOf(plan.strideCells) && py >= y0 &&
            py < y0 + metric.heightOf(plan.strideRows)) {
            return i;
        }
    }
    return -1;
}

int keyGridNaturalCells(const KeyGridPlan& plan) noexcept {
    if (!plan.usable || plan.columns <= 0) {
        return 0;
    }
    // The block ends where its last cap ends: columns strides minus the one
    // trailing gap that has no key after it.
    return plan.columns * plan.strideCells - (plan.strideCells - plan.capCells);
}

// ---------------------------------------------------------------------------
// the block list
// ---------------------------------------------------------------------------

std::vector<OptionBlock> planOptionBlocks(const std::vector<PanelOption>& options,
                                          const PanelRect& rect, const PanelMetric& metric,
                                          const OptionBlockStyle& style) {
    std::vector<OptionBlock> out;
    out.reserve(options.size());
    const int cells = metric.cellsIn(rect.w);
    const int rows = metric.rowsIn(rect.h);
    if (cells <= 0 || rows <= 0) {
        out.resize(options.size());
        return out;
    }
    int keyCells = 0;
    if (style.showKeys) {
        for (const PanelOption& option : options) {
            keyCells = std::max(keyCells, cellsOf(option.key));
        }
        if (keyCells > 0) {
            keyCells += 1;
        }
    }
    const int textCells = std::max(1, cells - keyCells);
    int y = rect.y;
    // ONCE ONE ENTRY DOES NOT FIT, NOTHING AFTER IT DOES EITHER -- and that is a
    // rule about ORDER, not about space. Letting a shorter entry further down
    // the list jump into the gap a long one could not use would print entry 3
    // above entry 2, which makes the printed numbers a lie and makes the
    // selection model and the screen disagree about what "the next one down"
    // means. The list stops where it stops.
    bool stopped = false;
    for (const PanelOption& option : options) {
        OptionBlock block;
        block.lines = wrapText(shout(option.label), static_cast<std::size_t>(textCells));
        if (block.lines.empty()) {
            block.lines.push_back(std::string{});
        }
        const int want = std::max(static_cast<int>(block.lines.size()), std::max(1, style.minRows));
        const int roomRows = metric.rowsIn(rect.y + metric.heightOf(rows) - y);
        if (stopped || roomRows < want) {
            stopped = true;
            // DOES NOT FIT: handed back with rows == 0 rather than squeezed or
            // dropped. A half-drawn answer is worse than an absent one, and the
            // index has to survive either way so the caller's cursor and this
            // vector cannot disagree about what entry 4 is.
            block.rows = 0;
            out.push_back(std::move(block));
            continue;
        }
        block.rows = want;
        block.rect = PanelRect{rect.x, y, rect.w, metric.heightOf(want)};
        y += metric.heightOf(want + std::max(0, style.gapRows));
        out.push_back(std::move(block));
    }
    return out;
}

void drawOptionBlocks(Framebuffer& target, const PanelRect& rect, const PanelMetric& metric,
                      const std::vector<PanelOption>& options, int selected,
                      const OptionBlockStyle& style, float alpha) {
    if (alpha <= 0.0F || rect.empty() || options.empty()) {
        return;
    }
    const std::vector<OptionBlock> blocks = planOptionBlocks(options, rect, metric, style);
    const int cells = metric.cellsIn(rect.w);
    int keyCells = 0;
    if (style.showKeys) {
        for (const PanelOption& option : options) {
            keyCells = std::max(keyCells, cellsOf(option.key));
        }
        if (keyCells > 0) {
            keyCells += 1;
        }
    }
    for (std::size_t i = 0; i < blocks.size(); ++i) {
        const OptionBlock& block = blocks[i];
        if (block.rows <= 0) {
            continue;
        }
        const PanelOption& option = options[i];
        const bool picked = static_cast<int>(i) == selected && option.selectable;
        if (picked) {
            // THE SAME INVERTED FILL, AT BLOCK SCALE. The selection idiom does
            // not change because the entry got longer -- it spans every row the
            // answer wrapped to, so a three-line answer is as unmistakably
            // picked as a one-line one.
            for (int r = 0; r < block.rows; ++r) {
                // With a gap row between blocks there is a free unit above the
                // first line, so the padded block gives its letters their top
                // strokes; each later line's lip lands on the line above's own
                // fill.
                if (style.gapRows > 0) {
                    drawInvertedFillPadded(target, block.rect, metric, 0, r, cells,
                                           option.accent, alpha);
                } else {
                    drawInvertedFill(target, block.rect, metric, 0, r, cells, option.accent,
                                     alpha);
                }
            }
        }
        const Rgb labelInk = picked ? kInk.knockout
                                    : (option.labelTakesAccent
                                           ? option.accent
                                           : (option.selectable ? kInk.prose : kInk.dim));
        if (keyCells > 0 && !option.key.empty()) {
            if (picked) {
                drawCellTextKnockout(target, block.rect, metric, 0, 0, option.key, kInk.knockout,
                                     alpha);
            } else {
                drawCellText(target, block.rect, metric, 0, 0, option.key, kInk.key, alpha);
            }
        }
        for (int r = 0; r < block.rows && r < static_cast<int>(block.lines.size()); ++r) {
            if (picked) {
                drawCellTextKnockout(target, block.rect, metric, keyCells, r, block.lines[
                                         static_cast<std::size_t>(r)], labelInk, alpha);
            } else {
                drawCellText(target, block.rect, metric, keyCells, r,
                             block.lines[static_cast<std::size_t>(r)], labelInk, alpha);
            }
        }
        if (!option.value.empty()) {
            const std::string value = shout(option.value);
            if (picked) {
                drawCellTextRight(target, block.rect, metric, 0, 0, value, kInk.knockout, alpha);
            } else {
                drawCellTextRight(target, block.rect, metric, 0, 0, value, inkFor(option.valueInk),
                                  alpha);
            }
        }
    }
}

int optionBlockAt(const std::vector<OptionBlock>& blocks, int px, int py) noexcept {
    for (std::size_t i = 0; i < blocks.size(); ++i) {
        const OptionBlock& block = blocks[i];
        if (block.rows <= 0 || block.rect.empty()) {
            continue;
        }
        if (px >= block.rect.x && px < block.rect.right() && py >= block.rect.y &&
            py < block.rect.bottom()) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

// ---------------------------------------------------------------------------
// bars
// ---------------------------------------------------------------------------

int drawBars(Framebuffer& target, const PanelRect& rect, const PanelMetric& metric,
             const std::vector<PanelBar>& bars, int barCells, float alpha) {
    if (alpha <= 0.0F || rect.empty() || bars.empty()) {
        return 0;
    }
    const int cells = metric.cellsIn(rect.w);
    const int rows = metric.rowsIn(rect.h);
    if (cells <= 0 || rows <= 0) {
        return 0;
    }
    int labelCells = 0;
    int valueCells = 0;
    for (const PanelBar& bar : bars) {
        labelCells = std::max(labelCells, cellsOf(shout(bar.label)));
        valueCells = std::max(valueCells, cellsOf(shout(bar.value)));
    }
    labelCells += 1;
    if (valueCells > 0) {
        valueCells += 1;
    }
    // The bar gets what is left, never less than three cells and never more
    // than it was asked for -- so the same block reads at 320x180 and does not
    // sprawl into a runway at 1920x1080.
    const int wide = std::clamp(cells - labelCells - valueCells, 0, std::max(0, barCells));
    int used = 0;
    for (const PanelBar& bar : bars) {
        if (used >= rows) {
            break;
        }
        drawCellText(target, rect, metric, 0, used, shout(bar.label), kInk.prose, alpha);
        if (wide > 0) {
            const int total = std::max(1, static_cast<int>(bar.total));
            const int filled = std::clamp(
                static_cast<int>((static_cast<std::int64_t>(bar.filled) * wide + total - 1) /
                                 total),
                0, wide);
            const int y = rect.y + metric.heightOf(used);
            // FILLED: a solid block run in the bar's own colour, one pixel of
            // air between cells so it reads as a run of blocks rather than one
            // long slab -- the reference's `████` and not a progress bar.
            for (int i = 0; i < filled; ++i) {
                const int x = rect.x + metric.widthOf(labelCells + i);
                target.fillRect(x, y + metric.scale, metric.cellW() - metric.scale,
                                metric.cellH() - 3 * metric.scale, bar.accent, alpha);
            }
            // REMAINDER: the dotted track, never an empty gap. Same instinct as
            // the stippled panel grounds -- emptiness is textured.
            if (filled < wide) {
                const PanelRect track{rect.x + metric.widthOf(labelCells + filled), y,
                                      metric.widthOf(wide - filled), metric.cellH()};
                drawStipple(target, track, metric, kInk.rule, 0.55F * alpha);
            }
        }
        if (!bar.value.empty()) {
            drawCellText(target, rect, metric, labelCells + wide + 1, used, shout(bar.value),
                         kInk.number, alpha);
        }
        ++used;
    }
    return used;
}

// ---------------------------------------------------------------------------
// aligned key/value rows
// ---------------------------------------------------------------------------

int factValueColumn(const std::vector<PanelFact>& facts, const PanelRect& rect,
                    const PanelMetric& metric) {
    int longest = 0;
    for (const PanelFact& fact : facts) {
        longest = std::max(longest, cellsOf(fact.label));
    }
    const int cells = metric.cellsIn(rect.w);
    // Two cells of air after the longest label, and never past half the pane,
    // however long one label gets -- a single runaway label must not push
    // every value on the screen to the right margin.
    return std::clamp(longest + 2, 0, std::max(0, cells / 2));
}

void drawFacts(Framebuffer& target, const PanelRect& rect, const PanelMetric& metric,
               const std::vector<PanelFact>& facts, int valueColumn, float alpha) {
    if (alpha <= 0.0F || rect.empty() || facts.empty()) {
        return;
    }
    const int column = valueColumn >= 0 ? valueColumn : factValueColumn(facts, rect, metric);
    const int rows = metric.rowsIn(rect.h);
    for (std::size_t i = 0; i < facts.size(); ++i) {
        const int row = static_cast<int>(i);
        if (row >= rows) {
            break;
        }
        // THE LABEL NEVER REACHES ITS OWN VALUE. factValueColumn clamps the
        // column to half the pane so one runaway label cannot push every value
        // on screen to the margin -- but when that clamp BITES, the label it
        // clamped for is longer than the column it was clamped to, and the two
        // print into each other. The map page's People view found it: a
        // fifteen-glyph name in a thirty-three-cell pane rendered as "GERTA
        // SALTCOTTEBARTENDER", one word made of two facts
        // (docs/frames/map/after-people-960.png, first version).
        //
        // Only when there IS a value: a fact with an empty value has the whole
        // row and is welcome to it.
        const std::string_view label = facts[i].label;
        drawCellText(target, rect, metric, 0, row,
                     facts[i].value.empty() ? label
                                            : clipToWidth(label, metric.widthOf(column - 1),
                                                          metric.scale),
                     kInk.dim, alpha);
        drawCellText(target, rect, metric, column, row, facts[i].value, inkFor(facts[i].valueInk),
                     alpha);
    }
}

// ---------------------------------------------------------------------------
// prose, effects and the bullet hierarchy
// ---------------------------------------------------------------------------

namespace {

/// Greedy word wrap with a HANGING INDENT: the first line gets `firstCells`
/// (what the effect's name left of it) and every line after gets `restCells`.
///
/// dialogue_view.cpp's wrapText() is the same algorithm at one width and is
/// still what the breadcrumb uses; it cannot express "the first line is
/// shorter", which is the whole shape of a `• Name: body...` effect. A word
/// longer than the column has nowhere to break and is cut rather than allowed
/// to run out of the pane.
[[nodiscard]] std::vector<std::string> wrapHanging(const std::string& text, int firstCells,
                                                   int restCells) {
    std::vector<std::string> out;
    if (restCells <= 0) {
        return out;
    }
    int width = firstCells;
    if (width <= 0) {
        // The name filled its own row. The body starts on the next one, and
        // the empty first line is what spends the row the name is on.
        out.emplace_back();
        width = restCells;
    }
    std::string current;
    std::size_t at = 0;
    while (at < text.size()) {
        std::size_t end = text.find(' ', at);
        if (end == std::string::npos) {
            end = text.size();
        }
        const std::string word = text.substr(at, end - at);
        std::size_t next = end;
        while (next < text.size() && text[next] == ' ') {
            ++next;
        }
        if (word.empty()) {
            at = next;
            continue;
        }
        if (current.empty()) {
            if (static_cast<int>(word.size()) <= width) {
                current = word;
            } else {
                out.push_back(word.substr(0, static_cast<std::size_t>(width)));
                at += static_cast<std::size_t>(width);
                width = restCells;
                continue;
            }
        } else if (static_cast<int>(current.size() + 1 + word.size()) <= width) {
            current += ' ';
            current += word;
        } else {
            out.push_back(current);
            current.clear();
            width = restCells;
            continue;
        }
        at = next;
    }
    if (!current.empty()) {
        out.push_back(current);
    }
    return out;
}

}  // namespace

namespace {

/// Tall enough that measureProse() is never the thing that truncates a block:
/// a detail pane is tens of rows and this is thousands.
inline constexpr int kProseMeasureCeiling = 4096;

/// ONE WALK, DRAWN OR MERELY COUNTED.
///
/// measureProse() and drawProse() are the same function with the framebuffer
/// made optional, for the reason creation_page.cpp's own handoff gives about
/// optionListAt: a measurement written as a second description of a layout IS a
/// second description, and a second description drifts. A caller that needs to
/// know how tall a block will be before it decides where to put it -- which is
/// what pinning a consequence block above a commit verb needs -- gets the
/// answer off the identical walk that will draw it.
int walkProse(Framebuffer* target, const PanelRect& rect, const PanelMetric& metric,
              const std::vector<PanelLine>& lines, float alpha, int maxRows) {
    if (alpha <= 0.0F || rect.w <= 0) {
        return 0;
    }
    const int cells = metric.cellsIn(rect.w);
    if (cells <= 0 || maxRows <= 0) {
        return 0;
    }
    int used = 0;
    for (const PanelLine& line : lines) {
        if (used >= maxRows) {
            break;
        }
        // The bullet hangs in its own column and the wrapped continuation
        // indents under the TEXT, not under the bullet -- which is what makes
        // a two-line effect read as one item rather than as two.
        const int indent = line.bullet == Bullet::None ? 0 : (line.bullet == Bullet::Ring ? 6 : 2);
        const int textCells = std::max(1, cells - indent);
        const std::string body = shout(line.body);
        const std::string name = shout(line.name);

        if (line.bullet != Bullet::None && target != nullptr) {
            drawMotif(*target, rect.x + (indent - 2) * metric.cellW(),
                      rect.y + used * metric.cellH(),
                      line.bullet == Bullet::Ring ? Motif::Ring : Motif::Dot,
                      line.bullet == Bullet::Ring ? kInk.dim : line.nameInk, alpha, metric.scale);
        }
        // FLAVOUR -> NAMED EFFECT -> NUMBER, and the colour does the sorting.
        // The name is laid first at its own accent and the body wraps into
        // whatever it left of the first line, then to the full text column
        // after that: a hanging indent, so a named effect reads as one item.
        int nameCells = 0;
        if (!name.empty()) {
            // MEASURED THE SAME WAY IT IS DRAWN: cellsOf clamped to the text
            // column is exactly what drawCellText returns, and a name longer
            // than its own column has already spent the row either way.
            nameCells = (target != nullptr ? drawCellText(*target, rect, metric, indent, used,
                                                          name, line.nameInk, alpha)
                                           : std::min(cellsOf(name), textCells)) +
                        1;
        }
        if (body.empty()) {
            ++used;
            continue;
        }
        // A name that leaves fewer than four cells of its own row is treated as
        // having filled it: two-glyph fragments of the next word hanging off the
        // end of a label read as a rendering fault, not as a wrap.
        const int room = textCells - nameCells;
        const int firstCells = room >= 4 ? room : 0;
        const std::vector<std::string> wrapped =
            wrapHanging(body, firstCells, textCells);
        for (std::size_t w = 0; w < wrapped.size(); ++w) {
            if (used >= maxRows) {
                break;
            }
            const int cell = w == 0 ? indent + nameCells : indent;
            if (target != nullptr) {
                drawCellText(*target, rect, metric, cell, used, wrapped[w], inkFor(line.bodyInk),
                             alpha);
            }
            ++used;
        }
        // A name with nothing left of its own row to wrap into still spent
        // that row.
        if (wrapped.empty()) {
            ++used;
        }
    }
    return used;
}

}  // namespace

int drawProse(Framebuffer& target, const PanelRect& rect, const PanelMetric& metric,
              const std::vector<PanelLine>& lines, float alpha) {
    if (rect.empty()) {
        return 0;
    }
    return walkProse(&target, rect, metric, lines, alpha, metric.rowsIn(rect.h));
}

int measureProse(const PanelRect& rect, const PanelMetric& metric,
                 const std::vector<PanelLine>& lines) {
    // THE WIDTH DECIDES THE WRAP AND THE HEIGHT IS DELIBERATELY IGNORED: the
    // question this answers is "how tall does this block WANT to be", which is
    // what a caller asks before it decides how much room to give it.
    return walkProse(nullptr, rect, metric, lines, 1.0F, kProseMeasureCeiling);
}

// ---------------------------------------------------------------------------
// the master/detail split
// ---------------------------------------------------------------------------

MasterDetail splitMasterDetail(const PanelRect& interior, const PanelMetric& metric,
                               int masterShare, int minMasterCells, int minDetailCells) {
    MasterDetail out;
    const int cells = metric.cellsIn(interior.w);
    // The divider itself costs a cell, and a cell of air either side of it, so
    // no text ever touches the flicker column.
    const int chrome = 3;
    int master = std::clamp(cells * std::clamp(masterShare, 1, 66) / 100, minMasterCells,
                            std::max(minMasterCells, cells * 2 / 3));
    if (cells - master - chrome < minDetailCells || master + chrome >= cells) {
        // THE HONEST ANSWER AT A SMALL WINDOW is one pane, not two too thin to
        // read. A caller composes its fallback off `split` rather than guessing
        // a pixel breakpoint of its own.
        out.master = interior;
        out.detail = PanelRect{interior.x, interior.y, 0, interior.h};
        out.dividerCell = 0;
        out.split = false;
        return out;
    }
    out.master = PanelRect{interior.x, interior.y, metric.widthOf(master), interior.h};
    out.dividerCell = master + 1;
    const int detailCell = out.dividerCell + 1;
    out.detail = PanelRect{interior.x + metric.widthOf(detailCell), interior.y,
                           metric.widthOf(cells - detailCell), interior.h};
    out.split = true;
    return out;
}

int masterDetailCellsFor(int masterShare, int minMasterCells, int masterCells,
                         int detailCells) noexcept {
    const int share = std::clamp(masterShare, 1, 66);
    const int master = std::max(masterCells, std::max(1, minMasterCells));
    const int detail = std::max(1, detailCells);
    // The closed form, both constraints at once: enough interior that the
    // share's slice reaches the master's content, and enough that what the
    // share does NOT take still covers the detail and the 3 cells of divider
    // chrome.
    int cells = std::max((master * 100 + share - 1) / share,
                         ((detail + 3) * 100 + (100 - share) - 1) / (100 - share));
    cells = std::max(cells, master + 3 + detail);
    // AND THEN THE REAL CLAMP GETS THE LAST WORD. splitMasterDetail floors the
    // master at minMasterCells and caps it at two thirds, and integer division
    // rounds -- so rather than restating that arithmetic as inequalities (a
    // second description, which drifts), walk it forward until both halves
    // hold. Terminates in a handful of steps: each added cell goes somewhere.
    for (int guard = 0; guard < 200; ++guard) {
        const int slice = std::clamp(cells * share / 100, minMasterCells,
                                     std::max(minMasterCells, cells * 2 / 3));
        if (slice >= master && cells - slice - 3 >= detail) {
            break;
        }
        ++cells;
    }
    return cells;
}

int panelHeldDetailCells(int masterShare, int minMasterCells) noexcept {
    // splitMasterDetail's own slice arithmetic at the narrowest full-width
    // interior -- the same walk, not a second description of it.
    const int interior = kPanelNarrowestFullInteriorCells;
    const int share = std::clamp(masterShare, 1, 66);
    const int minMaster = std::max(1, minMasterCells);
    const int slice = std::clamp(interior * share / 100, minMaster,
                                 std::max(minMaster, interior * 2 / 3));
    return std::max(1, interior - slice - 3);
}

void drawCommitVerb(Framebuffer& target, const PanelRect& pane, const PanelMetric& metric,
                    std::string_view verb, std::string_view cost, const Rgb& accent, float alpha) {
    if (alpha <= 0.0F || pane.empty() || verb.empty()) {
        return;
    }
    const int rows = metric.rowsIn(pane.h);
    if (rows <= 0) {
        return;
    }
    // THE LAST ROW OF THE PANE, always -- so it holds still while the cursor
    // moves between entries whose detail runs a different number of lines.
    const int row = rows - 1;
    const int cells = metric.cellsIn(pane.w);
    const int want = cellsOf(verb) + 1 + cellsOf(cost);
    if (!cost.empty() && want > cells && row > 0) {
        // THE RESTATEMENT GOES ABOVE THE VERB RATHER THAN GETTING CUT. The
        // point of restating a cost on the commit line is that the player reads
        // it before they press; "(TAKES IT OFF WHATEV.." does not do that job.
        // The VERB stays on the last row either way, which is the part that
        // must not move.
        drawCellText(target, pane, metric, 0, row - 1, cost, panelInk().number, alpha);
        drawCellText(target, pane, metric, 0, row, verb, accent, alpha);
        return;
    }
    const int wide = drawCellText(target, pane, metric, 0, row, verb, accent, alpha);
    if (!cost.empty()) {
        drawCellText(target, pane, metric, wide + 1, row, cost, panelInk().number, alpha);
    }
}

void drawCommitPulse(Framebuffer& target, const PanelRect& pane, const PanelMetric& metric,
                     std::string_view verb, std::string_view cost, const Rgb& accent, float alpha,
                     float pulse) {
    if (pulse <= 0.0F || alpha <= 0.0F || pane.empty() || verb.empty()) {
        return;
    }
    const int rows = metric.rowsIn(pane.h);
    if (rows <= 0) {
        return;
    }
    // THE SAME PLACEMENT WALK drawCommitVerb makes, so the flash lands exactly
    // on the row the verb holds -- including the moved-restatement case, where
    // the flash covers the verb's row only (the cost above it is information,
    // not the act).
    const int row = rows - 1;
    const int cells = metric.cellsIn(pane.w);
    const int want = cellsOf(verb) + 1 + cellsOf(cost);
    const bool stacked = !cost.empty() && want > cells && row > 0;
    const int fillCells = std::min(cells, stacked ? cellsOf(verb) + 1 : want + 1);
    const float lit = alpha * std::min(1.0F, pulse);
    drawInvertedFillPadded(target, pane, metric, 0, row, fillCells, accent, lit);
    drawCellTextKnockout(target, pane, metric, 0, row, verb, panelInk().knockout, lit);
    if (!stacked && !cost.empty()) {
        drawCellTextKnockout(target, pane, metric, cellsOf(verb) + 1, row, cost,
                             panelInk().knockout, lit);
    }
}

}  // namespace granadad::render
