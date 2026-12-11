// Session: the container page (PHASE 15+, LANE T) -- a body's kit or a
// lodger's strongbox, split down the middle against your own pack.
//
// THE SIM IS UNTOUCHED. A body is Tavern::corpseRows / takeFromCorpse (the
// search list's own two calls, which the Grimoire-widget list still answers
// to); a box is Tavern::crackStrongbox, which empties it at once -- so the
// page previews what the box will give up off the same public numbers the
// sim's own formula reads, and TAKE and TAKE ALL both open it. Every field
// here is UI state, never hashed.
//
// PHASE 15+ (A3): AND BACK IN. On a body the pack side's verb is PUT IN --
// Tavern::putOnCorpse, one at a time, a stack asking how many -- so the page
// is two-way. A strongbox still isn't: it empties at once and shuts.
#include "session_internal.hpp"

#include "granadad/audio/audio_engine.hpp"
#include "granadad/sim/crime.hpp"
#include "granadad/sim/lockpick.hpp"

namespace granadad::render {

namespace {

/// The stacks a body carries, grouped by item in the order the kit lists
/// them: (registry index, the kit rows that hold it).
struct CorpseStack {
    std::int32_t item = -1;
    std::vector<std::int32_t> kitRows;
};

[[nodiscard]] std::vector<CorpseStack> corpseStacks(const sim::Tavern& tavern,
                                                    std::int32_t actorId) {
    std::vector<CorpseStack> out;
    for (const sim::Tavern::CorpseRow& row : tavern.corpseRows(actorId)) {
        if (tavern.items().at(row.item) == nullptr) {
            continue;
        }
        auto it = std::find_if(out.begin(), out.end(),
                               [&](const CorpseStack& s) { return s.item == row.item; });
        if (it == out.end()) {
            out.push_back(CorpseStack{row.item, {row.kitRow}});
        } else {
            it->kitRows.push_back(row.kitRow);
        }
    }
    return out;
}

[[nodiscard]] bool passesFilter(const sim::ItemDef& def, int filter) noexcept {
    return filter <= 0 || static_cast<int>(sim::itemCategory(def)) == filter - 1;
}

/// The lodger's box under the player's feet, or -1. Open lock, not cracked,
/// not the room the player rented: exactly the box crackStrongbox would empty.
[[nodiscard]] std::int32_t openBoxRoom(const sim::Tavern& tavern, std::int32_t tileX,
                                       std::int32_t tileY, std::int32_t band) noexcept {
    if (band != sim::gull::kUpperBand) {
        return -1;
    }
    const std::int32_t room = sim::gull::roomAtStand(tileX, tileY);
    if (room < 0 || room == tavern.rentedRoom()) {
        return -1;
    }
    const std::int32_t bit = 1 << room;
    if ((tavern.crackedBoxes() & bit) != 0 || (tavern.openedLocks() & bit) == 0) {
        return -1;
    }
    return room;
}

}  // namespace

std::vector<std::int32_t> Session::packItemsFiltered(int filter) const {
    std::vector<std::int32_t> out;
    const sim::Kit& kit = tavern_->kit();
    for (std::size_t i = 0; i < kit.rows(); ++i) {
        const auto index = static_cast<std::int32_t>(i);
        if (kit.count(index) <= 0) {
            continue;
        }
        const sim::ItemDef* def = tavern_->items().at(index);
        if (def != nullptr && passesFilter(*def, filter)) {
            out.push_back(index);
        }
    }
    return out;
}

bool Session::openStrongboxContainer() {
    if (refusedInCustody() || talking() || picking()) {
        return false;
    }
    syncTavernToBody();
    const std::int32_t room =
        openBoxRoom(*tavern_, body_->tileX(), body_->tileY(), body_->band());
    if (room < 0) {
        return false;
    }
    casebookOpen_ = false;
    keysOpen_ = false;
    waitOpen_ = false;
    districtMapOpen_ = false;
    optionsOpen_ = false;
    pauseOpen_ = false;
    grimoireOpen_ = false;
    searchActorId_ = -1;
    containerBoxRoom_ = room;
    containerColumn_ = 0;
    containerTheirCursor_ = 0;
    containerPackCursor_ = 0;
    containerQtyOpen_ = false;
    containerStatus_.clear();
    containerStatusError_ = false;
    syncPanelAnim();
    return true;
}

void Session::closeContainer() {
    containerQtyOpen_ = false;
    containerStatus_.clear();
    containerStatusError_ = false;
    containerColumn_ = 0;
    containerTheirCursor_ = 0;
    containerPackCursor_ = 0;
    if (containerBoxRoom_ >= 0) {
        containerBoxRoom_ = -1;
        syncPanelAnim();
        return;
    }
    if (searchOpen()) {
        closeConversation();
    }
}

ContainerViewState Session::containerView() const {
    ContainerViewState view;
    if (!containerOpen()) {
        return view;
    }
    view.open = true;
    view.activeColumn = containerColumn_;
    view.theirCursor = containerTheirCursor_;
    view.packCursor = containerPackCursor_;
    view.filter = containerFilter_;
    view.filterNames.emplace_back("ALL");
    for (std::size_t c = 0; c < sim::kItemCategoryCount; ++c) {
        view.filterNames.emplace_back(sim::itemCategoryName(static_cast<sim::ItemCategory>(c)));
    }
    view.loadDrams = tavern_->loadDrams();
    view.loadBudget = tavern_->loadBudget();
    view.statusLine = containerStatus_;
    view.statusError = containerStatusError_;
    // PHASE 15+ (A3): a body takes things back (putOnCorpse); a lodger's box
    // gives up everything at once and is shut after, so nothing goes in --
    // said, rather than a verb that does nothing.
    view.packCanPut = containerBoxRoom_ < 0;
    if (!view.packCanPut) {
        view.packNote = "THE BOX GIVES UP ALL AT ONCE. NOTHING GOES IN.";
    }
    const InputDevice dev = promptDevice_;
    view.confirmKey = std::string(promptConfirmKey(dev));
    view.backKey = std::string(promptBackKey(dev));
    view.takeAllKey = std::string(promptAltCommitKey(dev));
    view.filterKeys = std::string(promptPageKeys(dev));
    view.toggleKey = std::string(promptTabKeys(dev));
    if (dev == InputDevice::Pad) {
        view.slideKeys = "D-PAD";
    }

    if (containerBoxRoom_ >= 0) {
        // A LODGER'S BOX: what crackStrongbox will hand over, off its own
        // formula -- coin by cracksmanship and what hands you have left,
        // halved for a forced lid; the pieces a fence buys by the handful;
        // and the one thing with a name on it.
        const sim::DialogueDirector& talk = tavern_->dialogue();
        const std::int32_t craft = talk.skills().level(sim::kThieverySkill);
        const std::int32_t hands = talk.crimes().takePercent();
        std::int32_t coin = (sim::kStrongboxCoin + craft / 4) * hands / 100;
        if ((tavern_->forcedLocks() & (1 << containerBoxRoom_)) != 0) {
            coin = (coin * sim::kForcedYieldPercent) / 100;
        }
        const std::int32_t loot = std::max(1, (1 + craft / 20) * hands / 100);
        view.title = "A LODGER'S STRONGBOX";
        view.kind = "NOT YOUR ROOM";
        view.owned = true;
        view.warning = "NOT YOURS. THIS IS BURGLARY -- SEEN, IT'S A CRIME, AND THE WATCH HEARS.";
        view.coin = coin;
        view.allAtOnce = true;
        if (containerFilter_ == 0 || containerFilter_ == static_cast<int>(sim::ItemCategory::Goods) + 1) {
            ContainerRow pieces;
            pieces.itemId = "pieces";
            pieces.name = "PIECES FOR A FENCE";
            pieces.count = loot;
            pieces.desc = "SMALL THINGS NOBODY ASKS ABOUT, IF A FENCE IS WHO YOU SELL THEM TO.";
            view.theirRows.push_back(std::move(pieces));
            ContainerRow named;
            named.itemId = "named";
            named.name = "A NAMED PIECE";
            named.count = 1;
            named.desc = "THE PIECE A RECOVERY CONTRACT ASKS FOR BY NAME -- AND A WATCHMAN HANGS YOU WITH.";
            view.theirRows.push_back(std::move(named));
        }
    } else {
        const sim::Actor* corpse = tavern_->actorById(searchActorId_);
        view.title = corpse != nullptr ? upperAscii(corpse->name()) : std::string("THE DEAD");
        view.kind = "THE DEAD";
        for (const CorpseStack& stack : corpseStacks(*tavern_, searchActorId_)) {
            const sim::ItemDef* def = tavern_->items().at(stack.item);
            if (def == nullptr || !passesFilter(*def, containerFilter_)) {
                continue;
            }
            ContainerRow row;
            row.itemId = def->id;
            row.name = def->name;
            row.count = static_cast<std::int32_t>(stack.kitRows.size());
            row.drams = def->drams;
            row.royals = def->royals;
            row.desc = def->desc;
            view.theirRows.push_back(std::move(row));
        }
    }
    const sim::Kit& kit = tavern_->kit();
    for (const std::int32_t index : packItemsFiltered(containerFilter_)) {
        const sim::ItemDef* def = tavern_->items().at(index);
        if (def == nullptr) {
            continue;
        }
        ContainerRow row;
        row.itemId = def->id;
        row.name = def->name;
        row.count = kit.count(index);
        row.drams = def->drams;
        row.royals = def->royals;
        row.stolen = kit.stolen(index) > 0;
        row.worn = kit.isWorn(index);
        row.desc = def->desc;
        view.packRows.push_back(std::move(row));
    }
    if (containerQtyOpen_) {
        const bool put = containerQtyColumn_ == 1;
        const std::vector<ContainerRow>& rows = put ? view.packRows : view.theirRows;
        const int cursor = put ? containerPackCursor_ : containerTheirCursor_;
        const ContainerRow* picked =
            rows.empty() ? nullptr
                         : &rows[static_cast<std::size_t>(
                               std::clamp(cursor, 0, static_cast<int>(rows.size()) - 1))];
        if (picked != nullptr) {
            view.quantityOpen = true;
            view.quantityTitle = put ? "PUT IN HOW MANY?" : "TAKE HOW MANY?";
            view.quantityItem = picked->name;
            // The one you're wearing stays on you.
            view.quantityMax = std::max(1, picked->count - (put && picked->worn ? 1 : 0));
            view.quantity = std::clamp(containerQty_, 1, view.quantityMax);
        }
    }
    return view;
}

void Session::containerMoveCursor(int delta) {
    if (!containerOpen() || containerQtyOpen_ || delta == 0) {
        return;
    }
    const ContainerViewState view = containerView();
    const int n = static_cast<int>(containerColumn_ == 0 ? view.theirRows.size()
                                                          : view.packRows.size());
    if (n <= 0) {
        return;
    }
    int& cursor = containerColumn_ == 0 ? containerTheirCursor_ : containerPackCursor_;
    cursor = ((cursor + delta) % n + n) % n;
    if (audio_ != nullptr) {
        audio_->playOneShot(audio::SoundId::UiTick);
    }
}

void Session::containerSwapColumn() {
    containerSetColumn(containerColumn_ == 0 ? 1 : 0);
}

void Session::containerSetColumn(int column) {
    if (!containerOpen() || containerQtyOpen_) {
        return;
    }
    containerColumn_ = column == 1 ? 1 : 0;
    containerStatus_.clear();
}

void Session::containerPickRow(int column, int index) {
    if (!containerOpen() || containerQtyOpen_ || index < 0) {
        return;
    }
    containerColumn_ = column == 1 ? 1 : 0;
    (column == 1 ? containerPackCursor_ : containerTheirCursor_) = index;
}

void Session::containerCycleFilter(int delta) {
    containerSetFilter(((containerFilter_ + delta) % kContainerFilterCount + kContainerFilterCount) %
                       kContainerFilterCount);
}

void Session::containerSetFilter(int filter) {
    if (!containerOpen() || containerQtyOpen_) {
        return;
    }
    containerFilter_ = std::clamp(filter, 0, kContainerFilterCount - 1);
    containerTheirCursor_ = 0;
    containerPackCursor_ = 0;
}

void Session::containerTake() {
    if (!containerOpen() || containerQtyOpen_) {
        return;
    }
    if (containerColumn_ == 1) {
        containerPutIn();
        return;
    }
    if (containerBoxRoom_ >= 0) {
        containerTakeAll();
        return;
    }
    const ContainerViewState view = containerView();
    if (view.theirRows.empty()) {
        return;
    }
    const int idx = std::clamp(containerTheirCursor_, 0, static_cast<int>(view.theirRows.size()) - 1);
    const ContainerRow& row = view.theirRows[static_cast<std::size_t>(idx)];
    containerQtyColumn_ = 0;
    if (row.count > 1) {
        // A STACK ASKS HOW MANY, starting at all of it -- the common answer.
        containerQtyOpen_ = true;
        containerQty_ = row.count;
        return;
    }
    containerQty_ = 1;
    containerQtyOpen_ = true;
    containerQuantityAnswer(true);
}

void Session::containerPutIn() {
    if (!containerOpen() || containerQtyOpen_) {
        return;
    }
    if (containerBoxRoom_ >= 0 || !searchOpen()) {
        containerStatus_ = "THE BOX GIVES UP ALL AT ONCE. NOTHING GOES IN.";
        containerStatusError_ = true;
        return;
    }
    const ContainerViewState view = containerView();
    if (view.packRows.empty()) {
        return;
    }
    const int idx = std::clamp(containerPackCursor_, 0, static_cast<int>(view.packRows.size()) - 1);
    const ContainerRow& row = view.packRows[static_cast<std::size_t>(idx)];
    const std::int32_t spare = row.count - (row.worn ? 1 : 0);
    containerQtyColumn_ = 1;
    if (spare <= 0) {
        // The sim says why (worn, or a thing that stays on you).
        containerQty_ = 1;
        containerQtyOpen_ = true;
        containerQuantityAnswer(true);
        return;
    }
    if (spare > 1) {
        // PUT IN HOW MANY: one, unless you say more -- a stack goes back by
        // choice, not by a slipped key.
        containerQtyOpen_ = true;
        containerQty_ = 1;
        return;
    }
    containerQty_ = 1;
    containerQtyOpen_ = true;
    containerQuantityAnswer(true);
}

void Session::containerQuantityStep(int delta) {
    if (!containerQtyOpen_) {
        return;
    }
    const ContainerViewState view = containerView();
    containerQty_ = std::clamp(containerQty_ + delta, 1, std::max(1, view.quantityMax));
}

void Session::containerQuantityAnswer(bool yes) {
    if (!containerQtyOpen_) {
        return;
    }
    containerQtyOpen_ = false;
    if (!yes || containerBoxRoom_ >= 0 || !searchOpen()) {
        return;
    }
    if (containerQtyColumn_ == 1) {
        containerQtyColumn_ = 0;
        containerPutAnswer();
        return;
    }
    const ContainerViewState view = containerView();
    if (view.theirRows.empty()) {
        return;
    }
    const int idx = std::clamp(containerTheirCursor_, 0, static_cast<int>(view.theirRows.size()) - 1);
    const std::string itemId = view.theirRows[static_cast<std::size_t>(idx)].itemId;
    const std::int32_t item = tavern_->items().indexOf(itemId);
    std::int32_t want = std::max(1, containerQty_);
    std::int32_t taken = 0;
    std::string line;
    // One at a time, the body read again before each: what's on him is the
    // sim's list, not one this page remembered.
    while (taken < want) {
        std::int32_t kitRow = -1;
        for (const CorpseStack& stack : corpseStacks(*tavern_, searchActorId_)) {
            if (stack.item == item && !stack.kitRows.empty()) {
                kitRow = stack.kitRows.front();
                break;
            }
        }
        if (kitRow < 0) {
            break;
        }
        const sim::Tavern::StealResult took = tavern_->takeFromCorpse(searchActorId_, kitRow);
        line = took.line;
        if (took.result != sim::ServiceResult::Served) {
            break;
        }
        ++taken;
    }
    if (taken > 1) {
        line = "TAKEN - " + std::to_string(taken) + " OF THEM.";
    }
    containerStatus_ = line;
    containerStatusError_ = taken == 0;
    if (audio_ != nullptr) {
        audio_->playOneShot(taken > 0 ? audio::SoundId::ClothRustle : audio::SoundId::UiTick);
    }
    say(line);
    const ContainerViewState after = containerView();
    if (after.theirRows.empty() && containerFilter_ == 0) {
        closeContainer();
        return;
    }
    containerTheirCursor_ =
        after.theirRows.empty()
            ? 0
            : std::clamp(containerTheirCursor_, 0, static_cast<int>(after.theirRows.size()) - 1);
}

void Session::containerTakeAll() {
    if (!containerOpen() || containerQtyOpen_) {
        return;
    }
    if (containerBoxRoom_ >= 0) {
        // The box gives up everything at once -- the sim's own rule -- and
        // the crime is noted there, witnessed or not.
        const std::int32_t room = containerBoxRoom_;
        containerBoxRoom_ = -1;
        syncTavernToBody();
        const sim::Tavern::StealResult took = tavern_->crackStrongbox();
        if (audio_ != nullptr) {
            audio_->playOneShot(took.result == sim::ServiceResult::Served
                                    ? audio::SoundId::ClothRustle
                                    : audio::SoundId::UiError);
        }
        say(took.line);
        (void)room;
        syncPanelAnim();
        return;
    }
    if (!searchOpen()) {
        return;
    }
    // TAKE ALL takes what the filter shows -- "all the weapons" is a fair ask
    // -- and with ALL showing it is the search list's own last row. One at a
    // time, the body read again before each.
    std::int32_t taken = 0;
    std::string line;
    for (int guard = 0; guard < 256; ++guard) {
        std::int32_t kitRow = -1;
        for (const CorpseStack& stack : corpseStacks(*tavern_, searchActorId_)) {
            const sim::ItemDef* def = tavern_->items().at(stack.item);
            if (def != nullptr && passesFilter(*def, containerFilter_) && !stack.kitRows.empty()) {
                kitRow = stack.kitRows.front();
                break;
            }
        }
        if (kitRow < 0) {
            break;
        }
        const sim::Tavern::StealResult took = tavern_->takeFromCorpse(searchActorId_, kitRow);
        if (took.result != sim::ServiceResult::Served) {
            line = took.line;
            break;
        }
        ++taken;
    }
    if (line.empty()) {
        line = "TAKEN - ALL OF IT. " + std::to_string(taken) + (taken == 1 ? " THING." : " THINGS.");
    } else if (taken > 0) {
        line = std::to_string(taken) + " TAKEN, THEN " + line;
    }
    containerStatus_ = line;
    containerStatusError_ = taken == 0;
    if (audio_ != nullptr) {
        audio_->playOneShot(taken > 0 ? audio::SoundId::ClothRustle : audio::SoundId::UiTick);
    }
    say(line);
    if (tavern_->corpseRows(searchActorId_).empty()) {
        closeContainer();
        return;
    }
    containerTheirCursor_ = 0;
}

void Session::containerPutAnswer() {
    const ContainerViewState view = containerView();
    if (view.packRows.empty()) {
        return;
    }
    const int idx = std::clamp(containerPackCursor_, 0, static_cast<int>(view.packRows.size()) - 1);
    const std::string itemId = view.packRows[static_cast<std::size_t>(idx)].itemId;
    const std::int32_t item = tavern_->items().indexOf(itemId);
    const std::int32_t want = std::max(1, containerQty_);
    std::int32_t put = 0;
    std::string line;
    while (put < want) {
        const sim::Tavern::StealResult went = tavern_->putOnCorpse(searchActorId_, item);
        line = went.line;
        if (went.result != sim::ServiceResult::Served) {
            break;
        }
        ++put;
    }
    if (put > 1) {
        line = "PUT BACK - " + std::to_string(put) + " OF THEM.";
    }
    containerStatus_ = line;
    containerStatusError_ = put == 0;
    if (audio_ != nullptr) {
        audio_->playOneShot(put > 0 ? audio::SoundId::ClothRustle : audio::SoundId::UiError);
    }
    say(line);
    const ContainerViewState after = containerView();
    containerPackCursor_ =
        after.packRows.empty()
            ? 0
            : std::clamp(containerPackCursor_, 0, static_cast<int>(after.packRows.size()) - 1);
}

}  // namespace granadad::render
