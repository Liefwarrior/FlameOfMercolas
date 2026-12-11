#pragma once

// PHASE 14 -- THE FRONT PAGES: the title, the pause menu, and the SAVE and
// LOAD lists. One layout for all four, because they're one page with four
// faces (they all ride the pause menu's state) and they should read like it.
//
// TWO BANDS AND NOTHING BETWEEN THEM, the conversation surface's own rule:
// a header band hugging the top edge, a list band hugging the bottom, and the
// middle of the frame (hudCentreRect) left to the street. Unlike the
// conversation's bands these are sized to what they hold and the rows
// BREATHE -- every row is a full cell plus a unit of air above and below
// the glyphs, so the highlight bar never sits on a letter's top. When a list
// doesn't fit one column at the frame's size it splits into side-by-side
// columns rather than cutting a row.
//
// THE TITLE is the front door: the name drawn at the HUD's larger glyph scale,
// centred, over one centred column of choices.
//
// Pure layout plus one draw call, so the hit test and the frame can't
// disagree about where a row is.

#include <cstdint>
#include <string>
#include <vector>

#include "granadad/render/framebuffer.hpp"
#include "granadad/render/save_facts.hpp"

namespace granadad::render {

/// A key cap and the verb it does: "ENTER" + "PICK".
struct FrontPageKey {
    std::string key;
    std::string verb;
};

struct FrontPageState {
    /// PHASE 15+ (Lane F): bumped by the session each time the page's words
    /// change. Non-zero lets the draw keep its layout between frames; 0 (any
    /// caller that builds a state by hand) lays it out every time.
    std::uint64_t revision = 0;
    bool open = false;
    /// 0 (closed) .. 1 (open): the bands slide in from their edges and fade.
    float openAmount = 1.0F;
    /// The front door: the heading big and centred, and nothing left-aligned.
    bool title = false;
    /// "GRANADAD", "SAVE", "LOAD".
    std::string heading;
    /// "THE DARKSTREETS", a build stamp, "PICK A SLOT".
    std::string subheading;
    /// What the row under the cursor holds, a line each. Dropped from the end
    /// first when the band runs out of room.
    std::vector<std::string> detail;
    /// PHASE 15. Break each detail line at its words to the band's width
    /// rather than cutting it -- the epilogue's lines are sentences, not
    /// readouts. Off on every other face.
    bool wrapDetail = false;
    /// ROUND 5 (the director): the detail is the last thing given up for
    /// room -- the subheading and then the keys go first. The credits' CC-BY
    /// line is a licence term, and at 720 it was the line dropped.
    bool holdDetail = false;
    /// A refusal or an answer ("CAN'T SAVE IN CUSTODY.", "SAVED -- SLOT 2.").
    /// Drawn in the alert ink, and it outranks the detail for room.
    std::string note;
    std::vector<std::string> rows;
    /// Rows that can't be picked right now: drawn dim, no digit.
    std::vector<int> dimRows;
    int cursor = 0;
    /// Print "1 ", "2 " ... before each live row. Off with a pad in hand.
    bool showDigits = true;
    /// The key caps along the header band.
    std::vector<FrontPageKey> keys;
    /// PHASE 15+ (Lane F). A second column per row, right-aligned in the
    /// row's bar in the quiet ink -- the save browser's real-world stamp.
    /// Empty (or shorter than `rows`) means none for that row.
    std::vector<std::string> rowsRight;
    /// PHASE 15+ (Lane F). A picture at the right end of the header band --
    /// the save's thumbnail. `pictureBox` without a `picture` draws the frame
    /// and `pictureNote` in it (a save from before pictures).
    bool pictureBox = false;
    const SaveThumb* picture = nullptr;
    std::string pictureNote;
    /// PHASE 15+ (Lane F). The title's epigraph, under its second name, in
    /// the quiet ink; the first line to go when the band is short.
    std::string epigraph;
};

/// One row's bar, in frame pixels, at rest (openAmount 1).
struct FrontPageRowRect {
    int index = 0;
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};

/// One line of the header band.
struct FrontPageLine {
    enum class Kind { Heading, Subheading, Detail, Note, Keys, Epigraph };
    Kind kind = Kind::Detail;
    std::string text;
    int x = 0;
    int y = 0;
    /// The glyph scale it's drawn at.
    int scale = 1;
    /// LAYOUT PASS (P15+): a Keys line's share of the keys -- they turn
    /// over onto a second line, whole keys only, when one line won't hold
    /// them.
    int keyFirst = 0;
    int keyCount = 0;
};

struct FrontPageLayout {
    bool usable = false;
    /// The body metric's scale (hudMinorScale).
    int scale = 1;
    int topHeight = 0;
    int bottomY = 0;
    int bottomHeight = 0;
    int columns = 1;
    /// LAYOUT PASS (P15+): each row's right-hand words sit on a second line
    /// under its label, when the two will not share one line whole.
    bool rightBelow = false;
    std::vector<FrontPageLine> lines;
    std::vector<FrontPageRowRect> rows;
    /// Where the key caps start when they share the heading's line (the
    /// list pages); -1 when they sit on their own line.
    int keysX = -1;
    /// PHASE 15+ (Lane F): the picture's box (w 0 when there is none) and
    /// the integer step it is shrunk by to fit (1 = as stored).
    int pictureX = 0;
    int pictureY = 0;
    int pictureW = 0;
    int pictureH = 0;
    int pictureShrink = 1;
};

[[nodiscard]] FrontPageLayout frontPageLayout(const FrontPageState& state, int width, int height);

/// Draws both bands. Closed or fully faded draws nothing.
void drawFrontPage(Framebuffer& target, const FrontPageState& state);

/// How many times a front-door page has been RASTERED since the program
/// started -- onto the frame or into the kept layer. A held page paints once
/// and is composited after that, so this stays put while it's held; the 60 fps
/// tests pin that instead of a wall-clock number that moves with machine load.
[[nodiscard]] std::uint64_t frontPagePaintCount() noexcept;

/// The row under a pixel, or -1.
[[nodiscard]] int frontPageRowAt(const FrontPageState& state, int width, int height, int px,
                                 int py);

/// "ENTER PICK   ESC BACK" -- the key caps as one string, the way the band
/// prints them.
[[nodiscard]] std::string frontPageKeysText(const std::vector<FrontPageKey>& keys);

}  // namespace granadad::render
