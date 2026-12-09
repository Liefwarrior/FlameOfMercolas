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

/// A dated line of the entry's pane, with the keyword spans moved along by
/// the prefix so they still light up in the accent.
[[nodiscard]] DialogueHistoryEntry datedLine(const std::string& prefix,
                                             const sim::JournalSaid& said) {
    DialogueHistoryEntry entry;
    entry.text = prefix + said.parsed.plainText;
    if (!said.deflected) {
        for (const sim::KeywordSpan& span : said.parsed.spans) {
            entry.keywords.push_back(
                DialogueKeywordSpan{span.start + prefix.size(), span.length, span.topicId});
        }
    }
    return entry;
}

/// "DAY 2 20:00 -- MASTER VENN TOLD YOU: ..." / "... TURNED YOU DOWN: ...":
/// one ask on a topic's page.
[[nodiscard]] DialogueHistoryEntry askLine(const sim::JournalSaid& said) {
    const std::string prefix = formatCaseDay(said.turn) + " -- " + upperAscii(said.speakerName) +
                               (said.deflected ? " TURNED YOU DOWN: " : " TOLD YOU: ");
    return datedLine(prefix, said);
}

/// "TOLD YOU -- DAY 2 20:00 -- ON THE BLOODLETTER: ..." on a person's page,
/// grouped told first, turned down after.
[[nodiscard]] DialogueHistoryEntry personLine(const sim::JournalSaid& said) {
    const std::string prefix = std::string(said.deflected ? "TURNED YOU DOWN" : "TOLD YOU") +
                               " -- " + formatCaseDay(said.turn) + " -- ON " + said.topicTitle +
                               ": ";
    return datedLine(prefix, said);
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

/// Where the entry's speaker was last met, worded, or empty.
[[nodiscard]] std::string lastMetPlace(const sim::JournalEntry& entry) {
    if (entry.talkSiteX < 0) {
        return {};
    }
    const int place = journalPlaceAt(entry.talkSiteX, entry.talkSiteY);
    if (place < 0) {
        return {};
    }
    return upperAscii(mapPlaces()[static_cast<std::size_t>(place)].name);
}

/// A person entry's said lines are theirs; a person TOPIC also collects what
/// other people said about them, which reads as a topic's line.
[[nodiscard]] bool saidByThem(const sim::JournalEntry& entry, const sim::JournalSaid& said) {
    return entry.kind == sim::JournalEntryKind::Person && entry.personActorId >= 0 &&
           said.actorId == entry.personActorId;
}

/// The whole entry, line by line: what the detail pane holds.
[[nodiscard]] std::vector<DialogueHistoryEntry> detailFor(const sim::JournalEntry& entry) {
    std::vector<DialogueHistoryEntry> out;
    if (entry.kind == sim::JournalEntryKind::Lead) {
        out.push_back(DialogueHistoryEntry{entry.leadText, {}});
        return out;
    }
    const std::string heard = learnedLine(entry);
    if (!heard.empty()) {
        out.push_back(DialogueHistoryEntry{heard, {}});
    }
    if (entry.kind == sim::JournalEntryKind::Person) {
        const std::string met = lastMetPlace(entry);
        if (!met.empty()) {
            out.push_back(DialogueHistoryEntry{"LAST MET: " + met + ".", {}});
        }
        for (const bool refusals : {false, true}) {
            for (const sim::JournalSaid& said : entry.said) {
                if (saidByThem(entry, said) && said.deflected == refusals) {
                    out.push_back(personLine(said));
                }
            }
        }
    }
    for (const sim::JournalSaid& said : entry.said) {
        if (!saidByThem(entry, said)) {
            out.push_back(askLine(said));
        }
    }
    if (out.empty()) {
        out.push_back(DialogueHistoryEntry{"NOBODY HAS SAID A WORD ON IT YET.", {}});
    }
    return out;
}

/// The index's upper pane for the row under the cursor: what it is, who
/// told you and when, and the gist.
[[nodiscard]] std::vector<DialogueHistoryEntry> previewFor(const sim::JournalEntry& entry) {
    std::vector<DialogueHistoryEntry> out;
    if (entry.kind == sim::JournalEntryKind::Lead) {
        out.push_back(DialogueHistoryEntry{entry.leadText, {}});
        return out;
    }
    if (entry.kind == sim::JournalEntryKind::Person) {
        std::string told;
        for (const sim::JournalSaid& said : entry.said) {
            if (saidByThem(entry, said) && !said.deflected &&
                told.find(said.topicTitle) == std::string::npos) {
                told += (told.empty() ? "" : ", ") + said.topicTitle;
            }
        }
        std::string line = told.empty() ? std::string("HAS NOT TOLD YOU ANYTHING YET.")
                                        : "TOLD YOU ABOUT " + told + ".";
        if (!entry.refused.empty()) {
            line += " TURNED YOU DOWN ON ";
            for (std::size_t i = 0; i < entry.refused.size(); ++i) {
                line += (i == 0 ? "" : ", ") + entry.refused[i];
            }
            line += ".";
        }
        out.push_back(DialogueHistoryEntry{line, {}});
        const std::string met = lastMetPlace(entry);
        if (!met.empty()) {
            out.push_back(DialogueHistoryEntry{"LAST MET: " + met + ".", {}});
        }
        return out;
    }
    const std::string heard = learnedLine(entry);
    // THE GIST: the latest real answer, said by whom.
    const sim::JournalSaid* gist = nullptr;
    int refusals = 0;
    for (const sim::JournalSaid& said : entry.said) {
        if (said.deflected) {
            ++refusals;
        } else {
            gist = &said;
        }
    }
    std::string first = heard;
    if (refusals > 0) {
        first += (first.empty() ? "" : " ") + std::string("TURNED DOWN ") +
                 std::to_string(refusals) + (refusals == 1 ? " TIME." : " TIMES.");
    }
    if (!first.empty()) {
        out.push_back(DialogueHistoryEntry{first, {}});
    }
    if (gist != nullptr) {
        out.push_back(datedLine(upperAscii(gist->speakerName) + ": ", *gist));
    } else {
        out.push_back(DialogueHistoryEntry{"NOBODY HAS TOLD YOU MORE YET.", {}});
    }
    return out;
}

/// The bracketed kind (and refusal) after an index or link row's title.
[[nodiscard]] std::string rowSuffix(bool withKind, sim::JournalEntryKind kind, int refused) {
    std::string inside;
    if (withKind) {
        inside = std::string(sim::journalKindName(kind));
    }
    if (refused > 0) {
        inside += (inside.empty() ? "" : ", ") + std::string("TURNED DOWN");
        if (refused > 1) {
            inside += " " + std::to_string(refused);
        }
    }
    return inside.empty() ? std::string() : " (" + inside + ")";
}

/// The order an entry's link rows group in: people, topics, places, leads.
[[nodiscard]] int groupRank(sim::JournalEntryKind kind) noexcept {
    switch (kind) {
        case sim::JournalEntryKind::Person:
            return 0;
        case sim::JournalEntryKind::Topic:
            return 1;
        case sim::JournalEntryKind::Place:
            return 2;
        case sim::JournalEntryKind::Lead:
        default:
            return 3;
    }
}

/// The detail pane's width in cells and its speech rows at this window
/// size -- drawDialogue's own arithmetic for a top band with no alert and no
/// key line (the index puts its keys on the foot).
struct DetailPane {
    int textCells = 1;
    int speechRows = 0;
};
[[nodiscard]] DetailPane detailPaneFor(int w, int h) {
    DetailPane pane;
    const PanelMetric metric = panelMetric(w, h);
    const CentreRect centre = hudCentreRect(w, h);
    const int topCells = std::max(4, metric.cellsIn(w - hudTopRightReserve(w, h)));
    pane.textCells = std::max(1, topCells - 2);
    const int topContentAvail = metric.rowsIn(centre.y0) - 2;
    if (topContentAvail < 1) {
        return pane;
    }
    const int ruleRows = topContentAvail >= 4 ? 1 : 0;
    pane.speechRows = std::max(1, topContentAvail - 1 - ruleRows);
    return pane;
}

[[nodiscard]] PanelOption footKey(std::string key, std::string verb) {
    return PanelOption{std::move(key), std::move(verb), "", panelInk().accent, InkRole::Dim,
                       false};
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
    journalDetailScroll_ = 0;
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
    journalDetailScroll_ = 0;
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
    // THE WAY BACK FIRST: talk to them, where you met them, or the book.
    if (entry->kind == sim::JournalEntryKind::Lead) {
        rows.push_back(JournalEntryRow{JournalRowKind::Casebook, sim::JournalEntryKind::Lead,
                                       entry->key, "OPEN IT IN THE CASEBOOK", false});
    } else if (entry->talkActorId >= 0 && !entry->talkName.empty()) {
        const std::string name = upperAscii(entry->talkName);
        if (journalSpeakerInReach(entry->talkActorId)) {
            rows.push_back(JournalEntryRow{JournalRowKind::Talk, entry->kind, entry->key,
                                           "TALK TO " + name, false});
        } else {
            const std::string met = lastMetPlace(*entry);
            if (!met.empty()) {
                rows.push_back(JournalEntryRow{JournalRowKind::Map, entry->kind, entry->key,
                                               name + " WAS AT " + met, false});
            }
        }
    }
    // THEN THE LINKS, in and out as one list, grouped by kind -- people,
    // topics, places, leads -- and alphabetical inside each group.
    struct Ranked {
        int rank = 0;
        std::string sortKey;
        JournalEntryRow row;
    };
    std::vector<Ranked> links;
    const auto addLink = [&links, &index](const sim::JournalLink& link) {
        for (Ranked& have : links) {
            if (have.row.target == link.kind && have.row.key == link.key) {
                return;
            }
        }
        const sim::JournalEntry* target = index.find(link.kind, link.key);
        Ranked ranked;
        ranked.rank = groupRank(link.kind);
        ranked.sortKey = sim::journalSortKey(link.title);
        ranked.row = JournalEntryRow{JournalRowKind::Link, link.kind, link.key,
                                     link.title + rowSuffix(true, link.kind, link.refused ? 1 : 0),
                                     target != nullptr && target->isNew};
        links.push_back(std::move(ranked));
    };
    for (const sim::JournalLink& link : entry->links) {
        addLink(link);
    }
    for (const sim::JournalLink& link : entry->backlinks) {
        addLink(link);
    }
    std::stable_sort(links.begin(), links.end(), [](const Ranked& a, const Ranked& b) {
        if (a.rank != b.rank) {
            return a.rank < b.rank;
        }
        if (a.sortKey != b.sortKey) {
            return a.sortKey < b.sortKey;
        }
        return a.row.key < b.row.key;
    });
    for (Ranked& ranked : links) {
        rows.push_back(std::move(ranked.row));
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
                (void)journalTalkBack(entry->talkActorId, entry->talkSiteX, entry->talkSiteY,
                                      entry->talkName);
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
            journalDetailScroll_ = 0;
        } else {
            journalEntryOpen_ = false;
            journalDetailScroll_ = 0;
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

bool Session::journalTalkBack(std::int32_t actorId, std::int32_t siteX, std::int32_t siteY,
                              std::string_view name) {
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
    if (!showPlaceOnMap(place)) {
        return false;
    }
    // THE BANNER: the map says whose place it is showing you, for as long as
    // it is still showing that place.
    if (!name.empty()) {
        journalMapBanner_ = upperAscii(std::string(name)) + " -- LAST MET: " +
                            upperAscii(mapPlaces()[static_cast<std::size_t>(place)].name);
        journalMapBannerPlace_ = place;
    }
    return true;
}

std::string Session::journalMapBanner() const {
    if (!districtMapOpen_ || journalMapBanner_.empty() ||
        districtMapSelected_ != journalMapBannerPlace_ || districtMapTab_ != MapTab::Overview) {
        return {};
    }
    return journalMapBanner_;
}

// ---------------------------------------------------------------------------
// the detail pane and the pad's letters
// ---------------------------------------------------------------------------

std::vector<DialogueHistoryEntry> Session::journalDetailLines() const {
    if (!journalEntryOpen_) {
        return {};
    }
    const sim::JournalIndex index = journalIndex();
    const sim::JournalEntry* entry = index.find(journalEntryKind_, journalEntryKey_);
    if (entry == nullptr) {
        return {DialogueHistoryEntry{"THAT PAGE IS GONE.", {}}};
    }
    return detailFor(*entry);
}

int Session::journalDetailMaxScroll() const {
    if (!journalEntryOpen_) {
        return 0;
    }
    const DetailPane pane = detailPaneFor(config_.width, config_.height);
    if (pane.speechRows <= 0) {
        return 0;
    }
    const std::vector<WrappedDialogueLine> lines =
        wrapDialogueHistory(journalDetailLines(), static_cast<std::size_t>(pane.textCells));
    return std::max(0, static_cast<int>(lines.size()) - pane.speechRows);
}

void Session::scrollJournalDetail(int delta) {
    if (!journalIndexOpen() || !journalEntryOpen_ || delta == 0) {
        return;
    }
    // A PAGE AT A TIME, less a row, so the last line read stays on screen.
    const DetailPane pane = detailPaneFor(config_.width, config_.height);
    const int step = std::max(1, pane.speechRows - 1);
    const int next = std::clamp(journalDetailScroll_ + delta * step, 0, journalDetailMaxScroll());
    if (next != journalDetailScroll_) {
        journalDetailScroll_ = next;
        if (audio_ != nullptr) {
            audio_->playOneShot(audio::SoundId::UiTick);
        }
    }
}

void Session::jumpJournalLetter() {
    if (!journalIndexOpen() || journalEntryOpen_ || journalTyping_) {
        return;
    }
    const sim::JournalIndex index = journalIndex();
    const std::vector<int> shown = index.visible(journalFilter_, journalSearch_);
    if (shown.size() < 2) {
        return;
    }
    const auto initial = [&](std::size_t at) {
        const std::string& key =
            index.entries()[static_cast<std::size_t>(shown[at])].sortKey;
        return key.empty() ? ' ' : key.front();
    };
    const std::size_t from =
        static_cast<std::size_t>(std::clamp(journalCursor_, 0, static_cast<int>(shown.size()) - 1));
    const char here = initial(from);
    std::size_t to = from;
    for (std::size_t step = 1; step < shown.size(); ++step) {
        const std::size_t at = (from + step) % shown.size();
        if (initial(at) != here) {
            to = at;
            break;
        }
    }
    if (to == from) {
        return;
    }
    // Land on the FIRST entry under that letter, not wherever the wrap did.
    while (to > 0 && initial(to - 1) == initial(to)) {
        --to;
    }
    journalCursor_ = static_cast<int>(to);
    journalPage_ = topicPageOf(journalCursor_);
    if (audio_ != nullptr) {
        audio_->playOneShot(audio::SoundId::UiTick);
    }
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
    view.replyAnchorTop = true;
    view.keywordCursor = -1;
    const std::string confirm(promptConfirmKey(dev));
    const std::string back(promptBackKey(dev));
    const std::string move(promptMoveKeys(dev));
    const std::string pages(promptPageKeys(dev));
    const sim::JournalIndex index = journalIndex();

    if (!journalEntryOpen_) {
        // ---- the list, and the row under the cursor in the pane above ----
        const std::vector<int> shown = index.visible(journalFilter_, journalSearch_);
        const bool all = journalFilter_ == sim::JournalFilter::All;
        for (const int at : shown) {
            const sim::JournalEntry& entry = index.entries()[static_cast<std::size_t>(at)];
            const int refused = entry.kind == sim::JournalEntryKind::Person
                                    ? static_cast<int>(entry.refused.size())
                                    : 0;
            view.topics.push_back(entry.title + rowSuffix(all, entry.kind, refused));
            view.topicIsNew.push_back(entry.isNew);
        }
        view.cursor = journalCursor_;
        view.page = journalPage_;
        if (shown.empty()) {
            view.speaker = "THE INDEX";
            view.replyHistory.push_back(DialogueHistoryEntry{
                index.empty()            ? "NOTHING YET. ASK PEOPLE ABOUT THINGS."
                : journalSearch_.empty() ? "NOTHING UNDER THIS TAB YET."
                                         : "NOTHING MATCHES " + journalSearch_ + ".",
                {}});
        } else {
            const int at = std::clamp(journalCursor_, 0, static_cast<int>(shown.size()) - 1);
            const sim::JournalEntry& picked =
                index.entries()[static_cast<std::size_t>(shown[static_cast<std::size_t>(at)])];
            view.speaker = picked.title;
            view.epithet = std::string(sim::journalKindName(picked.kind));
            view.replyHistory = previewFor(picked);
        }
        // THE FILTER AND THE SEARCH, said on the band's own rule.
        std::string subject = "INDEX: " + std::string(sim::journalFilterName(journalFilter_)) +
                              " (" + std::to_string(shown.size()) + " OF " +
                              std::to_string(index.size()) + ")";
        if (journalTyping_ || !journalSearch_.empty()) {
            subject += "  SEARCH: " + journalSearch_ + (journalTyping_ ? "_" : "");
        }
        view.bandSubject = std::move(subject);
        const bool paged = topicPageCount(shown.size()) > 1;
        if (journalTyping_) {
            view.footKeys = {footKey("A-Z", "TYPE"),
                             footKey(std::string(promptKeyName(Key::Backspace)), "ERASE"),
                             footKey(move, "MOVE"), footKey(confirm, "KEEP"),
                             footKey(back, "CLEAR")};
        } else if (pad) {
            view.footKeys = {footKey(move, "MOVE"),
                             footKey(std::string(promptTabKeys(dev)), "FILTER"),
                             footKey(std::string(promptKeyName(Key::PadNorth)), "NEXT LETTER"),
                             footKey(confirm, "OPEN")};
            if (paged) {
                view.footKeys.push_back(footKey(pages, "PAGE"));
            }
            view.footKeys.push_back(footKey(back, "BACK"));
            view.footKeys.push_back(footKey("/", "SEARCH (KEYBOARD)"));
        } else {
            view.footKeys = {footKey(move, "MOVE"),
                             footKey(std::string(promptTabKeys(dev)), "FILTER"),
                             footKey("/", "SEARCH"), footKey(confirm, "OPEN")};
            if (paged) {
                view.footKeys.push_back(footKey(pages, "PAGE"));
            }
            view.footKeys.push_back(footKey(back, "BACK"));
        }
        return view;
    }

    // ---- an entry: the whole of it above, the ways on below --------------
    const sim::JournalEntry* entry = index.find(journalEntryKind_, journalEntryKey_);
    view.speaker = entry != nullptr ? entry->title : std::string("THE INDEX");
    view.epithet = entry != nullptr ? std::string(sim::journalKindName(entry->kind)) : std::string();
    view.replyHistory = journalDetailLines();
    view.replyScroll = journalDetailScroll_;
    const std::vector<JournalEntryRow> rows = journalEntryRows();
    for (const JournalEntryRow& row : rows) {
        view.topics.push_back(row.label);
        view.topicIsNew.push_back(row.isNew);
    }
    view.cursor = journalRowCursor_;
    view.page = journalRowPage_;
    view.bandSubject = rows.empty() ? std::string("NOTHING LEADS ON FROM HERE")
                                    : "FROM HERE (" + std::to_string(rows.size()) + ")";
    // THE VERB IS THE ROW'S: TALK on the talk row, FOLLOW on a link.
    std::string verb = "FOLLOW";
    if (journalRowCursor_ >= 0 && static_cast<std::size_t>(journalRowCursor_) < rows.size()) {
        switch (rows[static_cast<std::size_t>(journalRowCursor_)].kind) {
            case JournalRowKind::Talk:
                verb = "TALK";
                break;
            case JournalRowKind::Map:
                verb = "SHOW ON MAP";
                break;
            case JournalRowKind::Casebook:
                verb = "OPEN IN BOOK";
                break;
            case JournalRowKind::Link:
                break;
        }
    }
    view.footKeys = {footKey(move, "MOVE")};
    if (!rows.empty()) {
        view.footKeys.push_back(footKey(confirm, verb));
    }
    if (journalDetailMaxScroll() > 0) {
        view.footKeys.push_back(footKey(pages, "SCROLL"));
    }
    view.footKeys.push_back(footKey(back, "BACK"));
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
        const int step = page != 0 ? page : (key == Key::PageDown ? 1 : -1);
        // On the list the page keys turn its pages; on an entry they scroll
        // the detail pane, the 12b conversation's own grammar (its rows
        // still page on 0 and on the cursor walking off the end).
        if (journalEntryOpen_) {
            scrollJournalDetail(step);
        } else {
            pageJournal(step);
        }
        return true;
    }
    if (key == Key::PadNorth) {
        jumpJournalLetter();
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
