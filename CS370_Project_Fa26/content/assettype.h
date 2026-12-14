#ifndef CS370_FA26_ASSETTYPE_H
#define CS370_FA26_ASSETTYPE_H

#include <string>
#include <vector>
#include "../common/vmath.h"

enum class AssetType { Folder, Scene, Mesh, Texture, Material, Unknown };

// How the content drawer's "+" tile makes a new asset of a type, in that type's home folder.
//   New:    EditorController::create_asset writes a fresh file (its handler table has the code)
//   Import: the editor's import flow (a file browser that copies a file in)
enum class AssetCreate { None, New, Import };

// One row per asset type. Adding a type = one row here (plus its behavior row in
// EditorController's asset handler table). Tag/color/action label are how editors present it.
struct AssetTypeInfo {
    AssetType type;
    const char* name;                       // "Mesh"
    std::vector<std::string> extensions;    // lowercase, with dot
    const char* tag;                        // short icon text on the tile
    vmath::vec4 tileColor;                  // icon color in the content drawer
    const char* actionLabel;                // label of the drawer's primary action button
    const char* folder;                     // home folder under assets ("meshes"), "" = none
    AssetCreate create;                     // what the "+" tile in the home folder does
    const char* createLabel;                // caption of that tile ("New Scene")
};

const std::vector<AssetTypeInfo>& asset_type_table();
const AssetTypeInfo& asset_type_info(AssetType type);
AssetType asset_type_for_extension(const std::string& extension);   // case-insensitive, Unknown if none
// The type whose home folder contains relativeFolder ("materials/stone" -> Material); nullptr if none.
const AssetTypeInfo* asset_type_for_folder(const std::string& relativeFolder);

#endif // CS370_FA26_ASSETTYPE_H
