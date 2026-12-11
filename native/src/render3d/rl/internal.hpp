#pragma once

// THE ADAPTER'S PRIVATE HEADER. Everything under src/render3d/rl/ includes
// raylib.h through this file, and nothing outside this folder ever does: the
// public contract is include/granadad/render3d/backend.hpp. See that header
// for why raylib's global names (Rectangle, Camera, CloseWindow...) are kept
// off every other translation unit.
//
// The adapter is one class, Backend::Impl, whose members are defined across
// the files of this folder -- the same shape as render/session*.cpp:
//
//   context.cpp    the window: open, close, the frame's begin and overlay
//   resources.cpp  meshes and textures on the GPU, the default material, release
//   shaders.cpp    the GLSL sources and their loaders
//   models.cpp     glb rigs, glTF pieces, the glass cut, the trim
//   pieces.cpp     drawing a static building piece (S lane)
//   passes.cpp     the 3D pass of a SceneDescription: instances, bodies
//   viewmodel_pass.cpp   the player's hands (V lane)
//   offscreen.cpp  the offscreen scene target and the post pass
//   capture.cpp    the one place a frame is read back
//   input.cpp      keys, mouse and the HID vocabulary

#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "granadad/render/framebuffer.hpp"
#include "granadad/render/voxel_classify.hpp"
#include "granadad/render3d/actor_dress.hpp"
#include "granadad/render3d/backend.hpp"
#include "granadad/render3d/figure.hpp"
#include "granadad/render3d/shaft_square.hpp"

namespace granadad::render3d::rl {

/// Whether this build's raylib platform can open a context with no window and
/// no display server. Only the SDL platform can: SDL's `offscreen` video
/// driver creates a desktop GL 3.3 core context through EGL, which on a box
/// with no GPU is Mesa's llvmpipe. The shipped .exe's GLFW platform cannot, and
/// does not need to.
#if defined(PLATFORM_DESKTOP_SDL)
constexpr bool kHeadlessCapable = true;
#else
constexpr bool kHeadlessCapable = false;
#endif

struct CachedMesh {
    std::uint32_t version = 0;
    Mesh mesh{};
    /// The mesh's own bounds (scene space for a chunk, whose transform is the
    /// identity): which point lights reach it, and whether it can shade the
    /// frame from the sun.
    Vec3 lo{};
    Vec3 hi{};
    /// PHASE 6: a rigged mesh (a person, figure.hpp) keeps its REST arrays so
    /// a near body can be posed on the CPU and written over the GPU's copy,
    /// the way UpdateModelAnimation does for a glb. `posed` says the GPU
    /// holds a pose, not the rest: the next far draw puts the rest back.
    std::vector<float> restPositions;
    std::vector<float> restNormals;
    std::vector<std::uint8_t> bones;
    std::vector<Vec3> joints;
    bool posed = false;
    /// PHASE 15+ (LANE P): WHICH pose the GPU holds while `posed` --
    /// figurePoseKey(clip, frame). A body whose pose is already there (the
    /// same body in the colour pass after the shadow pass, or two bodies of
    /// one look on the same frame of the same clip) draws without skinning
    /// and uploading it again: the bytes on the card are the same.
    std::uint64_t poseKey = 0;
};

/// PHASE 15+ (LANE P): a skinned pose's identity, for the caches above and
/// on RigModel. The pose is a pure function of the clip and its frame.
[[nodiscard]] constexpr std::uint64_t figurePoseKey(std::uint32_t clip, std::uint32_t frame) noexcept {
    return (static_cast<std::uint64_t>(clip) << 32U) | frame;
}

/// The texture slot the shadow map is bound to, beside the material's own
/// twelve maps (raylib's own shadow-map example uses ten).
constexpr int kShadowSlot = 10;
/// PHASE 15+ (LANE P): the most bones the skin shaders hold (skin_gpu.cpp).
constexpr int kSkinMaxBones = 64;

/// Where the lit shaders' shared uniforms are (shaders.cpp kLitHeader); -1
/// where a shader has none (the compiler drops what a shader does not read).
struct LitLocs {
    int lightMix = -1;
    int sunDirection = -1;
    int sunColour = -1;
    int ambientColour = -1;
    int ambientGround = -1;
    int fogDensity = -1;
    int fogColour = -1;
    int lightGain = -1;
    int lightClock = -1;
    int openSky = -1;
    int lightCount = -1;
    int lightPosR = -1;
    int lightColPeak = -1;
    int lightFlick = -1;
    int shadowMap = -1;
    int matLightVP = -1;
    int shadowStrength = -1;
    int shadowTexel = -1;
    int emissive = -1;
    int unlit = -1;
};
[[nodiscard]] LitLocs fetchLitLocs(const Shader& shader);

struct SkyLocs {
    int zenith = -1, horizon = -1, sunDirection = -1, sunDisc = -1, moonDirection = -1,
        moonDisc = -1, stars = -1, cloudCover = -1, cloudColour = -1, cloudClock = -1;
};
struct WaterLocs {
    int viewPos = -1, zenith = -1, horizon = -1, shallow = -1, deep = -1, clock = -1;
};

struct CachedTexture {
    std::uint32_t version = 0;
    Texture2D texture{};
    /// TextureData::tileU/tileV: a tiling atlas's cell, 0 for a plain texture.
    float tileU = 0.0F;
    float tileV = 0.0F;
};

/// A glb rig, loaded once per FILE (several WardTypes share a file) and
/// animated in place: UpdateModelAnimation writes the pose into the model's
/// own animVertices, so one model serves every body of its kind as long as
/// update and draw stay paired per body, which they do below.
struct RigModel {
    Model model{};
    ModelAnimation* clips = nullptr;
    int clipCount = 0;
    bool loaded = false;
    /// True while the model holds a skinned pose: the rest pose is put back
    /// once per pass before the unskinned bodies draw.
    bool posed = false;
    /// PHASE 15+ (LANE P): which pose it holds while `posed`
    /// (figurePoseKey of the clip index and keyframe), so a body whose pose
    /// is already in the model skips UpdateModelAnimation -- raylib skins
    /// every vertex on the CPU and re-uploads it per call.
    std::uint64_t poseKey = 0;
    /// ...and whether its NORMALS hold that pose too: the shadow pass poses
    /// the positions alone (depth reads nothing else), and the colour pass
    /// then adds the normals.
    bool normalsPosed = false;
    /// PHASE 15 G1: THE HANDS' SLEEVE, DYED. A guise's sleeve on the licensed
    /// arms: a copy of the arms' own palette texture per guise byte, with
    /// the cells only the sleeve samples (never the hand's) recoloured --
    /// the Watch's blue, a priest's white. Built on first use; index 0 is
    /// the arms' own. Only the hand rigs use these. The palette is decoded
    /// on the CPU from the file's own embedded image (`path`), never read
    /// back from the GPU.
    std::vector<Texture2D> dyed;
    /// The file the rig was loaded from.
    std::string path;
    /// Its palette could not be decoded: the sleeve keeps the arms' own.
    bool undyeable = false;
    /// The left hand's bone (the lantern hangs from it), -1 unknown.
    int handLBone = -1;
    // --- R3-BODIES ---
    /// THE STANDING IDLE. The exports' clip 0 is a fighter's crouch, which
    /// is what the street's idlers stood in. Built at first use from the
    /// rig's own bind pose: the arms down at the sides, a little forward,
    /// the elbows soft, a slow breath through the shoulders. Owned here
    /// (the frames point into standPoses), never handed to raylib to free.
    std::vector<Transform> standPoses;
    std::vector<Transform*> standFrames;
    ModelAnimation stand{};
    bool standTried = false;
    /// The rest pose has been put on the model at least once (a far body
    /// drawn before any near one stood in the export's T-pose).
    bool restSet = false;
    /// kDressBoneNames in this rig's skeleton, -1 missing.
    std::vector<int> dressBones;
    // --- end R3-BODIES ---
    /// PHASE 15+ (LANE P): GPU SKINNING (skin_gpu.cpp). The crowd's bodies
    /// are skinned by the skin shaders from the bind pose the mesh was
    /// loaded with, one draw per body: the bone indices and weights live in
    /// two extra buffers on the mesh's own VAO (`gpuBuffers`), and each pose
    /// the crowd shows is worked out once (`gpuPoses`, by figurePoseKey) and
    /// sent as uniforms. `gpuPose*` is what the CPU path's buffer would hold
    /// -- nothing (the bind pose, `gpuPoseValid` false) or the pose of
    /// `gpuClip` / `gpuFrame` -- so a body draws exactly what it drew when
    /// the vertices were skinned on the CPU.
    struct GpuPose {
        std::vector<Matrix> bones;
    };
    bool gpuReady = false;
    bool gpuFailed = false;
    std::vector<unsigned int> gpuBuffers;
    std::map<std::uint64_t, GpuPose> gpuPoses;
    std::vector<Matrix> gpuBindInverse;
    bool gpuPoseValid = false;
    int gpuClip = 0;
    int gpuFrame = 0;
    /// WAVE 3 (R3-BODIES x LANE P): the dress's garment layers on THIS rig,
    /// skinned by the skin shaders like the body -- one mesh per (layer,
    /// cloth), its slots mapped onto this skeleton's bones at upload, the
    /// indices and weights on two extra buffers of its own VAO. `gpu` false
    /// (a vertex whose bones the rig lacks) draws on the CPU instead.
    struct DressSkin {
        Mesh mesh{};
        std::vector<unsigned int> vbos;
        bool ready = false;
        bool gpu = false;
        /// PERF3: the bind pose, bones and weights the GPU skins it from,
        /// kept so the shadow map can pose it once on the CPU (castFor).
        std::vector<float> castPositions;
        std::vector<unsigned char> castBones;
        std::vector<float> castWeights;
    };
    std::map<std::uint32_t, DressSkin> dressSkins;
    /// CLIMAX (V5): per dress key, the attachment bones its draw collapses
    /// (the rig's own hair under another cut, a beard shaved), bit per bone.
    std::map<std::uint32_t, std::uint64_t> hideMasks;
};

/// WAVE 3: the clip a pose id names -- the export's clips by index, and the
/// R3 standing idle as one past the last (`rig.clipCount`), so the pose
/// keys of the stand and of clip 0 never meet.
[[nodiscard]] inline const ModelAnimation& rigAnim(const RigModel& rig, int poseClip) noexcept {
    return poseClip >= rig.clipCount ? rig.stand : rig.clips[poseClip];
}

/// S LANE. One building piece, loaded once per file. `baseColour` keeps each
/// material's own colour factor (the water's 0.7 alpha, a glass pane's) so
/// the instance tint multiplies it rather than replacing it per draw.
struct StaticModel {
    Model model{};
    bool loaded = false;
    std::vector<Color> baseColour;
    /// Per mesh: its material's alpha is under 255 -- drawn in the late pass.
    std::vector<bool> translucent;
    /// Per mesh: translucent AND untextured -- a pane of glass, drawn with
    /// the instance's pane tint (dark by day and over an unlit room, warm
    /// over a lit room at night) rather than as a white wash over the wall
    /// the chunk mesh puts behind it.
    std::vector<bool> glass;
    /// Which meshes were rebuilt with the glass ramp in their vertex
    /// colours (applyGlass): the pane tint multiplies the ramp in the shader.
    std::vector<bool> ramped;
    /// Whether a catalogue glass cut has been applied to this model. The
    /// cache is by file and two rows can share one (the hung lantern and
    /// the kit's carried one): whichever loads first, the first ref that
    /// names a cut gets it applied.
    bool glassCut = false;
    /// PHASE 15+ (LANE P): a sphere round every mesh of the model, in the
    /// model's own space, for the colour pass's frustum test. Built on the
    /// first draw; padded, so a piece is only ever skipped when no part of
    /// it can reach the screen.
    bool boundsReady = false;
    Vector3 boundsCentre{};
    float boundsRadius = 0.0F;
    /// CLIMAX (round 2): the unpadded box, for the eye's push off props.
    Vector3 boundsLo{};
    Vector3 boundsHi{};
    /// PHASE 15+ (LANE P): the order this model was first queued for the
    /// instanced draw this frame (instanced_pieces.cpp). The runs sort by it,
    /// not by the model's address, so the draw order -- and so every depth
    /// tie -- is the same every run, not wherever the heap put things.
    std::uint32_t instFrame = 0;
    std::uint32_t instOrder = 0;
};

/// PHASE 15+ (LANE P): the colour pass's view frustum, six planes
/// (a, b, c, d) with inward normals, off the camera's view-projection.
struct Frustum {
    float planes[6][4]{};
};
[[nodiscard]] Frustum frustumOf(const Matrix& viewProjection) noexcept;
[[nodiscard]] bool sphereInFrustum(const Frustum& frustum, const Vector3& centre,
                                   float radius) noexcept;

/// S LANE. The four blend corners of a piece and their spans: the light
/// at local (x, z) = (from, fromZ), (to, fromZ), (from, toZ), (to, toZ).
/// The late glass pass runs only where the fog takes a real share off a
/// pane (its alpha under this, a share under 0.94): a night fog past about
/// a metre and a third qualifies; an overcast's trace of a veil (a share of
/// 0.97 at four metres, 0.86 at twenty) does not until eight and a half
/// metres out, where it is harmless either way with the halos drawn last.
constexpr unsigned char kLateGlassBelow = 240;

struct PieceTints {
    Color a{};
    Color b{};
    Color c{};
    Color d{};
    float from = 0.0F;
    float to = 0.0F;
    float fromZ = 0.0F;
    float toZ = 0.0F;
    /// What a pane of glass in the piece is drawn with.
    Color pane{};
    /// kDrawPlain / kDrawHalo / kDrawShaded (scene.hpp).
    std::uint8_t mode = 0;

    [[nodiscard]] bool uniform() const noexcept {
        const auto same = [](const Color& p, const Color& q) {
            return p.r == q.r && p.g == q.g && p.b == q.b;
        };
        return same(a, b) && same(a, c) && same(a, d);
    }
};

/// S LANE. A translucent sub-mesh held back for the late pass.
struct DeferredMesh {
    StaticModel* model = nullptr;
    int mesh = 0;
    Matrix transform{};
    PieceTints tints{};
    bool mirrored = false;
};

/// A glTF asset faces +Z (the spec's own convention, and the asset lane's
/// export); the scene's yaw 0 faces -Z. Half a turn, applied to models only.
constexpr float kGltfForwardYaw = 3.14159265358979323846F;
constexpr float kRadToDeg = 180.0F / 3.14159265358979323846F;
constexpr float kDegToRad = 3.14159265358979323846F / 180.0F;

/// V LANE. The viewmodel pass's own clip planes: the fists sit 0.5..1.3
/// tiles out and nothing of the hands is ever four tiles away.
constexpr double kViewmodelNear = 0.05;
constexpr double kViewmodelFar = 4.0;
/// The depth squeeze: NDC z' = kViewmodelDepthSpan * z - (1 -
/// kViewmodelDepthSpan), so the hands occupy depth [0, 0.2] and the world --
/// whose nearest surface is the body's own radius (90/256 of a tile) from
/// the eye, well past the 0.125 tiles where the world's own projection
/// crosses NDC -0.6 -- always sits behind them.
constexpr float kViewmodelDepthSpan = 0.2F;

[[nodiscard]] inline Color colourOf(const Rgba8& c) noexcept { return Color{c.r, c.g, c.b, c.a}; }

[[nodiscard]] inline Color averageColour(const PieceTints& t) noexcept {
    return Color{static_cast<unsigned char>((t.a.r + t.b.r + t.c.r + t.d.r) / 4),
                 static_cast<unsigned char>((t.a.g + t.b.g + t.c.g + t.d.g) / 4),
                 static_cast<unsigned char>((t.a.b + t.b.b + t.c.b + t.d.b) / 4), t.a.a};
}

[[nodiscard]] inline float channelOf(unsigned char c) noexcept { return static_cast<float>(c) / 255.0F; }

[[nodiscard]] inline Vector3 vec(const Vec3& v) noexcept { return Vector3{v.x, v.y, v.z}; }

template <typename T>
[[nodiscard]] inline T* rlAlloc(std::size_t count) {
    // raylib frees mesh arrays with RL_FREE, which is free(): allocate with
    // the matching malloc so UnloadMesh owns them cleanly.
    return static_cast<T*>(std::calloc(count == 0 ? 1 : count, sizeof(T)));
}

/// The matrix a static piece is drawn by (pieces.cpp, lighting.cpp's shadow
/// pass): scale, roll about its Z, pitch about its X, yaw, place.
[[nodiscard]] inline Matrix staticTransformOf(const StaticInstance& piece) noexcept {
    return MatrixMultiply(
        MatrixMultiply(MatrixMultiply(MatrixMultiply(MatrixScale(piece.scale.x, piece.scale.y, piece.scale.z),
                                                     MatrixRotateZ(piece.roll)),
                                      MatrixRotateX(piece.pitch)),
                       MatrixRotateY(-piece.yaw)),
        MatrixTranslate(piece.position.x, piece.position.y, piece.position.z));
}

/// Upload a description's mesh or texture to the GPU (resources.cpp).
Mesh uploadMesh(const MeshData& data);
Texture2D uploadTexture(const TextureData& data);

}  // namespace granadad::render3d::rl

namespace granadad::render3d {

using namespace rl;

struct Backend::Impl {
    BackendConfig config;
    /// The context was opened on the offscreen driver (BackendConfig::headless):
    /// no window, no input, no pacing.
    bool headless = false;
    /// GL_RENDERER of the context ("llvmpipe (LLVM 21.1.8, 256 bits)").
    std::string renderer;
    std::map<std::uint32_t, CachedMesh> meshes;
    std::map<std::uint32_t, CachedTexture> textures;
    /// Rig models by FILE NAME; a null entry is a file that was looked for
    /// and not found (or empty modelDir), so it is never asked for again.
    std::map<std::string, std::unique_ptr<RigModel>> rigs;
    /// V LANE. The arms rigs (bare fists only), the same way.
    std::map<std::string, std::unique_ptr<RigModel>> handRigs;
    /// S LANE. Building pieces by file; a null entry is a file looked for
    /// and not found, never asked for again.
    std::map<std::string, std::unique_ptr<StaticModel>> statics;
    std::vector<DeferredMesh> deferred;
    /// The halos, held back further still -- past the weather's veils --
    /// so a lamp's glow is seen THROUGH the fog rather than veiled with the
    /// wall behind it (the player's second: lanterns went to fog grey
    /// before the sacks beside them). The world scene has already taken the
    /// fog's share off their alpha by distance (kHaloFogShare).
    std::vector<DeferredMesh> halos;
    /// Bright glass (a lit pane, a lamp's) whose pane alpha is under 255:
    /// the world scene's fog share. Drawn once more past the veils at that
    /// alpha over its own veiled pixels, so it reads through the fog by the
    /// share and goes to the fog's grey with distance.
    std::vector<DeferredMesh> lateGlass;
    /// The blend shader (GL 3.3) and its uniform slots; id 0 = not
    /// available, and the pieces draw with the average of their two tints.
    Shader blend{};
    bool blendTried = false;
    int blendTintA = -1;
    int blendTintB = -1;
    int blendTintC = -1;
    int blendTintD = -1;
    int blendSpan = -1;
    int blendMode = -1;
    LitLocs blendLit;

    void ensureBlendShader();
    /// THE SCENE SHADER (every mesh the description names) and the POST PASS
    /// that puts the offscreen scene on the window, with their uniform
    /// slots; id 0 = it did not compile and raylib's default stands in.
    Shader scene{};
    Shader post{};
    bool sceneTried = false;
    LitLocs sceneLit;
    int sceneAtlasCell = -1;
    int postExposure = -1;
    int postVignette = -1;
    int postBloom = -1;
    int postBloomTexture = -1;
    int postTone = -1;
    int postSaturation = -1;
    int postContrast = -1;
    int postTint = -1;
    /// LAYOUT PASS (P15+): the options page's BRIGHTNESS, as 1/gamma on the
    /// post pass's last line. 1 is the picture as graded, and skips the pow.
    int postGamma = -1;
    float gammaInv = 1.0F;
    /// PHASE 5. The shadow pass's depth shader, the sky, the water and the
    /// bloom's two small passes.
    Shader depth{};
    Shader sky{};
    SkyLocs skyLoc;
    Shader water{};
    LitLocs waterLit;
    WaterLocs waterLoc;
    Shader bright{};
    int brightTexel = -1;
    int brightThreshold = -1;
    int brightExposure = -1;
    Shader blur{};
    int blurDirection = -1;
    /// THE SHADOW MAP: a depth texture the sun or moon draws the casters
    /// into (lighting.cpp), `shadowSize` square, with a throwaway colour
    /// attachment so every driver calls the framebuffer complete.
    int shadowSize = 2048;
    RenderTexture2D shadowTarget{};
    bool shadowReady = false;
    bool shadowsOn = false;
    Matrix lightViewProj{};
    /// While set, every draw goes through this depth-only shader and nothing
    /// is counted: the shadow pass reuses the colour pass's own draw calls.
    const Shader* depthOverride = nullptr;
    /// The description being drawn (its lights) and where its eye is.
    const SceneDescription* sceneNow = nullptr;
    Vec3 eyeNow{};
    /// The bloom's quarter-resolution targets.
    RenderTexture2D bloomA{};
    RenderTexture2D bloomB{};
    /// The shading of the scene being drawn, kept for the post pass.
    SceneShading shadingNow{};
    /// THE OFFSCREEN SCENE: the 3D pass draws into this (colour + a 24-bit
    /// depth renderbuffer) at the window's render size, and resolveScene puts
    /// it on the window through the post shader before the HUD goes over it.
    RenderTexture2D target{};
    bool sceneOpen = false;
    /// Where resolveScene puts the scene on the window, in window pixels; a
    /// zero width means the whole window (Backend::setSceneDestination).
    int destX = 0;
    int destY = 0;
    int destW = 0;
    int destH = 0;
    Material material{};
    bool materialLoaded = false;
    /// THE HALO'S FAN (scene.hpp haloFanMesh): one unit disc, uploaded the
    /// first time a flame is drawn and fitted to each halo's own local span
    /// by a matrix. Never in the mesh cache -- it has no id in the
    /// description and no version to move, because it is the same disc for
    /// every lamp in the district.
    Mesh haloFan{};
    bool haloFanReady = false;
    /// THE PANE'S RAMP (scene.hpp paneRampMesh): one unit quad, uploaded
    /// the first time a timber pane is drawn and fitted to each pane's own
    /// local span by a matrix, the same way as the fan.
    Mesh paneRamp{};
    bool paneRampReady = false;
    Texture2D defaultTexture{};
    Texture2D overlay{};
    int overlayWidth = 0;
    int overlayHeight = 0;
    bool relativeMouse = false;
    /// P15+ FEEL (P2): polls left whose mouse delta is thrown away -- the
    /// cursor's recentre when relative mode comes on or the window takes
    /// focus is a jump, not a look, and it used to turn the opening's head.
    int skipMouseDeltaPolls = 0;
    /// P15+ FEEL (P2): the focus the last poll saw.
    bool wasFocused = false;
    void ensureMaterial();

    /// Loads the scene and post shaders the first time (shaders.cpp).
    void ensureSceneShader();
    /// Uploads the description's shading uniforms to the scene shader.
    void applyShading(const SceneShading& shading);
    /// The shared uniforms to every lit shader once the shadow map is known.
    void applyShadows();
    /// The point lights that reach a box, nearest first, to a shader's arrays.
    void setDrawLights(const Shader& shader, const LitLocs& locs, const Vec3& lo, const Vec3& hi);
    /// PHASE 15+ (LANE P): setDrawLights' choice alone (shaders.cpp).
    int pickDrawLights(const Vec3& lo, const Vec3& hi, const ScenePointLight** out) const;
    /// PHASE 15+ (LANE P): THE INSTANCED PIECES (instanced_pieces.cpp). While
    /// `instLive` (the colour pass's opaque pieces), a blended mesh is queued
    /// rather than drawn; flushInstanced draws each run of one mesh in one
    /// paint as one instanced draw through `blendInst`, every piece's own values
    /// a row of the instance table, the frame's lights the light table.
    static constexpr int kInstLights = 4096;  // the picks pack two indices to a float
    static constexpr int kLightTableSlot = 12;
    static constexpr int kInstTableSlot = 13;
    static constexpr int kInstFloats = 72;  // per instance: 18 texels of the instance table
    Shader blendInst{};
    bool instTried = false;
    LitLocs blendInstLit;
    int blendInstLights = -1;  // the sampler locations, and the run's first row
    int blendInstRows = -1;
    int blendInstBase = -1;
    unsigned int lightTable = 0;
    int lightTableWidth = 0;
    std::vector<float> lightTableData;
    std::vector<float> lightTableSent;
    struct InstRec {
        StaticModel* model = nullptr;
        std::uint32_t order = 0;  ///< model->instOrder
        int mesh = 0;
        std::uint32_t colour = 0;
        bool mirrored = false;
        std::uint32_t at = 0;
    };
    bool instLive = false;
    std::uint32_t instFrame = 0;      ///< bumped by every beginInstanced
    std::uint32_t instNextOrder = 0;  ///< the next model's first-seen order
    std::vector<InstRec> instRecs;
    std::vector<float> instData;
    std::vector<float> instSorted;
    unsigned int instTable = 0;
    int instTableWidth = 0;
    int instTableHeight = 0;
    void ensureInstShader();
    [[nodiscard]] bool beginInstanced();
    void queueInstanced(StaticModel& model, int mesh, const Matrix& transform, const PieceTints& tints,
                        bool mirrored, Color colour);
    void flushInstanced();
    void releaseInstanced();
    /// The shadow pass (lighting.cpp): sets shadowsOn and lightViewProj.
    void renderShadows(const SceneDescription& scene);
    void ensureShadowMap();
    /// Makes the offscreen target exactly `w` x `h` (offscreen.cpp).
    void ensureTarget(int w, int h);
    /// Closes the offscreen pass, if one is open, and draws it over the
    /// window through the post shader (offscreen.cpp).
    void resolveScene();

    void ensureHaloFan();

    void ensurePaneRamp();

    /// The model for a rig, loading it the first time it is asked for.
    /// Null when there is none: the caller draws the placeholder.
    RigModel* rigFor(std::uint8_t rig);




    /// THE GLASS, CUT AND RAMPED (scene.hpp StaticPieceRef). Once, at load:
    /// where the catalogue names a glass band, the triangles of every mesh
    /// that lie in it (by centroid Y and by the atlas patch they sample)
    /// are cut out into a glass mesh of their own, opaque, appended after
    /// the rest; then every glass mesh -- cut here, or a translucent
    /// untextured material's own (a kit window's pane) -- is rebuilt with
    /// the ramp in its vertex colours, so a candle behind glass is hottest
    /// where the flame stands and eases off toward the head, the same on
    /// both rasterizers. The metal keeps its atlas and draws as it did.
    void applyGlass(StaticModel& model, const StaticPieceRef& ref);


    /// S LANE. The model for a piece file, loading it the first time it is
    /// asked for. Null when there is none: the caller draws nothing.
    StaticModel* staticFor(const StaticPieceRef& ref);

    [[nodiscard]] std::size_t staticsLoaded() const noexcept;

    /// S LANE. One piece: every opaque sub-mesh now, the translucent ones
    /// deferred. The tint multiplies the material's own colour factor.
    void drawStatic(const StaticInstance& piece, const SceneDescription& scene,
                    SceneStats& stats);

    /// S LANE. A FLAME'S GLOW: the unit fan (haloFanMesh, scene.hpp) fitted
    /// to the piece's own local span and then put through the piece's own
    /// transform, so it lands where the flame quad used to and turns with
    /// the billboard the world scene aimed. Its alpha is the fan's -- flat
    /// hot core, smooth skirt, nothing at the rim -- times the lamp's own,
    /// which already carries the day fade and the weather's share off
    /// relightPieces.
    ///
    /// Drawn through the backend's OWN default material and no shader: a
    /// glow is light, it does not wear the quad's atlas, and the headless frame
    /// and the GL frame come out the same disc. Two-sided, because a
    /// billboard is light from either face. Depth-TESTED and never written,
    /// the rule the halo has had since it stopped being a bar.
    void drawHaloFan(const Matrix& transform, const PieceTints& tints, SceneStats& stats);

    /// S LANE. A TIMBER PANE: the unit ramp quad (paneRampMesh, scene.hpp)
    /// fitted to the piece's own local span -- gradientFrom..To across and
    /// gradientFromZ..ToZ up, the origin at the quad's bottom-left like the
    /// thin wall it stands in for -- through the piece's own transform, in
    /// the pane tint the world scene decided. Through the backend's own
    /// default material and no shader: the ramp is in the vertex colours,
    /// so the headless frame and the GL frame come out the same glass.
    /// Opaque and depth-written, drawn both sides (a pane seen from the
    /// room is the same pane).
    void drawPaneRamp(const Matrix& transform, const PieceTints& tints, SceneStats& stats);

    /// BRIGHT GLASS THROUGH A FOG: the glass mesh (or the ramp quad, mesh
    /// -1) drawn once more past the veils, blended over its own veiled
    /// pixels at the pane's alpha -- the fog's share the world scene set --
    /// so a lamp at five metres reads hot through the fog and one at twenty
    /// is the fog's grey with a warmth in it. Depth-tested (equal passes),
    /// never written.
    void drawLateGlass(const DeferredMesh& late, SceneStats& stats);

    void drawStaticMesh(StaticModel& model, int i, const Matrix& transform, const PieceTints& tints,
                        bool mirrored, SceneStats& stats);

    [[nodiscard]] std::size_t rigsLoaded() const noexcept;

    /// One cached mesh through the default material with a tint, a texture
    /// and a full transform. False when the mesh is not uploaded (nothing
    /// drawn). The instances and the viewmodel parts both end here.
    bool drawMeshWith(std::uint32_t meshId, std::uint32_t textureId, const Rgba8& tint,
                      const Matrix& transform, SceneStats& stats,
                      std::uint8_t surface = kSurfaceLit, bool plain = false);

    /// One placeholder-or-chunk instance through the mesh cache. False when
    /// its mesh is not uploaded (nothing drawn).
    bool drawInstance(const Instance& instance, SceneStats& stats);




    /// V LANE. The arms rig for a hand kind, loaded the first time it is
    /// asked for from <modelDir>/<viewmodelRigFileOf(kind)>; null when
    /// there is none (the placeholder parts draw).
    RigModel* handRigFor(std::uint8_t kind);

    /// V LANE. THE HANDS, in their own pass -- see the file header, item 4.
    void drawViewmodel(const ViewmodelInstance& hands, SceneStats& stats);
    /// PHASE 15 G1: Gabri's lantern on the licensed arms' left hand.
    void drawLanternFromHand(const ViewmodelInstance& hands, RigModel& rig, const Matrix& rigFull, SceneStats& stats);
    /// CLIMAX (V10): the licensed camp lantern hung by its ring at `ring`
    /// (view space); false when it can't be drawn.
    bool drawLicensedLantern(const ViewmodelInstance& hands, Vector3 ring, float yaw, SceneStats& stats);

    /// One body: its rig model, animated when skinned, else its placeholder.
    void drawActor(const ActorInstance& actor, SceneStats& stats);

    // --- R3-BODIES: the dress (dress_pass.cpp) ---
    /// The scene shader's swatch swaps for one (rig file, dress): flat
    /// arrays ready for the uniforms, built once and kept.
    struct DressDyeSet {
        int count = 0;
        std::vector<float> from;
        std::vector<float> to;
    };
    std::map<std::uint64_t, DressDyeSet> dressDyeSets;
    int sceneDyeCount = -1;
    int sceneDyeFrom = -1;
    int sceneDyeTo = -1;
    /// WAVE 3: the same swaps on the skin shader (lane P's GPU-skinned crowd).
    int skinSceneDyeCount = -1;
    int skinSceneDyeFrom = -1;
    int skinSceneDyeTo = -1;
    int skinSceneAtlasCell = -1;
    /// A garment layer's GPU mesh and its rest arrays, one per (layer,
    /// cloth), shared by every body that wears it and skinned per body.
    struct DressLayerGpu {
        Mesh mesh{};
        bool ready = false;
        std::vector<float> restPositions;
        std::vector<float> restNormals;
        std::vector<std::uint8_t> bones;
        std::vector<float> weights;
    };
    std::map<std::uint32_t, std::unique_ptr<DressLayerGpu>> dressLayers;
    /// Builds the rig's standing idle the first time; false when it can't.
    bool ensureStandIdle(RigModel& rig);
    /// Sets (on) or clears the dyes for `dressKey` on the rig in `rigFile`.
    /// `skinned`: on the skin shader (drawActorGpu) rather than the scene's.
    void applyDressDyes(std::string_view rigFile, std::uint32_t dressKey, bool on, bool skinned);
    /// Draws the dress's layers on the rig as it is posed now, by `full`
    /// (the body's whole model matrix).
    /// `bones` is the pose's bone matrices (bind to pose). `onGpu`: the skin
    /// shader for this pass already holds them (drawActorGpu), so the layers
    /// are skinned there too; else they are skinned here on the CPU.
    void drawDressLayers(RigModel& rig, const ActorDress& dress, const Matrix& full, const Rgba8& tint,
                         const Matrix* bones, bool onGpu, SceneStats& stats);
    /// The layer's mesh on this rig for the skin shaders (made once).
    RigModel::DressSkin& dressSkinOf(RigModel& rig, DressLayer layer, const Rgba8& cloth, std::uint32_t key);
    /// CLIMAX (V5): uploads `built` as the rig's dress skin under `key`.
    RigModel::DressSkin& dressSkinFrom(RigModel& rig, std::uint32_t key, const DressLayerMesh& built);
    /// CLIMAX (V5): the bones `dressKey` hides on the rig (hideMasks).
    std::uint64_t dressHideMask(RigModel& rig, std::string_view rigFile, std::uint32_t dressKey);
    /// CLIMAX (V5): the head's pieces -- the hat and another rig's hair or
    /// beard -- on the GPU skin path, skinned by the bones just sent.
    void drawDressHead(RigModel& rig, std::string_view rigFile, const ActorDress& dress, const Matrix& full,
                       const Rgba8& tint, SceneStats& stats);
    void releaseDress();
    // --- end R3-BODIES ---

    /// PHASE 6: a procedural person. The rest mesh as it is for a far body;
    /// for a near one the clip's pose skinned on the CPU into a copy of the
    /// GPU's buffers first. False when the body has no rigged mesh here.
    bool drawFigure(const ActorInstance& actor, SceneStats& stats);
    /// PHASE 9: a body's kit mesh (figureKitMeshId off its lookKey and
    /// gearKey, near or far as its body), skinned by the body's `pose` when
    /// there is one and drawn at rest when there is not. Nothing for a body
    /// with no gear or a kit not in the cache.
    void drawKit(const ActorInstance& actor, const FigurePose* pose, SceneStats& stats);
    /// Scratch for the posed arrays, reused by every body.
    std::vector<float> skinPositions;
    std::vector<float> skinNormals;
    /// PHASE 15+ (LANE P): a glb body's own shaders, set aside while it
    /// wears ours -- reused by every body, never allocated per draw.
    std::vector<Shader> keptShaders;
    /// PHASE 15+ (LANE P). GPU timestamps for the perf log (capture.cpp,
    /// the one file allowed to ask the card anything): mark 0 opens a frame,
    /// 1 and 2 bracket the shadow pass, 3 closes it before the swap. Only
    /// while a perf log is active; every other run never touches them.
    enum GpuMark : int { kGpuFrameStart = 0, kGpuShadowsStart = 1, kGpuShadowsEnd = 2, kGpuFrameEnd = 3 };
    void gpuMark(int mark);
    static constexpr int kGpuRing = 8;
    static constexpr int kGpuMarks = 4;
    bool gpuTimersReady = false;
    bool gpuTimersOk = false;
    int gpuSlot = -1;
    std::array<std::array<unsigned int, kGpuMarks>, kGpuRing> gpuQueries{};
    std::array<std::size_t, kGpuRing> gpuFrameOf{};
    std::array<int, kGpuRing> gpuMarked{};  ///< bit per mark issued this slot
    std::uint64_t gpuLastEnd = 0;           ///< the last collected frame's end stamp
    std::size_t gpuLastFrame = 0;

    /// PHASE 15+ (LANE P): set while the colour pass is open, so drawStatic
    /// can skip a piece wholly off screen (the shadow pass has its own
    /// reach test and never reads this).
    Frustum frustumNow{};
    bool frustumLive = false;
    /// PHASE 15+ (LANE P): DrawMesh without the per-draw teardown
    /// (lean_draw.cpp); endLean() takes it down once, at the end of a pass.
    void drawMeshLean(const Mesh& mesh, const Material& material, const Matrix& transform);
    void endLean();
    void drawModelLean(Model& model, Vector3 position, Vector3 rotationAxis, float rotationAngle,
                       Vector3 scale, Color tint);
    bool leanOpen = false;
    unsigned int leanSlots = 0U;
    /// PHASE 15+ (LANE P): the lights setDrawLights last wrote, per lit
    /// shader, so a run of pieces under the same lamps uploads them once.
    /// Forgotten whenever the shared uniforms are written (applyShading /
    /// applyShadows), which is every frame.
    struct LightsWritten {
        unsigned int shader = 0;
        int count = -1;
        const ScenePointLight* picks[kMaxDrawLights]{};
    };
    LightsWritten lightsWritten[6]{};
    /// PHASE 15+ (LANE P): the blend shader's per-piece tints as last
    /// written, so a run of pieces in the same paint sends them once.
    struct BlendWritten {
        bool valid = false;
        float a[4]{};
        float b[4]{};
        float c[4]{};
        float d[4]{};
        float span[4]{};
        int mode = 0;
    };
    BlendWritten blendWritten{};
    void forgetLightsWritten() noexcept {
        for (LightsWritten& w : lightsWritten) {
            w = LightsWritten{};
        }
        blendWritten = BlendWritten{};
    }
    /// PHASE 15+ (LANE P): the placed pieces worked out once a frame
    /// (static_prep.cpp), read by both the shadow and the colour pass.
    struct PieceSlot {
        bool filled = false;
        StaticPieceRef ref;
        StaticModel* model = nullptr;
    };
    std::vector<PieceSlot> pieceSlots;
    bool rigsPreloaded = false;
    struct PreparedStatic {
        StaticModel* model = nullptr;
        Matrix full{};
        Vector3 centre{};
        float radius = 0.0F;
    };
    std::vector<PreparedStatic> prepared;
    /// PHASE 15+ (LANE P): the description's room (scene.hpp SceneRoom)
    /// made ready for the colour pass (room_cull.cpp): its box, and four
    /// planes (nx, ny, nz, d; inward) per portal through the eye.
    struct RoomCull {
        bool live = false;
        Vector3 lo{};
        Vector3 hi{};
        std::vector<float> planes;
    };
    RoomCull roomCull;
    void prepareRoomCull(const SceneDescription& sc);
    [[nodiscard]] bool roomSees(const Vector3& centre, float radius) const noexcept;
    const StaticInstance* preparedFrom = nullptr;
    StaticModel* staticForRow(const SceneDescription& sc, std::size_t row);
    void ensureBounds(StaticModel& model);
    void prepareStatics(const SceneDescription& sc);
    /// CLIMAX (V7, round 2): `eye` stood clear of any prepared piece it
    /// would sit inside (a pit prop, a post, a barrel) -- the tile grid's
    /// push (clearEyeOfWalls) can't see placed props. Horizontal only.
    [[nodiscard]] Vector3 eyeClearOfProps(Vector3 eye) const;
    [[nodiscard]] const PreparedStatic* preparedOf(const StaticInstance& piece) const noexcept;
    /// PHASE 15+ (LANE P): the shadow map's placed pieces, merged per cell
    /// of the ground (shadow_batch.cpp).
    struct ShadowBatch {
        unsigned int vao = 0;
        unsigned int vbo = 0;
        unsigned int ebo = 0;
        int indexCount = 0;
    };
    /// PHASE 15+ (LANE P, round 5): a member keeps its piece's model and
    /// world transform and a key hashed from both, so a frame can find the
    /// pieces it still holds while it waits for a rebuild.
    struct ShadowMember {
        std::uint64_t key = 0;
        StaticModel* model = nullptr;
        Matrix full{};
        bool mirrored = false;
        int batch = 0;  // -1: drawn on its own
        int firstIndex = 0;
        int indexCount = 0;
    };
    struct ShadowCell {
        bool built = false;
        std::uint64_t signature = 0;
        std::uint32_t lastFrame = 0;
        std::vector<ShadowBatch> batches;
        /// In the description's order; found by key through `byKey`
        /// (key, member), sorted.
        std::vector<ShadowMember> members;
        std::vector<std::pair<std::uint64_t, std::uint32_t>> byKey;
    };
    /// One run of a batch to draw: which batch, where in it, how many.
    struct ShadowRun {
        int batch = 0;
        int firstIndex = 0;
        int indexCount = 0;
    };
    std::map<std::int64_t, ShadowCell> shadowCells;
    std::vector<std::pair<std::int64_t, std::uint32_t>> shadowCasters;
    std::vector<float> shadowVerts;
    std::size_t shadowBuiltVerts = 0;  ///< PERF3: vertices carried into cells this frame
    std::vector<unsigned short> shadowIndices;
    std::vector<ShadowMember> shadowWanted;  ///< a rebuild's members (scratch)
    std::vector<ShadowRun> shadowRuns;       ///< a cell's runs this frame (scratch)
    std::uint32_t shadowFrame = 0;
    void drawStaticCasters(const SceneDescription& sc, const Vec3& eye, float reachSq);
    /// Rebuilds the cell's buffers from `wanted` (the description's order),
    /// which becomes its members.
    bool buildShadowCell(ShadowCell& cell, std::vector<ShadowMember>& wanted);
    void releaseShadowCell(ShadowCell& cell);
    void releaseShadowCells();
    /// PHASE 15+ (LANE P): raylib's UpdateModelAnimation for a whole-numbered
    /// keyframe, with each bone's normal matrix built once rather than per
    /// vertex (rig_skin.cpp); `positions` / `normals` say which halves to
    /// skin and upload.
    void poseRigModel(RigModel& rig, const ModelAnimation& anim, int frame, bool positions,
                      bool normals);
    std::vector<Matrix> rigNormalMatrices;
    /// PHASE 15+ (LANE P): the skin shaders (the scene's and the depth's,
    /// skinned in the vertex stage; shaders.cpp) and the crowd's GPU path
    /// (skin_gpu.cpp). Off -- and the CPU path above stands -- when either
    /// shader did not compile or a rig has more bones than they hold.
    Shader skinScene{};
    Shader skinDepth{};
    LitLocs skinSceneLit;
    int skinSceneBones = -1;
    int skinDepthBones = -1;
    const RigModel::GpuPose* skinSceneHolds = nullptr;
    const RigModel::GpuPose* skinDepthHolds = nullptr;
    [[nodiscard]] bool gpuSkinReady(RigModel& rig);
    [[nodiscard]] const RigModel::GpuPose& gpuPoseOf(RigModel& rig, int clip, int frame, std::uint64_t hide = 0);
    /// Draws the body and returns true, or returns false (having changed
    /// nothing) for a body in the bind pose, which the old path draws.
    bool drawActorGpu(const ActorInstance& actor, RigModel& rig, SceneStats& stats);
    void releaseGpuRig(RigModel& rig);
    /// PERF3: THE FAR BODIES' SHADOWS, POSED ONCE. A far body stands in its
    /// rig's rest pose (and its dress's hidden bones), so every one of a kind
    /// sends the card the same skinned vertices. Skinning them in the depth
    /// shader, 64 bones a vertex, for ~200 bodies was 2-3 ms of card a frame.
    /// Here a skinned mesh in one pose is summed on the CPU once -- the sum
    /// the skin shader does, bone for bone -- kept as a plain mesh, and drawn
    /// through the plain depth shader. Keyed by the source mesh's vertex array
    /// and the pose. `castPose` is the far body's pose while it draws into the
    /// shadow map (null otherwise), for its dress pieces.
    struct CastMesh {
        Mesh mesh{};
        bool ready = false;
    };
    std::map<std::pair<unsigned int, std::uintptr_t>, CastMesh> castMeshes;
    const RigModel::GpuPose* castPose = nullptr;
    int castBuilds = 0;            ///< built this frame (a few a frame)
    std::uint32_t castFrame = 0;   ///< shadowFrame castBuilds counts for
    [[nodiscard]] const Mesh* castFor(const Mesh& source, const float* positions, const unsigned char* bones,
                                      const float* weights, const RigModel::GpuPose& pose);
    void releaseCastMeshes();
    /// A static piece into the shadow map: its opaque meshes, depth only.
    void drawStaticCaster(const StaticInstance& piece, const SceneDescription& scene);

    void release();
};

}  // namespace granadad::render3d
