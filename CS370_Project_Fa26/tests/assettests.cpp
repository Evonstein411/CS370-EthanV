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

    fs::remove_all(root);
    std::printf("%s (%d failure%s)\n", failures ? "FAILED" : "ALL PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
