#include "assetdatabase.h"
#include "assetpaths.h"

#include <algorithm>
#include <filesystem>

namespace fs = std::filesystem;

AssetDatabase::AssetDatabase(std::string root)
    : root(root.empty() ? std::string(ASSETS_ROOT) : std::move(root)) {}

void AssetDatabase::set_root(const std::string& newRoot) {
    root = newRoot;
    entries.clear();
}

bool AssetDatabase::is_hidden(const std::string& relativePath) const {
    for (const auto& h : hiddenFolders)
        if (relativePath == h || relativePath.rfind(h + "/", 0) == 0) return true;
    return false;
}

std::string AssetDatabase::to_relative(const std::string& path) const {
    return fs::path(path).lexically_normal().lexically_relative(fs::path(root).lexically_normal()).generic_string();
}

void AssetDatabase::scan() {
    ++revision;
    entries.clear();
    std::error_code ec;
    if (!fs::is_directory(root, ec)) return;

    for (auto it = fs::recursive_directory_iterator(root, fs::directory_options::skip_permission_denied, ec);
         it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (ec) break;
        const fs::path& p = it->path();
        const std::string rel = fs::relative(p, root, ec).generic_string();
        if (rel.empty() || p.filename().string().rfind('.', 0) == 0) {   // skip dotfiles
            if (it->is_directory()) it.disable_recursion_pending();
            continue;
        }
        if (is_hidden(rel)) {
            if (it->is_directory()) it.disable_recursion_pending();
            continue;
        }

        AssetEntry e;
        e.relativePath = rel;
        e.path = (fs::path(root) / rel).generic_string();
        if (it->is_directory()) {
            e.type = AssetType::Folder;
            e.name = p.filename().string();
        } else if (it->is_regular_file()) {
            e.type = asset_type_for_extension(p.extension().string());
            e.name = p.stem().string();
            if (e.type == AssetType::Unknown && !showUnknownFiles) continue;
        } else {
            continue;
        }
        entries.push_back(std::move(e));
    }
}

std::string AssetDatabase::parent_folder(const std::string& relativePath) {
    const size_t slash = relativePath.find_last_of('/');
    return slash == std::string::npos ? std::string() : relativePath.substr(0, slash);
}

std::vector<const AssetEntry*> AssetDatabase::list(const std::string& folder) const {
    std::vector<const AssetEntry*> out;
    for (const auto& e : entries)
        if (parent_folder(e.relativePath) == folder) out.push_back(&e);
    std::sort(out.begin(), out.end(), [](const AssetEntry* a, const AssetEntry* b) {
        if (a->type != b->type) return static_cast<int>(a->type) < static_cast<int>(b->type);
        return a->name < b->name;
    });
    return out;
}

const AssetEntry* AssetDatabase::find(const std::string& relativePath) const {
    for (const auto& e : entries)
        if (e.relativePath == relativePath) return &e;
    return nullptr;
}

std::vector<const AssetEntry*> AssetDatabase::all_of_type(AssetType type) const {
    std::vector<const AssetEntry*> out;
    for (const auto& e : entries)
        if (e.type == type) out.push_back(&e);
    return out;
}

std::string AssetDatabase::unique_path(const std::string& folder, const std::string& stem, const std::string& extension) const {
    const fs::path dir = fs::path(root) / folder;
    fs::path candidate = dir / (stem + extension);
    for (int n = 1; fs::exists(candidate); ++n)
        candidate = dir / (stem + std::to_string(n) + extension);
    return candidate.generic_string();
}
