// The deeper talk (godot/game/talk.gd, talk_panel.gd, social.gd, journal.gd).
//
// What the old build's DialogueDirector did past the keyword list, played off
// the director itself so the lines and the numbers are its own: the "tell me
// about" tree (a place, a person, a thing, their work, a quest -- and under a
// person every feud they're party to or licensed to repeat, and what the ward
// says), standing somebody a drink, the tone dial and what it does to the
// gates and the lines, the greeting and the goodbye by what they think of
// you, a keyword answer by faction and attitude when nobody wrote one of
// their own, and the brush-off by attitude and tone.
//
// Under all of it, the social ledger (social.hpp): what everybody you've
// dealt with remembers of you, and what the ward as a whole has heard. And
// the journal (journal_index.hpp): every keyword ask, what you learned off
// whom, and the index built from it.
//
// Godot has nobody with an actor id, so a person is named by a key the script
// makes (game/ward.gd's key_of: the notable's id, or the cell and the body's
// name), and the id is that key hashed. The same key's the same person in
// every cell and every save.
//
// The director's read off the raws once a run (it's a lot of files) and each
// cell gets a copy. Its own standings, crimes and skills aren't the ones the
// rest of the glue keeps -- only the ledger, the learned topics, the journal
// and the tone are read off it, and only they're kept.
//
// No strings out of here: a line comes back as codes, a byte each.

#include <algorithm>
#include <filesystem>
#include <map>
#include <mutex>

#include "gdext_common.hpp"
#include "granadad/sim/dialogue.hpp"
#include "granadad/sim/journal_index.hpp"
#include "granadad/sim/social.hpp"

namespace granadad::gdext {
namespace {

// dialogue.cpp's kToneGateShift: how far POLITE and BLUNT move the momentary
// standing a gate reads. It's file-local there, so it's said again here.
constexpr std::int32_t kToneShift = 15;

struct TalkPart : Part {
    sim::DialogueDirector director;
    bool loaded = false;
    std::string reply;          // the last thing a pick said
    sim::Reply last;            // and the rest of it
};

void codesRet(GDExtensionTypePtr ret, std::string_view text) {
    std::vector<std::int64_t> codes;
    codes.reserve(text.size());
    for (const char c : text) {
        codes.push_back(static_cast<unsigned char>(c));
    }
    intsOut(ret, codes);
}

// A person by the script's key. FNV-1a, kept positive and off zero.
std::int32_t actorOf(std::string_view key) {
    std::uint32_t h = 2166136261U;
    for (const char c : key) {
        h = (h ^ static_cast<unsigned char>(c)) * 16777619U;
    }
    return static_cast<std::int32_t>((h & 0x3FFFFFFFU) + 1U);
}

sim::JobFamily familyOf(std::string_view job) {
    const std::string_view prefix = job.substr(0, job.find('.'));
    for (std::size_t i = 0; i < sim::kJobFamilyCount; ++i) {
        const auto f = static_cast<sim::JobFamily>(i);
        if (sim::jobFamilyKey(f) == prefix) {
            return f;
        }
    }
    return sim::JobFamily::Serf;
}

// The raws, read the once a run, by the folder they were read from.
const sim::DialogueDirector& loadedOnce(const std::string& dir) {
    static std::mutex lock;
    static std::map<std::string, sim::DialogueDirector> read;
    const std::lock_guard<std::mutex> hold(lock);
    auto at = read.find(dir);
    if (at == read.end()) {
        at = read.emplace(dir, sim::DialogueDirector::load(std::filesystem::path(dir))).first;
    }
    return at->second;
}

// talk_load(content_dir) -> [notables, histories, topics]. A fresh ledger, a
// fresh journal, the tone at NORMAL.
void talkLoad(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    TalkPart& t = s.part<TalkPart>();
    t.director = loadedOnce(std::string(textArg(args, 0)));
    t.loaded = t.director.notables().loaded();
    intsRet(ret, {static_cast<std::int64_t>(t.director.notables().notables().size()),
                  static_cast<std::int64_t>(t.director.notables().histories().size()),
                  static_cast<std::int64_t>(t.director.topicCatalog().size())});
}

sim::Speaker speakerFrom(const TalkPart& t, std::string_view key, std::string_view name,
                         std::string_view notable, std::string_view job, const Sim& s) {
    sim::Speaker sp;
    sp.actorId = actorOf(key);
    sp.name = std::string(name.empty() ? std::string_view("Somebody") : name);
    sp.notableId = std::string(notable);
    sp.family = familyOf(job);
    if (const sim::Notable* n = t.director.notables().find(notable); n != nullptr) {
        sp.epithet = n->epithet;
        sp.skillId = std::string(n->bestSkill());
        sp.skillLevel = n->bestSkillLevel();
        sp.haggleSkill = n->skillLevel(sim::kHaggleSkill);
        sp.awareness = sp.haggleSkill;
    }
    // The guild that claims the trade, off the same factions.json the
    // standings read: a faction answer is theirs.
    const sim::FactionRegistry& reg = t.director.factions();
    if (const sim::Faction* f = reg.at(reg.factionForJobPrefix(sim::jobFamilyKey(sp.family)));
        f != nullptr) {
        sp.factionId = f->id;
    }
    (void)s;
    return sp;
}

// talk_open(key, name, notable, job, second_of_day, coin)
//   -> [attitude, disposition, tree, drink, talks]
// Somebody's turned to you. The director opens on them (a conversation's
// worth on the ledger and Spoke, which is nothing), `tree` is whether TELL ME
// ABOUT has anything behind it and `drink` the price of standing them one
// (-1 if it's not on offer).
void talkOpen(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    TalkPart& t = s.part<TalkPart>();
    if (!t.loaded) {
        intsRet(ret, {});
        return;
    }
    t.director.close();
    t.director.setPlayerCoin(s.coin);
    const sim::Speaker sp = speakerFrom(t, textArg(args, 0), textArg(args, 1), textArg(args, 2),
                                        textArg(args, 3), s);
    if (!t.director.open(sp, smallArg(args, 4))) {
        intsRet(ret, {});
        return;
    }
    (void)intArg(args, 5);
    std::int64_t tree = 0;
    std::int64_t drink = -1;
    for (const sim::Topic& topic : t.director.topics()) {
        if (topic.kind == sim::TopicKind::Ask) {
            tree = 1;
        } else if (topic.kind == sim::TopicKind::BuyDrinkFor) {
            drink = topic.payload;
        }
    }
    const sim::Memory* m = t.director.ledger().memoryOf(sp.actorId);
    intsRet(ret, {static_cast<std::int64_t>(t.director.attitude()),
                  t.director.ledger().dispositionOf(sp.actorId), tree, drink,
                  m != nullptr ? m->talks : 0});
}

void talkClose(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    s.part<TalkPart>().director.close();
    intRet(ret, 0);
}

// talk_said(what) -> codes. 0 the greeting, 1 the key it came out of, 2 the
// last pick's line, 3 the goodbye, 4 the word thrown after you, 5 what the
// ward calls you, 6 the goodbye's key.
void talkSaid(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    TalkPart& t = s.part<TalkPart>();
    switch (intArg(args, 0)) {
        case 0: codesRet(ret, t.director.greeting()); break;
        case 1: codesRet(ret, t.director.greetingKey()); break;
        case 2: codesRet(ret, t.reply); break;
        case 3: codesRet(ret, t.director.farewell(false)); break;
        case 4: codesRet(ret, t.director.farewell(true)); break;
        case 5: codesRet(ret, t.director.ledger().reputationLabel()); break;
        case 6: codesRet(ret, t.director.farewellKey(false)); break;
        default: codesRet(ret, {}); break;
    }
}

// talk_tone(tone) -> the tone now. barks.hpp's Tone: 0 polite, 1 normal, 2
// blunt; anything else just reads it. Rebuilds whatever list is up.
void talkTone(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    TalkPart& t = s.part<TalkPart>();
    const std::int64_t want = intArg(args, 0);
    if (want >= 0 && want <= 2) {
        t.director.setTone(static_cast<sim::Tone>(want));
    }
    intRet(ret, static_cast<std::int64_t>(t.director.tone()));
}

void pickRet(TalkPart& t, Sim& s, const sim::Reply& r, GDExtensionTypePtr ret) {
    t.last = r;
    t.reply = r.line;
    if (r.coinDelta != 0) {
        s.coin = std::max(0, s.coin + r.coinDelta);
        t.director.setPlayerCoin(s.coin);
    }
    intsRet(ret, {r.ok ? 1 : 0, static_cast<std::int64_t>(r.kind),
                  static_cast<std::int64_t>(t.director.menu()), r.dispositionBefore,
                  r.dispositionAfter, static_cast<std::int64_t>(r.attitude), r.coinDelta,
                  r.report ? 1 : 0});
}

// The first topic of a kind on the list that's up, or -1.
std::int64_t indexOfKind(const TalkPart& t, sim::TopicKind kind) {
    const std::vector<sim::Topic>& list = t.director.topics();
    for (std::size_t i = 0; i < list.size(); ++i) {
        if (list[i].kind == kind) {
            return static_cast<std::int64_t>(i);
        }
    }
    return -1;
}

// talk_verb(kind) -> [ok, kind, menu, before, after, attitude, coin, report]
// The root list's own verbs, by TopicKind: 22 TELL ME ABOUT (opens the tree),
// 6 stand them a drink, 38 turn the tone dial (its report's talk_said(2)).
// [] if it's not on the list. A drink's coin comes off
// the purse here, the one Trade reads.
void talkVerb(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    TalkPart& t = s.part<TalkPart>();
    const auto kind = static_cast<sim::TopicKind>(intArg(args, 0));
    if (!t.director.isOpen() || (kind != sim::TopicKind::Ask && kind != sim::TopicKind::BuyDrinkFor &&
                                 kind != sim::TopicKind::Tone)) {
        intsRet(ret, {});
        return;
    }
    if (t.director.menu() != sim::DialogueMenu::Root) {
        // back out to the root first, the way the list's own BACK would
        while (t.director.menu() != sim::DialogueMenu::Root) {
            const std::int64_t back = indexOfKind(t, sim::TopicKind::Back);
            if (back < 0) {
                break;
            }
            (void)t.director.choose(static_cast<std::size_t>(back));
        }
    }
    t.director.setPlayerCoin(s.coin);
    const std::int64_t at = indexOfKind(t, kind);
    if (at < 0) {
        intsRet(ret, {});
        return;
    }
    pickRet(t, s, t.director.choose(static_cast<std::size_t>(at)), ret);
}

// talk_tree() -> codes: the list that's up, a line a topic, "kind\targ\tlabel".
// Empty at the root: the root's the script's own list.
void talkTree(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    TalkPart& t = s.part<TalkPart>();
    if (!t.director.isOpen() || t.director.menu() == sim::DialogueMenu::Root) {
        codesRet(ret, {});
        return;
    }
    std::string out;
    for (const sim::Topic& topic : t.director.topics()) {
        out += std::to_string(static_cast<int>(topic.kind));
        out += '\t';
        out += topic.arg;
        out += '\t';
        out += topic.label;
        out += '\n';
    }
    codesRet(ret, out);
}

// talk_pick(index) -> as talk_verb. One off the tree's list; a leaf's line is
// talk_said(2). BACK off the category list lands on the root (menu 0).
void talkPick(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    TalkPart& t = s.part<TalkPart>();
    const std::int64_t i = intArg(args, 0);
    if (!t.director.isOpen() || t.director.menu() == sim::DialogueMenu::Root || i < 0 ||
        i >= static_cast<std::int64_t>(t.director.topics().size())) {
        intsRet(ret, {});
        return;
    }
    t.director.setPlayerCoin(s.coin);
    pickRet(t, s, t.director.choose(static_cast<std::size_t>(i)), ret);
}

// talk_resolve(topic) -> [tier, codes of the raw line ...]. A keyword topic as
// the sim answers it for whoever's open: their own, their trade's, their
// guild's (if they think well enough of you, the tone moving that), the
// ward's common talk if they're licensed to repeat it, else a brush-off by
// what they think of you and how you asked. Nothing moves. [0] for nothing.
void talkResolve(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    TalkPart& t = s.part<TalkPart>();
    if (!t.director.isOpen()) {
        intsRet(ret, {0});
        return;
    }
    const sim::Speaker& sp = t.director.speaker();
    const sim::Tone tone = t.director.tone();
    const std::int32_t d = t.director.ledger().dispositionOf(sp.actorId);
    const std::int32_t shift = tone == sim::Tone::Polite ? kToneShift : tone == sim::Tone::Blunt ? -kToneShift : 0;
    const sim::Attitude toned = sim::attitudeFor(std::clamp(d + shift, sim::kDispositionMin, sim::kDispositionMax));
    const sim::ResolvedTopicAnswer got = t.director.topicCatalog().resolveAnswer(
        sp, sim::attitudeFor(d), toned, tone, textArg(args, 0), t.director.notables());
    std::vector<std::int64_t> out;
    out.reserve(got.rawText.size() + 1);
    out.push_back(static_cast<std::int64_t>(got.tier));
    for (const char c : got.rawText) {
        out.push_back(static_cast<unsigned char>(c));
    }
    intsOut(ret, out);
}

// --- the ledger -------------------------------------------------------------

// social_record(key, deed) -> their disposition after. A deed done TO them
// (social.hpp's Deed), the talk ceiling and all.
void socialRecord(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int64_t deed = intArg(args, 1);
    if (deed < 0 || deed >= static_cast<std::int64_t>(sim::kDeedCount)) {
        intRet(ret, 0);
        return;
    }
    intRet(ret, s.part<TalkPart>().director.ledger().record(actorOf(textArg(args, 0)),
                                                            static_cast<sim::Deed>(deed)));
}

// social_witness(key, deed) -> their disposition after. They SAW it done to
// somebody else; the ward hears a quarter of it.
void socialWitness(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int64_t deed = intArg(args, 1);
    if (deed < 0 || deed >= static_cast<std::int64_t>(sim::kDeedCount)) {
        intRet(ret, 0);
        return;
    }
    intRet(ret, s.part<TalkPart>().director.ledger().witness(actorOf(textArg(args, 0)),
                                                             static_cast<sim::Deed>(deed)));
}

// social_of(key) -> [known, disposition, attitude, favours, injuries, talks,
// last deed]. Somebody never met reads a clean slate: 0 and NEUTRAL.
void socialOf(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const sim::SocialLedger& l = s.part<TalkPart>().director.ledger();
    const std::int32_t id = actorOf(textArg(args, 0));
    const sim::Memory* m = l.memoryOf(id);
    if (m == nullptr) {
        intsRet(ret, {0, 0, static_cast<std::int64_t>(sim::Attitude::Neutral), 0, 0, 0, 0});
        return;
    }
    intsRet(ret, {1, m->disposition, static_cast<std::int64_t>(sim::attitudeFor(m->disposition)),
                  m->favours, m->injuries, m->talks, static_cast<std::int64_t>(m->lastDeed)});
}

// social_ward() -> [reputation, the ward's attitude, deeds done, people who
// remember you].
void socialWard(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    const sim::SocialLedger& l = s.part<TalkPart>().director.ledger();
    intsRet(ret, {l.reputation(), static_cast<std::int64_t>(l.wardAttitude()), l.deedsDone(),
                  static_cast<std::int64_t>(l.memories().size())});
}

// social_id(key) -> the actor id a key is, for the journal's "@id".
void socialId(Sim&, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    intRet(ret, actorOf(textArg(args, 0)));
}

// --- the journal ------------------------------------------------------------

// journal_learn(topic, turn, from_key, from_name, source) -> 1 if it's new.
// source: 0 said to you, 1 a letter, 2 your own notes.
void journalLearn(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    TalkPart& t = s.part<TalkPart>();
    const std::string_view topic = textArg(args, 0);
    if (t.director.topicCatalog().find(topic) == nullptr) {
        intRet(ret, 0);
        return;
    }
    const std::string_view from = textArg(args, 2);
    const std::int64_t source = std::clamp<std::int64_t>(intArg(args, 4), 0, 2);
    intRet(ret, t.director.learnedTopics().learn(topic, smallArg(args, 1),
                                                 from.empty() ? -1 : actorOf(from), textArg(args, 3),
                                                 static_cast<sim::LearnedSource>(source))
                    ? 1
                    : 0);
}

// journal_seen(topic) -> 1. Asked about: off the NEW list.
void journalSeen(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.part<TalkPart>().director.learnedTopics().markSeen(textArg(args, 0));
    intRet(ret, 1);
}

// journal_log(turn, key, name, topic, tier, text, x, y) -> 1 if it was kept.
// One keyword ask, answered or turned down, with the raw line said.
void journalLog(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    TalkPart& t = s.part<TalkPart>();
    const std::int64_t tier = intArg(args, 4);
    if (tier <= 0 || tier > static_cast<std::int64_t>(sim::TopicAnswerTier::Deflection) ||
        t.director.topicCatalog().find(textArg(args, 3)) == nullptr) {
        intRet(ret, 0);
        return;
    }
    sim::JournalLogRow row;
    row.turn = smallArg(args, 0);
    row.actorId = actorOf(textArg(args, 1));
    row.speakerName = std::string(textArg(args, 2));
    row.topicId = std::string(textArg(args, 3));
    row.tier = static_cast<sim::TopicAnswerTier>(tier);
    row.text = std::string(textArg(args, 5));
    row.siteX = smallArg(args, 6);
    row.siteY = smallArg(args, 7);
    row.siteBand = 0;
    intRet(ret, t.director.journalLog().record(std::move(row)) ? 1 : 0);
}

void jsonText(std::string& out, std::string_view text) {
    out += '"';
    for (const char c : text) {
        const auto u = static_cast<unsigned char>(c);
        if (c == '"' || c == '\\') {
            out += '\\';
            out += c;
        } else if (u < 0x20) {
            out += ' ';
        } else {
            out += c;
        }
    }
    out += '"';
}

void jsonLinks(std::string& out, const std::vector<sim::JournalLink>& links) {
    out += '[';
    for (std::size_t i = 0; i < links.size(); ++i) {
        if (i > 0) {
            out += ',';
        }
        out += "{\"kind\":" + std::to_string(static_cast<int>(links[i].kind)) + ",\"key\":";
        jsonText(out, links[i].key);
        out += ",\"title\":";
        jsonText(out, links[i].title);
        out += ",\"refused\":";
        out += links[i].refused ? "true" : "false";
        out += '}';
    }
    out += ']';
}

// journal_index(filter, search) -> codes: the index as JSON, the entries the
// filter (journal_index.hpp's JournalFilter) and the search let through, in
// the index's own order. {"total": n, "entries": [...]}.
void journalIndex(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    TalkPart& t = s.part<TalkPart>();
    const sim::JournalIndex index = sim::buildJournalIndex(
        t.director.learnedTopics(), t.director.journalLog(), t.director.topicCatalog(), nullptr, nullptr);
    const auto filter = static_cast<sim::JournalFilter>(
        std::clamp<std::int64_t>(intArg(args, 0), 0, sim::kJournalFilterCount - 1));
    const std::vector<int> shown = index.visible(filter, textArg(args, 1));
    std::string out = "{\"total\":" + std::to_string(index.size()) + ",\"entries\":[";
    bool first = true;
    for (const int at : shown) {
        const sim::JournalEntry& e = index.entries()[static_cast<std::size_t>(at)];
        if (!first) {
            out += ',';
        }
        first = false;
        out += "{\"kind\":" + std::to_string(static_cast<int>(e.kind)) + ",\"key\":";
        jsonText(out, e.key);
        out += ",\"title\":";
        jsonText(out, e.title);
        out += ",\"new\":";
        out += e.isNew ? "true" : "false";
        out += ",\"from\":";
        jsonText(out, e.learnedFrom);
        out += ",\"source\":" + std::to_string(static_cast<int>(e.source));
        out += ",\"turn\":" + std::to_string(e.learnedTurn);
        out += ",\"talk\":";
        jsonText(out, e.talkName);
        out += ",\"lead\":";
        jsonText(out, e.leadText);
        out += ",\"refused\":[";
        for (std::size_t i = 0; i < e.refused.size(); ++i) {
            if (i > 0) {
                out += ',';
            }
            jsonText(out, e.refused[i]);
        }
        out += "],\"said\":[";
        for (std::size_t i = 0; i < e.said.size(); ++i) {
            const sim::JournalSaid& said = e.said[i];
            if (i > 0) {
                out += ',';
            }
            out += "{\"turn\":" + std::to_string(said.turn) + ",\"who\":";
            jsonText(out, said.speakerName);
            out += ",\"topic\":";
            jsonText(out, said.topicId);
            out += ",\"title\":";
            jsonText(out, said.topicTitle);
            out += ",\"no\":";
            out += said.deflected ? "true" : "false";
            out += ",\"text\":";
            jsonText(out, said.parsed.valid ? std::string_view(said.parsed.plainText) : std::string_view());
            out += '}';
        }
        out += "],\"links\":";
        jsonLinks(out, e.links);
        out += ",\"back\":";
        jsonLinks(out, e.backlinks);
        out += '}';
    }
    out += "]}";
    codesRet(ret, out);
}

// --- keeping ----------------------------------------------------------------

void putBlock(std::vector<std::int64_t>& out, const std::vector<std::uint8_t>& bytes) {
    const auto n = static_cast<std::uint32_t>(bytes.size());
    for (int k = 0; k < 4; ++k) {
        out.push_back((n >> (8 * k)) & 0xFFU);
    }
    for (const std::uint8_t b : bytes) {
        out.push_back(b);
    }
}

bool takeBlock(std::string_view in, std::size_t& at, std::vector<std::uint8_t>& out) {
    if (at + 4 > in.size()) {
        return false;
    }
    std::uint32_t n = 0;
    for (int k = 0; k < 4; ++k) {
        n |= static_cast<std::uint32_t>(static_cast<unsigned char>(in[at + k])) << (8 * k);
    }
    at += 4;
    if (at + n > in.size()) {
        return false;
    }
    out.assign(reinterpret_cast<const std::uint8_t*>(in.data() + at),
               reinterpret_cast<const std::uint8_t*>(in.data() + at + n));
    at += n;
    return true;
}

// talk_keep() -> bytes: "TK", 1, the tone, then the ledger, the learned
// topics and the journal, each its own codec's image with its length before it.
void talkKeep(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    TalkPart& t = s.part<TalkPart>();
    std::vector<std::int64_t> out = {'T', 'K', 1, static_cast<std::int64_t>(t.director.tone())};
    putBlock(out, t.director.ledger().encode());
    putBlock(out, t.director.learnedTopics().encode());
    putBlock(out, t.director.journalLog().encode());
    intsOut(ret, out);
}

// talk_take(image) -> 1 if it took. All or nothing: a block that won't decode
// leaves the lot as it was.
void talkTake(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    TalkPart& t = s.part<TalkPart>();
    const std::string_view in = textArg(args, 0);
    if (in.size() < 4 || in[0] != 'T' || in[1] != 'K' || in[2] != 1 || static_cast<unsigned char>(in[3]) > 2) {
        intRet(ret, 0);
        return;
    }
    std::size_t at = 4;
    std::vector<std::uint8_t> ledgerBytes;
    std::vector<std::uint8_t> learnedBytes;
    std::vector<std::uint8_t> logBytes;
    sim::SocialLedger ledger;
    sim::LearnedTopics learned;
    sim::JournalLog log;
    if (!takeBlock(in, at, ledgerBytes) || !takeBlock(in, at, learnedBytes) ||
        !takeBlock(in, at, logBytes) || !sim::SocialLedger::decode(ledgerBytes, ledger) ||
        !sim::LearnedTopics::decode(learnedBytes.data(), learnedBytes.size(), learned,
                                    &t.director.topicCatalog()) ||
        !sim::JournalLog::decode(logBytes.data(), logBytes.size(), log, &t.director.topicCatalog())) {
        intRet(ret, 0);
        return;
    }
    t.director.setTone(static_cast<sim::Tone>(static_cast<unsigned char>(in[3])));
    t.director.ledger() = std::move(ledger);
    t.director.learnedTopics() = std::move(learned);
    t.director.journalLog() = std::move(log);
    intRet(ret, 1);
}

[[maybe_unused]] const bool added = addMethods({
    {"talk_load", talkLoad, Type::Ints, {Type::Bytes}, {"content_dir"}},
    {"talk_open", talkOpen, Type::Ints, {Type::Bytes, Type::Bytes, Type::Bytes, Type::Bytes, Type::Int, Type::Int},
     {"key", "name", "notable", "job", "second_of_day", "coin"}},
    {"talk_close", talkClose, Type::Int, {}, {}},
    {"talk_said", talkSaid, Type::Ints, {Type::Int}, {"what"}},
    {"talk_tone", talkTone, Type::Int, {Type::Int}, {"tone"}},
    {"talk_verb", talkVerb, Type::Ints, {Type::Int}, {"kind"}},
    {"talk_tree", talkTree, Type::Ints, {}, {}},
    {"talk_pick", talkPick, Type::Ints, {Type::Int}, {"index"}},
    {"talk_resolve", talkResolve, Type::Ints, {Type::Bytes}, {"topic"}},
    {"social_record", socialRecord, Type::Int, {Type::Bytes, Type::Int}, {"key", "deed"}},
    {"social_witness", socialWitness, Type::Int, {Type::Bytes, Type::Int}, {"key", "deed"}},
    {"social_of", socialOf, Type::Ints, {Type::Bytes}, {"key"}},
    {"social_ward", socialWard, Type::Ints, {}, {}},
    {"social_id", socialId, Type::Int, {Type::Bytes}, {"key"}},
    {"journal_learn", journalLearn, Type::Int, {Type::Bytes, Type::Int, Type::Bytes, Type::Bytes, Type::Int},
     {"topic", "turn", "from_key", "from_name", "source"}},
    {"journal_seen", journalSeen, Type::Int, {Type::Bytes}, {"topic"}},
    {"journal_log", journalLog, Type::Int,
     {Type::Int, Type::Bytes, Type::Bytes, Type::Bytes, Type::Int, Type::Bytes, Type::Int, Type::Int},
     {"turn", "key", "name", "topic", "tier", "text", "x", "y"}},
    {"journal_index", journalIndex, Type::Ints, {Type::Int, Type::Bytes}, {"filter", "search"}},
    {"talk_keep", talkKeep, Type::Ints, {}, {}},
    {"talk_take", talkTake, Type::Int, {Type::Bytes}, {"image"}},
});

}  // namespace
}  // namespace granadad::gdext
