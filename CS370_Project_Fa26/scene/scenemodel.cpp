//
// Created by ethan on 11/18/2026.
//
#include "scenemodel.h"
#include <algorithm>
#include "content/materiallibrary.h"
#include "nodes/lightcomponent.h"
#include "rendering/geometry.h"
#include "../nodes/scenenode.h"
#include "nodes/meshcomponent.h"

SceneModel::SceneModel() {
    // optional: set distinct starting positions if you want
    float az = orthoCamera.get_azimuth();
    float el = orthoCamera.get_elevation();
    float r  = orthoCamera.get_radius();

    float x = r * sin(vmath::deg2rad(az)) * sin(vmath::deg2rad(el));
    float y = r * cos(vmath::deg2rad(el));
    float z = r * cos(vmath::deg2rad(az)) * sin(vmath::deg2rad(el));
    orthoCamera.set_eye({x, y, z});
    orthoCamera.set_center({0, 0, 0});


    perspectiveCamera.set_eye({0.0f, 2.0f, 10.0f});
    perspectiveCamera.set_azimuth(0.0f);
    perspectiveCamera.set_elevation(0.0f);

    assets.scan();
}

SceneModel::~SceneModel() {
    for (Scene* s : scenes)
        delete s;
    scenes.clear();
    activeScene = nullptr;
}

Scene* SceneModel::create_scene(const std::string& name) {
    auto* scene = new Scene();
    scene->name = name;
    scenes.push_back(scene);
    if (!activeScene)
        activeScene = scene;
    return scene;
}

void SceneModel::set_active(Scene* scene) {
    if (!scene) return;
    if (std::find(scenes.begin(), scenes.end(), scene) == scenes.end())
        return;
    activeScene = scene;
}

void SceneModel::close_scene(Scene* scene) {
    if (!scene) return;
    auto it = std::find(scenes.begin(), scenes.end(), scene);
    if (it == scenes.end()) return;

    scenes.erase(it);
    if (activeScene == scene)
        activeScene = scenes.empty() ? nullptr : scenes.back();
    delete scene;
}


std::vector<SceneNode*> add_default_lights(Scene& scene) {
    // white point light (was whitePointLight in rendering/lights.h)
    auto point = std::make_unique<SceneNode>("point light");
    point->position = vmath::vec3(3.0f, 1.0f, 3.0f);
    auto pointLight = std::make_unique<LightComponent>();
    pointLight->kind = LightKind::Point;
    point->add_component(std::move(pointLight));

    // dim directional fill (was fillLight): forward (-Z) rotated to (-0.3, -1, -0.4)
    auto fill = std::make_unique<SceneNode>("fill light");
    fill->position = vmath::vec3(0.0f, 10.0f, 0.0f);
    fill->rotation = vmath::vec3(DEFAULT_FILL_ROTATION_X, DEFAULT_FILL_ROTATION_Y, 0.0f);
    auto fillLight = std::make_unique<LightComponent>();
    fillLight->kind = LightKind::Directional;
    fillLight->intensity = 0.25f;
    fillLight->ambient = 0.15f;
    fillLight->specular = 0.4f;
    fill->add_component(std::move(fillLight));

    return { scene.add_root(std::move(point)), scene.add_root(std::move(fill)) };
}

void SceneModel::create_default_scene() {
    create_scene("Desert");
    Scene* scene = activeScene;
    if (!scene) return;

    const int cubeID = find_mesh("cube");
    const int sphereID = find_mesh("sphere");
    if (cubeID < 0 || sphereID < 0) {
        fprintf(stderr, "Required meshes missing from %s\n", MESHES_DIR);
        return;
    }

    MaterialLibrary& library = MaterialLibrary::instance();
    const std::shared_ptr<Material> defaultMat = library.get_default();
    std::shared_ptr<Material> floorMat = library.get("materials/floor.dfmat");
    if (!floorMat) floorMat = defaultMat;

    auto add_mesh = [&](const std::string& name, GLuint mesh,
                        const vmath::vec3& pos, const vmath::vec3& scale, const vmath::vec3& rot,
                        const std::shared_ptr<Material>& mat, SceneNode* parent) {
        auto node = std::make_unique<SceneNode>();
        node->name = name;
        node->position = pos;
        node->scale = scale;
        node->rotation = rot;

        auto meshComp = std::make_unique<MeshComponent>();
        meshComp->mesh = mesh;
        meshComp->set_material(mat);
        node->add_component(std::move(meshComp));
        return scene->add_node(std::move(node), parent);
    };

    // empty grouping node: the room's floor and walls move together
    SceneNode* room = scene->add_root(std::make_unique<SceneNode>("room"));

    add_mesh("sphere", sphereID, {0,0,0}, {2,2,2}, {0,0,0}, defaultMat, nullptr);

    // the two lights the editor always had, now ordinary scene nodes
    for (SceneNode* n : add_default_lights(*scene)) (void)n;
    add_mesh("floor",  cubeID,   {0,-3,0}, {50,2,50}, {0,0,0}, floorMat, room);
    add_mesh("wall1",  cubeID,   {25,3,0}, {1,10,50}, {0,0,0}, defaultMat, room);
    add_mesh("wall2",  cubeID,   {-25,3,0}, {1,10,50}, {0,0,0}, defaultMat, room);
    add_mesh("wall3",  cubeID,   {0,3,25}, {50,10,1}, {0,0,0}, defaultMat, room);
    add_mesh("wall4",  cubeID,   {0,3,-25}, {50,10,1}, {0,0,0}, defaultMat, room);
}

void SceneModel::clear() {
    if (activeScene)
        activeScene->clear();
}

Scene* SceneModel::get_active_scene() {
    return activeScene;
}


SceneNode* SceneModel::get_selected() const {
    return activeScene ? activeScene->selected: nullptr;
}

void SceneModel::set_selected(SceneNode* node) {
    if (activeScene)
        activeScene->selected = node;
}

void SceneModel::clear_selection() {
    set_selected(nullptr);
}

void SceneModel::remove_selected() {
    remove_node(get_selected());
}

void SceneModel::remove_node(SceneNode* node) {
    if (!node) return;
    if (Scene* scene = get_active_scene())
        scene->remove_node(node);   // also clears the selection if it was inside the subtree
}

bool SceneModel::reparent_node(SceneNode* node, SceneNode* newParent) {
    Scene* scene = get_active_scene();
    return scene && scene->reparent(node, newParent, true);
}

void SceneModel::set_node_enabled(SceneNode* node, bool enabled) {
    Scene* scene = get_active_scene();
    if (!node || !scene || !scene->contains(node) || node->enabled == enabled) return;
    node->enabled = enabled;
    scene->mark_changed();
}

SceneNode* SceneModel::add_node(std::unique_ptr<SceneNode> node, SceneNode* parent) {
    Scene* scene = get_active_scene();
    return scene ? scene->add_node(std::move(node), parent) : nullptr;
}



Camera& SceneModel::get_active_camera() {
    return *activeCamera;
}

const Camera& SceneModel::get_active_camera() const {
    return *activeCamera;
}

Camera& SceneModel::get_ortho_camera() {
    return orthoCamera;
}

Camera& SceneModel::get_perspective_camera() {
    return perspectiveCamera;
}

void SceneModel::set_active_camera(CameraMode mode) {
    activeCamera = (mode == CameraMode::PERSPECTIVE) ? &perspectiveCamera : &orthoCamera;
}

CameraMode SceneModel::get_active_camera_mode() const {
    return activeCamera->get_mode();
}

void SceneModel::toggle_camera_mode() {
    activeCamera = (activeCamera == &orthoCamera) ? &perspectiveCamera : &orthoCamera;
}
