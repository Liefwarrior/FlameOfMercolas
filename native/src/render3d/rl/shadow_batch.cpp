#include "internal.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

// PHASE 15+ (LANE P). THE SHADOW MAP'S PLACED PIECES, A FEW DRAWS A CELL.
//
// The shadow map is depth alone -- a position and the light's matrix, no
// colour, no texture, no light -- and the street's placed pieces were a draw
// call apiece into it, ~2,000 of them, half the shadow pass. Here the casters
// are grouped by a 16 m cell of the ground, and each cell's meshes are
// carried once into the world on the CPU and kept on the card as one buffer
// (or a few: an index is 16 bits). A frame then draws a run of pieces that
// pass the same tests as before (the reach round the eye, the light's box)
// with one call per unbroken run, usually one per cell.
//
// A cell is rebuilt when what is IN it changes (a hash of every member's
// model and transform, in order), at most a few a frame. Round 5: the rig
// drops and adds pieces at the edge of the view as the eye moves, and for
// the first seconds of any walk every cell changed every frame, so most
// drew one by one -- 500-1,800 single draws a frame, 4-10 ms. Now a cell
// waiting for its rebuild still draws every piece it already holds from its
// batches (found by model and transform), and only the newcomers one by
// one. A depth-only pass comes out
// the same whatever order its triangles arrive in. A mirrored piece
// (drawn both-sided) carries its triangles both ways round. The depth that
// comes out is the same depth: the same triangles, the world transform done
// before the light's matrix instead of folded into it.

namespace granadad::render3d {

using namespace rl;

namespace {

constexpr float kShadowCell = 16.0F;
constexpr std::size_t kBatchVertexCap = 65535;  // 16-bit indices (rlgl's)
constexpr int kCellBuildsPerFrame = 4;
// PERF3: and at most this many vertices carried a frame. Dress V14 put four
// times the cobbles down, ~2,600 vertices each, and a walk's cell rebuilds
// went from a couple of ms to 9-15 ms a frame. Past the budget a changed
// cell waits a frame, drawing what it holds from its batches and only the
// newcomers one by one, same depth either way.
constexpr std::size_t kCellBuildVertexBudget = 120000;
constexpr std::uint32_t kCellIdleFrames = 600;

std::int64_t cellKeyOf(float x, float z) noexcept {
    const auto cx = static_cast<std::int64_t>(std::floor(x / kShadowCell));
    const auto cz = static_cast<std::int64_t>(std::floor(z / kShadowCell));
    return static_cast<std::int64_t>(static_cast<std::uint64_t>(cx) << 32U) ^ (cz & 0xFFFFFFFFLL);
}

std::uint64_t mixIn(std::uint64_t h, std::uint64_t v) noexcept {
    h ^= v + 0x9E3779B97F4A7C15ULL + (h << 6U) + (h >> 2U);
    return h;
}

std::uint64_t memberHash(std::uint64_t h, const StaticModel* model, const Matrix& full, bool mirrored) noexcept {
    h = mixIn(h, static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(model)));
    float values[16] = {full.m0, full.m1, full.m2,  full.m3,  full.m4,  full.m5,  full.m6,  full.m7,
                        full.m8, full.m9, full.m10, full.m11, full.m12, full.m13, full.m14, full.m15};
    for (int i = 0; i < 16; i += 2) {
        std::uint32_t lo = 0;
        std::uint32_t hi = 0;
        std::memcpy(&lo, &values[i], sizeof lo);
        std::memcpy(&hi, &values[i + 1], sizeof hi);
        h = mixIn(h, (static_cast<std::uint64_t>(hi) << 32U) | lo);
    }
    return mixIn(h, mirrored ? 1U : 0U);
}

bool isCaster(const StaticInstance& piece, const SceneDescription& sc) noexcept {
    return piece.piece < sc.pieces.size() && piece.mode != kDrawHalo && piece.mode != kDrawPaneRamp &&
           piece.tint.a >= 255 && sc.pieces[piece.piece].castsShadow;
}

}  // namespace

void Backend::Impl::releaseShadowCell(ShadowCell& cell) {
    for (ShadowBatch& batch : cell.batches) {
        if (batch.vao != 0U) {
            rlUnloadVertexArray(batch.vao);
        }
        if (batch.vbo != 0U) {
            rlUnloadVertexBuffer(batch.vbo);
        }
        if (batch.ebo != 0U) {
            rlUnloadVertexBuffer(batch.ebo);
        }
    }
    cell.batches.clear();
    cell.members.clear();
    cell.byKey.clear();
    cell.built = false;
}

void Backend::Impl::releaseShadowCells() {
    for (auto& [key, cell] : shadowCells) {
        (void)key;
        releaseShadowCell(cell);
    }
    shadowCells.clear();
}

bool Backend::Impl::buildShadowCell(ShadowCell& cell, std::vector<ShadowMember>& wanted) {
    releaseShadowCell(cell);
    const int location = depth.locs != nullptr ? depth.locs[SHADER_LOC_VERTEX_POSITION] : -1;
    if (location < 0) {
        return false;
    }
    shadowVerts.clear();
    shadowIndices.clear();
    const auto flush = [&]() {
        if (shadowIndices.empty()) {
            shadowVerts.clear();
            return;
        }
        shadowBuiltVerts += shadowVerts.size() / 3;
        ShadowBatch batch;
        batch.vao = rlLoadVertexArray();
        (void)rlEnableVertexArray(batch.vao);
        batch.vbo = rlLoadVertexBuffer(shadowVerts.data(),
                                       static_cast<int>(shadowVerts.size() * sizeof(float)), false);
        rlSetVertexAttribute(static_cast<unsigned int>(location), 3, RL_FLOAT, false, 0, 0);
        rlEnableVertexAttribute(static_cast<unsigned int>(location));
        batch.ebo = rlLoadVertexBufferElement(
            shadowIndices.data(), static_cast<int>(shadowIndices.size() * sizeof(unsigned short)), false);
        rlDisableVertexArray();
        batch.indexCount = static_cast<int>(shadowIndices.size());
        cell.batches.push_back(batch);
        shadowVerts.clear();
        shadowIndices.clear();
    };
    for (ShadowMember& member : wanted) {
        member.batch = -1;
        member.firstIndex = 0;
        member.indexCount = 0;
        const StaticModel& model = *member.model;
        // This piece's share, counted first: it must sit in ONE batch.
        std::size_t vertices = 0;
        bool batchable = true;
        for (int i = 0; i < model.model.meshCount; ++i) {
            const auto index = static_cast<std::size_t>(i);
            const int m = model.model.meshMaterial[i];
            if (m < 0 || m >= model.model.materialCount || model.translucent[index] || model.glass[index]) {
                continue;
            }
            if (model.model.meshes[i].vertices == nullptr) {
                batchable = false;
            }
            vertices += static_cast<std::size_t>(model.model.meshes[i].vertexCount);
        }
        if (!batchable || vertices > kBatchVertexCap) {
            continue;  // drawn on its own, as it always was
        }
        if (shadowVerts.size() / 3 + vertices > kBatchVertexCap) {
            flush();
        }
        member.batch = static_cast<int>(cell.batches.size());
        member.firstIndex = static_cast<int>(shadowIndices.size());
        const Matrix& full = member.full;
        for (int i = 0; i < model.model.meshCount; ++i) {
            const auto index = static_cast<std::size_t>(i);
            const int m = model.model.meshMaterial[i];
            if (m < 0 || m >= model.model.materialCount || model.translucent[index] || model.glass[index]) {
                continue;
            }
            const Mesh& mesh = model.model.meshes[i];
            const auto base = static_cast<unsigned short>(shadowVerts.size() / 3);
            for (int v = 0; v < mesh.vertexCount; ++v) {
                const Vector3 p = Vector3Transform(
                    Vector3{mesh.vertices[v * 3], mesh.vertices[v * 3 + 1], mesh.vertices[v * 3 + 2]}, full);
                shadowVerts.push_back(p.x);
                shadowVerts.push_back(p.y);
                shadowVerts.push_back(p.z);
            }
            const int corners = mesh.indices != nullptr ? mesh.triangleCount * 3 : mesh.vertexCount;
            for (int c = 0; c + 2 < corners; c += 3) {
                const auto at = [&](int n) {
                    const int local = mesh.indices != nullptr ? static_cast<int>(mesh.indices[n]) : n;
                    return static_cast<unsigned short>(base + local);
                };
                const unsigned short a = at(c);
                const unsigned short b = at(c + 1);
                const unsigned short d = at(c + 2);
                shadowIndices.push_back(a);
                shadowIndices.push_back(b);
                shadowIndices.push_back(d);
                if (member.mirrored) {
                    shadowIndices.push_back(a);
                    shadowIndices.push_back(d);
                    shadowIndices.push_back(b);
                }
            }
        }
        member.indexCount = static_cast<int>(shadowIndices.size()) - member.firstIndex;
    }
    flush();
    cell.members.swap(wanted);
    cell.byKey.clear();
    for (std::size_t m = 0; m < cell.members.size(); ++m) {
        cell.byKey.emplace_back(cell.members[m].key, static_cast<std::uint32_t>(m));
    }
    std::sort(cell.byKey.begin(), cell.byKey.end());
    cell.built = true;
    return true;
}

void Backend::Impl::drawStaticCasters(const SceneDescription& sc, const Vec3& eye, float reachSq) {
    ++shadowFrame;
    // Every caster, by its cell (and in the description's order within it).
    shadowCasters.clear();
    for (std::size_t i = 0; i < sc.statics.size(); ++i) {
        const StaticInstance& piece = sc.statics[i];
        if (isCaster(piece, sc)) {
            shadowCasters.emplace_back(cellKeyOf(piece.position.x, piece.position.z),
                                       static_cast<std::uint32_t>(i));
        }
    }
    std::sort(shadowCasters.begin(), shadowCasters.end());
    const auto reaches = [&](const StaticInstance& piece) {
        const float dx = piece.position.x - eye.x;
        const float dz = piece.position.z - eye.z;
        return dx * dx + dz * dz <= reachSq;
    };
    const auto keyOf = [](const PreparedStatic& prep, const StaticInstance& piece) {
        const bool mirrored = piece.scale.x * piece.scale.y * piece.scale.z < 0.0F;
        return memberHash(0x6772616E61646164ULL, prep.model, prep.full, mirrored);
    };
    const auto memberOf = [](const ShadowCell& cell, std::uint64_t key) -> const ShadowMember* {
        const auto at = std::lower_bound(
            cell.byKey.begin(), cell.byKey.end(), key,
            [](const std::pair<std::uint64_t, std::uint32_t>& entry, std::uint64_t k) { return entry.first < k; });
        return at != cell.byKey.end() && at->first == key ? &cell.members[at->second] : nullptr;
    };
    int builds = 0;
    shadowBuiltVerts = 0;
    const Matrix viewProjection = MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection());
    std::size_t start = 0;
    while (start < shadowCasters.size()) {
        std::size_t end = start + 1;
        while (end < shadowCasters.size() && shadowCasters[end].first == shadowCasters[start].first) {
            ++end;
        }
        const auto* group = shadowCasters.data() + start;
        const std::size_t count = end - start;
        start = end;
        bool needed = false;
        for (std::size_t k = 0; k < count && !needed; ++k) {
            needed = reaches(sc.statics[group[k].second]);
        }
        if (!needed) {
            continue;
        }
        ShadowCell& cell = shadowCells[group[0].first];
        cell.lastFrame = shadowFrame;
        // What the cell should hold: this frame's pieces, in order. When
        // that's not what it holds, it's rebuilt (a few a frame); until
        // then the pieces it does hold still draw from its batches.
        std::uint64_t signature = 0x6772616E61646164ULL;
        for (std::size_t k = 0; k < count; ++k) {
            const StaticInstance& piece = sc.statics[group[k].second];
            const PreparedStatic* prep = preparedOf(piece);
            signature = prep != nullptr && prep->model != nullptr && prep->model->loaded
                            ? mixIn(signature, keyOf(*prep, piece))
                            : signature;
        }
        // A cell never built (a load, a new district) is built now whatever
        // the count: it has nothing to draw from meanwhile.
        if (!cell.built || (cell.signature != signature && builds < kCellBuildsPerFrame &&
                            shadowBuiltVerts < kCellBuildVertexBudget)) {
            shadowWanted.clear();
            for (std::size_t k = 0; k < count; ++k) {
                const StaticInstance& piece = sc.statics[group[k].second];
                const PreparedStatic* prep = preparedOf(piece);
                if (prep == nullptr || prep->model == nullptr || !prep->model->loaded) {
                    continue;  // nothing to cast (drawStaticCaster would draw nothing)
                }
                ShadowMember member;
                member.key = keyOf(*prep, piece);
                member.model = prep->model;
                member.full = prep->full;
                member.mirrored = piece.scale.x * piece.scale.y * piece.scale.z < 0.0F;
                shadowWanted.push_back(member);
            }
            const bool rebuild = cell.built;
            if (buildShadowCell(cell, shadowWanted)) {
                cell.signature = signature;
                builds += rebuild ? 1 : 0;
            }
        }
        // This frame's pieces: a held one joins its batch's runs, anything
        // else is drawn on its own, exactly as before.
        shadowRuns.clear();
        for (std::size_t k = 0; k < count; ++k) {
            const StaticInstance& piece = sc.statics[group[k].second];
            if (!reaches(piece)) {
                continue;
            }
            const PreparedStatic* prep = preparedOf(piece);
            if (prep == nullptr || prep->model == nullptr) {
                continue;
            }
            const ShadowMember* member = cell.built ? memberOf(cell, keyOf(*prep, piece)) : nullptr;
            if (member == nullptr || member->batch < 0) {
                drawStaticCaster(piece, sc);
                continue;
            }
            if (member->indexCount <= 0 ||
                (frustumLive && !sphereInFrustum(frustumNow, prep->centre, prep->radius))) {
                continue;
            }
            shadowRuns.push_back(ShadowRun{member->batch, member->firstIndex, member->indexCount});
        }
        if (shadowRuns.empty()) {
            continue;
        }
        // Two copies of one piece (same model, same place) are one member:
        // drawn once, the same depth.
        std::sort(shadowRuns.begin(), shadowRuns.end(), [](const ShadowRun& x, const ShadowRun& y) {
            return x.batch != y.batch ? x.batch < y.batch : x.firstIndex < y.firstIndex;
        });
        rlEnableShader(depth.id);
        rlSetUniformMatrix(depth.locs[SHADER_LOC_MATRIX_MVP], viewProjection);
        leanOpen = true;  // endLean() takes the program down with the rest
        std::size_t r = 0;
        while (r < shadowRuns.size()) {
            const ShadowRun head = shadowRuns[r];
            int last = head.firstIndex + head.indexCount;
            std::size_t s = r + 1;
            while (s < shadowRuns.size() && shadowRuns[s].batch == head.batch && shadowRuns[s].firstIndex <= last) {
                last = std::max(last, shadowRuns[s].firstIndex + shadowRuns[s].indexCount);
                ++s;
            }
            const ShadowBatch& batch = cell.batches[static_cast<std::size_t>(head.batch)];
            (void)rlEnableVertexArray(batch.vao);
            rlDrawVertexArrayElements(head.firstIndex, last - head.firstIndex, nullptr);
            rlDisableVertexArray();
            r = s;
        }
    }
    // Cells long out of reach give their buffers back.
    for (auto it = shadowCells.begin(); it != shadowCells.end();) {
        if (shadowFrame - it->second.lastFrame > kCellIdleFrames) {
            releaseShadowCell(it->second);
            it = shadowCells.erase(it);
        } else {
            ++it;
        }
    }
}

}  // namespace granadad::render3d
