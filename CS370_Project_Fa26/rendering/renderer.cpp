//
// Created by ethan on 11/18/2026.
//

#include "renderer.h"
#include <functional>
#include <vector>
#include "../nodes/scenenode.h"
#include "shaders.h"
#include "geometry.h"
#include "drawobjects.h"
#include "globals.h"
#include "hud.h"
#include "../nodes/meshcomponent.h"
#include "../nodes/lightcomponent.h"
#include "../nodes/cameracomponent.h"
#include "cameramath.h"
#include <unordered_set>
#include "../../common/shaderutils.h"
#include <cstdio>

Renderer::Renderer(SceneModel& model){}

void Renderer::initialize(int width, int height) {
    // Create geometry buffers
    build_geometry();
    build_textures();
    build_shaders();
    materialRenderer.initialize();

    // light UBO sized for the cap; filled from LightComponents each frame
    glGenBuffers(1, &lightBuffer);
    glBindBuffer(GL_UNIFORM_BUFFER, lightBuffer);
    glBufferData(GL_UNIFORM_BUFFER, MAX_LIGHTS * sizeof(LightUniform), nullptr, GL_DYNAMIC_DRAW);

    // depth-only pass from the light (common/shaders/shadow.*)
    ShaderInfo shadowShaders[] = { {GL_VERTEX_SHADER, "../../common/shaders/shadow.vert"},
                                   {GL_FRAGMENT_SHADER, "../../common/shaders/shadow.frag"}, {GL_NONE, nullptr} };
    shadowProgram = LoadShaders(shadowShaders);
    shadowProjLoc = glGetUniformLocation(shadowProgram, "light_proj_matrix");
    shadowCamLoc = glGetUniformLocation(shadowProgram, "light_cam_matrix");
    shadowModelLoc = glGetUniformLocation(shadowProgram, "model_matrix");
    shadowPosLoc = glGetAttribLocation(shadowProgram, "vPosition");

    lightGizmoMaterial.data.mode = MaterialMode::SolidColor;

    // material layers "camera:<node>" sample the camera's latest image
    materialRenderer.cameraImages = [this](const std::string& name) {
        MaterialRenderer::CameraImage image;
        const auto byName = cameraByName.find(name);
        if (byName == cameraByName.end() || byName->second == currentPassCamera) return image;   // missing / feedback
        const auto target = cameraTargets.find(byName->second);
        if (target == cameraTargets.end() || !target->second.color) return image;
        image.texture = target->second.color;
        image.screenSpace = target->second.screenSpace;
        return image;
    };
    create_outline_fbo(width, height);


    //open gl state
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glClearColor(backgroundColor[0], backgroundColor[1], backgroundColor[2], backgroundColor[3]);


}

void Renderer::resize(int width, int height) {
    create_outline_fbo(width, height);
}

void Renderer::render(SceneModel& model, int width, int height) {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    //get camera setup
    Camera& camera = model.get_active_camera();
    camera.update_matrices(width, height);

    //lights + shadow maps (once per frame), camera/mirror passes, then the main pass
    const ViewSetup mainView = ViewSetup::from_camera(camera, width, height);
    update_lights(model, width, height);
    render_camera_passes(model, mainView);
    glViewport(0, 0, width, height);
    draw_scene(model, mainView);
    draw_light_gizmos(model, mainView);
    draw_camera_gizmos(model, mainView);
    draw_selection_outline(model, camera, width, height);
    draw_translation_gizmo(model, camera, model.get_active_gizmo());

    glFlush();
}

void Renderer::draw_scene(SceneModel& model, const ViewSetup& view, const SceneNode* skip) {
    Scene* scene = model.get_active_scene();
    if (!scene) return;
    scene->for_each_enabled([&](SceneNode* node) {
        if (!node || node == skip) return;
        if (auto* mesh = node->get_component<MeshComponent>())
            draw_mesh(mesh, node->get_world_matrix(), view);
    });
}

void Renderer::draw_mesh(const MeshComponent* mesh, const mat4& modelMatrix, const ViewSetup& view) {
    if (!mesh || mesh->mesh == NO_MESH || !mesh->material) return;
    materialRenderer.draw(mesh->mesh, *mesh->material, modelMatrix, view);
}

void Renderer::forget_textures() {
    materialRenderer.forget_textures();
}

void Renderer::create_outline_fbo(const int width, const int height) {
    if (outlineFBO) {
        glDeleteFramebuffers(1, &outlineFBO);
        glDeleteTextures(1, &outlineMaskTex);
    }
    glGenFramebuffers(1, &outlineFBO);
    glGenTextures(1, &outlineMaskTex);

    glBindTexture(GL_TEXTURE_2D, outlineMaskTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, width, height, 0, GL_RED, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glBindFramebuffer(GL_FRAMEBUFFER, outlineFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, outlineMaskTex, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::draw_selection_outline(const SceneModel& model, const Camera& camera, int width, int height) {
    SceneNode* selected = model.get_selected();
    if (!selected || !selected->is_enabled_in_hierarchy()) return;

    // outline the selected node and every enabled mesh below it
    std::vector<std::pair<GLuint, vmath::mat4>> outlined;
    std::function<void(SceneNode*)> gather = [&](SceneNode* n) {
        if (!n->enabled) return;
        if (const auto* mc = n->get_component<MeshComponent>(); mc && mc->mesh != static_cast<GLuint>(-1))
            outlined.emplace_back(mc->mesh, n->get_world_matrix());
        for (const auto& child : n->children)
            gather(child.get());
    };
    gather(selected);
    if (outlined.empty()) return;

    //store background
    GLfloat prevClear[4];
    glGetFloatv(GL_COLOR_CLEAR_VALUE, prevClear);

    // Mask pass
    glBindFramebuffer(GL_FRAMEBUFFER, outlineFBO);
    glViewport(0, 0, width, height);
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    glDisable(GL_DEPTH_TEST);

    glUseProgram(maskProgram);
    glUniformMatrix4fv(maskProjMatLoc,  1, GL_FALSE, camera.get_proj_matrix());
    glUniformMatrix4fv(maskCamMatLoc,   1, GL_FALSE, camera.get_view_matrix());
    for (const auto& [mesh, modelMatrix] : outlined) {
        glUniformMatrix4fv(maskModelMatLoc, 1, GL_FALSE, modelMatrix);
        glBindVertexArray(VAOs[mesh]);
        glBindBuffer(GL_ARRAY_BUFFER, ObjBuffers[mesh][PosBuffer]);
        glVertexAttribPointer(maskVPos, posCoords, GL_FLOAT, GL_FALSE, 0, nullptr);
        glEnableVertexAttribArray(maskVPos);
        glDrawArrays(GL_TRIANGLES, 0, numVertices[mesh]);
    }

    // Edge pass
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width, height);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);

    glUseProgram(outlineProgram);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, outlineMaskTex);
    glUniform2f(outlineTexelSizeLoc, 1.0f / width, 1.0f / height);
    glUniform4f(outlineColorLoc, 0.85f, 0.55f, 0.25f, 1.0f);
    glUniform1f(outlineThicknessLoc, 1.0f);

    glBindVertexArray(fullscreenVAO);

    glBindBuffer(GL_ARRAY_BUFFER, fullscreenPosBuffer);
    glVertexAttribPointer(outlineVPos, posCoords, GL_FLOAT, GL_FALSE, 0, nullptr);
    glEnableVertexAttribArray(outlineVPos);

    glBindBuffer(GL_ARRAY_BUFFER, fullscreenTexBuffer);
    glVertexAttribPointer(outlineVTex, texCoords, GL_FLOAT, GL_FALSE, 0, nullptr);
    glEnableVertexAttribArray(outlineVTex);

    glDrawArrays(GL_TRIANGLES, 0, fullscreenNumVertices);

    glEnable(GL_DEPTH_TEST);
    glClearColor(prevClear[0], prevClear[1], prevClear[2], prevClear[3]); //restore background
}

void Renderer::draw_translation_gizmo(const SceneModel& model, const Camera& camera, GizmoAxis activeGizmo) {
    const SceneNode* selected = model.get_selected();
    if (!selected || !selected->is_enabled_in_hierarchy() || gizmoArrowVAO == 0) return;

    constexpr float size = 0.35f;
    constexpr float length = 1.0f;
    constexpr float offset = length * 2.0f;

    vmath::vec4 col = selected->get_world_matrix()[3];
    vmath::mat4 trans = vmath::translate(vmath::vec3(col[0], col[1], col[2]));
    vmath::mat4 transOffset = vmath::translate(0.0f, offset, 0.0f);
    vmath::mat4 scale = vmath::scale(size, length, size);

    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);

    vmath::vec4 xColor = (activeGizmo == GizmoAxis::X) ? vmath::vec4(1.0f, 0.6f, 0.6f, 1.0f) : vmath::vec4(1.0f, 0.15f, 0.15f, 1.0f);
    vmath::vec4 yColor = (activeGizmo == GizmoAxis::Y) ? vmath::vec4(0.6f, 1.0f, 0.6f, 1.0f) : vmath::vec4(0.15f, 1.0f, 0.15f, 1.0f);
    vmath::vec4 zColor = (activeGizmo == GizmoAxis::Z) ? vmath::vec4(0.6f, 0.7f, 1.0f, 1.0f) : vmath::vec4(0.2f, 0.4f, 1.0f, 1.0f);

    // X
    vmath::mat4 rotate = vmath::rotate(90.0f, vmath::vec3(0, 0, 1));
    vmath::mat4 modelMatrix = trans * rotate * transOffset * scale;
    draw_gizmo_arrow(xColor, camera, modelMatrix);

    // Y
    modelMatrix = trans * transOffset * scale;
    draw_gizmo_arrow(yColor, camera, modelMatrix);

    // Z
    rotate = vmath::rotate(-90.0f, vmath::vec3(1, 0, 0));
    modelMatrix = trans * rotate * transOffset * scale;
    draw_gizmo_arrow(zColor, camera, modelMatrix);

    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
}

HitResult Renderer::pick(SceneModel &model, float mx, float my) {
    HitResult result;

    const Camera& cam = model.get_active_camera();
    vmath::mat4 proj = cam.get_proj_matrix();
    vmath::mat4 view = cam.get_view_matrix();

    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    GLuint pickColorBuf;
    glGenBuffers(1, &pickColorBuf);

    std::vector<SceneNode*> pickables;
    if (const Scene* scene = model.get_active_scene()) {
        scene->for_each_enabled([&](SceneNode* n) {
            if (!n) return;
            if (auto* mesh = n->get_component<MeshComponent>()) {
                if (mesh->mesh != static_cast<GLuint>(-1))
                    pickables.push_back(n);
            }
        });
    }

    glUseProgram(colorProgram);
    glUniformMatrix4fv(colorProjMatLoc, 1, GL_FALSE, proj);
    glUniformMatrix4fv(colorCamMatLoc, 1, GL_FALSE, view);

    for (size_t i = 0; i < pickables.size(); ++i) {
        SceneNode* node = pickables[i];
        auto* meshComp = node->get_component<MeshComponent>();

        vmath::mat4 modelMat = node->get_world_matrix();
        glUniformMatrix4fv(colorModelMatLoc, 1, GL_FALSE, modelMat);

        vmath::vec4 col = index_to_color(static_cast<int>(i) + 1);
        std::vector<vmath::vec4> colors(numVertices[meshComp->mesh], col);

        glBindBuffer(GL_ARRAY_BUFFER, pickColorBuf);
        glBufferData(GL_ARRAY_BUFFER, colors.size() * sizeof(vmath::vec4),
                     colors.data(), GL_DYNAMIC_DRAW);


        draw_picking_object(meshComp->mesh, pickColorBuf, proj, view, modelMat);
    }

    // gizmo pass (same logic as the old hitdetection, using local proj/view)
    if (SceneNode* selected = model.get_selected(); selected && selected->is_enabled_in_hierarchy() && gizmoArrowVAO != 0) {
        glDisable(GL_DEPTH_TEST);

        constexpr float size = 0.75f;
        constexpr float length = 1.0f;
        constexpr float offset = length * 2.0f;

        // world position of the selected node
        vec4 col = selected->get_world_matrix()[3];
        const mat4 trans = translate(vec3(col[0], col[1], col[2]));
        const mat4 transOffset = translate(0.0f, offset, 0.0f);
        const mat4 scale = vmath::scale(size, length, size);

        mat4 rotate = vmath::rotate(90.0f, vec3(0,0,1));
        draw_pick_arrow(pickColorBuf, proj, view, trans * rotate * transOffset * scale, GizmoAxis::X);
        draw_pick_arrow(pickColorBuf, proj, view, trans * transOffset * scale, GizmoAxis::Y);
        rotate = vmath::rotate(-90.0f, vec3(1,0,0));
        draw_pick_arrow(pickColorBuf, proj, view, trans * rotate * transOffset * scale, GizmoAxis::Z);
    }

    unsigned char pixel[4];
    glReadPixels(static_cast<GLint>(mx), static_cast<GLint>(my), 1, 1,
                 GL_RGBA, GL_UNSIGNED_BYTE, pixel);

    int index = color_to_index(pixel[0], pixel[1], pixel[2]);
    glDeleteBuffers(1, &pickColorBuf);

    if (index == static_cast<int>(GizmoAxis::X) ||
        index == static_cast<int>(GizmoAxis::Y) ||
        index == static_cast<int>(GizmoAxis::Z)) {
        result.gizmo = static_cast<GizmoAxis>(index);
        result.node = model.get_selected();
    } else if (index > 0 && index <= static_cast<int>(pickables.size())) {
        result.node = pickables[index - 1];
    }

    glClearColor(backgroundColor[0], backgroundColor[1], backgroundColor[2], backgroundColor[3]);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    render(model, HUD::instance().get_screen_width(), HUD::instance().get_screen_height());
    return result;
}

void Renderer::draw_picking_object(GLuint mesh, GLuint colorBuffer, mat4 projMatrix, mat4 cameraMatrix, mat4 modelMatrix) {
    glUseProgram(colorProgram);
    glUniformMatrix4fv(colorProjMatLoc, 1, GL_FALSE, projMatrix);
    glUniformMatrix4fv(colorCamMatLoc, 1, GL_FALSE, cameraMatrix);
    glUniformMatrix4fv(colorModelMatLoc, 1, GL_FALSE, modelMatrix);

    glBindVertexArray(VAOs[mesh]);

    glBindBuffer(GL_ARRAY_BUFFER, ObjBuffers[mesh][PosBuffer]);
    glVertexAttribPointer(colorVPos, posCoords, GL_FLOAT, GL_FALSE, 0, nullptr);
    glEnableVertexAttribArray(colorVPos);

    glBindBuffer(GL_ARRAY_BUFFER, colorBuffer);
    glVertexAttribPointer(colorVCol, colCoords, GL_FLOAT, GL_FALSE, 0, nullptr);
    glEnableVertexAttribArray(colorVCol);

    glDrawArrays(GL_TRIANGLES, 0, numVertices[mesh]);
}

void Renderer::draw_pick_arrow(GLuint pickColorBuf, mat4 projMatrix, mat4 cameraMatrix, mat4 modelMatrix, GizmoAxis id) {
    vec4 c = index_to_color(static_cast<int>(id));

    vector<vec4> colors(gizmoArrowNumVerts, c);
    glBindBuffer(GL_ARRAY_BUFFER, pickColorBuf);
    glBufferData(GL_ARRAY_BUFFER, colors.size() * sizeof(vec4), colors.data(), GL_DYNAMIC_DRAW);

    glUseProgram(colorProgram);
    glUniformMatrix4fv(colorProjMatLoc,  1, GL_FALSE, projMatrix);
    glUniformMatrix4fv(colorCamMatLoc,   1, GL_FALSE, cameraMatrix);
    glUniformMatrix4fv(colorModelMatLoc, 1, GL_FALSE, modelMatrix);

    glBindVertexArray(gizmoArrowVAO);
    glBindBuffer(GL_ARRAY_BUFFER, gizmoArrowPosBuffer);
    glVertexAttribPointer(colorVPos, posCoords, GL_FLOAT, GL_FALSE, 0, nullptr);
    glEnableVertexAttribArray(colorVPos);

    glBindBuffer(GL_ARRAY_BUFFER, pickColorBuf);
    glVertexAttribPointer(colorVCol, colCoords, GL_FLOAT, GL_FALSE, 0, nullptr);
    glEnableVertexAttribArray(colorVCol);

    glDrawArrays(GL_TRIANGLES, 0, gizmoArrowNumVerts);
};


vmath::vec4 Renderer::index_to_color(int i) {
    return {
        ((i & 0xFF)      ) / 255.0f,
        ((i >> 8) & 0xFF ) / 255.0f,
        ((i >> 16) & 0xFF) / 255.0f,
        1.0f
    };
}

int Renderer::color_to_index(unsigned char r, unsigned char g, unsigned char b) {
    return r | (g << 8) | (b << 16);
}
// ---------------------------------------------------------------------------
// Lights: pack enabled LightComponents into the UBO and render one depth map per shadow caster.
// Lights with shadows off (and point lights) never get a shadow pass.

void Renderer::update_lights(SceneModel& model, int width, int height) {
    Scene* scene = model.get_active_scene();
    PackedLights packed = scene ? pack_lights(*scene) : PackedLights{};
    if (packed.overCap() && !warnedLightCap) {
        fprintf(stderr, "Renderer: %d lights enabled, only the first %d are used (MAX_LIGHTS)\n",
                packed.enabledCount, MAX_LIGHTS);
        warnedLightCap = true;
    }
    glBindBuffer(GL_UNIFORM_BUFFER, lightBuffer);
    if (!packed.lights.empty())
        glBufferSubData(GL_UNIFORM_BUFFER, 0, packed.lights.size() * sizeof(LightUniform), packed.lights.data());

    std::vector<vmath::mat4> lightSpace;
    std::vector<GLuint> textures;
    for (size_t i = 0; i < packed.shadows.size(); ++i) {
        draw_shadow_pass(*scene, packed.shadows[i], static_cast<int>(i));
        lightSpace.push_back(packed.shadows[i].lightSpace);
        textures.push_back(shadowTextures[i]);
    }
    if (!packed.shadows.empty()) {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, width, height);
        glCullFace(GL_BACK);
    }
    materialRenderer.set_frame_lights(lightBuffer, static_cast<int>(packed.lights.size()), lightSpace, textures);
}

void Renderer::draw_shadow_pass(Scene& scene, const ShadowCaster& caster, int slot) {
    while (static_cast<int>(shadowFBOs.size()) <= slot) {
        GLuint tex = 0, fbo = 0;
        glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, SHADOW_MAP_SIZE, SHADOW_MAP_SIZE, 0,
                     GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, tex, 0);
        glDrawBuffer(GL_NONE);
        glReadBuffer(GL_NONE);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            fprintf(stderr, "Shadow map framebuffer %d incomplete\n", slot);
        shadowFBOs.push_back(fbo);
        shadowTextures.push_back(tex);
    }

    glBindFramebuffer(GL_FRAMEBUFFER, shadowFBOs[static_cast<size_t>(slot)]);
    glViewport(0, 0, SHADOW_MAP_SIZE, SHADOW_MAP_SIZE);
    glClear(GL_DEPTH_BUFFER_BIT);
    glCullFace(GL_FRONT);   // reduces acne on lit faces
    glUseProgram(shadowProgram);
    glUniformMatrix4fv(shadowProjLoc, 1, GL_FALSE, caster.lightProj);
    glUniformMatrix4fv(shadowCamLoc, 1, GL_FALSE, caster.lightView);
    scene.for_each_enabled([&](SceneNode* node) {
        const auto* mesh = node ? node->get_component<MeshComponent>() : nullptr;
        if (!mesh || mesh->mesh == NO_MESH || mesh->mesh >= VAOs.size()) return;
        const vmath::mat4 model = node->get_world_matrix();
        glUniformMatrix4fv(shadowModelLoc, 1, GL_FALSE, model);
        glBindVertexArray(VAOs[mesh->mesh]);
        glBindBuffer(GL_ARRAY_BUFFER, ObjBuffers[mesh->mesh][PosBuffer]);
        glVertexAttribPointer(static_cast<GLuint>(shadowPosLoc), posCoords, GL_FLOAT, GL_FALSE, 0, nullptr);
        glEnableVertexAttribArray(static_cast<GLuint>(shadowPosLoc));
        glDrawArrays(GL_TRIANGLES, 0, numVertices[mesh->mesh]);
    });
}

void Renderer::draw_light_gizmos(SceneModel& model, const ViewSetup& camera) {
    Scene* scene = model.get_active_scene();
    static const int iconMesh = find_mesh("octahedron");
    if (!scene || iconMesh < 0) return;
    scene->for_each_enabled([&](SceneNode* node) {
        const auto* light = node ? node->get_component<LightComponent>() : nullptr;
        if (!light) return;
        const vmath::vec4 c = light->color;
        lightGizmoMaterial.data.color = light->enabled ? vmath::vec4(c[0], c[1], c[2], 1.0f)
                                                      : vmath::vec4(0.25f, 0.25f, 0.25f, 1.0f);
        const vmath::vec3 p = node->get_world_position();
        const vmath::mat4 icon = vmath::translate(p) * vmath::scale(0.35f, 0.35f, 0.35f);
        materialRenderer.draw(static_cast<GLuint>(iconMesh), lightGizmoMaterial, icon, camera);
    });
}

// ---------------------------------------------------------------------------
// Camera components. Each enabled camera with renderToTexture renders the scene into its own
// target before the main pass (reusing draw_scene and this frame's shadow maps). A mirror camera
// renders the current view reflected across its node's plane (normal = local +Z), with an oblique
// near plane so nothing behind the mirror shows, and skips its own node.

bool Renderer::ensure_target(CameraTarget& t, int width, int height) {
    if (t.fbo && t.width == width && t.height == height) return true;
    free_target(t);
    t.width = width;
    t.height = height;
    glGenTextures(1, &t.color);
    glBindTexture(GL_TEXTURE_2D, t.color);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenRenderbuffers(1, &t.depth);
    glBindRenderbuffer(GL_RENDERBUFFER, t.depth);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
    glGenFramebuffers(1, &t.fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, t.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.color, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, t.depth);
    const bool ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    if (!ok) fprintf(stderr, "Camera target %dx%d incomplete\n", width, height);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return ok;
}

void Renderer::free_target(CameraTarget& t) {
    if (t.fbo) glDeleteFramebuffers(1, &t.fbo);
    if (t.color) glDeleteTextures(1, &t.color);
    if (t.depth) glDeleteRenderbuffers(1, &t.depth);
    t = CameraTarget{};
}

void Renderer::render_camera_passes(SceneModel& model, const ViewSetup& mainView) {
    Scene* scene = model.get_active_scene();
    cameraByName.clear();
    std::vector<std::pair<SceneNode*, CameraComponent*>> cameras;
    std::unordered_set<const CameraComponent*> live;
    if (scene) {
        scene->for_each([&](SceneNode* node) {
            if (!node) return;
            for (CameraComponent* c : node->get_components<CameraComponent>()) {
                live.insert(c);
                cameraByName.emplace(node->name, c);   // first in scene order wins
                if (c->renderToTexture && node->is_enabled_in_hierarchy()) cameras.emplace_back(node, c);
            }
        });
    }
    // free targets of removed cameras (or ones that stopped rendering to texture)
    for (auto it = cameraTargets.begin(); it != cameraTargets.end();) {
        const bool keep = live.count(it->first) && it->first->renderToTexture;
        if (!keep) { free_target(it->second); it = cameraTargets.erase(it); } else ++it;
    }

    for (auto& [node, cam] : cameras) {
        CameraTarget& target = cameraTargets[cam];
        if (!ensure_target(target, cam->targetWidth, cam->targetHeight)) continue;
        target.screenSpace = cam->mirror;

        ViewSetup view;
        view.width = target.width;
        view.height = target.height;
        const vmath::mat4 world = node->get_world_matrix();
        bool draw = true;
        if (cam->mirror) {
            const vmath::vec4 n4 = mul_point(world, vmath::vec4(0.0f, 0.0f, 1.0f, 0.0f));
            const vmath::vec4 plane = plane_from_point_normal(node->get_world_position(), vmath::vec3(n4[0], n4[1], n4[2]));
            const vmath::vec3 e = mainView.eye;
            draw = plane[0] * e[0] + plane[1] * e[1] + plane[2] * e[2] + plane[3] > 0.0f;   // viewer in front
            view.view = mainView.view * reflection_matrix(plane);
            view.eye = reflect_point(plane, e);
            view.proj = oblique_projection(mainView.proj, transform_plane(view.view, plane));
        } else {
            view.view = view_from_world(world);
            view.eye = node->get_world_position();
            const float aspect = static_cast<float>(target.width) / static_cast<float>(target.height);
            view.proj = cam->projection == CameraProjection::Perspective
                ? perspective_projection(cam->fov, aspect, cam->nearPlane, cam->farPlane)
                : ortho_projection(-cam->orthoSize * aspect, cam->orthoSize * aspect, -cam->orthoSize, cam->orthoSize,
                                   cam->nearPlane, cam->farPlane);
        }

        glBindFramebuffer(GL_FRAMEBUFFER, target.fbo);
        glViewport(0, 0, target.width, target.height);
        glClearColor(backgroundColor[0], backgroundColor[1], backgroundColor[2], backgroundColor[3]);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        if (draw) {
            currentPassCamera = cam;
            materialRenderer.set_unlit_pass(!cam->lit);
            if (cam->mirror) glFrontFace(GL_CW);   // a reflection flips triangle winding
            draw_scene(model, view, node);         // never draw the camera's own node (the mirror)
            glFrontFace(GL_CCW);
            materialRenderer.set_unlit_pass(false);
            currentPassCamera = nullptr;
        }
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::draw_camera_gizmos(SceneModel& model, const ViewSetup& view) {
    Scene* scene = model.get_active_scene();
    static const int iconMesh = find_mesh("cone");
    if (!scene || iconMesh < 0) return;
    scene->for_each_enabled([&](SceneNode* node) {
        const auto* cam = node ? node->get_component<CameraComponent>() : nullptr;
        if (!cam || cam->mirror) return;   // a mirror is visible through its own mesh
        lightGizmoMaterial.data.color = cam->isMain ? vmath::vec4(1.0f, 0.8f, 0.2f, 1.0f) : vmath::vec4(0.3f, 0.8f, 1.0f, 1.0f);
        // cone tip (+Y in the mesh) turned to the camera's forward (-Z)
        const vmath::mat4 icon = rigid_from_world(node->get_world_matrix()) *
                                 vmath::rotate(-90.0f, vmath::vec3(1.0f, 0.0f, 0.0f)) * vmath::scale(0.5f, 0.5f, 0.5f);
        materialRenderer.draw(static_cast<GLuint>(iconMesh), lightGizmoMaterial, icon, view);
    });
}
