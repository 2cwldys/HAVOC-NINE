// msscript: the adventure's classes (classes.h). The numbers are a first balance, meant to be changed here and nowhere
// else. HAVOC 9's match mode gives its Heavy 200 health, 50 armour and 0.60 of the speed, and its Recon 75 health and
// 1.20: those are for one-life rounds against players; an adventure against monsters wants the gaps smaller, so a
// class changes how a fight goes without deciding it.
#include "inc_weapondefs.h"
#include "Global.h"
#include "classes.h"
#include "inventory.h"
#include "rolls.h"

const msclass_t g_MSClasses[MSCLASSES] = {
	{
		"heavy",
		"Heavy",
		"Holds the line in heavy armour. Shrugs off blows and moves slowly. Its shield is the largest and comes back soonest.",
		150,  // health: half again a TS player's 100 (TS's HUD shows the number, its bar stops full at 100)
		0.85f, // a monster's blow does 85%
		0.76f, // 76% of TS's speed for what is carried: 250 on an adventure map, where nothing carried slows (equip.cpp
		       // KeepRoom keeps TS's 330); the slowest class
		1.0f,  // guns as anyone's
		0, 0,  // no regeneration: health never comes back by itself on an adventure map (its old 2 a second after 6 s unhurt
			   // became the fastest shield recharge, src/character/shieldcore.cpp)
		0, 0,  // no aura
		"", "", "",
		"repuheavyw_stripped", // bare: the suit stripped down
		"RepuHeavyW",		   // armour that names no look
		{{"dust", "repuheavyw_dust"}, {"soot", "repuheavyw_soot"}, {"mud", "repuheavyw_mud"}, {"blooded", "repuheavyw_blooded"},
			{"soot_blood", "repuheavyw_soot_blood"}, {"smashed", "repuheavyw_smashed"}, {"tengu", "HeavyTengu"}, {"xcc", "XCCPsgg"}, {NULL, NULL}},
		// one gun a slot and a melee weapon (equip.cpp MSEquip_GiveKit: the guns rolled Worn, so loot beats them soon)
		{"gun_ak47", "gun_m3", "gun_m60", "blunt_club", "armor_leather", NULL},
	},
	{
		"recon",
		"Recon",
		"A light scout and the fastest class. Its bullets hit monsters harder. Its shield is the smallest, and it is the easiest to bring down.",
		90,	   // health
		1.0f,  // blows as anyone's
		1.10f, // 110% of TS's speed for what is carried: past TS's 330, so the adventure raises sv_maxspeed (classplay.cpp)
		1.15f, // a bullet does 115% to a monster
		0, 0,  // no regeneration
		0, 0,  // no aura
		"", "", "",
		"repuheavy_recon", // bare (the game has no stripped ghillie suit)
		"repughillie",	   // armour that names no look: the Marksman's ghillie suit
		{{"dust", "repughillie_dust"}, {"soot", "repughillie_soot"}, {"mud", "repughillie_mud"}, {"blooded", "repughillie_blooded"},
			{"soot_blood", "repughillie_soot_blood"}, {"smashed", "repughillie_smashed"}, {NULL, NULL}},
		// the MP5SD is its primary (a pistol would take the same slot), the Barrett its special
		{"gun_mp5sd", "gun_m82", "gun_m60", "smallarms_knife", NULL},
	},
	{
		"engineer",
		"Engineer",
		"A combat engineer and medic. Heals the other players standing nearby.",
		110,  // health
		1.0f, // blows as anyone's
		1.0f, // TS's own speed
		1.0f, // guns as anyone's
		0, 0, // no regeneration of its own
		300, 2, // other players within 300 units get 2 health a second (not the Engineer itself: health never comes back by
				// itself); two Engineers do not add up
		"", "", "",
		"RepuHeavyGld_stripped", // bare
		"RepuHeavyGld",			 // armour that names no look
		{{"dust", "RepuHeavyGld_dust"}, {"soot", "RepuHeavyGld_soot"}, {"mud", "RepuHeavyGld_mud"}, {"blooded", "RepuHeavyGld_blooded"},
			{"soot_blood", "RepuHeavyGld_sootbld"}, {"smashed", "RepuHeavyGld_smashed"}, {"tengu", "RepuTengu"}, {"xcc", "XCCPsgts"},
			{"medic", "ins_medic_belt"}, {"m", "RepuHeavyM"}, {NULL, NULL}},
		// the Mech Rocket shares the Barrett's TS reserve: a class with one never starts with the other
		{"gun_ump45", "gun_laserrifle", "gun_mechrocket", "swords_shortsword", NULL},
	},
};

#define QUEST_CLASS "h9_class"

bool g_MSClassesOn = true;

// A plain character: the Proletarians' models, which Apollo RP lets a citizen wear (arp_h9_models_pro). Each gender has two,
// chosen as the character is made (its base look, MSCLASS_BASES); 0, the first, is the one of a character made before the choice
const char *MSClass_PlainModel(int Gender, int Base)
{
	static const char *const s_Plain[2][MSCLASS_BASES] = {{"proletarian_healthy", "proletarian"}, {"prole_fem", "prole_bfem"}};
	return s_Plain[Gender == GENDER_FEMALE ? 1 : 0][Base == 1 ? 1 : 0];
}

static const char *const s_PlainKit[] = {"gun_beretta", "gun_m3", "smallarms_knife", NULL};
const char *const *MSClass_Kit(int Class) { return Class >= 0 && Class < MSCLASSES ? g_MSClasses[Class].Kit : s_PlainKit; }

int MSClass_ById(const char *pszId)
{
	for (int c = 0; pszId && c < MSCLASSES; c++)
		if (!stricmp(pszId, g_MSClasses[c].Id))
			return c;
	return MSCLASS_NONE;
}

static msstring *QuestData(mslist<quest_t> &Quests, const char *pszName)
{
	for (int i = 0; i < Quests.size(); i++)
		if (Quests[i].Name == pszName)
			return &Quests[i].Data;
	return NULL;
}

int MSClass_FromQuests(mslist<quest_t> &Quests)
{
	msstring *pData = g_MSClassesOn ? QuestData(Quests, QUEST_CLASS) : NULL;
	return pData ? MSClass_ById(pData->c_str()) : MSCLASS_NONE;
}

int MSClass_Of(CBasePlayer *pPlayer) { return pPlayer ? MSClass_FromQuests(pPlayer->m_Quests) : MSCLASS_NONE; }

// The model for the armour worn (inventory.h's ARMOR_LOOK): bare without armour, the class's armoured model for a look it
// has none for. Nothing is saved: the look follows the armour, as Classic's and the genre's do
const char *MSClass_Model(CBasePlayer *pPlayer)
{
	int Class = MSClass_Of(pPlayer);
	if (Class < 0)
		return g_MSClassesOn ? "" : MSClass_PlainModel(pPlayer->m_Gender, MSClass_BaseOf(pPlayer));
	const msclass_t &C = g_MSClasses[Class];
	int Cell = pPlayer->m_WornCell;
	if (Cell < 0 || Cell >= pPlayer->m_Inventory.size() || pPlayer->m_Inventory[Cell].Count < 1)
		return C.Bare;
	const msitemkind_t *pKind = MSItem_Kind(pPlayer->m_Inventory[Cell].Kind);
	if (!pKind)
		return C.Bare;
	const char *pszLook = const_cast<msitemkind_t *>(pKind)->ArmorLook.c_str();
	// A rolled armour whose script names no look: its tier's (rolls.cpp's table: Worn dust or mud, Sound soot, Fine the
	// plain armoured model, Prized xcc, Singular tengu; a class with no model for it shows its armoured one)
	if (!pszLook[0])
		pszLook = MSRoll_Look(pPlayer->m_Inventory[Cell].Roll);
	for (int l = 0; pszLook[0] && l < MSCLASS_LOOKS && C.Looks[l].Look; l++)
		if (!stricmp(pszLook, C.Looks[l].Look))
			return C.Looks[l].Model;
	return C.Armoured;
}

static void SetQuestData(CBasePlayer *pPlayer, const char *pszName, const char *pszData)
{
	if (msstring *pData = QuestData(pPlayer->m_Quests, pszName))
	{
		*pData = pszData;
		return;
	}
	quest_t Quest;
	Quest.Name = pszName;
	Quest.Data = pszData;
	pPlayer->m_Quests.add(Quest);
}

void MSClass_Set(CBasePlayer *pPlayer, int Class)
{
	if (!pPlayer || Class < 0 || Class >= MSCLASSES)
		return;
	SetQuestData(pPlayer, QUEST_CLASS, g_MSClasses[Class].Id);
}

// The base look (a quest, H9BASE, saved with the character): "1" the gender's second plain model; no quest, the first
#define QUEST_BASE "H9BASE"
int MSClass_BaseFromQuests(mslist<quest_t> &Quests)
{
	msstring *pData = QuestData(Quests, QUEST_BASE);
	return pData && *pData == "1" ? 1 : 0;
}
int MSClass_BaseOf(CBasePlayer *pPlayer) { return pPlayer ? MSClass_BaseFromQuests(pPlayer->m_Quests) : 0; }
void MSClass_SetBase(CBasePlayer *pPlayer, int Base)
{
	if (pPlayer)
		SetQuestData(pPlayer, QUEST_BASE, Base == 1 ? "1" : "0");
}

// The kit mark (a quest, h9_kit, saved with the character): its weapon slots were filled once from the class kit
// (equip.cpp MSEquip_FillKit), so a slot emptied later is never filled again. A new character gets it with its kit
#define QUEST_KIT "h9_kit"
bool MSClass_KitDone(CBasePlayer *pPlayer)
{
	msstring *pData = pPlayer ? QuestData(pPlayer->m_Quests, QUEST_KIT) : NULL;
	return pData && *pData == "1";
}
void MSClass_SetKitDone(CBasePlayer *pPlayer, bool Done)
{
	if (pPlayer)
		SetQuestData(pPlayer, QUEST_KIT, Done ? "1" : "0");
}
