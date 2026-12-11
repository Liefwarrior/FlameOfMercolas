#include "granadad/render/map_screen.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string_view>

#include "granadad/render/hud.hpp"
#include "granadad/sim/angle.hpp"
#include "granadad/sim/map_fog.hpp"
#include "granadad/sim/stealth.hpp"
#include "granadad/sim/tile_query.hpp"

namespace granadad::render {

namespace {

// The ward page's own tones (map_view.cpp), so the two pages read as one map.
constexpr Rgb kDoorInk{0.95F, 0.93F, 0.84F};
constexpr Rgb kDoorDot{0.98F, 0.82F, 0.36F};
constexpr Rgb kPlayerTone{1.0F, 0.97F, 0.88F};
constexpr Rgb kCursorTone{0.98F, 0.86F, 0.42F};
constexpr Rgb kScrimTone{0.04F, 0.035F, 0.05F};
/// Ground you haven't seen: a shade off the panel's own ground, so the fog
/// reads as paper not yet drawn on rather than as a hole.
constexpr Rgb kFogTone{0.075F, 0.07F, 0.08F};
constexpr Rgb kFogTick{0.20F, 0.18F, 0.15F};
/// People you know -- the dialogue ledger's -- in a cool ink no building has.
constexpr Rgb kPersonTone{0.62F, 0.82F, 0.92F};
constexpr Rgb kBearingTone{0.98F, 0.86F, 0.42F};

/// Pixels a tile at each rung, at 1080 lines. Rung 0 sees a whole level of the
/// outfall; rung 3 is a room you can count the flagstones of.
constexpr int kLocalRungs[] = {4, 6, 9, 13, 18};
constexpr int kLocalRungCount = static_cast<int>(sizeof(kLocalRungs) / sizeof(kLocalRungs[0]));

constexpr int kLocalMapShare = 68;
constexpr int kLocalMinMapCells = 30;
constexpr int kLocalMinDetailCells = 22;
constexpr std::int32_t kLowerScanBands = 3;

[[nodiscard]] std::string shoutText(std::string_view text) {
    std::string out(text);
    for (char& c : out) {
        if (c >= 'a' && c <= 'z') {
            c = static_cast<char>(c - 'a' + 'A');
        }
    }
    return out;
}

[[nodiscard]] PanelRect clipTo(const PanelRect& rect, const PanelRect& pane) {
    const int x0 = std::max(rect.x, pane.x);
    const int y0 = std::max(rect.y, pane.y);
    const int x1 = std::min(rect.right(), pane.right());
    const int y1 = std::min(rect.bottom(), pane.bottom());
    return PanelRect{x0, y0, std::max(0, x1 - x0), std::max(0, y1 - y0)};
}

void fillTri(Framebuffer& target, float x0, float y0, float x1, float y1, float x2, float y2,
             const Rgb& colour, float alpha) {
    const auto edge = [](float ax, float ay, float bx, float by, float px, float py) {
        return (bx - ax) * (py - ay) - (by - ay) * (px - ax);
    };
    const float area = edge(x0, y0, x1, y1, x2, y2);
    if (area == 0.0F) {
        return;
    }
    const int minX = static_cast<int>(std::floor(std::min({x0, x1, x2})));
    const int maxX = static_cast<int>(std::ceil(std::max({x0, x1, x2})));
    const int minY = static_cast<int>(std::floor(std::min({y0, y1, y2})));
    const int maxY = static_cast<int>(std::ceil(std::max({y0, y1, y2})));
    const float sign = area > 0.0F ? 1.0F : -1.0F;
    for (int y = minY; y <= maxY; ++y) {
        for (int x = minX; x <= maxX; ++x) {
            const float px = static_cast<float>(x) + 0.5F;
            const float py = static_cast<float>(y) + 0.5F;
            if (edge(x0, y0, x1, y1, px, py) * sign >= 0.0F &&
                edge(x1, y1, x2, y2, px, py) * sign >= 0.0F &&
                edge(x2, y2, x0, y0, px, py) * sign >= 0.0F) {
                target.blend(x, y, colour, alpha);
            }
        }
    }
}

/// The body as a facing wedge -- the ward page's own mark, at this page's size.
void drawWedge(Framebuffer& target, float px, float py, std::int32_t yawBam, int scale,
               float alpha) {
    const float rad =
        static_cast<float>(yawBam) * (6.28318530718F / static_cast<float>(sim::kTurnFull));
    const float fx = std::sin(rad);
    const float fy = -std::cos(rad);
    const float size = 4.0F + 0.9F * static_cast<float>(scale);
    const float tipX = px + fx * size;
    const float tipY = py + fy * size;
    const float backX = px - fx * size * 0.7F;
    const float backY = py - fy * size * 0.7F;
    const float sideX = -fy * size * 0.55F;
    const float sideY = fx * size * 0.55F;
    fillTri(target, tipX + fx, tipY + fy, backX + sideX * 1.5F, backY + sideY * 1.5F,
            backX - sideX * 1.5F, backY - sideY * 1.5F, Rgb{0.05F, 0.04F, 0.05F}, 0.85F * alpha);
    fillTri(target, tipX, tipY, backX + sideX, backY + sideY, backX - sideX, backY - sideY,
            kPlayerTone, alpha);
}

[[nodiscard]] int localScale(int zoom, int frameHeight) {
    const int rung = kLocalRungs[std::clamp(zoom, 0, kLocalRungCount - 1)];
    return std::max(1, (rung * frameHeight + 540) / 1080);
}

[[nodiscard]] bool seen(const LocalMapState& state, std::int32_t x, std::int32_t y) {
    if (state.fog == nullptr) {
        return true;
    }
    return state.fog->revealed(x, y);
}

[[nodiscard]] std::vector<PanelOption> localNav(const LocalMapState& state) {
    std::vector<PanelOption> out;
    out.push_back(PanelOption{state.navPanKeys, "PAN", "", kCursorTone, InkRole::Dim, false});
    out.push_back(PanelOption{state.navZoomKeys, "ZOOM", "", kCursorTone, InkRole::Dim, false});
    if (!state.navCentreKey.empty()) {
        out.push_back(
            PanelOption{state.navCentreKey, "ON ME", "", kCursorTone, InkRole::Dim, false});
    }
    if (!state.navViewKey.empty()) {
        out.push_back(PanelOption{state.navViewKey, "WARD", "", kCursorTone, InkRole::Dim, false});
    }
    out.push_back(PanelOption{state.navCloseKey, "CLOSE", "", kCursorTone, InkRole::Dim, false});
    return out;
}

[[nodiscard]] OptionListStyle localNavStyle() {
    OptionListStyle style;
    style.showKeys = true;
    style.maxColumns = 5;
    style.gutterCells = 2;
    style.alignValues = false;
    return style;
}

// --- signatures -------------------------------------------------------------

struct Fnv {
    std::uint64_t h = 1469598103934665603ULL;
    void byte(std::uint8_t b) noexcept {
        h ^= b;
        h *= 1099511628211ULL;
    }
    void u64(std::uint64_t u) noexcept {
        for (int i = 0; i < 8; ++i) {
            byte(static_cast<std::uint8_t>((u >> (8 * i)) & 0xFFU));
        }
    }
    void i64(std::int64_t v) noexcept { u64(static_cast<std::uint64_t>(v)); }
    void f32(float v) noexcept { u64(std::bit_cast<std::uint32_t>(v)); }
    void str(std::string_view s) noexcept {
        i64(static_cast<std::int64_t>(s.size()));
        for (const char c : s) {
            byte(static_cast<std::uint8_t>(c));
        }
    }
    void ptr(const void* p) noexcept { u64(reinterpret_cast<std::uintptr_t>(p)); }
    void rect(const PanelRect& r) noexcept {
        i64(r.x);
        i64(r.y);
        i64(r.w);
        i64(r.h);
    }
};

void hashMark(Fnv& f, const LocalMapMark& m) {
    f.i64(m.x);
    f.i64(m.y);
    f.i64(m.x1);
    f.i64(m.y1);
    f.byte(static_cast<std::uint8_t>(m.kind));
    f.str(m.name);
}

void hashWardLive(Fnv& f, const DistrictMapState& s) {
    f.f32(s.playerX);
    f.f32(s.playerY);
    f.i64(s.yawBam);
    f.str(s.title);
    f.str(s.alert);
    f.f32(s.tutor);
    f.f32(s.commitPulse);
    f.i64(s.selected);
    f.i64(s.zoom);
    f.byte(static_cast<std::uint8_t>(s.tab));
    f.i64(s.detailFirst);
    f.i64(static_cast<std::int64_t>(s.people.size()));
    for (const MapPersonRow& p : s.people) {
        f.str(p.name);
        f.str(p.what);
        f.i64(p.x);
        f.i64(p.y);
    }
    f.str(s.readout);
    f.str(s.navMoveKeys);
    f.str(s.navTabKeys);
    f.str(s.navZoomKeys);
    f.str(s.navPageKeys);
    f.str(s.navCloseKey);
    f.byte(s.showDigits ? 1U : 0U);
    f.str(s.commitKey);
    f.str(s.travelKey);
    f.str(s.travelCost);
    f.str(s.travelRefusal);
    f.str(s.travelVerb);
    f.str(s.navViewKey);
}

void hashLocalLive(Fnv& f, const LocalMapState& s) {
    f.f32(s.playerX);
    f.f32(s.playerY);
    f.i64(s.yawBam);
    f.i64(static_cast<std::int64_t>(s.people.size()));
    for (const LocalMapMark& m : s.people) {
        hashMark(f, m);
    }
    f.byte(s.hasBearing ? 1U : 0U);
    f.i64(s.bearingBam);
    f.str(s.bearingName);
    f.str(s.title);
    f.str(s.where);
    f.str(s.level);
    f.str(s.readout);
    f.str(s.alert);
    f.i64(s.exploredPercent);
    f.str(s.navViewKey);
    f.str(s.viewRefusal);
    f.str(s.navPanKeys);
    f.str(s.navZoomKeys);
    f.str(s.navCentreKey);
    f.str(s.navCloseKey);
    f.f32(s.tutor);
}

void hashConfirm(Fnv& f, const PassageConfirmState& c) {
    f.byte(c.open ? 1U : 0U);
    if (!c.open) {
        return;
    }
    f.str(c.title);
    f.str(c.hand);
    f.str(c.from);
    f.str(c.to);
    f.str(c.fare);
    f.str(c.hours);
    f.str(c.arrive);
    f.str(c.purse);
    f.str(c.confirmKey);
    f.str(c.cancelKey);
}

/// `src` over `dst` at (ox, oy), straight alpha -- the framebuffer's own
/// "over". A transparent destination takes the source's bytes as they are,
/// which is what makes a cached page byte-identical to one drawn in place.
void blitOver(Framebuffer& dst, const Framebuffer& src, int ox, int oy) {
    const int x0 = std::max(0, ox);
    const int y0 = std::max(0, oy);
    const int x1 = std::min(dst.width(), ox + src.width());
    const int y1 = std::min(dst.height(), oy + src.height());
    if (x0 >= x1 || y0 >= y1) {
        return;
    }
    std::vector<std::uint32_t>& out = dst.pixels();
    const std::vector<std::uint32_t>& in = src.pixels();
    for (int y = y0; y < y1; ++y) {
        const std::size_t di = dst.index(x0, y);
        const std::size_t si = src.index(x0 - ox, y - oy);
        const int n = x1 - x0;
        for (int i = 0; i < n; ++i) {
            const std::uint32_t s = in[si + static_cast<std::size_t>(i)];
            const std::uint32_t sa = s >> 24;
            if (sa == 0U) {
                continue;
            }
            std::uint32_t& d = out[di + static_cast<std::size_t>(i)];
            if (sa == 0xFFU || (d >> 24) == 0U) {
                d = s;
                continue;
            }
            dst.blend(x0 + i, y, unpackRgb(s), unpackAlpha(s));
        }
    }
}

void drawLocalMarkGlyph(Framebuffer& target, const PanelRect& plan, int cx, int cy, int r,
                        LocalMarkKind kind, float alpha) {
    const PanelInk& ink = panelInk();
    const auto px = [&](int x, int y, const Rgb& tone, float a) {
        if (x >= plan.x && y >= plan.y && x < plan.right() && y < plan.bottom()) {
            target.blend(x, y, tone, a);
        }
    };
    const Rgb dark{0.05F, 0.04F, 0.05F};
    for (int dy = -r - 1; dy <= r + 1; ++dy) {
        for (int dx = -r - 1; dx <= r + 1; ++dx) {
            const int ax = std::abs(dx);
            const int ay = std::abs(dy);
            const int cheb = std::max(ax, ay);
            bool on = false;
            bool halo = false;
            Rgb tone = kDoorDot;
            switch (kind) {
                case LocalMarkKind::Door:
                    on = cheb <= r / 2;
                    halo = cheb <= r / 2 + 1;
                    break;
                case LocalMarkKind::Stage:
                    // a diamond, the fare's ink -- the ward page's stage mark
                    tone = ink.number;
                    on = ax + ay <= r;
                    halo = ax + ay <= r + 1;
                    break;
                case LocalMarkKind::Stair:
                    // three treads
                    tone = ink.prose;
                    on = cheb <= r && (dy + r) % 3 != 2;
                    halo = cheb <= r + 1;
                    break;
                case LocalMarkKind::Grate:
                    // bars
                    tone = ink.prose;
                    on = cheb <= r && ((dx + r) % 2 == 0 || ay == r);
                    halo = cheb <= r + 1;
                    break;
                case LocalMarkKind::Lift:
                    // a box with its rope
                    tone = ink.prose;
                    on = cheb == r || (dx == 0 && dy <= 0);
                    halo = cheb <= r + 1;
                    break;
                case LocalMarkKind::Person:
                    tone = kPersonTone;
                    on = ax * ax + ay * ay <= r * r;
                    halo = ax * ax + ay * ay <= (r + 1) * (r + 1);
                    break;
                case LocalMarkKind::Room:
                default:
                    break;
            }
            if (on) {
                px(cx + dx, cy + dy, tone, alpha);
            } else if (halo) {
                px(cx + dx, cy + dy, dark, 0.85F * alpha);
            }
        }
    }
}

struct LabelBox {
    int x0 = 0;
    int y0 = 0;
    int x1 = 0;
    int y1 = 0;
    bool mark = false;  // a glyph's ground: kept clear, but no extra air
};

/// A name beside a mark, on its thin scrim, if it fits the plan and clears
/// every name already down. Returns whether it was printed.
bool placeLabel(Framebuffer& target, const PanelRect& plan, std::vector<LabelBox>& taken, int x,
                int y, std::string_view text, const Rgb& tone, int scale, float alpha) {
    const int w = textWidth(text, scale);
    const int h = 7 * scale;
    if (w <= 0) {
        return false;
    }
    const LabelBox box{x - 1, y - 1, x + w + 1, y + h, false};
    if (box.x0 < plan.x || box.y0 < plan.y || box.x1 > plan.right() || box.y1 > plan.bottom()) {
        return false;
    }
    // Two names never touch: clear air between them on a line.
    for (const LabelBox& held : taken) {
        const int air = held.mark ? 0 : 16 * scale;
        const int lid = held.mark ? 0 : scale;
        if (box.x0 < held.x1 + air && held.x0 < box.x1 + air && box.y0 < held.y1 + lid &&
            held.y0 < box.y1 + lid) {
            return false;
        }
    }
    taken.push_back(box);
    target.fillRect(x - 1, y - 1, w + 2, h, kScrimTone, 0.72F * alpha);
    drawText(target, x, y, text, tone, alpha, scale);
    return true;
}

[[nodiscard]] std::string compassWordOf(std::string_view point) {
    if (point == "N") return "NORTH";
    if (point == "NE") return "NORTHEAST";
    if (point == "E") return "EAST";
    if (point == "SE") return "SOUTHEAST";
    if (point == "S") return "SOUTH";
    if (point == "SW") return "SOUTHWEST";
    if (point == "W") return "WEST";
    if (point == "NW") return "NORTHWEST";
    return std::string(point);
}

}  // namespace

int localMapZoomSteps() noexcept { return kLocalRungCount; }

LocalMapLayout localMapLayout(int frameWidth, int frameHeight, const LocalMapState& state) {
    LocalMapLayout out;
    out.metric = panelMetric(frameWidth, frameHeight);
    // ROUND 5: the notes' inset (panelEdgeInset) -- the strip rides this
    // page's top border too.
    const int inset = panelEdgeInset(frameHeight, out.metric);
    const int cells = out.metric.cellsIn(frameWidth - 2 * inset);
    const int rows = out.metric.rowsIn(frameHeight - 2 * inset);
    if (cells < 12 || rows < 12) {
        return out;
    }
    out.bounds = PanelRect{(frameWidth - out.metric.widthOf(cells)) / 2,
                           (frameHeight - out.metric.heightOf(rows)) / 2,
                           out.metric.widthOf(cells), out.metric.heightOf(rows)};
    out.interior =
        PanelRect{out.bounds.x + out.metric.cellW(), out.bounds.y + out.metric.cellH(),
                  out.metric.widthOf(cells - 2), out.metric.heightOf(rows - 2)};
    // The nav band takes two rows only when one won't hold it.
    const std::vector<PanelOption> nav = localNav(state);
    const OptionListPlan probe = planOptionList(
        nav, PanelRect{out.interior.x, out.interior.y, out.interior.w, out.metric.cellH()},
        out.metric, localNavStyle());
    const int navRows = optionListNaturalCells(probe, 2) > out.metric.cellsIn(out.interior.w) ? 2 : 1;
    const std::vector<PanelRect> bands = splitRows(out.interior, out.metric,
                                                   {
                                                       spanCells(1),
                                                       spanCells(1),
                                                       spanWeight(1),
                                                       spanCells(1),
                                                       spanCells(navRows),
                                                   });
    const auto rowOf = [&out](const PanelRect& band) {
        return (band.y - out.interior.y) / out.metric.cellH();
    };
    out.headerBand = bands[0];
    out.tabRow = rowOf(bands[0]);
    out.bodyRow = rowOf(bands[2]);
    out.bodyRows = out.metric.rowsIn(bands[2].h);
    out.navBand = bands[4];
    out.ruleRows = {rowOf(bands[1]), rowOf(bands[3])};
    const MasterDetail body = splitMasterDetail(bands[2], out.metric, kLocalMapShare,
                                                kLocalMinMapCells, kLocalMinDetailCells);
    out.split = body.split;
    out.mapPane = body.master;
    out.detailPane = body.detail;
    out.dividerCell = body.dividerCell;
    const PanelRect plan = out.mapPane.inset(out.metric.cellW() / 2, out.metric.cellH() / 4);
    out.viewport = mapViewport(plan, state.bounds, localScale(state.zoom, frameHeight),
                               state.centreX, state.centreY);
    out.usable = out.bodyRows >= 3;
    return out;
}

void drawLocalMap(Framebuffer& target, const LocalMapState& state, MapLayer layer) {
    if (state.tiles == nullptr || state.palette == nullptr || state.openAmount <= 0.0F) {
        return;
    }
    const LocalMapLayout layout = localMapLayout(target.width(), target.height(), state);
    if (!layout.usable) {
        return;
    }
    const bool base = layer == MapLayer::Base;
    const float alpha = std::min(1.0F, state.openAmount);
    const PanelMetric metric = layout.metric;
    const PanelInk& ink = panelInk();
    const MapViewport& view = layout.viewport;
    const PanelRect plan = view.pane;
    const sim::TileQuery& tiles = *state.tiles;
    const MapPalette& palette = *state.palette;
    const int labelScale = std::max(1, metric.scale);

    FrameStyle style;
    style.junction = Motif::Diamond;
    style.alpha = alpha;
    style.stipple = false;
    style.groundAlpha = kPageGroundAlpha;
    PanelFrame frame(target, layout.bounds, metric, style);
    for (const int r : layout.ruleRows) {
        frame.addRule(r);
    }
    if (layout.split) {
        frame.addDivider(layout.dividerCell, layout.bodyRow, layout.bodyRows);
    }

    if (base) {
        frame.draw();

        // --- the plan, through the fog ----------------------------------
        // Seen ground in the district's own tones; the edge of what you've
        // seen a step darker, so the fog has a shore rather than a cliff;
        // unseen ground a flat shade with a tick at each tile's heart, the
        // squared paper the plan hasn't been drawn on yet.
        const std::int32_t x0 = std::max(state.bounds.minX, view.tileOfPx(plan.x));
        const std::int32_t x1 = std::min(state.bounds.maxX, view.tileOfPx(plan.right() - 1));
        const std::int32_t y0 = std::max(state.bounds.minY, view.tileOfPy(plan.y));
        const std::int32_t y1 = std::min(state.bounds.maxY, view.tileOfPy(plan.bottom() - 1));
        const int tick = view.scale >= 6 ? std::max(1, view.scale / 6) : 0;
        for (std::int32_t y = y0; y <= y1; ++y) {
            for (std::int32_t x = x0; x <= x1; ++x) {
                const PanelRect cellRect =
                    clipTo(PanelRect{view.pxOfX(static_cast<float>(x)),
                                     view.pxOfY(static_cast<float>(y)), view.scale, view.scale},
                           plan);
                if (cellRect.empty()) {
                    continue;
                }
                if (!seen(state, x, y)) {
                    target.fillRect(cellRect.x, cellRect.y, cellRect.w, cellRect.h, kFogTone,
                                    0.96F * alpha);
                    if (tick > 0 && cellRect.w == view.scale && cellRect.h == view.scale) {
                        target.fillRect(cellRect.x + (view.scale - tick) / 2,
                                        cellRect.y + (view.scale - tick) / 2, tick, tick, kFogTick,
                                        0.8F * alpha);
                    }
                    continue;
                }
                const MapCell cell = mapCellAt(tiles, x, y, state.band);
                Rgb tone;
                switch (cell) {
                    case MapCell::Wall:
                        tone = palette.wallTone(tiles.material(x, y, state.band));
                        // A wall on the local plan is the line you walked
                        // beside: lifted, so a room reads as its outline.
                        tone = Rgb{std::min(1.0F, tone.r * 1.6F + 0.06F),
                                   std::min(1.0F, tone.g * 1.6F + 0.055F),
                                   std::min(1.0F, tone.b * 1.6F + 0.06F)};
                        break;
                    case MapCell::Floor:
                        tone = palette.floorTone(tiles.material(x, y, state.band));
                        break;
                    case MapCell::LowerFloor: {
                        std::uint16_t material = 0;
                        for (std::int32_t z = state.band - 1; z >= state.band - kLowerScanBands;
                             --z) {
                            if (tiles.walkable(x, y, z)) {
                                material = tiles.material(x, y, z);
                                break;
                            }
                        }
                        tone = palette.floorTone(material) * 0.42F;
                        break;
                    }
                    case MapCell::Water:
                        tone = palette.water;
                        break;
                    case MapCell::Void:
                    default:
                        continue;  // seen, and nothing there: the ground is the void
                }
                // The shore: a seen tile with an unseen neighbour.
                const bool shore = !seen(state, x - 1, y) || !seen(state, x + 1, y) ||
                                   !seen(state, x, y - 1) || !seen(state, x, y + 1);
                target.fillRect(cellRect.x, cellRect.y, cellRect.w, cellRect.h,
                                shore ? tone * 0.62F : tone, 0.96F * alpha);
            }
        }

        // --- the marks, on seen ground only --------------------------------
        std::vector<LabelBox> taken;
        const int glyph = std::max(2, view.scale / 2 + 1);
        const bool names = view.scale >= localScale(1, target.height());
        // Rooms first: their names sit inside them and everything else
        // steps round them.
        for (const LocalMapMark& mark : state.marks) {
            if (mark.kind != LocalMarkKind::Room) {
                continue;
            }
            const std::int32_t cx = (mark.x + mark.x1) / 2;
            const std::int32_t cy = (mark.y + mark.y1) / 2;
            if (!seen(state, cx, cy)) {
                continue;
            }
            const std::string name = shoutText(mark.name);
            const int w = textWidth(name, labelScale);
            const int px = view.pxOfX(static_cast<float>(cx) + 0.5F) - w / 2;
            const int py = view.pxOfY(static_cast<float>(cy) + 0.5F) - 7 * labelScale / 2;
            // Centred, else a line lower, else a line higher.
            const int step = 9 * labelScale;
            if (!placeLabel(target, plan, taken, px, py, name, ink.dim, labelScale, alpha) &&
                !placeLabel(target, plan, taken, px, py + step, name, ink.dim, labelScale, alpha)) {
                (void)placeLabel(target, plan, taken, px, py - step, name, ink.dim, labelScale,
                                 alpha);
            }
        }
        // Every glyph first, each one holding its own ground, so no name
        // is ever printed across a mark.
        struct GlyphAt {
            const LocalMapMark* mark;
            int cx;
            int cy;
        };
        std::vector<GlyphAt> glyphs;
        for (const LocalMapMark& mark : state.marks) {
            if (mark.kind == LocalMarkKind::Room || !seen(state, mark.x, mark.y)) {
                continue;
            }
            const int cx = view.pxOfX(static_cast<float>(mark.x) + 0.5F);
            const int cy = view.pxOfY(static_cast<float>(mark.y) + 0.5F);
            if (cx < plan.x || cy < plan.y || cx >= plan.right() || cy >= plan.bottom()) {
                continue;
            }
            drawLocalMarkGlyph(target, plan, cx, cy, glyph, mark.kind, alpha);
            glyphs.push_back(GlyphAt{&mark, cx, cy});
        }
        for (const GlyphAt& at : glyphs) {
            const LocalMapMark& mark = *at.mark;
            if (!names || mark.name.empty()) {
                continue;
            }
            const int cx = at.cx;
            const int cy = at.cy;
            // The other marks are in the way; this one's own isn't.
            std::vector<LabelBox> blocked = taken;
            for (const GlyphAt& other : glyphs) {
                if (other.mark != at.mark) {
                    blocked.push_back(LabelBox{other.cx - glyph, other.cy - glyph,
                                               other.cx + glyph + 1, other.cy + glyph + 1,
                                               true});
                }
            }
            const std::size_t before = blocked.size();
            const Rgb tone = mark.kind == LocalMarkKind::Stage ? ink.number : kDoorInk;
            const std::string name = shoutText(mark.name);
            const int gap = glyph + 3;
            // right of the mark, then left of it, then above it
            if (!placeLabel(target, plan, blocked, cx + gap, cy - 7 * labelScale / 2, name, tone,
                            labelScale, alpha) &&
                !placeLabel(target, plan, blocked, cx - gap - textWidth(name, labelScale),
                            cy - 7 * labelScale / 2, name, tone, labelScale, alpha)) {
                (void)placeLabel(target, plan, blocked, cx - textWidth(name, labelScale) / 2,
                                 cy - gap - 7 * labelScale, name, tone, labelScale, alpha);
            }
            if (blocked.size() > before) {
                taken.push_back(blocked.back());
            }
        }
        return;
    }

    // ===================== LIVE =========================================
    if (!state.alert.empty()) {
        drawCellText(target, layout.headerBand, metric, 0, 0,
                     clipToWidth(state.alert, layout.headerBand.w, metric.scale),
                     Rgb{0.95F, 0.62F, 0.35F}, alpha);
    } else {
        drawTabRow(target, frame.band(layout.tabRow, 1), metric, shoutText(state.title), {}, -1,
                   state.readout, kCursorTone, alpha);
    }

    const float playerPx = static_cast<float>(view.pxOfX(state.playerX));
    const float playerPy = static_cast<float>(view.pxOfY(state.playerY));
    const bool playerOn = playerPx >= static_cast<float>(plan.x) &&
                          playerPx < static_cast<float>(plan.right()) &&
                          playerPy >= static_cast<float>(plan.y) &&
                          playerPy < static_cast<float>(plan.bottom());

    // --- THE FOLLOWED BEARING (D8) ----------------------------------------
    // The compass's one bearing, laid on the plan: a dashed ray from you to
    // the plan's edge. It says which way, never where -- the same promise
    // the compass makes, and no marker at the end of it.
    // The plan's own box on screen: the ray and its name stay on the level.
    const PanelRect levelPx = clipTo(
        PanelRect{view.pxOfX(static_cast<float>(state.bounds.minX)),
                  view.pxOfY(static_cast<float>(state.bounds.minY)),
                  view.pxOfX(static_cast<float>(state.bounds.maxX) + 1.0F) -
                      view.pxOfX(static_cast<float>(state.bounds.minX)),
                  view.pxOfY(static_cast<float>(state.bounds.maxY) + 1.0F) -
                      view.pxOfY(static_cast<float>(state.bounds.minY))},
        plan);
    if (state.hasBearing && playerOn && !levelPx.empty()) {
        const float rad = static_cast<float>(state.bearingBam) *
                          (6.28318530718F / static_cast<float>(sim::kTurnFull));
        const float fx = std::sin(rad);
        const float fy = -std::cos(rad);
        const int dash = std::max(3, view.scale);
        const int thick = std::max(1, metric.scale / 2);
        int lastX = 0;
        int lastY = 0;
        for (int step = view.scale + 6;; ++step) {
            const float t = static_cast<float>(step);
            const int x = static_cast<int>(playerPx + fx * t);
            const int y = static_cast<int>(playerPy + fy * t);
            if (x < levelPx.x || y < levelPx.y || x >= levelPx.right() || y >= levelPx.bottom()) {
                break;
            }
            lastX = x;
            lastY = y;
            if ((step / dash) % 2 == 0) {
                target.fillRect(x - thick / 2, y - thick / 2, thick, thick, kBearingTone,
                                0.85F * alpha);
            }
        }
        if (!state.bearingName.empty() && (lastX != 0 || lastY != 0)) {
            std::vector<LabelBox> none;
            const std::string name = shoutText(state.bearingName);
            const int w = textWidth(name, labelScale);
            const int h = 7 * labelScale;
            const int tx = std::clamp(lastX - w / 2, levelPx.x + 2, std::max(levelPx.x + 2, levelPx.right() - w - 2));
            const int ty = std::clamp(lastY - h / 2, levelPx.y + 2, std::max(levelPx.y + 2, levelPx.bottom() - h - 2));
            (void)placeLabel(target, plan, none, tx, ty, name, kBearingTone, labelScale, alpha);
        }
    }

    // --- people you know, where they stand ---------------------------------
    {
        std::vector<LabelBox> taken;
        const int glyph = std::max(2, view.scale / 2);
        for (const LocalMapMark& who : state.people) {
            if (!seen(state, who.x, who.y)) {
                continue;
            }
            const int cx = view.pxOfX(static_cast<float>(who.x) + 0.5F);
            const int cy = view.pxOfY(static_cast<float>(who.y) + 0.5F);
            if (cx < plan.x || cy < plan.y || cx >= plan.right() || cy >= plan.bottom()) {
                continue;
            }
            drawLocalMarkGlyph(target, plan, cx, cy, glyph, LocalMarkKind::Person, alpha);
            if (view.scale >= localScale(2, target.height()) && !who.name.empty()) {
                (void)placeLabel(target, plan, taken, cx + glyph + 3, cy - 7 * labelScale / 2,
                                 shoutText(who.name), kPersonTone, labelScale, alpha);
            }
        }
    }

    if (playerOn) {
        drawWedge(target, playerPx, playerPy, state.yawBam, view.scale, alpha);
    }

    // --- the detail pane ---------------------------------------------------
    if (layout.split) {
        const PanelRect pane = layout.detailPane;
        const int paneRows = metric.rowsIn(pane.h);
        const std::string badge = shoutText(state.where.empty() ? state.title : state.where);
        const int badgeCells =
            std::min(metric.cellsIn(pane.w), static_cast<int>(badge.size()) + 2);
        drawInvertedFill(target, pane, metric, 0, 0, badgeCells, kCursorTone, alpha);
        drawCellTextKnockout(target, pane, metric, 1, 0,
                             clipToWidth(badge, metric.widthOf(badgeCells - 2), metric.scale),
                             ink.knockout, alpha);
        const PanelRect bodyPane{pane.x, pane.y + metric.heightOf(2),
                                 std::max(0, pane.w - metric.cellW()),
                                 metric.heightOf(std::max(0, paneRows - 3))};
        std::vector<PanelFact> facts;
        if (!state.level.empty()) {
            facts.push_back(PanelFact{"FLOOR", shoutText(state.level), InkRole::Prose});
        }
        if (state.exploredPercent >= 0) {
            facts.push_back(PanelFact{"SEEN", std::to_string(state.exploredPercent) + "%",
                                      InkRole::Number});
        }
        if (state.hasBearing) {
            const std::string point(sim::compass_point(state.bearingBam));
            facts.push_back(PanelFact{"FOLLOWING",
                                      state.bearingName.empty()
                                          ? compassWordOf(point)
                                          : shoutText(state.bearingName) + " - " + point,
                                      InkRole::Accent});
            // LAYOUT PASS (P15+): a name too long to share its row with the
            // point gives the point a row of its own, never a cut.
            const int column = factValueColumn(facts, bodyPane, metric);
            const int room = metric.cellsIn(bodyPane.w) - column;
            if (!state.bearingName.empty() && static_cast<int>(facts.back().value.size()) > room) {
                // The name turns over at its words under its own column.
                const std::string name = shoutText(state.bearingName) + " - " + point;
                facts.pop_back();
                std::string label = "FOLLOWING";
                std::string line;
                const auto flush = [&]() {
                    facts.push_back(PanelFact{label, line, InkRole::Accent});
                    label.clear();
                    line.clear();
                };
                std::size_t at = 0;
                while (at <= name.size()) {
                    const std::size_t space = std::min(name.find(' ', at), name.size());
                    const std::string word = name.substr(at, space - at);
                    if (!line.empty() &&
                        static_cast<int>(line.size() + 1 + word.size()) > room) {
                        flush();
                    }
                    line += (line.empty() ? "" : " ") + word;
                    at = space + 1;
                }
                if (!line.empty()) {
                    flush();
                }
            }
        }
        drawFacts(target, bodyPane, metric, facts, -1, alpha);
        int row = static_cast<int>(facts.size()) + 1;
        // Who you know on this plan, nearest first, with the way to them.
        std::vector<const LocalMapMark*> near;
        for (const LocalMapMark& who : state.people) {
            if (seen(state, who.x, who.y)) {
                near.push_back(&who);
            }
        }
        const std::int32_t pxTile = static_cast<std::int32_t>(state.playerX);
        const std::int32_t pyTile = static_cast<std::int32_t>(state.playerY);
        std::sort(near.begin(), near.end(), [&](const LocalMapMark* a, const LocalMapMark* b) {
            const std::int64_t da = (std::int64_t{a->x} - pxTile) * (a->x - pxTile) +
                                    (std::int64_t{a->y} - pyTile) * (a->y - pyTile);
            const std::int64_t db = (std::int64_t{b->x} - pxTile) * (b->x - pxTile) +
                                    (std::int64_t{b->y} - pyTile) * (b->y - pyTile);
            if (da != db) {
                return da < db;
            }
            return a->name < b->name;
        });
        const int listRows = metric.rowsIn(bodyPane.h);
        if (row < listRows) {
            drawCellText(target, bodyPane, metric, 0, row,
                         near.empty() ? "NOBODY YOU KNOW." : "PEOPLE YOU KNOW",
                         near.empty() ? ink.dim : ink.prose, alpha);
            row += 1;
            const int cellsW = metric.cellsIn(bodyPane.w);
            for (const LocalMapMark* who : near) {
                if (row >= listRows) {
                    break;
                }
                const std::int32_t dx = who->x - pxTile;
                const std::int32_t dy = who->y - pyTile;
                const std::int32_t paces = static_cast<std::int32_t>(std::lround(
                    std::sqrt(static_cast<double>(dx) * dx + static_cast<double>(dy) * dy)));
                const std::string way =
                    paces <= 1 ? std::string("HERE")
                               : std::string(sim::compass_point(
                                     sim::bearingTo(pxTile, pyTile, who->x, who->y))) +
                                     " " + std::to_string(paces);
                const int wayCells = static_cast<int>(way.size());
                const std::string name =
                    clipToWidth(shoutText(who->name),
                                metric.widthOf(std::max(1, cellsW - wayCells - 2)), metric.scale);
                drawCellText(target, bodyPane, metric, 0, row, name, kPersonTone, alpha);
                drawCellTextRight(target, bodyPane, metric, 0, row, way, ink.number, alpha);
                row += 1;
            }
        }
        if (!state.viewRefusal.empty() && paneRows >= 2) {
            drawCellText(target, pane, metric, 0, paneRows - 1,
                         clipToWidth(state.viewRefusal, pane.w, metric.scale), ink.dim, alpha);
        }
    }

    // --- the nav band -----------------------------------------------------
    const std::vector<PanelOption> nav = localNav(state);
    const OptionListPlan navPlan = planOptionList(nav, layout.navBand, metric, localNavStyle());
    // ROUND 5 (the director): THE WORDS STAY. Once the tutor ran out the
    // foot was "+ - C L M", keys with nothing to say what they do -- a map
    // is opened rarely enough that its keys are never learned for good.
    drawOptionListPlanned(target, layout.navBand, metric, nav, -1, navPlan, alpha);
}

void drawPassageConfirm(Framebuffer& target, const PassageConfirmState& confirm, float alpha) {
    if (!confirm.open || alpha <= 0.0F) {
        return;
    }
    const PanelMetric metric = panelMetric(target.width(), target.height());
    const PanelInk& ink = panelInk();
    // A small modal, a measure wide: the reference's own confirm.
    const std::vector<PanelFact> facts{
        PanelFact{"FROM", shoutText(confirm.from), InkRole::Prose},
        PanelFact{"TO", shoutText(confirm.to), InkRole::Prose},
        PanelFact{"FARE", confirm.fare, InkRole::Number},
        PanelFact{"TAKES", confirm.hours, InkRole::Number},
        PanelFact{"ASHORE BY", confirm.arrive, InkRole::Number},
        PanelFact{"PURSE AFTER", confirm.purse, InkRole::Number},
    };
    const int innerCells = std::clamp(
        std::max({static_cast<int>(confirm.hand.size()), 34,
                  static_cast<int>(confirm.title.size()) + 4}),
        0, std::max(12, metric.cellsIn(target.width()) - 6));
    const int cells = innerCells + 4;
    // badge, air, hand, rule, six facts, rule, two verbs, plus the frame
    const int rows = 1 + 1 + 1 + 1 + 6 + 1 + 2 + 2;
    const PanelRect bounds{(target.width() - metric.widthOf(cells)) / 2,
                           (target.height() - metric.heightOf(rows)) / 2, metric.widthOf(cells),
                           metric.heightOf(rows)};
    // The page under the modal steps back.
    target.fillRect(0, 0, target.width(), target.height(), kScrimTone, 0.58F * alpha);
    FrameStyle style;
    style.junction = Motif::Diamond;
    style.alpha = alpha;
    style.groundAlpha = kPageGroundAlpha;
    PanelFrame frame(target, bounds, metric, style);
    frame.addRule(3);
    frame.addRule(10);
    frame.draw();
    const PanelRect in = frame.interior().inset(metric.cellW(), 0);
    const std::string badge = shoutText("PASSAGE - " + confirm.title);
    drawInvertedFill(target, in, metric, 0, 0, static_cast<int>(badge.size()) + 2, kCursorTone,
                     alpha);
    drawCellTextKnockout(target, in, metric, 1, 0, badge, ink.knockout, alpha);
    drawCellText(target, in, metric, 0, 2, clipToWidth(confirm.hand, in.w, metric.scale),
                 ink.dim, alpha);
    const PanelRect factsRect{in.x, in.y + metric.heightOf(4), in.w, metric.heightOf(6)};
    drawFacts(target, factsRect, metric, facts, -1, alpha);
    const std::string pay = confirm.confirmKey + " - PAY THE FARE";
    const int wrote = drawCellText(target, in, metric, 0, 11, pay, ink.key, alpha);
    drawCellText(target, in, metric, wrote + 1, 11, "(" + confirm.fare + ")", ink.number, alpha);
    drawCellText(target, in, metric, 0, 12, confirm.cancelKey + " - NOT NOW", ink.dim, alpha);
}

std::uint64_t localMapBaseSignature(const LocalMapState& state, int frameWidth,
                                    int frameHeight) {
    Fnv f;
    f.byte(0x4C);  // 'L': never the ward's key
    f.i64(frameWidth);
    f.i64(frameHeight);
    const LocalMapLayout layout = localMapLayout(frameWidth, frameHeight, state);
    f.byte(layout.usable ? 1U : 0U);
    f.byte(layout.split ? 1U : 0U);
    f.rect(layout.bounds);
    f.rect(layout.viewport.pane);
    f.i64(layout.viewport.scale);
    f.i64(layout.viewport.originX);
    f.i64(layout.viewport.originY);
    f.i64(layout.dividerCell);
    f.i64(layout.bodyRow);
    f.i64(layout.bodyRows);
    for (const int r : layout.ruleRows) {
        f.i64(r);
    }
    f.ptr(state.tiles);
    f.ptr(state.palette);
    f.ptr(state.fog);
    f.u64(state.fogRevision);
    f.i64(state.fog != nullptr ? state.fog->seen : -1);
    f.i64(state.band);
    f.i64(state.bounds.minX);
    f.i64(state.bounds.minY);
    f.i64(state.bounds.maxX);
    f.i64(state.bounds.maxY);
    f.i64(static_cast<std::int64_t>(std::lround(std::min(1.0F, state.openAmount) * 4096.0F)));
    f.i64(static_cast<std::int64_t>(state.marks.size()));
    for (const LocalMapMark& m : state.marks) {
        hashMark(f, m);
    }
    return f.h;
}

std::uint64_t mapScreenCompositeSignature(const MapScreenState& state, int frameWidth,
                                          int frameHeight) {
    Fnv f;
    f.i64(frameWidth);
    f.i64(frameHeight);
    f.byte(static_cast<std::uint8_t>(state.view));
    if (state.view == MapScreenView::Ward) {
        hashWardLive(f, state.ward);
    } else {
        hashLocalLive(f, state.local);
    }
    hashConfirm(f, state.confirm);
    return f.h;
}

namespace {

[[nodiscard]] std::uint64_t baseKeyOf(const MapScreenState& state, int w, int h) {
    // LAYOUT PASS (P15+): TEXT SIZE moves every label, so it is in the key.
    const std::uint64_t step = static_cast<std::uint64_t>(panelTextStep()) * 0x9E3779B97F4A7C15ULL;
    return step ^ (state.view == MapScreenView::Ward ? districtMapBaseSignature(state.ward, w, h)
                                                     : localMapBaseSignature(state.local, w, h));
}

[[nodiscard]] float pageAlpha(const MapScreenState& state);

void drawPageLayer(Framebuffer& target, const MapScreenState& state, MapLayer layer) {
    if (state.view == MapScreenView::Ward) {
        drawDistrictMapLayer(target, state.ward, layer);
    } else {
        drawLocalMap(target, state.local, layer);
    }
    if (layer != MapLayer::Base) {
        return;
    }
    // THE MARGINS. The page is laid on whole cells, centred, so a few pixels
    // round it are left over. They take the page's own ground: the map owns
    // the whole frame, and the world under it isn't drawn at all (Session::
    // mapCoversFrame), so a sliver of it must not be what shows at the edge.
    const PanelRect bounds =
        state.view == MapScreenView::Ward
            ? mapPageLayout(target.width(), target.height(), state.ward).bounds
            : localMapLayout(target.width(), target.height(), state.local).bounds;
    if (bounds.empty()) {
        return;
    }
    const float a = kPageGroundAlpha * pageAlpha(state);
    const Rgb ground = panelInk().ground;
    target.fillRect(0, 0, target.width(), bounds.y, ground, a);
    target.fillRect(0, bounds.bottom(), target.width(), target.height() - bounds.bottom(), ground,
                    a);
    target.fillRect(0, bounds.y, bounds.x, bounds.h, ground, a);
    target.fillRect(bounds.right(), bounds.y, target.width() - bounds.right(), bounds.h, ground, a);
}

[[nodiscard]] float pageAlpha(const MapScreenState& state) {
    return std::min(1.0F, state.view == MapScreenView::Ward ? state.ward.openAmount
                                                            : state.local.openAmount);
}

void drawPageWhole(Framebuffer& target, const MapScreenState& state) {
    drawPageLayer(target, state, MapLayer::Base);
    drawPageLayer(target, state, MapLayer::Live);
    drawPassageConfirm(target, state.confirm, pageAlpha(state));
}

}  // namespace

void drawMapScreen(Framebuffer& target, const MapScreenState& state, MapScreenCache* cache) {
    drawMapScreen(target, state, PanelRect{0, 0, target.width(), target.height()}, cache);
}

void drawMapScreen(Framebuffer& target, const MapScreenState& state, const PanelRect& area,
                   MapScreenCache* cache) {
    if (area.empty() || pageAlpha(state) <= 0.0F) {
        return;
    }
    const bool whole =
        area.x == 0 && area.y == 0 && area.w == target.width() && area.h == target.height();
    if (cache == nullptr) {
        if (whole) {
            drawPageWhole(target, state);
            return;
        }
        Framebuffer scratch(area.w, area.h);
        scratch.clearTransparent();
        drawPageWhole(scratch, state);
        blitOver(target, scratch, area.x, area.y);
        return;
    }
    const int w = area.w;
    const int h = area.h;
    const std::uint64_t baseKey = baseKeyOf(state, w, h);
    if (cache->base.width() != w || cache->base.height() != h) {
        cache->base = Framebuffer(w, h);
        cache->composite = Framebuffer(w, h);
        cache->invalidate();
    }
    if (!cache->baseValid || cache->baseKey != baseKey) {
        cache->base.clearTransparent();
        drawPageLayer(cache->base, state, MapLayer::Base);
        cache->baseKey = baseKey;
        cache->baseValid = true;
        cache->compositeValid = false;
        cache->baseDraws += 1;
    }
    Fnv f;
    f.u64(baseKey);
    f.u64(mapScreenCompositeSignature(state, w, h));
    if (!cache->compositeValid || cache->compositeKey != f.h) {
        std::copy(cache->base.pixels().begin(), cache->base.pixels().end(),
                  cache->composite.pixels().begin());
        drawPageLayer(cache->composite, state, MapLayer::Live);
        drawPassageConfirm(cache->composite, state.confirm, pageAlpha(state));
        cache->compositeKey = f.h;
        cache->compositeValid = true;
        cache->compositeDraws += 1;
    }
    blitOver(target, cache->composite, area.x, area.y);
    cache->blits += 1;
}

}  // namespace granadad::render
