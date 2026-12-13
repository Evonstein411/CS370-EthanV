#ifndef CS370_FA26_SCENENODE_H
#define CS370_FA26_SCENENODE_H

#include <string>
#include <vector>
#include <memory>
#include <iosfwd>   // forward declare streams
#include "component.h"
#include "../common/vmath.h"
#include "editor/editorexposed.h"

// A node in the scene graph. A node owns its children; parent is a non-owning back pointer.
// Top-level nodes have parent == nullptr and are owned by Scene::roots.
struct SceneNode : EditorExposed {
    std::string name;
    vmath::vec3 position{0.0f, 0.0f, 0.0f};   // local, relative to parent
    vmath::vec3 rotation{0.0f, 0.0f, 0.0f};   // local XYZ Euler, degrees
    vmath::vec3 scale{1.0f, 1.0f, 1.0f};      // local

    bool enabled = true;                      // false hides this node and its whole subtree
    SceneNode* parent = nullptr;
    std::vector<std::unique_ptr<SceneNode>> children;
    std::vector<std::unique_ptr<Component>> components;

    explicit SceneNode(std::string name = "");
    virtual ~SceneNode();

    SceneNode(const SceneNode&) = delete;
    SceneNode& operator=(const SceneNode&) = delete;

    // Transforms
    vmath::mat4 get_local_matrix() const;
    vmath::mat4 get_world_matrix() const;           // parent world * local
    vmath::vec3 get_world_position() const;
    void set_world_matrix(const vmath::mat4& world); // rewrites local TRS so the world matrix matches

    // Hierarchy
    SceneNode* add_child(std::unique_ptr<SceneNode> child, int index = -1);
    std::unique_ptr<SceneNode> detach_child(SceneNode* child);
    bool is_ancestor_of(const SceneNode* node) const;   // true if node is somewhere below this one
    int child_index(const SceneNode* child) const;
    int get_depth() const;

    // Enabled state
    bool is_enabled_in_hierarchy() const;   // this node and every ancestor are enabled

    virtual const char* get_type_name() const { return "SceneNode"; }
    virtual void on_select() {}
    virtual void update(float dt) {}

    void add_component(std::unique_ptr<Component> c);
    void remove_component(Component* c);

    template<typename T>
        T* get_component() {
        for (auto& c : components) {
            if (auto* typed = dynamic_cast<T*>(c.get()))
                return typed;
        }
        return nullptr;
    }

    template<typename T>
        const T* get_component() const {
        for (const auto& c : components) {
            if (const auto* typed = dynamic_cast<const T*>(c.get()))
                return typed;
        }
        return nullptr;
    }

    template<typename T>
        std::vector<T*> get_components() {
        std::vector<T*> result;
        for (auto& c : components) {
            if (auto* typed = dynamic_cast<T*>(c.get()))
                result.push_back(typed);
        }
        return result;
    }

    void load_from_parsed(
        const std::vector<std::pair<std::string, std::string>>& nodeFields,
        const std::vector<std::pair<std::string, std::vector<std::pair<std::string,
        std::string>>>>& componentBlocks);

    virtual void write(std::ostream& out) const;
    virtual bool read_field(const std::string& key, std::istream& iss);
    virtual void on_loaded();
    void collect_properties(std::vector<Property>& out) override;

};

#endif // CS370_FA26_SCENENODE_H
