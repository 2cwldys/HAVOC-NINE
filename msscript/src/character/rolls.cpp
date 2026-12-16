// msscript: rolled gear (rolls.h, design/rolled-gear.md). Ours. Every number the owner tunes is in the table and the
// defines at the top of this file; a roll keeps only ids and percentiles, so a change here re-values old items too.
#include "inc_weapondefs.h"
#include "Global.h"
#include "MSItemDefs.h"
#include "MSCharacter.h"
#include "inventory.h"
#include "rolls.h"
#include "shield.h" // the regen stat is the shield's recovery on an adventure map

//
// The numbers
//
// Name, colour (r g b), rating band, loot weight, perks, stat bonus, regen, ground shell, light, beam, sound, armour look
const mstier_t g_MSTiers[MSTIERS] = {
	{"Worn", 160, 160, 160, 20, 60, 40, 0, 0.03f, 0.5f, 0, 0, 0, "items/9mmclip1.wav", "dust;mud"},		 // grey: no glow
	{"Sound", 60, 220, 60, 50, 100, 32, 1, 0.06f, 1.0f, 4, 0, 0, "items/gunpickup2.wav", "soot"},		 // green: a thin shell
	{"Fine", 60, 120, 255, 90, 150, 18, 1, 0.10f, 1.5f, 8, 10, 0, "items/suitchargeok1.wav", ""},		 // blue: shell and light
	{"Prized", 170, 60, 230, 140, 210, 8, 2, 0.15f, 2.0f, 12, 14, 3, "magic/energy1.wav", "xcc"},		 // purple: and a beam
	{"Singular", 255, 200, 40, 200, 260, 2, 2, 0.20f, 3.0f, 18, 18, 6, "magic/temple.wav", "tengu"}, // gold: the most of all
};
// A loot roll's tier weights move with the power level: Worn's shrink and the higher tiers' grow, by this many power
// points for a whole weight (Worn x(1 - P/150), Sound x1, Fine x(1 + P/150), Prized x(1 + 2P/150), Singular x(1 + 3P/150))
#define MSROLL_POWER_SHIFT 150.0f
// A drop's rating aims at the power plus this spread
#define MSROLL_AIM_BELOW 10
#define MSROLL_AIM_ABOVE 15
// Damage and protection follow the rating: x1 at MSROLL_PLAIN_RATING (rolls.h: 80, a plain item's), this much more or
// less a point (rating 20: x0.83, 150: x1.19, 260: x1.5)
#define MSROLL_SCALE_PER_POINT (1.0f / 360.0f)
#define MSROLL_VERSION 1
#define MSROLL_VERSION_BENCH 2 // the same bits, made at a crafting bench: a reader that does not know it reads it as any other
// A monster a player kills drops a rolled piece of gear this often, in percent, one of these, by weight (the adventure's
// guns, Classic's leather armour, three melee weapons and the implants). On an adventure map (adv_) a kill drops none: gear comes from
// the strike's bosses (MSRoll_PickDropKind, by these weights) and its end chest (pickups.cpp, strike.cpp); the chance
// is for the other modes' kills
#define MSROLL_DROP_CHANCE 12
struct msdrop_t
{
	const char *Kind;
	int Weight;
};
static const msdrop_t s_Drops[] = {
	{"gun_beretta", 6}, {"gun_ak47", 4}, {"gun_m3", 4}, {"gun_laserrifle", 2}, {"gun_m60", 2},
	{"armor_leather", 6}, {"swords_shortsword", 2}, {"smallarms_knife", 2}, {"blunt_club", 2},
	// the implants (msscript/design/implants.md): one drop in seven or so
	{"implant_sandevistan", 1}, {"implant_scanner", 1}, {"implant_plating", 1}, {"implant_kerenzikov", 1}, {"implant_reflextuner", 1}, {"implant_smartlink", 1},
};
#define MSROLL_DROPS (int)(sizeof(s_Drops) / sizeof(s_Drops[0]))

struct msperkinfo_t
{
	const char *Id, *Name, *Short;
};
static const msperkinfo_t s_Perks[MSPERKS] = {
	{"", "", ""},
	{"rolling_reload", "Rolling Reload", "a kill refills the clip"},
	{"second_wind", "Second Wind", "a kill heals 10%"},
	{"opening_shot", "Opening Shot", "+80% on the first hit after 3 s"},
	{"rhythm", "Rhythm", "+3% per quick hit, up to 15%"},
	{"bloodrush", "Bloodrush", "+20% for 4 s after a kill"},
	{"scavenger", "Scavenger", "a kill gives rounds back"},
	{"volatile_rounds", "Volatile Rounds", "kills explode"},
	{"last_stand", "Last Stand", "-30% damage taken below 25% health"},
	{"bulwark", "Bulwark", "-10% damage taken"},
	{"fortune", "Fortune", "+50% credits from kills"},
};
static const char *s_StatIds[MSRSTATS] = {"", "damage", "protection", "regen", "duration", "load", "shield", "lock", "bend"};

const char *MSPerk_Name(int Perk) { return Perk > 0 && Perk < MSPERKS ? s_Perks[Perk].Name : ""; }
const char *MSPerk_Id(int Perk) { return Perk > 0 && Perk < MSPERKS ? s_Perks[Perk].Id : ""; }
int MSPerk_ById(const char *pszId)
{
	for (int p = 1; pszId && p < MSPERKS; p++)
		if (!stricmp(pszId, s_Perks[p].Id))
			return p;
	return 0;
}
static int StatById(const char *pszId)
{
	for (int s = 1; pszId && s < MSRSTATS; s++)
		if (!stricmp(pszId, s_StatIds[s]))
			return s;
	return 0;
}

//
// The roll's bits
//
unsigned MSRoll_Pack(const msroll_t &r)
{
	unsigned v = (unsigned)(r.Tier & 7) | ((unsigned)(r.Version & 3) << 3) | ((unsigned)(r.Perk[0] & 31) << 5) | ((unsigned)(r.Perk[1] & 31) << 10);
	for (int s = 0; s < 3; s++)
		v |= (unsigned)(r.Stat[s] & 15) << (15 + 4 * s);
	return v | ((unsigned)(r.Offset & 31) << 27);
}
bool MSRoll_Unpack(unsigned v, msroll_t &r)
{
	memset(&r, 0, sizeof(r));
	r.Tier = v & 7;
	r.Version = (v >> 3) & 3;
	if (!v || !r.Version || r.Tier >= MSTIERS)
		return false;
	r.Perk[0] = (v >> 5) & 31;
	r.Perk[1] = (v >> 10) & 31;
	for (int s = 0; s < 3; s++)
		r.Stat[s] = (v >> (15 + 4 * s)) & 15;
	r.Offset = (v >> 27) & 31;
	return true;
}
int MSRoll_Tier(unsigned Roll)
{
	msroll_t r;
	return MSRoll_Unpack(Roll, r) ? r.Tier : -1;
}
unsigned MSRoll_AtBench(unsigned Roll)
{
	msroll_t r;
	if (!MSRoll_Unpack(Roll, r))
		return Roll;
	r.Version = MSROLL_VERSION_BENCH;
	return MSRoll_Pack(r);
}
bool MSRoll_BenchMade(unsigned Roll)
{
	msroll_t r;
	return MSRoll_Unpack(Roll, r) && r.Version == MSROLL_VERSION_BENCH;
}
const char *MSRoll_TierName(unsigned Roll)
{
	int Tier = MSRoll_Tier(Roll);
	return Tier >= 0 ? g_MSTiers[Tier].Name : "";
}

//
// What a kind may roll: its script's ROLL_* (inventory.cpp reads them), else its type's defaults
//
static void Words(const char *psz, msstringlist &Out)
{
	msstring Word;
	for (;; psz++)
	{
		char c = psz ? *psz : 0;
		if (!c || c == ';' || c == ',' || c == ' ' || c == '\t')
		{
			if (Word.len())
				Out.add(Word);
			Word = "";
			if (!c)
				return;
			continue;
		}
		char s[2] = {(char)tolower((unsigned char)c), 0};
		Word += s;
	}
}
void MSRoll_ReadKind(msitemkind_t *pKind, const char *pszStats, const char *pszPerks, const char *pszExotic, int Base)
{
	memset(pKind->RollStat, 0, sizeof(pKind->RollStat));
	pKind->RollPerks = 0;
	pKind->RollExotic = MSPerk_ById(pszExotic);
	pKind->RollBase = max(0, Base);
	pKind->Rollable = (pKind->Type == MSITEM_WEAPON || pKind->Type == MSITEM_ARMOR || pKind->Type == MSITEM_IMPLANT) && pKind->Stack <= 1 && stricmp(pszStats, "none");
	if (!pKind->Rollable)
		return;
	msstringlist Stats, Perks;
	Words(pszStats, Stats);
	Words(pszPerks, Perks);
	bool Gun = pKind->TSWeapon > 0;
	bool Fed = Gun && pKind->Ammo.len() && MSItem_Slot(pKind) != MSSLOT_PRIMARY; // as equip.cpp's Fed
	if (pKind->Type == MSITEM_IMPLANT)
	{
		// an implant: its tier lowers its cost (implants.h); an active's roll may lengthen its effect and lighten its load.
		// No perk of the guns' and armour's applies to it, so it rolls none unless its script names some
		if (!Stats.size() && pKind->ImplantActive)
		{
			if (pKind->ImplantDuration > 0)
				Stats.add("duration");
			if (pKind->ImplantLoad > 0)
				Stats.add("load");
		}
		for (int i = 0, n = 0; i < Stats.size() && n < 3; i++)
			if (int s = StatById(Stats[i]))
				pKind->RollStat[n++] = s;
		for (int i = 0; i < Perks.size() && pKind->RollPerks < 16; i++)
			if (int p = MSPerk_ById(Perks[i]))
				pKind->RollPerk[pKind->RollPerks++] = p;
		return;
	}
	if (!Stats.size())
	{
		if (pKind->Type == MSITEM_WEAPON)
			Stats.add("damage");
		else
			Stats.add("protection"), Stats.add("regen");
	}
	for (int i = 0, n = 0; i < Stats.size() && n < 3; i++)
		if (int s = StatById(Stats[i]))
			pKind->RollStat[n++] = s;
	if (!Perks.size())
	{
		static const int Weapon[] = {MSPERK_ROLLING_RELOAD, MSPERK_SECOND_WIND, MSPERK_OPENING_SHOT, MSPERK_RHYTHM, MSPERK_BLOODRUSH, MSPERK_SCAVENGER, MSPERK_VOLATILE};
		static const int Armour[] = {MSPERK_SECOND_WIND, MSPERK_LAST_STAND, MSPERK_BULWARK, MSPERK_FORTUNE};
		bool IsArmour = pKind->Type == MSITEM_ARMOR;
		const int *List = IsArmour ? Armour : Weapon;
		int Count = IsArmour ? 4 : 7;
		for (int i = 0; i < Count; i++)
		{
			if (!IsArmour && ((List[i] == MSPERK_ROLLING_RELOAD && !Gun) || (List[i] == MSPERK_SCAVENGER && !Fed)))
				continue; // a melee weapon has no clip, an unfed gun never runs dry
			pKind->RollPerk[pKind->RollPerks++] = List[i];
		}
	}
	else
		for (int i = 0; i < Perks.size() && pKind->RollPerks < 16; i++)
			if (int p = MSPerk_ById(Perks[i]))
				pKind->RollPerk[pKind->RollPerks++] = p;
}

bool MSRoll_Rollable(const msitemkind_t *pKind) { return pKind && pKind->Rollable; }

unsigned MSRoll_New(const msitemkind_t *pKind, int Power, int Tier)
{
	if (!MSRoll_Rollable(pKind))
		return 0;
	msroll_t r;
	memset(&r, 0, sizeof(r));
	r.Version = MSROLL_VERSION;
	if (Tier < 0 || Tier >= MSTIERS)
	{
		float Weights[MSTIERS], Total = 0;
		for (int t = 0; t < MSTIERS; t++)
		{
			Weights[t] = g_MSTiers[t].Weight * max(0.1f, 1.0f + (t - 1) * Power / MSROLL_POWER_SHIFT);
			Total += Weights[t];
		}
		float Pick = RANDOM_FLOAT(0, Total);
		Tier = MSTIERS - 1;
		for (int t = 0; t < MSTIERS; t++)
		{
			if (Pick < Weights[t])
			{
				Tier = t;
				break;
			}
			Pick -= Weights[t];
		}
	}
	r.Tier = Tier;
	const mstier_t &T = g_MSTiers[Tier];
	// The rating near the power, inside the tier's band
	int Aim = Power + RANDOM_LONG(-MSROLL_AIM_BELOW, MSROLL_AIM_ABOVE);
	if (Aim <= T.RatingLo)
		r.Offset = RANDOM_LONG(0, 4);
	else if (Aim >= T.RatingHi)
		r.Offset = RANDOM_LONG(27, 31);
	else
		r.Offset = max(0, min(31, (int)((Aim - T.RatingLo) * 31.0f / (T.RatingHi - T.RatingLo) + 0.5f)));
	for (int s = 0; s < 3; s++)
		r.Stat[s] = pKind->RollStat[s] ? RANDOM_LONG(0, 15) : 0;
	// Perks: a Singular's first is its script's ROLL_EXOTIC when it names one; none twice
	int Want = T.Perks;
	int Have = 0;
	if (Tier == MSTIER_SINGULAR && pKind->RollExotic)
		r.Perk[Have++] = pKind->RollExotic;
	for (int Tries = 0; Have < Want && pKind->RollPerks > 0 && Tries < 32; Tries++)
	{
		int p = pKind->RollPerk[RANDOM_LONG(0, pKind->RollPerks - 1)];
		if (Have && r.Perk[0] == p)
			continue;
		r.Perk[Have++] = p;
	}
	return MSRoll_Pack(r);
}

//
// What a roll does
//
int MSRoll_Rating(const msitemkind_t *pKind, unsigned Roll)
{
	msroll_t r;
	if (!MSRoll_Unpack(Roll, r))
		return MSROLL_PLAIN_RATING;
	const mstier_t &T = g_MSTiers[r.Tier];
	int Rating = T.RatingLo + (r.Offset * (T.RatingHi - T.RatingLo) + 15) / 31;
	return max(Rating, pKind ? pKind->RollBase : 0);
}
float MSRoll_Scale(const msitemkind_t *pKind, unsigned Roll)
{
	if (MSRoll_Tier(Roll) < 0)
		return 1;
	return 1.0f + (MSRoll_Rating(pKind, Roll) - MSROLL_PLAIN_RATING) * MSROLL_SCALE_PER_POINT;
}
float MSRoll_Stat(const msitemkind_t *pKind, unsigned Roll, int Stat)
{
	msroll_t r;
	if (!pKind || !MSRoll_Unpack(Roll, r))
		return 0;
	for (int s = 0; s < 3; s++)
		if (pKind->RollStat[s] == Stat)
		{
			float Part = (r.Stat[s] + 1) / 16.0f;
			return Stat == MSRSTAT_REGEN ? g_MSTiers[r.Tier].RegenMax * Part : g_MSTiers[r.Tier].StatBonus * Part;
		}
	return 0;
}
bool MSRoll_HasPerk(const msitemkind_t *pKind, unsigned Roll, int Perk)
{
	msroll_t r;
	return Perk > 0 && MSRoll_Unpack(Roll, r) && (r.Perk[0] == Perk || r.Perk[1] == Perk);
}

msstring MSRoll_Name(const msitemkind_t *pKind, unsigned Roll, int Extra)
{
	msstring Name = pKind ? const_cast<msitemkind_t *>(pKind)->Name : msstring("");
	int Tier = MSRoll_Tier(Roll);
	if (Tier >= 0)
		Name = msstring(g_MSTiers[Tier].Name) + " " + Name;
	int Max = max(1, 32 - Extra);
	if ((int)Name.len() > Max)
	{
		char Cut[33];
		strncpy(Cut, Name.c_str(), Max);
		Cut[Max] = 0;
		Name = Cut;
	}
	return Name;
}
msstring MSRoll_Desc(const msitemkind_t *pKind, unsigned Roll)
{
	msroll_t r;
	if (!pKind)
		return "No description.";
	msitemkind_t *k = const_cast<msitemkind_t *>(pKind);
	if (!MSRoll_Unpack(Roll, r))
		return k->Desc;
	msstring Desc = UTIL_VarArgs("%s, rating %d.", g_MSTiers[r.Tier].Name, MSRoll_Rating(pKind, Roll));
	if (r.Version == MSROLL_VERSION_BENCH)
		Desc += " Bench-made.";
	for (int s = 0; s < 3; s++)
	{
		int Stat = pKind->RollStat[s];
		float v = MSRoll_Stat(pKind, Roll, Stat);
		if (Stat == MSRSTAT_REGEN && MSHost_Mode() == MSMODE_ADVENTURE)
		{
			float Sooner, Faster;
			MSShield_RecoveryParts(v, Sooner, Faster);
			Desc += UTIL_VarArgs(" Shield returns %.1f s sooner and %.0f%% faster.", Sooner, Faster);
		}
		else if (Stat == MSRSTAT_REGEN)
			Desc += UTIL_VarArgs(" Regen %.1f/s.", v);
		else if (Stat == MSRSTAT_LOAD)
			Desc += UTIL_VarArgs(" %.0f%% less neural load.", v * 100);
		else if (Stat == MSRSTAT_DURATION)
			Desc += UTIL_VarArgs(" Lasts %.0f%% longer.", v * 100);
		else if (Stat == MSRSTAT_LOCK)
			Desc += UTIL_VarArgs(" Locks build %.0f%% quicker.", v * 200);
		else if (Stat == MSRSTAT_BEND)
			Desc += UTIL_VarArgs(" Bent shots keep %.0f%% more damage.", v * 150);
		else if (Stat)
			Desc += UTIL_VarArgs(" +%.0f%% %s.", v * 100, s_StatIds[Stat]);
	}
	for (int p = 0; p < 2; p++)
		if (r.Perk[p] > 0 && r.Perk[p] < MSPERKS)
			Desc += UTIL_VarArgs(" %s: %s.", s_Perks[r.Perk[p]].Name, s_Perks[r.Perk[p]].Short);
	if (Desc.len() > 120)
	{
		char Cut[121];
		strncpy(Cut, Desc.c_str(), 120);
		Cut[120] = 0;
		Desc = Cut;
	}
	return Desc;
}

const char *MSRoll_Look(unsigned Roll)
{
	int Tier = MSRoll_Tier(Roll);
	if (Tier < 0)
		return "";
	// "a;b": one of them by the roll's first stat bit, so a copy keeps its look
	static char Look[32];
	const char *psz = g_MSTiers[Tier].Look;
	int Want = (Roll >> 15) & 1;
	for (int i = 0; i < Want && strchr(psz, ';'); i++)
		psz = strchr(psz, ';') + 1;
	int n = 0;
	while (psz[n] && psz[n] != ';' && n < 31)
		n++;
	memcpy(Look, psz, n);
	Look[n] = 0;
	return Look;
}

int MSRoll_Power(CBasePlayer *pPlayer)
{
	if (!pPlayer)
		return 0;
	int Floor = 2 * max(1, pPlayer->SkillAvg());
	int Best[MSSLOTS_KEYED + 1]; // the armour after the weapons
	for (int s = 0; s <= MSSLOTS_KEYED; s++)
		Best[s] = Floor;
	for (int i = 0; i < pPlayer->m_Inventory.size(); i++)
	{
		CBasePlayer::invcell_t &Cell = pPlayer->m_Inventory[i];
		const msitemkind_t *pKind = Cell.Count > 0 ? MSItem_Kind(Cell.Kind) : NULL;
		if (!pKind)
			continue;
		int Slot = pKind->Type == MSITEM_ARMOR ? MSSLOTS_KEYED : MSItem_Slot(pKind);
		if (Slot < 0)
			continue;
		Best[Slot] = max(Best[Slot], MSRoll_Rating(pKind, Cell.Roll));
	}
	int Sum = 0;
	for (int s = 0; s <= MSSLOTS_KEYED; s++)
		Sum += Best[s];
	return (Sum + (MSSLOTS_KEYED + 1) / 2) / (MSSLOTS_KEYED + 1);
}

int MSRoll_DropKinds() { return MSROLL_DROPS; }
const char *MSRoll_DropKind(int i) { return i >= 0 && i < MSROLL_DROPS ? s_Drops[i].Kind : NULL; }
const char *MSRoll_PickDropKind();
const char *MSRoll_PickDrop()
{
	if (RANDOM_LONG(1, 100) > MSROLL_DROP_CHANCE)
		return NULL;
	return MSRoll_PickDropKind();
}
// One of the drop table's kinds by weight, always (a strike boss's drop: pickups.cpp)
const char *MSRoll_PickDropKind()
{
	int Total = 0;
	for (int i = 0; i < MSROLL_DROPS; i++)
		Total += MSRoll_Rollable(MSItem_Kind(s_Drops[i].Kind)) ? s_Drops[i].Weight : 0; // a kind with no script drops not
	if (Total <= 0)
		return NULL;
	int Pick = RANDOM_LONG(0, Total - 1);
	for (int i = 0; i < MSROLL_DROPS; i++)
	{
		if (!MSRoll_Rollable(MSItem_Kind(s_Drops[i].Kind)))
			continue;
		if (Pick < s_Drops[i].Weight)
			return s_Drops[i].Kind;
		Pick -= s_Drops[i].Weight;
	}
	return NULL;
}
