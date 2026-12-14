// Headless checks for the asset layer: extension -> type mapping, folder scan, .dfmat round trip.
// Build: configure with -DDESERTFOX_BUILD_TESTS=ON, then build the DesertFoxAssetTests target.

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "../content/assetdatabase.h"
#include "../content/materialasset.h"
#include "../content/materiallibrary.h"
#include "../content/assetpaths.h"
#include "../content/assetops.h"
#include "../rendering/materialshaders.h"
#include <algorithm>

namespace fs = std::filesystem;

namespace {
    int failures = 0;

    void check(bool ok, const char* what) {
        std::printf("%s  %s\n", ok ? "PASS" : "FAIL", what);
        if (!ok) ++failures;
    }

    void touch(const fs::path& p) {
        fs::create_directories(p.parent_path());
        std::ofstream(p) << "x\n";
    }

    bool same(const vmath::vec4& a, const vmath::vec4& b) {
        for (int i = 0; i < 4; ++i) if (a[i] != b[i]) return false;
        return true;
    }
}

int main() {
    // 1. extension mapping
    check(asset_type_for_extension(".df") == AssetType::Scene, ".df is a Scene");
    check(asset_type_for_extension(".OBJ") == AssetType::Mesh, ".OBJ is a Mesh (case-insensitive)");
    check(asset_type_for_extension(".png") == AssetType::Texture &&
          asset_type_for_extension(".jpg") == AssetType::Texture &&
          asset_type_for_extension("jpeg") == AssetType::Texture, ".png/.jpg/jpeg are Textures");
    check(asset_type_for_extension(".dfmat") == AssetType::Material, ".dfmat is a Material");
    check(asset_type_for_extension(".ttf") == AssetType::Unknown, ".ttf is Unknown");

    // 2. scan a temporary assets folder
    const fs::path root = fs::temp_directory_path() / "desertfox_asset_test";
    fs::remove_all(root);
    touch(root / "scenes" / "level.df");
    touch(root / "meshes" / "cube.obj");
    touch(root / "meshes" / "props" / "crate.obj");
    touch(root / "textures" / "brick.JPEG");
    touch(root / "materials" / "gold.dfmat");
    touch(root / "fonts" / "font.ttf");
    touch(root / "notes.txt");

    AssetDatabase db(root.string());
    db.scan();
    const auto top = db.list("");
    std::string topNames;
    for (const auto* e : top) topNames += e->name + (e->type == AssetType::Folder ? "/ " : " ");
    check(top.size() == 4, "root lists 4 folders (fonts hidden, unknown files skipped)");
    check(db.find("fonts") == nullptr && db.find("fonts/font.ttf") == nullptr, "fonts folder is hidden");
    check(db.find("notes.txt") == nullptr, "unknown file types are skipped");
    const auto meshes = db.list("meshes");
    check(meshes.size() == 2 && meshes[0]->type == AssetType::Folder && meshes[0]->name == "props" &&
          meshes[1]->type == AssetType::Mesh && meshes[1]->name == "cube", "meshes: folder first, then cube");
    const AssetEntry* crate = db.find("meshes/props/crate.obj");
    check(crate && crate->type == AssetType::Mesh && crate->name == "crate", "nested mesh found by relative path");
    check(db.find("textures/brick.JPEG") && db.find("textures/brick.JPEG")->type == AssetType::Texture, "uppercase extension texture");
    check(db.all_of_type(AssetType::Mesh).size() == 2, "all_of_type finds both meshes");
    check(AssetDatabase::parent_folder("meshes/props/crate.obj") == "meshes/props", "parent_folder");
    const std::string fresh = db.unique_path("materials", "gold", ".dfmat");
    check(fresh.find("gold1.dfmat") != std::string::npos, "unique_path avoids an existing name");
    if (top.size() != 4) std::printf("    root: %s\n", topNames.c_str());

    // 3. .dfmat round trip, including a key this version does not know
    MaterialAsset m;
    m.name = "shiny gold";
    m.mode = MaterialMode::Texture;
    m.color = vmath::vec4(1.0f, 0.5f, 0.25f, 1.0f);
    m.diffuse = vmath::vec4(0.9f, 0.7f, 0.1f, 1.0f);
    m.shininess = 64.0f;
    m.unlit = true;
    m.layers = {TextureLayer{"textures/brick.JPEG", LayerBlend::Mix, 1.0f, TextureWrap::Repeat},
                TextureLayer{"textures/sub dir/carpet tile.jpg", LayerBlend::Multiply, 0.5f, TextureWrap::Mirrored}};
    m.normalMap = "textures/golfnormal.png";
    m.normalWrap = TextureWrap::Clamp;
    m.layers.push_back(TextureLayer{"camera:mirror 1", LayerBlend::Add, 0.25f, TextureWrap::Clamp});   // camera image
    m.extraFields = {{"futurekey", "some value"}};
    const std::string matPath = (root / "materials" / "roundtrip.dfmat").string();
    check(m.save(matPath), "save .dfmat");
    MaterialAsset back;
    check(back.load(matPath), "load .dfmat");
    check(back.name == m.name && back.mode == m.mode && same(back.color, m.color) &&
          same(back.diffuse, m.diffuse) && back.shininess == m.shininess, "fields round trip");
    check(back.unlit == m.unlit, "unlit flag round trips");
    check(back.layers == m.layers, "texture layers round trip in order (blend, factor, wrap, path with spaces)");
    check(back.layers.size() == 3 && back.layers[2].texture == "camera:mirror 1", "camera layer reference round trips");
    check(back.normalMap == m.normalMap && back.normalWrap == m.normalWrap, "normal map and its wrap round trip");
    check(back.extraFields.size() == 1 && back.extraFields[0].first == "futurekey" &&
          back.extraFields[0].second == "some value", "unknown keys preserved");
    {
        std::ostringstream text;
        m.write_to(text);
        check(text.str().rfind("DESERTFOX_MATERIAL 2\n", 0) == 0, "writes format version 2");
        std::istringstream v1("DESERTFOX_MATERIAL 1\nname old\nmode Phong\nshininess 12\n");
        MaterialAsset old;
        check(old.read_from(v1) && old.name == "old" && old.shininess == 12.0f, "still reads v1 files");
    }

    std::istringstream bad("NOT_A_MATERIAL\n");
    check(!MaterialAsset{}.read_from(bad), "rejects a file without the header");

    db.scan();
    check(db.find("materials/roundtrip.dfmat") != nullptr, "rescan picks up the new material");

    // 4. material library: one shared instance per path, edits seen by every user
    {
        MaterialLibrary& library = MaterialLibrary::instance();
        library.set_root(root.string());
        auto a = library.get("materials/roundtrip.dfmat");
        auto b = library.get((root / "materials" / "roundtrip.dfmat").string());
        check(a && a == b, "same path (relative or full) gives the same Material instance");
        check(library.cached_count() == 1, "cache holds one entry");
        const unsigned rev = a ? a->revision : 0;
        if (a && b) {
            a->data.color = vmath::vec4(0.1f, 0.2f, 0.3f, 1.0f);
            a->mark_changed();
            check(same(b->data.color, a->data.color) && b->revision == rev + 1, "edit visible through every handle");
            check(library.save(*a), "save shared material");
            MaterialAsset reread;
            check(reread.load((root / "materials" / "roundtrip.dfmat").string()) && same(reread.color, a->data.color),
                  "saved edit is on disk");
        }
        check(library.get("materials/missing.dfmat") == nullptr, "missing material gives nullptr");
        check(library.get_default() != nullptr, "default material always available (built-in fallback)");
        MaterialAsset fresh;
        fresh.name = "fresh";
        auto created = library.create("materials/fresh.dfmat", fresh);
        check(created && library.get("materials/fresh.dfmat") == created, "create caches the new material");
        const auto files = library.list_material_files();
        check(std::find(files.begin(), files.end(), "materials/fresh.dfmat") != files.end(), "list_material_files sees it");
        library.set_root(ASSETS_ROOT);
    }

    // 5. mode -> shader table: one row per mode, files exist relative to bin/
    {
        const auto& table = material_shader_table();
        check(table.size() == material_mode_names().size(), "one shader row per material mode");
        bool allFound = true, filesExist = true;
        for (size_t i = 0; i < material_mode_names().size(); ++i) {
            const MaterialMode mode = static_cast<MaterialMode>(i);
            const MaterialShaderInfo* info = find_material_shader(mode);
            if (!info || info->mode != mode || material_shader_index(mode) < 0) { allFound = false; continue; }
            const fs::path bin = fs::path(SHADER_TEST_BIN_DIR);
            if (!fs::exists(bin / info->vertexShader) || !fs::exists(bin / info->fragmentShader)) filesExist = false;
        }
        check(allFound, "every mode has a shader row");
        check(filesExist, "shader files for every mode exist relative to bin/");
        check(std::string(find_material_shader(MaterialMode::Texture)->fragmentShader).find("objectPhongTex") != std::string::npos,
              "Texture mode uses the lit objectPhongTex shader");
    }

    // 6. rename / delete / save-as on a temporary assets folder
    {
        const fs::path tmp = fs::temp_directory_path() / "desertfox_assetops_test";
        fs::remove_all(tmp);
        MaterialLibrary& library = MaterialLibrary::instance();
        library.set_root(tmp.string());
        AssetDatabase db(tmp.string());
        touch(tmp / "textures" / "brick.png");
        touch(tmp / "textures" / "stone.png");
        touch(tmp / "meshes" / "rock.obj");
        MaterialAsset def; def.name = "default";
        library.create("materials/default.dfmat", def);
        MaterialAsset wall; wall.name = "wall"; wall.mode = MaterialMode::Texture;
        wall.layers.push_back(TextureLayer{"textures/brick.png", LayerBlend::Mix, 1.0f, TextureWrap::Repeat});
        auto wallMat = library.create("materials/wall.dfmat", wall);
        MaterialAsset other; other.name = "other"; other.normalMap = "textures/brick.png";
        other.save((tmp / "materials" / "other.dfmat").string());   // on disk only, not cached
        fs::create_directories(tmp / "scenes");
        std::ofstream(tmp / "scenes" / "level.df") << "SCENE level\nNODE\n  name wallnode\n  COMPONENT Mesh\n    mesh rock\n    material materials/wall.dfmat\n";
        db.scan();

        check(validate_asset_name("brick_2-final").empty(), "a plain name is valid");
        check(!validate_asset_name("").empty() && !validate_asset_name("a/b").empty() && !validate_asset_name("..").empty() &&
              !validate_asset_name(" x").empty() && !validate_asset_name("x:y").empty(), "empty, slashes, dots-only, padded and ':' names are rejected");

        AssetOpResult r = rename_asset(db, "materials/wall.dfmat", "bricks");
        check(r.ok && r.newRelativePath == "materials/bricks.dfmat", "rename returns the new path");
        check(!fs::exists(tmp / "materials" / "wall.dfmat") && fs::exists(tmp / "materials" / "bricks.dfmat"), "rename moves the file");
        check(library.get("materials/bricks.dfmat") == wallMat && wallMat->relativePath == "materials/bricks.dfmat",
              "the cached material instance follows the rename (meshes keep it)");
        check(wallMat->data.name == "bricks" && !library.is_cached("materials/wall.dfmat"), "the material's name follows, the old key is gone");
        std::ifstream sceneIn(tmp / "scenes" / "level.df");
        std::stringstream sceneText; sceneText << sceneIn.rdbuf();
        check(r.filesRewritten == 1 && sceneText.str().find("    material materials/bricks.dfmat") != std::string::npos,
              "scene files referencing the material are rewritten");
        check(db.find("materials/bricks.dfmat") && !db.find("materials/wall.dfmat"), "the asset index is rescanned after a rename");

        AssetOpResult dup = rename_asset(db, "materials/bricks.dfmat", "default");
        check(!dup.ok && dup.error.find("already exists") != std::string::npos && fs::exists(tmp / "materials" / "bricks.dfmat"),
              "renaming onto an existing name is rejected and nothing moves");
        check(!rename_asset(db, "materials/bricks.dfmat", "bad/name").ok, "an invalid new name is rejected");
        check(!rename_asset(db, "materials/default.dfmat", "fallback").ok, "the default material can't be renamed");
        check(!rename_asset(db, "materials", "mats").ok, "folders are not renamed");

        r = rename_asset(db, "textures/brick.png", "redbrick");
        check(r.ok && fs::exists(tmp / "textures" / "redbrick.png"), "texture rename moves the file");
        check(wallMat->data.layers[0].texture == "textures/redbrick.png", "loaded materials point at the renamed texture");
        MaterialAsset reread;
        reread.load((tmp / "materials" / "other.dfmat").string());
        check(reread.normalMap == "textures/redbrick.png", "material files on disk point at the renamed texture too");

        r = rename_asset(db, "meshes/rock.obj", "boulder");
        std::ifstream sceneIn2(tmp / "scenes" / "level.df");
        std::stringstream sceneText2; sceneText2 << sceneIn2.rdbuf();
        check(r.ok && sceneText2.str().find("    mesh boulder") != std::string::npos, "mesh rename rewrites scene mesh lines");

        check(library.replace_texture_reference("camera:cam1", "camera:cam2", false) == 0, "camera reference swap with no users changes nothing");
        wallMat->data.layers.push_back(TextureLayer{"camera:cam1", LayerBlend::Mix, 1.0f, TextureWrap::Clamp});
        check(library.replace_texture_reference("camera:cam1", "camera:cam2", false) == 1 && wallMat->data.layers[1].texture == "camera:cam2",
              "camera:<name> layer references follow a camera rename");

        const size_t cachedBefore = library.cached_count();
        AssetOpResult del = delete_asset(db, "materials/bricks.dfmat");
        check(del.ok && !fs::exists(tmp / "materials" / "bricks.dfmat"), "delete removes the file");
        check(library.cached_count() == cachedBefore - 1 && !library.is_cached("materials/bricks.dfmat"), "delete drops the material from the cache");
        check(!db.find("materials/bricks.dfmat"), "delete rescans the asset index");
        check(!delete_asset(db, "materials/default.dfmat").ok && fs::exists(tmp / "materials" / "default.dfmat"), "the default material can't be deleted");
        check(!delete_asset(db, "materials").ok, "folders are not deleted");
        check(!delete_asset(db, "materials/missing.dfmat").ok, "deleting a missing asset reports an error");

        const std::string current = (tmp / "scenes" / "level.df").string();
        SaveAsTarget t = scene_save_as_target(db, "bad/name", current);
        check(!t.error.empty(), "save-as rejects an invalid scene name");
        t = scene_save_as_target(db, "fresh", current);
        check(t.error.empty() && !t.exists && t.path == (tmp / "scenes" / "fresh.df").generic_string(), "save-as targets scenes/<name>.df");
        t = scene_save_as_target(db, "level", (tmp / "scenes" / "other.df").string());
        check(t.exists && !t.isCurrent, "save-as onto another existing scene needs an overwrite confirmation");
        t = scene_save_as_target(db, "level", current);
        check(t.exists && t.isCurrent, "save-as onto the scene's own file is not an overwrite of another scene");

        library.set_root(ASSETS_ROOT);
        fs::remove_all(tmp);
    }

    fs::remove_all(root);
    std::printf("%s (%d failure%s)\n", failures ? "FAILED" : "ALL PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
