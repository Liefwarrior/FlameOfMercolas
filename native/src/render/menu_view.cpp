#include "granadad/render/menu_view.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "granadad/render/hud.hpp"
#include "granadad/render/panel.hpp"

namespace granadad::render {

namespace {

/// THE LETTERS TILE'S OWN ACCENT -- the "parchment-style panel" out of this
/// engine's pixel-ink vocabulary (DialogueViewState::letter's own header), the
/// identical value the old drawing used for an open letter's body. The tile's
/// badge and its selection fill take it too, because the reference fills a row
/// in the ENTITY'S own accent and this tile's entity is paper.
constexpr Rgb kParchmentInk{0.86F, 0.74F, 0.52F};

/// A warning routed into the Journal tile (Session's own choice of landing
/// site -- see the drawMenuTiles call site) outranks the tile's epithet for
/// its row. The same orange casebook_page.cpp already prints an alert in, so
/// a bouncer sounds like one bouncer on both surfaces.
constexpr Rgb kAlertInk{0.90F, 0.52F, 0.30F};

/// The rows that print no digit: the headings and, round 5, the plain
/// read-only rows (DialogueViewState::unkeyedRows), sorted for the pager.
[[nodiscard]] std::vector<int> unkeyedOf(const DialogueViewState& view) {
    if (view.unkeyedRows.empty()) {
        return view.headerRows;
    }
    std::vector<int> all = view.headerRows;
    all.insert(all.end(), view.unkeyedRows.begin(), view.unkeyedRows.end());
    std::sort(all.begin(), all.end());
    return all;
}

/// WHERE A SCREEN STARTS, in absolute rows. Every screen but the last starts
/// at screen * perScreen; THE LAST IS ANCHORED TO THE LIST'S END, a full
/// screen of the tail rather than its stub -- PHASE 9 ROUND 3: the
/// character sheet's last screen opened on HANDS, three rows into the worn
/// block, with the block's top on the screen before it; anchored at the end
/// the whole block, the load and the carried rows read together. One copy,
/// three callers (the paginator, the drawing, the pointer pass), so the
/// rows drawn and the rows clicked cannot disagree.
[[nodiscard]] int menuTileScreenFirst(int screen, int screens, int total, int perScreen) {
    if (screens > 1 && screen == screens - 1) {
        return std::max(0, total - perScreen);
    }
    return screen * perScreen;
}

/// The rect covering content rows [first, first + count) of a pane -- the
/// same arithmetic PanelFrame::band does for the frame's own interior,
/// re-done here because a tile pane is a slice of that interior with its own
/// row 0.
[[nodiscard]] PanelRect rowBand(const PanelRect& pane, const PanelMetric& metric, int first,
                                int count) {
    const int rows = metric.rowsIn(pane.h);
    const int start = std::clamp(first, 0, rows);
    const int end = std::clamp(first + count, start, rows);
    return PanelRect{pane.x, pane.y + metric.heightOf(start), pane.w,
                     metric.heightOf(end - start)};
}

/// The Journal tile's prose: the entry (or the hook, or the ward's nerve) as
/// up to two wrapped rows with the cut MARKED -- the convention this file has
/// always kept, "a label that stops in the middle of a word reads as a
/// rendering bug" -- and then the dateline/cross-reference as a single
/// `•` bulleted row, clipped out loud by clipLabel. The bullet is the
/// reference's own hierarchy: the sentence is flavour, the dateline is the
/// mechanical record under it.
///
/// Returns the row after the last one drawn.
[[nodiscard]] int drawJournalProse(Framebuffer& target, const PanelRect& pane,
                                   const PanelMetric& metric, const DialogueViewState& view,
                                   int row, const Rgb& accent, float fade) {
    const PanelInk& ink = panelInk();
    const int paneRows = metric.rowsIn(pane.h);
    const std::size_t cols = static_cast<std::size_t>(std::max(4, metric.cellsIn(pane.w)));
    if (!view.line.empty()) {
        const std::vector<std::string> lines = wrapText(view.line, cols);
        constexpr int kLineRows = 2;
        for (int i = 0; i < static_cast<int>(lines.size()) && i < kLineRows && row < paneRows;
             ++i) {
            std::string text = lines[static_cast<std::size_t>(i)];
            if (i == kLineRows - 1 && static_cast<int>(lines.size()) > kLineRows) {
                // Marks the cut rather than silently dropping the rest -- the
                // same rule clipLabel() and the speech reveal both keep.
                while (!text.empty() && text.size() + 3 > cols) {
                    text.pop_back();
                }
                text += "...";
                if (TextProbe* probe = textProbe(); probe != nullptr) {
                    probe->cuts.push_back(text);  // LAYOUT PASS (P15+): the audit
                }
            }
            drawCellText(target, pane, metric, 0, row, text, ink.prose, 0.92F * fade);
            ++row;
        }
    }
    if (!view.caseRef.empty() && row < paneRows) {
        drawMotif(target, pane.x, pane.y + metric.heightOf(row), Motif::Dot, accent, 0.90F * fade,
                  metric.scale);
        drawCellText(target, pane, metric, 2, row,
                     clipLabel(view.caseRef,
                               static_cast<std::size_t>(std::max(1, metric.cellsIn(pane.w) - 2))),
                     ink.dim, 0.85F * fade);
        ++row;
    }
    return row;
}

/// An open letter's wrapped, paged body -- a DOCUMENT in somebody else's hand,
/// parchment-toned, paged by the rows THIS pane actually holds at THIS window
/// size (Session has no window to wrap against; see
/// DialogueViewState::letterLines). `view.page` is clamped into the range the
/// wrap produces, which is why Session may increment it blind.
///
/// The foot keeps its `0` -- unlike a title list's MORE marker below, the 0
/// key really does turn an open letter's page (session.cpp increments
/// lettersBodyPage_ on it), so the printed key is the key that works.
void drawLetterPane(Framebuffer& target, const PanelRect& pane, const PanelMetric& metric,
                    const DialogueViewState& view, int row, float fade) {
    const int paneRows = metric.rowsIn(pane.h);
    const std::size_t cols = static_cast<std::size_t>(std::max(4, metric.cellsIn(pane.w)));
    std::vector<std::string> all;
    for (const std::string& paragraph : view.letterLines) {
        if (paragraph.empty()) {
            all.emplace_back();
            continue;
        }
        for (std::string& line : wrapText(paragraph, cols)) {
            all.push_back(std::move(line));
        }
    }
    // The last row is the foot's whether or not there is a page to turn, so
    // the body never gains a row when the foot goes -- geometry holds.
    const int rowsAvail = std::max(1, paneRows - row - 1);
    const int pages =
        std::max(1, (static_cast<int>(all.size()) + rowsAvail - 1) / rowsAvail);
    const int page = std::clamp(view.page, 0, pages - 1);
    const std::size_t first = static_cast<std::size_t>(page) * static_cast<std::size_t>(rowsAvail);
    for (std::size_t i = first; i < all.size() && i < first + static_cast<std::size_t>(rowsAvail);
         ++i) {
        drawCellText(target, pane, metric, 0, row, all[i], kParchmentInk, 0.92F * fade);
        ++row;
    }
    if (pages > 1) {
        drawCellText(target, pane, metric, 0, paneRows - 1,
                     "0 MORE (" + std::to_string(page + 1) + "/" + std::to_string(pages) + ")",
                     kParchmentInk, 0.62F * fade);
    }
}

/// WHERE A TILE'S LIST STARTS, in pane rows -- the row spend drawTile makes
/// before it reaches its list: the badge (row 0), the epithet's row (spent
/// whether or not one prints), the Journal's prose (up to two wrapped rows of
/// `line`, then the `•` dateline row -- drawJournalProse's own clamps), and
/// the row of air over the list. THE POINTER PASS'S half of drawTile's walk:
/// menuTileHitAtPixel inverts the list against this, and a case in
/// test_menu_view.cpp pins the two against the drawn cursor row so they
/// cannot drift apart silently.
[[nodiscard]] int tileListStartRow(const DialogueViewState& view, int paneRows, int paneCells,
                                   bool journal) {
    int row = 2;
    if (journal) {
        const std::size_t cols = static_cast<std::size_t>(std::max(4, paneCells));
        if (!view.line.empty()) {
            constexpr int kLineRows = 2;
            const int lines = static_cast<int>(wrapText(view.line, cols).size());
            row += std::max(0, std::min({lines, kLineRows, paneRows - row}));
        }
        if (!view.caseRef.empty() && row < paneRows) {
            ++row;
        }
    }
    // One row of air between the header (or the prose) and the list.
    return row + 1;
}

/// The whole-list plan drawTile draws its rows against -- synthetic one-digit
/// keys, one column, the shared gutter. One function, two callers (the
/// drawing and the hit-test), so the fill and the click cannot disagree about
/// a row's pixels.
[[nodiscard]] OptionListPlan tileListPlan(const std::vector<std::string>& topics,
                                          const PanelRect& listRect, const PanelMetric& metric) {
    std::vector<PanelOption> whole;
    whole.reserve(topics.size());
    for (const std::string& topic : topics) {
        PanelOption option;
        option.key = "1";
        option.label = topic;
        whole.push_back(std::move(option));
    }
    OptionListStyle style;
    style.maxColumns = 1;
    style.gutterCells = 2;
    style.minRows = 0;
    style.alignValues = true;
    style.showKeys = true;
    return planOptionList(whole, listRect, metric, style);
}

/// ONE TILE, in the register. The pane is a slice of the SHARED frame's
/// interior -- the frame itself (rules, edges, dividers, junctions) is drawn
/// once by drawMenuTiles; this draws only content.
///
///   row 0    the subject badge -- the speaker knocked out of an inverted
///            accent fill, brightest on the focused tile (`focusAmount` eases
///            it, the job the old hairline border's thickness lerp did), with
///            the state word (`OPEN`/`CLOSED`) right-aligned a cell off the
///            frame edge, the reference's own "subject then status".
///   row 1    the epithet, dim -- or a routed alert, which outranks it.
///   row 2    air (spent by the Journal's prose instead, which is its own
///            separation).
///   then     the list, paged by the pane (menuTilePageFor), selection an
///            INVERTED FILL in the tile's accent -- never an arrow -- full on
///            the focused tile and dim-but-present on the others, so an
///            unfocused tile still shows where its cursor sat.
///   then     the empty-state sentence, in room the rows did not want, and a
///            stippled field under whatever is left -- emptiness textured,
///            not blank.
/// HOW MUCH OF ITSELF A TILE SHOWS (UI-EA-SPEC 1.6) -- the Law of Earned Text
/// applied to the hub: the FOCUSED tile is the real surface (its list, its
/// prose); an unfocused tile is a SUMMARY -- badge, epithet, the picked row
/// and a `+N` count -- because its forty rows are not news until you turn to
/// them; and in READING MODE (a letter open) every other tile collapses to a
/// CHIP, its one-word badge, so the letter has the room and the quiet.
enum class TileMode : std::uint8_t { Full, Summary, Chip };

void drawTile(Framebuffer& target, const PanelRect& pane, const PanelMetric& metric,
              const DialogueViewState& view, bool focused, float focusAmount, float fade,
              bool journal, const Rgb& accent, TileMode mode) {
    const PanelInk& ink = panelInk();
    const int paneRows = metric.rowsIn(pane.h);
    const int paneCells = metric.cellsIn(pane.w);
    if (!view.open || paneRows < 4 || paneCells < 8) {
        return;
    }
    const float amount = std::clamp(focusAmount, 0.0F, 1.0F);

    // --- row 0: the badge ---------------------------------------------------
    if (!view.speaker.empty()) {
        const std::string name =
            clipLabel(view.speaker, static_cast<std::size_t>(std::max(1, paneCells - 2)));
        const int badge = static_cast<int>(name.size()) + 2;
        drawInvertedFill(target, pane, metric, 0, 0, badge, accent,
                         (0.18F + 0.74F * amount) * fade);
        if (amount >= 0.5F) {
            drawCellTextKnockout(target, pane, metric, 1, 0, name, ink.knockout, fade);
        } else {
            drawCellText(target, pane, metric, 1, 0, name, accent, 0.95F * fade);
        }
        // A cell of air off the frame's own edge -- a value flush against the
        // border reads as punctuated by the `|`/`!` flicker.
        if (mode != TileMode::Chip && !view.attitude.empty() &&
            badge + static_cast<int>(view.attitude.size()) + 3 <= paneCells) {
            drawCellTextRight(target, pane, metric, 1, 0, view.attitude, ink.dim, 0.85F * fade);
        }
    }
    // A CHIP IS ITS BADGE -- reading mode's collapsed form. An alert still
    // outranks the quiet: a bouncer does not wait for you to finish a letter.
    if (mode == TileMode::Chip) {
        if (!view.alert.empty()) {
            drawCellText(target, pane, metric, 0, 1,
                         clipLabel(view.alert, static_cast<std::size_t>(paneCells)), kAlertInk,
                         fade);
        }
        return;
    }

    // --- row 1: the epithet, or a warning, which outranks it ----------------
    int row = 1;
    if (!view.alert.empty()) {
        drawCellText(target, pane, metric, 0, row,
                     clipLabel(view.alert, static_cast<std::size_t>(paneCells)), kAlertInk, fade);
    } else if (!view.epithet.empty()) {
        // KITFIX LANE. ONE CELL OF AIR OFF THE TILE'S OWN EDGE -- the
        // identical reason panes[0]'s right-aligned state word and the
        // casebook's own header readout already leave one (drawCellTextRight
        // callers throughout this vocabulary): a value flush against the
        // divider reads as punctuated by the `|`/`!` flicker between tiles
        // rather than as a row that ended on purpose. Every other row here
        // (the badge's attitude, the list's own value column) already
        // reserves this cell; the epithet was the one row still clipped to
        // the bare pane width, so a long enough one (a reputation title, a
        // held-goods verb string) could butt the tile's own border.
        drawCellText(target, pane, metric, 0, row,
                     clipLabel(view.epithet, static_cast<std::size_t>(std::max(1, paneCells - 1))),
                     ink.dim, 0.85F * fade);
    }
    ++row;

    // --- the letter branch: a document, not a menu --------------------------
    if (view.letter) {
        drawLetterPane(target, pane, metric, view, row, fade);
        return;
    }

    // --- the summary form: what an unfocused tile earns ---------------------
    // The picked row (the active lead, the newest-read letter, wherever the
    // tile's own cursor sat) in the tile's accent, and `+N` for the rest --
    // count and headline, no wall. The full list waits for focus.
    if (mode == TileMode::Summary) {
        ++row;
        const int count = static_cast<int>(view.topics.size());
        if (count > 0 && row < paneRows) {
            const int at = std::clamp(view.cursor, 0, count - 1);
            drawCellText(target, pane, metric, 0, row,
                         clipLabel(view.topics[static_cast<std::size_t>(at)],
                                   static_cast<std::size_t>(std::max(1, paneCells - 4))),
                         accent, 0.95F * fade);
            if (count > 1) {
                drawCellTextRight(target, pane, metric, 1, row, "+" + std::to_string(count - 1),
                                  ink.dim, 0.85F * fade);
            }
            ++row;
        } else if (count == 0 && !view.emptyLine.empty() && row < paneRows) {
            // An empty tile's summary IS its empty state -- worded, six words
            // or fewer, so a fresh hub still says what each pane is for.
            const PanelRect say = rowBand(pane, metric, row, std::max(1, paneRows - row - 1));
            const std::vector<PanelLine> lines{
                PanelLine{Bullet::None, "", view.emptyLine, InkRole::Dim, accent}};
            row += drawProse(target, say, metric, lines, fade);
        }
        const int spare = paneRows - row - 1;
        if (spare >= 3) {
            drawStipple(target, rowBand(pane, metric, row + 1, spare - 1), metric, ink.rule,
                        kPaneStippleAlpha * fade);
        }
        return;
    }

    if (journal) {
        row = drawJournalProse(target, pane, metric, view, row, accent, fade);
    }
    // One row of air between the header (or the prose) and the list.
    ++row;

    // --- the list, paged by the pane ----------------------------------------
    const int capacity = paneRows - row;
    if (capacity <= 0) {
        return;
    }
    const MenuTilePage page =
        menuTilePageFor(view.topics, view.page, view.cursor, capacity, unkeyedOf(view));
    const PanelRect listRect = rowBand(pane, metric, row, capacity);
    int used = 0;
    if (!page.rows.empty()) {
        std::vector<PanelOption> options;
        options.reserve(page.rows.size());
        // The absolute index of the screen's first row, menuTilePageFor's own
        // arithmetic (one row of the pane goes to the MORE foot when it shows).
        const int perScreen = page.more ? std::max(1, capacity - 1) : capacity;
        const int firstRow = menuTileScreenFirst(page.screen, page.screens,
                                                 static_cast<int>(view.topics.size()), perScreen);
        int rowAt = 0;
        for (const MenuTileRow& tileRow : page.rows) {
            PanelOption option;
            option.key = tileRow.key;
            option.label = tileRow.label;
            option.accent = accent;
            // A group heading is a note, not a choice: no number, no fill.
            const int absolute = firstRow + rowAt;
            bool subHeading = false;
            if (std::find(view.headerRows.begin(), view.headerRows.end(), absolute) !=
                view.headerRows.end()) {
                option.key.clear();
                option.selectable = false;
                // PHASE 9 ROUND 3: TWO RANKS OF HEADING. A heading that opens
                // the list, or that follows a blank row (an empty heading,
                // the pack's air between WORN and CARRIED), is a SECTION and
                // takes the tile's accent; a heading inside a section (the
                // CARRIED block's WEAPONS, GEAR, ...) is a GROUP and takes the
                // dim ink, one notch under the rows it heads. Read off the
                // list's own shape (Session::packRows lays it), so the view
                // needs no second list of indices.
                subHeading = absolute > 0 &&
                             !view.topics[static_cast<std::size_t>(absolute - 1)].empty();
            }
            ++rowAt;
            // AN UNFOCUSED TILE STILL SHOWS WHERE ITS CURSOR SAT -- the
            // picked label takes the accent while the fill under it is dim,
            // so state moves the whole row together and nothing is dropped.
            option.labelTakesAccent = tileRow.picked && !focused;
            // PHASE 9: A HEADING IS AN INK STEP. Dim grey sat one notch under
            // the rows it heads and the list read as one block; a heading in
            // the tile's own accent (never filled, never numbered) breaks the
            // pack into WORN / CARRIED / the groups at a glance.
            if (!option.selectable) {
                option.labelTakesAccent = true;
                if (subHeading) {
                    option.accent = ink.dim;
                }
            }
            options.push_back(std::move(option));
        }
        // PLANNED AGAINST THE WHOLE LIST, drawn against the page -- panel.hpp's
        // own instruction, so the fill's width and the label column are sized
        // for the widest row that EXISTS and do not jump when the screen
        // turns. The synthetic keys only carry the key column's width, which
        // is one digit on every screen. tileListPlan is the one copy of this
        // plan; menuTileHitAtPixel inverts against the same call.
        const OptionListPlan plan = tileListPlan(view.topics, listRect, metric);
        // PHASE 15 G1: A ROW'S NOTE GOES WHOLE OR NOT AT ALL. Two spaces
        // part a row's head from its note ("HEAVY ARMS LV 15  42 TO NEXT"),
        // and in a narrow tile some rows fit and some cut mid-note, so the
        // sheet read ragged ("42 TO.."). A row that will not fit loses its
        // note instead, as long as the head then fits; anything else is
        // clipped as before.
        for (PanelOption& option : options) {
            const auto room = static_cast<std::size_t>(std::max(0, plan.labelCells));
            if (option.label.size() <= room) {
                continue;
            }
            const std::size_t note = option.label.rfind("  ");
            if (note != std::string::npos && note > 0 && note <= room) {
                // R3-PLAY (D11): UNLESS THE NOTE IS THE ROW. A worn slot reads
                // "TRINKET   RING OF ILLUSION" -- the slot word is the head
                // and the THING is the note, so dropping the note left a
                // bare TRINKET. The note goes only when the head carries the
                // row: columns of its own, or at least as long as the note.
                std::size_t headEnd = note;
                while (headEnd > 0 && option.label[headEnd - 1] == ' ') {
                    --headEnd;
                }
                std::size_t noteStart = note;
                while (noteStart < option.label.size() && option.label[noteStart] == ' ') {
                    ++noteStart;
                }
                const bool headHasColumns =
                    option.label.find("  ") < headEnd;  // a part of its own before the note
                if (headHasColumns || headEnd >= option.label.size() - noteStart) {
                    option.label.resize(note);
                    continue;
                }
                // Otherwise the gap closes up -- "TRINKET RING OF ILLUSION" --
                // and the row keeps its thing if that fits; past that it's
                // clipped as before.
                std::string squeezed;
                squeezed.reserve(option.label.size());
                for (const char c : option.label) {
                    if (c == ' ' && !squeezed.empty() && squeezed.back() == ' ') {
                        continue;
                    }
                    squeezed.push_back(c);
                }
                if (squeezed.size() <= room) {
                    option.label = std::move(squeezed);
                }
            }
        }
        if (page.selected >= 0 && !focused) {
            // The dim fill, exactly the 0.20 the pre-conversion drawing used
            // for the same statement.
            drawInvertedFill(target, listRect, metric, 0, page.selected, plan.columnCells, accent,
                             0.20F * fade);
        }
        drawOptionListPlanned(target, listRect, metric, options, focused ? page.selected : -1,
                              plan, fade);
        used = static_cast<int>(page.rows.size());
        if (page.more) {
            // NO PRINTED KEY, deliberately -- the 0 key steps Session's
            // nine-topic windows, not these pane-sized screens, and a printed
            // key that does something adjacent to what it says is worse than
            // an unkeyed marker. The cursor pages this list: the screen shown
            // follows it. Same unkeyed shape casebook_page.cpp's own MORE
            // indicator settled on.
            //
            // KITFIX LANE. CLIPPED TO THE TILE, WHICH drawCellText ITSELF
            // NEVER DOES -- a capture at a narrow tile column (three tiles
            // across a modest window) showed "MORE (3/3)" running straight
            // through the divider and into the next tile's own text, because
            // every OTHER row on this pane goes through clipLabel/clipToWidth
            // and this one was the row that did not. paneCells is the tile's
            // own width in cells; the mark stays whole (clipLabel's own
            // three-glyph floor) well inside it at any width this pane draws.
            drawCellText(target, listRect, metric, 0, capacity - 1,
                         clipLabel("MORE (" + std::to_string(page.screen + 1) + "/" +
                                       std::to_string(page.screens) + ")",
                                   static_cast<std::size_t>(std::max(1, paneCells))),
                         ink.dim, 0.75F * fade);
            used = capacity;
        }
    }

    // --- the empty state, in room the rows did not want ----------------------
    // A blank row above the note, whether or not there were rows -- a tile
    // with nothing in it is the one that needs the gap most, or the note
    // reads as a third line of the header. Two whole rows spare or nothing,
    // the same anti-clutter rule the pre-conversion drawing kept.
    int spare = capacity - used;
    if (!view.emptyLine.empty() && spare >= 2) {
        const PanelRect say = rowBand(pane, metric, row + used + 1, spare - 1);
        const std::vector<PanelLine> lines{
            PanelLine{Bullet::None, "", view.emptyLine, InkRole::Dim, accent}};
        used += 1 + drawProse(target, say, metric, lines, fade);
        spare = capacity - used;
    }

    // --- deliberate emptiness, textured --------------------------------------
    if (spare >= 3) {
        drawStipple(target, rowBand(pane, metric, row + used + 1, spare - 1), metric, ink.rule,
                    kPaneStippleAlpha * fade);
    }
}

/// THE INSPECT PANE, in the register. Row 0 the badge (the thing's name knocked
/// out of an accent fill, the group right-aligned), row 1 a warning if there
/// is one (the Journal tile's own alert orange), then the prose, then the
/// numbers in two columns, and the verbs on the last row. Rows the pane does
/// not have are dropped from the bottom of the prose and the facts, never the
/// foot: the keys are the part a player cannot guess.
void drawInspectPane(Framebuffer& target, const PanelRect& pane, const PanelMetric& metric,
                     const InspectPane& view, float fade, const Rgb& accent) {
    const PanelInk& ink = panelInk();
    const int paneRows = metric.rowsIn(pane.h);
    const int paneCells = metric.cellsIn(pane.w);
    if (!view.open || paneRows < 6 || paneCells < 16) {
        return;
    }
    const std::string name =
        clipLabel(view.title, static_cast<std::size_t>(std::max(1, paneCells - 2)));
    const int badge = static_cast<int>(name.size()) + 2;
    drawInvertedFill(target, pane, metric, 0, 0, badge, accent, 0.92F * fade);
    drawCellTextKnockout(target, pane, metric, 1, 0, name, ink.knockout, fade);
    if (!view.kind.empty() && badge + static_cast<int>(view.kind.size()) + 3 <= paneCells) {
        drawCellTextRight(target, pane, metric, 1, 0, view.kind, ink.dim, 0.85F * fade);
    }
    const int footRow = paneRows - 1;
    // PHASE 9 -- THE COMPARISON SITS ON THE FOOT'S SHOULDERS: the rows just
    // over the air above the keys, reserved before the prose is laid out, so
    // a long description can push the facts off the pane but never the
    // answer to "is this better than what I have on". The pane's own floor
    // (six rows) keeps the badge, the alert and the foot whatever it holds.
    const int compareRows =
        std::min(static_cast<int>(view.compare.size()), std::max(0, paneRows - 6));
    const int compareTop = footRow - 1 - compareRows;
    const int bodyLimit = compareRows > 0 ? compareTop - 1 : footRow - 1;
    int row = 1;
    if (!view.alert.empty()) {
        drawCellText(target, pane, metric, 0, row,
                     clipLabel(view.alert, static_cast<std::size_t>(std::max(1, paneCells - 1))),
                     kAlertInk, fade);
    }
    ++row;
    ++row;  // air
    const std::size_t cols = static_cast<std::size_t>(std::max(8, paneCells - 2));
    if (!view.prose.empty()) {
        for (const std::string& line : wrapText(view.prose, cols)) {
            if (row >= bodyLimit) {
                break;
            }
            drawCellText(target, pane, metric, 0, row, line, ink.prose, 0.92F * fade);
            ++row;
        }
        ++row;  // air
    }
    for (int i = 0; i < compareRows; ++i) {
        const std::size_t at = static_cast<std::size_t>(i);
        const std::string& line = view.compare[at];
        // THE COLOUR IS THE VERDICT: better in the numbers' own green, worse
        // -- and whatever the press takes off -- in the alert's ink, a
        // sideways change in plain prose ink, so the eye reads "is this
        // better" before it reads a digit.
        const InspectPane::Tone tone =
            at < view.compareTone.size() ? view.compareTone[at] : InspectPane::Tone::Plain;
        Rgb lineInk = ink.prose;
        switch (tone) {
            case InspectPane::Tone::Plain:
                lineInk = ink.prose;
                break;
            case InspectPane::Tone::Better:
                lineInk = ink.number;
                break;
            case InspectPane::Tone::Worse:
                lineInk = kAlertInk;
                break;
        }
        drawCellText(target, pane, metric, 0, compareTop + i,
                     clipLabel(line, static_cast<std::size_t>(std::max(1, paneCells - 1))),
                     lineInk, 0.95F * fade);
    }
    std::size_t labelWidth = 0;
    for (const InspectFact& fact : view.facts) {
        labelWidth = std::max(labelWidth, fact.label.size());
    }
    for (const InspectFact& fact : view.facts) {
        if (row >= bodyLimit) {
            break;
        }
        drawCellText(target, pane, metric, 0, row, fact.label, ink.dim, 0.85F * fade);
        drawCellText(target, pane, metric, static_cast<int>(labelWidth) + 2, row,
                     clipLabel(fact.value, static_cast<std::size_t>(std::max(
                                               1, paneCells - static_cast<int>(labelWidth) - 3))),
                     ink.number, 0.95F * fade);
        ++row;
    }
    int cell = 0;
    for (const InspectVerb& verb : view.verbs) {
        const int width = static_cast<int>(verb.key.size() + 1 + verb.label.size());
        if (cell + width > paneCells - 1) {
            break;
        }
        drawCellText(target, pane, metric, cell, footRow, verb.key, accent, 0.95F * fade);
        drawCellText(target, pane, metric, cell + static_cast<int>(verb.key.size()) + 1, footRow,
                     verb.label, ink.dim, 0.85F * fade);
        cell += width + 3;
    }
}

}  // namespace

MenuTileHit menuTileHitAtPixel(const MenuTileState& state, int width, int height, int px,
                               int py) {
    MenuTileHit hit;
    if (!state.open) {
        return hit;
    }
    const MenuTileLayout comp = menuTileLayout(width, height);
    if (!comp.usable) {
        return hit;
    }
    struct Pane {
        int tile;
        const PanelRect* rect;
        const DialogueViewState* view;
        bool journal;
    };
    const Pane panes[] = {
        Pane{kMenuFocusCharacter, &comp.character, &state.character, false},
        Pane{kMenuFocusMap, &comp.map, &state.map, false},
        Pane{kMenuFocusLetters, &comp.letters, &state.letters, false},
        Pane{kMenuFocusJournal, &comp.journal, &state.journal, true},
    };
    const bool inspecting = state.inspect.open && state.focus == kMenuFocusCharacter;
    for (const Pane& pane : panes) {
        if (inspecting && (pane.tile == kMenuFocusMap || pane.tile == kMenuFocusLetters)) {
            // The detail pane stands where the chart and the letters were:
            // a click there is on a reading surface, not on either tile.
            continue;
        }
        const PanelRect& rect = *pane.rect;
        if (px < rect.x || px >= rect.right() || py < rect.y || py >= rect.bottom()) {
            continue;
        }
        hit.tile = pane.tile;
        const DialogueViewState& view = *pane.view;
        const PanelMetric& metric = comp.metric;
        const int paneRows = metric.rowsIn(rect.h);
        const int paneCells = metric.cellsIn(rect.w);
        // drawTile's own refusals: nothing listed on a closed view, a pane too
        // small to compose, or an open letter (a document, not a menu). The
        // pane itself is still the answer -- a click there is on the TILE.
        // AND ONLY THE FULL TILE ANSWERS ROWS: an unfocused tile draws a
        // summary now (UI-EA-SPEC 1.6), so a row hit there would point at
        // pixels no list occupies -- the click focuses the tile instead.
        const bool letterReading = state.letters.open && state.letters.letter;
        const bool full = letterReading ? pane.tile == kMenuFocusLetters
                                        : state.focus == pane.tile;
        if (!view.open || paneRows < 4 || paneCells < 8 || view.letter || !full) {
            return hit;
        }
        const int row = tileListStartRow(view, paneRows, paneCells, pane.journal);
        const int capacity = paneRows - row;
        if (capacity <= 0) {
            return hit;
        }
        const MenuTilePage page =
        menuTilePageFor(view.topics, view.page, view.cursor, capacity, unkeyedOf(view));
        if (page.rows.empty()) {
            return hit;
        }
        const PanelRect listRect = rowBand(rect, metric, row, capacity);
        const OptionListPlan plan = tileListPlan(view.topics, listRect, metric);
        const int at =
            optionListAt(listRect, metric, plan, static_cast<int>(page.rows.size()), px, py);
        if (at >= 0) {
            // Back to the ABSOLUTE index Session's cursor holds --
            // menuTilePageFor's own screen arithmetic, inverted.
            const int perScreen = page.more ? std::max(1, capacity - 1) : capacity;
            hit.row = menuTileScreenFirst(page.screen, page.screens,
                                          static_cast<int>(view.topics.size()), perScreen) +
                      at;
            return hit;
        }
        if (page.more) {
            const int footY = listRect.y + metric.heightOf(capacity - 1);
            if (py >= footY && py < footY + metric.cellH()) {
                hit.more = true;
            }
        }
        return hit;
    }
    return hit;
}

MenuTileLayout menuTileLayout(int width, int height) {
    MenuTileLayout out;
    out.metric = panelMetric(width, height);
    const int cells = out.metric.cellsIn(width);
    const int rows = out.metric.rowsIn(height);
    // Below this there is no composition: four panes need a border, a rule,
    // two dividers and something to say. 320x180 (64x25 cells, the smoke
    // size) clears it with room to spare.
    if (cells < 24 || rows < 12) {
        return out;
    }
    out.bounds = PanelRect{(width - out.metric.widthOf(cells)) / 2,
                           panelSeatY(height, out.metric.heightOf(rows)), out.metric.widthOf(cells),
                           out.metric.heightOf(rows)};
    const PanelRect interior{out.bounds.x + out.metric.cellW(), out.bounds.y + out.metric.cellH(),
                             out.metric.widthOf(cells - 2), out.metric.heightOf(rows - 2)};

    // THE BOTTOM BAND (Journal) TAKES ROUGHLY A THIRD -- 9/25 of the interior,
    // the same 36 percent the pre-conversion layout gave it, so the two
    // frames of this screen agree about where the Journal lives. NINE AND
    // THE STICKS: two rows under it are the foot -- a rule and the nav band
    // that names the ring, the casebook page's own shape.
    const std::vector<PanelRect> bands = splitRows(interior, out.metric,
                                                   {
                                                       spanWeight(16),  // the three tiles
                                                       spanCells(1),    // the rule
                                                       spanWeight(9),   // the Journal
                                                       spanCells(1),    // the foot's rule
                                                       spanCells(1),    // the nav band
                                                   });
    out.topRows = out.metric.rowsIn(bands[0].h);
    out.ruleRow = (bands[1].y - interior.y) / out.metric.cellH();
    out.journal = bands[2];
    out.footRuleRow = (bands[3].y - interior.y) / out.metric.cellH();
    out.nav = bands[4];

    // Three columns over the top band, split by two one-cell dividers that
    // the shared frame draws in step with its own edges.
    const std::vector<PanelRect> cols = splitColumns(bands[0], out.metric,
                                                     {
                                                         spanWeight(1),  // Character
                                                         spanCells(1),   // divider
                                                         spanWeight(1),  // Map
                                                         spanCells(1),   // divider
                                                         spanWeight(1),  // Letters
                                                     });
    out.character = cols[0];
    out.map = cols[2];
    out.letters = cols[4];
    out.inspect = PanelRect{cols[2].x, cols[2].y, cols[4].right() - cols[2].x, cols[2].h};
    out.dividerCellA = (cols[1].x - interior.x) / out.metric.cellW();
    out.dividerCellB = (cols[3].x - interior.x) / out.metric.cellW();
    out.usable = true;
    return out;
}

MenuTilePage menuTilePageFor(const std::vector<std::string>& topics, int page, int cursor,
                             int capacity, const std::vector<int>& unkeyed) {
    MenuTilePage out;
    const int total = static_cast<int>(topics.size());
    if (total <= 0 || capacity <= 0) {
        return out;
    }
    // THE NINE-KEY WINDOW SESSION'S DIRECT-SELECT BELIEVES IN. `page` tracks
    // the cursor on every tile (wrapCursorAndPage/advancePage both keep
    // page == cursor / kTopicPageSize), and a number key resolves
    // page * kTopicPageSize + slot -- so digits are printed on that window
    // and on nothing else, wherever the pane-sized screen happens to sit.
    const int window =
        std::clamp(page, 0, topicPageCount(topics.size()) - 1) * kTopicPageSize;
    int first = 0;
    int last = total;
    if (total > capacity) {
        // One of the pane's rows is spent on the MORE foot; the rest are the
        // screen. Anchored on the CURSOR, so the row being driven is always
        // the one on show.
        const int perScreen = std::max(1, capacity - 1);
        out.screens = (total + perScreen - 1) / perScreen;
        out.screen = std::clamp(cursor, 0, total - 1) / perScreen;
        first = menuTileScreenFirst(out.screen, out.screens, total, perScreen);
        last = std::min(total, first + perScreen);
        out.more = true;
    }
    // PHASE 9: with unkeyed rows, a row's digit is its place among the KEYED
    // rows, so a header never eats a number (the pack's HAND is 1, not 2).
    const auto isUnkeyed = [&unkeyed](int i) {
        return std::find(unkeyed.begin(), unkeyed.end(), i) != unkeyed.end();
    };
    int ordinal = 0;
    if (!unkeyed.empty()) {
        for (int i = 0; i < first; ++i) {
            ordinal += isUnkeyed(i) ? 0 : 1;
        }
    }
    const int keyedWindow = std::max(0, page) * kTopicPageSize;
    for (int i = first; i < last; ++i) {
        const int slot = unkeyed.empty() ? i - window : ordinal - keyedWindow;
        MenuTileRow row;
        const bool keyed = unkeyed.empty() || !isUnkeyed(i);
        if (keyed && slot >= 0 && slot < kTopicPageSize) {
            row.key = std::to_string(slot + 1);
        }
        if (!unkeyed.empty() && keyed) {
            ++ordinal;
        }
        row.label = topics[static_cast<std::size_t>(i)];
        row.picked = i == cursor;
        if (row.picked) {
            out.selected = i - first;
        }
        out.rows.push_back(std::move(row));
    }
    return out;
}

void drawMenuTiles(Framebuffer& target, const MenuTileState& state) {
    if (!state.open) {
        return;
    }
    const float fade = std::clamp(state.openAmount, 0.0F, 1.0F);
    if (fade <= 0.0F) {
        return;
    }
    const PanelInk& ink = panelInk();
    // A FULL TAKEOVER IS A FULL TAKEOVER: the ground covers the whole frame at
    // the one opacity every full-screen page uses, and the border encloses
    // only what it has to -- the identical call casebook_page.cpp (this same
    // Menu, one bumper away on the Journal) makes, so stepping focus between
    // the book and the tiles never changes what the street behind them is
    // doing.
    target.fillRect(0, 0, target.width(), target.height(), ink.ground, kPageGroundAlpha * fade);

    const MenuTileLayout comp = menuTileLayout(target.width(), target.height());
    if (!comp.usable) {
        return;
    }

    // ONE FRAME, FOUR PANES -- the reference's "one full-screen frame,
    // divided into stacked panels", not four boxes. `◆` at every corner and
    // junction, consistently, the same choice the casebook page made; one
    // interior rule under the three tiles; two dividers alternating `|`/`!`
    // in step with the outer edges, because the texture runs through the
    // whole frame.
    FrameStyle style;
    style.junction = Motif::Diamond;
    style.alpha = fade;
    style.stipple = false;
    style.groundAlpha = kPageGroundAlpha;
    PanelFrame frame(target, comp.bounds, comp.metric, style);
    frame.addRule(comp.ruleRow);
    frame.addRule(comp.footRuleRow);
    // THE PACK'S DETAIL PANE takes the chart's and the letters' room as one
    // pane, so the divider between them is not drawn through it.
    const bool inspecting = state.inspect.open && state.focus == kMenuFocusCharacter &&
                            !(state.letters.open && state.letters.letter);
    frame.addDivider(comp.dividerCellA, 0, comp.topRows);
    if (!inspecting) {
        frame.addDivider(comp.dividerCellB, 0, comp.topRows);
    }
    frame.draw();

    // THE LAW OF EARNED TEXT ON THE HUB (UI-EA-SPEC 1.6): the focused tile is
    // the real surface; the others are summaries -- badge, epithet, headline
    // row, `+N`. And READING MODE: with a letter open, the letter is the
    // point of the whole page -- every other tile collapses to its chip so
    // 169 words of neighbouring chrome stop shouting over 175 words of
    // authored prose. The Journal keeps its prose when focused: the hook,
    // the ward's dread and a picked lead's dateline are the page.
    const bool reading = state.letters.open && state.letters.letter;
    const auto modeFor = [&state, reading](int tile) {
        if (reading) {
            return tile == kMenuFocusLetters ? TileMode::Full : TileMode::Chip;
        }
        return state.focus == tile ? TileMode::Full : TileMode::Summary;
    };
    drawTile(target, comp.character, comp.metric, state.character,
             state.focus == kMenuFocusCharacter, state.characterFocus, fade, false, ink.accent,
             modeFor(kMenuFocusCharacter));
    if (inspecting) {
        drawInspectPane(target, comp.inspect, comp.metric, state.inspect, fade, ink.accent);
    } else {
        drawTile(target, comp.map, comp.metric, state.map, state.focus == kMenuFocusMap,
                 state.mapFocus, fade, false, ink.accent, modeFor(kMenuFocusMap));
        drawTile(target, comp.letters, comp.metric, state.letters,
                 state.focus == kMenuFocusLetters, state.lettersFocus, fade, false,
                 kParchmentInk, modeFor(kMenuFocusLetters));
    }
    drawTile(target, comp.journal, comp.metric, state.journal, state.focus == kMenuFocusJournal,
             state.journalFocus, fade, true, ink.accent, modeFor(kMenuFocusJournal));

    // THE FOOT: the ring, learnable from the hub itself. Bare keycaps with
    // their words -- the hub is where a stranger learns them, so the words
    // stay; a page a player has learned is the casebook page, whose foot
    // fades its words on the tutor tier.
    const std::vector<PanelOption> nav{
        PanelOption{state.navMoveKeys, "ROW", "", ink.accent, InkRole::Dim, false},
        PanelOption{state.navPageKeys, "NOTES", "", ink.accent, InkRole::Dim, false},
        PanelOption{state.confirmKey, "PICK", "", ink.accent, InkRole::Dim, false},
        PanelOption{state.closeKey, "CLOSE", "", ink.accent, InkRole::Dim, false},
    };
    OptionListStyle navStyle;
    navStyle.showKeys = true;
    navStyle.maxColumns = 4;
    navStyle.gutterCells = 2;
    navStyle.minRows = 1;
    const PanelRect navRect{comp.nav.x, comp.nav.y, std::max(0, comp.nav.w - comp.metric.cellW()),
                            comp.nav.h};
    const OptionListPlan navPlan = planOptionList(nav, navRect, comp.metric, navStyle);
    drawOptionListPlanned(target, navRect, comp.metric, nav, -1, navPlan, fade);
}

}  // namespace granadad::render
