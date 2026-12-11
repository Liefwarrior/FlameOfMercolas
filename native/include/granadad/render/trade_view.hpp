#pragma once

// THE BARTER SCREEN (Phase 10's two-column trade page, reworked for Phase 15+).
//
// Oblivion's barter for FEEL, in this game's own words and its own terminal
// register (panel.hpp):
//
//   HEADER      the counter's name knocked out of a gold fill, the keeper and
//               their ATTITUDE (word and a 0-100 bar off the ledger), your
//               purse and THE KEEPER'S COIN -- the reserve a sale is paid out
//               of, always on screen while you choose.
//   MODE ROW    BUY | SELL, the toggle (it is the active column), and the
//               pack's category filter: ALL and the five ItemCategory words.
//   TWO PANES   SHOP STOCK on the left, YOUR PACK on the right, every price
//               shown AT THE SLIDER, so moving it moves the whole page.
//   HAGGLE      a 0-100 slider over the keeper's haggle ground with their
//               REACH marked on the track -- attitude plus Streetwise, no
//               dice. Inside the reach the deal strikes at the slid price;
//               past it the bar turns red and the keeper names where they stop.
//   DETAIL      the item's words and the deal line, or the last refusal.
//   FOOT        the running total for this visit and the keys.
//   CONFIRM     selling for more than the keeper has: a box over the page,
//               "THEY HAVE 9C. SELL IT FOR 9C?" -- they pay what they have.
//
// Pure render view: holds no simulation state and draws straight into a
// Framebuffer, so headless tests and screenshots prove every pixel. Every
// string, count and price arrives worded; the layout is cached by the caller's
// frame size only (tradeLayout is pure arithmetic, no allocation).

#include <cstdint>
#include <string>
#include <vector>

#include "granadad/render/framebuffer.hpp"
#include "granadad/render/panel.hpp"

namespace granadad::render {

struct TradeRow {
    std::string itemId;
    std::string name;
    std::int32_t count = 0;
    /// The price AT THE SLIDER (what ENTER strikes at, reach allowing).
    std::int32_t price = 0;
    bool stolen = false;
    bool refused = false;
    std::string reason;
    std::string desc;
    // PHASE 15+ (LANE T), appended so Phase 10's aggregate rows still build.
    /// The price at slider 0 -- their asking, or their opening offer. 0 means
    /// "the same as price".
    std::int32_t listPrice = 0;
    std::int32_t drams = 0;
};

/// The pack filter's tabs, in order: ALL then the five ItemCategory words.
inline constexpr int kTradeFilterCount = 6;

struct TradeViewState {
    bool open = false;
    std::string counterName;
    std::string keeperName;
    std::string attitude;
    /// 0..100 off the ledger's -100..100, or -1 for no bar.
    int attitudeScore = -1;
    std::int32_t playerCoin = 0;
    std::int32_t keeperCoin = 0;
    std::int32_t playerStreetwise = 0;
    std::int32_t keeperStreetwise = 0;
    std::int32_t guildPercent = 0;
    std::int32_t heat = 0;
    bool heatQuestioned = false;
    bool heatRefused = false;
    bool counterBuys = false;
    std::int32_t loadDrams = 0;
    std::int32_t loadBudget = 0;

    /// 0 = BUY (shop stock, left), 1 = SELL (your pack, right).
    int activeColumn = 0;
    int leftCursor = 0;
    int rightCursor = 0;
    std::vector<TradeRow> shopRows;
    /// Already filtered by `packFilter`.
    std::vector<TradeRow> packRows;
    /// 0 = ALL, 1..5 = ItemCategory + 1.
    int packFilter = 0;
    /// The filter tab words, kTradeFilterCount of them ("ALL", "WEAPONS"...).
    std::vector<std::string> filterNames;

    // --- the haggle slider ---------------------------------------------------
    /// 0..100: how much of the keeper's ground the player is claiming.
    int slider = 0;
    /// 0..100: how much of it they'll give up. Past it the bar goes red.
    int reach = 0;

    /// Running totals for the current visit at the counter.
    std::int32_t boughtCount = 0;
    std::int32_t spentCoin = 0;
    std::int32_t soldCount = 0;
    std::int32_t earnedCoin = 0;

    /// Last transaction or refusal message.
    std::string statusLine;
    bool statusError = false;

    // --- the oversell confirm ----------------------------------------------
    bool confirmOpen = false;
    std::string confirmTitle;
    std::string confirmLine;

    // --- the Phase 10 argument, still reachable from a test -----------------
    bool haggling = false;
    bool haggleSelling = false;
    std::string haggleItem;
    std::int32_t asking = 0;
    std::int32_t offer = 0;
    std::int32_t patience = 0;

    // --- the keys, in the vocabulary of whichever device last spoke ---------
    std::string confirmKey = "ENTER";
    std::string backKey = "ESC";
    /// The buy/sell toggle.
    std::string toggleKey = "TAB";
    /// The slider's own keys.
    std::string slideKeys = "LEFT RIGHT";
    /// The pack filter's keys.
    std::string filterKeys = "[ ]";

    float openAmount = 1.0F;
};

/// Where everything on the barter screen is, at a frame size: the same walk
/// drawTrade makes, exposed so the pointer router inverts exactly what was
/// drawn. Pure integer arithmetic over the frame size and the row counts.
struct TradeLayout {
    bool usable = false;
    PanelMetric metric;
    PanelRect frameBounds;
    PanelRect header;
    PanelRect modeRow;
    PanelRect leftPane;
    PanelRect rightPane;
    /// Rows of either pane given to the list (after its heading and air).
    int listSlots = 0;
    PanelRect slideRow;
    /// The slider's track, in pixels: 0% at track.x, 100% at track.right().
    PanelRect track;
    PanelRect detail;
    PanelRect foot;
    /// The BUY and SELL toggles on the mode row, in cells from modeRow.x.
    int buyCell = 0;
    int buyCells = 0;
    int sellCell = 0;
    int sellCells = 0;
    /// The filter tabs, cells from modeRow.x.
    int filterCell[kTradeFilterCount] = {};
    int filterCells[kTradeFilterCount] = {};
    /// The confirm box, and its two answers in pixels.
    PanelRect confirmBox;
    PanelRect confirmYes;
    PanelRect confirmNo;
};
[[nodiscard]] TradeLayout tradeLayout(const TradeViewState& state, int width, int height);

/// The first row a pane shows, with `cursor` kept on screen.
[[nodiscard]] int tradeScroll(int cursor, int rows, int slots) noexcept;

enum class TradeHitKind : std::uint8_t {
    None = 0,
    Row = 1,
    Buy = 2,
    Sell = 3,
    Filter = 4,
    Slider = 5,
    ConfirmYes = 6,
    ConfirmNo = 7,
};
struct TradeHit {
    TradeHitKind kind = TradeHitKind::None;
    /// Row: the column (0 shop, 1 pack). Filter: the tab.
    int column = 0;
    /// Row: index into that column's rows. Slider: 0..100.
    int value = -1;
};
/// What a pixel of the barter screen is. The confirm box, when up, is modal:
/// only its answers hit.
[[nodiscard]] TradeHit tradeHitAt(const TradeViewState& state, int width, int height, int px,
                                  int py);

/// Draws the barter screen into `target`. No-op when `!state.open`.
void drawTrade(Framebuffer& target, const TradeViewState& state);

}  // namespace granadad::render
