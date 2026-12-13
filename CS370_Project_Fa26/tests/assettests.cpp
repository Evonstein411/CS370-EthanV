// Headless checks for the asset layer: extension -> type mapping, folder scan, .dfmat round trip.
// Build: configure with -DDESERTFOX_BUILD_TESTS=ON, then build the DesertFoxAssetTests target.

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "../content/assetdatabase.h"
#include "../content/materialasset.h"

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
    m.textures = {"brick", "carpet"};
    m.extraFields = {{"wrap", "repeat mirrored"}};
    const std::string matPath = (root / "materials" / "roundtrip.dfmat").string();
    check(m.save(matPath), "save .dfmat");
    MaterialAsset back;
    check(back.load(matPath), "load .dfmat");
    check(back.name == m.name && back.mode == m.mode && same(back.color, m.color) &&
          same(back.diffuse, m.diffuse) && back.shininess == m.shininess, "fields round trip");
    check(back.textures == m.textures, "texture slots round trip in order");
    check(back.extraFields.size() == 1 && back.extraFields[0].first == "wrap" &&
          back.extraFields[0].second == "repeat mirrored", "unknown keys preserved");
    std::istringstream bad("NOT_A_MATERIAL\n");
    check(!MaterialAsset{}.read_from(bad), "rejects a file without the header");

    db.scan();
    check(db.find("materials/roundtrip.dfmat") != nullptr, "rescan picks up the new material");

    fs::remove_all(root);
    std::printf("%s (%d failure%s)\n", failures ? "FAILED" : "ALL PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
