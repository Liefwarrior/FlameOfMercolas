#pragma once

// PHASE 15+ LANE M -- THE MAP SCREEN: the ward map, the LOCAL map, and the
// PASSAGE confirm, drawn by one call.
//
// drawMapScreen is the one entry. Session's own page calls it full-frame; the
// journal's map tab (Lane J) can call it with a smaller `area` and gets the
// same pages composed into that rectangle -- every layout here is worked out
// off the size it is handed, never off the window's.
//
// THE 60 FPS BAR. Nothing that only changes when the plan changes is drawn
// per frame. A MapScreenCache keeps two pictures:
//
//   base       -- the frame, the tiles, the fog, the blocks, their names, the
//                 door dots. Keyed by a signature of what it was drawn from
//                 (the viewport, the band, the fog's revision, what you know).
//   composite  -- base + everything that moves (the cursor, your wedge, the
//                 detail pane, the clock, the confirm modal). Keyed by base's
//                 key and a signature of the live fields.
//
// A still page -- which is nearly every frame a map is up -- is one copy of
// the composite into the overlay. A cursor press redraws the live layer over a
// copy of base; only a pan, a zoom, a new tile seen or a new place heard of
// redraws base. Without a cache (`cache` null) the same pages are drawn
// straight into the target, which is what the pixel tests compare against.

#include <cstdint>
#include <string>
#include <vector>

#include "granadad/render/framebuffer.hpp"
#include "granadad/render/map_view.hpp"
#include "granadad/render/panel.hpp"

namespace granadad::sim {
class TileQuery;
struct MapFogLayer;
}  // namespace granadad::sim

namespace granadad::render {

/// Which map the page shows. Append-only.
enum class MapScreenView : std::uint8_t { Ward = 0, Local = 1 };

/// What a mark on the local plan is. Append-only.
enum class LocalMarkKind : std::uint8_t {
    Door = 0,   // a named door (the ward's signs)
    Room = 1,   // a named room underground: its name, printed in the room
    Stair = 2,  // a way between levels
    Grate = 3,  // the way up to the street
    Lift = 4,   // Merle's lift, the way out
    Stage = 5,  // a passage stage: a waterman's stair or a carter's stop
    Person = 6, // somebody you know, where they stand now
};

struct LocalMapMark {
    std::int32_t x = 0;
    std::int32_t y = 0;
    LocalMarkKind kind = LocalMarkKind::Door;
    std::string name;
    /// Rooms only: the room's box, so the name is printed inside it.
    std::int32_t x1 = 0;
    std::int32_t y1 = 0;
};

/// The rungs of the local map's zoom ladder, in pixels a tile at 1080 lines.
/// Rung 0 is the widest.
[[nodiscard]] int localMapZoomSteps() noexcept;

/// Everything the LOCAL page needs.
struct LocalMapState {
    const sim::TileQuery* tiles = nullptr;
    const MapPalette* palette = nullptr;
    /// The ground you've seen. Null draws every tile (no fog).
    const sim::MapFogLayer* fog = nullptr;
    /// The fog's revision (sim::MapFog::revision): what the cache keys on, so
    /// a newly seen tile redraws the plan and nothing else does.
    std::uint32_t fogRevision = 0;
    std::int32_t band = 0;
    /// The plan's box: the layer's tiles.
    MapBounds bounds{};
    int zoom = 1;
    /// Where the view is centred, in tiles -- the body, plus the pan.
    float centreX = 0.0F;
    float centreY = 0.0F;
    float playerX = 0.0F;
    float playerY = 0.0F;
    std::int32_t yawBam = 0;
    /// Doors, rooms, stairs, stages: printed only on ground you've seen.
    std::vector<LocalMapMark> marks;
    /// People you know, where they stand -- also only on ground you've seen.
    std::vector<LocalMapMark> people;
    /// THE FOLLOWED BEARING (D8): the compass's one bearing, drawn as a
    /// ray out from you to the plan's edge. `bearingName` is where it goes.
    bool hasBearing = false;
    std::int32_t bearingBam = 0;
    std::string bearingName;

    /// The tab row's title ("THE DOCKS", "THE OUTFALL"), the level or place
    /// you're in (the badge), and the clock.
    std::string title;
    std::string where;
    /// The floor you're on below ("UPPER", "LOWER"), printed as FLOOR. Never
    /// a "level": there are none in this game.
    std::string level;
    std::string readout;
    std::string alert;
    /// Seen ground, in whole percent of the level's ground. -1 prints none.
    std::int32_t exploredPercent = -1;
    /// What the ward-map key says on this page. Empty: no ward map here (you're
    /// underground, and the slot says why in `viewRefusal`).
    std::string navViewKey;
    std::string viewRefusal;
    std::string navPanKeys = "ARROWS";
    std::string navZoomKeys = "+ -";
    std::string navCentreKey = "C";
    std::string navCloseKey = "M";
    float openAmount = 1.0F;
    float tutor = 0.0F;
};

/// The PASSAGE confirm: a small modal over the ward page.
struct PassageConfirmState {
    bool open = false;
    /// "BY BOAT" / "BY CART".
    std::string title;
    /// The hand's own line ("A WATERMAN AT MERLE'S STAIR").
    std::string hand;
    std::string from;
    std::string to;
    std::string fare;
    std::string hours;
    std::string arrive;
    std::string purse;
    std::string confirmKey = "ENTER";
    std::string cancelKey = "ESC";
};

struct MapScreenState {
    MapScreenView view = MapScreenView::Ward;
    DistrictMapState ward;
    LocalMapState local;
    PassageConfirmState confirm;
};

/// The two cached pictures, and how often each was redrawn (the bench and the
/// tests read the counts).
struct MapScreenCache {
    Framebuffer base{1, 1};
    Framebuffer composite{1, 1};
    std::uint64_t baseKey = 0;
    std::uint64_t compositeKey = 0;
    bool baseValid = false;
    bool compositeValid = false;
    std::uint32_t baseDraws = 0;
    std::uint32_t compositeDraws = 0;
    std::uint32_t blits = 0;

    void invalidate() noexcept {
        baseValid = false;
        compositeValid = false;
    }
};

/// THE ONE CALL. Draws the page `state.view` names, and the passage confirm
/// over it when `state.confirm.open`, into `area` of `target`. `cache` null
/// draws straight in, uncached.
void drawMapScreen(Framebuffer& target, const MapScreenState& state, const PanelRect& area,
                   MapScreenCache* cache);

/// Full-frame shorthand.
void drawMapScreen(Framebuffer& target, const MapScreenState& state, MapScreenCache* cache);

/// The local page, one layer. drawLocalMap(Base) then (Live) is the page.
void drawLocalMap(Framebuffer& target, const LocalMapState& state, MapLayer layer);

/// The passage confirm on its own (the live layer's last word).
void drawPassageConfirm(Framebuffer& target, const PassageConfirmState& confirm, float alpha);

/// The local page's geometry -- the plan pane and how the tiles sit in it --
/// so the routing can pan by whole screens and a test can find a tile's pixel.
struct LocalMapLayout {
    PanelMetric metric{};
    PanelRect bounds{};
    PanelRect interior{};
    PanelRect headerBand{};
    PanelRect mapPane{};
    PanelRect detailPane{};
    PanelRect navBand{};
    int tabRow = 0;
    int bodyRow = 0;
    int bodyRows = 0;
    int dividerCell = 0;
    std::vector<int> ruleRows;
    MapViewport viewport{};
    bool split = true;
    bool usable = false;
};

[[nodiscard]] LocalMapLayout localMapLayout(int frameWidth, int frameHeight,
                                            const LocalMapState& state);

/// The base layers' keys (what a cache compares), exposed for the tests.
[[nodiscard]] std::uint64_t localMapBaseSignature(const LocalMapState& state, int frameWidth,
                                                  int frameHeight);
[[nodiscard]] std::uint64_t mapScreenCompositeSignature(const MapScreenState& state,
                                                        int frameWidth, int frameHeight);

}  // namespace granadad::render
