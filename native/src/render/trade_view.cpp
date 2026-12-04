#include "granadad/render/trade_view.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "granadad/render/hud.hpp"
#include "granadad/render/panel.hpp"

namespace granadad::render {

namespace {

constexpr Rgb kWarmInk{0.58F, 0.86F, 0.56F};
constexpr Rgb kGoldInk{0.92F, 0.78F, 0.42F};
constexpr Rgb kAlertInk{0.92F, 0.42F, 0.34F};
constexpr Rgb kDimInk{0.56F, 0.54F, 0.50F};
constexpr Rgb kKnockoutInk{0.05F, 0.05F, 0.06F};

[[nodiscard]] Rgb attitudeColour(std::string_view attitude) noexcept {
    if (attitude == "HOSTILE") {
        return kAlertInk;
    }
    if (attitude == "COLD") {
        return Rgb{0.82F, 0.62F, 0.42F};
    }
    if (attitude == "WARM" || attitude == "FRIEND" || attitude == "KIN") {
        return kWarmInk;
    }
    return kGoldInk;
}

[[nodiscard]] std::string upperAscii(std::string_view text) {
    std::string out(text);
    for (char& ch : out) {
        if (ch >= 'a' && ch <= 'z') {
            ch = static_cast<char>(ch - 'a' + 'A');
        }
    }
    return out;
}

[[nodiscard]] std::string signedPct(std::int32_t pct) {
    return (pct >= 0 ? "+" : "") + std::to_string(pct) + "%";
}

[[nodiscard]] std::string clipCells(std::string_view text, int maxCells) {
    if (maxCells <= 0) {
        return {};
    }
    if (static_cast<int>(text.size()) <= maxCells) {
        return std::string(text);
    }
    if (maxCells <= 3) {
        return std::string(text.substr(0, static_cast<std::size_t>(maxCells)));
    }
    return std::string(text.substr(0, static_cast<std::size_t>(maxCells - 3))) + "...";
}

void drawColumnRows(Framebuffer& target, const PanelRect& pane, const PanelMetric& metric,
                    const std::vector<TradeRow>& rows, int cursor, bool active, bool isBuyColumn,
                    bool counterBuys, float alpha) {
    const PanelInk& ink = panelInk();
    const int colCells = metric.cellsIn(pane.w);
    const int maxRows = metric.rowsIn(pane.h);
    if (maxRows <= 0 || colCells <= 4) {
        return;
    }

    // Column heading on row 0, with a 1-row breather (row 1) so the active
    // heading's inverted accent fill never merges into row 0's selection bar.
    const std::string heading = isBuyColumn ? "SHOP STOCK" : "YOUR PACK";
    if (active) {
        drawInvertedFill(target, pane, metric, 0, 0, static_cast<int>(heading.size()), kGoldInk,
                         alpha);
        drawCellTextKnockout(target, pane, metric, 0, 0, heading, kKnockoutInk, alpha);
    } else {
        drawCellText(target, pane, metric, 0, 0, heading, kDimInk, alpha);
    }

    const int listSlots = maxRows - 2;
    if (listSlots <= 0) {
        return;
    }

    if (!isBuyColumn && !counterBuys) {
        drawCellText(target, pane, metric, 0, 2, "THIS COUNTER DOES NOT BUY.", kDimInk, alpha);
        return;
    }
    if (rows.empty()) {
        drawCellText(target, pane, metric, 0, 2,
                     isBuyColumn ? "SHELF IS EMPTY." : "NOTHING UNWORN TO SELL.", kDimInk, alpha);
        return;
    }

    const int clampedCursor = std::clamp(cursor, 0, static_cast<int>(rows.size()) - 1);
    int scroll = 0;
    if (clampedCursor >= listSlots) {
        scroll = clampedCursor - listSlots + 1;
    }

    for (int vis = 0; vis < listSlots; ++vis) {
        const int idx = scroll + vis;
        if (idx >= static_cast<int>(rows.size())) {
            break;
        }
        const TradeRow& row = rows[static_cast<std::size_t>(idx)];
        const int r = vis + 2;
        const bool selected = active && idx == clampedCursor;

        std::string rightTag;
        if (isBuyColumn) {
            if (row.count <= 0) {
                rightTag = "OUT";
            } else {
                rightTag = "X" + std::to_string(row.count) + "  " + std::to_string(row.price) + "C";
            }
        } else {
            if (row.refused) {
                rightTag = "REFUSED";
            } else {
                rightTag = "X" + std::to_string(row.count) + "  " + std::to_string(row.price) + "C";
            }
        }

        const int rightWidth = static_cast<int>(rightTag.size());
        const int nameBudget = std::max(4, colCells - rightWidth - 2);
        std::string label = row.name;
        if (!isBuyColumn && row.stolen) {
            label += " THEIRS";
        }
        label = clipCells(label, nameBudget);

        if (selected) {
            const Rgb fill = (row.refused || (isBuyColumn && row.count <= 0)) ? kAlertInk : kGoldInk;
            drawInvertedFill(target, pane, metric, 0, r, colCells, fill, alpha);
            drawCellTextKnockout(target, pane, metric, 0, r, label, kKnockoutInk, alpha);
            drawCellTextKnockout(target, pane, metric,
                                 std::max(0, colCells - rightWidth), r, rightTag, kKnockoutInk,
                                 alpha);
        } else {
            Rgb textInk = ink.prose;
            Rgb priceInk = kGoldInk;
            if (row.refused || (isBuyColumn && row.count <= 0)) {
                textInk = kDimInk;
                priceInk = kAlertInk;
            } else if (!isBuyColumn && row.stolen) {
                textInk = Rgb{0.92F, 0.68F, 0.40F};
            }
            drawCellText(target, pane, metric, 0, r, label, textInk, alpha);
            drawCellTextRight(target, pane, metric, 0, r, rightTag, priceInk, alpha);
        }
    }
}

}  // namespace

void drawTrade(Framebuffer& target, const TradeViewState& state) {
    if (!state.open || state.openAmount <= 0.01F || target.width() <= 0 || target.height() <= 0) {
        return;
    }

    const PanelMetric metric = panelMetric(target.width(), target.height());
    const float alpha = std::clamp(state.openAmount, 0.0F, 1.0F);
    const PanelInk& ink = panelInk();

    const int marginX = std::max(metric.cellW() * 2, target.width() / 16);
    const int marginY = std::max(metric.cellH() * 2, target.height() / 12);
    const PanelRect bounds{marginX, marginY, target.width() - marginX * 2,
                           target.height() - marginY * 2};

    FrameStyle style;
    style.alpha = alpha;
    style.groundAlpha = 0.94F;
    style.stipple = true;

    PanelFrame frame(target, bounds, metric, style);
    const int totalRows = frame.rowCount();
    const int totalCells = metric.cellsIn(frame.interior().w);
    if (totalRows < 10 || totalCells < 36) {
        frame.draw();
        return;
    }

    // Row layout inside the bordered frame:
    //   row 0        : Header (counter name, keeper/attitude, purses, heat)
    //   row 1        : Rule
    //   rows 2..mid  : Two columns (SHOP STOCK | YOUR PACK)
    //   row mid+1    : Rule
    //   rows mid+2.. : Detail strip (item description + price/disposition + status)
    //   row foot-2   : Rule
    //   rows foot-1..: Running total + key hints (or Haggle counter sub-mode)
    const int footRows = state.haggling ? 3 : 2;
    const int detailRows = 3;
    const int footRuleRow = totalRows - footRows - 1;
    const int detailRuleRow = footRuleRow - detailRows - 1;
    const int listStartRow = 2;
    const int listRowCount = std::max(3, detailRuleRow - listStartRow);
    const int divCell = totalCells / 2;

    frame.addRule(1);
    frame.addDivider(divCell, listStartRow, listRowCount);
    frame.addRule(detailRuleRow);
    frame.addRule(footRuleRow);
    frame.draw();

    // --- 1. Header row (row 0) ----------------------------------------------
    const PanelRect header = frame.band(0, 1);
    const std::string title = upperAscii(state.counterName.empty() ? "COUNTER" : state.counterName);
    drawInvertedFill(target, header, metric, 0, 0, static_cast<int>(title.size()), kGoldInk, alpha);
    drawCellTextKnockout(target, header, metric, 0, 0, title, kKnockoutInk, alpha);

    const std::string att = upperAscii(state.attitude.empty() ? "NEUTRAL" : state.attitude);
    const std::string keeperTag = upperAscii(state.keeperName) + "  " + att;
    drawCellText(target, header, metric, static_cast<int>(title.size()) + 2, 0, keeperTag,
                 attitudeColour(att), alpha);

    std::string rightReadout =
        "PURSE " + std::to_string(state.playerCoin) + "C  KEEPER " +
        std::to_string(state.keeperCoin) + "C";
    if (state.heatQuestioned) {
        rightReadout += "  HEAT " + std::to_string(state.heat);
    }
    drawCellTextRight(target, header, metric, 0, 0, rightReadout,
                      state.heatRefused ? kAlertInk : kGoldInk, alpha);

    // --- 2. Two columns (SHOP STOCK | YOUR PACK) ----------------------------
    const PanelRect listBand = frame.band(listStartRow, listRowCount);
    const int leftW = divCell * metric.cellW();
    const int rightX = listBand.x + (divCell + 2) * metric.cellW();
    const int rightW = std::max(0, (listBand.x + listBand.w) - rightX);
    const PanelRect leftPane{listBand.x, listBand.y, leftW, listBand.h};
    const PanelRect rightPane{rightX, listBand.y, rightW, listBand.h};

    drawColumnRows(target, leftPane, metric, state.shopRows, state.leftCursor,
                   state.activeColumn == 0, true, state.counterBuys, alpha);
    drawColumnRows(target, rightPane, metric, state.packRows, state.rightCursor,
                   state.activeColumn == 1, false, state.counterBuys, alpha);

    // --- 3. Detail strip (price, disposition, description, status) ----------
    const PanelRect detail = frame.band(detailRuleRow + 1, detailRows);
    const TradeRow* selected = nullptr;
    if (state.activeColumn == 0 && !state.shopRows.empty()) {
        const int idx = std::clamp(state.leftCursor, 0, static_cast<int>(state.shopRows.size()) - 1);
        selected = &state.shopRows[static_cast<std::size_t>(idx)];
    } else if (state.activeColumn == 1 && !state.packRows.empty()) {
        const int idx = std::clamp(state.rightCursor, 0, static_cast<int>(state.packRows.size()) - 1);
        selected = &state.packRows[static_cast<std::size_t>(idx)];
    }

    std::string priceLine;
    if (selected != nullptr) {
        Rgb priceInk = kGoldInk;
        if (state.activeColumn == 0) {
            priceLine = selected->count <= 0
                            ? (selected->name + " - SOLD OUT")
                            : ("ASKING " + std::to_string(selected->price) + "C FOR " +
                               selected->name);
            if (selected->count <= 0) {
                priceInk = kAlertInk;
            }
        } else if (selected->refused) {
            priceLine = selected->reason.empty() ? "REFUSED." : selected->reason;
            priceInk = kAlertInk;
        } else {
            priceLine = "OFFER " + std::to_string(selected->price) + "C FOR " + selected->name;
            if (!selected->reason.empty()) {
                priceLine += " - " + selected->reason;
                priceInk = Rgb{0.92F, 0.68F, 0.40F};
            }
        }
        drawCellText(target, detail, metric, 0, 0, clipCells(priceLine, totalCells), priceInk, alpha);

        const std::string termsLine =
            "DISPOSITION " + att + "  STREETWISE " + std::to_string(state.playerStreetwise) +
            " VS " + std::to_string(state.keeperStreetwise) + "  GUILD " +
            signedPct(state.guildPercent);
        drawCellText(target, detail, metric, 0, 1, clipCells(termsLine, totalCells), kDimInk, alpha);
    } else {
        drawCellText(target, detail, metric, 0, 0, "SELECT AN ITEM TO TRADE.", kDimInk, alpha);
    }

    // Avoid repeating the exact same refusal sentence on both row 0 and row 2:
    // when statusLine matches priceLine, fall back to the item's description.
    if (!state.statusLine.empty() && state.statusLine != priceLine) {
        drawCellText(target, detail, metric, 0, 2, clipCells(state.statusLine, totalCells),
                     state.statusError ? kAlertInk : kWarmInk, alpha);
    } else if (selected != nullptr && !selected->desc.empty()) {
        drawCellText(target, detail, metric, 0, 2, clipCells(selected->desc, totalCells), ink.prose,
                     alpha);
    }

    // --- 4. Footer strip: Running total + key hints OR Haggle sub-mode ------
    const PanelRect foot = frame.band(footRuleRow + 1, footRows);
    const std::int32_t net = state.earnedCoin - state.spentCoin;
    const std::string spentStr =
        state.spentCoin > 0 ? ("-" + std::to_string(state.spentCoin) + "C") : "0C";
    const std::string earnedStr =
        state.earnedCoin > 0 ? ("+" + std::to_string(state.earnedCoin) + "C") : "0C";
    const std::string netStr =
        net > 0 ? ("+" + std::to_string(net) + "C") : (std::to_string(net) + "C");
    const std::string totalLine =
        "TOTAL  BOUGHT " + std::to_string(state.boughtCount) + " (" + spentStr + ")  SOLD " +
        std::to_string(state.soldCount) + " (" + earnedStr + ")  NET " + netStr;
    drawCellText(target, foot, metric, 0, 0, clipCells(totalLine, totalCells), ink.prose, alpha);

    if (state.haggling) {
        const std::string hLine =
            "HAGGLE " + upperAscii(state.haggleItem) + "  " +
            (state.haggleSelling ? "OFFERED " : "ASKING ") + std::to_string(state.asking) +
            "C  YOUR NUMBER " + std::to_string(state.offer) + "C  PATIENCE " +
            std::to_string(state.patience);
        drawCellText(target, foot, metric, 0, 1, clipCells(hLine, totalCells), kGoldInk, alpha);
        drawCellText(target, foot, metric, 0, 2,
                     "LEFT/RIGHT OFFER  ENTER BID  T TAKE PRICE  ESC CANCEL", kDimInk, alpha);
    } else {
        const std::string keysLine =
            state.activeColumn == 0
                ? "ENTER BUY  H HAGGLE  TAB YOUR PACK  UP/DOWN MOVE  ESC BACK"
                : "ENTER SELL  H HAGGLE  TAB SHOP STOCK  UP/DOWN MOVE  ESC BACK";
        drawCellText(target, foot, metric, 0, 1, clipCells(keysLine, totalCells), kDimInk, alpha);
    }
}

}  // namespace granadad::render
