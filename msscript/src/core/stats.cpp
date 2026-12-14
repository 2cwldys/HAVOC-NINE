#include "sharedutil.h"
#include "statdefs.h"
#include "Stats.h"
#include <math.h>
#include <string.h>

statinfo_t NatStatList[255] =
	{
		"Strength",
		"Agility",
		"Concentration",
		"Awareness",
		"Fitness",
		"Wisdom",
};

skillstatinfo_t SkillStatList[255] =
	{
		"Swordsmanship", "swordsmanship", STATPROP_TOTAL,
		"Martial Arts", "martialarts", STATPROP_TOTAL,
		"Small Arms", "smallarms", STATPROP_TOTAL,
		"Axe Handling", "axehandling", STATPROP_TOTAL,
		"Blunt Arms", "bluntarms", STATPROP_TOTAL,
		"Archery", "archery", STATPROP_TOTAL,
		//	"Shield handling",
		//	"Two-handed weapons",
		//	"Dual weapons",
		"Spell Casting", "spellcasting", STAT_MAGIC_TOTAL,
		"Parry", "parry", 1,
#ifndef MSSCRIPT // msscript: TS has no pole arms; the skill is every melee weapon of a kind it has no skill for
		"Pole Arms", "polearms", STATPROP_TOTAL, //MiB JUL2010_02 - Pole Arms!
#else
		"Other Melee", "polearms", STATPROP_TOTAL,
#endif
		"Shield Handling", "shieldhandling", SHIELD_TOTAL,
		"Armor Training", "armortraining", ARMOR_TOTAL,
#ifdef MSSCRIPT // msscript: TS's guns, by the GUN_CLASS of their item scripts (statdefs.h)
		"Sidearms", "sidearms", STATPROP_TOTAL,
		"Primaries", "primaries", STATPROP_TOTAL,
		"Specials", "specials", STATPROP_TOTAL,
		"Heavy Weapons", "heavy", STATPROP_TOTAL,
		"Energy Weapons", "energy", STATPROP_TOTAL,
		"Crafting", "crafting", 1,
#endif
		//	"Spell Preparation",
		//	"Swimming",
		//	"Pickpocket", true,
};

char *SkillTypeList[] =
	{
		"Proficiency",
		"Balance",
		"Power"};

static const char *ShieldTypeList[] = {"Bash", "Opening", "Riposte"};
static const char *ArmorTypeList[] = {"Light", "Heavy", "Cloth"};

char *SpellTypeList[] =
	{
		"Fire",
		"Ice",
		"Lightning",
		"Summoning",  //(both were "unused" for years: the slots stayed in every character, saved and sent, and counted in Spell Casting)
		"Protection", //STAT_MAGIC_SUMMONING and STAT_MAGIC_PROTECTION: the order of statdefs.h, which is the order in the save
		"Divination",
		"Affliction",
};

int GetSkillStatByName(const char *pszName) //Index lookup by name (Skill stats only)
{
	for (int i = 0; i < SKILL_MAX_STATS; i++)
		if (!stricmp(pszName, SkillStatList[i].DllName))
			return SKILL_FIRSTSKILL + i;
	return -1;
}
const char *GetSkillName(int Skill) //Name lookup by index (Any stat)
{
	if (Skill < 0 || Skill >= STATS_TOTAL)
		return "(Invalid Skill)";

	if (Skill < SKILL_FIRSTSKILL)
		return NatStatList[Skill].Name;

	return SkillStatList[Skill - SKILL_FIRSTSKILL].Name;
}
bool SkillIsClassic(int Skill)
{
	// msscript: the gun skills are Classic's rules too (a weapon skill's three parts, a new character's first point)
#ifdef MSSCRIPT
	if (Skill == SKILL_CRAFTING) // and Crafting begins at nothing
		return false;
#endif
	return Skill != SKILL_SHIELDHANDLING && Skill != SKILL_ARMORTRAINING;
}
#ifdef MSSCRIPT
// msscript: what a TS player trains. Archery, Spell Casting, Parry, Shield Handling and Armor Training stay in every
// character and its save, untouched, but TS gives them nothing to do: the sheet hides them and the level leaves them out
bool SkillIsShown(int Skill)
{
	switch (Skill)
	{
	case SKILL_SIDEARMS:
	case SKILL_PRIMARIES:
	case SKILL_SPECIALS:
	case SKILL_HEAVY:
	case SKILL_ENERGY:
	case SKILL_SWORDSMANSHIP:
	case SKILL_SMALLARMS:
	case SKILL_BLUNTARMS:
	case SKILL_AXEHANDLING:
	case SKILL_POLEARMS:
	case SKILL_MARTIALARTS:
		return true;
	}
	return false;
}
bool SkillIsListed(int Skill) { return Skill == SKILL_CRAFTING || SkillIsShown(Skill); }
int SkillOfGunClass(const char *pszClass)
{
	static const struct
	{
		const char *Class;
		int Skill;
	} Classes[] = {{"sidearm", SKILL_SIDEARMS}, {"primary", SKILL_PRIMARIES}, {"special", SKILL_SPECIALS}, {"heavy", SKILL_HEAVY}, {"energy", SKILL_ENERGY}};
	for (int i = 0; pszClass && i < (int)(sizeof(Classes) / sizeof(Classes[0])); i++)
		if (!stricmp(pszClass, Classes[i].Class))
			return Classes[i].Skill;
	return -1;
}
#endif
//The sub-skills used to be named by their number alone: three or fewer were the weapon ones, more the schools of magic
const char *GetSubSkillName(int Skill, int Prop)
{
	if (Skill < SKILL_FIRSTSKILL || Skill >= STATS_TOTAL || Prop < 0 || Prop >= SkillStatList[Skill - SKILL_FIRSTSKILL].StatCount)
		return "";
	if (Skill == SKILL_SHIELDHANDLING)
		return ShieldTypeList[Prop];
	if (Skill == SKILL_ARMORTRAINING)
		return ArmorTypeList[Prop];
	if (SkillStatList[Skill - SKILL_FIRSTSKILL].StatCount > STATPROP_TOTAL)
		return SpellTypeList[Prop];
	return SkillTypeList[Prop];
}
int GetSubSkillByName(const char *pszName)
{
	for (int i = 0; i < SHIELD_TOTAL; i++)
		if (!stricmp(pszName, ShieldTypeList[i]))
			return i;
	for (int i = 0; i < ARMOR_TOTAL; i++)
		if (!stricmp(pszName, ArmorTypeList[i]))
			return i;
	if (!stricmp(pszName, "prof")) //alias for proficiency
		return 0;
	for (int i = 0; i < STATPROP_TOTAL; i++)
		if (!stricmp(pszName, SkillTypeList[i]))
			return i;
	for (int i = 0; i < STAT_MAGIC_TOTAL; i++)
		if (!stricmp(pszName, SpellTypeList[i]))
			return i;
	return -1;
}
int GetNatStatByName(const char *pszName)
{
	for (int i = 0; i < NATURAL_MAX_STATS; i++)
		if (!stricmp(pszName, NatStatList[i].Name))
			return i;
	return -1;
}
//Converts stat.prop into valid indices
void GetStatIndices(const char *Name, int &Stat, int &Prop)
{
	msstring FullName = Name;

	msstring StatName = FullName.thru_char(".");
	msstring PropName = FullName.substr(StatName.len() + 1);
	if (StatName.len())
		Stat = GetSkillStatByName(StatName);
	if (PropName.len())
		Prop = GetSubSkillByName(PropName);
}

CSubStat::~CSubStat()
{
	//Value.UnRegister( );
	//Exp.UnRegister( );
}
CSubStat &CSubStat::operator=(const CSubStat &Other)
{
#ifdef MEM_ENCRYPT
	Value.Set(Other.Value.Get());
	Exp.Set(Other.Exp.Get());
#else
	Value = Other.Value;
	Exp = Other.Exp;
#endif
	return *this;
}
bool CSubStat::Changed()
{
#ifdef MEM_ENCRYPT
	return Value.m_Changed || Exp.m_Changed;
#else
	return (Value != m_OldValue) || (Exp != m_OldExp);
#endif
}

int CStat::operator=(int Equals)
{
	if (!m_SubStats.size())
		return 0;
	int iAdd = int(Equals / (float)m_SubStats.size());
	int iExtra = Equals % m_SubStats.size(), i = 0;

	for (i = 0; i < (signed)m_SubStats.size(); i++)
		m_SubStats[i].Value = iAdd;

	for (iExtra; iExtra > 0; iExtra--)
	{
		int iLowestStat = 0;
		for (i = 0; i < (signed)m_SubStats.size(); i++)
			if (m_SubStats[i].Value < m_SubStats[iLowestStat].Value)
				iLowestStat = i;
		m_SubStats[iLowestStat].Value++;
	}

	return Value();
}
int CStat::operator+=(int Add)
{
	for (Add; abs(Add) > 0; Add -= Add / abs(Add))
	{
		int iLowestStat = 0, i;
		for (i = 0; i < (signed)m_SubStats.size(); i++)
			if (m_SubStats[i].Value < m_SubStats[iLowestStat].Value)
				iLowestStat = i;
		m_SubStats[iLowestStat].Value += Add / abs(Add);
	}
	return Value();
}
int CStat::Value()
{
	int Total = 0;
	int iSubStats = m_SubStats.size();
	for (int i = 0; i < iSubStats; i++)
		Total += m_SubStats[i].Value;

	if (!iSubStats)
		return 0;
	int iVal = (Total / iSubStats) + ((Total % iSubStats) ? 1 : 0);
	return iVal;
}
int CStat::Value(int StatProperty)
{
	if (StatProperty >= (signed)m_SubStats.size())
		return -1;

	return m_SubStats[StatProperty].Value;
}
void CStat::OutDate()
{
//Makes sure an update will be sent next frame
#ifdef MEM_ENCRYPT
	for (int i = 0; i < m_SubStats.size(); i++)
	{
		m_SubStats[i].Value.m_Changed = true;
		m_SubStats[i].Exp.m_Changed = true;
	}
#else
	for (int i = 0; i < m_SubStats.size(); i++)
	{
		m_SubStats[i].m_OldValue = !m_SubStats[i].Value;
		m_SubStats[i].m_OldExp = !m_SubStats[i].Exp;
	}
#endif
}
void CStat::Update()
{
	//Updates the stat to current - no updates sent

#ifdef MEM_ENCRYPT
	for (int i = 0; i < m_SubStats.size(); i++)
	{
		m_SubStats[i].Value.m_Changed = false;
		m_SubStats[i].Exp.m_Changed = false;
	}
#else
	for (int i = 0; i < m_SubStats.size(); i++)
	{
		m_SubStats[i].m_OldValue = m_SubStats[i].Value;
		m_SubStats[i].m_OldExp = m_SubStats[i].Exp;
	}
#endif
}
bool CStat::Changed()
{
	//Check if the Changed bit is set on any substats
	for (int i = 0; i < m_SubStats.size(); i++)
		if (m_SubStats[i].Changed())
			return true;
	return false;
}

bool CStat::operator!=(const CStat &Other)
{
	//Just check the substats
	for (int i = 0; i < m_SubStats.size(); i++)
	{
		if (i >= (signed)Other.m_SubStats.size())
			break;
		if (m_SubStats[i].Value != Other.m_SubStats[i].Value)
			return true;
		if (m_SubStats[i].Exp != Other.m_SubStats[i].Exp)
			return true;
	}
	return false;
}

void CStat::InitStatList(statlist &Stats)
{
	//Due to memory encryption, these must be allocated all at once.  It's faster too
	Stats.reserve_once(STATS_TOTAL, STATS_TOTAL);
	for (int i = 0; i < STATS_TOTAL; i++)
	{
		msstring_ref Name = (i < NATURAL_MAX_STATS) ? NatStatList[i].Name : SkillStatList[i - NATURAL_MAX_STATS].DllName;
		CStat::skilltype_e Type = (i < NATURAL_MAX_STATS) ? CStat::STAT_NAT : CStat::STAT_SKILL;
		CStat &Stat = Stats[i];
		Stat.m_Name = Name;
		Stat.m_Type = Type;
		int iSubStats = (Stat.m_Type == CStat::STAT_NAT) ? 1 : SkillStatList[i - NATURAL_MAX_STATS].StatCount;
		Stat.m_SubStats.reserve_once(iSubStats, iSubStats);
	}
}
