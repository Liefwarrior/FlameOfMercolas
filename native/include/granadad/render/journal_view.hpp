#pragma once

// THE NOTES: five full-screen tabs on one key.
//
// Owner ruling R6 (docs/design/PHASE-15-HANDOFF.md): the four tiles retire and
// the book becomes five pages you flip with Q/E or the shoulders -- SHEET,
// PACK, GRIMOIRE, MAP, CASEBOOK. The world holds still while they're up.
//
// This file is the PURE half: the model a page is drawn from, the layout it
// is drawn into, the drawing, and the inverse of the drawing for the mouse.
// Session builds the model (session_notes.cpp) and keeps it until something
// it was built from changes, so a held page costs the frame some fills and
// glyphs and nothing else -- no strings built, nothing wrapped, nothing
// measured, nothing allocated. Every string in here is already upper-case and
// already cut to the cells it gets, because it was built for one window size.
//
// The look is the terminal-panel register every other page speaks
// (render/panel.hpp): near-black ground, rule-ink borders, amber for the
// thing you're on, green for numbers, and the five tabs sitting IN the top
// border like the index tabs cut into a ledger's edge.

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "granadad/render/framebuffer.hpp"
#include "granadad/render/panel.hpp"

namespace granadad::render {

// ---------------------------------------------------------------------------
// the five tabs
// ---------------------------------------------------------------------------

/// APPEND ONLY. The order is the strip's order, left to right.
enum class NotesTab : std::uint8_t {
    Sheet = 0,
    Pack = 1,
    Grimoire = 2,
    Map = 3,
    Casebook = 4,
};
inline constexpr int kNotesTabCount = 5;

/// "SHEET", "PACK", "GRIMOIRE", "MAP", "CASEBOOK" -- the game's own words.
[[nodiscard]] std::string_view notesTabName(NotesTab tab) noexcept;

/// The PACK's sub-tabs: the item categories, in the game's words.
inline constexpr int kPackFilterCount = 5;
[[nodiscard]] std::string_view packFilterName(int filter) noexcept;  // ALL ARMS WEAR REMEDIES ODDS

/// The GRIMOIRE's sub-tabs: by how a link reaches, then what's holding now.
inline constexpr int kGrimoireFilterCount = 5;
inline constexpr int kGrimoireFilterHeld = 4;
[[nodiscard]] std::string_view grimoireFilterName(int filter) noexcept;

/// The CASEBOOK's sub-tabs.
inline constexpr int kCaseFilterCount = 3;
inline constexpr int kCaseFilterOpen = 0;
inline constexpr int kCaseFilterClosed = 1;
inline constexpr int kCaseFilterLetters = 2;
[[nodiscard]] std::string_view caseFilterName(int filter) noexcept;
/// The narrow sheet's sub-tabs, one per column (kSheetWideCells).
[[nodiscard]] std::string_view sheetPageName(int page) noexcept;

/// How many sub-tabs a tab has. 0 for SHEET and MAP (the map keeps its own).
[[nodiscard]] int notesFilterCount(NotesTab tab) noexcept;

// ---------------------------------------------------------------------------
// ink
// ---------------------------------------------------------------------------

/// One colour per role, panel.hpp's table plus the three the notes need:
/// better/worse for a comparison and a drained attribute, and the parchment
/// a letter is written on.
enum class NotesInk : std::uint8_t {
    Prose = 0,
    Dim,
    Key,
    Number,
    Accent,
    Better,
    Worse,
    Parchment,
    Rule,
};
[[nodiscard]] Rgb notesInk(NotesInk ink) noexcept;

// ---------------------------------------------------------------------------
// the model
// ---------------------------------------------------------------------------

/// A key and what it does: "ENTER" "WEAR".
struct NotesVerb {
    std::string key;
    std::string label;
};

/// One line of text with its ink, cut to fit already.
struct NotesLine {
    std::string text;
    NotesInk ink = NotesInk::Prose;
    /// Cells in from the pane's left edge.
    int indent = 0;
};

/// A label and a value on one row, the value in its own column.
struct NotesFact {
    std::string label;
    std::string value;
    NotesInk ink = NotesInk::Number;
};

/// A column of a sortable table.
struct NotesColumn {
    std::string title;
    /// Cells wide. 0 = takes what the others leave (one per table).
    int cells = 0;
    bool right = false;
    bool sortable = false;
    /// LAYOUT PASS (P15+): set by notesSettleTable on a table too narrow to
    /// show it AND its names whole; the detail pane still says it.
    bool hidden = false;
};

inline constexpr int kNotesMaxColumns = 5;

/// One row of a table, its cells already cut to their columns.
struct NotesRow {
    std::array<std::string, kNotesMaxColumns> cells{};
    std::array<NotesInk, kNotesMaxColumns> inks{};
    /// Whatever the row stands for: an item index, a spell's grimoire index,
    /// a case's shelf index. The session reads it back on a verb.
    std::int32_t ref = -1;
    /// Equipped / readied / followed: the row's first column wears the
    /// accent's diamond.
    bool marked = false;
};

struct NotesTable {
    std::vector<NotesColumn> columns;
    std::vector<NotesRow> rows;
    int cursor = 0;
    int sortColumn = -1;
    bool sortDescending = false;
    /// What an empty list says instead, in its own words. Two lines.
    std::string empty;
    std::string emptyHint;
};

/// The right-hand pane: what the cursor is on, read closely.
struct NotesDetail {
    std::string title;
    std::string kind;
    /// A one-line warning above the prose (stolen goods, a dead end).
    std::string alert;
    std::vector<NotesLine> prose;
    std::vector<NotesFact> facts;
    /// The live comparison against what's in that slot now.
    std::string compareTitle;
    std::vector<NotesLine> compare;
    /// The CASEBOOK's stage log, oldest first; `logCursor` is the entry
    /// picked while the log has the keys (-1 when the list has them).
    std::vector<NotesLine> log;
    std::vector<std::int32_t> logRefs;
    std::vector<std::int32_t> logRows;  ///< first line of each entry, for the mouse
    int logCursor = -1;
    std::vector<NotesVerb> verbs;
};

/// One row of the SHEET.
struct NotesSheetRow {
    enum class Kind : std::uint8_t { Title, Bar, Fact, Line, Gap };
    Kind kind = Kind::Gap;
    std::string label;
    std::string value;
    /// A small dim word after the value: a governing attribute, "NEXT 40".
    std::string note;
    NotesInk labelInk = NotesInk::Prose;
    NotesInk valueInk = NotesInk::Number;
    NotesInk barInk = NotesInk::Number;
    std::int32_t filled = 0;
    std::int32_t total = 0;
};

inline constexpr int kSheetColumns = 3;
/// LAYOUT PASS (P15+): a sheet narrower than this (TEXT SIZE LARGE, the small
/// windows) cannot set its three columns side by side with their words
/// whole, so they become three sub-tabs, one column a page, the full width.
inline constexpr int kSheetWideCells = 64;

/// Everything one open page is drawn from. Built by the session for one
/// window size and kept until something it reads changes.
struct NotesView {
    bool open = false;
    float alpha = 1.0F;
    NotesTab tab = NotesTab::Sheet;
    int width = 0;
    int height = 0;

    /// The strip's two keycaps, "Q"/"E" or "LB"/"RB".
    std::string prevKey;
    std::string nextKey;
    /// Right end of the top border.
    std::string stripReadout;

    /// The header row: sub-tabs (empty for none) and a readout on the right.
    std::vector<std::string> filters;
    int filter = 0;
    std::string filterPrevKey;
    std::string filterNextKey;
    std::string readout;
    /// The header's left words when there are no sub-tabs (SHEET).
    std::string heading;

    /// SHEET: three columns of rows.
    std::array<std::vector<NotesSheetRow>, kSheetColumns> sheet{};
    /// SHEET, narrow: the one column this page shows across the full width;
    /// -1 sets all three side by side.
    int sheetPage = -1;
    /// PACK, GRIMOIRE, CASEBOOK: a list on the left, its subject on the right.
    NotesTable table;
    NotesDetail detail;
    /// True when the log (not the list) has the keys -- CASEBOOK only.
    bool logFocus = false;

    /// The answer to the last thing done on this page.
    std::string note;
    NotesInk noteInk = NotesInk::Accent;
    /// The foot: the page's verbs, and the way out on the right.
    std::vector<NotesVerb> foot;
    NotesVerb close;
};

// ---------------------------------------------------------------------------
// layout
// ---------------------------------------------------------------------------

/// Where everything goes, for one window. The bounds are the map page's own
/// (the whole window on the cell grid), so the strip doesn't move a pixel
/// when Q walks from GRIMOIRE onto MAP.
struct NotesLayout {
    bool usable = false;
    PanelMetric metric{};
    PanelRect bounds{};
    PanelRect interior{};
    int cells = 0;  ///< interior cells across
    int rows = 0;   ///< interior rows down
    int headerRow = 0;
    /// ROUND 5 (the director, again): the header row's words and fills sit
    /// this many pixels below its grid row -- a plate gutter clear of the lit
    /// strip tab above it, so CASEBOOK's fill and OPEN's never read as one.
    /// The row under it is the header's rule, which has the room.
    int headerDrop = 0;
    int bodyRow = 2;
    int bodyRows = 0;
    int noteRow = 0;
    int footRow = 0;
    /// The list | subject split, in interior cells. The list takes
    /// [0, dividerCell), the subject [dividerCell + 2, cells).
    int dividerCell = 0;
    PanelRect master{};
    PanelRect detail{};
    /// SHEET's three columns.
    std::array<PanelRect, kSheetColumns> sheet{};
    std::array<int, kSheetColumns - 1> sheetDividers{};
};

[[nodiscard]] NotesLayout notesLayout(int frameWidth, int frameHeight) noexcept;
/// Whether the sheet at this layout goes a column a page (kSheetWideCells).
[[nodiscard]] bool notesSheetPaged(const NotesLayout& layout) noexcept;
/// The rectangle a paged sheet's one column fills: the three panes' span.
[[nodiscard]] PanelRect notesSheetPageRect(const NotesLayout& layout) noexcept;

/// The cells a table's free column gets once the fixed ones are paid for.
[[nodiscard]] int notesFreeColumnCells(const std::vector<NotesColumn>& columns,
                                       int masterCells) noexcept;

/// LAYOUT PASS (P15+): what a builder passes notesFit for the free column, so
/// the name stays whole until notesSettleTable has looked at the table.
inline constexpr int kNotesUncut = 1000;

/// A NARROW TABLE KEEPS ITS NAMES WHOLE (TEXT SIZE LARGE, the smallest
/// windows). While the free column is narrower than the longest name in it,
/// the right-most column still showing is hidden -- a number the detail pane
/// repeats beats a name cut to its stem. Then the names are fitted, which
/// cuts nothing unless every other column has already gone.
void notesSettleTable(NotesTable& table, int masterCells);
/// The detail pane's width in cells (what prose is wrapped to).
[[nodiscard]] int notesDetailCells(const NotesLayout& layout) noexcept;
/// How many table rows show under the column heads.
[[nodiscard]] int notesVisibleRows(const NotesLayout& layout) noexcept;
/// The first row drawn: the cursor kept in the middle third, never past the
/// ends. Stateless, so the draw and the mouse always agree.
[[nodiscard]] int notesScrollFor(int cursor, int count, int visible) noexcept;

// ---------------------------------------------------------------------------
// drawing
// ---------------------------------------------------------------------------

/// The five tabs cut into a frame's top border: ground over the rule where
/// they sit, the current one an inverted amber fill, the two keycaps either
/// side. Drawn over whatever page is up, the map included.
void drawNotesStrip(Framebuffer& target, const PanelRect& bounds, const PanelMetric& metric,
                    NotesTab current, std::string_view prevKey, std::string_view nextKey,
                    std::string_view readout, float alpha);

/// Which tab of the strip a pixel lands on, or -1. The inverse of the draw.
[[nodiscard]] int notesStripTabAt(const PanelRect& bounds, const PanelMetric& metric,
                                  std::string_view prevKey, std::string_view nextKey, int px,
                                  int py) noexcept;

/// A whole page (not MAP): frame, strip, header, body, note, foot. A
/// `warning` (the house's, already shouted) takes the note row for the frame.
void drawNotesPage(Framebuffer& target, const NotesView& view, std::string_view warning = {});

// ---------------------------------------------------------------------------
// the mouse
// ---------------------------------------------------------------------------

struct NotesHit {
    enum class Kind : std::uint8_t { None, Tab, Filter, Column, Row, LogEntry, Verb };
    Kind kind = Kind::None;
    int index = -1;
};

/// What a pixel of a drawn page is: a tab, a sub-tab, a sortable column head,
/// a list row, a log entry. The inverse of drawNotesPage, walked the same way.
[[nodiscard]] NotesHit notesHitAt(const NotesView& view, int px, int py) noexcept;

// ---------------------------------------------------------------------------
// building helpers (pure, so tests can pin them)
// ---------------------------------------------------------------------------

/// Cuts a line to `cells`, marking the cut with "..". Upper-cases it.
[[nodiscard]] std::string notesFit(std::string_view text, int cells);
/// Word-wraps prose to `cells`, upper-cased, each line in `ink`.
void notesWrap(std::vector<NotesLine>& out, std::string_view text, int cells, NotesInk ink,
               int indent = 0);

}  // namespace granadad::render
