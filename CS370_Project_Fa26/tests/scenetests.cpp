// Headless checks for the scene graph: hierarchy, save/load round trip, reparenting, enabled flag.
// No window or GL context is created; the nodes used here have no GL-backed components.
// Build: configure with -DDESERTFOX_BUILD_TESTS=ON, then build the DesertFoxSceneTests target.

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <sstream>
#include <string>

#include "../scene/scene.h"
#include "../nodes/scenenode.h"
#include "../nodes/meshcomponent.h"
#include "../nodes/lightcomponent.h"
#include "../rendering/lightpacking.h"
#include "../nodes/cameracomponent.h"
#include "../rendering/cameramath.h"
#include "../editor/gizmomath.h"
#include "../content/materiallibrary.h"
#include "../content/assetpaths.h"
#include "../rendering/cameraspeed.h"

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


    // lights: save/load, packing into the UBO layout, cap, shadows, property visibility
    {
        auto add_light = [](Scene& scene, SceneNode* parent, const std::string& name, LightKind kind) {
            auto n = std::make_unique<SceneNode>(name);
            auto l = std::make_unique<LightComponent>();
            l->kind = kind;
            n->add_component(std::move(l));
            return scene.add_node(std::move(n), parent);
        };

        Scene scene;
        SceneNode* spot = add_light(scene, nullptr, "spot", LightKind::Spot);
        spot->position = vmath::vec3(1, 2, 3);
        auto* sl = spot->get_component<LightComponent>();
        sl->color = vmath::vec4(1.0f, 0.5f, 0.25f, 1.0f);
        sl->intensity = 2.0f; sl->ambient = 0.1f; sl->specular = 0.5f;
        sl->castShadows = true; sl->spotCutoff = 22.5f; sl->spotExponent = 12.0f; sl->enabled = false;

        std::stringstream file;
        scene.write_to(file);
        Scene loaded;
        check(loaded.read_from(file), "scene with a light reloads");
        const SceneNode* ln = loaded.find_by_name("spot");
        const auto* ll = ln ? ln->get_component<LightComponent>() : nullptr;
        check(ll && ll->kind == LightKind::Spot && ll->color[1] == 0.5f && ll->intensity == 2.0f &&
              near(ll->ambient, 0.1f) && ll->specular == 0.5f && ll->castShadows && !ll->enabled &&
              ll->spotCutoff == 22.5f && ll->spotExponent == 12.0f, "every LightComponent field round trips");

        // packing: disabled component, hierarchy-disabled node, enabled ones
        Scene lit;
        SceneNode* a = add_light(lit, nullptr, "a", LightKind::Point);
        a->position = vmath::vec3(3, 1, 3);
        SceneNode* off = add_light(lit, nullptr, "off", LightKind::Point);
        off->get_component<LightComponent>()->enabled = false;
        SceneNode* group = lit.add_node(std::make_unique<SceneNode>("group"), nullptr);
        add_light(lit, group, "hidden", LightKind::Point);
        group->enabled = false;
        SceneNode* dir = add_light(lit, nullptr, "dir", LightKind::Directional);
        dir->rotation = vmath::vec3(-68.2f, 15.56f, 0.0f);
        dir->get_component<LightComponent>()->castShadows = true;
        SceneNode* pt = add_light(lit, nullptr, "pointshadow", LightKind::Point);
        pt->get_component<LightComponent>()->castShadows = true;   // point light: cubemap slot

        PackedLights packed = pack_lights(lit);
        check(packed.lights.size() == 3 && packed.enabledCount == 3, "disabled and hierarchy-disabled lights are skipped");
        if (packed.lights.size() < 3) { std::printf("packed %zu lights (enabled %d)\n", packed.lights.size(), packed.enabledCount); return 1; }
        check(packed.lights[0].type == 2 && near(packed.lights[0].position[0], 3.0f) && near(packed.lights[0].position[1], 1.0f),
              "point light uses the node's world position");
        const LightUniform& d = packed.lights[1];
        check(d.type == 1 && near(d.direction[0], -0.268f, 0.01f) && near(d.direction[1], -0.894f, 0.01f) &&
              near(d.direction[2], -0.358f, 0.01f), "directional uses the node's forward axis (default fill direction)");
        check(packed.shadows.size() == 2 && d.shadowIndex == 0 && packed.lights[2].shadowIndex == 1 &&
              packed.lights[0].shadowIndex == -1, "shadow slots for the directional and point casters, none for the non-caster");
        check(!packed.shadows[0].cube && packed.shadows[1].cube && near(packed.shadows[1].farPlane, POINT_SHADOW_FAR),
              "the point caster uses a cubemap with the point far plane");
        {
            // the scene origin must land inside the directional shadow map's depth range
            const vmath::mat4& m = packed.shadows[0].lightSpace;
            const float z = m[3][2], w = m[3][3];
            check(w != 0.0f && z / w > -1.0f && z / w < 1.0f, "directional light-space matrix keeps the scene in depth range");
        }
        check(offsetof(LightUniform, ambient) == 16 && offsetof(LightUniform, spotCutoff) == 96 && sizeof(LightUniform) == 112,
              "LightUniform matches the std140 offsets");

        // hierarchy: child light follows its parent
        Scene nested;
        SceneNode* parent = nested.add_node(std::make_unique<SceneNode>("parent"), nullptr);
        parent->position = vmath::vec3(10, 0, 0);
        SceneNode* child = add_light(nested, parent, "child", LightKind::Point);
        child->position = vmath::vec3(0, 2, 0);
        PackedLights np = pack_lights(nested);
        check(np.lights.size() == 1 && near(np.lights[0].position[0], 10.0f) && near(np.lights[0].position[1], 2.0f),
              "child light packs its world position");

        // over the cap: first MAX_LIGHTS used, count reported; shadows capped too
        Scene many;
        for (int i = 0; i < MAX_LIGHTS + 5; ++i) {
            SceneNode* n = add_light(many, nullptr, "l" + std::to_string(i), LightKind::Spot);
            n->get_component<LightComponent>()->castShadows = true;
        }
        PackedLights mp = pack_lights(many);
        check(static_cast<int>(mp.lights.size()) == MAX_LIGHTS && mp.enabledCount == MAX_LIGHTS + 5 && mp.overCap(),
              "over the cap: first MAX_LIGHTS packed, overflow detected");
        check(static_cast<int>(mp.shadows.size()) == MAX_SHADOW_LIGHTS && mp.lights[MAX_SHADOW_LIGHTS].shadowIndex == -1,
              "shadow casters capped at MAX_SHADOW_LIGHTS");

        // point shadows: cube face views and shared slot allocation
        {
            auto xf = [](const vmath::mat4& m, const vmath::vec4& v) {   // m * v (column-major)
                vmath::vec4 r(0.0f, 0.0f, 0.0f, 0.0f);
                for (int i = 0; i < 4; ++i)
                    for (int j = 0; j < 4; ++j) r[i] += m[j][i] * v[j];
                return r;
            };
            const vmath::vec3 lp(2.0f, 3.0f, -1.0f);
            vmath::mat4 faces[6];
            cube_face_views(lp, faces);
            const vmath::vec3 axes[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
            bool facesOk = true;
            for (int f = 0; f < 6; ++f) {
                // the face's axis lies straight ahead (-Z in view space); the light is at the origin
                const vmath::vec4 ahead = xf(faces[f], vmath::vec4(lp[0] + axes[f][0], lp[1] + axes[f][1], lp[2] + axes[f][2], 1.0f));
                const vmath::vec4 origin = xf(faces[f], vmath::vec4(lp[0], lp[1], lp[2], 1.0f));
                facesOk = facesOk && near(ahead[0], 0.0f) && near(ahead[1], 0.0f) && near(ahead[2], -1.0f) &&
                          near(origin[0], 0.0f) && near(origin[1], 0.0f) && near(origin[2], 0.0f);
            }
            check(facesOk, "cube face views look along +X,-X,+Y,-Y,+Z,-Z from the light");
            const vmath::vec4 upX = xf(faces[0], vmath::vec4(lp[0], lp[1] - 1.0f, lp[2], 1.0f));
            const vmath::vec4 upY = xf(faces[2], vmath::vec4(lp[0], lp[1], lp[2] + 1.0f, 1.0f));
            check(near(upX[1], 1.0f) && near(upY[1], 1.0f), "cube faces use the GL cubemap up vectors (-Y, +Z for +Y)");

            Scene mixed;
            const LightKind kinds[6] = {LightKind::Point, LightKind::Spot, LightKind::Point, LightKind::Directional,
                                        LightKind::Point, LightKind::Spot};
            for (int i = 0; i < 6; ++i)
                add_light(mixed, nullptr, "m" + std::to_string(i), kinds[i])->get_component<LightComponent>()->castShadows = true;
            PackedLights mx = pack_lights(mixed);
            bool slotsOk = static_cast<int>(mx.shadows.size()) == MAX_SHADOW_LIGHTS;
            for (int i = 0; i < 6 && slotsOk; ++i)
                slotsOk = mx.lights[static_cast<size_t>(i)].shadowIndex == (i < MAX_SHADOW_LIGHTS ? i : -1);
            check(slotsOk, "point and other casters share the MAX_SHADOW_LIGHTS slots in scene order");
            check(mx.shadows.size() == 4 && mx.shadows[0].cube && !mx.shadows[1].cube && mx.shadows[2].cube && !mx.shadows[3].cube,
                  "only point casters get cubemaps");
            check(SHADOW_CUBE_TEXTURE_UNIT == SHADOW_TEXTURE_UNIT + MAX_SHADOW_LIGHTS && SHADOW_CUBE_TEXTURE_UNIT + MAX_SHADOW_LIGHTS <= 16,
                  "cubemap units follow the 2D shadow units and fit 16 units");
        }

        // property visibility per type
        LightComponent probe;
        auto visible = [&probe](LightKind kind) {
            probe.kind = kind;
            std::vector<Property> props;
            probe.collect_properties(props);
            std::string names;
            for (const auto& p : props) if (p.is_visible()) names += p.name + ",";
            return names;
        };
        const std::string dn = visible(LightKind::Directional), pn = visible(LightKind::Point), sn = visible(LightKind::Spot);
        check(dn.find("shadows") != std::string::npos && dn.find("Spot cutoff") == std::string::npos, "directional: shadows, no spot fields");
        check(pn.find("shadows") != std::string::npos && pn.find("Spot") == std::string::npos && pn.find("falloff") == std::string::npos, "point: shadows, no spot fields");
        check(sn.find("shadows") != std::string::npos && sn.find("Spot cutoff") != std::string::npos &&
              sn.find("falloff") != std::string::npos, "spot: shadows and spot fields");
        check(sn.find("Type") != std::string::npos && sn.find("Light on") != std::string::npos &&
              sn.find("Color") != std::string::npos && sn.find("Intensity") != std::string::npos, "common fields always shown");
    }


    // cameras: save/load, main-camera exclusivity, mirror reflection math, oblique clip plane
    {
        Scene scene;
        auto add_camera = [&scene](const std::string& name) {
            auto n = std::make_unique<SceneNode>(name);
            n->add_component(std::make_unique<CameraComponent>());
            return scene.add_node(std::move(n), nullptr);
        };
        SceneNode* a = add_camera("cam a");
        SceneNode* b = add_camera("cam b");
        auto* ca = a->get_component<CameraComponent>();
        auto* cb = b->get_component<CameraComponent>();
        ca->projection = CameraProjection::Ortho; ca->fov = 33.0f; ca->orthoSize = 7.5f; ca->nearPlane = 0.5f;
        ca->farPlane = 80.0f; ca->renderToTexture = false; ca->targetWidth = 256; ca->targetHeight = 128;
        ca->lit = false; ca->mirror = true;

        set_main_camera(scene, ca);
        check(ca->isMain && !cb->isMain, "set_main_camera marks one camera");
        // editing isMain on b through its property claims main and clears a
        std::vector<Property> props;
        cb->collect_properties(props);
        for (auto& p : props) if (p.name == "  main") { bool on = true; p.setter(&on); }
        resolve_main_camera_claims(scene);
        check(cb->isMain && !ca->isMain && !cb->claimMain, "isMain stays exclusive after a property edit");

        std::stringstream file;
        scene.write_to(file);
        Scene loaded;
        check(loaded.read_from(file), "scene with cameras reloads");
        const SceneNode* la = loaded.find_by_name("cam a");
        const auto* lc = la ? la->get_component<CameraComponent>() : nullptr;
        check(lc && lc->projection == CameraProjection::Ortho && lc->fov == 33.0f && lc->orthoSize == 7.5f &&
              lc->nearPlane == 0.5f && lc->farPlane == 80.0f && !lc->renderToTexture && lc->targetWidth == 256 &&
              lc->targetHeight == 128 && !lc->lit && lc->mirror && !lc->isMain, "every CameraComponent field round trips");
        const SceneNode* lb = loaded.find_by_name("cam b");
        check(lb && lb->get_component<CameraComponent>()->isMain, "main flag round trips");
        check(find_camera_node(loaded, "cam b") == lb && find_camera_node(loaded, "nope") == nullptr, "camera lookup by node name");
        check(camera_name_from_path(camera_texture_path("my cam")) == "my cam" && is_camera_texture_path("camera:x") &&
              !is_camera_texture_path("textures/x.png"), "camera texture paths");

        // reflect a camera at (0,0,5) looking down -Z across the plane z = 0 (normal +Z)
        const vmath::vec4 plane = plane_from_point_normal(vmath::vec3(0, 0, 0), vmath::vec3(0, 0, 1));
        const vmath::vec3 eye = reflect_point(plane, vmath::vec3(0, 0, 5));
        check(near(eye[0], 0) && near(eye[1], 0) && near(eye[2], -5), "reflected eye is behind the mirror");
        const vmath::vec4 fwd = mul_point(reflection_matrix(plane), vmath::vec4(0, 0, -1, 0));
        check(near(fwd[2], 1.0f), "reflected forward points back toward +Z");
        // a tilted plane: x = 2 with normal -X, point (5,1,0) reflects to (-1,1,0)
        const vmath::vec4 tilted = plane_from_point_normal(vmath::vec3(2, 0, 0), vmath::vec3(-1, 0, 0));
        const vmath::vec3 rp = reflect_point(tilted, vmath::vec3(5, 1, 0));
        check(near(rp[0], -1) && near(rp[1], 1) && near(rp[2], 0), "reflection across an offset plane");

        // oblique near plane: in the mirror pass, a point behind the mirror is clipped, one in front is kept
        const vmath::mat4 view = vmath::lookat(vmath::vec3(0, 1, 6), vmath::vec3(0, 1, 0), vmath::vec3(0, 1, 0));
        const vmath::mat4 mirrorView = view * reflection_matrix(plane);
        const vmath::mat4 proj = perspective_projection(50.0f, 1.0f, 0.1f, 100.0f);
        const vmath::mat4 oblique = oblique_projection(proj, transform_plane(mirrorView, plane));
        auto ndc_z = [&](const vmath::vec3& p) {
            const vmath::vec4 c = mul_point(oblique, mul_point(mirrorView, vmath::vec4(p[0], p[1], p[2], 1.0f)));
            return c[2] / c[3];
        };
        const float front = ndc_z(vmath::vec3(0, 1, 3));    // in front of the mirror (viewer side)
        const float behind = ndc_z(vmath::vec3(0, 1, -2));  // behind the mirror
        check(front > -1.0f && front < 1.0f, "object in front of the mirror is inside the depth range");
        check(behind < -1.0f || behind > 1.0f, "object behind the mirror is clipped by the oblique near plane");
        {
            // the same holds for an orthographic view camera (the editor's default)
            const vmath::mat4 orthoProj = ortho_projection(-10, 10, -10, 10, 0.1f, 100.0f);
            const vmath::mat4 ob = oblique_projection(orthoProj, transform_plane(mirrorView, plane));
            auto oz = [&](const vmath::vec3& p) {
                const vmath::vec4 c = mul_point(ob, mul_point(mirrorView, vmath::vec4(p[0], p[1], p[2], 1.0f)));
                return c[2] / c[3];
            };
            check(oz(vmath::vec3(0, 1, 3)) > -1.0f && oz(vmath::vec3(0, 1, 3)) < 1.0f &&
                  (oz(vmath::vec3(0, 1, -2)) < -1.0f || oz(vmath::vec3(0, 1, -2)) > 1.0f), "oblique clip works for ortho views");
        }
        const vmath::mat4 identityView = view_from_world(vmath::translate(0.0f, 0.0f, 5.0f) * vmath::scale(3.0f, 3.0f, 3.0f));
        const vmath::vec4 originInView = mul_point(identityView, vmath::vec4(0, 0, 0, 1));
        check(near(originInView[2], -5.0f), "camera view ignores node scale and looks down -Z");
    }

    // ---- transform gizmos -------------------------------------------------------------------
    {
        check(near(snap_value(1.26f, TRANSLATE_SNAP), 1.5f) && near(snap_value(-0.74f, TRANSLATE_SNAP), -0.5f) &&
              near(snap_value(22.0f, ROTATE_SNAP_DEGREES), 15.0f) && near(snap_value(1.04f, SCALE_SNAP), 1.0f),
              "snap rounds to 0.5 units, 15 degrees and 0.1 scale steps");

        Scene scene;
        SceneNode* parent = add(scene, nullptr, "gizmo parent", {2, 0, 0});
        parent->rotation = vmath::vec3(0.0f, 90.0f, 0.0f);
        SceneNode* child = add(scene, parent, "gizmo child", {0, 0, 1});

        const GizmoFrame world = gizmo_frame(*child, GizmoSpace::World);
        const GizmoFrame local = gizmo_frame(*child, GizmoSpace::Local);
        check(near(world.axes[0][0], 1.0f) && near(world.axes[2][2], 1.0f), "world gizmo axes are the world axes");
        // a parent turned 90 degrees about Y points the child's local +X along world -Z
        check(near(local.axes[0][2], -1.0f) && near(local.axes[2][0], 1.0f) && near(local.axes[1][1], 1.0f),
              "local gizmo axes follow the parent's rotation");
        check(near(local.origin[0], 3.0f) && near(local.origin[2], 0.0f), "gizmo sits at the child's world position");

        parent->scale = vmath::vec3(2.0f, 1.0f, 1.0f);   // non-uniform parent scale must not skew the axes
        const GizmoFrame skewed = gizmo_frame(*child, GizmoSpace::Local);
        check(near(vmath::dot(skewed.axes[0], skewed.axes[1]), 0.0f) && near(vmath::length(skewed.axes[2]), 1.0f),
              "local gizmo axes stay orthonormal under parent scale");
        parent->scale = vmath::vec3(1.0f, 1.0f, 1.0f);

        // translate: a world point maps back into the parent's space
        const vmath::vec3 lp = local_position_for_world(*child, vmath::vec3(3.0f, 0.0f, -2.0f));
        child->position = lp;
        const vmath::vec3 wp = child->get_world_position();
        check(near(wp[0], 3.0f) && near(wp[2], -2.0f), "translate drag lands on the requested world point");
        child->position = vmath::vec3(0, 0, 1);

        // rotate: turning about world X under a rotated parent gives exactly R_x * startWorld
        const vmath::mat4 startWorld = child->get_world_matrix();
        child->rotation = rotation_after_world_turn(*child, startWorld, vmath::vec3(1, 0, 0), 30.0f);
        vmath::mat4 linear = startWorld;
        linear[3] = vmath::vec4(0, 0, 0, 1);
        const vmath::vec3 o(startWorld[3][0], startWorld[3][1], startWorld[3][2]);
        const vmath::mat4 expected = vmath::translate(o) * vmath::rotate(30.0f, vmath::vec3(1, 0, 0)) * linear;
        check(same_matrix(child->get_world_matrix(), expected), "rotate drag turns the node about the world axis");

        SceneNode* root = add(scene, nullptr, "gizmo root", {0, 0, 0});
        root->rotation = rotation_after_world_turn(*root, root->get_world_matrix(), vmath::vec3(0, 1, 0), 90.0f);
        check(near(root->rotation[1], 90.0f) && near(root->rotation[0], 0.0f), "rotate about world Y sets Euler Y");
        root->rotation = vmath::vec3(0.0f, 80.0f, 0.0f);
        root->rotation = rotation_after_world_turn(*root, root->get_world_matrix(), vmath::vec3(0, 1, 0), 20.0f);
        check(near(root->rotation[0], 0.0f) && near(root->rotation[1], 100.0f) && near(root->rotation[2], 0.0f),
              "turning past 90 degrees keeps continuous Euler angles");
        const vmath::vec3 e = closest_euler(vmath::vec3(-180.0f, 88.0f, -180.0f), vmath::vec3(0.0f, 90.0f, 0.0f));
        check(near(e[0], 0.0f) && near(e[1], 92.0f) && near(e[2], 0.0f), "closest_euler picks the equivalent nearby angles");

        // ring direction: counter-clockwise on screen is positive, flipped when the axis faces away
        const float ccw = screen_angle_delta(vmath::vec2(100, 100), vmath::vec2(150, 100), vmath::vec2(100, 50));
        check(near(ccw, 90.0f), "screen angle: right -> up is +90 (counter-clockwise)");
        check(near(screen_angle_delta(vmath::vec2(0, 0), vmath::vec2(-1, 0.01f), vmath::vec2(-1, -0.01f)), -1.146f, 0.01f),
              "screen angle wraps across 180 degrees");
        check(near(rotate_drag_degrees(vmath::vec3(0, 0, 1), vmath::vec3(0, 0, 1), 20.0f), 20.0f) &&
              near(rotate_drag_degrees(vmath::vec3(0, 0, 1), vmath::vec3(0, 0, -1), 20.0f), -20.0f),
              "ring drag sign follows whether the axis faces the viewer");

        // scale: per axis, uniform, snapping and the floor
        const vmath::vec3 s0(1.0f, 2.0f, 3.0f);
        const vmath::vec3 sx = scale_after_drag(s0, 0, 1.5f, false);
        check(near(sx[0], 1.5f) && near(sx[1], 2.0f) && near(sx[2], 3.0f), "axis scale changes only that axis");
        const vmath::vec3 su = scale_after_drag(s0, -1, 2.0f, false);
        check(near(su[0], 2.0f) && near(su[1], 4.0f) && near(su[2], 6.0f), "uniform scale keeps proportions");
        const vmath::vec3 ss = scale_after_drag(s0, 1, 1.07f, true);
        check(near(ss[1], 2.1f), "ctrl snaps scale to 0.1 steps");
        check(scale_after_drag(s0, 2, scale_drag_factor(-500.0f), false)[2] > 0.0f, "scale never collapses or flips");

        // projection helpers
        const vmath::mat4 view = vmath::lookat(vmath::vec3(0, 0, 10), vmath::vec3(0, 0, 0), vmath::vec3(0, 1, 0));
        check(near(view_forward(view)[2], -1.0f), "view_forward points from the eye into the scene");
        const vmath::vec2 right = screen_direction(view, vmath::vec3(1, 0, 0));
        const vmath::vec2 up = screen_direction(view, vmath::vec3(0, 1, 0));
        check(near(right[0], 1.0f) && near(up[1], -1.0f), "screen directions: +X right, +Y up (y down pixels)");
        const vmath::mat4 proj = perspective_projection(60.0f, 1.0f, 0.1f, 100.0f);
        const vmath::vec2 c = world_to_screen(proj, view, vmath::vec3(0, 0, 0), 800.0f, 600.0f);
        check(near(c[0], 400.0f) && near(c[1], 300.0f), "world_to_screen puts the look-at point at the center");

        // handles per mode; cameras get no scale gizmo, mirrors do
        const vmath::vec3 toViewer(0, 0, 1);
        check(gizmo_handles(GizmoMode::Translate, world, toViewer, GizmoAxis::NONE).size() == 3, "translate has three arrows");
        const auto rings = gizmo_handles(GizmoMode::Rotate, world, toViewer, GizmoAxis::NONE);
        check(rings.size() == 4 && rings.back().id == GizmoAxis::VIEW, "rotate has three rings plus a view ring");
        const auto boxes = gizmo_handles(GizmoMode::Scale, world, toViewer, GizmoAxis::NONE);
        check(boxes.size() == 7 && boxes.back().id == GizmoAxis::UNIFORM, "scale has shafts, cube tips and a center handle");
        // a ring for X lies in the YZ plane: its build axis (+Y) maps onto world X
        const vmath::vec3 ringAxis = normalized(vmath::vec3(rings[0].model[1][0], rings[0].model[1][1], rings[0].model[1][2]));
        check(near(ringAxis[0], 1.0f), "X ring is perpendicular to X");

        SceneNode* camNode = add(scene, nullptr, "gizmo camera", {0, 0, 0});
        auto camOwned = std::make_unique<CameraComponent>();
        CameraComponent* cam = camOwned.get();
        camNode->add_component(std::move(camOwned));
        check(!gizmo_allows_mode(*camNode, GizmoMode::Scale) && gizmo_allows_mode(*camNode, GizmoMode::Rotate),
              "camera nodes have no scale gizmo");
        cam->mirror = true;
        check(gizmo_allows_mode(*camNode, GizmoMode::Scale), "mirror quads can still be scaled");
        camNode->enabled = false;
        check(!gizmo_visible_for(camNode) && !gizmo_visible_for(nullptr), "no gizmo for disabled or missing nodes");
    }

    // ---- camera speed -----------------------------------------------------------------------
    {
        CameraSpeed speedModel;
        check(near(speedModel.value, 1.0f) && near(speedModel.scaled(0.25f), 0.25f),
              "default camera speed 1 keeps today's step sizes");
        speedModel.set(4.0f);
        check(near(speedModel.scaled(0.25f), 1.0f) && near(speedModel.scaled(2.0f), 8.0f), "speed scales keyboard steps");
        speedModel.set(1000.0f);
        check(near(speedModel.value, CameraSpeed::MAX), "speed clamps to the maximum (50)");
        speedModel.set(-3.0f);
        check(near(speedModel.value, CameraSpeed::MIN), "speed clamps to the minimum (0.1)");
        speedModel.set(1.0f);
        speedModel.adjust(2.0f);
        check(near(speedModel.value, 1.15f * 1.15f), "two wheel notches multiply by 1.15 twice");
        speedModel.adjust(-2.0f);
        check(near(speedModel.value, 1.0f), "notches are reversible");
        speedModel.adjust(-1000.0f);
        check(near(speedModel.value, CameraSpeed::MIN), "wheel never goes below the minimum");
    }

    std::printf("%s (%d failure%s)\n", failures ? "FAILED" : "ALL PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
