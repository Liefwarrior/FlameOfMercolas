#pragma once

// PHASE 15+ LANE H: THE QUICK WHEEL.
//
// Hold the key and the ten quick slots the number row already reaches stand
// in a ring over a dimmed world; the mouse or the right stick leans toward
// one; let go and the hand takes it up. A VIEW of the existing slots (owner
// ruling R9) -- no slot data of its own, no second binding: release goes
// through the number row's own Session::selectQuickSlot, so the strip, the
// CAST row and the next press of a digit all read the one equipped id.
//
// Render state only. Nothing here is read by the simulation or saved.

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "granadad/render/anim.hpp"
#include "granadad/render/framebuffer.hpp"

namespace granadad::render {

/// The slots on the wheel: every quick slot there is (sim::Tavern's ten).
inline constexpr int kRadialSlots = 10;

/// What one frame of the wheel draws. Views into Session's own caches.
struct RadialViewState {
    std::array<std::string_view, kRadialSlots> names{};
    /// The cell the pointer leans toward, or -1 (the pointer at rest).
    int hovered = -1;
    /// The cell the hand already holds, or -1.
    int equipped = -1;
    /// The wheel's ease, 0..1. Zero draws nothing at all.
    float fade = 0.0F;
};

/// Where cell `slot`'s centre sits on a frame this size: an ellipse wider than
/// it is tall, slot 0 (key 1) at twelve o'clock and on round clockwise, the
/// way the number row reads left to right. Pure.
struct RadialCell {
    int cx = 0;
    int cy = 0;
    int w = 0;
    int h = 0;
};
[[nodiscard]] RadialCell radialCell(int width, int height, int slot) noexcept;

/// Which cell a pointer offset leans toward: the slot whose bearing is
/// nearest the offset's, or -1 inside the dead zone (`deadZone`, the same
/// units as dx/dy). +x right, +y down. Pure.
[[nodiscard]] int radialPick(float dx, float dy, float deadZone) noexcept;

/// The wheel over the frame: the world dimmed, the ring, the hovered name in
/// the middle. The middle is the one place on the HUD that is not the
/// HUD's to draw on -- the wheel is held open on purpose, and while it is
/// the player is choosing, not aiming (the menu's own waiver, menu_view.hpp).
void drawRadialView(Framebuffer& target, const RadialViewState& state);

/// Session's memory of the wheel: open or not, the pointer's lean, the names
/// read once when it opened (the slots cannot change while it is held).
struct RadialFeel {
    bool open = false;
    float leanX = 0.0F;
    float leanY = 0.0F;
    int hovered = -1;
    std::array<std::string, kRadialSlots> names{};
    EasedToggle anim{6, 6};
};

/// How far the mouse's lean may run from the middle, in mouse counts, and
/// how far it must run before it picks: a flick of the wrist either way.
inline constexpr float kRadialLeanMax = 160.0F;
inline constexpr float kRadialDeadZone = 36.0F;

/// Adds a mouse movement to the lean, clamped to kRadialLeanMax, and
/// re-picks. A lean back inside the dead zone keeps the last pick: letting
/// the mouse settle must not drop what was chosen.
void radialLean(RadialFeel& feel, float dx, float dy) noexcept;
/// Sets the lean from a stick (-1..1 each axis). A stick at rest keeps the
/// last pick, for the same reason.
void radialStick(RadialFeel& feel, float x, float y) noexcept;

}  // namespace granadad::render
