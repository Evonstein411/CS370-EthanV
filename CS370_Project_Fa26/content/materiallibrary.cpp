#include "materiallibrary.h"
#include "assetpaths.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>

namespace fs = std::filesystem;

MaterialLibrary& MaterialLibrary::instance() {
    static MaterialLibrary library;
    return library;
}

MaterialLibrary::MaterialLibrary() : root(ASSETS_ROOT) {}

void MaterialLibrary::set_root(const std::string& newRoot) {
    root = newRoot;
    clear();
}

std::string MaterialLibrary::to_relative(const std::string& path) const {
    const std::string generic = fs::path(path).lexically_normal().generic_string();
    const std::string rootGeneric = fs::path(root).lexically_normal().generic_string();
    if (generic.rfind(rootGeneric + "/", 0) == 0) return generic.substr(rootGeneric.size() + 1);
    return generic;
}

std::string MaterialLibrary::to_full(const std::string& relativePath) const {
    return (fs::path(root) / relativePath).generic_string();
}

std::shared_ptr<Material> MaterialLibrary::get(const std::string& path) {
    if (path.empty()) return nullptr;
    const std::string rel = to_relative(path);
    if (const auto it = cache.find(rel); it != cache.end()) return it->second;

    auto mat = std::make_shared<Material>();
    if (!mat->data.load(to_full(rel))) {
        fprintf(stderr, "Material not found: %s\n", rel.c_str());
        return nullptr;
    }
    mat->relativePath = rel;
    cache[rel] = mat;
    return mat;
}

std::shared_ptr<Material> MaterialLibrary::get_default() {
    if (auto m = get(DEFAULT_MATERIAL)) return m;
    if (!fallback) {
        fallback = std::make_shared<Material>();
        fallback->data.name = "built-in default";
    }
    return fallback;
}

std::shared_ptr<Material> MaterialLibrary::create(const std::string& relativePath, const MaterialAsset& data) {
    const std::string rel = to_relative(relativePath);
    std::error_code ec;
    fs::create_directories(fs::path(to_full(rel)).parent_path(), ec);
    auto mat = std::make_shared<Material>();
    mat->data = data;
    mat->relativePath = rel;
    if (!save(*mat)) return nullptr;
    cache[rel] = mat;
    return mat;
}

bool MaterialLibrary::save(const Material& material) const {
    if (material.relativePath.empty()) return false;   // built-in fallback has no file
    return material.data.save(to_full(material.relativePath));
}

bool MaterialLibrary::reload(Material& material) {
    if (material.relativePath.empty() || !material.data.load(to_full(material.relativePath))) return false;
    material.mark_changed();
    return true;
}

std::vector<std::string> MaterialLibrary::list_material_files() const {
    std::vector<std::string> out;
    std::error_code ec;
    if (!fs::is_directory(root, ec)) return out;
    for (auto it = fs::recursive_directory_iterator(root, ec); it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (ec) break;
        if (it->is_regular_file() && it->path().extension() == ".dfmat")
            out.push_back(fs::relative(it->path(), root, ec).generic_string());
    }
    std::sort(out.begin(), out.end());
    return out;
}
