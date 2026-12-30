// Unlimited staff: the unlimited_staff hook on, so that the hire panel goes on offering people for a job that already has
// the original's limit of staff in the park (CStaffDB::CountStaffTypes). The list of people for hire is filled as in the
// original, up to its 32 places; wages, names and everything the staff do are the original's.
#include "mods.h"

namespace tpw::mods {

void SwitchOn_unlimited_staff(Hooks& hooks) {
    hooks.unlimitedStaff = true;
}

}  // namespace tpw::mods
