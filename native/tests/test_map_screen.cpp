// PHASE 15+ LANE M -- the map screen (render/map_screen.hpp): one call for
// the ward map, the local map and the passage confirm, through a layer cache
// that must draw exactly what the uncached page draws, and only redraw what
// changed. And the ward page's marker vocabulary: found filled, heard hollow,
// unknown not on the plan.
#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/content/world_reader.hpp"
#include "granadad/render/map_screen.hpp"
#include "granadad/render/map_view.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/docks.hpp"
#include "granadad/sim/map_fog.hpp"
#include "granadad/sim/tile_query.hpp"

using namespace granadad::render;
namespace sim = granadad::sim;
namespace content = granadad::content;

namespace {

const content::World& bakedDocks() {
    static content::World world =
        content::loadWorldFile(content::bakedMap(sim::docks::kWorldName));
    return world;
}

const sim::TileQuery& docksTiles() {
    static const sim::TileQuery tiles(bakedDocks());
    return tiles;
}

const MapPalette& plainPalette() {
    static const MapPalette palette;
    return palette;
}

[[nodiscard]] DistrictMapState wardState() {
    DistrictMapState state;
    state.tiles = &docksTiles();
    state.palette = &plainPalette();
    state.bounds = mapContentBounds(docksTiles());
    state.playerX = static_cast<float>(sim::docks::kSpawnTileX) + 0.5F;
    state.playerY = static_cast<float>(sim::docks::kSpawnTileY) + 0.5F;
    state.band = sim::docks::kBandQuayside;
    state.selected = mapPlaceIndex("The Gilded Gull");
    state.readout = "20:00   BAND 19";
    return state;
}

[[nodiscard]] LocalMapState localState(const sim::MapFogLayer* fog) {
    LocalMapState state;
    state.tiles = &docksTiles();
    state.palette = &plainPalette();
    state.fog = fog;
    state.band = sim::docks::kBandQuayside;
    state.bounds = mapContentBounds(docksTiles());
    state.zoom = 2;
    state.centreX = static_cast<float>(sim::docks::kSpawnTileX) + 0.5F;
    state.centreY = static_cast<float>(sim::docks::kSpawnTileY) + 0.5F;
    state.playerX = state.centreX;
    state.playerY = state.centreY;
    state.title = "THE DOCKS";
    state.where = "THE TARWALK";
    state.readout = "20:00";
    return state;
}

[[nodiscard]] std::size_t differing(const Framebuffer& a, const Framebuffer& b) {
    std::size_t n = 0;
    for (std::size_t i = 0; i < a.pixels().size(); ++i) {
        n += a.pixels()[i] != b.pixels()[i] ? 1U : 0U;
    }
    return n;
}

}  // namespace

TEST_CASE("the cached page is the uncached page, to the byte -- ward, local and confirm") {
    sim::MapFog fog;
    const MapBounds b = mapContentBounds(docksTiles());
    sim::MapFogLayer& layer =
        fog.ensure(sim::docks::kWorldName, 0, b.minX, b.minY, b.tilesX(), b.tilesY());
    (void)fog.look(layer, docksTiles(), sim::docks::kSpawnTileX, sim::docks::kSpawnTileY,
                   sim::docks::kBandQuayside);

    for (int view = 0; view < 3; ++view) {
        CAPTURE(view);
        MapScreenState screen;
        screen.ward = wardState();
        screen.local = localState(&layer);
        screen.local.fogRevision = fog.revision();
        if (view == 1) {
            screen.view = MapScreenView::Local;
        }
        if (view == 2) {
            screen.confirm.open = true;
            screen.confirm.title = "BY BOAT";
            screen.confirm.hand = "A WATERMAN AT MERLE'S STAIR";
            screen.confirm.from = "Merle's Boats";
            screen.confirm.to = "The Long Quay";
            screen.confirm.fare = "5 C";
            screen.confirm.hours = "2 HOURS";
            screen.confirm.arrive = "22:00";
            screen.confirm.purse = "35 C";
        }
        Framebuffer direct(960, 540);
        direct.clearTransparent();
        drawMapScreen(direct, screen, nullptr);
        MapScreenCache cache;
        Framebuffer cached(960, 540);
        cached.clearTransparent();
        drawMapScreen(cached, screen, &cache);
        CHECK(differing(direct, cached) == 0);
        // And drawn again off the cache, still the same picture.
        cached.clearTransparent();
        drawMapScreen(cached, screen, &cache);
        CHECK(differing(direct, cached) == 0);
        CHECK(cache.baseDraws == 1);
        CHECK(cache.compositeDraws == 1);
        CHECK(cache.blits == 2);
    }
}

TEST_CASE("the cache redraws only what moved") {
    MapScreenState screen;
    screen.ward = wardState();
    MapScreenCache cache;
    Framebuffer frame(960, 540);
    drawMapScreen(frame, screen, &cache);
    drawMapScreen(frame, screen, &cache);
    CHECK(cache.baseDraws == 1);
    CHECK(cache.compositeDraws == 1);
    // The cursor moved: the live layer, not the plan. (The view follows the
    // cursor, so the selection is moved within the same view: the Gull's own
    // neighbour on the same zoom-0 plan.)
    screen.ward.readout = "20:01   BAND 19";
    drawMapScreen(frame, screen, &cache);
    CHECK(cache.baseDraws == 1);
    CHECK(cache.compositeDraws == 2);
    // A zoom is a new plan.
    screen.ward.zoom = 1;
    drawMapScreen(frame, screen, &cache);
    CHECK(cache.baseDraws == 2);
    CHECK(cache.compositeDraws == 3);
    // Knowledge is part of the plan too.
    screen.ward.knowledge.assign(mapPlaces().size(), kMapPlaceFound);
    screen.ward.knowledge[static_cast<std::size_t>(mapPlaceIndex("The Weighhouse"))] =
        kMapPlaceHeard;
    drawMapScreen(frame, screen, &cache);
    CHECK(cache.baseDraws == 3);
    // And a new frame size drops the lot.
    Framebuffer bigger(1280, 720);
    drawMapScreen(bigger, screen, &cache);
    CHECK(cache.baseDraws == 4);
}

TEST_CASE("the local map's fog: seen ground drawn, unseen ground the fog's flat shade") {
    sim::MapFog fog;
    const MapBounds b = mapContentBounds(docksTiles());
    sim::MapFogLayer& layer =
        fog.ensure(sim::docks::kWorldName, 0, b.minX, b.minY, b.tilesX(), b.tilesY());
    (void)fog.look(layer, docksTiles(), sim::docks::kSpawnTileX, sim::docks::kSpawnTileY,
                   sim::docks::kBandQuayside);
    LocalMapState seen = localState(&layer);
    LocalMapState clear = localState(nullptr);  // no fog: everything drawn
    Framebuffer fogged(1280, 720);
    fogged.clearTransparent();
    drawLocalMap(fogged, seen, MapLayer::Base);
    Framebuffer open(1280, 720);
    open.clearTransparent();
    drawLocalMap(open, clear, MapLayer::Base);
    // Under the fog most of the plan differs (it's unseen) but the ground the
    // look reached is drawn the same in both -- away from its shore.
    const LocalMapLayout layout = localMapLayout(1280, 720, seen);
    REQUIRE(layout.usable);
    const MapViewport& view = layout.viewport;
    const int px = view.pxOfX(static_cast<float>(sim::docks::kSpawnTileX) + 0.5F);
    const int py = view.pxOfY(static_cast<float>(sim::docks::kSpawnTileY) + 0.5F);
    CHECK(fogged.pixels()[fogged.index(px, py)] == open.pixels()[open.index(px, py)]);
    CHECK(differing(fogged, open) > fogged.pixels().size() / 8);
    // The same layout either way: the fog never moves the plan.
    const LocalMapLayout other = localMapLayout(1280, 720, clear);
    CHECK(other.viewport.originX == view.originX);
    CHECK(other.viewport.originY == view.originY);
}

TEST_CASE("found is filled, heard is hollow, never-heard-of isn't on the plan") {
    const int gull = mapPlaceIndex("The Gilded Gull");
    REQUIRE(gull >= 0);
    const MapPlace& place = mapPlaces()[static_cast<std::size_t>(gull)];
    DistrictMapState found = wardState();
    found.selected = mapPlaceIndex("The Tarwalk") >= 0 ? mapPlaceIndex("The Tarwalk") : 0;
    found.knowledge.assign(mapPlaces().size(), kMapPlaceFound);
    DistrictMapState heard = found;
    heard.knowledge[static_cast<std::size_t>(gull)] = kMapPlaceHeard;
    DistrictMapState unknown = found;
    unknown.knowledge[static_cast<std::size_t>(gull)] = kMapPlaceUnknown;

    // EMPTY KNOWLEDGE IS THE OLD PAGE: every place found.
    DistrictMapState legacy = found;
    legacy.knowledge.clear();
    Framebuffer a(1280, 720);
    Framebuffer b(1280, 720);
    drawDistrictMap(a, legacy);
    drawDistrictMap(b, found);
    CHECK(differing(a, b) == 0);

    const MapPageLayout layout = mapPageLayout(1280, 720, found);
    REQUIRE(layout.usable);
    const MapViewport& view = layout.viewport;
    // A pixel inside the footprint, off its edge and its label.
    const int cx = view.pxOfX(static_cast<float>(place.x0) + 0.5F) + 1;
    const int cy = view.pxOfY(static_cast<float>(place.y1) + 0.5F) - 1;
    Framebuffer f(1280, 720);
    Framebuffer h(1280, 720);
    Framebuffer u(1280, 720);
    drawDistrictMap(f, found);
    drawDistrictMap(h, heard);
    drawDistrictMap(u, unknown);
    // Hollow is not filled; and unknown is not even outlined, so it differs
    // from hollow too.
    CHECK(f.pixels()[f.index(cx, cy)] != h.pixels()[h.index(cx, cy)]);
    CHECK(differing(h, u) > 0);
    CHECK(differing(f, u) > differing(f, h) / 2);
    // The Index lists what you know: one fewer row without the Gull.
    CHECK(mapIndexRows(unknown).size() + 1 == mapIndexRows(found).size());
    CHECK(mapIndexRows(heard).size() == mapIndexRows(found).size());
    // And the cursor won't step onto a place you've never heard of.
    for (int step = 0; step < 4; ++step) {
        for (int from = 0; from < static_cast<int>(mapPlaces().size()); ++from) {
            CHECK(mapPlaceTowardKnown(from, static_cast<MapStep>(step), unknown.knowledge) !=
                  gull);
        }
    }
}

TEST_CASE("a live session's map screen: the local view on you, its marks, its cache") {
    SessionConfig config;
    config.contentDir = content::contentDir();
    config.width = 960;
    config.height = 540;
    config.timeOfDay = 19 * 3600;
    config.timeOfDayGiven = true;
    Session session(config);
    session.stepMany(sim::MoveInput{}, 4);
    session.toggleDistrictMap();
    session.stepMany(sim::MoveInput{}, 16);
    REQUIRE(session.districtMapOpen());
    CHECK(session.mapView() == MapScreenView::Ward);
    const DistrictMapState ward = session.districtMapState();
    CHECK(ward.navViewKey == "L");
    CHECK(ward.knowledge.size() == mapPlaces().size());
    session.toggleMapView();
    REQUIRE(session.mapView() == MapScreenView::Local);
    const LocalMapState local = session.localMapState();
    CHECK(local.fog != nullptr);
    CHECK(local.exploredPercent >= 0);
    CHECK(local.title == "THE DOCKS");
    CHECK(local.navViewKey == "L");

    // Held still, the page is drawn once and copied after.
    Framebuffer frame(config.width, config.height);
    session.drawFrame(frame);
    const std::uint32_t baseDraws = session.mapScreenCache().baseDraws;
    const std::uint32_t compositeDraws = session.mapScreenCache().compositeDraws;
    for (int i = 0; i < 5; ++i) {
        session.drawFrame(frame);
    }
    CHECK(session.mapScreenCache().baseDraws == baseDraws);
    CHECK(session.mapScreenCache().compositeDraws == compositeDraws);
    CHECK(session.mapCoversFrame());

    // A pan moves the plan; centring brings it home.
    session.panLocalMap(1, 0);
    CHECK(session.localMapPanX() > 0);
    session.centreLocalMap();
    CHECK(session.localMapPanX() == 0);
    session.adjustLocalMapZoom(-10);
    CHECK(session.localMapZoom() == 0);
    session.adjustLocalMapZoom(10);
    CHECK(session.localMapZoom() == localMapZoomSteps() - 1);
}
