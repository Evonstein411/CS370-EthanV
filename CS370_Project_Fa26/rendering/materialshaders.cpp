#include "materialshaders.h"

const std::vector<MaterialShaderInfo>& material_shader_table() {
    static const std::vector<MaterialShaderInfo> TABLE = {
        { MaterialMode::SolidColor, "objectColor",    "../shaders/objectColor.vert",    "../shaders/objectColor.frag" },
        { MaterialMode::Phong,      "objectPhong",    "../shaders/objectPhong.vert",    "../shaders/objectPhong.frag" },
        { MaterialMode::Texture,    "objectPhongTex", "../shaders/objectPhongTex.vert", "../shaders/objectPhongTex.frag" },
    };
    return TABLE;
}

int material_shader_index(MaterialMode mode) {
    const auto& table = material_shader_table();
    for (size_t i = 0; i < table.size(); ++i)
        if (table[i].mode == mode) return static_cast<int>(i);
    return -1;
}

const MaterialShaderInfo* find_material_shader(MaterialMode mode) {
    const int i = material_shader_index(mode);
    return i < 0 ? nullptr : &material_shader_table()[static_cast<size_t>(i)];
}
