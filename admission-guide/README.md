# Admission price guide

See which ticket prices your visitors find cheap, fair or too high, on the ticket price screen itself.

| | |
| --- | --- |
| Id | admission-guide |
| Version | 1.0.0 |
| Author | CornyDonkeh |
| Editions | US, European and Gold |
| Conflicts | None |
| Saved games | Unchanged |
| Hooks | admission_guide |
| Needs | STP/TPW Launcher 0.8.0 or later |

## What it changes

In the original you find the right ticket price by trying: the screen at the park gate shows only the price you set. With
the mod on, a small table under the price shows what visitors think of each price, for the park as it is now:

- **Ideal**: what the ticket is worth to a visitor. Visitors differ a little, so it is a range.
- **Cheap**: visitors come in and think it is cheap.
- **Reasonable**: visitors come in and think it is about right.
- **Expensive**: visitors come in and complain about the price.
- **Overpriced**: visitors go home at the gate.

The last four rows are for a typical visitor: some change their mind a little sooner or later. A row says "-" when no
ticket price falls in it: with almost nothing in the park, no price is cheap.

The table follows the park as you build and sell. It only shows prices: you still set the
ticket yourself, and visitors behave as in the original.

## Details for modders

| What | Function | Mac 2.0.1 |
|---|---|---|
| Builds the ticket screen, and the hook that adds the table (ui_entryPricePanel.cpp, TPW_MOD_HOOK admission_guide) | CreateEntryPricePanel | 0x1019d660 |
| The screen's messages, and the hook that keeps the table up to date | EntryPricePanelMsg | 0x1019d350 |
| What a visitor thinks of the ticket | CPerson::FeelingAboutEntryFee | 0x1011c63c |
| The park's attraction points | CParkAnalyser::GetTotalParkAttractionPoints | 0x100e5b1c |

- **The code** of the table is src/game/ui/AdmissionGuide.cpp, with the switch in include/AdmissionGuide.h.
- **The rule** is the game's own. A visitor's ideal price is an offset (20) plus the park's attraction points divided by 4,
  5 or 6, picked at random. Up to 0.75 times that is cheap, from 1.25 times it is expensive, from 2 times the visitor goes
  home. The numbers are read from the balance table (slots 13 to 17), so a changed table shows changed prices. The
  typical visitor is the one who picks 5.
- **It only reads.** It draws no random number, so the park goes on exactly as without it. The park is added up once a
  game turn while the screen is open.

## Saved games

Saved games are unchanged: the mod keeps nothing and changes nothing in the park.

## Tests

tests/test_admission_guide.cpp builds the screen with the mod off and on:

- Mod off: the screen has nothing new and the park is not added up.
- Mod on: the table is inside the screen and covers nothing on it; its prices for parks from empty to huge; it follows
  the park once a turn; the screen closed and opened again.
- Every price and every pick of the visitor is held against the game's own CPerson::FeelingAboutEntryFee.

They run with the port's tests (`ctest -R mod_admission_guide`).
