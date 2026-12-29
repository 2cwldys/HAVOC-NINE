// h9_towerman.h -- the man at an MG Tower's or an Anti-Tank Gun's gun (Strategy; h9_towerman.cpp, docs\STRATEGY.txt 5.4).
#pragma once
class CBaseEntity;
class CBasePlayer;
void H9TowerMan_Init();                              // GameDLLInit: the cvar
void H9TowerMan_Precache();                          // a Strategy map's precache: a new map has no towers yet
void H9TowerMan_Frame();                             // StartFrame: every finished tower gets its man
CBaseEntity* H9TowerMan_Of(const edict_t* pTower);     // who stands at this tower's gun and can be shot, NULL nobody
bool H9TowerMan_Holds(CBaseEntity* pTank);           // whether what a player holds (m_pTank) is a tower's gun
bool H9TowerMan_UseKey(CBasePlayer* pPlayer, bool pressed, bool released); // PlayerUse found nothing near: a tap of E at a tower's gun takes it; true: used
