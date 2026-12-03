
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
        renderer.render(sceneModel, width, height);
        HUD::instance().draw();
        glfwPollEvents();
        glfwSwapBuffers(window);
    }
}




void DesertFox::shutdown() {
    if (window) {
        glfwDestroyWindow(window);
        window = nullptr;
    }
    glfwTerminate();
}

DesertFox::~DesertFox() {
    shutdown();
}





