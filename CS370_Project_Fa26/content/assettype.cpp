#include "assettype.h"

#include <algorithm>
#include <cctype>

const std::vector<AssetTypeInfo>& asset_type_table() {
    static const std::vector<AssetTypeInfo> TABLE = {
        { AssetType::Folder,   "Folder",   {},                        "DIR", vmath::vec4(0.62f, 0.50f, 0.30f, 1.0f), "Open",   "",          AssetCreate::None,   "" },
        { AssetType::Scene,    "Scene",    {".df"},                   "SCN", vmath::vec4(0.30f, 0.55f, 0.75f, 1.0f), "Open",   "scenes",    AssetCreate::New,    "New Scene" },
        { AssetType::Mesh,     "Mesh",     {".obj"},                  "OBJ", vmath::vec4(0.45f, 0.65f, 0.35f, 1.0f), "Add",    "meshes",    AssetCreate::Import, "Import Mesh" },
        { AssetType::Texture,  "Texture",  {".png", ".jpg", ".jpeg"}, "TEX", vmath::vec4(0.75f, 0.40f, 0.55f, 1.0f), "Assign", "textures",  AssetCreate::Import, "Import Texture" },
        { AssetType::Material, "Material", {".dfmat"},                "MAT", vmath::vec4(0.85f, 0.60f, 0.20f, 1.0f), "Edit",   "materials", AssetCreate::New,    "New Material" },
        { AssetType::Unknown,  "File",     {},                        "?",   vmath::vec4(0.40f, 0.40f, 0.40f, 1.0f), "",       "",          AssetCreate::None,   "" },
    };
    return TABLE;
}

const AssetTypeInfo& asset_type_info(AssetType type) {
    for (const auto& info : asset_type_table())
        if (info.type == type) return info;
    return asset_type_table().back();
}

const AssetTypeInfo* asset_type_for_folder(const std::string& relativeFolder) {
    const std::string top = relativeFolder.substr(0, relativeFolder.find('/'));
    if (top.empty()) return nullptr;
    for (const auto& info : asset_type_table())
        if (*info.folder && top == info.folder) return &info;
    return nullptr;
}

AssetType asset_type_for_extension(const std::string& extension) {
    std::string ext = extension;
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return std::tolower(c); });
    if (!ext.empty() && ext[0] != '.') ext.insert(ext.begin(), '.');
    for (const auto& info : asset_type_table())
        for (const auto& e : info.extensions)
            if (e == ext) return info.type;
    return AssetType::Unknown;
}
