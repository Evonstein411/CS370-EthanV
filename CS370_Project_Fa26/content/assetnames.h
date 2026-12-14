#ifndef CS370_FA26_ASSETNAMES_H
#define CS370_FA26_ASSETNAMES_H

#include <filesystem>
#include <map>
#include <string>
#include <vector>

// Short names for asset paths in pickers: "materials/stone/brick.dfmat" -> "brick".
// Camera images ("camera:<node>") read "camera: <node>". Header-only so nodes and tests can use it.
inline std::string asset_display_name(const std::string& path) {
    static const std::string CAMERA_PREFIX = "camera:";
    if (path.rfind(CAMERA_PREFIX, 0) == 0) return "camera: " + path.substr(CAMERA_PREFIX.size());
    const std::string stem = std::filesystem::path(path).stem().string();
    return stem.empty() ? path : stem;
}

// Display names for a list of paths; names that would collide get their folder: "brick (stone)".
inline std::vector<std::string> asset_display_names(const std::vector<std::string>& paths) {
    std::vector<std::string> names;
    names.reserve(paths.size());
    std::map<std::string, int> uses;
    for (const std::string& p : paths) {
        names.push_back(asset_display_name(p));
        ++uses[names.back()];
    }
    for (size_t i = 0; i < paths.size(); ++i) {
        if (uses[names[i]] < 2) continue;
        const std::string folder = std::filesystem::path(paths[i]).parent_path().filename().string();
        if (!folder.empty()) names[i] += " (" + folder + ")";
    }
    return names;
}

#endif // CS370_FA26_ASSETNAMES_H
