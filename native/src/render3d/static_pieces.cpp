#include "granadad/render3d/static_pieces.hpp"

#include <algorithm>
#include <climits>
#include <cmath>
#include <fstream>
#include <limits>
#include <map>
#include <span>
#include <utility>
#include <sstream>

#include <nlohmann/json.hpp>

#include "granadad/render/atlas.hpp"
#include "granadad/render/vertical.hpp"
#include "granadad/render/voxel_classify.hpp"
#include "granadad/render3d/door_jambs.hpp"
#include "granadad/render3d/dungeon_look.hpp"
#include "granadad/sim/docks_signs_generated.hpp"
#include "granadad/sim/tile_query.hpp"

namespace granadad::render3d {

namespace {

constexpr float kPi = 3.14159265358979323846F;
constexpr float kHalfPi = kPi / 2.0F;
constexpr float kDegToRad = kPi / 180.0F;

/// The JSON keys, in PieceRole order.
constexpr std::string_view kRoleNames[kPieceRoleCount] = {
    "none",        "wall",         "wall_corner", "wall_window",  "roof_edge",
    "floor_plank", "floor_cobble", "floor_flag",  "water",        "prop_barrel", "prop_crate",
    "prop_sack",   "lamp_wall",    "lamp_post",   "brazier",      "floor_fill",  "wall_cap",
    "ceiling",     "wall_timber",  "chimney",     "lip_plank",    "lip_stone",
    "door_leaf",   "gate_post",    "flame",       "ember",        "lamp_bracket", "lamp_chain",
    "joist",       "table",        "bench",       "mug",          "bottle",      "shelf",
    "barrel_rack", "fireplace",    "pillar",      "post",         "parapet",     "roof_tile",
    "rowboat",     "crane",        "gunwale",     "window_timber", "rope",
    "hull",        "wall_plaster", "stool",       "quay_wall",     "roof_flag",
    "roof_batten", "shop_sign",    "floor_strip",  "post_rail",    "door_post",
    "pane_timber", "lintel",       "soffit",       "item",
};

// ---------------------------------------------------------------------------
// the grid
// ---------------------------------------------------------------------------

/// The four sides of a cell, and the yaw that turns a piece's local -Z (the
/// wall kit's brick side) to face each: north 0, then clockwise.
enum Side : int { kNorth = 0, kEast = 1, kSouth = 2, kWest = 3 };

constexpr std::int32_t kSideDx[4] = {0, 1, 0, -1};
constexpr std::int32_t kSideDy[4] = {-1, 0, 1, 0};
/// The side's outward normal in scene XZ (Z = south).
constexpr float kNormalX[4] = {0.0F, 1.0F, 0.0F, -1.0F};
constexpr float kNormalZ[4] = {-1.0F, 0.0F, 1.0F, 0.0F};
/// A piece's local +X in scene XZ when yawed to face the side -- the
/// direction its module runs along the face ("the tangent").
constexpr float kTangentX[4] = {1.0F, 0.0F, -1.0F, 0.0F};
constexpr float kTangentZ[4] = {0.0F, 1.0F, 0.0F, -1.0F};

/// The hash salts, one per rule that draws lots: named so a reader can tell
/// which rule a number belongs to, and so two rules on one cell never share
/// a draw.
constexpr std::uint32_t kSaltProp = 0x50524F50U;      // "PROP"
constexpr std::uint32_t kSaltChimney = 0x4348494DU;   // "CHIM"
constexpr std::uint32_t kSaltCobble = 0x434F4242U;    // "COBB"
constexpr std::uint32_t kSaltTable = 0x5441424CU;     // "TABL"
constexpr std::uint32_t kSaltShelf = 0x5348454CU;     // "SHEL"
constexpr std::uint32_t kSaltRoofTile = 0x54494C45U;  // "TILE"
constexpr std::uint32_t kSaltRoofProp = 0x524F4F46U;  // "ROOF"
constexpr std::uint32_t kSaltBoat = 0x424F4154U;      // "BOAT"
constexpr std::uint32_t kSaltCrane = 0x4352414EU;     // "CRAN"
constexpr std::uint32_t kSaltRope = 0x524F5045U;      // "ROPE"
constexpr std::uint32_t kSaltStool = 0x53544F4CU;     // "STOL"
constexpr std::uint32_t kSaltHouse = 0x484F5553U;     // "HOUS"
/// One hull cell in this many hangs a mooring line.
constexpr std::uint32_t kRopeEvery = 3U;
/// A room walk stops here: no building in the ward comes near it, and a
/// roofed floor that does is not one household.
constexpr std::size_t kRoomCellsMax = 8192;
/// A named house's sign covers its ground band and this many storeys over
/// it (the Gull's oak storey stands over its granite one).
constexpr std::int32_t kSignStoreys = 2;

/// The harbour's FLUID lane runs 1..7 (tile_query.hpp); the water rule asks
/// each depth for its own surface height.
constexpr int kWaterMaxDepth = 7;

/// A FLAME'S HALO, ACROSS: the extent the adapter's fan fills (haloFanMesh,
/// scene.hpp), the same in both axes so the disc comes out ROUND in the
/// world, in metres. The lantern's was 0.46 x 0.58 -- a patch barely past
/// the lamp's own body, which is why the critic could find no glow that
/// agreed with any light cast on the wall or the cobbles. It is 1.1 m now,
/// better than three times the body, and the fan's own hot core is still
/// only a quarter of that across (kHaloCoreFraction), so the flame still
/// reads as a flame and the rest is skirt.
///
/// Wider than the 0.42 m the lamp stands off its wall, on purpose: the fan
/// goes to alpha 0 at its rim, so the arc the plaster cuts out of a tipped
/// disc is an arc of nothing. A brazier's is a little smaller because it
/// burns a metre and a half up off the cobbles and its skirt would
/// otherwise scrape them.
///
/// THESE ARE METRES IN THE WORLD and not a factor on anything. A brazier's
/// halo used to be fitted to the stand's own scale (0.6 on the Docks cage),
/// which is right for a flame quad living INSIDE a cage and wrong for the
/// glow round it: it left the Tarwalk's braziers on 0.54 m, the very patch
/// the critic could find no light behind, standing next to lanterns on 1.1.
/// The fan's hot core is a fraction of the span (kHaloCoreFraction), so the
/// fire still burns in its cage at whatever size the cage is.
///
/// THIRD PASS (the night-light critic): the surface pool carries to eight
/// tiles now (render::LampGlow::buildPool), so the disc grew with it --
/// 1.5 m on a lantern, 1.2 on a fire -- and kHaloCoreFraction (scene.hpp)
/// came down so the flat core stayed the 0.24 m it was: a longer skirt over
/// a longer pool, the same flame inside it. The lantern's pair is in
/// static_pieces.hpp now (kLanternFlameWidth / kLanternFlameHeight): the
/// table lantern's halo is cut to it too.
constexpr float kFireFlameWidth = 1.2F;
constexpr float kFireFlameHeight = 1.2F;
/// Where the flame sits in a lantern hung from `lift` (the lantern's origin
/// is the top of its hanging rod, 0.4 above the ring; the cap is 0.7 to 0.8
/// down and the glass 0.8 to 1.0, so the flame sits at 0.9 -- at 0.66 the
/// glow was centred on the ring and read as a lit hook over a dark lamp)
/// and in a brazier's cage (the cage floor is at 1.2 m of the 1.9 m stand),
/// the brazier's figures at the stand's own scale.
constexpr float kLanternFlameDrop = 0.9F;
constexpr float kFireFlameLift = 1.55F;
constexpr float kEmberLift = 1.24F;
/// The ember tray is fitted to this square inside the cage, in metres, at
/// the stand's own scale.
constexpr float kEmberSize = 0.5F;
/// A pile's head stands this far over the boarded core it is driven
/// through, in metres.
constexpr float kPileHeadOver = 0.7F;
/// A pile's thickness, in metres.
constexpr float kPileThickness = 0.3F;
/// How many cells from the water a timber post is still a pile.
constexpr std::int32_t kWaterReach = 2;
/// A timber post's tint is the material's top tint lifted this much, in
/// 1/64ths: a post in the light, not a wall head in the shade.
constexpr unsigned kPostLift = 90U;
/// A thin plaster quad overlaps whatever it meets -- the next quad, a door
/// frame, a corner's leg -- by this much, so no hairline of the chunk shows
/// at a seam; it stands this much proud of the kit pieces so the overlap
/// never fights, and every second one along a run a step further.
constexpr float kCutOverlap = 0.005F;
constexpr float kCutStagger = 0.002F;
/// A ceiling lantern hangs its chain from a hair under the ceiling; one
/// beside an overhang from this far inside the overhang's edge.
constexpr float kChainDrop = 0.04F;
constexpr float kOverhangIn = 0.12F;
/// PHASE 15 (F3): the Outfall's ceiling lanterns -- a short chain and a
/// smaller lantern, so the glass clears a standing man.
/// R3-STAGE: hung flush and small, the glass's foot well over a standing
/// man's head (0.6 m and more over it), out of the eye's way and the
/// compass band's.
constexpr float kOutfallChainDrop = 0.02F;
constexpr float kOutfallLanternScale = 0.5F;

/// A roof upstand's height: a coping, not a wall -- a body leaping the alley
/// passes over it, not through a chest-high parapet.
constexpr float kParapetHeight = 0.5F;
/// A window piece is never squeezed narrower than this (a run's odd last
/// cell carries plain plaster).
constexpr float kWindowMinLength = 1.8F;
/// A hung timber window's sill height, and a shelf's.
constexpr float kTimberWindowLift = 1.15F;
constexpr float kShelfLift = 1.55F;
/// The pane quad set in the hung timber window's frame
/// (SM_Bld_House_Window_04, measured off its vertices): the opening between
/// the jambs runs 0.34 m either side of the centre and from 0.19 m over the
/// sill to 0.98 m; the jambs' faces stand 0.005 m behind the frame's origin
/// and the three panels 0.053..0.085 m behind it. The quad stands 0.02 m
/// behind the origin: a hair inside the jamb faces, well clear of the
/// panels, under the hood and over the sill (0.13 and 0.06 m out).
constexpr float kTimberPaneHalfWidth = 0.34F;
constexpr float kTimberPaneSill = 0.19F;
constexpr float kTimberPaneHeight = 0.79F;
constexpr float kTimberPaneOut = -0.02F;
/// The door leaf hung open against the reveal: its inner face four
/// centimetres BEHIND the post's inner-face plane (negative), which is
/// three behind the plaster reveal it lies on (kRevealFlush below), so the
/// leaf's own inner face -- the kit draws its doors from both sides -- is
/// never within the hair of the reveal that the depth buffer cannot tell
/// apart (on the reveal's plane it fought it down the whole hinge edge; at
/// sixteen millimetres off, a body in the taproom saw the street down the
/// slot). The rest of the leaf stands in the opening as it did; the three
/// centimetres are buried in plaster and nobody misses them. Then how far
/// the leaf's hinge end runs INTO the street post's back (negative: a
/// centimetre inside the timber, where the end is hidden -- a centimetre
/// short of it showed a sliver of the plaster reveal between post and
/// leaf from any stand beside the door); and where the hinge falls, behind
/// the facade plane, when the catalogue has no post to hang it from.
constexpr float kLeafOffReveal = -0.04F;
constexpr float kLeafOffPost = -0.01F;
constexpr float kLeafOffFacade = 0.06F;
/// A jamb's reveal quad stands this far into the opening off the jamb
/// cell's own boundary plane: a centimetre BEHIND it (negative), the plane
/// the post's inner face stands on, and it runs on into the post's own
/// depth, so the post stands a centimetre proud of the plaster reveal --
/// a rebate -- and the quad is never coplanar with the post's face nor
/// short of it. Six millimetres into the opening showed the hollow behind
/// the one-sided quad from any angle off the axis; half of one was a dark
/// hairline at 1440p; on the plane itself the tenth of a millimetre the
/// mesh's bounds leave fought the post's face down its whole height. The
/// quad is drawn from both sides too, so nothing between it and a leaf can
/// ever read as the hollow.
constexpr float kRevealFlush = -0.01F;
/// The lintel sits this far BEHIND its posts' faces (negative: recessed)
/// and this far down into their heads, so no face of it lies in a plane
/// of theirs or within a hair of one: its underside on the post's top
/// dotted along the junction, two millimetres proud and one sunk still
/// did, because the depth buffer at four metres cannot tell two millimetres
/// apart. Three centimetres it can. The posts' top three centimetres are
/// inside the beam; the beam's face sits a finger behind theirs.
constexpr float kLintelProud = -0.03F;
constexpr float kLintelSink = 0.0F;
/// The open leaf's top: the kit door is 1.967 m and the lintel's iron
/// collars hang 2.6 cm under the head, three millimetres over the leaf's
/// top, which fought it as a comb of dark teeth on the reveal at every
/// door. The leaf is scaled to stop here, five centimetres under the
/// collars; the eight centimetres of plaster over it are a door's own gap.
constexpr float kLeafTop = 1.95F;
/// A kit box (a wall or window piece) or a board quad that ends at a jamb
/// post runs this far INTO the post: its end cap would otherwise stand on
/// the opening's edge a centimetre in front of the rebated reveal and read
/// as a plaster plane over the back half of the post's inner face -- which
/// it did, on the one jamb of the Gull's door that has the window beside
/// it. Four centimetres puts the cap three behind the reveal quad, out of
/// the depth buffer's reach; the post and the lintel cover the retreat,
/// and over the lintel the header abuts the cap's new end exactly.
constexpr float kBoxRetract = 0.04F;
/// The wall over a door's head starts this far above the head, inside the
/// lintel's body: on the head exactly, its bottom edge lay in the lintel's
/// underside plane and drew as a hairline of plaster under the beam.
constexpr float kHeaderInset = 0.02F;
/// The header's backing: the wall's finish once more this far BEHIND its
/// plane, from over the soffit (the mesher's cut) to the storey top, and
/// on past each end of the header over the whole jamb cell
/// (kHeaderBackReach, the cell's width). The header meets the wall's own
/// piece beside each jamb edge to edge (overlapped, the two fought at the
/// cuts' two-millimetre stagger), and an edge-to-edge join between two
/// pieces leaks: a sliver at grazing angles where their planes differ by
/// the stagger, dropped pixels where two edges share a line but not their
/// vertices (a kit box beside a header box). Through either you saw the
/// hollow behind the finish, a hairline crack over every post. Now you see
/// plaster: the backing is what stands behind every seam over the door,
/// three centimetres back so it fights nothing, and it shows nowhere else.
/// The reach is the whole cell because a ray through the seam at a grazing
/// angle meets the backing's depth well to the side of the seam -- seven
/// centimetres at the angle a body walking the street sees the far jamb
/// at, a hand's breadth from inside the taproom -- and six centimetres of
/// reach left both leaking; a metre leaks under two degrees.
constexpr float kHeaderBack = 0.03F;
constexpr float kHeaderBackReach = 1.0F;
/// (The soffit's own height is kDoorSoffitHeight in door_jambs.hpp, where
/// the mesher reads it too: three centimetres over the head, into the
/// lintels' bodies. At the head it met their undersides edge to edge and
/// the join leaked; at their top level the jamb cell's stone course showed
/// through the rebate over every open leaf.)
/// The soffit runs this far past each reveal into the jamb cell's stone
/// course over the head, where its edge is buried: an edge that lay on the
/// reveal's own plane tied with it and drew as a black hairline.
constexpr float kSoffitBury = 0.02F;
/// A gate's lintel beam height.
constexpr float kGateLintelLift = 2.85F;
/// The joist's half-height under a ceiling (the kit beam's section is 0.36).
constexpr float kJoistHalfHeight = 0.18F;
/// The deck kerb (deckKerbs): a joist laid on the plank's edge, its centre a
/// little under the deck so a hand of it stands over the planks, inset by
/// half its section so its outer face is the deck's edge.
constexpr float kKerbLift = -0.06F;
constexpr float kKerbInset = 0.14F;
/// The table's and bench's placing: a bench sits this far off the table's
/// long axis (a mug stands on the table's own height).
constexpr float kBenchOffset = 0.80F;
/// A rowboat moors its centre this far out from the water's edge.
/// P15+ DRESS: 1.45 left a third of a metre between a 2.24-wide hull and
/// the pier, and the hull's hash turn and the deck's lip plank ate it --
/// the boats sat into the Long Piers' deck. At 1.8 the gunwale stands
/// two thirds of a metre off and the far one still lands inside the three
/// clear cells boatAt() asks for.
constexpr float kBoatOffshore = 1.8F;
/// How many tiles of clear water a boat wants, across and along.
constexpr std::int32_t kBoatAcross = 3;
constexpr std::int32_t kBoatAlong = 4;
/// A fireplace's depth as a fraction of its own: a relief on the hearth
/// block, not a hood the bodies at the fire stand inside.
constexpr float kFireplaceDepth = 0.5F;
/// The furniture rule's reach round an indoor lantern, in tiles.
constexpr std::int32_t kFurnitureReach = 7;
/// A roof cell this many cells (Chebyshev) from a hatch is a paved deck.
constexpr std::int32_t kDeckReach = 2;
/// A shop sign hangs on a door post at this height, at this scale of the
/// kit's own (its bracket is 1.9 m long at one).
constexpr float kSignLift = 2.35F;
constexpr float kSignScale = 0.55F;
/// A hitching rail between a pair of posts runs at this height.
constexpr float kRailLift = 1.05F;
/// A timber post this many cells (Chebyshev) from a door gap's cell has a
/// job on the street: the hitching post against the wall beside the door.
constexpr std::int32_t kDoorReach = 2;
/// How far a frontage's finish stands out from the cell boundary when the
/// catalogue has no wall piece to ask: the kit wall's own 0.225.
constexpr float kJambProudFallback = 0.225F;

/// The section the door frame is placed by: a strapped timber's shaft
/// (PieceSpec::core), or its width when the catalogue names no shaft.
[[nodiscard]] float coreOf(const PieceSpec& spec) noexcept {
    return spec.core > 0.0F ? spec.core : spec.width;
}

[[nodiscard]] constexpr float yawOf(int side) noexcept {
    return static_cast<float>(side) * kHalfPi;
}

[[nodiscard]] constexpr int opposite(int side) noexcept { return (side + 2) & 3; }

/// Yaws land in [0, 2 pi): a half turn added to a half turn is zero, so the
/// same facing is the same bytes whichever rule produced it.
[[nodiscard]] float wrapYaw(float yaw) noexcept {
    while (yaw >= 2.0F * kPi) {
        yaw -= 2.0F * kPi;
    }
    while (yaw < 0.0F) {
        yaw += 2.0F * kPi;
    }
    return yaw;
}

struct Vec2 {
    float x = 0.0F;
    float z = 0.0F;
};

/// Rotates a scene-XZ offset by `quarterTurns` clockwise-from-above quarter
/// turns -- the exact integer form of the yaw the adapter applies, so a
/// corner lands on the tile corner and not a float's breath off it.
[[nodiscard]] constexpr Vec2 turn(Vec2 v, int quarterTurns) noexcept {
    switch (quarterTurns & 3) {
        case 1: return Vec2{-v.z, v.x};
        case 2: return Vec2{-v.x, -v.z};
        case 3: return Vec2{v.z, -v.x};
        default: return v;
    }
}

[[nodiscard]] bool isWall(const sim::TileQuery& tiles, std::int32_t x, std::int32_t y,
                          std::int32_t z) noexcept {
    return tiles.form(x, y, z) == content::TileForm::Wall;
}

[[nodiscard]] bool isFloor(const sim::TileQuery& tiles, std::int32_t x, std::int32_t y,
                           std::int32_t z) noexcept {
    return tiles.form(x, y, z) == content::TileForm::Floor;
}

/// Air or the void: nothing built in the cell at all.
[[nodiscard]] bool isAir(const sim::TileQuery& tiles, std::int32_t x, std::int32_t y,
                         std::int32_t z) noexcept {
    const content::TileForm form = tiles.form(x, y, z);
    return form == content::TileForm::Open || form == content::TileForm::Void;
}

/// Not a wall and not the void: air, a floor, a ramp, a stair -- a cell a
/// face can be seen from.
[[nodiscard]] bool isOpenish(const sim::TileQuery& tiles, std::int32_t x, std::int32_t y,
                             std::int32_t z) noexcept {
    const content::TileForm form = tiles.form(x, y, z);
    return form != content::TileForm::Wall && form != content::TileForm::Void;
}

[[nodiscard]] bool isWalkableForm(const sim::TileQuery& tiles, std::int32_t x, std::int32_t y,
                                  std::int32_t z) noexcept {
    const content::TileForm form = tiles.form(x, y, z);
    return form == content::TileForm::Floor || form == content::TileForm::Ramp ||
           form == content::TileForm::Stair;
}

/// Open air holding water: the harbour at this cell.
[[nodiscard]] bool isWater(const sim::TileQuery& tiles, std::int32_t x, std::int32_t y,
                           std::int32_t z) noexcept {
    return tiles.form(x, y, z) == content::TileForm::Open && tiles.fluidDepth(x, y, z) > 0;
}

[[nodiscard]] std::uint32_t cellHash(std::int32_t x, std::int32_t y, std::int32_t z,
                                     std::uint32_t salt) noexcept {
    return render::variantMix(static_cast<std::uint32_t>(x) * 73856093U ^
                              static_cast<std::uint32_t>(y) * 19349663U ^
                              static_cast<std::uint32_t>(z) * 83492791U ^ salt);
}

[[nodiscard]] Rgba8 mulTint(const Rgba8& a, const Rgba8& b) noexcept {
    const auto ch = [](std::uint8_t p, std::uint8_t q) {
        return static_cast<std::uint8_t>((static_cast<unsigned>(p) * static_cast<unsigned>(q) + 127U) /
                                         255U);
    };
    return Rgba8{ch(a.r, b.r), ch(a.g, b.g), ch(a.b, b.b), ch(a.a, b.a)};
}

/// A tint's colour lifted by a fixed ratio in 1/64ths (the alpha as is),
/// clamped: integers only, so every machine lifts it the same way.
[[nodiscard]] Rgba8 liftTint(const Rgba8& a, unsigned sixtyFourths) noexcept {
    const auto ch = [sixtyFourths](std::uint8_t p) {
        return static_cast<std::uint8_t>(std::min(255U, (static_cast<unsigned>(p) * sixtyFourths + 32U) / 64U));
    };
    return Rgba8{ch(a.r), ch(a.g), ch(a.b), a.a};
}

/// [r, g, b] or [r, g, b, a]: a fourth number is the alpha (a translucent
/// flame), else opaque.
[[nodiscard]] Rgba8 tintFromJson(const nlohmann::json& value, Rgba8 fallback) {
    if (!value.is_array() || value.size() < 3) {
        return fallback;
    }
    const auto ch = [&value](std::size_t i) {
        const int v = value[i].is_number() ? value[i].get<int>() : 255;
        return static_cast<std::uint8_t>(std::clamp(v, 0, 255));
    };
    return Rgba8{ch(0), ch(1), ch(2), value.size() >= 4 ? ch(3) : std::uint8_t{255}};
}

[[nodiscard]] float floatOf(const nlohmann::json& object, const char* key, float fallback) {
    if (!object.contains(key) || !object[key].is_number()) {
        return fallback;
    }
    return object[key].get<float>();
}

[[nodiscard]] std::int32_t intOf(const nlohmann::json& object, const char* key,
                                 std::int32_t fallback) {
    if (!object.contains(key) || !object[key].is_number()) {
        return fallback;
    }
    return object[key].get<std::int32_t>();
}

// ---------------------------------------------------------------------------
// the placement machinery
// ---------------------------------------------------------------------------

/// A run of exposed faces on one line: `a` is the coordinate along the
/// run's tangent (so every run reads left to right in its own frame), and
/// p(a) = base + tangent * a is the point on the face plane.
struct FaceRun {
    std::int32_t z = 0;
    int side = kNorth;
    float baseX = 0.0F;
    float baseZ = 0.0F;
    float a0 = 0.0F;
    float a1 = 0.0F;
    /// The first and last cells in a-order.
    std::int32_t firstX = 0, firstY = 0, lastX = 0, lastY = 0;
    std::uint16_t material = 0;
    WallClass cls = WallClass::None;
    bool outdoor = false;
    /// The kit's brick side faces out (outdoor masonry not rendered).
    bool brickOut = false;
    Rgba8 tint{255, 255, 255, 255};
    /// The wall line ends there (a convex corner of the plan) -- never at
    /// a door gap, where the frame takes the corner.
    bool convexA0 = false;
    bool convexA1 = false;
    /// The run ends at a door gap's jamb (the gap cell is the next cell
    /// along the line).
    bool gapA0 = false;
    bool gapA1 = false;
    /// The run faces into a door gap (a jamb's reveal); the street is at
    /// the a0 or the a1 end.
    bool reveal = false;
    bool revealA0 = false;
    bool revealA1 = false;
    /// The corner piece that takes over that end, or -1.
    int cornerA0 = -1;
    int cornerA1 = -1;
    /// A hull: a timber wall with the harbour beside it. Its boards lean
    /// outward and wear tar; an open top carries the gunwale.
    bool hull = false;
    /// A lone 1x1 timber cell (no wall neighbours): a post, not a wall.
    bool post = false;
};

struct Corner {
    std::int32_t x = 0, y = 0, z = 0;
    /// The two exposed sides, s and (s + 1) & 3.
    int side = kNorth;
    std::uint16_t material = 0;
    Rgba8 tint{255, 255, 255, 255};
    std::size_t runA = 0;  // the run of `side`, ending at this cell (its a1 end)
    std::size_t runB = 0;  // the run of `side + 1`, starting at this cell (its a0 end)
    float s = 1.0F;
};

[[nodiscard]] std::uint64_t cellKey(std::int32_t z, int side, std::int32_t x,
                                    std::int32_t y) noexcept {
    return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(z)) << 40) |
           (static_cast<std::uint64_t>(static_cast<std::uint32_t>(side)) << 36) |
           (static_cast<std::uint64_t>(static_cast<std::uint32_t>(x)) << 18) |
           static_cast<std::uint64_t>(static_cast<std::uint32_t>(y));
}

/// What a face piece is lit by: at each end, the two cells whose centres
/// the cut falls between and where between them it falls -- the value at
/// the cut, shared with the neighbour piece that ends there.
struct FaceLight {
    std::int32_t firstX = 0, firstY = 0, lastX = 0, lastY = 0;
    std::int32_t beforeX = 0, beforeY = 0, afterX = 0, afterY = 0;
    float firstT = 0.0F, lastT = 0.0F;
    bool gradient = false;
};

/// Everything a piece laid along a face can ask for beyond the run and the
/// span: which finish faces out, the standoff, the base height, its own
/// height (0 = the storey fit), a lean, a tint, the lights.
struct FaceOpts {
    bool frontOut = true;
    float standoff = 0.0F;
    float yBase = 0.0F;
    /// A height in metres for a piece fitted to something other than a
    /// storey (a lip, a parapet, a door header); 0 = the storey.
    float height = 0.0F;
    /// Degrees the top of an upright quad leans outward (a hull's flare).
    float flareDegrees = 0.0F;
    Rgba8 tint{255, 255, 255, 255};
    FaceLight light;
    bool selfLit = false;
    /// Draw the quad from both sides, whatever the piece says (a jamb's
    /// reveal, which must never show the wall's hollow through a hair).
    bool twoSided = false;
};

class Placer {
public:
    Placer(const sim::TileQuery& tiles, const StaticCatalogue& catalogue,
           const std::vector<render::Lamp>& lamps)
        : tiles_(tiles), catalogue_(catalogue), lamps_(lamps) {}

    StaticPlacements run() {
        if (catalogue_.empty()) {
            return std::move(out_);
        }
        findDoors();
        walls();
        posts();
        roofEdges();
        doors();
        jambs();
        floors();
        lips();
        wallCaps();
        ceilings();
        water();
        // outfall_dungeon is 5x4x3 chunks (160x128x24 tiles); docks_surface is 8x6x4 (256x192x32).
        const bool isOutfallDungeon = dungeon_;
        if (isOutfallDungeon) {
            // Every prop down here is placed by hand, one per clue line.
            dungeonProps();
        } else {
            props();
            furniture();
            quayOutfall();
        }
        roofs();
        roofBattens();
        harbour();
        lampPieces();
        // P15+ DRESS: the authored dressing, each row in its own world.
        dressing();
        return std::move(out_);
    }

    /// PHASE 9 ROUND 3: the authored set dressing (StaticCatalogue::
    /// dressing), each at its own point and turn, its row's pitch, lift,
    /// scale and tint, lit by the cell it stands on like any prop.
    void dressing() {
        // P15+ DRESS: a row names its world -- "outfall" stands only down
        // the dungeon, no name only up here.
        const std::string_view here = dungeon_ ? std::string_view("outfall") : std::string_view();
        for (const DressingPlacement& at : catalogue_.dressing()) {
            const PieceSpec* spec = catalogue_.itemPiece(at.piece);
            if (spec == nullptr || std::string_view(at.world) != here) {
                continue;
            }
            const auto cell = [](float v) { return static_cast<std::int32_t>(std::floor(v)); };
            if (!tiles_.inBounds(cell(at.x), cell(at.y), at.band)) {
                continue;
            }
            StaticPlacement p;
            p.role = PieceRole::Item;
            p.instance.piece = indexOf(spec->role, spec->variant);
            p.instance.position = Vec3{at.x, render::bandSurface(at.band) + spec->lift + at.lift, at.y};
            p.instance.yaw = wrapYaw(at.yaw + spec->yawOffset);
            p.instance.pitch = spec->pitch + at.pitch;
            p.instance.roll = at.roll;
            p.instance.scale = Vec3{spec->scale * at.scale.x, spec->scale * at.scale.y, spec->scale * at.scale.z};
            p.instance.tint = mulTint(spec->tint, at.tint);
            p.selfLit = spec->selfLit;
            p.lightX = p.lightX2 = p.endAX = p.endBX = cell(at.x);
            p.lightY = p.lightY2 = p.endAY = p.endBY = cell(at.y);
            p.lightZ = at.band;
            p.facing = 1.0F;
            p.radius = 3.0F;
            p.mode = p.selfLit ? kDrawPlain : kDrawShaded;
            emit(std::move(p));
        }
    }

private:
    // --- shared -----------------------------------------------------------

    [[nodiscard]] const MaterialRule* rule(std::int32_t x, std::int32_t y,
                                           std::int32_t z) const noexcept {
        return catalogue_.material(floorMaterial(x, y, z));
    }

    /// PHASE 15 R3-STAGE: the docks map's Tarwalk C quay (x 196..223,
    /// y 58..65, band 19) is baked as a brick/dirt checker -- "broken
    /// paving" that drew as brown squares in a stone field. Render-only
    /// (the population twin walks docks_surface, so the map stays as
    /// baked): its dirt cells wear their brick neighbour's paving.
    [[nodiscard]] std::uint16_t floorMaterial(std::int32_t x, std::int32_t y, std::int32_t z) const noexcept {
        const std::uint16_t m = tiles_.material(x, y, z);
        if (!docks_ || z != kTarwalkCBand || x < kTarwalkCX0 || x > kTarwalkCX1 || y < kTarwalkCY0 ||
            y > kTarwalkCY1 || ((x + y) & 1) == 0) {
            return m;
        }
        return tiles_.material(x < kTarwalkCX1 ? x + 1 : x - 1, y, z);
    }

    /// The wall class of a WALL cell, band rule applied.
    [[nodiscard]] WallClass wallClassAt(std::int32_t x, std::int32_t y,
                                        std::int32_t z) const noexcept {
        const MaterialRule* r = rule(x, y, z);
        if (r == nullptr || z < r->minBand) {
            return WallClass::None;
        }
        // PHASE 15 (F3): the Outfall wears no wall kit. The kit's inside
        // face is a house's plaster under a timber band; down here the walls
        // are the rock and the brick themselves (the mesher's own faces), and
        // the furniture and grates are dressed as what they are
        // (dungeonProps).
        if (dungeon_) {
            return WallClass::None;
        }
        return r->wallClass;
    }

    /// The cell under (x, y, z) is open to the eye: air or a floor -- or, in
    /// the Outfall, a table or a grate, which have no box (dungeonProps).
    [[nodiscard]] bool openBelow(std::int32_t x, std::int32_t y, std::int32_t z) const noexcept {
        return isOpenish(tiles_, x, y, z - 1) || (dungeon_ && outfallDressedCell(tiles_, x, y, z - 1));
    }

    /// A wall cell a lamp may hang on: in the Outfall a table is not a wall.
    [[nodiscard]] bool lampWall(std::int32_t x, std::int32_t y, std::int32_t z) const noexcept {
        return isWall(tiles_, x, y, z) && !(dungeon_ && outfallFurnitureCell(tiles_, x, y, z));
    }

    [[nodiscard]] bool faceExposed(std::int32_t x, std::int32_t y, std::int32_t z,
                                   int side) const noexcept {
        return isOpenish(tiles_, x + kSideDx[side], y + kSideDy[side], z);
    }

    [[nodiscard]] bool faceOutdoor(std::int32_t x, std::int32_t y, std::int32_t z,
                                   int side) const noexcept {
        return !cellRoofed(tiles_, x + kSideDx[side], y + kSideDy[side], z);
    }

    /// What one face of a WALL cell wears when walls() dresses it: the
    /// piece, which side of it looks out, how far its centre stands off the
    /// cell's boundary plane and how far its finish does, and its tint.
    /// The door frame reads it so the posts stand IN the finish beside them
    /// and the wall over the head closes in the same finish -- brick over a
    /// brick door, boards over a boarded one, plaster over a rendered one.
    /// The choice is walls()' own, written once more here rather than
    /// pulled out of its run loop, and the two must say the same thing.
    struct Finish {
        const PieceSpec* spec = nullptr;
        PieceRole role = PieceRole::None;
        bool frontOut = true;
        float standoff = 0.0F;
        /// The finish's own face off the boundary plane: the standoff plus
        /// half the piece's thickness (a thin quad IS its standoff).
        float proud = kJambProudFallback;
        Rgba8 tint{};
    };

    [[nodiscard]] Finish finishOf(std::int32_t x, std::int32_t y, std::int32_t z,
                                  int side) const noexcept {
        Finish f;
        const MaterialRule* r = rule(x, y, z);
        const WallClass cls = wallClassAt(x, y, z);
        if (r == nullptr || cls == WallClass::None) {
            return f;
        }
        const PieceSpec* wall = catalogue_.piece(PieceRole::Wall);
        const PieceSpec* timber = catalogue_.piece(PieceRole::WallTimber);
        const PieceSpec* plasterQuad = catalogue_.piece(PieceRole::WallPlaster);
        const bool outdoor = faceOutdoor(x, y, z, side);
        const bool boards = cls == WallClass::Timber && timber != nullptr;
        const bool brickOut = outdoor && cls == WallClass::Masonry && !r->plasterOut;
        const bool thinPlaster = !boards && !brickOut && plasterQuad != nullptr;
        f.spec = boards ? timber : thinPlaster ? plasterQuad : wall;
        f.role = boards ? PieceRole::WallTimber : thinPlaster ? PieceRole::WallPlaster : PieceRole::Wall;
        // A board or plaster quad has one face and it looks out; the kit
        // wall shows its brick or its plaster.
        f.frontOut = boards || brickOut || thinPlaster;
        f.tint = (cls == WallClass::Masonry && !outdoor) ? r->insideTint : r->tint;
        if (f.spec == nullptr) {
            return f;
        }
        f.standoff = f.spec->standoffSet ? f.spec->standoff : f.spec->thickness * 0.5F;
        f.proud = f.standoff + f.spec->thickness * 0.5F;
        return f;
    }

    /// How many WALL neighbours a cell has on its own level.
    [[nodiscard]] int wallNeighbours(std::int32_t x, std::int32_t y,
                                     std::int32_t z) const noexcept {
        int n = 0;
        for (int s = 0; s < 4; ++s) {
            n += isWall(tiles_, x + kSideDx[s], y + kSideDy[s], z) ? 1 : 0;
        }
        return n;
    }

    /// The side on which a roofed cell stands beside an open one (a gate's
    /// lintel over the next cell), or -1: a lantern there hangs from it.
    [[nodiscard]] int overhangSide(std::int32_t x, std::int32_t y, std::int32_t z) const noexcept {
        for (int s = 0; s < 4; ++s) {
            const std::int32_t nx = x + kSideDx[s];
            const std::int32_t ny = y + kSideDy[s];
            if (isWalkableForm(tiles_, nx, ny, z) && cellRoofed(tiles_, nx, ny, z)) {
                return s;
            }
        }
        return -1;
    }

    /// A lone 1x1 timber cell: a mooring post, a pile, a taproom's table.
    [[nodiscard]] bool lonePost(std::int32_t x, std::int32_t y, std::int32_t z) const noexcept {
        return isWall(tiles_, x, y, z) && wallClassAt(x, y, z) == WallClass::Timber &&
               wallNeighbours(x, y, z) == 0;
    }

    /// A timber POST: a lone timber cell, or one whose single wall
    /// neighbour is of another class (a pilaster against a stone wall) or
    /// is itself a lone pair's other half. The end cell of a timber run
    /// has a timber neighbour with neighbours of its own, and is a wall.
    [[nodiscard]] bool isPost(std::int32_t x, std::int32_t y, std::int32_t z) const noexcept {
        if (!isWall(tiles_, x, y, z) || wallClassAt(x, y, z) != WallClass::Timber) {
            return false;
        }
        int walls = 0;
        bool runBeside = false;
        for (int s = 0; s < 4; ++s) {
            const std::int32_t nx = x + kSideDx[s];
            const std::int32_t ny = y + kSideDy[s];
            if (!isWall(tiles_, nx, ny, z)) {
                continue;
            }
            ++walls;
            if (wallClassAt(nx, ny, z) == WallClass::Timber && wallNeighbours(nx, ny, z) > 1) {
                runBeside = true;
            }
        }
        return walls == 0 || (walls == 1 && !runBeside);
    }

    /// The harbour within two cells of a cell, on its own level or the one
    /// under it: a mooring post stands a cell back from the coping.
    [[nodiscard]] bool besideWater(std::int32_t x, std::int32_t y, std::int32_t z) const noexcept {
        for (std::int32_t dy = -kWaterReach; dy <= kWaterReach; ++dy) {
            for (std::int32_t dx = -kWaterReach; dx <= kWaterReach; ++dx) {
                if (std::abs(dx) + std::abs(dy) > kWaterReach || (dx == 0 && dy == 0)) {
                    continue;
                }
                if (isWater(tiles_, x + dx, y + dy, z) || isWater(tiles_, x + dx, y + dy, z - 1)) {
                    return true;
                }
            }
        }
        return false;
    }

    /// A post that keeps its boards: beside the water, where the tarred
    /// core carries the pile -- on the quay, or under a pier's deck.
    [[nodiscard]] bool boardedPost(std::int32_t x, std::int32_t y, std::int32_t z) const noexcept {
        return isPost(x, y, z) && besideWater(x, y, z);
    }

    /// A timber post WITH A JOB ON THE STREET, out of doors and clear of
    /// the water: within kDoorReach cells of a door gap's cell (the hitching
    /// post against the wall beside the door), or one half of a pair two
    /// cells apart with a walkable cell between and sky over both -- the
    /// pair railBetweenPosts() rails, read from either end. Such a post is
    /// the strapped timber post fitted to its cell (posts()); a lone pier
    /// with neither is the pillar. The caller has already asked isPost().
    ///
    /// NOT the jamb. The jamb is the wall cell hard against the opening,
    /// and it is doorPostAt() in door_jambs.hpp that names it -- the test
    /// the chunk mesher reads too, so the box comes out from under the
    /// beam. This one is street furniture standing in a cell of its own,
    /// with the cell's box still round it, so it stays fitted to the cell.
    [[nodiscard]] bool streetPostAt(std::int32_t x, std::int32_t y, std::int32_t z) const noexcept {
        if (cellRoofed(tiles_, x, y, z) || boardedPost(x, y, z)) {
            return false;
        }
        for (std::int32_t dy = -kDoorReach; dy <= kDoorReach; ++dy) {
            for (std::int32_t dx = -kDoorReach; dx <= kDoorReach; ++dx) {
                if (gapAt(x + dx, y + dy, z) != nullptr) {
                    return true;
                }
            }
        }
        for (int s = 0; s < 4; ++s) {
            const std::int32_t px = x + 2 * kSideDx[s];
            const std::int32_t py = y + 2 * kSideDy[s];
            if (!isWalkableForm(tiles_, x + kSideDx[s], y + kSideDy[s], z) || cellRoofed(tiles_, px, py, z)) {
                continue;
            }
            // The first of the pair rails east or south to a lone post; the
            // second is the lone post a first (no pile) rails to.
            const bool first = (s == kEast || s == kSouth) && lonePost(px, py, z);
            const bool second = (s == kWest || s == kNorth) && lonePost(x, y, z) && isPost(px, py, z) &&
                                !boardedPost(px, py, z);
            if (first || second) {
                return true;
            }
        }
        return false;
    }

    /// The harbour at a cell: open water, or one of the piles that stand in
    /// it (a lone timber cell).
    [[nodiscard]] bool harbourAt(std::int32_t x, std::int32_t y, std::int32_t z) const noexcept {
        return isWater(tiles_, x, y, z) || lonePost(x, y, z);
    }

    /// A roofed room touches a wall cell: one of its eight neighbours is a
    /// floor with something over it -- the cell behind a wall's middle,
    /// the cell across the diagonal at its corner. A timber shed on the
    /// quay's edge has one against every cell of its ring; a moored hull
    /// has its open deck, roofed by nothing.
    [[nodiscard]] bool roomBeside(std::int32_t x, std::int32_t y, std::int32_t z) const noexcept {
        for (std::int32_t dy = -1; dy <= 1; ++dy) {
            for (std::int32_t dx = -1; dx <= 1; ++dx) {
                if ((dx == 0 && dy == 0) ||
                    !isWalkableForm(tiles_, x + dx, y + dy, z) || !cellRoofed(tiles_, x + dx, y + dy, z)) {
                    continue;
                }
                return true;
            }
        }
        return false;
    }

    /// A hull face: a timber wall (not a lone post) with the harbour beside
    /// it on this level, or standing on a timber wall with the harbour
    /// beside THAT (the gunwale over a hull) -- and a BUILDING'S wall is
    /// never one, boarded upright like any other: a roofed room against
    /// it (a shed on the quay), or an open floor behind it while it stands
    /// on no hull (a fenced yard on piles, a boathouse's deck). A moored
    /// hull has a roofed hold of air behind its lower boards and its open
    /// deck behind a gunwale that stands on those boards.
    [[nodiscard]] bool hullFace(std::int32_t x, std::int32_t y, std::int32_t z,
                                int side) const noexcept {
        if (wallClassAt(x, y, z) != WallClass::Timber || isPost(x, y, z) || roomBeside(x, y, z)) {
            return false;
        }
        const bool onHull = isWall(tiles_, x, y, z - 1) && wallClassAt(x, y, z - 1) == WallClass::Timber;
        const std::int32_t bx = x - kSideDx[side];
        const std::int32_t by = y - kSideDy[side];
        const bool deckBehind = isWalkableForm(tiles_, bx, by, z) && !cellRoofed(tiles_, bx, by, z);
        if (deckBehind && !onHull) {
            return false;
        }
        const std::int32_t nx = x + kSideDx[side];
        const std::int32_t ny = y + kSideDy[side];
        if (harbourAt(nx, ny, z)) {
            return true;
        }
        return onHull && harbourAt(nx, ny, z - 1);
    }

    // --- the light law's households -----------------------------------------

    /// A cell of a room: a roofed floor.
    [[nodiscard]] bool roomCell(std::int32_t x, std::int32_t y, std::int32_t z) const noexcept {
        return isWalkableForm(tiles_, x, y, z) && cellRoofed(tiles_, x, y, z);
    }

    /// The anchor of the room a cell belongs to -- every room cell joined
    /// to it across cell sides on its own level, and of those the lowest
    /// (the least y, then the least x) -- walked once and remembered for
    /// every cell of the room, so every window on one room asks for the
    /// same cell and draws the same lot. False when the cell is no room.
    [[nodiscard]] bool roomAnchor(std::int32_t x, std::int32_t y, std::int32_t z, std::int32_t& ax,
                                  std::int32_t& ay) {
        if (!roomCell(x, y, z)) {
            return false;
        }
        const auto known = roomAnchorOf_.find(cellKey(z, 0, x, y));
        if (known != roomAnchorOf_.end()) {
            ax = known->second.first;
            ay = known->second.second;
            return true;
        }
        std::vector<std::pair<std::int32_t, std::int32_t>> room;
        room.emplace_back(x, y);
        roomAnchorOf_.emplace(cellKey(z, 0, x, y), std::make_pair(x, y));
        for (std::size_t i = 0; i < room.size() && room.size() < kRoomCellsMax; ++i) {
            const auto [cx, cy] = room[i];
            for (int s = 0; s < 4; ++s) {
                const std::int32_t nx = cx + kSideDx[s];
                const std::int32_t ny = cy + kSideDy[s];
                if (!roomCell(nx, ny, z) || roomAnchorOf_.count(cellKey(z, 0, nx, ny)) != 0) {
                    continue;
                }
                roomAnchorOf_.emplace(cellKey(z, 0, nx, ny), std::make_pair(nx, ny));
                room.emplace_back(nx, ny);
            }
        }
        ax = room.front().first;
        ay = room.front().second;
        for (const auto& [cx, cy] : room) {
            if (cy < ay || (cy == ay && cx < ax)) {
                ax = cx;
                ay = cy;
            }
        }
        for (const auto& [cx, cy] : room) {
            roomAnchorOf_[cellKey(z, 0, cx, cy)] = std::make_pair(ax, ay);
        }
        return true;
    }

    /// What the law's lists make of a sign's name: lit all night, kept
    /// dark, or neither (a household).
    [[nodiscard]] HouseKind namedKind(std::string_view place) const noexcept {
        const RuleKnobs& knobs = catalogue_.knobs();
        for (const std::string& name : knobs.litAllNight) {
            if (name == place) {
                return HouseKind::Lit;
            }
        }
        for (const std::string& name : knobs.keptDark) {
            if (name == place) {
                return HouseKind::Dark;
            }
        }
        return HouseKind::Household;
    }

    /// The named house a wall cell stands in: the ward's own sign table
    /// (sim/docks_signs_generated.hpp), a door sign's footprint on its band
    /// and the storeys over it, matched against the law's lists by the
    /// sign's `place` text. Where signs nest (a house inside its compound)
    /// the smallest listed footprint wins. A way's rect is a street, never
    /// a house; a world the table does not describe matches nothing.
    [[nodiscard]] HouseKind namedHouse(std::int32_t x, std::int32_t y, std::int32_t z) const noexcept {
        HouseKind kind = HouseKind::Household;
        std::int64_t best = std::numeric_limits<std::int64_t>::max();
        for (const sim::docks::Sign& sign : sim::docks::kSigns) {
            if (sign.kind != sim::docks::SignKind::Door || z < sign.band || z > sign.band + kSignStoreys ||
                x < sign.x0 || x > sign.x1 || y < sign.y0 || y > sign.y1) {
                continue;
            }
            const HouseKind named = namedKind(sign.place);
            if (named == HouseKind::Household) {
                continue;
            }
            const std::int64_t area = static_cast<std::int64_t>(sign.x1 - sign.x0 + 1) *
                                      static_cast<std::int64_t>(sign.y1 - sign.y0 + 1);
            if (area < best) {
                best = area;
                kind = named;
            }
        }
        return kind;
    }

    /// The household behind a window in the wall cell (wx, wy, z) with the
    /// room cell (ix, iy, z) behind it: the house's lot and what the law
    /// makes of the house, written onto the pane's placement. No room (a
    /// yard, a deck, a parapet behind the wall) leaves the pane dark but
    /// for a lamp.
    void houseOf(StaticPlacement& p, std::int32_t wx, std::int32_t wy, std::int32_t ix, std::int32_t iy,
                 std::int32_t z) {
        p.hasInside = true;
        p.insideX = ix;
        p.insideY = iy;
        p.insideZ = z;
        p.paneX = wx;
        p.paneY = wy;
        std::int32_t ax = 0;
        std::int32_t ay = 0;
        if (!roomAnchor(ix, iy, z, ax, ay)) {
            p.homely = false;
            p.house = HouseKind::None;
            p.houseLot = 0;
            return;
        }
        p.homely = true;
        // The sign is read at the wall cell, then at the room cell behind
        // it, for a footprint drawn tight to the floor.
        p.house = namedHouse(wx, wy, z);
        if (p.house == HouseKind::Household) {
            p.house = namedHouse(ix, iy, z);
        }
        // The lot is the HOUSE's: the room's anchor with its storey folded
        // out, so the floors of a house draw as one where their footprints
        // agree -- the family is up or it is not. A store kept dark draws
        // per pane instead: its watchman's lamp is one window in so many,
        // never the whole warehouse.
        p.houseLot = p.house == HouseKind::Dark ? cellHash(ix, iy, z, kSaltHouse)
                                                 : cellHash(ax, ay, 0, kSaltHouse);
    }

    /// A storey's piece is fitted to the band less a centimetre, so its top
    /// cap sits just under the chunk's own wall top and the two never fight.
    [[nodiscard]] float heightScale(const PieceSpec& spec) const noexcept {
        return spec.height > 0.01F ? (render::kBandHeight - 0.01F) / spec.height : 1.0F;
    }

    [[nodiscard]] std::uint16_t indexOf(PieceRole role, std::uint8_t variant = 0) const noexcept {
        return static_cast<std::uint16_t>(std::max(0, catalogue_.pieceIndex(role, variant)));
    }

    void emit(StaticPlacement placement) {
        ++out_.stats.byRole[static_cast<std::size_t>(placement.role)];
        placement.instance.role = static_cast<std::uint8_t>(placement.role);
        placement.instance.mode = placement.mode;
        if (!placement.gradient && !placement.bilinear) {
            placement.instance.tint2 = placement.instance.tint;
            placement.instance.gradientFrom = 0.0F;
            placement.instance.gradientTo = 0.0F;
        }
        if (!placement.bilinear && !placement.alongZ) {
            placement.instance.tint3 = placement.instance.tint;
            placement.instance.tint4 = placement.instance.tint2;
            placement.instance.gradientFromZ = 0.0F;
            placement.instance.gradientToZ = 0.0F;
        }
        out_.placements.push_back(std::move(placement));
    }

    /// A piece laid along a face run over [a0, a1] with its outdoor finish
    /// facing out when `frontOut`, its local z = 0 plane `standoff` out from
    /// the face, standing on `yBase`.
    void facePiece(const FaceRun& run, PieceRole role, const PieceSpec& spec, float a0, float a1,
                   const FaceOpts& o) {
        // A quad stood ACROSS always shows its one face out and runs from
        // the a1 end along its local Z; the others turn to show the finish
        // asked for.
        const bool flip = spec.across || spec.frontNegZ != o.frontOut;
        const float aOrigin = flip ? a1 : a0;
        StaticPlacement p;
        p.role = role;
        p.gradient = o.light.gradient;
        p.flipped = flip;
        p.alongZ = spec.across;
        p.instance.gradientFrom = spec.across ? 0.0F : (spec.upright ? spec.minX : 0.0F);
        p.instance.gradientTo = spec.across ? 0.0F : (spec.upright ? spec.maxX : spec.width);
        p.instance.piece = indexOf(spec.role, spec.variant);
        p.instance.position =
            Vec3{run.baseX + kTangentX[run.side] * aOrigin + kNormalX[run.side] * o.standoff,
                 o.yBase + spec.lift,
                 run.baseZ + kTangentZ[run.side] * aOrigin + kNormalZ[run.side] * o.standoff};
        p.instance.yaw = wrapYaw(yawOf(run.side) + (spec.across ? kHalfPi : (flip ? kPi : 0.0F)) +
                                 spec.yawOffset);
        const float height = o.height > 0.0F ? o.height : render::kBandHeight - 0.01F;
        if (spec.across) {
            // Rolled a quarter turn about its Z: local X up, local Z along
            // the face (from the a1 end), its face out; the flare leans the
            // top outward. The blend runs along Z.
            p.instance.roll = kHalfPi + o.flareDegrees * kDegToRad;
            const float thick = spec.twoSided ? -spec.scale : spec.scale;
            p.instance.scale = Vec3{height / std::max(0.01F, spec.maxX - spec.minX) * spec.scale, thick,
                                    (a1 - a0) / std::max(0.01F, spec.maxZ - spec.minZ) * spec.scale};
            p.instance.gradientFromZ = spec.minZ;
            p.instance.gradientToZ = spec.maxZ;
        } else if (spec.upright) {
            // A flat quad on its edge: local Z up (a quarter turn about X
            // brings +Y, its face, to -Z), so the height is its Z scale. A
            // flare tips the top outward. An extent that does not start at
            // the origin (the flag piece) is brought back to it.
            p.instance.pitch = -kHalfPi - o.flareDegrees * kDegToRad;
            const float depth = std::max(0.01F, spec.maxZ - spec.minZ);
            const float thick = spec.twoSided ? -spec.scale : spec.scale;
            const float sx = (a1 - a0) / std::max(0.01F, spec.maxX - spec.minX) * spec.scale;
            const float sz = height / depth * spec.scale;
            p.instance.scale = Vec3{sx, thick, sz};
            const float back = (flip ? 1.0F : -1.0F) * spec.minX * sx;
            p.instance.position.x += kTangentX[run.side] * back;
            p.instance.position.z += kTangentZ[run.side] * back;
            p.instance.position.y -= spec.minZ * sz;
        } else {
            const float ys = spec.height > 0.01F ? height / spec.height : 1.0F;
            const float thick = (spec.twoSided || o.twoSided) ? -spec.scale : spec.scale;
            p.instance.scale = Vec3{(a1 - a0) / spec.width * spec.scale, ys * spec.scale, thick};
        }
        p.instance.tint = mulTint(spec.tint, o.tint);
        p.instance.tint2 = p.instance.tint;
        p.selfLit = o.selfLit || spec.selfLit;
        p.lightX = o.light.firstX;
        p.lightY = o.light.firstY;
        p.lightX2 = o.light.gradient ? o.light.lastX : o.light.firstX;
        p.lightY2 = o.light.gradient ? o.light.lastY : o.light.firstY;
        p.endAX = o.light.gradient ? o.light.beforeX : o.light.firstX;
        p.endAY = o.light.gradient ? o.light.beforeY : o.light.firstY;
        p.endBX = o.light.gradient ? o.light.afterX : o.light.firstX;
        p.endBY = o.light.gradient ? o.light.afterY : o.light.firstY;
        p.endAT = o.light.gradient ? o.light.firstT : 0.0F;
        p.endBT = o.light.gradient ? o.light.lastT : 0.0F;
        p.lightZ = run.z;
        p.facing = (run.side == kNorth || run.side == kSouth) ? render::kFacingY
                                                              : render::kFacingX;
        p.radius = std::max(a1 - a0, height) + 1.0F;
        emit(std::move(p));
    }

    /// The light of a piece over ONE cell (no blend).
    [[nodiscard]] static FaceLight cellLight(std::int32_t x, std::int32_t y) noexcept {
        FaceLight l;
        l.firstX = l.lastX = l.beforeX = l.afterX = x;
        l.firstY = l.lastY = l.beforeY = l.afterY = y;
        return l;
    }

    /// The light of a piece cut from `from` to `to` along a run of `cells`
    /// cells from (x0, y0) stepping (dx, dy), in tiles from the run's start:
    /// at each cut, the two cell centres it falls between and its place
    /// between them. Past the run's ends, the end cell alone -- unless that
    /// end is `beyondA0` / `beyondA1` (a door jamb): then the cut falls
    /// between the end cell and the cell beyond it, which is the value the
    /// door frame's own light takes at its edge, so the two meet.
    [[nodiscard]] static FaceLight runLight(std::int32_t x0, std::int32_t y0, std::int32_t dx,
                                            std::int32_t dy, std::int32_t cells, float from,
                                            float to, bool beyondA0 = false,
                                            bool beyondA1 = false) noexcept {
        FaceLight l;
        const auto at = [&](float cut, std::int32_t& ax, std::int32_t& ay, std::int32_t& bx,
                            std::int32_t& by, float& t) {
            const float u = cut - 0.5F;
            std::int32_t a = static_cast<std::int32_t>(std::floor(u));
            std::int32_t b = a + 1;
            t = u - static_cast<float>(a);
            if (a < 0 && !beyondA0) {
                a = b = 0;
                t = 0.0F;
            } else if (b > cells - 1 && !beyondA1) {
                a = b = cells - 1;
                t = 0.0F;
            }
            ax = x0 + dx * a;
            ay = y0 + dy * a;
            bx = x0 + dx * b;
            by = y0 + dy * b;
        };
        at(from, l.firstX, l.firstY, l.beforeX, l.beforeY, l.firstT);
        at(to, l.lastX, l.lastY, l.afterX, l.afterY, l.lastT);
        l.gradient = true;
        return l;
    }

    /// The base point of a face plane: p(a) = base + tangent * a. For north
    /// and south faces the line is a row (its z coordinate); for east and
    /// west it is a column (its x coordinate). `lineCoord` is the plane's
    /// own coordinate (y for the north face of row y, y + 1 for its south
    /// face; x for the west face of column x, x + 1 for its east face).
    static void setBase(FaceRun& run, float lineCoord) noexcept {
        if (run.side == kNorth || run.side == kSouth) {
            run.baseX = 0.0F;
            run.baseZ = lineCoord;
        } else {
            run.baseX = lineCoord;
            run.baseZ = 0.0F;
        }
    }

    /// A face run set up on one cell's face (base plane and interval), for
    /// a piece hung on that face.
    [[nodiscard]] static FaceRun cellFace(std::int32_t x, std::int32_t y, std::int32_t z,
                                          int side) noexcept {
        FaceRun r;
        r.z = z;
        r.side = side;
        const bool rows = side == kNorth || side == kSouth;
        setBase(r, rows ? static_cast<float>(side == kNorth ? y : y + 1)
                        : static_cast<float>(side == kWest ? x : x + 1));
        cellInterval(side, x, y, r.a0, r.a1);
        r.firstX = r.lastX = x;
        r.firstY = r.lastY = y;
        return r;
    }

    /// The tangent interval of one cell's face: north faces read with x,
    /// south faces against it (so the run's local +X is always the piece's
    /// +X), east with y, west against it.
    static void cellInterval(int side, std::int32_t x, std::int32_t y, float& a0,
                             float& a1) noexcept {
        switch (side) {
            case kNorth:
                a0 = static_cast<float>(x);
                break;
            case kSouth:
                a0 = -static_cast<float>(x + 1);
                break;
            case kEast:
                a0 = static_cast<float>(y);
                break;
            default:
                a0 = -static_cast<float>(y + 1);
                break;
        }
        a1 = a0 + 1.0F;
    }

    /// The step along a side's run in a-order.
    static void runStep(int side, std::int32_t& dx, std::int32_t& dy) noexcept {
        switch (side) {
            case kNorth: dx = 1; dy = 0; break;
            case kSouth: dx = -1; dy = 0; break;
            case kEast: dx = 0; dy = 1; break;
            default: dx = 0; dy = -1; break;
        }
    }

    /// A piece stood at a point with a yaw: props, lamps, furniture. The
    /// scale is uniform unless given.
    void pointPiece(PieceRole role, const PieceSpec& spec, Vec3 at, float yaw,
                    std::int32_t lx, std::int32_t ly, std::int32_t lz, Rgba8 tint = Rgba8{},
                    Vec3 scale = Vec3{1.0F, 1.0F, 1.0F}, bool selfLit = false,
                    float radius = 2.0F) {
        StaticPlacement p;
        p.role = role;
        p.instance.piece = indexOf(spec.role, spec.variant);
        p.instance.position = Vec3{at.x, at.y + spec.lift, at.z};
        p.instance.yaw = wrapYaw(yaw + spec.yawOffset);
        p.instance.scale =
            Vec3{scale.x * spec.scale, scale.y * spec.scale, scale.z * spec.scale};
        p.instance.tint = mulTint(spec.tint, tint);
        p.selfLit = selfLit || spec.selfLit;
        p.lightX = p.lightX2 = p.endAX = p.endBX = lx;
        p.lightY = p.lightY2 = p.endAY = p.endBY = ly;
        p.lightZ = lz;
        p.facing = 1.0F;
        p.radius = radius;
        // A thing with volume is shaded by its own normals; a lamp is its
        // own light and stays flat.
        p.mode = p.selfLit ? kDrawPlain : kDrawShaded;
        emit(std::move(p));
    }

    /// A flat quad (the thin plaster wall: 2.5 x 3 in its local XY, its face
    /// on +Z) centred on a point, `w` wide and `h` tall, turned to `yaw`,
    /// drawn both sides: a flame.
    void flameQuad(const PieceSpec& spec, Vec3 centre, float w, float h, float yaw, Rgba8 tint,
                   std::int32_t lx, std::int32_t ly, std::int32_t lz) {
        const float sx = w / std::max(0.01F, spec.width);
        const float sy = h / std::max(0.01F, spec.height);
        // The quad's origin is its bottom-left corner: half a width back
        // along its own +X (turned by the yaw), half a height down.
        const float c = std::cos(yaw);
        const float s = std::sin(yaw);
        // Local +X at clockwise yaw: (cos, sin) in scene XZ.
        const Vec3 at{centre.x - 0.5F * w * c, centre.y - 0.5F * h, centre.z - 0.5F * w * s};
        pointPiece(PieceRole::Flame, spec, at, yaw, lx, ly, lz, tint, Vec3{sx, sy, -1.0F}, true,
                   1.5F);
        // A halo: the adapter draws its own vertex-coloured fan over this
        // local extent instead of the piece's mesh -- local X spans the
        // width and local Y the height (the adapter reads the Z span as Y
        // for this mode) -- so the falloff is geometry and the old software twin
        // and the GL exe draw the same disc. A billboard: the world scene
        // turns it to the eye about its centre every frame, so it is never
        // seen edge-on as a bright bar at arm's length.
        StaticPlacement& p = out_.placements.back();
        p.mode = kDrawHalo;
        p.instance.mode = kDrawHalo;
        p.instance.gradientFrom = 0.0F;
        p.instance.gradientTo = spec.width;
        p.instance.gradientFromZ = 0.0F;
        p.instance.gradientToZ = spec.height;
        p.billboard = true;
        p.anchor = centre;
    }

    /// One flame quad at a point, faced to the eye by the world scene: the
    /// light in a lamp. (It was a crossed pair; the second quad's edge-on
    /// bar was what a body saw walking past a lantern.)
    void flameAt(Vec3 centre, float w, float h, Rgba8 tint, std::int32_t lx, std::int32_t ly,
                 std::int32_t lz) {
        const PieceSpec* flame = catalogue_.piece(PieceRole::Flame);
        if (flame == nullptr) {
            return;
        }
        flameQuad(*flame, centre, w, h, 0.0F, tint, lx, ly, lz);
    }

    // --- doors, found first ---------------------------------------------

    /// One door gap: `w` walkable cells from (x, y) along X (or along Y),
    /// in a wall line, with the street on `side`. Two or three cells wide
    /// is a door; four to six is a gate.
    struct DoorGap {
        std::int32_t x = 0, y = 0, z = 0, w = 0;
        bool alongX = true;
        int side = kNorth;
        [[nodiscard]] bool gate() const noexcept { return w > 3; }
    };

    static constexpr std::int32_t kMaxGate = 8;

    /// A walkable cell open to both north and south: a hole in an X-line.
    [[nodiscard]] bool gapCellX(std::int32_t x, std::int32_t y, std::int32_t z) const noexcept {
        return isWalkableForm(tiles_, x, y, z) && isOpenish(tiles_, x, y - 1, z) &&
               isOpenish(tiles_, x, y + 1, z);
    }

    [[nodiscard]] bool gapCellY(std::int32_t x, std::int32_t y, std::int32_t z) const noexcept {
        return isWalkableForm(tiles_, x, y, z) && isOpenish(tiles_, x - 1, y, z) &&
               isOpenish(tiles_, x + 1, y, z);
    }

    /// The door rule, run before the walls so the wall runs can stop dead at
    /// a jamb and the reveal pieces can start behind the frame.
    void findDoors() {
        const std::int32_t zLo = std::max(0, catalogue_.minBand());
        for (std::int32_t z = zLo; z < tiles_.sizeZ(); ++z) {
            for (std::int32_t y = 1; y + 1 < tiles_.sizeY(); ++y) {
                std::int32_t x = 0;
                while (x < tiles_.sizeX()) {
                    if (!gapCellX(x, y, z)) {
                        ++x;
                        continue;
                    }
                    std::int32_t x1 = x;
                    while (x1 + 1 < tiles_.sizeX() && gapCellX(x1 + 1, y, z)) {
                        ++x1;
                    }
                    const std::int32_t w = x1 - x + 1;
                    if (w >= 2 && w <= kMaxGate && isWall(tiles_, x - 1, y, z) &&
                        isWall(tiles_, x1 + 1, y, z) && isWall(tiles_, x - 2, y, z) &&
                        isWall(tiles_, x1 + 2, y, z) && wallClassAt(x - 1, y, z) != WallClass::None) {
                        const bool outN = !cellRoofed(tiles_, x, y - 1, z);
                        const bool outS = !cellRoofed(tiles_, x, y + 1, z);
                        if (outN != outS) {
                            DoorGap gap;
                            gap.x = x;
                            gap.y = y;
                            gap.z = z;
                            gap.w = w;
                            gap.alongX = true;
                            gap.side = outN ? kNorth : kSouth;
                            for (std::int32_t gx = x; gx <= x1; ++gx) {
                                gapOf_.emplace(cellKey(z, 0, gx, y), doors_.size());
                            }
                            doors_.push_back(gap);
                        }
                    }
                    x = x1 + 1;
                }
            }
            for (std::int32_t x = 1; x + 1 < tiles_.sizeX(); ++x) {
                std::int32_t y = 0;
                while (y < tiles_.sizeY()) {
                    if (!gapCellY(x, y, z)) {
                        ++y;
                        continue;
                    }
                    std::int32_t y1 = y;
                    while (y1 + 1 < tiles_.sizeY() && gapCellY(x, y1 + 1, z)) {
                        ++y1;
                    }
                    const std::int32_t w = y1 - y + 1;
                    if (w >= 2 && w <= kMaxGate && isWall(tiles_, x, y - 1, z) &&
                        isWall(tiles_, x, y1 + 1, z) && isWall(tiles_, x, y - 2, z) &&
                        isWall(tiles_, x, y1 + 2, z) && wallClassAt(x, y - 1, z) != WallClass::None) {
                        const bool outW = !cellRoofed(tiles_, x - 1, y, z);
                        const bool outE = !cellRoofed(tiles_, x + 1, y, z);
                        if (outW != outE) {
                            DoorGap gap;
                            gap.x = x;
                            gap.y = y;
                            gap.z = z;
                            gap.w = w;
                            gap.alongX = false;
                            gap.side = outE ? kEast : kWest;
                            for (std::int32_t gy = y; gy <= y1; ++gy) {
                                gapOf_.emplace(cellKey(z, 0, x, gy), doors_.size());
                            }
                            doors_.push_back(gap);
                        }
                    }
                    y = y1 + 1;
                }
            }
        }
    }

    /// The door gap a cell belongs to, or null.
    [[nodiscard]] const DoorGap* gapAt(std::int32_t x, std::int32_t y, std::int32_t z) const {
        const auto found = gapOf_.find(cellKey(z, 0, x, y));
        return found == gapOf_.end() ? nullptr : &doors_[found->second];
    }

    /// The facade plane of a gap as a face run over the gap's interval
    /// [lo, hi], and its west (or north) jamb cell. `room` asks for the
    /// wall's OTHER face instead: the gap row's room edge, looking into the
    /// room, read in that side's own a-order -- the plane the frame's
    /// second set of posts stands in.
    [[nodiscard]] FaceRun gapFace(const DoorGap& gap, float& lo, float& hi, std::int32_t& jambX,
                                  std::int32_t& jambY, bool room = false) const noexcept {
        FaceRun r;
        r.z = gap.z;
        r.side = room ? opposite(gap.side) : gap.side;
        float dummy = 0.0F;
        jambX = gap.x;
        jambY = gap.y;
        if (gap.alongX) {
            // The plane: the gap row's north or south edge, whichever this
            // face is.
            setBase(r, static_cast<float>(r.side == kNorth ? gap.y : gap.y + 1));
            const std::int32_t x1 = gap.x + gap.w - 1;
            if (r.side == kNorth) {
                cellInterval(kNorth, gap.x, gap.y, lo, dummy);
                cellInterval(kNorth, x1, gap.y, dummy, hi);
            } else {
                cellInterval(kSouth, x1, gap.y, lo, dummy);
                cellInterval(kSouth, gap.x, gap.y, dummy, hi);
            }
            jambX = gap.x - 1;
        } else {
            setBase(r, static_cast<float>(r.side == kWest ? gap.x : gap.x + 1));
            const std::int32_t y1 = gap.y + gap.w - 1;
            if (r.side == kEast) {
                cellInterval(kEast, gap.x, gap.y, lo, dummy);
                cellInterval(kEast, gap.x, y1, dummy, hi);
            } else {
                cellInterval(kWest, gap.x, y1, lo, dummy);
                cellInterval(kWest, gap.x, gap.y, dummy, hi);
            }
            jambY = gap.y - 1;
        }
        r.firstX = r.lastX = gap.x;
        r.firstY = r.lastY = gap.y;
        return r;
    }

    /// The gates and the leaves: a post and a lintel for a gate (no frame
    /// fits a four-tile mouth without walling half of it), and a leaf hung
    /// open on each jamb of a door. THE DOOR'S OWN FRAME IS NOT HERE ANY
    /// MORE -- it is the timber jambs() stands. The kit's door wall stood
    /// here once, stretched over the gap: its own grey surround round a
    /// hole narrower than the gap, a plaster margin either side, and the
    /// post at the gap's edge a third of a metre outboard of the opening it
    /// was meant to be the edge of. A pilaster pair, not a jamb.
    void doors() {
        const PieceSpec* leaf = catalogue_.piece(PieceRole::DoorLeaf);
        const PieceSpec* beam = catalogue_.piece(PieceRole::DoorPost);
        const PieceSpec* gatePost = catalogue_.piece(PieceRole::GatePost);
        const PieceSpec* lintel = catalogue_.piece(PieceRole::Joist);
        for (const DoorGap& gap : doors_) {
            float lo = 0.0F, hi = 0.0F;
            std::int32_t jambX = 0, jambY = 0;
            const FaceRun r = gapFace(gap, lo, hi, jambX, jambY);
            const MaterialRule* jamb = rule(jambX, jambY, gap.z);
            const std::int32_t farX = gap.x + (gap.alongX ? gap.w - 1 : 0);
            const std::int32_t farY = gap.y + (gap.alongX ? 0 : gap.w - 1);
            // Lit across the gap in the facade's own a-order, and at each
            // edge between the last gap cell and the jamb beyond it: the
            // value the wall's piece takes where it meets the frame.
            std::int32_t gdx = 0, gdy = 0;
            runStep(gap.side, gdx, gdy);
            const bool forward = gdx + gdy > 0;
            const FaceLight light = runLight(forward ? gap.x : farX, forward ? gap.y : farY, gdx, gdy, gap.w,
                                             0.0F, static_cast<float>(gap.w), true, true);
            const Rgba8 outTint = jamb != nullptr ? jamb->tint : Rgba8{};
            const float yBase = render::bandSurface(gap.z);
            ++out_.stats.doorGaps;

            if (gap.gate()) {
                // A gate: no frame fits a four-tile mouth without walling
                // half of it. A post at each jamb, a beam across.
                if (gatePost != nullptr) {
                    for (int end = 0; end < 2; ++end) {
                        const float a = end == 0 ? lo + 0.2F : hi - 0.2F;
                        const Vec3 at{r.baseX + kTangentX[r.side] * a + kNormalX[r.side] * 0.1F, yBase,
                                      r.baseZ + kTangentZ[r.side] * a + kNormalZ[r.side] * 0.1F};
                        pointPiece(PieceRole::GatePost, *gatePost, at, yawOf(r.side),
                                   end == 0 ? gap.x : farX, end == 0 ? gap.y : farY, gap.z, outTint,
                                   Vec3{1.0F, (render::kBandHeight - 0.05F) /
                                                  std::max(0.1F, gatePost->height),
                                        1.0F},
                                   false, 3.5F);
                    }
                }
                if (lintel != nullptr) {
                    beamAlong(r, lo, hi, yBase + kGateLintelLift, 0.1F, outTint, light, gap.z);
                }
                continue;
            }
            // The leaves: one on each jamb, hinged just inside the street
            // post's inner face at its back corner, swung inward to lie
            // along the reveal.
            if (leaf != nullptr) {
                const float leafLength = std::max(0.1F, leaf->maxX - leaf->minX);
                // Its top under the lintel's collars (kLeafTop).
                const float leafTall =
                    leaf->height > 0.01F ? (kLeafTop - leaf->lift) / leaf->height : 1.0F;
                // Where the hinge falls along the facade's normal: the
                // street post's back (the finish's face less half the
                // post's section) less a hair, or, with no post in the
                // catalogue, a little behind the facade plane as before.
                const float hingeOut =
                    beam != nullptr ? finishOf(jambX, jambY, gap.z, gap.side).proud -
                                          0.5F * std::max(0.01F, coreOf(*beam) * beam->scale) - kLeafOffPost
                                    : -kLeafOffFacade;
                for (int end = 0; end < 2; ++end) {
                    const float off = 0.5F * (leaf->maxZ - leaf->minZ) + kLeafOffReveal;
                    // P15+ STAGE ROUND 2: SWUNG RIGHT BACK. Lying along the
                    // reveal, the far leaf faced anyone coming down the
                    // street and filled the opening: the Gull's door read
                    // shut and you walked through it. Where the room's own
                    // floor is behind the jamb, the leaf is hung at the
                    // reveal's room end and swung flat against the room's
                    // wall, so an open door looks open from the street.
                    {
                        const std::int32_t tx = static_cast<std::int32_t>(kTangentX[r.side]);
                        const std::int32_t ty = static_cast<std::int32_t>(kTangentZ[r.side]);
                        const std::int32_t jx = end == 0 ? gap.x - tx : farX + tx;
                        const std::int32_t jy = end == 0 ? gap.y - ty : farY + ty;
                        const std::int32_t roomX = jx - kSideDx[gap.side];
                        const std::int32_t roomY = jy - kSideDy[gap.side];
                        if (isFloor(tiles_, roomX, roomY, gap.z)) {
                            const float depth = hingeOut - leafLength - off;
                            const float a = end == 0 ? lo : hi;
                            const Vec3 hinge{r.baseX + kTangentX[r.side] * a + kNormalX[r.side] * depth,
                                             yBase + leaf->lift,
                                             r.baseZ + kTangentZ[r.side] * a + kNormalZ[r.side] * depth};
                            const float yaw = yawOf(r.side) + (end == 0 ? kPi : 0.0F);
                            pointPiece(PieceRole::DoorLeaf, *leaf, hinge, yaw, end == 0 ? gap.x : farX,
                                       end == 0 ? gap.y : farY, gap.z, outTint, Vec3{1.0F, leafTall, 1.0F},
                                       false, 2.5F);
                            continue;
                        }
                    }
                    // The hinge: the leaf's inner face on the opening's
                    // edge, the plane of the post's inner face.
                    const float a = end == 0 ? lo + off : hi - off;
                    Vec3 hinge{r.baseX + kTangentX[r.side] * a + kNormalX[r.side] * hingeOut,
                               yBase + leaf->lift,
                               r.baseZ + kTangentZ[r.side] * a + kNormalZ[r.side] * hingeOut};
                    // The leaf's local +X runs from the hinge along the
                    // leaf: a quarter turn from the facade's tangent, into
                    // the building. The far jamb's leaf is TURNED a half
                    // turn and hung from its far end rather than mirrored:
                    // a mirrored piece is drawn both-sided, and the back
                    // faces of the leaf's edge showed as a red seam from
                    // the street. Turned, it is culled like everything
                    // else and shows its other face, which a swung-open
                    // pair does anyway.
                    float yaw = yawOf(r.side) + kHalfPi;
                    if (end == 1) {
                        yaw += kPi;
                        hinge.x -= kNormalX[r.side] * leafLength;
                        hinge.z -= kNormalZ[r.side] * leafLength;
                    }
                    pointPiece(PieceRole::DoorLeaf, *leaf, hinge, yaw, end == 0 ? gap.x : farX,
                               end == 0 ? gap.y : farY, gap.z, outTint, Vec3{1.0F, leafTall, 1.0F},
                               false, 2.5F);
                }
            }
        }
    }

    /// THE FRAME, 2026-09-25, second cut. A door has exactly two jambs and
    /// they are the two wall cells the door rule already demands: the cell
    /// hard against the left of the opening and the cell hard against its
    /// right. On each of them, ON EACH FACE OF THE WALL, stands the kit's
    /// strapped timber post at its own section -- a quarter of a metre,
    /// not the metre the cell is -- its inner face ON the edge of the
    /// opening, its section straddling that face's finish (half in the
    /// plaster, half proud of it), the threshold to the head; a beam lies
    /// across the two heads. Between the street post and the room post the
    /// reveal is the wall's plaster a hair inboard of the posts' faces
    /// (walls()), so the post IS the edge of the reveal: no strip of
    /// plaster between the timber and the opening, no kit surround round
    /// the hole. Over the head the wall's own finish closes the frontage
    /// to the storey top on both faces -- brick over a brick door, boards
    /// over a boarded one, plaster over a rendered one -- and a plaster
    /// soffit lies across the head between the two lintels, so the lintel
    /// course is a closed box from every side and from below.
    ///
    /// The chunk mesher takes the same two cells' boxes out under the head
    /// (door_jambs.hpp is the one test both read), which is what lets the
    /// beam be thin. The frame's timber wears its own oak, not the wall's
    /// tint: a granite-grey post under a lantern read as unlit. Each post
    /// is lit at the cut between its jamb cell and the gap cell beside it,
    /// the value the wall's own piece ends on, with the wall's facing, so
    /// the timber takes the lamp exactly as the plaster it stands in does.
    /// A GATE keeps its own posts and beam (doors()): four cells of mouth
    /// is not a door frame.
    void jambs() {
        const PieceSpec* beam = catalogue_.piece(PieceRole::DoorPost);
        if (beam == nullptr || doors_.empty()) {
            return;
        }
        const PieceSpec* lintel = catalogue_.piece(PieceRole::Lintel);
        const PieceSpec* soffit = catalogue_.piece(PieceRole::Soffit);
        // THE SHAFT, not the collars: the kit's strapped post is 0.209 m of
        // timber inside 0.261 m of iron, and the frame is placed by the
        // timber -- its inner face on the opening's edge, its back where
        // the reveal quad starts, the lintel's underside on the head. The
        // collars stand proud of all of that, as collars do.
        const float section = std::max(0.01F, coreOf(*beam) * beam->scale);
        const float sy = kDoorHeadHeight / std::max(0.01F, beam->height);
        for (const DoorGap& gap : doors_) {
            if (gap.gate()) {
                continue;
            }
            const float yBase = render::bandSurface(gap.z);
            const std::int32_t farX = gap.x + (gap.alongX ? gap.w - 1 : 0);
            const std::int32_t farY = gap.y + (gap.alongX ? 0 : gap.w - 1);
            // The two faces of the wall, the street's and the room's, each
            // in its own a-order; what each face's finish stands proud of
            // its plane by, kept for the soffit between them.
            FaceRun street;
            float streetLo = 0.0F, streetHi = 0.0F;
            float proudOf[2] = {kJambProudFallback, kJambProudFallback};
            Rgba8 soffitTint{};
            for (int face = 0; face < 2; ++face) {
                float lo = 0.0F, hi = 0.0F;
                std::int32_t westX = 0, westY = 0;
                const FaceRun r = gapFace(gap, lo, hi, westX, westY, face == 1);
                std::int32_t gdx = 0, gdy = 0;
                runStep(r.side, gdx, gdy);
                const bool forward = gdx + gdy > 0;
                // The gap cell at each end in a-order, and the jamb beyond
                // it.
                const std::int32_t gapX[2] = {forward ? gap.x : farX, forward ? farX : gap.x};
                const std::int32_t gapY[2] = {forward ? gap.y : farY, forward ? farY : gap.y};
                const std::int32_t cellX[2] = {gapX[0] - gdx, gapX[1] + gdx};
                const std::int32_t cellY[2] = {gapY[0] - gdy, gapY[1] + gdy};
                const Finish f = finishOf(cellX[0], cellY[0], gap.z, r.side);
                const float proud = f.proud;
                proudOf[face] = proud;
                if (face == 0) {
                    street = r;
                    streetLo = lo;
                    streetHi = hi;
                    const MaterialRule* m = rule(cellX[0], cellY[0], gap.z);
                    soffitTint = m != nullptr ? m->insideTint : Rgba8{};
                }
                // Lit across the gap in this face's a-order, and at each
                // edge between the last gap cell and the jamb beyond it:
                // the value the wall's piece takes where it meets the frame.
                const FaceLight light = runLight(gapX[0], gapY[0], gdx, gdy, gap.w, 0.0F,
                                                 static_cast<float>(gap.w), true, true);
                int stood = 0;
                for (int end = 0; end < 2; ++end) {
                    const std::int32_t cx = cellX[end];
                    const std::int32_t cy = cellY[end];
                    if (!doorPostAt(tiles_, cx, cy, gap.z)) {
                        // The mesher left this cell's box standing, so a
                        // thin beam would hide in it: nothing goes here,
                        // and the count says so.
                        if (face == 0) {
                            ++out_.stats.bareJambs;
                        }
                        continue;
                    }
                    ++stood;
                    // Its inner face on the edge of the opening, its whole
                    // section inside the jamb cell.
                    const float a = end == 0 ? lo - 0.5F * section : hi + 0.5F * section;
                    const Vec3 at{r.baseX + kTangentX[r.side] * a + kNormalX[r.side] * proud, yBase,
                                  r.baseZ + kTangentZ[r.side] * a + kNormalZ[r.side] * proud};
                    pointPiece(PieceRole::DoorPost, *beam, at, yawOf(r.side), cx, cy, gap.z, Rgba8{},
                               Vec3{1.0F, sy, 1.0F}, false, 2.5F);
                    // Lit at the cut between the jamb and the gap cell
                    // beside it -- the two cells averaged -- as the wall's
                    // piece is at that same cut; FACED, so its front and
                    // its inner face take the wall's own factors by their
                    // normals and the timber's depth reads.
                    faced(gapX[end], gapY[end]);
                }
                // The head beam: the posts' own strapped timber laid on its
                // side across the two heads, outer face to outer face, its
                // own section, its underside ON the head, so the two posts
                // and the beam are one timber. (The kit joist carried
                // three notches along its five metres, and squashed to a
                // door's width one of them sat on every lintel's face like
                // a stamp.) No jambs, no head: a beam on its own is a bar
                // across a doorway.
                if (lintel != nullptr && stood > 0) {
                    const float a0 = lo - section;
                    const float span = (hi + section) - a0;
                    const float lintelHalf = 0.5F * coreOf(*lintel) * lintel->scale;
                    const float lintelOut = proud + kLintelProud;
                    const Vec3 at{r.baseX + kTangentX[r.side] * a0 + kNormalX[r.side] * lintelOut,
                                  yBase + kDoorHeadHeight + lintelHalf - kLintelSink,
                                  r.baseZ + kTangentZ[r.side] * a0 + kNormalZ[r.side] * lintelOut};
                    // Its length is its local +Y; a quarter turn about X
                    // lays that along local +Z, and the yaw beamAlong()
                    // uses puts local +Z along the run's tangent. (The
                    // beam's hewn corners are squared at load -- the
                    // catalogue row asks for it, shaft_square.hpp -- so
                    // there is no turning it to hide one: turned either
                    // way, one cut sat on a bottom arris in plain view.)
                    pointPiece(PieceRole::Lintel, *lintel, at, yawOf(r.side) + 3.0F * kHalfPi, gapX[0],
                               gapY[0], gap.z, Rgba8{},
                               Vec3{1.0F, span / std::max(0.01F, lintel->height), 1.0F}, false,
                               span + 1.0F);
                    out_.placements.back().instance.pitch = kHalfPi;
                    faced(gapX[1], gapY[1]);
                }
                // The wall over the head, in this face's own finish, from
                // just over the head (inside the lintel's body) to the
                // storey top over the whole gap, in the plane of the finish
                // beside it. It runs to exactly where the wall's own piece
                // beside each jamb ends (walls() retracts that end into the
                // post: a hair for a thin quad, kBoxRetract for a kit box),
                // abutting it -- an overlap fought at the stagger's two
                // millimetres, a gap showed the stone course behind. And
                // behind that seam, its backing (kHeaderBack): the finish
                // again three centimetres back, on over the whole jamb cell
                // at each end (kHeaderBackReach), from over the soffit to
                // the storey top, so whatever an edge-to-edge join lets
                // through, at any angle, shows plaster and not the hollow.
                if (f.spec != nullptr) {
                    const float overA0 = retractAt(cellX[0], cellY[0], r.side, gap.z);
                    const float overA1 = retractAt(cellX[1], cellY[1], r.side, gap.z);
                    FaceOpts o;
                    o.frontOut = f.frontOut;
                    o.standoff = f.standoff;
                    o.yBase = yBase + kDoorHeadHeight + kHeaderInset;
                    o.height = render::kBandHeight - 0.01F - kDoorHeadHeight - kHeaderInset;
                    o.tint = f.tint;
                    o.light = light;
                    facePiece(r, f.role, *f.spec, lo - overA0, hi + overA1, o);
                    o.standoff -= kHeaderBack;
                    o.yBase = yBase + kDoorHeadCut;
                    o.height = render::kBandHeight - 0.01F - kDoorHeadCut;
                    facePiece(r, f.role, *f.spec, lo - kHeaderBackReach, hi + kHeaderBackReach, o);
                }
            }
            // The soffit: the plaster ceiling piece laid face down across
            // the opening three centimetres over the head
            // (kDoorSoffitHeight), from the street lintel's centre plane to
            // the room lintel's, over the whole gap: it runs INTO each
            // beam's body, crossing the back face three centimetres over
            // the underside (level with it and ending at the back face the
            // join leaked a black hairline; beneath it four millimetres
            // apart it fought), and the beams stand three centimetres
            // proud of it. With the wall over the head closed on both faces
            // and backed, the reveals closing the sides and the jamb cells'
            // own boxes cut to over the soffit, the course over the door is
            // a box that shows nothing but its finish from anywhere a body
            // can stand.
            if (soffit != nullptr) {
                const float outN = proudOf[0] + kLintelProud;
                const float inN = -(1.0F + proudOf[1] + kLintelProud);
                // Across the opening and on past each reveal into the jamb
                // cell's own stone course over the head, so its edge is
                // buried and the reveal quad crosses it as a clean line.
                const float aA = streetLo + kRevealFlush - kSoffitBury;
                const float aB = streetHi - kRevealFlush + kSoffitBury;
                const float xA = street.baseX + kTangentX[street.side] * aA + kNormalX[street.side] * outN;
                const float zA = street.baseZ + kTangentZ[street.side] * aA + kNormalZ[street.side] * outN;
                const float xB = street.baseX + kTangentX[street.side] * aB + kNormalX[street.side] * inN;
                const float zB = street.baseZ + kTangentZ[street.side] * aB + kNormalZ[street.side] * inN;
                soffitQuad(*soffit, std::min(xA, xB), std::min(zA, zB), std::max(xA, xB), std::max(zA, zB),
                           yBase + kDoorSoffitHeight, soffitTint, gap.x, gap.y, farX, farY, gap.z);
            }
        }
    }

    /// The frame's timber, just placed: lit as the average of its own cell
    /// and (x2, y2) -- the cut the wall's piece ends on -- and FACED
    /// (kDrawFaced, scene.hpp): its facing factor left at one for the
    /// shader to set per face by the normal, as the chunk's own faces are.
    void faced(std::int32_t x2, std::int32_t y2) {
        StaticPlacement& p = out_.placements.back();
        p.lightX2 = x2;
        p.lightY2 = y2;
        p.facing = 1.0F;
        p.mode = kDrawFaced;
        p.instance.mode = kDrawFaced;
    }

    /// A flat quad laid face down over a rectangle of the scene's XZ, its
    /// underside at exactly `y` (the piece's own lift is not applied: the
    /// caller names the plane), lit as an underside averaged over the cells
    /// (lx0..lx1, ly0..ly1): the soffit over a doorway.
    void soffitQuad(const PieceSpec& spec, float x0, float z0, float x1, float z1, float y,
                    Rgba8 tint, std::int32_t lx0, std::int32_t ly0, std::int32_t lx1,
                    std::int32_t ly1, std::int32_t lz) {
        const float sx = (x1 - x0) / std::max(0.01F, spec.maxX - spec.minX);
        const float sz = (z1 - z0) / std::max(0.01F, spec.maxZ - spec.minZ);
        StaticPlacement p;
        p.role = PieceRole::Soffit;
        p.instance.piece = indexOf(spec.role, spec.variant);
        p.instance.position = Vec3{x0 - spec.minX * sx * spec.scale, y, z0 - spec.minZ * sz * spec.scale};
        p.instance.yaw = wrapYaw(spec.yawOffset);
        p.instance.scale = Vec3{sx * spec.scale, spec.flipY ? -spec.scale : spec.scale, sz * spec.scale};
        p.instance.tint = mulTint(spec.tint, tint);
        p.lightX = p.endAX = p.endBX = lx0;
        p.lightY = p.endAY = p.endBY = ly0;
        p.lightX2 = lx1;
        p.lightY2 = ly1;
        p.lightZ = lz;
        p.facing = render::kUndersideLift;
        p.radius = std::max(x1 - x0, z1 - z0) + 1.0F;
        emit(std::move(p));
    }

    /// A beam laid along a face run at [a0, a1] on the run's plane
    /// (`standoff` out), its centre at `y`: a gate's lintel, a gunwale.
    void beamAlong(const FaceRun& r, float a0, float a1, float y, float standoff, Rgba8 tint,
                   const FaceLight& light, std::int32_t z, PieceRole role = PieceRole::Joist) {
        const PieceSpec* beam = catalogue_.piece(role);
        if (beam == nullptr) {
            return;
        }
        // The kit beam runs along its local +Z from its origin; at yaw 0
        // that is south, so three quarter turns clockwise put it along the
        // run's tangent.
        StaticPlacement p;
        p.role = role;
        p.instance.piece = indexOf(role);
        p.instance.position = Vec3{r.baseX + kTangentX[r.side] * a0 + kNormalX[r.side] * standoff,
                                   y + beam->lift,
                                   r.baseZ + kTangentZ[r.side] * a0 + kNormalZ[r.side] * standoff};
        p.instance.yaw = wrapYaw(yawOf(r.side) + 3.0F * kHalfPi + beam->yawOffset);
        // Its section at the catalogue scale; its length the span exactly.
        p.instance.scale = Vec3{beam->scale, beam->scale, (a1 - a0) / std::max(0.01F, beam->maxZ - beam->minZ)};
        p.instance.tint = mulTint(beam->tint, tint);
        p.gradient = light.gradient;
        // The beam's local Z runs the span: the blend is along it, which
        // the adapter takes as a Z gradient.
        p.instance.gradientFrom = 0.0F;
        p.instance.gradientTo = 0.0F;
        p.bilinear = light.gradient;
        p.instance.gradientFromZ = beam->minZ;
        p.instance.gradientToZ = beam->maxZ;
        // Its four corners in the piece's order (min/min, max/min,
        // min/max, max/max): the a0 end at local Z = 0, the a1 end at
        // the far end.
        p.lightX = p.lightX2 = light.firstX;
        p.lightY = p.lightY2 = light.firstY;
        p.endAX = p.endBX = light.lastX;
        p.endAY = p.endBY = light.lastY;
        p.lightZ = z;
        p.facing = 1.0F;
        p.radius = (a1 - a0) + 1.0F;
        emit(std::move(p));
    }

    // --- walls ------------------------------------------------------------

    /// How far a reveal (a jamb face inside a door gap) starts behind the
    /// facade plane, so it clears the frame that stands in that plane.
    static constexpr float kRevealInset = 0.05F;

    void walls() {
        const PieceSpec* wall = catalogue_.piece(PieceRole::Wall);
        if (wall == nullptr) {
            return;
        }
        const PieceSpec* window = catalogue_.piece(PieceRole::WallWindow);
        const PieceSpec* cornerSpec = catalogue_.piece(PieceRole::WallCorner);
        const PieceSpec* timber = catalogue_.piece(PieceRole::WallTimber);
        const PieceSpec* hullSpec = catalogue_.piece(PieceRole::Hull);
        const PieceSpec* timberWindow = catalogue_.piece(PieceRole::WindowTimber);
        const PieceSpec* timberPane = catalogue_.piece(PieceRole::PaneTimber);
        const PieceSpec* plasterQuad = catalogue_.piece(PieceRole::WallPlaster);
        const PieceSpec* quayWall = catalogue_.piece(PieceRole::QuayWall);
        const PieceSpec* beam = catalogue_.piece(PieceRole::DoorPost);
        const RuleKnobs& knobs = catalogue_.knobs();

        std::vector<FaceRun> runs;
        std::map<std::uint64_t, std::size_t> runOf;
        scanRuns(runs, runOf, /*roofEdge=*/false);
        out_.stats.wallRuns = runs.size();

        // Corners: a cell with exactly two exposed adjacent sides, both out
        // of doors, brick-finished masonry, that ends a run on each.
        std::vector<Corner> corners;
        if (cornerSpec != nullptr) {
            for (std::int32_t z = std::max(0, catalogue_.minBand()); z < tiles_.sizeZ(); ++z) {
                for (std::int32_t y = 0; y < tiles_.sizeY(); ++y) {
                    for (std::int32_t x = 0; x < tiles_.sizeX(); ++x) {
                        if (!isWall(tiles_, x, y, z) || wallClassAt(x, y, z) != WallClass::Masonry ||
                            rule(x, y, z)->plasterOut) {
                            continue;
                        }
                        int exposed = 0;
                        bool has[4] = {false, false, false, false};
                        for (int s = 0; s < 4; ++s) {
                            has[s] = faceExposed(x, y, z, s);
                            exposed += has[s] ? 1 : 0;
                        }
                        if (exposed != 2) {
                            continue;
                        }
                        int side = -1;
                        for (int s = 0; s < 4; ++s) {
                            if (has[s] && has[(s + 1) & 3]) {
                                side = s;
                            }
                        }
                        if (side < 0 || !faceOutdoor(x, y, z, side) ||
                            !faceOutdoor(x, y, z, (side + 1) & 3)) {
                            continue;
                        }
                        const auto a = runOf.find(cellKey(z, side, x, y));
                        const auto b = runOf.find(cellKey(z, (side + 1) & 3, x, y));
                        if (a == runOf.end() || b == runOf.end()) {
                            continue;
                        }
                        // Both runs must end here as convex ends: a jamb is
                        // not a corner.
                        if (!runs[a->second].convexA1 || !runs[b->second].convexA0) {
                            continue;
                        }
                        Corner c;
                        c.x = x;
                        c.y = y;
                        c.z = z;
                        c.side = side;
                        c.material = tiles_.material(x, y, z);
                        const MaterialRule* r = rule(x, y, z);
                        c.tint = r != nullptr ? r->tint : Rgba8{};
                        c.runA = a->second;
                        c.runB = b->second;
                        runs[c.runA].cornerA1 = static_cast<int>(corners.size());
                        runs[c.runB].cornerA0 = static_cast<int>(corners.size());
                        corners.push_back(c);
                    }
                }
            }
            // The leg length: a corner's legs are the kit's own module
            // unless a run is too short to carry them, in which case both
            // legs shrink to the run's share.
            const auto share = [&runs, wall](std::size_t runIndex) {
                const FaceRun& r = runs[runIndex];
                const float len = r.a1 - r.a0;
                const int cornersOnRun = (r.cornerA0 >= 0 ? 1 : 0) + (r.cornerA1 >= 0 ? 1 : 0);
                return std::min(1.0F, len / (wall->width * static_cast<float>(std::max(1, cornersOnRun))));
            };
            for (Corner& c : corners) {
                c.s = std::min(share(c.runA), share(c.runB));
                placeCorner(c, *cornerSpec);
            }
        }

        for (const FaceRun& r : runs) {
            // A timber post is a pillar (posts()) and is not boarded, unless
            // it stands beside the water: a tarred core under its pile.
            if (r.post && !boardedPost(r.firstX, r.firstY, r.z)) {
                continue;
            }
            // The piece this run wears: boards for timber, the kit wall
            // otherwise -- and a plaster face is cut per tile, since plaster
            // has no pattern to stretch and the light then reads per cell
            // exactly as the chunk's own faces do.
            const bool boards = r.cls == WallClass::Timber && timber != nullptr;
            // A hull wears its own quad, boards across, when the catalogue
            // has one.
            const bool hullBoards = boards && r.hull && hullSpec != nullptr;
            const bool brickOut = r.brickOut;
            const bool plasterFace = !boards && !brickOut;
            // A masonry face at the harbour band with the water beside it
            // is a quay wall: the stone piece stood on edge, coping to
            // water, when the catalogue has one.
            const bool quay = r.cls == WallClass::Masonry && r.z == catalogue_.minBand() && quayWall != nullptr &&
                              isWater(tiles_, r.firstX + kSideDx[r.side], r.firstY + kSideDy[r.side], r.z);
            // A plaster face is the thin one-sided quad when the catalogue
            // has one (no brick back, no brick end at a corner), else the
            // kit wall's plaster side.
            const bool thinPlaster = plasterFace && plasterQuad != nullptr && !quay;
            const PieceSpec& piece = quay          ? *quayWall
                                     : hullBoards  ? *hullSpec
                                     : boards      ? *timber
                                     : thinPlaster ? *plasterQuad
                                                   : *wall;
            // A convex end extends by the piece's thickness less a hair, so
            // the end cap sits INSIDE the perpendicular piece's body rather
            // than on its surface plane, where the two would fight; a thin
            // quad extends to its standoff, where the perpendicular quad's
            // plane is, and the two meet at the corner.
            const float standoffOf = piece.standoffSet ? piece.standoff : piece.thickness * 0.5F;
            const float ext = thinPlaster ? standoffOf + 0.005F : std::max(0.0F, piece.thickness - 0.01F);
            const float legLen = wall->width - wall->thickness * 0.5F;
            float lo = r.a0;
            float hi = r.a1;
            if (r.cornerA0 >= 0) {
                lo += legLen * corners[static_cast<std::size_t>(r.cornerA0)].s;
            } else if (r.convexA0) {
                lo -= ext;
            }
            if (r.cornerA1 >= 0) {
                hi -= legLen * corners[static_cast<std::size_t>(r.cornerA1)].s;
            } else if (r.convexA1) {
                hi += ext;
            }
            // A jamb's reveal, where the door frame's post stands with its
            // inner face on the cell's own boundary plane (jambs()): the
            // quad runs from the street post's back to the room post's
            // back, a hair inboard of the posts' faces (kRevealFlush), so
            // the post is the edge of the reveal and nothing but timber and
            // plaster meets the eye at the opening. Any other reveal (a
            // gate's) starts behind the frame that stands in the facade
            // plane, as it always did.
            const bool jambReveal =
                r.reveal && beam != nullptr && doorPostAt(tiles_, r.firstX, r.firstY, r.z);
            // The run ends at a jamb that carries the frame's post: the
            // quad's end is inside the post, never the hair past it every
            // other cut overlaps by (that hair drew as a plaster line down
            // the post's inner face).
            const bool postA0 = r.gapA0 && beam != nullptr && doorPostAt(tiles_, r.firstX, r.firstY, r.z);
            const bool postA1 = r.gapA1 && beam != nullptr && doorPostAt(tiles_, r.lastX, r.lastY, r.z);
            if (jambReveal) {
                const DoorGap* g = gapAt(r.firstX + kSideDx[r.side], r.firstY + kSideDy[r.side], r.z);
                const float section = std::max(0.01F, coreOf(*beam) * beam->scale);
                // To the shaft's back, and on into the shaft by the rebate,
                // so the corner is closed inside the timber.
                const float outBack =
                    finishOf(r.firstX, r.firstY, r.z, g->side).proud - 0.5F * section - kRevealFlush;
                const float inBack = finishOf(r.firstX, r.firstY, r.z, opposite(g->side)).proud -
                                     0.5F * section - kRevealFlush;
                lo = r.a0 - (r.revealA0 ? outBack : inBack);
                hi = r.a1 + (r.revealA1 ? outBack : inBack);
            } else {
                if (r.revealA0) {
                    lo = r.a0 + kRevealInset;
                }
                if (r.revealA1) {
                    hi = r.a1 - kRevealInset;
                }
            }
            // A one-sided quad on an INDOOR face that ends at a door's jamb
            // extends past it too: the reveal's quad closes the slot behind
            // this one, and this one closes the slot behind the reveal's --
            // out of doors the frame's own body does that. At a jamb that
            // carries the door frame's post the post's body and the reveal
            // quad behind it close the slot on both faces, so this quad
            // stops at the opening's edge and shows no strip beside the
            // post.
            if ((boards || thinPlaster) && !r.outdoor) {
                if (r.gapA0 && !r.reveal && !doorPostAt(tiles_, r.firstX, r.firstY, r.z)) {
                    lo -= ext;
                }
                if (r.gapA1 && !r.reveal && !doorPostAt(tiles_, r.lastX, r.lastY, r.z)) {
                    hi += ext;
                }
            }
            if (hi - lo < 0.05F) {
                continue;
            }
            const std::int32_t cells = std::max(1, static_cast<std::int32_t>(std::lround(r.a1 - r.a0)));
            std::int32_t dx = 0, dy = 0;
            runStep(r.side, dx, dy);

            // The cut. Plaster is cut every two tiles: no pattern to
            // stretch, the light close to the chunk's own per-cell steps.
            // Brick is laid AT ITS OWN MODULE so the courses meet across
            // every seam: whole pieces at 1.0 and one filler at the far
            // end, or the last piece stretched a little when the remainder
            // is too short to be a piece of its own. Boards are cut to the
            // module too.
            // A run that ends at a door's jamb (and starts at no door) is
            // cut from the door, so the bay beside the door is a whole one
            // and the remainder falls at the far end.
            const bool fromFar = r.gapA1 && !r.gapA0;
            std::vector<float> cuts;
            cuts.push_back(lo);
            if (plasterFace) {
                // Every two cells, the cuts on the grid: a piece per pair,
                // the last one a single cell when the run is odd.
                for (std::int32_t c = 2; c < cells; c += 2) {
                    const float cut = fromFar ? r.a1 - static_cast<float>(c) : r.a0 + static_cast<float>(c);
                    if (cut > lo + 0.3F && cut < hi - 0.3F) {
                        cuts.push_back(cut);
                    }
                }
            } else {
                const float module = std::max(0.5F, piece.width);
                const float total = hi - lo;
                const int whole = static_cast<int>(std::floor(total / module + 1.0e-4F));
                const float rem = total - static_cast<float>(whole) * module;
                const auto cutAt = [&](int i) {
                    return fromFar ? hi - module * static_cast<float>(i) : lo + module * static_cast<float>(i);
                };
                if (whole == 0) {
                    // Shorter than a module: one piece, squeezed.
                } else if (rem < 0.35F * module) {
                    // The last whole piece stretches over the remainder.
                    for (int i = 1; i < whole; ++i) {
                        cuts.push_back(cutAt(i));
                    }
                } else {
                    for (int i = 1; i <= whole; ++i) {
                        cuts.push_back(cutAt(i));
                    }
                }
            }
            if (fromFar) {
                std::reverse(cuts.begin() + 1, cuts.end());
            }
            cuts.push_back(hi);
            const int k = static_cast<int>(cuts.size()) - 1;
            const bool windowOk = r.outdoor && r.cls == WallClass::Masonry && !r.hull && !quay;
            const bool timberWindowOk =
                r.outdoor && boards && !r.hull && !r.post && timberWindow != nullptr;
            const bool hullTopOpen =
                r.hull && tiles_.form(r.firstX, r.firstY, r.z + 1) == content::TileForm::Open;
            // The window rhythm counts the pieces that could carry one: on
            // a patterned (brick, board) run the whole modules only, so a
            // window is never a squeezed one; on plaster every piece wide
            // enough; never a piece carrying a corner extension (the window
            // piece is a box, and its brick end would show). Ranked from
            // the door's end when the run ends at a jamb, and there the
            // rhythm starts on the door's own bay: a window beside the door.
            const auto eligibleAt = [&](int i) {
                const float w = cuts[static_cast<std::size_t>(i) + 1] - cuts[static_cast<std::size_t>(i)];
                const bool whole = plasterFace ? w >= kWindowMinLength : std::fabs(w - piece.width) < 0.05F;
                const bool onExtension = (i == 0 && lo < r.a0 - 0.001F) || (i + 1 == k && hi > r.a1 + 0.001F);
                return whole && !onExtension;
            };
            std::vector<int> rank(static_cast<std::size_t>(k), -1);
            for (int j = 0, n = 0; j < k; ++j) {
                const int i = fromFar ? k - 1 - j : j;
                if (eligibleAt(i)) {
                    rank[static_cast<std::size_t>(i)] = n++;
                }
            }
            const int phase = (r.gapA0 || r.gapA1) ? 0 : knobs.windowEvery / 2;
            for (int i = 0; i < k; ++i) {
                const float pa0 = cuts[static_cast<std::size_t>(i)];
                const float pa1 = cuts[static_cast<std::size_t>(i) + 1];
                const float len = pa1 - pa0;
                // The cells under the piece: its light, and the window sits
                // over its middle one.
                const std::int32_t along = std::clamp(
                    static_cast<std::int32_t>(std::floor(pa0 + 0.5F * len - r.a0)), 0, cells - 1);
                const std::int32_t lx = r.firstX + dx * along;
                const std::int32_t ly = r.firstY + dy * along;
                PieceRole role = quay           ? PieceRole::QuayWall
                                 : hullBoards   ? PieceRole::Hull
                                 : boards       ? PieceRole::WallTimber
                                 : thinPlaster  ? PieceRole::WallPlaster
                                                : PieceRole::Wall;
                const PieceSpec* spec = &piece;
                // The window rhythm: one eligible piece in `windowEvery`
                // along the run, by rank -- the second, the fourth from a
                // plain end; the first, the third from a door -- and only
                // where a room stands behind the wall.
                const int rk = rank[static_cast<std::size_t>(i)];
                const bool rhythm = rk >= 0 && knobs.windowEvery > 0 && (rk % knobs.windowEvery) == phase;
                const bool roomBehind = isOpenish(tiles_, lx - kSideDx[r.side], ly - kSideDy[r.side], r.z);
                if (windowOk && window != nullptr && rhythm && roomBehind) {
                    role = PieceRole::WallWindow;
                    spec = window;
                }
                FaceOpts o;
                // A board or plaster quad has one face and it looks out; the
                // kit wall (and the window piece in it) shows its brick or
                // its plaster.
                o.frontOut = boards || brickOut || quay || (thinPlaster && spec == &piece);
                o.standoff = spec->standoffSet ? spec->standoff : spec->thickness * 0.5F;
                o.yBase = render::bandSurface(r.z);
                o.tint = r.tint;
                // Lit at each cut between the two cells it falls between;
                // at a jamb, between the jamb and the gap, where the frame
                // takes the same value.
                o.light = runLight(r.firstX, r.firstY, dx, dy, cells, pa0 - r.a0, pa1 - r.a0, r.gapA0,
                                   r.gapA1);
                if (r.hull) {
                    // The boards lean out only under an open top (the
                    // gunwale); under a deck they stand plumb.
                    o.flareDegrees = hullTopOpen ? knobs.hullFlareDegrees : 0.0F;
                    o.tint = mulTint(r.tint, knobs.hullTint);
                } else if (r.post) {
                    // A pile out of doors: tarred like a hull.
                    o.tint = mulTint(r.tint, knobs.hullTint);
                }
                // A thin quad overlaps whatever it meets by a hair, proud of
                // the kit pieces by a hair, every second one a hair more.
                // A jamb's reveal is the exception: a hair off the boundary
                // plane, cut exactly to the two posts' backs, no overlap --
                // past either end it would show in front of the post's
                // inner face.
                float qa0 = pa0;
                float qa1 = pa1;
                if (jambReveal) {
                    o.standoff = kRevealFlush;
                    o.twoSided = true;
                } else if (thinPlaster && spec == &piece) {
                    qa0 += (i == 0 && postA0) ? kCutOverlap : -kCutOverlap;
                    qa1 += (i == k - 1 && postA1) ? -kCutOverlap : kCutOverlap;
                    o.standoff += (i & 1) != 0 ? 2.0F * kCutStagger : kCutStagger;
                } else if (!r.reveal) {
                    // A kit box (the wall, a window) or a board quad ending
                    // at a jamb post retreats into the post (kBoxRetract).
                    if (i == 0 && postA0) {
                        qa0 += kBoxRetract;
                    }
                    if (i == k - 1 && postA1) {
                        qa1 -= kBoxRetract;
                    }
                }
                // What the header over the door must run to at this jamb.
                if (!r.reveal && i == 0 && postA0) {
                    jambEndRetract_[cellKey(r.z, r.side, r.firstX, r.firstY)] =
                        (thinPlaster && spec == &piece) ? kCutOverlap : kBoxRetract;
                }
                if (!r.reveal && i == k - 1 && postA1) {
                    jambEndRetract_[cellKey(r.z, r.side, r.lastX, r.lastY)] =
                        (thinPlaster && spec == &piece) ? kCutOverlap : kBoxRetract;
                }
                // A hung window on a timber storey, on the same rhythm.
                const bool hung = timberWindowOk && rhythm && roomBehind;
                if (hung && role == PieceRole::WallTimber) {
                    // THE SPILL (the night-light critic's third): the
                    // boards either side of a lit pane catch its candle.
                    // The module is cut in two at the window's centre --
                    // the seam falls behind the frame -- so each half has
                    // an end AT the pane, which the relight can warm with
                    // a small pool that dies toward the module's ends
                    // (StaticPlacement::spill, world_scene.cpp). One board
                    // lit at two ends could only wash flat.
                    const float mid = 0.5F * (pa0 + pa1);
                    FaceOpts before = o;
                    before.light = runLight(r.firstX, r.firstY, dx, dy, cells, pa0 - r.a0, mid - r.a0,
                                            r.gapA0, false);
                    facePiece(r, role, *spec, qa0, mid, before);
                    out_.placements.back().spill = true;
                    out_.placements.back().spillAtB = true;
                    houseOf(out_.placements.back(), lx, ly, lx - kSideDx[r.side], ly - kSideDy[r.side],
                            r.z);
                    FaceOpts after = o;
                    after.light = runLight(r.firstX, r.firstY, dx, dy, cells, mid - r.a0, pa1 - r.a0,
                                           false, r.gapA1);
                    facePiece(r, role, *spec, mid, qa1, after);
                    out_.placements.back().spill = true;
                    out_.placements.back().spillAtB = false;
                    houseOf(out_.placements.back(), lx, ly, lx - kSideDx[r.side], ly - kSideDy[r.side],
                            r.z);
                } else {
                    facePiece(r, role, *spec, qa0, qa1, o);
                }
                if (role == PieceRole::WallWindow) {
                    // The pane knows its household: the light law reads it
                    // off the hour at relight.
                    houseOf(out_.placements.back(), lx, ly, lx - kSideDx[r.side], ly - kSideDy[r.side],
                            r.z);
                }
                if (hung) {
                    const float mid = 0.5F * (pa0 + pa1);
                    const float out = o.standoff + timber->thickness + timberWindow->standoff;
                    const Vec3 at{r.baseX + kTangentX[r.side] * mid + kNormalX[r.side] * out,
                                  o.yBase + kTimberWindowLift,
                                  r.baseZ + kTangentZ[r.side] * mid + kNormalZ[r.side] * out};
                    // Its front is on +Z: turned to face out.
                    pointPiece(PieceRole::WindowTimber, *timberWindow, at, yawOf(r.side) + kPi, lx,
                               ly, r.z, Rgba8{}, Vec3{1.0F, 1.0F, 1.0F}, false, 2.0F);
                    out_.placements.back().facing =
                        (r.side == kNorth || r.side == kSouth) ? render::kFacingY : render::kFacingX;
                    // THE CRITIC'S THIRD: the frame carries the same
                    // household as the pane it holds, so a relight can warm
                    // its own reveal when the house is up (world_scene.cpp)
                    // -- Oblivion's boards catch a lit window's light; this
                    // one should not stand as dark as a wall five tiles off.
                    houseOf(out_.placements.back(), lx, ly, lx - kSideDx[r.side],
                            ly - kSideDy[r.side], r.z);
                    // The frame has no glass of its own: the pane quad is
                    // set in its opening, a hair in front of its panels,
                    // and it is the pane that carries the household.
                    //
                    // ONE QUAD WITH A RAMP (the night-light critic: the two
                    // stacked bands read inverted, with a seam). The
                    // adapter draws paneRampMesh() (scene.hpp) over this
                    // placement's local span instead of the thin wall's own
                    // mesh -- kDrawPaneRamp, the halo's own mechanism -- so
                    // the glass is hottest at its sill and eases to its
                    // head in vertex colour, the same on both rasterizers.
                    if (timberPane != nullptr) {
                        FaceOpts pane;
                        pane.frontOut = true;
                        pane.standoff = out + kTimberPaneOut;
                        pane.yBase = o.yBase + kTimberWindowLift + kTimberPaneSill;
                        pane.height = kTimberPaneHeight;
                        pane.light = cellLight(lx, ly);
                        facePiece(r, PieceRole::PaneTimber, *timberPane, mid - kTimberPaneHalfWidth,
                                  mid + kTimberPaneHalfWidth, pane);
                        StaticPlacement& glass = out_.placements.back();
                        glass.mode = kDrawPaneRamp;
                        glass.instance.mode = kDrawPaneRamp;
                        glass.instance.gradientFrom = 0.0F;
                        glass.instance.gradientTo = timberPane->width;
                        glass.instance.gradientFromZ = 0.0F;
                        glass.instance.gradientToZ = timberPane->height;
                        houseOf(glass, lx, ly, lx - kSideDx[r.side], ly - kSideDy[r.side], r.z);
                    }
                }
            }
            // The gunwale: a beam along a hull run's open top, and the
            // mooring lines: a rope down the boards from it every few
            // cells, by the cell's own hash.
            if (r.hull && tiles_.form(r.firstX, r.firstY, r.z + 1) == content::TileForm::Open) {
                const float lean = std::sin(knobs.hullFlareDegrees * kDegToRad) * render::kBandHeight;
                beamAlong(r, r.a0, r.a1, render::bandSurface(r.z + 1) + kJoistHalfHeight,
                          lean + 0.05F, mulTint(r.tint, knobs.hullTint),
                          runLight(r.firstX, r.firstY, dx, dy, cells, 0.0F, static_cast<float>(cells)), r.z,
                          PieceRole::Gunwale);
                const PieceSpec* rope = catalogue_.piece(PieceRole::Rope);
                if (rope != nullptr) {
                    for (std::int32_t c = 0; c < cells; ++c) {
                        const std::int32_t cx = r.firstX + dx * c;
                        const std::int32_t cy = r.firstY + dy * c;
                        if (cellHash(cx, cy, r.z, kSaltRope) % kRopeEvery != 0U) {
                            continue;
                        }
                        // From the beam's outer face down to the foot of the
                        // boards, following the lean.
                        const float a = r.a0 + static_cast<float>(c) + 0.5F;
                        const float top = render::bandSurface(r.z + 1) + 0.02F;
                        const float drop = render::kBandHeight + 0.4F;
                        const float out = lean + 0.18F;
                        const Vec3 at{r.baseX + kTangentX[r.side] * a + kNormalX[r.side] * out, top - drop,
                                      r.baseZ + kTangentZ[r.side] * a + kNormalZ[r.side] * out};
                        pointPiece(PieceRole::Rope, *rope, at, yawOf(r.side), cx, cy, r.z, Rgba8{},
                                   Vec3{1.0F, drop / std::max(0.1F, rope->height), 1.0F}, false, 2.0F);
                    }
                }
            }
        }
    }

    void placeCorner(const Corner& c, const PieceSpec& spec) {
        // The cell's corner point between the two exposed sides, and the
        // piece's own brick corner (its +X/-Z corner) put on it `thickness`
        // proud both ways: at yaw 0 the offset from that point to the piece
        // origin is (t - (width + t/2), -t + t/2) scaled by the leg share.
        const float t = spec.thickness;
        const float h = t * 0.5F;
        Vec2 corner;
        switch (c.side) {
            case kNorth: corner = Vec2{static_cast<float>(c.x + 1), static_cast<float>(c.y)}; break;
            case kEast: corner = Vec2{static_cast<float>(c.x + 1), static_cast<float>(c.y + 1)}; break;
            case kSouth: corner = Vec2{static_cast<float>(c.x), static_cast<float>(c.y + 1)}; break;
            default: corner = Vec2{static_cast<float>(c.x), static_cast<float>(c.y)}; break;
        }
        const Vec2 local{c.s * (t - (spec.width + h)), c.s * (h - t)};
        const Vec2 offset = turn(local, c.side);
        StaticPlacement p;
        p.role = PieceRole::WallCorner;
        p.instance.piece = indexOf(PieceRole::WallCorner);
        p.instance.position = Vec3{corner.x + offset.x, render::bandSurface(c.z) + spec.lift,
                                   corner.z + offset.z};
        p.instance.yaw = wrapYaw(yawOf(c.side) + spec.yawOffset);
        p.instance.scale = Vec3{c.s * spec.scale, heightScale(spec) * spec.scale, c.s * spec.scale};
        p.instance.tint = mulTint(spec.tint, c.tint);
        p.lightX = p.lightX2 = p.endAX = p.endBX = c.x;
        p.lightY = p.lightY2 = p.endAY = p.endBY = c.y;
        p.lightZ = c.z;
        p.facing = (render::kFacingX + render::kFacingY) * 0.5F;
        p.radius = spec.width + render::kBandHeight;
        emit(std::move(p));
    }

    /// Every exposed, classed wall face grouped into runs. `roofEdge` asks
    /// for the outdoor faces of top-storey masonry instead (one run class).
    /// A run stops dead at a door gap (no corner extension there), and a
    /// run that faces INTO a gap -- the jamb's reveal -- is marked so its
    /// street end starts behind the frame. Hull faces and lone posts are
    /// their own runs.
    void scanRuns(std::vector<FaceRun>& runs, std::map<std::uint64_t, std::size_t>& runOf,
                  bool roofEdge) {
        const std::int32_t zLo = std::max(0, catalogue_.minBand());
        for (std::int32_t z = zLo; z < tiles_.sizeZ(); ++z) {
            for (int side = 0; side < 4; ++side) {
                const bool rows = side == kNorth || side == kSouth;
                const std::int32_t lines = rows ? tiles_.sizeY() : tiles_.sizeX();
                const std::int32_t along = rows ? tiles_.sizeX() : tiles_.sizeY();
                std::int32_t dx = 0, dy = 0;
                runStep(side, dx, dy);
                const auto close = [&](FaceRun& run) {
                    const std::int32_t nx = run.lastX + dx;
                    const std::int32_t ny = run.lastY + dy;
                    run.gapA1 = gapAt(nx, ny, z) != nullptr;
                    run.convexA1 = !isWall(tiles_, nx, ny, z) && !run.gapA1;
                    runs.push_back(run);
                };
                for (std::int32_t line = 0; line < lines; ++line) {
                    bool open = false;
                    FaceRun current;
                    for (std::int32_t i = 0; i < along; ++i) {
                        // In a-order: north/east ascend, south/west descend.
                        const std::int32_t k = (dx + dy) > 0 ? i : along - 1 - i;
                        const std::int32_t x = rows ? k : line;
                        const std::int32_t y = rows ? line : k;
                        bool qualifies = isWall(tiles_, x, y, z) && faceExposed(x, y, z, side);
                        WallClass cls = WallClass::None;
                        bool outdoor = false;
                        bool hull = false;
                        bool post = false;
                        std::uint16_t material = 0;
                        const DoorGap* facingGap = nullptr;
                        if (qualifies) {
                            cls = wallClassAt(x, y, z);
                            qualifies = cls != WallClass::None;
                        }
                        if (qualifies) {
                            outdoor = faceOutdoor(x, y, z, side);
                            material = tiles_.material(x, y, z);
                            facingGap = gapAt(x + kSideDx[side], y + kSideDy[side], z);
                            hull = hullFace(x, y, z, side);
                            post = isPost(x, y, z);
                            if (roofEdge) {
                                // A cornice belongs to masonry with a storey
                                // under it: a hull or a shed of timber has no
                                // roof line to trim, and the quay wall at
                                // the harbour band is a wall, not a roof.
                                qualifies = outdoor && cls == WallClass::Masonry &&
                                            !isWall(tiles_, x, y, z + 1) && z > catalogue_.minBand();
                            }
                        }
                        const bool joins = qualifies && open && current.material == material &&
                                           current.outdoor == outdoor && current.cls == cls &&
                                           current.hull == hull && !post && !current.post &&
                                           (facingGap != nullptr) == current.reveal;
                        if (open && !joins) {
                            close(current);
                            open = false;
                        }
                        if (!qualifies) {
                            continue;
                        }
                        float a0 = 0.0F, a1 = 0.0F;
                        cellInterval(side, x, y, a0, a1);
                        if (!open) {
                            current = FaceRun{};
                            current.z = z;
                            current.side = side;
                            const float lineCoord = rows ? static_cast<float>(side == kNorth ? y : y + 1)
                                                         : static_cast<float>(side == kWest ? x : x + 1);
                            setBase(current, lineCoord);
                            current.a0 = a0;
                            current.firstX = x;
                            current.firstY = y;
                            current.material = material;
                            current.cls = cls;
                            current.outdoor = outdoor;
                            current.hull = hull;
                            current.post = post;
                            const MaterialRule* r = rule(x, y, z);
                            // Out of doors the face wears the material's
                            // tint on its finish (brick, or plaster for a
                            // rendered building); an indoor masonry face is
                            // plaster in its own tint.
                            const bool plaster = cls == WallClass::Masonry && !outdoor;
                            current.tint = r == nullptr ? Rgba8{} : (plaster ? r->insideTint : r->tint);
                            current.brickOut = outdoor && cls == WallClass::Masonry &&
                                               (r == nullptr || !r->plasterOut);
                            const std::int32_t px = x - dx;
                            const std::int32_t py = y - dy;
                            current.gapA0 = gapAt(px, py, z) != nullptr;
                            current.convexA0 = !isWall(tiles_, px, py, z) && !current.gapA0;
                            current.reveal = facingGap != nullptr;
                            if (current.reveal) {
                                // The street is the way the gap's outdoor
                                // side points; the run reads toward it or
                                // away from it.
                                const std::int32_t gx = kSideDx[facingGap->side];
                                const std::int32_t gy = kSideDy[facingGap->side];
                                const bool streetAtA0 = dx * gx + dy * gy < 0;
                                current.revealA0 = streetAtA0;
                                current.revealA1 = !streetAtA0;
                            }
                            open = true;
                        }
                        current.a1 = a1;
                        current.lastX = x;
                        current.lastY = y;
                        runOf.emplace(cellKey(z, side, x, y), runs.size());
                    }
                    if (open) {
                        close(current);
                    }
                }
            }
        }
    }

    // --- posts and pillars ------------------------------------------------

    /// A timber post (a lone 1x1 cell, or one against a wall of another
    /// kind): a square pillar the cell's own size (the chunk box inside it),
    /// plaster indoors and timber out of doors; beside the water the tarred
    /// boarded core keeps its boards (walls()) and one pile is driven
    /// through it, its head over the top. Out of doors WITH A JOB -- within
    /// two cells of a door gap, or one of a pair that carries a rail
    /// (streetPostAt()) -- it is the strapped timber post fitted to the cell
    /// the same way: a hitching post and a sign frame in timber, not a
    /// concrete column, on the quay before the Gull. Such a cell still has
    /// its chunk box round it, so the post is fitted to it edge to edge
    /// like the pillar, never thin. THE JAMB IS NOT HERE: a jamb is a cell
    /// of the frontage, jambs() stands the slim beam on it, and the mesher
    /// takes the box out from under that one.
    void posts() {
        const PieceSpec* pillar = catalogue_.piece(PieceRole::Pillar);
        const PieceSpec* pile = catalogue_.piece(PieceRole::Post);
        const PieceSpec* doorPost = catalogue_.piece(PieceRole::DoorPost);
        if (pillar == nullptr && pile == nullptr && doorPost == nullptr) {
            return;
        }
        const std::int32_t zLo = std::max(0, catalogue_.minBand());
        for (std::int32_t z = zLo; z < tiles_.sizeZ(); ++z) {
            for (std::int32_t y = 0; y < tiles_.sizeY(); ++y) {
                for (std::int32_t x = 0; x < tiles_.sizeX(); ++x) {
                    if (!isPost(x, y, z)) {
                        continue;
                    }
                    const Vec3 centre{static_cast<float>(x) + 0.5F, render::bandSurface(z),
                                      static_cast<float>(y) + 0.5F};
                    if (boardedPost(x, y, z)) {
                        if (pile != nullptr) {
                            // On its foot in the cell's centre, the storey
                            // tall and its head over the core -- under a
                            // deck, a hair short of it.
                            const bool decked = cellRoofed(tiles_, x, y, z);
                            const float tall = render::kBandHeight + (decked ? -0.01F : kPileHeadOver);
                            const float sy = tall / std::max(0.01F, pile->height);
                            const float sxz = kPileThickness / std::max(0.01F, pile->thickness);
                            pointPiece(PieceRole::Post, *pile, centre,
                                       static_cast<float>((x + y) & 3) * kHalfPi, x, y, z,
                                       catalogue_.knobs().hullTint, Vec3{sxz, sy, sxz}, false, 3.0F);
                        }
                        continue;
                    }
                    const MaterialRule* r = rule(x, y, z);
                    const bool indoors = cellRoofed(tiles_, x, y, z);
                    if (doorPostAt(tiles_, x, y, z)) {
                        // A JAMB. jambs() stands the slim beam on it and
                        // the mesher cuts the box out from under that.
                        // Nothing fitted to the cell goes here -- that is
                        // the metre-square block the beam is meant to have
                        // replaced -- but the cell's own jobs stand: the
                        // Gull's board still hangs off this face.
                        signOnPost(x, y, z, indoors);
                        railBetweenPosts(x, y, z, indoors);
                        continue;
                    }
                    if (doorPost != nullptr && streetPostAt(x, y, z)) {
                        // THE STREET POST. The kit's strapped timber post
                        // fitted to the cell as the pillar is (its section
                        // the cell's width plus a hair, so the chunk box is
                        // inside it), the storey tall, turned by cell, in
                        // the material's own tint -- what its boards wear.
                        // The sign and the rail hang off the cell's faces
                        // exactly as they do off the pillar's.
                        const float w = std::max(0.01F, doorPost->width);
                        const float s = (1.0F + 2.0F * doorPost->thickness) / w;
                        pointPiece(PieceRole::DoorPost, *doorPost, centre,
                                   static_cast<float>((x + y) & 3) * kHalfPi, x, y, z,
                                   r != nullptr ? r->tint : Rgba8{}, Vec3{s, heightScale(*doorPost), s},
                                   false, 3.0F);
                        signOnPost(x, y, z, indoors);
                        railBetweenPosts(x, y, z, indoors);
                        continue;
                    }
                    if (pillar == nullptr) {
                        continue;
                    }
                    // Fitted to the cell: its shaft the cell's width plus a
                    // hair, the storey its height; the catalogue's own
                    // colour indoors (a plastered pier), the material's top
                    // tint out of doors (a timber post).
                    const float w = std::max(0.01F, pillar->width);
                    const float s = (1.0F + 2.0F * pillar->thickness) / w;
                    const Rgba8 tint = indoors ? Rgba8{} : (r != nullptr ? liftTint(r->topTint, kPostLift) : Rgba8{});
                    pointPiece(PieceRole::Pillar, *pillar, centre, 0.0F, x, y, z, tint,
                               Vec3{s, heightScale(*pillar), s}, false, 3.0F);
                    signOnPost(x, y, z, indoors);
                    railBetweenPosts(x, y, z, indoors);
                }
            }
        }
    }

    /// A LONE TIMBER POST BESIDE A DOOR GAP HAS A JOB. The sim's cell is a
    /// metre square and three tall, and a pillar that size beside a door
    /// reads as nothing until it carries something: the first post along
    /// the gap's own line (the one before the gap in a-order) hangs the
    /// shop sign from its street face, out over the street -- a gatepost
    /// with the house's board on it. Indoors, or with no gap beside it, a
    /// post stays a plain pier.
    void signOnPost(std::int32_t x, std::int32_t y, std::int32_t z, bool indoors) {
        const PieceSpec* sign = catalogue_.piece(PieceRole::ShopSign);
        if (sign == nullptr || indoors) {
            return;
        }
        for (int s = 0; s < 4; ++s) {
            const DoorGap* gap = gapAt(x + kSideDx[s], y + kSideDy[s], z);
            if (gap == nullptr) {
                continue;
            }
            // The post before the gap along its line, not the one after.
            const bool before = gap->alongX ? x < gap->x : y < gap->y;
            if (!before) {
                continue;
            }
            // Hung on the face toward the street (the gap's outdoor side),
            // its bracket out along that face's normal.
            const int face = gap->side;
            const Vec3 at{static_cast<float>(x) + 0.5F + kNormalX[face] * 0.53F,
                          render::bandSurface(z) + kSignLift,
                          static_cast<float>(y) + 0.5F + kNormalZ[face] * 0.53F};
            pointPiece(PieceRole::ShopSign, *sign, at, wrapYaw(yawOf(face) + 3.0F * kHalfPi), x, y, z,
                       Rgba8{}, Vec3{kSignScale / std::max(0.01F, sign->scale),
                                     kSignScale / std::max(0.01F, sign->scale),
                                     kSignScale / std::max(0.01F, sign->scale)},
                       false, 2.5F);
            return;
        }
    }

    /// A PAIR OF POSTS ON A STREET IS A SIGN FRAME WITH A HITCHING RAIL.
    /// Two lone timber cells two apart on a row or a column, out of doors,
    /// with a walkable cell between them (the Tarwalk's pairs before the
    /// Gull): the rail beam runs from face to face at hip height, and the
    /// shop sign hangs from the first post's inner face out across the gap
    /// at sign height -- the frame an inn hangs its board in. Placed once,
    /// from the lower post of the pair. Indoors (the taproom's tables)
    /// nothing.
    void railBetweenPosts(std::int32_t x, std::int32_t y, std::int32_t z, bool indoors) {
        const PieceSpec* rail = catalogue_.piece(PieceRole::PostRail);
        const PieceSpec* sign = catalogue_.piece(PieceRole::ShopSign);
        if (rail == nullptr || indoors) {
            return;
        }
        for (int axis = 0; axis < 2; ++axis) {
            const std::int32_t dx = axis == 0 ? 1 : 0;
            const std::int32_t dy = axis == 0 ? 0 : 1;
            const std::int32_t px = x + 2 * dx;
            const std::int32_t py = y + 2 * dy;
            if (!lonePost(px, py, z) || !isWalkableForm(tiles_, x + dx, y + dy, z) ||
                cellRoofed(tiles_, px, py, z)) {
                continue;
            }
            // Along the pair's own line, read east or south, from this
            // post's far face to the other's near face.
            FaceRun r;
            r.z = z;
            r.side = axis == 0 ? kNorth : kEast;
            setBase(r, axis == 0 ? static_cast<float>(y) + 0.5F : static_cast<float>(x) + 0.5F);
            const float a0 = (axis == 0 ? static_cast<float>(x) : static_cast<float>(y)) + 1.0F;
            beamAlong(r, a0, a0 + 1.0F, render::bandSurface(z) + kRailLift, 0.0F, Rgba8{},
                      runLight(x + dx, y + dy, 0, 0, 1, 0.0F, 1.0F), z, PieceRole::PostRail);
            if (sign != nullptr) {
                // The board: its bracket's +X along the pair's line into the
                // gap, from the first post's inner face.
                const int face = axis == 0 ? kEast : kSouth;
                const Vec3 at{static_cast<float>(x) + 0.5F + kNormalX[face] * 0.53F,
                              render::bandSurface(z) + kSignLift,
                              static_cast<float>(y) + 0.5F + kNormalZ[face] * 0.53F};
                const float k = kSignScale / std::max(0.01F, sign->scale);
                pointPiece(PieceRole::ShopSign, *sign, at, wrapYaw(yawOf(face) + 3.0F * kHalfPi), x, y, z,
                           Rgba8{}, Vec3{k, k, k}, false, 2.5F);
            }
        }
    }

    // --- roof edges -------------------------------------------------------

    void roofEdges() {
        const PieceSpec* trim = catalogue_.piece(PieceRole::RoofEdge);
        const PieceSpec* wall = catalogue_.piece(PieceRole::Wall);
        if (trim == nullptr) {
            return;
        }
        std::vector<FaceRun> runs;
        std::map<std::uint64_t, std::size_t> runOf;
        scanRuns(runs, runOf, /*roofEdge=*/true);
        const float wallProud = wall != nullptr ? wall->thickness : 0.0F;
        for (const FaceRun& r : runs) {
            const float lo = r.a0 - (r.convexA0 ? wallProud : 0.0F);
            const float hi = r.a1 + (r.convexA1 ? wallProud : 0.0F);
            const int k = std::max(1, static_cast<int>(std::lround((hi - lo) / trim->width)));
            const float len = (hi - lo) / static_cast<float>(k);
            for (int i = 0; i < k; ++i) {
                const float pa0 = lo + len * static_cast<float>(i);
                const float pa1 = i + 1 == k ? hi : pa0 + len;
                FaceOpts o;
                o.frontOut = true;
                o.standoff = trim->standoffSet ? trim->standoff : wallProud;
                o.yBase = render::bandSurface(r.z + 1);
                o.tint = r.tint;
                o.light = cellLight(r.firstX, r.firstY);
                facePiece(r, PieceRole::RoofEdge, *trim, pa0, pa1, o);
            }
        }
    }

    // --- floors and water -------------------------------------------------

    [[nodiscard]] std::size_t coverIndex(std::int32_t x, std::int32_t y,
                                         std::int32_t z) const noexcept {
        return (static_cast<std::size_t>(z) * static_cast<std::size_t>(tiles_.sizeY()) +
                static_cast<std::size_t>(y)) *
                   static_cast<std::size_t>(tiles_.sizeX()) +
               static_cast<std::size_t>(x);
    }

    void ensureCover() {
        if (covered_.empty()) {
            covered_.assign(static_cast<std::size_t>(tiles_.sizeX()) *
                                static_cast<std::size_t>(tiles_.sizeY()) *
                                static_cast<std::size_t>(tiles_.sizeZ()),
                            0U);
        }
    }

    /// A fresh cover map for a pass that fits its own kind of cell (caps on
    /// wall heads, ceilings under slabs the floor pass already covered).
    void resetCover() {
        covered_.clear();
        ensureCover();
    }

    [[nodiscard]] bool covered(std::int32_t x, std::int32_t y, std::int32_t z) const noexcept {
        return tiles_.inBounds(x, y, z) && covered_[coverIndex(x, y, z)] != 0U;
    }

    /// A flat piece fitted to the w x h block whose north-west tile is
    /// (x, y): the piece's local footprint is mapped onto the block, turned
    /// `quarterTurns` about the block's centre (a square block only). Lit
    /// at its four corner points.
    void blockPiece(PieceRole role, const PieceSpec& spec, std::int32_t x, std::int32_t y,
                    std::int32_t z, std::int32_t w, std::int32_t h, float surface,
                    const Rgba8& tint, int quarterTurns = 0) {
        const float sx = static_cast<float>(w) / std::max(0.01F, spec.maxX - spec.minX);
        const float sz = static_cast<float>(h) / std::max(0.01F, spec.maxZ - spec.minZ);
        StaticPlacement p;
        p.role = role;
        p.instance.piece = indexOf(spec.role, spec.variant);
        // The block's centre, and the piece's local footprint centre scaled:
        // the origin sits so the two coincide after the turn.
        const Vec2 centre{static_cast<float>(x) + 0.5F * static_cast<float>(w),
                          static_cast<float>(y) + 0.5F * static_cast<float>(h)};
        const Vec2 localCentre{0.5F * (spec.minX + spec.maxX) * sx, 0.5F * (spec.minZ + spec.maxZ) * sz};
        const Vec2 turned = turn(localCentre, quarterTurns);
        p.instance.position = Vec3{centre.x - turned.x, surface + spec.lift, centre.z - turned.z};
        p.instance.yaw = wrapYaw(static_cast<float>(quarterTurns) * kHalfPi + spec.yawOffset);
        p.instance.scale =
            Vec3{sx * spec.scale, spec.flipY ? -spec.scale : spec.scale, sz * spec.scale};
        p.instance.tint = mulTint(spec.tint, tint);
        // The four corner POINTS of the block in the piece's own order
        // (local min/min, max/min, min/max, max/max), turned with it.
        const Vec2 localCorners[4] = {Vec2{spec.minX * sx, spec.minZ * sz}, Vec2{spec.maxX * sx, spec.minZ * sz},
                                      Vec2{spec.minX * sx, spec.maxZ * sz}, Vec2{spec.maxX * sx, spec.maxZ * sz}};
        std::int32_t cx[4] = {}, cy[4] = {};
        for (int c = 0; c < 4; ++c) {
            const Vec2 t = turn(localCorners[c], quarterTurns);
            cx[c] = static_cast<std::int32_t>(std::lround(p.instance.position.x + t.x));
            cy[c] = static_cast<std::int32_t>(std::lround(p.instance.position.z + t.z));
        }
        p.bilinear = true;
        p.instance.gradientFrom = spec.minX;
        p.instance.gradientTo = spec.maxX;
        p.instance.gradientFromZ = spec.minZ;
        p.instance.gradientToZ = spec.maxZ;
        p.lightX = cx[0];
        p.lightY = cy[0];
        p.lightX2 = cx[1];
        p.lightY2 = cy[1];
        p.endAX = cx[2];
        p.endAY = cy[2];
        p.endBX = cx[3];
        p.endBY = cy[3];
        p.lightZ = z;
        p.facing = 1.0F;
        p.radius = static_cast<float>(std::max(w, h)) + 1.0F;
        emit(std::move(p));
    }

    /// How many rows from `y` down a w-wide run at x stacks (every cell
    /// uncovered and accepted), at most maxSide.
    template <typename Same>
    [[nodiscard]] std::int32_t stackHeight(std::int32_t x, std::int32_t y, std::int32_t z,
                                           std::int32_t w, std::int32_t maxSide,
                                           const Same& same) const {
        std::int32_t h = 1;
        while (h < maxSide && y + h < tiles_.sizeY()) {
            for (std::int32_t xx = x; xx < x + w; ++xx) {
                if (covered_[coverIndex(xx, y + h, z)] != 0U || !same(xx, y + h)) {
                    return h;
                }
            }
            ++h;
        }
        return h;
    }

    /// THE RECTANGLE MERGE, the one floor-fitting rule. Over one level, in
    /// row order, every uncovered cell that `same` accepts anchors the
    /// widest run to its east (up to `maxSide`), then the run is extended
    /// south while every cell of the next row also qualifies -- a block of
    /// w x h whole tiles, marked covered and placed with the piece fitted
    /// to it. A patterned piece asks for `minSide` on both axes; a block
    /// short of it tries narrower runs (which may stack taller) and
    /// otherwise leaves its cells for a later pass -- the flat fill.
    template <typename Same, typename Place>
    void mergeRectangles(std::int32_t z, std::int32_t minSide, std::int32_t maxSide,
                         const Same& same, const Place& place) {
        for (std::int32_t y = 0; y < tiles_.sizeY(); ++y) {
            for (std::int32_t x = 0; x < tiles_.sizeX(); ++x) {
                if (covered_[coverIndex(x, y, z)] != 0U || !same(x, y)) {
                    continue;
                }
                std::int32_t w = 1;
                while (w < maxSide && x + w < tiles_.sizeX() &&
                       covered_[coverIndex(x + w, y, z)] == 0U && same(x + w, y)) {
                    ++w;
                }
                if (w < minSide) {
                    continue;
                }
                for (std::int32_t ww = w; ww >= minSide; --ww) {
                    const std::int32_t hh = stackHeight(x, y, z, ww, maxSide, same);
                    if (hh >= minSide) {
                        markCovered(x, y, z, ww, hh);
                        place(x, y, ww, hh);
                        break;
                    }
                }
            }
        }
    }

    void markCovered(std::int32_t x, std::int32_t y, std::int32_t z, std::int32_t w,
                     std::int32_t h) noexcept {
        for (std::int32_t yy = y; yy < y + h; ++yy) {
            for (std::int32_t xx = x; xx < x + w; ++xx) {
                if (tiles_.inBounds(xx, yy, z)) {
                    covered_[coverIndex(xx, yy, z)] = 1U;
                }
            }
        }
    }

    [[nodiscard]] bool floorCell(std::int32_t x, std::int32_t y, std::int32_t z) const noexcept {
        return tiles_.form(x, y, z) == content::TileForm::Floor && tiles_.fluidDepth(x, y, z) == 0;
    }

    /// A floor cell of a material the catalogue dresses.
    [[nodiscard]] bool dressedFloor(std::int32_t x, std::int32_t y, std::int32_t z) const noexcept {
        if (!floorCell(x, y, z)) {
            return false;
        }
        const MaterialRule* r = rule(x, y, z);
        return r != nullptr && (r->floorRole != PieceRole::None || r->fillRole != PieceRole::None);
    }

    /// Floors, per material and level: the material's own floor piece
    /// first (a patterned block piece wants whole 2..3 tile blocks; planks
    /// and flat fills take any rectangle), then the material's fill piece
    /// over whatever the first pass could not fit -- so no cell of a
    /// dressed material keeps the atlas tile unless the catalogue says so.
    /// A patterned piece with variants alternates them by tile hash and
    /// turns them by hash too, so the ground never reads as one repeated
    /// block.
    void floors() {
        const std::int32_t zLo = std::max(0, catalogue_.minBand());
        const std::span<const std::string_view> ids = render::materialIds();
        // Pass one: the flat fill under EVERY cell of a material that has
        // one (a patterned piece has gaps between its stones; the fill is
        // what shows through them). Pass two: the patterned pieces over it.
        // The roofs first, when the catalogue has the roof flag: every
        // building top with sky over it wears the roof finish whatever its
        // tile says -- the dark lead fill under every cell (the battens go
        // over it in roofBattens()), and the flag piece at its own module
        // (whole 3 x 3 blocks) only on a DECK, a roof a stair or a ramp
        // arrives on: every other top is lead, not paving.
        const PieceSpec* roofFlag = catalogue_.piece(PieceRole::RoofFlag);
        const PieceSpec* roofFill = catalogue_.piece(PieceRole::FloorFill);
        const RuleKnobs& knobs = catalogue_.knobs();
        for (int pass = 0; pass < 2; ++pass) {
            resetCover();
            for (std::int32_t z = zLo; z < tiles_.sizeZ(); ++z) {
                const bool roofs = roofFlag != nullptr && z >= 1;
                if (roofs) {
                    const PieceRole role = pass == 0 ? PieceRole::FloorFill : PieceRole::RoofFlag;
                    const PieceSpec* spec = pass == 0 ? roofFill : roofFlag;
                    const Rgba8 tint = pass == 0 ? knobs.roofFillTint : knobs.roofTint;
                    if (spec != nullptr) {
                        const auto roof = [&](std::int32_t x, std::int32_t y) {
                            return pass == 0 ? roofCell(x, y, z) : deckCell(x, y, z);
                        };
                        mergeRectangles(z, std::max(1, spec->minBlock), std::max(1, spec->maxBlock), roof,
                                        [&](std::int32_t x, std::int32_t y, std::int32_t w, std::int32_t h) {
                                            const int turns =
                                                w == h && spec->minBlock > 1
                                                    ? static_cast<int>((cellHash(x, y, z, kSaltCobble) >> 8) & 3U)
                                                    : 0;
                                            blockPiece(role, *spec, x, y, z, w, h, render::bandSurface(z), tint,
                                                       turns);
                                        });
                    }
                }
                for (std::size_t m = 0; m < ids.size(); ++m) {
                    const auto material = static_cast<std::uint16_t>(m);
                    const MaterialRule* r = catalogue_.material(material);
                    if (r == nullptr) {
                        continue;
                    }
                    const PieceRole role = pass == 0 ? r->fillRole : r->floorRole;
                    const PieceSpec* spec = role != PieceRole::None ? catalogue_.piece(role) : nullptr;
                    if (spec == nullptr) {
                        continue;
                    }
                    const std::uint8_t variants = catalogue_.variantCount(role);
                    const Rgba8 tint = pass == 0 ? r->fillTint : r->floorTint;
                    const auto same = [&](std::int32_t x, std::int32_t y) {
                        return floorCell(x, y, z) && floorMaterial(x, y, z) == material &&
                               !(roofs && roofCell(x, y, z));
                    };
                    mergeRectangles(
                        z, std::max(1, spec->minBlock), std::max(1, spec->maxBlock), same,
                        [&](std::int32_t x, std::int32_t y, std::int32_t w, std::int32_t h) {
                            const PieceSpec* pick = spec;
                            int turns = 0;
                            // P15+ DRESS: the cobbles are laid a patch to a
                            // cell now (setts a hand across, not paving
                            // slabs), and still turn by the cell's hash.
                            const bool patterned = spec->minBlock > 1 || role == PieceRole::FloorCobble;
                            if (variants > 1 || patterned) {
                                const std::uint32_t hash = cellHash(x, y, z, kSaltCobble);
                                if (variants > 1) {
                                    pick = catalogue_.piece(role, static_cast<std::uint8_t>(hash % variants));
                                }
                                // A square block turns; a patterned piece
                                // only (a plain quad is the same any way).
                                if (w == h && patterned) {
                                    turns = static_cast<int>((hash >> 8) & 3U);
                                }
                            }
                            blockPiece(role, *pick, x, y, z, w, h, render::bandSurface(z), tint, turns);
                        });
                }
            }
        }
        // THE STRIPS. A cobbled street's one-wide leftovers along a
        // frontage -- the cells no 2 x 2 block could take, still covered
        // by nothing but the flat fill after pass two -- wear the flag
        // piece fitted to the one cell, its stones a third of their size:
        // setts along the kerb, turned by the cell's hash.
        const PieceSpec* strip = catalogue_.piece(PieceRole::FloorStrip);
        if (strip != nullptr) {
            for (std::int32_t z = zLo; z < tiles_.sizeZ(); ++z) {
                const bool roofs = roofFlag != nullptr && z >= 1;
                for (std::int32_t y = 0; y < tiles_.sizeY(); ++y) {
                    for (std::int32_t x = 0; x < tiles_.sizeX(); ++x) {
                        if (covered_[coverIndex(x, y, z)] != 0U || !floorCell(x, y, z) ||
                            (roofs && roofCell(x, y, z))) {
                            continue;
                        }
                        const MaterialRule* r = rule(x, y, z);
                        if (r == nullptr || r->floorRole != PieceRole::FloorCobble) {
                            continue;
                        }
                        markCovered(x, y, z, 1, 1);
                        const std::uint32_t hash = cellHash(x, y, z, kSaltCobble);
                        blockPiece(PieceRole::FloorStrip, *strip, x, y, z, 1, 1, render::bandSurface(z),
                                   r->floorTint, static_cast<int>((hash >> 8) & 3U));
                    }
                }
            }
        }
    }

    /// The side of every dressed floor slab that faces open air: the plank
    /// or plaster quad, the slab's own height, so a pier's edge or a hole
    /// in a deck never shows the atlas. Merged into runs along each side.
    void lips() {
        const std::int32_t zLo = std::max(0, catalogue_.minBand());
        const bool roofFlagged = catalogue_.piece(PieceRole::RoofFlag) != nullptr;
        for (std::int32_t z = zLo; z < tiles_.sizeZ(); ++z) {
            for (int side = 0; side < 4; ++side) {
                const bool rows = side == kNorth || side == kSouth;
                const std::int32_t lines = rows ? tiles_.sizeY() : tiles_.sizeX();
                const std::int32_t along = rows ? tiles_.sizeX() : tiles_.sizeY();
                std::int32_t dx = 0, dy = 0;
                runStep(side, dx, dy);
                for (std::int32_t line = 0; line < lines; ++line) {
                    bool open = false;
                    FaceRun current;
                    const MaterialRule* currentRule = nullptr;
                    bool currentRoof = false;
                    const auto flush = [&]() {
                        if (!open) {
                            return;
                        }
                        open = false;
                        const PieceSpec* spec = catalogue_.piece(currentRule->lipRole);
                        if (spec == nullptr) {
                            return;
                        }
                        const std::int32_t cells =
                            std::max(1, static_cast<std::int32_t>(std::lround(current.a1 - current.a0)));
                        FaceOpts o;
                        o.frontOut = true;
                        o.standoff = spec->standoffSet ? spec->standoff : 0.01F;
                        o.height = render::kFloorSlab - 0.01F;
                        o.yBase = render::bandSurface(current.z) - render::kFloorSlab + 0.005F;
                        // A roof's edge is the roof's own dark, whatever the
                        // tile under it says.
                        o.tint = currentRoof ? catalogue_.knobs().roofFillTint : currentRule->lipTint;
                        o.light = runLight(current.firstX, current.firstY, dx, dy, cells, 0.0F,
                                           static_cast<float>(cells));
                        facePiece(current, currentRule->lipRole, *spec, current.a0, current.a1, o);
                    };
                    for (std::int32_t i = 0; i < along; ++i) {
                        const std::int32_t k = (dx + dy) > 0 ? i : along - 1 - i;
                        const std::int32_t x = rows ? k : line;
                        const std::int32_t y = rows ? line : k;
                        const std::int32_t nx = x + kSideDx[side];
                        const std::int32_t ny = y + kSideDy[side];
                        const MaterialRule* r = dressedFloor(x, y, z) ? rule(x, y, z) : nullptr;
                        // Exposed: air beside the slab, and nothing solid
                        // under that air to hide the slab's side.
                        const bool exposed = r != nullptr && r->lipRole != PieceRole::None &&
                                             isAir(tiles_, nx, ny, z) && !isWall(tiles_, nx, ny, z - 1);
                        const bool roof = exposed && roofFlagged && roofCell(x, y, z);
                        if (!exposed || (open && (r != currentRule || roof != currentRoof))) {
                            flush();
                        }
                        if (!exposed) {
                            continue;
                        }
                        float a0 = 0.0F, a1 = 0.0F;
                        cellInterval(side, x, y, a0, a1);
                        if (!open) {
                            current = cellFace(x, y, z, side);
                            currentRule = r;
                            currentRoof = roof;
                            open = true;
                        }
                        current.a1 = a1;
                        current.lastX = x;
                        current.lastY = y;
                    }
                    flush();
                }
            }
        }
    }

    /// Every wall head with the sky over it, capped in the wall's colour.
    void wallCaps() {
        const PieceSpec* cap = catalogue_.piece(PieceRole::WallCap);
        if (cap == nullptr) {
            return;
        }
        resetCover();
        const std::int32_t zLo = std::max(0, catalogue_.minBand());
        const std::span<const std::string_view> ids = render::materialIds();
        for (std::int32_t z = zLo; z < tiles_.sizeZ(); ++z) {
            for (std::size_t m = 0; m < ids.size(); ++m) {
                const auto material = static_cast<std::uint16_t>(m);
                const MaterialRule* r = catalogue_.material(material);
                if (r == nullptr || r->wallClass == WallClass::None || z < r->minBand) {
                    continue;
                }
                const auto same = [&](std::int32_t x, std::int32_t y) {
                    return isWall(tiles_, x, y, z) && tiles_.material(x, y, z) == material &&
                           tiles_.form(x, y, z + 1) == content::TileForm::Open;
                };
                const Rgba8 tint = r->topTintSet ? r->topTint : r->tint;
                mergeRectangles(z, 1, std::max(1, cap->maxBlock), same,
                                [&](std::int32_t x, std::int32_t y, std::int32_t w, std::int32_t h) {
                                    blockPiece(PieceRole::WallCap, *cap, x, y, z, w, h,
                                               render::bandSurface(z + 1), tint);
                                });
            }
        }
    }

    /// A floor cell over a dressed WALL that stands inside a room: every
    /// open neighbour of the wall on its own level is a roofed walkable
    /// cell, and there is at least one. A pillar, a counter, a hearth; not
    /// the room's own outer wall.
    [[nodiscard]] bool overRoomWall(std::int32_t x, std::int32_t y, std::int32_t z) const noexcept {
        if (!isWall(tiles_, x, y, z - 1) || wallClassAt(x, y, z - 1) == WallClass::None) {
            return false;
        }
        bool room = false;
        for (int s = 0; s < 4; ++s) {
            const std::int32_t nx = x + kSideDx[s];
            const std::int32_t ny = y + kSideDy[s];
            if (!isOpenish(tiles_, nx, ny, z - 1)) {
                continue;
            }
            if (!isWalkableForm(tiles_, nx, ny, z - 1) || !cellRoofed(tiles_, nx, ny, z - 1)) {
                return false;
            }
            room = true;
        }
        return room;
    }

    /// The tint a wall cell's underside wears: the ceiling tint of the
    /// storey's floor beside it (so a room's ceiling is one colour whether
    /// a floor or a partition stands over each cell), else the wall's own.
    [[nodiscard]] Rgba8 undersideTint(std::int32_t x, std::int32_t y, std::int32_t z,
                                      std::uint16_t& source) const noexcept {
        for (int s = 0; s < 4; ++s) {
            const std::int32_t nx = x + kSideDx[s];
            const std::int32_t ny = y + kSideDy[s];
            if (!isFloor(tiles_, nx, ny, z)) {
                continue;
            }
            const MaterialRule* r = rule(nx, ny, z);
            if (r != nullptr && r->ceilingTintSet) {
                source = tiles_.material(nx, ny, z);
                return r->ceilingTint;
            }
        }
        const MaterialRule* own = rule(x, y, z);
        source = tiles_.material(x, y, z);
        if (own == nullptr) {
            return Rgba8{};
        }
        return own->ceilingTintSet ? own->ceilingTint : own->insideTint;
    }

    /// The quad under every floor slab with something other than solid
    /// under it -- a room's ceiling, a pier's underside -- and under every
    /// WALL cell that stands over an open cell: the partition over a
    /// taproom, the facade over a doorway. Joists cross the rooms.
    void ceilings() {
        const PieceSpec* ceiling = catalogue_.piece(PieceRole::Ceiling);
        if (ceiling == nullptr) {
            return;
        }
        const PieceSpec* joist = catalogue_.piece(PieceRole::Joist);
        resetCover();
        const std::int32_t zLo = std::max(1, catalogue_.minBand());
        const std::span<const std::string_view> ids = render::materialIds();
        for (std::int32_t z = zLo; z < tiles_.sizeZ(); ++z) {
            // PHASE 15 (F3): the drowned crypt edge has a stone vault, not
            // the cellars' planks (dungeonVault).
            if (dungeon_ && z == kOutfallLevel2Band + 1) {
                continue;
            }
            for (std::size_t m = 0; m < ids.size(); ++m) {
                const auto material = static_cast<std::uint16_t>(m);
                const MaterialRule* r = catalogue_.material(material);
                // Over rooms and over the open (a pier over the water)
                // separately: only a room gets joists. A floor over a WALL
                // that stands inside a room -- the slab over a taproom's
                // pillar, its bar, its hearth -- is the room's ceiling too,
                // or the ceiling would have a hole over every one of them.
                for (int room = 1; room >= 0; --room) {
                    const auto same = [&](std::int32_t x, std::int32_t y) {
                        if (tiles_.form(x, y, z) != content::TileForm::Floor ||
                            tiles_.material(x, y, z) != material) {
                            return false;
                        }
                        if (isOpenish(tiles_, x, y, z - 1)) {
                            return (isWalkableForm(tiles_, x, y, z - 1) ? 1 : 0) == room;
                        }
                        return room == 1 && overRoomWall(x, y, z);
                    };
                    // The material's own ceiling tint, or the piece's plain
                    // plaster for a material the catalogue does not dress.
                    const Rgba8 tint = (r != nullptr && r->ceilingTintSet) ? r->ceilingTint : Rgba8{};
                    mergeRectangles(z, 1, std::max(1, ceiling->maxBlock), same,
                                    [&](std::int32_t x, std::int32_t y, std::int32_t w, std::int32_t h) {
                                        // Lit by the room under it, as an underside.
                                        blockPiece(PieceRole::Ceiling, *ceiling, x, y, z, w, h,
                                                   render::bandSurface(z) - render::kFloorSlab, tint);
                                        StaticPlacement& p = out_.placements.back();
                                        p.lightZ = z - 1;
                                        p.facing = render::kUndersideLift;
                                        if (room == 1 && joist != nullptr) {
                                            joists(x, y, z, w, h);
                                        }
                                    });
                }
            }
        }
        // The undersides of walls over open cells, in the storey's ceiling
        // tint, at the slab plane the floor ceilings round them hang at --
        // not the wall's own foot, a slab higher, where the quad would sit
        // in a recess whose sides are the slabs' atlas.
        for (std::int32_t z = zLo; z < tiles_.sizeZ(); ++z) {
            if (dungeon_ && z == kOutfallLevel2Band + 1) {
                continue;
            }
            for (std::size_t m = 0; m < ids.size(); ++m) {
                const auto source = static_cast<std::uint16_t>(m);
                Rgba8 tint{};
                bool any = false;
                const auto same = [&](std::int32_t x, std::int32_t y) {
                    // A dressed wall (one with a class) over an open cell;
                    // the substrate is nobody's ceiling.
                    if (!isWall(tiles_, x, y, z) || wallClassAt(x, y, z) == WallClass::None ||
                        !openBelow(x, y, z)) {
                        return false;
                    }
                    std::uint16_t from = 0;
                    const Rgba8 t = undersideTint(x, y, z, from);
                    if (from != source) {
                        return false;
                    }
                    if (!any) {
                        tint = t;
                        any = true;
                    }
                    return true;
                };
                mergeRectangles(z, 1, std::max(1, ceiling->maxBlock), same,
                                [&](std::int32_t x, std::int32_t y, std::int32_t w, std::int32_t h) {
                                    blockPiece(PieceRole::Ceiling, *ceiling, x, y, z, w, h,
                                               render::bandSurface(z) - render::kFloorSlab, tint);
                                    StaticPlacement& p = out_.placements.back();
                                    p.lightZ = z - 1;
                                    p.facing = render::kUndersideLift;
                                });
            }
        }
        if (dungeon_) {
            dungeonVault();
        }
    }

    /// Beams under a ceiling rectangle, east-west on the odd grid lines
    /// (so two rectangles' joists meet), spanning the rectangle.
    void joists(std::int32_t x, std::int32_t y, std::int32_t z, std::int32_t w, std::int32_t h) {
        const float top = render::bandSurface(z) - render::kFloorSlab;
        for (std::int32_t line = y; line <= y + h; ++line) {
            if ((line & 1) == 0 || line == y || line == y + h) {
                continue;
            }
            // A run along the north face of row `line`, its tangent +X:
            // the beam from x to x + w.
            FaceRun r;
            r.z = z;
            r.side = kNorth;
            setBase(r, static_cast<float>(line));
            r.firstX = x;
            r.firstY = std::clamp(line, y, y + h - 1);
            r.lastX = x + w - 1;
            r.lastY = r.firstY;
            FaceLight light;
            light.gradient = true;
            light.firstX = light.beforeX = x;
            light.lastX = light.afterX = x + w - 1;
            light.firstY = light.beforeY = light.lastY = light.afterY = r.firstY;
            beamAlong(r, static_cast<float>(x), static_cast<float>(x + w), top - kJoistHalfHeight, 0.0F,
                      Rgba8{}, light, z - 1);
            StaticPlacement& p = out_.placements.back();
            p.facing = render::kUndersideLift;
        }
    }

    /// The topmost wet OPEN cell of a column: the harbour's surface.
    [[nodiscard]] int waterSurfaceDepth(std::int32_t x, std::int32_t y,
                                        std::int32_t z) const noexcept {
        const content::TileForm form = tiles_.form(x, y, z);
        if (form != content::TileForm::Open) {
            return 0;
        }
        const int depth = tiles_.fluidDepth(x, y, z);
        if (depth <= 0 || tiles_.fluidDepth(x, y, z + 1) != 0) {
            return 0;
        }
        return depth;
    }

    void water() {
        const PieceSpec* spec = catalogue_.piece(PieceRole::Water);
        if (spec == nullptr) {
            return;
        }
        resetCover();
        for (std::int32_t z = 0; z < tiles_.sizeZ(); ++z) {
            for (int depth = 1; depth <= kWaterMaxDepth; ++depth) {
                const auto same = [&](std::int32_t x, std::int32_t y) {
                    return waterSurfaceDepth(x, y, z) == depth;
                };
                const float surface = render::bandSurface(z) + render::waterSurface(depth);
                mergeRectangles(z, 1, std::max(1, spec->maxBlock), same,
                                [&](std::int32_t x, std::int32_t y, std::int32_t w, std::int32_t h) {
                                    blockPiece(PieceRole::Water, *spec, x, y, z, w, h, surface, Rgba8{});
                                });
            }
        }
        waterSkirts(spec->lift);
        deckKerbs();
    }

    /// And a deck that ends at the water ends at a kerb: a timber laid along
    /// the edge, its top a hand over the planks. Without it, from the deck,
    /// the harbour beyond a plank's edge read as level with it.
    void deckKerbs() {
        if (dungeon_ || catalogue_.piece(PieceRole::Joist) == nullptr) {
            return;
        }
        constexpr Rgba8 kKerb{120, 100, 80, 255};
        for (std::int32_t z = 1; z < tiles_.sizeZ(); ++z) {
            for (std::int32_t y = 0; y < tiles_.sizeY(); ++y) {
                for (std::int32_t x = 0; x < tiles_.sizeX(); ++x) {
                    if (!isFloor(tiles_, x, y, z) || tiles_.fluidDepth(x, y, z) != 0) {
                        continue;
                    }
                    for (int side = 0; side < 4; ++side) {
                        const std::int32_t nx = x + kSideDx[side];
                        const std::int32_t ny = y + kSideDy[side];
                        if (!tiles_.inBounds(nx, ny, z) || tiles_.form(nx, ny, z) != content::TileForm::Open ||
                            tiles_.fluidDepth(nx, ny, z) != 0 || waterSurfaceDepth(nx, ny, z - 1) <= 0) {
                            continue;
                        }
                        const FaceRun r = cellFace(x, y, z, side);
                        FaceLight light;
                        light.gradient = true;
                        light.firstX = light.beforeX = light.lastX = light.afterX = x;
                        light.firstY = light.beforeY = light.lastY = light.afterY = y;
                        beamAlong(r, r.a0, r.a1, render::bandSurface(z) + kKerbLift, -kKerbInset, kKerb, light, z);
                    }
                }
            }
        }
    }

    /// P15+ STAGE ROUND 2: WATER IS HELD BY SOMETHING. Where the harbour's
    /// surface meets a dry floor on its own band (the yard east of the piers'
    /// shed is a band below the decks, the water two metres over it), the
    /// edge was a quad's rim floating in the air and the water read as
    /// standing level with the deck. A tarred timber skirt now stands on the
    /// dry side's floor up past the surface, the whole run of the edge.
    void waterSkirts(float waterLift) {
        const PieceSpec* plaster = catalogue_.piece(PieceRole::WallPlaster);
        if (plaster == nullptr) {
            return;
        }
        constexpr Rgba8 kTarred{78, 66, 54, 255};
        constexpr float kOverSurface = 0.14F;
        for (std::int32_t z = 0; z < tiles_.sizeZ(); ++z) {
            for (std::int32_t y = 0; y < tiles_.sizeY(); ++y) {
                for (std::int32_t x = 0; x < tiles_.sizeX(); ++x) {
                    const int depth = waterSurfaceDepth(x, y, z);
                    if (depth <= 0) {
                        continue;
                    }
                    const float top = render::waterSurface(depth) + waterLift + kOverSurface;
                    for (int side = 0; side < 4; ++side) {
                        const std::int32_t nx = x + kSideDx[side];
                        const std::int32_t ny = y + kSideDy[side];
                        if (!tiles_.inBounds(nx, ny, z) || !isFloor(tiles_, nx, ny, z) ||
                            tiles_.fluidDepth(nx, ny, z) != 0) {
                            continue;
                        }
                        // Face out to the dry side, on the cell's edge a hair
                        // into it; the quad's +X runs along the edge.
                        const float yaw = std::atan2(-kNormalX[side], kNormalZ[side]);
                        const float c = std::cos(yaw);
                        const float s = std::sin(yaw);
                        const float ex = static_cast<float>(x) + 0.5F + kNormalX[side] * 0.505F;
                        const float ez = static_cast<float>(y) + 0.5F + kNormalZ[side] * 0.505F;
                        const float sx = 1.0F / std::max(0.01F, plaster->width * plaster->scale);
                        const float sy = top / std::max(0.01F, plaster->height * plaster->scale);
                        pointPiece(PieceRole::WallPlaster, *plaster,
                                   Vec3{ex - 0.5F * c, render::bandSurface(z) - plaster->lift, ez - 0.5F * s}, yaw,
                                   nx, ny, z, kTarred, Vec3{sx, sy, -1.0F});
                    }
                }
            }
        }
    }

    // --- props ------------------------------------------------------------

    /// The prop a hash picks: a barrel, a crate or a sack by the catalogue's
    /// percentages, the barrel standing in for a missing one.
    [[nodiscard]] const PieceSpec* pickProp(std::uint32_t pick, PieceRole& role) const noexcept {
        const RuleKnobs& knobs = catalogue_.knobs();
        const PieceSpec* barrel = catalogue_.piece(PieceRole::PropBarrel);
        const PieceSpec* crate = catalogue_.piece(PieceRole::PropCrate);
        const PieceSpec* sack = catalogue_.piece(PieceRole::PropSack);
        role = PieceRole::PropSack;
        const PieceSpec* spec = sack;
        if (pick < static_cast<std::uint32_t>(std::max(0, knobs.propBarrelPercent))) {
            role = PieceRole::PropBarrel;
            spec = barrel;
        } else if (pick < static_cast<std::uint32_t>(
                              std::max(0, knobs.propBarrelPercent + knobs.propCratePercent))) {
            role = PieceRole::PropCrate;
            spec = crate;
        }
        if (spec == nullptr) {
            role = PieceRole::PropBarrel;
            spec = barrel;
        }
        return spec;
    }

    /// A prop stood on a cell, pushed a little toward `side` (a wall, a
    /// roof's edge), turned by hash.
    void propAt(PieceRole role, const PieceSpec& spec, std::int32_t x, std::int32_t y,
                std::int32_t z, int side, std::uint32_t h, float push) {
        const Vec3 at{static_cast<float>(x) + 0.5F + kNormalX[side] * push, render::bandSurface(z),
                      static_cast<float>(y) + 0.5F + kNormalZ[side] * push};
        const float yaw = static_cast<float>((h >> 12) & 3U) * kHalfPi +
                          (static_cast<float>((h >> 16) & 15U) - 7.5F) * 0.02F;
        // P15+ STAGE: the crates were one pale crate stamped down the quay
        // (round 5). Three woods, by hash: new deal, weathered, tarred.
        if (role == PieceRole::PropCrate) {
            constexpr Rgba8 kWoods[3] = {Rgba8{236, 222, 196, 255}, Rgba8{176, 160, 140, 255},
                                         Rgba8{120, 104, 92, 255}};
            pointPiece(role, spec, at, yaw, x, y, z, kWoods[(h >> 20) % 3U]);
            return;
        }
        pointPiece(role, spec, at, yaw, x, y, z);
    }

    void props() {
        const RuleKnobs& knobs = catalogue_.knobs();
        const std::int32_t every = knobs.propEvery;
        if (every <= 0) {
            return;
        }
        const PieceSpec* barrel = catalogue_.piece(PieceRole::PropBarrel);
        const PieceSpec* rack = catalogue_.piece(PieceRole::BarrelRack);
        if (barrel == nullptr) {
            return;
        }
        const PieceSpec* wall = catalogue_.piece(PieceRole::Wall);
        // Against the wall: the tile centre pushed toward it, but not into
        // the wall piece that stands proud of the chunk face.
        const float proud = wall != nullptr ? wall->thickness : 0.0F;
        const std::int32_t zLo = std::max(0, catalogue_.minBand());
        resetCover();
        for (std::int32_t z = zLo; z < tiles_.sizeZ(); ++z) {
            for (std::int32_t y = 1; y + 1 < tiles_.sizeY(); ++y) {
                for (std::int32_t x = 1; x + 1 < tiles_.sizeX(); ++x) {
                    if (!floorCell(x, y, z) || covered(x, y, z) || gapAt(x, y, z) != nullptr) {
                        continue;
                    }
                    int wallSide = -1;
                    int wallCount = 0;
                    for (int s = 0; s < 4; ++s) {
                        if (isWall(tiles_, x + kSideDx[s], y + kSideDy[s], z)) {
                            wallSide = s;
                            ++wallCount;
                        }
                    }
                    if (wallCount != 1) {
                        continue;
                    }
                    const std::uint32_t h = cellHash(x, y, z, kSaltProp);
                    if (h % static_cast<std::uint32_t>(every) != 0U) {
                        continue;
                    }
                    const std::uint32_t pick = (h / static_cast<std::uint32_t>(every)) % 100U;
                    PieceRole role = PieceRole::PropSack;
                    const PieceSpec* spec = pickProp(pick, role);
                    // Indoors a sack's turn becomes a barrel rack when the
                    // next cell along the wall is free against it too.
                    if (role == PieceRole::PropSack && rack != nullptr && cellRoofed(tiles_, x, y, z)) {
                        const std::int32_t tx = kSideDy[wallSide] != 0 ? 1 : 0;
                        const std::int32_t ty = kSideDx[wallSide] != 0 ? 1 : 0;
                        const std::int32_t nx = x + tx;
                        const std::int32_t ny = y + ty;
                        if (floorCell(nx, ny, z) && !covered(nx, ny, z) && gapAt(nx, ny, z) == nullptr &&
                            isWall(tiles_, nx + kSideDx[wallSide], ny + kSideDy[wallSide], z)) {
                            const float push = 0.5F - proud - rack->thickness;
                            const Vec3 at{static_cast<float>(x) + 0.5F + 0.5F * static_cast<float>(tx) +
                                              kNormalX[wallSide] * push,
                                          render::bandSurface(z),
                                          static_cast<float>(y) + 0.5F + 0.5F * static_cast<float>(ty) +
                                              kNormalZ[wallSide] * push};
                            // Its back to the wall: local -Z faces the wall.
                            pointPiece(PieceRole::BarrelRack, *rack, at, yawOf(opposite(wallSide)), x, y,
                                       z);
                            markCovered(x, y, z, 1, 1);
                            markCovered(nx, ny, z, 1, 1);
                            continue;
                        }
                    }
                    propAt(role, *spec, x, y, z, wallSide, h, 0.5F - proud - spec->thickness);
                    markCovered(x, y, z, 1, 1);
                }
            }
        }
    }

    /// P15+ DRESS: the drowned crypt edge's roof. It used to be the street's
    /// flagstone piece turned face down, and the eye read it as cobbles
    /// hanging off the ceiling with the slabs floating free. Now it is what
    /// it is under a brick cellar: the boards the cellar floor is laid on,
    /// carried on joists, old oak gone dark in the damp. A board deck is one
    /// flat quad per rectangle, so there is nothing to float and no gap to
    /// see through; the joists give it its depth.
    void dungeonVault() {
        // Level 2 whole; on level 1 only the cellars east of the Junction
        // (the Cut, Under the Hold, the Holdout) -- the drain rooms west of
        // x = 58 keep their stone.
        constexpr std::int32_t kCellarsX0 = 58;
        vaultOver(kOutfallLevel2Band + 1, [](std::int32_t, std::int32_t) { return true; });
        vaultOver(kOutfallLevel1Band + 1, [](std::int32_t x, std::int32_t) { return x >= kCellarsX0; });
    }

    template <typename Keep>
    void vaultOver(std::int32_t z, Keep keep) {
        const PieceSpec* plank = catalogue_.piece(PieceRole::FloorPlank);
        if (plank == nullptr) {
            return;
        }
        PieceSpec deck = *plank;
        deck.lift = -0.008F;
        const float plane = render::bandSurface(z) - render::kFloorSlab;
        constexpr Rgba8 kOldOak{92, 76, 62, 255};
        // Every cell of the level a man can stand in, under rock or under a
        // floor alike; not the stair's well, not a breach.
        const auto roofed = [&](std::int32_t x, std::int32_t y) {
            const content::TileForm over = tiles_.form(x, y, z);
            return over == content::TileForm::Wall || over == content::TileForm::Floor;
        };
        const auto same = [&](std::int32_t x, std::int32_t y) {
            return keep(x, y) && openBelow(x, y, z) && roofed(x, y);
        };
        mergeRectangles(z, 1, std::max<std::int32_t>(1, deck.maxBlock), same,
                        [&](std::int32_t x, std::int32_t y, std::int32_t w, std::int32_t h) {
                            // Turned face down by a half turn about its own
                            // X: the footprint's Z runs the other way, so the
                            // origin and the light corners follow.
                            blockPiece(PieceRole::FloorPlank, deck, x, y, z, w, h, plane, kOldOak);
                            StaticPlacement& p = out_.placements.back();
                            const float sz = static_cast<float>(h) / std::max(0.01F, deck.maxZ - deck.minZ);
                            p.instance.pitch = kPi;
                            p.instance.position.z += (deck.minZ + deck.maxZ) * sz;
                            std::swap(p.lightX, p.endAX);
                            std::swap(p.lightY, p.endAY);
                            std::swap(p.lightX2, p.endBX);
                            std::swap(p.lightY2, p.endBY);
                            p.lightZ = z - 1;
                            p.facing = render::kUndersideLift;
                        });
        // The joists: one every other row, wall to wall, the same beam the
        // cellars upstairs are carried on, a shade darker.
        const PieceSpec* joist = catalogue_.piece(PieceRole::Joist);
        if (joist == nullptr) {
            return;
        }
        for (std::int32_t y = 1; y < tiles_.sizeY(); y += 2) {
            std::int32_t x = 0;
            while (x < tiles_.sizeX()) {
                // A run of roofed level-2 cells on both sides of the line.
                if (!(same(x, y) && same(x, y - 1))) {
                    ++x;
                    continue;
                }
                std::int32_t end = x;
                while (end + 1 < tiles_.sizeX() && same(end + 1, y) && same(end + 1, y - 1)) {
                    ++end;
                }
                FaceRun r;
                r.z = z;
                r.side = kNorth;
                setBase(r, static_cast<float>(y));
                r.firstX = x;
                r.firstY = y;
                r.lastX = end;
                r.lastY = y;
                FaceLight light;
                light.gradient = true;
                light.firstX = light.beforeX = x;
                light.lastX = light.afterX = end;
                light.firstY = light.beforeY = light.lastY = light.afterY = y;
                beamAlong(r, static_cast<float>(x), static_cast<float>(end + 1), plane - kJoistHalfHeight, 0.0F,
                          Rgba8{176, 158, 140, 255}, light, z - 1);
                out_.placements.back().facing = render::kUndersideLift;
                x = end + 1;
            }
        }
    }

    /// P15+ DRESS: THE ASHLAR. Level 2's walls were the concrete cell's
    /// atlas face -- a dotted grid that read as a placeholder. They are the
    /// stone the draft says they are, "ashlar older than the port": the
    /// ruin-wall piece fitted to every wall face that looks into a room,
    /// a run at a time, cut into modules about a man's reach wide so the
    /// blocks stay blocks. Each module stands a few centimetres proud of
    /// the cell's face (the face stays behind it, unseen), runs into the
    /// vault's boards, and at an outside corner laps past the edge so the
    /// two faces close. Turned end for end by the cell's hash so the eye
    /// never meets the same course twice in a row.
    void dungeonAshlar() {
        const PieceSpec* ashlar = catalogue_.itemPiece("dress:outfall_ashlar");
        if (ashlar == nullptr) {
            return;
        }
        constexpr std::int32_t z = kOutfallLevel2Band;
        const float floorY = render::bandSurface(z);
        const float top = render::bandSurface(z + 1) - render::kFloorSlab;
        const float meshW = std::max(0.01F, ashlar->maxX - ashlar->minX);
        const float meshH = std::max(0.01F, ashlar->height);
        const float meshT = std::max(0.01F, ashlar->thickness);
        constexpr float kProud = 0.04F;
        constexpr float kThick = 0.16F;
        constexpr float kOuterLap = 0.05F;
        constexpr float kModule = 2.3F;
        constexpr float kJointStep = 0.03F;
        constexpr float kJointLap = 0.02F;
        const auto ours = [&](std::int32_t x, std::int32_t y) {
            return tiles_.inBounds(x, y, z) && isWall(tiles_, x, y, z) && !outfallDressedCell(tiles_, x, y, z) &&
                   !outfallGlowstoneCell(tiles_, x, y, z);
        };
        const auto open = [&](std::int32_t x, std::int32_t y) {
            return tiles_.inBounds(x, y, z) && (isOpenish(tiles_, x, y, z) || outfallDressedCell(tiles_, x, y, z));
        };
        for (int side = 0; side < 4; ++side) {
            const bool alongX = side == kNorth || side == kSouth;
            const std::int32_t dx = kSideDx[side];
            const std::int32_t dy = kSideDy[side];
            const std::int32_t fixedCount = alongX ? tiles_.sizeY() : tiles_.sizeX();
            const std::int32_t alongCount = alongX ? tiles_.sizeX() : tiles_.sizeY();
            for (std::int32_t f = 0; f < fixedCount; ++f) {
                const auto cellX = [&](std::int32_t a) { return alongX ? a : f; };
                const auto cellY = [&](std::int32_t a) { return alongX ? f : a; };
                const auto exposed = [&](std::int32_t a) {
                    return ours(cellX(a), cellY(a)) && open(cellX(a) + dx, cellY(a) + dy);
                };
                std::int32_t a = 0;
                while (a < alongCount) {
                    if (!exposed(a)) {
                        ++a;
                        continue;
                    }
                    std::int32_t b = a;
                    while (b + 1 < alongCount && exposed(b + 1)) {
                        ++b;
                    }
                    // An outside corner: the face's own line runs on past
                    // the run into the open.
                    const float lapA = open(cellX(a - 1), cellY(a - 1)) ? kOuterLap : 0.0F;
                    const float lapB = open(cellX(b + 1), cellY(b + 1)) ? kOuterLap : 0.0F;
                    const float from = static_cast<float>(a) - lapA;
                    const float length = static_cast<float>(b - a + 1) + lapA + lapB;
                    const std::int32_t modules = std::max<std::int32_t>(1, static_cast<std::int32_t>(std::lround(length / kModule)));
                    const float width = length / static_cast<float>(modules);
                    // The face's plane, and the piece's middle a little into
                    // the room from it (half its depth, less how proud).
                    const float plane = static_cast<float>(f) + ((alongX ? dy : dx) > 0 ? 1.0F : 0.0F);
                    const float middle = plane + static_cast<float>(alongX ? dy : dx) * (kProud - 0.5F * kThick);
                    const float facing = static_cast<float>(alongX ? dy : dx);
                    for (std::int32_t m = 0; m < modules; ++m) {
                        // Every other block stands 3 cm prouder and laps its
                        // neighbours by 2 cm at an inside joint, so a joint
                        // is a step in the stone and never a hairline of the
                        // atlas through it.
                        const bool proud = (m & 1) != 0;
                        const float lapL = proud && m > 0 ? kJointLap : 0.0F;
                        const float lapR = proud && m + 1 < modules ? kJointLap : 0.0F;
                        const float centre = from + (static_cast<float>(m) + 0.5F) * width + 0.5F * (lapR - lapL);
                        const float span = width + lapL + lapR;
                        const float depth = middle + (proud ? facing * kJointStep : 0.0F);
                        const std::int32_t c0 = std::clamp(static_cast<std::int32_t>(std::floor(centre - 0.5F * width + 0.01F)), a, b);
                        const std::int32_t c1 = std::clamp(static_cast<std::int32_t>(std::floor(centre + 0.5F * width - 0.01F)), a, b);
                        const std::uint32_t hash = cellHash(cellX(c0), cellY(c0), z + side * 7, kSaltCobble);
                        const float yaw = (alongX ? 0.0F : kHalfPi) + ((hash & 1U) != 0U ? kPi : 0.0F);
                        const auto shade = static_cast<std::uint8_t>(232U + ((hash >> 4) % 24U));
                        const Vec3 at = alongX ? Vec3{centre, floorY, depth} : Vec3{depth, floorY, centre};
                        pointPiece(PieceRole::Item, *ashlar, at, yaw, cellX(c0) + dx, cellY(c0) + dy, z,
                                   Rgba8{shade, shade, shade, 255},
                                   Vec3{span / meshW, (top - floorY + 0.03F) / meshH, kThick / meshT});
                        StaticPlacement& p = out_.placements.back();
                        p.lightX2 = p.endBX = cellX(c1) + dx;
                        p.lightY2 = p.endBY = cellY(c1) + dy;
                        p.radius = width;
                    }
                    a = b + 1;
                }
            }
        }
    }

    /// P15+ DRESS: THE CRYPT'S FLOOR. The Old Stone and the Hanging Hall
    /// stand on the concrete cell's atlas floor, the same dotted grid as the
    /// walls. They are laid with square stone flags now, in blocks of two
    /// and three, each turned by its own hash, kept low so a boot stands on
    /// them and not in them; a one-wide leftover takes the same flags at a
    /// third so the joints still run.
    void dungeonFlags() {
        const PieceSpec* flags = catalogue_.itemPiece("dress:outfall_flags");
        if (flags == nullptr) {
            return;
        }
        constexpr std::int32_t z = kOutfallLevel2Band;
        const int reman = outfallMaterialId("reman_concrete");
        if (reman < 0) {
            return;
        }
        const auto same = [&](std::int32_t x, std::int32_t y) {
            return floorCell(x, y, z) && tiles_.material(x, y, z) == static_cast<std::uint16_t>(reman);
        };
        resetCover();
        for (const std::int32_t minSide : {2, 1}) {
            mergeRectangles(z, minSide, minSide == 1 ? 1 : 3, same,
                            [&](std::int32_t x, std::int32_t y, std::int32_t w, std::int32_t h) {
                                const std::uint32_t hash = cellHash(x, y, z, kSaltCobble);
                                const int turns = w == h ? static_cast<int>((hash >> 8) & 3U) : 0;
                                const auto shade = static_cast<std::uint8_t>(226U + ((hash >> 3) % 30U));
                                blockPiece(PieceRole::Item, *flags, x, y, z, w, h, render::bandSurface(z),
                                           Rgba8{shade, shade, shade, 255}, turns);
                                // Laid low: a boot on them, not in them.
                                out_.placements.back().instance.scale.y *= 0.3F;
                            });
        }
        resetCover();
        dungeonTideRun();
    }

    /// P15+ STAGE ROUND 2 (V8): THE TIDE-RUN HAS THE TIDE IN IT. The map's
    /// run (dungeon_outfall.json place 9, x40..52 y42..66 on level 2) holds no
    /// fluid, so it drew as a dry cellar under a name about water. A hand of
    /// harbour water down the run's middle two tiles, render-only: the sim's
    /// floor is where it was, a boot goes in it, not under it.
    void dungeonTideRun() {
        const PieceSpec* spec = catalogue_.piece(PieceRole::Water);
        if (spec == nullptr) {
            return;
        }
        constexpr std::int32_t z = kOutfallLevel2Band;
        const auto channel = [&](std::int32_t x, std::int32_t y) {
            return x >= 45 && x <= 46 && y >= 42 && y <= 66 && floorCell(x, y, z);
        };
        resetCover();
        mergeRectangles(z, 1, std::max(1, spec->maxBlock), channel,
                        [&](std::int32_t x, std::int32_t y, std::int32_t w, std::int32_t h) {
                            blockPiece(PieceRole::Water, *spec, x, y, z, w, h, render::bandSurface(z),
                                       Rgba8{});
                        });
        resetCover();
    }

    /// PHASE 15 R3-STAGE: the sawn grate in the quay (docks 203..204, 57;
    /// sim/dungeon.hpp kSurfaceOutfall). The map has it as two steel cells
    /// in the seawall top, which drew as a dark slab in the paving. Dressed
    /// here, render-only: the black of the drop, the grate's frame and its
    /// bars lying across it, the two sawn ones lifted out and leaned on the
    /// kerb, and the first treads of the steps going down in the gap.
    /// outfall_stage.cpp lights it from below.
    void quayOutfall() {
        if (!docks_) {
            return;
        }
        const PieceSpec* strip = catalogue_.piece(PieceRole::FloorStrip);
        const PieceSpec* rail = catalogue_.piece(PieceRole::PostRail);
        if (strip == nullptr || rail == nullptr) {
            return;
        }
        constexpr std::int32_t kBand = kTarwalkCBand;
        const float floor = render::bandSurface(kBand);
        const auto cellOf = [](float v) { return static_cast<std::int32_t>(std::floor(v)); };
        // A flat slab from (x0, y0) to (x1, y1), `dy` over the quay.
        const auto slab = [&](float x0, float y0, float x1, float y1, float dy, Rgba8 tint) {
            const float sx = (x1 - x0) / std::max(0.01F, strip->maxX - strip->minX);
            const float sz = (y1 - y0) / std::max(0.01F, strip->maxZ - strip->minZ);
            const float ox = x0 - strip->minX * sx;
            const float oz = y0 - strip->minZ * sz;
            pointPiece(PieceRole::FloorStrip, *strip, Vec3{ox, floor + dy, oz}, 0.0F, cellOf(x0 + 0.01F),
                       cellOf(y0 + 0.01F), kBand, tint, Vec3{sx, 1.0F, sz});
        };
        const float run = std::max(0.01F, (rail->maxZ - rail->minZ) * rail->scale);
        // A bar north-south from y0 to y1 at x, `dy` up.
        const auto barY = [&](float x, float y0, float y1, float dy, float thick, Rgba8 tint, float pitch = 0.0F) {
            pointPiece(PieceRole::PostRail, *rail, Vec3{x, floor + dy, y0}, 0.0F, cellOf(x), cellOf(y0), kBand, tint,
                       Vec3{thick, thick, (y1 - y0) / run});
            out_.placements.back().instance.pitch = pitch;
        };
        const auto barX = [&](float x0, float x1, float y, float dy, float thick, Rgba8 tint) {
            pointPiece(PieceRole::PostRail, *rail, Vec3{x0, floor + dy, y}, 3.0F * kHalfPi, cellOf(x0), cellOf(y),
                       kBand, tint, Vec3{thick, thick, (x1 - x0) / run});
        };
        constexpr Rgba8 kDrop{10, 11, 13, 255};
        constexpr Rgba8 kIron{86, 76, 68, 255};
        constexpr Rgba8 kRust{122, 74, 44, 255};
        constexpr Rgba8 kTread{112, 108, 100, 255};
        constexpr Rgba8 kTreadLow{70, 68, 64, 255};
        constexpr float kX0 = 203.02F;
        constexpr float kX1 = 204.98F;
        constexpr float kY0 = 57.04F;
        constexpr float kY1 = 57.96F;
        // The drop: black, a hair over the steel so it never zippers.
        slab(kX0, kY0, kX1, kY1, 0.035F, kDrop);
        // The steps down, in the sawn gap (x 203.6..204.4): a tread at the
        // gap's south lip and the next one further in, darker, narrower.
        slab(203.62F, 57.5F, 204.38F, 57.94F, 0.045F, kTread);
        slab(203.68F, 57.18F, 204.32F, 57.46F, 0.045F, kTreadLow);
        // The frame: four flat irons round the opening.
        barX(kX0 - 0.04F, kX1 + 0.04F, kY0, 0.05F, 0.6F, kIron);
        barX(kX0 - 0.04F, kX1 + 0.04F, kY1, 0.05F, 0.6F, kIron);
        barY(kX0, kY0, kY1, 0.05F, 0.6F, kIron);
        barY(kX1, kY0, kY1, 0.05F, 0.6F, kIron);
        // The bars every quarter tile; the two over the gap sawn through,
        // stubs left at the frame, rust-paste on the cuts.
        for (int k = 0; k < 8; ++k) {
            const float bx = 203.25F + 0.25F * static_cast<float>(k);
            if (k == 3 || k == 4) {
                barY(bx, kY0, kY0 + 0.1F, 0.07F, 0.42F, kRust);
                barY(bx, kY1 - 0.1F, kY1, 0.07F, 0.42F, kRust);
                continue;
            }
            barY(bx, kY0, kY1, 0.07F, 0.42F, kIron);
        }
        // The sawn pair, set back: lying on the quay by the kerb, cut ends
        // red with the paste. P15+ DRESS: ON the setts (their crowns stand
        // 0.074 over the floor), not under them -- laid at 0.02 the stones
        // came up through the iron and the paste read as the grate's frame
        // poking out of the paving.
        constexpr float kSettCrown = 0.078F;
        barX(204.2F, 205.1F, 58.32F, kSettCrown, 0.42F, kIron);
        barX(204.3F, 205.2F, 58.5F, kSettCrown, 0.42F, kIron);
        barX(204.2F, 204.3F, 58.32F, kSettCrown + 0.01F, 0.46F, kRust);
        barX(204.3F, 204.4F, 58.5F, kSettCrown + 0.01F, 0.46F, kRust);
    }

    /// PHASE 15 (F3): the Outfall dressed by hand, one prop for every clue
    /// line and the Parlour kept as a front room. The furniture and grate
    /// cells the generator lays are walls for the feet and have no box
    /// (chunk_mesher, dungeon_look.hpp): every one of them is dressed here.
    void dungeonProps() {
        const PieceSpec* post = catalogue_.piece(PieceRole::Post);
        const PieceSpec* rail = catalogue_.piece(PieceRole::PostRail);
        const PieceSpec* gatePost = catalogue_.piece(PieceRole::GatePost);
        const PieceSpec* barrel = catalogue_.piece(PieceRole::PropBarrel);
        const PieceSpec* crate = catalogue_.piece(PieceRole::PropCrate);
        const PieceSpec* sack = catalogue_.piece(PieceRole::PropSack);
        const PieceSpec* strip = catalogue_.piece(PieceRole::FloorStrip);
        const PieceSpec* table = catalogue_.piece(PieceRole::Table);
        const PieceSpec* stool = catalogue_.piece(PieceRole::Stool);
        const PieceSpec* shelf = catalogue_.piece(PieceRole::Shelf);
        const PieceSpec* bottle = catalogue_.piece(PieceRole::Bottle);
        const PieceSpec* mug = catalogue_.piece(PieceRole::Mug);
        const PieceSpec* plaster = catalogue_.piece(PieceRole::WallPlaster);
        const PieceSpec* fill = catalogue_.piece(PieceRole::FloorFill);
        const PieceSpec* joist = catalogue_.piece(PieceRole::Joist);
        const PieceSpec* rope = catalogue_.piece(PieceRole::Rope);
        const PieceSpec* rubble = catalogue_.piece(PieceRole::RoofTile);
        const PieceSpec* lantern = catalogue_.itemPiece("lantern");
        const PieceSpec* cloth = catalogue_.itemPiece("coat");
        const PieceSpec* coil = catalogue_.itemPiece("rope");
        const PieceSpec* plank = catalogue_.itemPiece("letter");
        constexpr std::int32_t kL1 = kOutfallLevel1Band;
        constexpr std::int32_t kL2 = kOutfallLevel2Band;
        // P15+ DRESS: the crypt's own stone first -- the ashlar faces and the
        // flags -- so everything below stands in front of it.
        dungeonAshlar();
        dungeonFlags();
        const auto cellOf = [](float v) { return static_cast<std::int32_t>(std::floor(v)); };
        // A piece at the tile point (x, y), `dy` over the band's floor.
        const auto put = [&](PieceRole role, const PieceSpec* spec, float x, float y, std::int32_t band,
                             float yaw, Vec3 scale = Vec3{1.0F, 1.0F, 1.0F}, Rgba8 tint = Rgba8{},
                             float dy = 0.0F) {
            if (spec == nullptr || !tiles_.inBounds(cellOf(x), cellOf(y), band)) {
                return false;
            }
            pointPiece(role, *spec, Vec3{x, render::bandSurface(band) + dy, y}, yaw, cellOf(x), cellOf(y),
                       band, tint, scale);
            return true;
        };
        // A flat quad (the thin plaster wall, its origin at its bottom-left
        // and its face on +Z) centred on (x, y) at `dy`, `w` by `h`, its
        // face turned to `yaw`: chalk, a slit, a board.
        const auto quad = [&](float x, float y, std::int32_t band, float dy, float w, float h, float yaw,
                              Rgba8 tint, float roll = 0.0F) {
            if (plaster == nullptr) {
                return;
            }
            const float c = std::cos(yaw);
            const float s = std::sin(yaw);
            const float sx = w / std::max(0.01F, plaster->width);
            const float sy = h / std::max(0.01F, plaster->height);
            if (put(PieceRole::WallPlaster, plaster, x - 0.5F * w * c, y - 0.5F * w * s, band, yaw,
                    Vec3{sx / std::max(0.01F, plaster->scale), sy / std::max(0.01F, plaster->scale), 1.0F},
                    tint, dy - 0.5F * h - plaster->lift)) {
                out_.placements.back().instance.roll = roll;
            }
        };
        // A dark streak on the floor from (x0, y0) to (x1, y1), `w` wide:
        // the stone strip turned along it, its near end at the start.
        const auto streak = [&](float x0, float y0, float x1, float y1, std::int32_t band, float w, Rgba8 tint) {
            if (strip == nullptr) {
                return;
            }
            const float dx = x1 - x0;
            const float dz = y1 - y0;
            const float len = std::sqrt(dx * dx + dz * dz);
            if (len < 0.01F) {
                return;
            }
            const float yaw = std::atan2(dx / len, -dz / len);
            const float sx = w / std::max(0.01F, strip->maxX - strip->minX);
            const float sz = len / std::max(0.01F, strip->maxZ - strip->minZ);
            const float across = 0.5F * (strip->minX + strip->maxX) * sx;
            put(PieceRole::FloorStrip, strip, x0 - across * std::cos(yaw), y0 - across * std::sin(yaw), band,
                yaw, Vec3{sx, 1.0F, sz}, tint, 0.012F);
        };
        // A bar or a beam lying east-west from x0 to x1 at (y, dy).
        const auto railX = [&](float x0, float x1, float y, std::int32_t band, float dy, float thick, Rgba8 tint) {
            if (rail == nullptr) {
                return;
            }
            const float run = std::max(0.01F, (rail->maxZ - rail->minZ) * rail->scale);
            put(PieceRole::PostRail, rail, x0, y, band, 3.0F * kHalfPi, Vec3{thick, thick, (x1 - x0) / run}, tint,
                dy);
        };
        // The same north-south from y0 to y1 at x.
        const auto railY = [&](float y0, float y1, float x, std::int32_t band, float dy, float thick, Rgba8 tint) {
            if (rail == nullptr) {
                return;
            }
            const float run = std::max(0.01F, (rail->maxZ - rail->minZ) * rail->scale);
            put(PieceRole::PostRail, rail, x, y0, band, 0.0F, Vec3{thick, thick, (y1 - y0) / run}, tint, dy);
        };
        const float storey = render::bandSurface(kL1 + 1) - render::kFloorSlab - render::bandSurface(kL1);
        constexpr Rgba8 kIronBar{74, 70, 66, 255};
        constexpr Rgba8 kChalk{232, 228, 216, 255};
        constexpr Rgba8 kTimber{120, 96, 72, 255};
        // An iron bar from dy0 to dy1 standing at (x, y).
        const auto bar = [&](float x, float y, std::int32_t band, float dy0, float dy1) {
            if (post == nullptr) {
                return;
            }
            const float h = std::max(0.05F, (dy1 - dy0) / std::max(0.01F, post->height * post->scale));
            put(PieceRole::Post, post, x, y, band, 0.0F, Vec3{0.32F, h, 0.32F}, kIronBar, dy0);
        };
        // Chalk tallies on a wall face: `count` strokes in fives, the fifth
        // struck across, from (x, y) along the face's own +X.
        const auto tallies = [&](float x, float y, std::int32_t band, float dy, float yaw, int count) {
            const float c = std::cos(yaw);
            const float s = std::sin(yaw);
            float along = 0.0F;
            for (int i = 0; i < count; ++i) {
                if (i % 5 == 4) {
                    quad(x + (along - 0.28F) * c, y + (along - 0.28F) * s, band, dy + 0.09F, 0.03F, 0.36F, yaw,
                         kChalk, -1.05F);
                    along += 0.12F;
                    continue;
                }
                quad(x + along * c, y + along * s, band, dy, 0.024F, 0.26F, yaw, kChalk);
                along += 0.07F;
            }
        };

        // --- 1. The Grate Arm (level 1): the sawn bars and the drag marks.
        // The grate row is y = 39, x 46..48; the bars stand just inside the
        // room's face, every quarter tile. Two are sawn through: a stub at
        // the floor, a stub from the vault, the gap a man was dragged
        // through between them.
        for (int k = 0; k < 12; ++k) {
            const float bx = 46.125F + 0.25F * static_cast<float>(k);
            if (k == 5 || k == 6) {
                bar(bx, 39.86F, kL1, 0.0F, 0.14F);
                bar(bx, 39.86F, kL1, 1.95F, storey);
                continue;
            }
            bar(bx, 39.86F, kL1, 0.0F, storey);
        }
        railX(45.95F, 49.05F, 39.86F, kL1, 0.32F, 0.55F, kIronBar);
        railX(45.95F, 49.05F, 39.86F, kL1, storey - 0.18F, 0.55F, kIronBar);
        // A sawn length lies where it fell.
        if (put(PieceRole::Post, post, 47.1F, 40.5F, kL1, 1.2F, Vec3{0.32F, 0.32F, 0.32F}, kIronBar, 0.04F)) {
            out_.placements.back().instance.pitch = kHalfPi;
        }
        // DRAG MARKS RUN IN FROM THE SAWN BARS (clue_d1, 47,46).
        constexpr Rgba8 kDrag{58, 48, 40, 255};
        streak(47.35F, 40.15F, 47.05F, 46.2F, kL1, 0.10F, kDrag);
        streak(47.75F, 40.15F, 47.55F, 46.3F, kL1, 0.08F, kDrag);
        put(PieceRole::PropSack, sack, 43.6F, 48.6F, kL1, 0.8F);

        // --- 2. The Junction: the barred city drain (y = 65, x 47..50),
        // whole, and the crew's count chalked on the brick beside it.
        for (int k = 0; k < 16; ++k) {
            bar(47.125F + 0.25F * static_cast<float>(k), 65.14F, kL1, 0.0F, storey);
        }
        railX(46.95F, 51.05F, 65.14F, kL1, 0.32F, 0.55F, kIronBar);
        railX(46.95F, 51.05F, 65.14F, kL1, storey - 0.18F, 0.55F, kIronBar);
        // CHALK TALLIES ON THE BRICK BY THE BARRED CITY DRAIN (clue_d2).
        tallies(53.2F, 64.97F, kL1, 1.35F, kPi, 14);
        tallies(53.2F, 64.97F, kL1, 0.95F, kPi, 9);

        // --- 3. The Cut: the barrel maze. Every oak cell is two barrels and
        // one up on them, STAVE'S HOOP-MARKS on every one (clue_d3).
        for (const float bx : {63.0F, 69.0F, 75.0F}) {
            for (const float by : {55.0F, 61.0F}) {
                const float turn = (bx + by) * 0.37F;
                put(PieceRole::PropBarrel, barrel, bx + 0.27F, by + 0.5F, kL1, turn);
                put(PieceRole::PropBarrel, barrel, bx + 0.73F, by + 0.5F, kL1, turn + 1.1F);
                put(PieceRole::PropBarrel, barrel, bx + 0.5F, by + 0.48F, kL1, turn + 2.3F, Vec3{1.0F, 1.0F, 1.0F},
                    Rgba8{}, 0.86F);
            }
        }
        put(PieceRole::PropBarrel, barrel, 59.6F, 52.7F, kL1, 0.4F);
        put(PieceRole::PropBarrel, barrel, 60.4F, 52.6F, kL1, 1.9F);
        put(PieceRole::PropCrate, crate, 79.3F, 63.4F, kL1, 0.15F);

        // --- 4. Under the Hold: TWO CRATE-BEDS ... ONE IS EMPTY (clue_d4).
        // A bed is two runners and a deck of boards; the first still has
        // its crate, the second only the clean square where one stood.
        for (const float bx : {65.0F, 73.0F}) {
            if (joist != nullptr) {
                const float run = std::max(0.01F, (joist->maxZ - joist->minZ) * joist->scale);
                for (const float rx : {bx + 0.18F, bx + 0.82F}) {
                    put(PieceRole::Joist, joist, rx, 43.04F, kL1, 0.0F, Vec3{0.45F, 0.42F, 0.92F / run}, kTimber,
                        0.0F);
                }
            }
            if (fill != nullptr) {
                blockPiece(PieceRole::FloorFill, *fill, static_cast<std::int32_t>(bx), 43, kL1, 1, 1,
                           render::bandSurface(kL1) + 0.13F, Rgba8{150, 122, 92, 255});
            }
        }
        put(PieceRole::PropCrate, crate, 65.5F, 43.5F, kL1, 0.05F, Vec3{1.0F, 1.0F, 1.0F}, Rgba8{}, 0.14F);
        put(PieceRole::Item, coil, 69.4F, 41.2F, kL1, 0.6F);
        // R3-STAGE: THE CHOKED BREACH, a crack of day through it -- the rope
        // the crates came down on still hanging from it, the spoil it shed
        // heaped under it between the two beds.
        if (rope != nullptr) {
            const float hang = storey - 0.05F;
            put(PieceRole::Rope, rope, 69.62F, 43.32F, kL1, 0.4F,
                Vec3{0.55F, hang / std::max(0.01F, rope->height * rope->scale), 0.55F}, Rgba8{196, 178, 140, 255},
                0.0F);
        }
        put(PieceRole::RoofTile, rubble, 69.2F, 43.6F, kL1, 0.7F, Vec3{0.9F, 0.9F, 0.9F});
        put(PieceRole::RoofTile, rubble, 70.0F, 43.1F, kL1, 2.3F, Vec3{0.75F, 0.75F, 0.75F});
        put(PieceRole::PropSack, sack, 75.3F, 48.7F, kL1, 2.2F);

        // --- 5. The Holdout: the barricade (x = 88, y 54..56 and 62..64),
        // SIX BEDROLLS BEHIND IT (clue_d5), and the holdout's crossbow.
        for (const float by : {54.0F, 55.0F, 56.0F, 62.0F, 63.0F, 64.0F}) {
            const float turn = by * 0.61F;
            put(PieceRole::PropCrate, crate, 88.5F, by + 0.5F, kL1, turn);
            if (static_cast<int>(by) % 2 == 0) {
                put(PieceRole::PropCrate, crate, 88.5F, by + 0.5F, kL1, turn + 0.4F, Vec3{0.85F, 0.85F, 0.85F},
                    Rgba8{}, 0.68F);
            }
        }
        for (const float y0 : {54.0F, 62.0F}) {
            railY(y0 - 0.1F, y0 + 3.1F, 88.08F, kL1, 0.95F, 1.0F, Rgba8{});
            railY(y0 - 0.1F, y0 + 3.1F, 88.08F, kL1, 0.45F, 1.0F, Rgba8{});
        }
        constexpr Rgba8 kWool[6] = {Rgba8{104, 92, 76, 255}, Rgba8{86, 82, 74, 255}, Rgba8{112, 84, 64, 255},
                                    Rgba8{78, 80, 70, 255},  Rgba8{96, 74, 60, 255}, Rgba8{90, 88, 80, 255}};
        int roll = 0;
        for (const float bx : {90.0F, 92.0F, 94.0F, 96.0F, 98.0F, 100.0F}) {
            put(PieceRole::Item, cloth, bx + 0.5F, 65.45F, kL1, 0.08F * static_cast<float>(roll % 3) - 0.08F,
                Vec3{1.15F, 0.26F, 2.0F}, kWool[roll], 0.0F);
            ++roll;
        }
        // R3-STAGE: and the two still slept in, laid out by the crew's
        // lantern in sight of the door (outfall_stage.cpp lights them; the
        // clue's prompt sits on them).
        put(PieceRole::Item, cloth, 96.0F, 61.2F, kL1, 1.35F, Vec3{1.2F, 0.3F, 2.1F}, kWool[2], 0.0F);
        put(PieceRole::Item, cloth, 98.6F, 61.4F, kL1, 1.82F, Vec3{1.15F, 0.28F, 2.0F}, kWool[0], 0.0F);
        put(PieceRole::Item, cloth, 98.9F, 62.3F, kL1, 0.2F, Vec3{0.5F, 0.45F, 0.6F}, kWool[4], 0.0F);
        // The crossbow, spanned and laid on a crate at his hand: a stock
        // and a bow across it.
        put(PieceRole::PropCrate, crate, 92.7F, 58.5F, kL1, 0.2F);
        if (joist != nullptr) {
            const float run = std::max(0.01F, (joist->maxZ - joist->minZ) * joist->scale);
            put(PieceRole::Joist, joist, 93.1F, 58.52F, kL1, kHalfPi + 0.05F, Vec3{0.24F, 0.2F, 0.85F / run},
                Rgba8{150, 116, 84, 255}, 0.86F);
        }
        railY(58.1F, 58.95F, 92.3F, kL1, 0.88F, 0.4F, Rgba8{});

        // --- 6. The Old Stone (level 2): the cracked glowstone is ashlar
        // now (the mesher); its crack still holds a little of the old light.
        constexpr Rgba8 kCrackGlow{255, 150, 90, 255};
        // R3-STAGE: the pillar stands in sight of the door now (101, 57);
        // the crack runs down its west face and round onto its south.
        if (plaster != nullptr) {
            quad(100.98F, 57.5F, kL2, 1.25F, 0.06F, 2.0F, 3.0F * kHalfPi, kCrackGlow, 0.08F);
            out_.placements.back().selfLit = true;
            out_.placements.back().mode = kDrawPlain;
            quad(101.4F, 58.02F, kL2, 1.05F, 0.04F, 1.3F, 0.0F, kCrackGlow, -0.1F);
            out_.placements.back().selfLit = true;
            out_.placements.back().mode = kDrawPlain;
        }
        put(PieceRole::Item, rubble, 100.55F, 57.7F, kL2, 0.3F, Vec3{0.6F, 0.6F, 0.6F});

        // --- 7. The Hanging Hall: the ropes the hung hang from (the bodies
        // are the actor pass's, render3d/actor_instances.cpp) and Dray's
        // night-watchman's TALLY-BOARD (clue_d6).
        const float vault = render::bandSurface(kL2 + 1) - render::kFloorSlab;
        if (rope != nullptr) {
            constexpr float kHung[3][2] = {{82.5F, 56.5F}, {80.5F, 62.5F}, {79.5F, 58.5F}};
            for (const auto& at : kHung) {
                const float drop = 0.42F;
                put(PieceRole::Rope, rope, at[0], at[1], kL2, 0.0F,
                    Vec3{0.6F, drop / std::max(0.01F, rope->height * rope->scale), 0.6F}, Rgba8{},
                    vault - render::bandSurface(kL2) - drop);
            }
        }
        put(PieceRole::Item, plank, 79.82F, 58.42F, kL2, kHalfPi, Vec3{1.0F, 1.0F, 1.0F}, Rgba8{}, 1.32F);

        // --- 8. The Parlour: kept like a front room. Table and chair on a
        // rug, a lamp on the table, a basin by the wall, a shelf of
        // bottles, and in the south wall the gap the Thin Fellow goes by.
        put(PieceRole::Item, cloth, 61.4F, 58.3F, kL2, kHalfPi, Vec3{4.0F, 0.04F, 5.2F}, Rgba8{150, 92, 70, 255});
        put(PieceRole::Table, table, 62.5F, 58.5F, kL2, 0.0F);
        constexpr Rgba8 kStoolWood{150, 112, 78, 255};
        put(PieceRole::Stool, stool, 62.5F, 56.6F, kL2, kPi, Vec3{1.0F, 1.0F, 1.0F}, kStoolWood);
        put(PieceRole::Stool, stool, 63.7F, 58.6F, kL2, 3.0F * kHalfPi, Vec3{1.0F, 1.0F, 1.0F}, kStoolWood);
        if (lantern != nullptr && table != nullptr) {
            put(PieceRole::Item, lantern, 62.3F, 58.35F, kL2, 0.4F, Vec3{1.0F, 1.0F, 1.0F}, Rgba8{},
                table->height * table->scale + 0.3F - lantern->lift);
        }
        put(PieceRole::Mug, mug, 62.8F, 58.75F, kL2, 0.0F, Vec3{1.0F, 1.0F, 1.0F}, Rgba8{},
            table != nullptr ? table->height * table->scale : 0.68F);
        // The basin: a washtub cut low, a jug beside it.
        put(PieceRole::PropBarrel, barrel, 55.0F, 52.9F, kL2, 0.0F, Vec3{1.0F, 0.34F, 1.0F}, Rgba8{150, 140, 128, 255});
        put(PieceRole::Bottle, bottle, 55.7F, 52.7F, kL2, 0.0F, Vec3{1.6F, 1.6F, 1.6F});
        if (shelf != nullptr) {
            put(PieceRole::Shelf, shelf, 59.0F, 52.07F, kL2, 0.0F, Vec3{1.0F, 1.0F, 1.0F}, Rgba8{}, 1.25F);
            for (const float bx : {58.65F, 58.95F, 59.4F}) {
                put(PieceRole::Bottle, bottle, bx, 52.27F, kL2, 0.0F, Vec3{1.0F, 1.0F, 1.0F}, Rgba8{},
                    1.25F + 0.03F);
            }
        }
        put(PieceRole::PropCrate, crate, 69.3F, 53.0F, kL2, 0.15F);
        // THE GAP: a slit in the south wall's face (y = 67), cut where the
        // stones were drawn out, and the stones at its foot. The wall down
        // there is near black, so a black slit vanished into it: the slit
        // holds the outfall's cold glimmer beyond, drawn at its own dim
        // colour, with its ragged shoulders black against that.
        // P15+ STAGE: the ragged shoulders were two black quads rolled
        // through the glimmer's plane, and they drew as black shards stuck
        // to the wall (round 5's escape-knife). Now the slit's dark edge is
        // one upright quad set back behind the glimmer -- four centimetres,
        // so neither fights the other or the wall for the depth buffer.
        constexpr Rgba8 kOutfallGlimmer{46, 60, 70, 255};
        if (plaster != nullptr) {
            quad(62.5F, 66.94F, kL2, 0.94F, 0.46F, 1.92F, kPi, Rgba8{10, 9, 9, 255});
            quad(62.5F, 66.90F, kL2, 0.9F, 0.3F, 1.8F, kPi, kOutfallGlimmer);
            out_.placements.back().selfLit = true;
            out_.placements.back().mode = kDrawPlain;
        }
        put(PieceRole::RoofTile, rubble, 62.1F, 66.55F, kL2, 0.4F, Vec3{0.8F, 0.8F, 0.8F});
        put(PieceRole::RoofTile, rubble, 63.0F, 66.65F, kL2, 2.1F, Vec3{0.7F, 0.7F, 0.7F});

        // --- 9. The Tide-Run: the run's stores (oak at 43,52 and 49,52) and
        // Merle's four-post lift frame over the way out.
        put(PieceRole::PropCrate, crate, 43.5F, 52.5F, kL2, 0.1F);
        put(PieceRole::PropSack, sack, 43.5F, 52.5F, kL2, 0.7F, Vec3{0.8F, 0.8F, 0.8F}, Rgba8{}, 0.7F);
        put(PieceRole::PropBarrel, barrel, 49.3F, 52.5F, kL2, 0.0F);
        put(PieceRole::PropBarrel, barrel, 49.75F, 52.5F, kL2, 1.0F);
        const PieceSpec* liftPost = gatePost != nullptr ? gatePost : post;
        const PieceRole liftRole = gatePost != nullptr ? PieceRole::GatePost : PieceRole::Post;
        for (const float lx : {44.7F, 47.3F}) {
            for (const float ly : {43.3F, 45.2F}) {
                put(liftRole, liftPost, lx, ly, kL2, 0.0F);
            }
        }
        put(PieceRole::FloorStrip, strip, 46.0F, 44.2F, kL2, 0.0F);
        put(PieceRole::PropBarrel, barrel, 41.2F, 45.5F, kL2, 0.0F);
        put(PieceRole::PropCrate, crate, 51.2F, 49.5F, kL2, 0.25F);
    }

    // --- furniture --------------------------------------------------------

    /// Round every indoor lantern: tables with benches and mugs on clear
    /// floor, shelves with bottles on the indoor masonry faces, and a
    /// fireplace on any free-standing two-cell masonry block in a roofed
    /// room. All by tile hash, none in a doorway.
    void furniture() {
        const RuleKnobs& knobs = catalogue_.knobs();
        const PieceSpec* table = catalogue_.piece(PieceRole::Table);
        const PieceSpec* bench = catalogue_.piece(PieceRole::Bench);
        const PieceSpec* mug = catalogue_.piece(PieceRole::Mug);
        const PieceSpec* bottle = catalogue_.piece(PieceRole::Bottle);
        const PieceSpec* shelf = catalogue_.piece(PieceRole::Shelf);
        const PieceSpec* wall = catalogue_.piece(PieceRole::Wall);
        const float proud = wall != nullptr ? wall->thickness : 0.0F;
        // covered_ still holds the props' cells: nothing lands on a barrel.
        ensureCover();
        for (const render::Lamp& lamp : lamps_) {
            if (lamp.warmth != render::LampWarmth::Lantern || !tiles_.inBounds(lamp.x, lamp.y, lamp.z) ||
                !cellRoofed(tiles_, lamp.x, lamp.y, lamp.z)) {
                continue;
            }
            const std::int32_t z = lamp.z;
            for (std::int32_t y = lamp.y - kFurnitureReach; y <= lamp.y + kFurnitureReach; ++y) {
                for (std::int32_t x = lamp.x - kFurnitureReach; x <= lamp.x + kFurnitureReach; ++x) {
                    if (!tiles_.inBounds(x, y, z) || !floorCell(x, y, z) || !cellRoofed(tiles_, x, y, z) ||
                        covered(x, y, z) || gapAt(x, y, z) != nullptr) {
                        continue;
                    }
                    // A table wants a clear 3 x 3 of floor round it, on the
                    // lattice anchored at the lamp: every `tableEvery`th
                    // cell both ways, offset so the lamp's own cell is not
                    // one -- a spread, not a coin flip.
                    const std::int32_t pitch = knobs.tableEvery;
                    const bool onLattice =
                        pitch > 0 && (((x - lamp.x) % pitch + pitch) % pitch) == pitch / 2 &&
                        (((y - lamp.y) % pitch + pitch) % pitch) == pitch / 2;
                    bool clear = table != nullptr && onLattice;
                    for (std::int32_t oy = -1; oy <= 1 && clear; ++oy) {
                        for (std::int32_t ox = -1; ox <= 1 && clear; ++ox) {
                            clear = floorCell(x + ox, y + oy, z) && !covered(x + ox, y + oy, z) &&
                                    gapAt(x + ox, y + oy, z) == nullptr;
                        }
                    }
                    if (clear) {
                        tableAt(*table, bench, mug, x, y, z, cellHash(x, y, z, kSaltTable));
                        markCovered(x - 1, y - 1, z, 3, 3);
                        continue;
                    }
                    // A shelf on the one indoor masonry wall the cell stands
                    // against.
                    if (shelf == nullptr || knobs.shelfEvery <= 0) {
                        continue;
                    }
                    int wallSide = -1;
                    int wallCount = 0;
                    for (int s = 0; s < 4; ++s) {
                        if (isWall(tiles_, x + kSideDx[s], y + kSideDy[s], z)) {
                            wallSide = s;
                            ++wallCount;
                        }
                    }
                    // On a masonry face of a real wall, never on a free-standing
                    // block (a hearth wears its fireplace, not a shelf).
                    const std::int32_t wx = x + kSideDx[wallSide];
                    const std::int32_t wy = y + kSideDy[wallSide];
                    if (wallCount != 1 || wallClassAt(wx, wy, z) != WallClass::Masonry ||
                        wallNeighbours(wx, wy, z) < 2) {
                        continue;
                    }
                    const std::uint32_t h = cellHash(x, y, z, kSaltShelf);
                    if (h % static_cast<std::uint32_t>(knobs.shelfEvery) != 0U) {
                        continue;
                    }
                    shelfAt(*shelf, bottle, mug, x, y, z, wallSide, proud, h);
                    markCovered(x, y, z, 1, 1);
                }
            }
        }
        fireplaces();
        stools();
    }

    /// Stools round the indoor pillars: the free floor cell east and west of
    /// a lone indoor timber cell gets a stool pushed up to the pillar,
    /// turned a little by hash. The pillar is the sim's own table (a candle
    /// stands on it), so this is where the room sits.
    void stools() {
        const PieceSpec* stool = catalogue_.piece(PieceRole::Stool);
        const PieceSpec* pillar = catalogue_.piece(PieceRole::Pillar);
        if (stool == nullptr || pillar == nullptr) {
            return;
        }
        const std::int32_t zLo = std::max(0, catalogue_.minBand());
        for (std::int32_t z = zLo; z < tiles_.sizeZ(); ++z) {
            for (std::int32_t y = 1; y + 1 < tiles_.sizeY(); ++y) {
                for (std::int32_t x = 1; x + 1 < tiles_.sizeX(); ++x) {
                    if (!isPost(x, y, z) || !cellRoofed(tiles_, x, y, z)) {
                        continue;
                    }
                    for (int s = kEast; s <= kWest; s += 2) {
                        const std::int32_t nx = x + kSideDx[s];
                        const std::int32_t ny = y + kSideDy[s];
                        if (!floorCell(nx, ny, z) || covered(nx, ny, z) || gapAt(nx, ny, z) != nullptr) {
                            continue;
                        }
                        const std::uint32_t h = cellHash(nx, ny, z, kSaltStool);
                        // Against the pillar's face (the cell's edge plus the
                        // pillar's own bulge), the stool's own radius back.
                        const float push = 0.5F - pillar->thickness - stool->thickness;
                        propAt(PieceRole::Stool, *stool, nx, ny, z, opposite(s), h, push);
                        markCovered(nx, ny, z, 1, 1);
                    }
                }
            }
        }
    }

    /// A table on a cell, turned by hash, a bench each side, a mug or three.
    void tableAt(const PieceSpec& table, const PieceSpec* bench, const PieceSpec* mug, std::int32_t x,
                 std::int32_t y, std::int32_t z, std::uint32_t h) {
        const int q = static_cast<int>((h >> 8) & 1U);
        const float yaw = static_cast<float>(q) * kHalfPi;
        const Vec3 centre{static_cast<float>(x) + 0.5F, render::bandSurface(z), static_cast<float>(y) + 0.5F};
        pointPiece(PieceRole::Table, table, centre, yaw, x, y, z);
        if (bench != nullptr) {
            for (int side = -1; side <= 1; side += 2) {
                const Vec2 off = turn(Vec2{0.0F, kBenchOffset * static_cast<float>(side)}, q);
                pointPiece(PieceRole::Bench, *bench, Vec3{centre.x + off.x, centre.y, centre.z + off.z}, yaw,
                           x, y, z);
            }
        }
        if (mug != nullptr) {
            const float top = table.height * table.scale;
            const int mugs = 1 + static_cast<int>((h >> 10) & 1U) + static_cast<int>((h >> 11) & 1U);
            for (int i = 0; i < mugs; ++i) {
                const float along = (static_cast<float>(i) - 0.5F * static_cast<float>(mugs - 1)) * 0.55F;
                const float across = (static_cast<float>((h >> (13 + i)) & 1U) - 0.5F) * 0.3F;
                const Vec2 off = turn(Vec2{along, across}, q);
                pointPiece(PieceRole::Mug, *mug, Vec3{centre.x + off.x, centre.y + top, centre.z + off.z},
                           yaw + static_cast<float>((h >> (20 + i)) & 3U) * kHalfPi, x, y, z);
            }
        }
    }

    /// A shelf hung on the wall face beside a cell, a bottle or two and a
    /// mug on it.
    void shelfAt(const PieceSpec& shelf, const PieceSpec* bottle, const PieceSpec* mug, std::int32_t x,
                 std::int32_t y, std::int32_t z, int wallSide, float proud, std::uint32_t h) {
        // The wall's face looks back at the cell: the shelf's local +Z (its
        // depth) points away from the wall.
        const int face = opposite(wallSide);
        const FaceRun r = cellFace(x + kSideDx[wallSide], y + kSideDy[wallSide], z, face);
        const float mid = 0.5F * (r.a0 + r.a1);
        const float standoff = proud + 0.01F;
        const Vec3 at{r.baseX + kTangentX[face] * mid + kNormalX[face] * standoff,
                      render::bandSurface(z) + kShelfLift,
                      r.baseZ + kTangentZ[face] * mid + kNormalZ[face] * standoff};
        // Its +Z is its depth: turned so +Z points off the wall.
        pointPiece(PieceRole::Shelf, shelf, at, yawOf(face) + kPi, x, y, z);
        const float depth = 0.5F * std::max(0.1F, shelf.maxZ - shelf.minZ) * shelf.scale;
        int slot = 0;
        const auto onShelf = [&](PieceRole role, const PieceSpec& spec, float along) {
            const Vec3 p{at.x + kTangentX[face] * along + kNormalX[face] * depth, at.y,
                         at.z + kTangentZ[face] * along + kNormalZ[face] * depth};
            // P15+ DRESS: no two bottles off one mould -- the Gull's back
            // wall was four orange bottles in a row. Each takes its own
            // glass and its own height off the cell's hash.
            static constexpr Rgba8 kGlass[4] = {
                {255, 255, 255, 255}, {150, 196, 140, 255}, {196, 160, 128, 255}, {132, 144, 178, 255}};
            static constexpr float kTall[4] = {1.0F, 0.82F, 1.14F, 0.9F};
            const std::uint32_t pickGlass = (h >> (20U + 3U * static_cast<std::uint32_t>(slot))) & 3U;
            const std::uint32_t pickTall = (h >> (21U + 3U * static_cast<std::uint32_t>(slot))) & 3U;
            const bool glass = role == PieceRole::Bottle;
            pointPiece(role, spec, p, yawOf(face) + static_cast<float>((h >> (16 + slot)) & 3U) * kHalfPi, x,
                       y, z, glass ? kGlass[(pickGlass + static_cast<std::uint32_t>(slot)) & 3U] : Rgba8{},
                       glass ? Vec3{1.0F, kTall[pickTall], 1.0F} : Vec3{1.0F, 1.0F, 1.0F});
            ++slot;
        };
        if (bottle != nullptr) {
            onShelf(PieceRole::Bottle, *bottle, -0.28F);
            if (((h >> 9) & 1U) != 0U) {
                onShelf(PieceRole::Bottle, *bottle, 0.02F);
            }
        }
        if (mug != nullptr) {
            onShelf(PieceRole::Mug, *mug, 0.27F);
        }
    }

    /// A free-standing two-cell masonry block in a roofed room is a hearth:
    /// the fireplace stands against the side with the most room before it.
    void fireplaces() {
        const PieceSpec* fireplace = catalogue_.piece(PieceRole::Fireplace);
        if (fireplace == nullptr) {
            return;
        }
        const std::int32_t zLo = std::max(0, catalogue_.minBand());
        for (std::int32_t z = zLo; z < tiles_.sizeZ(); ++z) {
            for (std::int32_t y = 1; y + 1 < tiles_.sizeY(); ++y) {
                for (std::int32_t x = 1; x + 1 < tiles_.sizeX(); ++x) {
                    // The pair: this cell and the one east or south of it,
                    // both masonry, roofed, each other's only wall
                    // neighbour.
                    for (int axis = 0; axis < 2; ++axis) {
                        const std::int32_t px = x + (axis == 0 ? 1 : 0);
                        const std::int32_t py = y + (axis == 0 ? 0 : 1);
                        if (!isWall(tiles_, x, y, z) || !isWall(tiles_, px, py, z) ||
                            wallClassAt(x, y, z) != WallClass::Masonry ||
                            wallClassAt(px, py, z) != WallClass::Masonry || !cellRoofed(tiles_, x, y, z) ||
                            !cellRoofed(tiles_, px, py, z) || wallNeighbours(x, y, z) != 1 ||
                            wallNeighbours(px, py, z) != 1) {
                            continue;
                        }
                        // The two sides across the pair's axis; the one with
                        // more floor straight out wins.
                        const int sideA = axis == 0 ? kNorth : kWest;
                        const int sideB = opposite(sideA);
                        const auto room = [&](int side) {
                            int n = 0;
                            for (int d = 1; d <= 5; ++d) {
                                if (!floorCell(x + kSideDx[side] * d, y + kSideDy[side] * d, z)) {
                                    break;
                                }
                                ++n;
                            }
                            return n;
                        };
                        const int side = room(sideA) >= room(sideB) ? sideA : sideB;
                        if (room(side) < 2) {
                            continue;
                        }
                        // Centred on the pair, against the chosen face, its
                        // opening to the room: the piece's own footprint
                        // centre (its extent) is put on the point, turned
                        // with the piece.
                        // Its depth is halved: the hood stands as a relief
                        // against the block, not a metre into the room where
                        // the bodies warm themselves.
                        const float cx = 0.5F * static_cast<float>(x + px) + 0.5F;
                        const float cz = 0.5F * static_cast<float>(y + py) + 0.5F;
                        const float depthScale = fireplace->scale * kFireplaceDepth;
                        const float half = 0.5F * (fireplace->maxZ - fireplace->minZ) * depthScale;
                        const float push = 0.5F + half + 0.01F;
                        const int turns = (side + static_cast<int>(std::lround(fireplace->yawOffset / kHalfPi))) & 3;
                        const Vec2 off = turn(Vec2{0.5F * (fireplace->minX + fireplace->maxX) * fireplace->scale,
                                                   0.5F * (fireplace->minZ + fireplace->maxZ) * depthScale},
                                              turns);
                        const Vec3 at{cx + kNormalX[side] * push - off.x, render::bandSurface(z),
                                      cz + kNormalZ[side] * push - off.z};
                        pointPiece(PieceRole::Fireplace, *fireplace, at, yawOf(side), x + kSideDx[side],
                                   y + kSideDy[side], z, Rgba8{}, Vec3{1.0F, 1.0F, kFireplaceDepth}, false, 3.0F);
                        flameAt(Vec3{cx + kNormalX[side] * (0.5F + half * 0.6F), at.y + 0.35F,
                                     cz + kNormalZ[side] * (0.5F + half * 0.6F)},
                                kFireFlameWidth, kFireFlameHeight, catalogue_.knobs().fireFlame,
                                x + kSideDx[side], y + kSideDy[side], z);
                    }
                }
            }
        }
    }

    // --- roofs ------------------------------------------------------------

    /// A building top with the sky over it: a floor of a roofing material,
    /// or any floor with a room (a walkable cell) under it, or one over a
    /// dressed wall with such a floor beside or cornerwise to it (the ring
    /// over a building's walls, its corners too) -- whatever the tile's
    /// material. Never a street over the ground, never a deck over water.
    [[nodiscard]] bool roofCell(std::int32_t x, std::int32_t y, std::int32_t z) const noexcept {
        if (!floorCell(x, y, z) || tiles_.form(x, y, z + 1) != content::TileForm::Open) {
            return false;
        }
        const MaterialRule* r = rule(x, y, z);
        if (r != nullptr && r->roof) {
            return true;
        }
        if (isWalkableForm(tiles_, x, y, z - 1)) {
            return true;
        }
        if (!isWall(tiles_, x, y, z - 1) || wallClassAt(x, y, z - 1) == WallClass::None) {
            return false;
        }
        for (std::int32_t dy = -1; dy <= 1; ++dy) {
            for (std::int32_t dx = -1; dx <= 1; ++dx) {
                if (dx == 0 && dy == 0) {
                    continue;
                }
                const std::int32_t nx = x + dx;
                const std::int32_t ny = y + dy;
                if (floorCell(nx, ny, z) && tiles_.form(nx, ny, z + 1) == content::TileForm::Open &&
                    isWalkableForm(tiles_, nx, ny, z - 1)) {
                    return true;
                }
            }
        }
        return false;
    }

    /// A hatch: a stair or a ramp that arrives on a roof plane -- the cell
    /// under a roof cell, or one beside it on its own level. A roof within
    /// two cells of one is a DECK somebody climbs to, and keeps its flags;
    /// every other top is lead.
    [[nodiscard]] bool hatchAt(std::int32_t x, std::int32_t y, std::int32_t z) const noexcept {
        const auto climb = [this](std::int32_t cx, std::int32_t cy, std::int32_t cz) {
            const content::TileForm form = tiles_.form(cx, cy, cz);
            return form == content::TileForm::Stair || form == content::TileForm::Ramp;
        };
        if (climb(x, y, z - 1)) {
            return true;
        }
        for (int s = 0; s < 4; ++s) {
            if (climb(x + kSideDx[s], y + kSideDy[s], z)) {
                return true;
            }
        }
        return false;
    }

    [[nodiscard]] bool deckCell(std::int32_t x, std::int32_t y, std::int32_t z) const noexcept {
        if (!roofCell(x, y, z)) {
            return false;
        }
        for (std::int32_t dy = -kDeckReach; dy <= kDeckReach; ++dy) {
            for (std::int32_t dx = -kDeckReach; dx <= kDeckReach; ++dx) {
                if (hatchAt(x + dx, y + dy, z)) {
                    return true;
                }
            }
        }
        return false;
    }

    /// The batten seams of a lead roof: along every north-south module
    /// line with a roof cell on both sides of it, the kit beam laid thin
    /// from the line's first cell to its last, in the roof's own dark. The
    /// upstand takes the edges. A deck keeps its flags and gets none.
    void roofBattens() {
        const PieceSpec* batten = catalogue_.piece(PieceRole::RoofBatten);
        if (batten == nullptr) {
            return;
        }
        const RuleKnobs& knobs = catalogue_.knobs();
        const std::int32_t zLo = std::max(1, catalogue_.minBand());
        const float lift = 0.5F * std::max(0.01F, batten->maxX - batten->minX) * batten->scale;
        for (std::int32_t z = zLo; z < tiles_.sizeZ(); ++z) {
            for (std::int32_t x = 1; x < tiles_.sizeX(); ++x) {
                std::int32_t y = 0;
                while (y < tiles_.sizeY()) {
                    const auto seam = [&](std::int32_t yy) {
                        return roofCell(x - 1, yy, z) && roofCell(x, yy, z) && !deckCell(x - 1, yy, z) &&
                               !deckCell(x, yy, z);
                    };
                    if (!seam(y)) {
                        ++y;
                        continue;
                    }
                    std::int32_t y1 = y;
                    while (y1 + 1 < tiles_.sizeY() && seam(y1 + 1)) {
                        ++y1;
                    }
                    // The line x, read south along the east face's tangent
                    // (a-order is +y there), lit by the cells east of it.
                    FaceRun r;
                    r.z = z;
                    r.side = kEast;
                    setBase(r, static_cast<float>(x));
                    const std::int32_t cells = y1 - y + 1;
                    beamAlong(r, static_cast<float>(y), static_cast<float>(y1 + 1),
                              render::bandSurface(z) + lift, 0.0F, knobs.roofTint,
                              runLight(x, y, 0, 1, cells, 0.0F, static_cast<float>(cells)), z,
                              PieceRole::RoofBatten);
                    y = y1 + 1;
                }
            }
        }
    }

    /// Whether a roof edge cell's upstand is brick: the wall under it is
    /// masonry, or -- over a doorway, where a floor is under it -- the wall
    /// under either neighbour along the edge is.
    [[nodiscard]] bool upstandMasonry(std::int32_t x, std::int32_t y, std::int32_t z, std::int32_t dx,
                                      std::int32_t dy) const noexcept {
        if (isWall(tiles_, x, y, z - 1)) {
            return wallClassAt(x, y, z - 1) == WallClass::Masonry;
        }
        for (int dir = -1; dir <= 1; dir += 2) {
            const std::int32_t nx = x + dx * dir;
            const std::int32_t ny = y + dy * dir;
            if (isWall(tiles_, nx, ny, z - 1) && wallClassAt(nx, ny, z - 1) == WallClass::Masonry) {
                return true;
            }
        }
        return false;
    }

    /// The roof rules: loose tiles by hash, an upstand along every edge,
    /// chimneys over masonry, the odd crate at the edge. The planes stay
    /// FLAT: every one of them is standable and the Skyrunners run them.
    void roofs() {
        const RuleKnobs& knobs = catalogue_.knobs();
        const PieceSpec* tile = catalogue_.piece(PieceRole::RoofTile);
        const PieceSpec* parapet = catalogue_.piece(PieceRole::Parapet);
        const PieceSpec* timber = catalogue_.piece(PieceRole::WallTimber);
        const PieceSpec* chimney = catalogue_.piece(PieceRole::Chimney);
        const std::uint8_t tileVariants = catalogue_.variantCount(PieceRole::RoofTile);
        const std::uint8_t chimneyVariants = catalogue_.variantCount(PieceRole::Chimney);
        const std::int32_t zLo = std::max(1, catalogue_.minBand());
        for (std::int32_t z = zLo; z < tiles_.sizeZ(); ++z) {
            // The upstands, merged into runs per side.
            for (int side = 0; side < 4; ++side) {
                const bool rows = side == kNorth || side == kSouth;
                const std::int32_t lines = rows ? tiles_.sizeY() : tiles_.sizeX();
                const std::int32_t along = rows ? tiles_.sizeX() : tiles_.sizeY();
                std::int32_t dx = 0, dy = 0;
                runStep(side, dx, dy);
                for (std::int32_t line = 0; line < lines; ++line) {
                    bool open = false;
                    bool masonryRun = false;
                    FaceRun current;
                    const auto flush = [&]() {
                        if (!open) {
                            return;
                        }
                        open = false;
                        const PieceSpec* spec = masonryRun ? parapet : timber;
                        if (spec == nullptr) {
                            return;
                        }
                        const std::int32_t cells =
                            std::max(1, static_cast<std::int32_t>(std::lround(current.a1 - current.a0)));
                        // The wall below's own colours.
                        const MaterialRule* below = rule(current.firstX, current.firstY, z - 1);
                        FaceOpts o;
                        o.frontOut = true;
                        // Inside the cell, its outer face on the edge.
                        o.standoff = -(spec->standoffSet ? spec->standoff : spec->thickness * 0.5F);
                        o.height = kParapetHeight;
                        o.yBase = render::bandSurface(z);
                        o.tint = below != nullptr ? below->tint : Rgba8{};
                        o.light = runLight(current.firstX, current.firstY, dx, dy, cells, 0.0F,
                                           static_cast<float>(cells));
                        facePiece(current, PieceRole::Parapet, *spec, current.a0, current.a1, o);
                    };
                    for (std::int32_t i = 0; i < along; ++i) {
                        const std::int32_t k = (dx + dy) > 0 ? i : along - 1 - i;
                        const std::int32_t x = rows ? k : line;
                        const std::int32_t y = rows ? line : k;
                        const bool edge = roofCell(x, y, z) &&
                                          isAir(tiles_, x + kSideDx[side], y + kSideDy[side], z);
                        const bool masonry = edge && upstandMasonry(x, y, z, dx, dy);
                        if (!edge || (open && masonry != masonryRun)) {
                            flush();
                        }
                        if (!edge) {
                            continue;
                        }
                        float a0 = 0.0F, a1 = 0.0F;
                        cellInterval(side, x, y, a0, a1);
                        if (!open) {
                            current = cellFace(x, y, z, side);
                            masonryRun = masonry;
                            open = true;
                        }
                        current.a1 = a1;
                        current.lastX = x;
                        current.lastY = y;
                    }
                    flush();
                }
            }
            // Per cell: chimneys (any top with sky over it and a masonry
            // wall under it, at its edge -- a roof, a brick terrace), then
            // on the roofing planes tiles and clutter.
            for (std::int32_t y = 1; y + 1 < tiles_.sizeY(); ++y) {
                for (std::int32_t x = 1; x + 1 < tiles_.sizeX(); ++x) {
                    const bool top = dressedFloor(x, y, z) && tiles_.form(x, y, z + 1) == content::TileForm::Open;
                    if (!top) {
                        continue;
                    }
                    const bool roof = roofCell(x, y, z);
                    int edgeSide = -1;
                    for (int s = 0; s < 4; ++s) {
                        if (isAir(tiles_, x + kSideDx[s], y + kSideDy[s], z)) {
                            edgeSide = s;
                        }
                    }
                    bool placed = false;
                    if (edgeSide >= 0 && chimney != nullptr && knobs.chimneyEvery > 0 &&
                        isWall(tiles_, x, y, z - 1) && wallClassAt(x, y, z - 1) == WallClass::Masonry) {
                        const std::uint32_t h = cellHash(x, y, z, kSaltChimney);
                        if (h % static_cast<std::uint32_t>(knobs.chimneyEvery) == 0U) {
                            // Along the wall under it: east-west when the
                            // wall runs that way, else north-south.
                            const bool eastWest =
                                isWall(tiles_, x - 1, y, z - 1) || isWall(tiles_, x + 1, y, z - 1);
                            const PieceSpec* pick =
                                chimneyVariants > 1
                                    ? catalogue_.piece(PieceRole::Chimney,
                                                       static_cast<std::uint8_t>((h >> 8) % chimneyVariants))
                                    : chimney;
                            pointPiece(PieceRole::Chimney, *pick,
                                       Vec3{static_cast<float>(x) + 0.5F, render::bandSurface(z),
                                            static_cast<float>(y) + 0.5F},
                                       eastWest ? 0.0F : kHalfPi, x, y, z, Rgba8{}, Vec3{1.0F, 1.0F, 1.0F},
                                       false, 3.0F);
                            placed = true;
                        }
                    }
                    if (!roof) {
                        continue;
                    }
                    if (!placed && edgeSide >= 0 && knobs.roofPropEvery > 0) {
                        const std::uint32_t h = cellHash(x, y, z, kSaltRoofProp);
                        if (h % static_cast<std::uint32_t>(knobs.roofPropEvery) == 0U) {
                            PieceRole role = PieceRole::PropSack;
                            const PieceSpec* spec = pickProp((h >> 4) % 100U, role);
                            if (spec != nullptr) {
                                propAt(role, *spec, x, y, z, edgeSide, h, 0.5F - spec->thickness - 0.1F);
                                placed = true;
                            }
                        }
                    }
                    if (!placed && tile != nullptr && knobs.roofTileEvery > 0) {
                        const std::uint32_t h = cellHash(x, y, z, kSaltRoofTile);
                        if (h % static_cast<std::uint32_t>(knobs.roofTileEvery) == 0U) {
                            const PieceSpec* pick =
                                tileVariants > 1
                                    ? catalogue_.piece(PieceRole::RoofTile,
                                                       static_cast<std::uint8_t>((h >> 8) % tileVariants))
                                    : tile;
                            pointPiece(PieceRole::RoofTile, *pick,
                                       Vec3{static_cast<float>(x) + 0.5F, render::bandSurface(z),
                                            static_cast<float>(y) + 0.5F},
                                       static_cast<float>((h >> 12) & 3U) * kHalfPi +
                                           (static_cast<float>((h >> 16) & 15U) - 7.5F) * 0.05F,
                                       x, y, z);
                        }
                    }
                }
            }
        }
    }

    // --- the harbour ------------------------------------------------------

    /// Rowboats moored along the quay edges, a crane at a pier head. The
    /// water they float on is one band under the deck, never below the
    /// catalogue's floor band.
    void harbour() {
        const RuleKnobs& knobs = catalogue_.knobs();
        const PieceSpec* boat = catalogue_.piece(PieceRole::Rowboat);
        const PieceSpec* crane = catalogue_.piece(PieceRole::Crane);
        const std::int32_t zLo = std::max(1, catalogue_.minBand() + 1);
        resetCover();
        for (std::int32_t z = zLo; z < tiles_.sizeZ(); ++z) {
            for (std::int32_t y = 1; y + 1 < tiles_.sizeY(); ++y) {
                for (std::int32_t x = 1; x + 1 < tiles_.sizeX(); ++x) {
                    if (!dressedFloor(x, y, z)) {
                        continue;
                    }
                    for (int side = 0; side < 4; ++side) {
                        const std::int32_t dx = kSideDx[side];
                        const std::int32_t dy = kSideDy[side];
                        // The water's edge: the first column out from the
                        // cell, across at most one quay wall, that is open
                        // above and water below.
                        std::int32_t edge = 0;
                        for (std::int32_t d = 1; d <= 2 && edge == 0; ++d) {
                            const std::int32_t nx = x + dx * d;
                            const std::int32_t ny = y + dy * d;
                            if (!isAir(tiles_, nx, ny, z)) {
                                break;
                            }
                            if (isWater(tiles_, nx, ny, z - 1)) {
                                edge = d;
                            } else if (!isWall(tiles_, nx, ny, z - 1)) {
                                break;
                            }
                        }
                        if (edge == 0) {
                            continue;
                        }
                        if (boat != nullptr && knobs.boatEvery > 0) {
                            const std::uint32_t h = cellHash(x, y, z, kSaltBoat + static_cast<std::uint32_t>(side));
                            if (h % static_cast<std::uint32_t>(knobs.boatEvery) == 0U) {
                                boatAt(*boat, x, y, z, side, edge, h);
                            }
                        }
                        if (crane != nullptr && pierHead(x, y, z, side) && edge == 1) {
                            const std::uint32_t h = cellHash(x, y, z, kSaltCrane);
                            if ((h & 1U) == 0U) {
                                // One cell back from the head, so its
                                // wheels stand on the deck and its jib
                                // reaches out over the water.
                                pointPiece(PieceRole::Crane, *crane,
                                           Vec3{static_cast<float>(x) + 0.5F - kNormalX[side],
                                                render::bandSurface(z),
                                                static_cast<float>(y) + 0.5F - kNormalZ[side]},
                                           yawOf(side), x, y, z, Rgba8{}, Vec3{1.0F, 1.0F, 1.0F}, false,
                                           8.0F);
                            }
                        }
                    }
                }
            }
        }
    }

    /// A pier head: a timber deck cell over water at the END of a strip --
    /// open water three deep off `side` (a hole in a deck is one), deck two
    /// deep behind it, and the edge it sits on short (the strip's width,
    /// two to kPierHeadWidth cells, never its length) with this cell in the
    /// middle of it.
    static constexpr std::int32_t kPierHeadWidth = 4;

    [[nodiscard]] bool pierHead(std::int32_t x, std::int32_t y, std::int32_t z, int side) const noexcept {
        const MaterialRule* r = rule(x, y, z);
        if (r == nullptr || r->lipRole != PieceRole::LipPlank || !isWater(tiles_, x, y, z - 1)) {
            return false;
        }
        const std::int32_t dx = kSideDx[side];
        const std::int32_t dy = kSideDy[side];
        if (!floorCell(x - dx, y - dy, z) || !floorCell(x - 2 * dx, y - 2 * dy, z)) {
            return false;
        }
        for (std::int32_t d = 1; d <= 3; ++d) {
            if (!isAir(tiles_, x + dx * d, y + dy * d, z) || !isWater(tiles_, x + dx * d, y + dy * d, z - 1)) {
                return false;
            }
        }
        // The edge run through this cell, across the strip: deck cells
        // with open water ahead of them.
        const std::int32_t tx = dy != 0 ? 1 : 0;
        const std::int32_t ty = dx != 0 ? 1 : 0;
        const auto headCell = [&](std::int32_t cx, std::int32_t cy) {
            return floorCell(cx, cy, z) && isAir(tiles_, cx + dx, cy + dy, z) &&
                   isWater(tiles_, cx + dx, cy + dy, z - 1);
        };
        std::int32_t before = 0;
        while (before <= kPierHeadWidth && headCell(x - tx * (before + 1), y - ty * (before + 1))) {
            ++before;
        }
        std::int32_t after = 0;
        while (after <= kPierHeadWidth && headCell(x + tx * (after + 1), y + ty * (after + 1))) {
            ++after;
        }
        const std::int32_t width = before + after + 1;
        return width >= 2 && width <= kPierHeadWidth && before == width / 2;
    }

    /// A boat moored off a cell's side: its centre kBoatOffshore beyond the
    /// water's edge, its length along the quay, floating on the surface,
    /// over clear water only (kBoatAcross x kBoatAlong cells, none taken).
    void boatAt(const PieceSpec& boat, std::int32_t x, std::int32_t y, std::int32_t z, int side,
                std::int32_t edge, std::uint32_t h) {
        const std::int32_t dx = kSideDx[side];
        const std::int32_t dy = kSideDy[side];
        const std::int32_t tx = dy != 0 ? 1 : 0;
        const std::int32_t ty = dx != 0 ? 1 : 0;
        int depth = 0;
        for (std::int32_t a = -1; a < kBoatAlong - 1; ++a) {
            for (std::int32_t d = edge; d < edge + kBoatAcross; ++d) {
                const std::int32_t wx = x + dx * d + tx * a;
                const std::int32_t wy = y + dy * d + ty * a;
                if (!isAir(tiles_, wx, wy, z) || !isWater(tiles_, wx, wy, z - 1) || covered(wx, wy, z - 1)) {
                    return;
                }
                depth = std::max(depth, tiles_.fluidDepth(wx, wy, z - 1));
            }
        }
        for (std::int32_t a = -1; a < kBoatAlong - 1; ++a) {
            for (std::int32_t d = edge; d < edge + kBoatAcross; ++d) {
                markCovered(x + dx * d + tx * a, y + dy * d + ty * a, z - 1, 1, 1);
            }
        }
        const float out = 0.5F + static_cast<float>(edge - 1) + kBoatOffshore;
        const float along = 0.5F + (static_cast<float>((h >> 8) & 15U) - 7.5F) * 0.03F;
        const float surface = render::bandSurface(z - 1) + render::waterSurface(depth);
        const Vec3 at{static_cast<float>(x) + 0.5F + kNormalX[side] * out + static_cast<float>(tx) * along,
                      surface,
                      static_cast<float>(y) + 0.5F + kNormalZ[side] * out + static_cast<float>(ty) * along};
        // The boat's length is its local Z: three quarter turns from the
        // side's yaw lay it along the quay, a hash's breath off true.
        const float yaw = yawOf(side) + 3.0F * kHalfPi + (static_cast<float>((h >> 12) & 15U) - 7.5F) * 0.012F;
        pointPiece(PieceRole::Rowboat, boat, at, yaw, x + dx * edge, y + dy * edge, z - 1, Rgba8{},
                   Vec3{1.0F, 1.0F, 1.0F}, false, 4.0F);
    }

    // --- lamps ------------------------------------------------------------

    void lampPieces() {
        const RuleKnobs& knobs = catalogue_.knobs();
        const PieceSpec* brazier = catalogue_.piece(PieceRole::Brazier);
        const PieceSpec* ember = catalogue_.piece(PieceRole::Ember);
        const PieceSpec* lantern = catalogue_.piece(PieceRole::LampWall);
        const PieceSpec* bracket = catalogue_.piece(PieceRole::LampBracket);
        const PieceSpec* chain = catalogue_.piece(PieceRole::LampChain);
        const PieceSpec* post = catalogue_.piece(PieceRole::LampPost);
        for (const render::Lamp& lamp : lamps_) {
            if (!tiles_.inBounds(lamp.x, lamp.y, lamp.z)) {
                continue;
            }
            const Vec3 centre{static_cast<float>(lamp.x) + 0.5F, render::bandSurface(lamp.z),
                              static_cast<float>(lamp.y) + 0.5F};
            if (lamp.warmth == render::LampWarmth::Fire) {
                // A brazier: the stand, the ember tray in its cage, the
                // halo over it. The tray and the FLAME'S HEIGHT ride the
                // stand's own scale, so a small brazier keeps its fire in
                // its cage -- the halo does not, because a glow is a thing
                // in the street and not a thing in the cage, and a cage
                // scaled to 0.6 was handing the Tarwalk a 0.54 m patch
                // beside a lantern's 1.1 m disc.
                const float bs = brazier != nullptr ? brazier->scale : 1.0F;
                if (brazier != nullptr) {
                    pointPiece(PieceRole::Brazier, *brazier, centre, 0.0F, lamp.x, lamp.y, lamp.z);
                }
                if (ember != nullptr) {
                    // The tray fitted to the cage, whatever its own shape.
                    const Vec3 fit{kEmberSize * bs / std::max(0.05F, ember->maxX - ember->minX), bs,
                                   kEmberSize * bs / std::max(0.05F, ember->maxZ - ember->minZ)};
                    pointPiece(PieceRole::Ember, *ember, Vec3{centre.x, centre.y + kEmberLift * bs, centre.z},
                               static_cast<float>((lamp.x + lamp.y) & 1) * kHalfPi, lamp.x, lamp.y, lamp.z,
                               Rgba8{}, fit, true);
                }
                flameAt(Vec3{centre.x, centre.y + kFireFlameLift * bs, centre.z}, kFireFlameWidth,
                        kFireFlameHeight, knobs.fireFlame, lamp.x, lamp.y, lamp.z);
                continue;
            }
            // The wall it hangs on: the wall beside the lamp's tile, or --
            // a door lamp, the tile in front of a door -- the jamb beside
            // the gap, with the lamp hung toward the doorway.
            int wallSide = -1;
            float shift = 0.0F;
            std::int32_t jambX = lamp.x;
            std::int32_t jambY = lamp.y;
            for (int s = 0; s < 4 && wallSide < 0; ++s) {
                if (lampWall(lamp.x + kSideDx[s], lamp.y + kSideDy[s], lamp.z)) {
                    wallSide = s;
                }
            }
            for (int s = 0; s < 4 && wallSide < 0; ++s) {
                const std::int32_t ax = lamp.x + kSideDx[s];
                const std::int32_t ay = lamp.y + kSideDy[s];
                if (!isWalkableForm(tiles_, ax, ay, lamp.z)) {
                    continue;
                }
                // Across the gap cell, along the wall line either way.
                const std::int32_t tx = kSideDy[s] != 0 ? 1 : 0;
                const std::int32_t ty = kSideDx[s] != 0 ? 1 : 0;
                for (int dir = -1; dir <= 1 && wallSide < 0; dir += 2) {
                    if (lampWall(ax + tx * dir, ay + ty * dir, lamp.z)) {
                        wallSide = s;
                        jambX = lamp.x + tx * dir;
                        jambY = lamp.y + ty * dir;
                        // Toward the gap: a fifth of a tile in from the
                        // jamb's edge nearest the door.
                        shift = -0.2F * static_cast<float>(dir);
                    }
                }
            }
            if (wallSide >= 0 && lantern != nullptr) {
                // Hung on that wall's face, which looks back at the lamp's
                // own row or column, from a bracket arm.
                const int face = opposite(wallSide);
                FaceRun r;
                r.z = lamp.z;
                r.side = face;
                const bool rows = face == kNorth || face == kSouth;
                const float lineCoord = rows ? static_cast<float>(face == kNorth ? lamp.y + 1 : lamp.y)
                                             : static_cast<float>(face == kWest ? lamp.x + 1 : lamp.x);
                setBase(r, lineCoord);
                float a0 = 0.0F, a1 = 0.0F;
                cellInterval(face, jambX, jambY, a0, a1);
                // In tangent terms the shift is along +x or +y of the world:
                // north and east faces read with the axis, south and west
                // against it.
                const float along = (a0 + a1) * 0.5F +
                                    ((face == kNorth || face == kEast) ? shift : -shift);
                const float standoff = lantern->standoffSet ? lantern->standoff : 0.0F;
                if (bracket != nullptr) {
                    // The arm from the wall face, its origin on the face,
                    // its length (local +Z) pointing out.
                    const float armStandoff = bracket->standoffSet ? bracket->standoff : 0.0F;
                    const Vec3 at{r.baseX + kTangentX[face] * along + kNormalX[face] * armStandoff,
                                  render::bandSurface(lamp.z), r.baseZ + kTangentZ[face] * along +
                                                                  kNormalZ[face] * armStandoff};
                    // Its length (local Z) is the standoff exactly, whatever
                    // its own scale.
                    const float armLength = std::max(0.05F, bracket->maxZ - bracket->minZ) *
                                            std::max(0.01F, bracket->scale);
                    pointPiece(PieceRole::LampBracket, *bracket, at, yawOf(face) + kPi, lamp.x, lamp.y, lamp.z,
                               Rgba8{}, Vec3{1.0F, 1.0F, standoff / armLength}, false, 1.5F);
                }
                const Vec3 hang{r.baseX + kTangentX[face] * along + kNormalX[face] * standoff,
                                render::bandSurface(lamp.z),
                                r.baseZ + kTangentZ[face] * along + kNormalZ[face] * standoff};
                pointPiece(PieceRole::LampWall, *lantern, hang, yawOf(face), lamp.x, lamp.y, lamp.z, Rgba8{},
                           Vec3{1.0F, 1.0F, 1.0F}, true);
                flameAt(Vec3{hang.x, hang.y + lantern->lift - kLanternFlameDrop * lantern->scale, hang.z},
                        kLanternFlameWidth, kLanternFlameHeight, knobs.lanternFlame, lamp.x, lamp.y, lamp.z);
            } else if (lantern != nullptr && (cellRoofed(tiles_, lamp.x, lamp.y, lamp.z) ||
                                              overhangSide(lamp.x, lamp.y, lamp.z) >= 0)) {
                // Under a roof, or beside one (a gate's lintel): a lantern
                // on a chain from the ceiling -- or from the overhang's
                // edge, a hair inside it -- its top ring where the chain
                // ends.
                const float ceiling = render::bandSurface(lamp.z) + render::kBandHeight - kChainDrop;
                Vec3 from = centre;
                if (!cellRoofed(tiles_, lamp.x, lamp.y, lamp.z)) {
                    const int over = overhangSide(lamp.x, lamp.y, lamp.z);
                    from = Vec3{centre.x + kNormalX[over] * (0.5F + kOverhangIn), centre.y,
                                centre.z + kNormalZ[over] * (0.5F + kOverhangIn)};
                }
                float ring = ceiling - 0.3F;
                // PHASE 15 (F3): down the Outfall the lanterns hang high and
                // small on a short chain, so a man under one walks clear of
                // it (the glass's foot at about 2.1 m) -- the critic's
                // lantern in the Holdout's head and on Merle's.
                const float hangScale = dungeon_ ? kOutfallLanternScale : 1.0F;
                if (chain != nullptr) {
                    const float full = std::max(0.1F, chain->height) * chain->scale;
                    const float drop = dungeon_ ? std::min(full, kOutfallChainDrop) : full;
                    ring = ceiling - drop;
                    pointPiece(PieceRole::LampChain, *chain, Vec3{from.x, ceiling, from.z}, 0.0F, lamp.x,
                               lamp.y, lamp.z, Rgba8{}, Vec3{1.0F, drop / full, 1.0F}, false, 1.5F);
                }
                const Vec3 hang{from.x, ring - lantern->lift, from.z};
                pointPiece(PieceRole::LampWall, *lantern, hang, static_cast<float>((lamp.x + lamp.y) & 3) * kHalfPi,
                           lamp.x, lamp.y, lamp.z, Rgba8{}, Vec3{hangScale, hangScale, hangScale}, true);
                flameAt(Vec3{hang.x, ring - kLanternFlameDrop * lantern->scale * hangScale, hang.z},
                        kLanternFlameWidth * hangScale, kLanternFlameHeight * hangScale, knobs.lanternFlame, lamp.x,
                        lamp.y, lamp.z);
            } else if (post != nullptr) {
                pointPiece(PieceRole::LampPost, *post, centre, static_cast<float>((lamp.x + lamp.y) & 3) * kHalfPi,
                           lamp.x, lamp.y, lamp.z, Rgba8{}, Vec3{1.0F, 1.0F, 1.0F}, true, 4.5F);
            }
        }
    }

    const sim::TileQuery& tiles_;
    const StaticCatalogue& catalogue_;
    const std::vector<render::Lamp>& lamps_;
    /// PHASE 15 (F3): the Outfall (dungeon_look.hpp).
    bool dungeon_ = isOutfallDungeonWorld(tiles_);
    /// PHASE 15 R3-STAGE: the docks (256 x 192 x 32, dungeon_look.hpp).
    bool docks_ = tiles_.sizeX() == 256 && tiles_.sizeY() == 192 && tiles_.sizeZ() == 32;
    static constexpr std::int32_t kTarwalkCBand = 19;
    static constexpr std::int32_t kTarwalkCX0 = 196;
    static constexpr std::int32_t kTarwalkCX1 = 223;
    static constexpr std::int32_t kTarwalkCY0 = 58;
    static constexpr std::int32_t kTarwalkCY1 = 65;
    std::vector<std::uint8_t> covered_;
    std::vector<DoorGap> doors_;
    std::map<std::uint64_t, std::size_t> gapOf_;
    /// How far into a jamb post the wall's own piece on (side of jamb cell)
    /// retreats (walls()), so the header over the door can abut its end.
    std::map<std::uint64_t, float> jambEndRetract_;

    [[nodiscard]] float retractAt(std::int32_t x, std::int32_t y, int side, std::int32_t z) const {
        const auto found = jambEndRetract_.find(cellKey(z, side, x, y));
        return found == jambEndRetract_.end() ? kCutOverlap : found->second;
    }
    /// Every room cell a window has asked about, by cellKey(z, 0, x, y),
    /// to its room's anchor cell.
    std::map<std::uint64_t, std::pair<std::int32_t, std::int32_t>> roomAnchorOf_;
    StaticPlacements out_;
};

}  // namespace

// ---------------------------------------------------------------------------
// roles
// ---------------------------------------------------------------------------

std::string_view pieceRoleName(PieceRole role) noexcept {
    const auto index = static_cast<std::size_t>(role);
    return index < kPieceRoleCount ? kRoleNames[index] : kRoleNames[0];
}

PieceRole pieceRoleFromName(std::string_view name) noexcept {
    for (std::size_t i = 1; i < kPieceRoleCount; ++i) {
        if (kRoleNames[i] == name) {
            return static_cast<PieceRole>(i);
        }
    }
    return PieceRole::None;
}

bool cellRoofed(const sim::TileQuery& tiles, std::int32_t x, std::int32_t y,
                std::int32_t z) noexcept {
    const content::TileForm above = tiles.form(x, y, z + 1);
    return above != content::TileForm::Open && above != content::TileForm::Void;
}

std::filesystem::path staticCataloguePath(const std::filesystem::path& contentDir) {
    return contentDir / "raws" / "world3d" / "docks-pieces.json";
}

// ---------------------------------------------------------------------------
// the catalogue
// ---------------------------------------------------------------------------

StaticCatalogue StaticCatalogue::fromJson(std::string_view json, std::string_view extraItemsJson,
                                          std::string_view gearItemsJson, std::string_view dressingJson) {
    StaticCatalogue out;
    const nlohmann::json parsed = nlohmann::json::parse(json, nullptr, false);
    if (parsed.is_discarded() || !parsed.is_object()) {
        out.error_ = "the piece catalogue is not a JSON object";
        return out;
    }
    out.minBand_ = intOf(parsed, "minBand", 0);
    // The knobs: under "rules", with the older top-level spellings still
    // read for a catalogue that has them.
    RuleKnobs& k = out.knobs_;
    k.windowEvery = intOf(parsed, "windowEvery", 0);
    k.chimneyEvery = intOf(parsed, "chimneyEvery", 0);
    if (parsed.contains("props") && parsed["props"].is_object()) {
        const nlohmann::json& props = parsed["props"];
        k.propEvery = intOf(props, "every", 0);
        k.propBarrelPercent = intOf(props, "barrel", k.propBarrelPercent);
        k.propCratePercent = intOf(props, "crate", k.propCratePercent);
    }
    if (parsed.contains("rules") && parsed["rules"].is_object()) {
        const nlohmann::json& rules = parsed["rules"];
        k.windowEvery = intOf(rules, "windowEvery", k.windowEvery);
        k.chimneyEvery = intOf(rules, "chimneyEvery", k.chimneyEvery);
        k.propEvery = intOf(rules, "propEvery", k.propEvery);
        k.propBarrelPercent = intOf(rules, "propBarrelPercent", k.propBarrelPercent);
        k.propCratePercent = intOf(rules, "propCratePercent", k.propCratePercent);
        k.tableEvery = intOf(rules, "tableEvery", 0);
        k.shelfEvery = intOf(rules, "shelfEvery", 0);
        k.roofTileEvery = intOf(rules, "roofTileEvery", 0);
        k.roofPropEvery = intOf(rules, "roofPropEvery", 0);
        k.boatEvery = intOf(rules, "boatEvery", 0);
        k.hullFlareDegrees = floatOf(rules, "hullFlareDegrees", 0.0F);
        k.hullTint = tintFromJson(rules.contains("hullTint") ? rules["hullTint"] : nlohmann::json(), Rgba8{});
        k.lanternFlame =
            tintFromJson(rules.contains("lanternFlame") ? rules["lanternFlame"] : nlohmann::json(), k.lanternFlame);
        k.fireFlame = tintFromJson(rules.contains("fireFlame") ? rules["fireFlame"] : nlohmann::json(), k.fireFlame);
        k.litPane = tintFromJson(rules.contains("litPane") ? rules["litPane"] : nlohmann::json(), k.litPane);
        k.roofTint = tintFromJson(rules.contains("roofTint") ? rules["roofTint"] : nlohmann::json(), k.roofTint);
        k.roofFillTint =
            tintFromJson(rules.contains("roofFillTint") ? rules["roofFillTint"] : nlohmann::json(), k.roofFillTint);
        // The light law: the dusk gate, the households' hours and shares,
        // and the houses it names.
        k.paneDuskBelow = floatOf(rules, "paneDuskBelow", k.paneDuskBelow);
        k.houseCandlePercent = intOf(rules, "houseCandlePercent", k.houseCandlePercent);
        k.houseBedtimeFrom = floatOf(rules, "houseBedtimeFrom", k.houseBedtimeFrom);
        k.houseBedtimeTo = floatOf(rules, "houseBedtimeTo", k.houseBedtimeTo);
        k.houseRisingFrom = floatOf(rules, "houseRisingFrom", k.houseRisingFrom);
        k.houseRisingTo = floatOf(rules, "houseRisingTo", k.houseRisingTo);
        k.houseOwlPercent = intOf(rules, "houseOwlPercent", k.houseOwlPercent);
        k.storeLampPercent = intOf(rules, "storeLampPercent", k.storeLampPercent);
        const auto namesOf = [&rules](const char* key, std::vector<std::string>& names) {
            if (!rules.contains(key) || !rules[key].is_array()) {
                return;
            }
            for (const nlohmann::json& name : rules[key]) {
                if (name.is_string()) {
                    names.push_back(name.get<std::string>());
                }
            }
        };
        namesOf("litAllNight", k.litAllNight);
        namesOf("keptDark", k.keptDark);
    }

    // Pieces in role order, whatever order the file lists them in; a row
    // with several files is one variant per file.
    if (parsed.contains("pieces") && parsed["pieces"].is_object()) {
        const nlohmann::json& pieces = parsed["pieces"];
        for (const auto& [key, value] : pieces.items()) {
            (void)value;
            if (pieceRoleFromName(key) == PieceRole::None) {
                out.warnings_.push_back("unknown piece role: " + key);
            }
        }
        for (std::size_t i = 1; i < kPieceRoleCount; ++i) {
            const std::string key(kRoleNames[i]);
            if (!pieces.contains(key) || !pieces[key].is_object()) {
                continue;
            }
            const nlohmann::json& row = pieces[key];
            const std::string pack = row.value("pack", std::string());
            std::vector<std::string> files;
            if (row.contains("files") && row["files"].is_array()) {
                for (const nlohmann::json& f : row["files"]) {
                    if (f.is_string()) {
                        files.push_back(f.get<std::string>());
                    }
                }
            } else {
                const std::string file = row.value("file", std::string());
                if (!file.empty()) {
                    files.push_back(file);
                }
            }
            if (files.empty()) {
                out.warnings_.push_back("piece without a file: " + key);
                continue;
            }
            for (std::size_t v = 0; v < files.size() && v < 255; ++v) {
                PieceSpec spec;
                spec.role = static_cast<PieceRole>(i);
                spec.variant = static_cast<std::uint8_t>(v);
                spec.file = pack.empty() ? files[v] : pack + "/" + files[v];
                spec.width = floatOf(row, "width", 2.5F);
                spec.height = floatOf(row, "height", 0.0F);
                spec.thickness = floatOf(row, "thickness", 0.225F);
                if (row.contains("standoff") && row["standoff"].is_number()) {
                    spec.standoff = row["standoff"].get<float>();
                    spec.standoffSet = true;
                }
                spec.frontNegZ = row.value("front", std::string("-z")) != "+z";
                if (row.contains("extent") && row["extent"].is_array() && row["extent"].size() >= 4) {
                    const nlohmann::json& e = row["extent"];
                    spec.minX = e[0].is_number() ? e[0].get<float>() : 0.0F;
                    spec.minZ = e[1].is_number() ? e[1].get<float>() : 0.0F;
                    spec.maxX = e[2].is_number() ? e[2].get<float>() : 2.5F;
                    spec.maxZ = e[3].is_number() ? e[3].get<float>() : 2.5F;
                }
                spec.minBlock = intOf(row, "minBlock", 1);
                spec.maxBlock = intOf(row, "maxBlock", 3);
                spec.flipY = row.value("flipY", false);
                spec.upright = row.value("upright", false);
        spec.across = row.value("across", false);
        spec.upright = spec.upright || spec.across;
                spec.selfLit = row.value("selfLit", false);
                spec.twoSided = row.value("twoSided", false);
                spec.lift = floatOf(row, "lift", 0.0F);
                spec.yawOffset = floatOf(row, "yawOffsetDegrees", 0.0F) * (kPi / 180.0F);
                spec.scale = floatOf(row, "scale", 1.0F);
                spec.tint = tintFromJson(row.contains("tint") ? row["tint"] : nlohmann::json(), Rgba8{});
                spec.maxDistance = floatOf(row, "maxDistance", 64.0F);
                // The glass cut: [lo, hi] in local Y and [u0, u1, v0, v1]
                // in the atlas, both or neither.
                if (row.contains("glassBand") && row["glassBand"].is_array() &&
                    row["glassBand"].size() == 2 && row.contains("glassUv") &&
                    row["glassUv"].is_array() && row["glassUv"].size() == 4) {
                    const nlohmann::json& band = row["glassBand"];
                    const nlohmann::json& uv = row["glassUv"];
                    if (band[0].is_number() && band[1].is_number() && uv[0].is_number() &&
                        uv[1].is_number() && uv[2].is_number() && uv[3].is_number()) {
                        spec.glassBandLo = band[0].get<float>();
                        spec.glassBandHi = band[1].get<float>();
                        spec.glassU0 = uv[0].get<float>();
                        spec.glassU1 = uv[1].get<float>();
                        spec.glassV0 = uv[2].get<float>();
                        spec.glassV1 = uv[3].get<float>();
                    }
                }
                // P15+ DRESS: and the trim, the items table's own: what the
                // adapter drops at load (the rowboat's brass oarlocks, which
                // ride a hand over the gunwale in the export).
                if (row.contains("trimBand") && row["trimBand"].is_array() &&
                    row["trimBand"].size() == 2 && row.contains("trimUv") &&
                    row["trimUv"].is_array() && row["trimUv"].size() == 4) {
                    const nlohmann::json& band = row["trimBand"];
                    const nlohmann::json& uv = row["trimUv"];
                    if (band[0].is_number() && band[1].is_number() && uv[0].is_number() &&
                        uv[1].is_number() && uv[2].is_number() && uv[3].is_number()) {
                        spec.trimBandLo = band[0].get<float>();
                        spec.trimBandHi = band[1].get<float>();
                        spec.trimU0 = uv[0].get<float>();
                        spec.trimU1 = uv[1].get<float>();
                        spec.trimV0 = uv[2].get<float>();
                        spec.trimV1 = uv[3].get<float>();
                    }
                }
                spec.core = floatOf(row, "core", 0.0F);
                spec.square = row.value("square", false);
                out.pieces_.push_back(std::move(spec));
            }
        }
    }

    // KIT BUILD. THE ITEM TABLE: one Item row per registry item id the
    // world may draw on a tile -- "<pack>/<file>", a lift off the floor, a
    // pitch to lay a point-up weapon flat, a scale, a yaw. Sorted by id (the
    // parser's own object order), so the variant an id gets is the same on
    // every machine. An id the sim's registry does not know is still a row
    // here (the catalogue does not read the raws); the instancer simply
    // never asks for it.
    // PHASE 8: a second file may add item rows (docks-pieces-items.json: the
    // table is the owner's and is never edited), read AFTER the first table's
    // rows so every existing row keeps its variant number.
    std::size_t variant = 0;
    const auto addItems = [&out, &variant](const nlohmann::json& items) {
        for (const auto& [id, row] : items.items()) {
            if (out.itemPiece(id) != nullptr) {
                out.warnings_.push_back("duplicate item row: " + id);
                continue;
            }
            if (!row.is_object() || variant >= 255) {
                continue;
            }
            const std::string pack = row.value("pack", std::string());
            const std::string file = row.value("file", std::string());
            if (file.empty()) {
                out.warnings_.push_back("item without a file: " + id);
                continue;
            }
            PieceSpec spec;
            spec.role = PieceRole::Item;
            spec.variant = static_cast<std::uint8_t>(variant);
            spec.file = pack.empty() ? file : pack + "/" + file;
            spec.lift = floatOf(row, "lift", 0.0F);
            spec.yawOffset = floatOf(row, "yawOffsetDegrees", 0.0F) * (kPi / 180.0F);
            spec.pitch = floatOf(row, "pitchDegrees", 0.0F) * (kPi / 180.0F);
            spec.scale = floatOf(row, "scale", 1.0F);
            spec.maxDistance = floatOf(row, "maxDistance", 32.0F);
            // P15+ DRESS: a dressing row that is laid as a block (a floor's
            // flags, a ceiling's boards) or fitted to a wall face names its
            // footprint and its module the same way a placed piece does.
            if (row.contains("extent") && row["extent"].is_array() && row["extent"].size() >= 4) {
                const nlohmann::json& e = row["extent"];
                spec.minX = e[0].is_number() ? e[0].get<float>() : 0.0F;
                spec.minZ = e[1].is_number() ? e[1].get<float>() : 0.0F;
                spec.maxX = e[2].is_number() ? e[2].get<float>() : 2.5F;
                spec.maxZ = e[3].is_number() ? e[3].get<float>() : 2.5F;
            }
            spec.minBlock = intOf(row, "minBlock", 1);
            spec.maxBlock = intOf(row, "maxBlock", 3);
            spec.width = floatOf(row, "width", 2.5F);
            spec.height = floatOf(row, "height", 0.0F);
            spec.thickness = floatOf(row, "thickness", 0.225F);
            // The glass cut, the same as a placed piece's: a self-lit item
            // sharing a lamp's file names its glass too.
            if (row.contains("glassBand") && row["glassBand"].is_array() &&
                row["glassBand"].size() == 2 && row.contains("glassUv") &&
                row["glassUv"].is_array() && row["glassUv"].size() == 4) {
                const nlohmann::json& band = row["glassBand"];
                const nlohmann::json& uv = row["glassUv"];
                if (band[0].is_number() && band[1].is_number() && uv[0].is_number() &&
                    uv[1].is_number() && uv[2].is_number() && uv[3].is_number()) {
                    spec.glassBandLo = band[0].get<float>();
                    spec.glassBandHi = band[1].get<float>();
                    spec.glassU0 = uv[0].get<float>();
                    spec.glassU1 = uv[1].get<float>();
                    spec.glassV0 = uv[2].get<float>();
                    spec.glassV1 = uv[3].get<float>();
                }
            }
            // The trim, the glass's own shape: what the adapter drops at
            // load (the hung lantern's cord, on a lantern stood on a table).
            if (row.contains("trimBand") && row["trimBand"].is_array() &&
                row["trimBand"].size() == 2 && row.contains("trimUv") &&
                row["trimUv"].is_array() && row["trimUv"].size() == 4) {
                const nlohmann::json& band = row["trimBand"];
                const nlohmann::json& uv = row["trimUv"];
                if (band[0].is_number() && band[1].is_number() && uv[0].is_number() &&
                    uv[1].is_number() && uv[2].is_number() && uv[3].is_number()) {
                    spec.trimBandLo = band[0].get<float>();
                    spec.trimBandHi = band[1].get<float>();
                    spec.trimU0 = uv[0].get<float>();
                    spec.trimU1 = uv[1].get<float>();
                    spec.trimV0 = uv[2].get<float>();
                    spec.trimV1 = uv[3].get<float>();
                }
            }
            spec.selfLit = row.value("selfLit", false);
            spec.castsShadow = row.value("castsShadow", true);
            spec.tint = tintFromJson(row.contains("tint") ? row["tint"] : nlohmann::json(), Rgba8{});
            out.pieces_.push_back(std::move(spec));
            out.itemIds_.push_back(id);
            ++variant;
        }
    };
    if (parsed.contains("items") && parsed["items"].is_object()) {
        addItems(parsed["items"]);
    }
    if (const nlohmann::json extra = nlohmann::json::parse(extraItemsJson, nullptr, false);
        extra.is_object() && extra.contains("items") && extra["items"].is_object()) {
        addItems(extra["items"]);
    }
    // PHASE 9: the gear rows (docks-pieces-gear.json), after both tables
    // before them, so neither table's variants move.
    // PHASE 9 ROUND 3: THE PITCH'S DRESSING. Its pieces are Item rows too
    // (the same shape, pitch, lift, scale and tint), appended after every
    // gear row so no item's variant moves, under "dress:<name>" so no
    // registry id can ever name one; then the points they stand on, kept
    // for placeStaticPieces. P15+ DRESS: the world's own dressing document
    // (docks-pieces-dressing.json) rides the same way, after the gear's.
    const auto addDressing = [&](const nlohmann::json& doc) {
        if (doc.contains("dressingPieces") && doc["dressingPieces"].is_object()) {
            nlohmann::json named = nlohmann::json::object();
            for (const auto& [name, row] : doc["dressingPieces"].items()) {
                named["dress:" + name] = row;
            }
            addItems(named);
        }
        if (!doc.contains("dressing") || !doc["dressing"].is_array()) {
            return;
        }
        for (const nlohmann::json& row : doc["dressing"]) {
            if (!row.is_object() || !row.contains("piece") || !row["piece"].is_string()) {
                continue;
            }
            DressingPlacement place;
            place.piece = "dress:" + row["piece"].get<std::string>();
            if (out.itemPiece(place.piece) == nullptr) {
                out.warnings_.push_back("dressing names no piece: " + place.piece);
                continue;
            }
            place.x = floatOf(row, "x", 0.0F);
            place.y = floatOf(row, "y", 0.0F);
            place.band = intOf(row, "band", 0);
            place.yaw = floatOf(row, "yawDegrees", 0.0F) * (kPi / 180.0F);
            place.world = row.value("world", std::string());
            place.lift = floatOf(row, "lift", 0.0F);
            if (row.contains("scale") && row["scale"].is_array() && row["scale"].size() == 3) {
                const nlohmann::json& s = row["scale"];
                const auto at = [&s](std::size_t i) { return s[i].is_number() ? s[i].get<float>() : 1.0F; };
                place.scale = Vec3{at(0), at(1), at(2)};
            } else {
                const float s = floatOf(row, "scale", 1.0F);
                place.scale = Vec3{s, s, s};
            }
            place.pitch = floatOf(row, "pitchDegrees", 0.0F) * (kPi / 180.0F);
            place.roll = floatOf(row, "rollDegrees", 0.0F) * (kPi / 180.0F);
            place.tint = tintFromJson(row.contains("tint") ? row["tint"] : nlohmann::json(), Rgba8{});
            out.dressing_.push_back(std::move(place));
        }
    };
    if (const nlohmann::json gear = nlohmann::json::parse(gearItemsJson, nullptr, false);
        gear.is_object() && gear.contains("items") && gear["items"].is_object()) {
        addItems(gear["items"]);
        addDressing(gear);
    }
    if (const nlohmann::json dress = nlohmann::json::parse(dressingJson, nullptr, false); dress.is_object()) {
        addDressing(dress);
    }

    if (parsed.contains("materials") && parsed["materials"].is_object()) {
        const std::span<const std::string_view> known = render::materialIds();
        for (const auto& [id, row] : parsed["materials"].items()) {
            if (!row.is_object()) {
                continue;
            }
            const bool recognised = std::find(known.begin(), known.end(), std::string_view(id)) != known.end();
            if (!recognised) {
                out.warnings_.push_back("unknown material: " + id);
                continue;
            }
            MaterialRule rule;
            rule.material = id;
            const std::string cls = row.value("wall", std::string("none"));
            rule.wallClass = cls == "masonry" ? WallClass::Masonry
                             : cls == "timber" ? WallClass::Timber
                             : cls == "canvas" ? WallClass::Canvas
                                               : WallClass::None;
            rule.plasterOut = row.value("finish", std::string("brick")) == "plaster";
            rule.tint = tintFromJson(row.contains("tint") ? row["tint"] : nlohmann::json(), Rgba8{});
            rule.insideTint =
                tintFromJson(row.contains("insideTint") ? row["insideTint"] : nlohmann::json(), Rgba8{});
            rule.minBand = intOf(row, "minBand", 0);
            rule.floorRole = pieceRoleFromName(row.value("floor", std::string("none")));
            rule.floorTint =
                tintFromJson(row.contains("floorTint") ? row["floorTint"] : nlohmann::json(), Rgba8{});
            rule.fillRole = pieceRoleFromName(row.value("fill", std::string("none")));
            rule.fillTint =
                tintFromJson(row.contains("fillTint") ? row["fillTint"] : nlohmann::json(), Rgba8{});
            if (row.contains("topTint")) {
                rule.topTint = tintFromJson(row["topTint"], Rgba8{});
                rule.topTintSet = true;
            }
            if (row.contains("ceilingTint")) {
                rule.ceilingTint = tintFromJson(row["ceilingTint"], Rgba8{});
                rule.ceilingTintSet = true;
            }
            rule.lipRole = pieceRoleFromName(row.value("lip", std::string("none")));
            rule.lipTint = tintFromJson(row.contains("lipTint") ? row["lipTint"] : nlohmann::json(), Rgba8{});
            rule.roof = row.value("roof", false);
            out.materials_.push_back(std::move(rule));
        }
        // By name, so lookups by id below are stable whatever the file's order.
        std::sort(out.materials_.begin(), out.materials_.end(),
                  [](const MaterialRule& a, const MaterialRule& b) { return a.material < b.material; });
    }
    return out;
}

StaticCatalogue StaticCatalogue::load(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        StaticCatalogue empty;
        return empty;
    }
    std::ostringstream text;
    text << in.rdbuf();
    std::string catalogue = text.str();
    // content/ only ever gets new files, so what's been retuned in the
    // catalogue since it shipped (a piece's size, a material's tints) sits in
    // <name>_more.json beside it, laid over it as a merge patch: an object
    // merges key by key, a null drops a key, anything else replaces. A _more
    // page that won't parse leaves the catalogue as it is.
    if (std::ifstream later(file.parent_path() / (file.stem().string() + "_more.json"), std::ios::binary);
        later) {
        nlohmann::json patch = nlohmann::json::parse(later, nullptr, false);
        nlohmann::json doc = nlohmann::json::parse(catalogue, nullptr, false);
        if (!patch.is_discarded() && patch.is_object() && !doc.is_discarded() && doc.is_object()) {
            patch.erase("id");  // the page's own name and notes, not the catalogue's
            patch.erase("notes");
            doc.merge_patch(patch);
            catalogue = doc.dump();
        }
    }
    // The item rows a later phase added ride in a file of their own beside
    // the catalogue; a missing one is simply not there.
    std::string extra;
    std::ifstream more(file.parent_path() / "docks-pieces-items.json", std::ios::binary);
    if (more) {
        std::ostringstream extraText;
        extraText << more.rdbuf();
        extra = extraText.str();
    }
    std::string gear;
    std::ifstream gearFile(file.parent_path() / "docks-pieces-gear.json", std::ios::binary);
    if (gearFile) {
        std::ostringstream gearText;
        gearText << gearFile.rdbuf();
        gear = gearText.str();
    }
    // P15+ DRESS: the world's set dressing, after the gear's rows.
    std::string dressing;
    std::ifstream dressingFile(file.parent_path() / "docks-pieces-dressing.json", std::ios::binary);
    if (dressingFile) {
        std::ostringstream dressingText;
        dressingText << dressingFile.rdbuf();
        dressing = dressingText.str();
    }
    return fromJson(catalogue, extra, gear, dressing);
}

const PieceSpec* StaticCatalogue::piece(PieceRole role, std::uint8_t variant) const noexcept {
    for (const PieceSpec& spec : pieces_) {
        if (spec.role == role && spec.variant == variant) {
            return &spec;
        }
    }
    return nullptr;
}

int StaticCatalogue::pieceIndex(PieceRole role, std::uint8_t variant) const noexcept {
    for (std::size_t i = 0; i < pieces_.size(); ++i) {
        if (pieces_[i].role == role && pieces_[i].variant == variant) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

std::uint8_t StaticCatalogue::variantCount(PieceRole role) const noexcept {
    std::uint8_t n = 0;
    for (const PieceSpec& spec : pieces_) {
        if (spec.role == role) {
            ++n;
        }
    }
    return n;
}

const PieceSpec* StaticCatalogue::itemPiece(std::string_view itemId) const noexcept {
    for (std::size_t v = 0; v < itemIds_.size(); ++v) {
        if (itemIds_[v] == itemId) {
            return piece(PieceRole::Item, static_cast<std::uint8_t>(v));
        }
    }
    return nullptr;
}

const MaterialRule* StaticCatalogue::materialByName(std::string_view id) const noexcept {
    for (const MaterialRule& rule : materials_) {
        if (rule.material == id) {
            return &rule;
        }
    }
    return nullptr;
}

const MaterialRule* StaticCatalogue::material(std::uint16_t materialId) const noexcept {
    const std::span<const std::string_view> ids = render::materialIds();
    if (materialId >= ids.size()) {
        return nullptr;
    }
    return materialByName(ids[materialId]);
}

std::vector<StaticPieceRef> StaticCatalogue::pieceRefs() const {
    std::vector<StaticPieceRef> refs;
    refs.reserve(pieces_.size());
    for (const PieceSpec& spec : pieces_) {
        StaticPieceRef ref;
        ref.file = spec.file;
        ref.glassBandLo = spec.glassBandLo;
        ref.glassBandHi = spec.glassBandHi;
        ref.glassU0 = spec.glassU0;
        ref.glassU1 = spec.glassU1;
        ref.glassV0 = spec.glassV0;
        ref.glassV1 = spec.glassV1;
        ref.trimBandLo = spec.trimBandLo;
        ref.trimBandHi = spec.trimBandHi;
        ref.trimU0 = spec.trimU0;
        ref.trimU1 = spec.trimU1;
        ref.trimV0 = spec.trimV0;
        ref.trimV1 = spec.trimV1;
        // A squared shaft's half section, in the mesh's own metres.
        const float core = spec.core > 0.0F ? spec.core : spec.width;
        ref.squareHalf = spec.square ? 0.5F * core : 0.0F;
        ref.castsShadow = spec.castsShadow;
        refs.push_back(std::move(ref));
    }
    return refs;
}

std::uint64_t StaticCatalogue::digest() const noexcept {
    Fnv1a64 h;
    h.mixU32(static_cast<std::uint32_t>(pieces_.size()));
    for (const PieceSpec& spec : pieces_) {
        h.mixU8(static_cast<std::uint8_t>(spec.role));
        h.mixU8(spec.variant);
        h.mix(spec.file.data(), spec.file.size());
        h.mixF32(spec.width);
        h.mixF32(spec.height);
        h.mixF32(spec.thickness);
        h.mixF32(spec.standoff);
        h.mixF32(spec.pitch);
        h.mixU8(static_cast<std::uint8_t>(spec.frontNegZ ? 1 : 0));
        h.mixF32(spec.minX);
        h.mixF32(spec.minZ);
        h.mixF32(spec.maxX);
        h.mixF32(spec.maxZ);
        h.mixI32(spec.minBlock);
        h.mixI32(spec.maxBlock);
        h.mixU8(static_cast<std::uint8_t>(spec.flipY ? 1 : 0));
        h.mixU8(static_cast<std::uint8_t>(spec.upright ? 1 : 0));
        h.mixU8(static_cast<std::uint8_t>(spec.across ? 1 : 0));
        h.mixU8(static_cast<std::uint8_t>(spec.selfLit ? 1 : 0));
        h.mixU8(static_cast<std::uint8_t>(spec.twoSided ? 1 : 0));
        h.mixF32(spec.glassBandLo);
        h.mixF32(spec.glassBandHi);
        h.mixF32(spec.glassU0);
        h.mixF32(spec.glassU1);
        h.mixF32(spec.glassV0);
        h.mixF32(spec.glassV1);
        h.mixF32(spec.lift);
        h.mixF32(spec.yawOffset);
        h.mixF32(spec.scale);
        h.mixU8(spec.tint.r);
        h.mixU8(spec.tint.g);
        h.mixU8(spec.tint.b);
        h.mixF32(spec.maxDistance);
        h.mixF32(spec.core);
        h.mixU8(static_cast<std::uint8_t>(spec.square ? 1 : 0));
        // Only where there is one, so an untrimmed table digests as before.
        if (spec.trimBandHi > spec.trimBandLo) {
            h.mixF32(spec.trimBandLo);
            h.mixF32(spec.trimBandHi);
            h.mixF32(spec.trimU0);
            h.mixF32(spec.trimU1);
            h.mixF32(spec.trimV0);
            h.mixF32(spec.trimV1);
        }
    }
    h.mixU32(static_cast<std::uint32_t>(materials_.size()));
    for (const MaterialRule& rule : materials_) {
        h.mix(rule.material.data(), rule.material.size());
        h.mixU8(static_cast<std::uint8_t>(rule.wallClass));
        h.mixU8(static_cast<std::uint8_t>(rule.plasterOut ? 1 : 0));
        h.mixU8(rule.tint.r);
        h.mixU8(rule.tint.g);
        h.mixU8(rule.tint.b);
        h.mixU8(rule.insideTint.r);
        h.mixU8(rule.insideTint.g);
        h.mixU8(rule.insideTint.b);
        h.mixI32(rule.minBand);
        h.mixU8(static_cast<std::uint8_t>(rule.floorRole));
        h.mixU8(rule.floorTint.r);
        h.mixU8(rule.floorTint.g);
        h.mixU8(rule.floorTint.b);
        h.mixU8(static_cast<std::uint8_t>(rule.fillRole));
        h.mixU8(rule.fillTint.r);
        h.mixU8(rule.fillTint.g);
        h.mixU8(rule.fillTint.b);
        h.mixU8(static_cast<std::uint8_t>(rule.topTintSet ? 1 : 0));
        h.mixU8(rule.topTint.r);
        h.mixU8(rule.topTint.g);
        h.mixU8(rule.topTint.b);
        h.mixU8(static_cast<std::uint8_t>(rule.ceilingTintSet ? 1 : 0));
        h.mixU8(rule.ceilingTint.r);
        h.mixU8(rule.ceilingTint.g);
        h.mixU8(rule.ceilingTint.b);
        h.mixU8(static_cast<std::uint8_t>(rule.lipRole));
        h.mixU8(rule.lipTint.r);
        h.mixU8(rule.lipTint.g);
        h.mixU8(rule.lipTint.b);
        h.mixU8(static_cast<std::uint8_t>(rule.roof ? 1 : 0));
    }
    h.mixI32(minBand_);
    h.mixI32(knobs_.propEvery);
    h.mixI32(knobs_.propBarrelPercent);
    h.mixI32(knobs_.propCratePercent);
    h.mixI32(knobs_.windowEvery);
    h.mixI32(knobs_.chimneyEvery);
    h.mixI32(knobs_.tableEvery);
    h.mixI32(knobs_.shelfEvery);
    h.mixI32(knobs_.roofTileEvery);
    h.mixI32(knobs_.roofPropEvery);
    h.mixI32(knobs_.boatEvery);
    h.mixF32(knobs_.hullFlareDegrees);
    h.mixU8(knobs_.hullTint.r);
    h.mixU8(knobs_.hullTint.g);
    h.mixU8(knobs_.hullTint.b);
    h.mixU8(knobs_.lanternFlame.r);
    h.mixU8(knobs_.lanternFlame.g);
    h.mixU8(knobs_.lanternFlame.b);
    h.mixU8(knobs_.fireFlame.r);
    h.mixU8(knobs_.fireFlame.g);
    h.mixU8(knobs_.fireFlame.b);
    h.mixU8(knobs_.litPane.r);
    h.mixU8(knobs_.litPane.g);
    h.mixU8(knobs_.litPane.b);
    h.mixU8(knobs_.roofTint.r);
    h.mixU8(knobs_.roofTint.g);
    h.mixU8(knobs_.roofTint.b);
    h.mixU8(knobs_.roofFillTint.r);
    h.mixU8(knobs_.roofFillTint.g);
    h.mixU8(knobs_.roofFillTint.b);
    h.mixF32(knobs_.paneDuskBelow);
    h.mixI32(knobs_.houseCandlePercent);
    h.mixF32(knobs_.houseBedtimeFrom);
    h.mixF32(knobs_.houseBedtimeTo);
    h.mixF32(knobs_.houseRisingFrom);
    h.mixF32(knobs_.houseRisingTo);
    h.mixI32(knobs_.houseOwlPercent);
    h.mixI32(knobs_.storeLampPercent);
    h.mixU32(static_cast<std::uint32_t>(knobs_.litAllNight.size()));
    for (const std::string& name : knobs_.litAllNight) {
        h.mix(name.data(), name.size());
    }
    h.mixU32(static_cast<std::uint32_t>(knobs_.keptDark.size()));
    for (const std::string& name : knobs_.keptDark) {
        h.mix(name.data(), name.size());
    }
    return h.value();
}

// ---------------------------------------------------------------------------
// the light law
// ---------------------------------------------------------------------------

bool paneGlows(HouseKind house, std::uint32_t lot, float hour, const RuleKnobs& knobs) noexcept {
    switch (house) {
        case HouseKind::None:
            return false;
        case HouseKind::Lit:
            return true;
        case HouseKind::Dark:
            // A store's watchman's lamp: one window in so many, all night.
            return static_cast<std::int32_t>(lot % 100U) < knobs.storeLampPercent;
        case HouseKind::Household:
            break;
    }
    // Each draw off its own byte of the house's lot, so no two draws share.
    if (static_cast<std::int32_t>(lot % 100U) >= knobs.houseCandlePercent) {
        return false;  // no candle in this house
    }
    if (static_cast<std::int32_t>((lot >> 8) % 100U) < knobs.houseOwlPercent) {
        return true;  // a night owl: never put out
    }
    if (knobs.houseBedtimeTo <= knobs.houseBedtimeFrom) {
        return true;  // no bedtime: up all night
    }
    // The night runs from noon to noon (12..36) so the small hours follow
    // the evening and a bedtime past midnight is simply a later number.
    const float h = hour < 12.0F ? hour + 24.0F : hour;
    const float bedtime = knobs.houseBedtimeFrom +
                          (knobs.houseBedtimeTo - knobs.houseBedtimeFrom) *
                              static_cast<float>((lot >> 16) % 256U) / 256.0F;
    // The rising hour, the next morning. An empty window is one hour for
    // every house; none at all keeps the house abed to noon, by which time
    // the day has the panes dark anyway.
    float rising = knobs.houseRisingFrom > 0.0F ? knobs.houseRisingFrom : 12.0F;
    if (knobs.houseRisingTo > knobs.houseRisingFrom) {
        rising = knobs.houseRisingFrom + (knobs.houseRisingTo - knobs.houseRisingFrom) *
                                             static_cast<float>((lot >> 24) % 256U) / 256.0F;
    }
    rising += 24.0F;
    const bool abed = h >= bedtime && h < rising;
    return !abed;
}

// ---------------------------------------------------------------------------
// the rules
// ---------------------------------------------------------------------------

StaticPlacements placeStaticPieces(const sim::TileQuery& tiles, const StaticCatalogue& catalogue,
                                   const std::vector<render::Lamp>& lamps) {
    Placer placer(tiles, catalogue, lamps);
    return placer.run();
}

}  // namespace granadad::render3d
