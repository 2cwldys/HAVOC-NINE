// msscript: one inventory with Apollo RP (gearshare.cpp)
#pragma once

bool MSGear_On();					   // ARP_Inventory runs here and keeps the characters' items
int MSGear_Ask(const char *pszCommand); // a command of ARP_Inventory's, and its answer
msstring MSGear_Key(const char *pszKind, unsigned Roll = 0, unsigned State = 0); // what an item is known by there
bool MSGear_Bound(CBasePlayer *pPlayer); // cuffed or jailed: nothing is equipped
bool MSGear_Turn(CBasePlayer *pPlayer, int Cell, unsigned State); // one copy gets another state: false, refused
int MSGear_Found(CBasePlayer *pPlayer, const char *pszKind, unsigned Roll, unsigned State); // a new item: its cell, -1 without room
void MSGear_Drop(CBasePlayer *pPlayer, int Cell); // one of the cell on the ground, as the window drops it
int MSGear_Grenades(CBasePlayer *pPlayer); // the grenades in the inventory of a joined character
void MSGear_Unlink(CBasePlayer *pPlayer);
void MSGear_SaveNow(CBasePlayer *pPlayer); // a joined character: Apollo RP saves it now (its adventure part too, with ARP_H9Central)
void MSGear_Register();
void MSGear_MapStart();
void MSGear_Left(edict_t *pEdict);
void MSGear_Think();
