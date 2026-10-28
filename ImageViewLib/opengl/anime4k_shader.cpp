#include "anime4k_shader.h"

#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace Anime4K {
namespace {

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

std::string Upper(std::string value)
{
    for (char& ch : value) {
        ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }
    return value;
}

std::vector<std::string> SplitTokens(const std::string& value)
{
    std::vector<std::string> tokens;
    std::istringstream stream(value);
    std::string token;
    while (stream >> token) {
        tokens.push_back(token);
    }
    return tokens;
}

bool IsDescDirective(const std::string& trimmed)
{
    if (trimmed.compare(0, 3, "//!") != 0) {
        return false;
    }
    const std::string directive = Trim(trimmed.substr(3));
    const size_t split = directive.find_first_of(" \t");
    return Upper(directive.substr(0, split)) == "DESC";
}

bool LineHasCode(const std::string& line, bool& inBlockComment)
{
    size_t i = 0;
    while (i < line.size()) {
        if (inBlockComment) {
            const size_t end = line.find("*/", i);
            if (end == std::string::npos) {
                return false;
            }
            inBlockComment = false;
            i = end + 2;
            continue;
        }
        if (line.compare(i, 2, "//") == 0) {
            break;
        }
        if (line.compare(i, 2, "/*") == 0) {
            inBlockComment = true;
            i += 2;
            continue;
        }
        if (!std::isspace(static_cast<unsigned char>(line[i]))) {
            return true;
        }
        ++i;
    }
    return false;
}

bool ParsePass(const std::vector<std::string>& block, const std::string& name,
               int index, Pass& pass, std::string& error,
               std::vector<std::string>& warnings)
{
    pass = Pass();
    pass.name = name;
    pass.index = index;

    std::ostringstream code;
    bool hasCode = false;
    bool inBlockComment = false;

    for (const std::string& rawLine : block) {
        std::string line = rawLine;
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }

        std::string trimmed = Trim(line);
        if (trimmed.compare(0, 3, "//!") == 0) {
            std::string directive = Trim(trimmed.substr(3));
            if (directive.empty()) {
                continue;
            }

            size_t split = directive.find_first_of(" \t");
            std::string key = Upper(directive.substr(0, split));
            std::string value = split == std::string::npos
                                    ? std::string()
                                    : Trim(directive.substr(split + 1));

            if (key == "DESC") {
                continue;
            } else if (key == "HOOK") {
                pass.hook = Upper(value);
            } else if (key == "BIND") {
                if (value.empty()) {
                    error = "empty BIND in " + name;
                    return false;
                }
                pass.binds.push_back(value);
            } else if (key == "SAVE") {
                if (value.empty()) {
                    error = "empty SAVE in " + name;
                    return false;
                }
                pass.save = value;
            } else if (key == "WIDTH") {
                pass.width = SplitTokens(value);
            } else if (key == "HEIGHT") {
                pass.height = SplitTokens(value);
            } else if (key == "WHEN") {
                pass.when = SplitTokens(value);
            } else if (key == "COMPONENTS") {
                char* end = nullptr;
                errno = 0;
                long components = std::strtol(value.c_str(), &end, 10);
                if (errno != 0 || end == value.c_str() || *end != '\0' ||
                    components < 1 || components > 4) {
                    error = "invalid COMPONENTS in " + name;
                    return false;
                }
                pass.components = static_cast<int>(components);
            } else {
                warnings.push_back("unknown directive '" + key + "' in " + name);
            }
            continue;
        }

        if (LineHasCode(line, inBlockComment)) {
            hasCode = true;
        }
        code << line << '\n';
    }

    if (!hasCode) {
        error = "pass has no shader code in " + name;
        return false;
    }
    if (pass.hook != "MAIN" && pass.hook != "PREKERNEL") {
        error = "unsupported HOOK '" + pass.hook + "' in " + name;
        return false;
    }

    pass.code = code.str();
    return true;
}

} // namespace

bool ParseShaderText(const std::string& text, const std::string& name,
                     ShaderFile& out, std::string& error)
{
    out = ShaderFile();
    out.name = name;
    error.clear();

    std::string source = text;
    if (source.size() >= 3 &&
        static_cast<unsigned char>(source[0]) == 0xEF &&
        static_cast<unsigned char>(source[1]) == 0xBB &&
        static_cast<unsigned char>(source[2]) == 0xBF) {
        source.erase(0, 3);
    }

    std::vector<std::string> block;
    std::istringstream stream(source);
    std::string line;
    bool havePass = false;
    bool preambleInBlockComment = false;
    bool preambleWarned = false;

    auto flush = [&]() -> bool {
        if (block.empty()) {
            return true;
        }
        Pass pass;
        if (!ParsePass(block, name, static_cast<int>(out.passes.size()),
                       pass, error, out.warnings)) {
            return false;
        }
        out.passes.push_back(pass);
        block.clear();
        return true;
    };

    while (std::getline(stream, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        std::string trimmed = Trim(line);
        const bool isDesc = IsDescDirective(trimmed);
        if (!havePass && !preambleWarned && !isDesc &&
            LineHasCode(line, preambleInBlockComment)) {
            out.warnings.push_back("code before first //!DESC in " + name);
            preambleWarned = true;
        }
        if (isDesc) {
            if (havePass && !flush()) {
                return false;
            }
            havePass = true;
        }
        if (havePass) {
            block.push_back(line);
        }
    }

    if (havePass && !flush()) {
        return false;
    }
    if (out.passes.empty()) {
        error = "no passes found in " + name;
        return false;
    }
    return true;
}

bool ParseShaderFile(const std::string& path, const std::string& name,
                     ShaderFile& out, std::string& error)
{
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        error = "cannot open shader " + path;
        return false;
    }

    std::ostringstream text;
    text << file.rdbuf();
    return ParseShaderText(text.str(), name, out, error);
}

bool EvalRpn(const std::vector<std::string>& tokens, const SizeLookup& lookup,
             double& result, std::string& error)
{
    error.clear();
    std::vector<double> stack;

    auto pop = [&](double& value) -> bool {
        if (stack.empty()) {
            error = "RPN stack underflow";
            return false;
        }
        value = stack.back();
        stack.pop_back();
        return true;
    };

    auto push = [&](double value) -> bool {
        if (!std::isfinite(value)) {
            error = "RPN value is not finite";
            return false;
        }
        stack.push_back(value);
        return true;
    };

    for (const std::string& token : tokens) {
        if (token == "+" || token == "-" || token == "*" || token == "/" ||
            token == ">" || token == "<" || token == ">=" || token == "<=" ||
            token == "==" || token == "!=") {
            double b = 0.0;
            double a = 0.0;
            if (!pop(b) || !pop(a)) {
                return false;
            }
            if (token == "+") {
                if (!push(a + b)) return false;
            } else if (token == "-") {
                if (!push(a - b)) return false;
            } else if (token == "*") {
                if (!push(a * b)) return false;
            } else if (token == "/") {
                if (b == 0.0) {
                    error = "RPN division by zero";
                    return false;
                }
                if (!push(a / b)) return false;
            } else if (token == ">") {
                if (!push(a > b ? 1.0 : 0.0)) return false;
            } else if (token == "<") {
                if (!push(a < b ? 1.0 : 0.0)) return false;
            } else if (token == ">=") {
                if (!push(a >= b ? 1.0 : 0.0)) return false;
            } else if (token == "<=") {
                if (!push(a <= b ? 1.0 : 0.0)) return false;
            } else if (token == "==") {
                if (!push(a == b ? 1.0 : 0.0)) return false;
            } else if (token == "!=") {
                if (!push(a != b ? 1.0 : 0.0)) return false;
            }
            continue;
        }

        char* end = nullptr;
        errno = 0;
        double number = std::strtod(token.c_str(), &end);
        if (errno == 0 && end != token.c_str() && *end == '\0') {
            if (!push(number)) return false;
            continue;
        }

        size_t dot = token.rfind('.');
        if (dot == std::string::npos || dot == 0 || dot + 1 >= token.size()) {
            error = "invalid RPN token '" + token + "'";
            return false;
        }

        std::string sizeName = token.substr(0, dot);
        std::string component = token.substr(dot + 1);
        int width = 0;
        int height = 0;
        if (!lookup || !lookup(sizeName, width, height)) {
            error = "unknown RPN size '" + sizeName + "'";
            return false;
        }

        if (component == "w") {
            if (!push(static_cast<double>(width))) return false;
        } else if (component == "h") {
            if (!push(static_cast<double>(height))) return false;
        } else {
            error = "invalid RPN component '" + component + "'";
            return false;
        }
    }

    if (stack.size() != 1) {
        error = "RPN expression did not produce one value";
        return false;
    }
    if (!std::isfinite(stack.back())) {
        error = "RPN value is not finite";
        return false;
    }
    result = stack.back();
    return true;
}

} // namespace Anime4K
