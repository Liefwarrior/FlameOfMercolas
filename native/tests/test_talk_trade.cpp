#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "granadad/render/container_view.hpp"
#include "granadad/render/dialogue_view.hpp"
#include "granadad/render/framebuffer.hpp"
#include "granadad/render/trade_view.hpp"
#include "granadad/sim/barter.hpp"
#include "granadad/sim/shops.hpp"

// PHASE 15+ (LANE T) -- TALK AND TRADE. The haggle slider's sim (reach,
// ground, verdict, the coin-loop guard), the service row on the conversation
// band, and the barter and container pages' hit-tests inverting what they draw.

using namespace granadad;

namespace {

sim::HaggleTerms buyTerms(sim::Attitude attitude, std::int32_t player, std::int32_t keeper) {
    sim::HaggleTerms terms;
    terms.basePrice = 10;
    terms.attitude = attitude;
    terms.playerSkill = player;
    terms.merchantSkill = keeper;
    terms.goods = sim::Goods::BuyItem;
    return terms;
}

}  // namespace

TEST_CASE("LANE T: the keeper's reach is attitude plus Streetwise, and a hostile keeper won't move") {
    using sim::Attitude;
    CHECK(sim::haggleReach(buyTerms(Attitude::Hostile, 100, 0)) == 0);
    // Each band warmer gives more ground, at an even Streetwise.
    std::int32_t last = -1;
    for (Attitude a : {Attitude::Cold, Attitude::Neutral, Attitude::Warm, Attitude::Friend,
                       Attitude::Kin}) {
        const std::int32_t reach = sim::haggleReach(buyTerms(a, 20, 20));
        CHECK(reach > last);
        CHECK(reach <= sim::kHaggleSlideMax);
        last = reach;
    }
    // The gap is clamped: no skill opens the whole slider on its own.
    CHECK(sim::skillReachPercent(100, 0) == 20);
    CHECK(sim::skillReachPercent(0, 100) == -30);
    // Deterministic: the same terms give the same reach, every time.
    CHECK(sim::haggleReach(buyTerms(Attitude::Neutral, 13, 27)) ==
          sim::haggleReach(buyTerms(Attitude::Neutral, 13, 27)));
}

TEST_CASE("LANE T: a buy slides from asking to reserve and never past it") {
    const sim::HaggleTerms terms = buyTerms(sim::Attitude::Neutral, 30, 10);
    const sim::SlideGround ground = sim::slideGround(terms);
    CHECK(ground.atZero == sim::askingPrice(terms));
    CHECK(ground.atFull == sim::reservePrice(terms));
    CHECK(ground.atFull <= ground.atZero);
    std::int32_t prev = ground.atZero;
    for (int s = 0; s <= sim::kHaggleSlideMax; s += 5) {
        const std::int32_t p = sim::slidPrice(terms, s);
        CHECK(p <= prev);
        CHECK(p >= ground.atFull);
        prev = p;
    }
    CHECK(sim::slidPrice(terms, 0) == ground.atZero);
    CHECK(sim::slidPrice(terms, 100) == ground.atFull);
    // Clamped either side of the travel.
    CHECK(sim::slidPrice(terms, -40) == ground.atZero);
    CHECK(sim::slidPrice(terms, 400) == ground.atFull);
}

TEST_CASE("LANE T: the slider's deed is what pushing costs, and past the reach is no deal") {
    const sim::HaggleTerms terms = buyTerms(sim::Attitude::Neutral, 20, 20);
    const std::int32_t reach = sim::haggleReach(terms);
    REQUIRE(reach > 4);

    const sim::SlideVerdict asking = sim::slideVerdict(terms, 0);
    CHECK(asking.struck);
    CHECK(asking.deed == sim::Deed::PaidAsking);
    CHECK(asking.effort == 0);

    const sim::SlideVerdict fair = sim::slideVerdict(terms, reach / 2);
    CHECK(fair.struck);
    CHECK(fair.deed == sim::Deed::HaggledFair);
    CHECK(fair.effort == 1);

    const sim::SlideVerdict hard = sim::slideVerdict(terms, reach);
    CHECK(hard.struck);
    CHECK(hard.deed == sim::Deed::HaggledHard);
    CHECK(hard.effort == 2);
    CHECK(hard.price == sim::slidPrice(terms, reach));

    const sim::SlideVerdict past = sim::slideVerdict(terms, reach + 1);
    CHECK_FALSE(past.struck);
    CHECK(past.effort == 0);
}

TEST_CASE("LANE T: a slid sale never pays more than the counter's sell cap (no coin loop)") {
    for (std::int32_t base : {1, 4, 10, 45, 120}) {
        for (sim::Attitude a : {sim::Attitude::Cold, sim::Attitude::Neutral, sim::Attitude::Kin}) {
            sim::HaggleTerms terms = buyTerms(a, 100, 0);
            terms.basePrice = base;
            terms.goods = sim::Goods::SellItem;
            // The cap the counter itself sets (Phase 10's coin-loop guard).
            terms.maxSellReserve = sim::counterMaxSellPrice(base, a, 100, 0, 0);
            const sim::SlideGround ground = sim::slideGround(terms);
            CHECK(ground.atFull >= ground.atZero);
            CHECK(ground.atFull <= terms.maxSellReserve);
            for (int s = 0; s <= sim::kHaggleSlideMax; s += 10) {
                CHECK(sim::slidPrice(terms, s) <= terms.maxSellReserve);
            }
            // And the same item bought back at this counter, slid all the way
            // down, still costs more than the sale could fetch (or both are
            // the one-coin floor): buy low, sell high mints nothing.
            sim::HaggleTerms back = terms;
            back.goods = sim::Goods::BuyItem;
            back.maxSellReserve = 0;
            const std::int32_t buyFloor = sim::slidPrice(back, 100);
            CHECK((buyFloor > ground.atFull || (buyFloor == 1 && ground.atFull == 1)));
        }
    }
}

TEST_CASE("LANE T: the service row lays out its buttons and a click finds the one it hit") {
    render::DialogueViewState state;
    state.open = true;
    state.speaker = "BRANN";
    state.line = "GOOD SCALES.";
    state.topics = {"TELL ME ABOUT...", "THE VANISHED CLERK", "BUY THEM A DRINK"};
    state.askedRows = {1};
    state.services = {{"", "WARES", false, false}, {"ESC", "SAY NO MORE", false, true}};

    const std::vector<render::PanelRect> rects = render::dialogueServiceRects(state, 1920, 1080);
    REQUIRE(rects.size() == 2U);
    CHECK_FALSE(rects[0].empty());
    CHECK_FALSE(rects[1].empty());
    // The services run left to right; GOODBYE stands apart on the right.
    CHECK(rects[0].right() < rects[1].x);
    CHECK(rects[1].x > 1920 / 2);
    // Both sit below the middle of the frame, clear of the speaker's face.
    CHECK(rects[0].y > 1080 / 2);
    for (std::size_t i = 0; i < rects.size(); ++i) {
        const render::PanelRect& r = rects[i];
        CHECK(render::dialogueServiceAtPixel(state, 1920, 1080, r.x + r.w / 2, r.y + r.h / 2) ==
              static_cast<int>(i));
    }
    CHECK(render::dialogueServiceAtPixel(state, 1920, 1080, 960, 540) == -1);

    // No services: no row, nothing to click.
    state.services.clear();
    CHECK(render::dialogueServiceRects(state, 1920, 1080).empty());

    // Drawing with an asked row and a service row stays inside the frame.
    state.services = {{"", "WARES", true, false}};
    render::Framebuffer fb(1280, 720);
    render::drawDialogue(fb, state);
}

TEST_CASE("LANE T: the barter screen's hit-test inverts its layout") {
    render::TradeViewState state;
    state.open = true;
    state.counterName = "BRANN'S CHANDLERY";
    state.keeperName = "BRANN";
    state.filterNames = {"ALL", "WEAPONS", "ARMOUR", "CONSUMABLES", "GEAR", "GOODS"};
    state.shopRows = {{"lantern", "LANTERN", 4, 10, false, false, "", ""},
                      {"rope", "ROPE", 4, 6, false, false, "", ""}};
    state.reach = 40;
    state.slider = 20;

    const render::TradeLayout layout = render::tradeLayout(state, 1920, 1080);
    REQUIRE(layout.usable);
    const int cw = layout.metric.cellW();
    const int ch = layout.metric.cellH();

    // The second shop row.
    const render::TradeHit row = render::tradeHitAt(state, 1920, 1080, layout.leftPane.x + 4 * cw,
                                                    layout.leftPane.y + 3 * ch + ch / 2);
    CHECK(row.kind == render::TradeHitKind::Row);
    CHECK(row.column == 0);
    CHECK(row.value == 1);

    // The slider, at either end of its track and its middle.
    const int sy = layout.track.y + layout.track.h / 2;
    const render::TradeHit lo = render::tradeHitAt(state, 1920, 1080, layout.track.x, sy);
    const render::TradeHit mid =
        render::tradeHitAt(state, 1920, 1080, layout.track.x + layout.track.w / 2, sy);
    const render::TradeHit hi = render::tradeHitAt(state, 1920, 1080, layout.track.right(), sy);
    CHECK(lo.kind == render::TradeHitKind::Slider);
    CHECK(lo.value == 0);
    CHECK(mid.value == 50);
    CHECK(hi.value == 100);

    // The toggles.
    const int my = layout.modeRow.y + ch / 2;
    CHECK(render::tradeHitAt(state, 1920, 1080, layout.modeRow.x + layout.sellCell * cw + cw, my)
              .kind == render::TradeHitKind::Sell);

    // The confirm box is modal: only its answers hit.
    state.confirmOpen = true;
    state.confirmTitle = "SELL SHORT?";
    state.confirmLine = "FENNER HAS 2C, NOT 4C.";
    const render::TradeLayout modal = render::tradeLayout(state, 1920, 1080);
    CHECK(render::tradeHitAt(state, 1920, 1080, modal.confirmYes.x + 2, modal.confirmYes.y + 2)
              .kind == render::TradeHitKind::ConfirmYes);
    CHECK(render::tradeHitAt(state, 1920, 1080, modal.confirmNo.x + 2, modal.confirmNo.y + 2)
              .kind == render::TradeHitKind::ConfirmNo);
    CHECK(render::tradeHitAt(state, 1920, 1080, layout.track.x, sy).kind ==
          render::TradeHitKind::None);

    render::Framebuffer fb(1920, 1080);
    render::drawTrade(fb, state);
}

TEST_CASE("LANE T: the container page's hit-test skips the loose coin and finds TAKE ALL") {
    render::ContainerViewState state;
    state.open = true;
    state.title = "OX GULLBANE";
    state.kind = "THE DEAD";
    state.filterNames = {"ALL", "WEAPONS", "ARMOUR", "CONSUMABLES", "GEAR", "GOODS"};
    state.theirRows = {{"cudgel", "CUDGEL", 1, 40, 6, false, false, ""},
                       {"boots", "BOOTS", 1, 30, 8, false, false, ""}};
    state.coin = 14;
    state.loadDrams = 151;
    state.loadBudget = 240;

    const render::ContainerLayout layout = render::containerLayout(state, 1920, 1080);
    REQUIRE(layout.usable);
    const int cw = layout.metric.cellW();
    const int ch = layout.metric.cellH();

    // Heading, air, LOOSE COIN, then CUDGEL, BOOTS.
    const render::ContainerHit boots = render::containerHitAt(
        state, 1920, 1080, layout.leftPane.x + 4 * cw, layout.leftPane.y + 4 * ch + ch / 2);
    CHECK(boots.kind == render::ContainerHitKind::Row);
    CHECK(boots.column == 0);
    CHECK(boots.value == 1);
    const render::ContainerHit coin = render::containerHitAt(
        state, 1920, 1080, layout.leftPane.x + 4 * cw, layout.leftPane.y + 2 * ch + ch / 2);
    CHECK(coin.kind == render::ContainerHitKind::None);

    CHECK(render::containerHitAt(state, 1920, 1080, layout.takeAll.x + 2, layout.takeAll.y + 2)
              .kind == render::ContainerHitKind::TakeAll);

    // The quantity prompt is modal.
    state.quantityOpen = true;
    state.quantityItem = "ROPE";
    state.quantity = 2;
    state.quantityMax = 5;
    const render::ContainerLayout modal = render::containerLayout(state, 1920, 1080);
    CHECK(render::containerHitAt(state, 1920, 1080, modal.quantityMore.x + 1,
                                 modal.quantityMore.y + 1)
              .kind == render::ContainerHitKind::QuantityMore);
    CHECK(render::containerHitAt(state, 1920, 1080, layout.takeAll.x + 2, layout.takeAll.y + 2)
              .kind == render::ContainerHitKind::None);

    // Owned: drawn red, and it still lays out.
    state.quantityOpen = false;
    state.owned = true;
    state.warning = "NOT YOURS.";
    CHECK(render::containerLayout(state, 1280, 720).usable);
    render::Framebuffer fb(1280, 720);
    render::drawContainer(fb, state);
}
