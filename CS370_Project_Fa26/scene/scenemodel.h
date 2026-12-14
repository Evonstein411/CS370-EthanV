//
// Created by ethan on 11/18/2026.
//

#ifndef CS370_FA26_SCENEMODEL_H
#define CS370_FA26_SCENEMODEL_H

#include "scene.h"
#include "../nodes/scenenode.h"
#include "../rendering/camera.h"
#include "../rendering/cameraspeed.h"
#include "rendering/gizmo.h"
#include "../content/assetdatabase.h"

// Euler angles (degrees) that turn a node's forward axis (-Z) into the old fill light's direction.
inline constexpr float DEFAULT_FILL_ROTATION_X = -68.2f;
inline constexpr float DEFAULT_FILL_ROTATION_Y = 15.56f;
// Adds the default point + directional fill light nodes as roots; returns them.
std::vector<SceneNode*> add_default_lights(Scene& scene);

class SceneModel {
public:
    SceneModel();
    ~SceneModel();

    // Scene lifetime
    Scene* create_scene(const std::string& name = "Untitled");
    void create_default_scene();
    void set_active(Scene* scene);
    void close_scene(Scene* scene);
    void clear();
    Scene* get_active_scene();

    // Selection
    SceneNode* get_selected() const;
    void set_selected(SceneNode* node);
    void clear_selection();
    void remove_selected();
    void remove_node(SceneNode* node);          // removes the node and its subtree
    bool reparent_node(SceneNode* node, SceneNode* newParent);   // nullptr = top level, keeps world transform
    void set_node_enabled(SceneNode* node, bool enabled);
    SceneNode* add_node(std::unique_ptr<SceneNode> node, SceneNode* parent = nullptr);
    GizmoAxis get_active_gizmo() const { return activeGizmo; }
    void set_active_gizmo(GizmoAxis axis) { activeGizmo = axis; }
    GizmoMode get_gizmo_mode() const { return gizmoMode; }
    void set_gizmo_mode(GizmoMode mode) { gizmoMode = mode; }
    GizmoSpace get_gizmo_space() const { return gizmoSpace; }
    void set_gizmo_space(GizmoSpace space) { gizmoSpace = space; }

    // Assets
    AssetDatabase& get_assets() { return assets; }
    const AssetDatabase& get_assets() const { return assets; }

    //Cameras
    Camera& get_active_camera();
    const Camera& get_active_camera() const;
    Camera& get_ortho_camera();
    Camera& get_perspective_camera();
    void set_active_camera(CameraMode mode);
    CameraMode get_active_camera_mode() const;
    void toggle_camera_mode();

    // Camera speed (see rendering/cameraspeed.h): scales all keyboard camera movement
    float get_camera_speed() const { return cameraSpeed.value; }
    void set_camera_speed(float speed) { cameraSpeed.set(speed); }
    void adjust_camera_speed(float notches) { cameraSpeed.adjust(notches); }   // wheel notches
    float scaled_step(float baseStep) const { return cameraSpeed.scaled(baseStep); }

private:
    std::vector<Scene*> scenes;
    Scene* activeScene = nullptr;

    GizmoAxis activeGizmo = GizmoAxis::NONE;
    GizmoMode gizmoMode = GizmoMode::Translate;
    GizmoSpace gizmoSpace = GizmoSpace::World;
    AssetDatabase assets;

    Camera orthoCamera{CameraMode::ORTHO};
    Camera perspectiveCamera{CameraMode::PERSPECTIVE};
    Camera* activeCamera = &orthoCamera;
    CameraSpeed cameraSpeed;
};



#endif //CS370_FA26_SCENEMODEL_H
