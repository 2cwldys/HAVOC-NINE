/***
 *
 *	HAVOC 9: EntMod's entity mover, the phaser, as a weapon of its own (weapon 52, TSW_ENTMOVER).
 *
 *	Before, weapon_entmover laid the phaser's models over the gun in the player's hands. It is a weapon now: it has its place on the weapon
 *	bar, is drawn and put away as any gun is, and the guns stay what they are. Who may have one is EntMod's matter alone (its admins), so the
 *	arsenal takes one from nowhere but here (CTSGun::s_giveEntMover): no buy menu, no map entity, no plugin's ts_giveweapon.
 *
 *	  h9_entmover <slot> 1   the player has the entity mover and it is in his hand
 *	  h9_entmover <slot> 0   it is taken from him: the weapon he held before comes back
 *
 *	h9_entmover_answer says what came of it: "held", "gone", "noplayer", "dead", "bot", "nomodels" (EntMod is not running, so its models are
 *	not there) or "refused". That the cvar exists tells EntMod that this game library has the weapon.
 *
 *	Its view model is the phaser in TS's own hands (H9EntMover_Precache), so h9_customhands works on it as on any weapon.
 *
 *	The weapon fires nothing. EntMod sees by the view model that it is in the hand and reads the buttons (EntMod4, weaponcore.cpp WeaponSync).
 *
 ****/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "weapons.h"
#include "ts_gun.h"

#include <stdlib.h>

static cvar_t h9_entmover_answer = {"h9_entmover_answer", "", FCVAR_UNLOGGED};

static const char* Work(int slot, bool have)
{
	CBasePlayer* player = (CBasePlayer*)UTIL_PlayerByIndex(slot);
	if (player == nullptr)
		return "noplayer";
	if ((player->pev->flags & FL_FAKECLIENT) != 0)
		return "bot";
	CTSGun* gun = GetPlayerTSGun(player);
	if (!have)
	{
		if (gun != nullptr && gun->m_items[TSW_ENTMOVER].owned)
		{
			if (gun->m_weaponType == TSW_ENTMOVER)
			{
				const int last = gun->m_lastType;
				if (last == TSW_MELEE || (last != TSW_ENTMOVER && gun->IsOwned(last)))
					gun->SelectWeapon(last);
				else
					gun->GetBetterWeapon(TSW_ENTMOVER);
			}
			gun->m_items[TSW_ENTMOVER] = TSItem();
		}
		return "gone";
	}
	if (!player->IsAlive() || player->IsObserver())
		return "dead";
	if (CVAR_GET_POINTER("DF_entversion") == nullptr)
		return "nomodels";
	if (gun == nullptr)
		gun = EnsurePlayerTSGun(player);
	if (gun == nullptr)
		return "refused";
	if (!gun->m_items[TSW_ENTMOVER].owned)
	{
		CTSGun::s_giveEntMover = true;
		gun->TakeWeapon(TSW_ENTMOVER, nullptr, 0);
		CTSGun::s_giveEntMover = false;
	}
	gun->SelectWeapon(TSW_ENTMOVER);
	return gun->m_weaponType == TSW_ENTMOVER ? "held" : "refused";
}

static void CmdEntMover()
{
	if (CMD_ARGC() < 3)
	{
		CVAR_SET_STRING("h9_entmover_answer", "refused");
		return;
	}
	CVAR_SET_STRING("h9_entmover_answer", Work(atoi(CMD_ARGV(1)), atoi(CMD_ARGV(2)) != 0));
}

// From the weapon precaches: the phaser in TS's own hands (models/h9/v_entmover.mdl), where EntMod runs; without the file the weapon wears
// EntMod's own view model, which EntMod precaches with its p_ model.
void H9EntMover_Precache()
{
	static const char* const kOurs = "models/h9/v_entmover.mdl";
	s_weapon_info* row = (s_weapon_info*)get_weapon_info(TSW_ENTMOVER);
	int length = 0;
	byte* file = g_engfuncs.pfnLoadFileForMe((char*)kOurs, &length);
	if (file != nullptr)
		g_engfuncs.pfnFreeFile(file);
	const bool have = file != nullptr && length > 0;
	row->pszViewModel = have ? kOurs : "addons/EntMod/models/v_phaser.mdl";
	if (have && CVAR_GET_POINTER("DF_entversion") != nullptr)
		PRECACHE_MODEL((char*)kOurs);
}

// Called from GameDLLInit.
void H9EntMover_Init()
{
	CVAR_REGISTER(&h9_entmover_answer);
	g_engfuncs.pfnAddServerCommand("h9_entmover", CmdEntMover);
}
