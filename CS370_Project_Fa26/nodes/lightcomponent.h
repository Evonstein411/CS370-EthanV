#ifndef CS370_FA26_LIGHTNODE_H
#define CS370_FA26_LIGHTNODE_H

#include <iosfwd>
#include <string>
#include <vector>
#include "component.h"
#include "../common/vmath.h"

enum class LightKind { Directional, Point, Spot };

const std::vector<std::string>& light_kind_names();   // "Directional", "Point", "Spot"

// A light in the scene. Position comes from the node's world position (point, spot) and
// direction from the node's forward axis, -Z in node space (directional, spot).
// The renderer gathers enabled lights from the scene every frame (rendering/lightpacking).
struct LightComponent : Component {
    LightKind kind = LightKind::Point;
    vmath::vec4 color{1.0f, 1.0f, 1.0f, 1.0f};
    float intensity = 1.0f;       // scales diffuse and specular
    float ambient = 0.0f;         // ambient = color * ambient
    float specular = 1.0f;        // specular = color * intensity * specular
    bool enabled = true;
    bool castShadows = false;     // directional/spot: 2D shadow map; point: depth cubemap
    float spotCutoff = 30.0f;     // degrees, half angle of the cone
    float spotExponent = 8.0f;    // falloff toward the cone edge

    const char* get_type_name() const override { return "Light"; }
    void collect_properties(std::vector<Property>& out) override;
    void write(std::ostream& out) const override;
    bool read_field(const std::string& key, std::istream& iss) override;
    void on_loaded() override {}

    bool supports_shadows() const { return true; }   // every kind (point lights via cubemaps)
};

#endif //CS370_FA26_LIGHTNODE_H
