//
// Created by ethan on 11/18/2026.
//

#ifndef CS370_FA26_EDITORCONTROLLER_H
#define CS370_FA26_EDITORCONTROLLER_H

#include "../scene/scenemodel.h"
#include "rendering/renderer.h"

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
    void delete_node(SceneNode* node);
    bool reparent_node(SceneNode* node, SceneNode* newParent);   // nullptr = top level
    void set_node_enabled(SceneNode* node, bool enabled);
    bool load_scene(const std::string& path);
    bool save_scene(const std::string& fileName);

private:
    SceneModel& model;
    Renderer& view;
    // mouse look state
    bool rightMouseDown = false;
    double lastMouseX = 0.0;
    double lastMouseY = 0.0;
    float mouseLookSensitivity = 0.25f;

    // gizmo drag state
    vmath::vec3 dragStartWorldPos;
    vmath::vec2 dragStartMouse;

    void handle_camera_keys(int key, int action);
    void handle_ortho_keys(int key, int action);
    void handle_perspective_keys(int key, int action);
    void handle_selection_click(double x, double y);
    void update_ortho_eye();
};




#endif //CS370_FA26_EDITORCONTROLLER_H
