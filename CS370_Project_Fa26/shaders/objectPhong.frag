#version 400 core
// Phong material: lights and materials come from uniform buffers (one material slot per asset)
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

void main()
{
    vec3 rgb = phong(normalize(Normal), normalize(View), Position.xyz, vec3(1.0));
    fragColor = vec4(rgb, Materials[Material].ambient.a);
}
