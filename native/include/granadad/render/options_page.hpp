#pragma once

// THE OPTIONS PAGE -- PHASE 15+ (Lane F).
//
// Four tabs on one full page, the keys page's own composition (tab row, rule,
// master list beside a detail pane, rule, the nav foot):
//
//   CONTROLS  the mouse and the pad, every verb rebindable, RESET KEYS
//   VIDEO     the window or the whole screen, the view angle
//   SOUND     the master, the effects, the music
//   GAME      the difficulty dial, how long a day lasts
//
// The rows are Session's one flat option list grouped by tab (see
// Session::optionTabRows); this file only draws what it's handed. The page
// is a reference of settings, so it takes the whole frame the way the keys
// page does, and the street shows through its ground the way it does there.
//
// Built once per frame from strings the session already holds, drawn into the
// overlay with no texture and no allocation past the row strings themselves.

#include <cstdint>
#include <string>
#include <vector>

#include "granadad/render/framebuffer.hpp"

namespace granadad::render {

struct OptionsPageRow {
    std::string label;
    /// What it's set to, as the list prints it: "7", "ON", "E", "FAIR".
    std::string value;
    /// A bar under the detail pane's facts: `filled` of `total`, or total 0
    /// for none (a binding, a toggle).
    int filled = 0;
    int total = 0;
    /// The default, said in the detail pane ("--" for none).
    std::string fallback;
    /// The help: one or two sentences in the game's voice.
    std::string help;
    /// What ENTER (or LEFT RIGHT) does here: "LEFT RIGHT - CHANGE",
    /// "ENTER - REBIND". The detail pane pins it to its last row.
    std::string verb;
    std::string verbCost;
    /// A key row: its second key, for the facts.
    std::string alternate;
    bool binding = false;
    /// The page is waiting for a key on this row.
    bool listening = false;
};

struct OptionsPageState {
    /// Bumped by the session each time the page's words change; non-zero lets
    /// the draw keep its rows between frames (see FrontPageState::revision).
    std::uint64_t revision = 0;
    bool open = false;
    float openAmount = 1.0F;
    std::vector<std::string> tabs;
    int tab = 0;
    std::vector<OptionsPageRow> rows;
    /// Within `rows`.
    int cursor = 0;
    std::string title = "OPTIONS";
    /// Right-aligned in the tab row: where the page was opened from.
    std::string readout;
    /// In the alert ink, across the detail pane's head: a key taken off
    /// another verb, the capture's own instruction, a warning from the street.
    std::string note;
    /// The foot: MOVE, the tab keys, CHANGE, BACK, in the live hand's words.
    std::string navMoveKeys;
    std::string navTabKeys;
    std::string navChangeKeys;
    std::string navBackKey;
    float commitPulse = 0.0F;
};

/// `owns`: the caller has NOT cleared `target` and nothing else is under the
/// page this frame: the page replaces every pixel (a held page in one copy),
/// the bytes clearTransparent() and the plain draw would have given.
void drawOptionsPage(Framebuffer& target, const OptionsPageState& state, bool owns = false);

/// How many times the options page has been RASTERED since the program
/// started (see frontPagePaintCount): flat while the page is held.
[[nodiscard]] std::uint64_t optionsPagePaintCount() noexcept;

/// The row under a pixel (index into state.rows), or -1.
[[nodiscard]] int optionsRowAtPixel(const OptionsPageState& state, int frameWidth,
                                    int frameHeight, int px, int py);
/// The tab under a pixel, or -1.
[[nodiscard]] int optionsTabAtPixel(const OptionsPageState& state, int frameWidth,
                                    int frameHeight, int px, int py);

}  // namespace granadad::render
