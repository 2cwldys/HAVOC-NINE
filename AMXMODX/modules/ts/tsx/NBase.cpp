// vim: set ts=4 sw=4 tw=99 noet:
//
// AMX Mod X, based on AMX Mod by Aleksander Naszko ("OLO").
// Copyright (C) The AMX Mod X Development Team.
// Copyright (C) 2004 Lukasz Wlasinski.
//
// This software is licensed under the GNU General Public License, version 3 or higher.
// Additional exceptions apply. For full license details, see LICENSE.txt or visit:
//     https://alliedmods.net/amxmodx-license

//
// TSX Module
//

#include "amxxmodule.h"
#include "tsx.h"

static cell AMX_NATIVE_CALL get_weapon_name(AMX *amx, cell *params)
{ // from id to name 3 params id, name, len
	int id = params[1];
	if (id<0 || id>=TSMAX_WEAPONS)
	{ 
		MF_LogError(amx, AMX_ERR_NATIVE, "Weapon %d is not valid", id);
		return 0;
	}
	return MF_SetAmxString(amx,params[2],weaponData[id].name,params[3]);
}

static cell AMX_NATIVE_CALL wpnlog_to_name(AMX *amx, cell *params)
{ // from log to name
	int iLen;
	char *log = MF_GetAmxString(amx,params[1],0,&iLen);
	int i;
	for ( i=0; i<TSMAX_WEAPONS; i++ ){
		if ( strcmp(log,weaponData[i].logname ) == 0 )
			return MF_SetAmxString(amx,params[2],weaponData[i].name,params[3]);
	}
	return 0;
}

static cell AMX_NATIVE_CALL wpnlog_to_id(AMX *amx, cell *params)
{ // from log to id
	int iLen;
	char *log = MF_GetAmxString(amx,params[1],0,&iLen);

	int i;
	for (i=0; i<TSMAX_WEAPONS; i++ )
	{
		if ( strcmp(log,weaponData[i].logname) == 0 )
			return i;
	}
	return 0;
}

static cell AMX_NATIVE_CALL get_weapon_logname(AMX *amx, cell *params)
{ // from id to log
	int id = params[1];
	if (id<0 || id>=TSMAX_WEAPONS)
	{
		MF_LogError(amx, AMX_ERR_NATIVE, "Weapon %d is not valid", id);
		return 0;
	}
	return MF_SetAmxString(amx,params[2],weaponData[id].logname,params[3]);
}

static cell AMX_NATIVE_CALL is_melee(AMX *amx, cell *params)
{
	int id = params[1];
	if (id<0 || id>=TSMAX_WEAPONS)
	{ 
		MF_LogError(amx, AMX_ERR_NATIVE, "Weapon %d is not valid", id);
		return 0;
	}
	if ( weaponData[id].melee )
		return 1;
	return 0;
}

// The Specialists 3.0 weapon ids (0-37) and where each keeps its ammo, as the game's Write_<weapon>
// functions set it up: guns reload from the reserve of their caliber (s_weapon_info+8), shared by every
// gun of that caliber; the grenade and the two knives count in their own clip, each unit taking free
// slots (s_weapon_info+0xdc, +0xd0). Kung fu, the flag and the katana have no ammo. H9's reTS adds the
// PPSh-41 (39, caliber 14), the laser rifle (40, caliber 15, plasma cells), the Mech rocket launcher (41, caliber 8)
// the red laser MG42 (42, caliber 16, red energy cells), the smart pistol (43, caliber 1, 9 mm), the smart SMG
// (44, caliber 7, 5.7 mm), the mining laser (45, caliber 17, mining cells), the held flashlight (46, none: it fires nothing) and
// Strategy's Sapper's Torch, construction kit, medpack, sentry kit and satchel (47 to 51) and EntMod's entity mover (52) and Strategy's teleporter kit (53, none: tools); 38 is TSX's thrown knife and no game weapon, so it has no
// ammo either. TS 3.0's own library has weapons 0-37 only (TSWEAPON_COUNT_TS30).
#define TSWEAPON_COUNT_TS30		38
#define TSWEAPON_COUNT			64
static const int weaponCaliber[TSWEAPON_COUNT] = {
	0, 1, 1, 1, 3, 4, 1, 1, 1, 2,
	2, 3, 5, 6, 7, 4, 1, 12, 8, 7,
	3, 2, 9, 2, 0, 0, 3, 4, 10, 0,
	7, 11, 4, 3, 0, 0, 13, 12,
	0, 14, 15, 8, 16, 1, 7, 17, 0, 0, 0, 0, 0, 0, 0, 0, 4,
	6, 1, 2, 4, 4, 8, 8, 2, 3
};

// The weapon in a player's hands, with its clip and spare rounds brought up to date. The messages tell a new weapon a frame late, and a
// clip only as the weapon or its reserve changes, so a gun shot empty would go on reading full: reTS's interface 7 is asked instead.
static int WeaponInHand(CPlayer *pPlayer)
{
	const rets_interface_t *rets = ReTS();
	if (!rets || rets->version < 7 || !rets->GetActiveWeapon)
		return pPlayer->current;
	int wpn = rets->GetActiveWeapon(pPlayer->pEdict);
	if (wpn < 0 || wpn >= TSWEAPON_COUNT)
		return pPlayer->current;
	if (weaponCaliber[wpn])
	{
		pPlayer->weapons[wpn].clip = rets->GetWeaponClip(pPlayer->pEdict, wpn);
		pPlayer->weapons[wpn].ammo = rets->GetAmmoReserve(pPlayer->pEdict, weaponCaliber[wpn]);
	}
	return wpn;
}

static cell AMX_NATIVE_CALL ts_get_user_weapon(AMX *amx, cell *params){
	int id = params[1];
	if (id<1 || id>gpGlobals->maxClients)
	{ 
		MF_LogError(amx, AMX_ERR_NATIVE, "Player %d is not valid", id);
		return 0;
	}
	CPlayer *pPlayer = GET_PLAYER_POINTER_I(id);
	if (pPlayer->ingame)
	{
		int wpn = WeaponInHand(pPlayer);
		cell *cpTemp = MF_GetAmxAddr(amx,params[2]);
		*cpTemp = pPlayer->weapons[wpn].clip;
		cpTemp = MF_GetAmxAddr(amx,params[3]);
		*cpTemp = pPlayer->weapons[wpn].ammo;
		cpTemp = MF_GetAmxAddr(amx,params[4]);
		*cpTemp = pPlayer->weapons[wpn].mode;
		cpTemp = MF_GetAmxAddr(amx,params[5]);
		*cpTemp = pPlayer->weapons[wpn].attach;
		return wpn;
	}
	return 0;
}

static cell AMX_NATIVE_CALL get_user_weapon(AMX *amx, cell *params){
	int id = params[1];
	if (id<1 || id>gpGlobals->maxClients)
	{ 
		MF_LogError(amx, AMX_ERR_NATIVE, "Player %d is not valid", id);
		return 0;
	}
	CPlayer *pPlayer = GET_PLAYER_POINTER_I(id);
	if (pPlayer->ingame)
	{
		int wpn = WeaponInHand(pPlayer);
		cell *cpTemp = MF_GetAmxAddr(amx,params[2]);
		*cpTemp = pPlayer->weapons[wpn].clip;
		cpTemp = MF_GetAmxAddr(amx,params[3]);
		*cpTemp = pPlayer->weapons[wpn].ammo;
		return wpn;
	}
	return 0;
}

#define BEGIN_USER_FUNC(__name) \
	static cell AMX_NATIVE_CALL __name(AMX *amx, cell *params) { \
	int id = params[1]; \
	if (id<1 || id>gpGlobals->maxClients) { \
		MF_LogError(amx, AMX_ERR_NATIVE, "Player %d is not valid", id); \
		return 0; } \
	CPlayer *pPlayer = GET_PLAYER_POINTER_I(id); \
	if (!pPlayer->ingame) { \
		MF_LogError(amx, AMX_ERR_NATIVE, "Player %d is not ingame", id); \
		return 0; }
#define END_USER_FUNC() \
	}

// The gamedata describes the 32-bit game library.
#if defined(__i386__) || defined(_M_IX86)
#define REQUIRE_TS30()
#else
#define REQUIRE_TS30()																\
	MF_LogError(amx, AMX_ERR_NATIVE, "Native %s needs the 32-bit The Specialists 3.0", __FUNCTION__);\
	return 0;
#endif

BEGIN_USER_FUNC(get_user_slots)
	if (const rets_interface_t *rets = ReTS())
	{
		RETS_REQUIRE(rets, GetFreeSlots);
		return rets->GetFreeSlots(pPlayer->pEdict);
	}
	REQUIRE_TS30();
	GET_OFFSET("CBasePlayer", m_iFreeSlots);
	return get_pdata<int>(pPlayer->pEdict, m_iFreeSlots);
END_USER_FUNC()

static cell SetFreeSlots(AMX *amx, CPlayer *pPlayer, int slots);

BEGIN_USER_FUNC(set_user_slots)
	if (!ReTS())
	{
		REQUIRE_TS30();
	}
	return SetFreeSlots(amx, pPlayer, params[2]);
END_USER_FUNC()

BEGIN_USER_FUNC(get_user_state)
	return pPlayer->state;
END_USER_FUNC()

BEGIN_USER_FUNC(get_user_message)
	if (const rets_interface_t *rets = ReTS())
	{
		RETS_REQUIRE(rets, GetAward);
		return (rets->GetAward(pPlayer->pEdict) & 15);
	}
	REQUIRE_TS30();
	GET_OFFSET("CBasePlayer", m_iAward);
	int val = get_pdata<byte>(pPlayer->pEdict, m_iAward);
	return (val & 15);
END_USER_FUNC()

BEGIN_USER_FUNC(set_user_message)
	int message = params[2];
	if (message < 1 || message > 16)
	{
		MF_LogError(amx, AMX_ERR_NATIVE, "Invalid message id: %d", message);
		return 0;
	}
	if (const rets_interface_t *rets = ReTS())
	{
		RETS_REQUIRE(rets, GetAward);
		RETS_REQUIRE(rets, SetAward);
		int award = rets->GetAward(pPlayer->pEdict) & 0xFF; // a byte, as TS 3.0's
		rets->SetAward(pPlayer->pEdict, ((award & ~15) ^ message) & 0xFF);
		return 1;
	}
	REQUIRE_TS30();
	GET_OFFSET("CBasePlayer", m_iAward);
	int val = get_pdata<byte>(pPlayer->pEdict, m_iAward);
	set_pdata<byte>(pPlayer->pEdict, m_iAward, (val & ~15)^message);
	return 1;
END_USER_FUNC()

// The bullet-time flag the game sends to this player alone (TSBTime); slow-pause sets it.
BEGIN_USER_FUNC(set_bullettrail)
	if (const rets_interface_t *rets = ReTS())
	{
		RETS_REQUIRE(rets, SetSlowBullets);
		rets->SetSlowBullets(pPlayer->pEdict, params[2] != 0);
		return 1;
	}
	REQUIRE_TS30();
	GET_OFFSET("CBasePlayer", m_bSlowBullets);
	set_pdata<bool>(pPlayer->pEdict, m_bSlowBullets, params[2] != 0);
	return 1;
END_USER_FUNC()

// Runs a slow-motion or slow-pause powerup for time seconds without one being picked up: held and
// active, as CBasePlayer::UsePowerUp leaves it. The game applies it and ends it itself.
static cell RunPowerup(AMX *amx, CPlayer *pPlayer, int type, float time)
{
	if (const rets_interface_t *rets = ReTS())
	{
		RETS_REQUIRE(rets, SetHeldPowerup);
		RETS_REQUIRE(rets, SetPowerups);
		RETS_REQUIRE(rets, SetPowerupTime);
		RETS_REQUIRE(rets, SetPowerupExpireTime);
		rets->SetHeldPowerup(pPlayer->pEdict, type);
		rets->SetPowerups(pPlayer->pEdict, type);
		rets->SetPowerupTime(pPlayer->pEdict, (int)time);
		rets->SetPowerupExpireTime(pPlayer->pEdict, gpGlobals->time + time);
		return 1;
	}
	GET_OFFSET("CBasePlayer", m_iPowerups);
	GET_OFFSET("CBasePlayer", m_iHeldPowerup);
	GET_OFFSET("CBasePlayer", m_flPowerupExpireTime);
	GET_OFFSET("CBasePlayer", m_iPowerupTime);
	set_pdata<int>(pPlayer->pEdict, m_iHeldPowerup, type);
	set_pdata<int>(pPlayer->pEdict, m_iPowerups, type);
	set_pdata<int>(pPlayer->pEdict, m_iPowerupTime, (int)time);
	set_pdata<float>(pPlayer->pEdict, m_flPowerupExpireTime, gpGlobals->time+time);
	return 1;
}

BEGIN_USER_FUNC(set_fake_slowmo)
	if (!ReTS())
	{
		REQUIRE_TS30();
	}
	return RunPowerup(amx, pPlayer, TSPWUP_SLOWMO, amx_ctof(params[2]));
END_USER_FUNC()

BEGIN_USER_FUNC(set_fake_slowpause)
	if (!ReTS())
	{
		REQUIRE_TS30();
	}
	return RunPowerup(amx, pPlayer, TSPWUP_SLOWPAUSE, amx_ctof(params[2]));
END_USER_FUNC()

// When the slow motion this player runs ends: his ts_set_speed, or his slow-motion or slow-pause powerup.
BEGIN_USER_FUNC(is_in_slowmo)
	if (pPlayer->speedActive)
		return amx_ftoc(pPlayer->speedEnd);
	if (const rets_interface_t *rets = ReTS())
	{
		RETS_REQUIRE(rets, GetPowerups);
		RETS_REQUIRE(rets, GetPowerupExpireTime);
		if (rets->GetPowerups(pPlayer->pEdict) & (TSPWUP_SLOWMO | TSPWUP_SLOWPAUSE))
			return amx_ftoc(rets->GetPowerupExpireTime(pPlayer->pEdict));
		return 0;
	}
	REQUIRE_TS30();
	GET_OFFSET("CBasePlayer", m_iPowerups);
	GET_OFFSET("CBasePlayer", m_flPowerupExpireTime);
	if (get_pdata<int>(pPlayer->pEdict, m_iPowerups) & (TSPWUP_SLOWMO | TSPWUP_SLOWPAUSE))
		return amx_ftoc(get_pdata<float>(pPlayer->pEdict, m_flPowerupExpireTime));
	return 0;
END_USER_FUNC()

// The Specialists 3.0 slows a player with CBasePlayer::GoSlow: his movement eases to m_flSlowMotionGo
// (pev->fuser1 follows it, and the player's movement and animations run at that rate) and his client is
// told m_flSlowMotionTarget. TSX does the same for ts_set_speed, every frame until it wears off.
static int SlowMotionGo = -1;
static int SlowMotionTarget = -1;
static int SlowMotionScale = -1;

static void GoSlow(edict_t *pEdict, float speed)
{
	float go = pEdict->v.iuser1 ? 1.0f : speed;
	if (const rets_interface_t *rets = ReTS())
	{
		rets->SetSlowMotionGo(pEdict, go); // set_speed checked these are there
		rets->SetSlowMotionTarget(pEdict, speed);
		return;
	}
	set_pdata<float>(pEdict, SlowMotionGo, go);
	set_pdata<float>(pEdict, SlowMotionTarget, speed);
}

// Back to normal, unless the player runs a slow powerup of his own, whose slow motion the game keeps.
static void EndSlow(edict_t *pEdict)
{
	const rets_interface_t *rets = ReTS();
	float scale = rets ? rets->GetSlowMotionScale(pEdict) : get_pdata<float>(pEdict, SlowMotionScale);
	if (scale == 0.0f)
		GoSlow(pEdict, 1.0f);
}

// The game's slow motion also slows the grenades, thrown knives and dropped guns (WorldGun) around its
// player (CBasePlayer::SlowMotionFlow), knives and guns only while they move: CBaseEntity::GoSlow
// stores the rate in pev->fuser1, and their physics (CTSPhysicObject::WaitThink) scale velocity,
// spin and gravity by it until it is 1.0 again. TSX does the same for the ones in a ts_set_speed aura.
static const char *speedClassnames[] = { "grenade", "knife", "WorldGun" };

static bool InSpeedAura(CPlayer *pPlayer, edict_t *pEdict)
{
	return (pEdict->v.origin - pPlayer->pEdict->v.origin).Length() <= pPlayer->speedAura;
}

static edict_t *SpeedEntity(CPlayer *pPlayer, int i)
{
	edict_t *pEdict = INDEXENT(pPlayer->speedEntities[i].index);
	if (FNullEnt(pEdict) || pEdict->free || pEdict->serialnumber != pPlayer->speedEntities[i].serial)
		return NULL;
	return pEdict;
}

static void UpdateSpeedEntities(CPlayer *pPlayer)
{
	// The ones already slowed keep the rate while they stay in the aura.
	for (int i = 0; i < pPlayer->speedEntityCount; )
	{
		edict_t *pEdict = SpeedEntity(pPlayer, i);
		if (pEdict && InSpeedAura(pPlayer, pEdict))
		{
			pEdict->v.fuser1 = pPlayer->speedValue;
			++i;
			continue;
		}
		if (pEdict)
			pEdict->v.fuser1 = 1.0f;
		pPlayer->speedEntities[i] = pPlayer->speedEntities[--pPlayer->speedEntityCount];
	}

	for (size_t c = 0; c < sizeof(speedClassnames) / sizeof(speedClassnames[0]); ++c)
	{
		edict_t *pEdict = NULL;
		while (pPlayer->speedEntityCount < TS_SPEED_ENTITIES &&
			!FNullEnt(pEdict = FIND_ENTITY_BY_STRING(pEdict, "classname", speedClassnames[c])))
		{
			if (!pEdict->pvPrivateData || !InSpeedAura(pPlayer, pEdict))
				continue;
			if (c > 0 && pEdict->v.velocity == Vector(0, 0, 0))
				continue;
			int index = ENTINDEX(pEdict);
			int i;
			for (i = 0; i < pPlayer->speedEntityCount; ++i)
			{
				if (pPlayer->speedEntities[i].index == index)
					break;
			}
			if (i < pPlayer->speedEntityCount)
				continue;
			pEdict->v.fuser1 = pPlayer->speedValue;
			pPlayer->speedEntities[i].index = index;
			pPlayer->speedEntities[i].serial = pEdict->serialnumber;
			++pPlayer->speedEntityCount;
		}
	}
}

void UpdateSpeed(CPlayer *pPlayer)
{
	if (gpGlobals->time >= pPlayer->speedEnd)
	{
		EndSpeed(pPlayer);
		return;
	}

	UpdateSpeedEntities(pPlayer);

	for (int i = 1; i <= gpGlobals->maxClients; ++i)
	{
		CPlayer *pOther = GET_PLAYER_POINTER_I(i);
		edict_t *pEdict = pOther->pEdict;
		if (!pOther->ingame || !pEdict || !pEdict->pvPrivateData)
			continue;

		bool inAura = pOther == pPlayer ||
			(pOther->IsAlive() && (pEdict->v.origin - pPlayer->pEdict->v.origin).Length() <= pPlayer->speedAura);

		if (inAura)
		{
			GoSlow(pEdict, pPlayer->speedValue);
			pOther->speedBy = pPlayer->index;
		}
		else if (pOther->speedBy == pPlayer->index)
		{
			EndSlow(pEdict);
			pOther->speedBy = 0;
		}
	}
}

void EndSpeed(CPlayer *pPlayer)
{
	pPlayer->speedActive = false;

	for (int i = 0; i < pPlayer->speedEntityCount; ++i)
	{
		edict_t *pEdict = SpeedEntity(pPlayer, i);
		if (pEdict)
			pEdict->v.fuser1 = 1.0f;
	}
	pPlayer->speedEntityCount = 0;

	for (int i = 1; i <= gpGlobals->maxClients; ++i)
	{
		CPlayer *pOther = GET_PLAYER_POINTER_I(i);
		if (pOther->speedBy != pPlayer->index)
			continue;
		pOther->speedBy = 0;
		if (pOther->pEdict && pOther->pEdict->pvPrivateData)
			EndSlow(pOther->pEdict);
	}
}

BEGIN_USER_FUNC(set_speed)
	if (const rets_interface_t *rets = ReTS())
	{
		RETS_REQUIRE(rets, SetSlowMotionGo);
		RETS_REQUIRE(rets, SetSlowMotionTarget);
		RETS_REQUIRE(rets, GetSlowMotionScale);
	}
	else
	{
		REQUIRE_TS30();
		GET_OFFSET("CBasePlayer", m_flSlowMotionGo);
		GET_OFFSET("CBasePlayer", m_flSlowMotionTarget);
		GET_OFFSET("CBasePlayer", m_flSlowMotionScale);
		SlowMotionGo = m_flSlowMotionGo;
		SlowMotionTarget = m_flSlowMotionTarget;
		SlowMotionScale = m_flSlowMotionScale;
	}
	float speed = amx_ctof(params[2]);
	float aura = amx_ctof(params[3]);
	float time = amx_ctof(params[4]);
	if (speed < 0.0f || aura < 0.0f || time < 0.0f)
	{
		MF_LogError(amx, AMX_ERR_NATIVE, "Invalid speed %f, aura %f or time %f", speed, aura, time);
		return 0;
	}
	pPlayer->speedActive = true;
	pPlayer->speedValue = speed;
	pPlayer->speedAura = aura;
	pPlayer->speedEnd = gpGlobals->time + time;
	UpdateSpeed(pPlayer);
	return 1;
END_USER_FUNC()

// The game sends the player's slow-motion target to his client (TSSlowMo), which plays his sounds and
// effects at that rate; his own movement keeps its speed.
BEGIN_USER_FUNC(set_physics_speed)
	if (const rets_interface_t *rets = ReTS())
	{
		RETS_REQUIRE(rets, SetSlowMotionTarget);
		rets->SetSlowMotionTarget(pPlayer->pEdict, amx_ctof(params[2]));
		return 1;
	}
	REQUIRE_TS30();
	GET_OFFSET("CBasePlayer", m_flSlowMotionTarget);
	set_pdata<float>(pPlayer->pEdict, m_flSlowMotionTarget, amx_ctof(params[2]));
	return 1;
END_USER_FUNC()

BEGIN_USER_FUNC(is_running_powerup)
	if (const rets_interface_t *rets = ReTS())
	{
		RETS_REQUIRE(rets, GetPowerups);
		return rets->GetPowerups(pPlayer->pEdict);
	}
	REQUIRE_TS30();
	GET_OFFSET("CBasePlayer", m_iPowerups);
	return get_pdata<int>(pPlayer->pEdict, m_iPowerups);
END_USER_FUNC()

// The game runs a powerup only while it is also held; one started here lasts the held duration, as
// CBasePlayer::UsePowerUp starts it.
BEGIN_USER_FUNC(force_powerup_run)
	if (const rets_interface_t *rets = ReTS())
	{
		RETS_REQUIRE(rets, GetPowerups);
		RETS_REQUIRE(rets, GetPowerupTime);
		RETS_REQUIRE(rets, SetPowerupExpireTime);
		RETS_REQUIRE(rets, SetHeldPowerup);
		RETS_REQUIRE(rets, SetPowerups);
		if (!rets->GetPowerups(pPlayer->pEdict))
			rets->SetPowerupExpireTime(pPlayer->pEdict, gpGlobals->time + rets->GetPowerupTime(pPlayer->pEdict));
		rets->SetHeldPowerup(pPlayer->pEdict, params[2]);
		rets->SetPowerups(pPlayer->pEdict, params[2]);
		return 1;
	}
	REQUIRE_TS30();
	GET_OFFSET("CBasePlayer", m_iPowerups);
	GET_OFFSET("CBasePlayer", m_iHeldPowerup);
	GET_OFFSET("CBasePlayer", m_flPowerupExpireTime);
	GET_OFFSET("CBasePlayer", m_iPowerupTime);
	if (!get_pdata<int>(pPlayer->pEdict, m_iPowerups))
		set_pdata<float>(pPlayer->pEdict, m_flPowerupExpireTime, gpGlobals->time + get_pdata<int>(pPlayer->pEdict, m_iPowerupTime));
	set_pdata<int>(pPlayer->pEdict, m_iHeldPowerup, params[2]);
	set_pdata<int>(pPlayer->pEdict, m_iPowerups, params[2]);
	return 1;
END_USER_FUNC()

BEGIN_USER_FUNC(has_superjump)
	if (const rets_interface_t *rets = ReTS())
	{
		RETS_REQUIRE(rets, GetLowGravity);
		return rets->GetLowGravity(pPlayer->pEdict) ? 1 : 0;
	}
	REQUIRE_TS30();
	GET_OFFSET("CBasePlayer", m_bLowGravity);
	return get_pdata<bool>(pPlayer->pEdict, m_bLowGravity) ? 1 : 0;
END_USER_FUNC()

BEGIN_USER_FUNC(has_fupowerup)
	if (const rets_interface_t *rets = ReTS())
	{
		RETS_REQUIRE(rets, GetKungFu);
		return rets->GetKungFu(pPlayer->pEdict) ? 1 : 0;
	}
	REQUIRE_TS30();
	GET_OFFSET("CBasePlayer", m_iKungFu);
	return get_pdata<byte>(pPlayer->pEdict, m_iKungFu) ? 1 : 0;
END_USER_FUNC()

#define TS_WEAPON_STATUS_SIZE	56 // sizeof(s_weapon_status)


static const int weaponUnitSlots[TSWEAPON_COUNT] = {
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 7, 1, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 1, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0
};

// The game's own functions: the ammo table by caliber (whose iMaxCarry follows the ammocount cvar) and
// the move speed it gives a player for his free slots.
typedef void *(*GetAmmoInfoFunc)(int caliber);
typedef float (*GetSpeedBySlotsFunc)(void *pPlayer);
#if defined(_WIN32)
typedef void (__fastcall *SetPlayerSpeedFunc)(void *pPlayer, int edx, float speed);
#else
typedef void (*SetPlayerSpeedFunc)(void *pPlayer, float speed);
#endif

// Sets the player's free slots and the move speed that follows from them, as the game's own throws,
// pickups and drops do: GetSpeedBySlots, then CBasePlayer::SetPlayerSpeed.
static cell SetFreeSlots(AMX *amx, CPlayer *pPlayer, int slots)
{
	if (const rets_interface_t *rets = ReTS())
	{
		RETS_REQUIRE(rets, SetFreeSlots);
		RETS_REQUIRE(rets, GetSpeedBySlots);
		RETS_REQUIRE(rets, SetPlayerSpeed);
		rets->SetFreeSlots(pPlayer->pEdict, slots);
		rets->SetPlayerSpeed(pPlayer->pEdict, rets->GetSpeedBySlots(pPlayer->pEdict));
		return 1;
	}
	GET_OFFSET("CBasePlayer", m_iFreeSlots);
	GET_SIGNATURE("GetSpeedBySlots", GetSpeedBySlots);
	GET_SIGNATURE("SetPlayerSpeed", SetPlayerSpeed);
	set_pdata<int>(pPlayer->pEdict, m_iFreeSlots, slots);
	void *pvPlayer = pPlayer->pEdict->pvPrivateData;
	float speed = reinterpret_cast<GetSpeedBySlotsFunc>(GetSpeedBySlots)(pvPlayer);
#if defined(_WIN32)
	reinterpret_cast<SetPlayerSpeedFunc>(SetPlayerSpeed)(pvPlayer, 0, speed);
#else
	reinterpret_cast<SetPlayerSpeedFunc>(SetPlayerSpeed)(pvPlayer, speed);
#endif
	return 1;
}

// A player's weapon_tsgun, the one item that holds his whole arsenal.
static edict_t *GetPlayerGun(edict_t *pPlayer)
{
	edict_t *pGun = NULL;

	while (!FNullEnt(pGun = FIND_ENTITY_BY_STRING(pGun, "classname", "weapon_tsgun")))
	{
		if (pGun->v.owner == pPlayer && pGun->pvPrivateData)
			return pGun;
	}

	return NULL;
}

BEGIN_USER_FUNC(get_user_ammo)
	int weapon = params[2];
	if (weapon < 0 || weapon >= TSWEAPON_COUNT)
	{
		MF_LogError(amx, AMX_ERR_NATIVE, "Weapon %d is not valid", weapon);
		return 0;
	}
	if (!weaponCaliber[weapon] && !weaponUnitSlots[weapon])
		return 0;
	const rets_interface_t *rets = ReTS();
	if (!rets)
	{
		REQUIRE_TS30();
		if (weapon >= TSWEAPON_COUNT_TS30)
		{
			MF_LogError(amx, AMX_ERR_NATIVE, "Weapon %d is not in TS 3.0", weapon);
			return 0;
		}
	}
	edict_t *pGun = GetPlayerGun(pPlayer->pEdict);
	if (!pGun)
		return 0;
	if (rets)
	{
		if (weaponCaliber[weapon])
		{
			RETS_REQUIRE(rets, GetAmmoReserve);
			return rets->GetAmmoReserve(pPlayer->pEdict, weaponCaliber[weapon]);
		}
		RETS_REQUIRE(rets, GetWeaponOwned);
		RETS_REQUIRE(rets, GetWeaponClip);
		if (!rets->GetWeaponOwned(pPlayer->pEdict, weapon))
			return 0;
		return rets->GetWeaponClip(pPlayer->pEdict, weapon);
	}
	if (weaponCaliber[weapon])
	{
		GET_OFFSET("CTSGun", m_ammoReserve);
		return get_pdata<int>(pGun, m_ammoReserve, weaponCaliber[weapon]);
	}
	GET_OFFSET("CTSGun", m_weaponStatus);
	GET_OFFSET("s_weapon_status", bOwned);
	GET_OFFSET("s_weapon_status", iClip);
	int status = m_weaponStatus + weapon * TS_WEAPON_STATUS_SIZE;
	if (!get_pdata<bool>(pGun, status + bOwned))
		return 0;
	return get_pdata<int>(pGun, status + iClip);
END_USER_FUNC()

BEGIN_USER_FUNC(set_user_ammo)
	int weapon = params[2];
	int ammo = params[3];
	if (weapon < 0 || weapon >= TSWEAPON_COUNT)
	{
		MF_LogError(amx, AMX_ERR_NATIVE, "Weapon %d is not valid", weapon);
		return 0;
	}
	if (ammo < 0)
	{
		MF_LogError(amx, AMX_ERR_NATIVE, "Invalid ammo amount: %d", ammo);
		return 0;
	}
	if (!weaponCaliber[weapon] && !weaponUnitSlots[weapon])
		return 0;
	const rets_interface_t *rets = ReTS();
	if (!rets)
	{
		REQUIRE_TS30();
		if (weapon >= TSWEAPON_COUNT_TS30)
		{
			MF_LogError(amx, AMX_ERR_NATIVE, "Weapon %d is not in TS 3.0", weapon);
			return 0;
		}
	}
	edict_t *pGun = GetPlayerGun(pPlayer->pEdict);
	if (!pGun)
		return 0;
	if (rets)
	{
		if (weaponCaliber[weapon])
		{
			RETS_REQUIRE(rets, GetAmmoMaxCarry);
			RETS_REQUIRE(rets, SetAmmoReserve);
			// No more than the game's own AddAmmo lets the caliber hold.
			int maxCarry = rets->GetAmmoMaxCarry(weaponCaliber[weapon]);
			rets->SetAmmoReserve(pPlayer->pEdict, weaponCaliber[weapon], ammo < maxCarry ? ammo : maxCarry);
			return 1;
		}
		if (ammo < 1)
			return 0;
		RETS_REQUIRE(rets, GetWeaponOwned);
		RETS_REQUIRE(rets, GetWeaponClip);
		RETS_REQUIRE(rets, SetWeaponClip);
		RETS_REQUIRE(rets, GetFreeSlots);
		RETS_REQUIRE(rets, GetSpeedBySlots);
		RETS_REQUIRE(rets, SetPlayerSpeed);
		if (!rets->GetWeaponOwned(pPlayer->pEdict, weapon))
			return 0;
		int slots = (ammo - rets->GetWeaponClip(pPlayer->pEdict, weapon)) * weaponUnitSlots[weapon];
		if (slots > rets->GetFreeSlots(pPlayer->pEdict))
			return 0;
		// reTS derives the free slots from the arsenal, these units included, so the clip alone
		// moves them; the move speed then follows, as after the game's own pickups and throws.
		rets->SetWeaponClip(pPlayer->pEdict, weapon, ammo);
		rets->SetPlayerSpeed(pPlayer->pEdict, rets->GetSpeedBySlots(pPlayer->pEdict));
		return 1;
	}
	if (weaponCaliber[weapon])
	{
		GET_OFFSET("CTSGun", m_ammoReserve);
		GET_OFFSET("s_ammo_info", iMaxCarry);
		GET_SIGNATURE("get_ammo_info", GetAmmoInfo);
		// No more than the game's own AddAmmo lets the caliber hold.
		void *info = reinterpret_cast<GetAmmoInfoFunc>(GetAmmoInfo)(weaponCaliber[weapon]);
		int maxCarry = *reinterpret_cast<int *>(reinterpret_cast<char *>(info) + iMaxCarry);
		set_pdata<int>(pGun, m_ammoReserve, ammo < maxCarry ? ammo : maxCarry, weaponCaliber[weapon]);
		return 1;
	}
	// A stack is never empty: the game drops it when the last unit goes. Its units hold free slots,
	// which the game hands back one unit at a time as they are thrown.
	if (ammo < 1)
		return 0;
	GET_OFFSET("CTSGun", m_weaponStatus);
	GET_OFFSET("s_weapon_status", bOwned);
	GET_OFFSET("s_weapon_status", iClip);
	GET_OFFSET("CBasePlayer", m_iFreeSlots);
	int status = m_weaponStatus + weapon * TS_WEAPON_STATUS_SIZE;
	if (!get_pdata<bool>(pGun, status + bOwned))
		return 0;
	int slots = (ammo - get_pdata<int>(pGun, status + iClip)) * weaponUnitSlots[weapon];
	int freeSlots = get_pdata<int>(pPlayer->pEdict, m_iFreeSlots);
	if (slots > freeSlots)
		return 0;
	if (!SetFreeSlots(amx, pPlayer, freeSlots - slots))
		return 0;
	set_pdata<int>(pGun, status + iClip, ammo);
	return 1;
END_USER_FUNC()

static cell AMX_NATIVE_CALL set_user_cash(AMX *amx, cell *params)
{
	int id = params[1];
	if (id<1 || id>gpGlobals->maxClients)
	{ 
		MF_LogError(amx, AMX_ERR_NATIVE, "Player %d is not valid", id);
		return 0;
	}
	CPlayer *pPlayer = GET_PLAYER_POINTER_I(id);
	if (const rets_interface_t *rets = ReTS())
	{
		RETS_REQUIRE(rets, SetCash);
		if (pPlayer->ingame)
		{
			rets->SetCash(pPlayer->pEdict, params[2]);
			pPlayer->money = params[2];
		}
		return 0;
	}
	REQUIRE_TS30();
	GET_OFFSET("CBasePlayer", m_iCash);
	if (pPlayer->ingame)
	{
		set_pdata<int>(pPlayer->pEdict, m_iCash, params[2]);
		pPlayer->money = params[2];
	}
	return 0;
}

static cell AMX_NATIVE_CALL get_user_cash(AMX *amx, cell *params)
{
	int id = params[1];
	if (id<1 || id>gpGlobals->maxClients)
	{ 
		MF_LogError(amx, AMX_ERR_NATIVE, "Player %d is not valid", id);
		return 0;
	}
	CPlayer *pPlayer = GET_PLAYER_POINTER_I(id);
	if (pPlayer->ingame)
	{
		return pPlayer->money;
	}
	return 0;
}

static cell AMX_NATIVE_CALL get_user_space(AMX *amx, cell *params){
	int id = params[1];
	if (id<1 || id>gpGlobals->maxClients)
	{ 
		MF_LogError(amx, AMX_ERR_NATIVE, "Player %d is not valid", id);
		return 0;
	}
	CPlayer *pPlayer = GET_PLAYER_POINTER_I(id);
	if (pPlayer->ingame)
	{
		return pPlayer->space;
	}
	return 0;
}

static cell AMX_NATIVE_CALL get_user_pwup(AMX *amx, cell *params){
	int id = params[1];
	if (id<1 || id>gpGlobals->maxClients)
	{ 
		MF_LogError(amx, AMX_ERR_NATIVE, "Player %d is not valid", id);
		return 0;
	}
	CPlayer *pPlayer = GET_PLAYER_POINTER_I(id);
	if (pPlayer->ingame)
	{
		cell *cpTemp = MF_GetAmxAddr(amx,params[2]);
		*cpTemp = pPlayer->PwUpValue;
		return pPlayer->PwUp;
	}
	return 0;
}

static cell AMX_NATIVE_CALL get_user_items(AMX *amx, cell *params)
{
	int id = params[1];
	if (id<1 || id>gpGlobals->maxClients)
	{ 
		MF_LogError(amx, AMX_ERR_NATIVE, "Player %d is not valid", id);
		return 0;
	}
	CPlayer *pPlayer = GET_PLAYER_POINTER_I(id);
	if (pPlayer->ingame)
	{
		return pPlayer->items;
	}
	return 0;
}

static cell AMX_NATIVE_CALL get_killingStreak(AMX *amx, cell *params)
{
	int id = params[1];
	if (id<1 || id>gpGlobals->maxClients)
	{ 
		MF_LogError(amx, AMX_ERR_NATIVE, "Player %d is not valid", id);
		return 0;
	}
	CPlayer *pPlayer = GET_PLAYER_POINTER_I(id);
	if (pPlayer->ingame)
	{
		return pPlayer->killingSpree;
	}
	return 0;
}

static cell AMX_NATIVE_CALL get_lastFrag(AMX *amx, cell *params)
{
	int id = params[1];
	if (id<1 || id>gpGlobals->maxClients)
	{ 
		MF_LogError(amx, AMX_ERR_NATIVE, "Player %d is not valid", id);
		return 0;
	}
	CPlayer *pPlayer = GET_PLAYER_POINTER_I(id);
	if (pPlayer->ingame)
	{
		return pPlayer->lastFrag;
	}
	return 0;
}

static cell AMX_NATIVE_CALL get_killflags(AMX *amx, cell *params)
{
	int id = params[1];
	if (id<1 || id>gpGlobals->maxClients)
	{ 
		MF_LogError(amx, AMX_ERR_NATIVE, "Player %d is not valid", id);
		return 0;
	}
	CPlayer *pPlayer = GET_PLAYER_POINTER_I(id);
	if ( pPlayer->ingame ){
		return pPlayer->killFlags;
	}
	return 0;
}

static cell AMX_NATIVE_CALL give_weapon(AMX *amx, cell *params)
{ // index,weapon,clips,extra
	int id = params[1];
	if (id<1 || id>gpGlobals->maxClients)
	{ 
		MF_LogError(amx, AMX_ERR_NATIVE, "Player %d is not valid", id);
		return 0;
	}
	CPlayer *pPlayer = GET_PLAYER_POINTER_I(id);
	if (!pPlayer->ingame || !pPlayer->IsAlive())
	{
		return 0;
	}

	// can he carry this weapon check ?

	string_t item = MAKE_STRING("ts_groundweapon"); 
	edict_t	*pent = CREATE_NAMED_ENTITY( item );
	if ( FNullEnt( pent ) ){
		return 0;
	}

	KeyValueData pkvd;
	char szTemp[16];

	sprintf(szTemp,"%d",(int)params[2]);

	pkvd.szClassName = (char *)STRING(pent->v.classname);
	pkvd.szKeyName = "tsweaponid"; // weapon
	pkvd.szValue = szTemp;
	pkvd.fHandled = false;
	MDLL_KeyValue(pent, &pkvd);

	pkvd.szClassName = (char *)STRING(pent->v.classname);
	pkvd.szKeyName = "wduration"; // duration
	pkvd.szValue = "180";
	pkvd.fHandled = false;
	MDLL_KeyValue(pent, &pkvd);

	sprintf(szTemp,"%d",(int)params[3]); 

	pkvd.szClassName = (char *)STRING(pent->v.classname);
	pkvd.szKeyName = "wextraclip"; // clips
	pkvd.szValue = szTemp;
	pkvd.fHandled = false;
	MDLL_KeyValue(pent, &pkvd);

	sprintf(szTemp,"%d",(int)params[4]);

	pkvd.szClassName = (char *)STRING(pent->v.classname);
	pkvd.szKeyName = "spawnflags"; // attachements :flashlight,lasersight,scope..
	pkvd.szValue = szTemp;
	pkvd.fHandled = false;
	MDLL_KeyValue(pent, &pkvd);

/*
	pkvd.szClassName = "ts_groundweapon";
	pkvd.szKeyName = "message";
	pkvd.szValue = "";
	pMDLL_KeyValue(pEntity, &pkvd);
*/

	MDLL_Spawn(pent);

	pent->v.origin = pPlayer->pEdict->v.origin;

	MDLL_Use(pent, pPlayer->pEdict);

	REMOVE_ENTITY(pent);

	return 1;

}

static cell AMX_NATIVE_CALL create_pwup(AMX *amx, cell *params){ // pwup ,origin[3]

	string_t item = MAKE_STRING("ts_powerup"); 
	edict_t	*pent = CREATE_NAMED_ENTITY( item );
	if ( FNullEnt( pent ) ){
		return 0;
	}

	KeyValueData pkvd;
	char szTemp[16];

	sprintf(szTemp,"%d",(int)params[1]);

	pkvd.szClassName = (char *)STRING(pent->v.classname);
	pkvd.szKeyName = "pwuptype"; // type
	pkvd.szValue = szTemp;
	pkvd.fHandled = false;
	MDLL_KeyValue(pent, &pkvd);

	pkvd.szClassName = (char *)STRING(pent->v.classname);
	pkvd.szKeyName = "pwupduration"; // duration
	pkvd.szValue = "60";
	pkvd.fHandled = false;
	MDLL_KeyValue(pent, &pkvd);

/*
	pkvd.szClassName = (char *)STRING(pent->v.classname);
	pkvd.szKeyName = "message";
	pkvd.szValue = "";
	pMDLL_KeyValue(pEntity, &pkvd);
*/
	MDLL_Spawn(pent);

	// Plugins built before the include declared the origin pass the type alone; their powerup stays
	// at 0 0 0, where Spawn put it, for the plugin to move.
	if (params[0] / sizeof(cell) >= 2)
	{
		cell *vInput = MF_GetAmxAddr(amx,params[2]);

		float fNewX = *(float *)((void *)&vInput[0]);
		float fNewY = *(float *)((void *)&vInput[1]);
		float fNewZ = *(float *)((void *)&vInput[2]);

		vec3_t vNewValue = vec3_t(fNewX, fNewY, fNewZ);

		// Linked there, as CTSPowerUp::Spawn links it, so players touch it there at once.
		SET_ORIGIN(pent, vNewValue);
	}

	return ENTINDEX(pent);
}

// The game's own pickup of a powerup. Its touch is set only once the powerup has landed
// (CTSPowerUp::OnGround), and never with nopowerup 1 or in the objective modes, so give_pwup calls it
// directly rather than through the entity's touch.
#if defined(_WIN32)
typedef void (__fastcall *PowerUpWaitTouchFunc)(void *pPowerup, int edx, void *pOther);
#else
typedef void (*PowerUpWaitTouchFunc)(void *pPowerup, void *pOther);
#endif

static cell AMX_NATIVE_CALL give_pwup(AMX *amx, cell *params)
{ // index,pwupentindex
	edict_t* pent = INDEXENT(params[2]);
	if ( FNullEnt( pent ) || strcmp("ts_powerup",STRING(pent->v.classname))!=0 ){
		return 0;
	}
	
	int id = params[1];
	if (id<1 || id>gpGlobals->maxClients)
	{ 
		MF_LogError(amx, AMX_ERR_NATIVE, "Invalid player %d", id);
		return 0;
	}
	CPlayer *pPlayer = GET_PLAYER_POINTER_I(id);
	if (!pPlayer->ingame || !pPlayer->IsAlive())
	{
		MF_LogError(amx, AMX_ERR_NATIVE, "Player %d is not ingame.", id);
		return 0;
	}

	pent->v.origin = pPlayer->pEdict->v.origin;

	static void *WaitTouch = nullptr;
	if (!WaitTouch && MainConfig)
		MainConfig->GetMemSig("CTSPowerUp::WaitTouch", &WaitTouch);

	// reTS hands over its pickup (interface 6 on); TS 3.0's is found by signature; without either
	// (another game library), the touch the powerup has, if any.
	const rets_interface_t *rets = ReTS();
	if (rets && rets->version >= 6 && rets->PowerUpTouch)
		rets->PowerUpTouch(pent, pPlayer->pEdict);
	else if (WaitTouch && pent->pvPrivateData && pPlayer->pEdict->pvPrivateData)
	{
#if defined(_WIN32)
		reinterpret_cast<PowerUpWaitTouchFunc>(WaitTouch)(pent->pvPrivateData, 0, pPlayer->pEdict->pvPrivateData);
#else
		reinterpret_cast<PowerUpWaitTouchFunc>(WaitTouch)(pent->pvPrivateData, pPlayer->pEdict->pvPrivateData);
#endif
	}
	else
		MDLL_Touch(pent, pPlayer->pEdict);

	REMOVE_ENTITY(pent);

	return 1;

}

// A weapon's exact state (reTS's interface 9). Each answers 0 with another game library or an older reTS.
static const rets_interface_t *WeaponStates(AMX *amx, cell *params, edict_t **player)
{
	int id = params[1];
	if (id<1 || id>gpGlobals->maxClients)
	{
		MF_LogError(amx, AMX_ERR_NATIVE, "Player %d is not valid", id);
		return nullptr;
	}
	CPlayer *pPlayer = GET_PLAYER_POINTER_I(id);
	const rets_interface_t *rets = ReTS();
	if (!pPlayer->ingame || !rets || rets->version < 9)
		return nullptr;
	*player = pPlayer->pEdict;
	return rets;
}

static cell AMX_NATIVE_CALL weapon_state(AMX *amx, cell *params)
{ // index,weapon,state[TSWS_SIZE]
	edict_t *player;
	int state[RETS_WS_COUNT];
	const rets_interface_t *rets = WeaponStates(amx, params, &player);
	if (!rets || !rets->WeaponState(player, params[2], state))
		return 0;
	cell *out = MF_GetAmxAddr(amx, params[3]);
	for (int i = 0; i < RETS_WS_COUNT; i++)
		out[i] = state[i];
	return 1;
}

static cell AMX_NATIVE_CALL take_weapon(AMX *amx, cell *params)
{ // index,weapon,state[TSWS_SIZE]
	edict_t *player;
	int state[RETS_WS_COUNT];
	const rets_interface_t *rets = WeaponStates(amx, params, &player);
	int taken = rets ? rets->TakeWeapon(player, params[2], state) : 0;
	if (!taken)
		return 0;
	cell *out = MF_GetAmxAddr(amx, params[3]);
	for (int i = 0; i < RETS_WS_COUNT; i++)
		out[i] = state[i];
	return taken;
}

static cell AMX_NATIVE_CALL put_weapon(AMX *amx, cell *params)
{ // index,weapon,const state[TSWS_SIZE],flags
	edict_t *player;
	int state[RETS_WS_COUNT];
	const rets_interface_t *rets = WeaponStates(amx, params, &player);
	if (!rets)
		return 0;
	cell *in = MF_GetAmxAddr(amx, params[3]);
	for (int i = 0; i < RETS_WS_COUNT; i++)
		state[i] = in[i];
	return rets->PutWeapon(player, params[2], state, params[4]);
}

// The weapons in the player's hands that belong to items of AMX Mod X's plugins (reTS interface 11, BindWeaponsFor, owner 1): the game never
// drops, disarms or scatters them, and ts_takeweapon refuses them. msscript's gear keeps a mask of its own beside this one. 1, or 0 with an older reTS.
static cell AMX_NATIVE_CALL bind_weapons(AMX *amx, cell *params)
{ // index,low,high
	edict_t *player;
	const rets_interface_t *rets = WeaponStates(amx, params, &player);
	if (!rets || rets->version < 11 || !rets->BindWeaponsFor)
		return 0;
	rets->BindWeaponsFor(player, 1, (unsigned int)params[2], (unsigned int)params[3]);
	return 1;
}

static cell AMX_NATIVE_CALL ts_setup(AMX *amx, cell *params)
{ // index,pwupentindex
	gKnifeOffset = params[1];
	return 1;
}

static cell AMX_NATIVE_CALL register_forward(AMX *amx, cell *params)
{ // forward 
	return 1;
}

static cell AMX_NATIVE_CALL get_maxweapons(AMX *amx, cell *params)
{
	return TSMAX_WEAPONS;
}

static cell AMX_NATIVE_CALL get_stats_size(AMX *amx, cell *params)
{
	return 8;
}

static cell AMX_NATIVE_CALL is_custom(AMX *amx, cell *params)
{
	int weapon = params[1];
	if (weapon < TSMAX_WEAPONS-TSMAX_CUSTOMWPNS)
	{
		return 0;
	}
	return 1;
}

AMX_NATIVE_INFO base_Natives[] = {

	{ "xmod_get_wpnname", get_weapon_name },
	{ "xmod_get_wpnlogname", get_weapon_logname },
	{ "xmod_is_melee_wpn", is_melee },
	{ "xmod_get_maxweapons", get_maxweapons },
	{ "xmod_get_stats_size", get_stats_size },
	{ "xmod_is_custom_wpn", is_custom },
	
	{ "ts_wpnlogtoname", wpnlog_to_name },
	{ "ts_wpnlogtoid", wpnlog_to_id },
	
	{ "ts_getuserwpn", ts_get_user_weapon },
	{ "ts_getuserammo", get_user_ammo },
	{ "ts_setuserammo", set_user_ammo },
	{ "ts_getusercash", get_user_cash },
	{ "ts_setusercash", set_user_cash },
	{ "ts_getuserspace", get_user_space },
	{ "ts_getuserpwup", get_user_pwup },
	{ "ts_getuseritems", get_user_items },
	{ "ts_getkillingstreak", get_killingStreak },
	{ "ts_getuserlastfrag", get_lastFrag },
	{ "ts_getuserkillflags", get_killflags },
	{ "ts_getuserslots", get_user_slots },
	{ "ts_setuserslots", set_user_slots },

	{ "ts_getuserstate", get_user_state },

	{ "ts_giveweapon",give_weapon },
	{ "ts_weaponstate",weapon_state },
	{ "ts_takeweapon",take_weapon },
	{ "ts_putweapon",put_weapon },
	{ "ts_bindweapons",bind_weapons },
	{ "ts_createpwup",create_pwup },
	{ "ts_givepwup",give_pwup },

	{ "ts_has_superjump", has_superjump },
	{ "ts_has_fupowerup", has_fupowerup },

	{ "ts_set_message", set_user_message },
	{ "ts_get_message", get_user_message },

	{ "ts_setpddata",ts_setup },

	{ "register_statsfwd", register_forward },

	{ "ts_set_bullettrail",set_bullettrail },
	{ "ts_set_fakeslowmo",set_fake_slowmo },
	{ "ts_set_fakeslowpause",set_fake_slowpause },
	{ "ts_is_in_slowmo",is_in_slowmo },
	{ "ts_set_speed",set_speed },
	{ "ts_set_physics_speed",set_physics_speed },
	{ "ts_is_running_powerup",is_running_powerup},
	{ "ts_force_run_powerup",force_powerup_run},

	//****************************************
	{ "get_weaponname", get_weapon_name },
	{ "get_user_weapon", get_user_weapon },

	//"*******************"
	{ NULL, NULL } 
};
