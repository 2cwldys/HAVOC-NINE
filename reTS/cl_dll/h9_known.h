// ---- H9: who is a stranger to the player in Apollo RP (h9_known.cpp) ------------------------------------------------------------------------
#pragma once

void H9Known_Init();
void H9Known_VidInit(); // a new map: everybody's name is known until the server says otherwise
bool H9Known_Stranger(int player);
// What to write for a player's name where he is seen or heard in the world: "Stranger" for one, else name (never null)
const char* H9Known_Name(int player, const char* name);
