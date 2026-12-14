// THE HUD OVERLAY'S ALPHA AND THE LAMP SHAPES THE 3D SCENE IS BUILT FROM.
//
// This file used to draw real 3D frames headless through the raylib adapter
// and check their pixels. The raylib front end is gone (godot draws the game
// now), so the frame cases went with it. What is left needs no GL context:
// the Framebuffer's straight-alpha blend the HUD is drawn with, the halo fan's
// geometry, and how a lantern's glow pools on a surface.

#include <doctest/doctest.h>

#include <cmath>
#include <cstdint>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/content/world_reader.hpp"
#include "granadad/render/framebuffer.hpp"
#include "granadad/render/lamps.hpp"
#include "granadad/render/lighting.hpp"
#include "granadad/render3d/scene.hpp"
#include "granadad/sim/docks.hpp"
#include "granadad/sim/tile_query.hpp"

using namespace granadad::render3d;
namespace render = granadad::render;

namespace {

std::uint32_t pixelAt(const render::Framebuffer& frame, int x, int y) {
    return frame.pixels()[frame.index(x, y)];
}

}  // namespace

TEST_CASE("blend over an opaque pixel is the lerp it always was") {
    // The eighteen pixel-exact HUD/page test files rest on this: a frame
    // cleared to a colour, then blended on, produces the identical bytes the
    // software renderer produced before the overlay existed.
    render::Framebuffer frame(4, 1);
    frame.clear(render::Rgb{0.2F, 0.4F, 0.6F});
    const std::uint32_t before = pixelAt(frame, 0, 0);
    CHECK((before >> 24) == 0xFFU);
    frame.blend(0, 0, render::Rgb{1.0F, 0.0F, 0.0F}, 0.25F);
    const std::uint32_t expected =
        render::packRgb(render::lerp(render::unpackRgb(before), render::Rgb{1.0F, 0.0F, 0.0F}, 0.25F));
    CHECK(pixelAt(frame, 0, 0) == expected);
    CHECK((pixelAt(frame, 0, 0) >> 24) == 0xFFU);
    // Alpha one writes the colour outright, alpha zero writes nothing.
    frame.blend(1, 0, render::Rgb{0.0F, 1.0F, 0.0F}, 1.0F);
    CHECK(pixelAt(frame, 1, 0) == render::packRgb(render::Rgb{0.0F, 1.0F, 0.0F}));
    frame.blend(2, 0, render::Rgb{0.0F, 1.0F, 0.0F}, 0.0F);
    CHECK(pixelAt(frame, 2, 0) == before);
}

TEST_CASE("blend over a transparent pixel accumulates coverage") {
    render::Framebuffer frame(3, 1);
    frame.clearTransparent();
    CHECK(pixelAt(frame, 0, 0) == 0U);
    CHECK(render::unpackAlpha(pixelAt(frame, 0, 0)) == 0.0F);
    // A first quarter-wash over nothing IS the colour, at a quarter coverage.
    frame.blend(0, 0, render::Rgb{1.0F, 0.0F, 0.0F}, 0.25F);
    const std::uint32_t once = pixelAt(frame, 0, 0);
    CHECK((once & 0xFFU) == 255U);
    CHECK(((once >> 8) & 0xFFU) == 0U);
    CHECK(((once >> 24) & 0xFFU) == 64U);
    // A second quarter over it: coverage a + A(1 - a) = 0.4375.
    frame.blend(0, 0, render::Rgb{1.0F, 0.0F, 0.0F}, 0.25F);
    CHECK(((pixelAt(frame, 0, 0) >> 24) & 0xFFU) == 112U);
    // Opaque over transparent is simply opaque.
    frame.blend(1, 0, render::Rgb{0.0F, 0.0F, 1.0F}, 1.0F);
    CHECK(pixelAt(frame, 1, 0) == render::packRgb(render::Rgb{0.0F, 0.0F, 1.0F}));
    // set() writes opaque too, exactly as before.
    frame.set(2, 0, render::Rgb{0.5F, 0.5F, 0.5F}, 1.0F);
    CHECK((pixelAt(frame, 2, 0) >> 24) == 0xFFU);
    CHECK(render::packRgba(render::Rgb{1.0F, 1.0F, 1.0F}, 1.0F) == 0xFFFFFFFFU);
    CHECK(render::packRgba(render::Rgb{1.0F, 1.0F, 1.0F}, 0.0F) == 0x00FFFFFFU);
}

TEST_CASE("the halo's fan is a two-stop disc with nothing at its rim") {
    // THE FALLOFF IS GEOMETRY NOW. It used to be a radial alpha in the GL
    // 3.3 blend shader, which the old rlsw rasterizer had not got: the exe drew a soft disc and
    // the headless twin drew a flat pale RECTANGLE, and the critic reading
    // the software frames wrote down "a quad, not a flame" -- correctly. So
    // the falloff lives in vertex colours, which both rasterizers carry
    // verbatim, and this case is what those colours are.
    const MeshData fan = haloFanMesh();
    const std::size_t segments = static_cast<std::size_t>(kHaloFanSegments);
    const std::size_t rings = static_cast<std::size_t>(kHaloFanRings);
    REQUIRE(fan.vertexCount() == 1U + segments * rings);
    // One wedge per segment round the core, then two triangles per segment
    // between each pair of rings.
    CHECK(fan.triangleCount() == segments * (1U + 2U * (rings - 1U)));
    CHECK(fan.indices.size() == fan.triangleCount() * 3U);
    CHECK(fan.colours.size() == fan.vertexCount() * 4U);
    for (const std::uint16_t index : fan.indices) {
        CHECK(static_cast<std::size_t>(index) < fan.vertexCount());
    }

    // A UNIT DISC, flat on its own local z: the adapter fits it to each
    // halo's local span with a matrix, so the geometry here is the shape and
    // nothing else.
    const auto radiusOf = [&fan](std::size_t v) {
        const float x = fan.positions[v * 3U];
        const float y = fan.positions[v * 3U + 1U];
        return std::sqrt(x * x + y * y);
    };
    for (std::size_t v = 0; v < fan.vertexCount(); ++v) {
        CHECK(fan.positions[v * 3U + 2U] == doctest::Approx(0.0F));
        // White throughout: the lamp's own warmth arrives as the material
        // tint, which is what carries the day fade and the weather's share.
        CHECK(fan.colours[v * 4U] == 255);
        CHECK(fan.colours[v * 4U + 1U] == 255);
        CHECK(fan.colours[v * 4U + 2U] == 255);
    }
    CHECK(radiusOf(0) == doctest::Approx(0.0F));
    CHECK(fan.colours[3] == 255);

    // TWO STOPS. The core ring stands at the same full alpha as the centre
    // -- a flat hot core about a quarter of the disc across, which is the
    // flame itself -- and every ring outside it is strictly dimmer, down to
    // exactly nothing at the rim. Zero at the rim is load-bearing: it is
    // what lets the disc be wider than the 0.42 m the lamp stands off its
    // wall, because the arc the plaster's depth cuts out of a tipped
    // billboard is then an arc of nothing.
    int previous = 256;
    for (std::size_t ring = 0; ring < rings; ++ring) {
        const std::size_t first = 1U + ring * segments;
        const int alpha = fan.colours[first * 4U + 3U];
        const float radius = radiusOf(first);
        for (std::size_t seg = 0; seg < segments; ++seg) {
            const std::size_t v = first + seg;
            // Every vertex of a ring at that ring's own radius and alpha: a
            // disc, not an ellipse, and no wedge brighter than its
            // neighbour.
            CHECK(radiusOf(v) == doctest::Approx(radius));
            CHECK(fan.colours[v * 4U + 3U] == alpha);
        }
        if (ring == 0) {
            CHECK(alpha == 255);
            CHECK(radius == doctest::Approx(kHaloCoreFraction));
        } else {
            CHECK(alpha < previous);
        }
        previous = alpha;
    }
    CHECK(radiusOf(fan.vertexCount() - 1U) == doctest::Approx(1.0F));
    CHECK(fan.colours[(fan.vertexCount() - 1U) * 4U + 3U] == 0);
}

TEST_CASE("a lantern pools on a surface: its own cell dwarfs four tiles out") {
    // THE CRITIC'S FIRST NOTE: "the wall directly above the cap is the same
    // value as the far corner". It was, and this is why -- the falloff is
    // fall SQUARED over a five-tile radius, which still keeps a fifth of the
    // lamp four tiles out; with the sky's ambient under it and the surface
    // clamp over it a whole street of plaster sat at one value, and the halo
    // agreed with nothing.
    //
    // What a SURFACE sees now is that glow shaped by its own strength
    // (lighting.hpp, pooledGlow), which is one more power of the falloff
    // with the peak and the radius left exactly where they were. The field
    // itself is untouched, so the light law behind the panes reads what it
    // always read -- this case measures the surface's copy.
    //
    // One probe lamp in an empty field, so the number is the law and not the
    // Docks' own crowding.
    namespace content = granadad::content;
    namespace sim = granadad::sim;
    const content::World world =
        content::loadWorldFile(content::bakedMap(sim::docks::kWorldName));
    const sim::TileQuery tiles(world);
    const std::int32_t px = tiles.sizeX() / 2;
    const std::int32_t py = tiles.sizeY() / 2;
    const auto pz = static_cast<std::int32_t>(sim::docks::kSpawnBand);
    const std::vector<render::Lamp> one{
        render::Lamp{"probe", px, py, pz, 20, render::LampWarmth::Lantern}};
    const render::LampGlow pool = render::LampGlow::build(tiles, one);
    const auto valueAt = [&pool, px, py, pz](std::int32_t d) {
        const render::Rgb g = render::pooledGlow(pool.at(px + d, py, pz));
        return (g.r + g.g + g.b) / 3.0F;
    };
    const float own = valueAt(0);
    const float oneOut = valueAt(1);
    const float twoOut = valueAt(2);
    const float fourOut = valueAt(4);
    REQUIRE(own > 0.5F);
    // The lamp's own cell and the tile beside it come through at full
    // strength: NOTHING GOT BRIGHTER, and nothing blows out that did not
    // blow out before.
    const render::Rgb rawOwn = pool.at(px, py, pz);
    CHECK(own == doctest::Approx((rawOwn.r + rawOwn.g + rawOwn.b) / 3.0F));
    CHECK(oneOut < own);
    CHECK(oneOut > 0.8F * own);
    // Two tiles off keeps a bit over half, four tiles off a twentieth. The
    // unshaped glow the light law still reads puts that last ratio at about
    // seven -- which is the wash the critic photographed.
    CHECK(twoOut > 0.45F * own);
    CHECK(twoOut < 0.7F * own);
    CHECK(fourOut < oneOut / 12.0F);
    // And the shaping never lifts anything: every cell is at most what the
    // field itself holds.
    for (std::int32_t d = 0; d <= 4; ++d) {
        const render::Rgb raw = pool.at(px + d, py, pz);
        CHECK(valueAt(d) <= (raw.r + raw.g + raw.b) / 3.0F + 1.0e-4F);
    }
    MESSAGE("lantern pool: own " << own << ", 1 tile " << oneOut << ", 2 tiles " << twoOut
                                 << ", 4 tiles " << fourOut);
}
