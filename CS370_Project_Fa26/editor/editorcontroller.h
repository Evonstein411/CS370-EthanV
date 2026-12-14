//
// Created by ethan on 11/18/2026.
//

#ifndef CS370_FA26_EDITORCONTROLLER_H
#define CS370_FA26_EDITORCONTROLLER_H

#include "../scene/scenemodel.h"
#include "rendering/renderer.h"
#include <functional>
#include "../nodes/lightcomponent.h"
#include <memory>
#include "../content/materiallibrary.h"
#include "../content/assetops.h"

class EditorController {
public:
    explicit EditorController(SceneModel& model, Renderer& view);

    // Called by Callbacks
    void handle_key(int key, int action, int mods);
    void handle_mouse_button(int button, int action, double x, double y);
    void handle_cursor(double x, double y);
    void handle_scroll(double xOffset, double yOffset);
    void handle_char(unsigned int codepoint);
    void handle_resize(int width, int height);

    // Commands
    void select_node(SceneNode* node);
    void clear_selection();
    void delete_selected();
    void toggle_camera_mode();
    void add_object();
    SceneNode* add_light(LightKind kind);                       // new light node above the origin, selected
    SceneNode* add_camera();                                    // render-to-texture camera node, selected
    SceneNode* add_mirror();                                    // quad + mirror camera + material sampling it
    void set_gizmo_mode(GizmoMode mode);                        // E / R / T
    void cycle_gizmo_mode();                                    // top-bar button
    void toggle_gizmo_space();                                  // X: world <-> local
    void set_main_camera(SceneNode* node);                      // only one main camera per scene
    void apply_property(const std::function<void(const void*)>& setter, const void* value);
    bool save_current_scene();                                  // back to its file, or scenes/<name>.df
    bool save_scene_to(const std::string& path);                // Save As: writes, then the scene uses that file and name
    std::string rename_node(SceneNode* node, const std::string& newName);   // "" = done, else why not
    void delete_node(SceneNode* node);
    bool reparent_node(SceneNode* node, SceneNode* newParent);   // nullptr = top level
    void set_node_enabled(SceneNode* node, bool enabled);
    bool load_scene(const std::string& path);
    bool save_scene(const std::string& fileName);

    // Assets (content drawer). Per-type behavior lives in the handler table in the .cpp.
    bool activate_asset(const AssetEntry& asset);                          // double-click / Open
    bool drop_asset_on_node(const AssetEntry& asset, SceneNode* target);   // target nullptr = top level
    SceneNode* create_mesh_node(const AssetEntry& mesh, SceneNode* parent);
    bool assign_texture(SceneNode* node, const AssetEntry& texture);
    bool assign_material(SceneNode* node, const AssetEntry& material);
    std::string create_scene();      // empties the active scene and saves it as a new file; returns its path
    std::string create_material();   // writes a new default .dfmat; returns its path
    bool drop_asset_at_screen(const AssetEntry& asset, float x, float y);   // viewport drop, HUD coordinates
    std::shared_ptr<Material> get_material(const std::string& path);
    bool edit_material(Material& material, const std::function<void(MaterialAsset&)>& change);   // live + autosave
    void rescan_assets();
    bool can_create_asset(AssetType type) const;      // has a "New" create handler
    std::string create_asset(AssetType type);         // runs it; returns the new file's path
    // Rename / delete an asset file and fix up what is loaded (see the .cpp for the rules).
    AssetOpResult rename_asset(const std::string& relativePath, const std::string& newName);
    AssetOpResult delete_asset(const std::string& relativePath);
    std::string describe_asset_usage(const std::string& relativePath);   // for the delete confirmation
    int count_nodes_using(const std::string& relativePath);              // meshes / materials in the open scene

private:
    SceneModel& model;
    Renderer& view;
    // mouse look state
    bool rightMouseDown = false;
    double lastMouseX = 0.0;
    double lastMouseY = 0.0;
    float mouseLookSensitivity = 0.25f;

    // gizmo drag state, captured when a handle is grabbed
    vmath::vec3 dragStartWorldPos;
    vmath::vec2 dragStartMouse;
    vmath::vec2 lastDragMouse;
    vmath::vec2 dragScreenCenter;     // gizmo origin on screen (HUD pixels, y down)
    vmath::vec3 dragToViewer;
    vmath::mat4 dragStartWorld;
    vmath::vec3 dragStartScale;
    GizmoFrame dragFrame;
    float dragDegrees = 0.0f;         // accumulated ring turn, so drags past 180 degrees keep going
    bool shiftDown = false;           // held: the wheel scrolls horizontally in panels
    bool ctrlDown = false;            // held: snap moves, turns and scales

    bool handle_gizmo_keys(int key, int action);
    void begin_gizmo_drag(GizmoAxis handle, float x, float y);
    void update_gizmo_drag(float x, float y);

    void handle_camera_keys(int key, int action);
    void handle_ortho_keys(int key, int action);
    void handle_perspective_keys(int key, int action);
    void handle_selection_click(double x, double y);
    void update_ortho_eye();
};




#endif //CS370_FA26_EDITORCONTROLLER_H
