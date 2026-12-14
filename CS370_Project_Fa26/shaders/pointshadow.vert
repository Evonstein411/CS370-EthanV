#version 400 core
// Point light shadow pass: one cubemap face per draw; passes the world position on
uniform mat4 light_proj_matrix;
uniform mat4 light_cam_matrix;
uniform mat4 model_matrix;

layout(location = 0) in vec4 vPosition;
out vec3 WorldPos;

void main()
{
    vec4 world = model_matrix * vPosition;
    WorldPos = world.xyz;
    gl_Position = light_proj_matrix * light_cam_matrix * world;
}
