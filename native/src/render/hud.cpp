#include "granadad/render/hud.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include "granadad/sim/angle.hpp"

namespace granadad::render {

namespace {

/// A 4x6 pixel font, one bit per pixel, rows top to bottom, bit 3 leftmost.
/// Digits, capitals and the handful of punctuation the HUD needs. Chunky on
/// purpose: this is meant to read at 640x360 upscaled with nearest neighbour.
struct Glyph {
    char code;
    std::array<std::uint8_t, 6> rows;
};

constexpr Glyph kGlyphs[] = {
    {' ', {0x0, 0x0, 0x0, 0x0, 0x0, 0x0}}, {'0', {0x6, 0x9, 0xB, 0xD, 0x9, 0x6}},
    {'1', {0x2, 0x6, 0x2, 0x2, 0x2, 0x7}}, {'2', {0x6, 0x9, 0x1, 0x2, 0x4, 0xF}},
    {'3', {0xE, 0x1, 0x6, 0x1, 0x1, 0xE}}, {'4', {0x2, 0x6, 0xA, 0xF, 0x2, 0x2}},
    {'5', {0xF, 0x8, 0xE, 0x1, 0x9, 0x6}}, {'6', {0x6, 0x8, 0xE, 0x9, 0x9, 0x6}},
    {'7', {0xF, 0x1, 0x2, 0x4, 0x4, 0x4}}, {'8', {0x6, 0x9, 0x6, 0x9, 0x9, 0x6}},
    {'9', {0x6, 0x9, 0x9, 0x7, 0x1, 0x6}}, {'A', {0x6, 0x9, 0x9, 0xF, 0x9, 0x9}},
    {'B', {0xE, 0x9, 0xE, 0x9, 0x9, 0xE}}, {'C', {0x6, 0x9, 0x8, 0x8, 0x9, 0x6}},
    {'D', {0xE, 0x9, 0x9, 0x9, 0x9, 0xE}}, {'E', {0xF, 0x8, 0xE, 0x8, 0x8, 0xF}},
    {'F', {0xF, 0x8, 0xE, 0x8, 0x8, 0x8}}, {'G', {0x6, 0x9, 0x8, 0xB, 0x9, 0x7}},
    {'H', {0x9, 0x9, 0xF, 0x9, 0x9, 0x9}}, {'I', {0xE, 0x4, 0x4, 0x4, 0x4, 0xE}},
    {'J', {0x1, 0x1, 0x1, 0x1, 0x9, 0x6}}, {'K', {0x9, 0xA, 0xC, 0xC, 0xA, 0x9}},
    {'L', {0x8, 0x8, 0x8, 0x8, 0x8, 0xF}}, {'M', {0x9, 0xF, 0xF, 0x9, 0x9, 0x9}},
    {'N', {0x9, 0xD, 0xF, 0xB, 0x9, 0x9}}, {'O', {0x6, 0x9, 0x9, 0x9, 0x9, 0x6}},
    {'P', {0xE, 0x9, 0xE, 0x8, 0x8, 0x8}}, {'Q', {0x6, 0x9, 0x9, 0xB, 0xA, 0x5}},
    {'R', {0xE, 0x9, 0xE, 0xC, 0xA, 0x9}}, {'S', {0x7, 0x8, 0x6, 0x1, 0x1, 0xE}},
    {'T', {0xF, 0x4, 0x4, 0x4, 0x4, 0x4}}, {'U', {0x9, 0x9, 0x9, 0x9, 0x9, 0x6}},
    {'V', {0x9, 0x9, 0x9, 0x9, 0x6, 0x6}}, {'W', {0x9, 0x9, 0x9, 0xF, 0xF, 0x9}},
    {'X', {0x9, 0x9, 0x6, 0x6, 0x9, 0x9}}, {'Y', {0x9, 0x9, 0x6, 0x4, 0x4, 0x4}},
    {'Z', {0xF, 0x1, 0x2, 0x4, 0x8, 0xF}}, {'-', {0x0, 0x0, 0xF, 0x0, 0x0, 0x0}},
    {'.', {0x0, 0x0, 0x0, 0x0, 0x0, 0x4}}, {':', {0x0, 0x4, 0x0, 0x0, 0x4, 0x0}},
    {'/', {0x1, 0x1, 0x2, 0x4, 0x8, 0x8}}, {'%', {0x9, 0x1, 0x2, 0x4, 0x8, 0x9}},
    // S3. The authored barks are prose, not HUD labels: they are full of
    // apostrophes, commas, questions and parenthetical stage directions. Every
    // one of those used to advance the cursor and draw nothing, so
    // "You've got sand, showing that face at the ropes." came out as a line
    // with holes in it. These are the characters content/raws/barks/barks.json
    // actually uses, and nothing else.
    {',', {0x0, 0x0, 0x0, 0x0, 0x4, 0x8}}, {'\'', {0x4, 0x4, 0x0, 0x0, 0x0, 0x0}},
    {'!', {0x4, 0x4, 0x4, 0x4, 0x0, 0x4}}, {'?', {0x6, 0x9, 0x1, 0x2, 0x0, 0x2}},
    {'(', {0x2, 0x4, 0x4, 0x4, 0x4, 0x2}}, {')', {0x4, 0x2, 0x2, 0x2, 0x2, 0x4}},
    {';', {0x0, 0x4, 0x0, 0x0, 0x4, 0x8}}, {'"', {0xA, 0xA, 0x0, 0x0, 0x0, 0x0}},
    {'+', {0x0, 0x4, 0xE, 0x4, 0x0, 0x0}}, {'>', {0x8, 0x4, 0x2, 0x2, 0x4, 0x8}},
    {'<', {0x2, 0x4, 0x8, 0x8, 0x4, 0x2}}, {'*', {0x0, 0xA, 0x4, 0xA, 0x0, 0x0}},
    // THE KEYCAP MOTIFS (UI-EA-SPEC sec. 5), IN THE FONT ITSELF -- the six
    // sentinel bytes controls.hpp declares (kMotifReturn .. kMotifDPad), the
    // same 4x6 bitmaps panel.cpp's border-motif table draws. They used to be
    // overlaid by the panel drawers only, so every HUD row that prints a
    // prompt through drawText -- the opening band, the case plate, the tutor
    // toast -- left a BLANK where a pad's D-pad cross should be. Nine and the
    // sticks: one font, every drawer, no second channel to keep in step.
    {'\x01', {0x0, 0x1, 0x5, 0xF, 0x4, 0x0}},  // the return hook (ENTER)
    {'\x02', {0x0, 0x6, 0xF, 0xF, 0x0, 0x0}},  // arrowhead up
    {'\x03', {0x0, 0xF, 0xF, 0x6, 0x0, 0x0}},  // arrowhead down
    {'\x04', {0x0, 0x3, 0xF, 0x3, 0x0, 0x0}},  // arrowhead left
    {'\x05', {0x0, 0xC, 0xF, 0xC, 0x0, 0x0}},  // arrowhead right
    {'\x06', {0x0, 0x6, 0xF, 0xF, 0x6, 0x0}},  // the d-pad cross
};

constexpr int kGlyphW = 4;
constexpr int kGlyphH = 6;
constexpr int kGlyphAdvance = 5;

[[nodiscard]] const Glyph* glyphFor(char c) noexcept {
    // PHASE 15+ (LANE T): one table of 256, built once, instead of a walk of
    // the whole font for every character of every page every frame. Same
    // answer as the walk it replaces: the first glyph with that code.
    static const std::array<const Glyph*, 256> table = [] {
        std::array<const Glyph*, 256> out{};
        for (int code = 0; code < 256; ++code) {
            const char ch = static_cast<char>(code);
            const char upper = (ch >= 'a' && ch <= 'z') ? static_cast<char>(ch - 'a' + 'A') : ch;
            for (const Glyph& glyph : kGlyphs) {
                if (glyph.code == upper) {
                    out[static_cast<std::size_t>(code)] = &glyph;
                    break;
                }
            }
        }
        return out;
    }();
    return table[static_cast<unsigned char>(c)];
}

constexpr Rgb kInk{0.90F, 0.87F, 0.78F};
constexpr Rgb kShadow{0.02F, 0.02F, 0.03F};
// HARDENING PASS. THREE STOPS, NOT ONE. A fixed red bar reads identically at
// 100 HP and at 4 -- the near-universal genre convention (Barony included) is
// a bar that goes red before the number does, so a glance at the corner
// answers "am I in danger" without reading the segment count. kHealthLow is
// the ORIGINAL fixed colour this pass replaces, kept as the near-death end of
// the gradient rather than invented fresh, so a nearly-dead player still sees
// the same red this HUD has always shipped.
constexpr Rgb kHealthFull{0.30F, 0.62F, 0.20F};
constexpr Rgb kHealthMid{0.82F, 0.68F, 0.16F};
constexpr Rgb kHealthLow{0.72F, 0.16F, 0.14F};
constexpr Rgb kHealthBack{0.10F, 0.06F, 0.06F};
constexpr Rgb kFrame{0.55F, 0.50F, 0.40F};

/// Green above half health, ambering through yellow at half, reddening into
/// kHealthLow as the segments run out -- see the constants' own note above.
/// `fraction` is clamped here rather than trusted, so a caller passing a
/// stale health/healthMax pair (healthMax 0, health negative) still gets a
/// legal colour instead of extrapolating off the end of the gradient.
[[nodiscard]] Rgb healthColor(float fraction) noexcept {
    fraction = std::clamp(fraction, 0.0F, 1.0F);
    const auto lerp = [](float a, float b, float t) { return a + (b - a) * t; };
    if (fraction >= 0.5F) {
        const float t = (fraction - 0.5F) / 0.5F;
        return Rgb{lerp(kHealthMid.r, kHealthFull.r, t), lerp(kHealthMid.g, kHealthFull.g, t),
                   lerp(kHealthMid.b, kHealthFull.b, t)};
    }
    const float t = fraction / 0.5F;
    return Rgb{lerp(kHealthLow.r, kHealthMid.r, t), lerp(kHealthLow.g, kHealthMid.g, t),
               lerp(kHealthLow.b, kHealthMid.b, t)};
}

/// A drawn row is six glyph rows plus the one-pixel drop shadow under them.
[[nodiscard]] constexpr int rowHeight(int scale) noexcept { return (kGlyphH + 1) * scale; }

/// THE MINOR REGISTER IS SIZED SO THAT A BIGGER WINDOW NEVER SHOWS LESS.
///
/// hudMinorScale used to be hudScale(height) - 1: one step under the glance
/// register, which read as a hierarchy and WAS one, but the flat -1 made the
/// minor cell grow a little faster than the frame -- (height/180 - 1)/height
/// climbs towards 1/180 from below as the height grows -- so at a fixed aspect
/// ratio the number of cells across every terminal-register page FELL as the
/// window grew, for ever: 640x360 dealt 128 cells, 960x540 96, 1280x720 85,
/// 1920x1080 76, 2560x1440 73, and the chart tile that fits MISSION OF THE
/// FLA. at 1600x900 truncated to MISSION OF THE. at 2560x1440 (the kitfix's
/// own finding, docs/frames/kit/README.md). The panel vocabulary had learnt
/// to live with it -- kPanelNarrowestFullInteriorCells, casebook_page.cpp's
/// kMasterShare -- but "more monitor, less text" is not a thing to live with.
///
/// TWO DIVISORS, NO OFFSET, THE SMALLER WINS. The minor cell is the frame
/// height over 240 or the frame width over 425, whichever is less, floored to
/// a whole unit. Floored means the scale is never more than width/425, so the
/// cells across any window at least 425 px wide are never fewer than 85 --
/// 425 is five units a cell times 1280x720's own 85, the size the register
/// was judged at (3 = 720/240 = 1280/425) -- at ANY aspect. The first cut of
/// this pass keyed the register off the height alone, and both critics
/// caught 16:10 at once: 1920x1200 dealt the old 76 and the chart read
/// MISSION OF THE. again, on the aspect the owner's own display is. With
/// both axes it deals 96 there, 1680x1050 112, 2560x1600 85, 1024x768 (4:3)
/// 102, 2560x1080 (21:9) 128. At 16:9 the height term binds (width/425 is
/// always the larger there), so the four smaller capture sizes are
/// untouched: 320x180 and 640x360 stay at 1, 960x540 at 2, 1280x720 at 3,
/// and everything pinned there stays pinned; 1920x1080 goes from 5 to 4 (a
/// 16x24 glyph, 96 cells across). With an integer glyph scale the count is a
/// sawtooth -- 1600x900 deals 106, 1920x1080 96, 2560x1440 85 -- and
/// monotonic is not on offer, but it never again falls under the size it was
/// judged at. hudScale keeps its own 180 and its one argument: the glance
/// register is not a page and has no cells across to defend.
constexpr int kMinorScaleDivisor = 240;
constexpr int kMinorScaleWidthDivisor = 5 * 85;

}  // namespace

int hudScale(int height) noexcept { return std::max(1, height / 180); }

int hudMinorScale(int width, int height) noexcept {
    return std::max(1, std::min(height / kMinorScaleDivisor, width / kMinorScaleWidthDivisor));
}

int hudAnnounceFloor(int width, int height) noexcept {
    // drawAnnouncePlate's own numbers at plateScale == scale (its largest):
    // the settled row, a lift of rise, the glyph box, the shadow's unit, the
    // air and the rail under it.
    const int scale = hudScale(height);
    const int lift = 3 * scale;
    const int bottom = 3 * scale + (kGlyphH + 1) * scale + scale + scale +
                       kGlyphH * hudMinorScale(width, height);  // topBand().bottom
    const int settledY = bottom + lift + 3 * scale;
    const int rail = std::max(1, scale / 2);
    return settledY + lift + kGlyphH * scale + scale + rail + std::max(1, scale / 2);
}

int hudTopRightReserve(int width, int height) noexcept {
    const int scale = hudScale(height);
    const int minor = hudMinorScale(width, height);
    // WHAT IS STILL DRAWN THERE WHILE SOMEBODY IS TALKING, and nothing else.
    // Standing, heat, the sack and the stealth line all stand down for the
    // length of a conversation -- Session sets them empty -- so the corner is
    // the hour at the full size and a purse of at most five figures under it at
    // the minor one. Reserving for the whole stack would cost the speech four
    // columns of every line for rows that are not there.
    return std::max(textWidth("00:00", scale), textWidth("99999 C", minor)) +
           kGlyphAdvance * scale;
}

namespace {

/// THE BOTTOM BAND IS A GRID OF SLOTS AND EVERY SLOT IS PROVEN CLEAR.
///
/// Every row down here used to carry its own offset written by hand in scale
/// units -- the alert at 23, the lock at 31, the case at 16, the guild at 24 --
/// and the two defects that produced are both in the git log: S9 drew the lock
/// row through the guild row ("THE 1OCKUNPINS -TENADEPTH ....+...."), S10 drew
/// a clue through the case row. Both were found in a PNG. Neither could be
/// found by a test, because a collision between two hand-written constants is
/// not a thing a test knows to look for.
///
/// Rows are handed slots now, in priority order, and a row that has no legal
/// slot left is dropped. Two rows cannot land on the same pixels because no
/// slot is ever handed out twice, and no row lands in the play space because
/// the allocator refuses a slot that crosses the exclusion rectangle.
class BottomBand {
  public:
    BottomBand(int width, int height) noexcept
        : scale_(hudScale(height)),
          minor_(hudMinorScale(width, height)),
          step_(rowHeight(hudMinorScale(width, height)) + hudMinorScale(width, height)),
          margin_(6 * hudScale(height)),
          floor_(hudCentreRect(width, height).y1),
          gutter_(TextProbe::gutterFor(height)) {
        // Slot 1 is the row directly above the health bar's frame.
        base_ = height - margin_ - barHeight() - scale_;
        // ROUND 5 (the director): AND THE FIRST ROW KEEPS ITS AIR OFF THE
        // BOTTOM ROW. The health bar's frame and the weapon plate (its box
        // stands a minor unit over the bar's top) are painted there; the
        // street's line sat its plate on FISTS 3-5 with no air at all.
        lastPaintedTop_ = height - margin_ - barHeight() - std::max(minor_, scale_);
    }

    [[nodiscard]] int scale() const noexcept { return scale_; }
    [[nodiscard]] int minor() const noexcept { return minor_; }
    [[nodiscard]] int margin() const noexcept { return margin_; }
    [[nodiscard]] int barWidth() const noexcept { return 48 * scale_; }
    [[nodiscard]] int barHeight() const noexcept { return 6 * scale_; }

    /// Takes the next free slot tall enough for a row drawn at `scale`, and
    /// answers the y it should be drawn at. -1 when the band is full: the row
    /// is dropped rather than drawn over the play space.
    ///
    /// `clearance` is the padding a PLATED row draws above its glyph box (the
    /// strip, the voice line): the slot is refused when the plate, not only
    /// the glyphs, would cross the floor. The cells pass first clamped the
    /// plate's top at the floor instead, and at 320x180 -- three slots, the
    /// alert, the strip and the street's line all up -- the clamped rail sat
    /// on the line's first glyph row and the player critic read "FAIHER
    /// HAELL". A row that cannot be seated whole is dropped; nothing is
    /// drawn under a rail.
    ///
    /// ROUND 3 (the director): THE LAYOUT PASS. Every row's PAINTED extent
    /// -- its glyphs and their shadow, or its plate when the row is plated
    /// (`clearance` stands for the plate's overhang above AND below the glyph
    /// box) -- clears the row under it by kRowAir() pixels, whatever the slot
    /// grid alone would have given. The grid's one unit of glyph-to-glyph air
    /// was spent twice over by two plates' rails, and "FISTS UP" read as
    /// butting onto the voice plate, the voice plate onto the alert's. The air
    /// is bought in pixels (pad), so it lifts every row above with it, and a
    /// row whose air would cross the floor is refused whole, never squeezed.
    ///
    /// AUDIT ROUND 5 (A15): `below` is the plate's overhang under the glyph
    /// box when it isn't `clearance` -- a plate that holds its letters'
    /// drop shadow inside it hangs a shadow unit lower than it stands above.
    [[nodiscard]] int take(int scale, int clearance = 0, int below = -1) noexcept {
        return takeImpl(scale, clearance, below < 0 ? clearance : below, false);
    }

    /// take() for the SECOND line of a row already taken -- the same plate,
    /// so no air between the two (the voice's wrapped turn).
    [[nodiscard]] int takeJoined(int scale, int clearance = 0) noexcept {
        return takeImpl(scale, clearance, clearance, true);
    }

    /// A row that took its slot bare and draws a plate past it says where
    /// the plate's top really is (the alert).
    void notePaintedTop(int y) noexcept { lastPaintedTop_ = std::min(lastPaintedTop_, y); }

    /// The least clear air between two rows' painted extents.
    /// ROUND 5 (the director): never under the layout audit's gutter
    /// (TextProbe::gutterFor -- 8 px at 1080, scaled): at 720 the unit and a
    /// half was 4 px, and two plates four pixels apart read as one block.
    [[nodiscard]] int rowAir() const noexcept {
        return std::max(minor_ + std::max(1, minor_ / 2), gutter_);
    }

    /// KIT POLISH. Lifts every slot handed out from here on by `px` pixels
    /// -- PIXELS, not a slot. A row that draws a plate past its own glyph
    /// box (the alert's padY) can buy the air above it here without
    /// spending a whole row's worth of the band on it. The band is shallow:
    /// at 960x540 it is four minor slots between the health bar and the
    /// exclusion rectangle (base 501, floor 422, step 16), and the alert
    /// at full scale already spans two of them. The KIT FIX PASS bought
    /// this same air with a bare take(minor) thrown away, which was the
    /// fourth slot -- and the row the priority order handed it to next,
    /// COAT TURNS 2, was refused at 421 against a floor of 422 and never
    /// drew (docs/frames/kit/kit-dr-960x540.png, one pixel short). The
    /// floor check in take() still sees the pad, so nothing here can put a
    /// row in the play space.
    void pad(int px) noexcept { pad_ += std::max(0, px); }

    /// THE CELLS PASS. The air pad() bought, given back -- for a row that
    /// asks for air it can do without: the quick bar strip tries its take
    /// with a row of air over the hand and, refused, takes the bare slot
    /// instead of vanishing. Never below zero.
    void unpad(int px) noexcept { pad_ = std::max(0, pad_ - std::max(0, px)); }

    /// Pixels left above the last row handed out, before the floor.
    [[nodiscard]] int slack() const noexcept { return base_ - pad_ - taken_ * step_ - floor_; }

    /// pad(), but only when a further slot would still fit under the air --
    /// for the air a plated row buys for the row ABOVE it (the strip, the
    /// voice line). At 320x180 the band is three slots and the strip's one
    /// pixel of air was the pixel the street's line needed; a row of speech
    /// outranks a pixel of air, so the air is what gives.
    void padIfAfforded(int px) noexcept {
        px = std::max(0, px);
        if (slack() - px >= step_) {
            pad_ += px;
        }
    }

    /// Slots handed out so far. Zero means the band is empty and the next row
    /// lands right above the health bar -- the one case the strip's air is for.
    [[nodiscard]] int taken() const noexcept { return taken_; }


  private:
    [[nodiscard]] int takeImpl(int scale, int clearance, int below, bool joined) noexcept {
        clearance = std::max(0, clearance);
        below = std::max(0, below);
        const int span = std::max(1, (rowHeight(scale) + step_ - 1) / step_);
        int top = base_ - pad_ - (taken_ + span) * step_;
        int extra = 0;
        if (!joined && lastPaintedTop_ != kNoRow) {
            const int paintedBottom =
                top + std::max(rowHeight(scale), kGlyphH * scale + below);
            extra = std::max(0, paintedBottom + rowAir() - lastPaintedTop_);
            top -= extra;
        }
        if (top - clearance < floor_) {
            return -1;
        }
        pad_ += extra;
        taken_ += span;
        lastPaintedTop_ = top - clearance;
        return top;
    }

    static constexpr int kNoRow = 1 << 30;
    int scale_;
    int minor_;
    int step_;
    int margin_;
    int floor_;
    int gutter_;
    int base_ = 0;
    int taken_ = 0;
    int pad_ = 0;
    /// The painted top of the last row handed out (its plate's rail, or its
    /// glyphs' cap line): the line the next row up must keep its air off.
    int lastPaintedTop_ = kNoRow;
};

}  // namespace

CentreRect hudCentreRect(int width, int height) noexcept {
    const int marginX = static_cast<int>(static_cast<float>(width) * kHudEdgeFraction);
    const int marginY = static_cast<int>(static_cast<float>(height) * kHudEdgeFraction);
    return CentreRect{marginX, marginY, width - marginX, height - marginY};
}

namespace {

/// THE RETICLE AND THE PROMPT, RESOLVED ONCE.
///
/// hudAimRect() promises a rectangle and drawAim() writes pixels; if those two
/// were computed from two different pieces of arithmetic the promise would be
/// a comment rather than a clamp. Both call this.
///
/// Everything is in units of hudMinorScale -- the register the player reads
/// DELIBERATELY, which this is: you are pointing at something and asking what
/// it is. Drawing it at hudScale would put the loudest type in the game in the
/// middle of the play space, which is the failure this whole file is against.
struct AimBox {
    int unit = 1;
    /// The frame centre. The reticle sits astride it and the aim point IS it.
    int cx = 0;
    int cy = 0;
    /// A tick is `arm` long and `unit` thick, standing `gap` clear of centre,
    /// so the pixel actually being aimed at is never painted over.
    int gap = 1;
    int arm = 2;
    int reach = 3;
    int rowStep = 7;
    /// The prompt's left edge and the top of each of its two rows. UP AND TO
    /// THE RIGHT, per the owner's own sentence: every pixel of both rows is
    /// above the horizontal centre line and right of the vertical one, so the
    /// prompt never sits on the thing it is naming.
    int textX = 0;
    int verbY = 0;
    int subjectY = 0;
    /// The HUD's ordinary margin. A long name is clipped here rather than run
    /// off the frame -- the S6 alert's own lesson, in the one element that
    /// takes an arbitrary proper noun straight off the sign table.
    int rightEdge = 0;
};

[[nodiscard]] AimBox aimBox(int width, int height) noexcept {
    AimBox box;
    box.unit = hudMinorScale(width, height);
    box.cx = width / 2;
    box.cy = height / 2;
    box.gap = box.unit;
    box.arm = 2 * box.unit;
    box.reach = box.gap + box.arm;
    // ROUND 3 (the director, std-taproom): A UNIT OF AIR BETWEEN THE TWO
    // ROWS. At rowHeight alone the subject's drop shadow sat on the verb's
    // cap line and "HEMP CAT / E - TALK" read as one smeared block.
    // At the one-pixel unit (the 320x180 window) the frame has no row to
    // spare between the rung plate's floor and the fence, and a pixel of air
    // is under the shadow anyway: the old step stands there.
    box.rowStep = rowHeight(box.unit) + (box.unit > 1 ? box.unit : 0);
    // Two units of air past the tick, so the prompt reads as ATTACHED to the
    // reticle without touching it. Chosen off captures at 320x180, 960x540 and
    // 1920x1080, not from a constant that looked right in one of them.
    // ROUND 3: three units, not two -- the right tick's drop shadow and the
    // verb's first glyph read as touching at two.
    box.textX = box.cx + box.reach + 3 * box.unit;
    box.verbY = box.cy - 2 * box.unit - box.rowStep;
    box.subjectY = box.verbY - box.rowStep;
    box.rightEdge = width - 6 * hudScale(height);
    return box;
}

/// WHAT THE TWO PROMPT ROWS ACTUALLY COME TO, WITHOUT DRAWING ANYTHING.
///
/// drawAim lays out its rows from this and the signage renderer asks it for
/// the rectangle to keep clear, so there is ONE description of where the
/// prompt is. The alternative -- signage carrying its own copy of "textX plus
/// the verb's width" -- is the S4 mistake in miniature: a paging fix tested
/// through arithmetic the draw code never called.
///
/// PURE. No framebuffer. `draws` is false when drawAim would return early, so
/// a caller can ask about a frame with nothing under the reticle.
struct AimRows {
    bool draws = false;
    int textX = 0;
    int subjectY = 0;
    int verbY = 0;
    int unit = 1;
    int gutter = 0;
    int subjectW = 0;
    int noteW = 0;
    int verbW = 0;
    // LANE H: THE ROWS LIVE IN FIXED BUFFERS, NOT STRINGS. The prompt is laid
    // out every frame something is under the reticle -- which is most frames
    // -- and three heap strings a frame is exactly the per-frame allocation
    // the 60 fps rule bans. Lengths, not views, so a copy of this struct can
    // never point into the buffers of the one it was copied from.
    static constexpr std::size_t kRowMax = 96;
    std::array<char, kRowMax> subjectBuf{};
    std::array<char, kRowMax> noteBuf{};
    std::array<char, kRowMax> verbBuf{};
    std::size_t subjectLen = 0;
    std::size_t noteLen = 0;
    std::size_t verbLen = 0;
    [[nodiscard]] std::string_view subject() const noexcept { return {subjectBuf.data(), subjectLen}; }
    [[nodiscard]] std::string_view note() const noexcept { return {noteBuf.data(), noteLen}; }
    [[nodiscard]] std::string_view verbRow() const noexcept { return {verbBuf.data(), verbLen}; }
};

/// clipToWidth's own rule, into a fixed buffer: the whole text when it fits,
/// else cut two glyphs short with its trailing spaces dropped and ".." on the
/// end. Returns the length written. No allocation.
std::size_t clipInto(std::array<char, AimRows::kRowMax>& out, std::string_view text, int pixels,
                     int scale) noexcept {
    const int step = kGlyphAdvance * std::max(1, scale);
    int room = pixels / step;
    room = std::min(room, static_cast<int>(out.size()));
    if (room <= 0) {
        return 0;
    }
    if (static_cast<int>(text.size()) <= room) {
        text.copy(out.data(), text.size());
        return text.size();
    }
    if (room <= 2) {
        text.copy(out.data(), static_cast<std::size_t>(room));
        return static_cast<std::size_t>(room);
    }
    std::size_t n = static_cast<std::size_t>(room - 2);
    text.copy(out.data(), n);
    while (n > 0 && out[n - 1] == ' ') {
        --n;
    }
    out[n] = '.';
    out[n + 1] = '.';
    return n + 2;
}

[[nodiscard]] AimRows aimRows(const HudState& state, int width, int height) {
    AimRows out;
    if (state.aimVerb.empty() || std::clamp(state.interactFade, 0.0F, 1.0F) <= 0.0F) {
        return out;
    }
    const AimBox box = aimBox(width, height);
    const CentreRect fence = hudAimRect(width, height);
    // ROUND 5 (the director): A BODY'S NAME STANDS CLEAR OF ITS HEAD. Up and
    // to the right still, the owner's rule -- but three units past the tick
    // put "THE THIN FELLOW" across the top of his own head for the whole
    // duel. Past half a head's width at talking and fighting range (a ninth
    // of the frame's height: the Thin Fellow's head at arm's length is a
    // sixth of it, measured off the live duel frames).
    const int textX = static_cast<AimKind>(state.aimKind) == AimKind::Person
                          ? std::max(box.textX, box.cx + height / 9)
                          : box.textX;
    // TWO UNITS OF SLACK ON THE BUDGET, NOT ONE. drawText hangs a one-unit
    // drop shadow off the right of the last glyph it draws and clipToWidth
    // measures the glyphs alone, so a budget of exactly the room available
    // puts the shadow of the final letter one pixel past the fence. Found by
    // the case that counts escaped pixels, which is what it is for.
    const int budget = fence.x1 - textX - 2 * box.unit;
    if (budget <= 0) {
        return out;
    }
    out.draws = true;
    out.textX = textX;
    out.subjectY = box.subjectY;
    out.verbY = box.verbY;
    out.unit = box.unit;
    // THE SUBJECT ROW, above the verb. Absent when nothing in reach has a name
    // -- and absent is the honest answer, not a bug: LOOK at open cobbles is
    // LOOK at open cobbles, and inventing a label for it would be the machine
    // talking rather than the ward.
    out.gutter = 2 * kGlyphAdvance * box.unit;
    if (!state.aimSubject.empty()) {
        // LANE H: the attitude glyph stands in front of a person's name, so
        // the name's budget pays for it.
        const int glyphRoom = state.aimAttitude >= 0 ? 2 * kGlyphAdvance * box.unit : 0;
        out.subjectLen = clipInto(out.subjectBuf, state.aimSubject, budget - glyphRoom, box.unit);
        out.subjectW = textWidth(out.subject(), box.unit) + (out.subjectLen > 0 ? glyphRoom : 0);
        // The note takes what is left after the subject and a gutter of two
        // glyph advances, and is DROPPED WHOLE rather than cut to a stub: a
        // qualifier reading "ALREADY R.." qualifies nothing.
        // ROUND 3 (the player, D14): NEVER CUT. "WATCH - NO BLOW REACHE.." was
        // a note clipped mid-word; now the note goes whole, or only its last
        // clause (the part after the last " - ", which is the one that
        // changes what the press does), or not at all.
        const int left = budget - out.subjectW - out.gutter;
        if (!state.aimNote.empty() && left > 0) {
            std::string_view note = state.aimNote;
            if (textWidth(note, box.unit) > left) {
                const std::size_t dash = note.rfind(" - ");
                note = dash == std::string_view::npos ? std::string_view{} : note.substr(dash + 3);
            }
            if (!note.empty() && textWidth(note, box.unit) <= left) {
                out.noteLen = clipInto(out.noteBuf, note, left, box.unit);
            }
        }
    }
    out.noteW = out.noteLen == 0 ? 0 : textWidth(out.note(), box.unit);

    // THE VERB ROW, AND IT IS THE ANCHOR. "E - TALK", the reference's own key
    // grammar (`e - Establish`, `0 - Back`), in the key colour. Its y never
    // moves: the subject row grows upward off it, so sweeping the crosshair
    // across a doorway does not make the verb jump a row under the player's
    // eye. That is "panes hold their height" on the smallest surface here.
    std::array<char, AimRows::kRowMax> joined{};
    std::size_t n = 0;
    const auto put = [&](std::string_view part) {
        const std::size_t take = std::min(part.size(), joined.size() - n);
        part.copy(joined.data() + n, take);
        n += take;
    };
    put(state.aimKey);
    if (!state.aimKey.empty()) {
        put(" - ");
    }
    put(state.aimVerb);
    out.verbLen = clipInto(out.verbBuf, std::string_view(joined.data(), n), budget, box.unit);
    out.verbW = textWidth(out.verbRow(), box.unit);
    return out;
}

}  // namespace

CentreRect hudAimPromptRect(const HudState& state, int width, int height) {
    const AimRows rows = aimRows(state, width, height);
    if (!rows.draws) {
        return CentreRect{0, 0, 0, 0};
    }
    // The union of both rows INCLUDING each row's scrim air -- one unit out on
    // every side, which is what scrim() adds. A caller keeping clear of this
    // keeps clear of what is actually painted, not of the glyph boxes alone.
    const int subjectRowW =
        rows.subjectLen == 0 ? 0 : rows.subjectW + (rows.noteLen == 0 ? 0 : rows.gutter + rows.noteW);
    const int widest = std::max(subjectRowW, rows.verbW);
    const int top = rows.subjectLen == 0 ? rows.verbY : rows.subjectY;
    return CentreRect{rows.textX - rows.unit, top - rows.unit,
                      rows.textX + widest + rows.unit,
                      rows.verbY + kGlyphH * rows.unit + rows.unit};
}

CentreRect hudAimRect(int width, int height) noexcept {
    const AimBox box = aimBox(width, height);
    // `subjectY - unit` and not `subjectY`: the row's own scrim stands a unit
    // of air above its glyphs, and a fence that cut it would clip the top of
    // the very thing it exists to bound.
    // `+ unit` on the bottom: the lowest tick carries the font's own one-unit
    // drop shadow (see drawAim) and a fence that stopped at the tick would
    // shave it off on the one edge where nothing else is drawn.
    return CentreRect{box.cx - box.reach, std::min(box.subjectY - box.unit, box.cy - box.reach),
                      std::max(box.rightEdge, box.cx + box.reach + 1),
                      box.cy + box.reach + box.unit + 1};
}

CentreRect hudAimVerbRow(int width, int height) noexcept {
    const AimBox box = aimBox(width, height);
    // THE GLYPH BAND, NOT THE SCRIM'S. The two rows' scrims deliberately meet
    // and overlap by their shared unit of air, so a band that included the
    // verb scrim's top margin would report the SUBJECT row appearing as the
    // verb row moving. What must not move is the verb's own ink, and this is
    // exactly the band that holds it.
    return CentreRect{box.textX - box.unit, box.verbY,
                      std::max(box.rightEdge, box.textX + box.unit),
                      box.verbY + box.rowStep};
}

int textWidth(std::string_view text, int scale) noexcept {
    if (text.empty()) {
        return 0;
    }
    return (static_cast<int>(text.size()) * kGlyphAdvance - 1) * scale;
}

namespace {
TextProbe* gTextProbe = nullptr;
}  // namespace

void setTextProbe(TextProbe* probe) noexcept { gTextProbe = probe; }

TextProbe* textProbe() noexcept { return gTextProbe; }

void probeHighlight(int x0, int y0, int x1, int y1, std::string_view tag) {
    if (gTextProbe != nullptr && x1 > x0 && y1 > y0) {
        gTextProbe->highlights.push_back(
            TextProbe::Box{x0, y0, x1, y1, std::string(tag), gTextProbe->runs.size()});
    }
}

void probeGround(int x0, int y0, int x1, int y1) {
    if (gTextProbe != nullptr && x1 > x0 && y1 > y0) {
        gTextProbe->grounds.push_back(TextProbe::Box{x0, y0, x1, y1, "ground"});
    }
}

void probeVeil(int x0, int y0, int x1, int y1) {
    if (gTextProbe != nullptr && x1 > x0 && y1 > y0) {
        gTextProbe->veils.push_back(
            TextProbe::Box{x0, y0, x1, y1, "veil", gTextProbe->rules.size()});
    }
}

void probeRule(int x0, int y0, int x1, int y1, std::string_view tag) {
    if (gTextProbe != nullptr && x1 > x0 && y1 > y0) {
        gTextProbe->rules.push_back(
            TextProbe::Box{x0, y0, x1, y1, std::string(tag), gTextProbe->runs.size()});
    }
}

void probeFrame(int x0, int y0, int x1, int y1, std::string_view tag) {
    if (gTextProbe != nullptr && x1 > x0 && y1 > y0) {
        gTextProbe->frames.push_back(TextProbe::Box{x0, y0, x1, y1, std::string(tag)});
    }
}

int TextProbe::overlaps(std::string* first) const {
    int count = 0;
    for (std::size_t i = 0; i < runs.size(); ++i) {
        for (std::size_t j = i + 1; j < runs.size(); ++j) {
            const Run& a = runs[i];
            const Run& b = runs[j];
            if (a.x0 >= b.x1 || b.x0 >= a.x1 || a.y0 >= b.y1 || b.y0 >= a.y1) {
                continue;
            }
            if (a.text == b.text && a.x0 == b.x0 && a.y0 == b.y0) {
                continue;
            }
            if (count == 0 && first != nullptr) {
                *first = "\"" + a.text + "\"@" + std::to_string(a.x0) + "," +
                         std::to_string(a.y0) + " x \"" + b.text + "\"@" + std::to_string(b.x0) +
                         "," + std::to_string(b.y0);
            }
            ++count;
        }
    }
    return count;
}

namespace {

[[nodiscard]] int railHits(const TextProbe& probe, bool world, std::string* first) {
    int count = 0;
    const auto& runs = probe.runs;
    for (const TextProbe::Plate& p : probe.plates) {
        if (p.world != world) {
            continue;
        }
        // The field the words may use: inside the rail, with a pixel of air.
        const int fx0 = p.x0 + p.border + 1;
        const int fy0 = p.y0 + p.border + 1;
        const int fx1 = p.x1 - p.border - 1;
        const int fy1 = p.y1 - p.border - 1;
        for (std::size_t i = p.firstRun; i < runs.size(); ++i) {
            const TextProbe::Run& r = runs[i];
            // On the plate at all: the ink box meets the plate's outer edge.
            if (r.x0 >= p.x1 || p.x0 >= r.x1 || r.y0 >= p.y1 || p.y0 >= r.y1) {
                continue;
            }
            const int px1 = r.x1 + r.shadow;
            const int py1 = r.y1 + r.shadow;
            if (r.x0 >= fx0 && r.y0 >= fy0 && px1 <= fx1 && py1 <= fy1) {
                continue;
            }
            if (count == 0 && first != nullptr) {
                *first = "\"" + r.text + "\"@" + std::to_string(r.x0) + "," +
                         std::to_string(r.y0) + "-" + std::to_string(px1) + "," +
                         std::to_string(py1) + " on plate " + std::to_string(p.x0) + "," +
                         std::to_string(p.y0) + "-" + std::to_string(p.x1) + "," +
                         std::to_string(p.y1) + " rail " + std::to_string(p.border);
            }
            ++count;
        }
    }
    return count;
}

}  // namespace

int TextProbe::borderHits(std::string* first) const { return railHits(*this, false, first); }

int TextProbe::worldHits(std::string* first) const { return railHits(*this, true, first); }

namespace {

[[nodiscard]] bool meets(int ax0, int ay0, int ax1, int ay1, int bx0, int by0, int bx1, int by1,
                         int air) noexcept {
    return ax0 < bx1 + air && bx0 < ax1 + air && ay0 < by1 + air && by0 < ay1 + air;
}

[[nodiscard]] bool inside(int ax0, int ay0, int ax1, int ay1, int bx0, int by0, int bx1,
                          int by1) noexcept {
    return ax0 >= bx0 && ay0 >= by0 && ax1 <= bx1 && ay1 <= by1;
}

[[nodiscard]] std::string rectName(int x0, int y0, int x1, int y1) {
    return std::to_string(x0) + "," + std::to_string(y0) + "-" + std::to_string(x1) + "," +
           std::to_string(y1);
}

}  // namespace

int TextProbe::gutterFor(int frameHeight) noexcept {
    // 8 px at 1080, rounded up: 6 at 720, 7 at 900, 11 at 1440.
    return std::max(2, (8 * frameHeight + 1079) / 1080);
}

int TextProbe::edgeFor(int frameHeight) noexcept { return std::max(1, frameHeight / 360); }

int TextProbe::gutterHits(std::string* first) const {
    struct Rect {
        int x0, y0, x1, y1;
        std::string name;
    };
    std::vector<Rect> all;
    for (const Plate& p : plates) {
        if (p.world) {
            continue;
        }
        all.push_back(Rect{p.x0, p.y0, p.x1, p.y1, "plate " + rectName(p.x0, p.y0, p.x1, p.y1)});
    }
    for (const Box& b : frames) {
        all.push_back(Rect{b.x0, b.y0, b.x1, b.y1,
                           b.tag + " " + rectName(b.x0, b.y0, b.x1, b.y1)});
    }
    const int air = gutterFor(height > 0 ? height : 1080);
    int count = 0;
    // Words on no plate (a readout, a label with a scrim) against every
    // plate: in its gutter or across its edge. Words ON a plate are the
    // rail check's.
    for (const Run& r : runs) {
        if (r.world) {
            continue;
        }
        const int rx1 = r.x1 + r.shadow;
        const int ry1 = r.y1 + r.shadow;
        bool onPlate = false;
        for (const Plate& p : plates) {
            onPlate = onPlate || (!p.world && meets(r.x0, r.y0, rx1, ry1, p.x0, p.y0, p.x1, p.y1, 0));
        }
        // A run in a frame or a HUD block (the compass's own line, a page's
        // words) is that block's.
        for (const Box& b : frames) {
            onPlate = onPlate || meets(r.x0, r.y0, rx1, ry1, b.x0, b.y0, b.x1, b.y1, 0);
        }
        if (onPlate) {
            continue;
        }
        for (const Plate& p : plates) {
            if (p.world || !meets(r.x0, r.y0, rx1, ry1, p.x0, p.y0, p.x1, p.y1, air)) {
                continue;
            }
            std::string msg = "gutter: \"" + r.text + "\" " + rectName(r.x0, r.y0, rx1, ry1) +
                              " x plate " + rectName(p.x0, p.y0, p.x1, p.y1);
            if (count == 0 && first != nullptr) {
                *first = msg;
            }
            if (hitLog.size() < 400) {
                hitLog.push_back(std::move(msg));
            }
            ++count;
            break;
        }
    }
    for (std::size_t i = 0; i < all.size(); ++i) {
        for (std::size_t j = i + 1; j < all.size(); ++j) {
            const Rect& a = all[i];
            const Rect& b = all[j];
            if (inside(a.x0, a.y0, a.x1, a.y1, b.x0, b.y0, b.x1, b.y1) ||
                inside(b.x0, b.y0, b.x1, b.y1, a.x0, a.y0, a.x1, a.y1)) {
                continue;
            }
            // Two cells of one plate (the quick strip's slots, a page's
            // panes) are that plate's own ruling, not two things crowding.
            bool siblings = false;
            for (std::size_t k = 0; k < all.size() && !siblings; ++k) {
                const Rect& c = all[k];
                siblings = k != i && k != j && inside(a.x0, a.y0, a.x1, a.y1, c.x0, c.y0, c.x1, c.y1) &&
                           inside(b.x0, b.y0, b.x1, b.y1, c.x0, c.y0, c.x1, c.y1);
            }
            if (siblings) {
                continue;
            }
            if (!meets(a.x0, a.y0, a.x1, a.y1, b.x0, b.y0, b.x1, b.y1, air)) {
                continue;
            }
            {
                std::string msg = "gutter: " + a.name + " x " + b.name;
                if (count == 0 && first != nullptr) {
                    *first = msg;
                }
                if (hitLog.size() < 400) {
                    hitLog.push_back(std::move(msg));
                }
            }
            ++count;
        }
    }
    return count;
}

int TextProbe::edgeHits(std::string* first) const {
    if (width <= 0 || height <= 0) {
        return 0;
    }
    const int e = edgeFor(height);
    int count = 0;
    const auto check = [&](int x0, int y0, int x1, int y1, const std::string& what) {
        if (x0 >= e && y0 >= e && x1 <= width - e && y1 <= height - e) {
            return;
        }
        {
            std::string msg = "edge: " + what + " " + rectName(x0, y0, x1, y1);
            if (count == 0 && first != nullptr) {
                *first = msg;
            }
            if (hitLog.size() < 400) {
                hitLog.push_back(std::move(msg));
            }
        }
        ++count;
    };
    // Words keep more than a plate does: 6 px at 720 (the casebook's tabs
    // rode the top rule right at the screen's edge).
    const int words = std::max(e, (6 * height + 360) / 720);
    for (const Run& r : runs) {
        const int x1 = r.x1 + r.shadow;
        const int y1 = r.y1 + r.shadow;
        if (!r.world && (r.x0 < words || r.y0 < words || x1 > width - words || y1 > height - words) &&
            r.x0 >= e && r.y0 >= e && x1 <= width - e && y1 <= height - e) {
            std::string msg = "edge: \"" + r.text + "\" " + rectName(r.x0, r.y0, x1, y1) +
                              " inside " + std::to_string(words) + " px";
            if (count == 0 && first != nullptr) {
                *first = msg;
            }
            if (hitLog.size() < 400) {
                hitLog.push_back(std::move(msg));
            }
            ++count;
            continue;
        }
        check(r.x0, r.y0, x1, y1, "\"" + r.text + "\"");
    }
    for (const Plate& p : plates) {
        if (p.world) {
            continue;
        }
        check(p.x0, p.y0, p.x1, p.y1, "plate");
    }
    for (const Box& b : highlights) {
        check(b.x0, b.y0, b.x1, b.y1, "highlight " + b.tag);
    }
    return count;
}

int TextProbe::highlightHits(std::string* first) const {
    // ROUND 5 (the director, again): two fills a gutter apart, like plates --
    // CASEBOOK's and OPEN's sat 4 px apart at LARGE and read as one block.
    const int air = gutterFor(height > 0 ? height : 1080);
    int count = 0;
    for (std::size_t i = 0; i < highlights.size(); ++i) {
        for (std::size_t j = i + 1; j < highlights.size(); ++j) {
            const Box& a = highlights[i];
            const Box& b = highlights[j];
            if (a.x0 == b.x0 && a.y0 == b.y0 && a.x1 == b.x1 && a.y1 == b.y1) {
                continue;  // the same fill laid twice (a pulse)
            }
            if (!meets(a.x0, a.y0, a.x1, a.y1, b.x0, b.y0, b.x1, b.y1, air)) {
                continue;
            }
            {
                std::string msg = "highlights: " + a.tag + " " + rectName(a.x0, a.y0, a.x1, a.y1) +
                         " x " + b.tag + " " + rectName(b.x0, b.y0, b.x1, b.y1);
                if (count == 0 && first != nullptr) {
                    *first = msg;
                }
                if (hitLog.size() < 400) {
                    hitLog.push_back(std::move(msg));
                }
            }
            ++count;
        }
    }
    return count;
}

int TextProbe::ruleHits(std::string* first) const {
    int count = 0;
    for (std::size_t ri = 0; ri < runs.size(); ++ri) {
        const Run& r = runs[ri];
        const int x1 = r.x1 + r.shadow;
        const int y1 = r.y1 + r.shadow;
        for (std::size_t ki = 0; ki < rules.size(); ++ki) {
            const Box& rule = rules[ki];
            if (ri < rule.after) {
                continue;
            }
            if (!meets(r.x0, r.y0, x1, y1, rule.x0, rule.y0, rule.x1, rule.y1, 1)) {
                continue;
            }
            // Where the two meet, is it under a ground laid to stop the rule?
            const int ix0 = std::max(r.x0 - 1, rule.x0);
            const int iy0 = std::max(r.y0 - 1, rule.y0);
            const int ix1 = std::min(x1 + 1, rule.x1);
            const int iy1 = std::min(y1 + 1, rule.y1);
            bool grounded = false;
            for (const Box& g : grounds) {
                grounded = grounded || inside(ix0, iy0, ix1, iy1, g.x0, g.y0, g.x1, g.y1);
            }
            for (const Box& h : highlights) {
                grounded = grounded || inside(ix0, iy0, ix1, iy1, h.x0, h.y0, h.x1, h.y1);
            }
            for (const Box& v : veils) {
                grounded = grounded ||
                           (ki < v.after && inside(ix0, iy0, ix1, iy1, v.x0, v.y0, v.x1, v.y1));
            }
            if (grounded) {
                continue;
            }
            {
                std::string msg = "rule: \"" + r.text + "\" " + rectName(r.x0, r.y0, x1, y1) + " on " +
                         rule.tag + " " + rectName(rule.x0, rule.y0, rule.x1, rule.y1);
                if (count == 0 && first != nullptr) {
                    *first = msg;
                }
                if (hitLog.size() < 400) {
                    hitLog.push_back(std::move(msg));
                }
            }
            ++count;
            break;
        }
    }
    return count;
}

int TextProbe::elisionHits(std::string* first) const {
    int count = 0;
    for (std::size_t ri = 0; ri < runs.size(); ++ri) {
        const Run& r = runs[ri];
        // "..." is the line's own trailing-off ("TELL ME ABOUT...", a bark's
        // "That's the sum..."), not a clip: clipToWidth cuts to "..".
        if (r.world || r.text.size() < 3 || r.text.compare(r.text.size() - 2, 2, "..") != 0 ||
            r.text.compare(r.text.size() - 3, 3, "...") == 0) {
            continue;
        }
        const int scale = std::max(1, (r.y1 - r.y0) / kGlyphH);
        const auto rowOverlap = [&](int y0, int y1) { return y0 < r.y1 && r.y0 < y1; };
        int stop = width > 0 ? width : r.x1 + 1000;
        for (std::size_t oi = 0; oi < runs.size(); ++oi) {
            const Run& o = runs[oi];
            if (oi != ri && rowOverlap(o.y0, o.y1) && o.x0 >= r.x1 - scale) {
                stop = std::min(stop, o.x0);
            }
        }
        for (const Box& rule : rules) {
            if (rowOverlap(rule.y0, rule.y1) && rule.x0 >= r.x1) {
                stop = std::min(stop, rule.x0);
            }
        }
        const auto within = [&](int x0, int y0, int x1, int y1) {
            return r.x0 >= x0 && r.x1 <= x1 && r.y0 >= y0 && r.y1 <= y1;
        };
        for (const Box& f : frames) {
            if (within(f.x0, f.y0, f.x1, f.y1)) {
                stop = std::min(stop, f.x1);
            }
        }
        for (const Plate& p : plates) {
            if (within(p.x0, p.y0, p.x1, p.y1)) {
                stop = std::min(stop, p.x1 - p.border);
            }
        }
        for (const Box& hl : highlights) {
            if (within(hl.x0, hl.y0, hl.x1, hl.y1)) {
                stop = std::min(stop, hl.x1);
            }
        }
        // Three glyphs and the cell of air either side.
        if (stop - (r.x1 + r.shadow) < (3 * kGlyphAdvance + 2) * scale) {
            continue;
        }
        std::string msg = "elided: \"" + r.text + "\" " + rectName(r.x0, r.y0, r.x1, r.y1) +
                          " with room to " + std::to_string(stop);
        if (count == 0 && first != nullptr) {
            *first = msg;
        }
        if (hitLog.size() < 400) {
            hitLog.push_back(std::move(msg));
        }
        ++count;
    }
    return count;
}

int TextProbe::fillHits(std::string* first) const {
    int count = 0;
    const auto note = [&](std::string msg) {
        if (count == 0 && first != nullptr) {
            *first = msg;
        }
        if (hitLog.size() < 400) {
            hitLog.push_back(std::move(msg));
        }
        ++count;
    };
    for (const Box& h : highlights) {
        for (std::size_t ri = 0; ri < runs.size(); ++ri) {
            const Run& r = runs[ri];
            if (r.world) {
                continue;
            }
            // The glyphs, not their shadow: a fill laid over the row above's
            // shadow row is the panels' own idiom (drawInvertedFill's lip),
            // and the shadow row under a lit row's glyphs is its pad below.
            const int rx1 = r.x1;
            const int ry1 = r.y1;
            if (r.x0 >= h.x1 || h.x0 >= rx1 || r.y0 >= h.y1 || h.y0 >= ry1) {
                continue;
            }
            const std::string what = "\"" + r.text + "\" " + rectName(r.x0, r.y0, rx1, ry1) +
                                     " x " + h.tag + " " + rectName(h.x0, h.y0, h.x1, h.y1);
            if (ri < h.after) {
                // Drawn before the fill and under it: half a line, or none.
                note("half a line: " + what);
                continue;
            }
            // The fill is the row's plate: its words a font unit inside it.
            const int unit = std::max(1, (r.y1 - r.y0) / kGlyphH);
            if (r.x0 - h.x0 < unit || h.x1 - rx1 < 0 || r.y0 - h.y0 < unit || h.y1 - ry1 < unit) {
                note("fill pad: " + what);
            }
        }
    }
    return count;
}

int TextProbe::layoutHits(std::string* first) const {
    hitLog.clear();
    int total = 0;
    const auto add = [&](int n, const std::string& what) {
        if (n > 0 && total == 0 && first != nullptr) {
            *first = what;
        }
        total += n;
    };
    std::string s;
    if (const int n = overlaps(&s); n > 0) {
        add(n, "overlap: " + s);
        hitLog.push_back("overlap: " + s);
    }
    s.clear();
    if (const int n = borderHits(&s); n > 0) {
        add(n, "rail: " + s);
        hitLog.push_back("rail: " + s);
    }
    s.clear();
    add(gutterHits(&s), s);
    s.clear();
    add(edgeHits(&s), s);
    s.clear();
    add(highlightHits(&s), s);
    s.clear();
    add(ruleHits(&s), s);
    s.clear();
    add(elisionHits(&s), s);
    s.clear();
    add(fillHits(&s), s);
    if (bandHeadDrops > 0) {
        add(bandHeadDrops, "band: " + firstBandHeadDrop);
        hitLog.push_back("band: " + firstBandHeadDrop);
    }
    if (selectionCuts > 0) {
        add(selectionCuts, "picked row not whole: " + firstSelectionCut);
        hitLog.push_back("picked row not whole: " + firstSelectionCut);
    }
    return total;
}

void TextProbe::cover(int x0, int y0, int x1, int y1) {
    // The runs the ground hides go, and every index taken before them (a
    // plate's first run, a rule's or a fill's "drawn after") moves down with
    // the runs it counted -- or a fill laid before the ground would read the
    // runs after it as drawn under it.
    std::vector<std::size_t> gone(runs.size() + 1, 0);
    for (std::size_t i = 0; i < runs.size(); ++i) {
        const Run& r = runs[i];
        gone[i + 1] = gone[i] + ((r.x0 >= x0 && r.y0 >= y0 && r.x1 <= x1 && r.y1 <= y1) ? 1U : 0U);
    }
    const auto moved = [&gone](std::size_t at) {
        return at - gone[std::min(at, gone.size() - 1)];
    };
    for (Plate& p : plates) {
        p.firstRun = moved(p.firstRun);
    }
    for (std::vector<Box>* boxes : {&highlights, &rules}) {
        for (Box& b : *boxes) {
            b.after = moved(b.after);
        }
    }
    std::erase_if(runs, [&](const Run& r) {
        return r.x0 >= x0 && r.y0 >= y0 && r.x1 <= x1 && r.y1 <= y1;
    });
    // A run the ground covers in part keeps only what shows past its edge.
    for (Run& r : runs) {
        if (r.x0 >= x1 || x0 >= r.x1 || r.y0 >= y1 || y0 >= r.y1) {
            continue;
        }
        if (r.x0 < x0) {
            r.x1 = x0;
        } else if (r.x1 > x1) {
            r.x0 = x1;
        } else if (r.y0 < y0) {
            r.y1 = y0;
        } else {
            r.y0 = y1;
        }
    }
}

std::string clipToWidth(std::string_view text, int pixels, int scale) {
    const int step = kGlyphAdvance * std::max(1, scale);
    const int room = pixels / step;
    if (room <= 0) {
        if (gTextProbe != nullptr && !text.empty()) {
            gTextProbe->cuts.emplace_back(text);
        }
        return {};
    }
    if (static_cast<int>(text.size()) <= room) {
        return std::string(text);
    }
    if (gTextProbe != nullptr) {
        gTextProbe->cuts.emplace_back(text);
    }
    // Two glyphs of the room are the mark, so the cut line is never wider than
    // the whole line would have been -- and the mark is what says "there was
    // more of this" rather than leaving a sentence that looks finished.
    if (room <= 2) {
        return std::string(text.substr(0, static_cast<std::size_t>(room)));
    }
    std::string out(text.substr(0, static_cast<std::size_t>(room - 2)));
    while (!out.empty() && out.back() == ' ') {
        out.pop_back();
    }
    out += "..";
    return out;
}

bool isDrawableGlyph(char c) noexcept { return glyphFor(c) != nullptr; }

int drawText(Framebuffer& target, int x, int y, std::string_view text, const Rgb& colour,
             float alpha, int scale) {
    return drawText(target, x, y, text, colour, alpha, scale, alpha * 0.75F);
}

int drawText(Framebuffer& target, int x, int y, std::string_view text, const Rgb& colour,
             float alpha, int scale, float shadowAlpha) {
    const int step = kGlyphAdvance * scale;
    if (gTextProbe != nullptr && alpha > 0.0F && !text.empty()) {
        // The ink box: the glyphs' own cells, the last one's advance gap off.
        TextProbe::Run run{x, y, x + step * static_cast<int>(text.size()) - scale,
                           y + kGlyphH * scale, std::string(text),
                           shadowAlpha > 0.0F ? scale : 0};
        while (!run.text.empty() && run.text.back() == ' ') {
            run.text.pop_back();
            run.x1 -= step;
        }
        run.world = gTextProbe->world;
        if (!run.text.empty()) {
            if (run.x0 < 0 || run.y0 < 0 || run.x1 > target.width() || run.y1 > target.height()) {
                if (gTextProbe->offFrame++ == 0) {
                    gTextProbe->firstOffFrame = run.text + "@" + std::to_string(run.x0) + "," +
                                                std::to_string(run.y0);
                }
            }
            gTextProbe->runs.push_back(std::move(run));
        }
    }
    int cursor = x;
    for (const char c : text) {
        const Glyph* glyph = glyphFor(c);
        if (glyph != nullptr) {
            for (int row = 0; row < kGlyphH; ++row) {
                for (int col = 0; col < kGlyphW; ++col) {
                    const bool on =
                        (glyph->rows[static_cast<std::size_t>(row)] >> (kGlyphW - 1 - col)) & 1U;
                    if (!on) {
                        continue;
                    }
                    // A one-pixel drop shadow, so the text survives being drawn
                    // over a pale sky as well as over black water.
                    target.fillRect(cursor + col * scale + scale, y + row * scale + scale, scale,
                                    scale, kShadow, shadowAlpha);
                    target.fillRect(cursor + col * scale, y + row * scale, scale, scale, colour,
                                    alpha);
                }
            }
        }
        cursor += step;
    }
    return cursor - x;
}

/// HARDENING PASS. See hud.hpp's own header on where these two colours come
/// from -- pulled out of client-observer's PlaceSignArt.java by its exact
/// values via git history, not re-guessed, since that file (and the client it
/// belonged to) no longer exists in this tree.
constexpr Rgb kPlateBlack{0.0F, 0.0F, 0.0F};
constexpr Rgb kPlateBone{0.90F, 0.87F, 0.76F};

void drawTextPlate(Framebuffer& target, int x0, int y0, int x1, int y1, int border, float alpha) {
    if (alpha <= 0.0F || x1 <= x0 || y1 <= y0) {
        return;
    }
    border = std::clamp(border, 1, std::min(x1 - x0, y1 - y0) / 2);
    if (gTextProbe != nullptr) {
        gTextProbe->plates.push_back(TextProbe::Plate{x0, y0, x1, y1, border,
                                                      gTextProbe->runs.size(), gTextProbe->world});
    }
    // THE FIELD, THEN THE FOUR BORDER RAILS -- the identical order the
    // retired renderer's own box() drew in, so the border is never eaten by
    // the fill it is drawn over. THE SIDE RAILS RUN BETWEEN THE TOP AND THE
    // BOTTOM, not over them: a rail drawn twice at the corner is invisible
    // at full alpha and a brighter dot at any other (a plate at a quarter
    // under the rung plate wore four corner dots at nearly half).
    target.fillRect(x0, y0, x1 - x0, y1 - y0, kPlateBlack, alpha);
    target.fillRect(x0, y0, x1 - x0, border, kPlateBone, alpha);                 // top
    target.fillRect(x0, y1 - border, x1 - x0, border, kPlateBone, alpha);        // bottom
    const int sideH = std::max(0, (y1 - border) - (y0 + border));
    target.fillRect(x0, y0 + border, border, sideH, kPlateBone, alpha);          // left
    target.fillRect(x1 - border, y0 + border, border, sideH, kPlateBone, alpha); // right
}

namespace {

/// The health bar, bottom-left, and the only thing down here still drawn at
/// full size.
///
/// THE WORD "HP" IS GONE, AND THAT IS THE POINT OF THIS PASS IN ONE ELEMENT. A
/// red segmented bar in the bottom-left corner of a first-person game is not
/// ambiguous -- Barony has never labelled its own -- and the label cost a whole
/// row of a band that is only three rows deep at 320x180. The bar lost a
/// quarter of its width and a seventh of its height with it: 48 scale units
/// divide by sixteen segments EXACTLY, where 62 left ten units of dead track on
/// the end of every full bar.
/// One span of a sixteen-segment bar, in the bar's own units: paints every
/// segment interior the half-open range [from, to) of `maxValue` covers, part
/// segments included (at least a pixel of each one touched). The solid fill,
/// the catch-up trail and the heal fill all go through it, so the three can
/// never disagree about where a hit point sits on the bar -- and a lone solid
/// span from zero is exactly the pixels the bar always drew.
void fillBarSpan(Framebuffer& target, int x, int y, int barW, int barH, int maxValue, int from,
                 int to, const Rgb& colour, float alpha) {
    constexpr int kSegments = 16;
    from = std::max(0, from);
    to = std::min(maxValue, to);
    if (to <= from || maxValue <= 0) {
        return;
    }
    const int segW = barW / kSegments;
    const int inner = segW - 1;
    for (int i = 0; i < kSegments; ++i) {
        const int lo = i * maxValue;
        const int hi = (i + 1) * maxValue;
        const int a = std::max(lo, from * kSegments);
        const int b = std::min(hi, to * kSegments);
        if (b <= a) {
            continue;
        }
        const int px0 = ((a - lo) * inner) / maxValue;
        int px1 = ((b - lo) * inner) / maxValue;
        if (px1 <= px0) {
            px1 = px0 + 1;
        }
        target.fillRect(x + i * segW + 1 + px0, y + 1, px1 - px0, barH - 2, colour, alpha);
    }
}

/// The trail's wash: a pale warm bone, the colour of a bruise not yet coloured
/// in. Bright enough to read as "that was there a moment ago" over the dark
/// track, quiet enough never to read as health still held.
constexpr Rgb kHealthTrail{0.94F, 0.86F, 0.68F};

void drawHealth(Framebuffer& target, const HudState& state, const BottomBand& band) {
    // LANE H: THE VITALS' FADE. Both bars ease out together at rest; a caller
    // that never set it draws at 1, which multiplies nothing.
    const float fade = std::clamp(state.vitalsFade, 0.0F, 1.0F);
    if (fade <= 0.0F) {
        return;
    }
    const int scale = band.scale();
    const int barW = band.barWidth();
    const int barH = band.barHeight();
    const int x = band.margin();
    const int y = target.height() - band.margin() - barH;

    target.fillRect(x - scale, y - scale, barW + 2 * scale, barH + 2 * scale, kFrame, 0.55F * fade);
    target.fillRect(x, y, barW, barH, kHealthBack, 0.85F * fade);

    const int maxHealth = std::max(1, state.healthMax);
    const int clamped = std::clamp(state.health, 0, maxHealth);
    // HARDENING PASS. THE FILL FRACTION DRIVES THE COLOUR TOO, NOT JUST THE
    // SEGMENT COUNT. Both come off the identical clamped/maxHealth the bar
    // already needed to size itself -- see healthColor()'s own header --
    // so the colour can never disagree with the number of segments drawn.
    const Rgb colour = healthColor(static_cast<float>(clamped) / static_cast<float>(maxHealth));
    // Chunky segments rather than a smooth bar: it reads at a glance and it is
    // the register the rest of the art is in.
    //
    // PHASE 9 ROUND 3: ANY BLOW SHOWS. The count used to round UP, so five
    // points off a hundred still drew sixteen full segments and a frame that
    // said ARMOUR TURNS 4 showed a body nothing had touched. Whole segments
    // now round DOWN, and the remainder fills the next segment part-way (at
    // least a pixel of it while any health is left), so the bar's last
    // segment shortens on the first point lost and empties on the last.
    //
    // LANE H: THE SAME RULE, THREE SPANS. Solid up to the heal fill's edge,
    // the heal still arriving from there to the true value, and the pale
    // trail from the true value up to where the bar stood before the blow.
    const int solidTop =
        (state.healthFill >= 0 && state.healthFill < clamped) ? state.healthFill : clamped;
    fillBarSpan(target, x, y, barW, barH, maxHealth, 0, solidTop, colour, 0.95F * fade);
    if (solidTop < clamped) {
        // THE HEAL FILL: the bar's own colour lifted toward white, so the
        // span reads as the same health arriving rather than a second gauge.
        const Rgb glow{colour.r + (1.0F - colour.r) * 0.45F, colour.g + (1.0F - colour.g) * 0.45F,
                       colour.b + (1.0F - colour.b) * 0.45F};
        fillBarSpan(target, x, y, barW, barH, maxHealth, solidTop, clamped, glow, 0.95F * fade);
    }
    if (state.healthTrail > clamped) {
        fillBarSpan(target, x, y, barW, barH, maxHealth, clamped,
                    std::min(state.healthTrail, maxHealth), kHealthTrail, 0.72F * fade);
    }
}

// FATIGUE BUILD. The wind's own ramp, healthColor's discipline on different
// ends: a full pool is a warm amber (effort in the bank, distinct at a
// glance from the health bar's green so the two stacked bars never read as
// one gauge split in two), cooling through a duller ochre to a spent
// grey-blue as it empties -- exhaustion reads cold, not wounded. Clamped
// exactly as healthColor clamps, for exactly its reason.
constexpr Rgb kFatigueFull{0.87F, 0.66F, 0.24F};
constexpr Rgb kFatigueMid{0.62F, 0.52F, 0.30F};
constexpr Rgb kFatigueLow{0.34F, 0.40F, 0.48F};

[[nodiscard]] Rgb fatigueColor(float fraction) noexcept {
    fraction = std::clamp(fraction, 0.0F, 1.0F);
    const auto lerp = [](float a, float b, float t) { return a + (b - a) * t; };
    if (fraction >= 0.5F) {
        const float t = (fraction - 0.5F) / 0.5F;
        return Rgb{lerp(kFatigueMid.r, kFatigueFull.r, t), lerp(kFatigueMid.g, kFatigueFull.g, t),
                   lerp(kFatigueMid.b, kFatigueFull.b, t)};
    }
    const float t = fraction / 0.5F;
    return Rgb{lerp(kFatigueLow.r, kFatigueMid.r, t), lerp(kFatigueLow.g, kFatigueMid.g, t),
               lerp(kFatigueLow.b, kFatigueMid.b, t)};
}

/// The fatigue bar: the health bar's width, HALF its height, tucked into the
/// bottom margin directly below it -- beside the number it is read with, and
/// costing no other row a pixel (the bottom band's slot grid starts above the
/// health bar and never knew the margin existed). Same segment discipline,
/// same clamp-drives-everything rule as drawHealth; the continuous state
/// (the fill fraction) drives the continuous visual (colour and segments),
/// per the DECISIONS.md UI row.
void drawFatigue(Framebuffer& target, const HudState& state, const BottomBand& band) {
    if (state.fatigueMax <= 0) {
        return;
    }
    // LANE H: the wind rides the vitals' fade too -- the two bars are one
    // instrument and sleep together.
    const float fade = std::clamp(state.fatigueFade, 0.0F, 1.0F) *
                       std::clamp(state.vitalsFade, 0.0F, 1.0F);
    if (fade <= 0.0F) {
        return;
    }
    const int scale = band.scale();
    const int barW = band.barWidth();
    const int barH = band.barHeight() / 2;
    const int x = band.margin();
    // Directly below the health bar, inside the bottom margin: this bar's
    // frame TOP lands exactly on the health frame's bottom edge (h - 5*scale)
    // and its bottom edge lands exactly on the frame's last row, so the pair
    // read as one stacked instrument hugging the corner and neither frame
    // over-draws the other.
    const int y = target.height() - band.margin() + 2 * scale;

    target.fillRect(x - scale, y - scale, barW + 2 * scale, barH + 2 * scale, kFrame,
                    0.55F * fade);
    target.fillRect(x, y, barW, barH, kHealthBack, 0.85F * fade);

    const int maxFatigue = std::max(1, state.fatigueMax);
    const int clamped = std::clamp(state.fatigue, 0, maxFatigue);
    const Rgb colour =
        fatigueColor(static_cast<float>(clamped) / static_cast<float>(maxFatigue));
    const int segments = 16;
    const int filled = (clamped * segments + maxFatigue - 1) / maxFatigue;
    const int segW = barW / segments;
    for (int i = 0; i < filled; ++i) {
        target.fillRect(x + i * segW + 1, y + 1, segW - 1, barH - 2, colour, 0.95F * fade);
    }
}

/// THE TOP BAND'S OWN THREE ROWS, COMPUTED ONCE.
///
/// DISTRICT PHASE D pulled these four numbers out of drawCompass rather than
/// re-deriving them a second time next door, and the reason is this file's own
/// header: every collision this HUD has ever shipped -- the lock row through
/// the guild row, a clue through the case row -- was two functions computing
/// the same offset by hand and only one of them remembering when it moved. The
/// threshold plate has to sit directly under the place-name sub-label; it now
/// asks where that is instead of knowing.
struct TopBand {
    /// The compass ribbon's own top edge, three scale units off the frame.
    int stripY;
    /// The ribbon's height, drop shadow included.
    int stripH;
    /// The place-name sub-label's own top edge, one scale unit under it.
    int labelY;
    /// The first pixel row below everything the ribbon block draws.
    int bottom;
};

[[nodiscard]] TopBand topBand(int width, int height) noexcept {
    const int scale = hudScale(height);
    const int minor = hudMinorScale(width, height);
    TopBand band{};
    band.stripY = 3 * scale;
    band.stripH = rowHeight(scale) + scale;
    band.labelY = band.stripY + band.stripH + scale;
    band.bottom = band.labelY + kGlyphH * minor;
    return band;
}

/// The ribbon's width, in one place: the compass draws it and the skill toast
/// budgets against its left edge, so the two cannot disagree.
///
/// LANE H: THE 360 STRIP IS WIDER, AND NOT BY MUCH. Twice the arc on half as
/// much again of the frame: at 1920x1080 that is 720 pixels, two to a degree,
/// the cardinals 180 apart -- room for a hollow tick and a filled one to sit a
/// few degrees apart and still read as two places.
[[nodiscard]] int compassStripWidth(int width, int height, bool full360) noexcept {
    const int scale = hudScale(height);
    return full360 ? std::min(width * 3 / 8, 160 * scale) : std::min(width / 4, 120 * scale);
}

/// LANE H: ONE PLACE TICK, its shape saying what the player knows. FILLED is
/// a place the body has stood in; HOLLOW is a place only heard of -- a name in
/// the casebook, a direction, no more. Both sit on the strip's top rail,
/// where no letter reaches (the letters start a scale unit down), and both
/// fade with distance: the near ground is bright, the far end of the ward is
/// a ghost.
void drawPlaceTick(Framebuffer& target, int px, int baseY, int scale, int clipX0, int clipX1,
                   bool visited, float alpha) {
    // ROUND 3: five units, not three. At three a hollow tick's hole was one
    // pixel and the two kinds read as the same dot; at five the ring and the
    // block part before the colour does. The tick STANDS ON the rail (its
    // foot at baseY, the tape's own top), above the letters, never on them.
    const int u = std::max(1, scale / 2);
    const int w = 5 * u;
    const int h = 5 * u;
    const int railY = baseY - h;
    const int x0 = std::max(clipX0, px - w / 2);
    const int x1 = std::min(clipX1, px - w / 2 + w);
    if (x1 <= x0 || alpha <= 0.0F) {
        return;
    }
    const Rgb bone{0.90F, 0.87F, 0.78F};
    // The tick's own shadow, a unit down and right: a hollow tick over a pale
    // sky lost its ring without it.
    target.fillRect(std::min(x0 + u, x1), railY + u, std::max(0, x1 - x0), h, kShadow,
                    0.55F * alpha);
    if (visited) {
        target.fillRect(x0, railY, x1 - x0, h, bone, alpha);
        return;
    }
    // HOLLOW: the ring of the same box, a unit thick, the inside left dark so
    // the two shapes read apart before the colour does.
    const int left = px - w / 2;
    const auto clipped = [&](int rx, int ry, int rw, int rh) {
        const int a = std::max(clipX0, rx);
        const int b = std::min(clipX1, rx + rw);
        if (b > a) {
            target.fillRect(a, ry, b - a, rh, bone, alpha);
        }
    };
    clipped(left, railY, w, u);
    clipped(left, railY + h - u, w, u);
    clipped(left, railY, u, h);
    clipped(left + w - u, railY, u, h);
    const int inX0 = std::max(clipX0, left + u);
    const int inX1 = std::min(clipX1, left + w - u);
    if (inX1 > inX0 && h > 2 * u) {
        target.fillRect(inX0, railY + u, inX1 - inX0, h - 2 * u, Rgb{0.05F, 0.05F, 0.07F},
                        0.85F * alpha);
    }
}

void drawCompass(Framebuffer& target, const HudState& state) {
    const int scale = hudScale(target.height());
    // NARROWER, SHALLOWER, AND HARD AGAINST THE EDGE. The ribbon took a third
    // of the frame width and started five scale units down from the top, which
    // at 960x540 is a 320x27 black block hanging in the middle of the sky with
    // a place name under it. A quarter of the width still shows a hundred and
    // eighty degrees of arc with every point on it legible.
    const int stripW = compassStripWidth(target.width(), target.height(), state.compass360);
    if (state.compass360) {
        // LANE H: THE WHOLE CIRCLE ON ONE TAPE. See drawCompass360.
        const TopBand band = topBand(target.width(), target.height());
        const int x = (target.width() - stripW) / 2;
        const int y = band.stripY;
        const int stripH = band.stripH;
        // ROUND 3 (the director): THE TAPE IS A SOLID OBJECT. A lantern hung
        // low behind a 70% strip read as poking INTO the box; at near-opaque
        // with a solid rail round it the tape reads as one thing laid over
        // the world, whatever hangs behind it. The rail stays dark: the place
        // ticks stand on it, and a bone tick needs a dark ground to read.
        target.fillRect(x - scale, y - scale, stripW + 2 * scale, stripH + 2 * scale, kFrame,
                        0.85F);
        target.fillRect(x, y, stripW, stripH, Rgb{0.05F, 0.05F, 0.07F}, 0.90F);
        // ROUND 5: the tape is a plate to the layout audit -- its letters
        // inside its rail, everything else out of its gutter.
        if (gTextProbe != nullptr) {
            gTextProbe->plates.push_back(TextProbe::Plate{x - scale, y - scale, x + stripW + scale,
                                                          y + stripH + scale, scale,
                                                          gTextProbe->runs.size(), false});
            // And the block it heads: the tape and the line under it (the
            // followed lead), one thing to everything else's gutter.
            const int minor = hudMinorScale(target.width(), target.height());
            gTextProbe->frames.push_back(TextProbe::Box{x - scale, y - scale, x + stripW + scale,
                                                        band.bottom + minor, "compass", 0});
        }
        // THE WINDOW: two hundred and forty degrees of the circle on the tape
        // at once, the tape turning with the head. The whole circle at once
        // put eight letters and every place into a third of the frame and
        // read as a row of type; two-thirds of it reads as a compass -- ahead
        // in the middle, the flanks at the ends, astern off the tape.
        constexpr std::int32_t kSpanBam = 65536 * 240 / 360;
        constexpr std::int32_t kHalfSpan = kSpanBam / 2;
        const float pixelsPerBam = static_cast<float>(stripW) / static_cast<float>(kSpanBam);
        const auto deltaOf = [&](std::int32_t bam) -> std::int32_t {
            const std::int32_t delta = (bam & 65535) - (state.yawBam & 65535);
            return ((delta + 32768) & 65535) - 32768;  // to [-32768, 32768)
        };
        const auto xOf = [&](std::int32_t delta) -> int {
            return x + stripW / 2 + static_cast<int>(static_cast<float>(delta) * pixelsPerBam);
        };
        // PROJECTION BY YAW: what is ahead is bright, the flanks are the same
        // ink at half -- the eye reads the middle of the tape first.
        const auto aheadAlpha = [&](std::int32_t delta) -> float {
            const float off = static_cast<float>(delta < 0 ? -delta : delta) /
                              static_cast<float>(kHalfSpan);
            return 1.0F - 0.5F * std::min(1.0F, off);
        };
        struct Point {
            const char* label;
            std::int32_t bam;
        };
        const Point points[8] = {
            {"N", 0},     {"NE", 8192},  {"E", 16384}, {"SE", 24576},
            {"S", 32768}, {"SW", 40960}, {"W", 49152}, {"NW", 57344},
        };
        for (const Point& point : points) {
            const std::int32_t delta = deltaOf(point.bam);
            const int px = xOf(delta);
            const int labelWidth = textWidth(point.label, scale);
            // ROUND 5 (the director): A UNIT OF AIR AT EACH END OF THE TAPE.
            // A letter allowed to start on the tape's first pixel read as cut
            // by the rail ("N" and "SW" at the ends of the 720 tape); it
            // shows whole or not at all.
            const int lx = px - labelWidth / 2;
            if (lx < x + scale || lx + labelWidth + scale > x + stripW - scale) {
                continue;
            }
            const bool cardinal = (point.bam & 16383) == 0;
            // Half a unit up, so the drop shadow keeps a pixel off the
            // bottom rail too (the glyph box and its shadow are the tape's
            // whole height less a unit); at the one-pixel scale, no shadow.
            const float ink = (cardinal ? 0.95F : 0.7F) * aheadAlpha(delta);
            drawText(target, lx, y + scale - scale / 2, point.label,
                     cardinal ? kInk : Rgb{0.62F, 0.60F, 0.54F}, ink, scale,
                     scale > 1 ? 0.75F * ink : 0.0F);
        }
        const int railY = y;  // the ticks' foot: the tape's own top edge
        if (state.compassTickCount > 0) {
            const int count =
                std::min(state.compassTickCount, static_cast<int>(HudState::kCompassTickMax));
            for (int i = 0; i < count; ++i) {
                const HudState::CompassTick& tick = state.compassTicks[static_cast<std::size_t>(i)];
                const std::int32_t delta = deltaOf(tick.bam);
                if (delta < -kHalfSpan || delta > kHalfSpan) {
                    continue;  // astern: off the tape
                }
                const float near = std::clamp(tick.nearness, 0.0F, 1.0F);
                drawPlaceTick(target, xOf(delta), railY, scale, x, x + stripW, tick.visited,
                              (0.40F + 0.55F * near) * aheadAlpha(delta));
            }
        } else {
            for (const std::int32_t bam : state.placeTickBams) {
                const std::int32_t delta = deltaOf(bam);
                if (delta < -kHalfSpan || delta > kHalfSpan) {
                    continue;
                }
                drawPlaceTick(target, xOf(delta), railY, scale, x, x + stripW, true,
                              0.95F * aheadAlpha(delta));
            }
        }
        if (state.pullTickBam >= 0) {
            // THE ONE FOLLOWED BEARING (D8): amber, the fixed mark's own ink,
            // wider and taller than any place tick and never faded. Astern,
            // it is pegged to the end of the tape on the side to turn toward,
            // so the one bearing being followed is never off the compass.
            const int px = xOf(std::clamp(deltaOf(state.pullTickBam), -kHalfSpan, kHalfSpan));
            const int x0 = std::max(x, px - scale);
            const int x1 = std::min(x + stripW, px + 2 * scale);
            if (x1 > x0) {
                // Stands on the rail beside the place ticks, a unit taller.
                const int top = y - 3 * scale;
                target.fillRect(x0 + std::max(1, scale / 2), top + std::max(1, scale / 2),
                                x1 - x0, 3 * scale, kShadow, 0.6F);
                target.fillRect(x0, top, x1 - x0, 3 * scale, Rgb{0.95F, 0.80F, 0.35F}, 1.0F);
            }
        }
        // THE CENTRE MARK lives IN THE RAIL now: a notch down into the tape
        // sat on the cap of the heading's own letter (round 3: nothing on the
        // HUD touches text).
        target.fillRect(x + stripW / 2 - scale, y - scale, 3 * scale, scale,
                        Rgb{0.95F, 0.80F, 0.35F}, 1.0F);
        return;
    }
    // DISTRICT PHASE D: OFF topBand(), NOT re-derived here. Identical values,
    // one owner -- see the struct's own header on which defect that is about.
    const TopBand band = topBand(target.width(), target.height());
    const int stripH = band.stripH;
    const int x = (target.width() - stripW) / 2;
    const int y = band.stripY;

    target.fillRect(x - scale, y - scale, stripW + 2 * scale, stripH + 2 * scale, kFrame, 0.45F);
    target.fillRect(x, y, stripW, stripH, Rgb{0.05F, 0.05F, 0.07F}, 0.70F);

    // A ribbon of the compass scrolling under a fixed centre mark: 180 degrees
    // of arc across the strip, so a landmark drifts at the rate you turn.
    struct Point {
        const char* label;
        std::int32_t bam;
    };
    const Point points[8] = {
        {"N", 0},      {"NE", 8192},  {"E", 16384},  {"SE", 24576},
        {"S", 32768},  {"SW", 40960}, {"W", 49152},  {"NW", 57344},
    };
    const float pixelsPerBam = static_cast<float>(stripW) / 32768.0F;
    for (const Point& point : points) {
        std::int32_t delta = point.bam - (state.yawBam & 65535);
        delta = ((delta + 32768) & 65535) - 32768;  // to [-32768, 32768)
        const float offset = static_cast<float>(delta) * pixelsPerBam;
        const int px = x + stripW / 2 + static_cast<int>(offset);
        const int labelWidth = textWidth(point.label, scale);
        if (px - labelWidth / 2 < x || px + labelWidth / 2 > x + stripW) {
            continue;
        }
        const bool cardinal = (point.bam & 16383) == 0;
        drawText(target, px - labelWidth / 2, y + scale, point.label,
                 cardinal ? kInk : Rgb{0.62F, 0.60F, 0.54F}, cardinal ? 0.95F : 0.7F, scale);
    }
    // THE PULL PACK: TICKS ON THE RIBBON FOR DISCOVERED NAMED PLACES (owner
    // ruling D8). On the strip's TOP rail -- the frame line above the strip
    // and the strip's own first row, which the letters never reach (their
    // first glyph row is y + scale) and which no drop shadow can cross
    // (shadows fall down and right). Bone for a named place, amber -- the
    // fixed mark's own ink -- for the followed lead's site, and wider, so
    // the eye lines it up with the mark without reading a word; when the two
    // coincide you are facing it. Drawn BEFORE the mark so the mark stays on
    // top. Every tick sits on its TRUE bearing (pull.hpp's pullTickBam, a
    // real atan2): a notch snapped to a compass letter would sit under the
    // letter, not on the bearing. A bearing on a strip of sky, not an arrow
    // in the world: the doctrine's own shape.
    const auto tickDelta = [&](std::int32_t bam) -> std::int32_t {
        std::int32_t delta = (bam & 65535) - (state.yawBam & 65535);
        return ((delta + 32768) & 65535) - 32768;  // to [-32768, 32768)
    };
    const auto tickX = [&](std::int32_t delta) -> int {
        return x + stripW / 2 + static_cast<int>(static_cast<float>(delta) * pixelsPerBam);
    };
    const int tickY = y - scale;
    const auto notch = [&](int px, int halfWidth, const Rgb& ink, float alpha) {
        // A tick at the strip's very edge (a place dead abeam) is clipped to
        // the strip rather than dropped: half a notch at the rail still says
        // "there, just off the arc", which is the fact a body turning wants.
        const int x0 = std::max(x, px - halfWidth);
        const int x1 = std::min(x + stripW, px + halfWidth + scale);
        if (x1 > x0) {
            target.fillRect(x0, tickY, x1 - x0, 2 * scale, ink, alpha);
        }
    };
    for (const std::int32_t bam : state.placeTickBams) {
        const std::int32_t delta = tickDelta(bam);
        if (delta < -16384 || delta > 16384) {
            continue;  // outside the arc: a place has no peg, only the pull does
        }
        notch(tickX(delta), scale / 2, Rgb{0.90F, 0.87F, 0.78F}, 0.95F);
    }
    // LANE H: the stated ticks on the half ribbon too, for a caller that
    // hands them over without asking for the whole circle.
    for (int i = 0; i < std::min(state.compassTickCount, static_cast<int>(HudState::kCompassTickMax));
         ++i) {
        const HudState::CompassTick& tick = state.compassTicks[static_cast<std::size_t>(i)];
        const std::int32_t delta = tickDelta(tick.bam);
        if (delta < -16384 || delta > 16384) {
            continue;
        }
        drawPlaceTick(target, tickX(delta), y, scale, x, x + stripW, tick.visited,
                      0.40F + 0.55F * std::clamp(tick.nearness, 0.0F, 1.0F));
    }
    if (state.pullTickBam >= 0) {
        // BEHIND YOU THE PULL DOES NOT VANISH: it pegs at the nearer rail,
        // half a notch's worth, so a turn keeps something to turn toward.
        const std::int32_t delta = tickDelta(state.pullTickBam);
        const bool behind = delta < -16384 || delta > 16384;
        const int px = behind ? (delta < 0 ? x : x + stripW - scale) : tickX(delta);
        notch(px, behind ? scale / 2 : scale, Rgb{0.95F, 0.80F, 0.35F}, behind ? 0.85F : 1.0F);
    }
    // The fixed mark. One pixel column, at the very top edge of the strip, so
    // it never encroaches on the view.
    target.fillRect(x + stripW / 2, y, scale, 2 * scale, Rgb{0.95F, 0.80F, 0.35F}, 1.0F);

    // UI-EA (LANE HUD): THE SUB-LABEL ROW WAS EMPTIED. The place name used
    // to be printed here every frame; the word diet deleted it -- the
    // threshold plate announces every crossing at the moment it happens, and
    // that plate still settles on this band's own labelY-derived row (see
    // topBand/drawAnnouncePlate), so the geometry the blessed travel frames
    // were taken against has not moved a pixel.
    //
    // THE PULL PACK PUTS ONE LINE BACK, and it is the one line the rest
    // budget grew by (UI-EA-SPEC 1.2 #11): the FOLLOWED LEAD -- "NE 40  THE
    // WEIGHHOUSE" -- which changes every step you walk, so it is a word on
    // screen because it moves, not because it is true. Drawn by drawPullLine
    // from drawHud, AFTER the top-right stack has measured itself, because
    // this is a centred line in the same band as a right-anchored corner and
    // the corner wins -- the announce plate's own rule, one row up.
}

/// THE FOLLOWED LEAD, under the ribbon. Centred on the frame at the minor
/// size (reference material, read deliberately), on the sub-label row the
/// diet emptied. `rightBlock` is what drawTopRight just claimed, and the
/// line's budget is what is left between two of them -- symmetric, because a
/// centred line that stays centred by eating its own left margin is not
/// centred. When the whole line does not fit it sheds the place's leading
/// article first (the map plan's own label rule), then clips with the mark,
/// so the bearing and the paces -- the two numbers that change as you walk
/// -- are never the part that goes.
void drawPullLine(Framebuffer& target, const HudState& state, int rightBlock) {
    if (state.pullLabel.empty()) {
        return;
    }
    const int width = target.width();
    const int height = target.height();
    const int scale = hudScale(height);
    const int minor = hudMinorScale(width, height);
    const int margin = 6 * scale;
    // THREE SCALE UNITS OF AIR OFF THE CORNER, each side: a line that ended
    // flush against SEEN read as one word with it.
    const int budget = width - 2 * (margin + std::max(0, rightBlock) + 3 * scale);
    if (budget <= 0) {
        return;
    }
    std::string line(state.pullLabel);
    if (textWidth(line, minor) > budget) {
        // "NE 40  THE WEIGHHOUSE" -> "NE 40  WEIGHHOUSE": the article is the
        // first thing to go, exactly as casebook_page.cpp's shortPlace and
        // map_view.cpp's label rule remove it.
        const std::size_t gap = line.find("  THE ");
        if (gap != std::string::npos) {
            line.erase(gap + 2, 4);
        }
    }
    if (textWidth(line, minor) > budget) {
        // STILL TOO WIDE: the PLACE is what gets cut, marked, and the two
        // numbers that change as you walk -- the point and the paces in
        // front, the plane behind -- stay whole. The line is "bearing
        // place" or "bearing  place  BELOW", two cells of air between parts.
        // THE CUT IS ON A WORD, and never after an article: "MISSION OF
        // THE.." names nothing, "MISSION.." names the Mission.
        const std::size_t first = line.find("  ");
        const std::size_t tailAt = line.rfind("  ");
        if (first != std::string::npos) {
            const std::string head = line.substr(0, first + 2);
            const bool hasTail = tailAt != std::string::npos && tailAt > first;
            const std::string tail = hasTail ? line.substr(tailAt) : std::string();
            std::string place =
                line.substr(first + 2, hasTail ? tailAt - (first + 2) : std::string::npos);
            const int room = budget - textWidth(head, minor) - textWidth(tail, minor);
            // Whole words off the end until the place and its mark fit, then
            // the articles and joints a cut leaves dangling.
            const auto fits = [&](const std::string& text) {
                return textWidth(text + "..", minor) <= room;
            };
            bool cut = false;
            while (!place.empty() && !fits(place)) {
                const std::size_t space = place.rfind(' ');
                place = space == std::string::npos ? std::string() : place.substr(0, space);
                cut = true;
            }
            for (bool trimmed = true; trimmed && cut;) {
                trimmed = false;
                for (const char* joint : {" THE", " OF", " AND", " O'"}) {
                    const std::string_view word(joint);
                    if (place.size() > word.size() &&
                        place.compare(place.size() - word.size(), word.size(), word) == 0) {
                        place.erase(place.size() - word.size());
                        trimmed = true;
                    }
                }
            }
            if (cut && !place.empty()) {
                place += "..";
            }
            line = place.empty() ? head.substr(0, first) + tail : head + place + tail;
        }
    }
    if (textWidth(line, minor) > budget) {
        line = clipToWidth(line, budget, minor);
    }
    if (line.empty()) {
        return;
    }
    const TopBand band = topBand(width, height);
    const int drawn = textWidth(line, minor);
    // The old sub-label's own ink and strength, so the blessed frames that
    // carried a place name here read the same weight of bone.
    drawText(target, (width - drawn) / 2, band.labelY, line, Rgb{0.86F, 0.82F, 0.68F}, 0.90F,
             minor);
}

/// THE SKILL-UP TOAST, top-left. Oblivion prints "Heavy Armor increased to
/// 39" in the corner mid-fight and never pauses; this is that beat in the
/// HUD's own register -- a plate, the way every announcement in this HUD is a
/// plate, rising through its resting row and drifting out as it fades.
///
/// TOP-LEFT BECAUSE IT IS THE ONE FREE CORNER. The compass owns the top
/// centre and the announce plate under it (a lead opening, a crossing); the
/// hour and the ward's opinion own the top right; the bars own the bottom
/// left and the state rows the bottom centre. A skill rising is the fourth
/// kind of news and it gets the fourth corner, so it never fights the case
/// plate for the one announcement slot and never lands on FISTS UP mid-brawl.
///
/// WHOLE OR SMALLER, NEVER CUT. Its budget is the sky between the left margin
/// and the ribbon's own left edge; it takes the largest size the whole line
/// fits at, and when the longest name in the raws ("CRACKSMANSHIP RISES TO
/// 12") fits at no size -- which is 320x180 -- it breaks into two rows at the
/// name, because a skill name cut in half is not a skill.
void drawSkillToast(Framebuffer& target, const HudState& state) {
    const float fade = std::clamp(state.skillToastFade, 0.0F, 1.0F);
    if (state.skillToast.empty() || fade <= 0.0F) {
        return;
    }
    const int width = target.width();
    const int height = target.height();
    const int scale = hudScale(height);
    const int margin = 6 * scale;
    const int stripW = compassStripWidth(width, height, state.compass360);
    const int stripX = (width - stripW) / 2;
    // Two scale units of air off the ribbon's frame, and the plate's own
    // padding inside the budget (the announce plate's rule).
    // ROUND 3: the plate's whole overhang counted -- the pad both sides and
    // the shadow's unit (2 + 2 + 1), not one side of it. The short count let
    // "HARNESS RISES TO 1" lay its right rail on the 360 tape's frame.
    const int budget = stripX - scale - margin - 2 * scale - 5 * scale;
    if (budget <= 0) {
        return;
    }
    std::string_view rows[2] = {state.skillToast, std::string_view{}};
    int rowCount = 1;
    int plateScale = scale;
    while (plateScale > 1 && textWidth(rows[0], plateScale) > budget) {
        --plateScale;
    }
    if (textWidth(rows[0], plateScale) > budget) {
        // At the name ("CRACKSMANSHIP" / "RISES TO 12") or at a save toast's
        // dash ("AUTOSAVED" / "THE LAST RUN'S IS OLDER AUTOSAVE").
        std::size_t cut = state.skillToast.rfind(" RISES TO ");
        std::size_t skip = 1;
        if (cut == std::string_view::npos) {
            cut = state.skillToast.find(" -- ");
            skip = 4;
        }
        if (cut == std::string_view::npos) {
            return;
        }
        rows[0] = state.skillToast.substr(0, cut);
        rows[1] = state.skillToast.substr(cut + skip);
        rowCount = 2;
        if (textWidth(rows[0], plateScale) > budget || textWidth(rows[1], plateScale) > budget) {
            return;
        }
    }
    int drawn = 0;
    for (int i = 0; i < rowCount; ++i) {
        drawn = std::max(drawn, textWidth(rows[i], plateScale));
    }
    const TopBand band = topBand(width, height);
    const int lift = 3 * scale;
    // Settles on the ribbon's own top row, so the two top blocks share a
    // line -- the corner's rule, mirrored.
    const int settledY = band.stripY + lift;
    const int padX = plateScale * 2;
    // A FULL SCALE UNIT OF PAD, and the text's height counts every row's
    // drop shadow: a plate shallower than the shadow let the letters' feet
    // spill under its bottom rail.
    // AUDIT ROUND 5 (A15): never less than the rail and a pixel of air --
    // at the one-pixel scale "a unit of pad" WAS the rail, and the letters'
    // caps and their shadows sat on it (TextProbe::borderHits).
    const int padY = std::max(plateScale, std::max(1, plateScale / 2) + 1);
    const int textH = rowCount * rowHeight(plateScale);
    const int lowest = settledY + lift + textH + padY;
    if (lowest >= hudCentreRect(width, height).y0) {
        return;
    }
    const float drift = std::clamp(state.skillToastDrift, -1.0F, 1.0F);
    const int y = settledY - static_cast<int>(std::round(drift * static_cast<float>(lift)));
    const int textX = margin + padX;
    drawTextPlate(target, textX - padX, y - padY, textX + drawn + plateScale + padX,
                  y + textH + padY, std::max(1, plateScale / 2), fade);
    // The number ink, the same green the case plate spends on "the trail
    // grew": a level is the one other place on this frame where green means
    // you gained something.
    for (int i = 0; i < rowCount; ++i) {
        drawText(target, textX, y + i * rowHeight(plateScale), rows[i],
                 Rgb{0.62F, 0.88F, 0.56F}, 0.95F * fade, plateScale);
    }
}

/// Top-right: the hour, and then everything the ward, the Watch, your pockets
/// and the dark have to say about you. Right-aligned against the edge, because
/// that is the edge it belongs to.
///
/// THE STACK DROPS ITS LEAST IMPORTANT ROW RATHER THAN CROSSING THE
/// RECTANGLE. Six rows
/// at nine scale units each is 54 units of sky and the exclusion rectangle
/// starts at 39 of them at 320x180 -- so the old stack ran straight through the
/// play space the moment the Watch had heard about you and there was something
/// in your sack. Nothing caught it, because no case ever filled more than three
/// of the six rows at once.
///
/// DISTRICT PHASE D: RETURNS THE WIDTH IT ACTUALLY CLAIMED, and that return
/// value is load-bearing rather than informational. The threshold plate is
/// CENTRED and this stack is RIGHT-ANCHORED, and both live in the top band --
/// so the one question the plate has to be able to ask is "how far left does
/// the corner reach this frame". Every row here is clipped to `width - 2 *
/// margin`, which means a single heat line at its longest can reach past the
/// centre of the frame; a plate that assumed a fixed reserve (hudTopRightReserve
/// deliberately measures only what survives a conversation, which is the clock
/// and the purse) would have been the same class of guess that shipped the
/// lock row through the guild row. This is the measurement, not an estimate:
/// the widest row this call really drew, after the rank-order drops, in pixels.
/// 0 when the corner drew nothing at all.
/// LANE H: ONE TIMED EFFECT AS AN ICON. A dark disc, a ring around it whose
/// lit arc drains clockwise from twelve o'clock as the effect runs down, and
/// the effect's two-letter monogram in the middle. No icon art exists in the
/// content tree, so the icon is drawn rather than loaded -- and a monogram is
/// what a ledger would write, which is this HUD's register.
///
/// Per pixel across one small square, no allocation: at 1920x1080 the ring
/// is 52 pixels across, under three thousand tests a frame for four of them.
void drawEffectIcon(Framebuffer& target, int x0, int y0, int d, int unit,
                    const HudState::EffectIcon& icon) {
    const float fade = std::clamp(icon.fade, 0.0F, 1.0F);
    if (fade <= 0.0F || d <= 2) {
        return;
    }
    const float remaining = std::clamp(icon.remaining, 0.0F, 1.0F);
    const float r = static_cast<float>(d) * 0.5F;
    const float thick = static_cast<float>(std::max(1, unit + unit / 2));
    // The last fifth runs warm: an effect about to lapse is the one fact in
    // this corner worth noticing without reading.
    const Rgb lit = remaining < 0.2F ? Rgb{0.94F, 0.70F, 0.36F} : Rgb{0.68F, 0.74F, 0.94F};
    const Rgb spent{0.32F, 0.32F, 0.38F};
    constexpr float kTwoPi = 6.2831853F;
    for (int py = 0; py < d; ++py) {
        const float dy = static_cast<float>(py) + 0.5F - r;
        int runStart = -1;
        int runKind = 0;  // 0 none, 1 disc, 2 lit ring, 3 spent ring
        const auto flush = [&](int end) {
            if (runStart < 0 || runKind == 0) {
                return;
            }
            const int w = end - runStart;
            if (runKind == 1) {
                target.fillRect(x0 + runStart, y0 + py, w, 1, kPlateBlack, 0.62F * fade);
            } else {
                target.fillRect(x0 + runStart, y0 + py, w, 1, runKind == 2 ? lit : spent,
                                (runKind == 2 ? 0.95F : 0.70F) * fade);
            }
        };
        for (int px = 0; px <= d; ++px) {
            int kind = 0;
            if (px < d) {
                const float dx = static_cast<float>(px) + 0.5F - r;
                const float dist = std::sqrt(dx * dx + dy * dy);
                if (dist <= r) {
                    if (dist >= r - thick) {
                        float a = std::atan2(dx, -dy);
                        if (a < 0.0F) {
                            a += kTwoPi;
                        }
                        kind = (a / kTwoPi) >= 1.0F - remaining ? 2 : 3;
                    } else {
                        kind = 1;
                    }
                }
            }
            if (kind != runKind) {
                flush(px);
                runStart = px;
                runKind = kind;
            }
        }
    }
    if (!icon.monogram.empty()) {
        const std::string_view mono = icon.monogram.substr(0, std::min<std::size_t>(2, icon.monogram.size()));
        const int w = textWidth(mono, unit);
        drawText(target, x0 + (d - w) / 2, y0 + (d - kGlyphH * unit) / 2, mono,
                 Rgb{0.90F, 0.88F, 0.82F}, 0.95F * fade, unit);
    }
}

/// The icon's diameter at this frame: two glyphs and two units of air a side
/// at the reading register.
[[nodiscard]] int effectIconDiameter(int minor) noexcept {
    return (2 * kGlyphAdvance + 3) * minor;
}

int drawTopRight(Framebuffer& target, const HudState& state) {
    const int scale = hudScale(target.height());
    const int minor = hudMinorScale(target.width(), target.height());
    const int margin = 6 * scale;
    const int ceiling = hudCentreRect(target.width(), target.height()).y0;
    // The same three scale units from the edge the compass ribbon starts at, so
    // the two top blocks share a line.
    int y = 3 * scale;
    // DISTRICT PHASE D. The widest row this call actually puts on the frame --
    // see the header on why the threshold plate needs it measured and not
    // guessed. Every drawText below feeds it, so a row added later cannot
    // forget to.
    int claimed = 0;

    // LANE H: THE TIMED EFFECTS, FIRST, ON THE TOP LINE. Icons, oldest at the
    // edge, newest inboard -- the corner's most-read fact in a fight is how
    // long the hold has left, and a ring says it without a number. While a
    // menu owns the frame they stand in a column, each named beside its ring
    // (the tooltip). Nothing at all when none is live, so the corner is the
    // corner it always was.
    {
        const int d = effectIconDiameter(minor);
        const int gap = 2 * minor;
        int live = 0;
        for (const HudState::EffectIcon& icon : state.effectIcons) {
            if (!icon.monogram.empty() && icon.fade > 0.0F) {
                ++live;
            }
        }
        if (live > 0 && y + d <= ceiling) {
            if (!state.effectNamesShown) {
                int cursor = target.width() - margin;
                for (const HudState::EffectIcon& icon : state.effectIcons) {
                    if (icon.monogram.empty() || icon.fade <= 0.0F) {
                        continue;
                    }
                    drawEffectIcon(target, cursor - d, y, d, minor, icon);
                    cursor -= d + gap;
                }
                claimed = std::max(claimed, target.width() - margin - (cursor + gap));
                y += d + 2 * minor;
            } else {
                const int rowBudget =
                    std::max(0, target.width() - 2 * margin - d - gap - kGlyphAdvance * minor);
                for (const HudState::EffectIcon& icon : state.effectIcons) {
                    if (icon.monogram.empty() || icon.fade <= 0.0F) {
                        continue;
                    }
                    if (y + d > ceiling) {
                        break;
                    }
                    const int iconX = target.width() - margin - d;
                    drawEffectIcon(target, iconX, y, d, minor, icon);
                    // The name in a word, never a stub: clipToWidth marks a
                    // cut, and a name that must be cut is still a name.
                    char line[64];
                    const std::size_t n = std::min(icon.name.size(), sizeof(line) - 1);
                    icon.name.copy(line, n);
                    line[n] = '\0';
                    std::string_view text(line, n);
                    int w = textWidth(text, minor);
                    while (w > rowBudget && !text.empty()) {
                        text.remove_suffix(1);
                        w = textWidth(text, minor);
                    }
                    // A glyph of air between the name's scrim and the ring
                    // (round 3: the name's last letter sat on the ring).
                    const int tx = iconX - gap - kGlyphAdvance * minor - w;
                    const int ty = y + (d - kGlyphH * minor) / 2;
                    target.fillRect(tx - minor, ty - minor, w + 2 * minor,
                                    (kGlyphH + 2) * minor, kPlateBlack,
                                    0.55F * std::clamp(icon.fade, 0.0F, 1.0F));
                    drawText(target, tx, ty, text, Rgb{0.80F, 0.84F, 0.94F},
                             0.95F * std::clamp(icon.fade, 0.0F, 1.0F), minor);
                    claimed = std::max(claimed, d + gap + w + minor);
                    y += d + minor;
                }
                y += minor;
            }
        }
    }

    // UI-EA (LANE HUD): THE CLOCK IS EARNED TEXT. clockFade is Session's own
    // EasedToggle -- up on an hour tick, a time charge or the wait page,
    // asleep otherwise -- and a fully asleep clock costs neither its row nor
    // its width: the corner packs up as if it were never there, exactly what
    // "absence costs nothing" has meant on this stack since polish-1.
    const float clockFade = std::clamp(state.clockFade, 0.0F, 1.0F);
    if (state.timeOfDaySeconds >= 0 && clockFade > 0.0F && y + rowHeight(scale) <= ceiling) {
        const int hour = (state.timeOfDaySeconds / 3600) % 24;
        const int minute = (state.timeOfDaySeconds / 60) % 60;
        const char text[6] = {static_cast<char>(48 + hour / 10),
                              static_cast<char>(48 + hour % 10),
                              ':',
                              static_cast<char>(48 + minute / 10),
                              static_cast<char>(48 + minute % 10),
                              0};
        const std::string_view clock(text);
        claimed = std::max(claimed, textWidth(clock, scale));
        drawText(target, target.width() - margin - textWidth(clock, scale), y, clock, kInk,
                 0.9F * clockFade, scale);
        y += rowHeight(scale) + 1;
    }

    // Every remaining row, in the order they have always been drawn in, each
    // carrying its place in the queue -- 1 is the last row this stack would ever
    // give up. When it runs out of room above the rectangle the row with the
    // HIGHEST number goes, not the one at the bottom: a burglar reads the
    // stealth line every second and the ward's opinion of him once a week.
    struct Row {
        std::string_view text;
        Rgb ink;
        float alpha;
        int rank;
    };
    // Ten now (was 6): the held-effects build adds up to four live-hold rows.
    std::array<Row, 10> rows{};
    std::size_t count = 0;
    // UI-EA (LANE HUD): AN INVISIBLE ROW COSTS NOTHING. Every row's cache
    // outlives its own fade on purpose (so the fade has words to fade), which
    // used to mean a row eased to zero still claimed a slot and pushed live
    // rows down the sky while drawing no ink at all. With most of this stack
    // asleep at rest that ghost cost would be most of the corner, so a row at
    // zero alpha is skipped before it can take a slot -- visually a no-op for
    // every caller there has ever been.
    const auto add = [&](std::string_view text, const Rgb& ink, float alpha, int rank) {
        if (!text.empty() && alpha > 0.0F && count < rows.size()) {
            rows[count++] = Row{text, ink, alpha, rank};
        }
    };
    // EVERY ROW HERE IS RIGHT-ANCHORED, AND CLIPPED TO WHAT THE FRAME
    // ACTUALLY HAS, not to a count session.cpp guessed. An anchor only
    // protects the edge it is anchored TO: an unclipped row wide enough to
    // overrun starts its draw at a negative x and loses its own FRONT off
    // the LEFT edge instead, which is the higher-priority half of every one
    // of these (heatLabel's "CONDEMNED  WANTED" reads before "HEAT 84"). See
    // test_render.cpp's "a bottom-band or top-right label does not run off
    // the frame at an off-16:9 window" -- a 320x180/640x360/960x540 capture
    // never has the aspect ratio to catch this, and --width/--height (see
    // main.cpp) are independent flags with no aspect check between them.
    // ROUND 5: less the plate's own side padding (padX below), so the plate,
    // not just its letters, stays inside the margin.
    const int rowBudget = std::max(
        0, target.width() - 2 * margin - 2 * std::max(2 * minor, minor + std::max(1, minor / 2) + 1));
    std::string purse;
    if (state.coin >= 0) {
        // UI-EA (LANE HUD): the purse wakes on a coin delta and sleeps after
        // -- purseFade is Session's toggle, default 1 for every hand-built
        // state, and add() above drops the row whole once it is fully asleep.
        purse = clipToWidth(std::to_string(std::min(state.coin, 99999)) + " C", rowBudget, minor);
        add(purse, Rgb{0.82F, 0.72F, 0.38F}, 0.9F * std::clamp(state.purseFade, 0.0F, 1.0F), 3);
    }
    // PLANNING SPRINT (item #2, the sweep). `* clamp(state.*Fade)`, THE SAME
    // MULTIPLY stealthLabel already carries below -- see HudState::
    // standingFade's own header. A caller that never heard of it gets the
    // default 1.0, which is a no-op.
    // Rank 10 now (was 6): the held-effects build slotted its four rows in at
    // 5-8 and pushed the sack to 9 -- the ward's opinion is still the first
    // row this stack gives up, which was the whole argument for ranking it
    // last, and a hold with a live clock outranks both the sack and the
    // opinion: it is the row a caster reads every second it counts down.
    const std::string standing = clipToWidth(state.standingLabel, rowBudget, minor);
    add(standing, state.standingInk, 0.82F * std::clamp(state.standingFade, 0.0F, 1.0F), 10);
    // Red for anything the ward has decided about you -- a warrant, a hand
    // taken, a rope waiting -- and ash for the rest. Checked against the
    // UNCLIPPED label: the keyword is always at the front and clipping only
    // ever removes the tail (clipToWidth), so the colour cannot be lost by
    // it even when the words that explain it are.
    const bool wanted = state.heatLabel.find("WANTED") != std::string_view::npos ||
                        state.heatLabel.find("MAIMED") != std::string_view::npos ||
                        state.heatLabel.find("CONDEMNED") != std::string_view::npos;
    const std::string heat = clipToWidth(state.heatLabel, rowBudget, minor);
    add(heat, wanted ? Rgb{0.88F, 0.34F, 0.26F} : Rgb{0.70F, 0.62F, 0.50F},
        0.86F * std::clamp(state.heatFade, 0.0F, 1.0F), 2);
    const std::string stash = clipToWidth(state.stashLabel, rowBudget, minor);
    add(stash, Rgb{0.58F, 0.66F, 0.52F}, 0.84F * std::clamp(state.stashFade, 0.0F, 1.0F), 9);
    // FIRST-PERSON COMBAT (S13). What the hand is holding. Ranked between the
    // holds and the purse, and that ordering is an argument: a readied
    // crafting is read in a fight, a sack is read at a door, and the ward's
    // week-old opinion goes first when the sky runs out.
    const std::string spell = clipToWidth(state.spellLabel, rowBudget, minor);
    add(spell, Rgb{0.66F, 0.58F, 0.76F}, 0.86F * std::clamp(state.spellFade, 0.0F, 1.0F), 4);
    // HELD-EFFECTS BUILD. Every live hold, name and clock, directly under the
    // CAST row that laid it and in the same violet family -- the two are one
    // subject read at one glance. Later rows carry later ranks, so when the
    // sky runs out the NEWEST hold is the first of the four to step aside:
    // the oldest clock is the one nearest to mattering.
    std::array<std::string, 4> effects{};
    for (std::size_t i = 0; i < state.effectLabels.size(); ++i) {
        effects[i] = clipToWidth(state.effectLabels[i], rowBudget, minor);
        add(effects[i], Rgb{0.58F, 0.66F, 0.78F},
            0.86F * std::clamp(state.effectFades[i], 0.0F, 1.0F), 5 + static_cast<int>(i));
    }
    // Green while the room cannot see you, amber the moment it can. Checked
    // against the UNCLIPPED label for the identical reason: SEEN is always
    // the first word.
    const bool seen = state.stealthLabel.substr(0, 4) == "SEEN";
    const std::string stealth = clipToWidth(state.stealthLabel, rowBudget, minor);
    add(stealth, seen ? Rgb{0.86F, 0.66F, 0.28F} : Rgb{0.44F, 0.72F, 0.50F},
        0.86F * std::clamp(state.stealthFade, 0.0F, 1.0F), 1);

    // THE GAP IS ONE PIXEL SHORT OF THE OBVIOUS ONE, AND THAT BOUGHT A ROW.
    // rowHeight already carries the drop shadow, so the visible gap between
    // rows is this on top of it. At 1280x720 a gap of `minor` put the fifth row
    // two pixels past the exclusion rectangle and the stack dropped the ward's
    // opinion of the player on the one resolution with the most sky to spare.
    // ROUND 5 (the director): THE STACK STANDS ON A PLATE, CLEAR OF THE TAPE.
    // "SEEN  LIT 99  QUIET" was bare yellow on the Gull's cream plaster, and
    // WANTED FOR BLOOD sat on the compass's own frame at 720 (1 px at 1440).
    // One plate under every row -- rail, air, the shadow's unit under the
    // last row -- and the gutter (TextProbe::gutterFor) between it and the
    // tape. A row too wide for the room beside the tape breaks at its own
    // double space ("WANTED FOR BLOOD" / "HEAT 60"); one that still can't
    // fit takes the whole stack down under the compass block.
    const int step = rowHeight(minor) + std::max(1, minor - 1);
    const int rail = std::max(1, minor / 2);
    const int air = std::max(1, minor / 2);
    const int padY = rail + air;
    const int padBelow = minor + rail + air;
    const int padX = std::max(2 * minor, minor + rail + 1);
    const int gutter = TextProbe::gutterFor(target.height());
    const int stripW = compassStripWidth(target.width(), target.height(), true);
    const int tapeRight = (target.width() - stripW) / 2 + stripW + scale;
    const TopBand band = topBand(target.width(), target.height());
    const int tapeBottom = band.bottom + minor;  // the tape and the line under it
    const int right = target.width() - margin;   // the plate's outer edge
    const int sideRoom = right - padX - (tapeRight + gutter + padX);
    struct Line {
        std::string text;
        Rgb ink;
        float alpha;
        int rank;
    };
    std::vector<Line> lines;
    lines.reserve(count + 4);
    for (std::size_t i = 0; i < count; ++i) {
        std::string text(rows[i].text);
        while (textWidth(text, minor) > sideRoom) {
            const std::size_t cut = text.rfind("  ");
            if (cut == std::string::npos || cut == 0) {
                break;
            }
            std::string head = text.substr(0, cut);
            std::string tail = text.substr(cut + 2);
            if (textWidth(head, minor) > sideRoom) {
                break;  // the head alone won't fit either: the stack goes down
            }
            lines.push_back(Line{std::move(head), rows[i].ink, rows[i].alpha, rows[i].rank});
            text = std::move(tail);
        }
        lines.push_back(Line{std::move(text), rows[i].ink, rows[i].alpha, rows[i].rank});
    }
    bool clearOfTape = y - padY >= tapeBottom + gutter;
    for (const Line& line : lines) {
        if (!clearOfTape && textWidth(line.text, minor) > sideRoom) {
            y = tapeBottom + gutter + padY;
            clearOfTape = true;
        }
    }
    y = std::max(y, padY + TextProbe::edgeFor(target.height()));
    std::size_t room = 0;
    while (y + static_cast<int>(room) * step + rowHeight(minor) + padBelow <= ceiling) {
        ++room;
    }
    while (lines.size() > room) {
        std::size_t last = 0;
        for (std::size_t i = 1; i < lines.size(); ++i) {
            if (lines[i].rank > lines[last].rank) {
                last = i;
            }
        }
        lines.erase(lines.begin() + static_cast<std::ptrdiff_t>(last));
    }
    if (!lines.empty()) {
        int widest = 0;
        float strongest = 0.0F;
        for (const Line& line : lines) {
            widest = std::max(widest, textWidth(line.text, minor));
            strongest = std::max(strongest, line.alpha);
        }
        const int count2 = static_cast<int>(lines.size());
        const int px0 = right - widest - 2 * padX;
        const int py0 = y - padY;
        const int py1 = y + (count2 - 1) * step + kGlyphH * minor + padBelow;
        // ROUND 5 (the director): backed, always. "SEEN LIT 99 QUIET" in
        // yellow straight on lit plaster read as nothing; the HUD is drawn
        // over the 3D frame it cannot see, so the plate is never a guess.
        drawTextPlate(target, px0, py0, right, py1, rail,
                      0.80F * std::min(1.0F, strongest / 0.86F));
        for (const Line& line : lines) {
            drawText(target, right - padX - textWidth(line.text, minor), y, line.text, line.ink,
                     line.alpha, minor);
            y += step;
        }
        claimed = std::max(claimed, widest + 2 * padX);
    }
    return claimed;
}

/// DISTRICT PHASE D: THE THRESHOLD MOMENT -- the place the player has just
/// crossed into, announced once and briefly. See HudState::placePlate for what
/// it is and, more to the point, what it deliberately is not.
///
/// UNDER THE RIBBON, ON THE RIBBON'S OWN BAND. The compass already owns the
/// top centre and its sub-label already carries this exact string as reference
/// material; the plate is the same fact said once, LOUDLY, at the instant it
/// becomes true, and then it gets out of the way. Putting it anywhere else
/// would have meant either a title card in the play space (which this file's
/// own header forbids outright) or a second place-name element somewhere the
/// eye has no reason to be.
///
/// IT GIVES WAY TO THE CORNER, NOT THE OTHER WAY ROUND. `rightBlock` is the
/// width drawTopRight just measured for itself, and the plate's whole budget
/// is what is left between two of them -- symmetric, because the plate is
/// centred and a plate that stays centred by eating its own left margin is not
/// centred. When the corner is full the plate is drawn a size down, then
/// clipped, and then dropped; the hour, the sack and a warrant are up every
/// frame and this is up for two seconds.
///
/// AND IT IS DROPPED RATHER THAN DRAWN LOW. The lowest the drift can put it
/// (drift == -1, the instant of the crossing) is what gets checked against the
/// exclusion rectangle, so a frame short enough for the plate's own travel to
/// reach the play space simply does not get one -- BottomBand::take()'s rule,
/// applied at the other edge and for the same reason.
///
/// THE CASEBOOK PASS MADE IT SERVE TWO NOTICES rather than one. The lead-opened
/// plate (HudState::casePlate) is the same shape saying the same kind of thing
/// -- an edge, once, then gone -- and it wants the same slot, so the text, the
/// fade, the drift and the ink arrive as arguments and drawHud picks which
/// notice is on the frame. Two announcements stacked in one band is two notices
/// fighting; the case plate OUTRANKS the crossing, because a lead opening is
/// rarer and is the thing that was never visible at all.
void drawAnnouncePlate(Framebuffer& target, std::string_view text, float rawFade, float rawDrift,
                       const Rgb& ink, int rightBlock) {
    const float fade = std::clamp(rawFade, 0.0F, 1.0F);
    if (text.empty() || fade <= 0.0F) {
        return;
    }
    const int width = target.width();
    const int height = target.height();
    const int scale = hudScale(height);
    const int margin = 6 * scale;
    // THE PLATE'S OWN PADDING IS INSIDE THE BUDGET, at the widest it can be
    // (padX below is 2 * plateScale, and plateScale never exceeds scale). A
    // budget that measured only the text would have let the black field and
    // its bone rail stick two or three pixels into the corner -- the whole
    // point of measuring instead of estimating, lost on the last four pixels.
    const int budget = width - 2 * (margin + std::max(0, rightBlock) + 2 * scale);
    if (budget <= 0) {
        return;
    }
    // THE ALERT ROW'S LADDER FOR ITS FIRST STEP AND NOT ITS SECOND: a size
    // smaller beats a cut, and here a cut is worse than nothing at all.
    //
    // WHOLE OR NOT AT ALL, and that is a real difference from the alert row
    // rather than an oversight. The alert is a SENTENCE, and clipToWidth
    // exists because the front of a bouncer's warning still carries the
    // warning ("KLED TARBECK: THAT IS YOUR ONE..."). A place name is four
    // words and the front of it is not a shorter name -- "THE GILDED GULL -
    // ROOMS" cut to what a full corner leaves at 1280x720 is "TH..", which is
    // not an announcement of anywhere. So the plate takes the largest size the
    // whole name fits at, and if the whole name fits at no size it is dropped,
    // exactly as it is dropped when the band is too short.
    int plateScale = scale;
    while (plateScale > 1 && textWidth(text, plateScale) > budget) {
        --plateScale;
    }
    const int drawn = textWidth(text, plateScale);
    if (drawn > budget) {
        return;
    }
    const int textX = (width - drawn) / 2;

    const TopBand band = topBand(width, height);
    // THE WHOLE TRAVEL FITS UNDER THE RIBBON BLOCK, NOT JUST THE SETTLED ROW.
    // The plate keeps rising as it fades, so its HIGHEST point (drift == +1,
    // the last frame of the fade) is `lift` above where it settles -- and the
    // first version of this measured the gap from the settled row only, which
    // put the top of the plate through the place-name sub-label's own drop
    // shadow on the last frame of every announcement. The clearance is
    // measured from the top of the travel: one full lift plus a register row
    // of air, which is more than the sub-label's minor row and shadow can be.
    const int lift = 3 * scale;
    const int settledY = band.bottom + lift + 3 * scale;
    // AUDIT ROUND 5 (A15): one more at the one-pixel scale, where two units
    // left the last letter's shadow on the right rail.
    const int padX = std::max(plateScale * 2, plateScale + std::max(1, plateScale / 2) + 1);
    // AUDIT ROUND 5 (A15): the rail alone was the pad, so the capitals sat on
    // the top rail and their shadows broke the bottom one. The rail, then
    // half a unit of air (never under a pixel) above the cap line; under the
    // glyph box the shadow's unit as well (TextProbe::borderHits).
    const int rail = std::max(1, plateScale / 2);
    const int air = std::max(1, plateScale / 2);
    const int padY = rail + air;
    const int padBelow = plateScale + rail + air;
    const int lowest = settledY + lift + kGlyphH * plateScale + padBelow;
    if (lowest >= hudCentreRect(width, height).y0) {
        return;
    }
    const float drift = std::clamp(rawDrift, -1.0F, 1.0F);
    const int y = settledY - static_cast<int>(std::round(drift * static_cast<float>(lift)));
    drawTextPlate(target, textX - padX, y - padY, textX + drawn + padX,
                  y + kGlyphH * plateScale + padBelow, rail, fade);
    // kInk, not the alert's amber. This is the HUD's own register saying where
    // you are, not the house telling you to get out.
    drawText(target, textX, y, text, ink, 0.95F * fade, plateScale);
}

// ---------------------------------------------------------------------------
// THE CROSSHAIR PASS -- the reticle, and the prompt hanging off it
// ---------------------------------------------------------------------------

/// Keys and verbs are yellow. The reference's colour table (the "Colour
/// discipline" section of docs/design/UI-REFERENCE-TERMINAL.md) gives one
/// colour per ROLE, and this row is entirely role: a binding and the verb it
/// runs.
constexpr Rgb kAimVerb{0.92F, 0.80F, 0.38F};
/// The qualifier beside the subject -- a trade, a state, what you came for.
/// The third thing read, not the loudest -- but KIT FIX PASS: the original
/// {0.60, 0.58, 0.52} (luma ~0.58) is a note read against whatever ground
/// sits behind the reticle, not a fixed backdrop the way a menu row is, and
/// a real capture (docs/frames/kit/kit-take-960x540.png, "ROPE  48DR" over
/// open sky and a sunlit crate) showed the weight number nearly vanish --
/// the scrim behind this row only darkens the ground in proportion to how
/// bright it reads, and a note this close to mid-grey still loses to a
/// bright sky even scrimmed. Raised to a bright, slightly warm bone so it
/// reads unaided against ground the scrim under-corrects for, while staying
/// visibly quieter than kAimVerb's saturated gold -- still the third thing
/// read, just no longer an invisible one.
constexpr Rgb kAimNote{0.82F, 0.80F, 0.74F};

/// ONE ACCENT PER KIND OF THING A CROSSHAIR CAN LAND ON. Scannable by hue
/// before a word of it is read, which is the whole argument for entity accents
/// in the reference, applied to the one element that appears every second of
/// play.
[[nodiscard]] Rgb aimAccent(int kind) noexcept {
    switch (static_cast<AimKind>(kind)) {
        case AimKind::Person:
            return Rgb{0.90F, 0.72F, 0.58F};  // warm, because it is a body
        case AimKind::Place:
            return Rgb{0.78F, 0.84F, 0.90F};  // cool stone
        case AimKind::Thing:
            return Rgb{0.88F, 0.78F, 0.50F};  // brass and lids
        case AimKind::Clue:
            // THE CASE HAS ITS OWN COLOUR AND NOTHING ELSE ON THIS HUD USES
            // IT. The reference bracket-labels a check in magenta for exactly
            // this reason; a player has to be able to tell "this is the
            // investigation" from "this is a door" without reading.
            return Rgb{0.76F, 0.58F, 0.88F};
        case AimKind::Owned:
            // KIT BUILD. SOMEBODY'S. The reference's red hand, in this HUD's
            // own ink: warm enough to read as a warning before the THEIRS
            // note is, and nothing else on the frame wears it -- the brawl
            // washes are alpha blends, not an accent.
            return Rgb{0.92F, 0.46F, 0.40F};
        case AimKind::Nothing:
        default:
            return Rgb{0.74F, 0.72F, 0.66F};
    }
}

/// LANE H: HOW THIS PERSON TAKES YOU, as one small mark in front of their
/// name -- the disposition the ledger already keeps (sim::Attitude), never a
/// number. Chevrons, because a chevron has a direction before it has a
/// colour: down is against you, up is toward you, a dash is nothing either
/// way. Hostile and kin get a second mark, so the ends of the scale read
/// apart from the middle at a glance. Five units wide, six tall: one glyph.
void drawAttitudeGlyph(Framebuffer& target, int x, int y, int unit, int attitude, float alpha,
                       const CentreRect& fence) {
    struct Look {
        Rgb ink;
        int chevrons;  // signed: + up (toward you), - down (against you), 0 dash
        bool dot;
    };
    Look look{Rgb{0.80F, 0.78F, 0.70F}, 0, false};
    switch (attitude) {
        case 0: look = {Rgb{0.92F, 0.38F, 0.34F}, -2, false}; break;  // hostile
        case 1: look = {Rgb{0.62F, 0.70F, 0.82F}, -1, false}; break;  // cold
        case 2: look = {Rgb{0.80F, 0.78F, 0.70F}, 0, false}; break;   // neutral
        case 3: look = {Rgb{0.92F, 0.76F, 0.40F}, 1, false}; break;   // warm
        case 4: look = {Rgb{0.56F, 0.84F, 0.52F}, 2, false}; break;   // friend
        case 5: look = {Rgb{0.95F, 0.82F, 0.42F}, 2, true}; break;    // kin
        default: return;
    }
    const auto dot = [&](int gx, int gy, const Rgb& colour, float a) {
        const int px = x + gx * unit;
        const int py = y + gy * unit;
        const int x0 = std::max(px, fence.x0);
        const int y0 = std::max(py, fence.y0);
        const int x1 = std::min(px + unit, fence.x1);
        const int y1 = std::min(py + unit, fence.y1);
        if (x1 > x0 && y1 > y0) {
            target.fillRect(x0, y0, x1 - x0, y1 - y0, colour, a);
        }
    };
    // Each mark is laid twice, shadow then ink, the font's own one-unit drop.
    for (int pass = 0; pass < 2; ++pass) {
        const int off = pass == 0 ? 1 : 0;
        const Rgb& colour = pass == 0 ? kShadow : look.ink;
        const float a = pass == 0 ? alpha * 0.75F : alpha;
        const auto at = [&](int gx, int gy) { dot(gx + off, gy + off, colour, a); };
        if (look.chevrons == 0) {
            for (int gx = 0; gx < 4; ++gx) {
                at(gx, 3);
            }
            continue;
        }
        const int count = look.chevrons < 0 ? -look.chevrons : look.chevrons;
        const bool up = look.chevrons > 0;
        // One chevron is three rows: the point, then the two arms opening.
        const int top = count == 2 ? 0 : 1;
        for (int c = 0; c < count; ++c) {
            const int base = top + c * 3;
            for (int r = 0; r < 3; ++r) {
                const int row = up ? base + r : base + 2 - r;
                if (r == 0) {
                    at(2, row);
                } else {
                    at(2 - r, row);
                    at(2 + r, row);
                }
            }
        }
        if (look.dot) {
            // KIN: the two arms of the top chevron capped, a crown of it.
            at(0, 0);
            at(4, 0);
        }
    }
}

/// The reticle, and the two rows up and to the right of it.
///
/// NOT A FRAMED PANE, on purpose and per the spec: no border motif, no rule,
/// no plate, no panel grid. What it does carry is a SCRIM -- a soft dark field
/// behind each row at low alpha, no border -- because this is the one surface
/// in the game guaranteed to be drawn over whatever the player happens to be
/// looking at, and the 1px drop shadow that carries the bottom band over a
/// street does not carry a name over a lit sky.
///
/// EVERY PIXEL IS CLAMPED TO hudAimRect. The prompt takes a proper noun
/// straight off the sign table and a trade off the roster; neither has a
/// length this file controls.
void drawAim(Framebuffer& target, const HudState& state) {
    // ACTION-COMBAT BUILD (section 5, channel 1). THE RETICLE IS THE WEAPON, so
    // it draws during a swing hold even with nothing in reach: the interact
    // prompt (aimVerb) is no longer the sole gate -- a live charge fraction
    // draws the reticle on its own, and only the two prompt ROWS below still
    // ride the interact verb. At rest (no verb, no charge) it still returns.
    const float charge = std::clamp(state.aimChargeFrac, 0.0F, 1.0F);
    const bool charging = charge > 0.0F;
    if (state.aimVerb.empty() && !charging) {
        return;
    }
    const float alpha = std::clamp(state.interactFade, 0.0F, 1.0F);
    // The reticle rides its OWN alpha: loud while charging (a deliberate press
    // earns feedback even over nothing), the interact fade otherwise.
    const float reticleAlpha = charging ? std::max(alpha, 0.85F) : alpha;
    if (reticleAlpha <= 0.0F) {
        return;
    }
    const int width = target.width();
    const int height = target.height();
    const AimBox box = aimBox(width, height);
    const CentreRect fence = hudAimRect(width, height);
    // THE ACCENT TAKES THE WARM CHARGE HUE at the hard threshold -- a swing
    // about to land twice as hard reads hot -- and the subject's accent
    // otherwise.
    const Rgb warmCharge{0.95F, 0.55F, 0.20F};
    const Rgb accent = state.aimChargeHard ? warmCharge : aimAccent(state.aimKind);
    // BRIGHT when something is in reach to interact with OR a body sits on the
    // look-ray a swing would land on -- the reticle answering "this will hit".
    const bool onSomething = static_cast<AimKind>(state.aimKind) != AimKind::Nothing ||
                             state.aimChargeOnLine;

    // Clamped fill. Everything below goes through it, reticle included.
    const auto fill = [&](int x, int y, int w, int h, const Rgb& colour, float a) {
        const int x0 = std::max(x, fence.x0);
        const int y0 = std::max(y, fence.y0);
        const int x1 = std::min(x + w, fence.x1);
        const int y1 = std::min(y + h, fence.y1);
        if (x1 > x0 && y1 > y0) {
            target.fillRect(x0, y0, x1 - x0, y1 - y0, colour, a);
        }
    };

    // THE RETICLE. Four ticks around an open centre. It brightens and takes
    // the subject's accent when something is in reach and sits back to a dim
    // bone when nothing is -- the reference frame's "the spatial view
    // highlights the current interaction target", in eight small rectangles.
    const float tickAlpha = (onSomething ? 0.85F : 0.40F) * reticleAlpha;
    const int half = box.unit / 2;
    // THE TICKS RETRACT toward centre across the hold: each slides inward by up
    // to one gap-unit as the charge fills, so the reticle visibly closes on the
    // aim point the longer the swing is held. Zero pull at rest, so an ordinary
    // interact reticle is drawn at exactly the pixels it always was.
    const int pull = static_cast<int>(std::lround(charge * static_cast<float>(box.gap)));
    const int ticks[4][4] = {
        {box.cx - box.reach + pull, box.cy - half, box.arm, box.unit},
        {box.cx + box.gap - pull, box.cy - half, box.arm, box.unit},
        {box.cx - half, box.cy - box.reach + pull, box.unit, box.arm},
        {box.cx - half, box.cy + box.gap - pull, box.unit, box.arm},
    };
    for (const auto& tick : ticks) {
        // THE FONT'S OWN DROP SHADOW, ON A SHAPE THAT IS NOT A GLYPH. The
        // first bright capture of this pass (docs/frames/crosshair/) put a
        // warm reticle over a pale noon sea and it very nearly vanished --
        // the same failure drawText's one-pixel shadow exists to stop, on the
        // one element that has to survive being pointed at anything.
        fill(tick[0] + box.unit, tick[1] + box.unit, tick[2], tick[3], kShadow,
             tickAlpha * 0.75F);
    }
    for (const auto& tick : ticks) {
        fill(tick[0], tick[1], tick[2], tick[3], accent, tickAlpha);
    }

    // A row's own scrim: sized to what is about to be drawn on it, one unit of
    // air around it, and no border. Drawn first so it never paints over ink.
    //
    // AND IT IS PAID FOR BY THE PIXEL, NOT BY THE FRAME.
    //
    // The first measurement of this pass put the street HUD's claimed area up
    // by three points of the frame, nearly all of it this rectangle -- which
    // is the exact thing the owner's "just be more careful with real estate"
    // was about. But the capture over a noon sea (docs/frames/crosshair/) is
    // just as real: the 4x6 font's own drop shadow carries a row over a dark
    // street and does NOT carry a name over a pale sky.
    //
    // So the scrim reads the ground it is about to sit on and charges for
    // exactly as much as that ground costs. Over the ward at night it is
    // effectively not there; over sky, sea or a lit doorway it comes up. The
    // ramp is CONTINUOUS rather than a threshold on purpose -- a step would
    // pop the plate on and off as the player turned, which is worse than
    // either state.
    const auto groundLuma = [&](int x, int y, int w, int h) {
        const int x0 = std::clamp(x, 0, width - 1);
        const int y0 = std::clamp(y, 0, height - 1);
        const int x1 = std::clamp(x + w, x0 + 1, width);
        const int y1 = std::clamp(y + h, y0 + 1, height);
        // Every fourth pixel each way: this is a brightness question, not a
        // measurement, and the answer does not change in the samples between.
        float sum = 0.0F;
        int taken = 0;
        for (int py = y0; py < y1; py += 4) {
            for (int px = x0; px < x1; px += 4) {
                const Rgb ground = unpackRgb(target.pixels()[target.index(px, py)]);
                sum += 0.299F * ground.r + 0.587F * ground.g + 0.114F * ground.b;
                ++taken;
            }
        }
        return taken > 0 ? sum / static_cast<float>(taken) : 0.0F;
    };
    // The block the two scrims make, for the text probe: one plate, the
    // name's row and the key's row together.
    int blockX0 = 0;
    int blockY0 = 0;
    int blockX1 = 0;
    int blockY1 = -1;
    const auto scrim = [&](int x, int y, int w, int below) {
        if (w <= 0) {
            return;
        }
        const int sx = x - box.unit;
        const int sy = y - box.unit;
        // ROUND 5: and a unit more on the right, for the last letter's
        // shadow -- it sat on the plate's edge (the layout audit's rail).
        const int sw = w + 3 * box.unit;
        // ONE UNIT OF AIR ABOVE AND NONE BELOW, so the two rows' plates MEET
        // rather than overlap: an overlap would make the lower one's sampled
        // ground depend on whether the upper one drew, which is the same
        // stability bug from the other direction. The glyph's own drop shadow
        // is the air below.
        // ROUND 5: and the last row a unit more under its shadow, so the
        // block's words sit inside it like every other plate's.
        const int sh = kGlyphH * box.unit + 2 * box.unit + below;
        const float luma = groundLuma(sx, sy, sw, sh);
        if (blockY1 < 0) {
            blockX0 = sx;
            blockY0 = sy;
            blockX1 = sx + sw;
        }
        blockX0 = std::min(blockX0, sx);
        blockX1 = std::max(blockX1, sx + sw);
        blockY1 = sy + sh;
        // BOTH NUMBERS CAME OFF THE CAPTURES, NOT OFF TASTE. Measured under
        // this exact rectangle in the --nohud control: the ward's lamplit
        // Tarwalk reads 0.24 and the drop shadow carries the row over it
        // unaided, so nothing is spent there; the noon sea off the rooftops
        // reads 0.67 and the row is unreadable without help, so it gets all
        // of it. Full weight by 0.46, which is a bright wall in daylight.
        // ROUND 3 (the director): A FLOOR UNDER THE RAMP. With the reticle
        // silent unless it names a thing the prompt is rare, and a name laid
        // bare over bottles, a lit wall or the hands' own sleeve read as
        // text painted onto the world. A quiet plate always stands behind
        // it now, and the ground's brightness still buys the rest.
        const float need = std::clamp((luma - 0.26F) / 0.20F, 0.0F, 1.0F);
        fill(sx, sy, sw, sh, kPlateBlack, (0.42F + 0.28F * need) * alpha);
    };

    // LAY BOTH ROWS OUT FIRST, THEN PAINT -- and lay them out THROUGH THE SAME
    // PURE FUNCTION the signage renderer asks for the prompt's footprint. See
    // aimRows()'s own header: two descriptions of one layout is how a fix gets
    // tested against arithmetic the draw code never calls.
    const AimRows rows = aimRows(state, width, height);
    if (!rows.draws) {
        return;
    }
    const int gutter = rows.gutter;
    const std::string_view subject = rows.subject();
    const std::string_view note = rows.note();
    const int subjectW = rows.subjectW;
    const int noteW = rows.noteW;
    const std::string_view verbRow = rows.verbRow();
    // LANE H: THE CRIME IS READ BEFORE THE PRESS. Taking what is somebody's,
    // a lift, a stranger's lock: the subject and the verb both go to the
    // owned red, so the act is named a crime in the one place the eye is.
    const Rgb crimeRed = aimAccent(static_cast<int>(AimKind::Owned));
    const Rgb subjectInk = state.aimCrime ? crimeRed : accent;
    const Rgb verbInk = state.aimCrime ? crimeRed : kAimVerb;
    const int glyphRoom =
        (state.aimAttitude >= 0 && !subject.empty()) ? 2 * kGlyphAdvance * box.unit : 0;

    if (!subject.empty()) {
        scrim(rows.textX, box.subjectY, subjectW + (note.empty() ? 0 : gutter + noteW), 0);
    }
    scrim(rows.textX, box.verbY, textWidth(verbRow, box.unit), box.unit);
    if (TextProbe* probe = textProbe(); probe != nullptr && blockY1 > blockY0) {
        probe->plates.push_back(TextProbe::Plate{blockX0, blockY0, blockX1, blockY1, 0,
                                                 probe->runs.size(), probe->world});
    }

    if (!subject.empty()) {
        if (glyphRoom > 0) {
            drawAttitudeGlyph(target, rows.textX, box.subjectY, box.unit, state.aimAttitude,
                              0.95F * alpha, fence);
        }
        drawText(target, rows.textX + glyphRoom, box.subjectY, subject, subjectInk, 0.95F * alpha,
                 box.unit);
        if (!note.empty()) {
            drawText(target, rows.textX + subjectW + gutter, box.subjectY, note, kAimNote,
                     0.90F * alpha, box.unit);
        }
    }
    drawText(target, rows.textX, box.verbY, verbRow, verbInk, 0.95F * alpha, box.unit);
}

/// LANE H: THE WEAPON PLATE, bottom right, on the vitals' own two rows --
/// what the hand holds and what it can do, the corner Oblivion keeps for it.
///
/// Upper row (level with the health bar): the weapon's name and its span.
/// A slim wear bar under the name when the thing has wear to show. Lower row
/// (level with the wind): the readied link, its letters lighting left to
/// right as its cooling runs out, so "ready" reads as the whole name lit.
///
/// Returns the pixels it claimed from the right margin inward (0 for no
/// plate), so the room line on the same row can stand clear of it.
int drawWeaponPlate(Framebuffer& target, const HudState& state, const BottomBand& band) {
    const float fade = std::clamp(state.plateFade, 0.0F, 1.0F);
    if (fade <= 0.0F || (state.weaponName.empty() && state.linkName.empty())) {
        return 0;
    }
    const int minor = band.minor();
    const int margin = band.margin();
    const int width = target.width();
    const int height = target.height();
    const int right = width - margin;
    // Half the row the vitals leave: a plate wider than this would push the
    // room line off a 4:3 frame.
    const int budget = std::max(0, (width - 2 * margin - band.barWidth()) / 2);
    const int y0 = height - margin - band.barHeight();
    const int rowB = y0 + 9 * minor;
    const bool lowerFits = rowB + kGlyphH * minor + minor <= height;

    const std::string_view name = state.weaponName;
    const std::string_view note = state.weaponNote;
    const int gutter = 2 * kGlyphAdvance * minor;
    // Clip by whole glyphs, no allocation: the name is cut before the span
    // is dropped, because the name is what the plate is for.
    const auto fit = [&](std::string_view text, int room) {
        const int step = kGlyphAdvance * minor;
        const std::size_t most = static_cast<std::size_t>(std::max(0, (room + minor) / step));
        return text.substr(0, std::min(text.size(), most));
    };
    std::string_view nameShown = fit(name, budget);
    const int nameW = textWidth(nameShown, minor);
    std::string_view noteShown =
        (!note.empty() && budget - nameW - gutter >= textWidth(note, minor)) ? note : std::string_view{};
    const int rowAW = nameW + (noteShown.empty() ? 0 : gutter + textWidth(noteShown, minor));
    std::string_view linkShown = lowerFits ? fit(state.linkName, budget) : std::string_view{};
    const int rowBW = textWidth(linkShown, minor);
    const int plateW = std::max(rowAW, rowBW);
    if (plateW <= 0) {
        return 0;
    }
    // A quiet scrim, no border: the plate is a place on the frame, not a pane.
    const int plateBottom = lowerFits && !linkShown.empty() ? rowB + kGlyphH * minor + minor
                                                            : y0 + 8 * minor;
    // ROUND 5: the box holds the last letter's shadow with a pixel to spare
    // on the right and under it (the layout audit's rail check, a rail of 0).
    const int boxX0 = right - plateW - 2 * minor;
    const int boxX1 = right + 2 * minor;
    const int boxY1 = std::min(height - 1, plateBottom + std::max(1, minor / 2));
    target.fillRect(boxX0, y0 - minor, boxX1 - boxX0, boxY1 - (y0 - minor), kPlateBlack,
                    0.38F * fade);
    // The box is a plate to the layout audit (its words inside, the room
    // line and the band out of its gutter).
    if (TextProbe* probe = textProbe(); probe != nullptr) {
        probe->plates.push_back(TextProbe::Plate{boxX0, y0 - minor, boxX1, boxY1, 0,
                                                 probe->runs.size(), false});
    }
    if (!nameShown.empty()) {
        const int x = right - rowAW;
        // RAISED: the name in the verb's gold -- the FISTS UP row, moved
        // into the corner that names the hand (the band no longer carries
        // it, so it cannot butt onto the voice or the alert plates).
        drawText(target, x, y0, nameShown,
                 state.weaponRaised ? kAimVerb : Rgb{0.90F, 0.87F, 0.78F}, 0.95F * fade, minor);
        if (!noteShown.empty()) {
            drawText(target, x + nameW + gutter, y0, noteShown, Rgb{0.66F, 0.64F, 0.58F},
                     0.90F * fade, minor);
        }
        if (state.weaponWear >= 0 && nameW > 0) {
            const int wear = std::clamp(state.weaponWear, 0, 100);
            const int barY = y0 + kGlyphH * minor + minor;
            const int lit = (nameW * wear) / 100;
            target.fillRect(x, barY, nameW, minor, Rgb{0.18F, 0.16F, 0.14F}, 0.85F * fade);
            if (lit > 0) {
                target.fillRect(x, barY, lit, minor,
                                healthColor(static_cast<float>(wear) / 100.0F), 0.95F * fade);
            }
        }
    }
    if (!linkShown.empty()) {
        const int x = right - rowBW;
        const float cooling = std::clamp(state.linkCooling, 0.0F, 1.0F);
        const Rgb linkInk{0.66F, 0.74F, 0.96F};
        // Ready: the whole name lit. Cooling: dim, with the lit part growing
        // from the left as the cooling runs out -- whole glyphs, one draw each.
        const std::size_t litGlyphs = static_cast<std::size_t>(
            std::lround((1.0F - cooling) * static_cast<float>(linkShown.size())));
        drawText(target, x, rowB, linkShown, linkInk, (cooling > 0.0F ? 0.38F : 0.95F) * fade,
                 minor);
        if (cooling > 0.0F && litGlyphs > 0) {
            drawText(target, x, rowB, linkShown.substr(0, litGlyphs), linkInk, 0.95F * fade,
                     minor, 0.0F);
        }
    }
    return plateW + 2 * minor;
}

/// The bottom band: the room you are standing in, and then every row that is
/// about you, each one handed a slot out of the space between the health bar
/// and the exclusion rectangle.
void drawBottomBand(Framebuffer& target, const HudState& state, BottomBand& band,
                    int plateClaim) {
    const int scale = band.scale();
    const int minor = band.minor();
    const int margin = band.margin();
    const int width = target.width();

    // The room line shares the bottom row with the health bar. It is
    // right-anchored, the bar is 48 scale units of the left edge, and the clip
    // is what PROVES they cannot meet in the middle rather than a hope that
    // they will not.
    if (!state.roomLabel.empty()) {
        // LANE H: the weapon plate holds the corner; the room line stands
        // just inboard of it, the same right anchor moved by what the plate
        // claimed (0 when there is no plate -- the old pixels exactly).
        // ROUND 5 (the director): ON ITS OWN PLATE, A GUTTER OFF THE WEAPON'S.
        // "THE GULL  11 IN  LOUD" was bare grey on cream and ran on into
        // FISTS 3-5 as one line.
        const int rail = std::max(1, minor / 2);
        const int air = std::max(1, minor / 2);
        const int padX = std::max(2 * minor, minor + rail + 1);
        const int gutter = TextProbe::gutterFor(target.height());
        const int inboard = plateClaim > 0 ? plateClaim + gutter + padX : padX;
        const int room = width - 2 * margin - band.barWidth() - kGlyphAdvance * minor - inboard -
                         padX;
        const std::string line = clipToWidth(state.roomLabel, room, minor);
        const int lineY = target.height() - margin - rowHeight(minor);
        const int lineX = width - margin - inboard - textWidth(line, minor);
        const float fade = std::clamp(state.roomFade, 0.0F, 1.0F);
        if (!line.empty()) {
            drawTextPlate(target, lineX - padX, lineY - rail - air,
                          lineX + textWidth(line, minor) + padX,
                          std::min(target.height() - TextProbe::edgeFor(target.height()),
                                   lineY + kGlyphH * minor + minor + rail + air),
                          rail, 0.80F * fade);
        }
        drawText(target, lineX, lineY, line, Rgb{0.72F, 0.70F, 0.62F}, 0.88F * fade, minor);
    }

    // THE SHARED SHAPE EVERY ROW BELOW BUT THE ALERT ALREADY HAD: skip an
    // empty label before it can cost a slot, take one, clip to the row's own
    // pixel budget, draw. Three lambdas rather than one, because where the
    // row lands is not negotiable -- centred (lockLabel, blockLabel),
    // left-anchored (caseLabel, guildLabel, objectiveLabel) and right-anchored
    // (rivalLabel) are three different promises to the exclusion rectangle and
    // collapsing them into a single "anchor" flag would be one more thing a
    // caller could get backwards. Colour is still every caller's own choice --
    // caseLabel and rivalLabel pick theirs from the UNCLIPPED label, exactly
    // as the comment below explains, and that stays their code, not this one's.
    // ROUND 5 (the director, again): EVERY ROW ON A PLATE. The case row
    // naming a room under the ward, the guild, the errand, the rival, and
    // the fight's own rows -- COAT TURNS 2 bare over the cobbles read as
    // painted on them. The stack's own plate (drawTopRight's): rail, air,
    // the shadow's unit under the glyphs, and the band keeps its gutter off
    // the plate, not the letters. Where the band runs out (960x540 with the
    // bouncer's warning up) the row lowest in the order below is the one
    // that goes, never a plate.
    // A thin plate: a pixel of air inside a thin rail, and the glyphs'
    // shadow for the air under them. Any fatter and at 720 and 1080 the
    // warning, the turn and FISTS UP stop fitting the band together.
    const int rowRail = std::max(1, minor / 3);
    const int rowAirPx = 1;
    const int rowPadY = rowRail + rowAirPx;
    const int rowPadBelow = minor + rowRail + rowAirPx;
    const int rowPadX = std::max(2 * minor, minor + rowRail + 1);
    const int rowBudget = width - 2 * margin;
    const int platedBudget = std::max(0, rowBudget - 2 * rowPadX);
    enum class Anchor { Left, Centre, Right };
    const auto takePlated = [&](std::string_view label, const Rgb& colour, float alpha,
                                Anchor anchor) {
        if (label.empty()) {
            return;
        }
        const int y = band.take(minor, rowPadY, rowPadBelow);
        if (y < 0) {
            return;
        }
        const std::string line = clipToWidth(label, platedBudget, minor);
        const int drawn = textWidth(line, minor);
        int x = margin + rowPadX;
        if (anchor == Anchor::Centre) {
            x = std::max(margin + rowPadX, (width - drawn) / 2);
        } else if (anchor == Anchor::Right) {
            x = width - margin - rowPadX - drawn;
        }
        drawTextPlate(target, x - rowPadX, y - rowPadY, x + drawn + rowPadX,
                      y + kGlyphH * minor + rowPadBelow, rowRail,
                      0.80F * std::clamp(alpha / 0.86F, 0.0F, 1.0F));
        drawText(target, x, y, line, colour, alpha, minor);
    };
    const auto takeCentred = [&](std::string_view label, const Rgb& colour, float alpha) {
        takePlated(label, colour, alpha, Anchor::Centre);
    };
    const auto takeLeft = [&](std::string_view label, const Rgb& colour, float alpha) {
        takePlated(label, colour, alpha, Anchor::Left);
    };
    const auto takeRight = [&](std::string_view label, const Rgb& colour, float alpha) {
        takePlated(label, colour, alpha, Anchor::Right);
    };

    // PRIORITY ORDER, AND IT IS AN ARGUMENT. A shout outranks a lock, a lock
    // outranks the case, the case outranks the man hunting you, and the rung
    // you hold and the errand you are on are the two things a player can go and
    // look up at leisure. At 640x360 all six fit and none of this ever fires.
    if (!state.alert.empty() && state.showAlert) {
        // AND DRAWN SMALLER RATHER THAN CUT.
        //
        // S10: clipping is the last resort and it used to be the first. The 4x6
        // font is scaled by the frame HEIGHT, so at 1280x720 a glyph is twenty
        // pixels wide and the row holds sixty-four characters however wide the
        // window is -- and the first S10 capture shipped a clue reading "...THE
        // FACE FIXED IN..". A line the player has to read is worth a size
        // smaller; a line nobody can finish is worth nothing. So take the
        // largest scale it fits at, down to 1, and only then clip.
        // THE RUNG PLATE'S RULE FOR THIS ROW (HudState::alertStepsDown): under
        // the plate the row starts from the plate's own register or the
        // minor scale, whichever is smaller (alertStepScale; never a tier
        // above the plate) and shrinks from there as ever. Since the cells
        // pass keyed the minor scale on the width as well, no window puts it
        // over the plate's register (rungPlateMetric), so in play that is
        // the minor scale; under the height-only register a square window's
        // minor scale was a tier above the card, which is what the min is
        // for.
        int alertScale = state.alertStepsDown
                             ? (state.alertStepScale > 0 ? std::min(minor, state.alertStepScale)
                                                         : minor)
                             : scale;
        while (alertScale > 1 && textWidth(state.alert, alertScale) > width - 2 * margin) {
            --alertScale;
        }
        // CLIPPED HERE, WHICH IS THE ONLY PLACE THAT CAN DO IT HONESTLY. S6
        // shipped docs/frames/s6-skyrun-quiet.png reading "KLED TARBECK: THAT
        // IS YOUR ONE. OUT OF THIS HOUSE, OR I PUT YOU" with the last two words
        // drawn off the right edge, cut mid-glyph, because Session clipped what
        // it composed itself to a guessed 56 columns and the bouncer's warning
        // never went through it. A caller-side column count is a guess about a
        // frame it cannot see. The frame is here.
        const std::string alert = clipToWidth(state.alert, width - 2 * margin, alertScale);
        // ROUND 5: the plate hangs under the glyph box by its rail, its air
        // and the shadow's unit (padBelow below, at its roomiest): the band
        // keeps its air off THAT, not off the glyphs (the layout audit had
        // the shout's plate two pixels over the weapon box).
        const int y = band.take(alertScale, 0, std::max(1, alertScale / 2) + 2 * alertScale);
        if (y >= 0) {
            const int drawn = textWidth(alert, alertScale);
            const int textX = std::max(margin, (width - drawn) / 2);
            const float rowAlpha = std::clamp(state.alertFade, 0.0F, 1.0F);
            // HARDENING PASS. THE ALERT IS THE SINGLE MOST URGENT LINE ON THIS
            // HUD -- a bouncer's own warning -- and used to draw with only the
            // engine's generic 1px drop shadow behind it, which a real capture
            // showed floating nearly unreadable over open floor. Backed now by
            // the S8 pop-up's own plate -- see drawTextPlate's own header --
            // sized tight to this row's glyph box with a small margin, drawn
            // BEFORE the text so the plate never paints over it.
            // Padding is generous on X (legibility matters most there) and
            // deliberately tight on Y -- band.take() reserved this row a slot
            // sized off `minor`, not `alertScale`, and a tall plate risks
            // eating into whatever row the priority order above stacks next.
            //
            // INNOVATION SPRINT ITEM #3. `pulse` (0..1, HudState::alertPulse's
            // own header) briefly overshoots the pad and the border by a
            // pixel or two, easing back to the ordinary settled size drawn
            // above -- the plate landing with a little weight instead of
            // merely popping into place. AT REST (pulse == 0, every caller
            // before this field existed) this is bit-for-bit the same plate
            // drawn before it existed.
            const float pulse = std::clamp(state.alertPulse, 0.0F, 1.0F);
            const int pulsePad = static_cast<int>(std::round(static_cast<float>(alertScale) * pulse));
            // AUDIT ROUND 5 (A15): at the one-pixel scale two units left the
            // last letter's shadow on the right rail; one more there.
            const int padX = std::max(alertScale * 2, alertScale + std::max(1, alertScale / 2) + 1) +
                             pulsePad;
            // A UNIT AND THE RAIL of padY when stepped down: at the minor
            // scale the settled pad is one pixel, the glyphs' drop shadows
            // hung under the lower rail as dark nicks on the wall, and the
            // row read as label tape (the director, fifth pass). A whole
            // unit put the shadow's last row ON the rail (the director,
            // seventh pass: the rail dented under every letter), so the pad
            // is the shadow's unit plus the rail's own thickness.
            const int railSettled = std::max(1, alertScale / 2);
            // WAVE 2: AND THE UNIT WHENEVER THE BAND CAN SPARE IT, stepped
            // down or not. With the rail alone the capitals' top strokes (the
            // font fills the cell's top row) ran into the top rail and the row
            // read as noise. Only where three minor rows still fit above it,
            // so the air never costs the street's line its slot.
            const bool roomy = state.alertStepsDown ||
                               band.slack() - (alertScale + minor) >= 3 * rowHeight(minor);
            // AUDIT ROUND 5 (A15): and never the rail ALONE -- that sat the
            // capitals on the top rail and broke the bottom rail with every
            // letter's shadow. Not roomy, half a unit of air (never under a
            // pixel); under the glyph box the shadow's unit as well, so the
            // shadow is inside the plate with the same air under it.
            const int airSettled = roomy ? alertScale : std::max(1, alertScale / 2);
            const int padYSettled = railSettled + airSettled;
            const int padY = padYSettled + pulsePad;
            const int padBelow = padY + alertScale;
            // UNDER THE RUNG PLATE THE FIELD STAYS AND THE RAILS DROP TO A
            // QUARTER: the field at the row's own ease (fine print over the
            // Gull's lit plaster is still print -- a half-weight field let
            // the wall through and the amber read as mud), the words at the
            // plate's weight on their ink (HudState::alertInkWeight), and
            // the bone rails at a quarter, because bone at half is still
            // brighter than amber at half and the frame outshone the words
            // it framed (the director, fifth pass, measured 1.5x to 1.9x).
            if (state.alertStepsDown) {
                target.fillRect(textX - padX, y - padY, drawn + 2 * padX,
                                kGlyphH * alertScale + padY + padBelow, kPlateBlack, rowAlpha);
            }
            drawTextPlate(target, textX - padX, y - padY, textX + drawn + padX,
                          y + kGlyphH * alertScale + padBelow,
                          std::max(1, alertScale / 2 + pulsePad),
                          state.alertStepsDown ? 0.25F * rowAlpha : rowAlpha);
            // TASK #83. Eased in Session, not here -- see HudState::alertFade.
            // A caller that never set it gets 1, which is 0.95F unchanged.
            drawText(target, textX, y, alert, Rgb{0.90F, 0.62F, 0.30F},
                     0.95F * rowAlpha * std::clamp(state.alertInkWeight, 0.0F, 1.0F),
                     alertScale);
            // KIT FIX PASS. THE ONE SLOT THE COMMENT ABOVE WARNED ABOUT.
            // band.take(alertScale) reserves this row's SPAN off the bare
            // glyph height, which says nothing about padY -- so the plate
            // above (drawn at y - padY, outside the glyph box) can land
            // inside the slot the priority order is about to hand the next
            // row up. A real capture caught it: docs/frames/kit/
            // kit-dr-960x540.png stacked "FISTS UP" against this row's own
            // plate with barely a pixel between the two. padY stays tight
            // (the comment above still holds -- a taller plate is the wrong
            // fix), so the gap is bought here instead.
            //
            // KIT POLISH. BOUGHT IN PIXELS NOW, NOT A SLOT. The fix pass
            // spent a whole bare take(minor) on this gap, and at 960x540
            // that was the band's fourth and last slot: the alert holds two,
            // the spacer took the third, FISTS UP the fourth, and the row
            // the priority order stacks next -- COAT TURNS 2, the one the
            // dr frame exists to show -- was refused one pixel over the
            // exclusion floor and never drew. The plate's own overhang
            // (its settled padY, never the pulse's -- the rows above must
            // not jitter on the alert's rising edge) plus one minor unit of
            // air is what the next row actually needs; see BottomBand::pad.
            band.pad(padYSettled + minor);
            // ROUND 3: and the band's layout pass learns where the plate's
            // top rail really is (the settled one -- the rows above must not
            // jitter on the pulse), so the next row keeps its air off the
            // rail and not off the glyphs' cap line.
            band.notePaintedTop(y - padYSettled);
        }
    }
    // SPELLS BUILD. THE QUICK BAR STRIP, bottom-centre -- the hotbar slot
    // this file's own header has reserved in Barony's name since task #66,
    // finally holding something. Right after the alert in priority, AHEAD OF
    // THE VOICE LINE: while it is up at all, it is up because the player's
    // hand is ON it (a held wheel, a number press), which is exactly when it
    // must not be the row that gets dropped -- and the cells pass found it
    // dropped at three of five capture sizes, because the street's line
    // (drawn after this block since 2026-09-26) had taken the slot the
    // strip's air needed. Hand-on feedback outranks a bark it can share the
    // band with. Out of the band's slot grid like every row here, so
    // it can never land in the play space or on another row's pixels; behind
    // its own plate, because ten dim digits over open floor is the alert's
    // own S8 legibility failure again; and TRANSIENT (quickBarFade is a
    // Session-side EasedToggle), because Barony's hotbar is furniture and
    // this game's TES-quiet bar is not.
    if (state.quickBarFade > 0.0F) {
        const float fade = std::clamp(state.quickBarFade, 0.0F, 1.0F);
        // KITFIX LANE. ONE ROW OF AIR BOUGHT BEFORE THE TAKE -- not only when
        // an earlier row happened to pad it there (and, since the cells pass
        // below, only when the band is empty). With nothing
        // else on the band (the common case a wheel/number press interrupts:
        // no alert, no guard, no held-effect row), take() alone lands the
        // strip on the FIRST slot, right above the health bar, which is
        // exactly the screen real estate the drawn hand and its blade rest
        // in -- a capture at --kit=slot showed the strip's own plate sitting
        // in that footprint, the viewmodel's edge reading through it. The
        // strip is drawn on top of the 3D frame already (present_frame()
        // composites the HUD overlay after drawScene()/drawViewmodel()), so
        // the plate's OWN alpha is what let the blade read through it, not
        // the paint order -- lifting the row clear of the hand's usual
        // resting height is the fix this file can make without touching the
        // 3D pass or the hand's own rig.
        // THE CELLS PASS. THE AIR IS BOUGHT ONLY WHEN THE BAND IS EMPTY, AND
        // GIVEN BACK WHEN THE TAKE IS REFUSED. Bought always, the row of air
        // was the difference between a strip and no strip: with the alert's
        // two slots and the voice line's one already taken, a four-slot band
        // (1280x720, 2560x1440) refused the padded take and the strip -- the
        // feature under test -- was not drawn at all. The air exists to lift
        // the strip off the hand's resting height when NOTHING else does; a
        // band with rows on it has lifted the strip already.
        const int air = band.taken() == 0 ? rowHeight(minor) : 0;
        band.pad(air);
        // The plate's own padding above the glyph box, carried into the take
        // as clearance so the plate never crosses the floor (BottomBand::take).
        // AUDIT ROUND 5 (A15): the rail and half a unit of air (never under a
        // pixel) -- the rail alone sat every digit's cap on the top rail and
        // its shadow on the bottom one (TextProbe::borderHits).
        // ROUND 5 (the director): A WHOLE UNIT OF AIR over and under the
        // digits, inside the cell's rail -- at half a unit the digits ran
        // rail to rail at 720 (quickbar-720-s40).
        const int padY = std::max(1, minor / 2) + minor;
        // The box holds the shadow row too (below), so it hangs a unit lower
        // than it stands above the cap line: the band hears both.
        int y = band.take(minor, padY, minor + padY);
        if (y < 0 && air > 0) {
            band.unpad(air);
            y = band.take(minor, padY, minor + padY);
        }
        if (y >= 0) {
            constexpr int kQuickSlots = 10;
            // SLOTS, NOT A NUMBER. The critic's line on the first strip
            // (2026-09-25, docs/frames/kit/README.md): "1234567890 runs as
            // one number". Ten digits at a seven-unit pitch on one bare
            // plate is a number; ten CELLS, each ruled off from the next
            // and each holding its digit with near two units of air a side,
            // are ten places a thing can go. The rule between cells is the
            // plate's own border weight, so the strip reads as one ruled
            // row and not as ten little plates, and the closing rule after
            // the tenth cell is drawn so the last slot is a cell too and
            // not the start of the name.
            const int rail = std::max(1, minor / 2);
            const int cellW = (kGlyphW + 4) * minor;
            const int cellsW = kQuickSlots * cellW + rail;
            // The selected slot's own name rides the same row -- the digits
            // say which slots are loaded, the name says with what.
            //
            // THE WHEEL'S TUTOR TOAST RIDES THIS PLATE TOO (the cells pass,
            // 2026-09-26). It used to take its own slot off the band as a
            // fourth tier of bare grey text, which the player critic found
            // squeezed between the voice line and the strip and unreadable
            // under the drawn fist; a hint about the strip belongs ON the
            // strip. It takes the plate's right end, after the name, in the
            // reference ink, and costs the band no slot.
            const bool hinted = !state.wheelHint.empty() && state.wheelHintFade > 0.0F;
            const int hintW =
                hinted ? 2 * kGlyphAdvance * minor + textWidth(state.wheelHint, minor) : 0;
            std::string name;
            if (state.quickSelected >= 0 && state.quickSelected < kQuickSlots) {
                const std::string_view picked =
                    state.quickSlots[static_cast<std::size_t>(state.quickSelected)];
                name = clipToWidth(picked,
                                   rowBudget - cellsW - hintW - 2 * kGlyphAdvance * minor, minor);
            }
            const int nameW =
                name.empty() ? 0 : 2 * kGlyphAdvance * minor + textWidth(name, minor);
            const int x0 = std::max(margin, (width - cellsW - nameW - hintW) / 2);
            // THE CELLS PASS: the half unit the plate stands above the glyph
            // box is bought back for the row above, the way the alert buys
            // its own air -- the director found this plate's top rail one
            // pixel under the case tracker's drop shadow. Only where a further
            // slot still fits under it: see BottomBand::padIfAfforded.
            band.padIfAfforded(padY);
            // THE CELL BOX HOLDS THE GLYPH AND ITS DROP-SHADOW ROW, so nothing
            // hangs under the plate (the auditor's dark dashes under every
            // cell, at every scale from 2 up); the plate is the same box, run
            // out under the name. With padY the plate's own border weight,
            // the box is the slot's step tall and crosses no neighbour.
            const int boxY0 = y - padY;
            const int boxY1 = y + (kGlyphH + 1) * minor + padY;
            // At 0.92 the plate is opaque enough that the world behind it no
            // longer decides a cell's colour -- the director's cells 8 and 9
            // went red over a patron's shirt at 0.80, and the drawn fist read
            // through the whole strip.
            // AUDIT ROUND 5 (A15): one more unit's worth at the one-pixel
            // scale, where the hint's last shadow sat on the right rail.
            const int endPad = std::max(2 * minor, minor + rail + 1);
            drawTextPlate(target, x0 - 2 * minor, boxY0,
                          x0 + cellsW + nameW + hintW + endPad, boxY1, rail, 0.92F * fade);
            for (int slot = 0; slot < kQuickSlots; ++slot) {
                const int cx = x0 + slot * cellW;
                const bool loaded = !state.quickSlots[static_cast<std::size_t>(slot)].empty();
                const bool equipped = slot == state.quickEquipped;
                const bool selected = slot == state.quickSelected;
                // The cell's own rule, on its left; the tenth cell's right
                // rule closes the row below.
                target.fillRect(cx, boxY0, rail, boxY1 - boxY0, kPlateBone, 0.45F * fade);
                if (equipped) {
                    // INVERTED, the strongest mark on the strip: this cell is
                    // what the next press of Cast spends, the same fact the
                    // CAST row reads off the same equipped id.
                    target.fillRect(cx + rail, boxY0, cellW - rail, boxY1 - boxY0, kPlateBone,
                                    0.90F * fade);
                } else if (selected) {
                    // THE SELECTED CELL IS TINTED, faintly gold, under its
                    // frame: at the small scales the frame is one pixel and
                    // the tint is what the eye lands on.
                    target.fillRect(cx + rail, boxY0, cellW - rail, boxY1 - boxY0,
                                    Rgb{0.85F, 0.80F, 0.60F}, 0.28F * fade);
                } else if (loaded) {
                    // A LOADED CELL IS FILLED, faintly -- a slot with a thing
                    // in it is a different shape from an empty one before
                    // the digit is read, which is how a hotbar is read: the
                    // eye counts filled cells, it does not read ten digits.
                    target.fillRect(cx + rail, boxY0, cellW - rail, boxY1 - boxY0, kPlateBone,
                                    0.30F * fade);
                }
                if (selected) {
                    // FRAMED, in gold: where the wheel or the number row last
                    // pointed, which need not be the equipped cell (an empty
                    // slot can be selected and says so). Drawn over the
                    // cell's own rule so the frame owns all four sides, at the
                    // rule's own weight so it sits in the padding and never
                    // over the digit (a minor-thick frame overlapped the glyph
                    // by minor - padY, the auditor's finding).
                    const Rgb gold{0.85F, 0.80F, 0.60F};
                    target.fillRect(cx, boxY0, cellW, rail, gold, fade);
                    target.fillRect(cx, boxY1 - rail, cellW, rail, gold, fade);
                    target.fillRect(cx, boxY0, rail, boxY1 - boxY0, gold, fade);
                    target.fillRect(cx + cellW - rail, boxY0, rail, boxY1 - boxY0, gold, fade);
                }
                const char digit[2] = {static_cast<char>(slot == 9 ? '0' : '1' + slot), '\0'};
                // THE DIGIT'S INK. The kitfix pass lifted unselected digits
                // from kPlateBone at a 0.35 alpha (near-invisible against
                // the plate in every capture) to kAimNote at a 0.75 floor;
                // the critic's second look still read them as a wash. A
                // loaded slot's digit is the plate's own bone now, at full
                // strength -- the brightest warm ink this HUD has, the ink
                // the strip's rails and the picked name already wear -- and
                // an empty slot's digit is kAimNote at 0.60, well under it
                // (the director measured the 0.80 step at seventeen percent
                // and could not read it), so LOADED and EMPTY are two inks on
                // two cell
                // fills and not two alphas of one grey. The equipped cell
                // keeps its black knockout on the inverted fill -- the one
                // digit that is meant to read as SELECTED rather than as a
                // slot merely present.
                // Each cell is a plate to the layout audit: its digit inside
                // its rule with air (TextProbe::borderHits).
                if (TextProbe* probe = textProbe(); probe != nullptr) {
                    probe->plates.push_back(TextProbe::Plate{cx, boxY0, cx + cellW + rail, boxY1,
                                                             rail, probe->runs.size(), false});
                }
                const Rgb ink = equipped ? kPlateBlack : (loaded ? kPlateBone : kAimNote);
                const float inkAlpha = equipped ? fade : (loaded ? 1.0F : 0.60F) * fade;
                drawText(target, cx + rail + (cellW - rail - kGlyphW * minor) / 2, y, digit, ink,
                         inkAlpha, minor);
            }
            target.fillRect(x0 + kQuickSlots * cellW, boxY0, rail, boxY1 - boxY0, kPlateBone,
                            0.45F * fade);
            if (!name.empty()) {
                drawText(target, x0 + cellsW + 2 * kGlyphAdvance * minor, y, name,
                         Rgb{0.90F, 0.87F, 0.76F}, 0.92F * fade, minor);
            }
            if (hinted) {
                drawText(target, x0 + cellsW + nameW + 2 * kGlyphAdvance * minor, y,
                         state.wheelHint, Rgb{0.62F, 0.60F, 0.54F},
                         0.85F * std::clamp(state.wheelHintFade, 0.0F, 1.0F) * fade, minor);
            }
        }
    }
    // VOICE LANE. THE STREET'S OWN LINE, right after the alert and the quick
    // bar strip in priority and under both in rank (the strip's tutor toast
    // rides the strip's own plate and takes no slot): it takes the slot above
    // the alert when both are up (above
    // the strip too, while the player's hand is on that -- the cells pass,
    // 2026-09-26) and the alert's own slot when the alert is down. Drawn at
    // the minor
    // size -- it is read, not heeded -- on the same plate the alert stands
    // on, the speaker in the person accent (aimAccent(AimKind::Person),
    // the colour a body already wears under the crosshair) and the row in
    // the panel's dim ink, the court's officer block moved to the street.
    //
    // TWO LINES WHEN ONE WILL NOT DO. A row's turn is its last sentence,
    // and at 320x180 the minor scale holds fifty-nine cells, so a long row
    // clipped to one line lost the part the craft is in. A row that does
    // not fit beside its name breaks at a word onto a second slot, the
    // name on the first; only when the band has no second slot does it
    // clip, marked, as the alert does. The row of air between this plate
    // and the alert's is the one the alert already spends above (the KIT
    // FIX PASS slot): this row used to buy a second, and with the two the
    // band at 960x540 ran out under a bouncer's shout -- the witness's
    // line was dropped off the top of the band, the one row the react
    // frame exists to show.
    if (!state.voiceLine.empty() && state.voiceFade > 0.0F) {
        const float fade = std::clamp(state.voiceFade, 0.0F, 1.0F);
        // UNDER THE RUNG PLATE this row takes the plate's register too when
        // it is the smaller (HudState::alertStepScale): under the height-only
        // register a square window's minor scale was a tier above the card,
        // and a bark wrapped onto two lines under it. Since the cells pass
        // no window does that (the alert row's note above), and the row
        // stands down at the minor scale.
        const float ink = std::clamp(state.voiceInkWeight, 0.0F, 1.0F);
        const bool down = state.voiceStepsDown;
        const int read = state.voiceLarge ? std::max(minor, band.scale()) : minor;
        const int vs = (down && state.alertStepScale > 0) ? std::min(read, state.alertStepScale)
                                                          : read;
        // PHASE 15+ FEEL (P8): a stage direction -- "(a small shape, gone
        // before you look)" -- is something the body DOES, never words. The
        // layout pass already puts it up nameless; if a name ever rides with
        // one, it goes without the colon that would credit it as speech.
        const bool direction = !state.voiceLine.empty() && state.voiceLine.front() == '(';
        const std::string name = state.voiceName.empty()
                                     ? std::string()
                                     : std::string(state.voiceName) + (direction ? "" : ":");
        const int gutter = name.empty() ? 0 : kGlyphAdvance * vs;
        const int nameW = textWidth(name, vs);
        const int firstBudget = std::max(0, rowBudget - nameW - gutter);
        std::string first(state.voiceLine);
        std::string second;
        if (textWidth(first, vs) > firstBudget) {
            // Break at the last space that fits the first line; the rest
            // is the second, clipped to the full row if it must be.
            std::size_t cut = std::string::npos;
            for (std::size_t i = 0; i < first.size(); ++i) {
                if (first[i] == ' ' && textWidth(std::string_view(first).substr(0, i), vs) <=
                                           firstBudget) {
                    cut = i;
                }
            }
            if (cut != std::string::npos && cut > 0) {
                second = first.substr(cut + 1);
                first.resize(cut);
            }
        }
        // The plate's own padding above the glyph box, carried into both
        // takes as clearance so the plate never crosses the floor and never
        // sits on the line's first row (BottomBand::take). A unit and the
        // rail of it while the row stands down under the rung plate, the
        // alert row's own reason (the shadows under the lower rail); the
        // rail alone otherwise. Both at the row's own register (`vs`).
        // WAVE 2: the unit whenever the band can spare it -- the alert row's
        // note above. Refused with it, the row takes the rail alone rather
        // than not drawing (a refused take changes nothing in the band).
        //
        // AUDIT ROUND 5 (A15): "the rail alone" was the defect. Refused the
        // unit at 1280x720 the plate's rail sat on the pixel over the glyphs'
        // cap line, and the letters' drop shadows -- a unit down and right
        // of the ink -- broke the bottom rail under every letter. The plate
        // now holds the words AND their shadow with air inside both rails:
        // `air` above the cap line, the shadow's unit and the same `air`
        // under the glyph box. The air is the unit when the band can spare
        // it, half a unit (never under a pixel) when it can't -- never none.
        // TextProbe::borderHits is the check (test_plate_rail.cpp).
        const int rail = std::max(1, vs / 2);
        int air = vs;
        int padY = rail + air;                // above the cap line
        int padBelow = vs + air + rail;       // under the glyph box: shadow, air, rail
        int y = band.take(vs, padY, padBelow);
        if (y < 0) {
            air = std::max(1, vs / 2);
            padY = rail + air;
            padBelow = vs + air + rail;
            y = band.take(vs, padY, padBelow);
        }
        if (y >= 0) {
            int y2 = -1;
            if (!second.empty()) {
                y2 = band.takeJoined(vs, padY);
                if (y2 < 0) {
                    // No second slot: one line, clipped and marked.
                    first = clipToWidth(state.voiceLine, firstBudget, vs);
                    second.clear();
                } else {
                    second = clipToWidth(second, rowBudget, vs);
                }
            } else {
                first = clipToWidth(first, firstBudget, vs);
            }
            const int firstW = nameW + gutter + textWidth(first, vs);
            const int secondW = textWidth(second, vs);
            const int drawn = std::max(firstW, secondW);
            const int textX = std::max(margin, (width - drawn) / 2);
            // Two units each side; at the one-pixel register the right side's
            // shadow needs one more to keep a pixel of air off the rail (A15).
            const int padX = std::max(vs * 2, vs + rail + 1);
            // THE CELLS PASS: the half unit the plate stands above the glyph
            // box is bought back for the row above, the way the alert buys
            // its own air -- the director found this plate's top rail one
            // pixel under the case tracker's drop shadow. Only where a further
            // slot still fits under it: see BottomBand::padIfAfforded. NOT
            // WHILE THE ROW STANDS DOWN: its plate then stands a unit and the
            // rail over the glyph box, and it buys that air whole after the
            // draw (the rail and a minor unit, below, the rung plate's eighth
            // pass) -- buying the half unit here as well would lift the row
            // above twice.
            if (!down) {
                band.padIfAfforded(padY);
            }
            // The second slot is ABOVE the first in the band's own order,
            // so the row reads down: the name and the opening on the upper
            // line, the turn on the lower.
            const int top = y2 >= 0 ? y2 : y;
            const int bottom = y2 >= 0 ? y : y;
            // THE RUNG PLATE'S WEIGHT ON THE INK (HudState::voiceInkWeight),
            // the alert row's own rule: the field keeps the row's ease, the
            // rails take a quarter while the row stands down
            // (HudState::voiceStepsDown), the words take the weight -- and
            // the row is drawn at the plate's own register (`vs`, above).
            if (down) {
                target.fillRect(textX - padX, top - padY, drawn + 2 * padX,
                                (bottom - top) + kGlyphH * vs + padY + padBelow, kPlateBlack,
                                fade);
            }
            drawTextPlate(target, textX - padX, top - padY, textX + drawn + padX,
                          bottom + kGlyphH * vs + padBelow, rail, down ? 0.25F * fade : fade);
            const Rgb dim{0.74F, 0.72F, 0.64F};
            if (!name.empty()) {
                drawText(target, textX, top, name, aimAccent(static_cast<int>(AimKind::Person)),
                         0.95F * fade * ink, vs);
            }
            drawText(target, textX + nameW + gutter, top, first, dim, 0.92F * fade * ink, vs);
            if (y2 >= 0) {
                drawText(target, textX, bottom, second, dim, 0.92F * fade * ink, vs);
            }
            // STOOD DOWN, THE PLATE OVERHANGS ITS SLOT BY THE RAIL: the slot
            // grid leaves a minor unit of air above the glyph box, and the
            // row above's drop shadow ends on the row just above that air,
            // so a plate a unit and a rail tall put its top rail on the
            // shadow's last row (the auditor, eighth pass). The rail plus a
            // minor unit of air, bought in pixels the alert row's way
            // (BottomBand::pad).
            if (down) {
                band.pad(std::max(1, vs / 2) + minor);
            }
        }
    }
    // THE CROSSHAIR PASS TOOK A ROW OFF THIS BAND AND DID NOT REPLACE IT.
    //
    // #85's "E  TALK" sat here, centred, right after the alert. The owner's
    // note -- "The 'E' button shouldn't have that label text be at the bottom
    // of the screen" -- is why it is gone from the bottom edge entirely rather
    // than moved a slot up it. It is drawn by drawAim(), on the reticle, and
    // the slot it used to take is now free for the lock and the guard.
    //
    // The lock under the wire. A lockpicking minigame is exactly the element
    // that would otherwise become a panel in the middle of the screen, which is
    // the failure this HUD is built against; it gets one row on an edge.
    takeCentred(state.lockLabel, Rgb{0.78F, 0.74F, 0.56F},
                0.92F * std::clamp(state.lockFade, 0.0F, 1.0F));
    // FIRST-PERSON COMBAT (S13). The held guard, right behind the lock: a
    // fight and a lock never run at once, and a shout still outranks both.
    // Steel-cool ink, the same register as the blocked-blow wash, so the row
    // and the flash read as one fact.
    takeCentred(state.blockLabel, Rgb{0.62F, 0.70F, 0.80F},
                0.92F * std::clamp(state.blockFade, 0.0F, 1.0F));
    // KIT BUILD (defence v1). THE TURN, right behind the guard: "COAT TURNS
    // 2" for a plate's hold after a blow the worn kit softened, in the
    // blocked-blow wash's own steel-cool ink so the row and the wash read as
    // one fact. An event, its own slot: a guard, raised hands and a turned
    // blow can all be true on one step.
    //
    // KIT POLISH: AHEAD OF THE HANDS, NOT BEHIND THEM. The turn is an EVENT
    // with a plate's hold; FISTS UP is a STATE the raised hands on screen
    // already show. On a three-slot band -- which is every monitor size
    // from 1080p up (base 1002, floor 843, step 40: a fourth slot misses
    // by one pixel), and 960x540 with a guard held -- the bouncer's warning
    // holds two and there is exactly one left, and it belongs to the news.
    // hud.hpp's own argument for giving the turn its own row was that a
    // warning "would eat every turn in a brawl"; being eaten by the hands
    // row instead was the same loss through a different door.
    takeCentred(state.turnLabel, Rgb{0.62F, 0.70F, 0.80F},
                0.92F * std::clamp(state.turnFade, 0.0F, 1.0F));
    // STANCE & ROOM BUILD. FIGHTING MODE, right behind the turn: "FISTS UP"
    // while the room's own hands-up bit is true. Bone ink -- the plate's own
    // register, neither the guard's steel-cool nor the charge's heat, because
    // a raised fist is a STATE and not a moment. A guard and raised hands can
    // both be true (a guard raises the hands), so this takes its own slot.
    takeCentred(state.handsLabel, Rgb{0.82F, 0.76F, 0.60F},
                0.90F * std::clamp(state.handsFade, 0.0F, 1.0F));
    // ACTION-COMBAT BUILD (section 5, channel 2). THE HELD HARD charge row,
    // adjacent to the guard row and in the hot charge register -- the same warm
    // hue the reticle takes at the hard threshold, so the row and the reticle
    // read as one fact. A swing charging hard and a guard held are mutually
    // exclusive (the guard drops the instant the hand leaves Idle), so they
    // never both claim the band; and it sits behind the alert and the lock, a
    // shout and a lock both outranking a swing the player is still winding up.
    takeCentred(state.chargeLabel, Rgb{0.90F, 0.58F, 0.24F},
                0.94F * std::clamp(state.chargeFade, 0.0F, 1.0F));
    // The case. IT IS THE COLOUR OF THE WARD'S NERVE and not a fixed one: a
    // player who has frightened the district enough that nobody walks the
    // Gullet alone should see that without reading the words.
    // caseLabel/guildLabel/objectiveLabel below are LEFT-anchored, and
    // rivalLabel is RIGHT-anchored; all four are now clipped to the pixel
    // budget the row actually has (the same `width - 2*margin` roomLabel and
    // lockLabel already use), not trusted bare off session.cpp's own guessed
    // character count. Left-anchored text session.cpp under-clipped for this
    // frame runs off the RIGHT edge mid-glyph with no mark that anything was
    // cut; right-anchored text under-clipped starts its draw at a negative x
    // and runs off the LEFT edge instead, losing its own front rather than
    // its tail. See test_render.cpp's "a bottom-band or top-right label does
    // not run off the frame at an off-16:9 window".
    {
        const bool afraid = state.caseLabel.find("EMPTYING") != std::string_view::npos ||
                            state.caseLabel.find("ALONE") != std::string_view::npos;
        takeLeft(state.caseLabel, afraid ? Rgb{0.86F, 0.44F, 0.36F} : Rgb{0.70F, 0.72F, 0.66F},
                 0.90F * std::clamp(state.caseFade, 0.0F, 1.0F));
    }
    // The man who put you here, anchored to the right edge so a long name
    // cannot run off the frame the way S6 alert did. A hunted man should not
    // have to read the line to notice it -- and under the word diet he no
    // longer CAN read it: the HUNTING word is off the label (rank 6 -> 3, the
    // spec's own cut) and the fact arrives as rivalHunts, set by Session off
    // the same Nemesis the line is built from. The label sniff stays as the
    // fallback so every pre-diet hand-built HudState keeps its colour.
    {
        const bool hunting =
            state.rivalHunts || state.rivalLabel.find("HUNTING") != std::string_view::npos;
        takeRight(state.rivalLabel, hunting ? Rgb{0.88F, 0.40F, 0.30F} : Rgb{0.74F, 0.60F, 0.52F},
                  0.90F * std::clamp(state.rivalFade, 0.0F, 1.0F));
    }
    takeLeft(state.guildLabel, Rgb{0.86F, 0.74F, 0.44F},
             0.92F * std::clamp(state.guildFade, 0.0F, 1.0F));
    takeLeft(state.objectiveLabel, Rgb{0.62F, 0.66F, 0.72F},
             0.80F * std::clamp(state.objectiveFade, 0.0F, 1.0F));
}

}  // namespace

static void drawHitFlash(Framebuffer& target, const HudState& state) {
    const float flash = std::clamp(state.hitFlash, 0.0F, 1.0F);
    if (state.hitSide < 0 || state.hitSide > 3 || flash <= 0.0F) {
        return;
    }
    // A glow on the one edge, deepest at the frame's rim and gone by a
    // fortieth of the frame in: it reads in the eye's corner and never
    // reaches the centre the reticle owns. Eight bands, no per-pixel maths.
    const int w = target.width();
    const int h = target.height();
    const int depth = std::max(4, std::min(w, h) / 24);
    const Rgb blood{0.62F, 0.08F, 0.06F};
    constexpr int kBands = 8;
    for (int i = 0; i < kBands; ++i) {
        const int a = depth * i / kBands;
        const int b = depth * (i + 1) / kBands;
        const float alpha = 0.55F * flash * (1.0F - static_cast<float>(i) / static_cast<float>(kBands));
        switch (state.hitSide) {
            case 0: target.fillRect(0, a, w, b - a, blood, alpha); break;
            case 1: target.fillRect(w - b, 0, b - a, h, blood, alpha); break;
            case 2: target.fillRect(0, h - b, w, b - a, blood, alpha); break;
            default: target.fillRect(a, 0, b - a, h, blood, alpha); break;
        }
    }
}

void drawHud(Framebuffer& target, const HudState& state) {
    drawHitFlash(target, state);
    drawDuelCue(target, state.duel);  // PHASE 15+ FEEL: ring, lesson, rat's edge
    BottomBand band(target.width(), target.height());
    if (state.showHealth) {
        drawHealth(target, state, band);
    }
    // FATIGUE BUILD: the wind bar rides the health bar's own gate AND its own
    // fade -- showHealth is the rule (the bottom band belongs to the topic
    // list mid-conversation), fatigueFade is the ease the Session's toggle
    // drives across that rule changing.
    if (state.showHealth) {
        drawFatigue(target, state, band);
    }
    if (state.showCompass) {
        drawCompass(target, state);
    }
    // DISTRICT PHASE D. THE CORNER FIRST, THEN THE PLATE THAT HAS TO CLEAR IT
    // -- drawTopRight returns the width it claimed, and the plate's budget is
    // what is left of the top band between two of them. See drawPlacePlate.
    //
    // NOT GATED ON showCompass. The plate carries its own fade and Session
    // puts that to zero for precisely the cases showCompass is false for (a
    // panel owns the screen), so a gate here would be the same test written
    // twice in two places -- which is the drift conversingNow() exists to stop.
    const int rightBlock = drawTopRight(target, state);
    // THE PULL PACK. The followed lead on the ribbon's sub-label row, and the
    // skill-up toast in the free corner -- both gated on showCompass, because
    // the top band belongs to whoever is talking to you and every page stands
    // the compass down (the same test written once, not twice).
    if (state.showCompass) {
        drawPullLine(target, state, rightBlock);
        drawSkillToast(target, state);
    }
    // THE CASEBOOK PASS. ONE ANNOUNCEMENT SLOT, AND THE CASE OUTRANKS THE
    // CROSSING. Both notices are edges announced once in the same band; two of
    // them stacked would be two notices fighting. Session already guarantees
    // only one is non-empty at a time -- this is the guarantee enforced rather
    // than trusted, which is what keeps a future caller from discovering the
    // collision in a screenshot.
    if (!state.casePlate.empty() && state.casePlateFade > 0.0F) {
        // The number ink, not the HUD's bone: this is the ward's own good news
        // and it is the one place on the frame where green means "the trail
        // grew". The place plate stays bone, because a boundary is not news.
        drawAnnouncePlate(target, state.casePlate, state.casePlateFade, state.casePlateDrift,
                          Rgb{0.62F, 0.88F, 0.56F}, rightBlock);
    } else {
        drawAnnouncePlate(target, state.placePlate, state.placePlateFade, state.placePlateDrift,
                          kInk, rightBlock);
    }
    // LANE H: the weapon plate before the band, so the room line on its row
    // knows how much of the corner is taken. Rides the vitals' gate: the
    // bottom band belongs to the topic list mid-conversation.
    const int plateClaim = state.showHealth ? drawWeaponPlate(target, state, band) : 0;
    drawBottomBand(target, state, band, plateClaim);
    // LAST, AND IN THE MIDDLE. The one documented exemption from the rule at
    // the top of hud.hpp, clamped to hudAimRect and drawn after everything
    // else so nothing on an edge can be painted over it. With no verb to
    // show it draws nothing at all, which is what keeps the old guarantee --
    // "the HUD leaves the centre completely clear" -- true for every other
    // row on this frame.
    drawAim(target, state);
}


CentreRect hudCompassRect(int width, int height, bool full360) {
    const TopBand band = topBand(width, height);
    const int minor = hudMinorScale(width, height);
    const int half = std::max(compassStripWidth(width, height, full360), width / 2) / 2;
    return CentreRect{width / 2 - half - minor, 0, width / 2 + half + minor, band.bottom + minor};
}

}  // namespace granadad::render
