# Unlimited staff

Hire as many cleaners (janitors in the US and Gold editions), mechanics, entertainers, guards and scientists
(researchers in the same two) as you like. In the original a job stops offering people once the park has its limit of
them.

| | |
| --- | --- |
| Id | unlimited-staff |
| Version | 1.0.0 |
| Author | CornyDonkeh |
| Editions | US, European and Gold |
| Conflicts | None |
| Saved games | Unchanged |
| Hooks | unlimited_staff |
| Needs | STP/TPW Launcher 0.8.0 or later |

## What it changes

The hire panel lists up to 32 people looking for work, and new ones come in as time passes. In the original a job
whose limit is reached has its people taken off the list, and no new ones come:

| Job | The original's limit |
| --- | --- |
| Cleaners | 30 |
| Mechanics | 15 |
| Entertainers | 30 |
| Guards | 15 |
| Scientists | 10 (6 in the easy game) |

With the mod on, every job goes on being offered, whatever the park already has. The list itself is the original's: the
same number of people for each job, coming in at the same pace. Wages, tiredness, training and strikes work as before,
so a large staff costs a large wage bill every month.

- **There is one limit left.** The game keeps every visitor, worker, ride, shop and object of a park in one table with
  room for about 10,000. The mod lifts the limits while the park holds fewer than 8,192 of them, which leaves room for
  the 1,500 visitors a park can have. Above that the original's limits hold again until there is room.
- **Names repeat.** The game has 35 names for each job, so with many staff some share a name.
- **Turned off again,** the staff the park has stay and work as before, and a job over its limit offers nobody until it
  is under it again.
- **Online parks** keep the original's limits.

## Details for modders

| What | Function | Mac 2.0.1 |
|---|---|---|
| The count of staff per job, and the hook (StaffDB.cpp, TPW_MOD_HOOK unlimited_staff) | CStaffDB::CountStaffTypes | 0x10129830 |
| Takes a full job's people off the list | CStaffDB::EnforceCap | 0x10129758 |
| Fills the list | CStaffDB::Update | 0x1012a10c |
| A new thing's place in the world's table | CWorld::AddThingToThingList | 0x1013b054 |

- **The limits** are the balance's StaffPoolInfo.Max...InPark (levels/Standard.sam). CountStaffTypes sets a job's
  mStopProducing byte at its limit; the hook leaves the byte at 0.
- **What bounds the staff** with the byte at 0: the 32 records of the list are the people for hire, not the staff. The
  staff are things of the world, and its table of 0x2800 entries is the only fixed one they fill (the counts are 32 bit,
  and the script table and the staff list grow). A thing made with the table full gets entry 0, which breaks the
  world's list, so the hook stops at 0x2000 things (include/StaffHiring.h). CountStaffTypes runs at each hire, so the
  staff cannot run past that.

## Saved games

Saved games are unchanged: a park's staff are saved one by one, as many as there are, and the original's code loads
them all. A park with more staff than a limit loads with the mod off, keeps them all, and offers nobody for that job.

## Tests

tests/test_unlimited_staff.cpp runs the port's CStaffDB::CountStaffTypes and CStaffDB::EnforceCap over a world of staff
and visitors, with the mod off and on:

- Mod off: each job stops at its limit, not one below it, and its people leave the list; the other jobs go on.
- Mod on: no job stops, one over its limit or with 500 staff each, and nobody leaves the list.
- In the online game, and from 8,192 things in the park, the original's limits hold with the mod on too.
- A park with more staff than the limits, with the mod turned off: every worker is still there and counted.

They run with the port's tests (`ctest -R mod_unlimited_staff`).
