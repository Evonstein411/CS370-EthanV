#include "gizmoshapes.h"

#include <cmath>
#include <vector>
#include "shaders.h"
#include "geometry.h"

namespace {
    constexpr int RING_SEGMENTS = 96;
    constexpr int TUBE_SEGMENTS = 8;
    constexpr float TWO_PI = 6.28318530717959f;

    GizmoMesh upload(const std::vector<vmath::vec4>& verts) {
        GizmoMesh m;
        m.count = static_cast<GLint>(verts.size());
        glGenVertexArrays(1, &m.vao);
        glBindVertexArray(m.vao);
        glGenBuffers(1, &m.positions);
        glBindBuffer(GL_ARRAY_BUFFER, m.positions);
        glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(vmath::vec4), verts.data(), GL_STATIC_DRAW);
        glBindVertexArray(0);
        return m;
    }

    // unit-radius torus around +Y (lying in the XZ plane)
    std::vector<vmath::vec4> torus(float tube) {
        auto point = [tube](int i, int j) {
            const float u = TWO_PI * static_cast<float>(i) / RING_SEGMENTS;
            const float v = TWO_PI * static_cast<float>(j) / TUBE_SEGMENTS;
            const float r = 1.0f + tube * std::cos(v);
            return vmath::vec4(r * std::cos(u), tube * std::sin(v), r * std::sin(u), 1.0f);
        };
        std::vector<vmath::vec4> out;
        for (int i = 0; i < RING_SEGMENTS; ++i)
            for (int j = 0; j < TUBE_SEGMENTS; ++j) {
                const vmath::vec4 a = point(i, j), b = point(i + 1, j), c = point(i + 1, j + 1), d = point(i, j + 1);
                out.insert(out.end(), { a, b, c, a, c, d });
            }
        return out;
    }

    // unit cube centered on the origin
    std::vector<vmath::vec4> cube() {
        static const int FACES[6][4] = {
            {0, 1, 3, 2}, {4, 6, 7, 5}, {0, 4, 5, 1}, {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 5, 7, 3} };
        auto corner = [](int k) {
            return vmath::vec4((k & 4) ? 0.5f : -0.5f, (k & 2) ? 0.5f : -0.5f, (k & 1) ? 0.5f : -0.5f, 1.0f);
        };
        std::vector<vmath::vec4> out;
        for (const auto& f : FACES) {
            const vmath::vec4 a = corner(f[0]), b = corner(f[1]), c = corner(f[2]), d = corner(f[3]);
            out.insert(out.end(), { a, b, c, a, c, d });
        }
        return out;
    }
}

void GizmoShapes::initialize() {
    arrow.vao = gizmoArrowVAO;
    arrow.positions = gizmoArrowPosBuffer;
    arrow.count = gizmoArrowNumVerts;
    ring = upload(torus(GIZMO_RING_TUBE));
    ringPick = upload(torus(GIZMO_RING_PICK_TUBE));
    box = upload(cube());
    glGenBuffers(1, &colorBuffer);
}

const GizmoMesh* GizmoShapes::mesh_for(GizmoShape shape, bool pickPass) const {
    switch (shape) {
        case GizmoShape::Arrow: return &arrow;
        case GizmoShape::Ring: return pickPass ? &ringPick : &ring;
        case GizmoShape::Box: return &box;
    }
    return nullptr;
}

void GizmoShapes::draw(GizmoShape shape, bool pickPass, const vmath::vec4& color,
                       const vmath::mat4& proj, const vmath::mat4& view, const vmath::mat4& model) {
    const GizmoMesh* m = mesh_for(shape, pickPass);
    if (!m || m->vao == 0 || m->count == 0 || colorBuffer == 0) return;

    const std::vector<vmath::vec4> colors(static_cast<size_t>(m->count), color);
    glBindBuffer(GL_ARRAY_BUFFER, colorBuffer);
    glBufferData(GL_ARRAY_BUFFER, colors.size() * sizeof(vmath::vec4), colors.data(), GL_DYNAMIC_DRAW);

    glUseProgram(colorProgram);
    glUniformMatrix4fv(colorProjMatLoc, 1, GL_FALSE, proj);
    glUniformMatrix4fv(colorCamMatLoc, 1, GL_FALSE, view);
    glUniformMatrix4fv(colorModelMatLoc, 1, GL_FALSE, model);

    glBindVertexArray(m->vao);
    glBindBuffer(GL_ARRAY_BUFFER, m->positions);
    glVertexAttribPointer(colorVPos, posCoords, GL_FLOAT, GL_FALSE, 0, nullptr);
    glEnableVertexAttribArray(colorVPos);
    glBindBuffer(GL_ARRAY_BUFFER, colorBuffer);
    glVertexAttribPointer(colorVCol, colCoords, GL_FLOAT, GL_FALSE, 0, nullptr);
    glEnableVertexAttribArray(colorVCol);
    glDrawArrays(GL_TRIANGLES, 0, m->count);
}
