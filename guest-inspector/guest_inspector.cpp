// Pinned visitor inspector: Ctrl and a click on a visitor follows them, with their figures on the screen (the
// guest_inspector hook).
#include "mods.h"

namespace tpw::mods {

void SwitchOn_guest_inspector(Hooks& hooks) { hooks.guestInspector = true; }

}  // namespace tpw::mods
