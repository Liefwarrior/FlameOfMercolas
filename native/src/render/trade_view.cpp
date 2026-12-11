#include "granadad/render/trade_view.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <string>
#include <string_view>

#include "granadad/render/dialogue_view.hpp"
#include "granadad/render/hud.hpp"
#include "granadad/render/panel.hpp"

namespace granadad::render {

namespace {

constexpr Rgb kWarmInk{0.58F, 0.86F, 0.56F};
constexpr Rgb kGoldInk{0.92F, 0.78F, 0.42F};
constexpr Rgb kAlertInk{0.92F, 0.42F, 0.34F};
constexpr Rgb kDimInk{0.56F, 0.54F, 0.50F};
constexpr Rgb kTheirsInk{0.92F, 0.68F, 0.40F};
constexpr Rgb kTrackInk{0.30F, 0.28F, 0.22F};
constexpr Rgb kKnockoutInk{0.05F, 0.05F, 0.06F};

/// The right-hand columns of a row: count, drams, price -- fixed widths so the
/// three line up down the whole pane instead of riding a ragged right edge.
constexpr int kCountCells = 4;
constexpr int kDramCells = 5;
constexpr int kPriceCells = 7;
constexpr int kTagCells = kCountCells + kDramCells + kPriceCells;

/// The fewest rows and cells the screen is composed at. Below this the frame
/// draws and says nothing, which only a smoke size ever sees.
constexpr int kMinRows = 18;
constexpr int kMinCells = 64;

[[nodiscard]] int cellsOf(std::string_view text) noexcept {
    return static_cast<int>(text.size());
}

/// `text` right-aligned in `width` cells (never cut: a wider number wins).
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

[[nodiscard]] std::string coinText(std::int32_t coin) {
    return std::to_string(coin) + "C";
}

[[nodiscard]] const TradeRow* selectedRow(const TradeViewState& state) {
    const std::vector<TradeRow>& rows = state.activeColumn == 0 ? state.shopRows : state.packRows;
    if (rows.empty()) {
        return nullptr;
    }
    const int cursor = state.activeColumn == 0 ? state.leftCursor : state.rightCursor;
    return &rows[static_cast<std::size_t>(std::clamp(cursor, 0, static_cast<int>(rows.size()) - 1))];
}

[[nodiscard]] bool pastReach(const TradeViewState& state) noexcept {
    return state.slider > state.reach;
}

[[nodiscard]] std::int32_t listOf(const TradeRow& row) noexcept {
    return row.listPrice > 0 ? row.listPrice : row.price;
}

void drawPane(Framebuffer& target, const PanelRect& pane, const PanelMetric& metric,
              const TradeViewState& state, bool shopSide, int slots, float alpha) {
    const PanelInk& ink = panelInk();
    const int colCells = metric.cellsIn(pane.w);
    if (slots <= 0 || colCells <= kTagCells + 6) {
        return;
    }
    const std::vector<TradeRow>& rows = shopSide ? state.shopRows : state.packRows;
    const bool active = (state.activeColumn == 0) == shopSide;
    const int cursor = shopSide ? state.leftCursor : state.rightCursor;

    // ---- the heading: the pane's name (a fill when it is the live side),
    // then the column labels over their own columns, dim.
    const std::string heading = shopSide ? "SHOP STOCK" : "YOUR PACK";
    if (active) {
        drawInvertedFill(target, pane, metric, 0, 0, cellsOf(heading) + 2, kGoldInk, alpha);
        drawCellTextKnockout(target, pane, metric, 1, 0, heading, kKnockoutInk, alpha);
    } else {
        drawCellText(target, pane, metric, 1, 0, heading, kDimInk, alpha);
    }
    const std::string labels =
        padLeft("QTY", kCountCells) + padLeft("DR", kDramCells) + padLeft("PRICE", kPriceCells);
    drawCellTextRight(target, pane, metric, 0, 0, labels, kDimInk, 0.85F * alpha);

    if (!shopSide && !state.counterBuys) {
        drawCellText(target, pane, metric, 1, 2, "THIS COUNTER DOES NOT BUY.", kDimInk, alpha);
        return;
    }
    if (rows.empty()) {
        const char* empty = shopSide ? "THE SHELF IS BARE."
                                     : (state.packFilter == 0 ? "NOTHING UNWORN TO SELL."
                                                              : "NOTHING OF THAT KIND ON YOU.");
        drawCellText(target, pane, metric, 1, 2, empty, kDimInk, alpha);
        return;
    }

    const int count = static_cast<int>(rows.size());
    const int clamped = std::clamp(cursor, 0, count - 1);
    const int scroll = tradeScroll(clamped, count, slots);
    // The ^ and v marks sit on the heading's air row, under the labels, so a
    // longer shelf says so without costing a row of it.
    std::string marks;
    if (scroll > 0) {
        marks.push_back('\x02');
    }
    if (scroll + slots < count) {
        if (!marks.empty()) {
            marks.push_back(' ');
        }
        marks.push_back('\x03');
    }
    if (!marks.empty()) {
        drawCellTextRight(target, pane, metric, 0, 1, marks, kDimInk, 0.9F * alpha);
    }

    const bool past = pastReach(state);
    for (int vis = 0; vis < slots; ++vis) {
        const int idx = scroll + vis;
        if (idx >= count) {
            break;
        }
        const TradeRow& row = rows[static_cast<std::size_t>(idx)];
        const int r = vis + 2;
        (void)ink;
        const bool selected = active && idx == clamped;
        const bool dead = row.refused || (shopSide && row.count <= 0);

        std::string priceTag;
        if (shopSide && row.count <= 0) {
            priceTag = "OUT";
        } else if (!shopSide && row.refused) {
            priceTag = "NO";
        } else {
            priceTag = coinText(row.price);
        }
        const std::string tag = padLeft("X" + std::to_string(std::max(0, row.count)), kCountCells) +
                                padLeft(std::to_string(row.drams) + "D", kDramCells) +
                                padLeft(priceTag, kPriceCells);
        const int nameBudget = std::max(4, colCells - kTagCells - 3);
        std::string label = row.name;
        if (row.stolen) {
            label += " THEIRS";
        }
        label = clipCells(label, nameBudget);

        if (selected) {
            const Rgb fill = dead ? kAlertInk : (past ? kAlertInk : kGoldInk);
            drawInvertedFill(target, pane, metric, 0, r, colCells, fill, alpha);
            drawCellTextKnockout(target, pane, metric, 1, r, label, kKnockoutInk, alpha);
            drawCellTextKnockout(target, pane, metric, colCells - kTagCells, r, tag, kKnockoutInk,
                                 alpha);
            continue;
        }
        Rgb nameInk = ink.prose;
        Rgb priceInk = kGoldInk;
        if (dead) {
            nameInk = kDimInk;
            priceInk = kAlertInk;
        } else if (row.stolen) {
            nameInk = kTheirsInk;
        }
        if (!dead && active && past) {
            priceInk = kAlertInk;
        } else if (!dead && row.price != listOf(row)) {
            // Moved by the slider: the number that changed reads as a number.
            priceInk = ink.number;
        }
        drawCellText(target, pane, metric, 1, r, label, nameInk, alpha);
        const std::string countDrams = padLeft("X" + std::to_string(std::max(0, row.count)),
                                               kCountCells) +
                                       padLeft(std::to_string(row.drams) + "D", kDramCells);
        drawCellText(target, pane, metric, colCells - kTagCells, r, countDrams, kDimInk, alpha);
        drawCellTextRight(target, pane, metric, 0, r, priceTag, priceInk, alpha);
    }
}

/// The track, the fill to the slider, the reach mark and the knob.
void drawSlider(Framebuffer& target, const TradeLayout& layout, const TradeViewState& state,
                float alpha) {
    const PanelRect& track = layout.track;
    if (track.w <= 4) {
        return;
    }
    const PanelMetric& metric = layout.metric;
    const int barH = std::max(2, metric.cellH() / 3);
    const int barY = track.y + (track.h - barH) / 2;
    const int slider = std::clamp(state.slider, 0, 100);
    const int reach = std::clamp(state.reach, 0, 100);
    const int fillW = (track.w * slider) / 100;
    const int reachX = track.x + (track.w * reach) / 100;
    target.fillRect(track.x, barY, track.w, barH, kTrackInk, 0.9F * alpha);
    // The keeper's ground up to their reach, faintly: what's on offer.
    target.fillRect(track.x, barY, reachX - track.x, barH, kWarmInk, 0.22F * alpha);
    const bool past = slider > reach;
    if (fillW > 0) {
        if (!past) {
            target.fillRect(track.x, barY, fillW, barH, kWarmInk, 0.95F * alpha);
        } else {
            target.fillRect(track.x, barY, reachX - track.x, barH, kWarmInk, 0.95F * alpha);
            target.fillRect(reachX, barY, track.x + fillW - reachX, barH, kAlertInk,
                            0.95F * alpha);
        }
    }
    // The reach: a gold post standing through the track, the full cell tall.
    const int postW = std::max(1, metric.scale);
    target.fillRect(reachX - postW / 2, track.y, postW, track.h, kGoldInk, 0.95F * alpha);
    // The knob: a block the bar's colour, a little taller than the bar.
    const int knobW = std::max(3, metric.cellW() / 2);
    const int knobH = barH + 2 * std::max(1, metric.scale);
    const int knobX = std::clamp(track.x + fillW - knobW / 2, track.x, track.right() - knobW);
    target.fillRect(knobX, barY - (knobH - barH) / 2, knobW, knobH,
                    past ? kAlertInk : panelInk().prose, alpha);
}

void drawConfirm(Framebuffer& target, const TradeLayout& layout, const TradeViewState& state,
                 float alpha) {
    const PanelMetric& metric = layout.metric;
    FrameStyle style;
    style.alpha = alpha;
    style.groundAlpha = kPageGroundAlpha;
    style.junction = Motif::Diamond;
    style.rule = kGoldInk;
    // A veil first, so the page under the question reads as waiting on it.
    target.fillRect(layout.frameBounds.x, layout.frameBounds.y, layout.frameBounds.w,
                    layout.frameBounds.h, panelInk().ground, 0.55F * alpha);
    probeVeil(layout.confirmBox.x, layout.confirmBox.y, layout.confirmBox.right(),
              layout.confirmBox.y + layout.confirmBox.h);
    PanelFrame box(target, layout.confirmBox, metric, style);
    box.addRule(1);
    box.draw();
    if (TextProbe* probe = textProbe(); probe != nullptr) {
        // The veil and the box's ground together hide the page under it.
        probe->cover(layout.confirmBox.x, layout.confirmBox.y, layout.confirmBox.right(),
                     layout.confirmBox.y + layout.confirmBox.h);
    }
    const PanelRect body = box.interior();
    const std::string title = state.confirmTitle.empty() ? "SELL SHORT?" : state.confirmTitle;
    drawInvertedFill(target, body, metric, 0, 0, cellsOf(title) + 2, kGoldInk, alpha);
    drawCellTextKnockout(target, body, metric, 1, 0, title, kKnockoutInk, alpha);
    const std::vector<std::string> lines =
        wrapText(state.confirmLine, static_cast<std::size_t>(std::max(8, metric.cellsIn(body.w) - 2)));
    for (std::size_t i = 0; i < lines.size() && i < 2; ++i) {
        drawCellText(target, body, metric, 1, 2 + static_cast<int>(i), lines[i], panelInk().prose,
                     alpha);
    }
    drawCellText(target, body, metric, 1, 2 + static_cast<int>(std::min<std::size_t>(2, lines.size())),
                 "THEY PAY WHAT THEY HAVE, AND NOT A COPPER MORE.", kDimInk, alpha);
    const auto button = [&](const PanelRect& at, const std::string& key, const std::string& verb,
                            bool lead) {
        const PanelRect row{at.x, at.y, at.w, metric.cellH()};
        if (lead) {
            target.fillRect(at.x, at.y, at.w, metric.cellH(), kGoldInk, 0.95F * alpha);
            drawCellTextKnockout(target, row, metric, 1, 0, key + " " + verb, kKnockoutInk, alpha);
        } else {
            drawCellText(target, row, metric, 1, 0, key, panelInk().key, alpha);
            drawCellText(target, row, metric, 2 + cellsOf(key), 0, verb, kDimInk, alpha);
        }
    };
    button(layout.confirmYes, state.confirmKey, "SELL", true);
    button(layout.confirmNo, state.backKey, "KEEP IT", false);
}

}  // namespace

int tradeScroll(int cursor, int rows, int slots) noexcept {
    if (slots <= 0 || rows <= slots) {
        return 0;
    }
    const int c = std::clamp(cursor, 0, rows - 1);
    // The cursor sits a row from the bottom while there's more under it, so
    // the next row down is always on screen before it is stepped onto.
    const int lead = slots > 3 ? 1 : 0;
    return std::clamp(c - slots + 1 + lead, 0, rows - slots);
}

namespace {

TradeLayout composeTradeLayout(const TradeViewState& state, int width, int height, const PanelMetric& metric,
                   bool tight) {
    TradeLayout layout;
    layout.metric = metric;
    // LAYOUT PASS (P15+): `tight` gives the page the window to a cell of its
    // edge, which is what the large letters need for the two ledgers.
    const int marginX = tight ? metric.cellW() : std::max(metric.cellW() * 2, width / 16);
    const int marginY = tight ? metric.cellH() : std::max(metric.cellH() * 2, height / 14);
    layout.frameBounds = PanelRect{marginX, marginY, width - marginX * 2, height - marginY * 2};
    // PanelFrame's own border spend: one cell in, one row down.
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
    // Rows, top down: 0 header, 1 rule, 2 mode, 3 rule, 4.. panes, then from
    // the bottom: T-1 keys, T-2 total, T-3 rule, T-5..T-4 detail, T-6 rule,
    // T-7 slider, T-8 rule.
    layout.header = band(0, 1);
    layout.modeRow = band(2, 1);
    const int listFirst = 4;
    // LAYOUT PASS (P15+): at TEXT SIZE LARGE the deal line runs long enough
    // to turn over, so the detail takes a third row from the list (which
    // scrolls) rather than cutting the deal.
    const int extra = panelTextStep() > 0 ? 1 : 0;
    const int listCount = rows - 8 - extra - listFirst;
    const PanelRect list = band(listFirst, listCount);
    const int divCell = cells / 2;
    layout.leftPane = PanelRect{list.x, list.y, metric.widthOf(divCell - 1), list.h};
    const int rightX = list.x + metric.widthOf(divCell + 1);
    layout.rightPane = PanelRect{rightX, list.y, list.right() - rightX, list.h};
    layout.listSlots = std::max(0, listCount - 2);
    layout.slideRow = band(rows - 7 - extra, 1);
    layout.detail = band(rows - 5 - extra, 2 + extra);
    layout.foot = band(rows - 2, 2);
    // The track: after "HAGGLE  100%" and before "REACH 100%  NOT PAST IT" --
    // fixed cells, so it never shifts as the numbers change width.
    const int trackFirst = 14;
    const int trackLast = cells - 24;
    layout.track = PanelRect{layout.slideRow.x + metric.widthOf(trackFirst), layout.slideRow.y,
                             metric.widthOf(std::max(4, trackLast - trackFirst)), metric.cellH()};
    // BUY and SELL, then the filters from the right.
    layout.buyCell = 0;
    layout.buyCells = 5;
    layout.sellCell = 6;
    layout.sellCells = 6;
    int filterTotal = 0;
    for (int i = 0; i < kTradeFilterCount; ++i) {
        const std::string name =
            static_cast<std::size_t>(i) < state.filterNames.size() ? state.filterNames[static_cast<std::size_t>(i)] : std::string("?");
        layout.filterCells[i] = cellsOf(name) + 2;
        filterTotal += layout.filterCells[i] + (i > 0 ? 1 : 0);
    }
    int at = cells - filterTotal;
    for (int i = 0; i < kTradeFilterCount; ++i) {
        layout.filterCell[i] = at;
        at += layout.filterCells[i] + 1;
    }
    // The confirm box: centred, a third of the frame tall at most.
    const int boxCells = std::min(cells - 4, 60);
    const int boxRows = 6;
    const int boxW = metric.widthOf(boxCells + 2);
    const int boxH = metric.heightOf(boxRows + 2);
    layout.confirmBox = PanelRect{(width - boxW) / 2, (height - boxH) / 2, boxW, boxH};
    const int bx = layout.confirmBox.x + metric.cellW();
    const int by = layout.confirmBox.y + metric.cellH() + metric.heightOf(boxRows - 1);
    const int yesCells = cellsOf(state.confirmKey) + 7;
    const int noCells = cellsOf(state.backKey) + 10;
    layout.confirmYes = PanelRect{bx, by, metric.widthOf(yesCells), metric.cellH()};
    layout.confirmNo = PanelRect{bx + metric.widthOf(yesCells + 3), by, metric.widthOf(noCells),
                                 metric.cellH()};
    layout.usable = true;
    return layout;
}

}  // namespace

TradeLayout tradeLayout(const TradeViewState& state, int width, int height) {
    if (width <= 0 || height <= 0) {
        return TradeLayout{};
    }
    // LAYOUT PASS (P15+): TEXT SIZE. The page at the letters asked for; then
    // the same letters with the margins given up; then, only if neither
    // composes, the window's own letters -- a page at its usual size beats
    // a blank frame.
    const PanelMetric asked = panelMetric(width, height);
    TradeLayout layout = composeTradeLayout(state, width, height, asked, false);
    if (!layout.usable) {
        layout = composeTradeLayout(state, width, height, asked, true);
    }
    if (!layout.usable && panelTextStep() > 0) {
        layout = composeTradeLayout(state, width, height, panelMetricAt(width, height, 0), false);
    }
    return layout;
}

TradeHit tradeHitAt(const TradeViewState& state, int width, int height, int px, int py) {
    TradeHit hit;
    const TradeLayout layout = tradeLayout(state, width, height);
    if (!layout.usable) {
        return hit;
    }
    const auto inside = [px, py](const PanelRect& r) {
        return px >= r.x && px < r.right() && py >= r.y && py < r.bottom();
    };
    const PanelMetric& metric = layout.metric;
    if (state.confirmOpen) {
        if (inside(layout.confirmYes)) {
            hit.kind = TradeHitKind::ConfirmYes;
        } else if (inside(layout.confirmNo)) {
            hit.kind = TradeHitKind::ConfirmNo;
        }
        return hit;
    }
    if (inside(layout.modeRow)) {
        const int cell = (px - layout.modeRow.x) / metric.cellW();
        if (cell >= layout.buyCell && cell < layout.buyCell + layout.buyCells) {
            hit.kind = TradeHitKind::Buy;
        } else if (cell >= layout.sellCell && cell < layout.sellCell + layout.sellCells) {
            hit.kind = TradeHitKind::Sell;
        } else {
            for (int i = 0; i < kTradeFilterCount; ++i) {
                if (cell >= layout.filterCell[i] &&
                    cell < layout.filterCell[i] + layout.filterCells[i]) {
                    hit.kind = TradeHitKind::Filter;
                    hit.column = i;
                }
            }
        }
        return hit;
    }
    if (inside(layout.slideRow)) {
        // Generous: the whole row's height, and a cell of grace either end.
        const PanelRect grace{layout.track.x - metric.cellW(), layout.slideRow.y,
                              layout.track.w + 2 * metric.cellW(), layout.slideRow.h};
        if (inside(grace)) {
            hit.kind = TradeHitKind::Slider;
            hit.value = std::clamp(((px - layout.track.x) * 100 + layout.track.w / 2) /
                                       std::max(1, layout.track.w),
                                   0, 100);
        }
        return hit;
    }
    for (int column = 0; column < 2; ++column) {
        const PanelRect& pane = column == 0 ? layout.leftPane : layout.rightPane;
        if (!inside(pane)) {
            continue;
        }
        const int row = (py - pane.y) / metric.cellH() - 2;
        const std::vector<TradeRow>& rows = column == 0 ? state.shopRows : state.packRows;
        const int cursor = column == 0 ? state.leftCursor : state.rightCursor;
        if (row < 0 || row >= layout.listSlots || rows.empty()) {
            return hit;
        }
        const int count = static_cast<int>(rows.size());
        const int scroll = tradeScroll(std::clamp(cursor, 0, count - 1), count, layout.listSlots);
        const int idx = scroll + row;
        if (idx < count) {
            hit.kind = TradeHitKind::Row;
            hit.column = column;
            hit.value = idx;
        }
        return hit;
    }
    return hit;
}

void drawTrade(Framebuffer& target, const TradeViewState& state) {
    if (!state.open || state.openAmount <= 0.01F || target.width() <= 0 || target.height() <= 0) {
        return;
    }
    const float alpha = std::clamp(state.openAmount, 0.0F, 1.0F);
    const TradeLayout layout = tradeLayout(state, target.width(), target.height());
    const PanelMetric& metric = layout.metric;
    const PanelInk& ink = panelInk();

    FrameStyle style;
    style.alpha = alpha;
    style.groundAlpha = 0.94F;
    style.stipple = true;
    style.junction = Motif::Diamond;
    if (!layout.usable) {
        const PanelMetric m = panelMetric(target.width(), target.height());
        PanelFrame frame(target, PanelRect{0, 0, target.width(), target.height()}, m, style);
        frame.draw();
        return;
    }
    PanelFrame frame(target, layout.frameBounds, metric, style);
    const int rows = frame.rowCount();
    const int cells = metric.cellsIn(frame.interior().w);
    const int extra = std::max(0, metric.rowsIn(layout.detail.h) - 2);
    frame.addRule(1);
    frame.addRule(3);
    frame.addDivider(cells / 2, 4, rows - 8 - extra - 4);
    frame.addRule(rows - 8 - extra);
    frame.addRule(rows - 6 - extra);
    frame.addRule(rows - 3);
    frame.draw();

    // ---- 1. the header ------------------------------------------------------
    const PanelRect& header = layout.header;
    const std::string title = state.counterName.empty() ? "THE COUNTER" : state.counterName;
    drawInvertedFill(target, header, metric, 0, 0, cellsOf(title) + 2, kGoldInk, alpha);
    drawCellTextKnockout(target, header, metric, 1, 0, title, kKnockoutInk, alpha);
    int cell = cellsOf(title) + 3;
    const std::string att = state.attitude.empty() ? "NEUTRAL" : state.attitude;
    const Rgb attInk = dialogueAttitudeInk(att);
    cell += drawCellText(target, header, metric, cell, 0, state.keeperName, ink.prose, alpha);
    cell += drawCellText(target, header, metric, cell, 0, " > ", kDimInk, alpha);
    cell += drawCellText(target, header, metric, cell, 0, att, attInk, alpha);
    // YOUR PURSE and THEIRS, right-aligned: the keeper's coin is the reserve
    // a sale is paid out of, gold while it covers the row under the cursor,
    // red when it doesn't.
    const std::string keeperCoin =
        (state.keeperName.empty() ? std::string("THEY") : state.keeperName) + " HAS " +
        coinText(state.keeperCoin);
    const std::string purse = "YOU " + coinText(state.playerCoin) + "   " +
                              (state.heatQuestioned ? "HEAT " + std::to_string(state.heat) + "   "
                                                    : std::string());
    const int purseCells = cellsOf(purse) + cellsOf(keeperCoin);
    if (state.attitudeScore >= 0 && cell + 2 + kAttitudeMeterCells + purseCells + 2 < cells) {
        (void)drawAttitudeMeter(target, header, metric, cell + 2, 0, state.attitudeScore, attInk,
                                alpha);
    }
    // The keeper's coin is the number a sale is paid out of: gold while it
    // covers the row under the cursor, red when it doesn't.
    const TradeRow* picked = selectedRow(state);
    const bool keeperShort = state.activeColumn == 1 && picked != nullptr && !picked->refused &&
                             picked->price > state.keeperCoin;
    drawCellTextRight(target, header, metric, 0, 0, keeperCoin, keeperShort ? kAlertInk : kGoldInk,
                      alpha);
    drawCellTextRight(target, header, metric, cellsOf(keeperCoin), 0, purse,
                      state.heatRefused ? kAlertInk : panelInk().prose, alpha);

    // ---- 2. the mode row: BUY | SELL, and the pack filter ---------------------
    const PanelRect& mode = layout.modeRow;
    const auto toggle = [&](int at, int width, const char* word, bool on, bool live) {
        if (on) {
            drawInvertedFill(target, mode, metric, at, 0, width, kGoldInk, alpha);
            drawCellTextKnockout(target, mode, metric, at + 1, 0, word, kKnockoutInk, alpha);
        } else {
            drawCellText(target, mode, metric, at + 1, 0, word, live ? ink.prose : kDimInk, alpha);
        }
    };
    toggle(layout.buyCell, layout.buyCells, "BUY", state.activeColumn == 0, true);
    toggle(layout.sellCell, layout.sellCells, "SELL", state.activeColumn == 1, state.counterBuys);
    if (layout.filterCell[0] > layout.sellCell + layout.sellCells + 4 + cellsOf(state.filterKeys)) {
        drawCellText(target, mode, metric, layout.filterCell[0] - cellsOf(state.filterKeys) - 2, 0,
                     state.filterKeys, ink.key, 0.9F * alpha);
        for (int i = 0; i < kTradeFilterCount; ++i) {
            const std::string name = static_cast<std::size_t>(i) < state.filterNames.size()
                                         ? state.filterNames[static_cast<std::size_t>(i)]
                                         : std::string("?");
            if (i == state.packFilter) {
                drawInvertedFill(target, mode, metric, layout.filterCell[i], 0,
                                 layout.filterCells[i], kGoldInk, 0.85F * alpha);
                drawCellTextKnockout(target, mode, metric, layout.filterCell[i] + 1, 0, name,
                                     kKnockoutInk, alpha);
            } else {
                drawCellText(target, mode, metric, layout.filterCell[i] + 1, 0, name, kDimInk,
                             alpha);
            }
        }
    }

    // ---- 3. the two panes ---------------------------------------------------
    drawPane(target, layout.leftPane, metric, state, true, layout.listSlots, alpha);
    drawPane(target, layout.rightPane, metric, state, false, layout.listSlots, alpha);
    if (state.loadBudget > 0) {
        // The load rides the pack pane's own air row: what a buy costs your legs.
        const std::string load =
            "LOAD " + std::to_string(state.loadDrams) + "/" + std::to_string(state.loadBudget);
        const PanelRect air{layout.rightPane.x, layout.rightPane.y + metric.cellH(),
                            layout.rightPane.w, metric.cellH()};
        drawCellText(target, air, metric, 1, 0, load,
                     state.loadDrams > state.loadBudget ? kAlertInk : kDimInk, 0.9F * alpha);
    }

    // ---- 4. the haggle slider -------------------------------------------------
    const PanelRect& slide = layout.slideRow;
    const bool past = pastReach(state);
    drawCellText(target, slide, metric, 0, 0, "HAGGLE", ink.key, alpha);
    drawCellText(target, slide, metric, 7, 0, padLeft(std::to_string(state.slider) + "%", 4),
                 past ? kAlertInk : ink.number, alpha);
    drawSlider(target, layout, state, alpha);
    const std::string reachText =
        state.reach <= 0 ? "WON'T COME DOWN" : "REACH " + std::to_string(state.reach) + "%";
    drawCellTextRight(target, slide, metric, 0, 0, reachText,
                      state.reach <= 0 ? kAlertInk : kGoldInk, alpha);

    // ---- 5. the detail: the deal, then the words -------------------------------
    const PanelRect& detail = layout.detail;
    if (picked != nullptr) {
        std::string deal;
        Rgb dealInk = kGoldInk;
        if (state.activeColumn == 0) {
            if (picked->count <= 0) {
                deal = picked->name + " -- SOLD OUT.";
                dealInk = kAlertInk;
            } else {
                deal = "ASKING " + coinText(listOf(*picked)) + "   AT THE SLIDER " +
                       coinText(picked->price) + "   FOR THE " + picked->name;
            }
        } else if (picked->refused) {
            deal = picked->reason.empty() ? "THEY WON'T TAKE IT." : picked->reason;
            dealInk = kAlertInk;
        } else {
            deal = "THEY OFFER " + coinText(listOf(*picked)) + "   AT THE SLIDER " +
                   coinText(picked->price) + "   FOR THE " + picked->name;
            if (picked->price > state.keeperCoin) {
                deal += "   -- THEY HAVE " + coinText(state.keeperCoin);
                dealInk = kTheirsInk;
            }
        }
        if (past && !(state.activeColumn == 0 && picked->count <= 0) && !picked->refused) {
            deal += "   -- PAST THEIR REACH";
            dealInk = kAlertInk;
        }
        // LAYOUT PASS (P15+): the deal turns over at its words when the
        // detail has the rows for it; the second line moves down one.
        const int detailRows = metric.rowsIn(detail.h);
        int next = 1;
        if (cellsOf(deal) > cells - 2 && detailRows > 2) {
            const std::vector<std::string> dealLines =
                wrapText(deal, static_cast<std::size_t>(cells - 2));
            for (std::size_t i = 0; i < dealLines.size() && i + 1 < static_cast<std::size_t>(detailRows); ++i) {
                drawCellText(target, detail, metric, 1, static_cast<int>(i), dealLines[i], dealInk,
                             alpha);
                next = static_cast<int>(i) + 1;
            }
        } else {
            drawCellText(target, detail, metric, 1, 0, clipCells(deal, cells - 2), dealInk, alpha);
        }
        const auto second = [&](const std::string& line, Rgb lineInk, float lineAlpha) {
            if (next < detailRows && cellsOf(line) > cells - 2 && next + 1 < detailRows) {
                const std::vector<std::string> parts =
                    wrapText(line, static_cast<std::size_t>(cells - 2));
                for (std::size_t i = 0; i < parts.size() && next < detailRows; ++i, ++next) {
                    drawCellText(target, detail, metric, 1, next, parts[i], lineInk, lineAlpha);
                }
                return;
            }
            drawCellText(target, detail, metric, 1, next, clipCells(line, cells - 2), lineInk,
                         lineAlpha);
        };
        if (state.haggling) {
            // Phase 10's argument, still reachable (tradeOpenHaggle): the
            // numbers on the detail's second row, the Gull's own words.
            std::string stars;
            for (int i = 0; i < std::max(0, state.patience); ++i) {
                stars += '*';
            }
            const std::string argue = "ARGUING " + state.haggleItem + "   THEY SAY " +
                                      coinText(state.asking) + "   YOU SAY " +
                                      coinText(state.offer) + "   PATIENCE " +
                                      (stars.empty() ? std::string("GONE") : stars);
            second(argue, kGoldInk, alpha);
        } else if (!state.statusLine.empty()) {
            second(state.statusLine, state.statusError ? kAlertInk : kWarmInk, alpha);
        } else if (!picked->desc.empty()) {
            second(picked->desc, ink.prose, 0.9F * alpha);
        }
    } else {
        drawCellText(target, detail, metric, 1, 0,
                     state.activeColumn == 0 ? "NOTHING ON THE SHELF TO BUY."
                                             : "NOTHING TO SELL HERE.",
                     kDimInk, alpha);
        if (!state.statusLine.empty()) {
            drawCellText(target, detail, metric, 1, 1, clipCells(state.statusLine, cells - 2),
                         state.statusError ? kAlertInk : kWarmInk, alpha);
        }
    }

    // ---- 6. the foot: the running total, then the keys -------------------------
    const PanelRect& foot = layout.foot;
    const std::int32_t net = state.earnedCoin - state.spentCoin;
    const std::string totalLine =
        "THIS VISIT   BOUGHT " + std::to_string(state.boughtCount) + " FOR " +
        coinText(state.spentCoin) + "   SOLD " + std::to_string(state.soldCount) + " FOR " +
        coinText(state.earnedCoin) + "   NET " + (net > 0 ? "+" : "") + coinText(net);
    drawCellText(target, foot, metric, 1, 0, clipCells(totalLine, cells - 2), ink.prose, alpha);
    struct KeyVerb {
        std::string key;
        std::string verb;
    };
    const std::array<KeyVerb, 5> keys{{
        {state.confirmKey, state.activeColumn == 0 ? "BUY" : "SELL"},
        {state.slideKeys, "HAGGLE"},
        {state.toggleKey, state.activeColumn == 0 ? "TO SELLING" : "TO BUYING"},
        {state.filterKeys, "WHAT KIND"},
        {state.backKey, "BACK TO TALK"},
    }};
    int at = 1;
    for (const KeyVerb& kv : keys) {
        if (at + cellsOf(kv.key) + cellsOf(kv.verb) + 1 > cells - 1) {
            break;
        }
        at += drawCellText(target, foot, metric, at, 1, kv.key, ink.key, alpha) + 1;
        at += drawCellText(target, foot, metric, at, 1, kv.verb, kDimInk, alpha) + 4;
    }

    // ---- 7. the confirm, over everything --------------------------------------
    if (state.confirmOpen) {
        drawConfirm(target, layout, state, alpha);
    }
}

}  // namespace granadad::render
