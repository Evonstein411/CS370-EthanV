
//includes
#include "desertfox.h"
#include "scene/scenemodel.h"
#include "editor/editorui.h"
#include "editor/callbacks.h"

DesertFox::DesertFox()
    : renderer(sceneModel)
    , controller(sceneModel, renderer)
    , ui(sceneModel, controller){}


bool DesertFox::initialize() {
    window = CreateWindow("Desert Fox", width, height);
    if (!window) {
        fprintf(stderr, "ERROR: could not open window with GLFW3\n");
        glfwTerminate();
        return false;
    }

    // Store initial window size
    glfwGetFramebufferSize(window, &width, &height);

    // setup initial state
    callbacks.register_all(window, &controller);
    renderer.initialize(width, height);
    sceneModel.create_default_scene();
    HUD::instance().set_screen_size(width, height);
    ui.init();
    return true;
}


void DesertFox::run() {
    while (!glfwWindowShouldClose(window)) {

        ui.update();
        apply_cursor();
        renderer.render(sceneModel, width, height);
        HUD::instance().draw();
        glfwPollEvents();
        glfwSwapBuffers(window);
    }
}




// Standard GLFW cursors. GLFW 3.4 has diagonal resize cursors; the bundled GLFW 3.3 only has
// horizontal/vertical ones, so there the diagonal corner cursors fall back to the crosshair.
void DesertFox::apply_cursor() {
    const CursorShape wanted = HUD::instance().cursor_shape();
    if (wanted == appliedCursor || !window) return;
    appliedCursor = wanted;
    const int index = static_cast<int>(wanted);
    if (wanted == CursorShape::Arrow) {
        glfwSetCursor(window, nullptr);   // back to the default arrow
        return;
    }
    if (!cursors[index]) {
        int shape = GLFW_ARROW_CURSOR;
        switch (wanted) {
            case CursorShape::ResizeH: shape = GLFW_HRESIZE_CURSOR; break;
            case CursorShape::ResizeV: shape = GLFW_VRESIZE_CURSOR; break;
#ifdef GLFW_RESIZE_NWSE_CURSOR
            case CursorShape::ResizeNWSE: shape = GLFW_RESIZE_NWSE_CURSOR; break;
            case CursorShape::ResizeNESW: shape = GLFW_RESIZE_NESW_CURSOR; break;
#else
            case CursorShape::ResizeNWSE:
            case CursorShape::ResizeNESW: shape = GLFW_CROSSHAIR_CURSOR; break;
#endif
            default: break;
        }
        cursors[index] = glfwCreateStandardCursor(shape);
    }
    glfwSetCursor(window, cursors[index]);   // may be null if the platform lacks the shape: default arrow
}

void DesertFox::destroy_cursors() {
    for (GLFWcursor*& c : cursors)
        if (c) { glfwDestroyCursor(c); c = nullptr; }
}

void DesertFox::shutdown() {
    destroy_cursors();
    if (window) {
        glfwDestroyWindow(window);
        window = nullptr;
    }
    glfwTerminate();
}

DesertFox::~DesertFox() {
    shutdown();
}





