#pragma once

// THE BLOODLETTER TRAIL: the investigation spine of the demo.
//
// WHAT THE GAME IS ABOUT AND WHAT IT HAS NEVER HAD
//
// Nine sprints built a district that keeps its own hours, a room with sixteen
// people in it, guilds with ladders, crimes with a Watch, an economy that feeds
// itself for two years, a nemesis who climbs while you sleep and a burglary you
// can play. What none of it did was give the player the one thing the box says
// the game is: a hidden bloodletter and a trail to it. The Docks were a
// sandbox with no reason to be in them.
//
// So this is the reason. It is deliberately NOT a new subsystem competing with
// what exists -- it reads the world S1-S9 built and adds one verb.
//
// THE DESIGN LAW, TAKEN VERBATIM FROM THE GAZETTEER
//
// docs/design/DOCKS-GAZETTEER.md section 5.3: "People TELL the Wielder things.
// The investigation is never persuasion -- it is knowing WHERE to ask. No
// dialogue-skill checks exist; the gate is geographic and social-topological."
//
// That is why there is no roll anywhere in this file and no skill check
// anywhere in the trail. A lead is gated on ONE thing: having been told it
// exists. You cannot talk your way past a lead and you cannot fail one. What
// you can do is stand in the wrong ward asking the wrong people, which is what
// an investigation actually feels like.
//
// WHERE THE TRAIL LIVES
//
// content/raws/quests/casebook.json, which is a NEW authored file and not an
// edit to any existing one -- content/ is the owner's canon and read-only. Its
// words are the gazetteer's own section 5.4 and section 4.4; its coordinates
// are the tile coordinates of the MAP'S OWN authored `script_anchor` markers,
// which an earlier pass laid down and nothing has ever read:
// `clue_c1_mission_backroom`, `clue_c2_weighhouse_ledger`,
// `clue_c3_drowned_hold`, `clue_wrackhouse_salvage_anchor`,
// `clue_brann_grayledger_anchor`, `shrine_drowned_name_wall_anchor`,
// `strand_beaching_anchor` and their neighbours in
// tools/scripts/gen_docks_surface.py. Converted to global tiles by the one
// documented rule, which docks.hpp already states: local + 32, local z + 8.
//
// A case asserts every site is somewhere a body can actually stand in the baked
// world, so a coordinate that drifts is a red build and not a lead nobody can
// reach.
//
// DEAD ENDS ARE REAL AND THEY ARE THE POINT
//
// Two leads yield a clue that opens nothing. The Outfall grate is corroded shut
// FROM OUTSIDE -- so the sea, which is the obvious theory and the one the whole
// ward believes, is wrong. The King's Bond is where struck cargo is supposed to
// go and the struck line never came there. Both cost you a walk across the
// district and both are worth having: an investigation where every door opens
// onto the next door is a corridor.
//
// NO FLOATS. NO UNORDERED CONTAINERS. The state is a small vector of bytes and
// two integers, hashed with everything else, so the trail is inside the
// twin-run gate like the rest of the simulation.

#include <cstdint>
#include <span>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "granadad/sim/world_hash.hpp"

namespace granadad::sim {

/// Where a lead is, in global tiles and a band -- the same coordinates
/// PlayerBody and TileQuery speak.
struct LeadSite {
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t band = 0;
};

/// How close the body has to be standing to look at a lead, in tiles.
///
/// FOUR, and it is a measurement rather than a taste. The authored anchors sit
/// at a site's working heart -- the Mission's back room, the Weighhouse's
/// counter, the Drowned Hold's sagging floor -- and a shop in this ward is
/// seven by eight (gazetteer section 3.1). Four tiles is "inside the building
/// and near the thing"; two would make a player hunt for a pixel and eight
/// would let them read the Mission's flagstones from the street.
inline constexpr std::int32_t kLookRangeTiles = 4;

/// Where a lead stands in the player's own notes.
enum class LeadState : std::uint8_t {
    /// Not yet heard of. Not in the casebook and not on the map.
    Unheard = 0,
    /// Heard of, not yet looked at. This is the state that IS the game.
    Open = 1,
    /// Looked at, and it went nowhere. Kept in the book, struck through.
    Cold = 2,
    /// Looked at, and it opened something.
    Followed = 3,
};

[[nodiscard]] std::string_view leadStateName(LeadState state) noexcept;

/// One thing to go and look at. All of it authored; none of it computed.
struct Lead {
    std::string id;
    /// "MISSION OF THE FLAME" -- the place, in the words the sign uses.
    std::string place;
    /// "THE MISSION" -- the same place in a casebook row. The topic grid this
    /// borrows is three columns wide, so a long name arrives cut; the short one
    /// is AUTHORED rather than truncated at draw time, because a machine that
    /// picks where to cut a proper noun picks badly.
    std::string brief;
    /// "THE BODY, AND WHOEVER FOUND IT" -- what you are going there for.
    std::string what;
    /// notables.json id of whoever tells you, or empty for a lead that is a
    /// thing rather than a person.
    std::string who;
    /// The one line you get for standing there.
    std::string found;
    /// And the paragraph behind it, which the casebook shows when you open the
    /// entry. This is where a witness's own knowledge goes.
    std::string detail;
    /// Which leads this one puts in the book.
    std::vector<std::string> opens;
    LeadSite site;
    /// What learning this does to the ward's nerve.
    std::int32_t dread = 0;
    /// Open from the first minute of the game. Exactly one lead is.
    bool start = false;
    /// It yields a clue and opens nothing. Deliberate; see the file header.
    bool deadEnd = false;
    /// Reaching this one is the end of the trail AND closes the case.
    bool close = false;
    /// PHASE 15. Reaching this one is the end of the SURFACE trail, and that's
    /// all: the case it belongs to closes somewhere else (the Bloodletter's in
    /// the Parlour under the ward, where the dungeon calls markClosed()).
    bool endsTrail = false;
    /// PHASE 15. A dead end that STOPS being one. The id of the lead whose
    /// reading turns this one around (the Drowned Hold, for the Outfall):
    /// once that lead is read, a Cold row here goes back to Open, the next
    /// look reads `reopenFound`/`reopenDetail` instead, and it's Followed --
    /// it points somewhere now, even with nothing in `opens`. Empty for every
    /// lead that means what it said the first time.
    std::string reopenedBy;
    std::string reopenFound;
    std::string reopenDetail;
    /// PHASE 15. The map seam this lead points at once it's turned around
    /// ("dungeon_seam_outfall", the script anchor in gen_docks_surface.py).
    /// The hook the dungeon lane reads through Casebook::seamOpen().
    std::string seam;
};

/// A threshold at which the ward's own nerve is worth saying out loud.
struct DreadBand {
    std::int32_t at = 0;
    std::string label;
};

/// The authored file, loaded. NEVER throws and never refuses to boot: a missing
/// or malformed casebook.json leaves an empty trail and the game still runs,
/// which is the same contract every other raws loader in this build honours.
class CasebookRaws {
public:
    [[nodiscard]] static CasebookRaws load(const std::filesystem::path& contentDir);
    /// THE SECOND CASE (owner's courier brief). The same parse over an exact
    /// file path, so a second authored case is a second FILE rather than a
    /// second schema -- the letters' own file-per-content-block law
    /// (letters.hpp header) applied to the trail itself. load() above is this
    /// with casebookRawsPath() filled in; nothing about the parse differs.
    [[nodiscard]] static CasebookRaws loadFile(const std::filesystem::path& file);

    [[nodiscard]] bool loaded() const noexcept { return !leads_.empty(); }
    [[nodiscard]] const std::vector<Lead>& leads() const noexcept { return leads_; }
    [[nodiscard]] const std::vector<DreadBand>& dreadBands() const noexcept { return dread_; }
    [[nodiscard]] std::string_view title() const noexcept { return title_; }
    [[nodiscard]] std::string_view hook() const noexcept { return hook_; }
    [[nodiscard]] std::string_view close() const noexcept { return close_; }

    /// Index of a lead by id, or -1.
    [[nodiscard]] std::int32_t indexOf(std::string_view id) const noexcept;
    /// The band label for a dread score.
    [[nodiscard]] std::string_view dreadLabel(std::int32_t dread) const noexcept;

    /// TASK #82. EVERY LEAD WHOSE `opens` NAMES THIS ONE, in authored order.
    /// The cross-reference a detective's log actually keeps: not just what a
    /// clue told you, but what told you TO IT. Empty for the lead that starts
    /// the case, and more than one entry long for a lead the trail CONVERGES
    /// on -- the Drowned Hold is named by four separate leads, which is what
    /// corroboration is, and a log that only ever showed the first of the four
    /// would be a log that hid the shape of its own case.
    ///
    /// Pure function of the raws: this asks nothing about which leads the
    /// PLAYER has actually read, because it is answering "what does the file
    /// say opens this", not "what has this player found" -- the same
    /// separation `opens` itself already keeps. A caller that wants only
    /// leads the player has heard of filters by Casebook::state.
    [[nodiscard]] std::vector<std::int32_t> openedBy(std::int32_t leadIndex) const;

private:
    std::vector<Lead> leads_;
    std::vector<DreadBand> dread_;
    std::string title_;
    std::string hook_;
    std::string close_;
};

[[nodiscard]] std::filesystem::path casebookRawsPath(const std::filesystem::path& contentDir);
/// content/raws/quests/mission_sheet.json -- the courier case (owner's brief:
/// "a courier brings a mission sheet to the player"). A SECOND case file with
/// the SAME top-level shape ("case" + "leads"), never "stages" and never
/// "templates" at top level: QuestBook::load and RadiantRaws::load both
/// enumerate this directory keyed on exactly those two arrays, and a file that
/// grew either would be silently loaded into a hashed system.
[[nodiscard]] std::filesystem::path missionSheetRawsPath(const std::filesystem::path& contentDir);
/// content/raws/quests/eviction.json -- the eviction case (owner's third
/// brief: a priest of the Flame hiring open hands to serve a distraint in
/// the Netters'). A THIRD case file with the same top-level shape as the
/// courier's, and for the identical reason that file's own comment gives:
/// "case" + "leads" at top level, never "stages" and never "templates",
/// because QuestBook::load and RadiantRaws::load enumerate this directory
/// keyed on exactly those two arrays.
[[nodiscard]] std::filesystem::path evictionRawsPath(const std::filesystem::path& contentDir);

/// What one look produced.
struct LookResult {
    /// True when a lead was standing here and had not been read yet.
    bool found = false;
    /// Index into the raws' leads, or -1.
    std::int32_t lead = -1;
    /// What to put on the message line. Never empty.
    std::string line;
    /// How many leads this look put in the book.
    std::int32_t opened = 0;
    /// PHASE 15. This look read a turned-around lead: it points at its seam
    /// now, so it isn't cold even though it opened nothing.
    bool seam = false;
};

/// THE PLAYER'S OWN NOTES. State, and nothing else: every word it prints comes
/// out of CasebookRaws.
class Casebook {
public:
    Casebook() = default;
    /// Binds to a set of raws and opens whichever lead is marked `start`.
    ///
    /// `nowSeconds` is the moment this happened, in the same simulated-second
    /// clock every other call below takes -- see heardAt()'s own comment for
    /// what it is for. Defaulted to 0 so every caller written before task #82
    /// still compiles and still gets a Casebook that works exactly as it
    /// always did; the only thing a caller that never heard of this misses is
    /// a correct dateline on the one row it starts with.
    void begin(const CasebookRaws& raws, std::int64_t nowSeconds = 0);

    [[nodiscard]] bool active() const noexcept { return raws_ != nullptr; }
    [[nodiscard]] const CasebookRaws* raws() const noexcept { return raws_; }

    [[nodiscard]] LeadState state(std::int32_t lead) const noexcept;
    /// TASK #82. THE MOMENT THIS LEAD WENT IN THE BOOK, in simulated seconds
    /// since the session's own clock started counting -- the same unit
    /// Session::elapsedSeconds() reports, so a caller who also has the
    /// session's `config().timeOfDay` can turn this into a day and an hour.
    /// -1 for a lead that is still Unheard.
    ///
    /// NOT WALL-CLOCK AND NOT A GUESS: it is the argument `look`/`hear` were
    /// called with, stamped once, on the one movement step the state actually
    /// flipped -- which is why a second look at an already-read site (see
    /// `look`'s own note on re-reading) never moves it. A detective's log
    /// dates the day the note was WRITTEN, not the day it is reread.
    [[nodiscard]] std::int64_t heardAt(std::int32_t lead) const noexcept;
    /// Every lead the player has heard of, in authored order. This is what the
    /// casebook surface lists and it is never sorted at draw time -- two runs
    /// that disagreed about the order of a menu would be two different games.
    [[nodiscard]] std::vector<std::int32_t> known() const;
    /// How many have been read, and how many of those went nowhere.
    [[nodiscard]] std::int32_t readCount() const noexcept;
    [[nodiscard]] std::int32_t coldCount() const noexcept;
    /// The ward's nerve, 0..100.
    [[nodiscard]] std::int32_t dread() const noexcept { return dread_; }
    /// True once the closing lead has been read.
    [[nodiscard]] bool closed() const noexcept { return closed_; }

    /// The first lead still waiting to be looked at, or -1. What the HUD's
    /// objective row names, so a player who puts the game down for a week is
    /// told where they were going.
    [[nodiscard]] std::int32_t nextOpen() const noexcept;

    /// LOOK AT WHAT IS HERE. The one verb. Answers what a body standing at
    /// (tileX, tileY, band) can see, opens whatever that opens, and never rolls
    /// anything.
    ///
    /// `nowSeconds` stamps heardAt() for this lead and for every lead this one
    /// opens -- see that accessor. Defaulted to 0 for the reason begin()'s
    /// default is: every pre-#82 caller still compiles unchanged.
    [[nodiscard]] LookResult look(std::int32_t tileX, std::int32_t tileY, std::int32_t band,
                                  std::int64_t nowSeconds = 0);

    /// Puts a lead in the book without looking at it -- what a clue's `opens`
    /// list does, exposed because the questline layer will want it too. Returns
    /// true when the lead was not already known.
    bool hear(std::int32_t lead, std::int64_t nowSeconds = 0);

    // --- PHASE 15: the dead end that turns around ---
    /// True once the lead named in this one's `reopenedBy` has been read.
    /// Derived, never stored: the save and the hash carry nothing new.
    [[nodiscard]] bool reopened(std::int32_t lead) const noexcept;
    /// The authored `deadEnd`, until the lead is reopened.
    [[nodiscard]] bool deadEndNow(std::int32_t lead) const noexcept;
    /// What the book prints for a read lead: the reopen text once it's
    /// turned around, the authored `found`/`detail` otherwise. Empty for an
    /// index out of range.
    [[nodiscard]] const std::string& foundText(std::int32_t lead) const noexcept;
    [[nodiscard]] const std::string& detailText(std::int32_t lead) const noexcept;
    /// THE DUNGEON'S HOOK. True once a lead carrying `seam` has been
    /// reopened AND read again -- the player has stood at the cut grate
    /// knowing it was cut. Session::canEnterOutfall() reads it: it's what
    /// lets the sawn bars take you down.
    [[nodiscard]] bool seamOpen(std::string_view seam) const noexcept;
    /// PHASE 15 (Lane D seam): marks the case closed when the dungeon's
    /// Parlour settles it directly.
    void markClosed() noexcept { closed_ = true; }
    /// PHASE 15. A PHASE 14 SAVE COMES BACK WITH THE CASE OPEN. Back then the
    /// Drowned Hold was `close`, so a finished trail saved closed_; now it only
    /// `endsTrail`, and the case closes in the Parlour. Called by the session's
    /// load once the DUNG section's in: when no `close` lead has been read, an
    /// `endsTrail` one has, and the dungeon hasn't settled the case
    /// (`settledBelow` false), the old close is cleared. Never closes anything,
    /// and it's a no-op on any save this build wrote. True when it cleared.
    bool reopenOldTrailClose(bool settledBelow) noexcept;

    void hashInto(HashSink& sink) const;

    // --- PHASE 14: the save codec ---
    /// "CK" v1: whether it was bound, then state_, heardAt_, dread_ and
    /// closed_ -- never the raws. Bind it (begin) BEFORE decoding: a bound
    /// image refuses an unbound book and a lead count the raws disagree with.
    /// Atomic: on anything it does not recognise it answers false and
    /// leaves this untouched.
    void encodeSave(std::vector<std::uint8_t>& out) const;
    bool decodeSave(std::span<const std::uint8_t> in);


private:
    /// PHASE 15. Every Cold lead whose `reopenedBy` is read goes back to
    /// Open. Returns how many did. Run after a look and after a decode (a
    /// save from before the turn-around has the Outfall still Cold).
    std::int32_t settleReopens();

    const CasebookRaws* raws_ = nullptr;
    /// One LeadState per lead, in authored order. A vector and not a map, so
    /// there is nothing here whose iteration order could differ between two
    /// machines -- see the ban in ARCHITECTURE.md.
    std::vector<std::uint8_t> state_;
    /// TASK #82. One entry per lead, parallel to `state_` and -1 until the
    /// matching entry there leaves Unheard. See heardAt()'s own comment.
    std::vector<std::int64_t> heardAt_;
    std::int32_t dread_ = 0;
    bool closed_ = false;
};

}  // namespace granadad::sim
