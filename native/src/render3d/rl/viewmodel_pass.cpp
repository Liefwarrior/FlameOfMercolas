#include "internal.hpp"

// V LANE: THE PLAYER'S OWN HANDS.

namespace granadad::render3d {

using namespace rl;

/// V LANE. A viewmodel part's transform: scale, roll (Z), pitch (X), yaw
/// (Y) -- right-handed about the view axes, as scene.hpp states -- then
/// its view-space place.
[[nodiscard]] static Matrix partTransform(const ViewmodelPart& part) noexcept {
    return MatrixMultiply(
        MatrixMultiply(
            MatrixMultiply(MatrixMultiply(MatrixScale(part.scale, part.scale, part.scale),
                                          MatrixRotateZ(part.rotation.z)),
                           MatrixRotateX(part.rotation.x)),
            MatrixRotateY(part.rotation.y)),
        MatrixTranslate(part.position.x, part.position.y, part.position.z));
}

/// ROUND 3. THE HANDS' OWN LIGHT. The placeholder arms are drawn unlit (the
/// world's lights live in world space, the hands in view space), and a flat
/// vertex colour turns a forearm into a cut-out. So each part's colours are
/// lit here, on the CPU, by one key light fixed to the eye -- high, from the
/// left and a little behind, the way a lamp over the shoulder falls -- and a
/// weak fill from below right, through the part's own turn: the shading
/// rides the pose, the hue stays the vertex colour's (and the tint's, which
/// is the standing light and the dress). Byte-stable for a given pose.
/// `ceiling` caps the light: the shield is matte wood and iron and never
/// lights past its own colour.
static void lightViewmodelPart(CachedMesh& cached, const Matrix& transform, float ceiling,
                               std::vector<unsigned char>& scratch) {
    Mesh& mesh = cached.mesh;
    if (mesh.normals == nullptr || mesh.colors == nullptr || mesh.vboId == nullptr || mesh.vertexCount <= 0) {
        return;
    }
    const auto count = static_cast<std::size_t>(mesh.vertexCount);
    scratch.resize(count * 4);
    const Vector3 key = Vector3Normalize(Vector3{-0.42F, 0.74F, 0.52F});
    const Vector3 fill = Vector3Normalize(Vector3{0.60F, -0.45F, 0.66F});
    for (std::size_t v = 0; v < count; ++v) {
        const float nx = mesh.normals[v * 3];
        const float ny = mesh.normals[v * 3 + 1];
        const float nz = mesh.normals[v * 3 + 2];
        const Vector3 n = Vector3Normalize(Vector3{transform.m0 * nx + transform.m4 * ny + transform.m8 * nz,
                                                   transform.m1 * nx + transform.m5 * ny + transform.m9 * nz,
                                                   transform.m2 * nx + transform.m6 * ny + transform.m10 * nz});
        const float lit = std::min(ceiling, 0.54F + 0.58F * std::max(0.0F, Vector3DotProduct(n, key)) +
                                                0.14F * std::max(0.0F, Vector3DotProduct(n, fill)));
        for (std::size_t c = 0; c < 3; ++c) {
            const float base = static_cast<float>(mesh.colors[v * 4 + c]);
            scratch[v * 4 + c] = static_cast<unsigned char>(std::clamp(base * lit + 0.5F, 0.0F, 255.0F));
        }
        scratch[v * 4 + 3] = mesh.colors[v * 4 + 3];
    }
    UpdateMeshBuffer(mesh, 3, scratch.data(), static_cast<int>(count * 4), 0);
}

void Backend::Impl::drawViewmodel(const ViewmodelInstance& hands, SceneStats& stats) {
    if (!hands.visible) {
        return;
    }
    Camera3D eye{};
    eye.position = Vector3{0.0F, 0.0F, 0.0F};
    eye.target = Vector3{0.0F, 0.0F, -1.0F};
    eye.up = Vector3{0.0F, 1.0F, 0.0F};
    eye.fovy = hands.fovyDegrees;
    eye.projection = CAMERA_PERSPECTIVE;
    BeginMode3D(eye);
    // The projection BeginMode3D just built (the world's clip planes)
    // is replaced by the hands' own with its z row squeezed: row 2 of
    // the matrix becomes span*row2 + shift*row3, and row 3 of a
    // perspective matrix is (0, 0, -1, 0), so only m10 and m14 move.
    const float aspect = static_cast<float>(std::max(1, GetRenderWidth())) /
                         static_cast<float>(std::max(1, GetRenderHeight()));
    Matrix proj = MatrixPerspective(static_cast<double>(hands.fovyDegrees * kDegToRad),
                                    static_cast<double>(aspect), kViewmodelNear,
                                    kViewmodelFar);
    const float shift = -(1.0F - kViewmodelDepthSpan);
    proj.m10 = kViewmodelDepthSpan * proj.m10 + shift * proj.m11;
    proj.m14 = kViewmodelDepthSpan * proj.m14 + shift * proj.m15;
    rlMatrixMode(RL_PROJECTION);
    rlLoadIdentity();
    rlMultMatrixf(MatrixToFloat(proj));
    rlMatrixMode(RL_MODELVIEW);

    // PHASE 9: ONE LEFT HAND. The licensed arms' left fist is the clips',
    // and a shield hung beside it made three hands; with a shield worn the
    // placeholder arms draw instead, the left hand on the shield's grip.
    // (ROUND 3: a kind with anything in the hand has no arms file at all --
    // viewmodelRigFile -- so only bare fists reach the licensed arms.)
    // PHASE 15 (F3): and under a guise, so the sleeve shows the uniform.
    RigModel* rig = (hands.shield != 0U || hands.guise != 0U) ? nullptr : handRigFor(hands.kind);
    if (rig != nullptr && rig->loaded) {
        // THE CLIP AND THE FRAME are the description's (viewmodel.cpp's
        // policy: a guard held on the block clip's guard frame, a swing
        // from its cock), never the raw state.
        const int clipIndex = static_cast<int>(hands.rigClip);
        if (clipIndex < rig->clipCount && rig->clips[clipIndex].keyframeCount > 0) {
            const ModelAnimation& clip = rig->clips[clipIndex];
            const int last = clip.keyframeCount - 1;
            const int frame = std::clamp(static_cast<int>(hands.rigFrame * static_cast<float>(last) + 0.5F), 0, last);
            UpdateModelAnimation(rig->model, clip, static_cast<float>(frame));
            rig->posed = true;
        }
        // THE FRAMING: scale, the yaw about +Y, the feet's place, then
        // the lean about the eye (scene.hpp's order) -- so the arms come
        // up from the bottom of the frame the way a first-person rig
        // is framed. Drawn mesh by mesh, since DrawModelEx has no
        // second rotation.
        const Matrix rigWorld = MatrixMultiply(
            MatrixMultiply(
                MatrixMultiply(MatrixScale(hands.rigScale, hands.rigScale, hands.rigScale),
                               MatrixRotateY(-hands.rigYaw)),
                MatrixTranslate(hands.rigOffset.x, hands.rigOffset.y, hands.rigOffset.z)),
            MatrixRotateX(hands.rigPitch));
        const Matrix rigFull = MatrixMultiply(rig->model.transform, rigWorld);
        for (int i = 0; i < rig->model.meshCount; ++i) {
            const int m = rig->model.meshMaterial[i];
            if (m < 0 || m >= rig->model.materialCount) {
                continue;
            }
            rig->model.materials[m].maps[MATERIAL_MAP_DIFFUSE].color = colourOf(hands.tint);
            DrawMesh(rig->model.meshes[i], rig->model.materials[m], rigFull);
            stats.trianglesDrawn += static_cast<std::size_t>(rig->model.meshes[i].triangleCount);
        }
        ++stats.instancesDrawn;
        stats.viewmodelSkinned = true;
    } else {
        std::vector<unsigned char> lit;
        for (const ViewmodelPart& part : hands.parts) {
            const Matrix transform = partTransform(part);
            const auto cached = meshes.find(part.meshId);
            if (cached != meshes.end()) {
                lightViewmodelPart(cached->second, transform, isViewmodelShieldMeshId(part.meshId) ? 0.96F : 1.26F,
                                   lit);
            }
            if (drawMeshWith(part.meshId, 0, part.tint, transform, stats, kSurfaceLit, true)) {
                ++stats.viewmodelPartsDrawn;
            }
        }
    }
    EndMode3D();
}

}  // namespace granadad::render3d
