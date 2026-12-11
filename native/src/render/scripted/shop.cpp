// Scripted capture drivers: shop.
#include <algorithm>
#include <cmath>
#include "scripted.hpp"

namespace granadad::render {

namespace {

/// SHOPS. Puts the body before `notableId` while they are working their
/// counter: the clock is walked an hour at a time until their day has them
/// at their post and some stand tile answers them by the talk key's own rule,
/// then the body is PLACED there (runStreetLine's one placement) facing them,
/// and the real interact opens the talk. True when it opened on them.
bool talkToKeeperAtCounter(Session& session, std::string_view notableId) {
    for (int hourStep = 0; hourStep < 24; ++hourStep) {
        if (hourStep > 0) {
            session.skipToHour((session.timeOfDay() / 3600 + 1) % 24);
            session.stepMany(sim::MoveInput{}, 1);
        }
        const sim::WardActor* keeper = nullptr;
        for (const sim::WardActor& actor : session.people().actors()) {
            if (actor.visible() && session.people().identity(actor.id).notableId == notableId) {
                keeper = &actor;
                break;
            }
        }
        if (keeper == nullptr || !session.wardAtCounterNow(*keeper)) {
            continue;
        }
        for (std::int32_t oy = -kStreetReachTiles; oy <= kStreetReachTiles; ++oy) {
            for (std::int32_t ox = -kStreetReachTiles; ox <= kStreetReachTiles; ++ox) {
                const std::int32_t sx = keeper->x + ox;
                const std::int32_t sy = keeper->y + oy;
                if ((ox == 0 && oy == 0) || !session.tiles().standable(sx, sy, keeper->band)) {
                    continue;
                }
                const sim::Angle look = cardinalToward(keeper->x - sx, keeper->y - sy);
                const sim::WardActor* addressed = addresseeFrom(session, sx, sy, keeper->band, look);
                if (addressed == nullptr || addressed->id != keeper->id) {
                    continue;
                }
                const std::int32_t keeperId = keeper->id;
                const std::int32_t kx = keeper->x;
                const std::int32_t ky = keeper->y;
                session.placeBodyAt(sx, sy, keeper->band);
                session.body().setYaw(look);
                session.stepMany(sim::MoveInput{}, 1);
                session.interact();
                // CLIMAX (V7): and LOOK at him. The key answers on the
                // cardinal facing; a player who pressed it had the man under
                // the reticle, so the talk opens on his face, not on the
                // edge of the frame with the room's next body in the corner.
                if (session.talking()) {
                    const double turn = std::atan2(static_cast<double>(kx - sx), static_cast<double>(sy - ky));
                    const auto bam = static_cast<sim::Angle>(std::lround(turn / (2.0 * 3.14159265358979323846) *
                                                                         static_cast<double>(sim::kTurnFull)));
                    session.body().setYaw((bam % sim::kTurnFull + sim::kTurnFull) % sim::kTurnFull);
                }
                return session.talking() && session.wardTalkingTo() == keeperId;
            }
        }
    }
    return false;
}

/// SHOPS. Chooses the first topic of `kind` (and `arg`, when given) on the open
/// list, the way a number key would. True when one was there.
bool chooseFirst(Session& session, sim::TopicKind kind, std::string_view arg = {}) {
    const std::vector<sim::Topic>& topics = session.tavern().dialogue().topics();
    for (std::size_t i = 0; i < topics.size(); ++i) {
        if (topics[i].kind == kind && (arg.empty() || topics[i].arg == arg)) {
            session.chooseTopic(i);
            return true;
        }
    }
    return false;
}

}  // namespace

ShopLineResult runShopLine(Session& session, const std::string& end) {
    ShopLineResult out;
    constexpr std::string_view kWant = "lantern";
    const std::int32_t lantern = session.tavern().items().indexOf(kWant);
    if (lantern < 0) {
        return out;
    }
    out.coinStart = session.tavern().playerCoin();

    // 1. BRANN, AT HIS COUNTER, AND HIS SHELF.
    out.chandler = talkToKeeperAtCounter(session, "brann");
    if (!out.chandler) {
        return out;
    }
    const std::int32_t brannId = session.wardTalkingTo();

    // PHASE 15+ (LANE T) --shop=talk: two questions asked of Brann (their rows
    // dim), back at the root, and the cursor stood on the WARES button of the
    // service row -- the conversation overlay with all of it on show.
    if (end == "talk") {
        int asked = 0;
        std::vector<std::string> done;
        const auto question = [](sim::TopicKind k) {
            return k == sim::TopicKind::Personal || k == sim::TopicKind::History ||
                   k == sim::TopicKind::Mastery || k == sim::TopicKind::Rival ||
                   k == sim::TopicKind::Keyword || k == sim::TopicKind::Quest ||
                   k == sim::TopicKind::Location ||
                   k == sim::TopicKind::Thing;
        };
        // Ask the first unasked question on the list in front of you, and
        // step back to the root if it opened a level.
        const auto askOne = [&]() {
            const std::vector<sim::Topic>& topics = session.tavern().dialogue().topics();
            for (std::size_t i = 0; i < topics.size(); ++i) {
                if (question(topics[i].kind) &&
                    std::find(done.begin(), done.end(), topics[i].label) == done.end()) {
                    done.push_back(topics[i].label);
                    session.chooseTopic(i);
                    ++asked;
                    return true;
                }
            }
            return false;
        };
        for (int pass = 0; pass < 4 && asked < 2; ++pass) {
            if (askOne()) {
                while (chooseFirst(session, sim::TopicKind::Back)) {
                }
                continue;
            }
            // Nothing asked at the root: go a level in (TELL ME ABOUT...), ask
            // there, and come back up.
            if (!chooseFirst(session, sim::TopicKind::Ask) ||
                !chooseFirst(session, sim::TopicKind::Category)) {
                break;
            }
            (void)askOne();
            while (chooseFirst(session, sim::TopicKind::Back)) {
            }
        }
        const std::vector<sim::Topic>& topics = session.tavern().dialogue().topics();
        for (std::size_t i = 0; i < topics.size(); ++i) {
            if (topics[i].kind == sim::TopicKind::Wares) {
                for (std::size_t step = 0;
                     step < topics.size() && session.topicCursor() != static_cast<int>(i);
                     ++step) {
                    session.moveTopicCursor(1);
                }
                out.wares = session.topicCursor() == static_cast<int>(i);
            }
        }
        out.haggled = asked > 0;
        out.coinEnd = session.tavern().playerCoin();
        return out;
    }

    out.wares = chooseFirst(session, sim::TopicKind::Wares);
    std::int32_t price = 0;
    for (const sim::Topic& topic : session.tavern().dialogue().topics()) {
        if (topic.kind == sim::TopicKind::BuyItem && topic.arg == kWant) {
            price = topic.payload;
        }
    }
    out.wares = out.wares && price > 0;
    out.price = price;
    if (!out.wares || end == "wares") {
        return out;
    }

    // 1b. HAGGLE SUB-MODE (--shop=haggle): press H on Brann's lantern, dial
    // the offer down by 2c, and stop with the live Haggle counter up at the
    // foot of the two-column trade screen.
    if (end == "haggle") {
        if (session.tradeOpen()) {
            const TradeViewState tv = session.tradeView();
            for (std::size_t i = 0; i < tv.shopRows.size(); ++i) {
                if (tv.shopRows[i].itemId == kWant) {
                    while (session.tradeView().leftCursor != static_cast<int>(i)) {
                        session.tradeMoveCursor(1);
                    }
                    break;
                }
            }
            if (session.tradeOpenHaggle()) {
                session.adjustOffer(-2);
                const TradeViewState hv = session.tradeView();
                out.haggled = hv.haggling && hv.offer < hv.asking;
                out.haggleAsk = hv.asking;
                out.haggleOffer = hv.offer;
            }
        }
        out.coinEnd = session.tavern().playerCoin();
        return out;
    }

    // PHASE 15+ (LANE T) --shop=slide: the barter screen mid-haggle -- the
    // lantern under the cursor and the HAGGLE slider pushed most of the way
    // to Brann's reach, every price on the page moved with it. Nothing struck.
    if (end == "slide") {
        if (session.tradeOpen()) {
            const TradeViewState tv = session.tradeView();
            for (std::size_t i = 0; i < tv.shopRows.size(); ++i) {
                if (tv.shopRows[i].itemId == kWant) {
                    while (session.tradeView().leftCursor != static_cast<int>(i)) {
                        session.tradeMoveCursor(1);
                    }
                    break;
                }
            }
            const int reach = session.tradeView().reach;
            session.tradeSetSlider(std::max(5, (reach / 5) * 5));
            const TradeViewState hv = session.tradeView();
            out.haggled = hv.slider > 0 && hv.slider <= hv.reach;
            out.haggleAsk = hv.reach;
            out.haggleOffer = hv.slider;
        }
        out.coinEnd = session.tavern().playerCoin();
        return out;
    }

    // 2. THE PURSE -- capture plumbing, said out loud in the summary: a fresh
    // character's purse is whatever the biography gave, and this line is about
    // the counter, not the biography.
    if (session.tavern().playerCoin() < price) {
        out.granted = price - session.tavern().playerCoin();
        session.tavern().setPlayerCoin(price);
    }

    // 3. BUY IT (through the two-column trade page, Enter = tradeCommit).
    // The Kit, the shelf stock, the purse and Brann's purse, before and after.
    const std::int32_t carried = session.tavern().kit().count(lantern);
    const std::int32_t coin = session.tavern().playerCoin();
    const std::int32_t brannCoin = session.people().byId(brannId)->coin;
    const std::int32_t stockBefore = session.tavern().shopStock().stockOf("branns", kWant);
    if (session.tradeOpen()) {
        const TradeViewState tv = session.tradeView();
        for (std::size_t i = 0; i < tv.shopRows.size(); ++i) {
            if (tv.shopRows[i].itemId == kWant) {
                while (session.tradeView().leftCursor != static_cast<int>(i)) {
                    session.tradeMoveCursor(1);
                }
                break;
            }
        }
        (void)session.tradeCommit();
    } else {
        (void)chooseFirst(session, sim::TopicKind::BuyItem, kWant);
    }
    out.boughtLine = session.lastMessage();
    out.bought = session.tavern().kit().count(lantern) == carried + 1 &&
                 session.tavern().shopStock().stockOf("branns", kWant) == stockBefore - 1 &&
                 session.tavern().playerCoin() == coin - price &&
                 session.people().byId(brannId)->coin == brannCoin + price;
    if (!out.bought || end == "bought") {
        if (end != "bought") {
            session.closeConversation();
        }
        out.coinEnd = session.tavern().playerCoin();
        return out;
    }
    session.closeConversation();

    // 3b. REFUSED SALE (--shop=refused): mark a carried lantern as stolen
    // (THEIRS) and raise Watch heat to warrant level (>= 60), then try to sell
    // it across Fenner's counter -- Fenner refuses while Watch paper is out.
    if (end == "refused") {
        session.tavern().markKitStolen(lantern, 1);
        while (session.tavern().dialogue().crimes().heat() < sim::kPawnHeatRefuseAt) {
            session.tavern().dialogue().noteCrime(sim::Crime::Burgle, true);
        }
        out.pawnbroker = talkToKeeperAtCounter(session, "fenner");
        if (!out.pawnbroker) {
            out.coinEnd = session.tavern().playerCoin();
            return out;
        }
        (void)chooseFirst(session, sim::TopicKind::Pawn);
        if (session.tradeOpen()) {
            const TradeViewState tv = session.tradeView();
            for (std::size_t i = 0; i < tv.packRows.size(); ++i) {
                if (tv.packRows[i].itemId == kWant) {
                    while (session.tradeView().rightCursor != static_cast<int>(i)) {
                        session.tradeMoveCursor(1);
                    }
                    break;
                }
            }
            const bool accepted = session.tradeCommit();
            out.refused = !accepted;
            out.refusedLine = session.tradeView().statusLine;
        }
        out.coinEnd = session.tavern().playerCoin();
        return out;
    }

    // 4. FENNER, AT HIS PAWN, AND WHAT HE WOULD TAKE.
    out.pawnbroker = talkToKeeperAtCounter(session, "fenner");
    if (!out.pawnbroker) {
        out.coinEnd = session.tavern().playerCoin();
        return out;
    }
    const std::int32_t fennerId = session.wardTalkingTo();
    (void)chooseFirst(session, sim::TopicKind::Pawn);
    std::int32_t offer = 0;
    for (const sim::Topic& topic : session.tavern().dialogue().topics()) {
        if (topic.kind == sim::TopicKind::SellItem && topic.arg == kWant) {
            offer = topic.payload;
        }
    }
    out.pawnList = offer > 0;
    out.offer = offer;
    // PHASE 15+ (LANE T) --shop=oversell: Fenner's purse run down to less
    // than the lantern fetches (capture plumbing -- a pawn's till on a slow
    // day), and ENTER: the SELL SHORT? box comes up.
    if (out.pawnList && end == "oversell") {
        if (session.tradeOpen()) {
            const TradeViewState tv = session.tradeView();
            for (std::size_t i = 0; i < tv.packRows.size(); ++i) {
                if (tv.packRows[i].itemId == kWant) {
                    while (session.tradeView().rightCursor != static_cast<int>(i)) {
                        session.tradeMoveCursor(1);
                    }
                    break;
                }
            }
            session.tradeSetColumn(1);
            const std::int32_t till = session.people().byId(fennerId)->coin;
            const std::int32_t leave = std::max(1, offer / 2);
            if (till > leave) {
                (void)session.people().takeCoinFrom(fennerId, till - leave);
            }
            (void)session.tradeCommit();
            out.sold = session.tradeConfirmOpen();
        }
        out.coinEnd = session.tavern().playerCoin();
        return out;
    }
    if (!out.pawnList || end == "pawn") {
        out.coinEnd = session.tavern().playerCoin();
        return out;
    }

    // 5. SELL IT BACK (through the two-column trade page, right column).
    const std::int32_t held = session.tavern().kit().count(lantern);
    const std::int32_t before = session.tavern().playerCoin();
    const std::int32_t fennerCoin = session.people().byId(fennerId)->coin;
    const std::int32_t fennerStockBefore = session.tavern().shopStock().stockOf("fenners", kWant);
    if (session.tradeOpen()) {
        const TradeViewState tv = session.tradeView();
        for (std::size_t i = 0; i < tv.packRows.size(); ++i) {
            if (tv.packRows[i].itemId == kWant) {
                while (session.tradeView().rightCursor != static_cast<int>(i)) {
                    session.tradeMoveCursor(1);
                }
                break;
            }
        }
        (void)session.tradeCommit();
    } else {
        (void)chooseFirst(session, sim::TopicKind::SellItem, kWant);
    }
    out.soldLine = session.lastMessage();
    out.sold = session.tavern().kit().count(lantern) == held - 1 &&
               session.tavern().shopStock().stockOf("fenners", kWant) == fennerStockBefore + 1 &&
               session.tavern().playerCoin() == before + offer &&
               session.people().byId(fennerId)->coin == fennerCoin - offer;
    out.coinEnd = session.tavern().playerCoin();
    // Left talking on the two-column trade page: Fenner's list, one lantern lighter, is the shutter.
    return out;
}

}  // namespace granadad::render
