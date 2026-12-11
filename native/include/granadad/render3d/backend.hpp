#pragma once

// THE RAYLIB ADAPTER'S CONTRACT -- and the only raylib in the project.
//
// Exactly ONE translation unit includes raylib.h: src/render3d/rl_backend.cpp,
// which implements this header. Nothing else -- not the client, not the tests,
// not granadad-render3d-core -- ever sees a raylib type; they see this. That
// rule is what keeps raylib's global names (Rectangle, CloseWindow, Camera,
// PI...) from colliding with Windows headers and our own, and it is what
// keeps the renderer replaceable.
//
// ONE RENDERER, TWO WAYS TO GET A GL 3.3 CORE CONTEXT, chosen at configure
// time by raylib's own PLATFORM option (native/cmake/Dependencies.cmake):
//
//   PLATFORM=SDL      OPENGL_VERSION=3.3       the Linux build and the docker
//       host check. BackendConfig::headless opens the context on SDL's
//       `offscreen` video driver: no window, no display server, no GPU -- Mesa's
//       llvmpipe draws the frame on the CPU, through the SAME GLSL the .exe
//       runs. readback() hands the pixels over. llvmpipe is deterministic
//       in-process, so two draws of one description are byte-identical
//       there, but Mesa and LLVM move low bits between versions, so a frame
//       is compared across builds by tolerance, never by hash.
//
//   PLATFORM=Desktop  OPENGL_VERSION=3.3       the shipped .exe. A GLFW
//       window with an OpenGL 3.3 context; readback() still works (it is how
//       --screenshot captures on the host) but a GPU frame is NEVER hashed --
//       it is proved by stats and by similarity against the llvmpipe frame.
//
// (Until phase 3 of docs/design/OBLIVION-PLAN.md the headless path was
// raylib's rlsw software rasterizer, which runs no shader; it is gone.)
//
// A FRAME, in order:
//
//     beginFrame(sky)            clear
//     drawScene(description)     the 3D pass (BeginMode3D .. EndMode3D)
//     drawOverlay(framebuffer)   the terminal HUD: a render::Framebuffer
//                                uploaded as a straight-alpha RGBA texture
//                                and drawn point-filtered at the largest
//                                integer scale that fits, centred --
//                                SDL's INTEGER_SCALE presentation, kept
//     endFrame(&capture)         flush, read back if asked, swap, poll
//
// hud.cpp keeps drawing into its Framebuffer exactly as before; over an
// opaque pixel Framebuffer::blend is bit-identical to what it always was,
// which is what keeps the eighteen pixel-exact HUD/page tests green while
// the world underneath moves to 3D. See framebuffer.hpp's clearTransparent.
//
// INPUT comes out of poll() in a NEUTRAL vocabulary -- USB HID usage ids
// (page 7) for keys, which are exactly SDL's scancode numbers, so the client
// can keep its scancode-keyed binding table -- plus mouse edges, deltas and
// wheel in window pixels. A headless context reports no input at all.

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "granadad/render3d/scene.hpp"

namespace granadad::render {
class Framebuffer;
}

namespace granadad::render3d {

enum class VideoKind : std::uint8_t {
    /// A context with no window (Mesa llvmpipe in the Linux build).
    Headless,
    /// A real window and a GPU context.
    Gpu,
};

struct BackendConfig {
    /// The frame the HUD is drawn at. In a window it opens at
    /// width*windowScale x height*windowScale; headless, the frame IS the
    /// surface and windowScale is ignored.
    int width = 640;
    int height = 360;
    int windowScale = 2;
    /// No window, no display server: SDL's offscreen driver and Mesa llvmpipe.
    /// open() returns null, with the reason on stdout, in a build that cannot
    /// (see Backend::headlessCapable()).
    bool headless = false;
    bool resizable = true;
    bool vsync = true;
    /// Do not steal focus on show -- the owner's standing ask for the
    /// launcher window; the OS still grants click-to-focus.
    bool unfocused = true;
    std::string title = "Granadad: The Darkstreets";
    /// A LANE. Where the skinned actor rigs live: the directory holding
    /// <actorRigFile(rig)> (content/art/lot-3d/characters on the client).
    /// Empty -- every test, the docker gate -- means no file is ever looked
    /// for and every body draws as its placeholder mesh. A named directory
    /// with a file missing falls back the same way, silently, per rig.
    std::string modelDir;
    /// S LANE. Where the static building pieces live: the directory the
    /// description's StaticPieceRef files are relative to
    /// (content/art/lot-3d/static on the client, "<pack>/<prefab>.gltf"
    /// under it). Empty means no file is ever looked for and every
    /// placement draws nothing -- the chunk mesh under it is the
    /// placeholder. A named directory with a file missing falls back the
    /// same way, silently, per file.
    std::string staticDir;
};

/// A key going down or up this frame. `hid` is the USB HID usage id (SDL's
/// scancode value); `repeat` marks an OS key-repeat rather than a fresh press.
struct KeyEdge {
    std::uint16_t hid = 0;
    bool down = false;
    bool repeat = false;
};

/// SDL's button numbering: 1 left, 2 middle, 3 right, 4 X1, 5 X2. Position
/// in WINDOW pixels; overlayPlacement() maps it into framebuffer pixels.
struct MouseButtonEdge {
    std::uint8_t button = 0;
    bool down = false;
    float x = 0.0F;
    float y = 0.0F;
};

struct InputFrame {
    std::vector<KeyEdge> keys;
    std::vector<MouseButtonEdge> buttons;
    /// Unicode code points typed this frame, in order.
    std::vector<std::uint32_t> chars;
    /// Pointer position and motion since the last poll, window pixels.
    float mouseX = 0.0F;
    float mouseY = 0.0F;
    float mouseDeltaX = 0.0F;
    float mouseDeltaY = 0.0F;
    /// Wheel notches, positive away from the user.
    float wheelY = 0.0F;
    /// The close button, or the platform asking to quit.
    bool closeRequested = false;
    bool focused = true;
    int windowWidth = 0;
    int windowHeight = 0;
};

/// Where the overlay lands on the window: the integer scale and the
/// letterbox offsets. The same numbers turn a window-pixel pointer into a
/// framebuffer pixel.
struct OverlayPlacement {
    int scale = 1;
    int offsetX = 0;
    int offsetY = 0;

    [[nodiscard]] int toFrameX(float windowX) const noexcept {
        return (static_cast<int>(windowX) - offsetX) / (scale < 1 ? 1 : scale);
    }
    [[nodiscard]] int toFrameY(float windowY) const noexcept {
        return (static_cast<int>(windowY) - offsetY) / (scale < 1 ? 1 : scale);
    }
};

/// What a scene draw did -- the GPU path's evidence, since its pixels are
/// never hashed.
struct SceneStats {
    std::size_t instancesDrawn = 0;
    std::size_t trianglesDrawn = 0;
    std::size_t meshesUploaded = 0;
    std::size_t texturesUploaded = 0;
    /// A LANE. Bodies drawn this pass (each is one draw of a rig model or of
    /// its placeholder), how many of them were skinned through a loaded glb
    /// this pass, and how many rig files are loaded in the process (0 on
    /// every build without content/art/lot-3d/).
    std::size_t actorsDrawn = 0;
    std::size_t actorsSkinned = 0;
    std::size_t rigModelsLoaded = 0;
    /// V LANE. Placeholder parts drawn in the viewmodel pass (0 when the
    /// pass drew a loaded rig instead, or the description had no hands);
    /// and whether that pass drew the skinned arms glb.
    std::size_t viewmodelPartsDrawn = 0;
    bool viewmodelSkinned = false;
    /// S LANE. Static pieces drawn through a loaded glTF this pass, pieces
    /// described whose file is absent (nothing drawn; the chunk stands),
    /// and how many piece files are loaded in the process (0 on every build
    /// without content/art/lot-3d/).
    std::size_t staticsDrawn = 0;
    /// PHASE 15+ (LANE P): placed pieces the colour pass skipped because no
    /// part of them was inside the view (they still cast their shadows).
    std::size_t staticsCulled = 0;
    std::size_t staticsMissing = 0;
    std::size_t staticModelsLoaded = 0;
};

class Backend {
public:
    /// True when this build can open a headless context (BackendConfig::headless)
    /// -- the SDL platform on Mesa. The frame tests gate on this: under the
    /// .exe's GLFW build they skip rather than open a window inside the test
    /// suite, and the gate asserts by name that they ran everywhere else.
    [[nodiscard]] static bool headlessCapable() noexcept;

    /// Opens the window (or the headless context). Null on failure, with
    /// the reason on stdout. One at a time per process.
    [[nodiscard]] static std::unique_ptr<Backend> open(const BackendConfig& config);
    ~Backend();
    Backend(const Backend&) = delete;
    Backend& operator=(const Backend&) = delete;

    [[nodiscard]] VideoKind kind() const noexcept;
    /// GL_RENDERER of the context ("llvmpipe (LLVM 21.1.8, 256 bits)" when
    /// headless), empty if the driver did not say.
    [[nodiscard]] const std::string& rendererName() const noexcept;
    /// Current window size (frame size when headless).
    [[nodiscard]] int width() const noexcept;
    [[nodiscard]] int height() const noexcept;

    void beginFrame(const Rgba8& clear);
    /// The 3D pass: scene.instances through the mesh cache, then
    /// scene.statics -- each through its piece's glTF under
    /// BackendConfig::staticDir when the file exists (its own materials,
    /// the tint multiplied in; translucent sub-meshes such as window glass
    /// and the water plane held back and drawn after the people), else
    /// nothing -- then scene.actors -- each through its rig's glb model when
    /// BackendConfig::modelDir holds one (animated by clip index when
    /// `skinned`, rest pose otherwise), else through the placeholder mesh
    /// the description carries under instance.meshId. Then, when
    /// scene.viewmodel.visible, A SECOND 3D PASS for the hands: a camera at
    /// the origin looking down -Z (the parts are in view space), its
    /// projection's depth squeezed into the front of the range so the arms
    /// win the depth test against every wall and still occlude each other
    /// -- no depth clear, so the same picture on every driver.
    SceneStats drawScene(const SceneDescription& scene);
    /// Draws `overlay` over the frame. Its pixels are render::Framebuffer's
    /// 0xAABBGGRR (R,G,B,A in memory), straight alpha.
    /// `pixelsChanged` false (PHASE 15+ LANE C, 60 FPS): the caller vouches
    /// the pixels are the ones last drawn at this size, so the texture upload
    /// is skipped and the held texture is drawn again.
    void drawOverlay(const render::Framebuffer& overlay, bool pixelsChanged = true);
    /// Flushes and presents. When `capture` is given it receives the finished
    /// frame at window size, top row first, BEFORE the swap -- the only
    /// moment a double-buffered GPU frame is defined.
    void endFrame(render::Framebuffer* capture = nullptr);

    /// Puts the 3D frame in a RECTANGLE of the window (window pixels) instead
    /// of over all of it, until called again with a zero width. The scene is
    /// still drawn at the window's own size and the picture is scaled into the
    /// rectangle when it is put on the window; the rest of the window is
    /// cleared to black. For a host whose window is mostly something else --
    /// the workbench, whose GAME pane is this frame with the HUD over it: the
    /// overlay leaves that pane transparent and the world shows through.
    void setSceneDestination(int x, int y, int width, int height);

    /// Where a framebuffer of this size would be drawn by drawOverlay.
    [[nodiscard]] OverlayPlacement overlayPlacement(int frameWidth, int frameHeight) const noexcept;

    /// PHASE 15+ (Lane F). THE SAVE'S PICTURE: the 3D frame as it stands
    /// (call between drawScene and drawOverlay, so no HUD is in it), read
    /// back once and box-shrunk on the CPU to `width` x `height`, RGB, top row
    /// first. The one other readback beside endFrame's, in the one file that
    /// is allowed one (capture.cpp). False with nothing written when there is
    /// no frame to read.
    bool captureSceneThumbnail(int width, int height, std::vector<std::uint8_t>& rgb);
    /// PHASE 15+ (Lane F). Borderless full screen on, or back to the window
    /// (window_mode.cpp). No-ops with no window.
    void setFillScreen(bool fill);
    [[nodiscard]] bool fillScreen() const noexcept;
    /// LAYOUT PASS (P15+). The VIDEO tab's BRIGHTNESS: a gamma on the 3D
    /// picture's post pass (1 is as graded; the overlay is never touched),
    /// and its WINDOW SIZE: the client area while windowed, re-centred.
    void setBrightness(float gamma) noexcept;
    void setWindowSize(int width, int height);

    /// Input since the last poll. Call once per frame, after endFrame().
    [[nodiscard]] InputFrame poll();
    /// Relative (mouselook) mode: the pointer is hidden and locked and
    /// mouseDelta keeps flowing. Off = an ordinary visible pointer.
    void setRelativeMouse(bool relative);

    struct Impl;

private:
    explicit Backend(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};

}  // namespace granadad::render3d
