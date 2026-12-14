#version 400 core
// Phong material: lights and materials come from uniform buffers (one material slot per asset)
// MAX_LIGHTS, MAX_SHADOW_LIGHTS and MAX_MATERIALS are #defines injected by MaterialRenderer
// from rendering/lightlimits.h and rendering/materials.h (single source of truth).
struct LightProperties {
    int type;           // 1 directional, 2 point, 3 spot
    int shadowIndex;    // -1 or index into shadowMaps / LightSpace
    vec4 ambient;
    vec4 diffuse;
    vec4 specular;
    vec4 position;
    vec4 direction;
    float spotCutoff;
    float spotExponent;
};

struct MaterialProperties {
    vec4 ambient;
    vec4 diffuse;
    vec4 specular;
    float shininess;
};

layout (std140) uniform LightBuffer {
    LightProperties Lights[MAX_LIGHTS];
};

// one slot per material asset
layout (std140) uniform MaterialBuffer {
    MaterialProperties Materials[MAX_MATERIALS];
};

uniform int Material;
uniform int NumLights;     // lights packed from enabled LightComponents this frame

// 2D shadow maps of directional/spot lights with castShadows (depth from the light's view)
uniform sampler2D shadowMaps[MAX_SHADOW_LIGHTS];
uniform mat4 LightSpace[MAX_SHADOW_LIGHTS];

float shadow_factor(int s, vec3 P, vec3 N, vec3 L)
{
    vec4 lp = LightSpace[s] * vec4(P, 1.0);
    vec3 c = lp.xyz / lp.w * 0.5 + 0.5;
    if (c.z > 1.0 || c.x < 0.0 || c.x > 1.0 || c.y < 0.0 || c.y > 1.0) return 1.0;
    float bias = max(0.004 * (1.0 - dot(N, L)), 0.0015);
    vec2 texel = 1.0 / vec2(textureSize(shadowMaps[s], 0));
    float lit = 0.0;
    for (int x = -1; x <= 1; ++x)
        for (int y = -1; y <= 1; ++y)
            lit += (c.z - bias > texture(shadowMaps[s], c.xy + vec2(x, y) * texel).r) ? 0.0 : 1.0;
    return lit / 9.0;
}

// point lights with castShadows: depth cubemap of distance / ShadowFar (same slot index s)
uniform samplerCube shadowCubes[MAX_SHADOW_LIGHTS];
uniform float ShadowFar[MAX_SHADOW_LIGHTS];

float point_shadow_factor(int s, vec3 P, vec3 N, vec3 L, vec3 lightPos)
{
    vec3 d = P - lightPos;
    float current = length(d);
    float far = ShadowFar[s];
    if (far <= 0.0 || current >= far) return 1.0;
    float bias = max(0.08 * (1.0 - dot(N, L)), 0.03);
    float radius = 0.01 + 0.004 * current;          // PCF: center + 8 diagonal taps
    const vec3 taps[9] = vec3[](vec3(0.0), vec3(1, 1, 1), vec3(1, -1, 1), vec3(-1, -1, 1), vec3(-1, 1, 1),
                                vec3(1, 1, -1), vec3(1, -1, -1), vec3(-1, -1, -1), vec3(-1, 1, -1));
    float lit = 0.0;
    for (int i = 0; i < 9; ++i) {
        float closest = texture(shadowCubes[s], d + taps[i] * radius).r * far;
        lit += (current - bias > closest) ? 0.0 : 1.0;
    }
    return lit / 9.0;
}

in vec4 Position;
in vec3 Normal;
in vec3 View;
out vec4 fragColor;

// Phong lighting for one fragment (world space), same light model as common/Phonglighting.frag.
// baseColor scales the ambient and diffuse terms (white for plain Phong, the texture for Texture).
vec3 phong(vec3 N, vec3 V, vec3 P, vec3 baseColor)
{
    vec3 rgb = vec3(0.0);
    MaterialProperties m = Materials[Material];
    for (int i = 0; i < NumLights; i++) {
        if (Lights[i].type != 0)
            rgb += vec3(Lights[i].ambient * m.ambient) * baseColor;

        vec3 L;
        float attenuation = 1.0;
        if (Lights[i].type == 1) {
            L = -normalize(vec3(Lights[i].direction));
        } else if (Lights[i].type == 2) {
            L = normalize(vec3(Lights[i].position) - P);
        } else if (Lights[i].type == 3) {
            L = normalize(vec3(Lights[i].position) - P);
            float spotCos = dot(L, -normalize(vec3(Lights[i].direction)));
            if (spotCos < cos(radians(Lights[i].spotCutoff))) continue;
            attenuation = pow(spotCos, Lights[i].spotExponent);
        } else {
            continue;
        }

        if (Lights[i].shadowIndex >= 0) {
            if (Lights[i].type == 2)
                attenuation *= point_shadow_factor(Lights[i].shadowIndex, P, N, L, vec3(Lights[i].position));
            else
                attenuation *= shadow_factor(Lights[i].shadowIndex, P, N, L);
        }
        float diff = max(0.0, dot(N, L)) * attenuation;
        rgb += diff * vec3(Lights[i].diffuse * m.diffuse) * baseColor;
        if (diff > 0.0) {
            vec3 H = normalize(L + V);
            float spec = pow(max(0.0, dot(N, H)), m.shininess) * attenuation;
            rgb += spec * vec3(Lights[i].specular * m.specular);
        }
    }
    return min(rgb, vec3(1.0));
}

void main()
{
    vec3 rgb = phong(normalize(Normal), normalize(View), Position.xyz, vec3(1.0));
    fragColor = vec4(rgb, Materials[Material].ambient.a);
}
