#include "materialasset.h"

#include <fstream>
#include <sstream>

namespace {
    constexpr const char* HEADER = "DESERTFOX_MATERIAL";
    const char* MODE_NAMES[] = {"SolidColor", "Phong", "Texture"};

    std::string trim(const std::string& s) {
        const size_t a = s.find_first_not_of(" \t\r\n");
        const size_t b = s.find_last_not_of(" \t\r\n");
        return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
    }

    void write_vec4(std::ostream& out, const char* key, const vmath::vec4& v) {
        out << key << " " << v[0] << " " << v[1] << " " << v[2] << " " << v[3] << "\n";
    }

    void read_vec4(std::istream& in, vmath::vec4& v) { in >> v[0] >> v[1] >> v[2] >> v[3]; }
}

const char* material_mode_name(MaterialMode mode) {
    return MODE_NAMES[static_cast<int>(mode)];
}

bool material_mode_from_name(const std::string& name, MaterialMode& out) {
    for (int i = 0; i < 3; ++i)
        if (name == MODE_NAMES[i]) { out = static_cast<MaterialMode>(i); return true; }
    return false;
}

void MaterialAsset::write_to(std::ostream& out) const {
    out << HEADER << " " << FORMAT_VERSION << "\n";
    out << "name " << name << "\n";
    out << "mode " << material_mode_name(mode) << "\n";
    write_vec4(out, "color", color);
    write_vec4(out, "ambient", ambient);
    write_vec4(out, "diffuse", diffuse);
    write_vec4(out, "specular", specular);
    out << "shininess " << shininess << "\n";
    for (const auto& t : textures)
        out << "texture " << t << "\n";
    for (const auto& [key, value] : extraFields)
        out << key << " " << value << "\n";
}

bool MaterialAsset::read_from(std::istream& in) {
    std::string line;
    if (!std::getline(in, line) || trim(line).rfind(HEADER, 0) != 0) return false;

    *this = MaterialAsset{};
    textures.clear();
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        std::istringstream iss(line);
        std::string key;
        iss >> key;
        std::string rest;
        std::getline(iss >> std::ws, rest);
        std::istringstream values(rest);

        if (key == "name")           name = rest;
        else if (key == "mode")      { if (!material_mode_from_name(rest, mode)) extraFields.emplace_back(key, rest); }
        else if (key == "color")     read_vec4(values, color);
        else if (key == "ambient")   read_vec4(values, ambient);
        else if (key == "diffuse")   read_vec4(values, diffuse);
        else if (key == "specular")  read_vec4(values, specular);
        else if (key == "shininess") values >> shininess;
        else if (key == "texture")   textures.push_back(rest);
        else                         extraFields.emplace_back(key, rest);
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
