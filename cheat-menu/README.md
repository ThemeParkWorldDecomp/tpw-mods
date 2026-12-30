# Cheat menu (F10)

The game's own cheats as buttons, in one menu that F10 opens.

| | |
| --- | --- |
| Id | cheat-menu |
| Version | 1.0.0 |
| Author | CornyDonkeh |
| Editions | US, European and Gold |
| Conflicts | None |
| Saved games | Unchanged |
| Hooks | cheat_menu |
| Needs | STP/TPW Launcher 0.8.0 or later, and a keyboard |

## What it changes

In the original the cheats are key combinations, most of which work only after a secret one has switched the park's cheat
mode on. They all still work. With the mod on, F10 in a park opens a menu with a button for
each one that does something:

- **Money**: $10,000, and the four loans (the bank's own rules decide).
- **People**: one or five visitors, each kind of staff, or one of each; people for a whole park at once (staff too).
- **Park**: finish or undo all research, clean up or drop litter and vomit, break down a ride.
- **Weather**: better or worse by 1 or 10, off, or back to normal; the real-time lighting and the frame rate.
- **Tickets**: each of the ten golden tickets.
- **Events**: a staff strike, the winning scene and the bankruptcy scene.
- **Call 500 test visitors** (under People) is the mod's own: up to 500 people come with the arrival vehicle, through the
  gates, and pay for their tickets. They get out at the game's own pace, four a second, so 500 take about two minutes.
  Never more than the game's own limit of 1500 in the park and on their way.

F10, Escape or the Close button close the menu. Some cheats need a place: the menu closes, a line at the top of the screen
says what to click (a path, or a ride), and Escape or a right click gives up. The game's own hint at the bottom of the
screen is away until then, since the click is not the game's.

Good to know before you click:

- Opening the menu changes nothing. **Enable built-in cheats** at the top switches the park's cheat mode on, and the
  other tabs work only then: until it is on, their buttons are dim. Cheat mode is saved with the park, as in the
  original.
- **Tickets work without cheat mode**, as their keys do in the original. They belong to you, not to the park: they stay
  earned in all your parks.
- **The bankruptcy scene ends the park**, and a strike cannot be taken back. Save first.
- The menu is not there in online parks, in the main menu, on the island screen, or while you walk through the park or ride.

The menu is in English in every language of the game. In an English game the staff have the names your edition gives them: a
janitor and a researcher in the US edition are a cleaner and a scientist in the European one. A touch screen has no F10
key, so on a phone or tablet the mod needs a keyboard.

## Details for modders

| What | Function | Mac 2.0.1 |
|---|---|---|
| The park window's keys and clicks, and the hook for F10 and for the click on a place (ui_main.cpp, TPW_MOD_HOOK cheat_menu) | Engine_GameWinMsg | 0x10183c84 |
| The keys of an open panel, and the hook for F10 there (ui_main.cpp, TPW_MOD_HOOK cheat_menu) | UIMain_DefaultPanelMsg | 0x1018493c |
| The table of the cheat keys, whose actions the buttons run | gKeyEntriesCheat | 0x102a5998 |
| The secret key's action, which switches cheat mode on and adds $1 (the menu's switch adds nothing) | start_cheating | 0x1014d470 |

- **The code** is src/game/ui/CheatMenu.cpp, with the switch in include/CheatMenu.h.
- **The cheats are the original's.** A button calls the same function as the key, with the same argument. The one action
  that does nothing in the original (force_ride_worn) has no button.
- **Room**: before a cheat that makes people the menu counts the free rows of the game's table of things, and refuses when
  the people would fill it. The original's keys do not look.
- **Clicks and keys the menu uses** (F10, Escape or a click while a cheat waits for its place) do not reach the game. All
  others do.
- **The line at the top** is as large as its text, between the money counter and the golden tickets, at every resolution.
- **The names of the staff** come from the game's own table of staff names when its language is English.
- **Online**: the original's cheat keys do not ask whether the park is an online one. The menu does, and stays shut there.

## Saved games

The mod keeps nothing in a saved game. What a cheat does to the park, and cheat mode itself, are saved as when the
original's keys did it, and the park loads with the mod off.

## Tests

tests/test_cheat_menu.cpp presses the keys, the buttons and the park with the mod off and on:

- Mod off: F10 and every click go to the game, in the park and in a panel.
- Mod on: open and close, in each place where the menu must not be; every button inside the menu, each running its own
  cheat once; cheat mode; the click on a path or a ride, and every way to give it up; the size and place of the line that
  asks for it, at six resolutions; the game's hint, away and back; the names of the staff in both editions and in another
  language; the room for people; the visitors.

They run with the port's tests (`ctest -R mod_cheat_menu`).
