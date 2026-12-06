// msscript: models of our own for items TS shows as something else. Classic's club, short sword and knife are held as
// TS's katana and seal knife (equip.cpp); here each is a modern object (a shock baton, a combat machete, a combat knife)
// with a first-person model (TS's arms, skeleton and animations with our weapon on them: the baton and the machete on
// the seal knife's one-handed arms, laid out as the katana's animations are numbered), a third-person model and a model
// lying on the ground. The leather armour, the apple, the three health potions, the ale and the mead are a plate
// carrier, a ration bar, a stim injector, a field medkit, a trauma kit, a canteen and an energy drink: ground model only. The files are msscript/models/ (built by its
// build.mjs, packaged by tools/package.mjs).
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>
#include "itemmodels.h"
#include <string.h>

#define TSW_KATANA 34
#define TSW_SEALKNIFE 35

struct itemmodel_t
{
	const char *Item;  // the item's script name (items/<Item>.script)
	int Stand;		   // the TS weapon it is held as (0: ground model only)
	const char *View;  // first person
	const char *Held;  // third person
	const char *World; // on the ground
	const char *Name;  // what the item is called in HAVOC 9's setting (the Classic script's name is fantasy)
	const char *Desc;  // a short plain description, 120 characters at most
	const char *Element; // the kind of damage its blows deal, Classic's name (monsters' takedmg weighs it); NULL: TS's own
};

#define M(f) "models/msscript/" f ".mdl"
static const itemmodel_t s_Table[] = {
	{"blunt_club", TSW_KATANA, M("v_baton"), M("p_baton"), M("w_baton"), "Shock Baton", "A steel baton with a charged tip. It hits hard.", "lightning"},
	{"swords_shortsword", TSW_KATANA, M("v_machete"), M("p_machete"), M("w_machete"), "Combat Machete", "A black steel machete with a polymer grip.", "slash"},
	{"smallarms_knife", TSW_SEALKNIFE, M("v_combatknife"), M("p_combatknife"), M("w_combatknife"), "Combat Knife", "A tanto knife with a serrated edge.", "pierce"},
	{"armor_leather", 0, NULL, NULL, M("w_platecarrier"), "Light Plate Carrier", "A vest of nylon webbing with pouches. It gives little protection."},
	{"health_apple", 0, NULL, NULL, M("w_ration"), "Ration Bar", "A wrapped field ration. It restores a little health."},
	{"health_mpotion", 0, NULL, NULL, M("w_stim"), "Stim Injector", "A single dose injector. It restores some health."},
	{"health_lpotion", 0, NULL, NULL, M("w_medkit"), "Field Medkit", "A hard case of dressings and sutures. It restores a good deal of health."},
	{"health_spotion", 0, NULL, NULL, M("w_traumakit"), "Trauma Kit", "A full trauma kit. It restores a large amount of health."},
	{"drink_ale", 0, NULL, NULL, M("w_canteen"), "Canteen of Rotgut", "A canteen of harsh home made spirits."},
	{"drink_mead", 0, NULL, NULL, M("w_beercan"), "Can of Beer", "A can of warm beer."},
	{"item_lockpick", 0, NULL, NULL, M("w_bypass"), "Bypass Tool", "An electronic bypass. It opens locked chests and disarms traps."},
	{"mana_faura", 0, NULL, NULL, M("w_thermalcell"), "Thermal Shield Cell", "A cell that wraps you in a burning shield for a short time."},
};
#undef M
#define TABLE_SIZE ((int)(sizeof(s_Table) / sizeof(s_Table[0])))

// What TS gives for each stand-in (reTS's ts_weapon_info.cpp), put back when the item in hand has no model of ours
static const char *StandView(int Stand) { return Stand == TSW_SEALKNIFE ? "models/v_sealknife.mdl" : "models/v_katana.mdl"; }
static const char *StandHeld(int Stand) { return Stand == TSW_SEALKNIFE ? "models/p_sealknife.mdl" : "models/p_katana.mdl"; }

// Two model paths name the same file: by the file's own name only. H9's custom hands (ts_matchmode's h9_customhands)
// send a copy of TS's view model under models/matchmode/<set>/, with the same file name (as equip.cpp's ActiveSlot)
static const char *FileOf(const char *pszPath)
{
	const char *pszSlash = pszPath ? strrchr(pszPath, '/') : NULL;
	return pszSlash ? pszSlash + 1 : (pszPath ? pszPath : "");
}
static bool SameFile(const char *a, const char *b) { return a && b && !stricmp(FileOf(a), FileOf(b)); }

static const itemmodel_t *Find(const char *pszItem)
{
	for (int i = 0; pszItem && i < TABLE_SIZE; i++)
		if (!stricmp(s_Table[i].Item, pszItem))
			return &s_Table[i];
	return NULL;
}

void MSItemModels_Precache()
{
	for (int i = 0; i < TABLE_SIZE; i++)
		for (const char *p : {s_Table[i].View, s_Table[i].Held, s_Table[i].World})
			if (p)
				PRECACHE_MODEL((char *)p);
}

const char *MSItemModels_World(const char *pszScript)
{
	const itemmodel_t *p = Find(pszScript);
	return p ? p->World : NULL;
}

bool MSItemModels_Text(const char *pszScript, const char **ppszName, const char **ppszDesc)
{
	const itemmodel_t *p = Find(pszScript);
	if (!p || !p->Name)
		return false;
	*ppszName = p->Name;
	*ppszDesc = p->Desc;
	return true;
}

const char *MSItemModels_Element(const char *pszScript)
{
	const itemmodel_t *p = Find(pszScript);
	return p ? p->Element : NULL;
}

const char *MSItemModels_ItemOfView(const char *pszView)
{
	for (int i = 0; pszView && i < TABLE_SIZE; i++)
		if (s_Table[i].View && SameFile(s_Table[i].View, pszView))
			return s_Table[i].Item;
	return NULL;
}

// Set a player's models only when they differ: TS writes its own at a weapon's deploy, which is the only time they
// change back
static void Set(edict_t *pEdict, const char *pszView, const char *pszHeld)
{
	if (strcmp(STRING(pEdict->v.viewmodel), pszView))
		pEdict->v.viewmodel = ALLOC_STRING(pszView);
	if (strcmp(STRING(pEdict->v.weaponmodel), pszHeld))
		pEdict->v.weaponmodel = ALLOC_STRING(pszHeld);
}

void MSItemModels_Hold(edict_t *pEdict, const char *pszItem, int Stand)
{
	const char *pszNow = STRING(pEdict->v.viewmodel);
	const itemmodel_t *p = Find(pszItem);
	if (p && p->View && p->Stand == Stand)
	{
		// only while TS has the stand-in out (or ours is already): never over another weapon
		if (SameFile(pszNow, StandView(Stand)) || SameFile(pszNow, p->View))
			Set(pEdict, p->View, p->Held);
		return;
	}
	// ours on the player but not wanted (another item of the same stand-in was put in hand): TS's again
	for (int i = 0; i < TABLE_SIZE; i++)
		if (s_Table[i].View && SameFile(pszNow, s_Table[i].View))
			Set(pEdict, StandView(s_Table[i].Stand), StandHeld(s_Table[i].Stand));
}
