#pragma once

// ACTOR INSTANCING -- the people, in 3D.
//
// Every body in the ward (WardPopulation's ~600) and the Gilded Gull's
// seventeen becomes one ActorInstance (scene.hpp): a rig per WardType, a
// position interpolated EXACTLY the way session.cpp's wardSprites already
// interpolates (prevX -> x by stepsThisSecond / kStepsPerSecond, +0.5 to the
// tile centre; the Gull's own are Q8 straight out of the sim), a yaw from
// the BAM facing, and an animation clip + frame decided off sim state alone.
// Render-only floats derived from integers, never written back -- the
// 2026-07-31 ruling read exactly as written -- and every one of them lands
// in the hashed SceneDescription, so two sessions driven by the same script
// describe the same crowd byte for byte.
//
// THE RIG IS THE WARD TYPE, SPLIT BY ID. One placeholder per kind of body,
// sixteen of them, and the taproom's roles borrow a WardType through
// render::figureForRole -- the same rule the sprite sheet applies, so there
// is one look for a person in this game rather than two. The LOOK a body
// wears on top of that (the rig byte) is a pure function of its kind and
// its id: the sim carries no sex, so the working kinds split roughly in half
// between the townsman and the townswoman rig by an id hash (actorRigFor),
// the ward's poor and its thieves wear the wastrel rig, and a street child
// is a townsman or a townswoman drawn at the urchin's own height. Each
// KIND has:
//
//   - a PLACEHOLDER mesh, procedural, built here: a box figure (legs, torso,
//     head, and a nose block on the -Z face so the facing reads) sized off
//     render::figureScaleOf, shaded per face like the starter cube. This is
//     what every test and the docker gate draw, since content/art/lot-3d/ is
//     licensed and absent there. Its id is actorRigMeshId(kind) and it is
//     what instance.meshId names WHATEVER the rig byte says: a box crowd does
//     not split by sex, so the placeholder frame is the same bytes before and
//     after the split (only the rig byte in the hash moves).
//   - a FILE NAME per rig, actorRigFile(rig): the glb the adapter looks for
//     under BackendConfig::modelDir at runtime (townsman / townswoman /
//     dockhand / wastrel / watchman -- the asset lane's humanoids; beasts have
//     none yet and keep the box). Present -> the skinned model is drawn in its
//     place, animated by clip index; absent -> the placeholder, silently.
//
// DECLARED, NOT MAPPED: knight.glb is on disk but the sim has no Watch rank
// to hang it on (every MilitiaWatch body is the watchman); no robed preset
// was exported, so the Priest and the Disciple of the Flame keep the
// townsman until one is.
//
// THE CLIP TABLE (Activity -> ActorClip) is the one opinion of what a body
// is seen doing, and clipForActivity / wardClip are pure so a case can pin
// it without a session.

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string_view>
#include <map>
#include <vector>

#include "granadad/render3d/figure.hpp"
#include "granadad/render3d/scene.hpp"
#include "granadad/sim/actor.hpp"
#include "granadad/render/lighting.hpp"
#include "granadad/sim/tile_query.hpp"
#include "granadad/sim/ward_actors.hpp"

namespace granadad::render {
class Session;
struct Camera;
class LampGlow;
}  // namespace granadad::render

namespace granadad::render3d {

/// One placeholder rig per WardType (sim/ward_actors.hpp), sixteen of them,
/// then the export's VARIANT looks, which share a kind's placeholder box.
inline constexpr std::uint32_t kActorKindCount = static_cast<std::uint32_t>(sim::kWardTypeCount);
/// The townswoman: the look half the working kinds (and half the urchins)
/// wear. The one variant rig id today.
inline constexpr std::uint8_t kActorRigTownswoman = static_cast<std::uint8_t>(kActorKindCount);
inline constexpr std::uint32_t kActorRigVariantCount = 1;
inline constexpr std::uint32_t kActorRigCount = kActorKindCount + kActorRigVariantCount;
/// PHASE 9: a rig byte no glb is ever named for (actorRigFile is empty past
/// kActorRigCount): the player's own figure (--sheet=gear) wears it, so it is
/// always the procedural figure whose kit follows the Kit, in every build.
inline constexpr std::uint8_t kActorRigProcedural = 255;

/// The placeholder mesh for a kind of body. Ids in the actor range of
/// scene.hpp. A variant rig has no mesh of its own: a body wearing one
/// carries its KIND's placeholder in instance.meshId.
[[nodiscard]] constexpr std::uint32_t actorRigMeshId(std::uint32_t kind) noexcept {
    return kActorMeshIdBase + kind;
}

/// The default rig for a kind of body: its WardType value.
[[nodiscard]] constexpr std::uint8_t actorRigOf(sim::WardType type) noexcept {
    return static_cast<std::uint8_t>(type);
}

/// THE SPLIT. The named salt every look draw goes through, so a reader can
/// tell this lot from any other drawn on an actor id.
inline constexpr std::uint32_t kSaltLook = 0x4C4F4F4BU;  // "LOOK"

/// The id's look draw: a mixed hash of the actor id under the salt, so the
/// bit it takes is independent of the id's own parity (which
/// render::figureForRole already spends on the Gull's patrons).
[[nodiscard]] constexpr std::uint32_t actorLookDraw(std::int32_t actorId) noexcept {
    std::uint32_t v = static_cast<std::uint32_t>(actorId) * 0x9E3779B1U ^ kSaltLook;
    v ^= v >> 16;
    v *= 0x7FEB352DU;
    v ^= v >> 15;
    v *= 0x846CA68BU;
    v ^= v >> 16;
    return v;
}

/// True for a kind whose bodies split between the two peasant rigs: the
/// ward's working folk. Sailors keep the dockhand (a working quay's crew),
/// the Watch its soldier, the poor and the thieves the wastrel, the clergy
/// the townsman (no robed preset), beasts their boxes.
[[nodiscard]] constexpr bool actorKindSplits(sim::WardType type) noexcept {
    return type == sim::WardType::Serf || type == sim::WardType::Shopkeeper ||
           type == sim::WardType::AnimalKeeper || type == sim::WardType::Fisher ||
           type == sim::WardType::Carter || type == sim::WardType::Urchin;
}

/// THE RIG A BODY WEARS: a pure function of its kind and its id. A splitting
/// kind takes the townswoman when the look draw's low bit is set (roughly
/// half of them, by id, never by position or by clock); everything else
/// wears its kind's own rig. An urchin's townswoman is the same rig at the
/// urchin's own instance scale.
[[nodiscard]] constexpr std::uint8_t actorRigFor(sim::WardType type, std::int32_t actorId) noexcept {
    if (actorKindSplits(type) && (actorLookDraw(actorId) & 1U) != 0U) {
        return kActorRigTownswoman;
    }
    return actorRigOf(type);
}

/// THE NAME'S SAY. Every body in this game has a name the player can read
/// -- the ward's out of content/raws/names/names.json by id, the Gull's
/// roster and the Forty authored -- and a name says what it says: Gerta
/// Saltcotte is a woman, Tarn Wrenhale a man, and a body drawn otherwise
/// is a defect anybody with the E prompt open can see. So a splitting
/// kind's body follows its name where the name is on the pools' own lists
/// (a woman's name -> the townswoman, a man's -> the kind's own rig), and
/// the id draw decides only where the name says nothing (a wastrel's
/// nickname, a keeper called Fodder). The name is itself a pure function
/// of the id and the raws, so this is the same claim as actorRigFor's.
/// +1 a woman's name, -1 a man's, 0 unlisted -- any word of the name.
[[nodiscard]] int actorNameSays(std::string_view name) noexcept;

/// The rig for a NAMED body: the name's say first, the id draw after.
[[nodiscard]] std::uint8_t actorRigFor(sim::WardType type, std::int32_t actorId,
                                       std::string_view name) noexcept;

/// PHASE 6. Whether a body is drawn a woman: the name's say first (any kind,
/// so a wastrel called Moll is one), then the rig split for the kinds that
/// split (the same id draw, so the glb and the procedural figure agree), then
/// an id draw for the kinds that have no rig split but both sexes (the poor,
/// the thieves, the Disciples). The Watch, the sailors and the Priest stay
/// men. A pure function of kind, id and name.
[[nodiscard]] bool actorFemale(sim::WardType type, std::int32_t actorId, std::string_view name) noexcept;

// --- R3-BODIES ---
/// What a licensed body wears over its rig (actor_dress.hpp ActorDress::key):
/// a story's named man by his name (Brann the chandler), everybody else the
/// crowd's draw off the rig's file and the id. Render-side only, never the
/// sim's. 0 for a rig with no licensed file (a beast, the procedural figure).
[[nodiscard]] std::uint32_t actorDressFor(std::uint8_t rig, std::int32_t actorId, std::string_view name) noexcept;
/// CLIMAX (V5): a named man's or woman's own dress on `file` (Brann, the
/// Gull's people), 0 for anybody the table doesn't name.
[[nodiscard]] std::uint32_t namedDress(std::string_view file, std::string_view name) noexcept;
/// CLIMAX (V5): true when `dressKey` is one of the named dresses on `file`.
[[nodiscard]] bool isNamedDress(std::string_view file, std::uint32_t dressKey) noexcept;
/// VERIFICATION ONLY (--sheet=cast, --sheet=cast-far): the story's four men
/// stood in a row `depth` tiles in front of the eye and facing it, each in
/// the rig and dress the game draws him in -- Brann the chandler, the Cut's
/// smuggler, the Thin Fellow, Merle. Render-only; nobody in the sim moves.
[[nodiscard]] std::vector<ActorInstance> castLineup(const render::Camera& eye, float surfaceY, float depth,
                                                    int roster = 0, const sim::TileQuery* tiles = nullptr,
                                                    std::int32_t band = 0);
/// The closest a standing body is DRAWN to the eye, in tiles, across the
/// floor: a fist's reach and a bit. Inside it the near plane cut the head
/// open -- a talk at the elbow. A body in a fight clip leans its head and
/// guard a good half tile forward of its feet, so it stands further off.
inline constexpr float kBodyEyeClearance = 0.85F;
inline constexpr float kFighterEyeClearance = 1.4F;
/// CLIMAX (V7): the rings for a body inside the eye's frame.
inline constexpr float kBodyFramedClearance = 1.5F;
inline constexpr float kFighterFramedClearance = 1.75F;
/// Render-only: every standing body whose feet are within a person's height
/// under the eye and closer than its clearance across the floor is drawn
/// pushed straight back to it (straight ahead, if it stands in the eye).
/// The sim's bodies stay where they are; only the drawn instance moves.
void keepBodiesOffTheEye(std::vector<ActorInstance>& actors, const render::Camera& eye);

/// CLIMAX (V7/P6): the eye the 3D frame is drawn from, kept kEyeWallClearance
/// off every blocked tile beside it on its band -- a wall, the bars, a pit's
/// lip. The body may stand closer than that (the sim's own business, and
/// its hash); the lens never sits inside the bars or a house's wall.
/// Render-only.
inline constexpr float kEyeWallClearance = 0.44F;
[[nodiscard]] render::Camera clearEyeOfWalls(const render::Camera& eye, const sim::TileQuery& tiles,
                                             std::int32_t band) noexcept;
// --- end R3-BODIES ---

// actorRigFile(rig) and actorClipOneShot(clip) -- the two facts the adapter
// needs about a body -- live on scene.hpp, so the one raylib TU sees them
// without pulling a sim header in. Defined in actor_instances.cpp.

/// The animation's name inside the glb, for a loader that would rather look
/// up by name than by index (the asset manifest carries both).
[[nodiscard]] std::string_view actorClipName(ActorClip clip) noexcept;

/// THE CLIP TABLE for the Gull's roster, off sim::Activity alone:
/// Walking -> Walk; Brawling / Ejecting -> PunchLeft or PunchRight by the
/// swing sequence's parity (so consecutive swings alternate hands);
/// Downed -> Recover; Dead -> Death; everything else a body does standing
/// (Working, Drinking, Watching, Warning) -> Idle. Away is never drawn.
/// The sim has no NPC guard state and no per-body "just hit" flag in v1,
/// so Block and Hit are reachable by the viewmodel only -- said out loud.
[[nodiscard]] ActorClip clipForActivity(sim::Activity activity, std::int32_t swingSeq) noexcept;

/// The ward's people have no Activity: a body whose tile moved this tick
/// walks, a body on the same tile idles.
[[nodiscard]] constexpr ActorClip wardClip(bool movedThisTick) noexcept {
    return movedThisTick ? ActorClip::Walk : ActorClip::Idle;
}

/// The frame a body's clip is on: the player's step count (one step = one
/// keyframe at the glb's 60 fps) phase-shifted by the actor id, so a street
/// of walkers is not a chorus line. Integer arithmetic; the adapter wraps or
/// clamps it by the clip's own length.
[[nodiscard]] constexpr std::uint32_t actorClipFrame(std::int64_t stepCount,
                                                     std::int32_t actorId) noexcept {
    return static_cast<std::uint32_t>(stepCount + static_cast<std::int64_t>(actorId) * 17);
}

/// A SMALL, STABLE, PER-NEIGHBOUR nudge within a body's own tile. Purely
/// visual: it never writes back to a WardActor's real position, and nothing
/// here touches the SIM's own world hash -- but it IS hashed into the
/// RENDERER's own SceneDescription digest, same as every other float
/// actorInstances() derives (see this header's own top comment), so two
/// sessions driven by the same script still describe the same crowd byte for
/// byte. It exists because the placeholder figure's shoulders are wider than
/// the ~0.9 m tile it stands on, so two bodies the sim has legitimately
/// placed on ADJACENT tiles -- exactly what WardPopulation::sidestep does far
/// more often, on purpose -- could still read as one fused silhouette from
/// some angles.
///
/// TWO EARLIER VERSIONS OF THIS WERE BOTH WRONG, THE SAME WAY. The first
/// nudged by an id-keyed hash, which cannot know where a neighbour actually
/// is and is exactly as likely to lean two bodies together as apart. The
/// second nudged by the tile's own coordinate parity, reasoning that two
/// cells one step apart always differ in parity so their pushes must be
/// "opposite" -- true, but opposite is not the same claim as apart: pushing
/// -X on even x and +X on odd x sends the pair (0,1) apart and the very next
/// pair (1,2) together, alternating forever, so it separated exactly the
/// same HALF of all adjacent pairs the id hash did, by a different route --
/// the auditor hat proved it both ways, by exhaustive computation the first
/// time and by the same method again the second -- and it added a new
/// visible snap at every tile boundary the id version never had (a body's
/// own id never changes; its destination tile's parity flips every time it
/// crosses one). Both were PROVABLY UNFIXABLE by tweaking the formula: no
/// function of one cell's own coordinate, with a fixed rule, can push away
/// from every possible neighbour, because the same cell would need to push
/// in opposite directions depending on which side the neighbour actually
/// stood on -- the missing information was never "which formula," it was
/// "where is my neighbour."
///
/// THIS VERSION LOOKS. Given the same actor roster actorInstances() is about
/// to draw, it finds every OTHER visible body within one tile -- the same
/// eight-neighbour footprint WardPopulation::sidestep itself walks -- and
/// pushes away from wherever they actually stand: correct by construction
/// for any real adjacent pair, not a coin flip, because it finally answers
/// the question a per-cell formula never could.
///
/// EXPOSED, NOT FILE-LOCAL: test_scene3d.cpp and test_render3d.cpp pin every
/// drawn instance against an independently computed expected position, so
/// both call this exact function -- a hand-copied formula would silently
/// drift from it the first time either changed.
inline constexpr float kPersonalSpaceTiles = 0.15F;

inline void personalSpaceNudge(std::int32_t selfId, std::int32_t tileX, std::int32_t tileY,
                               std::int32_t band, const std::vector<sim::WardActor>& actors,
                               float& px, float& py) noexcept {
    std::int32_t awayX = 0;
    std::int32_t awayY = 0;
    // P15+ STAGE (round 5's aim-npc: loiterers stood through each other):
    // two on ONE tile were skipped, and drew as one body with four arms. The
    // neighbour is right here, so it's no coin flip: the higher id steps
    // east and south of the tile's middle, the lower west and north.
    std::int32_t shareX = 0;
    for (const sim::WardActor& other : actors) {
        if (other.id == selfId || other.band != band || (!other.visible() && !other.floored())) {
            continue;
        }
        const std::int32_t dx = other.x - tileX;
        const std::int32_t dy = other.y - tileY;
        if (dx < -1 || dx > 1 || dy < -1 || dy > 1) {
            continue;
        }
        if (dx == 0 && dy == 0) {
            shareX += other.id < selfId ? 1 : -1;
            continue;
        }
        awayX -= (dx > 0) - (dx < 0);
        awayY -= (dy > 0) - (dy < 0);
    }
    if (shareX != 0) {
        constexpr float kShareTiles = 0.26F;
        const float s = static_cast<float>((shareX > 0) - (shareX < 0)) * kShareTiles;
        px += s;
        py += s * 0.5F;
    }
    if (awayX == 0 && awayY == 0) {
        return;
    }
    px += static_cast<float>((awayX > 0) - (awayX < 0)) * kPersonalSpaceTiles;
    py += static_cast<float>((awayY > 0) - (awayY < 0)) * kPersonalSpaceTiles;
}

/// P15+ DRESS: A BODY WAITING ON ITS WAY FACES WHERE IT'S GOING. The sim's
/// sidestep makes a crowd at a door a single file, and each of them stood
/// looking wherever the last step left them -- the line along the Gull's
/// front read as people staring at the wall. Drawn only, for a body that
/// hasn't moved this step:
///  - with its target close on its own band, it turns to it (a breath off
///    true by its id) and stands a little to one side of the line;
///  - with no errand at all and its face to a solid cell, it turns its
///    back to the wall, a lean either way by its id, and stands off it;
///  - with no errand and the sim's unset facing (BAM 0, due north -- the
///    loiterers along the Gull's front, every one of them squared to the
///    same compass point like a lineup), it turns to its nearest standing
///    neighbour within a tile and a half and stands off the line: the file
///    breaks into knots of two and three talking.
/// Either way it stays inside its own cell, so the file reads as a knot.
/// The sim's facing and tile are untouched. Exposed for the tests, like the
/// nudge.
inline constexpr std::int32_t kWaitFacingReach = 12;

inline bool waitingPose(const sim::WardActor& actor, const sim::TileQuery& tiles,
                        const std::vector<sim::WardActor>& actors, bool talking, float& px, float& py,
                        float& yaw) noexcept {
    if (talking || actor.dead || actor.floored() || actor.x != actor.prevX || actor.y != actor.prevY) {
        return false;
    }
    constexpr float kTurn = 6.28318530717958647692F;
    const std::uint32_t h = static_cast<std::uint32_t>(actor.id) * 2654435761U;
    const float lean = (static_cast<float>((h >> 8U) & 255U) / 255.0F - 0.5F);
    const float aside = (static_cast<float>((h >> 16U) & 255U) / 255.0F - 0.5F) * 0.4F;
    const bool errand = actor.targetX != 0 || actor.targetY != 0 || actor.targetBand != 0;
    float tx = 0.0F;
    float ty = 0.0F;
    float off = 0.0F;
    if (errand) {
        if (actor.targetBand != actor.band || (actor.targetX == actor.x && actor.targetY == actor.y) ||
            std::abs(actor.targetX - actor.x) > kWaitFacingReach ||
            std::abs(actor.targetY - actor.y) > kWaitFacingReach) {
            return false;
        }
        tx = static_cast<float>(actor.targetX - actor.x);
        ty = static_cast<float>(actor.targetY - actor.y);
    } else {
        // The cell its face is to, from the sim's BAM (0 north, clockwise).
        const float face = static_cast<float>(actor.facing) * (kTurn / 65536.0F);
        const auto dx = static_cast<std::int32_t>(std::lround(std::sin(face)));
        const auto dy = static_cast<std::int32_t>(std::lround(-std::cos(face)));
        if ((dx != 0 || dy != 0) && tiles.solid(actor.x + dx, actor.y + dy, actor.band)) {
            tx = static_cast<float>(-dx);
            ty = static_cast<float>(-dy);
            // Off the wall by a hand or two, never out of the cell.
            off = 0.08F + 0.14F * (static_cast<float>((h >> 24U) & 255U) / 255.0F);
        } else if (actor.facing == 0) {
            // The nearest one standing within a tile and a half, the lower
            // id on a tie, so the pick is the same on every machine.
            const sim::WardActor* mate = nullptr;
            std::int32_t best = 0;
            for (const sim::WardActor& other : actors) {
                if (other.id == actor.id || other.band != actor.band || !other.visible() ||
                    other.x != other.prevX || other.y != other.prevY) {
                    continue;
                }
                const std::int32_t ox = other.x - actor.x;
                const std::int32_t oy = other.y - actor.y;
                const std::int32_t d2 = ox * ox + oy * oy;
                if (d2 == 0 || d2 > 2) {
                    continue;
                }
                if (mate == nullptr || d2 < best || (d2 == best && other.id < mate->id)) {
                    mate = &other;
                    best = d2;
                }
            }
            if (mate == nullptr) {
                return false;
            }
            tx = static_cast<float>(mate->x - actor.x);
            ty = static_cast<float>(mate->y - actor.y);
        } else {
            return false;
        }
    }
    const float len = std::sqrt(tx * tx + ty * ty);
    float turned = std::atan2(tx, -ty) + lean * (errand ? 0.5F : 1.4F);
    if (turned < 0.0F) {
        turned += kTurn;
    }
    if (turned >= kTurn) {
        turned -= kTurn;
    }
    yaw = turned;
    px += (-ty * aside + tx * off) / len;
    py += (tx * aside + ty * off) / len;
    return true;
}

/// The placeholder figure for a kind: a closed box figure standing on y = 0,
/// centred on the origin in x and z, facing -Z (north) at yaw 0 with a nose
/// block on the front of the head. People are built 1.875 tiles tall (the
/// reference figure; Instance::scale carries the type's ratio, as it does for
/// a glb) and beasts at their own size. id = actorRigMeshId(kind), version 1.
[[nodiscard]] MeshData buildActorPlaceholder(std::uint8_t kind);

/// Puts every kind's placeholder into the description if it is not there
/// already (checked by id + version, so a per-frame call costs sixteen
/// lookups).
void putActorRigs(SceneDescription& scene);

/// PHASE 6. Puts the figure mesh of every person in `actors` (its mesh id is a
/// figure's) into the description if it is not there already, so the
/// description holds one mesh per look in sight. Call after actorInstances.
/// PHASE 9: and the kit mesh of every body that wears one (gearKey), near or
/// far as its body is.
void putActorFigures(SceneDescription& scene, const std::vector<ActorInstance>& actors);

/// PHASE 9. Dresses a person's instance in a loadout: the look the cap and
/// the coat make (dressedLook) as lookKey and the body mesh, the GearLook's
/// key as gearKey. `look` is the body's own (undressed) look; `far` picks
/// the far body mesh. Nothing else of the instance moves.
void dressInGear(ActorInstance& body, const ActorLook& look, const GearLook& gear, bool far);

/// PHASE 9, VERIFICATION ONLY (--sheet=gear): WHERE THE PLAYER'S OWN FIGURE
/// STANDS. The first tile along the look ray, at about kPlayerFigureDistance
/// tiles (then further, then a tile either side), that a body can
/// stand on at the eye's own band and that the eye can see from its own tile
/// -- so in the Gull the figure stands on the boards between the tables, not
/// in the counter or the wall behind the eye. The point on the ray, in tiles.
/// False when nothing in reach is standable (the figure is then not added).
inline constexpr float kPlayerFigureDistance = 3.6F;
[[nodiscard]] bool playerFigureSpot(const sim::TileQuery& tiles, const render::Camera& eye, std::int32_t band,
                                    float& px, float& py);

/// PHASE 9, VERIFICATION ONLY (--sheet=gear): THE STAGE. Drops from `actors`
/// every body standing within kStageFigureClear tiles of the figure's spot
/// (px, py), within kStageEyeClear of the eye, or in the lane between them
/// (ahead of the eye, short of the figure, within kStageLane of the line), so
/// the crowd neither hems the figure in nor stands across it nor fills the
/// eye. Render-only: the description's list, never the sim's roster.
inline constexpr float kStageFigureClear = 2.2F;
inline constexpr float kStageEyeClear = 2.8F;
inline constexpr float kStageLane = 1.0F;
void clearSheetStage(std::vector<ActorInstance>& actors, const render::Camera& eye, float px, float py);

/// The figure's turn off facing the eye straight on: a three-quarter view,
/// radians clockwise (the figure turns to its own right), so its left side --
/// the shield arm -- comes toward the eye and the right hand's weapon still
/// shows.
inline constexpr float kPlayerFigureThreeQuarter = 0.61F;

/// THE PLAYER'S OWN FIGURE, dressed by `gear` (the caller's gearLookOf(kit,
/// items)), standing at (px, py) tiles on the floor at `surfaceY` and turned
/// to face the eye at a three-quarter angle (kPlayerFigureThreeQuarter), in
/// the idle clip, skinned, white-tinted (the per-pixel
/// light lights it). The body is playerFigureLook() at the Sailor's height;
/// the rig byte is kActorRigProcedural, so the kit is drawn in every build.
/// Pure over its arguments. PHASE 9 ROUND 3: `orbitDegrees` (the capture's
/// --yaw, SessionConfig::figureOrbitDegrees) walks the eye round the figure
/// by that much -- the figure turned the other way on its own spot, so its
/// back (180) and its sides (90, 270) can be judged in the same frame.
[[nodiscard]] ActorInstance playerFigureInstance(const render::Camera& eye, float px, float py, float surfaceY,
                                                 const GearLook& gear, float orbitDegrees = 0.0F);

/// The instance scale of a person of this kind: the figure table's height
/// over the reference person's, the same ratio the sprite sheet draws at --
/// an urchin is 1.30 / 1.875 of a grown body (a child against a 1.8 m adult),
/// the Watch a shade over one. Beasts scale 1 (no glb to scale against).
[[nodiscard]] float actorInstanceScale(sim::WardType type) noexcept;

struct ActorSceneParams {
    /// Bodies further than this from the eye (XZ, tiles) are not instanced
    /// this frame. The chunk cull's own radius.
    float maxDistance = 64.0F;
    /// Bodies inside this radius are skinned (animated); outside they draw
    /// in a rest pose. The software fog's e-folding distance, roughly.
    float skinDistance = 24.0F;
    /// THE SURFACE POOL (render::LampGlow::buildPool; WorldScene::pool()):
    /// what the lamps put on a body standing in their light, the same
    /// number the walls and the cobbles round it wear. Null (a scene with
    /// no pool) falls back to the law's own glow shaped by pooledGlow(),
    /// the way the pieces do.
    const render::LampGlow* pool = nullptr;
    /// THE SPILL (WorldScene::spill): a lit pane's candle on the cells round
    /// it, so a body talking under a lit window is not a silhouette against
    /// it. Null means none.
    const std::map<std::uint64_t, render::Rgb>* spill = nullptr;
    /// PHASE 5: the scene shader lights the bodies per pixel, so their tint is
    /// white and nothing of the light where they stand.
    bool perPixel = false;
};

/// The instances for one frame: every visible ward body and every present
/// tavern body within maxDistance of the eye, in roster order (ward first,
/// then the Gull), each lit by the light where it stands (the same
/// ambient + baked + dynamic glow wardSprites/actorSprites use, folded into
/// Instance::tint). Pure over the session; call putActorRigs on the
/// description once so the placeholders are there to draw.
/// Minimum horizontal eye clearance (tiles) before a same-band actor is
/// culled so the camera never sits inside a point-blank actor's head or torso:
/// body radius (90/256 = 0.3516 tiles) plus camera near-plane margin (~0.10).
/// Keeps brawlers and patrons visible at close-quarters melee/talk range (>= 0.45).
inline constexpr float kMinActorEyeClear = 0.45F;

/// True iff an actor centred at `(px, py)` standing on `surfaceY` with
/// height `height` overlaps the camera eye (placing the camera inside
/// their head/torso). Talking/melee reach (>= 1.0 tile) and actors on
/// other floor bands stay visible.
[[nodiscard]] bool actorOverlapsCameraEye(const render::Camera& view, float px, float py,
                                          float surfaceY, float height) noexcept;

[[nodiscard]] std::vector<ActorInstance> actorInstances(const render::Session& session,
                                                        const render::Camera& view,
                                                        const ActorSceneParams& params = {});

}  // namespace granadad::render3d
