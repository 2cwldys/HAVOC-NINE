// h9_parachute.h -- H9 Strategy: the parachute's server side (h9_parachute.cpp; the rules and the movement are pm_shared/h9_parachute.h).
#pragma once

class CBasePlayer;

void H9Para_Init();                         // GameDLLInit: st_parachute, st_parachute_height, st_parachute_speed
void H9Para_Messages();                     // LinkUserMessages: H9Para
void H9Para_Precache();                     // on a Strategy map: the model and the sound
void H9Para_PreThink(CBasePlayer* pPlayer); // before each command's movement
float H9Para_Spread(CBasePlayer* pPlayer);  // what a gun's spread is multiplied by (client.dll has its own, h9_parachute_view.cpp)
