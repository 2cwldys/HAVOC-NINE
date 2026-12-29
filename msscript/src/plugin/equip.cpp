// msscript: using what a character carries, on an adventure map (the inventory window's "use"). TS has no Classic
// items, so each is used as TS can show it:
//  - a weapon is equipped into its slot (inventory.h MSSLOT_*: primary for sidearms and primaries, special for specials
//    and energy weapons, heavy, melee), one weapon a slot, and every equipped weapon is held as a TS weapon at once: the
//    player switches between them with TS's own weapon menu and keys. Melee items are held as TS's blades: the katana
//    for swords, axes, blunt arms, pole arms and any other melee weapon, the seal knife for small arms; martial arts is
//    the fists. A weapon is given as TS's own ground weapon gives one (a ts_groundweapon the player uses:
//    CTSGroundWeapon::GetWeapon, which no weaponrestriction refuses), and taken back as the weapon bar's right click
//    drops one (drop_<id>). The skill a blow teaches and the damage it does are the item's (MSEquip_HitSkill,
//    MSEquip_HitDamage), the item being the one whose TS weapon is in hand (ActiveSlot);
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
//  - at a new life the missing guns are given together, the primary last, so the one in hand is the primary;
//  - one that a mutant knocked out of the hands (knockaway.cpp) lies on the ground for KNOCK_AWAY seconds. Its owner may pick
//    it up; after that it is back by itself, and the rounds of its clip are back with the ammo carried.
// On a roleplay map the gear of a character who is joined to Apollo RP's inventory (gearshare.cpp) is held beside TS's own
// weapons: an equipped weapon is given once a life and bound (rets_api.h BindWeapons), so it is never dropped, disarmed or
// stored as a gun of its own: it is the item in the inventory that is dropped, traded or lost, and the weapon goes with it. One
// that is gone from the hands some other way is put away. The weight counts there, and so many are held as it allows
// (inventory.h MSSLOT_EXTRA); two of a kind that TS holds as a pair become that pair. The rounds are TS's and Apollo RP's
// there: the first gun of a caliber in a life comes with all its spare rounds, every later one is loaded from what is left, and
// what is in a gun that is put away goes back to them.
// Gear wears (m_GearLinked: it is Apollo RP's item, whose key has its state, inventory.h MSSTATE_*): guns by the rounds they
// fire, blades by their hits, armour by the blows it takes; msscript_wear says how fast. Down to half of its condition it is as
// good as new, below that it does less, half as much when broken. Other players feel that too (rets_api.h SetHitScale) only
// when the server's h9_pvp_plain is 0 (by default a blow on a player is TS's own), but
// not the grade, which is for monsters.
// What is mounted on a gun (silencer, laser sight, flashlight, scope: inventory.h MSSTATE_ATTACH) is the item's as well: the gun is given
// with it, and what the game's weapon has mounted (h9_attachments' /attachment changes that alone) goes back into the item while it is held
// (AttachThink) and as it leaves the hands (KeepThink), so it travels with the item. What TS mounts by itself (MSEquip_Builtin) never does.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "Stats/statdefs.h"
#include "../character/inventory.h"
#include "../character/rolls.h"
#include "../character/classes.h" // the class kits (MSEquip_GiveKit, MSEquip_FillKit)
#include "../character/shield.h"  // the armour's regen stat as the shield's recovery
#include "../character/character.h" // which character is in play (SaveThink)
#include "rets_api.h"
#include "in_buttons.h"
#include "itemmodels.h" // our own models for the club, short sword and knife
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>
#include "eventlog.h" // MSEventLog_Notice: the player's lines in the event log
#include "hitmath.h" // the skill's part of a hit, and critical hits
#include "selftest.h" // msscript_crit test
#include "gearshare.h"
#include "h9_uinfo.h" // the one-flag userinfo keys, packed in _h9f or not
#include "shielding.h" // MSBlade_SetSkill

CBaseEntity *MSHost_Entity(int idx);
const rets_interface_t *MSPlugin_ReTS();
extern gamedll_funcs_t *gpGamedllFuncs;
int MSSheen_Found(edict_t *pEdict, int Weapon, int &Tier, int &Wear); // sheen.cpp: a found gun's tier and wear
void MSSheen_Taken(int Drop);
float MSClassFx_DamageDealt(CBasePlayer *pPlayer, int bitsDamageType);
float MSHost_TypedDamage(CBasePlayer *pBy, CMSMonster *pMonster, float flDamage, int bitsDamageType, const char *pszType); // tsgame.cpp
void MSGore_Blast(const Vector &At, float flDamage, float flInner, float flOuter); // gore.cpp

#define TSW_KUNGFU 0
#define TSW_FLAG 29 // TS's briefcase, an objective's: never taken
#define TSW_KATANA 34
#define TSW_SEALKNIFE 35
#define TSW_MECHROCKET 41 // HAVOC 9's Mech rocket launcher: its rocket's blast is a TraceAttack of DMG_BLAST by its owner
#define TSW_COMBATKNIFE 25
#define TSW_SMARTPISTOL 43 // HAVOC 9's smart guns (design/smartweapons.md): the Glock-18's and the MP7's rows
#define TSW_SMARTSMG 44
#define TSW_MININGLASER 45 // HAVOC 9's mining laser, a tool: the M60's row, mining cells (caliber 17)
#define TSW_FLASHLIGHT 46 // HAVOC 9's flashlight, a tool held in the hands: no rounds, never gear
#define TSW_SAPPERSTORCH 47 // HAVOC 9's Strategy tools (47 the Sapper's Torch, 48 the construction kit, 49 the medpack, 50 the sentry kit, 51 the satchel): only on h9_st_ maps, never gear
#define TSW_BUILDKIT 48
#define TSW_MEDPACK 49
#define TSW_SENTRYKIT 50
#define TSW_SATCHEL 51
#define TSW_ENTMOVER 52
#define TSW_TELEPORTER 53
#define TSW_HALCYON 54 // Strategy's own rifle: only on h9_st_ maps, never gear
#define TSW_COUNT 64 // 55 to 63 Strategy's other army guns; TS 3.0's 0..37, 38 unused, HAVOC 9's PPSh-41 39, laser rifle 40, Mech rocket 41, red laser MG42 42, smart pistol 43, smart SMG 44, mining laser 45, flashlight 46, Strategy's torch 47, kit 48, medpack 49, sentry kit 50 and satchel 51, EntMod's entity mover 52

// Each TS weapon's caliber, the reserve it draws from (reTS's ts_weapon_info.cpp kCaliber, and H9's 39..45); 0: none
static const int s_Caliber[TSW_COUNT] = {
	/* 0*/ 0, 1, 1, 1, 3, 4, 1, 1, 1, 2,
	/*10*/ 2, 3, 5, 6, 7, 4, 1, 12, 8, 7,
	/*20*/ 3, 2, 9, 2, 0, 0, 3, 4, 10, 0,
	/*30*/ 7, 11, 4, 3, 0, 0, 13, 12, 0, 14,
	/*40*/ 15, 8, 16, 1, 7, 17, 0, 0, 0, 0, 0, 0, 0, 0, 4, 6, 1, 2, 4, 4, 8, 8, 2, 3};

// The item each TS weapon is as gear: what Apollo RP's item of that weapon becomes when it is used (MSEquip_ItemOf)
static const char *s_GearItem[TSW_COUNT] = {
	NULL, "gun_glock18", "gun_beretta", "gun_uzi", "gun_m3", "gun_m4", "gun_mp5sd", "gun_mp5k", "gun_berettas", "gun_mk23",
	NULL, "gun_usas", "gun_deagle", "gun_ak47", "gun_fiveseven", "gun_aug", NULL, "gun_skorpion", "gun_m82", "gun_mp7",
	"gun_spas12", "gun_colts", "gun_glock20", "gun_ump45", NULL, "blade_combatknife", "gun_mossberg", "gun_m16", "gun_ruger", NULL,
	NULL, "gun_bull", "gun_m60", "gun_sawedoff", "blade_katana", "blade_sealknife", "gun_contender", NULL, NULL,
	"gun_ppsh41", "gun_laserrifle", "gun_mechrocket", "gun_mg42", "gun_smartpistol", "gun_smartsmg", "gun_mininglaser", NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
	NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL};

// The pair TS makes of two of a weapon, 0: none; and the one a pair is made of
static int PairOf(int Weapon)
{
	switch (Weapon)
	{
	case 9: return 10;	// MK23
	case 3: return 16;	// Mini-Uzi
	case 14: return 30; // Five-seveN
	case 17: return 37; // Skorpion
	}
	return 0;
}
static int OneOf(int Pair)
{
	switch (Pair)
	{
	case 10: return 9;
	case 16: return 3;
	case 30: return 14;
	case 37: return 17;
	}
	return 0;
}

// The Berettas are a pair that is one item: TS gives them as one and one more, and holds both kinds then. The one, 0: no such pair
static int PartOf(int Weapon) { return Weapon == 8 ? 2 : 0; }
static unsigned long long Bits(int Weapon) { return (1ull << Weapon) | (PartOf(Weapon) ? 1ull << PartOf(Weapon) : 0); }

// What TS mounts on a weapon by itself (reTS's ts_weapon_info.cpp kAttachBuiltin, and H9's laser rifle): it reports them among the
// weapon's attachments, but they are never the item's (inventory.h MSSTATE_ATTACH)
int MSEquip_Builtin(int Weapon)
{
	switch (Weapon)
	{
	case 6:  // MP5SD
	case 28: // Ruger
		return 1;
	case 15: // AUG
	case 18: // Barrett M82
	case 40: // laser rifle
		return 8;
	}
	return 0;
}
// Of what TS reports mounted on a weapon (a pair's number too), the item's bits
static int ItemAttach(int Weapon, int TSAttach)
{
	return TSAttach & MSSTATE_ATTACH & ~(MSEquip_Builtin(Weapon) | MSEquip_Builtin(OneOf(Weapon)));
}

// Each TS weapon's view model (reTS's ts_weapon_info.cpp), the name after models/: what tells which one is in hand
static const char *s_ViewModel[TSW_COUNT] = {
	"v_melee", "v_glock18", "v_beretta", "v_uzi", "v_m3", "v_m4", "v_mp5sd", "v_mp5k", "v_berettas", "v_mk23",
	"v_mk23_akimbo", "v_usas", "v_desert", "v_ak47", "v_fnh", "v_aug", "v_uzi_akimbo", "v_skorpion", "v_m82", "v_pdw",
	"v_spas12", "v_gold", "v_glock22", "v_ump", "v_m61", "v_knife", "v_mossberg", "v_m16", "v_ruger", "v_knife",
	"v_fnh_akimbo", "v_bull", "v_m60", "v_sawedoff", "v_katana", "v_sealknife", "v_contender", "v_skorpion_ak", "",
	"h9/v_ppsh41", "h9/v_laserrifle", "h9/v_mechrocket", "h9/v_mg42", "h9/v_smartpistol", "h9/v_smartsmg", "h9/v_mininglaser", "h9/v_flashlight",
	"h9/v_sapperstorch", "h9/v_buildkit", "h9/v_medpack", "h9/v_sentrykit", "h9/v_satchel", "", "h9/v_teleporter", "h9/v_halcyon",
	"h9/v_ripsaw", "h9/v_kestrel", "h9/v_jackal", "h9/v_monsoon", "h9/v_mauler", "h9/v_meridian", "h9/v_vulture", "h9/v_warden", "h9/v_breaker"}; // 52: EntMod's phaser is not under models/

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
	unsigned NameSig;			 // MSSlots op 4 (NameThink): what was last sent (0: nothing yet), and when
	float NameAt;
	int KnockWeapon; // the equipped weapon that was knocked out of the hands (0: none), until when it stays away
	float KnockUntil;
	edict_t *pKnockGun; // on the ground, and its object (the edict may be another thing's by then)
	void *pKnockPrivate;
	int KnockClip; // a fed gun's rounds in it, and of which ammo
	char KnockAmmo[64];
	unsigned long long Bound; // a roleplay map: the TS weapons that are the gear's, a bit for each
	unsigned Calibers;		  // and the calibers whose spare rounds this life has had
	float NextAdopt;		  // a weapon of TS's own is looked for again then
	// Wear
	int ShotWeapon, ShotClip; // the gun in hand and its clip at the last look
	int BladeHits, BladeCell; // hits on monsters since then, and with which cell
	int Blows;				  // and the blows the armour took
	float HitScale;			  // as the game library was told, 0: not yet
	// Attachments: what was mounted on a weapon as it left the hands, for its items (one, or the two of a pair), written into them at the next
	// KeepThink: a take may run inside an inventory change of Apollo RP's, where the item's key must not turn
	struct
	{
		int n, Cell[2];
		const msitemkind_t *pKind[2];
		unsigned Roll[2], Had[2]; // the cell's roll and mounted bits then: it is still that item
		int Attach;
	} Keep[4];
	int Keeps;
};
static cvar_t s_WearCvar = {"msscript_wear", "100", FCVAR_SERVER | FCVAR_UNLOGGED}; // full clips a gun fires from new to broken; 0: nothing wears
static cvar_t s_FoundCvar = {"msscript_found_wear", "3 12", FCVAR_SERVER | FCVAR_UNLOGGED}; // how worn a weapon off the ground is, from and to (0 as new, 15 broken)
static cvar_t s_KitGuns = {"msscript_kit_guns", "0", FCVAR_SERVER | FCVAR_UNLOGGED}; // 1: a new character's kit has its guns too (classes.cpp); 0: what is no gun, the knife
#define WEAR_HITS 6.0f	 // a blade's hits for each of those clips
#define WEAR_BLOWS 3.0f // the blows an armour takes for each
#define WEAR_CLIP 10	 // a smaller clip wears a gun as one of so many rounds
#define KNOCK_AWAY 8.0f
static equipstate_t s_State[MAXPLAYERS + 1];
// the Bound of a player who left, until the next one is in that place: ARP_H9Guns may ask for it after MSEquip_Left
static unsigned long long s_LeftBound[MAXPLAYERS + 1];
static float s_NextThink;
// What is equipped as last saved (MSInv_EquipSig), and of which character: a change is saved once it has stood EQUIP_SAVE_AFTER seconds, so that a
// map change, a rejoin or a restart finds it equipped (the character's own saves come every two minutes, Apollo RP's, which carry a central
// character's adventure part, every 30 s)
#define EQUIP_SAVE_AFTER 2.0f
struct equipsave_t
{
	bool Known;
	msstring Char, Sig;
	float ChangedAt; // 0: what is equipped is what was saved
};
static equipsave_t s_Saved[MAXPLAYERS + 1];
static bool s_KeepRoom = true; // msscript_equip room 0 turns KeepRoom off, to see TS's weight limit at work (a test)

#define TS_ROOM 81 // TS's free slots with nothing carried (reTS ts_gun.cpp TSPlayerFreeSlots)

// An adv_ map (or survival), where the four slots rule the TS weapons. Not Apollo RP's maps: its plugin gives weapons
static bool SlotsRule()
{
	return MSHost_Mode() == MSMODE_ADVENTURE || MSHost_Mode() == MSMODE_SURVIVAL;
}

static int SlotOfWeapon(CBasePlayer *pPlayer, int Weapon);
// A roleplay map, and the character's gear is in Apollo RP's inventory: what is equipped is held beside TS's own weapons
static bool GearRule(CBasePlayer *pPlayer) { return MSHost_Mode() == MSMODE_RP && pPlayer->m_GearLinked; }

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
	if (idx < 1 || idx > gpGlobals->maxClients || idx > MAXPLAYERS)
		return NULL;
	CBaseEntity *pEnt = MSHost_Entity(idx);
	return (pEnt && pEnt->IsPlayer()) ? (CBasePlayer *)pEnt : NULL;
}

static equipstate_t *State(CBasePlayer *pPlayer)
{
	int idx = pPlayer->entindex();
	return idx >= 1 && idx <= MAXPLAYERS ? &s_State[idx] : NULL;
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
// What is mounted on a slot's gun, TS's bits
static int SlotAttach(CBasePlayer *pPlayer, int Slot)
{
	const msitemkind_t *pKind = SlotKind(pPlayer, Slot);
	return pKind && pKind->TSWeapon > 0 ? (int)(MSInv_State(pPlayer, pPlayer->m_SlotCell[Slot]) & MSSTATE_ATTACH) : 0;
}
// A gun's cell gets these mounted bits: Apollo RP's item turns into the one with that state (MSGear_Turn); the adventure's own cell
// is changed in place, and its window follows (invwindow.cpp). False: nothing changed
static bool SetCellAttach(CBasePlayer *pPlayer, int Cell, int Attach)
{
	const msitemkind_t *pKind = CellKind(pPlayer, Cell);
	if (!pKind || pKind->TSWeapon <= 0 || pPlayer->m_Inventory[Cell].Count != 1)
		return false;
	unsigned State = MSInv_State(pPlayer, Cell), Now = (State & ~(unsigned)MSSTATE_ATTACH) | ((unsigned)Attach & MSSTATE_ATTACH);
	if (Now == State)
		return false;
	if (pPlayer->m_GearLinked)
		return MSGear_Turn(pPlayer, Cell, Now);
	pPlayer->m_Inventory[Cell].State = Now;
	return true;
}
// What TS has mounted on a weapon (Attach, the item's bits) into the cells of its items: one, or the two of a pair. TS holds a pair as
// one weapon with what either gun had mounted: what was put on it since goes onto both items, what was taken off leaves both, and what
// only one of them had stays so
static void KeepAttach(CBasePlayer *pPlayer, const int *pCells, int nCells, int Attach)
{
	int Had = 0;
	for (int i = 0; i < nCells; i++)
		Had |= (int)(MSInv_State(pPlayer, pCells[i]) & MSSTATE_ATTACH);
	int On = Attach & ~Had, Off = Had & ~Attach;
	for (int i = 0; i < nCells && (On || Off); i++)
		SetCellAttach(pPlayer, pCells[i], (((int)(MSInv_State(pPlayer, pCells[i]) & MSSTATE_ATTACH)) | On) & ~Off);
}
// A cell's item as named to the player: "Fine AK47"
static msstring CellName(CBasePlayer *pPlayer, int Cell)
{
	return MSRoll_Name(CellKind(pPlayer, Cell), MSInv_Roll(pPlayer, Cell));
}
// An armour's protection, 0 to 0.9: the script's, by the roll's rating and protection stat, and by its wear
static float ArmourProtection(const msitemkind_t *pKind, unsigned Roll, unsigned State)
{
	if (!pKind || pKind->Type != MSITEM_ARMOR)
		return 0;
	float p = pKind->Protection / 100.0f * MSRoll_Scale(pKind, Roll) * (1 + MSRoll_Stat(pKind, Roll, MSRSTAT_PROTECTION)) * MSState_Factor(State);
	return max(0.0f, min(p, 0.9f));
}

// The TS weapon a Classic weapon is held as: its id, TSW_KUNGFU for the fists, -1 when TS has nothing like it
static int StandIn(const msitemkind_t *pKind)
{
	if (!pKind || pKind->Type != MSITEM_WEAPON)
		return -1;
	if (pKind->TSWeapon > 0)
		return pKind->TSWeapon < TSW_COUNT ? pKind->TSWeapon : -1;
	if (pKind->Blade > 0)
		return pKind->Blade < TSW_COUNT ? pKind->Blade : -1;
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

// A gun fed from carried ammo; a primary-slot gun, or one naming no ammo, never runs dry. On a roleplay map none is: the rounds
// are Apollo RP's there
static bool Fed(const msitemkind_t *pKind)
{
	return pKind && pKind->TSWeapon > 0 && pKind->Ammo.len() && MSItem_Slot(pKind) != MSSLOT_PRIMARY && MSHost_Mode() != MSMODE_RP;
}

static const char *SlotName(int Slot)
{
	static const char *Names[MSSLOTS_KEYED] = {"primary", "special", "heavy", "melee"};
	return Slot >= 0 && Slot < MSSLOTS_KEYED ? Names[Slot] : Slot >= 0 && Slot < MSSLOTS ? "extra" : "no";
}

// The item a TS weapon is as gear, NULL: none
const char *MSEquip_ItemOf(int Weapon)
{
	return Weapon > 0 && Weapon < TSW_COUNT ? s_GearItem[Weapon] : NULL;
}
// A weapon of that kind in the hands or at the belt that is no item of the inventory: TS's own
bool MSEquip_HoldsOwn(CBasePlayer *pPlayer, int Weapon)
{
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	int idx = pPlayer->entindex();
	if (MSHost_Mode() != MSMODE_RP || !pReTS || Weapon <= 0 || Weapon >= TSW_COUNT || idx < 1 || idx > MAXPLAYERS)
		return false;
	for (int w = Weapon; w; w = PartOf(w))
		if (pReTS->GetWeaponOwned(pPlayer->edict(), w) && !((s_State[idx].Bound >> w) & 1))
			return true;
	return false;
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
	int Attach = Slot >= 0 ? SlotAttach(pPlayer, Slot) : 0;
	for (int i = PartOf(Weapon) ? 2 : 1; i > 0; i--)
	{
		edict_t *pGround = CREATE_NAMED_ENTITY(ALLOC_STRING("ts_groundweapon"));
		if (FNullEnt(pGround) || !pGround->pvPrivateData)
			return false;
		KeyValue(pGround, "tsweaponid", UTIL_VarArgs("%d", Weapon));
		KeyValue(pGround, "wduration", "0");
		KeyValue(pGround, "wextraclip", "0");
		pGround->v.spawnflags = Attach;
		pGround->v.origin = pPlayer->pev->origin;
		KeepRoom(pPlayer); // TS's weight limit would refuse it otherwise
		gpGamedllFuncs->dllapi_table->pfnSpawn(pGround);
		gpGamedllFuncs->dllapi_table->pfnUse(pGround, pPlayer->edict());
		REMOVE_ENTITY(pGround);
	}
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
	if (!pReTS || !pReTS->GetAmmoReserve || !pReTS->SetAmmoReserve || Caliber <= 0 || !pKind || !St || Slot < 0 || Slot >= MSSLOTS || MSHost_Mode() == MSMODE_RP)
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

static void Bind(CBasePlayer *pPlayer, equipstate_t &St, unsigned long long Weapons)
{
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	if (St.Bound == Weapons || !pReTS || pReTS->version < 10)
		return;
	St.Bound = Weapons;
	pReTS->BindWeapons(pPlayer->edict(), (unsigned)(Weapons & 0xFFFFFFFF), (unsigned)(Weapons >> 32));
}

static bool IsBound(equipstate_t &St, int Weapon) { return Weapon > 0 && Weapon < TSW_COUNT && ((St.Bound >> Weapon) & 1); }

// A roleplay map: the weapon of a slot into the hands, bound and loaded; the second of two that make a pair makes the pair.
// False: the game refused it (the weight, h9_customweapons 0)
static bool GiveGear(CBasePlayer *pPlayer, equipstate_t &St, int Slot, int Weapon)
{
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	edict_t *pEdict = pPlayer->edict();
	int Pair = PairOf(Weapon), Other = -1, Caliber = CaliberOf(Weapon);
	for (int s = 0; Pair && IsBound(St, Weapon) && s < MSSLOTS; s++)
		if (s != Slot && St.Given[s] && StandIn(SlotKind(pPlayer, s)) == Weapon)
			Other = s;
	int Held = Other >= 0 ? Pair : Weapon;
	int Rounds = Caliber > 0 ? max(0, pReTS->GetAmmoReserve(pEdict, Caliber)) : 0;
	if (Other >= 0)
	{
		Rounds += max(0, pReTS->GetWeaponClip(pEdict, Weapon));
		Bind(pPlayer, St, St.Bound & ~(1ull << Weapon)); // a bound one takes no second
	}
	bool Got = GiveTSWeapon(pPlayer, Weapon, Slot) && Owns(pPlayer, Held, Slot);
	if (!Got)
	{
		St.Given[Slot] = false;
		int Was[RETS_WS_COUNT];
		if (PartOf(Weapon) && !IsBound(St, PartOf(Weapon)))
			pReTS->TakeWeapon(pEdict, PartOf(Weapon), Was); // the first of the two may have come
		if (Other >= 0)
			Bind(pPlayer, St, St.Bound | (1ull << Weapon));
		return false;
	}
	if (Caliber > 0)
	{
		St.ClipSize[Slot] = Other >= 0 ? St.ClipSize[Other] : max(0, pReTS->GetWeaponClip(pEdict, Weapon));
		int Full = St.ClipSize[Slot] * (Other >= 0 ? 2 : 1), Cap = pReTS->GetAmmoMaxCarry(Caliber);
		if (!((St.Calibers >> Caliber) & 1))
		{
			St.Calibers |= 1u << Caliber;
			Rounds = Full + Cap;
		}
		int Clip = min(Full, Rounds), Rest = Rounds - Clip;
		pReTS->SetWeaponClip(pEdict, Held, Clip);
		pReTS->SetAmmoReserve(pEdict, Caliber, min(Rest, Cap));
	}
	Bind(pPlayer, St, St.Bound | Bits(Weapon) | (1ull << Held));
	return true;
}

// A weapon left the hands with these mounted bits (the item's): the cells of its items, as they are now, for KeepThink
static void PendAttach(CBasePlayer *pPlayer, equipstate_t &St, const int *pCells, int nCells, int Attach)
{
	int Had = 0;
	for (int i = 0; i < nCells; i++)
		Had |= (int)(MSInv_State(pPlayer, pCells[i]) & MSSTATE_ATTACH);
	if (nCells < 1 || Had == Attach || St.Keeps >= (int)(sizeof(St.Keep) / sizeof(St.Keep[0])))
		return;
	auto &K = St.Keep[St.Keeps];
	K.n = 0;
	K.Attach = Attach;
	for (int i = 0; i < nCells && K.n < 2; i++)
	{
		const msitemkind_t *pKind = CellKind(pPlayer, pCells[i]);
		if (!pKind || pKind->TSWeapon <= 0)
			continue;
		K.Cell[K.n] = pCells[i];
		K.pKind[K.n] = pKind;
		K.Roll[K.n] = MSInv_Roll(pPlayer, pCells[i]);
		K.Had[K.n] = MSInv_State(pPlayer, pCells[i]) & MSSTATE_ATTACH;
		K.n++;
	}
	if (K.n)
		St.Keeps++;
}
// What PendAttach kept, into the items that are still in those cells with those bits
static void KeepThink(CBasePlayer *pPlayer, equipstate_t &St)
{
	for (int k = 0; k < St.Keeps; k++)
	{
		const auto &K = St.Keep[k];
		int Cells[2], n = 0;
		for (int i = 0; i < K.n; i++)
			if (CellKind(pPlayer, K.Cell[i]) == K.pKind[i] && MSInv_Roll(pPlayer, K.Cell[i]) == K.Roll[i] &&
				(MSInv_State(pPlayer, K.Cell[i]) & MSSTATE_ATTACH) == K.Had[i])
				Cells[n++] = K.Cell[i];
		KeepAttach(pPlayer, Cells, n, K.Attach);
	}
	St.Keeps = 0;
}

// And out of them: of a pair both go, and GearThink gives the one that is still equipped again. Cell: the item's, when the slot
// no longer names it (-1: the slot's). What was mounted on it is kept for its items
static void TakeGear(CBasePlayer *pPlayer, equipstate_t &St, int Weapon, int Slot, int Cell = -1)
{
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	edict_t *pEdict = pPlayer->edict();
	int Pair = PairOf(Weapon), Held = IsBound(St, Pair) ? Pair : Weapon, Caliber = CaliberOf(Weapon);
	if (!IsBound(St, Weapon) && Held == Weapon)
		return; // another weapon of that kind is the player's own
	int Rounds = 0;
	if (Caliber > 0)
		Rounds = max(0, pReTS->GetAmmoReserve(pEdict, Caliber)) + (Owns(pPlayer, Held, Slot) ? max(0, pReTS->GetWeaponClip(pEdict, Held)) : 0);
	int Cells[2], nCells = 0, Own = Cell >= 0 ? Cell : (Slot >= 0 && Slot < MSSLOTS ? pPlayer->m_SlotCell[Slot] : -1);
	if (Own >= 0)
		Cells[nCells++] = Own;
	for (int s = 0; Held != Weapon && s < MSSLOTS && nCells < 2; s++)
		if (s != Slot && pPlayer->m_SlotCell[s] != Own && pPlayer->m_SlotCell[s] >= 0 && StandIn(SlotKind(pPlayer, s)) == Weapon)
			Cells[nCells++] = pPlayer->m_SlotCell[s];
	Bind(pPlayer, St, St.Bound & ~(Bits(Weapon) | (1ull << Held)));
	int Was[RETS_WS_COUNT] = {};
	if (pReTS->TakeWeapon(pEdict, Held, Was) > 0)
		PendAttach(pPlayer, St, Cells, nCells, ItemAttach(Held, Was[RETS_WS_ATTACH]));
	if (Caliber > 0)
		pReTS->SetAmmoReserve(pEdict, Caliber, min(Rounds, pReTS->GetAmmoMaxCarry(Caliber))); // what was in it, and what went with it
	for (int s = 0; s < MSSLOTS; s++)
		if (s == Slot || (Held != Weapon && StandIn(SlotKind(pPlayer, s)) == Weapon))
			St.Given[s] = false, St.Caliber[s] = 0;
}

// A TS weapon out of the player's arsenal, with nothing on the ground. A fed gun of the character's (pKind) first gives the
// rounds in its clip back to the ammo carried; on the slots' own maps the reserve is emptied either way. With an older game
// library it is the client's drop_<id> (TS's weapon bar right click), which TS answers by throwing it as a WorldGun;
// MSEquip_Think takes that off the ground. Cell: the item's, when the slot no longer names it; what was mounted on the weapon is kept
// for it (PendAttach)
static void TakeTSWeapon(CBasePlayer *pPlayer, int Weapon, int Slot = -1, const msitemkind_t *pKind = NULL, int Cell = -1)
{
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	bool Takes = pReTS && pReTS->version >= 9 && pReTS->TakeWeapon;
	if (Weapon <= TSW_KUNGFU || (!Takes && (pPlayer->pev->flags & FL_FAKECLIENT)))
		return;
	equipstate_t *St = State(pPlayer);
	int Caliber = CaliberOf(Weapon);
	if (MSHost_Mode() == MSMODE_RP)
	{
		if (Takes && St)
			TakeGear(pPlayer, *St, Weapon, Slot, Cell);
		return;
	}
	if (Cell < 0 && Slot >= 0 && Slot < MSSLOTS)
		Cell = pPlayer->m_SlotCell[Slot];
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
	int Was[RETS_WS_COUNT] = {};
	bool Taken = Takes && pReTS->TakeWeapon(pPlayer->edict(), Weapon, Was) > 0;
	if (Taken && St && Cell >= 0)
		PendAttach(pPlayer, *St, &Cell, 1, ItemAttach(Weapon, Was[RETS_WS_ATTACH]));
	if (!Taken && !(pPlayer->pev->flags & FL_FAKECLIENT))
	{
		if (St && Weapon < TSW_COUNT)
			St->DropOk[Weapon] = gpGlobals->time + 3.0f; // MSEquip_Command lets this one through
		CLIENT_COMMAND(pPlayer->edict(), UTIL_VarArgs("drop_%d\n", Weapon));
	}
	if (St)
	{
		St->NextTake = gpGlobals->time + (Taken ? 0.25f : 2.0f);
		if (Slot >= 0 && Slot < MSSLOTS)
			St->Given[Slot] = false, St->Caliber[Slot] = 0;
	}
}

// The weapon in hand is knocked away (knockaway.cpp): the gun on the ground, NULL when the player keeps it. On the maps
// where the slots rule it is kept from being handed straight back
edict_t *MSEquip_KnockAway(CBasePlayer *pPlayer)
{
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	equipstate_t *St = State(pPlayer);
	if (!pReTS || pReTS->version < 8 || !pReTS->KnockWeapon || !St || St->KnockWeapon)
		return NULL;
	edict_t *pEdict = pPlayer->edict();
	int Weapon = pReTS->GetActiveWeapon(pEdict);
	if (Weapon <= TSW_KUNGFU || Weapon >= TSW_COUNT || Weapon == TSW_FLAG)
		return NULL;
	if ((St->Bound >> Weapon) & 1)
		return NULL; // the gear on a roleplay map: the item stays with its owner
	int Slot = -1;
	for (int s = 0; SlotsRule() && s < MSSLOTS; s++)
		if (StandIn(SlotKind(pPlayer, s)) == Weapon)
			Slot = s;
	const msitemkind_t *pKind = Slot >= 0 ? SlotKind(pPlayer, Slot) : NULL;
	if (pKind)
		FeedGun(pPlayer, Slot, Weapon, pKind); // a reload since the last look
	int Clip = pReTS->GetWeaponClip(pEdict, Weapon);
	edict_t *pGun = pReTS->KnockWeapon(pEdict);
	if (FNullEnt(pGun))
		return NULL;
	if (pKind && !Owns(pPlayer, Weapon, Slot))
	{
		St->KnockWeapon = Weapon;
		St->KnockUntil = gpGlobals->time + KNOCK_AWAY;
		St->pKnockGun = pGun;
		St->pKnockPrivate = pGun->pvPrivateData;
		St->KnockClip = Fed(pKind) ? max(Clip, 0) : 0;
		strncpy(St->KnockAmmo, Fed(pKind) ? Str(pKind->Ammo) : "", sizeof(St->KnockAmmo) - 1);
		St->KnockAmmo[sizeof(St->KnockAmmo) - 1] = 0;
		St->Given[Slot] = false;
	}
	return pGun;
}

static bool KnockedGun(equipstate_t &St, edict_t *pGun)
{
	return St.KnockWeapon && pGun && pGun == St.pKnockGun && !pGun->free && pGun->pvPrivateData == St.pKnockPrivate;
}

// The knocked away weapon's time on the ground: over when its owner has it again, or after KNOCK_AWAY
static void KnockThink(CBasePlayer *pPlayer, equipstate_t &St, bool Living)
{
	if (!St.KnockWeapon)
		return;
	bool Back = Living && Owns(pPlayer, St.KnockWeapon, -1);
	if (!Back && Living && gpGlobals->time < St.KnockUntil)
		return;
	if (KnockedGun(St, St.pKnockGun))
		St.pKnockGun->v.flags |= FL_KILLME;
	if (!Back && St.KnockClip > 0 && St.KnockAmmo[0])
		MSInv_Give(pPlayer, St.KnockAmmo, St.KnockClip);
	St.KnockWeapon = 0;
	St.pKnockGun = NULL;
}

// The TS weapon in hand as the game itself says it, also while a zoom hides the view model; -1: it cannot say (no reTS)
static int InHand(CBasePlayer *pPlayer)
{
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	return pReTS && pReTS->version >= 7 && pReTS->GetActiveWeapon ? pReTS->GetActiveWeapon(pPlayer->edict()) : -1;
}

// The skill of a TS gun that is in hand without being an equipped item (Apollo RP's, one picked up), by its id; -1: no gun
static int SkillOfWeapon(int Weapon)
{
	enum { N = -1, S = SKILL_SIDEARMS, P = SKILL_PRIMARIES, X = SKILL_SPECIALS, H = SKILL_HEAVY, E = SKILL_ENERGY };
	static const int Skills[] = {
		/* 0*/ N, S, S, P, X, P, P, P, S, S,
		/*10*/ S, X, S, P, S, P, P, P, X, P,
		/*20*/ X, S, S, P, N, N, X, P, S, N,
		/*30*/ S, S, H, X, N, N, S, P, N, P,
		/*40*/ E, H, H};
	return Weapon >= 0 && Weapon < (int)(sizeof(Skills) / sizeof(Skills[0])) ? Skills[Weapon] : -1;
}

// The slot whose TS weapon is in hand (-1: the fists, or a weapon that is no slot's). Where the game cannot say it, by the
// view model TS gave the player; a high zoom hides that, and a bullet then is the first equipped gun's
static int ActiveSlot(CBasePlayer *pPlayer, int bitsDamageType = 0)
{
	int Weapon = InHand(pPlayer);
	if (Weapon >= 0)
		return SlotOfWeapon(pPlayer, Weapon);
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

// A roleplay map: the slot a use of this cell is about: the one it is in; the one with another of its kind, unless the two make a
// pair; its own or an extra one that is free; its own
static int GearSlot(CBasePlayer *pPlayer, int Cell, const msitemkind_t *pKind)
{
	int Slot = MSInv_SlotOf(pPlayer, Cell), Weapon = StandIn(pKind), Same = -1, Count = 0;
	if (Slot >= 0)
		return Slot;
	for (int s = MSSLOTS - 1; s >= 0; s--)
		if (StandIn(SlotKind(pPlayer, s)) == Weapon)
			Same = s, Count++;
	int Free = MSInv_FreeSlot(pPlayer, pKind);
	if (Count && (Count > 1 || !PairOf(Weapon) || Free < 0))
		return Same;
	return Free >= 0 ? Free : MSItem_Slot(pKind);
}

// A roleplay map: the adventure's ammunition, used: as many of the rounds as the gun in hand that fires them takes, into its spares
static bool LoadSpare(CBasePlayer *pPlayer, int Cell, const msitemkind_t *pAmmo, msstring &Said)
{
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	const msitemkind_t *pGun = SlotKind(pPlayer, ActiveSlot(pPlayer));
	int Caliber = CaliberOf(StandIn(pGun));
	const char *pszFires = pGun && Str(pGun->Ammo)[0] ? Str(pGun->Ammo) : "ammo_primary";
	if (!pReTS || !Alive(pPlayer) || Caliber <= 0 || stricmp(pszFires, Str(pAmmo->Script)))
	{
		Said = msstring("Take out a weapon that fires ") + Str(pAmmo->Name) + " first.";
		return false;
	}
	int Now = max(0, pReTS->GetAmmoReserve(pPlayer->edict(), Caliber)), n = min(pPlayer->m_Inventory[Cell].Count, pReTS->GetAmmoMaxCarry(Caliber) - Now);
	if (n <= 0)
	{
		Said = "You carry all the rounds you can for it.";
		return false;
	}
	pReTS->SetAmmoReserve(pPlayer->edict(), Caliber, Now + n);
	MSInv_TakeCell(pPlayer, Cell, n);
	Said = UTIL_VarArgs("You load up: %d rounds.", n);
	return true;
}

// An adventure map: a box of Apollo RP's ammunition, two clips for the gun in hand
bool MSEquip_Box(CBasePlayer *pPlayer, msstring &Said)
{
	int Slot = ActiveSlot(pPlayer);
	const msitemkind_t *pGun = SlotKind(pPlayer, Slot);
	if (!Fed(pGun))
	{
		Said = pGun && CaliberOf(StandIn(pGun)) > 0 ? msstring("The ") + Str(pGun->Name) + " never runs dry here." : msstring("You hold no gun that needs it.");
		return false;
	}
	int n = MSInv_Give(pPlayer, Str(pGun->Ammo), 2 * max(State(pPlayer)->ClipSize[Slot], 1));
	const msitemkind_t *pAmmo = MSItem_Kind(Str(pGun->Ammo));
	Said = n > 0 && pAmmo ? msstring(UTIL_VarArgs("%d rounds of ", n)) + Str(pAmmo->Name) + "." : msstring("Your inventory is full.");
	return n > 0;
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
		bool Gear = GearRule(pPlayer);
		if (Gear)
			Slot = GearSlot(pPlayer, Cell, pKind);
		if (MSGear_Bound(pPlayer) && Next > TSW_KUNGFU)
		{
			Said = "Your hands are not free.";
			return false;
		}
		const msitemkind_t *pOld = SlotKind(pPlayer, Slot);
		int Now = StandIn(pOld);
		if (MSHost_Mode() == MSMODE_RP && pPlayer->m_SlotCell[Slot] != Cell && Next > TSW_KUNGFU)
		{
			const rets_interface_t *pReTS = MSPlugin_ReTS();
			if (!Gear || !pReTS || pReTS->version < 10)
				Said = "Weapons of the adventure are not used here.";
			else if (!Alive(pPlayer))
				Said = "Not while dead.";
			else if (MSEquip_HoldsOwn(pPlayer, Next))
				Said = msstring("You hold a weapon like the ") + k->Name + " already. Store that one first.";
			for (int s = 0; s < MSSLOTS && !Said.len(); s++)
			{
				int Other = s == Slot ? 0 : StandIn(SlotKind(pPlayer, s));
				if (Other > TSW_KUNGFU && (PartOf(Other) == Next || PartOf(Next) == Other))
					Said = msstring("Put the ") + CellName(pPlayer, pPlayer->m_SlotCell[s]) + " away first.";
			}
			if (Said.len())
				return false;
		}
		if (pPlayer->m_SlotCell[Slot] == Cell)
		{
			pPlayer->m_SlotCell[Slot] = -1;
			TakeTSWeapon(pPlayer, Now, Slot, pOld, Cell);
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
		equipstate_t *St = State(pPlayer);
		if (Now != Next || SlotAttach(pPlayer, Slot) != (pKind->TSWeapon > 0 ? (int)(MSInv_State(pPlayer, Cell) & MSSTATE_ATTACH) : 0))
		{
			TakeTSWeapon(pPlayer, Now, Slot, pOld);
			pPlayer->m_SlotCell[Slot] = Cell;
			if (Gear && Next > TSW_KUNGFU)
			{
				if (!St || !GiveGear(pPlayer, *St, Slot, Next))
				{
					pPlayer->m_SlotCell[Slot] = -1;
					Said = msstring("You carry too much for the ") + k->Name + ".";
					return false;
				}
			}
			else if (Next > TSW_KUNGFU && Alive(pPlayer))
			{
				GiveWeapon(pPlayer, Slot, Next, pKind);
				Refused = MSPlugin_ReTS() && !Owns(pPlayer, Next, Slot);
			}
		}
		else if (pOld != pKind && CaliberOf(Next) > 0)
			SwapClip(pPlayer, Slot, Next, pOld, pKind); // another gun TS shows as the same one: kept in hand
		pPlayer->m_SlotCell[Slot] = Cell;
		if (Gear)
			Said = msstring("You take out the ") + CellName(pPlayer, Cell) + ".";
		else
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
			Said = msstring("You put on the ") + CellName(pPlayer, Cell) + UTIL_VarArgs(" (%.0f%% protection).", ArmourProtection(pKind, MSInv_Roll(pPlayer, Cell), MSInv_State(pPlayer, Cell)) * 100);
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
	case MSITEM_OTHER:
		if (GearRule(pPlayer) && !strnicmp(Str(pKind->Script), "ammo_", 5))
			return LoadSpare(pPlayer, Cell, pKind, Said);
		// falls through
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
	if (St)
		St->Blows++;
	unsigned Roll = MSInv_Roll(pPlayer, pPlayer->m_WornCell);
	float Through = 1 - ArmourProtection(pKind, Roll, MSInv_State(pPlayer, pPlayer->m_WornCell)); // what gets through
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
		return pPlayer && (bitsDamageType & DMG_BULLET) ? SkillOfWeapon(InHand(pPlayer)) : -1;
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
	flDamage *= MSRoll_Scale(pKind, Roll) * (1 + MSRoll_Stat(pKind, Roll, MSRSTAT_DAMAGE)) * MSState_Factor(MSInv_State(pPlayer, pPlayer->m_SlotCell[Slot]));
	equipstate_t *St = State(pPlayer);
	if (!St)
		return;
	if (!Gun)
		St->BladeHits++, St->BladeCell = pPlayer->m_SlotCell[Slot];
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
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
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
		MSGore_Blast(Where, Burst, 128, 128);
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

typedef int (*bladeon_f)();
typedef void (*bladeweight_f)(edict_t *pPlayer, float flTimes);
static bladeon_f s_pfnBladeOn; // the game library's (reTS dlls/h9_blade.cpp), found by tsgame.cpp; one without the directional katana has none
static bladeweight_f s_pfnBladeWeight;
// The better he is with the weapon in his hand, the lighter a creature's blow is on his guard: 3 % a level of its skill, to a quarter of it
static float GuardShare(CBaseEntity *pEntity)
{
	CBasePlayer *pPlayer = EquipPlayer(pEntity->entindex());
	int Slot = pPlayer ? ActiveSlot(pPlayer) : -1;
	const msitemkind_t *pKind = Slot >= 0 ? SlotKind(pPlayer, Slot) : NULL;
	int Skill = pKind ? GetSkillStatByName(const_cast<msitemkind_t *>(pKind)->Skill) : -1;
	return Skill >= 0 ? max(0.25f, 1.0f - 0.03f * pPlayer->GetSkillStat(Skill)) : 1.0f;
}

void MSEquip_SetBlade(bladeon_f pfnOn, bladeweight_f pfnWeight)
{
	s_pfnBladeOn = pfnOn;
	s_pfnBladeWeight = pfnWeight;
	MSBlade_SetSkill(GuardShare);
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
	{
		MSItemModels_Hold(pEdict, Slot >= 0 ? Str(SlotKind(pPlayer, Slot)->Script) : NULL, Held);
		if (s_pfnBladeWeight)
			s_pfnBladeWeight(pEdict, Held == TSW_KATANA || Held == TSW_SEALKNIFE || Held == TSW_COMBATKNIFE ? SlotKind(pPlayer, Slot)->BladeStamina : 0.0f) /* 0: no item's stand-in */;
	}
	// on a roleplay map only the gear's own blade stays: any other is TS's to throw
	if (!(pEdict->v.button & IN_ATTACK2) || (!SlotsRule() && !(pPlayer && Held > TSW_KUNGFU && ((State(pPlayer)->Bound >> Held) & 1))))
		return;
	if ((Held == TSW_KATANA || Held == TSW_SEALKNIFE || Held == TSW_COMBATKNIFE) && s_pfnBladeOn && s_pfnBladeOn())
		return; // the right button is its guard, and the game throws nothing that is bound (reTS dlls/h9_blade.cpp)
	if (Held == TSW_KATANA || Held == TSW_SEALKNIFE || Held == TSW_COMBATKNIFE)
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
	const char *psz = pInfo ? H9UInfo_Get(pInfo, "_msslots") : "";
	return psz && atoi(psz) >= SLOTS_PROTOCOL;
}

static void SendSlots(CBasePlayer *pPlayer, equipstate_t &St)
{
	edict_t *pEdict = pPlayer->edict();
	if (!SlotsSupported(pEdict))
		return;
	int Id[MSSLOTS_KEYED], Sig = 1;
	for (int s = 0; s < MSSLOTS_KEYED; s++)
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
	for (int s = 0; s < MSSLOTS_KEYED; s++)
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
		CVAR_REGISTER(&s_WearCvar);
		CVAR_REGISTER(&s_FoundCvar);
		CVAR_REGISTER(&s_KitGuns);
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
	if (idx < 1 || idx > MAXPLAYERS)
		return;
	if (s_State[idx].Bound && MSPlugin_ReTS() && MSPlugin_ReTS()->version >= 10)
		MSPlugin_ReTS()->BindWeapons(pEdict, 0, 0);
	if (s_State[idx].HitScale && MSPlugin_ReTS() && MSPlugin_ReTS()->version >= 10)
		MSPlugin_ReTS()->SetHitScale(pEdict, 1);
	s_LeftBound[idx] = s_State[idx].Bound;
	memset(&s_State[idx], 0, sizeof(equipstate_t));
	s_Saved[idx].Known = false;
}

// Four times a second: a character whose equipment changed is saved, by this server and by Apollo RP, once the change has stood a moment
static void SaveThink(CBasePlayer *pPlayer, int idx)
{
	equipsave_t &S = s_Saved[idx];
	if (pPlayer->m_CharacterState != CHARSTATE_LOADED || FBitSet(pPlayer->pev->flags, FL_FAKECLIENT))
	{
		S.Known = false;
		return;
	}
	mscharcentral_t *pCentral = MSChar_Central(pPlayer);
	msstring Char = msstring(pCentral ? pCentral->Token : MSChar_Id(pPlayer)) + UTIL_VarArgs("/%d", pPlayer->m_CharacterNum);
	msstring Sig = MSInv_EquipSig(pPlayer);
	if (!S.Known || !(S.Char == Char.c_str()))
	{
		S.Known = true; // another character: what it came with is what was saved
		S.Char = Char;
		S.Sig = Sig;
		S.ChangedAt = 0;
		return;
	}
	if (!(S.Sig == Sig.c_str()))
	{
		S.Sig = Sig;
		S.ChangedAt = gpGlobals->time;
		return;
	}
	if (S.ChangedAt > 0 && (gpGlobals->time >= S.ChangedAt + EQUIP_SAVE_AFTER || gpGlobals->time < S.ChangedAt))
	{
		S.ChangedAt = 0;
		MSHost_CharacterSave(pPlayer);
		MSGear_SaveNow(pPlayer);
	}
}

// The cell of the gear in the hands, -1: the bare hands, or a weapon that is not the gear's
int MSEquip_HandCell(CBasePlayer *pPlayer)
{
	equipstate_t *St = State(pPlayer);
	int Weapon = InHand(pPlayer), Slot = Weapon > TSW_KUNGFU ? SlotOfWeapon(pPlayer, Weapon) : -1;
	if (!St || Slot < 0 || (!SlotsRule() && !((St->Bound >> Weapon) & 1)))
		return -1;
	return pPlayer->m_SlotCell[Slot];
}

// MSSlots op 4: the name of the item in the hands and the TS weapon it is held as (the Combat Machete as TS's katana), so an H9
// client's weapon box names the item (reTS cl_dll/ms/weaponslots.cpp, ts_ammo.cpp). byte 4, byte the weapon (0: none), the name
// ended by a zero. Sent to a game with _msslots 3 or more, on every map the plugin runs, when it changes and every SLOTS_RESEND s
#define NAME_PROTOCOL 3
static void NameThink(CBasePlayer *pPlayer, equipstate_t &St)
{
	edict_t *pEdict = pPlayer->edict();
	if (!SlotsSupported(pEdict))
		return;
	char *pInfo = g_engfuncs.pfnGetInfoKeyBuffer(pEdict);
	const char *psz = pInfo ? H9UInfo_Get(pInfo, "_msslots") : "";
	if (!psz || atoi(psz) < NAME_PROTOCOL)
		return;
	int Weapon = InHand(pPlayer), Cell = MSEquip_HandCell(pPlayer);
	const msitemkind_t *pKind = Weapon > TSW_KUNGFU && Weapon < 256 && Cell >= 0 ? CellKind(pPlayer, Cell) : NULL;
	const char *pszName = pKind ? Str(pKind->Name) : "";
	if (!pszName[0])
		Weapon = 0;
	unsigned Sig = 2166136261u ^ (unsigned)(Weapon + 1);
	for (const char *c = pszName; *c; c++)
		Sig = (Sig ^ (unsigned char)*c) * 16777619u;
	if (!Sig)
		Sig = 1;
	if (St.NameAt > gpGlobals->time) // a new map's clock
		St.NameAt = 0;
	if (Sig == St.NameSig && gpGlobals->time < St.NameAt + SLOTS_RESEND)
		return;
	char Name[48];
	strncpy(Name, pszName, sizeof(Name) - 1);
	Name[sizeof(Name) - 1] = 0;
	MESSAGE_BEGIN(MSG_ONE, s_MsgSlots, NULL, pEdict);
	WRITE_BYTE(4);
	WRITE_BYTE(Weapon > 0 ? Weapon : 0);
	WRITE_STRING(Name);
	MESSAGE_END();
	St.NameSig = Sig;
	St.NameAt = gpGlobals->time;
}

// sheen.cpp: a TS gun that becomes an item of the inventory when a player picks it up on a roleplay map (AdoptThink's rule): a bot's
// gun of these is rolled
bool MSEquip_Adoptable(int Weapon)
{
	const msitemkind_t *pKind = Weapon > TSW_KUNGFU && Weapon < TSW_COUNT && s_GearItem[Weapon] ? MSItem_Kind(s_GearItem[Weapon]) : NULL;
	return pKind && pKind->Blade <= 0 && CaliberOf(Weapon) > 0 && StandIn(pKind) == Weapon && MSRoll_Rollable(pKind);
}
// MSSlots, which sheen.cpp's messages ride on (op 3)
int MSEquip_SlotsMsg() { return s_MsgSlots; }

// The TS weapons that are the gear's, each with a space before and after. pPlayer is NULL for one who is leaving
msstring MSEquip_GearWeapons(int idx, CBasePlayer *pPlayer)
{
	msstring List = " ";
	if (idx < 1 || idx > MAXPLAYERS)
		return List;
	unsigned long long Bound = s_State[idx].Bound | s_LeftBound[idx];
	for (int w = 1; w < TSW_COUNT; w++)
		if (((Bound >> w) & 1) || (pPlayer && SlotsRule() && SlotOfWeapon(pPlayer, w) >= 0))
			List += UTIL_VarArgs("%d ", w);
	return List;
}

// A roleplay map: every weapon of the gear out of the hands and into the inventory
void MSEquip_PutAway(CBasePlayer *pPlayer)
{
	for (int s = 0; s < MSSLOTS; s++)
		if (const msitemkind_t *pKind = SlotKind(pPlayer, s))
		{
			int Cell = pPlayer->m_SlotCell[s];
			pPlayer->m_SlotCell[s] = -1;
			TakeTSWeapon(pPlayer, StandIn(pKind), s, pKind, Cell);
		}
}

// The slot whose equipped item TS holds as this weapon, -1: none. A pair is the first of its two
static int SlotOfWeapon(CBasePlayer *pPlayer, int Weapon)
{
	for (int s = 0; Weapon > TSW_KUNGFU && s < MSSLOTS; s++)
		if (StandIn(SlotKind(pPlayer, s)) == Weapon)
			return s;
	return OneOf(Weapon) ? SlotOfWeapon(pPlayer, OneOf(Weapon)) : -1;
}

// The weapons and the armour that can be repaired: the one in hand when it is worn, else the most worn one that is equipped
int MSEquip_WornOut(CBasePlayer *pPlayer)
{
	int Worst = MSEquip_HandCell(pPlayer);
	if (Worst >= 0 && MSSTATE_WEAR(MSInv_State(pPlayer, Worst)))
		return Worst;
	Worst = -1;
	for (int e = 0; e <= MSSLOTS; e++)
	{
		int Cell = e < MSSLOTS ? pPlayer->m_SlotCell[e] : pPlayer->m_WornCell;
		unsigned Wear = MSSTATE_WEAR(MSInv_State(pPlayer, Cell));
		if (Wear && (Worst < 0 || Wear > MSSTATE_WEAR(MSInv_State(pPlayer, Worst))))
			Worst = Cell;
	}
	return Worst;
}

// One step of wear by chance: Used of the so many uses that take a thing from new to broken
static void Wear(CBasePlayer *pPlayer, int Cell, float Used, float Life)
{
	const msitemkind_t *pKind = CellKind(pPlayer, Cell);
	unsigned State = MSInv_State(pPlayer, Cell), Was = MSSTATE_WEAR(State);
	if (!pKind || Used <= 0 || Life <= 0 || Was >= MSSTATE_WEAR_MAX || RANDOM_FLOAT(0, 1) >= Used * MSSTATE_WEAR_MAX / Life)
		return;
	if (!MSGear_Turn(pPlayer, Cell, State + (1 << MSSTATE_WEAR_SHIFT)))
		return;
	msstring Name = CellName(pPlayer, Cell);
	int Now = MSState_Condition(State + (1 << MSSTATE_WEAR_SHIFT)), Before = MSState_Condition(State);
	if (Now <= 0)
		MSEventLog_Notice(pPlayer->edict(), MSLOG_UNABLE, UTIL_VarArgs("Your %s is broken: it does half of what it did.\nRepair it with a Repair Kit.", Name.c_str()));
	else if ((Now < 50) != (Before < 50) || (Now < 25) != (Before < 25))
		MSEventLog_Notice(pPlayer->edict(), MSLOG_UNABLE, UTIL_VarArgs("Your %s is wearing out (%d%%).\nRepair it with a Repair Kit.", Name.c_str(), Now));
}

// Four times a second for a living player whose gear is Apollo RP's items: what was used since the last look wears, and the
// game library is told what the weapon in hand is worth against players
static void WearThink(CBasePlayer *pPlayer, equipstate_t &St)
{
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	float Clips = pPlayer->m_GearLinked ? CVAR_GET_FLOAT("msscript_wear") : 0;
	int Weapon = max(InHand(pPlayer), 0), Slot = SlotOfWeapon(pPlayer, Weapon);
	if (MSHost_Mode() == MSMODE_RP && !IsBound(St, Weapon))
		Slot = -1;
	int Clip = pReTS && Slot >= 0 && CaliberOf(Weapon) > 0 ? max(0, pReTS->GetWeaponClip(pPlayer->edict(), Weapon)) : 0;
	if (Clips > 0 && Slot >= 0 && Weapon == St.ShotWeapon && Clip < St.ShotClip)
		Wear(pPlayer, pPlayer->m_SlotCell[Slot], (float)(St.ShotClip - Clip), Clips * max(St.ClipSize[Slot], WEAR_CLIP));
	St.ShotWeapon = Weapon, St.ShotClip = Clip;
	if (Clips > 0 && St.BladeHits)
		Wear(pPlayer, St.BladeCell, (float)St.BladeHits, Clips * WEAR_HITS);
	if (Clips > 0 && St.Blows)
		Wear(pPlayer, pPlayer->m_WornCell, (float)St.Blows, Clips * WEAR_BLOWS);
	St.BladeHits = St.Blows = 0;
	float Scale = Slot >= 0 && pPlayer->m_GearLinked ? MSState_Factor(MSInv_State(pPlayer, pPlayer->m_SlotCell[Slot])) : 1;
	if (Scale != St.HitScale && pReTS && pReTS->version >= 10)
		pReTS->SetHitScale(pPlayer->edict(), St.HitScale = Scale);
}

// Four times a second for a living player: what is mounted on each weapon of the slots that the game holds now goes into its items (the
// /attachment command, h9_attachments, changes the TS weapon alone), once its give has settled, so that the next give mounts the same.
// On a roleplay map only the gear's weapons, on adv_ and survival maps every slot's
static void AttachThink(CBasePlayer *pPlayer, equipstate_t &St)
{
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	bool Gear = MSHost_Mode() == MSMODE_RP;
	if (!pReTS || pReTS->version < 9 || !pReTS->WeaponState || gpGlobals->time < St.NextGive || St.KnockWeapon || (Gear ? !GearRule(pPlayer) : !SlotsRule()))
		return;
	unsigned long long Done = 0;
	for (int s = 0; s < MSSLOTS; s++)
	{
		int Weapon = StandIn(SlotKind(pPlayer, s)), Held = Weapon;
		if (Weapon <= TSW_KUNGFU || !St.Given[s])
			continue;
		if (Gear && PairOf(Weapon) && IsBound(St, PairOf(Weapon)))
			Held = PairOf(Weapon);
		if ((Gear && !IsBound(St, Held)) || ((Done >> Held) & 1))
			continue;
		Done |= 1ull << Held;
		int Was[RETS_WS_COUNT] = {};
		if (!pReTS->WeaponState(pPlayer->edict(), Held, Was))
			continue;
		// the slot's item, and of a pair the other one that makes it
		int Cells[2] = {pPlayer->m_SlotCell[s], -1}, nCells = 1;
		for (int o = s + 1; Held != Weapon && o < MSSLOTS && nCells < 2; o++)
			if (St.Given[o] && StandIn(SlotKind(pPlayer, o)) == Weapon)
				Cells[nCells++] = pPlayer->m_SlotCell[o];
		KeepAttach(pPlayer, Cells, nCells, ItemAttach(Held, Was[RETS_WS_ATTACH]));
	}
}

static void PutAwayLost(CBasePlayer *pPlayer, equipstate_t &St, int Slot, const char *pszWhy)
{
	msstring Name = CellName(pPlayer, pPlayer->m_SlotCell[Slot]);
	pPlayer->m_SlotCell[Slot] = -1;
	St.Given[Slot] = false;
	MSEventLog_Notice(pPlayer->edict(), MSLOG_UNABLE, UTIL_VarArgs("The %s is put away%s", Name.c_str(), pszWhy));
}

// A roleplay map: a gun of TS's own in the arsenal (a dead bot's, off the ground) becomes an item of the inventory, with a chance
// condition. It stays in the hands as it is, with its rounds and what is mounted on it. TS's own pairs and blades stay TS's, and so
// does one that the inventory or the slots have no room for
static void AdoptThink(CBasePlayer *pPlayer, equipstate_t &St)
{
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	edict_t *pEdict = pPlayer->edict();
	if ((gpGlobals->time < St.NextAdopt && St.NextAdopt < gpGlobals->time + 10) || gpGlobals->time < St.NextGive || MSGear_Bound(pPlayer))
		return;
	for (int w = TSW_KUNGFU + 1; w < TSW_COUNT; w++)
	{
		const msitemkind_t *pKind = s_GearItem[w] && !IsBound(St, w) && pReTS->GetWeaponOwned(pEdict, w) ? MSItem_Kind(s_GearItem[w]) : NULL;
		if (!pKind || pKind->Blade > 0 || CaliberOf(w) <= 0 || StandIn(pKind) != w || (w == PartOf(8) && pReTS->GetWeaponOwned(pEdict, 8)))
			continue;
		int Slot = MSInv_FreeSlot(pPlayer, pKind), Was[RETS_WS_COUNT] = {};
		if (Slot < 0 || CaliberClash(pPlayer, Slot, pKind) || !pReTS->WeaponState(pEdict, w, Was))
			continue;
		// the tier and wear a dead bot's gun had in its hands, or new ones by the odds of a found gun (sheen.cpp: msscript_found_tiers,
		// msscript_found_wear, msscript_found_wear_draws)
		int Tier = MSTIER_SOUND, Wear = 0;
		int Drop = MSSheen_Found(pEdict, w, Tier, Wear);
		unsigned State = (unsigned)ItemAttach(w, Was[RETS_WS_ATTACH]) | ((unsigned)Wear << MSSTATE_WEAR_SHIFT);
		int Cell = MSGear_Found(pPlayer, s_GearItem[w], MSRoll_New(pKind, MSRoll_Power(pPlayer), Tier), State);
		if (Cell < 0)
		{
			St.NextAdopt = gpGlobals->time + 3;
			return;
		}
		MSSheen_Taken(Drop);
		pPlayer->m_SlotCell[Slot] = Cell;
		St.Given[Slot] = true;
		St.Caliber[Slot] = 0;
		St.ClipSize[Slot] = max(Was[RETS_WS_CLIP], 1);
		St.Calibers |= 1u << CaliberOf(w); // the rounds it came with are all there are
		Bind(pPlayer, St, St.Bound | Bits(w));
		MSEventLog_Notice(pEdict, MSLOG_UNABLE, UTIL_VarArgs("%s: condition %d%%", CellName(pPlayer, Cell).c_str(), MSState_Condition(State)));
	}
}

// Four times a second on a roleplay map: what the character has equipped is given once a life, bound and fed. The melee item
// comes first and the primary last, which stays in the hands
static void GearThink(CBasePlayer *pPlayer, equipstate_t &St, bool Living)
{
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	if (!pReTS || pReTS->version < 10)
		return;
	static const int Order[MSSLOTS] = {MSSLOT_MELEE, MSSLOTS - 1, MSSLOTS - 2, MSSLOTS - 3, MSSLOTS - 4, MSSLOT_HEAVY, MSSLOT_SPECIAL, MSSLOT_PRIMARY};
	bool Gear = GearRule(pPlayer);
	if (!Living)
		return; // the game has deleted the bound ones; the items are in the body, or come back with the next life
	unsigned long long Now = 0, Seen = 0;
	for (int o = 0; Gear && o < MSSLOTS; o++)
	{
		int s = Order[o];
		const msitemkind_t *pKind = SlotKind(pPlayer, s);
		int Want = StandIn(pKind);
		if (Want <= TSW_KUNGFU)
			continue;
		int Held = Want;
		if ((Seen >> Want) & 1)
		{
			Held = PairOf(Want); // the second of two
			if (!Held || ((Seen >> Held) & 1))
			{
				PutAwayLost(pPlayer, St, s, "");
				continue;
			}
		}
		Seen |= Bits(Held);
		bool Ours = IsBound(St, Held), Has = Owns(pPlayer, Held, s);
		if (Ours && St.Given[s])
		{
			if (Has)
				Now |= Bits(Want) | (1ull << Held);
			else
				PutAwayLost(pPlayer, St, s, "");
			continue;
		}
		if (gpGlobals->time < St.NextGive)
			continue;
		if (MSGear_Bound(pPlayer))
			PutAwayLost(pPlayer, St, s, "");
		else if (Has)
			PutAwayLost(pPlayer, St, s, ": you hold a weapon like it already");
		else
		{
			float Next = St.NextGive;
			bool Got = GiveGear(pPlayer, St, s, Want);
			St.NextGive = Next; // all of them in one go
			if (Got)
				Now |= Bits(Want) | (1ull << Held);
			else
				PutAwayLost(pPlayer, St, s, ": you carry too much");
		}
	}
	// what was the gear's and is equipped no more (another character, or it left the inventory)
	unsigned long long Stale = St.Bound & ~Now;
	if (gpGlobals->time >= St.NextGive || !Gear)
		for (int w = 1; Stale && w < TSW_COUNT; w++)
			if ((Stale >> w) & 1)
				TakeTSWeapon(pPlayer, w);
	Bind(pPlayer, St, Now | (St.Bound & Stale));
	if (Gear)
		AdoptThink(pPlayer, St);
}

// A player's command, before the game (plugin.cpp): TS's own drop of an equipped weapon is refused on adv_ maps; on a roleplay
// map the item is dropped, out of the hands and the inventory in one step. The
// weapon bar's right click sends drop_<id>, the drop key drop (the weapon in hand); either threw the gun, and
// MSEquip_Think gave it straight back. Our own drop_<id> (TakeTSWeapon, through the client) goes through. True: taken
bool MSEquip_Command(edict_t *pEdict)
{
	if (!MSHost_Adventure() || !pEdict)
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
	if (!SlotsRule())
	{
		int Held = StandIn(SlotKind(pPlayer, Slot));
		if (Held <= TSW_KUNGFU || !((St->Bound >> Held) & 1))
			return false; // the player's own
		MSGear_Drop(pPlayer, pPlayer->m_SlotCell[Slot]);
		return true;
	}
	MSEventLog_Notice(pEdict, MSLOG_UNABLE, "Your equipped weapons stay with you.\nOpen the inventory to change them.");
	return true;
}

// An item of a kit that is left out: its guns, with msscript_kit_guns 0
static bool KitLeavesOut(const char *pszKind) { return !CVAR_GET_FLOAT("msscript_kit_guns") && !strnicmp(pszKind, "gun_", 4); }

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
	if (!pPlayer || Class >= MSCLASSES)
		return;
	pPlayer->m_GearFresh = true;
	int Power = MSRoll_Power(pPlayer);
	const char *const *pKit = MSClass_Kit(Class);
	for (int k = 0; pKit[k]; k++)
	{
		const char *pszKind = pKit[k];
		if (KitLeavesOut(pszKind))
			continue;
		int Cell = GiveKitItem(pPlayer, pszKind, Power);
		if (Cell < 0)
		{
			ALERT(at_console, "msscript: %s's kit: %s could not be given (no such item script, or no room)\n", STRING(pPlayer->pev->netname), pszKind);
			continue;
		}
		msstring Said;
		int Slot = MSItem_Slot(MSItem_Kind(pszKind));
		if (MSHost_Mode() == MSMODE_RP && Slot >= 0)
			continue; // carried: in a city nobody starts with weapons in the hands
		if (!MSInv_Equipped(pPlayer, Cell) && !MSEquip_Use(pPlayer, Cell, Said))
			ALERT(at_console, "msscript: %s's kit: %s\n", STRING(pPlayer->pev->netname), Said.c_str());
	}
	MSClass_SetKitDone(pPlayer);
}

// A character made in a city comes to an adventure map with its kit's knife in the bag: whoever has nothing equipped at all, and a
// blade with him, has it in the hand
static void BladeInHand(CBasePlayer *pPlayer)
{
	for (int s = 0; s < MSSLOTS_KEYED; s++)
		if (SlotKind(pPlayer, s))
			return;
	for (int i = 0; i < pPlayer->m_Inventory.size(); i++)
	{
		const msitemkind_t *pKind = CellKind(pPlayer, i);
		if (!pKind || pKind->Type != MSITEM_WEAPON || MSItem_Slot(pKind) < 0 || StandIn(pKind) <= TSW_KUNGFU || CaliberOf(StandIn(pKind)) > 0)
			continue;
		msstring Said;
		MSEquip_Use(pPlayer, i, Said);
		return;
	}
}

// A character made before the kits had a gun for each slot: once (its kit mark, classes.cpp), each empty weapon slot is
// filled, by the best weapon for it already carried, else by its class kit's item for that slot. Nothing it already
// has is given again, and a slot it fills is never filled a second time
void MSEquip_FillKit(CBasePlayer *pPlayer)
{
	int Class = pPlayer ? MSClass_Of(pPlayer) : MSCLASS_NONE;
	if (MSHost_Mode() == MSMODE_RP) // on the next adventure map
		return;
	if (!pPlayer || (Class < 0 && g_MSClassesOn))
		return;
	if (MSClass_KitDone(pPlayer))
	{
		BladeInHand(pPlayer);
		return;
	}
	const char *const *pKit = MSClass_Kit(Class);
	int Power = MSRoll_Power(pPlayer);
	for (int s = 0; s < MSSLOTS_KEYED; s++)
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
			for (int k = 0; pKit[k] && Best < 0; k++)
			{
				const msitemkind_t *pKind = MSItem_Kind(pKit[k]);
				if (pKind && pKind->Type == MSITEM_WEAPON && MSItem_Slot(pKind) == s && !KitLeavesOut(pKit[k]))
					Best = GiveKitItem(pPlayer, pszGiven = pKit[k], Power);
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
	{
		bool Keep = false;
		for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS && !Keep; idx++)
			Keep = KnockedGun(s_State[idx], pGun);
		if (!Keep)
			pGun->v.flags |= FL_KILLME;
	}

	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = EquipPlayer(idx);
		if (!pPlayer)
			continue;
		s_LeftBound[idx] = 0;
		equipstate_t &St = s_State[idx];
		bool Living = Alive(pPlayer);
		if (Living && !St.WasAlive)
		{
			memset(St.Given, 0, sizeof(St.Given));
			St.Calibers = 0;
			St.NextGive = gpGlobals->time + 0.5f; // a new life: TS gives its own first
			if (MSHost_Mode() == MSMODE_RP)
				Bind(pPlayer, St, 0);
		}
		St.WasAlive = Living;
		SaveThink(pPlayer, idx);
		KnockThink(pPlayer, St, Living);
		if (Living)
			KeepThink(pPlayer, St); // before a give: what a weapon had mounted as it left is its item's again
		if (MSHost_Mode() == MSMODE_RP)
			GearThink(pPlayer, St, Living);
		if (!Living)
			continue;
		for (int s = MSSLOT_EXTRA; Slots && s < MSSLOTS; s++)
			pPlayer->m_SlotCell[s] = -1; // a roleplay map's: what does not fit under the keys is carried
		WearThink(pPlayer, St);
		AttachThink(pPlayer, St);
		NameThink(pPlayer, St);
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
			if (PartOf(Want))
				Wanted[PartOf(Want)] = true;
			if (Want == St.KnockWeapon)
				continue; // on the ground
			if (!Owns(pPlayer, Want, s))
				Missing = true;
			else
				FeedGun(pPlayer, s, Want, pKind), St.Refused[s] = 0;
		}
		// What is missing is given in one go, the primary last: TS puts each gun given in hand, and only the last one
		// of a frame is seen, so a new life draws the primary and nothing flickers through the others
		if (Missing && gpGlobals->time >= St.NextGive)
		{
			static const int Order[MSSLOTS_KEYED] = {MSSLOT_MELEE, MSSLOT_HEAVY, MSSLOT_SPECIAL, MSSLOT_PRIMARY};
			bool Retry = false;
			for (int o = 0; o < MSSLOTS_KEYED; o++)
			{
				int s = Order[o];
				const msitemkind_t *pKind = SlotKind(pPlayer, s);
				int Want = StandIn(pKind);
				if (Want <= TSW_KUNGFU || Want == St.KnockWeapon || Owns(pPlayer, Want, s))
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
		if (gpGlobals->time >= St.NextTake && MSPlugin_ReTS() && !(pPlayer->pev->flags & FL_FAKECLIENT))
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
