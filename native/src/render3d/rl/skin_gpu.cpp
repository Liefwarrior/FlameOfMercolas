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
    drawModelLean(rig.model, vec(instance.position), Vector3{0.0F, 1.0F, 0.0F}, turn, scale,
                  colourOf(instance.tint));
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

}  // namespace granadad::render3d
