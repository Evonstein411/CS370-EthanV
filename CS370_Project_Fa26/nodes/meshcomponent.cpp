#include "../content/assetnames.h"
#include "meshcomponent.h"

#include <iostream>
#include <string>

#include "rendering/geometry.h"


void MeshComponent::write(std::ostream& out) const {
    std::string meshName = "none";
    if (mesh != NO_MESH && mesh < meshNames.size())
        meshName = meshNames[mesh];
    out << "mesh " << meshName << "\n";
    if (material && !material->relativePath.empty())
        out << "material " << material->relativePath << "\n";
}

bool MeshComponent::read_field(const std::string& key, std::istream& iss) {
    if (key == "mesh") {
        std::string meshName;
        iss >> meshName;
        const int idx = find_mesh(meshName);
        mesh = idx >= 0 ? static_cast<GLuint>(idx) : NO_MESH;
        return true;
    }
    if (key == "material") {
        std::string path;
        std::getline(iss >> std::ws, path);
        while (!path.empty() && (path.back() == '\r' || path.back() == ' ')) path.pop_back();
        material = MaterialLibrary::instance().get(path);
        return true;
    }
    return false;
}

void MeshComponent::on_loaded() {
    if (!material)
        material = MaterialLibrary::instance().get_default();
}

void MeshComponent::set_material(std::shared_ptr<Material> newMaterial) {
    material = newMaterial ? std::move(newMaterial) : MaterialLibrary::instance().get_default();
}

void MeshComponent::collect_properties(std::vector<Property>& out) {
    // Mesh: "None" first so an empty component shows as such
    std::vector<std::string> meshChoices = {"None"};
    meshChoices.insert(meshChoices.end(), meshNames.begin(), meshNames.end());
    out.push_back({
        "Mesh", PropertyType::Enum,
        [this](void* p) { *static_cast<int*>(p) = (mesh == NO_MESH) ? 0 : static_cast<int>(mesh) + 1; },
        [this](const void* p) {
            const int idx = *static_cast<const int*>(p);
            mesh = idx <= 0 ? NO_MESH : static_cast<GLuint>(idx - 1);
        },
        0.0f, 0.0f, meshChoices
    });
    out.back().addAsset = AssetType::Mesh;

    // Material: any .dfmat under the assets folder
    const std::vector<std::string> files = MaterialLibrary::instance().list_material_files();
    out.push_back({
        "Material", PropertyType::Enum,
        [this, files](void* p) {
            int idx = 0;
            for (size_t i = 0; i < files.size(); ++i)
                if (material && files[i] == material->relativePath) idx = static_cast<int>(i);
            *static_cast<int*>(p) = idx;
        },
        [this, files](const void* p) {
            const int idx = *static_cast<const int*>(p);
            if (idx >= 0 && idx < static_cast<int>(files.size()))
                set_material(MaterialLibrary::instance().get(files[static_cast<size_t>(idx)]));
        },
        0.0f, 0.0f, asset_display_names(files)   // short names; the paths stay in enumValues
    });
    out.back().enumValues = files;
    out.back().addAsset = AssetType::Material;
}
