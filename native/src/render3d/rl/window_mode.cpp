#include "internal.hpp"

// PHASE 15+ (Lane F). THE WINDOW OR THE WHOLE SCREEN -- the options page's
// VIDEO tab. Borderless only: the desktop keeps its own resolution, nothing
// switches a display mode, and alt-tab stays instant. The 3D pass follows the
// window's render size on its own (beginFrame's ensureTarget); the overlay
// keeps its size and is placed by overlayPlacement, integer-scaled and
// letterboxed, exactly as it is in a window someone dragged bigger.

namespace granadad::render3d {

using namespace rl;

void Backend::setFillScreen(bool fill) {
    if (!IsWindowReady()) {
        return;
    }
    if (IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE) != fill) {
        ToggleBorderlessWindowed();
    }
}

bool Backend::fillScreen() const noexcept {
    return IsWindowReady() && IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE);
}

}  // namespace granadad::render3d
