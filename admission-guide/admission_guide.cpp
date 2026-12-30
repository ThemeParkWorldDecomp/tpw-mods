// Admission price guide: the park gate's ticket panel shows what visitors think of each ticket price (the
// admission_guide hook).
#include "mods.h"

namespace tpw::mods {

void SwitchOn_admission_guide(Hooks& hooks) { hooks.admissionGuide = true; }

}  // namespace tpw::mods
