#include "granadad/render/dialogue_view.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "granadad/render/panel.hpp"

namespace granadad::render {

namespace {

constexpr Rgb kPanel{0.095F, 0.068F, 0.048F};  // LAYOUT PASS: the casebook leather
constexpr Rgb kEdge{0.60F, 0.46F, 0.27F};  // LAYOUT PASS: tooled gilt
constexpr Rgb kEpithetInk{0.60F, 0.58F, 0.50F};
constexpr Rgb kSpeechInk{0.88F, 0.86F, 0.80F};
/// PHASE 15+ (LANE T): the part of a line still arriving, drawn faint, so the
/// typewriter reveal brightens a sentence and never photographs as a cut one.
constexpr float kRevealPendingAlpha = 0.30F;
constexpr Rgb kTopicPicked{0.98F, 0.86F, 0.42F};
constexpr Rgb kHaggleInk{0.90F, 0.76F, 0.42F};
constexpr Rgb kAlertInk{0.90F, 0.62F, 0.30F};
/// TASK #82. THE ONE ROW THAT SAYS "THIS IS A CASEBOOK ENTRY, NOT A LEAD ON
/// THE LIST" -- muted, the same register the epithet already reads at,
/// because a dateline is reference material read deliberately and not the
/// thing the eye should land on first.
constexpr Rgb kCaseRefInk{0.58F, 0.56F, 0.48F};
/// TASK #82. THE PARCHMENT PALETTE. Warm and dim rather than inverted to a
/// bright page -- this build's whole HUD is dark panels and light ink read
/// by what reads as lamplight, and a letter is a page held up to that same
/// lamp, not a sheet lit from behind.
constexpr Rgb kParchmentPanel{0.16F, 0.11F, 0.06F};
constexpr Rgb kParchmentEdge{0.62F, 0.46F, 0.22F};
constexpr Rgb kParchmentInk{0.86F, 0.74F, 0.52F};

/// Attitude colouring. The one place standing is a COLOUR and not a word: you
/// should be able to tell across a room, without reading, that the man behind
/// the bar has stopped liking you.
///
/// IT IS ALSO THE SELECTION FILL NOW. UI-REFERENCE-TERMINAL.md's rule is that
/// the inverted highlight takes "the ENTITY'S own accent" -- Blood's row fills
/// bright green, not one global highlight hue -- and on a conversation surface
/// the entity is the person you are talking to. So a hostile topic list lights
/// up red and a friend's lights up green, and standing is legible from the
/// shape of the cursor before a word of the header is read.
[[nodiscard]] Rgb attitudeInk(const std::string& attitude) noexcept {
    if (attitude == "HOSTILE") {
        return Rgb{0.86F, 0.28F, 0.22F};
    }
    if (attitude == "COLD") {
        return Rgb{0.58F, 0.64F, 0.78F};
    }
    if (attitude == "WARM" || attitude == "FRIEND" || attitude == "KIN") {
        return Rgb{0.52F, 0.82F, 0.48F};
    }
    return Rgb{0.70F, 0.68F, 0.62F};
}

/// One glyph is one cell, and every string this surface prints is ASCII by the
/// time it gets here (foldToAscii runs in the raws loader).
[[nodiscard]] int cellsOf(const std::string& text) noexcept {
    return static_cast<int>(text.size());
}

/// A printed topic row -- "6 PICK THEIR POCKET", "0 MORE (2/3)" -- split back
/// into the key the player presses and the label it names.
///
/// topicRowsFor STAYS THE DRAWING PATH, which is the whole point of it being a
/// separate function: the S4 review reinstated a paging bug in the draw code
/// and the gate stayed green, so the rows a test can drive have to be the rows
/// that are actually printed. This composes PanelOptions out of exactly what it
/// returns rather than re-deriving the page here, so the mutation that empties
/// that vector still empties this list.
[[nodiscard]] PanelOption topicOption(const std::string& row, const Rgb& accent) {
    PanelOption option;
    option.accent = accent;
    option.valueInk = InkRole::Number;
    const std::size_t space = row.find(' ');
    if (space == std::string::npos) {
        option.label = row;
        return option;
    }
    option.key = row.substr(0, space);
    option.label = row.substr(space + 1);
    return option;
}

/// What rides the rule at the top of the bottom band.
///
/// UI-REFERENCE-TERMINAL.md, on the actor sheet: "Text can ride the horizontal
/// rule ... A cheap way to place a persistent fact without spending a line on
/// it." It is cheap here for a reason that is a measurement rather than a
/// preference -- the bottom band may not begin above the exclusion rectangle,
/// which at 320x180 leaves it FIVE rows in total. A header row and an interior
/// rule would have spent two of the three that are not border, and a two-row
/// topic list is not a topic list. So the header rides the rule the frame was
/// going to draw anyway, and every row of the band stays the list's.
struct BandHeader {
    /// The selection named in prose -- the reference's own "Selected tile:
    /// (28,13) The Poisoned Dusts". Takes the subject's accent.
    std::string subject;
    /// The persistent readout, right-aligned: the page you are on, the price
    /// being argued over, what a composition costs. Dim.
    std::string readout;
};

/// How much room the bottom band has, in the grid it draws on.
///
/// IT MAY NOT BEGIN ABOVE THE EXCLUSION RECTANGLE, which is the whole
/// constraint on this surface and is not negotiable (COMBAT-FEEL-REFERENCE
/// section 3). Derived ONCE, here, because both drawDialogue and
/// dialogueTopicLayout need the same answer and two copies of this arithmetic
/// is how a planned layout and a drawn one drift apart.
struct BandGeometry {
    int cells = 0;
    int rows = 0;
    bool usable = false;
};

[[nodiscard]] BandGeometry bandGeometryFor(const PanelMetric& metric, int width, int height) {
    const CentreRect centre = hudCentreRect(width, height);
    BandGeometry geometry;
    // LAYOUT PASS (P15+): at TEXT SIZE LARGE the band may rise to two fifths
    // of the frame, so a whole page of topics (nine and MORE) still fits at
    // the large letters and MORE only ever turns a real page.
    const int top = panelTextStep() > 0 ? std::min(centre.y1, height * 3 / 5) : centre.y1;
    geometry.rows = metric.rowsIn(height - (top + metric.scale));
    geometry.cells = metric.cellsIn(width);
    // Three rows is a border and one content row. Four cells is two edges and
    // two of content. Below either there is no pane to draw.
    geometry.usable = geometry.rows >= 3 && geometry.cells >= 4;
    return geometry;
}

/// A CEILING, NOT A SETTING -- planOptionList picks the actual count from the
/// longest entry against the width available, which is the rule
/// UI-REFERENCE-TERMINAL.md states outright ("Column count follows content, not
/// a fixed setting") and the rule this file used to break by authoring
/// kTopicColumns == 3 at every resolution.
[[nodiscard]] OptionListStyle topicListStyle() {
    OptionListStyle style;
    style.maxColumns = 4;
    style.gutterCells = 2;
    style.alignValues = false;
    return style;
}

/// Rules and edges out of the shared vocabulary, at this surface's palette.
[[nodiscard]] FrameStyle bandStyle(float fade, bool parchment) {
    FrameStyle style;
    // `◆` at every corner and junction, consistently, across the whole
    // surface -- the same choice keys_page.cpp, casebook_page.cpp and
    // creation_page.cpp already made, so the four converted screens are one
    // register and not four dialects of it.
    style.junction = Motif::Diamond;
    style.alpha = fade;
    // A BAND, NOT A PAGE. The first-person view is behind these panels and is
    // allowed to show through -- you are meant to still see who is talking.
    // kBandGroundAlpha rather than kPageGroundAlpha, and the two are named so
    // the difference reads as a decision instead of as more drift.
    style.groundAlpha = kBandGroundAlpha;
    style.rule = parchment ? kParchmentEdge : kEdge;
    style.ground = parchment ? kParchmentPanel : kPanel;
    return style;
}

}  // namespace

int topicPageCount(std::size_t topics) noexcept {
    if (topics == 0) {
        return 1;
    }
    return static_cast<int>((topics + static_cast<std::size_t>(kTopicPageSize) - 1) /
                            static_cast<std::size_t>(kTopicPageSize));
}

int topicPageOf(int index) noexcept {
    return std::max(0, index) / kTopicPageSize;
}

bool topicsPaginate(std::size_t topics) noexcept {
    return topicPageCount(topics) > 1;
}

std::string dialogueDetailLine(const DialogueViewState& state) {
    if (state.topics.empty()) {
        return {};
    }
    // The cursor is an index into the WHOLE list, never into the page -- which
    // is the contract DialogueViewState::cursor already states. A cursor that
    // has run off the end of a shrinking list names nothing rather than
    // reading past it.
    if (state.cursor < 0 || static_cast<std::size_t>(state.cursor) >= state.topics.size()) {
        return {};
    }
    // Only when the cursor is actually on the page being shown. Pressing 0 to
    // turn the page leaves the cursor behind on the old one, and a detail line
    // describing a row nobody can see is worse than no detail line.
    if (topicPageOf(state.cursor) != state.page) {
        return {};
    }
    return state.topics[static_cast<std::size_t>(state.cursor)];
}

std::vector<std::string> wrapText(const std::string& text, std::size_t columns) {
    std::vector<std::string> lines;
    if (columns == 0) {
        return lines;
    }
    std::string current;
    std::size_t at = 0;
    while (at < text.size()) {
        // One word, plus the run of spaces that follows it.
        std::size_t end = text.find(' ', at);
        if (end == std::string::npos) {
            end = text.size();
        }
        const std::string word = text.substr(at, end - at);
        at = end;
        while (at < text.size() && text[at] == ' ') {
            ++at;
        }
        if (word.empty()) {
            continue;
        }
        if (current.empty()) {
            current = word;
        } else if (current.size() + 1 + word.size() <= columns) {
            current += ' ';
            current += word;
        } else {
            lines.push_back(current);
            current = word;
        }
        // A single word longer than the column has to be cut somewhere.
        while (current.size() > columns) {
            lines.push_back(current.substr(0, columns));
            current = current.substr(columns);
        }
    }
    if (!current.empty()) {
        lines.push_back(current);
    }
    return lines;
}

namespace {

struct WrapToken {
    std::string text;
    int words = 0;
    std::vector<WrappedKeywordRun> spans;
};

[[nodiscard]] int countWordsIn(std::string_view text) noexcept {
    int count = 0;
    bool inWord = false;
    for (char c : text) {
        if (c == ' ') {
            inWord = false;
        } else if (!inWord) {
            inWord = true;
            ++count;
        }
    }
    return count;
}

[[nodiscard]] std::size_t lineTextWidth(const std::vector<WrapToken>& tokens) noexcept {
    std::size_t width = 0;
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        if (i > 0) {
            ++width;
        }
        width += tokens[i].text.size();
    }
    return width;
}

[[nodiscard]] int lineWordCount(const std::vector<WrapToken>& tokens) noexcept {
    int count = 0;
    for (const WrapToken& tok : tokens) {
        count += tok.words;
    }
    return count;
}

[[nodiscard]] WrappedDialogueLine materializeLine(const std::vector<WrapToken>& tokens,
                                                  int entryIndex) {
    WrappedDialogueLine out;
    out.entryIndex = entryIndex;
    out.blank = false;
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        if (i > 0) {
            out.text.push_back(' ');
        }
        const std::size_t offset = out.text.size();
        out.text += tokens[i].text;
        for (const WrappedKeywordRun& span : tokens[i].spans) {
            WrappedKeywordRun shifted = span;
            shifted.colStart += offset;
            out.keywords.push_back(std::move(shifted));
        }
    }
    return out;
}

}  // namespace

std::vector<WrappedDialogueLine> wrapDialogueParagraph(
    const std::string& text,
    const std::vector<DialogueKeywordSpan>& keywords,
    std::size_t columns,
    int entryIndex) {
    std::vector<WrappedDialogueLine> result;
    if (columns == 0 || text.empty()) {
        return result;
    }

    // Clamp keyword spans to valid byte bounds inside `text`.
    struct ClampedSpan {
        std::size_t start = 0;
        std::size_t end = 0;
        int index = -1;
        std::string topicId;
    };
    std::vector<ClampedSpan> validSpans;
    validSpans.reserve(keywords.size());
    for (std::size_t k = 0; k < keywords.size(); ++k) {
        const DialogueKeywordSpan& kw = keywords[k];
        if (kw.length == 0 || kw.start >= text.size()) {
            continue;
        }
        const std::size_t end = std::min(text.size(), kw.start + kw.length);
        if (end > kw.start) {
            validSpans.push_back(
                ClampedSpan{kw.start, end, static_cast<int>(k), kw.topicId});
        }
    }

    // Tokenize into atomic units: normal whitespace-delimited words, and
    // unbroken keyword spans (including any immediately attached punctuation
    // without intervening spaces so punctuation is never orphaned).
    std::vector<WrapToken> tokens;
    std::size_t pos = 0;
    while (pos < text.size()) {
        while (pos < text.size() && text[pos] == ' ') {
            ++pos;
        }
        if (pos >= text.size()) {
            break;
        }
        const std::size_t segStart = pos;
        std::size_t segEnd = segStart;
        while (segEnd < text.size()) {
            bool jumped = false;
            for (const ClampedSpan& sp : validSpans) {
                if (segEnd >= sp.start && segEnd < sp.end) {
                    segEnd = sp.end;
                    jumped = true;
                    break;
                }
            }
            if (jumped) {
                continue;
            }
            if (text[segEnd] == ' ') {
                break;
            }
            ++segEnd;
        }
        WrapToken tok;
        tok.text = text.substr(segStart, segEnd - segStart);
        tok.words = std::max(1, countWordsIn(tok.text));
        for (const ClampedSpan& sp : validSpans) {
            if (sp.end <= segStart || sp.start >= segEnd) {
                continue;
            }
            const std::size_t s = std::max(segStart, sp.start);
            const std::size_t e = std::min(segEnd, sp.end);
            if (e > s) {
                tok.spans.push_back(
                    WrappedKeywordRun{s - segStart, e - s, sp.index, sp.topicId});
            }
        }
        tokens.push_back(std::move(tok));
        pos = segEnd;
    }

    if (tokens.empty()) {
        return result;
    }

    // Greedy pack tokens into lines. Only split a token if the token alone
    // exceeds `columns`.
    std::vector<std::vector<WrapToken>> lines;
    std::vector<WrapToken> current;
    std::size_t currentWidth = 0;

    auto flushCurrent = [&]() {
        if (!current.empty()) {
            lines.push_back(std::move(current));
            current.clear();
            currentWidth = 0;
        }
    };

    for (WrapToken& tok : tokens) {
        if (tok.text.size() > columns) {
            flushCurrent();
            std::size_t off = 0;
            while (off < tok.text.size()) {
                const std::size_t chunkLen = std::min(columns, tok.text.size() - off);
                WrapToken chunk;
                chunk.text = tok.text.substr(off, chunkLen);
                chunk.words = std::max(1, countWordsIn(chunk.text));
                for (const WrappedKeywordRun& sp : tok.spans) {
                    const std::size_t spEnd = sp.colStart + sp.colLength;
                    const std::size_t cStart = std::max(off, sp.colStart);
                    const std::size_t cEnd = std::min(off + chunkLen, spEnd);
                    if (cEnd > cStart) {
                        chunk.spans.push_back(WrappedKeywordRun{
                            cStart - off, cEnd - cStart, sp.keywordIndex, sp.topicId});
                    }
                }
                lines.push_back({std::move(chunk)});
                off += chunkLen;
            }
            continue;
        }
        if (current.empty()) {
            currentWidth = tok.text.size();
            current.push_back(std::move(tok));
        } else if (currentWidth + 1 + tok.text.size() <= columns) {
            currentWidth += 1 + tok.text.size();
            current.push_back(std::move(tok));
        } else {
            flushCurrent();
            currentWidth = tok.text.size();
            current.push_back(std::move(tok));
        }
    }
    flushCurrent();

    // Widow elimination: the last wrapped line of a multi-line paragraph holds
    // at least two words, pulling one token down from the previous line when
    // it fits without emptying the previous line.
    if (lines.size() >= 2 && lineWordCount(lines.back()) == 1) {
        std::vector<WrapToken>& prev = lines[lines.size() - 2];
        std::vector<WrapToken>& last = lines.back();
        if (prev.size() >= 2) {
            const std::size_t pulledWidth = prev.back().text.size() + 1 + lineTextWidth(last);
            if (pulledWidth <= columns) {
                last.insert(last.begin(), std::move(prev.back()));
                prev.pop_back();
            }
        }
    }

    result.reserve(lines.size());
    for (const std::vector<WrapToken>& line : lines) {
        result.push_back(materializeLine(line, entryIndex));
    }
    return result;
}

std::vector<WrappedDialogueLine> wrapDialogueHistory(
    const std::vector<DialogueHistoryEntry>& history,
    std::size_t columns) {
    std::vector<WrappedDialogueLine> out;
    if (columns == 0) {
        return out;
    }
    bool hasAny = false;
    for (std::size_t i = 0; i < history.size(); ++i) {
        std::vector<WrappedDialogueLine> para = wrapDialogueParagraph(
            history[i].text, history[i].keywords, columns, static_cast<int>(i));
        if (para.empty()) {
            continue;
        }
        if (hasAny) {
            WrappedDialogueLine gap;
            gap.entryIndex = static_cast<int>(i);
            gap.blank = true;
            out.push_back(std::move(gap));
        }
        for (WrappedDialogueLine& line : para) {
            out.push_back(std::move(line));
        }
        hasAny = true;
    }
    return out;
}

SideColumnGeometry dialogueSideColumn(int width, int height) noexcept {
    SideColumnGeometry out;
    const PanelMetric metric = panelMetric(width, height);
    const CentreRect centre = hudCentreRect(width, height);
    // A pixel of the metric shy of the centre, the bottom band's own margin.
    const int cells = metric.cellsIn(centre.x0 - metric.scale);
    const int rows = metric.rowsIn(centre.y1 - centre.y0);
    out.bounds = PanelRect{0, centre.y0, metric.widthOf(cells), metric.heightOf(rows)};
    out.textCells = cells - 2;
    out.textRows = rows - 3;  // two edges and the marker row
    // Twelve cells is about two words a line; under that a column is a list
    // of syllables, not a page.
    out.usable = out.textCells >= 12 && out.textRows >= 3;
    return out;
}

std::vector<int> sideColumnPageStarts(const std::vector<WrappedDialogueLine>& lines, int rows) {
    std::vector<int> starts;
    const int total = static_cast<int>(lines.size());
    const int perPage = std::max(1, rows);
    const auto at = [&lines](int i) -> const WrappedDialogueLine& {
        return lines[static_cast<std::size_t>(i)];
    };
    int from = 0;
    while (from < total) {
        while (from < total && at(from).blank) {
            ++from;
        }
        if (from >= total) {
            break;
        }
        starts.push_back(from);
        int end = std::min(total, from + perPage);
        // A paragraph's first line alone at the foot goes over with the rest.
        if (end < total && end - 1 > from && !at(end - 1).blank && !at(end).blank &&
            at(end).entryIndex == at(end - 1).entryIndex &&
            (at(end - 2).blank || at(end - 2).entryIndex != at(end - 1).entryIndex)) {
            --end;
        }
        from = end;
    }
    if (starts.empty()) {
        starts.push_back(0);
    }
    return starts;
}

int dialogueSideColumnPages(const std::vector<DialogueHistoryEntry>& column, int width,
                            int height) {
    const SideColumnGeometry side = dialogueSideColumn(width, height);
    if (!side.usable || column.empty()) {
        return 0;
    }
    const std::vector<WrappedDialogueLine> lines =
        wrapDialogueHistory(column, static_cast<std::size_t>(side.textCells));
    return static_cast<int>(sideColumnPageStarts(lines, side.textRows).size());
}

std::string clipLabel(const std::string& label, std::size_t room) {
    if (room == 0) {
        return {};
    }
    if (label.size() <= room) {
        return label;
    }
    if (TextProbe* probe = textProbe(); probe != nullptr) {
        probe->cuts.push_back(label);  // LAYOUT PASS (P15+): the audit
    }
    // One glyph of the room is the mark, so the cut label is never wider than
    // the whole label would have been.
    const std::size_t keep = room - 1;
    const std::size_t space = label.rfind(' ', keep);
    // A leading number and a space is how a topic row is composed ("6 THE
    // VANISHED CLERK"), so the FIRST space is furniture rather than a word
    // boundary -- cutting there would print "6." and name nothing.
    const std::size_t firstSpace = label.find(' ');
    // AND A WORD BOUNDARY IS A PREFERENCE, NOT A LAW. "6 PICK THEIR POCKET" in
    // eighteen columns breaks after "THEIR" and throws five usable columns
    // away, which reads worse than the mid-word cut it was meant to fix. So the
    // boundary wins only when it keeps nearly all the room; otherwise the cut
    // is where the column ends, and the mark is what makes that legible.
    //
    // THE CONVERSATION SURFACE NO LONGER CALLS THIS AT ALL, and that is the
    // right fix rather than a cleverer cut: eighteen glyphs was never enough
    // for "PICK THEIR POCKET" and no rule can make it be. See drawDialogue --
    // the topic list picks its column count from the longest label it actually
    // holds, so nothing is cut. menu_view.cpp's tiled panels still use this,
    // and so does creation.cpp; a case in test_tavern_render.cpp pins it.
    const std::size_t generous = keep >= 3 ? keep - 3 : 0;
    std::string cut;
    if (space != std::string::npos && space > 0 && space != firstSpace &&
        space >= generous) {
        cut = label.substr(0, space);
    } else {
        cut = label.substr(0, keep);
    }
    // Trailing spaces would put the mark out in the open.
    while (!cut.empty() && cut.back() == ' ') {
        cut.pop_back();
    }
    cut += '.';
    return cut;
}

std::vector<TopicRow> topicRowsFor(const std::vector<std::string>& topics, int page, int cursor,
                                   int capacity, bool showDigits) {
    const int total = static_cast<int>(topics.size());
    const int pages = topicPageCount(topics.size());
    const int shown = std::clamp(page, 0, pages - 1);
    const int first = shown * kTopicPageSize;
    const int last = std::min(total, first + kTopicPageSize);

    // NINE AND THE STICKS: no digit column with a pad in hand -- the pad
    // walks the list and confirms; a printed `6` beside a topic is a key it
    // does not have. The MORE row keeps its place and loses its `0`.
    const auto keycap = [showDigits](int digit) {
        return showDigits ? std::to_string(digit) + " " : std::string();
    };
    const std::string more =
        keycap(0) + "MORE (" + std::to_string(shown + 1) + "/" + std::to_string(pages) + ")";
    std::vector<TopicRow> rows;
    rows.reserve(static_cast<std::size_t>(kTopicPageSize + 1));
    for (int i = first; i < last; ++i) {
        rows.push_back(TopicRow{keycap(i - first + 1) + topics[static_cast<std::size_t>(i)],
                                i == cursor});
    }
    if (pages > 1) {
        rows.push_back(TopicRow{more, false});
    }
    // A band too short to print the whole page would otherwise drop rows in
    // silence, which is the exact failure the paging replaced. If it ever
    // happens the MORE row survives, so the list still says out loud that
    // there is more of it.
    if (capacity >= 1 && static_cast<int>(rows.size()) > capacity) {
        rows.resize(static_cast<std::size_t>(capacity));
        rows.back().label = more;
        rows.back().picked = false;
    }
    return rows;
}

// WHAT THE TOPIC LIST WILL ACTUALLY DRAW, worked out with no framebuffer in
// sight. See the header on the declaration for why it is public.
namespace {

/// Air between one KEY VERB pair and the next on the foot.
constexpr int kFootGapCells = 4;

/// THE FOOT, laid out the way the casebook's nav strip reads: the key in
/// key ink, the verb beside it, air, the next pair. A grid put every key in
/// a column as wide as the widest one (BACKSPACE), which left A-Z ten cells
/// from TYPE and read as two separate words; pairs keep their own width.
/// Rows break between pairs, never inside one. Indexes into `keys`, by row.
[[nodiscard]] std::vector<std::vector<std::size_t>> footLinesFor(
    const std::vector<PanelOption>& keys, int cells) {
    std::vector<std::vector<std::size_t>> rows;
    int used = 0;
    for (std::size_t i = 0; i < keys.size(); ++i) {
        const int wide = cellsOf(keys[i].key) + 1 + cellsOf(keys[i].label);
        if (rows.empty() || (used > 0 && used + kFootGapCells + wide > cells)) {
            rows.emplace_back();
            used = 0;
        }
        used += (used > 0 ? kFootGapCells : 0) + wide;
        rows.back().push_back(i);
    }
    return rows;
}

/// How many rows the key-cap foot takes in a band `cells` wide: one, or two
/// when one will not hold it. Zero when there is no foot.
[[nodiscard]] int footRowsFor(const DialogueViewState& state, const PanelMetric& metric,
                              int cells) {
    (void)metric;
    if (state.footKeys.empty()) {
        return 0;
    }
    const int rows = static_cast<int>(footLinesFor(state.footKeys, std::max(1, cells - 2)).size());
    return std::clamp(rows, 1, 2);
}

/// PHASE 15+ (LANE T). Whether the bottom band is the topic list (and so
/// carries the service row and the key foot) rather than the haggle, the
/// bench or a letter.
[[nodiscard]] bool topicMode(const DialogueViewState& state) noexcept {
    return !state.haggling && !state.forging && !state.letter;
}

/// The service row's height: one row when this person offers anything.
[[nodiscard]] int serviceRowsFor(const DialogueViewState& state) noexcept {
    return topicMode(state) && !state.services.empty() ? 1 : 0;
}

/// THE BOTTOM BAND'S VERTICAL PLAN, ONE COPY: the list, a row of air, the
/// service buttons, the key foot. drawDialogue, the topic hit-test and the
/// service hit-test all take their rows from here, so what is clicked is what
/// was drawn. With no services this is, number for number, the arithmetic the
/// band always ran.
struct BandPlan {
    int bandRows = 0;
    int footRows = 0;
    int footGap = 0;
    int serviceRows = 0;
};

[[nodiscard]] BandPlan bandPlanFor(const DialogueViewState& state, const PanelMetric& metric,
                                   const BandGeometry& geometry, int planRows) {
    BandPlan out;
    out.bandRows = geometry.rows;
    if (!topicMode(state)) {
        return out;
    }
    out.footRows = footRowsFor(state, metric, geometry.cells);
    out.serviceRows = serviceRowsFor(state);
    const int under = out.footRows + out.serviceRows;
    out.footGap = under > 0 && planRows + under + 3 <= geometry.rows ? 1 : 0;
    out.bandRows = std::clamp(planRows + out.footGap + under + 2, 3, geometry.rows);
    return out;
}

/// Each service button's first cell and width on the service row, `cells`
/// wide: the services from the left, two cells apart, GOODBYE from the right.
/// A button that would run into the next is dropped, never overlapped.
struct ServiceCell {
    int cell = -1;
    int width = 0;
};
[[nodiscard]] int serviceButtonCells(const DialogueService& service) noexcept {
    return (service.key.empty() ? 0 : cellsOf(service.key) + 1) + cellsOf(service.label) + 2;
}
[[nodiscard]] std::vector<ServiceCell> serviceCellsFor(const DialogueViewState& state, int cells) {
    std::vector<ServiceCell> out(state.services.size());
    int right = cells;
    for (std::size_t i = state.services.size(); i-- > 0;) {
        if (!state.services[i].goodbye) {
            continue;
        }
        const int wide = serviceButtonCells(state.services[i]);
        if (right - wide >= 0) {
            right -= wide;
            out[i] = ServiceCell{right, wide};
            right -= 2;
        }
    }
    int at = 0;
    for (std::size_t i = 0; i < state.services.size(); ++i) {
        if (state.services[i].goodbye) {
            continue;
        }
        const int wide = serviceButtonCells(state.services[i]);
        if (at + wide > right) {
            break;
        }
        out[i] = ServiceCell{at, wide};
        at += wide + 2;
    }
    return out;
}

}  // namespace

TopicLayout dialogueTopicLayout(const DialogueViewState& state, int width, int height) {
    TopicLayout layout;
    const PanelMetric metric = panelMetric(width, height);
    const BandGeometry geometry = bandGeometryFor(metric, width, height);
    if (!geometry.usable) {
        return layout;
    }
    const int listCells = geometry.cells - 2;
    const int listRowsAvail = geometry.rows - 2 - footRowsFor(state, metric, geometry.cells) -
                              serviceRowsFor(state);
    OptionListStyle style = topicListStyle();
    const Rgb accent = state.attitude.empty() ? kTopicPicked : attitudeInk(state.attitude);

    // PLANNED AGAINST THE WHOLE PAGE FIRST, then drawn against that one plan,
    // which is what panel.hpp's own header asks for: planning per drawn subset
    // makes the column count and the value column jump every time a row
    // appears or goes, and "nothing jumps as the cursor moves" is the rule
    // this vocabulary exists to keep.
    const int pages = topicPageCount(state.topics.size());
    const int shown = std::clamp(state.page, 0, pages - 1);
    const int firstTopic = shown * kTopicPageSize;
    const int realRows =
        std::min(static_cast<int>(state.topics.size()), firstTopic + kTopicPageSize) - firstTopic;

    bool hasNewOnPage = false;
    const auto makeOption = [&](std::size_t rowIdx, const TopicRow& topicRow) {
        PanelOption opt = topicOption(topicRow.label, accent);
        if (static_cast<int>(rowIdx) < realRows) {
            const std::size_t topicIdx =
                static_cast<std::size_t>(firstTopic + static_cast<int>(rowIdx));
            if (topicIdx < state.topicIsNew.size() && state.topicIsNew[topicIdx]) {
                opt.value = "NEW";
                opt.valueInk = InkRole::Dim;
                hasNewOnPage = true;
            }
            if (std::find(state.dimRows.begin(), state.dimRows.end(),
                          static_cast<int>(topicIdx)) != state.dimRows.end()) {
                opt.selectable = false;
            }
            // ASKED: the dim ink, but the row the cursor is on still fills --
            // the list paints `selectable == false` dim and never fills it, so
            // an asked row is unselectable everywhere EXCEPT under the cursor.
            if (static_cast<int>(topicIdx) != state.cursor &&
                std::find(state.askedRows.begin(), state.askedRows.end(),
                          static_cast<int>(topicIdx)) != state.askedRows.end()) {
                opt.selectable = false;
            }
        }
        return opt;
    };

    std::vector<TopicRow> printed =
        topicRowsFor(state.topics, state.page, state.cursor, kTopicPageSize + 1, state.showDigits);
    for (std::size_t i = 0; i < printed.size(); ++i) {
        layout.options.push_back(makeOption(i, printed[i]));
    }
    style.alignValues = hasNewOnPage;
    const PanelRect probe{0, 0, metric.widthOf(listCells), metric.heightOf(listRowsAvail)};
    layout.plan = planOptionList(layout.options, probe, metric, style);
    // ---- the narrow-window fallback, and the order of its two losses ---
    //
    // At 640x360 and above the page fits at full width and neither of
    // these runs. Below that -- 320x180 is a smoke size, not a play size,
    // and the bottom band gets FIVE rows there because it may not begin
    // above the exclusion rectangle -- the whole page does not fit, and
    // something has to give. It gives in this order, which is a judgement
    // and worth stating:
    //
    //   1. LABEL WIDTH FIRST. Enough columns for every row of the page,
    //      with the labels cut by clipLabel -- which cuts on a word
    //      boundary and MARKS the cut, so the row says it was shortened
    //      instead of pretending it ended there -- and the picked row
    //      spelled out in full on the rule above (see below). A page whose
    //      labels are abbreviated is legible. A page missing three of its
    //      topics is not, and a `0 MORE` that turns to a page that does not
    //      exist is worse than either.
    //   2. ROWS ONLY IF THAT IS STILL NOT ENOUGH, back through
    //      topicRowsFor, which forces its last surviving row to be the
    //      MORE row rather than dropping topics in silence.
    //
    // LAYOUT PASS (P15+), TEXT SIZE: AND NOW ONLY ON THE SMOKE SIZES. A cut
    // label is still a cut label; where a page is merely crowded (the large
    // letters at 720p) it turns over instead -- the MORE row -- and every
    // topic it shows is whole. The cut stays for windows under 640x360, where
    // a page of one row would be no page at all.
    const int fits = layout.plan.columns * layout.plan.rows;
    const bool smokeSize = width < 640 || height < 360;
    if (smokeSize && fits < static_cast<int>(printed.size()) && listRowsAvail > 0) {
        const int need =
            std::min(style.maxColumns,
                     (static_cast<int>(printed.size()) + listRowsAvail - 1) / listRowsAvail);
        const int share = (listCells - (need - 1) * style.gutterCells) / std::max(1, need);
        const int room = share - layout.plan.keyCells;
        if (need > layout.plan.columns && room >= 4) {
            for (PanelOption& option : layout.options) {
                option.label = clipLabel(option.label, static_cast<std::size_t>(room));
            }
            const PanelRect narrowed{0, 0, metric.widthOf(listCells),
                                     metric.heightOf(listRowsAvail)};
            layout.plan = planOptionList(layout.options, narrowed, metric, style);
        }
    }
    const int capacity = layout.plan.columns * layout.plan.rows;
    if (capacity >= 1 && capacity < static_cast<int>(printed.size())) {
        if (TextProbe* probe = textProbe(); probe != nullptr) {
            // LAYOUT PASS (P15+): the audit -- these topics are off the page
            // and MORE does not reach them.
            probe->droppedRows += static_cast<int>(printed.size()) - capacity;
        }
        printed = topicRowsFor(state.topics, state.page, state.cursor, capacity, state.showDigits);
        layout.options.clear();
        for (std::size_t i = 0; i < printed.size(); ++i) {
            PanelOption option = makeOption(i, printed[i]);
            if (layout.plan.labelCells > 0 && cellsOf(option.label) > layout.plan.labelCells) {
                option.label =
                    clipLabel(option.label, static_cast<std::size_t>(layout.plan.labelCells));
            }
            layout.options.push_back(std::move(option));
        }
    }
    if (state.keywordCursor < 0) {
        for (std::size_t i = 0; i < printed.size(); ++i) {
            if (printed[i].picked) {
                layout.selected = static_cast<int>(i);
            }
        }
    }
    // THE ONE CASE THE RESTATEMENT IS STILL FOR. Whenever the row on screen
    // is not the whole label -- which at 640x360 and above is never -- the
    // picked row is spelled out in full on the rule, which is the
    // reference's "the selection is named in prose underneath", and the
    // instruction gives way to it: a row nobody can read whole outranks a
    // header saying what the panel is for.
    if (layout.selected >= 0) {
        const std::string full = dialogueDetailLine(state);
        const std::string& shown =
            layout.options[static_cast<std::size_t>(layout.selected)].label;
        if (!full.empty() && shown != full) {
            layout.abbreviated = true;
        }
    }
    return layout;
}

TopicListGeometry dialogueTopicListGeometry(const DialogueViewState& state, int width,
                                            int height) {
    TopicListGeometry out;
    if (!state.open || state.haggling || state.forging || state.letter) {
        // The haggle, the workbench and an open letter put something other
        // than the topic list in the band. A pointer there gets "modal".
        return out;
    }
    const PanelMetric metric = panelMetric(width, height);
    out.metric = metric;
    const BandGeometry geometry = bandGeometryFor(metric, width, height);
    if (!geometry.usable) {
        return out;
    }
    const TopicLayout layout = dialogueTopicLayout(state, width, height);
    if (layout.options.empty() || layout.plan.rows <= 0 || layout.plan.columns <= 0) {
        return out;
    }
    // THE BAND'S OWN SEAT, the identical arithmetic drawDialogue runs at
    // fade == 1: as deep as the page it holds plus its border, hugging the
    // bottom edge, its interior one cell in and one row down -- PanelFrame's
    // own border spend. Kept as ONE copy by being the SAME numbers in the
    // same order; a case in test_tavern_render pins the two against each
    // other so they cannot drift apart silently.
    const int bandRows = bandPlanFor(state, metric, geometry, layout.plan.rows).bandRows;
    const int bandTop = height - metric.heightOf(bandRows);
    const int listRows = std::min(layout.plan.rows, std::max(0, bandRows - 2));
    out.list = PanelRect{metric.cellW(), bandTop + metric.cellH(),
                         metric.widthOf(std::max(0, geometry.cells - 2)),
                         metric.heightOf(listRows)};
    out.plan = layout.plan;
    out.count = static_cast<int>(layout.options.size());
    out.usable = out.count > 0 && !out.list.empty();
    return out;
}

DialogueTopicHit dialogueTopicAtPixel(const DialogueViewState& state, int width, int height,
                                      int px, int py) {
    DialogueTopicHit hit;
    const TopicListGeometry geo = dialogueTopicListGeometry(state, width, height);
    if (!geo.usable) {
        return hit;
    }
    const int at = optionListAt(geo.list, geo.metric, geo.plan, geo.count, px, py);
    if (at < 0) {
        return hit;
    }
    hit.row = at;
    // WHICH ROW IS THE MORE ROW, off topicRowsFor's own arithmetic: a
    // paginating list always prints it last, and a band too short for its
    // page forces its last surviving row into one (see topicRowsFor) -- so
    // the last drawn row is MORE exactly when the list paginates or the page
    // was cut.
    const int total = static_cast<int>(state.topics.size());
    const int pages = topicPageCount(state.topics.size());
    const int shown = std::clamp(state.page, 0, pages - 1);
    const int first = shown * kTopicPageSize;
    const int realRows = std::min(total, first + kTopicPageSize) - first;
    const int printed = realRows + (pages > 1 ? 1 : 0);
    const bool lastIsMore = pages > 1 || geo.count < printed;
    if (lastIsMore && at == geo.count - 1) {
        hit.more = true;
        return hit;
    }
    hit.index = first + at;
    hit.slot = at;
    return hit;
}

// ---------------------------------------------------------------------------
// THE SURFACE
// ---------------------------------------------------------------------------
//
// REBUILT ON THE SHARED TERMINAL VOCABULARY (panel.hpp), and the reason is a
// defect report. The last UI pass converted creation, the map and the casebook
// and never touched this file -- which is where the game is actually played --
// so the busiest surface in the build was still drawing flat bands with no
// border motif, no header, a `>` arrow the spec forbids by name, and topic
// labels cut to an eighteen-glyph column that printed "4 PICK THEIR POCK.".
//
// What changed, in the spec's own terms:
//
//   * BOTH BANDS ARE PanelFrames. `+~-~-` rules with `◆` junctions, vertical
//     edges alternating `|`/`!` per row. The register, not a filled rectangle.
//   * THE TOP BAND CARRIES THE HEADER, in the actor sheet's `subject > status`
//     shape: the speaker's name knocked out of an inverted fill IN THEIR OWN
//     ATTITUDE COLOUR, then `>`, then the standing. The epithet is the
//     right-aligned readout beside it.
//   * SELECTION IS AN INVERTED FILL in that same accent. The arrow is gone.
//   * THE TOPIC LIST PICKS ITS COLUMN COUNT FROM ITS OWN LONGEST LABEL,
//     through planOptionList, instead of being authored at three columns of
//     eighteen glyphs. Nothing is cut, at any of the five capture sizes.
//   * The bottom band's header RIDES the rule it was going to draw anyway.
//
// NOT MASTER/DETAIL, AND THAT IS A DECISION RATHER THAN AN OMISSION. The split
// is right for the casebook and the quiz because their entries have a body to
// show -- a lead has a place, a finding and a verb; an answer has a
// consequence. sim::Topic has a label and nothing else (dialogue.hpp: kind,
// label, barkKey, payload, arg), so a detail pane over a topic could only
// restate the label bigger or invent a preview the simulation does not have.
// And the room is not there either: the bottom band may not begin above the
// exclusion rectangle, which caps it at eleven rows at 640x360 and five at
// 320x180 -- a detail pane half that width and four rows deep holds less than
// the top band already gives the speaker's own words.
//
// The surface IS master/detail at the frame's own scale, which is the shape
// UI-REFERENCE-TERMINAL.md's gameplay frame actually describes: "the question
// is asked where the narration lives; the answer is given where the verbs
// live". The top band is the detail pane -- who this is, what they think of
// you, what they just said, and the highlighted row named in full on the rule
// between them. The bottom band is the master list. Between them sits the
// person's face, which is the entire reason this game is first person.
//
// THE HUD RULE STILL BINDS. Both bands are sized from what they draw and
// clamped to the exclusion rectangle; the centre of the screen is untouched at
// every resolution, which test_render.cpp and test_tavern_render.cpp both
// prove with the longest name, the longest line and a full topic list at once.
void drawDialogue(Framebuffer& target, const DialogueViewState& state) {
    if (!state.open) {
        return;
    }
    // TASK #83 / INNOVATION SPRINT ITEM #1. `fade` drives every alpha AND the
    // two slide offsets, so the panel eases in from the edges rather than
    // popping. 1 is "fully open and not animating", which is what every
    // hand-built state already meant -- a caller that never heard of this gets
    // topOffset == bottomOffset == 0 and the settled layout.
    const float fade = std::clamp(state.openAmount, 0.0F, 1.0F);
    if (fade <= 0.0F) {
        return;
    }
    const PanelMetric metric = panelMetric(target.width(), target.height());
    const CentreRect centre = hudCentreRect(target.width(), target.height());
    const Rgb accent = state.attitude.empty() ? kTopicPicked : attitudeInk(state.attitude);
    // Inline keywords use the speaker's attitude accent when coloured
    // (HOSTILE/COLD/WARM/FRIEND/KIN), and fall back to the page's warm gold
    // accent (kTopicPicked) when attitude is empty or NEUTRAL, because
    // neutral grey sits too close to kSpeechInk for unhighlighted keywords to
    // read clearly against prose.
    const Rgb keywordAccent =
        (state.attitude.empty() || state.attitude == "NEUTRAL") ? kTopicPicked : accent;

    // =====================================================================
    // the top band -- who, what they think of you, and what they just said
    // =====================================================================
    //
    // WRAPPED CLEAR OF THE TOP-RIGHT CORNER, which is the clock's and the
    // purse's and stays theirs: a spoken line running under a two-digit hour
    // is unreadable and looks like a bug. ASKED, NOT GUESSED -- the HUD knows
    // how wide its own stack is.
    const int reservedRight =
        state.cornerClear ? 0 : hudTopRightReserve(target.width(), target.height());
    const int topCells = std::max(4, metric.cellsIn(target.width() - reservedRight));
    const int topTextCells = std::max(1, topCells - 2);
    const int topRowsAvail = metric.rowsIn(centre.y0);
    const int topContentAvail = topRowsAvail - 2;
    if (topContentAvail >= 1) {
        const int alertRows = state.alert.empty() ? 0 : 1;
        const int caseRefRows = state.caseRef.empty() ? 0 : 1;
        // The interior rule under the header costs a row, so it is spent only
        // where there are rows to spend. At 320x180 the whole band is three
        // content rows and the header plus two lines of speech is the better
        // use of them.
        int ruleRows = topContentAvail >= 4 ? 1 : 0;
        const int maxSpeechRows =
            std::max(0, topContentAvail - 1 - ruleRows - alertRows - caseRefRows);
        const bool useHistory = !state.replyHistory.empty();
        std::vector<std::string> speech;
        std::vector<WrappedDialogueLine> historyLines;
        int histStart = 0;
        int histEnd = 0;
        bool hasHistoryAbove = false;
        bool hasHistoryBelow = false;
        int shownSpeechRows = 0;

        if (useHistory) {
            historyLines =
                wrapDialogueHistory(state.replyHistory, static_cast<std::size_t>(topTextCells));
            // LAYOUT PASS (P15+): when the history scrolls and its arrows sit
            // on a speech row (no rule above it), the lines leave the arrows
            // their cells instead of running under them.
            if (ruleRows == 0 && static_cast<int>(historyLines.size()) > maxSpeechRows &&
                topTextCells > 6) {
                historyLines = wrapDialogueHistory(state.replyHistory,
                                                   static_cast<std::size_t>(topTextCells - 4));
            }
            const int total = static_cast<int>(historyLines.size());
            const int maxScroll = std::max(0, total - maxSpeechRows);
            const int scroll = std::clamp(state.replyScroll, 0, maxScroll);
            const int newestEntry = static_cast<int>(state.replyHistory.size()) - 1;
            int head = total;
            for (int i = 0; i < total; ++i) {
                const WrappedDialogueLine& line = historyLines[static_cast<std::size_t>(i)];
                if (!line.blank && line.entryIndex == newestEntry) {
                    head = i;
                    break;
                }
            }
            if (state.replyAnchorTop) {
                histStart = scroll;
                histEnd = std::min(total, histStart + maxSpeechRows);
            } else if (state.replyHeadPin && total - head > maxSpeechRows) {
                histStart = head;
                histEnd = std::min(total, head + maxSpeechRows);
            } else {
                histEnd = total - scroll;
                histStart = std::max(0, histEnd - maxSpeechRows);
            }
            hasHistoryAbove = histStart > 0;
            hasHistoryBelow = histEnd < total;
            // ROUND 5 (the director): the layout audit's band check -- at
            // rest (no scroll) the newest reply's first line is on the band.
            // Session::replyHeadScroll seats a tall reply at its head; a band
            // showing only its tail at rest has dropped what it said first.
            if (TextProbe* probe = textProbe(); probe != nullptr && !state.replyAnchorTop &&
                                                (state.replyHeadPin || state.replyScroll == 0) &&
                                                head < histStart) {
                if (probe->bandHeadDrops++ == 0) {
                    probe->firstBandHeadDrop =
                        "talk band shows \"" +
                        historyLines[static_cast<std::size_t>(histStart)].text + "\", not \"" +
                        historyLines[static_cast<std::size_t>(head)].text + "\"";
                }
            }
            shownSpeechRows = histEnd - histStart;
        } else {
            speech = wrapText(state.line, static_cast<std::size_t>(topTextCells));
            // PHASE 15+ (LANE T): too long for the rows above the centre, the
            // rule under the header goes first and its row goes to the speech.
            // The band never crosses into the centre (TASK #66). A live
            // conversation never lands here -- its lines are replyHistory,
            // which scrolls -- so this is the hand-built state's last resort.
            int speechRowsAvail = maxSpeechRows;
            if (static_cast<int>(speech.size()) > maxSpeechRows && ruleRows > 0) {
                ruleRows = 0;
                speechRowsAvail = maxSpeechRows + 1;
            }
            if (static_cast<int>(speech.size()) > speechRowsAvail) {
                speech.resize(static_cast<std::size_t>(speechRowsAvail));
            }
            shownSpeechRows = static_cast<int>(speech.size());
        }
        if (shownSpeechRows == 0 && alertRows == 0 && caseRefRows == 0) {
            ruleRows = 0;
        }
        const int contentRows =
            1 + ruleRows + shownSpeechRows + alertRows + caseRefRows;
        const int topHeight = metric.heightOf(contentRows + 2);
        // The band hugs the top edge, so it slides in from off the top as
        // `fade` rises. At fade == 1 this is exactly 0 -- the settled layout.
        // Every capacity number above stays in unshifted coordinates; only the
        // bounds handed to the frame carry the offset, and everything inside
        // is drawn relative to the frame, so a row that fits at rest still
        // fits mid-transition.
        const int topOffset = -static_cast<int>(static_cast<float>(topHeight) * (1.0F - fade));
        const PanelRect bounds{0, topOffset, metric.widthOf(topCells), topHeight};
        PanelFrame frame(target, bounds, metric, bandStyle(fade, false));
        if (ruleRows > 0) {
            frame.addRule(1);
        }
        frame.draw();
        const PanelRect body = frame.interior();

        // ---- the header: subject then status -----------------------------
        //
        // UI-REFERENCE-TERMINAL.md, off the actor sheet: "The header is
        // subject then status -- `Jeff > Idle`, the state in its own colour."
        // The name is knocked out of an inverted fill in that same colour,
        // which is this vocabulary's one way of emphasising a title: two glyph
        // sizes on one surface means two cell grids, and two cell grids is how
        // a column stops lining up with the rule above it.
        {
            const int nameCells = std::min(cellsOf(state.speaker) + 2, topTextCells);
            if (!state.speaker.empty() && nameCells > 0) {
                drawInvertedFill(target, body, metric, 0, 0, nameCells, accent, 0.95F * fade);
                drawCellTextKnockout(target, body, metric, 1, 0, state.speaker,
                                     panelInk().knockout, fade);
            }
            int cell = std::max(0, nameCells) + 1;
            if (!state.attitude.empty() && cell + 2 < topTextCells) {
                cell += drawCellText(target, body, metric, cell, 0, "> ", panelInk().dim, fade);
                cell += drawCellText(target, body, metric, cell, 0, state.attitude, accent,
                                     0.98F * fade);
                // PHASE 15+ (LANE T): the ATTITUDE meter, off the ledger.
                if (state.attitudeScore >= 0 && cell + 2 + kAttitudeMeterCells < topTextCells) {
                    cell += 2 + drawAttitudeMeter(target, body, metric, cell + 2, 0,
                                                  state.attitudeScore, accent, fade);
                }
            }
            // The epithet is the right-aligned readout -- and on every page
            // this widget is reused for (the pause menu, the controls page,
            // the grimoire, the casebook) it is the instruction line, which is
            // exactly where the reference puts a persistent readout. Clipped
            // to what is left rather than allowed to run back into the name.
            if (!state.epithet.empty()) {
                const int room = topTextCells - cell - 2;
                if (room > 0) {
                    const std::string cut =
                        clipToWidth(state.epithet, metric.widthOf(room), metric.scale);
                    drawCellTextRight(target, body, metric, 1, 0, cut, kEpithetInk, 0.82F * fade);
                }
            }
        }

        // ---- scroll indicator on the pane's top-right --------------------
        if (useHistory && (hasHistoryAbove || hasHistoryBelow)) {
            std::string mark;
            if (hasHistoryAbove) {
                mark.push_back('\x02');  // arrowhead up
            }
            if (hasHistoryBelow) {
                if (!mark.empty()) {
                    mark.push_back(' ');
                }
                mark.push_back('\x03');  // arrowhead down
            }
            const int markCells = cellsOf(mark);
            if (ruleRows > 0 && markCells + 2 <= topTextCells) {
                const int boxCells = markCells + 2;
                const int boxX = body.x + metric.widthOf(topTextCells - boxCells);
                const int boxY = body.y + metric.heightOf(1);
                target.fillRect(boxX, boxY, metric.widthOf(boxCells), metric.cellH(), kPanel,
                                0.95F * fade);
                probeGround(boxX, boxY, boxX + metric.widthOf(boxCells), boxY + metric.cellH());
                drawCellTextRight(target, body, metric, 1, 1, mark, panelInk().dim,
                                  0.92F * fade);
            } else if (shownSpeechRows > 0 && markCells <= topTextCells) {
                drawCellTextRight(target, body, metric, 0, 1 + ruleRows, mark, panelInk().dim,
                                  0.92F * fade);
            }
        }

        // ---- what they said ----------------------------------------------
        //
        // speechRevealChars < 0 means "draw all of it", which is what every
        // hand-built state gets. Session narrows the budget for a short window
        // after a line changes, and the cut always lands on a word: a frame
        // caught mid-reveal must read as "still arriving" and not as the
        // truncation bug this codebase has shipped and fixed more than once.
        const int firstSpeechRow = 1 + ruleRows;
        if (useHistory) {
            const int newestEntry = static_cast<int>(state.replyHistory.size()) - 1;
            std::size_t newestBudget = state.speechRevealChars < 0
                                           ? std::numeric_limits<std::size_t>::max()
                                           : static_cast<std::size_t>(state.speechRevealChars);
            // Account for any lines of the newest entry that scrolled above
            // histStart so the typewriter budget matches character offsets.
            for (int i = 0; i < histStart; ++i) {
                if (!historyLines[static_cast<std::size_t>(i)].blank &&
                    historyLines[static_cast<std::size_t>(i)].entryIndex == newestEntry) {
                    const std::size_t len = historyLines[static_cast<std::size_t>(i)].text.size();
                    newestBudget = newestBudget > len ? newestBudget - len : 0;
                }
            }
            for (int i = histStart; i < histEnd; ++i) {
                const WrappedDialogueLine& line = historyLines[static_cast<std::size_t>(i)];
                const int row = firstSpeechRow + (i - histStart);
                if (line.blank) {
                    continue;
                }
                const bool isNewest = line.entryIndex == newestEntry;
                std::size_t revealedLen = line.text.size();
                if (isNewest && state.speechRevealChars >= 0) {
                    // PHASE 15+ (LANES T and H, who both fixed it): THE REVEAL
                    // BRIGHTENS, IT NEVER
                    // CUTS. What hasn't arrived yet is already on the row in
                    // a faint ink, so a frame caught mid-reveal shows the
                    // whole sentence and never "MIND THE GULL MESS ON...".
                    if (newestBudget == 0) {
                        drawCellText(target, body, metric, 0, row, line.text, kSpeechInk,
                                     kRevealPendingAlpha * fade);
                        continue;
                    }
                    if (line.text.size() <= newestBudget) {
                        newestBudget -= line.text.size();
                    } else {
                        const std::size_t cut = newestBudget;
                        const std::size_t space = line.text.rfind(' ', cut - 1);
                        const std::size_t shownLen =
                            (space != std::string::npos && space > 0) ? space : cut;
                        revealedLen = shownLen;
                        drawCellText(target, body, metric, 0, row, line.text.substr(0, shownLen),
                                     kSpeechInk, 0.96F * fade);
                        drawCellText(target, body, metric, static_cast<int>(shownLen), row,
                                     line.text.substr(shownLen), kSpeechInk,
                                     kRevealPendingAlpha * fade);
                        newestBudget = 0;
                        goto draw_keywords_for_row;
                    }
                }
                drawCellText(target, body, metric, 0, row, line.text, kSpeechInk, 0.96F * fade);
            draw_keywords_for_row:
                for (const WrappedKeywordRun& run : line.keywords) {
                    if (run.colStart >= revealedLen) {
                        continue;
                    }
                    const std::size_t drawLen =
                        std::min(run.colLength, revealedLen - run.colStart);
                    if (drawLen == 0) {
                        continue;
                    }
                    const std::string spanText = line.text.substr(run.colStart, drawLen);
                    const bool focused = isNewest && state.keywordCursor >= 0 &&
                                         run.keywordIndex == state.keywordCursor;
                    if (focused) {
                        drawInvertedFill(target, body, metric, static_cast<int>(run.colStart), row,
                                         static_cast<int>(drawLen), keywordAccent, 0.95F * fade);
                        drawCellTextKnockout(target, body, metric, static_cast<int>(run.colStart),
                                             row, spanText, panelInk().knockout, fade);
                    } else {
                        drawCellText(target, body, metric, static_cast<int>(run.colStart), row,
                                     spanText, keywordAccent, 0.98F * fade);
                    }
                }
            }
        } else {
            std::size_t speechBudget = state.speechRevealChars < 0
                                           ? std::numeric_limits<std::size_t>::max()
                                           : static_cast<std::size_t>(state.speechRevealChars);
            for (std::size_t i = 0; i < speech.size(); ++i) {
                const std::string& fullLine = speech[i];
                const int row = firstSpeechRow + static_cast<int>(i);
                if (speechBudget == 0) {
                    // Not arrived yet: on the row already, faint (LANE T).
                    drawCellText(target, body, metric, 0, row, fullLine, kSpeechInk,
                                 kRevealPendingAlpha * fade);
                } else if (fullLine.size() <= speechBudget) {
                    drawCellText(target, body, metric, 0, row, fullLine, kSpeechInk, 0.96F * fade);
                    speechBudget -= fullLine.size();
                } else {
                    const std::size_t cut = speechBudget;
                    const std::size_t space = fullLine.rfind(' ', cut - 1);
                    const std::size_t shownLen =
                        (space != std::string::npos && space > 0) ? space : cut;
                    drawCellText(target, body, metric, 0, row, fullLine.substr(0, shownLen),
                                 kSpeechInk, 0.96F * fade);
                    drawCellText(target, body, metric, static_cast<int>(shownLen), row,
                                 fullLine.substr(shownLen), kSpeechInk,
                                 kRevealPendingAlpha * fade);
                    speechBudget = 0;
                }
            }
        }
        int row = firstSpeechRow + shownSpeechRows;
        if (alertRows > 0) {
            // The bouncer's own colour, so it reads as somebody shouting
            // across the room rather than as another thing the person in front
            // of you said. It lives HERE and not on the HUD because the HUD
            // drew it straight through the topic grid -- see
            // DialogueViewState::alert's own header, and the frame that
            // shipped as proof of a fix while showing the collision.
            drawCellText(target, body, metric, 0, row, state.alert, kAlertInk, 0.96F * fade);
            ++row;
        }
        if (caseRefRows > 0) {
            drawCellText(target, body, metric, 0, row, state.caseRef, kCaseRefInk, 0.88F * fade);
        }
    }

    // =====================================================================
    // the side column -- a page too long for the top band
    // =====================================================================
    //
    // DOWN THE LEFT GUTTER, beside the centre and never in it: an open
    // journal entry is a page you read, five or six asks deep, and two rows
    // of the top band cut a corpse off mid-sentence. The column slides in
    // from the left edge the way the bands slide in from theirs.
    if (!state.sideColumn.empty()) {
        const SideColumnGeometry side = dialogueSideColumn(target.width(), target.height());
        if (side.usable) {
            const std::vector<WrappedDialogueLine> lines =
                wrapDialogueHistory(state.sideColumn, static_cast<std::size_t>(side.textCells));
            const std::vector<int> starts = sideColumnPageStarts(lines, side.textRows);
            const int pages = static_cast<int>(starts.size());
            const int page = std::clamp(state.sidePage, 0, pages - 1);
            const int first = starts[static_cast<std::size_t>(page)];
            const int last = page + 1 < pages ? starts[static_cast<std::size_t>(page + 1)]
                                              : static_cast<int>(lines.size());
            const int leftOffset =
                -static_cast<int>(static_cast<float>(side.bounds.w) * (1.0F - fade));
            const PanelRect bounds{side.bounds.x + leftOffset, side.bounds.y, side.bounds.w,
                                   side.bounds.h};
            PanelFrame column(target, bounds, metric, bandStyle(fade, false));
            column.draw();
            const PanelRect body = column.interior();
            for (int i = first; i < last && i - first < side.textRows; ++i) {
                const WrappedDialogueLine& line = lines[static_cast<std::size_t>(i)];
                if (line.blank) {
                    continue;
                }
                const int row = i - first;
                drawCellText(target, body, metric, 0, row, line.text, kSpeechInk, 0.96F * fade);
                for (const WrappedKeywordRun& run : line.keywords) {
                    if (run.colStart >= line.text.size()) {
                        continue;
                    }
                    const std::size_t len = std::min(run.colLength, line.text.size() - run.colStart);
                    drawCellText(target, body, metric, static_cast<int>(run.colStart), row,
                                 line.text.substr(run.colStart, len), keywordAccent,
                                 0.98F * fade);
                }
            }
            if (pages > 1) {
                std::string mark;
                if (page > 0) {
                    mark.push_back('\x02');  // arrowhead up
                    mark.push_back(' ');
                }
                mark += std::to_string(page + 1) + "/" + std::to_string(pages);
                if (page + 1 < pages) {
                    mark.push_back(' ');
                    mark.push_back('\x03');  // arrowhead down
                }
                drawCellTextRight(target, body, metric, 0, side.textRows, mark, panelInk().dim,
                                  0.92F * fade);
            }
        }
    }

    // =====================================================================
    // the bottom band -- what you can say
    // =====================================================================
    //
    // IT MAY NOT BEGIN ABOVE THE EXCLUSION RECTANGLE. That is the whole
    // constraint on this surface and it is not negotiable (COMBAT-FEEL-
    // REFERENCE section 3): the Java build's first-person view ate the right
    // half of the screen with an inspector sheet and this is the element most
    // likely to do it again.
    const BandGeometry geometry = bandGeometryFor(metric, target.width(), target.height());
    if (!geometry.usable) {
        return;
    }

    const int bandCells = geometry.cells;

    BandHeader header;
    std::vector<PanelOption> options;
    OptionListStyle style = topicListStyle();

    if (state.haggling) {
        header.subject = "HAGGLING OVER " + state.goods;
        header.readout = "THEY ASK " + std::to_string(state.asking) + " C";
    } else if (state.forging) {
        header.subject = "COMPOSING";
        header.readout = "REACH " + std::to_string(state.forgeCeiling);
    } else if (state.letter) {
        header.subject = "A LETTER";
    } else {
        // AN INSTRUCTION HEADER, NAMING THE TASK AND ITS SUBJECT -- the
        // reference's own "Select a tile of the Pearl Lands to preach the word
        // of Xaleon to", which is what a header does on a panel that is a task
        // rather than a place.
        //
        // AND NOT THE PICKED ROW SPELLED OUT, WHICH IS WHAT THE FIRST VERSION
        // OF THIS PUT HERE. It photographed as "TELL ME ABOUT..." printed on
        // the rule with the identical words highlighted in the row directly
        // under it -- the same duplicate row polish-1 already bought back once
        // (see clipLabel's header). It was worth a row then and it is worth a
        // rule now: the list no longer cuts anything, so there is nothing left
        // for a restatement to rescue.
        //
        // THE TYPE-LABEL IS DEAD (UI-EA-SPEC 1.3, sec. 5): the top band
        // already names who you are talking to, and "WHAT YOU SAY TO <NAME>"
        // was the header saying it a second time six words longer. The band
        // is options over a named speaker; that IS the explanation. The rule
        // stays bare unless an abbreviated row needs spelling out below.
        const int pages = topicPageCount(state.topics.size());
        if (pages > 1) {
            header.readout = "PAGE " + std::to_string(std::clamp(state.page, 0, pages - 1) + 1) +
                             "/" + std::to_string(pages);
        }
        header.subject = state.bandSubject;
    }

    // ---- the list, and the height it asks for ---------------------------
    TopicLayout layout;
    OptionListPlan plan;
    int selected = -1;
    if (!state.haggling && !state.forging && !state.letter) {
        // THE LAYOUT IS DECIDED SOMEWHERE A TEST CAN DRIVE IT. Every column
        // count, every fallback and every cut this list makes is in
        // dialogueTopicLayout, which is pure and takes a width and a height --
        // so "no topic label is ever cut at a size the game runs at" is a case
        // over a function rather than a claim about a screenshot. That is the
        // lesson of the S4 review, which reinstated a paging bug in the draw
        // code and watched the whole gate stay green.
        layout = dialogueTopicLayout(state, target.width(), target.height());
        options = layout.options;
        plan = layout.plan;
        selected = layout.selected;
        if (layout.abbreviated) {
            // THE ONE CASE THE RESTATEMENT IS STILL FOR. Whenever the row on
            // screen is not the whole label -- which at 640x360 and above is
            // never -- the picked row is spelled out in full on the rule,
            // which is the reference's "the selection is named in prose
            // underneath", and the instruction gives way to it: a row nobody
            // can read whole outranks a header saying what the panel is for.
            const std::string full = dialogueDetailLine(state);
            if (!full.empty()) {
                header.subject = full;
            }
        }
    } else if (state.forging) {
        // The workbench. Canon's own four questions and the link, one per row,
        // as a numbered-list-shaped block whose SELECTION IS A FILL -- this is
        // the second `>` arrow the spec forbade and this pass removed.
        style.showKeys = false;
        style.alignValues = true;
        for (const std::string& field : state.forgeFields) {
            PanelOption option;
            option.accent = accent;
            option.valueInk = InkRole::Number;
            const std::size_t colon = field.find(':');
            if (colon == std::string::npos) {
                option.label = field;
            } else {
                option.label = field.substr(0, colon);
                std::size_t at = colon + 1;
                while (at < field.size() && field[at] == ' ') {
                    ++at;
                }
                option.value = field.substr(at);
            }
            options.push_back(option);
        }
        selected = state.forgeCursor;
    } else if (state.haggling) {
        // NAV VERBS IN THE SAME LIST AS CONTENT OPTIONS, keyed, in aligned
        // columns -- the reference's command palette, in place of the one
        // crammed sixty-glyph line this used to print.
        // SHIP NOTE MOVE 3: the keys arrive on the state, worded for
        // whichever device last spoke; defaults are the old literals.
        options.push_back(PanelOption{"LEFT RIGHT", "NAME A NUMBER", "", accent,
                                      InkRole::Number, true, false});
        options.push_back(
            PanelOption{state.confirmKey, "OFFER IT", "", accent, InkRole::Number, true, false});
        options.push_back(PanelOption{state.takeKey, "TAKE THEIR PRICE", "", accent,
                                      InkRole::Number, true, false});
        options.push_back(
            PanelOption{state.backKey, "WALK AWAY", "", accent, InkRole::Number, true, false});
    }

    // The band is as deep as what it holds and no deeper -- the rule the top
    // band has kept since S3 and this one did not until polish-1. A doorman
    // with three things to say does not take the same slice of the frame as
    // Master Venn with twelve.
    // A ROW OF AIR between the list and its foot, where there's a row to
    // spare: a lone search result sat straight on the key strip and read as
    // one crowded line. bandPlanFor is the one copy of this arithmetic.

    const BandPlan bandPlan = bandPlanFor(state, metric, geometry, plan.rows);
    const int bandRows = bandPlan.bandRows;
    const int footRows = bandPlan.footRows;
    const int bandHeight = metric.heightOf(bandRows);
    const int bandTop = target.height() - bandHeight;
    // The same treatment from the other edge: the band hugs the bottom, so it
    // slides in from off the bottom of the frame as `fade` rises.
    const int bottomOffset =
        static_cast<int>(static_cast<float>(target.height() - bandTop) * (1.0F - fade));
    const PanelRect bandBounds{0, bandTop + bottomOffset, metric.widthOf(bandCells), bandHeight};
    PanelFrame band(target, bandBounds, metric, bandStyle(fade, state.letter));
    band.draw();
    const PanelRect body = band.interior();

    // ---- the header, riding the rule ------------------------------------
    if (!header.subject.empty() || !header.readout.empty()) {
        const PanelRect rule{body.x, bandBounds.y, body.w, metric.cellH()};
        const Rgb ground = state.letter ? kParchmentPanel : kPanel;
        const Rgb subjectInk = state.letter ? kParchmentInk : accent;
        int used = 0;
        if (!header.subject.empty()) {
            const int wide = std::min(cellsOf(header.subject) + 2, metric.cellsIn(rule.w));
            // The rule glyphs under the text are knocked out, so the header
            // reads as text SET INTO the rule rather than printed over it.
            target.fillRect(rule.x, rule.y, metric.widthOf(wide), metric.cellH(), ground,
                            0.95F * fade);
            used = 1 + drawCellText(target, rule, metric, 1, 0, header.subject, subjectInk,
                                    0.96F * fade);
        }
        if (!header.readout.empty()) {
            const int wide = cellsOf(header.readout) + 2;
            const int start = metric.cellsIn(rule.w) - wide;
            if (start > used) {
                target.fillRect(rule.x + metric.widthOf(start), rule.y, metric.widthOf(wide),
                                metric.cellH(), ground, 0.95F * fade);
                drawCellTextRight(target, rule, metric, 1, 0, header.readout, panelInk().dim,
                                  0.90F * fade);
            }
        }
    }

    if (state.letter) {
        // WRAP EVERY PARAGRAPH TO THE ROW'S ACTUAL WIDTH, and PAGE across
        // screens when the whole letter does not fit on one. A blank entry in
        // `letterLines` is a paragraph break, not an empty row to skip.
        const std::size_t columns = static_cast<std::size_t>(std::max(1, metric.cellsIn(body.w)));
        std::vector<std::string> allLines;
        for (const std::string& paragraph : state.letterLines) {
            if (paragraph.empty()) {
                allLines.emplace_back();
                continue;
            }
            for (std::string& wrapped : wrapText(paragraph, columns)) {
                allLines.push_back(std::move(wrapped));
            }
        }
        // ONE FOOT ROW RESERVED, ALWAYS, so the page indicator never has to
        // fight a body row for the same pixels.
        const int rowsAvail = std::max(1, band.rowCount() - 1);
        const int pages =
            std::max(1, (static_cast<int>(allLines.size()) + rowsAvail - 1) / rowsAvail);
        const int page = std::clamp(state.page, 0, pages - 1);
        const std::size_t first =
            static_cast<std::size_t>(page) * static_cast<std::size_t>(rowsAvail);
        for (std::size_t i = first;
             i < allLines.size() && i < first + static_cast<std::size_t>(rowsAvail); ++i) {
            drawCellText(target, body, metric, 0, static_cast<int>(i - first), allLines[i],
                         kParchmentInk, 0.94F * fade);
        }
        // SHIP NOTE MOVE 3: the foot names the device's own keys. With the
        // state's defaults this is character-for-character the old string.
        std::string foot;
        if (pages > 1) {
            foot = "0 MORE (" + std::to_string(page + 1) + "/" + std::to_string(pages) + ")   ";
        }
        foot += state.backKey + " BACK";
        if (!state.letterDownLine.empty()) {
            foot += "   " + state.letterDownLine;
        }
        drawCellText(target, body, metric, 0, band.rowCount() - 1, foot, kParchmentInk,
                     0.68F * fade);
        return;
    }

    if (state.haggling) {
        // ALIGNED KEY/VALUE ROWS -- labels left, values at a common column.
        // Facts, not paragraphs, which is what a counter-offer is.
        std::string patience;
        for (int i = 0; i < std::max(0, state.patience); ++i) {
            patience += '*';
        }
        if (patience.empty()) {
            // Absence is worded, never blank -- the reference's own `no
            // trinket`. A patience of nothing is the last thing a player
            // should have to infer from an empty row.
            patience = "GONE";
        }
        const std::vector<PanelFact> facts{
            PanelFact{"THEY ASK", std::to_string(state.asking) + " C", InkRole::Number},
            PanelFact{"YOUR OFFER", std::to_string(state.offer) + " C", InkRole::Accent},
            PanelFact{"PATIENCE", patience, InkRole::Key},
        };
        const int factRows = std::min(3, band.rowCount());
        drawFacts(target, band.band(0, factRows), metric, facts, -1, fade);
        if (band.rowCount() > factRows + 1) {
            drawOptionList(target, band.band(factRows + 1, band.rowCount() - factRows - 1), metric,
                           options, -1, style, 0.92F * fade);
        }
        return;
    }

    if (state.forging) {
        // THE COMMIT VERB AT THE FOOT, RESTATING ITS COST, and STATE CHANGES
        // THE VERB rather than grey it out: a composition the bench refuses
        // says why, where the verb would have been. Both are
        // UI-REFERENCE-TERMINAL.md verbatim.
        const int footRows = 1;
        const int fieldRows = std::max(1, band.rowCount() - footRows);
        drawOptionList(target, band.band(0, fieldRows), metric, options, selected, style, fade);
        const PanelRect foot = band.band(band.rowCount() - footRows, footRows);
        if (state.forgeProblem.empty()) {
            drawCommitVerb(target, foot, metric, "ENTER - MAKE IT",
                           "COST " + std::to_string(state.forgeDifficulty) + " OF " +
                               std::to_string(state.forgeCeiling),
                           accent, fade);
        } else {
            drawCellText(target, foot, metric, 0, 0, state.forgeProblem, kHaggleInk, 0.96F * fade);
        }
        return;
    }

    // THE TOPIC LIST. Numbered, direct-select, column-major so the keys read
    // DOWN each column and the numbering runs continuously across the layout;
    // the selection is an inverted fill in the speaker's own accent, and the
    // nav verbs (LEAVE, and the MORE row that turns the page) live in the same
    // list as the content options rather than in a separate controls area.
    drawOptionListPlanned(target, band.band(0, plan.rows), metric, options, selected, plan, fade);
    // PHASE 15+ (LANE T): THE SERVICE ROW. What this person does for you
    // besides talk -- TRADE, TEACHING, THE BENCH -- as buttons under the
    // topics, and GOODBYE on its own at the right. A picked button is the
    // same inverted fill a picked topic is, in the speaker's own colour.
    if (bandPlan.serviceRows > 0) {
        const int row = band.rowCount() - footRows - 1;
        if (row >= plan.rows) {
            const std::vector<ServiceCell> cells = serviceCellsFor(state, metric.cellsIn(body.w));
            for (std::size_t i = 0; i < state.services.size(); ++i) {
                const ServiceCell& at = cells[i];
                if (at.cell < 0) {
                    continue;
                }
                const DialogueService& service = state.services[i];
                int c = at.cell + 1;
                if (service.picked) {
                    drawInvertedFill(target, body, metric, at.cell, row, at.width, accent,
                                     0.95F * fade);
                    if (!service.key.empty()) {
                        c += drawCellTextKnockout(target, body, metric, c, row, service.key,
                                                  panelInk().knockout, fade) +
                             1;
                    }
                    drawCellTextKnockout(target, body, metric, c, row, service.label,
                                         panelInk().knockout, fade);
                    continue;
                }
                // Unpicked: a hairline box of rule ink, so the row reads as
                // buttons and not as one more line of topics.
                {
                    const int bx = body.x + metric.widthOf(at.cell);
                    const int by = body.y + metric.heightOf(row);
                    const int bw = metric.widthOf(at.width);
                    const int bh = metric.cellH();
                    const int t = std::max(1, metric.scale / 2);
                    const Rgb edge = panelInk().rule;
                    target.fillRect(bx, by - t, bw, t, edge, 0.85F * fade);
                    target.fillRect(bx, by + bh, bw, t, edge, 0.85F * fade);
                    target.fillRect(bx - t, by - t, t, bh + 2 * t, edge, 0.85F * fade);
                    target.fillRect(bx + bw, by - t, t, bh + 2 * t, edge, 0.85F * fade);
                }
                if (!service.key.empty()) {
                    c += drawCellText(target, body, metric, c, row, service.key, panelInk().key,
                                      0.96F * fade) +
                         1;
                }
                drawCellText(target, body, metric, c, row, service.label,
                             service.goodbye ? panelInk().dim : panelInk().prose, 0.96F * fade);
            }
        }
    }
    if (footRows > 0 && band.rowCount() > plan.rows) {
        const int shown = std::min(footRows, band.rowCount() - plan.rows);
        const std::vector<std::vector<std::size_t>> lines =
            footLinesFor(state.footKeys, metric.cellsIn(body.w));
        for (int r = 0; r < shown && r < static_cast<int>(lines.size()); ++r) {
            const int row = band.rowCount() - shown + r;
            int cell = 0;
            for (const std::size_t at : lines[static_cast<std::size_t>(r)]) {
                const PanelOption& key = state.footKeys[at];
                if (cell > 0) {
                    cell += kFootGapCells;
                }
                cell += drawCellText(target, body, metric, cell, row, key.key, panelInk().key,
                                     0.96F * fade);
                cell += 1;
                cell += drawCellText(target, body, metric, cell, row, key.label, panelInk().dim,
                                     0.92F * fade);
            }
        }
    }
}

// ---------------------------------------------------------------------------
// PHASE 15+ (LANE T): the attitude meter and the service row
// ---------------------------------------------------------------------------

Rgb dialogueAttitudeInk(const std::string& attitude) noexcept {
    return attitude.empty() ? kTopicPicked : attitudeInk(attitude);
}

int drawAttitudeMeter(Framebuffer& target, const PanelRect& rect, const PanelMetric& metric,
                      int cell, int row, int score, const Rgb& ink, float alpha) {
    const int clamped = std::clamp(score, 0, 100);
    // Ten segments, a tenth each, the last lit only at the top of the scale's
    // own rounding -- 95 lights ten, 94 lights nine. A block a cell wide less
    // a scale-pixel of air, so the segments count at a glance.
    const int lit = (clamped + 5) / 10;
    const int gap = std::max(1, metric.scale);
    const int blockH = std::max(2, metric.cellH() - 2 * gap);
    const int y = rect.y + metric.heightOf(row) + (metric.cellH() - blockH) / 2;
    for (int i = 0; i < 10; ++i) {
        const int x = rect.x + metric.widthOf(cell + i);
        if (i < lit) {
            target.fillRect(x, y, metric.cellW() - gap, blockH, ink, 0.95F * alpha);
        } else {
            target.fillRect(x, y, metric.cellW() - gap, blockH, panelInk().rule, 0.35F * alpha);
        }
    }
    const std::string number = std::to_string(clamped);
    drawCellText(target, rect, metric, cell + 11, row, number, panelInk().number, alpha);
    return 11 + cellsOf(number);
}

std::vector<PanelRect> dialogueServiceRects(const DialogueViewState& state, int width,
                                            int height) {
    std::vector<PanelRect> out;
    if (!state.open || serviceRowsFor(state) == 0 || width <= 0 || height <= 0) {
        return out;
    }
    const PanelMetric metric = panelMetric(width, height);
    const BandGeometry geometry = bandGeometryFor(metric, width, height);
    if (!geometry.usable) {
        return out;
    }
    const TopicLayout layout = dialogueTopicLayout(state, width, height);
    const BandPlan plan = bandPlanFor(state, metric, geometry, layout.plan.rows);
    const int interiorRows = plan.bandRows - 2;
    const int row = interiorRows - plan.footRows - 1;
    if (row < layout.plan.rows || row < 0) {
        return out;
    }
    const int bandTop = height - metric.heightOf(plan.bandRows);
    const int y = bandTop + metric.cellH() + metric.heightOf(row);
    const int x0 = metric.cellW();
    const std::vector<ServiceCell> cells =
        serviceCellsFor(state, std::max(0, geometry.cells - 2));
    out.resize(state.services.size());
    for (std::size_t i = 0; i < cells.size(); ++i) {
        if (cells[i].cell < 0) {
            continue;
        }
        out[i] = PanelRect{x0 + metric.widthOf(cells[i].cell), y, metric.widthOf(cells[i].width),
                           metric.cellH()};
    }
    return out;
}

int dialogueServiceAtPixel(const DialogueViewState& state, int width, int height, int px,
                           int py) {
    const std::vector<PanelRect> rects = dialogueServiceRects(state, width, height);
    for (std::size_t i = 0; i < rects.size(); ++i) {
        const PanelRect& r = rects[i];
        if (!r.empty() && px >= r.x && px < r.right() && py >= r.y && py < r.bottom()) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

}  // namespace granadad::render
