#ifndef CS370_FA26_MATERIALSHADERS_H
#define CS370_FA26_MATERIALSHADERS_H

#include <vector>
#include "../content/materialasset.h"

// Which shader program draws each material mode. One row per mode: adding a mode means
// adding a row (and its shader files). The renderer binds attributes and uniforms by name,
// so a shader only needs to declare what it uses.
struct MaterialShaderInfo {
    MaterialMode mode;
    const char* name;
    const char* vertexShader;     // relative to bin/
    const char* fragmentShader;
};

const std::vector<MaterialShaderInfo>& material_shader_table();
const MaterialShaderInfo* find_material_shader(MaterialMode mode);
int material_shader_index(MaterialMode mode);   // row index, -1 if missing

#endif // CS370_FA26_MATERIALSHADERS_H
