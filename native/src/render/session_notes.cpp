// THE NOTES, the session's half: which tab is up, what each one lists, what
// the keys and the mouse do on it, and the one draw hook.
//
// The pure half (layout, drawing, the mouse's inverse) is journal_view.cpp.
// This file builds a NotesView from the sim's own state and keeps it until
// something it read changes, so a page held open draws from a cached model:
// no rows rebuilt, no strings formatted, no prose wrapped, per frame.
//
// The world holds still while the notes are up (owner ruling R6). That is the
// client's frame loop asking notesPausesWorld() and calling stepNotesPaused()
// instead of step(): nothing in here steps the sim.

#include "session_internal.hpp"

#include <bit>

#include "granadad/audio/audio_engine.hpp"
#include "granadad/render/journal_view.hpp"
#include "granadad/render/map_screen.hpp"
#include "granadad/sim/fatigue.hpp"
#include "granadad/sim/spellforge.hpp"

namespace granadad::render {

namespace {

constexpr int kNoteFrames = 4 * 60;  ///< how long an answer stays on the note row

[[nodiscard]] std::string upper(std::string_view text) { return upperAscii(text); }

[[nodiscard]] std::string n(std::int64_t value) { return std::to_string(value); }

/// The slot a worn thing is actually on (a ring the kit put on the hand is
/// named HAND), falling back to the slot the thing says it takes.
[[nodiscard]] sim::ItemSlot wornSlotOf(const sim::Kit& kit, std::int32_t item,
                                       sim::ItemSlot fallback) noexcept {
    for (const sim::ItemSlot slot : sim::kSlotScreenOrder) {
        if (kit.worn(slot) == item) {
            return slot;
        }
    }
    return fallback;
}

/// The PACK's sub-tab an item lands under: the game's own categories.
[[nodiscard]] int packFilterOf(sim::ItemCategory category) noexcept {
    switch (category) {
        case sim::ItemCategory::Weapon:
            return 1;
        case sim::ItemCategory::Armour:
            return 2;
        case sim::ItemCategory::Consumable:
            return 3;
        case sim::ItemCategory::Gear:
        case sim::ItemCategory::Goods:
            return 4;
    }
    return 4;
}

/// CONDITION. The sim keeps no wear on a thing yet (R7 rules the weapon
/// plate shows wear when it lands), so anything that can be worn reads whole
/// and anything that can't reads nothing. The one function the column asks,
/// so the day wear lands it changes here and nowhere else. LANE-NOTES.md.
[[nodiscard]] int conditionPercent(const sim::ItemDef& thing) noexcept {
    return thing.slot != sim::ItemSlot::None ? 100 : -1;
}

/// The GRIMOIRE's sub-tab a link lands under, by how it reaches.
[[nodiscard]] bool spellInFilter(const sim::Spell& spell, int filter) noexcept {
    const sim::TargetShape shape = sim::targetShapeOf(spell.target);
    switch (filter) {
        case 1:
            return shape == sim::TargetShape::Bolt || shape == sim::TargetShape::Ranged;
        case 2:
            return shape == sim::TargetShape::Touch;
        case 3:
            return shape == sim::TargetShape::Self;
        default:
            return true;
    }
}

[[nodiscard]] std::string_view reachWord(const sim::Spell& spell) noexcept {
    switch (sim::targetShapeOf(spell.target)) {
        case sim::TargetShape::Self:
            return "YOURSELF";
        case sim::TargetShape::Touch:
            return "TOUCH";
        case sim::TargetShape::Ranged:
            return "OPEN AIR";
        case sim::TargetShape::Bolt:
            return "BOLT";
        case sim::TargetShape::Unknown:
            break;
    }
    return "";
}

[[nodiscard]] std::string kindOf(const sim::Spell& spell) {
    if (spell.components.empty()) {
        return {};
    }
    return upper(sim::effectKindWord(sim::effectKindOf(spell.components.front().effect)));
}

}  // namespace

// ---------------------------------------------------------------------------
// which tab
// ---------------------------------------------------------------------------

bool Session::notesUp() const noexcept {
    // A page stacked over the notes (the pause menu, its settings, the
    // controls, the wait) has the screen while it's up.
    if (pauseOpen_ || keysOpen_ || optionsOpen_ || waitOpen_ || talking() || picking()) {
        return false;
    }
    if (districtMapOpen_) {
        return true;
    }
    if (grimoireOpen_) {
        return !searchOpen();
    }
    if (casebookOpen_) {
        // The old Chart tile is the one face of the tiled menu the notes
        // don't speak for (toggleMenu sends its focus to the ward map).
        return menuFocus_ != kMenuFocusMap;
    }
    return false;
}

NotesTab Session::notesTab() const noexcept {
    if (districtMapOpen_) {
        return NotesTab::Map;
    }
    if (grimoireOpen_ && !searchOpen()) {
        return NotesTab::Grimoire;
    }
    if (casebookOpen_) {
        if (menuFocus_ == kMenuFocusCharacter) {
            return characterPack_ ? NotesTab::Pack : NotesTab::Sheet;
        }
        return NotesTab::Casebook;
    }
    return notesRemembered_;
}

bool Session::notesPausesWorld() const noexcept {
    return notesUp() && !firstRun_ && !inCustody();
}

void Session::applyNotesTab(NotesTab tab, bool quiet) {
    const NotesTab was = notesTab();
    const bool wasUp = notesUp();
    // Everything else on the stack goes down first, as every opener does.
    keysOpen_ = false;
    waitOpen_ = false;
    optionsOpen_ = false;
    pauseOpen_ = false;
    quitArmed_ = false;
    awaitingKey_ = false;
    if (tab != NotesTab::Grimoire) {
        grimoireOpen_ = false;
        searchActorId_ = -1;
    }
    if (tab != NotesTab::Map) {
        districtMapOpen_ = false;
    }
    switch (tab) {
        case NotesTab::Sheet:
        case NotesTab::Pack:
            casebookOpen_ = true;
            menuFocus_ = kMenuFocusCharacter;
            characterPack_ = tab == NotesTab::Pack;
            characterCursor_ = 0;
            characterPage_ = 0;
            break;
        case NotesTab::Grimoire:
            casebookOpen_ = false;
            if (!grimoireOpen_) {
                grimoireOpen_ = true;
                searchActorId_ = -1;
                grimoireCursor_ = 0;
                grimoirePage_ = 0;
            }
            menuFocus_ = kMenuFocusJournal;
            break;
        case NotesTab::Map:
            casebookOpen_ = false;
            if (!districtMapOpen_) {
                // The map's own opener: the cursor lands where you stand.
                toggleDistrictMap();
            }
            break;
        case NotesTab::Casebook:
            casebookOpen_ = true;
            menuFocus_ = kMenuFocusJournal;
            characterPack_ = false;
            break;
    }
    if (tab != NotesTab::Casebook) {
        notesLogFocus_ = false;
    }
    notesRemembered_ = tab;
    firstRun_ = false;
    if (!quiet && audio_ != nullptr && wasUp && was != tab) {
        audio_->playOneShot(audio::SoundId::BookFlip);
    }
    notesTouched();
    syncPanelAnim();
}

void Session::openNotes(NotesTab tab) {
    if (refusedInCustody() || talking() || picking()) {
        return;
    }
    applyNotesTab(tab, false);
}

void Session::closeNotes() {
    if (!notesUp()) {
        return;
    }
    // The same flags the tiles' closers clear, so a page opened from the
    // world next time starts where a page always starts.
    if (casebookOpen_) {
        casebookOpen_ = false;
        resetJournalPage();
        characterCursor_ = 0;
        characterPage_ = 0;
        characterPack_ = false;
        menuFocus_ = kMenuFocusJournal;
    }
    grimoireOpen_ = false;
    searchActorId_ = -1;
    districtMapOpen_ = false;
    notesLogFocus_ = false;
    firstRun_ = false;
    notesTouched();
    syncPanelAnim();
}

void Session::toggleNotes(NotesTab tab) {
    if (notesUp() && notesTab() == tab) {
        closeNotes();
        return;
    }
    openNotes(tab);
}

void Session::toggleNotesRemembered() {
    if (notesUp()) {
        closeNotes();
        return;
    }
    openNotes(notesRemembered_);
}

void Session::setNotesTab(NotesTab tab) {
    if (!notesUp() || notesTab() == tab) {
        return;
    }
    applyNotesTab(tab, false);
}

void Session::stepNotesTab(int delta) {
    if (!notesUp() || delta == 0) {
        return;
    }
    const int at = static_cast<int>(notesTab());
    const int next = ((at + delta) % kNotesTabCount + kNotesTabCount) % kNotesTabCount;
    applyNotesTab(static_cast<NotesTab>(next), false);
}

// ---------------------------------------------------------------------------
// sub-tabs, cursor, sort
// ---------------------------------------------------------------------------

int Session::notesFilter() const noexcept {
    return notesFilter_[static_cast<std::size_t>(notesTab())];
}

int Session::notesFilterCountNow(NotesTab tab) const noexcept {
    // LAYOUT PASS (P15+): the sheet has sub-tabs only while it is paged.
    if (tab == NotesTab::Sheet) {
        return notesSheetPaged_ ? kSheetColumns : 0;
    }
    return notesFilterCount(tab);
}

void Session::setNotesFilter(int filter) {
    const int count = notesFilterCountNow(notesTab());
    if (!notesUp() || count <= 0) {
        return;
    }
    const int wrapped = ((filter % count) + count) % count;
    int& slot = notesFilter_[static_cast<std::size_t>(notesTab())];
    if (slot == wrapped) {
        return;
    }
    slot = wrapped;
    notesCursor_[static_cast<std::size_t>(notesTab())] = 0;
    notesLogFocus_ = false;
    if (audio_ != nullptr) {
        audio_->playOneShot(audio::SoundId::UiTick);
    }
    notesTouched();
}

void Session::stepNotesFilter(int delta) {
    if (delta == 0) {
        return;
    }
    setNotesFilter(notesFilter() + delta);
}

int Session::notesCursor() const noexcept {
    return notesCursor_[static_cast<std::size_t>(notesTab())];
}

int Session::notesRowCount() const {
    switch (notesTab()) {
        case NotesTab::Pack:
            return static_cast<int>(notesPackRows().size());
        case NotesTab::Grimoire:
            return static_cast<int>(notesSpellRows().size());
        case NotesTab::Casebook:
            return static_cast<int>(notesCaseRows().size());
        case NotesTab::Sheet:
        case NotesTab::Map:
            break;
    }
    return 0;
}

void Session::setNotesCursor(int index) {
    if (!notesUp()) {
        return;
    }
    const int count = notesRowCount();
    int& cursor = notesCursor_[static_cast<std::size_t>(notesTab())];
    const int next = count > 0 ? std::clamp(index, 0, count - 1) : 0;
    if (next == cursor) {
        return;
    }
    cursor = next;
    notesLogFocus_ = false;
    notesTouched();
}

void Session::moveNotesCursor(int delta) {
    if (!notesUp() || delta == 0) {
        return;
    }
    if (notesLogFocus_) {
        const NotesView& view = notesCache_;
        const int entries = static_cast<int>(view.detail.logRefs.size());
        if (entries > 0) {
            notesLogCursor_ = std::clamp(notesLogCursor_ + delta, 0, entries - 1);
            if (audio_ != nullptr) {
                audio_->playOneShot(audio::SoundId::UiTick);
            }
            notesTouched();
        }
        return;
    }
    const int count = notesRowCount();
    if (count <= 0) {
        return;
    }
    int& cursor = notesCursor_[static_cast<std::size_t>(notesTab())];
    // A single step wraps, the way every list in this build does; a page
    // jump stops at the ends.
    const int next = (delta == 1 || delta == -1) ? ((cursor + delta) % count + count) % count
                                                 : std::clamp(cursor + delta, 0, count - 1);
    if (next != cursor) {
        cursor = next;
        if (audio_ != nullptr) {
            audio_->playOneShot(audio::SoundId::UiTick);
        }
        notesTouched();
    }
}

void Session::cycleNotesSort() {
    if (notesTab() != NotesTab::Pack) {
        return;
    }
    // NAME, then WEIGHT, WORTH, CONDITION, then NAME again; each in the
    // direction a reader wants first (names A-Z, the heavy, dear and worn
    // things on top).
    static constexpr int kOrder[] = {0, 2, 3, 4};
    int at = 0;
    for (int i = 0; i < 4; ++i) {
        if (kOrder[i] == notesSortColumn_) {
            at = i;
        }
    }
    notesSortColumn_ = kOrder[(at + 1) % 4];
    notesSortDesc_ = notesSortColumn_ == 2 || notesSortColumn_ == 3;
    if (notesSortColumn_ == 4) {
        notesSortDesc_ = false;
    }
    if (audio_ != nullptr) {
        audio_->playOneShot(audio::SoundId::UiTick);
    }
    notesTouched();
}

void Session::sortNotesBy(int column) {
    if (notesTab() != NotesTab::Pack || column < 0 || column == 1 || column > 4) {
        return;
    }
    if (column == notesSortColumn_) {
        notesSortDesc_ = !notesSortDesc_;
    } else {
        notesSortColumn_ = column;
        notesSortDesc_ = column == 2 || column == 3;
    }
    if (audio_ != nullptr) {
        audio_->playOneShot(audio::SoundId::UiTick);
    }
    notesTouched();
}

// ---------------------------------------------------------------------------
// the rows each list tab shows
// ---------------------------------------------------------------------------

std::vector<Session::KitRow> Session::notesPackRows() const {
    std::vector<KitRow> rows = kitRows();
    const sim::ItemRegistry& items = tavern_->items();
    // Whatever is on the body is in the pack, named, even where the carried
    // list doesn't hold it (a ring the kit wears but never counted): every
    // worn slot's thing gets its row.
    for (const sim::ItemSlot slot : sim::kSlotScreenOrder) {
        const std::int32_t on = tavern_->kit().worn(slot);
        if (on < 0 || items.at(on) == nullptr) {
            continue;
        }
        const bool listed = std::any_of(rows.begin(), rows.end(), [on](const KitRow& row) {
            return row.inKit && row.item == on;
        });
        if (!listed) {
            rows.push_back(KitRow{on, 1, true});
        }
    }
    const int filter = notesFilter_[static_cast<std::size_t>(NotesTab::Pack)];
    if (filter > 0) {
        rows.erase(std::remove_if(rows.begin(), rows.end(),
                                  [&](const KitRow& row) {
                                      const sim::ItemDef* thing = items.at(row.item);
                                      return thing == nullptr ||
                                             packFilterOf(sim::itemCategory(*thing)) != filter;
                                  }),
                   rows.end());
    }
    const auto weight = [&](const KitRow& row) -> std::int64_t {
        const sim::ItemDef* thing = items.at(row.item);
        return thing == nullptr ? 0 : static_cast<std::int64_t>(thing->drams) * row.count;
    };
    const auto worth = [&](const KitRow& row) -> std::int64_t {
        const sim::ItemDef* thing = items.at(row.item);
        return thing == nullptr ? 0 : static_cast<std::int64_t>(thing->royals) * row.count;
    };
    const auto cond = [&](const KitRow& row) -> std::int64_t {
        const sim::ItemDef* thing = items.at(row.item);
        return thing == nullptr ? -1 : conditionPercent(*thing);
    };
    const auto name = [&](const KitRow& row) -> std::string_view {
        const sim::ItemDef* thing = items.at(row.item);
        return thing == nullptr ? std::string_view{} : std::string_view{thing->name};
    };
    const int column = notesSortColumn_;
    const bool down = notesSortDesc_;
    // Stable, with the item's own index the last tie-break, so two runs of
    // the same pack list the same order.
    std::stable_sort(rows.begin(), rows.end(), [&](const KitRow& a, const KitRow& b) {
        std::int64_t ka = 0;
        std::int64_t kb = 0;
        if (column == 2) {
            ka = weight(a);
            kb = weight(b);
        } else if (column == 3) {
            ka = worth(a);
            kb = worth(b);
        } else if (column == 4) {
            ka = cond(a);
            kb = cond(b);
        } else {
            const int c = name(a).compare(name(b));
            if (c != 0) {
                return down ? c > 0 : c < 0;
            }
            return a.item < b.item;
        }
        if (ka != kb) {
            return down ? ka > kb : ka < kb;
        }
        const int c = name(a).compare(name(b));
        return c != 0 ? c < 0 : a.item < b.item;
    });
    return rows;
}

std::vector<std::int32_t> Session::notesSpellRows() const {
    std::vector<std::int32_t> rows;
    const int filter = notesFilter_[static_cast<std::size_t>(NotesTab::Grimoire)];
    if (filter == kGrimoireFilterHeld) {
        const auto& held = tavern_->heldEffects();
        for (std::size_t i = 0; i < held.size(); ++i) {
            rows.push_back(static_cast<std::int32_t>(i));
        }
        return rows;
    }
    const std::vector<sim::Spell>& spells = tavern_->dialogue().grimoire().spells();
    for (std::size_t i = 0; i < spells.size(); ++i) {
        if (spellInFilter(spells[i], filter)) {
            rows.push_back(static_cast<std::int32_t>(i));
        }
    }
    return rows;
}

std::vector<CasebookShelfRow> Session::notesCaseRows() const {
    const int filter = notesFilter_[static_cast<std::size_t>(NotesTab::Casebook)];
    std::vector<CasebookShelfRow> rows;
    if (filter == kCaseFilterLetters) {
        for (const std::int32_t index : unlockedLetters()) {
            const sim::Letter& letter = letterAt(index);
            CasebookShelfRow row;
            row.title = upper(letter.from);
            row.state = upper(letter.dateline);
            row.bookId = index;
            rows.push_back(std::move(row));
        }
        return rows;
    }
    for (CasebookShelfRow& row : casebookShelfRows()) {
        const bool closed = row.state == "CLOSED" || row.state == "DONE";
        if ((filter == kCaseFilterClosed) == closed) {
            rows.push_back(std::move(row));
        }
    }
    return rows;
}

// ---------------------------------------------------------------------------
// the verbs
// ---------------------------------------------------------------------------

void Session::notesSay(std::string line, NotesInk ink) {
    if (line.empty()) {
        return;
    }
    notesNote_ = upper(line);
    notesNoteInk_ = ink;
    notesNoteFrames_ = kNoteFrames;
    notesTouched();
}

void Session::wearKitItem(const KitRow& row) {
    const sim::ItemDef* thing = tavern_->items().at(row.item);
    if (thing == nullptr) {
        return;
    }
    if (!row.inKit) {
        if (audio_ != nullptr) {
            audio_->playOneShot(audio::SoundId::UiTick);
        }
        notesSay("THE " + thing->name + " IS NOT A THING YOU WEAR.", NotesInk::Worse);
        return;
    }
    if (!thing->effects.empty() && thing->slot == sim::ItemSlot::None) {
        const sim::Tavern::StealResult used = tavern_->useItem(row.item);
        if (audio_ != nullptr) {
            audio_->playOneShot(used.result == sim::ServiceResult::Served
                                    ? audio::SoundId::UiConfirm
                                    : audio::SoundId::UiTick);
        }
        say(used.line);
        notesSay(used.line, used.result == sim::ServiceResult::Served ? NotesInk::Accent
                                                                      : NotesInk::Worse);
        return;
    }
    if (thing->slot == sim::ItemSlot::None || thing->fixed) {
        if (audio_ != nullptr) {
            audio_->playOneShot(audio::SoundId::UiTick);
        }
        notesSay("NOTHING TO DO WITH THE " + thing->name + " BUT CARRY IT.", NotesInk::Dim);
        return;
    }
    const bool wasWorn = tavern_->kit().isWorn(row.item);
    const bool isRing = !tavern_->guises().ringId().empty() &&
                        tavern_->items().indexOf(tavern_->guises().ringId()) == row.item;
    if (isRing && wasWorn) {
        // The ring's own picker: the notes go down for it, as the tiles did.
        closeNotes();
        openGuiseMenu();
        return;
    }
    const sim::Tavern::StealResult done = tavern_->wearItem(row.item);
    if (audio_ != nullptr) {
        if (done.result != sim::ServiceResult::Served) {
            audio_->playOneShot(audio::SoundId::UiTick);
        } else if (thing->slot == sim::ItemSlot::Hand) {
            audio_->playOneShot(thing->weaponClass >= sim::kFirstLethalWeapon
                                    ? audio::SoundId::KnifeDraw
                                    : audio::SoundId::MetalClick);
        } else if (thing->slot == sim::ItemSlot::OffHand) {
            audio_->playOneShot(audio::SoundId::MetalClick);
        } else {
            audio_->playOneShot(audio::SoundId::ClothRustle);
        }
    }
    say(done.line);
    notesSay(done.line,
             done.result == sim::ServiceResult::Served ? NotesInk::Accent : NotesInk::Worse);
    if (isRing && done.result == sim::ServiceResult::Served && tavern_->wearingIllusionRing()) {
        closeNotes();
        openGuiseMenu();
    }
}

void Session::dropKitItem(std::int32_t item) {
    syncTavernToBody();
    const sim::Tavern::StealResult done = tavern_->dropItem(item);
    if (audio_ != nullptr) {
        audio_->playOneShot(done.result == sim::ServiceResult::Served
                                ? audio::SoundId::ThudMedium
                                : audio::SoundId::UiTick);
    }
    say(done.line);
    notesSay(done.line,
             done.result == sim::ServiceResult::Served ? NotesInk::Accent : NotesInk::Worse);
}

void Session::slotKitItem(std::int32_t item, int delta, int direct) {
    const sim::ItemDef* thing = tavern_->items().at(item);
    if (thing == nullptr) {
        return;
    }
    if (thing->slot == sim::ItemSlot::None && thing->effects.empty()) {
        if (audio_ != nullptr) {
            audio_->playOneShot(audio::SoundId::UiTick);
        }
        notesSay("THE " + thing->name + " TAKES NO QUICK SLOT.", NotesInk::Dim);
        return;
    }
    std::int32_t current = -1;
    for (std::int32_t slot = 0; slot < sim::Tavern::kQuickSlotCount; ++slot) {
        if (tavern_->slotItemIndex(slot) == item) {
            current = slot;
            break;
        }
    }
    std::int32_t next = -1;
    if (direct >= 0) {
        next = current == direct ? -1 : direct;
    } else {
        const std::int32_t positions = sim::Tavern::kQuickSlotCount + 1;
        next = ((current + 1 + delta) % positions + positions) % positions - 1;
    }
    if (current >= 0) {
        tavern_->clearSlot(current);
    }
    if (next >= 0) {
        tavern_->bindItemToSlot(next, item);
    }
    if (audio_ != nullptr) {
        audio_->playOneShot(audio::SoundId::UiTick);
    }
    notesSay(next >= 0 ? thing->name + " -- QUICK SLOT " + n(next + 1) + "."
                       : thing->name + " -- OFF THE QUICK BAR.");
}

void Session::notesConfirm() {
    const NotesTab tab = notesTab();
    const int cursor = notesCursor();
    if (tab == NotesTab::Pack) {
        const std::vector<KitRow> rows = notesPackRows();
        if (cursor >= 0 && cursor < static_cast<int>(rows.size())) {
            wearKitItem(rows[static_cast<std::size_t>(cursor)]);
            const int count = static_cast<int>(notesPackRows().size());
            int& at = notesCursor_[static_cast<std::size_t>(NotesTab::Pack)];
            at = count > 0 ? std::min(at, count - 1) : 0;
            notesTouched();
        }
        return;
    }
    if (tab == NotesTab::Grimoire) {
        if (notesFilter() == kGrimoireFilterHeld) {
            return;
        }
        const std::vector<std::int32_t> rows = notesSpellRows();
        if (cursor < 0 || cursor >= static_cast<int>(rows.size())) {
            return;
        }
        const std::int32_t index = rows[static_cast<std::size_t>(cursor)];
        const std::vector<sim::Spell>& spells = tavern_->dialogue().grimoire().spells();
        if (tavern_->equipSpellAt(index)) {
            grimoireCursor_ = index;
            if (audio_ != nullptr) {
                audio_->playOneShot(audio::SoundId::UiConfirm);
            }
            notesSay("READY: " + spells[static_cast<std::size_t>(index)].displayName + ".");
        }
        return;
    }
    if (tab == NotesTab::Casebook) {
        if (notesLogFocus_) {
            notesFollow();
            return;
        }
        const std::vector<CasebookShelfRow> rows = notesCaseRows();
        if (cursor < 0 || cursor >= static_cast<int>(rows.size())) {
            return;
        }
        const CasebookShelfRow& row = rows[static_cast<std::size_t>(cursor)];
        if (row.errand || notesFilter() == kCaseFilterLetters) {
            return;
        }
        // INTO THE CASE: the log takes the keys, its newest entry picked.
        notesLogFocus_ = true;
        notesLogCursor_ = 0;
        notesTouched();
        const NotesView& view =
            notesView(notesCache_.width > 0 ? notesCache_.width : config().width,
                      notesCache_.height > 0 ? notesCache_.height : config().height);
        notesLogCursor_ = std::max(0, static_cast<int>(view.detail.logRefs.size()) - 1);
        if (audio_ != nullptr) {
            audio_->playOneShot(audio::SoundId::BookFlip);
        }
        notesTouched();
    }
}

void Session::notesDrop() {
    if (notesTab() != NotesTab::Pack) {
        return;
    }
    const std::vector<KitRow> rows = notesPackRows();
    const int cursor = notesCursor();
    if (cursor < 0 || cursor >= static_cast<int>(rows.size())) {
        return;
    }
    dropKitItem(rows[static_cast<std::size_t>(cursor)].item);
    const int count = static_cast<int>(notesPackRows().size());
    int& at = notesCursor_[static_cast<std::size_t>(NotesTab::Pack)];
    at = count > 0 ? std::min(at, count - 1) : 0;
    notesTouched();
}

void Session::notesSlot(int delta) { notesSlotWith(delta, -1); }

void Session::notesBindSlot(int slot) { notesSlotWith(0, slot); }

void Session::notesSlotWith(int delta, int direct) {
    const NotesTab tab = notesTab();
    const int cursor = notesCursor();
    if (tab == NotesTab::Pack) {
        const std::vector<KitRow> rows = notesPackRows();
        if (cursor >= 0 && cursor < static_cast<int>(rows.size()) &&
            rows[static_cast<std::size_t>(cursor)].inKit) {
            slotKitItem(rows[static_cast<std::size_t>(cursor)].item, delta, direct);
        }
        return;
    }
    if (tab != NotesTab::Grimoire || notesFilter() == kGrimoireFilterHeld) {
        return;
    }
    const std::vector<std::int32_t> rows = notesSpellRows();
    if (cursor < 0 || cursor >= static_cast<int>(rows.size())) {
        return;
    }
    const std::vector<sim::Spell>& spells = tavern_->dialogue().grimoire().spells();
    const sim::Spell& spell = spells[static_cast<std::size_t>(rows[static_cast<std::size_t>(cursor)])];
    std::int32_t current = -1;
    for (std::int32_t s = 0; s < sim::Tavern::kQuickSlotCount; ++s) {
        const sim::Spell* bound = tavern_->slotSpell(s);
        if (bound != nullptr && bound->id == spell.id) {
            current = s;
            break;
        }
    }
    std::int32_t next = -1;
    if (direct >= 0) {
        next = current == direct ? -1 : direct;
    } else {
        const std::int32_t positions = sim::Tavern::kQuickSlotCount + 1;
        next = ((current + 1 + delta) % positions + positions) % positions - 1;
    }
    if (current >= 0) {
        tavern_->clearSlot(current);
    }
    if (next >= 0) {
        (void)tavern_->bindSpellToSlot(next, spell.id);
    }
    if (audio_ != nullptr) {
        audio_->playOneShot(audio::SoundId::UiTick);
    }
    notesSay(next >= 0 ? spell.displayName + " -- QUICK SLOT " + n(next + 1) + "."
                       : spell.displayName + " -- OFF THE QUICK BAR.");
}

void Session::notesFollow() {
    if (notesTab() != NotesTab::Casebook) {
        return;
    }
    const std::vector<CasebookShelfRow> rows = notesCaseRows();
    const int cursor = notesCursor();
    if (cursor < 0 || cursor >= static_cast<int>(rows.size())) {
        return;
    }
    const CasebookShelfRow& row = rows[static_cast<std::size_t>(cursor)];
    if (!row.book || row.bookId < 0) {
        if (audio_ != nullptr) {
            audio_->playOneShot(audio::SoundId::UiTick);
        }
        notesSay(row.errand ? std::string(kErrandFindLine)
                            : std::string("A STAGE IS NOT A PLACE. THE BOOK SAYS WHERE."),
                 NotesInk::Dim);
        return;
    }
    const CaseBookId id = static_cast<CaseBookId>(row.bookId);
    std::int32_t lead = -1;
    if (notesLogFocus_) {
        const NotesDetail& detail = notesCache_.detail;
        if (notesLogCursor_ >= 0 && notesLogCursor_ < static_cast<int>(detail.logRefs.size())) {
            lead = detail.logRefs[static_cast<std::size_t>(notesLogCursor_)];
        }
    } else {
        lead = newestOpenLead(bookOf(id));
    }
    if (lead < 0) {
        if (audio_ != nullptr) {
            audio_->playOneShot(audio::SoundId::UiTick);
        }
        notesSay("NOTHING OPEN IN IT TO FOLLOW.", NotesInk::Dim);
        return;
    }
    pageNote_.clear();
    (void)followLead(id, lead);
    notesSay(pageNote_.empty() ? std::string("THE COMPASS HOLDS IT.") : pageNote_);
}

bool Session::notesBack() {
    if (!notesUp()) {
        return false;
    }
    if (notesLogFocus_) {
        notesLogFocus_ = false;
        if (audio_ != nullptr) {
            audio_->playOneShot(audio::SoundId::UiTick);
        }
        notesTouched();
        return true;
    }
    closeNotes();
    return false;
}

// ---------------------------------------------------------------------------
// the keys
// ---------------------------------------------------------------------------

Session::NotesKey Session::routeNotesKey(Key key) {
    if (!notesUp() || key == Key::None) {
        return NotesKey::Pass;
    }
    const NotesTab tab = notesTab();
    const Action action = controls_.actionFor(key);
    // THE CASEBOOK'S OWN DOOR, the journal index, answers first (I, pad Y,
    // `/`), and once it's open it has every key: it's a page inside a page.
    if (tab == NotesTab::Casebook && !notesLogFocus_ && routeJournalKey(key)) {
        return NotesKey::Taken;
    }
    if (journalIndexOpen()) {
        return NotesKey::Pass;
    }
    // Close: the keys that open them. Tab, J (Menu, whatever it's bound to),
    // and M while the map is the page up.
    if (key == Key::Tab || action == Action::Menu) {
        if (key == Key::PadUp) {
            // The D-pad reads as list movement on a page (the parity pass);
            // the pad closes on B.
            moveNotesCursor(-1);
            return NotesKey::Taken;
        }
        closeNotes();
        return NotesKey::Taken;
    }
    if (action == Action::Map) {
        toggleNotes(NotesTab::Map);
        return NotesKey::Taken;
    }
    // THE FIVE TABS: Q / E, the shoulders, and the old page keys.
    if (key == Key::Q || key == Key::PadLeftBumper || key == Key::LeftBracket) {
        stepNotesTab(-1);
        return NotesKey::Taken;
    }
    if (key == Key::E || key == Key::PadRightBumper || key == Key::RightBracket) {
        stepNotesTab(1);
        return NotesKey::Taken;
    }
    if (key == Key::Escape) {
        (void)notesBack();
        return NotesKey::Taken;
    }
    if (tab == NotesTab::Map) {
        // Everything else on the map is the map's: its cursor, its own view
        // tabs on the triggers, zoom, travel. main.cpp's map branch has them.
        return NotesKey::Pass;
    }
    const bool hasFilters = notesFilterCountNow(tab) > 0;
    // SUB-TABS: left / right on a keyboard, the triggers on a pad.
    // The movement keys by their bindings, as every page reads them.
    const bool left = key == Key::Left || action == Action::StrafeLeft;
    const bool right = key == Key::Right || action == Action::StrafeRight;
    if (hasFilters && (left || key == Key::PadLeftTrigger)) {
        stepNotesFilter(-1);
        return NotesKey::Taken;
    }
    if (hasFilters && (right || key == Key::PadRightTrigger)) {
        stepNotesFilter(1);
        return NotesKey::Taken;
    }
    // ROWS.
    if (key == Key::Up || key == Key::PadUp || key == Key::WheelUp || action == Action::Forward) {
        moveNotesCursor(-1);
        return NotesKey::Taken;
    }
    if (key == Key::Down || key == Key::PadDown || key == Key::WheelDown ||
        action == Action::Back) {
        moveNotesCursor(1);
        return NotesKey::Taken;
    }
    if (key == Key::PageUp || key == Key::PageDown) {
        const NotesLayout l =
            notesLayout(notesCache_.width > 0 ? notesCache_.width : config().width,
                        notesCache_.height > 0 ? notesCache_.height : config().height);
        const int page = std::max(1, notesVisibleRows(l) - 1);
        moveNotesCursor(key == Key::PageUp ? -page : page);
        return NotesKey::Taken;
    }
    if (key == Key::Enter || key == Key::PadSouth || key == Key::Space) {
        notesConfirm();
        return NotesKey::Taken;
    }
    if (tab == NotesTab::Pack && key == Key::X) {
        notesDrop();
        return NotesKey::Taken;
    }
    if (tab == NotesTab::Pack && (key == Key::Z || key == Key::PadNorth)) {
        cycleNotesSort();
        return NotesKey::Taken;
    }
    if (tab == NotesTab::Casebook && (key == Key::F || key == Key::PadWest)) {
        notesFollow();
        return NotesKey::Taken;
    }
    if ((tab == NotesTab::Pack || tab == NotesTab::Grimoire) &&
        (key == Key::PadLeft || key == Key::PadRight)) {
        notesSlot(key == Key::PadLeft ? -1 : 1);
        return NotesKey::Taken;
    }
    if (tab == NotesTab::Pack || tab == NotesTab::Grimoire) {
        const int slotBase = static_cast<int>(Action::QuickSlot1);
        const int number = static_cast<int>(action) - slotBase;
        if (number >= 0 && number < 9) {
            notesBindSlot(number);
            return NotesKey::Taken;
        }
        if (action == Action::QuickSlot0) {
            notesBindSlot(9);
            return NotesKey::Taken;
        }
    }
    return NotesKey::Declined;
}

Session::NotesKey Session::notesPointer(int frameWidth, int frameHeight, int px, int py,
                                        bool click) {
    if (!notesUp() || journalIndexOpen()) {
        return NotesKey::Pass;
    }
    const NotesView& view = notesView(frameWidth, frameHeight);
    const NotesHit hit = notesHitAt(view, px, py);
    switch (hit.kind) {
        case NotesHit::Kind::Tab:
            if (click) {
                setNotesTab(static_cast<NotesTab>(hit.index));
            }
            return NotesKey::Taken;
        case NotesHit::Kind::Filter:
            if (click) {
                setNotesFilter(hit.index);
            }
            return NotesKey::Taken;
        case NotesHit::Kind::Column:
            if (click) {
                sortNotesBy(hit.index);
            }
            return NotesKey::Taken;
        case NotesHit::Kind::Row:
            // HOVER MIRRORS THE CURSOR (main.cpp's session_pointer header):
            // the pointer moves the same cursor the keys do; a click on the
            // row it's on is ENTER.
            if (hit.index != notesCursor()) {
                setNotesCursor(hit.index);
            } else if (click) {
                notesConfirm();
            }
            return NotesKey::Taken;
        case NotesHit::Kind::LogEntry:
        case NotesHit::Kind::Verb:
        case NotesHit::Kind::None:
            break;
    }
    return notesTab() == NotesTab::Map ? NotesKey::Pass : NotesKey::Taken;
}

void Session::stepNotesPaused() {
    // The page's own eases, and nothing else: the open/close fade, the map's
    // rise, the commit pulse, the alert row. The world is not stepped.
    syncPanelAnim();
    panelAnim_.advance();
    alertAnim_.advance();
    districtMapAnim_.advance();
    commitPulse_.advance();
    if (notesNoteFrames_ > 0) {
        --notesNoteFrames_;
        if (notesNoteFrames_ == 0) {
            notesNote_.clear();
            notesTouched();
        }
    }
}

// ---------------------------------------------------------------------------
// the model
// ---------------------------------------------------------------------------

std::uint64_t Session::notesKeyFor(int width, int height) const noexcept {
    // Everything a page reads that can move while it's held: the tab and its
    // sub-tab, cursor, sort and log; which hand is on the controls; the
    // window; and the revision every verb bumps. While the world runs under
    // the notes (the opening page, a capture's settle), the world is a moving
    // input too, and the model is rebuilt each frame.
    std::uint64_t h = 1469598103934665603ULL;
    const auto mix = [&h](std::uint64_t v) {
        h ^= v + 0x9E3779B97F4A7C15ULL + (h << 6U) + (h >> 2U);
    };
    mix(static_cast<std::uint64_t>(notesTab()));
    mix(static_cast<std::uint64_t>(notesFilter()));
    mix(static_cast<std::uint64_t>(notesCursor()));
    mix(static_cast<std::uint64_t>(notesSortColumn_) * 2U + (notesSortDesc_ ? 1U : 0U));
    mix(static_cast<std::uint64_t>(notesLogFocus_ ? 1 : 0));
    mix(static_cast<std::uint64_t>(notesLogCursor_));
    mix(static_cast<std::uint64_t>(promptDevice_));
    mix(static_cast<std::uint64_t>(width) << 32U | static_cast<std::uint32_t>(height));
    mix(notesRevision_);
    mix(static_cast<std::uint64_t>(controls_.textSize) + 7U);  // LAYOUT PASS: TEXT SIZE
    return h;
}

const NotesView& Session::notesView(int width, int height) const {
    const std::uint64_t key = notesKeyFor(width, height);
    // While the world runs under the page (the opening page), what it reads
    // moves too: rebuilt every few frames rather than every one.
    constexpr std::uint64_t kLiveRebuildFrames = 8;
    const bool live = !notesPausesWorld() &&
                      notesDrawFrames_ - notesBuiltAtFrame_ >= kLiveRebuildFrames;
    if (key != notesCacheKey_ || !notesCache_.open || live) {
        buildNotesView(notesCache_, width, height);
        notesCacheKey_ = key;
        ++notesBuildSerial_;
        notesBuiltAtFrame_ = notesDrawFrames_;
    }
    return notesCache_;
}

bool Session::notesCoverWorld() const noexcept {
    // Every tab, the map included: each is drawn onto an opaque ground.
    return notesUp() && !journalIndexOpen();
}

void Session::buildNotesView(NotesView& view, int width, int height) const {
    view = NotesView{};
    view.open = notesUp();
    view.tab = notesTab();
    view.width = width;
    view.height = height;
    const bool pad = promptDevice_ == InputDevice::Pad;
    view.prevKey = pad ? "LB" : "Q";
    view.nextKey = pad ? "RB" : "E";
    view.stripReadout = "THE WARD WAITS";
    const NotesLayout layout = notesLayout(width, height);
    if (!view.open || !layout.usable) {
        return;
    }
    notesSheetPaged_ = notesSheetPaged(layout);
    const int count = notesFilterCountNow(view.tab);
    for (int i = 0; i < count; ++i) {
        view.filters.emplace_back(view.tab == NotesTab::Pack       ? packFilterName(i)
                                  : view.tab == NotesTab::Grimoire ? grimoireFilterName(i)
                                  : view.tab == NotesTab::Sheet    ? sheetPageName(i)
                                                                   : caseFilterName(i));
    }
    view.filter = count > 0 ? std::clamp(notesFilter(), 0, count - 1) : 0;
    view.filterPrevKey = pad ? "LT" : std::string(kGlyphLeft);
    view.filterNextKey = pad ? "RT" : std::string(kGlyphRight);
    view.close = NotesVerb{pad ? "B" : "TAB", "CLOSE"};
    view.note = notesNote_;
    view.noteInk = notesNoteInk_;
    switch (view.tab) {
        case NotesTab::Sheet:
            buildNotesSheet(view, layout);
            break;
        case NotesTab::Pack:
            buildNotesPack(view, layout);
            break;
        case NotesTab::Grimoire:
            buildNotesGrimoire(view, layout);
            break;
        case NotesTab::Casebook:
            buildNotesCasebook(view, layout);
            break;
        case NotesTab::Map:
            break;
    }
    // LAYOUT PASS (P15+): the builders wrote whole names; the table now
    // decides what columns it can afford and cuts only what still won't fit.
    notesSettleTable(view.table, std::max(0, layout.dividerCell - 1));
}

void Session::buildNotesSheet(NotesView& view, const NotesLayout& layout) const {
    using Row = NotesSheetRow;
    const auto title = [](std::string label, std::string note = {}) {
        Row r;
        r.kind = Row::Kind::Title;
        r.label = std::move(label);
        r.note = std::move(note);
        return r;
    };
    const auto bar = [](std::string label, std::string value, std::int32_t filled,
                        std::int32_t total, std::string note = {}) {
        Row r;
        r.kind = Row::Kind::Bar;
        r.label = std::move(label);
        r.value = std::move(value);
        r.filled = filled;
        r.total = total;
        r.note = std::move(note);
        return r;
    };
    const auto fact = [](std::string label, std::string value, NotesInk ink = NotesInk::Number) {
        Row r;
        r.kind = Row::Kind::Fact;
        r.label = std::move(label);
        r.value = std::move(value);
        r.valueInk = ink;
        return r;
    };
    const auto line = [](std::string label, NotesInk ink = NotesInk::Dim) {
        Row r;
        r.kind = Row::Kind::Line;
        r.label = std::move(label);
        r.labelInk = ink;
        return r;
    };
    const Row gap{};
    // LAYOUT PASS (P15+): a paged sheet sets each column the full width.
    const bool paged = notesSheetPaged(layout);
    if (paged) {
        view.sheetPage = view.filter;
    }
    const auto cellsOf = [&layout, paged](int column) {
        return layout.metric.cellsIn(paged ? notesSheetPageRect(layout).w
                                           : layout.sheet[static_cast<std::size_t>(column)].w);
    };
    const sim::DialogueDirector& talk = tavern_->dialogue();
    const sim::Legend book = legend();
    view.heading = upper(book.title());
    view.readout = "LOAD " + n(tavern_->loadDrams()) + "/" + n(tavern_->loadBudget()) +
                   "   COIN " + n(tavern_->playerCoin());
    view.foot = {};

    // -- column one: the body ------------------------------------------------
    std::vector<Row>& body = view.sheet[0];
    const int w0 = cellsOf(0);
    body.push_back(title("ATTRIBUTES"));
    const sim::AttributeBlock& base = tavern_->playerAttributes();
    const sim::AttributeBlock live = tavern_->effectiveAttributes();
    for (std::size_t i = 0; i < sim::kAttributeCount; ++i) {
        const auto attribute = static_cast<sim::AttributeId>(i);
        const std::int32_t now = live.value(attribute);
        const std::int32_t delta = now - base.value(attribute);
        // FORTIFIED GREEN, DRAINED RED: the colour says it before the number.
        Row r = bar(notesFit(sim::attributeName(attribute), w0 / 3), n(now), now,
                    sim::kAttributeCeiling,
                    delta > 0 ? "+" + n(delta) : (delta < 0 ? n(delta) : std::string{}));
        r.labelInk = delta > 0 ? NotesInk::Better : delta < 0 ? NotesInk::Worse : NotesInk::Prose;
        r.valueInk = delta > 0 ? NotesInk::Better : delta < 0 ? NotesInk::Worse : NotesInk::Number;
        r.barInk = delta < 0 ? NotesInk::Worse : NotesInk::Number;
        body.push_back(std::move(r));
    }
    body.push_back(gap);
    body.push_back(title("THE BODY"));
    body.push_back(bar("HEALTH", n(tavern_->playerHp()), tavern_->playerHp(),
                       tavern_->playerHpMax(), "/" + n(tavern_->playerHpMax())));
    body.back().barInk = NotesInk::Worse;
    const sim::PlayerFatigue& wind = tavern_->playerFatigue();
    body.push_back(bar("WIND", n(wind.currentPoints()), wind.currentPoints(), wind.maxPoints(),
                       "/" + n(wind.maxPoints())));
    body.back().barInk = NotesInk::Key;
    body.push_back(gap);
    body.push_back(title("THE LEGEND"));
    for (std::size_t i = 0; i < sim::kLegendTracks; ++i) {
        const sim::LegendRow& track = book.rows()[i];
        std::string_view name = sim::legendTrackName(track.track);
        if (name.substr(0, 4) == "THE ") {
            name.remove_prefix(4);
        }
        Row r = bar(upper(name), n(track.score), track.score,
                    track.nextAt > 0 ? track.nextAt : std::max<std::int32_t>(1, track.score),
                    track.nextAt > 0 ? "/" + n(track.nextAt) : std::string("TOP"));
        r.barInk = NotesInk::Accent;
        body.push_back(std::move(r));
        if (!track.title.empty()) {
            Row t = line(notesFit("  " + upper(track.title), w0));
            body.push_back(std::move(t));
        }
    }

    // -- column two: the skills ---------------------------------------------
    // MAJOR AND MINOR. Creation's designations aren't kept past the sheet it
    // wrote (a save carries the levels, not the tiers), so the notes read
    // them back the way a stranger would: the six you're best at are your
    // major skills -- a Primary starts at 30 and a Major at 15, so on a fresh
    // character this IS the designation -- and the rest you've worked at are
    // minor. LANE-NOTES.md asks whether to carry the tiers in the save.
    std::vector<Row>& skills = view.sheet[1];
    const int w1 = cellsOf(1);
    struct Skill {
        const sim::SkillTrack::Entry* entry;
    };
    std::vector<Skill> worked;
    for (const sim::SkillTrack::Entry& skill : talk.skills().entries()) {
        worked.push_back(Skill{&skill});
    }
    std::stable_sort(worked.begin(), worked.end(), [](const Skill& a, const Skill& b) {
        return a.entry->level != b.entry->level ? a.entry->level > b.entry->level
                                                : a.entry->uses > b.entry->uses;
    });
    const auto skillRow = [&](const sim::SkillTrack::Entry& skill) {
        const std::int32_t need =
            skill.level >= 100 ? 1
                               : std::max(1, talk.skills().scaledUsesForLevel(skill.id, skill.level));
        const std::int32_t have = skill.level >= 100 ? 1 : std::min(skill.uses, need);
        std::string governed = skill.governingAttribute.has_value()
                                   ? std::string(sim::attributeAbbrev(*skill.governingAttribute))
                                   : std::string("--");
        Row r = bar(notesFit(skill.displayName.empty() ? skill.id : skill.displayName, w1 * 55 / 100 - 1),
                    n(skill.level), have, need, std::move(governed));
        r.barInk = NotesInk::Number;
        return r;
    };
    // Six major, six minor (a calling's 3 Primary + 3 Major, and its Minor
    // row), and the rest under OTHER SKILLS, so every skill has a line.
    constexpr std::size_t kMajorCount = 6;
    constexpr std::size_t kMinorCount = 6;
    const auto block = [&](std::string_view heading, std::size_t from, std::size_t to) {
        if (from >= worked.size()) {
            return;
        }
        if (!skills.empty()) {
            skills.push_back(gap);
        }
        skills.push_back(title(std::string(heading)));
        std::vector<Skill> part(worked.begin() + static_cast<std::ptrdiff_t>(from),
                                worked.begin() +
                                    static_cast<std::ptrdiff_t>(std::min(to, worked.size())));
        if (from > 0) {
            std::stable_sort(part.begin(), part.end(), [](const Skill& a, const Skill& b) {
                return a.entry->displayName < b.entry->displayName;
            });
        }
        for (const Skill& s : part) {
            skills.push_back(skillRow(*s.entry));
        }
    };
    block("MAJOR SKILLS", 0, kMajorCount);
    block("MINOR SKILLS", kMajorCount, kMajorCount + kMinorCount);
    block("OTHER SKILLS", kMajorCount + kMinorCount, worked.size());

    // -- column three: standing and the ward --------------------------------
    std::vector<Row>& standing = view.sheet[2];
    const int w2 = cellsOf(2);
    standing.push_back(title("STANDING"));
    const sim::FactionLedger& ledger = talk.standings();
    int listed = 0;
    if (const sim::FactionRegistry* guilds = ledger.registry(); guilds != nullptr) {
        for (std::int32_t i = 0; i < static_cast<std::int32_t>(ledger.size()); ++i) {
            const sim::Faction* who = guilds->at(i);
            if (who == nullptr) {
                continue;
            }
            const std::int32_t now = ledger.standing(i);
            const sim::FactionRank* next = ledger.nextRung(i);
            std::string_view called = who->displayName.empty() ? std::string_view(who->id)
                                                                : std::string_view(who->displayName);
            if (called.substr(0, 4) == "THE " || called.substr(0, 4) == "The ") {
                called.remove_prefix(4);
            }
            const std::string name = notesFit(called, w2 * 55 / 100 - 1);
            Row r = bar(name, n(now), std::max<std::int32_t>(0, now),
                        next != nullptr ? std::max<std::int32_t>(1, next->standing)
                                        : std::max<std::int32_t>(1, now));
            r.valueInk = now < 0 ? NotesInk::Worse : NotesInk::Number;
            r.barInk = now < 0 ? NotesInk::Worse : NotesInk::Accent;
            standing.push_back(std::move(r));
            // The rank under the name, and where the next rung is, dim on
            // the right: TAKEN ON AT for an outsider, NEXT AT for a member.
            std::string rank;
            if (const std::string_view titled = ledger.rankTitle(i); !titled.empty() &&
                                                                      ledger.isMember(i)) {
                rank = "  " + upper(titled);
            } else {
                rank = "  OUTSIDE";
            }
            std::string rung;
            if (next != nullptr) {
                rung = (ledger.isMember(i) ? "NEXT AT " : "TAKEN ON AT ") + n(next->standing);
            } else if (ledger.rank(i) > 0) {
                rung = "THE TOP";
            }
            Row ranked = fact(std::move(rank), std::move(rung), NotesInk::Dim);
            ranked.labelInk = ledger.isMember(i) ? NotesInk::Prose : NotesInk::Dim;
            standing.push_back(std::move(ranked));
            ++listed;
        }
    }
    if (listed == 0) {
        standing.push_back(line("  NOBODY IN THE WARD KNOWS YOUR NAME YET."));
    }
    standing.push_back(gap);
    standing.push_back(title("THE WARD"));
    standing.push_back(fact("REPUTATION", upper(talk.ledger().reputationLabel()), NotesInk::Prose));
    standing.push_back(fact("COIN", n(tavern_->playerCoin())));
    const std::int32_t heat = talk.crimes().heat();
    standing.push_back(fact("HEAT WITH THE WATCH", n(heat),
                            heat > 0 ? NotesInk::Worse : NotesInk::Number));
    standing.push_back(fact("LOAD", n(tavern_->loadDrams()) + "/" + n(tavern_->loadBudget()) +
                                        " DRAMS"));
    standing.push_back(fact("CASES CLOSED", n(closedBookCount())));
    standing.push_back(fact("LETTERS KEPT", n(static_cast<std::int64_t>(unlockedLetters().size()))));
    standing.push_back(fact("CRAFTINGS KNOWN",
                            n(static_cast<std::int64_t>(talk.grimoire().spells().size()))));
    // Cut every label to its column; a fact whose value won't sit beside
    // its label takes a second line for the value instead of printing over it.
    for (int c = 0; c < kSheetColumns; ++c) {
        std::vector<Row>& column = view.sheet[static_cast<std::size_t>(c)];
        const int width = cellsOf(c);
        std::vector<Row> fitted;
        fitted.reserve(column.size() + 4);
        for (Row& r : column) {
            if (r.kind == Row::Kind::Line || r.kind == Row::Kind::Title) {
                r.label = notesFit(r.label, width - static_cast<int>(r.note.size()) - 1);
            }
            if (r.kind == Row::Kind::Fact &&
                static_cast<int>(r.label.size() + r.value.size()) + 1 > width) {
                Row below = line(notesFit("  " + r.value, width), r.valueInk);
                r.value.clear();
                r.label = notesFit(r.label, width);
                fitted.push_back(std::move(r));
                fitted.push_back(std::move(below));
                continue;
            }
            fitted.push_back(std::move(r));
        }
        column = std::move(fitted);
    }
}

void Session::buildNotesPack(NotesView& view, const NotesLayout& layout) const {
    const bool pad = promptDevice_ == InputDevice::Pad;
    const sim::ItemRegistry& items = tavern_->items();
    const sim::Kit& kit = tavern_->kit();
    view.readout = "LOAD " + n(tavern_->loadDrams()) + "/" + n(tavern_->loadBudget()) +
                   " DRAMS   COIN " + n(tavern_->playerCoin());
    NotesTable& table = view.table;
    table.columns = {
        NotesColumn{"NAME", 0, false, true},
        NotesColumn{"", 8, false, false},
        NotesColumn{"WT", 4, true, true},
        NotesColumn{"WORTH", 5, true, true},
        NotesColumn{"COND", 4, true, true},
    };
    table.sortColumn = notesSortColumn_;
    table.sortDescending = notesSortDesc_;
    const int free = kNotesUncut;  // notesSettleTable cuts, once the columns are settled
    const std::vector<KitRow> rows = notesPackRows();
    table.cursor = rows.empty() ? 0 : std::clamp(notesCursor(), 0, static_cast<int>(rows.size()) - 1);
    table.rows.reserve(rows.size());
    for (const KitRow& kr : rows) {
        const sim::ItemDef* thing = items.at(kr.item);
        if (thing == nullptr) {
            continue;
        }
        NotesRow row;
        row.ref = kr.item;
        std::string name = thing->name;
        if (kr.count > 1) {
            name += " X" + n(kr.count);
        }
        row.cells[0] = notesFit(name, free);
        row.inks[0] = NotesInk::Prose;
        const bool worn = kr.inKit && kit.isWorn(kr.item);
        if (worn) {
            // Named in its slot: HAND, OFF-HAND, HEAD, BODY, HANDS, FEET,
            // TRINKET -- the slot it's actually on, not the one it says.
            row.marked = true;
            row.cells[1] = std::string(sim::itemSlotShortWord(wornSlotOf(kit, kr.item, thing->slot)));
            row.inks[1] = NotesInk::Accent;
        } else {
            for (std::int32_t slot = 0; slot < sim::Tavern::kQuickSlotCount; ++slot) {
                if (tavern_->slotItemIndex(slot) == kr.item) {
                    row.cells[1] = "Q" + n(slot + 1 == 10 ? 0 : slot + 1);
                    row.inks[1] = NotesInk::Key;
                    break;
                }
            }
        }
        std::int64_t drams = static_cast<std::int64_t>(thing->drams) * kr.count;
        if (kr.item == items.indexOf("bale")) {
            drams = tavern_->dialogue().crimes().baleUnits() *
                    sim::contrabandWeight(tavern_->dialogue().crimes().baleGood());
        }
        row.cells[2] = n(drams);
        row.inks[2] = NotesInk::Number;
        const std::int64_t worth = static_cast<std::int64_t>(std::max(0, thing->royals)) * kr.count;
        row.cells[3] = worth > 0 ? n(worth) : std::string("-");
        row.inks[3] = worth > 0 ? NotesInk::Number : NotesInk::Dim;
        const int cond = conditionPercent(*thing);
        row.cells[4] = cond >= 0 ? n(cond) + "%" : std::string{};
        row.inks[4] = NotesInk::Number;
        table.rows.push_back(std::move(row));
    }
    const int filter = notesFilter();
    table.empty = filter == 0 ? "NOTHING CARRIED."
                              : "NO " + std::string(packFilterName(filter)) + " CARRIED.";
    table.emptyHint = filter == 0 ? "WHAT YOU PICK UP IS KEPT HERE."
                                  : std::string("THE OTHER TABS HOLD THE REST.");
    // The foot: the page's verbs in the live hand's words.
    const std::string confirm(promptConfirmKey(promptDevice_));
    view.foot = {
        NotesVerb{pad ? std::string(kGlyphUpDown) : std::string(kGlyphUpDown), "PICK"},
        NotesVerb{pad ? "Y" : "Z", "SORT"},
        NotesVerb{pad ? "X" : "X", "DROP"},
    };
    if (table.rows.empty()) {
        view.foot.clear();  // nothing to pick, sort or drop
        view.detail.title = "THE PACK";
        view.detail.kind = "EVERY DRAM COUNTS AGAINST THE LOAD";
        return;
    }
    // THE SUBJECT: what the cursor is on, read closely, with the live diff
    // against what's in that slot now.
    const KitRow& at = rows[static_cast<std::size_t>(table.cursor)];
    const sim::ItemDef* thing = items.at(at.item);
    PackRow pr;
    const bool worn = at.inKit && kit.isWorn(at.item);
    pr.kind = worn ? PackRow::Kind::Slot : PackRow::Kind::Item;
    pr.item = at.item;
    pr.count = at.count;
    pr.inKit = at.inKit;
    pr.slot = thing == nullptr ? sim::ItemSlot::None
              : worn            ? wornSlotOf(kit, at.item, thing->slot)
                                : thing->slot;
    const InspectPane pane = packItemPane(pr);
    const int width = notesDetailCells(layout);
    NotesDetail& d = view.detail;
    d.title = std::string(pane.title);
    d.kind = std::string(pane.kind);
    d.alert = std::string(pane.alert);
    notesWrap(d.prose, pane.prose, width, NotesInk::Prose);
    for (const InspectFact& f : pane.facts) {
        d.facts.push_back(NotesFact{notesFit(f.label, width / 2), upper(f.value),
                                    NotesInk::Number});
    }
    if (worn && thing != nullptr) {
        d.facts.insert(d.facts.begin(),
                       NotesFact{"WORN", std::string(sim::itemSlotSheetLabel(
                                             wornSlotOf(kit, at.item, thing->slot))),
                                 NotesInk::Accent});
    }
    if (thing != nullptr) {
        if (const int cond = conditionPercent(*thing); cond >= 0) {
            d.facts.push_back(NotesFact{"CONDITION", n(cond) + "%", NotesInk::Number});
        }
    }
    if (!pane.compare.empty() && thing != nullptr) {
        const sim::ItemDef* inSlot = items.at(kit.worn(thing->slot));
        d.compareTitle = inSlot != nullptr ? "AGAINST THE " + inSlot->name +
                                                 (thing->slot == sim::ItemSlot::Hand
                                                      ? " IN YOUR HAND"
                                                      : " YOU WEAR")
                                           : "AGAINST NOTHING IN THAT SLOT";
        for (std::size_t i = 0; i < pane.compare.size(); ++i) {
            const InspectPane::Tone tone =
                i < pane.compareTone.size() ? pane.compareTone[i] : InspectPane::Tone::Plain;
            d.compare.push_back(NotesLine{pane.compare[i],
                                          tone == InspectPane::Tone::Better ? NotesInk::Better
                                          : tone == InspectPane::Tone::Worse ? NotesInk::Worse
                                                                             : NotesInk::Prose,
                                          2});
        }
    } else if (thing != nullptr && thing->slot != sim::ItemSlot::None && !worn && at.inKit &&
               !thing->fixed) {
        d.compareTitle = "AGAINST WHAT YOU WEAR";
        d.compare.push_back(NotesLine{"NO DIFFERENCE TO THE BLOW", NotesInk::Dim, 2});
    }
    if (at.inKit && thing != nullptr) {
        if (thing->slot != sim::ItemSlot::None && !thing->fixed) {
            const bool hand = thing->slot == sim::ItemSlot::Hand;
            d.verbs.push_back(NotesVerb{confirm, worn   ? (hand ? "PUT AWAY" : "TAKE OFF")
                                                 : hand ? "TAKE UP"
                                                        : "WEAR"});
            d.verbs.push_back(NotesVerb{pad ? std::string{kMotifLeft, kMotifRight} : "1-0", "SLOT"});
        } else if (!thing->effects.empty()) {
            d.verbs.push_back(NotesVerb{confirm, upper(thing->useVerb)});
            d.verbs.push_back(NotesVerb{pad ? std::string{kMotifLeft, kMotifRight} : "1-0", "SLOT"});
        }
    }
}

void Session::buildNotesGrimoire(NotesView& view, const NotesLayout& layout) const {
    const bool pad = promptDevice_ == InputDevice::Pad;
    const sim::DialogueDirector& talk = tavern_->dialogue();
    const std::vector<sim::Spell>& spells = talk.grimoire().spells();
    const sim::Spell* ready = tavern_->equippedSpell();
    const sim::PlayerFatigue& wind = tavern_->playerFatigue();
    const std::int32_t wit = tavern_->effectiveAttributes().value(sim::AttributeId::Wit);
    view.readout = "WIND " + n(wind.currentPoints()) + "/" + n(wind.maxPoints());
    NotesTable& table = view.table;
    const int filter = notesFilter();
    const int width = notesDetailCells(layout);
    const std::string confirm(promptConfirmKey(promptDevice_));
    view.foot = {NotesVerb{std::string(kGlyphUpDown), "PICK"}};
    const std::vector<std::int32_t> rows = notesSpellRows();
    table.cursor = rows.empty() ? 0 : std::clamp(notesCursor(), 0, static_cast<int>(rows.size()) - 1);
    NotesDetail& d = view.detail;
    if (filter == kGrimoireFilterHeld) {
        // WHAT'S HOLDING ON YOU NOW: Tavern::heldEffects(), each with what's
        // left of it.
        table.columns = {
            NotesColumn{"EFFECT", 0, false, false},
            NotesColumn{"ON", 6, false, false},
            NotesColumn{"STRENGTH", 8, true, false},
            NotesColumn{"LEFT", 7, true, false},
        };
        const int free = kNotesUncut;  // notesSettleTable cuts, once the columns are settled
        const auto& held = tavern_->heldEffects();
        const auto nameOf = [&](const sim::Tavern::ActiveHold& hold) {
            for (const sim::Spell& spell : spells) {
                if (spell.id == hold.spellId) {
                    return upper(spell.displayName);
                }
            }
            return upper(hold.spellId);
        };
        const auto whatOf = [](const sim::Tavern::ActiveHold& hold) {
            return hold.kind == sim::Tavern::HoldKind::Light
                       ? std::string("LIGHT")
                       : upper(sim::attributeName(hold.attribute));
        };
        for (const std::int32_t index : rows) {
            const sim::Tavern::ActiveHold& hold = held[static_cast<std::size_t>(index)];
            NotesRow row;
            row.ref = index;
            row.marked = true;
            row.cells[0] = notesFit(nameOf(hold), free);
            row.inks[0] = NotesInk::Prose;
            row.cells[1] = hold.kind == sim::Tavern::HoldKind::Light
                               ? std::string("LIGHT")
                               : std::string(sim::attributeAbbrev(hold.attribute));
            row.inks[1] = NotesInk::Dim;
            row.cells[2] = (hold.magnitude > 0 ? "+" : "") + n(hold.magnitude);
            row.inks[2] = hold.magnitude >= 0 ? NotesInk::Better : NotesInk::Worse;
            // Whole minutes in the list (rounded up); the detail has the seconds.
            const auto left = static_cast<std::int64_t>(tavern_->holdSecondsLeft(hold));
            row.cells[3] = left >= 60 ? n((left + 59) / 60) + " MIN" : n(left) + " SEC";
            row.inks[3] = NotesInk::Number;
            table.rows.push_back(std::move(row));
        }
        table.empty = "NOTHING HOLDS ON YOU NOW.";
        table.emptyHint = "A LINK YOU HOLD ON YOURSELF SHOWS HERE TILL IT LAPSES.";
        if (table.rows.empty()) {
            view.foot.clear();
            d.title = "HOLDING NOW";
            return;
        }
        const sim::Tavern::ActiveHold& hold =
            held[static_cast<std::size_t>(rows[static_cast<std::size_t>(table.cursor)])];
        d.title = std::string(nameOf(hold));
        d.kind = "HOLDING ON YOU";
        d.facts.push_back(NotesFact{"WHAT IT TUNES", whatOf(hold), NotesInk::Prose});
        d.facts.push_back(NotesFact{"STRENGTH", (hold.magnitude > 0 ? "+" : "") + n(hold.magnitude),
                                    hold.magnitude >= 0 ? NotesInk::Better : NotesInk::Worse});
        d.facts.push_back(NotesFact{
            "LAPSES IN",
            sim::durationWords(static_cast<std::int32_t>(tavern_->holdSecondsLeft(hold))),
            NotesInk::Number});
        return;
    }
    table.columns = {
        NotesColumn{"LINK", 0, false, false},
        NotesColumn{"WIND", 4, true, false},
        NotesColumn{"KIND", 7, false, false},
        NotesColumn{"REACH", 8, false, false},
    };
    const int free = kNotesUncut;  // notesSettleTable cuts, once the columns are settled
    for (const std::int32_t index : rows) {
        const sim::Spell& spell = spells[static_cast<std::size_t>(index)];
        NotesRow row;
        row.ref = index;
        row.marked = ready != nullptr && ready->id == spell.id;
        row.cells[0] = notesFit(spell.displayName, free);
        row.inks[0] = NotesInk::Prose;
        const std::int32_t cost = sim::spellWindCost(spell);
        row.cells[1] = n(cost);
        row.inks[1] = cost > wind.currentPoints() ? NotesInk::Worse : NotesInk::Number;
        row.cells[2] = notesFit(kindOf(spell), 7);
        row.inks[2] = NotesInk::Dim;
        row.cells[3] = std::string(reachWord(spell));
        row.inks[3] = NotesInk::Dim;
        table.rows.push_back(std::move(row));
    }
    table.empty = filter == 0 ? "NO CRAFTING HELD." : "NOTHING THAT REACHES THAT WAY.";
    table.emptyHint = filter == 0 ? "THE PRIEST OF THE FLAME TEACHES." : "";
    if (table.rows.empty()) {
        view.foot.clear();
        d.title = "THE GRIMOIRE";
        return;
    }
    const sim::Spell& spell =
        spells[static_cast<std::size_t>(rows[static_cast<std::size_t>(table.cursor)])];
    d.title = std::string(spell.displayName);
    std::string kind = std::string(sim::targetShapeWord(sim::targetShapeOf(spell.target)));
    if (spell.id.rfind("forged.", 0) == 0) {
        kind += "  FORGED";
    }
    d.kind = std::string(kind);
    if (ready != nullptr && ready->id == spell.id) {
        d.alert = "READY IN THE HAND";
    }
    const std::int32_t cost = sim::spellWindCost(spell);
    d.facts.push_back(NotesFact{"COST", n(cost) + " WIND",
                                cost > wind.currentPoints() ? NotesInk::Worse : NotesInk::Number});
    d.facts.push_back(NotesFact{"REACH", std::string(reachWord(spell)), NotesInk::Prose});
    if (!spell.components.empty()) {
        // The lead strand's strength and how long it holds; the rest below.
        const sim::SpellComponent& lead = spell.components.front();
        d.facts.push_back(NotesFact{"STRENGTH", n(lead.magnitude), NotesInk::Number});
        d.facts.push_back(NotesFact{"LASTS",
                                    lead.durationTicks > 0 ? upper(sim::durationWords(lead.durationTicks))
                                                           : std::string("AT ONCE"),
                                    NotesInk::Number});
    }
    if (spell.range > 0) {
        d.facts.push_back(NotesFact{"RANGE", n(spell.range), NotesInk::Number});
    }
    if (spell.areaRadius > 0) {
        d.facts.push_back(NotesFact{"SPREAD", n(spell.areaRadius), NotesInk::Number});
    }
    d.facts.push_back(NotesFact{"RECOVERS IN",
                                n(sim::witScaledCooldown(spell.cooldownTicks, wit)) + " SECONDS",
                                NotesInk::Number});
    d.facts.push_back(NotesFact{"DIFFICULTY", n(sim::spellDifficulty(spell)), NotesInk::Number});
    if (const sim::SkillTrack::Entry* skill = talk.skills().find(spell.skill); skill != nullptr) {
        d.facts.push_back(NotesFact{
            "SKILL",
            upper(skill->displayName) + " " + n(skill->level) +
                (spell.minLevel > 0 ? ", NEEDS " + n(spell.minLevel) : std::string{}),
            skill->level >= spell.minLevel ? NotesInk::Number : NotesInk::Worse});
    }
    for (std::int32_t slot = 0; slot < sim::Tavern::kQuickSlotCount; ++slot) {
        const sim::Spell* bound = tavern_->slotSpell(slot);
        if (bound != nullptr && bound->id == spell.id) {
            d.facts.push_back(NotesFact{"QUICK SLOT", n(slot + 1 == 10 ? 0 : slot + 1),
                                        NotesInk::Key});
            break;
        }
    }
    // EACH STRAND, in the forge's own words: what it does, how hard, how long.
    d.compareTitle = spell.components.size() == 1 ? "WHAT IT DOES" : "WHAT ITS STRANDS DO";
    for (const sim::SpellComponent& part : spell.components) {
        const sim::EffectKind effect = sim::effectKindOf(part.effect);
        std::string text = upper(sim::effectKindWord(effect)) + ", " +
                           upper(sim::effectModeWord(sim::effectModeOf(part.mode))) +
                           ", STRENGTH " + n(part.magnitude);
        if (part.durationTicks > 0) {
            text += ", " + sim::durationWords(part.durationTicks);
        }
        notesWrap(d.compare, text, width, NotesInk::Prose, 2);
    }
    d.verbs.push_back(NotesVerb{confirm, "READY"});
    d.verbs.push_back(NotesVerb{pad ? std::string{kMotifLeft, kMotifRight} : "1-0", "SLOT"});
}

void Session::buildNotesCasebook(NotesView& view, const NotesLayout& layout) const {
    const bool pad = promptDevice_ == InputDevice::Pad;
    const int filter = notesFilter();
    const int width = notesDetailCells(layout);
    NotesTable& table = view.table;
    const std::vector<CasebookShelfRow> rows = notesCaseRows();
    table.cursor = rows.empty() ? 0 : std::clamp(notesCursor(), 0, static_cast<int>(rows.size()) - 1);
    view.logFocus = notesLogFocus_;
    const std::string confirm(promptConfirmKey(promptDevice_));
    std::int32_t closed = 0;
    for (const CasebookShelfRow& row : casebookShelfRows()) {
        closed += row.state == "CLOSED" || row.state == "DONE" ? 1 : 0;
    }
    view.readout = n(closed) + " CLOSED";
    NotesDetail& d = view.detail;
    if (filter == kCaseFilterLetters) {
        table.columns = {NotesColumn{"FROM", 0, false, false},
                         NotesColumn{"WRITTEN AT", 16, false, false}};
        const int free = kNotesUncut;  // notesSettleTable cuts, once the columns are settled
        for (const CasebookShelfRow& r : rows) {
            NotesRow row;
            row.ref = r.bookId;
            row.cells[0] = notesFit(r.title, free);
            row.inks[0] = NotesInk::Parchment;
            row.cells[1] = notesFit(r.state, 16);
            row.inks[1] = NotesInk::Dim;
            table.rows.push_back(std::move(row));
        }
        table.empty = "NO LETTERS KEPT.";
        table.emptyHint = "A LETTER A LEAD TURNS UP IS KEPT HERE.";
        view.foot = {NotesVerb{std::string(kGlyphUpDown), "READ"}};
        if (table.rows.empty()) {
            view.foot.clear();
            d.title = "LETTERS";
            return;
        }
        // THE LETTER ITSELF, in the parchment ink every letter in this game
        // is read in.
        const sim::Letter& letter = letterAt(rows[static_cast<std::size_t>(table.cursor)].bookId);
        d.title = std::string("FROM " + letter.from);
        d.kind = std::string("TO " + letter.to);
        if (!letter.dateline.empty()) {
            notesWrap(d.prose, letter.dateline, width, NotesInk::Dim);
        }
        if (!letter.salutation.empty()) {
            notesWrap(d.prose, letter.salutation, width, NotesInk::Parchment);
        }
        for (const std::string& para : letter.body) {
            notesWrap(d.prose, para, width, NotesInk::Parchment);
        }
        if (!letter.closing.empty()) {
            notesWrap(d.prose, letter.closing, width, NotesInk::Parchment);
        }
        if (!letter.signature.empty()) {
            notesWrap(d.prose, letter.signature, width, NotesInk::Parchment, 2);
        }
        return;
    }
    table.columns = {NotesColumn{"CASE", 0, false, false},
                     NotesColumn{"WHERE IT STANDS", 15, false, false}};
    const int free = kNotesUncut;  // notesSettleTable cuts, once the columns are settled
    for (const CasebookShelfRow& r : rows) {
        NotesRow row;
        row.ref = r.bookId;
        row.marked = r.followed;
        row.cells[0] = notesFit(r.title, free);
        row.inks[0] = r.errand ? NotesInk::Prose : NotesInk::Accent;
        row.cells[1] = notesFit(r.state, 15);
        row.inks[1] = filter == kCaseFilterClosed ? NotesInk::Dim : NotesInk::Number;
        table.rows.push_back(std::move(row));
    }
    table.empty = filter == kCaseFilterClosed ? "NOTHING CLOSED YET." : "NO CASE OPEN.";
    table.emptyHint = filter == kCaseFilterClosed ? "A CASE YOU SEE THROUGH ENDS UP HERE."
                                                  : "SOMEBODY IN THE WARD HAS ONE. TALK.";
    view.foot = {NotesVerb{std::string(kGlyphUpDown), "PICK"},
                 NotesVerb{pad ? "X" : "F", "FOLLOW"},
                 NotesVerb{pad ? "Y" : "I", "INDEX"}};
    if (notesLogFocus_) {
        view.foot = {NotesVerb{std::string(kGlyphUpDown), "ENTRY"},
                     NotesVerb{pad ? "X" : "F", "FOLLOW IT"},
                     NotesVerb{pad ? "B" : "ESC", "BACK TO THE CASES"}};
    }
    if (table.rows.empty()) {
        view.foot = {NotesVerb{pad ? "Y" : "I", "INDEX"}};
        d.title = "THE CASEBOOK";
        return;
    }
    const CasebookShelfRow& row = rows[static_cast<std::size_t>(table.cursor)];
    d.title = std::string(row.title);
    if (row.errand) {
        d.kind = "AN ERRAND";
        d.facts.push_back(NotesFact{notesFit(row.whoLabel, width / 2), upper(row.who),
                                    NotesInk::Accent});
        d.facts.push_back(NotesFact{"WHERE", upper(row.where), NotesInk::Prose});
        d.facts.push_back(NotesFact{"PAYS", upper(row.pays), NotesInk::Number});
        notesWrap(d.prose, kErrandFindLine, width, NotesInk::Dim);
        return;
    }
    if (row.book && row.bookId >= 0) {
        // A CASEBOOK: its hook, then every lead in the order it was heard --
        // a dateline, where, and (once stood over) what was found.
        const CaseBookId id = static_cast<CaseBookId>(row.bookId);
        const sim::Casebook& book = bookOf(id);
        const sim::CasebookRaws& raws = rawsOf(id);
        d.kind = std::string(row.state);
        notesWrap(d.prose, raws.hook(), width, NotesInk::Prose);
        d.facts.push_back(
            NotesFact{"DREAD", upper(raws.dreadLabel(book.dread())),
                      NotesInk::Worse});
        std::vector<std::int32_t> heard = book.known();
        std::stable_sort(heard.begin(), heard.end(), [&book](std::int32_t a, std::int32_t b) {
            return book.heardAt(a) < book.heardAt(b);
        });
        const PullTarget followed = pullTarget();
        int picked = std::clamp(notesLogCursor_, 0, std::max(0, static_cast<int>(heard.size()) - 1));
        for (const std::int32_t index : heard) {
            const sim::Lead& lead = raws.leads()[static_cast<std::size_t>(index)];
            const sim::LeadState state = book.state(index);
            d.logRows.push_back(static_cast<std::int32_t>(d.log.size()));
            d.logRefs.push_back(index);
            const bool following = followed.set && followed.book == id && followed.lead == index;
            const std::string stateWord = state == sim::LeadState::Followed ? "READ"
                                          : state == sim::LeadState::Cold   ? "COLD"
                                                                            : "OPEN";
            std::string head = formatCaseDay(book.heardAt(index));
            head += head.empty() ? "" : "  ";
            head += stateWord;
            if (following) {
                head += "  THE COMPASS";
            }
            // LAYOUT PASS (P15+): an entry's head turns over at its words.
            notesWrap(d.log, head, width - 1,
                      state == sim::LeadState::Open   ? NotesInk::Key
                      : state == sim::LeadState::Cold ? NotesInk::Dim
                                                      : NotesInk::Number);
            notesWrap(d.log, lead.brief.empty() ? lead.place : lead.brief, width - 1,
                      state == sim::LeadState::Cold ? NotesInk::Dim : NotesInk::Prose, 2);
            if (state != sim::LeadState::Open) {
                const std::string& found = book.foundText(index);
                if (!found.empty()) {
                    notesWrap(d.log, found, width - 1, NotesInk::Dim, 2);
                }
            }
        }
        if (book.closed() && !raws.close().empty()) {
            d.logRows.push_back(static_cast<std::int32_t>(d.log.size()));
            d.logRefs.push_back(-1);
            d.log.push_back(NotesLine{"CLOSED", NotesInk::Number, 0});
            notesWrap(d.log, raws.close(), width - 1, NotesInk::Prose, 2);
        }
        if (notesLogFocus_ && !d.logRefs.empty()) {
            picked = std::clamp(notesLogCursor_, 0, static_cast<int>(d.logRefs.size()) - 1);
            d.logCursor = picked;
        }
        if (!notesLogFocus_) {
            d.verbs.push_back(NotesVerb{confirm, "OPEN THE LOG"});
            d.verbs.push_back(NotesVerb{pad ? "X" : "F", "FOLLOW THE NEWEST"});
        }
        return;
    }
    // A QUESTLINE: its stages so far, the one you're on last, with what it
    // asks of you.
    const sim::DialogueDirector& talk = tavern_->dialogue();
    for (const sim::Questline& line : talk.quests().lines()) {
        if (upper(line.title) != row.title) {
            continue;
        }
        const bool done = talk.journal().done(line.id);
        const std::int32_t at = done ? static_cast<std::int32_t>(line.stages.size()) - 1
                                     : talk.journal().stage(line.id);
        d.kind = row.state + (line.faction.empty() ? "" : "   " + upper(line.faction));
        for (std::int32_t s = 0; s <= at && s < static_cast<std::int32_t>(line.stages.size());
             ++s) {
            const sim::QuestStage& stage = line.stages[static_cast<std::size_t>(s)];
            const bool current = s == at && !done;
            d.logRows.push_back(static_cast<std::int32_t>(d.log.size()));
            d.logRefs.push_back(-1);
            notesWrap(d.log, "STAGE " + n(s + 1) + "  " + stage.label, width - 1,
                      current ? NotesInk::Key : NotesInk::Number);
            if (!stage.log.empty()) {
                notesWrap(d.log, stage.log, width - 1, current ? NotesInk::Prose : NotesInk::Dim,
                          2);
            }
            if (current && !stage.objective.empty()) {
                notesWrap(d.log, stage.objective, width - 1, NotesInk::Accent, 2);
            }
        }
        if (notesLogFocus_ && !d.logRefs.empty()) {
            d.logCursor = std::clamp(notesLogCursor_, 0, static_cast<int>(d.logRefs.size()) - 1);
        }
        if (!notesLogFocus_) {
            d.verbs.push_back(NotesVerb{confirm, "OPEN THE LOG"});
        }
        break;
    }
}

// ---------------------------------------------------------------------------
// the draw hook
// ---------------------------------------------------------------------------

bool Session::drawNotesPass(Framebuffer& target, HudState& hud, bool furniture,
                            bool warned) const {
    if (!notesUp() || journalIndexOpen()) {
        return false;
    }
    // THE HUD STANDS DOWN, the map pass's own ruling for a full page: the
    // clock, the purse, the compass and the plates would land in the strip
    // and the header. A warning still outranks the page -- onto its note row.
    hud.timeOfDaySeconds = -1;
    hud.coin = -1;
    hud.showCompass = false;
    hud.placePlateFade = 0.0F;
    hud.casePlateFade = 0.0F;
    hud.showHealth = false;
    hud.showAlert = false;
    hud.voiceFade = 0.0F;
    // Nothing is under the reticle while a page is up: no prompt, no rows.
    hud.aimVerb = {};
    hud.aimChargeFrac = 0.0F;
    hud.spellLabel = {};
    hud.stealthLabel = {};
    hud.blockLabel = {};
    hud.chargeLabel = {};
    hud.handsLabel = {};
    hud.turnLabel = {};
    hud.lockLabel = {};
    hud.quickBarFade = 0.0F;
    hud.wheelHintFade = 0.0F;
    hud.skillToastFade = 0.0F;
    // LAYOUT PASS (P15+, the round-4 player's SB2): the bottom band's
    // world rows -- the case, the rival, the guild, the objective -- are
    // the street's. A page owns the frame; they wait under it.
    hud.caseFade = 0.0F;
    hud.rivalFade = 0.0F;
    hud.guildFade = 0.0F;
    hud.objectiveFade = 0.0F;
    if (notesTab() == NotesTab::Map) {
        DistrictMapState plan = districtMapState();
        plan.commitPulse = commitPulse_.value();
        plan.tutor = mapTutor_.value();
        if (warned) {
            plan.alert = tavern_->lastWarning();
        }
        if (furniture) {
            // THE MAP TAB IS LANE M'S MAP SCREEN -- the ward page, the LOCAL
            // page and the passage confirm, through the one drawMapScreen call
            // and its own layer cache, exactly what the map key opens. The
            // notes keep the finished page (map + their tab strip, on opaque
            // ground) as a picture of their own, redrawn only when something
            // on it moves.
            ++notesDrawFrames_;
            MapScreenState screen;
            screen.view = mapView();
            if (screen.view == MapScreenView::Ward) {
                screen.ward = std::move(plan);
            } else {
                screen.local = localMapState();
                screen.local.tutor = mapTutor_.value();
                if (warned) {
                    screen.local.alert = tavern_->lastWarning();
                }
            }
            screen.confirm = passageConfirmState();
            const int w = target.width();
            const int h = target.height();
            const bool ward = screen.view == MapScreenView::Ward;
            const float open = ward ? screen.ward.openAmount : screen.local.openAmount;
            const float pulse = ward ? screen.ward.commitPulse : 0.0F;
            const float tutor = ward ? screen.ward.tutor : screen.local.tutor;
            const bool still = pulse <= 0.0F && tutor <= 0.0F && open >= 1.0F &&
                               districtMapAnim_.value() >= 1.0F;
            std::uint64_t key = 0x4D41500000000000ULL;  // its own run of keys
            const auto mix = [&key](std::uint64_t v) {
                key = (key ^ v) * 1099511628211ULL;
            };
            mix(static_cast<std::uint64_t>(screen.view));
            mix(ward ? districtMapBaseSignature(screen.ward, w, h)
                     : localMapBaseSignature(screen.local, w, h));
            mix(mapScreenCompositeSignature(screen, w, h));
            mix(static_cast<std::uint64_t>(promptDevice_));
            if (notesPage_.width() != w || notesPage_.height() != h) {
                notesPage_ = Framebuffer(w, h);
                notesPageKey_ = key + 1;
            }
            if (!still || key != notesPageKey_) {
                // Opaque ground under it, so the world can stand down too.
                notesPage_.clear(panelInk().ground);
                drawMapScreen(notesPage_, screen, &mapScreenCache_);
                PanelRect bounds;
                PanelMetric metric;
                if (ward) {
                    const MapPageLayout map = mapPageLayout(w, h, screen.ward);
                    bounds = map.bounds;
                    metric = map.metric;
                } else {
                    const LocalMapLayout map = localMapLayout(w, h, screen.local);
                    bounds = map.bounds;
                    metric = map.metric;
                }
                const bool pad = promptDevice_ == InputDevice::Pad;
                drawNotesStrip(notesPage_, bounds, metric, NotesTab::Map, pad ? "LB" : "Q",
                               pad ? "RB" : "E", "THE WARD WAITS",
                               std::max(0.0F, districtMapAnim_.value()));
                notesPageKey_ = still ? key : key + 1;
            }
            std::copy(notesPage_.pixels().begin(), notesPage_.pixels().end(),
                      target.pixels().begin());
            drawHud(target, hud);
            composeDeathCeremony(target);
            composeRopeCeremony(target);
            composeTakenPlate(target);
        }
        panelTailTiles_ = false;
        panelTailCourt_ = false;
        return true;
    }
    if (furniture) {
        // The bouncer's line outranks the page's own answer while it stands.
        // No HUD at all: the page is the whole screen, and the reticle, the
        // cast row and the stealth row would print through the strip.
        ++notesDrawFrames_;
        const NotesView& view = notesView(target.width(), target.height());
        const std::string_view warning =
            warned ? std::string_view(tavern_->lastWarning()) : std::string_view();
        std::uint64_t key = notesBuildSerial_ * 0x9E3779B97F4A7C15ULL;
        for (const char c : warning) {
            key = (key ^ static_cast<unsigned char>(c)) * 1099511628211ULL;
        }
        if (notesPage_.width() != target.width() || notesPage_.height() != target.height()) {
            notesPage_ = Framebuffer(target.width(), target.height());  // a resize only
            notesPageKey_ = key + 1;
        }
        if (key != notesPageKey_) {
            // Opaque ground edge to edge -- the world isn't drawn under it.
            notesPage_.clear(panelInk().ground);
            drawNotesPage(notesPage_, view, warning);
            notesPageKey_ = key;
        }
        std::copy(notesPage_.pixels().begin(), notesPage_.pixels().end(),
                  target.pixels().begin());
        composeDeathCeremony(target);
        composeRopeCeremony(target);
        composeTakenPlate(target);
    }
    panelTailTiles_ = false;
    panelTailCourt_ = false;
    return true;
}

}  // namespace granadad::render
