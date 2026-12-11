#include "internal.hpp"

#include "granadad/render3d/actor_instances.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

// PHASE 15+ (LANE P). THE PLACED PIECES, WORKED OUT ONCE A FRAME.
//
// The street hands the renderer ~4,000 placed pieces, and both the shadow
// pass and the colour pass used to work every one out from scratch: the
// model by NAME (a fresh key string, "#square" / "#trim..." with
// std::to_string on top, then a std::map walk -- an allocation per piece per
// pass), and the full transform (three rotations, four matrix products).
// prepareStatics does it once, before the shadow pass, and both passes read
// the answer by the piece's place in the description. The model lookup also
// remembers its answer per palette row, so a frame allocates nothing here
// once the street has been seen.
//
// Every number the passes draw with is the one they computed before: the
// same staticFor, the same staticTransformOf, the same product.

namespace granadad::render3d {

using namespace rl;

namespace {

bool sameRef(const StaticPieceRef& a, const StaticPieceRef& b) noexcept {
    return a.squareHalf == b.squareHalf && a.glassBandLo == b.glassBandLo && a.glassBandHi == b.glassBandHi &&
           a.glassU0 == b.glassU0 && a.glassU1 == b.glassU1 && a.glassV0 == b.glassV0 && a.glassV1 == b.glassV1 &&
           a.trimBandLo == b.trimBandLo && a.trimBandHi == b.trimBandHi && a.trimU0 == b.trimU0 &&
           a.trimU1 == b.trimU1 && a.trimV0 == b.trimV0 && a.trimV1 == b.trimV1 && a.file == b.file;
}

}  // namespace

StaticModel* Backend::Impl::staticForRow(const SceneDescription& sc, std::size_t row) {
    if (pieceSlots.size() < sc.pieces.size()) {
        pieceSlots.resize(sc.pieces.size());
    }
    PieceSlot& slot = pieceSlots[row];
    const StaticPieceRef& ref = sc.pieces[row];
    if (slot.filled && sameRef(slot.ref, ref)) {
        return slot.model;
    }
    slot.model = staticFor(ref);
    slot.ref = ref;
    slot.filled = true;
    return slot.model;
}

void Backend::Impl::ensureBounds(StaticModel& model) {
    if (model.boundsReady) {
        return;
    }
    model.boundsReady = true;
    if (model.model.meshCount <= 0) {
        return;
    }
    Vector3 lo{std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
               std::numeric_limits<float>::max()};
    Vector3 hi{std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest(),
               std::numeric_limits<float>::lowest()};
    for (int i = 0; i < model.model.meshCount; ++i) {
        const BoundingBox box = GetMeshBoundingBox(model.model.meshes[i]);
        lo = Vector3Min(lo, box.min);
        hi = Vector3Max(hi, box.max);
    }
    model.boundsCentre = Vector3Scale(Vector3Add(lo, hi), 0.5F);
    // Half the diagonal, padded: a piece is only ever skipped when no part
    // of it can reach the view.
    model.boundsRadius = 0.5F * Vector3Length(Vector3Subtract(hi, lo)) + 0.25F;
}

void Backend::Impl::prepareStatics(const SceneDescription& sc) {
    // THE LOADS, UP FRONT. A model was loaded the first frame something
    // wearing it came into the description -- a door's leaf at the moment the
    // fight swings it, a dockhand walking into the shadow's reach -- and the
    // frame that did it stalled for 150-350 ms. Every row of the palette and
    // every rig the bodies can wear is loaded the first frame the backend
    // sees them instead (staticFor and rigFor exactly as before, earlier).
    if (!rigsPreloaded) {
        rigsPreloaded = true;
        for (std::uint32_t rig = 0; rig < kActorRigCount; ++rig) {
            (void)rigFor(static_cast<std::uint8_t>(rig));
        }
    }
    for (std::size_t row = 0; row < sc.pieces.size(); ++row) {
        (void)staticForRow(sc, row);  // a remembered row is a compare, no load
    }    prepared.resize(sc.statics.size());
    preparedFrom = sc.statics.data();
    for (std::size_t i = 0; i < sc.statics.size(); ++i) {
        const StaticInstance& piece = sc.statics[i];
        PreparedStatic& p = prepared[i];
        p.model = nullptr;
        if (piece.piece >= sc.pieces.size()) {
            continue;
        }
        StaticModel* model = staticForRow(sc, piece.piece);
        if (model == nullptr || !model->loaded) {
            continue;
        }
        p.model = model;
        p.full = MatrixMultiply(model->model.transform, staticTransformOf(piece));
        ensureBounds(*model);
        p.centre = Vector3Transform(model->boundsCentre, p.full);
        const Matrix& f = p.full;
        const float sx = std::sqrt(f.m0 * f.m0 + f.m1 * f.m1 + f.m2 * f.m2);
        const float sy = std::sqrt(f.m4 * f.m4 + f.m5 * f.m5 + f.m6 * f.m6);
        const float sz = std::sqrt(f.m8 * f.m8 + f.m9 * f.m9 + f.m10 * f.m10);
        p.radius = model->model.meshCount > 0 ? model->boundsRadius * std::max({sx, sy, sz})
                                              : std::numeric_limits<float>::max();
    }
}

const Backend::Impl::PreparedStatic* Backend::Impl::preparedOf(const StaticInstance& piece) const noexcept {
    if (preparedFrom == nullptr || prepared.empty()) {
        return nullptr;
    }
    const auto from = reinterpret_cast<std::uintptr_t>(preparedFrom);
    const auto at = reinterpret_cast<std::uintptr_t>(&piece);
    if (at < from) {
        return nullptr;
    }
    const std::uintptr_t index = (at - from) / sizeof(StaticInstance);
    if (index >= prepared.size() || from + index * sizeof(StaticInstance) != at) {
        return nullptr;
    }
    return &prepared[static_cast<std::size_t>(index)];
}

}  // namespace granadad::render3d
