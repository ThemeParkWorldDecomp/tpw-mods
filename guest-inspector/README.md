# Pinned visitor inspector

Follow one visitor through the park, with their cash, happiness and needs on the screen.

| | |
| --- | --- |
| Id | guest-inspector |
| Version | 1.0.0 |
| Author | CornyDonkeh |
| Editions | US, European and Gold |
| Conflicts | None |
| Saved games | Unchanged |
| Hooks | guest_inspector |
| Needs | STP/TPW Launcher 0.8.0 or later, and a keyboard |

## What it changes

In the original, Shift and a click on a visitor opens the visitor's own small panel, and so does a plain click while the
visitor locator is open. Any other click goes to the ground under the visitor. With the mod on all of that stays, and there
is a second way to look at a visitor. While Ctrl is held the pointer turns into the hand over a visitor:

- **Ctrl and a click on a visitor**: the camera follows the visitor, and a panel at the right of the screen, under the
  golden tickets and keys, shows their figures as they change.
- **Ctrl, Shift and a click**: the panel only. The camera stays free.
- **Ctrl and a click on the same visitor again**: closes the panel.
- **Ctrl and a click on another visitor**: changes over to that visitor.

The panel closes by itself when the visitor leaves the park. While the camera follows, scrolling does nothing: close the
panel, or use Ctrl, Shift and a click. The camera is left alone while you walk through the park, ride, or fly with the
Free camera.

What the panel shows:

- The visitor's number, the same one the game's own hints use. A visitor who has not paid to come in yet is a new visitor.
- What they are doing now, in the game's own words, and their cash.
- The time left before the visitor wants to go home.
- Happiness, where higher is better.
- Thirst, hunger, toilet need, nausea, litter to throw away and fatigue, where lower is better.

The figures are read anew for every picture, but the game changes most of them only now and then: a visitor who just walks
can keep the same ones for minutes. They move at rides, shops, toilets and the things that stand beside the path.

The panel is in English in every language of the game, but what the visitor is doing is in the game's language (left out in
a translation written in Cyrillic). It is not a window: a click on it goes to the park behind it. It is hidden while a panel
of the game, the park map, a question, the main menu or the island screen is open, and the camera goes on following
behind a panel. A touch screen has no Ctrl key, so on a phone or tablet the mod needs a keyboard.

## Details for modders

| What | Function | Mac 2.0.1 |
|---|---|---|
| What the pointer is over, and the hook that sees a visitor with Ctrl held (ui_main.cpp, TPW_MOD_HOOK guest_inspector) | ContextMouse | 0x10182548 |
| A click in the park, and the hook for Ctrl and a click (ui_main.cpp, TPW_MOD_HOOK guest_inspector) | ContextMouseClick | 0x10183320 |
| The camera's frame, and the hook that follows the visitor (TPCamera.cpp) | HandleCamera | 0x1003491c |
| Moves the camera to a visitor, between two game turns too | UIMain_ZoomToPeep | 0x10181c70 |

- **The code** is src/game/ui/GuestInspector.cpp (the visitor and the lines of text), with the switch in
  include/GuestInspector.h, and platform/guest_panel.cpp (the drawing).
- **The panel** is drawn on the copy of the picture that goes to the screen, under the cursor, so postcards do not have it.
  It grows with the picture from 1024 x 768 up, and shrinks to three quarters at most. Its place (PlaceGuestPanel) is free of
  the park view's own controls: the golden tickets and keys are above it, the advisor and first person's exit button below.
- **It only reads.** Before each look at the visitor it asks the game's table of things whether that visitor is still
  there. It draws no random number, so the park goes on exactly as without it.

## Saved games

Saved games are unchanged: the mod keeps nothing and changes nothing in the park.

## Tests

tests/test_guest_inspector.cpp points at visitors in the park and clicks, the way the park's window does, with the mod
off and on:

- Mod off: Shift and a click, or a plain click with the visitor locator open, opens the visitor's own panel. Every other click
  goes to the ground, and nothing is pinned.
- Mod on: the same clicks do the same without Ctrl. With Ctrl: the pointer sees the visitor, pin, change over, close, and
  Shift; only a visitor who is there can be pinned; the figures on the panel, the number and the words for what the visitor
  is doing; nothing in the visitor changes.
- The visitor leaves, the place in the table goes to another visitor, another park: the panel closes and nothing old is read.
- The game's panels and dialogs, the main menu, the island screen, first person and the Free camera's fly mode.

They run with the port's tests (`ctest -R mod_guest_inspector`). The picture of the panel and its place are checked in
platform/tests/platform_tests.cpp (`TestGuestPanel`).
