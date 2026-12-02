#include "granadad/render3d/figure.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "granadad/sim/human_scale.hpp"

namespace granadad::render3d {

namespace {

using shapes::Builder;
using shapes::Mat3;
using shapes::Ring;

constexpr float kPi = 3.14159265358979323846F;
constexpr float kTwoPi = 2.0F * kPi;

[[nodiscard]] constexpr Rgba8 rgb(int r, int g, int b) noexcept {
    return Rgba8{static_cast<std::uint8_t>(r), static_cast<std::uint8_t>(g), static_cast<std::uint8_t>(b), 255};
}

// ---------------------------------------------------------------------------
// THE TABLES. Muddy and saturated, a 2006 palette; none of it is art, it is
// what the parameter set indexes.
// ---------------------------------------------------------------------------

constexpr Rgba8 kSkin[8] = {rgb(246, 218, 194), rgb(236, 196, 164), rgb(222, 172, 134), rgb(204, 150, 110),
                            rgb(178, 124, 88),  rgb(150, 98, 68),   rgb(116, 76, 54),   rgb(84, 54, 40)};
constexpr Rgba8 kHair[8] = {rgb(24, 20, 20),   rgb(52, 36, 26),   rgb(86, 58, 36),  rgb(112, 52, 30),
                            rgb(190, 160, 92), rgb(150, 70, 32),  rgb(132, 130, 128), rgb(216, 214, 208)};
constexpr Rgba8 kTrousers[4] = {rgb(62, 50, 42), rgb(76, 76, 72), rgb(38, 36, 36), rgb(106, 90, 64)};

/// The coat tables, eight a kind. Civilians share the earth palette; the
/// Watch is blue, the clergy white and cream, the sailors navy and sea grey,
/// the thieves and the poor drab.
constexpr Rgba8 kCivilian[8] = {rgb(112, 82, 54), rgb(130, 64, 46), rgb(90, 94, 58), rgb(72, 86, 106),
                                rgb(152, 120, 58), rgb(98, 98, 94), rgb(64, 90, 72), rgb(100, 60, 78)};
constexpr Rgba8 kWatchBlue[8] = {rgb(40, 60, 130), rgb(36, 54, 118), rgb(48, 68, 140), rgb(34, 50, 104),
                                 rgb(44, 64, 124), rgb(38, 58, 136), rgb(50, 70, 128), rgb(32, 48, 112)};
constexpr Rgba8 kClergy[8] = {rgb(228, 224, 212), rgb(220, 216, 204), rgb(232, 228, 218), rgb(214, 208, 196),
                              rgb(226, 220, 208), rgb(222, 218, 206), rgb(230, 226, 214), rgb(218, 212, 200)};
constexpr Rgba8 kSailor[8] = {rgb(52, 72, 110), rgb(44, 62, 98),  rgb(64, 84, 118), rgb(80, 96, 112),
                              rgb(58, 66, 84),  rgb(48, 76, 96),  rgb(70, 78, 98),  rgb(40, 58, 86)};
constexpr Rgba8 kThief[8] = {rgb(72, 72, 78), rgb(56, 58, 64), rgb(64, 60, 54), rgb(44, 50, 46),
                             rgb(78, 70, 64), rgb(50, 48, 56), rgb(66, 74, 70), rgb(58, 54, 50)};
constexpr Rgba8 kPoor[8] = {rgb(80, 76, 66), rgb(94, 84, 68), rgb(70, 72, 66), rgb(104, 90, 70),
                            rgb(86, 70, 60), rgb(74, 80, 72), rgb(96, 92, 80), rgb(68, 62, 56)};

[[nodiscard]] Rgba8 coatOf(sim::WardType type, int variant) noexcept {
    const std::size_t i = static_cast<std::size_t>(variant & 7);
    switch (type) {
        case sim::WardType::MilitiaWatch: return kWatchBlue[i];
        case sim::WardType::PriestOfTheFlame:
        case sim::WardType::DiscipleOfTheFlame: return kClergy[i];
        case sim::WardType::Sailor: return kSailor[i];
        case sim::WardType::Thief: return kThief[i];
        case sim::WardType::Wastrel:
        case sim::WardType::Urchin: return kPoor[i];
        default: return kCivilian[i];
    }
}

constexpr Rgba8 kLeather = rgb(58, 40, 28);
constexpr Rgba8 kBootLeather = rgb(46, 34, 26);
constexpr Rgba8 kWood = rgb(112, 80, 48);
constexpr Rgba8 kIron = rgb(150, 156, 168);
constexpr Rgba8 kLinen = rgb(214, 206, 188);
constexpr Rgba8 kShirt = rgb(204, 196, 174);
constexpr Rgba8 kApron = rgb(196, 184, 156);
constexpr Rgba8 kEyeWhite = rgb(226, 222, 212);
constexpr Rgba8 kEyeDark = rgb(30, 24, 22);

// ---------------------------------------------------------------------------
// BODY DIMENSIONS, from the build and the sex. Tiles; the person is 1.875
// tall at scale 1 (actor_instances.hpp, kPersonHeightTiles).
// ---------------------------------------------------------------------------

struct Dims {
    float chestRx, chestRz, waistRx, waistRz, hipRx, hipRz;
    float shoulderX, hipX;
    float armR, thighR, shinR;
};

[[nodiscard]] Dims dimsOf(const ActorLook& look) noexcept {
    constexpr float kBuild[4] = {0.88F, 1.0F, 1.12F, 1.26F};
    const float bf = kBuild[look.build & 3U];
    const bool f = look.sex != 0;
    Dims d{};
    d.chestRx = 0.178F * bf * (f ? 0.92F : 1.0F);
    d.chestRz = 0.100F + 0.012F * static_cast<float>(look.build & 3U);
    d.waistRx = 0.145F * bf * (f ? 0.86F : 1.0F);
    d.waistRz = 0.095F + 0.016F * static_cast<float>(look.build & 3U);
    d.hipRx = 0.158F * bf * (f ? 1.12F : 1.0F);
    d.hipRz = 0.105F + 0.010F * static_cast<float>(look.build & 3U);
    d.shoulderX = d.chestRx + 0.045F;
    d.hipX = d.hipRx * 0.52F;
    d.armR = 0.046F + 0.004F * static_cast<float>(look.build & 3U);
    d.thighR = 0.074F + 0.009F * static_cast<float>(look.build & 3U);
    d.shinR = 0.052F + 0.005F * static_cast<float>(look.build & 3U);
    return d;
}

// Heights of the joints, tiles, feet on 0.
constexpr float kHipY = 0.9375F;
constexpr float kWaistY = 1.02F;
constexpr float kNeckY = 1.60F;
constexpr float kShoulderY = 1.565F;
constexpr float kElbowY = 1.255F;
constexpr float kWristY = 0.985F;
constexpr float kKneeY = 0.515F;
constexpr float kAnkleY = 0.085F;

}  // namespace

FigureBone figureParentOf(FigureBone bone) noexcept {
    switch (bone) {
        case FigureBone::Pelvis: return FigureBone::Pelvis;
        case FigureBone::Torso: return FigureBone::Pelvis;
        case FigureBone::Head: return FigureBone::Torso;
        case FigureBone::UpperArmL: return FigureBone::Torso;
        case FigureBone::ForearmL: return FigureBone::UpperArmL;
        case FigureBone::HandL: return FigureBone::ForearmL;
        case FigureBone::UpperArmR: return FigureBone::Torso;
        case FigureBone::ForearmR: return FigureBone::UpperArmR;
        case FigureBone::HandR: return FigureBone::ForearmR;
        case FigureBone::ThighL: return FigureBone::Pelvis;
        case FigureBone::ShinL: return FigureBone::ThighL;
        case FigureBone::FootL: return FigureBone::ShinL;
        case FigureBone::ThighR: return FigureBone::Pelvis;
        case FigureBone::ShinR: return FigureBone::ThighR;
        case FigureBone::FootR: return FigureBone::ShinR;
    }
    return FigureBone::Pelvis;
}

// ---------------------------------------------------------------------------
// WHO. A pure function of kind, id and the sex the name said.
// ---------------------------------------------------------------------------

namespace {

constexpr std::uint32_t kSaltBuild = 0x42554C44U;   // "BULD"
constexpr std::uint32_t kSaltSkin = 0x534B494EU;    // "SKIN"
constexpr std::uint32_t kSaltHair = 0x48414952U;    // "HAIR"
constexpr std::uint32_t kSaltCoat = 0x434F4154U;    // "COAT"
constexpr std::uint32_t kSaltHat = 0x48415421U;     // "HAT!"
constexpr std::uint32_t kSaltStyle = 0x5354594CU;   // "STYL"
constexpr std::uint32_t kSaltHeight = 0x48454954U;  // "HEIT"

}  // namespace

ActorLook actorLookFor(sim::WardType type, std::int32_t actorId, bool female) noexcept {
    ActorLook look;
    look.type = static_cast<std::uint8_t>(type);
    look.sex = female ? 1U : 0U;

    // BUILD: slight, average, broad, heavy by an eight-way draw; the quay's
    // working men run broad, a child and the ward's poor run slight.
    {
        constexpr std::uint8_t kBuilds[8] = {0, 0, 1, 1, 1, 2, 2, 3};
        std::uint32_t v = figureDraw(actorId, kSaltBuild) & 7U;
        std::uint8_t b = kBuilds[v];
        switch (type) {
            case sim::WardType::Urchin: b = 0; break;
            case sim::WardType::Wastrel: b = static_cast<std::uint8_t>(std::min<int>(b, 1)); break;
            case sim::WardType::Sailor:
            case sim::WardType::Carter:
            case sim::WardType::MilitiaWatch: b = static_cast<std::uint8_t>(std::max<int>(b, female ? 1 : 2)); break;
            default: break;
        }
        look.build = b;
    }
    // SKIN and HAIR: a sixteen-way draw into a weighted list, so the middle
    // of each table is the common case.
    {
        constexpr std::uint8_t kSkins[16] = {1, 2, 2, 2, 3, 3, 3, 4, 4, 5, 5, 0, 6, 2, 3, 7};
        look.skin = kSkins[figureDraw(actorId, kSaltSkin) & 15U];
        constexpr std::uint8_t kHairs[16] = {1, 1, 2, 2, 2, 2, 0, 0, 3, 4, 5, 6, 6, 2, 1, 7};
        look.hairColour = kHairs[(figureDraw(actorId, kSaltHair) >> 4U) & 15U];
    }
    const std::uint32_t style = figureDraw(actorId, kSaltStyle);
    // HAIR STYLE: a woman wears it long, up or cropped; a man cropped, short
    // or shaved, now and then long.
    if (female) {
        constexpr std::uint8_t kStyles[8] = {2, 2, 3, 3, 3, 1, 2, 3};
        look.hairStyle = kStyles[style & 7U];
    } else {
        constexpr std::uint8_t kStyles[8] = {1, 1, 2, 2, 2, 0, 1, 3};
        look.hairStyle = kStyles[style & 7U];
    }
    look.coatColour = static_cast<std::uint8_t>(figureDraw(actorId, kSaltCoat) & 7U);
    look.legColour = static_cast<std::uint8_t>((figureDraw(actorId, kSaltCoat) >> 8U) & 3U);

    const std::uint32_t hat = figureDraw(actorId, kSaltHat) & 7U;
    const std::uint32_t cut = (style >> 8U) & 7U;
    const auto gear = [&look](HeadGear g) { look.headGear = static_cast<std::uint8_t>(g); };
    const auto coat = [&look](CoatStyle c) { look.coatStyle = static_cast<std::uint8_t>(c); };
    // GARMENTS AND HEADGEAR BY KIND: what the ward's people wear to the work
    // they do. The same kind never looks the same twice (the tables above),
    // but a Watchman is always a Watchman at a glance.
    switch (type) {
        case sim::WardType::MilitiaWatch:
            gear(HeadGear::Helmet);
            coat(CoatStyle::Coat);
            look.legColour = 2;
            break;
        case sim::WardType::PriestOfTheFlame:
            gear(HeadGear::None);
            coat(CoatStyle::Robe);
            look.hairStyle = female ? 2U : 0U;
            look.hairColour = 6;
            look.apron = 0;
            break;
        case sim::WardType::DiscipleOfTheFlame:
            gear(hat < 5U ? HeadGear::Hood : HeadGear::Coif);
            coat(CoatStyle::Robe);
            break;
        case sim::WardType::Sailor:
            gear(hat < 5U ? HeadGear::KnitCap : HeadGear::None);
            coat(cut < 5U ? CoatStyle::Shirt : CoatStyle::Tunic);
            break;
        case sim::WardType::Fisher:
            gear(hat < 4U ? HeadGear::BrimHat : HeadGear::None);
            coat(female ? (cut < 4U ? CoatStyle::Robe : CoatStyle::Tunic) : CoatStyle::Tunic);
            look.apron = (cut & 1U) != 0U ? 1U : 0U;
            break;
        case sim::WardType::Carter:
            gear(hat < 4U ? HeadGear::FlatCap : HeadGear::None);
            coat(cut < 3U ? CoatStyle::Coat : CoatStyle::Shirt);
            break;
        case sim::WardType::Shopkeeper:
            gear(female ? (hat < 3U ? HeadGear::Coif : HeadGear::None)
                        : (hat < 3U ? HeadGear::FlatCap : HeadGear::None));
            coat(female ? CoatStyle::Robe : (cut < 4U ? CoatStyle::Coat : CoatStyle::Tunic));
            look.apron = 1;
            break;
        case sim::WardType::Thief:
            gear(hat < 4U ? HeadGear::Hood : HeadGear::None);
            coat(CoatStyle::Coat);
            look.legColour = 2;
            break;
        case sim::WardType::Urchin:
            gear(hat < 3U ? HeadGear::FlatCap : HeadGear::None);
            coat(female ? CoatStyle::Robe : CoatStyle::Tunic);
            if (look.hairStyle == 0U) {
                look.hairStyle = 1;
            }
            break;
        case sim::WardType::Wastrel:
            gear(hat < 2U ? HeadGear::KnitCap : (hat < 3U ? HeadGear::Headscarf : HeadGear::None));
            coat(female ? (cut < 4U ? CoatStyle::Robe : CoatStyle::Tunic) : CoatStyle::Tunic);
            break;
        case sim::WardType::AnimalKeeper:
            gear(hat < 5U ? HeadGear::BrimHat : HeadGear::None);
            coat(CoatStyle::Coat);
            break;
        case sim::WardType::Serf:
        default:
            if (female) {
                gear(hat < 3U ? HeadGear::Headscarf : (hat < 5U ? HeadGear::Coif : HeadGear::None));
                coat(cut < 6U ? CoatStyle::Robe : CoatStyle::Tunic);
                look.apron = (cut & 1U) != 0U ? 1U : 0U;
            } else {
                gear(hat < 3U ? HeadGear::FlatCap : HeadGear::None);
                coat(cut < 3U ? CoatStyle::Shirt : CoatStyle::Tunic);
            }
            break;
    }
    // A woman's cropped cut under a scarf, or none of her hair showing, is
    // the scarf's: nothing to correct, the builder skips hair under cloth.
    return look;
}

float actorHeightJitter(std::int32_t actorId) noexcept {
    return 0.95F + 0.01F * static_cast<float>(figureDraw(actorId, kSaltHeight) % 11U);
}

// ---------------------------------------------------------------------------
// THE REST SKELETON
// ---------------------------------------------------------------------------

std::array<Vec3, kFigureBoneCount + 1> figureRestJoints(const ActorLook& look) noexcept {
    const Dims d = dimsOf(look);
    std::array<Vec3, kFigureBoneCount + 1> j{};
    j[static_cast<std::size_t>(FigureBone::Pelvis)] = Vec3{0.0F, kHipY, 0.0F};
    j[static_cast<std::size_t>(FigureBone::Torso)] = Vec3{0.0F, kWaistY, 0.0F};
    j[static_cast<std::size_t>(FigureBone::Head)] = Vec3{0.0F, kNeckY, 0.0F};
    j[static_cast<std::size_t>(FigureBone::UpperArmL)] = Vec3{-d.shoulderX, kShoulderY, 0.0F};
    j[static_cast<std::size_t>(FigureBone::ForearmL)] = Vec3{-d.shoulderX, kElbowY, 0.0F};
    j[static_cast<std::size_t>(FigureBone::HandL)] = Vec3{-d.shoulderX, kWristY, 0.0F};
    j[static_cast<std::size_t>(FigureBone::UpperArmR)] = Vec3{d.shoulderX, kShoulderY, 0.0F};
    j[static_cast<std::size_t>(FigureBone::ForearmR)] = Vec3{d.shoulderX, kElbowY, 0.0F};
    j[static_cast<std::size_t>(FigureBone::HandR)] = Vec3{d.shoulderX, kWristY, 0.0F};
    j[static_cast<std::size_t>(FigureBone::ThighL)] = Vec3{-d.hipX, kHipY, 0.0F};
    j[static_cast<std::size_t>(FigureBone::ShinL)] = Vec3{-d.hipX, kKneeY, 0.0F};
    j[static_cast<std::size_t>(FigureBone::FootL)] = Vec3{-d.hipX, kAnkleY, 0.0F};
    j[static_cast<std::size_t>(FigureBone::ThighR)] = Vec3{d.hipX, kHipY, 0.0F};
    j[static_cast<std::size_t>(FigureBone::ShinR)] = Vec3{d.hipX, kKneeY, 0.0F};
    j[static_cast<std::size_t>(FigureBone::FootR)] = Vec3{d.hipX, kAnkleY, 0.0F};
    // The stride: a robe or a dress takes short steps, a coat shorter than
    // trousers.
    float stride = 1.0F;
    if (look.coatStyle == static_cast<std::uint8_t>(CoatStyle::Robe)) {
        stride = 0.55F;
    } else if (look.coatStyle == static_cast<std::uint8_t>(CoatStyle::Coat)) {
        stride = 0.85F;
    }
    j[kFigureBoneCount] = Vec3{stride, 0.0F, 0.0F};
    return j;
}

// ---------------------------------------------------------------------------
// THE MESH
// ---------------------------------------------------------------------------

namespace {

/// Rings are written bottom to top. `domed` rounds both ends with a smaller
/// ring past the joint, so a limb that bends shows no gap.
[[nodiscard]] std::vector<Ring> domed(std::vector<Ring> rings) {
    if (rings.size() < 2) {
        return rings;
    }
    const Ring low = rings.front();
    const Ring high = rings.back();
    Ring below = low;
    below.y = low.y - 0.55F * std::min(low.rx, low.rz);
    below.rx = low.rx * 0.6F;
    below.rz = low.rz * 0.6F;
    Ring above = high;
    above.y = high.y + 0.55F * std::min(high.rx, high.rz);
    above.rx = high.rx * 0.6F;
    above.rz = high.rz * 0.6F;
    rings.insert(rings.begin(), below);
    rings.push_back(above);
    return rings;
}

/// A limb's rings: domed at both ends for the near figure (no gap at a bent
/// joint), plain for the far one, which is never bent.
[[nodiscard]] std::vector<Ring> limbRings(bool far, std::vector<Ring> rings) {
    return far ? rings : domed(std::move(rings));
}

/// The far figure's rings: every other interior ring dropped where it shares
/// its colour with both neighbours (a shape ring between two bands of the same
/// cloth), so the colour bands and the ends stay and the taper is coarser.
[[nodiscard]] std::vector<Ring> thinned(const std::vector<Ring>& rings) {
    const auto same = [](const Rgba8& a, const Rgba8& b) {
        return a.r == b.r && a.g == b.g && a.b == b.b;
    };
    std::vector<Ring> out;
    bool droppedLast = false;
    for (std::size_t i = 0; i < rings.size(); ++i) {
        const bool interior = i > 0 && i + 1 < rings.size();
        if (interior && !droppedLast && same(rings[i].colour, rings[i - 1].colour) &&
            same(rings[i].colour, rings[i + 1].colour)) {
            droppedLast = true;
            continue;
        }
        droppedLast = false;
        out.push_back(rings[i]);
    }
    return out;
}

/// loft(), at the figure's detail: the far one is thinned.
void loftLod(bool far, Builder& b, const std::vector<Ring>& rings, int sides, bool capBottom = true,
             bool capTop = true) {
    shapes::loft(b, far ? thinned(rings) : rings, sides, capBottom, capTop);
}

[[nodiscard]] Ring ring(float y, float rx, float rz, const Rgba8& c, float cx = 0.0F, float cz = 0.0F) noexcept {
    Ring r;
    r.y = y;
    r.rx = rx;
    r.rz = rz;
    r.cx = cx;
    r.cz = cz;
    r.colour = c;
    return r;
}

struct Parts {
    MeshData& mesh;
    Builder at(FigureBone bone) const {
        Builder b;
        b.mesh = &mesh;
        b.bone = static_cast<std::uint8_t>(bone);
        b.rigged = true;
        return b;
    }
};

// ---------------------------------------------------------------------------
// HAND-WRITTEN SOLIDS for what loft and block cannot make: a twenty-sided
// round (a shield), flat faces with their own vertices (so a broad flat face
// is lit flat, not smoothed into its neighbours), a hexahedron from eight
// corners (an axe's bearded blade). Literal sines, as in shapes.cpp.
// ---------------------------------------------------------------------------

struct UnitRound {
    float s;
    float c;
};
/// Twenty sides: the first-person shield's own count (viewmodel.cpp).
constexpr std::size_t kRoundSides = 20;
constexpr UnitRound kUnitRound[kRoundSides] = {
    {0.0F, 1.0F}, {0.30901699F, 0.95105652F}, {0.58778525F, 0.80901699F}, {0.80901699F, 0.58778525F},
    {0.95105652F, 0.30901699F}, {1.0F, 0.0F}, {0.95105652F, -0.30901699F}, {0.80901699F, -0.58778525F},
    {0.58778525F, -0.80901699F}, {0.30901699F, -0.95105652F}, {0.0F, -1.0F}, {-0.30901699F, -0.95105652F},
    {-0.58778525F, -0.80901699F}, {-0.80901699F, -0.58778525F}, {-0.95105652F, -0.30901699F}, {-1.0F, 0.0F},
    {-0.95105652F, 0.30901699F}, {-0.80901699F, 0.58778525F}, {-0.58778525F, 0.80901699F},
    {-0.30901699F, 0.95105652F}};

void pushV(Builder& b, const Vec3& local, const Rgba8& c) {
    MeshData& mesh = *b.mesh;
    const Vec3 p = b.xf.point(local);
    mesh.positions.push_back(p.x);
    mesh.positions.push_back(p.y);
    mesh.positions.push_back(p.z);
    mesh.texcoords.push_back(0.0F);
    mesh.texcoords.push_back(0.0F);
    mesh.colours.push_back(c.r);
    mesh.colours.push_back(c.g);
    mesh.colours.push_back(c.b);
    mesh.colours.push_back(c.a);
    if (b.rigged) {
        mesh.bones.push_back(b.bone);
    }
}

void pushTri(MeshData& mesh, std::size_t a, std::size_t b, std::size_t c) {
    mesh.indices.push_back(static_cast<std::uint16_t>(a));
    mesh.indices.push_back(static_cast<std::uint16_t>(b));
    mesh.indices.push_back(static_cast<std::uint16_t>(c));
}

/// A twenty-sided band through `rings` (bottom to top along local Y),
/// smooth round its circumference, no caps: a rim's wall, a boss's dome.
void bandRound(Builder& b, const std::vector<Ring>& rings) {
    if (rings.size() < 2) {
        return;
    }
    MeshData& mesh = *b.mesh;
    const std::size_t first = mesh.vertexCount();
    for (const Ring& r : rings) {
        for (const UnitRound& u : kUnitRound) {
            pushV(b, Vec3{r.cx + r.rx * u.s, r.y, r.cz - r.rz * u.c}, r.colour);
        }
    }
    for (std::size_t i = 0; i + 1 < rings.size(); ++i) {
        for (std::size_t j = 0; j < kRoundSides; ++j) {
            const std::size_t jn = (j + 1U) % kRoundSides;
            const std::size_t a = first + i * kRoundSides + j;
            const std::size_t bb = first + i * kRoundSides + jn;
            const std::size_t c = first + (i + 1U) * kRoundSides + jn;
            const std::size_t d = first + (i + 1U) * kRoundSides + j;
            pushTri(mesh, a, d, c);
            pushTri(mesh, a, c, bb);
        }
    }
}

/// A FLAT twenty-sided annulus at height `y` (a disc when `inner` is 0),
/// facing +Y when `up`, with its own vertices: lit as the one plane it is.
void flatRound(Builder& b, float y, float inner, float outer, const Rgba8& colour, bool up) {
    MeshData& mesh = *b.mesh;
    const std::size_t in = mesh.vertexCount();
    if (inner <= 0.0F) {
        pushV(b, Vec3{0.0F, y, 0.0F}, colour);
    } else {
        for (const UnitRound& u : kUnitRound) {
            pushV(b, Vec3{inner * u.s, y, -inner * u.c}, colour);
        }
    }
    const std::size_t out = mesh.vertexCount();
    for (const UnitRound& u : kUnitRound) {
        pushV(b, Vec3{outer * u.s, y, -outer * u.c}, colour);
    }
    for (std::size_t j = 0; j < kRoundSides; ++j) {
        const std::size_t jn = (j + 1U) % kRoundSides;
        const std::size_t i0 = inner <= 0.0F ? in : in + j;
        const std::size_t i1 = inner <= 0.0F ? in : in + jn;
        if (up) {
            pushTri(mesh, i0, out + jn, out + j);
            if (inner > 0.0F) {
                pushTri(mesh, i0, i1, out + jn);
            }
        } else {
            pushTri(mesh, i0, out + j, out + jn);
            if (inner > 0.0F) {
                pushTri(mesh, i0, out + jn, i1);
            }
        }
    }
}

/// A hexahedron from its eight corners (bottom four, then top four, in
/// block order), shaded per face as shapes::block shades.
void hexAt(Builder& b, const Vec3 p[8], const Rgba8& base) {
    const auto quad = [&b](const Vec3& p0, const Vec3& p1, const Vec3& p2, const Vec3& p3, const Rgba8& c) {
        const std::size_t first = b.mesh->vertexCount();
        pushV(b, p0, c);
        pushV(b, p1, c);
        pushV(b, p2, c);
        pushV(b, p3, c);
        pushTri(*b.mesh, first, first + 1U, first + 2U);
        pushTri(*b.mesh, first, first + 2U, first + 3U);
    };
    quad(p[7], p[6], p[5], p[4], shapes::shaded(base, 1.00F));
    quad(p[0], p[1], p[2], p[3], shapes::shaded(base, 0.70F));
    quad(p[3], p[2], p[6], p[7], shapes::shaded(base, 0.90F));
    quad(p[1], p[0], p[4], p[5], shapes::shaded(base, 0.90F));
    quad(p[2], p[1], p[5], p[6], shapes::shaded(base, 0.80F));
    quad(p[0], p[3], p[7], p[4], shapes::shaded(base, 0.80F));
}

/// THE HAND, near: a palm, a knuckle ridge across its top, the fingers
/// curled forward under it with the lines between them, a thumb laid along
/// the fist: a hand at street range, not a paddle. `grow` swells every part
/// (a glove, a gauntlet); `sx` is the side (-1 left, +1 right) and the thumb
/// is on the inside.
void handBlocks(Builder& b, float ax, float sx, float grow, const Rgba8& colour, bool lines) {
    const float g = grow;
    shapes::block(b, Vec3{ax, 0.940F, -0.002F}, Vec3{0.033F + g, 0.044F + g, 0.017F + g}, colour);
    shapes::block(b, Vec3{ax, 0.897F, -0.005F}, Vec3{0.035F + g, 0.006F + g, 0.020F + g}, shapes::shaded(colour, 0.86F));
    // The fingers, curled forward and under: deeper than the palm, their
    // tips tucked back toward it.
    shapes::wedge(b, Vec3{ax, 0.866F, -0.012F}, Vec3{0.031F + g, 0.026F + g, 0.016F + g}, 0.031F + g, 0.021F + g,
                  -0.004F, shapes::shaded(colour, 0.95F));
    shapes::wedge(b, Vec3{ax - sx * 0.031F, 0.910F, -0.024F}, Vec3{0.009F + g, 0.030F + g, 0.010F + g}, 0.011F + g,
                  0.011F + g, 0.0F, shapes::shaded(colour, 0.93F));
    if (lines) {
        for (const float fx : {-0.010F, 0.010F}) {
            shapes::block(b, Vec3{ax + fx, 0.862F, -0.033F - g}, Vec3{0.0013F, 0.020F, 0.0012F},
                          shapes::shaded(colour, 0.62F));
        }
    }
}

void buildHead(const Parts& parts, const ActorLook& look, const Rgba8& skin, const Rgba8& hair,
               const Rgba8& coat, int bs, bool far) {
    Builder b = parts.at(FigureBone::Head);
    const bool f = look.sex != 0;
    const float k = f ? 0.95F : 1.0F;
    // The skull and jaw: eight sides, seven rings, the chin forward of the
    // neck and the brow behind the face.
    loftLod(far, b,
         {ring(1.600F, 0.050F, 0.050F, skin), ring(1.640F, 0.062F * k, 0.070F * k, skin),
          ring(1.690F, 0.078F * k, 0.088F * k, skin), ring(1.740F, 0.088F * k, 0.098F * k, skin),
          ring(1.790F, 0.090F * k, 0.100F * k, skin), ring(1.840F, 0.078F * k, 0.090F * k, skin),
          ring(1.875F, 0.046F * k, 0.056F * k, skin)},
         bs);
    // The face: a nose, a mouth, two eyes, a brow. Past the skin radius the
    // far figure keeps only the nose, which is what shows which way it faces.
    shapes::block(b, Vec3{0.0F, 1.725F, -0.101F * k}, Vec3{0.014F, 0.026F, 0.015F}, shapes::shaded(skin, 0.93F));
    if (!far) {
        // The mouth, a dark line, and under it the JAW: a squared chin
        // forward of the neck, the jaw's line back from it.
        shapes::block(b, Vec3{0.0F, 1.676F, -0.085F * k}, Vec3{0.021F, 0.0035F, 0.004F},
                      shapes::mixed(skin, rgb(70, 30, 28), 0.62F));
        shapes::wedge(b, Vec3{0.0F, 1.648F, -0.050F * k}, Vec3{0.034F * k, 0.016F, 0.034F * k}, 0.050F * k,
                      0.040F * k, 0.008F, shapes::shaded(skin, 0.95F));
    }
    for (const float sx : {-1.0F, 1.0F}) {
        if (far) {
            break;
        }
        // The eyes OPEN at street range: the white a little taller than it
        // is dark, the iris most of its height, and a band of skin between
        // it and the brow -- a brow sat on the eye read as a lid shut.
        shapes::block(b, Vec3{sx * 0.036F * k, 1.765F, -0.0965F * k}, Vec3{0.016F, 0.012F, 0.004F}, kEyeWhite);
        shapes::block(b, Vec3{sx * 0.034F * k, 1.765F, -0.1000F * k}, Vec3{0.009F, 0.009F, 0.003F}, kEyeDark);
        shapes::block(b, Vec3{sx * 0.037F * k, 1.795F, -0.0985F * k}, Vec3{0.019F, f ? 0.0028F : 0.0038F, 0.004F},
                      shapes::shaded(hair, 0.9F));
    }
    // The hair: a shell over the skull, cut by style; none under cloth or iron.
    const auto gear = static_cast<HeadGear>(look.headGear);
    const bool covered = gear == HeadGear::Helmet || gear == HeadGear::Hood || gear == HeadGear::Headscarf ||
                         gear == HeadGear::Coif;
    if (!covered && look.hairStyle != 0U) {
        switch (look.hairStyle) {
            case 1:
                loftLod(far, b,
                     {ring(1.805F, 0.094F * k, 0.106F * k, hair), ring(1.842F, 0.088F * k, 0.100F * k, hair),
                      ring(1.880F, 0.052F * k, 0.062F * k, hair)},
                     bs);
                break;
            case 2:
                loftLod(far, b,
                     {ring(1.700F, 0.099F * k, 0.098F * k, hair, 0.0F, 0.028F),
                      ring(1.760F, 0.098F * k, 0.105F * k, hair, 0.0F, 0.018F),
                      ring(1.805F, 0.097F * k, 0.108F * k, hair, 0.0F, 0.004F),
                      ring(1.845F, 0.088F * k, 0.100F * k, hair), ring(1.880F, 0.052F * k, 0.062F * k, hair)},
                     bs);
                if (f) {
                    shapes::block(b, Vec3{0.0F, 1.800F, 0.125F}, Vec3{0.040F, 0.034F, 0.034F}, hair);
                }
                break;
            default:
                loftLod(far, b,
                     {ring(1.520F, 0.075F, 0.050F, hair, 0.0F, 0.085F), ring(1.600F, 0.090F, 0.075F, hair, 0.0F, 0.075F),
                      ring(1.690F, 0.099F, 0.100F, hair, 0.0F, 0.035F), ring(1.760F, 0.098F, 0.105F, hair, 0.0F, 0.018F),
                      ring(1.805F, 0.097F, 0.108F, hair, 0.0F, 0.004F), ring(1.845F, 0.088F, 0.100F, hair),
                      ring(1.880F, 0.052F, 0.062F, hair)},
                     bs);
                break;
        }
    }
    // The headgear.
    switch (gear) {
        case HeadGear::FlatCap: {
            const Rgba8 cap = shapes::shaded(coat, 0.8F);
            loftLod(far, b,
                 {ring(1.800F, 0.098F * k, 0.110F * k, cap), ring(1.850F, 0.090F * k, 0.102F * k, cap),
                  ring(1.884F, 0.056F * k, 0.068F * k, cap)},
                 bs);
            shapes::block(b, Vec3{0.0F, 1.810F, -0.118F * k}, Vec3{0.070F, 0.005F, 0.030F}, shapes::shaded(cap, 0.7F));
            break;
        }
        case HeadGear::Helmet:
            // The pot sits ON the head, its brim over the brows and the eyes
            // clear under it; the nasal runs down between them.
            loftLod(far, b,
                 {ring(1.801F, 0.122F, 0.132F, kIron), ring(1.816F, 0.122F, 0.132F, kIron),
                  ring(1.816F, 0.102F, 0.114F, kIron), ring(1.870F, 0.098F, 0.110F, kIron),
                  ring(1.930F, 0.068F, 0.078F, kIron), ring(1.968F, 0.018F, 0.022F, kIron)},
                 bs);
            shapes::block(b, Vec3{0.0F, 1.772F, -0.112F}, Vec3{0.008F, 0.032F, 0.006F}, shapes::shaded(kIron, 0.9F));
            break;
        case HeadGear::Hood:
            loftLod(far, b,
                 {ring(1.500F, 0.110F, 0.060F, coat, 0.0F, 0.080F), ring(1.580F, 0.130F, 0.090F, coat, 0.0F, 0.060F),
                  ring(1.660F, 0.118F, 0.110F, coat, 0.0F, 0.040F), ring(1.730F, 0.115F, 0.105F, coat, 0.0F, 0.030F),
                  ring(1.800F, 0.106F, 0.115F, coat, 0.0F, 0.012F), ring(1.860F, 0.086F, 0.105F, coat),
                  ring(1.898F, 0.050F, 0.070F, coat)},
                 bs);
            break;
        case HeadGear::BrimHat: {
            const Rgba8 straw = rgb(176, 148, 90);
            loftLod(far, b, {ring(1.795F, 0.200F, 0.200F, shapes::shaded(straw, 0.9F)), ring(1.806F, 0.200F, 0.200F, straw)}, bs);
            loftLod(far, b,
                 {ring(1.800F, 0.097F, 0.108F, straw), ring(1.835F, 0.094F, 0.104F, straw),
                  ring(1.900F, 0.076F, 0.086F, straw), ring(1.918F, 0.050F, 0.060F, straw)},
                 bs);
            break;
        }
        case HeadGear::KnitCap: {
            const Rgba8 wool = shapes::shaded(coat, 0.85F);
            loftLod(far, b,
                 {ring(1.800F, 0.100F, 0.112F, shapes::shaded(wool, 0.75F)), ring(1.826F, 0.100F, 0.112F, shapes::shaded(wool, 0.75F)),
                  ring(1.826F, 0.098F, 0.110F, wool), ring(1.862F, 0.092F, 0.104F, wool),
                  ring(1.905F, 0.066F, 0.080F, wool), ring(1.928F, 0.026F, 0.032F, wool)},
                 bs);
            break;
        }
        case HeadGear::Headscarf: {
            const Rgba8 cloth = shapes::mixed(coat, kLinen, 0.35F);
            loftLod(far, b,
                 {ring(1.690F, 0.100F, 0.098F, cloth, 0.0F, 0.030F), ring(1.760F, 0.100F, 0.108F, cloth, 0.0F, 0.020F),
                  ring(1.805F, 0.098F, 0.110F, cloth, 0.0F, 0.004F), ring(1.850F, 0.090F, 0.100F, cloth),
                  ring(1.886F, 0.056F, 0.066F, cloth)},
                 bs);
            shapes::block(b, Vec3{0.0F, 1.720F, 0.125F}, Vec3{0.026F, 0.026F, 0.020F}, cloth);
            break;
        }
        case HeadGear::Coif:
            loftLod(far, b,
                 {ring(1.700F, 0.098F, 0.100F, kLinen, 0.0F, 0.024F), ring(1.770F, 0.097F, 0.106F, kLinen, 0.0F, 0.014F),
                  ring(1.812F, 0.096F, 0.108F, kLinen, 0.0F, 0.002F), ring(1.850F, 0.088F, 0.100F, kLinen),
                  ring(1.884F, 0.054F, 0.064F, kLinen)},
                 bs);
            break;
        case HeadGear::None:
        default:
            break;
    }
}

}  // namespace

MeshData buildFigure(const ActorLook& look, bool far) {
    MeshData mesh;
    mesh.id = far ? figureFarMeshId(look) : figureMeshId(look);
    const int bs = far ? 6 : 8;
    const int ls = far ? 4 : 6;
    mesh.version = 1;
    const Dims d = dimsOf(look);
    const auto type = static_cast<sim::WardType>(look.type);
    const Rgba8 skin = kSkin[look.skin & 7U];
    const Rgba8 hair = kHair[look.hairColour & 7U];
    const Rgba8 coat = coatOf(type, look.coatColour);
    const Rgba8 trousers = kTrousers[look.legColour & 3U];
    const auto style = static_cast<CoatStyle>(look.coatStyle);
    const bool clergy = type == sim::WardType::PriestOfTheFlame || type == sim::WardType::DiscipleOfTheFlame;
    const Rgba8 sleeve = style == CoatStyle::Shirt ? kShirt : coat;
    const Rgba8 trim = clergy ? rgb(150, 44, 40) : shapes::shaded(coat, 0.7F);
    const Rgba8 belt = clergy ? rgb(150, 44, 40) : kLeather;
    const Parts parts{mesh};

    // --- the torso, with the neck on it ------------------------------------
    {
        Builder b = parts.at(FigureBone::Torso);
        const float bustRz = d.chestRz + (look.sex != 0 ? 0.014F : 0.0F);
        const float belly = look.build == 3 ? 0.022F : 0.0F;
        const Rgba8 body = style == CoatStyle::Shirt ? shapes::shaded(coat, 0.9F) : coat;
        const Rgba8 under = style == CoatStyle::Shirt ? kShirt : coat;
        loftLod(far, b,
             {ring(1.000F, d.waistRx * 0.98F, d.waistRz + belly * 0.6F, body),
              ring(1.060F, d.waistRx, d.waistRz + belly, body),
              ring(1.200F, (d.waistRx + d.chestRx) * 0.5F, (d.waistRz + d.chestRz) * 0.5F + belly * 0.3F, body),
              ring(1.390F, d.chestRx, bustRz, body), ring(1.530F, d.chestRx * 1.04F, d.chestRz * 0.92F, body),
              ring(1.585F, d.chestRx * 0.62F, d.chestRz * 0.66F, body),
              ring(1.600F, 0.082F, 0.074F, under), ring(1.606F, 0.056F, 0.056F, skin),
              ring(1.680F, 0.050F, 0.050F, skin)},
             bs);
    }

    // --- the pelvis: trousers or the hem of the tunic, the belt, the skirt ---
    {
        Builder b = parts.at(FigureBone::Pelvis);
        const bool hemmed = style == CoatStyle::Tunic || style == CoatStyle::Coat || style == CoatStyle::Robe;
        const Rgba8 hips = hemmed ? coat : trousers;
        loftLod(far, b,
             {ring(0.800F, d.hipRx * 0.92F, d.hipRz * 0.95F, hips), ring(0.920F, d.hipRx, d.hipRz, hips),
              ring(1.000F, d.waistRx * 1.02F, d.waistRz + 0.004F, hips),
              ring(1.004F, d.waistRx * 1.04F, d.waistRz + 0.010F, belt),
              ring(1.046F, d.waistRx * 1.04F, d.waistRz + 0.010F, belt)},
             bs);
        if (style == CoatStyle::Coat || style == CoatStyle::Robe) {
            const bool robe = style == CoatStyle::Robe;
            const float hem = robe ? (look.sex != 0 ? 0.16F : 0.10F) : 0.50F;
            const float flare = robe ? 1.55F : 1.30F;
            const float deep = robe ? 1.95F : 1.45F;
            std::vector<Ring> skirt;
            if (robe) {
                skirt.push_back(ring(hem, d.hipRx * flare, d.hipRz * deep + 0.02F, trim));
                skirt.push_back(ring(hem + 0.07F, d.hipRx * flare * 0.98F, d.hipRz * deep * 0.98F + 0.02F, trim));
                skirt.push_back(ring(hem + 0.07F, d.hipRx * flare * 0.98F, d.hipRz * deep * 0.98F + 0.02F, coat));
            } else {
                skirt.push_back(ring(hem, d.hipRx * flare, d.hipRz * deep + 0.02F, coat));
            }
            skirt.push_back(ring(0.78F, d.hipRx * 1.18F, d.hipRz * 1.22F + 0.01F, coat));
            skirt.push_back(ring(1.00F, d.waistRx * 1.08F, d.waistRz * 1.10F, coat));
            loftLod(far, b, skirt, bs, true, false);
        }
        // A pouch on the belt, and the Watch's cudgel.
        if (!far) {
            shapes::block(b, Vec3{-d.hipRx * 0.72F, 0.965F, -(d.hipRz + 0.026F)}, Vec3{0.034F, 0.034F, 0.020F}, kLeather);
        }
        if (type == sim::WardType::MilitiaWatch) {
            shapes::block(b, Vec3{d.hipRx + 0.040F, 0.86F, 0.02F}, Vec3{0.018F, 0.15F, 0.018F}, kWood);
        }
        if (look.apron != 0U) {
            const float z = (style == CoatStyle::Coat || style == CoatStyle::Robe) ? d.hipRz * 1.30F : d.hipRz + 0.020F;
            shapes::block(b, Vec3{0.0F, 0.70F, -(z + 0.014F)}, Vec3{0.120F, 0.26F, 0.010F}, kApron);
        }
    }
    if (look.apron != 0U) {
        Builder b = parts.at(FigureBone::Torso);
        shapes::block(b, Vec3{0.0F, 1.18F, -(d.waistRz + 0.014F)}, Vec3{0.100F, 0.14F, 0.010F}, kApron);
    }

    // --- the head -----------------------------------------------------------
    buildHead(parts, look, skin, hair, coat, bs, far);

    // --- the arms and the legs, left then right -----------------------------
    for (int s = 0; s < 2; ++s) {
        const float sx = s == 0 ? -1.0F : 1.0F;
        const auto bone = [s](FigureBone l, FigureBone r) { return s == 0 ? l : r; };
        const float ax = sx * d.shoulderX;
        const float robeSleeve = style == CoatStyle::Robe ? 1.22F : 1.0F;
        {
            Builder b = parts.at(bone(FigureBone::UpperArmL, FigureBone::UpperArmR));
            const float r = d.armR;
            loftLod(far, b,
                 limbRings(far, {ring(kElbowY, r * 0.82F, r * 0.82F, sleeve, ax), ring(1.400F, r * robeSleeve, r * robeSleeve, sleeve, ax),
                        ring(kShoulderY - 0.045F, r * 1.10F, r * 1.10F, sleeve, ax),
                        ring(kShoulderY, r * 1.0F, r * 1.0F, sleeve, ax)}),
                 ls);
            if (!far) {
                // THE ELBOW: a round knuckle over the joint, wider than the
                // ends of both bones, so a bent arm folds round it and never
                // shows the two cut ends crossing in a jagged seam.
                shapes::loft(b,
                             {ring(kElbowY - 0.070F, r * 0.70F, r * 0.70F, sleeve, ax),
                              ring(kElbowY - 0.035F, r * 0.98F, r * 0.98F, sleeve, ax),
                              ring(kElbowY + 0.012F, r * 1.0F, r * 1.0F, sleeve, ax),
                              ring(kElbowY + 0.050F, r * 0.84F, r * 0.84F, sleeve, ax)},
                             8, false, false);
            }
        }
        {
            Builder b = parts.at(bone(FigureBone::ForearmL, FigureBone::ForearmR));
            const float r = d.armR * 0.92F;
            const bool bare = style == CoatStyle::Shirt;
            const Rgba8 cuff = bare ? shapes::shaded(kShirt, 0.95F) : sleeve;
            loftLod(far, b,
                 limbRings(far, {ring(kWristY, r * 0.74F, r * 0.74F, skin, ax), ring(1.090F, r * 0.82F, r * 0.82F, skin, ax),
                        ring(1.090F, r * 0.95F * robeSleeve, r * 0.95F * robeSleeve, cuff, ax),
                        ring(1.190F, r * 1.0F * robeSleeve, r * 1.0F * robeSleeve, sleeve, ax),
                        ring(kElbowY, r * (far ? 0.96F : 0.80F), r * (far ? 0.96F : 0.80F), sleeve, ax)}),
                 ls);
        }
        {
            Builder b = parts.at(bone(FigureBone::HandL, FigureBone::HandR));
            if (far) {
                shapes::block(b, Vec3{ax, 0.90F, -0.004F}, Vec3{0.034F, 0.085F, 0.016F}, skin);
            } else {
                handBlocks(b, ax, sx, 0.0F, skin, true);
            }
        }
        const float lx = sx * d.hipX;
        {
            Builder b = parts.at(bone(FigureBone::ThighL, FigureBone::ThighR));
            const float r = d.thighR;
            loftLod(far, b,
                 limbRings(far, {ring(kKneeY, r * 0.78F, r * 0.78F, trousers, lx), ring(0.640F, r * 0.88F, r * 0.88F, trousers, lx),
                        ring(0.800F, r * 1.0F, r * 1.0F, trousers, lx),
                        ring(kHipY + 0.01F, r * 0.96F, r * 0.96F, trousers, lx)}),
                 ls);
        }
        {
            Builder b = parts.at(bone(FigureBone::ShinL, FigureBone::ShinR));
            const float r = d.shinR;
            loftLod(far, b,
                 limbRings(far, {ring(kAnkleY, r * 0.92F, r * 0.92F, kBootLeather, lx), ring(0.270F, r * 0.94F, r * 0.94F, kBootLeather, lx),
                        ring(0.270F, r * 0.98F, r * 0.98F, trousers, lx), ring(0.400F, r * 1.02F, r * 1.02F, trousers, lx),
                        ring(kKneeY, r * 1.0F, r * 1.0F, trousers, lx)}),
                 ls);
        }
        {
            Builder b = parts.at(bone(FigureBone::FootL, FigureBone::FootR));
            shapes::wedge(b, Vec3{lx, 0.050F, -0.045F}, Vec3{0.050F, 0.040F, 0.118F}, 0.044F, 0.098F, -0.022F, kBootLeather);
            if (!far) {
                shapes::block(b, Vec3{lx, 0.007F, -0.045F}, Vec3{0.053F, 0.007F, 0.124F}, shapes::shaded(kBootLeather, 0.6F));
            }
        }
    }

    fillNormals(mesh);
    if (far) {
        // The far figure is drawn at rest and never posed: no rig to carry.
        mesh.bones.clear();
        return mesh;
    }
    const auto rest = figureRestJoints(look);
    mesh.boneRest.reserve(rest.size() * 3);
    for (const Vec3& v : rest) {
        mesh.boneRest.push_back(v.x);
        mesh.boneRest.push_back(v.y);
        mesh.boneRest.push_back(v.z);
    }
    return mesh;
}

void putFigure(SceneDescription& scene, const ActorLook& look, bool far) {
    const std::uint32_t id = far ? figureFarMeshId(look) : figureMeshId(look);
    const MeshData* present = scene.findMesh(id);
    if (present != nullptr && present->version == 1) {
        return;
    }
    scene.putMesh(buildFigure(look, far));
}

// ---------------------------------------------------------------------------
// PHASE 9: THE KIT
// ---------------------------------------------------------------------------

ActorLook dressedLook(ActorLook look, const GearLook& gear) noexcept {
    switch (gear.head) {
        case GearHead::None:
            break;
        case GearHead::WoolCap:
            look.headGear = static_cast<std::uint8_t>(HeadGear::KnitCap);
            break;
        case GearHead::IronPot:
            look.headGear = static_cast<std::uint8_t>(HeadGear::Helmet);
            break;
        case GearHead::Hood:
            look.headGear = static_cast<std::uint8_t>(HeadGear::Hood);
            break;
        case GearHead::Cap:
            look.headGear = static_cast<std::uint8_t>(HeadGear::FlatCap);
            break;
    }
    switch (gear.body) {
        case GearBody::Coat:
            look.coatStyle = static_cast<std::uint8_t>(CoatStyle::Coat);
            break;
        case GearBody::None:
        case GearBody::Gambeson:
        case GearBody::Brigandine:
            break;
    }
    return look;
}

ActorLook playerFigureLook() noexcept {
    ActorLook look;
    look.type = static_cast<std::uint8_t>(sim::WardType::Sailor);
    look.sex = 0;
    look.build = 2;
    look.skin = 3;
    look.hairStyle = 1;
    look.hairColour = 2;
    look.coatColour = 0;
    look.legColour = 0;
    look.headGear = static_cast<std::uint8_t>(HeadGear::None);
    look.coatStyle = static_cast<std::uint8_t>(CoatStyle::Tunic);
    look.apron = 0;
    return look;
}

namespace {

// The kit's palette: what the things are made of, never the body's kind.
constexpr Rgba8 kQuilt = rgb(192, 178, 146);
constexpr Rgba8 kQuiltSeam = rgb(132, 118, 92);
constexpr Rgba8 kBrigCloth = rgb(110, 46, 40);
constexpr Rgba8 kRivet = rgb(182, 166, 126);
constexpr Rgba8 kGloveLeather = rgb(124, 92, 60);
constexpr Rgba8 kGauntletIron = rgb(126, 132, 142);
constexpr Rgba8 kBootBrown = rgb(88, 58, 36);
constexpr Rgba8 kHobnailLeather = rgb(62, 48, 38);
constexpr Rgba8 kSoleIron = rgb(72, 72, 76);
constexpr Rgba8 kSteel = rgb(182, 188, 198);
constexpr Rgba8 kGlass = rgb(62, 94, 64);
// THE SHIELD'S ONE LOOK (lane A's first-person shield takes the same):
// oak planks, a dark iron rim, a domed iron boss; the buckler all iron.
constexpr Rgba8 kShieldOak = rgb(122, 92, 58);
constexpr Rgba8 kShieldRim = rgb(62, 64, 70);
constexpr Rgba8 kShieldBoss = rgb(92, 96, 104);
/// The buckler's iron face (viewmodel.cpp: its iron at 0.86).
constexpr Rgba8 kBucklerIron = rgb(83, 86, 93);

/// One breakpoint of a body surface: a ring's height and radii.
struct Section {
    float y;
    float rx;
    float rz;
};

/// The widest any segment of `s` is at `y` (both sides of a step count),
/// folded into rx/rz. Nothing when `y` is outside the surface.
void widestAt(const std::vector<Section>& s, float y, float& rx, float& rz) noexcept {
    for (std::size_t i = 0; i + 1 < s.size(); ++i) {
        if (y < s[i].y || y > s[i + 1].y) {
            continue;
        }
        const float span = s[i + 1].y - s[i].y;
        const float t = span > 0.0F ? (y - s[i].y) / span : 1.0F;
        rx = std::max(rx, s[i].rx + (s[i + 1].rx - s[i].rx) * t);
        rz = std::max(rz, s[i].rz + (s[i + 1].rz - s[i].rz) * t);
        if (span <= 0.0F) {
            rx = std::max(rx, s[i].rx);
            rz = std::max(rz, s[i].rz);
        }
    }
}

/// THE JACK: a shell over the torso from just under the belt's top to the
/// collar. Its every ring stands `m` proud of the WIDEST thing the body has
/// at that height (the torso's own rings, the belt, a coat's skirt top, an
/// apron's bib) and it has a ring at every height any of those has one, so
/// between two rings the body is a straight line under a straight line and
/// the clearance holds all the way: a quilted coat that never shows the
/// shirt through it, at any distance the depth buffer can see.
void buildJack(const Parts& parts, const ActorLook& look, const Dims& d, GearBody body, int sides, bool far) {
    const bool quilted = body == GearBody::Gambeson;
    const float m = quilted ? 0.028F : 0.020F;
    const float bustRz = d.chestRz + (look.sex != 0 ? 0.014F : 0.0F);
    const float belly = look.build == 3 ? 0.022F : 0.0F;
    const auto style = static_cast<CoatStyle>(look.coatStyle);
    std::vector<std::vector<Section>> surfaces;
    surfaces.push_back({{1.000F, d.waistRx * 0.98F, d.waistRz + belly * 0.6F},
                        {1.060F, d.waistRx, d.waistRz + belly},
                        {1.200F, (d.waistRx + d.chestRx) * 0.5F, (d.waistRz + d.chestRz) * 0.5F + belly * 0.3F},
                        {1.390F, d.chestRx, bustRz},
                        {1.530F, d.chestRx * 1.04F, d.chestRz * 0.92F},
                        {1.585F, d.chestRx * 0.62F, d.chestRz * 0.66F},
                        {1.600F, 0.082F, 0.074F},
                        {1.606F, 0.056F, 0.056F}});
    surfaces.push_back({{1.000F, d.waistRx * 1.02F, d.waistRz + 0.004F},
                        {1.004F, d.waistRx * 1.04F, d.waistRz + 0.010F},
                        {1.046F, d.waistRx * 1.04F, d.waistRz + 0.010F}});
    if (style == CoatStyle::Coat || style == CoatStyle::Robe) {
        surfaces.push_back({{0.78F, d.hipRx * 1.18F, d.hipRz * 1.22F + 0.01F},
                            {1.00F, d.waistRx * 1.08F, d.waistRz * 1.10F}});
    }
    if (look.apron != 0U) {
        // The bib's front corners sit a tenth either side of the middle,
        // where the ellipse is a fifth shallower than at the front.
        const float bib = 1.25F * (d.waistRz + 0.024F);
        surfaces.push_back({{1.04F, 0.0F, bib}, {1.32F, 0.0F, bib}});
    }
    const auto at = [&surfaces](float y, float proud, const Rgba8& c) {
        float rx = 0.0F;
        float rz = 0.0F;
        for (const std::vector<Section>& s : surfaces) {
            widestAt(s, y, rx, rz);
        }
        return ring(y, rx + proud, rz + proud, c);
    };
    const Rgba8 cloth = quilted ? kQuilt : kBrigCloth;
    const Rgba8 trim = quilted ? shapes::shaded(kQuilt, 0.78F) : kLeather;
    std::vector<Ring> rings;
    rings.push_back(at(1.012F, m, trim));
    rings.push_back(at(1.030F, m, trim));
    rings.push_back(at(1.030F, m, cloth));
    rings.push_back(at(1.040F, m, cloth));
    rings.push_back(at(1.046F, m, cloth));
    rings.push_back(at(1.060F, m, cloth));
    rings.push_back(at(1.200F, m, cloth));
    rings.push_back(at(1.320F, m, cloth));
    rings.push_back(at(1.390F, m, cloth));
    rings.push_back(at(1.530F, m, cloth));
    rings.push_back(at(1.570F, m, cloth));
    rings.push_back(at(1.570F, m, trim));
    rings.push_back(at(1.585F, m, trim));
    rings.push_back(at(1.600F, 0.014F, trim));
    Builder b = parts.at(FigureBone::Torso);
    shapes::loft(b, rings, sides, false, false);
    // THE QUILTING: the stitched channels run DOWN the coat, faint lines on
    // its front faces, as a padded jack is sewn -- not rings stacked round
    // it like a barrel's hoops.
    const Rgba8 stitch = shapes::mixed(kQuilt, kQuiltSeam, 0.55F);
    const auto stitchDown = [&](Builder& on, float y0, float y1, const auto& ringAt) {
        for (float y = y0; y + 0.001F < y1; y += 0.08F) {
            const float yc = std::min(y + 0.04F, y1 - 0.005F);
            const Ring r = ringAt(yc, m, cloth);
            for (const float x : {-0.105F, -0.035F, 0.035F, 0.105F}) {
                const float t = std::min(1.0F, std::fabs(x) / (0.70710678F * r.rx));
                const float z = -r.rz * (1.0F - 0.29289322F * t);
                shapes::block(on, Vec3{x, yc, z - 0.0006F}, Vec3{0.0016F, std::min(0.036F, (y1 - y) * 0.5F), 0.0012F},
                              stitch);
            }
        }
    };
    if (quilted && !far) {
        stitchDown(b, 1.07F, 1.55F, at);
    }
    // The brigandine's rivets: three down the front at four heights, on
    // the shell's own front faces.
    if (!quilted && !far) {
        for (const float y : {1.10F, 1.22F, 1.34F, 1.46F}) {
            const Ring r = at(y, m, cloth);
            for (const float x : {-0.07F, 0.0F, 0.07F}) {
                const float t = std::min(1.0F, std::fabs(x) / (0.70710678F * r.rx));
                const float z = -r.rz * (1.0F - 0.29289322F * t);
                shapes::block(b, Vec3{x, y, z - 0.002F}, Vec3{0.007F, 0.007F, 0.005F}, kRivet);
            }
        }
    }

    // THE SKIRT: a jack is worn to the top of the thigh, not cut off at the
    // belt with the tunic's hem hanging out under it. A second shell on the
    // PELVIS (it moves with the hips, as the upper shell moves with the
    // chest), from the thigh to just under the upper shell's trim, by the
    // same rule: a ring at every height the pelvis has one, each proud of
    // the widest thing there -- the hips, the belt, a coat's skirt top, an
    // apron, and the thighs' own tops. The belt pouch it covers is hung
    // again outside it.
    std::vector<std::vector<Section>> hips;
    hips.push_back({{0.770F, d.hipRx * 0.92F, d.hipRz * 0.95F},
                    {0.800F, d.hipRx * 0.92F, d.hipRz * 0.95F},
                    {0.920F, d.hipRx, d.hipRz},
                    {1.000F, d.waistRx * 1.02F, d.waistRz + 0.004F},
                    {1.004F, d.waistRx * 1.04F, d.waistRz + 0.010F},
                    {1.046F, d.waistRx * 1.04F, d.waistRz + 0.010F}});
    // A thigh's circle inside the ring: out to its side, and the ring's
    // depth over it where it sits off the middle.
    hips.push_back({{0.770F, d.hipX + d.thighR, d.thighR * 1.18F},
                    {0.950F, d.hipX + d.thighR * 0.96F, d.thighR * 1.14F}});
    if (style == CoatStyle::Coat || style == CoatStyle::Robe) {
        hips.push_back({{0.78F, d.hipRx * 1.18F, d.hipRz * 1.22F + 0.01F},
                        {1.00F, d.waistRx * 1.08F, d.waistRz * 1.10F}});
    }
    if (look.apron != 0U) {
        const float z = (style == CoatStyle::Coat || style == CoatStyle::Robe) ? d.hipRz * 1.30F : d.hipRz + 0.020F;
        const float apron = 1.25F * (z + 0.024F);
        hips.push_back({{0.78F, 0.0F, apron}, {0.96F, 0.0F, apron}});
    }
    const auto low = [&hips](float y, float proud, const Rgba8& c) {
        float rx = 0.0F;
        float rz = 0.0F;
        for (const std::vector<Section>& s : hips) {
            widestAt(s, y, rx, rz);
        }
        return ring(y, rx + proud, rz + proud, c);
    };
    std::vector<Ring> skirt;
    // The hem flares a little over the thighs; its edge is the trim.
    skirt.push_back(low(0.785F, m + 0.010F, trim));
    skirt.push_back(low(0.805F, m + 0.008F, trim));
    skirt.push_back(low(0.805F, m + 0.008F, cloth));
    skirt.push_back(low(0.920F, m, cloth));
    skirt.push_back(low(0.960F, m, cloth));
    skirt.push_back(low(1.000F, m, cloth));
    skirt.push_back(low(1.004F, m, cloth));
    // Tucked under the upper shell's trim (which starts at 1.012).
    skirt.push_back(low(1.030F, m * 0.5F, cloth));
    Builder p = parts.at(FigureBone::Pelvis);
    shapes::loft(p, skirt, sides, false, false);
    if (quilted && !far) {
        stitchDown(p, 0.82F, 0.98F, low);
    }
    if (!far) {
        // The pouch, on the skirt where it hung on the belt.
        const float px = -d.hipRx * 0.72F;
        const Ring r = low(0.940F, m, cloth);
        const float t = std::min(1.0F, std::fabs(px) / (0.70710678F * r.rx));
        const float pz = -r.rz * (1.0F - 0.29289322F * t);
        shapes::block(p, Vec3{px, 0.925F, pz - 0.020F}, Vec3{0.034F, 0.034F, 0.020F}, kLeather);
    }
}

/// THE JACK'S SLEEVES: a padded jack or a brigandine is a coat with
/// sleeves, in its own cloth -- the tunic's colour does not show at the arm.
/// Shells proud of the arm's own rings, the upper over the elbow's knuckle,
/// the lower from the elbow to a turned cuff above the wrist.
void buildSleeves(const Parts& parts, const ActorLook& look, const Dims& d, GearBody body, int sides, bool far) {
    const bool quilted = body == GearBody::Gambeson;
    const Rgba8 cloth = quilted ? kQuilt : kBrigCloth;
    const Rgba8 trim = quilted ? shapes::shaded(kQuilt, 0.78F) : kLeather;
    const float e = quilted ? 0.014F : 0.010F;
    const float robe = look.coatStyle == static_cast<std::uint8_t>(CoatStyle::Robe) ? 1.22F : 1.0F;
    for (int s = 0; s < 2; ++s) {
        const float sx = s == 0 ? -1.0F : 1.0F;
        const float ax = sx * d.shoulderX;
        {
            Builder b = parts.at(s == 0 ? FigureBone::UpperArmL : FigureBone::UpperArmR);
            const float r = d.armR;
            shapes::loft(b,
                         {ring(kElbowY - 0.086F, r * 0.70F + e, r * 0.70F + e, cloth, ax),
                          ring(kElbowY - 0.035F, r * 0.98F + e, r * 0.98F + e, cloth, ax),
                          ring(kElbowY + 0.012F, r * 1.0F + e, r * 1.0F + e, cloth, ax),
                          ring(1.400F, r * robe + e, r * robe + e, cloth, ax),
                          ring(kShoulderY - 0.045F, r * 1.10F + e, r * 1.10F + e, cloth, ax),
                          ring(kShoulderY + 0.012F, r * 1.0F + e, r * 1.0F + e, cloth, ax),
                          ring(kShoulderY + 0.046F, r * 0.62F + e, r * 0.62F + e, cloth, ax)},
                         sides, true, true);
        }
        {
            Builder b = parts.at(s == 0 ? FigureBone::ForearmL : FigureBone::ForearmR);
            const float r = d.armR * 0.92F;
            std::vector<Ring> lower{ring(1.050F, r * 0.95F * robe + e, r * 0.95F * robe + e, trim, ax),
                                    ring(1.078F, r * 0.97F * robe + e, r * 0.97F * robe + e, trim, ax),
                                    ring(1.078F, r * 0.97F * robe + e, r * 0.97F * robe + e, cloth, ax),
                                    ring(1.190F, r * 1.0F * robe + e, r * 1.0F * robe + e, cloth, ax),
                                    ring(kElbowY, r * 0.96F + e, r * 0.96F + e, cloth, ax)};
            if (!far) {
                lower.push_back(ring(kElbowY + 0.030F, r * 0.60F + e, r * 0.60F + e, cloth, ax));
            }
            shapes::loft(b, lower, sides, true, true);
        }
    }
}

/// THE GLOVES: the hand's own blocks a few millimetres bigger in leather or
/// iron, and a cuff round the wrist on the forearm.
void buildGloves(const Parts& parts, const Dims& d, GearHands hands, int sides, bool far) {
    const bool iron = hands == GearHands::Gauntlets;
    const Rgba8 colour = iron ? kGauntletIron : kGloveLeather;
    const float g = iron ? 0.007F : 0.005F;
    for (int s = 0; s < 2; ++s) {
        const float sx = s == 0 ? -1.0F : 1.0F;
        const float ax = sx * d.shoulderX;
        {
            Builder b = parts.at(s == 0 ? FigureBone::HandL : FigureBone::HandR);
            if (far) {
                shapes::block(b, Vec3{ax, 0.90F, -0.004F}, Vec3{0.034F + g, 0.085F + g, 0.016F + g}, colour);
            } else {
                handBlocks(b, ax, sx, g, colour, true);
            }
        }
        {
            Builder b = parts.at(s == 0 ? FigureBone::ForearmL : FigureBone::ForearmR);
            const float r = d.armR * 0.92F;
            const Rgba8 cuff = shapes::shaded(colour, iron ? 1.08F : 0.86F);
            if (iron) {
                shapes::loft(b,
                             {ring(0.972F, r * 0.78F + 0.012F, r * 0.78F + 0.012F, cuff, ax),
                              ring(1.060F, r * 0.90F + 0.015F, r * 0.90F + 0.015F, cuff, ax)},
                             sides, true, true);
            } else {
                shapes::loft(b,
                             {ring(0.972F, r * 0.74F + 0.012F, r * 0.74F + 0.012F, cuff, ax),
                              ring(1.050F, r * 0.82F + 0.014F, r * 0.82F + 0.014F, cuff, ax)},
                             sides, true, true);
            }
        }
    }
}

/// THE BOOTS: a shaft over the boot leather every figure wears, to the
/// calf with a turned top, and a fuller foot; hobnails are an iron sole.
void buildBoots(const Parts& parts, const Dims& d, GearFeet feet, int sides, bool far) {
    const bool nailed = feet == GearFeet::HobnailBoots;
    const Rgba8 leather = nailed ? kHobnailLeather : kBootBrown;
    const Rgba8 turned = shapes::shaded(leather, 0.78F);
    for (int s = 0; s < 2; ++s) {
        const float sx = s == 0 ? -1.0F : 1.0F;
        const float lx = sx * d.hipX;
        {
            Builder b = parts.at(s == 0 ? FigureBone::ShinL : FigureBone::ShinR);
            const float r = d.shinR;
            const float m = 0.010F;
            shapes::loft(b,
                         {ring(0.080F, r * 0.92F + m, r * 0.92F + m, leather, lx),
                          ring(0.270F, r * 0.98F + m, r * 0.98F + m, leather, lx),
                          ring(0.345F, r * 1.01F + m, r * 1.01F + m, leather, lx),
                          ring(0.345F, r * 1.01F + m + 0.008F, r * 1.01F + m + 0.008F, turned, lx),
                          ring(0.375F, r * 1.025F + m + 0.008F, r * 1.025F + m + 0.008F, turned, lx)},
                         sides, false, true);
        }
        {
            Builder b = parts.at(s == 0 ? FigureBone::FootL : FigureBone::FootR);
            shapes::wedge(b, Vec3{lx, 0.053F, -0.046F}, Vec3{0.058F, 0.045F, 0.126F}, 0.052F, 0.104F, -0.022F,
                          leather);
            if (nailed && !far) {
                shapes::block(b, Vec3{lx, 0.0055F, -0.046F}, Vec3{0.061F, 0.0055F, 0.132F}, kSoleIron);
            }
        }
    }
}

/// A builder whose local +Y runs from `butt` along `dir` (unit): rings and
/// blocks are then authored as distance along the haft (y), across it in
/// the swing plane (x) and across it sideways (z), the viewmodel's own
/// convention for a held thing. `edge`, when given (unit, square to `dir`),
/// is where local +X points: the blade's side.
[[nodiscard]] Builder haftAt(const Parts& parts, FigureBone bone, const Vec3& butt, const Vec3& dir, float length,
                             const Vec3* edge = nullptr) {
    Builder b = parts.at(bone);
    float unused = 0.0F;
    // alongAxis puts local X along cross(ref, axis); cross(axis, edge) as the
    // ref brings it back to the edge.
    const Vec3 ref = edge != nullptr ? Vec3{dir.y * edge->z - dir.z * edge->y, dir.z * edge->x - dir.x * edge->z,
                                            dir.x * edge->y - dir.y * edge->x}
                                     : Vec3{1.0F, 0.0F, 0.0F};
    b.xf = shapes::alongAxis(butt, Vec3{butt.x + dir.x * length, butt.y + dir.y * length, butt.z + dir.z * length},
                             ref, unused);
    return b;
}

// THE HELD ROTATIONS. The world rotation (row-major, the torso square) of the
// bone a held thing is weighted to, in its stance (the animation section's
// stance arms, to four places). A thing authored as "forward and down in the
// world" is put into the bone's rest frame through it, so when the stance
// poses the arm the thing lands as authored. Literals, not sines: a kit mesh
// is hashed, and its bytes are the same on every machine.
constexpr float kHeldOneHand[9] = {0.9634F, 0.2033F, -0.1747F, -0.2651F, 0.8191F, -0.5088F, 0.0397F, 0.5365F, 0.8430F};
constexpr float kHeldStaff[9] = {0.9308F, 0.1323F, -0.3406F, -0.1909F, 0.9709F, -0.1446F, 0.3116F, 0.1996F, 0.9290F};
constexpr float kHeldTwoHand[9] = {0.5761F, 0.4705F, -0.6684F, -0.7003F, 0.7058F, -0.1067F, 0.4215F, 0.5296F, 0.7361F};
constexpr float kHeldShield[9] = {0.4046F, -0.8216F, -0.4016F, -0.2919F, 0.3001F, -0.9081F, 0.8666F, 0.4847F, -0.1184F};
constexpr float kHeldBuckler[9] = {0.9113F, -0.1650F, 0.3771F, 0.3780F, 0.6980F, -0.6082F, -0.1629F, 0.6968F, 0.6985F};
/// The two-hander's grips, left fist less right fist, less the shoulders'
/// own span (2 x shoulderX along X): the arms' part, the same for every build.
constexpr Vec3 kTwoHandGrips{0.2795F, 0.3168F, -0.1374F};

/// A world direction into the rest frame of a bone posed by `m`.
[[nodiscard]] Vec3 intoRest(const float* m, const Vec3& w) noexcept {
    return Vec3{m[0] * w.x + m[3] * w.y + m[6] * w.z, m[1] * w.x + m[4] * w.y + m[7] * w.z,
                m[2] * w.x + m[5] * w.y + m[8] * w.z};
}

[[nodiscard]] Vec3 unitOf(const Vec3& v) noexcept {
    const float l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    return l > 1e-6F ? Vec3{v.x / l, v.y / l, v.z / l} : Vec3{0.0F, 1.0F, 0.0F};
}

/// `v` with its part along unit `d` taken out, made unit: square to `d`.
[[nodiscard]] Vec3 squareTo(const Vec3& v, const Vec3& d) noexcept {
    const float k = v.x * d.x + v.y * d.y + v.z * d.z;
    return unitOf(Vec3{v.x - d.x * k, v.y - d.y * k, v.z - d.z * k});
}

[[nodiscard]] Vec3 plus(const Vec3& a, const Vec3& b, float k = 1.0F) noexcept {
    return Vec3{a.x + b.x * k, a.y + b.y * k, a.z + b.z * k};
}

/// THE PROP IN THE RIGHT HAND. The grip is in the closed fingers; the
/// direction is authored as the STANCE carries it (figureStanceOf) and put
/// into the hand's rest frame through the held rotation: a one-hander
/// forward and down from a low-ready fist, its edge to the ground; a
/// two-hander rising across the body from the right hip through the left
/// fist, its blade to the front; the boat hook stood up like a staff, its
/// butt by the foot and the hook forward. (The far kit is drawn at rest and
/// the arm hangs there: a one-hander hangs by the leg.) Wood, iron and
/// steel; nothing is art.
void buildProp(const Parts& parts, const Dims& d, GearProp prop, int sides, bool far) {
    const Vec3 grip{d.shoulderX, 0.880F, -0.006F};
    // The one-hander: forward, down and a touch across the body.
    const Vec3 lowWorld = unitOf(Vec3{-0.32F, -0.32F, -0.89F});
    const Vec3 hang = intoRest(kHeldOneHand, lowWorld);
    const Vec3 hangEdge = intoRest(kHeldOneHand, squareTo(Vec3{0.0F, -1.0F, 0.0F}, lowWorld));
    // The two-hander: from the right fist through the left, whatever the
    // shoulders' span.
    const Vec3 acrossWorld = unitOf(Vec3{kTwoHandGrips.x - 2.0F * d.shoulderX, kTwoHandGrips.y, kTwoHandGrips.z});
    const Vec3 carry = intoRest(kHeldTwoHand, acrossWorld);
    const Vec3 carryEdge = intoRest(kHeldTwoHand, squareTo(Vec3{0.0F, 0.0F, -1.0F}, acrossWorld));
    // The staff: all but upright, the head a little forward and out.
    const Vec3 upWorld = unitOf(Vec3{0.05F, 1.0F, -0.12F});
    const Vec3 staff = intoRest(kHeldStaff, upWorld);
    const Vec3 staffEdge = intoRest(kHeldStaff, squareTo(Vec3{0.0F, 0.0F, 1.0F}, upWorld));
    const Rgba8 wrap = shapes::shaded(kWood, 0.55F);
    const Rgba8 darkWood = shapes::shaded(kWood, 0.82F);
    const Rgba8 edge = shapes::shaded(kSteel, 1.08F);
    const int blade = 4;
    const auto from = [&grip](const Vec3& dir, float back) {
        return Vec3{grip.x - dir.x * back, grip.y - dir.y * back, grip.z - dir.z * back};
    };
    switch (prop) {
        case GearProp::None:
            return;
        case GearProp::Cudgel: {
            Builder b = haftAt(parts, FigureBone::HandR, from(hang, 0.06F), hang, 0.56F, &hangEdge);
            shapes::loft(b,
                         {ring(0.0F, 0.016F, 0.016F, kIron), ring(0.012F, 0.020F, 0.020F, kIron),
                          ring(0.012F, 0.017F, 0.017F, wrap), ring(0.14F, 0.017F, 0.017F, wrap),
                          ring(0.14F, 0.016F, 0.016F, kWood), ring(0.34F, 0.022F, 0.022F, kWood),
                          ring(0.50F, 0.030F, 0.030F, darkWood), ring(0.56F, 0.024F, 0.024F, darkWood)},
                         sides);
            return;
        }
        case GearProp::Evictor: {
            Builder b = haftAt(parts, FigureBone::HandR, from(hang, 0.06F), hang, 0.58F, &hangEdge);
            shapes::loft(b,
                         {ring(0.0F, 0.016F, 0.016F, kIron), ring(0.012F, 0.020F, 0.020F, kIron),
                          ring(0.012F, 0.017F, 0.017F, wrap), ring(0.15F, 0.017F, 0.017F, wrap),
                          ring(0.15F, 0.016F, 0.016F, kWood), ring(0.36F, 0.022F, 0.022F, kWood),
                          ring(0.40F, 0.034F, 0.034F, kIron), ring(0.42F, 0.040F, 0.040F, darkWood),
                          ring(0.50F, 0.044F, 0.044F, darkWood), ring(0.52F, 0.040F, 0.040F, kIron),
                          ring(0.58F, 0.020F, 0.020F, kIron)},
                         sides);
            return;
        }
        case GearProp::Bottle: {
            // Held by the neck, the body of it hanging forward.
            Builder b = haftAt(parts, FigureBone::HandR, from(hang, 0.02F), hang, 0.28F, &hangEdge);
            shapes::loft(b,
                         {ring(0.0F, 0.010F, 0.010F, kLeather), ring(0.03F, 0.011F, 0.011F, kGlass),
                          ring(0.08F, 0.013F, 0.013F, kGlass), ring(0.12F, 0.034F, 0.034F, kGlass),
                          ring(0.26F, 0.036F, 0.036F, shapes::shaded(kGlass, 0.9F)),
                          ring(0.28F, 0.030F, 0.030F, shapes::shaded(kGlass, 0.8F))},
                         sides);
            return;
        }
        case GearProp::Knife: {
            Builder b = haftAt(parts, FigureBone::HandR, from(hang, 0.04F), hang, 0.25F, &hangEdge);
            shapes::loft(b, {ring(0.0F, 0.012F, 0.012F, kWood), ring(0.10F, 0.013F, 0.013F, kWood)}, sides);
            shapes::block(b, Vec3{0.0F, 0.105F, 0.0F}, Vec3{0.020F, 0.005F, 0.008F}, kIron);
            shapes::loft(b,
                         {ring(0.11F, 0.012F, 0.0035F, kSteel), ring(0.20F, 0.011F, 0.0030F, kSteel),
                          ring(0.25F, 0.0015F, 0.0015F, edge)},
                         blade);
            return;
        }
        case GearProp::Dagger: {
            Builder b = haftAt(parts, FigureBone::HandR, from(hang, 0.05F), hang, 0.33F, &hangEdge);
            shapes::loft(b,
                         {ring(0.0F, 0.013F, 0.013F, kIron), ring(0.012F, 0.016F, 0.016F, kIron),
                          ring(0.012F, 0.012F, 0.012F, wrap), ring(0.11F, 0.012F, 0.012F, wrap)},
                         sides);
            shapes::block(b, Vec3{0.0F, 0.115F, 0.0F}, Vec3{0.045F, 0.007F, 0.010F}, kIron);
            shapes::loft(b,
                         {ring(0.12F, 0.016F, 0.0040F, kSteel), ring(0.26F, 0.012F, 0.0035F, kSteel),
                          ring(0.33F, 0.0015F, 0.0015F, edge)},
                         blade);
            return;
        }
        case GearProp::Cutlass: {
            Builder b = haftAt(parts, FigureBone::HandR, from(hang, 0.07F), hang, 0.75F, &hangEdge);
            shapes::loft(b,
                         {ring(0.0F, 0.016F, 0.016F, kIron), ring(0.014F, 0.019F, 0.019F, kIron),
                          ring(0.014F, 0.014F, 0.014F, wrap), ring(0.12F, 0.015F, 0.015F, wrap)},
                         sides);
            // The cup guard, and the knuckle bow back to the pommel.
            shapes::loft(b,
                         {ring(0.12F, 0.016F, 0.016F, kIron), ring(0.13F, 0.052F, 0.050F, kIron),
                          ring(0.145F, 0.054F, 0.052F, shapes::shaded(kIron, 0.9F)),
                          ring(0.145F, 0.016F, 0.016F, kIron)},
                         sides);
            if (!far) {
                // The knuckle bow: from the cup round the fingers to the
                // pommel, on the edge's side.
                shapes::block(b, Vec3{0.046F, 0.088F, 0.0F}, Vec3{0.005F, 0.040F, 0.005F}, kIron);
                shapes::block(b, Vec3{0.040F, 0.032F, 0.0F}, Vec3{0.005F, 0.022F, 0.005F}, kIron);
                shapes::block(b, Vec3{0.026F, 0.010F, 0.0F}, Vec3{0.014F, 0.005F, 0.005F}, kIron);
            }
            // THE BLADE, CURVED: the edge (+X) the convex side, the back
            // following it round, the point swept back toward the spine.
            const auto bow = [](float y) {
                const float u = y - 0.145F;
                return -0.13F * u * u;
            };
            shapes::loft(b,
                         {ring(0.145F, 0.020F, 0.0050F, kSteel, bow(0.145F)), ring(0.30F, 0.023F, 0.0050F, kSteel, bow(0.30F)),
                          ring(0.45F, 0.025F, 0.0048F, kSteel, bow(0.45F)), ring(0.60F, 0.028F, 0.0045F, kSteel, bow(0.60F)),
                          ring(0.69F, 0.022F, 0.0035F, kSteel, bow(0.69F) + 0.004F),
                          ring(0.74F, 0.008F, 0.0025F, edge, bow(0.74F) + 0.010F),
                          ring(0.76F, 0.0015F, 0.0015F, edge, bow(0.76F) + 0.012F)},
                         blade);
            if (!far) {
                // The single edge: a bright bevel down the convex side only.
                shapes::loft(b,
                             {ring(0.16F, 0.0030F, 0.0030F, edge, bow(0.16F) + 0.019F),
                              ring(0.45F, 0.0035F, 0.0030F, edge, bow(0.45F) + 0.023F),
                              ring(0.60F, 0.0035F, 0.0028F, edge, bow(0.60F) + 0.026F),
                              ring(0.70F, 0.0025F, 0.0022F, edge, bow(0.70F) + 0.022F)},
                             4);
            }
            return;
        }
        case GearProp::BoatHook: {
            Builder b = haftAt(parts, FigureBone::HandR, from(staff, 0.91F), staff, 2.00F, &staffEdge);
            shapes::loft(b,
                         {ring(0.0F, 0.016F, 0.016F, kIron), ring(0.03F, 0.018F, 0.018F, kWood),
                          ring(1.92F, 0.018F, 0.018F, kWood), ring(1.92F, 0.020F, 0.020F, kIron),
                          ring(2.00F, 0.014F, 0.014F, kIron)},
                         sides);
            // The hook (forward, which is this frame's -X), and the spike: a
            // pole taller than the man who stands it, its butt by his foot.
            shapes::block(b, Vec3{-0.050F, 1.94F, 0.0F}, Vec3{0.045F, 0.010F, 0.008F}, kIron);
            shapes::block(b, Vec3{-0.088F, 1.97F, 0.0F}, Vec3{0.008F, 0.030F, 0.008F}, kIron);
            shapes::block(b, Vec3{0.0F, 2.03F, 0.0F}, Vec3{0.008F, 0.030F, 0.008F}, kIron);
            return;
        }
        case GearProp::Hatchet: {
            // The cleaver head: an iron eye, a broad blade forward, a poll.
            Builder b = haftAt(parts, FigureBone::HandR, from(hang, 0.05F), hang, 0.47F, &hangEdge);
            shapes::loft(b, {ring(0.0F, 0.017F, 0.017F, kWood), ring(0.40F, 0.020F, 0.020F, kWood),
                             ring(0.47F, 0.019F, 0.019F, darkWood)},
                         sides);
            shapes::block(b, Vec3{0.0F, 0.425F, 0.0F}, Vec3{0.022F, 0.035F, 0.018F}, kIron);
            shapes::block(b, Vec3{0.066F, 0.420F, 0.0F}, Vec3{0.045F, 0.055F, 0.006F}, kSteel);
            if (!far) {
                shapes::block(b, Vec3{0.112F, 0.420F, 0.0F}, Vec3{0.004F, 0.058F, 0.0035F}, edge);
                shapes::block(b, Vec3{-0.032F, 0.425F, 0.0F}, Vec3{0.012F, 0.022F, 0.016F}, kIron);
            }
            return;
        }
        case GearProp::Mace: {
            Builder b = haftAt(parts, FigureBone::HandR, from(hang, 0.06F), hang, 0.57F, &hangEdge);
            shapes::loft(b,
                         {ring(0.0F, 0.016F, 0.016F, kIron), ring(0.014F, 0.019F, 0.019F, kIron),
                          ring(0.014F, 0.016F, 0.016F, wrap), ring(0.15F, 0.016F, 0.016F, wrap),
                          ring(0.15F, 0.015F, 0.015F, kWood), ring(0.42F, 0.017F, 0.017F, kWood)},
                         sides);
            shapes::loft(b,
                         {ring(0.42F, 0.020F, 0.020F, kIron), ring(0.44F, 0.034F, 0.034F, kIron),
                          ring(0.52F, 0.038F, 0.038F, kIron), ring(0.55F, 0.020F, 0.020F, kIron),
                          ring(0.57F, 0.010F, 0.010F, kIron)},
                         8);
            // Four flanges WELDED to the head: each a tapered plate rooted
            // inside the head and standing out of it, tallest at its middle.
            for (const float sgn : {-1.0F, 1.0F}) {
                shapes::wedge(b, Vec3{sgn * 0.040F, 0.462F, 0.0F}, Vec3{0.020F, 0.030F, 0.0045F}, 0.016F, 0.0045F, 0.0F,
                              shapes::shaded(kIron, 0.9F));
                shapes::wedge(b, Vec3{0.0F, 0.462F, sgn * 0.040F}, Vec3{0.0045F, 0.030F, 0.020F}, 0.0045F, 0.016F, 0.0F,
                              shapes::shaded(kIron, 0.9F));
                if (!far) {
                    shapes::wedge(b, Vec3{sgn * 0.038F, 0.517F, 0.0F}, Vec3{0.018F, 0.025F, 0.0045F}, 0.008F, 0.0045F,
                                  0.0F, shapes::shaded(kIron, 0.9F));
                    shapes::wedge(b, Vec3{0.0F, 0.517F, sgn * 0.038F}, Vec3{0.0045F, 0.025F, 0.018F}, 0.0045F, 0.008F,
                                  0.0F, shapes::shaded(kIron, 0.9F));
                }
            }
            return;
        }
        case GearProp::Maul: {
            // Across the body in both fists, the head up by the left shoulder.
            Builder b = haftAt(parts, FigureBone::HandR, from(carry, 0.08F), carry, 0.86F, &carryEdge);
            shapes::loft(b,
                         {ring(0.0F, 0.020F, 0.020F, kIron), ring(0.02F, 0.021F, 0.021F, kWood),
                          ring(0.74F, 0.024F, 0.024F, kWood)},
                         sides);
            shapes::block(b, Vec3{0.0F, 0.800F, 0.0F}, Vec3{0.130F, 0.065F, 0.065F}, kIron);
            if (!far) {
                for (const float sgn : {-1.0F, 1.0F}) {
                    shapes::block(b, Vec3{sgn * 0.128F, 0.800F, 0.0F}, Vec3{0.008F, 0.070F, 0.070F},
                                  shapes::shaded(kIron, 0.85F));
                }
            }
            return;
        }
        case GearProp::BoardingAxe: {
            // The same carry: a bearded blade to the front, a spike behind.
            Builder b = haftAt(parts, FigureBone::HandR, from(carry, 0.08F), carry, 0.88F, &carryEdge);
            shapes::loft(b,
                         {ring(0.0F, 0.018F, 0.018F, kIron), ring(0.02F, 0.019F, 0.019F, kWood),
                          ring(0.84F, 0.021F, 0.021F, kWood), ring(0.88F, 0.020F, 0.020F, darkWood)},
                         sides);
            // THE HEAD: an iron eye round the haft; a bearded blade out of
            // it to the front, narrow at the eye, its edge long and dropping
            // well below the eye; a square spike behind.
            shapes::loft(b,
                         {ring(0.755F, 0.026F, 0.024F, kIron), ring(0.765F, 0.030F, 0.027F, kIron),
                          ring(0.835F, 0.030F, 0.027F, kIron), ring(0.845F, 0.026F, 0.024F, kIron)},
                         8);
            {
                const Vec3 blade8[8] = {{0.026F, 0.772F, -0.008F}, {0.150F, 0.680F, -0.0025F},
                                        {0.150F, 0.680F, 0.0025F},  {0.026F, 0.772F, 0.008F},
                                        {0.026F, 0.828F, -0.008F}, {0.150F, 0.850F, -0.0025F},
                                        {0.150F, 0.850F, 0.0025F},  {0.026F, 0.828F, 0.008F}};
                hexAt(b, blade8, kSteel);
                const Vec3 edge8[8] = {{0.146F, 0.682F, -0.0030F}, {0.162F, 0.676F, -0.0012F},
                                       {0.162F, 0.676F, 0.0012F},  {0.146F, 0.682F, 0.0030F},
                                       {0.146F, 0.848F, -0.0030F}, {0.162F, 0.856F, -0.0012F},
                                       {0.162F, 0.856F, 0.0012F},  {0.146F, 0.848F, 0.0030F}};
                hexAt(b, edge8, edge);
                const Vec3 spike8[8] = {{-0.090F, 0.797F, -0.003F}, {-0.026F, 0.786F, -0.010F},
                                        {-0.026F, 0.786F, 0.010F},  {-0.090F, 0.797F, 0.003F},
                                        {-0.090F, 0.803F, -0.003F}, {-0.026F, 0.814F, -0.010F},
                                        {-0.026F, 0.814F, 0.010F},  {-0.090F, 0.803F, 0.003F}};
                hexAt(b, spike8, kIron);
            }
            return;
        }
    }
}

/// THE SHIELD ON THE LEFT ARM: a round shield strapped along the forearm, a
/// buckler gripped in the fist, both authored as the stance carries them
/// (the held rotations): the round one with the forearm across the belly
/// behind it, its face to the front and a little out, the planks upright; the
/// buckler square in front of the fist by the left hip. The boss stands off
/// the painted face and the plank seams cross it. (At rest -- the far kit --
/// the arm hangs and the shield hangs on it at the body's side.)
void buildShield(const Parts& parts, const Dims& d, GearShield shield, int /*sides: always twenty*/, bool far) {
    if (shield == GearShield::None) {
        return;
    }
    const bool round = shield == GearShield::RoundShield;
    const float r = round ? 0.27F : 0.15F;
    const float* held = round ? kHeldShield : kHeldBuckler;
    const Vec3 up{0.0F, 1.0F, 0.0F};
    // The face's outward normal in the world, its centre off the bone's joint
    // in the world, both put into the bone's rest frame.
    Vec3 normal{};
    Vec3 offset{};
    Vec3 joint{};
    if (round) {
        // The forearm runs down the bone's -Y; the face is the forward
        // square to it, the centre a hand's breadth along the forearm from
        // the elbow, stood off it, and a little below it.
        const Vec3 fore{-held[1], -held[4], -held[7]};
        normal = squareTo(unitOf(Vec3{-0.30F, 0.0F, -1.0F}), fore);
        const Vec3 below = squareTo(up, normal);
        // Centred near the elbow, so the fist on the far grip shows at the
        // rim: the arm is seen to hold it.
        offset = plus(plus(Vec3{fore.x * 0.05F, fore.y * 0.05F, fore.z * 0.05F}, normal, 0.090F), below, -0.035F);
        joint = Vec3{-d.shoulderX, kElbowY, 0.0F};
    } else {
        // Held by its grip in the closed fingers, the face square ahead.
        normal = unitOf(Vec3{-0.25F, 0.0F, -0.97F});
        const Vec3 fist{held[1] * -0.105F + held[2] * -0.006F, held[4] * -0.105F + held[5] * -0.006F,
                        held[7] * -0.105F + held[8] * -0.006F};
        offset = plus(fist, normal, 0.045F);
        joint = Vec3{-d.shoulderX, kWristY, 0.0F};
    }
    const Vec3 c = plus(joint, intoRest(held, offset));
    const Vec3 axis = intoRest(held, normal);
    // Local X level across the face in the world, so local Z -- the planks'
    // run -- is upright.
    const Vec3 across = intoRest(held, unitOf(Vec3{up.y * normal.z - up.z * normal.y, up.z * normal.x - up.x * normal.z,
                                                   up.x * normal.y - up.y * normal.x}));
    const Vec3 ref{axis.y * across.z - axis.z * across.y, axis.z * across.x - axis.x * across.z,
                   axis.x * across.y - axis.y * across.x};
    const float back = round ? 0.022F : 0.012F;
    const Vec3 origin = plus(c, axis, -back);
    const Vec3 end = plus(c, axis, 0.040F);
    Builder b = parts.at(round ? FigureBone::ForearmL : FigureBone::HandL);
    float unused = 0.0F;
    b.xf = shapes::alongAxis(origin, end, ref, unused);
    // THE ONE LOOK, shared with the first-person shield: sixteen-sided and
    // round, a dark iron rim standing proud of the face, the face oak planks
    // (the buckler's all iron), a domed iron boss. Every broad face is FLAT
    // with its own vertices -- the old face shared its edge vertices with the
    // bevel and the boss, and the smoothed normals lit it in a radial bloom.
    const Rgba8 rim = round ? kShieldRim : shapes::shaded(kShieldRim, 0.92F);
    const Rgba8 face = round ? kShieldOak : kBucklerIron;
    const Rgba8 boss = kShieldBoss;
    // The back (the arm's side), the rim round the edge with its lip, the
    // outer face, the boss's flange and its dome: the first-person lathe's
    // own profile, every broad face flat with its own vertices.
    flatRound(b, 0.000F, 0.0F, r * 0.93F, shapes::shaded(face, 0.72F), false);
    bandRound(b, {ring(0.000F, r * 0.93F, r * 0.93F, rim), ring(0.004F, r, r, rim), ring(0.024F, r, r, rim),
                  ring(0.030F, r * 0.93F, r * 0.93F, shapes::shaded(rim, 0.9F))});
    flatRound(b, 0.030F, r * 0.32F, r * 0.93F, shapes::shaded(face, 0.95F), true);
    if (round && !far) {
        // The planks' seams, upright; the middle one stops at the boss.
        const Rgba8 seam = shapes::shaded(kShieldOak, 0.56F);
        for (const float k : {-0.667F, -0.333F, 0.333F, 0.667F}) {
            const float x = k * r;
            const float chord = std::sqrt(std::max(0.0F, r * r * 0.86F - x * x));
            shapes::block(b, Vec3{x, 0.0306F, 0.0F}, Vec3{0.004F, 0.0008F, chord}, seam);
        }
        const float half = (r * 0.927F - r * 0.32F) * 0.5F;
        for (const float sz : {-1.0F, 1.0F}) {
            shapes::block(b, Vec3{0.0F, 0.0306F, sz * (r * 0.32F + half)}, Vec3{0.004F, 0.0008F, half}, seam);
        }
    }
    bandRound(b, {ring(0.030F, r * 0.32F, r * 0.32F, shapes::shaded(boss, 0.85F)),
                  ring(0.040F, r * 0.32F, r * 0.32F, shapes::shaded(boss, 0.85F))});
    flatRound(b, 0.040F, r * 0.27F, r * 0.32F, shapes::shaded(boss, 0.85F), true);
    bandRound(b, {ring(0.040F, r * 0.27F, r * 0.27F, boss), ring(0.046F, r * 0.27F, r * 0.27F, boss),
                  ring(0.068F, r * 0.22F, r * 0.22F, boss),
                  ring(0.084F, r * 0.12F, r * 0.12F, shapes::shaded(boss, 1.05F)),
                  ring(0.089F, r * 0.02F, r * 0.02F, shapes::shaded(boss, 1.08F))});
    flatRound(b, 0.089F, 0.0F, r * 0.02F, shapes::shaded(boss, 1.08F), true);
    if (!far) {
        // The straps (or the buckler's grip) from the arm to the back.
        if (round) {
            for (const float z : {-0.05F, 0.05F}) {
                shapes::block(b, Vec3{0.0F, -0.030F, z}, Vec3{0.075F, 0.030F, 0.012F}, kLeather);
            }
        } else {
            shapes::block(b, Vec3{0.0F, -0.022F, 0.0F}, Vec3{0.030F, 0.020F, 0.012F}, kLeather);
        }
    }
}

}  // namespace

MeshData buildFigureKit(const ActorLook& look, const GearLook& gear, bool far) {
    MeshData mesh;
    mesh.id = figureKitMeshId(look, gear, far);
    mesh.version = 1;
    if (!gear.hasKit()) {
        return mesh;
    }
    const int bs = far ? 6 : 8;
    const int ls = far ? 4 : 6;
    const Dims d = dimsOf(look);
    const Parts parts{mesh};
    switch (gear.body) {
        case GearBody::Gambeson:
        case GearBody::Brigandine:
            buildJack(parts, look, d, gear.body, bs, far);
            buildSleeves(parts, look, d, gear.body, ls, far);
            break;
        case GearBody::None:
        case GearBody::Coat:
            break;
    }
    switch (gear.hands) {
        case GearHands::WorkGloves:
        case GearHands::Gauntlets:
            buildGloves(parts, d, gear.hands, ls, far);
            break;
        case GearHands::None:
            break;
    }
    switch (gear.feet) {
        case GearFeet::Boots:
        case GearFeet::HobnailBoots:
            buildBoots(parts, d, gear.feet, ls, far);
            break;
        case GearFeet::None:
            break;
    }
    buildProp(parts, d, gear.prop, ls, far);
    buildShield(parts, d, gear.shield, bs, far);

    fillNormals(mesh);
    if (far) {
        mesh.bones.clear();
        return mesh;
    }
    const auto rest = figureRestJoints(look);
    mesh.boneRest.reserve(rest.size() * 3);
    for (const Vec3& v : rest) {
        mesh.boneRest.push_back(v.x);
        mesh.boneRest.push_back(v.y);
        mesh.boneRest.push_back(v.z);
    }
    return mesh;
}

void putFigureKit(SceneDescription& scene, const ActorLook& look, const GearLook& gear, bool far) {
    if (!gear.hasKit()) {
        return;
    }
    const std::uint32_t id = figureKitMeshId(look, gear, far);
    const MeshData* present = scene.findMesh(id);
    if (present != nullptr && present->version == 1) {
        return;
    }
    scene.putMesh(buildFigureKit(look, gear, far));
}

// ---------------------------------------------------------------------------
// THE ANIMATION
// ---------------------------------------------------------------------------

namespace {

struct Local {
    float pitch = 0.0F;
    float yaw = 0.0F;
    float roll = 0.0F;
};

struct Angles {
    std::array<Local, kFigureBoneCount> j{};
    Vec3 root{};
};

[[nodiscard]] Local& at(Angles& a, FigureBone b) noexcept { return a.j[static_cast<std::size_t>(b)]; }

[[nodiscard]] float smooth01(float x) noexcept {
    const float t = std::clamp(x, 0.0F, 1.0F);
    return t * t * (3.0F - 2.0F * t);
}

[[nodiscard]] float lerpf(float a, float b, float t) noexcept { return a + (b - a) * t; }

[[nodiscard]] Angles lerpAngles(const Angles& a, const Angles& b, float t) noexcept {
    Angles out;
    for (std::size_t i = 0; i < kFigureBoneCount; ++i) {
        out.j[i].pitch = lerpf(a.j[i].pitch, b.j[i].pitch, t);
        out.j[i].yaw = lerpf(a.j[i].yaw, b.j[i].yaw, t);
        out.j[i].roll = lerpf(a.j[i].roll, b.j[i].roll, t);
    }
    out.root = Vec3{lerpf(a.root.x, b.root.x, t), lerpf(a.root.y, b.root.y, t), lerpf(a.root.z, b.root.z, t)};
    return out;
}

/// Standing, breathing, looking about a little. `t` is the loop's phase.
[[nodiscard]] Angles idleAngles(float t) noexcept {
    Angles a;
    const float b = std::sin(kTwoPi * t * 4.0F);
    const float look = std::sin(kTwoPi * t);
    at(a, FigureBone::Torso).pitch = -0.012F * b;
    at(a, FigureBone::Head).yaw = 0.14F * look;
    at(a, FigureBone::Head).pitch = 0.025F * std::sin(kTwoPi * t * 2.0F + 1.0F) + 0.012F * b;
    at(a, FigureBone::Pelvis).roll = 0.018F * std::sin(kTwoPi * t * 0.5F);
    // The arms hang RELAXED, not held out: the upper arm all but plumb from
    // the shoulder, the elbow soft and the forearm turned in so the hand
    // falls by the front of the thigh, the palm to the leg. (Rolled out and
    // straight, the old idle stood a street of mannequins in an A.)
    at(a, FigureBone::UpperArmL).roll = -0.035F - 0.008F * b;
    at(a, FigureBone::UpperArmR).roll = 0.035F + 0.008F * b;
    at(a, FigureBone::UpperArmL).pitch = 0.03F;
    at(a, FigureBone::UpperArmR).pitch = 0.03F;
    at(a, FigureBone::ForearmL).pitch = 0.30F;
    at(a, FigureBone::ForearmR).pitch = 0.30F;
    at(a, FigureBone::ForearmL).roll = 0.07F;
    at(a, FigureBone::ForearmR).roll = -0.07F;
    at(a, FigureBone::HandL).pitch = 0.10F;
    at(a, FigureBone::HandR).pitch = 0.10F;
    at(a, FigureBone::HandL).yaw = 0.70F;
    at(a, FigureBone::HandR).yaw = -0.70F;
    at(a, FigureBone::ThighL).pitch = 0.02F;
    at(a, FigureBone::ThighR).pitch = -0.02F;
    return a;
}

[[nodiscard]] Angles walkAngles(float t, float stride) noexcept {
    Angles a;
    const float s = std::sin(kTwoPi * t);
    const float c = std::cos(kTwoPi * t);
    const float legAmp = 0.44F * stride;
    at(a, FigureBone::ThighL).pitch = legAmp * s;
    at(a, FigureBone::ThighR).pitch = -legAmp * s;
    at(a, FigureBone::ShinL).pitch = -(0.08F + 0.80F * stride * std::max(0.0F, c));
    at(a, FigureBone::ShinR).pitch = -(0.08F + 0.80F * stride * std::max(0.0F, -c));
    at(a, FigureBone::FootL).pitch = -0.7F * (at(a, FigureBone::ThighL).pitch + at(a, FigureBone::ShinL).pitch);
    at(a, FigureBone::FootR).pitch = -0.7F * (at(a, FigureBone::ThighR).pitch + at(a, FigureBone::ShinR).pitch);
    at(a, FigureBone::UpperArmL).pitch = -0.42F * s * stride;
    at(a, FigureBone::UpperArmR).pitch = 0.42F * s * stride;
    at(a, FigureBone::UpperArmL).roll = -0.06F;
    at(a, FigureBone::UpperArmR).roll = 0.06F;
    at(a, FigureBone::ForearmL).pitch = 0.20F + 0.30F * std::max(0.0F, -s);
    at(a, FigureBone::ForearmR).pitch = 0.20F + 0.30F * std::max(0.0F, s);
    at(a, FigureBone::HandL).pitch = 0.08F;
    at(a, FigureBone::HandR).pitch = 0.08F;
    at(a, FigureBone::Torso).yaw = 0.10F * s;
    at(a, FigureBone::Pelvis).yaw = -0.08F * s;
    at(a, FigureBone::Head).yaw = -0.02F * s;
    at(a, FigureBone::Torso).pitch = -0.04F;
    at(a, FigureBone::Head).pitch = 0.04F;
    at(a, FigureBone::Pelvis).roll = 0.025F * c;
    a.root.y = -0.075F * stride * s * s;
    return a;
}

struct ArmSet {
    Local upper;
    Local fore;
    Local hand;
};

void setArm(Angles& a, bool right, const ArmSet& s) noexcept {
    at(a, right ? FigureBone::UpperArmR : FigureBone::UpperArmL) = s.upper;
    at(a, right ? FigureBone::ForearmR : FigureBone::ForearmL) = s.fore;
    at(a, right ? FigureBone::HandR : FigureBone::HandL) = s.hand;
}

/// The other side's arm, mirrored across the body: pitch kept, yaw and roll
/// turned the other way.
[[nodiscard]] Local mirrored(const Local& l) noexcept {
    Local m = l;
    m.yaw = -l.yaw;
    m.roll = -l.roll;
    return m;
}

/// THE FIGHTER'S ARMS, as a boxer holds them: the elbows down by the ribs
/// and outside them, the forearms up, the fists together in front of the
/// chin. (The old guard rolled the upper arms IN, which buried them in the
/// chest and threw the up-turned forearms OUT beside the head: a pair of
/// fists floating by the ears with nothing joining them to the shoulders.)
/// Authored for the LEFT arm; the right is its mirror.
constexpr ArmSet kGuardLeft{{0.63F, -0.40F, -0.16F}, {1.83F, -0.12F, 0.05F}, {0.0F, 0.0F, 0.0F}};
/// The block: the same, higher and tighter, the fists before the brow.
constexpr ArmSet kBlockLeft{{0.81F, -0.30F, -0.17F}, {1.68F, -0.30F, 0.31F}, {0.0F, 0.0F, 0.0F}};
/// The striking arm, authored for the RIGHT: drawn back with the fist by the
/// cheek, then out straight to the middle at the chin's height.
constexpr ArmSet kWindRight{{-0.04F, 0.24F, 0.07F}, {2.56F, 0.55F, -0.18F}, {0.0F, 0.0F, 0.0F}};
constexpr ArmSet kStrikeRight{{1.34F, 0.26F, -0.27F}, {0.15F, 0.01F, -0.07F}, {0.0F, 0.0F, 0.0F}};

[[nodiscard]] ArmSet mirroredArm(const ArmSet& s) noexcept {
    return ArmSet{mirrored(s.upper), mirrored(s.fore), mirrored(s.hand)};
}

[[nodiscard]] Local lerpLocal(const Local& a, const Local& b, float t) noexcept {
    return Local{lerpf(a.pitch, b.pitch, t), lerpf(a.yaw, b.yaw, t), lerpf(a.roll, b.roll, t)};
}

[[nodiscard]] ArmSet lerpArm(const ArmSet& a, const ArmSet& b, float t) noexcept {
    return ArmSet{lerpLocal(a.upper, b.upper, t), lerpLocal(a.fore, b.fore, t), lerpLocal(a.hand, b.hand, t)};
}

/// One punch, `side` +1 for the right hand and -1 for the left, looping: the
/// wind-up, the strike, the hold, the return to guard. The arm is one chain
/// throughout -- shoulder, elbow, fist -- moved between three held shapes.
[[nodiscard]] Angles punchAngles(float t, float side) noexcept {
    Angles a;
    float wind = 0.0F;
    float ext = 0.0F;
    if (t < 0.30F) {
        wind = smooth01(t / 0.30F);
    } else if (t < 0.42F) {
        const float k = smooth01((t - 0.30F) / 0.12F);
        wind = 1.0F - k;
        ext = k;
    } else if (t < 0.55F) {
        ext = 1.0F;
    } else {
        ext = 1.0F - smooth01((t - 0.55F) / 0.45F);
    }
    const bool right = side > 0.0F;
    const ArmSet guardRight = mirroredArm(kGuardLeft);
    // The striking arm: guard -> drawn back -> out, all on the right's
    // shapes, mirrored for a left.
    ArmSet strike = lerpArm(guardRight, kWindRight, wind);
    strike = lerpArm(strike, kStrikeRight, ext);
    setArm(a, right, right ? strike : mirroredArm(strike));
    // The other arm keeps its guard.
    setArm(a, !right, right ? kGuardLeft : guardRight);
    at(a, FigureBone::Torso).yaw = side * (0.35F * ext - 0.22F * wind);
    at(a, FigureBone::Pelvis).yaw = side * (0.18F * ext - 0.08F * wind);
    at(a, FigureBone::Head).yaw = -side * (0.22F * ext - 0.12F * wind);
    at(a, FigureBone::Torso).pitch = -0.10F;
    at(a, FigureBone::Head).pitch = 0.10F;
    // The stance: the off foot forward, knees soft.
    at(a, FigureBone::ThighL).pitch = side > 0.0F ? 0.28F : -0.22F;
    at(a, FigureBone::ThighR).pitch = side > 0.0F ? -0.22F : 0.28F;
    at(a, FigureBone::ShinL).pitch = -0.22F;
    at(a, FigureBone::ShinR).pitch = -0.22F;
    at(a, FigureBone::FootL).pitch = -0.04F;
    at(a, FigureBone::FootR).pitch = -0.04F;
    a.root.y = -0.045F;
    return a;
}

[[nodiscard]] Angles blockAngles(float t) noexcept {
    Angles a;
    const float tremor = 0.02F * std::sin(kTwoPi * t * 3.0F);
    setArm(a, false, kBlockLeft);
    setArm(a, true, mirroredArm(kBlockLeft));
    at(a, FigureBone::UpperArmL).pitch += tremor;
    at(a, FigureBone::UpperArmR).pitch -= tremor;
    at(a, FigureBone::Torso).pitch = -0.16F;
    at(a, FigureBone::Head).pitch = 0.14F;
    at(a, FigureBone::ThighL).pitch = 0.20F;
    at(a, FigureBone::ThighR).pitch = -0.16F;
    at(a, FigureBone::ShinL).pitch = -0.20F;
    at(a, FigureBone::ShinR).pitch = -0.20F;
    a.root.y = -0.04F;
    return a;
}

/// The conversation: the head nods and turns, the right hand talks, the left
/// rests and lifts now and then.
[[nodiscard]] Angles talkAngles(float t) noexcept {
    Angles a = idleAngles(t);
    const float g1 = std::sin(kTwoPi * t * 3.0F);
    const float g2 = std::sin(kTwoPi * t * 3.0F + 0.9F);
    const float slow = std::sin(kTwoPi * t);
    at(a, FigureBone::Head).yaw = 0.10F * slow;
    at(a, FigureBone::Head).pitch = 0.05F * std::sin(kTwoPi * t * 6.0F);
    at(a, FigureBone::Torso).pitch = -0.03F;
    at(a, FigureBone::Torso).yaw = -0.05F * slow;
    at(a, FigureBone::UpperArmR).pitch = 0.58F + 0.12F * g1;
    at(a, FigureBone::UpperArmR).roll = 0.16F + 0.05F * g2;
    at(a, FigureBone::ForearmR).pitch = 1.10F + 0.35F * g2;
    at(a, FigureBone::HandR).pitch = 0.20F * g1;
    at(a, FigureBone::HandR).roll = 0.15F * g2;
    const float lift = std::max(0.0F, std::sin(kTwoPi * t * 2.0F - 1.2F));
    at(a, FigureBone::UpperArmL).pitch = 0.10F + 0.40F * lift;
    at(a, FigureBone::ForearmL).pitch = 0.45F + 0.70F * lift;
    return a;
}

/// THE FLINCH: struck, the head snaps back, the shoulders turn off the
/// blow, the guard is thrown open and the knees give -- held a moment, so a
/// frame caught on the step he is hit shows it -- then he gathers himself.
[[nodiscard]] Angles hitAngles(float u) noexcept {
    Angles a = idleAngles(0.0F);
    const float r = smooth01(u / 0.12F) * (1.0F - smooth01((u - 0.55F) / 0.45F));
    at(a, FigureBone::Torso).pitch = 0.42F * r;
    at(a, FigureBone::Torso).yaw = -0.40F * r;
    at(a, FigureBone::Torso).roll = 0.10F * r;
    at(a, FigureBone::Head).pitch = 0.70F * r;
    at(a, FigureBone::Head).yaw = 0.25F * r;
    at(a, FigureBone::Head).roll = -0.12F * r;
    at(a, FigureBone::Pelvis).pitch = -0.12F * r;
    // The guard breaks: the right arm flung out and back, the left thrown up.
    at(a, FigureBone::UpperArmR).pitch = -0.45F * r;
    at(a, FigureBone::UpperArmR).roll = 0.035F + 0.85F * r;
    at(a, FigureBone::ForearmR).pitch = 0.30F + 0.50F * r;
    at(a, FigureBone::UpperArmL).pitch = 0.55F * r;
    at(a, FigureBone::UpperArmL).roll = -0.035F - 0.55F * r;
    at(a, FigureBone::ForearmL).pitch = 0.30F + 0.90F * r;
    at(a, FigureBone::HandL).pitch = 0.10F - 0.30F * r;
    at(a, FigureBone::HandR).pitch = 0.10F - 0.30F * r;
    at(a, FigureBone::ThighL).pitch = 0.12F * r;
    at(a, FigureBone::ThighR).pitch = 0.12F * r;
    at(a, FigureBone::ShinL).pitch = -0.25F * r;
    at(a, FigureBone::ShinR).pitch = -0.25F * r;
    at(a, FigureBone::FootL).pitch = 0.13F * r;
    at(a, FigureBone::FootR).pitch = 0.13F * r;
    a.root.z = 0.10F * r;
    a.root.y = -0.03F * r;
    return a;
}

/// Where a body struck down ends: sitting on the floor, dazed, forward over
/// its knees. What the ward's floored bodies are drawn in.
[[nodiscard]] Angles recoverFinal() noexcept {
    Angles a;
    // Legs out along the floor, knees soft, the torso slumped over them.
    at(a, FigureBone::ThighL).pitch = 1.50F;
    at(a, FigureBone::ThighR).pitch = 1.50F;
    at(a, FigureBone::ThighL).roll = -0.12F;
    at(a, FigureBone::ThighR).roll = 0.12F;
    at(a, FigureBone::ShinL).pitch = 0.04F;
    at(a, FigureBone::ShinR).pitch = 0.04F;
    at(a, FigureBone::FootL).pitch = -1.40F;
    at(a, FigureBone::FootR).pitch = -1.40F;
    at(a, FigureBone::Torso).pitch = -0.42F;
    at(a, FigureBone::Head).pitch = -0.30F;
    at(a, FigureBone::UpperArmL).pitch = 0.55F;
    at(a, FigureBone::UpperArmR).pitch = 0.55F;
    at(a, FigureBone::UpperArmL).roll = -0.12F;
    at(a, FigureBone::UpperArmR).roll = 0.12F;
    at(a, FigureBone::ForearmL).pitch = 0.7F;
    at(a, FigureBone::ForearmR).pitch = 0.7F;
    a.root.y = -(kHipY - 0.14F);
    return a;
}

/// Where a body slain ends: flat on its back, the arms out, the head turned.
[[nodiscard]] Angles deathFinal() noexcept {
    Angles a;
    at(a, FigureBone::Pelvis).pitch = 1.5708F;
    at(a, FigureBone::Head).yaw = 0.45F;
    at(a, FigureBone::Head).pitch = -0.10F;
    at(a, FigureBone::UpperArmL).roll = -0.55F;
    at(a, FigureBone::UpperArmR).roll = 0.55F;
    at(a, FigureBone::UpperArmL).pitch = 0.25F;
    at(a, FigureBone::UpperArmR).pitch = 0.25F;
    at(a, FigureBone::ForearmL).pitch = 0.25F;
    at(a, FigureBone::ForearmR).pitch = 0.25F;
    at(a, FigureBone::ThighL).roll = -0.10F;
    at(a, FigureBone::ThighR).roll = 0.10F;
    at(a, FigureBone::FootL).pitch = -0.2F;
    at(a, FigureBone::FootR).pitch = -0.2F;
    a.root.y = -(kHipY - 0.115F);
    return a;
}

/// THE STANCE ARMS: shoulder, elbow and wrist of an arm that is holding
/// something. The kit's held rotations (kHeld*, the kit section above) are
/// these arms' world rotations with the torso square; a change here is a
/// change there, and test_gear_look's posed checks say which one drifted.
/// A one-hander at a LOOSE LOW READY: the elbow bent by the hip, the forearm
/// forward and a touch in, the wrist easy, the weapon forward and down.
constexpr ArmSet kOneHandArm{{0.12F, 0.0F, 0.05F}, {0.78F, 0.25F, 0.0F}, {-0.30F, -0.45F, 0.0F}};
/// A boat hook stood like a staff: the hand by the hip, a little forward.
constexpr ArmSet kStaffArm{{0.08F, 0.0F, 0.07F}, {0.50F, 0.10F, 0.0F}, {-0.40F, -0.50F, 0.0F}};
/// A two-hander ACROSS THE BODY: the right fist low by the right hip on the
/// butt of the haft, the left higher up it in front of the left breast, the
/// head up by the left shoulder.
constexpr ArmSet kTwoHandRight{{0.07F, 0.01F, 0.03F}, {0.70F, 0.27F, -0.23F}, {-0.20F, -1.00F, 0.0F}};
constexpr ArmSet kTwoHandLeft{{0.41F, 0.30F, -0.20F}, {1.40F, -0.95F, 0.13F}, {0.07F, -0.47F, 0.0F}};
/// A round shield on the left forearm, the forearm across the belly from a
/// forward elbow, so the shield's face is to the front at the waist.
constexpr ArmSet kShieldArm{{0.29F, 0.0F, -0.08F}, {1.20F, -1.13F, 0.0F}, {0.10F, 0.30F, 0.0F}};
/// A buckler in the left fist, held by its grip in front of the left hip.
constexpr ArmSet kBucklerArm{{0.14F, 0.0F, -0.06F}, {0.80F, -0.20F, 0.0F}, {-0.15F, 0.60F, 0.0F}};

/// What the stance does to a clip's arms: the idle, the walk and the talk
/// hold the weapon and the shield where they are carried; the fight, the
/// flinch and the fall are the clip's own (the weapon rides the fist).
/// THE ARMED FIGHT, the one-hander's: the club is never held across the
/// face. In guard it is COCKED up and back beside the right shoulder, the
/// free fist up before the chin; a blow winds it further back over the
/// shoulder, brings it OVER the top, down THROUGH the man in front, and
/// FOLLOWS through low across the body before it comes back to the cock.
/// Right-arm shapes, solved to the wrist and the club's line with the torso
/// square (the club rides the hand's rest frame, kHeldOneHand).
constexpr ArmSet kClubCock{{0.11F, -0.36F, -0.18F}, {2.60F, 0.66F, -0.46F}, {0.04F, 0.0F, -0.02F}};
constexpr ArmSet kClubWind{{1.83F, -0.80F, -0.04F}, {2.60F, 0.85F, -0.61F}, {-0.32F, -0.34F, 0.90F}};
constexpr ArmSet kClubOver{{1.41F, 0.02F, 0.50F}, {2.04F, 0.08F, -0.61F}, {-0.91F, 0.54F, 0.84F}};
constexpr ArmSet kClubStrike{{1.30F, 0.37F, 0.57F}, {0.28F, -0.92F, -0.58F}, {-0.33F, 0.04F, 0.38F}};
constexpr ArmSet kClubFollow{{0.94F, 0.80F, 0.41F}, {0.18F, -0.80F, -0.36F}, {-0.59F, 0.16F, 0.20F}};

/// The left arm in a fight: the shield or the buckler where it is carried,
/// else the fist up in the guard.
void fightLeft(Angles& a, const FigureStance& stance) noexcept {
    switch (stance.guard) {
        case FigureGuard::Shield: setArm(a, false, kShieldArm); break;
        case FigureGuard::Buckler: setArm(a, false, kGuardLeft); break;
        case FigureGuard::None: setArm(a, false, kGuardLeft); break;
    }
}

/// A club blow over the punch clip's loop (`t`, 0..1): either punch clip is
/// the weapon hand's blow.
void clubBlow(Angles& a, float t) noexcept {
    struct Key {
        float at;
        const ArmSet* arm;
        float turn;
    };
    static constexpr Key kKeys[] = {{0.00F, &kClubCock, -0.10F},  {0.30F, &kClubWind, -0.38F},
                                    {0.36F, &kClubOver, -0.15F},  {0.42F, &kClubStrike, 0.32F},
                                    {0.55F, &kClubFollow, 0.42F}, {1.00F, &kClubCock, -0.10F}};
    std::size_t k = 0;
    while (k + 2 < std::size(kKeys) && t >= kKeys[k + 1].at) {
        ++k;
    }
    const Key& from = kKeys[k];
    const Key& to = kKeys[k + 1];
    const float u = smooth01((t - from.at) / (to.at - from.at));
    setArm(a, true, lerpArm(*from.arm, *to.arm, u));
    const float turn = lerpf(from.turn, to.turn, u);
    at(a, FigureBone::Torso).yaw = turn;
    at(a, FigureBone::Pelvis).yaw = 0.45F * turn;
    at(a, FigureBone::Head).yaw = -0.6F * turn;
    // The off foot forward, as a right-hander strikes.
    at(a, FigureBone::ThighL).pitch = 0.28F;
    at(a, FigureBone::ThighR).pitch = -0.22F;
}

void applyStance(Angles& a, ActorClip clip, const FigureStance& stance, float t) noexcept {
    if (stance.bare()) {
        return;
    }
    if (stance.grip == FigureGrip::OneHand &&
        (clip == ActorClip::PunchRight || clip == ActorClip::PunchLeft || clip == ActorClip::Block)) {
        if (clip == ActorClip::Block) {
            setArm(a, true, kClubCock);
        } else {
            clubBlow(a, t);
        }
        fightLeft(a, stance);
        return;
    }
    if (clip != ActorClip::Idle && clip != ActorClip::Walk && clip != ActorClip::Talk) {
        return;
    }
    const bool leftHeld = stance.grip == FigureGrip::TwoHand || stance.guard != FigureGuard::None;
    if (clip == ActorClip::Talk && stance.grip != FigureGrip::None && !leftHeld) {
        // The weapon hand stays down; the free hand does the talking.
        at(a, FigureBone::UpperArmL) = mirrored(at(a, FigureBone::UpperArmR));
        at(a, FigureBone::ForearmL) = mirrored(at(a, FigureBone::ForearmR));
        at(a, FigureBone::HandL) = mirrored(at(a, FigureBone::HandR));
    }
    switch (stance.grip) {
        case FigureGrip::OneHand: setArm(a, true, kOneHandArm); break;
        case FigureGrip::Staff: setArm(a, true, kStaffArm); break;
        case FigureGrip::TwoHand:
            setArm(a, true, kTwoHandRight);
            setArm(a, false, kTwoHandLeft);
            break;
        case FigureGrip::None: break;
    }
    switch (stance.guard) {
        case FigureGuard::Shield: setArm(a, false, kShieldArm); break;
        case FigureGuard::Buckler: setArm(a, false, kBucklerArm); break;
        case FigureGuard::None: break;
    }
    if (clip == ActorClip::Walk && (stance.grip == FigureGrip::TwoHand || stance.grip == FigureGrip::Staff)) {
        // A man walking with a maul across him, or a staff, does not twist
        // his shoulders through the stride.
        at(a, FigureBone::Torso).yaw *= 0.3F;
    }
}

[[nodiscard]] Angles anglesFor(ActorClip clip, std::uint32_t frame, float stride) noexcept {
    const std::uint32_t length = figureClipLength(clip);
    const bool oneShot = actorClipOneShot(clip);
    const std::uint32_t at = oneShot ? std::min(frame, length) : frame % length;
    const float t = static_cast<float>(at) / static_cast<float>(length);
    switch (clip) {
        case ActorClip::Walk: return walkAngles(t, stride);
        case ActorClip::PunchRight: return punchAngles(t, 1.0F);
        case ActorClip::PunchLeft: return punchAngles(t, -1.0F);
        case ActorClip::Block: return blockAngles(t);
        case ActorClip::Hit: return hitAngles(t);
        case ActorClip::Recover: return lerpAngles(idleAngles(0.0F), recoverFinal(), smooth01(t));
        case ActorClip::Death: return lerpAngles(idleAngles(0.0F), deathFinal(), smooth01(t));
        case ActorClip::Talk: return talkAngles(t);
        case ActorClip::Idle:
        default: return idleAngles(t);
    }
}

[[nodiscard]] FigurePose forward(const Vec3* rest, const Angles& a) noexcept {
    FigurePose pose;
    for (std::size_t b = 0; b < kFigureBoneCount; ++b) {
        const Local& l = a.j[b];
        const Mat3 local = shapes::euler(l.pitch, l.yaw, l.roll);
        if (b == 0) {
            pose.rotation[0] = local;
            pose.joint[0] = Vec3{rest[0].x + a.root.x, rest[0].y + a.root.y, rest[0].z + a.root.z};
            continue;
        }
        const std::size_t p = static_cast<std::size_t>(figureParentOf(static_cast<FigureBone>(b)));
        pose.rotation[b] = shapes::mul(pose.rotation[p], local);
        const Vec3 off = shapes::apply(pose.rotation[p], Vec3{rest[b].x - rest[p].x, rest[b].y - rest[p].y, rest[b].z - rest[p].z});
        pose.joint[b] = Vec3{pose.joint[p].x + off.x, pose.joint[p].y + off.y, pose.joint[p].z + off.z};
    }
    return pose;
}

}  // namespace

std::uint32_t figureClipLength(ActorClip clip) noexcept {
    switch (clip) {
        case ActorClip::Walk: return 52;
        case ActorClip::PunchLeft:
        case ActorClip::PunchRight: return 40;
        case ActorClip::Block: return 90;
        case ActorClip::Hit: return 30;
        case ActorClip::Recover: return 45;
        case ActorClip::Death: return 40;
        case ActorClip::Talk: return 150;
        case ActorClip::Idle:
        default: return 240;
    }
}

FigurePose evaluateFigurePose(const Vec3* restJoints, ActorClip clip, std::uint32_t frame) noexcept {
    const FigureStance stance = figureStanceOfFrame(frame);
    // A bare body's frame is its own, all 32 bits, as it always was.
    const std::uint32_t at = stance.bare() ? frame : frame & kFigureFrameMask;
    Angles a = anglesFor(clip, at, restJoints[kFigureBoneCount].x);
    const std::uint32_t length = figureClipLength(clip);
    const std::uint32_t inLoop = actorClipOneShot(clip) ? std::min(at, length) : at % length;
    applyStance(a, clip, stance, static_cast<float>(inLoop) / static_cast<float>(length));
    return forward(restJoints, a);
}

std::uint32_t figureArmedBlowFrame(std::int32_t windupLeft, std::int32_t tellSteps,
                                   std::int32_t stepsSinceBlow) noexcept {
    // The loop's keys (clubBlow): the cock at 0, wound back by 0.30, over
    // the top at 0.36, the strike at 0.42, followed through by 0.55, back to
    // the cock at 1.
    constexpr std::int32_t kFollowSteps = 26;
    float t = 0.0F;
    if (windupLeft > 0 && tellSteps > 0) {
        const float p = 1.0F - static_cast<float>(std::min(windupLeft, tellSteps)) / static_cast<float>(tellSteps);
        // Most of the tell drawing back; its last stretch coming over.
        t = p < 0.7F ? 0.30F * p / 0.7F : 0.30F + 0.10F * (p - 0.7F) / 0.3F;
    } else if (stepsSinceBlow >= 0 && stepsSinceBlow < kFollowSteps) {
        t = 0.42F + 0.58F * static_cast<float>(stepsSinceBlow) / static_cast<float>(kFollowSteps);
    }
    const std::uint32_t length = figureClipLength(ActorClip::PunchRight);
    const auto frame = static_cast<std::uint32_t>(t * static_cast<float>(length) + 0.5F);
    return std::min(frame, length - 1U);
}

FigurePose figureRestPose(const Vec3* restJoints) noexcept { return forward(restJoints, Angles{}); }

void skinFigure(const float* restPositions, const float* restNormals, const std::uint8_t* bones,
                std::size_t vertexCount, const Vec3* restJoints, const FigurePose& pose,
                float* positionsOut, float* normalsOut) noexcept {
    for (std::size_t v = 0; v < vertexCount; ++v) {
        const std::size_t b = std::min<std::size_t>(bones[v], kFigureBoneCount - 1);
        const Mat3& r = pose.rotation[b];
        const Vec3& rest = restJoints[b];
        const Vec3& joint = pose.joint[b];
        const float x = restPositions[v * 3] - rest.x;
        const float y = restPositions[v * 3 + 1] - rest.y;
        const float z = restPositions[v * 3 + 2] - rest.z;
        positionsOut[v * 3] = joint.x + r.m[0] * x + r.m[1] * y + r.m[2] * z;
        positionsOut[v * 3 + 1] = joint.y + r.m[3] * x + r.m[4] * y + r.m[5] * z;
        positionsOut[v * 3 + 2] = joint.z + r.m[6] * x + r.m[7] * y + r.m[8] * z;
        const float nx = restNormals[v * 3];
        const float ny = restNormals[v * 3 + 1];
        const float nz = restNormals[v * 3 + 2];
        normalsOut[v * 3] = r.m[0] * nx + r.m[1] * ny + r.m[2] * nz;
        normalsOut[v * 3 + 1] = r.m[3] * nx + r.m[4] * ny + r.m[5] * nz;
        normalsOut[v * 3 + 2] = r.m[6] * nx + r.m[7] * ny + r.m[8] * nz;
    }
}

void skinFigure(const MeshData& rest, const FigurePose& pose, std::vector<float>& positions,
                std::vector<float>& normals) {
    const std::size_t count = rest.vertexCount();
    positions.assign(count * 3, 0.0F);
    normals.assign(count * 3, 0.0F);
    if (rest.bones.size() != count || rest.boneRest.size() < (kFigureBoneCount + 1) * 3) {
        return;
    }
    std::array<Vec3, kFigureBoneCount + 1> joints{};
    for (std::size_t i = 0; i < joints.size(); ++i) {
        joints[i] = Vec3{rest.boneRest[i * 3], rest.boneRest[i * 3 + 1], rest.boneRest[i * 3 + 2]};
    }
    skinFigure(rest.positions.data(), rest.normals.data(), rest.bones.data(), count, joints.data(), pose,
               positions.data(), normals.data());
}

}  // namespace granadad::render3d
