#include "internal.hpp"

// PHASE 15+ (LANE P). ONE MESH, DRAWN WITHOUT THE TEARDOWN.
//
// raylib's DrawMesh (GL 3.3) sets a draw up, issues it, and then takes every
// piece of it down again: each texture it bound, the vertex array, the
// buffers, and the program -- glUseProgram(0) after every single draw. So
// every next draw is a program SWITCH, and the driver re-validates the whole
// pipeline for it. The street draws ~4,000 building pieces and a few
// thousand more meshes into the shadow map, and the profile put that churn
// at most of the frame's CPU.
//
// drawMeshLean is the same draw, uniform for uniform and binding for binding
// (the same colour, matrices, normal matrix, texture slots and vertex array
// DrawMesh sets), with the teardown left until endLean(), which the passes
// call once at their end. Nothing a following raylib call relies on is left
// changed: every raylib draw (DrawMesh, a model, the 2D batch) binds its own
// program, vertex array and textures before it draws, exactly as it did.

namespace granadad::render3d {

using namespace rl;

namespace {
// raylib's config.h MAX_MATERIAL_MAPS (not in raylib.h); a Material holds this many.
constexpr int kMaterialMaps = 12;
}  // namespace

void Backend::Impl::drawMeshLean(const Mesh& mesh, const Material& material, const Matrix& transform) {
    if (mesh.vaoId == 0 || material.shader.locs == nullptr) {
        DrawMesh(mesh, material, transform);
        return;
    }
    const int* locs = material.shader.locs;
    rlEnableShader(material.shader.id);
    leanOpen = true;
    if (locs[SHADER_LOC_COLOR_DIFFUSE] != -1) {
        const Color c = material.maps[MATERIAL_MAP_DIFFUSE].color;
        const float values[4] = {static_cast<float>(c.r) / 255.0F, static_cast<float>(c.g) / 255.0F,
                                 static_cast<float>(c.b) / 255.0F, static_cast<float>(c.a) / 255.0F};
        rlSetUniform(locs[SHADER_LOC_COLOR_DIFFUSE], values, SHADER_UNIFORM_VEC4, 1);
    }
    if (locs[SHADER_LOC_COLOR_SPECULAR] != -1) {
        const Color c = material.maps[MATERIAL_MAP_SPECULAR].color;
        const float values[4] = {static_cast<float>(c.r) / 255.0F, static_cast<float>(c.g) / 255.0F,
                                 static_cast<float>(c.b) / 255.0F, static_cast<float>(c.a) / 255.0F};
        rlSetUniform(locs[SHADER_LOC_COLOR_SPECULAR], values, SHADER_UNIFORM_VEC4, 1);
    }
    const Matrix matView = rlGetMatrixModelview();
    const Matrix matProjection = rlGetMatrixProjection();
    if (locs[SHADER_LOC_MATRIX_VIEW] != -1) {
        rlSetUniformMatrix(locs[SHADER_LOC_MATRIX_VIEW], matView);
    }
    if (locs[SHADER_LOC_MATRIX_PROJECTION] != -1) {
        rlSetUniformMatrix(locs[SHADER_LOC_MATRIX_PROJECTION], matProjection);
    }
    const Matrix matModel = MatrixMultiply(transform, rlGetMatrixTransform());
    if (locs[SHADER_LOC_MATRIX_MODEL] != -1) {
        rlSetUniformMatrix(locs[SHADER_LOC_MATRIX_MODEL], matModel);
    }
    const Matrix matModelView = MatrixMultiply(matModel, matView);
    if (locs[SHADER_LOC_MATRIX_NORMAL] != -1) {
        rlSetUniformMatrix(locs[SHADER_LOC_MATRIX_NORMAL], MatrixTranspose(MatrixInvert(matModel)));
    }
    for (int i = 0; i < kMaterialMaps; ++i) {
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
    (void)rlEnableVertexArray(mesh.vaoId);
    rlSetUniformMatrix(locs[SHADER_LOC_MATRIX_MVP], MatrixMultiply(matModelView, matProjection));
    if (mesh.indices != nullptr) {
        rlDrawVertexArrayElements(0, mesh.triangleCount * 3, nullptr);
    } else {
        rlDrawVertexArray(0, mesh.vertexCount);
    }
    // The vertex array IS unbound per draw (it is cheap): a buffer upload
    // between two draws (a posed body, a lazily loaded model) must never
    // land in a bound array's element binding.
    rlDisableVertexArray();
}

void Backend::Impl::endLean() {
    if (!leanOpen) {
        return;
    }
    for (int i = 0; i < kMaterialMaps; ++i) {
        if ((leanSlots & (1U << static_cast<unsigned>(i))) != 0U) {
            rlActiveTextureSlot(i);
            if (i == MATERIAL_MAP_IRRADIANCE || i == MATERIAL_MAP_PREFILTER || i == MATERIAL_MAP_CUBEMAP) {
                rlDisableTextureCubemap();
            } else {
                rlDisableTexture();
            }
        }
    }
    rlDisableVertexArray();
    rlDisableVertexBuffer();
    rlDisableVertexBufferElement();
    rlDisableShader();
    leanOpen = false;
    leanSlots = 0U;
}

// DrawModelEx, matrix for matrix and tint for tint, through drawMeshLean.
void Backend::Impl::drawModelLean(Model& model, Vector3 position, Vector3 rotationAxis, float rotationAngle,
                                  Vector3 scale, Color tint) {
    const Matrix matScale = MatrixScale(scale.x, scale.y, scale.z);
    const Matrix matRotation = MatrixRotate(rotationAxis, rotationAngle * DEG2RAD);
    const Matrix matTranslation = MatrixTranslate(position.x, position.y, position.z);
    const Matrix matTransform = MatrixMultiply(MatrixMultiply(matScale, matRotation), matTranslation);
    const Matrix transform = MatrixMultiply(model.transform, matTransform);
    for (int i = 0; i < model.meshCount; ++i) {
        Material& mat = model.materials[model.meshMaterial[i]];
        const Color colDiffuse = mat.maps[MATERIAL_MAP_DIFFUSE].color;
        Color colTinted{};
        colTinted.r = static_cast<unsigned char>((static_cast<int>(colDiffuse.r) * static_cast<int>(tint.r)) / 255);
        colTinted.g = static_cast<unsigned char>((static_cast<int>(colDiffuse.g) * static_cast<int>(tint.g)) / 255);
        colTinted.b = static_cast<unsigned char>((static_cast<int>(colDiffuse.b) * static_cast<int>(tint.b)) / 255);
        colTinted.a = static_cast<unsigned char>((static_cast<int>(colDiffuse.a) * static_cast<int>(tint.a)) / 255);
        mat.maps[MATERIAL_MAP_DIFFUSE].color = colTinted;
        if (mat.shader.locs != nullptr && mat.shader.locs[SHADER_LOC_MATRIX_BONETRANSFORMS] != -1 &&
            model.boneMatrices != nullptr) {
            rlEnableShader(mat.shader.id);
            rlSetUniformMatrices(mat.shader.locs[SHADER_LOC_MATRIX_BONETRANSFORMS], model.boneMatrices,
                                 model.skeleton.boneCount);
        }
        drawMeshLean(model.meshes[i], mat, transform);
        mat.maps[MATERIAL_MAP_DIFFUSE].color = colDiffuse;
    }
}

}  // namespace granadad::render3d