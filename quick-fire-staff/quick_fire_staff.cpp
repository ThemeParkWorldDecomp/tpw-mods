// Quick-fire staff: a boot beside every worker in the All Staff panel fires that worker at once (the quick_fire_staff
// hook).
#include "mods.h"

namespace tpw::mods {

void SwitchOn_quick_fire_staff(Hooks& hooks) { hooks.quickFireStaff = true; }

}  // namespace tpw::mods
