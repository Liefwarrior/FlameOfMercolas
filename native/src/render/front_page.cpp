// The front pages. See front_page.hpp.

#include "granadad/render/front_page.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "granadad/render/hud.hpp"
#include "granadad/render/panel.hpp"

namespace granadad::render {

namespace {

// The conversation surface's own inks, so the four faces and the
// conversation read as one register.
constexpr Rgb kGround{0.095F, 0.068F, 0.048F};  // LAYOUT PASS: the casebook leather
constexpr Rgb kEdge{0.60F, 0.46F, 0.27F};  // LAYOUT PASS: tooled gilt
constexpr Rgb kSubInk{0.60F, 0.58F, 0.50F};
/// The title's subheading: the game's second name, not a caption -- a full
/// step brighter than kSubInk so it reads against the band at every size.
constexpr Rgb kTitleSubInk{0.86F, 0.80F, 0.64F};
constexpr Rgb kProseInk{0.88F, 0.86F, 0.80F};
constexpr Rgb kPicked{0.98F, 0.86F, 0.42F};
constexpr Rgb kAlertInk{0.90F, 0.62F, 0.30F};

[[nodiscard]] bool isDim(const FrontPageState& state, int row) {
    return std::find(state.dimRows.begin(), state.dimRows.end(), row) != state.dimRows.end();
}

/// "3 " before every row, dim or not -- a row's number is its key, and a key
/// never changes meaning because a row went dim (the dim digit is drawn in
/// the dim ink). Nothing at all with digits off; only nine rows have a key.
[[nodiscard]] std::string digitPrefix(const FrontPageState& state, int row) {
    if (!state.showDigits) {
        return {};
    }
    if (row >= 9) {
        return "  ";
    }
    return std::to_string(row + 1) + " ";
}

/// The row pitch: a cell plus a unit of air, half above the glyphs and half
/// below, so a highlight bar the full pitch tall never touches a letter.
[[nodiscard]] int rowPitch(const PanelMetric& metric) { return metric.cellH() + metric.scale; }

/// Where a row's glyphs start inside its bar.
[[nodiscard]] int glyphInset(const PanelMetric& metric) { return metric.scale; }

/// The air between a band's edge and what it holds: a full row when there is
/// room for one, never less than two units.
[[nodiscard]] int minimumPad(const PanelMetric& metric) { return 2 * metric.scale; }

/// The heading's glyph scale on the title, to start from: twice the HUD's
/// own register -- the name is the front door, not a label -- stepped down
/// until it fits the frame with two cells either side. The layout steps it
/// down further (never under the HUD's register) if the band needs the room.
[[nodiscard]] int titleScale(const std::string& heading, int width, int height,
                             const PanelMetric& metric) {
    int scale = std::max(metric.scale, 2 * hudScale(height));
    while (scale > metric.scale && textWidth(heading, scale) > width - 4 * metric.cellW()) {
        --scale;
    }
    return scale;
}

[[nodiscard]] int lineHeight(const FrontPageLine& line, const PanelMetric& metric) {
    if (line.kind == FrontPageLine::Kind::Heading && line.scale > metric.scale) {
        // The big name: its own glyphs plus two units of air under it.
        return 7 * line.scale + 2 * metric.scale;
    }
    if (line.kind == FrontPageLine::Kind::Heading) {
        // The knocked-out heading bar is a full pitch tall; a unit under it
        // keeps the line below off the fill.
        return rowPitch(metric) + metric.scale;
    }
    return rowPitch(metric);
}

/// PHASE 15. Words onto lines no wider than `pixels`, greedy. A word too
/// long for a line on its own gets a line of its own and is cut later, like
/// any other line.
[[nodiscard]] std::vector<std::string> wrapToWidth(const std::string& text, int pixels,
                                                   int scale) {
    std::vector<std::string> out;
    std::string line;
    std::size_t at = 0;
    while (at < text.size()) {
        const std::size_t space = text.find(' ', at);
        const std::size_t end = space == std::string::npos ? text.size() : space;
        const std::string word = text.substr(at, end - at);
        at = end + 1;
        if (word.empty()) {
            continue;
        }
        const std::string joined = line.empty() ? word : line + " " + word;
        if (!line.empty() && textWidth(joined, scale) > pixels) {
            out.push_back(line);
            line = word;
        } else {
            line = joined;
        }
    }
    if (!line.empty() || out.empty()) {
        out.push_back(line);
    }
    return out;
}

/// PHASE 15+ (Lane F). THE SAVE'S PICTURE, in its frame. Written straight
/// into the overlay's pixels (no texture, nothing allocated): as stored at
/// shrink 1, a box average of each `shrink` square below it. A save from
/// before pictures gets the frame, a dark card and the note in it.
void drawFrontPicture(Framebuffer& target, const FrontPageLayout& layout,
                      const FrontPageState& state, int topOffset, float fade,
                      const PanelMetric& metric) {
    const int m = metric.scale;
    const int x0 = layout.pictureX;
    const int y0 = layout.pictureY + topOffset;
    const int w = layout.pictureW;
    const int h = layout.pictureH;
    // The frame: the band's own edge ink, a unit proud of the picture.
    target.fillRect(x0 - m, y0 - m, w + 2 * m, m, kEdge, 0.9F * fade);
    target.fillRect(x0 - m, y0 + h, w + 2 * m, m, kEdge, 0.9F * fade);
    target.fillRect(x0 - m, y0, m, h, kEdge, 0.9F * fade);
    target.fillRect(x0 + w, y0, m, h, kEdge, 0.9F * fade);
    const SaveThumb* pic = state.picture;
    const bool usable = pic != nullptr && pic->width == kThumbWidth &&
                        pic->height == kThumbHeight &&
                        pic->rgb.size() == static_cast<std::size_t>(kThumbWidth) * kThumbHeight * 3U;
    if (!usable) {
        target.fillRect(x0, y0, w, h, kGround, 0.92F * fade);
        // A hatch, so the empty card reads as a card and not a hole.
        for (int y = y0 + 2 * m; y < y0 + h; y += 4 * m) {
            target.fillRect(x0, y, w, std::max(1, m / 2), kEdge, 0.18F * fade);
        }
        if (!state.pictureNote.empty()) {
            // ROUND 5 (the player): NEVER "NO PIC..". The note turns over at
            // its words when the card is narrow, and steps down a size only
            // when a word alone won't fit.
            const int room = w - 2 * metric.cellW();
            int scale = m;
            std::vector<std::string> lines = wrapToWidth(state.pictureNote, room, scale);
            const auto fits = [&]() {
                if (static_cast<int>(lines.size()) * 7 * scale > h - 2 * scale) {
                    return false;
                }
                for (const std::string& line : lines) {
                    if (textWidth(line, scale) > room) {
                        return false;
                    }
                }
                return true;
            };
            while (!fits() && scale > 1) {
                --scale;
                lines = wrapToWidth(state.pictureNote, room, scale);
            }
            const int block = static_cast<int>(lines.size()) * 7 * scale;
            int y = y0 + (h - block) / 2;
            for (const std::string& line : lines) {
                const std::string shown = clipToWidth(line, room, scale);
                const int tw = textWidth(shown, scale);
                drawText(target, x0 + (w - tw) / 2, y, shown, kSubInk, 0.9F * fade, scale);
                y += 7 * scale;
            }
        }
        return;
    }
    const int shrink = std::max(1, layout.pictureShrink);
    const int area = shrink * shrink;
    std::vector<std::uint32_t>& pixels = target.pixels();
    const int tw = target.width();
    const int th = target.height();
    for (int y = 0; y < h; ++y) {
        const int py = y0 + y;
        if (py < 0 || py >= th) {
            continue;
        }
        for (int x = 0; x < w; ++x) {
            const int px = x0 + x;
            if (px < 0 || px >= tw) {
                continue;
            }
            int r = 0;
            int g = 0;
            int b = 0;
            for (int sy = 0; sy < shrink; ++sy) {
                const std::size_t row = static_cast<std::size_t>(y * shrink + sy) * kThumbWidth;
                for (int sx = 0; sx < shrink; ++sx) {
                    const std::size_t at = (row + static_cast<std::size_t>(x * shrink + sx)) * 3U;
                    r += pic->rgb[at];
                    g += pic->rgb[at + 1U];
                    b += pic->rgb[at + 2U];
                }
            }
            const Rgb colour{static_cast<float>(r / area) / 255.0F,
                             static_cast<float>(g / area) / 255.0F,
                             static_cast<float>(b / area) / 255.0F};
            pixels[target.index(px, py)] = packRgba(colour, fade);
        }
    }
}

}  // namespace

std::string frontPageKeysText(const std::vector<FrontPageKey>& keys) {
    std::string out;
    for (const FrontPageKey& key : keys) {
        if (!out.empty()) {
            out += "   ";
        }
        out += key.key + " " + key.verb;
    }
    return out;
}

FrontPageLayout frontPageLayout(const FrontPageState& state, int width, int height) {
    FrontPageLayout out;
    if (width <= 0 || height <= 0) {
        return out;
    }
    const PanelMetric metric = panelMetric(width, height);
    const CentreRect centre = hudCentreRect(width, height);
    const int m = metric.scale;
    const int cellW = metric.cellW();
    out.scale = m;
    out.usable = true;

    // =====================================================================
    // the header band
    // =====================================================================
    // LAYOUT PASS (P15+): at TEXT SIZE LARGE the header may grow into the
    // world's band, to two fifths of the frame, before a line is dropped.
    const int topLimit = panelTextStep() > 0 ? std::max(centre.y0, height * 2 / 5) : centre.y0;
    // A full row of air under the top edge when the band has it, stepped
    // down (never under two units) only when the lines need the room.
    int topPad = metric.cellH();
    // PHASE 15+ (Lane F): THE PICTURE, at the band's right end, as stored
    // when the band has the height and halved (then thirded...) when it
    // doesn't -- whole steps only, so the pixels stay square. The words get
    // what's left of the line.
    int pictureRoom = 0;
    if (state.pictureBox) {
        const int maxH = std::max(1, topLimit - 2 * minimumPad(metric));
        int shrink = 1;
        while (shrink < 8 && kThumbHeight / shrink > maxH) {
            ++shrink;
        }
        out.pictureShrink = shrink;
        out.pictureW = kThumbWidth / shrink;
        out.pictureH = kThumbHeight / shrink;
        out.pictureX = width - 2 * cellW - out.pictureW;
        pictureRoom = out.pictureW + 3 * cellW;
    }
    const int textRoom = std::max(cellW, width - 2 * cellW - pictureRoom);
    const std::string keysText = frontPageKeysText(state.keys);

    // Built in display order, then thinned in priority order: the detail goes
    // first (from its end), then the keys, then the subheading. The heading
    // and the note always stay -- a refusal outranks everything but the name.
    std::vector<FrontPageLine> lines;
    FrontPageLine heading;
    heading.kind = FrontPageLine::Kind::Heading;
    heading.text = state.heading;
    heading.scale = state.title ? titleScale(state.heading, width, height, metric) : m;
    lines.push_back(heading);
    bool keysOnHeading = false;
    if (state.title) {
        if (!state.subheading.empty()) {
            FrontPageLine sub;
            sub.kind = FrontPageLine::Kind::Subheading;
            sub.text = state.subheading;
            sub.scale = m;
            lines.push_back(sub);
        }
        if (!state.epigraph.empty()) {
            // LAYOUT PASS (P15+): the epigraph turns over at its words
            // rather than being cut, at the large letters.
            for (const std::string& part : wrapToWidth(state.epigraph, textRoom, m)) {
                FrontPageLine epigraph;
                epigraph.kind = FrontPageLine::Kind::Epigraph;
                epigraph.text = part;
                epigraph.scale = m;
                lines.push_back(epigraph);
            }
        }
    } else if (!keysText.empty() && !state.pictureBox) {
        // The list pages carry their keys on the heading's own line, right-
        // aligned, when the line has room for both with two cells between.
        const int left = textWidth(state.heading, m) + 2 * cellW + textWidth(state.subheading, m);
        keysOnHeading = left + 3 * cellW + textWidth(keysText, m) <= textRoom;
    }
    for (const std::string& text : state.detail) {
        // PHASE 15: a sentence breaks at its words; anything else is cut
        // below, the way it always was.
        const std::vector<std::string> parts =
            state.wrapDetail ? wrapToWidth(text, textRoom, m) : std::vector<std::string>{text};
        for (const std::string& part : parts) {
            FrontPageLine line;
            line.kind = FrontPageLine::Kind::Detail;
            line.text = part;
            line.scale = m;
            lines.push_back(line);
        }
    }
    if (!state.note.empty()) {
        FrontPageLine line;
        line.kind = FrontPageLine::Kind::Note;
        line.text = state.note;
        line.scale = m;
        lines.push_back(line);
    }
    if (!keysText.empty() && !keysOnHeading) {
        // LAYOUT PASS (P15+): as many whole keys to a line as it holds.
        const int count = static_cast<int>(state.keys.size());
        int first = 0;
        while (first < count) {
            int take = 1;
            std::vector<FrontPageKey> run{state.keys[static_cast<std::size_t>(first)]};
            while (first + take < count) {
                run.push_back(state.keys[static_cast<std::size_t>(first + take)]);
                if (textWidth(frontPageKeysText(run), m) > textRoom) {
                    run.pop_back();
                    break;
                }
                ++take;
            }
            FrontPageLine line;
            line.kind = FrontPageLine::Kind::Keys;
            line.text = frontPageKeysText(run);
            line.scale = m;
            line.keyFirst = first;
            line.keyCount = take;
            lines.push_back(line);
            first += take;
        }
    }
    const auto total = [&lines, &metric]() {
        int sum = 0;
        for (const FrontPageLine& line : lines) {
            sum += lineHeight(line, metric);
        }
        return sum;
    };
    const auto dropLast = [&lines](FrontPageLine::Kind kind) {
        for (std::size_t i = lines.size(); i > 0; --i) {
            if (lines[i - 1].kind == kind) {
                lines.erase(lines.begin() + static_cast<std::ptrdiff_t>(i - 1));
                return true;
            }
        }
        return false;
    };
    // Room is given back in this order: the air under the top edge (down to
    // two units), the title's name (down to the HUD's register -- a smaller
    // name beats a lost line), then whole lines.
    while (total() + 2 * topPad > topLimit && topPad > std::max(minimumPad(metric), metric.cellH() / 2)) {
        --topPad;
    }
    if (state.title) {
        const int floor = std::max(m, std::min(lines.front().scale, hudScale(height)));
        while (total() + 2 * topPad > topLimit && lines.front().scale > floor) {
            --lines.front().scale;
        }
    }
    while (total() + 2 * topPad > topLimit) {
        // PHASE 15+ (Lane F): the epigraph is the title's mood, the detail
        // is what the cursor will do -- the mood gives way first.
        if (dropLast(FrontPageLine::Kind::Epigraph)) {
            continue;
        }
        const bool dropped =
            state.holdDetail
                ? (dropLast(FrontPageLine::Kind::Subheading) || dropLast(FrontPageLine::Kind::Keys) ||
                   dropLast(FrontPageLine::Kind::Detail))
                : (dropLast(FrontPageLine::Kind::Detail) || dropLast(FrontPageLine::Kind::Keys) ||
                   dropLast(FrontPageLine::Kind::Subheading));
        if (dropped) {
            if (TextProbe* probe = textProbe(); probe != nullptr) {
                ++probe->droppedRows;  // LAYOUT PASS (P15+): the audit
            }
            continue;
        }
        break;
    }
    int y = topPad;
    for (FrontPageLine& line : lines) {
        // Cut to the frame, never run off it.
        const int room = line.kind == FrontPageLine::Kind::Heading && !state.title
                             ? textRoom - 2 * cellW
                             : textRoom;
        if (textWidth(line.text, line.scale) > room) {
            line.text = clipToWidth(line.text, room, line.scale);
        }
        const int w = textWidth(line.text, line.scale);
        if (state.title) {
            line.x = (width - w) / 2;
        } else if (line.kind == FrontPageLine::Kind::Heading) {
            // Knocked out of a fill a cell wider on each side.
            line.x = 2 * cellW;
        } else {
            line.x = cellW;
        }
        line.y = y;
        y += lineHeight(line, metric);
    }
    out.topHeight = std::min(topLimit, y + topPad);
    if (state.pictureBox) {
        // The band grows to hold the picture with the same air either side
        // of it the words have, never past its limit.
        const int pad = std::max(minimumPad(metric), std::min(topPad, (topLimit - out.pictureH) / 2));
        out.topHeight = std::min(topLimit, std::max(out.topHeight, out.pictureH + 2 * pad));
        out.pictureY = std::max(0, (out.topHeight - out.pictureH) / 2);
    }
    if (keysOnHeading) {
        out.keysX = width - cellW - textWidth(keysText, m);
    }
    out.lines = std::move(lines);

    // =====================================================================
    // the list band
    // =====================================================================
    const int n = static_cast<int>(state.rows.size());
    if (n == 0) {
        return out;
    }
    // LAYOUT PASS (P15+): at TEXT SIZE LARGE the list may rise into the
    // world's band, up to the header, before a row is cut. The world shows
    // between the bands whenever they leave it room.
    const int bandLimit = panelTextStep() > 0
                              ? std::max(height - centre.y1, height - out.topHeight)
                              : height - centre.y1;
    const int pitch = rowPitch(metric);
    int widestLeft = 0;
    int widestRight = 0;
    int widestPrefix = 0;
    for (int i = 0; i < n; ++i) {
        widestLeft = std::max(widestLeft, textWidth(digitPrefix(state, i) + state.rows[
                                                static_cast<std::size_t>(i)], m));
        widestPrefix = std::max(widestPrefix, textWidth(digitPrefix(state, i), m));
        if (static_cast<std::size_t>(i) < state.rowsRight.size()) {
            widestRight = std::max(
                widestRight, textWidth(state.rowsRight[static_cast<std::size_t>(i)], m));
        }
    }
    const int gap = 2 * cellW;
    const int fullRoom = width - 2 * cellW;
    const auto columnsFor = [&](int rowH) {
        int c = 1;
        while (c < n && ((n + c - 1) / c) * rowH + 2 * minimumPad(metric) > bandLimit) {
            ++c;
        }
        return c;
    };
    // PHASE 15+ (Lane F): the second column, three cells clear of the
    // widest first one.
    const int oneLine = widestLeft + (widestRight > 0 ? 3 * cellW + widestRight : 0) + 2 * cellW;
    const int twoLine = std::max(widestLeft, widestPrefix + widestRight) + 2 * cellW;
    int columns = columnsFor(pitch);
    const bool oneFits = columns * oneLine + (columns - 1) * gap <= fullRoom;
    if (!oneFits && widestRight > 0) {
        const int stacked = columnsFor(2 * pitch);
        if (stacked * twoLine + (stacked - 1) * gap <= fullRoom) {
            out.rightBelow = true;
            columns = stacked;
        }
    }
    const int rowH = out.rightBelow ? 2 * pitch : pitch;
    const int perColumn = (n + columns - 1) / columns;
    const int listHeight = perColumn * rowH;
    const int pad =
        std::max(0, std::min(metric.cellH(), (bandLimit - listHeight) / 2));
    out.columns = columns;
    out.bottomHeight = listHeight + 2 * pad;
    out.bottomY = height - out.bottomHeight;
    const int widest = (out.rightBelow ? twoLine : oneLine) - 2 * cellW;
    int columnW = widest + 2 * cellW;
    if (columns * columnW + (columns - 1) * gap > fullRoom) {
        columnW = std::max(cellW * 3, (fullRoom - (columns - 1) * gap) / columns);
    }
    const int totalW = columns * columnW + (columns - 1) * gap;
    const int x0 = (width - totalW) / 2;
    for (int i = 0; i < n; ++i) {
        FrontPageRowRect rect;
        rect.index = i;
        rect.x = x0 + (i / perColumn) * (columnW + gap);
        rect.y = out.bottomY + pad + (i % perColumn) * rowH;
        rect.w = columnW;
        rect.h = rowH;
        out.rows.push_back(rect);
    }
    return out;
}

namespace {

/// THE 60 FPS RULE: the last layout drawn, and each row's label cut to its
/// width, kept while the page's revision and the frame's size hold.
struct KeptFrontLayout {
    std::uint64_t revision = 0;
    int width = 0;
    int height = 0;
    FrontPageLayout layout;
    std::vector<std::string> labels;
};

}  // namespace

namespace {

std::uint64_t gFrontPagePaints = 0;

void paintFrontPage(Framebuffer& target, const FrontPageState& state) {
    if (!state.open) {
        return;
    }
    ++gFrontPagePaints;
    const float fade = std::clamp(state.openAmount, 0.0F, 1.0F);
    if (fade <= 0.0F) {
        return;
    }
    const int width = target.width();
    const int height = target.height();
    static KeptFrontLayout kept;
    const PanelMetric metric = panelMetric(width, height);
    const int m = metric.scale;
    const int cellW = metric.cellW();
    if (state.revision == 0 || kept.revision != state.revision || kept.width != width ||
        kept.height != height) {
        kept.layout = frontPageLayout(state, width, height);
        kept.revision = state.revision;
        kept.width = width;
        kept.height = height;
        kept.labels.clear();
        for (const FrontPageRowRect& rect : kept.layout.rows) {
            const std::string prefix = digitPrefix(state, rect.index);
            const std::string_view right =
                static_cast<std::size_t>(rect.index) < state.rowsRight.size()
                    ? std::string_view(state.rowsRight[static_cast<std::size_t>(rect.index)])
                    : std::string_view();
            const int rightW =
                right.empty() || kept.layout.rightBelow ? 0 : textWidth(right, m) + 3 * cellW;
            kept.labels.push_back(clipToWidth(
                state.rows[static_cast<std::size_t>(rect.index)],
                std::max(cellW, rect.w - 2 * cellW - textWidth(prefix, m) - rightW), m));
        }
    }
    const FrontPageLayout& layout = kept.layout;
    if (!layout.usable) {
        return;
    }
    const PanelInk& ink = panelInk();

    // ---- the header band, sliding down off the top edge -----------------
    const int topOffset =
        -static_cast<int>(static_cast<float>(layout.topHeight) * (1.0F - fade));
    target.fillRect(0, topOffset, width, layout.topHeight, kGround, kBandGroundAlpha * fade);
    target.fillRect(0, topOffset + layout.topHeight - m, width, m, kEdge, 0.9F * fade);
    for (const FrontPageLine& line : layout.lines) {
        const int y = line.y + topOffset;
        switch (line.kind) {
            case FrontPageLine::Kind::Heading:
                if (state.title) {
                    drawText(target, line.x, y, line.text, kPicked, fade, line.scale);
                } else {
                    const int w = textWidth(line.text, m);
                    target.fillRect(line.x - cellW, y, w + 2 * cellW, rowPitch(metric), kPicked,
                                    0.95F * fade);
                    drawText(target, line.x, y + glyphInset(metric), line.text, ink.knockout,
                             fade, m, 0.0F);
                    if (!state.subheading.empty()) {
                        drawText(target, line.x + w + 2 * cellW, y + glyphInset(metric),
                                 state.subheading, kSubInk, 0.9F * fade, m);
                    }
                    if (layout.keysX >= 0) {
                        int x = layout.keysX;
                        for (std::size_t i = 0; i < state.keys.size(); ++i) {
                            if (i > 0) {
                                x += textWidth("   ", m);
                            }
                            x += drawText(target, x, y + glyphInset(metric), state.keys[i].key,
                                          ink.key, fade, m);
                            x += textWidth(" ", m);
                            x += drawText(target, x, y + glyphInset(metric), state.keys[i].verb,
                                          ink.dim, 0.9F * fade, m);
                        }
                    }
                }
                break;
            case FrontPageLine::Kind::Subheading:
                drawText(target, line.x, y + glyphInset(metric), line.text,
                         state.title ? kTitleSubInk : kSubInk, (state.title ? 1.0F : 0.9F) * fade,
                         line.scale);
                break;
            case FrontPageLine::Kind::Detail:
                drawText(target, line.x, y + glyphInset(metric), line.text, kProseInk,
                         0.96F * fade, line.scale);
                break;
            case FrontPageLine::Kind::Epigraph:
                drawText(target, line.x, y + glyphInset(metric), line.text, kSubInk,
                         0.85F * fade, line.scale);
                break;
            case FrontPageLine::Kind::Note:
                drawText(target, line.x, y + glyphInset(metric), line.text, kAlertInk,
                         0.96F * fade, line.scale);
                break;
            case FrontPageLine::Kind::Keys: {
                int x = line.x;
                const std::size_t keyEnd = std::min(
                    state.keys.size(), static_cast<std::size_t>(line.keyFirst + line.keyCount));
                for (std::size_t i = static_cast<std::size_t>(line.keyFirst); i < keyEnd; ++i) {
                    if (i > static_cast<std::size_t>(line.keyFirst)) {
                        x += textWidth("   ", m);
                    }
                    x += drawText(target, x, y + glyphInset(metric), state.keys[i].key, ink.key,
                                  fade, m);
                    x += textWidth(" ", m);
                    x += drawText(target, x, y + glyphInset(metric), state.keys[i].verb, ink.dim,
                                  0.9F * fade, m);
                }
                break;
            }
        }
    }

    if (state.pictureBox && layout.pictureW > 0) {
        drawFrontPicture(target, layout, state, topOffset, fade, metric);
    }

    // ---- the list band, rising off the bottom edge -----------------------
    if (layout.rows.empty()) {
        return;
    }
    const int bottomOffset =
        static_cast<int>(static_cast<float>(layout.bottomHeight) * (1.0F - fade));
    const int bandY = layout.bottomY + bottomOffset;
    target.fillRect(0, bandY, width, layout.bottomHeight, kGround, kBandGroundAlpha * fade);
    target.fillRect(0, bandY, width, m, kEdge, 0.9F * fade);
    const int cursor = std::clamp(state.cursor, 0, static_cast<int>(state.rows.size()) - 1);
    for (std::size_t r = 0; r < layout.rows.size(); ++r) {
        const FrontPageRowRect& rect = layout.rows[r];
        const bool picked = rect.index == cursor;
        const bool dim = isDim(state, rect.index);
        const int y = rect.y + bottomOffset;
        const std::string prefix = digitPrefix(state, rect.index);
        // PHASE 15+ (Lane F): the second column takes its own width off the
        // right end first; the label is cut to what's left.
        const std::string_view right =
            static_cast<std::size_t>(rect.index) < state.rowsRight.size()
                ? std::string_view(state.rowsRight[static_cast<std::size_t>(rect.index)])
                : std::string_view();
        const int rightW = right.empty() ? 0 : textWidth(right, m) + 3 * cellW;
        const std::string& label = kept.labels[r];
        const int textX = rect.x + cellW;
        const int textY = y + glyphInset(metric);
        // LAYOUT PASS (P15+): stacked, the right-hand words sit under the
        // label, lined up after the digit.
        const int rightX = layout.rightBelow
                               ? textX + textWidth(prefix, m)
                               : rect.x + rect.w - cellW - (rightW > 0 ? rightW - 3 * cellW : 0);
        const int rightY = layout.rightBelow ? textY + rowPitch(metric) : textY;
        if (picked) {
            target.fillRect(rect.x, y, rect.w, rect.h, dim ? ink.dim : kPicked,
                            (dim ? 0.55F : 0.95F) * fade);
            const int x = textX + drawText(target, textX, textY, prefix, ink.knockout, fade, m,
                                           0.0F);
            drawText(target, x, textY, label, ink.knockout, fade, m, 0.0F);
            if (!right.empty()) {
                drawText(target, rightX, rightY, right, ink.knockout, 0.8F * fade, m, 0.0F);
            }
            continue;
        }
        const int x = textX + drawText(target, textX, textY, prefix, dim ? ink.dim : ink.key,
                                       (dim ? 0.7F : 1.0F) * fade, m);
        drawText(target, x, textY, label, dim ? ink.dim : kProseInk, (dim ? 0.7F : 0.96F) * fade,
                 m);
        if (!right.empty()) {
            drawText(target, rightX, rightY, right, dim ? ink.dim : kSubInk,
                     (dim ? 0.7F : 0.9F) * fade, m);
        }
    }
}

}  // namespace

std::uint64_t frontPagePaintCount() noexcept { return gFrontPagePaints; }

void drawFrontPage(Framebuffer& target, const FrontPageState& state) {
    if (!state.open) {
        return;
    }
    // THE 60 FPS RULE. Sliding in or out, or carrying a one-frame warning,
    // the page is painted straight onto the frame; held still, it's painted
    // once into a kept layer and laid over the frame from then on.
    const bool still = state.revision != 0 && state.openAmount >= 1.0F;
    if (!still) {
        paintFrontPage(target, state);
        return;
    }
    static Framebuffer layer(1, 1);
    static std::uint64_t layerRevision = 0;
    if (layer.width() != target.width() || layer.height() != target.height()) {
        layer = Framebuffer(target.width(), target.height());
        layerRevision = 0;
    }
    if (layerRevision != state.revision) {
        layer.clearTransparent();
        paintFrontPage(layer, state);
        layerRevision = state.revision;
    }
    compositeOver(target, layer);
}

int frontPageRowAt(const FrontPageState& state, int width, int height, int px, int py) {
    if (!state.open) {
        return -1;
    }
    const FrontPageLayout layout = frontPageLayout(state, width, height);
    for (const FrontPageRowRect& rect : layout.rows) {
        if (px >= rect.x && px < rect.x + rect.w && py >= rect.y && py < rect.y + rect.h) {
            return rect.index;
        }
    }
    return -1;
}

}  // namespace granadad::render
