#pragma once

// THE WORLD SCENE -- the Docks as a SceneDescription, frame after frame.
//
// This is what replaced the starter scene under the HUD. It owns the chunk
// geometries (built once, from the tiles), recolours them when the clock's
// minute bucket or the dynamic lamp set moves, rewrites the instances every
// frame (only the chunks near the eye), places the sky dome on the eye and
// sets the camera from the body's own render::Camera -- Session::camera(),
// which is Camera::fromBody over the sim's Q8 position, BAM yaw and pitch
// and the settings page's field of view, with the combat pitch impulses
// composed in. Nothing here is written back; floats derived from integers,
// render-side only.
//
// THE SKY is geometry, not a clear: a dome (a cylinder with a lid) of radius
// kSkyRadius centred on the eye, coloured per vertex from the day curve --
// skyHorizon at eye level, skyTop overhead -- so it is pitch-correct, it is
// part of the hashed description, and it needs nothing from the adapter.
// The clear colour is the horizon too, for the strip under the dome's rim.
// The clear day's own fog is NOT here: the old rlsw rasterizer had no shader for it and a
// multiply can't add the fog colour in; the GPU path's fog shader is the
// render lane's, and until then the district reads sharp to its far end.
//
// THE WEATHER'S FOG IS, as geometry (WEATHER, roadmap 21a): what a fog or an
// overcast adds over the clear day is drawn as THE VEIL -- nested translucent
// shells round the eye, coloured the fog's colour, each shell's alpha the
// fog between it and the shell inside it, drawn far to near after everything
// else in the pass with the depth test on. Whatever stands inside a shell is
// clear of it; whatever stands beyond it is seen through it; the sky beyond
// them all is seen through the lot. No shader, so the headless frame and the GPU
// frame are the same picture, the way every other pixel of this pass is. It
// is banded where a shader would be smooth -- nineteen steps out to fifty-six
// tiles, closer together where the eye can tell -- and it is only ever
// ADDED: a clear frame has no veil and is the frame it was.
//
// THE STATIC PIECES (static_pieces.hpp) ride here too: placed once from the
// tiles and the catalogue when the chunks are built, lit per lighting bucket
// exactly as the chunk faces are (ambient + baked + dynamic, times the
// facing factor), and written into scene.statics every frame -- only those
// within their role's reach of the eye, the cheap cull -- with the
// catalogue's piece table beside them. No catalogue: no pieces, and the
// description is what it was before the lane.

#include <algorithm>
#include <cstdint>
#include <map>
#include <vector>

#include "granadad/render/lamps.hpp"
#include "granadad/render/lighting.hpp"
#include "granadad/render3d/chunk_mesher.hpp"
#include "granadad/render3d/room_portals.hpp"  // PHASE 15+ (LANE P)
#include "granadad/render3d/scene.hpp"
#include "granadad/render3d/static_pieces.hpp"

namespace granadad::render {
struct Camera;
class LampGlow;
class TileAtlas;
}  // namespace granadad::render

namespace granadad::render3d {

/// The sky dome's mesh id: in the starter/debug range, above the two
/// starter meshes, below the chunks.
inline constexpr std::uint32_t kSkyMeshId = 900;
/// WEATHER. The veil's mesh id, beside the sky's.
inline constexpr std::uint32_t kVeilMeshId = 901;
/// THE SKYLINE RING's mesh id (buildSkyline), beside them.
inline constexpr std::uint32_t kSkylineMeshId = 902;
/// The ring's radius in tiles: inside the dome, outside any street.
inline constexpr float kSkylineRadius = 330.0F;
/// Dome radius in tiles. Must clear the far plane (512) with the dome's
/// height on top, and exceed the farthest geometry from any eye in the
/// district (the authored Docks are 192x128 tiles: nothing is 300 away).
inline constexpr float kSkyRadius = 400.0F;
inline constexpr float kSkyHeight = 220.0F;

/// The sky dome for a time of day: its version is the minute bucket. The
/// one-argument form is the clear sky.
[[nodiscard]] MeshData buildSkyDome(int timeOfDaySeconds);
[[nodiscard]] MeshData buildSkyDome(int timeOfDaySeconds, const render::Weather& weather);
[[nodiscard]] std::uint32_t skyDomeVersion(int timeOfDaySeconds) noexcept;

/// THE SKYLINE RING (OBLIVION-PLAN 6.5, "distance"): the far horizon the
/// district stands in, from DOCKS-GAZETTEER's own words. The ground climbs to
/// the south ("up-slope", Saltgate Rise z11 to z13) to the INNER WALL with its
/// gate and two towers ("somewhere up-slope to the south"), the PALACE "standing
/// tall at the far end of the city" is a silhouette and nothing more, and the
/// harbour to the north is low water with a far headland. Coloured by the day
/// curve and hazed toward the horizon colour, so it is a fogged ring that holds
/// the far streets against something. Centred on the eye like the dome; its
/// version is the sky's.
[[nodiscard]] MeshData buildSkyline(int timeOfDaySeconds, const render::Weather& weather);
/// The ring's silhouette height above the eye at an angle (radians, 0 = east,
/// pi/2 = south), in tiles. Exposed so a test can pin where the wall and the
/// palace stand.
[[nodiscard]] float skylineHeight(float angle) noexcept;

/// WEATHER. The veil for a sky: the shells, far to near, each ring coloured
/// the fog's colour below the horizon and the sky's own colour at its
/// elevation above it (so the sky seen through every shell is still the
/// sky), each shell's alpha 1 - exp(-veil * (its radius - the one inside)).
/// Empty (no vertices) when sky.veil is zero. `version` is the caller's
/// bucket, the sky dome's own.
[[nodiscard]] MeshData buildVeil(const render::SkyState& sky, std::uint32_t version);
/// The shell radii the veil is built on, in tiles, nearest first. Exposed
/// so a test can pin the far-to-near order and the reach.
[[nodiscard]] std::size_t veilShellCount() noexcept;
[[nodiscard]] float veilShellRadius(std::size_t shell) noexcept;

/// THE LANTERN'S METAL AFTER DARK (world_scene.cpp says why): the light a
/// lamp's cap, cage and base are capped at at night, so its glass out-values
/// them. The hung lanterns' relight and the table lantern (ground_items.cpp)
/// read the one number.
inline constexpr float kLampMetalNightCap = 0.5F;

/// A FLAME'S HALO BY THE HOUR: `own` with its alpha full at night, a small
/// share of itself at noon, and the wind's share off it
/// (SkyState::haloScale, 1 in still air). One rule for every lamp's halo
/// the world places and for a lantern lying on a table.
[[nodiscard]] Rgba8 flameGlowByHour(Rgba8 own, const render::SkyState& sky) noexcept;

/// A HALO FACED TO THE EYE: `at` (a kDrawHalo instance of `spec`, the flame
/// quad, at its own scale) turned about `anchor` -- the flame -- to face
/// `eye` in three dimensions, floated a little toward it, and faded by the
/// eye's distance and the fog (`veil`, SkyState::veil). The world scene's
/// own billboard rule, shared with the table lantern's halo.
void faceHaloToEye(StaticInstance& at, const PieceSpec& spec, Vec3 anchor, Vec3 eye, float veil) noexcept;

struct WorldSceneParams {
    /// Seconds since midnight, from the session's clock.
    int timeOfDaySeconds = 12 * 3600;
    /// WEATHER. Session::weather(). The default is the clear sky.
    render::Weather weather;
    /// Lights that come and go: Session::tavernLights().
    std::vector<render::Lamp> dynamicLamps;
    /// The reach of a piece that names none of its own, in tiles (the static
    /// pieces; the chunks have their own, below).
    float maxDistance = 64.0F;
    /// How far chunks are drawn (their nearest edge from the eye). The
    /// software pass stopped its rays at 54; the 3D district draws whole (it
    /// is 192 x 128 tiles) and what is far is the far level of detail.
    /// `maxDistance` above stays the reach of the pieces that name none.
    float chunkDistance = 160.0F;
    /// Chunks whose nearest edge is further than this are drawn from their
    /// far geometry (Detail::Far); those within `nearDistance` from the near
    /// one. Between the two a chunk keeps the level it has (hysteresis), so
    /// a chunk at the boundary does not flicker between them.
    float farDistance = 46.0F;
    float nearDistance = 38.0F;
    /// The pitched roofs (chunk_mesher.hpp). Off draws the flat decks alone.
    bool pitchedRoofs = true;
    /// PHASE 5, LIGHTING AND ATMOSPHERE (docs/design/OBLIVION-PLAN.md 6.6-6.8).
    /// On: the light is the scene shader's, per pixel -- the lamps and the lit
    /// windows are point lights in the description (SceneDescription::lights),
    /// the sun and moon come from the clock (light_model.hpp, atmosphereAt), the
    /// fog is a shader and not a veil, the dome is the sky shader's, and the
    /// harbour is its own mesh for the water shader. A chunk's vertex colour is
    /// then what the surface is and nothing of the hour. Off (the default) is the
    /// vertex-colour light every frame had before the phase, which the existing
    /// frame tests and the 2D-under-3D paths still draw.
    bool perPixel = false;
    /// The render clock the lamps' flicker reads, in seconds (never sim state).
    float renderClock = 0.0F;
};

struct WorldSceneStats {
    std::size_t chunksBuilt = 0;
    std::size_t chunksWithGeometry = 0;
    std::size_t chunksInstanced = 0;
    /// How many of the instanced chunks were drawn from their far geometry,
    /// and how many roof levels were drawn.
    std::size_t chunksFar = 0;
    std::size_t roofsInstanced = 0;
    std::size_t trianglesBuilt = 0;
    std::size_t meshesRecoloured = 0;
    bool anyTruncated = false;
    /// S LANE. Pieces placed over the whole district, pieces inside their
    /// reach this frame, pieces described this frame (inside the reach AND
    /// the frustum), and how many times the placements were relit (once
    /// per lighting bucket, never per frame).
    std::size_t piecesPlaced = 0;
    std::size_t piecesInReach = 0;
    std::size_t piecesInstanced = 0;
    std::size_t piecesRelit = 0;
};

class WorldScene {
public:
    /// Borrows all of them for its lifetime. `glow` may be null (ambient
    /// only). `catalogue` may be null (no static pieces); with one, `lamps`
    /// is the baked lamp list the lamp pieces stand at (null = none).
    WorldScene(const sim::TileQuery& tiles, const render::TileAtlas& atlas,
               const render::LampGlow* glow, const StaticCatalogue* catalogue = nullptr,
               const std::vector<render::Lamp>* lamps = nullptr);

    /// Builds every chunk's geometry. Called by the first refresh() if the
    /// caller did not; separate so a loading step can pay for it up front.
    void buildAll();

    /// Marks a chunk's geometry stale (a door, a fluid change). It rebuilds
    /// on the next refresh with its rebuild count bumped.
    void invalidate(ChunkKey key);

    /// The frame: meshes whose version moved are re-coloured and put into
    /// `scene`, the instances are rewritten, the sky is placed, the camera
    /// and the clear colour are set.
    void refresh(SceneDescription& scene, const render::Camera& camera, float aspect,
                 const WorldSceneParams& params);

    [[nodiscard]] const WorldSceneStats& stats() const noexcept { return stats_; }
    [[nodiscard]] const ChunkMaterials& materials() const noexcept { return materials_; }
    /// Every piece placed over the district (built with the chunks), and
    /// the rule counts behind them.
    [[nodiscard]] const std::vector<StaticPlacement>& placements() const noexcept {
        return placements_.placements;
    }
    [[nodiscard]] const StaticPlacementStats& placementStats() const noexcept {
        return placements_.stats;
    }
    /// TEST SUPPORT (the critic's first: a screenshot's own hour must not be
    /// frozen). The pane tint the most recent relightPieces() actually wrote
    /// for placement `i` -- litTints_'s own pane slot -- so a case can check
    /// what a relight produced without threading the result through the
    /// eye's reach and frustum the way scene.statics does. `i` must be a
    /// valid index into placements(), after at least one refresh().
    [[nodiscard]] Rgba8 relitPaneTint(std::size_t i) const noexcept {
        return litTints_[i * kLitSlots + 4];
    }
    /// The relit tint of placement `i` at its local corner `slot` (0..3):
    /// what the adapter blends between. A run piece's two ends are slots 0
    /// and 1.
    [[nodiscard]] Rgba8 relitTint(std::size_t i, std::size_t slot = 0) const noexcept {
        return litTints_[i * kLitSlots + std::min<std::size_t>(slot, 3)];
    }
    /// THE SURFACE POOL (render::LampGlow::buildPool): what the lamps put
    /// on every surface this scene colours, built once from the lamp list
    /// it was given. Null when it was given none.
    [[nodiscard]] const render::LampGlow* pool() const noexcept {
        return hasPool_ ? &pool_ : nullptr;
    }

private:
    struct Slot {
        ChunkGeometry geometry;
        /// The far geometry, built the first time the chunk is far.
        ChunkGeometry farGeometry;
        bool farBuilt = false;
        /// Which level of detail the chunk is drawn at now.
        bool useFar = false;
        std::uint32_t rebuildCount = 0;
        bool built = false;
        bool stale = true;
        /// The version the mesh in the scene carries, 0 = not put yet.
        std::uint32_t putVersion = 0;
        /// Whether the near and far geometries hold standing water: -1 not
        /// yet looked, 0 none, 1 some (the lit colour stage's water mesh).
        signed char hasWater[2] = {-1, -1};
        /// Bounds in scene space, for the distance cull.
        float minX = 0.0F, minY = 0.0F, minZ = 0.0F;
        float maxX = 0.0F, maxY = 0.0F, maxZ = 0.0F;
    };

    [[nodiscard]] Slot& slot(ChunkKey key) noexcept;
    void build(Slot& s, ChunkKey key);
    void placePieces();
    void relightPieces(const ChunkLighting& lighting);
    /// Whether placement `p`'s pane is up under this lighting: lit by a lamp
    /// that reaches its room, or by the light law at this hour.
    [[nodiscard]] bool paneUpUnder(const StaticPlacement& p, const ChunkLighting& lighting,
                                   bool night, float hour) const noexcept;
    /// THE SPILL MAP: the candle every pane that is up lays on the cells
    /// round it -- its own wall cell in full at the candle's strength,
    /// three tiles along the wall and three out into the street easing to
    /// nothing (world_scene.cpp kSpillSide*/kSpillOut*) -- rebuilt when the
    /// lighting bucket moves, read by the chunk colour stage, the piece
    /// relight, the bodies and the ground items.
    void buildSpill(const ChunkLighting& lighting);

    const sim::TileQuery* tiles_;
    const render::TileAtlas* atlas_;
    const render::LampGlow* glow_;
    ChunkMaterials materials_;
    std::int32_t chunksAcross_ = 0;
    std::int32_t chunksDown_ = 0;
    std::vector<Slot> slots_;
    bool texturePut_ = false;
    std::uint32_t skyVersionPut_ = 0;
    WorldSceneStats stats_;
    const StaticCatalogue* catalogue_ = nullptr;
    const std::vector<render::Lamp>* lamps_ = nullptr;
    render::LampGlow pool_;
    bool hasPool_ = false;
    StaticPlacements placements_;
    bool piecesPlaced_ = false;
    /// The lit tints per placement -- the four blend corners and the pane
    /// -- for the lighting bucket `litVersion_`.
    static constexpr std::size_t kLitSlots = 5;
    std::vector<Rgba8> litTints_;
    std::uint32_t litVersion_ = 0;
    std::map<std::uint64_t, render::Rgb> spill_;
    /// PHASE 5. The candle behind every lit pane as a point light, rebuilt
    /// when the lighting bucket (the minute, the weather) moves.
    std::vector<ScenePointLight> windowLights_;
    std::uint32_t windowBucket_ = 0;
    void buildWindowLights(const ChunkLighting& lighting);
    /// PHASE 15+ (LANE P): the room the eye stands in (scene.room).
    RoomFinder room_;

public:
    [[nodiscard]] const std::map<std::uint64_t, render::Rgb>& spill() const noexcept {
        return spill_;
    }
};

}  // namespace granadad::render3d
