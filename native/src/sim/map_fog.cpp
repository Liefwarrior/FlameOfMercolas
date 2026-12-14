#include "granadad/sim/map_fog.hpp"

#include "granadad/content/lanes.hpp"
#include "granadad/sim/save_bytes.hpp"
#include "granadad/sim/tile_query.hpp"

namespace granadad::sim {

namespace {

using savebytes::putBlob;
using savebytes::putHead;
using savebytes::putI32;
using savebytes::putStr;
using savebytes::putU32;
using savebytes::Reader;

constexpr std::uint8_t kFogVersion = 1;
/// A layer no plan in this game comes near: a guard on a corrupt rectangle,
/// so a bad save can't ask for a gigabyte of bits.
constexpr std::int32_t kMaxLayerSide = 4096;

[[nodiscard]] std::size_t bytesFor(std::int32_t w, std::int32_t h) noexcept {
    const std::size_t tiles = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
    return (tiles + 7U) / 8U;
}

[[nodiscard]] std::int32_t popcount(const std::vector<std::uint8_t>& bits) noexcept {
    std::int32_t n = 0;
    for (std::uint8_t byte : bits) {
        while (byte != 0) {
            n += static_cast<std::int32_t>(byte & 1U);
            byte = static_cast<std::uint8_t>(byte >> 1U);
        }
    }
    return n;
}

}  // namespace

bool MapFogLayer::revealed(std::int32_t x, std::int32_t y) const noexcept {
    if (!contains(x, y)) {
        return false;
    }
    const std::size_t i = static_cast<std::size_t>(y - y0) * static_cast<std::size_t>(w) +
                          static_cast<std::size_t>(x - x0);
    return (bits[i >> 3U] & (1U << (i & 7U))) != 0;
}

bool MapFogLayer::reveal(std::int32_t x, std::int32_t y) noexcept {
    if (!contains(x, y)) {
        return false;
    }
    const std::size_t i = static_cast<std::size_t>(y - y0) * static_cast<std::size_t>(w) +
                          static_cast<std::size_t>(x - x0);
    const std::uint8_t mask = static_cast<std::uint8_t>(1U << (i & 7U));
    if ((bits[i >> 3U] & mask) != 0) {
        return false;
    }
    bits[i >> 3U] = static_cast<std::uint8_t>(bits[i >> 3U] | mask);
    ++seen;
    return true;
}

const MapFogLayer* MapFog::layer(std::string_view world, std::int32_t key) const noexcept {
    for (const MapFogLayer& one : layers_) {
        if (one.key == key && one.world == world) {
            return &one;
        }
    }
    return nullptr;
}

MapFogLayer& MapFog::ensure(std::string_view world, std::int32_t key, std::int32_t x0,
                            std::int32_t y0, std::int32_t w, std::int32_t h) {
    for (MapFogLayer& one : layers_) {
        if (one.key == key && one.world == world) {
            return one;
        }
    }
    MapFogLayer made;
    made.world = std::string(world);
    made.key = key;
    made.x0 = x0;
    made.y0 = y0;
    made.w = w < 1 ? 1 : w;
    made.h = h < 1 ? 1 : h;
    made.bits.assign(bytesFor(made.w, made.h), 0);
    layers_.push_back(std::move(made));
    ++revision_;
    return layers_.back();
}

bool MapFog::revealed(std::string_view world, std::int32_t key, std::int32_t x,
                      std::int32_t y) const noexcept {
    const MapFogLayer* one = layer(world, key);
    return one != nullptr && one->revealed(x, y);
}

std::int32_t MapFog::look(MapFogLayer& layer, const TileQuery& tiles, std::int32_t cx,
                          std::int32_t cy, std::int32_t band, std::int32_t radius) {
    std::int32_t fresh = layer.reveal(cx, cy) ? 1 : 0;
    const std::int32_t r2 = radius * radius;
    // THE SCAN ORDER IS FIXED (row by row, west to east) so the result is the
    // same set of bits however it's reached -- each target's line is its own,
    // and revealing is idempotent, so the order only matters for the count.
    for (std::int32_t ty = cy - radius; ty <= cy + radius; ++ty) {
        for (std::int32_t tx = cx - radius; tx <= cx + radius; ++tx) {
            const std::int32_t ddx = tx - cx;
            const std::int32_t ddy = ty - cy;
            if (ddx * ddx + ddy * ddy > r2 || !layer.contains(tx, ty)) {
                continue;
            }
            // Bresenham from the body to the target. Every tile it passes is
            // seen; the first WALL is seen and ends the line.
            const std::int32_t adx = ddx < 0 ? -ddx : ddx;
            const std::int32_t ady = ddy < 0 ? -ddy : ddy;
            const std::int32_t sx = ddx < 0 ? -1 : 1;
            const std::int32_t sy = ddy < 0 ? -1 : 1;
            std::int32_t err = adx - ady;
            std::int32_t x = cx;
            std::int32_t y = cy;
            while (x != tx || y != ty) {
                const std::int32_t e2 = 2 * err;
                if (e2 > -ady) {
                    err -= ady;
                    x += sx;
                }
                if (e2 < adx) {
                    err += adx;
                    y += sy;
                }
                fresh += layer.reveal(x, y) ? 1 : 0;
                if (tiles.form(x, y, band) == content::TileForm::Wall) {
                    break;
                }
            }
        }
    }
    if (fresh > 0) {
        ++revision_;
    }
    return fresh;
}

void MapFog::encodeSave(std::vector<std::uint8_t>& out) const {
    putHead(out, 'F', 'G', kFogVersion);
    putU32(out, static_cast<std::uint32_t>(layers_.size()));
    for (const MapFogLayer& one : layers_) {
        putStr(out, one.world);
        putI32(out, one.key);
        putI32(out, one.x0);
        putI32(out, one.y0);
        putI32(out, one.w);
        putI32(out, one.h);
        putBlob(out, std::span<const std::uint8_t>(one.bits.data(), one.bits.size()));
    }
}

bool MapFog::decodeSave(std::span<const std::uint8_t> in) {
    Reader r(in);
    if (!r.head('F', 'G', kFogVersion)) {
        return false;
    }
    // A layer row is at least a length word, five ints and a blob length.
    const std::uint32_t count = r.count(4U + 20U + 4U);
    std::vector<MapFogLayer> read;
    read.reserve(count);
    for (std::uint32_t i = 0; i < count && r.ok(); ++i) {
        MapFogLayer one;
        one.world = r.str();
        one.key = r.i32();
        one.x0 = r.i32();
        one.y0 = r.i32();
        one.w = r.i32();
        one.h = r.i32();
        const std::span<const std::uint8_t> bits = r.blob();
        if (!r.ok() || one.w < 1 || one.h < 1 || one.w > kMaxLayerSide ||
            one.h > kMaxLayerSide || bits.size() != bytesFor(one.w, one.h)) {
            return false;
        }
        for (const MapFogLayer& held : read) {
            if (held.key == one.key && held.world == one.world) {
                return false;  // a layer twice
            }
        }
        one.bits.assign(bits.begin(), bits.end());
        one.seen = popcount(one.bits);
        read.push_back(std::move(one));
    }
    if (!r.done()) {
        return false;
    }
    layers_ = std::move(read);
    ++revision_;
    return true;
}

}  // namespace granadad::sim
