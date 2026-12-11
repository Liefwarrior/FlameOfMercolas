#include "granadad/render/container_view.hpp"

#include <algorithm>
#include <array>
#include <string>
#include <string_view>

#include "granadad/render/dialogue_view.hpp"
#include "granadad/render/hud.hpp"
#include "granadad/render/panel.hpp"
#include "granadad/render/trade_view.hpp"

namespace granadad::render {

namespace {

constexpr Rgb kGoldInk{0.92F, 0.78F, 0.42F};
constexpr Rgb kAlertInk{0.92F, 0.42F, 0.34F};
constexpr Rgb kOwnedRule{0.74F, 0.30F, 0.24F};
constexpr Rgb kOwnedWash{0.46F, 0.08F, 0.06F};
constexpr Rgb kDimInk{0.56F, 0.54F, 0.50F};
constexpr Rgb kTheirsInk{0.92F, 0.68F, 0.40F};
constexpr Rgb kWarmInk{0.58F, 0.86F, 0.56F};
constexpr Rgb kKnockoutInk{0.05F, 0.05F, 0.06F};

constexpr int kCountCells = 4;
constexpr int kDramCells = 5;
constexpr int kWorthCells = 6;
constexpr int kTagCells = kCountCells + kDramCells + kWorthCells;
constexpr int kMinRows = 18;
constexpr int kMinCells = 64;

[[nodiscard]] int cellsOf(std::string_view text) noexcept {
    return static_cast<int>(text.size());
}

[[nodiscard]] std::string padLeft(const std::string& text, int width) {
    const int pad = width - cellsOf(text);
    return pad > 0 ? std::string(static_cast<std::size_t>(pad), ' ') + text : text;
}

[[nodiscard]] std::string clipCells(std::string_view text, int maxCells) {
    if (maxCells <= 0) {
        return {};
    }
    if (cellsOf(text) <= maxCells) {
        return std::string(text);
    }
    if (TextProbe* probe = textProbe(); probe != nullptr) {
        probe->cuts.emplace_back(text);  // LAYOUT PASS (P15+): the audit
    }
    if (maxCells <= 3) {
        return std::string(text.substr(0, static_cast<std::size_t>(maxCells)));
    }
    return std::string(text.substr(0, static_cast<std::size_t>(maxCells - 3))) + "...";
}

/// THEIRS gets one extra row at the top when there is coin in it.
[[nodiscard]] int coinRows(const ContainerViewState& state, bool theirs) noexcept {
    return theirs && state.coin > 0 ? 1 : 0;
}

[[nodiscard]] const ContainerRow* pickedRow(const ContainerViewState& state) {
    const std::vector<ContainerRow>& rows =
        state.activeColumn == 0 ? state.theirRows : state.packRows;
    if (rows.empty()) {
        return nullptr;
    }
    const int cursor = state.activeColumn == 0 ? state.theirCursor : state.packCursor;
    return &rows[static_cast<std::size_t>(
        std::clamp(cursor, 0, static_cast<int>(rows.size()) - 1))];
}

[[nodiscard]] std::string filterName(const ContainerViewState& state, int i) {
    return static_cast<std::size_t>(i) < state.filterNames.size()
               ? state.filterNames[static_cast<std::size_t>(i)]
               : std::string("?");
}

void drawPane(Framebuffer& target, const PanelRect& pane, const PanelMetric& metric,
              const ContainerViewState& state, bool theirs, int slots, float alpha) {
    const int colCells = metric.cellsIn(pane.w);
    if (slots <= 0 || colCells <= kTagCells + 6) {
        return;
    }
    const std::vector<ContainerRow>& rows = theirs ? state.theirRows : state.packRows;
    const bool active = (state.activeColumn == 0) == theirs;
    const int cursor = theirs ? state.theirCursor : state.packCursor;
    const Rgb accent = theirs && state.owned ? kAlertInk : kGoldInk;

    if (theirs && state.owned) {
        // THE RED: a wash over the whole THEIRS pane, under its text, so the
        // eye reads "not yours" before a word of it.
        target.fillRect(pane.x, pane.y, pane.w, pane.h, kOwnedWash, 0.32F * alpha);
    }
    const std::string heading = theirs ? (state.owned ? "THEIRS" : "ON THE BODY") : "YOUR PACK";
    const std::string shownHeading =
        theirs && !state.kind.empty() && !state.owned && state.kind != "THE DEAD" ? "IN IT"
                                                                                   : heading;
    if (active) {
        drawInvertedFill(target, pane, metric, 0, 0, cellsOf(shownHeading) + 2, accent, alpha);
        drawCellTextKnockout(target, pane, metric, 1, 0, shownHeading, kKnockoutInk, alpha);
    } else {
        drawCellText(target, pane, metric, 1, 0, shownHeading, theirs && state.owned ? kAlertInk : kDimInk,
                     alpha);
    }
    const std::string labels =
        padLeft("QTY", kCountCells) + padLeft("DR", kDramCells) + padLeft("WORTH", kWorthCells);
    drawCellTextRight(target, pane, metric, 0, 0, labels, kDimInk, 0.85F * alpha);

    const int extra = coinRows(state, theirs);
    if (extra > 0) {
        drawCellText(target, pane, metric, 1, 2, "LOOSE COIN", kGoldInk, alpha);
        drawCellTextRight(target, pane, metric, 0, 2, std::to_string(state.coin) + "C", kGoldInk,
                          alpha);
    }
    if (rows.empty()) {
        std::string empty;
        if (!theirs && !state.packNote.empty() && state.filter == 0) {
            empty = "NOTHING ON YOU.";
        } else if (state.filter != 0) {
            empty = "NOTHING OF THAT KIND.";
        } else {
            empty = theirs ? "NOTHING LEFT." : "NOTHING ON YOU.";
        }
        drawCellText(target, pane, metric, 1, 2 + extra, empty, kDimInk, alpha);
        return;
    }
    const int listSlots = std::max(1, slots - extra);
    const int count = static_cast<int>(rows.size());
    const int clamped = std::clamp(cursor, 0, count - 1);
    const int scroll = tradeScroll(clamped, count, listSlots);
    std::string marks;
    if (scroll > 0) {
        marks.push_back('\x02');
    }
    if (scroll + listSlots < count) {
        if (!marks.empty()) {
            marks.push_back(' ');
        }
        marks.push_back('\x03');
    }
    if (!marks.empty()) {
        drawCellTextRight(target, pane, metric, 0, 1, marks, kDimInk, 0.9F * alpha);
    }
    for (int vis = 0; vis < listSlots; ++vis) {
        const int idx = scroll + vis;
        if (idx >= count) {
            break;
        }
        const ContainerRow& row = rows[static_cast<std::size_t>(idx)];
        const int r = vis + 2 + extra;
        const bool selected = active && idx == clamped;
        const std::string tag =
            padLeft("X" + std::to_string(std::max(0, row.count)), kCountCells) +
            padLeft(std::to_string(row.drams) + "D", kDramCells) +
            padLeft(row.royals > 0 ? std::to_string(row.royals) + "C" : std::string("-"),
                    kWorthCells);
        std::string label = row.name;
        if (row.worn) {
            label += " WORN";
        } else if (row.stolen && !theirs) {
            label += " THEIRS";
        }
        label = clipCells(label, std::max(4, colCells - kTagCells - 3));
        if (selected) {
            drawInvertedFill(target, pane, metric, 0, r, colCells, accent, alpha);
            drawCellTextKnockout(target, pane, metric, 1, r, label, kKnockoutInk, alpha);
            drawCellTextKnockout(target, pane, metric, colCells - kTagCells, r, tag, kKnockoutInk,
                                 alpha);
            continue;
        }
        Rgb nameInk = panelInk().prose;
        if (row.worn) {
            nameInk = kDimInk;
        } else if (theirs && state.owned) {
            nameInk = kTheirsInk;
        } else if (row.stolen) {
            nameInk = kTheirsInk;
        }
        drawCellText(target, pane, metric, 1, r, label, nameInk, alpha);
        drawCellText(target, pane, metric, colCells - kTagCells, r, tag.substr(0, kCountCells + kDramCells),
                     kDimInk, alpha);
        drawCellTextRight(target, pane, metric, 0, r,
                          row.royals > 0 ? std::to_string(row.royals) + "C" : std::string("-"),
                          row.royals > 0 ? kGoldInk : kDimInk, alpha);
    }
}

void drawQuantity(Framebuffer& target, const ContainerLayout& layout,
                  const ContainerViewState& state, float alpha) {
    const PanelMetric& metric = layout.metric;
    target.fillRect(layout.frameBounds.x, layout.frameBounds.y, layout.frameBounds.w,
                    layout.frameBounds.h, panelInk().ground, 0.55F * alpha);
    FrameStyle style;
    style.alpha = alpha;
    style.groundAlpha = kPageGroundAlpha;
    style.junction = Motif::Diamond;
    style.rule = state.owned ? kOwnedRule : kGoldInk;
    PanelFrame box(target, layout.quantityBox, metric, style);
    box.addRule(1);
    box.draw();
    const PanelRect body = box.interior();
    const std::string title = state.quantityTitle.empty() ? "TAKE HOW MANY?" : state.quantityTitle;
    const Rgb accent = state.owned ? kAlertInk : kGoldInk;
    drawInvertedFill(target, body, metric, 0, 0, cellsOf(title) + 2, accent, alpha);
    drawCellTextKnockout(target, body, metric, 1, 0, title, kKnockoutInk, alpha);
    drawCellText(target, body, metric, 1, 2, clipCells(state.quantityItem, metric.cellsIn(body.w) - 2),
                 panelInk().prose, alpha);
    // The count between its two arrows, big enough to read at a glance.
    const auto arrow = [&](const PanelRect& at, const char* glyph, bool live) {
        const PanelRect row{at.x, at.y, at.w, metric.cellH()};
        drawCellText(target, row, metric, 0, 0, glyph, live ? panelInk().key : kDimInk, alpha);
    };
    arrow(layout.quantityLess, "<", state.quantity > 1);
    arrow(layout.quantityMore, ">", state.quantity < state.quantityMax);
    const std::string number =
        std::to_string(state.quantity) + " OF " + std::to_string(state.quantityMax);
    const PanelRect numRow{layout.quantityLess.right() + metric.cellW(), layout.quantityLess.y,
                           layout.quantityMore.x - layout.quantityLess.right() - metric.cellW(),
                           metric.cellH()};
    drawCellText(target, numRow, metric, 0, 0, number, panelInk().number, alpha);
    const auto button = [&](const PanelRect& at, const std::string& key, const std::string& verb,
                            bool lead) {
        const PanelRect row{at.x, at.y, at.w, metric.cellH()};
        if (lead) {
            target.fillRect(at.x, at.y, at.w, metric.cellH(), accent, 0.95F * alpha);
            drawCellTextKnockout(target, row, metric, 1, 0, key + " " + verb, kKnockoutInk, alpha);
        } else {
            drawCellText(target, row, metric, 1, 0, key, panelInk().key, alpha);
            drawCellText(target, row, metric, 2 + cellsOf(key), 0, verb, kDimInk, alpha);
        }
    };
    button(layout.quantityYes, state.confirmKey, "TAKE", true);
    button(layout.quantityNo, state.backKey, "NEVER MIND", false);
}

}  // namespace

namespace {

ContainerLayout composeContainerLayout(const ContainerViewState& state, int width, int height, const PanelMetric& metric,
                   bool tight) {
    ContainerLayout layout;
    layout.metric = metric;
    // LAYOUT PASS (P15+): `tight` gives the page the window to a cell of its
    // edge, which is what the large letters need for the two ledgers.
    const int marginX = tight ? metric.cellW() : std::max(metric.cellW() * 2, width / 16);
    const int marginY = tight ? metric.cellH() : std::max(metric.cellH() * 2, height / 14);
    layout.frameBounds = PanelRect{marginX, marginY, width - marginX * 2, height - marginY * 2};
    const PanelRect interior{layout.frameBounds.x + metric.cellW(),
                             layout.frameBounds.y + metric.cellH(),
                             layout.frameBounds.w - 2 * metric.cellW(),
                             layout.frameBounds.h - 2 * metric.cellH()};
    const int rows = metric.rowsIn(interior.h);
    const int cells = metric.cellsIn(interior.w);
    if (rows < kMinRows || cells < kMinCells) {
        return layout;
    }
    const auto band = [&](int first, int count) {
        return PanelRect{interior.x, interior.y + metric.heightOf(first), interior.w,
                         metric.heightOf(count)};
    };
    // Rows, top down: 0 header, 1 warning (owned) or rule, 2 filters, 3 rule,
    // 4.. panes; from the bottom: T-1 TAKE ALL and the keys, T-2 rule,
    // T-4..T-3 detail, T-5 rule.
    layout.header = band(0, 1);
    layout.warningRow = band(1, 1);
    layout.filterRow = band(2, 1);
    const int listFirst = 4;
    const int listCount = rows - 5 - listFirst;
    const PanelRect list = band(listFirst, listCount);
    const int divCell = cells / 2;
    layout.leftPane = PanelRect{list.x, list.y, metric.widthOf(divCell - 1), list.h};
    const int rightX = list.x + metric.widthOf(divCell + 1);
    layout.rightPane = PanelRect{rightX, list.y, list.right() - rightX, list.h};
    layout.listSlots = std::max(0, listCount - 2);
    layout.detail = band(rows - 4, 2);
    layout.foot = band(rows - 1, 1);
    const int takeCells = cellsOf(state.takeAllKey) + 11;
    layout.takeAll = PanelRect{layout.foot.x, layout.foot.y, metric.widthOf(takeCells),
                               metric.cellH()};
    int filterTotal = 0;
    for (int i = 0; i < kContainerFilterCount; ++i) {
        layout.filterCells[i] = cellsOf(filterName(state, i)) + 2;
        filterTotal += layout.filterCells[i] + (i > 0 ? 1 : 0);
    }
    int at = cells - filterTotal;
    for (int i = 0; i < kContainerFilterCount; ++i) {
        layout.filterCell[i] = at;
        at += layout.filterCells[i] + 1;
    }
    const int boxCells = std::min(cells - 4, 44);
    const int boxRows = 7;
    const int boxW = metric.widthOf(boxCells + 2);
    const int boxH = metric.heightOf(boxRows + 2);
    layout.quantityBox = PanelRect{(width - boxW) / 2, (height - boxH) / 2, boxW, boxH};
    const int bx = layout.quantityBox.x + metric.cellW();
    const int by = layout.quantityBox.y + metric.cellH();
    layout.quantityLess = PanelRect{bx + metric.widthOf(1), by + metric.heightOf(4),
                                    metric.widthOf(2), metric.cellH()};
    layout.quantityMore = PanelRect{bx + metric.widthOf(16), by + metric.heightOf(4),
                                    metric.widthOf(2), metric.cellH()};
    const int yesCells = cellsOf(state.confirmKey) + 7;
    const int noCells = cellsOf(state.backKey) + 13;
    layout.quantityYes =
        PanelRect{bx, by + metric.heightOf(boxRows - 1), metric.widthOf(yesCells), metric.cellH()};
    layout.quantityNo = PanelRect{bx + metric.widthOf(yesCells + 3), layout.quantityYes.y,
                                  metric.widthOf(noCells), metric.cellH()};
    layout.usable = true;
    return layout;
}

}  // namespace

ContainerLayout containerLayout(const ContainerViewState& state, int width, int height) {
    if (width <= 0 || height <= 0) {
        return ContainerLayout{};
    }
    // LAYOUT PASS (P15+): TEXT SIZE. The page at the letters asked for; then
    // the same letters with the margins given up; then, only if neither
    // composes, the window's own letters -- a page at its usual size beats
    // a blank frame.
    const PanelMetric asked = panelMetric(width, height);
    ContainerLayout layout = composeContainerLayout(state, width, height, asked, false);
    if (!layout.usable) {
        layout = composeContainerLayout(state, width, height, asked, true);
    }
    if (!layout.usable && panelTextStep() > 0) {
        layout = composeContainerLayout(state, width, height, panelMetricAt(width, height, 0), false);
    }
    return layout;
}

ContainerHit containerHitAt(const ContainerViewState& state, int width, int height, int px,
                            int py) {
    ContainerHit hit;
    const ContainerLayout layout = containerLayout(state, width, height);
    if (!layout.usable) {
        return hit;
    }
    const auto inside = [px, py](const PanelRect& r) {
        return px >= r.x && px < r.right() && py >= r.y && py < r.bottom();
    };
    const PanelMetric& metric = layout.metric;
    if (state.quantityOpen) {
        if (inside(layout.quantityLess)) {
            hit.kind = ContainerHitKind::QuantityLess;
        } else if (inside(layout.quantityMore)) {
            hit.kind = ContainerHitKind::QuantityMore;
        } else if (inside(layout.quantityYes)) {
            hit.kind = ContainerHitKind::QuantityYes;
        } else if (inside(layout.quantityNo)) {
            hit.kind = ContainerHitKind::QuantityNo;
        }
        return hit;
    }
    if (inside(layout.takeAll)) {
        hit.kind = ContainerHitKind::TakeAll;
        return hit;
    }
    if (inside(layout.filterRow)) {
        const int cell = (px - layout.filterRow.x) / metric.cellW();
        for (int i = 0; i < kContainerFilterCount; ++i) {
            if (cell >= layout.filterCell[i] && cell < layout.filterCell[i] + layout.filterCells[i]) {
                hit.kind = ContainerHitKind::Filter;
                hit.column = i;
            }
        }
        return hit;
    }
    for (int column = 0; column < 2; ++column) {
        const PanelRect& pane = column == 0 ? layout.leftPane : layout.rightPane;
        if (!inside(pane)) {
            continue;
        }
        const int extra = coinRows(state, column == 0);
        const int row = (py - pane.y) / metric.cellH() - 2 - extra;
        const std::vector<ContainerRow>& rows = column == 0 ? state.theirRows : state.packRows;
        const int cursor = column == 0 ? state.theirCursor : state.packCursor;
        const int slots = std::max(1, layout.listSlots - extra);
        if (row < 0 || row >= slots || rows.empty()) {
            return hit;
        }
        const int count = static_cast<int>(rows.size());
        const int idx = tradeScroll(std::clamp(cursor, 0, count - 1), count, slots) + row;
        if (idx < count) {
            hit.kind = ContainerHitKind::Row;
            hit.column = column;
            hit.value = idx;
        }
        return hit;
    }
    return hit;
}

void drawContainer(Framebuffer& target, const ContainerViewState& state) {
    if (!state.open || state.openAmount <= 0.01F || target.width() <= 0 || target.height() <= 0) {
        return;
    }
    const float alpha = std::clamp(state.openAmount, 0.0F, 1.0F);
    const ContainerLayout layout = containerLayout(state, target.width(), target.height());
    const PanelMetric& metric = layout.metric;
    FrameStyle style;
    style.alpha = alpha;
    style.groundAlpha = 0.94F;
    style.stipple = true;
    style.junction = Motif::Diamond;
    if (state.owned) {
        style.rule = kOwnedRule;
    }
    if (!layout.usable) {
        const PanelMetric m = panelMetric(target.width(), target.height());
        PanelFrame frame(target, PanelRect{0, 0, target.width(), target.height()}, m, style);
        frame.draw();
        return;
    }
    PanelFrame frame(target, layout.frameBounds, metric, style);
    const int rows = frame.rowCount();
    const int cells = metric.cellsIn(frame.interior().w);
    if (!state.owned) {
        frame.addRule(1);
    }
    frame.addRule(3);
    frame.addDivider(cells / 2, 4, rows - 5 - 4);
    frame.addRule(rows - 5);
    frame.addRule(rows - 2);
    frame.draw();
    const Rgb accent = state.owned ? kAlertInk : kGoldInk;

    // ---- header ---------------------------------------------------------------
    const PanelRect& header = layout.header;
    const std::string title = state.title.empty() ? "SOMEBODY'S THINGS" : state.title;
    drawInvertedFill(target, header, metric, 0, 0, cellsOf(title) + 2, accent, alpha);
    drawCellTextKnockout(target, header, metric, 1, 0, title, kKnockoutInk, alpha);
    int cell = cellsOf(title) + 3;
    if (!state.kind.empty()) {
        cell += drawCellText(target, header, metric, cell, 0, "> ", kDimInk, alpha);
        cell += drawCellText(target, header, metric, cell, 0, state.kind,
                             state.owned ? kAlertInk : kDimInk, alpha);
    }
    if (state.loadBudget > 0) {
        // The load, worded and as a bar: what's on you, against what your
        // legs will carry. The bar fills toward the number.
        const std::string load =
            "LOAD " + std::to_string(state.loadDrams) + "/" + std::to_string(state.loadBudget) + "D";
        const bool over = state.loadDrams > state.loadBudget;
        drawCellTextRight(target, header, metric, 0, 0, load, over ? kAlertInk : kGoldInk, alpha);
        const int barCells = 12;
        const int barFirst = cells - cellsOf(load) - 2 - barCells;
        if (barFirst > cell + 2) {
            const int bx = header.x + metric.widthOf(barFirst);
            const int bw = metric.widthOf(barCells);
            const int bh = std::max(2, metric.cellH() / 3);
            const int by = header.y + (metric.cellH() - bh) / 2;
            const int fillW = std::min(bw, (bw * std::max(0, state.loadDrams)) /
                                               std::max(1, state.loadBudget));
            target.fillRect(bx, by, bw, bh, panelInk().rule, 0.5F * alpha);
            target.fillRect(bx, by, fillW, bh, over ? kAlertInk : kWarmInk, 0.95F * alpha);
        }
    }

    // ---- the warning (owned) ----------------------------------------------------
    if (state.owned) {
        const std::string warning =
            state.warning.empty() ? "NOT YOURS. TAKING FROM HERE IS A CRIME." : state.warning;
        const PanelRect& w = layout.warningRow;
        target.fillRect(w.x, w.y, w.w, w.h, kOwnedWash, 0.75F * alpha);
        drawCellText(target, w, metric, 1, 0, "!", panelInk().prose, alpha);
        drawCellText(target, w, metric, 3, 0, clipCells(warning, cells - 4), panelInk().prose,
                     alpha);
    }

    // ---- the filter row --------------------------------------------------------
    const PanelRect& fr = layout.filterRow;
    drawCellText(target, fr, metric, 0, 0, state.toggleKey, panelInk().key, 0.9F * alpha);
    drawCellText(target, fr, metric, cellsOf(state.toggleKey) + 1, 0,
                 state.activeColumn == 0 ? "TO YOUR PACK" : "TO THEIRS", kDimInk, alpha);
    if (layout.filterCell[0] > cellsOf(state.toggleKey) + 16 + cellsOf(state.filterKeys)) {
        drawCellText(target, fr, metric, layout.filterCell[0] - cellsOf(state.filterKeys) - 2, 0,
                     state.filterKeys, panelInk().key, 0.9F * alpha);
        for (int i = 0; i < kContainerFilterCount; ++i) {
            const std::string name = filterName(state, i);
            if (i == state.filter) {
                drawInvertedFill(target, fr, metric, layout.filterCell[i], 0, layout.filterCells[i],
                                 kGoldInk, 0.85F * alpha);
                drawCellTextKnockout(target, fr, metric, layout.filterCell[i] + 1, 0, name,
                                     kKnockoutInk, alpha);
            } else {
                drawCellText(target, fr, metric, layout.filterCell[i] + 1, 0, name, kDimInk, alpha);
            }
        }
    }

    // ---- the panes ---------------------------------------------------------------
    drawPane(target, layout.leftPane, metric, state, true, layout.listSlots, alpha);
    drawPane(target, layout.rightPane, metric, state, false, layout.listSlots, alpha);

    // ---- the detail ---------------------------------------------------------------
    const PanelRect& detail = layout.detail;
    const ContainerRow* picked = pickedRow(state);
    if (picked != nullptr) {
        std::string line = picked->name;
        if (picked->count > 1) {
            line += " X" + std::to_string(picked->count);
        }
        line += "   " + std::to_string(picked->drams * std::max(1, picked->count)) + "D";
        if (picked->royals > 0) {
            line += "   WORTH " + std::to_string(picked->royals) + "C EACH";
        }
        if (state.activeColumn == 0 && state.loadBudget > 0 &&
            state.loadDrams + picked->drams > state.loadBudget) {
            line += "   -- TOO HEAVY TO CARRY";
        }
        drawCellText(target, detail, metric, 1, 0, clipCells(line, cells - 2),
                     state.activeColumn == 0 && state.owned ? kTheirsInk : kGoldInk, alpha);
    } else {
        drawCellText(target, detail, metric, 1, 0,
                     state.activeColumn == 0 ? "NOTHING LEFT TO TAKE." : "NOTHING ON YOU.",
                     kDimInk, alpha);
    }
    if (!state.statusLine.empty()) {
        drawCellText(target, detail, metric, 1, 1, clipCells(state.statusLine, cells - 2),
                     state.statusError ? kAlertInk : kWarmInk, alpha);
    } else if (state.activeColumn == 1 && !state.packNote.empty()) {
        drawCellText(target, detail, metric, 1, 1, clipCells(state.packNote, cells - 2), kDimInk,
                     alpha);
    } else if (picked != nullptr && !picked->desc.empty()) {
        drawCellText(target, detail, metric, 1, 1, clipCells(picked->desc, cells - 2),
                     panelInk().prose, 0.9F * alpha);
    }

    // ---- the foot: TAKE ALL, the load bar, the keys ----------------------------------
    const PanelRect& foot = layout.foot;
    const bool anything = !state.theirRows.empty() || state.coin > 0;
    {
        const PanelRect& b = layout.takeAll;
        const std::string text = state.takeAllKey + " TAKE ALL";
        if (anything) {
            target.fillRect(b.x, b.y, b.w, b.h, accent, 0.95F * alpha);
            const PanelRect row{b.x, b.y, b.w, metric.cellH()};
            drawCellTextKnockout(target, row, metric, 1, 0, text, kKnockoutInk, alpha);
        } else {
            const PanelRect row{b.x, b.y, b.w, metric.cellH()};
            drawCellText(target, row, metric, 1, 0, text, kDimInk, 0.7F * alpha);
        }
    }
    struct KeyVerb {
        std::string key;
        std::string verb;
    };
    const std::string takeVerb =
        state.activeColumn == 1 ? (state.packCanPut ? "PUT IN" : "LOOK")
                                : (state.allAtOnce ? "EMPTY IT" : "TAKE");
    const std::array<KeyVerb, 4> keys{{
        {state.confirmKey, takeVerb},
        {state.toggleKey, "OTHER SIDE"},
        {state.filterKeys, "WHAT KIND"},
        {state.backKey, "DONE"},
    }};
    // The keys sit right of TAKE ALL, right-aligned against the frame, so the
    // button stands alone at the left where the eye starts the row.
    int keyCells = 0;
    for (const KeyVerb& kv : keys) {
        keyCells += cellsOf(kv.key) + 1 + cellsOf(kv.verb) + 4;
    }
    int at = std::max(metric.cellsIn(layout.takeAll.w) + 3, cells - keyCells + 3);
    for (const KeyVerb& kv : keys) {
        if (at + cellsOf(kv.key) + cellsOf(kv.verb) + 1 > cells) {
            break;
        }
        at += drawCellText(target, foot, metric, at, 0, kv.key, panelInk().key, alpha) + 1;
        at += drawCellText(target, foot, metric, at, 0, kv.verb, kDimInk, alpha) + 4;
    }

    if (state.quantityOpen) {
        drawQuantity(target, layout, state, alpha);
    }
}

}  // namespace granadad::render
