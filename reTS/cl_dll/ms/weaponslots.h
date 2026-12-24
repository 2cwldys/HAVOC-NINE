// ---- MS weapon slots ----------------------------------------------------------------------------------------------------------------
// On an adventure map (msscript, HAVOC 9's Master Sword Classic plugin) keys 1 to 4 select the character's four slots (primary,
// special, heavy, melee): the weapon bar (ts_weaponbar.cpp) asks here for each weapon's column and row. The rules are
// weaponslots_calc.h.
//
// The server (msscript's equip.cpp) sends the plugin-registered user message MSSlots only to a game that says it reads it in the
// userinfo key _msslots (the protocol, 2: op 3 of the same message is the rarity sheen's, h9_sheen.h): an unknown user message drops a
// TS client.
#pragma once

// From the weapon bar's Init: hooks MSSlots, registers _msslots.
void MSSlots_Init();
// From the weapon bar's VidInit: a map starts, TS's columns again until the server says otherwise.
void MSSlots_VidInit();
// The bar's column and row for weapon t, given TS's own.
int MSSlots_Column(int t, int tsColumn);
int MSSlots_Row(int t, int tsRow);
// The server gave this character's slots: the columns are theirs.
bool MSSlots_On();
// The name of the item in the hands when weapon t is what it is held as (the Combat Machete held as TS's katana), else nullptr: the
// weapon box names it (ts_ammo.cpp). The server says it in MSSlots op 4, to a game with _msslots 3 or more.
const char* MSSlots_HeldName(int t);
// ---- end MS weapon slots -----------------------------------------------------------------------------------------------------------
