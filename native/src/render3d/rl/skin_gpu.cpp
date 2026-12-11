#include "internal.hpp"

// PHASE 15+ (LANE P). THE CROWD, SKINNED ON THE GPU.
//
// Skinning the glb bodies on the CPU (rig_skin.cpp) was most of the people
// pass and a third of the shadow pass: every near body's every vertex summed
// through its bones and re-uploaded, once for the shadow map and again for
// the picture. Here the mesh keeps the bind pose it was loaded with, its
// bone indices and weights ride on two extra buffers of its own VAO, and the
// skin shaders (shaders.cpp) do the same sum per vertex from the pose's bone
// matrices, sent as uniforms -- one draw per body, nothing re-uploaded.
//
// What each body shows does not change. The CPU path's mesh buffer is
// shared by every body of a rig, so a body drew whatever pose that buffer
// last held: its own when it is skinned, the rest pose (clip 0, keyframe 0)
// put back for the far bodies after a skinned one, or the bind pose when no
// body of the rig was ever skinned. `gpuPose*` (internal.hpp) follows that
// buffer step for step, and the body is drawn in the pose it names.

namespace granadad::render3d {

using namespace rl;

bool Backend::Impl::gpuSkinReady(RigModel& rig) {
    if (rig.gpuReady) {
        return true;
    }
    if (rig.gpuFailed || skinScene.id == 0 || skinDepth.id == 0) {
        return false;
    }
    Model& model = rig.model;
    bool fits = model.skeleton.boneCount > 0 && model.skeleton.boneCount <= kSkinMaxBones &&
                model.skeleton.bindPose != nullptr && rig.clipCount > 0 && !rig.posed && rig.poseKey == 0U;
    for (int m = 0; fits && m < model.meshCount; ++m) {
        const Mesh& mesh = model.meshes[m];
        fits = mesh.vaoId != 0U && mesh.vertices != nullptr && mesh.normals != nullptr &&
               mesh.boneIndices != nullptr && mesh.boneWeights != nullptr && mesh.vertexCount > 0;
    }
    if (!fits) {
        rig.gpuFailed = true;
        return false;
    }
    for (int m = 0; m < model.meshCount; ++m) {
        const Mesh& mesh = model.meshes[m];
        (void)rlEnableVertexArray(mesh.vaoId);
        const unsigned int indices = rlLoadVertexBuffer(
            mesh.boneIndices, mesh.vertexCount * 4 * static_cast<int>(sizeof(unsigned char)), false);
        rlSetVertexAttribute(RL_DEFAULT_SHADER_ATTRIB_LOCATION_BONEINDICES, 4, RL_UNSIGNED_BYTE, false, 0, 0);
        rlEnableVertexAttribute(RL_DEFAULT_SHADER_ATTRIB_LOCATION_BONEINDICES);
        const unsigned int weights = rlLoadVertexBuffer(
            mesh.boneWeights, mesh.vertexCount * 4 * static_cast<int>(sizeof(float)), false);
        rlSetVertexAttribute(RL_DEFAULT_SHADER_ATTRIB_LOCATION_BONEWEIGHTS, 4, RL_FLOAT, false, 0, 0);
        rlEnableVertexAttribute(RL_DEFAULT_SHADER_ATTRIB_LOCATION_BONEWEIGHTS);
        rlDisableVertexArray();
        rlDisableVertexBuffer();
        rig.gpuBuffers.push_back(indices);
        rig.gpuBuffers.push_back(weights);
    }
    rig.gpuReady = true;
    return true;
}

bool Backend::Impl::drawActorGpu(const ActorInstance& actor, RigModel& rig, SceneStats& stats) {
    // The CPU path's buffer, step for step (passes.cpp, drawActor).
    int clipIndex = static_cast<int>(actor.clip);
    if (clipIndex >= rig.clipCount) {
        clipIndex = 0;
    }
    // WAVE 3 (R3-BODIES): clip 0 is a fighter's crouch; the rig's own
    // standing idle plays where it would, as pose clip `clipCount`.
    const bool canStand = ensureStandIdle(rig);
    const int poseClip = clipIndex == 0 && canStand ? rig.clipCount : clipIndex;
    if (actor.skinned && clipIndex < rig.clipCount) {
        const ModelAnimation& clip = rigAnim(rig, poseClip);
        if (clip.keyframeCount > 0) {
            const auto length = static_cast<std::uint32_t>(clip.keyframeCount);
            const std::uint32_t frame = actorClipOneShot(actor.clip) && clipIndex == static_cast<int>(actor.clip)
                                            ? std::min(actor.clipFrame, length - 1U)
                                            : actor.clipFrame % length;
            rig.gpuPoseValid = true;
            rig.gpuClip = poseClip;
            rig.gpuFrame = static_cast<int>(frame);
            rig.posed = true;
            ++stats.actorsSkinned;
        }
    } else if ((rig.posed || !rig.gpuPoseValid) && rig.clipCount > 0) {
        // The far draw. R3: standing, and from the first far body on -- one
        // drawn before any near one stood in the bind pose's T.
        rig.gpuPoseValid = true;
        rig.gpuClip = canStand ? rig.clipCount : 0;
        rig.gpuFrame = 0;
        rig.posed = false;
    }
    if (!rig.gpuPoseValid) {
        return false;  // the bind pose: the buffer as it was loaded
    }
    // CLIMAX (V5): the dress's hidden attachments fold in this body's pose.
    const std::uint64_t hide = actor.dressKey != 0U ? dressHideMask(rig, actorRigFile(actor.rig), actor.dressKey) : 0U;
    const RigModel::GpuPose& pose = gpuPoseOf(rig, rig.gpuClip, rig.gpuFrame, hide);
    const bool depthPass = depthOverride != nullptr;
    Shader& wear = depthPass ? skinDepth : skinScene;
    const RigModel::GpuPose*& holds = depthPass ? skinDepthHolds : skinSceneHolds;
    if (holds != &pose) {
        rlEnableShader(wear.id);
        rlSetUniformMatrices(depthPass ? skinDepthBones : skinSceneBones, pose.bones.data(), kSkinMaxBones);
        holds = &pose;
    }
    const Instance& instance = actor.instance;
    std::vector<Shader>& kept = keptShaders;
    kept.clear();
    for (int i = 0; i < rig.model.materialCount; ++i) {
        kept.push_back(rig.model.materials[i].shader);
        rig.model.materials[i].shader = wear;
    }
    if (!depthPass) {
        const float reach = 1.6F * instance.scale + 0.5F;
        setDrawLights(skinScene, skinSceneLit,
                      Vec3{instance.position.x - reach, instance.position.y - 0.5F, instance.position.z - reach},
                      Vec3{instance.position.x + reach, instance.position.y + 2.5F * instance.scale + 0.5F,
                           instance.position.z + reach});
    }
    const Matrix unrolled = rig.model.transform;
    if (instance.roll != 0.0F) {
        rig.model.transform = MatrixMultiply(unrolled, MatrixRotateZ(instance.roll));
    }
    // WAVE 3 (R3-BODIES): the dress -- the girth across x and z, the dyes on
    // the skin shader for this body only, and the layers skinned by the same
    // bone uniforms the body just used.
    const ActorDress dress = ActorDress::fromKey(actor.dressKey);
    const float girth = dressGirth(dress.girth);
    const Vector3 scale{instance.scale * girth, instance.scale, instance.scale * girth};
    const float turn = -(instance.yaw + kGltfForwardYaw) * kRadToDeg;
    const bool dyed = !depthPass && actor.dressKey != 0U;
    if (dyed) {
        applyDressDyes(actorRigFile(actor.rig), actor.dressKey, true, true);
    }
    // PERF3: a far body into the shadow map goes through its pose's cast
    // meshes (castFor) -- the same vertices, summed once on the CPU -- and
    // its dress pieces after it the same way. The bones above still go up:
    // a dress layer, or a mesh whose cast isn't built yet, skins as before.
    castPose = depthPass && !actor.skinned ? &pose : nullptr;
    bool cast = castPose != nullptr;
    if (cast) {
        // drawModelLean's own matrix, made the same way.
        const Matrix matTransform =
            MatrixMultiply(MatrixMultiply(MatrixScale(scale.x, scale.y, scale.z),
                                          MatrixRotate(Vector3{0.0F, 1.0F, 0.0F}, turn * DEG2RAD)),
                           MatrixTranslate(instance.position.x, instance.position.y, instance.position.z));
        const Matrix transform = MatrixMultiply(rig.model.transform, matTransform);
        for (int i = 0; i < rig.model.meshCount && cast; ++i) {
            const Mesh& source = rig.model.meshes[i];
            cast = castFor(source, source.vertices, source.boneIndices, source.boneWeights, pose) != nullptr;
        }
        if (cast) {
            const Shader keep = material.shader;
            material.shader = depth;
            for (int i = 0; i < rig.model.meshCount; ++i) {
                const Mesh& source = rig.model.meshes[i];
                drawMeshLean(*castFor(source, source.vertices, source.boneIndices, source.boneWeights, pose), material,
                             transform);
            }
            material.shader = keep;
        }
    }
    if (!cast) {
        drawModelLean(rig.model, vec(instance.position), Vector3{0.0F, 1.0F, 0.0F}, turn, scale,
                      colourOf(instance.tint));
    }
    if (dyed) {
        applyDressDyes(actorRigFile(actor.rig), actor.dressKey, false, true);
    }
    if (dressHasPieces(dress) || (actor.dressKey != 0U && dressFaceDepth(actorRigFile(actor.rig)) > 0.0F)) {
        const Matrix full = MatrixMultiply(
            MatrixMultiply(MatrixMultiply(rig.model.transform, MatrixScale(scale.x, scale.y, scale.z)),
                           MatrixRotate(Vector3{0.0F, 1.0F, 0.0F}, turn / kRadToDeg)),
            MatrixTranslate(instance.position.x, instance.position.y, instance.position.z));
        drawDressLayers(rig, dress, full, instance.tint, pose.bones.data(), true, stats);
        drawDressHead(rig, actorRigFile(actor.rig), dress, full, instance.tint, stats);
    }
    castPose = nullptr;
    rig.model.transform = unrolled;
    for (std::size_t i = 0; i < kept.size(); ++i) {
        rig.model.materials[i].shader = kept[i];
    }
    if (depthPass) {
        return true;
    }
    ++stats.actorsDrawn;
    ++stats.instancesDrawn;
    for (int i = 0; i < rig.model.meshCount; ++i) {
        stats.trianglesDrawn += static_cast<std::size_t>(rig.model.meshes[i].triangleCount);
    }
    return true;
}

void Backend::Impl::releaseGpuRig(RigModel& rig) {
    releaseCastMeshes();  // PERF3: keyed by this rig's meshes and poses
    for (const unsigned int id : rig.gpuBuffers) {
        rlUnloadVertexBuffer(id);
    }
    rig.gpuBuffers.clear();
    rig.gpuPoses.clear();
    for (auto& [key, skin] : rig.dressSkins) {  // WAVE 3: the dress layers on this rig
        (void)key;
        for (const unsigned int id : skin.vbos) {
            rlUnloadVertexBuffer(id);
        }
        if (skin.ready) {
            UnloadMesh(skin.mesh);
        }
    }
    rig.dressSkins.clear();
    rig.gpuReady = false;
    rig.gpuPoseValid = false;
    skinSceneHolds = nullptr;
    skinDepthHolds = nullptr;
}

const Mesh* Backend::Impl::castFor(const Mesh& source, const float* positions, const unsigned char* bones,
                                   const float* weights, const RigModel::GpuPose& pose) {
    // A handful a frame: a crowd walking into a new street must not build
    // two hundred of them in one frame. Until it's built, the GPU skins it.
    constexpr int kCastBuildsPerFrame = 6;
    if (source.vaoId == 0U || source.vertexCount <= 0 || positions == nullptr || bones == nullptr ||
        weights == nullptr || pose.bones.size() < static_cast<std::size_t>(kSkinMaxBones)) {
        return nullptr;
    }
    const auto key = std::make_pair(source.vaoId, reinterpret_cast<std::uintptr_t>(&pose));
    const auto found = castMeshes.find(key);
    if (found != castMeshes.end()) {
        return found->second.ready ? &found->second.mesh : nullptr;
    }
    if (castFrame != shadowFrame) {
        castFrame = shadowFrame;
        castBuilds = 0;
    }
    // The first frames after the backend opens build all they want: that's
    // the load anyway, and a one-frame shutter (--screenshot, the goldens)
    // draws the casts like any later frame does.
    constexpr std::uint32_t kCastFreeFrames = 2;
    if (shadowFrame > kCastFreeFrames && castBuilds >= kCastBuildsPerFrame) {
        return nullptr;
    }
    ++castBuilds;
    CastMesh& made = castMeshes[key];
    const auto count = static_cast<std::size_t>(source.vertexCount);
    Mesh mesh{};
    mesh.vertexCount = source.vertexCount;
    mesh.triangleCount = source.triangleCount;
    mesh.vertices = static_cast<float*>(MemAlloc(static_cast<unsigned int>(count * 3 * sizeof(float))));
    // The skin shader's sum (shaders.cpp, kSkinSum), in its order: each of
    // the four bones a zero weight skips, the bone's transform of the bind
    // position, weighted.
    for (std::size_t v = 0; v < count; ++v) {
        const Vector3 bind{positions[v * 3], positions[v * 3 + 1], positions[v * 3 + 2]};
        Vector3 p{0.0F, 0.0F, 0.0F};
        for (std::size_t j = 0; j < 4; ++j) {
            const float w = weights[v * 4 + j];
            if (w == 0.0F) {
                continue;
            }
            const std::size_t b = bones[v * 4 + j];
            const Vector3 moved = Vector3Transform(bind, pose.bones[b < pose.bones.size() ? b : 0U]);
            p.x += moved.x * w;
            p.y += moved.y * w;
            p.z += moved.z * w;
        }
        mesh.vertices[v * 3] = p.x;
        mesh.vertices[v * 3 + 1] = p.y;
        mesh.vertices[v * 3 + 2] = p.z;
    }
    if (source.indices != nullptr && source.triangleCount > 0) {
        const auto corners = static_cast<std::size_t>(source.triangleCount) * 3;
        mesh.indices =
            static_cast<unsigned short*>(MemAlloc(static_cast<unsigned int>(corners * sizeof(unsigned short))));
        std::memcpy(mesh.indices, source.indices, corners * sizeof(unsigned short));
    }
    UploadMesh(&mesh, false);
    made.mesh = mesh;
    made.ready = mesh.vaoId != 0U;
    return made.ready ? &made.mesh : nullptr;
}

void Backend::Impl::releaseCastMeshes() {
    for (auto& [key, cast] : castMeshes) {
        (void)key;
        if (cast.ready) {
            UnloadMesh(cast.mesh);
        } else {
            MemFree(cast.mesh.vertices);
            MemFree(cast.mesh.indices);
        }
    }
    castMeshes.clear();
    castPose = nullptr;
}

}  // namespace granadad::render3d
