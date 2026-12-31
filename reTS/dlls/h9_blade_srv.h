// H9: the katana's directional fight on the server (h9_blade.cpp); the rule itself is common/h9_blade.h.
#pragma once

#include "h9_blade.h"

class CBasePlayer;
class CBaseEntity;
class CTSGun;
struct edict_s;
struct usercmd_s;

void H9Blade_Init();     // GameDLLInit: the cvars h9_blade*
void H9Blade_MapStart(); // ServerActivate
void H9Blade_Leave(int slot);
void H9Blade_Spawned(CBasePlayer* pPlayer); // nothing of his last life: no refused direction, no empty arms
bool H9Blade_MayKick(CBasePlayer* pPlayer); // a jump kick with a blade in the hands: h9_blade_kick_wait after the last
void H9Blade_Kicked(CBasePlayer* pPlayer);
void H9Blade_CmdStart(CBasePlayer* pPlayer, const usercmd_s* cmd); // the direction his command asks for

bool H9Blade_Here(); // h9_blade, on this map
int H9Blade_Shown(CBasePlayer* pPlayer);    // the raise or the guard the others see: a number for his playerclass (h9_ctxanim_kinds.h), 0 none
bool H9Blade_Guards(CBasePlayer* pPlayer);  // his guard is up: +alt1 throws the katana, he does not dive
bool H9Blade_Spent(CBasePlayer* pPlayer);   // his stamina is gone: the next blow takes the katana from him
void H9Blade_Struck(CBasePlayer* pPlayer);  // a blow got through to him
void H9Blade_Killed(CBasePlayer* pKiller);  // he killed another player: h9_blade_kill
void H9Blade_Emptied(CBasePlayer* pPlayer); // his stamina just ran out
bool H9Blade_Stamina(CBasePlayer* pPlayer, float dt); // PreThink: a held guard's price; true while the bar does not refill
float H9Blade_Refill(CBasePlayer* pPlayer);  // times 15 a second that it refills now (h9_blade_walk)
bool H9Blade_Hold(CBasePlayer* pAttacker, CBasePlayer* pVictim); // a katana's cut: a clash or a guard took it
bool H9Blade_Deflects(CBasePlayer* pVictim, CBaseEntity* thrown, int type); // his guard, just in time, knocked a thrown blade to the floor
bool H9Blade_HoldKnife(CBasePlayer* pAttacker, CBasePlayer* pVictim);
float H9Blade_PastKnife(CBasePlayer* pVictim, CBaseEntity* pStriker, float damage); // a longer blade's blow: what a knife held up leaves of it

// for CTSGun::BladeFrame
bool H9Blade_Numbers(CBasePlayer* pPlayer, h9blade::Numbers& n); // false: the katana is TS's own
int H9Blade_Wish(CBasePlayer* pPlayer);
void H9Blade_Bot(CBasePlayer* pPlayer, const h9blade::State& s, h9blade::Input& in); // a bot's cuts and guards
void H9Blade_Pay(CBasePlayer* pPlayer, int ev, bool charged);
float H9Blade_Price(CBasePlayer* pPlayer, bool charged); // the stamina a cut that lands costs him
void H9Blade_Late(const h9blade::State* cut, float lead); // for H9Blade_Hold, _HoldKnife and _PastKnife: the cut is this one, `lead` seconds after the picture he guards by (h9_meleelag.cpp); nullptr: the striker's own of now
bool H9Blade_Rests(CBasePlayer* pPlayer); // the Duel mode, and he is in no duel that is being fought
float H9Blade_ChargeLeast();
float H9Blade_ChargeMost();
bool H9Blade_InDuelMode(CBasePlayer* pPlayer); // the server plays the Duel mode (src/ts_duel.sma)
void H9Blade_LogCut(CBasePlayer* pPlayer, const h9blade::State& s, int met, float dmg); // h9_blade_log
