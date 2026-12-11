#include "granadad/render/journal_view.hpp"

#include <algorithm>
#include <cctype>
#include <utility>
#include <vector>

#include "granadad/render/hud.hpp"

namespace granadad::render {

namespace {

constexpr std::string_view kTabNames[kNotesTabCount] = {"SHEET", "PACK", "GRIMOIRE", "MAP",
                                                        "CASEBOOK"};
constexpr std::string_view kPackFilters[kPackFilterCount] = {"ALL", "ARMS", "WEAR", "REMEDIES",
                                                             "ODDS"};
constexpr std::string_view kGrimoireFilters[kGrimoireFilterCount] = {
    "ALL", "AT A TARGET", "BY TOUCH", "ON YOURSELF", "HOLDING NOW"};
constexpr std::string_view kCaseFilters[kCaseFilterCount] = {"OPEN", "CLOSED", "LETTERS"};

/// Air between the strip's tabs, and between a keycap and the first tab.
constexpr int kStripGap = 1;
constexpr int kStripKeyGap = 2;

int len(std::string_view s) noexcept { return static_cast<int>(s.size()); }

/// Pixel x / y of an interior cell / row.
int cellX(const NotesLayout& l, int cell) noexcept {
    return l.interior.x + l.metric.widthOf(cell);
}
int rowY(const NotesLayout& l, int row) noexcept { return l.interior.y + l.metric.heightOf(row); }
/// LAYOUT PASS (P15+): where a row's glyphs start -- under its leading.
int textY(const NotesLayout& l, int row) noexcept { return rowY(l, row) + l.metric.textDrop(); }

/// Plain text at an interior cell. drawText is the font itself: no strings
/// are built here, which is the point of building them all up front.
void text(Framebuffer& t, const NotesLayout& l, int cell, int row, std::string_view s,
          NotesInk ink, float alpha) {
    if (s.empty() || alpha <= 0.0F) {
        return;
    }
    drawText(t, cellX(l, cell), textY(l, row), s, notesInk(ink), alpha, l.metric.scale);
}

/// Right-aligned so the last glyph sits in cell `endCell - 1`.
void textRight(Framebuffer& t, const NotesLayout& l, int endCell, int row, std::string_view s,
               NotesInk ink, float alpha) {
    text(t, l, endCell - len(s), row, s, ink, alpha);
}

/// The inverted fill and its knocked-out text: the selection idiom. No drop
/// shadow under knocked-out glyphs (panel.hpp's drawCellTextKnockout says
/// why), and none of that function's scratch surface either -- a zero shadow
/// alpha is the same answer without the allocation.
/// How a knockout sits in its row (ROUND 5, the director: the notes' lit
/// tab ran into the lit sub-tab under it at LARGE).
enum class Lit {
    Row,    // the whole row, a unit's lip above
    Strip,  // the strip on the border row: the glyph box and a unit of fill
            // above and below it -- the header row under keeps its gutter
            // (NotesLayout::headerDrop)
};

void knockout(Framebuffer& t, int x, int y, int cells, const PanelMetric& m, std::string_view s,
              const Rgb& fill, float alpha, Lit lit = Lit::Row) {
    // WAVE 2: one unit of fill above the cell (its glyphs touch the top
    // row), or every knocked-out capital lost its top stroke to the ground.
    const int lip = std::max(1, m.scale);
    const int w = m.widthOf(cells);
    const int bottom = lit == Lit::Strip ? y + m.textDrop() + 7 * m.scale : y + m.cellH();
    if (m.lead > 0) {
        // A leaded row has its air on top already: the fill stays in it.
        t.fillRect(x, y, w, bottom - y, fill, alpha);
        probeHighlight(x, y, x + w, bottom, s);
    } else {
        t.fillRect(x, y - lip, w, bottom - (y - lip), fill, alpha);
        probeHighlight(x, y - lip, x + w, bottom, s);
    }
    drawText(t, x + m.cellW(), y + m.textDrop(), s, panelInk().knockout, alpha, m.scale, 0.0F);
}

/// Ground under a run of cells on a border row, so a rule doesn't cross text.
void groundUnder(Framebuffer& t, int x, int y, int cells, const PanelMetric& m, float alpha) {
    t.fillRect(x, y, m.widthOf(cells), m.cellH(), panelInk().ground, alpha);
    probeGround(x, y, x + m.widthOf(cells), y + m.cellH());
}

/// The total cells the strip spends, keycaps and air included.
int stripCells(std::string_view prevKey, std::string_view nextKey) noexcept {
    int total = len(prevKey) + kStripKeyGap + kStripKeyGap + len(nextKey);
    for (int i = 0; i < kNotesTabCount; ++i) {
        total += len(kTabNames[i]) + 2;
    }
    return total + kStripGap * (kNotesTabCount - 1);
}

int stripStartCell(const PanelRect& bounds, const PanelMetric& m, std::string_view prevKey,
                   std::string_view nextKey) noexcept {
    return std::max(2, (m.cellsIn(bounds.w) - stripCells(prevKey, nextKey)) / 2);
}

/// The x cell of every tab's left edge (its fill starts here).
std::array<int, kNotesTabCount> stripTabCells(int start, std::string_view prevKey) noexcept {
    std::array<int, kNotesTabCount> at{};
    int cell = start + len(prevKey) + kStripKeyGap;
    for (int i = 0; i < kNotesTabCount; ++i) {
        at[static_cast<std::size_t>(i)] = cell;
        cell += len(kTabNames[i]) + 2 + kStripGap;
    }
    return at;
}

/// The header row's sub-tabs, walked the same way by draw and mouse.
///
/// ROUND 5 (the director): AND ONLY AS MANY AS THE ROW HOLDS. At TEXT SIZE
/// LARGE the grimoire's sub-tabs ran their closing key off the frame's right
/// edge. When they don't all fit beside both keys, the row starts further
/// in -- the current one always shown, the keys still step to the rest.
template <typename Fn>
void walkFilters(const NotesView& v, int cells, Fn&& fn) {
    const int n = static_cast<int>(v.filters.size());
    const int room = cells - len(v.filterPrevKey) - 2 * kStripKeyGap + 1 - len(v.filterNextKey);
    const auto span = [&](int from, int to) {
        int total = 0;
        for (int i = from; i <= to; ++i) {
            total += len(v.filters[static_cast<std::size_t>(i)]) + 2 + (i > from ? kStripGap : 0);
        }
        return total;
    };
    int first = 0;
    int last = n - 1;
    if (n > 0 && span(0, n - 1) > room) {
        const int current = std::clamp(v.filter, 0, n - 1);
        first = current;
        last = current;
        // Grow the window round the current one, after it first.
        bool grew = true;
        while (grew) {
            grew = false;
            if (last + 1 < n && span(first, last + 1) <= room) {
                ++last;
                grew = true;
            }
            if (first > 0 && span(first - 1, last) <= room) {
                --first;
                grew = true;
            }
        }
    }
    int cell = len(v.filterPrevKey) + kStripKeyGap;
    for (int i = first; i <= last && i < n; ++i) {
        const int w = len(v.filters[static_cast<std::size_t>(i)]) + 2;
        fn(i, cell, w);
        cell += w + kStripGap;
    }
}

/// The left cell of each table column, the free one sized from what's left.
std::array<int, kNotesMaxColumns + 1> columnCells(const NotesTable& table,
                                                 int masterCells) noexcept {
    std::array<int, kNotesMaxColumns + 1> at{};
    const int free = notesFreeColumnCells(table.columns, masterCells);
    int cell = 2;  // the mark's own two cells
    const int n = std::min(static_cast<int>(table.columns.size()), kNotesMaxColumns);
    for (int i = 0; i < n; ++i) {
        at[static_cast<std::size_t>(i)] = cell;
        const NotesColumn& c = table.columns[static_cast<std::size_t>(i)];
        if (!c.hidden) {
            cell += (c.cells > 0 ? c.cells : free) + 1;
        }
    }
    at[static_cast<std::size_t>(n)] = cell;
    return at;
}

int masterCells(const NotesLayout& l) noexcept { return std::max(0, l.dividerCell - 1); }

}  // namespace

// ---------------------------------------------------------------------------
// names
// ---------------------------------------------------------------------------

std::string_view notesTabName(NotesTab tab) noexcept {
    const auto i = static_cast<std::size_t>(tab);
    return i < static_cast<std::size_t>(kNotesTabCount) ? kTabNames[i] : std::string_view{};
}

std::string_view packFilterName(int filter) noexcept {
    return filter >= 0 && filter < kPackFilterCount ? kPackFilters[filter] : std::string_view{};
}

std::string_view grimoireFilterName(int filter) noexcept {
    return filter >= 0 && filter < kGrimoireFilterCount ? kGrimoireFilters[filter]
                                                         : std::string_view{};
}

std::string_view sheetPageName(int page) noexcept {
    // The columns' own first words: who you are, what you can do, who
    // you are to the ward.
    constexpr std::array<std::string_view, kSheetColumns> kPages{"THE BODY", "SKILLS",
                                                                 "STANDING"};
    return page >= 0 && page < kSheetColumns ? kPages[static_cast<std::size_t>(page)]
                                             : std::string_view{};
}

bool notesSheetPaged(const NotesLayout& layout) noexcept {
    // TEXT SIZE LARGE always pages: three columns of skill names at the
    // large letters cut at every window size this game opens at.
    return panelTextStep() > 0 || layout.cells < kSheetWideCells;
}

PanelRect notesSheetPageRect(const NotesLayout& layout) noexcept {
    const PanelRect& first = layout.sheet[0];
    const PanelRect& last = layout.sheet[kSheetColumns - 1];
    return PanelRect{first.x, first.y, last.x + last.w - first.x, first.h};
}

std::string_view caseFilterName(int filter) noexcept {
    return filter >= 0 && filter < kCaseFilterCount ? kCaseFilters[filter] : std::string_view{};
}

int notesFilterCount(NotesTab tab) noexcept {
    switch (tab) {
        case NotesTab::Pack:
            return kPackFilterCount;
        case NotesTab::Grimoire:
            return kGrimoireFilterCount;
        case NotesTab::Casebook:
            return kCaseFilterCount;
        case NotesTab::Sheet:
        case NotesTab::Map:
            break;
    }
    return 0;
}

Rgb notesInk(NotesInk ink) noexcept {
    const PanelInk& p = panelInk();
    switch (ink) {
        case NotesInk::Prose:
            return p.prose;
        case NotesInk::Dim:
            return p.dim;
        case NotesInk::Key:
            return p.key;
        case NotesInk::Number:
            return p.number;
        case NotesInk::Accent:
            return p.accent;
        case NotesInk::Better:
            return p.number;
        case NotesInk::Worse:
            // The alert ink every page shares (menu_view.cpp's kAlertInk).
            return Rgb{0.90F, 0.52F, 0.30F};
        case NotesInk::Parchment:
            // The letters' ink (dialogue_view.cpp's kParchmentInk).
            return Rgb{0.86F, 0.74F, 0.52F};
        case NotesInk::Rule:
            return p.rule;
    }
    return p.prose;
}

// ---------------------------------------------------------------------------
// layout
// ---------------------------------------------------------------------------

NotesLayout notesLayout(int frameWidth, int frameHeight) noexcept {
    NotesLayout l;
    // LAYOUT PASS (P15+): the notes are leaded like every page -- unless the
    // leading would cost the sheet's skills column its last rows (twenty-six
    // of them: three headings, twenty-one skills, two breaks, plus the seven
    // the frame, strip and foot spend). Then the page keeps the tight grid it
    // always had: every skill on it beats air.
    l.metric = panelMetricFitting(frameWidth, frameHeight, kNotesPageRows);
    const int inset = panelEdgeInset(frameHeight, l.metric);
    const int cells = l.metric.cellsIn(frameWidth - 2 * inset);
    const int rows = l.metric.rowsIn(frameHeight - 2 * inset);
    if (cells < 48 || rows < 18) {
        return l;
    }
    // The map page's bounds exactly (mapPageLayout): the whole window on the
    // cell grid, centred. The strip sits on the same border row on all five.
    l.bounds = PanelRect{(frameWidth - l.metric.widthOf(cells)) / 2,
                         (frameHeight - l.metric.heightOf(rows)) / 2, l.metric.widthOf(cells),
                         l.metric.heightOf(rows)};
    l.interior = PanelRect{l.bounds.x + l.metric.cellW(), l.bounds.y + l.metric.cellH(),
                           l.metric.widthOf(cells - 2), l.metric.heightOf(rows - 2)};
    l.cells = cells - 2;
    l.rows = rows - 2;
    l.headerRow = 0;
    // The lit strip tab's fill ends a unit under its glyphs; the header's lit
    // filter starts a unit over its own (a leaded row's leading is that unit).
    // Between them, the plate gutter.
    l.headerDrop = TextProbe::gutterFor(frameHeight) + (l.metric.lead > 0 ? 0 : l.metric.scale);
    l.bodyRow = 2;
    l.bodyRows = l.rows - 5;
    // LAYOUT PASS (P15+, the round-4 player): the page's note -- "THE COMPASS
    // HOLDS THE BEACHING STRAND." -- has its own row ABOVE the foot's rule,
    // under the panes, so it never reads as written on the foot's keys. The
    // rule moved down the one row the note gave up; no body row was spent.
    l.noteRow = l.rows - 3;
    l.footRow = l.rows - 1;
    // The list gets a little over half: names are the long thing on a list,
    // and the subject pane's prose wraps.
    l.dividerCell = l.cells * 56 / 100;
    const auto rect = [&l](int cell, int width, int row, int height) {
        return PanelRect{cellX(l, cell), rowY(l, row), l.metric.widthOf(width),
                         l.metric.heightOf(height)};
    };
    l.master = rect(0, masterCells(l), l.bodyRow, l.bodyRows);
    l.detail = rect(l.dividerCell + 2, std::max(0, l.cells - l.dividerCell - 2), l.bodyRow,
                    l.bodyRows);
    // The skills column is the widest: its names are the longest and its
    // bars the ones you watch.
    const int first = l.cells * 30 / 100;
    const int second = l.cells * 66 / 100;
    l.sheetDividers = {first, second};
    l.sheet[0] = rect(0, first - 1, l.bodyRow, l.bodyRows);
    l.sheet[1] = rect(first + 2, second - first - 3, l.bodyRow, l.bodyRows);
    l.sheet[2] = rect(second + 2, l.cells - second - 2, l.bodyRow, l.bodyRows);
    l.usable = true;
    return l;
}

int notesFreeColumnCells(const std::vector<NotesColumn>& columns, int masterCellsWide) noexcept {
    int fixed = 2;  // the mark
    int frees = 0;
    for (const NotesColumn& c : columns) {
        if (c.hidden) {
            continue;
        }
        fixed += c.cells + 1;
        frees += c.cells > 0 ? 0 : 1;
    }
    // One cell kept at the right for the scroll marks.
    return frees > 0 ? std::max(4, masterCellsWide - fixed - 1) : 0;
}

void notesSettleTable(NotesTable& table, int masterCellsWide) {
    std::size_t free = 0;
    for (std::size_t i = 0; i < table.columns.size(); ++i) {
        if (table.columns[i].cells <= 0) {
            free = i;
            break;
        }
    }
    if (table.columns.empty() || table.columns[free].cells > 0) {
        return;
    }
    int longest = 0;
    for (const NotesRow& row : table.rows) {
        longest = std::max(longest, len(row.cells[free]));
    }
    // Right to left, never the free column itself.
    for (std::size_t i = table.columns.size(); i-- > 0;) {
        if (notesFreeColumnCells(table.columns, masterCellsWide) >= longest) {
            break;
        }
        if (i != free) {
            table.columns[i].hidden = true;
        }
    }
    const int room = notesFreeColumnCells(table.columns, masterCellsWide);
    for (NotesRow& row : table.rows) {
        row.cells[free] = notesFit(row.cells[free], room);
    }
}

int notesDetailCells(const NotesLayout& layout) noexcept {
    return std::max(0, layout.cells - layout.dividerCell - 3);  // a cell short of the border
}

int notesVisibleRows(const NotesLayout& layout) noexcept { return std::max(0, layout.bodyRows - 1); }

int notesScrollFor(int cursor, int count, int visible) noexcept {
    if (visible <= 0 || count <= visible) {
        return 0;
    }
    return std::clamp(cursor - visible / 2, 0, count - visible);
}

// ---------------------------------------------------------------------------
// the strip
// ---------------------------------------------------------------------------

void drawNotesStrip(Framebuffer& target, const PanelRect& bounds, const PanelMetric& m,
                    NotesTab current, std::string_view prevKey, std::string_view nextKey,
                    std::string_view readout, float alpha) {
    if (alpha <= 0.0F || bounds.empty()) {
        return;
    }
    const PanelInk& ink = panelInk();
    const int start = stripStartCell(bounds, m, prevKey, nextKey);
    const int total = stripCells(prevKey, nextKey);
    const int y = bounds.y;
    const auto x = [&bounds, &m](int cell) { return bounds.x + m.widthOf(cell); };
    // A cell of ground either side, so the border rule stops short of the
    // keycaps rather than running into them.
    groundUnder(target, x(start - 1), y, total + 2, m, alpha);
    drawText(target, x(start), y + m.textDrop(), prevKey, ink.key, alpha, m.scale);
    const std::array<int, kNotesTabCount> at = stripTabCells(start, prevKey);
    for (int i = 0; i < kNotesTabCount; ++i) {
        const std::string_view name = kTabNames[i];
        const int cell = at[static_cast<std::size_t>(i)];
        if (static_cast<int>(current) == i) {
            knockout(target, x(cell), y, len(name) + 2, m, name, ink.accent, alpha, Lit::Strip);
        } else {
            drawText(target, x(cell + 1), y + m.textDrop(), name, ink.dim, alpha, m.scale);
        }
    }
    const int nextCell = start + total - len(nextKey);
    drawText(target, x(nextCell), y + m.textDrop(), nextKey, ink.key, alpha, m.scale);
    if (!readout.empty()) {
        const int across = m.cellsIn(bounds.w);
        const int cell = across - 3 - len(readout);
        if (cell > start + total + 2) {
            groundUnder(target, x(cell - 1), y, len(readout) + 2, m, alpha);
            drawText(target, x(cell), y + m.textDrop(), readout, ink.dim, alpha, m.scale);
        }
    }
}

int notesStripTabAt(const PanelRect& bounds, const PanelMetric& m, std::string_view prevKey,
                    std::string_view nextKey, int px, int py) noexcept {
    if (bounds.empty() || py < bounds.y || py >= bounds.y + m.cellH()) {
        return -1;
    }
    const int start = stripStartCell(bounds, m, prevKey, nextKey);
    const std::array<int, kNotesTabCount> at = stripTabCells(start, prevKey);
    for (int i = 0; i < kNotesTabCount; ++i) {
        const int x0 = bounds.x + m.widthOf(at[static_cast<std::size_t>(i)]);
        const int x1 = x0 + m.widthOf(len(kTabNames[i]) + 2);
        if (px >= x0 && px < x1) {
            return i;
        }
    }
    return -1;
}

// ---------------------------------------------------------------------------
// the page
// ---------------------------------------------------------------------------

namespace {

/// LAYOUT PASS (P15+): the cells the header's left side runs to -- the
/// filters and their keys, or the heading.
int headerUsed(const NotesView& v, int cells) {
    if (v.filters.empty()) {
        return len(v.heading);
    }
    int last = 0;
    walkFilters(v, cells, [&](int, int cell, int w) { last = cell + w; });
    return last + kStripKeyGap - 1 + len(v.filterNextKey);
}

/// Whether the readout (LOAD, WIND...) sits at the header's right, or -- when
/// the filters reach it (TEXT SIZE LARGE) -- on the note row above the foot.
bool readoutOnHeader(const NotesLayout& l, const NotesView& v) {
    return headerUsed(v, l.cells) + 2 + len(v.readout) <= l.cells;
}

void drawHeader(Framebuffer& t, const NotesLayout& page, const NotesView& v, float a) {
    // The header's own grid, dropped its gutter under the strip.
    NotesLayout l = page;
    l.interior.y += page.headerDrop;
    const int row = l.headerRow;
    if (!v.filters.empty()) {
        text(t, l, 0, row, v.filterPrevKey, NotesInk::Key, a);
        int last = 0;
        walkFilters(v, l.cells, [&](int i, int cell, int w) {
            const std::string& name = v.filters[static_cast<std::size_t>(i)];
            if (i == v.filter) {
                knockout(t, cellX(l, cell), rowY(l, row), w, l.metric, name, panelInk().accent, a);
            } else {
                text(t, l, cell + 1, row, name, NotesInk::Prose, a);
            }
            last = cell + w;
        });
        text(t, l, last + kStripKeyGap - 1, row, v.filterNextKey, NotesInk::Key, a);
    } else {
        text(t, l, 0, row, v.heading, NotesInk::Accent, a);
    }
    if (readoutOnHeader(l, v)) {
        textRight(t, l, l.cells, row, v.readout, NotesInk::Dim, a);
    }
}

void drawFoot(Framebuffer& t, const NotesLayout& l, const NotesView& v, float a,
              std::string_view warning) {
    int noteCells = l.cells;
    if (!v.readout.empty() && !readoutOnHeader(l, v)) {
        textRight(t, l, l.cells, l.noteRow, v.readout, NotesInk::Dim, a);
        noteCells = std::max(0, l.cells - len(v.readout) - 2);
    }
    if (warning.empty()) {
        text(t, l, 0, l.noteRow, notesFit(v.note, noteCells), v.noteInk, a);
    } else {
        text(t, l, 0, l.noteRow, notesFit(warning, noteCells), NotesInk::Worse, a);
    }
    int cell = 0;
    for (const NotesVerb& verb : v.foot) {
        text(t, l, cell, l.footRow, verb.key, NotesInk::Key, a);
        cell += len(verb.key) + 1;
        text(t, l, cell, l.footRow, verb.label, NotesInk::Dim, a);
        cell += len(verb.label) + 3;
    }
    const int closeCells = len(v.close.key) + 1 + len(v.close.label);
    if (closeCells > 1 && l.cells - closeCells > cell) {
        text(t, l, l.cells - closeCells, l.footRow, v.close.key, NotesInk::Key, a);
        textRight(t, l, l.cells, l.footRow, v.close.label, NotesInk::Dim, a);
    }
}

void drawBar(Framebuffer& t, const NotesLayout& l, int cell, int row, int cells,
             std::int32_t filled, std::int32_t total, NotesInk ink, float a) {
    if (cells <= 0) {
        return;
    }
    const PanelMetric& m = l.metric;
    const std::int32_t whole = std::max<std::int32_t>(1, total);
    const int lit = std::clamp(
        static_cast<int>((static_cast<std::int64_t>(std::max<std::int32_t>(0, filled)) * cells) /
                         whole),
        0, cells);
    const int y = rowY(l, row);
    const Rgb colour = notesInk(ink);
    // Lit blocks in the bar's ink; the rest of the run as the same blocks in
    // the rule's ink, faint, so an empty bar still reads as a bar to fill.
    const Rgb unlit = panelInk().rule;
    for (int i = 0; i < cells; ++i) {
        t.fillRect(cellX(l, cell + i), y + m.scale, m.cellW() - m.scale, m.cellH() - 3 * m.scale,
                   i < lit ? colour : unlit, i < lit ? a : a * 0.45F);
    }
}

void drawSheet(Framebuffer& t, const NotesLayout& l, const NotesView& v, float a) {
    for (int c = 0; c < kSheetColumns; ++c) {
        if (v.sheetPage >= 0 && c != v.sheetPage) {
            continue;
        }
        const PanelRect pane =
            v.sheetPage >= 0 ? notesSheetPageRect(l) : l.sheet[static_cast<std::size_t>(c)];
        const int left = (pane.x - l.interior.x) / l.metric.cellW();
        const int width = l.metric.cellsIn(pane.w);
        const std::vector<NotesSheetRow>& rows = v.sheet[static_cast<std::size_t>(c)];
        // The bar starts after the longest label in its column, so every bar
        // in a block lines up under the one above.
        // The value and note columns are as wide as the widest in the column.
        int labelCells = 0;
        int valueCells = 3;
        int noteCells = 0;
        for (const NotesSheetRow& r : rows) {
            if (r.kind == NotesSheetRow::Kind::Bar) {
                labelCells = std::max(labelCells, len(r.label));
                valueCells = std::max(valueCells, len(r.value));
                noteCells = std::max(noteCells, len(r.note));
            }
        }
        labelCells = std::min(labelCells + 1, width * 55 / 100);
        const int kValueCells = valueCells;
        const int kNoteCells = noteCells > 0 ? noteCells + 1 : 0;
        int row = l.bodyRow;
        for (const NotesSheetRow& r : rows) {
            if (row >= l.bodyRow + l.bodyRows) {
                break;
            }
            switch (r.kind) {
                case NotesSheetRow::Kind::Title: {
                    text(t, l, left, row, r.label, NotesInk::Accent, a);
                    const int after = len(r.label) + 1;
                    const int runEnd = width - (r.note.empty() ? 0 : len(r.note) + 1);
                    if (runEnd > after) {
                        drawStipple(t,
                                    PanelRect{cellX(l, left + after), rowY(l, row),
                                              l.metric.widthOf(runEnd - after), l.metric.cellH()},
                                    l.metric, panelInk().rule, kPaneStippleAlpha * a);
                    }
                    textRight(t, l, left + width, row, r.note, NotesInk::Dim, a);
                    break;
                }
                case NotesSheetRow::Kind::Bar: {
                    text(t, l, left, row, r.label, r.labelInk, a);
                    const int barCells = width - labelCells - kValueCells - kNoteCells - 1;
                    drawBar(t, l, left + labelCells, row, barCells, r.filled, r.total, r.barInk,
                            a);
                    textRight(t, l, left + width - kNoteCells, row, r.value, r.valueInk, a);
                    text(t, l, left + width - kNoteCells + 1, row, r.note, NotesInk::Dim, a);
                    break;
                }
                case NotesSheetRow::Kind::Fact:
                    text(t, l, left, row, r.label, r.labelInk, a);
                    textRight(t, l, left + width, row, r.value, r.valueInk, a);
                    if (!r.note.empty()) {
                        textRight(t, l, left + width - len(r.value) - 1, row, r.note,
                                  NotesInk::Dim, a);
                    }
                    break;
                case NotesSheetRow::Kind::Line:
                    text(t, l, left, row, r.label, r.labelInk, a);
                    break;
                case NotesSheetRow::Kind::Gap:
                    break;
            }
            ++row;
        }
    }
}

void drawTable(Framebuffer& t, const NotesLayout& l, const NotesView& v, float a) {
    const NotesTable& table = v.table;
    const int cells = masterCells(l);
    const int head = l.bodyRow;
    const PanelInk& ink = panelInk();
    if (table.rows.empty()) {
        // AN EMPTY LIST SAYS SO IN ITS OWN WORDS, centred in the list, never a
        // bare frame that reads as a page that failed to load.
        // ROUND 5: wrapped to the list, centred line by line -- at LARGE the
        // hint ran across the divider into the subject pane.
        int row = l.bodyRow + l.bodyRows / 3;
        const int room = std::max(1, cells - 2);
        for (const auto& [said, ink] : {std::pair{std::string_view{table.empty}, NotesInk::Prose},
                                        std::pair{std::string_view{table.emptyHint}, NotesInk::Dim}}) {
            std::vector<NotesLine> lines;
            notesWrap(lines, said, room, ink);
            for (const NotesLine& line : lines) {
                if (row < l.bodyRow + l.bodyRows) {
                    text(t, l, std::max(0, (cells - len(line.text)) / 2), row, line.text, ink, a);
                }
                ++row;
            }
            ++row;
        }
        return;
    }
    const std::array<int, kNotesMaxColumns + 1> at = columnCells(table, cells);
    const int ncol = std::min(static_cast<int>(table.columns.size()), kNotesMaxColumns);
    const int free = notesFreeColumnCells(table.columns, cells);
    for (int c = 0; c < ncol; ++c) {
        const NotesColumn& col = table.columns[static_cast<std::size_t>(c)];
        if (col.hidden) {
            continue;
        }
        const int w = col.cells > 0 ? col.cells : free;
        const int x = at[static_cast<std::size_t>(c)];
        const bool sorted = c == table.sortColumn;
        const NotesInk headInk = sorted ? NotesInk::Key : NotesInk::Dim;
        if (col.right) {
            textRight(t, l, x + w, head, col.title, headInk, a);
            if (sorted) {
                text(t, l, x + w - len(col.title) - 1, head,
                     table.sortDescending ? kGlyphDown : kGlyphUp, NotesInk::Key, a);
            }
        } else {
            text(t, l, x, head, col.title, headInk, a);
            if (sorted) {
                text(t, l, x + len(col.title) + 1, head,
                     table.sortDescending ? kGlyphDown : kGlyphUp, NotesInk::Key, a);
            }
        }
    }
    const int visible = notesVisibleRows(l);
    const int count = static_cast<int>(table.rows.size());
    const int scroll = notesScrollFor(table.cursor, count, visible);
    const bool focused = !v.logFocus;
    // LAYOUT PASS (P15+): the list is a LEDGER -- every row it holds ruled,
    // written or not, so a short list reads as a page with room left on it
    // rather than a pane that ran out of things to say.
    drawStipple(t, PanelRect{cellX(l, 0), rowY(l, head + 1), l.metric.widthOf(cells),
                             l.metric.heightOf(visible)},
                l.metric, ink.rule, kPaneStippleAlpha * a);
    for (int i = 0; i < visible && scroll + i < count; ++i) {
        const NotesRow& r = table.rows[static_cast<std::size_t>(scroll + i)];
        const int row = head + 1 + i;
        const bool chosen = scroll + i == table.cursor;
        if (chosen) {
            const int lip = std::max(1, l.metric.scale);  // LAYOUT PASS: first strokes
            t.fillRect(cellX(l, 0) - lip, rowY(l, row), l.metric.widthOf(cells) + lip,
                       l.metric.cellH(), focused ? ink.accent : ink.rule, a);
        }
        if (r.marked) {
            drawMotif(t, cellX(l, 0), textY(l, row),
                      Motif::Diamond, chosen ? ink.knockout : ink.accent, a, l.metric.scale,
                      chosen ? 0.0F : a * 0.75F);
        }
        for (int c = 0; c < ncol; ++c) {
            const NotesColumn& col = table.columns[static_cast<std::size_t>(c)];
            const std::string& s = r.cells[static_cast<std::size_t>(c)];
            if (s.empty() || col.hidden) {
                continue;
            }
            const int w = col.cells > 0 ? col.cells : free;
            const int x = col.right ? at[static_cast<std::size_t>(c)] + w - len(s)
                                    : at[static_cast<std::size_t>(c)];
            if (chosen) {
                drawText(t, cellX(l, x), textY(l, row), s,
                         focused ? ink.knockout : ink.prose, a, l.metric.scale, 0.0F);
            } else {
                text(t, l, x, row, s, r.inks[static_cast<std::size_t>(c)], a);
            }
        }
    }
    // More above, more below: the arrows in the list's own last column.
    if (scroll > 0) {
        text(t, l, cells, head + 1, kGlyphUp, NotesInk::Key, a);
    }
    if (scroll + visible < count) {
        text(t, l, cells, head + visible, kGlyphDown, NotesInk::Key, a);
    }
}

void drawDetail(Framebuffer& t, const NotesLayout& l, const NotesView& v, float a) {
    const NotesDetail& d = v.detail;
    const int left = l.dividerCell + 2;
    const int width = notesDetailCells(l);
    const int last = l.bodyRow + l.bodyRows - (d.verbs.empty() ? 0 : 2);
    int row = l.bodyRow;
    TextProbe* const probe = textProbe();
    const auto put = [&](std::string_view s, NotesInk ink, int indent) {
        if (row < last) {
            text(t, l, left + indent, row, s, ink, a);
        } else if (probe != nullptr) {
            ++probe->droppedRows;  // LAYOUT PASS (P15+): the audit
        }
        ++row;
    };
    // LAYOUT PASS (P15+): a line longer than the pane turns over at its
    // words (the builders hand the pane whole lines).
    std::vector<NotesLine> turned;
    const auto line = [&](std::string_view s, NotesInk ink, int indent) {
        if (len(s) <= width - indent) {
            put(s, ink, indent);
            return;
        }
        turned.clear();
        notesWrap(turned, s, width, ink, indent);
        for (const NotesLine& part : turned) {
            put(part.text, ink, indent);
        }
    };
    if (!d.title.empty()) {
        line(d.title, NotesInk::Accent, 0);
    }
    if (!d.kind.empty()) {
        line(d.kind, NotesInk::Dim, 0);
    }
    if (!d.alert.empty()) {
        line(d.alert, NotesInk::Worse, 0);
    }
    if (!d.prose.empty()) {
        ++row;
        for (const NotesLine& p : d.prose) {
            line(p.text, p.ink, p.indent);
        }
    }
    if (!d.facts.empty()) {
        ++row;
        int labelCells = 0;
        for (const NotesFact& f : d.facts) {
            labelCells = std::max(labelCells, len(f.label));
        }
        labelCells = std::min(labelCells + 2, width / 2);
        // A value too long for its room wraps under itself, on words.
        std::vector<NotesLine> wrapped;
        for (const NotesFact& f : d.facts) {
            if (row < last) {
                text(t, l, left, row, f.label, NotesInk::Dim, a);
            }
            if (len(f.value) <= width - labelCells) {
                if (row < last) {
                    text(t, l, left + labelCells, row, f.value, f.ink, a);
                }
                ++row;
                continue;
            }
            wrapped.clear();
            notesWrap(wrapped, f.value, width - labelCells, f.ink);
            for (const NotesLine& w : wrapped) {
                if (row < last) {
                    text(t, l, left + labelCells, row, w.text, f.ink, a);
                }
                ++row;
            }
        }
    }
    if (!d.compare.empty()) {
        ++row;
        line(d.compareTitle, NotesInk::Dim, 0);
        for (const NotesLine& c : d.compare) {
            line(c.text, c.ink, c.indent);
        }
    }
    if (!d.log.empty()) {
        ++row;
        // The log keeps its picked entry in view; untouched, it shows the
        // newest, which is the end a reader came for.
        // ROUND 5 (the director, again): the picked entry's fill pads its
        // words a font unit above and below like every plate, and the rows
        // under it step down to make that room -- so the list shows a row
        // fewer while an entry is picked, and never half of one.
        const bool picking =
            v.logFocus && d.logCursor >= 0 && d.logCursor < static_cast<int>(d.logRows.size());
        const int room = std::max(1, last - row - (picking ? 1 : 0));
        const int total = static_cast<int>(d.log.size());
        int pickedFirst = -1;
        int pickedEnd = -1;
        if (d.logCursor >= 0 && d.logCursor < static_cast<int>(d.logRows.size())) {
            pickedFirst = d.logRows[static_cast<std::size_t>(d.logCursor)];
            pickedEnd = d.logCursor + 1 < static_cast<int>(d.logRows.size())
                            ? d.logRows[static_cast<std::size_t>(d.logCursor + 1)]
                            : total;
        }
        int first = 0;
        if (total > room) {
            if (pickedFirst >= 0) {
                // ROUND 6: the picked entry is always shown whole -- the
                // pane scrolls till its last line is in; only an entry
                // taller than the pane starts at its head with the more mark.
                first = std::clamp(pickedFirst - room / 3, 0, total - room);
                if (pickedEnd - pickedFirst <= room) {
                    first = std::min(std::max(first, pickedEnd - room), pickedFirst);
                } else {
                    first = pickedFirst;
                }
            } else {
                first = total - room;
            }
        }
        if (first > 0) {
            text(t, l, left + width - 1, row, kGlyphUp, NotesInk::Key, a);
        }
        const int pad = l.metric.scale;     // a font unit, as the plates have
        const int glyphH = 6 * l.metric.scale;  // the glyph; its shadow is the unit under
        // Into the picked entry: what its own leading doesn't already give
        // above it. Below it the shadow's unit is the pad (a knockout has no
        // shadow), so the rows after need no more room than that.
        const int stepIn = std::max(0, pad - l.metric.textDrop());
        const int floorY = rowY(l, last);
        int shift = 0;
        int fillX0 = 0;
        int fillX1 = 0;
        int fillY0 = -1;
        int fillY1 = -1;
        std::size_t fillAfter = 0;  // the probe's run count at the fill
        int pickedDrawn = 0;
        for (int i = first; i < total && row < last; ++i) {
            const NotesLine& entry = d.log[static_cast<std::size_t>(i)];
            const bool picked = picking && i >= pickedFirst && i < pickedEnd;
            if (picked && i == pickedFirst) {
                shift = stepIn;
            }
            const int y = textY(l, row) + shift;
            // Whole lines only: a row whose glyphs and shadow don't fit above
            // the pane's floor isn't drawn at all.
            if (y + glyphH + l.metric.scale > floorY) {
                break;
            }
            if (picked) {
                // Half a cell of air left of the first letter, a unit over the
                // entry's first line and under its last.
                const int lip = std::max(std::max(1, l.metric.scale), l.metric.cellW() / 2);
                const int y0 = fillY1 >= 0 ? fillY1 : y - pad;
                const int y1 = y + glyphH + pad;
                fillX0 = cellX(l, left) - lip;
                fillX1 = cellX(l, left) + l.metric.widthOf(width - 1);
                if (fillY0 < 0) {
                    fillY0 = y0;
                    if (const TextProbe* probe = textProbe(); probe != nullptr) {
                        fillAfter = probe->runs.size();
                    }
                }
                fillY1 = y1;
                t.fillRect(fillX0, y0, fillX1 - fillX0, y1 - y0, panelInk().accent, a);
                drawText(t, cellX(l, left + entry.indent), y, entry.text, panelInk().knockout, a,
                         l.metric.scale, 0.0F);
                ++pickedDrawn;
            } else {
                drawText(t, cellX(l, left + entry.indent), y, entry.text, notesInk(entry.ink), a,
                         l.metric.scale);
            }
            ++row;
        }
        if (fillY0 >= 0) {
            probeHighlight(fillX0, fillY0, fillX1, fillY1, "log entry");
            if (TextProbe* probe = textProbe(); probe != nullptr && !probe->highlights.empty()) {
                probe->highlights.back().after = fillAfter;
            }
        }
        const bool more = first + room < total;
        if (more) {
            text(t, l, left + width - 1, last - 1, kGlyphDown, NotesInk::Key, a);
        }
        // The audit: the picked entry's drawn lines are its whole wrapped
        // text, or it's taller than the pane and shows its head over the
        // more mark. Never a line out of its middle, never its tail cut.
        if (TextProbe* probe = textProbe(); probe != nullptr && picking) {
            const int lines = pickedEnd - pickedFirst;
            const bool whole = pickedDrawn == lines && first <= pickedFirst;
            const bool headed = lines > room && first == pickedFirst && pickedDrawn > 0 && more;
            if (!whole && !headed) {
                if (probe->selectionCuts++ == 0) {
                    probe->firstSelectionCut =
                        d.log[static_cast<std::size_t>(pickedFirst)].text + " (" +
                        std::to_string(pickedDrawn) + " of " + std::to_string(lines) + " lines)";
                }
            }
        }
    }
    if (!d.verbs.empty()) {
        int cell = left;
        const int vrow = l.bodyRow + l.bodyRows - 1;
        for (const NotesVerb& verb : d.verbs) {
            if (cell + len(verb.key) + len(verb.label) + 1 > left + width) {
                if (probe != nullptr) {
                    ++probe->droppedRows;  // LAYOUT PASS (P15+): the audit
                }
                break;
            }
            text(t, l, cell, vrow, verb.key, NotesInk::Key, a);
            cell += len(verb.key) + 1;
            text(t, l, cell, vrow, verb.label, NotesInk::Prose, a);
            cell += len(verb.label) + 3;
        }
    }
}

}  // namespace

void drawNotesPage(Framebuffer& target, const NotesView& view, std::string_view warning) {
    if (!view.open || view.alpha <= 0.0F) {
        return;
    }
    const NotesLayout l = notesLayout(target.width(), target.height());
    if (!l.usable) {
        return;
    }
    const float a = view.alpha;
    FrameStyle style;
    style.junction = Motif::Diamond;
    style.alpha = a;
    style.groundAlpha = kPageGroundAlpha;
    PanelFrame frame(target, l.bounds, l.metric, style);
    frame.addRule(1);
    frame.addRule(l.noteRow + 1);
    if (view.tab == NotesTab::Sheet) {
        if (view.sheetPage < 0) {
            frame.addDivider(l.sheetDividers[0], l.bodyRow, l.bodyRows);
            frame.addDivider(l.sheetDividers[1], l.bodyRow, l.bodyRows);
        }
    } else {
        frame.addDivider(l.dividerCell, l.bodyRow, l.bodyRows);
    }
    frame.draw();
    drawNotesStrip(target, l.bounds, l.metric, view.tab, view.prevKey, view.nextKey,
                   view.stripReadout, a);
    drawHeader(target, l, view, a);
    if (view.tab == NotesTab::Sheet) {
        drawSheet(target, l, view, a);
    } else {
        drawTable(target, l, view, a);
        drawDetail(target, l, view, a);
    }
    drawFoot(target, l, view, a, warning);
}

// ---------------------------------------------------------------------------
// the mouse
// ---------------------------------------------------------------------------

NotesHit notesHitAt(const NotesView& view, int px, int py) noexcept {
    NotesHit hit;
    const NotesLayout l = notesLayout(view.width, view.height);
    if (!view.open || !l.usable) {
        return hit;
    }
    if (const int tab = notesStripTabAt(l.bounds, l.metric, view.prevKey, view.nextKey, px, py);
        tab >= 0) {
        hit.kind = NotesHit::Kind::Tab;
        hit.index = tab;
        return hit;
    }
    if (view.tab == NotesTab::Map || px < l.interior.x || py < l.interior.y) {
        return hit;
    }
    const int cell = (px - l.interior.x) / l.metric.cellW();
    const int row = (py - l.interior.y) / l.metric.cellH();
    const int headerAt = (py - l.interior.y - l.headerDrop) / l.metric.cellH();
    if ((row == l.headerRow || headerAt == l.headerRow) && py >= l.interior.y &&
        !view.filters.empty()) {
        walkFilters(view, l.cells, [&](int i, int at, int w) {
            if (cell >= at && cell < at + w) {
                hit.kind = NotesHit::Kind::Filter;
                hit.index = i;
            }
        });
        return hit;
    }
    if (view.tab == NotesTab::Sheet || row < l.bodyRow || row >= l.bodyRow + l.bodyRows) {
        return hit;
    }
    const int cells = masterCells(l);
    if (cell < cells && !view.table.rows.empty()) {
        if (row == l.bodyRow) {
            const std::array<int, kNotesMaxColumns + 1> at = columnCells(view.table, cells);
            const int ncol =
                std::min(static_cast<int>(view.table.columns.size()), kNotesMaxColumns);
            for (int c = 0; c < ncol; ++c) {
                if (cell >= at[static_cast<std::size_t>(c)] &&
                    cell < at[static_cast<std::size_t>(c + 1)] &&
                    view.table.columns[static_cast<std::size_t>(c)].sortable) {
                    hit.kind = NotesHit::Kind::Column;
                    hit.index = c;
                }
            }
            return hit;
        }
        const int visible = notesVisibleRows(l);
        const int count = static_cast<int>(view.table.rows.size());
        const int index = notesScrollFor(view.table.cursor, count, visible) + row - l.bodyRow - 1;
        if (index >= 0 && index < count) {
            hit.kind = NotesHit::Kind::Row;
            hit.index = index;
        }
    }
    return hit;
}

// ---------------------------------------------------------------------------
// building helpers
// ---------------------------------------------------------------------------

namespace {
std::string notesFitWords(std::string_view text, int cells);
}  // namespace

std::string notesFit(std::string_view text, int cells) {
    std::string out = notesFitWords(text, cells);
    // LAYOUT PASS (P15+): a line shortened on purpose is still shortened --
    // the TEXT SIZE audit counts it with the cuts (hud.hpp's TextProbe).
    if (TextProbe* probe = textProbe(); probe != nullptr && out.size() < text.size()) {
        probe->cuts.emplace_back(text);
    }
    return out;
}

namespace {

std::string notesFitWords(std::string_view text, int cells) {
    // NEVER A CLIPPED WORD. A line too long is shortened on purpose, in the
    // order a clerk would: the leading THE goes, then the small words, then
    // the longest word is cut to a stem with a stop (MERCHANT -> MERCH.),
    // then whole words go from the end. Only a single word wider than the
    // room is cut, and then with the stop, never "..".
    std::string up;
    up.reserve(text.size());
    for (const char c : text) {
        up.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
    }
    if (cells <= 0) {
        return {};
    }
    if (static_cast<int>(up.size()) <= cells) {
        return up;
    }
    // Leading spaces are an indent, kept as they are.
    std::size_t lead = 0;
    while (lead < up.size() && up[lead] == ' ') {
        ++lead;
    }
    const std::string indent = up.substr(0, lead);
    std::vector<std::string> words;
    {
        std::string w;
        for (std::size_t i = lead; i < up.size(); ++i) {
            if (up[i] == ' ') {
                if (!w.empty()) {
                    words.push_back(w);
                    w.clear();
                }
            } else {
                w.push_back(up[i]);
            }
        }
        if (!w.empty()) {
            words.push_back(w);
        }
    }
    const auto joined = [&]() {
        std::string out = indent;
        for (std::size_t i = 0; i < words.size(); ++i) {
            if (i > 0) {
                out.push_back(' ');
            }
            out += words[i];
        }
        return out;
    };
    const auto fits = [&]() { return static_cast<int>(joined().size()) <= cells; };
    if (words.size() > 1 && words.front() == "THE") {
        words.erase(words.begin());
        if (fits()) {
            return joined();
        }
    }
    for (std::size_t i = words.size(); i-- > 1;) {
        const std::string& w = words[i];
        if (words.size() > 1 && (w == "OF" || w == "THE" || w == "AND" || w == "A" || w == "AN")) {
            words.erase(words.begin() + static_cast<std::ptrdiff_t>(i));
            if (fits()) {
                return joined();
            }
        }
    }
    // Cut the longest uncut word to a stem with a stop, as little as it takes.
    for (;;) {
        const int over = static_cast<int>(joined().size()) - cells;
        if (over <= 0) {
            return joined();
        }
        std::size_t pick = words.size();
        for (std::size_t i = 0; i < words.size(); ++i) {
            const std::string& w = words[i];
            if (w.size() > 4 && w.back() != '.' &&
                (pick == words.size() || w.size() > words[pick].size())) {
                pick = i;
            }
        }
        if (pick == words.size()) {
            break;
        }
        std::string& w = words[pick];
        const int keep = std::max(3, static_cast<int>(w.size()) - over - 1);
        w.resize(static_cast<std::size_t>(keep));
        w.push_back('.');
    }
    while (words.size() > 1 && !fits()) {
        words.pop_back();
    }
    std::string out = joined();
    if (static_cast<int>(out.size()) > cells) {
        out.resize(static_cast<std::size_t>(std::max(0, cells - 1)));
        while (!out.empty() && out.back() == ' ') {
            out.pop_back();
        }
        if (cells > 1) {
            out.push_back('.');
        }
    }
    return out;
}

}  // namespace

void notesWrap(std::vector<NotesLine>& out, std::string_view text, int cells, NotesInk ink,
               int indent) {
    const int width = std::max(8, cells - indent);
    std::string line;
    std::size_t i = 0;
    const auto flush = [&]() {
        while (!line.empty() && line.back() == ' ') {
            line.pop_back();
        }
        out.push_back(NotesLine{notesFit(line, width), ink, indent});
        line.clear();
    };
    while (i < text.size()) {
        if (text[i] == '\n') {
            flush();
            ++i;
            continue;
        }
        std::size_t end = i;
        while (end < text.size() && text[end] != ' ' && text[end] != '\n') {
            ++end;
        }
        // A number keeps its short unit on its own line: "300 S", "4 DRAMS"
        // never split as "300" / "S".
        if (end > i && std::isdigit(static_cast<unsigned char>(text[end - 1])) != 0 &&
            end + 1 < text.size() && text[end] == ' ') {
            std::size_t unit = end + 1;
            while (unit < text.size() && std::isalpha(static_cast<unsigned char>(text[unit])) != 0) {
                ++unit;
            }
            if (unit > end + 1 && unit - end - 1 <= 3) {
                end = unit;
            }
        }
        const std::string_view word = text.substr(i, end - i);
        const int need = static_cast<int>(line.size() + (line.empty() ? 0 : 1) + word.size());
        if (!line.empty() && need > width) {
            flush();
        }
        if (!line.empty()) {
            line.push_back(' ');
        }
        line.append(word);
        i = end;
        while (i < text.size() && text[i] == ' ') {
            ++i;
        }
    }
    if (!line.empty()) {
        flush();
    }
}

}  // namespace granadad::render
