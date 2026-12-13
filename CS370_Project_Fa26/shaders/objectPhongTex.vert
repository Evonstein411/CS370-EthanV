#version 400 core
// Texture material: Phong + up to 4 texture layers + optional normal map
// (tangent basis as in CS370_Lab18_Solution/bumpTex.vert)
uniform mat4 proj_matrix;
uniform mat4 camera_matrix;
uniform mat4 normal_matrix;
uniform mat4 model_matrix;
uniform vec3 EyePosition;

layout(location = 0) in vec4 vPosition;
layout(location = 1) in vec3 vNormal;
layout(location = 2) in vec2 vTexCoord;
layout(location = 3) in vec3 vTangent;
layout(location = 4) in vec3 vBiTangent;

out vec4 Position;
out vec2 texCoord;
out vec3 Normal;
out vec3 Tangent;
out vec3 BiTangent;
out vec3 View;

void main()
{
    gl_Position = proj_matrix * (camera_matrix * (model_matrix * vPosition));
    Position = model_matrix * vPosition;
    View = normalize(EyePosition - Position.xyz);
    texCoord = vTexCoord;
    Normal = vec3(normalize(normal_matrix * normalize(vec4(vNormal, 0.0))));
    Tangent = vec3(normalize(normal_matrix * vec4(vTangent, 0.0)));
    BiTangent = cross(Normal, Tangent);
}
