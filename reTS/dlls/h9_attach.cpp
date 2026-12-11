/***
 *
 *	HAVOC 9: changing the attachments of the weapon a player holds (the plugin h9_attachments.sma, say /attachment).
 *
 *	The server command:
 *	  h9_attach <slot>          what the held weapon can mount and what it has, into h9_attach_answer
 *	  h9_attach <slot> <mask>   the held weapon's attachments become mask (silencer 1, laser 2, flashlight 4, scope 8), then as above
 *	A mask keeps only what the weapon can mount (attachSupported); what it ships with (attachBuiltin) always stays. An attachment
 *	that comes on starts switched on (laser, flashlight), one that comes off is switched off. An akimbo and its single weapon share
 *	their attachments, as when they are bought. The weapon is drawn again so the view model and the p_ model follow; the next
 *	WeaponInfo carries the new mask to the ammo HUD, and the client data (vuser3.z, vuser1.z) and ActItems carry it every frame.
 *
 *	It works only while the cvar h9_attachments (the plugin's) is 1: missing or 0, every change is refused.
 *
 *	h9_attach_answer, one word and then what belongs to it:
 *	  ok <type> <can mount> <built in> <has> <switched on> <name>   the held weapon (the masks as above; name: its display name)
 *	  off                                                          h9_attachments is 0 or missing
 *	  noplayer, dead                                               no such player; dead or watching
 *	  nogun                                                        bare hands, or something other than the arsenal is held
 *	  busy                                                         reloading: a change waits until the reload is done
 *	ASCII only.
 *
 ****/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "weapons.h"
#include "ts_gun.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

static cvar_t h9_attach_answer = {"h9_attach_answer", "", FCVAR_UNLOGGED};

static void Answer(const char* format, ...)
{
	char line[160];
	va_list args;
	va_start(args, format);
	vsnprintf(line, sizeof(line), format, args);
	va_end(args);
	CVAR_SET_STRING("h9_attach_answer", line);
}

static bool Allowed()
{
	const cvar_t* c = CVAR_GET_POINTER("h9_attachments");
	return c != nullptr && c->value != 0.0f;
}

// One arsenal slot's attachments become mask (clamped to what that weapon can mount, its own always kept).
static void SetSlot(TSItem& it, const s_weapon_info* wi, int mask)
{
	const int attach = (mask & wi->attachSupported) | wi->attachBuiltin;
	const int added = attach & ~it.attach;
	it.attach = attach;
	it.active = (it.active | (added & 6)) & attach;
}

static void CmdAttach()
{
	CBasePlayer* player = CMD_ARGC() > 1 ? (CBasePlayer*)UTIL_PlayerByIndex(atoi(CMD_ARGV(1))) : nullptr;
	if (!Allowed())
	{
		Answer("off");
		return;
	}
	if (player == nullptr)
	{
		Answer("noplayer");
		return;
	}
	if (!player->IsAlive() || player->IsObserver())
	{
		Answer("dead");
		return;
	}
	CTSGun* gun = GetPlayerTSGun(player);
	if (gun == nullptr || player->m_pActiveItem != (CBasePlayerItem*)gun || gun->m_weaponType <= TSW_MELEE || gun->m_weaponType >= TSW_COUNT
		|| !gun->m_items[gun->m_weaponType].owned)
	{
		Answer("nogun");
		return;
	}
	const int type = gun->m_weaponType;
	const s_weapon_info* wi = get_weapon_info((tsweapon_t)type);
	TSItem& it = gun->m_items[type];
	if (CMD_ARGC() > 2)
	{
		if (gun->m_fInReload)
		{
			Answer("busy");
			return;
		}
		const int before = it.attach;
		const int mask = atoi(CMD_ARGV(2));
		SetSlot(it, wi, mask);
		if (it.attach != before)
		{
			// an akimbo and its single weapon share their attachments
			int pair = -1;
			if (wi->iFireType == TSFT_AKIMBO || wi->iFireType == TSFT_AKIMBO_ONLY)
				pair = wi->iSingleType;
			else if (wi->iAkimboType != -1)
				pair = wi->iAkimboType;
			if (pair >= 0 && pair < TSW_COUNT && pair != type && gun->m_items[pair].owned)
				SetSlot(gun->m_items[pair], get_weapon_info((tsweapon_t)pair), mask);
			// drawn again: the view model's body, the p_ model (silenced or not) and the draw event's attach mask
			gun->Unzoom();
			gun->Deploy();
			gun->m_iClientWeaponType = -1; // the next UpdateClientData sends WeaponInfo with the new mask
		}
	}
	Answer("ok %d %d %d %d %d %s", type, wi->attachSupported, wi->attachBuiltin, it.attach, it.active, wi->pszName ? wi->pszName : "");
}

// Called from GameDLLInit.
void H9Attach_Init()
{
	CVAR_REGISTER(&h9_attach_answer);
	g_engfuncs.pfnAddServerCommand("h9_attach", CmdAttach);
}
