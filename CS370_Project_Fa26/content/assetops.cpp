#include "assetops.h"

#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

namespace fs = std::filesystem;

std::string validate_asset_name(const std::string& name) {
    if (name.empty()) return "The name can't be empty.";
    if (name.size() > 64) return "The name is too long (64 characters at most).";
    if (name.front() == ' ' || name.back() == ' ') return "The name can't start or end with a space.";
    if (name.front() == '.' || name.back() == '.') return "The name can't start or end with a dot.";
    for (unsigned char c : name)
        if (!(std::isalnum(c) || c == ' ' || c == '_' || c == '-' || c == '.'))
            return std::string("The name can't contain '") + static_cast<char>(c) + "'.";
    return {};
}

bool is_protected_asset(const std::string& relativePath, std::string* why) {
    if (relativePath == MaterialLibrary::DEFAULT_MATERIAL) {
        if (why) *why = "default.dfmat is the fallback material and can't be deleted or renamed.";
        return true;
    }
    return false;
}

int rewrite_scene_references(const AssetDatabase& db, const std::string& key, const std::string& oldValue,
                             const std::string& newValue) {
    int changedFiles = 0;
    for (const AssetEntry* e : db.all_of_type(AssetType::Scene)) {
        std::ifstream in(e->path);
        if (!in) continue;
        std::ostringstream out;
        bool changed = false;
        for (std::string line; std::getline(in, line);) {
            const size_t start = line.find_first_not_of(' ');
            if (start != std::string::npos && line.compare(start, key.size() + 1, key + " ") == 0) {
                std::string value = line.substr(start + key.size() + 1);
                while (!value.empty() && (value.back() == '\r' || value.back() == ' ')) value.pop_back();
                if (value == oldValue) {
                    line = line.substr(0, start) + key + " " + newValue;
                    changed = true;
                }
            }
            out << line << "\n";
        }
        in.close();
        if (!changed) continue;
        std::ofstream(e->path, std::ios::trunc) << out.str();
        ++changedFiles;
    }
    return changedFiles;
}

AssetOpResult rename_asset(AssetDatabase& db, const std::string& relativePath, const std::string& newName) {
    AssetOpResult r;
    r.oldRelativePath = relativePath;
    const AssetEntry* e = db.find(relativePath);
    if (!e) { r.error = "The asset no longer exists."; return r; }
    r.type = e->type;
    if (e->type == AssetType::Folder) { r.error = "Folders can't be renamed here."; return r; }
    if (std::string why; is_protected_asset(relativePath, &why)) { r.error = why; return r; }
    if (std::string why = validate_asset_name(newName); !why.empty()) { r.error = why; return r; }

    const std::string extension = fs::path(relativePath).extension().string();
    const std::string folder = AssetDatabase::parent_folder(relativePath);
    const std::string newRel = (folder.empty() ? std::string() : folder + "/") + newName + extension;
    r.newRelativePath = newRel;
    if (newRel == relativePath) { r.ok = true; return r; }   // unchanged

    const fs::path from = fs::path(db.get_root()) / relativePath;
    const fs::path to = fs::path(db.get_root()) / newRel;
    std::error_code ec;
    if (fs::exists(to, ec)) { r.error = "\"" + newName + extension + "\" already exists."; return r; }
    fs::rename(from, to, ec);
    if (ec) { r.error = "Could not rename the file: " + ec.message(); return r; }

    const std::string oldStem = fs::path(relativePath).stem().string();
    MaterialLibrary& library = MaterialLibrary::instance();
    db.scan();
    switch (r.type) {
        case AssetType::Material: {
            if (auto m = library.rename_entry(relativePath, newRel)) {
                m->data.name = newName;
                library.save(*m);
                m->mark_changed();
            } else {
                MaterialAsset data;
                if (data.load(to.string())) { data.name = newName; data.save(to.string()); }
            }
            r.filesRewritten = rewrite_scene_references(db, "material", relativePath, newRel);
            break;
        }
        case AssetType::Texture:
            r.filesRewritten = library.replace_texture_reference(relativePath, newRel, true);
            break;
        case AssetType::Mesh:
            r.filesRewritten = rewrite_scene_references(db, "mesh", oldStem, newName);
            break;
        default:
            break;
    }
    r.ok = true;
    return r;
}

AssetOpResult delete_asset(AssetDatabase& db, const std::string& relativePath) {
    AssetOpResult r;
    r.oldRelativePath = relativePath;
    const AssetEntry* e = db.find(relativePath);
    if (!e) { r.error = "The asset no longer exists."; return r; }
    r.type = e->type;
    if (e->type == AssetType::Folder) { r.error = "Folders can't be deleted here."; return r; }
    if (std::string why; is_protected_asset(relativePath, &why)) { r.error = why; return r; }
    std::error_code ec;
    fs::remove(fs::path(db.get_root()) / relativePath, ec);
    if (ec) { r.error = "Could not delete the file: " + ec.message(); return r; }
    if (r.type == AssetType::Material) MaterialLibrary::instance().forget(relativePath);
    db.scan();
    r.ok = true;
    return r;
}

SaveAsTarget scene_save_as_target(const AssetDatabase& db, const std::string& name, const std::string& currentPath) {
    SaveAsTarget t;
    t.error = validate_asset_name(name);
    if (!t.error.empty()) return t;
    const fs::path p = fs::path(db.get_root()) / "scenes" / (name + ".df");
    t.path = p.generic_string();
    std::error_code ec;
    t.exists = fs::exists(p, ec);
    if (t.exists && !currentPath.empty() && fs::exists(currentPath, ec))
        t.isCurrent = fs::equivalent(p, currentPath, ec);
    return t;
}
