#ifndef ANIME4K_SHADER_H

// INTERNAL: library-internal, not part of the public API.
#define ANIME4K_SHADER_H

#include <functional>
#include <string>
#include <vector>

namespace Anime4K {

struct Pass
{
    std::string name;
    std::string file;
    int index = 0;
    std::string hook = "MAIN";
    std::vector<std::string> binds;
    std::string save;
    std::vector<std::string> width;
    std::vector<std::string> height;
    std::vector<std::string> when;
    int components = 4;
    std::string code;
};

struct ShaderFile
{
    std::string name;
    std::vector<Pass> passes;
    std::vector<std::string> warnings;
};

using SizeLookup = std::function<bool(const std::string& name, int& w, int& h)>;

bool ParseShaderText(const std::string& text, const std::string& name,
                     ShaderFile& out, std::string& error);

bool ParseShaderFile(const std::string& path, const std::string& name,
                     ShaderFile& out, std::string& error);

bool EvalRpn(const std::vector<std::string>& tokens, const SizeLookup& lookup,
             double& result, std::string& error);

} // namespace Anime4K

#endif // ANIME4K_SHADER_H
