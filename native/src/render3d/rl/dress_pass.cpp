// R3-BODIES: THE DRESS IN THE ADAPTER (actor_dress.hpp says what a dress
// is). Three things, all on the licensed rigs only:
//
//   1. THE STANDING IDLE. Every export's clip 0 is a fighter's crouch; a
//      street of idlers stood in it. This builds a standing clip per rig from
//      its own bind pose -- arms down at the sides, a touch forward, elbows
//      soft, a slow breath -- and drawActor plays it wherever clip 0 would
//      have played (the idle, the talk, the far rest pose).
//   2. THE DYES. The scene shader swaps a dress's palette swatches for its
//      colours (dyeCount / dyeFrom / dyeTo), set for one body's draw and
//      cleared after it. The arrays are built once per (rig file, dress).
//   3. THE LAYERS. A garment mesh per (layer, cloth), uploaded once, skinned
//      on the CPU by the body's own bone matrices (the pose raylib just put
//      on the model) and drawn with the body's matrix.

#include "internal.hpp"

namespace granadad::render3d {

using namespace rl;

namespace {

/// The bone named `name` in the rig, or the FantasyHero export's suffixed
/// twin of it ("Shoulder_R 1"); -1 when neither is there.
[[nodiscard]] int boneNamed(const Model& model, std::string_view name) {
    for (int b = 0; b < model.skeleton.boneCount; ++b) {
        const std::string_view have(model.skeleton.bones[b].name);
        if (have == name || (have.size() > name.size() && have.substr(0, name.size()) == name &&
                             have[name.size()] == ' ')) {
            return b;
        }
    }
    return -1;
}

/// True when `bone` is `root` or hangs from it.
[[nodiscard]] bool hangsFrom(const Model& model, int bone, int root) {
    int at = bone;
    for (int guard = 0; at >= 0 && guard < 256; ++guard) {
        if (at == root) {
            return true;
        }
        at = model.skeleton.bones[at].parent;
    }
    return false;
}

void rotateAbout(Transform& t, const Vector3& pivot, const Quaternion& r) {
    t.translation = Vector3Add(pivot, Vector3RotateByQuaternion(Vector3Subtract(t.translation, pivot), r));
    t.rotation = QuaternionNormalize(QuaternionMultiply(r, t.rotation));
}

[[nodiscard]] std::uint64_t dyeSetKey(std::string_view file, std::uint32_t dressKey) noexcept {
    std::uint32_t h = 2166136261U;
    for (const char c : file) {
        h = (h ^ static_cast<std::uint8_t>(c)) * 16777619U;
    }
    return static_cast<std::uint64_t>(h) << 32U | dressKey;
}

}  // namespace

bool Backend::Impl::ensureStandIdle(RigModel& rig) {
    if (rig.standTried) {
        return rig.stand.keyframeCount > 0;
    }
    rig.standTried = true;
    const Model& model = rig.model;
    const int count = model.skeleton.boneCount;
    if (count <= 0 || model.skeleton.bones == nullptr || model.skeleton.bindPose == nullptr) {
        return false;
    }
    const int shoulder[2] = {boneNamed(model, "Shoulder_L"), boneNamed(model, "Shoulder_R")};
    const int elbow[2] = {boneNamed(model, "Elbow_L"), boneNamed(model, "Elbow_R")};
    const int pad[2] = {boneNamed(model, "Shoulder_Attachment_L"), boneNamed(model, "Shoulder_Attachment_R")};
    const int chest = boneNamed(model, "Spine_03");
    if (shoulder[0] < 0 || shoulder[1] < 0) {
        return false;
    }
    // Which bones each turn moves, worked out once.
    const auto ucount = static_cast<std::size_t>(count);
    std::vector<std::uint8_t> arm(ucount * 2, 0);
    std::vector<std::uint8_t> forearm(ucount * 2, 0);
    std::vector<std::uint8_t> upper(ucount, 0);
    for (int b = 0; b < count; ++b) {
        const auto ub = static_cast<std::size_t>(b);
        for (std::size_t side = 0; side < 2; ++side) {
            arm[side * ucount + ub] = hangsFrom(model, b, shoulder[side]) ? 1 : 0;
            forearm[side * ucount + ub] = elbow[side] >= 0 && hangsFrom(model, b, elbow[side]) ? 1 : 0;
        }
        upper[ub] = chest >= 0 && b != chest && hangsFrom(model, b, chest) ? 1 : 0;
    }
    constexpr int kFrames = 120;
    constexpr float kTau = 6.28318530717958647692F;
    rig.standPoses.resize(ucount * kFrames);
    rig.standFrames.resize(kFrames);
    for (int f = 0; f < kFrames; ++f) {
        Transform* pose = rig.standPoses.data() + static_cast<std::size_t>(f) * ucount;
        rig.standFrames[static_cast<std::size_t>(f)] = pose;
        for (int b = 0; b < count; ++b) {
            pose[b] = model.skeleton.bindPose[b];
        }
        const float breath = std::sin(kTau * static_cast<float>(f) / kFrames);
        // The breath: the shoulders and everything on them rise a few
        // millimetres and settle.
        for (int b = 0; b < count; ++b) {
            if (upper[static_cast<std::size_t>(b)] != 0U) {
                pose[b].translation.y += 0.004F * (breath + 1.0F);
            }
        }
        for (std::size_t side = 0; side < 2; ++side) {
            // Down from the T: about the body's forward axis, the left arm
            // (+x) one way and the right the other, then a touch forward.
            const float down = 1.30F + 0.018F * breath;
            const float sign = side == 0 ? -1.0F : 1.0F;
            const Quaternion lower = QuaternionMultiply(QuaternionFromAxisAngle(Vector3{1.0F, 0.0F, 0.0F}, -0.12F),
                                                        QuaternionFromAxisAngle(Vector3{0.0F, 0.0F, 1.0F}, sign * down));
            const Vector3 pivot = pose[shoulder[side]].translation;
            for (int b = 0; b < count; ++b) {
                if (arm[side * ucount + static_cast<std::size_t>(b)] != 0U) {
                    rotateAbout(pose[b], pivot, lower);
                }
            }
            // A pauldron, where the export has one, goes half way: it sits
            // on the deltoid, not out in the air where the T left it.
            if (pad[side] >= 0 && arm[side * ucount + static_cast<std::size_t>(pad[side])] == 0U) {
                const Quaternion half = QuaternionSlerp(QuaternionIdentity(), lower, 0.5F);
                for (int b = 0; b < count; ++b) {
                    if (hangsFrom(model, b, pad[side])) {
                        rotateAbout(pose[b], pivot, half);
                    }
                }
            }
            // The elbow soft, the forearm a little forward of the thigh.
            if (elbow[side] >= 0) {
                const Quaternion bend =
                    QuaternionFromAxisAngle(Vector3{1.0F, 0.0F, 0.0F}, -0.26F - 0.02F * breath);
                const Vector3 at = pose[elbow[side]].translation;
                for (int b = 0; b < count; ++b) {
                    if (forearm[side * ucount + static_cast<std::size_t>(b)] != 0U) {
                        rotateAbout(pose[b], at, bend);
                    }
                }
            }
        }
    }
    rig.stand = ModelAnimation{};
    std::snprintf(rig.stand.name, sizeof(rig.stand.name), "%s", "stand");
    rig.stand.boneCount = count;
    rig.stand.keyframeCount = kFrames;
    rig.stand.keyframePoses = rig.standFrames.data();
    return true;
}

void Backend::Impl::applyDressDyes(std::string_view rigFile, std::uint32_t dressKey, bool on, bool skinned) {
    // WAVE 3: the scene shader's swaps, or the skin shader's (lane P's GPU
    // crowd draws through skinScene, which shares the scene's fragment stage).
    Shader& target = skinned ? skinScene : scene;
    const int countLoc = skinned ? skinSceneDyeCount : sceneDyeCount;
    const int fromLoc = skinned ? skinSceneDyeFrom : sceneDyeFrom;
    const int toLoc = skinned ? skinSceneDyeTo : sceneDyeTo;
    if (target.id == 0 || countLoc < 0) {
        return;
    }
    int count = 0;
    if (on) {
        const std::uint64_t key = dyeSetKey(rigFile, dressKey);
        auto found = dressDyeSets.find(key);
        if (found == dressDyeSets.end()) {
            DressDyeSet set;
            const std::vector<DressDye> dyes = dressDyes(rigFile, ActorDress::fromKey(dressKey));
            set.count = static_cast<int>(dyes.size());
            for (const DressDye& dye : dyes) {
                set.from.insert(set.from.end(), {static_cast<float>(dye.from.r) / 255.0F,
                                                 static_cast<float>(dye.from.g) / 255.0F,
                                                 static_cast<float>(dye.from.b) / 255.0F});
                set.to.insert(set.to.end(), {static_cast<float>(dye.to.r) / 255.0F,
                                             static_cast<float>(dye.to.g) / 255.0F,
                                             static_cast<float>(dye.to.b) / 255.0F});
            }
            found = dressDyeSets.emplace(key, std::move(set)).first;
        }
        const DressDyeSet& set = found->second;
        count = set.count;
        if (count > 0) {
            SetShaderValueV(target, fromLoc, set.from.data(), SHADER_UNIFORM_VEC3, count);
            SetShaderValueV(target, toLoc, set.to.data(), SHADER_UNIFORM_VEC3, count);
        }
    }
    SetShaderValue(target, countLoc, &count, SHADER_UNIFORM_INT);
}

RigModel::DressSkin& Backend::Impl::dressSkinOf(RigModel& rig, DressLayer layer, const Rgba8& cloth,
                                               std::uint32_t key) {
    auto found = rig.dressSkins.find(key);
    if (found != rig.dressSkins.end()) {
        return found->second;
    }
    RigModel::DressSkin& skin = rig.dressSkins[key];
    const DressLayerMesh built = buildDressLayer(layer, cloth);
    const std::size_t count = built.vertexCount();
    if (count == 0 || built.indices.empty()) {
        return skin;
    }
    // Each vertex's slots onto this skeleton, the weights of bones the rig
    // lacks dropped and the rest made whole again -- what the CPU skin below
    // does per frame (it divides by the total), done once. A vertex left
    // with nothing to hang from can't go to the GPU: the layer stays CPU.
    std::vector<unsigned char> indices(count * 4, 0);
    std::vector<float> weights(count * 4, 0.0F);
    bool whole = true;
    for (std::size_t v = 0; v < count && whole; ++v) {
        float total = 0.0F;
        for (std::size_t k = 0; k < 4; ++k) {
            const float w = built.weights[v * 4 + k];
            const std::uint8_t slot = built.bones[v * 4 + k];
            const int bone = slot < rig.dressBones.size() ? rig.dressBones[slot] : -1;
            if (w <= 0.0F || bone < 0 || bone >= rig.model.skeleton.boneCount || bone >= kSkinMaxBones) {
                continue;
            }
            indices[v * 4 + k] = static_cast<unsigned char>(bone);
            weights[v * 4 + k] = w;
            total += w;
        }
        if (total <= 0.0F) {
            whole = false;
            break;
        }
        for (std::size_t k = 0; k < 4; ++k) {
            weights[v * 4 + k] /= total;
        }
    }
    MeshData data;
    data.positions = built.positions;
    data.normals = built.normals;
    data.colours = built.colours;
    data.indices = built.indices;
    if (!whole) {
        data.bones = built.bones;  // non-empty: the dynamic buffer the CPU skin rewrites
    }
    skin.mesh = uploadMesh(data);
    skin.ready = true;
    if (!whole) {
        return skin;
    }
    (void)rlEnableVertexArray(skin.mesh.vaoId);
    const unsigned int ids = rlLoadVertexBuffer(indices.data(), static_cast<int>(count * 4), false);
    rlSetVertexAttribute(RL_DEFAULT_SHADER_ATTRIB_LOCATION_BONEINDICES, 4, RL_UNSIGNED_BYTE, false, 0, 0);
    rlEnableVertexAttribute(RL_DEFAULT_SHADER_ATTRIB_LOCATION_BONEINDICES);
    const unsigned int ws =
        rlLoadVertexBuffer(weights.data(), static_cast<int>(count * 4 * sizeof(float)), false);
    rlSetVertexAttribute(RL_DEFAULT_SHADER_ATTRIB_LOCATION_BONEWEIGHTS, 4, RL_FLOAT, false, 0, 0);
    rlEnableVertexAttribute(RL_DEFAULT_SHADER_ATTRIB_LOCATION_BONEWEIGHTS);
    rlDisableVertexArray();
    rlDisableVertexBuffer();
    skin.vbos = {ids, ws};
    skin.gpu = true;
    return skin;
}

void Backend::Impl::drawDressLayers(RigModel& rig, const ActorDress& dress, const Matrix& full, const Rgba8& tint,
                                    const Matrix* bones, bool onGpu, SceneStats& stats) {
    if (dress.layers == 0U || bones == nullptr) {
        return;
    }
    if (rig.dressBones.empty()) {
        for (const std::string_view name : kDressBoneNames) {
            rig.dressBones.push_back(boneNamed(rig.model, name));
        }
    }
    for (const DressLayer layer : {DressLayer::LongCoat, DressLayer::Apron, DressLayer::WoolCap}) {
        if (!dress.has(layer)) {
            continue;
        }
        // The long coat in the dress's coat colour; the cap knitted from
        // the same wool a shade down; the apron its own leather.
        Rgba8 cloth{0, 0, 0, 0};
        if (dress.coat != 0U && layer != DressLayer::Apron) {
            cloth = dressCoatColour(dress.coat);
            if (layer == DressLayer::WoolCap) {
                cloth = Rgba8{static_cast<std::uint8_t>(cloth.r * 3U / 4U), static_cast<std::uint8_t>(cloth.g * 3U / 4U),
                              static_cast<std::uint8_t>(cloth.b * 3U / 4U), 255};
            }
        }
        const std::uint32_t key = static_cast<std::uint32_t>(layer) << 24U |
                                  static_cast<std::uint32_t>(cloth.r) << 16U |
                                  static_cast<std::uint32_t>(cloth.g) << 8U | cloth.b;
        // WAVE 3 (LANE P): on the GPU skin path the layer is skinned by the
        // skin shader the body was just drawn with -- its bone uniforms are
        // this pose's -- one draw, nothing re-uploaded.
        if (onGpu) {
            RigModel::DressSkin& skin = dressSkinOf(rig, layer, cloth, key);
            if (skin.ready && skin.gpu) {
                Material wearing = material;
                wearing.shader = depthOverride != nullptr ? skinDepth : skinScene;
                wearing.maps[MATERIAL_MAP_DIFFUSE].color = colourOf(tint);
                wearing.maps[MATERIAL_MAP_DIFFUSE].texture = defaultTexture;
                if (depthOverride == nullptr && skinSceneAtlasCell >= 0) {
                    const float cell[2] = {0.0F, 0.0F};
                    SetShaderValue(skinScene, skinSceneAtlasCell, cell, SHADER_UNIFORM_VEC2);
                }
                drawMeshLean(skin.mesh, wearing, full);
                if (depthOverride == nullptr) {
                    ++stats.instancesDrawn;
                    stats.trianglesDrawn += static_cast<std::size_t>(skin.mesh.triangleCount);
                }
                continue;
            }
        }
        auto found = dressLayers.find(key);
        if (found == dressLayers.end()) {
            auto gpu = std::make_unique<DressLayerGpu>();
            DressLayerMesh built = buildDressLayer(layer, cloth);
            if (built.vertexCount() > 0 && !built.indices.empty()) {
                MeshData data;
                data.positions = built.positions;
                data.normals = built.normals;
                data.colours = built.colours;
                data.indices = built.indices;
                data.bones = built.bones;  // non-empty: a dynamic buffer
                gpu->mesh = uploadMesh(data);
                gpu->ready = true;
                gpu->restPositions = std::move(built.positions);
                gpu->restNormals = std::move(built.normals);
                gpu->bones = std::move(built.bones);
                gpu->weights = std::move(built.weights);
            }
            found = dressLayers.emplace(key, std::move(gpu)).first;
        }
        DressLayerGpu& gpu = *found->second;
        if (!gpu.ready) {
            continue;
        }
        // Skinned by the body's pose: each vertex by its bones' matrices
        // (bind pose to the pose now), weighted.
        const std::size_t count = gpu.restPositions.size() / 3;
        skinPositions.resize(count * 3);
        skinNormals.resize(count * 3);
        for (std::size_t v = 0; v < count; ++v) {
            const float px = gpu.restPositions[v * 3];
            const float py = gpu.restPositions[v * 3 + 1];
            const float pz = gpu.restPositions[v * 3 + 2];
            const float nx = gpu.restNormals[v * 3];
            const float ny = gpu.restNormals[v * 3 + 1];
            const float nz = gpu.restNormals[v * 3 + 2];
            float ox = 0.0F;
            float oy = 0.0F;
            float oz = 0.0F;
            float qx = 0.0F;
            float qy = 0.0F;
            float qz = 0.0F;
            float total = 0.0F;
            for (std::size_t k = 0; k < 4; ++k) {
                const float w = gpu.weights[v * 4 + k];
                const std::uint8_t slot = gpu.bones[v * 4 + k];
                const int bone = slot < rig.dressBones.size() ? rig.dressBones[slot] : -1;
                if (w <= 0.0F || bone < 0 || bone >= rig.model.skeleton.boneCount) {
                    continue;
                }
                const Matrix& m = bones[bone];
                ox += w * (m.m0 * px + m.m4 * py + m.m8 * pz + m.m12);
                oy += w * (m.m1 * px + m.m5 * py + m.m9 * pz + m.m13);
                oz += w * (m.m2 * px + m.m6 * py + m.m10 * pz + m.m14);
                qx += w * (m.m0 * nx + m.m4 * ny + m.m8 * nz);
                qy += w * (m.m1 * nx + m.m5 * ny + m.m9 * nz);
                qz += w * (m.m2 * nx + m.m6 * ny + m.m10 * nz);
                total += w;
            }
            if (total <= 0.0F) {
                ox = px;
                oy = py;
                oz = pz;
                qx = nx;
                qy = ny;
                qz = nz;
            } else {
                ox /= total;
                oy /= total;
                oz /= total;
            }
            skinPositions[v * 3] = ox;
            skinPositions[v * 3 + 1] = oy;
            skinPositions[v * 3 + 2] = oz;
            const float len = std::max(1e-6F, std::sqrt(qx * qx + qy * qy + qz * qz));
            skinNormals[v * 3] = qx / len;
            skinNormals[v * 3 + 1] = qy / len;
            skinNormals[v * 3 + 2] = qz / len;
        }
        const int bytes = static_cast<int>(count * 3 * sizeof(float));
        UpdateMeshBuffer(gpu.mesh, 0, skinPositions.data(), bytes, 0);
        UpdateMeshBuffer(gpu.mesh, 2, skinNormals.data(), bytes, 0);
        if (depthOverride != nullptr) {
            const Shader keep = material.shader;
            material.shader = *depthOverride;
            DrawMesh(gpu.mesh, material, full);
            material.shader = keep;
            continue;
        }
        material.maps[MATERIAL_MAP_DIFFUSE].color = colourOf(tint);
        material.maps[MATERIAL_MAP_DIFFUSE].texture = defaultTexture;
        if (scene.id != 0 && sceneAtlasCell >= 0) {
            const float cell[2] = {0.0F, 0.0F};
            SetShaderValue(scene, sceneAtlasCell, cell, SHADER_UNIFORM_VEC2);
        }
        DrawMesh(gpu.mesh, material, full);
        ++stats.instancesDrawn;
        stats.trianglesDrawn += static_cast<std::size_t>(gpu.mesh.triangleCount);
    }
}

void Backend::Impl::releaseDress() {
    for (auto& [key, gpu] : dressLayers) {
        (void)key;
        if (gpu != nullptr && gpu->ready) {
            UnloadMesh(gpu->mesh);
        }
    }
    dressLayers.clear();
    dressDyeSets.clear();
}

}  // namespace granadad::render3d
