#ifndef CS370_FA26_ASSETDATABASE_H
#define CS370_FA26_ASSETDATABASE_H

#include <string>
#include <vector>
#include "assettype.h"

struct AssetEntry {
    std::string name;           // file stem, or folder name
    std::string relativePath;   // from the assets root, '/' separated ("meshes/cube.obj"); "" = root
    std::string path;           // usable file system path ("../assets/meshes/cube.obj")
    AssetType type = AssetType::Unknown;
};

// Scans the assets folder (recursively) and maps files to asset types by extension.
// Pure file system code: no GL, so it can be tested headless.
class AssetDatabase {
public:
    explicit AssetDatabase(std::string root = "");

    void set_root(const std::string& newRoot);
    const std::string& get_root() const { return root; }

    void scan();   // rebuilds the index; call again to pick up new files

    // Entries directly inside a folder ("" = root): folders first, then by type, then name.
    std::vector<const AssetEntry*> list(const std::string& folder) const;
    const AssetEntry* find(const std::string& relativePath) const;
    std::vector<const AssetEntry*> all_of_type(AssetType type) const;
    size_t size() const { return entries.size(); }
    unsigned get_revision() const { return revision; }   // bumped by every scan(); views rebuild on change
    std::string to_relative(const std::string& path) const;   // file system path -> "meshes/cube.obj"

    // Folders hidden from browsing (relative to root). Fonts are engine data, not user assets.
    std::vector<std::string> hiddenFolders{"fonts"};
    bool showUnknownFiles = false;

    // A free file name inside folder: "<stem>.<ext>", then "<stem>1.<ext>", ...
    std::string unique_path(const std::string& folder, const std::string& stem, const std::string& extension) const;

    static std::string parent_folder(const std::string& relativePath);

private:
    std::string root;
    std::vector<AssetEntry> entries;
    unsigned revision = 0;

    bool is_hidden(const std::string& relativePath) const;
};

#endif // CS370_FA26_ASSETDATABASE_H
