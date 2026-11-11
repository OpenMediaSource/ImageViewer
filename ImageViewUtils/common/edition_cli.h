#ifndef IMAGEVIEWUTILS_EDITION_CLI_H
#define IMAGEVIEWUTILS_EDITION_CLI_H

// Shared edition bootstrap for the command-line tools. Loads the same offline
// license as the GUI and applies the GPU policy: Pro keeps GPU acceleration,
// Basic forces every operation onto the CPU.
namespace EditionCli
{

void Initialize();
bool IsPro();

} // namespace EditionCli

#endif // IMAGEVIEWUTILS_EDITION_CLI_H
