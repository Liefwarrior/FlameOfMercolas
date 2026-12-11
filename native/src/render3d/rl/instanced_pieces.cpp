#include "internal.hpp"

// PHASE 15+ (LANE P). THE PIECES, INSTANCED.
//
// The street's colour pass was three thousand draws of a few dozen meshes,
// each one the same mesh in the same paint as the last but for where it
// stands, how it is tinted and which lamps reach it -- and every one of those
// was a round of uniforms and a draw call on the CPU. Here a blended opaque
// mesh is queued instead (drawStaticMesh, while `instLive`), its per-piece
// values written to a row of the instance table: the very matrices
// drawMeshLean would have sent (mvp, model, normal -- made the same way, so
// the shader multiplies the same numbers), the four tints and their span, the
// mode, and the lights setDrawLights would have picked for it, as indices into
// the frame's light table. flushInstanced sorts the queue by mesh and paint
// (stably: a run keeps the description's order), sends the table, and draws
// each run as one instanced draw through the instanced blend shader
// (shaders.cpp), whose sums are the blend shader's own.
//
// Only the order of the opaque draws changes, and only between different
// meshes: the depth test keeps the nearest surface whatever came first.

namespace granadad::render3d {

using namespace rl;

namespace {

/// Two small integers in one float, exactly (both under 4096: 24 bits).
[[nodiscard]] float pairOf(int hi, int lo) noexcept {
    return static_cast<float>(hi * 4096 + lo);
}

void putMatrix(float* out, const Matrix& m) noexcept {
    // Column by column, as rlSetUniformMatrix sends it (MatrixToFloat).
    const float columns[16] = {m.m0, m.m1, m.m2,  m.m3,  m.m4,  m.m5,  m.m6,  m.m7,
                               m.m8, m.m9, m.m10, m.m11, m.m12, m.m13, m.m14, m.m15};
    std::copy(columns, columns + 16, out);
}

/// A float table (RGBA32F) of `width` x `height`, grown when it must be.
void sendTable(unsigned int& id, int& width, int& height, int needWidth, int needHeight, const float* data,
               int rows) {
    if (id == 0U || width != needWidth || height < needHeight) {
        if (id != 0U) {
            rlUnloadTexture(id);
        }
        width = needWidth;
        height = std::max(needHeight, height * 2);
        id = rlLoadTexture(nullptr, width, height, RL_PIXELFORMAT_UNCOMPRESSED_R32G32B32A32, 1);
    }
    if (rows > 0) {
        rlUpdateTexture(id, 0, 0, width, rows, RL_PIXELFORMAT_UNCOMPRESSED_R32G32B32A32, data);
    }
}

}  // namespace

bool Backend::Impl::beginInstanced() {
    ensureInstShader();
    instRecs.clear();
    instData.clear();
    ++instFrame;
    instNextOrder = 0;
    return blendInst.id != 0 && sceneNow != nullptr && sceneNow->lights.size() <= static_cast<std::size_t>(kInstLights);
}

void Backend::Impl::queueInstanced(StaticModel& model, int mesh, const Matrix& transform, const PieceTints& tints,
                                   bool mirrored, Color colour) {
    InstRec rec;
    rec.model = &model;
    if (model.instFrame != instFrame) {
        model.instFrame = instFrame;
        model.instOrder = instNextOrder++;
    }
    rec.order = model.instOrder;
    rec.mesh = mesh;
    rec.colour = static_cast<std::uint32_t>(colour.r) | (static_cast<std::uint32_t>(colour.g) << 8U) |
                 (static_cast<std::uint32_t>(colour.b) << 16U) | (static_cast<std::uint32_t>(colour.a) << 24U);
    rec.mirrored = mirrored;
    rec.at = static_cast<std::uint32_t>(instData.size());

    // The matrices drawMeshLean makes, made the same way.
    const Matrix matView = rlGetMatrixModelview();
    const Matrix matProjection = rlGetMatrixProjection();
    const Matrix matModel = MatrixMultiply(transform, rlGetMatrixTransform());
    const Matrix matModelView = MatrixMultiply(matModel, matView);
    float row[kInstFloats]{};
    putMatrix(row, MatrixMultiply(matModelView, matProjection));
    putMatrix(row + 16, matModel);
    putMatrix(row + 32, MatrixTranspose(MatrixInvert(matModel)));
    // The four tints' colours (their alpha is the shader's own 1.0)...
    const float tint[12] = {channelOf(tints.a.r), channelOf(tints.a.g), channelOf(tints.a.b),
                            channelOf(tints.b.r), channelOf(tints.b.g), channelOf(tints.b.b),
                            channelOf(tints.c.r), channelOf(tints.c.g), channelOf(tints.c.b),
                            channelOf(tints.d.r), channelOf(tints.d.g), channelOf(tints.d.b)};
    std::copy(tint, tint + 12, row + 48);
    // ...their span, as drawStaticMesh sends it...
    row[60] = tints.from;
    row[61] = tints.to > tints.from ? 1.0F / (tints.to - tints.from) : 0.0F;
    row[62] = tints.fromZ;
    row[63] = tints.toZ > tints.fromZ ? 1.0F / (tints.toZ - tints.fromZ) : 0.0F;
    // ...and the mode with the lights that reach the piece, picked over the
    // same box drawStaticMesh gives setDrawLights.
    const ScenePointLight* chosen[kMaxDrawLights]{};
    int count = 0;
    if (shadingNow.lightMix > 0.0F) {
        const Vec3 at{transform.m12, transform.m13, transform.m14};
        const float reach = 2.5F + 0.5F * std::max(tints.to - tints.from, tints.toZ - tints.fromZ);
        count = pickDrawLights(Vec3{at.x - reach, at.y - reach, at.z - reach},
                               Vec3{at.x + reach, at.y + reach, at.z + reach}, chosen);
    }
    int index[kMaxDrawLights]{};
    for (int i = 0; i < count; ++i) {
        index[i] = static_cast<int>(chosen[i] - sceneNow->lights.data());
    }
    row[64] = pairOf(static_cast<int>(tints.mode), count);
    for (int i = 0; i < 6; ++i) {
        row[65 + i] = pairOf(index[2 * i], index[2 * i + 1]);
    }
    instData.insert(instData.end(), row, row + kInstFloats);
    instRecs.push_back(rec);
}

void Backend::Impl::flushInstanced() {
    if (instRecs.empty() || blendInst.id == 0) {
        return;
    }
    std::stable_sort(instRecs.begin(), instRecs.end(), [](const InstRec& x, const InstRec& y) {
        return std::tie(x.order, x.mesh, x.mirrored, x.colour) < std::tie(y.order, y.mesh, y.mirrored, y.colour);
    });
    instSorted.resize(instRecs.size() * static_cast<std::size_t>(kInstFloats));
    for (std::size_t r = 0; r < instRecs.size(); ++r) {
        std::copy_n(instData.begin() + static_cast<std::ptrdiff_t>(instRecs[r].at), kInstFloats,
                    instSorted.begin() + static_cast<std::ptrdiff_t>(r * static_cast<std::size_t>(kInstFloats)));
    }
    const int rows = static_cast<int>(instRecs.size());
    sendTable(instTable, instTableWidth, instTableHeight, kInstFloats / 4, rows, instSorted.data(), rows);

    // The frame's whole light list in its table, in the order the picks
    // index it -- the very values setDrawLights writes -- sent only when it
    // changed (a lamp carried, the hour turned).
    const std::size_t n = std::max<std::size_t>(sceneNow->lights.size(), 1U);
    lightTableData.assign(n * 12U, 0.0F);
    for (std::size_t i = 0; i < sceneNow->lights.size(); ++i) {
        const ScenePointLight& light = sceneNow->lights[i];
        float* posR = &lightTableData[i * 4U];
        float* colPeak = &lightTableData[(n + i) * 4U];
        float* flick = &lightTableData[(2U * n + i) * 4U];
        posR[0] = light.position.x;
        posR[1] = light.position.y;
        posR[2] = light.position.z;
        posR[3] = light.radius;
        colPeak[0] = light.colour.x;
        colPeak[1] = light.colour.y;
        colPeak[2] = light.colour.z;
        colPeak[3] = light.peak;
        flick[0] = static_cast<float>(light.flicker % 6283U) * 0.001F;
        flick[1] = light.flicker != 0U ? light.flickerDepth : 0.0F;
    }
    if (lightTable == 0U || lightTableWidth != static_cast<int>(n) || lightTableSent != lightTableData) {
        int height = lightTable == 0U || lightTableWidth != static_cast<int>(n) ? 0 : 3;
        sendTable(lightTable, lightTableWidth, height, static_cast<int>(n), 3, lightTableData.data(), 3);
        lightTableSent = lightTableData;
    }

    const Shader& shader = blendInst;
    const int* locs = shader.locs;
    rlEnableShader(shader.id);
    leanOpen = true;
    rlActiveTextureSlot(kLightTableSlot);
    rlEnableTexture(lightTable);
    rlActiveTextureSlot(kInstTableSlot);
    rlEnableTexture(instTable);
    const int lightSlot = kLightTableSlot;
    const int instSlot = kInstTableSlot;
    rlSetUniform(blendInstLights, &lightSlot, SHADER_UNIFORM_INT, 1);
    rlSetUniform(blendInstRows, &instSlot, SHADER_UNIFORM_INT, 1);
    rlSetUniformMatrix(locs[SHADER_LOC_MATRIX_VIEW], rlGetMatrixModelview());

    std::size_t begin = 0;
    while (begin < instRecs.size()) {
        const InstRec& head = instRecs[begin];
        std::size_t end = begin + 1;
        while (end < instRecs.size() && instRecs[end].model == head.model && instRecs[end].mesh == head.mesh &&
               instRecs[end].mirrored == head.mirrored && instRecs[end].colour == head.colour) {
            ++end;
        }
        StaticModel& model = *head.model;
        const Mesh& mesh = model.model.meshes[head.mesh];
        const Material& material = model.model.materials[model.model.meshMaterial[head.mesh]];
        if (locs[SHADER_LOC_COLOR_DIFFUSE] != -1) {
            const float values[4] = {static_cast<float>(head.colour & 0xFFU) / 255.0F,
                                     static_cast<float>((head.colour >> 8U) & 0xFFU) / 255.0F,
                                     static_cast<float>((head.colour >> 16U) & 0xFFU) / 255.0F,
                                     static_cast<float>((head.colour >> 24U) & 0xFFU) / 255.0F};
            rlSetUniform(locs[SHADER_LOC_COLOR_DIFFUSE], values, SHADER_UNIFORM_VEC4, 1);
        }
        for (int i = 0; i < 12; ++i) {  // every material map, as drawMeshLean binds them
            if (material.maps[i].texture.id > 0) {
                rlActiveTextureSlot(i);
                if (i == MATERIAL_MAP_IRRADIANCE || i == MATERIAL_MAP_PREFILTER || i == MATERIAL_MAP_CUBEMAP) {
                    rlEnableTextureCubemap(material.maps[i].texture.id);
                } else {
                    rlEnableTexture(material.maps[i].texture.id);
                }
                rlSetUniform(locs[SHADER_LOC_MAP_DIFFUSE + i], &i, SHADER_UNIFORM_INT, 1);
                leanSlots |= 1U << static_cast<unsigned>(i);
            }
        }
        const int base = static_cast<int>(begin);
        rlSetUniform(blendInstBase, &base, SHADER_UNIFORM_INT, 1);
        if (head.mirrored) {
            rlDisableBackfaceCulling();
        }
        (void)rlEnableVertexArray(mesh.vaoId);
        const int instances = static_cast<int>(end - begin);
        if (mesh.indices != nullptr) {
            rlDrawVertexArrayElementsInstanced(0, mesh.triangleCount * 3, nullptr, instances);
        } else {
            rlDrawVertexArrayInstanced(0, mesh.vertexCount, instances);
        }
        rlDisableVertexArray();
        if (head.mirrored) {
            rlEnableBackfaceCulling();
        }
        begin = end;
    }
    rlActiveTextureSlot(kInstTableSlot);
    rlDisableTexture();
    rlActiveTextureSlot(kLightTableSlot);
    rlDisableTexture();
    rlActiveTextureSlot(0);
    instRecs.clear();
    instData.clear();
}

void Backend::Impl::releaseInstanced() {
    for (unsigned int* id : {&instTable, &lightTable}) {
        if (*id != 0U) {
            rlUnloadTexture(*id);
        }
        *id = 0U;
    }
    instTableWidth = 0;
    instTableHeight = 0;
    lightTableWidth = 0;
    lightTableSent.clear();
    if (blendInst.id != 0) {
        UnloadShader(blendInst);
    }
    blendInst = Shader{};
    instTried = false;
    instLive = false;
}

}  // namespace granadad::render3d
