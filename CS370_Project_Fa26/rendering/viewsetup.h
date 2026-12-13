#ifndef CS370_FA26_VIEWSETUP_H
#define CS370_FA26_VIEWSETUP_H

#include "../common/vmath.h"
#include "camera.h"

// What a draw pass needs from a camera: the editor Camera, a CameraComponent or a mirror.
struct ViewSetup {
    vmath::mat4 proj;
    vmath::mat4 view;
    vmath::vec3 eye;
    int width = 1;     // render target size of this pass (screen-space layers use it)
    int height = 1;

    static ViewSetup from_camera(const Camera& camera, int width, int height) {
        return {camera.get_proj_matrix(), camera.get_view_matrix(), camera.get_eye(), width, height};
    }
};

#endif // CS370_FA26_VIEWSETUP_H
