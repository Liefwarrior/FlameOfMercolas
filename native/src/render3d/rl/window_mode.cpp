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

void Backend::setBrightness(float gamma) noexcept {
    impl_->gammaInv = gamma > 0.0F ? 1.0F / gamma : 1.0F;
}

void Backend::setWindowSize(int width, int height) {
    if (!IsWindowReady() || width <= 0 || height <= 0 ||
        IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE)) {
        return;
    }
    SetWindowSize(width, height);
    const int monitor = GetCurrentMonitor();
    const int x = std::max(0, (GetMonitorWidth(monitor) - width) / 2);
    const int y = std::max(0, (GetMonitorHeight(monitor) - height) / 2);
    const Vector2 origin = GetMonitorPosition(monitor);
    SetWindowPosition(static_cast<int>(origin.x) + x, static_cast<int>(origin.y) + y);
}

bool Backend::fillScreen() const noexcept {
    return IsWindowReady() && IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE);
}

}  // namespace granadad::render3d
