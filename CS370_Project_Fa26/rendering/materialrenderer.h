#ifndef CS370_FA26_MATERIALRENDERER_H
#define CS370_FA26_MATERIALRENDERER_H

#include <string>
#include <unordered_map>
#include <vector>
#include "../common/GLFWutils.h"
#include "../content/materiallibrary.h"
#include "camera.h"
#include "viewsetup.h"
#include <functional>

// GPU side of materials (View). Owns one shader program per row of material_shader_table(),
// the material uniform buffer (one slot per Material asset, re-uploaded when its revision
// changes), and one sampler object per wrap mode so the same image can be used with
// different wrap settings. Attributes and uniforms are bound by name when the program has them.
class MaterialRenderer {
public:
    void initialize();
    void draw(GLuint mesh, const Material& material, const vmath::mat4& modelMatrix, const ViewSetup& view);

    // Layers whose path is "camera:<node>" ask this for the camera's current image.
    // texture 0 = missing camera or a feedback loop (the layer is skipped).
    struct CameraImage { GLuint texture = 0; bool screenSpace = false; };
    std::function<CameraImage(const std::string& cameraName)> cameraImages;
    void set_unlit_pass(bool unlit) { unlitPass = unlit; }   // cheap camera passes: no lighting
    void forget_textures();   // after an asset rescan: re-resolve texture paths on next use

    // Per-frame light state from Renderer: the LightBuffer UBO holding count lights, and the
    // shadow maps / light-space matrices of the shadow-casting lights (index = shadowIndex).
    // Point casters use cubeTextures[slot] (0 otherwise) and shadowFar[slot].
    void set_frame_lights(GLuint lightBuffer, int count, const std::vector<vmath::mat4>& lightSpace,
                          const std::vector<GLuint>& shadowTextures,
                          const std::vector<GLuint>& cubeTextures = {}, const std::vector<float>& shadowFar = {});

private:
    struct ProgramInfo {
        GLuint program = 0;
        GLint vPos = -1, vNorm = -1, vTex = -1, vTang = -1, vBiTang = -1;
        GLint proj = -1, camera = -1, model = -1, normal = -1, eye = -1;
        GLint material = -1, numLights = -1, tint = -1, shadowMaps = -1, lightSpace = -1;
        GLint shadowCubes = -1, shadowFar = -1;
        GLint numLayers = -1, layerBlend = -1, layerFactor = -1, layerMap[4] = {-1, -1, -1, -1};
        GLint normalMap = -1, useNormalMap = -1, unlit = -1, layerScreen = -1, viewportSize = -1;
        GLuint lightsBlock = GL_INVALID_INDEX, materialsBlock = GL_INVALID_INDEX;
    };
    struct SlotInfo {
        int slot = 0;
        unsigned revision = 0;
        bool uploaded = false;
    };

    std::vector<ProgramInfo> programs;     // indexed like material_shader_table()
    bool unlitPass = false;
    GLuint frameLightBuffer = 0;
    int frameLightCount = 0;
    std::vector<vmath::mat4> frameLightSpace;
    std::vector<GLuint> frameShadowTextures;
    std::vector<GLuint> frameShadowCubes;   // per slot, 0 for 2D casters
    std::vector<float> frameShadowFar;
    static GLuint build_program(const char* vertexPath, const char* fragmentPath);
    GLuint materialBuffer = 0;
    GLuint samplers[3] = {0, 0, 0};        // indexed by TextureWrap
    std::unordered_map<const Material*, SlotInfo> slots;
    int nextSlot = 1;
    bool warnedFull = false;
    std::unordered_map<std::string, GLuint> textureCache;   // relative path -> GL texture (0 = missing)

    int slot_for(const Material& material);
    GLuint texture_for(const std::string& relativePath);
    void bind_attribute(GLint location, GLuint mesh, int buffer, GLint components);
};

#endif // CS370_FA26_MATERIALRENDERER_H
