#include "edition_cli.h"

#include "edition.h"
#include "glbackend.h"

namespace EditionCli
{

void Initialize()
{
    Edition::Initialize();
    ImageGL::SetGpuEnabled(Edition::IsPro());
}

bool IsPro()
{
    return Edition::IsPro();
}

} // namespace EditionCli
