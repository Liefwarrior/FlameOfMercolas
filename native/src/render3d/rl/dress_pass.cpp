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
    const int waist = boneNamed(model, "Spine_01");  // CLIMAX: the weight shift leans from here
    if (shoulder[0] < 0 || shoulder[1] < 0) {
        return false;
    }
    // Which bones each turn moves, worked out once.
    const auto ucount = static_cast<std::size_t>(count);
    std::vector<std::uint8_t> arm(ucount * 2, 0);
    std::vector<std::uint8_t> forearm(ucount * 2, 0);
    std::vector<std::uint8_t> upper(ucount, 0);
    std::vector<std::uint8_t> trunk(ucount, 0);
    for (int b = 0; b < count; ++b) {
        const auto ub = static_cast<std::size_t>(b);
        for (std::size_t side = 0; side < 2; ++side) {
            arm[side * ucount + ub] = hangsFrom(model, b, shoulder[side]) ? 1 : 0;
            forearm[side * ucount + ub] = elbow[side] >= 0 && hangsFrom(model, b, elbow[side]) ? 1 : 0;
        }
        upper[ub] = chest >= 0 && b != chest && hangsFrom(model, b, chest) ? 1 : 0;
        trunk[ub] = waist >= 0 && b != waist && hangsFrom(model, b, waist) ? 1 : 0;
    }
    // CLIMAX: twice as long -- two breaths and one shift of the weight a
    // loop, so the stand isn't a metronome.
    constexpr int kFrames = 240;
    constexpr float kTau = 6.28318530717958647692F;
    rig.standPoses.resize(ucount * kFrames);
    rig.standFrames.resize(kFrames);
    for (int f = 0; f < kFrames; ++f) {
        Transform* pose = rig.standPoses.data() + static_cast<std::size_t>(f) * ucount;
        rig.standFrames[static_cast<std::size_t>(f)] = pose;
        for (int b = 0; b < count; ++b) {
            pose[b] = model.skeleton.bindPose[b];
        }
        const float breath = std::sin(2.0F * kTau * static_cast<float>(f) / kFrames);
        const float sway = std::sin(kTau * static_cast<float>(f) / kFrames);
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
            // CLIMAX (round 2): all the way down -- 1.30 left the T a stiff
            // A, arms a hand's width off the hips. Down to the seam of the
            // trousers, the hands a touch in front.
            const float sign = side == 0 ? -1.0F : 1.0F;
            const float down = 1.47F + 0.012F * breath + 0.02F * sign * sway;
            const Quaternion lower = QuaternionMultiply(QuaternionFromAxisAngle(Vector3{1.0F, 0.0F, 0.0F}, -0.16F),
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
        // The weight shift: the trunk leans a degree or so over one hip and
        // back, the arms riding it, the legs planted.
        if (waist >= 0) {
            const Quaternion lean = QuaternionFromAxisAngle(Vector3{0.0F, 0.0F, 1.0F}, 0.022F * sway);
            const Vector3 at = pose[waist].translation;
            for (int b = 0; b < count; ++b) {
                if (trunk[static_cast<std::size_t>(b)] != 0U) {
                    rotateAbout(pose[b], at, lean);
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
    return dressSkinFrom(rig, key, buildDressLayer(layer, cloth));
}

RigModel::DressSkin& Backend::Impl::dressSkinFrom(RigModel& rig, std::uint32_t key, const DressLayerMesh& built) {
    if (rig.dressBones.empty()) {
        for (const std::string_view name : kDressBoneNames) {
            rig.dressBones.push_back(boneNamed(rig.model, name));
        }
    }
    RigModel::DressSkin& skin = rig.dressSkins[key];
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
    // PERF3: what castFor poses it from, for the shadow map's far bodies.
    skin.castPositions = built.positions;
    skin.castBones = std::move(indices);
    skin.castWeights = std::move(weights);
    return skin;
}

void Backend::Impl::drawDressLayers(RigModel& rig, const ActorDress& dress, const Matrix& full, const Rgba8& tint,
                                    const Matrix* bones, bool onGpu, SceneStats& stats) {
    if (dress.layers == 0U || bones == nullptr) {
        return;  // CLIMAX (V5): the head's pieces draw in drawDressHead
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

// --- CLIMAX (V5): THE HEAD ---------------------------------------------------

namespace {

/// The first bone whose name starts with `prefix`, -1 none.
[[nodiscard]] int boneStarting(const Model& model, std::string_view prefix) {
    for (int b = 0; b < model.skeleton.boneCount; ++b) {
        const std::string_view have(model.skeleton.bones[b].name);
        if (have.size() >= prefix.size() && have.substr(0, prefix.size()) == prefix) {
            return b;
        }
    }
    return -1;
}

/// Every triangle of `source` whose three corners hang (by their heaviest
/// weight) off `bone`, as a dress mesh on the Head slot, coloured by
/// `shade` at each vertex's height. Positions are the source's bind pose:
/// the licensed people share the head's bind, so they sit on any skull.
[[nodiscard]] DressLayerMesh liftAttachment(const Model& source, int bone, const ActorDress& dress, bool beard) {
    DressLayerMesh out;
    for (int m = 0; m < source.meshCount; ++m) {
        const Mesh& mesh = source.meshes[m];
        if (mesh.vertices == nullptr || mesh.boneIndices == nullptr || mesh.boneWeights == nullptr) {
            continue;
        }
        const auto n = static_cast<std::size_t>(mesh.vertexCount);
        std::vector<int> remap(n, -1);
        for (std::size_t v = 0; v < n; ++v) {
            float best = 0.0F;
            int heaviest = -1;
            for (std::size_t k = 0; k < 4; ++k) {
                if (mesh.boneWeights[v * 4 + k] > best) {
                    best = mesh.boneWeights[v * 4 + k];
                    heaviest = mesh.boneIndices[v * 4 + k];
                }
            }
            if (heaviest != bone || out.vertexCount() >= 65535U) {
                continue;
            }
            remap[v] = static_cast<int>(out.vertexCount());
            const float y = mesh.vertices[v * 3 + 1];
            out.positions.insert(out.positions.end(), {mesh.vertices[v * 3], y, mesh.vertices[v * 3 + 2]});
            if (mesh.normals != nullptr) {
                out.normals.insert(out.normals.end(),
                                   {mesh.normals[v * 3], mesh.normals[v * 3 + 1], mesh.normals[v * 3 + 2]});
            } else {
                out.normals.insert(out.normals.end(), {0.0F, 1.0F, 0.0F});
            }
            const Rgba8 c = dressHairShade(dress, y, beard);
            out.colours.insert(out.colours.end(), {c.r, c.g, c.b, 255});
            out.bones.insert(out.bones.end(), {3, 3, 3, 3});  // kDressBoneNames[3] == "Head"
            out.weights.insert(out.weights.end(), {1.0F, 0.0F, 0.0F, 0.0F});
        }
        const auto corner = [&](std::size_t i) -> int {
            const std::size_t v = mesh.indices != nullptr ? static_cast<std::size_t>(mesh.indices[i]) : i;
            return v < n ? remap[v] : -1;
        };
        const std::size_t corners = static_cast<std::size_t>(mesh.triangleCount) * 3;
        for (std::size_t i = 0; i + 2 < corners; i += 3) {
            const int a = corner(i);
            const int b = corner(i + 1);
            const int c = corner(i + 2);
            if (a < 0 || b < 0 || c < 0) {
                continue;
            }
            out.indices.insert(out.indices.end(), {static_cast<std::uint16_t>(a), static_cast<std::uint16_t>(b),
                                                   static_cast<std::uint16_t>(c)});
        }
    }
    return out;
}

}  // namespace

std::uint64_t Backend::Impl::dressHideMask(RigModel& rig, std::string_view rigFile, std::uint32_t dressKey) {
    auto found = rig.hideMasks.find(dressKey);
    if (found != rig.hideMasks.end()) {
        return found->second;
    }
    std::uint64_t mask = 0;
    for (const std::string_view prefix : dressHiddenAttachments(rigFile, ActorDress::fromKey(dressKey))) {
        const int bone = boneStarting(rig.model, prefix);
        if (bone >= 0 && bone < 64) {
            mask |= std::uint64_t{1} << static_cast<unsigned>(bone);
        }
    }
    rig.hideMasks.emplace(dressKey, mask);
    return mask;
}

void Backend::Impl::drawDressHead(RigModel& rig, std::string_view rigFile, const ActorDress& dress,
                                  const Matrix& full, const Rgba8& tint, SceneStats& stats) {
    const auto drawSkin = [&](RigModel::DressSkin& skin) {
        if (!skin.ready || !skin.gpu) {
            return;
        }
        // PERF3: a far body's piece into the shadow map, posed once.
        if (castPose != nullptr && depthOverride != nullptr &&
            skin.castPositions.size() == static_cast<std::size_t>(skin.mesh.vertexCount) * 3) {
            if (const Mesh* cast = castFor(skin.mesh, skin.castPositions.data(), skin.castBones.data(),
                                           skin.castWeights.data(), *castPose)) {
                const Shader keep = material.shader;
                material.shader = depth;
                drawMeshLean(*cast, material, full);
                material.shader = keep;
                return;
            }
        }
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
    };
    // CLIMAX (round 2): the brow and the eyes, on the heads measured for them.
    if (const float faceZ = dressFaceDepth(rigFile); faceZ > 0.0F && depthOverride == nullptr) {
        Rgba8 brow{58, 42, 30, 255};
        if (dress.hair != 0U) {
            const Rgba8 h = dressHairColour(dress.hair);  // the hair a shade down: brows read darker
            brow = Rgba8{static_cast<std::uint8_t>(h.r * 5U / 8U), static_cast<std::uint8_t>(h.g * 5U / 8U),
                         static_cast<std::uint8_t>(h.b * 5U / 8U), 255};
        }
        const std::uint32_t irisKey = dress.key();
        const Rgba8 iris = dressIrisColour(irisKey);
        const std::uint32_t key = 0x30U << 24U | (static_cast<std::uint32_t>(brow.r >> 3U) << 15U) |
                                  (static_cast<std::uint32_t>(brow.g >> 3U) << 10U) |
                                  (static_cast<std::uint32_t>(brow.b >> 3U) << 5U) | ((irisKey * 2654435761U) >> 29U);
        auto found = rig.dressSkins.find(key);
        RigModel::DressSkin& skin =
            found != rig.dressSkins.end() ? found->second : dressSkinFrom(rig, key, buildDressFace(brow, iris, faceZ));
        drawSkin(skin);
    }
    if (dress.hat == 0U && dress.cut <= 1U && dress.beard <= 1U) {
        return;
    }
    // The hat, in the coat's cloth taken down for felt and wool (the cap
    // stays black, the scarf takes the under's colour).
    if (dress.hat != 0U && dress.hat < kDressHatCount) {
        Rgba8 cloth{0, 0, 0, 0};
        const auto hat = static_cast<DressHat>(dress.hat);
        if (hat == DressHat::Hood && dress.coat != 0U) {
            const Rgba8 c = dressCoatColour(dress.coat);
            cloth = Rgba8{static_cast<std::uint8_t>(c.r * 4U / 5U), static_cast<std::uint8_t>(c.g * 4U / 5U),
                          static_cast<std::uint8_t>(c.b * 4U / 5U), 255};
        } else if (hat == DressHat::Scarf && dress.coat != 0U) {
            cloth = dressCoatColour(dress.coat);  // her dress's dye, a shade down (buildDressHat)
        } else if (hat == DressHat::Felt && dress.legs != 0U) {
            cloth = dressLegColour(dress.legs);
        }
        const std::uint32_t key = (0x10U + dress.hat) << 24U | static_cast<std::uint32_t>(cloth.r) << 16U |
                                  static_cast<std::uint32_t>(cloth.g) << 8U | cloth.b;
        auto found = rig.dressSkins.find(key);
        RigModel::DressSkin& skin =
            found != rig.dressSkins.end() ? found->second : dressSkinFrom(rig, key, buildDressHat(hat, cloth));
        drawSkin(skin);
    }
    // Another rig's hair or beard, hung off this skull.
    const std::vector<DressTransplant> lifts = dressTransplants(rigFile, dress);
    for (std::size_t i = 0; i < lifts.size(); ++i) {
        const DressTransplant& lift = lifts[i];
        const bool beard = lift.bone.find("Beard") != std::string_view::npos ||
                           lift.bone.find("Chops") != std::string_view::npos;
        std::uint32_t kind = 0;
        if (lift.bone.find("Hair_08") != std::string_view::npos) {
            kind = 1;
        } else if (lift.bone.find("Beard") != std::string_view::npos) {
            kind = 2;
        } else if (lift.bone.find("Chops") != std::string_view::npos) {
            kind = 3;
        }
        const std::uint32_t key = (0x20U + kind) << 24U | dress.hair;
        auto found = rig.dressSkins.find(key);
        if (found == rig.dressSkins.end()) {
            const RigModel* source = nullptr;
            const auto from = rigs.find(std::string(lift.rigFile));
            // The source rig as the street loaded it (the crowd wears both
            // the cuts' rigs, so they're in before any body draws).
            if (from != rigs.end() && from->second != nullptr && from->second->loaded) {
                source = from->second.get();
            }
            DressLayerMesh built;
            if (source != nullptr && source->loaded) {
                const int bone = boneStarting(source->model, lift.bone);
                if (bone >= 0) {
                    built = liftAttachment(source->model, bone, dress, beard);
                }
            }
            found = rig.dressSkins.find(key);
            if (found == rig.dressSkins.end()) {
                RigModel::DressSkin& made = dressSkinFrom(rig, key, built);
                drawSkin(made);
                continue;
            }
        }
        drawSkin(found->second);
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
