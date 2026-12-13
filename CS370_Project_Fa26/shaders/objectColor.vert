#version 400 core
// SolidColor material: unlit, one uniform tint (no per-vertex colour buffer)
uniform mat4 proj_matrix;
uniform mat4 camera_matrix;
uniform mat4 model_matrix;

layout(location = 0) in vec4 vPosition;

void main()
{
    gl_Position = proj_matrix * camera_matrix * model_matrix * vPosition;
}
