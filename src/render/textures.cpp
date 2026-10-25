// render/textures.cpp
#include "render/textures.h"

#include <GL/glu.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <iterator>

#if defined(_MSC_VER)
#pragma warning(push, 0)
#endif
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

// Windows' OpenGL 1.1 header does not declare the anisotropic-filtering enums.
#ifndef GL_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_TEXTURE_MAX_ANISOTROPY_EXT 0x84FE
#endif
#ifndef GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT 0x84FF
#endif

namespace {

constexpr TextureEntry kManifest[] = {
    {TextureId::FloorConcrete, "floor_concrete", "floor_concrete.png"},
    {TextureId::FloorLane, "floor_lane", "floor_lane.png"},
    {TextureId::FloorHazard, "floor_hazard", "floor_hazard.png"},
    {TextureId::FloorGrime, "floor_grime", "floor_grime.png"},
    {TextureId::WallCorrugated, "wall_corrugated", "wall_corrugated.png"},
    {TextureId::CeilingPanel, "ceiling_panel", "ceiling_panel.png"},
    {TextureId::RackSteel, "rack_steel", "rack_steel.png"},
    {TextureId::BoxCardboardA, "box_cardboard_a", "box_cardboard_a.png"},
    {TextureId::BoxCardboardB, "box_cardboard_b", "box_cardboard_b.png"},
    {TextureId::BoxCardboardC, "box_cardboard_c", "box_cardboard_c.png"},
    {TextureId::BoxPriority, "box_priority", "box_priority.png"},
    {TextureId::BoxElectronics, "box_electronics", "box_electronics.png"},
    {TextureId::BoxRestock, "box_restock", "box_restock.png"},
    {TextureId::BoxBiohazard, "box_biohazard", "box_biohazard.png"},
    {TextureId::PalletWood, "pallet_wood", "pallet_wood.png"},
    {TextureId::RobotBody, "robot_body", "robot_body.png"},
    {TextureId::RobotTire, "robot_tire", "robot_tire.png"},
    {TextureId::RobotWarning, "robot_warning", "robot_warning.png"},
    {TextureId::ConveyorBelt, "conveyor_belt", "conveyor_belt.png"},
    {TextureId::GlowSoft, "glow_soft", "glow_soft.png"},
    {TextureId::HudFont, "hud_font", "hud_font.png"},
};

static_assert(std::size(kManifest) == static_cast<std::size_t>(TextureId::Count),
              "Texture manifest and TextureId enum are out of sync");

}  // namespace

const TextureEntry* textureManifestData() {
    return kManifest;
}

std::size_t textureManifestSize() {
    return std::size(kManifest);
}

namespace {

std::string resolveDirectory(const std::string& configured) {
    std::error_code error;
    const std::array<std::string, 4> candidates = {
        configured,
        "../" + configured,
        "../../" + configured,
        "../../../" + configured,
    };
    for (const std::string& candidate : candidates) {
        if (std::filesystem::is_directory(candidate, error)) {
            return candidate;
        }
    }
    return configured;
}

}  // namespace

std::size_t TextureManager::loadAll(const std::string& configuredDirectory) {
    shutdown();
    stbi_set_flip_vertically_on_load(1);

    const char* extensions = reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
    anisotropySupported_ = extensions != nullptr &&
                           std::strstr(extensions, "GL_EXT_texture_filter_anisotropic") != nullptr;
    if (anisotropySupported_) {
        glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &maxAnisotropy_);
        maxAnisotropy_ = std::min(std::max(maxAnisotropy_, 1.0f), 8.0f);
    } else {
        maxAnisotropy_ = 1.0f;
    }

    const std::string directory = resolveDirectory(configuredDirectory);
    std::printf("[tex] directory      : %s\n", directory.c_str());
    if (anisotropySupported_) {
        std::printf("[tex] anisotropy     : %.1fx\n", static_cast<double>(maxAnisotropy_));
    } else {
        std::printf("[tex] anisotropy     : unavailable (mipmaps still enabled)\n");
    }

    fallback_ = createFallback();

    for (const TextureEntry& item : kManifest) {
        const std::string path = directory + "/" + item.filename;
        const GLuint texture = loadOne(path, item);
        if (texture != 0) {
            textures_[index(item.id)] = texture;
            ++loadedCount_;
        } else {
            textures_[index(item.id)] = fallback_;
            ++failedCount_;
        }
    }

    std::printf("[tex] loaded %zu/%zu textures; %zu fallback(s)\n",
                loadedCount_, std::size(kManifest), failedCount_);
    std::fflush(stdout);
    return loadedCount_;
}

GLuint TextureManager::loadOne(const std::string& path, const TextureEntry& item) {
    int width = 0;
    int height = 0;
    int channels = 0;
    unsigned char* pixels = stbi_load(path.c_str(), &width, &height, &channels, 4);
    if (pixels == nullptr) {
        std::fprintf(stderr,
                     "[tex] WARNING: %s (%s) -> magenta checker fallback\n",
                     path.c_str(), stbi_failure_reason() ? stbi_failure_reason() : "load failed");
        return 0;
    }

    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    if (anisotropySupported_) {
        glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, maxAnisotropy_);
    }

    const int mipResult = gluBuild2DMipmaps(GL_TEXTURE_2D, GL_RGBA, width, height,
                                            GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    stbi_image_free(pixels);

    if (mipResult != 0) {
        std::fprintf(stderr, "[tex] WARNING: mipmap build failed for %s (GLU error %d)\n",
                     path.c_str(), mipResult);
        glDeleteTextures(1, &texture);
        return 0;
    }

    std::printf("[tex] %-20s %4dx%-4d %s\n",
                item.key, width, height,
                anisotropySupported_ ? "mipmapped + anisotropic" : "mipmapped");
    return texture;
}

GLuint TextureManager::createFallback() {
    constexpr int kSize = 64;
    constexpr int kCell = 8;
    std::array<unsigned char, kSize * kSize * 4> pixels{};

    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const bool magenta = ((x / kCell) + (y / kCell)) % 2 == 0;
            const std::size_t offset = static_cast<std::size_t>((y * kSize + x) * 4);
            pixels[offset + 0] = magenta ? 255 : 24;
            pixels[offset + 1] = 0;
            pixels[offset + 2] = magenta ? 255 : 24;
            pixels[offset + 3] = 255;
        }
    }

    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gluBuild2DMipmaps(GL_TEXTURE_2D, GL_RGBA, kSize, kSize,
                      GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    return texture;
}

void TextureManager::shutdown() {
    for (GLuint& texture : textures_) {
        if (texture != 0 && texture != fallback_) {
            glDeleteTextures(1, &texture);
        }
        texture = 0;
    }
    if (fallback_ != 0) {
        glDeleteTextures(1, &fallback_);
        fallback_ = 0;
    }
    loadedCount_ = 0;
    failedCount_ = 0;
    anisotropySupported_ = false;
    maxAnisotropy_ = 1.0f;
}

void TextureManager::bind(TextureId id) const {
    const GLuint texture = handle(id);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
}

void TextureManager::unbind() const {
    glDisable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);
}

GLuint TextureManager::handle(TextureId id) const {
    const GLuint texture = textures_[index(id)];
    return texture != 0 ? texture : fallback_;
}

const TextureEntry& TextureManager::entry(TextureId id) const {
    return kManifest[index(id)];
}
