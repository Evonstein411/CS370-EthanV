#ifndef TEXTURE_H
#define TEXTURE_H

#include <string>
#include <algorithm>
#include <cstring>
#include <vector>
#include <filesystem>
#include "../common/textureutils.h"
#include "../content/assetpaths.h"

#include "../../common/stb_truetype.h"

//Files
inline const std::string fontFile = std::string(FONTS_DIR) + "/Roboto-Regular.ttf";
namespace fs = std::filesystem;
// Textures
enum Textures {Blank};

inline std::vector<std::string> textureNames;
inline std::vector<GLuint> TextureIDs;
inline GLuint fontTextureID = 0;

inline stbtt_bakedchar glyphs[96];

//function forward decs
void build_font();
void build_textures();
void scan_textures(const std::string& folder = TEXTURES_DIR);

inline int add_texture_file(const std::string& path) {
    if (path.empty() || !fs::exists(path))
        return -1;

    const fs::path src(path);
    const fs::path destDir = TEXTURES_DIR;
    if (!fs::exists(destDir))
        fs::create_directories(destDir);

    // don't clobber blank or an existing file of the same name
    fs::path dest = destDir / src.filename();
    if (dest.stem() == "blank" || fs::exists(dest)) {
        int n = 1;
        fs::path candidate;
        do {
            candidate = destDir / (src.stem().string() + "_" + std::to_string(n) + src.extension().string());
            n++;
        } while (fs::exists(candidate));
        dest = candidate;
    }

    std::error_code ec;
    fs::copy_file(src, dest, ec);
    if (ec)
        return -1;

    GLuint id;
    glGenTextures(1, &id);
    load_texture(dest.string().c_str(), id,
                 GL_LINEAR, GL_LINEAR_MIPMAP_LINEAR,
                 GL_REPEAT, GL_REPEAT, true, false);

    textureNames.push_back(dest.stem().string());
    TextureIDs.push_back(id);
    return static_cast<int>(TextureIDs.size()) - 1;
}

inline void scan_textures(const std::string& folder) {
    textureNames.clear();
    TextureIDs.clear();

    // Blank always at index 0
    textureNames.emplace_back("blank");
    GLuint blankID;
    glGenTextures(1, &blankID);
    load_texture((std::string(TEXTURES_DIR) + "/blank.png").c_str(), blankID, GL_LINEAR, GL_LINEAR_MIPMAP_LINEAR, GL_REPEAT, GL_REPEAT, true, false);
    TextureIDs.push_back(blankID);

    //return if not a folder/does not exist
     if (!fs::exists(folder) || !fs::is_directory(folder))
        return;

    //go through each file
    for (const auto& entry : fs::directory_iterator(folder)) {
        if (!entry.is_regular_file()) {
            continue;
        }

        const fs::path& p = entry.path();
        std::string ext = p.extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

        if (ext != ".png" && ext != ".jpg" && ext != ".jpeg") {
            continue;
        }

        std::string stem = p.stem().string();
        if (stem == "blank") {
            continue;
        }

        GLuint id;
        glGenTextures(1, &id);
        load_texture(p.string().c_str(), id, GL_LINEAR, GL_LINEAR_MIPMAP_LINEAR, GL_REPEAT, GL_REPEAT, true, false);
        textureNames.push_back(stem);
        TextureIDs.push_back(id);

    }
}



inline void build_textures( ) {

    glActiveTexture(GL_TEXTURE0);
    scan_textures();

    // Font remains a special baked atlas (not in the selectable list)
    build_font();


}

inline void build_font() {
    FILE* f = fopen(fontFile.c_str(), "rb");
    if (!f) { fprintf(stderr, "ERROR: font file missing\n"); return; }
    fseek(f, 0, SEEK_END);
    const long size = ftell(f);
    rewind(f);
    auto* ttf = new unsigned char[size];
    fread(ttf, 1, size, f);
    fclose(f);

    constexpr int W = 512, H = 512;
    auto* pixels = new unsigned char[W * H];
    memset(pixels, 0, W * H);
    stbtt_BakeFontBitmap(ttf, 0, 32.0f, pixels, W, H, 32, 96, glyphs);

    glGenTextures(1, &fontTextureID);
    glBindTexture(GL_TEXTURE_2D, fontTextureID);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, W, H, 0, GL_RED, GL_UNSIGNED_BYTE, pixels);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    delete[] ttf;
    delete[] pixels;
}

int find_texture(const std::string& name);

// Registers a texture that already lives in the assets folder (no copy). Returns its index;
// an already registered name returns the existing index.
inline int load_texture_file(const std::string& path) {
    const std::string stem = fs::path(path).stem().string();
    if (const int existing = find_texture(stem); existing >= 0) return existing;
    if (!fs::exists(path)) return -1;
    GLuint id;
    glGenTextures(1, &id);
    load_texture(path.c_str(), id, GL_LINEAR, GL_LINEAR_MIPMAP_LINEAR, GL_REPEAT, GL_REPEAT, true, false);
    textureNames.push_back(stem);
    TextureIDs.push_back(id);
    return static_cast<int>(TextureIDs.size()) - 1;
}

inline int find_texture(const std::string& name) {
    for (int i = 0; i < static_cast<int>(textureNames.size()); ++i)
        if (textureNames[i] == name) return i;
    return -1;
}

#endif //TEXTURE_H