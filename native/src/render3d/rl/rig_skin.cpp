#include "internal.hpp"

// PHASE 15+ (LANE P). A GLB BODY'S POSE, SKINNED ON THE CPU -- CHEAPLY.
//
// raylib's UpdateModelAnimation (this build has no GPU skinning) is the
// right arithmetic done the slow way: for EVERY vertex and EVERY bone that
// weighs on it, it inverts and transposes that bone's matrix again to turn
// the normal. With the street's thirty-odd near bodies each posed for the
// shadow map and again for the picture, that one line was most of a frame:
// the profile put the shadow and people passes at ~19 ms each on an RTX 5090
// at 1920x1080, all of it CPU.
//
// This is the same function with the loop invariant hoisted: the bone
// matrices are built exactly as raylib builds them (same raymath calls, same
// order), each bone's normal matrix is inverted and transposed ONCE, and the
// per-vertex sums run in raylib's order -- so the vertices are raylib's. And
// the shadow map, which only reads depth, asks for the positions alone.

namespace granadad::render3d {

using namespace rl;

namespace {

/// One bone of a whole-numbered keyframe, raylib's sum exactly (the blend
/// is zero): the bind pose undone, the keyframe's pose put on. `pose` gets
/// the keyframe's transform, as raylib leaves it in currentPose.
[[nodiscard]] Matrix boneMatrixOf(const Model& model, const ModelAnimation& anim, int currentFrame,
                                  int nextFrame, int boneIndex, Transform& pose) {
    const float blend = 0.0F;
    const Transform& a = anim.keyframePoses[currentFrame][boneIndex];
    const Transform& b = anim.keyframePoses[nextFrame][boneIndex];
    pose.translation = Vector3Lerp(a.translation, b.translation, blend);
    pose.rotation = QuaternionSlerp(a.rotation, b.rotation, blend);
    pose.scale = Vector3Lerp(a.scale, b.scale, blend);

    const Transform& bind = model.skeleton.bindPose[boneIndex];
    const Matrix bindPoseMatrix = MatrixMultiply(
        MatrixMultiply(MatrixScale(bind.scale.x, bind.scale.y, bind.scale.z), QuaternionToMatrix(bind.rotation)),
        MatrixTranslate(bind.translation.x, bind.translation.y, bind.translation.z));
    const Matrix currentPoseMatrix = MatrixMultiply(
        MatrixMultiply(MatrixScale(pose.scale.x, pose.scale.y, pose.scale.z), QuaternionToMatrix(pose.rotation)),
        MatrixTranslate(pose.translation.x, pose.translation.y, pose.translation.z));
    return MatrixMultiply(MatrixInvert(bindPoseMatrix), currentPoseMatrix);
}

}  // namespace

/// PHASE 15+ (LANE P): one pose of a rig for the skin shaders, worked out
/// once and kept: the same bone matrices poseRigModel skins the vertices with.
const RigModel::GpuPose& Backend::Impl::gpuPoseOf(RigModel& rig, int clip, int frame, std::uint64_t hide) {
    // CLIMAX (V5): a pose with bones hidden is its own pose (mixed into the
    // key; the plain pose's key is unchanged).
    const std::uint64_t key = figurePoseKey(static_cast<std::uint32_t>(clip), static_cast<std::uint32_t>(frame)) ^
                              (hide * 0x9E3779B97F4A7C15ULL);
    auto found = rig.gpuPoses.find(key);
    if (found != rig.gpuPoses.end()) {
        return found->second;
    }
    RigModel::GpuPose& made = rig.gpuPoses[key];
    const Model& model = rig.model;
    const ModelAnimation& anim = rigAnim(rig, clip);  // WAVE 3: the stand too
    const int count = model.skeleton.boneCount;
    made.bones.resize(static_cast<std::size_t>(kSkinMaxBones), MatrixIdentity());

    int currentFrame = frame;
    int nextFrame = currentFrame + 1;
    if (currentFrame >= anim.keyframeCount) {
        currentFrame = currentFrame % anim.keyframeCount;
    }
    if (nextFrame >= anim.keyframeCount) {
        nextFrame = nextFrame % anim.keyframeCount;
    }
    for (int bone = 0; bone < count; ++bone) {
        Transform pose{};
        made.bones[static_cast<std::size_t>(bone)] = boneMatrixOf(model, anim, currentFrame, nextFrame, bone, pose);
        // CLIMAX (V5): a hidden attachment folds to nothing -- every vertex
        // on it hangs wholly off it, so its triangles all go to one point.
        if (bone < 64 && ((hide >> static_cast<unsigned>(bone)) & 1U) != 0U) {
            Matrix zero{};
            zero.m15 = 1.0F;
            made.bones[static_cast<std::size_t>(bone)] = zero;
        }
    }
    return made;
}
void Backend::Impl::poseRigModel(RigModel& rig, const ModelAnimation& anim, int frame,
                                 bool positions, bool normals) {
    Model& model = rig.model;
    if (model.boneMatrices == nullptr || anim.keyframeCount <= 0 ||
        model.skeleton.bones == nullptr || anim.keyframePoses == nullptr) {
        return;
    }
    // raylib's frame arithmetic for a whole-numbered frame: blend 0.
    int currentFrame = frame;
    int nextFrame = currentFrame + 1;
    if (currentFrame >= anim.keyframeCount) {
        currentFrame = currentFrame % anim.keyframeCount;
    }
    if (nextFrame >= anim.keyframeCount) {
        nextFrame = nextFrame % anim.keyframeCount;
    }
    const auto boneCount = static_cast<std::size_t>(model.skeleton.boneCount);
    rigNormalMatrices.resize(boneCount);
    for (int boneIndex = 0; boneIndex < model.skeleton.boneCount; ++boneIndex) {
        model.boneMatrices[boneIndex] =
            boneMatrixOf(model, anim, currentFrame, nextFrame, boneIndex, model.currentPose[boneIndex]);
        rigNormalMatrices[static_cast<std::size_t>(boneIndex)] =
            MatrixTranspose(MatrixInvert(model.boneMatrices[boneIndex]));
    }

    for (int m = 0; m < model.meshCount; ++m) {
        Mesh& mesh = model.meshes[m];
        if (mesh.boneWeights == nullptr || mesh.boneIndices == nullptr || mesh.animVertices == nullptr ||
            mesh.animNormals == nullptr) {
            continue;
        }
        const bool doNormals = normals && mesh.normals != nullptr;
        const int valueCount = mesh.vertexCount * 3;
        bool touched = false;
        int boneCounter = 0;
        for (int v = 0; v < valueCount; v += 3) {
            if (positions) {
                mesh.animVertices[v] = 0.0F;
                mesh.animVertices[v + 1] = 0.0F;
                mesh.animVertices[v + 2] = 0.0F;
            }
            if (doNormals) {
                mesh.animNormals[v] = 0.0F;
                mesh.animNormals[v + 1] = 0.0F;
                mesh.animNormals[v + 2] = 0.0F;
            }
            for (int j = 0; j < 4; ++j, ++boneCounter) {
                const float weight = mesh.boneWeights[boneCounter];
                if (weight == 0.0F) {
                    continue;
                }
                const int bone = mesh.boneIndices[boneCounter];
                touched = true;
                if (positions) {
                    const Vector3 p = Vector3Transform(
                        Vector3{mesh.vertices[v], mesh.vertices[v + 1], mesh.vertices[v + 2]},
                        model.boneMatrices[bone]);
                    mesh.animVertices[v] += p.x * weight;
                    mesh.animVertices[v + 1] += p.y * weight;
                    mesh.animVertices[v + 2] += p.z * weight;
                }
                if (doNormals) {
                    const Vector3 n = Vector3Transform(
                        Vector3{mesh.normals[v], mesh.normals[v + 1], mesh.normals[v + 2]},
                        rigNormalMatrices[static_cast<std::size_t>(bone)]);
                    mesh.animNormals[v] += n.x * weight;
                    mesh.animNormals[v + 1] += n.y * weight;
                    mesh.animNormals[v + 2] += n.z * weight;
                }
            }
        }
        if (!touched) {
            continue;
        }
        const int bytes = mesh.vertexCount * 3 * static_cast<int>(sizeof(float));
        if (positions) {
            rlUpdateVertexBuffer(mesh.vboId[SHADER_LOC_VERTEX_POSITION], mesh.animVertices, bytes, 0);
        }
        if (doNormals) {
            rlUpdateVertexBuffer(mesh.vboId[SHADER_LOC_VERTEX_NORMAL], mesh.animNormals, bytes, 0);
        }
    }
}

}  // namespace granadad::render3d
