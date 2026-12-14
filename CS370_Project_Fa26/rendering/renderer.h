//
// Created by ethan on 11/18/2026.
//

#ifndef CS370_FA26_RENDERER_H
#define CS370_FA26_RENDERER_H

#include "../scene/scenemodel.h"
#include "../common/GLFWutils.h"
#include "../nodes/meshcomponent.h"
#include "materialrenderer.h"
#include "lightpacking.h"
#include "viewsetup.h"
#include "gizmoshapes.h"
#include "../editor/gizmomath.h"
#include <unordered_map>


struct HitResult {
    SceneNode* node = nullptr;
    GizmoAxis gizmo = GizmoAxis::NONE;
};

class Renderer {
public:
    explicit Renderer(SceneModel& model);

    void initialize(int width, int height);
    void resize(int width, int height);
    void render(SceneModel& model, int width, int height);
    HitResult pick(SceneModel &model, float mx, float my);
    void forget_textures();   // call after the asset folder is rescanned

private:
    void draw_scene(SceneModel& model, const ViewSetup& view, const SceneNode* skip = nullptr);
    void draw_selection_outline(const SceneModel& model, const Camera& camera, int width, int height);
    // transform gizmo: the handles come from editor/gizmomath; drawn on top of the scene
    std::vector<GizmoHandle> gizmo_handles_for(const SceneModel& model, const Camera& camera) const;
    void draw_gizmo_handles(const std::vector<GizmoHandle>& handles, const vmath::mat4& proj, const vmath::mat4& view, bool pickPass);
    GizmoShapes gizmoShapes;
    void draw_mesh(const MeshComponent* mesh, const vmath::mat4& modelMatrix, const ViewSetup& view);
    void draw_picking_object(GLuint mesh, GLuint colorBuffer, vmath::mat4 projMatrix, vmath::mat4 cameraMatrix, vmath::mat4 modelMatrix);
    void create_outline_fbo(int width, int height);
    vmath::vec4 index_to_color(int i);
    int color_to_index(unsigned char r, unsigned char g, unsigned char b);

    MaterialRenderer materialRenderer;

    // lights (from LightComponents every frame) and shadow maps
    void update_lights(SceneModel& model, int width, int height);
    void draw_shadow_pass(Scene& scene, const ShadowCaster& caster, int slot);
    void draw_point_shadow_pass(Scene& scene, const ShadowCaster& caster, int slot);   // 6 cubemap faces
    void draw_depth_geometry(Scene& scene, GLint modelLoc, GLint posLoc);             // meshes only, positions
    void draw_light_gizmos(SceneModel& model, const ViewSetup& view);

    // camera components: render-to-texture targets and mirror passes (before the main pass)
    struct CameraTarget {
        GLuint fbo = 0, color = 0, depth = 0;
        int width = 0, height = 0;
        bool screenSpace = false;   // mirror images are sampled at the screen position
    };
    void render_camera_passes(SceneModel& model, const ViewSetup& mainView);
    bool ensure_target(CameraTarget& target, int width, int height);
    void free_target(CameraTarget& target);
    void draw_camera_gizmos(SceneModel& model, const ViewSetup& view);
    std::unordered_map<const struct CameraComponent*, CameraTarget> cameraTargets;
    std::unordered_map<std::string, const struct CameraComponent*> cameraByName;   // first node with that name
    const struct CameraComponent* currentPassCamera = nullptr;   // feedback guard
    GLuint lightBuffer = 0;
    bool warnedLightCap = false;
    GLuint shadowProgram = 0;
    GLint shadowProjLoc = -1, shadowCamLoc = -1, shadowModelLoc = -1, shadowPosLoc = -1;
    std::vector<GLuint> shadowFBOs;        // pooled: grows to MAX_SHADOW_LIGHTS, only when needed
    std::vector<GLuint> shadowTextures;
    GLuint pointShadowProgram = 0;
    GLint pointProjLoc = -1, pointCamLoc = -1, pointModelLoc = -1, pointPosLoc = -1, pointLightLoc = -1, pointFarLoc = -1;
    std::vector<GLuint> shadowCubeFBOs;    // pooled per slot like the 2D maps
    std::vector<GLuint> shadowCubeTextures;
    Material lightGizmoMaterial;           // unlit tint used for the light icons
    GLuint outlineFBO = 0;
    GLuint outlineMaskTex = 0;
};




#endif //CS370_FA26_RENDERER_H
