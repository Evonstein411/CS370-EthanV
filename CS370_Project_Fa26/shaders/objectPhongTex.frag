#version 400 core
// Texture material.
//  - layers: layer 0 is the base; each further layer blends onto the result
//    (0 = mix, 1 = multiply, 2 = add) scaled by its factor, like common/shaders/multiTex.frag
//  - normal map: tangent-space normal (2*rgb - 1) as in CS370_Lab18_Solution/bumpTex.frag.
//    The perturbed normal is rotated into world space with the TBN basis and then lit with the
//    same Phong model, which is equivalent to moving the light and view into tangent space.
//  - Unlit = 1 skips lighting (flat texture look); Tint multiplies the final colour.
struct LightProperties {
    int type;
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

const int MaxLights = 8;
layout (std140) uniform LightBuffer {
    LightProperties Lights[MaxLights];
};

// one slot per material asset; keep in sync with MAX_MATERIAL_SLOTS in rendering/materials.h
const int MaxMaterials = 64;
layout (std140) uniform MaterialBuffer {
    MaterialProperties Materials[MaxMaterials];
};

uniform int Material;
uniform int NumLights;
uniform int LightOn[MaxLights];

const int MaxLayers = 4;
uniform sampler2D layerMap0;
uniform sampler2D layerMap1;
uniform sampler2D layerMap2;
uniform sampler2D layerMap3;
uniform int NumLayers;
uniform int LayerBlend[MaxLayers];
uniform float LayerFactor[MaxLayers];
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
        if (LightOn[i] == 0) continue;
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

vec4 blend_layer(vec4 base, vec4 layer, int mode, float factor)
{
    if (mode == 1) return mix(base, base * layer, factor);   // multiply
    if (mode == 2) return base + layer * factor;             // add
    return mix(base, layer, factor);                         // mix
}

void main()
{
    vec4 color = vec4(1.0);
    if (NumLayers > 0) color = mix(vec4(1.0), texture(layerMap0, texCoord), LayerFactor[0]);
    if (NumLayers > 1) color = blend_layer(color, texture(layerMap1, texCoord), LayerBlend[1], LayerFactor[1]);
    if (NumLayers > 2) color = blend_layer(color, texture(layerMap2, texCoord), LayerBlend[2], LayerFactor[2]);
    if (NumLayers > 3) color = blend_layer(color, texture(layerMap3, texCoord), LayerBlend[3], LayerFactor[3]);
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
