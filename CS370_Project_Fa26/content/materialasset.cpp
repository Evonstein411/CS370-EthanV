#include "materialasset.h"

#include <fstream>
#include <sstream>

namespace {
    constexpr const char* HEADER = "DESERTFOX_MATERIAL";

    std::string trim(const std::string& s) {
        const size_t a = s.find_first_not_of(" \t\r\n");
        const size_t b = s.find_last_not_of(" \t\r\n");
        return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
    }

    void write_vec4(std::ostream& out, const char* key, const vmath::vec4& v) {
        out << key << " " << v[0] << " " << v[1] << " " << v[2] << " " << v[3] << "\n";
    }

    void read_vec4(std::istream& in, vmath::vec4& v) { in >> v[0] >> v[1] >> v[2] >> v[3]; }

    template<typename E>
    bool from_names(const std::vector<std::string>& names, const std::string& name, E& out) {
        for (size_t i = 0; i < names.size(); ++i)
            if (names[i] == name) { out = static_cast<E>(i); return true; }
        return false;
    }

    std::string rest_of(std::istream& in) {
        std::string rest;
        std::getline(in >> std::ws, rest);
        return trim(rest);
    }
}

const std::vector<std::string>& material_mode_names() {
    static const std::vector<std::string> NAMES = {"SolidColor", "Phong", "Texture"};
    return NAMES;
}
const std::vector<std::string>& layer_blend_names() {
    static const std::vector<std::string> NAMES = {"mix", "multiply", "add"};
    return NAMES;
}
const std::vector<std::string>& texture_wrap_names() {
    static const std::vector<std::string> NAMES = {"repeat", "clamp", "mirrored"};
    return NAMES;
}

const char* material_mode_name(MaterialMode mode) { return material_mode_names()[static_cast<int>(mode)].c_str(); }
bool material_mode_from_name(const std::string& name, MaterialMode& out) { return from_names(material_mode_names(), name, out); }
const char* layer_blend_name(LayerBlend blend) { return layer_blend_names()[static_cast<int>(blend)].c_str(); }
bool layer_blend_from_name(const std::string& name, LayerBlend& out) { return from_names(layer_blend_names(), name, out); }
const char* texture_wrap_name(TextureWrap wrap) { return texture_wrap_names()[static_cast<int>(wrap)].c_str(); }
bool texture_wrap_from_name(const std::string& name, TextureWrap& out) { return from_names(texture_wrap_names(), name, out); }

void MaterialAsset::write_to(std::ostream& out) const {
    out << HEADER << " " << FORMAT_VERSION << "\n";
    out << "name " << name << "\n";
    out << "mode " << material_mode_name(mode) << "\n";
    out << "unlit " << (unlit ? 1 : 0) << "\n";
    write_vec4(out, "color", color);
    write_vec4(out, "ambient", ambient);
    write_vec4(out, "diffuse", diffuse);
    write_vec4(out, "specular", specular);
    out << "shininess " << shininess << "\n";
    for (const auto& l : layers)
        out << "layer " << layer_blend_name(l.blend) << " " << l.factor << " "
            << texture_wrap_name(l.wrap) << " " << l.texture << "\n";
    if (!normalMap.empty())
        out << "normalmap " << texture_wrap_name(normalWrap) << " " << normalMap << "\n";
    for (const auto& [key, value] : extraFields)
        out << key << " " << value << "\n";
}

bool MaterialAsset::read_from(std::istream& in) {
    std::string line;
    if (!std::getline(in, line) || trim(line).rfind(HEADER, 0) != 0) return false;

    *this = MaterialAsset{};
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        std::istringstream iss(line);
        std::string key;
        iss >> key;

        if (key == "name")           name = rest_of(iss);
        else if (key == "mode")      { const std::string v = rest_of(iss); if (!material_mode_from_name(v, mode)) extraFields.emplace_back(key, v); }
        else if (key == "unlit")     { int u = 0; iss >> u; unlit = u != 0; }
        else if (key == "color")     read_vec4(iss, color);
        else if (key == "ambient")   read_vec4(iss, ambient);
        else if (key == "diffuse")   read_vec4(iss, diffuse);
        else if (key == "specular")  read_vec4(iss, specular);
        else if (key == "shininess") iss >> shininess;
        else if (key == "layer" && static_cast<int>(layers.size()) < MAX_TEXTURE_LAYERS) {
            TextureLayer l;
            std::string blend, wrap;
            iss >> blend >> l.factor >> wrap;
            layer_blend_from_name(blend, l.blend);
            texture_wrap_from_name(wrap, l.wrap);
            l.texture = rest_of(iss);
            if (!l.texture.empty()) layers.push_back(l);
        }
        else if (key == "normalmap") {
            std::string wrap;
            iss >> wrap;
            texture_wrap_from_name(wrap, normalWrap);
            normalMap = rest_of(iss);
        }
        else extraFields.emplace_back(key, rest_of(iss));
    }
    return true;
}

bool MaterialAsset::save(const std::string& path) const {
    std::ofstream out(path);
    if (!out) return false;
    write_to(out);
    return static_cast<bool>(out);
}

bool MaterialAsset::load(const std::string& path) {
    std::ifstream in(path);
    return in && read_from(in);
}
