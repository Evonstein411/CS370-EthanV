#ifndef CS370_FA26_GIZMOSHAPES_H
#define CS370_FA26_GIZMOSHAPES_H

// GL meshes for the gizmo handle shapes (GizmoShape in editor/gizmomath.h), drawn with the flat
// color program. The arrow comes from meshes/arrow.obj; the ring and box are generated.

#include "../common/vmath.h"
#include "../editor/gizmomath.h"
#include "../common/GLFWutils.h"

struct GizmoMesh {
    GLuint vao = 0;
    GLuint positions = 0;
    GLint count = 0;
};

inline constexpr float GIZMO_RING_TUBE = 0.035f;        // drawn tube radius, relative to the ring radius
inline constexpr float GIZMO_RING_PICK_TUBE = 0.09f;    // fatter tube used only for picking

class GizmoShapes {
public:
    void initialize();   // after a GL context exists and the arrow mesh is loaded
    // draws one shape in a flat color (the picking pass passes its id color)
    void draw(GizmoShape shape, bool pickPass, const vmath::vec4& color,
              const vmath::mat4& proj, const vmath::mat4& view, const vmath::mat4& model);

private:
    const GizmoMesh* mesh_for(GizmoShape shape, bool pickPass) const;
    GizmoMesh arrow, ring, ringPick, box;
    GLuint colorBuffer = 0;
};

#endif // CS370_FA26_GIZMOSHAPES_H
