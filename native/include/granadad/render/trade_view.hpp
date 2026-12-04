#pragma once

// PHASE 10 (OBLIVION-PLAN section 8.4): THE TWO-COLUMN TRADE PAGE.
//
// Built strictly on the terminal panel vocabulary (panel.hpp):
//   - Top header band: counter name (inverted fill), keeper + attitude,
//     player purse, keeper purse, and Watch heat when hot.
//   - Two columns side-by-side: SHOP STOCK (left) and YOUR PACK (right),
//     separated by a PanelFrame divider; Tab swaps the active column.
//   - Detail strip: selected item's description + live price & disposition
//     breakdown (attitude, Streetwise vs. keeper, guild term, or refusal).
//   - Footer strip: running session total (bought/sold/net) + key hints, OR
//     the active Haggle sub-mode counter when haggling over a highlighted item.
//
// Pure render view: holds no simulation state and draws directly into a
// Framebuffer, so headless tests and screenshots prove every pixel.

#include <cstdint>
#include <string>
#include <vector>

#include "granadad/render/framebuffer.hpp"

namespace granadad::render {

struct TradeRow {
    std::string itemId;
    std::string name;
    std::int32_t count = 0;
    std::int32_t price = 0;
    bool stolen = false;
    bool refused = false;
    std::string reason;
    std::string desc;
};

struct TradeViewState {
    bool open = false;
    std::string counterName;
    std::string keeperName;
    std::string attitude;
    std::int32_t playerCoin = 0;
    std::int32_t keeperCoin = 0;
    std::int32_t playerStreetwise = 0;
    std::int32_t keeperStreetwise = 0;
    std::int32_t guildPercent = 0;
    std::int32_t heat = 0;
    bool heatQuestioned = false;
    bool heatRefused = false;
    bool counterBuys = false;

    /// 0 = shop stock (left), 1 = player carried (right).
    int activeColumn = 0;
    int leftCursor = 0;
    int rightCursor = 0;
    std::vector<TradeRow> shopRows;
    std::vector<TradeRow> packRows;

    /// Running totals for the current visit at the counter.
    std::int32_t boughtCount = 0;
    std::int32_t spentCoin = 0;
    std::int32_t soldCount = 0;
    std::int32_t earnedCoin = 0;

    /// Last transaction or refusal message.
    std::string statusLine;
    bool statusError = false;

    /// Existing Haggle sub-mode overlaid in the foot when active.
    bool haggling = false;
    bool haggleSelling = false;
    std::string haggleItem;
    std::int32_t asking = 0;
    std::int32_t offer = 0;
    std::int32_t patience = 0;

    float openAmount = 1.0F;
};

/// Draws the two-column trade page into `target`. No-op when `!state.open`.
void drawTrade(Framebuffer& target, const TradeViewState& state);

}  // namespace granadad::render
