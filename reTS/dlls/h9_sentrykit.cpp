/***
 *
 *	HAVOC 9: Strategy's sentry kit in the hands (weapon 50, TSW_SENTRYKIT; docs\STRATEGY.txt 5.1).
 *
 *	The plugin st_sentry owns every rule of the kits (who carries them, how many, what a turret costs, where it may stand) and
 *	st_build shows the ghost and places the turret. This file only puts the kits in a player's arsenal: the weapon is his while he has
 *	one, its clip is how many. The plugins tell it with the server command:
 *	  h9_sentrykit_set <slot> <count>        he has count kits: the weapon is given, counted or (0) taken away
 *	  h9_sentrykit_set <slot> <count> select    and takes it in his hands
 *	  h9_sentrykit_set <slot> <count> place     he has just placed one and count are left: the view model lowers the turret to the ground,
 *	                                        then draws the next one, or the weapon he held before when none is left
 *	Nothing on a map that is not a Strategy map (TS_StrategyToolsHere), nor for a dead player.
 *
 *	ASCII only.
 *
 ****/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "weapons.h"
#include "ts_gun.h"

#include <stdlib.h>
#include <string.h>

// When the placing sequence of each player's view model ends (server time); 0: none runs.
static float s_placeEnds[MAX_PLAYERS + 1];

// The kit leaves his hands: the weapon he held before, or his best one.
static void PutAway(CTSGun* gun)
{
	const int last = gun->m_lastType;
	if (last > TSW_MELEE && last < TSW_COUNT && last != TSW_SENTRYKIT && gun->m_items[last].owned)
		gun->SelectWeapon(last);
	else
		gun->GetBetterWeapon(TSW_SENTRYKIT);
}

static void SetCount(CTSGun* gun, int count)
{
	TSItem& it = gun->m_items[TSW_SENTRYKIT];
	const bool held = gun->m_weaponType == TSW_SENTRYKIT;
	if ((held ? gun->m_iClip : it.clip) == count && it.owned)
		return;
	it.clip = count;
	if (held)
	{
		gun->m_iClip = count;
		gun->m_iClientWeaponType = -1; // the next UpdateClientData sends WeaponInfo with the new count
	}
	gun->m_iClientWStatus[TSW_SENTRYKIT] = 0; // and the weapon bar's WStatus
}

bool H9SentryKit_Think(CTSGun* gun)
{
	CBasePlayer* player = gun->m_pPlayer;
	const int slot = player ? player->entindex() : 0;
	if (slot < 1 || slot > MAX_PLAYERS || s_placeEnds[slot] == 0.0f)
		return false;
	// a map change turns the clock back: a time far ahead is an old one
	if (s_placeEnds[slot] > gpGlobals->time && s_placeEnds[slot] < gpGlobals->time + 5.0f)
		return true;
	s_placeEnds[slot] = 0.0f;
	if (gun->m_iClip <= 0)
	{
		PutAway(gun);
		gun->m_items[TSW_SENTRYKIT] = TSItem();
		return true;
	}
	gun->m_ForceSendAnimations = true;
	gun->SendWeaponAnim(TS_SENTRYKIT_SEQ_DRAW, gun->pev->body);
	gun->m_ForceSendAnimations = false;
	gun->m_flTimeWeaponIdle = UTIL_WeaponTimeBase() + TS_SENTRYKIT_DRAW_TIME;
	return true;
}

static void CmdSentryKit()
{
	CBasePlayer* player = CMD_ARGC() > 2 ? (CBasePlayer*)UTIL_PlayerByIndex(atoi(CMD_ARGV(1))) : nullptr;
	if (player == nullptr || !TS_StrategyToolsHere())
		return;
	const int slot = player->entindex();
	CTSGun* gun = GetPlayerTSGun(player);
	if (gun == nullptr || slot < 1 || slot > MAX_PLAYERS || !player->IsAlive() || player->IsObserver())
		return;
	int count = atoi(CMD_ARGV(2));
	count = count < 0 ? 0 : count > TS_SENTRYKIT_MOST ? TS_SENTRYKIT_MOST : count;
	const char* what = CMD_ARGC() > 3 ? CMD_ARGV(3) : "";
	TSItem& it = gun->m_items[TSW_SENTRYKIT];
	const bool held = gun->m_weaponType == TSW_SENTRYKIT;

	if (held && 0 == strcmp(what, "place"))
	{
		SetCount(gun, count);
		s_placeEnds[slot] = gpGlobals->time + TS_SENTRYKIT_PLACE_TIME;
		gun->m_ForceSendAnimations = true;
		gun->SendWeaponAnim(TS_SENTRYKIT_SEQ_PLACE, gun->pev->body);
		gun->m_ForceSendAnimations = false;
		// longer than the sequence: the step after it is H9SentryKit_Think's, not the idle's of the client's prediction
		gun->m_flTimeWeaponIdle = UTIL_WeaponTimeBase() + TS_SENTRYKIT_PLACE_TIME + 1.0f;
		return;
	}
	if (count <= 0)
	{
		if (!it.owned || (held && s_placeEnds[slot] > gpGlobals->time && s_placeEnds[slot] < gpGlobals->time + 5.0f))
			return; // the last turret is still being lowered: H9SentryKit_Think takes the weapon when it stands
		s_placeEnds[slot] = 0.0f;
		if (held)
			PutAway(gun);
		it = TSItem();
		return;
	}
	if (!it.owned)
	{
		s_placeEnds[slot] = 0.0f;
		if (!gun->TakeWeapon(TSW_SENTRYKIT))
			return;
	}
	SetCount(gun, count);
	if (0 == strcmp(what, "select") && gun->m_weaponType != TSW_SENTRYKIT)
	{
		s_placeEnds[slot] = 0.0f;
		gun->SelectWeapon(TSW_SENTRYKIT);
	}
}

// Called from GameDLLInit.
void H9SentryKit_Init()
{
	g_engfuncs.pfnAddServerCommand("h9_sentrykit_set", CmdSentryKit);
}
