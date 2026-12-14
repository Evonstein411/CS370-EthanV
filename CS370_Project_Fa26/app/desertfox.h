//
// Created by ethan on 11/18/2026.
//

#ifndef CS370_FA26_DESERTFOX_H
#define CS370_FA26_DESERTFOX_H

#include "../common/GLFWutils.h"
#include "scene/scenemodel.h"
#include "rendering/renderer.h"
#include "editor/editorcontroller.h"
#include "editor/callbacks.h"
#include "editor/editorui.h"

class DesertFox {
public:
    DesertFox();
    ~DesertFox();

    bool initialize();
    void run();
    void shutdown();

private:
    GLFWwindow* window = nullptr;

    SceneModel sceneModel;
    Renderer renderer;
    EditorController controller;
    EditorUI ui;
    Callbacks callbacks;

    // mouse cursor: kitUI reports the wanted shape (HUD::cursor_shape), the app applies it
    GLFWcursor* cursors[5] = {nullptr, nullptr, nullptr, nullptr, nullptr};   // by CursorShape
    CursorShape appliedCursor = CursorShape::Arrow;
    void apply_cursor();
    void destroy_cursors();

    int width = 1640;
    int height = 960;


};



#endif //CS370_FA26_DESERTFOX_H
