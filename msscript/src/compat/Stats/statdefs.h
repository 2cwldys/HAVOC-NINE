/*

	Statdefs.h - All stat definitions
				 This is in its own file so that any changes affect the minimal amount of cpp modules
*/
//This is in its own file because

#ifndef STATDEFS_H
#define STATDEFS_H

enum
{
	NATURAL_STR = 0, //How much you can carry
					 //Stamina regeneration
	NATURAL_DEX,	 //How fast you can move,
					 //How well you handle multiple weapons
	NATURAL_CON,	 //How focused you are
	NATURAL_AWR,	 //Being 'aware' of your surroundings
	NATURAL_FIT,	 //How much health you have
	NATURAL_WIS,	 //Makes spells take less stamina/mana

	NATURAL_MAX_STATS
};

enum
{
	SKILL_FIRSTSKILL = NATURAL_MAX_STATS,	//Skills are divided by 3
	SKILL_SWORDSMANSHIP = SKILL_FIRSTSKILL, //1/3 = Speed
	SKILL_MARTIALARTS,						//1/3 = Balance (Accuracy)
	SKILL_SMALLARMS,						//1/3 = Power (Damage)
	SKILL_AXEHANDLING,
	SKILL_BLUNTARMS,
	SKILL_ARCHERY,
	//SKILL_SHIELDHANDLING,
	//SKILL_TWOHANDED,			//This skill limits who can use two-handed weapons
	SKILL_SPELLCASTING, //This skill has many substats
	SKILL_PARRY,
	SKILL_POLEARMS,						   // MiB JUL2010_02 - Pole Arms!
	SKILL_SHIELDHANDLING,				   // what a held shield does by itself; sub-skills SHIELD_*
	SKILL_ARMORTRAINING,				   // worn body armour; sub-skills ARMOR_*
#ifdef MSSCRIPT // msscript: TS's guns, a skill for each kind of gun an item script names (GUN_CLASS). After every
				// Classic skill, so a save lists them last: an older save reads as before and gets them new, and an
				// older build reads past them (sv_character.cpp)
	SKILL_SIDEARMS,
	SKILL_PRIMARIES,
	SKILL_SPECIALS,
	SKILL_HEAVY,
	SKILL_ENERGY,
	SKILL_MAX_ATTACK = SKILL_ENERGY + 1,
	SKILL_CRAFTING = SKILL_ENERGY + 1, // at Apollo RP's crafting benches (ARP_H9Craft, skillset.cpp's msscript_craft). One part, no fight in it: it is listed with the
					// others (SkillIsListed) and stays out of the level, the title and what is lost
	SKILL_LASTSKILL = SKILL_CRAFTING,
#else
	// The table of damage done per skill (playerdamage_t) is indexed by these numbers: every skill is below this one.
	SKILL_MAX_ATTACK = SKILL_ARMORTRAINING + 1, //Max number of attack skills (MiB JUL2010_02 - Again)
										   //	SKILL_SPELLPREPARING,
										   //	SKILL_SWIMMING,
										   //	SKILL_THEFT,

	SKILL_LASTSKILL = SKILL_ARMORTRAINING, //MiB JUL2010_02 - And again..
#endif
	SKILL_MAX_STATS = (SKILL_LASTSKILL + 1) - NATURAL_MAX_STATS,
	STATS_TOTAL = (NATURAL_MAX_STATS + SKILL_MAX_STATS)
};

//#define SKILL_SPELLPREPARING SKILL_THEFT
//#define SKILL_SPELLCASTING SKILL_THEFT
//#define SKILL_SWIMMING SKILL_THEFT

enum
{
	STATPROP_SKILL = 0,
	STATPROP_BALANCE,
	STATPROP_POWER,
	STATPROP_TOTAL,

	STAT_MAGIC_FIRE = 0, //Magic.  These override the above properties for spellcasting
	STAT_MAGIC_ICE,
	STAT_MAGIC_LIGHTNING,
	STAT_MAGIC_SUMMONING,
	STAT_MAGIC_PROTECTION,
	STAT_MAGIC_DIVINATION,
	STAT_MAGIC_AFFLICTION,
	STAT_MAGIC_TOTAL,
	STATPROP_ALL_TOTAL = STAT_MAGIC_TOTAL,

	SHIELD_BASH = 0, //Shield handling
	SHIELD_OPENING,
	SHIELD_RIPOSTE,
	SHIELD_TOTAL,

	ARMOR_LIGHT = 0, //Armor training: one a kind of body armour (leather, plate, cloth)
	ARMOR_HEAVY,
	ARMOR_CLOTH, //after the other two: a save with two reads them where they were
	ARMOR_TOTAL,
};

class CGenericItem;
int ArmorClassOf(CGenericItem *pItem); //ARMOR_LIGHT, ARMOR_HEAVY or ARMOR_CLOTH for a worn body armour, -1 for anything else (MSMonsterShared.cpp)

int GetSkillStatByName(const char *pszName);				 //Returns -1 if not found
int GetSubSkillByName(const char *pszName);					 //Returns -1 if not found
int GetNatStatByName(const char *pszName);					 //Returns -1 if not found
void GetStatIndices(const char *Name, int &Stat, int &Prop); //Converts stat.prop into valid indices
const char *GetSkillName(int Skill);						 //Looks any skill
const char *GetSubSkillName(int Skill, int Prop);			 //The name of a skill's sub-skill, "" if it has none there
bool SkillIsClassic(int Skill);								 //False for the skills added after Pole Arms, which stay out of the level, the titles and a new character's first points
#ifdef MSSCRIPT
bool SkillIsListed(int Skill);								 //msscript: SkillIsShown's and Crafting: what the sheet, ms_stats and msscript_skill show
bool SkillIsShown(int Skill);								 //msscript: a skill a TS player can train (guns, melee, martial arts): the sheet's, and the only ones in the level and the title
int SkillOfGunClass(const char *pszClass);					 //msscript: a GUN_CLASS's skill (sidearm, primary, special, heavy, energy), -1 for none of them
class CBasePlayer;
void MSSkills_Migrate(CBasePlayer *pPlayer);				 //msscript: a loaded character's old skills into the new ones (Archery, trained by guns before the gun skills, into Primaries)
#endif

#define STAT_MAX_VALUE 300.0
#define STATPROP_MAX_VALUE 100.0
	//level cap

//For MSMonster::m_PlayerDamage
struct playerdamage_t
{
	float dmg[SKILL_MAX_ATTACK][STATPROP_ALL_TOTAL]; //Record damage done with with each combat skill
	float dmgInTotal;								 //MiB Mar2008a - For keeping track of all damage a player has done, regardless of what skill it was
};

#endif //STATDEFS_H