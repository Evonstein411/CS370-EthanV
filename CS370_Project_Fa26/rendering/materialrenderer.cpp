#include "materialrenderer.h"

#include <cstdio>
#include "materialshaders.h"
#include "materials.h"
#include "lightpacking.h"
#include "../nodes/cameracomponent.h"
#include "lightlimits.h"
#include <fstream>
#include <sstream>
#include "geometry.h"
#include "textures.h"
#include "../../common/shaderutils.h"

void MaterialRenderer::initialize() {
    programs.clear();
    for (const auto& info : material_shader_table()) {
        ProgramInfo p;
        p.program = build_program(info.vertexShader, info.fragmentShader);
        const GLuint id = p.program;
        p.vPos = glGetAttribLocation(id, "vPosition");
        p.vNorm = glGetAttribLocation(id, "vNormal");
        p.vTex = glGetAttribLocation(id, "vTexCoord");
        p.vTang = glGetAttribLocation(id, "vTangent");
        p.vBiTang = glGetAttribLocation(id, "vBiTangent");
        p.proj = glGetUniformLocation(id, "proj_matrix");
        p.camera = glGetUniformLocation(id, "camera_matrix");
        p.model = glGetUniformLocation(id, "model_matrix");
        p.normal = glGetUniformLocation(id, "normal_matrix");
        p.eye = glGetUniformLocation(id, "EyePosition");
        p.material = glGetUniformLocation(id, "Material");
        p.numLights = glGetUniformLocation(id, "NumLights");
        p.shadowMaps = glGetUniformLocation(id, "shadowMaps");
        p.lightSpace = glGetUniformLocation(id, "LightSpace");
        p.shadowCubes = glGetUniformLocation(id, "shadowCubes");
        p.shadowFar = glGetUniformLocation(id, "ShadowFar");
        p.tint = glGetUniformLocation(id, "Tint");
        p.numLayers = glGetUniformLocation(id, "NumLayers");
        p.layerBlend = glGetUniformLocation(id, "LayerBlend");
        p.layerFactor = glGetUniformLocation(id, "LayerFactor");
        for (int i = 0; i < MAX_TEXTURE_LAYERS; ++i)
            p.layerMap[i] = glGetUniformLocation(id, ("layerMap" + std::to_string(i)).c_str());
        p.normalMap = glGetUniformLocation(id, "normalMap");
        p.useNormalMap = glGetUniformLocation(id, "UseNormalMap");
        p.unlit = glGetUniformLocation(id, "Unlit");
        p.layerScreen = glGetUniformLocation(id, "LayerScreen");
        p.viewportSize = glGetUniformLocation(id, "ViewportSize");
        p.lightsBlock = glGetUniformBlockIndex(id, "LightBuffer");
        p.materialsBlock = glGetUniformBlockIndex(id, "MaterialBuffer");

        // fixed texture units: layers 0-3, normal map 4
        glUseProgram(id);
        for (int i = 0; i < MAX_TEXTURE_LAYERS; ++i)
            if (p.layerMap[i] >= 0) glUniform1i(p.layerMap[i], i);
        if (p.normalMap >= 0) glUniform1i(p.normalMap, MAX_TEXTURE_LAYERS);
        if (p.shadowMaps >= 0) {
            GLint units[MAX_SHADOW_LIGHTS];
            for (int i = 0; i < MAX_SHADOW_LIGHTS; ++i) units[i] = SHADOW_TEXTURE_UNIT + i;
            glUniform1iv(p.shadowMaps, MAX_SHADOW_LIGHTS, units);
        }
        if (p.shadowCubes >= 0) {
            GLint units[MAX_SHADOW_LIGHTS];
            for (int i = 0; i < MAX_SHADOW_LIGHTS; ++i) units[i] = SHADOW_CUBE_TEXTURE_UNIT + i;
            glUniform1iv(p.shadowCubes, MAX_SHADOW_LIGHTS, units);
        }
        if (p.lightsBlock != GL_INVALID_INDEX) glUniformBlockBinding(id, p.lightsBlock, 0);
        if (p.materialsBlock != GL_INVALID_INDEX) glUniformBlockBinding(id, p.materialsBlock, 1);
        programs.push_back(p);
    }

    // material slots; slot 0 holds a neutral fallback
    glGenBuffers(1, &materialBuffer);
    glBindBuffer(GL_UNIFORM_BUFFER, materialBuffer);
    std::vector<MaterialUniform> blank(MAX_MATERIAL_SLOTS, MaterialUniform{
        vmath::vec4(0.5f, 0.5f, 0.5f, 1.0f), vmath::vec4(0.5f, 0.5f, 0.5f, 1.0f),
        vmath::vec4(0.5f, 0.5f, 0.5f, 1.0f), 25.0f, {0.0f, 0.0f, 0.0f}});
    glBufferData(GL_UNIFORM_BUFFER, blank.size() * sizeof(MaterialUniform), blank.data(), GL_DYNAMIC_DRAW);

    // one sampler per wrap mode (indexed by TextureWrap)
    const GLint wraps[3] = {GL_REPEAT, GL_CLAMP_TO_EDGE, GL_MIRRORED_REPEAT};
    glGenSamplers(3, samplers);
    for (int i = 0; i < 3; ++i) {
        glSamplerParameteri(samplers[i], GL_TEXTURE_WRAP_S, wraps[i]);
        glSamplerParameteri(samplers[i], GL_TEXTURE_WRAP_T, wraps[i]);
        glSamplerParameteri(samplers[i], GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glSamplerParameteri(samplers[i], GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    }
}

int MaterialRenderer::slot_for(const Material& material) {
    auto it = slots.find(&material);
    if (it == slots.end()) {
        SlotInfo info;
        if (nextSlot < MAX_MATERIAL_SLOTS) {
            info.slot = nextSlot++;
        } else {
            info.slot = 0;   // out of slots: share the fallback slot (looks grey, but never out of range)
            if (!warnedFull) {
                fprintf(stderr, "MaterialRenderer: more than %d materials, extra ones use the fallback slot\n",
                        MAX_MATERIAL_SLOTS - 1);
                warnedFull = true;
            }
        }
        it = slots.emplace(&material, info).first;
    }
    SlotInfo& info = it->second;
    if (info.slot > 0 && (!info.uploaded || info.revision != material.revision)) {
        const MaterialAsset& d = material.data;
        const MaterialUniform u{d.ambient, d.diffuse, d.specular, d.shininess, {0.0f, 0.0f, 0.0f}};
        glBindBuffer(GL_UNIFORM_BUFFER, materialBuffer);
        glBufferSubData(GL_UNIFORM_BUFFER, info.slot * sizeof(MaterialUniform), sizeof(MaterialUniform), &u);
        info.uploaded = true;
        info.revision = material.revision;
    }
    return info.slot;
}

GLuint MaterialRenderer::texture_for(const std::string& relativePath) {
    if (relativePath.empty() || is_camera_texture_path(relativePath)) return 0;
    if (const auto it = textureCache.find(relativePath); it != textureCache.end()) return it->second;
    const int index = load_texture_file(MaterialLibrary::instance().to_full(relativePath));
    const GLuint id = index >= 0 ? TextureIDs[static_cast<size_t>(index)] : 0;
    if (!id) fprintf(stderr, "Texture not found: %s\n", relativePath.c_str());
    textureCache[relativePath] = id;
    return id;
}

void MaterialRenderer::forget_textures() {
    textureCache.clear();
}

void MaterialRenderer::bind_attribute(GLint location, GLuint mesh, int buffer, GLint components) {
    if (location < 0) return;
    glBindBuffer(GL_ARRAY_BUFFER, ObjBuffers[mesh][buffer]);
    glVertexAttribPointer(static_cast<GLuint>(location), components, GL_FLOAT, GL_FALSE, 0, nullptr);
    glEnableVertexAttribArray(static_cast<GLuint>(location));
}

void MaterialRenderer::draw(GLuint mesh, const Material& material, const vmath::mat4& modelMatrix, const ViewSetup& camera) {
    if (mesh == static_cast<GLuint>(-1) || mesh >= VAOs.size()) return;
    // unlit camera passes draw Phong materials with the flat SolidColor program (tinted by diffuse)
    const bool flatPhong = unlitPass && material.data.mode == MaterialMode::Phong;
    const int index = material_shader_index(flatPhong ? MaterialMode::SolidColor : material.data.mode);
    if (index < 0 || index >= static_cast<int>(programs.size())) return;
    const ProgramInfo& p = programs[static_cast<size_t>(index)];
    const MaterialAsset& d = material.data;

    glUseProgram(p.program);
    if (p.proj >= 0)   glUniformMatrix4fv(p.proj, 1, GL_FALSE, camera.proj);
    if (p.camera >= 0) glUniformMatrix4fv(p.camera, 1, GL_FALSE, camera.view);
    if (p.model >= 0)  glUniformMatrix4fv(p.model, 1, GL_FALSE, modelMatrix);
    if (p.normal >= 0) {
        const vmath::mat4 normalMatrix = modelMatrix.inverse().transpose();
        glUniformMatrix4fv(p.normal, 1, GL_FALSE, normalMatrix);
    }
    if (p.eye >= 0) glUniform3fv(p.eye, 1, camera.eye);
    if (p.tint >= 0) glUniform4fv(p.tint, 1, flatPhong ? d.diffuse : d.color);
    if (p.viewportSize >= 0) glUniform2f(p.viewportSize, static_cast<float>(camera.width), static_cast<float>(camera.height));

    if (p.lightsBlock != GL_INVALID_INDEX && frameLightBuffer)
        glBindBufferRange(GL_UNIFORM_BUFFER, 0, frameLightBuffer, 0, MAX_LIGHTS * sizeof(LightUniform));
    if (p.numLights >= 0) glUniform1i(p.numLights, frameLightBuffer ? frameLightCount : 0);
    if (p.lightSpace >= 0 && !frameLightSpace.empty())
        glUniformMatrix4fv(p.lightSpace, static_cast<GLsizei>(frameLightSpace.size()), GL_FALSE, frameLightSpace[0]);
    if (p.shadowMaps >= 0) {
        for (size_t i = 0; i < frameShadowTextures.size(); ++i) {
            glActiveTexture(GL_TEXTURE0 + SHADOW_TEXTURE_UNIT + static_cast<GLenum>(i));
            glBindTexture(GL_TEXTURE_2D, frameShadowTextures[i]);
        }
    }
    if (p.shadowCubes >= 0) {
        for (size_t i = 0; i < frameShadowCubes.size(); ++i) {
            if (!frameShadowCubes[i]) continue;
            glActiveTexture(GL_TEXTURE0 + SHADOW_CUBE_TEXTURE_UNIT + static_cast<GLenum>(i));
            glBindTexture(GL_TEXTURE_CUBE_MAP, frameShadowCubes[i]);
        }
    }
    if (p.shadowFar >= 0) {
        GLfloat far[MAX_SHADOW_LIGHTS] = {0.0f, 0.0f, 0.0f, 0.0f};
        for (size_t i = 0; i < frameShadowFar.size() && i < static_cast<size_t>(MAX_SHADOW_LIGHTS); ++i) far[i] = frameShadowFar[i];
        glUniform1fv(p.shadowFar, MAX_SHADOW_LIGHTS, far);
    }
    if (p.materialsBlock != GL_INVALID_INDEX) {
        const int slot = slot_for(material);
        glBindBufferRange(GL_UNIFORM_BUFFER, 1, materialBuffer, 0, MAX_MATERIAL_SLOTS * sizeof(MaterialUniform));
        if (p.material >= 0) glUniform1i(p.material, slot);
    }

    // texture layers + normal map, each with the sampler for its wrap mode
    if (p.numLayers >= 0) {
        GLint blends[MAX_TEXTURE_LAYERS] = {0, 0, 0, 0};
        GLfloat factors[MAX_TEXTURE_LAYERS] = {1, 1, 1, 1};
        GLint screen[MAX_TEXTURE_LAYERS] = {0, 0, 0, 0};
        int count = 0;
        for (const TextureLayer& layer : d.layers) {
            if (count >= MAX_TEXTURE_LAYERS) break;
            GLuint tex = 0;
            if (is_camera_texture_path(layer.texture)) {
                if (cameraImages) {
                    const CameraImage image = cameraImages(camera_name_from_path(layer.texture));
                    tex = image.texture;
                    screen[count] = image.screenSpace ? 1 : 0;
                }
            } else {
                tex = texture_for(layer.texture);
            }
            if (!tex) continue;
            glActiveTexture(GL_TEXTURE0 + count);
            glBindTexture(GL_TEXTURE_2D, tex);
            // camera images have no mipmaps: use the texture's own (linear, clamped) parameters
            glBindSampler(count, is_camera_texture_path(layer.texture) ? 0 : samplers[static_cast<int>(layer.wrap)]);
            blends[count] = static_cast<GLint>(layer.blend);
            factors[count] = layer.factor;
            ++count;
        }
        glUniform1i(p.numLayers, count);
        if (p.layerBlend >= 0)  glUniform1iv(p.layerBlend, MAX_TEXTURE_LAYERS, blends);
        if (p.layerFactor >= 0) glUniform1fv(p.layerFactor, MAX_TEXTURE_LAYERS, factors);
        if (p.layerScreen >= 0) glUniform1iv(p.layerScreen, MAX_TEXTURE_LAYERS, screen);
    }
    if (p.useNormalMap >= 0) {
        const GLuint normalTex = texture_for(d.normalMap);
        glUniform1i(p.useNormalMap, normalTex ? 1 : 0);
        if (normalTex) {
            glActiveTexture(GL_TEXTURE0 + MAX_TEXTURE_LAYERS);
            glBindTexture(GL_TEXTURE_2D, normalTex);
            glBindSampler(MAX_TEXTURE_LAYERS, samplers[static_cast<int>(d.normalWrap)]);
        }
    }
    if (p.unlit >= 0) glUniform1i(p.unlit, (d.unlit || unlitPass) ? 1 : 0);

    glBindVertexArray(VAOs[mesh]);
    bind_attribute(p.vPos, mesh, PosBuffer, posCoords);
    bind_attribute(p.vNorm, mesh, NormBuffer, normCoords);
    bind_attribute(p.vTex, mesh, TexBuffer, texCoords);
    bind_attribute(p.vTang, mesh, TangBuffer, 3);
    bind_attribute(p.vBiTang, mesh, BiTangBuffer, 3);
    glDrawArrays(GL_TRIANGLES, 0, numVertices[mesh]);

    // leave unit 0 sampler-free for the HUD and other passes
    for (int i = 0; i <= MAX_TEXTURE_LAYERS; ++i) glBindSampler(i, 0);
    glActiveTexture(GL_TEXTURE0);
}

void MaterialRenderer::set_frame_lights(GLuint lightBuffer, int count, const std::vector<vmath::mat4>& lightSpace,
                                        const std::vector<GLuint>& shadowTextures,
                                        const std::vector<GLuint>& cubeTextures, const std::vector<float>& shadowFar) {
    frameShadowCubes = cubeTextures;
    frameShadowFar = shadowFar;
    frameLightBuffer = lightBuffer;
    frameLightCount = count;
    frameLightSpace = lightSpace;
    frameShadowTextures = shadowTextures;
}

namespace {
    std::string read_text(const char* path) {
        std::ifstream in(path);
        std::stringstream ss;
        ss << in.rdbuf();
        return ss.str();
    }

    GLuint compile(GLenum type, const char* path, const std::string& defines) {
        std::string src = read_text(path);
        if (src.empty()) { fprintf(stderr, "Shader not found: %s\n", path); return 0; }
        // keep "#version" first and put the shared limits right after it
        const size_t eol = src.find('\n');
        src.insert(eol == std::string::npos ? src.size() : eol + 1, defines);
        const GLuint shader = glCreateShader(type);
        const char* text = src.c_str();
        glShaderSource(shader, 1, &text, nullptr);
        glCompileShader(shader);
        GLint ok = 0;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char log[2048];
            glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
            fprintf(stderr, "%s failed to compile:\n%s\n", path, log);
        }
        return shader;
    }
}

// Like LoadShaders, but injects MAX_LIGHTS / MAX_SHADOW_LIGHTS / MAX_MATERIALS from C++.
GLuint MaterialRenderer::build_program(const char* vertexPath, const char* fragmentPath) {
    const std::string defines = shader_defines() + "#define MAX_MATERIALS " + std::to_string(MAX_MATERIAL_SLOTS) + "\n";
    const GLuint vs = compile(GL_VERTEX_SHADER, vertexPath, defines);
    const GLuint fs = compile(GL_FRAGMENT_SHADER, fragmentPath, defines);
    const GLuint program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);
    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetProgramInfoLog(program, sizeof(log), nullptr, log);
        fprintf(stderr, "Program %s + %s failed to link:\n%s\n", vertexPath, fragmentPath, log);
    }
    glDeleteShader(vs);
    glDeleteShader(fs);
    return program;
}
