// render/truck_shader.cpp
#include "render/truck_shader.h"

#include <cstdio>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#include <GL/gl.h>
#else
#include <GL/gl.h>
#include <GL/glx.h>
#endif

namespace {

#ifndef GL_VERTEX_SHADER
#define GL_VERTEX_SHADER 0x8B31
#endif
#ifndef GL_FRAGMENT_SHADER
#define GL_FRAGMENT_SHADER 0x8B30
#endif
#ifndef GL_COMPILE_STATUS
#define GL_COMPILE_STATUS 0x8B81
#endif
#ifndef GL_LINK_STATUS
#define GL_LINK_STATUS 0x8B82
#endif
#ifndef GL_INFO_LOG_LENGTH
#define GL_INFO_LOG_LENGTH 0x8B84
#endif

typedef char GLchar;

typedef GLuint (APIENTRY *PFNGLCREATESHADERPROC)(GLenum type);
typedef void (APIENTRY *PFNGLSHADERSOURCEPROC)(GLuint shader, GLsizei count, const GLchar* const* string, const GLint* length);
typedef void (APIENTRY *PFNGLCOMPILESHADERPROC)(GLuint shader);
typedef void (APIENTRY *PFNGLGETSHADERIVPROC)(GLuint shader, GLenum pname, GLint* params);
typedef void (APIENTRY *PFNGLGETSHADERINFOLOGPROC)(GLuint shader, GLsizei bufSize, GLsizei* length, GLchar* infoLog);
typedef void (APIENTRY *PFNGLDELETESHADERPROC)(GLuint shader);

typedef GLuint (APIENTRY *PFNGLCREATEPROGRAMPROC)(void);
typedef void (APIENTRY *PFNGLATTACHSHADERPROC)(GLuint program, GLuint shader);
typedef void (APIENTRY *PFNGLLINKPROGRAMPROC)(GLuint program);
typedef void (APIENTRY *PFNGLGETPROGRAMIVPROC)(GLuint program, GLenum pname, GLint* params);
typedef void (APIENTRY *PFNGLGETPROGRAMINFOLOGPROC)(GLuint program, GLsizei bufSize, GLsizei* length, GLchar* infoLog);
typedef void (APIENTRY *PFNGLUSEPROGRAMPROC)(GLuint program);
typedef void (APIENTRY *PFNGLDELETEPROGRAMPROC)(GLuint program);

typedef GLint (APIENTRY *PFNGLGETUNIFORMLOCATIONPROC)(GLuint program, const GLchar* name);
typedef void (APIENTRY *PFNGLUNIFORM1IPROC)(GLint location, GLint v0);
typedef void (APIENTRY *PFNGLUNIFORM1FPROC)(GLint location, GLfloat v0);
typedef void (APIENTRY *PFNGLUNIFORM4FPROC)(GLint location, GLfloat v0, GLfloat v1, GLfloat v2, GLfloat v3);

PFNGLCREATESHADERPROC       glCreateShader_       = nullptr;
PFNGLSHADERSOURCEPROC       glShaderSource_       = nullptr;
PFNGLCOMPILESHADERPROC      glCompileShader_      = nullptr;
PFNGLGETSHADERIVPROC        glGetShaderiv_        = nullptr;
PFNGLGETSHADERINFOLOGPROC   glGetShaderInfoLog_   = nullptr;
PFNGLDELETESHADERPROC       glDeleteShader_       = nullptr;

PFNGLCREATEPROGRAMPROC      glCreateProgram_      = nullptr;
PFNGLATTACHSHADERPROC       glAttachShader_       = nullptr;
PFNGLLINKPROGRAMPROC        glLinkProgram_        = nullptr;
PFNGLGETPROGRAMIVPROC       glGetProgramiv_       = nullptr;
PFNGLGETPROGRAMINFOLOGPROC  glGetProgramInfoLog_  = nullptr;
PFNGLUSEPROGRAMPROC         glUseProgram_         = nullptr;
PFNGLDELETEPROGRAMPROC      glDeleteProgram_      = nullptr;

PFNGLGETUNIFORMLOCATIONPROC glGetUniformLocation_ = nullptr;
PFNGLUNIFORM1IPROC          glUniform1i_          = nullptr;
PFNGLUNIFORM1FPROC          glUniform1f_          = nullptr;
PFNGLUNIFORM4FPROC          glUniform4f_          = nullptr;

template <typename T>
T getGLProc(const char* name) {
#ifdef _WIN32
    PROC p = wglGetProcAddress(name);
    if (!p || p == (PROC)0x1 || p == (PROC)0x2 || p == (PROC)0x3 || p == (PROC)-1) {
        static HMODULE hOpengl32 = GetModuleHandleA("opengl32.dll");
        if (hOpengl32) {
            p = GetProcAddress(hOpengl32, name);
        }
    }
    return reinterpret_cast<T>(p);
#else
    return reinterpret_cast<T>(glXGetProcAddress(reinterpret_cast<const GLubyte*>(name)));
#endif
}

const char* kTruckVertexShaderSource = R"(#version 120
varying vec3 vNormal;
varying vec3 vWorldPos;
varying vec3 vViewDir;
varying vec2 vTexCoord;
varying vec4 vColor;

void main() {
    vTexCoord = gl_MultiTexCoord0.xy;
    vColor = gl_Color;

    // View/Eye space normal and direction
    vNormal = normalize(gl_NormalMatrix * gl_Normal);
    vec4 viewPos = gl_ModelViewMatrix * gl_Vertex;
    vViewDir = normalize(-viewPos.xyz);
    vWorldPos = gl_Vertex.xyz;

    gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;
}
)";

const char* kTruckFragmentShaderSource = R"(#version 120
uniform int uMaterialType;      // 0: Paint, 1: Chrome, 2: Trailer, 3: Rubber, 4: Glass, 5: Emissive, 6: CargoFloor, 7: InteriorWall
uniform int uUseTexture;
uniform sampler2D uTexture;
uniform vec4 uCustomColor;
uniform float uTime;
uniform float uBrakeIntensity;
uniform float uReverseIntensity;

varying vec3 vNormal;
varying vec3 vWorldPos;
varying vec3 vViewDir;
varying vec2 vTexCoord;
varying vec4 vColor;

// Procedural pseudo-random hash for metallic sparkle
float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453123);
}

void main() {
    vec3 N = normalize(vNormal);
    vec3 V = normalize(vViewDir);

    // Directional key light in view space (upper-left front key angle)
    vec3 L = normalize(vec3(0.38, 0.78, 0.50));
    vec3 H = normalize(L + V);

    float NdotL = max(dot(N, L), 0.0);
    float NdotV = max(dot(N, V), 0.001);
    float NdotH = max(dot(N, H), 0.0);

    // Sample texture if enabled
    vec4 texColor = (uUseTexture != 0) ? texture2D(uTexture, vTexCoord) : vec4(1.0);

    // Combine base vertex color, texture color, and custom color multiplier
    vec3 albedo = vColor.rgb;
    if (uUseTexture != 0) {
        albedo *= texColor.rgb;
    }
    if (uCustomColor.a > 0.0) {
        if (uUseTexture != 0) {
            albedo *= uCustomColor.rgb;
        } else {
            albedo = uCustomColor.rgb;
        }
    }

    // Soft ambient warehouse floor/overhead fill
    vec3 ambient = albedo * vec3(0.20, 0.22, 0.25);
    vec3 finalColor = vec3(0.0);

    if (uMaterialType == 0) {
        // =====================================================================
        // MATERIAL 0: AUTOMOTIVE CLEARCOAT METALLIC ENAMEL (Cab Body)
        // Two-layer Blinn-Phong: deep saturated basecoat + metallic fleck +
        // sharp white specular clearcoat + Schlick's grazing Fresnel reflection
        // =====================================================================
        vec3 baseTint = vec3(0.08, 0.40, 0.88);
        if (uCustomColor.a > 0.0) {
            baseTint = uCustomColor.rgb;
        }

        float diff = pow(NdotL * 0.55 + 0.45, 1.3);
        vec3 diffuse = baseTint * diff * 0.80;

        // Metallic fleck sparkle shifting towards bright azure at glancing angles
        float sparkle = hash(floor(vWorldPos.xy * 80.0)) * pow(NdotH, 16.0) * 0.50;
        vec3 metallicSparkle = vec3(0.4, 0.75, 1.0) * sparkle;

        // Glossy clearcoat specular highlight
        float clearcoatSpec = pow(NdotH, 68.0) * 0.90;

        // Exterior sky / ground reflection gradient
        float fresnel = pow(1.0 - NdotV, 3.2);
        vec3 envReflect = mix(vec3(0.10, 0.14, 0.20), vec3(0.75, 0.88, 1.0), clamp(N.y * 0.5 + 0.5, 0.0, 1.0));

        finalColor = ambient + diffuse + metallicSparkle + (clearcoatSpec * vec3(1.0)) + (fresnel * envReflect * 0.55);
    }
    else if (uMaterialType == 1) {
        // =====================================================================
        // MATERIAL 1: MIRROR POLISHED CHROME (Exhaust Stacks, Grille, Bumper, Hubcaps)
        // Specular exponent 128 + dynamic horizon reflection map + thermal exhaust tip gradient
        // =====================================================================
        float fresnel = pow(1.0 - NdotV, 2.5);
        float spec = pow(NdotH, 128.0) * 1.6;

        // Spherical horizon environment reflection map
        float horizon = smoothstep(-0.10, 0.10, N.y);
        vec3 envMap = mix(vec3(0.08, 0.07, 0.06), vec3(0.90, 0.94, 1.0), horizon);

        // Heat-tempered titanium rainbow gradient near exhaust stack tips (Y > 3.3m)
        float heat = clamp((vWorldPos.y - 3.3) * 0.6, 0.0, 1.0);
        vec3 heatColor = mix(vec3(1.0), vec3(0.95, 0.70, 0.20), smoothstep(0.0, 0.5, heat));
        heatColor = mix(heatColor, vec3(0.45, 0.40, 0.90), smoothstep(0.5, 1.0, heat));

        finalColor = (envMap * heatColor * (0.65 + 0.35 * fresnel)) + (spec * vec3(1.1));
    }
    else if (uMaterialType == 2) {
        // =====================================================================
        // MATERIAL 2: BRUSHED CORRUGATED ALUMINUM (Trailer Exterior Walls & Shutter)
        // Procedural sine-wave fluting + anisotropic vertical sheen + texture
        // =====================================================================
        float flute = sin(vWorldPos.x * 30.0);
        vec3 modN = normalize(N + vec3(flute * 0.26, 0.0, 0.0));
        float modNdotL = max(dot(modN, L), 0.0);
        float modNdotH = max(dot(modN, H), 0.0);

        vec3 trailerAlbedo = albedo * (0.75 + 0.25 * (flute * 0.5 + 0.5));
        vec3 diff = trailerAlbedo * (modNdotL * 0.65 + 0.25);

        float anisoSpec = pow(modNdotH, 36.0) * 0.45;
        finalColor = ambient * 0.8 + diff + vec3(anisoSpec);
    }
    else if (uMaterialType == 6) {
        // =====================================================================
        // MATERIAL 6: INDUSTRIAL DIAMOND-PLATE STEEL (Cargo Bed Floor)
        // Dark steel diamond tread pattern with metallic specular glints
        // =====================================================================
        vec2 gridUV = fract(vWorldPos.xz * 14.0) - 0.5;
        float diamond = smoothstep(0.20, 0.08, abs(gridUV.x) + abs(gridUV.y));

        vec3 steelColor = mix(vec3(0.18, 0.20, 0.22), vec3(0.42, 0.45, 0.48), diamond);
        float floorSpec = pow(NdotH, 28.0) * (0.2 + 0.5 * diamond);

        finalColor = steelColor * (NdotL * 0.60 + 0.30) + vec3(floorSpec);
    }
    else if (uMaterialType == 7) {
        // =====================================================================
        // MATERIAL 7: TRAILER INTERIOR WALLS (Galvanized Steel + E-Track Tie-Down Rails)
        // Interior zinc siding with dark scuff liner at bottom and safety E-tracks
        // =====================================================================
        float y = vWorldPos.y;
        vec3 wallBase = vec3(0.70, 0.72, 0.75); // galvanized zinc panels

        // Dark scuff liner plate along the bottom (0.70m to 1.05m)
        if (y < 1.05) {
            wallBase = vec3(0.24, 0.25, 0.27);
        }
        // Horizontal E-track tie-down steel rails at y=1.45m and y=2.20m
        float eTrack1 = smoothstep(0.04, 0.0, abs(y - 1.45));
        float eTrack2 = smoothstep(0.04, 0.0, abs(y - 2.20));
        if (eTrack1 + eTrack2 > 0.1) {
            wallBase = mix(wallBase, vec3(0.92, 0.78, 0.15), eTrack1 + eTrack2);
        }

        float flute = sin(vWorldPos.x * 24.0) * 0.15;
        vec3 modN = normalize(N + vec3(flute, 0.0, 0.0));
        float modNdotL = max(dot(modN, L), 0.0);

        vec3 interiorAmb = wallBase * 0.35;
        finalColor = interiorAmb + wallBase * (modNdotL * 0.45 + 0.20);
    }
    else if (uMaterialType == 3) {
        // =====================================================================
        // MATERIAL 3: HEAVY-DUTY INDUSTRIAL RUBBER (Tires & Dock Bumpers)
        // Deep charcoal rubber, low specular, soft rim curve
        // =====================================================================
        vec3 rubberBase = vec3(0.11, 0.11, 0.12);
        float diff = NdotL * 0.55 + 0.25;
        float rim = pow(1.0 - NdotV, 4.0) * 0.15;
        finalColor = rubberBase * diff + vec3(rim);
    }
    else if (uMaterialType == 4) {
        // =====================================================================
        // MATERIAL 4: TINTED AUTOMOTIVE GLASS (Windshield & Windows)
        // Deep tint + strong Fresnel sky reflection
        // =====================================================================
        float fresnel = pow(1.0 - NdotV, 2.2);
        vec3 skyReflect = mix(vec3(0.15, 0.22, 0.32), vec3(0.90, 0.95, 1.0), clamp(N.y * 0.5 + 0.5, 0.0, 1.0));
        finalColor = vec3(0.04, 0.06, 0.10) + (skyReflect * fresnel * 0.85) + (pow(NdotH, 96.0) * vec3(0.95));
    }
    else if (uMaterialType == 5) {
        // =====================================================================
        // MATERIAL 5: SELF-ILLUMINATED LED LAMPS (Tail Lights, Reverse, Headlights)
        // Prismatic refractor grid lens texture + high emissive glow
        // =====================================================================
        float lensGrid = 0.88 + 0.12 * cos(vWorldPos.y * 90.0) * cos(vWorldPos.z * 90.0);
        float pulse = 1.0 + 0.12 * sin(uTime * 3.5);
        finalColor = albedo * lensGrid * pulse * 1.45;
    }
    else {
        // Default standard textured diffuse
        finalColor = ambient + albedo * (NdotL * 0.75 + 0.25);
    }

    // Soft Reinhard-style tone curve to prevent harsh overexposed white clamping
    finalColor = finalColor / (finalColor + vec3(0.18)) * 1.18;

    gl_FragColor = vec4(finalColor, 1.0);
}
)";

GLuint compileShader(GLenum type, const char* source) {
    GLuint shader = glCreateShader_(type);
    if (!shader) {
        return 0;
    }
    glShaderSource_(shader, 1, &source, nullptr);
    glCompileShader_(shader);

    GLint status = 0;
    glGetShaderiv_(shader, GL_COMPILE_STATUS, &status);
    if (!status) {
        GLint logLen = 0;
        glGetShaderiv_(shader, GL_INFO_LOG_LENGTH, &logLen);
        if (logLen > 0) {
            std::vector<char> logBuf(logLen);
            glGetShaderInfoLog_(shader, logLen, nullptr, logBuf.data());
            std::fprintf(stderr, "[shader] Truck shader compilation failed:\n%s\n", logBuf.data());
        }
        glDeleteShader_(shader);
        return 0;
    }
    return shader;
}

}  // namespace

TruckShader::TruckShader() = default;

TruckShader::~TruckShader() {
    shutdown();
}

bool TruckShader::init() {
    if (initialized_) {
        return true;
    }

    // Resolve OpenGL 2.0+ shader entry points
    glCreateShader_       = getGLProc<PFNGLCREATESHADERPROC>("glCreateShader");
    glShaderSource_       = getGLProc<PFNGLSHADERSOURCEPROC>("glShaderSource");
    glCompileShader_      = getGLProc<PFNGLCOMPILESHADERPROC>("glCompileShader");
    glGetShaderiv_        = getGLProc<PFNGLGETSHADERIVPROC>("glGetShaderiv");
    glGetShaderInfoLog_   = getGLProc<PFNGLGETSHADERINFOLOGPROC>("glGetShaderInfoLog");
    glDeleteShader_       = getGLProc<PFNGLDELETESHADERPROC>("glDeleteShader");

    glCreateProgram_      = getGLProc<PFNGLCREATEPROGRAMPROC>("glCreateProgram");
    glAttachShader_       = getGLProc<PFNGLATTACHSHADERPROC>("glAttachShader");
    glLinkProgram_        = getGLProc<PFNGLLINKPROGRAMPROC>("glLinkProgram");
    glGetProgramiv_       = getGLProc<PFNGLGETPROGRAMIVPROC>("glGetProgramiv");
    glGetProgramInfoLog_  = getGLProc<PFNGLGETPROGRAMINFOLOGPROC>("glGetProgramInfoLog");
    glUseProgram_         = getGLProc<PFNGLUSEPROGRAMPROC>("glUseProgram");
    glDeleteProgram_      = getGLProc<PFNGLDELETEPROGRAMPROC>("glDeleteProgram");

    glGetUniformLocation_ = getGLProc<PFNGLGETUNIFORMLOCATIONPROC>("glGetUniformLocation");
    glUniform1i_          = getGLProc<PFNGLUNIFORM1IPROC>("glUniform1i");
    glUniform1f_          = getGLProc<PFNGLUNIFORM1FPROC>("glUniform1f");
    glUniform4f_          = getGLProc<PFNGLUNIFORM4FPROC>("glUniform4f");

    if (!glCreateShader_ || !glShaderSource_ || !glCompileShader_ || !glGetShaderiv_ ||
        !glCreateProgram_ || !glAttachShader_ || !glLinkProgram_ || !glUseProgram_ ||
        !glGetUniformLocation_ || !glUniform1i_ || !glUniform1f_ || !glUniform4f_) {
        std::printf("[shader] Driver does not support GLSL programmable shaders (falling back to fixed-function)\n");
        return false;
    }

    vertShader_ = compileShader(GL_VERTEX_SHADER, kTruckVertexShaderSource);
    if (!vertShader_) {
        return false;
    }

    fragShader_ = compileShader(GL_FRAGMENT_SHADER, kTruckFragmentShaderSource);
    if (!fragShader_) {
        glDeleteShader_(vertShader_);
        vertShader_ = 0;
        return false;
    }

    program_ = glCreateProgram_();
    glAttachShader_(program_, vertShader_);
    glAttachShader_(program_, fragShader_);
    glLinkProgram_(program_);

    GLint status = 0;
    glGetProgramiv_(program_, GL_LINK_STATUS, &status);
    if (!status) {
        GLint logLen = 0;
        glGetProgramiv_(program_, GL_INFO_LOG_LENGTH, &logLen);
        if (logLen > 0) {
            std::vector<char> logBuf(logLen);
            glGetProgramInfoLog_(program_, logLen, nullptr, logBuf.data());
            std::fprintf(stderr, "[shader] Truck program linking failed:\n%s\n", logBuf.data());
        }
        shutdown();
        return false;
    }

    // Cache uniform locations
    locMaterialType_     = glGetUniformLocation_(program_, "uMaterialType");
    locUseTexture_        = glGetUniformLocation_(program_, "uUseTexture");
    locTexture_           = glGetUniformLocation_(program_, "uTexture");
    locCustomColor_       = glGetUniformLocation_(program_, "uCustomColor");
    locTime_              = glGetUniformLocation_(program_, "uTime");
    locBrakeIntensity_    = glGetUniformLocation_(program_, "uBrakeIntensity");
    locReverseIntensity_  = glGetUniformLocation_(program_, "uReverseIntensity");

    // Texture unit 0
    glUseProgram_(program_);
    if (locTexture_ >= 0) {
        glUniform1i_(locTexture_, 0);
    }
    glUseProgram_(0);

    initialized_ = true;
    std::printf("[shader] Custom 3D Truck Shader pipeline initialized (GLSL 1.20 automotive clearcoat & chrome)\n");
    std::fflush(stdout);
    return true;
}

void TruckShader::shutdown() {
    if (program_) {
        if (glUseProgram_) {
            glUseProgram_(0);
        }
        if (vertShader_ && glDeleteShader_) {
            glDeleteShader_(vertShader_);
            vertShader_ = 0;
        }
        if (fragShader_ && glDeleteShader_) {
            glDeleteShader_(fragShader_);
            fragShader_ = 0;
        }
        if (glDeleteProgram_) {
            glDeleteProgram_(program_);
        }
        program_ = 0;
    }
    initialized_ = false;
}

void TruckShader::bind() const {
    if (isAvailable()) {
        glUseProgram_(program_);
    }
}

void TruckShader::unbind() const {
    if (isAvailable()) {
        glUseProgram_(0);
    }
}

void TruckShader::setMaterial(TruckMaterial material) const {
    if (isAvailable() && locMaterialType_ >= 0) {
        glUniform1i_(locMaterialType_, static_cast<int>(material));
    }
}

void TruckShader::setCustomColor(float r, float g, float b, float a) const {
    if (isAvailable() && locCustomColor_ >= 0) {
        glUniform4f_(locCustomColor_, r, g, b, a);
    }
}

void TruckShader::setUseTexture(bool useTexture) const {
    if (isAvailable() && locUseTexture_ >= 0) {
        glUniform1i_(locUseTexture_, useTexture ? 1 : 0);
    }
}

void TruckShader::setTime(float timeSeconds) const {
    if (isAvailable() && locTime_ >= 0) {
        glUniform1f_(locTime_, timeSeconds);
    }
}

void TruckShader::setBraking(float intensity) const {
    if (isAvailable() && locBrakeIntensity_ >= 0) {
        glUniform1f_(locBrakeIntensity_, intensity);
    }
}

void TruckShader::setReversing(float intensity) const {
    if (isAvailable() && locReverseIntensity_ >= 0) {
        glUniform1f_(locReverseIntensity_, intensity);
    }
}
