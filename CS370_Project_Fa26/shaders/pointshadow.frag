#version 400 core
// Point light shadow pass: stores linear distance to the light (0..1 over FarPlane) as depth,
// so the Phong shaders compare world distances along any direction of the cubemap
uniform vec3 LightPos;
uniform float FarPlane;
in vec3 WorldPos;

void main()
{
    gl_FragDepth = length(WorldPos - LightPos) / FarPlane;
}
