#ifndef IMAGEVIEW_LICENSE_MACHINE_ID_H
#define IMAGEVIEW_LICENSE_MACHINE_ID_H

#include <string>

namespace Edition
{

// Stable, privacy-preserving machine identifier used only for optional
// offline device binding. Never leaves the machine; it is a truncated hash.
std::string CurrentMachineId();

} // namespace Edition

#endif // IMAGEVIEW_LICENSE_MACHINE_ID_H
