#version 400 core
// Phong material (same inputs as common/Phonglighting.vert)
uniform mat4 proj_matrix;
uniform mat4 camera_matrix;
uniform mat4 normal_matrix;
uniform mat4 model_matrix;
uniform vec3 EyePosition;

layout(location = 0) in vec4 vPosition;
layout(location = 1) in vec3 vNormal;

out vec4 Position;
out vec3 Normal;
out vec3 View;

void main()
{
    gl_Position = proj_matrix * (camera_matrix * (model_matrix * vPosition));
    Normal = vec3(normalize(normal_matrix * normalize(vec4(vNormal, 0.0))));
    Position = model_matrix * vPosition;
    View = normalize(EyePosition - Position.xyz);
}
