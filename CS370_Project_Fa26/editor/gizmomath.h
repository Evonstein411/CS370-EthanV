#ifndef CS370_FA26_GIZMOMATH_H
#define CS370_FA26_GIZMOMATH_H

// GL-free math behind the transform gizmos: which handles exist, where they sit, and how a mouse
// drag turns into a new local position / rotation / scale. The Renderer draws and picks the
// handles; the EditorController applies the drags. Both read the same handle list, so a new
// mode only has to add handles here.

#include <vector>
#include "../common/vmath.h"
#include "../rendering/gizmo.h"

struct SceneNode;

inline constexpr float TRANSLATE_SNAP = 0.5f;          // world units
inline constexpr float ROTATE_SNAP_DEGREES = 15.0f;
inline constexpr float SCALE_SNAP = 0.1f;
inline constexpr float MIN_GIZMO_SCALE = 0.01f;        // scale drags never collapse or flip a node
inline constexpr float SCALE_DRAG_PER_PIXEL = 0.01f;   // +1% scale per pixel

// Handle sizes in world units, matched to the translate arrows (6 units long).
inline constexpr float GIZMO_RING_RADIUS = 4.5f;
inline constexpr float GIZMO_VIEW_RING_RADIUS = 5.5f;
inline constexpr float GIZMO_SCALE_LENGTH = 5.0f;
inline constexpr float GIZMO_SCALE_TIP = 0.6f;
inline constexpr float GIZMO_UNIFORM_SIZE = 0.9f;

enum class GizmoShape { Arrow, Ring, Box };

struct GizmoHandle {
    GizmoAxis id = GizmoAxis::NONE;
    GizmoShape shape = GizmoShape::Arrow;
    vmath::mat4 model;       // drawn shape
    vmath::mat4 pickModel;   // fatter version for picking
    vmath::vec4 color;
};

// Gizmo origin and its three unit axes in world space.
// Local space uses the node's world rotation (parent rotations included, scale removed).
struct GizmoFrame {
    vmath::vec3 origin;
    vmath::vec3 axes[3];
};
GizmoFrame gizmo_frame(const SceneNode& node, GizmoSpace space);

// Scale always works on the node's own axes, so it ignores the World setting.
inline GizmoSpace gizmo_space_for(GizmoMode mode, GizmoSpace space) {
    return mode == GizmoMode::Scale ? GizmoSpace::Local : space;
}

bool gizmo_allows_mode(const SceneNode& node, GizmoMode mode);   // no scale gizmo on (non-mirror) cameras
bool gizmo_visible_for(const SceneNode* node);                    // selected, enabled in the hierarchy

// The handles for one mode. toViewer = unit vector from the scene toward the camera.
std::vector<GizmoHandle> gizmo_handles(GizmoMode mode, const GizmoFrame& frame, const vmath::vec3& toViewer,
                                       GizmoAxis active);

float snap_value(float value, float step);
vmath::vec3 normalized(const vmath::vec3& v);              // zero stays zero
vmath::vec3 view_forward(const vmath::mat4& view);         // camera looking direction in world space
vmath::vec2 screen_direction(const vmath::mat4& view, const vmath::vec3& worldAxis);   // y down, unit
vmath::vec2 world_to_screen(const vmath::mat4& proj, const vmath::mat4& view, const vmath::vec3& p,
                            float width, float height);   // y down, pixels

// Signed angle in degrees swept around center from 'from' to 'to' (screen, y down); positive is
// counter-clockwise as seen on screen. Result is in (-180, 180].
float screen_angle_delta(const vmath::vec2& center, const vmath::vec2& from, const vmath::vec2& to);
// Degrees to rotate about axis for a ring drag: counter-clockwise on screen is a right-handed
// turn when the axis points at the viewer.
float rotate_drag_degrees(const vmath::vec3& axis, const vmath::vec3& toViewer, float screenDegrees);

// Local position that puts the node's world origin at worldPoint.
vmath::vec3 local_position_for_world(const SceneNode& node, const vmath::vec3& worldPoint);
// Local Euler rotation after turning the node (whose world matrix was startWorld) about a world axis.
vmath::vec3 rotation_after_world_turn(const SceneNode& node, const vmath::mat4& startWorld,
                                      const vmath::vec3& worldAxis, float degrees);
// Same rotation as euler (XYZ degrees), written with the angles closest to reference.
vmath::vec3 closest_euler(const vmath::vec3& euler, const vmath::vec3& reference);
// New local scale; axisIndex -1 scales all three. factor is multiplied in, then optionally snapped.
vmath::vec3 scale_after_drag(const vmath::vec3& startScale, int axisIndex, float factor, bool snap);
float scale_drag_factor(float pixels);

#endif // CS370_FA26_GIZMOMATH_H
