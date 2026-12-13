#ifndef CS370_FA26_ASSETTYPE_H
#define CS370_FA26_ASSETTYPE_H

#include <string>
#include <vector>
#include "../common/vmath.h"

enum class AssetType { Folder, Scene, Mesh, Texture, Material, Unknown };

// One row per asset type. Adding a type = one row here (plus its behavior row in
// EditorController's asset handler table). Tag/color/action label are how editors present it.
struct AssetTypeInfo {
    AssetType type;
    const char* name;                       // "Mesh"
    std::vector<std::string> extensions;    // lowercase, with dot
    const char* tag;                        // short icon text on the tile
    vmath::vec4 tileColor;                  // icon color in the content drawer
    const char* actionLabel;                // label of the drawer's primary action button
};

const std::vector<AssetTypeInfo>& asset_type_table();
const AssetTypeInfo& asset_type_info(AssetType type);
AssetType asset_type_for_extension(const std::string& extension);   // case-insensitive, Unknown if none

#endif // CS370_FA26_ASSETTYPE_H
