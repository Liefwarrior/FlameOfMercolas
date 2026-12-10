// The front pages. See front_page.hpp.

#include "granadad/render/front_page.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

#include "granadad/render/hud.hpp"
#include "granadad/render/panel.hpp"

namespace granadad::render {

namespace {

// The conversation surface's own inks, so the four faces and the
// conversation read as one register.
constexpr Rgb kGround{0.04F, 0.04F, 0.05F};
constexpr Rgb kEdge{0.44F, 0.40F, 0.31F};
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
    const int topLimit = centre.y0;
    // A full row of air under the top edge when the band has it, stepped
    // down (never under two units) only when the lines need the room.
    int topPad = metric.cellH();
    const int textRoom = std::max(cellW, width - 2 * cellW);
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
    } else if (!keysText.empty()) {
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
        FrontPageLine line;
        line.kind = FrontPageLine::Kind::Keys;
        line.text = keysText;
        line.scale = m;
        lines.push_back(line);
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
        if (dropLast(FrontPageLine::Kind::Detail) || dropLast(FrontPageLine::Kind::Keys) ||
            dropLast(FrontPageLine::Kind::Subheading)) {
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
    const int bandLimit = height - centre.y1;
    const int pitch = rowPitch(metric);
    int columns = 1;
    while (columns < n && ((n + columns - 1) / columns) * pitch + 2 * minimumPad(metric) >
                              bandLimit) {
        ++columns;
    }
    const int perColumn = (n + columns - 1) / columns;
    const int listHeight = perColumn * pitch;
    const int pad =
        std::max(0, std::min(metric.cellH(), (bandLimit - listHeight) / 2));
    out.columns = columns;
    out.bottomHeight = listHeight + 2 * pad;
    out.bottomY = height - out.bottomHeight;

    int widest = 0;
    for (int i = 0; i < n; ++i) {
        widest = std::max(widest, textWidth(digitPrefix(state, i) + state.rows[
                                                static_cast<std::size_t>(i)], m));
    }
    const int gap = 2 * cellW;
    int columnW = widest + 2 * cellW;
    const int fullRoom = width - 2 * cellW;
    if (columns * columnW + (columns - 1) * gap > fullRoom) {
        columnW = std::max(cellW * 3, (fullRoom - (columns - 1) * gap) / columns);
    }
    const int totalW = columns * columnW + (columns - 1) * gap;
    const int x0 = (width - totalW) / 2;
    for (int i = 0; i < n; ++i) {
        FrontPageRowRect rect;
        rect.index = i;
        rect.x = x0 + (i / perColumn) * (columnW + gap);
        rect.y = out.bottomY + pad + (i % perColumn) * pitch;
        rect.w = columnW;
        rect.h = pitch;
        out.rows.push_back(rect);
    }
    return out;
}

void drawFrontPage(Framebuffer& target, const FrontPageState& state) {
    if (!state.open) {
        return;
    }
    const float fade = std::clamp(state.openAmount, 0.0F, 1.0F);
    if (fade <= 0.0F) {
        return;
    }
    const int width = target.width();
    const int height = target.height();
    const FrontPageLayout layout = frontPageLayout(state, width, height);
    if (!layout.usable) {
        return;
    }
    const PanelMetric metric = panelMetric(width, height);
    const int m = metric.scale;
    const int cellW = metric.cellW();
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
            case FrontPageLine::Kind::Note:
                drawText(target, line.x, y + glyphInset(metric), line.text, kAlertInk,
                         0.96F * fade, line.scale);
                break;
            case FrontPageLine::Kind::Keys: {
                int x = line.x;
                for (std::size_t i = 0; i < state.keys.size(); ++i) {
                    if (i > 0) {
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
    for (const FrontPageRowRect& rect : layout.rows) {
        const bool picked = rect.index == cursor;
        const bool dim = isDim(state, rect.index);
        const int y = rect.y + bottomOffset;
        const std::string prefix = digitPrefix(state, rect.index);
        const std::string label = clipToWidth(
            state.rows[static_cast<std::size_t>(rect.index)],
            std::max(cellW, rect.w - 2 * cellW - textWidth(prefix, m)), m);
        const int textX = rect.x + cellW;
        const int textY = y + glyphInset(metric);
        if (picked) {
            target.fillRect(rect.x, y, rect.w, rect.h, dim ? ink.dim : kPicked,
                            (dim ? 0.55F : 0.95F) * fade);
            const int x = textX + drawText(target, textX, textY, prefix, ink.knockout, fade, m,
                                           0.0F);
            drawText(target, x, textY, label, ink.knockout, fade, m, 0.0F);
            continue;
        }
        const int x = textX + drawText(target, textX, textY, prefix, dim ? ink.dim : ink.key,
                                       (dim ? 0.7F : 1.0F) * fade, m);
        drawText(target, x, textY, label, dim ? ink.dim : kProseInk, (dim ? 0.7F : 0.96F) * fade,
                 m);
    }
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
