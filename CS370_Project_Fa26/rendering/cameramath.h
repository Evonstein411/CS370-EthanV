#ifndef CS370_FA26_CAMERAMATH_H
#define CS370_FA26_CAMERAMATH_H

#include "../common/vmath.h"

// Pure math for camera and mirror passes (no GL), covered by headless tests.
// Planes are vec4(n, d) with unit n: points p with dot(n, p) + d = 0; the visible side is >= 0.

vmath::vec4 mul_point(const vmath::mat4& m, const vmath::vec4& v);   // column-major m * v
vmath::vec4 plane_from_point_normal(const vmath::vec3& point, const vmath::vec3& normal);
vmath::mat4 reflection_matrix(const vmath::vec4& plane);              // world-space reflection across plane
vmath::vec4 transform_plane(const vmath::mat4& rigid, const vmath::vec4& plane);   // into another (rigid) space
vmath::vec3 reflect_point(const vmath::vec4& plane, const vmath::vec3& p);
// Lengyel's oblique near plane: replaces proj's near plane with a view-space clip plane, so
// anything on the back side of the plane is clipped by the depth test for free.
vmath::mat4 oblique_projection(const vmath::mat4& proj, const vmath::vec4& viewPlane);
vmath::mat4 perspective_projection(float fovDeg, float aspect, float n, float f);
vmath::mat4 ortho_projection(float l, float r, float b, float t, float n, float f);   // standard glOrtho
// View matrix for a node looking down its -Z axis: inverse of its rigid world transform.
vmath::mat4 view_from_world(const vmath::mat4& world);
vmath::mat4 rigid_from_world(const vmath::mat4& world);   // world transform with scale removed

#endif // CS370_FA26_CAMERAMATH_H
