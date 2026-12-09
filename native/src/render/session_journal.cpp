// PHASE 13 (OBLIVION-PLAN section 8.6): the journal index page.
//
// A page over the casebook page, drawn on the conversation surface. Every
// list, filter and entry here is read off sim::buildJournalIndex, which is a
// pure function of the dialogue director's own LearnedTopics and JournalLog,
// the topic catalog and the Bloodletter casebook. Nothing in this file writes
// the simulation except journalTalkBack's in-reach half, which turns the
// body toward the speaker and presses the same interact() the E key does.
#include "session_internal.hpp"

#include "granadad/audio/audio_engine.hpp"

namespace granadad::render {

using namespace session_internal;

namespace {

constexpr std::size_t kJournalSearchMax = 24;

/// Eight-way facing toward a tile offset, integers only (north is -Y). Close
/// enough for "in front of" at two tiles, and nothing here can round two
/// ways on two toolchains.
[[nodiscard]] sim::Angle octantToward(std::int32_t dx, std::int32_t dy, sim::Angle fallback) noexcept {
    if (dx == 0 && dy == 0) {
        return fallback;
    }
    const std::int64_t ax = dx < 0 ? -static_cast<std::int64_t>(dx) : dx;
    const std::int64_t ay = dy < 0 ? -static_cast<std::int64_t>(dy) : dy;
    constexpr sim::Angle kEighth = sim::kTurnFull / 8;
    int octant = 0;  // 0 = north, clockwise
    if (2 * ax < ay) {
        octant = dy < 0 ? 0 : 4;
    } else if (2 * ay < ax) {
        octant = dx > 0 ? 2 : 6;
    } else if (dx > 0) {
        octant = dy < 0 ? 1 : 3;
    } else {
        octant = dy < 0 ? 7 : 5;
    }
    return static_cast<sim::Angle>(octant * kEighth);
}

/// Where a tile is on the ward map: the place it stands in, else the street
/// it stands on or beside. -1 off the map.
[[nodiscard]] int journalPlaceAt(std::int32_t x, std::int32_t y) {
    const int place = mapPlaceUnder(x, y);
    return place >= 0 ? place : mapWayUnder(x, y, 4);
}

/// What somebody said, as one line of the entry's pane: who, then the line,
/// with the keyword spans moved along by the prefix.
[[nodiscard]] DialogueHistoryEntry saidLine(const sim::JournalSaid& said, bool namePerson) {
    DialogueHistoryEntry entry;
    std::string prefix;
    if (namePerson) {
        prefix = upperAscii(said.speakerName);
        prefix += said.deflected ? " TURNED YOU DOWN: " : ": ";
    } else {
        prefix = said.topicTitle;
        prefix += said.deflected ? ", TURNED DOWN: " : ": ";
    }
    entry.text = prefix + said.parsed.plainText;
    if (!said.deflected) {
        for (const sim::KeywordSpan& span : said.parsed.spans) {
            entry.keywords.push_back(
                DialogueKeywordSpan{span.start + prefix.size(), span.length, span.topicId});
        }
    }
    return entry;
}

[[nodiscard]] std::string learnedLine(const sim::JournalEntry& entry) {
    if (entry.learnedTurn < 0) {
        return {};
    }
    std::string from;
    switch (entry.source) {
        case sim::LearnedSource::Letter:
            from = "A LETTER";
            break;
        case sim::LearnedSource::Notes:
            from = "YOUR NOTES";
            break;
        case sim::LearnedSource::Reply:
        default:
            from = entry.learnedFrom.empty() ? std::string("SOMEBODY")
                                             : upperAscii(entry.learnedFrom);
            break;
    }
    return "HEARD FROM " + from + ", " + formatCaseDay(entry.learnedTurn) + ".";
}

}  // namespace

// ---------------------------------------------------------------------------
// state
// ---------------------------------------------------------------------------

void Session::resetJournalPage() noexcept {
    journalOpen_ = false;
    journalEntryOpen_ = false;
    journalTyping_ = false;
    journalFilter_ = sim::JournalFilter::All;
    journalSearch_.clear();
    journalCursor_ = 0;
    journalPage_ = 0;
    journalEntryKind_ = sim::JournalEntryKind::Topic;
    journalEntryKey_.clear();
    journalRowCursor_ = 0;
    journalRowPage_ = 0;
    journalTrail_.clear();
}

sim::JournalIndex Session::journalIndex() const {
    const sim::DialogueDirector& talk = tavern_->dialogue();
    return sim::buildJournalIndex(talk.learnedTopics(), talk.journalLog(), talk.topicCatalog(),
                                  casebook_.raws(), &casebook_);
}

void Session::openJournalIndex() {
    if (!casebookPageOpen()) {
        if (casebookOpen_) {
            menuFocus_ = kMenuFocusJournal;
        } else {
            toggleCasebook();
        }
    }
    if (!casebookPageOpen()) {
        return;  // custody, a conversation, a wire in a lock: the book refused
    }
    resetJournalPage();
    journalOpen_ = true;
    if (audio_ != nullptr) {
        audio_->playOneShot(audio::SoundId::UiConfirm);
    }
}

void Session::closeJournalIndex() { resetJournalPage(); }

void Session::cycleJournalFilter(int delta) {
    if (!journalIndexOpen() || journalEntryOpen_ || delta == 0) {
        return;
    }
    const int next = ((static_cast<int>(journalFilter_) + delta) % sim::kJournalFilterCount +
                      sim::kJournalFilterCount) %
                     sim::kJournalFilterCount;
    journalFilter_ = static_cast<sim::JournalFilter>(next);
    journalCursor_ = 0;
    journalPage_ = 0;
    if (audio_ != nullptr) {
        audio_->playOneShot(audio::SoundId::UiTick);
    }
}

void Session::beginJournalSearch() {
    if (!journalIndexOpen()) {
        return;
    }
    journalEntryOpen_ = false;
    journalTrail_.clear();
    journalTyping_ = true;
    journalCursor_ = 0;
    journalPage_ = 0;
}

void Session::typeJournalSearch(char c) {
    if (!journalIndexOpen() || !journalTyping_ || journalSearch_.size() >= kJournalSearchMax) {
        return;
    }
    const bool letter = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
    const bool digit = c >= '0' && c <= '9';
    if (!letter && !digit && c != ' ' && c != '-' && c != '\'') {
        return;
    }
    if (c == ' ' && journalSearch_.empty()) {
        return;  // a leading space narrows nothing
    }
    journalSearch_.push_back(c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c);
    journalCursor_ = 0;
    journalPage_ = 0;
}

void Session::eraseJournalSearch() {
    if (!journalIndexOpen() || !journalTyping_ || journalSearch_.empty()) {
        return;
    }
    journalSearch_.pop_back();
    journalCursor_ = 0;
    journalPage_ = 0;
}

void Session::endJournalSearch(bool keep) {
    journalTyping_ = false;
    if (!keep) {
        journalSearch_.clear();
    }
    settleJournalCursor();
}

std::vector<int> Session::journalVisible() const {
    return journalIndex().visible(journalFilter_, journalSearch_);
}

void Session::settleJournalCursor() {
    const int count = static_cast<int>(journalVisible().size());
    journalCursor_ = count <= 0 ? 0 : std::clamp(journalCursor_, 0, count - 1);
    journalPage_ = topicPageOf(journalCursor_);
}

void Session::moveJournalCursor(int delta) {
    if (!journalIndexOpen() || delta == 0) {
        return;
    }
    if (journalEntryOpen_) {
        wrapCursorAndPage(journalRowCursor_, journalRowPage_, delta,
                          static_cast<int>(journalEntryRows().size()));
    } else {
        wrapCursorAndPage(journalCursor_, journalPage_, delta,
                          static_cast<int>(journalVisible().size()));
    }
    if (audio_ != nullptr) {
        audio_->playOneShot(audio::SoundId::UiTick);
    }
}

void Session::pageJournal(int delta) {
    if (!journalIndexOpen() || delta == 0) {
        return;
    }
    int& cursor = journalEntryOpen_ ? journalRowCursor_ : journalCursor_;
    int& page = journalEntryOpen_ ? journalRowPage_ : journalPage_;
    const std::size_t total =
        journalEntryOpen_ ? journalEntryRows().size() : journalVisible().size();
    const int pages = topicPageCount(total);
    if (pages <= 1) {
        return;
    }
    page = ((page + delta) % pages + pages) % pages;
    cursor = std::min(static_cast<int>(total) - 1, page * kTopicPageSize);
    if (audio_ != nullptr) {
        audio_->playOneShot(audio::SoundId::UiTick);
    }
}

void Session::chooseVisibleJournalRow(int slot) {
    if (!journalIndexOpen() || slot < 0 || slot >= kTopicPageSize) {
        return;
    }
    int& cursor = journalEntryOpen_ ? journalRowCursor_ : journalCursor_;
    const int page = journalEntryOpen_ ? journalRowPage_ : journalPage_;
    const int total = static_cast<int>(journalEntryOpen_ ? journalEntryRows().size()
                                                          : journalVisible().size());
    const int pick = page * kTopicPageSize + slot;
    if (pick >= total) {
        return;
    }
    cursor = pick;
    commitJournalRow();
}

bool Session::openJournalEntry(sim::JournalEntryKind kind, std::string_view key) {
    if (!journalIndexOpen()) {
        return false;
    }
    const sim::JournalIndex index = journalIndex();
    if (index.find(kind, key) == nullptr) {
        return false;
    }
    if (journalEntryOpen_) {
        journalTrail_.emplace_back(journalEntryKind_, journalEntryKey_);
    }
    journalEntryOpen_ = true;
    journalTyping_ = false;
    journalEntryKind_ = kind;
    journalEntryKey_ = std::string(key);
    journalRowCursor_ = 0;
    journalRowPage_ = 0;
    if (audio_ != nullptr) {
        audio_->playOneShot(audio::SoundId::UiConfirm);
    }
    return true;
}

std::vector<JournalEntryRow> Session::journalEntryRows() const {
    std::vector<JournalEntryRow> rows;
    if (!journalEntryOpen_) {
        return rows;
    }
    const sim::JournalIndex index = journalIndex();
    const sim::JournalEntry* entry = index.find(journalEntryKind_, journalEntryKey_);
    if (entry == nullptr) {
        return rows;
    }
    if (entry->kind == sim::JournalEntryKind::Lead) {
        rows.push_back(JournalEntryRow{JournalRowKind::Casebook, sim::JournalEntryKind::Lead,
                                       entry->key, "OPEN IT IN THE CASEBOOK", false});
    } else if (entry->talkActorId >= 0 && !entry->talkName.empty()) {
        const std::string name = upperAscii(entry->talkName);
        if (journalSpeakerInReach(entry->talkActorId)) {
            rows.push_back(JournalEntryRow{JournalRowKind::Talk, entry->kind, entry->key,
                                           "TALK TO " + name, false});
        } else {
            const int place =
                entry->talkSiteX >= 0 ? journalPlaceAt(entry->talkSiteX, entry->talkSiteY) : -1;
            if (place >= 0) {
                const MapPlace& where = mapPlaces()[static_cast<std::size_t>(place)];
                rows.push_back(JournalEntryRow{JournalRowKind::Map, entry->kind, entry->key,
                                               name + " WAS AT " + upperAscii(where.name),
                                               false});
            }
        }
    }
    const auto addLink = [&rows, &index](const sim::JournalLink& link) {
        for (const JournalEntryRow& row : rows) {
            if (row.kind == JournalRowKind::Link && row.target == link.kind && row.key == link.key) {
                return;
            }
        }
        const sim::JournalEntry* target = index.find(link.kind, link.key);
        std::string label = link.title;
        if (link.refused) {
            label += " (TURNED DOWN)";
        }
        rows.push_back(JournalEntryRow{JournalRowKind::Link, link.kind, link.key, label,
                                       target != nullptr && target->isNew});
    };
    for (const sim::JournalLink& link : entry->links) {
        addLink(link);
    }
    for (const sim::JournalLink& link : entry->backlinks) {
        addLink(link);
    }
    return rows;
}

void Session::commitJournalRow() {
    if (!journalIndexOpen()) {
        return;
    }
    if (!journalEntryOpen_) {
        const sim::JournalIndex index = journalIndex();
        const std::vector<int> shown = index.visible(journalFilter_, journalSearch_);
        if (journalCursor_ < 0 || static_cast<std::size_t>(journalCursor_) >= shown.size()) {
            return;
        }
        journalTyping_ = false;
        const sim::JournalEntry& entry =
            index.entries()[static_cast<std::size_t>(shown[static_cast<std::size_t>(journalCursor_)])];
        (void)openJournalEntry(entry.kind, entry.key);
        return;
    }
    const std::vector<JournalEntryRow> rows = journalEntryRows();
    if (journalRowCursor_ < 0 || static_cast<std::size_t>(journalRowCursor_) >= rows.size()) {
        return;
    }
    const JournalEntryRow row = rows[static_cast<std::size_t>(journalRowCursor_)];
    switch (row.kind) {
        case JournalRowKind::Link:
            (void)openJournalEntry(row.target, row.key);
            return;
        case JournalRowKind::Casebook:
            // Back onto the book, the lead under its cursor. The book itself
            // is untouched: this is its own selection verb.
            resetJournalPage();
            casebookTab_ = CasebookTab::Leads;
            (void)selectCasebookLead(row.key);
            return;
        case JournalRowKind::Talk:
        case JournalRowKind::Map: {
            const sim::JournalIndex index = journalIndex();
            const sim::JournalEntry* entry = index.find(journalEntryKind_, journalEntryKey_);
            if (entry != nullptr) {
                (void)journalTalkBack(entry->talkActorId, entry->talkSiteX, entry->talkSiteY);
            }
            return;
        }
    }
}

void Session::journalBack() {
    if (!journalIndexOpen()) {
        return;
    }
    if (journalTyping_) {
        endJournalSearch(false);
        return;
    }
    if (journalEntryOpen_) {
        if (!journalTrail_.empty()) {
            journalEntryKind_ = journalTrail_.back().first;
            journalEntryKey_ = journalTrail_.back().second;
            journalTrail_.pop_back();
            journalRowCursor_ = 0;
            journalRowPage_ = 0;
        } else {
            journalEntryOpen_ = false;
            settleJournalCursor();
        }
        return;
    }
    closeJournalIndex();
}

// ---------------------------------------------------------------------------
// the link back
// ---------------------------------------------------------------------------

bool Session::journalSpeakerInReach(std::int32_t actorId) const {
    if (actorId < 0) {
        return false;
    }
    if (actorId >= sim::kWardSpeakerIdBase) {
        if (people_ == nullptr) {
            return false;
        }
        const sim::WardActor* who = people_->byId(actorId - sim::kWardSpeakerIdBase);
        if (who == nullptr || who->band != body_->band()) {
            return false;
        }
        const std::int32_t dx = who->x - body_->tileX();
        const std::int32_t dy = who->y - body_->tileY();
        return std::max(dx < 0 ? -dx : dx, dy < 0 ? -dy : dy) <= kWardTalkReachTiles;
    }
    // THE GULL'S OWN RULE: talkTo() opens on whoever is nearest in reach, so
    // they are "in reach" exactly when they are that body.
    const sim::Actor* near = tavern_->nearestTo(body_->x(), body_->y(), sim::kReachQ8);
    return near != nullptr && near->id() == actorId;
}

bool Session::journalTalkBack(std::int32_t actorId, std::int32_t siteX, std::int32_t siteY) {
    if (journalSpeakerInReach(actorId)) {
        std::int32_t dx = 0;
        std::int32_t dy = 0;
        if (actorId >= sim::kWardSpeakerIdBase) {
            const sim::WardActor* who = people_->byId(actorId - sim::kWardSpeakerIdBase);
            if (who != nullptr) {
                dx = sim::q8_tile_centre(who->x) - body_->x();
                dy = sim::q8_tile_centre(who->y) - body_->y();
            }
        } else if (const sim::Actor* who = tavern_->actorById(actorId); who != nullptr) {
            dx = who->x() - body_->x();
            dy = who->y() - body_->y();
        }
        body_->setYaw(octantToward(dx, dy, body_->yaw()));
        resetJournalPage();
        // THE REAL PATH: the same press E makes, pages put down and all.
        interact();
        return talking() && tavern_->dialogue().speaker().actorId == actorId;
    }
    const int place = siteX >= 0 ? journalPlaceAt(siteX, siteY) : -1;
    if (place < 0) {
        return false;
    }
    resetJournalPage();
    return showPlaceOnMap(place);
}

// ---------------------------------------------------------------------------
// the page
// ---------------------------------------------------------------------------

DialogueViewState Session::journalIndexView() const {
    DialogueViewState view;
    const InputDevice dev = promptDevice_;
    const bool pad = dev == InputDevice::Pad;
    view.open = true;
    view.openAmount = std::max(panelAnim_.value(), 0.0F);
    view.phase = static_cast<float>(body_->stepCount()) / 60.0F;
    view.confirmKey = std::string(promptConfirmKey(dev));
    view.backKey = std::string(promptBackKey(dev));
    view.showDigits = !pad;
    const std::string confirm(promptConfirmKey(dev));
    const std::string back(promptBackKey(dev));
    const sim::JournalIndex index = journalIndex();

    if (!journalEntryOpen_) {
        const std::vector<int> shown = index.visible(journalFilter_, journalSearch_);
        view.speaker = "THE INDEX";
        view.epithet = std::to_string(shown.size()) + " OF " + std::to_string(index.size());
        // THE FILTER TABS, the tab grammar on the conversation's own ink:
        // every tab in the accent, the live one in the inverted fill.
        DialogueHistoryEntry tabs;
        for (int f = 0; f < sim::kJournalFilterCount; ++f) {
            const std::string name(sim::journalFilterName(static_cast<sim::JournalFilter>(f)));
            if (!tabs.text.empty()) {
                tabs.text += "  ";
            }
            tabs.keywords.push_back(DialogueKeywordSpan{tabs.text.size(), name.size(), name});
            tabs.text += name;
        }
        if (journalTyping_ || !journalSearch_.empty()) {
            tabs.text += "   / " + journalSearch_ + (journalTyping_ ? "_" : "");
        }
        if (shown.empty()) {
            DialogueHistoryEntry none;
            none.text = index.empty()          ? "NOTHING YET. ASK PEOPLE ABOUT THINGS."
                        : journalSearch_.empty() ? "NOTHING UNDER THIS TAB YET."
                                                 : "NOTHING MATCHES " + journalSearch_ + ".";
            view.replyHistory.push_back(std::move(none));
        }
        view.replyHistory.push_back(std::move(tabs));
        view.keywordCursor = static_cast<int>(journalFilter_);
        for (const int at : shown) {
            const sim::JournalEntry& entry = index.entries()[static_cast<std::size_t>(at)];
            std::string label = entry.title;
            if (journalFilter_ == sim::JournalFilter::All) {
                label += " (" + std::string(sim::journalKindName(entry.kind)) + ")";
            }
            view.topics.push_back(std::move(label));
            view.topicIsNew.push_back(entry.isNew);
        }
        view.cursor = journalCursor_;
        view.page = journalPage_;
        if (journalTyping_) {
            view.caseRef = "TYPE TO NARROW  " + confirm + " KEEP  " + back + " CLEAR";
        } else if (pad) {
            view.caseRef = std::string(promptTabKeys(dev)) + " FILTER  " +
                           std::string(promptPageKeys(dev)) + " PAGE  " + confirm + " OPEN  " +
                           back + " BACK";
        } else {
            view.caseRef = std::string(promptTabKeys(dev)) + " FILTER  / SEARCH  " + confirm +
                           " OPEN  " + back + " BACK";
        }
        return view;
    }

    const sim::JournalEntry* entry = index.find(journalEntryKind_, journalEntryKey_);
    if (entry == nullptr) {
        view.speaker = "THE INDEX";
        view.line = "THAT PAGE IS GONE.";
        view.caseRef = back + " BACK";
        return view;
    }
    view.speaker = entry->title;
    view.epithet = std::string(sim::journalKindName(entry->kind));
    if (entry->kind == sim::JournalEntryKind::Lead) {
        view.replyHistory.push_back(DialogueHistoryEntry{entry->leadText, {}});
    } else {
        const std::string heard = learnedLine(*entry);
        if (!heard.empty()) {
            view.replyHistory.push_back(DialogueHistoryEntry{heard, {}});
        }
        const bool personPage = entry->kind == sim::JournalEntryKind::Person;
        for (const sim::JournalSaid& said : entry->said) {
            // A person's page shows what THEY said, under the topic's name; a
            // topic's page shows who said what about it.
            const bool theirOwn = sim::journalFold(said.speakerName) == entry->title;
            view.replyHistory.push_back(saidLine(said, !(personPage && theirOwn)));
        }
        if (!entry->refused.empty()) {
            std::string no = "WOULD NOT TALK ABOUT ";
            for (std::size_t i = 0; i < entry->refused.size(); ++i) {
                if (i > 0) {
                    no += i + 1 == entry->refused.size() ? " OR " : ", ";
                }
                no += entry->refused[i];
            }
            view.replyHistory.push_back(DialogueHistoryEntry{no + ".", {}});
        }
        if (view.replyHistory.empty()) {
            view.replyHistory.push_back(DialogueHistoryEntry{"NOBODY HAS SAID A WORD ON IT YET.", {}});
        }
    }
    view.keywordCursor = -1;
    const std::vector<JournalEntryRow> rows = journalEntryRows();
    for (const JournalEntryRow& row : rows) {
        view.topics.push_back(row.label);
        view.topicIsNew.push_back(row.isNew);
    }
    view.cursor = journalRowCursor_;
    view.page = journalRowPage_;
    view.caseRef = confirm + " FOLLOW  " + back + " BACK";
    return view;
}

bool Session::showPlaceOnMap(int place) {
    if (place < 0 || static_cast<std::size_t>(place) >= mapPlaces().size()) {
        return false;
    }
    // showLeadOnMap's own handoff: every page down, the ward map up on its
    // Overview with the cursor on the place.
    casebookOpen_ = false;
    keysOpen_ = false;
    grimoireOpen_ = false;
    waitOpen_ = false;
    optionsOpen_ = false;
    pauseOpen_ = false;
    quitArmed_ = false;
    awaitingKey_ = false;
    menuFocus_ = kMenuFocusJournal;
    districtMapOpen_ = true;
    districtMapSelected_ = place;
    districtMapTab_ = MapTab::Overview;
    districtMapDetailFirst_ = 0;
    firstRun_ = false;
    syncPanelAnim();
    return true;
}

// ---------------------------------------------------------------------------
// the keys
// ---------------------------------------------------------------------------

bool Session::routeJournalKey(Key key) {
    if (key == Key::None) {
        return false;
    }
    const Action action = controls_.actionFor(key);
    if (!journalIndexOpen()) {
        // THE DOORS IN, from the casebook page only: I (a raw page key, the
        // F and T precedent -- a binding on I outranks it), the pad's Y, and
        // `/` straight into a search.
        if (!casebookPageOpen()) {
            return false;
        }
        if ((key == Key::I && action == Action::Count) || key == Key::PadNorth) {
            openJournalIndex();
            return journalIndexOpen();
        }
        if (key == Key::Slash) {
            openJournalIndex();
            beginJournalSearch();
            return journalIndexOpen();
        }
        return false;
    }

    if (journalTyping_) {
        // THE SEARCH LINE OWNS THE KEYBOARD: letters are letters here, not
        // WASD. The arrows still walk the list it narrows.
        if (key >= Key::A && key <= Key::Z) {
            typeJournalSearch(static_cast<char>('A' + (static_cast<int>(key) -
                                                         static_cast<int>(Key::A))));
            return true;
        }
        if (key >= Key::Num0 && key <= Key::Num9) {
            typeJournalSearch(static_cast<char>('0' + (static_cast<int>(key) -
                                                         static_cast<int>(Key::Num0))));
            return true;
        }
        if (key == Key::Space) {
            typeJournalSearch(' ');
            return true;
        }
        if (key == Key::Minus) {
            typeJournalSearch('-');
            return true;
        }
        if (key == Key::Apostrophe) {
            typeJournalSearch('\'');
            return true;
        }
        if (key == Key::Backspace) {
            eraseJournalSearch();
            return true;
        }
        if (key == Key::Enter || key == Key::PadSouth) {
            endJournalSearch(true);
            return true;
        }
        if (key == Key::Escape) {
            endJournalSearch(false);
            return true;
        }
        if (key == Key::Up || key == Key::PadUp) {
            moveJournalCursor(-1);
            return true;
        }
        if (key == Key::Down || key == Key::PadDown) {
            moveJournalCursor(1);
            return true;
        }
        // Everything else waits: a stray key must not reach the world.
        return keyIsPad(key) ? false : true;
    }

    if (key == Key::Escape) {
        journalBack();
        return true;
    }
    if (key == Key::Slash) {
        beginJournalSearch();
        return true;
    }
    const int tab = tabStep(key);
    const int page = pageStep(key);
    const bool leftward = key == Key::Left || key == Key::PadLeft || action == Action::StrafeLeft;
    const bool rightward =
        key == Key::Right || key == Key::PadRight || action == Action::StrafeRight;
    if (!journalEntryOpen_ && (tab != 0 || leftward || rightward)) {
        cycleJournalFilter(tab != 0 ? tab : (rightward ? 1 : -1));
        return true;
    }
    if (page != 0 || key == Key::PageUp || key == Key::PageDown) {
        pageJournal(page != 0 ? page : (key == Key::PageDown ? 1 : -1));
        return true;
    }
    const bool up = key == Key::Up || key == Key::PadUp || key == Key::WheelUp ||
                    action == Action::Forward;
    const bool downward = key == Key::Down || key == Key::PadDown || key == Key::WheelDown ||
                          action == Action::Back;
    if (up) {
        moveJournalCursor(-1);
        return true;
    }
    if (downward) {
        moveJournalCursor(1);
        return true;
    }
    const int slot = static_cast<int>(action) - static_cast<int>(Action::QuickSlot1);
    if (slot >= 0 && slot < kTopicPageSize) {
        chooseVisibleJournalRow(slot);
        return true;
    }
    if (action == Action::QuickSlot0) {
        pageJournal(1);
        return true;
    }
    if (key == Key::Enter || action == Action::Interact) {
        commitJournalRow();
        return true;
    }
    if (tab != 0 || leftward || rightward) {
        return true;  // an entry has no tabs; the press is the page's, inert
    }
    return false;
}

}  // namespace granadad::render
