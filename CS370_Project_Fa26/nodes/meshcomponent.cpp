#include "meshcomponent.h"

#include <iostream>
#include <string>

#include "rendering/geometry.h"
#include "../rendering/textures.h"


void MeshComponent::write(std::ostream& out) const {
    std::string meshName = "none";
    if (mesh != static_cast<GLuint>(-1) && mesh < meshNames.size())
        meshName = meshNames[mesh];
    out << "mesh " << meshName << "\n";

    out << "drawMode " << static_cast<int>(appearance.mode) << "\n";

    switch (appearance.mode) {
        case DrawMode::SolidColor:
            out << "color "
                << appearance.color[0] << " "
                << appearance.color[1] << " "
                << appearance.color[2] << " "
                << appearance.color[3] << "\n";
            break;

        case DrawMode::Material:
            out << "ambient "
                << appearance.material.ambient[0] << " "
                << appearance.material.ambient[1] << " "
                << appearance.material.ambient[2] << " "
                << appearance.material.ambient[3] << "\n";
            out << "diffuse "
                << appearance.material.diffuse[0] << " "
                << appearance.material.diffuse[1] << " "
                << appearance.material.diffuse[2] << " "
                << appearance.material.diffuse[3] << "\n";
            out << "specular "
                << appearance.material.specular[0] << " "
                << appearance.material.specular[1] << " "
                << appearance.material.specular[2] << " "
                << appearance.material.specular[3] << "\n";
            out << "shininess " << appearance.material.shininess << "\n";
            break;

        case DrawMode::Texture:
            out << "texture " << appearance.textureName << "\n";
            break;

        default:
            break;
    }
}

bool MeshComponent::read_field(const std::string& key, std::istream& iss) {
    if (key == "mesh") {
        std::string meshName;
        iss >> meshName;
        if (const int idx = find_mesh(meshName); idx >= 0)
            mesh = static_cast<GLuint>(idx);
        return true;
    }

    if (key == "drawMode") {
        int m = 0;
        iss >> m;
        appearance.mode = static_cast<DrawMode>(m);
        return true;
    }

    if (key == "color") {
        iss >> appearance.color[0] >> appearance.color[1]
            >> appearance.color[2] >> appearance.color[3];
        return true;
    }

    if (key == "ambient") {
        iss >> appearance.material.ambient[0] >> appearance.material.ambient[1]
            >> appearance.material.ambient[2] >> appearance.material.ambient[3];
        return true;
    }
    if (key == "diffuse") {
        iss >> appearance.material.diffuse[0] >> appearance.material.diffuse[1]
            >> appearance.material.diffuse[2] >> appearance.material.diffuse[3];
        return true;
    }
    if (key == "specular") {
        iss >> appearance.material.specular[0] >> appearance.material.specular[1]
            >> appearance.material.specular[2] >> appearance.material.specular[3];
        return true;
    }
    if (key == "shininess") {
        iss >> appearance.material.shininess;
        return true;
    }

    if (key == "texture") {
        iss >> appearance.textureName;
        return true;
    }

    return false;
}

void MeshComponent::on_loaded() {
    if (appearance.mode == DrawMode::Texture && !appearance.textureName.empty()) {
        const int idx = find_texture(appearance.textureName);
        appearance.texture = (idx >= 0) ? TextureIDs[idx] : TextureIDs[0];
    }
    appearance.build(mesh);
}

void MeshComponent::collect_properties(std::vector<Property>& out) {
    // Mesh
    out.push_back({
        "Mesh",
        PropertyType::Enum,
        [this](void* p) {
            *static_cast<int*>(p) = (mesh == static_cast<GLuint>(-1)) ? 0 : static_cast<int>(mesh);
        },
        [this](const void* p) {
            mesh = static_cast<GLuint>(*static_cast<const int*>(p));
            on_loaded();
        },
        0.0f, 0.0f,
        meshNames
    });

    // Draw Mode
    out.push_back({
        "Draw Mode",
        PropertyType::Enum,
        [this](void* p) {
            *static_cast<int*>(p) = static_cast<int>(appearance.mode);
        },
        [this](const void* p) {
            appearance.mode = static_cast<DrawMode>(*static_cast<const int*>(p));
            appearance.build(mesh);
        },
        0.0f, 0.0f,
        {"None", "Solid Color", "Material", "Texture"}
    });

    // Solid Color
    out.push_back({
        "Color",
        PropertyType::Color,
        [this](void* p) {
            *static_cast<vmath::vec4*>(p) = appearance.color;
        },
        [this](const void* p) {
            appearance.color = *static_cast<const vmath::vec4*>(p);
            if (appearance.mode == DrawMode::SolidColor)
                appearance.build(mesh);
        }
    });

    // Texture name
    out.push_back({
        "Texture",
        PropertyType::String,
        [this](void* p) {
            *static_cast<std::string*>(p) = appearance.textureName;
        },
        [this](const void* p) {
            appearance.textureName = *static_cast<const std::string*>(p);
            if (appearance.mode == DrawMode::Texture)
                on_loaded();
        }
    });

    // Material fields (optional — add if you want them editable now)
    out.push_back({
        "Ambient",
        PropertyType::Color,
        [this](void* p) { *static_cast<vmath::vec4*>(p) = appearance.material.ambient; },
        [this](const void* p) {
            appearance.material.ambient = *static_cast<const vmath::vec4*>(p);
            if (appearance.mode == DrawMode::Material)
                appearance.build(mesh);
        }
    });

    out.push_back({
        "Diffuse",
        PropertyType::Color,
        [this](void* p) { *static_cast<vmath::vec4*>(p) = appearance.material.diffuse; },
        [this](const void* p) {
            appearance.material.diffuse = *static_cast<const vmath::vec4*>(p);
            if (appearance.mode == DrawMode::Material)
                appearance.build(mesh);
        }
    });

    out.push_back({
        "Specular",
        PropertyType::Color,
        [this](void* p) { *static_cast<vmath::vec4*>(p) = appearance.material.specular; },
        [this](const void* p) {
            appearance.material.specular = *static_cast<const vmath::vec4*>(p);
            if (appearance.mode == DrawMode::Material)
                appearance.build(mesh);
        }
    });

    out.push_back({
        "Shininess",
        PropertyType::Float,
        [this](void* p) { *static_cast<float*>(p) = appearance.material.shininess; },
        [this](const void* p) {
            appearance.material.shininess = *static_cast<const float*>(p);
            if (appearance.mode == DrawMode::Material)
                appearance.build(mesh);
        },
        1.0f, 128.0f
    });
}