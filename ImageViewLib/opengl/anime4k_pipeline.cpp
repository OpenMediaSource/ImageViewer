#include "anime4k_pipeline.h"
#include "glrender.h"
#include "anime4k_shader.h"
#include "gputimer.h"
#include "perfstat.h"
#include "shaderloader.h"
#include "shaders_string.h"
#include "gl_debug.h"

#include <glad/glad.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace {

enum class Preset
{
    Off,
    HQ_A,
    HQ_B,
    HQ_C,
    HQ_D,
    FastA,
    FastB,
    FastC,
    FastD
};

struct Texture
{
    GlTexture storage;
    GLuint id = 0;
    int width = 0;
    int height = 0;
    int components = 4;
    size_t bytes = 0;
};

struct SamplerBinding
{
    std::string uniform;
    GLuint texture = 0;
};

const char* GlErrorName(GLenum error);
bool LogGlErrors(const char* where);
const char* GlString(GLenum name);

struct Renderer
{
    GlFramebuffer fbo;
    GlFullscreenQuad quad;

    Renderer() = default;
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    bool Init(std::string& error)
    {
        GlLog("[Anime4K] Renderer::Init begin\n");
        if (!fbo.Create(&error) || !quad.Create(&error)) {
            LogGlErrors("Renderer::Init::objects");
            return false;
        }
        GlLog("[Anime4K] Renderer::Init objects fbo=%u vao=%u\n",
              fbo.id(), quad.vao());

        if (LogGlErrors("Renderer::Init")) {
            error = "failed to initialize Anime4K GL objects";
            return false;
        }
        GlLog("[Anime4K] Renderer::Init ok\n");
        return true;
    }

    bool Draw(ShaderLoader& program, GLuint target, int width, int height,
              const std::vector<SamplerBinding>& samplers, std::string& error)
    {
        GlLog("[Anime4K] Renderer::Draw target=%u size=%dx%d samplers=%zu\n",
              target, width, height, samplers.size());
        if (!fbo.Attach(target, &error)) {
            GlLog("[Anime4K] %s\n", error.c_str());
            LogGlErrors("Renderer::Draw::framebuffer");
            return false;
        }

        glViewport(0, 0, width, height);
        program.Use();
        for (size_t i = 0; i < samplers.size(); ++i) {
            const GLenum unit = static_cast<GLenum>(GL_TEXTURE0 + i);
            glActiveTexture(unit);
            glBindSampler(static_cast<GLuint>(i), 0);
            glBindTexture(GL_TEXTURE_2D, samplers[i].texture);
            program.SetInt(samplers[i].uniform, static_cast<int>(i));
            GlLog("[Anime4K]   sampler[%zu] %s=texture:%u unit=%zu\n",
                  i, samplers[i].uniform.c_str(), samplers[i].texture, i);
        }

        quad.Draw();
        glUseProgram(0);

        if (LogGlErrors("Renderer::Draw")) {
            error = "Anime4K draw failed";
            return false;
        }
        GlLog("[Anime4K] Renderer::Draw ok target=%u\n", target);
        return true;
    }
};

std::mutex g_configMutex;
Anime4KPipeline::Config g_config;

std::mutex g_shaderCacheMutex;
std::unordered_map<std::string, std::shared_ptr<const Anime4K::ShaderFile>> g_shaderCache;

std::mutex g_programMutex;
std::unordered_map<std::string, std::unique_ptr<ShaderLoader>> g_programs;
uint64_t g_programVersion = 0;

thread_local std::string g_lastError;

const char* const kRequiredShaders[] = {
    "Anime4K_Clamp_Highlights.glsl",
    "Anime4K_Restore_CNN_VL.glsl",
    "Anime4K_Restore_CNN_Soft_VL.glsl",
    "Anime4K_Restore_CNN_M.glsl",
    "Anime4K_Restore_CNN_Soft_M.glsl",
    "Anime4K_Upscale_CNN_x2_VL.glsl",
    "Anime4K_Upscale_CNN_x2_M.glsl",
    "Anime4K_Upscale_CNN_x2_S.glsl",
    "Anime4K_Upscale_Denoise_CNN_x2_VL.glsl",
    "Anime4K_Upscale_Denoise_CNN_x2_M.glsl",
    "Anime4K_AutoDownscalePre_x2.glsl",
    "Anime4K_AutoDownscalePre_x4.glsl"
};

void StoreLastError(const std::string& error)
{
    g_lastError = error;
}

const char* GlErrorName(GLenum error)
{
    switch (error) {
    case GL_NO_ERROR:
        return "GL_NO_ERROR";
    case GL_INVALID_ENUM:
        return "GL_INVALID_ENUM";
    case GL_INVALID_VALUE:
        return "GL_INVALID_VALUE";
    case GL_INVALID_OPERATION:
        return "GL_INVALID_OPERATION";
    case GL_INVALID_FRAMEBUFFER_OPERATION:
        return "GL_INVALID_FRAMEBUFFER_OPERATION";
    case GL_OUT_OF_MEMORY:
        return "GL_OUT_OF_MEMORY";
    default:
        return "GL_UNKNOWN_ERROR";
    }
}

bool LogGlErrors(const char* where)
{
    bool found = false;
    for (;;) {
        const GLenum error = glGetError();
        if (error == GL_NO_ERROR) {
            break;
        }
        found = true;
        GlLog("[Anime4K] GL error at %s: 0x%04X (%s)\n",
              where, static_cast<unsigned>(error), GlErrorName(error));
    }
    return found;
}

const char* GlString(GLenum name)
{
    const GLubyte* value = glGetString(name);
    return value == nullptr ? "(null)" : reinterpret_cast<const char*>(value);
}

bool ParsePreset(const std::string& value, Preset& preset)
{
    if (value == "hq-a" || value == "hq_a") {
        preset = Preset::HQ_A;
    } else if (value == "hq-b" || value == "hq_b") {
        preset = Preset::HQ_B;
    } else if (value == "hq-c" || value == "hq_c") {
        preset = Preset::HQ_C;
    } else if (value == "hq-d" || value == "hq_d") {
        preset = Preset::HQ_D;
    } else if (value == "fast-a" || value == "fast_a") {
        preset = Preset::FastA;
    } else if (value == "fast-b" || value == "fast_b") {
        preset = Preset::FastB;
    } else if (value == "fast-c" || value == "fast_c") {
        preset = Preset::FastC;
    } else if (value == "fast-d" || value == "fast_d") {
        preset = Preset::FastD;
    } else {
        return false;
    }
    return true;
}

const char* PresetName(Preset preset)
{
    switch (preset) {
    case Preset::HQ_A:
        return "hq-a";
    case Preset::HQ_B:
        return "hq-b";
    case Preset::HQ_C:
        return "hq-c";
    case Preset::HQ_D:
        return "hq-d";
    case Preset::FastA:
        return "fast-a";
    case Preset::FastB:
        return "fast-b";
    case Preset::FastC:
        return "fast-c";
    case Preset::FastD:
        return "fast-d";
    case Preset::Off:
        return "off";
    }
    return "unknown";
}

bool GetPresetFiles(Preset preset, std::vector<std::string>& files)
{
    static const char* const hqA[] = {
        "Anime4K_Clamp_Highlights.glsl",
        "Anime4K_Restore_CNN_VL.glsl",
        "Anime4K_Upscale_CNN_x2_VL.glsl",
        "Anime4K_AutoDownscalePre_x2.glsl",
        "Anime4K_AutoDownscalePre_x4.glsl",
        "Anime4K_Upscale_CNN_x2_M.glsl"
    };
    static const char* const hqB[] = {
        "Anime4K_Clamp_Highlights.glsl",
        "Anime4K_Restore_CNN_Soft_VL.glsl",
        "Anime4K_Upscale_CNN_x2_VL.glsl",
        "Anime4K_AutoDownscalePre_x2.glsl",
        "Anime4K_AutoDownscalePre_x4.glsl",
        "Anime4K_Upscale_CNN_x2_M.glsl"
    };
    static const char* const hqC[] = {
        "Anime4K_Clamp_Highlights.glsl",
        "Anime4K_Upscale_Denoise_CNN_x2_VL.glsl",
        "Anime4K_AutoDownscalePre_x2.glsl",
        "Anime4K_AutoDownscalePre_x4.glsl",
        "Anime4K_Upscale_CNN_x2_M.glsl"
    };
    static const char* const fastA[] = {
        "Anime4K_Clamp_Highlights.glsl",
        "Anime4K_Restore_CNN_M.glsl",
        "Anime4K_Upscale_CNN_x2_M.glsl",
        "Anime4K_AutoDownscalePre_x2.glsl",
        "Anime4K_AutoDownscalePre_x4.glsl",
        "Anime4K_Upscale_CNN_x2_S.glsl"
    };
    static const char* const fastB[] = {
        "Anime4K_Clamp_Highlights.glsl",
        "Anime4K_Restore_CNN_Soft_M.glsl",
        "Anime4K_Upscale_CNN_x2_M.glsl",
        "Anime4K_AutoDownscalePre_x2.glsl",
        "Anime4K_AutoDownscalePre_x4.glsl",
        "Anime4K_Upscale_CNN_x2_S.glsl"
    };
    static const char* const fastC[] = {
        "Anime4K_Clamp_Highlights.glsl",
        "Anime4K_Upscale_Denoise_CNN_x2_M.glsl",
        "Anime4K_AutoDownscalePre_x2.glsl",
        "Anime4K_AutoDownscalePre_x4.glsl",
        "Anime4K_Upscale_CNN_x2_S.glsl"
    };
    // Dedicated Upscale+Denoise presets: the leading stage denoises while
    // upscaling, completing the S/M/L/VL/UL variant family of
    // Anime4K_Upscale_Denoise_CNN_x2_* (L stays reachable via `chain`).
    static const char* const hqD[] = {
        "Anime4K_Clamp_Highlights.glsl",
        "Anime4K_Upscale_Denoise_CNN_x2_UL.glsl",
        "Anime4K_AutoDownscalePre_x2.glsl",
        "Anime4K_AutoDownscalePre_x4.glsl",
        "Anime4K_Upscale_CNN_x2_L.glsl"
    };
    static const char* const fastD[] = {
        "Anime4K_Clamp_Highlights.glsl",
        "Anime4K_Upscale_Denoise_CNN_x2_S.glsl",
        "Anime4K_AutoDownscalePre_x2.glsl",
        "Anime4K_AutoDownscalePre_x4.glsl",
        "Anime4K_Upscale_CNN_x2_S.glsl"
    };

    const char* const* list = nullptr;
    size_t count = 0;
    switch (preset) {
    case Preset::HQ_A:
        list = hqA;
        count = sizeof(hqA) / sizeof(hqA[0]);
        break;
    case Preset::HQ_B:
        list = hqB;
        count = sizeof(hqB) / sizeof(hqB[0]);
        break;
    case Preset::HQ_C:
        list = hqC;
        count = sizeof(hqC) / sizeof(hqC[0]);
        break;
    case Preset::HQ_D:
        list = hqD;
        count = sizeof(hqD) / sizeof(hqD[0]);
        break;
    case Preset::FastA:
        list = fastA;
        count = sizeof(fastA) / sizeof(fastA[0]);
        break;
    case Preset::FastB:
        list = fastB;
        count = sizeof(fastB) / sizeof(fastB[0]);
        break;
    case Preset::FastC:
        list = fastC;
        count = sizeof(fastC) / sizeof(fastC[0]);
        break;
    case Preset::FastD:
        list = fastD;
        count = sizeof(fastD) / sizeof(fastD[0]);
        break;
    case Preset::Off:
        return false;
    }

    files.assign(list, list + count);
    return true;
}

const ShaderStringEntry* FindShaderEntry(const std::string& name)
{
    for (unsigned int i = 0; i < shader_string_entries_count; ++i) {
        const ShaderStringEntry& entry = shader_string_entries[i];
        if (name == entry.name || name == entry.path) {
            return &entry;
        }
    }
    return nullptr;
}

std::string NormalizeProcessShaderName(const std::string& name)
{
    std::string file = name;
    if (file.compare(0, 8, "process/") != 0) {
        file.insert(0, "process/");
    }
    if (file.size() < 5 ||
        file.compare(file.size() - 5, 5, ".frag") != 0) {
        file += ".frag";
    }
    return file;
}

std::shared_ptr<const Anime4K::ShaderFile> LoadShader(const std::string& name,
                                                       std::string& error)
{
    {
        std::lock_guard<std::mutex> lock(g_shaderCacheMutex);
        auto it = g_shaderCache.find(name);
        if (it != g_shaderCache.end()) {
            GlLog("[Anime4K] shader cache hit: %s\n", name.c_str());
            return it->second;
        }
    }

    const ShaderStringEntry* entry = FindShaderEntry(name);
    if (entry == nullptr || entry->source == nullptr) {
        error = "missing Anime4K shader: " + name;
        GlLog("[Anime4K] shader missing: %s\n", name.c_str());
        return nullptr;
    }

    GlLog("[Anime4K] parse shader: %s\n", name.c_str());
    Anime4K::ShaderFile parsed;
    if (!Anime4K::ParseShaderText(entry->source, name, parsed, error)) {
        GlLog("[Anime4K] parse failed: %s: %s\n", name.c_str(), error.c_str());
        return nullptr;
    }
    GlLog("[Anime4K] parse ok: %s passes=%zu warnings=%zu\n",
          name.c_str(), parsed.passes.size(), parsed.warnings.size());
    for (const std::string& warning : parsed.warnings) {
        GlLog("[Anime4K] shader warning: %s\n", warning.c_str());
    }

    auto result = std::make_shared<const Anime4K::ShaderFile>(std::move(parsed));
    std::lock_guard<std::mutex> lock(g_shaderCacheMutex);
    auto it = g_shaderCache.find(name);
    if (it != g_shaderCache.end()) {
        return it->second;
    }
    g_shaderCache.emplace(name, result);
    return result;
}

std::string ResolveName(const std::string& name, const std::string& hook)
{
    return name == "HOOKED" ? hook : name;
}

void AddTextureMacros(std::ostringstream& source, const std::string& name)
{
    source << "uniform sampler2D " << name << "_raw;\n";
    source << "#define " << name << "_pos (gl_FragCoord.xy / passTargetSize)\n";
    source << "#define " << name << "_size textureSize(" << name << "_raw, 0)\n";
    source << "#define " << name << "_pt (1.0 / vec2(" << name << "_size))\n";
    source << "#define " << name << "_tex(p) texture(" << name << "_raw, p)\n";
    source << "#define " << name << "_texOff(o) " << name << "_tex("
           << name << "_pos + o * " << name << "_pt)\n";
}

bool BuildFragmentSource(const Anime4K::Pass& pass, std::string& source,
                         std::vector<std::string>& samplers, std::string& error)
{
    std::vector<std::string> binds;
    std::unordered_set<std::string> seen;
    for (const std::string& raw : pass.binds) {
        const std::string name = ResolveName(raw, pass.hook);
        if (name.empty()) {
            error = "empty BIND in " + pass.name;
            return false;
        }
        if (seen.insert(name).second) {
            binds.push_back(name);
        }
    }

    std::ostringstream stream;
    stream << "#version 330 core\n";
    stream << "uniform vec2 passTargetSize;\n";
    for (const std::string& name : binds) {
        AddTextureMacros(stream, name);
    }
    if (seen.find(pass.hook) != seen.end()) {
        const std::string& hook = pass.hook;
        stream << "#define HOOKED_raw " << hook << "_raw\n";
        stream << "#define HOOKED_pos " << hook << "_pos\n";
        stream << "#define HOOKED_size " << hook << "_size\n";
        stream << "#define HOOKED_pt " << hook << "_pt\n";
        stream << "#define HOOKED_tex " << hook << "_tex\n";
        stream << "#define HOOKED_texOff " << hook << "_texOff\n";
    }
    stream << "layout(location=0) out vec4 frag_col;\n";
    stream << pass.code;
    if (pass.code.empty() || pass.code.back() != '\n') {
        stream << '\n';
    }
    stream << "void main() { frag_col = hook(); }\n";

    source = stream.str();
    samplers = std::move(binds);
    return true;
}

struct CompiledProgram
{
    ShaderLoader* program = nullptr;
    std::vector<std::string> samplers;
};

std::string ProgramCacheKey(const Anime4K::Pass& pass,
                            const std::string& source)
{
    uint64_t hash = 14695981039346656037ull;
    for (unsigned char ch : source) {
        hash ^= ch;
        hash *= 1099511628211ull;
    }
    char buffer[32] = { 0 };
    std::snprintf(buffer, sizeof(buffer), "%016llx",
                  static_cast<unsigned long long>(hash));
    return "pass:" + pass.hook + ":" + buffer;
}

bool GetPassProgram(const Anime4K::Pass& pass, CompiledProgram& result,
                    std::string& error)
{
    std::string source;
    std::vector<std::string> samplers;
    if (!BuildFragmentSource(pass, source, samplers, error)) {
        return false;
    }

    const std::string key = ProgramCacheKey(pass, source);
    std::lock_guard<std::mutex> lock(g_programMutex);
    auto it = g_programs.find(key);
    if (it != g_programs.end()) {
        GlLog("[Anime4K] program cache hit: %s (%s)\n",
              key.c_str(), pass.name.c_str());
        result.program = it->second.get();
        result.samplers = samplers;
        return true;
    }

    GlLog("[Anime4K] compile program: %s (%s) samplers=%zu\n",
          key.c_str(), pass.name.c_str(), samplers.size());
    auto program = std::make_unique<ShaderLoader>(default_content, source);
    if (!program->IsValid()) {
        error = "failed to compile Anime4K shader " + pass.name;
        GlLog("[Anime4K] compile failed: %s (%s)\n",
              key.c_str(), pass.name.c_str());
        return false;
    }

    result.program = program.get();
    result.samplers = samplers;
    g_programs.emplace(key, std::move(program));
    GlLog("[Anime4K] compile ok: %s program=%u\n",
          key.c_str(), result.program->GetProgramID());
    return true;
}

bool GetSpecialProgram(const std::string& key, const std::string& fragment,
                       ShaderLoader*& program, std::string& error)
{
    std::lock_guard<std::mutex> lock(g_programMutex);
    auto it = g_programs.find(key);
    if (it != g_programs.end()) {
        GlLog("[Anime4K] helper program cache hit: %s\n", key.c_str());
        program = it->second.get();
        return true;
    }

    GlLog("[Anime4K] compile helper program: %s\n", key.c_str());
    auto compiled = std::make_unique<ShaderLoader>(default_content, fragment);
    if (!compiled->IsValid()) {
        error = "failed to compile Anime4K helper shader " + key;
        GlLog("[Anime4K] helper compile failed: %s\n", key.c_str());
        return false;
    }
    program = compiled.get();
    g_programs.emplace(key, std::move(compiled));
    GlLog("[Anime4K] helper compile ok: %s program=%u\n",
          key.c_str(), program->GetProgramID());
    return true;
}

GLenum InternalFormatFor(int components)
{
    if (components == 1) {
        return GL_R16F;
    }
    if (components == 2) {
        return GL_RG16F;
    }
    return GL_RGBA16F;
}

size_t TextureBytes(int width, int height, int components,
                    GLenum internalFormat)
{
    size_t bytesPerPixel = static_cast<size_t>(components) * 2;
    if (internalFormat == GL_RGBA8) {
        bytesPerPixel = 4;
    }
    return static_cast<size_t>(width) * static_cast<size_t>(height) *
           bytesPerPixel;
}

std::shared_ptr<Texture> CreateTexture(int width, int height, int components,
                                       GLenum internalFormat, const void* data,
                                       std::string& error)
{
    GLenum format = GL_RGBA;
    GLenum type = GL_FLOAT;
    if (internalFormat == GL_RGBA8) {
        format = GL_RGBA;
        type = GL_UNSIGNED_BYTE;
    } else if (components == 1) {
        format = GL_RED;
        type = GL_FLOAT;
    } else if (components == 2) {
        format = GL_RG;
        type = GL_FLOAT;
    } else {
        format = GL_RGBA;
        type = GL_FLOAT;
    }

    auto texture = std::make_shared<Texture>();
    texture->width = width;
    texture->height = height;
    texture->components = components;
    texture->bytes = TextureBytes(width, height, components, internalFormat);

    if (!texture->storage.Create(width, height,
                                 static_cast<GLint>(internalFormat),
                                 format, type, data, false, &error)) {
        GlLog("[Anime4K] CreateTexture failed: %s\n", error.c_str());
        LogGlErrors("CreateTexture");
        return nullptr;
    }
    texture->id = texture->storage.id();
    GlLog("[Anime4K] CreateTexture %dx%d components=%d internal=0x%04X "
          "data=%p id=%u\n",
          width, height, components, static_cast<unsigned>(internalFormat),
          data, texture->id);
    return texture;
}

bool CopyTexture(Renderer& renderer, const std::shared_ptr<Texture>& source,
                 const std::shared_ptr<Texture>& target, std::string& error)
{
    GlLog("[Anime4K] CopyTexture src=%u %dx%d -> dst=%u %dx%d\n",
          source->id, source->width, source->height,
          target->id, target->width, target->height);
    static const char* const copyFragment =
        "#version 330 core\n"
        "uniform sampler2D uTex;\n"
        "in vec2 uv;\n"
        "layout(location=0) out vec4 frag_col;\n"
        "void main() { frag_col = texture(uTex, uv); }\n";

    ShaderLoader* program = nullptr;
    if (!GetSpecialProgram("__anime4k_copy", copyFragment, program, error)) {
        return false;
    }

    const std::vector<SamplerBinding> samplers = { { "uTex", source->id } };
    return renderer.Draw(*program, target->id, target->width, target->height,
                         samplers, error);
}

int EvaluateSize(const std::vector<std::string>& tokens,
                 const std::unordered_map<std::string, std::pair<int, int>>& sizes,
                 int& value, std::string& error)
{
    if (tokens.empty()) {
        return 1;
    }

    Anime4K::SizeLookup lookup =
        [&sizes](const std::string& name, int& width, int& height) -> bool {
        auto it = sizes.find(name);
        if (it == sizes.end()) {
            return false;
        }
        width = it->second.first;
        height = it->second.second;
        return true;
    };

    double result = 0.0;
    if (!Anime4K::EvalRpn(tokens, lookup, result, error)) {
        return 0;
    }
    if (!std::isfinite(result) || result < 1.0 ||
        result > static_cast<double>(std::numeric_limits<int>::max())) {
        error = "invalid Anime4K target size";
        return 0;
    }
    value = static_cast<int>(result);
    return 1;
}

bool EvaluateWhen(const std::vector<std::string>& tokens,
                  const std::unordered_map<std::string, std::pair<int, int>>& sizes,
                  bool& enabled, std::string& error)
{
    if (tokens.empty()) {
        enabled = true;
        return true;
    }

    Anime4K::SizeLookup lookup =
        [&sizes](const std::string& name, int& width, int& height) -> bool {
        auto it = sizes.find(name);
        if (it == sizes.end()) {
            return false;
        }
        width = it->second.first;
        height = it->second.second;
        return true;
    };

    double result = 0.0;
    if (!Anime4K::EvalRpn(tokens, lookup, result, error)) {
        return false;
    }
    if (!std::isfinite(result)) {
        error = "invalid Anime4K WHEN result";
        return false;
    }
    enabled = result != 0.0;
    return true;
}

void AddSizeUses(const std::vector<std::string>& tokens,
                 std::unordered_map<std::string, int>& lastUse, int index)
{
    for (const std::string& token : tokens) {
        const size_t dot = token.rfind('.');
        if (dot == std::string::npos || dot == 0 ||
            dot + 2 != token.size()) {
            continue;
        }
        const char component = token[dot + 1];
        if (component != 'w' && component != 'h') {
            continue;
        }
        lastUse[token.substr(0, dot)] = index;
    }
}

int RunAnime4K(const Anime4KPipeline::Config& config, const unsigned char* src,
               int srcW, int srcH, unsigned char* dst, int dstW, int dstH)
{
    GlLog("[Anime4K] RunAnime4K enter source=%s src=%dx%d dst=%dx%d\n",
          config.chain.empty() ? config.preset.c_str() : "chain",
          srcW, srcH, dstW, dstH);
    ImageUtils::ScopedTimer perfTotal("anime4k.total");
    GlGpuTimer perfRender, perfRead;
    std::string error;
    std::vector<std::string> files;
    if (!config.chain.empty()) {
        files = config.chain;
        GlLog("[Anime4K] custom chain uses %zu shader files\n", files.size());
    } else {
        Preset preset = Preset::Off;
        if (!ParsePreset(config.preset, preset) ||
            !GetPresetFiles(preset, files)) {
            error = "invalid Anime4K preset";
            StoreLastError(error);
            GlLog("Anime4K: %s\n", error.c_str());
            return -1;
        }
        GlLog("[Anime4K] preset %s uses %zu shader files\n",
              PresetName(preset), files.size());
    }

    std::vector<Anime4K::Pass> passes;
    for (const std::string& file : files) {
        GlLog("[Anime4K] loading preset shader: %s\n", file.c_str());
        auto shader = LoadShader(file, error);
        if (!shader) {
            StoreLastError(error);
            GlLog("Anime4K: %s\n", error.c_str());
            return -1;
        }
        GlLog("[Anime4K] appending %zu passes from %s\n",
              shader->passes.size(), file.c_str());
        passes.insert(passes.end(), shader->passes.begin(), shader->passes.end());
    }
    if (passes.empty()) {
        error = "Anime4K preset has no passes";
        StoreLastError(error);
        GlLog("Anime4K: %s\n", error.c_str());
        return -1;
    }
    GlLog("[Anime4K] total passes=%zu\n", passes.size());

    std::vector<size_t> passOrder;
    passOrder.reserve(passes.size());
    for (size_t i = 0; i < passes.size(); ++i) {
        if (passes[i].hook != "PREKERNEL") {
            passOrder.push_back(i);
        }
    }
    for (size_t i = 0; i < passes.size(); ++i) {
        if (passes[i].hook == "PREKERNEL") {
            passOrder.push_back(i);
        }
    }
    GlLog("[Anime4K] execution order passes=%zu\n", passOrder.size());

    std::unordered_map<std::string, int> lastUse;
    perfRender.Begin();
    for (size_t exec = 0; exec < passOrder.size(); ++exec) {
        const Anime4K::Pass& pass = passes[passOrder[exec]];
        for (const std::string& raw : pass.binds) {
            lastUse[ResolveName(raw, pass.hook)] = static_cast<int>(exec);
        }
        AddSizeUses(pass.width, lastUse, static_cast<int>(exec));
        AddSizeUses(pass.height, lastUse, static_cast<int>(exec));
        AddSizeUses(pass.when, lastUse, static_cast<int>(exec));
    }

    GLint maxTextureSize = 0;
    GLint maxViewport[2] = { 0, 0 };
    GLint maxTextureUnits = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTextureSize);
    glGetIntegerv(GL_MAX_VIEWPORT_DIMS, maxViewport);
    glGetIntegerv(GL_MAX_TEXTURE_IMAGE_UNITS, &maxTextureUnits);
    LogGlErrors("RunAnime4K::glGetIntegerv");
    GlLog("[Anime4K] GL_VERSION=%s\n", GlString(GL_VERSION));
    GlLog("[Anime4K] GL_RENDERER=%s\n", GlString(GL_RENDERER));
    GlLog("[Anime4K] GL_VENDOR=%s\n", GlString(GL_VENDOR));
    GlLog("[Anime4K] GLSL=%s\n", GlString(GL_SHADING_LANGUAGE_VERSION));
    GlLog("[Anime4K] limits texture=%d viewport=%dx%d units=%d\n",
          maxTextureSize, maxViewport[0], maxViewport[1], maxTextureUnits);
    if (maxTextureSize <= 0 || maxViewport[0] <= 0 || maxViewport[1] <= 0 ||
        maxTextureUnits <= 0) {
        error = "Anime4K GL limits unavailable";
        StoreLastError(error);
        GlLog("Anime4K: %s\n", error.c_str());
        return -1;
    }
    if (srcW > maxTextureSize || srcH > maxTextureSize ||
        dstW > maxTextureSize || dstH > maxTextureSize ||
        dstW > maxViewport[0] || dstH > maxViewport[1]) {
        error = "Anime4K image exceeds GL texture/viewport limits";
        StoreLastError(error);
        GlLog("Anime4K: %s\n", error.c_str());
        return -1;
    }

    LogGlErrors("RunAnime4K::before-state");
    GlStateGuard state(maxTextureUnits);
    GlLog("[Anime4K] saved GL state and reset render/upload state\n");
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
    glPixelStorei(GL_UNPACK_IMAGE_HEIGHT, 0);
    glPixelStorei(GL_UNPACK_SKIP_IMAGES, 0);
    glPixelStorei(GL_PACK_ROW_LENGTH, 0);
    glPixelStorei(GL_PACK_SKIP_ROWS, 0);
    glPixelStorei(GL_PACK_SKIP_PIXELS, 0);
    glPixelStorei(GL_PACK_IMAGE_HEIGHT, 0);
    glPixelStorei(GL_PACK_SKIP_IMAGES, 0);
    glDisable(GL_FRAMEBUFFER_SRGB);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_RASTERIZER_DISCARD);
    glDisable(GL_COLOR_LOGIC_OP);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    LogGlErrors("RunAnime4K::set-state");

    Renderer renderer;
    if (!renderer.Init(error)) {
        StoreLastError(error);
        GlLog("Anime4K: %s\n", error.c_str());
        return -1;
    }

    std::shared_ptr<Texture> source = CreateTexture(
        srcW, srcH, 4, GL_RGBA8, src, error);
    if (!source) {
        StoreLastError(error);
        GlLog("Anime4K: %s\n", error.c_str());
        return -1;
    }

    std::unordered_map<std::string, std::shared_ptr<Texture>> textures;
    std::unordered_map<std::string, std::pair<int, int>> sizes;
    textures.emplace("MAIN", source);
    textures.emplace("NATIVE", source);
    sizes["MAIN"] = { srcW, srcH };
    sizes["NATIVE"] = { srcW, srcH };
    sizes["OUTPUT"] = { dstW, dstH };
    GlLog("[Anime4K] source texture id=%u MAIN/NATIVE=%dx%d OUTPUT=%dx%d\n",
          source->id, srcW, srcH, dstW, dstH);

    const size_t budgetBytes = config.maxTextureMb > 0
        ? static_cast<size_t>(config.maxTextureMb) * 1024u * 1024u
        : 0;
    auto exceedsBudget = [&](size_t extraBytes) {
        if (budgetBytes == 0) {
            return false;
        }
        std::unordered_set<const Texture*> seen;
        size_t total = extraBytes;
        for (const auto& entry : textures) {
            if (seen.insert(entry.second.get()).second) {
                total += entry.second->bytes;
            }
        }
        if (total <= budgetBytes) {
            return false;
        }
        GlLog("[Anime4K] texture budget exceeded: need=%lld limit=%lld\n",
              static_cast<long long>(total),
              static_cast<long long>(budgetBytes));
        return true;
    };
    if (exceedsBudget(0)) {
        error = "Anime4K texture budget exceeded";
        StoreLastError(error);
        GlLog("Anime4K: %s\n", error.c_str());
        return -1;
    }

    std::string finalName = "MAIN";
    bool prekernelInitialized = false;

    for (size_t exec = 0; exec < passOrder.size(); ++exec) {
        const Anime4K::Pass& pass = passes[passOrder[exec]];

        if (pass.hook == "PREKERNEL" && !prekernelInitialized) {
            GlLog("[Anime4K] initialize PREKERNEL from MAIN\n");
            auto mainTexture = textures.find("MAIN");
            auto mainSize = sizes.find("MAIN");
            if (mainTexture == textures.end() || mainSize == sizes.end()) {
                error = "Anime4K MAIN texture missing before PREKERNEL";
                StoreLastError(error);
                GlLog("Anime4K: %s\n", error.c_str());
                return -1;
            }
            if (exceedsBudget(TextureBytes(mainSize->second.first,
                                           mainSize->second.second, 4,
                                           GL_RGBA16F))) {
                error = "Anime4K texture budget exceeded";
                StoreLastError(error);
                GlLog("Anime4K: %s\n", error.c_str());
                return -1;
            }
            auto prekernel = CreateTexture(mainSize->second.first,
                                           mainSize->second.second, 4,
                                           GL_RGBA16F, nullptr, error);
            if (!prekernel ||
                !CopyTexture(renderer, mainTexture->second, prekernel, error)) {
                StoreLastError(error);
                GlLog("Anime4K: %s\n", error.c_str());
                return -1;
            }
            textures["PREKERNEL"] = prekernel;
            sizes["PREKERNEL"] = mainSize->second;
            prekernelInitialized = true;
            GlLog("[Anime4K] PREKERNEL texture id=%u %dx%d\n",
                  prekernel->id, prekernel->width, prekernel->height);
        }

        bool enabled = true;
        if (!EvaluateWhen(pass.when, sizes, enabled, error)) {
            StoreLastError(error);
            GlLog("Anime4K: %s\n", error.c_str());
            return -1;
        }
        GlLog("[Anime4K] pass %zu/%zu name='%s' index=%d hook=%s save='%s' "
              "when=%s enabled=%d\n",
              exec + 1, passOrder.size(), pass.name.c_str(), pass.index,
              pass.hook.c_str(), pass.save.c_str(), pass.when.empty()
                  ? "(none)" : "(set)", enabled ? 1 : 0);
        if (!enabled) {
            GlLog("[Anime4K] skip pass '%s' due to WHEN\n", pass.name.c_str());
            continue;
        }

        const std::string hook = pass.hook;
        auto hookSize = sizes.find(hook);
        if (hookSize == sizes.end()) {
            error = "Anime4K hook texture missing: " + hook;
            StoreLastError(error);
            GlLog("Anime4K: %s\n", error.c_str());
            return -1;
        }

        int targetW = hookSize->second.first;
        int targetH = hookSize->second.second;
        if (!pass.width.empty()) {
            if (!EvaluateSize(pass.width, sizes, targetW, error)) {
                StoreLastError(error);
                GlLog("Anime4K: %s\n", error.c_str());
                return -1;
            }
        }
        if (!pass.height.empty()) {
            if (!EvaluateSize(pass.height, sizes, targetH, error)) {
                StoreLastError(error);
                GlLog("Anime4K: %s\n", error.c_str());
                return -1;
            }
        }
        if (targetW <= 0 || targetH <= 0 ||
            targetW > maxTextureSize || targetH > maxTextureSize ||
            targetW > maxViewport[0] || targetH > maxViewport[1]) {
            error = "Anime4K target exceeds GL limits";
            StoreLastError(error);
            GlLog("Anime4K: %s\n", error.c_str());
            return -1;
        }
        GlLog("[Anime4K] pass '%s' target=%dx%d components=%d\n",
              pass.name.c_str(), targetW, targetH, pass.components);

        const std::string targetName = pass.save.empty()
                                           ? hook
                                           : ResolveName(pass.save, hook);
        if (targetName.empty()) {
            error = "Anime4K target name is empty";
            StoreLastError(error);
            GlLog("Anime4K: %s\n", error.c_str());
            return -1;
        }

        CompiledProgram compiled;
        if (!GetPassProgram(pass, compiled, error)) {
            StoreLastError(error);
            GlLog("Anime4K: %s\n", error.c_str());
            return -1;
        }

        std::vector<SamplerBinding> samplers;
        samplers.reserve(compiled.samplers.size());
        for (const std::string& name : compiled.samplers) {
            auto texture = textures.find(name);
            if (texture == textures.end()) {
                error = "Anime4K bound texture missing: " + name;
                StoreLastError(error);
                GlLog("Anime4K: %s\n", error.c_str());
                return -1;
            }
            samplers.push_back({ name + "_raw", texture->second->id });
        }
        if (samplers.size() > static_cast<size_t>(maxTextureUnits)) {
            error = "Anime4K pass uses too many texture units";
            StoreLastError(error);
            GlLog("Anime4K: %s\n", error.c_str());
            return -1;
        }

        const GLenum targetFormat = InternalFormatFor(pass.components);
        if (exceedsBudget(TextureBytes(targetW, targetH, pass.components,
                                       targetFormat))) {
            error = "Anime4K texture budget exceeded";
            StoreLastError(error);
            GlLog("Anime4K: %s\n", error.c_str());
            return -1;
        }
        auto target = CreateTexture(targetW, targetH, pass.components,
                                    targetFormat, nullptr, error);
        if (!target) {
            StoreLastError(error);
            GlLog("Anime4K: %s\n", error.c_str());
            return -1;
        }

        compiled.program->Use();
        compiled.program->SetVec2("passTargetSize",
                                  static_cast<float>(targetW),
                                  static_cast<float>(targetH));
        if (!renderer.Draw(*compiled.program, target->id, targetW, targetH,
                           samplers, error)) {
            StoreLastError(error);
            GlLog("Anime4K: %s\n", error.c_str());
            return -1;
        }

        textures[targetName] = target;
        sizes[targetName] = { targetW, targetH };
        if (pass.hook == "PREKERNEL") {
            finalName = targetName;
        }

        for (auto it = textures.begin(); it != textures.end();) {
            const std::string& name = it->first;
            if (name == "OUTPUT" || name == "NATIVE" || name == "MAIN" ||
                name == targetName || name == finalName) {
                ++it;
                continue;
            }
            auto use = lastUse.find(name);
            const int last = use == lastUse.end() ? -1 : use->second;
            if (last <= static_cast<int>(exec)) {
                GlLog("[Anime4K] release texture '%s' id=%u after pass %zu\n",
                      name.c_str(), it->second->id, exec + 1);
                sizes.erase(name);
                it = textures.erase(it);
            } else {
                ++it;
            }
        }
    }

    auto finalTexture = textures.find(finalName);
    if (finalTexture == textures.end()) {
        error = "Anime4K produced no " + finalName + " texture";
        StoreLastError(error);
        GlLog("Anime4K: %s\n", error.c_str());
        return -1;
    }
    if (finalTexture->second->width != dstW ||
        finalTexture->second->height != dstH) {
        error = "Anime4K final texture size does not match target";
        StoreLastError(error);
        GlLog("Anime4K: %s\n", error.c_str());
        return -1;
    }
    GlLog("[Anime4K] final texture '%s' id=%u %dx%d, alpha source id=%u\n",
          finalName.c_str(), finalTexture->second->id,
          finalTexture->second->width, finalTexture->second->height,
          source->id);

    static const char* const finalFragment =
        "#version 330 core\n"
        "uniform sampler2D uTex;\n"
        "uniform sampler2D uAlpha;\n"
        "in vec2 uv;\n"
        "layout(location=0) out vec4 frag_col;\n"
        "void main() {\n"
        "    vec4 color = texture(uTex, uv);\n"
        "    color.a = texture(uAlpha, uv).a;\n"
        "    frag_col = color;\n"
        "}\n";

    ShaderLoader* finalProgram = nullptr;
    if (!GetSpecialProgram("__anime4k_final", finalFragment, finalProgram, error)) {
        StoreLastError(error);
        GlLog("Anime4K: %s\n", error.c_str());
        return -1;
    }

    if (exceedsBudget(TextureBytes(dstW, dstH, 4, GL_RGBA8))) {
        error = "Anime4K texture budget exceeded";
        StoreLastError(error);
        GlLog("Anime4K: %s\n", error.c_str());
        return -1;
    }
    auto output = CreateTexture(dstW, dstH, 4, GL_RGBA8, nullptr, error);
    if (!output) {
        StoreLastError(error);
        GlLog("Anime4K: %s\n", error.c_str());
        return -1;
    }

    const std::vector<SamplerBinding> finalSamplers = {
        { "uTex", finalTexture->second->id },
        { "uAlpha", source->id }
    };
    if (!renderer.Draw(*finalProgram, output->id, dstW, dstH,
                       finalSamplers, error)) {
        StoreLastError(error);
        GlLog("Anime4K: %s\n", error.c_str());
        return -1;
    }
    perfRender.End();

    GlLog("[Anime4K] readback begin output id=%u %dx%d dst=%p\n",
          output->id, dstW, dstH, static_cast<void*>(dst));
    perfRead.Begin();
    glBindFramebuffer(GL_FRAMEBUFFER, renderer.fbo.id());
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                           GL_TEXTURE_2D, output->id, 0);
    glReadBuffer(GL_COLOR_ATTACHMENT0);
    glReadPixels(0, 0, dstW, dstH, GL_RGBA, GL_UNSIGNED_BYTE, dst);
    if (LogGlErrors("RunAnime4K::glReadPixels")) {
        error = "Anime4K readback failed";
        StoreLastError(error);
        GlLog("Anime4K: %s\n", error.c_str());
        return -1;
    }
    GlLog("[Anime4K] readback ok bytes=%lld\n",
          static_cast<long long>(dstW) * dstH * 4);
    perfRead.End();
    ReportGpuTimer("anime4k.render", perfRender);
    ReportGpuTimer("anime4k.readback", perfRead);

    g_lastError.clear();
    GlLog("[Anime4K] RunAnime4K done\n");
    return 0;
}

} // namespace

namespace Anime4KPipeline {

void SetConfig(const Config& config)
{
    std::lock_guard<std::mutex> lock(g_configMutex);
    g_config = config;
    ++g_config.version;
    g_lastError.clear();
    GlLog("[Anime4K] config enabled=%d preset='%s' chain=%zu backend=%d "
          "approx=%d maxTexMb=%d version=%llu\n",
          g_config.enabled ? 1 : 0, g_config.preset.c_str(),
          g_config.chain.size(), static_cast<int>(g_config.backend),
          g_config.allowApproximate ? 1 : 0, g_config.maxTextureMb,
          static_cast<unsigned long long>(g_config.version));
}

Config GetConfig()
{
    std::lock_guard<std::mutex> lock(g_configMutex);
    return g_config;
}

void ResetConfig()
{
    SetConfig(Config{});
}

void Shutdown()
{
    std::lock_guard<std::mutex> lock(g_programMutex);
    GlLog("[Anime4K] shutdown programs=%zu\n", g_programs.size());
    g_programs.clear();
    g_programVersion = 0;
}

bool IsKnownPreset(const std::string& name)
{
    if (name.empty() || name == "off") {
        return true;
    }
    Preset preset = Preset::Off;
    return ParsePreset(name, preset);
}

bool HasShader(const std::string& name)
{
    if (name.empty()) {
        return false;
    }
    std::string file = name;
    if (file.size() < 5 ||
        file.compare(file.size() - 5, 5, ".glsl") != 0) {
        file += ".glsl";
    }
    return FindShaderEntry(file) != nullptr;
}

bool HasProcessShader(const std::string& name)
{
    if (name.empty()) {
        return false;
    }
    return FindShaderEntry(NormalizeProcessShaderName(name)) != nullptr;
}

bool IsAvailable()
{
    for (const char* required : kRequiredShaders) {
        if (FindShaderEntry(required) == nullptr) {
            StoreLastError(std::string("missing Anime4K shader: ") + required);
            GlLog("[Anime4K] unavailable: %s\n", g_lastError.c_str());
            return false;
        }
    }
    g_lastError.clear();
    GlLog("[Anime4K] availability check ok\n");
    return true;
}

const char* LastError()
{
    return g_lastError.c_str();
}

void SetLastError(const std::string& error)
{
    StoreLastError(error);
}

int Filter(const std::vector<std::string>& chain,
           const unsigned char* srcRgba, int width, int height,
           unsigned char* dstRgba, int maxTextureMb)
{
    if (srcRgba == nullptr || dstRgba == nullptr ||
        width <= 0 || height <= 0) {
        StoreLastError("invalid Anime4K filter arguments");
        GlLog("[Anime4K] invalid filter arguments\n");
        return -1;
    }
    if (chain.empty()) {
        StoreLastError("Anime4K filter chain is empty");
        GlLog("[Anime4K] empty filter chain\n");
        return -1;
    }
    if (maxTextureMb < 0) {
        StoreLastError("invalid Anime4K filter texture budget");
        GlLog("[Anime4K] invalid filter texture budget\n");
        return -1;
    }
    ImageUtils::ScopedTimer perfFilter("post.filter");

    Config config;
    config.enabled = true;
    config.preset = "off";
    config.chain = chain;
    config.backend = Backend::Anime4K;
    config.maxTextureMb = maxTextureMb;

    const int result = RunAnime4K(config, srcRgba, width, height,
                                  dstRgba, width, height);
    GlLog("[Anime4K] Filter result=%d error='%s'\n",
          result, result == 0 ? "" : g_lastError.c_str());
    return result;
}

int Process(const std::string& shader,
            const unsigned char* srcRgba, int width, int height,
            unsigned char* dstRgba, int maxTextureMb,
            const ProcessOverlay* overlay)
{
    GlLog("[Process] src=%p %dx%d shader='%s'\n",
          static_cast<const void*>(srcRgba), width, height, shader.c_str());
    if (srcRgba == nullptr || dstRgba == nullptr ||
        width <= 0 || height <= 0) {
        StoreLastError("invalid process shader arguments");
        GlLog("[Process] invalid arguments\n");
        return -1;
    }
    if (maxTextureMb < 0) {
        StoreLastError("invalid process shader texture budget");
        GlLog("[Process] invalid texture budget\n");
        return -1;
    }
    ImageUtils::ScopedTimer perfProcess("post.process");

    const std::string file = NormalizeProcessShaderName(shader);
    const ShaderStringEntry* entry = FindShaderEntry(file);
    if (entry == nullptr || entry->source == nullptr) {
        StoreLastError("missing process shader: " + file);
        GlLog("[Process] missing shader: %s\n", file.c_str());
        return -1;
    }

    GLint maxTextureSize = 0;
    GLint maxViewport[2] = { 0, 0 };
    GLint maxTextureUnits = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTextureSize);
    glGetIntegerv(GL_MAX_VIEWPORT_DIMS, maxViewport);
    glGetIntegerv(GL_MAX_TEXTURE_IMAGE_UNITS, &maxTextureUnits);
    LogGlErrors("Process::glGetIntegerv");
    if (maxTextureSize <= 0 || maxViewport[0] <= 0 || maxViewport[1] <= 0 ||
        maxTextureUnits <= 0) {
        StoreLastError("process GL limits unavailable");
        GlLog("[Process] GL limits unavailable\n");
        return -1;
    }
    if (width > maxTextureSize || height > maxTextureSize ||
        width > maxViewport[0] || height > maxViewport[1]) {
        StoreLastError("process image exceeds GL texture/viewport limits");
        GlLog("[Process] image exceeds GL limits\n");
        return -1;
    }

    const bool hasOverlay = overlay != nullptr &&
        overlay->overlay_rgba != nullptr;
    if (hasOverlay) {
        if (overlay->overlay_width <= 0 || overlay->overlay_height <= 0) {
            StoreLastError("invalid process overlay dimensions");
            GlLog("[Process] invalid overlay dimensions\n");
            return -1;
        }
        if (overlay->overlay_width > maxTextureSize ||
            overlay->overlay_height > maxTextureSize) {
            StoreLastError("process overlay exceeds GL texture limits");
            GlLog("[Process] overlay exceeds GL texture limits\n");
            return -1;
        }
        if (maxTextureUnits < 2) {
            StoreLastError("process overlay requires two texture units");
            GlLog("[Process] overlay requires two texture units\n");
            return -1;
        }
    }

    const size_t textureBytes =
        static_cast<size_t>(width) * static_cast<size_t>(height) * 4;
    const size_t overlayBytes = hasOverlay
        ? static_cast<size_t>(overlay->overlay_width) *
          static_cast<size_t>(overlay->overlay_height) * 4
        : 0;
    if (maxTextureMb > 0) {
        const size_t budgetBytes =
            static_cast<size_t>(maxTextureMb) * 1024u * 1024u;
        if (textureBytes * 2 + overlayBytes > budgetBytes) {
            StoreLastError("process shader texture budget exceeded");
            GlLog("[Process] texture budget exceeded\n");
            return -1;
        }
    }

    GlStateGuard state(maxTextureUnits);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
    glPixelStorei(GL_UNPACK_IMAGE_HEIGHT, 0);
    glPixelStorei(GL_UNPACK_SKIP_IMAGES, 0);
    glPixelStorei(GL_PACK_ROW_LENGTH, 0);
    glPixelStorei(GL_PACK_SKIP_ROWS, 0);
    glPixelStorei(GL_PACK_SKIP_PIXELS, 0);
    glPixelStorei(GL_PACK_IMAGE_HEIGHT, 0);
    glPixelStorei(GL_PACK_SKIP_IMAGES, 0);
    glDisable(GL_FRAMEBUFFER_SRGB);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_RASTERIZER_DISCARD);
    glDisable(GL_COLOR_LOGIC_OP);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    LogGlErrors("Process::set-state");

    Renderer renderer;
    std::string error;
    if (!renderer.Init(error)) {
        StoreLastError(error);
        GlLog("[Process] %s\n", error.c_str());
        return -1;
    }

    auto source = CreateTexture(width, height, 4, GL_RGBA8, srcRgba, error);
    if (!source) {
        StoreLastError(error);
        GlLog("[Process] %s\n", error.c_str());
        return -1;
    }
    auto target = CreateTexture(width, height, 4, GL_RGBA8, nullptr, error);
    if (!target) {
        StoreLastError(error);
        GlLog("[Process] %s\n", error.c_str());
        return -1;
    }

    std::shared_ptr<Texture> overlayTexture;
    if (hasOverlay) {
        overlayTexture = CreateTexture(
            overlay->overlay_width, overlay->overlay_height, 4, GL_RGBA8,
            overlay->overlay_rgba, error);
        if (!overlayTexture) {
            StoreLastError(error);
            GlLog("[Process] %s\n", error.c_str());
            return -1;
        }
    }

    ShaderLoader* program = nullptr;
    if (!GetSpecialProgram("process:" + file, entry->source,
                           program, error)) {
        StoreLastError(error);
        GlLog("[Process] %s\n", error.c_str());
        return -1;
    }

    program->Use();
    program->SetVec2("res", static_cast<float>(width),
                     static_cast<float>(height));
    std::vector<SamplerBinding> samplers = {
        { "display", source->id }
    };
    if (overlayTexture) {
        program->SetInt("watermarkEnabled", 1);
        program->SetVec3("watermarkColor",
                         overlay->overlay_color[0],
                         overlay->overlay_color[1],
                         overlay->overlay_color[2]);
        program->SetFloat("watermarkOpacity", overlay->overlay_opacity);
        program->SetVec2("watermarkCenter",
                         overlay->overlay_center_x,
                         1.0f - overlay->overlay_center_y);
        program->SetFloat("watermarkHeight",
                          overlay->overlay_height_fraction);
        program->SetFloat("watermarkAngle",
                          overlay->overlay_rotation_degrees);
        program->SetInt("watermarkTile", overlay->overlay_tile);
        program->SetFloat("watermarkSpacing",
                          overlay->overlay_tile_spacing);
        samplers.push_back({ "watermark", overlayTexture->id });
    }
    if (!renderer.Draw(*program, target->id, width, height,
                       samplers, error)) {
        StoreLastError(error);
        GlLog("[Process] %s\n", error.c_str());
        return -1;
    }

    glBindFramebuffer(GL_FRAMEBUFFER, renderer.fbo.id());
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                           GL_TEXTURE_2D, target->id, 0);
    glReadBuffer(GL_COLOR_ATTACHMENT0);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, dstRgba);
    if (LogGlErrors("Process::glReadPixels")) {
        StoreLastError("process shader readback failed");
        GlLog("[Process] readback failed\n");
        return -1;
    }

    g_lastError.clear();
    GlLog("[Process] done shader='%s'\n", file.c_str());
    return 0;
}

int Scale(const unsigned char* srcRgba, int srcW, int srcH,
          unsigned char* dstRgba, int dstW, int dstH)
{
    GlLog("[Anime4K] Scale src=%p %dx%d dst=%p %dx%d\n",
          static_cast<const void*>(srcRgba), srcW, srcH,
          static_cast<void*>(dstRgba), dstW, dstH);
    if (srcRgba == nullptr || dstRgba == nullptr ||
        srcW <= 0 || srcH <= 0 || dstW <= 0 || dstH <= 0) {
        StoreLastError("invalid Anime4K image arguments");
        GlLog("[Anime4K] invalid arguments\n");
        return -1;
    }

    const Config config = GetConfig();
    if (!config.enabled || config.backend == Backend::Cpu) {
        StoreLastError("Anime4K is disabled");
        GlLog("[Anime4K] disabled, skipping scale\n");
        return -1;
    }

    const long long width2 = static_cast<long long>(srcW) * 2;
    const long long height2 = static_cast<long long>(srcH) * 2;
    const long long width4 = static_cast<long long>(srcW) * 4;
    const long long height4 = static_cast<long long>(srcH) * 4;
    const bool exact2x = dstW == width2 && dstH == height2;
    const bool exact4x = dstW == width4 && dstH == height4;
    if (!exact2x && !exact4x) {
        StoreLastError("Anime4K requires an exact 2x or 4x target");
        GlLog("[Anime4K] unsupported scale factor: %dx%d -> %dx%d\n",
              srcW, srcH, dstW, dstH);
        return -1;
    }

    {
        std::lock_guard<std::mutex> lock(g_programMutex);
        if (g_programVersion != config.version) {
            GlLog("[Anime4K] config version %llu -> %llu, clearing programs\n",
                  static_cast<unsigned long long>(g_programVersion),
                  static_cast<unsigned long long>(config.version));
            g_programs.clear();
            g_programVersion = config.version;
        }
    }

    if (!config.chain.empty()) {
        GlLog("[Anime4K] selected custom chain (%zu shaders)\n",
              config.chain.size());
    } else {
        GlLog("[Anime4K] selected preset=%s\n", config.preset.c_str());
    }

    if (!IsAvailable()) {
        return -1;
    }
    ImageUtils::ScopedTimer perfScale("scale.anime4k");

    const int result = RunAnime4K(config, srcRgba, srcW, srcH,
                                  dstRgba, dstW, dstH);
    GlLog("[Anime4K] Scale result=%d error='%s'\n",
          result, result == 0 ? "" : g_lastError.c_str());
    return result;
}

} // namespace Anime4KPipeline
