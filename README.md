# tpw-mods

[![Join the Discord](https://img.shields.io/badge/Discord-Join_the_server-5865F2?style=for-the-badge&logo=discord&logoColor=white)](https://discord.gg/QSvugmgCwW)

**Join the Discord: [discord.gg/QSvugmgCwW](https://discord.gg/QSvugmgCwW)**

Optional changes to how Theme Park World plays, for the port in
[tpw-port](https://github.com/ThemeParkWorldDecomp/tpw-port). Each mod is off until the player turns it on, and with
every mod off the game is exactly the original.

## Mods

The launcher's Mods box shows them in two groups, Bonus Content first, each mod's name with one short line; a click on
a mod shows all it does. Each mod names its group in its mod.json (`category`, see [CONTRIBUTING.md](CONTRIBUTING.md)).

### Bonus Content

| Mod | What it does | Editions | Saved games |
| --- | --- | --- | --- |
| [PlayStation rides](ps1-rides/README.md) | Adds the seven rides only the PlayStation edition had, and its Tower as a Halloween scenery object, converted from your own PlayStation disc. | US, European, Gold | Changed: a park that uses them needs the mod to load |
| [SimCoaster/TPI - New Worlds, Rides and Sprites](tpi-worlds/README.md) | Adds three worlds made from your own copy of SimCoaster (AKA Theme Park Inc, 2001): Arabian Nights, Polar Zone and Land of Invention, each with its own rides, shops, sideshows and scenery, and a second group of islands for them. | US, European, Gold | Changed: a park in one of its worlds needs the mod and that world to load |
| [Entertainers' second acts](entertainer-second-acts/README.md) | Eight entertainer costumes in Halloween World, the Lost Kingdom and the Space Zone perform the second act their sprite files hold but the game never plays, chosen at random with their first. | US, European, Gold | Unchanged |
| [PS2 Guest Models (3D)](ps2-characters/README.md) | Draws the park's children, staff and entertainers as the PlayStation 2 edition's 3D models, converted from your own PlayStation 2 disc, walking and animated where the sprites were. | US, European, Gold | Unchanged |

### Gameplay

| Mod | What it does | Editions | Saved games |
| --- | --- | --- | --- |
| [Enable strikes](enable-strikes/README.md) | Staff can go on strike in an open park, as Bullfrog's code was written to do before the release blocked it. | US, European, Gold | Unchanged |
| [Patrolling staff can cross bridges](staff-cross-bridges/README.md) | Staff walking their rounds can cross a footbridge, like the bridge over the stream in the Lost Kingdom, not only when sent to a job on the other side. | US, European, Gold | Unchanged |
| [Better land buying](better-land-buying/README.md) | Land can be bought across rivers, lakes and rocks inside the park's grounds, and a strip one square wide by itself; land a purchase closes in stays unbought, with its fence, until you buy it, and you pay only for the land you can build on. | US, European, Gold | Changed: land it left unbought inside the fence stops the original buying land |
| [Unlimited staff](unlimited-staff/README.md) | Hire as many cleaners, mechanics, entertainers, guards and scientists as you like, with no limit per job. | US, European, Gold | Unchanged |
| [Quick-fire staff](quick-fire-staff/README.md) | Fire a worker with one click in the All Staff list. The game does not ask if you are sure. | US, European, Gold | Unchanged |
| [Admission price guide](admission-guide/README.md) | The ticket price screen shows which prices your visitors find cheap, fair or too high. | US, European, Gold | Unchanged |
| [Pinned visitor inspector](guest-inspector/README.md) | Ctrl-click a visitor to follow them, with their cash, happiness and needs on the screen. | US, European, Gold | Unchanged |
| [Cheat menu (F10)](cheat-menu/README.md) | F10 opens a menu with the game's own cheats as buttons, and one that calls up to 500 visitors. | US, European, Gold | Unchanged |
| [Patrol manager](patrol-manager/README.md) | Draw numbered patrol zones on the park map, and send as many staff as you like to each from a list. | US, European, Gold | Unchanged |

tpw-port carries this repository as a submodule at mods/ and builds every mod in it into the launcher. The launcher's
Mods button lists them, each with a switch, and every one is off until the player turns it on. A build without mods/
has no mods and plays the same.

## The three repositories

The project is three repositories, and every change belongs in exactly one of them:

| Repository | What it holds | Pull requests |
| --- | --- | --- |
| [tpw-decomp](https://github.com/ThemeParkWorldDecomp/tpw-decomp) | The translation: the Mac program's own functions in C++, each behaving exactly as the Mac build does, bugs included, with the differential tests that check it. | None. A function that behaves differently from the Mac is reported as an issue on tpw-port. |
| [tpw-port](https://github.com/ThemeParkWorldDecomp/tpw-port) | The original game on today's Macs and Windows PCs: the launcher, the platform layer, the builds, and the fixes that make it run as it did on the Mac. | Welcome, by its CONTRIBUTING.md. |
| [tpw-mods](https://github.com/ThemeParkWorldDecomp/tpw-mods) | Optional changes to how the game plays, each one off until the player turns it on. tpw-port carries it as a submodule at mods/. | Welcome, by its CONTRIBUTING.md. |

The test for where a change goes: does a park play the same with it on and with it off? If it does, the change belongs in
tpw-port. If it changes the rules, the money, the visitors, the staff, the rides, the advisor, the game's content, what a
control does or the save files, it belongs here, even as a setting that is off by default.

One exception: an option the original game already had in its .sam data files belongs in tpw-port, even when it
changes how a park plays, as long as it offers only the values the original accepts and its default is the original's.
Players set it in the launcher or a game menu, never by editing a .sam file.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md).

## License

The mods' own code is free software under the GNU General Public License, version 3 or (at your option) any later
version (GPL-3.0-or-later); the full text is [LICENSE](LICENSE). None of the game's data is in this repository: you use
your own copy of the game. The game itself, its code and its data belong to its rights holder, Electronic Arts, and are
not covered.
