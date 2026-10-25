// render/textures.h
// TextureManager: loads every texture in the Phase 2 manifest, generates
// mipmaps, enables anisotropic filtering when available, and provides a magenta
// checker fallback for missing files.
#pragma once

#include <array>
#include <cstddef>
#include <string>

#include <GL/freeglut.h>

enum class TextureId {
    FloorConcrete,
    FloorLane,
    FloorHazard,
    FloorGrime,
    WallCorrugated,
    CeilingPanel,
    RackSteel,
    BoxCardboardA,
    BoxCardboardB,
    BoxCardboardC,
    BoxPriority,
    BoxElectronics,
    BoxRestock,
    BoxBiohazard,
    PalletWood,
    RobotBody,
    RobotTire,
    RobotWarning,
    ConveyorBelt,
    GlowSoft,
    HudFont,
    Count,
};

inline TextureId getBoxTextureId(std::uint8_t variant) {
    switch (variant % 7) {
        case 0: return TextureId::BoxCardboardA;
        case 1: return TextureId::BoxCardboardB;
        case 2: return TextureId::BoxCardboardC;
        case 3: return TextureId::BoxPriority;
        case 4: return TextureId::BoxElectronics;
        case 5: return TextureId::BoxRestock;
        case 6: return TextureId::BoxBiohazard;
        default: return TextureId::BoxCardboardA;
    }
}

struct TextureEntry {
    TextureId id;
    const char* key;
    const char* filename;
};

// Read-only access to the manifest for logging, debugging and future loaders.
// The returned array has textureManifestSize() entries.
const TextureEntry* textureManifestData();
std::size_t textureManifestSize();

class TextureManager {
public:
    TextureManager() = default;
    ~TextureManager() = default;

    // Loads all manifest textures. Returns the number that loaded successfully.
    // Missing files are reported and use the fallback texture; they never crash.
    std::size_t loadAll(const std::string& configuredDirectory);

    // Releases GL texture objects. Call while the GL context is current.
    void shutdown();

    void bind(TextureId id) const;
    void unbind() const;

    GLuint handle(TextureId id) const;
    const TextureEntry& entry(TextureId id) const;

    std::size_t loadedCount() const { return loadedCount_; }
    std::size_t failedCount() const { return failedCount_; }
    bool anisotropySupported() const { return anisotropySupported_; }
    float maxAnisotropy() const { return maxAnisotropy_; }

private:
    GLuint loadOne(const std::string& path, const TextureEntry& entry);
    GLuint createFallback();

    static std::size_t index(TextureId id) {
        return static_cast<std::size_t>(id);
    }

    std::array<GLuint, static_cast<std::size_t>(TextureId::Count)> textures_{};
    GLuint fallback_ = 0;
    std::size_t loadedCount_ = 0;
    std::size_t failedCount_ = 0;
    bool anisotropySupported_ = false;
    float maxAnisotropy_ = 1.0f;
};
