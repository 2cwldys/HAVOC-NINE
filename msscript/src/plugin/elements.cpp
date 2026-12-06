// msscript: damage elements on adventure maps, a test from the server console. The elements themselves live elsewhere:
//  - a gun's element is its item script's GUN_ELEMENT, a melee item's our table's (itemmodels.cpp), read with the item
//    (inventory.cpp: msitemkind_t::Element, and " Deals shock damage." at the end of its description);
//  - a hit's kind of damage is the element of the weapon that dealt it (MSItem_HitType, MSEquip_HitElement), else TS's
//    damage bits' (tsgame.cpp), as Classic's names: pierce (Ballistic), lightning (Shock), fire (Thermal), cold (Cryo);
//  - each monster weighs it by its script's takedmg (CMSMonster::TakeDmgFactor), for TS's hits and for the plugin's own
//    damage alike (MSHost_TypedDamage: the grenade's and Volatile Rounds' Thermal blasts, the Shockwave's Shock).
// msscript_element [status|test|hit ...]: status, the default, every weapon's element and each living monster's takedmg;
// test checks both against the tables below, PASS or FAIL a line (the monsters only those alive on the map); hit <player>
// <monster> bullet|blast|slash|club [<damage>] deals TS's hit of that kind from the player, as their weapon would (its
// "hit by" line in the log shows the type, the damage before takedmg and the health it took).
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "../character/inventory.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>

CBaseEntity *MSHost_Entity(int idx);

// The owner's tables (2026-12-06)
struct weaponelement_t
{
	const char *Item;
	const char *Element; // Classic's type its hits deal
	int Bits;			 // a hit of it as TS reports it
};
static const weaponelement_t s_Weapons[] = {
	{"gun_ak47", "pierce", DMG_BULLET},
	{"gun_beretta", "pierce", DMG_BULLET},
	{"gun_m3", "pierce", DMG_BULLET},
	{"gun_m60", "pierce", DMG_BULLET},
	{"gun_mp5sd", "pierce", DMG_BULLET},
	{"gun_ump45", "pierce", DMG_BULLET},
	{"gun_laserrifle", "lightning", DMG_BULLET},
	{"gun_m82", "lightning", DMG_BULLET},
	{"gun_mechrocket", "fire", DMG_BLAST},
	{"smallarms_knife", "pierce", DMG_SLASH},	 // the Combat Knife
	{"blunt_club", "lightning", DMG_CLUB},		 // the Shock Baton
	{"swords_shortsword", "slash", DMG_CLUB},	 // the Combat Machete (held as TS's katana: a club's blow)
};
#define TYPES 6
static const char *const s_Types[TYPES] = {"pierce", "lightning", "fire", "poison", "cold", "holy"};
struct monsterelement_t
{
	const char *Name; // part of its display name
	float Factor[TYPES];
};
static const monsterelement_t s_Monsters[] = {
	{"Robot Grunt", {1.0f, 1.5f, 0.75f, 0.0f, 1.0f, -1}},
	{"Crawler Drone", {1.0f, 1.5f, 0.75f, 0.0f, 1.0f, -1}},
	{"Flying Drone", {1.0f, 1.5f, 0.75f, 0.0f, 1.0f, -1}},
	{"Spider Mech", {1.0f, 1.25f, 0.75f, 0.0f, 1.0f, -1}},
	{"Mutant", {0.8f, 1.0f, 1.5f, 0.5f, 1.0f, 1.0f}},
	{"Excavator", {1.0f, 1.25f, 0.75f, 0.0f, 1.0f, -1}},
}; // -1: not checked (holy: nothing deals it)

static int s_Pass, s_Fail;
static void Check(bool Ok, const char *pszWhat)
{
	char Line[256];
	_snprintf(Line, sizeof(Line) - 1, "msscript_element test: %s %s\n", Ok ? "PASS" : "FAIL", pszWhat);
	Line[sizeof(Line) - 1] = 0;
	SERVER_PRINT(Line);
	(Ok ? s_Pass : s_Fail)++;
}

static void Cmd_Element()
{
	if (CMD_ARGC() >= 5 && !stricmp(CMD_ARGV(1), "hit"))
	{
		// hit <player> <monster> <bullet|blast|slash|club> [<damage>]: TS's hit, as the player's weapon deals it
		int Player = atoi(CMD_ARGV(2)), Monster = atoi(CMD_ARGV(3));
		const char *pszHow = CMD_ARGV(4);
		int Bits = 0;
		if (!stricmp(pszHow, "bullet"))
			Bits = DMG_BULLET;
		else if (!stricmp(pszHow, "blast"))
			Bits = DMG_BLAST | DMG_NEVERGIB; // the Mech rocket's (reTS ts_mechrocket.cpp)
		else if (!stricmp(pszHow, "slash"))
			Bits = DMG_SLASH;
		else if (!stricmp(pszHow, "club"))
			Bits = DMG_CLUB;
		float Damage = CMD_ARGC() >= 6 ? (float)atof(CMD_ARGV(5)) : 100;
		bool MSTSGame_TestHit(edict_t * pMonster, edict_t * pAttacker, float flDamage, int bitsDamageType); // tsgame.cpp
		edict_t *pPlayer = Player >= 1 && Player <= gpGlobals->maxClients ? INDEXENT(Player) : NULL;
		edict_t *pMonster = Monster > gpGlobals->maxClients && Monster < gpGlobals->maxEntities ? INDEXENT(Monster) : NULL;
		if (!Bits || !pPlayer || pPlayer->free || !pMonster || pMonster->free || !MSTSGame_TestHit(pMonster, pPlayer, Damage, Bits))
			SERVER_PRINT("usage: msscript_element hit <player index> <monster index> bullet|blast|slash|club [<damage>]\n");
		return;
	}
	bool Test = CMD_ARGC() >= 2 && !stricmp(CMD_ARGV(1), "test");
	s_Pass = s_Fail = 0;
	char What[200];
	for (int i = 0; i < (int)(sizeof(s_Weapons) / sizeof(s_Weapons[0])); i++)
	{
		const weaponelement_t &w = s_Weapons[i];
		const msitemkind_t *pKind = MSItem_Kind(w.Item);
		msitemkind_t *k = const_cast<msitemkind_t *>(pKind);
		const char *pszHit = MSItem_HitType(pKind, w.Bits);
		const char *pszPunch = MSItem_HitType(pKind, w.Bits | (1 << 26)); // a kung fu blow (a gun's butt) is never the item's
		if (!Test)
		{
			SERVER_PRINT(UTIL_VarArgs("msscript_element: %-18s %-22s element %-10s hit %-10s \"%s\"\n", w.Item, k ? k->Name.c_str() : "(no script)",
				k ? k->Element.c_str() : "-", pszHit ? pszHit : "TS's", k ? k->Desc.c_str() : ""));
			continue;
		}
		_snprintf(What, sizeof(What) - 1, "%s hits as %s (got %s)", w.Item, w.Element, pszHit ? pszHit : "none");
		What[sizeof(What) - 1] = 0;
		Check(pszHit && !stricmp(pszHit, w.Element), What);
		_snprintf(What, sizeof(What) - 1, "%s's kung fu blow is TS's own", w.Item);
		Check(!pszPunch, What);
		const char *pszDesc = k ? k->Desc.c_str() : "";
		const char *pszDeals = strstr(pszDesc, " Deals ");
		_snprintf(What, sizeof(What) - 1, "%s's description ends with its element: \"%s\"", w.Item, pszDesc);
		Check(pszDeals && strlen(pszDesc) <= 120 && pszDesc[strlen(pszDesc) - 1] == '.', What);
	}
	if (Test)
	{
		// the bits a gun does not deal leave it to TS (a gun's blade or club blow), as a melee item's bullet
		Check(!MSItem_HitType(MSItem_Kind("gun_laserrifle"), DMG_SLASH), "a gun's slash is TS's own");
		Check(!MSItem_HitType(MSItem_Kind("blunt_club"), DMG_BULLET), "a melee item's bullet is TS's own");
		Check(!MSItem_HitType(NULL, DMG_BULLET), "no item: TS's own");
	}
	int Seen = 0;
	for (int i = gpGlobals->maxClients + 1; i < gpGlobals->maxEntities && i < MSHOST_MAX_ENTS; i++)
	{
		CBaseEntity *pEnt = MSHost_Entity(i);
		if (!pEnt || !pEnt->IsMSMonster() || pEnt->IsPlayer() || !pEnt->IsAlive() || INDEXENT(i)->free)
			continue;
		CMSMonster *pMonster = (CMSMonster *)pEnt;
		const char *pszName = pMonster->DisplayName();
		float Got[TYPES];
		for (int t = 0; t < TYPES; t++)
			Got[t] = pMonster->TakeDmgFactor(s_Types[t]);
		if (!Test)
		{
			SERVER_PRINT(UTIL_VarArgs("msscript_element: #%d %-16s pierce %.2f lightning %.2f fire %.2f poison %.2f cold %.2f holy %.2f\n", i, pszName, Got[0],
				Got[1], Got[2], Got[3], Got[4], Got[5]));
			continue;
		}
		for (int m = 0; m < (int)(sizeof(s_Monsters) / sizeof(s_Monsters[0])); m++)
		{
			if (!strstr(pszName, s_Monsters[m].Name))
				continue;
			Seen++;
			for (int t = 0; t < TYPES; t++)
			{
				if (s_Monsters[m].Factor[t] < 0)
					continue;
				_snprintf(What, sizeof(What) - 1, "#%d %s takes %s at %.2f (got %.2f)", i, pszName, s_Types[t], s_Monsters[m].Factor[t], Got[t]);
				What[sizeof(What) - 1] = 0;
				Check(fabs(Got[t] - s_Monsters[m].Factor[t]) < 0.001f, What);
			}
			break;
		}
	}
	if (Test)
		SERVER_PRINT(UTIL_VarArgs("msscript_element test: %d of %d pass (%d monsters checked)\n", s_Pass, s_Pass + s_Fail, Seen));
}

void MSElements_Register()
{
	static bool s_Registered;
	if (s_Registered)
		return;
	s_Registered = true;
	REG_SVR_COMMAND("msscript_element", Cmd_Element);
}
