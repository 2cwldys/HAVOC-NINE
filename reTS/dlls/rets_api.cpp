/***
*  rets_api.cpp — ReTS_GetInterface, the player-state interface AMX Mod X's TSX module reads
*  (reTSX). NOT in the original: the original's plugins poke member offsets, which reTS cannot
*  match (see rets_api.h). Each entry maps one original field (reference/coverage/offset_map.tsv)
*  to the reTS member or computation that holds it.
***/
#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "ts_gun.h"
#include "ts_weapon_info.h"
#include "ts_weapons.h" // TSKnifeThrower
#include "ts_powerup.h"
#include "ts_worldgun.h" // CTSWorldGun (KnockWeapon)
#include "game.h" // H9_CustomWeaponsOn
#include "rets_api.h"
#include "h9_smartlink.h" // SetSmartLocks

static CBasePlayer *RetsPlayer(edict_t *pEdict)
{
	if (FNullEnt(pEdict))
		return nullptr;

	CBaseEntity *pEntity = CBaseEntity::Instance(pEdict);
	return (pEntity && pEntity->IsPlayer()) ? static_cast<CBasePlayer *>(pEntity) : nullptr;
}

#define RETS_PLAYER_FIELD(name, type, member)                                      \
	static type Get##name(edict_t *pEdict)                                         \
	{                                                                              \
		CBasePlayer *pPlayer = RetsPlayer(pEdict);                                 \
		return pPlayer ? (type)pPlayer->member : 0;                                \
	}                                                                              \
	static void Set##name(edict_t *pEdict, type value)                             \
	{                                                                              \
		CBasePlayer *pPlayer = RetsPlayer(pEdict);                                 \
		if (pPlayer)                                                               \
			pPlayer->member = (decltype(pPlayer->member))value;                    \
	}

RETS_PLAYER_FIELD(Cash, int, m_iCash)                             // orig 0x540
RETS_PLAYER_FIELD(Kevlar, int, m_bHasKevlar)                      // orig 0x718 bit 0x10
RETS_PLAYER_FIELD(SlowMotionGo, float, m_flSlowMotionGo)          // orig 0x168
RETS_PLAYER_FIELD(ClientSlowAmt, float, m_flClientSlowAmt)        // orig 0x16c
RETS_PLAYER_FIELD(SlowMotionTarget, float, m_flSlowMotionTarget)  // orig 0x170
RETS_PLAYER_FIELD(NextSlowFlow, float, m_flNextSlowFlow)          // orig 0x178
RETS_PLAYER_FIELD(SlowMotionScale, float, m_flSlowMotionScale)    // orig 0x17c
RETS_PLAYER_FIELD(SlowMotionRamp, float, m_flSlowMotionRamp)      // orig 0x180
RETS_PLAYER_FIELD(Powerups, int, m_iPowerups)                     // orig 0x724
RETS_PLAYER_FIELD(HeldPowerup, int, m_iHeldPowerup)               // orig 0x728
RETS_PLAYER_FIELD(PowerupExpireTime, float, m_flPowerupExpireTime) // orig 0x72c
RETS_PLAYER_FIELD(PowerupTime, int, m_iPowerupTime)              // orig 0x730, an int
RETS_PLAYER_FIELD(Award, int, m_iAward)                           // orig 0x74c (byte)
RETS_PLAYER_FIELD(MeleeBar, float, m_flMeleeBar)                  // orig 0x774
RETS_PLAYER_FIELD(LungeTime, float, m_flWhiffLungeTime)           // orig 0x79c
RETS_PLAYER_FIELD(LungeForce, float, m_flWhiffLungeForce)         // orig 0x7a0
RETS_PLAYER_FIELD(SlowBullets, int, m_bSlowBullets)               // orig 0x175
RETS_PLAYER_FIELD(KungFu, int, m_iKungFu)                         // orig 0x74e
RETS_PLAYER_FIELD(LowGravity, int, m_bLowGravity)                 // orig 0x74f

// orig 0x548 is a stored counter (TakeArmor adds/subtracts 10); reTS derives it from the arsenal,
// the flag and kevlar
static int GetFreeSlots(edict_t *pEdict)
{
	CBasePlayer *pPlayer = RetsPlayer(pEdict);
	return pPlayer ? TSPlayerFreeSlots(pPlayer) : 0;
}

// The original's ts_setuserslots writes the counter; later pickups and drops move it from there.
// reTS keeps the difference to the derived count, which TSPlayerFreeSlots adds back.
static void SetFreeSlots(edict_t *pEdict, int slots)
{
	CBasePlayer *pPlayer = RetsPlayer(pEdict);
	if (!pPlayer)
		return;
	pPlayer->m_iFreeSlotsAdjust = 0;
	pPlayer->m_iFreeSlotsAdjust = slots - TSPlayerFreeSlots(pPlayer);
}

static float RetsGetSpeedBySlots(edict_t *pEdict)
{
	CBasePlayer *pPlayer = RetsPlayer(pEdict);
	return pPlayer ? GetSpeedBySlots(pPlayer) : 0;
}

static void RetsSetPlayerSpeed(edict_t *pEdict, float speed)
{
	CBasePlayer *pPlayer = RetsPlayer(pEdict);
	if (pPlayer)
		pPlayer->SetPlayerSpeed(speed);
}

static int GetAmmoMaxCarry(int caliber)
{
	if (caliber < 0 || caliber >= TS_NUM_CALIBERS)
		return 0;
	return get_ammo_info(caliber)->iMaxCarry;
}

// orig knife + 0x8c, the thrower's edict (CTSKnife::m_pThrower)
static edict_t *GetKnifeThrower(edict_t *pEdict)
{
	if (FNullEnt(pEdict))
		return nullptr;
	return TSKnifeThrower(CBaseEntity::Instance(pEdict));
}

static void PowerUpTouch(edict_t *pPowerUpEdict, edict_t *pPlayerEdict)
{
	CBasePlayer *pPlayer = RetsPlayer(pPlayerEdict);
	if (!pPlayer || FNullEnt(pPowerUpEdict) || !FClassnameIs(&pPowerUpEdict->v, "ts_powerup"))
		return;
	CTSPowerUp *pPowerUp = static_cast<CTSPowerUp *>(CBaseEntity::Instance(pPowerUpEdict));
	if (pPowerUp)
		pPowerUp->WaitTouch(pPlayer);
}

// orig weapon_tsgun + 0xd4, one int per caliber (TS_NUM_CALIBERS)
static int *AmmoReserve(edict_t *pEdict, int caliber)
{
	CBasePlayer *pPlayer = RetsPlayer(pEdict);
	CTSGun *pGun = pPlayer ? GetPlayerTSGun(pPlayer) : nullptr;
	if (!pGun || caliber < 0 || caliber >= TS_NUM_CALIBERS)
		return nullptr;
	return &pGun->m_ammoReserve[caliber];
}

static int GetAmmoReserve(edict_t *pEdict, int caliber)
{
	int *pReserve = AmmoReserve(pEdict, caliber);
	return pReserve ? *pReserve : 0;
}

static void SetAmmoReserve(edict_t *pEdict, int caliber, int rounds)
{
	int *pReserve = AmmoReserve(pEdict, caliber);
	if (pReserve)
		*pReserve = rounds;
}

// orig weapon_tsgun + 0x114, s_weapon_status[38]: bOwned +0, iClip +4. The wielded weapon's clip
// lives in the gun's m_iClip while it is out (CTSGun::SyncActiveToItem parks it on holster).
static TSItem *WeaponStatus(edict_t *pEdict, int weapon, CTSGun **ppGun)
{
	CBasePlayer *pPlayer = RetsPlayer(pEdict);
	CTSGun *pGun = pPlayer ? GetPlayerTSGun(pPlayer) : nullptr;
	if (!pGun || weapon < 0 || weapon >= TSW_COUNT)
		return nullptr;
	*ppGun = pGun;
	return &pGun->m_items[weapon];
}

static int GetWeaponOwned(edict_t *pEdict, int weapon)
{
	CTSGun *pGun;
	TSItem *pItem = WeaponStatus(pEdict, weapon, &pGun);
	return pItem ? pItem->owned : 0;
}

static void SetWeaponOwned(edict_t *pEdict, int weapon, int owned)
{
	CTSGun *pGun;
	TSItem *pItem = WeaponStatus(pEdict, weapon, &pGun);
	if (pItem)
		pItem->owned = owned != 0;
}

static int GetWeaponClip(edict_t *pEdict, int weapon)
{
	CTSGun *pGun;
	TSItem *pItem = WeaponStatus(pEdict, weapon, &pGun);
	if (!pItem)
		return 0;
	return weapon == pGun->m_weaponType ? pGun->m_iClip : pItem->clip;
}

static void SetWeaponClip(edict_t *pEdict, int weapon, int clip)
{
	CTSGun *pGun;
	TSItem *pItem = WeaponStatus(pEdict, weapon, &pGun);
	if (!pItem)
		return;
	pItem->clip = clip;
	if (weapon == pGun->m_weaponType)
		pGun->m_iClip = clip;
}

static int GetActiveWeapon(edict_t *pEdict)
{
	CBasePlayer *pPlayer = RetsPlayer(pEdict);
	CTSGun *pGun = pPlayer ? GetPlayerTSGun(pPlayer) : nullptr;
	return pGun ? (int)pGun->m_weaponType : -1;
}

static edict_t *KnockWeapon(edict_t *pEdict)
{
	CBasePlayer *pPlayer = RetsPlayer(pEdict);
	if (!pPlayer || !pPlayer->IsAlive() || !pPlayer->DropWeapon(-2, 1000.0f)) // past any weapon's threshold
		return nullptr;

	edict_t *pFound = nullptr;
	float flNewest = 0;
	CBaseEntity *pEnt = nullptr;
	while ((pEnt = UTIL_FindEntityByClassname(pEnt, "WorldGun")) != nullptr)
	{
		CTSWorldGun *pGun = static_cast<CTSWorldGun *>(pEnt);
		if (pGun->m_pDropper == pEdict && pGun->m_flUseCooldown > gpGlobals->time && pGun->m_flUseCooldown >= flNewest)
		{
			flNewest = pGun->m_flUseCooldown;
			pFound = pGun->edict();
		}
	}
	return pFound;
}

// the other weapon of a pair, or 0: of one that has an akimbo the akimbo, of an akimbo made of two singles the single
static int AkimboOf(const s_weapon_info *wi)
{
	return (wi->iAkimboType >= 1 && wi->iAkimboType < TSW_COUNT) ? wi->iAkimboType : 0;
}

static int SingleOf(const s_weapon_info *wi)
{
	return (wi->iFireType == TSFT_AKIMBO && wi->iSingleType >= 1 && wi->iSingleType < TSW_COUNT) ? wi->iSingleType : 0;
}

static int WeaponState(edict_t *pEdict, int weapon, int *state)
{
	CTSGun *pGun;
	TSItem *pItem = WeaponStatus(pEdict, weapon, &pGun);
	if (!pItem || !state || weapon < 1 || !pItem->owned)
		return 0;
	pGun->SyncActiveToItem(); // the clip and the fire mode of the one in hand
	const int caliber = get_weapon_info((tsweapon_t)weapon)->iCaliber;
	state[RETS_WS_CLIP] = pItem->clip;
	state[RETS_WS_LEFT] = pItem->leftClip;
	state[RETS_WS_RIGHT] = pItem->rightClip;
	state[RETS_WS_MODE] = pItem->mode;
	state[RETS_WS_ATTACH] = pItem->attach;
	state[RETS_WS_ACTIVE] = pItem->active;
	state[RETS_WS_BARRELS] = pItem->barrelMask;
	state[RETS_WS_RESERVE] = (caliber > 0 && caliber < TS_NUM_CALIBERS) ? pGun->m_ammoReserve[caliber] : 0;
	return 1;
}

void TSBindWeapons(int player, int owner, unsigned long long weapons); // ts_gun.cpp
bool TSWeaponBound(CBasePlayer *pPlayer, int type);

static void BindWeapons(edict_t *pEdict, unsigned int low, unsigned int high)
{
	if (pEdict)
		TSBindWeapons(ENTINDEX(pEdict), 0, ((unsigned long long)high << 32) | low);
}

static void BindWeaponsFor(edict_t *pEdict, int owner, unsigned int low, unsigned int high)
{
	if (pEdict)
		TSBindWeapons(ENTINDEX(pEdict), owner, ((unsigned long long)high << 32) | low);
}

float g_flTSHitScale[MAX_PLAYERS + 1]; // player.cpp TraceAttack; 0: not set
static void SetHitScale(edict_t *pEdict, float scale)
{
	const int player = pEdict ? ENTINDEX(pEdict) : 0;
	if (player >= 1 && player <= MAX_PLAYERS)
		g_flTSHitScale[player] = scale;
}

static void SetSmartLocks(edict_t *pEdict, int n, edict_t *const *targets, float scale)
{
	H9Smart_SetLocks(pEdict, n, targets, scale);
}

static int Spectate(edict_t *pEdict)
{
	CBasePlayer *pPlayer = RetsPlayer(pEdict);
	if (!pPlayer || pPlayer->pev->iuser1 != 0)
		return 0;
	// H9: a dead player leaves his body as the end of the death camera would (PlayerDeathThink): going to spectate from there skipped it
	if (!pPlayer->IsAlive() && pPlayer->pev->deadflag != DEAD_NO)
	{
		extern CBaseEntity *TSCreateDeadCorpse(CBasePlayer *pPlayer, float lifetime);
		extern float TSCorpseLife();
		TSCreateDeadCorpse(pPlayer, TSCorpseLife());
	}
	pPlayer->TSEnterSpectate(true);
	return 1;
}

static int TakeWeapon(edict_t *pEdict, int weapon, int *state)
{
	CBasePlayer *pPlayer = RetsPlayer(pEdict);
	if (!pPlayer || !pPlayer->IsAlive() || pPlayer->pev->fuser4 != 0.0f || weapon < 1 || weapon >= TSW_COUNT || weapon == TSW_FLAG)
		return 0;
	CTSGun *pGun = GetPlayerTSGun(pPlayer);
	if (!pGun)
		return 0;

	const int akimbo = AkimboOf(get_weapon_info((tsweapon_t)weapon));
	if (akimbo && pGun->m_items[akimbo].owned)
		weapon = akimbo;
	if (TSWeaponBound(pPlayer, weapon) || !WeaponState(pEdict, weapon, state))
		return 0;

	const s_weapon_info *wi = get_weapon_info((tsweapon_t)weapon);
	const int single = SingleOf(wi);
	const bool held = pGun->m_weaponType == weapon || (single && pGun->m_weaponType == single);
	pGun->DropWeapon(weapon, false);
	if (single)
		pGun->DropWeapon(single, false);
	// DropWeapon holsters and no more: the grip (the body's pose) and the view model's parts are still the weapon's. Deploying
	// the bare hands resets both, as choosing them does
	if (held && pGun->m_weaponType == TSW_MELEE)
		pGun->Deploy();

	if (wi->iCaliber > 0 && wi->iCaliber < TS_NUM_CALIBERS)
	{
		for (int i = 1; i < TSW_COUNT; i++)
		{
			if (pGun->m_items[i].owned && get_weapon_info((tsweapon_t)i)->iCaliber == wi->iCaliber)
			{
				state[RETS_WS_RESERVE] = 0;
				break;
			}
		}
		pGun->m_ammoReserve[wi->iCaliber] -= state[RETS_WS_RESERVE];
	}
	pPlayer->SetPlayerSpeed(GetSpeedBySlots(pPlayer));
	return weapon;
}

static int PutWeapon(edict_t *pEdict, int weapon, const int *state, int flags)
{
	CBasePlayer *pPlayer = RetsPlayer(pEdict);
	if (!pPlayer || !state || !pPlayer->IsAlive() || pPlayer->pev->fuser4 != 0.0f || weapon < 1 || weapon >= TSW_COUNT ||
		weapon == TSW_FLAG || TS_IsRocketWeapon(weapon) || (TS_IsCustomWeapon(weapon) && !H9_CustomWeaponsOn()))
		return 0;
	CTSGun *pGun = GetPlayerTSGun(pPlayer);
	const s_weapon_info *wi = get_weapon_info((tsweapon_t)weapon);
	if (!pGun || !wi->pszViewModel)
		return 0;

	const bool asWas = (flags & RETS_PUT_ASWAS) != 0;
	const int akimbo = AkimboOf(wi);
	const int single = SingleOf(wi);
	pGun->SyncActiveToItem();
	if (!asWas && ((akimbo && pGun->m_items[akimbo].owned) || (single && pGun->m_items[single].owned)))
		return 0;

	const int most = 2 * (wi->iStackable ? wi->iPellets : wi->iClip); // the ammo powerup doubles a clip
	const int clip = V_max(wi->iStackable ? 1 : 0, V_min(state[RETS_WS_CLIP], most));
	int fill = weapon;
	TSItem before = pGun->m_items[weapon];
	TSItem beforeOther = pGun->m_items[akimbo ? akimbo : single];

	if (!asWas && pGun->m_items[weapon].owned)
	{
		// the second of two singles: they become the pair, each with its own rounds
		if (!akimbo || !pGun->TakeWeapon((tsweapon_t)weapon, nullptr, state[RETS_WS_ATTACH] & wi->attachSupported))
			return 0;
		fill = akimbo;
		TSItem &pair = pGun->m_items[akimbo];
		pair.rightClip = clip;
		pair.clip = pair.leftClip + pair.rightClip;
	}
	else
	{
		TSItem item = TSItem(); // all of it zero: EHANDLE (hOwner) has no constructor
		item.owned = true;
		item.clip = clip;
		item.leftClip = V_max(0, V_min(state[RETS_WS_LEFT], clip));
		item.rightClip = V_max(0, V_min(state[RETS_WS_RIGHT], clip - item.leftClip));
		item.mode = (state[RETS_WS_MODE] >= 0 && state[RETS_WS_MODE] < 31 && (wi->iFireModes & (1 << state[RETS_WS_MODE]))) ? state[RETS_WS_MODE] : TSDefaultFireMode(wi->iFireModes);
		item.attach = (state[RETS_WS_ATTACH] | wi->attachBuiltin) & wi->attachSupported;
		item.active = state[RETS_WS_ACTIVE] & item.attach;
		item.barrelMask = state[RETS_WS_BARRELS] & 6;
		pGun->m_items[weapon] = item;
		if (single && !asWas)
		{
			item.clip = item.leftClip;
			item.leftClip = item.rightClip = item.barrelMask = 0;
			pGun->m_items[single] = item;
		}
	}

	if (!asWas && TSPlayerFreeSlots(pPlayer) < 0)
	{
		pGun->m_items[weapon] = before;
		if (akimbo || single)
			pGun->m_items[akimbo ? akimbo : single] = beforeOther;
		return 0;
	}

	if (asWas)
	{
		const int cal = wi->iCaliber;
		if (cal > 0 && cal < TS_NUM_CALIBERS) // two weapons of one caliber name the same rounds
			pGun->m_ammoReserve[cal] = V_max(pGun->m_ammoReserve[cal], V_min(state[RETS_WS_RESERVE], get_ammo_info(cal)->iMaxCarry));
	}
	else
	{
		pGun->AddAmmo(wi->iCaliber, state[RETS_WS_RESERVE]);
		EMIT_SOUND_DYN(ENT(pPlayer->pev), CHAN_ITEM, "items/gunpickup2.wav", VOL_NORM, 0.8f, 0, PITCH_NORM);
	}
	pPlayer->SetPlayerSpeed(GetSpeedBySlots(pPlayer));
	if (fill == pGun->m_weaponType)
		pGun->LoadActiveFromItem();
	else if (flags & RETS_PUT_HOLD)
		pGun->SelectWeapon(fill);
	return 1;
}

static rets_interface_t BuildInterface(int version)
{
	rets_interface_t i = {};
	i.version = version;
	i.GetCash = GetCash;
	i.SetCash = SetCash;
	i.GetFreeSlots = GetFreeSlots;
	i.SetFreeSlots = SetFreeSlots;
	i.GetKevlar = GetKevlar;
	i.SetKevlar = SetKevlar;
	i.GetSlowMotionGo = GetSlowMotionGo;
	i.SetSlowMotionGo = SetSlowMotionGo;
	i.GetClientSlowAmt = GetClientSlowAmt;
	i.SetClientSlowAmt = SetClientSlowAmt;
	i.GetSlowMotionTarget = GetSlowMotionTarget;
	i.SetSlowMotionTarget = SetSlowMotionTarget;
	i.GetNextSlowFlow = GetNextSlowFlow;
	i.SetNextSlowFlow = SetNextSlowFlow;
	i.GetSlowMotionScale = GetSlowMotionScale;
	i.SetSlowMotionScale = SetSlowMotionScale;
	i.GetSlowMotionRamp = GetSlowMotionRamp;
	i.SetSlowMotionRamp = SetSlowMotionRamp;
	i.GetPowerups = GetPowerups;
	i.SetPowerups = SetPowerups;
	i.GetHeldPowerup = GetHeldPowerup;
	i.SetHeldPowerup = SetHeldPowerup;
	i.GetPowerupExpireTime = GetPowerupExpireTime;
	i.SetPowerupExpireTime = SetPowerupExpireTime;
	i.GetPowerupTime = GetPowerupTime;
	i.SetPowerupTime = SetPowerupTime;
	i.GetAward = GetAward;
	i.SetAward = SetAward;
	i.GetMeleeBar = GetMeleeBar;
	i.SetMeleeBar = SetMeleeBar;
	i.GetLungeTime = GetLungeTime;
	i.SetLungeTime = SetLungeTime;
	i.GetLungeForce = GetLungeForce;
	i.SetLungeForce = SetLungeForce;
	i.GetAmmoReserve = GetAmmoReserve;
	i.SetAmmoReserve = SetAmmoReserve;
	i.GetWeaponOwned = GetWeaponOwned;
	i.SetWeaponOwned = SetWeaponOwned;
	i.GetWeaponClip = GetWeaponClip;
	i.SetWeaponClip = SetWeaponClip;
	i.GetSlowBullets = GetSlowBullets;
	i.SetSlowBullets = SetSlowBullets;
	i.GetKungFu = GetKungFu;
	i.SetKungFu = SetKungFu;
	i.GetLowGravity = GetLowGravity;
	i.SetLowGravity = SetLowGravity;
	i.GetSpeedBySlots = RetsGetSpeedBySlots;
	i.SetPlayerSpeed = RetsSetPlayerSpeed;
	i.GetAmmoMaxCarry = GetAmmoMaxCarry;
	i.GetKnifeThrower = GetKnifeThrower;
	i.PowerUpTouch = PowerUpTouch;
	i.GetActiveWeapon = GetActiveWeapon;
	i.KnockWeapon = KnockWeapon;
	i.WeaponState = WeaponState;
	i.TakeWeapon = TakeWeapon;
	i.PutWeapon = PutWeapon;
	i.BindWeapons = BindWeapons;
	i.Spectate = Spectate;
	i.SetHitScale = SetHitScale;
	i.BindWeaponsFor = BindWeaponsFor;
	i.SetSmartLocks = SetSmartLocks;
	return i;
}

static const rets_interface_t g_RetsInterface = BuildInterface(RETS_INTERFACE_VERSION);

// Interface 5 is a strict PREFIX of 6: 6 appended PowerUpTouch and moved nothing. The shipped
// reTSX module (tsx_amxx.dll, built 2026-10-20) still asks for 5, so serve it the same table
// with the version field it expects; it never reads the appended slot. Without this, every
// ReTS_GetInterface native silently returns null against a source-built mp.dll.
static const rets_interface_t g_RetsInterfaceV5 = BuildInterface(5);

// 6 is a strict prefix of 7, which appended GetActiveWeapon: for an H9 TSX module built before it
static const rets_interface_t g_RetsInterfaceV6 = BuildInterface(6);

// 7 is a strict prefix of 8, which appended KnockWeapon
static const rets_interface_t g_RetsInterfaceV7 = BuildInterface(7);

// 8 is a strict prefix of 9, which appended the weapon states
static const rets_interface_t g_RetsInterfaceV8 = BuildInterface(8);

// 9 is a strict prefix of 10, which appended BindWeapons, Spectate and SetHitScale
static const rets_interface_t g_RetsInterfaceV9 = BuildInterface(9);

// 10 is a strict prefix of 11, which appended BindWeaponsFor (msscript asks for 10)
static const rets_interface_t g_RetsInterfaceV10 = BuildInterface(10);

// 11 is a strict prefix of 12, which appended SetSmartLocks (TSX built before it asks for 11)
static const rets_interface_t g_RetsInterfaceV11 = BuildInterface(11);

extern "C" DLLEXPORT const rets_interface_t *ReTS_GetInterface(int version)
{
	if (version == RETS_INTERFACE_VERSION)
		return &g_RetsInterface;
	if (version == 11)
		return &g_RetsInterfaceV11;
	if (version == 10)
		return &g_RetsInterfaceV10;
	if (version == 9)
		return &g_RetsInterfaceV9;
	if (version == 8)
		return &g_RetsInterfaceV8;
	if (version == 7)
		return &g_RetsInterfaceV7;
	if (version == 6)
		return &g_RetsInterfaceV6;
	if (version == 5)
		return &g_RetsInterfaceV5;
	return nullptr;
}
