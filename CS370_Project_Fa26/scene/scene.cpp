//
// Created by ethan on 11/19/2026.

#include "scene.h"
#include "../nodes/scenenode.h"
#include "../content/assetpaths.h"
#include <fstream>
#include <sstream>
#include <filesystem>
#include <algorithm>
#include <cstdio>


namespace fs = std::filesystem;

namespace {
    constexpr const char* SCENE_HEADER = "DESERTFOX_SCENE";
    constexpr int SCENE_VERSION = 3;

    std::string trim(const std::string& s) {
        const size_t a = s.find_first_not_of(" \t\r\n");
        const size_t b = s.find_last_not_of(" \t\r\n");
        if (a == std::string::npos) return {};
        return s.substr(a, b - a + 1);
    }
}

Scene::Scene() = default;

Scene::~Scene() {
    clear();
}

void Scene::clear() {
    selected = nullptr;
    roots.clear();   // unique_ptrs destroy every subtree
    ++revision;
}

SceneNode* Scene::add_root(std::unique_ptr<SceneNode> node) {
    return add_node(std::move(node), nullptr);
}

SceneNode* Scene::add_node(std::unique_ptr<SceneNode> node, SceneNode* parent) {
    if (!node) return nullptr;
    SceneNode* raw = nullptr;
    if (parent) {
        raw = parent->add_child(std::move(node));
    } else {
        node->parent = nullptr;
        raw = node.get();
        roots.push_back(std::move(node));
    }
    ++revision;
    return raw;
}

std::unique_ptr<SceneNode> Scene::detach(SceneNode* node) {
    if (!node) return nullptr;
    std::unique_ptr<SceneNode> owned;
    if (node->parent) {
        owned = node->parent->detach_child(node);
    } else {
        const auto it = std::find_if(roots.begin(), roots.end(),
            [node](const std::unique_ptr<SceneNode>& r) { return r.get() == node; });
        if (it != roots.end()) {
            owned = std::move(*it);
            roots.erase(it);
        }
    }
    if (owned) ++revision;
    return owned;
}

void Scene::remove_node(SceneNode* node) {
    if (!node || !contains(node)) return;
    if (selected && (selected == node || node->is_ancestor_of(selected)))
        selected = nullptr;
    std::unique_ptr<SceneNode> doomed = detach(node);
    // doomed (and its subtree) is destroyed here
}

bool Scene::can_reparent(const SceneNode* node, const SceneNode* newParent) const {
    if (!node) return false;
    if (newParent == node) return false;
    if (newParent && node->is_ancestor_of(newParent)) return false;   // would create a cycle
    if (node->parent == newParent) return false;                      // nothing to do
    return true;
}

bool Scene::reparent(SceneNode* node, SceneNode* newParent, bool keepWorldTransform) {
    if (!can_reparent(node, newParent) || !contains(node)) return false;
    if (newParent && !contains(newParent)) return false;

    const vmath::mat4 world = node->get_world_matrix();
    std::unique_ptr<SceneNode> owned = detach(node);
    if (!owned) return false;

    SceneNode* raw = add_node(std::move(owned), newParent);
    if (raw && keepWorldTransform)
        raw->set_world_matrix(world);
    return raw != nullptr;
}

bool Scene::contains(const SceneNode* node) const {
    if (!node) return false;
    const SceneNode* top = node;
    while (top->parent) top = top->parent;
    return std::any_of(roots.begin(), roots.end(),
        [top](const std::unique_ptr<SceneNode>& r) { return r.get() == top; });
}

void Scene::for_each(const std::function<void(SceneNode*)>& fn) const {
    for (const auto& root : roots)
        walk(root.get(), fn, false);
}

void Scene::for_each_enabled(const std::function<void(SceneNode*)>& fn) const {
    for (const auto& root : roots)
        walk(root.get(), fn, true);
}

SceneNode* Scene::find_by_name(const std::string& name) const {
    SceneNode* found = nullptr;
    for_each([&](SceneNode* n) {
        if (!found && n && n->name == name)
            found = n;
    });
    return found;
}

size_t Scene::node_count() const {
    size_t count = 0;
    for_each([&](SceneNode*) { ++count; });
    return count;
}

bool Scene::save(const std::string& filename) {
    const std::string path = filename.empty() ? filePath : filename;
    if (path.empty()) {
        fprintf(stderr, "Scene::save - no path\n");
        return false;
    }

    fs::path fullPath = path;
    if (!fullPath.has_parent_path())
        fullPath = fs::path(SCENES_DIR) / fullPath;
    if (fullPath.extension() != ".df")
        fullPath += ".df";
    if (fullPath.has_parent_path() && !fs::exists(fullPath.parent_path()))
        fs::create_directories(fullPath.parent_path());

    std::ofstream out(fullPath);
    if (!out) {
        fprintf(stderr, "Failed to open %s\n", fullPath.string().c_str());
        return false;
    }

    write_to(out);
    filePath = fullPath.string();
    printf("Saved scene to %s\n", filePath.c_str());
    return true;
}

bool Scene::load(const std::string& path) {
    std::ifstream in(path);
    if (!in) {
        fprintf(stderr, "Failed to open %s\n", path.c_str());
        return false;
    }
    if (!read_from(in)) {
        fprintf(stderr, "Not a Desert Fox scene: %s\n", path.c_str());
        return false;
    }
    filePath = path;
    printf("Loaded scene from %s\n", path.c_str());
    return true;
}

bool Scene::write_to(std::ostream& out) const {
    out << SCENE_HEADER << " " << SCENE_VERSION << "\n";
    for (const auto& root : roots)
        write_node(out, root.get(), 0);
    return static_cast<bool>(out);
}

bool Scene::read_from(std::istream& in) {
    std::string line;
    if (!std::getline(in, line)) return false;
    if (trim(line).rfind(SCENE_HEADER, 0) != 0) return false;

    clear();
    while (std::getline(in, line)) {
        if (trim(line) == "NODE") {
            if (auto n = read_node(in))
                add_root(std::move(n));
        }
    }
    ++revision;
    return true;
}

void Scene::walk(SceneNode* node, const std::function<void(SceneNode*)>& fn, bool enabledOnly) {
    if (!node) return;
    if (enabledOnly && !node->enabled) return;   // a disabled node hides its whole subtree
    fn(node);
    for (const auto& child : node->children)
        walk(child.get(), fn, enabledOnly);
}

// Format (v3): nested blocks, children written inside their parent before END.
//   NODE
//     name ...  / position / rotation / scale / enabled
//     COMPONENT <Type> ... END_COMPONENT
//     NODE ... END      (children, indented for readability)
//   END
void Scene::write_node(std::ostream& out, const SceneNode* node, int depth) {
    if (!node) return;
    const std::string indent(static_cast<size_t>(depth) * 2, ' ');
    std::ostringstream body;
    node->write(body);

    out << indent << "NODE\n";
    std::istringstream lines(body.str());
    std::string line;
    while (std::getline(lines, line))
        out << indent << "  " << line << "\n";
    for (const auto& c : node->children)
        write_node(out, c.get(), depth + 1);
    out << indent << "END\n";
}

// Called after the opening NODE line has been consumed; consumes through the matching END.
std::unique_ptr<SceneNode> Scene::read_node(std::istream& in) {
    std::string line;
    std::vector<std::pair<std::string, std::string>> nodeFields;
    std::vector<std::pair<std::string, std::vector<std::pair<std::string, std::string>>>> componentBlocks;
    std::vector<std::unique_ptr<SceneNode>> children;

    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty()) continue;
        if (line == "END") break;

        if (line == "NODE") {
            if (auto child = read_node(in))
                children.push_back(std::move(child));
            continue;
        }

        std::istringstream iss(line);
        std::string key;
        iss >> key;

        if (key == "COMPONENT") {
            std::string type;
            std::getline(iss, type);
            type = trim(type);

            std::vector<std::pair<std::string, std::string>> compFields;
            while (std::getline(in, line)) {
                line = trim(line);
                if (line == "END_COMPONENT") break;
                if (line.empty()) continue;

                std::istringstream ciss(line);
                std::string ckey;
                ciss >> ckey;
                compFields.emplace_back(ckey, line);
            }
            componentBlocks.emplace_back(type, std::move(compFields));
        }
        else if (key != "children") {   // v2 files wrote a child count; nesting makes it redundant
            nodeFields.emplace_back(key, line);
        }
    }

    auto node = std::make_unique<SceneNode>();
    node->load_from_parsed(nodeFields, componentBlocks);   // calls on_loaded once
    for (auto& child : children)
        node->add_child(std::move(child));
    return node;
}
