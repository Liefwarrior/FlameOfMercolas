#include "granadad/render3d/actor_instances.hpp"

#include <algorithm>
#include <cmath>

#include "granadad/render/lighting.hpp"
#include "granadad/render3d/chunk_mesher.hpp"
#include "granadad/render/session.hpp"
#include "granadad/render/vertical.hpp"
#include "granadad/render/voxel_classify.hpp"
#include "granadad/render/scene_types.hpp"
#include "granadad/sim/human_scale.hpp"

namespace granadad::render3d {

namespace {

constexpr float kPi = 3.14159265358979323846F;
/// The reference person: kStandingHeightTilesQ8 (480 Q8) in tiles, the same
/// height figureScaleOf's default row carries.
constexpr float kPersonHeightTiles = 1.875F;

/// A placeholder's coat, trousers and skin per rig: the sprite sheet's own
/// reading of each kind (a helmet-blue Watch, white-and-red clergy, grey
/// thieves, brown beasts), so a box crowd already sorts by silhouette AND
/// colour at eight tiles. Nothing here is art; it is what stands in for it.
struct Palette {
    Rgba8 coat;
    Rgba8 legs;
    Rgba8 skin;
};

[[nodiscard]] Palette paletteOf(sim::WardType type) noexcept {
    switch (type) {
        case sim::WardType::Shopkeeper: return {{96, 64, 40, 255}, {60, 48, 40, 255}, {214, 170, 130, 255}};
        case sim::WardType::Sailor: return {{52, 72, 110, 255}, {70, 60, 50, 255}, {200, 160, 120, 255}};
        case sim::WardType::Fisher: return {{70, 90, 80, 255}, {60, 60, 50, 255}, {200, 160, 120, 255}};
        case sim::WardType::Carter: return {{110, 84, 50, 255}, {70, 56, 40, 255}, {208, 165, 125, 255}};
        case sim::WardType::MilitiaWatch: return {{40, 60, 130, 255}, {50, 50, 60, 255}, {200, 160, 120, 255}};
        case sim::WardType::Wastrel: return {{80, 76, 66, 255}, {64, 60, 54, 255}, {190, 150, 115, 255}};
        case sim::WardType::Urchin: return {{120, 90, 60, 255}, {80, 66, 50, 255}, {210, 168, 128, 255}};
        case sim::WardType::Thief: return {{72, 72, 78, 255}, {56, 56, 60, 255}, {180, 145, 110, 255}};
        case sim::WardType::PriestOfTheFlame: return {{226, 222, 210, 255}, {170, 40, 40, 255}, {214, 170, 130, 255}};
        case sim::WardType::DiscipleOfTheFlame: return {{220, 216, 204, 255}, {150, 60, 50, 255}, {214, 170, 130, 255}};
        case sim::WardType::AnimalKeeper: return {{100, 90, 60, 255}, {70, 60, 44, 255}, {204, 162, 122, 255}};
        case sim::WardType::Dog: return {{120, 92, 60, 255}, {96, 72, 48, 255}, {130, 100, 66, 255}};
        case sim::WardType::Stray: return {{104, 96, 84, 255}, {80, 74, 64, 255}, {110, 100, 88, 255}};
        case sim::WardType::Cat: return {{70, 66, 62, 255}, {60, 56, 52, 255}, {76, 72, 68, 255}};
        case sim::WardType::Mouse: return {{120, 112, 100, 255}, {110, 100, 90, 255}, {150, 130, 120, 255}};
        case sim::WardType::Serf:
        default: return {{104, 84, 60, 255}, {66, 56, 46, 255}, {204, 162, 122, 255}};
    }
}

/// Per-face shade of the placeholder: a fixed key light from above and a
/// little from the east, baked into the vertex colours (rlsw has no
/// shader). The light where the body STANDS goes into Instance::tint.
[[nodiscard]] Rgba8 shade(const Rgba8& base, float factor) noexcept {
    const auto ch = [factor](std::uint8_t c) {
        return static_cast<std::uint8_t>(std::clamp(static_cast<float>(c) * factor, 0.0F, 255.0F));
    };
    return Rgba8{ch(base.r), ch(base.g), ch(base.b), base.a};
}

void pushVertex(MeshData& mesh, const Vec3& p, const Rgba8& c) {
    mesh.positions.push_back(p.x);
    mesh.positions.push_back(p.y);
    mesh.positions.push_back(p.z);
    mesh.texcoords.push_back(0.0F);
    mesh.texcoords.push_back(0.0F);
    mesh.colours.push_back(c.r);
    mesh.colours.push_back(c.g);
    mesh.colours.push_back(c.b);
    mesh.colours.push_back(c.a);
}

/// A quad from four corners counter-clockwise as seen from outside.
void pushQuad(MeshData& mesh, const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d,
              const Rgba8& colour) {
    const auto base = static_cast<std::uint16_t>(mesh.vertexCount());
    pushVertex(mesh, a, colour);
    pushVertex(mesh, b, colour);
    pushVertex(mesh, c, colour);
    pushVertex(mesh, d, colour);
    mesh.indices.push_back(base);
    mesh.indices.push_back(static_cast<std::uint16_t>(base + 1));
    mesh.indices.push_back(static_cast<std::uint16_t>(base + 2));
    mesh.indices.push_back(base);
    mesh.indices.push_back(static_cast<std::uint16_t>(base + 2));
    mesh.indices.push_back(static_cast<std::uint16_t>(base + 3));
}

/// A closed axis-aligned box [x0,x1] x [y0,y1] x [z0,z1], six faces, the
/// starter cube's own winding, shaded top 1.0 / north-south 0.85 / east-west
/// 0.7 / bottom 0.45.
void pushBox(MeshData& mesh, float x0, float y0, float z0, float x1, float y1, float z1,
             const Rgba8& base) {
    const Vec3 p000{x0, y0, z0}, p100{x1, y0, z0}, p010{x0, y1, z0}, p110{x1, y1, z0};
    const Vec3 p001{x0, y0, z1}, p101{x1, y0, z1}, p011{x0, y1, z1}, p111{x1, y1, z1};
    pushQuad(mesh, p011, p111, p110, p010, shade(base, 1.0F));   // +Y top
    pushQuad(mesh, p000, p100, p101, p001, shade(base, 0.45F));  // -Y bottom
    pushQuad(mesh, p001, p101, p111, p011, shade(base, 0.85F));  // +Z south
    pushQuad(mesh, p100, p000, p010, p110, shade(base, 0.85F));  // -Z north
    pushQuad(mesh, p101, p100, p110, p111, shade(base, 0.72F));  // +X east
    pushQuad(mesh, p000, p001, p011, p010, shade(base, 0.62F));  // -X west
}

/// The light where a body stands, the way the pieces compute it: ambient +
/// the lamps' POOL (lighting.hpp, THE SURFACE POOL -- the same hot core and
/// long skirt the plaster and the cobbles round the body wear), clamped
/// near 1 so a figure in a lamp pool is lit rather than blown out. Folded
/// into a tint (255 = 1.0). It was the law's own raw glow, which at a tile
/// from a lantern is nine tenths of white: a body beside a lamp at night
/// drew in its full daylight coat, the critic's note on the bodies.
[[nodiscard]] Rgba8 tintFor(const render::SkyState& sky, const render::Rgb& baked,
                            const render::Rgb& dynamic) noexcept {
    // Clamped by the brightest channel (render::clampLight): the light
    // keeps its hue at saturation.
    // A model's tint is clipped at one per channel by the draw: the clamp
    // is at one, as one colour, so the hue holds in the brightest band.
    const render::Rgb light = render::clampLight(
        render::Rgb{sky.ambient.r + std::max(baked.r, dynamic.r), sky.ambient.g + std::max(baked.g, dynamic.g),
                    sky.ambient.b + std::max(baked.b, dynamic.b)},
        1.0F);
    const auto ch = [](float l) {
        return static_cast<std::uint8_t>(std::clamp(l * 255.0F, 0.0F, 255.0F));
    };
    return Rgba8{ch(light.r), ch(light.g), ch(light.b), 255};
}

/// The pool where a body stands: the field where the scene built one, the
/// law's glow shaped by pooledGlow() where it did not, and the handful of
/// live lamps under the same shape either way.
[[nodiscard]] Rgba8 bodyTint(const render::SkyState& sky, const render::LampGlow* pool,
                             const std::map<std::uint64_t, render::Rgb>* spill,
                             const render::LampGlow& glow, const std::vector<render::Lamp>& live,
                             std::int32_t x, std::int32_t y, std::int32_t z) noexcept {
    if (pool != nullptr) {
        render::Rgb baked = pool->at(x, y, z);
        // The lamps gutter with the wind; a candle behind glass does not.
        baked = render::Rgb{baked.r * sky.haloScale, baked.g * sky.haloScale, baked.b * sky.haloScale};
        render::Rgb dyn = live.empty() ? render::Rgb{} : render::dynamicPoolAt(live, x, y, z);
        dyn = render::Rgb{dyn.r * sky.haloScale, dyn.g * sky.haloScale, dyn.b * sky.haloScale};
        if (spill != nullptr && !spill->empty()) {
            const auto found = spill->find(cellKey(x, y, z));
            if (found != spill->end()) {
                baked.r += found->second.r;
                baked.g += found->second.g;
                baked.b += found->second.b;
            }
        }
        return tintFor(sky, baked, dyn);
    }
    return tintFor(sky, render::pooledGlow(glow.at(x, y, z)),
                   live.empty() ? render::Rgb{} : render::pooledGlow(render::dynamicGlowAt(live, x, y, z)));
}

/// PHASE 15 (F3): the Outfall's people are pinned, not drawn from the ward's
/// hash or a shared licensed rig -- each is who the case says he is. The ids
/// are the dungeon cast's (9101..9104) and the hung (9111..9113). Returns
/// false for anybody else.
[[nodiscard]] bool outfallLookOf(std::int32_t id, ActorLook& look) noexcept {
    const auto pin = [&look](sim::WardType type, std::uint8_t build, std::uint8_t skin, std::uint8_t hairStyle,
                             std::uint8_t hairColour, std::uint8_t coat, std::uint8_t legs, HeadGear head,
                             CoatStyle style, std::uint8_t apron) {
        look = ActorLook{};
        look.type = static_cast<std::uint8_t>(type);
        look.build = build;
        look.skin = skin;
        look.hairStyle = hairStyle;
        look.hairColour = hairColour;
        look.coatColour = coat;
        look.legColour = legs;
        look.headGear = static_cast<std::uint8_t>(head);
        look.coatStyle = static_cast<std::uint8_t>(style);
        look.apron = apron;
    };
    switch (id) {
        // A smuggler of the Cut: shirt sleeves, a knit cap, sea-grey.
        case 9101: pin(sim::WardType::Sailor, 2, 3, 1, 2, 4, 2, HeadGear::KnitCap, CoatStyle::Shirt, 0); return true;
        // The holdout: thin, bareheaded, grey hair gone wild, a coat he's
        // slept in for a month.
        case 9102: pin(sim::WardType::Wastrel, 0, 1, 3, 7, 7, 2, HeadGear::None, CoatStyle::Coat, 0); return true;
        // The Thin Fellow in Tam Sedge's skin: a Weighhouse clerk's long
        // grey coat, pale, slight, hair kept.
        case 9103: pin(sim::WardType::Thief, 0, 0, 1, 1, 0, 2, HeadGear::None, CoatStyle::Coat, 0); return true;
        // Merle: a heavy boatman, flat cap, leather apron. No Watch kettle.
        case 9104: pin(sim::WardType::Sailor, 3, 4, 0, 6, 0, 3, HeadGear::FlatCap, CoatStyle::Tunic, 1); return true;
        // The hung: a dockhand, a woman of the ward, Dray's night-watchman.
        case 9111: pin(sim::WardType::Fisher, 1, 2, 1, 2, 2, 0, HeadGear::None, CoatStyle::Shirt, 0); return true;
        case 9112:
            pin(sim::WardType::Serf, 0, 3, 2, 1, 5, 1, HeadGear::None, CoatStyle::Robe, 0);
            look.sex = 1;
            return true;
        case 9113: pin(sim::WardType::Serf, 1, 1, 1, 5, 6, 2, HeadGear::None, CoatStyle::Coat, 0); return true;
        default: return false;
    }
}

/// PHASE 6: a person is drawn as the procedural figure of their look -- the
/// rest mesh for the look's key, at the kind's height and the id's own jitter.
/// A beast keeps its box.
void dressBody(ActorInstance& body, sim::WardType type, std::int32_t id, std::string_view name) {
    if (!sim::isPerson(type)) {
        return;
    }
    const ActorLook look = actorLookFor(type, id, actorFemale(type, id, name));
    body.lookKey = look.key();
    body.instance.meshId = figureMeshId(look);
    body.instance.scale = actorInstanceScale(type) * actorHeightJitter(id);
}

[[nodiscard]] float yawOf(sim::Angle facing) noexcept {
    // BAM 0 is north, increasing clockwise (sim/angle.hpp) -- the scene's
    // own convention, so this is a scale and nothing else.
    return static_cast<float>(facing) * (2.0F * kPi / 65536.0F);
}

[[nodiscard]] float planarDistance(const render::Camera& view, float px, float py) noexcept {
    const float dx = px - view.x;
    const float dy = py - view.y;
    return std::sqrt(dx * dx + dy * dy);
}

/// PHASE 15 (F3): NO TWINS UP CLOSE. A licensed rig is one model in one coat,
/// so two townswomen of the same file in the near view read as one woman
/// stamped twice -- three in a row at the Tarwalk corner, Brann and his
/// double in the shop. Up close, where a face and a coat resolve (in the
/// eye's horizontal view and within kTwinNearEye), each file is worn ONCE:
/// the first body in emission order (the sim's own) keeps it, and every
/// later one goes back to the procedural figure of its own look, which
/// dressBody already gave it. Past that range, out of view, on the frame's
/// edge, on another floor or behind a wall (the sim's own lineOfSight),
/// nothing is touched -- a twin you can't see both halves of isn't a twin.
[[nodiscard]] bool inEyeView(const sim::TileQuery& tiles, const render::Camera& eye, std::int32_t band,
                             const Vec3& at) noexcept {
    if (std::fabs(at.y - render::bandSurface(band)) > 0.5F ||
        !tiles.lineOfSight(static_cast<std::int32_t>(std::floor(eye.x)), static_cast<std::int32_t>(std::floor(eye.y)),
                           static_cast<std::int32_t>(std::floor(at.x)), static_cast<std::int32_t>(std::floor(at.z)),
                           band)) {
        return false;
    }
    const float ex = at.x - eye.x;
    const float ey = at.z - eye.y;
    constexpr float kTwinNearEye = 10.0F;
    const float along = ex * std::sin(eye.yaw) - ey * std::cos(eye.yaw);
    const float across = ex * std::cos(eye.yaw) + ey * std::sin(eye.yaw);
    // Well inside the frame, not on its edge: a shoulder cut by the border
    // isn't a face anybody compares.
    constexpr float kTwinFrame = 0.8F;
    return along > 0.0F && along < kTwinNearEye && std::fabs(across) <= along * eye.hfovTan * kTwinFrame;
}

void uncloneNeighbours(const sim::TileQuery& tiles, const render::Camera& eye, std::int32_t band,
                       std::vector<ActorInstance>& out) {
    for (std::size_t i = 1; i < out.size(); ++i) {
        ActorInstance& later = out[i];
        if (later.rig >= kActorRigCount || !later.skinned || later.lookKey == 0U ||
            !inEyeView(tiles, eye, band, later.instance.position)) {
            continue;
        }
        for (std::size_t j = 0; j < i; ++j) {
            const ActorInstance& earlier = out[j];
            // By FILE, not rig index: a sailor, a fisher and a carter all
            // wear dockhand.glb.
            if (earlier.rig >= kActorRigCount || !earlier.skinned ||
                actorRigFile(earlier.rig) != actorRigFile(later.rig)) {
                continue;
            }
            if (std::fabs(earlier.instance.position.y - later.instance.position.y) < 1.0F &&
                inEyeView(tiles, eye, band, earlier.instance.position)) {
                later.rig = kActorRigProcedural;
                break;
            }
        }
    }
}

}  // namespace

std::string_view actorRigFile(std::uint8_t rig) noexcept {
    if (rig >= kActorRigCount) {
        return {};
    }
    // The variant looks first: no WardType has these values.
    if (rig == kActorRigTownswoman) {
        // The Generic peasant woman: the other half of the working ward.
        return "townswoman.glb";
    }
    switch (static_cast<sim::WardType>(rig)) {
        // The Knights soldier: helmet and blue. The bouncer borrows it too.
        // (knight.glb is exported and unmapped: the sim has no Watch rank.)
        case sim::WardType::MilitiaWatch:
            return "watchman.glb";
        // The FantasyHero preset: the working quay's own build.
        case sim::WardType::Sailor:
        case sim::WardType::Fisher:
        case sim::WardType::Carter:
            return "dockhand.glb";
        // The Generic prisoner: rags for the ward's poor and its thieves.
        case sim::WardType::Wastrel:
        case sim::WardType::Thief:
            return "wastrel.glb";
        // The Generic peasant: everybody else who walks on two legs. The
        // clergy too, until a robed preset is exported (none is).
        case sim::WardType::Serf:
        case sim::WardType::Shopkeeper:
        case sim::WardType::Urchin:
        case sim::WardType::PriestOfTheFlame:
        case sim::WardType::DiscipleOfTheFlame:
        case sim::WardType::AnimalKeeper:
            return "townsman.glb";
        // No beast rig has been exported; the placeholder stands.
        case sim::WardType::Dog:
        case sim::WardType::Stray:
        case sim::WardType::Cat:
        case sim::WardType::Mouse:
        default:
            return {};
    }
}

namespace {

/// The women's and the men's given names of content/raws/names/names.json
/// (the serf, shopkeeper, wastrel and disciple pools, as anybody reads
/// them), the Gull's roster and the Forty of notables.json, plus the titles
/// a notable carries that say it for them. Sorted once, searched by word.
/// A pool name that reads neither way (Wenn, Joss, the animal keepers'
/// Drover and Fodder, most wastrel nicknames) is on neither list.
constexpr std::string_view kWomensWords[] = {
    "Aldis",    "Annis",    "Berta",    "Bettrys",  "Birdie",   "Bodil",     "Brigga",   "Ceffa",
    "Cressida", "Dagny",    "Dessa",    "Ditta",    "Ebba",     "Edda",      "Elsba",    "Elspet",
    "Emmeline", "Frieda",   "Gerta",    "Grandmother", "Grette", "Haddie",   "Hedda",    "Herdis",
    "Hestia",   "Ilsa",     "Inka",     "Isolde",   "Jessa",    "Jocosa",    "Katrin",   "Kessa",
    "Lavinia",  "Lisbet",   "Mabet",    "Mag",      "Maren",    "Marta",     "Mirabel",  "Mistress",
    "Moll",     "Mother",   "Nedda",    "Nessa",    "Odalys",   "Odda",      "Odile",    "Onna",
    "Pernilla", "Petra",    "Quenna",   "Redda",    "Rilla",    "Rosamund",  "Sabeth",   "Salla",
    "Sanna",    "Sella",    "Sethra",   "Sigga",    "Tama",     "Ulla",      "Ulrika",   "Unna",
    "Ursel",    "Ursuline", "Vanna",    "Vespera",  "Vetta",    "Wendeline", "Widow",    "Willa",
    "Winnifred", "Withy",   "Yette",    "Yseult",   "Ysolt",
};
constexpr std::string_view kMensWords[] = {
    "Adric",    "Aldous",   "Ambrus",   "Ansgar",   "Arno",     "Askel",     "Askold",   "Baker",
    "Benedar",  "Berthold", "Bondsman", "Brakk",    "Bram",     "Brann",     "Bront",    "Calixt",
    "Captain",  "Carter",   "Casker",   "Caspar",   "Cathal",   "Cobb",      "Colm",     "Cooper",
    "Cort",     "Corvin",   "Crell",    "Cull",     "Cutter",   "Dain",      "Delvin",   "Demetrian",
    "Dormund",  "Dovric",   "Dray",     "Elior",    "Evrard",   "Ewald",     "Falk",     "Farold",
    "Father",   "Fenner",   "Fenwick",  "Ferrin",   "Finch",    "Fintan",    "Flint",    "Folke",
    "Foreman",  "Garrin",   "Godric",   "Goodman",  "Gorm",     "Gregor",    "Grieve",   "Haldan",
    "Halvor",   "Harl",     "Hask",     "Hobb",     "Hobbin",   "Hyacinth",  "Ingmar",   "Innocens",
    "Ivo",      "Jarrick",  "Jek",      "Jerome",   "Jorun",    "Jorvath",   "Kettil",   "Kled",
    "Kort",     "Kyrill",   "Leofric",  "Lom",      "Luff",     "Lunt",      "Mace",     "Malachy",
    "Marek",    "Master",   "Merle",    "Mordo",    "Neddry",   "Nils",      "Norrick",  "Norvin",
    "Ondrey",   "Orin",     "Osric",    "Oswin",    "Ottavan",  "Ottmar",    "Ox",       "Perrin",
    "Pettar",   "Piet",     "Pike",     "Quarrel",  "Quintus",  "Ragvald",   "Ranulf",   "Rasp",
    "Rolf",     "Sergeant", "Slavik",   "Squall",   "Stannic",  "Sten",      "Tancred",  "Tarl",
    "Tarn",     "Theodric", "Tobbin",   "Tolley",   "Tolliver", "Torvald",   "Ulf",      "Ulfric",
    "Ulwer",    "Valdo",    "Varn",     "Varric",   "Venn",     "Vess",      "Vetch",    "Vidar",
    "Vinzenz",  "Watchman", "Wick",     "Wilm",     "Wold",     "Wull",      "Yarrow",   "Yohan",
    "Yorrel",
};

[[nodiscard]] bool listed(const std::string_view* words, std::size_t count,
                          std::string_view word) noexcept {
    // Sorted in the source; a binary search per word.
    std::size_t lo = 0;
    std::size_t hi = count;
    while (lo < hi) {
        const std::size_t mid = lo + (hi - lo) / 2;
        if (words[mid] < word) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo < count && words[lo] == word;
}

}  // namespace

int actorNameSays(std::string_view name) noexcept {
    std::size_t at = 0;
    while (at < name.size()) {
        std::size_t end = name.find(' ', at);
        if (end == std::string_view::npos) {
            end = name.size();
        }
        const std::string_view word = name.substr(at, end - at);
        if (!word.empty()) {
            if (listed(kWomensWords, sizeof(kWomensWords) / sizeof(kWomensWords[0]), word)) {
                return 1;
            }
            if (listed(kMensWords, sizeof(kMensWords) / sizeof(kMensWords[0]), word)) {
                return -1;
            }
        }
        at = end + 1;
    }
    return 0;
}

std::uint8_t actorRigFor(sim::WardType type, std::int32_t actorId, std::string_view name) noexcept {
    if (!actorKindSplits(type)) {
        return actorRigOf(type);
    }
    const int says = actorNameSays(name);
    if (says > 0) {
        return kActorRigTownswoman;
    }
    if (says < 0) {
        return actorRigOf(type);
    }
    return actorRigFor(type, actorId);
}

bool actorFemale(sim::WardType type, std::int32_t actorId, std::string_view name) noexcept {
    if (!sim::isPerson(type)) {
        return false;
    }
    const int says = actorNameSays(name);
    if (says != 0) {
        return says > 0;
    }
    if (actorKindSplits(type)) {
        return (actorLookDraw(actorId) & 1U) != 0U;
    }
    switch (type) {
        case sim::WardType::Wastrel:
        case sim::WardType::Thief:
        case sim::WardType::DiscipleOfTheFlame:
            return (actorLookDraw(actorId) & 1U) != 0U;
        default:
            return false;
    }
}

float actorInstanceScale(sim::WardType type) noexcept {
    if (!sim::isPerson(type)) {
        return 1.0F;
    }
    return render::figureScaleOf(type).heightTiles / kPersonHeightTiles;
}

std::string_view actorClipName(ActorClip clip) noexcept {
    switch (clip) {
        case ActorClip::Idle: return "idle";
        case ActorClip::Walk: return "walk";
        case ActorClip::PunchLeft: return "punch_l";
        case ActorClip::PunchRight: return "punch_r";
        case ActorClip::Block: return "block";
        case ActorClip::Hit: return "hit";
        case ActorClip::Recover: return "recover";
        case ActorClip::Death: return "death";
        case ActorClip::Talk: return "talk";
    }
    return "idle";
}

ActorClip clipForActivity(sim::Activity activity, std::int32_t swingSeq) noexcept {
    switch (activity) {
        case sim::Activity::Walking:
            return ActorClip::Walk;
        case sim::Activity::Brawling:
        case sim::Activity::Ejecting:
            return (swingSeq & 1) == 0 ? ActorClip::PunchRight : ActorClip::PunchLeft;
        case sim::Activity::Downed:
            return ActorClip::Recover;
        case sim::Activity::Dead:
            return ActorClip::Death;
        case sim::Activity::Away:
        case sim::Activity::Working:
        case sim::Activity::Drinking:
        case sim::Activity::Watching:
        case sim::Activity::Warning:
        default:
            return ActorClip::Idle;
    }
}

MeshData buildActorPlaceholder(std::uint8_t kind) {
    MeshData mesh;
    mesh.id = actorRigMeshId(kind);
    mesh.version = 1;
    const auto type = static_cast<sim::WardType>(kind < kActorKindCount ? kind : 0);
    const Palette palette = paletteOf(type);
    const render::FigureScale figure = render::figureScaleOf(type);
    if (sim::isPerson(type)) {
        // The reference person, 1.875 tall; the instance scales it to the
        // type. Width is the figure table's shoulder width at that height.
        const float h = kPersonHeightTiles;
        const float w = figure.widthTiles * (kPersonHeightTiles / figure.heightTiles);
        const float legTop = h * 0.47F;
        const float torsoTop = h * 0.82F;
        const float headTop = h;
        const float depth = w * 0.5F;
        // Legs: two, so a walker has a gap of daylight between them.
        const float legW = w * 0.22F;
        pushBox(mesh, -w * 0.28F - legW * 0.5F, 0.0F, -depth * 0.4F, -w * 0.28F + legW * 0.5F,
                legTop, depth * 0.4F, palette.legs);
        pushBox(mesh, w * 0.28F - legW * 0.5F, 0.0F, -depth * 0.4F, w * 0.28F + legW * 0.5F,
                legTop, depth * 0.4F, palette.legs);
        // Torso.
        pushBox(mesh, -w * 0.5F, legTop, -depth * 0.5F, w * 0.5F, torsoTop, depth * 0.5F,
                palette.coat);
        // Head.
        const float headW = w * 0.42F;
        pushBox(mesh, -headW * 0.5F, torsoTop, -headW * 0.5F, headW * 0.5F, headTop,
                headW * 0.5F, palette.skin);
        // The nose: a block on the -Z face of the head. This is the facing
        // marker -- what a case checks sits in FRONT of the body.
        const float noseW = headW * 0.3F;
        pushBox(mesh, -noseW * 0.5F, torsoTop + (headTop - torsoTop) * 0.35F,
                -headW * 0.5F - noseW * 0.8F, noseW * 0.5F,
                torsoTop + (headTop - torsoTop) * 0.6F, -headW * 0.5F, shade(palette.skin, 0.8F));
    } else {
        // A beast: a body long along Z with the head forward (-Z), at its
        // own size (no glb to scale against).
        const float h = figure.heightTiles;
        const float length = figure.widthTiles;
        const float w = length * 0.36F;
        const float legTop = h * 0.4F;
        const float legW = w * 0.3F;
        for (const float sx : {-1.0F, 1.0F}) {
            for (const float sz : {-1.0F, 1.0F}) {
                const float cx = sx * (w * 0.5F - legW * 0.5F);
                const float cz = sz * (length * 0.32F);
                pushBox(mesh, cx - legW * 0.5F, 0.0F, cz - legW * 0.5F, cx + legW * 0.5F, legTop,
                        cz + legW * 0.5F, palette.legs);
            }
        }
        pushBox(mesh, -w * 0.5F, legTop, -length * 0.42F, w * 0.5F, h * 0.85F, length * 0.42F,
                palette.coat);
        const float headW = w * 0.8F;
        pushBox(mesh, -headW * 0.5F, h * 0.55F, -length * 0.5F - headW * 0.6F, headW * 0.5F, h,
                -length * 0.42F + headW * 0.1F, palette.skin);
    }
    return mesh;
}

void putActorFigures(SceneDescription& scene, const std::vector<ActorInstance>& actors) {
    for (const ActorInstance& body : actors) {
        if (isFigureMeshId(body.instance.meshId)) {
            const ActorLook look = ActorLook::fromKey(body.lookKey);
            const bool far = isFarFigureMeshId(body.instance.meshId);
            putFigure(scene, look, far);
            // PHASE 9: what the body wears over its clothes, only where it
            // wears anything -- a bare crowd puts exactly the meshes it did.
            if (body.gearKey != 0U) {
                putFigureKit(scene, look, GearLook::fromKey(body.gearKey), far);
            }
        }
    }
}

void dressInGear(ActorInstance& body, const ActorLook& look, const GearLook& gear, bool far) {
    const ActorLook dressed = dressedLook(look, gear);
    body.lookKey = dressed.key();
    body.gearKey = gear.key();
    body.instance.meshId = far ? figureFarMeshId(dressed) : figureMeshId(dressed);
}

bool playerFigureSpot(const sim::TileQuery& tiles, const render::Camera& eye, std::int32_t band, float& px,
                      float& py) {
    // The --sheet rows' own frame: forward is (sin yaw, -cos yaw) in tiles,
    // right is (cos yaw, sin yaw).
    const float fx = std::sin(eye.yaw);
    const float fy = -std::cos(eye.yaw);
    const float rx = std::cos(eye.yaw);
    const float ry = std::sin(eye.yaw);
    const auto tileOf = [](float v) { return static_cast<std::int32_t>(std::floor(v)); };
    const std::int32_t eyeX = tileOf(eye.x);
    const std::int32_t eyeY = tileOf(eye.y);
    // Never nearer than about three tiles: at the default ninety-degree view
    // and the eye's height, nearer puts the boots under the frame.
    constexpr float kDepths[] = {kPlayerFigureDistance, 4.0F, 4.4F, 3.2F};
    constexpr float kSides[] = {0.0F, -1.0F, 1.0F};
    for (const float side : kSides) {
        for (const float depth : kDepths) {
            const float wx = eye.x + fx * depth + rx * side;
            const float wy = eye.y + fy * depth + ry * side;
            const std::int32_t x = tileOf(wx);
            const std::int32_t y = tileOf(wy);
            if ((x == eyeX && y == eyeY) || !tiles.inBounds(x, y, band) || !tiles.standable(x, y, band) ||
                !tiles.lineOfSight(eyeX, eyeY, x, y, band)) {
                continue;
            }
            // On the ray itself (inside the standable tile), so the framing is
            // the distance asked for and not a tile-centre rounding of it.
            px = wx;
            py = wy;
            return true;
        }
    }
    return false;
}

void clearSheetStage(std::vector<ActorInstance>& actors, const render::Camera& eye, float px, float py) {
    const float lx = px - eye.x;
    const float ly = py - eye.y;
    const float reach = std::sqrt(lx * lx + ly * ly);
    const auto crowded = [&](const ActorInstance& body) {
        // Scene x is east, z is south: the tile plane's own (x, y).
        const float bx = body.instance.position.x;
        const float by = body.instance.position.z;
        const float fx = bx - px;
        const float fy = by - py;
        if (fx * fx + fy * fy < kStageFigureClear * kStageFigureClear) {
            return true;
        }
        const float ex = bx - eye.x;
        const float ey = by - eye.y;
        if (ex * ex + ey * ey < kStageEyeClear * kStageEyeClear) {
            return true;
        }
        if (reach > 0.01F) {
            const float along = (ex * lx + ey * ly) / reach;
            const float across = std::fabs(ex * ly - ey * lx) / reach;
            if (along > 0.0F && along < reach && across < kStageLane) {
                return true;
            }
        }
        return false;
    };
    actors.erase(std::remove_if(actors.begin(), actors.end(), crowded), actors.end());
}

ActorInstance playerFigureInstance(const render::Camera& eye, float px, float py, float surfaceY,
                                   const GearLook& gear, float orbitDegrees) {
    ActorInstance body;
    body.rig = kActorRigProcedural;
    body.instance.position = toScene(px, py, surfaceY);
    // Facing the eye -- the yaw whose forward (sin, -cos) runs to it -- and
    // turned to its own right by the three-quarter, the shield arm forward.
    // An orbit of the eye round him is the figure turned back by as much.
    body.instance.yaw = std::atan2(eye.x - px, -(eye.y - py)) + kPlayerFigureThreeQuarter -
                        orbitDegrees * (3.14159265F / 180.0F);
    body.instance.scale = actorInstanceScale(sim::WardType::Sailor);
    body.instance.tint = Rgba8{255, 255, 255, 255};
    dressInGear(body, playerFigureLook(), gear, false);
    body.skinned = true;
    body.clip = ActorClip::Idle;
    // Standing as a man stands with what he carries (figure.hpp, the armed
    // stance); bare-handed, the frame is the plain 30 it always was.
    body.clipFrame = figureStanceFrame(30U, figureStanceOf(gear));
    return body;
}

void putActorRigs(SceneDescription& scene) {
    for (std::uint32_t kind = 0; kind < kActorKindCount; ++kind) {
        const MeshData* present = scene.findMesh(actorRigMeshId(kind));
        if (present != nullptr && present->version == 1) {
            continue;
        }
        scene.putMesh(buildActorPlaceholder(static_cast<std::uint8_t>(kind)));
    }
}

namespace {

/// PHASE 9 ROUND 3, THE GEAR STAGE (SessionConfig::clearStage): the crowd
/// held off the lens of a composed gear frame -- clearSheetStage's own
/// eye-and-lane test, for a frame with no figure in it. Nobody within
/// kGearStageEyeClear of the eye (at three tiles a body still fills a third
/// of the ninety-degree frame and stands over the hands), and nobody ahead
/// of it within kStageLane of the look, short of `laneLength` -- the man on
/// the crosshair, or kGearStageLaneDefault of near street when there is none.
constexpr float kGearStageEyeClear = 3.0F;
constexpr float kGearStageLaneDefault = 4.4F;
/// The frame-edge test's reach and a body's half-breadth with its arms, in
/// tiles.
constexpr float kGearStageEdgeNear = 7.0F;
constexpr float kGearStageShoulder = 0.45F;

/// What the frame is of: the Gull's body nearest down the look within
/// kGearStageSubjectAcross of its line (the man on the crosshair -- the sim's
/// own sightline is the swing's and private to it, so the eye's line is read
/// here, render-side) and everybody in the fight -- never culled -- and how
/// far down the look the lane runs before it reaches him.
constexpr float kGearStageSubjectAcross = 0.6F;
/// A fight's reach and a stride: further down the look nobody is the frame's
/// subject, and the lane keeps its default length.
constexpr float kGearStageSubjectAlong = 3.0F;

struct GearStage {
    bool on = false;
    std::vector<std::int32_t> keep;
    float laneLength = kGearStageLaneDefault;
};

[[nodiscard]] GearStage gearStageOf(const render::Session& session, const render::Camera& view) {
    GearStage stage;
    stage.on = session.config().clearStage;
    if (!stage.on) {
        return stage;
    }
    const sim::Tavern& tavern = session.tavern();
    for (const sim::Fighter& fighter : tavern.currentFight()) {
        stage.keep.push_back(fighter.actorId);
    }
    const float fx = std::sin(view.yaw);
    const float fy = -std::cos(view.yaw);
    float nearest = -1.0F;
    std::int32_t subject = -1;
    for (const sim::Actor& actor : tavern.actors()) {
        if (!actor.present()) {
            continue;
        }
        const float ex = static_cast<float>(actor.x()) / 256.0F - view.x;
        const float ey = static_cast<float>(actor.y()) / 256.0F - view.y;
        const float along = ex * fx + ey * fy;
        const float across = std::fabs(ex * fy - ey * fx);
        if (along > 0.0F && along < kGearStageSubjectAlong && across < kGearStageSubjectAcross &&
            (subject < 0 || along < nearest)) {
            nearest = along;
            subject = actor.id();
        }
    }
    if (subject >= 0) {
        stage.keep.push_back(subject);
        // Stopped half a tile short of him, so his own shoulders are not
        // the lane's.
        stage.laneLength = std::max(0.0F, nearest - 0.5F);
    }
    return stage;
}

[[nodiscard]] bool offGearStage(const GearStage& stage, const render::Camera& eye, float px,
                                float py) noexcept {
    if (!stage.on) {
        return false;
    }
    const float ex = px - eye.x;
    const float ey = py - eye.y;
    if (ex * ex + ey * ey < kGearStageEyeClear * kGearStageEyeClear) {
        return true;
    }
    // Forward is (sin yaw, -cos yaw) in tiles, playerFigureSpot's frame.
    const float fx = std::sin(eye.yaw);
    const float fy = -std::cos(eye.yaw);
    const float along = ex * fx + ey * fy;
    const float across = std::fabs(ex * fy - ey * fx);
    if (along > 0.0F && along < stage.laneLength && across < kStageLane) {
        return true;
    }
    // CUT BY THE FRAME'S SIDE: a near body whose shoulders straddle the
    // view's left or right edge (hfovTan, the half-width at a tile out)
    // reads as half a person at the border -- the taproom frame's sleeve
    // and skirt at the right edge. Inside kGearStageEdgeNear only; further
    // out a body at the edge is small enough to be the room.
    if (along > 0.0F && along < kGearStageEdgeNear) {
        const float edge = along * eye.hfovTan;
        return across + kGearStageShoulder > edge && across - kGearStageShoulder < edge;
    }
    return false;
}

}  // namespace

bool actorOverlapsCameraEye(const render::Camera& view, float px, float py, float surfaceY,
                            float height) noexcept {
    const float dx = px - view.x;
    const float dy = py - view.y;
    if (dx * dx + dy * dy >= kMinActorEyeClear * kMinActorEyeClear) {
        return false;
    }
    return view.z >= surfaceY - 0.15F && view.z <= surfaceY + height + 0.20F;
}

std::vector<ActorInstance> actorInstances(const render::Session& session,
                                          const render::Camera& view,
                                          const ActorSceneParams& params) {
    std::vector<ActorInstance> out;
    // WEATHER: the session's own sky, so a body on a foggy quay is lit as
    // the quay is.
    const render::SkyState sky = session.sky();
    const render::LampGlow& glow = session.glow();
    static const std::vector<render::Lamp> kNoLive;
    const std::int64_t stepCount = session.body().stepCount();
    // PHASE 9 ROUND 3: a composed gear frame's stage (offGearStage).
    const GearStage stage = gearStageOf(session, view);

    // --- the ward ----------------------------------------------------------
    //
    // WHERE BETWEEN THE TWO TILES: the same slide wardSprites computes, off
    // the same counter, so the 2D and the 3D figure stand on the same spot.
    const float slide = static_cast<float>(session.stepsThisSecond()) /
                        static_cast<float>(sim::kStepsPerSecond);
    const sim::WardPopulation& people = session.people();
    out.reserve(people.actors().size() / 4 + 32);
    for (const sim::WardActor& actor : people.actors()) {
        // STREET SENSES leg (b): a person struck down on the brawl floor, or
        // slain, is off the board (visible false) and DRAWN where he fell --
        // floored(), the one other predicate wardSprites reads -- with the
        // Gull's own clips for it: Recover on the floor, Death for a corpse.
        // A caught mouse is neither and stays undrawn.
        const bool down = actor.floored();
        if (!actor.visible() && !down) {
            continue;
        }
        // A floored body lies where it fell: no slide off the tile it was
        // walking from when the blow landed.
        float px = down ? static_cast<float>(actor.x) + 0.5F
                        : static_cast<float>(actor.prevX) +
                              static_cast<float>(actor.x - actor.prevX) * slide + 0.5F;
        float py = down ? static_cast<float>(actor.y) + 0.5F
                        : static_cast<float>(actor.prevY) +
                              static_cast<float>(actor.y - actor.prevY) * slide + 0.5F;
        // Culled BEFORE the nudge now: the nudge looks at every other body
        // within a tile, so it is worth skipping for anyone about to be
        // culled anyway. The un-nudged position is close enough for this
        // check either way -- the nudge moves nothing by more than
        // kPersonalSpaceTiles, negligible against params.maxDistance.
        const float distance = planarDistance(view, px, py);
        if (distance > params.maxDistance || offGearStage(stage, view, px, py)) {
            continue;
        }
        personalSpaceNudge(actor.id, actor.x, actor.y, actor.band, people.actors(), px, py);
        ActorInstance body;
        // The look by kind, name and id; the placeholder by kind alone.
        body.rig = actorRigFor(actor.type, actor.id, people.identity(actor.id).name);
        body.instance.meshId = actorRigMeshId(actorRigOf(actor.type));
        body.instance.textureId = 0;
        body.instance.position = toScene(px, py, render::bandSurface(actor.band));
        body.instance.yaw = yawOf(actor.facing);
        body.instance.scale = actorInstanceScale(actor.type);
        dressBody(body, actor.type, actor.id, people.identity(actor.id).name);
        const float surfaceY = render::bandSurface(actor.band);
        const float height =
            sim::isPerson(actor.type) ? kPersonHeightTiles * body.instance.scale : 0.75F;
        if (actorOverlapsCameraEye(view, px, py, surfaceY, height)) {
            continue;
        }
        body.instance.tint =
            params.perPixel ? Rgba8{255, 255, 255, 255}
                            : bodyTint(sky, params.pool, params.spill, glow, kNoLive, actor.x, actor.y, actor.band);
        body.clip = actor.slain ? ActorClip::Death
                    : down     ? ActorClip::Recover
                    : actor.dead ? ActorClip::Death
                    : (session.talking() && session.wardTalkingTo() == actor.id)
                        ? ActorClip::Talk
                        : wardClip(actor.x != actor.prevX || actor.y != actor.prevY);
        body.clipFrame = actorClipFrame(stepCount, actor.id);
        body.skinned = distance <= params.skinDistance;
        if (!body.skinned && isFigureMeshId(body.instance.meshId)) {
            body.instance.meshId = figureFarMeshId(ActorLook::fromKey(body.lookKey));
        }
        out.push_back(body);
    }

    // --- the Gilded Gull (surface only) or Outfall Dungeon cast --------------
    const std::vector<render::Lamp> live = session.tavernLights();
    if (session.inOutfallDungeon()) {
        const auto emitDungeonActor = [&](std::int32_t tileX, std::int32_t tileY,
                                          std::int32_t band, sim::Angle facing,
                                          sim::WardType type, std::int32_t id,
                                          std::string_view name, ActorClip clip,
                                          sim::Weapon weapon) {
            const float px = static_cast<float>(tileX) + 0.5F;
            const float py = static_cast<float>(tileY) + 0.5F;
            const float distance = planarDistance(view, px, py);
            if (distance > params.maxDistance) {
                return;
            }
            ActorInstance body;
            body.rig = actorRigFor(type, id, name);
            body.instance.meshId = actorRigMeshId(actorRigOf(type));
            body.instance.textureId = 0;
            body.instance.position = toScene(px, py, render::bandSurface(band));
            body.instance.yaw = yawOf(facing);
            body.instance.scale = actorInstanceScale(type);
            dressBody(body, type, id, name);
            // PHASE 15 (F3): his own look on the procedural figure, never a
            // shared rig (the smuggler in the dockhand's bear hood).
            ActorLook pinned;
            if (outfallLookOf(id, pinned)) {
                body.rig = kActorRigProcedural;
                body.lookKey = pinned.key();
                body.instance.meshId = figureMeshId(pinned);
            }
            const float surfaceY = render::bandSurface(band);
            const float height = kPersonHeightTiles * body.instance.scale;
            if (actorOverlapsCameraEye(view, px, py, surfaceY, height)) {
                return;
            }
            body.instance.tint =
                params.perPixel
                    ? Rgba8{255, 255, 255, 255}
                    : bodyTint(sky, params.pool, params.spill, glow, live, tileX, tileY, band);
            body.clip = clip;
            body.clipFrame = actorClipFrame(stepCount, id);
            body.skinned = distance <= params.skinDistance;
            if (!body.skinned && isFigureMeshId(body.instance.meshId)) {
                body.instance.meshId = figureFarMeshId(ActorLook::fromKey(body.lookKey));
            }
            if (isFigureMeshId(body.instance.meshId) && weapon != sim::Weapon::Fists) {
                GearLook held;
                held.prop = gearPropOfWeapon(weapon);
                if (held.key() != 0U) {
                    body.gearKey = held.key();
                    body.clipFrame = figureStanceFrame(body.clipFrame, figureStanceOf(held));
                }
            }
            out.push_back(body);
        };
        const sim::OutfallDungeon& dung = session.dungeon();
        emitDungeonActor(sim::outfall::kSmugglersX, sim::outfall::kSmugglersY,
                         sim::outfall::kLevel1Band, sim::kFacingWest, sim::WardType::Sailor,
                         9101, "SMUGGLER", ActorClip::Idle, sim::Weapon::Fists);
        emitDungeonActor(sim::outfall::kHoldoutX, sim::outfall::kHoldoutY,
                         sim::outfall::kLevel1Band, sim::kFacingWest, sim::WardType::Serf,
                         9102, "HOLDOUT", ActorClip::Idle, sim::Weapon::Fists);
        // PHASE 15 (F2): the fighters stand where the fight has them, facing
        // whoever they're after (OutfallDungeon::foes, the sim's own tiles).
        const sim::DungeonFoe& thin = dung.foes()[sim::outfall::kThinFellowFoe];
        const sim::DungeonFoe& merle = dung.foes()[sim::outfall::kMerleFoe];
        if (dung.thinFellowState() != sim::DungeonBossState::Settled) {
            emitDungeonActor(thin.x, thin.y, thin.band, thin.facing, sim::WardType::Thief,
                             9103, "THE THIN FELLOW",
                             dung.thinFellowState() == sim::DungeonBossState::Fighting
                                 ? ActorClip::Block
                                 : ActorClip::Idle,
                             sim::Weapon::Edged);
        }
        emitDungeonActor(merle.x, merle.y, merle.band,
                         merle.awake ? merle.facing : sim::kFacingSouth, sim::WardType::Sailor,
                         9104, "MERLE",
                         dung.merleState() == sim::DungeonBossState::Settled
                             ? ActorClip::Death
                             : (dung.merleState() == sim::DungeonBossState::Fighting
                                    ? ActorClip::PunchRight
                                    : ActorClip::Idle),
                         sim::Weapon::Blunt);
        // PHASE 15 (F2): the Old Stone's sleeve-knives and the rats -- up and
        // swinging, or where they dropped.
        for (std::size_t i = sim::outfall::kMerleFoe + 1; i < dung.foes().size(); ++i) {
            const sim::DungeonFoe& foe = dung.foes()[i];
            const bool rat = foe.kind == sim::DungeonFoeKind::Rat;
            emitDungeonActor(foe.x, foe.y, foe.band, foe.facing,
                             rat ? sim::WardType::Mouse : sim::WardType::Thief,
                             9130 + static_cast<std::int32_t>(i), foe.name,
                             foe.down ? ActorClip::Death
                                      : (foe.awake ? ActorClip::PunchRight : ActorClip::Idle),
                             foe.weapon);
        }
        // PHASE 15 (F3): what the Thin Fellow leaves when he goes through
        // the Parlour's gap -- Tam Sedge's skin, empty, on the floor by it.
        // Read off Gabri's ember spent (F2's one escape flag): the Flame
        // caught him, and nothing else sends him through.
        if (dung.emberSpent()) {
            const std::size_t before = out.size();
            emitDungeonActor(62, 65, sim::outfall::kLevel2Band, sim::kFacingSouth, sim::WardType::Thief, 9103,
                             "TAM SEDGE", ActorClip::Death, sim::Weapon::Fists);
            if (out.size() > before) {
                ActorInstance& skin = out.back();
                skin.clipFrame = 1000U;
                skin.instance.tint = Rgba8{static_cast<std::uint8_t>(skin.instance.tint.r * 3U / 4U),
                                           static_cast<std::uint8_t>(skin.instance.tint.g * 3U / 4U),
                                           static_cast<std::uint8_t>(skin.instance.tint.b * 5U / 7U), 255};
            }
        }
        // The Hanging Hall: the ward's unreported missing, hung by the feet
        // from the vault on the ropes static_pieces lays (dungeonProps).
        struct Hung {
            std::int32_t x, y;
            sim::Angle facing;
            std::int32_t id;
        };
        constexpr Hung kHung[3] = {{82, 56, sim::kFacingWest, 9111},
                                   {80, 62, sim::kFacingNorth, 9112},
                                   {79, 58, sim::kFacingEast, 9113}};
        const float vault = render::bandSurface(sim::outfall::kLevel2Band + 1) - render::kFloorSlab;
        for (const Hung& hung : kHung) {
            const std::size_t before = out.size();
            emitDungeonActor(hung.x, hung.y, sim::outfall::kLevel2Band, hung.facing, sim::WardType::Serf, hung.id,
                             "THE HUNG", ActorClip::Idle, sim::Weapon::Fists);
            if (out.size() > before) {
                ActorInstance& body = out.back();
                body.instance.position.y = vault - 0.42F;
                body.instance.roll = kPi;
                body.clipFrame = 0U;
            }
        }
        return out;
    }
    for (const sim::Actor& actor : session.tavern().actors()) {
        if (!actor.present()) {
            continue;
        }
        // Sub-tile Q8 straight out of the simulation (actor.hpp: the position
        // between two tiles is the sim's, not the renderer's).
        const float px = static_cast<float>(actor.x()) / 256.0F;
        const float py = static_cast<float>(actor.y()) / 256.0F;
        const float distance = planarDistance(view, px, py);
        if (distance > params.maxDistance) {
            continue;
        }
        if (offGearStage(stage, view, px, py) &&
            std::find(stage.keep.begin(), stage.keep.end(), actor.id()) == stage.keep.end()) {
            continue;
        }
        const sim::WardType type = render::figureForRole(actor.role(), actor.id());
        ActorInstance body;
        // The Gull's roster: named, so the name's say first, the id draw
        // after (Gerta a woman, Tarn a man, whatever their ids draw).
        body.rig = actorRigFor(type, actor.id(), actor.name());
        body.instance.meshId = actorRigMeshId(actorRigOf(type));
        body.instance.textureId = 0;
        body.instance.position = toScene(px, py, render::bandSurface(actor.band()));
        body.instance.yaw = yawOf(actor.facing());
        body.instance.scale = actorInstanceScale(type);
        dressBody(body, type, actor.id(), actor.name());
        const float surfaceY = render::bandSurface(actor.band());
        const float height =
            sim::isPerson(type) ? kPersonHeightTiles * body.instance.scale : 0.75F;
        if (actorOverlapsCameraEye(view, px, py, surfaceY, height)) {
            continue;
        }
        body.instance.tint = params.perPixel
                                 ? Rgba8{255, 255, 255, 255}
                                 : bodyTint(sky, params.pool, params.spill, glow, live, actor.tileX(),
                                            actor.tileY(), actor.band());
        // VOICE LANE, THE ADDRESS. The one held for the talk is drawn
        // STANDING, whatever his schedule says he was doing: the hold keeps
        // his tile and his face to you (tavern.cpp, stepMovement), and a
        // held man drawn mid-stride in the walk clip, hair over the face,
        // read as a prop with a panel over it. The clip is the one render
        // fact the hold owns; the facing is the sim's, read below as ever.
        // PHASE 6: and while he is held for it he TALKS (the gesturing clip),
        // so the one you are speaking to is seen speaking.
        body.clip = session.tavern().holdsForTalk(actor)
                        ? ActorClip::Talk
                        : clipForActivity(actor.activity(), actor.npcSwingSeq());
        body.clipFrame = actorClipFrame(stepCount, actor.id());
        body.skinned = distance <= params.skinDistance;
        if (!body.skinned && isFigureMeshId(body.instance.meshId)) {
            body.instance.meshId = figureFarMeshId(ActorLook::fromKey(body.lookKey));
        }
        // PHASE 9: what the Gull's own hold is in the hand -- the bouncer's
        // cudgel, the nemesis's knife -- through the same kit the player's
        // figure wears. The sim's Weapon byte, read, never written.
        if (isFigureMeshId(body.instance.meshId)) {
            GearLook held;
            held.prop = gearPropOfWeapon(actor.weapon());
            if (held.key() != 0U) {
                body.gearKey = held.key();
                // And stands, walks and talks holding it, as the player's
                // own figure does.
                body.clipFrame = figureStanceFrame(body.clipFrame, figureStanceOf(held));
                // In a fight, his blow is drawn where the SIM's swing is:
                // the tell is the club drawn back and coming over, the landing
                // the strike, then the follow-through and the cock -- never a
                // clock's loop that can stand him idle on the step he swings.
                // (A bouncer squaring up keeps his Warning activity through
                // the tell when his man is in reach -- tavern.cpp only marks a
                // closing brawler Brawling -- so the fight is read off the
                // fight's own roster and the tell, not the activity alone.)
                bool swinging = actor.npcWindup() > 0 || actor.activity() == sim::Activity::Brawling ||
                                actor.activity() == sim::Activity::Ejecting;
                if (!swinging) {
                    for (const sim::Fighter& fighter : session.tavern().currentFight()) {
                        swinging = swinging || fighter.actorId == actor.id();
                    }
                }
                if (figureStanceOf(held).grip == FigureGrip::OneHand && swinging &&
                    body.clip != ActorClip::Recover && body.clip != ActorClip::Death) {
                    const std::int32_t tell =
                        actor.npcWindupHard() ? sim::kNpcHardWindupSteps : sim::kNpcWindupSteps;
                    const std::int32_t since =
                        (sim::kNpcSwingIntervalSteps - sim::kNpcWindupSteps) - actor.npcSwingTimer();
                    body.clip = ActorClip::PunchRight;
                    body.clipFrame = figureStanceFrame(figureArmedBlowFrame(actor.npcWindup(), tell, since),
                                                       figureStanceOf(held));
                }
            }
        }
        out.push_back(body);
    }
    uncloneNeighbours(session.tiles(), view, session.body().band(), out);
    return out;
}

}  // namespace granadad::render3d
