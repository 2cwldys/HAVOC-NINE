// msscript: rolled gear (design/rolled-gear.md). A weapon or an armour can be a rolled copy: one 32-bit number kept in
// its inventory cell (CBasePlayer::invcell_t::Roll, 0: plain) and saved in Classic's Quality/MaxQuality item fields.
// The roll holds ids and percentiles, never final numbers, so the table in rolls.cpp re-values every old item when it
// is tuned. Host-free: the harness and the plugin share it; what the numbers do in TS is the plugin's (equip.cpp,
// pickups.cpp, chests.cpp).
//
// The roll's bits, low first:
//   0-2   tier: 0 Worn, 1 Sound, 2 Fine, 3 Prized, 4 Singular
//   3-4   format version, 1..3 (never 0, so a rolled item is never 0)
//   5-9   perk A (0: none)
//   10-14 perk B (0: none)
//   15-26 three stat rolls, 4 bits each: percentiles 0..15 for the kind's ROLL_STATS, in order
//   27-31 rating offset, 0..31 inside the tier's rating band
#pragma once

enum
{
	MSTIER_WORN,
	MSTIER_SOUND,
	MSTIER_FINE,
	MSTIER_PRIZED,
	MSTIER_SINGULAR,
	MSTIERS
};

// A tier: how it is named, coloured, rated, rolled, shown and heard. One table, rolls.cpp
struct mstier_t
{
	const char *Name; // the word before the item's name: "Fine AK47"
	int R, G, B;	  // its colour: the ground glow, the light, the beam, the pickup text
	int RatingLo, RatingHi; // the item's rating falls in this band (power level)
	int Weight;		  // a loot roll's chance of this tier, against the others' (before the power's shift)
	int Perks;		  // how many perks it rolls (0..2)
	float StatBonus;  // the most a stat roll adds: 0.10 is +10% damage, +10% protection
	float RegenMax;	  // the most an armour's regen stat gives, health a second
	int Shell;		  // on the ground: the glow shell's thickness (renderamt of kRenderFxGlowShell), 0: none
	int Light;		  // on the ground: a dynamic light's radius in tens of units, 0: none
	int Beam;		  // on the ground: a vertical beam's width, 0: none
	const char *Sound;// taken: the sound it makes (a file the game has, or package.mjs adds)
	const char *Look; // worn armour whose script names no ARMOR_LOOK: the look the tier gives (classes.cpp); "a;b"
					  // picks one by the roll; "" the class's plain armoured model
};
extern const mstier_t g_MSTiers[MSTIERS];

// The perks (1..31 in the roll's 5 bits; 0 none). Names are the scripts' ids (ROLL_PERKS, ROLL_EXOTIC)
enum
{
	MSPERK_NONE,
	MSPERK_ROLLING_RELOAD, // weapon (gun): a kill refills the clip, from the ammo carried when the gun is fed
	MSPERK_SECOND_WIND,	   // weapon or armour: a kill heals 10% of the most health
	MSPERK_OPENING_SHOT,   // weapon: the first hit after 3 s without one does 80% more
	MSPERK_RHYTHM,		   // weapon: each hit within 1.5 s of the last adds 3%, up to 5 (15%)
	MSPERK_BLOODRUSH,	   // weapon: 20% more damage for 4 s after a kill
	MSPERK_SCAVENGER,	   // weapon (fed gun): a kill gives back some rounds of its ammo
	MSPERK_VOLATILE,	   // weapon: a kill bursts, 40% of the killing hit on monsters within 128 units
	MSPERK_LAST_STAND,	   // armour: under 25% health, 30% less damage for 6 s, once a minute
	MSPERK_BULWARK,		   // armour: 10% less damage taken
	MSPERK_FORTUNE,		   // armour: a kill's body carries half again its gold
	MSPERKS
};
const char *MSPerk_Name(int Perk); // as shown: "Opening Shot"
const char *MSPerk_Id(int Perk);   // as scripts name it: "opening_shot"
int MSPerk_ById(const char *pszId); // 0 when none is called that

// The stats a roll can raise (ROLL_STATS names them by these ids)
enum
{
	MSRSTAT_NONE,
	MSRSTAT_DAMAGE,		// a weapon's damage on monsters
	MSRSTAT_PROTECTION, // an armour's protection
	MSRSTAT_REGEN,		// an armour's health back each second, after 4 s unhurt; on an adventure map the shield's recovery
	MSRSTAT_DURATION,	// an active implant's effect lasts this much longer (implants.h MSImplant_Duration)
	MSRSTAT_LOAD,		// an active implant's use adds this much less neural load (implants.h MSImplant_Load)
	MSRSTAT_SHIELD,		// a passive implant's (the plating's) shield, this much more: its effect reads it (implants_fx.h)
	MSRSTAT_LOCK,		// the Smart Link's locks build this much quicker, twice the bonus (implants.h MSImplant_SmartLockTime)
	MSRSTAT_BEND,		// the Smart Link's bent shots keep this much more of the damage, one and a half times the bonus (MSImplant_SmartScale)
	MSRSTATS
};

struct msroll_t
{
	int Tier, Version, Perk[2], Stat[3], Offset;
};
unsigned MSRoll_Pack(const msroll_t &Roll);
bool MSRoll_Unpack(unsigned Roll, msroll_t &Out); // false: plain (0) or not a roll this code reads
int MSRoll_Tier(unsigned Roll);					  // -1: plain
// Made at one of Apollo RP's crafting benches (gearshare.cpp Cmd_Make): the roll says so in its version, for good, whoever has the
// copy. It is as good as any other; a salesman pays little for it (ARP_NPCs, arp_h9_craft_resale)
unsigned MSRoll_AtBench(unsigned Roll);	 // the same roll, marked
bool MSRoll_BenchMade(unsigned Roll);
const char *MSRoll_TierName(unsigned Roll);		  // "" for plain

struct msitemkind_t;
// Whether copies of a kind are rolled: a weapon, armour or implant that does not stack, unless its script says ROLL_STATS none
bool MSRoll_Rollable(const msitemkind_t *pKind);
// The kind's ROLL_* lines (inventory.cpp's MSItem_Kind, after its type is known): Rollable and what it may roll
void MSRoll_ReadKind(msitemkind_t *pKind, const char *pszStats, const char *pszPerks, const char *pszExotic, int Base);
// A new roll for a copy of the kind: tier by the tiers' weights shifted by the power (Tier >= 0 forces one), rating
// near the power. 0 when the kind does not roll
unsigned MSRoll_New(const msitemkind_t *pKind, int Power, int Tier = -1);

// What a roll does (all 1 or 0 for a plain item, so plain items keep their numbers)
int MSRoll_Rating(const msitemkind_t *pKind, unsigned Roll); // the item's rating; MSROLL_PLAIN_RATING for a plain one
float MSRoll_Scale(const msitemkind_t *pKind, unsigned Roll); // the rating's part: 1 for a plain item
float MSRoll_Stat(const msitemkind_t *pKind, unsigned Roll, int Stat); // a stat's bonus: 0.07 (+7%), or health a second for regen
bool MSRoll_HasPerk(const msitemkind_t *pKind, unsigned Roll, int Perk);
// As the window shows it: "Fine AK47" (32 characters at most, Extra of them left free), and its description
msstring MSRoll_Name(const msitemkind_t *pKind, unsigned Roll, int Extra = 0);
msstring MSRoll_Desc(const msitemkind_t *pKind, unsigned Roll);
const char *MSRoll_Look(unsigned Roll); // the tier's look for armour that names none ("" plain or none)

// Loot: a kill's drop (rolls.cpp's table): the kind to drop, or NULL (most kills); the table's kinds, for precaching
const char *MSRoll_PickDrop();
int MSRoll_DropKinds();
const char *MSRoll_DropKind(int i);

// The power level: the mean of five slots' best rating carried (primary, special, heavy, melee, armour), a slot with
// nothing at least 2 x the level. Drops roll near it
class CBasePlayer;
int MSRoll_Power(CBasePlayer *pPlayer);
#define MSROLL_PLAIN_RATING 80 // a plain item's rating, and the rating whose damage and protection are the script's own
