#include "cameramath.h"

#include <cmath>

vmath::vec4 mul_point(const vmath::mat4& m, const vmath::vec4& v) {
    vmath::vec4 r(0.0f);
    for (int row = 0; row < 4; ++row)
        r[row] = m[0][row] * v[0] + m[1][row] * v[1] + m[2][row] * v[2] + m[3][row] * v[3];
    return r;
}

vmath::vec4 plane_from_point_normal(const vmath::vec3& point, const vmath::vec3& normal) {
    const float len = std::sqrt(normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2]);
    const vmath::vec3 n = len > 1e-6f ? normal * (1.0f / len) : vmath::vec3(0.0f, 0.0f, 1.0f);
    return vmath::vec4(n[0], n[1], n[2], -(n[0] * point[0] + n[1] * point[1] + n[2] * point[2]));
}

vmath::mat4 reflection_matrix(const vmath::vec4& p) {
    const float a = p[0], b = p[1], c = p[2], d = p[3];
    // columns (column-major)
    return vmath::mat4(vmath::vec4(1 - 2 * a * a, -2 * a * b, -2 * a * c, 0.0f),
                       vmath::vec4(-2 * a * b, 1 - 2 * b * b, -2 * b * c, 0.0f),
                       vmath::vec4(-2 * a * c, -2 * b * c, 1 - 2 * c * c, 0.0f),
                       vmath::vec4(-2 * a * d, -2 * b * d, -2 * c * d, 1.0f));
}

vmath::vec3 reflect_point(const vmath::vec4& plane, const vmath::vec3& p) {
    const vmath::vec4 r = mul_point(reflection_matrix(plane), vmath::vec4(p[0], p[1], p[2], 1.0f));
    return vmath::vec3(r[0], r[1], r[2]);
}

vmath::vec4 transform_plane(const vmath::mat4& m, const vmath::vec4& plane) {
    // works for rigid transforms and reflections (orthonormal 3x3): transform a point and the normal
    const vmath::vec3 n(plane[0], plane[1], plane[2]);
    const vmath::vec3 onPlane = n * -plane[3];
    const vmath::vec4 p = mul_point(m, vmath::vec4(onPlane[0], onPlane[1], onPlane[2], 1.0f));
    const vmath::vec4 nn = mul_point(m, vmath::vec4(n[0], n[1], n[2], 0.0f));
    return plane_from_point_normal(vmath::vec3(p[0], p[1], p[2]), vmath::vec3(nn[0], nn[1], nn[2]));
}

namespace {
    float sgn(float v) { return v > 0.0f ? 1.0f : (v < 0.0f ? -1.0f : 0.0f); }
}

vmath::mat4 oblique_projection(const vmath::mat4& proj, const vmath::vec4& c) {
    vmath::mat4 m = proj;
    // q = inverse(proj) * (sgn(c.x), sgn(c.y), 1, 1): the far corner of the frustum on the plane's
    // side; works for perspective and orthographic projections
    const vmath::mat4 inv = proj.inverse();
    const vmath::vec4 q = mul_point(inv, vmath::vec4(sgn(c[0]), sgn(c[1]), 1.0f, 1.0f));
    const float dot = c[0] * q[0] + c[1] * q[1] + c[2] * q[2] + c[3] * q[3];
    const vmath::vec4 scaled = c * (2.0f / dot);
    // third row = scaled - fourth row
    for (int col = 0; col < 4; ++col) m[col][2] = scaled[col] - m[col][3];
    return m;
}

vmath::mat4 perspective_projection(float fovDeg, float aspect, float n, float f) {
    const float t = n * std::tan(fovDeg * 3.14159265f / 360.0f);
    const float r = t * aspect;
    return vmath::mat4(vmath::vec4(n / r, 0.0f, 0.0f, 0.0f),
                       vmath::vec4(0.0f, n / t, 0.0f, 0.0f),
                       vmath::vec4(0.0f, 0.0f, -(f + n) / (f - n), -1.0f),
                       vmath::vec4(0.0f, 0.0f, -2.0f * f * n / (f - n), 0.0f));
}

vmath::mat4 ortho_projection(float l, float r, float b, float t, float n, float f) {
    return vmath::mat4(vmath::vec4(2.0f / (r - l), 0.0f, 0.0f, 0.0f),
                       vmath::vec4(0.0f, 2.0f / (t - b), 0.0f, 0.0f),
                       vmath::vec4(0.0f, 0.0f, -2.0f / (f - n), 0.0f),
                       vmath::vec4(-(r + l) / (r - l), -(t + b) / (t - b), -(f + n) / (f - n), 1.0f));
}

vmath::mat4 view_from_world(const vmath::mat4& world) {
    // strip scale: orthonormalize the rotation columns, then invert the rigid transform
    vmath::vec3 axes[3];
    for (int c = 0; c < 3; ++c) {
        vmath::vec3 a(world[c][0], world[c][1], world[c][2]);
        const float len = std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
        axes[c] = len > 1e-6f ? a * (1.0f / len) : vmath::vec3(c == 0, c == 1, c == 2);
    }
    const vmath::vec3 t(world[3][0], world[3][1], world[3][2]);
    vmath::mat4 v = vmath::mat4::identity();
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) v[c][r] = axes[r][c];   // transpose
        v[3][r] = -(axes[r][0] * t[0] + axes[r][1] * t[1] + axes[r][2] * t[2]);
    }
    return v;
}

vmath::mat4 rigid_from_world(const vmath::mat4& world) {
    vmath::mat4 m = world;
    for (int c = 0; c < 3; ++c) {
        const float len = std::sqrt(m[c][0] * m[c][0] + m[c][1] * m[c][1] + m[c][2] * m[c][2]);
        if (len > 1e-6f) for (int r = 0; r < 3; ++r) m[c][r] /= len;
    }
    return m;
}
