#ifndef CS370_FA26_MATERIALEDITOR_H
#define CS370_FA26_MATERIALEDITOR_H

#include <deque>
#include <memory>
#include <string>
#include <vector>
#include "../kitUI/widgets.h"
#include "../content/materiallibrary.h"
#include "property.h"
#include "editorcontroller.h"

// Material Editor panel (View). Shows one shared Material asset: name and mode, then only the
// fields that mode uses. Fields are described as Property rows (collect_material_properties);
// every setter goes through EditorController::edit_material, which applies the change live to
// every mesh using the material and autosaves the .dfmat (no Save button).
class MaterialEditor {
public:
    MaterialEditor(SceneModel& model, EditorController& controller);

    // Starts an asset creation flow ("+ Add..."); calls back with the new asset's path.
    using AssetCreated = std::function<void(const std::string& path)>;
    std::function<void(AssetType, AssetCreated)> startAdd;
    // The Name field renames the .dfmat (EditorUI runs the rename and reports problems).
    std::function<void(const std::string& relativePath, const std::string& newName)> renameAsset;
    void refresh_layout() { layoutKey.clear(); }   // rebuild on the next update (e.g. after a rename)

    void init();                              // its own top-level panel, hidden until opened
    void set_position(float x, float y);
    bool is_visible() const { return section && section->is_open(); }
    DockPanel* panel() const { return section; }
    void open(const std::shared_ptr<Material>& material);
    void close();
    bool is_open() const { return static_cast<bool>(material); }
    const Material* get_material() const { return material.get(); }
    void update();                            // pull values; rebuild when the field layout changes

private:
    struct Row {
        Property prop;
        bool b = false;
        float f = 0.0f;
        vmath::vec4 v4{1.0f};
        int i = 0;
        std::string str;
        TextField<float>* tfFloat = nullptr;
        TextField<float>* tfColor[4] = {nullptr, nullptr, nullptr, nullptr};
        TextField<std::string>* tfString = nullptr;
        Checkbox* toggle = nullptr;
        Dropdown* dropdown = nullptr;
        void pull();
        void push();
    };

    SceneModel& model;
    EditorController& controller;
    DockPanel* section = nullptr;            // shared panel chrome (X closes)
    void release();                           // forget the material, clear the rows
    std::shared_ptr<Material> material;
    std::deque<Row> rows;                     // deque: widgets keep pointers into rows
    std::string layoutKey;
    unsigned lastRevision = 0;

    void rebuild();
    void select_choice(const std::string& propName, const std::string& value);   // after "+ Add..."
    std::string layout_key() const;
    std::vector<std::string> texture_choices() const;   // "(none)" first, then texture paths
};

// The editable fields of a material for its current mode. Setters call apply(change).
void collect_material_properties(const std::shared_ptr<Material>& material,
                                 const std::vector<std::string>& textureChoices,
                                 const std::function<void(std::function<void(MaterialAsset&)>)>& apply,
                                 std::vector<Property>& out);

#endif // CS370_FA26_MATERIALEDITOR_H
