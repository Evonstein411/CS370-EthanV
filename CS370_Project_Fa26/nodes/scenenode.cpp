#include "scenenode.h"

#include <iostream>
#include <sstream>
#include <algorithm>

#include "lightcomponent.h"
#include "cameracomponent.h"
#include "meshcomponent.h"
#include "transformmath.h"


static std::unique_ptr<Component> create_component(const std::string& type) {
    if (type == "Mesh")  return std::make_unique<MeshComponent>();
    if (type == "Light") return std::make_unique<LightComponent>();
    if (type == "Camera") return std::make_unique<CameraComponent>();
    // add new types here
    return nullptr;
}

void SceneNode::load_from_parsed(
    const std::vector<std::pair<std::string, std::string>>& nodeFields,
    const std::vector<std::pair<std::string, std::vector<std::pair<std::string, std::string>>>>& componentBlocks)
{
    // 1. Create and fill components
    for (const auto& [type, fields] : componentBlocks) {
        auto c = create_component(type);
        if (!c) {
            fprintf(stderr, "Unknown component type '%s'\n", type.c_str());
            continue;
        }
        for (const auto& [key, value] : fields) {
            std::istringstream iss(value);
            std::string dummy;
            iss >> dummy;
            c->read_field(key, iss);
        }
        add_component(std::move(c));
    }

    // 2. Node fields
    for (const auto& [key, value] : nodeFields) {
        std::istringstream iss(value);
        std::string dummy;
        iss >> dummy;
        read_field(key, iss);
    }

    // 3. Finalize
    on_loaded();
}


SceneNode::SceneNode(std::string name)
    : name(std::move(name)) {}

// children are owned by unique_ptr and destroyed with this node
SceneNode::~SceneNode() = default;

void SceneNode::add_component(std::unique_ptr<Component> c) {
    if (c)
        components.push_back(std::move(c));
}

void SceneNode::remove_component(Component* c) {
    if (!c) return;
    for (auto it = components.begin(); it != components.end(); ++it) {
        if (it->get() == c) {
            components.erase(it);
            return;
        }
    }
}


vmath::mat4 SceneNode::get_local_matrix() const {
    const vmath::mat4 T  = translate(position);
    const vmath::mat4 Rx = vmath::rotate(rotation[0], vmath::vec3(1.0f, 0.0f, 0.0f));
    const vmath::mat4 Ry = vmath::rotate(rotation[1], vmath::vec3(0.0f, 1.0f, 0.0f));
    const vmath::mat4 Rz = vmath::rotate(rotation[2], vmath::vec3(0.0f, 0.0f, 1.0f));
    const vmath::mat4 S  = vmath::scale(scale);
    return T * Rx * Ry * Rz * S;
}

vmath::mat4 SceneNode::get_world_matrix() const {
    const vmath::mat4 local = get_local_matrix();
    if (parent)
        return parent->get_world_matrix() * local;
    return local;
}

vmath::vec3 SceneNode::get_world_position() const {
    const vmath::vec4 col = get_world_matrix()[3];
    return {col[0], col[1], col[2]};
}

void SceneNode::set_world_matrix(const vmath::mat4& world) {
    vmath::mat4 local = world;
    if (parent) {
        const vmath::mat4 parentInverse = parent->get_world_matrix().inverse();
        local = parentInverse * world;
    }
    decompose_trs(local, position, rotation, scale);
}

SceneNode* SceneNode::add_child(std::unique_ptr<SceneNode> child, int index) {
    if (!child || child.get() == this || child->is_ancestor_of(this)) return nullptr;
    SceneNode* raw = child.get();
    raw->parent = this;
    if (index < 0 || index > static_cast<int>(children.size()))
        children.push_back(std::move(child));
    else
        children.insert(children.begin() + index, std::move(child));
    return raw;
}

std::unique_ptr<SceneNode> SceneNode::detach_child(SceneNode* child) {
    for (auto it = children.begin(); it != children.end(); ++it) {
        if (it->get() == child) {
            std::unique_ptr<SceneNode> owned = std::move(*it);
            children.erase(it);
            owned->parent = nullptr;
            return owned;
        }
    }
    return nullptr;
}

bool SceneNode::is_ancestor_of(const SceneNode* node) const {
    for (const SceneNode* p = node ? node->parent : nullptr; p; p = p->parent)
        if (p == this) return true;
    return false;
}

int SceneNode::child_index(const SceneNode* child) const {
    for (size_t i = 0; i < children.size(); ++i)
        if (children[i].get() == child) return static_cast<int>(i);
    return -1;
}

int SceneNode::get_depth() const {
    int depth = 0;
    for (const SceneNode* p = parent; p; p = p->parent) ++depth;
    return depth;
}

bool SceneNode::is_enabled_in_hierarchy() const {
    for (const SceneNode* n = this; n; n = n->parent)
        if (!n->enabled) return false;
    return true;
}

void SceneNode::write(std::ostream& out) const {
    out << "name " << name << "\n";
    out << "position " << position[0] << " " << position[1] << " " << position[2] << "\n";
    out << "rotation " << rotation[0] << " " << rotation[1] << " " << rotation[2] << "\n";
    out << "scale "    << scale[0]    << " " << scale[1]    << " " << scale[2]    << "\n";
    out << "enabled "  << (enabled ? 1 : 0) << "\n";

    for (const auto& c : components) {
        if (!c) continue;
        out << "COMPONENT " << c->get_type_name() << "\n";
        c->write(out);
        out << "END_COMPONENT\n";
    }
}

bool SceneNode::read_field(const std::string& key, std::istream& iss) {
    if (key == "name") {
        std::string value;
        std::getline(iss >> std::ws, value);
        while (!value.empty() && (value.back() == '\r' || value.back() == ' ' || value.back() == '\t'))
            value.pop_back();
        name = value;
        return true;
    }
    if (key == "position") { iss >> position[0] >> position[1] >> position[2]; return true; }
    if (key == "rotation") { iss >> rotation[0] >> rotation[1] >> rotation[2]; return true; }
    if (key == "scale")    { iss >> scale[0] >> scale[1] >> scale[2]; return true; }
    if (key == "enabled")  { int e; iss >> e; enabled = e != 0; return true; }

    // Forward to components until one claims the field
    for (auto& c : components) {
        if (c && c->read_field(key, iss))
            return true;
    }

    return false;
}

void SceneNode::on_loaded() {
    for (auto& c : components) {
        if (c)
            c->on_loaded();
    }
}

void SceneNode::collect_properties(std::vector<Property>& out){
    out.push_back({
        "Name", PropertyType::String,
        [this](void* p) { *static_cast<std::string*>(p) = name; },
        [this](const void* p) { const_cast<SceneNode*>(this)->name = *static_cast<const std::string*>(p); }
    });
    out.push_back({
        "Enabled", PropertyType::Bool,
        [this](void* p) { *static_cast<bool*>(p) = enabled; },
        [this](const void* p) { enabled = *static_cast<const bool*>(p); }
    });
    out.push_back({
        "Position", PropertyType::Vec3,
        [this](void* p) { *static_cast<vmath::vec3*>(p) = position; },
        [this](const void* p) { const_cast<SceneNode*>(this)->position = *static_cast<const vmath::vec3*>(p); }
    });
    out.push_back({
        "Rotation", PropertyType::Vec3,
        [this](void* p) { *static_cast<vmath::vec3*>(p) = rotation; },
        [this](const void* p) { const_cast<SceneNode*>(this)->rotation = *static_cast<const vmath::vec3*>(p); }
    });
    out.push_back({
        "Scale", PropertyType::Vec3,
        [this](void* p) { *static_cast<vmath::vec3*>(p) = scale; },
        [this](const void* p) { const_cast<SceneNode*>(this)->scale = *static_cast<const vmath::vec3*>(p); }
    });

    for (const auto& c : components)
        if (c) c->collect_properties(out);
}