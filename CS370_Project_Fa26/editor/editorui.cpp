#include "editorui.h"
#include "../kitUI/hud.h"
#include "../scene/scene.h"
#include "../nodes/scenenode.h"
#include "../nodes/meshcomponent.h"
#include "../rendering/textures.h"
#include "../rendering/geometry.h"
#include "../rendering/materials.h"
#include <cstring>
#include <filesystem>
#include "../content/assetpaths.h"
#include "../content/assetops.h"

#include "editorcontroller.h"


EditorUI::EditorUI(SceneModel& model, EditorController& controller)
    : model(model), controller(controller), materialEditor(model, controller), drawer(model, controller) {}

EditorUI::~EditorUI() {
}

void EditorUI::init() {
    static const std::vector<std::string> drawModeNames = {
        "None", "Solid Color", "Material", "Texture"
    };

    // top bar: a few menus filled from action tables, plus the view toggles
    topbar = new Panel(1640.0f, 64.0f);
    build_menus();

    // tool strip: camera mode, gizmo mode, gizmo space, left of the scene graph.
    // Highlights come from the model, so E/R/T/X and the camera toggle show up here too.
    toolStrip = new ToolStrip();
    toolStrip->set_priority(5);   // stays above the Material panel when that grows wide
    toolStrip->add_tool("Ortho", [this] { if (model.get_active_camera_mode() != CameraMode::ORTHO) toggle_camera_mode(); },
                        [this] { return model.get_active_camera_mode() == CameraMode::ORTHO; });
    toolStrip->add_tool("Persp", [this] { if (model.get_active_camera_mode() == CameraMode::ORTHO) toggle_camera_mode(); },
                        [this] { return model.get_active_camera_mode() != CameraMode::ORTHO; });
    toolStrip->add_separator();
    struct GizmoTool { const char* label; GizmoMode mode; };
    const GizmoTool gizmoTools[] = { {"Move", GizmoMode::Translate}, {"Rotate", GizmoMode::Rotate}, {"Scale", GizmoMode::Scale} };
    for (const GizmoTool& t : gizmoTools) {
        const GizmoMode mode = t.mode;
        toolStrip->add_tool(t.label, [this, mode] { controller.set_gizmo_mode(mode); },
                            [this, mode] { return model.get_gizmo_mode() == mode; });
    }
    toolStrip->add_separator();
    toolStrip->add_tool("World", [this] { controller.toggle_gizmo_space(); },
                        [this] { return model.get_gizmo_space() == GizmoSpace::Local; },
                        [this] { return std::string(model.get_gizmo_space() == GizmoSpace::Local ? "Local" : "World"); });
    toolStrip->add_separator();
    // camera speed (wheel while right-mouse flying also changes it); typed values are clamped
    toolStrip->add_number_field("Spd", [this] { return model.get_camera_speed(); },
                                [this](float v) { model.set_camera_speed(v); });

    // scene graph
    // major panels share the DockPanel chrome: header + X, move, resize, scrolling body
    sceneGraphDock = new DockPanel(HUD::instance().get_screen_width() - 240.0f, PANEL_TOP, 240.0f, 300.0f, "Scene Graph");
    sceneGraphPanel = new Panel(200.0f, 0.0f);
    sceneGraphPanel->gapY = 4.0f;
    sceneGraphPanel->gapX = 4.0f;
    // dropping on empty space in the tree moves the node to the top level
    sceneGraphPanel->on_drop_callback = [this](Widget* source) { return handle_scene_graph_drop(source, nullptr); };
    sceneGraphDock->content->add(sceneGraphPanel, 0, 0);

    // properties
    propertiesDock = new DockPanel(8.0f, PANEL_TOP, 320.0f, 300.0f, "Properties");

    // material panel: its own panel beside Properties, shown/hidden on its own
    materialEditor.init();
    materialEditor.startAdd = [this](AssetType type, MaterialEditor::AssetCreated done) { start_add_asset(type, std::move(done)); };
    build_add_asset_flows();


    // file browsers
    sceneBrowser = new FileBrowser();
    sceneBrowser->set_filter({".df"});
    sceneBrowser->set_start_location(FileBrowser::StartLocation::CWD);
    sceneBrowser->currentPath = SCENES_DIR;   // first open shows the project's scenes
    sceneBrowser->rootPath = ASSETS_ROOT;     // asset browsing stays inside the assets folder
    sceneBrowser->onFileSelected = [this](const std::string& path) {
        controller.load_scene(path);
        collapsedNodes.clear();
        rebuild_scene_graph();
    };

    meshBrowser = new FileBrowser();
    meshBrowser->set_filter({".obj"});
    meshBrowser->onFileSelected = [this](const std::string& path) {
        AssetCreated done = std::move(pendingMeshAdd);
        pendingMeshAdd = nullptr;
        int index = add_model_file(path);   // copies into assets/meshes (unique name) and loads it
        if (index < 0) return;
        selectedMesh = index;
        controller.rescan_assets();
        if (done && index < static_cast<int>(meshNames.size())) done(meshNames[static_cast<size_t>(index)]);
    };

    textureBrowser = new FileBrowser();
    textureBrowser->set_filter({".png", ".jpg", ".jpeg"});
    textureBrowser->onFileSelected = [this](const std::string& path) {
        AssetCreated done = std::move(pendingTextureAdd);
        pendingTextureAdd = nullptr;
        int texIndex = add_texture_file(path);   // copies into assets/textures (unique name) and loads it
        if (texIndex < 0) return;
        selectedTexture = texIndex;
        controller.rescan_assets();
        if (!done || texIndex >= static_cast<int>(textureNames.size())) return;
        const std::string stem = textureNames[static_cast<size_t>(texIndex)];
        for (const AssetEntry* e : model.get_assets().all_of_type(AssetType::Texture))
            if (std::filesystem::path(e->relativePath).stem().string() == stem) { done(e->relativePath); return; }
    };

    // one shared dialog (overlay): Save As, rename, delete confirmation, messages
    dialog = new Dialog();
    materialEditor.renameAsset = [this](const std::string& rel, const std::string& name) { rename_asset_to(rel, name); };
    sceneBrowser->title = "Load Scene";
    meshBrowser->title = "Import Mesh";
    textureBrowser->title = "Import Texture";

    // content drawer along the bottom; meshes dropped on the viewport become top-level nodes
    drawer.init();
    // Ctrl+Space shows/hides the content drawer (HUD skips shortcuts while a text field types);
    // N toggles the Tool Strip (see the View table in build_menus)
    HUD::instance().add_shortcut(GLFW_KEY_SPACE, GLFW_MOD_CONTROL, [this] { drawer.toggle_visible(); });
    drawer.set_view_action(AssetType::Material, [this](const AssetEntry& asset) {
        if (auto material = controller.get_material(asset.path)) materialEditor.open(material);
    });
    drawer.onSelect = [this](const std::string&) { renameFocus = RenameFocus::Drawer; };
    drawer.onRenameRequest = [this](const std::string& rel) { request_rename_asset(rel); };
    drawer.onDeleteRequest = [this](const std::string& rel) { request_delete_asset(rel); };
    drawer.onCreated = [this](AssetType type, const std::string& rel) {
        if (type == AssetType::Scene) { collapsedNodes.clear(); rebuild_scene_graph(); }
        if (type == AssetType::Material)
            if (auto material = controller.get_material(rel)) materialEditor.open(material);   // ready to edit
    };
    drawer.onImport = [this](AssetType type) {
        start_add_asset(type, [this](const std::string&) { drawer.refresh(); });
    };
    // F2 renames (skipped by the HUD while a text field is typing)
    HUD::instance().add_shortcut(GLFW_KEY_F2, 0, [this] { rename_selected(); });
    HUD::instance().on_drop_outside = [this](Widget* source, float x, float y) {
        const AssetEntry* asset = drawer.asset_for_widget(source);
        return asset && controller.drop_asset_at_screen(*asset, x, y);
    };

    rebuild_properties(model.get_selected());
    rebuild_scene_graph();
    update();
}

// The top-bar menus. Each menu is a table of {label, action}; adding an entry is one line.
void EditorUI::build_menus() {
    const std::vector<MenuDropdown::Item> addActions = {
        {"Object",            [this] { add_object(); }},
        {"Point Light",       [this] { controller.add_light(LightKind::Point); }},
        {"Spot Light",        [this] { controller.add_light(LightKind::Spot); }},
        {"Directional Light", [this] { controller.add_light(LightKind::Directional); }},
        {"Camera",            [this] { controller.add_camera(); }},
        {"Mirror",            [this] { controller.add_mirror(); }},
    };
    const std::vector<MenuDropdown::Item> sceneActions = {
        {"New Scene",     [this] { controller.create_scene(); collapsedNodes.clear(); rebuild_scene_graph(); }},
        {"Load Scene",    [this] { sceneBrowser->open_browser(); }},
        {"Save Scene",    [this] { save_scene(); }},
        {"Save As",       [this] { show_save_as_dialog(); }},
    };
    const std::vector<MenuDropdown::Item> editorActions = {
        {"Delete",          [this] { delete_selected(); }},
        {"Clear Selection", [this] { clear_selection(); }},
    };

    // View: every major panel with its open state (read live, so closing with X shows here).
    // One table drives both the menu rows and the panel hotkeys (key 0 = no hotkey). The hotkeys
    // go through HUD shortcuts, so they are ignored while a text field is focused or a modal
    // dialog is open. C/V/B/N had no other binding; the Content Drawer keeps its Ctrl+Space.
    struct ViewToggle {
        const char* label;
        int key;
        const char* hint;
        std::function<void()> toggle;
        std::function<bool()> isOpen;
    };
    const ViewToggle viewToggles[] = {
        {"Scene Graph",     GLFW_KEY_C, "C", [this] { sceneGraphDock->toggle(); },  [this] { return sceneGraphDock->is_open(); }},
        {"Properties",      GLFW_KEY_V, "V", [this] { propertiesDock->toggle(); },  [this] { return propertiesDock->is_open(); }},
        {"Material Editor", GLFW_KEY_B, "B", [this] { toggle_material_panel(); },   [this] { return materialEditor.is_visible(); }},
        {"Content Drawer",  0,          "Ctrl+Space", [this] { drawer.toggle_visible(); }, [this] { return drawer.is_visible(); }},
        {"Tool Strip",      GLFW_KEY_N, "N", [this] { toolStrip->set_hidden(!toolStrip->hidden); }, [this] { return !toolStrip->hidden; }},
    };
    std::vector<MenuDropdown::Item> viewActions;
    for (const ViewToggle& v : viewToggles) {
        viewActions.push_back({v.label, v.toggle, v.isOpen, v.hint});
        if (v.key != 0) HUD::instance().add_shortcut(v.key, 0, v.toggle);
    }

    struct MenuSpec { const char* label; const std::vector<MenuDropdown::Item>* items; MenuDropdown** slot; };
    const MenuSpec menus[] = {
        {"Add",    &addActions,    &addMenu},
        {"Scene",  &sceneActions,  &sceneMenu},
        {"Editor", &editorActions, &editorMenu},
        {"View",   &viewActions,   &viewMenu},
    };
    int col = 0;
    for (const MenuSpec& m : menus) {
        auto* menu = new MenuDropdown(120.0f, 40.0f, m.label);
        menu->set_items(*m.items);
        topbar->add(menu, col++, 0);
        *m.slot = menu;
    }
}

// "+ Add..." in asset dropdowns: one creation flow per asset type. Each flow ends by calling
// done(path) with the new asset, which the dropdown's owner then selects.
void EditorUI::build_add_asset_flows() {
    addAssetFlows = {
        {AssetType::Material, [this](AssetCreated done) {
            const std::string path = controller.create_material();   // same flow as New Material
            if (path.empty()) return;
            done(MaterialLibrary::instance().to_relative(path));
            if (auto material = controller.get_material(path)) materialEditor.open(material);   // ready to edit
        }},
        {AssetType::Texture, [this](AssetCreated done) {
            pendingTextureAdd = std::move(done);
            textureBrowser->open_browser();
        }},
        {AssetType::Mesh, [this](AssetCreated done) {
            pendingMeshAdd = std::move(done);
            meshBrowser->open_browser();
        }},
    };
}

void EditorUI::start_add_asset(AssetType type, AssetCreated done) {
    for (const AddAssetFlow& flow : addAssetFlows)
        if (flow.type == type) { flow.start(std::move(done)); return; }
}

// After "+ Add...": rebuild so the new asset is a choice, then select it in that row.
void EditorUI::select_property_choice(const std::string& propName, const std::string& value) {
    SceneNode* node = model.get_selected();
    rebuild_properties(node);
    for (PropertyRow& row : rows) {
        if (row.prop.name != propName) continue;
        const int idx = row.prop.choice_for(value);
        if (idx < 0) break;
        row.i = idx;
        row.push();
        break;
    }
    rebuild_properties(node);
}

std::shared_ptr<Material> EditorUI::material_of(SceneNode* node) const {
    auto* mesh = node ? node->get_component<MeshComponent>() : nullptr;
    return mesh ? mesh->material : nullptr;
}

void EditorUI::open_material_panel(SceneNode* node) {
    if (auto material = material_of(node)) materialEditor.open(material);
}

void EditorUI::toggle_material_panel() {
    if (materialEditor.is_open()) { materialEditor.close(); return; }
    if (material_of(model.get_selected())) { open_material_panel(model.get_selected()); return; }
    // nothing selected: open the first material so the panel never opens empty
    const std::vector<std::string> files = MaterialLibrary::instance().list_material_files();
    if (!files.empty())
        if (auto material = MaterialLibrary::instance().get(files.front())) materialEditor.open(material);
}

void EditorUI::update() {
    // structure changed (add/delete/reparent/load, or a key-driven delete): rebuild the tree
    const Scene* scene = model.get_active_scene();
    if (scene != lastScene || (scene && scene->get_revision() != lastSceneRevision))
        rebuild_scene_graph();
    refresh_scene_graph_rows();

    drawer.update();
    materialEditor.update();

    // Panels may go all the way up to y = 0. The top bar's menus sit in the top-left, so over
    // that area (x < menu right edge) panels stop just below them instead; everywhere else the
    // whole window height is usable. Panels stop at the top edge of the drawer.
    const float screenW = static_cast<float>(HUD::instance().get_screen_width());
    const float screenH = static_cast<float>(HUD::instance().get_screen_height());
    DockPanel* drawerPanel = drawer.get_panel();
    const float workBottom = drawerPanel && drawerPanel->is_open() ? drawerPanel->y : screenH;
    DockPanel::set_work_area(0.0f, workBottom);
    float menusRight = 0.0f, menusBottom = 0.0f;
    if (topbar)
        for (const auto& cell : topbar->cells)
            if (cell.widget && !cell.widget->hidden) {
                menusRight = std::max(menusRight, cell.widget->abs_x() + cell.widget->w);
                menusBottom = std::max(menusBottom, cell.widget->abs_y() + cell.widget->h);
            }
    DockPanel::set_reserved(menusRight + 4.0f, menusBottom + 2.0f);

    // until the user moves it, the scene graph stays pinned to the right edge as it grows
    if (sceneGraphDock && !sceneGraphDock->userPlaced)
        sceneGraphDock->x = screenW - sceneGraphDock->w - 8.0f;

    SceneNode* current = model.get_selected();
    if (current != lastSelected) {
        lastSelected = current;
        if (current) renameFocus = RenameFocus::Scene;   // picked in the viewport or scene graph
        rebuild_properties(current);
    }

    // the material panel stays open and follows the selected mesh's material
    const Material* selectedMaterial = material_of(current).get();
    if (selectedMaterial != lastSelectedMaterial) {
        lastSelectedMaterial = selectedMaterial;
        if (materialEditor.is_open() && selectedMaterial) open_material_panel(current);
    }
    // the material editor opens beside Properties until the user moves it
    if (DockPanel* mp = materialEditor.panel(); mp && !mp->userPlaced && propertiesDock)
        materialEditor.set_position(propertiesDock->is_open() ? propertiesDock->x + propertiesDock->w + 8.0f : propertiesDock->x,
                                    propertiesDock->y);

    for (auto& row : rows)
        row.pull();

    // tool strip sits just left of the scene graph (or the right edge when that is closed)
    if (toolStrip) {
        const bool besideGraph = sceneGraphDock && sceneGraphDock->is_open();
        toolStrip->x = (besideGraph ? sceneGraphDock->x : screenW) - toolStrip->w - 6.0f;
        toolStrip->y = besideGraph ? sceneGraphDock->y : PANEL_TOP;
        toolStrip->refresh();   // E/R/T/X change the model; the strip follows
    }
}

void EditorUI::apply() {
}


void EditorUI::select_node(SceneNode* node) {
    controller.select_node(node);
    update();
    // highlight scene graph if desired
}

void EditorUI::clear_selection() {
    controller.clear_selection();
    rebuild_scene_graph();
    update();
}

void EditorUI::add_object() {
    controller.add_object();
    rebuild_scene_graph();
    update();
}

void EditorUI::delete_selected() {
    controller.delete_selected();
    rebuild_scene_graph();
    update();
}

void EditorUI::rebuild_scene_graph() {
    if (!sceneGraphPanel) return;

    for (auto& cell : sceneGraphPanel->cells)
        HUD::instance().destroy_widget(cell.widget);
    sceneGraphPanel->cells.clear();
    sceneGraphPanel->children.clear();
    sceneGraphRows.clear();
    rowNodeByWidget.clear();

    Scene* scene = model.get_active_scene();
    lastScene = scene;
    lastSceneRevision = scene ? scene->get_revision() : 0;
    if (!scene) return;

    constexpr float INDENT = 28.0f;
    constexpr float ROW_H = 40.0f;

    // top row: the scene itself; click clears selection, drop moves a node to the top level
    auto* rootButton = new Button(200.0f, ROW_H, scene->name);
    rootButton->color = HUD_SECTION;
    rootButton->on_press = [this] { clear_selection(); };
    rootButton->on_drop_callback = [this](Widget* source) { return handle_scene_graph_drop(source, nullptr); };
    sceneGraphPanel->add(rootButton, 0, 0, 4);

    // prune view state for nodes that no longer exist
    std::unordered_set<const SceneNode*> alive;
    scene->for_each([&](SceneNode* n) { alive.insert(n); });
    for (auto it = collapsedNodes.begin(); it != collapsedNodes.end();)
        it = alive.count(*it) ? std::next(it) : collapsedNodes.erase(it);

    int row = 1;
    std::function<void(SceneNode*, int)> add_row = [&](SceneNode* n, int depth) {
        auto dropOnto = [this, n](Widget* source) { return handle_scene_graph_drop(source, n); };

        // indentation + expand/collapse toggle (leaves get a blank of the same size)
        sceneGraphPanel->add(new Spacer(INDENT * static_cast<float>(depth) + 1.0f, ROW_H), 0, row);
        const bool expanded = !collapsedNodes.count(n);
        if (!n->children.empty()) {
            auto* toggle = new Button(48.0f, ROW_H, expanded ? "v" : ">");
            toggle->on_press = [this, n] { toggle_expanded(n); };
            toggle->on_drop_callback = dropOnto;
            sceneGraphPanel->add(toggle, 1, row);
        } else {
            sceneGraphPanel->add(new Spacer(48.0f, ROW_H), 1, row);
        }

        // enabled checkbox, routed through the controller
        auto* enable = new Checkbox(ROW_H);
        enable->getter = [n] { return n->enabled; };
        enable->on_change = [this, n](bool on) { controller.set_node_enabled(n, on); };
        enable->on_drop_callback = dropOnto;
        sceneGraphPanel->add(enable, 2, row, 1, 1, Alignment::START, Alignment::CENTER);

        // name: click selects, drag onto another row to reparent
        auto* nameButton = new Button(160.0f, ROW_H, n->name.empty() ? "(unnamed)" : n->name);
        nameButton->draggable = true;
        nameButton->on_press = [this, n] { select_node(n); };
        nameButton->on_drop_callback = dropOnto;
        sceneGraphPanel->add(nameButton, 3, row);

        rowNodeByWidget[nameButton] = n;
        sceneGraphRows.push_back({n, nameButton, enable});
        ++row;

        if (expanded)
            for (const auto& child : n->children)
                add_row(child.get(), depth + 1);
    };
    for (const auto& root : scene->roots)
        add_row(root.get(), 0);

    refresh_scene_graph_rows();
}

void EditorUI::refresh_scene_graph_rows() {
    const SceneNode* selected = model.get_selected();
    for (auto& r : sceneGraphRows) {
        const std::string label = r.node->name.empty() ? "(unnamed)" : r.node->name;
        if (r.nameButton->label != label) r.nameButton->set_label(label);
        r.nameButton->color = (r.node == selected) ? HUD_ACCENT : HUD_BUTTON;
        // nodes hidden by themselves or an ancestor are drawn muted
        r.nameButton->textColor = r.node->is_enabled_in_hierarchy() ? TEXT_COLOR : ALT_TEXT_COLOR;
    }
}

void EditorUI::toggle_expanded(SceneNode* node) {
    if (!node) return;
    if (!collapsedNodes.erase(node))
        collapsedNodes.insert(node);
    rebuild_scene_graph();
}

bool EditorUI::handle_scene_graph_drop(Widget* source, SceneNode* newParent) {
    // an asset from the content drawer: mesh -> new node under the row, texture/material -> assign
    if (const AssetEntry* asset = drawer.asset_for_widget(source)) {
        if (!controller.drop_asset_on_node(*asset, newParent)) return false;
        rebuild_scene_graph();
        return true;
    }

    const auto it = rowNodeByWidget.find(source);
    if (it == rowNodeByWidget.end()) return false;
    SceneNode* node = it->second;
    if (!controller.reparent_node(node, newParent)) return false;
    if (newParent) collapsedNodes.erase(newParent);   // show the node in its new place
    rebuild_scene_graph();
    return true;
}

void EditorUI::save_scene() {
    Scene* scene = model.get_active_scene();
    if (!scene) return;
    if (scene->filePath.empty()) { show_save_as_dialog(); return; }
    if (!controller.save_current_scene()) dialog->show_message("Save Scene", "Could not write " + scene->filePath + ".");
}

// Save As: a name, written to assets/scenes/<name>.df. Overwriting another scene asks first;
// afterwards the scene uses the new file and name.
void EditorUI::show_save_as_dialog() {
    Scene* scene = model.get_active_scene();
    if (!scene) return;
    dialog->ask_text("Save Scene As", "Scene name (saved in assets/scenes):", scene->name,
        [this](const std::string& name) -> std::string {
            Scene* current = model.get_active_scene();
            if (!current) return "No scene is open.";
            const SaveAsTarget target = scene_save_as_target(model.get_assets(), name, current->filePath);
            if (!target.error.empty()) return target.error;
            auto write = [this, target] {
                if (!controller.save_scene_to(target.path)) dialog->show_message("Save Scene As", "Could not write " + target.path + ".");
                else rebuild_scene_graph();
            };
            if (target.exists && !target.isCurrent) {
                dialog->ask_confirm("Replace Scene", "\"" + name + ".df\" already exists.\nReplace it with this scene?", "Replace", write);
                return {};
            }
            write();
            return {};
        }, "Save");
}

void EditorUI::after_asset_change() {
    drawer.refresh();
    materialEditor.refresh_layout();
    rebuild_properties(model.get_selected());   // material / mesh pickers list file names
    rebuild_scene_graph();                      // the top row shows the scene name
}

void EditorUI::rename_selected() {
    const std::string& asset = drawer.get_selected_path();
    const bool drawerFirst = renameFocus == RenameFocus::Drawer && !asset.empty() && drawer.is_visible();
    if (drawerFirst) { request_rename_asset(asset); return; }
    if (SceneNode* node = model.get_selected()) { request_rename_node(node); return; }
    if (!asset.empty() && drawer.is_visible()) request_rename_asset(asset);
}

void EditorUI::request_rename_asset(const std::string& relativePath) {
    const AssetEntry* e = model.get_assets().find(relativePath);
    if (!e) return;
    std::string why;
    if (e->type == AssetType::Folder) { dialog->show_message("Rename", "Folders can't be renamed here."); return; }
    if (is_protected_asset(relativePath, &why)) { dialog->show_message("Rename", why); return; }
    const std::string fileName = std::filesystem::path(relativePath).filename().string();
    dialog->ask_text(std::string("Rename ") + asset_type_info(e->type).name, "New name for " + fileName + ":", e->name,
        [this, relativePath](const std::string& name) -> std::string {
            const AssetOpResult r = controller.rename_asset(relativePath, name);
            if (!r.ok) return r.error;
            after_asset_change();
            drawer.select(r.newRelativePath);
            return {};
        }, "Rename");
}

void EditorUI::rename_asset_to(const std::string& relativePath, const std::string& newName) {
    const AssetOpResult r = controller.rename_asset(relativePath, newName);
    after_asset_change();
    if (!r.ok) { dialog->show_message("Rename Material", r.error); return; }
    drawer.select(r.newRelativePath);
}

void EditorUI::request_rename_node(SceneNode* node) {
    if (!node) return;
    dialog->ask_text("Rename Node", "New name for " + node->name + ":", node->name,
        [this, node](const std::string& name) -> std::string {
            const std::string error = controller.rename_node(node, name);
            if (!error.empty()) return error;
            rebuild_properties(model.get_selected());
            return {};
        }, "Rename");
}

void EditorUI::request_delete_asset(const std::string& relativePath) {
    const AssetEntry* e = model.get_assets().find(relativePath);
    if (!e) return;
    std::string why;
    if (e->type == AssetType::Folder) { dialog->show_message("Delete", "Folders can't be deleted here."); return; }
    if (is_protected_asset(relativePath, &why)) { dialog->show_message("Delete", why); return; }
    const std::string usage = controller.describe_asset_usage(relativePath);
    const std::string fileName = std::filesystem::path(relativePath).filename().string();
    dialog->ask_confirm("Delete " + std::string(asset_type_info(e->type).name),
                        "Delete " + fileName + "?" + (usage.empty() ? "" : "\n" + usage) + "\nThe file is removed from disk.", "Delete",
        [this, relativePath] {
            const Material* open = materialEditor.get_material();
            const bool editorShowsIt = open && open->relativePath == relativePath;
            const AssetOpResult r = controller.delete_asset(relativePath);
            if (!r.ok) { dialog->show_message("Delete", r.error); return; }
            if (editorShowsIt) materialEditor.close();
            after_asset_change();
        });
}

void EditorUI::toggle_camera_mode() {
    controller.toggle_camera_mode();
}




void EditorUI::rebuild_properties(SceneNode* node) {
    Panel* content = propertiesDock ? propertiesDock->content : nullptr;
    if (!content) return;
    propertiesDock->clear_content();
    rows.clear();

    if (!node) {
        content->add(new Label(200.0f, 28.0f, "(no selection)"), 0, 0);
        return;
    }

    std::vector<Property> props;
    node->collect_properties(props);

    rows.reserve(props.size());   // prevent reallocation while we build

    int gridRow = 0;
    int nextCol = 1;
    content->gapY = 6.0f;
    bool materialRowHasEdit = false;
    for (auto& p : props) {
        if (!p.is_visible()) continue;
        rows.emplace_back();
        size_t rowIndex = rows.size() - 1;
        PropertyRow& row = rows[rowIndex];

        row.prop = std::move(p);
        {
            // every edit goes through the controller (one place to hook undo/dirty state later)
            auto setter = row.prop.setter;
            row.prop.setter = [this, setter](const void* value) { controller.apply_property(setter, value); };
        }
        row.pull();

        // a name starting with two spaces continues the previous line (e.g. "  ambient")
        const bool inlineRow = row.prop.name.rfind("  ", 0) == 0 && gridRow > 0;
        int baseCol = 1;
        if (inlineRow) {
            --gridRow;
            content->add(new Label(80.0f, 28.0f, row.prop.name.substr(2)), nextCol, gridRow);
            baseCol = nextCol + 1;
        } else {
            content->add(new Label(100.0f, 28.0f, row.prop.name), 0, gridRow);
        }

        switch (row.prop.type) {
            case PropertyType::Vec3: {
                const char* axes[] = { "X", "Y", "Z" };
                TextField<float>* fields[3] = { nullptr, nullptr, nullptr };
                for (int i = 0; i < 3; ++i) {
                    auto* tf = new TextField<float>(60.0f, 28.0f, axes[i], 12, true);
                    tf->set_text(format_float(row.v3[i], 3));
                    tf->onCommit = [this, rowIndex, i](float n) {
                        rows[rowIndex].v3[i] = n;
                        rows[rowIndex].push();
                    };
                    content->add(tf, baseCol + i, gridRow);
                    fields[i] = tf;
                }
                row.tfX = fields[0];
                row.tfY = fields[1];
                row.tfZ = fields[2];
                break;
            }
            case PropertyType::Float: {
                auto* tf = new TextField<float>(120.0f, 28.0f, "", 16, true);
                tf->set_text(format_float(row.f, 3));
                tf->onCommit = [this, rowIndex](float n) {
                    rows[rowIndex].f = n;
                    rows[rowIndex].push();
                };
                content->add(tf, baseCol, gridRow);
                row.tfFloat = tf;
                break;
            }
            case PropertyType::Color: {
                // swatch + picker popup, writing the same vec4 property
                auto* swatch = new ColorSwatch(64.0f, HUD_CONTROL_H, &rows[rowIndex].v4);
                swatch->on_change = [this, rowIndex](const vmath::vec4&) { rows[rowIndex].push(); };
                content->add(swatch, baseCol, gridRow, 1, 1, Alignment::START, Alignment::CENTER);
                break;
            }
            case PropertyType::Enum: {
                auto* dd = new Dropdown(160.0f, 28.0f, "",
                                        row.prop.enumNames,
                                        &rows[rowIndex].i);
                dd->onChange = [this, rowIndex](int newIndex) {
                    rows[rowIndex].i = newIndex;
                    rows[rowIndex].push();
                    rebuild_properties(model.get_selected());   // e.g. light type changes the visible fields
                };
                content->add(dd, baseCol, gridRow, 2);
                row.dropdown = dd;
                if (row.prop.addAsset != AssetType::Unknown) {
                    const std::string propName = row.prop.name;
                    const AssetType type = row.prop.addAsset;
                    dd->onAdd = [this, propName, type] {
                        start_add_asset(type, [this, propName](const std::string& value) { select_property_choice(propName, value); });
                    };
                }
                if (row.prop.addAsset == AssetType::Material) {
                    // short reference here; the Material panel does the editing
                    auto* edit = new Button(70.0f, 28.0f, "Edit");
                    edit->on_press = [this] { open_material_panel(model.get_selected()); };
                    content->add(edit, baseCol + 2, gridRow);
                    materialRowHasEdit = true;
                }
                break;
            }
            case PropertyType::Bool: {
                auto* b = new Checkbox(HUD_CONTROL_H, &rows[rowIndex].b);
                b->on_change = [this, rowIndex](bool) {
                    rows[rowIndex].push();
                    rebuild_properties(model.get_selected());
                };
                content->add(b, baseCol, gridRow, 1, 1, Alignment::START, Alignment::CENTER);
                break;
            }
            case PropertyType::String: {
                auto* tf = new TextField<std::string>(160.0f, 28.0f, "", 64, false);
                tf->set_text(row.str);
                tf->onCommit = [this, rowIndex](const std::string& s) {
                    rows[rowIndex].str = s;
                    rows[rowIndex].push();
                };
                if (row.prop.name == "Name") {
                    // node names must stay unique (camera:<name> references); cameras take theirs along
                    tf->onCommit = [this, node](const std::string& s) {
                        const std::string error = controller.rename_node(node, s);
                        if (!error.empty()) dialog->show_message("Rename Node", error);
                    };
                }
                content->add(tf, baseCol, gridRow);
                row.tfString = tf;
                break;
            }
            default:
                break;
        }
        switch (row.prop.type) {
            case PropertyType::Vec3:  nextCol = baseCol + 3; break;
            case PropertyType::Enum:  nextCol = baseCol + (materialRowHasEdit ? 3 : 2); materialRowHasEdit = false; break;
            default:                  nextCol = baseCol + 1; break;
        }
        gridRow++;
    }

}