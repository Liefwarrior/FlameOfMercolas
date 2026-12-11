#include "granadad/sim/dialogue.hpp"
#include "granadad/sim/shops.hpp"

#include <algorithm>
#include <memory>
#include <utility>

// RADIANT BUILD. For kWardSpeakerIdBase alone -- the one constant that keeps
// the ward's actor ids and the Gull's apart, and the director has to undo
// that lift to recognise a radiant giver across the table. See
// speakerWardId(). ward_voice.hpp includes this file's own header; the
// include is one-directional at translation-unit level and cycles nothing.
#include "granadad/sim/ward_voice.hpp"

namespace granadad::sim {

namespace {

/// The one authored quest. Its general table is spoken by anybody -- "the
/// clerk? aye, everyone's heard" -- and a notable with an authored beat speaks
/// theirs instead, which is what the fallback chain is for.
constexpr std::string_view kQuestId = "vanished-clerk";

/// #82. How far a dialled register moves the MOMENTARY read of a standing
/// used to gate what is on the table right now -- never the ledger's own
/// number, which only ever moves through a recorded Deed. Big enough to tip a
/// standing sitting near a threshold either way (a Cold docker just shy of
/// -10, a Neutral one just past it); small enough that it can never walk a
/// Hostile all the way up to Warm on tone alone. See
/// DialogueDirector::toneAttitude.
constexpr std::int32_t kToneGateShift = 15;

[[nodiscard]] std::string upper(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (const char c : text) {
        out.push_back(c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c);
    }
    return out;
}

/// What a coin count looks like on a menu line.
[[nodiscard]] std::string coins(std::int32_t amount) {
    return std::to_string(amount) + "C";
}

/// #82. One leaf of the TELL ME ABOUT tree's LOCATION or THING branch: an id
/// the authored topic_barks.json speaks from, and the label the player reads.
struct TopicIdLabel {
    std::string_view id;
    std::string_view label;
};

/// A curated, compiled-in roster rather than a raws file of its own: every one
/// of these is public, common-knowledge -- the same reason `gossip`'s generic
/// table needs no notableId -- so nobody has to be a party to knowing the
/// Weighhouse exists. Every id and every fact behind it is DOCKS-GAZETTEER's
/// own (K01, K03, K17, K13, K21); nothing here invents a place.
constexpr TopicIdLabel kLocationTopics[] = {
    {"weighhouse", "THE WEIGHHOUSE"},
    {"gilded_gull", "THE GILDED GULL"},
    {"mission", "THE MISSION"},
    {"drowned_hold", "THE DROWNED HOLD"},
    {"saltgate_watch", "THE WATCH-POST"},
};

/// Same shape, for the ward's own things -- the tenure ruling's ground penny,
/// the Flame's public office, a passport, a scalp bounty, the tide. Every
/// fact behind these traces to DECISIONS.md, MAGIC-CANON.md or the crime
/// layer already shipped; nothing here invents a mechanic.
constexpr TopicIdLabel kThingTopics[] = {
    {"ground_penny", "THE GROUND PENNY"},
    {"the_flame", "THE FLAME"},
    {"a_passport", "A PASSPORT"},
    {"a_scalp", "A SCALP"},
    {"the_tide", "THE TIDE"},
};

}  // namespace

std::string_view topicKindName(TopicKind kind) noexcept {
    switch (kind) {
        case TopicKind::Personal:
            return "personal";
        case TopicKind::WardTalk:
            return "ward talk";
        case TopicKind::History:
            return "history";
        case TopicKind::Quest:
            return "quest";
        case TopicKind::Mastery:
            return "mastery";
        case TopicKind::Trade:
            return "trade";
        case TopicKind::BuyDrinkFor:
            return "buy a drink";
        case TopicKind::PickPocket:
            return "pick pocket";
        case TopicKind::Leave:
            return "leave";
        case TopicKind::Buy:
            return "buy";
        case TopicKind::Join:
            return "join";
        case TopicKind::Advance:
            return "advance";
        case TopicKind::QuestBeat:
            return "quest beat";
        case TopicKind::Learn:
            return "learn";
        case TopicKind::Forge:
            return "forge";
        case TopicKind::Fence:
            return "fence";
        case TopicKind::Lean:
            return "lean";
        case TopicKind::Favour:
            return "favour";
        case TopicKind::TakeContract:
            return "take work";
        case TopicKind::TurnIn:
            return "turn in";
        case TopicKind::Sanction:
            return "sanction";
        case TopicKind::Rival:
            return "rival";
        case TopicKind::Ask:
            return "ask";
        case TopicKind::Category:
            return "category";
        case TopicKind::Location:
            return "location";
        case TopicKind::Thing:
            return "thing";
        case TopicKind::Back:
            return "back";
        case TopicKind::ReadRoll:
            return "read the roll";
        case TopicKind::Petition:
            return "petition";
        case TopicKind::TakeRadiant:
            return "take errand";
        case TopicKind::SettleRadiant:
            return "settle errand";
        case TopicKind::TakeWrit:
            return "take the writ";
        case TopicKind::YieldWrit:
            return "yield the writ";
        case TopicKind::AskErrand:
            return "who needs a hand";
        case TopicKind::Wares:
            return "see the wares";
        case TopicKind::BuyItem:
            return "buy item";
        case TopicKind::Pawn:
            return "pawn";
        case TopicKind::SellItem:
            return "sell item";
        case TopicKind::Tone:
            return "tone";
        case TopicKind::Keyword:
            return "keyword";
    }
    return "?";
}

DialogueDirector::DialogueDirector()
    : factions_(std::make_shared<FactionRegistry>()),
      radiantRaws_(std::make_shared<const RadiantRaws>()),
      topicCatalog_(std::make_shared<const TopicCatalog>()) {
    standings_.attach(factions_);
}

DialogueDirector DialogueDirector::load(const std::filesystem::path& contentDir) {
    DialogueDirector out;
    out.barks_ = BarkTables::load(contentDir);
    out.notables_ = NotableRegistry::load(contentDir);
    out.skills_ = SkillTrack::load(contentDir);
    out.factions_ = std::make_shared<const FactionRegistry>(FactionRegistry::load(contentDir));
    out.standings_.attach(out.factions_);
    out.quests_ = QuestBook::load(contentDir);
    out.spellbook_ = Spellbook::load(contentDir);
    // S6. The board's templates are read AFTER the notables and the factions,
    // because it refuses its own rows by name against both of them.
    out.contractRaws_ = std::make_shared<const ContractRaws>(
        ContractRaws::load(contentDir, out.notables_, *out.factions_));
    out.board_.attach(out.contractRaws_);
    // RADIANT BUILD. The errand templates, read the same breath. Nothing to
    // refuse against here: a radiant template's cast is WardTypes, and
    // RadiantRaws::load refuses its own rows by name against that vocabulary.
    out.radiantRaws_ = std::make_shared<const RadiantRaws>(RadiantRaws::load(contentDir));
    out.topicCatalog_ = std::make_shared<const TopicCatalog>(TopicCatalog::load(contentDir));
    return out;
}

void DialogueDirector::postContracts(std::int32_t day, std::uint64_t worldSeed) {
    board_.refresh(day, worldSeed, standings_);
}

void DialogueDirector::postRadiant(std::int32_t day, std::uint64_t worldSeed,
                                   const WardPopulation& ward) {
    radiant_.refresh(day, worldSeed, *radiantRaws_, ward);
}

bool DialogueDirector::brokerWillTalk(const ContractBroker& broker) const noexcept {
    if (broker.needs == "none") {
        // A public bounty. The ward wants the rats gone and does not care who
        // brings them.
        return true;
    }
    if (broker.needs == "acquaintance") {
        // A landlord who has to not dislike you. This is the one gate in the
        // build that reads ATTITUDE rather than a rung, and it is the right
        // shape for it: buying for your own cellar off somebody is a favour,
        // and nobody does a favour for a man they have thrown out.
        //
        // #82: which side of "not disliked" you land on can move with the
        // register you ask in, the same as it would across a real counter --
        // toneAttitude() reads the MOMENTARY standing, not the ledger's own
        // number, so asking politely can open this list and a flat "no" can
        // close it, without either ever touching what he actually remembers
        // of you.
        return toneAttitude() >= Attitude::Neutral;
    }
    const std::int32_t index = factions_->indexOf(broker.faction);
    return standings_.isMember(index);
}

std::int32_t DialogueDirector::speakerFaction() const noexcept {
    return factions_->indexOf(speaker_.factionId);
}

std::vector<std::string> DialogueDirector::toned(const std::vector<std::string>& chain) const {
    // TONE::NORMAL WIDENS NOTHING. This is the one invariant every other
    // guarantee here rests on: every line spoken and every gate read before
    // #82 stays exactly what it was, for the entire game, unless the player
    // actually reaches for POLITE or BLUNT.
    if (tone_ == Tone::Normal) {
        return chain;
    }
    std::vector<std::string> out;
    out.reserve(chain.size() * 2);
    const std::string suffix = "." + std::string(toneKey(tone_));
    for (const std::string& candidate : chain) {
        // The tone-tagged variant goes FIRST and the untagged line right
        // behind it, so a register with nothing authored under this exact key
        // degrades to precisely the line that key already spoke -- never to
        // silence, and never to a less specific key jumping ahead of a more
        // specific untagged one.
        out.push_back(candidate + suffix);
        out.push_back(candidate);
    }
    return out;
}

Attitude DialogueDirector::toneAttitude() const noexcept {
    std::int32_t shift = 0;
    if (tone_ == Tone::Polite) {
        shift = kToneGateShift;
    } else if (tone_ == Tone::Blunt) {
        shift = -kToneGateShift;
    }
    const std::int32_t shifted = std::clamp(
        ledger_.dispositionOf(speaker_.actorId) + shift, kDispositionMin, kDispositionMax);
    return attitudeFor(shifted);
}

Deed DialogueDirector::toneListenDeed() const noexcept {
    switch (tone_) {
        case Tone::Polite:
            return Deed::SpokePolitely;
        case Tone::Blunt:
            return Deed::SpokeBluntly;
        case Tone::Normal:
            return Deed::Listened;
    }
    return Deed::Listened;
}

void DialogueDirector::setTone(Tone tone) noexcept {
    if (tone_ == tone) {
        return;
    }
    tone_ = tone;
    // #82's whole point: dialling this can put a topic on the table that was
    // not there a breath ago, or take one off it. Rebuilt immediately rather
    // than on the next choose(), so a player watching the list sees it move
    // the instant they turn the dial. If nothing is open there is no list
    // yet to change -- the next open() builds one with whatever this is set
    // to.
    //
    // REBUILDS WHICHEVER LEVEL THE PLAYER IS ACTUALLY LOOKING AT, not always
    // the root: the topic tree (also #82) can put a player three menus deep
    // into TELL ME ABOUT -> A PERSON, and turning the register there must
    // move THAT list, not silently walk them back out to the root behind
    // their own cursor.
    if (open_) {
        rebuildCurrentLevel();
    }
}

void DialogueDirector::setGroundPlot(std::int32_t plotIndex, std::string name) {
    if (groundPlot_ == plotIndex && groundPlotName_ == name) {
        return;
    }
    groundPlot_ = plotIndex;
    groundPlotName_ = std::move(name);
    // The same immediate-rebuild rule setTone above states, for the same
    // reason: the list the player is looking at must say what the context
    // now says.
    if (open_) {
        rebuildCurrentLevel();
    }
}

void DialogueDirector::speakResolved(std::string line) {
    if (!open_ || line.empty()) {
        return;
    }
    lastLine_ = std::move(line);
}

void DialogueDirector::setVacantCharge(std::int32_t plotIndex, std::string name) {
    if (vacantPlot_ == plotIndex && vacantPlotName_ == name) {
        return;
    }
    vacantPlot_ = plotIndex;
    vacantPlotName_ = std::move(name);
    // A petition settled mid-conversation takes its own row off the list the
    // reply that announced it -- the roll no longer carries a vacant charge,
    // so the topic no longer exists.
    if (open_) {
        rebuildCurrentLevel();
    }
}

void DialogueDirector::setEvictionCase(std::int32_t stage, bool quietWork) {
    if (evictionStage_ == stage && evictionQuietWork_ == quietWork) {
        return;
    }
    evictionStage_ = stage;
    evictionQuietWork_ = quietWork;
    // A writ taken or yielded mid-conversation moves its own row on or off
    // the list with the reply that announced it -- setVacantCharge's rule.
    if (open_) {
        rebuildCurrentLevel();
    }
}

std::vector<std::string> DialogueDirector::factionChain(std::string_view factionId,
                                                        std::string_view verb) const {
    std::vector<std::string> chain;
    if (!factionId.empty()) {
        chain.push_back("faction." + std::string(factionId) + "." + std::string(verb));
    }
    chain.push_back("faction." + std::string(verb));
    return chain;
}

void DialogueDirector::recordDeed(Deed deed) {
    ledger_.record(speaker_.actorId, deed);
    // The guild hears about it too. ONE call site, so a deed can never reach
    // the person and miss the people they belong to -- which is the whole
    // mechanism by which a stranger becomes joinable in the first place.
    standings_.recordDeed(speakerFaction(), deed);
}

// ---------------------------------------------------------------------------
// opening
// ---------------------------------------------------------------------------

bool DialogueDirector::open(const Speaker& speaker, std::int32_t secondOfDay) {
    if (speaker.name.empty()) {
        return false;
    }
    haggle_.reset();
    speaker_ = speaker;
    secondOfDay_ = secondOfDay;
    speakerSiteX_ = -1;
    speakerSiteY_ = -1;
    speakerSiteBand_ = -1;
    open_ = true;
    ++conversations_;
    // The counter that rotates the authored rows is bumped BEFORE the greeting
    // is picked, so speaking to somebody twice in a row is two sentences.
    talkIndex_ = ledger_.noteConversation(speaker.actorId);
    attitude_ = ledger_.attitudeOf(speaker.actorId);

    // A mood override outranks everything: somebody on the floor of a taproom
    // does not greet you by your standing with them.
    std::vector<std::string> chain;
    if (!speaker_.moodKey.empty()) {
        chain.push_back(speaker_.moodKey);
    }
    // #82: which register you walk up talking in colours the greeting itself
    // -- toned() is a no-op unless the player has already dialled off NORMAL,
    // so this reproduces every greeting exactly as before until they do.
    const std::vector<std::string> greetKeys =
        toned(greetChain(speaker_.family, attitude_, timeBandOf(secondOfDay)));
    chain.insert(chain.end(), greetKeys.begin(), greetKeys.end());

    greetingKey_ = std::string(barks_.resolve(chain));
    // VOICE LANE: read as a CELL, so an authored greet key widened by a
    // numbered sibling (greet.serf.neutral.evening.2, a supplementary file)
    // rotates across the union -- the key itself stays the owner's, and a
    // key with no sibling reads row for row what line() always gave.
    greeting_ = std::string(barks_.cellLine(greetingKey_, rowIndexFor(TopicKind::Personal, 0)));
    if (greeting_.empty()) {
        // The raws are missing or being edited. Say so plainly rather than
        // inventing a line and passing it off as canon.
        greeting_ = "...";
    }
    lastLine_ = greeting_;
    // Talking to somebody civilly is worth almost nothing, and that is the
    // point: you cannot chat your way into being liked.
    recordDeed(Deed::Spoke);
    attitude_ = ledger_.attitudeOf(speaker_.actorId);
    buildTopics();
    return true;
}

void DialogueDirector::close() noexcept {
    open_ = false;
    haggle_.reset();
    bench_.reset();
    topics_.clear();
    menu_ = DialogueMenu::Root;
    // SHOPS: a counter is the conversation's, not the director's.
    counter_ = CounterView{};
    haggleItemId_.clear();
    haggleItemName_.clear();
    pendingItemHaggle_ = false;
    pendingHaggleEffort_ = 0;
}

void DialogueDirector::setCounter(CounterView view) {
    counter_ = std::move(view);
}

void DialogueDirector::refreshTopics() {
    if (open_) {
        rebuildCurrentLevel();
    }
}

std::int32_t DialogueDirector::speakerGuildPercent() const noexcept {
    if (!open_) {
        return 0;
    }
    return guildPricePercent(standings_, speakerFaction());
}

std::int32_t DialogueDirector::counterPriceFor(std::int32_t royals) const noexcept {
    if (!open_) {
        return 0;
    }
    return counterBuyPrice(royals, ledger_.attitudeOf(speaker_.actorId),
                           skills_.level(kHaggleSkill), speaker_.haggleSkill,
                           guildPricePercent(standings_, speakerFaction()));
}

std::int32_t DialogueDirector::counterMinBuyPriceFor(std::int32_t royals) const noexcept {
    if (!open_) {
        return 0;
    }
    return counterMinBuyPrice(royals, ledger_.attitudeOf(speaker_.actorId),
                              skills_.level(kHaggleSkill), speaker_.haggleSkill,
                              guildPricePercent(standings_, speakerFaction()));
}

std::int32_t DialogueDirector::counterMaxSellPriceFor(std::int32_t royals) const noexcept {
    if (!open_) {
        return 0;
    }
    return counterMaxSellPrice(royals, ledger_.attitudeOf(speaker_.actorId),
                               skills_.level(kHaggleSkill), speaker_.haggleSkill,
                               guildPricePercent(standings_, speakerFaction()));
}

SellQuote DialogueDirector::counterSellQuoteFor(std::int32_t royals,
                                                bool isStolen) const noexcept {
    if (!open_ || !counter_.buys) {
        return SellQuote{};
    }
    return counterSellQuote(royals, counter_.buysPercent, counter_.acceptsStolen, isStolen,
                            crimes_.heat(), ledger_.attitudeOf(speaker_.actorId),
                            skills_.level(kHaggleSkill), speaker_.haggleSkill,
                            guildPricePercent(standings_, speakerFaction()));
}

std::int32_t DialogueDirector::rowIndexFor(TopicKind kind, std::int32_t payload) const noexcept {
    // Deterministic and draw-free: who, how many times, which topic. Small
    // co-prime multipliers so two topics in one conversation do not land on the
    // same row of two different tables in lockstep.
    return talkIndex_ * 7 + static_cast<std::int32_t>(kind) * 3 + payload * 5 + speaker_.actorId;
}

std::string DialogueDirector::speak(const std::vector<std::string>& chain, TopicKind kind,
                                    std::int32_t payload) {
    // #82: every caller of speak() gets tone for free -- the guild verbs, the
    // refusals, the rival's own table. A no-op today wherever nobody has
    // authored a tone-tagged row for that key; the day somebody does, it
    // speaks without another line of C++.
    const std::string key(barks_.resolve(toned(chain)));
    if (key.empty()) {
        return {};
    }
    return std::string(barks_.line(key, rowIndexFor(kind, payload)));
}

std::string DialogueDirector::farewellKey(bool walkedOff) const {
    // Read off the speaker the director still holds, open or just closed:
    // the LEAVE reply is composed before close() and reported after it.
    if (speaker_.name.empty() || speaker_.beast) {
        // A beast has no goodbye: greet.beast is three stage directions and
        // that is the whole of what a cat has to say, at the start or the end.
        return {};
    }
    if (walkedOff) {
        // The word thrown after you: farewell.away.<family>, then the
        // generic farewell.away -- NOT the attitude cells, because a man cut
        // off mid-sentence says the same thing whether he likes you or not.
        const std::string away = "farewell.away";
        return std::string(barks_.resolve(
            {away + "." + std::string(jobFamilyKey(speaker_.family)), away}));
    }
    return std::string(barks_.resolve(farewellChain(speaker_.typeKey, speaker_.family, attitude_)));
}

std::string DialogueDirector::farewell(bool walkedOff) const {
    const std::string key = farewellKey(walkedOff);
    if (key.empty()) {
        return {};
    }
    // Keyed on Leave, whose ordinal (8) is fixed, so the rotation is a pure
    // function of (talks, actor) exactly as every other row's is -- and the
    // walk-off takes the next slot along so the two goodbyes of one visit
    // are two different rows.
    return std::string(barks_.line(key, rowIndexFor(TopicKind::Leave, walkedOff ? 1 : 0)));
}

void DialogueDirector::buildTopics() {
    topics_.clear();
    menu_ = DialogueMenu::Root;

    // 0. #79 -- WHAT HAS NO WORDS GETS NO LIST.
    //
    // A beast has already answered, out of greet.beast, and that answer is the
    // whole of what it has. Everything below assumes somebody who can be asked
    // a question: a cat offered THE VANISHED CLERK and PICK THEIR POCKET is a
    // menu built by a machine that was not looking at what it was talking to.
    // Only the way out is left, so the surface still opens, still says what it
    // said, and still closes on the same key as every other conversation.
    if (speaker_.beast) {
        Topic away;
        away.kind = TopicKind::Leave;
        away.label = "LEAVE IT BE";
        topics_.push_back(std::move(away));
        return;
    }

    // 1. #82 -- TELL ME ABOUT. THEIR BUSINESS, every story they may tell, the
    //    ward's own talk and their shop talk all moved behind this door and
    //    into the tree's PERSON and WORK branches -- confirmed dead in every
    //    consumer outside this file before they moved, so nothing at the root
    //    reaches for them any more. Shown only when the tree actually answers
    //    to at least one of its five branches, the same "no topic leads to
    //    nothing" law every branch below applies to itself.
    if (personAvailable() || locationAvailable() || thingAvailable() || workAvailable() ||
        questAvailable()) {
        Topic topic;
        topic.kind = TopicKind::Ask;
        topic.label = "TELL ME ABOUT...";
        topics_.push_back(std::move(topic));
    }

    // 4. The vanished clerk. Everybody has heard. #82: STAYS AT THE ROOT,
    //    deliberately -- too much already reaches for it here (scripted
    //    captures, the crime and faction suites) to relocate it. It is
    //    MIRRORED into the tree's QUEST branch instead; see buildQuestTopics().
    {
        std::vector<std::string> chain;
        const std::string base = "quest." + std::string(kQuestId);
        if (!speaker_.notableId.empty()) {
            chain.push_back(base + ".rumor." + speaker_.notableId);
        }
        chain.push_back(base);
        const std::string key(barks_.resolve(chain));
        if (!key.empty()) {
            Topic topic;
            topic.kind = TopicKind::Quest;
            topic.label = "THE VANISHED CLERK";
            topic.barkKey = key;
            topics_.push_back(std::move(topic));
        }
    }

    // 4b. Any authored line this person is the party to, at its CURRENT stage.
    //     Built before the guild topics, because the Mission's oath is both a
    //     quest beat and a sign-on and the quest's own label wins.
    bool joinOffered = false;
    bool learnOffered = false;
    bool forgeOffered = false;
    for (const Questline& line : quests_.lines()) {
        if (journal_.done(line.id)) {
            continue;
        }
        const std::int32_t at = journal_.stage(line.id);
        if (at < 0 || static_cast<std::size_t>(at) >= line.stages.size()) {
            continue;
        }
        const QuestStage& stage = line.stages[static_cast<std::size_t>(at)];
        // THE GATE IS SOCIAL-TOPOLOGICAL AND NOTHING ELSE: this topic is here
        // because you are standing in front of the party to it. No roll.
        if (speaker_.notableId.empty() || stage.party != speaker_.notableId) {
            continue;
        }
        Topic topic;
        topic.payload = at;
        topic.arg = line.id;
        topic.barkKey = stage.barkKey;
        topic.label = stage.label;
        switch (stage.kind) {
            case StageKind::Oath:
                topic.kind = TopicKind::Join;
                joinOffered = line.faction == speaker_.recruitsFor;
                break;
            case StageKind::Alms:
            case StageKind::Tally:
                topic.kind = TopicKind::QuestBeat;
                // The count is on the label, so a player never has to guess how
                // much of a counted stage is behind them.
                topic.label += " (" + std::to_string(journal_.counter(line.id)) + "/" +
                               std::to_string(stage.count) + ")";
                break;
            case StageKind::Talk:
                topic.kind = TopicKind::QuestBeat;
                break;
            case StageKind::Teach:
                topic.kind = TopicKind::Learn;
                learnOffered = true;
                break;
            case StageKind::Forge:
                topic.kind = TopicKind::Forge;
                forgeOffered = true;
                break;
            case StageKind::Unknown:
                continue;
        }
        topics_.push_back(std::move(topic));
    }

    // 4c. The guilds: signing on, and climbing. Belonging to a faction and
    //     speaking for it are different facts -- every patron in the Gull is a
    //     dockhand and exactly one of them recruits.
    if (!speaker_.recruitsFor.empty()) {
        const std::int32_t index = factions_->indexOf(speaker_.recruitsFor);
        if (factions_->ladder(index) != nullptr) {
            const Faction* faction = factions_->at(index);
            const std::string name =
                upper(faction == nullptr ? speaker_.recruitsFor : faction->displayName);
            if (!standings_.isMember(index)) {
                if (!joinOffered) {
                    Topic topic;
                    topic.kind = TopicKind::Join;
                    topic.label = "SIGN ON: " + name;
                    topic.arg = speaker_.recruitsFor;
                    topics_.push_back(std::move(topic));
                }
            } else if (standings_.nextRung(index) != nullptr) {
                Topic topic;
                topic.kind = TopicKind::Advance;
                const FactionRank* rung = standings_.nextRung(index);
                topic.label = "ASK TO BE MADE " + upper(rung->title);
                topic.arg = speaker_.recruitsFor;
                topics_.push_back(std::move(topic));
            }
        }
    }

    // 4d. What a rung actually BUYS, on the one person who can give it. These
    //     stand outside the questline on purpose: when the line is finished the
    //     priest still teaches, because a guild you have used up is not a guild.
    if (speaker_.teaches) {
        const std::int32_t index = speakerFaction();
        if (!learnOffered && standings_.unlocked(index, "teaching")) {
            Topic topic;
            topic.kind = TopicKind::Learn;
            topic.label = "LEARN A CRAFTING";
            topics_.push_back(std::move(topic));
        }
        if (!forgeOffered && standings_.unlocked(index, "forge")) {
            Topic topic;
            topic.kind = TopicKind::Forge;
            topic.label = "COMPOSE A CRAFTING";
            topics_.push_back(std::move(topic));
        }
    }

    // 4e. S6 -- THE WORK. A broker's own jobs, waiting jobs first so a player
    //     who came back with a full sack is not scrolling past tomorrow's
    //     offers to find tonight's. Every label names the good, the number and
    //     the person who wants it, and every one of those came out of the
    //     owner's files.
    if (const ContractBroker* broker = brokerFor(speaker_.notableId); broker != nullptr) {
        if (!brokerWillTalk(*broker)) {
            // ASKING IS ALWAYS ALLOWED, and being told no is an answer. A
            // broker who will not deal with you yet still has to be visibly a
            // broker, or the guild ladder has nothing at the top of it that a
            // player can see before they climb.
            Topic topic;
            topic.kind = TopicKind::TakeContract;
            topic.label = "ASK ABOUT WORK";
            topic.payload = kContractBlockedPayload;
            topics_.push_back(std::move(topic));
        } else {
            // #81. WHETHER THIS BROKER ACTUALLY HAD ANYTHING TO SAY. Taken and
            // offered rows both feed it -- a broker holding only a waiting
            // TurnIn still had something to say, and only a broker with
            // neither reaches the branch below.
            bool anyWork = false;
            for (const std::int32_t id : board_.takenBy(broker->id)) {
                const Contract* row = board_.find(id);
                if (row == nullptr) {
                    continue;
                }
                anyWork = true;
                Topic topic;
                topic.kind = TopicKind::TurnIn;
                topic.label = "HAND OVER " + std::to_string(row->units) + " " +
                              std::string(contrabandLabelFor(row->good, row->units));
                topic.payload = id;
                topic.arg = row->offerId;
                topics_.push_back(std::move(topic));
            }
            for (const std::int32_t id : board_.offeredBy(broker->id)) {
                const Contract* row = board_.find(id);
                if (row == nullptr) {
                    continue;
                }
                anyWork = true;
                Topic topic;
                topic.kind = TopicKind::TakeContract;
                topic.label = row->label;
                topic.payload = id;
                topic.arg = row->offerId;
                topics_.push_back(std::move(topic));
            }
            if (!anyWork) {
                // #81. A WILLING BROKER WITH NOTHING ON THE BOARD is not the
                // same silence as a broker who will not deal with you --
                // contract.none has been authored since S6 for exactly this
                // sentence and was unreachable content until this topic gave
                // a player a way to ask for it. Same "ask and be told"
                // shape as the blocked branch above, different answer.
                Topic topic;
                topic.kind = TopicKind::TakeContract;
                topic.label = "ASK ABOUT WORK";
                topic.payload = kContractNothingPayload;
                topics_.push_back(std::move(topic));
            }
        }
    }

    // 4f. RADIANT BUILD -- THE WARD'S OWN ERRANDS. TASK #81's generator,
    //     reachable at last, and the party is the PERSON, not a counter: the
    //     board drew a live giver off the ward roster, so the take topic
    //     appears in a conversation with that body and nowhere else, and a
    //     settlement happens with whoever it honestly settles with -- a fetch
    //     back at its giver's side, a deliver at its target's. Waiting
    //     settlements first, the exact order the broker's board keeps, so a
    //     player who came back with the goods is not scrolling past offers.
    //
    //     THE #84 QUESTION, ANSWERED WHERE ITS OWN HEADER SAID IT WOULD BE:
    //     an offer is gated on toneAttitude() >= Neutral -- brokerWillTalk's
    //     "acquaintance" bar, because asking a stranger to carry your letter
    //     is a favour and nobody asks one of somebody they have cause to
    //     hate. A settlement is deliberately NOT gated: work already done is
    //     owed for, and an errand that could become unfinishable by souring
    //     its giver would be a trap, not a system.
    if (const std::int32_t wardId = speakerWardId(); wardId >= 0) {
        for (const RadiantObjective& row : radiant_.objectives()) {
            if (row.state != RadiantState::Taken) {
                continue;
            }
            const bool fetchHere = row.isFetch() && row.giverActorId == wardId;
            const bool wordHere = !row.isFetch() && row.targetActorId == wardId;
            if (!fetchHere && !wordHere) {
                continue;
            }
            Topic topic;
            topic.kind = TopicKind::SettleRadiant;
            topic.label = fetchHere
                              ? "HAND OVER " + std::to_string(row.units) + " " +
                                    std::string(contrabandLabelFor(row.good, row.units))
                              : "PASS THE WORD FROM " + upper(row.giverName);
            topic.payload = row.id;
            topic.arg = row.templateId;
            topics_.push_back(std::move(topic));
        }
        if (toneAttitude() >= Attitude::Neutral) {
            for (const RadiantObjective& row : radiant_.objectives()) {
                if (row.state != RadiantState::Offered || row.giverActorId != wardId) {
                    continue;
                }
                Topic topic;
                topic.kind = TopicKind::TakeRadiant;
                // Menu furniture off the row's own authored verb and live
                // nouns: "FETCH 3 SCALPS", "CARRY WORD TO MERTA COOPER".
                topic.label = row.isFetch()
                                  ? row.verb + " " + std::to_string(row.units) + " " +
                                        std::string(contrabandLabelFor(row.good, row.units))
                                  : row.verb + " TO " + upper(row.targetName);
                topic.payload = row.id;
                topic.arg = row.templateId;
                topics_.push_back(std::move(topic));
            }
        }
    }

    // #82: shop talk moved into the tree's WORK branch -- see
    // buildWorkTopics(). It never appeared at the root after this point.

    // 6. Trade -- take the price on the board, or argue about it.
    if (speaker_.trades && speaker_.basePrice > 0) {
        Topic buy;
        buy.kind = TopicKind::Buy;
        buy.label = "BUY " + std::string(goodsName(speaker_.goods));
        buy.payload = speaker_.basePrice;
        topics_.push_back(std::move(buy));

        Topic topic;
        topic.kind = TopicKind::Trade;
        topic.label = "HAGGLE:" + std::string(goodsName(speaker_.goods));
        topic.payload = speaker_.basePrice;
        topics_.push_back(std::move(topic));
    }

    // SHOPS (2026-10-09). A counter keeper's shelf, and the pawn's own door --
    // two rows on their list, each opening its own level, the way TELL ME
    // ABOUT opens the tree. Met away from the counter they still offer the
    // shelf, and SEE THE WARES answers that it is back at the counter: the
    // world saying so, rather than the row vanishing for no reason given.
    if (counter_.keeps) {
        if (!counter_.sells.empty()) {
            Topic topic;
            topic.kind = TopicKind::Wares;
            topic.label = "SEE THE WARES";
            topics_.push_back(std::move(topic));
        }
        if (counter_.buys) {
            Topic topic;
            topic.kind = TopicKind::Pawn;
            topic.label = "PAWN SOMETHING";
            topics_.push_back(std::move(topic));
        }
    }

    // 7. The two things that actually change how somebody feels about you.
    {
        Topic topic;
        topic.kind = TopicKind::BuyDrinkFor;
        topic.payload = kBoughtDrinkCost;
        topic.label = "BUY THEM A DRINK";
        topics_.push_back(std::move(topic));
    }
    if (speaker_.purse > 0) {
        Topic topic;
        topic.kind = TopicKind::PickPocket;
        topic.label = "PICK THEIR POCKET";
        topics_.push_back(std::move(topic));
    }

    // 8. S5 -- the two crimes that are a CONVERSATION rather than a hand.
    //
    // Leaning on somebody and selling them somebody else's property are the
    // only acts on the ward's list that happen across a table, which is why
    // they live here and the other four live in the room. Both are offered
    // without a rung, and both ANSWER differently once you have one: that is
    // the difference between a topic being gated and a topic being worth
    // choosing.
    if (speaker_.leanable && speaker_.purse > 0) {
        Topic topic;
        topic.kind = TopicKind::Lean;
        topic.label = "LEAN ON THEM";
        topics_.push_back(std::move(topic));
    }
    if (speaker_.buysStolen) {
        Topic topic;
        topic.kind = TopicKind::Fence;
        topic.label = "SELL WHAT YOU TOOK " + std::to_string(crimes_.loot());
        topics_.push_back(std::move(topic));
    }

    // 9. S5 -- what a TOP rung is actually for.
    //
    // Two tokens, two very different favours, and only the person who speaks
    // for that guild can be asked. This is the whole of what `lair` and
    // `warrant` buy, and it is the answer to the S4 review's complaint that
    // eleven of fourteen unlock tokens had no reader: they now have three
    // between them, and the ones that still do not are named out loud in
    // ranks.json rather than implied.
    if (!speaker_.recruitsFor.empty()) {
        const std::int32_t index = factions_->indexOf(speaker_.recruitsFor);
        if (standings_.unlocked(index, "lair")) {
            Topic topic;
            topic.kind = TopicKind::Favour;
            topic.label = "GO TO GROUND";
            topic.arg = speaker_.recruitsFor;
            topics_.push_back(std::move(topic));
        } else if (standings_.unlocked(index, "warrant")) {
            Topic topic;
            topic.kind = TopicKind::Favour;
            topic.label = "LOSE THE FILE";
            topic.arg = speaker_.recruitsFor;
            topics_.push_back(std::move(topic));
        }
    }

    // 9a2. S8 -- the man who put you on the floor. He is not a quest-giver and
    //      he has nothing to sell; the topic exists because he has BEATEN you,
    //      which is a fact about the world and not about a roll. It is the one
    //      row on this list that the player did not earn.
    if (speaker_.rivalWins > 0) {
        Topic topic;
        topic.kind = TopicKind::Rival;
        topic.label = "WHAT HE WANTS NOW";
        topic.payload = speaker_.rivalWins;
        topics_.push_back(std::move(topic));
    }

    // 9b. S6 -- the Flame's mark. DECISIONS.md: the Church "sanctions the
    //     redemption of a scalp". A priest offers it when you are carrying
    //     something that wants signing for and nothing else; a bounty that
    //     needed no conscience under it would not be this setting's bounty.
    if (speaker_.family == JobFamily::Clergy && wantsSanction()) {
        Topic topic;
        topic.kind = TopicKind::Sanction;
        topic.label = "ASK THE FLAME TO SIGN";
        topics_.push_back(std::move(topic));
    }

    // 9c. TIME-AND-TENURE BUILD -- the roll, and the vacant charge. The same
    //     Clergy gate the Flame's mark above uses, because the roll is the
    //     Church's register and a disciple keeps it as much as a priest does.
    //     The reading exists only where there is ground underfoot to ask
    //     about (setGroundPlot) -- a conversation on the Tarwalk shows no
    //     roll row, the "no topic leads to nothing" law. The petition exists
    //     wherever the ROLL carries an open prize (setVacantCharge): a
    //     charge is asked of the Flame, not of the ground.
    if (speaker_.family == JobFamily::Clergy && groundPlot_ >= 0) {
        Topic topic;
        topic.kind = TopicKind::ReadRoll;
        topic.label = "THE ROLL: " + groundPlotName_;
        topic.payload = groundPlot_;
        topics_.push_back(std::move(topic));
    }
    if (speaker_.family == JobFamily::Clergy && vacantPlot_ >= 0) {
        Topic topic;
        topic.kind = TopicKind::Petition;
        topic.label = "PETITION FOR " + vacantPlotName_;
        topic.payload = vacantPlot_;
        topics_.push_back(std::move(topic));
    }

    // 9d. EVICTION CASE -- the writ, offered and retrieved. The case's own
    //     priest and nobody else (kEvictionPriestId: the ward's only priest,
    //     and compounds.json's charter priest of every plot -- canon's
    //     casting, one constant to recast), in the stage the session says
    //     the case is in: dormant offers the hire, live-and-unserved offers
    //     the walk-back, done offers neither. The open-hand gate is
    //     deliberately NOT here: a topic that hid itself below the bar
    //     would be a secret check, and the design wants the measure SAID --
    //     choose() states the bar and the player's own number out loud.
    if (speaker_.notableId == kEvictionPriestId && evictionStage_ == 0) {
        Topic topic;
        topic.kind = TopicKind::TakeWrit;
        topic.label = "THE MISSION'S WRIT";
        topics_.push_back(std::move(topic));
    }
    if (speaker_.notableId == kEvictionPriestId && evictionStage_ == 1) {
        Topic topic;
        topic.kind = TopicKind::YieldWrit;
        topic.label = "GIVE THE WRIT BACK";
        topics_.push_back(std::move(topic));
    }

    // PHASE 12a: learned Morrowind-style keyword topics can be asked of ANY
    // non-beast speaker. Empty when nothing has been learned yet, keeping the
    // existing root list identical.
    if (!learnedTopics_.empty() && topicCatalog_ != nullptr) {
        for (const LearnedTopicRecord& rec : learnedTopics_.entries()) {
            const DialogueTopicDef* def = topicCatalog_->find(rec.topicId);
            if (def == nullptr) {
                continue;
            }
            Topic topic;
            topic.kind = TopicKind::Keyword;
            topic.label = def->title;
            topic.arg = rec.topicId;
            topics_.push_back(std::move(topic));
        }
    }

    // THE TONE DIAL (2026-10-09). The register you are speaking in, and the
    // press that turns it -- see TopicKind::Tone.
    {
        Topic topic;
        topic.kind = TopicKind::Tone;
        topic.label = "TONE: " + upper(toneName(tone_));
        topics_.push_back(std::move(topic));
    }

    {
        Topic topic;
        topic.kind = TopicKind::Leave;
        topic.label = "SAY NO MORE";
        topics_.push_back(std::move(topic));
    }
}

// ---------------------------------------------------------------------------
// #82: the "TELL ME ABOUT" tree
// ---------------------------------------------------------------------------

void DialogueDirector::pushBack() {
    Topic topic;
    topic.kind = TopicKind::Back;
    topic.label = "(BACK)";
    topics_.push_back(std::move(topic));
}

std::string DialogueDirector::historyBarkKey(const History& history) const {
    if (notables_.find(history.a) == nullptr || notables_.find(history.b) == nullptr) {
        // A history authored against a notable id that does not (or no
        // longer) resolves is not a story anybody standing in front of you
        // can actually tell.
        return {};
    }
    const std::string key(barks_.resolve(gossipChain(history.id)));
    if (key.empty() || key == "gossip") {
        // No table of its own means no story to tell. The generic ward
        // chatter is a separate topic (WardTalk) and must not stand in for
        // one -- see buildPersonTopics()'s own note, which this mirrors.
        return {};
    }
    return key;
}

bool DialogueDirector::personAvailable() const {
    if (!barks_.resolve(toned(personalChain(speaker_.notableId))).empty()) {
        return true;
    }
    // BUG (fixed): this used to be `!tellableBy(...).empty()`, which is true
    // the moment a notable is a PARTY to or LICENSED to repeat any history at
    // all -- regardless of whether that history is actually tellable. A
    // notable whose only history has no gossip.<id> table of its own (and no
    // generic "gossip" table backing the fallback either) would still open
    // the PERSON branch, which buildPersonTopics() then filled with nothing
    // but (BACK) -- a category promising content it could not deliver, which
    // is exactly the "no topic leads to nothing" law this tree is built to
    // never break. historyBarkKey() is the exact gate buildPersonTopics()
    // applies per history, so the two can no longer disagree.
    for (const History* history : notables_.tellableBy(speaker_.notableId)) {
        if (history != nullptr && !historyBarkKey(*history).empty()) {
            return true;
        }
    }
    return barks_.has("gossip");
}

bool DialogueDirector::locationAvailable() const {
    const TimeBand band = timeBandOf(secondOfDay_);
    for (const TopicIdLabel& entry : kLocationTopics) {
        const std::vector<std::string> chain =
            toned(topicChain("location", entry.id, speaker_.family, attitude_, band));
        if (!barks_.resolve(chain).empty()) {
            return true;
        }
    }
    return false;
}

bool DialogueDirector::thingAvailable() const {
    const TimeBand band = timeBandOf(secondOfDay_);
    for (const TopicIdLabel& entry : kThingTopics) {
        const std::vector<std::string> chain =
            toned(topicChain("thing", entry.id, speaker_.family, attitude_, band));
        if (!barks_.resolve(chain).empty()) {
            return true;
        }
    }
    return false;
}

bool DialogueDirector::workAvailable() const {
    return !barks_.resolve(toned(masteryChain(speaker_.skillId, speaker_.skillLevel))).empty();
}

std::vector<std::string> DialogueDirector::vanishedClerkChain() const {
    std::vector<std::string> chain;
    const std::string base = "quest." + std::string(kQuestId);
    if (!speaker_.notableId.empty()) {
        chain.push_back(base + ".rumor." + speaker_.notableId);
    }
    chain.push_back(base);
    return chain;
}

bool DialogueDirector::questAvailable() const {
    if (!barks_.resolve(vanishedClerkChain()).empty()) {
        return true;
    }
    // ...or an active stage this speaker is the party to, of the kind the
    // QUEST branch actually mirrors (see buildQuestTopics()).
    for (const Questline& line : quests_.lines()) {
        if (journal_.done(line.id)) {
            continue;
        }
        const std::int32_t at = journal_.stage(line.id);
        if (at < 0 || static_cast<std::size_t>(at) >= line.stages.size()) {
            continue;
        }
        const QuestStage& stage = line.stages[static_cast<std::size_t>(at)];
        if (speaker_.notableId.empty() || stage.party != speaker_.notableId) {
            continue;
        }
        if (stage.kind == StageKind::Talk || stage.kind == StageKind::Alms ||
            stage.kind == StageKind::Tally) {
            return true;
        }
    }
    return false;
}

void DialogueDirector::buildCategoryTopics() {
    topics_.clear();
    menu_ = DialogueMenu::Category;
    if (locationAvailable()) {
        Topic topic;
        topic.kind = TopicKind::Category;
        topic.label = "A PLACE";
        topic.arg = std::string(kAskLocation);
        topics_.push_back(std::move(topic));
    }
    if (personAvailable()) {
        Topic topic;
        topic.kind = TopicKind::Category;
        topic.label = "A PERSON";
        topic.arg = std::string(kAskPerson);
        topics_.push_back(std::move(topic));
    }
    if (thingAvailable()) {
        Topic topic;
        topic.kind = TopicKind::Category;
        topic.label = "A THING";
        topic.arg = std::string(kAskThing);
        topics_.push_back(std::move(topic));
    }
    if (workAvailable()) {
        Topic topic;
        topic.kind = TopicKind::Category;
        topic.label = "THEIR WORK";
        topic.arg = std::string(kAskWork);
        topics_.push_back(std::move(topic));
    }
    if (questAvailable()) {
        Topic topic;
        topic.kind = TopicKind::Category;
        topic.label = "A QUEST";
        topic.arg = std::string(kAskQuest);
        topics_.push_back(std::move(topic));
    }
    pushBack();
}

void DialogueDirector::buildLocationTopics() {
    topics_.clear();
    menu_ = DialogueMenu::Location;
    const TimeBand band = timeBandOf(secondOfDay_);
    std::int32_t index = 0;
    for (const TopicIdLabel& entry : kLocationTopics) {
        const std::vector<std::string> chain =
            toned(topicChain("location", entry.id, speaker_.family, attitude_, band));
        const std::string key(barks_.resolve(chain));
        if (!key.empty()) {
            Topic topic;
            topic.kind = TopicKind::Location;
            topic.label = std::string(entry.label);
            topic.barkKey = key;
            topic.arg = std::string(entry.id);
            topic.payload = index;
            topics_.push_back(std::move(topic));
        }
        ++index;
    }
    pushBack();
}

void DialogueDirector::buildThingTopics() {
    topics_.clear();
    menu_ = DialogueMenu::Thing;
    const TimeBand band = timeBandOf(secondOfDay_);
    std::int32_t index = 0;
    for (const TopicIdLabel& entry : kThingTopics) {
        const std::vector<std::string> chain =
            toned(topicChain("thing", entry.id, speaker_.family, attitude_, band));
        const std::string key(barks_.resolve(chain));
        if (!key.empty()) {
            Topic topic;
            topic.kind = TopicKind::Thing;
            topic.label = std::string(entry.label);
            topic.barkKey = key;
            topic.arg = std::string(entry.id);
            topic.payload = index;
            topics_.push_back(std::move(topic));
        }
        ++index;
    }
    pushBack();
}

void DialogueDirector::buildPersonTopics() {
    topics_.clear();
    menu_ = DialogueMenu::Person;

    // Their own business. #82: toned() lets a register colour WHICH TABLE
    // this comes out of -- the topic itself is offered to nearly anybody, so
    // this is content, not a gate.
    const std::string personalKey(barks_.resolve(toned(personalChain(speaker_.notableId))));
    if (!personalKey.empty()) {
        Topic topic;
        topic.kind = TopicKind::Personal;
        topic.label = "THEIR OWN BUSINESS";
        topic.barkKey = personalKey;
        topics_.push_back(std::move(topic));
    }

    // Every authored story this person is allowed to tell. Party first, then
    // whatever the rumor domains license -- and NOTHING else, which is the
    // social-topological gate the gazetteer requires. DELIBERATELY NOT
    // TONED: which micro-history somebody is licensed to repeat is a fact
    // about who they are, not about how nicely you asked.
    const std::vector<const History*> tellable = notables_.tellableBy(speaker_.notableId);
    for (const History* history : tellable) {
        if (history == nullptr) {
            continue;
        }
        // historyBarkKey() is the same gate personAvailable() applies before
        // ever promising this branch exists -- see its own note.
        const std::string key = historyBarkKey(*history);
        if (key.empty()) {
            continue;
        }
        const Notable* a = notables_.find(history->a);
        const Notable* b = notables_.find(history->b);
        Topic topic;
        topic.kind = TopicKind::History;
        // The ward's own short names, because a topic list is a menu and
        // "ASK ABOUT SERGEANT VESS AND MASTER VENN" does not fit in a
        // column that has to leave the middle of the screen alone.
        topic.label = upper(a->id) + " AND " + upper(b->id);
        topic.barkKey = key;
        topic.payload = static_cast<std::int32_t>(topics_.size());
        topics_.push_back(std::move(topic));
    }

    // What the ward is saying. VOICE LANE: in this trade's own mouth first
    // (rumor.<family>, a supplementary file) and the owner's generic gossip
    // table as the floor it always was, so a sailor's WHAT THE WARD SAYS is
    // the lanes and a keeper's is the dogs.
    if (const std::string key(barks_.resolve(rumorChain(speaker_.family))); !key.empty()) {
        Topic topic;
        topic.kind = TopicKind::WardTalk;
        topic.label = "WHAT THE WARD SAYS";
        topic.barkKey = key;
        topics_.push_back(std::move(topic));
    }

    pushBack();
}

void DialogueDirector::buildWorkTopics() {
    topics_.clear();
    menu_ = DialogueMenu::Work;

    // Shop talk, if they are good enough at anything to have any. #82: toned,
    // for the same reason THEIR OWN BUSINESS is -- how a master talks shop
    // with you is fair game for a register, whether the topic is offered at
    // all is not.
    const std::string key(
        barks_.resolve(toned(masteryChain(speaker_.skillId, speaker_.skillLevel))));
    if (!key.empty()) {
        const SkillTrack::Entry* entry = skills_.find(speaker_.skillId);
        Topic topic;
        topic.kind = TopicKind::Mastery;
        topic.label = upper(entry == nullptr ? speaker_.skillId : entry->displayName);
        topic.barkKey = key;
        topics_.push_back(std::move(topic));
    }

    pushBack();
}

void DialogueDirector::buildQuestTopics() {
    topics_.clear();
    menu_ = DialogueMenu::Quest;

    // THE VANISHED CLERK, mirrored from the root -- see the note on
    // buildTopics() itself for why this is a mirror and not a move.
    {
        const std::string key(barks_.resolve(vanishedClerkChain()));
        if (!key.empty()) {
            Topic topic;
            topic.kind = TopicKind::Quest;
            topic.label = "THE VANISHED CLERK";
            topic.barkKey = key;
            topics_.push_back(std::move(topic));
        }
    }

    // Any active Talk/Alms/Tally stage this speaker is the party to -- the
    // three StageKinds that are things you ASK rather than things you DO.
    // Oath/Teach/Forge stay exclusively at the root: signing on, being
    // taught and opening the bench are verbs, not conversation.
    for (const Questline& line : quests_.lines()) {
        if (journal_.done(line.id)) {
            continue;
        }
        const std::int32_t at = journal_.stage(line.id);
        if (at < 0 || static_cast<std::size_t>(at) >= line.stages.size()) {
            continue;
        }
        const QuestStage& stage = line.stages[static_cast<std::size_t>(at)];
        if (speaker_.notableId.empty() || stage.party != speaker_.notableId) {
            continue;
        }
        if (stage.kind != StageKind::Talk && stage.kind != StageKind::Alms &&
            stage.kind != StageKind::Tally) {
            continue;
        }
        Topic topic;
        topic.kind = TopicKind::QuestBeat;
        topic.payload = at;
        topic.arg = line.id;
        topic.barkKey = stage.barkKey;
        topic.label = stage.label;
        if (stage.kind == StageKind::Alms || stage.kind == StageKind::Tally) {
            // The count is on the label, so a player never has to guess how
            // much of a counted stage is behind them.
            topic.label += " (" + std::to_string(journal_.counter(line.id)) + "/" +
                           std::to_string(stage.count) + ")";
        }
        topics_.push_back(std::move(topic));
    }

    // ERRANDS A HUMAN CAN FINISH (2026-10-09). WHO NEEDS A HAND? -- on the
    // list while the board has an offer up that is not this speaker's own
    // (theirs is on their root list already, as TAKE). See
    // TopicKind::AskErrand.
    if (errandToName() != nullptr) {
        Topic topic;
        topic.kind = TopicKind::AskErrand;
        topic.label = "WHO NEEDS A HAND?";
        topics_.push_back(std::move(topic));
    }

    pushBack();
}

const RadiantObjective* DialogueDirector::errandToName() const {
    // Every offer up whose giver is not the one being asked, in board order
    // (ascending id); one of them by a pure draw of (speaker, day), so the
    // same person names the same errand all day and two people may name
    // different ones. Integer, unsigned, no stream draw: asking moves
    // nothing.
    const std::int32_t self = speakerWardId();
    std::vector<const RadiantObjective*> offers;
    for (const RadiantObjective& row : radiant_.objectives()) {
        if (row.state == RadiantState::Offered && row.giverActorId != self) {
            offers.push_back(&row);
        }
    }
    if (offers.empty()) {
        return nullptr;
    }
    const std::uint32_t mix = static_cast<std::uint32_t>(speaker_.actorId) * 2654435761u +
                              static_cast<std::uint32_t>(radiant_.day());
    return offers[mix % static_cast<std::uint32_t>(offers.size())];
}

void DialogueDirector::buildWaresTopics() {
    topics_.clear();
    menu_ = DialogueMenu::Wares;
    for (const CounterWare& ware : counter_.sells) {
        const std::int32_t price = counterPriceFor(ware.royals);
        Topic topic;
        topic.kind = TopicKind::BuyItem;
        if (ware.stock <= 0) {
            topic.label = ware.name + " (SOLD OUT)";
        } else {
            topic.label = ware.name + " x" + std::to_string(ware.stock) + " (" + coins(price) + ")";
        }
        topic.payload = price;
        topic.arg = ware.itemId;
        topics_.push_back(std::move(topic));
    }
    pushBack();
}

void DialogueDirector::buildPawnTopics() {
    topics_.clear();
    menu_ = DialogueMenu::Pawn;
    for (const CounterWare& ware : counter_.pawnable) {
        const std::int32_t rawWorth = ware.itemRoyals > 0 ? ware.itemRoyals : ware.royals;
        const SellQuote quote = counterSellQuoteFor(rawWorth, ware.stolen);
        Topic topic;
        topic.kind = TopicKind::SellItem;
        if (quote.refused()) {
            topic.label = ware.name + (ware.stolen ? " THEIRS (REFUSED)" : " (REFUSED)");
            topic.payload = 0;
        } else {
            topic.label = ware.name + (ware.stolen ? " THEIRS (" : " (") + coins(quote.offer) + ")";
            topic.payload = quote.offer;
        }
        topic.arg = ware.itemId;
        topics_.push_back(std::move(topic));
    }
    pushBack();
}

void DialogueDirector::rebuildCurrentLevel() {
    switch (menu_) {
        case DialogueMenu::Root:
            buildTopics();
            break;
        case DialogueMenu::Wares:
            // A shelf a keeper walked away from is no shelf: back to the root.
            if (counter_.keeps && counter_.atCounter) {
                buildWaresTopics();
            } else {
                buildTopics();
            }
            break;
        case DialogueMenu::Pawn:
            if (counter_.buys && counter_.atCounter) {
                buildPawnTopics();
            } else {
                buildTopics();
            }
            break;
        case DialogueMenu::Category:
            buildCategoryTopics();
            break;
        case DialogueMenu::Location:
            buildLocationTopics();
            break;
        case DialogueMenu::Person:
            buildPersonTopics();
            break;
        case DialogueMenu::Thing:
            buildThingTopics();
            break;
        case DialogueMenu::Work:
            buildWorkTopics();
            break;
        case DialogueMenu::Quest:
            buildQuestTopics();
            break;
    }
}

const ContractBroker* DialogueDirector::brokerFor(std::string_view notableId) const noexcept {
    if (notableId.empty() || contractRaws_ == nullptr) {
        return nullptr;
    }
    return contractRaws_->broker(notableId);
}

std::int32_t DialogueDirector::speakerWardId() const noexcept {
    if (speaker_.actorId < kWardSpeakerIdBase) {
        return -1;
    }
    return speaker_.actorId - kWardSpeakerIdBase;
}

bool DialogueDirector::wantsSanction() const noexcept {
    // THE MARK IS FOR THE TAKING, NOT FOR THE SACK. A priest signs before the
    // knife rather than after it, which is the only reading that a player can
    // actually act on: Father Maell keeps an evening hour and the rats do not
    // come out until he has gone home. It is also the more honest reading of
    // DECISIONS.md -- the Church "sanctions the redemption of a scalp", and a
    // sanction obtained afterwards would be an absolution.
    for (const Contract& row : board_.contracts()) {
        if (row.live() && row.needsSanction()) {
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------
// choosing
// ---------------------------------------------------------------------------

Reply DialogueDirector::reply(TopicKind kind, std::string line) {
    Reply out;
    out.ok = true;
    out.kind = kind;
    out.line = std::move(line);
    out.dispositionAfter = ledger_.dispositionOf(speaker_.actorId);
    out.attitude = attitudeFor(out.dispositionAfter);
    attitude_ = out.attitude;
    if (!out.line.empty()) {
        lastLine_ = out.line;
    }
    return out;
}

Reply DialogueDirector::choose(std::size_t index) {
    Reply out;
    if (!open_ || index >= topics_.size()) {
        return out;
    }
    const Topic topic = topics_[index];
    const std::int32_t before = ledger_.dispositionOf(speaker_.actorId);

    switch (topic.kind) {
        case TopicKind::Ask: {
            // #82 -- the door into the tree. Speaks nothing: lastLine_ stays
            // whatever it already was, exactly like Leave and Buy already do.
            out = reply(TopicKind::Ask, {});
            buildCategoryTopics();
            break;
        }
        case TopicKind::Category: {
            out = reply(TopicKind::Category, {});
            if (topic.arg == kAskLocation) {
                buildLocationTopics();
            } else if (topic.arg == kAskPerson) {
                buildPersonTopics();
            } else if (topic.arg == kAskThing) {
                buildThingTopics();
            } else if (topic.arg == kAskWork) {
                buildWorkTopics();
            } else if (topic.arg == kAskQuest) {
                buildQuestTopics();
            } else {
                // An unknown branch id is a bug elsewhere, not a crash here:
                // stand still on the category list rather than guess.
                buildCategoryTopics();
            }
            break;
        }
        case TopicKind::Back: {
            out = reply(TopicKind::Back, {});
            // One level up. Category steps back to the root; any of the five
            // leaves step back to the category list -- there is nowhere else
            // a Back topic can ever be standing.
            if (menu_ == DialogueMenu::Category || menu_ == DialogueMenu::Wares ||
                menu_ == DialogueMenu::Pawn) {
                buildTopics();
            } else {
                buildCategoryTopics();
            }
            break;
        }
        case TopicKind::Personal:
        case TopicKind::WardTalk:
        case TopicKind::History:
        case TopicKind::Quest:
        case TopicKind::Mastery:
        case TopicKind::Location:
        case TopicKind::Thing: {
            std::string line(barks_.line(topic.barkKey, rowIndexFor(topic.kind, topic.payload)));
            if (line.empty()) {
                line = "...";
            }
            // Hearing somebody out is worth a little -- and #82's dial says
            // HOW you heard them out. A polite ear rides the exact same talk
            // ceiling Listened always did; a flat one does not, and can cost
            // you standing you already had -- see SocialLedger::record's own
            // note on why the three split that way.
            recordDeed(toneListenDeed());
            out = reply(topic.kind, std::move(line));
            break;
        }
        case TopicKind::Trade: {
            HaggleTerms terms;
            terms.basePrice = topic.payload;
            terms.attitude = ledger_.attitudeOf(speaker_.actorId);
            terms.playerSkill = skills_.level(kHaggleSkill);
            terms.merchantSkill = speaker_.haggleSkill;
            terms.goods = speaker_.goods;
            // The same guild term the counter applies with no conversation
            // open, so arguing about a price cannot accidentally be a way to
            // escape the ladder you are or are not on.
            terms.guildPercent = guildPricePercent(standings_, speakerFaction());
            haggle_.open(terms);
            out = reply(TopicKind::Trade, std::string(goodsName(speaker_.goods)) + " IS " +
                                              coins(haggle_.asking()) + ". NAME YOUR NUMBER.");
            out.haggling = true;
            break;
        }
        case TopicKind::BuyDrinkFor: {
            if (playerCoin_ < topic.payload) {
                out = reply(TopicKind::BuyDrinkFor, "YOUR PURSE WILL NOT COVER IT.");
                out.ok = false;
                break;
            }
            recordDeed(Deed::BoughtDrink);
            // The Mission's night pot is counted here and nowhere else: alms is
            // a deed, not a topic, so the stage fills up while you are being
            // sociable and is turned in later.
            noteAlmsGiven();
            out = reply(TopicKind::BuyDrinkFor, upper(speaker_.name) + " TAKES THE DRINK.");
            out.report = true;
            out.coinDelta = -topic.payload;
            break;
        }
        case TopicKind::PickPocket: {
            const std::int32_t craft = skills_.level(kThieverySkill);
            // Deterministic, and skill against skill: no roll, because a roll
            // here would consume a draw the twin-run gate has to account for.
            const bool caught = craft < speaker_.awareness;
            // The hands are charged for the attempt by noteCrime, which is now
            // the one place a criminal act pays for itself. Caught or not.
            if (caught) {
                recordDeed(Deed::Robbed);
                out = reply(TopicKind::PickPocket,
                            upper(speaker_.name) + " CATCHES YOUR WRIST.");
                out.report = true;
                out.offence = true;
                out.closes = true;
                out.crime = Crime::Lift;
                out.criminal = true;
                close();
            } else {
                const std::int32_t lifted =
                    std::min(speaker_.purse, 1 + craft / 8 + speaker_.purse / 4);
                speaker_.purse -= lifted;
                // A purse carries something that is not coin, and that
                // something is what a fence is for.
                crimes_.takeLoot(1);
                out = reply(TopicKind::PickPocket,
                            "LIFTED " + coins(lifted) + " AND A TRINKET.");
                out.coinDelta = lifted;
                out.crime = Crime::Lift;
                out.criminal = true;
            }
            break;
        }
        case TopicKind::Buy: {
            out = reply(TopicKind::Buy, {});
            out.wantsPurchase = true;
            break;
        }
        case TopicKind::Fence: {
            const std::int32_t index = roofsIndex();
            if (!standings_.unlocked(index, "fence")) {
                // A cutpurse is not a fence. Refused in the roofs' own authored
                // voice, through the same chain every guild verb already uses.
                out = reply(TopicKind::Fence,
                            speak(factionChain("skyrunners", "blocked"), TopicKind::Fence, 0));
                if (out.line.empty()) {
                    out.line = "NOT TO YOU.";
                }
                out.ok = false;
                break;
            }
            if (crimes_.loot() <= 0) {
                out = reply(TopicKind::Fence, "YOU HAVE NOTHING TO SELL.");
                out.ok = false;
                break;
            }
            const std::int32_t rate =
                fenceRatePercent(standings_.rank(index), standings_.standing(index));
            const std::int32_t pieces = crimes_.loot();
            const std::int32_t paid = crimes_.sellLoot(pieces, rate);
            out = reply(TopicKind::Fence,
                        speak({std::string("crime.fence")}, TopicKind::Fence, rate));
            if (out.line.empty()) {
                out.line = "TAKEN.";
            }
            // PARENTHESES, NOT BRACKETS, HERE AND EVERYWHERE BELOW. The 4x6
            // font has glyphs for '(' and ')' and none for '[' and ']' -- see
            // the table in hud.cpp, which lists exactly the characters the
            // authored barks use. Every receipt in this file was framed in
            // brackets, so every one of them drew two holes in a line the
            // player reads on the same keypress that takes their money.
            out.line += " (" + std::to_string(pieces) + " AT " + std::to_string(rate) +
                        " PERCENT - " + coins(paid) + ")";
            out.coinDelta = paid;
            out.crime = Crime::Fence;
            out.criminal = true;
            break;
        }
        case TopicKind::TakeContract: {
            const ContractBroker* broker = brokerFor(speaker_.notableId);
            if (broker == nullptr) {
                out = reply(TopicKind::TakeContract, "NO WORK HERE.");
                out.ok = false;
                break;
            }
            if (topic.payload == kContractNothingPayload) {
                // #81. Willing, and empty -- see the note where this topic
                // was built. Answered out of contract.none, broker-first the
                // same way contract.take and contract.paid already are.
                out = reply(TopicKind::TakeContract,
                            speak({"contract.none." + broker->id, "contract.none"},
                                  TopicKind::TakeContract, 0));
                if (out.line.empty()) {
                    out.line = "NOTHING TONIGHT.";
                }
                out.ok = false;
                break;
            }
            if (topic.payload < 0 || !brokerWillTalk(*broker)) {
                // Asked, and brushed off. In the broker's own authored voice --
                // the topic exists so that being refused is a thing that
                // HAPPENS rather than a thing that is hidden.
                out = reply(TopicKind::TakeContract,
                            speak({"contract.blocked." + broker->id, "contract.blocked"},
                                  TopicKind::TakeContract, 0));
                if (out.line.empty()) {
                    out.line = "NOTHING FOR YOU.";
                }
                out.ok = false;
                break;
            }
            const TakeResult took = board_.take(topic.payload);
            const Contract* row = board_.find(topic.payload);
            if (took != TakeResult::Taken || row == nullptr) {
                out = reply(TopicKind::TakeContract,
                            speak({"contract.short"}, TopicKind::TakeContract, 0));
                if (out.line.empty() || took == TakeResult::HandsFull) {
                    out.line = "YOU ARE CARRYING ENOUGH ALREADY.";
                }
                out.ok = false;
                break;
            }
            out = reply(TopicKind::TakeContract,
                        speak({"contract.take." + broker->id, "contract.take"},
                              TopicKind::TakeContract, topic.payload));
            if (out.line.empty()) {
                out.line = "TAKEN.";
            }
            // The brief is the JOB, in the ward's own words, and it goes where
            // a questline's log line goes so the HUD and the journal need to
            // know nothing about contracts to show it.
            out.journalLine = row->brief;
            out.contractId = row->id;
            break;
        }
        case TopicKind::TurnIn: {
            const ContractBroker* broker = brokerFor(speaker_.notableId);
            const Contract* row = board_.find(topic.payload);
            if (broker == nullptr || row == nullptr) {
                out = reply(TopicKind::TurnIn, "NOT MY BUSINESS.");
                out.ok = false;
                break;
            }
            const Settlement settled = board_.turnIn(topic.payload, crimes_.stash(), board_.day());
            if (settled.result != TurnInResult::Paid) {
                const char* chain = settled.result == TurnInResult::Late ? "contract.late"
                                                                        : "contract.short";
                out = reply(TopicKind::TurnIn,
                            speak({std::string(chain)}, TopicKind::TurnIn, topic.payload));
                if (out.line.empty()) {
                    out.line = "NOT THE NUMBER.";
                }
                if (settled.result == TurnInResult::NeedsSanction) {
                    // Named out loud, because a player who cannot find the
                    // reason will assume the mechanic is broken.
                    out.line = "THE FLAME HAS NOT SIGNED FOR THESE.";
                }
                out.ok = false;
                out.contractId = topic.payload;
                break;
            }
            // Every unit of it goes through the same hands that carried it, and
            // the skill those hands use is the good's own -- fieldcraft for a
            // knife, mixtures for a jar, cracksmanship for somebody else's
            // plate. The Morrowind steer, applied to a trade.
            skills_.use(contrabandSkill(row->good), settled.unitsTaken);
            out = reply(TopicKind::TurnIn,
                        speak({"contract.paid." + broker->id, "contract.paid"},
                              TopicKind::TurnIn, topic.payload));
            if (out.line.empty()) {
                out.line = "COUNTED.";
            }
            out.line += " (" + coins(settled.pay) + ")";
            out.coinDelta = settled.pay;
            out.contractId = topic.payload;
            // Delivering work for a guild is a deed done to that guild, and it
            // is the ONLY way a contract moves standing -- through exactly the
            // faction ledger a bought drink moves.
            const std::int32_t guild = factions_->indexOf(broker->faction);
            if (guild >= 0) {
                standings_.addStanding(guild, 2 + settled.unitsTaken / 2);
            }
            break;
        }
        case TopicKind::Sanction: {
            const std::int32_t marked = board_.sanction();
            out = reply(TopicKind::Sanction,
                        speak({marked > 0 ? "contract.sanction" : "contract.sanction.refused"},
                              TopicKind::Sanction, marked));
            if (out.line.empty()) {
                out.line = marked > 0 ? "MARKED." : "NOTHING TO WEIGH.";
            }
            out.ok = marked > 0;
            // The Mission hears about it. A priest who signs for blood money is
            // a priest who has been given a reason to remember you.
            if (marked > 0) {
                const std::int32_t temple = factions_->indexOf("temple");
                if (temple >= 0) {
                    standings_.addStanding(temple, 1);
                }
            }
            break;
        }
        case TopicKind::TakeRadiant: {
            // RADIANT BUILD. The board's own verb behind the giver's own
            // topic. The speaker check is re-run at choose() the way every
            // gated topic's gate is: a list built one press ago is not an
            // authority on who is across the table now.
            const RadiantObjective* row = radiant_.find(topic.payload);
            if (row == nullptr || speakerWardId() != row->giverActorId) {
                out = reply(TopicKind::TakeRadiant, "NOT MINE TO GIVE.");
                out.ok = false;
                break;
            }
            const RadiantTakeResult took = radiant_.take(topic.payload);
            if (took != RadiantTakeResult::Taken) {
                // The same sentence a broker refuses a fourth job with --
                // three in hand is three in hand, whichever board they came
                // off.
                out = reply(TopicKind::TakeRadiant, "YOU ARE CARRYING ENOUGH ALREADY.");
                out.ok = false;
                break;
            }
            // radiant.take is a seam for a later content pass; today it
            // degrades to the broker's own authored acceptance, never to
            // silence.
            out = reply(TopicKind::TakeRadiant,
                        speak({"radiant.take", "contract.take"}, TopicKind::TakeRadiant,
                              topic.payload));
            if (out.line.empty()) {
                out.line = "TAKEN.";
            }
            // The brief is the JOB, in the ward's own words -- the identical
            // journal contract a broker's job rides out on.
            out.journalLine = row->brief;
            out.radiantId = row->id;
            break;
        }
        case TopicKind::Tone: {
            // THE TONE DIAL. One press, one turn; setTone rebuilds the list
            // the player is looking at, so an offer the new register opens
            // or shuts moves under the cursor at once. Said as a report --
            // it is what YOU did, not what they said.
            const Tone next = tone_ == Tone::Normal   ? Tone::Polite
                              : tone_ == Tone::Polite ? Tone::Blunt
                                                      : Tone::Normal;
            setTone(next);
            out = reply(TopicKind::Tone, next == Tone::Polite  ? "YOU MIND YOUR MANNERS."
                                         : next == Tone::Blunt ? "YOU DROP THE COURTESIES."
                                                               : "YOU SPEAK PLAINLY.");
            out.report = true;
            break;
        }
        case TopicKind::Wares: {
            // SHOPS. The shelf, as its own level -- or, away from the counter,
            // the keeper saying where it is.
            if (!counter_.atCounter) {
                out = reply(TopicKind::Wares, "NOT OUT HERE. COME BY " + upper(counter_.name) + ".");
                break;
            }
            out = reply(TopicKind::Wares, {});
            buildWaresTopics();
            break;
        }
        case TopicKind::Pawn: {
            if (!counter_.atCounter) {
                out = reply(TopicKind::Pawn, "NOT OUT HERE. COME BY " + upper(counter_.name) + ".");
                break;
            }
            out = reply(TopicKind::Pawn,
                        counter_.pawnable.empty() ? std::string("NOTHING ON YOU I WANT.")
                                                  : std::string());
            buildPawnTopics();
            break;
        }
        case TopicKind::BuyItem: {
            // An intent: the director knows the purse, the Kit's owner knows
            // whether the thing fits on you. The purse is asked here so the
            // refusal is the counter's own sentence.
            if (playerCoin_ < topic.payload) {
                out = reply(TopicKind::BuyItem, "YOUR PURSE WILL NOT COVER IT.");
                out.ok = false;
                break;
            }
            out = reply(TopicKind::BuyItem, {});
            out.itemId = topic.arg;
            out.itemPrice = topic.payload;
            break;
        }
        case TopicKind::SellItem: {
            if (topic.payload <= 0) {
                std::string reason = "I WON'T BUY THAT.";
                for (const CounterWare& ware : counter_.pawnable) {
                    if (ware.itemId == topic.arg) {
                        const std::int32_t rawWorth =
                            ware.itemRoyals > 0 ? ware.itemRoyals : ware.royals;
                        const SellQuote quote = counterSellQuoteFor(rawWorth, ware.stolen);
                        if (!quote.reason.empty()) {
                            reason = quote.reason;
                        }
                        break;
                    }
                }
                out = reply(TopicKind::SellItem, std::move(reason));
                out.ok = false;
                break;
            }
            out = reply(TopicKind::SellItem, {});
            out.itemId = topic.arg;
            out.itemPrice = topic.payload;
            break;
        }
        case TopicKind::AskErrand: {
            // ERRANDS A HUMAN CAN FINISH. Who wants what done, and where they
            // were when the board went up -- composed from the row's live
            // nouns, the journal rows' own vocabulary. Nothing moves.
            const RadiantObjective* row = errandToName();
            if (row == nullptr) {
                out = reply(TopicKind::AskErrand, "NOT THAT I HAVE HEARD. ASK AGAIN TOMORROW.");
                break;
            }
            std::string line = upper(row->giverName) + ", " +
                               upper(radiantPlacePhrase(row->giverPlace).at) +
                               ", WANTS SOMEBODY TO " + row->verb;
            if (row->isFetch()) {
                line += " " + std::to_string(row->units) + " " +
                        std::string(contrabandLabelFor(row->good, row->units));
            } else {
                line += " TO " + upper(row->targetName);
            }
            line += ".";
            out = reply(TopicKind::AskErrand, line);
            break;
        }
        case TopicKind::SettleRadiant: {
            const RadiantObjective* row = radiant_.find(topic.payload);
            if (row == nullptr) {
                out = reply(TopicKind::SettleRadiant, "NOT MY BUSINESS.");
                out.ok = false;
                break;
            }
            // The right party, re-checked at the press: a fetch settles with
            // its giver, a deliver with its target.
            const std::int32_t party = row->isFetch() ? row->giverActorId : row->targetActorId;
            if (speakerWardId() != party) {
                out = reply(TopicKind::SettleRadiant, "NOT MY BUSINESS.");
                out.ok = false;
                break;
            }
            const RadiantSettlement settled = row->isFetch()
                                                  ? radiant_.turnIn(topic.payload,
                                                                    crimes_.stash())
                                                  : radiant_.deliver(topic.payload);
            if (settled.result != RadiantTurnInResult::Paid) {
                out = reply(TopicKind::SettleRadiant,
                            speak({"contract.short"}, TopicKind::SettleRadiant, topic.payload));
                if (out.line.empty()) {
                    out.line = "NOT THE NUMBER.";
                }
                out.ok = false;
                out.radiantId = topic.payload;
                break;
            }
            if (row->isFetch()) {
                // Every unit through the same hands that carried it -- the
                // Morrowind steer, exactly as a contract pays it. A deliver
                // moves no goods, so it trains nothing; the walk was the work.
                skills_.use(contrabandSkill(row->good), settled.unitsTaken);
            }
            out = reply(TopicKind::SettleRadiant,
                        speak({"radiant.paid", "contract.paid"}, TopicKind::SettleRadiant,
                              topic.payload));
            if (out.line.empty()) {
                out.line = "COUNTED.";
            }
            out.line += " (" + coins(settled.pay) + ")";
            out.coinDelta = settled.pay;
            out.radiantId = topic.payload;
            // Deliberately NO standing moved: a contract's turn-in pays a
            // GUILD's ladder because the broker speaks for one; an errand's
            // giver is a person, and the coin across the table is the whole
            // of what was promised. Restraint stated rather than forgotten.
            break;
        }
        case TopicKind::ReadRoll: {
            // TIME-AND-TENURE BUILD. An intent and nothing more, exactly the
            // Buy contract: the director does not know what a ward is, so
            // whoever owns the roll (render::Session, which set the ground
            // context in the first place) composes the reading and fills in
            // the line. lastLine_ stays as it was, like Buy's.
            out = reply(TopicKind::ReadRoll, {});
            break;
        }
        case TopicKind::Petition: {
            // TIME-AND-TENURE BUILD. Same intent-only contract as ReadRoll
            // above. The topic only stood on a plot the roll read VACANT, but
            // nothing is promised here: Ward::petitionForCharge re-checks
            // tenure and purse itself, and its answer -- Done or any of the
            // refusals -- is the line the settlement writes back.
            out = reply(TopicKind::Petition, {});
            break;
        }
        case TopicKind::TakeWrit: {
            // EVICTION CASE. THE ONE SKILL CHECK IN THE BUILD THAT IS SAID
            // OUT LOUD. The gazetteer's law bans persuasion rolls from the
            // TRAIL; this is not the trail -- it is a hiring, the brief's own
            // "good skill in open hand" -- and it is deterministic: the live
            // SkillTrack read against a named bar, no draw, stated to the
            // player in the refusal with both numbers. Passing does not
            // spend anything; a player refused can train and return, and
            // the topic stands.
            const std::int32_t hand = skills_.level(kOpenHandSkill);
            if (hand < kEvictionOpenHandBar) {
                out = reply(TopicKind::TakeWrit,
                            "THE MEASURE IS OPEN HAND AT " +
                                std::to_string(kEvictionOpenHandBar) +
                                " OF THE HUNDRED. YOURS READS " + std::to_string(hand) +
                                ". THE FLAME DOES NOT HIRE HOPE.");
                out.ok = false;
                break;
            }
            // The speech is the priest's; the CASE is the session's -- an
            // ok reply of this kind is the intent the casebook's owner
            // settles, exactly ReadRoll's split. The one line of continuity
            // the design allows rides the flag the session set.
            std::string line = evictionQuietWork_
                                   ? "YOUR HANDS HAVE DONE THE MISSION'S QUIET WORK BEFORE. "
                                   : "";
            line +=
                "SERVE IT IN THE EVENING, ONCE THEY ARE HOME, AND NOTHING EDGED. "
                "A POOR FAMILY AND AN IMPOSSIBLE ASK. DO IT ANYWAY. "
                "ORDER KEPT IS WHY THE CITY IS SUFFERED TO STAND.";
            out = reply(TopicKind::TakeWrit, std::move(line));
            break;
        }
        case TopicKind::YieldWrit: {
            // EVICTION CASE. The disrupt path's settlement. WalkedOut is the
            // ledger's own price for a bargain struck and handed back -- a
            // REAL consequence through the deed table the whole ward already
            // runs on, not a bespoke penalty -- and the priest's regard
            // falls exactly as far as walking out on any other deal moves
            // anybody's. The session closes the book off this reply.
            recordDeed(Deed::WalkedOut);
            out = reply(TopicKind::YieldWrit,
                        "THEN IT FINDS HARDER HANDS, AND THE DOOR WILL LIKE THEM LESS. "
                        "THE MISSION REMEMBERS WHOSE NERVE WENT.");
            break;
        }
        case TopicKind::Rival: {
            // HE ANSWERS OUT OF THE OWNER'S OWN FILE, and which table depends
            // on what he has become since: a man who founded a house over your
            // body says a different thing from a man who has beaten you once.
            // The chain is most specific first, exactly like every other one.
            std::vector<std::string> chain;
            if (!speaker_.rivalHouse.empty()) {
                chain.push_back("nemesis.topic.house");
            }
            if (speaker_.rivalWins > 1) {
                chain.push_back("nemesis.topic.again");
            }
            chain.push_back("nemesis.topic");
            out = reply(TopicKind::Rival, speak(chain, TopicKind::Rival, speaker_.rivalWins));
            if (out.line.empty()) {
                out.line = "HE SAYS NOTHING. HE DOES NOT HAVE TO.";
            }
            // Talking to him does not make it better. A conversation is not an
            // apology and this one costs a point of what little is left.
            ledger_.record(speaker_.actorId, Deed::Spoke);
            break;
        }
        case TopicKind::Favour: {
            const std::int32_t index = factions_->indexOf(topic.arg);
            if (standings_.unlocked(index, "lair")) {
                // A brotherhood with a roost has somewhere to be for a week.
                // Heat to nothing and the paper with it.
                crimes_.lieLow();
                out = reply(TopicKind::Favour,
                            speak({std::string("crime.ground")}, TopicKind::Favour, index));
                if (out.line.empty()) {
                    out.line = "GONE TO GROUND.";
                }
            } else if (standings_.unlocked(index, "warrant")) {
                // A sergeant can lose his own file. What the ward SAW, it still
                // saw -- the heat stays exactly where it was.
                crimes_.quashWarrant();
                out = reply(TopicKind::Favour,
                            speak({std::string("crime.file")}, TopicKind::Favour, index));
                if (out.line.empty()) {
                    out.line = "THE FILE IS LOST.";
                }
            } else {
                out = reply(TopicKind::Favour,
                            speak(factionChain(topic.arg, "blocked"), TopicKind::Favour, index));
                if (out.line.empty()) {
                    out.line = "NOT SOMETHING YOU CAN ASK FOR.";
                }
                out.ok = false;
            }
            break;
        }
        case TopicKind::Lean: {
            // Deterministic, and NOT a roll: what leans on somebody is what
            // they know about you. The rung you hold on the roofs, what the
            // ward has heard, how hot you are and whether there is paper out on
            // your name -- against their own nerve, which is their streetwise.
            const std::int32_t index = roofsIndex();
            const std::int32_t nerve = speaker_.haggleSkill;
            const std::int32_t menace = standings_.rank(index) * 7 +
                                        std::max(0, -ledger_.reputation()) / 2 +
                                        crimes_.heat() / 8 + (crimes_.warrant() ? 6 : 0);
            recordDeed(Deed::Robbed);
            if (menace <= nerve) {
                out = reply(TopicKind::Lean,
                            upper(speaker_.name) + " LOOKS AT YOU AND WAITS. (" +
                                std::to_string(menace) + " AGAINST " + std::to_string(nerve) +
                                ")");
                out.report = true;
                out.offence = true;
                out.ok = false;
                out.crime = Crime::Extort;
                out.criminal = true;
                break;
            }
            const std::int32_t paid = 1 + speaker_.purse / 3;
            speaker_.purse -= paid;
            out = reply(TopicKind::Lean,
                        speak({std::string("crime.lean")}, TopicKind::Lean, menace));
            if (out.line.empty()) {
                out.line = "THEY PAY.";
            }
            out.line += " (" + coins(paid) + ")";
            out.coinDelta = paid;
            out.offence = true;
            out.crime = Crime::Extort;
            out.criminal = true;
            break;
        }
        case TopicKind::Leave: {
            // VOICE LANE: LEAVING IS A TRANSITION, NOT A CUT. The goodbye
            // rides the reply -- whoever owns the body voices it on the
            // street channel as the panel closes -- and it is composed
            // BEFORE close() empties the speaker. Nothing is recorded: a
            // goodbye is not a deed.
            out = reply(TopicKind::Leave, farewell(false));
            out.closes = true;
            close();
            break;
        }
        case TopicKind::Join: {
            // The oath and the sign-on are the same verb. When a questline owns
            // this beat, the line's own stage does the work -- standing, rung
            // and journal together -- and the plain path below is what every
            // guild without a written line uses.
            if (const Questline* line = quests_.find(topic.arg); line != nullptr) {
                out = completeStage(*line, topic.payload, TopicKind::Join);
                break;
            }
            const std::int32_t index = factions_->indexOf(topic.arg);
            const LadderResult verdict = standings_.join(index, skills_);
            const bool granted = verdict == LadderResult::Granted;
            out = reply(TopicKind::Join,
                        speak(factionChain(topic.arg, granted ? "join" : "blocked"),
                              TopicKind::Join, index));
            if (out.line.empty()) {
                out.line = upper(std::string(ladderResultName(verdict)));
            }
            out.ranked = granted;
            out.ok = granted;
            break;
        }
        case TopicKind::Advance: {
            const std::int32_t index = factions_->indexOf(topic.arg);
            const LadderResult verdict = standings_.advance(index, skills_);
            const bool granted = verdict == LadderResult::Granted;
            out = reply(TopicKind::Advance,
                        speak(factionChain(topic.arg, granted ? "rank" : "blocked"),
                              TopicKind::Advance, index));
            if (out.line.empty()) {
                out.line = upper(std::string(ladderResultName(verdict)));
            }
            out.ranked = granted;
            out.ok = granted;
            break;
        }
        case TopicKind::QuestBeat: {
            const Questline* line = quests_.find(topic.arg);
            if (line == nullptr || topic.payload < 0 ||
                static_cast<std::size_t>(topic.payload) >= line->stages.size()) {
                out = reply(TopicKind::QuestBeat, "...");
                out.ok = false;
                break;
            }
            const QuestStage& stage = line->stages[static_cast<std::size_t>(topic.payload)];
            const bool counted =
                stage.kind == StageKind::Alms || stage.kind == StageKind::Tally;
            if (counted && journal_.counter(line->id) < stage.count) {
                // Not enough of it done. He says the task again rather than
                // saying nothing, which is what a quest marker cannot do.
                std::string spoken(
                    barks_.line(stage.barkKey, rowIndexFor(TopicKind::QuestBeat, topic.payload)));
                if (spoken.empty()) {
                    spoken = "...";
                }
                out = reply(TopicKind::QuestBeat, std::move(spoken));
                out.ok = false;
                break;
            }
            out = completeStage(*line, topic.payload, TopicKind::QuestBeat);
            break;
        }
        case TopicKind::Learn: {
            const std::int32_t index = speakerFaction();
            if (!standings_.unlocked(index, "teaching")) {
                out = reply(TopicKind::Learn, speak(factionChain(speaker_.factionId, "blocked"),
                                                    TopicKind::Learn, 0));
                if (out.line.empty()) {
                    out.line = "NOT YET.";
                }
                out.ok = false;
                break;
            }
            // WHAT he teaches comes out of the raws and nowhere else, gated by
            // the authored minLevel -- the literacy tier of L2472, not a roll.
            const std::int32_t level = skills_.level(kCraftingSkill);
            const Spell* pick = nullptr;
            for (const Spell* candidate : spellbook_.teachableAt(kCraftingSkill, level)) {
                if (candidate != nullptr && !grimoire_.knows(candidate->id)) {
                    pick = candidate;
                    break;
                }
            }
            if (pick == nullptr) {
                out = reply(TopicKind::Learn,
                            speak({std::string("teaching.beyond")}, TopicKind::Learn, level));
                if (out.line.empty()) {
                    out.line = "NOTHING MORE TONIGHT.";
                }
                out.ok = false;
                break;
            }
            grimoire_.learn(*pick);
            skills_.use(kCraftingSkill, 2);
            if (const Questline* line = quests_.find(topic.arg); line != nullptr) {
                out = completeStage(*line, topic.payload, TopicKind::Learn);
            } else {
                out = reply(TopicKind::Learn,
                            speak({std::string("teaching.taken")}, TopicKind::Learn, level));
            }
            if (out.line.empty()) {
                out.line = "LEARNED.";
            }
            // The authored voice, then a note of WHAT was handed over. The
            // parentheses are menu furniture and read as one.
            out.line += " (" + upper(pick->displayName) + ")";
            break;
        }
        case TopicKind::Keyword: {
            return askTopic(topic.arg, elapsedTurn_);
        }
        case TopicKind::Forge: {
            const std::int32_t index = speakerFaction();
            if (!standings_.unlocked(index, "forge")) {
                out = reply(TopicKind::Forge, speak(factionChain(speaker_.factionId, "blocked"),
                                                    TopicKind::Forge, 0));
                if (out.line.empty()) {
                    out.line = std::string(forgeErrorReason(ForgeError::BeyondRank));
                }
                out.ok = false;
                break;
            }
            bench_.reset();
            bench_.active = true;
            forgeQuestId_ = topic.arg;
            forgeStage_ = topic.payload;
            out = reply(TopicKind::Forge, speak({std::string("forge.opened")}, TopicKind::Forge, 0));
            if (out.line.empty()) {
                out.line = "COMPOSE.";
            }
            out.forging = true;
            break;
        }
    }

    // The list the player is looking at has just changed: a rung climbed
    // removes the topic that climbed it and a stage finished offers the next
    // one. Rebuilt for exactly the kinds that can move it, and never after a
    // Leave, which has already closed the conversation. #82: rebuilds
    // whichever level menu_ names rather than always the root -- QuestBeat is
    // reachable both at the root and from the tree's QUEST branch (see the
    // note on buildTopics()), and each has to refresh the list it is
    // ACTUALLY showing, not the one it always used to be the only one of.
    // Ask/Category/Back already rebuilt the level they moved to, above, so
    // they are deliberately not repeated here.
    switch (topic.kind) {
        case TopicKind::Join:
        case TopicKind::Advance:
        case TopicKind::QuestBeat:
        case TopicKind::Learn:
        case TopicKind::Forge:
        case TopicKind::Fence:
        case TopicKind::Lean:
        case TopicKind::Favour:
        // S6: taking a job moves it off the offered list and onto the waiting
        // one, handing one in takes it off both, and a priest's mark changes
        // whether a waiting one can be paid at all. All three change what the
        // list should say, so all three rebuild it.
        case TopicKind::TakeContract:
        case TopicKind::TurnIn:
        case TopicKind::Sanction:
        // RADIANT BUILD: the same three sentences, for the other board --
        // taking an errand moves it off the offered list, settling one takes
        // its row away, so both rebuild what the player is looking at.
        case TopicKind::TakeRadiant:
        case TopicKind::SettleRadiant:
            if (open_) {
                rebuildCurrentLevel();
            }
            break;
        default:
            break;
    }

    out.dispositionBefore = before;
    return out;
}

// ---------------------------------------------------------------------------
// questlines
// ---------------------------------------------------------------------------

void DialogueDirector::noteAlmsGiven() {
    noteTally("drinks");
}

void DialogueDirector::noteTally(std::string_view counter) {
    if (counter.empty()) {
        return;
    }
    for (const Questline& line : quests_.lines()) {
        if (!journal_.started(line.id) || journal_.done(line.id)) {
            continue;
        }
        const std::int32_t at = journal_.stage(line.id);
        if (at < 0 || static_cast<std::size_t>(at) >= line.stages.size()) {
            continue;
        }
        const QuestStage& stage = line.stages[static_cast<std::size_t>(at)];
        if (stage.kind != StageKind::Alms && stage.kind != StageKind::Tally) {
            continue;
        }
        if (stage.counter != counter) {
            continue;
        }
        journal_.bumpCounter(line.id, 1);
    }
}

std::int32_t DialogueDirector::roofsIndex() const noexcept {
    return factions_->indexOf("skyrunners");
}

void DialogueDirector::noteCrime(Crime crime, bool witnessed) {
    crimes_.commit(crime, witnessed);
    noteTally(crimeTally(crime));
    // The roofs warm to it and, through the mirror ranks.json declares, the
    // garrison cools by half. This is the only thing in the build that MOVES a
    // faction number without a conversation, which is what makes the mirror
    // something the player can feel rather than a note in a JSON file.
    standings_.addStanding(roofsIndex(), crimeStanding(crime));
    const std::string_view skill = crimeSkill(crime);
    if (!skill.empty()) {
        skills_.use(skill, witnessed ? 1 : 2);
    }
}

Reply DialogueDirector::completeStage(const Questline& line, std::int32_t stageIndex,
                                      TopicKind kind) {
    if (stageIndex < 0 || static_cast<std::size_t>(stageIndex) >= line.stages.size()) {
        Reply out = reply(kind, "...");
        out.ok = false;
        return out;
    }
    const QuestStage& stage = line.stages[static_cast<std::size_t>(stageIndex)];
    const std::int32_t index = factions_->indexOf(line.faction);

    // Standing FIRST, then the rung. A line that hands you a rung is handing
    // you what the standing it just paid you has bought -- so the ladder's own
    // requirement is still what decides it, and the oath is refused out loud if
    // the ladder says no.
    if (stage.standing != 0) {
        standings_.addStanding(index, stage.standing);
    }
    bool ranked = false;
    if (stage.grantsRank > 0) {
        const LadderResult verdict = standings_.isMember(index) ? standings_.advance(index, skills_)
                                                                : standings_.join(index, skills_);
        if (verdict != LadderResult::Granted && verdict != LadderResult::AlreadyThere) {
            Reply refused =
                reply(kind, speak(factionChain(line.faction, "blocked"), kind, stageIndex));
            if (refused.line.empty()) {
                refused.line = upper(std::string(ladderResultName(verdict)));
            }
            refused.ok = false;
            return refused;
        }
        ranked = verdict == LadderResult::Granted;
    }

    std::string spoken(barks_.line(stage.barkKey, rowIndexFor(kind, stageIndex)));
    if (spoken.empty()) {
        spoken = "...";
    }
    journal_.start(line.id);
    journal_.advance(line);
    Reply out = reply(kind, std::move(spoken));
    out.ranked = ranked;
    out.journalLine = stage.log;
    return out;
}

// ---------------------------------------------------------------------------
// the workbench
// ---------------------------------------------------------------------------

void DialogueDirector::moveForgeField(std::int32_t delta) {
    if (open_ && bench_.active) {
        bench_.moveField(delta);
    }
}

void DialogueDirector::adjustForge(std::int32_t delta) {
    if (open_ && bench_.active) {
        bench_.adjust(delta);
    }
}

Reply DialogueDirector::commitForge() {
    if (!open_ || !bench_.active) {
        return Reply{};
    }
    const std::int32_t before = ledger_.dispositionOf(speaker_.actorId);
    const ForgeResult result = forgeSpell(bench_.request(), skills_.level(kCraftingSkill));
    if (!result.ok) {
        // Refused OUT LOUD, in the priest's own authored voice -- and the bench
        // stays open, so a refusal is a lesson rather than a dead end.
        //
        // WHAT USED TO BE HERE was the ForgeError's own identifier, upper-cased
        // and bracketed onto the end: "HEAT AND TUNING ARE HELD, NOT DELIVERED.
        // [HELD AXIS NEEDS A HOLD]". That is the same sentence twice, once as
        // the priest says it and once as the enum spells it, and the second
        // copy is the machine's name for the fault rather than anybody's word
        // for it. forgeErrorReason is the player's answer and is authored for
        // all thirteen refusals; forgeErrorName stays where it belongs, in
        // diagnostics and in the cases that assert on it.
        Reply out = reply(TopicKind::Forge,
                          speak({std::string("forge.refused")}, TopicKind::Forge,
                                static_cast<std::int32_t>(result.error)));
        if (out.line.empty()) {
            out.line = std::string(forgeErrorReason(result.error));
        }
        out.ok = false;
        out.forging = true;
        out.dispositionBefore = before;
        return out;
    }
    grimoire_.inscribe(result.spell);
    skills_.use(kCraftingSkill, 3);
    const std::string questId = forgeQuestId_;
    const std::int32_t stageIndex = forgeStage_;
    bench_.reset();
    forgeQuestId_.clear();

    Reply out;
    if (const Questline* line = quests_.find(questId); line != nullptr) {
        out = completeStage(*line, stageIndex, TopicKind::Forge);
    } else {
        out = reply(TopicKind::Forge,
                    speak({std::string("forge.struck")}, TopicKind::Forge, result.difficulty));
    }
    if (out.line.empty()) {
        out.line = "MADE.";
    }
    out.line += " (COST " + std::to_string(result.difficulty) + ")";
    out.dispositionBefore = before;
    if (open_) {
        buildTopics();
    }
    return out;
}

Reply DialogueDirector::endForge() {
    if (!open_ || !bench_.active) {
        return Reply{};
    }
    bench_.reset();
    forgeQuestId_.clear();
    return reply(TopicKind::Forge, "TOOLS DOWN.");
}

// ---------------------------------------------------------------------------
// haggling
// ---------------------------------------------------------------------------

Reply DialogueDirector::openItemHaggle(bool buying, std::string_view itemId,
                                       std::string_view itemName, std::int32_t basePrice,
                                       std::int32_t maxSellPrice) {
    if (!open_ || itemId.empty() || basePrice <= 0) {
        return Reply{};
    }
    pendingItemHaggle_ = false;
    pendingHaggleEffort_ = 0;
    HaggleTerms terms;
    terms.basePrice = basePrice;
    terms.attitude = ledger_.attitudeOf(speaker_.actorId);
    terms.playerSkill = skills_.level(kHaggleSkill);
    terms.merchantSkill = speaker_.haggleSkill;
    terms.goods = buying ? Goods::BuyItem : Goods::SellItem;
    terms.guildPercent = guildPricePercent(standings_, speakerFaction());
    if (!buying && maxSellPrice > 0) {
        terms.maxSellReserve = maxSellPrice;
    }
    haggle_.open(terms);
    haggleItemId_ = std::string(itemId);
    haggleItemName_ = std::string(itemName.empty() ? itemId : itemName);
    Reply out = reply(
        TopicKind::Trade,
        buying ? (haggleItemName_ + " IS " + coins(haggle_.asking()) + ". NAME YOUR NUMBER.")
               : ("I'LL GIVE " + coins(haggle_.asking()) + " FOR THE " + haggleItemName_ +
                  ". NAME YOUR NUMBER."));
    out.haggling = true;
    lastLine_ = out.line;
    return out;
}

HaggleTerms DialogueDirector::itemHaggleTerms(bool buying, std::int32_t basePrice,
                                              std::int32_t maxSellPrice) const noexcept {
    HaggleTerms terms;
    terms.basePrice = std::max(1, basePrice);
    terms.attitude = ledger_.attitudeOf(speaker_.actorId);
    terms.playerSkill = skills_.level(kHaggleSkill);
    terms.merchantSkill = speaker_.haggleSkill;
    terms.goods = buying ? Goods::BuyItem : Goods::SellItem;
    terms.guildPercent = guildPricePercent(standings_, speakerFaction());
    if (!buying && maxSellPrice > 0) {
        terms.maxSellReserve = maxSellPrice;
    }
    return terms;
}

Reply DialogueDirector::strikeSlid(bool buying, std::string_view itemId,
                                   std::string_view itemName, std::int32_t basePrice,
                                   std::int32_t maxSellPrice, std::int32_t slider) {
    if (!open_ || itemId.empty() || basePrice <= 0) {
        return Reply{};
    }
    pendingItemHaggle_ = false;
    pendingHaggleEffort_ = 0;
    const HaggleTerms terms = itemHaggleTerms(buying, basePrice, maxSellPrice);
    const SlideVerdict verdict = slideVerdict(terms, slider);
    const std::string name(itemName.empty() ? itemId : itemName);
    if (!verdict.struck) {
        // Not a deed: the keeper names where they stop, which the slider's
        // own reach mark already showed. Nothing moves on either side.
        Reply out = reply(TopicKind::Trade,
                          verdict.reach <= 0
                              ? std::string("NOT A COPPER OFF. TAKE IT OR LEAVE IT.")
                              : "NOT THAT FAR. " + std::to_string(verdict.reach) +
                                    " IN A HUNDRED, NO MORE.");
        out.ok = false;
        return out;
    }
    pendingItemHaggle_ = true;
    pendingHaggleDeed_ = verdict.deed;
    pendingHaggleEffort_ = verdict.effort;
    Reply out = reply(buying ? TopicKind::BuyItem : TopicKind::SellItem,
                      "DONE - " + coins(verdict.price) + " FOR THE " + name + ".");
    out.itemId = std::string(itemId);
    out.itemPrice = verdict.price;
    out.coinDelta = 0;
    return out;
}

void DialogueDirector::confirmItemHaggle(bool settled) {
    if (!pendingItemHaggle_) {
        return;
    }
    const Deed deed = pendingHaggleDeed_;
    const std::int32_t effort = pendingHaggleEffort_;
    pendingItemHaggle_ = false;
    pendingHaggleEffort_ = 0;
    if (!settled || !open_) {
        return;
    }
    recordDeed(deed);
    if (effort > 0) {
        skills_.use(kHaggleSkill, effort);
    }
}

Reply DialogueDirector::settleHaggle(HaggleOutcome outcome) {
    const std::int32_t before = ledger_.dispositionOf(speaker_.actorId);
    const Goods goods = haggle_.terms().goods;
    Reply out;
    switch (outcome) {
        case HaggleOutcome::Idle:
            return out;
        case HaggleOutcome::Struck: {
            if (goods == Goods::BuyItem || goods == Goods::SellItem) {
                // Hold the deed and Streetwise XP until the caller settles coin,
                // load, and keeper purse (confirmItemHaggle), so a failed buy or
                // short keeper purse cannot farm free Streetwise XP.
                pendingItemHaggle_ = true;
                pendingHaggleDeed_ = haggle_.lastDeed();
                pendingHaggleEffort_ = haggle_.lastSkillEffort();
                const TopicKind kind =
                    goods == Goods::BuyItem ? TopicKind::BuyItem : TopicKind::SellItem;
                out = reply(kind, "DONE - " + coins(haggle_.settledPrice()) + ".");
                out.itemId = haggleItemId_;
                out.itemPrice = haggle_.settledPrice();
                out.coinDelta = 0;
                haggleItemId_.clear();
                haggleItemName_.clear();
            } else {
                recordDeed(haggle_.lastDeed());
                if (haggle_.lastSkillEffort() > 0) {
                    skills_.use(kHaggleSkill, haggle_.lastSkillEffort());
                }
                out = reply(TopicKind::Trade, "DONE - " + coins(haggle_.settledPrice()) + ".");
                out.coinDelta = -haggle_.settledPrice();
            }
            break;
        }
        case HaggleOutcome::Countered:
            out = reply(TopicKind::Trade, "CALL IT " + coins(haggle_.asking()) + ".");
            out.haggling = true;
            break;
        case HaggleOutcome::Insulted:
            recordDeed(Deed::Lowballed);
            out = reply(TopicKind::Trade, "THAT IS NOT AN OFFER. " + coins(haggle_.asking()) + ".");
            out.haggling = true;
            break;
        case HaggleOutcome::Refused:
            recordDeed(haggle_.lastDeed());
            haggleItemId_.clear();
            haggleItemName_.clear();
            out = reply(TopicKind::Trade, "WE ARE DONE TALKING PRICE.");
            break;
        case HaggleOutcome::WalkedOut:
            recordDeed(Deed::WalkedOut);
            haggleItemId_.clear();
            haggleItemName_.clear();
            out = reply(TopicKind::Trade, "SUIT YOURSELF.");
            break;
        case HaggleOutcome::Open:
            out = reply(TopicKind::Trade, coins(haggle_.asking()) + ".");
            out.haggling = true;
            break;
    }
    out.dispositionBefore = before;
    return out;
}

Reply DialogueDirector::offerPrice(std::int32_t coinsOffered) {
    if (!open_ || !haggle_.active()) {
        return Reply{};
    }
    return settleHaggle(haggle_.offer(coinsOffered));
}

Reply DialogueDirector::takeAsking() {
    if (!open_ || !haggle_.active()) {
        return Reply{};
    }
    return settleHaggle(haggle_.takeAsking());
}

Reply DialogueDirector::endHaggle() {
    if (!open_ || !haggle_.active()) {
        return Reply{};
    }
    return settleHaggle(haggle_.walkAway());
}

// ---------------------------------------------------------------------------
// hashing
// ---------------------------------------------------------------------------

void DialogueDirector::hashInto(HashSink& sink) const {
    ledger_.hashInto(sink);
    skills_.hashInto(sink);
    haggle_.hashInto(sink);
    // S4: membership, rank, every faction's standing and its influence over the
    // ward; where every authored line has got to; what the player has been
    // taught and what they composed; and a half-finished composition on the
    // bench. All of it is simulation state, so all of it is in the hash -- a
    // guild the twin-run gate could not see would be a guild the gate does not
    // protect, and influence reaches out and changes prices.
    standings_.hashInto(sink);
    journal_.hashInto(sink);
    grimoire_.hashInto(sink);
    // S5. What the player has taken, what they are carrying and what the Watch
    // has heard. Heat reaches out and changes how the ward behaves, so two runs
    // that disagreed about it would be two different games.
    crimes_.hashInto(sink);
    // S6. Tonight's work, what has been taken off it, and what it has paid.
    // A board is regenerable from (day, seed, standings) and WHICH JOBS WERE
    // TAKEN is not, so it is state and it is hashed.
    board_.hashInto(sink);
    // RADIANT BUILD. The ward's own errands under the identical sentence --
    // and MORE so: a radiant board is not even regenerable without the ward
    // it was generated against, so its rows are state twice over.
    //
    // DELIBERATE STRUCTURE CHANGE to the live world hash, stated rather than
    // discovered, exactly the S13 shape: the pinned codec goldens
    // (test_world_hash.cpp) hash fixed byte specs, not this struct, so
    // nothing pinned moves; the twin-run and cross-toolchain gates compare
    // live runs of THIS shape against itself; and the baked-map world-hash
    // fingerprint registers no tavern and no director, so it is untouched.
    radiant_.hashInto(sink);
    bench_.hashInto(sink);
    sink.put_byte(open_ ? 1U : 0U);
    sink.put_int(static_cast<std::uint32_t>(speaker_.actorId));
    sink.put_int(static_cast<std::uint32_t>(speaker_.purse));
    sink.put_int(static_cast<std::uint32_t>(conversations_));
    sink.put_int(static_cast<std::uint32_t>(talkIndex_));
    sink.put_byte(static_cast<std::uint32_t>(attitude_));
    // #82. The dialled register is an INPUT, like a topic index or a haggle
    // offer, and it moves what gets said and what gets shown -- a twin run
    // that disagreed about it after an identical scripted setTone() would be
    // a twin run the gate ought to catch, so it goes in the hash the same as
    // every other choice a run makes.
    sink.put_byte(static_cast<std::uint32_t>(tone_));
    // #82. Which level of the TELL ME ABOUT tree is on screen. Fully derived
    // from the choose() sequence already hashed above, but so is topics_.size()
    // right below it, and the same reasoning applies: a twin run that agreed
    // on every choice made and still disagreed about which list it was
    // looking at is exactly the class of bug this hash exists to catch.
    sink.put_byte(static_cast<std::uint32_t>(menu_));
    sink.put_int(static_cast<std::uint32_t>(topics_.size()));
    // PHASE 12a: conditional fold -- emits 0 bytes when no topics are learned,
    // leaving zero-talk twin-gate baselines byte-identical to Phase 11.
    learnedTopics_.hashInto(sink);
    // PHASE 13: the same conditional shape -- nothing while nobody has been
    // asked a keyword topic, so the twin workloads hash as they did.
    journalLog_.hashInto(sink);
}

std::vector<std::string> DialogueDirector::learnFromLead(std::string_view leadId,
                                                         std::int32_t simTurn) {
    std::vector<std::string> added;
    if (topicCatalog_ == nullptr || leadId.empty()) {
        return added;
    }
    for (const DialogueTopicDef* def : topicCatalog_->topicsForLead(leadId)) {
        if (def != nullptr &&
            learnedTopics_.learn(def->id, simTurn, -1, "CASEBOOK", LearnedSource::Notes)) {
            added.push_back(def->id);
        }
    }
    if (!added.empty() && open_) {
        rebuildCurrentLevel();
    }
    return added;
}

std::vector<std::string> DialogueDirector::learnFromLetter(std::string_view letterId,
                                                           std::int32_t simTurn) {
    std::vector<std::string> added;
    if (topicCatalog_ == nullptr || letterId.empty()) {
        return added;
    }
    for (const DialogueTopicDef* def : topicCatalog_->topicsForLetter(letterId)) {
        if (def != nullptr &&
            learnedTopics_.learn(def->id, simTurn, -1, "LETTER", LearnedSource::Letter)) {
            added.push_back(def->id);
        }
    }
    if (!added.empty() && open_) {
        rebuildCurrentLevel();
    }
    return added;
}

Reply DialogueDirector::askTopic(std::string_view topicId, std::int32_t simTurn) {
    if (!open_ || speaker_.beast || topicCatalog_ == nullptr) {
        return Reply{};
    }
    const DialogueTopicDef* def = topicCatalog_->find(topicId);
    if (def == nullptr) {
        return Reply{};
    }
    const Attitude ledgerAtt = ledger_.attitudeOf(speaker_.actorId);
    const Attitude effectiveAtt = toneAttitude();
    const ResolvedTopicAnswer resolved =
        topicCatalog_->resolveAnswer(speaker_, ledgerAtt, effectiveAtt, tone_, topicId, notables_);
    if (resolved.tier == TopicAnswerTier::None) {
        return Reply{};
    }
    const bool wasNew = learnedTopics_.isNew(topicId);
    learnedTopics_.markSeen(topicId);
    // PHASE 13: the journal keeps what was said, refusals included.
    {
        JournalLogRow row;
        row.turn = simTurn;
        row.actorId = speaker_.actorId;
        row.speakerName = speaker_.name;
        row.topicId = def->id;
        row.tier = resolved.tier;
        row.text = resolved.rawText;
        row.siteX = speakerSiteX_;
        row.siteY = speakerSiteY_;
        row.siteBand = speakerSiteBand_;
        (void)journalLog_.record(std::move(row));
    }
    const std::string displayText =
        resolved.parsed.valid ? resolved.parsed.plainText : resolved.rawText;
    if (resolved.tier != TopicAnswerTier::Deflection) {
        recordDeed(toneListenDeed());
    }
    Reply out = reply(TopicKind::Keyword, displayText);
    out.rawLine = resolved.rawText;
    out.answerTier = resolved.tier;
    out.matchedTopicId = std::string(topicId);
    out.keywords = resolved.parsed.spans;
    for (const std::string& taught : resolved.teaches) {
        if (topicCatalog_->find(taught) != nullptr &&
            learnedTopics_.learn(taught, simTurn, speaker_.actorId, speaker_.name,
                                 LearnedSource::Reply)) {
            out.newlyLearnedTopics.push_back(taught);
        }
    }
    if (wasNew || !out.newlyLearnedTopics.empty()) {
        rebuildCurrentLevel();
    }
    return out;
}

}  // namespace granadad::sim
