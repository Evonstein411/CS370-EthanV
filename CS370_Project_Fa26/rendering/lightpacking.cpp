#include "lightpacking.h"

#include <cmath>
#include <sstream>
#include "../scene/scene.h"
#include "../nodes/scenenode.h"
#include "../nodes/lightcomponent.h"
#include "cameramath.h"   // ortho_projection: common/vmath ortho() has the wrong z sign

std::string shader_defines() {
    std::ostringstream out;
    out << "#define MAX_LIGHTS " << MAX_LIGHTS << "\n"
        << "#define MAX_SHADOW_LIGHTS " << MAX_SHADOW_LIGHTS << "\n";
    return out.str();
}

namespace {
    // column-major: m[col][row]
    vmath::vec4 mul(const vmath::mat4& m, const vmath::vec4& v) {
        vmath::vec4 r(0.0f);
        for (int row = 0; row < 4; ++row)
            r[row] = m[0][row] * v[0] + m[1][row] * v[1] + m[2][row] * v[2] + m[3][row] * v[3];
        return r;
    }
}

vmath::vec3 node_forward(const vmath::mat4& world) {
    const vmath::vec4 f = mul(world, vmath::vec4(0.0f, 0.0f, -1.0f, 0.0f));
    vmath::vec3 d(f[0], f[1], f[2]);
    const float len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    return len > 1e-6f ? d * (1.0f / len) : vmath::vec3(0.0f, -1.0f, 0.0f);
}

LightUniform pack_light(const LightComponent& light, const vmath::mat4& world) {
    LightUniform u{};
    u.type = static_cast<GLint>(light.kind) + 1;   // shader codes: 1 directional, 2 point, 3 spot
    u.shadowIndex = -1;
    const vmath::vec4 c(light.color[0], light.color[1], light.color[2], 1.0f);
    u.ambient = c * light.ambient;
    u.ambient[3] = 1.0f;
    u.diffuse = c * light.intensity;
    u.diffuse[3] = 1.0f;
    u.specular = c * (light.intensity * light.specular);
    u.specular[3] = 1.0f;
    const vmath::vec4 p = mul(world, vmath::vec4(0.0f, 0.0f, 0.0f, 1.0f));
    u.position = vmath::vec4(p[0], p[1], p[2], 1.0f);
    const vmath::vec3 d = node_forward(world);
    u.direction = vmath::vec4(d[0], d[1], d[2], 0.0f);
    u.spotCutoff = light.spotCutoff;
    u.spotExponent = light.spotExponent;
    return u;
}

namespace {
    vmath::vec3 up_for(const vmath::vec3& dir) {
        return std::fabs(dir[1]) > 0.99f ? vmath::vec3(0.0f, 0.0f, 1.0f) : vmath::vec3(0.0f, 1.0f, 0.0f);
    }

    ShadowCaster make_caster(const LightUniform& u) {
        ShadowCaster s;
        if (u.type == 2) {
            // point: depth cubemap around the light, linear distance up to POINT_SHADOW_FAR
            s.cube = true;
            s.position = vmath::vec3(u.position[0], u.position[1], u.position[2]);
            s.farPlane = POINT_SHADOW_FAR;
            s.lightProj = vmath::perspective(90.0f, 1.0f, POINT_SHADOW_NEAR, POINT_SHADOW_FAR);
            cube_face_views(s.position, s.faceViews);
            s.lightView = s.faceViews[0];
            s.lightSpace = s.lightProj * s.lightView;
            return s;
        }
        const vmath::vec3 dir(u.direction[0], u.direction[1], u.direction[2]);
        if (u.type == 1) {
            // directional: orthographic box around the scene origin, looking along the light
            const float extent = 40.0f;
            const vmath::vec3 eye = dir * -60.0f;
            s.lightView = vmath::lookat(eye, vmath::vec3(0.0f, 0.0f, 0.0f), up_for(dir));
            s.lightProj = ortho_projection(-extent, extent, -extent, extent, 1.0f, 150.0f);
        } else {
            // spot: perspective frustum covering the cone
            const vmath::vec3 pos(u.position[0], u.position[1], u.position[2]);
            s.lightView = vmath::lookat(pos, pos + dir, up_for(dir));
            const float fov = std::fmin(170.0f, std::fmax(10.0f, 2.0f * u.spotCutoff + 5.0f));
            s.lightProj = vmath::perspective(fov, 1.0f, 0.5f, 150.0f);
        }
        s.lightSpace = s.lightProj * s.lightView;
        return s;
    }
}

void cube_face_views(const vmath::vec3& pos, vmath::mat4 out[6]) {
    static const vmath::vec3 dirs[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    static const vmath::vec3 ups[6]  = {{0, -1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}, {0, -1, 0}, {0, -1, 0}};
    for (int i = 0; i < 6; ++i) out[i] = vmath::lookat(pos, pos + dirs[i], ups[i]);
}

PackedLights pack_lights(const Scene& scene) {
    PackedLights out;
    const_cast<Scene&>(scene).for_each_enabled([&](SceneNode* node) {
        const auto* light = node ? node->get_component<LightComponent>() : nullptr;
        if (!light || !light->enabled) return;
        ++out.enabledCount;
        if (static_cast<int>(out.lights.size()) >= MAX_LIGHTS) return;
        out.lights.push_back(pack_light(*light, node->get_world_matrix()));
        LightUniform& u = out.lights.back();
        if (light->castShadows && light->supports_shadows() &&
            static_cast<int>(out.shadows.size()) < MAX_SHADOW_LIGHTS) {
            ShadowCaster caster = make_caster(u);
            caster.lightIndex = static_cast<int>(out.lights.size()) - 1;
            caster.node = node;
            u.shadowIndex = static_cast<GLint>(out.shadows.size());
            out.shadows.push_back(caster);
        }
    });
    return out;
}
