#include "glconfig_internal.h"
#include "anime4k_pipeline.h"

#include <cctype>

namespace GlConfigInternal {

namespace {

constexpr size_t kMaxChainShaders = 64;

} // namespace

std::string Trim(const std::string& value)
{
    size_t begin = 0;
    while (begin < value.size() &&
           std::isspace(static_cast<unsigned char>(value[begin]))) {
        ++begin;
    }
    size_t end = value.size();
    while (end > begin &&
           std::isspace(static_cast<unsigned char>(value[end - 1]))) {
        --end;
    }
    return value.substr(begin, end - begin);
}

std::string Lower(std::string value)
{
    for (char& ch : value) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return value;
}

std::string NormalizeShaderName(const std::string& name)
{
    const std::string trimmed = Trim(name);
    if (trimmed.size() >= 5 &&
        trimmed.compare(trimmed.size() - 5, 5, ".glsl") == 0) {
        return trimmed;
    }
    return trimmed + ".glsl";
}

std::vector<std::string> SplitChain(const char* value)
{
    std::vector<std::string> names;
    if (value == nullptr) {
        return names;
    }
    std::string token;
    for (const char ch : std::string(value)) {
        if (ch == ',' || std::isspace(static_cast<unsigned char>(ch))) {
            if (!token.empty()) {
                names.push_back(token);
                token.clear();
            }
        } else {
            token.push_back(ch);
        }
    }
    if (!token.empty()) {
        names.push_back(token);
    }
    return names;
}

std::string JoinChain(const std::vector<std::string>& names)
{
    std::string chain;
    for (size_t i = 0; i < names.size(); ++i) {
        if (i != 0) {
            chain.push_back(',');
        }
        chain += names[i];
    }
    return chain;
}

bool IsKnownBackend(ImageGL::GlGpuBackend backend)
{
    return backend == ImageGL::GL_GPU_BACKEND_AUTO ||
           backend == ImageGL::GL_GPU_BACKEND_ANIME4K ||
           backend == ImageGL::GL_GPU_BACKEND_CPU;
}

bool ValidateStructSize(int structSize, int expectedSize, std::string& error)
{
    if (structSize != 0 && structSize < expectedSize) {
        error = "unsupported config struct size";
        return false;
    }
    return true;
}

bool ValidateTextureBudget(int maxTextureMb, std::string& error)
{
    if (maxTextureMb < 0) {
        error = "invalid max_texture_mb";
        return false;
    }
    return true;
}

bool ResolveChain(const char* chain, std::vector<std::string>& out,
                  std::string& error)
{
    const std::vector<std::string> raw = SplitChain(chain);
    if (raw.size() > kMaxChainShaders) {
        error = "shader chain is too long";
        return false;
    }
    out.clear();
    out.reserve(raw.size());
    for (const std::string& name : raw) {
        const std::string normalized = NormalizeShaderName(name);
        if (!Anime4KPipeline::HasShader(normalized)) {
            error = "unknown shader '" + name + "'";
            return false;
        }
        out.push_back(normalized);
    }
    return true;
}

} // namespace GlConfigInternal
