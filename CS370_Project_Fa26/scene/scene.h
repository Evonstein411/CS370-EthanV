#ifndef CS370_FA26_SCENE_H
#define CS370_FA26_SCENE_H

#include <string>
#include <vector>
#include <memory>
#include <functional>
#include <iosfwd>

struct SceneNode;

// Owns the node tree. Top-level nodes live in roots; every other node is owned by its parent.
struct Scene {
    std::string name = "Untitled";
    std::string filePath;
    std::vector<std::unique_ptr<SceneNode>> roots;
    SceneNode* selected = nullptr;

    Scene();
    ~Scene();

    void clear();

    // Structure (each bumps get_revision so views can rebuild)
    SceneNode* add_root(std::unique_ptr<SceneNode> node);
    SceneNode* add_node(std::unique_ptr<SceneNode> node, SceneNode* parent);   // parent == nullptr -> root
    std::unique_ptr<SceneNode> detach(SceneNode* node);
    void remove_node(SceneNode* node);   // destroys the node and its whole subtree
    // Moves node under newParent (nullptr = top level). Refuses self/descendant parents.
    // keepWorldTransform rewrites the local TRS so the node does not move on screen.
    bool reparent(SceneNode* node, SceneNode* newParent, bool keepWorldTransform = true);
    bool can_reparent(const SceneNode* node, const SceneNode* newParent) const;
    bool contains(const SceneNode* node) const;
    unsigned get_revision() const { return revision; }
    void mark_changed() { ++revision; }

    // Visits every node, depth first, parents before children
    void for_each(const std::function<void(SceneNode*)>& fn) const;
    // Visits only nodes that are enabled in the hierarchy (a disabled node skips its subtree)
    void for_each_enabled(const std::function<void(SceneNode*)>& fn) const;

    SceneNode* find_by_name(const std::string& name) const;
    size_t node_count() const;

    // A bare file name is saved into ../assets/scenes; a path with a directory is used as given.
    bool save(const std::string& filename = "");
    bool load(const std::string& path);
    bool write_to(std::ostream& out) const;
    bool read_from(std::istream& in);

private:
    unsigned revision = 0;

    static void walk(SceneNode* node, const std::function<void(SceneNode*)>& fn, bool enabledOnly);
    static void write_node(std::ostream& out, const SceneNode* node, int depth);
    static std::unique_ptr<SceneNode> read_node(std::istream& in);
};

#endif // CS370_FA26_SCENE_H
