#pragma once

// R3-BODIES: THE DRESS -- what makes one licensed body not the next.
//
// The licensed rigs are five people in five coats. A street of them drawn
// as they come out of the export is the clone column the round-3 director
// photographed: five townswomen in the same red dress, one behind the other.
// The DRESS is what a body wears on top of its rig, decided render-side and
// never written back to the sim:
//
//   - DYES. The rigs are painted from a flat palette atlas, one swatch per
//     colour, so a coat is a handful of exact texel colours. A dye names a
//     ROLE (the coat, what's under it, the hair, the skin, the legs) and a
//     colour; the scene shader swaps the role's swatches for the colour, each
//     shade kept as much lighter or darker than the base as it was. No
//     texture is copied and nothing is read back from the GPU.
//   - GIRTH. The body drawn wider or narrower across the shoulders and the
//     belly (x and z) at its own height: slight, average, broad, heavy.
//   - LAYERS. Garments the rigs never had, built here as small meshes in the
//     rig's own bind pose and skinned to its bones: a clerk's long coat
//     skirt, a leather apron, a wool cap.
//
// A crowd body's dress is a pure function of its rig and its id
// (actorCrowdDress), so two runs draw the same street and a body keeps its
// clothes from one frame to the next. The story's people are dressed by hand
// (actor_instances.cpp). ActorInstance::dressKey carries the packed dress;
// it is hashed only when it is non-zero.

#include <cstdint>
#include <string_view>
#include <vector>

#include "granadad/render3d/scene.hpp"

namespace granadad::render3d {

/// The garments a dress can add (ActorDress::layers, bits).
enum class DressLayer : std::uint8_t {
    LongCoat = 1,
    Apron = 2,
    WoolCap = 4,
};
inline constexpr std::uint8_t kDressLayerBits = 7;

/// What a body wears on its rig. Every field 0 is the rig as exported.
struct ActorDress {
    /// 0 the rig's own, else kDressCoats[coat] on the coat role.
    std::uint8_t coat = 0;
    /// 0 own, else kDressUnders[under] on what's under the coat (shirt
    /// sleeves, a blouse and skirt).
    std::uint8_t under = 0;
    /// 0 own, else kDressHairs[hair].
    std::uint8_t hair = 0;
    /// 0 own, else kDressSkins[skin].
    std::uint8_t skin = 0;
    /// 0 own, else kDressLegs[legs] (trousers).
    std::uint8_t legs = 0;
    /// dressGirth(girth): 0 is 1.0.
    std::uint8_t girth = 0;
    /// DressLayer bits.
    std::uint8_t layers = 0;
    // --- CLIMAX (V5): THE HEAD. The licensed rigs share two heads of hair
    // between five men; these say what each one's own head is. ---
    /// DressHair: 0 the rig's own hair, else shorn, or another rig's cut
    /// put on this skull (the rig's own hidden).
    std::uint8_t cut = 0;
    /// DressBeard: 0 the rig's own (whatever it has), else none, or a
    /// beard or chops off another rig.
    std::uint8_t beard = 0;
    /// DressHat: 0 bareheaded, else a hat built here.
    std::uint8_t hat = 0;

    [[nodiscard]] constexpr std::uint32_t key() const noexcept {
        return static_cast<std::uint32_t>(coat & 15U) | static_cast<std::uint32_t>(under & 7U) << 4U |
               static_cast<std::uint32_t>(hair & 7U) << 7U | static_cast<std::uint32_t>(skin & 7U) << 10U |
               static_cast<std::uint32_t>(legs & 3U) << 13U | static_cast<std::uint32_t>(girth & 7U) << 15U |
               static_cast<std::uint32_t>(layers & kDressLayerBits) << 18U |
               static_cast<std::uint32_t>((coat >> 4U) & 1U) << 21U |
               static_cast<std::uint32_t>(cut & 7U) << 22U | static_cast<std::uint32_t>(beard & 3U) << 25U |
               static_cast<std::uint32_t>(hat & 7U) << 27U | static_cast<std::uint32_t>((hair >> 3U) & 1U) << 30U;
    }
    [[nodiscard]] static constexpr ActorDress fromKey(std::uint32_t k) noexcept {
        ActorDress d;
        // Coat 16 and up (the story's own cloth) spill into bit 21, so every
        // key packed before it reads back the same.
        d.coat = static_cast<std::uint8_t>((k & 15U) | ((k >> 21U) & 1U) << 4U);
        d.under = static_cast<std::uint8_t>((k >> 4U) & 7U);
        d.hair = static_cast<std::uint8_t>(((k >> 7U) & 7U) | ((k >> 30U) & 1U) << 3U);
        d.skin = static_cast<std::uint8_t>((k >> 10U) & 7U);
        d.legs = static_cast<std::uint8_t>((k >> 13U) & 3U);
        d.girth = static_cast<std::uint8_t>((k >> 15U) & 7U);
        d.layers = static_cast<std::uint8_t>((k >> 18U) & kDressLayerBits);
        d.cut = static_cast<std::uint8_t>((k >> 22U) & 7U);
        d.beard = static_cast<std::uint8_t>((k >> 25U) & 3U);
        d.hat = static_cast<std::uint8_t>((k >> 27U) & 7U);
        return d;
    }
    [[nodiscard]] constexpr bool has(DressLayer layer) const noexcept {
        return (layers & static_cast<std::uint8_t>(layer)) != 0U;
    }
};

/// The dye tables. Index 0 of each is unused (the rig's own colour).
/// Period cloth: madder, woad, weld, the undyed fleece, moss, slate, russet,
/// dun, indigo, rust, sage, tar-black, a clerk's grey, tar, sea-grey.
inline constexpr std::size_t kDressCoatCount = 17;
inline constexpr std::size_t kDressUnderCount = 8;
inline constexpr std::size_t kDressHairCount = 12;
inline constexpr std::size_t kDressSkinCount = 8;
inline constexpr std::size_t kDressLegCount = 4;
/// Named coats the story's people wear (indices into the coat table).
inline constexpr std::uint8_t kCoatClerkGrey = 13;
inline constexpr std::uint8_t kCoatTar = 14;
inline constexpr std::uint8_t kCoatSeaGrey = 15;
inline constexpr std::uint8_t kCoatIndigo = 9;
inline constexpr std::uint8_t kCoatWoad = 2;
inline constexpr std::uint8_t kCoatSlate = 6;
/// Gabri's white garb (novel L2340, gabri.json). Never in a crowd pool.
inline constexpr std::uint8_t kCoatFlameWhite = 16;
/// Named hair (8 and up spill into the key's bit 30). Gabri's is the
/// novel's own (L2407): "red as flame ... a lighter orange at the base and
/// darkened the longer it went out".
inline constexpr std::uint8_t kHairBlack = 1;
inline constexpr std::uint8_t kHairAuburn = 4;
inline constexpr std::uint8_t kHairGrey = 6;
inline constexpr std::uint8_t kHairFlame = 8;
inline constexpr std::uint8_t kHairChestnut = 9;
inline constexpr std::uint8_t kHairAsh = 10;
inline constexpr std::uint8_t kHairSalt = 11;

/// CLIMAX (V5): a head's hair (ActorDress::cut).
enum class DressHair : std::uint8_t {
    Own = 0,
    /// Cropped to the skull: the rig's own hair hidden, nothing put on.
    Shorn = 1,
    /// The prisoner's long hair to the shoulders (wastrel.glb's Hair_07).
    Long = 2,
    /// The peasant's curls (townsman.glb's Hair_08).
    Curls = 3,
};
/// CLIMAX (V5): a face's beard (ActorDress::beard).
enum class DressBeard : std::uint8_t {
    Own = 0,
    /// Clean-shaven: the rig's own beard and chops hidden.
    None = 1,
    /// The prisoner's full beard (wastrel.glb's Beard_01).
    Full = 2,
    /// The peasant's side-whiskers (townsman.glb's Chops_01).
    Chops = 3,
};
/// CLIMAX (V5): what's on a head (ActorDress::hat).
enum class DressHat : std::uint8_t {
    None = 0,
    /// A felt hat with a soft brim, worn low.
    Felt = 1,
    /// A cloth hood up over the head and down to the shoulders.
    Hood = 2,
    /// A clerk's round cap, flat-topped, close to the skull.
    ClerkCap = 3,
    /// A tied headscarf, the knot at the nape.
    Scarf = 4,
};
inline constexpr std::uint8_t kDressHatCount = 5;

/// Named girths.
inline constexpr std::uint8_t kGirthSlight = 1;
inline constexpr std::uint8_t kGirthBroad = 4;
inline constexpr std::uint8_t kGirthHeavy = 6;

[[nodiscard]] Rgba8 dressCoatColour(std::uint8_t index) noexcept;
[[nodiscard]] Rgba8 dressUnderColour(std::uint8_t index) noexcept;
[[nodiscard]] Rgba8 dressHairColour(std::uint8_t index) noexcept;
[[nodiscard]] Rgba8 dressSkinColour(std::uint8_t index) noexcept;
[[nodiscard]] Rgba8 dressLegColour(std::uint8_t index) noexcept;
/// The body's width over its rig's, across x and z: 1 for girth 0.
[[nodiscard]] float dressGirth(std::uint8_t girth) noexcept;

/// One swatch swap: every texel of exactly `from` is drawn `to`.
struct DressDye {
    Rgba8 from;
    Rgba8 to;
};
/// The most swaps a dress makes on one rig (the shader's array size).
inline constexpr std::size_t kDressDyeMax = 16;

/// The swaps `dress` makes on the rig in `rigFile` (actorRigFile's name), in
/// a fixed order, at most kDressDyeMax; empty for a rig with no roles named
/// or a dress with no dyes. Each role's swatches keep their own light and
/// dark against the role's base swatch, so a fold stays a fold.
[[nodiscard]] std::vector<DressDye> dressDyes(std::string_view rigFile, const ActorDress& dress);

/// THE CROWD'S DRESS: a pure function of the rig file and the body's id --
/// a coat, what's under it, the hair, the skin and the girth drawn from the
/// tables the kind of body could plausibly wear (the Watch keeps its
/// uniform, a wastrel his undyed rags), never a layer.
[[nodiscard]] ActorDress actorCrowdDress(std::string_view rigFile, std::int32_t actorId) noexcept;

/// A garment layer's mesh in the licensed rigs' bind pose (metres, +Y up,
/// +Z the body's front, +X its left -- the peasant export's own frame), with
/// up to four bone influences per vertex named by kDressBoneNames.
struct DressLayerMesh {
    std::vector<float> positions;   // 3 per vertex
    std::vector<float> normals;     // 3 per vertex
    std::vector<std::uint8_t> colours;  // 4 per vertex (shading x the cloth)
    std::vector<std::uint8_t> bones;    // 4 per vertex, into kDressBoneNames
    std::vector<float> weights;         // 4 per vertex, summing to 1
    std::vector<std::uint16_t> indices;
    [[nodiscard]] std::size_t vertexCount() const noexcept { return positions.size() / 3; }
};
/// CLIMAX (V5): ANOTHER RIG'S HAIR ON THIS SKULL. The licensed people are
/// one skeleton (the Generic and FantasyHero exports share the head's bind
/// to the millimetre), and each rig's hair, beard and chops are rigid
/// attachments: their vertices hang wholly off one `SM_Gen_Chr_Attach_*`
/// bone. So a cut lifts straight off the rig that has it (`rigFile`, every
/// vertex on `bone`) and hangs off this one's Head; and the rig's own
/// attachment is hidden by collapsing its bone for that body's draw.
struct DressTransplant {
    std::string_view rigFile;
    /// The attachment bone's name prefix ("SM_Gen_Chr_Attach_Hair_07").
    std::string_view bone;
};
/// What `dress` puts on a head of `rigFile`: at most two transplants (a cut
/// and a beard), none when the rig's own already is that cut.
[[nodiscard]] std::vector<DressTransplant> dressTransplants(std::string_view rigFile, const ActorDress& dress);
/// The attachment-bone name prefixes `dress` hides on `rigFile` (the rig's
/// own hair under another cut or shorn; its beard and chops when shaven or
/// bearded otherwise).
[[nodiscard]] std::vector<std::string_view> dressHiddenAttachments(std::string_view rigFile,
                                                                   const ActorDress& dress);
/// The colour a transplanted cut or beard is drawn in at height `y` (bind
/// metres): the dress's hair, else the Generic rigs' own brown. Gabri's
/// flame runs light at the root and dark to the ends.
[[nodiscard]] Rgba8 dressHairShade(const ActorDress& dress, float y, bool beard) noexcept;
/// A hat's mesh on the Head bone, in `cloth` (zero alpha: its own felt).
[[nodiscard]] DressLayerMesh buildDressHat(DressHat hat, Rgba8 cloth);
/// CLIMAX (round 2): A FACE THAT READS AT STREET DISTANCE. The licensed
/// Generic heads carry their eyes as two dark slits and no brow; this hangs
/// a brow line (in `brow`) and an eye -- dark lid, coloured iris -- on the
/// Head bone, just proud of the face at `faceZ` (the skin's front at the
/// eyes, bind space). Only the rigs `dressFaceDepth` knows.
[[nodiscard]] DressLayerMesh buildDressFace(Rgba8 brow, Rgba8 iris, float faceZ);
/// The face's front at the eyes for `rigFile`, or 0 where the head isn't a
/// Generic one measured for it (no face piece then).
[[nodiscard]] float dressFaceDepth(std::string_view rigFile) noexcept;
/// The eye colour a dress key wears: browns mostly, some grey, blue, green.
[[nodiscard]] Rgba8 dressIrisColour(std::uint32_t dressKey) noexcept;
/// True when the dress draws anything over the rig (a layer, a hat, a cut
/// or a beard).
[[nodiscard]] constexpr bool dressHasPieces(const ActorDress& dress) noexcept {
    return dress.layers != 0U || dress.hat != 0U || dress.cut > 1U || dress.beard > 1U;
}

/// CLIMAX (V5): Gabri's garb -- the Flame's white to the shin over black
/// leather (gabri.json), broad, and the head nobody else in the ward has:
/// hair red as flame to his shoulders, lighter at the root and darkening
/// out to the ends, clean-shaven (Lord of Trojia, L2407).
[[nodiscard]] constexpr ActorDress gabriGarb() noexcept {
    ActorDress garb;
    garb.coat = kCoatFlameWhite;
    garb.under = 6;  // brown-black leather sleeves (the nearest under dye)
    garb.hair = kHairFlame;
    garb.skin = 2;  // fair
    garb.legs = 2;  // near black
    garb.girth = kGirthBroad;
    garb.layers = static_cast<std::uint8_t>(DressLayer::LongCoat);
    garb.cut = static_cast<std::uint8_t>(DressHair::Long);
    garb.beard = static_cast<std::uint8_t>(DressBeard::None);
    return garb;
}

/// The bones a layer is skinned to, by the rigs' own names.
inline constexpr std::string_view kDressBoneNames[] = {"Hips",       "Spine_02",   "Spine_03",   "Head",
                                                       "UpperLeg_L", "UpperLeg_R", "LowerLeg_L", "LowerLeg_R"};
inline constexpr std::size_t kDressBoneCount = sizeof(kDressBoneNames) / sizeof(kDressBoneNames[0]);

/// The layer's mesh, in `cloth` (the coat's colour for the long coat; the
/// apron and the cap carry their own leather and wool when `cloth` is
/// zero-alpha). Closed both sides: a coat skirt seen from below has a
/// lining, not a hole.
[[nodiscard]] DressLayerMesh buildDressLayer(DressLayer layer, Rgba8 cloth);

}  // namespace granadad::render3d
