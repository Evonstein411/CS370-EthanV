#include "gizmomath.h"

#include <cmath>
#include "../nodes/scenenode.h"
#include "../nodes/transformmath.h"
#include "../nodes/cameracomponent.h"

namespace {
    constexpr float PI = 3.14159265358979f;

    // the colors the translate arrows always used: brighter when active
    vmath::vec4 axis_color(int axis, bool active) {
        static const vmath::vec4 BASE[3] = { {1.0f, 0.15f, 0.15f, 1.0f}, {0.15f, 1.0f, 0.15f, 1.0f}, {0.2f, 0.4f, 1.0f, 1.0f} };
        static const vmath::vec4 HOT[3]  = { {1.0f, 0.6f, 0.6f, 1.0f},   {0.6f, 1.0f, 0.6f, 1.0f},   {0.6f, 0.7f, 1.0f, 1.0f} };
        return active ? HOT[axis] : BASE[axis];
    }
    const vmath::vec4 NEUTRAL_COLOR(0.85f, 0.85f, 0.85f, 1.0f);
    const vmath::vec4 NEUTRAL_HOT(1.0f, 0.9f, 0.3f, 1.0f);

    const GizmoAxis AXIS_IDS[3] = { GizmoAxis::X, GizmoAxis::Y, GizmoAxis::Z };

    vmath::vec3 cross3(const vmath::vec3& a, const vmath::vec3& b) {
        return { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] };
    }

    // rotation (as a matrix) whose columns are the given unit vectors
    vmath::mat4 basis(const vmath::vec3& c0, const vmath::vec3& c1, const vmath::vec3& c2) {
        vmath::mat4 m = vmath::mat4::identity();
        for (int r = 0; r < 3; ++r) { m[0][r] = c0[r]; m[1][r] = c1[r]; m[2][r] = c2[r]; }
        return m;
    }

    // rotation taking +Y (the shapes' build axis) onto frame axis i
    vmath::mat4 axis_rotation(const GizmoFrame& f, int i) {
        // keep the frame right-handed: +Y -> axis i, the other two follow cyclically
        const vmath::vec3& a = f.axes[i];
        const vmath::vec3& b = f.axes[(i + 1) % 3];
        const vmath::vec3& c = f.axes[(i + 2) % 3];
        return basis(c, a, b);
    }
}

float snap_value(float value, float step) {
    if (step <= 0.0f) return value;
    return std::round(value / step) * step;
}

vmath::vec3 normalized(const vmath::vec3& v) {
    const float len = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (len < 1e-8f) return vmath::vec3(0.0f);
    return v * (1.0f / len);   // vmath vec / scalar recurses forever
}

GizmoFrame gizmo_frame(const SceneNode& node, GizmoSpace space) {
    const vmath::mat4 world = node.get_world_matrix();
    GizmoFrame f;
    f.origin = vmath::vec3(world[3][0], world[3][1], world[3][2]);
    for (int i = 0; i < 3; ++i) {
        f.axes[i] = vmath::vec3(0.0f);
        f.axes[i][i] = 1.0f;
    }
    if (space == GizmoSpace::Local) {
        vmath::vec3 c[3];
        for (int i = 0; i < 3; ++i) c[i] = normalized(vmath::vec3(world[i][0], world[i][1], world[i][2]));
        // Gram-Schmidt keeps the axes perpendicular when a parent's non-uniform scale shears them
        vmath::vec3 x = c[0];
        vmath::vec3 y = normalized(c[1] - x * vmath::dot(c[1], x));
        vmath::vec3 z = cross3(x, y);
        if (vmath::length(x) > 0.5f && vmath::length(y) > 0.5f) {
            f.axes[0] = x; f.axes[1] = y; f.axes[2] = z;
        }
    }
    return f;
}

bool gizmo_allows_mode(const SceneNode& node, GizmoMode mode) {
    if (mode != GizmoMode::Scale) return true;
    for (const CameraComponent* cam : const_cast<SceneNode&>(node).get_components<CameraComponent>())
        if (!cam->mirror) return false;   // camera transforms ignore scale; mirror quads still resize
    return true;
}

bool gizmo_visible_for(const SceneNode* node) {
    return node && node->is_enabled_in_hierarchy();
}

std::vector<GizmoHandle> gizmo_handles(GizmoMode mode, const GizmoFrame& frame, const vmath::vec3& toViewer,
                                       GizmoAxis active) {
    std::vector<GizmoHandle> handles;
    const vmath::mat4 at = vmath::translate(frame.origin);

    if (mode == GizmoMode::Translate) {
        // the arrow mesh spans y = -2..4; lift it so it starts at the node
        const vmath::mat4 lift = vmath::translate(0.0f, 2.0f, 0.0f);
        for (int i = 0; i < 3; ++i) {
            GizmoHandle h;
            h.id = AXIS_IDS[i];
            h.shape = GizmoShape::Arrow;
            const vmath::mat4 base = at * axis_rotation(frame, i) * lift;
            h.model = base * vmath::scale(0.35f, 1.0f, 0.35f);
            h.pickModel = base * vmath::scale(0.75f, 1.0f, 0.75f);
            h.color = axis_color(i, active == h.id);
            handles.push_back(h);
        }
    } else if (mode == GizmoMode::Rotate) {
        for (int i = 0; i < 3; ++i) {
            GizmoHandle h;
            h.id = AXIS_IDS[i];
            h.shape = GizmoShape::Ring;   // unit-radius ring around +Y
            const vmath::mat4 base = at * axis_rotation(frame, i);
            h.model = base * vmath::scale(GIZMO_RING_RADIUS, GIZMO_RING_RADIUS, GIZMO_RING_RADIUS);
            h.pickModel = h.model;   // the renderer picks rings with a fatter tube
            h.color = axis_color(i, active == h.id);
            handles.push_back(h);
        }
        // outer ring in the view plane
        const vmath::vec3 n = normalized(toViewer);
        vmath::vec3 helper = std::fabs(n[1]) < 0.9f ? vmath::vec3(0, 1, 0) : vmath::vec3(1, 0, 0);
        const vmath::vec3 u = normalized(cross3(helper, n));
        const vmath::vec3 w = cross3(u, n);
        GizmoHandle h;
        h.id = GizmoAxis::VIEW;
        h.shape = GizmoShape::Ring;
        const vmath::mat4 base = at * basis(u, n, w);
        h.model = base * vmath::scale(GIZMO_VIEW_RING_RADIUS, GIZMO_VIEW_RING_RADIUS, GIZMO_VIEW_RING_RADIUS);
        h.pickModel = h.model;
        h.color = active == h.id ? NEUTRAL_HOT : NEUTRAL_COLOR;
        handles.push_back(h);
    } else {
        for (int i = 0; i < 3; ++i) {
            const vmath::mat4 base = at * axis_rotation(frame, i);
            const bool hot = active == AXIS_IDS[i];
            GizmoHandle shaft;   // unit box centered on the origin
            shaft.id = AXIS_IDS[i];
            shaft.shape = GizmoShape::Box;
            const vmath::mat4 mid = base * vmath::translate(0.0f, GIZMO_SCALE_LENGTH * 0.5f, 0.0f);
            shaft.model = mid * vmath::scale(0.1f, GIZMO_SCALE_LENGTH, 0.1f);
            shaft.pickModel = mid * vmath::scale(0.5f, GIZMO_SCALE_LENGTH, 0.5f);
            shaft.color = axis_color(i, hot);
            handles.push_back(shaft);

            GizmoHandle tip;
            tip.id = AXIS_IDS[i];
            tip.shape = GizmoShape::Box;
            const vmath::mat4 end = base * vmath::translate(0.0f, GIZMO_SCALE_LENGTH + GIZMO_SCALE_TIP * 0.5f, 0.0f);
            tip.model = end * vmath::scale(GIZMO_SCALE_TIP, GIZMO_SCALE_TIP, GIZMO_SCALE_TIP);
            tip.pickModel = end * vmath::scale(1.5f * GIZMO_SCALE_TIP, 1.5f * GIZMO_SCALE_TIP, 1.5f * GIZMO_SCALE_TIP);
            tip.color = shaft.color;
            handles.push_back(tip);
        }
        GizmoHandle center;
        center.id = GizmoAxis::UNIFORM;
        center.shape = GizmoShape::Box;
        const vmath::mat4 base = at * axis_rotation(frame, 1);
        center.model = base * vmath::scale(GIZMO_UNIFORM_SIZE, GIZMO_UNIFORM_SIZE, GIZMO_UNIFORM_SIZE);
        center.pickModel = base * vmath::scale(1.3f * GIZMO_UNIFORM_SIZE, 1.3f * GIZMO_UNIFORM_SIZE, 1.3f * GIZMO_UNIFORM_SIZE);
        center.color = active == center.id ? NEUTRAL_HOT : NEUTRAL_COLOR;
        handles.push_back(center);
    }
    return handles;
}

vmath::vec3 view_forward(const vmath::mat4& view) {
    // the view matrix's third row is the camera's +Z (backwards) in world space
    return normalized(vmath::vec3(-view[0][2], -view[1][2], -view[2][2]));
}

vmath::vec2 screen_direction(const vmath::mat4& view, const vmath::vec3& a) {
    const float vx = view[0][0] * a[0] + view[1][0] * a[1] + view[2][0] * a[2];
    const float vy = view[0][1] * a[0] + view[1][1] * a[1] + view[2][1] * a[2];
    vmath::vec2 d(vx, -vy);
    const float len = vmath::length(d);
    return len < 1e-3f ? vmath::vec2(0.0f, 0.0f) : d * (1.0f / len);
}

vmath::vec2 world_to_screen(const vmath::mat4& proj, const vmath::mat4& view, const vmath::vec3& p,
                            float width, float height) {
    const vmath::mat4 pv = proj * view;
    float clip[4];
    for (int r = 0; r < 4; ++r)
        clip[r] = pv[0][r] * p[0] + pv[1][r] * p[1] + pv[2][r] * p[2] + pv[3][r];
    const float w = std::fabs(clip[3]) < 1e-6f ? 1e-6f : clip[3];
    const float nx = clip[0] / w, ny = clip[1] / w;
    return { (nx * 0.5f + 0.5f) * width, (1.0f - (ny * 0.5f + 0.5f)) * height };
}

float screen_angle_delta(const vmath::vec2& c, const vmath::vec2& from, const vmath::vec2& to) {
    // flip y so counter-clockwise on screen is a positive angle
    const float a0 = std::atan2(-(from[1] - c[1]), from[0] - c[0]);
    const float a1 = std::atan2(-(to[1] - c[1]), to[0] - c[0]);
    float d = (a1 - a0) * 180.0f / PI;
    while (d > 180.0f) d -= 360.0f;
    while (d <= -180.0f) d += 360.0f;
    return d;
}

float rotate_drag_degrees(const vmath::vec3& axis, const vmath::vec3& toViewer, float screenDegrees) {
    return vmath::dot(axis, toViewer) >= 0.0f ? screenDegrees : -screenDegrees;
}

vmath::vec3 local_position_for_world(const SceneNode& node, const vmath::vec3& worldPoint) {
    return node.parent ? transform_point(node.parent->get_world_matrix().inverse(), worldPoint) : worldPoint;
}

vmath::vec3 closest_euler(const vmath::vec3& euler, const vmath::vec3& reference) {
    auto wrap_near = [](float a, float ref) {
        while (a - ref > 180.0f) a -= 360.0f;
        while (a - ref < -180.0f) a += 360.0f;
        return a;
    };
    const vmath::vec3 alt(euler[0] + 180.0f, 180.0f - euler[1], euler[2] + 180.0f);   // same rotation
    vmath::vec3 best = euler;
    float bestCost = 1e30f;
    for (const vmath::vec3& candidate : { euler, alt }) {
        vmath::vec3 c;
        float cost = 0.0f;
        for (int i = 0; i < 3; ++i) {
            c[i] = wrap_near(candidate[i], reference[i]);
            cost += std::fabs(c[i] - reference[i]);
        }
        if (cost < bestCost) { bestCost = cost; best = c; }
    }
    return best;
}

vmath::vec3 rotation_after_world_turn(const SceneNode& node, const vmath::mat4& startWorld,
                                      const vmath::vec3& worldAxis, float degrees) {
    const vmath::vec3 origin(startWorld[3][0], startWorld[3][1], startWorld[3][2]);
    vmath::mat4 linear = startWorld;
    linear[3] = vmath::vec4(0.0f, 0.0f, 0.0f, 1.0f);
    const vmath::mat4 turned = vmath::translate(origin) * vmath::rotate(degrees, normalized(worldAxis)) * linear;
    vmath::mat4 local = turned;
    if (node.parent) local = node.parent->get_world_matrix().inverse() * turned;
    vmath::vec3 p, r, s;
    decompose_trs(local, p, r, s);
    // Euler angles have two solutions; keep the one nearest the node's current angles so the
    // property fields change smoothly instead of jumping to (-180, b, -180)
    return closest_euler(r, node.rotation);
}

vmath::vec3 scale_after_drag(const vmath::vec3& startScale, int axisIndex, float factor, bool snap) {
    vmath::vec3 out = startScale;
    for (int i = 0; i < 3; ++i) {
        if (axisIndex >= 0 && i != axisIndex) continue;
        float v = startScale[i] * factor;
        if (snap) v = snap_value(v, SCALE_SNAP);
        const float sign = startScale[i] < 0.0f ? -1.0f : 1.0f;
        if (std::fabs(v) < MIN_GIZMO_SCALE || v * sign < 0.0f) v = sign * MIN_GIZMO_SCALE;
        out[i] = v;
    }
    return out;
}

float scale_drag_factor(float pixels) {
    return std::fmax(MIN_GIZMO_SCALE, 1.0f + pixels * SCALE_DRAG_PER_PIXEL);
}
