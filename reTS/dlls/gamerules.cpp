/***
*
*	Copyright (c) 1996-2001, Valve LLC. All rights reserved.
*	
*	This product contains software technology licensed from Id 
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc. 
*	All Rights Reserved.
*
*   Use, distribution, and modification of this source code and/or resulting
*   object code is restricted to non-commercial enhancements to products from
*   Valve LLC.  All other use, distribution, or modification is prohibited
*   without written permission from Valve LLC.
*
****/
//=========================================================
// GameRules.cpp
//=========================================================

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "weapons.h"
#include "gamerules.h"
#include "teamplay_gamerules.h"
#include "skill.h"
#include "game.h"
#include "UserMessages.h"
#include "ts_gamerules.h"

// g_pGameRules exported by its plain name for AMX Mod X (gamerules.h). The decorated name differs by arch,
// so the export is made here rather than in hl.def.
#if defined(_WIN64)
#pragma comment(linker, "/EXPORT:g_pGameRules=?g_pGameRules@@3PEAVCGameRules@@EA,DATA")
#elif defined(_WIN32)
#pragma comment(linker, "/EXPORT:g_pGameRules=?g_pGameRules@@3PAVCGameRules@@A,DATA")
#endif

extern edict_t* EntSelectSpawnPoint(CBaseEntity* pPlayer);

CBasePlayerItem* CGameRules::FindNextBestWeapon(CBasePlayer* pPlayer, CBasePlayerItem* pCurrentWeapon)
{
	if (pCurrentWeapon != nullptr && !pCurrentWeapon->CanHolster())
	{
		// can't put this gun away right now, so can't switch.
		return nullptr;
	}

	const int currentWeight = pCurrentWeapon != nullptr ? pCurrentWeapon->iWeight() : -1;

	CBasePlayerItem* pBest = nullptr; // this will be used in the event that we don't find a weapon in the same category.

	int iBestWeight = -1; // no weapon lower than -1 can be autoswitched to

	for (int i = 0; i < MAX_ITEM_TYPES; i++)
	{
		for (auto pCheck = pPlayer->m_rgpPlayerItems[i]; pCheck; pCheck = pCheck->m_pNext)
		{
			// don't reselect the weapon we're trying to get rid of
			if (pCheck == pCurrentWeapon)
			{
				continue;
			}

			if ((pCheck->iFlags() & ITEM_FLAG_NOAUTOSWITCHTO) != 0)
			{
				continue;
			}

			if (pCheck->iWeight() > -1 && pCheck->iWeight() == currentWeight)
			{
				// this weapon is from the same category.
				if (pCheck->CanDeploy())
				{
					if (pPlayer->SwitchWeapon(pCheck))
					{
						return pCheck;
					}
				}
			}
			else if (pCheck->iWeight() > iBestWeight)
			{
				//ALERT ( at_console, "Considering %s\n", STRING( pCheck->pev->classname ) );
				// we keep updating the 'best' weapon just in case we can't find a weapon of the same weight
				// that the player was using. This will end up leaving the player with his heaviest-weighted
				// weapon.
				if (pCheck->CanDeploy())
				{
					// if this weapon is useable, flag it as the best
					iBestWeight = pCheck->iWeight();
					pBest = pCheck;
				}
			}
		}
	}

	// if we make it here, we've checked all the weapons and found no useable
	// weapon in the same catagory as the current weapon.

	// if pBest is nullptr, we didn't find ANYTHING. Shouldn't be possible- should always
	// at least get the crowbar, but ya never know.

	return pBest;
}

bool CGameRules::GetNextBestWeapon(CBasePlayer* pPlayer, CBasePlayerItem* pCurrentWeapon, bool alwaysSearch)
{
	if (auto pBest = FindNextBestWeapon(pPlayer, pCurrentWeapon); pBest != nullptr)
	{
		pPlayer->SwitchWeapon(pBest);
		return true;
	}

	return false;
}

//=========================================================
//=========================================================
bool CGameRules::CanHaveAmmo(CBasePlayer* pPlayer, const char* pszAmmoName, int iMaxCarry)
{
	int iAmmoIndex;

	if (pszAmmoName)
	{
		iAmmoIndex = pPlayer->GetAmmoIndex(pszAmmoName);

		if (iAmmoIndex > -1)
		{
			if (pPlayer->AmmoInventory(iAmmoIndex) < iMaxCarry)
			{
				// player has room for more of this type of ammo
				return true;
			}
		}
	}

	return false;
}

//=========================================================
//=========================================================
edict_t* CGameRules::GetPlayerSpawnSpot(CBasePlayer* pPlayer)
{
	edict_t* pentSpawnSpot = EntSelectSpawnPoint(pPlayer);

	pPlayer->pev->origin = VARS(pentSpawnSpot)->origin + Vector(0, 0, 1);
	pPlayer->pev->v_angle = g_vecZero;
	pPlayer->pev->velocity = g_vecZero;
	pPlayer->pev->angles = VARS(pentSpawnSpot)->angles;
	pPlayer->pev->punchangle = g_vecZero;
	pPlayer->pev->fixangle = 1;

	return pentSpawnSpot;
}

//=========================================================
//=========================================================
bool CGameRules::CanHavePlayerItem(CBasePlayer* pPlayer, CBasePlayerItem* pWeapon)
{
	// only living players can have items
	if (pPlayer->pev->deadflag != DEAD_NO)
		return false;

	if (pWeapon->pszAmmo1())
	{
		if (!CanHaveAmmo(pPlayer, pWeapon->pszAmmo1(), pWeapon->iMaxAmmo1()))
		{
			// we can't carry anymore ammo for this gun. We can only
			// have the gun if we aren't already carrying one of this type
			if (pPlayer->HasPlayerItem(pWeapon))
			{
				return false;
			}
		}
	}
	else
	{
		// weapon doesn't use ammo, don't take another if you already have it.
		if (pPlayer->HasPlayerItem(pWeapon))
		{
			return false;
		}
	}

	// note: will fall through to here if GetItemInfo doesn't fill the struct!
	return true;
}

//=========================================================
// load the SkillData struct with the proper values based on the skill level.
// TS (RE @0xb5fd8): CVAR_GET_FLOAT("skill") -> unclamped g_iSkillLevel, clamped
// gSkillData.iSkillLevel — and nothing else. No GetSkillCvar fills, no ALERT;
// every other gSkillData field stays 0 (the MP override hardcodes the live set).
//=========================================================
void CGameRules::RefreshSkillData()
{
	int iSkill;

	iSkill = (int)CVAR_GET_FLOAT("skill");
	g_iSkillLevel = iSkill;

	if (iSkill < 1)
	{
		iSkill = 1;
	}
	else if (iSkill > 3)
	{
		iSkill = 3;
	}

	gSkillData.iSkillLevel = iSkill;
}

//=========================================================
// instantiate the proper game rules object
//=========================================================

CGameRules* InstallGameRules()
{
	SERVER_COMMAND("exec game.cfg\n");
	SERVER_EXECUTE();

	// @0xb6050: straight from game.cfg to the deathmatch test (no busters rules in the original)
	if (0 == gpGlobals->deathmatch)
	{
		// generic half-life
		// TSGameRules keeps its object (@0xb6098 stores 0 to g_teamplay only): single-player
		// rules never call its Init or Think, but the map's entities and the player read it.
		g_teamplay = false;
		// H9: but the weapon categories, which only Init sets, are what the buy menu goes by: left at 0 (or at the last map's) a game started
		// with 1 player slot hid every gun, and "weaponrestriction 0" could not bring them back. The map's ts_mapglobals still has its say as it spawns.
		TSGameRules->m_iAllowedCategories = TSGameRules->m_iWeaponRestriction = InitWeaponRestriction();
		return new CHalfLifeRules;
	}
	else
	{
		// mod-ts: The Specialists is multiplayer-only and always uses its own rules.
		// @0xb6100: g_teamplay = DecideGamePlay(mapname, default) — the teamplay decision +
		// the LMS/TheOne mode flags; rules+0 is seeded from it (Init @0x67d83) and
		// InitObjectives later promotes team maps to 2 (plain) / 3 (objectives).
		g_teamplay = DecideGamePlay((char *)STRING(gpGlobals->mapname), (int)teamplay.value) != 0;
		// R1 phase 2 — the original two-object architecture (@0xb6050): g_pGameRules is a stock
		// (TS-patched) CHalfLifeMultiplay/CHalfLifeTeamplay; the STANDALONE CTSGameRules lives
		// alongside as the static object @0x1681a0 (`TSGameRules`, ts_player.cpp).
		// Init() (which seeds m_iGameMode from g_teamplay) runs from the rules-object ctor below —
		// the MP ctor @0xbee05, and again from the Teamplay ctor on team maps (§4.4/§4.7).
		if (g_teamplay)
			return new CHalfLifeTeamplay;
		return new CHalfLifeMultiplay;
	}
}
