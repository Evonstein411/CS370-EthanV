#ifndef CS370_FA26_MATERIALASSET_H
#define CS370_FA26_MATERIALASSET_H

#include <iosfwd>
#include <string>
#include <utility>
#include <vector>
#include "../common/vmath.h"

// .dfmat material file, version 1 (placeholder spec; phase 3 extends it).
//
//   DESERTFOX_MATERIAL 1
//   name <text, spaces allowed>
//   mode SolidColor | Phong | Texture
//   color r g b a                 SolidColor tint
//   ambient r g b a               Phong
//   diffuse r g b a
//   specular r g b a
//   shininess s
//   texture <texture name>        one line per texture slot, in order
//
// One "key values..." pair per line, '#' starts a comment. Unknown keys are kept verbatim
// in extraFields and written back, so newer files survive a load/save by older code.
enum class MaterialMode { SolidColor, Phong, Texture };

const char* material_mode_name(MaterialMode mode);
bool material_mode_from_name(const std::string& name, MaterialMode& out);

struct MaterialAsset {
    static constexpr int FORMAT_VERSION = 1;

    std::string name = "material";
    MaterialMode mode = MaterialMode::Phong;
    vmath::vec4 color{1.0f, 1.0f, 1.0f, 1.0f};
    vmath::vec4 ambient{0.2f, 0.2f, 0.2f, 1.0f};
    vmath::vec4 diffuse{0.8f, 0.8f, 0.8f, 1.0f};
    vmath::vec4 specular{0.5f, 0.5f, 0.5f, 1.0f};
    float shininess = 25.0f;
    std::vector<std::string> textures;
    std::vector<std::pair<std::string, std::string>> extraFields;   // key, rest of line

    bool save(const std::string& path) const;
    bool load(const std::string& path);
    void write_to(std::ostream& out) const;
    bool read_from(std::istream& in);
};

#endif // CS370_FA26_MATERIALASSET_H
