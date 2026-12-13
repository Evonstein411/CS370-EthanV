// Headless checks for the scene graph: hierarchy, save/load round trip, reparenting, enabled flag.
// No window or GL context is created; the nodes used here have no GL-backed components.
// Build: configure with -DDESERTFOX_BUILD_TESTS=ON, then build the DesertFoxSceneTests target.

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <sstream>
#include <string>

#include "../scene/scene.h"
#include "../nodes/scenenode.h"
#include "../nodes/meshcomponent.h"
#include "../content/materiallibrary.h"
#include "../content/assetpaths.h"

namespace {
    int failures = 0;

    void check(bool ok, const char* what) {
        std::printf("%s  %s\n", ok ? "PASS" : "FAIL", what);
        if (!ok) ++failures;
    }

    bool near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }

    bool same_matrix(const vmath::mat4& a, const vmath::mat4& b) {
        for (int c = 0; c < 4; ++c)
            for (int r = 0; r < 4; ++r)
                if (!near(a[c][r], b[c][r])) return false;
        return true;
    }

    SceneNode* add(Scene& scene, SceneNode* parent, const std::string& name, vmath::vec3 pos) {
        auto n = std::make_unique<SceneNode>(name);
        n->position = pos;
        return scene.add_node(std::move(n), parent);
    }

    // names, structure, positions and enabled flags as text so two trees can be compared
    std::string describe(const Scene& scene) {
        std::ostringstream out;
        std::function<void(const SceneNode*, int)> walk = [&](const SceneNode* n, int depth) {
            out << std::string(static_cast<size_t>(depth) * 2, ' ') << n->name << (n->enabled ? "" : " [off]")
                << " @" << n->position[0] << "," << n->position[1] << "," << n->position[2] << "\n";
            for (const auto& c : n->children) walk(c.get(), depth + 1);
        };
        for (const auto& r : scene.roots) walk(r.get(), 0);
        return out.str();
    }

    void build_sample(Scene& scene) {
        SceneNode* parent = add(scene, nullptr, "parent node", {1, 2, 3});
        add(scene, parent, "child a", {0, 1, 0});
        SceneNode* b = add(scene, parent, "child b", {0, 0, 1});
        add(scene, b, "grandchild", {5, 0, 0});
        b->enabled = false;
        add(scene, nullptr, "sibling", {-1, 0, 0});   // the old double child loop could swallow this
    }
}

int main() {
    // 1. stream round trip
    {
        Scene scene;
        build_sample(scene);
        std::stringstream file;
        scene.write_to(file);

        Scene loaded;
        check(loaded.read_from(file), "read_from accepts written scene");
        check(loaded.roots.size() == 2, "two top-level nodes after reload (sibling not swallowed)");
        check(loaded.node_count() == 5, "five nodes after reload");
        check(describe(loaded) == describe(scene), "tree, names (with spaces), positions and enabled flags match");
        const SceneNode* g = loaded.find_by_name("grandchild");
        check(g && g->parent && g->parent->name == "child b" && g->parent->parent &&
              g->parent->parent->name == "parent node", "grandchild parent chain restored");
        if (describe(loaded) != describe(scene))
            std::printf("--- expected\n%s--- got\n%s", describe(scene).c_str(), describe(loaded).c_str());
    }

    // 2. file round trip through save/load
    {
        Scene scene;
        build_sample(scene);
        const auto path = (std::filesystem::temp_directory_path() / "desertfox_roundtrip.df").string();
        check(scene.save(path), "save to explicit path");
        Scene loaded;
        check(loaded.load(path) && describe(loaded) == describe(scene), "file round trip matches");
        std::filesystem::remove(path);
    }

    // 3. world transforms and reparenting
    {
        Scene scene;
        SceneNode* a = add(scene, nullptr, "a", {10, 0, 0});
        a->rotation = {0, 90, 0};
        a->scale = {2, 2, 2};
        SceneNode* b = add(scene, nullptr, "b", {1, 2, 3});
        b->rotation = {30, 20, 10};
        SceneNode* c = add(scene, b, "c", {0, 1, 0});

        check(same_matrix(c->get_world_matrix(), b->get_world_matrix() * c->get_local_matrix()),
              "world = parent world * local");

        const vmath::mat4 before = b->get_world_matrix();
        check(scene.reparent(b, a, true), "reparent b under a");
        check(b->parent == a && a->children.size() == 1 && scene.roots.size() == 1, "b moved under a");
        check(same_matrix(b->get_world_matrix(), before), "reparent keeps world transform");

        check(!scene.reparent(a, c, true), "refuse parenting a to its grandchild (cycle)");
        check(!scene.reparent(a, a, true), "refuse parenting a node to itself");

        check(scene.reparent(b, nullptr, true) && b->parent == nullptr && scene.roots.size() == 2,
              "unparent to top level");
        check(same_matrix(b->get_world_matrix(), before), "unparent keeps world transform");
    }

    // 4. enabled flag and subtree delete
    {
        Scene scene;
        build_sample(scene);
        int visited = 0;
        scene.for_each_enabled([&](SceneNode*) { ++visited; });
        check(visited == 3, "disabled child b hides itself and its grandchild");
        const SceneNode* g = scene.find_by_name("grandchild");
        check(g && !g->is_enabled_in_hierarchy() && g->enabled, "grandchild is inactive through its parent");

        scene.selected = scene.find_by_name("grandchild");
        scene.remove_node(scene.find_by_name("parent node"));
        check(scene.node_count() == 1 && scene.selected == nullptr, "deleting a subtree frees it and clears selection inside it");
    }


    // shared materials: mesh components hold the library's instance and scenes save its path
    {
        namespace fs = std::filesystem;
        const fs::path root = fs::temp_directory_path() / "desertfox_material_scene_test";
        fs::remove_all(root);
        fs::create_directories(root / "materials");
        MaterialLibrary& library = MaterialLibrary::instance();
        library.set_root(root.string());
        MaterialAsset red;
        red.name = "red paint";
        red.mode = MaterialMode::SolidColor;
        red.color = vmath::vec4(1.0f, 0.0f, 0.0f, 1.0f);
        auto created = library.create("materials/red paint.dfmat", red);

        Scene scene;
        SceneNode* a = add(scene, nullptr, "a", {0, 0, 0});
        SceneNode* b = add(scene, nullptr, "b", {1, 0, 0});
        for (SceneNode* n : {a, b}) {
            auto mesh = std::make_unique<MeshComponent>();
            mesh->set_material(library.get("materials/red paint.dfmat"));
            n->add_component(std::move(mesh));
        }
        auto* ma = a->get_component<MeshComponent>();
        auto* mb = b->get_component<MeshComponent>();
        check(created && ma->material == mb->material && ma->material == created, "two nodes share one Material instance");
        ma->material->data.color = vmath::vec4(0.0f, 1.0f, 0.0f, 1.0f);
        ma->material->mark_changed();
        check(mb->material->data.color[1] == 1.0f, "editing through one node changes the other");

        std::stringstream file;
        scene.write_to(file);
        check(file.str().find("material materials/red paint.dfmat") != std::string::npos, "scene file stores the material path");
        Scene loaded;
        check(loaded.read_from(file), "scene with materials reloads");
        const SceneNode* la = loaded.find_by_name("a");
        const SceneNode* lb = loaded.find_by_name("b");
        const auto* lma = la ? la->get_component<MeshComponent>() : nullptr;
        const auto* lmb = lb ? lb->get_component<MeshComponent>() : nullptr;
        check(lma && lmb && lma->material && lma->material->relativePath == "materials/red paint.dfmat",
              "material path survives save/load (with a space)");
        check(lma && lmb && lma->material == lmb->material && lma->material == created,
              "reloaded nodes point at the same cached instance");

        std::stringstream legacy("DESERTFOX_SCENE 2\nNODE\nname old\nposition 0 0 0\nrotation 0 0 0\nscale 1 1 1\n"
                                 "COMPONENT Mesh\nmesh none\ndrawMode 2\nshininess 25\nEND_COMPONENT\nchildren 0\nEND\n");
        Scene old;
        const SceneNode* on = old.read_from(legacy) ? old.find_by_name("old") : nullptr;
        const auto* om = on ? on->get_component<MeshComponent>() : nullptr;
        check(om && om->material != nullptr, "pre-material scenes load with the default material");

        library.set_root(ASSETS_ROOT);
        fs::remove_all(root);
    }

    std::printf("%s (%d failure%s)\n", failures ? "FAILED" : "ALL PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
