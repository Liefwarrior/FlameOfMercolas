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
// A cell is rebuilt only when what is IN it changes (a hash of every member's
// model and transform, in order), at most a few a frame; a cell not yet
// rebuilt draws its pieces one by one exactly as before. A mirrored piece
// (drawn both-sided) carries its triangles both ways round. The depth that
// comes out is the same depth: the same triangles, the world transform done
// before the light's matrix instead of folded into it.

namespace granadad::render3d {

using namespace rl;

namespace {

constexpr float kShadowCell = 16.0F;
constexpr std::size_t kBatchVertexCap = 65535;  // 16-bit indices (rlgl's)
constexpr int kCellBuildsPerFrame = 4;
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
    cell.built = false;
}

void Backend::Impl::releaseShadowCells() {
    for (auto& [key, cell] : shadowCells) {
        (void)key;
        releaseShadowCell(cell);
    }
    shadowCells.clear();
}

bool Backend::Impl::buildShadowCell(ShadowCell& cell, const SceneDescription& sc,
                                    const std::pair<std::int64_t, std::uint32_t>* group, std::size_t count) {
    releaseShadowCell(cell);
    const int location = depth.locs != nullptr ? depth.locs[SHADER_LOC_VERTEX_POSITION] : -1;
    if (location < 0) {
        return false;
    }
    shadowVerts.clear();
    shadowIndices.clear();
    cell.members.resize(count);
    const auto flush = [&]() {
        if (shadowIndices.empty()) {
            shadowVerts.clear();
            return;
        }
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
    for (std::size_t k = 0; k < count; ++k) {
        const StaticInstance& piece = sc.statics[group[k].second];
        const PreparedStatic* prep = preparedOf(piece);
        ShadowMember& member = cell.members[k];
        member = ShadowMember{};
        if (prep == nullptr || prep->model == nullptr || !prep->model->loaded) {
            continue;  // nothing to cast (drawStaticCaster would draw nothing)
        }
        const StaticModel& model = *prep->model;
        const bool mirrored = piece.scale.x * piece.scale.y * piece.scale.z < 0.0F;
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
            member.batch = -1;  // drawn on its own, as it always was
            continue;
        }
        if (shadowVerts.size() / 3 + vertices > kBatchVertexCap) {
            flush();
        }
        member.batch = static_cast<int>(cell.batches.size());
        member.firstIndex = static_cast<int>(shadowIndices.size());
        const Matrix& full = prep->full;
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
                if (mirrored) {
                    shadowIndices.push_back(a);
                    shadowIndices.push_back(d);
                    shadowIndices.push_back(b);
                }
            }
        }
        member.indexCount = static_cast<int>(shadowIndices.size()) - member.firstIndex;
    }
    flush();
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
    int builds = 0;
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
        std::uint64_t signature = 0x6772616E61646164ULL;
        for (std::size_t k = 0; k < count; ++k) {
            const StaticInstance& piece = sc.statics[group[k].second];
            const PreparedStatic* prep = preparedOf(piece);
            const bool mirrored = piece.scale.x * piece.scale.y * piece.scale.z < 0.0F;
            signature = prep != nullptr ? memberHash(signature, prep->model, prep->full, mirrored)
                                        : mixIn(signature, 0xFFFFFFFFULL);
        }
        ShadowCell& cell = shadowCells[group[0].first];
        cell.lastFrame = shadowFrame;
        if (!cell.built || cell.signature != signature || cell.members.size() != count) {
            cell.built = false;
            if (builds < kCellBuildsPerFrame && buildShadowCell(cell, sc, group, count)) {
                ++builds;
                cell.signature = signature;
            }
        }
        if (!cell.built) {
            // Not (yet) on the card: one by one, exactly as before.
            for (std::size_t k = 0; k < count; ++k) {
                const StaticInstance& piece = sc.statics[group[k].second];
                if (reaches(piece)) {
                    drawStaticCaster(piece, sc);
                }
            }
            continue;
        }
        // The runs: consecutive members that pass, in the same batch.
        int runBatch = -1;
        int runFirst = 0;
        int runCount = 0;
        const auto flushRun = [&]() {
            if (runCount <= 0) {
                return;
            }
            const ShadowBatch& batch = cell.batches[static_cast<std::size_t>(runBatch)];
            rlEnableShader(depth.id);
            rlSetUniformMatrix(depth.locs[SHADER_LOC_MATRIX_MVP], viewProjection);
            (void)rlEnableVertexArray(batch.vao);
            rlDrawVertexArrayElements(runFirst, runCount, nullptr);
            rlDisableVertexArray();
            leanOpen = true;  // endLean() takes the program down with the rest
            runCount = 0;
        };
        for (std::size_t k = 0; k < count; ++k) {
            const StaticInstance& piece = sc.statics[group[k].second];
            const ShadowMember& member = cell.members[k];
            if (!reaches(piece)) {
                continue;
            }
            const PreparedStatic* prep = preparedOf(piece);
            if (prep == nullptr || prep->model == nullptr) {
                continue;
            }
            if (member.batch < 0) {
                flushRun();
                drawStaticCaster(piece, sc);
                continue;
            }
            if (member.indexCount <= 0 ||
                (frustumLive && !sphereInFrustum(frustumNow, prep->centre, prep->radius))) {
                continue;
            }
            if (runCount > 0 && runBatch == member.batch && runFirst + runCount == member.firstIndex) {
                runCount += member.indexCount;
                continue;
            }
            flushRun();
            runBatch = member.batch;
            runFirst = member.firstIndex;
            runCount = member.indexCount;
        }
        flushRun();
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
