// render/truck_shader.h
// Custom GLSL shader program for high-fidelity delivery truck rendering:
// - Multi-layer automotive clearcoat paint with metallic fleck & Fresnel reflection
// - High-mirror polished chrome with environment reflection on exhaust & grille
// - Extruded corrugated aluminum anisotropic shading on cargo trailer body
// - Dark matte rubber on heavy tires and dock bumpers
// - Tinted automotive glass with sky/ground reflection on windshield and side windows
// - Self-illuminating pulsing LED glow on tail lights, backup lamps, and headlights
#pragma once

#include <cstdint>

enum class TruckMaterial : int {
    Default = -1,
    Paint = 0,             // Automotive Clearcoat Enamel (Cab body)
    Chrome = 1,            // Mirror Polished Chrome (Exhaust stacks, grille, bumper, hubcaps)
    TrailerAluminum = 2,   // Brushed Corrugated Aluminum (Trailer panels, roof, shutter)
    Rubber = 3,            // Heavy-Duty Matte Rubber (Tires, dock bumpers)
    Glass = 4,             // Tinted Automotive Glass with Fresnel Reflection (Windshield, windows)
    Emissive = 5,          // Self-illuminated LED lamps (Tail lights, reverse lamps, headlights)
    CargoFloor = 6,        // Industrial Diamond-Plate Steel (Trailer bed floor)
    InteriorWall = 7       // Galvanized Steel Trailer Interior with E-Track rails & scuff liner
};

class TruckShader {
public:
    TruckShader();
    ~TruckShader();

    // Dynamically resolves GLSL function pointers, compiles and links truck shader program.
    // Falls back gracefully if driver does not support OpenGL 2.0 shaders.
    bool init();
    void shutdown();

    bool isAvailable() const { return program_ != 0 && initialized_; }

    void bind() const;
    void unbind() const;

    void setMaterial(TruckMaterial material) const;
    void setCustomColor(float r, float g, float b, float a = 1.0f) const;
    void setUseTexture(bool useTexture) const;
    void setTime(float timeSeconds) const;
    void setBraking(float intensity) const;
    void setReversing(float intensity) const;

private:
    bool initialized_ = false;
    unsigned int program_ = 0;
    unsigned int vertShader_ = 0;
    unsigned int fragShader_ = 0;

    int locMaterialType_ = -1;
    int locUseTexture_ = -1;
    int locTexture_ = -1;
    int locCustomColor_ = -1;
    int locTime_ = -1;
    int locBrakeIntensity_ = -1;
    int locReverseIntensity_ = -1;
};
