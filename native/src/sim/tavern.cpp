#include "granadad/sim/tavern.hpp"
#include "granadad/sim/difficulty.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <utility>

// TASK #81. Casebook{} default-constructs the unbound placeholder
// earnedLegend() hands to legendOf() for the row it never reads. See that
// method's own comment on tavern.hpp.
#include "granadad/sim/casebook.hpp"
#include "granadad/sim/fixed.hpp"
// STREET SENSES leg (b): kWardSpeakerIdBase, the one lift that keeps a ward
// body's ledger row clear of the Gull's fourteen when a street swing lands.
#include "granadad/sim/ward_voice.hpp"

namespace granadad::sim {

namespace {

/// Whether `second` falls in [from, until), where the pair may wrap midnight.
[[nodiscard]] bool withinDayWindow(std::int32_t second, std::int32_t from,
                                   std::int32_t until) noexcept {
    if (from <= until) {
        return second >= from && second < until;
    }
    return second >= from || second < until;
}

/// ASCII upper case, for the 4x6 font and nothing else. The same one-line rule
/// the dialogue layer applies to an authored name; no programmer is renaming
/// anybody here.
[[nodiscard]] std::string upperCase(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (const char c : text) {
        out.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
    }
    return out;
}

/// Diagonal shoves would otherwise be sqrt(2) stronger than straight ones. Same
/// 46341/65536 the body's movement uses.
[[nodiscard]] std::int32_t diagonalScaled(std::int32_t impulse) noexcept {
    return static_cast<std::int32_t>((static_cast<std::int64_t>(impulse) * 46341) >> 16);
}

/// How long a patron nurses one drink, in simulated seconds.
constexpr std::int32_t kPatronDrinkEverySeconds = 240;
/// Coin a patron arrives with. A day's wage, near enough, and it runs out.
constexpr std::int32_t kPatronPurse = 14;

/// One line of roster, so the cast reads as a table rather than as a hundred
/// lines of constructor calls.
struct RosterEntry {
    const char* name;
    const char* epithet;
    ActorRole role;
    std::int32_t postX;
    std::int32_t postY;
    std::int32_t fromSecond;
    std::int32_t toSecond;
    Activity activity;
    std::int32_t coin;
    // --- S3: who they are socially -----------------------------------------
    /// A content/raws/names/notables.json id, or "". Only three of this roster
    /// are among the Forty: Master Venn, who owns the house; Father Maell, who
    /// drinks in it; and Captain Ivo Wake, whose ship is on the fishbone pier
    /// and whose trade this house is named for. The other twelve are Venn's
    /// hired staff and the ward's dockers, and the raws never named them --
    /// which is why they speak from the generic tables and not from a personal
    /// one somebody would have had to invent.
    const char* notableId;
    /// Which greet.<family>.* set of tables they answer from.
    JobFamily family;
    /// The trade they will talk shop about, out of the authored mastery lines.
    const char* skillId;
    std::int32_t skillLevel;
    /// Their streetwise: what a haggle is fought with, and what notices a hand
    /// in a purse.
    std::int32_t streetwise;
    /// S4. The faction this one SPEAKS FOR, or "". Belonging to a faction is
    /// derived from the job family through the owner's own factions.json
    /// (see Tavern::factionOf) -- every patron in this room is a dockhand and
    /// nobody had to write that down. Recruiting is a different fact, and it is
    /// a job somebody has: four of this cast can put your name on a roll and
    /// the rest are members who cannot.
    ///
    /// VERIFICATION GAP (S4): the WATCH has no recruiter here, so it cannot be
    /// joined IN PLAY -- the garrison is K34 and the watchpost K21, and this
    /// build simulates one room. Its ladder, its rivalry and its influence all
    /// work and are proved through the sim API, and the case that puts a
    /// Skyrunner and a Watch member in the same taproom joins the Watch through
    /// the ledger rather than through a conversation. What is missing is a
    /// door, not a mechanism.
    const char* recruits;
};

// THE CAST OF THE GILDED GULL.
//
// Master Venn and Father Maell are canon by name in
// content/raws/names/notables.json. The other four staff are Venn's "six hired
// staff", which that same file says he has; their names are drawn from the
// authored pools in content/raws/names/names.json -- shopkeeper given names and
// surnames for the bartender, militia-watch given names and shopkeeper
// epithets for the two bouncers, wastrel given names and epithets for the
// Skyrunner contact -- so nobody here is named out of nowhere.
//
// Father Maell taking an evening hour in a captains' house is not a licence
// with the canon: DOCKS-GAZETTEER §3 has him writing three unanswered letters
// to the monastery about "something wrong on the water" before the first body
// came up, and the Gilded Gull is where the men who were on the water drink.
constexpr std::array<RosterEntry, 6> kStaff = {{
    {"Master Venn", "landlord of the Gilded Gull", ActorRole::Innkeeper, 158, 76,
     hourOfDay(7), hourOfDay(1), Activity::Working, 300,
     // notables.json: streetwise 30, and "each certain the other hears more".
     "venn", JobFamily::Trade, "streetwise", 30, 30, "merchants"},
    {"Gerta Saltcotte", "the Fair-Weight", ActorRole::Bartender, gull::kBartenderX,
     gull::kBartenderY, hourOfDay(10, 30), hourOfDay(2, 30), Activity::Working, 80,
     "", JobFamily::Trade, "streetwise", 18, 18, ""},
    {"Ox Gullbane", "Slab-Fist", ActorRole::Bouncer, 153, 67, hourOfDay(11), hourOfDay(20),
     Activity::Watching, 20, "", JobFamily::Serf, "kit_keeping", 12, 10, ""},
    {"Kled Tarbeck", "the Patient", ActorRole::Bouncer, 154, 75, hourOfDay(18), hourOfDay(3),
     Activity::Watching, 20, "", JobFamily::Serf, "streetwise", 14, 14, ""},
    {"Father Maell", "of the Mission", ActorRole::PriestOfTheFlame, 149, 74, hourOfDay(19),
     hourOfDay(21, 30), Activity::Drinking, 8,
     // notables.json: channeling 40. A master, and the tables have master lines.
     // He speaks for the Mission because DOCKS-GAZETTEER section 3 says the
     // Mission is his: soup, bunks, and a disciple always awake.
     "maell", JobFamily::Clergy, "channeling", 40, 8, "temple"},
    // S5 RENAMES THIS ONE, and it is a correction rather than a flourish. S2
    // invented "Wisp Low-Tide" out of the authored wastrel name pools because
    // the Skyrunners had no line to hang anything on. They do now, and the
    // owner named him first: content/raws/names/notables.json carries `finch`,
    // Finch, "the quiet tenant", sited at LAIR_SKYRUNNER -- and ranks.json's
    // own note says the Skyrunners' first rung is called Tenant BECAUSE of that
    // epithet. He also has a personal bark table and an authored micro-history
    // with Gullet Mag, neither of which an invented name can ever reach.
    {"Finch", "the quiet tenant", ActorRole::SkyrunnerContact, 158, 68, hourOfDay(22),
     hourOfDay(3), Activity::Drinking, 60, "finch", JobFamily::Wastrel, "skyrunning", 30, 26,
     "skyrunners"},
}};

/// The patrons. Two thin hours at midday when the lunch trade is in, and then
/// the whole crowd from the dusk pay-out until the small hours -- the wage loop
/// DOCKS-GAZETTEER §4 describes: dawn muster, cargo work, dusk pay-out, tavern.
///
/// S3 adds ONE, and only one, and he is canon: Captain Ivo Wake, master of the
/// Kestrel on the fishbone pier. The Gull is the CAPTAINS' tavern
/// (DOCKS-GAZETTEER §3); Wake "was at sea the night of the killings and can
/// prove it, which interests him more than it should", which is a man who wants
/// to be asked. He is here so at least one of the Forty is a person you can
/// walk up to, rather than a row in a JSON file.
constexpr std::array<RosterEntry, 10> kPatrons = {{
    {"Bram Marrow", "the Steady", ActorRole::Patron, 149, 69, hourOfDay(12), hourOfDay(14),
     Activity::Drinking, kPatronPurse, "", JobFamily::Serf, "fieldcraft", 11, 8, ""},
    {"Marta Coldquay", "Crane-Eye", ActorRole::Patron, 150, 69, hourOfDay(12), hourOfDay(14),
     Activity::Drinking, kPatronPurse, "", JobFamily::Serf, "fieldcraft", 22, 9, ""},
    {"Tarn Wrenhale", "Two-Loads", ActorRole::Patron, 151, 70, hourOfDay(18), hourOfDay(1),
     Activity::Drinking, kPatronPurse, "", JobFamily::Serf, "fieldcraft", 15, 7, ""},
    {"Sella Brinewall", "the Quiet", ActorRole::Patron, 154, 70, hourOfDay(18), hourOfDay(1),
     Activity::Drinking, kPatronPurse, "", JobFamily::Serf, "streetwise", 12, 12, ""},
    {"Wick Hempson", "Rope-burned", ActorRole::Patron, 150, 70, hourOfDay(19), hourOfDay(2),
     Activity::Drinking, kPatronPurse, "", JobFamily::Serf, "kit_keeping", 24, 6, ""},
    {"Hobbin Mastwright", "Salt-cracked", ActorRole::Patron, 150, 74, hourOfDay(19),
     hourOfDay(2), Activity::Drinking, kPatronPurse, "", JobFamily::Maritime, "seacraft", 26, 9,
     ""},
    {"Edda Pierpont", "the Broad", ActorRole::Patron, 156, 73, hourOfDay(20), hourOfDay(2),
     Activity::Drinking, kPatronPurse, "", JobFamily::Serf, "fishing", 19, 11, ""},
    {"Colm Tarbeck", "the Willing", ActorRole::Patron, 148, 72, hourOfDay(20), hourOfDay(1),
     Activity::Drinking, kPatronPurse, "", JobFamily::Serf, "fieldcraft", 8, 5, ""},
    // S5 puts the ward's LAW in the room, and it closes two things at once.
    //
    // The S4 review's finding: one of the five factions could not be joined in
    // play, because the Watch had no recruiter anywhere a player could stand.
    // Watchman Cull is canon -- notables.json, `cull`, the impound keeper at
    // K02 -- and the impound yard is a short walk from the Gull's door. A
    // watchman having a drink after his shift in the captains' tavern is the
    // least strained way to put the garrison within reach of a conversation.
    //
    // And it makes the mirror VISIBLE. enemyPresence() has counted rivals since
    // S4 with nothing in the room to count; now the Skyrunners' contact and the
    // Watch's recruiter drink in the same taproom between ten and one, and a
    // player who has signed one roll walks into a room with the other in it.
    // He is also the pair of eyes a bale has to get past.
    {"Watchman Cull", "the impound keeper", ActorRole::Patron, 152, 68, hourOfDay(21),
     hourOfDay(1), Activity::Drinking, 30,
     // notables.json: the impound keeper, and the kit-keeping mastery tables
     // have adept lines for a man who inventories seized cargo for a living.
     "cull", JobFamily::Watch, "kit_keeping", 25, 20, "watch"},
    {"Captain Ivo Wake", "of the Kestrel", ActorRole::Patron, 155, 73, hourOfDay(19),
     hourOfDay(1), Activity::Drinking, 45,
     // notables.json: seacraft 35, which the mastery tables have adept lines for.
     // He speaks for the gang: maritime.sailor is a dockhands job in the
     // owner's own factions.json, and a captain is who a docker signs with.
     "wake", JobFamily::Maritime, "seacraft", 35, 16, "dockhands"},
}};

/// TONIGHT'S RATS. Not people: no name pool was raided for them, they are not
/// among the Forty, and the roster entry they get is the smallest one that
/// still puts a body on a tile at an hour. They keep to the three corners of
/// the taproom the bar cannot see into and the fourth is under the stair.
///
/// DOCKS-GAZETTEER section 3 gives the ward rat-catchers at Kennel Row and a
/// dog yard to keep them in; the Watch pays by the scalp for what the terriers
/// cannot reach. This is where a player gets the one contraband on the list
/// that is not a crime to hold.
struct VerminPost {
    std::int32_t x;
    std::int32_t y;
};
constexpr std::array<VerminPost, 4> kVerminPosts = {{
    {gull::kFootprintX0 + 1, gull::kFootprintY1 - 1},
    {gull::kFootprintX1 - 1, gull::kFootprintY0 + 2},
    {gull::kHearthX0, gull::kHearthY - 1},
    {gull::kSnugX0, gull::kFootprintY1 - 2},
}};

}  // namespace

namespace gull {

std::vector<TilePos> taproomTables(const TileQuery& tiles) {
    std::vector<TilePos> tables;
    // Ascending y then x: the map's own order, so two machines walking this
    // produce the same list and the renderer's candle order is stable.
    for (std::int32_t y = kFootprintY0 + 1; y <= kFootprintY1 - 1; ++y) {
        for (std::int32_t x = kFootprintX0 + 1; x <= kFootprintX1 - 1; ++x) {
            if (!tiles.solid(x, y, kGroundBand)) {
                continue;
            }
            // The bar counter is not a table -- the bartender stands behind it
            // and nobody puts a candle on a working counter.
            if (y == kBarY && x >= kBarX0 && x <= kBarX1) {
                continue;
            }
            // Nor is the hearth, which is masonry and already on fire.
            if (y == kHearthY && x >= kHearthX0 && x <= kHearthX1) {
                continue;
            }
            // Nor the partition the snug stands behind.
            if (x == kSnugX0 - 1) {
                continue;
            }
            tables.push_back(TilePos{x, y});
        }
    }
    return tables;
}

std::vector<TilePos> lanternTiles() {
    return {
        // Over the threshold, one for each door leaf: the first thing a crew
        // off a ship sees.
        TilePos{kDoorX0, kDoorY + 1},
        TilePos{kDoorX1, kDoorY + 1},
        // And over the counter, on the customers' side of it.
        TilePos{(kBarX0 + kBarX1) / 2, kBarY - 1},
    };
}

}  // namespace gull

std::string_view serviceResultName(ServiceResult result) noexcept {
    switch (result) {
        case ServiceResult::Served:
            return "served";
        case ServiceResult::NobodyThere:
            return "nobody there";
        case ServiceResult::Closed:
            return "closed";
        case ServiceResult::NoCoin:
            return "no coin";
        case ServiceResult::OutOfStock:
            return "out of stock";
        case ServiceResult::TooFar:
            return "too far";
        case ServiceResult::Barred:
            return "barred";
        case ServiceResult::Refused:
            return "refused";
    }
    return "?";
}

std::string_view counterRefusal(ServiceResult result, Goods goods) noexcept {
    const bool drink = goods == Goods::Drink;
    switch (result) {
        case ServiceResult::Served:
            return "";
        case ServiceResult::NobodyThere:
            return drink ? "THERE IS NOBODY BEHIND THE BAR."
                         : "THERE IS NOBODY AT THE STAIR TO ASK.";
        case ServiceResult::Closed:
            return "THE DOORS ARE SHUT.";
        case ServiceResult::NoCoin:
            return "YOUR PURSE WILL NOT COVER IT.";
        case ServiceResult::OutOfStock:
            // Gerta's own words for it, and the innkeeper's. Compare the
            // authored greetings in Tavern::talkToNearest.
            return drink ? "THE BARRELS ARE DRY UNTIL THE DOORS OPEN AGAIN."
                         : "EVERY BED IN THE HOUSE IS LET.";
        case ServiceResult::TooFar:
            return "TOO FAR OFF TO BE HEARD.";
        case ServiceResult::Barred:
            return "YOU HAVE BEEN PUT OUT OF THIS HOUSE.";
        case ServiceResult::Refused:
            return "NOT FOR YOU, NOT TONIGHT.";
    }
    return "";
}

std::string_view restRefusal(ServiceResult result) noexcept {
    switch (result) {
        case ServiceResult::Served:
            return "";
        case ServiceResult::NobodyThere:
            // Nothing to do with anybody being absent: sleep() answers this
            // when no room has been taken. The player is standing in a house
            // where none of the beds is theirs.
            return "NO BED HERE IS YOURS.";
        case ServiceResult::TooFar:
            return "NOT AT YOUR OWN BED-FOOT.";
        case ServiceResult::Closed:
            return "THE DOORS ARE SHUT.";
        case ServiceResult::NoCoin:
            return "YOUR PURSE WILL NOT COVER IT.";
        case ServiceResult::OutOfStock:
            return "EVERY BED IN THE HOUSE IS LET.";
        case ServiceResult::Barred:
            return "YOU HAVE BEEN PUT OUT OF THIS HOUSE.";
        case ServiceResult::Refused:
            return "NOT FOR YOU, NOT TONIGHT.";
    }
    return "";
}

std::string_view offenceName(Offence offence) noexcept {
    switch (offence) {
        case Offence::Brawled:
            return "brawled";
        case Offence::Stole:
            return "stole";
        case Offence::RefusedToLeave:
            return "refused to leave";
    }
    return "?";
}

std::string_view standingName(Standing standing) noexcept {
    switch (standing) {
        case Standing::Welcome:
            return "welcome";
        case Standing::BeingWarned:
            return "being warned";
        case Standing::Warned:
            return "warned";
        case Standing::BeingEjected:
            return "being ejected";
        case Standing::Barred:
            return "barred";
    }
    return "?";
}

// ---------------------------------------------------------------------------

Tavern::Tavern(const TileQuery& tiles, std::int32_t timeOfDaySeconds, std::uint64_t worldSeed,
               std::filesystem::path contentDir)
    : id_(SystemId::of("tavern.gilded_gull", "GULL")),
      tiles_(&tiles),
      path_(tiles, gull::kRegion),
      dialogue_(DialogueDirector::load(contentDir)),
      rng_(worldSeed, id_.salt()),
      worldSeed_(worldSeed),
      timeOfDay_(((timeOfDaySeconds % kSecondsPerDay) + kSecondsPerDay) % kSecondsPerDay) {
    startedAt_ = timeOfDay_;
    // The nemesis book reads the same registry the director does -- SHARED, not
    // a second load of the owner's file, so the two can never disagree about
    // which faction is index 2.
    nemesis_ = NemesisBook::load(contentDir, dialogue_.factionsShared());
    // KIT BUILD. The item registry off the same raws tree, the Kit sized to
    // it, and the raws' stands put on the tiles before anybody has taken a
    // step. An absent items.json is an empty registry: nothing to take, the
    // sheet prints IN HAND FISTS, and the game boots exactly as before.
    items_ = ItemRegistry::load(contentDir);
    guises_ = GuiseTable::load(contentDir);
    kit_.resize(items_.size());
    // SHOPS (2026-10-09). The counters, every shelf row checked against the
    // registry -- a fixed thing, a sack good or an id items.json does not have
    // is dropped -- and every keeper against notables.json, by name.
    shops_ = ShopRaws::load(contentDir);
    shops_.prune(
        [this](const std::string& id) {
            const ItemDef* item = items_.find(id);
            return item != nullptr && !item->fixed && item->contraband.empty() && item->royals > 0;
        },
        [this](const std::string& keeper) { return dialogue_.notables().find(keeper) != nullptr; });
    shopStock_.seed(shops_);
    picksItem_ = items_.indexOf("picks");
    baleItem_ = items_.indexOf("bale");
    seedStands();
    buildRoster();
    // Tonight's boat, and tonight's work. Both are posted before anybody has
    // taken a step, so a session that opens at ten at night opens on a board
    // that has been up since the doors did.
    // THE BOARD FIRST, THEN THE BOAT. The order is load-bearing since S7:
    // drawBaleGoods reads tonight's offers to decide what a hull landed, so a
    // boat drawn before the board was posted would be a boat that had nothing
    // to read.
    dialogue_.postContracts(dayNumber(), rng_.world_seed());
    drawBaleGoods();
    applySchedules();
    // Everybody whose shift has already started is AT their post, not walking
    // in from the street: a session that opens at eight in the evening opens on
    // a room that has been busy for two hours.
    for (Actor& actor : actors_) {
        if (actor.present()) {
            actor.placeAt(actor.destinationX(), actor.destinationY(), actor.destinationBand());
        }
    }
    applySchedules();
}

void Tavern::buildRoster() {
    actors_.clear();
    actors_.reserve(kStaff.size() + kPatrons.size());
    std::int32_t nextId = 1;  // 0 is the player, always.

    const auto add = [this, &nextId](const RosterEntry& entry) {
        // Everyone starts off shift, out on the quay, and walks in when their
        // hours begin. Spread along the apron so an arriving crowd is a crowd
        // and not a stack.
        const std::int32_t arriveX = gull::kStreetX + (nextId % 5) - 2;
        Actor actor(nextId, entry.name, entry.epithet, entry.role, arriveX, gull::kStreetY,
                    gull::kGroundBand);
        ScheduleBlock block;
        block.fromSecond = entry.fromSecond;
        block.toSecond = entry.toSecond;
        block.postX = entry.postX;
        block.postY = entry.postY;
        block.postBand = gull::kGroundBand;
        block.activity = entry.activity;
        actor.schedule().add(block);
        actor.setCoin(entry.coin);
        actors_.push_back(std::move(actor));
        ++nextId;
    };

    for (const RosterEntry& entry : kStaff) {
        add(entry);
    }
    for (const RosterEntry& entry : kPatrons) {
        add(entry);
    }

    // And tonight's rats, appended AFTER every person, so an actor id is still
    // a stable index into a roster that has only ever grown at the end.
    for (const VerminPost& post : kVerminPosts) {
        Actor rat(nextId, "Rat", "on the skirting", ActorRole::Vermin, post.x, post.y,
                  gull::kGroundBand);
        ScheduleBlock block;
        block.fromSecond = kVerminFrom;
        block.toSecond = kVerminUntil;
        block.postX = post.x;
        block.postY = post.y;
        block.postBand = gull::kGroundBand;
        block.activity = Activity::Working;
        rat.schedule().add(block);
        rat.setHealth(kVerminHealth, kVerminHealth);
        actors_.push_back(std::move(rat));
        ++nextId;
    }
}

// ---------------------------------------------------------------------------
// the clock
// ---------------------------------------------------------------------------

bool Tavern::isOpen() const noexcept {
    return withinDayWindow(timeOfDay_, gull::kOpensAt, gull::kClosesAt);
}

bool Tavern::fireLit() const noexcept {
    return withinDayWindow(timeOfDay_, gull::kFireLitFrom, gull::kFireLitUntil);
}

std::vector<gull::HouseLight> Tavern::houseLights() const {
    std::vector<gull::HouseLight> lights;
    if (fireLit()) {
        // GUARDED, and the guard is the point: `for (x = X0; x <= X1; ++x)` with
        // X0 past X1 is an EMPTY loop, so an inverted hearth range would put the
        // fire out with nothing red anywhere. The S2 review found exactly that.
        if (gull::kHearthX0 <= gull::kHearthX1) {
            for (std::int32_t x = gull::kHearthX0; x <= gull::kHearthX1; ++x) {
                lights.push_back(
                    gull::HouseLight{x, gull::kHearthY, gull::kGroundBand, gull::LightKind::Hearth});
            }
        }
    }
    if (isOpen()) {
        for (const gull::TilePos& table : gull::taproomTables(*tiles_)) {
            lights.push_back(gull::HouseLight{table.x, table.y, gull::kGroundBand,
                                              gull::LightKind::Candle});
        }
        for (const gull::TilePos& hook : gull::lanternTiles()) {
            lights.push_back(
                gull::HouseLight{hook.x, hook.y, gull::kGroundBand, gull::LightKind::Lantern});
        }
    }
    return lights;
}

void Tavern::setTimeOfDay(std::int32_t secondOfDay) noexcept {
    timeOfDay_ = ((secondOfDay % kSecondsPerDay) + kSecondsPerDay) % kSecondsPerDay;
}

// VERIFICATION GAP (S2): skipTo FAKES the hours it skips. Nothing that would
// have happened in them happens -- no drinks poured, no wages spent, no patron
// walking home. The cellar is restocked and everybody is teleported to wherever
// their rota says they should be. A night asleep is therefore not the same
// world as a night watched, and no test asserts it should be.
//
// S3 note: what it deliberately does NOT touch is the social ledger. Sleeping
// a night does not make anybody forget you robbed them.
void Tavern::skipTo(std::int32_t secondOfDay) {
    // STANCE (lower rule 3): sleeping -- and every other jump of the clock
    // that passes through here: a wait, a travel, a night in the cell, the
    // blackout after a defeat -- lowers the hands. Nobody sleeps fists up.
    lowerPlayerHands();
    // How long the jump actually was, forward round the clock face. Heat cools
    // for every one of those seconds: a night asleep IS a night the ward had to
    // forget in, and that is the one thing skipTo has always been allowed to
    // fake honestly.
    const std::int32_t wrapped =
        ((secondOfDay % kSecondsPerDay) + kSecondsPerDay) % kSecondsPerDay;
    const std::int32_t forward =
        wrapped >= timeOfDay_ ? wrapped - timeOfDay_ : kSecondsPerDay - timeOfDay_ + wrapped;
    elapsed_ += forward;
    dialogue_.crimes().cool(elapsed_);
    if (persona_.active()) {
        persona_.cool(elapsed_);
    }
    setTimeOfDay(secondOfDay);
    // A night has gone by in one step, so the cellar has been restocked and the
    // room re-seated. Nothing in between is simulated and this is the one place
    // that is true -- see the header on what the tavern does not model.
    drinkStock_ = kOpeningStock;
    balesInSnug_ = kBalesPerNight;
    applySchedules();
    for (Actor& actor : actors_) {
        if (actor.present()) {
            actor.placeAt(actor.destinationX(), actor.destinationY(), actor.destinationBand());
        } else {
            actor.placeAt(gull::kStreetX + (actor.id() % 5) - 2, gull::kStreetY,
                          gull::kGroundBand);
        }
    }
    applySchedules();
    // HELD-EFFECTS BUILD: a hold is on the absolute clock, so the night this
    // jump skipped ran it out -- swept here, not paused, for the same honesty
    // heat cooling above claims. A quarter-hour tuning does not survive a
    // night in a rented bed. Phase 11: mid-flight bolts dissipate across a skip.
    bolts_.clear();
    sweepHeldEffects();
}

// ---------------------------------------------------------------------------
// the player, as this room sees them
// ---------------------------------------------------------------------------

void Tavern::setPlayer(std::int32_t xQ8, std::int32_t yQ8, std::int32_t band) noexcept {
    if (!playerKnown_) {
        // The band the player STARTED on is not an arrival anywhere. Seeded on
        // the first sighting so a session that spawns on the lead does not
        // credit itself with a roof-run for standing still -- see
        // settleLanding, which is the only thing that raises this afterwards.
        highestBand_ = band;
    }
    playerX_ = xQ8;
    playerY_ = yQ8;
    playerBand_ = band;
    playerKnown_ = true;
}

void Tavern::setPlayerCombat(Weapon weapon, Intent intent) noexcept {
    // KIT BUILD. The sheet that arms a hand DIRECTLY outranks the Kit: the
    // hand row is bared so playerWeapon() reads the byte set here and not a
    // cudgel worn an hour ago. The tests and the drives that stage a fight
    // by class keep reading exactly what they set.
    kit_.bare(ItemSlot::Hand);
    playerWeapon_ = weapon;
    playerIntent_ = intent;
}

bool Tavern::grantPlayerWeapon(std::string_view weaponId) noexcept {
    // The roster is deliberately the ids the world can actually hand over,
    // not the enum: "fists" is not a thing anyone grants, and Edged arriving
    // through a reward string would put a fight on the LETHAL side of the
    // brawl line by way of a typo-sized diff. See the header.
    //
    // KIT BUILD: the id is a registry row first. THE EVICTOR goes into the
    // Kit and onto the hand as a THING -- weighed, printed, droppable --
    // past the load rule (a reward that would not fit still fits: a case
    // beat has no refusal line to speak, and the legs simply slow).
    if (items_.find(weaponId) != nullptr) {
        const std::int32_t index = items_.indexOf(weaponId);
        const ItemDef* item = items_.at(index);
        if (item == nullptr || item->slot != ItemSlot::Hand || item->fixed) {
            return false;
        }
        kit_.add(index, 1);
        return kit_.wear(items_, index);
    }
    if (weaponId == kEvictorWeaponId) {
        playerWeapon_ = Weapon::Evictor;
        return true;
    }
    return false;
}

std::int32_t Tavern::takePlayerShoveX() noexcept {
    return std::exchange(shoveX_, 0);
}
std::int32_t Tavern::takePlayerShoveY() noexcept {
    return std::exchange(shoveY_, 0);
}

bool Tavern::playerInside() const noexcept {
    return playerKnown_ && gull::insideFootprint(q8_tile(playerX_), q8_tile(playerY_));
}

// ---------------------------------------------------------------------------
// who is in the room
// ---------------------------------------------------------------------------

const Actor* Tavern::actorById(std::int32_t id) const noexcept {
    for (const Actor& actor : actors_) {
        if (actor.id() == id) {
            return &actor;
        }
    }
    return nullptr;
}

Actor* Tavern::mutableActorById(std::int32_t id) noexcept {
    for (Actor& actor : actors_) {
        if (actor.id() == id) {
            return &actor;
        }
    }
    return nullptr;
}

std::int32_t Tavern::presentCount() const noexcept {
    std::int32_t count = 0;
    for (const Actor& actor : actors_) {
        // PEOPLE. A rat in the corner is not one of the fourteen, does not make
        // the room busier and is not somebody the frame is counting.
        if (actor.present() && actor.role() != ActorRole::Vermin) {
            ++count;
        }
    }
    return count;
}

std::int32_t Tavern::verminPresent() const noexcept {
    std::int32_t count = 0;
    for (const Actor& actor : actors_) {
        if (actor.present() && actor.role() == ActorRole::Vermin) {
            ++count;
        }
    }
    return count;
}

std::int32_t Tavern::verminFirstId() const noexcept {
    for (const Actor& actor : actors_) {
        if (actor.role() == ActorRole::Vermin) {
            return actor.id();
        }
    }
    return 0;
}

std::int32_t Tavern::patronCount() const noexcept {
    std::int32_t count = 0;
    for (const Actor& actor : actors_) {
        if (actor.present() && actor.role() == ActorRole::Patron) {
            ++count;
        }
    }
    return count;
}

std::int32_t Tavern::noise() const noexcept {
    // Staff make a room busy; patrons make it LOUD. An empty room at dawn is
    // silent and pay night is a wall of it.
    const std::int32_t level = presentCount() * 5 + patronCount() * 7;
    return std::min(100, level);
}

const Actor* Tavern::nearestTo(std::int32_t xQ8, std::int32_t yQ8,
                               std::int32_t reachQ8) const noexcept {
    const Actor* best = nullptr;
    std::int32_t bestDistance = reachQ8 + 1;
    for (const Actor& actor : actors_) {
        // isFloored, not just Downed: a corpse is skipped by conversation,
        // greeting and targeting exactly as a downed man is (a dead man closes
        // no cases and answers no questions).
        if (!actor.present() || isFloored(actor.activity())) {
            continue;
        }
        // NEAREST PERSON. Everything that asks this -- talking, greeting, the
        // conversation surface -- means somebody, and a rat has nothing to say.
        // What DOES want a rat asks for one by name; see downedVerminInReach
        // and playerPunchNearest.
        if (actor.role() == ActorRole::Vermin) {
            continue;
        }
        const std::int32_t distance = actor.distanceTo(xQ8, yQ8);
        // Ties break on the lower id, so "nearest" is a total order and two
        // runs cannot disagree about who answered.
        if (distance < bestDistance) {
            bestDistance = distance;
            best = &actor;
        }
    }
    return best;
}

Actor* Tavern::findRole(ActorRole role, bool presentOnly) noexcept {
    for (Actor& actor : actors_) {
        if (actor.role() == role && (!presentOnly || actor.present())) {
            return &actor;
        }
    }
    return nullptr;
}

const Actor* Tavern::findRole(ActorRole role, bool presentOnly) const noexcept {
    for (const Actor& actor : actors_) {
        if (actor.role() == role && (!presentOnly || actor.present())) {
            return &actor;
        }
    }
    return nullptr;
}

std::int32_t Tavern::speedFor(const Actor& actor) const noexcept {
    if (actor.routing()) {
        // A man breaking off for the street is not strolling.
        return kActorPurposefulSpeed;
    }
    switch (actor.activity()) {
        case Activity::Warning:
        case Activity::Ejecting:
        case Activity::Brawling:
            return kActorPurposefulSpeed;
        default:
            return kActorWalkSpeed;
    }
}

// ---------------------------------------------------------------------------
// the two clocks
// ---------------------------------------------------------------------------

void Tavern::stepMovement() {
    for (Actor& actor : actors_) {
        if (!actor.present() || isFloored(actor.activity())) {
            continue;
        }
        // VOICE LANE: THE ADDRESS. The one you are talking to HOLDS for the
        // talk -- stands where the conversation found them and keeps their
        // face to you, so a conversation reads as being looked at rather
        // than as a panel opened over somebody walking off to their post.
        // Only the peaceable activities hold: a bouncer mid-warning, a man
        // in the fight and a Closing watchman all have somewhere to be that
        // outranks a chat, and the rota, the brawl and the arrest keep them.
        // DERIVED, NOT STORED: the hold reads talkingToId_ (hashed since S3)
        // and adds no field, and the gate's workload opens and closes its
        // conversation inside one tick with no movement step between, so
        // the tavern baseline reads exactly what it read.
        if (holdsForTalk(actor)) {
            actor.faceToward(playerX_, playerY_);
            continue;
        }
        actor.step(path_, speedFor(actor));
    }

    // ACTION-COMBAT BUILD: the player's swing machine and the NPC swing cadence
    // both run on the movement step, not the 1 Hz tick. Driven here so every
    // owner of the step loop -- the client, the tests, the scripted drives --
    // gets them without wiring a second call. The player's position and facing
    // for this step were pushed by setPlayer/setPlayerYaw before this call.
    stepPlayerCombat();
    stepBrawl();
    stepBolts();

    // THE RUN LANDS AT THE THRESHOLD, and it is a transition rather than a
    // state: a bale that is out of the house is out, and standing in the street
    // holding one is not a second run. Checked every movement step rather than
    // every second, because a body crosses a doorway in a third of one and a
    // tick would miss it.
    const bool inside = playerInside();
    CrimeLedger& crimes = dialogue_.crimes();
    if (wasInside_ && !inside && crimes.carryingBale()) {
        const bool seen = witnessCount(kPlayerActorId) > 0;
        // WHOSE BALE IS IT. With no job open for what is in it, the boat's own
        // buyer is waiting at the corner and the flat runner's fee is the pay
        // -- which is exactly what S5 did and what its cases still assert. With
        // a job open, the sack comes off your shoulder into your own and the
        // contract is what pays, because being paid twice for one bale would
        // make the snug a faucet with extra steps.
        bool ownBuyer = true;
        for (const Contract& row : dialogue_.contracts().contracts()) {
            if (row.live() && row.good == crimes.baleGood()) {
                ownBuyer = false;
                break;
            }
        }
        const std::int32_t pay = crimes.deliverBale(ownBuyer);
        playerCoin_ = wrap_add(playerCoin_, pay);
        dialogue_.setPlayerCoin(playerCoin_);
        noteCrimeUnderPersona(Crime::Smuggle, seen, kPlayerActorId);
        if (seen) {
            spreadWitness(kPlayerActorId, Deed::Robbed);
        }
    }
    wasInside_ = inside;
    // S9. One movement step of forgetting: the noise a probe or a snapped pick
    // made fades out over kNoiseFadeSteps. Done last so the delivery above is
    // judged against the noise that was in the air when it happened.
    stealth_.step();
}

void Tavern::tick(const TickContext& context) {
    // Rebound rather than replaced: the engine's source and ours derive from
    // the same (seed, salt, tick) chain, so this keeps the two in step and
    // keeps the tavern usable outside an engine.
    rng_.begin_tick(static_cast<std::uint64_t>(context.tick()));
    tick_ = context.tick();
    advanceSecond();
}

void Tavern::advanceSecond() {
    timeOfDay_ = (timeOfDay_ + 1) % kSecondsPerDay;
    ++elapsed_;
    // The ward forgets, slowly. Charged against elapsed_ and not against the
    // clock on the wall, because the clock wraps at midnight and a memory that
    // wrapped with it would hand the Watch a clean sheet every night.
    dialogue_.crimes().cool(elapsed_);
    if (persona_.active()) {
        persona_.cool(elapsed_);
    }
    // A new day is new work. refresh() answers instantly on a day it has
    // already posted, so this is a comparison and not a rebuild.
    //
    // BEFORE THE RESTOCK, not after. The boat reads the board -- see
    // drawBaleGoods -- so the board has to be tonight's before the hull is.
    dialogue_.postContracts(dayNumber(), rng_.world_seed());
    // RADIANT BUILD: and new errands, when the room knows the district's own
    // people. The same comparison-not-rebuild contract; on the day the clock
    // turns, the board binds its nouns to wherever those bodies are actually
    // standing at that instant, which is the generator's whole design.
    if (wardPeople_ != nullptr) {
        dialogue_.postRadiant(dayNumber(), rng_.world_seed(), *wardPeople_);
    }
    if (timeOfDay_ == gull::kOpensAt) {
        drinkStock_ = kOpeningStock;
        balesInSnug_ = kBalesPerNight;
        drawBaleGoods();
        // A fresh night brings fresh vermin, exactly as it brings fresh
        // barrels. Both are what stop their trade being a faucet.
        scalpedVermin_ = 0;
        rentedRoom_ = -1;
    }
    // Somebody put on the floor comes round. A brawl is not a killing, so a
    // downed patron is a patron who gets up in a minute or two with a headache
    // and a quarter of their health -- and then walks back to their stool,
    // because the schedule is still theirs.
    for (Actor& actor : actors_) {
        if (actor.activity() != Activity::Downed) {
            continue;
        }
        if (actor.role() == ActorRole::Vermin) {
            // A rat on the floor stays on the floor. It is the one body in this
            // room that does not get up with a headache, because it is the one
            // body somebody is going to skin.
            continue;
        }
        actor.setHealth(actor.hp() + 1, actor.hpMax());
        if (actor.hp() * 4 >= actor.hpMax()) {
            actor.setActivity(Activity::Walking);
        }
    }

    applySchedules();
    tickBouncers();
    tickWatch();
    tickBrawl();
    // After the brawl on purpose: a scald's dose lands on the hp the second's
    // blows left behind, so the two cannot disagree about ordering between
    // runs.
    tickSpellwork();
    // HELD-EFFECTS BUILD: the holds run out on the same cadence the trickles
    // deliver on -- one sweep a second, and the sheet re-derives the moment
    // a row lapses.
    sweepHeldEffects();
    tickPatrons();
    tickVermin();
}

std::int32_t Tavern::dayNumber() const noexcept {
    // Monotonic across midnight AND across a night in a cell: elapsed_ counts
    // every simulated second this room has run including the ones a skip
    // jumped, and the wall clock's wrap is not in it. A deadline measured
    // against timeOfDay_ would be a deadline nobody could ever miss.
    return static_cast<std::int32_t>((static_cast<std::int64_t>(startedAt_) + elapsed_) /
                                     kSecondsPerDay);
}

void Tavern::skipHours(std::int32_t hours) {
    const std::int32_t forward = std::max(0, hours);
    // Whole days first, because skipTo can only ever carry the room round one
    // face of the clock and a sentence is measured in nights.
    elapsed_ += static_cast<std::int64_t>(forward / 24) * kSecondsPerDay;
    skipTo((timeOfDay_ + (forward % 24) * 3600) % kSecondsPerDay);
}

void Tavern::drawBaleGoods() noexcept {
    // A boat brings a boat's cargo: powder, spirit or bales. It does not bring
    // rats and it does not bring somebody's christening cup, so the draw is
    // over exactly the three the harbour actually lands.
    //
    // WHAT THE WARD ORDERED COMES FIRST. Tonight's board is already posted by
    // the time the doors open, and every offer on it names a good. The wanted
    // set is those goods, filtered to the three a hull carries; a bale is drawn
    // from that set when it is non-empty, and from all three when it is not.
    // Without this, S6's snug landed six units of one good chosen by a coin
    // that had never read the board -- and most of the board was undeliverable.
    std::array<Contraband, kBoatGoodCount> wanted{};
    std::int32_t wantedCount = 0;
    for (const Contract& row : dialogue_.contracts().contracts()) {
        if (row.state != ContractState::Offered && row.state != ContractState::Taken) {
            continue;
        }
        const std::int32_t index = static_cast<std::int32_t>(row.good);
        if (index < 1 || index > kBoatGoodCount) {
            // Scalps and pieces are not cargo. The ward's own rats supply the
            // one and somebody's strongbox supplies the other.
            continue;
        }
        bool seen = false;
        for (std::int32_t i = 0; i < wantedCount; ++i) {
            seen = seen || wanted[static_cast<std::size_t>(i)] == row.good;
        }
        if (!seen) {
            wanted[static_cast<std::size_t>(wantedCount)] = row.good;
            ++wantedCount;
        }
    }
    for (std::int32_t bale = 0; bale < kBalesPerNight; ++bale) {
        const std::uint64_t roll = rng_.draw(0xBA1EU, playerActionSeq_ + bale);
        if (wantedCount > 0) {
            baleGoods_[static_cast<std::size_t>(bale)] =
                wanted[static_cast<std::size_t>(roll % static_cast<std::uint64_t>(wantedCount))];
        } else {
            baleGoods_[static_cast<std::size_t>(bale)] =
                static_cast<Contraband>(1 + static_cast<std::int32_t>(roll % kBoatGoodCount));
        }
    }
}

void Tavern::applySchedules() {
    // WATCH & RHYTHM BUILD -- THE ROOM STANDS BACK, and stays back. The
    // stand-back itself is one move on the escalation edge (standBack); what
    // holds it is this: while a lethal fight is live nobody keeps the rota --
    // nobody walks back to a stool three tiles from a drawn blade, nobody
    // arrives, nobody clocks off through the middle of it. Computed once a
    // second, draw-free.
    const bool roomStandsBack = lethalFightLive();
    for (Actor& actor : actors_) {
        // Trouble outranks the rota. A bouncer mid-ejection does not clock off,
        // and somebody on the floor is not walking anywhere.
        switch (actor.activity()) {
            case Activity::Warning:
            case Activity::Ejecting:
            case Activity::Brawling:
            case Activity::Downed:
            // A corpse keeps no schedule: it never resumes the rota, exactly
            // as a downed man does not walk anywhere (it simply never gets up).
            case Activity::Dead:
                continue;
            default:
                break;
        }
        // A routing man is walking OUT, and keeps walking out until the fight
        // he ran from is over (tickBrawl clears the flag); and a room standing
        // back holds where it stands.
        if (actor.routing() || roomStandsBack) {
            continue;
        }

        if (actor.role() == ActorRole::Vermin) {
            // A rat that has been skinned does not get up and is not replaced
            // until the boat, the barrels and the vermin are all restocked
            // together at opening. This is what stops the ward's bounty being
            // a coin faucet with whiskers.
            const std::int32_t bit = 1 << (actor.id() - verminFirstId());
            if ((scalpedVermin_ & bit) != 0) {
                actor.setActivity(Activity::Away);
                continue;
            }
        }

        const ScheduleBlock* block = actor.schedule().at(timeOfDay_);
        if (block != nullptr) {
            if (!actor.present()) {
                // Arriving: appear on the quay outside and walk in the door.
                actor.placeAt(gull::kStreetX + (actor.id() % 5) - 2, gull::kStreetY,
                              gull::kGroundBand);
                actor.setActivity(Activity::Walking);
            }
            // S8: A MAN WITH A GRUDGE STOPS KEEPING HIS OWN HOURS. Past
            // kHuntsAtGrudge the rota is still what puts him in the building,
            // and where he stands once he is in it is wherever the player is.
            // He is not attacking -- the brawl rules are unchanged and it still
            // takes a punch to start one -- he is simply there, every time you
            // turn round, which is what a nemesis is for.
            const Nemesis* rival = nemesis_.of(actor.id());
            if (rival != nullptr && rival->hunts() && playerKnown_ && playerInside() &&
                playerBand_ == block->postBand) {
                actor.setDestination(q8_tile(playerX_), q8_tile(playerY_), playerBand_);
                actor.setActivity(actor.atDestination() ? Activity::Watching
                                                        : Activity::Walking);
                actor.faceToward(playerX_, playerY_);
                continue;
            }
            actor.setDestination(block->postX, block->postY, block->postBand);
            actor.setActivity(actor.atDestination() ? block->activity : Activity::Walking);
            if (actor.atDestination() && actor.role() == ActorRole::Bartender) {
                // Behind the bar means facing across it.
                actor.setFacing(kFacingNorth);
            }
            continue;
        }

        if (!actor.present()) {
            continue;
        }
        // Off shift: out of the door and away. Away means gone from the room,
        // not standing in the street all night.
        actor.setDestination(gull::kStreetX, gull::kStreetY, gull::kGroundBand);
        if (!gull::insideFootprint(actor.tileX(), actor.tileY()) && actor.atDestination()) {
            actor.setActivity(Activity::Away);
        } else {
            actor.setActivity(Activity::Walking);
        }
    }
}

// ---------------------------------------------------------------------------
// the door policy
// ---------------------------------------------------------------------------

Actor* Tavern::onDutyBouncerNearestPlayer() noexcept {
    Actor* best = nullptr;
    std::int32_t bestDistance = 0;
    for (Actor& actor : actors_) {
        if (actor.role() != ActorRole::Bouncer || !actor.present() ||
            isFloored(actor.activity())) {
            continue;
        }
        const std::int32_t distance = actor.distanceTo(playerX_, playerY_);
        if (best == nullptr || distance < bestDistance) {
            best = &actor;
            bestDistance = distance;
        }
    }
    return best;
}

const Actor* Tavern::respondingBouncer() const noexcept {
    return respondingBouncerId_ < 0 ? nullptr : actorById(respondingBouncerId_);
}

void Tavern::reportOffence(Offence offence) {
    ++offences_;
    switch (standing_) {
        case Standing::Welcome:
            standing_ = Standing::BeingWarned;
            respondingBouncerId_ = -1;
            break;
        case Standing::BeingWarned:
        case Standing::Warned:
            // Told once. There is no third position between "warned" and
            // "out", and refusing to leave is the same answer as swinging
            // again -- which is the whole of the door policy.
            standing_ = Standing::BeingEjected;
            break;
        case Standing::BeingEjected:
        case Standing::Barred:
            break;
    }
    if (offence == Offence::RefusedToLeave && standing_ == Standing::Warned) {
        standing_ = Standing::BeingEjected;
    }
}

void Tavern::tickBouncers() {
    if (standing_ == Standing::Barred) {
        if (barredUntilTick_ >= 0 && elapsed_ >= barredUntilTick_) {
            standing_ = Standing::Welcome;
            offences_ = 0;
            barredUntilTick_ = -1;
            respondingBouncerId_ = -1;
        }
        return;
    }
    if (standing_ == Standing::Welcome) {
        return;
    }

    // KIT BUILD, a corpse-convention fix found by the --kit line: isFloored,
    // not Downed alone. A responder the player KILLED was still the
    // responder here, and the ladder's setActivity below stood him back up
    // -- a corpse that never stands (COMBAT-ACTION-SPEC 4.4) was standing
    // at the door again the next second, and could be talked to.
    Actor* responder = respondingBouncerId_ < 0 ? nullptr : mutableActorById(respondingBouncerId_);
    if (responder == nullptr || !responder->present() ||
        isFloored(responder->activity())) {
        responder = onDutyBouncerNearestPlayer();
        respondingBouncerId_ = responder == nullptr ? -1 : responder->id();
    }
    if (responder == nullptr) {
        // Nobody on the door. The house minds, and can do nothing about it
        // until somebody comes on shift -- which is what a rota is for.
        // KIT BUILD: and the last man's warning comes off the row -- a dead
        // bouncer's "THE DOOR." stood on the alert row for the rest of the
        // evening once the --kit line had put him down; whoever takes the
        // door next speaks his own.
        lastWarning_.clear();
        return;
    }
    // WATCH & RHYTHM BUILD -- BOUNCERS REFUSE STEEL (COMBAT-ACTION-SPEC.md
    // section 6: "bouncers do not wade into steel"). The ejection ladder is
    // a door policy for a bar fight; it does not walk a man with a cudgel
    // into a lethal one. While the fight is lethal the responder holds the
    // door -- the tile inside the threshold -- faces it, and the ladder
    // stands where it stands until the fight is over. A bouncer who is
    // ALREADY in it (the player swung at him) is a brawler and stepBrawl
    // has him; the door is somebody else's.
    if (lethalFightLive() &&
        std::find(brawlers_.begin(), brawlers_.end(), responder->id()) == brawlers_.end()) {
        responder->setActivity(Activity::Watching);
        responder->setDestination(gull::kDoorX0, gull::kDoorY + 1, gull::kGroundBand);
        responder->faceToward(playerX_, playerY_);
        return;
    }

    switch (standing_) {
        case Standing::BeingWarned: {
            responder->setActivity(Activity::Warning);
            responder->faceToward(playerX_, playerY_);
            if (responder->distanceTo(playerX_, playerY_) > kWarnRadius) {
                responder->setDestination(q8_tile(playerX_), q8_tile(playerY_), playerBand_);
            } else {
                // Close enough to be heard. Stop THERE rather than walking into
                // the man you are talking to.
                responder->setDestination(responder->tileX(), responder->tileY(),
                                          responder->band());
                standing_ = Standing::Warned;
                warnedAtTick_ = tick_;
                ++warningsGiven_;
                // OUT OF THE RAWS, NOT OUT OF THIS FILE. S6 shipped a
                // hardcoded English sentence here -- a spoken line composed by
                // whoever wrote the door policy -- in a project whose stated
                // discipline (contract.hpp) is that not one proper noun in a
                // system's output is chosen by a programmer. It is authored
                // now, in content/raws/barks/house_barks.json, and it rotates
                // on how many warnings this house has given, so a bouncer does
                // not say the same sentence twice in a night.
                lastWarning_ = responder->name() + ": " +
                               std::string(dialogue_.barks().line(
                                   dialogue_.barks().resolve({std::string("house.warning")}),
                                   warningsGiven_));
            }
            break;
        }
        case Standing::Warned: {
            if (!playerInside()) {
                // Took the warning. The house lets it go.
                standing_ = Standing::Welcome;
                responder->setActivity(Activity::Watching);
                respondingBouncerId_ = -1;
                break;
            }
            // Still Warning, not Watching: the schedule skips an actor in a
            // trouble activity, and a bouncer who wandered back to his post
            // during the grace would have to cross the room again.
            responder->setActivity(Activity::Warning);
            responder->setDestination(responder->tileX(), responder->tileY(),
                                      responder->band());
            responder->faceToward(playerX_, playerY_);
            // The rope is the WARD'S, not a constant: a district whose Watch
            // has lost its grip is a district whose houses stop waiting.
            if (tick_ - warnedAtTick_ >= graceSecondsForPlayer()) {
                // Still here. That is the refusal, and it needs no separate
                // report from the client.
                standing_ = Standing::BeingEjected;
            }
            break;
        }
        case Standing::BeingEjected: {
            responder->setActivity(Activity::Ejecting);
            responder->setDestination(q8_tile(playerX_), q8_tile(playerY_), playerBand_);
            responder->faceToward(playerX_, playerY_);
            if (!playerInside()) {
                standing_ = Standing::Barred;
                ++timesEjected_;
                // CHARGED AGAINST elapsed_ AND NOT tick_, since S8, and it
                // is the same correction S6 made to the Watch's heat for the
                // same reason: tick_ counts ticks that were RUN and elapsed_
                // counts simulated seconds INCLUDING the ones a skipTo jumped.
                // A player who was put out of the door and then slept a night
                // in a rented bed came back to a house that still had not
                // forgotten, because the clock the door policy read had not
                // moved. A night is a night.
                barredUntilTick_ = elapsed_ + kBarredSeconds;
                responder->setActivity(Activity::Watching);
                respondingBouncerId_ = -1;
                brawlers_.clear();
                break;
            }
            if (responder->distanceTo(playerX_, playerY_) > kMeleeReach) {
                break;
            }
            // Hands on. The shove goes along the route OUT, not along the line
            // from the bouncer, so somebody being put out of a taproom goes
            // through the door rather than into the far wall.
            const PathStep next = path_.firstStepToward(
                PathStep{q8_tile(playerX_), q8_tile(playerY_), playerBand_},
                PathStep{gull::kStreetX, gull::kStreetY, gull::kGroundBand});
            const std::int32_t dxT = next.x - q8_tile(playerX_);
            const std::int32_t dyT = next.y - q8_tile(playerY_);
            if (dxT == 0 && dyT == 0) {
                break;
            }
            const std::int32_t impulse = (dxT != 0 && dyT != 0)
                                             ? diagonalScaled(kEjectionShove)
                                             : kEjectionShove;
            shoveX_ = wrap_add(shoveX_, dxT * impulse);
            shoveY_ = wrap_add(shoveY_, dyT * impulse);
            break;
        }
        default:
            break;
    }
}

// ---------------------------------------------------------------------------
// the fight
// ---------------------------------------------------------------------------

std::vector<Fighter> Tavern::currentFight() const {
    std::vector<Fighter> fighters;
    Fighter player;
    player.actorId = kPlayerActorId;
    player.weapon = playerWeapon();
    player.intent = playerIntent_;
    player.hp = playerHp_;
    player.hpMax = playerHpMax_;
    fighters.push_back(player);
    for (const std::int32_t id : brawlers_) {
        if (const Actor* actor = actorById(id); actor != nullptr) {
            fighters.push_back(actor->asFighter());
        }
    }
    return fighters;
}

std::uint64_t Tavern::drawForPlayerAction() noexcept {
    playerActionSeq_ = wrap_add(playerActionSeq_, 1);
    return rng_.draw(static_cast<std::uint64_t>(kPlayerActorId) + 0x9E37U, playerActionSeq_);
}

Tavern::PunchResult Tavern::playerPunchNearest() {
    PunchResult result;
    // PHASE 9: the legacy tap is a player swing too, so it reaches as far as
    // the held grip does (kMeleeReach one-handed, as it always was).
    const std::int32_t reach = playerReachQ8();
    const Actor* found = nearestTo(playerX_, playerY_, reach);
    // A RAT IS A TARGET AND A PERSON IS NOT NECESSARILY ONE. nearestTo answers
    // with people, because everything else that asks it means somebody; a fist
    // wants whichever of the two is actually closer.
    const Actor* quarry = nearestVerminTo(playerX_, playerY_, reach);
    if (quarry != nullptr &&
        (found == nullptr || quarry->distanceTo(playerX_, playerY_) <
                                 found->distanceTo(playerX_, playerY_))) {
        found = quarry;
    }
    if (found == nullptr) {
        return result;
    }
    if (found->role() == ActorRole::Vermin) {
        // Killing vermin under a captains' roof is not a brawl and the house
        // has no opinion about it: no offence is reported, nobody is told, and
        // the fight classifier is never asked. Every one of those omissions is
        // deliberate and this is where they are stated.
        Actor* rat = mutableActorById(found->id());
        if (rat == nullptr) {
            return result;
        }
        result.swung = true;
        raisePlayerHands();  // STANCE: a swing thrown is a swing thrown
        result.targetId = rat->id();
        result.targetName = rat->name();
        Fighter prey = rat->asFighter();
        // FATIGUE BUILD: the swing is powered by the wind it was thrown on --
        // term read first, then the cost paid -- and MGT's reader rides the
        // damage. Same draw, same order; see strike()'s own header.
        const std::int32_t swingTerm = fatigue_.termQ8();
        fatigue_.drain(kPunchFatiguePoints * kFatiguePointFine);
        result.blow = strikeAsPlayer(prey, drawForPlayerAction(),
                                     meleeDamageBonus(effectiveAttributes().value(AttributeId::Might)),
                                     swingTerm);
        rat->setHealth(prey.hp, prey.hpMax);
        rat->setActivity(result.blow.downed ? Activity::Downed : Activity::Walking);
        return result;
    }
    Actor* target = mutableActorById(found->id());
    if (target == nullptr) {
        return result;
    }
    result.swung = true;
    raisePlayerHands();  // STANCE: the legacy tap raises the hands like any swing
    result.targetId = target->id();
    result.targetName = target->name();

    // Phase 11 (B1): clear Calm BEFORE joinBrawl so fight classification,
    // Closing-watchman Intent::Kill, escalation, and steel-out refusal all
    // fire on the first blow rather than being skipped by Calm's early return.
    if (moraleOffsetOf(target->id()) > 0) {
        clearMoraleHold(target->id());
    }
    joinBrawl(*target);

    // THE RULE, at the only moment it matters: before the blow lands.
    const std::vector<Fighter> fighters = currentFight();
    result.fight = classifyFight(fighters);
    if (!resolvesInWorld(result.fight)) {
        // LEGACY REFUSAL. This tap-punch does not resolve a lethal fight -- the
        // pre-veto behaviour, kept for the un-migrated call sites; the
        // action-combat player-swing path (playerAttackUp) resolves lethal in
        // the world. Here the swing is dropped and the escalation is latched.
        //
        // The house still minds, and the two things are separate: where the
        // FIGHT is resolved is a rules question, and whether the bouncers come
        // over is a door-policy question. Drawing a blade in the Gilded Gull
        // answers both.
        escalation_ = result.fight;
        // THE CONSUMER escalated() did not have in S2. A drawn blade in a
        // captains' house is not a private matter: the man it is pointed at
        // remembers it above everything else in this list, and every soul who
        // could see it remembers it nearly as hard. Their greetings change, the
        // ward's opinion drops, and the bar stops serving you.
        noteEscalation(target->id());
        reportOffence(Offence::Brawled);
        return result;
    }

    // FATIGUE BUILD: identical to the vermin swing above -- term first, cost
    // paid, MGT on the damage. The classify above already ruled this the
    // room's fight, so the cost lands only on a swing that was thrown. The
    // MGT it reads is the EFFECTIVE sheet, same as the vermin swing: a held
    // set_the_shoulders is muscle for as long as it lasts, and reading the
    // base sheet here (as this line briefly did) made a tuning count against
    // a rat but not a man, which no doctrine anywhere argued for.
    const std::int32_t swingTerm = fatigue_.termQ8();
    fatigue_.drain(kPunchFatiguePoints * kFatiguePointFine);
    // WATCH & RHYTHM BUILD: the same resolver the action swing uses, so the
    // legacy tap meets a guard and a wind-up the same way (a tap, never hard).
    bool recoiled = false;
    bool staggered = false;
    result.blow = landPlayerBlow(*target, /*hard=*/false,
                                 meleeDamageBonus(effectiveAttributes().value(AttributeId::Might)),
                                 swingTerm, kSwingChargeQ8, recoiled, staggered);
    target->setActivity(result.blow.downed ? Activity::Downed : Activity::Brawling);
    target->faceToward(playerX_, playerY_);
    if (result.blow.downed) {
        // S8: THE REMATCH, and what winning one is worth. The grudge comes
        // down; the rung, the house, the toll and the charge do not. You can
        // beat him. You cannot un-found his guild.
        nemesis_.recordVictory(target->id());
    }
    dialogue_.ledger().record(target->id(), Deed::Struck);
    spreadWitness(target->id(), Deed::Struck);
    // Somebody you just hit is not somebody you are still talking to.
    if (talkingToId_ == target->id()) {
        endConversation();
    }
    reportOffence(Offence::Brawled);
    return result;
}

void Tavern::joinBrawl(Actor& actor) {
    // Phase 11: a calmed body ignores non-damage provocation until Calm
    // lapses or a landed blow breaks it.
    if (moraleOffsetOf(actor.id()) > 0) {
        return;
    }
    if (std::find(brawlers_.begin(), brawlers_.end(), actor.id()) != brawlers_.end()) {
        return;
    }
    brawlers_.push_back(actor.id());
    std::sort(brawlers_.begin(), brawlers_.end());
    // WATCH & RHYTHM BUILD: a blow on the watchman CLOSING on you is not a
    // bar fight. He is a brawler now with Intent::Kill -- Lethal by B2 from
    // the first exchange, so his blows can kill (and rise a nemesis, the
    // ruling's own composition) and the player's on him are murder through
    // slayActor, never "resisting". The owner's resolved decision, verbatim
    // in the lane brief. Deference is untouched: a presented Wielder is never
    // closed on, so this line is never reached for one.
    const bool closingWatchman = watchStance_ == WatchStance::Closing && actor.id() == watchmanId_;
    if (closingWatchman) {
        actor.setIntent(Intent::Kill);
    }
    // BARKS LANE (feel/build): the man stepping in SAYS SO -- brawl.join out
    // of content/raws/barks/combat_barks.json, through the same selector the
    // house's warning uses, rotated on the second and the man so a crowd
    // joining on one blow does not chorus. A rat says nothing, and the
    // Closing watchman already has the halt in his mouth (lastDemand_).
    // Presentation only: a string, unhashed, read by the client's say row.
    if (actor.role() != ActorRole::Vermin && !closingWatchman) {
        lastJoin_ = actor.name() + ": " +
                    std::string(dialogue_.barks().line(
                        dialogue_.barks().resolve({std::string("brawl.join")}),
                        static_cast<std::int32_t>(tick_ % 1024) + actor.id()));
    }
    // Stagger the first swing (section 1.5): a fresh brawler waits actorId %
    // kNpcSwingStaggerSteps steps before it swings, so a crowd joining on the
    // same blow does not swing in lockstep.
    actor.setNpcSwingTimer(actor.id() % kNpcSwingStaggerSteps);
}

const Actor* Tavern::sightlineTarget(std::int32_t reachQ8) const noexcept {
    if (!playerKnown_) {
        return nullptr;
    }
    // VETO 1: the first body the crosshair passes through. Project each body's
    // offset onto the look-ray with the forward vector angle.hpp already owns;
    // draw-free integer, no atan2, no sqrt (the S9 no-rolls law). A body is on
    // the line iff it is ahead (0 < along <= reach) and within half a cell of
    // the ray (|perp| <= kBodyHalfWidth, a DISTANCE not an angle); the target
    // is the on-line body with the smallest `along`. No species preference --
    // person or rat, whoever is on the line first (friendly fire is the aim's
    // fault). Ties on `along` break on the lower id so two runs cannot disagree.
    // PHASE 9: `reach` is the caller's -- the held grip's for a swing, the
    // shipped kMeleeReach for a touch.
    const std::int64_t reach = static_cast<std::int64_t>(reachQ8);
    const std::int64_t fx = forward_x_q16(playerYaw_);
    const std::int64_t fy = forward_y_q16(playerYaw_);
    const Actor* best = nullptr;
    std::int64_t bestAlong = reach + 1;
    for (const Actor& actor : actors_) {
        if (!actor.present() || isFloored(actor.activity())) {
            continue;
        }
        const std::int64_t dx = static_cast<std::int64_t>(actor.x()) - playerX_;
        const std::int64_t dy = static_cast<std::int64_t>(actor.y()) - playerY_;
        const std::int64_t along = (fx * dx + fy * dy) >> 16;
        if (along <= 0 || along > reach) {
            continue;
        }
        const std::int64_t perp = (-fy * dx + fx * dy) >> 16;
        if (perp > kBodyHalfWidth || perp < -kBodyHalfWidth) {
            continue;
        }
        if (along < bestAlong) {
            bestAlong = along;
            best = &actor;
        }
    }
    return best;
}

void Tavern::slayActor(Actor& target) {
    // MURDER LAW, weighed BEFORE the body drops: a killing is witnessed when a
    // CONSCIOUS bystander -- not the victim (dead men tell no tales), not
    // anyone already on the floor -- noticed the player, the same three-clause
    // notice rule every crime reads. Witnessed, it is instant paper
    // (kMurderHeat is exactly the warrant line) and it marks the killer for the
    // Condemned hook the next arrest reads; unwitnessed, the ward heard nothing
    // and nothing rises. Routed beside noteCrime's six: no faction-mirror bump
    // in v1 (murder is not guild work). The COURT that decides what
    // condemnation means is the separate justice build.
    // JUSTICE BUILD: COUNTED, not just found. Who saw it is the rope tier's
    // own term at the bench (N SAW IT), so the loop runs the room rather than
    // stopping at the first face. Same rule, same answer to "witnessed".
    std::int32_t witnesses = 0;
    for (const Actor& bystander : actors_) {
        if (bystander.id() == target.id() || isFloored(bystander.activity())) {
            continue;
        }
        if (noticeBy(bystander).seen) {
            ++witnesses;
        }
    }
    // A corpse is a Downed that never stands (Activity::Dead) -- advanceSecond
    // never heals it, schedules never resume, nearestTo skips it, and it is
    // never removed from the roster. Everyone can die (VETO 2); the caller has
    // already ruled out a crowned Evictor blow, which only ever puts a man out.
    target.setActivity(Activity::Dead);
    dialogue_.ledger().record(target.id(), Deed::Slew);
    spreadWitness(target.id(), Deed::Slew);
    if (witnesses > 0) {
        if (presentedGuise() != Guise::None) {
            const ActVerdict v =
                judgeAct(presentedGuise(), guises_, GuiseAct::Killing, true,
                         witnessSeer(target.id()));
            if (v.breaks != GuiseBreak::None) {
                recordGuiseBreak(v.breaks);
            }
        }
        dialogue_.crimes().markMurderer(witnesses);
    }
}

void Tavern::playerAttackDown() noexcept {
    // A down-edge only starts a charge from IDLE. During CHARGING it is a
    // no-op (already holding); during RECOVERY it is dropped, not buffered --
    // no queue-fed instant hard swing off the tail of the last one.
    if (combatState_ != PlayerCombatState::Idle) {
        return;
    }
    // SENTENCES LANE: a hanged man arms no swing. The one world verb the
    // room owns outright refuses here; the rest are refused where the body
    // and the pages are, by whoever owns them.
    if (dialogue_.crimes().executed()) {
        return;
    }
    // WATCH & RHYTHM BUILD: a recoiling arm and a broken guard both refuse the
    // press the same way recovery does -- dropped, not buffered.
    if (recoilSteps_ > 0 || blockStaggerSteps_ > 0) {
        return;
    }
    combatState_ = PlayerCombatState::Charging;
    chargeSteps_ = 0;
    // STANCE (section 3.2, raise rule 1): the down-edge from IDLE puts the
    // hands up, and the SAME press is the charge already started above -- a
    // tap from hands-down raises and swings, a hold raises and swings hard.
    // One press, the owner's sentence. With the hands already up this only
    // refills the lull.
    raisePlayerHands();
}

void Tavern::cancelPlayerCharge() noexcept {
    // The hand does one thing: a cast, a page, a conversation or a pick drops a
    // raised charge with no cost and no swing. IDLE and RECOVERY are untouched.
    if (combatState_ == PlayerCombatState::Charging) {
        combatState_ = PlayerCombatState::Idle;
        chargeSteps_ = 0;
    }
}

void Tavern::raisePlayerHands() noexcept {
    handsUp_ = true;
    lowerTimer_ = kLowerHandsSteps;
}

void Tavern::lowerPlayerHands() noexcept {
    handsUp_ = false;
    lowerTimer_ = 0;
}

void Tavern::stepPlayerCombat() noexcept {
    // WATCH & RHYTHM BUILD: the recoil and the block-stagger run down every
    // step whatever the machine is doing; both gate the next press, and the
    // block-stagger gates the guard (stepBrawl).
    if (recoilSteps_ > 0) {
        --recoilSteps_;
    }
    if (blockStaggerSteps_ > 0) {
        --blockStaggerSteps_;
    }
    switch (combatState_) {
        case PlayerCombatState::Charging:
            // Holding is free and capped at the hard threshold: past it the tier
            // does not change, so the counter stops there and the hash for any
            // hold >= the threshold is one number. PHASE 9: the threshold is
            // the held grip's (kHardSwingHoldSteps one-handed).
            if (chargeSteps_ < playerHardHoldSteps()) {
                ++chargeSteps_;
            }
            break;
        case PlayerCombatState::Recovery:
            if (--recoverySteps_ <= 0) {
                recoverySteps_ = 0;
                combatState_ = PlayerCombatState::Idle;
            }
            break;
        case PlayerCombatState::Idle:
            // STANCE (section 3.2, lower rule 2) -- THE LULL. The hands come
            // down on their own after kLowerHandsSteps of IDLE with the guard
            // not held and nobody swinging at the player; a step spent
            // charging, recovering, guarding or in a live brawl does not count,
            // and every raise refills the clock. Integer countdown, no draw:
            // the 600th idle step lowers them and the 599th does not.
            if (handsUp_ && !playerBlocking_ && brawlers_.empty()) {
                if (lowerTimer_ > 0) {
                    --lowerTimer_;
                }
                if (lowerTimer_ <= 0) {
                    lowerPlayerHands();
                    // STREET SENSES leg (b): THE LULL ENDS THE FIGHT. A street
                    // fight has no brawler list to empty, so the one end it
                    // has is the hands coming down on their own -- and the
                    // hand means Subdue again (intent-by-verb's own reset,
                    // tickBrawl's at the disengage; a no-op there, since that
                    // reset already ran before the lull could).
                    playerIntent_ = Intent::Subdue;
                }
            }
            break;
    }
    // The live sightline flag, recomputed every step whatever the state -- the
    // reticle brightens on a valid target even at rest. It is the SWING's
    // target, so it is cast at the held grip's reach.
    sightlineFlag_ = sightlineTarget(playerReachQ8()) != nullptr;
}

bool Tavern::armPlayerSwing(PlayerSwingResult& result, std::int32_t& chargeQ8,
                            std::int32_t& swingTerm) {
    if (combatState_ != PlayerCombatState::Charging) {
        // A release with no charge behind it (an edge that arrived in recovery
        // or idle) throws nothing.
        return false;
    }
    // PHASE 9: the hold that makes it hard and the lockout it buys are the
    // held grip's -- one-handed is the shipped 15/36/54 exactly, a
    // two-handed row winds longer and recovers slower.
    const GripTiming timing = playerGripTiming();
    const bool hard = chargeSteps_ >= timing.hardHoldSteps;
    result.hard = hard;
    // Winded refuses the HARD swing -- the hand cannot commit it -- and says so
    // once. A winded tap still swings (the fatigue whiff band is its penalty).
    if (hard && fatigue_.winded()) {
        result.refused = true;
        combatState_ = PlayerCombatState::Idle;  // nothing thrown, no recovery
        chargeSteps_ = 0;
        return false;
    }
    // Committed. Enter recovery, and read the fatigue term BEFORE the wind is
    // paid so the blow is powered by the wind it was thrown on (strike()'s own
    // contract), then drain the cost on release.
    chargeQ8 = hard ? kHardSwingChargeQ8 : kSwingChargeQ8;
    const std::int32_t windCost =
        (hard ? kHardSwingFatiguePoints : kPunchFatiguePoints) * kFatiguePointFine;
    combatState_ = PlayerCombatState::Recovery;
    recoverySteps_ = hard ? timing.hardRecoverySteps : timing.recoverySteps;
    chargeSteps_ = 0;
    result.swung = true;
    // STANCE: a swing THROWN refills the lull (the down-edge raised the hands;
    // the release is the swing the lull rule counts from).
    raisePlayerHands();
    swingTerm = fatigue_.termQ8();
    fatigue_.drain(windCost);
    return true;
}

Tavern::PlayerSwingResult Tavern::playerAttackUp() {
    PlayerSwingResult result;
    std::int32_t chargeQ8 = kSwingChargeQ8;
    std::int32_t swingTerm = kFatigueTermFullQ8;
    // STREET SENSES leg (b): the head is shared with the street swing
    // (armPlayerSwing) -- one charge tier, one refusal, one recovery, one wind
    // cost, in the order they always ran. The sightline is draw-free and reads
    // nothing the head writes, so casting it after the wind is paid changes no
    // state and no number.
    if (!armPlayerSwing(result, chargeQ8, swingTerm)) {
        return result;
    }
    const bool hard = result.hard;
    const Actor* found = sightlineTarget(playerReachQ8());
    if (found == nullptr) {
        // Swung at air: committed and paid, hit nobody. The row says NOBODY IN
        // REACH; the wind is still spent, because the arm still swung.
        return result;
    }
    result.targetId = found->id();
    result.targetName = found->name();
    const std::int32_t bonus =
        meleeDamageBonus(effectiveAttributes().value(AttributeId::Might));

    if (found->role() == ActorRole::Vermin) {
        // A rat first on the line. No house opinion, no classify, no brawl --
        // the same silence playerPunchNearest keeps for vermin; the crosshair
        // simply found the rat (VETO 1: the species preference is retired, so
        // the rat is hit because it was on the line, not because it is a rat).
        Actor* rat = mutableActorById(found->id());
        if (rat == nullptr) {
            return result;
        }
        Fighter prey = rat->asFighter();
        result.blow = strikeAsPlayer(prey, drawForPlayerAction(), bonus, swingTerm, chargeQ8);
        rat->setHealth(prey.hp, prey.hpMax);
        rat->setActivity(result.blow.downed ? Activity::Downed : Activity::Walking);
        return result;
    }

    Actor* target = mutableActorById(found->id());
    if (target == nullptr) {
        return result;
    }
    // INTENT-BY-VERB (VETO 3): the first HARD swing in a fight means Harm.
    // Upgrade only -- never step on a Kill a nemesis or a test already set --
    // and reset to Subdue when the fight ends (see tickBrawl's disengage).
    if (hard && playerIntent_ < Intent::Harm) {
        playerIntent_ = Intent::Harm;
    }
    // Phase 11 (B1): clear Calm BEFORE joinBrawl so hitting a calmed watchman
    // sets Intent::Kill and classifies the fight as Lethal on the first swing.
    if (moraleOffsetOf(target->id()) > 0) {
        clearMoraleHold(target->id());
    }
    joinBrawl(*target);
    const std::vector<Fighter> fighters = currentFight();
    result.fight = classifyFight(fighters);
    const bool lethal = result.fight == FightClass::Lethal;
    result.lethal = lethal;
    // The flip's social latch fires once (this was a refusal in the pre-veto
    // model; now the blow lands and the room stands back).
    if (lethal && !escalationSeen_) {
        escalation_ = result.fight;
        noteEscalation(target->id());
    }
    // WATCH & RHYTHM BUILD: the blow meets his guard and his wind-up here --
    // same draw, same order (one drawForPlayerAction inside), the rhythm
    // argued about the roll afterwards.
    result.blow = landPlayerBlow(*target, hard, bonus, swingTerm, chargeQ8, result.recoiled,
                                 result.staggered);
    target->faceToward(playerX_, playerY_);
    if (result.blow.downed) {
        if (lethal && !result.blow.crowned) {
            // A KILLING blow under lethal rules. A crowned Evictor blow is the
            // one exception -- it was forged to put a man OUT, not open (it
            // downs even here).
            result.killed = true;
            slayActor(*target);
        } else {
            target->setActivity(Activity::Downed);
        }
        // A rematch put down -- grudge down, rung/house/toll/charge all stand.
        nemesis_.recordVictory(target->id());
    } else if (moraleOffsetOf(target->id()) <= 0) {
        target->setActivity(Activity::Brawling);
    }
    if (!result.killed) {
        // A kill already recorded Deed::Slew; a landed non-kill is a Struck.
        dialogue_.ledger().record(target->id(), Deed::Struck);
        spreadWitness(target->id(), Deed::Struck);
    }
    if (talkingToId_ == target->id()) {
        endConversation();
    }
    reportOffence(Offence::Brawled);
    return result;
}

// ---------------------------------------------------------------------------
// STREET SENSES leg (b) -- the swing on the other roster, and its answer
// ---------------------------------------------------------------------------

Tavern::PlayerSwingResult Tavern::playerAttackUpAt(Fighter& sheet, std::string_view name) {
    PlayerSwingResult result;
    std::int32_t chargeQ8 = kSwingChargeQ8;
    std::int32_t swingTerm = kFatigueTermFullQ8;
    if (!armPlayerSwing(result, chargeQ8, swingTerm)) {
        return result;
    }
    result.targetId = sheet.actorId;
    result.targetName = std::string(name);
    const std::int32_t bonus =
        meleeDamageBonus(effectiveAttributes().value(AttributeId::Might));
    result.blow = strikeAsPlayer(sheet, drawForPlayerAction(), bonus, swingTerm, chargeQ8);
    return result;
}

std::int64_t Tavern::playerSightlineAlong() const noexcept {
    // sightlineTarget's own projection, answering the DISTANCE down the ray
    // rather than the body, so the client can weigh this roster's target
    // against the street's by the one number both rules produce.
    if (!playerKnown_) {
        return -1;
    }
    // PHASE 9: the swing's ray, so the held grip's reach.
    const std::int64_t reach = static_cast<std::int64_t>(playerReachQ8());
    const std::int64_t fx = forward_x_q16(playerYaw_);
    const std::int64_t fy = forward_y_q16(playerYaw_);
    std::int64_t bestAlong = reach + 1;
    bool any = false;
    for (const Actor& actor : actors_) {
        if (!actor.present() || isFloored(actor.activity())) {
            continue;
        }
        const std::int64_t dx = static_cast<std::int64_t>(actor.x()) - playerX_;
        const std::int64_t dy = static_cast<std::int64_t>(actor.y()) - playerY_;
        const std::int64_t along = (fx * dx + fy * dy) >> 16;
        if (along <= 0 || along > reach) {
            continue;
        }
        const std::int64_t perp = (-fy * dx + fx * dy) >> 16;
        if (perp > kBodyHalfWidth || perp < -kBodyHalfWidth) {
            continue;
        }
        if (along < bestAlong) {
            bestAlong = along;
            any = true;
        }
    }
    return any ? bestAlong : -1;
}

Tavern::PlayerSwingResult Tavern::playerAttackUpStreet(Fighter& sheet, std::int32_t wardId,
                                                       std::string_view name,
                                                       std::int32_t witnesses) {
    PlayerSwingResult result;
    std::int32_t chargeQ8 = kSwingChargeQ8;
    std::int32_t swingTerm = kFatigueTermFullQ8;
    // THE SAME HEAD as the roster swing -- one charge tier, one refusal, one
    // recovery, one wind cost -- so a swing at a docker and a swing at a
    // patron are one verb.
    if (!armPlayerSwing(result, chargeQ8, swingTerm)) {
        return result;
    }
    const bool hard = result.hard;
    result.street = true;
    result.targetId = wardId;
    result.targetName = std::string(name);
    const std::int32_t bonus =
        meleeDamageBonus(effectiveAttributes().value(AttributeId::Might));

    // INTENT-BY-VERB (VETO 3), the roster swing's own rule: the first HARD
    // swing in a fight means Harm, upgrade only, reset when the fight ends.
    if (hard && playerIntent_ < Intent::Harm) {
        playerIntent_ = Intent::Harm;
    }
    // THE RULE, with this fighter IN the fight: the player, whoever on the
    // roster is swinging, and the street body -- its id lifted clear of the
    // roster's (kWardSpeakerIdBase) so no docker can be mistaken for a
    // bouncer. classifyFight's own B1/B2/B3: fists and Subdue on a fresh man is
    // a brawl; the player's steel, a Harm swing on a bloodied man, or a Kill
    // intent flips it, exactly as in the Gull.
    std::vector<Fighter> fighters = currentFight();
    Fighter street = sheet;
    street.actorId = kWardSpeakerIdBase + wardId;
    fighters.push_back(street);
    result.fight = classifyFight(fighters);
    const bool lethal = result.fight == FightClass::Lethal;
    result.lethal = lethal;
    if (lethal && !escalationSeen_) {
        // The flip's social latch, once per fight: the room within sight
        // stands back and remembers the steel. No roster target to record it
        // against (-1); the street body's own memory is the ledger row below.
        escalation_ = result.fight;
        noteEscalation(-1);
    }
    // THE ONE DRAW, at the same stream position the roster swing would have
    // spent it -- drawForPlayerAction, then strike() on the sheet with the tier
    // the hold read and the wind the arm had. No guard and no wind-up on a
    // street body in v1: strike()'s own whiff, variance and crown bands, off
    // this one roll, are the whole of it.
    //
    // PHASE 9: the blow is the HELD thing's (strikeAsPlayer: playerWeapon()'s
    // class and the held row's span), as on the roster. This read the legacy
    // byte playerWeapon_ before, which the Kit build leaves at Fists while a
    // row is worn in the hand -- so a worn cutlass classified the street
    // fight as steel and then landed a fist. Same draw, same position.
    result.blow = strikeAsPlayer(sheet, drawForPlayerAction(), bonus, swingTerm, chargeQ8);
    if (result.blow.landed) {
        if (result.blow.downed && lethal && !result.blow.crowned) {
            // A KILLING BLOW on the open street. MURDER LAW, exactly
            // slayActor's: the deed, the room's witness spread, and -- on the
            // count the street took BEFORE the body dropped (the three-clause
            // rule at the tile, the Watch included) -- instant paper and the
            // Condemned hook. Unwitnessed, the ward heard nothing.
            result.killed = true;
            dialogue_.ledger().record(kWardSpeakerIdBase + wardId, Deed::Slew);
            spreadWitness(kWardSpeakerIdBase + wardId, Deed::Slew);
            if (witnesses > 0) {
                if (presentedGuise() != Guise::None) {
                    const Seer streetSeer =
                        wardPeople_ != nullptr
                            ? wardPeople_->seerInSight(q8_tile(playerX_), q8_tile(playerY_),
                                                       playerBand_, kWatchSightTiles, wardId)
                            : Seer::Stranger;
                    const ActVerdict v =
                        judgeAct(presentedGuise(), guises_, GuiseAct::Killing, true, streetSeer);
                    if (v.breaks != GuiseBreak::None) {
                        recordGuiseBreak(v.breaks);
                    }
                }
                dialogue_.crimes().markMurderer(witnesses);
            }
        } else {
            dialogue_.ledger().record(kWardSpeakerIdBase + wardId, Deed::Struck);
            spreadWitness(kWardSpeakerIdBase + wardId, Deed::Struck);
        }
    }
    reportOffence(Offence::Brawled);
    return result;
}

bool Tavern::takeStreetBlow(const Fighter& attacker, std::uint64_t roll) {
    if (playerFloored_ || dialogue_.crimes().executed()) {
        return false;
    }
    // THE CLASS picks the RULES, exactly as stepBrawl reads it: the player and
    // this fighter. A fists-and-Subdue sailor is a brawl and the player floors
    // at kPlayerBrawlFloor; the player's own steel, Harm on a bloodied man, or
    // a Kill intent lifts the floor to zero.
    std::vector<Fighter> fighters = currentFight();
    fighters.push_back(attacker);
    const bool lethal = classifyFight(fighters) == FightClass::Lethal;
    const std::int32_t floor = lethal ? 0 : kPlayerBrawlFloor;
    // THE HARD BAND, carved off the thrower's own roll on the same bits an
    // NPC swing reads (kNpcHardRollShift / kNpcHardBand256): same-roll
    // discipline, one draw per swing.
    const bool hard = ((roll >> kNpcHardRollShift) & 0xFFU) < kNpcHardBand256;
    Fighter blowTarget = fighters.front();
    const Blow blow = strike(attacker.weapon, blowTarget, roll, 0, kFatigueTermFullQ8,
                             hard ? kHardSwingChargeQ8 : kSwingChargeQ8);
    if (!blow.landed) {
        return false;
    }
    std::int32_t dmg = blow.damage;
    // THE GUARD, stepBrawl's own clause: honoured while not broken, softening
    // the blow (blockedDamage), training shieldwall, costing the catch wind, and
    // a HARD swing caught here breaks it for kBlockStaggerSteps.
    const bool guardHeld = playerBlocking_ && blockStaggerSteps_ <= 0;
    if (guardHeld) {
        dmg = blockedDamage(blow.damage, dialogue_.skills().level(kBlockSkill),
                            playerShieldBlockPoints());
        blowsBlocked_ = wrap_add(blowsBlocked_, 1);
        dialogue_.skills().use(kBlockSkill);
        fatigue_.drain(kBlockCatchFatiguePoints * kFatiguePointFine);
        if (hard) {
            blockStaggerSteps_ = kBlockStaggerSteps;
        }
    }
    // PHASE 15+ (Lane F): the difficulty dial, last -- it argues what the
    // blow that got through is worth. The identity at 0. PLAY2: a blow the
    // guard caught walks to the Hard Guard table's end on the hard side.
    dmg = guardHeld ? scaleDamageCaught(dmg, difficulty_, hard) : scaleDamageTaken(dmg, difficulty_);
    playerHp_ = std::max(floor, playerHp_ - dmg);
    // PHASE 15+ LANE C: the OFFERING NIGHT's gift, on a killing blow only.
    if (lethal) {
        omenSparesPlayer();
    }
    // STANCE (raise rule 3): a blow CAUGHT puts the hands up.
    raisePlayerHands();
    if (playerHp_ <= floor) {
        // DOWN, on the street. The same defeat seam every beating routes
        // through, with NO ROSTER WINNER: floored, the quay revive, the hands
        // down, the intent reset -- and no rise. A docker who put you down
        // does not found a guild in v1: the nemesis book keys on the roster,
        // and a street winner's rise is named ceiling.
        applyDefeat(-1);
    }
    return true;
}

void Tavern::stepBrawl() noexcept {
    if (brawlers_.empty() || playerFloored_) {
        return;
    }
    // THE CLASS RIGHT NOW picks the RULES, not whether the room swings.
    //
    // STANCE & ROOM BUILD -- THE ROOM FIGHTS BACK. Before this build every NPC
    // blow was refused here unless the fight was a brawl, so a hard swing on a
    // bloodied man, or steel out, made every body in the room stop swinging:
    // the one fight the owner would test was a shooting gallery. Now the
    // exchange resolves under BOTH rule sets. BRAWL: the player floors at
    // kPlayerBrawlFloor exactly as shipped. LETHAL: the floor is lifted to
    // zero and the blow that empties the player routes applyDefeat -- the
    // same defeat the player's own lethal link backfire already routes
    // (applySpellDose), and the death ceremony the client hangs off
    // escalated(). Same-roll discipline untouched: the swing's draw is still
    // the actor's own npcSwingSeq_, nothing new is drawn.
    const std::vector<Fighter> fighters = currentFight();
    const FightClass fight = classifyFight(fighters);
    const bool lethal = fight == FightClass::Lethal;
    if (lethal && !escalationSeen_) {
        // The flip's social latch fires BEFORE the first lethal blow lands (the
        // Deed::DrewSteel spread, the STEEL OUT line the client speaks on this
        // edge), at step rate now that the blows are at step rate; tickBrawl
        // keeps the same latch at 1 Hz for a fight nobody is swinging in.
        escalation_ = fight;
        noteEscalation(brawlers_.front());
    }
    const std::int32_t floor = lethal ? 0 : kPlayerBrawlFloor;
    const Fighter playerFighter = fighters.front();
    // WATCH & RHYTHM BUILD: the guard is honoured only while it is not
    // BROKEN -- a hard swing caught by it block-staggers the player for
    // kBlockStaggerSteps, during which the next blow lands unsoftened.
    const bool guardHeld = playerBlocking_ && blockStaggerSteps_ <= 0;
    // Routers who reached the street this step, struck off the list below
    // (not inside the loop that walks it).
    std::vector<std::int32_t> arrived;
    for (const std::int32_t id : brawlers_) {
        Actor* actor = mutableActorById(id);
        if (actor == nullptr || !actor->present() || isFloored(actor->activity())) {
            continue;
        }
        // ROUT. A bloodied non-professional under lethal rules has stopped
        // swinging: he is walking out, purposefully, by the same route out the
        // ejection shove uses (gull::kStreetX/Y), and he leaves the list the
        // step he arrives. He stays a brawler until then -- a man with his
        // back turned is still in the fight he is leaving.
        if (actor->routing()) {
            if (!gull::insideFootprint(actor->tileX(), actor->tileY()) && actor->atDestination()) {
                arrived.push_back(id);
            }
            continue;
        }
        if (lethal && shouldRout(*actor)) {
            actor->setRouting(true);
            // BARKS LANE: a man breaking for the street says why.
            lastFlee_ = crowdFleeLine(*actor);
            actor->setNpcWindup(0);
            actor->setNpcWindupHard(false);
            actor->setNpcGuard(false);
            actor->setActivity(Activity::Walking);
            actor->setDestination(gull::kStreetX, gull::kStreetY, gull::kGroundBand);
            continue;
        }
        // STAGGER. A man knocked off his rhythm neither closes nor swings nor
        // guards for kStaggerSteps / kBlockStaggerSteps; his timer waits too.
        if (actor->npcStagger() > 0) {
            actor->setNpcStagger(actor->npcStagger() - 1);
            continue;
        }
        const bool inReach = actor->distanceTo(playerX_, playerY_) <= kMeleeReach;
        if (actor->npcWindup() > 0) {
            // THE TELEGRAPH runs down, and THE SWING IS COMMITTED: a man who
            // has started his wind-up finishes it whether or not you are
            // still in front of him (Oblivion's own rule -- you step back and
            // the swing whiffs; it is not cancelled). He keeps closing while
            // it runs. A player hit inside it staggers him instead
            // (landPlayerBlow); left alone, the blow lands on the roll the
            // wind-up drew, at the tier the roll's hard band chose -- IF he
            // is in reach on the landing step. Out of reach it is a swing at
            // air and the roll is spent, exactly as a whiff spends one.
            const std::int32_t left = actor->npcWindup() - 1;
            actor->setNpcWindup(left);
            if (!inReach) {
                actor->setDestination(q8_tile(playerX_), q8_tile(playerY_), playerBand_);
                actor->setActivity(Activity::Brawling);
            } else {
                actor->faceToward(playerX_, playerY_);
            }
            if (left > 0) {
                continue;
            }
            const bool hard = actor->npcWindupHard();
            actor->setNpcWindupHard(false);
            if (!inReach) {
                continue;
            }
            Fighter blowTarget = playerFighter;
            const Blow blow = strike(actor->weapon(), blowTarget, actor->npcPendingRoll(), 0,
                                     kFatigueTermFullQ8,
                                     hard ? kHardSwingChargeQ8 : kSwingChargeQ8);
            if (!blow.landed) {
                continue;
            }
            std::int32_t dmg = blow.damage;
            if (guardHeld) {
                // THE GUARD: blockedDamage argues what a landed blow is worth,
                // never whether it landed -- no second roll. Every softened
                // blow trains shieldwall and costs the blocker wind (turtling
                // empties the pool that powers the counterattack). A HARD
                // swing caught here BREAKS the guard: softened this once, and
                // block-staggered for kBlockStaggerSteps -- the Oblivion
                // asymmetry, from the other side.
                dmg = blockedDamage(blow.damage, dialogue_.skills().level(kBlockSkill),
                                    playerShieldBlockPoints());
                blowsBlocked_ = wrap_add(blowsBlocked_, 1);
                dialogue_.skills().use(kBlockSkill);
                fatigue_.drain(kBlockCatchFatiguePoints * kFatiguePointFine);
                if (hard) {
                    blockStaggerSteps_ = kBlockStaggerSteps;
                }
            }
            // KIT BUILD -- DEFENCE v1, THE ONE PLACE A BLOW LANDS ON THE
            // BODY. What is worn turns a flat sum of DR off every landed
            // blow AFTER the guard has argued (coat over arms, as the
            // reference orders it), floored at one point through any coat --
            // blockedDamage's own floor, for its own reason: armour that
            // could null a blow outright is a wall of kit that turns the
            // fight OFF. Pure integers, no draw: the same roll lands and the
            // coat only argues what it is worth. HARNESS trains on a blow the
            // kit softened, the shieldwall precedent. COMBAT-SPEC's coverage-
            // weighted AC and per-part wear stay the v2 ceiling.
            if (const std::int32_t turned = wornDr(); turned > 0 && dmg > 1) {
                const std::int32_t kept = std::max(1, dmg - turned);
                lastTurned_ = dmg - kept;
                dmg = kept;
                blowsTurned_ = wrap_add(blowsTurned_, 1);
                dialogue_.skills().use(kHarnessSkill);
            }
            // PHASE 15+ (Lane F): identity at 0. PLAY2: a caught blow reads
            // the Hard Guard table, the same rule takeStreetBlow keeps.
            dmg = guardHeld ? scaleDamageCaught(dmg, difficulty_, hard)
                            : scaleDamageTaken(dmg, difficulty_);
            playerHp_ = std::max(floor, playerHp_ - dmg);
            // PHASE 15+ LANE C: the OFFERING NIGHT's gift, on a killing blow.
            if (lethal) {
                omenSparesPlayer();
            }
            lastBlowBy_ = id;
            // STANCE (raise rule 3): a blow CAUGHT -- guarded or not -- puts
            // the hands up, so a player being punched has GUARD without
            // pressing SWING.
            raisePlayerHands();
            if (lethal && playerHp_ <= 0) {
                // A KILLING BLOW. The man who threw it is the one the epitaph
                // names (applyDefeat reads lastBlowBy_), so nobody else in the
                // crowd swings at the body this step.
                break;
            }
            continue;
        }
        if (!inReach) {
            // Out of reach: close via A*, and re-arm the timer for a quick
            // re-check while the gap closes rather than swinging at air.
            actor->setDestination(q8_tile(playerX_), q8_tile(playerY_), playerBand_);
            actor->setActivity(Activity::Brawling);
            if (actor->npcSwingTimer() > kNpcSwingRetrySteps) {
                actor->setNpcSwingTimer(kNpcSwingRetrySteps);
            }
            continue;
        }
        actor->faceToward(playerX_, playerY_);
        const std::int32_t timer = actor->npcSwingTimer();
        if (timer > 0) {
            actor->setNpcSwingTimer(timer - 1);
            continue;
        }
        // The timer expired in reach: THE WIND-UP BEGINS. The roll is drawn
        // NOW, re-keyed to this actor's own monotonic sequence
        // (order-independent across the cadence change), kept on him, and
        // the blow lands on it kNpcWindupSteps later -- one draw per swing,
        // exactly as before. Two more bands are carved off the same roll
        // before it is put away: whether his GUARD is up until his next swing
        // (professionals keep the wider band), and whether this swing is
        // thrown HARD (the longer tell, double the rolled damage). No new
        // draw exists anywhere in this. THE CADENCE HOLDS: the tell is the
        // last stretch of the interval, not added to it -- blow to blow is
        // still kNpcSwingIntervalSteps (spec 1.5's 1.1 s), so the timer
        // re-arms to the interval less the tell.
        const std::uint64_t roll =
            rng_.draw(static_cast<std::uint64_t>(id), actor->npcSwingSeq());
        actor->bumpNpcSwingSeq();
        actor->setNpcPendingRoll(roll);
        const std::uint64_t guardBand =
            isProfessional(*actor) ? kNpcProfessionalGuardBand256 : kNpcGuardBand256;
        actor->setNpcGuard(((roll >> kNpcGuardRollShift) & 0xFFU) < guardBand);
        const bool hard = ((roll >> kNpcHardRollShift) & 0xFFU) < kNpcHardBand256;
        // PHASE 15+ (Lane F): the difficulty dial stretches or shortens the
        // tell (the identity at 0); the cadence still holds blow to blow.
        const std::int32_t tell =
            scaleTellSteps(hard ? kNpcHardWindupSteps : kNpcWindupSteps, difficulty_);
        actor->setNpcWindupHard(hard);
        actor->setNpcWindup(tell);
        actor->setNpcSwingTimer(std::max(0, kNpcSwingIntervalSteps - tell));
    }
    for (const std::int32_t id : arrived) {
        // Off the list, on the street, and still routing until tickBrawl says
        // the fight is over -- so the rota does not walk him straight back in.
        brawlers_.erase(std::remove(brawlers_.begin(), brawlers_.end(), id), brawlers_.end());
    }
    if (!arrived.empty() && brawlers_.empty()) {
        // The last man ran: the fight is over the way a disengage ends one,
        // and the hand means Subdue again (intent-by-verb's own reset).
        playerIntent_ = Intent::Subdue;
    }
    // Down. Under brawl the floor is the line, under lethal zero is; either way
    // the defeat seam takes it from here -- the same applyDefeat every in-world
    // beating routes through, and the same one the nemesis rise hangs off.
    if (playerHp_ <= floor && !playerFloored_) {
        applyDefeat(lastBlowBy_);
    }
}

void Tavern::noteEscalation(std::int32_t targetId) {
    if (escalationSeen_) {
        return;
    }
    escalationSeen_ = true;
    if (targetId >= 0) {
        dialogue_.ledger().record(targetId, Deed::DrewSteel);
    }
    spreadWitness(targetId, Deed::DrewSteel);
    endConversation();
    // WATCH & RHYTHM BUILD: and the room stands back -- the one move, on this
    // edge, that the rota then holds (applySchedules) for as long as the
    // fight is lethal.
    standBack();
}

void Tavern::tickBrawl() {
    if (brawlers_.empty()) {
        // WATCH & RHYTHM BUILD: the rout ends with the fight. A man who made
        // the street keeps no rota until nobody is swinging; then he is
        // somebody with a stool to get back to, and the schedule has him.
        for (Actor& actor : actors_) {
            if (actor.routing()) {
                actor.setRouting(false);
            }
        }
        return;
    }
    // ACTION-COMBAT BUILD: the per-blow exchange moved to stepBrawl (per-step
    // cadence). What stays at 1 Hz is what belongs at 1 Hz -- re-classify, the
    // escalation latch, and the disengage.
    //
    // Re-classify every second: a fight that was a brawl a moment ago stops
    // being one the instant somebody draws, escalates, or is beaten past the
    // bloodied line.
    const std::vector<Fighter> fighters = currentFight();
    const FightClass fight = classifyFight(fighters);
    if (fight == FightClass::Lethal && !escalationSeen_) {
        // The flip's social consequence fires once (Deed::DrewSteel, the
        // witness spread, the ejection ladder). STANCE & ROOM BUILD: the blow
        // exchange under lethal rules is stepBrawl's now (it latches this same
        // edge at step rate before the first lethal blow); this 1 Hz latch
        // stays for a fight nobody is swinging in, and the disengage below
        // runs under lethal too -- a lethal fight ends when everybody is down
        // or dead, or the player has left the house, exactly like a brawl.
        escalation_ = fight;
        noteEscalation(brawlers_.front());
    }

    // A fight nobody is left standing for is over. A corpse counts as down
    // (isFloored), so a fight that ends in a killing disengages honestly.
    bool anyoneUp = false;
    for (const std::int32_t id : brawlers_) {
        const Actor* actor = actorById(id);
        if (actor != nullptr && actor->present() && !isFloored(actor->activity())) {
            anyoneUp = true;
        }
    }
    if (!anyoneUp || !playerInside()) {
        for (const std::int32_t id : brawlers_) {
            if (Actor* actor = mutableActorById(id); actor != nullptr) {
                if (actor->activity() == Activity::Brawling) {
                    actor->setActivity(Activity::Walking);
                }
                // WATCH & RHYTHM BUILD: hands down, rhythm cleared. A man who
                // walks away from a fight does not carry a wind-up into the
                // next one.
                actor->stagger(0, 0);
                actor->setRouting(false);
            }
        }
        brawlers_.clear();
        // INTENT-BY-VERB reset (VETO 3): the fight is over, the hand means
        // Subdue again until the next hard swing says otherwise.
        playerIntent_ = Intent::Subdue;
    }
}

// ---------------------------------------------------------------------------
// WATCH & RHYTHM BUILD -- the rhythm, the room and the cause
// ---------------------------------------------------------------------------

bool Tavern::isProfessional(const Actor& actor) const noexcept {
    if (actor.role() == ActorRole::Bouncer) {
        return true;
    }
    // A watchman by the derived faction, never by a second table.
    const std::int32_t garrison = dialogue_.factions().indexOf("watch");
    return garrison >= 0 && factionOf(actor) == garrison;
}

bool Tavern::lethalFightLive() const noexcept {
    if (brawlers_.empty()) {
        return false;
    }
    const std::vector<Fighter> fighters = currentFight();
    return classifyFight(fighters) == FightClass::Lethal;
}

bool Tavern::violenceInView() const noexcept {
    if (lethalFightLive()) {
        return true;
    }
    if (!handsUp_) {
        // Hands down over a body somebody else left is not a cause; the
        // corpse never leaves the roster, and a Watch that closed on whoever
        // stood nearest it would close on the bartender every night.
        return false;
    }
    if (playerWeapon() >= kFirstLethalWeapon) {
        // STEEL UP. The stance bit is what the Watch reads (the whole reason
        // the stance is sim state): a blade in a raised hand is cause on its
        // own, before it is swung.
        return true;
    }
    for (const Actor& actor : actors_) {
        // HANDS UP OVER A CORPSE, within reach. Dead, not Downed: a man put
        // on the floor of a bar fight is the house's business (B3 says a
        // Subdue beating is still a brawl), and the Watch has no cause in it.
        if (actor.present() && actor.role() != ActorRole::Vermin &&
            actor.activity() == Activity::Dead &&
            actor.distanceTo(playerX_, playerY_) <= kMeleeReach) {
            return true;
        }
    }
    return false;
}

bool Tavern::shouldRout(const Actor& actor) const noexcept {
    if (moraleOffsetOf(actor.id()) < 0) {
        // Phase 11: Frenzy suppresses rout.
        return false;
    }
    return actor.role() != ActorRole::Vermin && !isProfessional(actor) &&
           actor.intent() != Intent::Kill && isBloodied(actor.hp(), actor.hpMax());
}

void Tavern::standBack() {
    if (!playerKnown_) {
        return;
    }
    // BARKS LANE (feel/build): the first patron the edge sends back is the
    // one who says it -- crowd.flee out of combat_barks.json, one line per
    // edge, not a chorus. See lastFlee().
    bool spoken = false;
    for (Actor& actor : actors_) {
        if (!actor.present() || isFloored(actor.activity()) ||
            actor.role() == ActorRole::Vermin || actor.routing() || isProfessional(actor) ||
            actor.band() != playerBand_) {
            continue;
        }
        if (std::find(brawlers_.begin(), brawlers_.end(), actor.id()) != brawlers_.end()) {
            continue;
        }
        if (actor.distanceTo(playerX_, playerY_) > kStandBackRadiusTiles * kSubOne) {
            continue;
        }
        // Directly away, by the sign of each axis -- integer, no bearing --
        // and the first standable tile inside the footprint on that line, the
        // far tile first. Somebody standing ON the player goes east, along
        // the bar; nobody stands still and nobody goes through a wall.
        const std::int32_t dx = actor.x() - playerX_;
        const std::int32_t dy = actor.y() - playerY_;
        std::int32_t sx = dx > 0 ? 1 : (dx < 0 ? -1 : 0);
        const std::int32_t sy = dy > 0 ? 1 : (dy < 0 ? -1 : 0);
        if (sx == 0 && sy == 0) {
            sx = 1;
        }
        for (std::int32_t n = kStandBackTiles; n >= 1; --n) {
            const std::int32_t tx = actor.tileX() + sx * n;
            const std::int32_t ty = actor.tileY() + sy * n;
            if (!gull::insideFootprint(tx, ty)) {
                continue;
            }
            if (tiles_ != nullptr && !tiles_->standable(tx, ty, actor.band())) {
                continue;
            }
            actor.setDestination(tx, ty, actor.band());
            actor.setActivity(Activity::Walking);
            if (!spoken) {
                spoken = true;
                lastFlee_ = crowdFleeLine(actor);
            }
            break;
        }
    }
}

std::string Tavern::crowdFleeLine(const Actor& actor) const {
    return actor.name() + ": " +
           std::string(dialogue_.barks().line(
               dialogue_.barks().resolve({std::string("crowd.flee")}),
               static_cast<std::int32_t>(tick_ % 1024) + actor.id()));
}

Blow Tavern::landPlayerBlow(Actor& target, bool hard, std::int32_t bonus, std::int32_t swingTerm,
                            std::int32_t chargeQ8, bool& recoiled, bool& staggered) {
    recoiled = false;
    staggered = false;
    Fighter victim = target.asFighter();
    const Fighter before = victim;
    // THE ONE DRAW this blow makes, in the order it always made it.
    Blow blow = strikeAsPlayer(victim, drawForPlayerAction(), bonus, swingTerm, chargeQ8);
    if (!blow.landed) {
        return blow;
    }
    if (target.npcGuard()) {
        // HIS GUARD CAUGHT IT. blockedDamage at level zero -- the NPC keeps no
        // shieldwall ledger (rosterSkillOf reads a roster entry, not a
        // ledger; training it would be a second table, so it is not done) --
        // argues what the landed blow is worth, never whether it landed: no
        // second roll. The blow's own bloodied/downed reading is re-derived
        // from the softened number; a crowned Evictor blow still crowns.
        const std::int32_t kept = blockedDamage(blow.damage, 0);
        victim.hp = blow.crowned ? 0 : std::max(0, before.hp - kept);
        blow.damage = kept;
        blow.blocked = true;
        blow.bloodied = !isBloodied(before) && isBloodied(victim);
        blow.downed = isDowned(victim.hp);
        if (hard) {
            // A HARD swing BREAKS a guard: he is block-staggered.
            if (!blow.downed) {
                target.stagger(kBlockStaggerSteps, kNpcSwingIntervalSteps);
            }
            staggered = true;
        } else {
            // A normal swing into a guard RECOILS the arm that threw it.
            recoilSteps_ = kRecoilSteps;
            recoiled = true;
        }
    } else if (hard || target.npcWindup() > 0) {
        // Open, and hit inside his wind-up (the pre-empt: the blow he was
        // winding up is lost with the roll it drew) or hit HARD: staggered.
        if (!blow.downed) {
            target.stagger(kStaggerSteps, kNpcSwingIntervalSteps);
        }
        staggered = true;
    }
    target.setHealth(victim.hp, victim.hpMax);
    // Phase 11: taking a landed blow immediately breaks Calm and lets them fight back.
    if (blow.damage > 0 && moraleOffsetOf(target.id()) > 0) {
        clearMoraleHold(target.id());
        if (target.role() != ActorRole::Vermin && !blow.downed) {
            joinBrawl(target);
        }
    }
    return blow;
}

// ---------------------------------------------------------------------------
// S8 -- the nemesis
// ---------------------------------------------------------------------------

RiseWorld Tavern::riseWorld() noexcept {
    RiseWorld world;
    world.guilds = &dialogue_.standings();
    world.ledger = &dialogue_.ledger();
    world.roll = roll_;
    for (const Actor& actor : actors_) {
        if (!actor.present() || actor.role() == ActorRole::Vermin) {
            continue;
        }
        world.presentIds.push_back(actor.id());
        world.presentFactions.push_back(factionOf(actor));
    }
    return world;
}

void Tavern::applyDefeat(std::int32_t winnerId) {
    // SENTENCES LANE -- THE TWO PLAYER-END PATHS NEVER MEET. A hanged man is
    // not put on the floor: no defeat, no rise, no release for the quay. The
    // rope is not a beating, and nothing on this path reads it.
    if (dialogue_.crimes().executed()) {
        return;
    }
    playerFloored_ = true;
    // The brawl floor for a brawl KO and a scripted concession, unchanged; a
    // LETHAL defeat arrives here at zero and stays there -- the player is dead
    // until reviveAfterDefeat says otherwise, and the bar says so.
    playerHp_ = std::min(playerHp_, kPlayerBrawlFloor);
    // STANCE (lower rule 3): a defeat lowers the hands.
    lowerPlayerHands();
    if (standing_ != Standing::Barred) {
        standing_ = Standing::BeingEjected;
    }
    for (const std::int32_t id : brawlers_) {
        if (Actor* actor = mutableActorById(id); actor != nullptr) {
            if (actor->activity() == Activity::Brawling) {
                actor->setActivity(Activity::Walking);
            }
            // WATCH & RHYTHM BUILD: the fight is over; so is his rhythm.
            actor->stagger(0, 0);
            actor->setRouting(false);
        }
    }
    brawlers_.clear();
    lastBlowBy_ = -1;
    // And the player's own clocks: a man on the floor is past recoiling.
    recoilSteps_ = 0;
    blockStaggerSteps_ = 0;
    // INTENT-BY-VERB reset (VETO 3), the same one tickBrawl's disengage
    // makes: the fight is over -- this way -- and the hand means Subdue again
    // until the next hard swing says otherwise. Without it a man who died
    // meaning Kill got up meaning Kill, and his next tap was a lethal fight
    // from the first blow.
    playerIntent_ = Intent::Subdue;

    const Actor* winner = actorById(winnerId);
    if (winner == nullptr || winner->role() == ActorRole::Vermin) {
        // Nobody in particular put you down -- a fall, a rat, the floor itself.
        // There is no rivalry with a staircase.
        defeatRelease_ = true;
        return;
    }

    Defeat defeat;
    defeat.actorId = winner->id();
    defeat.who = winner->name();
    defeat.epithet = winner->epithet();
    defeat.day = dayNumber();
    defeat.playerCoin = playerCoin_;
    // The job family the ROOM says he has, and his trade. The faction is
    // derived from the family through the owner's own factions.json inside the
    // book; nothing here tabulates it a second time.
    const std::size_t index = static_cast<std::size_t>(winner->id() - 1);
    const RosterEntry* entry = nullptr;
    if (index < kStaff.size()) {
        entry = &kStaff[index];
    } else if (index - kStaff.size() < kPatrons.size()) {
        entry = &kPatrons[index - kStaff.size()];
    }
    if (entry != nullptr) {
        defeat.jobPrefix = std::string(jobFamilyKey(entry->family));
        defeat.trade = entry->skillId;
    }
    // The Skyrunner contact presents as a wastrel and IS villain.skyrunner --
    // presented identity against true identity, exactly as factionOf reads it.
    if (winner->role() == ActorRole::SkyrunnerContact) {
        defeat.jobPrefix = "villain";
    }

    lastDefeat_ = nemesis_.recordDefeat(defeat, riseWorld());

    // WHAT THE ROOM OWNS, applied here and nowhere else: the purse he went
    // through, and what everybody is carrying afterwards.
    const std::int32_t taken = std::min(playerCoin_, lastDefeat_.coinTaken);
    playerCoin_ -= taken;
    lastDefeat_.coinTaken = taken;
    if (Actor* paid = mutableActorById(winnerId); paid != nullptr) {
        paid->giveCoin(taken);
    }
    // AND HE SAYS SOMETHING, out of the owner's own tables. The book picks
    // WHICH authored key applies -- it knows nothing about barks -- and the
    // room, which has the tables, resolves it. Nothing anywhere writes the
    // line, which is the rule the whole conversation layer is built on.
    const std::vector<std::string> chain{lastDefeat_.barkKey, std::string("nemesis.taunt")};
    const std::string_view key = dialogue_.barks().resolve(chain);
    if (!key.empty()) {
        lastDefeat_.taunt =
            std::string(dialogue_.barks().line(key, winner->id() + lastDefeat_.wins));
    }
    armRivals();
    // A rung changed hands in this room, so the room learns whose side people
    // are on -- the same call a player climbing a ladder makes.
    applyRivalHostility();
    defeatRelease_ = true;
}

void Tavern::armRivals() {
    for (Actor& actor : actors_) {
        const Nemesis* rival = nemesis_.of(actor.id());
        if (rival == nullptr) {
            continue;
        }
        // HE COMES PREPARED. Fists, then something off a table, then a blade --
        // and brawl.hpp's own rule then says a fight with him is no longer this
        // room's business. That is not decoration: the room refuses to resolve
        // it with fist rules, out loud, which is what a man who has beaten you
        // twice ought to feel like.
        actor.setWeapon(rival->weapon());
        actor.setIntent(rival->intent());
    }
}

void Tavern::attachPeople(const WardPopulation* people) {
    wardPeople_ = people;
    // Today's errands, up the moment the district is known -- not on the next
    // day turn. A session that attaches at construction gets a board bound to
    // the same instant the population itself was placed at.
    if (wardPeople_ != nullptr) {
        dialogue_.postRadiant(dayNumber(), rng_.world_seed(), *wardPeople_);
    }
}

void Tavern::concedeTo(std::int32_t actorId) {
    if (playerFloored_) {
        return;
    }
    applyDefeat(actorId);
}

bool Tavern::takeDefeatRelease() noexcept {
    const bool release = defeatRelease_;
    defeatRelease_ = false;
    return release;
}

void Tavern::reviveAfterDefeat() {
    // SENTENCES LANE -- THE ROPE DOES NOT REVIVE. The quay is the nemesis
    // ruling's and only the nemesis ruling's; a run the bench ended is not
    // woken on it. Refused outright, clock and body untouched.
    if (dialogue_.crimes().executed()) {
        return;
    }
    // The hours are gone and so is a quarter of the purse. NOTHING the rival
    // gained comes back: he is still on the rung, his house is still founded,
    // its toll is still on the price of a mug and the roll still says who holds
    // the Gullet. Permanence is the point.
    skipHours(kBlackoutHours);
    playerHp_ = playerHpMax_;
    playerFloored_ = false;
    if (standing_ == Standing::BeingEjected || standing_ == Standing::BeingWarned) {
        standing_ = Standing::Welcome;
    }
    armRivals();
}

// ---------------------------------------------------------------------------
// trade
// ---------------------------------------------------------------------------

void Tavern::tickPatrons() {
    if (drinkStock_ <= 0) {
        return;
    }
    Actor* bartender = findRole(ActorRole::Bartender, true);
    if (bartender == nullptr) {
        return;
    }
    for (Actor& actor : actors_) {
        if (!actor.present() || actor.activity() != Activity::Drinking) {
            continue;
        }
        // Staggered by id so the whole room does not order on the same second.
        if ((timeOfDay_ + actor.id() * 17) % kPatronDrinkEverySeconds != 0) {
            continue;
        }
        if (drinkStock_ <= 0 || !actor.takeCoin(kDrinkPrice)) {
            continue;
        }
        bartender->giveCoin(kDrinkPrice);
        --drinkStock_;
    }
}

Legend Tavern::earnedLegend() const {
    return legendOf(dialogue_.crimes(), dialogue_.skills(), dialogue_.standings(),
                    dialogue_.contracts(), Casebook{});
}

std::int32_t Tavern::drinkPriceForPlayer() const {
    if (negotiatedDrink_ >= 0) {
        return negotiatedDrink_;
    }
    const Actor* bartender = findRole(ActorRole::Bartender, false);
    if (bartender == nullptr) {
        return kDrinkPrice;
    }
    HaggleTerms terms;
    terms.basePrice = kDrinkPrice;
    terms.attitude = dialogue_.ledger().attitudeOf(bartender->id());
    terms.playerSkill = dialogue_.skills().level(kHaggleSkill);
    terms.merchantSkill = kStaff[1].streetwise;
    terms.goods = Goods::Drink;
    // S4: and what the guild behind the counter is worth to this buyer. THIS IS
    // THE TRADE HALF of "factions have real impact on the world" -- a mug of
    // ale costs a different number of coin because of a roll you are on and a
    // ladder you climbed, with no dialogue open and nobody haggling.
    terms.guildPercent = guildPricePercent(dialogue_.standings(), factionOf(*bartender));
    // S8: AND WHAT THE MAN WHO BEAT YOU TAKES OFF THE TOP. A rival who has
    // founded a trade house inside the guild behind this counter puts a
    // permanent cut on every price that guild quotes you -- see
    // NemesisBook::tollPercent. It is the same integer channel a rung already
    // moves, so a house founded over your body is legible as the price of a
    // mug going up and staying up.
    terms.guildPercent += nemesis_.tollPercent(factionOf(*bartender));
    // TASK #81: AND WHAT A CONTRACT PAID OFF BUYS BACK. THE TRADE is legend's
    // own name for a run of contracts taken and paid rather than left to
    // expire -- see legendOf's own comment. A rung on it is a discount here,
    // in the same channel and the same units as the guild's own rate, so
    // completing jobs for coin and completing them for standing are the same
    // ladder rather than two the player has to climb twice.
    terms.guildPercent += earnedLegend().pricePercent();
    return askingPrice(terms);
}

std::int32_t Tavern::roomPriceForPlayer() const {
    if (negotiatedRoom_ >= 0) {
        return negotiatedRoom_;
    }
    const Actor* innkeeper = findRole(ActorRole::Innkeeper, false);
    if (innkeeper == nullptr) {
        return kRoomPrice;
    }
    HaggleTerms terms;
    terms.basePrice = kRoomPrice;
    terms.attitude = dialogue_.ledger().attitudeOf(innkeeper->id());
    terms.playerSkill = dialogue_.skills().level(kHaggleSkill);
    terms.merchantSkill = kStaff[0].streetwise;
    terms.goods = Goods::Room;
    terms.guildPercent = guildPricePercent(dialogue_.standings(), factionOf(*innkeeper));
    terms.guildPercent += nemesis_.tollPercent(factionOf(*innkeeper));
    // TASK #81: see the matching note on drinkPriceForPlayer -- the same
    // Trade rung buys the same discount on a room.
    terms.guildPercent += earnedLegend().pricePercent();
    return askingPrice(terms);
}

ServiceResult Tavern::buyDrink() {
    if (standing_ == Standing::Barred) {
        return ServiceResult::Barred;
    }
    if (!isOpen()) {
        return ServiceResult::Closed;
    }
    Actor* bartender = findRole(ActorRole::Bartender, true);
    if (bartender == nullptr) {
        return ServiceResult::NobodyThere;
    }
    if (!playerKnown_ || bartender->distanceTo(playerX_, playerY_) > 2 * kSubOne) {
        return ServiceResult::TooFar;
    }
    // The behaviour change the whole social layer exists to produce. A
    // bartender who has caught you with a hand in his purse does not pour.
    if (dialogue_.ledger().attitudeOf(bartender->id()) == Attitude::Hostile) {
        return ServiceResult::Refused;
    }
    if (drinkStock_ <= 0) {
        return ServiceResult::OutOfStock;
    }
    const std::int32_t price = drinkPriceForPlayer();
    if (playerCoin_ < price) {
        return ServiceResult::NoCoin;
    }
    playerCoin_ -= price;
    bartender->giveCoin(price);
    --drinkStock_;
    ++playerDrinks_;
    negotiatedDrink_ = -1;
    bartender->faceToward(playerX_, playerY_);
    return ServiceResult::Served;
}

ServiceResult Tavern::rentRoom() {
    if (standing_ == Standing::Barred) {
        return ServiceResult::Barred;
    }
    Actor* innkeeper = findRole(ActorRole::Innkeeper, true);
    if (innkeeper == nullptr) {
        return ServiceResult::NobodyThere;
    }
    if (!playerKnown_ || innkeeper->distanceTo(playerX_, playerY_) > 2 * kSubOne) {
        return ServiceResult::TooFar;
    }
    if (dialogue_.ledger().attitudeOf(innkeeper->id()) == Attitude::Hostile) {
        return ServiceResult::Refused;
    }
    if (rentedRoom_ >= 0) {
        return ServiceResult::Served;  // already have one; the man does not charge twice
    }
    const std::int32_t price = roomPriceForPlayer();
    if (playerCoin_ < price) {
        return ServiceResult::NoCoin;
    }
    playerCoin_ -= price;
    innkeeper->giveCoin(price);
    negotiatedRoom_ = -1;
    // The rooms are let in order. Four of them, and the last three are for the
    // captains this house is named for -- so the player gets the first free one.
    rentedRoom_ = 0;
    innkeeper->faceToward(playerX_, playerY_);
    return ServiceResult::Served;
}

ServiceResult Tavern::sleepReadiness() const noexcept {
    // sleep()'s own three checks, unmoved and unduplicated: sleepUntil calls
    // this before it touches the clock, so the two can never quietly disagree
    // about where a bed answers.
    if (rentedRoom_ < 0) {
        return ServiceResult::NobodyThere;
    }
    const gull::GuestRoom& room = gull::kRooms[rentedRoom_];
    if (!playerKnown_ || playerBand_ != gull::kUpperBand) {
        return ServiceResult::TooFar;
    }
    const std::int32_t distance =
        std::max(wrap_abs(wrap_sub(q8_tile_centre(room.standX), playerX_)),
                 wrap_abs(wrap_sub(q8_tile_centre(room.standY), playerY_)));
    if (distance > 2 * kSubOne) {
        return ServiceResult::TooFar;
    }
    return ServiceResult::Served;
}

ServiceResult Tavern::sleepUntil(std::int32_t hour) {
    const ServiceResult ready = sleepReadiness();
    if (ready != ServiceResult::Served) {
        return ready;
    }
    skipTo(hourOfDay(((hour % 24) + 24) % 24));
    // THE MEND, and the whole of the owner's SLEEP/WAIT distinction in one
    // line. A night in a paid bed restores the body the same total way
    // reviveAfterDefeat always has; WAIT (the render layer's verb) moves the
    // identical clock and touches no hit point. Skill buys neither: this is a
    // bed working, not a number being bought.
    playerHp_ = playerHpMax_;
    return ServiceResult::Served;
}

ServiceResult Tavern::sleep() { return sleepUntil(7); }

// ---------------------------------------------------------------------------
// talking
// ---------------------------------------------------------------------------

TalkResult Tavern::talkToNearest() {
    TalkResult result;
    const Actor* actor = nearestTo(playerX_, playerY_, 2 * kSubOne);
    if (actor == nullptr) {
        return result;
    }
    result.speaker = actor->name();
    result.result = ServiceResult::Served;
    switch (actor->role()) {
        case ActorRole::Bartender:
            result.line = drinkStock_ > 0 ? "Ale is two. Wine is more than you have."
                                          : "Barrels are dry until the doors open again.";
            break;
        case ActorRole::Innkeeper:
            result.line = rentedRoom_ >= 0
                              ? "Your room is up the stair. Mind the fourth tread."
                              : "A bed is twelve, and it comes with the door bolted.";
            break;
        case ActorRole::Bouncer:
            result.line = standing_ == Standing::Welcome
                              ? "Keep your hands where the room can see them."
                              : "I have said my piece.";
            break;
        case ActorRole::PriestOfTheFlame:
            result.line = spellbook().loaded()
                              ? "The Flame is taught, not given. Sit, and I will show you one."
                              : "I have nothing to teach tonight.";
            break;
        case ActorRole::SkyrunnerContact:
            // Present, and guarded. S5's questline is the thing that changes
            // this answer; until then the refusal IS the content.
            result.result = ServiceResult::Refused;
            result.line = "You have the wrong table, and I have the wrong face for questions.";
            break;
        case ActorRole::Patron:
            result.line = "Whole ward is drinking on a dead man's tide.";
            break;
        case ActorRole::Vermin:
            // Unreachable: nearestTo answers with people. Handled anyway,
            // because the compiler asks and because "unreachable" is a claim
            // that stops being true the day somebody changes nearestTo.
            result.result = ServiceResult::NobodyThere;
            result.line.clear();
            break;
    }
    return result;
}

// ---------------------------------------------------------------------------
// conversation
// ---------------------------------------------------------------------------

std::int32_t Tavern::rosterSkillOf(const Actor& actor) const noexcept {
    // The authored number for this body, out of the roster table, without
    // building a whole Speaker to read one integer. Watchman Cull's kit-keeping
    // is 25 because notables.json says he inventories seized cargo for a
    // living, and that is exactly the skill a search is fought with.
    const std::size_t index = static_cast<std::size_t>(actor.id() - 1);
    if (index < kStaff.size()) {
        return kStaff[index].skillLevel;
    }
    if (index - kStaff.size() < kPatrons.size()) {
        return kPatrons[index - kStaff.size()].skillLevel;
    }
    return 0;
}

Speaker Tavern::speakerFor(const Actor& actor) const {
    Speaker speaker;
    speaker.actorId = actor.id();
    speaker.name = actor.name();
    speaker.epithet = actor.epithet();
    speaker.purse = actor.coin();
    // Ids are assigned 1..N in roster order and actors_ is never reordered, so
    // the roster row IS the actor. Guarded anyway: an id that fell outside the
    // table would otherwise read off the end of it.
    const std::size_t index = static_cast<std::size_t>(actor.id() - 1);
    const RosterEntry* entry = nullptr;
    if (index < kStaff.size()) {
        entry = &kStaff[index];
    } else if (index - kStaff.size() < kPatrons.size()) {
        entry = &kPatrons[index - kStaff.size()];
    }
    if (entry != nullptr) {
        speaker.notableId = entry->notableId;
        speaker.family = entry->family;
        speaker.skillId = entry->skillId;
        speaker.skillLevel = entry->skillLevel;
        speaker.haggleSkill = entry->streetwise;
        speaker.awareness = entry->streetwise;
        speaker.recruitsFor = entry->recruits;
    }
    if (const Faction* faction = dialogue_.factions().at(factionOf(actor)); faction != nullptr) {
        speaker.factionId = faction->id;
    }
    // The one man in the room who teaches, and the one whose ladder can open a
    // workbench. Which craftings and which rung are the raws' business, not
    // his role's -- see DialogueDirector::choose.
    speaker.teaches = actor.role() == ActorRole::PriestOfTheFlame;
    // S5. The one body in the room who buys what is not yours to sell. Being a
    // Skyrunner is not the test and is not enough: a cutpurse is not a fence,
    // and the ROLE is what says which of the two is in front of you.
    speaker.buysStolen = actor.role() == ActorRole::SkyrunnerContact;
    // And who can be leaned on. Not the two men paid to throw people out, not
    // the law, and not your own fence -- leaning on the fence is how you stop
    // having one.
    speaker.leanable = actor.role() != ActorRole::Bouncer &&
                       actor.role() != ActorRole::SkyrunnerContact &&
                       speaker.family != JobFamily::Watch;
    switch (actor.role()) {
        case ActorRole::Bartender:
            speaker.trades = true;
            speaker.goods = Goods::Drink;
            speaker.basePrice = kDrinkPrice;
            break;
        case ActorRole::Innkeeper:
            speaker.trades = true;
            speaker.goods = Goods::Room;
            speaker.basePrice = kRoomPrice;
            break;
        default:
            break;
    }
    // S8. What he is to the PLAYER, which is a different fact from what he is
    // to the ward. Only ever non-zero for somebody who has had them on the
    // floor, which is nearly nobody.
    if (const Nemesis* rival = nemesis_.of(actor.id()); rival != nullptr) {
        speaker.rivalWins = rival->wins;
        speaker.rivalTitle = rival->title;
        if (const ChapterRaw* house = nemesis_.chapters().at(rival->chapter);
            house != nullptr) {
            speaker.rivalHouse = house->displayName;
        }
    }
    // A mood override outranks the greeting: somebody on the floor of a taproom
    // has something else to say, and the raws already wrote it.
    if (actor.activity() == Activity::Downed) {
        speaker.moodKey = "mood.downed";
    } else if (standing_ == Standing::Warned || standing_ == Standing::BeingEjected) {
        // Being walked to the door is a state the whole room can see.
        if (actor.role() == ActorRole::Bouncer) {
            speaker.moodKey = "mood.harried";
        }
    }
    return speaker;
}

bool Tavern::holdsForTalk(const Actor& actor) const noexcept {
    if (talkingToId_ != actor.id() || !dialogue_.isOpen()) {
        return false;
    }
    const Activity doing = actor.activity();
    if (doing != Activity::Drinking && doing != Activity::Working &&
        doing != Activity::Walking) {
        return false;
    }
    // A brawler wears Walking while he routs; the fight keeps him.
    return std::find(brawlers_.begin(), brawlers_.end(), actor.id()) == brawlers_.end();
}

bool Tavern::talkToActor(std::int32_t actorId) {
    const Actor* actor = actorById(actorId);
    if (actor == nullptr || !actor->present() || isFloored(actor->activity()) ||
        actor->role() == ActorRole::Vermin) {
        return false;
    }
    dialogue_.setPlayerCoin(playerCoin_);
    dialogue_.setElapsedSeconds(static_cast<std::int32_t>(talkClock_ >= 0 ? talkClock_ : elapsed_));
    if (!dialogue_.open(speakerFor(*actor), timeOfDay_)) {
        talkingToId_ = -1;
        return false;
    }
    talkingToId_ = actor->id();
    lowerPlayerHands();
    if (Actor* turning = mutableActorById(actor->id()); turning != nullptr) {
        turning->faceToward(playerX_, playerY_);
    }
    return true;
}

bool Tavern::talkTo() {
    const Actor* actor = nearestTo(playerX_, playerY_, 2 * kSubOne);
    if (actor == nullptr) {
        dialogue_.close();
        talkingToId_ = -1;
        return false;
    }
    dialogue_.setPlayerCoin(playerCoin_);
    dialogue_.setElapsedSeconds(static_cast<std::int32_t>(talkClock_ >= 0 ? talkClock_ : elapsed_));
    if (!dialogue_.open(speakerFor(*actor), timeOfDay_)) {
        talkingToId_ = -1;
        return false;
    }
    talkingToId_ = actor->id();
    // STANCE (lower rule 3): a conversation opening lowers the hands -- the
    // hand does one thing, and talking is not it.
    lowerPlayerHands();
    if (Actor* turning = mutableActorById(actor->id()); turning != nullptr) {
        // They look at you while you talk to them. Cheap, and it is the whole
        // difference between a person and a prop.
        turning->faceToward(playerX_, playerY_);
    }
    return true;
}

void Tavern::spreadWitness(std::int32_t victimId, Deed deed) {
    // THREE CONDITIONS, and S3 only had one of them.
    //
    // The S3 review found that widening kWitnessRangeTiles from 8 to a hundred
    // thousand kept the whole gate green, and that the filter was 2D: an actor
    // asleep in a guest room directly above the taproom "saw" a robbery through
    // the floor, and an actor in the snug behind the partition wall saw one
    // through masonry. So the rule is now stated in full and every clause of it
    // has a case that goes red when it is removed:
    //
    //   1. WITHIN RANGE   eight tiles, and a test stands somebody just outside
    //                     it and requires that they remember nothing.
    //   2. SAME FLOOR     a band comparison. A body on the guest floor is not
    //                     in the taproom, whatever its (x, y) says.
    //   3. LINE OF SIGHT  asked of the tiles, through the one function that
    //                     answers "does this block a ray".
    //   4. S9 -- AND THEY ACTUALLY NOTICED. Light, sound, whether they were
    //      facing you and how much SKYRUNNING is behind your feet. Asked
    //      through the one rule witnessCount asks, so a deed cannot be
    //      remembered by somebody the heat never counted.
    if (!playerKnown_) {
        return;
    }
    // VOICE LANE: THEY TURN TO LOOK. A blow, a blade, a killing turns every
    // head that saw it -- talkTo's own "the whole difference between a person
    // and a prop", for violence. Only violence: a bought drink or a lifted
    // purse turns nobody, so the gate's own tavern driver (which buys and
    // talks and never swings) hashes exactly as it did. And only a body with
    // nowhere to be: one working, drinking or watching at its post. A walker
    // keeps walking, the fight's own men, the house's ladder and the closing
    // Watch have facings of their own, and the floor faces the floor.
    const bool violence = deed == Deed::Struck || deed == Deed::DrewSteel || deed == Deed::Slew;
    for (Actor& actor : actors_) {
        if (actor.id() == victimId) {
            continue;
        }
        if (!noticeBy(actor).seen) {
            continue;
        }
        dialogue_.ledger().witness(actor.id(), deed);
        if (violence && (actor.activity() == Activity::Working ||
                         actor.activity() == Activity::Drinking ||
                         actor.activity() == Activity::Watching)) {
            actor.faceToward(playerX_, playerY_);
        }
    }
}

// ---------------------------------------------------------------------------
// the guilds
// ---------------------------------------------------------------------------

std::int32_t Tavern::factionOf(const Actor& actor) const noexcept {
    // The Skyrunner contact is asked by ROLE and everybody else by job family,
    // and that is not so much a special case as the only place the two differ:
    // Wisp presents as a wastrel (wastrel.streetlife is deliberately
    // unaffiliated in the owner's raws) and IS villain.skyrunner. Presented
    // identity versus true identity, which this project has a ruling about.
    if (actor.role() == ActorRole::SkyrunnerContact) {
        return dialogue_.factions().factionForJobPrefix("villain");
    }
    const std::size_t index = static_cast<std::size_t>(actor.id() - 1);
    const RosterEntry* entry = nullptr;
    if (index < kStaff.size()) {
        entry = &kStaff[index];
    } else if (index - kStaff.size() < kPatrons.size()) {
        entry = &kPatrons[index - kStaff.size()];
    }
    if (entry == nullptr) {
        return -1;
    }
    return dialogue_.factions().factionForJobPrefix(jobFamilyKey(entry->family));
}

std::int32_t Tavern::enemyPresence() const noexcept {
    const FactionLedger& standings = dialogue_.standings();
    std::int32_t count = 0;
    for (const Actor& actor : actors_) {
        if (!actor.present()) {
            continue;
        }
        const std::int32_t theirs = factionOf(actor);
        if (theirs < 0) {
            continue;
        }
        for (const std::int32_t rival : dialogue_.factions().rivalsOf(theirs)) {
            if (standings.rank(rival) > 0) {
                ++count;
                break;
            }
        }
    }
    return count;
}

void Tavern::applyRivalHostility() {
    FactionLedger& standings = dialogue_.standings();
    for (const Actor& actor : actors_) {
        if (!actor.present()) {
            continue;
        }
        const std::int32_t theirs = factionOf(actor);
        if (theirs < 0) {
            continue;
        }
        for (const std::int32_t rival : dialogue_.factions().rivalsOf(theirs)) {
            if (standings.rank(rival) <= 0) {
                continue;
            }
            // seed(), not record(): this is the standing an authored
            // relationship implies, which is exactly what that call exists for.
            // Nobody did anything to anybody -- you put on the other colours.
            dialogue_.ledger().seed(actor.id(), kHostileAtOrBelow);
            break;
        }
    }
}

std::int32_t Tavern::graceSecondsForPlayer() const noexcept {
    const FactionLedger& standings = dialogue_.standings();
    const std::int32_t watch = dialogue_.factions().indexOf("watch");
    const std::int32_t roofs = dialogue_.factions().indexOf("skyrunners");
    if (watch < 0 || roofs < 0) {
        return kGraceSeconds;
    }
    // Divided by five so the whole 0..100 influence scale is worth twenty
    // seconds of rope either way, and clamped so a house never gives none and
    // never gives all night.
    std::int32_t swing = (standings.influence(watch) - standings.influence(roofs)) / 5;
    // S5. `grace` is the Watch's second rung, and until now it was a token with
    // no reader -- the S4 review found it, and found the trap in it too: the
    // swing above reads INFLUENCE, the ward's balance of power, which has
    // nothing to do with the token that happens to share the word. Now the
    // token means what it says. A house gives a watchman longer to finish his
    // drink, because the house would rather not explain itself later.
    if (standings.unlocked(watch, "grace")) {
        swing += 8;
    }
    // And it gives a wanted man none of it: heat is what the ward has HEARD,
    // and a bouncer hears everything.
    if (dialogue_.crimes().warrant()) {
        swing -= 10;
    }
    return std::clamp(kGraceSeconds + swing, kGraceSecondsFloor, kGraceSecondsCeiling);
}

void Tavern::applyReply(Reply& reply) {
    if (!reply.ok) {
        return;
    }
    switch (reply.kind) {
        case TopicKind::Buy: {
            // The intent came from the dialogue layer; the counter resolves it,
            // through exactly the same buyDrink()/rentRoom() that the S2 verbs
            // used. One purchase path, not two.
            const bool drink = dialogue_.speaker().goods == Goods::Drink;
            const std::int32_t before = playerCoin_;
            const ServiceResult served = drink ? buyDrink() : rentRoom();
            if (served == ServiceResult::Served) {
                reply.line = "PAID " + std::to_string(before - playerCoin_) + "C.";
            } else {
                // The refusal a person would say, not the enum's name for it.
                reply.line = std::string(
                    counterRefusal(served, drink ? Goods::Drink : Goods::Room));
                reply.ok = false;
            }
            dialogue_.setPlayerCoin(playerCoin_);
            reply.coinDelta = 0;
            break;
        }
        case TopicKind::Trade:
            if (reply.coinDelta < 0) {
                // A struck price is an AGREEMENT, not a payment: no coin moves
                // here. It is remembered, and the purchase that follows across
                // the counter -- buyDrink(), rentRoom() -- charges it.
                if (dialogue_.speaker().goods == Goods::Drink) {
                    negotiatedDrink_ = -reply.coinDelta;
                } else {
                    negotiatedRoom_ = -reply.coinDelta;
                }
                reply.coinDelta = 0;
            }
            break;
        case TopicKind::BuyDrinkFor:
            if (reply.coinDelta < 0) {
                // The drink comes off the bar like any other. Dry barrels do not
                // undo the gesture: you offered, and the room saw you offer.
                if (drinkStock_ > 0) {
                    --drinkStock_;
                    if (Actor* bartender = findRole(ActorRole::Bartender, true);
                        bartender != nullptr) {
                        bartender->giveCoin(-reply.coinDelta);
                    }
                }
                spreadWitness(talkingToId_, Deed::BoughtDrink);
            }
            break;
        case TopicKind::PickPocket:
            if (reply.offence) {
                // Caught. Everybody who could see it remembers, the ward hears,
                // and the house sends somebody over.
                spreadWitness(talkingToId_, Deed::Robbed);
                reportOffence(Offence::Stole);
            } else if (reply.coinDelta > 0) {
                // The coin came off a real purse and the world says so.
                if (Actor* victim = mutableActorById(talkingToId_); victim != nullptr) {
                    // Discarded on purpose: the lift was already capped at what
                    // is in the purse, and a refusal here would mean the purse
                    // moved between the two, which nothing can do.
                    (void)victim->takeCoin(reply.coinDelta);
                }
            }
            break;
        default:
            break;
    }
    if (reply.coinDelta != 0) {
        playerCoin_ = std::max(0, wrap_add(playerCoin_, reply.coinDelta));
        dialogue_.setPlayerCoin(playerCoin_);
    }
    if (reply.ranked) {
        // The moment the room learns whose side you are on. Every rival present
        // is seeded hostile -- see applyRivalHostility, and note that it is the
        // ROOM applying it and not the dialogue layer, which still has no idea
        // there is a room.
        applyRivalHostility();
    }
    if (reply.criminal) {
        // WHO SAW IT is the room's business and only the room's: the dialogue
        // layer still does not know there is a room. A caught hand is seen by
        // the person whose wrist it is, whatever else is true of the taproom.
        const bool seen = reply.offence || witnessCount(talkingToId_) > 0;
        if (reply.kind == TopicKind::Lean && reply.ok) {
            spreadWitness(talkingToId_, Deed::Robbed);
        }
        noteCrimeUnderPersona(reply.crime, seen, talkingToId_);
    }
    if (reply.closes) {
        talkingToId_ = -1;
    }
}

std::int32_t Tavern::witnessCount(std::int32_t exceptId) const noexcept {
    if (!playerKnown_) {
        return 0;
    }
    std::int32_t seen = 0;
    for (const Actor& actor : actors_) {
        if (actor.id() == exceptId) {
            continue;
        }
        // S9 ROUTES THIS THROUGH THE NOTICE RULE. The three clauses S3 fixed --
        // range, floor, line of sight -- are still every bit of it that they
        // were, and they now live in noticeBy() with light, sound, facing and
        // the skill beside them. One rule, two callers, and no way for a crime
        // to be witnessed by one path and missed by the other.
        if (noticeBy(actor).seen) {
            ++seen;
        }
    }
    return seen;
}

// ---------------------------------------------------------------------------
// S9: light, sound, and who is in a position to notice
// ---------------------------------------------------------------------------

void Tavern::setPlayerMotion(bool moving, bool running) noexcept {
    stealth_.setMotion(moving, running);
}

std::vector<SimLight> Tavern::simLights() const {
    // ONE LIST OF LAMPS, TWO CONSUMERS. houseLights() is what the renderer
    // draws and this is what the law weighs, and they are the same lights
    // derived from the same rule: a flame that is bright to the eye and dark to
    // a watchman would be the exact bug that having two fields invites.
    std::vector<SimLight> lights;
    for (const gull::HouseLight& light : houseLights()) {
        std::int32_t luminance = 0;
        switch (light.kind) {
            case gull::LightKind::Hearth:
                // A banked fire in a stone hearth throws the furthest of the
                // three, which is why the room going dark at three in the
                // morning is the burglar's hour.
                luminance = 22;
                break;
            case gull::LightKind::Lantern:
                luminance = 16;
                break;
            case gull::LightKind::Candle:
                luminance = 9;
                break;
        }
        lights.push_back(SimLight{light.x, light.y, light.band, luminance});
    }
    // Phase 11: live LIGHT hold on the player enters the exact same SimLight list
    // that lightOnPlayer(), lightAt(), and noticeBy() read.
    const std::int32_t spellLum = playerLightLuminance();
    if (playerKnown_ && spellLum > 0) {
        lights.push_back(
            SimLight{q8_tile(playerX_), q8_tile(playerY_), playerBand_, spellLum});
    }
    return lights;
}

std::int32_t Tavern::lightAt(std::int32_t tileX, std::int32_t tileY,
                             std::int32_t band) const noexcept {
    const bool indoors = gull::insideFootprint(tileX, tileY);
    return illuminationAt(simLights(), tileX, tileY, band, timeOfDay_, indoors);
}

std::int32_t Tavern::lightOnPlayer() const noexcept {
    if (!playerKnown_) {
        return 0;
    }
    return lightAt(q8_tile(playerX_), q8_tile(playerY_), playerBand_);
}

Notice Tavern::noticeBy(const Actor& actor) const noexcept {
    NoticeInput in;
    in.stance = stealth_.stance();
    in.noise = stealth_.noise();
    in.roomNoise = noise();
    in.sneakLevel = dialogue_.skills().level(kRoofSkill);
    if (!playerKnown_) {
        in.oblivious = true;
        return noticeOf(in);
    }
    // The three refusals that are not a matter of degree. A rat is not a
    // witness, a man on the floor is not a witness, and somebody who is not in
    // the room at all is not a witness.
    // WATCH & RHYTHM BUILD: "on the floor" is isFloored -- Downed OR Dead.
    // Until this build a corpse could witness (and, for the Watch, SEE) --
    // slayActor skipped floored bystanders itself, but tickWatch's
    // canSeePlayer came through here and a killed watchman would have gone
    // on closing. A dead man is not a witness.
    if (!actor.present() || isFloored(actor.activity()) ||
        actor.role() == ActorRole::Vermin) {
        in.oblivious = true;
        return noticeOf(in);
    }
    // SAME FLOOR. A body on the guest floor is not in the taproom, whatever its
    // (x, y) says -- the S3 review's own finding, kept exactly.
    if (actor.band() != playerBand_) {
        in.oblivious = true;
        return noticeOf(in);
    }
    const std::int32_t dx = actor.x() - playerX_;
    const std::int32_t dy = actor.y() - playerY_;
    const std::int32_t distance = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
    if (distance > kWitnessRangeTiles * kSubOne) {
        in.oblivious = true;
        return noticeOf(in);
    }
    in.distanceQ8 = distance;
    // Arm's reach needs no sight line -- see kWitnessReachTiles on why the bar
    // counter is the reason that clause exists.
    in.lineOfSight = distance <= kWitnessReachTiles * kSubOne || tiles_ == nullptr ||
                     tiles_->lineOfSight(actor.tileX(), actor.tileY(), q8_tile(playerX_),
                                         q8_tile(playerY_), playerBand_);
    in.observerFacing = actor.facing();
    in.bearingToBody = bearingTo(actor.x(), actor.y(), playerX_, playerY_);
    // VERIFICATION GAP (S9): the rule reads the light on the PLAYER'S tile and
    // nothing else. An actor standing under a lantern is no easier for the
    // player to make out than one in the dark, because nothing in this build
    // asks -- there is no player-side perception at all, only the room's
    // perception of the player. The field is symmetric and would answer it;
    // what is missing is a caller.
    in.light = lightOnPlayer();
    // WHOSE JOB IS LOOKING. A bouncer on the floor, anybody already closing on
    // the player, and every watchman -- derived from the owner's own
    // factions.json through factionOf, so nobody wrote a second table.
    const Activity doing = actor.activity();
    in.alert = actor.role() == ActorRole::Bouncer || doing == Activity::Watching ||
               doing == Activity::Warning || doing == Activity::Ejecting ||
               doing == Activity::Brawling ||
               factionOf(actor) == dialogue_.factions().indexOf("watch");
    return noticeOf(in);
}

std::int32_t Tavern::watchersInReach() const noexcept {
    if (!playerKnown_) {
        return 0;
    }
    std::int32_t count = 0;
    for (const Actor& actor : actors_) {
        // THE SAME FOUR REFUSALS noticeBy applies before it weighs anything --
        // present, upright, not vermin, same floor, within the witness range.
        // Deliberately not factored into a shared helper: noticeBy returns a
        // Notice and this returns a count, and a helper that returned "is this
        // one oblivious" would be a third place the range could drift.
        if (!actor.present() || isFloored(actor.activity()) ||
            actor.role() == ActorRole::Vermin || actor.band() != playerBand_) {
            continue;
        }
        const std::int32_t dx = actor.x() - playerX_;
        const std::int32_t dy = actor.y() - playerY_;
        const std::int32_t distance = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
        if (distance > kWitnessRangeTiles * kSubOne) {
            continue;
        }
        ++count;
    }
    return count;
}

Notice Tavern::worstNotice() const noexcept {
    Notice worst;
    bool any = false;
    for (const Actor& actor : actors_) {
        const Notice one = noticeBy(actor);
        // The one who reads you best. Ties break on the earlier id, because
        // actors_ is never reordered -- so two runs cannot disagree about who
        // is looking hardest.
        //
        // S10 FIXED THE MARGIN THIS RANKS ON. It was `read - cover`, and
        // noticeOf decides with `read + noise > cover` -- so the NOISE the body
        // is making was left out of the comparison that picks whose opinion
        // counts. A body running through a dark room could be ranked behind a
        // sleeping man whose Notice reads a flat zero, and `hidden()` would
        // then answer off the sleeper while a bouncer four tiles away had
        // seen=true. Found by a case that expected an upright sprint to be
        // noticed and got HIDDEN back with `read=0 cover=20 noise=0` -- the
        // signature of an oblivious actor winning the ranking.
        const std::int32_t margin = one.read + one.noise - one.cover;
        if (!any || margin > worst.read + worst.noise - worst.cover) {
            worst = one;
            any = true;
        }
    }
    return worst;
}

void Tavern::injurePlayer(std::int32_t amount) {
    // SENTENCES LANE: the bit is the corpse. No blow lands on a hanged man.
    if (amount <= 0 || dialogue_.crimes().executed()) {
        return;
    }
    amount = scaleDamageTaken(amount, difficulty_);  // PHASE 15+ (Lane F): identity at 0
    playerHp_ = std::max(kPlayerBrawlFloor, playerHp_ - amount);
    if (playerHp_ <= kPlayerBrawlFloor) {
        playerFloored_ = true;
    }
}

// ---------------------------------------------------------------------------
// the sheet and the wind -- fatigue build
// ---------------------------------------------------------------------------

void Tavern::setPlayerAttributes(const AttributeBlock& attributes) noexcept {
    playerAttributes_ = attributes;
    // The boot seam refills on purpose: a body arrives at the Docks rested,
    // and this is called once beside setPlayerHealth, never mid-game.
    fatigue_.resetFor(playerAttributes_);
}

void Tavern::stepPlayerFatigue(bool moving, bool sprinting) noexcept {
    // PHASE 15+ LANE C: the ALMIGHTY's gift reads the wind the last step left.
    if (fatigue_.currentFine() <= 0 && origin_.omen() == Omen::Almighty) {
        omenRestoresWind();
    }
    if (moving && sprinting) {
        // The sprinting step pays its drain and earns nothing back -- the
        // reference's own "regen while not draining" rule.
        fatigue_.drain(kSprintDrainFinePerStep);
        return;
    }
    // HELD-EFFECTS BUILD: the EFFECTIVE sheet, here and at every attribute
    // reader below -- a live tuning is felt exactly where the base sheet is,
    // and nowhere else. Identical to the base at an empty table.
    fatigue_.regen(fatigueRegenFinePerStep(
        effectiveAttributes().value(AttributeId::Vigor),
        dialogue_.skills().level(kGritSkill), moving));
}

void Tavern::chargePlayerJump() noexcept {
    // A standing jump is legs, not climbing: AGI still prices it, but no
    // amount of skyrunning makes hopping free -- the roofs teach walls.
    fatigue_.drain(verticalFatigueCostFine(
        kJumpFatiguePoints, effectiveAttributes().value(AttributeId::Agility), 0));
}

void Tavern::chargePlayerMantle() noexcept {
    fatigue_.drain(verticalFatigueCostFine(
        kMantleFatiguePoints, effectiveAttributes().value(AttributeId::Agility),
        dialogue_.skills().level(kRoofSkill)));
}

void Tavern::chargePlayerLeap() noexcept {
    fatigue_.drain(verticalFatigueCostFine(
        kLeapFatiguePoints, effectiveAttributes().value(AttributeId::Agility),
        dialogue_.skills().level(kRoofSkill)));
}

AttributeBlock Tavern::effectiveAttributes() const noexcept {
    // Base sheet plus every live tuning, per-attribute total clamped to the
    // spellforge limit BEFORE it is added -- "a live nudge is read by every
    // check in the game, so it is held to +/-2 however many rows stack"
    // (spells.json's own notes) -- and AttributeBlock::setValue holds the
    // floor/ceiling after. With no holds live this returns the base sheet
    // bit for bit, which is what keeps every pre-existing capture identical.
    AttributeBlock out = playerAttributes_;
    if (heldEffects_.empty()) {
        return out;
    }
    std::array<std::int32_t, kAttributeCount> delta{};
    for (const ActiveHold& hold : heldEffects_) {
        if (hold.kind != HoldKind::Attribute) {
            continue;
        }
        delta[static_cast<std::size_t>(hold.attribute)] += hold.magnitude;
    }
    for (std::size_t i = 0; i < kAttributeCount; ++i) {
        const AttributeId id = static_cast<AttributeId>(i);
        const std::int32_t clamped =
            std::clamp(delta[i], -kAttributeModifierLimit, kAttributeModifierLimit);
        if (clamped != 0) {
            out.setValue(id, playerAttributes_.value(id) + clamped);
        }
    }
    return out;
}

void Tavern::applyHeldEffects() noexcept {
    // The one derived consequence a hold has beyond the readers that consult
    // effectiveAttributes() live: the pool's ceiling is a function of the
    // sheet, so it re-derives here -- WITHOUT a refill (resizeFor's own
    // contract), or recasting a MGT tuning would be a wind faucet.
    fatigue_.resizeFor(effectiveAttributes());
}

void Tavern::sweepHeldEffects() {
    bool lapsed = false;
    for (std::size_t i = 0; i < heldEffects_.size();) {
        if (heldEffects_[i].expiresAt <= elapsed_) {
            if (heldEffects_[i].kind == HoldKind::Attribute) {
                lapsed = true;
            }
            heldEffects_.erase(heldEffects_.begin() + static_cast<std::ptrdiff_t>(i));
        } else {
            ++i;
        }
    }
    for (std::size_t i = 0; i < moraleHolds_.size();) {
        if (moraleHolds_[i].expiresAt <= elapsed_) {
            moraleHolds_.erase(moraleHolds_.begin() + static_cast<std::ptrdiff_t>(i));
        } else {
            ++i;
        }
    }
    if (lapsed) {
        applyHeldEffects();
    }
}

Tavern::StealResult Tavern::crackStrongbox() {
    StealResult out;
    if (!playerKnown_ || playerBand_ != gull::kUpperBand) {
        out.result = ServiceResult::TooFar;
        out.line = "NOTHING HERE TO OPEN.";
        return out;
    }
    const std::int32_t room = gull::roomAtStand(q8_tile(playerX_), q8_tile(playerY_));
    if (room < 0) {
        out.result = ServiceResult::TooFar;
        out.line = "NOTHING HERE TO OPEN.";
        return out;
    }
    if (room == rentedRoom_) {
        // Your own box. Not a crime, and the room says so rather than letting a
        // player farm the tally by renting a bed and robbing themselves.
        out.result = ServiceResult::Refused;
        out.line = "THAT ONE IS YOURS.";
        return out;
    }
    const std::int32_t bit = 1 << room;
    if ((crackedBoxes_ & bit) != 0) {
        out.result = ServiceResult::OutOfStock;
        out.line = "ALREADY EMPTY.";
        return out;
    }
    // S9. THE BOX IS LOCKED. S5's burglary was a keypress beside a container
    // that had no lid on it; CRACKSMANSHIP was read once, afterwards, to scale
    // what fell out. The lock has to be OPEN before a hand goes in, and getting
    // it open is beginPick() and probeLock() -- or forceLock(), and the noise.
    if ((openedLocks_ & bit) == 0) {
        out.result = ServiceResult::Refused;
        out.line = (jammedLocks_ & bit) != 0 ? "THE LOCK IS RUINED. FORCE IT OR LEAVE IT."
                                             : "IT IS LOCKED.";
        return out;
    }
    crackedBoxes_ |= bit;
    const std::int32_t craft = dialogue_.skills().level(kThieverySkill);
    // WHAT A HAND THE WARD HAS TAKEN STILL MANAGES. The only lasting
    // statistical penalty in this build, and it is canon's: DECISIONS.md says a
    // Skyrunner loses the hand on a first offence, so a cracksman who has been
    // through the Watch's yard is worth half of what he was.
    const std::int32_t hands = dialogue_.crimes().takePercent();
    out.coin = (kStrongboxCoin + craft / 4) * hands / 100;
    out.loot = std::max(1, (1 + craft / 20) * hands / 100);
    // AND WHAT A BOOT THROUGH THE LID COSTS. Forcing always works, and this is
    // the price of it: half the coin, because a box that has been stove in
    // spills, and because a cracksman who can pick should.
    if ((forcedLocks_ & bit) != 0) {
        out.coin = (out.coin * kForcedYieldPercent) / 100;
    }
    out.seen = witnessCount(kPlayerActorId) > 0;
    playerCoin_ = wrap_add(playerCoin_, out.coin);
    dialogue_.setPlayerCoin(playerCoin_);
    dialogue_.crimes().takeLoot(out.loot);
    // AND A PIECE WITH A NAME ON IT. The anonymous "loot" above is what a fence
    // buys by the handful and asks nothing about; this is the cup, the chart,
    // the signet -- the thing a recovery contract can ask for by name and a
    // watchman can hang on you. One a box, because there is one of it.
    const std::int32_t piece = dialogue_.crimes().stash().add(Contraband::Artifact, 1);
    // AND IT IS THE PIECE SOMEBODY ASKED FOR. S6 put an integer in the sack and
    // let the brief promise a christening cup; the object had no existence.
    // Now the box yields the object the job named, the job records that it has
    // it, and a recovery contract can only be settled with pieces lifted while
    // the player was actually carrying it. nullptr means nobody had asked --
    // then it is anonymous loot and a fence's problem.
    const Contract* wanted = piece > 0 ? dialogue_.contracts().recoverPiece() : nullptr;
    noteCrimeUnderPersona(Crime::Burgle, out.seen, kPlayerActorId);
    if (out.seen) {
        spreadWitness(kPlayerActorId, Deed::Robbed);
        reportOffence(Offence::Stole);
    }
    out.result = ServiceResult::Served;
    // out.loot is (1 + cracksmanship/20) scaled by what hands the player still
    // has, so it is 2 at level 20 and 3 at level 40 -- and until this pass a
    // cracksman good enough to take three of anything was told he had taken
    // "3 PIECE".
    out.line = "CRACKED IT - " + std::to_string(out.coin) + "C AND " +
               std::to_string(out.loot) + (out.loot == 1 ? " PIECE" : " PIECES") +
               (out.seen ? ", AND SEEN." : ".");
    if (wanted != nullptr && !wanted->thing.empty()) {
        // THE OWNER'S OWN WORDS, upper-cased for the 4x6 font and nothing else
        // done to them. No programmer named this object.
        std::string named;
        named.reserve(wanted->thing.size());
        for (const char c : wanted->thing) {
            named.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
        }
        out.line += " " + named + ".";
    } else if (piece > 0) {
        out.line += " SOMETHING WITH A NAME ON IT.";
    }
    return out;
}

// ---------------------------------------------------------------------------
// S9: the lock, the wire, and the boot
// ---------------------------------------------------------------------------

Lock Tavern::strongboxLock(std::int32_t room) noexcept {
    Lock lock;
    // THE ROOM INDEX IS THE LOCK'S IDENTITY, so the same seed builds the same
    // four locks every time and a player who has worked this box before knows
    // where its pins sit. Offset by one so room 0 is not lock id 0, which is
    // what an uninitialised Lock would be.
    lock.id = room + 1;
    lock.pins = kStrongboxPins;
    lock.wards = strongboxWards(room);
    return lock;
}

void Tavern::setPicks(std::int32_t picks) noexcept {
    picks_ = std::max(0, picks);
}

void Tavern::movePick(std::int32_t delta) noexcept {
    picking_.moveDepth(delta);
}

void Tavern::abandonPick() noexcept {
    picking_.abandon();
    pickingRoom_ = -1;
}

Tavern::PickResult Tavern::beginPick() {
    PickResult out;
    if (!playerKnown_ || playerBand_ != gull::kUpperBand) {
        out.result = ServiceResult::TooFar;
        out.line = "NOTHING HERE TO PICK.";
        return out;
    }
    const std::int32_t room = gull::roomAtStand(q8_tile(playerX_), q8_tile(playerY_));
    if (room < 0) {
        out.result = ServiceResult::TooFar;
        out.line = "NOTHING HERE TO PICK.";
        return out;
    }
    const std::int32_t bit = 1 << room;
    if (room == rentedRoom_) {
        // Your own box, and your own key. Refused for the same reason cracking
        // it is: renting a bed to burgle yourself is not a crime and must not
        // be a way to farm the skill either.
        out.result = ServiceResult::Refused;
        out.line = "THAT ONE IS YOURS.";
        return out;
    }
    if ((openedLocks_ & bit) != 0) {
        out.result = ServiceResult::OutOfStock;
        out.line = "IT IS ALREADY OPEN.";
        return out;
    }
    if ((jammedLocks_ & bit) != 0) {
        out.result = ServiceResult::Refused;
        out.feel = Feel::Jammed;
        out.line = "THE WARDS ARE RUINED. FORCE IT OR LEAVE IT.";
        return out;
    }
    if (picks_ <= 0) {
        out.result = ServiceResult::NoCoin;
        out.line = "NO WIRE LEFT.";
        return out;
    }
    picking_.begin(strongboxLock(room), worldSeed_, dialogue_.skills().level(kThieverySkill));
    pickingRoom_ = room;
    // R3: the wire going in is the act. Somebody in the room watching a
    // dockhand -- or a watchman, a priest, a shopkeeper -- kneel at a strange
    // box with a pick drops the face (the owner's own example).
    notePickUnderPersona(witnessCount(kPlayerActorId) > 0);
    // STANCE (lower rule 3): the wire is in; the fists come down.
    lowerPlayerHands();
    out.result = ServiceResult::Served;
    // picks_ is at least one here -- the arm above refuses an empty roll -- and
    // one is exactly the case a player hits on their last wire, which is when
    // this line matters most and when it used to read "1 PICKS".
    const std::int32_t pins = picking_.lock().pins;
    out.line = "WIRE IN. " + std::to_string(pins) + (pins == 1 ? " PIN, " : " PINS, ") +
               std::to_string(picks_) + (picks_ == 1 ? " PICK." : " PICKS.");
    return out;
}

Tavern::PickResult Tavern::probeLock() {
    PickResult out;
    if (!picking_.open() || pickingRoom_ < 0) {
        out.result = ServiceResult::NobodyThere;
        out.feel = Feel::Nothing;
        out.line = "NOTHING UNDER THE WIRE.";
        return out;
    }
    const std::int32_t room = pickingRoom_;
    const std::int32_t bit = 1 << room;
    const Feel feel = picking_.probe(picks_);
    out.feel = feel;
    out.result = ServiceResult::Served;

    // EVERY PROBE IS A SOUND, and a snapped pick is a louder one. It goes into
    // the same StealthState a footstep does, so the room judges a lock being
    // worked exactly the way it judges everything else.
    stealth_.makeNoise(feel == Feel::Broke || feel == Feel::Jammed ? kBreakNoise : kProbeNoise);

    // THE HANDS ARE CHARGED FOR THE ATTEMPT, not for the success. Morrowind's
    // own rule, and the one this project has been applying since S3: you get
    // better at locks by working locks, including the ones that beat you.
    dialogue_.skills().use(kThieverySkill);

    switch (feel) {
        case Feel::Set:
            out.line = "A PIN DROPS. " + std::to_string(picking_.pinsSet()) + "/" +
                       std::to_string(picking_.lock().pins) + ".";
            break;
        case Feel::TooShallow:
            out.line = "TOO SHALLOW.";
            break;
        case Feel::TooDeep:
            out.line = "TOO DEEP.";
            break;
        case Feel::NoFeel:
            out.line = "NOTHING. YOU CANNOT TELL WHERE.";
            break;
        case Feel::Broke:
            out.line = "THE PICK SNAPS. " + std::to_string(picks_) + " LEFT.";
            break;
        case Feel::Jammed:
            jammedLocks_ |= bit;
            pickingRoom_ = -1;
            out.line = "THE LAST PICK SNAPS OFF IN THE WARDS.";
            break;
        case Feel::Open:
            openedLocks_ |= bit;
            pickingRoom_ = -1;
            // A LOCK THAT COMES OPEN IS WORTH MORE THAN A PIN. The extra effort
            // is the whole of the level-up curve for this skill: a cracksman
            // rises by finishing, not by fiddling.
            dialogue_.skills().use(kThieverySkill, 3);
            out.opened = true;
            out.line = "IT GIVES. THE BOX IS OPEN.";
            break;
        default:
            out.line = "NOTHING UNDER THE WIRE.";
            break;
    }
    // WHO HEARD IT. Judged after the noise is in the air, which is why
    // makeNoise is above and not below: probing a lock in a house with people
    // still in it is a different act from probing one at four in the morning,
    // and it is the same rule that decides both.
    out.seen = witnessCount(kPlayerActorId) > 0;
    // R3: and every probe after it, read against the face.
    notePickUnderPersona(out.seen);
    if (out.seen) {
        spreadWitness(kPlayerActorId, Deed::Robbed);
        reportOffence(Offence::Stole);
        out.line += " SEEN.";
    }
    return out;
}

Tavern::PickResult Tavern::forceLock() {
    PickResult out;
    if (!playerKnown_ || playerBand_ != gull::kUpperBand) {
        out.result = ServiceResult::TooFar;
        out.line = "NOTHING HERE TO FORCE.";
        return out;
    }
    const std::int32_t room = gull::roomAtStand(q8_tile(playerX_), q8_tile(playerY_));
    if (room < 0) {
        out.result = ServiceResult::TooFar;
        out.line = "NOTHING HERE TO FORCE.";
        return out;
    }
    if (room == rentedRoom_) {
        out.result = ServiceResult::Refused;
        out.line = "THAT ONE IS YOURS.";
        return out;
    }
    const std::int32_t bit = 1 << room;
    if ((openedLocks_ & bit) != 0) {
        out.result = ServiceResult::OutOfStock;
        out.line = "IT IS ALREADY OPEN.";
        return out;
    }
    picking_.abandon();
    pickingRoom_ = -1;
    openedLocks_ |= bit;
    forcedLocks_ |= bit;
    // THE LOUDEST THING IN THE BUILDING. Nothing about this is subtle and that
    // is the design: force is always available, always works, and is never the
    // quiet answer.
    stealth_.makeNoise(kForceNoise);
    out.result = ServiceResult::Served;
    out.feel = Feel::Forced;
    out.opened = true;
    out.line = "THE LID GOES. LOUDLY.";
    out.seen = witnessCount(kPlayerActorId) > 0;
    if (out.seen) {
        spreadWitness(kPlayerActorId, Deed::Robbed);
        reportOffence(Offence::Stole);
        out.line += " SEEN.";
    }
    return out;
}

// ---------------------------------------------------------------------------
// S9: the hand in the coat, and the wire that opens what it cannot reach
// ---------------------------------------------------------------------------

Tavern::StealResult Tavern::liftFrom() {
    StealResult out;
    if (!playerKnown_) {
        out.result = ServiceResult::TooFar;
        out.line = "NOBODY WITHIN REACH.";
        return out;
    }
    const Actor* mark = nearestTo(playerX_, playerY_, kLiftReachQ8);
    if (mark == nullptr) {
        out.result = ServiceResult::TooFar;
        out.line = "NOBODY WITHIN REACH.";
        return out;
    }
    if (mark->coin() <= 0) {
        out.result = ServiceResult::OutOfStock;
        out.line = upperCase(mark->name()) + " HAS NOTHING ON THEM.";
        return out;
    }

    // TWO SKILLS AND ONE NUMBER. See the note on kLiftNoticePerPoint for why
    // stealth moves the mark's guard rather than deciding the lift outright.
    //
    // Deterministic, and no draw: a roll here would be a draw the twin-run gate
    // has to account for, which is the same reason the dialogue layer's own
    // PickPocket topic has never rolled one either.
    const Notice notice = noticeBy(*mark);
    const std::int32_t craft = dialogue_.skills().level(kThieverySkill);
    // Their STREETWISE, out of the roster, through the same accessor the
    // dialogue layer's own PickPocket topic reads it with. One number, one
    // source, and no second table to let drift.
    const std::int32_t wits = speakerFor(*mark).awareness;
    const std::int32_t swing = std::clamp((notice.read - notice.cover) / kLiftNoticePerPoint,
                                          -kLiftStealthSwing, kLiftStealthSwing);
    const std::int32_t guard = std::max(0, wits + swing);
    const bool caught = craft < guard;

    // THE APPROACH IS CHARGED WHETHER OR NOT THE HAND WAS. You learn to move
    // quietly by moving quietly at somebody, and being caught teaches more than
    // most things do.
    dialogue_.skills().use(kRoofSkill);

    if (caught) {
        out.result = ServiceResult::Refused;
        out.seen = true;
        out.line = upperCase(mark->name()) +
                   (notice.seen ? " WAS WATCHING YOUR HANDS." : " FEELS THE HAND AND TURNS.");
        dialogue_.ledger().witness(mark->id(), Deed::Robbed);
        noteCrimeUnderPersona(Crime::Lift, true, kPlayerActorId);
        spreadWitness(mark->id(), Deed::Robbed);
        reportOffence(Offence::Stole);
        return out;
    }

    const std::int32_t markId = mark->id();
    const std::int32_t purse = mark->coin();
    const std::int32_t lifted = std::min(purse, 1 + craft / 8 + purse / 4);
    if (Actor* lighter = mutableActorById(markId); lighter != nullptr) {
        lighter->setCoin(purse - lifted);
    }
    playerCoin_ = wrap_add(playerCoin_, lifted);
    dialogue_.setPlayerCoin(playerCoin_);
    // A purse carries something that is not coin, and that something is what a
    // fence is for.
    dialogue_.crimes().takeLoot(kLiftPieces);
    out.result = ServiceResult::Served;
    out.coin = lifted;
    out.loot = kLiftPieces;
    // WHO ELSE SAW IT. The mark did not; that is what "not caught" means. The
    // rest of the room is a separate question and it is the room's own rule
    // that answers it.
    out.seen = witnessCount(markId) > 0;
    noteCrimeUnderPersona(Crime::Lift, out.seen, markId);
    if (out.seen) {
        spreadWitness(markId, Deed::Robbed);
        reportOffence(Offence::Stole);
    }
    out.line = "LIFTED " + std::to_string(lifted) + "C OFF " + upperCase(mark->name()) +
               (out.seen ? ", AND SEEN." : ".");
    return out;
}

Tavern::StealResult Tavern::buyPicks() {
    StealResult out;
    if (!playerKnown_) {
        out.result = ServiceResult::TooFar;
        out.line = "NOBODY HERE SELLS WIRE.";
        return out;
    }
    const Actor* contact = nullptr;
    for (const Actor& actor : actors_) {
        if (actor.role() != ActorRole::SkyrunnerContact || !actor.present()) {
            continue;
        }
        if (actor.distanceTo(playerX_, playerY_) <= kReachQ8) {
            contact = &actor;
            break;
        }
    }
    if (contact == nullptr) {
        out.result = ServiceResult::TooFar;
        out.line = "NOBODY HERE SELLS WIRE.";
        return out;
    }
    const std::int32_t roofs = dialogue_.factions().indexOf("skyrunners");
    if (!dialogue_.standings().isMember(roofs)) {
        // Nobody sells a stranger picks, for the same reason nobody hands one a
        // bale. The roofs' first rung is what a lock is actually gated behind.
        out.result = ServiceResult::Refused;
        out.line = "HE SELLS WIRE TO HIS OWN.";
        return out;
    }
    const std::int32_t price = kPickPrice * kPicksPerSet;
    if (playerCoin_ < price) {
        out.result = ServiceResult::NoCoin;
        out.line = "NOT FOR WHAT YOU ARE CARRYING.";
        return out;
    }
    playerCoin_ = wrap_add(playerCoin_, -price);
    dialogue_.setPlayerCoin(playerCoin_);
    // TASK #81: MORE WIRE FOR THE SAME COIN, off THE WIRE. The price above is
    // what kPicksPerSet is worth and does not move; a rung on the ward's
    // opinion of your hands is a few extra picks in the set the same coin
    // buys, exactly as legendOf's own comment on picksPerSetBonus promises.
    const std::int32_t given = kPicksPerSet + earnedLegend().picksPerSetBonus();
    picks_ += given;
    out.result = ServiceResult::Served;
    out.coin = -price;
    out.line = std::to_string(given) + " PICKS FOR " + std::to_string(price) + "C. " +
               std::to_string(picks_) + " IN THE ROLL.";
    return out;
}

// ---------------------------------------------------------------------------
// S6: the Watch, and the one thing S5's warrant could not do
// ---------------------------------------------------------------------------

bool Tavern::canSeePlayer(const Actor& actor) const noexcept {
    // S9. THE WATCHMAN IS SUBJECT TO THE SAME RULE AS EVERYBODY ELSE, and this
    // is the most consequential place it applies: watchStance()'s own header
    // note calls the Closing beat "THE WINDOW: out of the door, out of his
    // sight, and it is over". Until now the only way through that window was
    // distance. It is now also DARK and QUIET and DOWN ON YOUR HAUNCHES, which
    // is what a window is supposed to be.
    //
    // kWatchSightTiles and kWitnessRangeTiles are both 8 and a static_assert
    // below holds them together, so routing the Watch through the room's own
    // notice rule changes the RANGE not at all -- only what happens inside it.
    static_assert(kWatchSightTiles == kWitnessRangeTiles,
                  "the Watch and the room must agree how far a person can be seen, or "
                  "canSeePlayer and witnessCount are two rules pretending to be one");
    return noticeBy(actor).seen;
}

Actor* Tavern::watchmanWatchingPlayer() noexcept {
    const std::int32_t garrison = dialogue_.factions().indexOf("watch");
    if (garrison < 0) {
        return nullptr;
    }
    Actor* best = nullptr;
    std::int32_t bestDistance = 0;
    for (Actor& actor : actors_) {
        // WHO IS A WATCHMAN IS DERIVED, not tabulated: the room knows an
        // actor's job family and the owner's own factions.json says which
        // faction claims that family's jobs. Nobody wrote a second table.
        if (factionOf(actor) != garrison || !canSeePlayer(actor)) {
            continue;
        }
        const std::int32_t distance = actor.distanceTo(playerX_, playerY_);
        if (best == nullptr || distance < bestDistance) {
            best = &actor;
            bestDistance = distance;
        }
    }
    return best;
}

void Tavern::tickWatch() {
    CrimeLedger& crimes = dialogue_.crimes();
    // SENTENCES LANE: the Watch has nobody to take. The rope closed the last
    // file the ward had on this man.
    if (crimes.executed()) {
        return;
    }
    // DEFERENCE IS CANON AND ABSOLUTE (VETO / COMBAT-ACTION-SPEC.md section
    // 4.4): the Watch never goes hostile to a PRESENTED WIELDER. No arrest, no
    // closing on cause; a stance already closing is dropped and the officer
    // stands down. Not reachable in current play -- nothing sets this flag yet
    // (the player has no way to present as Wielder) -- so it lands as a sim
    // rule with a test, honestly, against the day the Persona seam sets it.
    if (playerPresentsAsWielder_) {
        if (watchStance_ == WatchStance::Closing) {
            if (Actor* officer = watchmanId_ < 0 ? nullptr : mutableActorById(watchmanId_);
                officer != nullptr && officer->activity() == Activity::Warning) {
                officer->setActivity(Activity::Watching);
            }
            watchStance_ = WatchStance::Idle;
            watchmanId_ = -1;
            watchCause_ = WatchCause::None;
        }
        return;
    }
    // S6 SHIPPED THE OPPOSITE OF THIS AND IT WAS AN EXPLOIT. The condemned
    // branch used to return here -- stance idle, no watchman, no notice, no
    // arrest -- which made the ward's HARSHEST sentence its SAFEST state: two
    // Skyrunner arrests bought the rest of the game at zero risk, and the only
    // residual cost (kMaimedTakePercent) had already been paid at the first.
    //
    // A condemned man is not invisible. He is the one face in the ward every
    // watchman already has. There is no early return any more; what
    // condemnation changes is kCondemnedRecognisePermille, below, and it
    // changes it in the direction the fiction says.

    if (watchStance_ == WatchStance::Closing) {
        Actor* officer = watchmanId_ < 0 ? nullptr : mutableActorById(watchmanId_);
        if (officer == nullptr || !officer->present() ||
            officer->activity() == Activity::Downed || !canSeePlayer(*officer)) {
            // OUT OF HIS SIGHT IS OUT OF IT. This is the whole counterplay and
            // the reason the roofs are worth having: a man who gets through the
            // door with a bale on his shoulder has got away with it, and the
            // ward's own eight tiles of sight are what decide that.
            watchStance_ = WatchStance::Idle;
            watchmanId_ = -1;
            watchCause_ = WatchCause::None;
            if (officer != nullptr && officer->activity() == Activity::Warning) {
                officer->setActivity(Activity::Watching);
            }
            return;
        }
        if (tick_ - noticedAtTick_ > kWatchClosingSeconds) {
            // He gave it up. Twelve seconds of a man walking away is twelve
            // seconds of an off-duty watchman deciding his drink is getting
            // warm -- and it is the counterplay stated as a number rather than
            // implied by a sight test.
            watchStance_ = WatchStance::Idle;
            watchmanId_ = -1;
            watchCause_ = WatchCause::None;
            officer->setActivity(Activity::Watching);
            return;
        }
        // WATCH & RHYTHM BUILD: HE IS IN IT NOW. A player blow on the closing
        // watchman put him on the brawl list with Intent::Kill (joinBrawl);
        // stepBrawl has his blows and he is not arresting anybody while he is
        // being swung at. The chase does not time out on a man fighting you;
        // it ends the way every fight ends -- somebody down, or the door --
        // and the stance then resets by the two rules above.
        if (std::find(brawlers_.begin(), brawlers_.end(), officer->id()) != brawlers_.end()) {
            noticedAtTick_ = tick_;
            return;
        }
        officer->setActivity(Activity::Warning);
        officer->faceToward(playerX_, playerY_);
        if (officer->distanceTo(playerX_, playerY_) > kMeleeReach) {
            officer->setDestination(q8_tile(playerX_), q8_tile(playerY_), playerBand_);
            return;
        }
        applyArrest(*officer);
        return;
    }

    // WATCH & RHYTHM BUILD -- VIOLENCE FIRST, every second, no glance gate
    // and no notice die. A sack is a thing you have to look at twice; a man
    // with a blade out in a taproom is not. The cause is violenceInView()
    // (a live lethal fight, steel up, hands up over a corpse -- never a
    // brawl-class fist fight, which is the house's law) SEEN by a watchman
    // under the same three-clause notice rule every crime reads
    // (watchmanWatchingPlayer -> canSeePlayer). What follows is exactly the
    // contraband path: Closing, the halt bark, arrest at reach through
    // applyArrest. The deference gate above is untouched and absolute.
    if (violenceInView() && !presentedWatchKin()) {
        if (Actor* officer = watchmanWatchingPlayer(); officer != nullptr) {
            watchStance_ = WatchStance::Closing;
            watchmanId_ = officer->id();
            watchCause_ = WatchCause::Violence;
            noticedAtTick_ = tick_;
            // THE HALT. watch.halt is the owner-canon row (the Barks lane
            // authors it); until it is on the sheet the chain falls through
            // to watch.demand, exactly as every bark chain in this file does.
            lastDemand_ = officer->name() + ": " +
                          std::string(dialogue_.barks().line(
                              dialogue_.barks().resolve(
                                  {std::string("watch.halt"), std::string("watch.demand")}),
                              static_cast<std::int32_t>(tick_ / kWatchLookSeconds)));
            officer->setActivity(Activity::Warning);
            return;
        }
    }

    // Idle. He glances up every few seconds; he is off shift with a drink in
    // his hand, not frisking the room.
    if (tick_ % kWatchLookSeconds != 0) {
        return;
    }
    Actor* officer = watchmanWatchingPlayer();
    if (officer == nullptr) {
        return;
    }
    const Stash& sack = crimes.stash();
    const Guise guise = presentedGuise();
    const bool frisked = presentedFrisked();
    const std::int32_t permille =
        frisked ? noticePermille(sack.illicitWeight(), dialogue_.skills().level(kHaggleSkill),
                                 rosterSkillOf(*officer))
                : 0;
    const bool noticed =
        frisked && passes(rng_.draw(static_cast<std::uint64_t>(officer->id()) ^ 0x5741U,
                                    static_cast<std::int32_t>(tick_ % 4096)),
                          permille);
    // A WARRANT IS NOT A BEACON. He has to connect the face to the paper, and
    // that is its own roll -- see kRecognisePermille on why paper alone being
    // instant cause would make "wanted" mean "the game is over".
    //
    // PHASE 15 (Lane R): when wearing another face through the Ring of Illusion,
    // the Watch checks the PRESENTED face's warrant, not the MC's true sheet.
    //
    // A CONDEMNED FACE IS. There is no paper to connect any more: the ward
    // passed sentence on this man in public and every watchman in it was told
    // who he was. He is recognised at kCondemnedRecognisePermille whether or
    // not a warrant is out, which is what makes the rope a punishment rather
    // than the amnesty S6 shipped.
    const std::int32_t recognisePermille =
        guise != Guise::None
            ? (persona_.wanted(guise) ? kRecognisePermille : 0)
            : (crimes.condemned() ? kCondemnedRecognisePermille
                                  : (crimes.warrant() ? kRecognisePermille : 0));
    const bool recognised =
        recognisePermille > 0 &&
        passes(rng_.draw(static_cast<std::uint64_t>(officer->id()) ^ 0x57415252U,
                         static_cast<std::int32_t>(tick_ % 4096)),
               recognisePermille);
    const WatchCause cause = watchCause(recognised, noticed, frisked ? sack.illicitUnits() : 0);
    if (cause == WatchCause::None) {
        return;
    }
    watchStance_ = WatchStance::Closing;
    watchmanId_ = officer->id();
    watchCause_ = cause;
    noticedAtTick_ = tick_;
    lastDemand_ = officer->name() + ": " +
                  std::string(dialogue_.barks().line(
                      dialogue_.barks().resolve({std::string("watch.demand")}),
                      static_cast<std::int32_t>(tick_ / kWatchLookSeconds)));
    officer->setActivity(Activity::Warning);
}

void Tavern::applyArrest(Actor& officer) {
    // STREET SENSES leg (c): the body of the arrest is arrestPlayer, shared
    // with the street Watch -- one seam, two officers. What is the room's
    // alone is the officer's own activity.
    arrestPlayer(officer.name(), watchCause_);
    officer.setActivity(Activity::Watching);
}

void Tavern::arrestByStreetWatch(std::string_view officerName) {
    // A watchman on the beats reached the player with a blow or a killing
    // behind it (WardPopulation's Close, landed by the client). The same
    // charge, the same seizure, the same hearing -- cause VIOLENCE, since the
    // street's Watch only ever closes on what it saw.
    if (dialogue_.crimes().executed() || dialogue_.crimes().hearingPending()) {
        return;
    }
    arrestPlayer(officerName, WatchCause::Violence);
}

void Tavern::noteStreetOffence() {
    // D5: an unsheathed blade with no blow, past the grace, is an Offence --
    // heat the Watch heard, no paper by itself (ten is a sixth of a warrant).
    // PHASE 15 (Lane R): routed through the presented guise when wearing the ring.
    const Seer streetSeer =
        wardPeople_ != nullptr
            ? wardPeople_->seerInSight(q8_tile(playerX_), q8_tile(playerY_), playerBand_,
                                       kWatchSightTiles)
            : Seer::Stranger;
    (void)noteStreetAct(GuiseAct::Steel, kSheatheOffenceHeat, true, streetSeer);
}

void Tavern::arrestPlayer(std::string_view officerName, WatchCause cause) {
    CrimeLedger& crimes = dialogue_.crimes();
    // PHASE 15 (Lane R): the bench pierces any illusion. Whatever heat the
    // Watch had on the face transfers onto the true man and the face drops.
    if (const Guise guise = presentedGuise(); guise != Guise::None) {
        const std::int32_t carried = persona_.clearHeat(guise);
        if (carried > 0) {
            crimes.addHeat(carried);
        }
        recordGuiseBreak(GuiseBreak::Bench);
    }
    const Stash before = crimes.stash();
    const std::int32_t roofs = dialogue_.factions().indexOf("skyrunners");
    const bool skyrunner = dialogue_.standings().isMember(roofs);

    // JUSTICE BUILD. THE CHARGE SHEET FIRST, draw-free, off the ledger: what
    // the paper asks for (the shipped ladder, the murder override with it),
    // the worst line since the bench last heard you, and the three plea
    // inputs the priest reads -- the tongue, what you gave at the Mission's
    // door, and what the ward thinks of you -- captured now, because nothing
    // between the arrest and the plea changes the charge.
    const std::int32_t temple = dialogue_.factions().indexOf("temple");
    const ChargeSheet sheet =
        crimes.charge(skyrunner, dialogue_.skills().level(kHaggleSkill),
                      temple >= 0 ? dialogue_.standings().standing(temple) : 0,
                      dialogue_.ledger().reputation());
    // THE ONE DRAW, spent here at the same stream position it always was.
    // The nights read its low residue (heldHours); a denial at the bench
    // reads a declared band above them (justice.hpp). No new draw, no new
    // stream, whichever way the arrest resolves.
    const std::uint64_t draw = drawForPlayerAction();

    lastArrest_ = ArrestReport{};
    lastArrest_.happened = true;
    lastArrest_.sentence = sheet.tier;
    lastArrest_.cause = cause;
    lastArrest_.officer = std::string(officerName);

    const char* table = "watch.fined";
    if (sheet.tier == Sentence::Fined) {
        // NO PAPER, SO NO CELL FOR YOU. Cull's search at the door is the
        // pre-court fast path exactly as shipped: the jars to the impound, a
        // charge for his evening, the heat untouched, and out.
        const CrimeLedger::ArrestOutcome outcome = crimes.arrest(skyrunner, playerCoin_, draw);
        playerCoin_ = std::max(0, playerCoin_ - outcome.fine);
        dialogue_.setPlayerCoin(playerCoin_);
        lastArrest_.unitsSeized = outcome.unitsSeized;
        lastArrest_.fine = outcome.fine;
        lastArrest_.heldHours = outcome.heldHours;
    } else {
        // WITH PAPER: the impound, and then the Mission. The sack is emptied
        // here because seized cargo is Cull's job whatever the bench says; the
        // fine, the nights and the record are the court's now, so none of
        // them is written yet and the clock does not jump. The hearing opens
        // on the ledger with the sheet, the seizure, the draw and the man who
        // laid the paper; the plea is a stepped input and the sentence waits
        // on it.
        lastArrest_.unitsSeized = crimes.seizeAtArrest();
        crimes.openHearing(sheet, lastArrest_.unitsSeized, draw, officerName);
        switch (sheet.tier) {
            case Sentence::Held:
                table = "watch.held";
                break;
            case Sentence::Maimed:
                table = "watch.maimed";
                break;
            case Sentence::Condemned:
                table = "watch.condemned";
                break;
            default:
                break;
        }
    }
    // A job whose goods are in the impound is a job you have lost. THIS is what
    // makes an arrest cost more than a night: the coin was never the point.
    lastArrest_.contractsLost = dialogue_.contracts().seizeFor(before);
    // The officer's own line: the door's for a search, the walk to the bench
    // for paper (the shipped watch.held/maimed/condemned rows already read as
    // exactly that).
    lastArrest_.line = std::string(officerName) + ": " +
                       std::string(dialogue_.barks().line(
                           dialogue_.barks().resolve({std::string(table)}),
                           crimes.arrests() + lastArrest_.unitsSeized));

    // Whatever the house was minding is somebody else's problem now.
    standing_ = Standing::Welcome;
    brawlers_.clear();
    // STANCE (lower rule 3): taken by the Watch, the hands come down.
    lowerPlayerHands();
    respondingBouncerId_ = -1;
    watchStance_ = WatchStance::Idle;
    watchmanId_ = -1;
    watchCause_ = WatchCause::None;
    // And the body is somebody else's to move: to the Tarwalk after a search,
    // to the Mission's door with a hearing open. The room does not own it, so
    // it asks -- see takeArrestRelease.
    arrestRelease_ = true;
}

bool Tavern::hearingPending() const noexcept {
    return dialogue_.crimes().hearingPending();
}

const HearingState& Tavern::hearing() const noexcept {
    return dialogue_.crimes().hearing();
}

Arraignment Tavern::plead(Plea plea) {
    CrimeLedger& crimes = dialogue_.crimes();
    if (!crimes.hearing().awaitingPlea()) {
        return Arraignment{};
    }
    const Arraignment answer = crimes.plead(plea);
    if (answer.heard && answer.plea != Plea::NoPlea) {
        // A plea is a haggle with your neck on the table. Daggerfall's
        // Streetwise trains on the plea, win or lose; so does the ward's.
        (void)dialogue_.skills().use(kHaggleSkill);
    }
    return answer;
}

bool Tavern::executed() const noexcept {
    return dialogue_.crimes().executed();
}

const Tavern::SentenceReport& Tavern::serveSentence() {
    CrimeLedger& crimes = dialogue_.crimes();
    lastServed_ = SentenceReport{};
    if (!crimes.hearing().judged() || crimes.executed()) {
        // Nothing judged, or a man already hanged: refused, and the report
        // says so (`served` false).
        return lastServed_;
    }
    const HearingState& hearing = crimes.hearing();
    lastServed_.terms = sentenceTerms(hearing, playerCoin_);
    lastServed_.coinBefore = playerCoin_;
    const SentenceTerms& terms = lastServed_.terms;
    if (!terms.served) {
        return lastServed_;
    }
    lastServed_.served = true;

    if (terms.rope) {
        // THE ROPE. THE ONE TRUE GAME OVER, and none of it is a defeat: no
        // blow landed, no rise, no quay, no clock, no coin. The end is written
        // from what is already on the record -- the place the ward hangs a
        // man, the corpse the sheet was for or the ladder's own rope, and the
        // clock face at the drop -- and then the bit is set. The drop itself
        // is silent and the plate is presentation's; the room refuses the
        // world from here on (see the executed() gates).
        runEnd_ = RunEnd{};
        runEnd_.ended = true;
        runEnd_.place = std::string(kRopePlace);
        runEnd_.blood = hearing.sheet.blood;
        runEnd_.day = dayNumber();
        runEnd_.secondOfDay = timeOfDay_;
        if (hearing.sheet.blood) {
            // The corpse is on the roster and the social ledger remembers who
            // it was -- slainName(), the one rule the hearing page's reading
            // of the charge shares with this plate.
            runEnd_.reason = slainName();
        }
        if (runEnd_.reason.empty()) {
            runEnd_.reason = std::string(kRopeForSecondRung);
        }
        lowerPlayerHands();
        crimes.sentence(Judgment::TheRope, 0);
        lastServed_.coinAfter = playerCoin_;
        lastServed_.dayReleased = dayNumber();
        lastServed_.timeReleased = timeOfDay_;
        return lastServed_;
    }

    // COIN. The fine out of the purse, never more than was in it; the
    // shortfall is already days in the terms.
    playerCoin_ = std::max(0, playerCoin_ - terms.finePaid);
    dialogue_.setPlayerCoin(playerCoin_);
    // THE CLOCK. The shipped jump a sentence has always been -- whole days
    // and the remainder -- with everything skipTo does on it: the heat cools
    // through every second, the cellar restocks, the room re-seats, the
    // holds run out. What the days do to the board, the roll and the
    // calendar follows from dayNumber() moving: the next tick's refresh
    // expires every taken job past its night, and whoever owns the ward's
    // calendar runs it forward exactly as after a night in a rented bed.
    if (terms.hours > 0) {
        skipHours(terms.hours);
    }
    // STANDING. A conviction is a justice event: the roofs warm to whoever
    // the Watch corrects, and the mirror the ladders declare halves it onto
    // the Watch. The Flame remembers a lie, blesses the yard's work and
    // remembers its mercy. The social ledger is untouched: sleeping a
    // sentence off does not make anybody forget you robbed them.
    const std::int32_t roofs = dialogue_.factions().indexOf("skyrunners");
    const std::int32_t temple = dialogue_.factions().indexOf("temple");
    if (terms.roofsDelta != 0 && roofs >= 0) {
        dialogue_.standings().addStanding(roofs, terms.roofsDelta);
    }
    if (terms.templeDelta != 0 && temple >= 0) {
        dialogue_.standings().addStanding(temple, terms.templeDelta);
    }
    // THE BODY. Hit points to max on any judgment that cost a day or more --
    // the days did it, reviveAfterDefeat's own shape. A fine heals nothing.
    if (terms.mends) {
        playerHp_ = playerHpMax_;
        playerFloored_ = false;
    }
    // THE RECORD, AFTER THE SKIP: the prior, the hand, the blood served or
    // the face remembered, and the heat the ward keeps -- kHeatAfterSentence,
    // live now because nothing cools it afterwards.
    crimes.sentence(terms.judgment, terms.days);
    lastServed_.coinAfter = playerCoin_;
    lastServed_.dayReleased = dayNumber();
    lastServed_.timeReleased = timeOfDay_;
    // Turned loose. The body is somebody else's to move -- the Mission's door
    // or the Tarwalk, by terms.releaseHere -- through the same release the
    // arrest fired.
    arrestRelease_ = true;
    return lastServed_;
}

std::string Tavern::slainName() const {
    // The corpse is on the roster (Activity::Dead, never removed) and the
    // social ledger remembers who it was: the last man in roster order the
    // player put down. BOTH clauses -- a witness to the killing carries
    // Deed::Slew on his memory too (spreadWitness), and he is alive. Roster
    // order is id order, deterministic and never reordered.
    std::string name;
    for (const Actor& actor : actors_) {
        if (actor.activity() != Activity::Dead) {
            continue;
        }
        const Memory* memory = dialogue_.ledger().memoryOf(actor.id());
        if (memory != nullptr && memory->lastDeed == Deed::Slew) {
            name = actor.name();
        }
    }
    if (!name.empty()) {
        return name;
    }
    // STREET SENSES leg (b): OR A CORPSE ON THE STREET. A street killing lands
    // Deed::Slew on the ledger under kWardSpeakerIdBase + wardId
    // (playerAttackUpStreet) and the corpse lies on the ward's roll, not this
    // room's -- so the last such memory in id order names him, through the
    // district's own baked identities (attachPeople). Same rule, same order,
    // the other roster; the reading and the plate still cannot name two men.
    if (wardPeople_ != nullptr) {
        for (const Memory& memory : dialogue_.ledger().memories()) {
            if (memory.actorId >= kWardSpeakerIdBase && memory.lastDeed == Deed::Slew) {
                const WardActor* body = wardPeople_->byId(memory.actorId - kWardSpeakerIdBase);
                if (body != nullptr && body->slain) {
                    name = wardPeople_->identity(body->id).name;
                }
            }
        }
    }
    return name;
}

bool Tavern::slainOnStreet() const noexcept {
    // The corpse the blood is for is a WARD body, not one of the room's: no
    // roster corpse carries Deed::Slew, and a ward memory does.
    for (const Actor& actor : actors_) {
        if (actor.activity() != Activity::Dead) {
            continue;
        }
        const Memory* memory = dialogue_.ledger().memoryOf(actor.id());
        if (memory != nullptr && memory->lastDeed == Deed::Slew) {
            return false;
        }
    }
    for (const Memory& memory : dialogue_.ledger().memories()) {
        if (memory.actorId >= kWardSpeakerIdBase && memory.lastDeed == Deed::Slew) {
            return true;
        }
    }
    return false;
}

const Actor* Tavern::respondingWatchman() const noexcept {
    return watchmanId_ < 0 ? nullptr : actorById(watchmanId_);
}

bool Tavern::takeArrestRelease() noexcept {
    const bool pending = arrestRelease_;
    arrestRelease_ = false;
    return pending;
}

// ---------------------------------------------------------------------------
// S6: the vermin, and the knife
// ---------------------------------------------------------------------------

void Tavern::tickVermin() {
    for (Actor& actor : actors_) {
        if (actor.role() != ActorRole::Vermin || !actor.present() ||
            isFloored(actor.activity())) {
            continue;
        }
        if (!actor.atDestination()) {
            continue;
        }
        // A rat does not hold a post; it works along a skirting. One tile at a
        // time, inside the walls, on the room's own draw -- which is why two
        // runs of one seed put every rat in the same corner.
        const std::uint64_t roll = rng_.draw(static_cast<std::uint64_t>(actor.id()), 0);
        const std::int32_t dx = static_cast<std::int32_t>(roll % 3U) - 1;
        const std::int32_t dy = static_cast<std::int32_t>((roll / 3U) % 3U) - 1;
        const std::int32_t toX = actor.tileX() + dx;
        const std::int32_t toY = actor.tileY() + dy;
        if (!gull::insideFootprint(toX, toY) || tiles_ == nullptr ||
            !tiles_->standable(toX, toY, gull::kGroundBand)) {
            continue;
        }
        actor.setDestination(toX, toY, gull::kGroundBand);
        actor.setActivity(Activity::Walking);
    }
}

const Actor* Tavern::nearestVerminTo(std::int32_t xQ8, std::int32_t yQ8,
                                     std::int32_t reachQ8) const noexcept {
    const Actor* best = nullptr;
    std::int32_t bestDistance = reachQ8 + 1;
    for (const Actor& actor : actors_) {
        if (actor.role() != ActorRole::Vermin || !actor.present() ||
            isFloored(actor.activity())) {
            continue;
        }
        const std::int32_t distance = actor.distanceTo(xQ8, yQ8);
        if (distance < bestDistance) {
            bestDistance = distance;
            best = &actor;
        }
    }
    return best;
}

Actor* Tavern::downedVerminInReach() noexcept {
    if (!playerKnown_) {
        return nullptr;
    }
    Actor* best = nullptr;
    std::int32_t bestDistance = kReachQ8 + 1;
    for (Actor& actor : actors_) {
        if (actor.role() != ActorRole::Vermin || actor.activity() != Activity::Downed ||
            actor.band() != playerBand_) {
            continue;
        }
        const std::int32_t distance = actor.distanceTo(playerX_, playerY_);
        if (distance < bestDistance) {
            bestDistance = distance;
            best = &actor;
        }
    }
    return best;
}

Tavern::StealResult Tavern::takeScalp() {
    StealResult out;
    Actor* quarry = downedVerminInReach();
    if (quarry == nullptr) {
        out.result = ServiceResult::TooFar;
        out.line = "NOTHING HERE TO SKIN.";
        return out;
    }
    const std::int32_t bit = 1 << (quarry->id() - verminFirstId());
    if ((scalpedVermin_ & bit) != 0) {
        out.result = ServiceResult::OutOfStock;
        out.line = "ALREADY TAKEN.";
        return out;
    }
    Stash& sack = dialogue_.crimes().stash();
    if (sack.add(Contraband::Scalp, 1) <= 0) {
        out.result = ServiceResult::OutOfStock;
        out.line = "YOU CANNOT CARRY ANOTHER THING.";
        return out;
    }
    scalpedVermin_ |= bit;
    quarry->setActivity(Activity::Away);
    // A knife beside a carcass is FIELDCRAFT, which is the same skill the Java
    // build's own cull verb charges for the same act.
    dialogue_.skills().use(contrabandSkill(Contraband::Scalp), 1);
    out.result = ServiceResult::Served;
    out.loot = 1;
    // NOT A CRIME, and stated rather than implied: the ward pays for these.
    // Nothing goes through noteCrime, no heat is raised and no witness matters.
    out.line = "ONE SCALP. THE WARD PAYS FOR THESE.";
    return out;
}

Tavern::LandingResult Tavern::settleLanding(const RoofResult& move, std::int32_t fellBands,
                                            std::int32_t landedBand, std::int32_t landedX,
                                            std::int32_t landedY) {
    LandingResult out;
    // Every climb, leap and fall is a use of the craft it takes.
    dialogue_.skills().use(kRoofSkill, move.tiles > 1 ? 2 : 1);

    // WHAT THE FALL WAS, IN METRES, BEFORE ANYTHING IS CHARGED FOR IT.
    //
    // #77 REPLACED A STAIRCASE WITH GRAVITY. What was here was
    // `(fellBands - safeBands) * 24`: a flat slab of hit points per storey past
    // a threshold, so a fall was worth nothing at all right up to a line and
    // then worth a fixed lump. It had no height in it anywhere -- change the
    // storey height and the number would not move, which is exactly what
    // happened when the storey tripled and the only fix was to double the
    // literal.
    //
    // The model now is the one the body experiences. You are hurt by the speed
    // you arrive at, v = sqrt(2gh), and by the square of how much of it your legs
    // cannot absorb. Every input is a length in millimetres and the only chosen
    // number in the whole chain is one divisor. See sim/human_scale.hpp.
    out.fellMm = fellBands * kMillimetresPerBand;

    // WHAT SOFTENS IT. Two things, and they are additive because they are both
    // simply "how far you can fall before it starts costing".
    //
    //   the roofs' teaching -- a journeyman skyrunner and a guild that has shown
    //   you where to put your feet are worth kTaughtLandingMm each, and
    //   safeDropBands is still the one place that rule lives.
    //
    //   what is underneath -- water or deep mud. Real, and the reason people
    //   survive going off quays.
    const std::int32_t roofs = dialogue_.factions().indexOf("skyrunners");
    const std::int32_t safeBands = safeDropBands(dialogue_.skills().level(kRoofSkill),
                                                 dialogue_.standings().unlocked(roofs, "roof"));
    std::int32_t cushionMm = kFreeFallMm + (safeBands - kSafeDropBands) * kTaughtLandingMm;
    if (tiles_ != nullptr && landedX != INT32_MIN && landedY != INT32_MIN &&
        tiles_->fluidDepth(landedX, landedY, landedBand) > 0) {
        out.softLanding = true;
        cushionMm += kSoftLandingMm;
    }

    if (out.fellMm > 0) {
        // VERIFICATION GAP (S5, still open in S6 and in #77): fall damage lands
        // on the TAVERN'S copy of the player's hit points, because that is the
        // only place hit points exist in this build -- so a body that falls off
        // a roof three streets away is hurt by the Gilded Gull's bookkeeping. It
        // is the right number in the wrong owner, and it moves when the player
        // has a body of their own rather than a room that keeps score for them.
        //
        // It still floors at the brawl floor like everything else in this build:
        // nothing kills the player yet. What changed is that the NUMBER is now
        // honest about what happened -- a three-storey fall bills 109 of a
        // hundred hit points -- so the day the player can die, the roofs will
        // kill them without this line being retuned.
        out.hurt = fallInjury(out.fellMm, cushionMm);
        if (out.hurt > 0) {
            injurePlayer(out.hurt);
        }
    }

    // A ROOF-RUN IS AN ARRIVAL, not a step. Counted the first time the body
    // gets higher than it has ever been, so a player pacing about on the lead
    // does not farm the guild's regard by walking in circles.
    if (landedBand > highestBand_) {
        highestBand_ = landedBand;
        if (landedBand >= gull::kRoofBand) {
            // Nobody looks up: a roof-run is witnessed by nobody in this build,
            // which is the whole social point of the roofs and is stated here
            // rather than implied.
            dialogue_.noteCrime(Crime::RoofRun, false);
            out.roofRun = true;
        }
    }
    // The two body verbs the questline counts by name. They are not crimes and
    // do not raise heat, so they go to the tally directly.
    if (move.ok()) {
        out.counted = move.tiles > 1 ? "leaps" : "climbs";
        dialogue_.noteTally(out.counted);
    }
    return out;
}

Tavern::StealResult Tavern::handleBale() {
    StealResult out;
    CrimeLedger& crimes = dialogue_.crimes();
    if (crimes.carryingBale()) {
        crimes.dropBale();
        // CLAMPED, and it has to be. The snug restocks to kBalesPerNight when
        // the doors open, and a player who was holding a bale across that
        // moment would otherwise put down a fourth one and index off the end
        // of the stack the next time they picked it up.
        balesInSnug_ = std::min(kBalesPerNight, balesInSnug_ + 1);
        out.result = ServiceResult::Served;
        out.line = "PUT IT DOWN.";
        return out;
    }
    if (!playerKnown_ || playerBand_ != gull::kGroundBand) {
        out.result = ServiceResult::TooFar;
        out.line = "NOTHING HERE TO CARRY.";
        return out;
    }
    const std::int32_t dx = q8_tile_centre(gull::kBaleX) - playerX_;
    const std::int32_t dy = q8_tile_centre(gull::kBaleY) - playerY_;
    if ((dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) > kReachQ8) {
        out.result = ServiceResult::TooFar;
        out.line = "NOTHING HERE TO CARRY.";
        return out;
    }
    const std::int32_t roofs = dialogue_.factions().indexOf("skyrunners");
    if (!dialogue_.standings().isMember(roofs)) {
        // Nobody hands a stranger a bale.
        out.result = ServiceResult::Refused;
        out.line = "IT IS NOT YOURS TO PICK UP.";
        return out;
    }
    if (balesInSnug_ <= 0) {
        out.result = ServiceResult::OutOfStock;
        out.line = "THE SNUG IS EMPTY TONIGHT.";
        return out;
    }
    --balesInSnug_;
    // S6 CLOSES THE S5 GAP. A bale had no weight, no contents and no owner --
    // it was a flag with a name. It has a KIND and a COUNT now, both decided by
    // the boat that landed it, and what comes out of it at the threshold is
    // what a contract can want and a watchman can find.
    //
    // S7: PER BALE, not per night. The snug empties from the top of the stack,
    // so three bales can be three different goods and a player with two jobs
    // on the board can fill both from one night's hull.
    const Contraband good = baleGoods_[static_cast<std::size_t>(balesInSnug_)];
    crimes.takeBale(good, kBaleUnits);
    out.result = ServiceResult::Served;
    out.loot = kBaleUnits;
    // "N IN IT", not "N OF IT": contrabandLabel is plural for three of the five
    // goods -- SCALPS, PIECES -- and "A BALE OF SCALPS - 3 OF IT" does not
    // agree with any of them.
    out.line = "A BALE OF " + std::string(contrabandLabel(good)) + " - " +
               std::to_string(kBaleUnits) + " IN IT.";
    return out;
}

Reply Tavern::chooseTopic(std::size_t index) {
    dialogue_.setPlayerCoin(playerCoin_);
    dialogue_.setElapsedSeconds(static_cast<std::int32_t>(talkClock_ >= 0 ? talkClock_ : elapsed_));
    Reply reply = dialogue_.choose(index);
    applyReply(reply);
    return reply;
}

Reply Tavern::offerPrice(std::int32_t coins) {
    dialogue_.setPlayerCoin(playerCoin_);
    Reply reply = dialogue_.offerPrice(coins);
    applyReply(reply);
    return reply;
}

Reply Tavern::takeAskingPrice() {
    dialogue_.setPlayerCoin(playerCoin_);
    Reply reply = dialogue_.takeAsking();
    applyReply(reply);
    return reply;
}

Reply Tavern::commitForge() {
    dialogue_.setPlayerCoin(playerCoin_);
    Reply reply = dialogue_.commitForge();
    applyReply(reply);
    return reply;
}

Reply Tavern::endForge() {
    Reply reply = dialogue_.endForge();
    applyReply(reply);
    return reply;
}

void Tavern::endConversation() {
    dialogue_.close();
    talkingToId_ = -1;
}

std::vector<const Spell*> Tavern::priestTeaches(std::int32_t linkcraftLevel) const {
    const Actor* priest = findRole(ActorRole::PriestOfTheFlame, true);
    if (priest == nullptr) {
        return {};
    }
    // LINKCRAFT, not channeling, and the difference is the owner's not mine.
    // notables.json gives Father Maell channeling 40 -- what HE does. All
    // eleven spells in content/raws/spells/spells.json are cast with linkcraft,
    // the Simple Magic seed skill, so linkcraft is what he has to hand over.
    // Asking the raws which skill they need, rather than assuming the teacher's,
    // is the difference between teaching from canon and teaching from a guess.
    return spellbook().teachableAt(kCraftingSkill, linkcraftLevel);
}

// ---------------------------------------------------------------------------
// the cast
// ---------------------------------------------------------------------------

const Spell* Tavern::equippedSpell() const noexcept {
    const Grimoire& book = dialogue_.grimoire();
    if (!equippedSpellId_.empty()) {
        return book.find(equippedSpellId_);
    }
    return book.spells().empty() ? nullptr : &book.spells().front();
}

const Tavern::SpellBolt* Tavern::boltById(std::int32_t id) const noexcept {
    for (const SpellBolt& bolt : bolts_) {
        if (bolt.id == id) {
            return &bolt;
        }
    }
    return nullptr;
}

std::int32_t Tavern::playerLightLuminance() const noexcept {
    std::int32_t best = 0;
    for (const ActiveHold& hold : heldEffects_) {
        if (hold.kind == HoldKind::Light && hold.expiresAt > elapsed_ && hold.magnitude > best) {
            best = hold.magnitude;
        }
    }
    return best;
}

bool Tavern::playerHasHealTrickle() const noexcept {
    for (const SpellTrickle& trickle : trickles_) {
        if (trickle.targetId < 0 && trickle.magnitude > 0 && trickle.dosesLeft > 0) {
            return true;
        }
    }
    return false;
}

bool Tavern::equipSpellAt(std::int32_t index) {
    const std::vector<Spell>& spells = dialogue_.grimoire().spells();
    if (index < 0 || index >= static_cast<std::int32_t>(spells.size())) {
        return false;
    }
    equippedSpellId_ = spells[static_cast<std::size_t>(index)].id;
    return true;
}

bool Tavern::bindSpellToSlot(std::int32_t slot, std::string_view spellId) {
    if (slot < 0 || slot >= kQuickSlotCount) {
        return false;
    }
    // Only what the grimoire actually knows. A slot holding an id the hand
    // could not equip would be a promise the number row cannot keep.
    if (dialogue_.grimoire().find(spellId) == nullptr) {
        return false;
    }
    quickSlotIds_[static_cast<std::size_t>(slot)] = std::string(spellId);
    return true;
}

bool Tavern::clearSlot(std::int32_t slot) {
    if (slot < 0 || slot >= kQuickSlotCount) {
        return false;
    }
    quickSlotIds_[static_cast<std::size_t>(slot)].clear();
    return true;
}

const Spell* Tavern::slotSpell(std::int32_t slot) const noexcept {
    if (slot < 0 || slot >= kQuickSlotCount) {
        return nullptr;
    }
    const std::string& id = quickSlotIds_[static_cast<std::size_t>(slot)];
    if (id.empty() || id.rfind(kItemSlotPrefix, 0) == 0) {
        return nullptr;
    }
    return dialogue_.grimoire().find(id);
}

std::int32_t Tavern::slotItemIndex(std::int32_t slot) const noexcept {
    if (slot < 0 || slot >= kQuickSlotCount) {
        return -1;
    }
    const std::string& id = quickSlotIds_[static_cast<std::size_t>(slot)];
    if (id.rfind(kItemSlotPrefix, 0) != 0) {
        return -1;
    }
    return items_.indexOf(std::string_view(id).substr(kItemSlotPrefix.size()));
}

const ItemDef* Tavern::slotItem(std::int32_t slot) const noexcept {
    return items_.at(slotItemIndex(slot));
}

bool Tavern::bindItemToSlot(std::int32_t slot, std::int32_t index) {
    if (slot < 0 || slot >= kQuickSlotCount) {
        return false;
    }
    const ItemDef* item = items_.at(index);
    // Only a thing the body could wear: a lantern on the number row would be
    // a promise the key cannot keep, the grimoire's own rule for a slot.
    if (item == nullptr || item->slot == ItemSlot::None || item->fixed || kit_.count(index) <= 0) {
        return false;
    }
    quickSlotIds_[static_cast<std::size_t>(slot)] = std::string(kItemSlotPrefix) + item->id;
    return true;
}

bool Tavern::equipSlot(std::int32_t slot) {
    // KIT BUILD: an item slot WEARS the thing it names -- through wearItem,
    // the one door the Character tile turns -- and a worn thing stays worn
    // (pressing the slot of the cudgel already in your hand is not a way to
    // put it down; the tile's own press is). Refused, like an empty slot,
    // when the thing is no longer carried.
    if (const std::int32_t index = slotItemIndex(slot); index >= 0) {
        if (kit_.count(index) <= 0) {
            return false;
        }
        if (kit_.isWorn(index)) {
            return true;
        }
        return wearItem(index).result == ServiceResult::Served;
    }
    const Spell* spell = slotSpell(slot);
    if (spell == nullptr) {
        return false;
    }
    // THROUGH equipSpellAt, deliberately: the grimoire index is looked up
    // fresh (id order can have shifted since the bind) and the one equip
    // path S13 built keeps its one caller-side contract. This is the caller
    // that verb was waiting for.
    const std::vector<Spell>& spells = dialogue_.grimoire().spells();
    for (std::size_t i = 0; i < spells.size(); ++i) {
        if (spells[i].id == spell->id) {
            return equipSpellAt(static_cast<std::int32_t>(i));
        }
    }
    return false;
}

Tavern::CastResult Tavern::playerCastEquipped() {
    CastResult out;
    const Spell* spell = equippedSpell();
    if (spell == nullptr) {
        // THE COMMON STATE. The grimoire is empty at spawn; the refusal names
        // where casting starts rather than shrugging.
        out.line = "NO CRAFTING HELD. THE PRIEST OF THE FLAME TEACHES.";
        return out;
    }
    // Materialise the default pick, so the hash and the HUD agree about what
    // the hand is holding from the first cast on.
    if (equippedSpellId_.empty()) {
        equippedSpellId_ = spell->id;
    }
    if (elapsed_ < castCoolUntil_) {
        out.line = "THE LINK IS STILL COOLING -- " +
                   std::to_string(castCoolUntil_ - elapsed_) + "S.";
        return out;
    }
    // THE S13 REFUSAL BOUNDARY, MOVED. A held-effects engine exists now
    // (heldEffects_, laid below), so a WHILE_ACTIVE tuning or LIGHT hold on
    // the player's OWN body resolves: attribute deltas flow through
    // effectiveAttributes() into every runtime reader the fatigue build
    // crossed, and Light feeds simLights / ward sight detection. What still
    // cannot resolve is refused, out loud, BEFORE anything is spent or drawn --
    // resolving a row nothing reads while charging a cooldown and a skill-use
    // would be a lie told with a success toast, the same contract as S13.
    //
    // VERIFICATION GAP (S15): TEMPERATURE STILL HAS NO READER. The baked
    // map's temperature lane is bake-time data (content/world.hpp) and no
    // live model -- cold, wet, a fire's reach -- reads a held warmth off a
    // body, so the three authored warmth rows keep an honest refusal until a
    // temperature model lands; inventing one was ruled out of this pass.
    // Two narrower gaps share the sentence: a tuning laid on ANOTHER body
    // (sap_the_step) refuses because roster and ward actors carry no
    // attribute sheet (fatigue.hpp's player-scoped line -- giving them one
    // moves the ward's daily-life determinism), and a FORGED tuning refuses
    // because ForgeBench has no param field yet, so the row cannot say which
    // string it tunes and the cast will not guess a limb.
    const TargetShape shape = targetShapeOf(spell->target);
    for (const SpellComponent& component : spell->components) {
        const EffectKind kind = effectKindOf(component.effect);
        const EffectMode mode = effectModeOf(component.mode);
        switch (kind) {
            case EffectKind::Vitality:
                if (mode != EffectMode::Instant && mode != EffectMode::OverTime) {
                    out.line = "VITALITY CANNOT BE HELD.";
                    return out;
                }
                break;
            case EffectKind::Temperature:
                out.line = "A BODY CAN HOLD NOW -- BUT NOTHING IN THIS WARD "
                           "READS ITS HEAT YET.";
                return out;
            case EffectKind::Attribute:
                if (shape != TargetShape::Self) {
                    out.line = "NO SHEET ON THEM TO TUNE. ONLY YOUR OWN TUNING HOLDS.";
                    return out;
                }
                if (!attributeFromRaw(component.param).has_value()) {
                    out.line = "THE BENCH NAMED NO STRING TO TUNE. "
                               "THE CRAFT IS AHEAD OF THE FORGE.";
                    return out;
                }
                break;
            case EffectKind::Light:
                if (shape != TargetShape::Self || mode != EffectMode::WhileActive ||
                    component.magnitude < 1 || component.magnitude > kLightMagnitudeMax) {
                    out.line = "LIGHT HOLDS ONLY ON YOURSELF.";
                    return out;
                }
                break;
            case EffectKind::Morale:
                if ((shape != TargetShape::Touch && shape != TargetShape::Bolt) ||
                    mode != EffectMode::WhileActive || component.magnitude == 0) {
                    out.line = "TEMPER LINKS ONLY ANOTHER BODY.";
                    return out;
                }
                break;
            case EffectKind::Unknown:
                out.line = "NOTHING HOLDS " +
                           std::string(effectKindWord(kind)) +
                           " YET. THE CRAFT IS AHEAD OF THE HANDS.";
                return out;
        }
    }
    if (shape == TargetShape::Ranged || shape == TargetShape::Unknown) {
        // Canon gates the unbridged link behind the gift, no authored row
        // teaches it, and this build has no way to pick a body across a room
        // -- so the refusal is canon's own, not a missing feature dressed up.
        out.line = "THE LINK NEEDS A BRIDGE. AN ARM, A BLADE -- A TOUCH.";
        return out;
    }
    if (shape == TargetShape::Bolt && !playerKnown_) {
        out.line = "NOWHERE TO CAST FROM.";
        return out;
    }
    Actor* touched = nullptr;
    if (shape == TargetShape::Touch) {
        // VETO 1: ONE TARGETING RULE, TWO VERBS. The touch-cast is the swing's
        // twin on the sightline raycast -- the first body the crosshair passes
        // through (sightlineTarget), not the nearest body by radius. The SIM
        // slice shipped this on radial nearestTo with a deferral note, because
        // the raycast reads playerYaw_ and nothing pushed the body's facing
        // into the room yet; the presentation lane now pushes it every step
        // (setPlayerYaw from syncTavernToBody), so the deferral is closed and
        // the flip is the one line it was always going to be. Draw-free, as
        // the swing's is: a cast still costs exactly the one draw its check
        // takes, and nothing before it.
        // PHASE 15 (F2): bridged to a body the caller found on its own ray
        // (playerCastEquippedAt) -- no roster actor is touched, and the doses
        // are summed into castAtBodyDose_ below instead of landing here.
        if (!castAtBody_) {
            const Actor* found = sightlineTarget();
            if (found == nullptr) {
                out.line = "NOBODY IN REACH TO LINK.";
                return out;
            }
            touched = mutableActorById(found->id());
            if (touched == nullptr) {
                out.line = "NOBODY IN REACH TO LINK.";
                return out;
            }
            out.targetId = touched->id();
        }
    }
    const bool doseToBody = castAtBody_ && shape == TargetShape::Touch;
    // Wind gate BEFORE assault escalation or RNG draw: an empty or insufficient
    // wind pool cannot open a link, so nothing is spent, drawn, or provoked.
    const std::int32_t windPoints = spellWindCost(*spell);
    const std::int32_t windFine = windPoints * kFatiguePointFine;
    if (fatigue_.winded() || fatigue_.currentFine() < windFine) {
        out.line = "NO WIND LEFT TO HOLD THE LINK.";
        return out;
    }
    bool harmsVitality = false;
    for (const SpellComponent& component : spell->components) {
        if (effectKindOf(component.effect) == EffectKind::Vitality && component.magnitude < 0) {
            harmsVitality = true;
        }
    }
    // The sightline has no species preference (VETO 1), so a rat first on the
    // line is the body the link bridges -- and a stung rat carries none of an
    // assault's consequences, the exact silence playerPunchNearest and
    // playerAttackUp keep for vermin: no brawl list, no classify, no ledger, no
    // offence, nobody told. The dose still lands (applySpellDose); the house
    // has no opinion about it. `assault` is the person-shaped half of `harms`.
    const bool assault =
        touched != nullptr && harmsVitality && touched->role() != ActorRole::Vermin;
    if (assault) {
        // A SCALD IS AN ASSAULT, whatever the hand was holding: the same
        // consequences a punch carries, in the same order playerPunchNearest
        // applies them -- clear Calm first (B1), join the fight, classify it
        // BEFORE the harm lands, and (this legacy touch-cast path) refuse the
        // room's resolution when steel is out, exactly as playerPunchNearest
        // still does. The player's lethal KILL vector in v1 is the swing
        // (playerAttackUp); the flip line is the veto-blessed literal.
        if (moraleOffsetOf(touched->id()) > 0) {
            clearMoraleHold(touched->id());
        }
        joinBrawl(*touched);
        const std::vector<Fighter> fighters = currentFight();
        out.fight = classifyFight(fighters);
        if (!resolvesInWorld(out.fight)) {
            escalation_ = out.fight;
            noteEscalation(touched->id());
            reportOffence(Offence::Brawled);
            out.line = "STEEL OUT. THE ROOM STANDS BACK.";
            return out;
        }
    }
    // THE CHECK, and the ONE draw a cast costs -- taken only after every
    // refusal above has passed, so a refused press leaves the draw stream
    // exactly where it found it.
    //
    // FATIGUE BUILD, three readers, all neutral at the shipped baseline. WIT
    // is percentage points on the check ((WIT-40)/5 -- the mind's runtime
    // reader, fatigue.hpp); the FatigueTerm scales the whole chance DOWN from
    // a full pool's x1 (term/kFatigueTermFullQ8, so a full pool computes the
    // exact shipped number and an empty one x0.6 of it -- state degrading an
    // outcome, never buying one past the ceiling the clamp still holds); and
    // the body's share of working the link is paid in wind BEFORE the roll,
    // slip or open -- effort spent is spent. Same single draw as ever.
    // HELD-EFFECTS BUILD: the EFFECTIVE sheet, so a held Clear the Head is
    // felt on the very next link -- "the one crafting that feeds itself",
    // spells.json's own provenance. Read ONCE, here, before this cast lays
    // or refreshes anything: the mind that opens this link is the mind that
    // was held when the press landed, and the hold this cast itself lays
    // pays out from the next read on, cooldown included.
    const std::int32_t level = dialogue_.skills().level(spell->skill);
    const std::int32_t difficulty = spellDifficulty(*spell);
    const std::int32_t wit = effectiveAttributes().value(AttributeId::Wit);
    const std::int32_t castTerm = fatigue_.termQ8();
    fatigue_.drain(windFine);
    const std::int32_t rawChance = kCastBasePercent + kCastPercentPerLevel * level -
                                   kCastPercentPerDifficulty * difficulty +
                                   castWitBonusPercent(wit);
    const std::int32_t chance =
        std::clamp(static_cast<std::int32_t>(
                       (static_cast<std::int64_t>(rawChance) * castTerm) /
                       kFatigueTermFullQ8),
                   kCastFloorPercent, kCastCeilPercent);
    const std::uint64_t roll = drawForPlayerAction();
    if (static_cast<std::int32_t>(roll % 100U) >= chance) {
        // WIT is the magicka-analog and RECOVERY is where it is spent -- both
        // cooldowns scale by (340-WIT)/300, exactly x1 at the base sheet.
        castCoolUntil_ = elapsed_ + witScaledCooldown(kFizzleCooldownTicks, wit);
        // NO SKILL CHARGE on a slip: linkcraft is learned by links that open
        // -- the same rule the teaching precedent set -- and a fizzle-farm
        // in a quiet corner should train nothing.
        out.line = "THE LINK SLIPS.";
        return out;
    }
    out.cast = true;
    castCoolUntil_ = elapsed_ + witScaledCooldown(spell->cooldownTicks, wit);
    dialogue_.skills().use(spell->skill);

    // Phase 11: BOLT casts launch ONE fixed-point projectile carrying all of
    // the spell's components (S4), stepped in stepBolts().
    if (shape == TargetShape::Bolt) {
        const std::int32_t fx = forward_x_q16(playerYaw_);
        const std::int32_t fy = forward_y_q16(playerYaw_);
        std::int32_t spawnX = playerX_ + ((fx * (kSubOne / 2)) >> 16);
        std::int32_t spawnY = playerY_ + ((fy * (kSubOne / 2)) >> 16);
        const std::int32_t ptx = q8_tile(playerX_);
        const std::int32_t pty = q8_tile(playerY_);
        const std::int32_t stx = q8_tile(spawnX);
        const std::int32_t sty = q8_tile(spawnY);
        if (tiles_ != nullptr &&
            (tiles_->solid(stx, sty, playerBand_) ||
             (stx != ptx && sty != pty &&
              (tiles_->solid(stx, pty, playerBand_) ||
               tiles_->solid(ptx, sty, playerBand_))))) {
            spawnX = playerX_;
            spawnY = playerY_;
        }
        const std::int32_t vx = (fx * kBoltSpeedQ8PerStep) >> 16;
        const std::int32_t vy = (fy * kBoltSpeedQ8PerStep) >> 16;
        SpellBolt bolt;
        bolt.id = nextBoltId_++;
        bolt.xQ8 = spawnX;
        bolt.yQ8 = spawnY;
        bolt.band = playerBand_;
        bolt.vxQ8 = vx;
        bolt.vyQ8 = vy;
        bolt.rangeLeftQ8 = std::max(1, spell->range) * kSubOne;
        bolt.spellId = spell->id;
        bolt.components = spell->components;
        bolt.fromPlayer = true;
        bolts_.push_back(std::move(bolt));
        out.line = upperCase(spell->displayName) + " -- LOOSED.";
        return out;
    }

    // HELD-EFFECTS BUILD + Phase 11 LIGHT: RECAST REFRESHES, PER CRAFTING.
    // Every row this spell laid last time comes off before its new rows go on,
    // so one crafting is one entry however often it is recast -- replaced whole,
    // clock reset, never stacked against itself. Erasing keeps insertion order
    // for everything else, so the table stays deterministic.
    bool laysSelfHold = false;
    bool laysAttrHold = false;
    for (const SpellComponent& component : spell->components) {
        const EffectKind kind = effectKindOf(component.effect);
        if (effectModeOf(component.mode) == EffectMode::WhileActive &&
            (kind == EffectKind::Attribute || kind == EffectKind::Light)) {
            laysSelfHold = true;
            laysAttrHold = laysAttrHold || (kind == EffectKind::Attribute);
        }
    }
    if (laysSelfHold) {
        for (std::size_t i = 0; i < heldEffects_.size();) {
            if (heldEffects_[i].spellId == spell->id) {
                heldEffects_.erase(heldEffects_.begin() + static_cast<std::ptrdiff_t>(i));
            } else {
                ++i;
            }
        }
    }
    for (const SpellComponent& component : spell->components) {
        const EffectKind kind = effectKindOf(component.effect);
        switch (effectModeOf(component.mode)) {
            case EffectMode::Instant:
                if (doseToBody) {
                    castAtBodyDose_ += component.magnitude;
                    break;
                }
                applySpellDose(out.targetId, component.magnitude);
                break;
            case EffectMode::OverTime: {
                if (doseToBody) {
                    castAtBodyDose_ += component.magnitude *
                                       std::max(1, component.durationTicks / kOverTimePeriodTicks);
                    break;
                }
                // Every dose the cost model priced, delivered on the cadence
                // it priced them at. The first lands one period in: a trickle
                // is a trickle, not a blow with a tail.
                SpellTrickle trickle;
                trickle.targetId = out.targetId;
                trickle.magnitude = component.magnitude;
                trickle.dosesLeft =
                    std::max(1, component.durationTicks / kOverTimePeriodTicks);
                trickle.cadenceLeft = kOverTimePeriodTicks;
                trickles_.push_back(trickle);
                break;
            }
            case EffectMode::WhileActive: {
                if (kind == EffectKind::Light) {
                    ActiveHold hold;
                    hold.spellId = spell->id;
                    hold.kind = HoldKind::Light;
                    hold.attribute = AttributeId::Might;
                    hold.magnitude = lightLuminanceOf(component.magnitude);
                    hold.expiresAt = elapsed_ + component.durationTicks;
                    heldEffects_.push_back(std::move(hold));
                } else if (kind == EffectKind::Attribute) {
                    // The vet above proved this is a SELF tuning with a named
                    // string, so the row is layable as authored. Absolute expiry
                    // on the room's own clock, castCoolUntil_'s exact shape.
                    ActiveHold hold;
                    hold.spellId = spell->id;
                    hold.kind = HoldKind::Attribute;
                    hold.attribute = *attributeFromRaw(component.param);
                    hold.magnitude = component.magnitude;
                    hold.expiresAt = elapsed_ + component.durationTicks;
                    heldEffects_.push_back(std::move(hold));
                } else if (kind == EffectKind::Morale && touched != nullptr) {
                    applyMoraleHold(touched->id(), component.magnitude, component.durationTicks);
                }
                break;
            }
            case EffectMode::Unknown:
                // Unreachable: the component vet above refused every axis and
                // shape the loader's pairing table would have refused too.
                break;
        }
    }
    if (laysAttrHold) {
        applyHeldEffects();
    }
    if (assault) {
        touched->setActivity(Activity::Brawling);
        touched->faceToward(playerX_, playerY_);
        dialogue_.ledger().record(touched->id(), Deed::Struck);
        spreadWitness(touched->id(), Deed::Struck);
        if (talkingToId_ == touched->id()) {
            endConversation();
        }
        reportOffence(Offence::Brawled);
    }
    out.line = upperCase(spell->displayName) +
               (touched != nullptr ? " -- ON " + upperCase(touched->name())
                                   : (doseToBody ? " -- ON " + upperCase(castAtBodyName_)
                                                 : std::string(" -- HELD.")));
    return out;
}

Tavern::CastResult Tavern::playerCastEquippedAt(std::string_view name) {
    castAtBody_ = true;
    castAtBodyName_ = std::string(name);
    castAtBodyDose_ = 0;
    CastResult out = playerCastEquipped();
    out.bodyDose = out.cast ? castAtBodyDose_ : 0;
    castAtBody_ = false;
    castAtBodyName_.clear();
    castAtBodyDose_ = 0;
    return out;
}

void Tavern::applySpellDose(std::int32_t targetId, std::int32_t magnitude) {
    if (magnitude == 0) {
        return;
    }
    // MAGIC-CANON (R1, :133, :207): the vitality floor holds structurally for
    // EVERY spell -- touch, trickle, and bolt alike. Public-issue Source magic
    // cannot kill even under Lethal intent; steel kills, links floor at 1 HP.
    if (targetId < 0) {
        // The player.
        if (magnitude > 0) {
            playerHp_ = std::min(playerHpMax_, playerHp_ + magnitude);
        } else {
            playerHp_ = std::max(kVitalityFloor, playerHp_ + magnitude);
        }
        return;
    }
    Actor* actor = mutableActorById(targetId);
    if (actor == nullptr || !actor->present() || actor->activity() == Activity::Dead) {
        // A corpse takes no dose -- a trickle laid before the killing goes
        // inert with the body.
        return;
    }
    const std::int32_t hp = std::clamp(actor->hp() + magnitude, kVitalityFloor, actor->hpMax());
    actor->setHealth(hp, actor->hpMax());
}

void Tavern::tickSpellwork() {
    // Index loop with in-place erase, in insertion order: deterministic, and a
    // dose can add no new trickle so the shape is simple.
    for (std::size_t i = 0; i < trickles_.size();) {
        SpellTrickle& trickle = trickles_[i];
        bool alive = true;
        if (trickle.targetId >= 0) {
            const Actor* actor = actorById(trickle.targetId);
            if (actor == nullptr || !actor->present()) {
                // The body left the room and the bridge went with it.
                alive = false;
            }
        }
        if (alive && --trickle.cadenceLeft <= 0) {
            applySpellDose(trickle.targetId, trickle.magnitude);
            trickle.cadenceLeft = kOverTimePeriodTicks;
            --trickle.dosesLeft;
            alive = trickle.dosesLeft > 0;
        }
        if (alive) {
            ++i;
        } else {
            trickles_.erase(trickles_.begin() + static_cast<std::ptrdiff_t>(i));
        }
    }
}

std::vector<Tavern::BoltImpact> Tavern::takeBoltImpacts() {
    std::vector<BoltImpact> out;
    out.swap(boltImpacts_);
    return out;
}

std::int32_t Tavern::moraleOffsetOf(std::int32_t actorId) const noexcept {
    for (const MoraleHold& hold : moraleHolds_) {
        if (hold.actorId == actorId && hold.expiresAt > elapsed_) {
            return hold.offset;
        }
    }
    return 0;
}

void Tavern::clearMoraleHold(std::int32_t actorId) noexcept {
    for (std::size_t i = 0; i < moraleHolds_.size(); ++i) {
        if (moraleHolds_[i].actorId == actorId) {
            moraleHolds_.erase(moraleHolds_.begin() + static_cast<std::ptrdiff_t>(i));
            return;
        }
    }
}

namespace {

std::pair<EffectKind, std::int32_t> primaryBoltVisual(
    const std::vector<SpellComponent>& components) noexcept {
    // Prefer harmful Vitality, then Morale, then the first component.
    for (const SpellComponent& c : components) {
        if (effectKindOf(c.effect) == EffectKind::Vitality && c.magnitude < 0) {
            return {EffectKind::Vitality, c.magnitude};
        }
    }
    for (const SpellComponent& c : components) {
        if (effectKindOf(c.effect) == EffectKind::Morale && c.magnitude != 0) {
            return {EffectKind::Morale, c.magnitude > 0 ? 1 : -1};
        }
    }
    if (!components.empty()) {
        return {effectKindOf(components.front().effect), components.front().magnitude};
    }
    return {EffectKind::Vitality, 0};
}

}  // namespace

void Tavern::applyMoraleHold(std::int32_t actorId, std::int32_t offset, std::int32_t durationTicks,
                             bool recordAssault) {
    if (offset == 0 || durationTicks <= 0) {
        return;
    }
    // Phase 11 (S3): binary morale (+1 Calm, -1 Frenzy), flat duration without
    // mid-hold decay; runs until expiresAt or until damage breaks Calm.
    const std::int32_t signedUnit = offset > 0 ? 1 : -1;
    const std::int64_t expires = elapsed_ + static_cast<std::int64_t>(durationTicks);
    bool updated = false;
    for (MoraleHold& hold : moraleHolds_) {
        if (hold.actorId == actorId) {
            hold.offset = signedUnit;
            hold.expiresAt = expires;
            updated = true;
            break;
        }
    }
    if (!updated) {
        const auto pos = std::lower_bound(
            moraleHolds_.begin(), moraleHolds_.end(), actorId,
            [](const MoraleHold& h, std::int32_t id) { return h.actorId < id; });
        moraleHolds_.insert(pos, MoraleHold{actorId, signedUnit, expires});
    }
    Actor* actor = mutableActorById(actorId);
    if (actor == nullptr || !actor->present() || isFloored(actor->activity())) {
        return;
    }
    if (signedUnit > 0) {
        // Calm: remove from active brawlers, clear routing and Brawling activity.
        brawlers_.erase(std::remove(brawlers_.begin(), brawlers_.end(), actorId),
                        brawlers_.end());
        actor->setRouting(false);
        if (actor->activity() == Activity::Brawling) {
            actor->setActivity(Activity::Watching);
        }
    } else if (actor->role() != ActorRole::Vermin) {
        // Frenzy: push into brawl immediately and record as a hostile witnessed act.
        actor->setRouting(false);
        joinBrawl(*actor);
        actor->setActivity(Activity::Brawling);
        actor->faceToward(playerX_, playerY_);
        if (recordAssault) {
            dialogue_.ledger().record(actor->id(), Deed::Struck);
            spreadWitness(actor->id(), Deed::Struck);
            if (talkingToId_ == actor->id()) {
                endConversation();
            }
            reportOffence(Offence::Brawled);
        }
    }
}

void Tavern::stepBolts() {
    for (std::size_t i = 0; i < bolts_.size();) {
        SpellBolt& bolt = bolts_[i];
        // Phase 11 (B4): expire bolts whose range ran out on the previous step
        // at the TOP of the next step so Session::step() can test full-range
        // street hits at the end of the step they arrived on.
        if (bolt.rangeLeftQ8 <= 0) {
            bolts_.erase(bolts_.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }
        const std::int32_t prevTx = q8_tile(bolt.xQ8);
        const std::int32_t prevTy = q8_tile(bolt.yQ8);
        bolt.xQ8 += bolt.vxQ8;
        bolt.yQ8 += bolt.vyQ8;
        bolt.rangeLeftQ8 -= kBoltSpeedQ8PerStep;

        const std::int32_t tx = q8_tile(bolt.xQ8);
        const std::int32_t ty = q8_tile(bolt.yQ8);
        // Phase 11 (S5): prevent diagonal corner tunnelling when both tile axes
        // cross an edge in a single step.
        const bool hitWall =
            tiles_ != nullptr &&
            (tiles_->solid(tx, ty, bolt.band) ||
             (tx != prevTx && ty != prevTy &&
              (tiles_->solid(tx, prevTy, bolt.band) || tiles_->solid(prevTx, ty, bolt.band))));
        if (hitWall) {
            const auto [eff, mag] = primaryBoltVisual(bolt.components);
            boltImpacts_.push_back(BoltImpact{bolt.xQ8, bolt.yQ8, bolt.band, eff, mag, false});
            bolts_.erase(bolts_.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }

        // Check Gull roster actors in ascending id order (deterministic tie-break).
        // The caster (player) is not in actors_, so fromPlayer bolts never hit self.
        Actor* hit = nullptr;
        for (Actor& actor : actors_) {
            if (!actor.present() || isFloored(actor.activity()) || actor.band() != bolt.band) {
                continue;
            }
            const std::int32_t dx = actor.x() - bolt.xQ8;
            const std::int32_t dy = actor.y() - bolt.yQ8;
            if ((dx < 0 ? -dx : dx) <= kBoltHitRadiusQ8 &&
                (dy < 0 ? -dy : dy) <= kBoltHitRadiusQ8) {
                hit = &actor;
                break;
            }
        }
        if (hit != nullptr) {
            const SpellBolt copy = bolt;
            bolts_.erase(bolts_.begin() + static_cast<std::ptrdiff_t>(i));

            bool harmsVitality = false;
            bool frenzies = false;
            for (const SpellComponent& c : copy.components) {
                const EffectKind kind = effectKindOf(c.effect);
                if (kind == EffectKind::Vitality && c.magnitude < 0) {
                    harmsVitality = true;
                } else if (kind == EffectKind::Morale && c.magnitude < 0) {
                    frenzies = true;
                }
            }
            if (harmsVitality) {
                if (moraleOffsetOf(hit->id()) > 0) {
                    clearMoraleHold(hit->id());
                }
                if (hit->role() != ActorRole::Vermin) {
                    joinBrawl(*hit);
                    const FightClass fc = classifyFight(currentFight());
                    if (fc == FightClass::Lethal && !escalationSeen_) {
                        escalation_ = fc;
                        noteEscalation(hit->id());
                    }
                    hit->setActivity(Activity::Brawling);
                    hit->faceToward(playerX_, playerY_);
                }
            }
            for (const SpellComponent& c : copy.components) {
                const EffectKind kind = effectKindOf(c.effect);
                const EffectMode mode = effectModeOf(c.mode);
                if (kind == EffectKind::Vitality) {
                    if (mode == EffectMode::OverTime) {
                        SpellTrickle trickle;
                        trickle.targetId = hit->id();
                        trickle.magnitude = c.magnitude;
                        trickle.dosesLeft =
                            std::max(1, c.durationTicks / kOverTimePeriodTicks);
                        trickle.cadenceLeft = kOverTimePeriodTicks;
                        trickles_.push_back(trickle);
                    } else {
                        applySpellDose(hit->id(), c.magnitude);
                    }
                } else if (kind == EffectKind::Morale) {
                    applyMoraleHold(hit->id(), c.magnitude, c.durationTicks,
                                    /*recordAssault=*/false);
                }
            }
            // Phase 11 (S4): record at most ONE Struck deed / witness spread /
            // offence per bolt even when forged with multiple components.
            if ((harmsVitality || frenzies) && hit->role() != ActorRole::Vermin) {
                dialogue_.ledger().record(hit->id(), Deed::Struck);
                spreadWitness(hit->id(), Deed::Struck);
                if (talkingToId_ == hit->id()) {
                    endConversation();
                }
                reportOffence(Offence::Brawled);
            }
            const auto [eff, mag] = primaryBoltVisual(copy.components);
            boltImpacts_.push_back(BoltImpact{hit->x(), hit->y(), copy.band, eff, mag, true});
            continue;
        }

        ++i;
    }
}

Tavern::StreetBoltOutcome Tavern::resolveBoltOnStreet(std::int32_t boltId, Fighter& sheet,
                                                      std::int32_t wardId,
                                                      std::string_view name,
                                                      std::int32_t /*witnesses*/) {
    StreetBoltOutcome out;
    std::size_t idx = bolts_.size();
    for (std::size_t i = 0; i < bolts_.size(); ++i) {
        if (bolts_[i].id == boltId) {
            idx = i;
            break;
        }
    }
    if (idx == bolts_.size()) {
        return out;
    }
    const SpellBolt bolt = bolts_[idx];
    bolts_.erase(bolts_.begin() + static_cast<std::ptrdiff_t>(idx));
    const auto [primaryEff, primaryMag] = primaryBoltVisual(bolt.components);
    boltImpacts_.push_back(
        BoltImpact{bolt.xQ8, bolt.yQ8, bolt.band, primaryEff, primaryMag, true});

    out.resolved = true;
    out.effect = primaryEff;
    const std::int32_t streetActorKey = kWardSpeakerIdBase + wardId;

    std::int32_t totalDmg = 0;
    std::int32_t totalHeal = 0;
    for (const SpellComponent& c : bolt.components) {
        const EffectKind kind = effectKindOf(c.effect);
        if (kind == EffectKind::Vitality) {
            if (c.magnitude < 0) {
                totalDmg += -c.magnitude;
            } else if (c.magnitude > 0) {
                totalHeal += c.magnitude;
            }
        } else if (kind == EffectKind::Morale && c.magnitude != 0) {
            out.moraleOffset = c.magnitude > 0 ? 1 : -1;
            out.moraleDuration = c.durationTicks;
        }
    }

    if (totalDmg > 0) {
        std::vector<Fighter> fighters = currentFight();
        Fighter street = sheet;
        street.actorId = streetActorKey;
        fighters.push_back(street);
        const FightClass fc = classifyFight(fighters);
        const bool lethal = fc == FightClass::Lethal;
        out.lethal = lethal;
        if (lethal && !escalationSeen_) {
            escalation_ = fc;
            noteEscalation(-1);
        }
        // MAGIC-CANON (R1, :133, :207): bolts NEVER kill, even at Lethal intent.
        const std::int32_t newHp = std::max(kVitalityFloor, sheet.hp - totalDmg);
        sheet.hp = newHp;
        out.damage = totalDmg;
        out.hpAfter = newHp;
        out.killed = false;
        out.line = upperCase(name) + " STAGGERS -- " + std::to_string(totalDmg) + ".";
    } else if (totalHeal > 0) {
        sheet.hp = std::min(sheet.hpMax, sheet.hp + totalHeal);
        out.hpAfter = sheet.hp;
        out.line = upperCase(name) + " STEADIES.";
    }

    if (out.moraleOffset != 0) {
        if (out.line.empty()) {
            out.line = out.moraleOffset < 0 ? (upperCase(name) + " SNARLS -- FRENZIED.")
                                            : (upperCase(name) + " STANDS DOWN -- CALMED.");
        }
    }

    // Phase 11 (S4): record at most ONE Struck deed / witness spread / offence per bolt.
    if (totalDmg > 0 || out.moraleOffset < 0) {
        dialogue_.ledger().record(streetActorKey, Deed::Struck);
        spreadWitness(streetActorKey, Deed::Struck);
        reportOffence(Offence::Brawled);
    }
    return out;
}

std::vector<std::uint8_t> Tavern::encodeSpellState() const {
    std::vector<std::uint8_t> out;
    auto putU8 = [&out](std::uint8_t v) { out.push_back(v); };
    auto putU32 = [&out](std::uint32_t v) {
        out.push_back(static_cast<std::uint8_t>(v & 0xFFU));
        out.push_back(static_cast<std::uint8_t>((v >> 8U) & 0xFFU));
        out.push_back(static_cast<std::uint8_t>((v >> 16U) & 0xFFU));
        out.push_back(static_cast<std::uint8_t>((v >> 24U) & 0xFFU));
    };
    auto putU64 = [&putU32](std::uint64_t v) {
        putU32(static_cast<std::uint32_t>(v & 0xFFFFFFFFULL));
        putU32(static_cast<std::uint32_t>((v >> 32U) & 0xFFFFFFFFULL));
    };
    auto putStr = [&out, &putU32](std::string_view s) {
        putU32(static_cast<std::uint32_t>(s.size()));
        for (const char ch : s) {
            out.push_back(static_cast<std::uint8_t>(static_cast<unsigned char>(ch)));
        }
    };

    // Magic 'S', 'P', version 1, flags 0.
    putU8('S');
    putU8('P');
    putU8(1U);
    putU8(0U);

    // Grimoire
    const Grimoire& book = dialogue_.grimoire();
    putU32(static_cast<std::uint32_t>(book.spells().size()));
    putU32(static_cast<std::uint32_t>(book.craftedCount()));
    for (const Spell& s : book.spells()) {
        putStr(s.id);
        putStr(s.displayName);
        putStr(s.skill);
        putU32(static_cast<std::uint32_t>(s.minLevel));
        putStr(s.target);
        putU32(static_cast<std::uint32_t>(s.range));
        putU32(static_cast<std::uint32_t>(s.areaRadius));
        putU32(static_cast<std::uint32_t>(s.cooldownTicks));
        putU32(static_cast<std::uint32_t>(s.components.size()));
        for (const SpellComponent& c : s.components) {
            putStr(c.effect);
            putStr(c.mode);
            putU32(static_cast<std::uint32_t>(c.magnitude));
            putU32(static_cast<std::uint32_t>(c.durationTicks));
            putStr(c.param);
        }
    }

    // Equipped, cooldown, quick slots
    putStr(equippedSpellId_);
    putU64(static_cast<std::uint64_t>(castCoolUntil_));
    for (const std::string& slotId : quickSlotIds_) {
        putStr(slotId);
    }

    // Active holds
    putU32(static_cast<std::uint32_t>(heldEffects_.size()));
    for (const ActiveHold& hold : heldEffects_) {
        putStr(hold.spellId);
        putU8(static_cast<std::uint8_t>(hold.kind));
        putU8(static_cast<std::uint8_t>(hold.attribute));
        putU32(static_cast<std::uint32_t>(hold.magnitude));
        putU64(static_cast<std::uint64_t>(hold.expiresAt));
    }

    // Trickles
    putU32(static_cast<std::uint32_t>(trickles_.size()));
    for (const SpellTrickle& t : trickles_) {
        putU32(static_cast<std::uint32_t>(t.targetId));
        putU32(static_cast<std::uint32_t>(t.magnitude));
        putU32(static_cast<std::uint32_t>(t.dosesLeft));
        putU32(static_cast<std::uint32_t>(t.cadenceLeft));
    }

    // Bolts
    putU32(static_cast<std::uint32_t>(nextBoltId_));
    putU32(static_cast<std::uint32_t>(bolts_.size()));
    for (const SpellBolt& b : bolts_) {
        putU32(static_cast<std::uint32_t>(b.id));
        putU32(static_cast<std::uint32_t>(b.xQ8));
        putU32(static_cast<std::uint32_t>(b.yQ8));
        putU32(static_cast<std::uint32_t>(b.band));
        putU32(static_cast<std::uint32_t>(b.vxQ8));
        putU32(static_cast<std::uint32_t>(b.vyQ8));
        putU32(static_cast<std::uint32_t>(b.rangeLeftQ8));
        putStr(b.spellId);
        putU32(static_cast<std::uint32_t>(b.components.size()));
        for (const SpellComponent& c : b.components) {
            putStr(c.effect);
            putStr(c.mode);
            putU32(static_cast<std::uint32_t>(c.magnitude));
            putU32(static_cast<std::uint32_t>(c.durationTicks));
            putStr(c.param);
        }
        putU8(b.fromPlayer ? 1U : 0U);
    }

    // Morale holds
    putU32(static_cast<std::uint32_t>(moraleHolds_.size()));
    for (const MoraleHold& m : moraleHolds_) {
        putU32(static_cast<std::uint32_t>(m.actorId));
        putU32(static_cast<std::uint32_t>(m.offset));
        putU64(static_cast<std::uint64_t>(m.expiresAt));
    }
    return out;
}

bool Tavern::decodeSpellState(const std::uint8_t* data, std::size_t size) {
    if (data == nullptr || size < 12U || data[0] != 'S' || data[1] != 'P' || data[2] != 1U ||
        data[3] != 0U) {
        return false;
    }
    std::size_t pos = 4U;
    auto readU8 = [&](std::uint8_t& out) -> bool {
        if (pos + 1U > size) {
            return false;
        }
        out = data[pos++];
        return true;
    };
    auto readU32 = [&](std::uint32_t& out) -> bool {
        if (pos + 4U > size) {
            return false;
        }
        out = static_cast<std::uint32_t>(data[pos]) |
              (static_cast<std::uint32_t>(data[pos + 1U]) << 8U) |
              (static_cast<std::uint32_t>(data[pos + 2U]) << 16U) |
              (static_cast<std::uint32_t>(data[pos + 3U]) << 24U);
        pos += 4U;
        return true;
    };
    auto readU64 = [&](std::uint64_t& out) -> bool {
        std::uint32_t lo = 0;
        std::uint32_t hi = 0;
        if (!readU32(lo) || !readU32(hi)) {
            return false;
        }
        out = static_cast<std::uint64_t>(lo) | (static_cast<std::uint64_t>(hi) << 32U);
        return true;
    };
    auto readStr = [&](std::string& out) -> bool {
        std::uint32_t len = 0;
        if (!readU32(len) || len > 1024U || pos + len > size) {
            return false;
        }
        out.assign(reinterpret_cast<const char*>(data + pos), len);
        pos += len;
        return true;
    };

    // Grimoire (S8: validate every Spell definition against forge rules)
    std::uint32_t spellCount = 0;
    std::uint32_t craftedRaw = 0;
    if (!readU32(spellCount) || !readU32(craftedRaw) || spellCount > 512U ||
        craftedRaw > spellCount) {
        return false;
    }
    std::vector<Spell> parsedSpells;
    parsedSpells.reserve(spellCount);
    for (std::uint32_t i = 0; i < spellCount; ++i) {
        Spell s;
        std::uint32_t minLvl = 0;
        std::uint32_t range = 0;
        std::uint32_t area = 0;
        std::uint32_t cd = 0;
        std::uint32_t compCount = 0;
        if (!readStr(s.id) || !readStr(s.displayName) || !readStr(s.skill) || !readU32(minLvl) ||
            !readStr(s.target) || !readU32(range) || !readU32(area) || !readU32(cd) ||
            !readU32(compCount) || compCount == 0U ||
            compCount > static_cast<std::uint32_t>(kMaxComponents)) {
            return false;
        }
        s.minLevel = static_cast<std::int32_t>(minLvl);
        s.range = static_cast<std::int32_t>(range);
        s.areaRadius = static_cast<std::int32_t>(area);
        s.cooldownTicks = static_cast<std::int32_t>(cd);
        if (s.id.empty() || s.minLevel < 0 || s.cooldownTicks < 0) {
            return false;
        }
        s.components.resize(compCount);
        for (std::uint32_t c = 0; c < compCount; ++c) {
            std::uint32_t mag = 0;
            std::uint32_t dur = 0;
            if (!readStr(s.components[c].effect) || !readStr(s.components[c].mode) ||
                !readU32(mag) || !readU32(dur) || !readStr(s.components[c].param)) {
                return false;
            }
            s.components[c].magnitude = static_cast<std::int32_t>(mag);
            s.components[c].durationTicks = static_cast<std::int32_t>(dur);
        }
        if (spellShapeError(s) != ForgeError::None) {
            return false;
        }
        parsedSpells.push_back(std::move(s));
    }

    // Equipped, cooldown, quick slots
    std::string parsedEquipped;
    std::uint64_t parsedCool = 0;
    std::array<std::string, kQuickSlotCount> parsedSlots{};
    if (!readStr(parsedEquipped) || !readU64(parsedCool)) {
        return false;
    }
    for (std::string& slotId : parsedSlots) {
        if (!readStr(slotId)) {
            return false;
        }
    }

    // Active holds
    std::uint32_t holdCount = 0;
    if (!readU32(holdCount) || holdCount > 256U) {
        return false;
    }
    std::vector<ActiveHold> parsedHolds;
    parsedHolds.reserve(holdCount);
    for (std::uint32_t i = 0; i < holdCount; ++i) {
        ActiveHold hold;
        std::uint8_t kindRaw = 0;
        std::uint8_t attrRaw = 0;
        std::uint32_t mag = 0;
        std::uint64_t exp = 0;
        if (!readStr(hold.spellId) || !readU8(kindRaw) || !readU8(attrRaw) || !readU32(mag) ||
            !readU64(exp) || kindRaw > static_cast<std::uint8_t>(HoldKind::Light) ||
            attrRaw >= kAttributeCount) {
            return false;
        }
        hold.kind = static_cast<HoldKind>(kindRaw);
        hold.attribute = static_cast<AttributeId>(attrRaw);
        hold.magnitude = static_cast<std::int32_t>(mag);
        hold.expiresAt = static_cast<std::int64_t>(exp);
        if (hold.kind == HoldKind::Light) {
            if (hold.magnitude < 9 || hold.magnitude > 23) {
                return false;
            }
        } else if (hold.magnitude == 0 || hold.magnitude < -kAttributeModifierLimit ||
                   hold.magnitude > kAttributeModifierLimit) {
            return false;
        }
        parsedHolds.push_back(std::move(hold));
    }

    // Trickles
    std::uint32_t trickleCount = 0;
    if (!readU32(trickleCount) || trickleCount > 256U) {
        return false;
    }
    std::vector<SpellTrickle> parsedTrickles;
    parsedTrickles.reserve(trickleCount);
    for (std::uint32_t i = 0; i < trickleCount; ++i) {
        std::uint32_t tid = 0;
        std::uint32_t mag = 0;
        std::uint32_t doses = 0;
        std::uint32_t cadence = 0;
        if (!readU32(tid) || !readU32(mag) || !readU32(doses) || !readU32(cadence)) {
            return false;
        }
        SpellTrickle t;
        t.targetId = static_cast<std::int32_t>(tid);
        t.magnitude = static_cast<std::int32_t>(mag);
        t.dosesLeft = static_cast<std::int32_t>(doses);
        t.cadenceLeft = static_cast<std::int32_t>(cadence);
        if (t.magnitude == 0 || t.dosesLeft <= 0 || t.cadenceLeft <= 0) {
            return false;
        }
        parsedTrickles.push_back(t);
    }

    // Bolts (S8: require nextBoltId > max(bolt.id), unique positive ids, valid components)
    std::uint32_t parsedNextBoltIdRaw = 0;
    std::uint32_t boltCount = 0;
    if (!readU32(parsedNextBoltIdRaw) || !readU32(boltCount) || boltCount > 256U) {
        return false;
    }
    const std::int32_t parsedNextBoltId = static_cast<std::int32_t>(parsedNextBoltIdRaw);
    if (parsedNextBoltId < 1) {
        return false;
    }
    std::vector<SpellBolt> parsedBolts;
    parsedBolts.reserve(boltCount);
    std::vector<std::int32_t> seenBoltIds;
    seenBoltIds.reserve(boltCount);
    for (std::uint32_t i = 0; i < boltCount; ++i) {
        SpellBolt b;
        std::uint32_t id = 0;
        std::uint32_t x = 0;
        std::uint32_t y = 0;
        std::uint32_t band = 0;
        std::uint32_t vx = 0;
        std::uint32_t vy = 0;
        std::uint32_t rleft = 0;
        std::uint32_t compCount = 0;
        std::uint8_t fp = 0;
        if (!readU32(id) || !readU32(x) || !readU32(y) || !readU32(band) || !readU32(vx) ||
            !readU32(vy) || !readU32(rleft) || !readStr(b.spellId) || !readU32(compCount) ||
            compCount == 0U || compCount > static_cast<std::uint32_t>(kMaxComponents)) {
            return false;
        }
        b.components.resize(compCount);
        for (std::uint32_t c = 0; c < compCount; ++c) {
            std::uint32_t mag = 0;
            std::uint32_t dur = 0;
            if (!readStr(b.components[c].effect) || !readStr(b.components[c].mode) ||
                !readU32(mag) || !readU32(dur) || !readStr(b.components[c].param)) {
                return false;
            }
            b.components[c].magnitude = static_cast<std::int32_t>(mag);
            b.components[c].durationTicks = static_cast<std::int32_t>(dur);
            if (componentError(b.components[c]) != ForgeError::None) {
                return false;
            }
        }
        if (!readU8(fp) || fp > 1U) {
            return false;
        }
        b.id = static_cast<std::int32_t>(id);
        b.xQ8 = static_cast<std::int32_t>(x);
        b.yQ8 = static_cast<std::int32_t>(y);
        b.band = static_cast<std::int32_t>(band);
        b.vxQ8 = static_cast<std::int32_t>(vx);
        b.vyQ8 = static_cast<std::int32_t>(vy);
        b.rangeLeftQ8 = static_cast<std::int32_t>(rleft);
        b.fromPlayer = fp != 0U;
        if (b.id <= 0 || b.id >= parsedNextBoltId || b.rangeLeftQ8 < 0) {
            return false;
        }
        seenBoltIds.push_back(b.id);
        parsedBolts.push_back(std::move(b));
    }
    std::sort(seenBoltIds.begin(), seenBoltIds.end());
    for (std::size_t i = 1; i < seenBoltIds.size(); ++i) {
        if (seenBoltIds[i] == seenBoltIds[i - 1]) {
            return false;
        }
    }

    // Morale holds (S8: reject duplicate actor ids and out-of-range offsets)
    std::uint32_t moraleCount = 0;
    if (!readU32(moraleCount) || moraleCount > 256U) {
        return false;
    }
    std::vector<MoraleHold> parsedMorale;
    parsedMorale.reserve(moraleCount);
    for (std::uint32_t i = 0; i < moraleCount; ++i) {
        std::uint32_t aid = 0;
        std::uint32_t off = 0;
        std::uint64_t exp = 0;
        if (!readU32(aid) || !readU32(off) || !readU64(exp)) {
            return false;
        }
        const std::int32_t signedOff = static_cast<std::int32_t>(off);
        if (signedOff == 0 || signedOff < -kMoraleMagnitudeMax ||
            signedOff > kMoraleMagnitudeMax) {
            return false;
        }
        parsedMorale.push_back(MoraleHold{static_cast<std::int32_t>(aid), signedOff,
                                          static_cast<std::int64_t>(exp)});
    }
    if (pos != size) {
        return false;
    }
    std::sort(parsedMorale.begin(), parsedMorale.end(),
              [](const MoraleHold& a, const MoraleHold& b) { return a.actorId < b.actorId; });
    for (std::size_t i = 1; i < parsedMorale.size(); ++i) {
        if (parsedMorale[i].actorId == parsedMorale[i - 1].actorId) {
            return false;
        }
    }

    // Atomic commit
    dialogue_.grimoire().restore(std::move(parsedSpells), static_cast<std::int32_t>(craftedRaw));
    equippedSpellId_ = std::move(parsedEquipped);
    castCoolUntil_ = static_cast<std::int64_t>(parsedCool);
    quickSlotIds_ = std::move(parsedSlots);
    heldEffects_ = std::move(parsedHolds);
    trickles_ = std::move(parsedTrickles);
    nextBoltId_ = parsedNextBoltId;
    bolts_ = std::move(parsedBolts);
    moraleHolds_ = std::move(parsedMorale);
    boltImpacts_.clear();
    applyHeldEffects();
    return true;
}

std::vector<std::uint8_t> Tavern::encodeDialogueTopics() const {
    return dialogue_.learnedTopics().encode();
}

bool Tavern::decodeDialogueTopics(const std::uint8_t* data, std::size_t size) {
    return LearnedTopics::decode(data, size, dialogue_.learnedTopics(),
                                 &dialogue_.topicCatalog());
}

std::vector<std::uint8_t> Tavern::encodeJournalLog() const {
    return dialogue_.journalLog().encode();
}

bool Tavern::decodeJournalLog(const std::uint8_t* data, std::size_t size) {
    return JournalLog::decode(data, size, dialogue_.journalLog(), &dialogue_.topicCatalog());
}

// ---------------------------------------------------------------------------
// hashing
// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
// KIT BUILD: the things on the body, on the floor, and on the dead
// ---------------------------------------------------------------------------

void Tavern::seedStands() {
    ground_.clear();
    for (const ItemStand& stand : items_.stands()) {
        const std::int32_t index = items_.indexOf(stand.item);
        if (index < 0) {
            continue;
        }
        GroundItem entry;
        entry.x = stand.x;
        entry.y = stand.y;
        entry.band = stand.band;
        entry.item = index;
        entry.count = stand.count;
        entry.owned = stand.owned;
        ground_.push_back(entry);
    }
}

std::int32_t Tavern::loadDrams() const noexcept {
    // The Kit, then the two stores the Kit only VIEWS: the sack (its own
    // weights, contraband.hpp's) and the bale on the shoulder (its units at
    // its good's weight), and the picks on their counter.
    std::int32_t drams = kit_.weight(items_);
    const CrimeLedger& crimes = dialogue_.crimes();
    drams += crimes.stash().weight();
    if (crimes.carryingBale()) {
        drams += crimes.baleUnits() * contrabandWeight(crimes.baleGood());
    }
    if (const ItemDef* picks = items_.at(picksItem_); picks != nullptr) {
        drams += picks_ * picks->drams;
    }
    return drams;
}

std::int32_t Tavern::loadBudget() const noexcept {
    return loadCapDrams(effectiveAttributes().value(AttributeId::Might));
}

std::int32_t Tavern::loadSpeedQ8() const noexcept {
    return loadSpeedScaleQ8(loadDrams(), loadBudget());
}

std::int32_t Tavern::wornDr() const noexcept {
    return kit_.wornDr(items_);
}

const ItemDef* Tavern::heldItem() const noexcept {
    return items_.at(kit_.worn(ItemSlot::Hand));
}

std::int32_t Tavern::playerDamageLo() const noexcept {
    // The worn row's own span when the hand holds one; otherwise the class
    // the legacy byte names -- the span strike() always rolled for it. One
    // function (handSpanOf) answers both this and the inspect pane.
    return kit_.handDamageLo(items_, playerWeapon_);
}

std::int32_t Tavern::playerDamageHi() const noexcept {
    return kit_.handDamageHi(items_, playerWeapon_);
}

GearCompare Tavern::compareGear(std::int32_t index) const {
    return sim::compareGear(kit_, items_, index, playerWeapon_);
}

Blow Tavern::strikeAsPlayer(Fighter& target, std::uint64_t roll, std::int32_t bonus,
                            std::int32_t swingTerm, std::int32_t chargeQ8) const noexcept {
    // PHASE 9: THE PLAYER'S BLOW ROLLS THE HELD THING'S SPAN. For every
    // items.json weapon and every class armed straight, that span is the
    // class's own three-wide span and strikeWithSpan is strike() to the bit;
    // only an extra file's row (items_gear.json) can roll anything else.
    if (difficulty_ == 0) {
        return strikeWithSpan(playerWeapon(), playerDamageLo(), playerDamageHi(), target, roll,
                              bonus, swingTerm, chargeQ8);
    }
    // PHASE 15+ (Lane F): THE DIAL ON THE PLAYER'S OWN BLOW. Same roll, same
    // whiff, same crown -- only what a landed blow is worth moves, and the
    // bloodied/downed reading is re-derived from the scaled number.
    const Fighter before = target;
    Blow blow = strikeWithSpan(playerWeapon(), playerDamageLo(), playerDamageHi(), target, roll,
                               bonus, swingTerm, chargeQ8);
    if (blow.landed && !blow.crowned && blow.damage > 0) {
        blow.damage = scaleDamageDealt(blow.damage, difficulty_);
        target.hp = std::max(0, before.hp - blow.damage);
        blow.bloodied = !isBloodied(before) && isBloodied(target);
        blow.downed = isDowned(target.hp);
    }
    return blow;
}

bool Tavern::loadRefuses(std::int32_t drams) const noexcept {
    return drams > 0 && loadDrams() + drams > loadBudget();
}

void Tavern::putOnGround(std::int32_t item, std::int32_t count, bool owned) {
    const std::int32_t x = q8_tile(playerX_);
    const std::int32_t y = q8_tile(playerY_);
    // An unowned stack of the same thing on this tile takes the unit; a
    // second knife beside the first is one row on the floor, not two.
    for (GroundItem& entry : ground_) {
        if (entry.x == x && entry.y == y && entry.band == playerBand_ && entry.item == item &&
            entry.owned == owned) {
            entry.count += count;
            return;
        }
    }
    GroundItem entry;
    entry.x = x;
    entry.y = y;
    entry.band = playerBand_;
    entry.item = item;
    entry.count = count;
    entry.owned = owned;
    ground_.push_back(entry);
}

std::int32_t Tavern::groundItemInReach() const noexcept {
    if (!playerKnown_) {
        return -1;
    }
    return groundItemInReachOf(playerX_, playerY_, playerBand_);
}

std::int32_t Tavern::groundItemInReachOf(std::int32_t xQ8, std::int32_t yQ8,
                                         std::int32_t band) const noexcept {
    std::int32_t best = -1;
    std::int32_t bestDistance = 0;
    for (std::size_t i = 0; i < ground_.size(); ++i) {
        const GroundItem& entry = ground_[i];
        if (entry.band != band) {
            continue;
        }
        // The bale's own reach shape: Manhattan Q8 from the tile centre,
        // inside kReachQ8.
        const std::int32_t dx = q8_tile_centre(entry.x) - xQ8;
        const std::int32_t dy = q8_tile_centre(entry.y) - yQ8;
        const std::int32_t distance = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
        if (distance > kReachQ8) {
            continue;
        }
        if (best < 0 || distance < bestDistance) {
            best = static_cast<std::int32_t>(i);
            bestDistance = distance;
        }
    }
    return best;
}

namespace {
[[nodiscard]] std::string dramsWord(std::int32_t drams) {
    return std::to_string(drams) + (drams == 1 ? " DRAM" : " DRAMS");
}
}  // namespace

std::string Tavern::loadWord() const {
    // The one visible budget, on the row that moved it: "199/240" -- the
    // reference's own 266/300, said where the drams landed.
    return std::to_string(loadDrams()) + "/" + std::to_string(loadBudget());
}

bool Tavern::giveItem(std::string_view id, std::int32_t count) {
    // One unit of a registry row goes where it lives: the sack for a
    // contraband row, the picks counter for the picks row, the Kit for the
    // rest. False when the sack would not take it.
    const std::int32_t index = items_.indexOf(id);
    const ItemDef* item = items_.at(index);
    if (item == nullptr || item->fixed || count <= 0) {
        return false;
    }
    if (loadRefuses(item->drams * count)) {
        return false;
    }
    if (!item->contraband.empty()) {
        Contraband good = Contraband::Scalp;
        if (!contrabandFromSymbol(item->contraband, good)) {
            return false;
        }
        return dialogue_.crimes().stash().add(good, count) == count;
    }
    if (index == picksItem_) {
        picks_ = wrap_add(picks_, count);
        return true;
    }
    kit_.add(index, count);
    return true;
}

CounterView Tavern::counterViewFor(std::string_view notableId, bool atCounter) const {
    CounterView view;
    const ShopCounter* counter = shops_.forKeeper(notableId);
    if (counter == nullptr) {
        return view;
    }
    view.keeps = true;
    view.atCounter = atCounter;
    view.counterId = counter->id;
    view.name = counter->name;
    view.buys = counter->buys();
    view.buysPercent = counter->buysPercent;
    view.acceptsStolen = counter->acceptsStolen;

    if (const CounterStock* stock = shopStock_.counter(counter->id); stock != nullptr) {
        for (const ShopStockRow& row : stock->rows) {
            const ItemDef* item = items_.find(row.itemId);
            if (item != nullptr) {
                CounterWare ware;
                ware.itemId = item->id;
                ware.name = item->name;
                ware.royals = item->royals;
                ware.stock = row.count;
                view.sells.push_back(std::move(ware));
            }
        }
    } else {
        for (const std::string& id : counter->sells) {
            const ItemDef* item = items_.find(id);
            if (item != nullptr) {
                CounterWare ware;
                ware.itemId = item->id;
                ware.name = item->name;
                ware.royals = item->royals;
                ware.stock = 1;
                view.sells.push_back(std::move(ware));
            }
        }
    }

    if (view.buys) {
        // What it would take: carried in the Kit, not worn (take it off
        // first -- a sold hand would leave the brawl reading a weapon that is
        // gone), worth something, and not on the counter's never list.
        for (std::size_t i = 0; i < items_.size(); ++i) {
            const auto index = static_cast<std::int32_t>(i);
            const std::int32_t count = kit_.count(index);
            if (count <= 0 || kit_.isWorn(index)) {
                continue;
            }
            const ItemDef* item = items_.at(index);
            if (item == nullptr || item->fixed || !item->contraband.empty() || item->royals <= 0) {
                continue;
            }
            if (std::find(counter->neverBuys.begin(), counter->neverBuys.end(), item->id) !=
                counter->neverBuys.end()) {
                continue;
            }
            CounterWare ware;
            ware.itemId = item->id;
            ware.name = item->name;
            ware.royals = counterOffer(item->royals, counter->buysPercent);
            ware.itemRoyals = item->royals;
            ware.stock = count;
            ware.stolen = kit_.stolen(index) > 0;
            view.pawnable.push_back(std::move(ware));
        }
    }
    return view;
}

std::int32_t Tavern::restockShopsForDay(std::int64_t day, std::int32_t wardProductionUnits) {
    return shopStock_.restockForDay(day, wardProductionUnits);
}

std::int32_t Tavern::restockShopsForDay(
    std::int64_t day, const std::vector<std::pair<std::string, std::int32_t>>& counterSupply,
    std::int32_t fallbackSupply) {
    return shopStock_.restockForDay(day, counterSupply, fallbackSupply);
}

ServiceResult Tavern::buyFromCounter(std::string_view counterId, std::string_view id,
                                     std::int32_t price, std::string& line) {
    if (!counterId.empty() && shopStock_.stockOf(counterId, id) <= 0) {
        line = "OUT OF STOCK.";
        return ServiceResult::Refused;
    }
    const ServiceResult sold = buyFromCounter(id, price, line);
    if (sold == ServiceResult::Served && !counterId.empty()) {
        (void)shopStock_.take(counterId, id, 1);
    }
    return sold;
}

ServiceResult Tavern::buyFromCounter(std::string_view id, std::int32_t price, std::string& line) {
    const ItemDef* item = items_.find(id);
    if (item == nullptr || price <= 0) {
        line = "NOT FOR SALE.";
        return ServiceResult::Refused;
    }
    if (playerCoin_ < price) {
        line = "YOUR PURSE WILL NOT COVER IT.";
        return ServiceResult::NoCoin;
    }
    if (loadRefuses(item->drams)) {
        line = "TOO MUCH ON YOU ALREADY. " + std::to_string(loadDrams()) + " OF " +
               std::to_string(loadBudget()) + " DRAMS.";
        return ServiceResult::Refused;
    }
    if (!giveItem(item->id, 1)) {
        line = "NOT FOR SALE.";
        return ServiceResult::Refused;
    }
    playerCoin_ -= price;
    dialogue_.setPlayerCoin(playerCoin_);
    line = "PAID " + std::to_string(price) + "C FOR THE " + item->name + ".";
    return ServiceResult::Served;
}

ServiceResult Tavern::sellToCounter(std::string_view counterId, std::string_view id,
                                    std::int32_t offer, std::string& line) {
    const ServiceResult bought = sellToCounter(id, offer, line);
    if (bought == ServiceResult::Served && !counterId.empty()) {
        shopStock_.put(counterId, id, 1);
    }
    return bought;
}

ServiceResult Tavern::sellToCounter(std::string_view id, std::int32_t offer, std::string& line) {
    const std::int32_t index = items_.indexOf(id);
    const ItemDef* item = items_.at(index);
    if (item == nullptr || offer <= 0 || kit_.count(index) <= 0) {
        line = "YOU ARE NOT CARRYING IT.";
        return ServiceResult::Refused;
    }
    if (kit_.isWorn(index)) {
        line = "TAKE IT OFF FIRST.";
        return ServiceResult::Refused;
    }
    if (kit_.take(index, 1) != 1) {
        line = "YOU ARE NOT CARRYING IT.";
        return ServiceResult::Refused;
    }
    playerCoin_ = wrap_add(playerCoin_, offer);
    dialogue_.setPlayerCoin(playerCoin_);
    line = "SOLD THE " + item->name + " FOR " + std::to_string(offer) + "C.";
    return ServiceResult::Served;
}

Tavern::StealResult Tavern::takeGroundItem() {
    return takeGroundItem(groundItemInReach());
}

Tavern::StealResult Tavern::takeGroundItem(std::int32_t at) {
    StealResult out;
    // groundItemInReachOf's own reach shape, asked of this one entry.
    bool reached = playerKnown_ && at >= 0 && static_cast<std::size_t>(at) < ground_.size();
    if (reached) {
        const GroundItem& there = ground_[static_cast<std::size_t>(at)];
        const std::int32_t dx = q8_tile_centre(there.x) - playerX_;
        const std::int32_t dy = q8_tile_centre(there.y) - playerY_;
        reached = there.band == playerBand_ && (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) <= kReachQ8;
    }
    if (!reached) {
        out.result = ServiceResult::TooFar;
        out.line = "NOTHING HERE TO TAKE.";
        return out;
    }
    GroundItem& entry = ground_[static_cast<std::size_t>(at)];
    const ItemDef* item = items_.at(entry.item);
    if (item == nullptr) {
        out.result = ServiceResult::TooFar;
        out.line = "NOTHING HERE TO TAKE.";
        return out;
    }
    if (item->fixed) {
        out.result = ServiceResult::Refused;
        out.line = "THE " + item->name + " DOES NOT TRAVEL.";
        return out;
    }
    if (loadRefuses(item->drams)) {
        out.result = ServiceResult::Refused;
        out.line = "TOO MUCH ON YOU ALREADY. " + std::to_string(loadDrams()) + " OF " +
                   std::to_string(loadBudget()) + " DRAMS.";
        return out;
    }
    const std::string name = item->name;
    const std::string itemId = item->id;
    const std::int32_t drams = item->drams;
    const bool theirs = entry.owned;
    if (!giveItem(item->id, 1)) {
        // The one way giveItem still refuses past the load check: a full
        // sack. Said in the sack's own words.
        out.result = ServiceResult::Refused;
        out.line = "THE SACK IS FULL.";
        return out;
    }
    entry.count -= 1;
    if (entry.count <= 0) {
        ground_.erase(ground_.begin() + at);
    }
    out.result = ServiceResult::Served;
    if (theirs) {
        // THE PACK REMEMBERS WHOSE IT WAS: the inspect pane's THEIRS. A sack
        // good never lands in the Kit (its count is the sack's), so there is
        // nothing to mark for it.
        kit_.markStolen(items_.indexOf(itemId), 1);
    }
    if (!theirs) {
        out.line = "TAKEN - " + name + ". " + dramsWord(drams) + ". " + loadWord() + ".";
        return out;
    }
    // SOMEBODY'S. The same three clauses a hand in a purse is judged by, and
    // the same four things it moves: the ward's tally, the heat the Watch
    // heard, the roofs' standing and, through the mirror, the garrison's.
    // The stance never decides whether this is a crime -- only who noticed.
    out.seen = witnessCount(kPlayerActorId) > 0;
    noteCrimeUnderPersona(Crime::Lift, out.seen, kPlayerActorId);
    if (out.seen) {
        spreadWitness(kPlayerActorId, Deed::Robbed);
        reportOffence(Offence::Stole);
    }
    out.line = "TAKEN - " + name + ". THEIRS" + (out.seen ? ", AND SEEN. " : ". NOBODY SAW. ") +
               loadWord() + ".";
    return out;
}

Tavern::StealResult Tavern::dropItem(std::int32_t index) {
    StealResult out;
    const ItemDef* item = items_.at(index);
    if (item == nullptr || !playerKnown_) {
        out.result = ServiceResult::Refused;
        out.line = "NOTHING TO DROP.";
        return out;
    }
    if (!item->contraband.empty() || index == picksItem_ || index == baleItem_) {
        // The sack is the Watch's business and the bale is the snug's: neither
        // is put down on a tile by this verb. handleBale puts a bale back.
        out.result = ServiceResult::Refused;
        out.line = "THAT STAYS ON YOU.";
        return out;
    }
    if (kit_.count(index) <= 0) {
        out.result = ServiceResult::Refused;
        out.line = "NOTHING TO DROP.";
        return out;
    }
    const bool wasHand = kit_.worn(ItemSlot::Hand) == index && kit_.count(index) == 1;
    kit_.take(index, 1);
    if (wasHand) {
        // The hand goes back to fists, whatever the legacy byte last said.
        playerWeapon_ = Weapon::Fists;
    }
    putOnGround(index, 1, false);
    out.result = ServiceResult::Served;
    out.line = "DROPPED - " + item->name + ".";
    return out;
}

Tavern::StealResult Tavern::wearItem(std::int32_t index) {
    StealResult out;
    const ItemDef* item = items_.at(index);
    if (item == nullptr || kit_.count(index) <= 0) {
        out.result = ServiceResult::Refused;
        out.line = "NOTHING TO WEAR.";
        return out;
    }
    if (item->slot == ItemSlot::None || item->fixed) {
        out.result = ServiceResult::Refused;
        out.line = "THE " + item->name + " IS NOT WORN.";
        return out;
    }
    if (kit_.isWorn(index)) {
        kit_.bare(item->slot);
        if (item->slot == ItemSlot::Hand) {
            playerWeapon_ = Weapon::Fists;
        }
        out.result = ServiceResult::Served;
        out.line = item->name + " - OFF.";
        return out;
    }
    // PHASE 9, THE TWO-HAND RULE: what the press takes off besides the
    // slot's own occupant -- the shield a two-handed row bares, or the
    // two-handed row a shield bares out of the hand -- named on the row, so
    // the player hears the shield come off instead of finding it gone.
    std::vector<std::string> alsoOff;
    for (const ItemSlot slot : kit_.wouldBare(items_, index)) {
        if (slot == item->slot) {
            continue;
        }
        if (const ItemDef* off = items_.at(kit_.worn(slot)); off != nullptr) {
            alsoOff.push_back(off->name);
        }
    }
    const bool handWasWorn = kit_.worn(ItemSlot::Hand) >= 0;
    kit_.wear(items_, index);
    if (item->slot == ItemSlot::Hand || (handWasWorn && kit_.worn(ItemSlot::Hand) < 0)) {
        // The Kit is the source now; the legacy byte falls back to fists so
        // baring the hand later reads as fists and not as an old grant. The
        // same when a shield took a two-handed row out of the hand.
        playerWeapon_ = Weapon::Fists;
    }
    out.result = ServiceResult::Served;
    out.line = item->slot == ItemSlot::Hand ? "IN HAND - " + itemSheetLine(*item) + "."
                                            : item->name + " - ON.";
    for (const std::string& name : alsoOff) {
        out.line += " " + name + " - OFF.";
    }
    return out;
}

Tavern::StealResult Tavern::useItem(std::int32_t index) {
    StealResult out;
    const ItemDef* item = items_.at(index);
    if (item == nullptr || kit_.count(index) <= 0) {
        out.result = ServiceResult::Refused;
        out.line = "NOTHING TO USE.";
        return out;
    }
    if (item->effects.empty()) {
        out.result = ServiceResult::Refused;
        out.line = "THE " + item->name + " HAS NO USE.";
        return out;
    }
    // A mend on a whole body would spend the unit for nothing, and the line
    // would be a success toast over a no-op (playerCastEquipped's own rule
    // about not charging for a result nothing reads). Anything else a use
    // can do -- a harm, a held tuning -- always lands.
    bool lands = false;
    for (const ItemEffect& effect : item->effects) {
        lands = lands || effect.kind == ItemEffectKind::Attribute || effect.magnitude < 0 ||
                playerHp_ < playerHpMax_;
    }
    if (!lands) {
        out.result = ServiceResult::Refused;
        out.line = "YOU ARE WELL ALREADY.";
        return out;
    }
    kit_.take(index, 1);
    for (const ItemEffect& effect : item->effects) {
        if (effect.kind == ItemEffectKind::Vitality) {
            applySpellDose(-1, effect.magnitude);
            continue;
        }
        // A held tuning: replaced whole on a second use (clock reset, never
        // stacked against itself), the recast rule, keyed by the item's id.
        for (std::size_t i = 0; i < heldEffects_.size();) {
            if (heldEffects_[i].kind == HoldKind::Attribute &&
                heldEffects_[i].spellId == item->id &&
                heldEffects_[i].attribute == effect.attribute) {
                heldEffects_.erase(heldEffects_.begin() + static_cast<std::ptrdiff_t>(i));
            } else {
                ++i;
            }
        }
        ActiveHold hold;
        hold.spellId = item->id;
        hold.attribute = effect.attribute;
        hold.magnitude = effect.magnitude;
        hold.expiresAt = elapsed_ + effect.seconds;
        heldEffects_.push_back(std::move(hold));
        applyHeldEffects();
    }
    out.result = ServiceResult::Served;
    out.line = (item->useDone.empty() ? std::string("USED") : item->useDone) + " - " + item->name +
               ". " + itemEffectLine(*item) + ".";
    return out;
}

void Tavern::bareSlot(ItemSlot slot) noexcept {
    kit_.bare(slot);
    if (slot == ItemSlot::Hand) {
        playerWeapon_ = Weapon::Fists;
    }
}

const Actor* Tavern::corpseInReach() const noexcept {
    if (!playerKnown_) {
        return nullptr;
    }
    return corpseInReachOf(playerX_, playerY_, playerBand_);
}

const Actor* Tavern::corpseInReachOf(std::int32_t xQ8, std::int32_t yQ8,
                                     std::int32_t band) const noexcept {
    const Actor* best = nullptr;
    std::int32_t bestDistance = 0;
    for (const Actor& actor : actors_) {
        if (!actor.present() || actor.activity() != Activity::Dead || actor.band() != band) {
            continue;
        }
        const std::int32_t distance = actor.distanceTo(xQ8, yQ8);
        if (distance > kReachQ8) {
            continue;
        }
        if (best == nullptr || distance < bestDistance) {
            best = &actor;
            bestDistance = distance;
        }
    }
    return best;
}

const CorpseKit* Tavern::corpseKitFor(const Actor& actor) const noexcept {
    if (const CorpseKit* named = items_.carriedBy(actor.name()); named != nullptr) {
        return named;
    }
    return items_.carriedBy(actorRoleName(actor.role()));
}

std::uint32_t Tavern::corpseTaken(std::int32_t actorId) const noexcept {
    for (const CorpseLoot& loot : corpseLoot_) {
        if (loot.actorId == actorId) {
            return loot.takenMask;
        }
    }
    return 0;
}

std::vector<Tavern::CorpseRow> Tavern::corpseRows(std::int32_t actorId) const {
    std::vector<CorpseRow> rows;
    const Actor* actor = actorById(actorId);
    if (actor == nullptr || actor->activity() != Activity::Dead) {
        return rows;
    }
    const CorpseKit* kit = corpseKitFor(*actor);
    const std::uint32_t taken = corpseTaken(actorId);
    for (std::size_t i = 0; kit != nullptr && i < kit->items.size() && i < 32; ++i) {
        if ((taken & (1U << i)) != 0) {
            continue;
        }
        const std::int32_t index = items_.indexOf(kit->items[i]);
        if (index < 0) {
            continue;
        }
        CorpseRow row;
        row.item = index;
        row.kitRow = static_cast<std::int32_t>(i);
        rows.push_back(row);
    }
    // PHASE 15+ (A3): then what was put on him, a row per unit, in the order
    // it was put there.
    for (std::size_t s = 0; s < corpseStash_.size(); ++s) {
        const CorpseStash& stack = corpseStash_[s];
        if (stack.actorId != actorId || items_.at(stack.item) == nullptr) {
            continue;
        }
        for (std::int32_t n = 0; n < stack.count; ++n) {
            CorpseRow row;
            row.item = stack.item;
            row.kitRow = kCorpseStashRow + static_cast<std::int32_t>(s);
            rows.push_back(row);
        }
    }
    return rows;
}

Tavern::StealResult Tavern::putOnCorpse(std::int32_t actorId, std::int32_t index) {
    StealResult out;
    out.result = ServiceResult::Refused;
    const Actor* actor = actorById(actorId);
    const ItemDef* item = items_.at(index);
    if (actor == nullptr || actor->activity() != Activity::Dead) {
        out.result = ServiceResult::TooFar;
        out.line = "NOBODY THERE.";
        return out;
    }
    if (item == nullptr || kit_.count(index) <= 0) {
        out.line = "NOTHING TO PUT THERE.";
        return out;
    }
    if (!item->contraband.empty() || index == picksItem_ || index == baleItem_ || item->fixed) {
        // dropItem's own rule: the sack, the picks and the bale stay on you.
        out.line = "THAT STAYS ON YOU.";
        return out;
    }
    if (kit_.isWorn(index) && kit_.count(index) <= 1) {
        out.line = "YOU'RE WEARING IT. TAKE IT OFF FIRST.";
        return out;
    }
    // Which unit goes: the clean ones leave first (Kit::take's own rule), so
    // a THEIRS unit only goes in when it's all you've got of the thing.
    const std::int32_t stolenBefore = kit_.stolen(index);
    if (kit_.take(index, 1) != 1) {
        out.line = "NOTHING TO PUT THERE.";
        return out;
    }
    const bool theirs = kit_.stolen(index) < stolenBefore;
    out.result = ServiceResult::Served;
    out.line = "PUT BACK - " + item->name + ". " + loadWord() + ".";
    // BACK WHERE IT CAME FROM: a clean unit of a thing this body's kit
    // carried, and that row's been taken -- the bit clears, and it's in its
    // authored place again.
    if (!theirs) {
        const CorpseKit* kit = corpseKitFor(*actor);
        for (CorpseLoot& loot : corpseLoot_) {
            if (loot.actorId != actorId || kit == nullptr) {
                continue;
            }
            for (std::size_t i = 0; i < kit->items.size() && i < 32; ++i) {
                const std::uint32_t bit = 1U << static_cast<std::uint32_t>(i);
                if ((loot.takenMask & bit) != 0 && kit->items[i] == item->id) {
                    loot.takenMask &= ~bit;
                    return out;
                }
            }
        }
    }
    // Otherwise it's on the body as itself: onto its stack, or a new one.
    for (CorpseStash& stack : corpseStash_) {
        if (stack.actorId == actorId && stack.item == index) {
            stack.count += 1;
            stack.stolen += theirs ? 1 : 0;
            return out;
        }
    }
    CorpseStash stack;
    stack.actorId = actorId;
    stack.item = index;
    stack.count = 1;
    stack.stolen = theirs ? 1 : 0;
    corpseStash_.push_back(stack);
    return out;
}

Tavern::StealResult Tavern::takeFromCorpse(std::int32_t actorId, std::int32_t kitRow) {
    StealResult out;
    const Actor* actor = actorById(actorId);
    const CorpseKit* kit = actor != nullptr ? corpseKitFor(*actor) : nullptr;
    if (actor != nullptr && actor->activity() == Activity::Dead && kitRow >= kCorpseStashRow) {
        // PHASE 15+ (A3): one of the things put on him.
        const auto s = static_cast<std::size_t>(kitRow - kCorpseStashRow);
        if (s >= corpseStash_.size() || corpseStash_[s].actorId != actorId ||
            corpseStash_[s].count <= 0) {
            out.result = ServiceResult::TooFar;
            out.line = "NOTHING THERE.";
            return out;
        }
        CorpseStash& stack = corpseStash_[s];
        const ItemDef* item = items_.at(stack.item);
        if (item == nullptr) {
            out.result = ServiceResult::TooFar;
            out.line = "NOTHING THERE.";
            return out;
        }
        if (loadRefuses(item->drams)) {
            out.result = ServiceResult::Refused;
            out.line = "TOO MUCH ON YOU ALREADY. " + std::to_string(loadDrams()) + " OF " +
                       std::to_string(loadBudget()) + " DRAMS.";
            return out;
        }
        if (!giveItem(item->id, 1)) {
            out.result = ServiceResult::Refused;
            out.line = "THE SACK IS FULL.";
            return out;
        }
        // The clean ones come back first; a THEIRS one comes back THEIRS.
        if (stack.count <= stack.stolen) {
            kit_.markStolen(stack.item, 1);
            stack.stolen -= 1;
        }
        // An emptied stack keeps its place (count 0, listed as nothing): a
        // list a caller read before this take still names the right rows.
        stack.count -= 1;
        out.result = ServiceResult::Served;
        out.line = "TAKEN - " + item->name + ". " + dramsWord(item->drams) + ". " + loadWord() + ".";
        return out;
    }
    if (actor == nullptr || actor->activity() != Activity::Dead || kit == nullptr || kitRow < 0 ||
        static_cast<std::size_t>(kitRow) >= kit->items.size() || kitRow >= 32) {
        out.result = ServiceResult::TooFar;
        out.line = "NOTHING THERE.";
        return out;
    }
    const std::uint32_t bit = 1U << static_cast<std::uint32_t>(kitRow);
    if ((corpseTaken(actorId) & bit) != 0) {
        out.result = ServiceResult::OutOfStock;
        out.line = "ALREADY TAKEN.";
        return out;
    }
    const ItemDef* item = items_.find(kit->items[static_cast<std::size_t>(kitRow)]);
    if (item == nullptr) {
        out.result = ServiceResult::TooFar;
        out.line = "NOTHING THERE.";
        return out;
    }
    if (loadRefuses(item->drams)) {
        out.result = ServiceResult::Refused;
        out.line = "TOO MUCH ON YOU ALREADY. " + std::to_string(loadDrams()) + " OF " +
                   std::to_string(loadBudget()) + " DRAMS.";
        return out;
    }
    if (!giveItem(item->id, 1)) {
        out.result = ServiceResult::Refused;
        out.line = "THE SACK IS FULL.";
        return out;
    }
    bool found = false;
    for (CorpseLoot& loot : corpseLoot_) {
        if (loot.actorId == actorId) {
            loot.takenMask |= bit;
            found = true;
            break;
        }
    }
    if (!found) {
        CorpseLoot loot;
        loot.actorId = actorId;
        loot.takenMask = bit;
        corpseLoot_.push_back(loot);
    }
    out.result = ServiceResult::Served;
    out.line = "TAKEN - " + item->name + ". " + dramsWord(item->drams) + ". " + loadWord() + ".";
    return out;
}

void Tavern::hash_into(HashSink& sink) const {
    // Dense index order, which is id order: actors_ is never reordered.
    sink.put_int(static_cast<std::uint32_t>(actors_.size()));
    for (const Actor& actor : actors_) {
        actor.hashInto(sink);
    }
    sink.put_int(static_cast<std::uint32_t>(timeOfDay_));
    sink.put_int(static_cast<std::uint32_t>(playerX_));
    sink.put_int(static_cast<std::uint32_t>(playerY_));
    sink.put_int(static_cast<std::uint32_t>(playerBand_));
    sink.put_byte(playerKnown_ ? 1U : 0U);
    sink.put_byte(static_cast<std::uint32_t>(playerWeapon_));
    sink.put_byte(static_cast<std::uint32_t>(playerIntent_));
    sink.put_int(static_cast<std::uint32_t>(playerHp_));
    sink.put_byte(playerFloored_ ? 1U : 0U);
    sink.put_int(static_cast<std::uint32_t>(playerCoin_));
    sink.put_int(static_cast<std::uint32_t>(playerDrinks_));
    sink.put_int(static_cast<std::uint32_t>(playerActionSeq_));
    sink.put_int(static_cast<std::uint32_t>(shoveX_));
    sink.put_int(static_cast<std::uint32_t>(shoveY_));
    sink.put_int(static_cast<std::uint32_t>(drinkStock_));
    sink.put_int(static_cast<std::uint32_t>(rentedRoom_));
    sink.put_byte(static_cast<std::uint32_t>(standing_));
    sink.put_int(static_cast<std::uint32_t>(offences_));
    sink.put_int(static_cast<std::uint32_t>(warningsGiven_));
    sink.put_int(static_cast<std::uint32_t>(timesEjected_));
    sink.put_long(static_cast<std::uint64_t>(warnedAtTick_));
    sink.put_long(static_cast<std::uint64_t>(barredUntilTick_));
    sink.put_int(static_cast<std::uint32_t>(respondingBouncerId_));
    sink.put_byte(static_cast<std::uint32_t>(escalation_));
    sink.put_byte(escalationSeen_ ? 1U : 0U);
    sink.put_int(static_cast<std::uint32_t>(brawlers_.size()));
    for (const std::int32_t id : brawlers_) {
        sink.put_int(static_cast<std::uint32_t>(id));
    }
    // S3: everything anybody remembers about the player, the skills they have
    // earned, and whatever price is on the table. All of it is simulation
    // state, so all of it is in the hash -- a relationship the twin-run gate
    // could not see would be a relationship the gate does not protect.
    sink.put_int(static_cast<std::uint32_t>(negotiatedDrink_));
    sink.put_int(static_cast<std::uint32_t>(negotiatedRoom_));
    sink.put_int(static_cast<std::uint32_t>(talkingToId_));
    // S5: which boxes have been emptied, whether the body was inside the walls
    // on the last step, and how long this room has been running.
    sink.put_int(static_cast<std::uint32_t>(crackedBoxes_));
    sink.put_int(static_cast<std::uint32_t>(balesInSnug_));
    // S6: the highest the player has been. It decides whether the next landing
    // is a roof-run or a lap of the lead, so it is state and not a readout.
    sink.put_int(static_cast<std::uint32_t>(highestBand_));
    // S6: tonight's cargo, which rats are gone, and where a watchman is in the
    // business of taking you. All of it decides what happens next, so all of it
    // is state the twin-run gate compares.
    for (const Contraband good : baleGoods_) {
        sink.put_byte(static_cast<std::uint32_t>(good));
    }
    sink.put_int(static_cast<std::uint32_t>(scalpedVermin_));
    // S9: how the body is carrying itself, what it is doing to the air, and
    // every lock in the building. All of it decides whether a crime is
    // witnessed or an act is possible at all, so all of it is state the
    // twin-run gate compares -- a jammed lock in particular is permanent world
    // change and a hash that could not see it would not protect it.
    stealth_.hashInto(sink);
    picking_.hashInto(sink);
    sink.put_int(static_cast<std::uint32_t>(pickingRoom_));
    sink.put_int(static_cast<std::uint32_t>(picks_));
    sink.put_int(static_cast<std::uint32_t>(openedLocks_));
    sink.put_int(static_cast<std::uint32_t>(jammedLocks_));
    sink.put_int(static_cast<std::uint32_t>(forcedLocks_));
    sink.put_byte(static_cast<std::uint32_t>(watchStance_));
    sink.put_byte(static_cast<std::uint32_t>(watchCause_));
    sink.put_int(static_cast<std::uint32_t>(watchmanId_));
    sink.put_long(static_cast<std::uint64_t>(noticedAtTick_));
    sink.put_int(static_cast<std::uint32_t>(startedAt_));
    sink.put_byte(arrestRelease_ ? 1U : 0U);
    sink.put_byte(wasInside_ ? 1U : 0U);
    sink.put_long(static_cast<std::uint64_t>(elapsed_));
    // S8: everybody who has ever put the player on the floor, and everything
    // the ward gave them for it. A rung, a founded house and a charge on the
    // roll are the most permanent state this build has; state the twin-run gate
    // cannot see is state the gate does not protect.
    sink.put_int(static_cast<std::uint32_t>(lastBlowBy_));
    sink.put_byte(defeatRelease_ ? 1U : 0U);
    // FIRST-PERSON COMBAT (S13). The held guard and its tally, the equipped
    // crafting, the cast recovery clock, and every trickle still delivering.
    // All of it decides what the next blow or the next second does, so all of
    // it is state the twin-run gate compares. DELIBERATE STRUCTURE CHANGE to
    // the live Tavern hash, stated here rather than discovered: the pinned
    // codec goldens (test_world_hash.cpp) hash fixed byte specs, not this
    // struct, so nothing is re-derived -- the twin-run and cross-toolchain
    // gates compare live runs of THIS shape against itself.
    sink.put_byte(playerBlocking_ ? 1U : 0U);
    sink.put_int(static_cast<std::uint32_t>(blowsBlocked_));
    // ACTION-COMBAT BUILD: the swing machine, the facing it casts along, and
    // the deference bit. The charge tier decides what the next release does,
    // the recovery lockout whether a press is heard, the yaw who a swing hits,
    // and the deference bit what the Watch does -- state the twin-run gate
    // compares or does not protect. This is the ONE declared tavern-baseline
    // move (with the per-actor swing cadence hashed in Actor::hashInto); the
    // population baseline never reaches this code.
    sink.put_int(static_cast<std::uint32_t>(playerYaw_));
    sink.put_byte(static_cast<std::uint32_t>(combatState_));
    sink.put_int(static_cast<std::uint32_t>(chargeSteps_));
    sink.put_int(static_cast<std::uint32_t>(recoverySteps_));
    sink.put_byte(sightlineFlag_ ? 1U : 0U);
    sink.put_byte(playerPresentsAsWielder_ ? 1U : 0U);
    // STANCE & ROOM BUILD: fighting mode and its lull countdown, hashed the way
    // stealth's stance_ is (stealth.cpp) and for the same reason -- the bit is
    // what the room, the street and the Watch react to, and the countdown
    // decides the step it flips back. DECLARED tavern/gate-workload baseline
    // move (the first half of one move; the Watch & Rhythm lane lands the
    // second half and re-blesses the number ONCE). The population baseline
    // never reaches this code.
    sink.put_byte(handsUp_ ? 1U : 0U);
    sink.put_int(static_cast<std::uint32_t>(lowerTimer_));
    // WATCH & RHYTHM BUILD: the player's recoil and block-stagger clocks --
    // each gates the next press and the next softening. The SECOND HALF of
    // the one declared tavern/gate-workload baseline move (stance +
    // room-fights-back + watch-violence + rhythm), re-blessed ONCE at this
    // lane's landing; see DECISIONS.md. The population baseline never
    // reaches this code.
    sink.put_int(static_cast<std::uint32_t>(recoilSteps_));
    sink.put_int(static_cast<std::uint32_t>(blockStaggerSteps_));
    sink.put_int(static_cast<std::uint32_t>(equippedSpellId_.size()));
    for (const char character : equippedSpellId_) {
        sink.put_byte(static_cast<std::uint32_t>(static_cast<unsigned char>(character)));
    }
    sink.put_long(static_cast<std::uint64_t>(castCoolUntil_));
    sink.put_int(static_cast<std::uint32_t>(trickles_.size()));
    for (const SpellTrickle& trickle : trickles_) {
        sink.put_int(static_cast<std::uint32_t>(trickle.targetId));
        sink.put_int(static_cast<std::uint32_t>(trickle.magnitude));
        sink.put_int(static_cast<std::uint32_t>(trickle.dosesLeft));
        sink.put_int(static_cast<std::uint32_t>(trickle.cadenceLeft));
    }
    // SPELLS BUILD: the quick bar's ten slot contents, right beside the
    // equipped crafting they exist to re-point. Which crafting a number key
    // readies decides what the next cast does, so it is state the twin-run
    // gate compares. DELIBERATE STRUCTURE CHANGE to the live Tavern hash,
    // exactly the S13 shape above: the pinned codec goldens hash fixed byte
    // specs, not this struct, and the live gates compare THIS shape against
    // itself.
    for (const std::string& slotId : quickSlotIds_) {
        sink.put_int(static_cast<std::uint32_t>(slotId.size()));
        for (const char character : slotId) {
            sink.put_byte(static_cast<std::uint32_t>(static_cast<unsigned char>(character)));
        }
    }
    // FATIGUE BUILD: the sheet and the wind. The four attributes decide what
    // every punch, gait, climb cost and cast is worth from this run on, and
    // the pool (current, max, winded) decides whether the next sprint step is
    // even taken -- state the twin-run gate compares or does not protect.
    // DELIBERATE STRUCTURE CHANGE to the live Tavern hash, the S13 shape: the
    // pinned codec goldens (test_world_hash.cpp) hash fixed byte specs, not
    // this struct, the baked-map world hash never reaches this code, and the
    // live twin-run/cross-toolchain gates compare THIS shape against itself.
    playerAttributes_.hashInto(sink);
    fatigue_.hashInto(sink);
    // PHASE 15+ LANE C: where you came from and today's gift. ZERO BYTES for
    // an unset origin -- every twin workload and both quick starts -- so the
    // baselines cannot move (sim/omen.hpp's identity rule).
    if (origin_.active()) {
        origin_.hashInto(sink);
    }
    // HELD-EFFECTS BUILD: every live hold -- which crafting laid it, which
    // string it tunes, by how much, and the tick it lapses on. A live tuning
    // is read by every attribute reader in the game, so two runs that
    // disagreed about one would be two different games. DELIBERATE STRUCTURE
    // CHANGE to the live Tavern hash, the S13 shape: the pinned codec goldens
    // (test_world_hash.cpp) hash fixed byte specs, not this struct, the
    // baked-map world hash never reaches this code, and the live twin-run and
    // cross-toolchain gates compare THIS shape against itself.
    sink.put_int(static_cast<std::uint32_t>(heldEffects_.size()));
    bool hasNonAttrHold = false;
    for (const ActiveHold& hold : heldEffects_) {
        sink.put_int(static_cast<std::uint32_t>(hold.spellId.size()));
        for (const char character : hold.spellId) {
            sink.put_byte(static_cast<std::uint32_t>(static_cast<unsigned char>(character)));
        }
        sink.put_byte(static_cast<std::uint32_t>(hold.attribute));
        sink.put_int(static_cast<std::uint32_t>(hold.magnitude));
        sink.put_long(static_cast<std::uint64_t>(hold.expiresAt));
        if (hold.kind != HoldKind::Attribute) {
            hasNonAttrHold = true;
        }
    }
    // PHASE 11 (R4/B5): conditional tagged tails matching the Phase 8 pattern.
    // Non-attribute holds (Light), launched/in-flight bolts, and Calm/Frenzy
    // morale holds fold into the world hash ONLY when present so the zero-cast
    // tavern gate workload keeps its Phase 10 baseline hash unchanged.
    if (hasNonAttrHold) {
        sink.put_int(0x484C4431U);  // "HLD1"
        for (const ActiveHold& hold : heldEffects_) {
            sink.put_byte(static_cast<std::uint32_t>(hold.kind));
        }
    }
    if (nextBoltId_ != 1 || !bolts_.empty() || !moraleHolds_.empty()) {
        sink.put_int(0x53503131U);  // "SP11"
        sink.put_int(static_cast<std::uint32_t>(nextBoltId_));
        sink.put_int(static_cast<std::uint32_t>(bolts_.size()));
        for (const SpellBolt& bolt : bolts_) {
            sink.put_int(static_cast<std::uint32_t>(bolt.id));
            sink.put_int(static_cast<std::uint32_t>(bolt.xQ8));
            sink.put_int(static_cast<std::uint32_t>(bolt.yQ8));
            sink.put_int(static_cast<std::uint32_t>(bolt.band));
            sink.put_int(static_cast<std::uint32_t>(bolt.vxQ8));
            sink.put_int(static_cast<std::uint32_t>(bolt.vyQ8));
            sink.put_int(static_cast<std::uint32_t>(bolt.rangeLeftQ8));
            sink.put_int(static_cast<std::uint32_t>(bolt.spellId.size()));
            for (const char character : bolt.spellId) {
                sink.put_byte(static_cast<std::uint32_t>(static_cast<unsigned char>(character)));
            }
            sink.put_int(static_cast<std::uint32_t>(bolt.components.size()));
            for (const SpellComponent& c : bolt.components) {
                sink.put_byte(static_cast<std::uint32_t>(effectKindOf(c.effect)));
                sink.put_byte(static_cast<std::uint32_t>(effectModeOf(c.mode)));
                sink.put_int(static_cast<std::uint32_t>(c.magnitude));
                sink.put_int(static_cast<std::uint32_t>(c.durationTicks));
            }
            sink.put_byte(bolt.fromPlayer ? 1U : 0U);
        }
        sink.put_int(static_cast<std::uint32_t>(moraleHolds_.size()));
        for (const MoraleHold& hold : moraleHolds_) {
            sink.put_int(static_cast<std::uint32_t>(hold.actorId));
            sink.put_int(static_cast<std::uint32_t>(hold.offset));
            sink.put_long(static_cast<std::uint64_t>(hold.expiresAt));
        }
    }
    // KIT BUILD: what is on the body (every count, every worn row), what is
    // on the floor (the stands less what was taken, plus what was dropped),
    // what has been taken off the dead, and the blows the kit has turned.
    // What is on the body decides what the next blow does and how fast the
    // legs go; what is on the floor decides what the next TAKE picks up --
    // state the twin-run gate compares or does not protect. THE ONE DECLARED
    // tavern/gate-workload baseline move of the Kit build, the S13 shape
    // (the pinned codec goldens hash fixed byte specs, not this struct; the
    // live gates compare THIS shape against itself); re-blessed ONCE at the
    // lane's landing. The population baseline never reaches this code.
    kit_.hashInto(sink, items_.baseRows());
    shopStock_.hashInto(sink);
    sink.put_int(static_cast<std::uint32_t>(ground_.size()));
    for (const GroundItem& entry : ground_) {
        sink.put_int(static_cast<std::uint32_t>(entry.x));
        sink.put_int(static_cast<std::uint32_t>(entry.y));
        sink.put_int(static_cast<std::uint32_t>(entry.band));
        sink.put_int(static_cast<std::uint32_t>(entry.item));
        sink.put_int(static_cast<std::uint32_t>(entry.count));
        sink.put_byte(entry.owned ? 1U : 0U);
    }
    sink.put_int(static_cast<std::uint32_t>(corpseLoot_.size()));
    for (const CorpseLoot& loot : corpseLoot_) {
        sink.put_int(static_cast<std::uint32_t>(loot.actorId));
        sink.put_int(loot.takenMask);
    }
    sink.put_int(static_cast<std::uint32_t>(blowsTurned_));
    sink.put_int(static_cast<std::uint32_t>(lastTurned_));
    nemesis_.hashInto(sink);
    dialogue_.hashInto(sink);
    // PHASE 15 (Lane R): conditional "PRSN" tail -- writes zero bytes while
    // !persona_.active(), keeping the tavern twin baseline unmoved.
    persona_.hashInto(sink);
    // PHASE 15+ (Lane F): the difficulty dial, behind its own marker, and
    // ONLY when it is not zero -- the default game writes no bytes here, so
    // both twin baselines and every pinned hash stand.
    if (difficulty_ != 0) {
        sink.put_int(kDifficultyHashMarker);
        sink.put_int(static_cast<std::uint32_t>(difficulty_));
    }
    // PHASE 15+ (A3): what's been put on bodies, behind its own marker and
    // only once there is any -- the default game writes nothing here.
    if (!corpseStash_.empty()) {
        sink.put_int(kCorpseStashHashMarker);
        sink.put_int(static_cast<std::uint32_t>(corpseStash_.size()));
        for (const CorpseStash& stack : corpseStash_) {
            sink.put_int(static_cast<std::uint32_t>(stack.actorId));
            sink.put_int(static_cast<std::uint32_t>(stack.item));
            sink.put_int(static_cast<std::uint32_t>(stack.count));
            sink.put_int(static_cast<std::uint32_t>(stack.stolen));
        }
    }
}

// ---------------------------------------------------------------------------
// PHASE 15 (Lane R): the Ring of Illusion and core act-as
// ---------------------------------------------------------------------------

bool Tavern::wearingIllusionRing() const noexcept {
    if (guises_.ringId().empty()) {
        return false;
    }
    const std::int32_t ringIndex = items_.indexOf(guises_.ringId());
    if (ringIndex < 0) {
        return false;
    }
    return kit_.worn(ItemSlot::Trinket) == ringIndex;
}

bool Tavern::grantItem(std::string_view id, std::int32_t count) {
    const std::int32_t idx = items_.indexOf(id);
    if (idx < 0 || count <= 0) {
        return false;
    }
    kit_.add(idx, count);
    return true;
}

Guise Tavern::presentedGuise() const noexcept {
    if (!wearingIllusionRing()) {
        return Guise::None;
    }
    return persona_.presented();
}

bool Tavern::setGuise(Guise guise, std::string* line) {
    if (guise == Guise::None) {
        persona_.drop();
        if (line != nullptr) {
            *line = "YOU DROP THE FACE. BACK TO YOUR OWN.";
        }
        return true;
    }
    if (!wearingIllusionRing()) {
        if (line != nullptr) {
            *line = "PUT THE RING ON FIRST.";
        }
        return false;
    }
    const GuiseRow* row = guises_.row(guise);
    if (row == nullptr) {
        return false;
    }
    persona_.put(guise);
    if (line != nullptr) {
        *line = row->line;
    }
    return true;
}

StreetPosture Tavern::presentedPosture() const noexcept {
    const Guise guise = presentedGuise();
    if (guise == Guise::None) {
        return StreetPosture::None;
    }
    const GuiseRow* row = guises_.row(guise);
    return row != nullptr ? row->posture : StreetPosture::None;
}

bool Tavern::presentedFrisked() const noexcept {
    const Guise guise = presentedGuise();
    if (guise == Guise::None) {
        return true;
    }
    const GuiseRow* row = guises_.row(guise);
    return row != nullptr ? row->frisked : true;
}

bool Tavern::presentedWatchKin() const noexcept {
    const Guise guise = presentedGuise();
    if (guise == Guise::None) {
        return false;
    }
    const GuiseRow* row = guises_.row(guise);
    return row != nullptr && row->watchKin;
}

Seer Tavern::witnessSeer(std::int32_t exceptId) const noexcept {
    if (!playerKnown_) {
        return Seer::Stranger;
    }
    for (const Actor& actor : actors_) {
        if (actor.id() == exceptId) {
            continue;
        }
        if (noticeBy(actor).seen && actor.role() == ActorRole::PriestOfTheFlame) {
            return Seer::Priest;
        }
    }
    return Seer::Stranger;
}

void Tavern::recordGuiseBreak(GuiseBreak why) {
    if (why == GuiseBreak::None) {
        return;
    }
    persona_.breakIllusion();
    lastGuiseBreak_ = why;
    switch (why) {
        case GuiseBreak::Pierced:
            guiseBreakLine_ = guises_.pierceLine().empty()
                                  ? std::string("A PRIEST SEES STRAIGHT THROUGH THE RING.")
                                  : guises_.pierceLine();
            break;
        case GuiseBreak::Bench:
            guiseBreakLine_ = guises_.benchLine().empty()
                                  ? std::string("THE BENCH SEES THE MAN UNDER THE RING.")
                                  : guises_.benchLine();
            break;
        case GuiseBreak::OutOfCharacter:
            guiseBreakLine_ = guises_.breakLine().empty()
                                  ? std::string("THE FACE SLIPS. EVERYBODY SAW.")
                                  : guises_.breakLine();
            break;
        case GuiseBreak::None:
            break;
    }
}

void Tavern::noteCrimeUnderPersona(Crime crime, bool witnessed, std::int32_t exceptId) {
    const Guise guise = presentedGuise();
    if (guise == Guise::None || !witnessed) {
        // PHASE 15+ LANE C: the ECLIPSE's gift asks only about a seen act.
        dialogue_.noteCrime(crime, witnessed && !omenHushesWitness());
        return;
    }
    const Seer seer = witnessSeer(exceptId);
    const ActVerdict verdict = judgeAct(guise, guises_, guiseActOf(crime), true, seer);
    if (verdict.report == ActReport::Guise) {
        persona_.addHeat(guise, crimeHeat(crime));
        dialogue_.noteCrime(crime, false);
        return;
    }
    if (verdict.breaks != GuiseBreak::None) {
        recordGuiseBreak(verdict.breaks);
    }
    dialogue_.noteCrime(crime, !omenHushesWitness());
}

void Tavern::notePickUnderPersona(bool seen) {
    const Guise guise = presentedGuise();
    if (guise == Guise::None || !seen) {
        return;
    }
    const ActVerdict verdict =
        judgeAct(guise, guises_, GuiseAct::Pick, true, witnessSeer(kPlayerActorId));
    if (verdict.breaks != GuiseBreak::None) {
        recordGuiseBreak(verdict.breaks);
    }
}

void Tavern::noteStreetCrime(Crime crime, bool witnessed, Seer seer) {
    const Guise guise = presentedGuise();
    if (guise == Guise::None || !witnessed) {
        dialogue_.noteCrime(crime, witnessed && !omenHushesWitness());
        return;
    }
    const ActVerdict verdict = judgeAct(guise, guises_, guiseActOf(crime), true, seer);
    if (verdict.report == ActReport::Guise) {
        persona_.addHeat(guise, crimeHeat(crime));
        dialogue_.noteCrime(crime, false);
        return;
    }
    if (verdict.breaks != GuiseBreak::None) {
        recordGuiseBreak(verdict.breaks);
    }
    dialogue_.noteCrime(crime, !omenHushesWitness());
}

ActVerdict Tavern::noteStreetAct(GuiseAct act, std::int32_t heatDelta, bool witnessed, Seer seer) {
    const Guise guise = presentedGuise();
    const ActVerdict verdict = judgeAct(guise, guises_, act, witnessed, seer);
    if (verdict.report == ActReport::Guise) {
        if (heatDelta > 0) {
            persona_.addHeat(guise, heatDelta);
        }
        return verdict;
    }
    if (verdict.report == ActReport::True) {
        if (verdict.breaks != GuiseBreak::None) {
            recordGuiseBreak(verdict.breaks);
        }
        if (heatDelta > 0) {
            dialogue_.crimes().addHeat(heatDelta);
        }
    }
    return verdict;
}

bool Tavern::noteSeenActUnderPersona(GuiseAct act) {
    const Guise guise = presentedGuise();
    if (guise == Guise::None) {
        return false;
    }
    bool witnessed = false;
    Seer seer = Seer::Stranger;
    if (playerInside() || wardPeople_ == nullptr) {
        witnessed = witnessCount(kPlayerActorId) > 0;
        seer = witnessSeer(kPlayerActorId);
    } else {
        const std::int32_t px = q8_tile(playerX_);
        const std::int32_t py = q8_tile(playerY_);
        witnessed = wardPeople_->witnessesInSight(px, py, playerBand_, kWatchSightTiles, -1) > 0;
        seer = wardPeople_->seerInSight(px, py, playerBand_, kWatchSightTiles);
    }
    if (!witnessed) {
        return false;
    }
    const ActVerdict verdict = judgeAct(guise, guises_, act, true, seer);
    if (verdict.breaks == GuiseBreak::None) {
        return false;
    }
    recordGuiseBreak(verdict.breaks);
    return true;
}

std::string Tavern::takeGuiseBreakLine() {
    std::string out = std::move(guiseBreakLine_);
    guiseBreakLine_.clear();
    return out;
}

// ---------------------------------------------------------------------------
// PHASE 15+ LANE C: the omen's once-a-day gifts (sim/omen.hpp)
// ---------------------------------------------------------------------------

Omen Tavern::takeFiredOmen() noexcept {
    const Omen out = firedOmen_;
    firedOmen_ = Omen::None;
    return out;
}

bool Tavern::omenHushesWitness() {
    // A hanged man commits nothing; the gift is not spent on a corpse.
    if (dialogue_.crimes().executed() || !origin_.gift().spend(Omen::Eclipse, dayNumber())) {
        return false;
    }
    firedOmen_ = Omen::Eclipse;
    return true;
}

void Tavern::omenSparesPlayer() {
    if (playerHp_ > 0 || !origin_.gift().spend(Omen::OfferingNight, dayNumber())) {
        return;
    }
    playerHp_ = 1;
    firedOmen_ = Omen::OfferingNight;
}

void Tavern::omenRestoresWind() {
    if (!origin_.gift().spend(Omen::Almighty, dayNumber())) {
        return;
    }
    fatigue_.regen(fatigue_.maxFine());
    firedOmen_ = Omen::Almighty;
}

}  // namespace granadad::sim
