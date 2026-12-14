#pragma once

// World-space name signs: the first text this renderer draws that lives IN
// the world rather than pinned to a screen edge.
//
// Every Docks building's door and every named street gets a legible label
// when the player is close enough to read it -- docks_signs_generated.hpp
// carries the 83 markers a mapper already authored in docks_surface.tmx,
// docks_signs.hpp resolves what each one actually SAYS (see its own header
// for the priority order), and this file projects that label into screen
// space and draws it.
//
// ONE CAMERA, ONE PROJECTION. A world offset dotted against the camera's
// forward/right axes gives distance and lateral offset, and `projectionFor`'s
// focal/horizon turn those into a screen point -- the same camera the 3D
// backend draws the world through, so a sign stands where the wall behind it
// does. A second, independently-derived formula is exactly how a sign would
// end up standing in a different place than the wall behind it.
//
// OCCLUSION IS A LINE OF SIGHT, asked of the caller (SignageSettings::
// sightClear): the sign layer draws onto an overlay the backend composites over
// the world, so there is no depth to read, and the question "can the eye see
// that wall" is the session's to answer off the tiles. (Until phase 7 of
// docs/design/OBLIVION-PLAN.md the answer was the software world pass's depth
// buffer; the 3D build, with an overlay that had none, drew no signs at all.)

#include <functional>
#include <string_view>

#include "granadad/render/framebuffer.hpp"
#include "granadad/render/hud.hpp"
#include "granadad/render/scene_types.hpp"
#include "granadad/sim/docks_signs_generated.hpp"

namespace granadad::render {

struct SignageSettings {
    /// Closer than this and the label is behind the eye or pressed against
    /// the camera plane -- the near-cull a billboard needs.
    float minDistance = 0.5F;
    /// Past this, a label is unreadable noise rather than information, so it
    /// is not drawn at all. Well inside the fog's reach: fog closes
    /// the WORLD in by then, but a name tag needs to stop being legible well
    /// before the wall it is nailed to disappears into it.
    float maxDistance = 14.0F;
    /// Alpha eases from 1 to 0 across this last stretch before maxDistance,
    /// so a sign disappears as you back away rather than popping off.
    /// LAYOUT PASS (P15+): a tile and a half, not five -- a plate at half
    /// strength for five tiles of street read as a ghost (round 4's TARWALK).
    float fadeSpan = 1.5F;
    /// LAYOUT PASS (P15+): THE WHOLE WARD'S STRENGTH, 0..1. The quick ring
    /// takes the middle of the screen, and a street name through its spokes
    /// read as one of its choices (round 4's c13): the signs fade out as the
    /// ring fades in. 1 draws as before.
    float fade = 1.0F;
    /// A SCREEN RECTANGLE THE INTERFACE HAS ALREADY CLAIMED, which a label
    /// must not land on. Empty by default, so nothing changes for a caller
    /// that does not pass one.
    ///
    /// This file has always had an anti-overlap rule -- nearest first, and a
    /// label whose box collides with one already placed is skipped rather than
    /// shoved. It just could not see the HUD, which is drawn AFTER it and
    /// therefore wins every argument by painting over: on the street the ward's
    /// own "TARWALK" and the crosshair's "E - TALK" landed on the same pixels
    /// and the result was a sign cut through mid-word by a prompt. Seeding the
    /// same rule with the prompt's own rectangle (see hudAimPromptRect) makes
    /// the interface just another box the signs place around, which is the
    /// answer this file already knew for two signs.
    ///
    /// THE PROMPT'S BOX, NOT THE WHOLE FENCE. hudAimRect spans the entire
    /// right half of the centre band; excluding all of it would drop signs that
    /// were never in the prompt's way.
    CentreRect exclusion{0, 0, 0, 0};
    /// PHASE 15+ LANE H (round 3): THE COMPASS BLOCK -- the tape and the
    /// bearing label under it. A second box already on the screen, so a sign
    /// never lays its name over the bearing's. Empty draws as before.
    CentreRect topExclusion{0, 0, 0, 0};
    /// THE BUILDING THE CROSSHAIR IS ALREADY NAMING, so the ward does not name
    /// it twice in the same breath.
    ///
    /// Two frames of the demo caught this exactly -- `night-beacon` and
    /// `quay-turret` both read `MERLE'S BOATS` as a world sign and `MERLE'S
    /// BOATS / E - LOOK` as the prompt two rows under it. The anti-overlap rule
    /// above cannot help: the two do not collide, they are neighbours, and
    /// neighbours saying the same word is worse than an overlap because it
    /// reads as a bug rather than as clutter.
    ///
    /// THE SIGN IS THE ONE THAT YIELDS, and the prompt stays. The sign exists
    /// to answer "what is that over there" at a distance; the prompt answers
    /// "what is this and what key opens it", carries a VERB and a KEY the sign
    /// does not have, and is the one the player summoned by aiming. When both
    /// are on screen the prompt is strictly the better of the two, so the sign
    /// steps back for exactly as long as the prompt is naming its building --
    /// and is back the moment the crosshair moves off, which is the one frame
    /// the player needs it again.
    ///
    /// Empty suppresses nothing, so a caller that does not pass one is
    /// pixel-identical to before this existed.
    std::string_view namedByPrompt;
    /// Whether the eye has a clear line to a sign's anchor: (anchorX, anchorY)
    /// in tiles, and the band the eye stands in. A sign it answers false for
    /// is not drawn -- the wall it is nailed to is behind another wall. Empty
    /// (a test, a caller with no world) draws every sign in range.
    std::function<bool(float anchorX, float anchorY, int eyeBand)> sightClear;
    /// The band the eye stands in, passed to sightClear.
    int eyeBand = 0;
    /// P15+ STAGE: WHAT A NAME IS NAILED TO. Whether the tile (x, y) on
    /// `band` is solid -- a wall. A door's name is drawn flat on the wall
    /// beside its anchor (see signMount) and never in the open air; a sign
    /// with no wall next to its anchor draws nothing. Empty (a test with no
    /// world) hangs the name at its anchor as before.
    std::function<bool(int x, int y, int band)> solidAt;
    /// AUDIT ROUND 5: THE EYE IS UNDER THE WARD. Every sign in the table is
    /// the street's, and the dungeon's tiles share their numbers -- in the
    /// Parlour "THE LONG QUAY" floated over the bar, a quay post whose
    /// numbers happened to sit in front of the camera, through thirty feet of
    /// rock. Under the ward nothing up top is named. (Nothing down there is a
    /// sign either: a room's name is the place plate's, so the street never
    /// shows one.)
    bool underground = false;
};

/// WHERE A SIGN'S NAME IS DRAWN, and whether it has anything to be drawn ON.
///
/// P15+ STAGE: round 5's director still had a boxed TARWALK hanging at head
/// height in the middle of the street, and THE LONG PIERS floating over the
/// harbour. A way marker is a point on a street with nothing built there --
/// no post, no board -- so its name is the compass readout's, never a plate
/// in the air: a way sign never mounts. A door's name goes flat on the wall
/// next to its anchor, the face toward the street, at lintel height; with no
/// wall beside the anchor it doesn't go anywhere.
struct SignMount {
    bool mounted = false;
    /// The point the name is drawn at, world tiles (z absolute).
    float x = 0.0F;
    float y = 0.0F;
    float z = 0.0F;
    /// The cell behind the face it's on (a wall, or the door opening it's
    /// over), the solid that carries it (that wall, or the door's jamb), and
    /// the unit normal of the face (pointing out into the street).
    int cellX = 0;
    int cellY = 0;
    int wallX = 0;
    int wallY = 0;
    float normalX = 0.0F;
    float normalY = 0.0F;
};

/// See SignMount. An empty solidAt mounts a door at its own anchor (no wall
/// to ask), with no facing; a way sign never mounts either way.
[[nodiscard]] SignMount signMount(const sim::docks::Sign& sign,
                                  const std::function<bool(int x, int y, int band)>& solidAt);

/// How far in from every edge of the frame a wall name's whole plate has to
/// sit to be drawn: 1/32 of the width, never less than the plate's own
/// margin. A name whose wall projects nearer the edge than this is skipped,
/// never clamped in.
[[nodiscard]] constexpr int signEdgeGutter(int width, int scale) noexcept {
    const int margin = 3 * scale + 1;
    return width / 32 > margin ? width / 32 : margin;
}

/// Draws every Docks sign that is in range, facing the right way to be seen,
/// and not occluded, as a floating nameplate near its door or street post.
///
/// Call BEFORE the HUD: it is world content, not interface, so the HUD's
/// edge-hugging rule (hud.hpp's own header) does not apply to it and it must
/// not be drawn after drawHud paints over it.
void drawSignage(Framebuffer& target, const Camera& camera,
                 const SignageSettings& settings = SignageSettings{});

}  // namespace granadad::render
