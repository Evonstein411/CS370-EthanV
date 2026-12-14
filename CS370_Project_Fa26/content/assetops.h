#ifndef CS370_FA26_ASSETOPS_H
#define CS370_FA26_ASSETOPS_H

#include <string>
#include "assetdatabase.h"
#include "materiallibrary.h"

// File operations on assets (rename, delete, "Save As" targets) plus the cache and reference
// updates that keep loaded data consistent. File system + AssetDatabase + MaterialLibrary only:
// no GL and no scene, so it is tested headless. EditorController adds the scene/GPU side.

// "" when name can be an asset file name (no extension), otherwise why not.
// Allowed: letters, digits, space, '_', '-', '.', 1..64 characters, no leading/trailing space or dot.
std::string validate_asset_name(const std::string& name);

struct AssetOpResult {
    bool ok = false;
    std::string error;              // for the user, when !ok
    std::string oldRelativePath;
    std::string newRelativePath;    // rename: where the file is now
    AssetType type = AssetType::Unknown;
    int filesRewritten = 0;         // other asset files whose references were updated
};

// Renames the file in place (same folder and extension) and updates references:
//   Material: cached instance re-keyed (meshes keep it), its name field, "material <path>" lines in .df files
//   Texture:  layer / normal map paths in cached materials and in .dfmat files on disk
//   Mesh:     "mesh <name>" lines in .df files
//   Scene:    nothing inside files (the editor updates the open scene's path)
// Rejects folders, invalid names and names that already exist. Rescans db.
AssetOpResult rename_asset(AssetDatabase& db, const std::string& relativePath, const std::string& newName);

// Deletes the file and forgets it in the material cache. Refuses folders and the default
// material (the fallback every mesh uses). Rescans db. Users of a material keep their instance;
// the editor reassigns them.
AssetOpResult delete_asset(AssetDatabase& db, const std::string& relativePath);
bool is_protected_asset(const std::string& relativePath, std::string* why = nullptr);

// Rewrites "key <old>" lines (any indentation) in every .df under the db root; returns files changed.
int rewrite_scene_references(const AssetDatabase& db, const std::string& key, const std::string& oldValue,
                             const std::string& newValue);

// Where "Save As <name>" writes: scenes/<name>.df under the db root.
struct SaveAsTarget {
    std::string error;          // invalid name
    std::string path;           // file system path
    bool exists = false;        // a file is already there
    bool isCurrent = false;     // ... and it is the scene's own file (no overwrite question)
};
SaveAsTarget scene_save_as_target(const AssetDatabase& db, const std::string& name, const std::string& currentPath);

#endif // CS370_FA26_ASSETOPS_H
