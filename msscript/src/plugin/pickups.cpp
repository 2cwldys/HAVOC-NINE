// msscript: items lying in the world and what a map places, on an adventure map.
//
// An item on the ground is a TS info_target the plugin keeps (classname msscript_item): the item's own world model
// from its script (MODEL_WORLD, MODEL_BODY_OFS), falling as a dropped thing falls, picked up with USE while looking at it. A
// player drops one from the inventory window (h9inv drop); a map places them, and monsters, with keys on any
// entity, an info_target best:
//   msscript_item <item script>      an item lies here (swords_shortsword, armor_leather, health_apple...)
//   msscript_count <n>               that many (default 1)
//   msscript_monster <monster script> a monster stands here (monsters/zombie...), facing the entity's angles
//   msscript_side <n>                its script's H9_SIDE: the side of a faction soldier (h9/faction_soldier, guards.cpp)
//   msscript_respawn <seconds>       it comes back that long after it was taken or killed (default: never)
// A model can only be precached while the map loads: an item a map places brings its own; one dropped later lies
// as the models precached then show it, or as a bag (misc/p_misc.mdl).
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "Stats/Races.h" // RELATIONSHIP_NO: whether a monster is an enemy of players (ReportMutantKill)
#include "../character/inventory.h"
#include "../character/rolls.h"
#include "in_buttons.h"
#include "stores.h"
#include "itemmodels.h" // our own ground models for some items
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>
#include "eventlog.h" // MSEventLog_Notice: the player's lines in the event log
bool MSNote_Banner(edict_t *pEdict, const char *pszSlot, const char *pszText, int Colour, float Hold, int y); // statsheet.cpp
bool MSNote_Quiet(edict_t *pEdict); // statsheet.cpp

CBaseEntity *MSHost_Entity(int idx);
void *MSHost_Private(edict_t *pent);
void MSEquip_Leaving(CBasePlayer *pPlayer, int Cell, int Count);
void MSEquip_OnKill(CBasePlayer *pPlayer, CMSMonster *pMonster);
void MSAbility_OnKill(CBasePlayer *pPlayer); // abilities.cpp: a kill charges the super
bool MSAmmo_MonsterDied(CMSMonster *pMonster, entvars_t *pevAttacker); // ammo.cpp: adv_ maps' ammo drops
const char *MSDifficulty_HealthDrop(CMSMonster *pMonster, int &Count);	// difficulty.cpp: a kill's health item
int MSStrike_BossKind(void *pMonster);									// strike.cpp: 1 the final boss, 0 a mini-boss, -1 neither
const char *MSRoll_PickDropKind();										// rolls.cpp: a kind of gear by the drop table's weights
unsigned MSSheen_DropRoll(const msitemkind_t *pKind, int Power);		// sheen.cpp: the lowest tier of msscript_drop_draws rolls
void MSChests_MapStart();
void MSChests_Think();
bool MSChests_Use(CBasePlayer *pPlayer, const Vector &Eyes);
bool MSChests_UseCloses(CBasePlayer *pPlayer);
void MSBodies_Use(CBasePlayer *pPlayer, const Vector &Eyes); // chests.cpp: what dead monsters carried
bool MSBodies_Died(CMSMonster *pMonster);
bool MSBodies_Add(CMSMonster *pMonster, const char *pszItem, int Count);
bool MSBodies_AddRolled(CMSMonster *pMonster, const char *pszItem, unsigned Roll, unsigned State, int Owner);
int MSLoot_OwnerFor(CBasePlayer *pPlayer);			  // below: a boss's piece for this player is his alone (msscript_boss_loot 1)
bool MSLoot_MayTake(int Owner, CBasePlayer *pPlayer); // and who may take one
int MSAmmo_KindOf(CMSMonster *pMonster); // ammo.cpp: 0 fodder, 1 tough, 2 boss
extern DLL_GLOBAL bool g_fInPrecache;

#define FALLBACK_MODEL "models/misc/p_misc.mdl"
#define MAX_PICKUPS 256
#define MAX_SPOTS 128

struct pickup_t
{
	edict_t *pEdict;
	void *pPrivate; // the TS object it was given, to tell a freed and reused edict from ours
	msstring Kind;
	int Count;
	unsigned Roll; // a rolled copy's (rolls.h; Count 1), 0: plain
	unsigned State; // its wear and attachments (inventory.h MSSTATE_*; Count 1)
	int Owner;		// the only player who may take it while it lies here (MSLoot_MayTake): his userid; 0 anyone
	float NoPickupUntil; // for its dropper, a moment after the drop
	int Dropper;
	int Spot; // the map's spot it lies on, or -1
	float NextSay;
};
static pickup_t s_Pickups[MAX_PICKUPS];

// What the map placed: where, what, and when it comes back
struct spot_t
{
	Vector Origin, Angles;
	msstring Item, Monster;
	int Count;
	int Side; // msscript_side: the monster's H9_SIDE, 0 none
	float Respawn;
	unsigned Roll; // msscript_roll: this roll each time; else msscript_rolled: a new roll of that tier (RolledTier >= 0)
	int RolledTier;
	bool Taken;		 // its item or monster is gone
	float ComeBack;	 // when it comes back
	edict_t *pEdict; // the monster's
	void *pMonster;
};
static spot_t s_Spots[MAX_SPOTS];
static int s_nSpots;

// The keys as the map's entities give them, by entity, until each entity spawns
struct mark_t
{
	msstring Item, Monster;
	int Count;
	int Side;
	float Respawn;
	unsigned Roll;
	int RolledTier;
	bool Any;
};
static mark_t s_Marks[MSHOST_MAX_ENTS];
static bool s_Loading; // between the world's spawn and the server's activation: models can be precached
static msstringlist s_Precached;
static float s_NextThink;

extern void (*g_pfnMSMonsterDied)(CMSMonster *pMonster, entvars_t *pevAttacker); // msmonsterserver.cpp
static void MonsterDied(CMSMonster *pMonster, entvars_t *pevAttacker);
static int s_BeamSprite;
static const char *ModelOf(const msitemkind_t *pKind, int &Body);

void MSPickups_MapStart()
{
	for (int i = 0; i < MAX_PICKUPS; i++)
		s_Pickups[i].pEdict = NULL;
	for (int i = 0; i < MSHOST_MAX_ENTS; i++)
		s_Marks[i].Any = false;
	s_nSpots = 0;
	s_Precached.clearitems();
	s_Loading = true;
	s_NextThink = 0;
	MSChests_MapStart(); // H9Search and the stores (chests.cpp)
	g_pfnMSMonsterDied = MonsterDied; // a kill's ammo (below)
	if (MSHost_Adventure())
	{
		PRECACHE_MODEL(FALLBACK_MODEL);
		s_Precached.add(FALLBACK_MODEL);
		MSItemModels_Precache(); // itemmodels.cpp: every model of ours, ground ones included
		// Rolled gear (rolls.h): the high tiers' beam, each tier's sound
		s_BeamSprite = PRECACHE_MODEL("sprites/laserbeam.spr");
		for (int t = 0; t < MSTIERS; t++)
			PRECACHE_SOUND((char *)g_MSTiers[t].Sound);
		for (int i = 0; i < MSRoll_DropKinds(); i++) // what kills drop lies as its own model, not as a bag
			if (const msitemkind_t *pKind = MSItem_Kind(MSRoll_DropKind(i)))
			{
				int Body;
				ModelOf(pKind, Body);
			}
	}
}

// What a rolled copy looks like on the ground (rolls.cpp's table): a glow shell in its tier's colour; the light and the
// beam are sent each second (MSPickups_Think)
static void Dress(pickup_t *p)
{
	int Tier = MSRoll_Tier(p->Roll);
	edict_t *pEdict = p->pEdict;
	if (Tier < 0 || !pEdict)
		return;
	const mstier_t &T = g_MSTiers[Tier];
	if (T.Shell > 0)
	{
		pEdict->v.renderfx = kRenderFxGlowShell;
		pEdict->v.rendermode = kRenderNormal;
		pEdict->v.rendercolor = Vector((float)T.R, (float)T.G, (float)T.B);
		pEdict->v.renderamt = (float)T.Shell;
	}
}
static void Shine(pickup_t *p)
{
	int Tier = MSRoll_Tier(p->Roll);
	if (Tier < 0 || !p->pEdict)
		return;
	const mstier_t &T = g_MSTiers[Tier];
	Vector Where = p->pEdict->v.origin + Vector(0, 0, 8);
	if (T.Light > 0)
	{
		MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, Where);
		WRITE_BYTE(TE_DLIGHT);
		WRITE_COORD(Where.x);
		WRITE_COORD(Where.y);
		WRITE_COORD(Where.z);
		WRITE_BYTE(T.Light); // radius, tens of units
		WRITE_BYTE(T.R);
		WRITE_BYTE(T.G);
		WRITE_BYTE(T.B);
		WRITE_BYTE(12); // life: a little over the second until the next
		WRITE_BYTE(0);	// no decay
		MESSAGE_END();
	}
	if (T.Beam > 0 && s_BeamSprite > 0)
	{
		MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, Where);
		WRITE_BYTE(TE_BEAMPOINTS);
		WRITE_COORD(Where.x);
		WRITE_COORD(Where.y);
		WRITE_COORD(Where.z - 6);
		WRITE_COORD(Where.x);
		WRITE_COORD(Where.y);
		WRITE_COORD(Where.z + 120);
		WRITE_SHORT(s_BeamSprite);
		WRITE_BYTE(0);	// first frame
		WRITE_BYTE(10); // frame rate
		WRITE_BYTE(11); // life, tenths
		WRITE_BYTE(T.Beam); // width
		WRITE_BYTE(0);	// noise
		WRITE_BYTE(T.R);
		WRITE_BYTE(T.G);
		WRITE_BYTE(T.B);
		WRITE_BYTE(150); // brightness
		WRITE_BYTE(0);	 // scroll
		MESSAGE_END();
	}
}

static const char *ModelOf(const msitemkind_t *pKind, int &Body)
{
	msitemkind_t *k = const_cast<msitemkind_t *>(pKind);
	Body = 0;
	if (const char *pszOwn = MSItemModels_World(k->Script.c_str())) // itemmodels.cpp (precached at the map's start)
		return pszOwn;
	if (!k->WorldModel.len())
		return FALLBACK_MODEL;
	msstring Path = msstring("models/") + k->WorldModel;
	for (int i = 0; i < s_Precached.size(); i++)
		if (s_Precached[i] == Path)
		{
			Body = k->WorldBody;
			return s_Precached[i].c_str();
		}
	if (!s_Loading)
		return FALLBACK_MODEL;
	s_Precached.add(Path);
	PRECACHE_MODEL((char *)STRING(ALLOC_STRING(Path.c_str())));
	Body = k->WorldBody;
	return s_Precached[s_Precached.size() - 1].c_str();
}

static const char *NameOf(const msitemkind_t *pKind) { return const_cast<msitemkind_t *>(pKind)->Name.c_str(); }

// What Apollo RP's core reads to show it as a dropped item of its own, with the picture over it and the notice of who looks at it: noise the name its picture
// is listed under, noise1 what it is called, iuser2 how many. It answers in iuser3, the picture's entity, or -1
static void Label(pickup_t *p, const msitemkind_t *pKind)
{
	entvars_t &v = p->pEdict->v;
	v.noise = ALLOC_STRING(NameOf(pKind));
	v.noise1 = p->Roll ? ALLOC_STRING(MSRoll_Name(pKind, p->Roll).c_str()) : v.noise;
	v.iuser2 = p->Count;
	v.iuser3 = 0;
}

static pickup_t *NewPickup(const char *pszKind, int Count, const Vector &Origin, const Vector &Velocity, unsigned Roll = 0)
{
	const msitemkind_t *pKind = MSItem_Kind(pszKind);
	if (!pKind || Count < 1)
		return NULL;
	pickup_t *p = NULL;
	for (int i = 0; i < MAX_PICKUPS && !p; i++)
		if (!s_Pickups[i].pEdict)
			p = &s_Pickups[i];
	if (!p)
		return NULL;
	edict_t *pEdict = CREATE_NAMED_ENTITY(ALLOC_STRING("info_target"));
	if (FNullEnt(pEdict))
		return NULL;
	int Body;
	const char *pszModel = ModelOf(pKind, Body);
	pEdict->v.classname = ALLOC_STRING("msscript_item");
	SET_MODEL(pEdict, STRING(ALLOC_STRING(pszModel)));
	pEdict->v.body = Body;
	pEdict->v.solid = SOLID_TRIGGER;
	pEdict->v.movetype = MOVETYPE_TOSS;
	pEdict->v.takedamage = DAMAGE_NO;
	pEdict->v.angles = Vector(0, RANDOM_FLOAT(0, 360), 0);
	pEdict->v.velocity = Velocity;
	SET_SIZE(pEdict, Vector(-8, -8, 0), Vector(8, 8, 8));
	SET_ORIGIN(pEdict, Origin);
	p->pEdict = pEdict;
	p->pPrivate = pEdict->pvPrivateData;
	p->Kind = pKind->Script;
	p->Count = Roll ? 1 : Count;
	p->Roll = Roll;
	p->State = 0;
	p->Owner = 0;
	p->NoPickupUntil = 0;
	p->Dropper = 0;
	p->Spot = -1;
	p->NextSay = 0;
	Label(p, pKind);
	Dress(p);
	return p;
}

static bool Gone(pickup_t &p) { return !p.pEdict || p.pEdict->free || p.pEdict->pvPrivateData != p.pPrivate || (p.pEdict->v.flags & FL_KILLME); }

// A rolled piece of gear of this kind, rated near the player's power level: in the killed monster's body, to be searched for (the
// search window gives it with its roll); thrown up from the body only when the body cannot hold it
// Owner: the only player who may take it (MSLoot_OwnerFor), 0 anyone. Kill: a kill's drop off an adventure map, whose tier is the lowest
// of msscript_drop_draws rolls (sheen.cpp)
static void DropRolled(CMSMonster *pMonster, const char *pszDrop, CBasePlayer *pFor, const Vector &Velocity, int Owner = 0, bool Kill = false)
{
	const msitemkind_t *pKind = pszDrop ? MSItem_Kind(pszDrop) : NULL;
	unsigned Roll = !pKind ? 0 : Kill ? MSSheen_DropRoll(pKind, MSRoll_Power(pFor)) : MSRoll_New(pKind, MSRoll_Power(pFor));
	if (!Roll)
		return;
	bool InBody = MSBodies_AddRolled(pMonster, pszDrop, Roll, 0, Owner);
	pickup_t *p = InBody ? NULL : NewPickup(pszDrop, 1, pMonster->pev->origin + Vector(0, 0, 16), Velocity, Roll);
	if (p)
		p->Owner = Owner;
	if (InBody || p)
		ALERT(at_console, "msscript: %s %s a %s (rating %d) for %s\n", pMonster->DisplayName(), InBody ? "has on the body" : "drops",
			  MSRoll_Name(pKind, Roll).c_str(), MSRoll_Rating(pKind, Roll), STRING(pFor->pev->netname));
}

// A strike boss's gear (strike.cpp's info_ms_boss), on an adventure map, where an ordinary kill drops none: a mini-boss
// (final 0) one rolled piece for its killer; the final boss one for each player in the adventure, each rated by that
// player's power, all in its body (DropRolled; thrown around it only when the body cannot hold them). With msscript_boss_loot 1
// (instanced) each piece is its player's alone, the mini-boss's its killer's; 0 (shared): anyone takes any
static void BossDrops(CMSMonster *pMonster, CBasePlayer *pKiller)
{
	int Boss = MSStrike_BossKind(pMonster);
	if (Boss == 0)
		DropRolled(pMonster, MSRoll_PickDropKind(), pKiller, Vector(RANDOM_FLOAT(-50, 50), RANDOM_FLOAT(-50, 50), 180), MSLoot_OwnerFor(pKiller));
	if (Boss != 1)
		return;
	int n = 0;
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBaseEntity *pEnt = MSHost_Entity(idx);
		CBasePlayer *pPlayer = pEnt && pEnt->IsPlayer() ? (CBasePlayer *)pEnt : NULL;
		if (!pPlayer || FBitSet(pPlayer->pev->flags, FL_FAKECLIENT) || pPlayer->m_CharacterState != CHARSTATE_LOADED)
			continue;
		float Yaw = (n++ * 77.0f) * (M_PI / 180.0f); // spread round the body, so the drops do not lie on one another
		DropRolled(pMonster, MSRoll_PickDropKind(), pPlayer, Vector(cos(Yaw) * 110, sin(Yaw) * 110, 200), MSLoot_OwnerFor(pPlayer));
	}
}

// Ship fuel (items/ship_fuel), in the body: seldom, and sometimes several canisters. msscript_fuel scales the chances (100 as
// below, 0 never). Nothing where Apollo RP is not on the map: MSStore_AddItem leaves it out
static cvar_t s_Fuel = {"msscript_fuel", "100", FCVAR_SERVER};
// A strike boss's gear (BossDrops): 1 instanced, each piece its player's alone (the final boss's one for each player, the mini-boss's
// its killer's); 0 shared, anyone takes any. Registered with msscript_fuel
// Read by name: Metamod registers a copy, so the struct's own value never leaves its default
static cvar_t s_BossLoot = {"msscript_boss_loot", "1", FCVAR_SERVER};
void MSPickups_RegisterFuel() // plugin.cpp
{
	CVAR_REGISTER(&s_Fuel);
	CVAR_REGISTER(&s_BossLoot);
}

// The owner of a boss's piece for this player: his userid with msscript_boss_loot 1, so a new player in his slot is not him; 0 anyone
bool MSLoot_Instanced() { return CVAR_GET_FLOAT(s_BossLoot.name) != 0; } // msscript_guards says it too
int MSLoot_OwnerFor(CBasePlayer *pPlayer) { return MSLoot_Instanced() && pPlayer ? GETPLAYERUSERID(pPlayer->edict()) : 0; }

// Whether this player may take a piece that is Owner's (a userid; 0 anyone's): its owner, or anyone once he is not on the server
bool MSLoot_MayTake(int Owner, CBasePlayer *pPlayer)
{
	if (Owner <= 0 || (pPlayer && GETPLAYERUSERID(pPlayer->edict()) == Owner))
		return true;
	for (int idx = 1; idx <= gpGlobals->maxClients; idx++)
	{
		edict_t *pEdict = INDEXENT(idx);
		if (pEdict && !pEdict->free && (pEdict->v.flags & FL_CLIENT) && GETPLAYERUSERID(pEdict) == Owner)
			return false;
	}
	return true;
}
static void FuelDrop(CMSMonster *pMonster)
{
	static const int s_Chance[3] = {4, 10, 60}; // percent of kills: fodder, tough, boss (MSAmmo_KindOf)
	int Kind = MSAmmo_KindOf(pMonster);
	if (Kind < 0 || Kind > 2 || RANDOM_FLOAT(0, 100) >= s_Chance[Kind] * CVAR_GET_FLOAT("msscript_fuel") / 100)
		return;
	MSBodies_Add(pMonster, "ship_fuel", RANDOM_LONG(1, 4) == 1 ? RANDOM_LONG(2, 4) : 1);
}

// Grenades (items/m61_grenade: Apollo RP's "M61 Grenade"), in the body, as the fuel. msscript_grenades scales the chances
static cvar_t s_Grenades = {"msscript_grenades", "100", FCVAR_SERVER};
void MSPickups_RegisterGrenades() { CVAR_REGISTER(&s_Grenades); } // plugin.cpp
static void GrenadeDrop(CMSMonster *pMonster)
{
	static const int s_Chance[3] = {3, 10, 50}; // percent of kills: fodder, tough, boss (MSAmmo_KindOf)
	int Kind = MSAmmo_KindOf(pMonster);
	if (Kind < 0 || Kind > 2 || RANDOM_FLOAT(0, 100) >= s_Chance[Kind] * CVAR_GET_FLOAT("msscript_grenades") / 100)
		return;
	MSBodies_Add(pMonster, "m61_grenade", Kind == 2 ? 2 : 1);
}

// Food and water (items/food_*: Apollo RP's, which still hunger and thirst on a roleplay map), in a body or a chest, as the
// fuel: 6 bodies of 100 have one, and 25 chests of 100 one or two. msscript_food scales the chances (100: these, 0: never).
// Half of it is water, where Apollo RP has the Water Bottle (arp_h9_water)
static cvar_t s_Food = {"msscript_food", "100", FCVAR_SERVER};
void MSPickups_RegisterFood() { CVAR_REGISTER(&s_Food); } // plugin.cpp
static const char *FoodPick(float Percent)
{
	static const char *s_Kinds[] = {"food_soda", "food_fries", "food_hotdog", "food_hamburger"};
	if (RANDOM_FLOAT(0, 100) >= Percent * CVAR_GET_FLOAT("msscript_food") / 100)
		return NULL;
	if (CVAR_GET_FLOAT("arp_h9_water") && RANDOM_LONG(0, 1))
		return "food_water";
	return s_Kinds[RANDOM_LONG(0, ARRAYSIZE(s_Kinds) - 1)];
}
static void FoodDrop(CMSMonster *pMonster)
{
	if (const char *pszFood = FoodPick(6))
		MSBodies_Add(pMonster, pszFood, 1);
}
// A chest's store that is opened for the first time (chests.cpp)
void MSPickups_ChestFood(msstore_t *pStore)
{
	msstring Why;
	if (const char *pszFood = FoodPick(25))
		MSStore_AddItem(pStore, pszFood, RANDOM_LONG(1, 2), Why);
}

// A monster a player killed: the killer's perks and super, a strike boss's gear, a health item now and then (difficulty.cpp),
// and ammo for the special and heavy slots (ammo.cpp on an adv_ map; else the item goes into the body at the end: special one kill in
// four, heavy one in ten). Off an adv_ map a kill still has rolled gear now and then (rolls.cpp's MSRoll_PickDrop), in its body
extern void (*g_pfnMSMonsterDied)(CMSMonster *pMonster, entvars_t *pevAttacker); // msmonsterserver.cpp
void MSGore_Died(CMSMonster *pMonster); // gore.cpp
bool MSGuards_IsSoldier(CMSMonster *pMonster); // guards.cpp: Apollo RP's soldiers drop nothing and give the killer nothing
int MSAmmo_KindOf(CMSMonster *pMonster);       // ammo.cpp: 0 fodder, 1 tough, 2 boss

// Apollo RP's reputation for a kill of a mutant (ARP_H9Ranks, arp_h9_ranks_mutant and arp_h9_ranks_boss): a player killed a
// monster that is an enemy of players (botfoes.cpp's rule) and not one of Apollo RP's soldiers. Apollo RP is told
// "arp_h9_mutant_killed <player> <kind>": 0 a monster, 1 a mini-boss or a boss-sized monster, 2 the final boss, for which every
// player in play is told, as each gets his own piece of its gear. Nothing where Apollo RP's ranks are not loaded (no such cvar).
static void ReportMutantKill(CMSMonster *pMonster, entvars_t *pevAttacker)
{
	if (!pMonster || !pevAttacker || !(pevAttacker->flags & FL_CLIENT) || MSGuards_IsSoldier(pMonster) ||
		!g_engfuncs.pfnCVarGetPointer("arp_h9_ranks_mutant"))
		return;
	CBaseEntity *pKiller = pevAttacker->pContainingEntity ? (CBaseEntity *)MSHost_Private(pevAttacker->pContainingEntity) : NULL;
	if (!pKiller || !pKiller->IsPlayer() || pMonster->IRelationship(pKiller) >= RELATIONSHIP_NO)
		return;
	const int Boss = MSStrike_BossKind(pMonster);
	const int Kind = Boss == 1 ? 2 : (Boss == 0 || MSAmmo_KindOf(pMonster) == 2) ? 1 : 0;
	if (Kind != 2)
	{
		SERVER_COMMAND(UTIL_VarArgs("arp_h9_mutant_killed %d %d\n", pKiller->entindex(), Kind));
		return;
	}
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBaseEntity *pEnt = MSHost_Entity(idx);
		if (pEnt && pEnt->IsPlayer() && !FBitSet(pEnt->pev->flags, FL_FAKECLIENT))
			SERVER_COMMAND(UTIL_VarArgs("arp_h9_mutant_killed %d 2\n", idx));
	}
}

static void MonsterDied(CMSMonster *pMonster, entvars_t *pevAttacker)
{
	MSGore_Died(pMonster);
	ReportMutantKill(pMonster, pevAttacker);
	if (!MSHost_Adventure() || !pMonster || MSGuards_IsSoldier(pMonster))
		return;
	bool First = MSBodies_Died(pMonster);
	if (!pevAttacker || !(pevAttacker->flags & FL_CLIENT))
		return;
	// The killer's rolled gear's perks (equip.cpp), then on an adv_ map a strike boss's gear; elsewhere now and then a
	// rolled piece of gear (rolls.cpp's drop table), rated near the killer's power level: in the body (DropRolled)
	CBaseEntity *pKiller = pevAttacker->pContainingEntity ? (CBaseEntity *)MSHost_Private(pevAttacker->pContainingEntity) : NULL;
	bool Adventure = MSHost_Mode() == MSMODE_ADVENTURE; // an adv_ map: a kill drops no gear (below)
	if (pKiller && pKiller->IsPlayer())
	{
		CBasePlayer *pPlayer = (CBasePlayer *)pKiller;
		MSEquip_OnKill(pPlayer, pMonster);
		MSAbility_OnKill(pPlayer);
		if (Adventure)
			BossDrops(pMonster, pPlayer);
		else if (const char *pszDrop = MSRoll_PickDrop())
			DropRolled(pMonster, pszDrop, pPlayer, Vector(RANDOM_FLOAT(-50, 50), RANDOM_FLOAT(-50, 50), 180), 0, true);
	}
	if (Adventure && First) // a health item now and then, in its body (difficulty.cpp's table, by the monster's kind)
	{
		int Count = 0;
		const char *pszHealth = MSDifficulty_HealthDrop(pMonster, Count);
		bool InBody = pszHealth && Count > 0 && MSBodies_Add(pMonster, pszHealth, Count);
		for (int i = 0; pszHealth && !InBody && i < Count; i++)
			NewPickup(pszHealth, 1, pMonster->pev->origin + Vector(0, 0, 16), Vector(RANDOM_FLOAT(-70, 70), RANDOM_FLOAT(-70, 70), 170));
		if (pszHealth && Count > 0)
			ALERT(at_console, "msscript: %s %s %d %s\n", pMonster->DisplayName(), InBody ? "has on the body" : "drops", Count, pszHealth);
	}
	if (Adventure && First)
	{
		FuelDrop(pMonster);
		GrenadeDrop(pMonster);
		FoodDrop(pMonster);
	}
	if (MSAmmo_MonsterDied(pMonster, pevAttacker)) // an adv_ map's ammo is ammo.cpp's; the drop below stays on the others
		return;
	struct
	{
		const char *Kind;
		int Chance, Least, Most;
	} Drops[] = {{"ammo_special", 25, 6, 12}, {"ammo_heavy", 10, 30, 60}};
	for (int i = 0; i < 2; i++)
		if (RANDOM_LONG(1, 100) <= Drops[i].Chance)
		{
			// in the body, to be searched for; thrown up from it only when the body cannot hold it
			int Count = RANDOM_LONG(Drops[i].Least, Drops[i].Most);
			if (!First || !MSBodies_Add(pMonster, Drops[i].Kind, Count))
				NewPickup(Drops[i].Kind, Count, pMonster->pev->origin + Vector(0, 0, 16), Vector(RANDOM_FLOAT(-60, 60), RANDOM_FLOAT(-60, 60), 160));
		}
}

// A spot's item or monster, now
static void Fill(int iSpot)
{
	spot_t &s = s_Spots[iSpot];
	s.Taken = false;
	s.ComeBack = 0;
	if (s.Item.len())
	{
		// a rolled spot: the roll it names, or a new one of its tier each time
		unsigned Roll = s.Roll ? s.Roll : s.RolledTier >= 0 ? MSRoll_New(MSItem_Kind(s.Item), (g_MSTiers[s.RolledTier].RatingLo + g_MSTiers[s.RolledTier].RatingHi) / 2, s.RolledTier) : 0;
		pickup_t *p = NewPickup(s.Item, s.Count, s.Origin, g_vecZero, Roll);
		if (p)
			p->Spot = iSpot;
		else
			s.Taken = true;
	}
	else if (s.Monster.len())
	{
		CMSMonster *pMonster = MSHost_SpawnMonster(s.Monster, s.Origin, s.Angles);
		s.pMonster = pMonster;
		s.pEdict = pMonster ? pMonster->edict() : NULL;
		if (!pMonster)
			s.Taken = true;
		else if (s.Side)
			pMonster->SetScriptVar("H9_SIDE", s.Side);
	}
}

// The map's keys (Metamod's KeyValue, before the game's): ours are kept, and the game never sees them
bool MSPickups_KeyValue(edict_t *pEdict, KeyValueData *pkvd)
{
	if (!pkvd || !pkvd->szKeyName || strnicmp(pkvd->szKeyName, "msscript_", 9))
		return false;
	int idx = ENTINDEX(pEdict);
	if (idx <= 0 || idx >= MSHOST_MAX_ENTS)
		return false;
	mark_t &m = s_Marks[idx];
	if (!m.Any)
	{
		m.Item = m.Monster = "";
		m.Count = 1;
		m.Side = 0;
		m.Respawn = 0;
		m.Roll = 0;
		m.RolledTier = -1;
		m.Any = true;
	}
	const char *k = pkvd->szKeyName + 9, *v = pkvd->szValue ? pkvd->szValue : "";
	if (!stricmp(k, "item"))
		m.Item = v;
	else if (!stricmp(k, "count"))
		m.Count = max(1, atoi(v));
	else if (!stricmp(k, "monster"))
		m.Monster = v;
	else if (!stricmp(k, "side"))
		m.Side = atoi(v);
	else if (!stricmp(k, "respawn"))
		m.Respawn = max(0.0f, (float)atof(v));
	else if (!stricmp(k, "roll")) // rolled gear (rolls.h): this exact roll, as a number
		m.Roll = MSRoll_Tier((unsigned)strtoul(v, NULL, 0)) >= 0 ? (unsigned)strtoul(v, NULL, 0) : 0;
	else if (!stricmp(k, "rolled")) // a new roll of this tier each time: 0..4 or its name (worn, sound, fine, prized, singular)
	{
		m.RolledTier = isdigit((unsigned char)v[0]) ? atoi(v) : -1;
		for (int t = 0; t < MSTIERS && m.RolledTier < 0; t++)
			if (!stricmp(v, g_MSTiers[t].Name))
				m.RolledTier = t;
		if (m.RolledTier >= MSTIERS)
			m.RolledTier = -1;
	}
	pkvd->fHandled = TRUE;
	return true;
}

// An entity spawns (Metamod's Spawn, before the game's): one with our keys becomes a spot. Its monster is precached
// now, while the engine takes precaches, and comes at the server's activation with the items
void MSPickups_Spawn(edict_t *pEdict)
{
	int idx = ENTINDEX(pEdict);
	if (idx <= 0 || idx >= MSHOST_MAX_ENTS || !s_Marks[idx].Any)
		return;
	mark_t &m = s_Marks[idx];
	m.Any = false;
	if (!MSHost_Adventure() || s_nSpots >= MAX_SPOTS || (!m.Item.len() && !m.Monster.len()))
		return;
	if (m.Item.len() && !MSItem_Kind(m.Item))
	{
		ALERT(at_console, "msscript: the map places %s, which is no item script\n", m.Item.c_str());
		return;
	}
	spot_t &s = s_Spots[s_nSpots++];
	s.Origin = pEdict->v.origin;
	s.Angles = pEdict->v.angles;
	s.Item = m.Item;
	s.Monster = m.Item.len() ? msstring("") : m.Monster;
	s.Count = m.Count;
	s.Side = m.Side;
	s.Respawn = m.Respawn;
	bool Rolls = MSRoll_Rollable(MSItem_Kind(m.Item));
	s.Roll = Rolls ? m.Roll : 0;
	s.RolledTier = Rolls && !m.Roll ? m.RolledTier : -1;
	s.Taken = true;
	s.ComeBack = 0;
	s.pEdict = NULL;
	s.pMonster = NULL;
	if (s.Item.len())
	{
		int Body;
		ModelOf(MSItem_Kind(s.Item), Body); // its model, precached
	}
	else
	{
		g_fInPrecache = true; // as the map's start precaches each monster (world.cpp)
		MSHost_SpawnMonster(s.Monster, g_vecZero, g_vecZero);
		g_fInPrecache = false;
	}
}

// The server is up: no more precaching; what the map placed appears
void MSPickups_Activate()
{
	s_Loading = false;
	if (!MSHost_Adventure())
		return;
	int Items = 0, Monsters = 0;
	for (int i = 0; i < s_nSpots; i++)
	{
		Fill(i);
		if (!s_Spots[i].Taken)
			(s_Spots[i].Item.len() ? Items : Monsters)++;
	}
	if (s_nSpots)
		ALERT(at_console, "msscript: the map's %d spots: %d items and %d monsters there\n", s_nSpots, Items, Monsters);
}

// A player who can take things: alive, and one of ours
static CBasePlayer *Taker(edict_t *pEdict)
{
	int idx = ENTINDEX(pEdict);
	CBaseEntity *pEnt = idx >= 1 && idx <= gpGlobals->maxClients ? MSHost_Entity(idx) : NULL;
	if (!pEnt || !pEnt->IsPlayer() || pEdict->v.deadflag != DEAD_NO || pEdict->v.health <= 0)
		return NULL;
	if (((CBasePlayer *)pEnt)->m_CharacterState != CHARSTATE_LOADED)
	{
		// No character chosen yet: nothing taken would be kept (character.cpp), so nothing is taken
		static float s_NextSay[MAXPLAYERS + 1];
		if (idx <= MAXPLAYERS && gpGlobals->time >= s_NextSay[idx])
		{
			s_NextSay[idx] = gpGlobals->time + 3.0f;
			MSEventLog_Notice(pEdict, MSLOG_UNABLE, "Choose a character before picking things up");
		}
		return NULL;
	}
	return (CBasePlayer *)pEnt;
}

// A rolled copy taken (from the ground here, from a chest in chests.cpp): its name in its tier's colour with its rating,
// and its tier's sound (rolls.cpp's table)
void MSPickups_AnnounceRolled(CBasePlayer *pPlayer, const msitemkind_t *pKind, unsigned Roll)
{
	int Tier = MSRoll_Tier(Roll);
	if (Tier < 0 || !pKind)
		return;
	const mstier_t &T = g_MSTiers[Tier];
	msstring Text = msstring("You pick up the ") + MSRoll_Name(pKind, Roll) + UTIL_VarArgs(" (%d)", MSRoll_Rating(pKind, Roll));
	hudtextparms_t htp;
	memset(&htp, 0, sizeof(htp));
	htp.x = -1;
	htp.y = 0.62f;
	htp.channel = 4;
	htp.r1 = T.R, htp.g1 = T.G, htp.b1 = T.B, htp.a1 = 255;
	htp.fadeinTime = 0.05f;
	htp.fadeoutTime = 0.8f;
	htp.holdTime = Tier >= MSTIER_PRIZED ? 4.0f : 2.5f;
	if (!MSNote_Banner(pPlayer->edict(), "ms.pickup", Text.c_str(), (T.R << 16) | (T.G << 8) | T.B, htp.holdTime, 620))
		UTIL_HudMessage(pPlayer, htp, Text.c_str());
	if (MSEventLog_Supported(pPlayer->edict()) && !MSNote_Quiet(pPlayer->edict())) // the event log keeps it too, where the banner does not do (the console line below is every game's)
		MSEventLog_Send(pPlayer->edict(), Tier >= MSTIER_PRIZED ? MSLOG_BLUE : MSLOG_NORMAL, Text.c_str());
	CLIENT_PRINTF(pPlayer->edict(), print_console, (Text + ". " + MSRoll_Desc(pKind, Roll) + "\n").c_str());
	EMIT_SOUND_DYN2(pPlayer->edict(), CHAN_ITEM, T.Sound, 1.0f, ATTN_NORM, 0, PITCH_NORM);
	ALERT(at_console, "msscript: %s takes a %s (rating %d, roll 0x%08x)\n", STRING(pPlayer->pev->netname), MSRoll_Name(pKind, Roll).c_str(), MSRoll_Rating(pKind, Roll), Roll);
}

// As much of an item as the character can carry
static void Take(pickup_t *p, CBasePlayer *pPlayer)
{
	edict_t *pEdict = pPlayer->edict();
	const msitemkind_t *pKind = MSItem_Kind(p->Kind);
	if (!MSLoot_MayTake(p->Owner, pPlayer))
	{
		MSEventLog_Notice(pEdict, MSLOG_UNABLE, "That is another player's");
		return;
	}
	if (p->Roll || p->State)
	{
		if (!pKind || MSInv_GiveRolled(pPlayer, p->Kind, p->Roll, p->State) < 0)
		{
			MSEventLog_Notice(pEdict, MSLOG_UNABLE, "You cannot carry any more");
			return;
		}
		MSPickups_AnnounceRolled(pPlayer, pKind, p->Roll);
		p->Count = 0;
	}
	else
	{
	int Got = pKind && pPlayer->m_Inventory.size() ? MSInv_Give(pPlayer, p->Kind, p->Count) : 0;
	if (!Got)
	{
		MSEventLog_Notice(pEdict, MSLOG_UNABLE, "You cannot carry any more");
		return;
	}
	p->Count -= Got;
	p->pEdict->v.iuser2 = p->Count;
	MSEventLog_Notice(pEdict, MSLOG_NORMAL, Got > 1 ? UTIL_VarArgs("You pick up %d %s", Got, NameOf(pKind)) : UTIL_VarArgs("You pick up the %s", NameOf(pKind)));
	EMIT_SOUND_DYN2(pEdict, CHAN_ITEM, "items/9mmclip1.wav", 1.0f, ATTN_NORM, 0, PITCH_NORM);
	}
	if (p->Count <= 0)
	{
		if (p->Spot >= 0 && p->Spot < s_nSpots)
			s_Spots[p->Spot].Taken = true;
		p->pEdict->v.flags |= FL_KILLME;
		p->pEdict = NULL;
	}
}

// A player touches an item: nothing is taken (as in Classic, an inventory would fill with whatever was walked
// over), only said how to take it, now and then
static float s_NextHint[MAXPLAYERS + 1];
bool MSPickups_Touch(edict_t *pTouched, edict_t *pOther)
{
	pickup_t *p = NULL;
	for (int i = 0; i < MAX_PICKUPS && !p; i++)
		if (s_Pickups[i].pEdict == pTouched && !Gone(s_Pickups[i]))
			p = &s_Pickups[i];
	if (!p)
		return false;
	int idx = ENTINDEX(pOther);
	// Apollo RP has seen it and names it to who looks at it (Label; arp_h9_itemhover 0: it does not)
	if ((pTouched->v.iuser3 && CVAR_GET_FLOAT("arp_h9_itemhover") != 0) || !Taker(pOther) || idx > MAXPLAYERS || gpGlobals->time < s_NextHint[idx])
		return true;
	s_NextHint[idx] = gpGlobals->time + 3.0f;
	const msitemkind_t *pKind = MSItem_Kind(p->Kind);
	CBasePlayer *pToucher = Taker(pOther);
	// H9: H9's banner, the centre line only for a game without it
	std::string Hint;
	if (pKind && !MSLoot_MayTake(p->Owner, pToucher))
		Hint = std::string(MSRoll_Name(pKind, p->Roll).c_str()) + ": another player's";
	else if (pKind)
		Hint = p->Count > 1 ? std::string(UTIL_VarArgs("%d %s: USE to pick up", p->Count, NameOf(pKind))) : std::string(MSRoll_Name(pKind, p->Roll).c_str()) + ": USE to pick up";
	if (!Hint.empty() && !MSNote_Banner(pOther, "ms.pickup", Hint.c_str(), 0xE6E6E6, 2.5f, 620))
		CLIENT_PRINTF(pOther, print_center, (Hint + "\n").c_str());
	return true;
}

// Every frame: a player who presses USE takes the item looked at, within reach (Classic's pickup), or the one
// at their feet; else uses the chest looked at, or searches the body (chests.cpp)
static bool s_UseWasDown[MAXPLAYERS + 1];
void MSPickups_Frame()
{
	if (!MSHost_Adventure() || s_Loading)
		return;
	MSChests_Think();
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		edict_t *pEdict = INDEXENT(idx);
		bool Down = pEdict && !pEdict->free && (pEdict->v.button & IN_USE);
		bool Pressed = Down && !s_UseWasDown[idx];
		s_UseWasDown[idx] = Down;
		CBasePlayer *pPlayer = Pressed ? Taker(pEdict) : NULL;
		if (!pPlayer || MSChests_UseCloses(pPlayer))
			continue;
		UTIL_MakeVectors(pEdict->v.v_angle);
		Vector Eyes = pEdict->v.origin + pEdict->v.view_ofs;
		pickup_t *pBest = NULL;
		float BestScore = 0;
		for (int i = 0; i < MAX_PICKUPS; i++)
		{
			pickup_t &p = s_Pickups[i];
			if (!p.pEdict || Gone(p) || (idx == p.Dropper && gpGlobals->time < p.NoPickupUntil) || !MSLoot_MayTake(p.Owner, pPlayer))
				continue;
			Vector To = p.pEdict->v.origin + Vector(0, 0, 4) - Eyes;
			float Dist = To.Length();
			if (Dist > 112)
				continue;
			float Facing = Dist > 1 ? DotProduct(To / Dist, gpGlobals->v_forward) : 1;
			bool AtFeet = (p.pEdict->v.origin - pEdict->v.origin).Make2D().Length() < 40;
			if (Facing < 0.85f && !AtFeet)
				continue;
			TraceResult tr; // nothing solid between: not through a wall or the table
			UTIL_TraceLine(Eyes, p.pEdict->v.origin + Vector(0, 0, 4), ignore_monsters, pEdict, &tr);
			if (tr.flFraction < 1 && tr.pHit != p.pEdict)
				continue;
			float Score = Facing - Dist / 1000;
			if (!pBest || Score > BestScore)
				pBest = &p, BestScore = Score;
		}
		if (pBest)
			Take(pBest, pPlayer);
		else if (!MSChests_Use(pPlayer, Eyes))
			MSBodies_Use(pPlayer, Eyes);
	}
}

// strike.cpp's supply cache: items lying here (a health item that did not fit in the inventory)
bool MSPickups_Place(const char *pszKind, int Count, const Vector &Origin)
{
	return NewPickup(pszKind, Count, Origin, Vector(0, 0, 120)) != NULL;
}

// chests.cpp: a rolled copy left in a body that went before its time, as it is, and still its owner's alone (0 anyone's)
bool MSPickups_PlaceRolled(const char *pszKind, unsigned Roll, unsigned State, const Vector &Origin, int Owner)
{
	pickup_t *p = NewPickup(pszKind, 1, Origin, Vector(0, 0, 120), Roll);
	if (p)
		p->State = State, p->Owner = Owner;
	return p != NULL;
}

// "h9inv drop <cell> <count>": the items fall in front of the player
bool MSPickups_Drop(CBasePlayer *pPlayer, int Cell, int Count, msstring &Why)
{
	if (Cell < 0 || Cell >= pPlayer->m_Inventory.size() || pPlayer->m_Inventory[Cell].Count < 1)
	{
		Why = "There is nothing there.";
		return false;
	}
	if (pPlayer->pev->deadflag != DEAD_NO || pPlayer->pev->health <= 0)
	{
		Why = "Not while dead.";
		return false;
	}
	CBasePlayer::invcell_t &c = pPlayer->m_Inventory[Cell];
	if (c.Count <= c.Shared)
	{
		Why = "That stays with you on this map."; // Apollo RP has it, and does not hear of the drop
		return false;
	}
	Count = max(1, min(Count, c.Count - c.Shared));
	UTIL_MakeVectors(Vector(0, pPlayer->pev->v_angle.y, 0));
	Vector Origin = pPlayer->pev->origin + gpGlobals->v_forward * 24 + Vector(0, 0, 16);
	pickup_t *p = NewPickup(c.Kind, Count, Origin, gpGlobals->v_forward * 160 + Vector(0, 0, 80), c.Roll); // a rolled copy keeps its roll
	if (!p)
	{
		Why = "There is no room for it here.";
		return false;
	}
	p->State = c.State;
	p->Dropper = pPlayer->entindex();
	p->NoPickupUntil = gpGlobals->time + 1.5f;
	MSEquip_Leaving(pPlayer, Cell, Count);
	MSInv_TakeCell(pPlayer, Cell, Count);
	return true;
}

// Once a second: a taken spot comes back when its time is up; a killed monster's spot starts its wait
void MSPickups_Think()
{
	if (!MSHost_Adventure() || s_Loading || gpGlobals->time < s_NextThink)
		return;
	s_NextThink = gpGlobals->time + 1.0f;
	for (int i = 0; i < MAX_PICKUPS; i++)
		if (s_Pickups[i].pEdict && Gone(s_Pickups[i]))
		{
			if (s_Pickups[i].Spot >= 0)
				s_Spots[s_Pickups[i].Spot].Taken = true;
			s_Pickups[i].pEdict = NULL;
		}
		else if (s_Pickups[i].pEdict && s_Pickups[i].Roll)
			Shine(&s_Pickups[i]); // a rolled copy's light and beam, for the next second
	for (int i = 0; i < s_nSpots; i++)
	{
		spot_t &s = s_Spots[i];
		if (s.Monster.len() && !s.Taken)
		{
			CBaseEntity *pNow = s.pEdict && !s.pEdict->free ? (CBaseEntity *)MSHost_Private(s.pEdict) : NULL;
			if (!pNow || (void *)pNow != s.pMonster || !pNow->IsAlive())
				s.Taken = true, s.pEdict = NULL, s.pMonster = NULL;
		}
		if (!s.Taken || s.Respawn <= 0)
			continue;
		if (!s.ComeBack)
			s.ComeBack = gpGlobals->time + s.Respawn;
		else if (gpGlobals->time >= s.ComeBack)
			Fill(i);
	}
}

// msscript_loot <player index|all> [<tier: 0..4 or worn, sound, fine, prized, singular>] [<item script>]: a rolled copy
// falls in front of the player, as a kill's drop (rolls.h): the tier rolled by the player's power when none is named, the
// item one of the drop table's when none is named. For trying the tiers' looks on the ground
void MSPickups_CmdLoot() // registered by plugin.cpp
{
	if (CMD_ARGC() < 2)
	{
		SERVER_PRINT("usage: msscript_loot <player index|all> [<tier 0-4 or name>] [<item script>]\n");
		return;
	}
	if (!MSHost_Adventure() || s_Loading)
	{
		SERVER_PRINT("msscript_loot: no adventure on this map\n");
		return;
	}
	int Tier = -1;
	if (CMD_ARGC() >= 3)
	{
		const char *v = CMD_ARGV(2);
		Tier = isdigit((unsigned char)v[0]) ? atoi(v) : -1;
		for (int t = 0; t < MSTIERS && Tier < 0; t++)
			if (!stricmp(v, g_MSTiers[t].Name))
				Tier = t;
		if (Tier >= MSTIERS)
			Tier = -1;
	}
	const char *pszItem = CMD_ARGC() >= 4 ? CMD_ARGV(3) : NULL;
	bool All = !stricmp(CMD_ARGV(1), "all");
	int One = atoi(CMD_ARGV(1));
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		if (!All && idx != One)
			continue;
		CBaseEntity *pEnt = MSHost_Entity(idx);
		if (!pEnt || !pEnt->IsPlayer())
			continue;
		CBasePlayer *pPlayer = (CBasePlayer *)pEnt;
		const char *pszKind = pszItem ? pszItem : MSRoll_DropKind(RANDOM_LONG(0, 63) % max(1, MSRoll_DropKinds()));
		const msitemkind_t *pKind = pszKind ? MSItem_Kind(pszKind) : NULL;
		unsigned Roll = MSRoll_New(pKind, MSRoll_Power(pPlayer), Tier);
		if (!Roll)
		{
			SERVER_PRINT(UTIL_VarArgs("msscript_loot: %s is no item that rolls (a weapon or armour that does not stack)\n", pszKind ? pszKind : "?"));
			return;
		}
		UTIL_MakeVectors(Vector(0, pPlayer->pev->v_angle.y, 0));
		Vector Origin = pPlayer->pev->origin + gpGlobals->v_forward * 64 + Vector(0, 0, 16);
		if (NewPickup(pszKind, 1, Origin, gpGlobals->v_forward * 60 + Vector(0, 0, 100), Roll))
			SERVER_PRINT(UTIL_VarArgs("msscript: a %s (rating %d, roll 0x%08x) for %s: %s\n", MSRoll_Name(pKind, Roll).c_str(), MSRoll_Rating(pKind, Roll), Roll,
				STRING(pPlayer->pev->netname), MSRoll_Desc(pKind, Roll).c_str()));
	}
}
