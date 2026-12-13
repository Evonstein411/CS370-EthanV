#ifndef CS370_FA26_TRANSFORMMATH_H
#define CS370_FA26_TRANSFORMMATH_H

#include "../common/vmath.h"

// Shared transform helpers for the scene graph (and later cameras, lights, gizmos).
// Euler angles are in degrees and match SceneNode::get_local_matrix: T * Rx * Ry * Rz * S.

// Splits an affine matrix into translation, XYZ Euler rotation (degrees) and scale.
// Shear (from non-uniform parent scale combined with rotation) cannot be represented and is dropped.
void decompose_trs(const vmath::mat4& m, vmath::vec3& position, vmath::vec3& rotation, vmath::vec3& scale);

// Transforms a point (w = 1) by an affine matrix.
vmath::vec3 transform_point(const vmath::mat4& m, const vmath::vec3& p);

#endif // CS370_FA26_TRANSFORMMATH_H
