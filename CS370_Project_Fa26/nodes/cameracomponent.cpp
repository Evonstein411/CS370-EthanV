#include "cameracomponent.h"

#include <algorithm>
#include <iostream>
#include "../scene/scene.h"
#include "scenenode.h"

const std::vector<std::string>& camera_projection_names() {
    static const std::vector<std::string> NAMES = {"Perspective", "Ortho"};
    return NAMES;
}

void CameraComponent::write(std::ostream& out) const {
    out << "projection " << camera_projection_names()[static_cast<size_t>(projection)] << "\n";
    out << "fov " << fov << "\n";
    out << "orthoSize " << orthoSize << "\n";
    out << "near " << nearPlane << "\n";
    out << "far " << farPlane << "\n";
    out << "renderToTexture " << (renderToTexture ? 1 : 0) << "\n";
    out << "target " << targetWidth << " " << targetHeight << "\n";
    out << "lit " << (lit ? 1 : 0) << "\n";
    out << "isMain " << (isMain ? 1 : 0) << "\n";
    out << "mirror " << (mirror ? 1 : 0) << "\n";
}

bool CameraComponent::read_field(const std::string& key, std::istream& iss) {
    auto readBool = [&iss](bool& field) { int v = 0; iss >> v; field = v != 0; };
    if (key == "projection") {
        std::string name;
        iss >> name;
        const auto& names = camera_projection_names();
        const auto it = std::find(names.begin(), names.end(), name);
        if (it != names.end()) projection = static_cast<CameraProjection>(it - names.begin());
        return true;
    }
    if (key == "fov") { iss >> fov; return true; }
    if (key == "orthoSize") { iss >> orthoSize; return true; }
    if (key == "near") { iss >> nearPlane; return true; }
    if (key == "far") { iss >> farPlane; return true; }
    if (key == "renderToTexture") { readBool(renderToTexture); return true; }
    if (key == "target") { iss >> targetWidth >> targetHeight; return true; }
    if (key == "lit") { readBool(lit); return true; }
    if (key == "isMain") { readBool(isMain); return true; }
    if (key == "mirror") { readBool(mirror); return true; }
    return false;
}

void CameraComponent::collect_properties(std::vector<Property>& out) {
    auto boolProp = [](const char* name, bool* field) {
        return Property{name, PropertyType::Bool,
                        [field](void* p) { *static_cast<bool*>(p) = *field; },
                        [field](const void* p) { *field = *static_cast<const bool*>(p); }};
    };
    auto floatProp = [](const char* name, float* field, float lo, float hi) {
        return Property{name, PropertyType::Float,
                        [field](void* p) { *static_cast<float*>(p) = *field; },
                        [field, lo, hi](const void* p) { *field = std::clamp(*static_cast<const float*>(p), lo, hi); },
                        lo, hi};
    };
    auto sizeProp = [](const char* name, int* field) {
        return Property{name, PropertyType::Float,
                        [field](void* p) { *static_cast<float*>(p) = static_cast<float>(*field); },
                        [field](const void* p) { *field = std::clamp(static_cast<int>(*static_cast<const float*>(p)), 16, 4096); },
                        16.0f, 4096.0f};
    };

    out.push_back(boolProp("Mirror", &mirror));
    Property proj{"Projection", PropertyType::Enum,
                  [this](void* p) { *static_cast<int*>(p) = static_cast<int>(projection); },
                  [this](const void* p) { projection = static_cast<CameraProjection>(std::clamp(*static_cast<const int*>(p), 0, 1)); },
                  0.0f, 0.0f, camera_projection_names()};
    proj.visibleIf = [this] { return !mirror; };
    out.push_back(proj);
    Property fovProp = floatProp("FOV", &fov, 1.0f, 170.0f);
    fovProp.visibleIf = [this] { return !mirror && projection == CameraProjection::Perspective; };
    out.push_back(fovProp);
    Property orthoProp = floatProp("Ortho size", &orthoSize, 0.1f, 1000.0f);
    orthoProp.visibleIf = [this] { return !mirror && projection == CameraProjection::Ortho; };
    out.push_back(orthoProp);
    Property nearProp = floatProp("Near", &nearPlane, 0.01f, 100.0f);
    nearProp.visibleIf = [this] { return !mirror; };
    out.push_back(nearProp);
    Property farProp = floatProp("  far", &farPlane, 0.1f, 10000.0f);
    farProp.visibleIf = [this] { return !mirror; };
    out.push_back(farProp);
    out.push_back(boolProp("To texture", &renderToTexture));
    Property w = sizeProp("Target W", &targetWidth);
    w.visibleIf = [this] { return renderToTexture; };
    out.push_back(w);
    Property h = sizeProp("  H", &targetHeight);
    h.visibleIf = [this] { return renderToTexture; };
    out.push_back(h);
    out.push_back(boolProp("Lit", &lit));
    out.push_back({"  main", PropertyType::Bool,
                   [this](void* p) { *static_cast<bool*>(p) = isMain; },
                   [this](const void* p) { isMain = *static_cast<const bool*>(p); claimMain = isMain; }});
}

void set_main_camera(Scene& scene, CameraComponent* camera) {
    scene.for_each([&](SceneNode* node) {
        if (!node) return;
        for (CameraComponent* c : node->get_components<CameraComponent>()) {
            c->isMain = (c == camera);
            c->claimMain = false;
        }
    });
}

void resolve_main_camera_claims(Scene& scene) {
    CameraComponent* claimant = nullptr;
    scene.for_each([&](SceneNode* node) {
        if (!node || claimant) return;
        for (CameraComponent* c : node->get_components<CameraComponent>())
            if (c->claimMain) { claimant = c; break; }
    });
    if (claimant) set_main_camera(scene, claimant);
}

SceneNode* find_camera_node(const Scene& scene, const std::string& nodeName) {
    SceneNode* found = nullptr;
    scene.for_each([&](SceneNode* node) {
        if (!found && node && node->name == nodeName && node->get_component<CameraComponent>()) found = node;
    });
    return found;
}

bool is_camera_texture_path(const std::string& path) {
    return path.rfind(CAMERA_TEXTURE_PREFIX, 0) == 0;
}

std::string camera_texture_path(const std::string& nodeName) {
    return std::string(CAMERA_TEXTURE_PREFIX) + nodeName;
}

std::string camera_name_from_path(const std::string& path) {
    return is_camera_texture_path(path) ? path.substr(std::string(CAMERA_TEXTURE_PREFIX).size()) : std::string();
}
