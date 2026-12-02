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

    propertiesSection = new Section(320.0f, 0.0f, "Properties");
    propertiesPanel->add(propertiesSection, 0, 0);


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

    //rebuild_properties(model.get_selected());
    rebuild_scene_graph();
    update();
}

void EditorUI::update() {
    for (auto& row : rows)
        row.pull();
}

void EditorUI::apply() {
}


void EditorUI::select_node(SceneNode* node) {
    model.set_selected(node);
    rebuild_properties(node);
    update();
    // highlight scene graph if desired
}

void EditorUI::clear_selection() {
    model.set_selected(nullptr);
    rebuild_properties(nullptr);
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


void EditorUI::rebuild_properties(SceneNode* node) {
    Panel* content = propertiesSection ? propertiesSection->content : nullptr;
    if (!content) return;
    propertiesSection->clear_content();
    rows.clear();

    if (!node) {
        content->add(new Label(200.0f, 28.0f, "(no selection)"), 0, 0);
        return;
    }

    std::vector<Property> props;
    node->collect_properties(props);

    rows.reserve(props.size());   // prevent reallocation while we build

    int gridRow = 0;
    for (auto& p : props) {
        rows.emplace_back();
        size_t rowIndex = rows.size() - 1;
        PropertyRow& row = rows[rowIndex];

        row.prop = std::move(p);
        row.pull();

        content->add(new Label(100.0f, 28.0f, row.prop.name), 0, gridRow);

        switch (row.prop.type) {
            case PropertyType::Vec3: {
                const char* axes[] = { "X", "Y", "Z" };
                for (int i = 0; i < 3; ++i) {
                    auto* tf = new TextField<float>(60.0f, 28.0f, axes[i], 12, true);
                    tf->set_text(std::to_string(row.v3[i]));
                    tf->onCommit = [this, rowIndex, i](float n) {
                        rows[rowIndex].v3[i] = n;
                        rows[rowIndex].push();
                    };
                    content->add(tf, 1 + i, gridRow);
                }
                break;
            }
            case PropertyType::Float: {
                auto* tf = new TextField<float>(120.0f, 28.0f, "", 16, true);
                tf->set_text(std::to_string(row.f));
                tf->onCommit = [this, rowIndex](float n) {
                    rows[rowIndex].f = n;
                    rows[rowIndex].push();
                };
                content->add(tf, 1, gridRow);
                break;
            }
            case PropertyType::Enum: {
                auto* dd = new Dropdown(160.0f, 28.0f, "",
                                        row.prop.enumNames,
                                        &rows[rowIndex].i);
                // TODO: once Dropdown has an onChange callback, wire it to push:
                // dd->onChange = [this, rowIndex](int) { rows[rowIndex].push(); };
                propertiesPanel->add(dd, 1, gridRow, 2);
                break;
            }
            case PropertyType::Bool: {
                auto* tf = new TextField<int>(80.0f, 28.0f, "", 1, true);
                tf->set_text(row.b ? "1" : "0");
                tf->onCommit = [this, rowIndex](int n) {
                    rows[rowIndex].b = (n != 0);
                    rows[rowIndex].push();
                };
                content->add(tf, 1, gridRow);
                break;
            }
            case PropertyType::String: {
                auto* tf = new TextField<std::string>(160.0f, 28.0f, "", 64, false);
                tf->set_text(row.str);
                tf->onCommit = [this, rowIndex](const std::string& s) {
                    rows[rowIndex].str = s;
                    rows[rowIndex].push();
                };
                content->add(tf, 1, gridRow);
                break;
            }
            default:
                break;
        }
        gridRow++;
    }
}