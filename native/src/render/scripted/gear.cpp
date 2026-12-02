// Scripted capture drivers: gear (OBLIVION-PLAN phase 9).
#include "scripted.hpp"

#include "granadad/render/stand_surfaces.hpp"

#include <array>
#include <span>

namespace granadad::render {

namespace {

// ---------------------------------------------------------------------------
// what the line wears
// ---------------------------------------------------------------------------

/// THE LINE'S PIECES, by raws id (items_gear.json, and the cutlass, the mace
/// and the boots items.json already held). Ids and never names: the names are
/// the screen's, and the screen is what the line reads back.
///
/// The three LOADOUTS the captures put side by side. LIGHT is a docker who
/// dressed for the weather and a blade; GUARD is a house's man on the door,
/// covered head to foot with a shield on the arm; HEAVY trades the shield and
/// the one-hander for a maul in both hands.
constexpr std::string_view kLightSet[] = {"wool_cap", "gambeson", "cutlass"};
constexpr std::string_view kGuardSet[] = {"iron_pot", "brigandine", "gauntlets",
                                          "mace",     "round_shield", "boots"};
constexpr std::string_view kHeavySet[] = {"iron_pot", "brigandine", "gauntlets", "maul"};
/// The whole line's extras over the light set: the two-hander it compares
/// and swings, the shield it takes up beside the cutlass (the buckler, the
/// lighter of the two, because the line carries the maul at the same time
/// and the load is the load), and the iron it takes Ox's blow on.
constexpr std::string_view kTwoHander = "maul";
/// The light set's piece the line's first take is photographed on.
constexpr std::string_view kFirstTake = "cutlass";
constexpr std::string_view kShield = "buckler";
constexpr std::string_view kHelmet = "iron_pot";
/// Every piece the whole line takes, for the hour the takes happen at.
constexpr std::string_view kLineSet[] = {"wool_cap", "gambeson", "cutlass",
                                         kTwoHander, kShield,    kHelmet};
/// What the line may put down to make room for the helmet: the pieces the
/// two-hander and the iron replace, oldest first.
constexpr std::string_view kLineSpare[] = {"cutlass", kShield, "wool_cap"};

/// THE STREET SPOT THE THREE LOADOUTS ARE PHOTOGRAPHED ON IS THE SPAWN: the
/// authored first-run stand on the Tarwalk (docks.hpp's kSpawnTile*, band and
/// yaw -- #79's measured opening shot, the street running away west, the
/// Gull's frontage on the left), at nine. It is where a plain held run stands
/// at --time=9, which is the BEFORE frame these loadouts are the after of
/// (--sheet=looks, --hands=sword), so a body dressed by the line looks down
/// the same street from the same spot. One tile, one yaw, one hour, the eye
/// level, the hands where a fresh body has them (down), the Menu down: the
/// frames differ by what is worn and nothing a capture chose.
constexpr std::int32_t kStreetSpotX = sim::docks::kSpawnTileX;
constexpr std::int32_t kStreetSpotY = sim::docks::kSpawnTileY;
constexpr std::int32_t kStreetSpotBand = sim::docks::kSpawnBand;
constexpr sim::Angle kStreetSpotYaw = sim::docks::kSpawnYaw;
constexpr int kLoadoutHour = 9;

/// THE GULL'S EVENING: a stand inside the walls looking down the taproom's
/// LONGEST OPEN FLOOR with the bar (or the hearth) in the view -- read off
/// the map at run time (taproomViews), the way the stands are read off the
/// ground list. A fixed tile facing the shelf wall a tile off gave the
/// --sheet=gear figure nowhere to stand (render3d's playerFigureSpot walks
/// the look ray 3.2-4.4 tiles out for open, visible floor), so the frame
/// asks for at least kTaproomMinRun tiles of it straight ahead.
constexpr std::int32_t kTaproomMinRun = 5;
constexpr int kTaproomHour = 20;

// ---------------------------------------------------------------------------
// reading the Kit
// ---------------------------------------------------------------------------

[[nodiscard]] std::string nameOf(const Session& session, std::string_view id) {
    const sim::ItemDef* def = session.tavern().items().find(id);
    return def != nullptr ? def->name : std::string{};
}

[[nodiscard]] bool carriedGear(const Session& session, std::string_view id) {
    const sim::Tavern& tavern = session.tavern();
    const std::int32_t index = tavern.items().indexOf(id);
    return index >= 0 && tavern.kit().count(index) > 0;
}

[[nodiscard]] bool wornGear(const Session& session, std::string_view id) {
    const sim::Tavern& tavern = session.tavern();
    const std::int32_t index = tavern.items().indexOf(id);
    return index >= 0 && tavern.kit().isWorn(index);
}

[[nodiscard]] bool hasLine(const std::vector<std::string>& lines, const std::string& prefix) {
    for (const std::string& line : lines) {
        if (line.rfind(prefix, 0) == 0) {
            return true;
        }
    }
    return false;
}

void noteAim(const char* key, const Session::InteractTarget& aim) {
    gGearNote += std::string(" ") + key + "=" + aim.verb +
                 (aim.subject.empty() ? "" : ":" + aim.subject) +
                 (aim.note.empty() ? "" : "/" + aim.note);
}

// ---------------------------------------------------------------------------
// the walk
// ---------------------------------------------------------------------------

/// WALKS TO A TILE THE WAY walkToTile DOES -- the room's own pathfinder, each
/// waypoint steered to with ordinary movement steps through ordinary
/// collision -- over a box that holds both ends. walkToTile's box
/// (kCaptureRegion) stops at y=61, the quay's wall line, and the gear's
/// sea-chest stands on the apron north of it (items_gear.json); a router whose
/// box does not hold an end refuses outright and leaves the greedy walker to
/// grind along the wall, in or out. The box is kCaptureRegion grown to two
/// tiles round each end, so every walk the capture box already routed routes
/// the same.
void walkToGear(Session& session, std::int32_t tileX, std::int32_t tileY) {
    const std::int32_t fromX = session.body().tileX();
    const std::int32_t fromY = session.body().tileY();
    sim::TileBox box = kCaptureRegion;
    box.x0 = std::min({box.x0, tileX - 2, fromX - 2});
    box.y0 = std::min({box.y0, tileY - 2, fromY - 2});
    box.x1 = std::max({box.x1, tileX + 2, fromX + 2});
    box.y1 = std::max({box.y1, tileY + 2, fromY + 2});
    sim::RegionPath router(session.tiles(), box);
    std::vector<sim::PathStep> route;
    const sim::PathStep from{fromX, fromY, session.body().band()};
    const sim::PathStep to{tileX, tileY, session.body().band()};
    if (router.find(from, to, route)) {
        for (const sim::PathStep& waypoint : route) {
            const std::int32_t wx = sim::q8_tile_centre(waypoint.x);
            const std::int32_t wy = sim::q8_tile_centre(waypoint.y);
            bool arrived = false;
            for (int guard = 0; guard < 120 && !arrived; ++guard) {
                arrived = stepToward(session, wx, wy);
            }
            if (!arrived) {
                break;
            }
        }
    }
    walkStraightTo(session, tileX, tileY);
}

// ---------------------------------------------------------------------------
// the stands
// ---------------------------------------------------------------------------

/// WHERE A PIECE LIES, read off the ground list at run time by its id -- the
/// stands are the raws' to place and to move, and a line that typed their
/// tiles would photograph the boards the day they moved. The nearest entry on
/// the body's band (Chebyshev, ties to the list's own order), or -1 when the
/// raws stand none.
[[nodiscard]] std::int32_t standFor(const Session& session, std::string_view id) {
    const sim::Tavern& tavern = session.tavern();
    const std::int32_t index = tavern.items().indexOf(id);
    if (index < 0) {
        return -1;
    }
    const std::vector<sim::GroundItem>& ground = tavern.groundItems();
    std::int32_t best = -1;
    std::int32_t bestDistance = 0;
    for (std::size_t i = 0; i < ground.size(); ++i) {
        const sim::GroundItem& entry = ground[i];
        if (entry.item != index || entry.count <= 0 || entry.band != session.body().band()) {
            continue;
        }
        const std::int32_t distance = std::max(std::abs(entry.x - session.body().tileX()),
                                               std::abs(entry.y - session.body().tileY()));
        if (best < 0 || distance < bestDistance) {
            best = static_cast<std::int32_t>(i);
            bestDistance = distance;
        }
    }
    return best;
}

/// PUTS A STAND'S THING UNDER THE CROSSHAIR the way a body does it: from a
/// tile beside it, the eye down on the boards (the kit line's stance, fifty
/// degrees -- see lookDownAtBoards for the geometry), then sixty, where the
/// reticle lands a tile ahead dead on the thing's own tile (the stands are a
/// packed grid, and fifty lands near the far edge of it); failing every
/// side, from the stand's own tile with the eye at the feet (the kit line's
/// coat). The reticle has to be ON a thing to name it
/// (Session::groundItemUnderReticle), so each stance is asked of the prompt
/// itself. True once it reads TAKE <NAME>; `aim` holds what it read.
[[nodiscard]] bool aimAtStand(Session& session, const sim::GroundItem& stand,
                              const std::string& name, Session::InteractTarget& aim) {
    constexpr std::int32_t kSides[5][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {0, 0}};
    for (const auto& side : kSides) {
        const std::int32_t sx = stand.x + side[0];
        const std::int32_t sy = stand.y + side[1];
        if (!session.tiles().standable(sx, sy, stand.band)) {
            continue;
        }
        const bool underfoot = side[0] == 0 && side[1] == 0;
        walkToGear(session, sx, sy);
        session.closeConversation();
        if (session.body().tileX() != sx || session.body().tileY() != sy) {
            continue;
        }
        if (!underfoot) {
            // standAtFacing's turn, after this file's own walk.
            facePlayerAndSync(session, sim::q8_tile_centre(stand.x), sim::q8_tile_centre(stand.y));
        }
        const int pitches[2] = {underfoot ? -85 : -50, underfoot ? -85 : -60};
        for (const int pitch : pitches) {
            session.body().setPitch(sim::angle_from_degrees(pitch));
            aim = session.interactTarget();
            if (aim.verb == "TAKE" && aim.subject == name) {
                return true;
            }
        }
        lookLevel(session);
    }
    return false;
}

/// PHASE 9 ROUND 4: THE FIRST TAKE IS SHOT AT A STANDING EYE, from the take's
/// full reach (two tiles, kReachQ8 Manhattan) on the street side of the
/// pitch, facing back across it to the awning -- so the frame is the
/// armourer's pitch with the prompt on a thing, and not the cobbles under
/// one from a tile off. Each stance a reach away is tried, the body set on
/// its tile's centre and turned to the thing, the eye let down from 27
/// degrees three at a time until the reticle names it (27 puts the reticle
/// just over the thing a reach away, the awning's roof still in frame).
/// False when no stance does; the caller falls back to aimAtStand's close
/// look.
[[nodiscard]] bool aimFromReach(Session& session, const sim::GroundItem& stand,
                                const std::string& name, Session::InteractTarget& aim) {
    // ROUND 5: WEST FIRST, from the open end of the pitch, looking east
    // down the trestles under the awning -- the stall seen the way a buyer
    // walks up to it, its posts off the lens on every turn (the street side
    // stood the eye against the awning's front post at --yaw=315); then the
    // street side, the diagonals a reach away, and east.
    constexpr std::int32_t kStances[6][2] = {{-2, 0}, {0, 2}, {-1, 1}, {1, 1}, {0, 1}, {2, 0}};
    for (const auto& at : kStances) {
        const std::int32_t sx = stand.x + at[0];
        const std::int32_t sy = stand.y + at[1];
        if (!session.tiles().standable(sx, sy, stand.band)) {
            continue;
        }
        walkToGear(session, sx, sy);
        session.closeConversation();
        if (session.body().tileX() != sx || session.body().tileY() != sy) {
            continue;
        }
        session.placeBodyAt(sx, sy, stand.band);
        facePlayerAndSync(session, sim::q8_tile_centre(stand.x), sim::q8_tile_centre(stand.y));
        // PHASE 9 ROUND 5: THE RETICLE ON THE THING ITSELF, not merely inside
        // the prompt's tolerance with the next stand's warhammer under it.
        // The pitch is the one that puts the eye's line through the middle of
        // the thing's drawn span (the raws' drawnCm, what the crosshair
        // measures), from the eye's height, a reach away.
        const sim::ItemDef* def = session.tavern().items().at(stand.item);
        const double midTiles =
            (def != nullptr ? 0.005 * static_cast<double>(def->drawnLoCm + def->drawnHiCm) : 0.1) +
            static_cast<double>(standSurfaceTop(stand.x, stand.y, stand.band));
        const double eye = static_cast<double>(sim::kEyeHeightTilesQ8) / 256.0;
        const double run = std::sqrt(static_cast<double>(at[0] * at[0] + at[1] * at[1]));
        const int onIt = -static_cast<int>(
            std::lround(std::atan2(eye - midTiles, run) * (180.0 / 3.14159265358979)));
        for (const int pitch : {onIt, onIt + 2, onIt - 2}) {
            session.body().setPitch(sim::angle_from_degrees(pitch));
            aim = session.interactTarget();
            if (aim.verb == "TAKE" && aim.subject == name) {
                gGearNote += " take-pitch=" + std::to_string(pitch);
                return true;
            }
        }
        lookLevel(session);
    }
    return false;
}

/// The crosshair on the nearest stand of `id`, through aimAtStand. Notes a
/// piece the raws stand nowhere, so a short run says which.
[[nodiscard]] bool aimAtGear(Session& session, std::string_view id,
                             Session::InteractTarget& aim) {
    const std::int32_t at = standFor(session, id);
    if (at < 0) {
        gGearNote += " nostand=" + std::string(id);
        return false;
    }
    // A copy: the walk to it steps the room, and the room owns the list.
    const sim::GroundItem stand = session.tavern().groundItems()[static_cast<std::size_t>(at)];
    return aimAtStand(session, stand, nameOf(session, id), aim);
}

/// MAKES ROOM FOR A TAKE through the pack's own X: puts down pieces the line
/// took and no longer wears, in the order given, until `drams` more fits
/// under the budget -- what a body at a sea-chest does with the blade it
/// just swapped for a better one. Never anything worn, never a piece not in
/// `spare`. TAKE refuses past the load with its own line, so a take that
/// would not fit is a beat the line loses for a reason it could have seen.
void makeRoom(Session& session, std::int32_t drams, std::span<const std::string_view> spare) {
    const sim::Tavern& tavern = session.tavern();
    for (const std::string_view id : spare) {
        if (tavern.loadDrams() + drams <= tavern.loadBudget()) {
            break;
        }
        if (!carriedGear(session, id) || wornGear(session, id)) {
            continue;
        }
        if (openPackRow(session, nameOf(session, id) + " ")) {
            session.dropHighlightedKitRow();
            gGearNote += " put-down=" + std::string(id);
        }
    }
    session.closeConversation();
}

/// TAKES ONE PIECE OFF ITS STAND: room made, the crosshair on it, E. True once
/// the Kit carries it (at once when it already did).
[[nodiscard]] bool takeGear(Session& session, std::string_view id,
                            std::span<const std::string_view> spare) {
    if (carriedGear(session, id)) {
        return true;
    }
    const sim::ItemDef* def = session.tavern().items().find(id);
    if (def == nullptr) {
        gGearNote += " noitem=" + std::string(id);
        return false;
    }
    makeRoom(session, def->drams, spare);
    Session::InteractTarget aim;
    if (aimAtGear(session, id, aim)) {
        session.interact();
    }
    lookLevel(session);
    const bool took = carriedGear(session, id);
    if (!took) {
        gGearNote += " missed=" + std::string(id);
    }
    return took;
}

/// THE HOUSE'S GOODS ARE LIFTED IN THE SMALL HOURS. When any stand the run
/// takes from is somebody's, the takes happen at four in the morning -- the
/// kit and pack lines' own hour for THEIRS, the house empty and nobody to
/// see -- so a capture of the gear is never a capture of a witnessed theft
/// and the Watch it would bring. Free stands are taken at the run's hour.
void enterTakeHour(Session& session, std::span<const std::string_view> ids) {
    bool owned = false;
    for (const std::string_view id : ids) {
        const std::int32_t at = standFor(session, id);
        if (at >= 0 && session.tavern().groundItems()[static_cast<std::size_t>(at)].owned) {
            owned = true;
        }
    }
    const int hour = session.timeOfDay() / 3600;
    if (!owned || (hour >= 1 && hour <= 5)) {
        return;
    }
    session.closeConversation();
    session.skipToHour(4);
    session.stepMany(sim::MoveInput{}, sim::kStepsPerSecond);
    gGearNote += " lifted-at=4";
}

/// WEARS a carried piece through the pack's own ENTER: the cursor walked onto
/// its carried row, the press. True once the Kit wears it.
[[nodiscard]] bool wearGear(Session& session, std::string_view id) {
    if (wornGear(session, id)) {
        return true;
    }
    if (!carriedGear(session, id)) {
        return false;
    }
    if (openPackRow(session, nameOf(session, id) + " ")) {
        session.chooseTopic(0);
    }
    return wornGear(session, id);
}

// ---------------------------------------------------------------------------
// the frames
// ---------------------------------------------------------------------------

/// STANDS THE BODY ON A FIXED SPOT for a frame that must compare with another
/// run's: walked there on its feet, then set on the tile's centre (the walker
/// stops within an eighth of a tile, and three loadouts photographed an
/// eighth apart do not compare -- placeBodyAt is every capture line's
/// staging), turned to a fixed yaw, the eye level, the Menu down, and the
/// clock put on the named hour. True when all of it held.
[[nodiscard]] bool standForFrame(Session& session, std::int32_t tileX, std::int32_t tileY,
                                 std::int32_t band, sim::Angle yaw, int hour) {
    session.closeConversation();
    lookLevel(session);
    walkToGear(session, tileX, tileY);
    session.closeConversation();
    if (session.body().tileX() != tileX || session.body().tileY() != tileY ||
        session.body().band() != band) {
        return false;
    }
    session.placeBodyAt(tileX, tileY, band);
    session.body().setYaw(yaw);
    lookLevel(session);
    if (hour >= 0) {
        session.skipToHour(hour);
    }
    session.stepMany(sim::MoveInput{}, 1);
    return session.body().tileX() == tileX && session.body().tileY() == tileY &&
           session.body().band() == band && session.body().yaw() == yaw &&
           !session.characterOpen() && (hour < 0 || session.timeOfDay() / 3600 == hour);
}

/// One way to look down the taproom: a stand, a cardinal facing, and how many
/// tiles of standable floor in sight run straight ahead of it.
struct TaproomView {
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t dx = 0;
    std::int32_t dy = 0;
    sim::Angle yaw = 0;
    std::int32_t run = 0;
    /// The bar's middle within kTaproomBarCone of the facing: the counter,
    /// its shelves and the man behind it stand square behind the figure.
    bool barBehind = false;
};

/// How far down the look ray the frame must be clear: the figure stands 3.2
/// to 4.4 tiles out (render3d's playerFigureSpot), so the ray is read from
/// the first tile ahead through the fourth.
constexpr std::int32_t kTaproomClearTiles = 4;
/// How near (Chebyshev, tiles) the near ray may pass a table's solid cell.
constexpr std::int32_t kTaproomTableBerth = 2;

/// Whether a point (tile centre, in tiles x2 so the bar's centre is whole)
/// sits within forty degrees of a facing from a stand -- in the frame's
/// middle, where the 90-degree view keeps it whatever the aspect.
[[nodiscard]] bool inViewOf(std::int32_t x, std::int32_t y, std::int32_t dx, std::int32_t dy,
                            std::int32_t px2, std::int32_t py2) {
    const std::int64_t vx = static_cast<std::int64_t>(px2) - (2 * x + 1);
    const std::int64_t vy = static_cast<std::int64_t>(py2) - (2 * y + 1);
    const std::int64_t dot = vx * dx + vy * dy;
    // cos(40 deg)^2 is 0.587: dot^2 >= 0.587 |v|^2, in hundredths.
    return dot > 0 && dot * dot * 100 >= 59 * (vx * vx + vy * vy);
}

/// The same test inside twenty-five degrees -- cos(25 deg)^2 is 0.821 -- for
/// the bar standing square behind the --sheet=gear figure rather than off at
/// the frame's side.
[[nodiscard]] bool squarelyAhead(std::int32_t x, std::int32_t y, std::int32_t dx,
                                 std::int32_t dy, std::int32_t px2, std::int32_t py2) {
    const std::int64_t vx = static_cast<std::int64_t>(px2) - (2 * x + 1);
    const std::int64_t vy = static_cast<std::int64_t>(py2) - (2 * y + 1);
    const std::int64_t dot = vx * dx + vy * dy;
    return dot > 0 && dot * dot * 100 >= 82 * (vx * vx + vy * vy);
}

/// Whether something on the ground (a stand's lantern on its barrel, a
/// dropped coat) lies on a tile -- the sim's ground list, the same entries the
/// rig draws a piece for.
[[nodiscard]] bool groundAt(const sim::Tavern& tavern, std::int32_t x, std::int32_t y,
                            std::int32_t band) {
    for (const sim::GroundItem& entry : tavern.groundItems()) {
        if (entry.x == x && entry.y == y && entry.band == band && entry.count > 0) {
            return true;
        }
    }
    return false;
}

/// Whether a roster body (a patron, the girl with the tray, the bouncer)
/// stands on one of the view's first kTaproomClearTiles tiles right now.
[[nodiscard]] bool bodyOnRay(const sim::Tavern& tavern, const TaproomView& view) {
    for (const sim::Actor& actor : tavern.actors()) {
        if (!actor.present() || actor.band() != sim::gull::kGroundBand) {
            continue;
        }
        for (std::int32_t k = 1; k <= kTaproomClearTiles; ++k) {
            if (actor.tileX() == view.x + view.dx * k && actor.tileY() == view.y + view.dy * k) {
                return true;
            }
        }
    }
    return false;
}

/// EVERY STAND IN THE GULL'S GROUND FLOOR AND EVERY CARDINAL FACING whose
/// look runs at least kTaproomMinRun tiles over standable floor the eye can
/// see, with the bar's middle or the hearth in view. From the frame: a view
/// down the longest run hugged the west wall (a third of the frame was
/// wall) and looked through a barrel. So the eye's own tile and the first
/// kTaproomClearTiles ahead must each have standable floor a whole tile to
/// BOTH sides of the ray (a tile and a half from the ray's centre: no jamb,
/// no wall, no table edge in the near frame), and nothing on the ground list
/// on those tiles or on the ray, and no table within kTaproomTableBerth of
/// the ray. The bar square behind first, then the longest run, ties to the
/// northmost, then westmost stand and N/E/S/W, so the choice is fixed per
/// map; the
/// roster is checked at the hour (bodyOnRay), not here.
[[nodiscard]] std::vector<TaproomView> taproomViews(const Session& session, bool strict) {
    namespace gull = sim::gull;
    const sim::TileQuery& tiles = session.tiles();
    const sim::Tavern& tavern = session.tavern();
    const std::int32_t band = gull::kGroundBand;
    constexpr std::int32_t kFacings[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
    constexpr sim::Angle kYaws[4] = {sim::kFacingNorth, sim::kFacingEast, sim::kFacingSouth,
                                     sim::kFacingWest};
    const std::int32_t barX2 = gull::kBarX0 + gull::kBarX1 + 1;
    const std::int32_t barY2 = 2 * gull::kBarY + 1;
    const std::int32_t hearthX2 = gull::kHearthX0 + gull::kHearthX1 + 1;
    const std::int32_t hearthY2 = 2 * gull::kHearthY + 1;
    const auto open = [&](std::int32_t tx, std::int32_t ty) {
        return gull::insideFootprint(tx, ty) && tiles.standable(tx, ty, band) &&
               !groundAt(tavern, tx, ty, band);
    };
    // A table is wider than its one solid cell (taproomTables): its top and
    // the benches either side of it stand on the open tiles round it, so a
    // ray that passes within kTaproomTableBerth of one has a table across
    // the figure's legs (the frame looking north up the middle of the room
    // had exactly that).
    const std::vector<gull::TilePos> tables = gull::taproomTables(tiles);
    const auto nearTable = [&](std::int32_t tx, std::int32_t ty) {
        for (const gull::TilePos& table : tables) {
            if (std::max(std::abs(table.x - tx), std::abs(table.y - ty)) <= kTaproomTableBerth) {
                return true;
            }
        }
        return false;
    };
    std::vector<TaproomView> views;
    for (std::int32_t y = gull::kFootprintY0 + 1; y < gull::kFootprintY1; ++y) {
        for (std::int32_t x = gull::kFootprintX0 + 1; x < gull::kFootprintX1; ++x) {
            if (!tiles.standable(x, y, band)) {
                continue;
            }
            for (std::size_t f = 0; f < 4; ++f) {
                const std::int32_t dx = kFacings[f][0];
                const std::int32_t dy = kFacings[f][1];
                std::int32_t run = 0;
                for (std::int32_t k = 1; k <= 12; ++k) {
                    const std::int32_t tx = x + dx * k;
                    const std::int32_t ty = y + dy * k;
                    if (!gull::insideFootprint(tx, ty) || !tiles.standable(tx, ty, band) ||
                        !tiles.lineOfSight(x, y, tx, ty, band)) {
                        break;
                    }
                    run = k;
                }
                if (run < kTaproomMinRun) {
                    continue;
                }
                // The near frame clear: the ray and a tile either side of it.
                bool clear = true;
                for (std::int32_t k = 0; strict && k <= kTaproomClearTiles && clear; ++k) {
                    const std::int32_t cx = x + dx * k;
                    const std::int32_t cy = y + dy * k;
                    clear = (k == 0 || open(cx, cy)) && open(cx - dy, cy + dx) &&
                            open(cx + dy, cy - dx) && (k == 0 || !nearTable(cx, cy));
                }
                if (!clear) {
                    continue;
                }
                if (!inViewOf(x, y, dx, dy, barX2, barY2) &&
                    !inViewOf(x, y, dx, dy, hearthX2, hearthY2)) {
                    continue;
                }
                views.push_back(TaproomView{x, y, dx, dy, kYaws[f], run,
                                            squarelyAhead(x, y, dx, dy, barX2, barY2)});
            }
        }
    }
    // PHASE 9 ROUND 3: THE BAR BEHIND THE FIGURE FIRST. The longest run alone
    // chose a look west down the aisle between the shelf wall and the
    // tables -- the figure in front of a bare partition and a patron cut by
    // the frame's edge; the room did not read. A view with the counter, its
    // bottles and the man behind it square behind the figure is the Gull,
    // so those go first, the longest run still first among each kind.
    std::stable_sort(views.begin(), views.end(), [](const TaproomView& a, const TaproomView& b) {
        if (a.barBehind != b.barBehind) {
            return a.barBehind;
        }
        return a.run > b.run;
    });
    return views;
}

/// The Gull's evening frame. The clock goes to eight FIRST, so the room's
/// own people are where they are at the shutter; then the first of the
/// taproom's views (taproomViews) with nobody standing on its near ray is
/// walked to and stood on, and the ray asked again once the body is there
/// (somebody may have walked into it meanwhile).
[[nodiscard]] bool standInTaproom(Session& session) {
    session.closeConversation();
    session.skipToHour(kTaproomHour);
    session.stepMany(sim::MoveInput{}, sim::kStepsPerSecond);
    // The strict views first; should the map have none, the open runs
    // alone (the earlier rule), and the summary says which it was.
    std::vector<TaproomView> views = taproomViews(session, true);
    if (views.empty()) {
        views = taproomViews(session, false);
        gGearNote += " taproom-relaxed";
    }
    int tries = 0;
    for (const TaproomView& view : views) {
        if (bodyOnRay(session.tavern(), view)) {
            continue;
        }
        if (++tries > 6) {
            break;
        }
        if (standForFrame(session, view.x, view.y, sim::gull::kGroundBand, view.yaw, -1) &&
            !bodyOnRay(session.tavern(), view) && session.timeOfDay() / 3600 == kTaproomHour) {
            gGearNote += " taproom=" + std::to_string(view.x) + "," + std::to_string(view.y) +
                         "," + std::to_string(view.yaw) + " run=" + std::to_string(view.run);
            return sim::gull::insideFootprint(view.x, view.y);
        }
    }
    gGearNote += " taproom=none/" + std::to_string(views.size());
    return false;
}

/// How far a body stands from the eye, down the floor, in Q8 -- measured
/// render-side (a square root, legal here and never written back); the sim's
/// own ray decides every swing.
[[nodiscard]] std::int64_t alongTo(const Session& session, const sim::Actor& mark) {
    const std::int64_t dx = static_cast<std::int64_t>(mark.x()) - session.body().x();
    const std::int64_t dy = static_cast<std::int64_t>(mark.y()) - session.body().y();
    return static_cast<std::int64_t>(
        std::llround(std::sqrt(static_cast<double>(dx * dx + dy * dy))));
}

/// The distance by HIS measure: Actor::distanceTo, Chebyshev in Q8 -- what
/// his own swing reaches across (kMeleeReach), unlike the player's ray.
[[nodiscard]] std::int64_t chebyshevTo(const Session& session, const sim::Actor& mark) {
    return mark.distanceTo(session.body().x(), session.body().y());
}

/// Steps the body along its own look (forward when `in`, back otherwise), a
/// movement step at a time with him re-faced, until `along` is inside
/// [lo, hi] or 48 steps pass. The legs the stick moves; nothing is placed.
void walkAlongTo(Session& session, std::int32_t markId, std::int64_t lo, std::int64_t hi) {
    for (int nudge = 0; nudge < 48; ++nudge) {
        const sim::Actor* mark = session.tavern().actorById(markId);
        if (mark == nullptr) {
            return;
        }
        const std::int64_t along = alongTo(session, *mark);
        if (along >= lo && along <= hi) {
            return;
        }
        sim::MoveInput step;
        step.forward = along > hi ? 1 : -1;
        step.autoTraverse = false;
        step.snapVelocity = true;
        session.step(step);
        facePlayerAndSync(session, mark->x(), mark->y());
    }
}

/// STANDS A STEP OFF A BODY AND PUTS HIM ON THE CROSSHAIR at a distance inside
/// [lo, hi] (Q8, down the look-ray). His eight neighbouring tiles are tried
/// nearest-to-the-window first (an orthogonal step is 256 out, a diagonal
/// 362) until one is open ground the walker reaches; the body is then set on
/// its centre (the walker's eighth of a tile of slop is 45 down the ray), and
/// stepped back or in along the ray a movement step at a time -- the same
/// legs, no input but the stick -- re-facing him each time, until he is a
/// thirty-second of a tile inside the window. True when he is in it and the
/// swing's own ray has him (Tavern::playerSightlineTarget, cast at the held
/// grip's reach).
///
/// PHASE 9 ROUND 5: `orthogonal` keeps the stand on his own row or column
/// (no diagonal): the NPC's reach is CHEBYSHEV (Actor::distanceTo, 320), so
/// a diagonal 389 is only 275 by his measure and inside it -- a gap shown on
/// a diagonal proves nothing. And a man inside the Gull is stood before from
/// INSIDE its room (insideRoom): the doorway row is the street's by the
/// house's own measure, and a fight with one foot on it was pushed out of
/// the door and ended there (Tavern::tickBrawl, !playerInside).
[[nodiscard]] bool insideRoom(std::int32_t x, std::int32_t y) {
    return sim::gull::insideFootprint(x, y) && y > sim::gull::kDoorY;
}

[[nodiscard]] bool standAtRange(Session& session, std::int32_t markId, std::int64_t lo,
                                std::int64_t hi, std::int64_t& along, bool orthogonal = false) {
    constexpr std::int32_t kSteps[8][2] = {{1, -1}, {-1, 1}, {1, 1}, {-1, -1},
                                           {1, 0},  {-1, 0}, {0, 1}, {0, -1}};
    const std::int64_t mid = (lo + hi) / 2;
    // Diagonals first when the window's middle is nearer a diagonal's 362
    // than an orthogonal's 256, and the other way round. Inside each kind,
    // PHASE 9 ROUND 3: the tiles IN FRONT of him first (his facing's own
    // forward, (sin, -cos)), so the frame is his face and not his back --
    // a man at his post stands facing the door, and the side tile behind
    // his shoulder photographed his coat. Ties keep the table's order, so
    // the choice is fixed per map and hour.
    const bool diagonalFirst = std::abs(mid - 362) < std::abs(mid - 256);
    constexpr std::int64_t kMargin = sim::kSubOne / 32;
    std::array<std::size_t, 8> order{0, 1, 2, 3, 4, 5, 6, 7};
    if (const sim::Actor* facing = session.tavern().actorById(markId)) {
        const double a = static_cast<double>(facing->facing()) * (2.0 * 3.14159265358979 / 65536.0);
        const double fx = std::sin(a);
        const double fy = -std::cos(a);
        std::stable_sort(order.begin(), order.end(), [&](std::size_t l, std::size_t r) {
            return kSteps[l][0] * fx + kSteps[l][1] * fy > kSteps[r][0] * fx + kSteps[r][1] * fy;
        });
    }
    for (int pass = 0; pass < 2; ++pass) {
        for (const std::size_t k : order) {
            const bool diagonal = k < 4;
            if (diagonal != (diagonalFirst == (pass == 0)) || (orthogonal && diagonal)) {
                continue;
            }
            const sim::Actor* mark = session.tavern().actorById(markId);
            if (mark == nullptr || !mark->present() || sim::isFloored(mark->activity())) {
                return false;
            }
            const std::int32_t tx = mark->tileX() + kSteps[k][0];
            const std::int32_t ty = mark->tileY() + kSteps[k][1];
            const std::int32_t band = mark->band();
            const bool inGull = band == sim::gull::kGroundBand &&
                                sim::gull::insideFootprint(mark->tileX(), mark->tileY());
            if (!session.tiles().standable(tx, ty, band) || (inGull && !insideRoom(tx, ty))) {
                continue;
            }
            walkToGear(session, tx, ty);
            session.closeConversation();
            if (session.body().tileX() != tx || session.body().tileY() != ty) {
                continue;
            }
            session.placeBodyAt(tx, ty, band);
            mark = session.tavern().actorById(markId);
            if (mark == nullptr) {
                return false;
            }
            facePlayerAndSync(session, mark->x(), mark->y());
            lookLevel(session);
            for (int nudge = 0; nudge < 32; ++nudge) {
                mark = session.tavern().actorById(markId);
                if (mark == nullptr) {
                    return false;
                }
                along = alongTo(session, *mark);
                const bool tooNear = along < lo + kMargin;
                const bool tooFar = along > hi - kMargin;
                if (!tooNear && !tooFar) {
                    break;
                }
                sim::MoveInput step;
                step.forward = tooNear ? -1 : 1;
                step.autoTraverse = false;
                step.snapVelocity = true;
                session.step(step);
                facePlayerAndSync(session, mark->x(), mark->y());
            }
            const bool stillInside = !inGull || insideRoom(session.body().tileX(),
                                                           session.body().tileY());
            if (along >= lo && along <= hi && stillInside &&
                session.tavern().playerSightlineTarget()) {
                return true;
            }
        }
    }
    return false;
}

/// STANDS AT REST IN FRONT OF HIM BEFORE THE BLOW: the capture's at-rest
/// settle (kCaptureRestSteps, the tutor rows and the place plate eased away)
/// spent HERE, his face held on the crosshair four times a second, because a
/// frame shot on the blow (gGearShutterNow) skips the settle after it -- and
/// "THE GILDED GULL" still up from the walk in read as a frame of arriving,
/// not of a fight. Then stood again in the window (standAtRange), should he
/// have shifted his feet. True when he is still in it.
[[nodiscard]] bool restBeforeTheBlow(Session& session, std::int32_t markId, std::int64_t lo,
                                     std::int64_t hi, std::int64_t& along,
                                     bool orthogonal = false) {
    // Every pass is exactly one movement step: a re-face IS one
    // (facePlayerAndSync steps once to sync the facing), so the `continue`
    // skips only the plain step it stands in for -- 240 passes, 240 steps.
    for (int step = 0; step < kCaptureRestSteps; ++step) {
        if (step % (sim::kStepsPerSecond / 4) == 0) {
            if (const sim::Actor* mark = session.tavern().actorById(markId)) {
                facePlayerAndSync(session, mark->x(), mark->y());
                continue;
            }
        }
        session.stepMany(sim::MoveInput{}, 1);
    }
    return standAtRange(session, markId, lo, hi, along, orthogonal);
}

/// The fight a loadout is shown in: the reach line's man and his hour.
constexpr int kFightHour = 14;
constexpr std::string_view kFoe = "Ox Gullbane";

/// Lands a beat when `ok`, or names it (`name`) in gGearShort: a
/// run that falls short says WHICH beat, not only how many.
void beat(int& landed, bool ok, const char* name) {
    if (ok) {
        ++landed;
        return;
    }
    gGearShort += std::string(gGearShort.empty() ? "" : ",") + name;
}

/// A LOADOUT, worn through the same presses as the line and stood for its
/// frame: (1) every piece off its stand, (2) every piece on through the
/// pack's ENTER and still on once the last press is made (a later press must
/// not have taken an earlier piece off), (3) the frame -- the street spot at
/// nine, or the Gull's taproom at eight in the evening.
[[nodiscard]] int runLoadout(Session& session, std::span<const std::string_view> set,
                             bool taproom) {
    int landed = 0;
    enterTakeHour(session, set);
    int took = 0;
    for (const std::string_view id : set) {
        if (takeGear(session, id, {})) {
            ++took;
        }
    }
    gGearNote += " took=" + std::to_string(took) + "/" + std::to_string(set.size());
    beat(landed, took == static_cast<int>(set.size()), "took");  // 1
    for (const std::string_view id : set) {
        (void)wearGear(session, id);
    }
    bool allOn = true;
    for (const std::string_view id : set) {
        allOn = allOn && wornGear(session, id);
    }
    beat(landed, allOn, "worn");  // 2
    const bool stood = taproom ? standInTaproom(session)
                               : standForFrame(session, kStreetSpotX, kStreetSpotY,
                                               kStreetSpotBand, kStreetSpotYaw, kLoadoutHour);
    beat(landed, stood, taproom ? "taproom" : "street-spot");  // 3
    return landed;
}

[[nodiscard]] bool isLoadout(const std::string& ending) {
    return ending == "light" || ending == "guard" || ending == "heavy" || ending == "gull";
}

}  // namespace

namespace scripted {

/// The three beats a loadout owes, and the line's seven by its ending.
[[nodiscard]] int gearBeatsFor(const std::string& ending) {
    if (isLoadout(ending)) {
        return 3;
    }
    if (ending == "take") {
        return 1;
    }
    if (ending == "wear") {
        return 2;
    }
    if (ending == "compare") {
        return 3;
    }
    if (ending == "shield") {
        return 4;
    }
    if (ending == "twohand") {
        return 5;
    }
    if (ending == "reach") {
        return 6;
    }
    return 7;
}

std::int32_t stageGearFight(Session& session) {
    session.closeConversation();
    lookLevel(session);
    // His hour -- skipped to only when it is not already his hour (the reach
    // and dr ends are fought in it, and a skip from two to two is a day).
    if (session.timeOfDay() / 3600 != kFightHour) {
        session.skipToHour(kFightHour);
        session.stepMany(sim::MoveInput{}, sim::kStepsPerSecond);
    }
    const sim::Actor* foe = actorNamed(session, kFoe);
    if (foe == nullptr || sim::isFloored(foe->activity())) {
        gGearNote += foe == nullptr ? " foe=none" : " foe=down";
        return -1;
    }
    const std::int32_t foeId = foe->id();
    const std::int64_t reach = session.tavern().playerReachQ8();
    std::int64_t along = -1;
    // A man already trading blows with you (the reach and dr ends) is not
    // waited on for four seconds -- he would spend them hitting you; the
    // HUD those ends rest was rested before their own swing.
    const bool fighting = inTheFight(session, foeId);
    // PHASE 9 ROUND 5: the FAR end of the held grip's reach (seven eighths
    // of it up to all of it): a fist's 280-320 is a body's width and a half
    // off the lens, where the one-tile step was his coat filling the frame.
    const std::int64_t lo = reach * 7 / 8;
    const bool stood = standAtRange(session, foeId, lo, reach, along) &&
                       (fighting || restBeforeTheBlow(session, foeId, lo, reach, along));
    gGearNote += " foe=ox at=" + std::to_string(along) + "/" + std::to_string(reach) +
                 (fighting ? " foe-fighting" : "") + (stood ? "" : " foe-stand=no");
    return stood ? foeId : -1;
}

std::int64_t gearFoeAlong(const Session& session, std::int32_t foeId) {
    const sim::Actor* foe = session.tavern().actorById(foeId);
    return foe != nullptr ? alongTo(session, *foe) : -1;
}

std::string gearHandLine(const Session& session) {
    const sim::Tavern& tavern = session.tavern();
    const sim::ItemDef* held = tavern.heldItem();
    const std::string name =
        held != nullptr ? held->id : std::string(sim::weaponName(tavern.playerWeapon()));
    return name + ":" + std::to_string(tavern.playerDamageLo()) + "-" +
           std::to_string(tavern.playerDamageHi());
}

std::string gearWornIds(const Session& session) {
    const sim::Tavern& tavern = session.tavern();
    std::string out;
    for (const sim::ItemSlot slot : sim::kSlotScreenOrder) {
        const sim::ItemDef* worn = tavern.items().at(tavern.kit().worn(slot));
        if (worn == nullptr) {
            continue;
        }
        if (!out.empty()) {
            out += ',';
        }
        out += worn->id;
    }
    return out.empty() ? std::string("-") : out;
}

/// THE GEAR LINE. Seven beats, every ending a stop on the way:
///
///   1. take     the light set (wool cap, gambeson, cutlass) off its stands by
///               the crosshair; `take` stops on the first prompt, before E
///   2. wear     the three worn through the pack's own ENTER; the pack open on
///               the worn block, the cursor on the HAND row
///   3. compare  the maul taken; the pack on its carried row, the detail pane's
///               comparison block reading what changes -- DMG, REACH LONGER,
///               SPEED SLOWER, PUTS DOWN THE CUTLASS -- before anything is
///               pressed (no DR line: the body's DR does not move)
///   4. shield   the buckler taken up beside the cutlass; the cursor on the
///               OFF-HAND row, the pane on the shield
///   5. twohand  the maul's row again, now with DR 3 -> 2 and TAKES OFF THE
///               BUCKLER,
///               and ENTER: the maul in both hands, the buckler carried, the
///               cursor on the bare OFF-HAND row that says why it is bare
///   6. reach    the iron pot on, two in the afternoon, Ox Gullbane at the
///               door from a step off -- in the far half of the gap between
///               a fist's or a one-hander's reach (320) and the maul's (416)
///               -- the reticle lit on him, and the maul thrown across the
///               gap: the frame is the blow at full stretch, landed only
///               when the swing found him
///   7. dr       his blow back, turned by what is worn (the iron among it),
///               stepped one step at a time so the run stops on ARMOUR
///               TURNS n with him on the crosshair
///
/// Or a LOADOUT: light, guard, heavy -- taken, worn, and walked back to the
/// spawn's own tile, band and yaw at nine with the Menu down -- or gull, the
/// guard loadout stood in the Gull's taproom at eight in the evening.
[[nodiscard]] int runGearLine(Session& session, const std::string& ending) {
    int landed = 0;
    gGearNote.clear();
    gGearShort.clear();
    gGearShutterNow = false;
    const sim::Tavern& tavern = session.tavern();
    if (!tavern.items().loaded() || tavern.items().find(kTwoHander) == nullptr) {
        gGearNote = " items=unloaded";
        gGearShort = "items";
        return landed;
    }
    if (ending == "light") {
        return runLoadout(session, kLightSet, false);
    }
    if (ending == "guard") {
        return runLoadout(session, kGuardSet, false);
    }
    if (ending == "heavy") {
        return runLoadout(session, kHeavySet, false);
    }
    if (ending == "gull") {
        return runLoadout(session, kGuardSet, true);
    }

    // 1. TAKE. The first piece by the crosshair, the prompt read before the
    // press; then the rest of the light set. PHASE 9 ROUND 4: the first is
    // the cutlass (kFirstTake), on the pitch's middle trestle under the awning,
    // read from a reach away on the street side (aimFromReach) -- the frame
    // is the pitch at a standing eye with the blade under the prompt.
    enterTakeHour(session, kLineSet);
    Session::InteractTarget aim;
    bool prompted = false;
    if (const std::int32_t at = standFor(session, kFirstTake); at >= 0) {
        const sim::GroundItem stand = tavern.groundItems()[static_cast<std::size_t>(at)];
        prompted = aimFromReach(session, stand, nameOf(session, kFirstTake), aim);
    }
    if (!prompted) {
        prompted = aimAtGear(session, kFirstTake, aim);
    }
    noteAim("take", aim);
    // PHASE 9 ROUND 5: `take` TAKES. The press made, and the beat landed only
    // when the thing the prompt named is in the Kit after it; the frame is
    // the press's own moment, the eye still on the stand.
    if (prompted) {
        session.interact();
    }
    if (ending == "take") {
        beat(landed, prompted && carriedGear(session, kFirstTake), "take");
        return landed;
    }
    lookLevel(session);
    bool took = carriedGear(session, kFirstTake);
    for (const std::string_view id : kLightSet) {
        took = takeGear(session, id, {}) && took;
    }
    beat(landed, prompted && took, "take");  // 1

    // 2. WEAR. Each by the pack's ENTER, then the cursor home on the hand.
    bool on = true;
    for (const std::string_view id : kLightSet) {
        on = wearGear(session, id) && on;
    }
    // The hand's row is "HAND" padded to the slot column; the space keeps it
    // off the HANDS row.
    const bool onHand = openPackRow(session, "HAND ");
    beat(landed, on && onHand, "wear");  // 2
    if (ending == "wear") {
        return landed;
    }

    // 3. COMPARE. The maul on its carried row, read before it is worn.
    session.closeConversation();
    const bool haveMaul = takeGear(session, kTwoHander, {});
    InspectPane pane;
    if (haveMaul && openPackRow(session, nameOf(session, kTwoHander) + " ")) {
        pane = session.inspectPaneView();
    }
    std::string read;
    for (const std::string& line : pane.compare) {
        read += (read.empty() ? "" : "|") + line;
    }
    gGearNote += " compare=" + (read.empty() ? std::string("-") : read);
    beat(landed,
         haveMaul && hasLine(pane.compare, "DMG ") && hasLine(pane.compare, "REACH LONGER") &&
             hasLine(pane.compare, "PUTS DOWN THE " + nameOf(session, "cutlass")),
         "compare");  // 3
    if (ending == "compare") {
        return landed;
    }

    // 4. SHIELD, beside the one-hander.
    session.closeConversation();
    const bool shieldOn = takeGear(session, kShield, {}) && wearGear(session, kShield);
    const bool onOffHand = openPackRow(session, "OFF-HAND");
    beat(landed,
         shieldOn && wornGear(session, "cutlass") && onOffHand &&
             session.inspectPaneView().title == nameOf(session, kShield),
         "shield");  // 4
    if (ending == "shield") {
        return landed;
    }

    // 5. TWOHAND. The warning read, then the press.
    InspectPane before;
    if (openPackRow(session, nameOf(session, kTwoHander) + " ")) {
        before = session.inspectPaneView();
        session.chooseTopic(0);
    }
    const bool warned = hasLine(before.compare, "TAKES OFF THE " + nameOf(session, kShield));
    const bool swapped = wornGear(session, kTwoHander) &&
                         tavern.kit().worn(sim::ItemSlot::OffHand) < 0 &&
                         carriedGear(session, kShield);
    const bool bareRow = openPackRow(session, "OFF-HAND") &&
                         session.inspectPaneView().prose.rfind("BOTH HANDS", 0) == 0;
    gGearNote += " swap=" + session.lastMessage();
    beat(landed, warned && swapped && bareRow, "twohand");  // 5
    if (ending == "twohand") {
        return landed;
    }

    // 6. REACH. The iron on first (a helmet goes on before the swing, and
    // the take keeps the line's hour), then Ox's hours.
    session.closeConversation();
    const bool helmed = takeGear(session, kHelmet, kLineSpare) && wearGear(session, kHelmet);
    session.closeConversation();
    session.skipToHour(14);
    session.stepMany(sim::MoveInput{}, sim::kStepsPerSecond);
    const sim::Actor* ox = actorNamed(session, kFoe);
    const std::int32_t oxId = ox != nullptr ? ox->id() : -1;
    const std::int32_t turnedBefore = tavern.blowsTurned();
    std::int64_t along = -1;
    // The beat is the GAP: the maul landing on him from out where a fist or a
    // one-hander could not reach. PHASE 9 ROUND 5: ON HIS OWN ROW OR COLUMN
    // (standAtRange's `orthogonal`) at about 389 -- past his one-hander's
    // 320 by HIS measure too, which is Chebyshev and on a diagonal would
    // have him in reach at 389 down the ray -- and inside the maul's 416.
    // `reach` stops on the blow at full stretch, the maul's head on him.
    const std::int64_t oneHand = sim::gripTiming(sim::WeaponGrip::OneHanded).reachQ8;
    const std::int64_t maulReach = tavern.playerReachQ8();
    constexpr std::int64_t kGapLo = 377;
    constexpr std::int64_t kGapHi = 401;
    const bool reached = oxId >= 0 && wornGear(session, kTwoHander) &&
                         standAtRange(session, oxId, kGapLo, kGapHi, along, true) &&
                         restBeforeTheBlow(session, oxId, kGapLo, kGapHi, along, true);
    const sim::Actor* gapMark = oxId >= 0 ? tavern.actorById(oxId) : nullptr;
    const std::int64_t gapCheb = gapMark != nullptr ? chebyshevTo(session, *gapMark) : -1;
    gGearNote += " along=" + std::to_string(along) + " axis=orth cheb=" +
                 std::to_string(gapCheb) + " fist=" + std::to_string(oneHand) +
                 " ox-reach=" + std::to_string(sim::kMeleeReach) + " maul=" +
                 std::to_string(maulReach) + " helm=" + (helmed ? "on" : "off");
    bool fighting = false;
    if (reached) {
        const sim::Actor* mark = tavern.actorById(oxId);
        const std::int32_t hpBefore = mark != nullptr ? mark->hp() : 0;
        session.punch();
        fighting = inTheFight(session, oxId);
        mark = tavern.actorById(oxId);
        const std::int32_t hpAfter = mark != nullptr ? mark->hp() : hpBefore;
        gGearNote += std::string(" swing=") + (fighting ? "found" : "air") +
                     " hit=" + (hpAfter < hpBefore ? "yes" : "no") +
                     " dmg=" + std::to_string(hpBefore - hpAfter);
        // The blow at full stretch, his own feet where the swing found them.
        session.stepMany(sim::MoveInput{}, kGearContactSteps);
        gGearShutterNow = true;
    }
    gGearNote += std::string(" fight=") + (fighting ? "yes" : "no");
    beat(landed, reached && fighting && gapCheb > sim::kMeleeReach && along <= maulReach,
         "reach");  // 6
    if (ending == "reach") {
        return landed;
    }

    // 7. DR. The swing across the gap started the fight; his blow comes
    // back, stepped one step at a time.
    // Re-faced four times a second, so the man throwing the blow is the man
    // on the crosshair when it lands: the frame is his fist on the iron, not
    // the wall he stepped past.
    // PHASE 9 ROUND 5: INSIDE HIS REACH. The reach end stood past it; dr
    // steps in along the same axis to about 280 down the ray (280 by his
    // Chebyshev too, on the axis), where his one-hander lands.
    if (oxId >= 0 && fighting) {
        walkAlongTo(session, oxId, 264, 296);
    }
    if (const sim::Actor* close = oxId >= 0 ? tavern.actorById(oxId) : nullptr) {
        gGearNote += " dr-at=" + std::to_string(alongTo(session, *close)) + " dr-cheb=" +
                     std::to_string(chebyshevTo(session, *close));
    }
    const std::int32_t hpBefore = tavern.playerHp();
    if (oxId >= 0 && fighting) {
        for (int step = 0;
             step < 20 * sim::kStepsPerSecond && tavern.blowsTurned() == turnedBefore; ++step) {
            if (step % (sim::kStepsPerSecond / 4) == 0) {
                (void)closeOnAndFace(session, oxId);
            }
            session.stepMany(sim::MoveInput{}, 1);
        }
    }
    const sim::Actor* attacker = oxId >= 0 ? tavern.actorById(oxId) : nullptr;
    gGearNote += " turned=" + std::to_string(tavern.blowsTurned() - turnedBefore) +
                 " last=" + std::to_string(tavern.lastTurned()) +
                 " took=" + std::to_string(hpBefore - tavern.playerHp()) +
                 " attacker-at=" +
                 (attacker != nullptr ? std::to_string(alongTo(session, *attacker)) : "-");
    beat(landed, helmed && tavern.blowsTurned() > turnedBefore, "dr");  // 7
    // THE FRAME IS HIS NEXT BLOW COMING IN. The one the iron turned has
    // landed (the beat is proved, ARMOUR TURNS is up on its plate's hold);
    // the shutter waits on through his rhythm until the next swing's tell is
    // in its second half -- the club drawn back and coming at you, him on
    // the crosshair -- and goes there. Three seconds at most: a man who
    // stopped swinging is shot as he stands.
    // Each pass one movement step (a re-face IS one: facePlayerAndSync), so
    // the bound is three seconds of his rhythm exactly.
    std::int32_t tell = -1;
    if (oxId >= 0 && fighting && tavern.blowsTurned() > turnedBefore) {
        for (int step = 0; step < 3 * sim::kStepsPerSecond; ++step) {
            const sim::Actor* swinging = tavern.actorById(oxId);
            if (swinging == nullptr || sim::isFloored(swinging->activity())) {
                break;
            }
            const std::int32_t left = swinging->npcWindup();
            if (left > 0 && left <= sim::kNpcWindupSteps / 2) {
                tell = left;
                break;
            }
            // A man pressing in is given ground back, a movement step at a
            // time and still inside his own reach (Chebyshev 320), so the
            // tell is his arm coming at you and not his face filling the
            // lens; every pass is still exactly one step.
            if (alongTo(session, *swinging) < 240) {
                sim::MoveInput back;
                back.forward = -1;
                back.autoTraverse = false;
                back.snapVelocity = true;
                session.step(back);
                continue;
            }
            if (step % (sim::kStepsPerSecond / 4) == 0) {
                facePlayerAndSync(session, swinging->x(), swinging->y());
                continue;
            }
            session.stepMany(sim::MoveInput{}, 1);
        }
    }
    gGearNote += " strike=" + (tell > 0 ? "tell:" + std::to_string(tell) : std::string("-"));
    if (const sim::Actor* framed = oxId >= 0 ? tavern.actorById(oxId) : nullptr) {
        // The shutter's own distance: a body's width off the lens, or the
        // frame is a face and the beat says so.
        const std::int64_t eye = alongTo(session, *framed);
        gGearNote += " eye=" + std::to_string(eye);
        if (eye < kGearMinEye && landed == 7) {
            --landed;
            gGearShort += std::string(gGearShort.empty() ? "" : ",") + "eye";
        }
    }
    gGearShutterNow = fighting;
    return landed;
}

}  // namespace scripted

namespace {
/// Every `--gear=` ending runGearLine knows, in the line's own order and
/// then the four loadouts.
constexpr std::string_view kGearEndings[] = {"take",  "wear", "compare", "shield",
                                             "twohand", "reach", "dr",     "light",
                                             "guard", "heavy", "gull"};
}  // namespace

bool isGearEnding(const std::string& ending) noexcept {
    if (ending.empty()) {
        return true;
    }
    for (const std::string_view known : kGearEndings) {
        if (ending == known) {
            return true;
        }
    }
    return false;
}

std::string gearEndingNames() {
    std::string out;
    for (const std::string_view known : kGearEndings) {
        out += (out.empty() ? "" : ", ") + std::string(known);
    }
    return out;
}

}  // namespace granadad::render
