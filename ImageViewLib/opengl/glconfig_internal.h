#ifndef GLCONFIG_INTERNAL_H
#define GLCONFIG_INTERNAL_H

#include "glbackend.h"

#include <string>
#include <vector>

// Internal helpers shared by the public GPU stage configuration functions.
// INTERNAL: library-internal, not part of the public API.
namespace GlConfigInternal {

std::string Trim(const std::string& value);
std::string Lower(std::string value);
std::string NormalizeShaderName(const std::string& name);
std::vector<std::string> SplitChain(const char* value);
std::string JoinChain(const std::vector<std::string>& names);

bool IsKnownBackend(ImageGL::GlGpuBackend backend);
bool ValidateStructSize(int structSize, int expectedSize, std::string& error);
bool ValidateTextureBudget(int maxTextureMb, std::string& error);

// Parses and validates a comma/whitespace separated shader chain. Names are
// normalized to their .glsl form and must exist in the shader table.
bool ResolveChain(const char* chain, std::vector<std::string>& out,
                  std::string& error);

} // namespace GlConfigInternal

#endif // GLCONFIG_INTERNAL_H
