#ifndef DRAW_OBJECTS_H
#define DRAW_OBJECTS_H
#include "shaders.h"
#include "lights.h"
#include "textures.h"
#include "geometry.h"
#include <vector>

#include "camera.h"


inline GLuint dynamicHUDColorBuffer = 0;
inline GLuint highlightColorBuffer = 0;


inline void draw_gizmo_arrow(const vmath::vec4& color, Camera camera, const vmath::mat4& model) {
    vmath::mat4 proj = camera.get_proj_matrix();
    vmath::mat4 view = camera.get_view_matrix();
    if (gizmoArrowVAO == 0) return;

    static GLuint gizmoColorBuffer = 0;
    if (gizmoColorBuffer == 0) glGenBuffers(1, &gizmoColorBuffer);

    std::vector<vmath::vec4> cols(gizmoArrowNumVerts, color);
    glBindBuffer(GL_ARRAY_BUFFER, gizmoColorBuffer);
    glBufferData(GL_ARRAY_BUFFER, cols.size() * sizeof(vmath::vec4), cols.data(), GL_DYNAMIC_DRAW);

    glUseProgram(colorProgram);
    glUniformMatrix4fv(colorProjMatLoc,  1, GL_FALSE, proj);
    glUniformMatrix4fv(colorCamMatLoc,   1, GL_FALSE, view);
    glUniformMatrix4fv(colorModelMatLoc, 1, GL_FALSE, model);

    glBindVertexArray(gizmoArrowVAO);

    glBindBuffer(GL_ARRAY_BUFFER, gizmoArrowPosBuffer);
    glVertexAttribPointer(colorVPos, posCoords, GL_FLOAT, GL_FALSE, 0, nullptr);
    glEnableVertexAttribArray(colorVPos);

    glBindBuffer(GL_ARRAY_BUFFER, gizmoColorBuffer);
    glVertexAttribPointer(colorVCol, colCoords, GL_FLOAT, GL_FALSE, 0, nullptr);
    glEnableVertexAttribArray(colorVCol);

    glDrawArrays(GL_TRIANGLES, 0, gizmoArrowNumVerts);
}

#endif // DRAW_OBJECTS_H
