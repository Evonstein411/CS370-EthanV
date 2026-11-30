#ifndef CS370_FA26_SCENENODE_H
#define CS370_FA26_SCENENODE_H

#include <string>
#include <vector>
#include <memory>
#include <iosfwd>   // forward declare streams
#include "component.h"
#include "../common/vmath.h"
#include "editor/editorexposed.h"

struct SceneNode : EditorExposed {
    std::string name;
    vmath::vec3 position{0.0f, 0.0f, 0.0f};
    vmath::vec3 rotation{0.0f, 0.0f, 0.0f};
    vmath::vec3 scale{1.0f, 1.0f, 1.0f};

    bool enabled = true;
    SceneNode* parent = nullptr;
    std::vector<SceneNode*> children;
    std::vector<std::unique_ptr<Component>> components;

    explicit SceneNode(std::string name = "");
    virtual ~SceneNode();

    vmath::mat4 get_local_matrix() const;
    vmath::mat4 get_world_matrix() const;

    void add_child(SceneNode* child);
    void remove_child(SceneNode* child);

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