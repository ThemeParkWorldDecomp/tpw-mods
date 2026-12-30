// Patrol manager: numbered patrol zones on the park map, and a list to put staff in them. The mod switches the port's
// patrol_manager hook on; the code is in src/game/ui/PatrolManager.cpp.
#include "mods.h"

namespace tpw::mods {

void SwitchOn_patrol_manager(Hooks& hooks) { hooks.patrolManager = true; }

}  // namespace tpw::mods
