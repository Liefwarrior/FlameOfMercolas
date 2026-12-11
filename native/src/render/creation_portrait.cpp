#include "granadad/render/creation_portrait.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace granadad::render {

namespace {

struct C {
    std::uint8_t r, g, b;
};

constexpr std::uint32_t pack(C c) noexcept {
    return 0xFF000000U | (static_cast<std::uint32_t>(c.r) << 16U) | (static_cast<std::uint32_t>(c.g) << 8U) | c.b;
}

[[nodiscard]] C shade(C c, float k) noexcept {
    const auto ch = [k](std::uint8_t v) {
        return static_cast<std::uint8_t>(std::clamp(static_cast<float>(v) * k + 0.5F, 0.0F, 255.0F));
    };
    return C{ch(c.r), ch(c.g), ch(c.b)};
}

[[nodiscard]] C mix(C a, C b, float t) noexcept {
    const auto ch = [t](std::uint8_t x, std::uint8_t y) {
        return static_cast<std::uint8_t>(
            std::lround(static_cast<float>(x) + (static_cast<float>(y) - static_cast<float>(x)) * t));
    };
    return C{ch(a.r, b.r), ch(a.g, b.g), ch(a.b, b.b)};
}

/// The canvas: 40 x 48, the light from the upper left.
struct Canvas {
    PortraitPixels& px;

    void put(int x, int y, C c) {
        if (x >= 0 && x < kPortraitW && y >= 0 && y < kPortraitH) {
            px[static_cast<std::size_t>(y * kPortraitW + x)] = pack(c);
        }
    }
    [[nodiscard]] bool set(int x, int y) const {
        return x >= 0 && x < kPortraitW && y >= 0 && y < kPortraitH &&
               (px[static_cast<std::size_t>(y * kPortraitW + x)] >> 24U) != 0U;
    }
    /// A filled ellipse, lit from the upper left: bright on that shoulder,
    /// dark on the far one.
    void blob(float cx, float cy, float rx, float ry, C c, float light = 0.22F) {
        for (int y = static_cast<int>(cy - ry) - 1; y <= static_cast<int>(cy + ry) + 1; ++y) {
            for (int x = static_cast<int>(cx - rx) - 1; x <= static_cast<int>(cx + rx) + 1; ++x) {
                const float u = (static_cast<float>(x) + 0.5F - cx) / rx;
                const float v = (static_cast<float>(y) + 0.5F - cy) / ry;
                if (u * u + v * v > 1.0F) {
                    continue;
                }
                put(x, y, shade(c, 1.0F + light * (-0.6F * u - 0.5F * v)));
            }
        }
    }
    void rect(int x0, int y0, int x1, int y1, C c, float light = 0.18F) {
        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) {
                const float u = x1 > x0 ? static_cast<float>(x - x0) / static_cast<float>(x1 - x0) * 2.0F - 1.0F : 0.0F;
                put(x, y, shade(c, 1.0F - light * u));
            }
        }
    }
    void line(int x0, int y0, int x1, int y1, C c) {
        const int n = std::max(std::abs(x1 - x0), std::abs(y1 - y0));
        for (int i = 0; i <= n; ++i) {
            const float t = n > 0 ? static_cast<float>(i) / static_cast<float>(n) : 0.0F;
            put(static_cast<int>(std::lround(static_cast<float>(x0) + t * static_cast<float>(x1 - x0))),
                static_cast<int>(std::lround(static_cast<float>(y0) + t * static_cast<float>(y1 - y0))), c);
        }
    }
    /// A dark rim round everything drawn: the bust reads against any pane.
    void outline(C ink) {
        PortraitPixels copy = px;
        const auto on = [&copy](int x, int y) {
            return x >= 0 && x < kPortraitW && y >= 0 && y < kPortraitH &&
                   (copy[static_cast<std::size_t>(y * kPortraitW + x)] >> 24U) != 0U;
        };
        for (int y = 0; y < kPortraitH; ++y) {
            for (int x = 0; x < kPortraitW; ++x) {
                if (!on(x, y) && (on(x - 1, y) || on(x + 1, y) || on(x, y - 1) || on(x, y + 1))) {
                    put(x, y, ink);
                }
            }
        }
    }
};

/// THE LOOK: skin, hair and its cut, the beard, the shirt under it all.
struct Face {
    C skin;
    C hair;
    int cut;    // 0 cropped, 1 shaved, 2 long, 3 curls, 4 hooded, 5 capped
    int beard;  // 0 none, 1 stubble, 2 full, 3 moustache
    C shirt;
    C cap;      // for cut 4/5
};

[[nodiscard]] Face faceOf(std::uint8_t look) noexcept {
    switch (look) {
        case 0: return {{214, 168, 132}, {150, 112, 64}, 0, 0, {150, 120, 88}, {}};                // serf
        case 1: return {{226, 184, 150}, {58, 40, 30}, 0, 3, {182, 170, 140}, {}};                 // shopkeeper
        case 2: return {{196, 146, 104}, {92, 62, 40}, 5, 2, {64, 80, 112}, {54, 62, 86}};          // sailor
        case 3: return {{204, 156, 118}, {150, 146, 140}, 5, 2, {110, 116, 104}, {120, 92, 64}};    // fisher
        case 4: return {{176, 124, 88}, {82, 54, 34}, 3, 1, {136, 96, 60}, {}};                     // carter
        case 5: return {{222, 176, 140}, {70, 50, 36}, 0, 1, {58, 78, 140}, {}};                    // watch
        case 6: return {{188, 140, 108}, {96, 82, 66}, 2, 2, {104, 96, 82}, {}};                    // wastrel
        case 8: return {{150, 104, 76}, {30, 24, 22}, 4, 1, {52, 50, 54}, {44, 42, 48}};            // thief
        case 9: return {{230, 190, 158}, {200, 196, 186}, 1, 0, {232, 228, 214}, {}};               // priest
        case 10: return {{218, 172, 136}, {214, 120, 48}, 0, 0, {226, 220, 204}, {}};              // disciple
        case 11: return {{170, 118, 82}, {120, 78, 44}, 3, 2, {98, 104, 70}, {}};                  // keeper
        default: return {{214, 168, 132}, {120, 90, 60}, 0, 0, {140, 120, 96}, {}};
    }
}

/// THE HOMELAND: what's thrown over the shoulders.
void homelandLayer(Canvas& c, std::uint8_t land) {
    switch (land) {
        case 1: {  // Trojian: the shield-wall's red cloak, pinned bronze
            const C red{150, 34, 30};
            c.blob(9.0F, 41.0F, 7.0F, 7.0F, red);
            c.rect(3, 38, 13, 47, red);
            c.blob(11.0F, 36.5F, 1.6F, 1.6F, C{206, 160, 72}, 0.4F);
            break;
        }
        case 2: {  // Mercian: the hill hood, down on the shoulders, a bow strap across
            const C green{70, 92, 56};
            c.blob(20.0F, 35.5F, 11.0F, 3.4F, green);
            c.line(8, 46, 30, 35, C{96, 64, 36});
            c.line(9, 46, 31, 35, C{96, 64, 36});
            break;
        }
        case 3: {  // Reman: a sellsword's faded blue scarf, wound high
            const C blue{84, 104, 130};
            c.blob(20.0F, 34.5F, 7.5F, 2.6F, blue);
            c.rect(22, 35, 25, 42, shade(blue, 0.9F));
            break;
        }
        case 4: {  // Frandian: the coast's sheepskin collar
            const C fleece{214, 202, 176};
            for (int i = 0; i < 9; ++i) {
                c.blob(9.0F + 2.75F * static_cast<float>(i), 35.5F + (i % 2 == 0 ? 0.0F : 0.8F), 2.2F, 2.0F,
                       shade(fleece, 0.92F + 0.08F * static_cast<float>(i % 3)), 0.3F);
            }
            break;
        }
        default:
            break;
    }
}

/// THE CALLING: its working cloth over the shirt, and the tool on the
/// shoulder or the chest.
void callingLayer(Canvas& c, std::uint8_t calling) {
    const auto body = [&c](C cloth) {
        c.blob(20.0F, 42.0F, 15.0F, 8.0F, cloth);
        c.rect(5, 42, 34, 47, cloth);
    };
    switch (calling) {
        case 1:  // dockhand: canvas smock, a cargo hook over the shoulder
            body(C{170, 150, 110});
            c.line(31, 26, 31, 38, C{70, 64, 60});
            c.line(30, 26, 33, 24, C{120, 120, 124});
            c.line(33, 24, 34, 27, C{120, 120, 124});
            break;
        case 2:  // deckhand: a striped jersey, a coil of line on the shoulder
            body(C{230, 226, 214});
            for (int y = 37; y < 48; y += 3) {
                c.rect(5, y, 34, y, C{46, 60, 104}, 0.1F);
            }
            c.blob(31.0F, 37.0F, 4.0F, 3.0F, C{172, 146, 96});
            c.blob(31.0F, 37.0F, 2.0F, 1.4F, C{120, 96, 60});
            break;
        case 3:  // watch runner: the Watch's blue tabard, a whistle on a cord
            body(C{58, 78, 140});
            c.line(16, 36, 20, 42, C{200, 190, 160});
            c.line(24, 36, 20, 42, C{200, 190, 160});
            c.rect(19, 42, 21, 43, C{190, 190, 196});
            break;
        case 4:  // netter: oiled brown, a fold of net over the shoulder
            body(C{108, 84, 56});
            for (int y = 36; y < 46; ++y) {
                for (int x = 26; x < 35; ++x) {
                    if ((x + y) % 3 == 0 || (x - y + 30) % 3 == 0) {
                        c.put(x, y, C{196, 180, 140});
                    }
                }
            }
            break;
        case 5:  // mudlark: river-muck rags, a probe over the shoulder
            body(C{112, 100, 80});
            c.blob(14.0F, 44.0F, 4.0F, 2.0F, C{74, 64, 50});
            c.blob(27.0F, 41.0F, 3.0F, 2.0F, C{80, 70, 54});
            c.line(32, 22, 34, 40, C{126, 96, 62});
            break;
        case 6:  // roof-tenant: a patched coat, a stub of candle on the chest
            body(C{90, 80, 92});
            c.rect(10, 41, 14, 45, C{124, 92, 70});
            c.rect(26, 43, 30, 46, C{70, 96, 92});
            c.rect(19, 39, 20, 43, C{232, 222, 190});
            c.put(19, 38, C{255, 196, 90});
            break;
        case 7:  // almsbearer: off-white, the alms bowl held up
            body(C{218, 210, 188});
            c.blob(20.0F, 45.0F, 5.0F, 2.2F, C{132, 96, 64}, 0.4F);
            break;
        case 8:  // stallkeep: the green apron, its pocket, a purse on the strings
            body(C{150, 120, 88});
            c.rect(12, 39, 28, 47, C{72, 104, 66});
            c.rect(16, 43, 24, 45, shade(C{72, 104, 66}, 0.8F));
            c.blob(29.0F, 44.0F, 2.0F, 2.4F, C{120, 88, 50});
            break;
        case 9:  // copy-clerk: a black coat, the quill behind the ear, ink on the cuff
            body(C{44, 44, 52});
            c.rect(18, 37, 22, 47, C{214, 210, 200});
            c.line(29, 12, 33, 6, C{236, 232, 220});
            c.line(30, 12, 34, 7, C{200, 196, 186});
            break;
        default:
            break;
    }
}

/// THE OMEN: a mark on the face, and its token on a cord.
void omenLayer(Canvas& c, std::uint8_t omen) {
    switch (omen) {
        case 1:  // the Eclipse: a dark crescent under the eye, a black disc on the cord
            c.put(15, 20, C{52, 40, 52});
            c.put(16, 21, C{52, 40, 52});
            c.put(17, 21, C{52, 40, 52});
            c.put(15, 19, C{72, 58, 70});
            c.line(15, 35, 20, 40, C{60, 50, 40});
            c.line(25, 35, 20, 40, C{60, 50, 40});
            c.blob(20.0F, 41.5F, 2.0F, 2.0F, C{24, 22, 28}, 0.0F);
            c.put(19, 41, C{200, 176, 96});
            break;
        case 2:  // the Offering Night: soot from the sun god's fire on the cheek, an ember charm
            c.line(13, 21, 15, 23, C{70, 40, 30});
            c.line(14, 21, 16, 23, C{90, 52, 36});
            c.line(15, 35, 20, 40, C{120, 80, 40});
            c.line(25, 35, 20, 40, C{120, 80, 40});
            c.blob(20.0F, 41.5F, 1.6F, 2.0F, C{226, 110, 40}, 0.5F);
            c.put(20, 40, C{255, 210, 120});
            break;
        case 3:  // the Almighty: the druid's six-dot ring on the brow, six beads on the cord
            for (int i = 0; i < 6; ++i) {
                const float a = static_cast<float>(i) * 1.0471976F;
                c.put(20 + static_cast<int>(std::lround(2.0F * std::cos(a))),
                      12 + static_cast<int>(std::lround(1.4F * std::sin(a))), C{58, 100, 64});
            }
            for (int i = 0; i < 6; ++i) {
                c.put(15 + 2 * i, 38 + (i == 0 || i == 5 ? 0 : 1) + (i == 2 || i == 3 ? 1 : 0), C{120, 150, 96});
            }
            break;
        default:
            break;
    }
}

}  // namespace

std::uint8_t portraitHomelandOf(std::string_view id) noexcept {
    if (id == "trojian") return 1;
    if (id == "mercian") return 2;
    if (id == "reman") return 3;
    if (id == "frandian") return 4;
    return 0;
}

std::uint8_t portraitCallingOf(std::string_view id) noexcept {
    constexpr std::string_view kIds[] = {"dockhand", "deckhand", "watch_runner", "netter", "mudlark",
                                         "roof_tenant", "almsbearer", "stallkeep", "copy_clerk"};
    for (std::size_t i = 0; i < std::size(kIds); ++i) {
        if (id == kIds[i]) {
            return static_cast<std::uint8_t>(i + 1);
        }
    }
    return 0;
}

void buildCreationPortrait(const CreationPortrait& who, PortraitPixels& out) noexcept {
    out.fill(0U);
    Canvas c{out};
    const Face f = faceOf(who.look);
    // Long hair falls behind the shoulders, so it goes down first.
    if (f.cut == 2) {
        c.blob(20.0F, 22.0F, 9.5F, 12.0F, shade(f.hair, 0.85F));
    }
    // Shoulders and the shirt; the neck.
    c.blob(20.0F, 42.0F, 15.0F, 8.0F, f.shirt);
    c.rect(5, 42, 34, 47, f.shirt);
    c.rect(17, 28, 23, 35, shade(f.skin, 0.86F), 0.25F);
    callingLayer(c, who.calling);
    homelandLayer(c, who.homeland);
    // The head.
    c.blob(20.0F, 19.0F, 7.0F, 9.0F, f.skin, 0.3F);
    c.blob(12.6F, 20.0F, 1.3F, 2.0F, shade(f.skin, 0.9F));  // ears
    c.blob(27.4F, 20.0F, 1.3F, 2.0F, shade(f.skin, 0.8F));
    // The face: brows, eyes, the nose's shadow, the mouth.
    const C brow = shade(f.hair, 0.8F);
    c.rect(16, 16, 18, 16, brow, 0.0F);
    c.rect(22, 16, 24, 16, brow, 0.0F);
    c.put(17, 18, C{250, 246, 236});
    c.put(18, 18, C{40, 32, 30});
    c.put(23, 18, C{40, 32, 30});
    c.put(22, 18, C{250, 246, 236});
    c.put(21, 21, shade(f.skin, 0.74F));
    c.put(20, 22, shade(f.skin, 0.8F));
    c.rect(18, 25, 22, 25, mix(f.skin, C{120, 50, 50}, 0.45F), 0.0F);
    // The beard.
    if (f.beard == 1) {
        for (int y = 23; y <= 28; ++y) {
            for (int x = 14; x <= 26; ++x) {
                if (c.set(x, y) && (x + y) % 2 == 0 && y >= 24 - (x < 16 || x > 24 ? 2 : 0)) {
                    c.put(x, y, mix(f.skin, f.hair, 0.45F));
                }
            }
        }
    } else if (f.beard == 2) {
        c.blob(20.0F, 26.0F, 6.5F, 3.6F, f.hair);
        c.rect(18, 25, 22, 25, shade(f.hair, 0.6F), 0.0F);
    } else if (f.beard == 3) {
        c.rect(17, 24, 23, 24, f.hair, 0.0F);
        c.put(16, 25, f.hair);
        c.put(24, 25, f.hair);
    }
    // The hair, or what's on it.
    switch (f.cut) {
        case 0:  // cropped
            c.blob(20.0F, 12.5F, 7.4F, 4.0F, f.hair);
            c.rect(13, 12, 14, 17, f.hair);
            c.rect(26, 12, 27, 17, shade(f.hair, 0.85F));
            break;
        case 1:  // shaved: a shine and a shadow
            c.blob(20.0F, 12.5F, 6.6F, 3.0F, mix(f.skin, f.hair, 0.25F), 0.4F);
            break;
        case 2:  // long
            c.blob(20.0F, 12.0F, 8.0F, 4.6F, f.hair);
            c.rect(12, 12, 14, 30, f.hair);
            c.rect(26, 12, 28, 30, shade(f.hair, 0.85F));
            break;
        case 3:  // curls
            for (int i = 0; i < 7; ++i) {
                const float a = 3.4F + static_cast<float>(i) * 0.43F;
                c.blob(20.0F + 7.0F * std::cos(a), 15.0F + 6.0F * std::sin(a), 2.6F, 2.4F, f.hair, 0.4F);
            }
            break;
        case 4:  // hooded: the hood over the hair, the face in its shadow
            c.blob(20.0F, 13.0F, 9.0F, 6.0F, f.cap);
            c.rect(11, 13, 13, 30, f.cap);
            c.rect(27, 13, 29, 30, shade(f.cap, 0.8F));
            break;
        case 5:  // a cap
            c.blob(20.0F, 11.5F, 7.8F, 3.6F, f.cap);
            c.rect(12, 12, 28, 13, shade(f.cap, 0.8F), 0.1F);
            c.rect(13, 14, 14, 16, f.hair);
            c.rect(26, 14, 27, 16, shade(f.hair, 0.85F));
            break;
        default:
            break;
    }
    omenLayer(c, who.omen);
    c.outline(C{14, 12, 12});
}

void drawCreationPortrait(Framebuffer& target, int x, int y, int w, int h, const CreationPortrait& who,
                          float alpha) {
    PortraitPixels px{};
    buildCreationPortrait(who, px);
    const int scale = std::min(w / kPortraitW, h / kPortraitH);
    if (scale < 2) {
        return;
    }
    const int x0 = x + (w - kPortraitW * scale) / 2;
    const int y0 = y + (h - kPortraitH * scale);
    for (int v = 0; v < kPortraitH; ++v) {
        int u = 0;
        while (u < kPortraitW) {
            const std::uint32_t texel = px[static_cast<std::size_t>(v * kPortraitW + u)];
            int run = 1;
            while (u + run < kPortraitW && px[static_cast<std::size_t>(v * kPortraitW + u + run)] == texel) {
                ++run;
            }
            if ((texel >> 24U) != 0U) {
                const Rgb colour{static_cast<float>((texel >> 16U) & 0xFFU) / 255.0F,
                                 static_cast<float>((texel >> 8U) & 0xFFU) / 255.0F,
                                 static_cast<float>(texel & 0xFFU) / 255.0F};
                target.fillRect(x0 + u * scale, y0 + v * scale, run * scale, scale, colour, alpha);
            }
            u += run;
        }
    }
}

}  // namespace granadad::render
