#include "internal.hpp"

#include <optional>

#include "granadad/render/perf_log.hpp"

// THE 3D PASS: INSTANCES AND BODIES.

namespace granadad::render3d {

using namespace rl;

bool Backend::Impl::drawMeshWith(std::uint32_t meshId, std::uint32_t textureId, const Rgba8& tint,
                  const Matrix& transform, SceneStats& stats, std::uint8_t surface, bool plain) {
    const auto mesh = meshes.find(meshId);
    if (mesh == meshes.end()) {
        return false;
    }
    const CachedMesh& cached = mesh->second;
    // THE SHADOW PASS draws what the colour pass draws, through the depth
    // shader: nothing is counted, nothing is textured, and the sky, the water
    // and the far ring cast none.
    if (depthOverride != nullptr) {
        if (surface != kSurfaceLit) {
            return false;
        }
        const Shader keep = material.shader;
        material.shader = *depthOverride;
        drawMeshLean(cached.mesh, material, transform);
        material.shader = keep;
        return true;
    }
    const bool litFrame = shadingNow.lightMix > 0.0F;
    material.maps[MATERIAL_MAP_DIFFUSE].color = colourOf(tint);
    material.maps[MATERIAL_MAP_DIFFUSE].texture = defaultTexture;
    float cell[2] = {0.0F, 0.0F};
    if (textureId != 0) {
        const auto texture = textures.find(textureId);
        if (texture != textures.end()) {
            material.maps[MATERIAL_MAP_DIFFUSE].texture = texture->second.texture;
            cell[0] = texture->second.tileU;
            cell[1] = texture->second.tileV;
        }
    }
    // THE SKY: the dome through the sky shader, from the description's colours.
    if (surface == kSurfaceSky && sky.id != 0 && shadingNow.skyShader) {
        material.shader = sky;
        drawMeshLean(cached.mesh, material, transform);
        material.shader = scene;
        ++stats.instancesDrawn;
        stats.trianglesDrawn += static_cast<std::size_t>(cached.mesh.triangleCount);
        return true;
    }
    // THE HARBOUR: through the water shader, lit by the lights that reach it.
    if (surface == kSurfaceWater && water.id != 0 && litFrame) {
        setDrawLights(water, waterLit, cached.lo, cached.hi);
        material.shader = water;
        drawMeshLean(cached.mesh, material, transform);
        material.shader = scene;
        ++stats.instancesDrawn;
        stats.trianglesDrawn += static_cast<std::size_t>(cached.mesh.triangleCount);
        return true;
    }
    // A tiling atlas tells the scene shader the size of one cell; every
    // other texture leaves it at zero and is sampled as it always was.
    if (scene.id != 0 && sceneAtlasCell >= 0) {
        SetShaderValue(scene, sceneAtlasCell, cell, SHADER_UNIFORM_VEC2);
    }
    // The skyline ring and the hands wear their own colours: no light, no fog.
    const bool unlit = litFrame && (surface == kSurfaceFar || plain);
    if (scene.id != 0 && litFrame) {
        if (unlit) {
            const float on = 1.0F;
            SetShaderValue(scene, sceneLit.unlit, &on, SHADER_UNIFORM_FLOAT);
        } else {
            // Bounds in scene space: the mesh's own, moved by the instance's
            // transform (the identity for a chunk; a placeholder body is
            // turned and scaled, so its box is the sphere round its middle).
            const Vector3 middle = Vector3Transform(
                Vector3{0.5F * (cached.lo.x + cached.hi.x), 0.5F * (cached.lo.y + cached.hi.y),
                        0.5F * (cached.lo.z + cached.hi.z)},
                transform);
            const float spanX = cached.hi.x - cached.lo.x;
            const float spanY = cached.hi.y - cached.lo.y;
            const float spanZ = cached.hi.z - cached.lo.z;
            const float scaleOf = std::sqrt(transform.m0 * transform.m0 + transform.m1 * transform.m1 +
                                            transform.m2 * transform.m2);
            const float radius = 0.5F * std::sqrt(spanX * spanX + spanY * spanY + spanZ * spanZ) *
                                 std::max(scaleOf, 0.0001F);
            const bool identity = std::abs(scaleOf - 1.0F) < 1e-4F && std::abs(transform.m12) < 1e-4F &&
                                  std::abs(transform.m13) < 1e-4F && std::abs(transform.m14) < 1e-4F;
            if (identity) {
                setDrawLights(scene, sceneLit, cached.lo, cached.hi);
            } else {
                setDrawLights(scene, sceneLit, Vec3{middle.x - radius, middle.y - radius, middle.z - radius},
                              Vec3{middle.x + radius, middle.y + radius, middle.z + radius});
            }
        }
    }
    drawMeshLean(cached.mesh, material, transform);  // PHASE 15+ (LANE P)
    if (unlit && scene.id != 0) {
        const float off = 0.0F;
        SetShaderValue(scene, sceneLit.unlit, &off, SHADER_UNIFORM_FLOAT);
    }
    // The cell goes back to zero: a glTF piece drawn after a chunk through the
    // same shader must not be sampled as a tiling atlas.
    if (scene.id != 0 && sceneAtlasCell >= 0 && cell[0] > 0.0F) {
        const float none[2] = {0.0F, 0.0F};
        SetShaderValue(scene, sceneAtlasCell, none, SHADER_UNIFORM_VEC2);
    }
    ++stats.instancesDrawn;
    stats.trianglesDrawn += static_cast<std::size_t>(cached.mesh.triangleCount);
    return true;
}

bool Backend::Impl::drawInstance(const Instance& instance, SceneStats& stats) {
    // Scale, then yaw, then place. Yaw is clockwise-from-above in the
    // description and raylib's Y rotation is counter-clockwise, hence
    // the sign -- see scene.hpp on the frame.
    Matrix scaled = MatrixScale(instance.scale, instance.scale, instance.scale);
    if (instance.roll != 0.0F) {
        // PHASE 15 (F3): a hung body turns about its own forward axis first.
        scaled = MatrixMultiply(scaled, MatrixRotateZ(instance.roll));
    }
    const Matrix transform = MatrixMultiply(MatrixMultiply(scaled, MatrixRotateY(-instance.yaw)),
                                            MatrixTranslate(instance.position.x, instance.position.y,
                                                            instance.position.z));
    return drawMeshWith(instance.meshId, instance.textureId, instance.tint, transform, stats,
                        instance.surface);
}

bool Backend::Impl::drawFigure(const ActorInstance& actor, SceneStats& stats) {
    const auto found = meshes.find(actor.instance.meshId);
    if (found == meshes.end() || found->second.bones.empty()) {
        return false;
    }
    CachedMesh& cached = found->second;
    const std::size_t count = static_cast<std::size_t>(cached.mesh.vertexCount);
    const int bytes = cached.mesh.vertexCount * 3 * static_cast<int>(sizeof(float));
    const bool posing = actor.skinned && cached.joints.size() == kFigureBoneCount + 1 && cached.mesh.vboId != nullptr;
    FigurePose pose{};
    if (posing) {
        pose = evaluateFigurePose(cached.joints.data(), actor.clip, actor.clipFrame);
        // PHASE 15+ (LANE P): already on the card (this body in the shadow
        // pass, or another of its look on the same frame) -- draw it as is.
        const std::uint64_t key =
            figurePoseKey(static_cast<std::uint32_t>(actor.clip), actor.clipFrame);
        if (!cached.posed || cached.poseKey != key) {
            skinPositions.resize(count * 3);
            skinNormals.resize(count * 3);
            skinFigure(cached.restPositions.data(), cached.restNormals.data(), cached.bones.data(),
                       count, cached.joints.data(), pose, skinPositions.data(), skinNormals.data());
            UpdateMeshBuffer(cached.mesh, 0, skinPositions.data(), bytes, 0);
            UpdateMeshBuffer(cached.mesh, 2, skinNormals.data(), bytes, 0);
            cached.posed = true;
            cached.poseKey = key;
        }
        if (depthOverride == nullptr) {
            ++stats.actorsSkinned;
        }
    } else if (cached.posed && cached.mesh.vboId != nullptr) {
        // The far draw: the rest pose, put back for every body of this look
        // that is not near enough to be posed.
        UpdateMeshBuffer(cached.mesh, 0, cached.restPositions.data(), bytes, 0);
        UpdateMeshBuffer(cached.mesh, 2, cached.restNormals.data(), bytes, 0);
        cached.posed = false;
    }
    const bool drawn = drawInstance(actor.instance, stats);
    if (drawn && depthOverride == nullptr) {
        ++stats.actorsDrawn;
    }
    // PHASE 9: what the body wears over its clothes, posed by the body's
    // own pose (the same skeleton, the same rest joints).
    drawKit(actor, posing ? &pose : nullptr, stats);
    return true;
}

void Backend::Impl::drawKit(const ActorInstance& actor, const FigurePose* pose, SceneStats& stats) {
    if (actor.gearKey == 0U || !isFigureMeshId(actor.instance.meshId)) {
        return;
    }
    const bool far = isFarFigureMeshId(actor.instance.meshId);
    const std::uint32_t id =
        figureKitMeshId(ActorLook::fromKey(actor.lookKey), GearLook::fromKey(actor.gearKey), far);
    const auto found = meshes.find(id);
    if (found == meshes.end()) {
        return;
    }
    CachedMesh& kit = found->second;
    const int bytes = kit.mesh.vertexCount * 3 * static_cast<int>(sizeof(float));
    if (pose != nullptr && !kit.bones.empty() && kit.joints.size() == kFigureBoneCount + 1 &&
        kit.mesh.vboId != nullptr) {
        // PHASE 15+ (LANE P): the kit rides the body's pose, keyed the same.
        const std::uint64_t key =
            figurePoseKey(static_cast<std::uint32_t>(actor.clip), actor.clipFrame);
        if (!kit.posed || kit.poseKey != key) {
            const std::size_t count = static_cast<std::size_t>(kit.mesh.vertexCount);
            skinPositions.resize(count * 3);
            skinNormals.resize(count * 3);
            skinFigure(kit.restPositions.data(), kit.restNormals.data(), kit.bones.data(), count,
                       kit.joints.data(), *pose, skinPositions.data(), skinNormals.data());
            UpdateMeshBuffer(kit.mesh, 0, skinPositions.data(), bytes, 0);
            UpdateMeshBuffer(kit.mesh, 2, skinNormals.data(), bytes, 0);
            kit.posed = true;
            kit.poseKey = key;
        }
    } else if (kit.posed && kit.mesh.vboId != nullptr) {
        UpdateMeshBuffer(kit.mesh, 0, kit.restPositions.data(), bytes, 0);
        UpdateMeshBuffer(kit.mesh, 2, kit.restNormals.data(), bytes, 0);
        kit.posed = false;
    }
    Instance worn = actor.instance;
    worn.meshId = id;
    drawInstance(worn, stats);
}

void Backend::Impl::drawActor(const ActorInstance& actor, SceneStats& stats) {
    // PHASE 9: a body in kit is the procedural figure in every build -- the
    // glb rigs carry no props, no shields and no jacks, and a bouncer whose
    // cudgel vanished on the machine with the licensed art would be a
    // different picture from the gate's.
    RigModel* rig = actor.gearKey != 0U ? nullptr : rigFor(actor.rig);
    if (rig == nullptr || !rig->loaded) {
        if (drawFigure(actor, stats)) {
            return;
        }
        if (drawInstance(actor.instance, stats)) {
            ++stats.actorsDrawn;
            // The far figure is drawn at rest, and so is its kit.
            drawKit(actor, nullptr, stats);
        }
        return;
    }
    // PHASE 15+ (LANE P): the crowd skinned on the GPU (skin_gpu.cpp); the
    // path below is the CPU's, for a rig the skin shaders cannot hold.
    if (gpuSkinReady(*rig) && drawActorGpu(actor, *rig, stats)) {
        return;
    }
    // A glb has no talk clip unless the export grew one: it stands and idles.
    int clipIndex = static_cast<int>(actor.clip);
    if (clipIndex >= rig->clipCount) {
        clipIndex = 0;
    }
    // R3-BODIES: where the export would play its clip 0 (a fighter's
    // crouch), the rig's own standing idle (dress_pass.cpp).
    const bool standing = clipIndex == 0 && ensureStandIdle(*rig);
    if (actor.skinned && clipIndex < rig->clipCount) {
        const ModelAnimation& clip = standing ? rig->stand : rig->clips[clipIndex];
        if (clip.keyframeCount > 0) {
            // A looping clip wraps (raylib does the modulo); a one-shot
            // holds its last keyframe -- a corpse stays down.
            const auto length = static_cast<std::uint32_t>(clip.keyframeCount);
            const std::uint32_t frame = actorClipOneShot(actor.clip) && clipIndex == static_cast<int>(actor.clip)
                                            ? std::min(actor.clipFrame, length - 1U)
                                            : actor.clipFrame % length;
            // PHASE 15+ (LANE P): raylib skins every vertex on the CPU per
            // call; a pose the model already holds is drawn as it stands.
            // The shadow map reads depth alone, so it poses the positions;
            // the picture adds the normals for the same pose.
            const std::uint64_t key =
                figurePoseKey(static_cast<std::uint32_t>(standing ? rig->clipCount : clipIndex), frame);
            const bool wantNormals = depthOverride == nullptr;
            const bool samePose = rig->posed && rig->poseKey == key;
            if (!samePose) {
                poseRigModel(*rig, clip, static_cast<int>(frame), true, wantNormals);
                rig->posed = true;
                rig->poseKey = key;
                rig->normalsPosed = wantNormals;
            } else if (wantNormals && !rig->normalsPosed) {
                poseRigModel(*rig, clip, static_cast<int>(frame), false, true);
                rig->normalsPosed = true;
            }
            ++stats.actorsSkinned;
        }
    } else if ((rig->posed || !rig->restSet) && rig->clipCount > 0) {
        // The far draw: the rest pose, put back once and shared by every
        // unskinned body of this kind after it (they are drawn after the
        // skinned ones -- see drawScene). R3: standing, and put on the
        // first time too -- a far body drawn before any near one stood in
        // the export's T.
        poseRigModel(*rig, rigAnim(*rig, ensureStandIdle(*rig) ? rig->clipCount : 0), 0, true, true);
        rig->posed = false;
        rig->normalsPosed = false;
        rig->restSet = true;
    }
    const Instance& instance = actor.instance;
    // A glb rig draws through raylib's own default shader unless it is given
    // ours for the draw: the depth shader in the shadow pass, the scene shader
    // (lit by the lights round the body, fogged) in the colour pass. Put back
    // after, so UnloadModel never frees a shader that is shared.
    // (PHASE 15+ LANE P: kept in the backend's own scratch, never a fresh
    // vector per body per pass.)
    std::vector<Shader>& kept = keptShaders;
    kept.clear();
    const Shader* wear = depthOverride != nullptr ? depthOverride : (scene.id != 0 ? &scene : nullptr);
    if (wear != nullptr) {
        for (int i = 0; i < rig->model.materialCount; ++i) {
            kept.push_back(rig->model.materials[i].shader);
            rig->model.materials[i].shader = *wear;
        }
        if (depthOverride == nullptr) {
            const float reach = 1.6F * instance.scale + 0.5F;
            setDrawLights(scene, sceneLit,
                          Vec3{instance.position.x - reach, instance.position.y - 0.5F, instance.position.z - reach},
                          Vec3{instance.position.x + reach, instance.position.y + 2.5F * instance.scale + 0.5F,
                               instance.position.z + reach});
        }
    }
    // PHASE 15 G1: the roll (the Hanging Hall's half turn) on the glb too,
    // about the rig's own forward axis before the yaw -- the figure's rule.
    const Matrix unrolled = rig->model.transform;
    if (instance.roll != 0.0F) {
        rig->model.transform = MatrixMultiply(unrolled, MatrixRotateZ(instance.roll));
    }
    // R3-BODIES: the dress -- the girth across x and z, the dyes for this
    // draw only, and the layers on the pose just drawn.
    const ActorDress dress = ActorDress::fromKey(actor.dressKey);
    const float girth = dressGirth(dress.girth);
    const Vector3 scale{instance.scale * girth, instance.scale, instance.scale * girth};
    const float turn = -(instance.yaw + kGltfForwardYaw) * kRadToDeg;
    const bool dyed = depthOverride == nullptr && actor.dressKey != 0U;
    if (dyed) {
        applyDressDyes(actorRigFile(actor.rig), actor.dressKey, true, false);
    }
    const Matrix full = MatrixMultiply(
        MatrixMultiply(MatrixMultiply(rig->model.transform, MatrixScale(scale.x, scale.y, scale.z)),
                       MatrixRotate(Vector3{0.0F, 1.0F, 0.0F}, turn / kRadToDeg)),
        MatrixTranslate(instance.position.x, instance.position.y, instance.position.z));
    drawModelLean(rig->model, vec(instance.position), Vector3{0.0F, 1.0F, 0.0F}, turn, scale,
                colourOf(instance.tint));
    if (dyed) {
        applyDressDyes(actorRigFile(actor.rig), actor.dressKey, false, false);
    }
    rig->model.transform = unrolled;
    if (dress.layers != 0U) {
        drawDressLayers(*rig, dress, full, instance.tint, rig->model.boneMatrices, false, stats);
    }
    for (std::size_t i = 0; i < kept.size(); ++i) {
        rig->model.materials[i].shader = kept[i];
    }
    if (depthOverride != nullptr) {
        return;
    }
    ++stats.actorsDrawn;
    ++stats.instancesDrawn;
    for (int i = 0; i < rig->model.meshCount; ++i) {
        stats.trianglesDrawn += static_cast<std::size_t>(rig->model.meshes[i].triangleCount);
    }
}

SceneStats Backend::drawScene(const SceneDescription& scene) {
    SceneStats stats;
    Impl& impl = *impl_;
    impl.ensureMaterial();
    impl.applyShading(scene.shading);

    // Uploads first, outside the 3D pass: a mesh whose version moved is
    // replaced whole (a recolour is a re-upload; cheap at chunk size).
    // (PHASE 15+ LANE P: each pass below is timed into --perf-log's frame
    // when one is running, and is one branch when not.)
    std::optional<render::perf::Scope> timed(std::in_place, render::perf::Section::Uploads);
    for (const MeshData& data : scene.meshes) {
        if (data.vertexCount() == 0 || data.triangleCount() == 0) {
            continue;
        }
        auto found = impl.meshes.find(data.id);
        if (found != impl.meshes.end() && found->second.version == data.version) {
            continue;
        }
        if (found != impl.meshes.end()) {
            UnloadMesh(found->second.mesh);
            impl.meshes.erase(found);
        }
        CachedMesh cached;
        cached.version = data.version;
        cached.mesh = uploadMesh(data);
        if (!data.bones.empty() && data.normals.size() == data.positions.size() &&
            data.boneRest.size() >= (kFigureBoneCount + 1) * 3) {
            // PHASE 6: a person: the rest arrays and joints, for posing.
            cached.restPositions = data.positions;
            cached.restNormals = data.normals;
            cached.bones = data.bones;
            for (std::size_t j = 0; j < kFigureBoneCount + 1; ++j) {
                cached.joints.push_back(
                    Vec3{data.boneRest[j * 3], data.boneRest[j * 3 + 1], data.boneRest[j * 3 + 2]});
            }
        }
        {
            Vec3 lo{std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
                    std::numeric_limits<float>::max()};
            Vec3 hi{std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest(),
                    std::numeric_limits<float>::lowest()};
            for (std::size_t v = 0; v + 2 < data.positions.size(); v += 3) {
                lo.x = std::min(lo.x, data.positions[v]);
                lo.y = std::min(lo.y, data.positions[v + 1]);
                lo.z = std::min(lo.z, data.positions[v + 2]);
                hi.x = std::max(hi.x, data.positions[v]);
                hi.y = std::max(hi.y, data.positions[v + 1]);
                hi.z = std::max(hi.z, data.positions[v + 2]);
            }
            cached.lo = lo;
            cached.hi = hi;
        }
        impl.meshes.emplace(data.id, cached);
        ++stats.meshesUploaded;
    }
    for (const TextureData& data : scene.textures) {
        if (data.width <= 0 || data.height <= 0 ||
            data.pixels.size() != static_cast<std::size_t>(data.width) *
                                      static_cast<std::size_t>(data.height) * 4U) {
            continue;
        }
        auto found = impl.textures.find(data.id);
        if (found != impl.textures.end() && found->second.version == data.version) {
            continue;
        }
        if (found != impl.textures.end()) {
            UnloadTexture(found->second.texture);
            impl.textures.erase(found);
        }
        CachedTexture cached;
        cached.version = data.version;
        cached.texture = uploadTexture(data);
        cached.tileU = data.tileU;
        cached.tileV = data.tileV;
        impl.textures.emplace(data.id, cached);
        ++stats.texturesUploaded;
    }

    // PHASE 5: the lights the draws pick from, the shadow map the sun or the
    // moon draws first, and the uniforms every lit shader shares.
    impl.sceneNow = &scene;
    impl.eyeNow = scene.camera.position;
    impl.ensureBlendShader();
    // PHASE 15+ (LANE P): every placed piece's model and transform, once,
    // for both passes (counted with the pieces).
    timed.reset();
    timed.emplace(render::perf::Section::Pieces);
    impl.prepareStatics(scene);
    timed.reset();
    timed.emplace(render::perf::Section::Shadows);
    impl.gpuMark(Backend::Impl::kGpuShadowsStart);  // PHASE 15+ (LANE P): perf log only
    impl.renderShadows(scene);
    impl.gpuMark(Backend::Impl::kGpuShadowsEnd);
    impl.applyShadows();
    timed.reset();
    timed.emplace(render::perf::Section::World);

    Camera3D camera{};
    camera.position = vec(scene.camera.position);
    camera.target = vec(scene.camera.target);
    {
        // CLIMAX (V7, round 2): out of a placed prop the tile grid can't see
        // -- the eye and its aim move together.
        const Vector3 clear = impl.eyeClearOfProps(camera.position);
        const Vector3 shift = Vector3Subtract(clear, camera.position);
        camera.position = clear;
        camera.target = Vector3Add(camera.target, shift);
    }
    camera.up = vec(scene.camera.up);
    camera.fovy = scene.camera.fovyDegrees;
    camera.projection = CAMERA_PERSPECTIVE;

    BeginMode3D(camera);
    // PHASE 15+ (LANE P): the view's frustum, for drawStatic's cull.
    impl.frustumNow = frustumOf(MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection()));
    impl.frustumLive = true;
    impl.prepareRoomCull(scene);
    for (const Instance& instance : scene.instances) {
        impl.drawInstance(instance, stats);
    }
    // The building pieces over the chunks, opaque now, glass and water held
    // back until the people are in.
    timed.reset();
    timed.emplace(render::perf::Section::Pieces);
    impl.ensureBlendShader();
    impl.deferred.clear();
    impl.halos.clear();
    impl.lateGlass.clear();
    impl.instLive = impl.beginInstanced();  // PHASE 15+ (LANE P)
    for (const StaticInstance& piece : scene.statics) {
        impl.drawStatic(piece, scene, stats);
    }
    impl.flushInstanced();
    impl.instLive = false;
    impl.frustumLive = false;
    impl.roomCull.live = false;
    timed.reset();
    timed.emplace(render::perf::Section::People);
    // The people, after the world: the skinned (near) bodies first so a
    // rig's one shared model is posed per body and then put back to rest
    // ONCE for every far body of its kind. Draw order within each set is
    // the description's own -- the depth buffer sorts the picture.
    for (const ActorInstance& actor : scene.actors) {
        if (actor.skinned) {
            impl.drawActor(actor, stats);
        }
    }
    for (const ActorInstance& actor : scene.actors) {
        if (!actor.skinned) {
            impl.drawActor(actor, stats);
        }
    }
    timed.reset();
    timed.emplace(render::perf::Section::Late);
    for (const DeferredMesh& late : impl.deferred) {
        impl.drawStaticMesh(*late.model, late.mesh, late.transform, late.tints, late.mirrored, stats);
    }
    impl.deferred.clear();
    // WEATHER: the veils, last of all inside the pass -- translucent shells
    // round the eye through the same mesh path as any instance (vertex
    // alpha, straight over, the depth test still on), so what stands inside
    // a shell is clear of it and what stands beyond is seen through it.
    // After the people and the glass so a body in the fog is in the fog.
    // The veils write no depth: the halos and the bright glass below are
    // depth-tested against the WORLD, not against a shell of fog round the
    // eye (a shell that wrote depth culled every halo past it, and in a fog
    // the lamps went out before the walls they lit -- the round-two
    // player's fourth).
    rlDisableDepthMask();
    for (const Instance& veil : scene.veils) {
        impl.drawInstance(veil, stats);
    }
    // The bright glass once more at the fog's share of it
    // (StaticInstance::pane.a), so a lamp's light is seen further into a
    // fog than the wall round it -- and THEN the halos, over the glass as
    // over everything (the round-three auditor's first: glass drawn after
    // the halos cut a pane-shaped hole in every glow).
    for (const DeferredMesh& late : impl.lateGlass) {
        impl.drawLateGlass(late, stats);
    }
    impl.lateGlass.clear();
    for (const DeferredMesh& glow : impl.halos) {
        impl.drawStaticMesh(*glow.model, glow.mesh, glow.transform, glow.tints, glow.mirrored, stats);
    }
    impl.halos.clear();
    rlEnableDepthMask();
    impl.endLean();  // PHASE 15+ (LANE P): the lean draws' one teardown
    impl.preparedFrom = nullptr;  // PHASE 15+ (LANE P): this frame's only
    EndMode3D();
    // The hands, last, in their own pass over everything.
    timed.reset();
    timed.emplace(render::perf::Section::Hands);
    impl.drawViewmodel(scene.viewmodel, stats);
    timed.reset();
    impl.sceneNow = nullptr;
    stats.rigModelsLoaded = impl.rigsLoaded();
    stats.staticModelsLoaded = impl.staticsLoaded();
    // The material never keeps hold of a cached texture between passes:
    // UnloadMaterial would otherwise free it a second time at teardown.
    impl.material.maps[MATERIAL_MAP_DIFFUSE].texture = impl.defaultTexture;
    impl.material.maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
    return stats;
}

void Backend::drawOverlay(const render::Framebuffer& overlay, bool pixelsChanged) {
    Impl& impl = *impl_;
    impl.resolveScene();
    const int width = overlay.width();
    const int height = overlay.height();
    if (impl.overlay.id == 0 || impl.overlayWidth != width || impl.overlayHeight != height) {
        if (impl.overlay.id != 0) {
            UnloadTexture(impl.overlay);
        }
        Image image{};
        image.data = const_cast<std::uint32_t*>(overlay.pixels().data());
        image.width = width;
        image.height = height;
        image.mipmaps = 1;
        image.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
        impl.overlay = LoadTextureFromImage(image);
        // Nearest neighbour, always. The chunkiness is the art direction.
        SetTextureFilter(impl.overlay, TEXTURE_FILTER_POINT);
        impl.overlayWidth = width;
        impl.overlayHeight = height;
    } else if (pixelsChanged) {
        UpdateTexture(impl.overlay, overlay.pixels().data());
    }

    const OverlayPlacement placement = overlayPlacement(width, height);
    const Rectangle source{0.0F, 0.0F, static_cast<float>(width), static_cast<float>(height)};
    const Rectangle dest{static_cast<float>(placement.offsetX),
                         static_cast<float>(placement.offsetY),
                         static_cast<float>(width * placement.scale),
                         static_cast<float>(height * placement.scale)};
    // Straight alpha over the scene: raylib's default blend mode.
    DrawTexturePro(impl.overlay, source, dest, Vector2{0.0F, 0.0F}, 0.0F, WHITE);
}

}  // namespace granadad::render3d
