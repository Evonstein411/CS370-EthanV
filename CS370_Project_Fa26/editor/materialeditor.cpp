#include "../content/assetnames.h"
#include "materialeditor.h"

#include <algorithm>
#include "../kitUI/hud.h"
#include "../nodes/cameracomponent.h"
#include "../nodes/scenenode.h"
#include "../scene/scene.h"

namespace {
    using Apply = std::function<void(std::function<void(MaterialAsset&)>)>;
    using Material_ptr = std::shared_ptr<Material>;

    Property color_property(const std::string& name, const Material_ptr& m, vmath::vec4 MaterialAsset::* field, const Apply& apply) {
        return {name, PropertyType::Color,
                [m, field](void* p) { *static_cast<vmath::vec4*>(p) = m->data.*field; },
                [field, apply](const void* p) {
                    const vmath::vec4 v = *static_cast<const vmath::vec4*>(p);
                    apply([field, v](MaterialAsset& d) { d.*field = v; });
                }};
    }

    int choice_index(const std::vector<std::string>& choices, const std::string& value) {
        const auto it = std::find(choices.begin(), choices.end(), value);
        return it == choices.end() ? 0 : static_cast<int>(it - choices.begin());
    }
}

namespace {
    // texture pickers show short names; the paths stay in enumValues, and "+ Add..." imports one
    void as_texture_choice(Property& p) {
        p.enumValues = p.enumNames;
        p.enumNames = asset_display_names(p.enumValues);
        p.addAsset = AssetType::Texture;
    }
}

void collect_material_properties(const Material_ptr& m, const std::vector<std::string>& textures,
                                 const Apply& apply, std::vector<Property>& out) {
    out.push_back({"Name", PropertyType::String,
                   [m](void* p) { *static_cast<std::string*>(p) = m->data.name; },
                   [apply](const void* p) { const std::string s = *static_cast<const std::string*>(p);
                                            apply([s](MaterialAsset& d) { d.name = s; }); }});
    out.push_back({"  mode", PropertyType::Enum,
                   [m](void* p) { *static_cast<int*>(p) = static_cast<int>(m->data.mode); },
                   [apply](const void* p) { const int v = *static_cast<const int*>(p);
                                            apply([v](MaterialAsset& d) { d.mode = static_cast<MaterialMode>(v); }); },
                   0.0f, 0.0f, material_mode_names()});

    const MaterialAsset& d = m->data;
    if (d.mode == MaterialMode::SolidColor) {
        out.push_back(color_property("Color", m, &MaterialAsset::color, apply));
        return;
    }
    if (d.mode == MaterialMode::Texture) {
        out.push_back({"Unlit", PropertyType::Bool,
                       [m](void* p) { *static_cast<bool*>(p) = m->data.unlit; },
                       [apply](const void* p) { const bool v = *static_cast<const bool*>(p);
                                                apply([v](MaterialAsset& md) { md.unlit = v; }); }});
        out.push_back(color_property("  tint", m, &MaterialAsset::color, apply));
    }
    if (d.mode == MaterialMode::Phong || !d.unlit) {
        out.push_back(color_property("Ambient", m, &MaterialAsset::ambient, apply));
        out.push_back(color_property("  diffuse", m, &MaterialAsset::diffuse, apply));
        out.push_back(color_property("Specular", m, &MaterialAsset::specular, apply));
        out.push_back({"  shininess", PropertyType::Float,
                       [m](void* p) { *static_cast<float*>(p) = m->data.shininess; },
                       [apply](const void* p) { const float v = std::max(1.0f, *static_cast<const float*>(p));
                                                apply([v](MaterialAsset& md) { md.shininess = v; }); },
                       1.0f, 256.0f});
    }
    if (d.mode != MaterialMode::Texture) return;

    // texture layers: the existing ones plus one empty slot; "(none)" removes a layer
    const size_t shown = std::min<size_t>(d.layers.size() + 1, MAX_TEXTURE_LAYERS);
    for (size_t li = 0; li < shown; ++li) {
        const std::string prefix = "Layer " + std::to_string(li + 1);
        out.push_back({prefix, PropertyType::Enum,
                       [m, li, textures](void* p) {
                           *static_cast<int*>(p) = li < m->data.layers.size() ? choice_index(textures, m->data.layers[li].texture) : 0;
                       },
                       [apply, li, textures](const void* p) {
                           const int v = *static_cast<const int*>(p);
                           apply([li, v, textures](MaterialAsset& md) {
                               if (v <= 0) { if (li < md.layers.size()) md.layers.erase(md.layers.begin() + static_cast<long>(li)); return; }
                               if (li >= md.layers.size()) md.layers.push_back(TextureLayer{});
                               md.layers[li].texture = textures[static_cast<size_t>(v)];
                           });
                       },
                       0.0f, 0.0f, textures});
        as_texture_choice(out.back());
        if (li >= d.layers.size()) break;
        if (li > 0)
            out.push_back({"  blend", PropertyType::Enum,
                           [m, li](void* p) { *static_cast<int*>(p) = static_cast<int>(m->data.layers[li].blend); },
                           [apply, li](const void* p) { const int v = *static_cast<const int*>(p);
                               apply([li, v](MaterialAsset& md) { if (li < md.layers.size()) md.layers[li].blend = static_cast<LayerBlend>(v); }); },
                           0.0f, 0.0f, layer_blend_names()});
        out.push_back({"  factor", PropertyType::Float,
                       [m, li](void* p) { *static_cast<float*>(p) = m->data.layers[li].factor; },
                       [apply, li](const void* p) { const float v = std::clamp(*static_cast<const float*>(p), 0.0f, 1.0f);
                           apply([li, v](MaterialAsset& md) { if (li < md.layers.size()) md.layers[li].factor = v; }); },
                       0.0f, 1.0f});
        out.push_back({"  wrap", PropertyType::Enum,
                       [m, li](void* p) { *static_cast<int*>(p) = static_cast<int>(m->data.layers[li].wrap); },
                       [apply, li](const void* p) { const int v = *static_cast<const int*>(p);
                           apply([li, v](MaterialAsset& md) { if (li < md.layers.size()) md.layers[li].wrap = static_cast<TextureWrap>(v); }); },
                       0.0f, 0.0f, texture_wrap_names()});
    }

    out.push_back({"Normal map", PropertyType::Enum,
                   [m, textures](void* p) { *static_cast<int*>(p) = choice_index(textures, m->data.normalMap); },
                   [apply, textures](const void* p) { const int v = *static_cast<const int*>(p);
                       apply([v, textures](MaterialAsset& md) { md.normalMap = v <= 0 ? std::string() : textures[static_cast<size_t>(v)]; }); },
                   0.0f, 0.0f, textures});
        as_texture_choice(out.back());
    if (!d.normalMap.empty())
        out.push_back({"  wrap", PropertyType::Enum,
                       [m](void* p) { *static_cast<int*>(p) = static_cast<int>(m->data.normalWrap); },
                       [apply](const void* p) { const int v = *static_cast<const int*>(p);
                           apply([v](MaterialAsset& md) { md.normalWrap = static_cast<TextureWrap>(v); }); },
                       0.0f, 0.0f, texture_wrap_names()});
}

// ---------------------------------------------------------------------------

void MaterialEditor::Row::pull() {
    switch (prop.type) {
        case PropertyType::Bool:   prop.getter(&b);  break;
        case PropertyType::Float:  prop.getter(&f);  break;
        case PropertyType::Color:  prop.getter(&v4); break;
        case PropertyType::Enum:   prop.getter(&i);  break;
        case PropertyType::String: prop.getter(&str); break;
        default: break;
    }
    if (tfFloat && !tfFloat->is_focused()) tfFloat->set_text(format_float(f, 3));
    for (int c = 0; c < 4; ++c)
        if (tfColor[c] && !tfColor[c]->is_focused()) tfColor[c]->set_text(format_float(v4[c], 2));
    if (tfString && !tfString->is_focused()) tfString->set_text(str);
    if (dropdown && !dropdown->is_focused()) dropdown->set_selected(i);
}

void MaterialEditor::Row::push() {
    switch (prop.type) {
        case PropertyType::Bool:   prop.setter(&b);  break;
        case PropertyType::Float:  prop.setter(&f);  break;
        case PropertyType::Color:  prop.setter(&v4); break;
        case PropertyType::Enum:   prop.setter(&i);  break;
        case PropertyType::String: prop.setter(&str); break;
        default: break;
    }
}

MaterialEditor::MaterialEditor(SceneModel& model, EditorController& controller)
    : model(model), controller(controller) {}

void MaterialEditor::init() {
    section = new DockPanel(340.0f, 75.0f, 420.0f, 300.0f, "Material Editor");
    section->hidden = true;
    section->on_close = [this] { release(); };   // X (or View) closes: drop the material too
}

void MaterialEditor::set_position(float x, float y) {
    if (!section) return;
    section->x = x;
    section->y = y;
}

void MaterialEditor::select_choice(const std::string& propName, const std::string& value) {
    if (!material) return;
    rebuild();   // the new asset is in the choices now
    for (Row& row : rows) {
        if (row.prop.name != propName) continue;
        const int idx = row.prop.choice_for(value);
        if (idx < 0) return;
        row.i = idx;
        row.push();
        if (row.dropdown) row.dropdown->set_selected(idx);
        return;
    }
}

void MaterialEditor::open(const std::shared_ptr<Material>& newMaterial) {
    material = newMaterial;
    if (!section) return;
    if (material) section->open(); else section->close();
    section->collapsed = false;
    layoutKey.clear();
    rebuild();
}

void MaterialEditor::release() {
    material.reset();
    rows.clear();
    if (section) section->clear_content();
}

void MaterialEditor::close() {
    release();
    if (section && section->is_open()) section->close();
}

std::vector<std::string> MaterialEditor::texture_choices() const {
    std::vector<std::string> out = {"(none)"};
    for (const AssetEntry* e : model.get_assets().all_of_type(AssetType::Texture))
        out.push_back(e->relativePath);
    std::sort(out.begin() + 1, out.end());
    // camera images of the active scene: "camera:<node name>"
    if (Scene* scene = model.get_active_scene()) {
        scene->for_each([&](SceneNode* node) {
            if (node && node->get_component<CameraComponent>()) {
                const std::string path = camera_texture_path(node->name);
                if (std::find(out.begin(), out.end(), path) == out.end()) out.push_back(path);
            }
        });
    }
    // keep a reference to a camera that no longer exists visible instead of dropping it
    if (material)
        for (const TextureLayer& layer : material->data.layers)
            if (std::find(out.begin(), out.end(), layer.texture) == out.end()) out.push_back(layer.texture);
    return out;
}

std::string MaterialEditor::layout_key() const {
    if (!material) return {};
    const MaterialAsset& d = material->data;
    return std::to_string(static_cast<int>(d.mode)) + "/" + std::to_string(d.unlit) + "/" +
           std::to_string(d.layers.size()) + "/" + std::to_string(d.normalMap.empty()) + "/" +
           std::to_string(model.get_assets().all_of_type(AssetType::Texture).size()) + "/" +
           std::to_string(texture_choices().size());   // cameras added/removed refresh the dropdowns
}

void MaterialEditor::rebuild() {
    if (!section || !material) return;
    section->clear_content();
    rows.clear();
    layoutKey = layout_key();
    lastRevision = material->revision;
    Panel* content = section->content;

    content->add(new Label(300.0f, 28.0f, material->relativePath), 0, 0, 4);

    std::vector<Property> props;
    Material* target = material.get();
    collect_material_properties(material, texture_choices(),
        [this, target](std::function<void(MaterialAsset&)> change) { controller.edit_material(*target, change); },
        props);

    // Rows whose name starts with two spaces (layer blend/factor/wrap) are drawn compactly on
    // the same line as the row before them, so a whole layer fits on one line.
    int gridRow = 0;
    int column = 1;
    for (Property& p : props) {
        rows.emplace_back();
        Row& row = rows.back();
        row.prop = std::move(p);
        row.pull();
        Row* r = &row;
        const bool inlineRow = row.prop.name.rfind("  ", 0) == 0;
        if (!inlineRow) {
            ++gridRow;
            column = 1;
            content->add(new Label(110.0f, 28.0f, row.prop.name), 0, gridRow);
        } else {
            content->add(new Label(84.0f, 28.0f, row.prop.name.substr(2)), column++, gridRow);
        }
        const bool layerRow = row.prop.name.rfind("Layer", 0) == 0 || row.prop.name == "Normal map";
        switch (row.prop.type) {
            case PropertyType::Float: {
                auto* tf = new TextField<float>(inlineRow ? 60.0f : 120.0f, 28.0f, "", 16, true);
                tf->set_text(format_float(row.f, inlineRow ? 2 : 3));
                tf->onCommit = [r](float n) { r->f = n; r->push(); };
                content->add(tf, column, gridRow, inlineRow ? 1 : 2);
                column += inlineRow ? 1 : 2;
                row.tfFloat = tf;
                break;
            }
            case PropertyType::Color: {
                // swatch + picker popup; ambient/diffuse/specular stay narrow on one line
                auto* swatch = new ColorSwatch(64.0f, HUD_CONTROL_H, &row.v4);
                swatch->on_change = [r](const vmath::vec4&) { r->push(); };
                content->add(swatch, column++, gridRow, 1, 1, Alignment::START, Alignment::CENTER);
                break;
            }
            case PropertyType::Enum: {
                const float width = inlineRow ? 110.0f : (layerRow ? 220.0f : 270.0f);
                auto* dd = new Dropdown(width, 28.0f, "", row.prop.enumNames, &row.i);
                dd->onChange = [r](int idx) { r->i = idx; r->push(); };
                if (row.prop.addAsset != AssetType::Unknown && startAdd) {
                    const std::string propName = row.prop.name;
                    const AssetType type = row.prop.addAsset;
                    dd->onAdd = [this, propName, type] {
                        startAdd(type, [this, propName](const std::string& value) { select_choice(propName, value); });
                    };
                }
                const int span = inlineRow ? 1 : (layerRow ? 1 : 4);
                content->add(dd, column, gridRow, span);
                column += span;
                row.dropdown = dd;
                break;
            }
            case PropertyType::Bool: {
                auto* b = new Checkbox(HUD_CONTROL_H, &row.b);
                b->on_change = [r](bool) { r->push(); };
                content->add(b, column++, gridRow, 1, 1, Alignment::START, Alignment::CENTER);
                row.toggle = b;
                break;
            }
            case PropertyType::String: {
                auto* tf = new TextField<std::string>(220.0f, 28.0f, "", 64, false);
                tf->set_text(row.str);
                tf->onCommit = [r](const std::string& s) { r->str = s; r->push(); };
                if (row.prop.name == "Name" && renameAsset && !material->relativePath.empty()) {
                    // the name is the file name: renaming here renames materials/<name>.dfmat
                    tf->onCommit = [this](const std::string& s) { renameAsset(material->relativePath, s); };
                }
                content->add(tf, column++, gridRow);
                row.tfString = tf;
                break;
            }
            default:
                break;
        }
    }
}

void MaterialEditor::update() {
    if (!material) return;
    if (layout_key() != layoutKey) {
        // structure changed (mode, unlit, layer added/removed, normal map on/off): new field set.
        // Deferred widget destruction in the HUD makes this safe from inside a widget callback.
        rebuild();
        return;
    }
    if (material->revision != lastRevision) {
        lastRevision = material->revision;
        for (Row& row : rows) row.pull();
    }
}
