#ifndef CS370_FA26_CAMERACOMPONENT_H
#define CS370_FA26_CAMERACOMPONENT_H

#include <string>
#include <vector>
#include "component.h"
#include "../common/vmath.h"

struct Scene;
struct SceneNode;

enum class CameraProjection { Perspective, Ortho };
const std::vector<std::string>& camera_projection_names();

// A camera on any node. It looks down the node's -Z axis (same forward as lights).
// With renderToTexture it renders into its own color+depth target every frame, and materials
// can sample that image with a layer path "camera:<node name>".
// With mirror on, the camera ignores its own transform/projection and instead renders the
// current view camera reflected across the node's plane (normal = node's local +Z axis).
struct CameraComponent : Component {
    CameraProjection projection = CameraProjection::Perspective;
    float fov = 50.0f;            // degrees, vertical (perspective)
    float orthoSize = 10.0f;      // half height (ortho)
    float nearPlane = 0.1f;
    float farPlane = 200.0f;
    bool renderToTexture = true;
    int targetWidth = 512;
    int targetHeight = 512;
    bool lit = true;              // off: cheap unlit pass (no lighting, no shadows)
    bool isMain = false;          // one per scene; the future play-mode camera
    bool mirror = false;          // planar reflection of the view camera
    bool claimMain = false;       // transient: set when isMain is switched on in the editor

    const char* get_type_name() const override { return "Camera"; }
    void collect_properties(std::vector<Property>& out) override;
    void write(std::ostream& out) const override;
    bool read_field(const std::string& key, std::istream& iss) override;
    void on_loaded() override {}
};

// Main-camera exclusivity. set_main_camera makes camera the only main one (nullptr clears all);
// resolve_main_camera_claims applies a pending claimMain from a property edit.
void set_main_camera(Scene& scene, CameraComponent* camera);
void resolve_main_camera_claims(Scene& scene);
SceneNode* find_camera_node(const Scene& scene, const std::string& nodeName);   // first match in scene order

// Material layer paths that point at a camera image instead of a texture file.
inline constexpr const char* CAMERA_TEXTURE_PREFIX = "camera:";
bool is_camera_texture_path(const std::string& path);
std::string camera_texture_path(const std::string& nodeName);
std::string camera_name_from_path(const std::string& path);

#endif // CS370_FA26_CAMERACOMPONENT_H
