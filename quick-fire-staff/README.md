# Quick-fire staff

Fire a worker with one click in the All Staff list. **The game does not ask if you are sure, and it cannot be undone.**

| | |
| --- | --- |
| Id | quick-fire-staff |
| Version | 1.0.0 |
| Author | CornyDonkeh |
| Editions | US, European and Gold |
| Conflicts | None |
| Saved games | Unchanged |
| Hooks | quick_fire_staff |
| Needs | STP/TPW Launcher 0.8.0 or later |

## What it changes

In the original you fire a worker from the worker's own panel, one at a time: open it from the All Staff list, press the
fire button, and the panel closes. With the mod on, every row of the All Staff list has that same fire button (the
boot) at the right end of the name:

- **A left click on a boot fires that worker at once.** There is no question first, even with the game set to ask
  before it deletes things. The worker gets the last wage, as when fired from the panel.
- **The list stays open** where it is, so the next worker can be fired straight away. It works for all five jobs, in any
  sorting and scrolled to any place.
- **One worker per click.** The second press of a double click does nothing. The right button does nothing on a boot.
- **The hint** at the bottom of the screen is the fire button's own while the pointer is on a boot, in the game's language.
- **The rest of the row** works as before: a click selects, a double click opens the worker's panel, a right click goes
  to the worker.

A long name can reach under the boot.

## Details for modders

| What | Function | Mac 2.0.1 |
|---|---|---|
| A row's look, and the hook that adds the boot (ui_allStaffPanel.cpp, TPW_MOD_HOOK quick_fire_staff) | AllStaffLCPostFormat | 0x10199370 |
| The list's messages, and the hook that takes the click on a boot and gives the boot its hint | AllStaffPanelLCHandler | 0x10198d54 |
| Fires a worker | CStaff::SackMe | 0x10125660 |
| The fire button of the worker's panel, with its question | StaffStatusPanel::FireMe | 0x101c5400 |

- **The code** of the boots is src/game/ui/QuickFireStaff.cpp, with the switch in include/QuickFireStaff.h. The picture
  is the draw object of the worker's panel's own button (hash 0x16d7940b), so each edition shows its own. The hint is
  that button's help text (number 0x59 of the game's own table).
- **The row goes before the worker.** The panel's timer asks every row's worker for its state. The list control's
  RemoveItem cannot take a sorted list's last entry and be used again (its first entry stays on a free one), so the last
  row goes with RemoveAllItems.

## Saved games

Saved games are unchanged. A worker fired this way is gone as one fired from the panel is.

## Tests

tests/test_quick_fire_staff.cpp runs the panel's own row and click functions over the game's own list control, with the
mod off and on:

- Mod off: no row has a boot, and a click where it would be goes to the list as in the original.
- Mod on: the boot is inside its row and clear of the name; a click fires the right worker, once; double clicks, the
  other buttons, empty rows and the rest of a row; the selection stays on its worker; a job emptied and filled again;
  200 fired from a scrolled list; the hint on a boot, off it, and when rows go from under the pointer.

They run with the port's tests (`ctest -R mod_quick_fire_staff`).
