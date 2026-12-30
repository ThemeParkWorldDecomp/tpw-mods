// The Cheat menu: F10 opens a panel for the game's own cheats, with a button for each that does something. All its code is
// the port's (src/game/ui/CheatMenu.cpp); this only switches it on.
#include "mods.h"

namespace tpw::mods {

void SwitchOn_cheat_menu(Hooks& hooks) {
    hooks.cheatMenu = true;
}

}  // namespace tpw::mods
