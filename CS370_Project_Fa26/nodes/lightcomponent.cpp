#include "lightcomponent.h"

#include <algorithm>
#include <iostream>

const std::vector<std::string>& light_kind_names() {
    static const std::vector<std::string> NAMES = {"Directional", "Point", "Spot"};
    return NAMES;
}

void LightComponent::write(std::ostream& out) const {
    out << "kind " << light_kind_names()[static_cast<size_t>(kind)] << "\n";
    out << "color " << color[0] << " " << color[1] << " " << color[2] << " " << color[3] << "\n";
    out << "intensity " << intensity << "\n";
    out << "ambient " << ambient << "\n";
    out << "specular " << specular << "\n";
    out << "enabled " << (enabled ? 1 : 0) << "\n";
    out << "castShadows " << (castShadows ? 1 : 0) << "\n";
    out << "spotCutoff " << spotCutoff << "\n";
    out << "spotExponent " << spotExponent << "\n";
}

bool LightComponent::read_field(const std::string& key, std::istream& iss) {
    if (key == "kind") {
        std::string name;
        iss >> name;
        const auto& names = light_kind_names();
        const auto it = std::find(names.begin(), names.end(), name);
        if (it != names.end()) kind = static_cast<LightKind>(it - names.begin());
        return true;
    }
    if (key == "color") { iss >> color[0] >> color[1] >> color[2] >> color[3]; return true; }
    if (key == "intensity") { iss >> intensity; return true; }
    if (key == "ambient") { iss >> ambient; return true; }
    if (key == "specular") { iss >> specular; return true; }
    if (key == "enabled") { int v = 1; iss >> v; enabled = v != 0; return true; }
    if (key == "castShadows") { int v = 0; iss >> v; castShadows = v != 0; return true; }
    if (key == "spotCutoff") { iss >> spotCutoff; return true; }
    if (key == "spotExponent") { iss >> spotExponent; return true; }
    return false;
}

void LightComponent::collect_properties(std::vector<Property>& out) {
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

    out.push_back({"Type", PropertyType::Enum,
                   [this](void* p) { *static_cast<int*>(p) = static_cast<int>(kind); },
                   [this](const void* p) { kind = static_cast<LightKind>(std::clamp(*static_cast<const int*>(p), 0, 2)); },
                   0.0f, 0.0f, light_kind_names()});
    out.push_back(boolProp("Light on", &enabled));
    Property shadows = boolProp("  shadows", &castShadows);
    shadows.visibleIf = [this] { return supports_shadows(); };
    out.push_back(shadows);
    out.push_back({"Color", PropertyType::Color,
                   [this](void* p) { *static_cast<vmath::vec4*>(p) = color; },
                   [this](const void* p) { color = *static_cast<const vmath::vec4*>(p); }});
    out.push_back(floatProp("Intensity", &intensity, 0.0f, 100.0f));
    out.push_back(floatProp("  ambient", &ambient, 0.0f, 1.0f));
    out.push_back(floatProp("  specular", &specular, 0.0f, 10.0f));


    Property cutoff = floatProp("Spot cutoff", &spotCutoff, 1.0f, 89.0f);
    cutoff.visibleIf = [this] { return kind == LightKind::Spot; };
    out.push_back(cutoff);
    Property exponent = floatProp("  falloff", &spotExponent, 0.0f, 128.0f);
    exponent.visibleIf = [this] { return kind == LightKind::Spot; };
    out.push_back(exponent);
}
