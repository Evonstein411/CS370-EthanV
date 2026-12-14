#ifndef CS370_FA26_EDITORUI_H
#define CS370_FA26_EDITORUI_H

#include "../scene/scenemodel.h"
#include "../nodes/meshcomponent.h"
#include <string>
#include <unordered_map>
#include <unordered_set>

#include "editorcontroller.h"
#include "../kitUI/hud.h"
#include "../kitUI/widgets.h"
#include "property.h"
#include "contentdrawer.h"
#include "materialeditor.h"

struct PropertyRow {
    Property prop;

    bool b = false;
    float f = 0.0f;
    vmath::vec3 v3{0.0f};
    vmath::vec4 v4{1.0f};
    int i = 0;
    std::string str;

    TextField<float>* tfFloat = nullptr;
    TextField<float>* tfX = nullptr;
    TextField<float>* tfY = nullptr;
    TextField<float>* tfZ = nullptr;
    TextField<int>*    tfBool = nullptr;
    TextField<std::string>* tfString = nullptr;
    Dropdown*          dropdown = nullptr;

    void pull() {
        switch (prop.type) {
            case PropertyType::Bool:   prop.getter(&b);  break;
            case PropertyType::Float:  prop.getter(&f);  break;
            case PropertyType::Vec3:   prop.getter(&v3); break;
            case PropertyType::Color:  prop.getter(&v4); break;
            case PropertyType::Enum:   prop.getter(&i);  break;
            case PropertyType::String: prop.getter(&str); break;
        }

        if (tfFloat  && !tfFloat->is_focused())  tfFloat->set_text(format_float(f, 3));
        if (tfX      && !tfX->is_focused())      tfX->set_text(format_float(v3[0], 3));
        if (tfY      && !tfY->is_focused())      tfY->set_text(format_float(v3[1], 3));
        if (tfZ      && !tfZ->is_focused())      tfZ->set_text(format_float(v3[2], 3));
        if (tfBool   && !tfBool->is_focused())   tfBool->set_text(b ? "1" : "0");
        if (tfString && !tfString->is_focused()) tfString->set_text(str);
        if (dropdown && !dropdown->is_focused()) dropdown->set_selected(i);
    }

    void push() {
        switch (prop.type) {
            case PropertyType::Bool:   prop.setter(&b);  break;
            case PropertyType::Float:  prop.setter(&f);  break;
            case PropertyType::Vec3:   prop.setter(&v3); break;
            case PropertyType::Color:  prop.setter(&v4); break;
            case PropertyType::Enum:   prop.setter(&i);  break;
            case PropertyType::String: prop.setter(&str); break;
        }

    }
};


class EditorUI {
public:
    explicit EditorUI(SceneModel& model, EditorController& controller);
    ~EditorUI();

    void init();
    void update();      // pull from model → fields
    void apply();       // fields → model

    // commands (called by buttons or EditorController)
    void select_node(SceneNode* node);
    void clear_selection();
    void add_object();
    void delete_selected();

    void rebuild_properties(SceneNode* node);
    void rebuild_scene_graph();
    void refresh_scene_graph_rows();   // labels, colors and selection highlight, no rebuild
    void toggle_expanded(SceneNode* node);
    bool handle_scene_graph_drop(Widget* source, SceneNode* newParent);   // nullptr = top level

    void save_scene();               // to its file; a scene without one asks for a name first
    void show_save_as_dialog();      // name the scene; saves to assets/scenes/<name>.df

    // Renaming / deleting (drawer context menu, F2, Material Editor name field)
    void rename_selected();          // F2: the drawer item or the scene node, whichever was used last
    void request_rename_asset(const std::string& relativePath);
    void request_rename_node(SceneNode* node);
    void request_delete_asset(const std::string& relativePath);
    void rename_asset_to(const std::string& relativePath, const std::string& newName);   // Material Editor
    Dialog* get_dialog() const { return dialog; }
    ContentDrawer& get_drawer() { return drawer; }

    void toggle_camera_mode();

    void toggle_material_panel();
    void open_material_panel(SceneNode* node);   // the node's mesh material, if any

private:
    using AssetCreated = MaterialEditor::AssetCreated;
    struct AddAssetFlow {
        AssetType type;
        std::function<void(AssetCreated)> start;
    };
    std::vector<AddAssetFlow> addAssetFlows;     // "+ Add..." per asset type
    AssetCreated pendingMeshAdd;                 // waiting on the mesh file browser
    AssetCreated pendingTextureAdd;              // waiting on the texture file browser
    const Material* lastSelectedMaterial = nullptr;

    void build_menus();
    void build_add_asset_flows();
    void start_add_asset(AssetType type, AssetCreated done);
    void select_property_choice(const std::string& propName, const std::string& value);
    std::shared_ptr<Material> material_of(SceneNode* node) const;

private:
    SceneModel& model;
    EditorController& controller;
    int selectedMesh = -1;
    int selectedType = -1;
    int selectedTexture = -1;
    int selectedDrawMode = 0;

    Canvas* root = nullptr;
    Panel* topbar = nullptr;
    Panel* sceneGraphPanel = nullptr;


    static constexpr float PANEL_TOP = 75.0f;    // first row under the top bar
    DockPanel* propertiesDock = nullptr;
    std::vector<PropertyRow> rows;
    MaterialEditor materialEditor;


    Dialog* dialog = nullptr;             // shared: Save As, rename, delete confirmation, messages
    // F2 renames what the user worked with last: a drawer item or the selected scene node
    enum class RenameFocus { Scene, Drawer };
    RenameFocus renameFocus = RenameFocus::Scene;
    void after_asset_change();            // refresh views that show asset names

    // top bar
    MenuDropdown* addMenu = nullptr;      // Add: object, lights, camera, mirror
    MenuDropdown* sceneMenu = nullptr;    // Scene: new, load, save, save as
    MenuDropdown* editorMenu = nullptr;   // Editor: delete, clear selection
    MenuDropdown* viewMenu = nullptr;     // View: show/hide every major panel
    ToolStrip* toolStrip = nullptr;       // Ortho/Persp, Move/Rotate/Scale (E/R/T), World/Local (X)


    DockPanel* sceneGraphDock = nullptr;

    // scene graph tree rows (rebuilt whenever the scene structure revision changes)
    struct SceneGraphRow {
        SceneNode* node = nullptr;
        Button* nameButton = nullptr;
        Checkbox* enableBox = nullptr;
    };
    std::vector<SceneGraphRow> sceneGraphRows;
    std::unordered_map<const Widget*, SceneNode*> rowNodeByWidget;   // drag sources -> nodes
    std::unordered_set<const SceneNode*> collapsedNodes;              // view-only state
    const Scene* lastScene = nullptr;
    unsigned lastSceneRevision = 0;


    //file browsers
    FileBrowser* sceneBrowser = nullptr;
    FileBrowser* meshBrowser = nullptr;
    FileBrowser* textureBrowser = nullptr;


    SceneNode* lastSelected = nullptr;

    ContentDrawer drawer;




};

#endif // CS370_FA26_EDITORUI_H