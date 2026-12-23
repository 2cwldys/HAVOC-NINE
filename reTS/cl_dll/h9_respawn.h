// ---- H9 Strategy: the respawn screen and the watcher's strip in the game (h9_respawn_v2.h draws them) ----------------------------------------
// On a Strategy map with cl_h9_st_ui 1. The screen stands while the player is dead and st_loadout.sma sends his spawn points (H9StNote, a game
// whose userinfo says _h9stn 2): it has the cursor, the number keys pick a point, L opens the kit, 0 puts the cards away to watch the side play.
// The strip stands in for TS's bottom bar and the spectator notice whenever he watches without the cards.
#pragma once

void H9Respawn_Init();
// Strategy's look is on for one who watches: TS's bar, its "Press DUCK" line and the "tsm.spec" notice stay away.
bool H9Respawn_OwnsWatch();
// TS's spectator menu (its black bar with the camera, the options and the next and previous player) in the strip's place, while he watches with
// the cards put away or has no side: the duck key opens and shuts it, and spec_menu 1 and 0. Not while the cards are up.
bool H9Respawn_SpecMenuUp();
bool H9Respawn_SpecMenu(bool open); // false: Strategy's look is not on for him, TS's own way
void H9Respawn_Duck();              // from +duck
// H9StNote's messages 7 and 8; true when it was one of them.
bool H9Respawn_Msg(int op, const void* buf, int size);
// From DeathMsg, when the local player died.
void H9Respawn_Killed(int killer, const char* name, int side, const char* weapon, bool suicide);
// The cards are up: they have the cursor.
bool H9Respawn_IsUp();
// A left click while the cards are up; true when it was theirs.
bool H9Respawn_Click();
// slot1 to slot10; true when it was used.
bool H9Respawn_TakesSlot(int slot);
bool H9Respawn_KeyInput(bool down, int keynum);
// ---- end H9 respawn screen --------------------------------------------------------------------------------------------------------------------
