#include "editorui.h"
#include "../kitUI/hud.h"
#include "../scene/scene.h"
#include "../nodes/scenenode.h"
#include "../nodes/meshcomponent.h"
#include "../rendering/textures.h"
#include "../rendering/geometry.h"
#include "../rendering/materials.h"
#include "../rendering/lights.h"
#include <cstring>



EditorUI::EditorUI(SceneModel& model) : model(model) {}

EditorUI::~EditorUI() {
}

void EditorUI::init() {
    static const std::vector<std::string> drawModeNames = {
        "None", "Solid Color", "Material", "Texture"
    };

    // top bar
    topbar = new Panel(1640.0f, 64.0f);

    lightButton = new Button(200.0f, 40.0f, "TOGGLE LIGHTS");
    lightButton->on_press = [this] { toggle_lights(); };
    topbar->add(lightButton, 0, 0);

    addObjectButton = new Button(140.0f, 40.0f, "Add Object");
    addObjectButton->on_press = [this] { add_object(); };
    topbar->add(addObjectButton, 1, 0);

    loadSceneButton = new Button(140.0f, 40.0f, "Load Scene");
    loadSceneButton->on_press = [this] { sceneBrowser->open_browser(); };
    topbar->add(loadSceneButton, 2, 0);

    saveSceneButton = new Button(140.0f, 40.0f, "Save Scene");
    saveSceneButton->on_press = [this] { show_save_dialog(); };
    topbar->add(saveSceneButton, 3, 0);

    cameraModeButton = new Button(160.0f, 40.0f, "ORTHO");
    cameraModeButton->on_press = [this] { toggle_camera_mode(); };
    topbar->add(cameraModeButton, 4, 0);

    // scene graph
    sceneGraphSection = new Section(HUD::instance().get_screen_width()-220.0f, 75.0f, 220.0f, 0.0f, "Scene Graph");
    sceneGraphPanel = new Panel(200.0f, 0.0f);
    sceneGraphSection->add(sceneGraphPanel);

    // properties
    propertiesPanel = new Panel(0.0f, 75.0f, 320.0f, 0.0f);


    // file browsers
    sceneBrowser = new FileBrowser();
    sceneBrowser->set_filter({".df"});
    sceneBrowser->set_start_location(FileBrowser::StartLocation::CWD);
    sceneBrowser->onFileSelected = [this](const std::string& path) {
        if (Scene* s = model.get_active_scene())
            s->load(path);
        rebuild_scene_graph();
    };

    meshBrowser = new FileBrowser();
    meshBrowser->set_filter({".obj"});
    meshBrowser->onFileSelected = [this](const std::string& path) {
        int index = add_model_file(path);
        if (index < 0) return;
        selectedMesh = index;
        // apply to selected mesh if any
    };

    textureBrowser = new FileBrowser();
    textureBrowser->set_filter({".png", ".jpg", ".jpeg"});
    textureBrowser->onFileSelected = [this](const std::string& path) {
        int texIndex = add_texture_file(path);
        if (texIndex < 0) return;
        selectedTexture = texIndex;
    };

    // save dialog
    saveDialog = new Panel(280.0f, 140.0f);
    saveDialog->set_priority(10);
    auto* saveLabel = new Label(200.0f, 28.0f, "Save Scene As:");
    saveDialog->add(saveLabel, 0, 0, 2, 1);
    confirmSaveButton = new Button(100.0f, 32.0f, "Save");
    confirmSaveButton->on_press = [this] { confirm_save(); };
    saveDialog->add(confirmSaveButton, 0, 2);
    cancelSaveButton = new Button(100.0f, 32.0f, "Cancel");
    cancelSaveButton->on_press = [this] { hide_save_dialog(); };
    saveDialog->add(cancelSaveButton, 1, 2);
    saveDialog->hide();

    rebuild_scene_graph();
    update();
}

void EditorUI::update() {
    sync_to_fields(model.get_selected());
}

void EditorUI::apply() {
    if (auto* node = model.get_selected())
        sync_from_fields(node);
}

void EditorUI::sync_to_fields(SceneNode* node) {
    // TODO
}


void EditorUI::sync_from_fields(SceneNode* node) {
    if (!node) return;
    // TODO
}

void EditorUI::select_node(SceneNode* node) {
    model.set_selected(node);
    update();
    // highlight scene graph if desired
}

void EditorUI::clear_selection() {
    model.set_selected(nullptr);
    update();
}

void EditorUI::add_object() {
    Scene* scene = model.get_active_scene();
    if (!scene) return;

    std::string name = "object" + std::to_string(scene->roots.size() + 1);
    auto* node = new SceneNode(name);
    node->add_component(std::make_unique<MeshComponent>());
    scene->add_root(node);
    rebuild_scene_graph();
    select_node(node);
}

void EditorUI::delete_selected() {
    SceneNode* sel = model.get_selected();
    if (!sel) return;
    if (Scene* scene = model.get_active_scene())
        scene->remove_root(sel);
    model.clear_selection();
    update();
    rebuild_scene_graph();
}

void EditorUI::rebuild_scene_graph() {
    if (!sceneGraphPanel) return;

    for (auto& cell : sceneGraphPanel->cells)
        delete cell.widget;
    sceneGraphPanel->cells.clear();
    sceneGraphPanel->children.clear();

    Scene* scene = model.get_active_scene();
    if (!scene) return;

    int row = 0;
    scene->for_each([&](SceneNode* n) {
        if (!n) return;
        auto* b = new Button(200.0f, 32.0f, n->name);
        b->on_press = [this, n] { select_node(n); };
        sceneGraphPanel->add(b, 0, row++);
    });
}

void EditorUI::show_save_dialog() {

}

void EditorUI::hide_save_dialog() {
    if (saveDialog) saveDialog->hide();
}

void EditorUI::confirm_save() {

}

void EditorUI::toggle_camera_mode() {
    model.toggle_camera_mode();
    if (cameraModeButton) {
        bool ortho = model.get_active_camera_mode() == CameraMode::ORTHO;
        cameraModeButton->set_label(ortho ? "ORTHO" : "PERSPECTIVE");
    }
}

void EditorUI::toggle_lights() {
    lightOn[WhitePointLight] = !lightOn[WhitePointLight];
}

void EditorUI::show_mesh_properties(const MeshComponent* /*mesh*/) {
    // optional: extra visibility logic
}

void EditorUI::hide_mesh_properties() {

}

void EditorUI::on_draw_mode_changed(int /*index*/) {
    // called when drawModeDropdown changes; update section visibility
    update();
}