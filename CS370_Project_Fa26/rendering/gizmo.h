//
// Created by ethan on 11/24/2026.
//

#ifndef CS370_FA26_GIZMO_H
#define CS370_FA26_GIZMO_H

// Handle ids double as picking colors, so they sit far above the object indices.
enum class GizmoAxis { NONE = 0, X = 1001, Y = 1002, Z = 1003, VIEW = 1004, UNIFORM = 1005 };
inline constexpr int GIZMO_FIRST_ID = static_cast<int>(GizmoAxis::X);
inline constexpr int GIZMO_LAST_ID = static_cast<int>(GizmoAxis::UNIFORM);

enum class GizmoMode { Translate, Rotate, Scale };
enum class GizmoSpace { World, Local };

inline bool is_gizmo_id(int id) { return id >= GIZMO_FIRST_ID && id <= GIZMO_LAST_ID; }

// 0, 1, 2 for X, Y, Z; -1 for handles that are not tied to one axis
inline int gizmo_axis_index(GizmoAxis axis) {
    switch (axis) {
        case GizmoAxis::X: return 0;
        case GizmoAxis::Y: return 1;
        case GizmoAxis::Z: return 2;
        default: return -1;
    }
}

inline const char* gizmo_mode_label(GizmoMode mode) {
    switch (mode) {
        case GizmoMode::Rotate: return "ROTATE";
        case GizmoMode::Scale: return "SCALE";
        default: return "MOVE";
    }
}

inline const char* gizmo_space_label(GizmoSpace space) {
    return space == GizmoSpace::Local ? "LOCAL" : "WORLD";
}

#endif //CS370_FA26_GIZMO_H
