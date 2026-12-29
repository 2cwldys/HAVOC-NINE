// h9_soldier.h -- H9 Strategy: the infantry's movement, the server's side (h9_soldier.cpp; the rules are common/h9_soldier.h, the movement
// itself pm_shared/h9_soldiermove.cpp). client.dll has its own H9Soldier_HandsBusy and H9Soldier_Steady (h9_soldier_view.cpp).
#pragma once

class CBasePlayer;

void H9Soldier_Init();                          // GameDLLInit: st_move and its numbers
void H9Soldier_PreThink(CBasePlayer* pPlayer);  // before each command's movement: the numbers he moves by
bool H9Soldier_NoStunts(CBasePlayer* pPlayer);  // TS's stunts are off for him (Strategy, a person, a bot or a Mech)
bool H9Soldier_MayRoll(CBasePlayer* pPlayer, float& next); // a tap of crouch: TS's roll, on a Strategy map only out of a hard landing
bool H9Soldier_Lies(CBasePlayer* pPlayer);      // he lies on the ground as a soldier: TS's slide does not touch him
bool H9Soldier_HandsBusy(CBasePlayer* pPlayer); // sprinting, on the way down or up: no round and no aim
float H9Soldier_Steady(CBasePlayer* pPlayer);   // the stance: times an army gun's cone, its kick and what each round adds
