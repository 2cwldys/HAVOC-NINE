# Smart weapons

Two guns of HAVOC 9's own, the **Smart Pistol** and the **Smart SMG**, that bend their missed shots onto monsters they have
locked. The locking comes from an implant, the **Smart Link** (see IMPLANTS.txt). Without it they are ordinary guns.

| | Smart Pistol | Smart SMG |
|---|---|---|
| Weapon id | 43 | 44 |
| Ammunition | 9 mm (the Glock-18's) | 5.7 mm (the MP7's) |
| Clip | 17 | 40 |
| Fire rate | 0.12 s a shot | 0.085 s a shot |
| Damage a hit | 24 | 16 |
| Price | 1800 | 4200 |

Both are built on a stock gun's arms and animations (the Glock-18's and the MP7's), so they reload and handle as those do,
with a lighter kick of their own.

## Where to get them

* **The Hive (Apollo RP):** the Black Market sells both as Prohibited items. The arms dealers of Gear Guys and Guns n Stuff
  sell both to holders of the Restricted licence. The ammunition counters of both shops sell them as adventure gear.
* **Adventures:** they can be found in chests and as rolled drops. No adventure map sells them.
* They are not in TS's buy menu or in match mode's classes.

## The Smart Link

An implant for the arms slot (cost 3), installed by the Cloning Officer in the Hive or by a field doctor on an adventure.
While a smart gun is in your hands:

* A monster near your crosshair (within about 15 degrees, 1800 units, in sight) starts a lock: an amber bracket closes in
  on it over 0.3 seconds, then turns red with a number, and a short beep plays.
* Up to three monsters can be locked, one after the other.
* A lock holds while the monster stays within about 45 degrees of your aim, and for a second after it leaves that cone
  or goes out of sight. A monster that dies loses its lock at once.
* Players are never locked.

A better roll of the Smart Link locks faster (down to 0.18 s) and makes bent shots hit harder.

## Bent shots

A shot from a smart gun that would hit nothing that can be hurt (a wall, the floor, the air) goes instead to the locked
monster nearest its line, if that monster can be reached in a straight line from the gun. It does 60 percent of the gun's
damage (up to 90 with the best rolls). A shot that hits something on its own keeps its full damage.

Bent shots leave a curved, pale blue trail that everyone sees. With slow-motion bullets on, a smart round visibly turns
toward its target in flight.

## For server owners and testers

    msscript_implant give|install <player> implant_smartlink [tier 0-4]   a Smart Link; install puts it in at once
    msscript_implant_anywhere 1                                           install and remove implants with no doctor
    arp_createitems <player> "Smart Pistol" 1                              an Apollo RP smart gun

`<player>` is a slot number, `#userid` or part of a name. The full list is in COMMANDS.txt.

## For developers

* Design and research: `msscript/design/smartweapons.md`.
* The locks: `msscript/src/plugin/smartlink.cpp` and `smartlink_calc.h` (msscript, GPLv3), sent to reTS through rets_api
  version 12's `SetSmartLocks`.
* The bend: `reTS/dlls/h9_smartlink.cpp` and `h9_smartlink_calc.h`, hooked in `TS_combat.cpp`'s `ShootBulletsPlayer` and the
  slow bullets of `ts_bullet.cpp`; the curved trail is the `TSSmart` message, drawn in `reTS/cl_dll/ts_bullets.cpp`.
* The brackets: `reTS/cl_dll/ms/smartlock.cpp`, from msscript's `MSSmart` message (clients with `_msimp 1`).
* The guns' rows: `reTS/dlls/ts_weapon_info.cpp`; the models and their build: `export-weapons/smartpistol/` and
  `export-weapons/smartsmg/`. Adding weapons in general: ADDING_A_WEAPON.txt.
