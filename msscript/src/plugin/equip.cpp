// msscript: using what a character carries, on an adventure map (the inventory window's "use"). TS has no Classic
// items, so each is used as TS can show it:
//  - a weapon is equipped into its slot (inventory.h MSSLOT_*: primary for sidearms and primaries, special for specials
//    and energy weapons, heavy, melee), one weapon a slot, and every equipped weapon is held as a TS weapon at once: the
//    player switches between them with TS's own weapon menu and keys. Melee items are held as TS's blades: the katana
//    for swords, axes, blunt arms, pole arms and any other melee weapon, the seal knife for small arms; martial arts is
//    the fists. A weapon is given as TS's own ground weapon gives one (a ts_groundweapon the player uses:
//    CTSGroundWeapon::GetWeapon, which no weaponrestriction refuses), and taken back as the weapon bar's right click
//    drops one (drop_<id>). The skill a blow teaches and the damage it does are the item's (MSEquip_HitSkill,
//    MSEquip_HitDamage), the item being the one whose TS weapon is in hand (its view model);
//  - a gun (an item script naming TS_WEAPON, ours: scripts/items/gun_*) is held as that TS gun. A primary-slot gun
//    never runs dry (TS's reserve is kept full); any other is fed from the ammo item it names (GUN_AMMO): its clip is
//    loaded from the ammo carried, its reserve always shows what is carried (a reload's rounds leave the inventory),
//    and putting it away gives the clip's rounds back. TS keeps one reserve a caliber, so two equipped guns of one
//    caliber must be fed alike;
//  - armour is worn: a monster's blow loses the armour's protection (MSEquip_Protection);
//  - a drink is drunk: health now (mana is not in TS yet).
// On an adventure map players start with their fists (weaponrestriction 1: TS buys nothing for them) and what a
// player drops or a dead player scatters (TS's WorldGun) does not stay on the ground: the equipped weapons come back
// by themselves with the next life, and nobody else picks them up.
// The four slots are the truth on adv_ maps (not on Apollo RP's maps, where its own plugin hands out weapons):
//  - TS's carry weight (81 free slots, each gun costing its slotCost: reTS PickUpWeapon refuses a gun that does not
//    fit, ts_player.cpp) would refuse a third or fourth gun; the free slots are kept at 81 (KeepRoom), so every
//    equipped gun fits and the move speed is the class's alone (classplay.cpp: GetSpeedBySlots is 330 at 81);
//  - TS's own drop (the weapon bar's right click, drop_<id>, and the drop key) is refused for an equipped weapon
//    (MSEquip_Command): it came straight back from MSEquip_Think, the two fighting. Only the inventory takes one away;
//  - at a new life the missing guns are given together, the primary last, so the one in hand is the primary.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "Stats/statdefs.h"
#include "../character/inventory.h"
#include "../character/rolls.h"
#include "../character/classes.h" // the class kits (MSEquip_GiveKit, MSEquip_FillKit)
#include "../character/shield.h"  // the armour's regen stat as the shield's recovery
#include "rets_api.h"
#include "in_buttons.h"
#include "itemmodels.h" // our own models for the club, short sword and knife
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>
#include "eventlog.h" // MSEventLog_Notice: the player's lines in the event log
#include "hitmath.h" // the skill's part of a hit, and critical hits
#include "selftest.h" // msscript_crit test

CBaseEntity *MSHost_Entity(int idx);
const rets_interface_t *MSPlugin_ReTS();
extern gamedll_funcs_t *gpGamedllFuncs;
float MSClassFx_DamageDealt(CBasePlayer *pPlayer, int bitsDamageType);
float MSHost_TypedDamage(CBasePlayer *pBy, CMSMonster *pMonster, float flDamage, int bitsDamageType, const char *pszType); // tsgame.cpp

#define TSW_KUNGFU 0
#define TSW_FLAG 29 // TS's briefcase, an objective's: never taken
#define TSW_KATANA 34
#define TSW_SEALKNIFE 35
#define TSW_MECHROCKET 41 // HAVOC 9's Mech rocket launcher: its rocket's blast is a TraceAttack of DMG_BLAST by its owner
#define TSW_COUNT 42 // TS 3.0's 0..37, 38 unused, HAVOC 9's PPSh-41 39, laser rifle 40, Mech rocket 41

// Each TS weapon's caliber, the reserve it draws from (reTS's ts_weapon_info.cpp kCaliber, and H9's 39..41); 0: none
static const int s_Caliber[TSW_COUNT] = {
	/* 0*/ 0, 1, 1, 1, 3, 4, 1, 1, 1, 2,
	/*10*/ 2, 3, 5, 6, 7, 4, 1, 12, 8, 7,
	/*20*/ 3, 2, 9, 2, 0, 0, 3, 4, 10, 0,
	/*30*/ 7, 11, 4, 3, 0, 0, 13, 12, 0, 14,
	/*40*/ 15, 8};

// Each TS weapon's view model (reTS's ts_weapon_info.cpp), the name after models/: what tells which one is in hand
static const char *s_ViewModel[TSW_COUNT] = {
	"v_melee", "v_glock18", "v_beretta", "v_uzi", "v_m3", "v_m4", "v_mp5sd", "v_mp5k", "v_berettas", "v_mk23",
	"v_mk23_akimbo", "v_usas", "v_desert", "v_ak47", "v_fnh", "v_aug", "v_uzi_akimbo", "v_skorpion", "v_m82", "v_pdw",
	"v_spas12", "v_gold", "v_glock22", "v_ump", "v_m61", "v_knife", "v_mossberg", "v_m16", "v_ruger", "v_knife",
	"v_fnh_akimbo", "v_bull", "v_m60", "v_sawedoff", "v_katana", "v_sealknife", "v_contender", "v_skorpion_ak", "",
	"h9/v_ppsh41", "h9/v_laserrifle", "h9/v_mechrocket"};

struct equipstate_t
{
	bool WasAlive;
	bool Given[MSSLOTS]; // this life's weapon in the slot, when the game cannot say (no reTS)
	float NextGive;
	float NextTake;
	int Caliber[MSSLOTS], Reserve[MSSLOTS]; // a fed gun's reserve as last set from the ammo carried (0: not set yet)
	int ClipSize[MSSLOTS];					// the clip TS gave the gun when it was given: what Rolling Reload fills it to
	// Rolled gear (rolls.h): what the perks remember
	float LastHit;	   // the last hit on a monster, and with which slot, for how much
	int LastSlot;
	float LastDamage;
	float LastFactor;  // the perks' part of that hit: a shotgun's pellets (hits in the same moment) all get it
	int Streak;		   // Rhythm's quick hits
	float RushUntil;   // Bloodrush
	float LastHurt;	   // a monster's last blow: regen waits after it
	float StandUntil, StandNext; // Last Stand: on until, and ready again at
	mscrit_t Crit;				 // critical hits: the roll in force and the build-up (hitmath.h)
	float DropOk[TSW_COUNT];	 // our own drop_<id> of that weapon, sent through the client, is let through until then
	int Refused[MSSLOTS];		 // gives the game refused in a row (logged once, then tried less often)
	int SlotsSig;				 // MSSlots: what was last sent (0: nothing yet), and when
	float SlotsAt;
};
static equipstate_t s_State[33];
static float s_NextThink;
static bool s_KeepRoom = true; // msscript_equip room 0 turns KeepRoom off, to see TS's weight limit at work (a test)

#define TS_ROOM 81 // TS's free slots with nothing carried (reTS ts_gun.cpp TSPlayerFreeSlots)

// An adv_ map (or survival), where the four slots rule the TS weapons. Not Apollo RP's maps: its plugin gives weapons
static bool SlotsRule()
{
	return MSHost_Mode() == MSMODE_ADVENTURE || MSHost_Mode() == MSMODE_SURVIVAL;
}

// TS's free slots back at 81, so the next gun fits whatever is carried (TS's TSInit sets them back at each spawn)
static void KeepRoom(CBasePlayer *pPlayer)
{
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	if (!s_KeepRoom || !SlotsRule() || !pReTS || !pReTS->GetFreeSlots || !pReTS->SetFreeSlots)
		return;
	if (pReTS->GetFreeSlots(pPlayer->edict()) != TS_ROOM)
		pReTS->SetFreeSlots(pPlayer->edict(), TS_ROOM);
}

static CBasePlayer *EquipPlayer(int idx)
{
	if (idx < 1 || idx > gpGlobals->maxClients || idx > 32)
		return NULL;
	CBaseEntity *pEnt = MSHost_Entity(idx);
	return (pEnt && pEnt->IsPlayer()) ? (CBasePlayer *)pEnt : NULL;
}

static equipstate_t *State(CBasePlayer *pPlayer)
{
	int idx = pPlayer->entindex();
	return idx >= 1 && idx <= 32 ? &s_State[idx] : NULL;
}

static const msitemkind_t *CellKind(CBasePlayer *pPlayer, int Cell)
{
	if (Cell < 0 || Cell >= pPlayer->m_Inventory.size() || pPlayer->m_Inventory[Cell].Count < 1)
		return NULL;
	return MSItem_Kind(pPlayer->m_Inventory[Cell].Kind);
}

static const msitemkind_t *SlotKind(CBasePlayer *pPlayer, int Slot)
{
	return Slot >= 0 && Slot < MSSLOTS ? CellKind(pPlayer, pPlayer->m_SlotCell[Slot]) : NULL;
}
// A slot's roll (rolls.h), 0: plain or nothing
static unsigned SlotRoll(CBasePlayer *pPlayer, int Slot)
{
	return Slot >= 0 && Slot < MSSLOTS ? MSInv_Roll(pPlayer, pPlayer->m_SlotCell[Slot]) : 0;
}
// A cell's item as named to the player: "Fine AK47"
static msstring CellName(CBasePlayer *pPlayer, int Cell)
{
	return MSRoll_Name(CellKind(pPlayer, Cell), MSInv_Roll(pPlayer, Cell));
}
// An armour's protection, 0 to 0.9: the script's, by the roll's rating and protection stat
static float ArmourProtection(const msitemkind_t *pKind, unsigned Roll)
{
	if (!pKind || pKind->Type != MSITEM_ARMOR)
		return 0;
	float p = pKind->Protection / 100.0f * MSRoll_Scale(pKind, Roll) * (1 + MSRoll_Stat(pKind, Roll, MSRSTAT_PROTECTION));
	return max(0.0f, min(p, 0.9f));
}

// The TS weapon a Classic weapon is held as: its id, TSW_KUNGFU for the fists, -1 when TS has nothing like it
static int StandIn(const msitemkind_t *pKind)
{
	if (!pKind || pKind->Type != MSITEM_WEAPON)
		return -1;
	if (pKind->TSWeapon > 0)
		return pKind->TSWeapon < TSW_COUNT ? pKind->TSWeapon : -1;
	msitemkind_t *k = const_cast<msitemkind_t *>(pKind);
	if (k->Skill == "smallarms")
		return TSW_SEALKNIFE;
	if (k->Skill == "martialarts")
		return TSW_KUNGFU;
	if (k->Skill == "archery" || k->Skill == "spellcasting" || k->Skill == "parry")
		return -1; // Classic's bows and spells: nothing in TS shoots arrows or casts
	return TSW_KATANA; // swords, axes, blunt arms, pole arms, and any other melee weapon (it trains Other Melee)
}

// The text of a const msstring (its c_str is not const)
static const char *Str(const msstring &s)
{
	return const_cast<msstring &>(s).c_str();
}

static int CaliberOf(int Weapon)
{
	return Weapon > 0 && Weapon < TSW_COUNT ? s_Caliber[Weapon] : 0;
}

// A gun fed from carried ammo; a primary-slot gun, or one naming no ammo, never runs dry
static bool Fed(const msitemkind_t *pKind)
{
	return pKind && pKind->TSWeapon > 0 && pKind->Ammo.len() && MSItem_Slot(pKind) != MSSLOT_PRIMARY;
}

static const char *SlotName(int Slot)
{
	static const char *Names[MSSLOTS] = {"primary", "special", "heavy", "melee"};
	return Slot >= 0 && Slot < MSSLOTS ? Names[Slot] : "no";
}

// Rounds of an ammo item taken out of the inventory, from the last cells first: how many there were to take
static int TakeAmmo(CBasePlayer *pPlayer, const msstring &Ammo, int Count, const char *pszWhy)
{
	const msitemkind_t *pAmmo = Ammo.len() ? MSItem_Kind(Str(Ammo)) : NULL;
	int Taken = 0;
	for (int i = pPlayer->m_Inventory.size() - 1; i >= 0 && Taken < Count && pAmmo; i--)
	{
		if (pPlayer->m_Inventory[i].Count < 1 || MSItem_Kind(pPlayer->m_Inventory[i].Kind) != pAmmo)
			continue;
		int n = min(Count - Taken, pPlayer->m_Inventory[i].Count);
		MSInv_TakeCell(pPlayer, i, n);
		Taken += n;
	}
	if (Taken > 0) // each round that leaves, in the console: what a fight costs
		ALERT(at_console, "msscript: %s -%d %s (%s), %d left\n", STRING(pPlayer->pev->netname), Taken, Str(Ammo), pszWhy, MSInv_Count(pPlayer, Str(Ammo)));
	return Taken;
}

static bool Alive(CBasePlayer *pPlayer)
{
	entvars_t *pev = pPlayer->pev;
	return pev->deadflag == DEAD_NO && pev->health > 0 && !pev->iuser1 && !(pev->effects & EF_NODRAW);
}

static bool Owns(CBasePlayer *pPlayer, int Weapon, int Slot)
{
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	if (pReTS && pReTS->GetWeaponOwned)
		return pReTS->GetWeaponOwned(pPlayer->edict(), Weapon) != 0;
	equipstate_t *St = State(pPlayer);
	return St && Slot >= 0 && Slot < MSSLOTS && St->Given[Slot];
}

static void KeyValue(edict_t *pEdict, const char *pszKey, const char *pszValue)
{
	KeyValueData kvd;
	kvd.szClassName = (char *)STRING(pEdict->v.classname);
	kvd.szKeyName = (char *)pszKey;
	kvd.szValue = (char *)pszValue;
	kvd.fHandled = FALSE;
	gpGamedllFuncs->dllapi_table->pfnKeyValue(pEdict, &kvd);
}

// A TS weapon into the player's hands: a ground weapon where the player stands, used by the player, then gone
static bool GiveTSWeapon(CBasePlayer *pPlayer, int Weapon, int Slot)
{
	edict_t *pGround = CREATE_NAMED_ENTITY(ALLOC_STRING("ts_groundweapon"));
	if (FNullEnt(pGround) || !pGround->pvPrivateData)
		return false;
	KeyValue(pGround, "tsweaponid", UTIL_VarArgs("%d", Weapon));
	KeyValue(pGround, "wduration", "0");
	KeyValue(pGround, "wextraclip", "0");
	pGround->v.spawnflags = 0; // no silencer, laser, light or scope
	pGround->v.origin = pPlayer->pev->origin;
	KeepRoom(pPlayer); // TS's weight limit would refuse it otherwise
	gpGamedllFuncs->dllapi_table->pfnSpawn(pGround);
	gpGamedllFuncs->dllapi_table->pfnUse(pGround, pPlayer->edict());
	REMOVE_ENTITY(pGround);
	if (equipstate_t *St = State(pPlayer))
	{
		St->NextGive = gpGlobals->time + 0.3f;
		if (Slot >= 0 && Slot < MSSLOTS)
			St->Given[Slot] = true, St->Caliber[Slot] = 0;
	}
	return true;
}

// A fed gun just given is loaded from the ammo carried, not with TS's free clip: a clip's worth, or what there is.
// Without reTS's interface the game's own clip stays
static void LoadGun(CBasePlayer *pPlayer, int Weapon, const msitemkind_t *pKind)
{
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	if (!pReTS || !pReTS->GetWeaponClip || !pReTS->SetWeaponClip || !Fed(pKind) || CaliberOf(Weapon) <= 0)
		return;
	int Full = pReTS->GetWeaponClip(pPlayer->edict(), Weapon);
	pReTS->SetWeaponClip(pPlayer->edict(), Weapon, TakeAmmo(pPlayer, pKind->Ammo, max(Full, 0), "loaded"));
	if (pReTS->SetAmmoReserve)
		pReTS->SetAmmoReserve(pPlayer->edict(), CaliberOf(Weapon), 0); // MSEquip_Think sets it from the ammo carried
}

// The gun's reserve: a fed gun's is the ammo carried (what TS took from it since it was last set, a reload into the
// clip, leaves the inventory; then it is set again to what is carried, up to what the caliber holds); any other gun's is
// kept full
static void FeedGun(CBasePlayer *pPlayer, int Slot, int Weapon, const msitemkind_t *pKind)
{
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	equipstate_t *St = State(pPlayer);
	int Caliber = CaliberOf(Weapon);
	if (!pReTS || !pReTS->GetAmmoReserve || !pReTS->SetAmmoReserve || Caliber <= 0 || !pKind || !St || Slot < 0 || Slot >= MSSLOTS)
		return;
	int Now = pReTS->GetAmmoReserve(pPlayer->edict(), Caliber);
	int Cap = pReTS->GetAmmoMaxCarry ? pReTS->GetAmmoMaxCarry(Caliber) : 0;
	if (!Fed(pKind))
	{
		if (Cap > 0 && Now < Cap)
			pReTS->SetAmmoReserve(pPlayer->edict(), Caliber, Cap);
		return;
	}
	if (St->Caliber[Slot] == Caliber && Now < St->Reserve[Slot])
		TakeAmmo(pPlayer, pKind->Ammo, St->Reserve[Slot] - Now, "reloaded");
	int Carried = MSInv_Count(pPlayer, Str(pKind->Ammo));
	int Want = Cap > 0 ? min(Carried, Cap) : Carried;
	if (Now != Want)
		pReTS->SetAmmoReserve(pPlayer->edict(), Caliber, Want);
	St->Caliber[Slot] = Caliber, St->Reserve[Slot] = Want;
}

// One gun for another that TS holds as the same weapon: a fed clip's rounds back to the old gun's ammo, and as many
// from the new gun's
static void SwapClip(CBasePlayer *pPlayer, int Slot, int Weapon, const msitemkind_t *pOld, const msitemkind_t *pNew)
{
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	equipstate_t *St = State(pPlayer);
	if (!pReTS || !pReTS->GetWeaponClip || !pReTS->SetWeaponClip || !St)
		return;
	FeedGun(pPlayer, Slot, Weapon, pOld);
	int Clip = max(pReTS->GetWeaponClip(pPlayer->edict(), Weapon), 0);
	if (Fed(pOld) && Clip > 0)
		MSInv_Give(pPlayer, Str(pOld->Ammo), Clip);
	if (Fed(pNew))
		pReTS->SetWeaponClip(pPlayer->edict(), Weapon, TakeAmmo(pPlayer, pNew->Ammo, Clip, "loaded"));
	St->Caliber[Slot] = 0;
}

static void GiveWeapon(CBasePlayer *pPlayer, int Slot, int Weapon, const msitemkind_t *pKind)
{
	if (!GiveTSWeapon(pPlayer, Weapon, Slot))
		return;
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	equipstate_t *St = State(pPlayer);
	if (St && Slot >= 0 && Slot < MSSLOTS && pReTS && pReTS->GetWeaponClip && CaliberOf(Weapon) > 0)
		St->ClipSize[Slot] = max(0, pReTS->GetWeaponClip(pPlayer->edict(), Weapon)); // TS's full clip, before it is fed
	LoadGun(pPlayer, Weapon, pKind);
}

// A TS weapon out of the player's hands: the client's drop_<id> (TS's weapon bar right click), which TS answers by
// throwing it as a WorldGun; MSEquip_Think takes that off the ground. A fed gun of the character's (pKind) first gives
// the rounds in its clip back to the ammo carried; the reserve is emptied either way
static void TakeTSWeapon(CBasePlayer *pPlayer, int Weapon, int Slot = -1, const msitemkind_t *pKind = NULL)
{
	if (Weapon <= TSW_KUNGFU || (pPlayer->pev->flags & FL_FAKECLIENT))
		return;
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	equipstate_t *St = State(pPlayer);
	int Caliber = CaliberOf(Weapon);
	if (pReTS && Caliber > 0 && pReTS->GetWeaponOwned && pReTS->GetWeaponOwned(pPlayer->edict(), Weapon))
	{
		if (Fed(pKind))
		{
			FeedGun(pPlayer, Slot, Weapon, pKind); // a reload since the last look
			int Clip = pReTS->GetWeaponClip ? pReTS->GetWeaponClip(pPlayer->edict(), Weapon) : 0;
			if (Clip > 0)
				MSInv_Give(pPlayer, Str(pKind->Ammo), Clip);
		}
		if (pReTS->SetWeaponClip)
			pReTS->SetWeaponClip(pPlayer->edict(), Weapon, 0);
		if (pReTS->SetAmmoReserve)
			pReTS->SetAmmoReserve(pPlayer->edict(), Caliber, 0);
	}
	if (St && Weapon < TSW_COUNT)
		St->DropOk[Weapon] = gpGlobals->time + 3.0f; // MSEquip_Command lets this one through
	CLIENT_COMMAND(pPlayer->edict(), UTIL_VarArgs("drop_%d\n", Weapon));
	if (St)
	{
		St->NextTake = gpGlobals->time + 2.0f;
		if (Slot >= 0 && Slot < MSSLOTS)
			St->Given[Slot] = false, St->Caliber[Slot] = 0;
	}
}

// The slot whose TS weapon is in hand, by the view model TS gave the player (-1: the fists, or none known). A high
// zoom hides the view model: a bullet then is the first equipped gun's
static int ActiveSlot(CBasePlayer *pPlayer, int bitsDamageType = 0)
{
	const char *pszView = STRING(pPlayer->pev->viewmodel);
	if (pszView && !strnicmp(pszView, "models/", 7))
	{
		// itemmodels.cpp: an item's own view model names the item in hand
		if (const char *pszItem = MSItemModels_ItemOfView(pszView))
			for (int s = 0; s < MSSLOTS; s++)
				if (const msitemkind_t *pKind = SlotKind(pPlayer, s))
					if (!stricmp(Str(pKind->Script), pszItem))
						return s;
		// By the file's own name: H9's custom hands (ts_matchmode's h9_customhands) send a copy of TS's view model
		// under models/matchmode/<set>/, with the same file name
		const char *pszFile = strrchr(pszView, '/') + 1;
		for (int s = 0; s < MSSLOTS; s++)
		{
			int w = StandIn(SlotKind(pPlayer, s));
			if (w <= TSW_KUNGFU || !s_ViewModel[w][0])
				continue;
			const char *pszName = strrchr(s_ViewModel[w], '/');
			pszName = pszName ? pszName + 1 : s_ViewModel[w];
			if (!strnicmp(pszFile, pszName, strlen(pszName)) && !stricmp(pszFile + strlen(pszName), ".mdl"))
				return s;
		}
	}
	if (bitsDamageType & DMG_BULLET)
		for (int s = 0; s < MSSLOTS; s++)
			if (StandIn(SlotKind(pPlayer, s)) > TSW_KUNGFU && CaliberOf(StandIn(SlotKind(pPlayer, s))) > 0)
				return s;
	return -1;
}

// Two equipped guns of one caliber share TS's one reserve: they must be fed alike. The other gun's name, or NULL
static const char *CaliberClash(CBasePlayer *pPlayer, int Slot, const msitemkind_t *pKind)
{
	int Caliber = CaliberOf(StandIn(pKind));
	for (int s = 0; Caliber > 0 && s < MSSLOTS; s++)
	{
		const msitemkind_t *pOther = SlotKind(pPlayer, s);
		if (s == Slot || !pOther || CaliberOf(StandIn(pOther)) != Caliber)
			continue;
		if (Fed(pOther) != Fed(pKind) || (Fed(pKind) && const_cast<msitemkind_t *>(pOther)->Ammo != Str(pKind->Ammo)))
			return Str(pOther->Name);
	}
	return NULL;
}

// "use" on a cell: a weapon is equipped into its slot or taken out of it, armour worn or taken off, a drink drunk.
// What it did, or why not, goes to the window's status row
bool MSEquip_Use(CBasePlayer *pPlayer, int Cell, msstring &Said)
{
	const msitemkind_t *pKind = CellKind(pPlayer, Cell);
	if (!pKind)
	{
		Said = "There is nothing there.";
		return false;
	}
	msitemkind_t *k = const_cast<msitemkind_t *>(pKind);
	switch (pKind->Type)
	{
	case MSITEM_WEAPON:
	{
		int Slot = MSItem_Slot(pKind), Next = StandIn(pKind);
		if (Slot < 0 || Next < 0)
		{
			Said = msstring("The ") + k->Name + " cannot be used here.";
			return false;
		}
		const msitemkind_t *pOld = SlotKind(pPlayer, Slot);
		int Now = StandIn(pOld);
		if (pPlayer->m_SlotCell[Slot] == Cell)
		{
			pPlayer->m_SlotCell[Slot] = -1;
			TakeTSWeapon(pPlayer, Now, Slot, pOld);
			Said = msstring("You put away the ") + CellName(pPlayer, Cell) + ".";
			return true;
		}
		if (const char *pszClash = CaliberClash(pPlayer, Slot, pKind))
		{
			Said = msstring("The ") + k->Name + " fires the same rounds as the " + pszClash + ". Put the " + pszClash + " away first.";
			return false;
		}
		int OldCell = pPlayer->m_SlotCell[Slot];
		msstring OldName = pOld ? CellName(pPlayer, OldCell) : msstring("");
		bool Refused = false;
		if (Now != Next)
		{
			TakeTSWeapon(pPlayer, Now, Slot, pOld);
			pPlayer->m_SlotCell[Slot] = Cell;
			if (Next > TSW_KUNGFU && Alive(pPlayer))
			{
				GiveWeapon(pPlayer, Slot, Next, pKind);
				Refused = MSPlugin_ReTS() && !Owns(pPlayer, Next, Slot);
			}
		}
		else if (pOld != pKind && CaliberOf(Next) > 0)
			SwapClip(pPlayer, Slot, Next, pOld, pKind); // another gun TS shows as the same one: kept in hand
		pPlayer->m_SlotCell[Slot] = Cell;
		Said = msstring("You equip the ") + CellName(pPlayer, Cell) + " in your " + SlotName(Slot) + " slot.";
		if (pOld && OldCell != Cell)
			Said += msstring(" It replaces the ") + OldName + ".";
		if (Refused)
			Said += " The game would not put it in your hands yet. It comes with your next life.";
		if (Next == TSW_KATANA && k->Skill != "swordsmanship" && !MSItemModels_World(Str(pKind->Script)))
			Said += " TS shows it as the katana."; // TS has no club or axe: a blunt or axe blow is the item's all the same
		else if (Next == TSW_SEALKNIFE && k->Name != "Seal Knife" && !MSItemModels_World(Str(pKind->Script)))
			Said += " TS shows it as the seal knife.";
		if (Fed(pKind))
			Said += UTIL_VarArgs(" You carry %d rounds for it.", MSInv_Count(pPlayer, Str(pKind->Ammo)));
		return true;
	}
	case MSITEM_ARMOR:
		if (pPlayer->m_WornCell == Cell)
		{
			pPlayer->m_WornCell = -1;
			Said = msstring("You take off the ") + CellName(pPlayer, Cell) + ".";
		}
		else
		{
			pPlayer->m_WornCell = Cell;
			Said = msstring("You put on the ") + CellName(pPlayer, Cell) + UTIL_VarArgs(" (%.0f%% protection).", ArmourProtection(pKind, MSInv_Roll(pPlayer, Cell)) * 100);
		}
		return true;
	case MSITEM_DRINK:
		if (k->DrinkType == "givehealth")
		{
			if (!Alive(pPlayer))
			{
				Said = "Not while dead.";
				return false;
			}
			float Max = pPlayer->pev->max_health > 0 ? pPlayer->pev->max_health : 100;
			if (pPlayer->pev->health >= Max)
			{
				Said = "You are not hurt.";
				return false;
			}
			float Was = pPlayer->pev->health;
			pPlayer->pev->health = min(Max, Was + max(1.0f, pKind->DrinkAmount));
			MSInv_TakeCell(pPlayer, Cell, 1);
			Said = msstring("The ") + k->Name + UTIL_VarArgs(" heals you: %.0f health.", pPlayer->pev->health - Was);
			return true;
		}
		Said = msstring("The ") + k->Name + " does nothing here yet.";
		return false;
	default:
		Said = msstring("The ") + k->Name + " cannot be used.";
		return false;
	}
}

// Before a cell's items leave (dropped): an equipped weapon's TS weapon goes too
void MSEquip_Leaving(CBasePlayer *pPlayer, int Cell, int Count)
{
	int Slot = MSInv_SlotOf(pPlayer, Cell);
	if (Slot < 0 || Cell >= pPlayer->m_Inventory.size() || Count < pPlayer->m_Inventory[Cell].Count)
		return;
	const msitemkind_t *pKind = CellKind(pPlayer, Cell);
	TakeTSWeapon(pPlayer, StandIn(pKind), Slot, pKind);
}

// The armour's protection, 0 to 0.9, against a monster's blow: the script's, by its roll (rolls.h: the rating and the
// protection stat), then its perks (Bulwark always, Last Stand under a quarter of the health). Asked once a blow: the
// blow's time is kept, for regen
float MSEquip_Protection(CBasePlayer *pPlayer)
{
	const msitemkind_t *pKind = pPlayer ? CellKind(pPlayer, pPlayer->m_WornCell) : NULL;
	equipstate_t *St = pPlayer ? State(pPlayer) : NULL;
	if (St)
		St->LastHurt = gpGlobals->time;
	if (!pKind || pKind->Type != MSITEM_ARMOR)
		return 0;
	unsigned Roll = MSInv_Roll(pPlayer, pPlayer->m_WornCell);
	float Through = 1 - ArmourProtection(pKind, Roll); // what gets through
	if (MSRoll_HasPerk(pKind, Roll, MSPERK_BULWARK))
		Through *= 0.9f;
	if (St && MSRoll_HasPerk(pKind, Roll, MSPERK_LAST_STAND))
	{
		float Max = pPlayer->pev->max_health > 0 ? pPlayer->pev->max_health : 100;
		if (pPlayer->pev->health < Max * 0.25f && gpGlobals->time >= St->StandNext)
		{
			St->StandUntil = gpGlobals->time + 6;
			St->StandNext = gpGlobals->time + 60;
			ALERT(at_console, "msscript: %s's Last Stand\n", STRING(pPlayer->pev->netname));
		}
		if (gpGlobals->time < St->StandUntil)
			Through *= 0.7f;
	}
	return max(0.0f, min(1 - Through, 0.9f));
}

// The skill a player's blow teaches, by the equipped weapon in hand; -1 to leave it to the kind of damage
int MSEquip_HitSkill(CBasePlayer *pPlayer, int bitsDamageType)
{
	// TS's kung fu (punches, kicks, a gun's butt) marks its blows DMG_TSCLOSECOMBAT (reTS's ts_player.h): Martial
	// Arts, whatever is in hand
	const int DMG_TSCLOSECOMBAT_BIT = (1 << 26);
	if (bitsDamageType & DMG_TSCLOSECOMBAT_BIT)
		return SKILL_MARTIALARTS;
	const msitemkind_t *pKind = pPlayer ? SlotKind(pPlayer, ActiveSlot(pPlayer, bitsDamageType)) : NULL;
	if (!pKind || pKind->Type != MSITEM_WEAPON)
		return -1;
	int Skill = GetSkillStatByName(const_cast<msitemkind_t *>(pKind)->Skill);
	// A gun's bullet (its laser too: TS fires both as bullets) trains the gun's skill (GUN_STAT, else its GUN_CLASS's:
	// inventory.cpp); a gun teaches nothing by a blade's or a club's blow, nor a melee item by a bullet
	if (pKind->TSWeapon > 0)
		return (bitsDamageType & DMG_BULLET) ? Skill : -1;
	if (!(bitsDamageType & (DMG_SLASH | DMG_CLUB)))
		return -1;
	// A melee item: its skill, or Other Melee (Classic's Pole Arms) when it names none of the melee skills
	switch (Skill)
	{
	case SKILL_SWORDSMANSHIP:
	case SKILL_SMALLARMS:
	case SKILL_BLUNTARMS:
	case SKILL_AXEHANDLING:
	case SKILL_POLEARMS:
	case SKILL_MARTIALARTS:
		return Skill;
	}
	return SKILL_POLEARMS;
}

// The kind of damage a player's hit deals (Classic's name, which monsters' takedmg weighs): the element of the weapon
// that dealt it (MSItem_HitType: a gun's GUN_ELEMENT, a melee item's); NULL to leave it to TS's damage bits. A bullet or
// blow is the weapon's in hand; an explosion (DMG_BLAST: the Mech rocket lands after its flight, maybe after a switch to
// another weapon) is the equipped launcher's, whatever is in hand. A kung fu blow is never an item's
const char *MSEquip_HitElement(CBasePlayer *pPlayer, int bitsDamageType)
{
	if (!pPlayer || (bitsDamageType & (1 << 26)))
		return NULL;
	if (bitsDamageType & DMG_BLAST)
	{
		for (int s = 0; s < MSSLOTS; s++)
			if (StandIn(SlotKind(pPlayer, s)) == TSW_MECHROCKET)
				return MSItem_HitType(SlotKind(pPlayer, s), bitsDamageType);
		return NULL;
	}
	return MSItem_HitType(SlotKind(pPlayer, ActiveSlot(pPlayer, bitsDamageType)), bitsDamageType);
}

// How much a skill's Power adds to a hit (hitmath.h): a melee blow from 0.8 for a new character to 1.5 at the most, a
// gun's from 1.0 to 1.5
static float SkillPower(CBasePlayer *pPlayer, int Skill)
{
	return Skill >= 0 ? (float)pPlayer->GetSkillStat(Skill, STATPROP_POWER) * (HIT_POWER_MAX / (float)STATPROP_MAX_VALUE) : 0;
}
static float SkillFactor(CBasePlayer *pPlayer, int Skill) { return MSHit_MeleeSkillFactor(SkillPower(pPlayer, Skill)); }

// A gun's skill (GUN_STAT, else its GUN_CLASS's: inventory.cpp) on its hit: its Power from 1.0 to 1.5, and 60% under the
// gun's level (BASE_LEVEL_REQ by the skill's Proficiency; none of our guns sets one yet)
static float GunSkillFactor(CBasePlayer *pPlayer, const msitemkind_t *pKind)
{
	int Skill = GetSkillStatByName(const_cast<msitemkind_t *>(pKind)->Skill);
	if (Skill < 0)
		return 1;
	return MSHit_GunSkillFactor(SkillPower(pPlayer, Skill)) * MSHit_LevelFactor(pPlayer->GetSkillStat(Skill, STATPROP_SKILL), pKind->LevelReq);
}

// A hit on a monster: TS's own damage for it (a katana's swing 45, a seal knife's 20, a kung fu blow 36, a gun's bullet
// TS's per bullet), made the equipped item's and the skill's. Classic's numbers (CGenericItem::StrikeLand: the script's
// damage times Power over 100) left a new character's sword at 5 to 8 against TS's 36 for a bare fist; so a melee
// item's damage only weighs TS's (MELEE_DMG plus 0 to MELEE_DMG_RANGE, over a Short Sword's middle, 140) and Power takes
// it from 0.8 to 1.5. A gun's bullet keeps TS's damage and its skill's Power takes it from 1.0 to 1.5 (hitmath.h). Under
// the item's level (BASE_LEVEL_REQ, by Proficiency) a hit does 60%; none misses (TS has decided the hit). A kung fu blow
// (DMG_TSCLOSECOMBAT, 1 << 26: punches, kicks, even with a sword in hand) is made Martial Arts'. The Mech rocket's blast
// (DMG_BLAST: TSExplosion's TraceAttack by its owner, maybe after a switch to another weapon) is the equipped launcher's:
// its skill (Heavy Weapons) and level, not its roll. Untouched when it was none of these
void MSEquip_HitDamage(CBasePlayer *pPlayer, int bitsDamageType, float &flDamage)
{
	if (!pPlayer)
		return;
	flDamage *= MSClassFx_DamageDealt(pPlayer, bitsDamageType); // the class's part (classplay.cpp: the Recon's bullets)
	if (bitsDamageType & (1 << 26))
	{
		flDamage *= SkillFactor(pPlayer, SKILL_MARTIALARTS);
		return;
	}
	if (bitsDamageType & DMG_BLAST)
	{
		for (int s = 0; s < MSSLOTS; s++)
			if (StandIn(SlotKind(pPlayer, s)) == TSW_MECHROCKET)
			{
				flDamage *= GunSkillFactor(pPlayer, SlotKind(pPlayer, s));
				break;
			}
		return;
	}
	int Slot = ActiveSlot(pPlayer, bitsDamageType);
	const msitemkind_t *pKind = SlotKind(pPlayer, Slot);
	if (!pKind || pKind->Type != MSITEM_WEAPON || StandIn(pKind) <= TSW_KUNGFU)
		return;
	bool Gun = pKind->TSWeapon > 0;
	if (!Gun && !(bitsDamageType & (DMG_SLASH | DMG_CLUB)))
		return;
	if (Gun && !(bitsDamageType & DMG_BULLET))
		return; // a gun's skill and roll are its bullets'
	if (Gun)
		flDamage *= GunSkillFactor(pPlayer, pKind);
	else
	{
		int Skill = GetSkillStatByName(const_cast<msitemkind_t *>(pKind)->Skill);
		float Item = pKind->Damage > 0 ? (pKind->Damage + RANDOM_LONG(0, (int)pKind->DamageRange)) / 140.0f : 1.0f;
		float Damage = flDamage * max(0.3f, min(Item, 3.0f)) * SkillFactor(pPlayer, Skill);
		if (Skill >= 0)
			Damage *= MSHit_LevelFactor(pPlayer->GetSkillStat(Skill, STATPROP_SKILL), pKind->LevelReq);
		flDamage = Damage;
	}
	// The roll (rolls.h): the rating's part and the damage stat, then the perks. A plain item's is 1
	unsigned Roll = SlotRoll(pPlayer, Slot);
	flDamage *= MSRoll_Scale(pKind, Roll) * (1 + MSRoll_Stat(pKind, Roll, MSRSTAT_DAMAGE));
	equipstate_t *St = State(pPlayer);
	if (!St)
		return;
	float Now = gpGlobals->time;
	bool SameShot = Now - St->LastHit < 0.05f && St->LastSlot == Slot && St->LastHit <= Now; // a shotgun's pellets: one shot
	float Factor = SameShot ? St->LastFactor : 1;
	if (!SameShot)
	{
		bool Quiet = Now - St->LastHit >= 3 || St->LastHit > Now;
		St->Streak = (!Quiet && Now - St->LastHit <= 1.5f) ? min(St->Streak + 1, 5) : 0;
		if (Quiet && MSRoll_HasPerk(pKind, Roll, MSPERK_OPENING_SHOT))
			Factor *= 1.8f;
		if (MSRoll_HasPerk(pKind, Roll, MSPERK_RHYTHM))
			Factor *= 1 + 0.03f * St->Streak;
		if (Now < St->RushUntil && MSRoll_HasPerk(pKind, Roll, MSPERK_BLOODRUSH))
			Factor *= 1.2f;
	}
	flDamage *= Factor;
	St->LastHit = Now, St->LastSlot = Slot, St->LastDamage = flDamage, St->LastFactor = Factor;
}

//
// Critical hits (hitmath.h: msr-web's design, the weapon part). tsgame.cpp's Hook_TraceAttack rolls for a player's own
// bullet, melee blow or kung fu blow on a monster, by the skill the hit teaches, after MSEquip_HitDamage and before the
// monster's takedmg weighs the element; an explosion, an ability's blast, a perk's burst (MSHost_TypedDamage) never crit
//
static bool s_CritOff;	   // msscript_crit off: no hit crits (to measure the rest)
static bool s_CritPrecached; // the crit's sound (adventure maps)

// Whether this hit crits: the roll in force for its skill (Skill: the one the hit teaches; -1 for none, which never crits)
bool MSEquip_CritRoll(CBasePlayer *pPlayer, int Skill, int bitsDamageType)
{
	equipstate_t *St = pPlayer ? State(pPlayer) : NULL;
	if (!St || s_CritOff || Skill < 0 || (bitsDamageType & DMG_BLAST))
		return false;
	return MSCrit_Roll(St->Crit, gpGlobals->time, Skill, (bitsDamageType & DMG_BULLET) != 0, pPlayer->GetSkillStat(Skill), RANDOM_FLOAT(0, 100));
}

// A hit that was rolled for got through (dealt damage): the first of its roll settles it, and a crit is heard by the
// attacker alone (the client's "play": TS has no sound to one player)
void MSEquip_CritLanded(CBasePlayer *pPlayer)
{
	equipstate_t *St = pPlayer ? State(pPlayer) : NULL;
	if (!St || !MSCrit_Landed(St->Crit))
		return;
	if (s_CritPrecached && !(pPlayer->pev->flags & FL_FAKECLIENT))
		CLIENT_COMMAND(pPlayer->edict(), "play " CRIT_SOUND "\n");
}

static int s_TestPass, s_TestFail;
static void CritCheck(bool Ok, const char *pszWhat)
{
	SERVER_PRINT(UTIL_VarArgs("msscript_crit test: %s %s\n", Ok ? "PASS" : "FAIL", pszWhat));
	(Ok ? s_TestPass : s_TestFail)++;
}

// msscript_crit [status|test|on|off]: status, the default, each player's chance by the weapon in hand and the build-up;
// test checks the numbers (selftest.h: the skill's factors, the chance by skill, the build-up, the window, the multiplier,
// the hit log's sentences); off stops every crit until on (a test of the rest)
static void Cmd_Crit()
{
	const char *pszOp = CMD_ARGC() >= 2 ? CMD_ARGV(1) : "status";
	if (!stricmp(pszOp, "test"))
	{
		s_TestPass = s_TestFail = 0;
		MSSelfTest_Run(CritCheck);
		SERVER_PRINT(UTIL_VarArgs("msscript_crit test: %d of %d pass\n", s_TestPass, s_TestPass + s_TestFail));
		return;
	}
	if (!stricmp(pszOp, "on") || !stricmp(pszOp, "off"))
		s_CritOff = !stricmp(pszOp, "off");
	SERVER_PRINT(UTIL_VarArgs("msscript_crit: crits %s; %.1f%% + %.2f%% a level of the weapon's skill, +%.2f%% a roll that does not crit, x%.2f\n",
		s_CritOff ? "off" : "on", CRIT_WEAPON_CHANCE, CRIT_WEAPON_CHANCE_SKILL, CRIT_WEAPON_BUILD, CRIT_WEAPON_MULT));
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= 32; idx++)
	{
		CBasePlayer *pPlayer = EquipPlayer(idx);
		equipstate_t *St = pPlayer ? State(pPlayer) : NULL;
		if (!St)
			continue;
		int Skill = MSEquip_HitSkill(pPlayer, DMG_BULLET | DMG_SLASH | DMG_CLUB);
		if (Skill < 0)
			Skill = SKILL_MARTIALARTS; // the fists: kung fu
		SERVER_PRINT(UTIL_VarArgs("msscript_crit: #%d %-20s in hand %-16s chance %.2f%% (built %.2f%%)\n", idx, STRING(pPlayer->pev->netname), GetSkillName(Skill),
			MSCrit_Chance(pPlayer->GetSkillStat(Skill), St->Crit.Built), St->Crit.Built));
	}
}

// A monster a player killed (pickups.cpp's MonsterDied): the perks of the weapon that last hit it (within 2 s, else the
// one in hand) and of the armour worn
static int s_Bursting; // Volatile Rounds' burst kills more: those set off no burst of their own
void MSEquip_OnKill(CBasePlayer *pPlayer, CMSMonster *pMonster)
{
	equipstate_t *St = pPlayer ? State(pPlayer) : NULL;
	if (!St || !pMonster || !Alive(pPlayer))
		return;
	float Now = gpGlobals->time;
	int Slot = Now - St->LastHit <= 2 && St->LastHit <= Now ? St->LastSlot : ActiveSlot(pPlayer, DMG_BULLET);
	const msitemkind_t *pWeapon = SlotKind(pPlayer, Slot);
	unsigned WeaponRoll = SlotRoll(pPlayer, Slot);
	const msitemkind_t *pArmour = CellKind(pPlayer, pPlayer->m_WornCell);
	unsigned ArmourRoll = MSInv_Roll(pPlayer, pPlayer->m_WornCell);
	if (!WeaponRoll && !ArmourRoll)
		return;
	const char *pszName = STRING(pPlayer->pev->netname);
	if (MSRoll_HasPerk(pWeapon, WeaponRoll, MSPERK_SECOND_WIND) || MSRoll_HasPerk(pArmour, ArmourRoll, MSPERK_SECOND_WIND))
	{
		float Max = pPlayer->pev->max_health > 0 ? pPlayer->pev->max_health : 100;
		if (pPlayer->pev->health < Max)
		{
			pPlayer->pev->health = min(Max, pPlayer->pev->health + Max * 0.1f);
			ALERT(at_console, "msscript: %s's Second Wind: hp %.0f\n", pszName, pPlayer->pev->health);
		}
	}
	if (MSRoll_HasPerk(pWeapon, WeaponRoll, MSPERK_BLOODRUSH))
		St->RushUntil = Now + 4;
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	int Weapon = StandIn(pWeapon);
	if (MSRoll_HasPerk(pWeapon, WeaponRoll, MSPERK_ROLLING_RELOAD) && pReTS && pReTS->GetWeaponClip && pReTS->SetWeaponClip &&
		CaliberOf(Weapon) > 0 && Slot >= 0 && St->ClipSize[Slot] > 0)
	{
		int Clip = max(0, pReTS->GetWeaponClip(pPlayer->edict(), Weapon));
		int Want = St->ClipSize[Slot] - Clip;
		if (Want > 0 && Fed(pWeapon))
		{
			FeedGun(pPlayer, Slot, Weapon, pWeapon); // a reload since the last look leaves first
			Want = TakeAmmo(pPlayer, pWeapon->Ammo, Want, "Rolling Reload");
			St->Caliber[Slot] = 0; // the reserve is set again from what is carried
		}
		if (Want > 0)
		{
			pReTS->SetWeaponClip(pPlayer->edict(), Weapon, Clip + Want);
			ALERT(at_console, "msscript: %s's Rolling Reload: clip %d\n", pszName, Clip + Want);
		}
	}
	if (MSRoll_HasPerk(pWeapon, WeaponRoll, MSPERK_SCAVENGER) && Fed(pWeapon))
	{
		int Rounds = max(2, St->ClipSize[Slot >= 0 ? Slot : 0] / 4);
		int Got = MSInv_Give(pPlayer, Str(pWeapon->Ammo), Rounds);
		if (Got)
			ALERT(at_console, "msscript: %s's Scavenger: +%d %s\n", pszName, Got, Str(pWeapon->Ammo));
	}
	if (MSRoll_HasPerk(pArmour, ArmourRoll, MSPERK_FORTUNE))
	{
		int Gold = pMonster->m_Gold;
		if (Gold > 0 && Gold < 1000000) // m_Gold is Classic's encrypted value: an unset one reads as a large number
			pMonster->m_Gold = Gold + (Gold + 1) / 2;
	}
	if (MSRoll_HasPerk(pWeapon, WeaponRoll, MSPERK_VOLATILE) && !s_Bursting && St->LastDamage > 0)
	{
		// A burst where it fell: 40% of the killing hit on every other monster within 128 units
		Vector Where = pMonster->pev->origin;
		MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, Where);
		WRITE_BYTE(TE_DLIGHT);
		WRITE_COORD(Where.x);
		WRITE_COORD(Where.y);
		WRITE_COORD(Where.z + 16);
		WRITE_BYTE(16); // radius, tens of units
		WRITE_BYTE(255);
		WRITE_BYTE(140);
		WRITE_BYTE(40);
		WRITE_BYTE(4);	// life, tenths
		WRITE_BYTE(60); // decay
		MESSAGE_END();
		s_Bursting++;
		float Burst = St->LastDamage * 0.4f;
		int Hit = 0;
		for (int i = gpGlobals->maxClients + 1; i < MSHOST_MAX_ENTS && i < gpGlobals->maxEntities; i++)
		{
			CBaseEntity *pEnt = MSHost_Entity(i);
			if (!pEnt || pEnt == pMonster || !pEnt->IsMSMonster() || pEnt->IsPlayer() || !pEnt->IsAlive() || !pEnt->pev->takedamage)
				continue;
			if ((pEnt->pev->origin - Where).Length() > 128)
				continue;
			MSHost_TypedDamage(pPlayer, (CMSMonster *)pEnt, Burst, DMG_BLAST, "fire"); // a Thermal burst: takedmg weighs it (tsgame.cpp)
			Hit++;
		}
		s_Bursting--;
		if (Hit)
			ALERT(at_console, "msscript: %s's Volatile Rounds: %.0f to %d nearby\n", pszName, Burst, Hit);
	}
}

// Before the game reads the buttons: a blade held as an item's stand-in is not thrown (TS's right click hurls the
// katana or seal knife out of the arsenal, and MSEquip_Think would hand it straight back: endless 150-damage throws)
void MSEquip_PreThink(edict_t *pEdict)
{
	if (!MSHost_Adventure() || !pEdict)
		return;
	CBasePlayer *pPlayer = EquipPlayer(ENTINDEX(pEdict));
	int Slot = pPlayer ? ActiveSlot(pPlayer) : -1;
	int Held = Slot >= 0 ? StandIn(SlotKind(pPlayer, Slot)) : -1;
	// itemmodels.cpp: the club, short sword or knife in hand shows its own models in place of the katana's or seal knife's
	if (pPlayer && Alive(pPlayer))
		MSItemModels_Hold(pEdict, Slot >= 0 ? Str(SlotKind(pPlayer, Slot)->Script) : NULL, Held);
	if (!SlotsRule() || !(pEdict->v.button & IN_ATTACK2)) // on an RP map a thrown blade is TS's, as any other weapon
		return;
	if (Held == TSW_KATANA || Held == TSW_SEALKNIFE)
		pEdict->v.button &= ~IN_ATTACK2;
}

// MSSlots: the TS weapon each slot is held as, so an H9 client's weapon bar puts them under keys 1 to 4 (primary,
// special, heavy, melee) in place of TS's own columns (reTS cl_dll/ms/weaponslots.cpp). Sent only to a game that says
// _msslots 1 or more in its userinfo (an unknown user message drops an old TS client), on adv_ and survival maps, when
// the slots change and again every SLOTS_RESEND seconds. The message: byte op (1: the slots), then a byte a slot, the
// TS weapon id or 255 for none (the fists included: the client keeps kung fu under the melee key then)
#define SLOTS_PROTOCOL 1
#define SLOTS_RESEND 5.0f
static int s_MsgSlots;
void MSEquip_MapStart()
{
	s_MsgSlots = REG_USER_MSG("MSSlots", -1);
	s_CritPrecached = false;
	if (MSHost_Adventure())
	{
		PRECACHE_SOUND((char *)CRIT_SOUND); // the crit's, to the attacker (MSEquip_CritLanded)
		s_CritPrecached = true;
	}
}

static bool SlotsSupported(edict_t *pEdict)
{
	if (s_MsgSlots <= 0 || !pEdict || FBitSet(pEdict->v.flags, FL_FAKECLIENT))
		return false;
	char *pInfo = g_engfuncs.pfnGetInfoKeyBuffer(pEdict);
	const char *psz = pInfo ? g_engfuncs.pfnInfoKeyValue(pInfo, "_msslots") : "";
	return psz && atoi(psz) >= SLOTS_PROTOCOL;
}

static void SendSlots(CBasePlayer *pPlayer, equipstate_t &St)
{
	edict_t *pEdict = pPlayer->edict();
	if (!SlotsSupported(pEdict))
		return;
	int Id[MSSLOTS], Sig = 1;
	for (int s = 0; s < MSSLOTS; s++)
	{
		int w = StandIn(SlotKind(pPlayer, s));
		Id[s] = w > TSW_KUNGFU && w < TSW_COUNT ? w : 255;
		Sig = Sig * 257 + Id[s];
	}
	if (St.SlotsAt > gpGlobals->time) // a new map's clock
		St.SlotsAt = 0;
	if (Sig == St.SlotsSig && gpGlobals->time < St.SlotsAt + SLOTS_RESEND)
		return;
	MESSAGE_BEGIN(MSG_ONE, s_MsgSlots, NULL, pEdict);
	WRITE_BYTE(1);
	for (int s = 0; s < MSSLOTS; s++)
		WRITE_BYTE(Id[s]);
	MESSAGE_END();
	St.SlotsSig = Sig;
	St.SlotsAt = gpGlobals->time;
}

// The map's start: fists only (TS's weaponrestriction 1, which the game rules forget at the next map)
static void Cmd_Equip();
void MSEquip_Activate()
{
	static bool s_Registered;
	if (!s_Registered)
	{
		s_Registered = true;
		REG_SVR_COMMAND("msscript_equip", Cmd_Equip);
		REG_SVR_COMMAND("msscript_crit", Cmd_Crit);
		void MSElements_Register(); // elements.cpp: msscript_element, the weapons' elements and the monsters' takedmg
		MSElements_Register();
	}
	memset(s_State, 0, sizeof(s_State));
	s_NextThink = 0;
	if (SlotsRule()) // not on Apollo RP's maps: TS and its plugin hand out the weapons there
		SERVER_COMMAND("weaponrestriction 1\n");
}
void MSEquip_Left(edict_t *pEdict)
{
	int idx = ENTINDEX(pEdict);
	if (idx >= 1 && idx <= 32)
		memset(&s_State[idx], 0, sizeof(equipstate_t));
}

// The slot whose equipped item TS holds as this weapon, -1: none
static int SlotOfWeapon(CBasePlayer *pPlayer, int Weapon)
{
	for (int s = 0; Weapon > TSW_KUNGFU && s < MSSLOTS; s++)
		if (StandIn(SlotKind(pPlayer, s)) == Weapon)
			return s;
	return -1;
}

// A player's command, before the game (plugin.cpp): TS's own drop of an equipped weapon is refused on adv_ maps. The
// weapon bar's right click sends drop_<id>, the drop key drop (the weapon in hand); either threw the gun, and
// MSEquip_Think gave it straight back. Our own drop_<id> (TakeTSWeapon, through the client) goes through. True: taken
bool MSEquip_Command(edict_t *pEdict)
{
	if (!SlotsRule() || !pEdict)
		return false;
	const char *pszCmd = CMD_ARGV(0);
	int Weapon;
	if (!strnicmp(pszCmd, "drop_", 5) && pszCmd[5] >= '0' && pszCmd[5] <= '9')
		Weapon = atoi(pszCmd + 5);
	else if (!stricmp(pszCmd, "drop"))
		Weapon = -1;
	else
		return false;
	CBasePlayer *pPlayer = EquipPlayer(ENTINDEX(pEdict));
	equipstate_t *St = pPlayer ? State(pPlayer) : NULL;
	if (!St)
		return false;
	if (Weapon >= 0 && Weapon < TSW_COUNT && gpGlobals->time <= St->DropOk[Weapon] && St->DropOk[Weapon] - gpGlobals->time <= 3.0f)
	{
		St->DropOk[Weapon] = 0;
		return false; // ours
	}
	int Slot = Weapon < 0 ? ActiveSlot(pPlayer) : SlotOfWeapon(pPlayer, Weapon);
	if (Slot < 0)
		return false; // not equipped: TS drops it (and MSEquip_Think would take it anyway)
	MSEventLog_Notice(pEdict, MSLOG_UNABLE, "Your equipped weapons stay with you.\nOpen the inventory to change them.");
	return true;
}

// A copy of a starting item: a weapon rolled at the lowest tier (Worn, rated near the power: the loot is better),
// anything else plain. The cell, -1 when it could not be given
static int GiveKitItem(CBasePlayer *pPlayer, const char *pszKind, int Power)
{
	const msitemkind_t *pKind = MSItem_Kind(pszKind);
	if (!pKind)
		return -1;
	unsigned Roll = pKind->Type == MSITEM_WEAPON ? MSRoll_New(pKind, Power, MSTIER_WORN) : 0;
	return MSInv_GiveRolled(pPlayer, pszKind, Roll);
}

// A new character's starting kit (classes.cpp): each item given, then equipped into its slot or worn
void MSEquip_GiveKit(CBasePlayer *pPlayer, int Class)
{
	if (!pPlayer || Class < 0 || Class >= MSCLASSES)
		return;
	int Power = MSRoll_Power(pPlayer);
	for (int k = 0; k < MSCLASS_KIT && g_MSClasses[Class].Kit[k]; k++)
	{
		const char *pszKind = g_MSClasses[Class].Kit[k];
		int Cell = GiveKitItem(pPlayer, pszKind, Power);
		if (Cell < 0)
		{
			ALERT(at_console, "msscript: %s's kit: %s could not be given (no such item script, or no room)\n", STRING(pPlayer->pev->netname), pszKind);
			continue;
		}
		msstring Said;
		if (!MSInv_Equipped(pPlayer, Cell) && !MSEquip_Use(pPlayer, Cell, Said))
			ALERT(at_console, "msscript: %s's kit: %s\n", STRING(pPlayer->pev->netname), Said.c_str());
	}
	MSClass_SetKitDone(pPlayer);
}

// A character made before the kits had a gun for each slot: once (its kit mark, classes.cpp), each empty weapon slot is
// filled, by the best weapon for it already carried, else by its class kit's item for that slot. Nothing it already
// has is given again, and a slot it fills is never filled a second time
void MSEquip_FillKit(CBasePlayer *pPlayer)
{
	int Class = pPlayer ? MSClass_Of(pPlayer) : MSCLASS_NONE;
	if (Class < 0 || MSClass_KitDone(pPlayer))
		return;
	int Power = MSRoll_Power(pPlayer);
	for (int s = 0; s < MSSLOTS; s++)
	{
		if (SlotKind(pPlayer, s))
			continue;
		int Best = -1, BestRating = -1;
		for (int i = 0; i < pPlayer->m_Inventory.size(); i++)
		{
			const msitemkind_t *pKind = CellKind(pPlayer, i);
			if (!pKind || pKind->Type != MSITEM_WEAPON || MSItem_Slot(pKind) != s || StandIn(pKind) < 0 || MSInv_Equipped(pPlayer, i))
				continue;
			int Rating = MSRoll_Rating(pKind, MSInv_Roll(pPlayer, i));
			if (Rating > BestRating)
				Best = i, BestRating = Rating;
		}
		const char *pszGiven = NULL;
		if (Best < 0)
			for (int k = 0; k < MSCLASS_KIT && g_MSClasses[Class].Kit[k] && Best < 0; k++)
			{
				const msitemkind_t *pKind = MSItem_Kind(g_MSClasses[Class].Kit[k]);
				if (pKind && pKind->Type == MSITEM_WEAPON && MSItem_Slot(pKind) == s)
					Best = GiveKitItem(pPlayer, pszGiven = g_MSClasses[Class].Kit[k], Power);
			}
		if (Best < 0)
			continue;
		msstring Said;
		bool Done = MSEquip_Use(pPlayer, Best, Said);
		ALERT(at_console, "msscript: %s's %s slot filled%s: %s\n", STRING(pPlayer->pev->netname), SlotName(s), pszGiven ? " from the kit" : "", Said.c_str());
		if (!Done && pszGiven)
			MSInv_TakeCell(pPlayer, Best, 1); // a kit item it cannot hold is not left in the inventory
	}
	MSClass_SetKitDone(pPlayer);
}

// msscript_equip: a test of the slots on a bot or a player, from the server console
//   msscript_equip <idx> status             what is equipped, which TS weapons are owned, the free slots
//   msscript_equip <idx> kit <class>        a fresh inventory and that class's kit (heavy, recon, engineer)
//   msscript_equip <idx> class <class>      the class only, the kit mark cleared (then give items and fill)
//   msscript_equip <idx> use <cell>         the inventory window's use
//   msscript_equip <idx> fill               MSEquip_FillKit, as a character's load runs it
//   msscript_equip room 0|1                 KeepRoom off (TS's weight limit at work) or on
static void Cmd_Equip()
{
	const char *pszA = CMD_ARGV(1), *pszOp = CMD_ARGV(2);
	if (!stricmp(pszA, "room"))
	{
		s_KeepRoom = atoi(pszOp) != 0;
		ALERT(at_console, "%s", UTIL_VarArgs("msscript_equip: KeepRoom %s\n", s_KeepRoom ? "on" : "off"));
		return;
	}
	CBasePlayer *pPlayer = EquipPlayer(atoi(pszA));
	if (!pPlayer || !MSHost_Adventure())
	{
		ALERT(at_console, "usage: msscript_equip <player index> status|kit <class>|class <class>|use <cell>|fill, or room 0|1 (adventure maps)\n");
		return;
	}
	const char *pszName = STRING(pPlayer->pev->netname);
	if (!stricmp(pszOp, "kit") || !stricmp(pszOp, "class"))
	{
		int Class = MSClass_ById(CMD_ARGV(3));
		if (Class < 0)
		{
			ALERT(at_console, "msscript_equip: no such class\n");
			return;
		}
		for (int s = 0; s < MSSLOTS; s++)
			if (const msitemkind_t *pKind = SlotKind(pPlayer, s))
				TakeTSWeapon(pPlayer, StandIn(pKind), s, pKind);
		MSInv_New(pPlayer);
		for (int s = 0; s < MSSLOTS; s++)
			pPlayer->m_SlotCell[s] = -1;
		pPlayer->m_WornCell = -1;
		MSClass_Set(pPlayer, Class);
		MSClass_SetKitDone(pPlayer, false);
		if (!stricmp(pszOp, "kit"))
			MSEquip_GiveKit(pPlayer, Class);
	}
	else if (!stricmp(pszOp, "use"))
	{
		msstring Said;
		MSEquip_Use(pPlayer, atoi(CMD_ARGV(3)), Said);
		ALERT(at_console, "%s", UTIL_VarArgs("msscript_equip: %s: %s\n", pszName, Said.c_str()));
	}
	else if (!stricmp(pszOp, "fill"))
		MSEquip_FillKit(pPlayer);
	// status, after any of them
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	ALERT(at_console, "%s", UTIL_VarArgs("msscript_equip: %s, %s, alive %d, free slots %d, KeepRoom %s\n", pszName,
		MSClass_Of(pPlayer) >= 0 ? g_MSClasses[MSClass_Of(pPlayer)].Name : "no class", Alive(pPlayer) ? 1 : 0,
		pReTS && pReTS->GetFreeSlots ? pReTS->GetFreeSlots(pPlayer->edict()) : -1, s_KeepRoom ? "on" : "off"));
	for (int s = 0; s < MSSLOTS; s++)
	{
		const msitemkind_t *pKind = SlotKind(pPlayer, s);
		int w = StandIn(pKind);
		ALERT(at_console, "%s", UTIL_VarArgs("  %-7s cell %2d %-26s TS weapon %2d owned %d\n", SlotName(s), pPlayer->m_SlotCell[s],
			pKind ? CellName(pPlayer, pPlayer->m_SlotCell[s]).c_str() : "-", w, w > TSW_KUNGFU ? (Owns(pPlayer, w, s) ? 1 : 0) : 0));
	}
	for (int w = 1; pReTS && pReTS->GetWeaponOwned && w < TSW_COUNT; w++)
		if (pReTS->GetWeaponOwned(pPlayer->edict(), w))
			ALERT(at_console, "%s", UTIL_VarArgs("  TS owns weapon %d (%s)\n", w, s_ViewModel[w]));
	for (int i = 0; i < pPlayer->m_Inventory.size(); i++)
		if (pPlayer->m_Inventory[i].Count > 0)
			ALERT(at_console, "%s", UTIL_VarArgs("  cell %2d %s x%d%s\n", i, CellName(pPlayer, i).c_str(), pPlayer->m_Inventory[i].Count,
				MSInv_Equipped(pPlayer, i) ? " (equipped)" : ""));
}

// Four times a second: each living player holds every weapon the character has equipped (a new life, or TS's drop
// key, took them), and no other; guns are fed; nothing TS threw stays on the ground. All that on adv_ and survival maps
// only (SlotsRule): on Apollo RP's maps the guns are TS's and its plugin's, and only the armour's regen runs here
void MSEquip_Think()
{
	if (!MSHost_Adventure() || gpGlobals->time < s_NextThink)
		return;
	s_NextThink = gpGlobals->time + 0.25f;
	bool Slots = SlotsRule();

	// Fists only, said again every 2 s: HAVOC 9's ts_matchmode gives a map that is not its own TS's weapon rules
	// (weaponrestriction 0) as it starts and again 3 s later. The game tells its clients only when it changes
	static float s_NextRestrict;
	if (Slots && (gpGlobals->time >= s_NextRestrict || s_NextRestrict > gpGlobals->time + 2.0f))
	{
		s_NextRestrict = gpGlobals->time + 2.0f;
		SERVER_COMMAND("weaponrestriction 1\n");
	}

	edict_t *pGun = NULL;
	while (Slots && !FNullEnt(pGun = FIND_ENTITY_BY_STRING(pGun, "classname", "WorldGun")))
		pGun->v.flags |= FL_KILLME;

	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= 32; idx++)
	{
		CBasePlayer *pPlayer = EquipPlayer(idx);
		if (!pPlayer)
			continue;
		equipstate_t &St = s_State[idx];
		bool Living = Alive(pPlayer);
		if (Living && !St.WasAlive)
		{
			memset(St.Given, 0, sizeof(St.Given));
			St.NextGive = gpGlobals->time + 0.5f; // a new life: TS gives its own first
		}
		St.WasAlive = Living;
		if (!Living)
			continue;
		// A rolled armour's regen stat (rolls.h). On an adventure map health never comes back by itself: the stat is the
		// shield's recovery there (sooner and faster, shieldcore.cpp). On the other maps it is health back each second,
		// 4 s after a monster's last blow
		float Regen = MSRoll_Stat(CellKind(pPlayer, pPlayer->m_WornCell), MSInv_Roll(pPlayer, pPlayer->m_WornCell), MSRSTAT_REGEN);
		float MaxHealth = pPlayer->pev->max_health > 0 ? pPlayer->pev->max_health : 100;
		if (MSHost_Mode() == MSMODE_ADVENTURE)
			MSShield_SetRecovery(pPlayer, Regen);
		else if (Regen > 0 && (gpGlobals->time - St.LastHurt >= 4 || St.LastHurt > gpGlobals->time) && pPlayer->pev->health < MaxHealth)
			pPlayer->pev->health = min(MaxHealth, pPlayer->pev->health + Regen * 0.25f);
		if (!Slots)
			continue; // an RP map: the guns are left to TS and Apollo RP
		KeepRoom(pPlayer);
		SendSlots(pPlayer, St);
		bool Wanted[TSW_COUNT] = {};
		bool Missing = false;
		for (int s = 0; s < MSSLOTS; s++)
		{
			const msitemkind_t *pKind = SlotKind(pPlayer, s);
			int Want = StandIn(pKind);
			if (Want <= TSW_KUNGFU)
				continue;
			Wanted[Want] = true;
			if (!Owns(pPlayer, Want, s))
				Missing = true;
			else
				FeedGun(pPlayer, s, Want, pKind), St.Refused[s] = 0;
		}
		// What is missing is given in one go, the primary last: TS puts each gun given in hand, and only the last one
		// of a frame is seen, so a new life draws the primary and nothing flickers through the others
		if (Missing && gpGlobals->time >= St.NextGive)
		{
			static const int Order[MSSLOTS] = {MSSLOT_MELEE, MSSLOT_HEAVY, MSSLOT_SPECIAL, MSSLOT_PRIMARY};
			bool Retry = false;
			for (int o = 0; o < MSSLOTS; o++)
			{
				int s = Order[o];
				const msitemkind_t *pKind = SlotKind(pPlayer, s);
				int Want = StandIn(pKind);
				if (Want <= TSW_KUNGFU || Owns(pPlayer, Want, s))
					continue;
				GiveWeapon(pPlayer, s, Want, pKind);
				if (MSPlugin_ReTS() && !Owns(pPlayer, Want, s))
				{
					// refused (h9_customweapons 0 for H9's own guns, or a plugin's weight limit): said once, then
					// tried every 5 s instead of every half second
					if (St.Refused[s]++ == 0)
						ALERT(at_console, "msscript: %s: the game refused the %s (TS weapon %d, %d free slots)\n", STRING(pPlayer->pev->netname),
							Str(pKind->Name), Want, MSPlugin_ReTS()->GetFreeSlots ? MSPlugin_ReTS()->GetFreeSlots(pPlayer->edict()) : -1);
					Retry = true;
				}
			}
			if (Retry)
				St.NextGive = gpGlobals->time + 5.0f;
		}
		// Any other TS weapon in hand goes: only what the character has equipped is held (TS's own spawn gear, a
		// weapon picked up some other way)
		if (gpGlobals->time >= St.NextTake && MSPlugin_ReTS())
		{
			for (int w = 1; w < TSW_COUNT; w++)
				if (!Wanted[w] && w != TSW_FLAG && Owns(pPlayer, w, -1))
				{
					TakeTSWeapon(pPlayer, w);
					break;
				}
		}
	}
}
