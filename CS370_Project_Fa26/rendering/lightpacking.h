#ifndef CS370_FA26_LIGHTPACKING_H
#define CS370_FA26_LIGHTPACKING_H

#include <vector>
#include "../common/GLFWutils.h"
#include "lightlimits.h"
#include "../common/vmath.h"

struct Scene;
struct SceneNode;
struct LightComponent;

// One entry of the shaders' LightBuffer uniform block (std140, 112 bytes).
// type uses the shader codes 1 directional, 2 point, 3 spot; shadowIndex is -1 or a shadow slot.
struct LightUniform {
    GLint type;
    GLint shadowIndex;
    GLfloat pad1[2];
    vmath::vec4 ambient;
    vmath::vec4 diffuse;
    vmath::vec4 specular;
    vmath::vec4 position;
    vmath::vec4 direction;
    GLfloat spotCutoff;
    GLfloat spotExponent;
    GLfloat pad2[2];
};
static_assert(sizeof(LightUniform) == 112, "LightUniform must match the std140 layout in the shaders");
static_assert(MAX_LIGHTS * sizeof(LightUniform) <= 16384, "LightBuffer must fit the GL minimum UBO size");

struct ShadowCaster {
    int lightIndex = -1;            // index into PackedLights::lights
    const SceneNode* node = nullptr;
    vmath::mat4 lightProj;
    vmath::mat4 lightView;
    vmath::mat4 lightSpace;         // lightProj * lightView
    // point lights: omnidirectional depth cubemap, one view per face (+X,-X,+Y,-Y,+Z,-Z)
    bool cube = false;
    vmath::vec3 position = vmath::vec3(0.0f, 0.0f, 0.0f);
    float farPlane = 0.0f;
    vmath::mat4 faceViews[6];
};

// The GL cubemap face views from pos (90 degree faces, the usual up vectors), in the
// GL_TEXTURE_CUBE_MAP_POSITIVE_X + i order.
void cube_face_views(const vmath::vec3& pos, vmath::mat4 out[6]);

struct PackedLights {
    std::vector<LightUniform> lights;     // at most MAX_LIGHTS
    std::vector<ShadowCaster> shadows;    // at most MAX_SHADOW_LIGHTS
    int enabledCount = 0;                 // enabled lights in the scene, may exceed MAX_LIGHTS
    bool overCap() const { return enabledCount > MAX_LIGHTS; }
};

// Pure CPU: walks nodes enabled in the hierarchy in scene order, takes the first MAX_LIGHTS
// enabled LightComponents, and gives shadow slots to the first MAX_SHADOW_LIGHTS lights (any
// type) that have castShadows on. No GL calls, so it is covered by headless tests.
PackedLights pack_lights(const Scene& scene);
LightUniform pack_light(const LightComponent& light, const vmath::mat4& world);
vmath::vec3 node_forward(const vmath::mat4& world);   // world-space -Z axis, normalized

#endif // CS370_FA26_LIGHTPACKING_H
