#pragma once

// THE SCENE DESCRIPTION -- the one thing the 3D renderer draws.
//
// Everything the raylib adapter (granadad-render3d-rl) puts on screen comes
// through this struct, and nothing else: meshes as plain vertex arrays,
// textures as plain RGBA bytes, instances as (mesh, transform, tint), a camera
// and a clear colour. It is built by PURE C++ in granadad-render3d-core --
// the chunk mesher, the actor instancer, the viewmodel -- as a function of
// Session state, and it never sees raylib.h.
//
// WHY A DESCRIPTION AND NOT DRAW CALLS. The determinism claim of this project
// stops at the GPU: a frame drawn by a driver cannot be hashed across
// machines, and the plan says so out loud. What CAN be hashed is this struct.
// sceneHash() takes an FNV-1a over its canonical byte image, so two sessions
// driven by the same script must produce identical scene bytes -- the 3D
// equivalent of `CHECK(a.pixels() == b.pixels())`, float-only-from-integers,
// and it runs with no renderer at all. The software rasterizer (llvmpipe) then
// draws the SAME description in the docker gate and its pixels are compared
// byte for byte in-process; the GPU build is proved by stats and by a
// similarity report, never by a hash. See docs/3d (the renderer plan) for the
// three tiers.
//
// SCENE SPACE. raylib's right-handed, Y-up frame at ONE UNIT = ONE TILE:
//
//     X = east   (world x, tiles)
//     Y = up     (world z, in TILES -- render::bandSurface() already scales
//                bands to tiles; sim/vertical_scale.hpp owns the number)
//     Z = south  (world y, tiles)
//
// (east, up, south) is a proper right-handed triple -- east x up = south --
// so the mapping is a rotation, not a mirror, and counter-clockwise triangles
// stay counter-clockwise. Front faces are CCW seen from outside; the adapter
// culls back faces. Yaw follows the body: 0 faces north (-Z) and increases
// CLOCKWISE seen from above, exactly render::Camera's own convention.
//
// MESH IDS are owned by the lane that emits them and never reused for a
// different shape (the adapter caches uploads by id and re-uploads only when
// `version` moves):
//
//     1 .. 999          starter / debug meshes (this header); 900 is the
//                       sky dome -- world_scene.hpp
//     1000 .. 99999     chunk meshes  -- chunk_mesher.hpp
//     100000 .. 199999  actor rigs    -- actor_instances.hpp
//     200000 .. 209999  viewmodel     -- viewmodel.hpp
//     0x00400000 ..     a person's KIT -- figure.hpp (phase 9: what the worn
//       0x007FFFFF      rows put on a body over its own clothes, one rigged
//                       mesh per body shape and GearLook key)
//     0x01000000 ..     rigged people -- figure.hpp (one rest mesh per LOOK:
//                       the id is the base plus the packed look key)
//
// STATIC PIECES (static_pieces.hpp) carry no mesh id at all: a StaticInstance
// names a row of the description's own `pieces` table (a glTF file under the
// static model directory) and the adapter draws the loaded model there, or
// nothing when the file is absent -- the chunk mesh under it is the
// placeholder, always present, so a build without the licensed export sees
// the atlas-textured district it always saw.
//
// Floats are legal here and only here (render-side). Nothing in this header
// is allowed anywhere near simulation state.

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "granadad/render/viewmodel_machine.hpp"

namespace granadad::render {
struct Camera;
}

namespace granadad::render3d {

struct Vec3 {
    float x = 0.0F;
    float y = 0.0F;
    float z = 0.0F;
};

struct Rgba8 {
    std::uint8_t r = 255;
    std::uint8_t g = 255;
    std::uint8_t b = 255;
    std::uint8_t a = 255;
};

/// Mesh id spaces. See the header on who owns which range.
inline constexpr std::uint32_t kStarterGroundMeshId = 1;
inline constexpr std::uint32_t kStarterCubeMeshId = 2;
inline constexpr std::uint32_t kChunkMeshIdBase = 1000;
inline constexpr std::uint32_t kActorMeshIdBase = 100000;
inline constexpr std::uint32_t kViewmodelMeshIdBase = 200000;
/// PHASE 9: the off-hand shields of the viewmodel (viewmodelShieldMeshId,
/// base + ViewmodelShield), past every hand kind's eight part slots
/// (kind * 8 + part) with room for thirty-two kinds, so an appended kind
/// never lands on one. Drawn in the viewmodel pass, in view space; the
/// pass lights a part in this range as a shield (isViewmodelShieldMeshId).
inline constexpr std::uint32_t kViewmodelShieldMeshIdBase = kViewmodelMeshIdBase + 256U;
inline constexpr std::uint32_t kViewmodelShieldMeshIdCount = 8U;
[[nodiscard]] constexpr bool isViewmodelShieldMeshId(std::uint32_t id) noexcept {
    return id >= kViewmodelShieldMeshIdBase && id < kViewmodelShieldMeshIdBase + kViewmodelShieldMeshIdCount;
}
/// PHASE 9 ROUND 5: THE GEAR ON THE GROUND AND THE PITCH'S FURNITURE
/// (ground_items.hpp, groundGearMeshId): world-space meshes -- the shared
/// weapons and shields laid flat, the armour folded, the trestles and the
/// rack -- in sixty-four ids of their own directly after the viewmodel's
/// shields, so nothing in the world is ever read as a viewmodel part.
inline constexpr std::uint32_t kGroundGearMeshIdBase =
    kViewmodelShieldMeshIdBase + kViewmodelShieldMeshIdCount;
inline constexpr std::uint32_t kGroundGearMeshIdCount = 64U;
/// PHASE 11: procedural spell visuals (bolt crystal core, floating status/heal
/// motes, impact bursts). Sixteen ids immediately after ground gear.
inline constexpr std::uint32_t kSpellMeshIdBase =
    kGroundGearMeshIdBase + kGroundGearMeshIdCount;
inline constexpr std::uint32_t kSpellMeshIdCount = 16U;
/// PHASE 15 G1: Tam Sedge's shed skin on the Parlour's boards -- one
/// world-space mesh, the id straight after the spells'.
inline constexpr std::uint32_t kShedSkinMeshId = kSpellMeshIdBase + kSpellMeshIdCount;
/// PHASE 9: a person's kit (figure.hpp, figureKitMeshId): 21 bits of key,
/// near then far, wholly under the people's base.
inline constexpr std::uint32_t kFigureKitMeshIdBase = 0x00400000U;
/// PHASE 6: the procedural people. Above every other range so a look key
/// (26 bits) never meets one; see figure.hpp.
inline constexpr std::uint32_t kFigureMeshIdBase = 0x01000000U;

/// Plain vertex arrays. Indexed triangles, CCW front faces, at most 65535
/// vertices (raylib indexes with unsigned short; a chunk is 16x16 columns so
/// it never gets near that, and an actor rig is a few thousand).
struct MeshData {
    /// Stable identity -- the adapter keys its upload cache on it.
    std::uint32_t id = 0;
    /// Bumped whenever the arrays change (a chunk rebuilt, a recolour when the
    /// time-of-day bucket moves). Same id + same version = nothing re-uploads.
    std::uint32_t version = 0;
    /// xyz per vertex.
    std::vector<float> positions;
    /// uv per vertex. Empty means "all zero" (untextured).
    std::vector<float> texcoords;
    /// A second texture coordinate per vertex, for a mesh that wears a TILING
    /// ATLAS (TextureData::tileU/tileV): the normalised origin of the atlas
    /// cell the vertex's surface lives in. Then `texcoords` are in SURFACE
    /// units (repeats, not 0..1) and the shader folds them into the cell
    /// (rl/shaders.cpp). Empty means a plain mesh and plain texcoords.
    std::vector<float> texcoords2;
    /// Unit normal (xyz) per vertex, in the mesh's own space. The shader's
    /// per-pixel light reads it; the vertex-colour look does not need it, so
    /// empty is allowed and means "up" (0, 1, 0). Hashed with the rest.
    std::vector<float> normals;
    /// rgba per vertex -- the baked light. Until the lighting phase this is
    /// still THE LIGHTING: the scene shader multiplies it in and adds nothing
    /// (SceneShading below is a pass-through by default), so the headless
    /// llvmpipe frame and the GPU frame are the same picture. Empty means
    /// white.
    std::vector<std::uint8_t> colours;
    /// PHASE 6: a RIGGED mesh (a person, figure.hpp). One bone index per
    /// vertex, the vertex weighted wholly to that bone, and `boneRest`: the
    /// rest position of every joint of the skeleton (xyz each) plus one
    /// trailing entry of pose parameters. The positions above are the REST
    /// pose; the adapter poses a copy of them on the CPU (the same
    /// per-body update the glb rigs get) and puts the rest back for the far
    /// bodies. Both empty for every other mesh. Hashed with the rest.
    std::vector<std::uint8_t> bones;
    std::vector<float> boneRest;
    /// Three per triangle.
    std::vector<std::uint16_t> indices;

    [[nodiscard]] std::size_t vertexCount() const noexcept { return positions.size() / 3; }
    [[nodiscard]] std::size_t triangleCount() const noexcept { return indices.size() / 3; }
};

/// An RGBA8 image the adapter uploads once per (id, version). The tile atlas
/// (content/art/custom/tiles.png) and actor skins ride in here.
struct TextureData {
    std::uint32_t id = 0;
    std::uint32_t version = 0;
    int width = 0;
    int height = 0;
    /// R,G,B,A per pixel, top row first -- render::Framebuffer's own order.
    std::vector<std::uint8_t> pixels;
    /// A TILING ATLAS: over zero, the texture is a grid of surface images and
    /// this is the size of one image (without its gutter) in normalised atlas
    /// units; the scene shader then tiles a mesh's texcoords inside the cell
    /// its texcoords2 name. Zero is a plain texture, sampled as it always was.
    float tileU = 0.0F;
    float tileV = 0.0F;
    /// Upload with a mip chain and trilinear filtering (the world's surfaces)
    /// rather than the point-sampled pixel look every other texture keeps.
    bool mipmapped = false;
};

/// One drawn thing: a mesh at a place. Positions arrive as floats DERIVED
/// FROM the sim's Q8 integers at description time and are never written back
/// (the 2026-07-31 ruling quoted in session.cpp's wardSprites).
struct Instance {
    std::uint32_t meshId = 0;
    /// 0 = untextured (the mesh's vertex colours alone).
    std::uint32_t textureId = 0;
    Vec3 position;
    /// Radians, clockwise from above, 0 faces north (-Z).
    float yaw = 0.0F;
    float scale = 1.0F;
    /// Multiplies the vertex colours.
    Rgba8 tint;
    /// How the adapter shades it: kSurfaceLit (the scene shader, everything
    /// until the lighting phase), kSurfaceWater (the harbour's own shader),
    /// kSurfaceSky (the sky shader: the dome, which reads the day's colours
    /// off the description and not off its vertices) or kSurfaceFar (lit by
    /// nothing and fogged by nothing: the skyline ring's own colours).
    std::uint8_t surface = 0;
    /// PHASE 15 (F3): radians about the instance's own forward axis, applied
    /// after the scale and before the yaw -- a half turn hangs a body by its
    /// feet (the Outfall's Hanging Hall). Hashed only when non-zero.
    float roll = 0.0F;
};

inline constexpr std::uint8_t kSurfaceLit = 0;
inline constexpr std::uint8_t kSurfaceWater = 1;
inline constexpr std::uint8_t kSurfaceSky = 2;
inline constexpr std::uint8_t kSurfaceFar = 3;

struct SceneCamera {
    Vec3 position;
    Vec3 target;
    Vec3 up{0.0F, 1.0F, 0.0F};
    /// Vertical field of view in degrees -- what raylib's Camera3D takes.
    float fovyDegrees = 60.0F;
};

/// Which clip a body plays, decided off sim state alone -- see
/// actor_instances.hpp for the table (Activity / moved-this-tick -> clip).
/// THE ORDER IS THE ASSET CONTRACT: content/art/lot-3d/characters/*.glb carry
/// their animations at index 0..7 in exactly this order (idle, walk,
/// punch_l, punch_r, block, hit, recover, death -- the asset lane's job
/// file), so `static_cast<int>(clip)` is the animation index the adapter
/// plays. Nothing may be inserted in the middle.
///
/// PHASE 6 adds TALK as clip index 10: 8 and 9 (a sword swing and a spell
/// blast) are reserved by the same contract and ride unused in the export.
/// A glb with no clip 10 plays its idle for a talker; the procedural people
/// (figure.hpp) gesture.
enum class ActorClip : std::uint8_t {
    Idle,
    Walk,
    PunchLeft,
    PunchRight,
    Block,
    Hit,
    Recover,
    Death,
    Talk = 10,
};
/// How many clips the glb contract numbers (0..7); Talk is the one beyond it.
inline constexpr std::size_t kActorClipCount = 8;

/// ONE BODY, DRAWN. The A lane's unit: a placeholder-or-rig instance plus
/// what it is doing. `instance.meshId` is always the KIND's PLACEHOLDER mesh
/// (actorRigMeshId(kind), which the core puts into the description), so a
/// build without the licensed glb files -- every test, the docker gate --
/// draws a box figure through the generic mesh path; the adapter swaps in
/// the skinned model by the rig's file name when it has one.
struct ActorInstance {
    Instance instance;
    /// The rig index: the sim's WardType value (0..15) for a kind's own look,
    /// or a variant look above that (the townswoman, 16) -- a pure function
    /// of the kind and the actor id (actor_instances.hpp, actorRigFor).
    /// instance.meshId stays the kind's placeholder; actorRigFile(rig) is
    /// the glb the adapter looks for.
    std::uint8_t rig = 0;
    /// PHASE 6: the packed appearance (figure.hpp ActorLook::key) of a
    /// procedural person, 0 for a beast. instance.meshId names the rest
    /// mesh built from it. Hashed.
    std::uint32_t lookKey = 0;
    /// PHASE 9: what the body wears and holds (gear_look.hpp GearLook::key):
    /// the hand's prop, the shield, the jack, the gloves, the boots -- drawn
    /// as the kit mesh figureKitMeshId(look, gear) posed with the body. The
    /// cap and the coat ride in lookKey (dressedLook). 0 for a body that
    /// wears nothing of the Kit's, which is every body before phase 9 and
    /// every body of the ward; hashed ONLY when non-zero, so a description
    /// with no gear in it hashes exactly as it did. A body with a kit is
    /// always drawn as the procedural figure (the glb rigs carry no props).
    std::uint32_t gearKey = 0;
    // --- R3-BODIES: the dress ---
    /// What the licensed body wears over its rig (actor_dress.hpp
    /// ActorDress::key): dyes, girth, garment layers. Render-side only, a
    /// pure function of the rig and the id for a crowd body; 0 is the rig
    /// as exported. Hashed ONLY when non-zero ("DRES").
    std::uint32_t dressKey = 0;
    // --- end R3-BODIES ---
    ActorClip clip = ActorClip::Idle;
    /// Clip frame at 60 per second (one per movement step, which is what
    /// the glb keyframes are baked at): body().stepCount() phase-shifted by
    /// the actor id so a crowd does not march in step. Render-only, derived
    /// from integers, and part of the hash.
    std::uint32_t clipFrame = 0;
    /// Inside the skin radius: the adapter animates the rig. Outside: a rest
    /// pose, no per-body skinning -- the cheap far draw.
    bool skinned = false;
};

/// The glb file (no directory) the adapter loads for this rig, or empty for
/// a rig that only has its placeholder (every beast, today). The names are
/// the asset lane's: content/art/lot-3d/characters/<name>.glb, one skin,
/// animations 0..7 in ActorClip order (8 and 9, a sword swing and a spell
/// blast, ride along unused). Defined in actor_instances.cpp.
[[nodiscard]] std::string_view actorRigFile(std::uint8_t rig) noexcept;

/// True for a clip that plays once and holds its last frame (a corpse stays
/// down); false for one that loops.
[[nodiscard]] constexpr bool actorClipOneShot(ActorClip clip) noexcept {
    return clip == ActorClip::Death || clip == ActorClip::Recover || clip == ActorClip::Hit;
}

/// V LANE. The arms glb (under BackendConfig::modelDir) for a
/// ViewmodelInstance::kind byte, empty for a kind the placeholder arms draw
/// -- declared here, keyed by the byte, so the one raylib TU never includes
/// the sim's weapon header. Defined in viewmodel.cpp beside its typed twin.
[[nodiscard]] std::string_view viewmodelRigFileOf(std::uint8_t kind) noexcept;

/// V LANE. ONE PART OF THE PLAYER'S OWN HANDS, IN VIEW SPACE: +X right, +Y
/// up, -Z forward, the eye at the origin -- the frame the adapter's second
/// 3D pass draws in (a camera at the origin looking down -Z), so the arms
/// ride the camera wherever it points and jolt WITH it, the way a body's
/// own hands do. Rotation is applied roll (about Z), then pitch (about X),
/// then yaw (about Y), then the part is placed; scale first of all. The
/// angles are plain right-handed radians about the VIEW axes -- not the
/// scene's clockwise yaw: positive pitch lifts a part's -Z front upwards,
/// positive yaw turns it towards -X (the left of the frame).
struct ViewmodelPart {
    std::uint32_t meshId = 0;
    Vec3 position;
    /// Radians: x = pitch, y = yaw, z = roll -- see the order above.
    Vec3 rotation;
    float scale = 1.0F;
    /// Multiplies the vertex colours, the Instance rule.
    Rgba8 tint;
};

/// V LANE. THE VIEWMODEL, DRAWN: the placeholder parts (always, in every
/// build) plus what a licensed rig would need instead of them. The adapter
/// draws the parts through the generic mesh path when it has no
/// viewmodel glb for `kind`, and the skinned arms (clip == state, scrubbed
/// or played by `phase`/`stateSteps`) when it does. Hashed whole.
struct ViewmodelInstance {
    /// False leaves the second pass out entirely (a --2d frame, a test that
    /// wants the world alone).
    bool visible = false;
    /// render3d::ViewmodelKind as a byte: which hand model (fists, club,
    /// dagger, sword) -- picks the placeholder set and the glb.
    std::uint8_t kind = 0;
    render::ViewmodelState state = render::ViewmodelState::Idle;
    /// Steps into the state (the machine's own counter).
    std::int32_t stateSteps = 0;
    /// Where in the clip, 0..1: the charge fraction while Charging, the
    /// one-shot's progress while a swing/cast/hit plays, 0 for a loop.
    float phase = 0.0F;
    /// Vertical field of view of the second pass, degrees. Fixed, so the
    /// hands frame the same whatever the world's FOV slider says.
    float fovyDegrees = 55.0F;
    /// THE RIG'S PLACEMENT, the glb path's framing: its origin (the feet)
    /// at rigOffset in view space, turned rigYaw about +Y (radians, the
    /// scene's clockwise convention; a half turn faces the glTF front down
    /// -Z), scaled rigScale, and the whole of it then pitched rigPitch
    /// about the EYE's own X axis (radians, positive lifts what is in front
    /// of the eye) -- the lean-back that brings a body's forearms up from
    /// the bottom of the frame the way a first-person rig is framed, since
    /// the clips are a standing body's and its guard is at its hips. The
    /// adapter composes scale, yaw, offset, pitch in that order.
    Vec3 rigOffset;
    float rigYaw = 0.0F;
    float rigScale = 1.0F;
    float rigPitch = 0.0F;
    /// WHICH CLIP the adapter plays and WHERE in it, 0..1 over the clip's
    /// keyframes: the V lane's own choice per state (a guard held on one
    /// frame of the block clip, a punch scrubbed from its cock, the swing
    /// from there to its end), never the raw state index. Decided in
    /// viewmodel.cpp, so a case can pin it without a renderer.
    std::uint8_t rigClip = 0;
    float rigFrame = 0.0F;
    /// The light where the body stands, as a tint over every part.
    Rgba8 tint;
    /// PHASE 9: the shield on the left fist (viewmodel.hpp ViewmodelShield
    /// as a byte, 0 none). Its part is in `parts` either way and in the
    /// shield id range; hashed ONLY when non-zero, so bare hands hash as
    /// they did.
    std::uint8_t shield = 0;
    /// PHASE 15 (F3): the face worn through the ring (sim::Guise as a byte,
    /// 0 none). Its sleeve is on the arms -- the placeholder arms, which
    /// wear a sleeve, draw instead of the licensed bare ones. Hashed ONLY
    /// when non-zero.
    std::uint8_t guise = 0;
    /// CLIMAX (V10): Gabri's lantern as the licensed camp lantern -- its
    /// row in SceneDescription::pieces, -1 for the placeholder box -- and
    /// the pane it shows (lit warm, or shuttered dark). Hashed ONLY when set.
    std::int32_t lanternPiece = -1;
    float lanternScale = 0.0F;
    Rgba8 lanternPane{0, 0, 0, 0};
    std::vector<ViewmodelPart> parts;
};

/// S LANE. One row of the static-piece table: the glTF file (pack directory
/// and file name, "PolygonGeneric/SM_Bld_Base_Wall_01.gltf") the adapter
/// loads once under BackendConfig::staticDir. The table is the catalogue's
/// (content/raws/world3d/*.json) in its own order, put by the world scene;
/// StaticInstance::piece indexes it. Hashed with the placements, so the
/// description is a function of the tiles AND the catalogue.
struct StaticPieceRef {
    std::string file;
    /// THE LANTERN'S GLASS (the night-light critic's first). The camp
    /// lantern the Docks hang is ONE opaque textured mesh -- its glass is
    /// a swatch of the atlas, not a material -- so no sub-mesh was ever
    /// classed as glass and the hot night tint never reached it: the glass
    /// drew as the dullest tan on the lamp. The catalogue names the glass
    /// by where it is (`glassBand`, the model's own local Y) and what it
    /// wears (`glassUv`, the atlas patch its vertices sample), and the
    /// adapter cuts those triangles into a glass mesh of their own at load
    /// (rl_backend.cpp, applyGlass). Zero everywhere means no cut.
    float glassBandLo = 0.0F;
    float glassBandHi = 0.0F;
    float glassU0 = 0.0F;
    float glassU1 = 0.0F;
    float glassV0 = 0.0F;
    float glassV1 = 0.0F;

    [[nodiscard]] bool cutsGlass() const noexcept { return glassBandHi > glassBandLo; }

    /// THE TRIM (the 2026-10-06 director's bail cord). The same two keys
    /// as the glass -- `trimBand` in the model's own local Y, `trimUv` the
    /// atlas patch -- name triangles the adapter DROPS at load: a hung
    /// lantern's cord is the thing it hangs by, and stood on a table the
    /// same cord pointed a fifth of a metre straight up into nothing. A
    /// trimmed file is its own loaded model (the hung lantern keeps its
    /// cord). Zero everywhere means no trim.
    float trimBandLo = 0.0F;
    float trimBandHi = 0.0F;
    float trimU0 = 0.0F;
    float trimU1 = 0.0F;
    float trimV0 = 0.0F;
    float trimV1 = 0.0F;

    [[nodiscard]] bool cutsTrim() const noexcept { return trimBandHi > trimBandLo; }

    /// Over zero: the adapter squares the mesh's shaft at load
    /// (shaft_square.hpp), this being half its section in the mesh's own
    /// metres. A squared shaft is its own loaded model; the same file may
    /// dress another row as it comes.
    float squareHalf = 0.0F;
    /// PHASE 9 ROUND 4: whether the piece draws into the sun's shadow map
    /// (rl/lighting.cpp's caster pass). True for every catalogue row unless
    /// its row says `castsShadow: false` -- today only the armourer's
    /// pitch's awning (docks-pieces-gear.json), whose morning shade fell
    /// north-west across the piers crossing's landing frame, pinned byte for
    /// byte. (The pitch's procedural trestles, rack and gear are Instances
    /// outside the chunk range and cast no shadow at all; that pass draws
    /// chunks, statics and people.)
    bool castsShadow = true;
};

/// S LANE. ONE SYNTY BUILDING PIECE, PLACED: a wall segment on a wall tile's
/// exposed face, a corner on a corner tile, a door frame in a door gap, a
/// plank over a pier, a barrel against a wall. Positions and yaws come off
/// the integer tile grid through the placement rules in static_pieces.cpp
/// (never off the sim's state), the scale is NON-UNIFORM because the kit's
/// 2.5 m module is fitted to whole tile runs, and the tint is the light where
/// the piece stands times the catalogue's own tint for the role and material
/// -- the same ambient + baked + dynamic light the chunk faces wear.
struct StaticInstance {
    /// Index into SceneDescription::pieces.
    std::uint16_t piece = 0;
    /// static_pieces.hpp's PieceRole as a byte: what rule put it here.
    std::uint8_t role = 0;
    Vec3 position;
    /// Radians, clockwise from above, 0 faces north (-Z) -- the Instance rule.
    float yaw = 0.0F;
    /// Radians about the piece's own X, applied after the scale and before
    /// the yaw: what stands a flat plank quad up as a timber wall.
    float pitch = 0.0F;
    /// Radians about the piece's own Z, applied after the scale and before
    /// the pitch: what stands a plank quad up with its planks ACROSS (a
    /// hull's strakes), and leans it.
    float roll = 0.0F;
    Vec3 scale{1.0F, 1.0F, 1.0F};
    /// The light at the piece's local x = gradientFrom end...
    Rgba8 tint;
    /// ...and at its local x = gradientTo end, blended across the piece so a
    /// wall segment under a lamp is lit along its length the way the cells
    /// it spans are, not as one flat step. Equal ends (or an empty span) are
    /// a flat tint; the GPU adapter blends, the software one averages.
    Rgba8 tint2;
    float gradientFrom = 0.0F;
    float gradientTo = 0.0F;
    /// The second row of the blend, for a flat block lit at its four
    /// corners: tint3 / tint4 are the light at the local z = gradientToZ
    /// edge (over x = gradientFrom .. gradientTo), tint / tint2 the
    /// z = gradientFromZ edge; the adapter blends bilinearly. A run piece
    /// carries tint3 == tint and tint4 == tint2 with an empty Z span.
    Rgba8 tint3;
    Rgba8 tint4;
    float gradientFromZ = 0.0F;
    float gradientToZ = 0.0F;
    /// What a pane of glass in the piece is drawn with: dark (the room
    /// behind it is unlit, or it is day) or the warm lit-window tint. The
    /// world scene decides; the adapter draws it verbatim.
    Rgba8 pane{40, 44, 52, 255};
    /// How the adapter shades the piece: kDrawPlain (the tints alone);
    /// kDrawHalo (the piece's own mesh is NOT drawn at all -- the adapter
    /// draws haloFanMesh() fitted to the piece's local span instead,
    /// gradientFrom..To across and gradientFromZ..ToZ up, a flame's glow);
    /// kDrawShaded (the tint darkened on faces that look down and lifted on
    /// faces that look up, from the mesh's own normals: the volume a prop
    /// needs when nothing lights it); kDrawFaced (kDrawShaded, and the
    /// upright faces take the chunk's own facing factors by their normal,
    /// render::kFacingX east and west, render::kFacingY north and south --
    /// a timber that stands IN a wall reads its two faces apart the way
    /// the wall's own faces do, instead of as one flat cut-out);
    /// kDrawPaneRamp (the mesh not drawn either -- paneRampMesh() fitted to
    /// the same local span, opaque, in `pane`: a window's glass with its
    /// own vertical ramp, hot at the sill).
    std::uint8_t mode = 0;
};

inline constexpr std::uint8_t kDrawPlain = 0;
inline constexpr std::uint8_t kDrawHalo = 1;
inline constexpr std::uint8_t kDrawShaded = 2;
inline constexpr std::uint8_t kDrawFaced = 3;
/// Four, not three: kDrawFaced's three is printed into the blend shader
/// (`pieceMode == 3`), and a ramped pane never reaches that shader --
/// the adapter draws paneRampMesh() itself.
inline constexpr std::uint8_t kDrawPaneRamp = 4;

/// THE HALO IS GEOMETRY, NOT A SHADER. It used to be the flame's quad with a
/// radial alpha in the GL 3.3 blend shader -- which the old rlsw rasterizer had not got, so the
/// headless twin drew the same lamp as a flat pale RECTANGLE with corners in
/// it, and the shipped exe and the gate disagreed about the brightest thing
/// on the street. The critic called it "a quad, not a flame" and was reading
/// the software frame.
///
/// So the falloff lives in vertex colours now, which both rasterizers carry
/// verbatim: a fan of `kHaloFanSegments` wedges over `kHaloFanRings` rings in
/// a UNIT DISC (local XY, z = 0, radius 1), white, its alpha TWO-STOP -- flat
/// and full out to kHaloCoreFraction of the radius (the flame's own hot core,
/// about 0.12 m on a lantern's halo) and then a smooth (1 - t)^2 skirt to
/// exactly nothing at the rim. Zero at the rim is what lets the disc be as
/// wide as the light it stands for: where the far edge of a tipped billboard
/// sinks into the plaster the depth test cuts it, and a cut through alpha 0
/// is a cut nobody can see.
///
/// The adapter uploads it ONCE and fits it to each halo's own local span.
/// Forty-eight segments: the rings' iso-alpha contours are polygons, and at
/// twenty-four their straight edges read on a veiled wall (the round-two
/// player's fifth).
inline constexpr int kHaloFanSegments = 48;
/// Nine rings, not five: the skirt is piecewise linear between rings, and
/// with five the kinks read as facets once a fog lifts the background to
/// grey under a white core (the player's first).
inline constexpr int kHaloFanRings = 12;
/// The flat hot core is a fraction of the SPAN, and the span grew with the
/// pool (static_pieces.cpp, kLanternFlameWidth 1.5 m now): 0.16 of 1.5 is
/// the same 0.24 m core the 0.22 of 1.1 was, so the flame still reads as a
/// flame and only the skirt got longer.
///
/// ROUND TWO: a tenth. The flat core's own edge is a polygon at full alpha,
/// and at 0.16 of a 1.5 m disc it stood past the glass on the plaster.
inline constexpr float kHaloCoreFraction = 0.10F;

/// Fills `mesh.normals` from its triangles: each vertex gets the normalised sum
/// of the (area-weighted) normals of the triangles that use it, counter-
/// clockwise front faces. Exact for the hard-edged quads every mesh here is
/// built from (their corners are not shared between faces); a pure function of
/// the positions and indices, so the scene hash stays a function of the state.
void fillNormals(MeshData& mesh);

[[nodiscard]] MeshData haloFanMesh();

/// THE PANE IS A RAMP, NOT A DECAL. A lit window used to be two stacked
/// flat quads, a "hot" sill band under a "cool" head band, which the critic
/// read as inverted (the head band was the saturated one, the sill the pale
/// one) with a hard seam between -- and the blend shader could not have
/// done better, because glass is drawn flat on purpose and the software
/// rasterizer has no shader at all.
///
/// So the ramp is vertex colour, the halo's own trick: ONE unit quad (local
/// XY, z = 0, 0..1 both ways, facing +Z) in three rows -- the sill row at
/// full white, a knee row at kPaneRampKnee of the height still nearly full,
/// the head row at kPaneRampHead, a deep amber multiplier -- so the adapter
/// draws it in the pane tint through the default material and both
/// rasterizers give the same candle behind glass: brightest at the sill,
/// where the candle stands, easing off to the head. Uploaded once, fitted
/// to each pane's own local span like the halo's fan.
inline constexpr float kPaneRampKnee = 0.38F;
inline constexpr Rgba8 kPaneRampKneeTint{255, 250, 242, 255};
inline constexpr Rgba8 kPaneRampHead{158, 122, 97, 255};

[[nodiscard]] MeshData paneRampMesh();

/// THE SCENE SHADER'S AND THE POST PASS'S UNIFORMS. Every default is a
/// PASS-THROUGH: with a default SceneShading the shader returns texture x tint x
/// vertex colour and the post pass returns the scene as it is, which is
/// exactly the fixed-function look the frame had before the shader pipeline
/// (phase 3 of docs/design/OBLIVION-PLAN.md), so that phase is reviewable as a
/// refactor. Effects arrive by setting these (phase 5), and every one is part
/// of the scene hash.
///
/// None of it is read back and none of it decides gameplay: the simulation's
/// own integer light field is the only authority on who is seen.
struct SceneShading {
    /// 0 = the baked vertex colour alone. 1 = vertex colour times
    /// (ambient + sun x Lambert(normal, sunDirection)). Between is a mix.
    /// Anything over zero also switches the per-pixel point lights on
    /// (SceneDescription::lights): the lighting phase's own flag.
    float lightMix = 0.0F;
    /// Unit vector pointing TOWARD the sun or moon.
    Vec3 sunDirection{0.0F, 1.0F, 0.0F};
    Vec3 sunColour{1.0F, 1.0F, 1.0F};
    /// The hemisphere ambient: this above, `ambientGround` below, mixed by
    /// the normal's up. A negative ground (the default) means "the same as
    /// above": a flat ambient, which is what every description before the
    /// lighting phase meant.
    Vec3 ambientColour{1.0F, 1.0F, 1.0F};
    Vec3 ambientGround{-1.0F, -1.0F, -1.0F};
    /// Exponential distance fog: f = 1 - exp(-density x distance), distance
    /// in tiles from the eye. 0 = none.
    float fogDensity = 0.0F;
    Vec3 fogColour{0.0F, 0.0F, 0.0F};
    /// The point lights' gain, and the render clock their flicker reads, in
    /// seconds. The clock is derived from the session's own step count and
    /// time of day, never from a wall clock, so a scripted capture is the
    /// same frame twice; and it is read by the flicker only, never by the sim.
    float lightGain = 1.0F;
    float lightClock = 0.0F;
    /// P15+ STAGE: how much of the ambient reaches a lit draw that carries
    /// no sky share of its own (a body, a prop -- a lit chunk carries its
    /// own in its vertex alpha). 1 under the sky; the Outfall sets the
    /// shader's own no-sky 0.18, or every body down there took the fill
    /// at five and a half times and went white.
    float openSky = 1.0F;
    /// THE SHADOW MAP. Over zero, the sun or moon (`sunDirection`) casts
    /// into a depth map fitted to the `shadowReach` tiles round the eye, and
    /// a lit pixel in shadow keeps this share of the direct light taken off.
    /// COSMETIC BY RULING (OBLIVION-PLAN 6.3, owner 2026-11-13): the sim's own
    /// integer light field decides stealth and a shadow hides nobody.
    float shadowStrength = 0.0F;
    float shadowReach = 48.0F;
    /// THE SKY. On, the dome (Instance::surface == kSurfaceSky) is drawn by the
    /// sky shader from these: a horizon-to-zenith gradient, the sun and moon
    /// as discs along their directions, stars faded in by `stars`, and one
    /// scrolling layer of cloud (`cloudCover` 0..1, drifted by `cloudClock`).
    bool skyShader = false;
    Vec3 skyZenith{0.0F, 0.0F, 0.0F};
    Vec3 skyHorizon{0.0F, 0.0F, 0.0F};
    /// Where the sun is in the sky (unit; below the horizon is under it) and
    /// the colour of its disc (zero when it is down). `sunDirection` above is the
    /// light that casts -- the sun by day, the moon when the sun is down.
    Vec3 sunSkyDirection{0.0F, 1.0F, 0.0F};
    Vec3 sunDisc{0.0F, 0.0F, 0.0F};
    Vec3 moonDirection{0.0F, -1.0F, 0.0F};
    Vec3 moonDisc{0.0F, 0.0F, 0.0F};
    float stars = 0.0F;
    float cloudCover = 0.0F;
    Vec3 cloudColour{1.0F, 1.0F, 1.0F};
    float cloudClock = 0.0F;
    /// THE HARBOUR. Water (Instance::surface == kSurfaceWater) is drawn by the
    /// water shader: two scrolling normal layers, a Fresnel mix of the sky
    /// and a dark tint, glints of the sun, the moon and the lamps, shore
    /// foam. `waterClock` drifts the layers.
    Vec3 waterShallow{0.0F, 0.0F, 0.0F};
    Vec3 waterDeep{0.0F, 0.0F, 0.0F};
    float waterClock = 0.0F;
    /// Post pass: the scene colour times `exposure`, a bloom of what is over
    /// `bloomThreshold` (strength 0 = none), the tone curve (0 = a clamp, 1 =
    /// the filmic shoulder), the grade, then a vignette of this strength
    /// (0 = none). The defaults leave the picture alone.
    float exposure = 1.0F;
    float vignette = 0.0F;
    float bloom = 0.0F;
    float bloomThreshold = 0.85F;
    float toneCurve = 0.0F;
    float saturation = 1.0F;
    float contrast = 1.0F;
    Vec3 gradeTint{1.0F, 1.0F, 1.0F};
};

/// ONE POINT LIGHT, per pixel: a torch, a lantern, a brazier, a hearth. The
/// source of truth is unchanged (the 27 baked lamps and the tavern's live
/// ones); the renderer reads each as a position and the sim's own curve --
/// `peak * (1 - (d / radius)^2)^2`, zero at the radius and beyond -- the same
/// function render::lampFalloff evaluates in C++ and the stealth field
/// evaluates in integers (a test pins the three together).
/// PHASE 15+ (LANE P). THE ROOM THE EYE STANDS IN, for the adapter's cull:
/// indoors, the street behind the walls is described (it is in reach and
/// in the frustum) but cannot be seen, except through the room's openings.
/// `lo`/`hi` bound the room with its walls, floor and ceiling; each portal
/// is one opening of it (a doorway, a window's wall, a stairwell) as four
/// corners in order round a rectangle. A placed piece is SEEN when its
/// sphere touches the box or the cone from the eye through any portal; the
/// rest are not drawn. Inactive out of doors, and whenever the room could
/// not be closed (room_portals.cpp). The world scene fills it.
struct ScenePortal {
    Vec3 corner[4];
};
struct SceneRoom {
    bool active = false;
    Vec3 lo;
    Vec3 hi;
    std::vector<ScenePortal> portals;
};
struct ScenePointLight {
    Vec3 position;
    /// Linear colour of the flame (warm for fire, whiter for a lantern).
    Vec3 colour{1.0F, 1.0F, 1.0F};
    /// Tiles, from sim::lightRadiusQ4.
    float radius = 0.0F;
    /// 0..1, from sim::lightPeak.
    float peak = 0.0F;
    /// 0 = steady; otherwise a hash of the lamp's identity, the phase of its
    /// flicker (hashed with the render clock, never with sim state).
    std::uint32_t flicker = 0;
    /// How far the flame wavers, as a share of its strength (0.04 on a
    /// shielded lantern, 0.15 on an open fire).
    float flickerDepth = 0.0F;
};

/// The most lights one draw reads: the nearest, chosen per instance by the
/// adapter (OBLIVION-PLAN 6.6: "capped at the 8 nearest" per chunk; twelve
/// here because a tavern is lit by a hearth, a lantern and its candles).
inline constexpr std::size_t kMaxDrawLights = 12;

struct SceneDescription {
    SceneCamera camera;
    /// The shader pipeline's uniforms; a pass-through by default.
    SceneShading shading;
    /// The point lights of the frame, nearest-first picking left to the
    /// adapter. Empty (the default) is the unlit description every frame had
    /// before the lighting phase.
    std::vector<ScenePointLight> lights;
    /// The sky -- what the frame is cleared to before anything draws.
    Rgba8 clearColour{0, 0, 0, 255};
    std::vector<MeshData> meshes;
    std::vector<TextureData> textures;
    std::vector<Instance> instances;
    /// The people, after the world. Hashed like everything else here.
    std::vector<ActorInstance> actors;
    /// The player's own hands, after the people, in their own pass.
    ViewmodelInstance viewmodel;
    /// S LANE. The static-piece table and the pieces placed this frame (only
    /// those within their role's reach of the eye), drawn after the chunks
    /// and before the people. Hashed like everything else here.
    std::vector<StaticPieceRef> pieces;
    std::vector<StaticInstance> statics;
    /// WEATHER. The veils: translucent instances drawn LAST inside the 3D
    /// pass -- after the people and the deferred glass, before the hands --
    /// with the depth test on, so whatever stands nearer than a veil is
    /// clear of it and whatever stands beyond it is seen through it. The
    /// harbour fog is one of these (world_scene.hpp, buildVeil): nested
    /// shells round the eye, far to near. Empty in clear weather, which is
    /// every frame drawn before the weather lane. Hashed like everything
    /// else here.
    std::vector<Instance> veils;
    /// PHASE 15+ (LANE P): the room the eye stands in (SceneRoom), or
    /// none. A culling hint, NOT in sceneHash: it changes what the adapter
    /// draws, never the picture.
    SceneRoom room;

    [[nodiscard]] const MeshData* findMesh(std::uint32_t id) const noexcept;
    [[nodiscard]] MeshData* findMesh(std::uint32_t id) noexcept;
    /// Adds or replaces the mesh with this id.
    void putMesh(MeshData mesh);
    /// Drops the mesh with this id, if it is here. The adapter keeps its
    /// upload (nothing references it), and the description is once again
    /// what it was before the mesh was put.
    void removeMesh(std::uint32_t id);
    void putTexture(TextureData texture);
};

/// FNV-1a, 64-bit, streamed. The hash every determinism claim on this side of
/// the line rests on, so it is spelled out rather than borrowed.
class Fnv1a64 {
public:
    static constexpr std::uint64_t kOffset = 0xCBF29CE484222325ULL;
    static constexpr std::uint64_t kPrime = 0x100000001B3ULL;

    void mix(const void* bytes, std::size_t count) noexcept;
    void mixU8(std::uint8_t value) noexcept { mix(&value, 1); }
    void mixU16(std::uint16_t value) noexcept;
    void mixU32(std::uint32_t value) noexcept;
    void mixU64(std::uint64_t value) noexcept;
    void mixI32(std::int32_t value) noexcept { mixU32(static_cast<std::uint32_t>(value)); }
    /// The float's IEEE bit pattern, so -0.0 and 0.0 hash apart on purpose:
    /// a description that differs in a sign bit is a different description.
    void mixF32(float value) noexcept;

    [[nodiscard]] std::uint64_t value() const noexcept { return hash_; }

private:
    std::uint64_t hash_ = kOffset;
};

/// The canonical byte image of a description, hashed. Field by field, in a
/// fixed order, with every count written before the bytes it counts -- never
/// a memcpy of a struct, so padding and layout cannot leak in.
[[nodiscard]] std::uint64_t sceneHash(const SceneDescription& scene) noexcept;

/// The camera adapter: render::Camera (x east, y south, z up in tiles; yaw
/// BAM-derived radians clockwise from north; pitch radians positive up;
/// tan(half horizontal fov)) into scene space. `aspect` is the frame's
/// width/height -- the vertical fov raylib wants is derived from the
/// horizontal one the settings page carries.
[[nodiscard]] SceneCamera cameraFrom(const render::Camera& camera, float aspect) noexcept;

/// World tiles (east, south, up) to scene space. The one place the axis swap
/// is written down.
[[nodiscard]] constexpr Vec3 toScene(float east, float south, float up) noexcept {
    return Vec3{east, up, south};
}

}  // namespace granadad::render3d
