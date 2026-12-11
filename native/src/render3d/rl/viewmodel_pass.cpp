#include <algorithm>
#include <cstdio>
#include <nlohmann/json.hpp>

#include "internal.hpp"

#include "granadad/render3d/viewmodel.hpp"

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

namespace {

/// PHASE 15 G1: the cloth a guise's sleeve is dyed -- sim::Guise as a
/// byte: 1 tarred dock canvas, 2 the Watch's blue, 3 the Flame's white, 4
/// ledger green. Alpha 0 keeps the arms' own.
[[nodiscard]] Color sleeveDyeOf(std::uint8_t guise) noexcept {
    switch (guise) {
        case 1: return Color{104, 80, 56, 255};
        case 2: return Color{58, 78, 140, 255};
        case 3: return Color{226, 222, 208, 255};
        case 4: return Color{66, 100, 72, 255};
        default: return Color{0, 0, 0, 0};
    }
}

/// The fingers and thumbs: the colours they sample are the hand's (skin,
/// glove) and never dyed. The wrist bone carries the cuff and the cloth
/// over it as well as the back of the hand, so it is not one of them.
[[nodiscard]] bool fingerBoneName(const char* name) noexcept {
    const std::string_view n(name);
    return n.find("Finger") != std::string_view::npos || n.find("Thumb") != std::string_view::npos;
}

[[nodiscard]] std::uint32_t packed(Color c) noexcept {
    return (static_cast<std::uint32_t>(c.r) << 16U) | (static_cast<std::uint32_t>(c.g) << 8U) | c.b;
}

/// A glTF index under `key` of `node`, or -1.
[[nodiscard]] long long gltfIndex(const nlohmann::json& node, const char* key) {
    if (!node.is_object()) {
        return -1;
    }
    const auto it = node.find(key);
    return (it != node.end() && it->is_number_unsigned()) ? static_cast<long long>(it->get<std::uint64_t>()) : -1;
}

/// Element `i` of the array `key` of `root`, or null.
[[nodiscard]] const nlohmann::json* gltfAt(const nlohmann::json& root, const char* key, long long i) {
    const auto it = root.find(key);
    if (i < 0 || it == root.end() || !it->is_array() || static_cast<std::size_t>(i) >= it->size()) {
        return nullptr;
    }
    return &(*it)[static_cast<std::size_t>(i)];
}

[[nodiscard]] std::uint32_t littleEndian32(const unsigned char* at) noexcept {
    return static_cast<std::uint32_t>(at[0]) | (static_cast<std::uint32_t>(at[1]) << 8U) |
           (static_cast<std::uint32_t>(at[2]) << 16U) | (static_cast<std::uint32_t>(at[3]) << 24U);
}

/// The arms' palette as the CPU sees it: the base-colour image the .glb
/// carries in its own binary chunk (the first mesh's material's), decoded
/// from its PNG bytes -- the same pixels the GPU texture was made from, so
/// nothing is read back from the GPU. An empty Image when the file is not a
/// .glb with an embedded image.
[[nodiscard]] Image embeddedPaletteOf(const std::string& path) {
    Image none{};
    int size = 0;
    unsigned char* file = path.empty() ? nullptr : LoadFileData(path.c_str(), &size);
    if (file == nullptr) {
        return none;
    }
    const auto bytes = static_cast<std::size_t>(std::max(size, 0));
    // The header (magic "glTF", version, length), then the JSON chunk and the
    // BIN chunk, each a length, a type and its bytes.
    const unsigned char* json = nullptr;
    std::size_t jsonLength = 0;
    const unsigned char* bin = nullptr;
    std::size_t binLength = 0;
    if (bytes >= 12 && littleEndian32(file) == 0x46546C67U) {
        std::size_t at = 12;
        while (at + 8 <= bytes) {
            const std::size_t length = littleEndian32(file + at);
            const std::uint32_t type = littleEndian32(file + at + 4);
            if (length > bytes - at - 8) {
                break;
            }
            if (type == 0x4E4F534AU && json == nullptr) {
                json = file + at + 8;
                jsonLength = length;
            } else if (type == 0x004E4942U && bin == nullptr) {
                bin = file + at + 8;
                binLength = length;
            }
            at += 8 + length;
        }
    }
    Image image = none;
    if (json != nullptr && bin != nullptr) {
        const nlohmann::json root = nlohmann::json::parse(json, json + jsonLength, nullptr, false);
        if (root.is_object()) {
            const nlohmann::json* mesh = gltfAt(root, "meshes", 0);
            const nlohmann::json* primitive =
                mesh != nullptr && mesh->is_object() ? gltfAt(*mesh, "primitives", 0) : nullptr;
            const nlohmann::json* material =
                primitive != nullptr ? gltfAt(root, "materials", gltfIndex(*primitive, "material")) : nullptr;
            const nlohmann::json* pbr = nullptr;
            if (material != nullptr && material->is_object()) {
                const auto it = material->find("pbrMetallicRoughness");
                pbr = it != material->end() ? &*it : nullptr;
            }
            const nlohmann::json* colour = nullptr;
            if (pbr != nullptr && pbr->is_object()) {
                const auto it = pbr->find("baseColorTexture");
                colour = it != pbr->end() ? &*it : nullptr;
            }
            const nlohmann::json* texture =
                colour != nullptr ? gltfAt(root, "textures", gltfIndex(*colour, "index")) : nullptr;
            const nlohmann::json* source =
                texture != nullptr ? gltfAt(root, "images", gltfIndex(*texture, "source")) : nullptr;
            const nlohmann::json* view =
                source != nullptr ? gltfAt(root, "bufferViews", gltfIndex(*source, "bufferView")) : nullptr;
            if (view != nullptr && gltfIndex(*view, "buffer") == 0) {
                const long long offset = std::max(0LL, gltfIndex(*view, "byteOffset"));
                const long long length = gltfIndex(*view, "byteLength");
                if (length > 0 && static_cast<std::size_t>(offset) <= binLength &&
                    static_cast<std::size_t>(length) <= binLength - static_cast<std::size_t>(offset) &&
                    length <= static_cast<long long>(std::numeric_limits<int>::max())) {
                    const auto mime = source->is_object() ? source->find("mimeType") : source->end();
                    const bool jpeg =
                        mime != source->end() && mime->is_string() && mime->get<std::string>() == "image/jpeg";
                    image = LoadImageFromMemory(jpeg ? ".jpg" : ".png", bin + offset, static_cast<int>(length));
                }
            }
        }
    }
    UnloadFileData(file);
    return image;
}

/// The arms' texture with `guise`'s sleeve, built once per guise: every
/// palette colour the sleeve's vertices sample and the hand's never do is
/// painted the dye, kept as light or dark as it was (the cuff band lighter
/// than the cloth). The texture's own cells are flat, so the colour match
/// is exact and the hand's cells are untouched.
[[nodiscard]] Texture2D sleeveTexture(RigModel& rig, std::uint8_t guise) {
    const Color dye = sleeveDyeOf(guise);
    if (dye.a == 0 || rig.model.meshCount <= 0 || rig.model.materialCount <= 0) {
        return Texture2D{};
    }
    if (rig.dyed.size() < 5) {
        rig.dyed.resize(5);
    }
    const std::size_t slot = std::min<std::size_t>(guise, 4);
    if (rig.dyed[slot].id != 0U || rig.undyeable) {
        return rig.dyed[slot];
    }
    const Mesh& mesh = rig.model.meshes[0];
    const int m = rig.model.meshMaterial[0];
    const Texture2D own = rig.model.materials[m].maps[MATERIAL_MAP_DIFFUSE].texture;
    if (mesh.texcoords == nullptr || mesh.boneIndices == nullptr || mesh.boneWeights == nullptr ||
        rig.model.skeleton.bones == nullptr || own.id == 0U) {
        rig.undyeable = true;
        return Texture2D{};
    }
    Image image = embeddedPaletteOf(rig.path);
    if (image.data == nullptr || image.width != own.width || image.height != own.height) {
        UnloadImage(image);
        rig.undyeable = true;  // asked once, not every frame
        return Texture2D{};
    }
    ImageFormat(&image, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    auto* pixels = static_cast<Color*>(image.data);
    const auto texel = [&](float u, float v) -> Color {
        const int x = std::clamp(static_cast<int>(u * static_cast<float>(image.width)), 0, image.width - 1);
        const int y = std::clamp(static_cast<int>(v * static_cast<float>(image.height)), 0, image.height - 1);
        return pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(image.width) + static_cast<std::size_t>(x)];
    };
    std::vector<std::uint32_t> sleeve;
    std::vector<std::uint32_t> hand;
    for (int v = 0; v < mesh.vertexCount; ++v) {
        const auto at = static_cast<std::size_t>(v);
        int strongest = -1;
        float weight = 0.0F;
        for (std::size_t k = 0; k < 4; ++k) {
            if (mesh.boneWeights[at * 4 + k] > weight) {
                weight = mesh.boneWeights[at * 4 + k];
                strongest = mesh.boneIndices[at * 4 + k];
            }
        }
        const bool ofHand = strongest >= 0 && strongest < rig.model.skeleton.boneCount &&
                            fingerBoneName(rig.model.skeleton.bones[strongest].name);
        (ofHand ? hand : sleeve).push_back(packed(texel(mesh.texcoords[at * 2], mesh.texcoords[at * 2 + 1])));
    }
    std::sort(sleeve.begin(), sleeve.end());
    sleeve.erase(std::unique(sleeve.begin(), sleeve.end()), sleeve.end());
    std::sort(hand.begin(), hand.end());
    const std::size_t total = static_cast<std::size_t>(image.width) * static_cast<std::size_t>(image.height);
    for (std::size_t i = 0; i < total; ++i) {
        const std::uint32_t c = packed(pixels[i]);
        if (!std::binary_search(sleeve.begin(), sleeve.end(), c) || std::binary_search(hand.begin(), hand.end(), c)) {
            continue;
        }
        const float lum = (0.30F * pixels[i].r + 0.59F * pixels[i].g + 0.11F * pixels[i].b) / 255.0F;
        const float k = 0.62F + 0.75F * lum;
        pixels[i].r = static_cast<unsigned char>(std::clamp(dye.r * k + 0.5F, 0.0F, 255.0F));
        pixels[i].g = static_cast<unsigned char>(std::clamp(dye.g * k + 0.5F, 0.0F, 255.0F));
        pixels[i].b = static_cast<unsigned char>(std::clamp(dye.b * k + 0.5F, 0.0F, 255.0F));
    }
    Texture2D made = LoadTextureFromImage(image);
    UnloadImage(image);
    SetTextureFilter(made, TEXTURE_FILTER_POINT);
    rig.dyed[slot] = made;
    return made;
}

}  // namespace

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
    // PHASE 15 G1: no longer. Under a guise the licensed arms wear its
    // sleeve (sleeveTexture), and Gabri's lantern hangs from their left hand --
    // a lantern is carried by its bail, so the fist that holds it is the
    // clips' own. A shield proper still takes the placeholder arms.
    const bool lantern = hands.shield == static_cast<std::uint8_t>(ViewmodelShield::Lantern);
    RigModel* rig = (hands.shield != 0U && !lantern) ? nullptr : handRigFor(hands.kind);
    if (rig != nullptr && rig->loaded) {
        const Texture2D sleeve = sleeveTexture(*rig, hands.guise);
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
            Material worn = rig->model.materials[m];
            if (sleeve.id != 0U) {
                worn.maps[MATERIAL_MAP_DIFFUSE].texture = sleeve;  // the guise's sleeve, the hand's own skin
            }
            DrawMesh(rig->model.meshes[i], worn, rigFull);
            stats.trianglesDrawn += static_cast<std::size_t>(rig->model.meshes[i].triangleCount);
        }
        ++stats.instancesDrawn;
        stats.viewmodelSkinned = true;
        if (lantern) {
            drawLanternFromHand(hands, *rig, rigFull, stats);
        }
    } else {
        std::vector<unsigned char> lit;
        for (const ViewmodelPart& part : hands.parts) {
            const Matrix transform = partTransform(part);
            // CLIMAX (V10): Gabri's lantern is the licensed camp lantern,
            // hung by its ring at the placeholder cage's own bail.
            if (lantern && isViewmodelShieldMeshId(part.meshId)) {
                ViewmodelPart plumb = part;
                plumb.rotation = Vec3{0.0F, part.rotation.y, 0.0F};
                const Vector3 bail = Vector3Transform(
                    Vector3{kViewmodelShieldGrip.x, kViewmodelShieldGrip.y, kViewmodelShieldGrip.z}, partTransform(plumb));
                if (drawLicensedLantern(hands, bail, part.rotation.y, stats)) {
                    continue;
                }
            }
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

void Backend::Impl::drawLanternFromHand(const ViewmodelInstance& hands, RigModel& rig, const Matrix& rigFull,
                                        SceneStats& stats) {
    // PHASE 15 G1: GABRI'S LANTERN, HUNG FROM THE HAND THAT HOLDS IT. The
    // lantern part is posed for the placeholder's carry; here it keeps that
    // turn and is moved so its bail (kViewmodelShieldGrip, the mesh's own
    // grip point) sits at the licensed left hand -- the clip's posed bone,
    // or the bind pose's -- and hangs below the fist.
    const ViewmodelPart* found = nullptr;
    for (const ViewmodelPart& part : hands.parts) {
        if (isViewmodelShieldMeshId(part.meshId)) {
            found = &part;
            break;
        }
    }
    if (found == nullptr) {
        return;
    }
    if (rig.handLBone < 0 && rig.model.skeleton.bones != nullptr) {
        for (int b = 0; b < rig.model.skeleton.boneCount; ++b) {
            if (std::string_view(rig.model.skeleton.bones[b].name) == "Hand_L") {
                rig.handLBone = b;
                break;
            }
        }
    }
    if (rig.handLBone < 0) {
        return;
    }
    // The palm: the wrist bone and the roots of the fingers it carries,
    // averaged -- the bail sits in the closed fist, not at the cuff.
    const Transform* pose = rig.model.currentPose != nullptr ? rig.model.currentPose : rig.model.skeleton.bindPose;
    Vector3 palm = pose[rig.handLBone].translation;
    float joints = 1.0F;
    for (int b = 0; b < rig.model.skeleton.boneCount; ++b) {
        if (rig.model.skeleton.bones[b].parent == rig.handLBone) {
            palm = Vector3Add(palm, pose[b].translation);
            joints += 1.0F;
        }
    }
    const Vector3 hand = Vector3Transform(Vector3Scale(palm, 1.0F / joints), rigFull);
    ViewmodelPart hung = *found;
    hung.rotation = Vec3{0.0F, found->rotation.y, 0.0F};  // it hangs plumb from the bail
    const Vector3 bail = Vector3Transform(Vector3{kViewmodelShieldGrip.x, kViewmodelShieldGrip.y, kViewmodelShieldGrip.z},
                                          partTransform(hung));
    // The skin of the closed fist sits up and out of its bones' roots (the
    // licensed arms' knuckles are thick): the bail goes into the curl of
    // the fingers, where you see it, not at the joint centres.
    constexpr float kFistRight = 0.03F;
    constexpr float kFistUp = 0.045F;
    hung.position = Vec3{hung.position.x + (hand.x - bail.x) + kFistRight, hung.position.y + (hand.y - bail.y) + kFistUp,
                         hung.position.z + (hand.z - bail.z)};
    const Matrix transform = partTransform(hung);
    if (drawLicensedLantern(hands, Vector3{hand.x + kFistRight, hand.y + kFistUp, hand.z}, found->rotation.y, stats)) {
        return;  // CLIMAX (V10)
    }
    std::vector<unsigned char> lit;
    const auto cached = meshes.find(hung.meshId);
    if (cached != meshes.end()) {
        lightViewmodelPart(cached->second, transform, 0.96F, lit);
    }
    if (drawMeshWith(hung.meshId, 0, hung.tint, transform, stats, kSurfaceLit, true)) {
        ++stats.viewmodelPartsDrawn;
    }
}

bool Backend::Impl::drawLicensedLantern(const ViewmodelInstance& hands, Vector3 ring, float yaw, SceneStats& stats) {
    // CLIMAX (V10): THE CAMP LANTERN ITSELF. The licensed model the quay
    // hangs and Gabri held out through the bars (its origin is its ring),
    // hung plumb by that ring at `ring` in view space, the glass its own
    // light. False (draw the placeholder) when the row or the file is
    // missing.
    if (hands.lanternPiece < 0 || sceneNow == nullptr ||
        static_cast<std::size_t>(hands.lanternPiece) >= sceneNow->pieces.size()) {
        return false;
    }
    StaticModel* lamp = staticFor(sceneNow->pieces[static_cast<std::size_t>(hands.lanternPiece)]);
    if (lamp == nullptr || !lamp->loaded) {
        return false;
    }
    const float s = hands.lanternScale;
    // The bail between the knuckles, the cage hung clear of the forearm that
    // comes up from under the frame -- not behind the sleeve.
    constexpr float kClearOfSleeve = 0.075F;
    const Matrix place = MatrixMultiply(MatrixMultiply(MatrixScale(s, s, s), MatrixRotateY(yaw + 0.35F)),
                                        MatrixTranslate(ring.x + kClearOfSleeve, ring.y, ring.z - 0.02F));
    const Matrix full = MatrixMultiply(lamp->model.transform, place);
    // The light the hands stand in on the metal; the glass at the pane's own
    // colour, unlit by anything but itself.
    const Color metal = colourOf(hands.tint);
    // The hands' own rule (drawMeshWith's `plain`): no world light, no fog
    // in view space -- the colours are already the light at the eye.
    const bool unlitSwitch = scene.id != 0 && shadingNow.lightMix > 0.0F && sceneLit.unlit >= 0;
    if (unlitSwitch) {
        const float on = 1.0F;
        SetShaderValue(scene, sceneLit.unlit, &on, SHADER_UNIFORM_FLOAT);
    }
    for (int i = 0; i < lamp->model.meshCount; ++i) {
        const int m = lamp->model.meshMaterial[i];
        if (m < 0 || m >= lamp->model.materialCount) {
            continue;
        }
        // A copy of the maps, not the model's own: Material::maps is a
        // pointer, and the glass and the cage share one material -- writing
        // through it put the pane's blank texture on every lantern after.
        constexpr int kMaps = 12;  // raylib's MAX_MATERIAL_MAPS (config.h, not exported)
        MaterialMap maps[kMaps];
        std::copy_n(lamp->model.materials[m].maps, kMaps, maps);
        Material worn = lamp->model.materials[m];
        worn.maps = maps;
        worn.shader = scene.id != 0 ? scene : material.shader;  // unlit below: no world lights in view space
        const auto at = static_cast<std::size_t>(i);
        const bool pane = at < lamp->glass.size() && lamp->glass[at];
        if (pane) {
            worn.maps[MATERIAL_MAP_DIFFUSE].texture = defaultTexture;
            worn.maps[MATERIAL_MAP_DIFFUSE].color = colourOf(hands.lanternPane);
        } else {
            const Color base = lamp->baseColour[static_cast<std::size_t>(m)];
            const auto mul = [](unsigned char a, unsigned char b) {
                return static_cast<unsigned char>((static_cast<unsigned>(a) * static_cast<unsigned>(b) + 127U) / 255U);
            };
            worn.maps[MATERIAL_MAP_DIFFUSE].color = Color{mul(base.r, metal.r), mul(base.g, metal.g), mul(base.b, metal.b), 255};
        }
        DrawMesh(lamp->model.meshes[i], worn, full);
        stats.trianglesDrawn += static_cast<std::size_t>(lamp->model.meshes[i].triangleCount);
    }
    if (unlitSwitch) {
        const float off = 0.0F;
        SetShaderValue(scene, sceneLit.unlit, &off, SHADER_UNIFORM_FLOAT);
    }
    ++stats.viewmodelPartsDrawn;
    return true;
}

}  // namespace granadad::render3d
