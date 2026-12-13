#include "transformmath.h"

#include <cmath>

namespace {
    constexpr float RAD_TO_DEG = 57.29577951308232f;

    // vmath matrices are column-major: m[col][row]
    float at(const vmath::mat4& m, int row, int col) { return m[col][row]; }
}

vmath::vec3 transform_point(const vmath::mat4& m, const vmath::vec3& p) {
    vmath::vec3 out;
    for (int r = 0; r < 3; ++r)
        out[r] = at(m, r, 0) * p[0] + at(m, r, 1) * p[1] + at(m, r, 2) * p[2] + at(m, r, 3);
    return out;
}

void decompose_trs(const vmath::mat4& m, vmath::vec3& position, vmath::vec3& rotation, vmath::vec3& scale) {
    position = vmath::vec3(at(m, 0, 3), at(m, 1, 3), at(m, 2, 3));

    // columns of the upper 3x3
    float c[3][3];
    for (int col = 0; col < 3; ++col)
        for (int row = 0; row < 3; ++row)
            c[col][row] = at(m, row, col);

    for (int col = 0; col < 3; ++col)
        scale[col] = std::sqrt(c[col][0] * c[col][0] + c[col][1] * c[col][1] + c[col][2] * c[col][2]);

    // mirrored transform: flip one axis so the rotation stays proper
    const float det =
        c[0][0] * (c[1][1] * c[2][2] - c[2][1] * c[1][2]) -
        c[1][0] * (c[0][1] * c[2][2] - c[2][1] * c[0][2]) +
        c[2][0] * (c[0][1] * c[1][2] - c[1][1] * c[0][2]);
    if (det < 0.0f) scale[0] = -scale[0];

    float r[3][3]; // r[row][col]
    for (int col = 0; col < 3; ++col) {
        const float s = (std::fabs(scale[col]) > 1e-8f) ? scale[col] : 1.0f;
        for (int row = 0; row < 3; ++row)
            r[row][col] = c[col][row] / s;
    }

    // R = Rx(a) * Ry(b) * Rz(c):  r02 = sin b, r12 = -sin a cos b, r22 = cos a cos b,
    //                             r01 = -cos b sin c, r00 = cos b cos c
    const float sb = std::fmax(-1.0f, std::fmin(1.0f, r[0][2]));
    const float b = std::asin(sb);
    float a, cz;
    if (std::fabs(sb) < 0.9999f) {
        a  = std::atan2(-r[1][2], r[2][2]);
        cz = std::atan2(-r[0][1], r[0][0]);
    } else {
        // gimbal lock: put all of the remaining rotation into X
        a  = std::atan2(r[2][1], r[1][1]);
        cz = 0.0f;
    }
    rotation = vmath::vec3(a * RAD_TO_DEG, b * RAD_TO_DEG, cz * RAD_TO_DEG);
}
