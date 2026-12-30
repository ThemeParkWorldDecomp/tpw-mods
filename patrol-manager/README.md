# Patrol manager

Draw numbered patrol zones on the park map and send staff to them.

| | |
| --- | --- |
| Id | patrol-manager |
| Version | 1.0.0 |
| Author | CornyDonkeh |
| Editions | US, European and Gold |
| Conflicts | None |
| Saved games | Unchanged |
| Hooks | patrol_manager |
| Needs | STP/TPW Launcher 0.8.0 or later |

## What it changes

In the original a patrol area belongs to one worker. You set it from that worker's own panel, one worker at a time, and the
park map draws a frame round the areas of the staff it shows. With the mod on, the park map has a **Patrol manager** button.
It opens a list on the left side of the map:

- **Staff**: your cleaners (or janitors, as your edition calls them), mechanics, guards or entertainers, eight to a page,
  each with the number of their zone or "free". Click a worker to select them. Double-click to close the map and open
  the worker's own panel.
- **New zone**: drag on the map, and the zone has the next number. Staff who already share the same patrol area are in one
  zone from the start.
- **Assign staff** sends the selected worker to the selected zone. **Free roam** lets the worker walk anywhere again.
- **Redraw zone**: drag the zone's new place, and everyone in it moves along.
- **Delete zone** takes the zone away, and its staff roam freely.
- **On the map** each zone has a colour, and its number in the upper left corner (above a zone too small for it), or beside
  it where a dot for one of the staff would cover it. The selected one is yellow, with a thicker line. Click a zone to
  select it; where zones overlap, click again for the next one.

The keys: **N** for a new zone, **A** to assign, **Tab** and **Shift+Tab** for the next and the previous worker. A right
click or Escape gives up a drag. All of them have a button too, or need none, so the mod works on a touch screen.

Good to know:

- While the list is open, a click on the map selects zones. To go to a place or a person by a click on the map, as in the
  original, use **Close list** first.
- Scientists (researchers) do not patrol, so they are not in the list.
- A zone can only be drawn where the original allows a patrol area. There can be 200 zones.

The list is in English in every language of the game. In an English game the staff have the names your edition gives them.

## Details for modders

| What | Function | Mac 2.0.1 |
|---|---|---|
| The map's panel, and the hook for the button (ui_2dmap.cpp, TPW_MOD_HOOK patrol_manager) | CUI2DMap::CreateMapPanel | 0x1022c080 |
| The panel's buttons and keys, and the hook for the list's | CUI2DMap::MapCallback | 0x1022c7e8 |
| The pointer on the map, and the hook for drawing and selecting | CUI2DMap::MapAreaCallback | 0x1022d0ac |
| The map's picture, and the hook that draws the zones in place of the frames | CUI2DMap::UpdateAllDrawRelated | 0x1022e2c4 |
| A worker's patrol area | CStaff::SetPatrolArea, CancelPatrolArea | 0x101278f0, 0x10127a24 |
| Where a patrol area may be | LLCC_IsPatrolAreaLegal | 0x10096a44 |

- **The code** is src/game/ui/PatrolManager.cpp, with the switch in include/PatrolManager.h.
- **A zone is only a number for a box.** The worker's patrol area is the original's own, set by the original's own function.
- **Before the button is pressed**, and after Close list, the map is the original's: its frames, its clicks and its keys.
- **The zone file** patrol-zones.txt, in the player's folder for the theme (beside the saved games), keeps the numbers and
  the zones with nobody in them. Its first line is "TPW patrol zones 1", the second is the park's age in turns, and then
  there is one zone to a line: number, kind of staff, and the corners. It is written to a new file that then takes the old
  one's place; if the game stops between the two, the next time the zones are read from the new one, patrol-zones.txt.new.
  A file with anything else in it is used only as far as it makes sense. It is written only when you change something.
- **The file knows only the theme and the age.** The empty zones of one park can show up in an older park of the same theme.
  A park younger than the file (a new one, or an older save) does not use it: it shows only the zones its staff are in, and
  opening the list leaves the file alone. If you then change something in the younger park, the file that was there is first
  renamed to patrol-zones-(its age).txt, for example patrol-zones-52000.txt, and patrol-zones.txt starts afresh with the
  younger park's zones; the map tells you the name. The game does not read the renamed file by itself: to have those zones back,
  close the game and give it the name patrol-zones.txt again. If it cannot be renamed, or a file by that name is there
  already, it stays as it is and the map says that the younger park's zone numbers could not be saved. In online parks
  there is no file.

## Saved games

The mod adds nothing to a saved game. Patrol areas are saved with the staff, as in the original, and the staff keep them
when the park loads with the mod off. The numbers and the empty zones are in the mod's own file from your first
change on; without it the zones are numbered afresh from the staff's areas.

## Tests

tests/test_patrol_manager.cpp opens the map and uses its buttons, its keys and the mouse with the mod off and on:

- Mod off: no button, the original's frames, keys, right-button drag and click, and the zone file is not touched.
- Mod on: the same until the list is opened; the list, its jobs, pages and layout; drawing, giving up, redrawing, deleting,
  assigning and freeing; what each edition calls the staff; the numbers clear of the dots, and the colours in the map's
  own 16-bit picture; overlapping zones; staff who leave; the zone file written and read back, another park's file,
  damaged files and a disk that fails; online parks; and the original's map back after Close list.

They run with the port's tests (`ctest -R mod_patrol_manager`).
