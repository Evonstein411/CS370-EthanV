//
// Created by ethan on 11/18/2026.
//

#include "editorcontroller.h"
#include "hud.h"
#include "../common/GLFWutils.h"
#include "rendering/camera.h"
#include "../nodes/transformmath.h"
#include "../content/assetpaths.h"
#include "../content/materialasset.h"
#include "../rendering/geometry.h"
#include "../rendering/textures.h"
#include "../content/materiallibrary.h"
#include "../nodes/cameracomponent.h"
#include "gizmomath.h"
#include <filesystem>
#include <cmath>
#include <functional>


EditorController::EditorController(SceneModel& model, Renderer& view) : model(model), view(view) {}



void EditorController::handle_key(int key, int action, int mods) {
    // track Ctrl before the HUD can swallow the release
    if (key == GLFW_KEY_LEFT_CONTROL || key == GLFW_KEY_RIGHT_CONTROL)
        ctrlDown = action != GLFW_RELEASE;
    if (key == GLFW_KEY_LEFT_SHIFT || key == GLFW_KEY_RIGHT_SHIFT)
        shiftDown = action != GLFW_RELEASE;   // shift + wheel scrolls panels sideways

    if (HUD::instance().key(key, action)) return;
    if (HUD::instance().run_shortcut(key, action, mods)) return;   // e.g. Ctrl+Space (drawer)

    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
        clear_selection();
        return;
    }

    if (key == GLFW_KEY_DELETE && action == GLFW_PRESS) {
        delete_selected();
        return;
    }

    if (handle_gizmo_keys(key, action)) return;
    if (model.get_active_gizmo() != GizmoAxis::NONE) return;   // no camera moves mid-drag (Ctrl snaps)
    handle_camera_keys(key, action);
}

void EditorController::handle_mouse_button(int button, int action, double x, double y) {
    float mx = static_cast<float>(x);
    float my = static_cast<float>(y);


    if (HUD::instance().mouse_button(mx, my, button, action)) return;

    if (button == GLFW_MOUSE_BUTTON_RIGHT) {
        rightMouseDown = (action == GLFW_PRESS);
        if (rightMouseDown) {
            lastMouseX = x;
            lastMouseY = y;
        }
        return;
    }

    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS) {
        handle_selection_click(x, y);
    }

    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_RELEASE) {
        model.set_active_gizmo(GizmoAxis::NONE);
    }
}

void EditorController::handle_cursor(double x, double y) {
    float mx = static_cast<float>(x);
    float my = static_cast<float>(y);

    HUD::instance().cursor(mx, my);

    if (rightMouseDown) {
        float dx = static_cast<float>(x - lastMouseX);
        float dy = static_cast<float>(y - lastMouseY);
        lastMouseX = x;
        lastMouseY = y;

        Camera& cam = model.get_active_camera();
        if (cam.get_mode() == CameraMode::ORTHO) {
            cam.add_azimuth(-dx * mouseLookSensitivity);
            cam.add_elevation(-dy * mouseLookSensitivity);
            // clamp elevation
            float el = cam.get_elevation();
            if (el > 179.0f) cam.set_elevation(179.0f);
            if (el < 1.0f)   cam.set_elevation(1.0f);
            update_ortho_eye();
        } else {
            cam.add_azimuth(dx * mouseLookSensitivity);
            cam.add_elevation(-dy * mouseLookSensitivity);
            float el = cam.get_elevation();
            if (el > 89.0f)  cam.set_elevation(89.0f);
            if (el < -89.0f) cam.set_elevation(-89.0f);
        }
        return;
    }

    update_gizmo_drag(mx, my);
}

// ---------------------------------------------------------------------------
// Transform gizmos (handle layout and drag math live in gizmomath)
// ---------------------------------------------------------------------------

bool EditorController::handle_gizmo_keys(int key, int action) {
    // Gizmo keys: E = Move, R = Rotate, T = Scale, X = local/world. W stays a camera key
    // (forward in perspective, tilt in ortho) at all times; none of these have camera bindings.
    if (rightMouseDown) return false;   // right-mouse looking: leave every key to the camera
    if (key != GLFW_KEY_E && key != GLFW_KEY_R && key != GLFW_KEY_T && key != GLFW_KEY_X) return false;
    if (action != GLFW_PRESS) return true;   // swallow repeats
    if (key == GLFW_KEY_E) set_gizmo_mode(GizmoMode::Translate);
    if (key == GLFW_KEY_R) set_gizmo_mode(GizmoMode::Rotate);
    if (key == GLFW_KEY_T) set_gizmo_mode(GizmoMode::Scale);
    if (key == GLFW_KEY_X) toggle_gizmo_space();
    return true;
}

void EditorController::set_gizmo_mode(GizmoMode mode) {
    model.set_active_gizmo(GizmoAxis::NONE);
    model.set_gizmo_mode(mode);
}

void EditorController::cycle_gizmo_mode() {
    switch (model.get_gizmo_mode()) {
        case GizmoMode::Translate: set_gizmo_mode(GizmoMode::Rotate); break;
        case GizmoMode::Rotate: set_gizmo_mode(GizmoMode::Scale); break;
        default: set_gizmo_mode(GizmoMode::Translate); break;
    }
}

void EditorController::toggle_gizmo_space() {
    model.set_active_gizmo(GizmoAxis::NONE);
    model.set_gizmo_space(model.get_gizmo_space() == GizmoSpace::World ? GizmoSpace::Local : GizmoSpace::World);
}

void EditorController::begin_gizmo_drag(GizmoAxis handle, float x, float y) {
    SceneNode* selected = model.get_selected();
    if (!selected) return;
    const Camera& cam = model.get_active_camera();
    const GizmoMode mode = model.get_gizmo_mode();

    model.set_active_gizmo(handle);
    dragFrame = gizmo_frame(*selected, gizmo_space_for(mode, model.get_gizmo_space()));
    dragStartWorldPos = dragFrame.origin;
    dragStartWorld = selected->get_world_matrix();
    dragStartScale = selected->scale;
    dragStartMouse = vmath::vec2(x, y);
    lastDragMouse = dragStartMouse;
    dragDegrees = 0.0f;
    dragToViewer = view_forward(cam.get_view_matrix()) * -1.0f;
    dragScreenCenter = world_to_screen(cam.get_proj_matrix(), cam.get_view_matrix(), dragFrame.origin,
                                       static_cast<float>(HUD::instance().get_screen_width()),
                                       static_cast<float>(HUD::instance().get_screen_height()));
}

void EditorController::update_gizmo_drag(float mx, float my) {
    SceneNode* selected = model.get_selected();
    const GizmoAxis handle = model.get_active_gizmo();
    if (handle == GizmoAxis::NONE || !selected) return;

    const Camera& cam = model.get_active_camera();
    const vmath::mat4& view = cam.get_view_matrix();
    const vmath::vec2 mouse(mx, my);
    const vmath::vec2 delta = mouse - dragStartMouse;
    const int axis = gizmo_axis_index(handle);

    switch (model.get_gizmo_mode()) {
        case GizmoMode::Translate: {
            if (axis < 0) return;
            const vmath::vec3 dir = dragFrame.axes[axis];
            // distance-based sensitivity, as before
            const float sensitivity = 0.0015f * vmath::length(cam.get_eye() - dragStartWorldPos);
            float amount = vmath::dot(delta, screen_direction(view, dir)) * sensitivity;
            if (ctrlDown) amount = snap_value(amount, TRANSLATE_SNAP);
            selected->position = local_position_for_world(*selected, dragStartWorldPos + dir * amount);
            break;
        }
        case GizmoMode::Rotate: {
            const vmath::vec3 dir = handle == GizmoAxis::VIEW ? dragToViewer : dragFrame.axes[axis < 0 ? 0 : axis];
            dragDegrees += screen_angle_delta(dragScreenCenter, lastDragMouse, mouse);
            lastDragMouse = mouse;
            float degrees = rotate_drag_degrees(dir, dragToViewer, dragDegrees);
            if (ctrlDown) degrees = snap_value(degrees, ROTATE_SNAP_DEGREES);
            selected->rotation = rotation_after_world_turn(*selected, dragStartWorld, dir, degrees);
            break;
        }
        case GizmoMode::Scale: {
            // axis handles follow the axis on screen; the center handle grows right / up
            const float pixels = axis >= 0 ? vmath::dot(delta, screen_direction(view, dragFrame.axes[axis]))
                                           : delta[0] - delta[1];
            selected->scale = scale_after_drag(dragStartScale, axis, scale_drag_factor(pixels), ctrlDown);
            break;
        }
    }
}

void EditorController::handle_scroll(double xOffset, double yOffset) {
    // wheel over a scrollable widget (e.g. a long dropdown popup) scrolls it, not the camera
    if (HUD::instance().scroll(static_cast<float>(xOffset), static_cast<float>(yOffset), shiftDown)) return;
    Camera& cam = model.get_active_camera();
    // Wheel = camera speed while right-mouse flying, and in perspective (which has no zoom);
    // in ortho without the right button it keeps zooming.
    if (rightMouseDown || cam.get_mode() != CameraMode::ORTHO) {
        model.adjust_camera_speed(static_cast<float>(yOffset));
        return;
    }

    float r = cam.get_radius();
    r -= static_cast<float>(yOffset) * 0.4f;   // tune sensitivity
    if (r < 0.5f) r = 0.5f;
    cam.set_radius(r);
    update_ortho_eye();
}

void EditorController::handle_char(unsigned int codepoint) {
    HUD::instance().character(codepoint);
}

void EditorController::handle_resize(int width, int height) {
    glViewport(0, 0, width, height);
    view.resize(width, height);   // outline FBO follows the window size
    HUD::instance().set_screen_size(width, height);
}

void EditorController::select_node(SceneNode* node) {
    model.set_selected(node);
}

void EditorController::clear_selection() {
    model.clear_selection();
}

void EditorController::delete_selected() {
    delete_node(model.get_selected());
}

void EditorController::delete_node(SceneNode* node) {
    if (!node) return;
    model.set_active_gizmo(GizmoAxis::NONE);
    model.remove_node(node);   // frees the whole subtree, clears selection inside it
}

bool EditorController::reparent_node(SceneNode* node, SceneNode* newParent) {
    return model.reparent_node(node, newParent);
}

void EditorController::set_node_enabled(SceneNode* node, bool enabled) {
    model.set_node_enabled(node, enabled);
}

bool EditorController::load_scene(const std::string& path) {
    Scene* scene = model.get_active_scene();
    model.set_active_gizmo(GizmoAxis::NONE);
    if (!scene || !scene->load(path)) return false;
    scene->name = std::filesystem::path(path).stem().string();
    return true;
}

bool EditorController::save_scene(const std::string& fileName) {
    Scene* scene = model.get_active_scene();
    return scene && scene->save(fileName);
}


void EditorController::add_object() {
    Scene* scene = model.get_active_scene();
    if (!scene) return;

    std::string name = "object" + std::to_string(scene->node_count() + 1);
    auto node = std::make_unique<SceneNode>(name);
    node->add_component(std::make_unique<MeshComponent>());
    select_node(model.add_node(std::move(node)));
}

SceneNode* EditorController::add_light(LightKind kind) {
    Scene* scene = model.get_active_scene();
    if (!scene) return nullptr;
    int count = 0;
    scene->for_each([&](SceneNode* n) { if (n && n->get_component<LightComponent>()) ++count; });
    auto node = std::make_unique<SceneNode>("light" + std::to_string(count + 1));
    // spread new lights out a little so several are easy to tell apart
    node->position = vmath::vec3(static_cast<float>((count % 5) * 4 - 8), 5.0f, static_cast<float>((count / 5) * 4 - 8));
    node->rotation = vmath::vec3(-90.0f, 0.0f, 0.0f);   // forward (-Z) points down
    auto light = std::make_unique<LightComponent>();
    light->kind = kind;
    node->add_component(std::move(light));
    SceneNode* added = model.add_node(std::move(node));
    if (added) select_node(added);
    return added;
}

void EditorController::apply_property(const std::function<void(const void*)>& setter, const void* value) {
    if (setter) setter(value);
    // a camera switched to "main" clears the flag on every other camera
    if (Scene* scene = model.get_active_scene()) resolve_main_camera_claims(*scene);
}

void EditorController::set_main_camera(SceneNode* node) {
    Scene* scene = model.get_active_scene();
    if (!scene) return;
    ::set_main_camera(*scene, node ? node->get_component<CameraComponent>() : nullptr);
}

namespace {
    std::string unique_node_name(const Scene& scene, const std::string& base) {
        for (int i = 1;; ++i) {
            const std::string name = base + std::to_string(i);
            if (!scene.find_by_name(name)) return name;
        }
    }
}

SceneNode* EditorController::add_camera() {
    Scene* scene = model.get_active_scene();
    if (!scene) return nullptr;
    auto node = std::make_unique<SceneNode>(unique_node_name(*scene, "camera"));
    node->position = vmath::vec3(0.0f, 2.0f, 12.0f);   // looks down -Z at the origin
    node->add_component(std::make_unique<CameraComponent>());
    SceneNode* added = model.add_node(std::move(node));
    if (added) select_node(added);
    return added;
}

// One click: a thin box whose +Z face is the mirror, a mirror camera on the same node, and an
// unlit Texture material whose only layer is that camera's image (materials/<name>.dfmat).
SceneNode* EditorController::add_mirror() {
    Scene* scene = model.get_active_scene();
    const int cube = find_mesh("cube");
    if (!scene || cube < 0) return nullptr;
    const std::string name = unique_node_name(*scene, "mirror");

    MaterialLibrary& library = MaterialLibrary::instance();
    MaterialAsset data;
    data.name = name;
    data.mode = MaterialMode::Texture;
    data.unlit = true;
    data.layers.push_back(TextureLayer{camera_texture_path(name), LayerBlend::Mix, 1.0f, TextureWrap::Clamp});
    const std::string relPath = std::string("materials/") + name + ".dfmat";
    std::shared_ptr<Material> material = std::filesystem::exists(library.to_full(relPath)) ? library.get(relPath) : nullptr;
    if (!material) material = library.create(relPath, data);
    if (!material) return nullptr;

    auto node = std::make_unique<SceneNode>(name);
    node->position = vmath::vec3(0.0f, 2.0f, -8.0f);
    node->scale = vmath::vec3(10.0f, 6.0f, 0.1f);
    // turn the mirror's face (+Z) toward the editor camera around Y
    const vmath::vec3 eye = model.get_active_camera().get_eye();
    node->rotation = vmath::vec3(0.0f, std::atan2(eye[0] - node->position[0], eye[2] - node->position[2]) * 57.29578f, 0.0f);
    auto mesh = std::make_unique<MeshComponent>();
    mesh->mesh = static_cast<GLuint>(cube);
    mesh->set_material(material);
    node->add_component(std::move(mesh));
    auto camera = std::make_unique<CameraComponent>();
    camera->mirror = true;
    node->add_component(std::move(camera));
    SceneNode* added = model.add_node(std::move(node));
    rescan_assets();
    if (added) select_node(added);
    return added;
}

bool EditorController::save_current_scene() {
    Scene* scene = model.get_active_scene();
    if (!scene) return false;
    const bool ok = scene->filePath.empty() ? scene->save(scene->name + ".df") : scene->save();
    if (ok) rescan_assets();
    return ok;
}

bool EditorController::save_scene_to(const std::string& path) {
    Scene* scene = model.get_active_scene();
    if (!scene || !scene->save(path)) return false;   // save() also makes path the scene's file
    scene->name = std::filesystem::path(path).stem().string();
    scene->mark_changed();   // the scene graph's top row shows the name
    rescan_assets();
    return true;
}

// Node names are how material layers find cameras ("camera:<name>"), so they stay unique
// within the scene and a renamed camera takes its layer references along.
std::string EditorController::rename_node(SceneNode* node, const std::string& newName) {
    Scene* scene = model.get_active_scene();
    if (!node || !scene || !scene->contains(node)) return "Nothing to rename.";
    std::string name = newName;
    while (!name.empty() && name.back() == ' ') name.pop_back();
    while (!name.empty() && name.front() == ' ') name.erase(name.begin());
    if (name.empty()) return "The name can't be empty.";
    if (name == node->name) return {};
    if (SceneNode* other = scene->find_by_name(name); other && other != node)
        return "Another node is already named "" + name + "".";
    const std::string oldName = node->name;
    node->name = name;
    if (node->get_component<CameraComponent>())
        MaterialLibrary::instance().replace_texture_reference(camera_texture_path(oldName), camera_texture_path(name), false);
    scene->mark_changed();
    return {};
}

void EditorController::toggle_camera_mode() {
    model.toggle_camera_mode();
}


void EditorController::handle_camera_keys(int key, int action) {
    if (model.get_active_camera().get_mode() == CameraMode::ORTHO)
        handle_ortho_keys(key, action);
    else
        handle_perspective_keys(key, action);
}

void EditorController::handle_selection_click(double x, double y) {
    HitResult hit = view.pick(model, static_cast<float>(x), HUD::instance().get_screen_height()-static_cast<float>(y));

    if (hit.gizmo != GizmoAxis::NONE && model.get_selected()) {
        begin_gizmo_drag(hit.gizmo, static_cast<float>(x), static_cast<float>(y));
        return;
    }

    select_node(hit.node);
}

void EditorController::update_ortho_eye() {
    Camera& cam = model.get_active_camera();
    if (cam.get_mode() != CameraMode::ORTHO) return;

    float az = cam.get_azimuth();
    float el = cam.get_elevation();
    float r  = cam.get_radius();

    float x = r * sin(vmath::deg2rad(az)) * sin(vmath::deg2rad(el));
    float y = r * cos(vmath::deg2rad(el));
    float z = r * cos(vmath::deg2rad(az)) * sin(vmath::deg2rad(el));
    cam.set_eye(vmath::vec3(x, y, z));
}

void EditorController::handle_ortho_keys(int key, int action) {
    if (action != GLFW_PRESS && action != GLFW_REPEAT) return;
    Camera& cam = model.get_active_camera();
    const float step = model.scaled_step(2.0f);

    if (key == GLFW_KEY_W || key == GLFW_KEY_UP)   cam.add_elevation(-step);
    if (key == GLFW_KEY_S || key == GLFW_KEY_DOWN) cam.add_elevation(step);
    if (key == GLFW_KEY_A || key == GLFW_KEY_LEFT) cam.add_azimuth(-step);
    if (key == GLFW_KEY_D || key == GLFW_KEY_RIGHT) cam.add_azimuth(step);

    float el = cam.get_elevation();
    if (el > 179.0f) cam.set_elevation(179.0f);
    if (el < 1.0f)   cam.set_elevation(1.0f);
    update_ortho_eye();
}

void EditorController::handle_perspective_keys(int key, int action) {
    if (action != GLFW_PRESS && action != GLFW_REPEAT) return;
    Camera& cam = model.get_active_camera();
    const float step = model.scaled_step(0.25f);   // movement scales with the camera speed
    const float turn = 2.0f;                       // turning does not

    if (key == GLFW_KEY_LEFT)  cam.add_azimuth(-turn);
    if (key == GLFW_KEY_RIGHT) cam.add_azimuth(turn);
    if (key == GLFW_KEY_UP)    cam.add_elevation(turn);
    if (key == GLFW_KEY_DOWN)  cam.add_elevation(-turn);

    if (key == GLFW_KEY_W) cam.move_forward(step);
    if (key == GLFW_KEY_S) cam.move_forward(-step);
    if (key == GLFW_KEY_A) cam.move_right(step);
    if (key == GLFW_KEY_D) cam.move_right(-step);

    if (key == GLFW_KEY_SPACE)        cam.set_eye(cam.get_eye() + vmath::vec3(0, step, 0));
    if (key == GLFW_KEY_LEFT_CONTROL) cam.set_eye(cam.get_eye() + vmath::vec3(0, -step, 0));
}

// ---------------------------------------------------------------------------
// Assets
// ---------------------------------------------------------------------------

namespace {
    // One row per asset type that the editor can act on. Folders are navigated by the view.
    struct AssetHandler {
        AssetType type;
        std::function<bool(EditorController&, const AssetEntry&)> activate;
        std::function<bool(EditorController&, const AssetEntry&, SceneNode*)> drop_on_node;
        std::function<std::string(EditorController&)> create;   // AssetCreate::New: writes a new file, returns its path
    };

    const std::vector<AssetHandler>& asset_handlers() {
        static const std::vector<AssetHandler> HANDLERS = {
            { AssetType::Scene,
              [](EditorController& c, const AssetEntry& a) { return c.load_scene(a.path); },
              nullptr,
              [](EditorController& c) { return c.create_scene(); } },
            { AssetType::Mesh,
              [](EditorController& c, const AssetEntry& a) { return c.create_mesh_node(a, nullptr) != nullptr; },
              [](EditorController& c, const AssetEntry& a, SceneNode* t) { return c.create_mesh_node(a, t) != nullptr; } },
            { AssetType::Texture,
              nullptr,   // activation assigns to the selection; see activate_asset
              [](EditorController& c, const AssetEntry& a, SceneNode* t) { return c.assign_texture(t, a); } },
            { AssetType::Material,
              nullptr,
              [](EditorController& c, const AssetEntry& a, SceneNode* t) { return c.assign_material(t, a); },
              [](EditorController& c) { return c.create_material(); } },
        };
        return HANDLERS;
    }

    const AssetHandler* find_handler(AssetType type) {
        for (const auto& h : asset_handlers())
            if (h.type == type) return &h;
        return nullptr;
    }
}

bool EditorController::activate_asset(const AssetEntry& asset) {
    const AssetHandler* h = find_handler(asset.type);
    if (!h) return false;
    if (h->activate) return h->activate(*this, asset);
    // types without their own activation apply to the selected node
    return h->drop_on_node && h->drop_on_node(*this, asset, model.get_selected());
}

bool EditorController::drop_asset_on_node(const AssetEntry& asset, SceneNode* target) {
    const AssetHandler* h = find_handler(asset.type);
    return h && h->drop_on_node && h->drop_on_node(*this, asset, target);
}

SceneNode* EditorController::create_mesh_node(const AssetEntry& mesh, SceneNode* parent) {
    if (mesh.type != AssetType::Mesh || !model.get_active_scene()) return nullptr;
    int meshIndex = find_mesh(mesh.name);
    if (meshIndex < 0) meshIndex = load_model(mesh.path.c_str(), mesh.name);   // e.g. a mesh in a subfolder
    if (meshIndex < 0) return nullptr;

    auto node = std::make_unique<SceneNode>(mesh.name);
    auto meshComp = std::make_unique<MeshComponent>();
    meshComp->mesh = static_cast<GLuint>(meshIndex);
    meshComp->set_material(MaterialLibrary::instance().get_default());
    node->add_component(std::move(meshComp));

    SceneNode* added = model.add_node(std::move(node), parent);
    if (added && parent) {
        // sit at the parent's origin, but with unit world scale and no inherited rotation
        added->set_world_matrix(vmath::translate(parent->get_world_position()));
    }
    if (added) select_node(added);
    return added;
}

// Dropping a texture never edits a shared material behind the user's back: the node gets the
// material named after the texture (materials/<texture>.dfmat), created on first use as a lit
// Texture material whose base layer is that texture.
bool EditorController::assign_texture(SceneNode* node, const AssetEntry& texture) {
    if (!node || texture.type != AssetType::Texture) return false;
    auto* meshComp = node->get_component<MeshComponent>();
    if (!meshComp) return false;

    MaterialLibrary& library = MaterialLibrary::instance();
    const std::string stem = std::filesystem::path(texture.name).stem().string();
    const std::string relPath = std::string("materials/") + stem + ".dfmat";
    std::shared_ptr<Material> material;
    if (std::filesystem::exists(library.to_full(relPath))) material = library.get(relPath);
    if (!material) {
        MaterialAsset data;
        data.name = stem;
        data.mode = MaterialMode::Texture;
        data.layers.push_back(TextureLayer{library.to_relative(texture.path), LayerBlend::Mix, 1.0f, TextureWrap::Repeat});
        material = library.create(relPath, data);
        rescan_assets();
    }
    if (!material) return false;
    meshComp->set_material(material);
    return true;
}

bool EditorController::assign_material(SceneNode* node, const AssetEntry& material) {
    if (!node || material.type != AssetType::Material) return false;
    auto* meshComp = node->get_component<MeshComponent>();
    if (!meshComp) return false;
    std::shared_ptr<Material> shared = MaterialLibrary::instance().get(material.path);
    if (!shared) return false;
    meshComp->set_material(shared);
    return true;
}

bool EditorController::drop_asset_at_screen(const AssetEntry& asset, float x, float y) {
    // meshes dropped in the viewport become new top-level nodes; textures/materials go to the picked object
    if (asset.type == AssetType::Mesh || asset.type == AssetType::Scene)
        return drop_asset_on_node(asset, nullptr);
    const HitResult hit = view.pick(model, x, HUD::instance().get_screen_height() - y);
    if (!hit.node) return false;
    if (!drop_asset_on_node(asset, hit.node)) return false;
    select_node(hit.node);
    return true;
}

std::shared_ptr<Material> EditorController::get_material(const std::string& path) {
    return MaterialLibrary::instance().get(path);
}

// Every committed edit applies live (all users share the instance) and is saved straight to
// the .dfmat, so there is no separate Save step.
bool EditorController::edit_material(Material& material, const std::function<void(MaterialAsset&)>& change) {
    change(material.data);
    material.mark_changed();
    return MaterialLibrary::instance().save(material);
}

std::string EditorController::create_scene() {
    Scene* scene = model.get_active_scene();
    if (!scene) return {};
    const std::string path = model.get_assets().unique_path("scenes", "untitled", ".df");
    model.set_active_gizmo(GizmoAxis::NONE);
    scene->clear();
    scene->name = std::filesystem::path(path).stem().string();
    if (!scene->save(path)) return {};
    rescan_assets();
    return path;
}

std::string EditorController::create_material() {
    const std::string path = model.get_assets().unique_path("materials", "material", ".dfmat");
    std::filesystem::create_directories(std::filesystem::path(path).parent_path());
    MaterialAsset data;   // full v2 file: every field written, Phong by default
    data.name = std::filesystem::path(path).stem().string();
    MaterialLibrary& library = MaterialLibrary::instance();
    if (!library.create(library.to_relative(path), data)) return {};
    rescan_assets();
    return path;
}

void EditorController::rescan_assets() {
    model.get_assets().scan();
    view.forget_textures();
}

bool EditorController::can_create_asset(AssetType type) const {
    const AssetHandler* h = find_handler(type);
    return h && h->create;
}

std::string EditorController::create_asset(AssetType type) {
    const AssetHandler* h = find_handler(type);
    return h && h->create ? h->create(*this) : std::string();
}

namespace {
    std::string full_asset_path(const AssetDatabase& db, const std::string& rel) {
        return (std::filesystem::path(db.get_root()) / rel).string();
    }
    bool same_file(const std::string& a, const std::string& b) {
        std::error_code ec;
        return !a.empty() && !b.empty() &&
               std::filesystem::weakly_canonical(a, ec) == std::filesystem::weakly_canonical(b, ec);
    }
}

int EditorController::count_nodes_using(const std::string& relativePath) {
    Scene* scene = model.get_active_scene();
    if (!scene) return 0;
    const AssetType type = asset_type_for_extension(std::filesystem::path(relativePath).extension().string());
    const std::string stem = std::filesystem::path(relativePath).stem().string();
    const int meshIndex = type == AssetType::Mesh ? find_mesh(stem) : -1;
    int users = 0;
    scene->for_each([&](SceneNode* n) {
        auto* mesh = n->get_component<MeshComponent>();
        if (!mesh) return;
        if (type == AssetType::Material && mesh->material && mesh->material->relativePath == relativePath) ++users;
        if (type == AssetType::Mesh && meshIndex >= 0 && mesh->mesh == static_cast<GLuint>(meshIndex)) ++users;
    });
    return users;
}

std::string EditorController::describe_asset_usage(const std::string& relativePath) {
    const AssetEntry* e = model.get_assets().find(relativePath);
    if (!e) return {};
    const int users = count_nodes_using(relativePath);
    const std::string nodes = std::to_string(users) + (users == 1 ? " node" : " nodes");
    switch (e->type) {
        case AssetType::Material:
            return users ? "Used by " + nodes + "; they will use default.dfmat." : "Not used in the open scene.";
        case AssetType::Mesh:
            return users ? "Used by " + nodes + " in the open scene." : "Not used in the open scene.";
        case AssetType::Scene: {
            Scene* scene = model.get_active_scene();
            return scene && same_file(scene->filePath, e->path) ? "This is the open scene. It stays open, unsaved." : "";
        }
        case AssetType::Texture: {
            int materials = 0;
            for (const auto& m : MaterialLibrary::instance().cached_materials()) {
                bool uses = m->data.normalMap == relativePath;
                for (const TextureLayer& l : m->data.layers) uses = uses || l.texture == relativePath;
                materials += uses ? 1 : 0;
            }
            return materials ? "Used by " + std::to_string(materials) + " loaded material(s); they will draw it blank." : "";
        }
        default:
            return {};
    }
}

// Rename: the file moves, loaded data follows (assetops does files and the material cache):
//   scene: the open scene's path and name; mesh/texture: the loaded name used by pickers and
//   scene files; textures are re-resolved by the renderer.
AssetOpResult EditorController::rename_asset(const std::string& relativePath, const std::string& newName) {
    AssetDatabase& db = model.get_assets();
    const std::string oldFull = full_asset_path(db, relativePath);
    const std::string oldStem = std::filesystem::path(relativePath).stem().string();
    AssetOpResult r = ::rename_asset(db, relativePath, newName);
    if (!r.ok || r.newRelativePath == relativePath) return r;
    const std::string newFull = full_asset_path(db, r.newRelativePath);
    switch (r.type) {
        case AssetType::Scene:
            if (Scene* scene = model.get_active_scene(); scene && same_file(scene->filePath, oldFull)) {
                scene->filePath = newFull;
                scene->name = newName;
                scene->mark_changed();
            }
            break;
        case AssetType::Mesh:
            if (const int i = find_mesh(oldStem); i >= 0) meshNames[static_cast<size_t>(i)] = newName;
            break;
        case AssetType::Texture:
            if (const int i = find_texture(oldStem); i >= 0) textureNames[static_cast<size_t>(i)] = newName;
            break;
        default:
            break;
    }
    view.forget_textures();
    return r;
}

// Delete, with sensible handling of assets in use:
//   material: nodes using it switch to default.dfmat (default.dfmat itself is protected)
//   mesh:     refused while nodes in the open scene use it (they would lose their geometry)
//   scene:    if it is the open scene, the scene stays open without a file (Save asks for a name)
//   texture:  materials keep the path and draw it blank, so restoring the file brings it back
AssetOpResult EditorController::delete_asset(const std::string& relativePath) {
    AssetDatabase& db = model.get_assets();
    const AssetEntry* e = db.find(relativePath);
    if (e && e->type == AssetType::Mesh) {
        if (const int users = count_nodes_using(relativePath)) {
            AssetOpResult refused;
            refused.oldRelativePath = relativePath;
            refused.type = AssetType::Mesh;
            refused.error = "The mesh is used by " + std::to_string(users) + " node(s). Delete or change them first.";
            return refused;
        }
    }
    const std::string full = e ? e->path : std::string();
    const std::shared_ptr<Material> deletedMaterial =
        e && e->type == AssetType::Material && MaterialLibrary::instance().is_cached(relativePath)
            ? MaterialLibrary::instance().get(relativePath) : nullptr;
    AssetOpResult r = ::delete_asset(db, relativePath);
    if (!r.ok) return r;
    Scene* scene = model.get_active_scene();
    if (r.type == AssetType::Material && scene && deletedMaterial) {
        scene->for_each([&](SceneNode* n) {
            auto* mesh = n->get_component<MeshComponent>();
            if (mesh && mesh->material == deletedMaterial) mesh->set_material(MaterialLibrary::instance().get_default());
        });
        deletedMaterial->relativePath.clear();   // nothing may save it back
    }
    if (r.type == AssetType::Scene && scene && same_file(scene->filePath, full)) scene->filePath.clear();
    view.forget_textures();
    return r;
}
