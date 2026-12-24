// msscript: what a character carries, as the cells of H9's inventory window (HAVOC 9's docs/ARP_INVENTORY.txt). Ours.
// Host-free: the harness and the plugin share it; the window itself is the plugin's (src/plugin/invwindow.cpp).
#pragma once

#define MSINV_CELLS 32 // cells a character has, as Apollo RP's arp_h9_inv_slots ships

// An item as the window shows it: read from its Classic script (items/<Script>.script), not run. Items are not
// made in TS yet; what the window needs is in the script's own lines: name, desc, groupable (the stack: Classic's
// largest group; 1 when the item does not group)
enum msitemtype_e
{
	MSITEM_OTHER,
	MSITEM_WEAPON, // its script names the skill it is used with (MELEE_STAT)
	MSITEM_ARMOR,  // a protection (BARMOR_PROTECTION)
	MSITEM_DRINK,  // what drinking it gives (DRINK_TYPE: givehealth, givemana)
	MSITEM_IMPLANT, // an implant: its script has IMPLANT_SLOT (design/implants.md section 8; src/character/implants.h)
};
struct msitemkind_t
{
	msstring Script; // health_apple
	msstring Name;	 // Apple (Classic's "an|Apple": the part after the bar)
	msstring Desc;
	int Stack;
	int Number;			// the window's item number, 1 and up, in the order kinds were first asked for
	int EquippedNumber; // its "(equipped)" entry's number, once one was asked for (MSItem_EquippedNumber)
	// From the script's constants, by type
	msitemtype_e Type;
	msstring Skill;		 // MELEE_STAT: swordsmanship, smallarms...
	msstring DamageType; // MELEE_DMG_TYPE: slash, blunt, pierce
	float Damage;		 // MELEE_DMG
	float DamageRange;	 // MELEE_DMG_RANGE: a blow adds 0 to this much
	int LevelReq;		 // BASE_LEVEL_REQ: the proficiency under which a blow seldom lands, and weakly
	float Protection;	 // BARMOR_PROTECTION, in percent
	msstring DrinkType;	 // DRINK_TYPE
	float DrinkAmount;	 // DRINK_EFFECTAMT (a $rand's middle) times DRINK_AMOUNT, its gulps
	msstring WorldModel; // MODEL_WORLD: how it looks lying on the ground
	int WorldBody;		 // MODEL_BODY_OFS: which body of that model
	// Ours: a gun is held as the TS weapon its script names (TS_WEAPON, TS's weapon id: 13 the AK47) and fed from the
	// ammo item it names (GUN_AMMO: ammo_primary); its skill is GUN_STAT when the script names one, else its class's
	// (GUN_CLASS primary: Primaries; Primaries too when the class is none of the five)
	int TSWeapon; // -1: not a gun
	float BladeStamina; // BLADE_STAMINA: times what swinging and guarding with it costs, held as the katana; else by MELEE_ENERGY
	int Blade;	  // BLADE_WEAPON: the TS weapon a melee item is held as, 0: the one its skill says (plugin/equip.cpp)
	msstring Ammo;
	msstring GunClass; // GUN_CLASS: sidearm, primary, special, heavy, energy
	// The element its hits deal, as Classic's damage type that monsters' takedmg weighs: a gun's GUN_ELEMENT (pierce:
	// Ballistic, lightning: Shock, fire: Thermal, cold: Cryo), a melee item's from our table (itemmodels.cpp). Empty:
	// the kind of damage TS reports decides (MSItem_HitType)
	msstring Element;
	msstring ArmorLook; // ARMOR_LOOK: worn armour's look (dust, mud, soot...), which each class's table turns into a player model (classes.cpp)
	// Rolled gear (rolls.h): whether its copies are rolled, and what a roll may give them, from ROLL_STATS (up to three
	// of damage, protection, regen; "none": never rolled), ROLL_PERKS (perk ids), ROLL_EXOTIC (a Singular's fixed
	// perk) and ROLL_BASE (the lowest rating a copy has); a kind that names none gets its type's defaults
	bool Rollable;
	int RollStat[3]; // MSRSTAT_*, 0: none
	int RollPerk[16], RollPerks;
	int RollExotic;
	int RollBase;
	msstring Belonging; // BELONGING: the Apollo RP item it is. It goes into the belongings, never into a cell here
	// An implant's (MSITEM_IMPLANT; implants.h): IMPLANT_SLOT as a slot number (MSIMP_SLOT_*, -1: not an implant),
	// IMPLANT_COST, IMPLANT_ACTIVE, IMPLANT_EFFECT, IMPLANT_LOAD (percent of the bar a use adds), IMPLANT_COOLDOWN and
	// IMPLANT_DURATION (seconds)
	int ImplantSlot;
	int ImplantCost;
	bool ImplantActive;
	msstring ImplantEffect;
	float ImplantLoad, ImplantCooldown, ImplantDuration;
};
// Items into the belongings (Apollo RP's inventory) of a player: how many fit, -1 when Apollo RP is not on this map. NULL, or
// a NULL player to ask only whether it is there (plugin/invwindow.cpp)
extern int (*g_pfnMSGiveBelonging)(CBasePlayer *pPlayer, const char *pszItem, int Count);
// One inventory with Apollo RP (plugin/gearshare.cpp; NULL: there is none). Give: how many it took, -1 when the character is
// not joined to it, and the cells are then this code's; the cells are changed by what it says back. Take: told after a cell
// was lowered here
extern int (*g_pfnMSGearGive)(CBasePlayer *pPlayer, const char *pszKind, unsigned Roll, unsigned State, int Count);
extern void (*g_pfnMSGearTake)(CBasePlayer *pPlayer, const char *pszKind, unsigned Roll, unsigned State, int Count);
extern bool g_MSGearOn; // Apollo RP keeps the characters' items on this map: a new character brings no gold of its own
// A cell's State
#define MSSTATE_ATTACH 0x0F		// what is mounted on a gun: silencer 1, laser 2, flashlight 4, scope 8 (TS's bits)
#define MSSTATE_WEAR_SHIFT 4	// how worn it is: 0 as new, 15 broken
#define MSSTATE_WEAR_MAX 15
#define MSSTATE_WEAR(State) (((State) >> MSSTATE_WEAR_SHIFT) & MSSTATE_WEAR_MAX)
// An implant (MSITEM_IMPLANT) has no attachments and never wears: bit 0 says it is installed (implants.h). Apollo RP keeps
// it in the item's key with the rest of the state, so it follows the character between the Hive and the adventure
#define MSSTATE_INSTALLED 0x01
inline bool MSState_Installed(const msitemkind_t *pKind, unsigned State) { return pKind && pKind->Type == MSITEM_IMPLANT && (State & MSSTATE_INSTALLED); }
// Its condition in percent, and what is left of what it does: all of it down to half, then less, half of it when broken
inline int MSState_Condition(unsigned State) { return (MSSTATE_WEAR_MAX - (int)MSSTATE_WEAR(State)) * 100 / MSSTATE_WEAR_MAX; }
inline float MSState_Factor(unsigned State)
{
	float Left = (MSSTATE_WEAR_MAX - (int)MSSTATE_WEAR(State)) / (float)MSSTATE_WEAR_MAX;
	return Left >= 0.5f ? 1.0f : 0.5f + Left;
}
msstring MSState_Text(const msitemkind_t *pKind, unsigned State); // "Condition 80%. Silencer, scope. ", "Installed. ", "" for one as new
unsigned MSInv_State(CBasePlayer *pPlayer, int Cell);
bool MSInv_Installed(CBasePlayer *pPlayer, int Cell); // an installed implant: never dropped, given or sold until it is removed
const msitemkind_t *MSItem_Kind(const char *pszScript); // NULL when there is no such item script
// The kind of damage (Classic's name, which monsters' takedmg weighs) a hit by this weapon deals, given TS's damage bits:
// its element for a gun's bullet or explosion and for a melee item's blade or club blow; NULL when the item says nothing
// for that hit (no element, a kung fu blow, a gun's butt): TS's bits decide then (tsgame.cpp)
const char *MSItem_HitType(const msitemkind_t *pKind, int bitsDamageType);
// The weapon slots a character equips into: a gun by its GUN_CLASS (sidearm and primary: primary; special and energy:
// special; heavy), any other weapon the melee slot. Classic's bows and spells take none. These four are under the keys of
// an adventure map. A roleplay map has the extra ones as well, for any weapon whose own slot is taken: there a player holds as
// many as he can carry
enum
{
	MSSLOT_PRIMARY,
	MSSLOT_SPECIAL,
	MSSLOT_HEAVY,
	MSSLOT_MELEE,
	MSSLOTS_KEYED,
	MSSLOT_EXTRA = MSSLOTS_KEYED,
	MSSLOTS = 8 // m_SlotCell's
};
int MSItem_Slot(const msitemkind_t *pKind); // -1: none
const msitemkind_t *MSItem_ByNumber(int Number);
int MSItem_EquippedNumber(const msitemkind_t *pKind);

void MSInv_New(CBasePlayer *pPlayer); // MSINV_CELLS empty cells
int MSInv_SlotOf(CBasePlayer *pPlayer, int Cell);  // the slot it is equipped in, -1: none
int MSInv_FreeSlot(CBasePlayer *pPlayer, const msitemkind_t *pKind); // its own slot, or an extra one; -1: taken, all of them
bool MSInv_Equipped(CBasePlayer *pPlayer, int Cell); // in a slot, or worn
int MSInv_Give(CBasePlayer *pPlayer, const char *pszKind, int Count); // into partial stacks, then empty cells: how many fit
// A rolled copy (rolls.h; Roll 0: as MSInv_Give, one): its own empty cell, never stacked. The cell, or -1 when full
int MSInv_GiveRolled(CBasePlayer *pPlayer, const char *pszKind, unsigned Roll, unsigned State = 0);
unsigned MSInv_Roll(CBasePlayer *pPlayer, int Cell); // the cell's roll, 0: plain or empty
// The window's entry for a cell: a plain item's number (its kind's, or its "(equipped)" entry's), a rolled one's own
// number for this player's cell (MSINV_ROLLED_FIRST + cell, + MSINV_CELLS when equipped), 0 when empty
#define MSINV_ROLLED_FIRST 960 // plain kinds are numbered below it; the window's numbers end at 1023
int MSInv_ShownNumber(CBasePlayer *pPlayer, int Cell);
// What a window number shows for this player: a rolled cell's tier name and description, else MSItem_ByNumber's
const msitemkind_t *MSInv_Shown(CBasePlayer *pPlayer, int Number);
int MSInv_Count(CBasePlayer *pPlayer, const char *pszKind);
// The window's operations; false with the reason to show when refused
bool MSInv_Move(CBasePlayer *pPlayer, int From, int To, msstring &Why);
bool MSInv_Split(CBasePlayer *pPlayer, int Cell, int Count, int To, msstring &Why);
void MSInv_Tidy(CBasePlayer *pPlayer);
void MSInv_TakeCell(CBasePlayer *pPlayer, int Cell, int Count); // used or dropped: an emptied cell is no longer held nor worn
#define MSINV_CELLS_MAX 240 // a save holds 255 items, and a cell's number is a byte
void MSInv_LowerCell(CBasePlayer *pPlayer, int Cell, int Count); // the same, and Apollo RP is not told
void MSInv_Grow(CBasePlayer *pPlayer, int Cells);				 // empty cells added, up to so many
void MSInv_DropShared(CBasePlayer *pPlayer);					 // what is Apollo RP's leaves the cells: it is not on this server
// What was equipped among the items MSInv_DropShared took out: kept with the character (a quest, saved with it) until the items are back, so that they are
// equipped again then (gearshare.cpp's join). "<place>=<kind>#<roll>-<state>" a place, space separated; a place is a weapon slot (0 to MSSLOTS - 1) or
// MSSLOTS for the armour worn
#define QUEST_EQUIP_AWAY "H9EQUIP"
msstring MSInv_Away(CBasePlayer *pPlayer, int Place, unsigned &Roll, unsigned &State); // the kind kept for that place, "" for none
void MSInv_AwayClear(CBasePlayer *pPlayer);
// What is equipped, by place, kind and roll (not the state, which wear turns): it differs when something is put on or taken off. ""
// when nothing is
msstring MSInv_EquipSig(CBasePlayer *pPlayer);
#define MSINV_SAVED_WIELDED (1 << 1) // the saved item's location: in hand (Classic's ITEMPOS_HANDS is bit 0, not used here)
#define MSINV_SAVED_WORN (1 << 2)	 // worn
#define MSINV_SAVED_SHARED_SHIFT 3	 // bits 3 to 14: how many of it are Apollo RP's
#define MSINV_SAVED_SHARED_MAX 4095
#define MSINV_SAVED_OURS (1 << 15) // the item was written with those bits; an item of Classic's never has this one

// The character file: each cell one of Classic's items (sv_character.cpp's CHARDATA_ITEMS2 chunk), its cell in the
// item's ID (Classic gives its items new ids as it loads them)
struct genericitem_full_t;
class CPlayer_DataBuffer;
void MSInv_FromSave(CBasePlayer *pPlayer, mslist<genericitem_full_t> &Items);
void MSInv_WriteSave(CPlayer_DataBuffer &File, CBasePlayer *pPlayer);
