#ifndef CS370_FA26_MATERIALLIBRARY_H
#define CS370_FA26_MATERIALLIBRARY_H

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
#include "materialasset.h"

// A shared material: one instance per .dfmat file, referenced by every mesh that uses it.
// Editing data and calling mark_changed() updates every user (the renderer re-uploads on revision).
struct Material {
    MaterialAsset data;
    std::string relativePath;   // "materials/gold.dfmat"; empty for the built-in fallback
    unsigned revision = 0;

    void mark_changed() { ++revision; }
};

// Loads .dfmat files on first use and caches them by path relative to the assets folder.
// File system only (no GL), so it can be tested headless.
class MaterialLibrary {
public:
    static MaterialLibrary& instance();

    static constexpr const char* DEFAULT_MATERIAL = "materials/default.dfmat";

    void set_root(const std::string& newRoot);   // assets folder; clears the cache
    const std::string& get_root() const { return root; }

    std::shared_ptr<Material> get(const std::string& path);   // relative or root-prefixed; nullptr if unreadable
    std::shared_ptr<Material> get_default();                  // default.dfmat, or a built-in grey Phong
    std::shared_ptr<Material> create(const std::string& relativePath, const MaterialAsset& data);   // writes + caches
    bool save(const Material& material) const;
    bool reload(Material& material);

    std::string to_relative(const std::string& path) const;
    std::string to_full(const std::string& relativePath) const;
    std::vector<std::string> list_material_files() const;   // relative paths of every .dfmat under root
    size_t cached_count() const { return cache.size(); }
    bool is_cached(const std::string& path) const { return cache.count(to_relative(path)) > 0; }
    std::vector<std::shared_ptr<Material>> cached_materials() const;

    // After a file rename: the cached instance (if any) moves to the new key and path, so every
    // mesh holding it follows. Returns it, or nullptr when it was not loaded.
    std::shared_ptr<Material> rename_entry(const std::string& oldPath, const std::string& newPath);
    void forget(const std::string& path);   // drop from the cache (file deleted); holders keep their copy
    // Texture paths (layers and normal map) equal to oldPath become newPath in cached materials
    // (saved, marked changed) and, with includeFiles, in .dfmat files that are not loaded.
    // Also used for "camera:<node>" layer paths when a camera node is renamed. Returns materials changed.
    int replace_texture_reference(const std::string& oldPath, const std::string& newPath, bool includeFiles);
    void clear() { cache.clear(); fallback.reset(); }

private:
    MaterialLibrary();
    std::string root;
    std::unordered_map<std::string, std::shared_ptr<Material>> cache;
    std::shared_ptr<Material> fallback;
};

#endif // CS370_FA26_MATERIALLIBRARY_H
