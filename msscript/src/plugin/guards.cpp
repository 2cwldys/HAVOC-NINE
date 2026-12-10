// msscript: Apollo RP's soldiers (arp_h9_guards, a cvar of Apollo RP's; this file only reads it). Each is a body of msscript's
// (scripts/h9/soldier.script) in a side's player model: a guard at a post of a town, or a hunter sent after a wanted player.
// Apollo RP says where the posts are and whom each side shoots; the soldiers do the rest.
//
// The server's console, from Apollo RP:
//   msscript_guard_post <n> <x> <y> <z> <yaw> <side> <model> [count]   post n (1 to 64): a standing player's origin, the way the
//       soldiers face, their side, their player model, how many (1 to 4, default 1). Sent again with other values, the post
//       changes: its living soldiers take the new side and model where they stand, and go to its new place
//   msscript_guard_post <n> off     its soldiers walk off and go once nobody sees them
//   msscript_hunt <player> <side> <count> <model>   that many soldiers (1 to 6) of the side come where the player does not see
//       them, and go after him
//   msscript_hunt_end <player>      his hunters walk off and go once nobody sees them
// Sides are Apollo RP's: 1 the Middle Sea Republic, 2 the Insurrection, 3 the Proletarians, 100 and over a player-made faction.
// A model that was not precached as the map started is not worn: one of the side's list is (arp_h9_models_msr, _ins, _pro).
//
// Every soldier's body: noise1 ms_guard (Apollo RP's marks and RCBot find it by that), team its side, iuser3 its post (0: a
// hunter), iuser4 the player a hunter goes after (0: a guard). Its race (hguard) is no enemy of players, so botfoes.cpp leaves
// it unmarked; it fights the mutants by itself.
//
// WHOM IT SHOOTS. arp_h9_guard_foes, "side:id,id;side:id,...", has for each side the players and bots it shoots, as Apollo RP
// lists them. Every GD_AIM seconds each guard takes the nearest it sees within arp_h9_guard_range (guards_calc.h): its
// script's H9_FOE is set to him and npcatk_settarget called; the script drops any other player its AI would take. One no
// longer listed is dropped. A guard farther than arp_h9_guard_chase from its post gives up and goes back. A hunter takes
// the player it was sent after, and whoever hurt it in the last GD_STRUCK seconds; while it does not see him it walks the
// map's net of points to him (lurkers.h).
//
// ITS GUN. The script fires; a round that hits a player comes here (msscript_guard_shot <soldier> <player>) and hurts him by
// arp_h9_guard_damage: arp_h9_guard_damage_mode 0 as a player's shot (TS's own damage, MSHost_PlayerHurt), 1 as a
// monster's blow (MSHost_PlayerTakeDamage: the difficulty, armour, class and shield cut it). arp_h9_guard_gunmodel 1 puts
// arp_h9_guard_gun in its hand: an entity that follows the body (MOVETYPE_FOLLOW; the client fits it to the bones).
//
// WHAT APOLLO RP HEARS. arp_h9_guard_hurt <side> <attacker>: a player hurt a soldier (once in GD_TELL seconds for each
// attacker and soldier). arp_h9_guard_killed <side> <x> <y> <z> <killer> <hunted>: a soldier died (killer: the player, or
// the one who threw it, 0 for none; hunted: a hunter's player, 0 for a guard). arp_h9_guard_gone <side> <hunted>: a hunter
// went without dying and without msscript_hunt_end (it could reach nobody, was stuck, or its player died or left).
//
// A dead guard is back after arp_h9_guard_respawn seconds (a fifth more or less) once nobody sees its post. A soldier far from
// its post or stuck is put back there while nobody sees it. A soldier's death gives no experience and drops nothing
// (pickups.cpp). arp_h9_guards 0 takes every soldier away at once; the posts are kept for when it is 1 again.
//
// FACTION AI (arp_h9_factionai, a cvar of Apollo RP's): faction soldiers with no post (scripts/h9/faction_soldier.script), which walk
// about, fight the mutants and their side's foes, and follow, stay or hold fire on a player's order. See FACTION AI below.
//   msscript_soldier <side> <x> <y> <z> [count] ["model"]   that many (1 to 6) about a standing player's origin
//   msscript_soldiers_clear [side]                         every faction soldier (of the side) goes at once
//   msscript_soldier_order <soldier> <order> <player>       follow, stay, free, disengage, engage (ORDERS, below)
//   msscript_soldiers_alive                                 a cvar: "side:count;side:count", the living ones, once a second
//
// The server's console: msscript_guards lists the posts, the soldiers and the faction soldiers.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "mshost.h"
#undef vector
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>
#include <string>
#include <vector>
#include <algorithm>
#include "lurkers.h"
#include "guards_calc.h"

CBaseEntity *MSHost_Entity(int idx);
extern void (*g_pfnMSMonsterDied)(CMSMonster *pMonster, entvars_t *pevAttacker); // msmonsterserver.cpp
extern DLL_GLOBAL bool g_fInPrecache;

#define GD_SCRIPT "h9/soldier"
#define GD_MARK "ms_guard"
#define GD_DEFAULT_MODEL "models/player/proletarian/proletarian.mdl" // the script's own
#define GD_POSTS 64
#define GD_EACH 4			// soldiers at a post
#define GD_MID 36.0f		// a player model's origin over its feet
#define GD_TICK 0.1f		// between two steps of each soldier
#define GD_AIM 0.3f			// between two looks for its foes
#define GD_WAKE 1.0f		// its script has set itself up this long after the spawn
#define GD_HOME 64.0f		// within this it is at its place
#define GD_STUCK 12.0f		// seconds without getting nearer on its way back
#define GD_FORCE 60.0f		// seconds it waits to be put back unseen
#define GD_LEAVE 30.0f		// a soldier that walks off goes after this long, seen or not
#define GD_TELL 3.0f		// arp_h9_guard_hurt: once in this long for an attacker
#define GD_NEAR_EYES 300.0f // a person this near sees it, wall or not
#define GD_HUNT_EACH 6		// hunters one msscript_hunt sends
#define GD_HUNT_MAX 32		// hunters alive at once
#define GD_HUNT_NEAR 700.0f // where a hunter comes: this far from its player at least
#define GD_HUNT_FAR 2400.0f // and at most
#define GD_HUNT_ALONE 120.0f // seconds a hunter may be unseen and unable to reach anybody
#define GD_HUNT_STUCK 45.0f // seconds unseen without coming nearer
#define GD_STRUCK 15.0f		// seconds one who hurt a hunter is its foe
#define GD_PATH 48
#define GD_FOES 128
#define GD_LOOKS 6			// models of each side precached on a map
#define GD_ARPCFG "addons/amxmodx/configs/arp/arp.cfg"
#define FA_SCRIPT "h9/faction_soldier" // a faction soldier (FACTION AI, below)
#define FA_EACH 6			// faction soldiers one msscript_soldier makes
#define FA_LOOK 1.0f		// between two looks for bodies of faction soldiers to take up
#define FA_CLOSE 150.0f		// a follower this near its leader stands
#define FA_BEHIND 80.0f		// a follower left behind is put this far behind him
#define FA_LOST 6.0f		// seconds a follower may be out of its leader's sight before it is put behind him

enum
{
	GD_GUARDING = 0,
	GD_FIGHTING,
	GD_RETURNING,
	GD_HUNTING,
	GD_LEAVING,
	GD_DEAD
};
static const char *s_StateName[] = {"at its post", "fighting", "going back", "hunting", "walking off", "dead"};

struct post_t
{
	bool Used;
	Vector At; // a standing player's origin
	float Yaw;
	int Side;
	std::string Model; // as Apollo RP named it
	int Count;
};
static post_t s_Posts[GD_POSTS + 1];

struct soldier_t
{
	EHANDLE Body;
	edict_t *pGun; // the gun in its hand, and its edict's serial number
	int GunSerial;
	int Post, Slot; // its post and its place there; Post 0: a hunter
	int Hunted;		// a hunter's player
	int Side;
	std::string Wears;
	int State;
	Vector Home; // a guard's place, a hunter's start
	float Yaw;
	float Until;	 // a dead guard's return, the end of a walk off
	float Since;	 // when it last got nearer to its place
	float Best;		 // the nearest it has been on the way
	float Away;		 // since when it waits to be put back unseen; 0: it does not
	float Health;	 // at the last step
	float NextAim;	 // its next look for foes
	float NextPath;	 // a hunter's next way
	float LastSaw;	 // when it last saw its foe
	float Company;	 // a hunter: when it was last seen or could reach somebody
	float BestWalk, BestAt; // a hunter: the shortest way it has had, and when
	int Target;		 // the foe Apollo RP's list gave it, 0: none
	bool Woke;		 // its script's home is set
	bool Fresh;		 // a new place: it comes at once, seen or not
	bool Returning;	 // a guard gave up a chase
	bool Ended;		 // a hunter is walking off by msscript_hunt_end
	bool Remove;
	int Leader;		 // a faction soldier: the player it follows, 0: none
	float LeaderSaw; // when it last saw him
	bool Staying;	 // a faction soldier holds where it stands
	bool HoldFire;	 // a faction soldier fights nobody (disengaged)
	short Path[GD_PATH];
	int nPath, AtPath;
	float HurtAt[MAXPLAYERS + 1];	// when each attacker was told
	float StruckAt[MAXPLAYERS + 1]; // when each last hurt it
};
static std::vector<soldier_t> s_Men;
static std::vector<soldier_t> s_Free; // the faction soldiers (FACTION AI, below)
static std::vector<EHANDLE> s_Fallen; // bodies whose mark goes once pickups.cpp has seen it
static std::vector<std::string> s_Models[3]; // the precached models of arp_h9_models_msr, _ins and _pro
static std::string s_Gun;					 // the precached gun, "": none
static bool s_Ready;						 // the script was precached on this map
static bool s_Was, s_Told;
static float s_NextTick;
static string_t s_Mark;
static void (*s_pfnNextDied)(CMSMonster *pMonster, entvars_t *pevAttacker);

static float CvarNum(const char *pszName, float Default)
{
	cvar_t *pCvar = CVAR_GET_POINTER(pszName);
	return pCvar ? pCvar->value : Default;
}

static const char *CvarText(const char *pszName, const char *pszDefault)
{
	cvar_t *pCvar = CVAR_GET_POINTER(pszName);
	return pCvar && pCvar->string && *pCvar->string ? pCvar->string : pszDefault;
}

static bool On()
{
	return MSHost_MapStarted() && s_Ready && CvarNum("arp_h9_guards", 1) != 0;
}

static const char *SideName(int Side)
{
	return Side == 1 ? "Middle Sea Republic soldier" : Side == 2 ? "Insurrection soldier" : Side == 3 ? "Proletarian soldier" : "Faction soldier";
}

static bool FileThere(const char *pszPath)
{
	int Size = 0;
	byte *pFile = LOAD_FILE_FOR_ME((char *)pszPath, &Size);
	if (!pFile)
		return false;
	FREE_FILE(pFile);
	return true;
}

// A setting of Apollo RP's arp.cfg, as the file has it: for the server's first map, whose precache comes before Apollo RP registers its cvars
static std::string ArpCfgValue(const char *pszName)
{
	int Size = 0;
	byte *pFile = LOAD_FILE_FOR_ME((char *)GD_ARPCFG, &Size);
	if (!pFile)
		return "";
	std::string Text((const char *)pFile, Size), Value;
	FREE_FILE(pFile);
	size_t Len = strlen(pszName), At = 0;
	while (At < Text.size())
	{
		size_t End = Text.find('\n', At);
		if (End == std::string::npos)
			End = Text.size();
		if (!Text.compare(At, Len, pszName) && At + Len < End && (Text[At + Len] == ' ' || Text[At + Len] == '\t'))
		{
			size_t Open = Text.find('"', At + Len), Close = Open == std::string::npos ? Open : Text.find('"', Open + 1);
			if (Close != std::string::npos && Close < End)
				Value = Text.substr(Open + 1, Close - Open - 1);
		}
		At = End + 1;
	}
	return Value;
}

// A model list of Apollo RP's (arp_h9_models_msr...): folder names under models/player, divided by ; , or spaces. The cvar's value, or arp.cfg's
// while the cvar is not there yet
static std::vector<std::string> ListedModels(const char *pszCvar)
{
	std::vector<std::string> List;
	std::string Now, Text = CvarText(pszCvar, "");
	if (Text.empty())
		Text = ArpCfgValue(pszCvar);
	for (const char *p = Text.c_str();; p++)
	{
		if (!*p || *p == ';' || *p == ',' || *p == ' ')
		{
			if (!Now.empty())
				List.push_back(strstr(Now.c_str(), ".mdl") ? Now : "models/player/" + Now + "/" + Now + ".mdl");
			Now.clear();
			if (!*p)
				break;
		}
		else
			Now += *p;
	}
	return List;
}

static bool Precached(const std::string &Model)
{
	if (!stricmp(Model.c_str(), GD_DEFAULT_MODEL))
		return true;
	for (int l = 0; l < 3; l++)
		for (size_t i = 0; i < s_Models[l].size(); i++)
			if (!stricmp(s_Models[l][i].c_str(), Model.c_str()))
				return true;
	return false;
}

// The model a soldier of the side wears: the one asked for when it was precached, else one of the side's list, else of any
static std::string PickModel(int Side, const std::string &Model)
{
	if (Precached(Model))
		return Model;
	int List = MSGuard_SideList(Side);
	for (int Try = 0; Try < 4; Try++)
	{
		int l = Try == 0 ? List : Try - 1;
		if (l >= 0 && !s_Models[l].empty())
			return s_Models[l][RANDOM_LONG(0, (int)s_Models[l].size() - 1)];
	}
	return GD_DEFAULT_MODEL;
}

static CMSMonster *BodyOf(soldier_t &S)
{
	CBaseEntity *pEnt = S.Body;
	if (!pEnt || !pEnt->IsMSMonster() || !pEnt->IsAlive() || pEnt->pev->deadflag != DEAD_NO || FBitSet(pEnt->pev->flags, FL_KILLME))
		return NULL;
	return (CMSMonster *)pEnt;
}

static edict_t *LivePlayer(int idx)
{
	edict_t *pEdict = idx >= 1 && idx <= gpGlobals->maxClients ? INDEXENT(idx) : NULL;
	if (!pEdict || pEdict->free || !FBitSet(pEdict->v.flags, FL_CLIENT) || pEdict->v.health <= 0 || pEdict->v.deadflag != DEAD_NO || MSHost_OutOfPlay(&pEdict->v))
		return NULL;
	return pEdict;
}

// A foe of Apollo RP's list that can be fought now: a living player or bot in play, or a living monster of ours
static CBaseEntity *Foe(int idx)
{
	if (idx < 1 || idx >= gpGlobals->maxEntities)
		return NULL;
	edict_t *pEdict = INDEXENT(idx);
	if (!pEdict || pEdict->free || pEdict->v.health <= 0 || pEdict->v.deadflag != DEAD_NO || MSHost_OutOfPlay(&pEdict->v))
		return NULL;
	CBaseEntity *pEnt = MSHost_Entity(idx);
	return pEnt && pEnt->IsAlive() ? pEnt : NULL;
}

static Vector EyesOf(CBaseEntity *pEnt)
{
	return pEnt->IsPlayer() ? pEnt->pev->origin + pEnt->pev->view_ofs : pEnt->pev->origin + Vector(0, 0, (pEnt->pev->mins.z + pEnt->pev->maxs.z) / 2);
}

static bool Sees(const Vector &From, const Vector &To, edict_t *pIgnore)
{
	TraceResult tr;
	UTIL_TraceLine(From, To, ignore_monsters, pIgnore, &tr);
	return tr.flFraction >= 1.0f;
}

// A person sees a body standing there (its origin a standing player's), or stands near it
static bool Seen(const Vector &At)
{
	for (int i = 1; i <= gpGlobals->maxClients; i++)
		if (edict_t *pPlayer = LivePlayer(i))
			if (!FBitSet(pPlayer->v.flags, FL_FAKECLIENT) && (pPlayer->v.origin - At).Length() < GD_NEAR_EYES)
				return true;
	return MSLurk_InSight(At - Vector(0, 0, GD_MID), false);
}

static bool Free(const Vector &At, edict_t *pIgnore)
{
	TraceResult tr;
	UTIL_TraceHull(At, At + Vector(0, 0, 1), dont_ignore_monsters, human_hull, pIgnore, &tr);
	return !tr.fStartSolid && !tr.fAllSolid;
}

static void Walk(CMSMonster *pBody, const Vector &To, bool Run)
{
	pBody->m_MoveAnim = Run ? "run2" : "walk2";
	pBody->m_MoveDest.Origin = To;
	pBody->m_MoveDest.Proximity = 16.0f;
	pBody->m_MoveDest.MoveTarget = (CBaseEntity *)NULL;
	pBody->m_Wandering = false;
	pBody->SetConditions(MONSTER_HASMOVEDEST);
	pBody->m_Activity = ACT_WALK;
}

static bool Walking(CMSMonster *pBody)
{
	return pBody->HasConditions(MONSTER_HASMOVEDEST) != 0;
}

// Where a guard of the post stands
static Vector SlotHome(const post_t &P, int Slot)
{
	float Off[2];
	MSGuard_SlotOffset(Slot, P.Yaw, Off);
	Vector At = P.At + Vector(Off[0], Off[1], 0);
	return Slot && !Free(At, NULL) ? P.At : At;
}

static edict_t *GunOf(soldier_t &S)
{
	if (!S.pGun || S.pGun->free || S.pGun->serialnumber != S.GunSerial)
		S.pGun = NULL;
	return S.pGun;
}

static void Disarm(soldier_t &S)
{
	if (edict_t *pGun = GunOf(S))
		SetBits(pGun->v.flags, FL_KILLME);
	S.pGun = NULL;
}

// The gun in its hand: an entity that follows the body (the client fits the p_ model's bones to the player model's)
static void Arm(soldier_t &S, CMSMonster *pBody)
{
	bool Want = !s_Gun.empty() && CvarNum("arp_h9_guard_gunmodel", 1) != 0;
	edict_t *pGun = GunOf(S);
	if (!Want || (pGun && pGun->v.aiment != pBody->edict()))
		Disarm(S);
	if (!Want || GunOf(S))
		return;
	pGun = CREATE_NAMED_ENTITY(ALLOC_STRING("info_target"));
	if (FNullEnt(pGun))
		return;
	SET_MODEL(pGun, s_Gun.c_str());
	pGun->v.movetype = MOVETYPE_FOLLOW;
	pGun->v.aiment = pBody->edict();
	pGun->v.owner = pBody->edict();
	pGun->v.solid = SOLID_NOT;
	pGun->v.takedamage = DAMAGE_NO;
	ClearBits(pGun->v.effects, EF_NODRAW);
	SET_ORIGIN(pGun, pBody->pev->origin);
	S.pGun = pGun;
	S.GunSerial = pGun->serialnumber;
}

// The body wears its side's model, raised as a player model's origin asks (salesmen.cpp, Dress)
static void Dress(soldier_t &S, CMSMonster *pBody)
{
	SET_MODEL(pBody->edict(), S.Wears.c_str());
	UTIL_SetSize(pBody->pev, Vector(-16, -16, -GD_MID), Vector(16, 16, GD_MID));
	pBody->m_DisplayName = SideName(S.Side);
	pBody->pev->team = S.Side;
}

static float Damage() { return max(CvarNum("arp_h9_guard_damage", 14), 0.0f); }

static bool Spawn(soldier_t &S, const Vector &At, float Yaw)
{
	CMSMonster *pBody = MSHost_SpawnMonster(GD_SCRIPT, At - Vector(0, 0, GD_MID), Vector(0, Yaw, 0));
	if (!pBody)
	{
		if (!s_Told)
			ALERT(at_console, "msscript: the soldiers have no script %s\n", GD_SCRIPT);
		s_Told = true;
		return false;
	}
	Dress(S, pBody);
	UTIL_SetOrigin(pBody->pev, At);
	pBody->pev->angles = Vector(0, Yaw, 0);
	pBody->m_IdleAnim = "idle_twohanded";
	pBody->m_MoveAnim = "walk2";
	pBody->pev->noise1 = s_Mark;
	pBody->pev->iuser3 = S.Post;
	pBody->pev->iuser4 = S.Hunted;
	pBody->SetScriptVar("H9_GUN_DMG", Damage());
	S.Body = pBody;
	S.Health = pBody->pev->health;
	S.State = S.Post ? GD_GUARDING : GD_HUNTING;
	S.NextAim = gpGlobals->time + GD_WAKE;
	S.Since = S.Company = S.BestAt = S.LastSaw = gpGlobals->time;
	S.Best = S.BestWalk = 1e9f;
	S.Away = 0;
	S.Target = 0;
	S.Woke = S.Fresh = S.Returning = false;
	S.nPath = S.AtPath = 0;
	memset(S.HurtAt, 0, sizeof(S.HurtAt));
	memset(S.StruckAt, 0, sizeof(S.StruckAt));
	Arm(S, pBody);
	return true;
}

static soldier_t NewSoldier(int Post, int Slot, int Hunted, int Side, const std::string &Model)
{
	soldier_t S;
	S.Body = NULL;
	S.pGun = NULL;
	S.GunSerial = 0;
	S.Post = Post;
	S.Slot = Slot;
	S.Hunted = Hunted;
	S.Side = Side;
	S.Wears = PickModel(Side, Model);
	S.State = GD_DEAD;
	S.Home = g_vecZero;
	S.Yaw = 0;
	S.Until = S.Since = S.Best = S.Away = S.Health = S.NextAim = S.NextPath = S.LastSaw = S.Company = S.BestWalk = S.BestAt = 0;
	S.Target = 0;
	S.Woke = S.Returning = S.Ended = S.Remove = false;
	S.Fresh = true;
	S.Leader = 0;
	S.LeaderSaw = 0;
	S.Staying = S.HoldFire = false;
	S.nPath = S.AtPath = 0;
	memset(S.HurtAt, 0, sizeof(S.HurtAt));
	memset(S.StruckAt, 0, sizeof(S.StruckAt));
	return S;
}

// A soldier taken away without dying; a hunter's going is told unless msscript_hunt_end sent it off
static void Remove(soldier_t &S, bool Tell)
{
	Disarm(S);
	if (CBaseEntity *pBody = S.Body)
	{
		pBody->pev->noise1 = 0;
		UTIL_Remove(pBody);
	}
	S.Body = NULL;
	S.Remove = true;
	if (Tell && !S.Post && !S.Ended)
		SERVER_COMMAND(UTIL_VarArgs("arp_h9_guard_gone %d %d\n", S.Side, S.Hunted));
}

static void RemoveAll()
{
	for (size_t i = 0; i < s_Men.size(); i++)
		Remove(s_Men[i], false);
	s_Men.clear();
}

// Whose blow it was: the player, or the one who threw it (a grenade, a rocket); 0: nobody's
static int KillerOf(entvars_t *pevAttacker)
{
	if (!pevAttacker)
		return 0;
	edict_t *pBy = ENT(pevAttacker);
	if (!FBitSet(pBy->v.flags, FL_CLIENT) && pBy->v.owner)
		pBy = pBy->v.owner;
	return FBitSet(pBy->v.flags, FL_CLIENT) ? ENTINDEX(pBy) : 0;
}

// A death of a monster, told to the next one of the chain (pickups.cpp's) after: one of ours, and whose blow it was
static void Died(CMSMonster *pMonster, entvars_t *pevAttacker)
{
	for (size_t i = 0; i < s_Men.size() && pMonster; i++)
	{
		soldier_t &S = s_Men[i];
		if ((CBaseEntity *)S.Body != pMonster)
			continue;
		int Killer = KillerOf(pevAttacker);
		const Vector &At = pMonster->pev->origin;
		SERVER_COMMAND(UTIL_VarArgs("arp_h9_guard_killed %d %.0f %.0f %.0f %d %d\n", S.Side, At.x, At.y, At.z, Killer, S.Post ? 0 : S.Hunted));
		Disarm(S);
		s_Fallen.push_back(S.Body); // its mark stays until pickups.cpp has seen it (below in the chain), then goes
		S.Body = NULL;
		S.Target = 0;
		if (S.Post)
		{
			S.State = GD_DEAD;
			S.Until = gpGlobals->time + max(CvarNum("arp_h9_guard_respawn", 300), 5.0f) * RANDOM_FLOAT(0.8f, 1.2f);
		}
		else
			S.Remove = true;
		break;
	}
	for (size_t i = 0; i < s_Free.size() && pMonster; i++) // a faction soldier (FACTION AI, below): it does not come back
	{
		soldier_t &S = s_Free[i];
		if (S.Remove || (CBaseEntity *)S.Body != pMonster)
			continue;
		const Vector &At = pMonster->pev->origin;
		SERVER_COMMAND(UTIL_VarArgs("arp_h9_guard_killed %d %.0f %.0f %.0f %d 0\n", S.Side, At.x, At.y, At.z, KillerOf(pevAttacker)));
		Disarm(S);
		s_Fallen.push_back(S.Body);
		S.Body = NULL;
		S.Target = 0;
		S.Remove = true;
		break;
	}
	if (s_pfnNextDied)
		s_pfnNextDied(pMonster, pevAttacker);
}

static void SetHome(soldier_t &S, CMSMonster *pBody)
{
	Vector Home = S.Home, Angles(0, S.Yaw, 0);
	pBody->SetScriptVar("NPC_HOME_LOC", VecToString(Home));
	pBody->SetScriptVar("NPC_SPAWN_LOC", VecToString(Home));
	pBody->SetScriptVar("NPC_HOME_ANG", VecToString(Angles));
	pBody->SetScriptVar("NPC_SPAWN_ANGLES", VecToString(Angles));
}

static bool Fighting(CMSMonster *pBody)
{
	const char *pszTarget = pBody->GetFirstScriptVar("NPCATK_TARGET");
	return pszTarget && *pszTarget && strcmp(pszTarget, "unset") && strcmp(pszTarget, "NPCATK_TARGET");
}

// It drops whatever it fights and, a guard, goes back to its post (the script's NPC_RETURN_HOME)
static void Drop(soldier_t &S, CMSMonster *pBody, const char *pszWhy)
{
	S.Target = 0;
	pBody->SetScriptVar("H9_FOE", "none");
	msstringlist Params;
	Params.add(pszWhy);
	pBody->CallScriptEvent("npcatk_clear_targets", &Params);
}

// The foe it is to fight, 0: none. A player who is no foe of its any more is dropped
static void Aim(soldier_t &S, CMSMonster *pBody, int Pick)
{
	CBaseEntity *pFoe = Pick ? MSHost_Entity(Pick) : NULL;
	if (!pFoe)
	{
		if (S.Target)
		{
			const char *pszTarget = pBody->GetFirstScriptVar("NPCATK_TARGET");
			CBaseEntity *pNow = Fighting(pBody) ? pBody->RetrieveEntity(pszTarget) : NULL;
			if (pNow && pNow->IsPlayer())
				Drop(S, pBody, "h9_no_foe");
			else
				pBody->SetScriptVar("H9_FOE", "none");
		}
		S.Target = 0;
		return;
	}
	msstring Id = EntToString(pFoe);
	if (Pick != S.Target)
		S.LastSaw = gpGlobals->time;
	S.Target = Pick;
	pBody->SetScriptVar("H9_FOE", Id.c_str());
	if (!strcmp(pBody->GetFirstScriptVar("NPCATK_TARGET"), Id.c_str()))
		return; // it fights him already
	msstringlist Params;
	Params.add(Id.c_str());
	Params.add("h9_foe");
	pBody->CallScriptEvent("npcatk_settarget", &Params);
}

static void PutBack(soldier_t &S, CMSMonster *pBody, bool Now)
{
	float Time = gpGlobals->time;
	if (!Now && (Seen(pBody->pev->origin) || Seen(S.Home)))
	{
		if (!S.Away)
			S.Away = Time;
		if (Time - S.Away < GD_FORCE)
			return;
	}
	if (!Free(S.Home, pBody->edict()))
		return;
	if (Walking(pBody))
		pBody->StopWalking();
	UTIL_SetOrigin(pBody->pev, S.Home);
	pBody->pev->angles = Vector(0, S.Yaw, 0);
	S.Away = 0;
	S.Best = 0;
	S.Since = Time;
}

// Away from the person nearest it, the open way most like it, with a floor; false: there is no room
static bool AwayTo(CMSMonster *pBody, Vector &To)
{
	Vector From = pBody->pev->origin + Vector(RANDOM_FLOAT(-1, 1), RANDOM_FLOAT(-1, 1), 0);
	float Near = 1e9f;
	for (int i = 1; i <= gpGlobals->maxClients; i++)
		if (edict_t *pPlayer = LivePlayer(i))
			if (!FBitSet(pPlayer->v.flags, FL_FAKECLIENT) && (pPlayer->v.origin - pBody->pev->origin).Length() < Near)
			{
				Near = (pPlayer->v.origin - pBody->pev->origin).Length();
				From = pPlayer->v.origin;
			}
	Vector Off = pBody->pev->origin - From;
	Off.z = 0;
	float Base = Off.Length() > 1 ? UTIL_VecToYaw(Off) : RANDOM_FLOAT(0, 360), Best = 0;
	static const float Turns[] = {0, 40, -40, 80, -80, 120, -120};
	for (int t = 0; t < 7; t++)
	{
		float Yaw = Base + Turns[t];
		Vector Dir(cos(Yaw * M_PI / 180), sin(Yaw * M_PI / 180), 0);
		TraceResult tr, Floor;
		UTIL_TraceHull(pBody->pev->origin, pBody->pev->origin + Dir * 600, dont_ignore_monsters, human_hull, pBody->edict(), &tr);
		if (tr.fStartSolid)
			continue;
		float Far = 600 * tr.flFraction * 0.9f;
		Vector End = pBody->pev->origin + Dir * Far;
		UTIL_TraceLine(End, End - Vector(0, 0, GD_MID + 24), ignore_monsters, pBody->edict(), &Floor);
		if (Floor.flFraction >= 1.0f || Far <= Best)
			continue;
		Best = Far;
		To = End;
		if (Far >= 480)
			break;
	}
	return Best >= 64.0f;
}

// It walks off, and goes once nobody sees it (Step)
static void Leave(soldier_t &S, bool Ended)
{
	S.Ended = Ended;
	CMSMonster *pBody = BodyOf(S);
	if (!pBody)
	{
		Remove(S, !Ended);
		return;
	}
	S.State = GD_LEAVING;
	S.Until = gpGlobals->time + GD_LEAVE;
	S.Target = 0;
	pBody->SetScriptVar("NPC_RETURN_HOME", "0");
	pBody->SetScriptVar("NPC_RETURNING_HOME", "0");
	Drop(S, pBody, "h9_leave");
	pBody->CallScriptEvent("npcatk_suspend_ai");
	pBody->SetScriptVar("NPC_NO_MOVE", "1");
	Vector To;
	if (!S.Post && (S.Home - pBody->pev->origin).Length() > 200)
		Walk(pBody, S.Home, false);
	else if (AwayTo(pBody, To))
		Walk(pBody, To, false);
}

// Who hurt it since the last step: Apollo RP hears of a player, once in GD_TELL seconds for each
static void Hurt(soldier_t &S, CMSMonster *pBody)
{
	bool Hurt = pBody->pev->health < S.Health - 0.5f;
	S.Health = pBody->pev->health;
	if (!Hurt)
		return;
	CBaseEntity *pBy = pBody->RetrieveEntity(ENT_LASTSTRUCK);
	if (!pBy || !pBy->edict())
		return;
	edict_t *pWho = pBy->edict();
	if (!FBitSet(pWho->v.flags, FL_CLIENT) && pWho->v.owner)
		pWho = pWho->v.owner;
	int idx = ENTINDEX(pWho);
	if (!FBitSet(pWho->v.flags, FL_CLIENT) || idx < 1 || idx > MAXPLAYERS)
		return;
	float Time = gpGlobals->time;
	S.StruckAt[idx] = Time;
	if (!MSGuard_MayTell(Time, S.HurtAt[idx], GD_TELL))
		return;
	S.HurtAt[idx] = Time;
	SERVER_COMMAND(UTIL_VarArgs("arp_h9_guard_hurt %d %d\n", S.Side, idx));
}

static msguardfoe_t FoeOf(soldier_t &S, CMSMonster *pBody, CBaseEntity *pFoe, int idx)
{
	msguardfoe_t F;
	F.Index = idx;
	F.Dist = (pFoe->pev->origin - pBody->pev->origin).Length();
	F.FromPost = S.Post ? (pFoe->pev->origin - S.Home).Length() : 0;
	F.Visible = Sees(pBody->pev->origin + Vector(0, 0, 28), EyesOf(pFoe), pBody->edict());
	if (idx == S.Target && F.Visible)
		S.LastSaw = gpGlobals->time;
	return F;
}

static void Guard(soldier_t &S, CMSMonster *pBody)
{
	float Time = gpGlobals->time, Range = CvarNum("arp_h9_guard_range", 1200), Chase = CvarNum("arp_h9_guard_chase", 900);
	float FromPost = (pBody->pev->origin - S.Home).Length();
	if (MSGuard_TooFar(FromPost, Chase) && (S.Target || Fighting(pBody)))
	{
		Drop(S, pBody, "h9_leash");
		S.Returning = true;
	}
	if (FromPost <= GD_HOME)
		S.Returning = false;

	int Ids[GD_FOES], n = MSGuard_Foes(CvarText("arp_h9_guard_foes", ""), S.Side, Ids, GD_FOES);
	msguardfoe_t Foes[GD_FOES];
	int m = 0;
	for (int i = 0; i < n; i++)
		if (CBaseEntity *pFoe = Foe(Ids[i]))
			if ((pFoe->pev->origin - pBody->pev->origin).Length() <= Range * 1.5f)
				Foes[m++] = FoeOf(S, pBody, pFoe, Ids[i]);
	Aim(S, pBody, MSGuard_Pick(Foes, m, S.Target, Time - S.LastSaw, Range, Chase, S.Returning));

	bool Busy = S.Target || Fighting(pBody);
	S.State = Busy ? GD_FIGHTING : S.Returning || FromPost > GD_HOME ? GD_RETURNING : GD_GUARDING;
	if (Busy || FromPost <= GD_HOME)
	{
		S.Best = FromPost;
		S.Since = Time;
		S.Away = 0;
		return;
	}
	// on its way back: the script walks it (or this, when the script does not); stuck or far, it is put back unseen
	if (!Walking(pBody))
		Walk(pBody, S.Home, false);
	if (FromPost < S.Best - 16.0f)
	{
		S.Best = FromPost;
		S.Since = Time;
	}
	if (Time - S.Since > GD_STUCK || FromPost > Chase + 600)
		PutBack(S, pBody, false);
}

// A hunter's foes: its player, and whoever hurt it lately; while it does not see its foe it walks the net's way to him
static void Hunt(soldier_t &S, CMSMonster *pBody)
{
	float Time = gpGlobals->time, Range = CvarNum("arp_h9_guard_range", 1200);
	edict_t *pHunted = LivePlayer(S.Hunted);
	if (!pHunted)
	{
		Leave(S, false);
		return;
	}
	msguardfoe_t Foes[MAXPLAYERS + 1];
	int m = 0;
	for (int i = 1; i <= gpGlobals->maxClients && i <= MAXPLAYERS; i++)
		if (i == S.Hunted || (S.StruckAt[i] && Time - S.StruckAt[i] < GD_STRUCK))
			if (CBaseEntity *pFoe = LivePlayer(i) ? Foe(i) : NULL)
				Foes[m++] = FoeOf(S, pBody, pFoe, i);
	int Pick = MSGuard_Pick(Foes, m, S.Target, Time - S.LastSaw, Range, 0, false);
	Aim(S, pBody, Pick ? Pick : S.Hunted);

	bool Sight = !strcmp(pBody->GetFirstScriptVar("NPC_CANSEE_TARGET"), "1");
	bool SeenBy = Seen(pBody->pev->origin);
	CBaseEntity *pFoe = S.Target ? MSHost_Entity(S.Target) : NULL;
	if (!Sight && pFoe && Time >= S.NextPath)
	{
		S.NextPath = Time + RANDOM_FLOAT(0.9f, 1.3f);
		float Way = 1e9f;
		S.nPath = MSLurk_Path(pBody->pev->origin, pFoe->pev->origin, S.Path, GD_PATH, Way);
		S.AtPath = 0;
		while (S.AtPath + 1 < S.nPath && S.AtPath < 2 && MSLurk_Straight(pBody->pev->origin, MSLurk_Point(S.Path[S.AtPath + 1])))
			S.AtPath++;
		if (S.nPath && Way < S.BestWalk - 64)
		{
			S.BestWalk = Way;
			S.BestAt = Time;
		}
	}
	// with somebody: a person sees it, it sees its foe, or it has a way to him (with no net: he is not far)
	if (Sight || SeenBy || S.nPath || (!MSLurk_Points() && pFoe && (pFoe->pev->origin - pBody->pev->origin).Length() < GD_HUNT_FAR))
		S.Company = Time;
	// stuck: it has a way and comes no nearer, unseen
	if (Sight || SeenBy || !S.nPath)
	{
		S.BestWalk = 1e9f;
		S.BestAt = Time;
	}
	if (Time - S.Company >= GD_HUNT_ALONE || Time - S.BestAt >= GD_HUNT_STUCK)
	{
		Remove(S, true);
		return;
	}
	if (Sight || !S.nPath || !strcmp(pBody->GetFirstScriptVar("NPCATK_TARGET"), "unset"))
		return;
	while (S.AtPath < S.nPath)
	{
		Vector Off = MSLurk_Point(S.Path[S.AtPath]) - pBody->pev->origin;
		if (Off.Length2D() > 48 || fabs(Off.z) > 72)
			break;
		S.AtPath++;
	}
	if (S.AtPath >= S.nPath)
		return; // at his own point: the script looks for him itself
	Vector To = MSLurk_Point(S.Path[S.AtPath]);
	pBody->SetScriptVar("NPC_LASTSEEN_POS", VecToString(To));
}

static void Step(soldier_t &S)
{
	float Time = gpGlobals->time;
	CMSMonster *pBody = BodyOf(S);
	if (!pBody)
	{
		Disarm(S);
		if (S.Remove)
			return;
		if (S.State == GD_LEAVING || !S.Post)
		{
			Remove(S, S.State != GD_LEAVING || !S.Ended); // gone without the death's word (another plugin removed it)
			return;
		}
		if (S.State != GD_DEAD)
		{
			S.State = GD_DEAD;
			S.Until = Time + max(CvarNum("arp_h9_guard_respawn", 300), 5.0f);
		}
		if (Time < S.Until || (!S.Fresh && Seen(S.Home)) || !Free(S.Home, NULL))
			return;
		if (!Spawn(S, S.Home, S.Yaw))
			S.Until = Time + 60.0f;
		return;
	}
	Arm(S, pBody);
	Hurt(S, pBody);
	if (S.State == GD_LEAVING)
	{
		if (Time >= S.Until || !Seen(pBody->pev->origin))
			Remove(S, !S.Ended);
		return;
	}
	if (Time < S.NextAim)
		return;
	S.NextAim = Time + GD_AIM;
	pBody->SetScriptVar("H9_GUN_DMG", Damage());
	if (!S.Woke)
	{
		S.Woke = true;
		if (S.Post)
			SetHome(S, pBody);
	}
	if (S.Post)
		Guard(S, pBody);
	else
		Hunt(S, pBody);
}

// Each post has a soldier for each of its places (a new one comes at once)
static void Fill()
{
	for (int n = 1; n <= GD_POSTS; n++)
	{
		post_t &P = s_Posts[n];
		if (!P.Used)
			continue;
		for (int Slot = 0; Slot < P.Count; Slot++)
		{
			bool Has = false;
			for (size_t i = 0; i < s_Men.size() && !Has; i++)
				Has = !s_Men[i].Remove && s_Men[i].Post == n && s_Men[i].Slot == Slot && s_Men[i].State != GD_LEAVING;
			if (Has)
				continue;
			soldier_t S = NewSoldier(n, Slot, 0, P.Side, P.Model);
			S.Home = SlotHome(P, Slot);
			S.Yaw = P.Yaw;
			S.Until = gpGlobals->time;
			s_Men.push_back(S);
		}
	}
}

static void FactionThink(); // FACTION AI, below

void MSGuards_Think()
{
	FactionThink(); // the faction soldiers, on arp_h9_factionai
	if (!On())
	{
		if (s_Was)
			RemoveAll();
		s_Was = false;
		return;
	}
	s_Was = true;
	MSLurk_LearnAlso(); // the floor players walk, for the hunters' ways where the map has no file
	float Time = gpGlobals->time;
	if (Time < s_NextTick)
		return;
	s_NextTick = Time + GD_TICK;
	for (size_t i = 0; i < s_Fallen.size(); i++)
		if (CBaseEntity *pBody = s_Fallen[i])
			pBody->pev->noise1 = 0; // its body on the floor is not taken for a soldier
	s_Fallen.clear();
	Fill();
	for (size_t i = 0; i < s_Men.size(); i++)
		if (!s_Men[i].Remove)
			Step(s_Men[i]);
	for (size_t i = 0; i < s_Men.size(); i++)
		if (s_Men[i].Remove)
		{
			s_Men.erase(s_Men.begin() + i);
			i--;
		}
}

// Hunters for the player: each at a point of the net GD_HUNT_NEAR to GD_HUNT_FAR from him that no person sees and from which he
// can be walked to; with no net, or none of its points near him, on a floor about him that no person sees
static int Place(int Player, int Side, int Count, const std::string &Model)
{
	edict_t *pPlayer = LivePlayer(Player);
	if (!pPlayer)
		return 0;
	std::vector<Vector> Spots;
	int nPoints = MSLurk_Points(), Here = nPoints ? MSLurk_PointAt(pPlayer->v.origin) : -1;
	if (Here >= 0)
	{
		MSLurk_WalksTo(Here);
		for (int i = 0; i < nPoints; i++)
		{
			Vector At = MSLurk_Point(i);
			float Far = (At - pPlayer->v.origin).Length();
			if (Far < GD_HUNT_NEAR || Far > GD_HUNT_FAR || MSLurk_WalkOf(i) >= MSLURK_WALK)
				continue;
			Spots.push_back(At);
		}
	}
	int Made = 0, Tries = 0;
	while (Made < Count && Tries++ < 64)
	{
		Vector At;
		if (!Spots.empty())
		{
			int k = RANDOM_LONG(0, (int)Spots.size() - 1);
			At = Spots[k];
			Spots.erase(Spots.begin() + k);
		}
		else
		{
			float Yaw = RANDOM_FLOAT(0, 360), Far = RANDOM_FLOAT(GD_HUNT_NEAR, GD_HUNT_FAR * 0.6f);
			Vector Try = pPlayer->v.origin + Vector(cos(Yaw * M_PI / 180), sin(Yaw * M_PI / 180), 0) * Far;
			TraceResult Floor;
			UTIL_TraceLine(Try + Vector(0, 0, 64), Try - Vector(0, 0, 256), ignore_monsters, NULL, &Floor);
			if (Floor.flFraction >= 1.0f || Floor.fStartSolid)
				continue;
			At = Floor.vecEndPos + Vector(0, 0, GD_MID + 1);
		}
		if (!Free(At, NULL) || Seen(At))
			continue;
		bool Near = false;
		for (int i = 1; i <= gpGlobals->maxClients && !Near; i++)
			if (edict_t *pOther = LivePlayer(i))
				Near = (pOther->v.origin - At).Length() < GD_HUNT_NEAR * 0.7f;
		CBaseEntity *pList[4];
		if (Near || UTIL_EntitiesInBox(pList, 4, At - Vector(40, 40, GD_MID + 8), At + Vector(40, 40, GD_MID + 8), FL_MONSTER | FL_CLIENT))
			continue;
		soldier_t S = NewSoldier(0, 0, Player, Side, Model);
		S.Home = At;
		S.Yaw = UTIL_VecToYaw(pPlayer->v.origin - At);
		if (!Spawn(S, At, S.Yaw))
			break;
		s_Men.push_back(S);
		Made++;
	}
	return Made;
}

// FACTION AI. A faction soldier is a body of h9/faction_soldier (faction_soldier.script: soldier.script with no post), however it came:
// msscript_soldier, a script's createnpc, a map's msscript_monster. Every FA_LOOK seconds the bodies of that script nobody has taken
// up are taken up (Adopt): the side is the script's H9_SIDE, else the body's team; the body wears a precached model of its side
// (PickModel), stands as a player model does (its feet where they were, its origin GD_MID over them), carries the mark of every
// soldier (noise1 ms_guard, team its side, iuser3 -1, iuser4 0) and the gun of the guards. Every GD_AIM seconds each takes the
// nearest foe of its side's list it sees within arp_h9_guard_range, as a guard does but with no post (Aim); one no longer listed is
// dropped. Its rounds on players are msscript_guard_shot's; Apollo RP hears arp_h9_guard_hurt and, as it dies,
// arp_h9_guard_killed <side> <x> <y> <z> <killer> 0. It does not come back. msscript_soldiers_alive says how many of each side live,
// once a second, whatever their orders. arp_h9_factionai 0 (missing counts as 1) takes every faction soldier away at once, and those
// that come later.
//
// ORDERS. The use key on a faction soldier (its script's game_playerused: msscript_soldier_used) tells Apollo RP
// arp_h9_soldier_used <soldier> <player> <side> <leader or 0> <1 staying, else 0> <1 engaged, else 0>, and nothing else. Apollo RP
// answers msscript_soldier_order <soldier> <order> <player>:
//   follow     it goes with the player: FA_CLOSE behind him, running when it is far; farther than arp_h9_factionai_follow_far,
//              or out of his sight for FA_LOST seconds, it is put FA_BEHIND behind him (a free place with a floor, out of his
//              sight where there is one, else beside him). It fights only foes within arp_h9_guard_chase of him, and gives a
//              fight up farther from him than that. It follows until he dies or leaves, or another order
//   stay       it holds where it stands (its script's H9_HOLD: no walk of its AI's), fighting from there; no following
//   free       it walks about again, as it came
//   disengage  it fights nobody, monsters neither (its script's H9_HOLDFIRE), until engage; it still follows or stays
//   engage     it fights again
static cvar_t s_Alive = {"msscript_soldiers_alive", "", 0};
static float s_NextFree, s_NextLook, s_NextAlive;

static bool FactionOn()
{
	return MSHost_MapStarted() && s_Ready && CvarNum("arp_h9_factionai", 1) != 0;
}

// A living body of h9/faction_soldier
static CMSMonster *FactionBody(int idx)
{
	edict_t *pEdict = INDEXENT(idx);
	if (!pEdict || pEdict->free)
		return NULL;
	CBaseEntity *pEnt = MSHost_Entity(idx);
	if (!pEnt || !pEnt->IsMSMonster() || pEnt->IsPlayer() || !pEnt->IsAlive() || pEnt->pev->deadflag != DEAD_NO || FBitSet(pEnt->pev->flags, FL_KILLME))
		return NULL;
	CMSMonster *pBody = (CMSMonster *)pEnt;
	std::string Name = pBody->m_ScriptName.c_str();
	std::replace(Name.begin(), Name.end(), '\\', '/');
	return !stricmp(Name.c_str(), FA_SCRIPT) ? pBody : NULL;
}

static bool Taken(CMSMonster *pBody)
{
	for (size_t i = 0; i < s_Free.size(); i++)
		if (!s_Free[i].Remove && (CBaseEntity *)s_Free[i].Body == pBody)
			return true;
	return false;
}

// Its side: the script's H9_SIDE, else the body's team
static int SideOf(CMSMonster *pBody)
{
	int Side = atoi(pBody->GetFirstScriptVar("H9_SIDE"));
	return Side > 0 ? Side : pBody->pev->team;
}

// A body of h9/faction_soldier becomes a faction soldier, in the model asked for when it was precached, else one of its side's
static void Adopt(CMSMonster *pBody, const std::string &Model)
{
	int Side = SideOf(pBody);
	soldier_t S = NewSoldier(0, 0, 0, Side, Model);
	float Feet = pBody->pev->origin.z + pBody->pev->mins.z;
	Vector At(pBody->pev->origin.x, pBody->pev->origin.y, Feet + GD_MID);
	Dress(S, pBody);
	UTIL_SetOrigin(pBody->pev, At);
	pBody->m_IdleAnim = "idle_twohanded";
	pBody->m_MoveAnim = "walk2";
	pBody->pev->noise1 = s_Mark;
	pBody->pev->iuser3 = -1;
	pBody->pev->iuser4 = 0;
	pBody->SetScriptVar("H9_SIDE", Side);
	pBody->SetScriptVar("H9_GUN_DMG", Damage());
	S.Body = pBody;
	S.Health = pBody->pev->health;
	S.State = GD_GUARDING;
	S.Home = At;
	S.NextAim = gpGlobals->time + GD_WAKE;
	S.LastSaw = gpGlobals->time;
	S.Fresh = false;
	Arm(S, pBody);
	s_Free.push_back(S);
}

// The bodies of h9/faction_soldier nobody has taken up yet: taken up, or, with Clear, removed (Side 0: of any side)
static void LookForBodies(bool Clear, int Side)
{
	for (int i = gpGlobals->maxClients + 1; i < gpGlobals->maxEntities && i < MSHOST_MAX_ENTS; i++)
		if (CMSMonster *pBody = FactionBody(i))
			if (!Taken(pBody))
			{
				if (!Clear)
					Adopt(pBody, "");
				else if (!Side || SideOf(pBody) == Side)
					UTIL_Remove(pBody);
			}
}

// The faction soldiers of a side (0: all) go at once
static void ClearFree(int Side)
{
	for (size_t i = 0; i < s_Free.size(); i++)
		if (!Side || s_Free[i].Side == Side)
			Remove(s_Free[i], false);
	LookForBodies(true, Side);
}

static void Halt(CMSMonster *pBody)
{
	if (Walking(pBody))
		pBody->StopWalking();
}

// Its AI's own walk about (faction_soldier.script, h9_roam)
static void Roam(CMSMonster *pBody, bool On)
{
	msstringlist Params;
	Params.add(On ? "1" : "0");
	pBody->CallScriptEvent("h9_roam", &Params);
}

// An order of Apollo RP's (ORDERS, above); false: no such order
static bool Order(soldier_t &S, CMSMonster *pBody, const char *pszOrder, int Player)
{
	if (!stricmp(pszOrder, "follow"))
	{
		if (!LivePlayer(Player))
			return false;
		S.Leader = Player;
		S.LeaderSaw = gpGlobals->time;
		S.Staying = false;
		pBody->SetScriptVar("H9_HOLD", "0");
		pBody->SetScriptVar("NPC_NO_MOVE", "0");
		Roam(pBody, false);
	}
	else if (!stricmp(pszOrder, "stay"))
	{
		S.Leader = 0;
		S.Staying = true;
		Halt(pBody);
		pBody->SetScriptVar("H9_HOLD", "1");
		pBody->SetScriptVar("NPC_NO_MOVE", "1");
		Roam(pBody, false);
	}
	else if (!stricmp(pszOrder, "free"))
	{
		S.Leader = 0;
		S.Staying = false;
		pBody->SetScriptVar("H9_HOLD", "0");
		pBody->SetScriptVar("NPC_NO_MOVE", "0");
		Roam(pBody, true);
	}
	else if (!stricmp(pszOrder, "disengage"))
	{
		S.HoldFire = true;
		pBody->SetScriptVar("H9_HOLDFIRE", "1");
		Drop(S, pBody, "h9_disengage");
	}
	else if (!stricmp(pszOrder, "engage"))
	{
		S.HoldFire = false;
		pBody->SetScriptVar("H9_HOLDFIRE", "0");
	}
	else
		return false;
	return true;
}

// Where a follower is put when it is left behind: FA_BEHIND behind its leader, the way he looks turned 0, 30, 60 and at last 90
// degrees each way: a free place with a floor and nothing solid between him and it
static bool BehindSpot(edict_t *pLeader, CMSMonster *pBody, Vector &To)
{
	static const float s_Turns[] = {0, 30, -30, 60, -60, 90, -90};
	static const float s_Far[] = {FA_BEHIND, FA_BEHIND - 16, FA_BEHIND + 16};
	for (int t = 0; t < 7; t++)
		for (int f = 0; f < 3; f++)
		{
			float Yaw = pLeader->v.v_angle.y + 180 + s_Turns[t];
			Vector Spot = pLeader->v.origin + Vector(cos(Yaw * M_PI / 180), sin(Yaw * M_PI / 180), 0) * s_Far[f];
			TraceResult tr, Floor;
			UTIL_TraceHull(pLeader->v.origin, Spot, dont_ignore_monsters, human_hull, pLeader, &tr);
			if (tr.fStartSolid || tr.flFraction < 1.0f || !Free(Spot, pBody->edict()))
				continue;
			UTIL_TraceLine(Spot, Spot - Vector(0, 0, GD_MID + 24), ignore_monsters, pBody->edict(), &Floor);
			if (Floor.flFraction >= 1.0f)
				continue;
			To = Spot;
			return true;
		}
	return false;
}

// A follower without a fight goes after its leader; one left behind is put behind him
static void FollowStep(soldier_t &S, CMSMonster *pBody, edict_t *pLeader)
{
	float Time = gpGlobals->time, Far = (pLeader->v.origin - pBody->pev->origin).Length();
	if (Sees(pBody->pev->origin + Vector(0, 0, 28), pLeader->v.origin + pLeader->v.view_ofs, pBody->edict()))
		S.LeaderSaw = Time;
	if (Far > CvarNum("arp_h9_factionai_follow_far", 800) || Time - S.LeaderSaw > FA_LOST)
	{
		Vector To;
		if (BehindSpot(pLeader, pBody, To))
		{
			Halt(pBody);
			UTIL_SetOrigin(pBody->pev, To);
			pBody->pev->angles = Vector(0, pLeader->v.v_angle.y, 0);
			S.LeaderSaw = Time;
		}
		return;
	}
	if (Far <= FA_CLOSE)
	{
		Halt(pBody);
		return;
	}
	float Yaw = pLeader->v.v_angle.y * M_PI / 180;
	Walk(pBody, pLeader->v.origin - Vector(cos(Yaw), sin(Yaw), 0) * (FA_CLOSE * 0.6f), Far > FA_CLOSE * 2);
}

static void FreeStep(soldier_t &S, CMSMonster *pBody)
{
	float Time = gpGlobals->time, Range = CvarNum("arp_h9_guard_range", 1200), Chase = CvarNum("arp_h9_guard_chase", 900);
	int Side = SideOf(pBody);
	if (Side != S.Side) // a script gave it another side
	{
		S.Side = Side;
		S.Wears = PickModel(Side, "");
		Dress(S, pBody);
		if (S.Target)
			Drop(S, pBody, "h9_new_side");
	}
	pBody->pev->noise1 = s_Mark;
	pBody->SetScriptVar("H9_GUN_DMG", Damage());
	edict_t *pLeader = S.Leader ? LivePlayer(S.Leader) : NULL;
	if (S.Leader && !pLeader) // its leader died or left: it walks about again
		Order(S, pBody, "free", 0);
	if (pLeader && (S.Target || Fighting(pBody)) && (pBody->pev->origin - pLeader->v.origin).Length() > Chase)
		Drop(S, pBody, "h9_leash"); // no fight farther from him than arp_h9_guard_chase
	int Pick = 0;
	if (!S.HoldFire)
	{
		int Ids[GD_FOES], n = MSGuard_Foes(CvarText("arp_h9_guard_foes", ""), S.Side, Ids, GD_FOES);
		msguardfoe_t Foes[GD_FOES];
		int m = 0;
		for (int i = 0; i < n; i++)
			if (CBaseEntity *pFoe = Foe(Ids[i]))
				if ((pFoe->pev->origin - pBody->pev->origin).Length() <= Range * 1.5f)
				{
					Foes[m] = FoeOf(S, pBody, pFoe, Ids[i]);
					if (pLeader)
						Foes[m].FromPost = (pFoe->pev->origin - pLeader->v.origin).Length(); // a follower: within the chase of its leader
					m++;
				}
		Pick = MSGuard_Pick(Foes, m, S.Target, Time - S.LastSaw, Range, pLeader ? Chase : 0, pLeader != NULL);
	}
	Aim(S, pBody, Pick);
	bool Busy = S.Target || Fighting(pBody);
	S.State = Busy ? GD_FIGHTING : GD_GUARDING;
	if (pLeader && !Busy)
		FollowStep(S, pBody, pLeader);
}

// msscript_soldiers_alive, when it changes
static void TellAlive()
{
	std::vector<int> Sides;
	for (size_t i = 0; i < s_Free.size(); i++)
		if (!s_Free[i].Remove && BodyOf(s_Free[i]))
			Sides.push_back(s_Free[i].Side);
	char Text[256];
	MSGuard_AliveText(Sides.empty() ? NULL : &Sides[0], (int)Sides.size(), Text, sizeof(Text));
	if (strcmp(CVAR_GET_STRING(s_Alive.name), Text))
		CVAR_SET_STRING(s_Alive.name, Text);
}

static void FactionThink()
{
	float Time = gpGlobals->time;
	if (!s_Ready || Time < s_NextFree)
		return;
	s_NextFree = Time + GD_AIM;
	for (size_t i = 0; i < s_Fallen.size(); i++)
		if (CBaseEntity *pBody = s_Fallen[i])
			pBody->pev->noise1 = 0; // its body on the floor is not taken for a soldier
	s_Fallen.clear();
	bool Look = Time >= s_NextLook;
	if (Look)
		s_NextLook = Time + FA_LOOK;
	if (!FactionOn())
	{
		if (Look)
			ClearFree(0);
	}
	else
	{
		if (Look)
			LookForBodies(false, 0);
		for (size_t i = 0; i < s_Free.size(); i++)
		{
			soldier_t &S = s_Free[i];
			if (S.Remove)
				continue;
			CMSMonster *pBody = BodyOf(S);
			if (!pBody)
			{
				Remove(S, false); // gone without the death's word (another plugin removed it)
				continue;
			}
			Arm(S, pBody);
			Hurt(S, pBody);
			if (Time >= S.NextAim)
			{
				S.NextAim = Time + GD_AIM;
				FreeStep(S, pBody);
			}
		}
	}
	for (size_t i = 0; i < s_Free.size(); i++)
		if (s_Free[i].Remove)
		{
			s_Free.erase(s_Free.begin() + i);
			i--;
		}
	if (Time >= s_NextAlive)
	{
		s_NextAlive = Time + 1.0f;
		TellAlive();
	}
}

// msscript_soldier <side> <x> <y> <z> [count] ["model"]: faction soldiers of the side about the point (a standing player's origin)
static void Cmd_Soldier()
{
	if (CMD_ARGC() < 5)
	{
		SERVER_PRINT("msscript_soldier <side> <x> <y> <z> [count 1-6] [\"model\"]\n");
		return;
	}
	if (!FactionOn())
	{
		SERVER_PRINT("msscript: no faction soldiers: they are off (arp_h9_factionai), or their script was not loaded as the map started\n");
		return;
	}
	int Side = atoi(CMD_ARGV(1)), Count = CMD_ARGC() >= 6 ? atoi(CMD_ARGV(5)) : 1, Made = 0;
	Vector At(atof(CMD_ARGV(2)), atof(CMD_ARGV(3)), atof(CMD_ARGV(4)));
	std::string Model = CMD_ARGC() >= 7 ? CMD_ARGV(6) : "";
	Count = Count < 1 ? 1 : Count > FA_EACH ? FA_EACH : Count;
	// the point, then the ring about it, until Count stand (a spot somebody stands on is passed by)
	for (int i = 0; i <= 6 && Made < Count; i++)
	{
		float Off[2];
		MSGuard_FreeOffset(i, Off);
		Vector Spot = At + Vector(Off[0], Off[1], 0);
		if (!Free(Spot, NULL))
			continue;
		CMSMonster *pBody = MSHost_SpawnMonster(FA_SCRIPT, Spot - Vector(0, 0, GD_MID), Vector(0, RANDOM_FLOAT(0, 360), 0));
		if (!pBody)
		{
			ALERT(at_console, "msscript: the faction soldiers have no script %s\n", FA_SCRIPT);
			break;
		}
		pBody->SetScriptVar("H9_SIDE", Side);
		Adopt(pBody, Model);
		Made++;
	}
	ALERT(at_console, "msscript: %d of %d faction soldiers of side %d at %.0f %.0f %.0f\n", Made, Count, Side, At.x, At.y, At.z);
}

// msscript_soldiers_clear [side]
static void Cmd_SoldiersClear()
{
	ClearFree(CMD_ARGC() >= 2 ? atoi(CMD_ARGV(1)) : 0);
}

static soldier_t *FreeByBody(int idx, CMSMonster *&pBody)
{
	for (size_t i = 0; i < s_Free.size(); i++)
		if (!s_Free[i].Remove && (pBody = BodyOf(s_Free[i])) && pBody->entindex() == idx)
			return &s_Free[i];
	pBody = NULL;
	return NULL;
}

// msscript_soldier_used <soldier> <player>: the use key on a faction soldier (faction_soldier.script, game_playerused), told to Apollo RP
static void Cmd_SoldierUsed()
{
	int Me = atoi(CMD_ARGV(1)), Him = atoi(CMD_ARGV(2));
	CMSMonster *pBody;
	soldier_t *pS = FactionOn() ? FreeByBody(Me, pBody) : NULL;
	if (!pS || !LivePlayer(Him))
		return;
	SERVER_COMMAND(UTIL_VarArgs("arp_h9_soldier_used %d %d %d %d %d %d\n", Me, Him, pS->Side, pS->Leader, pS->Staying ? 1 : 0, pS->HoldFire ? 0 : 1));
}

// msscript_soldier_order <soldier> <order> <player>: Apollo RP's answer (ORDERS, above)
static void Cmd_SoldierOrder()
{
	int Me = atoi(CMD_ARGV(1)), Him = atoi(CMD_ARGV(3));
	CMSMonster *pBody;
	soldier_t *pS = FactionOn() ? FreeByBody(Me, pBody) : NULL;
	if (!pS)
	{
		SERVER_PRINT(UTIL_VarArgs("msscript: no living faction soldier #%d\n", Me));
		return;
	}
	if (!Order(*pS, pBody, CMD_ARGV(2), Him))
		SERVER_PRINT("msscript_soldier_order <soldier> <follow|stay|free|disengage|engage> <player>\n");
}

// while the engine takes precaches: the scripts, the sides' models (the values of the map before, or of server.cfg) and the gun
void MSGuards_MapStart()
{
	s_Men.clear();
	s_Free.clear();
	s_NextFree = s_NextLook = s_NextAlive = 0;
	CVAR_SET_STRING(s_Alive.name, ""); // none yet on this map
	s_Fallen.clear();
	for (int n = 0; n <= GD_POSTS; n++)
	{
		s_Posts[n].Used = false;
		s_Posts[n].Model.clear();
	}
	for (int l = 0; l < 3; l++)
		s_Models[l].clear();
	s_Gun.clear();
	s_Ready = s_Was = s_Told = false;
	s_NextTick = 0;
	s_Mark = ALLOC_STRING(GD_MARK);
	if (g_pfnMSMonsterDied != Died) // pickups.cpp's, set as the map started; lurkers.cpp puts its own before this one later
	{
		s_pfnNextDied = g_pfnMSMonsterDied;
		g_pfnMSMonsterDied = Died;
	}
	if (!MSHost_RoleplayMapName(STRING(gpGlobals->mapname)) && MSHost_Mode() != MSMODE_ADVENTURE && CvarNum("arp_h9_guards", 0) == 0 &&
		CvarNum("arp_h9_factionai", 0) == 0)
		return;
	g_fInPrecache = true;
	MSHost_SpawnMonster(GD_SCRIPT, g_vecZero, g_vecZero);
	MSHost_SpawnMonster(FA_SCRIPT, g_vecZero, g_vecZero);
	g_fInPrecache = false;
	s_Ready = true;
	if (FileThere(GD_DEFAULT_MODEL))
		PRECACHE_MODEL((char *)GD_DEFAULT_MODEL);
	static const char *s_Lists[3] = {"arp_h9_models_msr", "arp_h9_models_ins", "arp_h9_models_pro"};
	for (int l = 0; l < 3; l++)
	{
		// GD_LOOKS of the list, picked at random, so that a long list does not fill the engine's table of models
		std::vector<std::string> List = ListedModels(s_Lists[l]);
		for (size_t i = List.size(); i > 1; i--)
			std::swap(List[i - 1], List[RANDOM_LONG(0, (int)i - 1)]);
		for (size_t i = 0; i < List.size() && s_Models[l].size() < GD_LOOKS; i++)
		{
			if (Precached(List[i]) || !FileThere(List[i].c_str()))
			{
				if (Precached(List[i]))
					s_Models[l].push_back(List[i]);
				continue;
			}
			PRECACHE_MODEL((char *)STRING(ALLOC_STRING(List[i].c_str())));
			s_Models[l].push_back(List[i]);
		}
	}
	std::string Gun = CvarText("arp_h9_guard_gun", "");
	if (Gun.empty())
		Gun = ArpCfgValue("arp_h9_guard_gun");
	if (Gun.empty())
		Gun = "models/p_ak47.mdl";
	if (FileThere(Gun.c_str()))
	{
		PRECACHE_MODEL((char *)STRING(ALLOC_STRING(Gun.c_str())));
		s_Gun = Gun;
	}
}

void MSGuards_MapEnd()
{
	s_Men.clear();
	s_Free.clear();
	s_Fallen.clear();
	s_Ready = s_Was = false;
}

static void Cmd_Post()
{
	int n = atoi(CMD_ARGV(1));
	if (n < 1 || n > GD_POSTS)
	{
		SERVER_PRINT("msscript_guard_post <n 1-64> <x> <y> <z> <yaw> <side> <model> [count], or <n> off\n");
		return;
	}
	post_t &P = s_Posts[n];
	if (!stricmp(CMD_ARGV(2), "off"))
	{
		P.Used = false;
		for (size_t i = 0; i < s_Men.size(); i++)
			if (s_Men[i].Post == n && !s_Men[i].Remove && s_Men[i].State != GD_LEAVING)
				Leave(s_Men[i], true);
		return;
	}
	if (CMD_ARGC() < 8)
	{
		SERVER_PRINT("msscript_guard_post <n 1-64> <x> <y> <z> <yaw> <side> <model> [count], or <n> off\n");
		return;
	}
	Vector At(atof(CMD_ARGV(2)), atof(CMD_ARGV(3)), atof(CMD_ARGV(4)));
	float Yaw = atof(CMD_ARGV(5));
	int Side = atoi(CMD_ARGV(6)), Count = CMD_ARGC() >= 9 ? atoi(CMD_ARGV(8)) : 1;
	std::string Model = CMD_ARGV(7);
	Count = Count < 1 ? 1 : Count > GD_EACH ? GD_EACH : Count;
	bool Moved = !P.Used || (P.At - At).Length() > 1.0f || fabs(UTIL_AngleDiff(P.Yaw, Yaw)) > 1.0f;
	bool Changed = P.Used && (P.Side != Side || stricmp(P.Model.c_str(), Model.c_str()));
	P.Used = true;
	P.At = At;
	P.Yaw = Yaw;
	P.Side = Side;
	P.Model = Model;
	P.Count = Count;
	for (size_t i = 0; i < s_Men.size(); i++)
	{
		soldier_t &S = s_Men[i];
		if (S.Post != n || S.Remove || S.State == GD_LEAVING)
			continue;
		if (S.Slot >= Count)
		{
			Leave(S, true);
			continue;
		}
		CMSMonster *pBody = BodyOf(S);
		if (Changed)
		{
			S.Side = Side;
			S.Wears = PickModel(Side, Model);
			if (pBody)
			{
				Dress(S, pBody);
				if (S.Target)
					Drop(S, pBody, "h9_new_side");
			}
		}
		if (Moved)
		{
			S.Home = SlotHome(P, S.Slot);
			S.Yaw = Yaw;
			if (pBody)
			{
				SetHome(S, pBody);
				if (!S.Target && !Fighting(pBody))
					Drop(S, pBody, "h9_new_post"); // the script walks it to its new place
			}
		}
	}
}

static void Cmd_Hunt()
{
	int Player = atoi(CMD_ARGV(1)), Side = atoi(CMD_ARGV(2)), Count = atoi(CMD_ARGV(3));
	std::string Model = CMD_ARGV(4);
	if (CMD_ARGC() < 5 || !LivePlayer(Player))
	{
		SERVER_PRINT("msscript_hunt <living player> <side> <count> <model>\n");
		return;
	}
	if (!On())
	{
		SERVER_PRINT("msscript: no hunters: the soldiers are off (arp_h9_guards), or their script was not loaded as the map started\n");
		return;
	}
	int Alive = 0;
	for (size_t i = 0; i < s_Men.size(); i++)
		Alive += !s_Men[i].Post && !s_Men[i].Remove;
	Count = min(min(max(Count, 1), GD_HUNT_EACH), GD_HUNT_MAX - Alive);
	int Made = Count > 0 ? Place(Player, Side, Count, Model) : 0;
	ALERT(at_console, "msscript: %d of %d hunters of side %d come for %s\n", Made, Count, Side, STRING(INDEXENT(Player)->v.netname));
}

static void Cmd_HuntEnd()
{
	int Player = atoi(CMD_ARGV(1));
	for (size_t i = 0; i < s_Men.size(); i++)
		if (!s_Men[i].Post && s_Men[i].Hunted == Player && !s_Men[i].Remove)
		{
			if (s_Men[i].State == GD_LEAVING)
				s_Men[i].Ended = true; // already walking off: Apollo RP called it off, so its going is not told
			else
				Leave(s_Men[i], true);
		}
}

// A round of a soldier's that hit the player it fights (soldier.script): a guard's, a hunter's or a faction soldier's
static void Cmd_Shot()
{
	int Me = atoi(CMD_ARGV(1)), Him = atoi(CMD_ARGV(2));
	for (size_t i = 0; i < s_Men.size() + s_Free.size(); i++)
	{
		soldier_t &S = i < s_Men.size() ? s_Men[i] : s_Free[i - s_Men.size()];
		CMSMonster *pBody = BodyOf(S);
		if (!pBody || pBody->entindex() != Me)
			continue;
		edict_t *pVictim = LivePlayer(Him);
		if (!pVictim || Him != S.Target || (pVictim->v.origin - pBody->pev->origin).Length() > CvarNum("arp_h9_guard_range", 1200) * 2)
		{
			ALERT(at_console, "msscript: soldier #%d's round on %d is not counted (%s)\n", Me, Him, !pVictim ? "no living player" : Him != S.Target ? "not its foe" : "too far");
			return;
		}
		bool Plain = CvarNum("arp_h9_guard_damage_mode", 0) == 0;
		float Before = pVictim->v.health;
		if (Plain)
			MSHost_PlayerHurt(pVictim, pBody->pev, pBody->pev, Damage(), DMG_BULLET);
		else
			MSHost_PlayerTakeDamage(pVictim, pBody->pev, pBody->pev, Damage(), DMG_BULLET);
		ALERT(at_console, "msscript: soldier #%d hits %s for %.0f (%s): hp %.0f -> %.0f\n", Me, STRING(pVictim->v.netname), Damage(), Plain ? "a player's shot" : "a monster's blow",
			  Before, pVictim->v.health);
		return;
	}
}

// The foes of its side's list that are in play, within arp_h9_guard_range, and in its sight
static void FoeCounts(soldier_t &S, CMSMonster *pBody, int &nListed, int &nNear, int &nSeen)
{
	int Ids[GD_FOES], n = MSGuard_Foes(CvarText("arp_h9_guard_foes", ""), S.Side, Ids, GD_FOES);
	float Range = CvarNum("arp_h9_guard_range", 1200);
	nListed = nNear = nSeen = 0;
	for (int f = 0; f < n; f++)
		if (CBaseEntity *pFoe = Foe(Ids[f]))
		{
			nListed++;
			if ((pFoe->pev->origin - pBody->pev->origin).Length() > Range)
				continue;
			nNear++;
			nSeen += Sees(pBody->pev->origin + Vector(0, 0, 28), EyesOf(pFoe), pBody->edict());
		}
}

static void Cmd_Guards()
{
	int nPosts = 0;
	for (int n = 1; n <= GD_POSTS; n++)
		nPosts += s_Posts[n].Used;
	SERVER_PRINT(UTIL_VarArgs("soldiers: %s, %d posts, %d soldiers, gun %s, models %d/%d/%d\n", On() ? "on" : s_Ready ? "off" : "not loaded on this map", nPosts, (int)s_Men.size(),
							  s_Gun.empty() ? "none" : s_Gun.c_str(), (int)s_Models[0].size(), (int)s_Models[1].size(), (int)s_Models[2].size()));
	for (int n = 1; n <= GD_POSTS; n++)
		if (s_Posts[n].Used)
		{
			const post_t &P = s_Posts[n];
			SERVER_PRINT(UTIL_VarArgs("  post %d: %.0f %.0f %.0f facing %.0f, side %d, %d soldiers, %s\n", n, P.At.x, P.At.y, P.At.z, P.Yaw, P.Side, P.Count, P.Model.c_str()));
		}
	for (size_t i = 0; i < s_Men.size(); i++)
	{
		soldier_t &S = s_Men[i];
		CMSMonster *pBody = BodyOf(S);
		edict_t *pTarget = S.Target ? INDEXENT(S.Target) : NULL;
		char szWho[32];
		if (S.Post)
			_snprintf(szWho, sizeof(szWho) - 1, "post %d.%d", S.Post, S.Slot + 1);
		else
			_snprintf(szWho, sizeof(szWho) - 1, "hunter of %d", S.Hunted);
		szWho[sizeof(szWho) - 1] = 0;
		if (pBody)
		{
			int nListed, nNear, nSeen;
			FoeCounts(S, pBody, nListed, nNear, nSeen);
			SERVER_PRINT(UTIL_VarArgs("  #%d %s, side %d: %s, hp %.0f, %.0f from its place, target %s, foes %d listed %d near %d seen, %s\n", pBody->entindex(), szWho, S.Side,
									  s_StateName[S.State], pBody->pev->health, (pBody->pev->origin - S.Home).Length(),
									  pTarget ? STRING(pTarget->v.netname) : Fighting(pBody) ? "a monster" : "none", nListed, nNear, nSeen, S.Wears.c_str()));
		}
		else
			SERVER_PRINT(UTIL_VarArgs("  %s, side %d: dead, back in %.0f s once unseen\n", szWho, S.Side, max(S.Until - gpGlobals->time, 0.0f)));
	}
	SERVER_PRINT(UTIL_VarArgs("faction soldiers: %s, %d of them, alive \"%s\"\n", FactionOn() ? "on" : s_Ready ? "off (arp_h9_factionai)" : "not loaded on this map",
							  (int)s_Free.size(), CVAR_GET_STRING(s_Alive.name)));
	for (size_t i = 0; i < s_Free.size(); i++)
	{
		soldier_t &S = s_Free[i];
		CMSMonster *pBody = BodyOf(S);
		if (!pBody)
			continue;
		edict_t *pTarget = S.Target ? INDEXENT(S.Target) : NULL;
		edict_t *pLeader = S.Leader ? LivePlayer(S.Leader) : NULL;
		char szOrder[64];
		if (pLeader)
			_snprintf(szOrder, sizeof(szOrder) - 1, "follow %s", STRING(pLeader->v.netname));
		else
			_snprintf(szOrder, sizeof(szOrder) - 1, "%s", S.Staying ? "staying" : "free");
		szOrder[sizeof(szOrder) - 1] = 0;
		int nListed, nNear, nSeen;
		FoeCounts(S, pBody, nListed, nNear, nSeen);
		SERVER_PRINT(UTIL_VarArgs("  #%d side %d: %s, %s, %s, hp %.0f, at %.0f %.0f %.0f, target %s, foes %d listed %d near %d seen, %s\n", pBody->entindex(), S.Side,
								  S.State == GD_FIGHTING ? "fighting" : "not fighting", szOrder, S.HoldFire ? "disengaged" : "engaged", pBody->pev->health,
								  pBody->pev->origin.x, pBody->pev->origin.y, pBody->pev->origin.z,
								  pTarget ? STRING(pTarget->v.netname) : Fighting(pBody) ? "a monster" : "none", nListed, nNear, nSeen, S.Wears.c_str()));
	}
}

// pickups.cpp: a soldier's body drops nothing
bool MSGuards_IsSoldier(CMSMonster *pMonster)
{
	if (!pMonster)
		return false;
	if (pMonster->pev->noise1 && !strcmp(STRING(pMonster->pev->noise1), GD_MARK))
		return true;
	// a faction soldier that died before it was taken up (within a second of a map's or a story's spawn)
	std::string Name = pMonster->m_ScriptName.c_str();
	std::replace(Name.begin(), Name.end(), '\\', '/');
	return !stricmp(Name.c_str(), FA_SCRIPT);
}

void MSGuards_Register()
{
	REG_SVR_COMMAND("msscript_guard_post", Cmd_Post);
	REG_SVR_COMMAND("msscript_hunt", Cmd_Hunt);
	REG_SVR_COMMAND("msscript_hunt_end", Cmd_HuntEnd);
	REG_SVR_COMMAND("msscript_guard_shot", Cmd_Shot);
	REG_SVR_COMMAND("msscript_guards", Cmd_Guards);
	CVAR_REGISTER(&s_Alive); // FACTION AI
	REG_SVR_COMMAND("msscript_soldier", Cmd_Soldier);
	REG_SVR_COMMAND("msscript_soldiers_clear", Cmd_SoldiersClear);
	REG_SVR_COMMAND("msscript_soldier_used", Cmd_SoldierUsed);
	REG_SVR_COMMAND("msscript_soldier_order", Cmd_SoldierOrder);
}
