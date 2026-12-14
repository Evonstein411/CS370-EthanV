#version 400 core
// Texture material.
//  - layers: layer 0 is the base; each further layer blends onto the result
//    (0 = mix, 1 = multiply, 2 = add) scaled by its factor, like common/shaders/multiTex.frag
//  - normal map: tangent-space normal (2*rgb - 1) as in CS370_Lab18_Solution/bumpTex.frag.
//    The perturbed normal is rotated into world space with the TBN basis and then lit with the
//    same Phong model, which is equivalent to moving the light and view into tangent space.
//  - Unlit = 1 skips lighting (flat texture look); Tint multiplies the final colour.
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

const int MaxLayers = 4;
uniform sampler2D layerMap0;
uniform sampler2D layerMap1;
uniform sampler2D layerMap2;
uniform sampler2D layerMap3;
uniform int NumLayers;
uniform int LayerBlend[MaxLayers];
uniform float LayerFactor[MaxLayers];
uniform int LayerScreen[MaxLayers];   // 1: sample at the fragment's screen position (mirror images)
uniform vec2 ViewportSize;
uniform sampler2D normalMap;
uniform int UseNormalMap;
uniform int Unlit;
uniform vec4 Tint;

in vec4 Position;
in vec2 texCoord;
in vec3 Normal;
in vec3 Tangent;
in vec3 BiTangent;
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

vec2 layer_uv(int i)
{
    return LayerScreen[i] != 0 ? gl_FragCoord.xy / ViewportSize : texCoord;
}

vec4 blend_layer(vec4 base, vec4 layer, int mode, float factor)
{
    if (mode == 1) return mix(base, base * layer, factor);   // multiply
    if (mode == 2) return base + layer * factor;             // add
    return mix(base, layer, factor);                         // mix
}

void main()
{
    vec4 color = vec4(1.0);
    if (NumLayers > 0) color = mix(vec4(1.0), texture(layerMap0, layer_uv(0)), LayerFactor[0]);
    if (NumLayers > 1) color = blend_layer(color, texture(layerMap1, layer_uv(1)), LayerBlend[1], LayerFactor[1]);
    if (NumLayers > 2) color = blend_layer(color, texture(layerMap2, layer_uv(2)), LayerBlend[2], LayerFactor[2]);
    if (NumLayers > 3) color = blend_layer(color, texture(layerMap3, layer_uv(3)), LayerBlend[3], LayerFactor[3]);
    color = clamp(color, 0.0, 1.0) * Tint;

    if (Unlit != 0) {
        fragColor = color;
        return;
    }

    vec3 N = normalize(Normal);
    if (UseNormalMap != 0) {
        vec3 bump = normalize(2.0 * texture(normalMap, texCoord).rgb - 1.0);
        mat3 tbn = mat3(normalize(Tangent), normalize(BiTangent), N);
        N = normalize(tbn * bump);
    }
    vec3 rgb = phong(N, normalize(View), Position.xyz, color.rgb);
    fragColor = vec4(rgb, color.a);
}
