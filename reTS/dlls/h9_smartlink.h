// H9: the smart guns' bend, the game library's half (h9_smartlink.cpp; the rule in h9_smartlink_calc.h). ASCII only.
//
// msscript's Smart Link sets a player's locks through rets_api v12 SetSmartLocks; a smart gun's (TS_IsSmartWeapon) shot that would
// miss is bent here to the nearest live lock, for a share of its damage, and the clients in the PVS are told (the message TSSmart).
// A player is never a lock (the owner's rule: monsters only).
#pragma once

class CBasePlayer;
class CBaseEntity;

void H9Smart_Messages();  // LinkUserMessages: TSSmart
void H9Smart_Clear(int slot); // ClientDisconnect, ClientPutInServer, CBasePlayer::Killed: his locks go

// rets_api v12 SetSmartLocks: n (at most 3) targets, the share of the damage a bent shot does. n 0 clears them.
void H9Smart_SetLocks(edict_t *player, int n, edict_t *const *targets, float scale);

// ShootBulletsPlayer, after a pellet's trace: when the shooter holds a smart gun with locks and tr would miss, the line is turned to
// a lock and traced again (to maxTravel); if that reaches the lock, dir and tr become the bent ones, damage is scaled, the clients
// are told and true is returned. Otherwise nothing changes.
bool H9Smart_Bend(CBasePlayer *shooter, const Vector &src, Vector &dir, TraceResult &tr, float &damage, float maxTravel);

// CBulletManager::FireBullet: the lock a slow bullet fired from src along dir homes on, or NULL (the same rule, with the straight
// line traced once to know that it would miss). *scale gets the damage share. The clients are told.
CBaseEntity *H9Smart_SlowTarget(CBasePlayer *shooter, const Vector &src, const Vector &dir, float maxTravel, float *scale);

// the middle of a live lock's box; false when it is gone, dead or a player
bool H9Smart_TargetMiddle(CBaseEntity *target, Vector &out);
