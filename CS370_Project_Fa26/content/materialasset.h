#ifndef CS370_FA26_MATERIALASSET_H
#define CS370_FA26_MATERIALASSET_H

#include <iosfwd>
#include <string>
#include <utility>
#include <vector>
#include "../common/vmath.h"

// .dfmat material file, version 2.
//
//   DESERTFOX_MATERIAL 2
//   name <text, spaces allowed>
//   mode SolidColor | Phong | Texture
//   unlit 0 | 1                       Texture: 1 = flat texture colour, no lighting
//   color r g b a                     SolidColor colour; tint multiplied into Texture
//   ambient r g b a                   Phong and lit Texture
//   diffuse r g b a
//   specular r g b a
//   shininess s
//   layer <blend> <factor> <wrap> <texture path>   Texture: up to 4, first line is the base layer
//   normalmap <wrap> <texture path>                Texture: optional tangent-space normal map
//
//   blend = mix | multiply | add      (how a layer combines with the layers below, scaled by factor)
//   wrap  = repeat | clamp | mirrored
//   texture paths are relative to the assets folder ("textures/brick.jpeg") and end the line,
//   so they may contain spaces.
//
// One "key values..." pair per line, '#' starts a comment. Unknown keys are kept verbatim in
// extraFields and written back, so files from newer versions survive a load/save.
enum class MaterialMode { SolidColor, Phong, Texture };
enum class LayerBlend { Mix, Multiply, Add };
enum class TextureWrap { Repeat, Clamp, Mirrored };

inline constexpr int MAX_TEXTURE_LAYERS = 4;

const char* material_mode_name(MaterialMode mode);
bool material_mode_from_name(const std::string& name, MaterialMode& out);
const char* layer_blend_name(LayerBlend blend);
bool layer_blend_from_name(const std::string& name, LayerBlend& out);
const char* texture_wrap_name(TextureWrap wrap);
bool texture_wrap_from_name(const std::string& name, TextureWrap& out);

const std::vector<std::string>& material_mode_names();
const std::vector<std::string>& layer_blend_names();
const std::vector<std::string>& texture_wrap_names();

struct TextureLayer {
    std::string texture;                 // relative asset path
    LayerBlend blend = LayerBlend::Mix;
    float factor = 1.0f;
    TextureWrap wrap = TextureWrap::Repeat;

    bool operator==(const TextureLayer& o) const {
        return texture == o.texture && blend == o.blend && factor == o.factor && wrap == o.wrap;
    }
};

struct MaterialAsset {
    static constexpr int FORMAT_VERSION = 2;

    std::string name = "material";
    MaterialMode mode = MaterialMode::Phong;
    bool unlit = false;
    vmath::vec4 color{1.0f, 1.0f, 1.0f, 1.0f};
    vmath::vec4 ambient{0.2f, 0.2f, 0.2f, 1.0f};
    vmath::vec4 diffuse{0.8f, 0.8f, 0.8f, 1.0f};
    vmath::vec4 specular{0.5f, 0.5f, 0.5f, 1.0f};
    float shininess = 25.0f;
    std::vector<TextureLayer> layers;    // at most MAX_TEXTURE_LAYERS
    std::string normalMap;               // relative asset path, empty = none
    TextureWrap normalWrap = TextureWrap::Repeat;
    std::vector<std::pair<std::string, std::string>> extraFields;   // key, rest of line

    bool save(const std::string& path) const;
    bool load(const std::string& path);
    void write_to(std::ostream& out) const;
    bool read_from(std::istream& in);
};

#endif // CS370_FA26_MATERIALASSET_H
