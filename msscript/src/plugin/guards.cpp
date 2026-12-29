// msscript: Apollo RP's soldiers (arp_h9_guards, a cvar of Apollo RP's; this file only reads it). Each is a body of msscript's
// (scripts/h9/soldier.script) in a side's player model: a guard at a post of a town, or a hunter sent after a wanted player.
// Apollo RP says where the posts are and whom each side shoots; the soldiers do the rest.
//
// The server's console, from Apollo RP:
//   msscript_guard_post <n> <x> <y> <z> <yaw> <side> <model> [count] [gun] [name]   post n (1 to 64): a standing player's origin, the
//       way the soldiers face, their side, their player model, how many (1 to 4, default 1), a gun of the post's own (POST GUNS, below;
//       - or any word that is no gun: none) and a name of the post's own (POST NAMES, below; one argument, quoted).
//       Sent again with other values, the post changes: its living soldiers take the new side, model, gun and name where they stand,
//       and go to its new place
//   msscript_guard_post <n> off     its soldiers walk off and go once nobody sees them
//   msscript_hunt <player> <side> <count> <model>   that many soldiers (1 to 6) of the side come where the player does not see
//       them, and go after him
//   msscript_hunt_end <player>      his hunters walk off and go once nobody sees them
// Sides are Apollo RP's: 1 the Middle Sea Republic, 2 the Insurrection, 3 the Proletarians, 100 and over a player-made faction, 99 a
// post of no faction (guards.ini side neutral: its guards shoot only whoever hurt one of them; they wear and carry what the
// Proletarians' do unless the post says otherwise).
// A model that was not precached as the map started is not worn: one of the side's list is (arp_h9_models_msr, _ins, _pro).
//
// POST MODELS AND POST GUNS. A post line of the map's guards.ini (Apollo RP's configs/arp/maps/<map>/guards.ini, else
// configs/arp/guards.ini) may name its own player model (model <name>) and gun (gun <weapon>: TS's number, or the name of its p_
// model, m60 or mininglaser). msscript reads those lines as the map starts and precaches what they name, so that msscript_guard_post
// may name them later. A post's gun is in its soldiers' hands first, ahead of their side's loadout, its p_ model in the hand and its
// stance by how it is held (the M60 and the mining laser two-handed: idle_twohanded, aim_twohanded, shoot_twohanded). A gun the
// map did not precache, or that the game library lacks (the mining laser without reTS's h9_mininglaser), is left out: the side's
// loadout alone.
// POST NAMES. A post line's name "<text>" (quoted, up to 31 characters) is what its soldiers are called, on Apollo RP's look-at plaque
// (netname) and to msscript (the display name), in place of their side's ("Guard" for a neutral post): the Mineral Trader's guard is
// a "Proletarian Miner". Apollo RP reads the word and sends it last; the precache pass below reads a quoted word as one.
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
// monster's blow (MSHost_PlayerTakeDamage: the difficulty, armour, class and shield cut it); on an adventure map always 1.
// arp_h9_guard_gunmodel 1 puts arp_h9_guard_gun in its hand: an entity that follows the body (MOVETYPE_FOLLOW; the client fits it to the bones).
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
//   msscript_patrol <town> <side> <x> <y> <z> <x1> <y1> <z1> <x2> <y2> <z2> ["model"]   a patrol soldier (PATROLS, below)
//   msscript_patrol_end <town>                              the town's patrol soldiers walk off and go once nobody sees them
//   msscript_patrols_alive                                  a cvar: "town:side:count;...", the living patrol soldiers not walking off
//
// PATROLS (Apollo RP's arp_h9_patrols_towns). A patrol soldier is a faction soldier that belongs to a town: it does not walk about as
// its AI does but from one roam spot of its town to another (civilians.cpp's spots inside the box msscript_patrol gives, PA_NEAR to
// PA_FAR on, a stay of PA_STAY_MIN to PA_STAY_MAX at each), along the map's net of points (lurkers.h) where it has one. After a fight
// it walks on from where it stands; with no headway for PA_STUCK seconds it takes another spot, and after PA_LOST of them, unseen,
// it is put at a spot of its town nobody sees. Its orders are a faction soldier's; free puts it back on its rounds.
//
// FOOTING (Apollo RP's arp_h9_npc_footing). msmonsterserver.cpp asks before each step of a monster's walk (Footing): every body that
// carries the mark of a soldier or of a citizen (civilians.cpp) does not step where it would stand over a fall deeper than GD_DROP or
// in water deeper than GD_WADE over the floor; its walk turns aside as from a wall, or stops. One that stands in such water already
// may step anywhere, so that it can get out. Every other monster walks as before.
//
// STRATEGY (HAVOC 9's Strategy mode, ts_strategy.amxx; docs/STRATEGY.txt). On a Strategy map (an h9_st_ map, or one whose mapconfig
// sets st_enabled 2: world.cpp, MSHost_Strategy) the soldiers are loaded as the map starts and are on whatever arp_h9_guards and
// arp_h9_factionai say (Apollo RP's switches: Apollo RP stands down there, and its arp.cfg may not run). The mode publishes arp_h9_guard_foes from its
// players' team fields, and sends its posts (msscript_guard_post, side 99 for the neutral defenders) and its own soldiers
// (msscript_soldier) and orders (msscript_soldier_order, ORDERS below).
//
// SOLDIERS AT WAR. On a Strategy map (and on any map with msscript_soldier_wars 1; default 0) the soldiers of two sides at war are
// each other's foes. Two sides are at war once arp_h9_guard_foes has listed, for one of them, an entity whose team field is the
// other (guards_calc.h, MSGuard_Wars): Strategy's side 1 lists side 2's players, its side 99 both sides'. A war once seen is kept
// for the map. The soldiers' race (hguard) is its own ally; for two soldiers of sides at war msscript's word on their relationship
// (msmonsterserver.cpp, IRelationship) is hate instead, so each one's own AI sees, takes and shoots the other as it does a mutant:
// the sight is the engine's look that each soldier takes anyway (every half second, its allies included), so no trace is added.
// Neutral posts (99) never fight each other. Elsewhere (Apollo RP's roleplay maps, adventure maps) nothing of this changes: there
// Apollo RP's list puts the Republic and the Insurrection at war too, but its guards have never fought each other, and do not.
//
// THE COST AT 64 TO 128 PLAYERS (a Strategy map only; elsewhere as before). A soldier looks for its foes every GD_AIM seconds, each
// at its own moment (a random start), and at most GD_AIMS_FRAME soldiers look in one frame: the others look in the next. Each look
// traces only to the foe it has and to the others nearest first, until one is seen, and to at most GD_LOOKS_ST of them
// (MSGuard_PickNear): the nearest visible foe, as before, unless six nearer ones are all hidden.
//
// The server's console: msscript_guards lists the posts, the soldiers and the faction soldiers.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "Stats/Races.h"
#include "Script.h"
#include "mshost.h"
#undef vector
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>
#include <string>
#include <map>
#include <vector>
#include <algorithm>
#include "lurkers.h"
#include "guards_calc.h"
#include "../../../rcbot-patch/src/bot_round.h" // ROUND: the way round a box, the bots' own
#include "shielding.h" // MSBlade_Stops
#include "rets_api.h"

const rets_interface_t *MSPlugin_ReTS(); // plugin.cpp: reTS's table, NULL without it

CBaseEntity *MSHost_Entity(int idx);
extern void (*g_pfnMSMonsterDied)(CMSMonster *pMonster, entvars_t *pevAttacker); // msmonsterserver.cpp
extern bool (*g_pfnMSMonsterFooting)(CMSMonster *pMonster, const Vector &To); // msmonsterserver.cpp: FOOTING, below
extern bool (*g_pfnMSMonsterRelation)(CMSMonster *pMonster, CMSMonster *pOther, int &Relation); // msmonsterserver.cpp: SOLDIERS AT WAR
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
#define GD_LOOK_SEEN 1.0f	// how often a dead guard waiting to come back, or a soldier walking off, asks whether anybody sees it
#define GD_HUNT_NEAR 700.0f // where a hunter comes: this far from its player at least
#define GD_HUNT_FAR 2400.0f // and at most
#define GD_HUNT_ALONE 120.0f // seconds a hunter may be unseen and unable to reach anybody
#define GD_HUNT_STUCK 45.0f // seconds unseen without coming nearer
#define GD_STRUCK 15.0f		// seconds one who hurt a hunter is its foe
#define GD_PATH 48
#define GD_FOES 128
#define GD_LOOKS 6			// models of each side precached on a map
#define GD_ARPCFG "addons/amxmodx/configs/arp/arp.cfg"
#define GD_BOTSCFG "addons/amxmodx/configs/tsrp_roambots.cfg"
#define GD_GUNS 4			  // weapons a soldier carries at the most
#define GD_DISARM_REACH 110.0f // a blow of a player's bare hands or blade from this near may knock its weapon away
#define GD_DROP_LIFE 120.0f	  // seconds a knocked-away weapon lies on the ground for somebody to take
#define GD_PUNCH 12.0f		  // a bare-handed soldier's punch on a player
#define FA_SCRIPT "h9/faction_soldier" // a faction soldier (FACTION AI, below)
#define FA_EACH 6			// faction soldiers one msscript_soldier makes
#define FA_LOOK 1.0f		// between two looks for bodies of faction soldiers to take up
#define FA_CLOSE 150.0f		// a follower this near its leader stands
#define FA_BEHIND 80.0f		// a follower left behind is put this far behind him
#define FA_LOST 6.0f		// seconds a follower may be out of its leader's sight before it is put behind him
#define PA_NEAR 300.0f		// a patrol soldier's next spot is this far on at least (PATROLS, below)
#define PA_FAR 1500.0f		// and at most, where its town has one
#define PA_STAY_MIN 2.0f	// seconds it stands at a spot
#define PA_STAY_MAX 8.0f
#define PA_STUCK 12.0f		// seconds without headway: another spot
#define PA_LOST 3			// spots given up in a row: it is put at one of its town unseen
#define GD_DROP 72.0f		// FOOTING: no step over a fall deeper than this
#define GD_WADE 24.0f		// nor into water deeper than this over the floor
#define GD_SIDE_NEUTRAL 99	// Apollo RP's post of no faction (side neutral)
#define GD_GUARDS_INI "addons/amxmodx/configs/arp/maps/%s/guards.ini" // POST MODELS AND POST GUNS
#define GD_GUARDS_ANY "addons/amxmodx/configs/arp/guards.ini"
#define GD_AIMS_FRAME 12	// STRATEGY: soldiers that look for foes in one frame at the most
#define GD_LOOKS_ST 6		// STRATEGY: traces to foes other than its own in one look at the most
#define GD_WARS 32			// SOLDIERS AT WAR: pairs of sides kept for a map
#define FA_LEASH 600.0f		// ORDERS: how far from its point a soldier that holds one chases (STRATEGY.txt, st_ai_leash)
#define FA_ARRIVE 96.0f		// ORDERS: within this of its point it is there
#define FA_PASS 120.0f		// ORDERS: this near a point of its way it heads for the next (48, and a run's 240 units a second for GD_AIM)
#define FA_STRUCK 6.0f		// ORDERS: seconds one who hurt a soldier on a move is its foe
#define FA_UNSEEN 3.0f		// ORDERS: seconds without a sight of its foe after which it goes on
#define FA_STRAY 300.0f		// ORDERS: farther than this from its way it is given a new way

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

enum // ORDERS to a point (FACTION AI, below)
{
	FA_ORDER_NONE = 0,
	FA_ORDER_MOVE,
	FA_ORDER_ATTACK,
	FA_ORDER_DEFEND
};

struct post_t
{
	bool Used;
	Vector At; // a standing player's origin
	float Yaw;
	int Side;
	std::string Model; // as Apollo RP named it
	int Count;
	int Gun; // its own gun (TS's number), 0: its side's loadout alone
	std::string Name; // its own name for its soldiers (POST NAMES), "": its side's
	string_t NameStr; // Name in the engine's strings, made once for the map as a soldier is first dressed; 0: not yet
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
	float NextLook;	 // its next look whether anybody sees it (a dead guard waiting, a soldier walking off)
	int Guns[GD_GUNS]; // its weapons (TS's numbers), its side's loadout; the first in its hands
	int Ammo[GD_GUNS]; // each one's rounds left, -1 a melee weapon's (no end)
	int nGuns, Gun;	   // how many it has; the one in its hands (an index), -1 its bare hands
	bool GunsSet;	   // given its loadout
	int GunShown;	   // the weapon its script was last set for (0 the bare hands, -1 none yet)
	std::string GunModel; // the model of the gun entity in its hand
	float LastSaw;	 // when it last saw its foe
	float Company;	 // a hunter: when it was last seen or could reach somebody
	float BestWalk, BestAt; // a hunter: the shortest way it has had, and when
	int Target;		 // the foe Apollo RP's list gave it, 0: none
	bool Hazy = false; // haze stands about: its script was last told how far off its foe is in it (Steady)
	int AimAt = 0;	 // STRATEGY: the person it aims at, since when, when it may fire and when it last saw it (Steady)
	float AimSince = 0, AimReady = 0, AimSeen = 0;
	bool Woke;		 // its script's home is set
	bool Fresh;		 // a new place: it comes at once, seen or not
	bool Held; // ZONE SOLDIERS: it would come back, and somebody is too near or looks
	bool Returning;	 // a guard gave up a chase
	bool Ended;		 // a hunter is walking off by msscript_hunt_end
	bool Remove;
	int Leader;		 // a faction soldier: the player it follows, 0: none
	float LeaderSaw; // when it last saw him
	bool Staying;	 // a faction soldier holds where it stands
	bool HoldFire;	 // a faction soldier fights nobody (disengaged)
	int HoldBy;		 // the player who gave that order, 0: none
	float HoldByHealth; // his health at the last step, to see him hurt
	bool Defending;	 // held fire, it fights back now (arp_h9_factionai_defend): its script fights while this is so
	short Path[GD_PATH];
	int nPath, AtPath;
	std::string Town;	   // a patrol soldier's town (PATROLS), "": none
	Vector BoxMin, BoxMax; // the box of its town's spots
	Vector Goal;		   // the spot it walks to, when HasGoal
	bool HasGoal, RoamOff; // RoamOff: its AI's own walk about is off
	float GoalSince, GoalBest, StayUntil;
	int Stucks;			   // spots given up in a row
	int Ordered;		   // ORDERS: a faction soldier's order to a point (FA_ORDER_*), FA_ORDER_NONE: none
	Vector OrderAt;		   // its point
	float Leash;		   // how far from its point it chases while it holds it
	bool Arrived;		   // a move or an attack has come to its point: it holds it now
	float NextWay;		   // when it may ask for a long way again (MSLurk_LongPath)
	float NextJam, Aside;  // JAMS: the next look whether it gets on; until when it goes aside
	Vector JamAt, AsideAt; // where it was at the last look; where aside
	bool Settled;		   // it stands near its point, whose very spot is taken
	float Stray;		   // how far from the next point of its way counts as off it
	float Unseen, FightAt; // ORDERS: since when it does not see what it fights on its way; when that fight began (0: none)
	int RoundEnt, RoundShut, RoundCorner; // ROUND: the building or vehicle it goes round, the corners that proved shut, the one it makes for
	float RoundNext, RoundTill, RoundOpen;
	int Parked;			   // SEATS: the vehicle it rides in, hidden (Strategy's board), 0: none
	bool ParkDies;		   // it dies with that vehicle (st_veh_crew_dies)
	int ParkSolid, ParkMove; // its solid and movetype before it boarded
	float ParkTake;		   // and its takedamage
	float HurtAt[MAXPLAYERS + 1];	// when each attacker was told
	float StruckAt[MAXPLAYERS + 1]; // when each last hurt it
};
static std::vector<soldier_t> s_Men;
static std::vector<soldier_t> s_Free; // the faction soldiers (FACTION AI, below)
static std::vector<EHANDLE> s_Fallen; // bodies whose mark goes once pickups.cpp has seen it
static std::vector<std::string> s_Models[3]; // the precached models of arp_h9_models_msr, _ins and _pro
static std::string s_Gun;					 // the precached gun, "": none
static std::vector<std::string> s_PostModels; // POST MODELS: the models guards.ini's posts name, precached
static std::vector<int> s_PostGuns;			 // POST GUNS: the guns they name, precached
static bool s_Ready;						 // the script was precached on this map
static bool s_Was, s_Told;
static float s_NextTick;
static string_t s_Mark;
static string_t s_Names[5]; // the soldiers' names (Dress), made again on each map: the engine's strings go with the map
static void (*s_pfnNextDied)(CMSMonster *pMonster, entvars_t *pevAttacker);

// A cvar, found once: CVAR_GET_POINTER walks the engine's whole list. One not there yet is asked for again next time.
struct known_cvar_t
{
	std::string Name;
	cvar_t *pCvar;
};
static std::vector<known_cvar_t> s_Cvars;

static cvar_t *CvarFind(const char *pszName)
{
	for (size_t i = 0; i < s_Cvars.size(); i++)
		if (s_Cvars[i].Name == pszName)
			return s_Cvars[i].pCvar;
	cvar_t *pCvar = CVAR_GET_POINTER(pszName);
	if (pCvar)
	{
		known_cvar_t K;
		K.Name = pszName;
		K.pCvar = pCvar;
		s_Cvars.push_back(K);
	}
	return pCvar;
}

static float CvarNum(const char *pszName, float Default)
{
	cvar_t *pCvar = CvarFind(pszName);
	return pCvar ? pCvar->value : Default;
}

static const char *CvarText(const char *pszName, const char *pszDefault)
{
	cvar_t *pCvar = CvarFind(pszName);
	return pCvar && pCvar->string && *pCvar->string ? pCvar->string : pszDefault;
}

static bool On()
{
	return MSHost_MapStarted() && s_Ready && (MSHost_Strategy() || CvarNum("arp_h9_guards", 1) != 0);
}

// HOW WELL A STRATEGY SOLDIER SHOOTS AT A PERSON (guards_calc.h, docs\STRATEGY.txt 14.6): st_soldier_skill, and the single numbers over it
// (-1: the skill's). Strategy's maps only
static cvar_t s_AimCvar[] = {
	{"st_soldier_skill", "1", FCVAR_SERVER},   // 1 easy, 2 the middle, 3 as Apollo RP's soldiers shoot
	{"st_soldier_near", "-1", FCVAR_SERVER},   // percent of rounds that hit a person within 300 units
	{"st_soldier_far", "-1", FCVAR_SERVER},	   // and at 1600
	{"st_soldier_react", "-1", FCVAR_SERVER},  // seconds from seeing a person to the first round, up to 0.4 more
	{"st_soldier_steady", "-1", FCVAR_SERVER}, // seconds on one person until it aims its best
	{"st_soldier_crowd", "-1", FCVAR_SERVER},  // so many shoot at one person their best, the others half as well; 0 all
	{"st_soldier_damage", "-1", FCVAR_SERVER}, // times arp_h9_guard_damage, on a person
};
// Asked by name: Metamod registers a copy, so the struct's own value never leaves its default
static float AimNum(int i)
{
	static cvar_t *s_p[sizeof(s_AimCvar) / sizeof(s_AimCvar[0])];
	if (!s_p[i])
		s_p[i] = CVAR_GET_POINTER(s_AimCvar[i].name);
	return s_p[i] ? s_p[i]->value : (float)atof(s_AimCvar[i].string);
}
static msguardaim_t AimSkill()
{
	msguardaim_t A = MSGuard_AimSkill((int)AimNum(0));
	if (AimNum(1) >= 0)
	{
		A.Near = AimNum(1);
		A.Far = A.Far < 0 ? A.Near : A.Far;
	}
	if (AimNum(2) >= 0 && A.Near >= 0)
		A.Far = AimNum(2);
	if (AimNum(3) >= 0)
	{
		A.ReactMin = AimNum(3);
		A.ReactMax = A.ReactMin > 0 ? A.ReactMin + 0.4f : 0;
	}
	if (AimNum(4) >= 0)
		A.Steady = AimNum(4);
	if (AimNum(5) >= 0)
		A.Crowd = (int)AimNum(5);
	if (AimNum(6) >= 0)
		A.Damage = AimNum(6);
	return A;
}

// SOLDIERS AT WAR (above): the pairs of sides seen at war on this map, from arp_h9_guard_foes as it was last read
static cvar_t s_WarsCvar = {"msscript_soldier_wars", "0", FCVAR_SERVER};
static int s_Wars[2 * GD_WARS], s_nWars;
static std::string s_WarsFrom;
static int s_AimsLeft; // STRATEGY: looks left in this frame

static bool WarsOn() { return MSHost_Strategy() || CVAR_GET_FLOAT(s_WarsCvar.name) != 0; }

static int TeamOfEnt(int Id, void *)
{
	if (Id < 1 || Id >= gpGlobals->maxEntities)
		return 0;
	edict_t *pEdict = INDEXENT(Id);
	return pEdict && !pEdict->free ? pEdict->v.team : 0;
}

// The list is read again when it changes (Apollo RP and Strategy publish it twice a second)
static void LearnWars()
{
	if (!WarsOn())
		return;
	const char *pszFoes = CvarText("arp_h9_guard_foes", "");
	if (s_WarsFrom == pszFoes)
		return;
	s_WarsFrom = pszFoes;
	int Was = s_nWars;
	s_nWars = MSGuard_Wars(pszFoes, TeamOfEnt, NULL, s_Wars, s_nWars, GD_WARS);
	for (int i = Was; i < s_nWars; i++)
		ALERT(at_console, "msscript: the soldiers of sides %d and %d are at war\n", s_Wars[2 * i], s_Wars[2 * i + 1]);
}

// msmonsterserver.cpp's question for two monsters with a race: two soldiers of sides at war hate each other; false: their races say
static bool Relation(CMSMonster *pMe, CMSMonster *pOther, int &Relation)
{
	if (!s_nWars || !s_Mark || pMe->pev->noise1 != s_Mark || pOther->pev->noise1 != s_Mark || !WarsOn())
		return false;
	if (!MSGuard_AtWar(s_Wars, s_nWars, pMe->pev->team, pOther->pev->team))
		return false;
	Relation = RELATIONSHIP_HT;
	return true;
}

static const char *SideName(int Side)
{
	return Side == 1 ? "Middle Sea Republic soldier" : Side == 2 ? "Insurrection soldier" : Side == 3 ? "Proletarian soldier" : Side == GD_SIDE_NEUTRAL ? "Guard" : "Faction soldier";
}

// A model's path as long as the engine can keep it (MAX_QPATH, 64 with the end): a longer one is cut, and does not load. Its soldiers had no
// model on the server: no animation, so no speed, and they stood where they appeared for good, and nobody saw them
#define GD_PATH_MOST 63

static bool FileThere(const char *pszPath)
{
	if (strlen(pszPath) > GD_PATH_MOST)
	{
		ALERT(at_console, "msscript: %s is longer than %d characters, the engine cannot load it: not used\n", pszPath, GD_PATH_MOST);
		return false;
	}
	int Size = 0;
	byte *pFile = LOAD_FILE_FOR_ME((char *)pszPath, &Size);
	if (!pFile)
		return false;
	FREE_FILE(pFile);
	return true;
}

// A setting of Apollo RP's arp.cfg, as the file has it: for the server's first map, whose precache comes before Apollo RP registers its cvars
static std::string CfgValue(const char *pszPath, const char *pszName);
static std::string ArpCfgValue(const char *pszName) { return CfgValue(GD_ARPCFG, pszName); }

// A cvar's value as a config file sets it ("<name> "<value>""), "" when it does not: for a server's first map, before the plugin has its cvars
static std::string CfgValue(const char *pszPath, const char *pszName)
{
	int Size = 0;
	byte *pFile = LOAD_FILE_FOR_ME((char *)pszPath, &Size);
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

// THE WEAPONS. TS's own table (reTS dlls\ts_weapon_info.cpp): the model in a player's hand, its sound, how it is held (0 a melee weapon,
// 1 one hand, 2 two, 3 a pair), the damage of a round or a blow, a magazine's rounds; Rounds: a soldier's burst. The grenade is not a soldier's
struct gdweapon_t
{
	int Id;
	const char *Model, *Sound;
	int Hands;
	float Damage;
	int Rounds;
	int Clip;
};
static const gdweapon_t s_Weapons[] = {
	{1, "models/p_glock18.mdl", "weapons/glock/glock-fire.wav", 1, 24, 3, 17},
	{2, "models/p_beretta.mdl", "weapons/beretta/fire.wav", 1, 29, 2, 15},
	{3, "models/p_uzi.mdl", "weapons/uzi/uzi-fire.wav", 1, 22, 4, 32},
	{4, "models/p_m3.mdl", "weapons/m3/m3-fire.wav", 2, 12.5f, 1, 7},
	{5, "models/p_m4.mdl", "weapons/m4/m4-fire.wav", 2, 34, 3, 30},
	{6, "models/p_mp5sd.mdl", "weapons/mp5sd/mp5sd-fire.wav", 2, 18, 4, 30},
	{7, "models/p_mp5k.mdl", "weapons/mp5k/mp5k-fire.wav", 2, 28, 4, 30},
	{9, "models/p_mk23.mdl", "weapons/mk23/mk23-fire.wav", 1, 36, 2, 12},
	{11, "models/p_usas.mdl", "weapons/usas/usas-fire.wav", 2, 7, 2, 20},
	{12, "models/p_desert.mdl", "weapons/deagle/fire.wav", 1, 55, 1, 7},
	{13, "models/p_ak47.mdl", "weapons/ak47/fire.wav", 2, 36, 3, 30},
	{14, "models/p_fnh.mdl", "weapons/fnh/fnh-fire.wav", 1, 21, 2, 20},
	{15, "models/p_aug.mdl", "weapons/aug/aug-fire.wav", 2, 30, 3, 30},
	{16, "models/p_uzi_akimbo.mdl", "weapons/uzi/uzi-fire.wav", 3, 22, 5, 64},
	{17, "models/p_skorpion.mdl", "weapons/tmp/fire.wav", 1, 16, 4, 20},
	{18, "models/p_m82.mdl", "weapons/barrett/fire.wav", 2, 210, 1, 5},
	{19, "models/p_pdw.mdl", "weapons/pdw/fire.wav", 1, 16, 4, 40},
	{20, "models/p_spas12.mdl", "weapons/spas12/spas12-fire.wav", 2, 12, 1, 8},
	{21, "models/p_gold.mdl", "weapons/gold/gold-fire.wav", 3, 37, 2, 16},
	{22, "models/p_glock22.mdl", "weapons/glock22/glock22-fire.wav", 1, 41, 2, 15},
	{23, "models/p_ump.mdl", "weapons/ump/ump-fire.wav", 2, 30, 3, 25},
	{26, "models/p_mossberg.mdl", "weapons/mossberg/fire.wav", 2, 16, 1, 8},
	{27, "models/p_m16.mdl", "weapons/m16/fire.wav", 2, 40, 3, 18},
	{28, "models/p_ruger.mdl", "weapons/ruger/fire.wav", 1, 16, 2, 17},
	{30, "models/p_fnh_akimbo.mdl", "weapons/fnh/fnh-fire.wav", 3, 21, 4, 40},
	{31, "models/p_bull.mdl", "weapons/bull/fire01.wav", 1, 85, 1, 5},
	{32, "models/p_m60.mdl", "weapons/m60/m60-fire.wav", 2, 39, 5, 100},
	{33, "models/p_sawedoff.mdl", "weapons/sawedoff/fire.wav", 2, 23, 1, 2},
	{36, "models/p_contender.mdl", "weapons/contender/fire.wav", 1, 95, 1, 1},
	{37, "models/p_skorpion_ak.mdl", "weapons/tmp/fire.wav", 3, 16, 5, 40},
	// H9's reTS: the mining laser, on the M60's bones and held as it is; a player's barely hurts, a guard's hits as the M60 (POST GUNS)
	{45, "models/h9/p_mininglaser.mdl", "h9/mg42/fire.wav", 2, 39, 5, 100},
	// H9's reTS: Strategy's own ten (ts_weapon_info.cpp guns[]), on a Strategy map alone (GameHas)
	{54, "models/h9/p_halcyon.mdl", "h9/halcyon/fire.wav", 2, 31, 3, 30},
	{55, "models/h9/p_ripsaw.mdl", "h9/ripsaw/fire.wav", 2, 37, 3, 30},
	{56, "models/h9/p_kestrel.mdl", "h9/kestrel/fire.wav", 2, 21, 4, 30},
	{57, "models/h9/p_jackal.mdl", "h9/jackal/fire.wav", 2, 28, 4, 32},
	{58, "models/h9/p_monsoon.mdl", "h9/monsoon/fire.wav", 2, 29, 5, 100},
	{59, "models/h9/p_mauler.mdl", "h9/mauler/fire.wav", 2, 36, 5, 100},
	{60, "models/h9/p_meridian.mdl", "h9/meridian/fire.wav", 2, 92, 1, 7},
	{61, "models/h9/p_vulture.mdl", "h9/vulture/fire.wav", 2, 98, 1, 5},
	{62, "models/h9/p_warden.mdl", "h9/warden/fire.wav", 1, 30, 2, 12},
	{63, "models/h9/p_breaker.mdl", "h9/breaker/fire.wav", 2, 14, 1, 7},
	{25, "models/p_knife.mdl", "", 0, 30, 0, 0}, // the melee weapons: no rounds, no end
	{34, "models/p_katana.mdl", "", 0, 45, 0, 0},
	{35, "models/p_sealknife.mdl", "", 0, 20, 0, 0},
	{25, "models/h9/p_trenchknife.mdl", "", 0, 30, 0, 0}, // these two as a Strategy map has them (reTS's h9_fieldgear)
	{34, "models/h9/p_saber.mdl", "", 0, 45, 0, 0},
};
// The row of a weapon; the combat knife's and the katana's second rows (a Strategy map's own looks) only there
static const gdweapon_t *WeaponOf(int Id)
{
	const bool Own = (Id == 25 || Id == 34) && MSHost_Strategy() && CvarNum("h9_fieldgear", 0) != 0;
	const gdweapon_t *pFound = NULL;
	for (size_t i = 0; i < ARRAYSIZE(s_Weapons); i++)
		if (s_Weapons[i].Id == Id && (!pFound || Own))
			pFound = &s_Weapons[i];
	return pFound;
}

// The loadouts: [0] the Republic's, [1] the Insurrection's, [2] any other side's. Read as the map starts, their models and sounds
// precached: msscript_soldier_weapons_msr, _ins, _pro, else the bots' own (tsrp_roambots_msr_weapons, _insurgent_weapons), else these
static std::vector<int> s_Loadout[3], s_Mags[3]; // the weapons, and each one's spare magazines (the bots' "id:magazines"; 3 when it says none)
static cvar_t s_Melee = {"msscript_soldier_melee", "25", FCVAR_SERVER}; // the melee weapon after the guns (TS's number: 25 the knife, 34 the katana); 0: the fists
static cvar_t s_LoadoutCvar[3] = {{"msscript_soldier_weapons_msr", "", FCVAR_SERVER}, {"msscript_soldier_weapons_ins", "", FCVAR_SERVER},
	{"msscript_soldier_weapons_pro", "22", FCVAR_SERVER}};
static cvar_t s_Disarm = {"msscript_soldier_disarm", "35", FCVAR_SERVER}; // percent of the near blows of bare hands or a blade that knock its weapon away
static int LoadoutOf(int Side) { return Side == 1 ? 0 : Side == 2 ? 1 : 2; }

// POST GUNS. A weapon the game library has: the mining laser (45) only with reTS's h9_mininglaser, Strategy's own guns (54 up) only on its
// maps and up to reTS's h9_armyguns (0 without it)
static bool GameHas(int Id)
{
	if (Id >= 54)
		return MSHost_Strategy() && CvarNum("h9_armyguns", 0) >= Id && CvarNum("h9_customweapons", 1) != 0;
	return Id != 45 || CvarNum("h9_mininglaser", 0) != 0;
}

// A gun of guards.ini: TS's number, or the name of its p_ model (m60, mininglaser); 0: none of the table's
static int GunWord(const char *pszWord)
{
	if (*pszWord >= '0' && *pszWord <= '9')
		return WeaponOf(atoi(pszWord)) ? atoi(pszWord) : 0;
	for (size_t i = 0; i < ARRAYSIZE(s_Weapons); i++)
	{
		const char *pszName = strrchr(s_Weapons[i].Model, '/');
		pszName = pszName ? pszName + 1 : s_Weapons[i].Model;
		if (!strnicmp(pszName, "p_", 2))
			pszName += 2;
		size_t Len = strlen(pszName) - 4; // its .mdl
		if (strlen(pszWord) == Len && !strnicmp(pszName, pszWord, Len))
			return s_Weapons[i].Id;
	}
	return 0;
}

// "id:magazines,id:magazines" (the bots' form) or "id,id": the weapons in it this table has, at most GD_GUNS
static std::vector<int> ParseLoadout(const std::string &Text, std::vector<int> *pMags = NULL)
{
	std::vector<int> List;
	if (pMags)
		pMags->clear();
	for (const char *p = Text.c_str(); *p && List.size() < GD_GUNS;)
	{
		while (*p && (*p < '0' || *p > '9'))
			p++;
		if (!*p)
			break;
		int Id = atoi(p);
		while (*p >= '0' && *p <= '9')
			p++;
		int Mags = 3;
		if (*p == ':')
		{
			Mags = atoi(p + 1);
			for (p++; *p >= '0' && *p <= '9'; p++)
				;
		}
		if (WeaponOf(Id) && GameHas(Id) && std::find(List.begin(), List.end(), Id) == List.end())
		{
			List.push_back(Id);
			if (pMags)
				pMags->push_back(Mags < 0 ? 0 : Mags);
		}
	}
	return List;
}

static void LoadLoadouts()
{
	static const char *s_Bots[3] = {"tsrp_roambots_msr_weapons", "tsrp_roambots_insurgent_weapons", NULL};
	static const char *s_Default[3] = {"5,22", "13,22", "22"};
	static const char *s_Army[3] = {"54,62", "55,62", "62"}; // on a Strategy map: the sides' own, unless the cvar names others
	for (int l = 0; l < 3; l++)
	{
		std::string Text = CvarText(s_LoadoutCvar[l].name, "");
		if (GameHas(62) && (Text.empty() || Text == s_LoadoutCvar[l].string && l == 2))
			Text = s_Army[l];
		if (Text.empty() && s_Bots[l])
		{
			Text = CvarText(s_Bots[l], "");
			if (Text.empty())
				Text = CfgValue(GD_BOTSCFG, s_Bots[l]);
		}
		s_Loadout[l] = ParseLoadout(Text, &s_Mags[l]);
		if (s_Loadout[l].empty())
			s_Loadout[l] = ParseLoadout(s_Default[l], &s_Mags[l]);
		// the melee weapon after the guns, when the loadout has none and room for it
		const gdweapon_t *pMelee = WeaponOf((int)CvarNum(s_Melee.name, 25));
		bool HasMelee = false;
		for (size_t i = 0; i < s_Loadout[l].size(); i++)
			HasMelee = HasMelee || WeaponOf(s_Loadout[l][i])->Hands == 0;
		if (pMelee && pMelee->Hands == 0 && !HasMelee && s_Loadout[l].size() < GD_GUNS)
		{
			s_Loadout[l].push_back(pMelee->Id);
			s_Mags[l].push_back(0);
		}
		for (size_t i = 0; i < s_Loadout[l].size(); i++)
		{
			const gdweapon_t *pW = WeaponOf(s_Loadout[l][i]);
			if (FileThere(pW->Model))
				PRECACHE_MODEL((char *)pW->Model);
			if (*pW->Sound)
				PRECACHE_SOUND((char *)pW->Sound);
		}
	}
}

// Its weapons knocked away and lying there, until taken (TS hides a ground weapon that was taken, to bring it back later) or GD_DROP_LIFE
struct gddropped_t
{
	edict_t *pEdict;
	int Serial;
	float Until;
};
static std::vector<gddropped_t> s_Dropped;

static void DroppedThink()
{
	for (size_t i = 0; i < s_Dropped.size(); i++)
	{
		gddropped_t &D = s_Dropped[i];
		bool Here = D.pEdict && !D.pEdict->free && D.pEdict->serialnumber == D.Serial;
		if (Here && gpGlobals->time < D.Until && !FBitSet(D.pEdict->v.effects, EF_NODRAW))
			continue;
		if (Here)
			SetBits(D.pEdict->v.flags, FL_KILLME);
		s_Dropped.erase(s_Dropped.begin() + i);
		i--;
	}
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
	for (size_t i = 0; i < s_PostModels.size(); i++)
		if (!stricmp(s_PostModels[i].c_str(), Model.c_str()))
			return true;
	return false;
}

// Strategy: a soldier's model another plugin precached as the map loaded (the class models of sides 3 and 4, st_faction3 / 4: ts_strategy has
// them before a soldier is made). Asked of the engine once a map for each name, as it logs every name it has not.
static std::map<std::string, bool> s_EngineHas;
static bool EngineHas(const std::string &Model)
{
	if (Model.empty() || !MSHost_Strategy() || !MSHost_MapStarted())
		return false;
	auto it = s_EngineHas.find(Model);
	if (it == s_EngineHas.end())
		it = s_EngineHas.insert(std::make_pair(Model, MODEL_INDEX(Model.c_str()) > 0)).first;
	return it->second;
}

// The model a soldier of the side wears: the one asked for when it was precached, else one of the side's list, else of any
static std::string PickModel(int Side, const std::string &Model)
{
	if (Precached(Model) || EngineHas(Model))
		return Model;
	int List = Side == GD_SIDE_NEUTRAL ? 2 : MSGuard_SideList(Side); // a post of no faction: the Proletarians' list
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

// A foe of Apollo RP's list that can be fought now: a living player or bot in play and not cloaked (cloaksight.cpp), or a living monster of ours
static CBaseEntity *Foe(int idx)
{
	if (idx < 1 || idx >= gpGlobals->maxEntities)
		return NULL;
	edict_t *pEdict = INDEXENT(idx);
	if (!pEdict || pEdict->free || pEdict->v.health <= 0 || pEdict->v.deadflag != DEAD_NO || MSHost_OutOfPlay(&pEdict->v) || MSHost_Cloaked(&pEdict->v))
		return NULL;
	CBaseEntity *pEnt = MSHost_Entity(idx);
	return pEnt && pEnt->IsAlive() ? pEnt : NULL;
}

static Vector EyesOf(CBaseEntity *pEnt)
{
	return pEnt->IsPlayer() ? pEnt->pev->origin + pEnt->pev->view_ofs : pEnt->pev->origin + Vector(0, 0, (pEnt->pev->mins.z + pEnt->pev->maxs.z) / 2);
}

// h9_ai_sight (h9_weather.sma): how far a player can make out a man through the haze right now, 0 no limit or no such plugin
static float HazeSight() { return CvarNum("h9_ai_sight", 0); }

// STRATEGY: the vehicles' smoke clouds that hang now, looked for four times a second: bit 32 of an h9_veh_*'s vuser2.y while it is in its smoke
#define GD_CLOUDS 16
static Vector s_Clouds[GD_CLOUDS];
static int s_nClouds;
static float s_NextClouds;
static bool Smoked(const Vector &From, const Vector &To)
{
	if (!MSHost_Strategy())
		return false;
	if (gpGlobals->time >= s_NextClouds || s_NextClouds > gpGlobals->time + 1)
	{
		static const char *s_Classes[] = {"h9_veh_tank", "h9_veh_apc", "h9_veh_truck", "h9_veh_buggy", "h9_veh_arty"};
		s_NextClouds = gpGlobals->time + 0.25f;
		s_nClouds = 0;
		for (int c = 0; c < 5; c++)
			for (edict_t *p = FIND_ENTITY_BY_CLASSNAME(NULL, s_Classes[c]); !FNullEnt(p) && s_nClouds < GD_CLOUDS; p = FIND_ENTITY_BY_CLASSNAME(p, s_Classes[c]))
				if (((int)p->v.vuser2.y & 32) && p->v.iuser3 != 1) // iuser3 1: a wreck
					s_Clouds[s_nClouds++] = p->v.origin + Vector(0, 0, 50);
	}
	for (int i = 0; i < s_nClouds; i++)
		if (MSGuard_ThroughCloud((const float *)&From, (const float *)&To, (const float *)&s_Clouds[i]))
			return true;
	return false;
}

static bool Sees(const Vector &From, const Vector &To, edict_t *pIgnore)
{
	if (MSGuard_InHaze(HazeSight(), (To - From).Length()) || Smoked(From, To))
		return false;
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

// FOOTING (above). Water, slime or lava at the point
static bool Wade(const Vector &At)
{
	int Contents = POINT_CONTENTS(At);
	return Contents == CONTENTS_WATER || Contents == CONTENTS_SLIME || Contents == CONTENTS_LAVA;
}

// A body standing there (a standing player's origin) would be in water deeper than GD_WADE: civilians.cpp's spots too
bool MSGuards_Wet(const Vector &At) { return Wade(At - Vector(0, 0, GD_MID - GD_WADE)); }

// msmonsterserver.cpp's question before a step: false, the body does not go there
static bool Footing(CMSMonster *pMonster, const Vector &To)
{
	if (!pMonster->pev->noise1)
		return true;
	const char *pszMark = STRING(pMonster->pev->noise1);
	if (strcmp(pszMark, GD_MARK) && strcmp(pszMark, "ms_civ"))
		return true;
	if (CvarNum("arp_h9_npc_footing", 0) == 0)
		return true;
	float Feet = pMonster->pev->mins.z;
	if (Wade(pMonster->pev->origin + Vector(0, 0, Feet + GD_WADE)))
		return true; // in the water already: any step, so that it gets out
	if (Wade(To + Vector(0, 0, Feet + GD_WADE)))
		return false;
	TraceResult tr;
	UTIL_TraceLine(To, To + Vector(0, 0, Feet - GD_DROP), ignore_monsters, pMonster->edict(), &tr);
	if (tr.flFraction >= 1.0f)
		return false;
	return !Wade(tr.vecEndPos + Vector(0, 0, GD_WADE));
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

static float Damage(const soldier_t &S); // below, with the guards' damage

// Whether a weapon's model is in the game: its file is read once a map. Asked for every soldier at every step (Arm), it was read from the
// disk ten times a second for each of them
static signed char s_GunFile[ARRAYSIZE(s_Weapons)]; // 0 not asked yet on this map, 1 there, -1 not
static bool GunThere(const gdweapon_t *pW)
{
	signed char &There = s_GunFile[pW - s_Weapons];
	if (!There)
		There = FileThere(pW->Model) ? 1 : -1;
	return There > 0;
}

// Its side's loadout once, behind its post's own gun (POST GUNS); then whenever the weapon in its hands changes, its script is told
// how to fire it and how to stand
static void Equip(soldier_t &S, CMSMonster *pBody)
{
	if (!S.GunsSet)
	{
		S.GunsSet = true;
		const std::vector<int> &L = s_Loadout[LoadoutOf(S.Side)], &Mags = s_Mags[LoadoutOf(S.Side)];
		S.nGuns = 0;
		int Own = S.Post >= 1 && S.Post <= GD_POSTS && s_Posts[S.Post].Used ? s_Posts[S.Post].Gun : 0;
		if (const gdweapon_t *pO = WeaponOf(Own))
		{
			S.Ammo[S.nGuns] = pO->Hands == 0 ? -1 : pO->Clip * 4;
			S.Guns[S.nGuns++] = Own;
		}
		for (size_t i = 0; i < L.size() && S.nGuns < GD_GUNS; i++)
		{
			if (L[i] == Own)
				continue;
			const gdweapon_t *pL = WeaponOf(L[i]);
			S.Ammo[S.nGuns] = pL->Hands == 0 ? -1 : pL->Clip * (1 + (i < Mags.size() ? Mags[i] : 3));
			S.Guns[S.nGuns++] = L[i];
		}
		S.Gun = S.nGuns ? 0 : -1;
	}
	const gdweapon_t *pW = S.Gun >= 0 && S.Gun < S.nGuns ? WeaponOf(S.Guns[S.Gun]) : NULL;
	int Id = pW ? pW->Id : 0;
	if (Id == S.GunShown)
		return;
	S.GunShown = Id;
	if (!pW || pW->Hands == 0)
	{
		// its fists, or a blade: the script closes in and strikes; then how (the event sets the fists first)
		pBody->m_IdleAnim = !pW ? "combat_idle" : pW->Id == 34 ? "katana_idle" : "knife_idle";
		pBody->CallScriptEvent("h9_unarmed");
		pBody->SetScriptVar("H9_MELEE_KIND", pW ? 2 : 1);
		pBody->SetScriptVar("H9_MELEE_ANIM", !pW ? "punchright" : pW->Id == 34 ? "katana1" : "knife1");
		pBody->SetScriptVar("H9_MELEE_DMG", pW ? Damage(S) : GD_PUNCH);
		pBody->SetScriptVar("ANIM_IDLE", pBody->m_IdleAnim.c_str());
		return;
	}
	static const char *s_Idle[4] = {"", "idle_onehanded", "idle_twohanded", "idle_akimbo"};
	static const char *s_Aim[4] = {"", "aim_onehanded", "aim_twohanded", "aim_akimbo"};
	static const char *s_Shoot[4] = {"", "shoot_onehanded", "shoot_twohanded", "shoot_akimbo_left"};
	int h = pW->Hands >= 1 && pW->Hands <= 3 ? pW->Hands : 2;
	pBody->m_IdleAnim = s_Idle[h];
	pBody->SetScriptVar("H9_GUN_SOUND", pW->Sound);
	pBody->SetScriptVar("H9_GUN_ROUNDS", pW->Rounds);
	pBody->SetScriptVar("H9_GUN_FLASH", pW->Id >= 54 ? 1 : 0); // Strategy's own guns: each round is told (Cmd_Round), and the client draws their flash
	pBody->SetScriptVar("H9_GUN_IDLE", s_Idle[h]);
	pBody->SetScriptVar("H9_GUN_AIM", s_Aim[h]);
	pBody->SetScriptVar("H9_GUN_SHOOT", s_Shoot[h]);
	pBody->CallScriptEvent("h9_armed");
}

// The weapon in its hands out of its loadout (knocked away, or out of rounds): the next one in its hands, or its fists
static void Holster(soldier_t &S)
{
	if (S.Gun < 0 || S.Gun >= S.nGuns)
		return;
	for (int i = S.Gun; i + 1 < S.nGuns; i++)
	{
		S.Guns[i] = S.Guns[i + 1];
		S.Ammo[i] = S.Ammo[i + 1];
	}
	S.nGuns--;
	S.Gun = S.nGuns > 0 ? 0 : -1;
}

// Its weapon knocked out of its hands: on the ground for whoever takes it (a ground weapon of TS's, once), and the next of its loadout
// in its hands, or its bare hands
static void KnockGun(soldier_t &S, CMSMonster *pBody)
{
	if (S.Gun < 0 || S.Gun >= S.nGuns)
		return;
	int Id = S.Guns[S.Gun];
	edict_t *pGround = CREATE_NAMED_ENTITY(ALLOC_STRING("ts_groundweapon"));
	if (!FNullEnt(pGround) && pGround->pvPrivateData)
	{
		KeyValueData kvd;
		kvd.szClassName = (char *)"ts_groundweapon";
		kvd.szKeyName = (char *)"tsweaponid";
		kvd.szValue = (char *)UTIL_VarArgs("%d", Id);
		kvd.fHandled = FALSE;
		gpGamedllFuncs->dllapi_table->pfnKeyValue(pGround, &kvd);
		pGround->v.origin = pBody->pev->origin + Vector(0, 0, 8);
		gpGamedllFuncs->dllapi_table->pfnSpawn(pGround);
		pGround->v.velocity = Vector(RANDOM_FLOAT(-90, 90), RANDOM_FLOAT(-90, 90), 160);
		gddropped_t D = {pGround, pGround->serialnumber, gpGlobals->time + GD_DROP_LIFE};
		s_Dropped.push_back(D);
	}
	Holster(S);
	EMIT_SOUND_DYN2(pBody->edict(), CHAN_ITEM, "items/9mmclip1.wav", 1.0f, ATTN_NORM, 0, PITCH_NORM);
	ALERT(at_console, "msscript: soldier #%d is disarmed of TS weapon %d: %s\n", pBody->entindex(), Id, S.Gun >= 0 ? "it takes the next" : "its bare hands");
}

// A player's blow: his bare hands or a blade from near enough knocks its weapon away now and then, as a melee blow disarms a player
static void MeleeKnock(soldier_t &S, CMSMonster *pBody, edict_t *pWho)
{
	if (S.Gun < 0)
		return;
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	int Weapon = pReTS && pReTS->version >= 7 && pReTS->GetActiveWeapon ? pReTS->GetActiveWeapon(pWho) : -1;
	bool Melee = Weapon == 0 || Weapon == 25 || Weapon == 34 || Weapon == 35; // kung fu, the knife, the katana, the seal knife
	if (!Melee || (pWho->v.origin - pBody->pev->origin).Length() > GD_DISARM_REACH)
		return;
	if (RANDOM_FLOAT(0, 100) >= CVAR_GET_FLOAT(s_Disarm.name))
		return;
	KnockGun(S, pBody);
}

// The gun in its hand: an entity that follows the body (the client fits the p_ model's bones to the player model's); and its look ahead
static void Arm(soldier_t &S, CMSMonster *pBody)
{
	// a TS player model aims its upper body by the first blend (0 is straight down): it looks ahead
	pBody->pev->blending[0] = 128;
	Equip(S, pBody);
	const gdweapon_t *pW = S.Gun >= 0 && S.Gun < S.nGuns ? WeaponOf(S.Guns[S.Gun]) : NULL;
	std::string Model = pW ? pW->Model : "";
	if (pW && !GunThere(pW))
		Model = s_Gun; // a model the map could not load: the gun of arp_h9_guard_gun
	bool Want = !Model.empty() && CvarNum("arp_h9_guard_gunmodel", 1) != 0;
	edict_t *pGun = GunOf(S);
	if (!Want || (pGun && (pGun->v.aiment != pBody->edict() || S.GunModel != Model)))
		Disarm(S);
	if (!Want || GunOf(S))
		return;
	pGun = CREATE_NAMED_ENTITY(ALLOC_STRING("info_target"));
	if (FNullEnt(pGun))
		return;
	SET_MODEL(pGun, STRING(ALLOC_STRING(Model.c_str())));
	S.GunModel = Model;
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

// The body wears its side's model, raised as a player model's origin asks (salesmen.cpp, Dress), and its post's name or its side's
static void Dress(soldier_t &S, CMSMonster *pBody)
{
	SET_MODEL(pBody->edict(), S.Wears.c_str());
	UTIL_SetSize(pBody->pev, Vector(-16, -16, -GD_MID), Vector(16, 16, GD_MID));
	pBody->pev->team = S.Side;
	// its name and its most health for Apollo RP's look-at plaque (ARP_Core H9_PlaqueSoldier); one string a side, or a post (POST NAMES), for the map
	post_t *pPost = S.Post >= 1 && S.Post <= GD_POSTS && !s_Posts[S.Post].Name.empty() ? &s_Posts[S.Post] : NULL;
	if (pPost)
	{
		if (!pPost->NameStr)
			pPost->NameStr = ALLOC_STRING(pPost->Name.c_str());
		pBody->m_DisplayName = pPost->Name.c_str();
		pBody->pev->netname = pPost->NameStr;
	}
	else
	{
		pBody->m_DisplayName = SideName(S.Side);
		int k = S.Side >= 1 && S.Side <= 3 ? S.Side : S.Side == GD_SIDE_NEUTRAL ? 4 : 0;
		if (!s_Names[k])
			s_Names[k] = ALLOC_STRING(SideName(S.Side));
		pBody->pev->netname = s_Names[k];
	}
	float Most = max((float)pBody->MaxHP(), pBody->pev->health);
	if (pBody->pev->max_health < Most)
		pBody->pev->max_health = Most;
}

static float Damage() { return max(CvarNum("arp_h9_guard_damage", 14), 0.0f); }

// A round of the weapon in its hands: arp_h9_guard_damage is the AK-47's, the others by TS's damage against it
static float Damage(const soldier_t &S)
{
	const gdweapon_t *pW = S.Gun >= 0 && S.Gun < S.nGuns ? WeaponOf(S.Guns[S.Gun]) : NULL;
	return pW ? Damage() * pW->Damage / 36.0f : Damage();
}

void MSBeam_Arrive(CBaseEntity *pEnt); // charwindow.cpp: the transporter's light as an NPC arrives
// ZONE SOLDIERS of a Strategy map: the posts of side 99 that ts_strategy.amxx puts at its neutral zones (docs/STRATEGY.txt 12.5).
#define GD_ZONE_CLEAR 1500.0f // a killed one does not come back while anybody of either team is this near its place
#define GD_ZONE_EYES 3000.0f  // or sees the place from this near
#define GD_ZONE_ASIDE 320.0f  // its place is not free: it stands up to this far beside it
static bool OfZone(const soldier_t &S) { return S.Post && S.Side == GD_SIDE_NEUTRAL && MSHost_Strategy(); }

// Such a post is near: the roaming mutants do not come into being there (lurkers.cpp)
bool MSGuards_ZoneNear(const Vector &At, float Dist)
{
	if (!MSHost_Strategy())
		return false;
	for (int n = 1; n <= GD_POSTS; n++)
		if (s_Posts[n].Used && s_Posts[n].Side == GD_SIDE_NEUTRAL && (s_Posts[n].At - At).Length() < Dist)
			return true;
	return false;
}

// Anybody of either team, a player, a bot or a side's soldier, is near the place or sees it
static bool ZoneWatched(const Vector &At, float &Near) // Near: how far off the nearest who is within the first distance
{
	Near = 0;
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		edict_t *pPlayer = LivePlayer(i);
		if (!pPlayer)
			continue;
		float Dist = (pPlayer->v.origin - At).Length();
		if (Dist < GD_ZONE_CLEAR)
			Near = Near > 0 ? min(Near, Dist) : max(Dist, 1.0f);
		TraceResult tr;
		if (Dist < GD_ZONE_CLEAR || Dist >= GD_ZONE_EYES)
			continue;
		UTIL_TraceLine(pPlayer->v.origin + pPlayer->v.view_ofs, At, ignore_monsters, pPlayer, &tr);
		if (tr.flFraction >= 1.0f)
			return true;
	}
	for (size_t i = 0; i < s_Free.size(); i++)
		if (CMSMonster *pBody = BodyOf(s_Free[i]))
		{
			float Dist = (pBody->pev->origin - At).Length();
			if (Dist < GD_ZONE_CLEAR)
				Near = Near > 0 ? min(Near, Dist) : max(Dist, 1.0f);
		}
	return Near > 0;
}

// Free ground beside a place that is not free (a rock, a building, another of the post): level enough, dry, not shut in, the nearest
// first, and first of all one in sight of the post
static bool RoomBeside(const Vector &Place, const Vector &Post, Vector &Out)
{
	for (int Pass = 0; Pass < 2; Pass++)
		for (float Off = 40; Off <= GD_ZONE_ASIDE; Off += 40)
			for (int k = 0; k < 12; k++)
			{
				float Turn = k * (float)M_PI / 6;
				Vector Top = Place + Vector(cos(Turn) * Off, sin(Turn) * Off, 72);
				TraceResult tr;
				UTIL_TraceHull(Top, Top - Vector(0, 0, 264), ignore_monsters, human_hull, NULL, &tr);
				if (tr.fStartSolid || tr.fAllSolid || tr.flFraction >= 1.0f || tr.vecPlaneNormal.z < 0.7f)
					continue;
				Vector At = tr.vecEndPos + Vector(0, 0, 1);
				if (!Free(At, NULL) || MSGuards_Wet(At))
					continue;
				if (!Pass)
				{
					UTIL_TraceLine(At + Vector(0, 0, 28), Post + Vector(0, 0, 60), ignore_monsters, NULL, &tr);
					if (tr.flFraction < 1.0f)
						continue;
				}
				int Open = 0;
				for (int w = 0; w < 8; w++)
				{
					float Way = w * (float)M_PI / 4;
					UTIL_TraceHull(At + Vector(0, 0, 18), At + Vector(cos(Way) * 96, sin(Way) * 96, 18), ignore_monsters, human_hull, NULL, &tr);
					Open += tr.flFraction >= 1.0f && !tr.fStartSolid;
				}
				if (Open < 4)
					continue;
				Out = At;
				return true;
			}
	return false;
}

// Whose blow killed it, in a word or two for Strategy's log
static int KillerOf(entvars_t *pevAttacker);
static std::string BlowOf(entvars_t *pevAttacker)
{
	if (!pevAttacker)
		return "nobody";
	edict_t *pBy = ENT(pevAttacker);
	if (int Killer = KillerOf(pevAttacker))
		pBy = INDEXENT(Killer);
	CBaseEntity *pEnt = CBaseEntity::Instance(pBy);
	CMSMonster *pMonster = pEnt && pEnt->IsMSMonster() && !pEnt->IsPlayer() ? (CMSMonster *)pEnt : NULL;
	std::string Name = FBitSet(pBy->v.flags, FL_CLIENT) ? STRING(pBy->v.netname) : pMonster ? pMonster->DisplayName() : STRING(pBy->v.classname);
	for (size_t i = 0; i < Name.size(); i++)
		if (Name[i] == '"' || Name[i] == ';' || (unsigned char)Name[i] < 32)
			Name[i] = '_';
	return Name.empty() ? "nobody" : Name;
}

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
	pBody->SetScriptVar("H9_GUN_DMG", Damage(S));
	S.Body = pBody;
	S.Health = pBody->pev->health;
	S.State = S.Post ? GD_GUARDING : GD_HUNTING;
	S.NextAim = gpGlobals->time + GD_WAKE + (MSHost_Strategy() ? RANDOM_FLOAT(0, GD_AIM) : 0); // STRATEGY: each looks at its own moment
	S.Since = S.Company = S.BestAt = S.LastSaw = gpGlobals->time;
	S.Best = S.BestWalk = 1e9f;
	S.Away = 0;
	S.Target = 0;
	S.Woke = S.Fresh = S.Returning = S.Held = false;
	S.nPath = S.AtPath = 0;
	memset(S.HurtAt, 0, sizeof(S.HurtAt));
	memset(S.StruckAt, 0, sizeof(S.StruckAt));
	S.GunsSet = false; // its loadout whole again, after a death
	S.GunShown = -1;
	Arm(S, pBody);
	MSBeam_Arrive(pBody);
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
	S.NextLook = 0;
	S.nGuns = 0;
	S.Gun = -1;
	S.GunsSet = false;
	S.GunShown = -1;
	S.Target = 0;
	S.Woke = S.Returning = S.Ended = S.Remove = S.Held = false;
	S.Fresh = true;
	S.Leader = 0;
	S.LeaderSaw = 0;
	S.Staying = S.HoldFire = S.Defending = false;
	S.HoldBy = 0;
	S.HoldByHealth = 0;
	S.nPath = S.AtPath = 0;
	S.Town = "";
	S.BoxMin = S.BoxMax = S.Goal = g_vecZero;
	S.HasGoal = S.RoamOff = false;
	S.GoalSince = S.GoalBest = S.StayUntil = 0;
	S.Stucks = 0;
	S.Ordered = 0; // FA_ORDER_NONE
	S.OrderAt = g_vecZero;
	S.Leash = 0;
	S.Arrived = false;
	S.NextWay = 0;
	S.NextJam = S.Aside = 0;
	S.JamAt = S.AsideAt = g_vecZero;
	S.Parked = 0;
	S.ParkDies = false;
	S.ParkSolid = S.ParkMove = 0;
	S.ParkTake = 0;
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
		Remove(s_Men[i], !s_Men[i].Remove);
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
		if (OfZone(S))
			SERVER_COMMAND(UTIL_VarArgs("st_neutral_killed %d %.0f %.0f %.0f \"%s\"\n", S.Post, At.x, At.y, At.z, BlowOf(pevAttacker).c_str()));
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
	MeleeKnock(S, pBody, pWho);
	if (!MSGuard_MayTell(Time, S.HurtAt[idx], GD_TELL))
		return;
	S.HurtAt[idx] = Time;
	SERVER_COMMAND(UTIL_VarArgs("arp_h9_guard_hurt %d %d\n", S.Side, idx));
}

// A soldier's look for its foes (MSGuard_PickNear): the foes listed, and its eyes
struct gdlook_t
{
	CMSMonster *pBody;
	CBaseEntity *pFoe[GD_FOES];
};
static bool LookAt(int i, void *pCtx)
{
	gdlook_t *pL = (gdlook_t *)pCtx;
	return Sees(pL->pBody->pev->origin + Vector(0, 0, 28), EyesOf(pL->pFoe[i]), pL->pBody->edict());
}

// Which foe it takes (MSGuard_Pick, its traces taken only where they decide), and when it last saw the one it has
static int PickFoe(soldier_t &S, gdlook_t &L, msguardfoe_t *pFoes, int m, float Range, float Chase, bool Returning)
{
	float Time = gpGlobals->time;
	int Pick = MSGuard_PickNear(pFoes, m, S.Target, Time - S.LastSaw, Range, Chase, Returning, LookAt, &L, MSHost_Strategy() ? GD_LOOKS_ST : 0);
	for (int i = 0; i < m; i++)
		if (pFoes[i].Index == S.Target && pFoes[i].Visible)
			S.LastSaw = Time;
	return Pick;
}

// STRATEGY: whether it looks for its foes now; at most GD_AIMS_FRAME soldiers in a frame, the others in the next
static bool AimNow(soldier_t &S, float Time)
{
	if (Time < S.NextAim)
		return false;
	if (MSHost_Strategy() && s_AimsLeft <= 0)
		return false;
	s_AimsLeft--;
	S.NextAim = Time + GD_AIM;
	return true;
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

// STRATEGY: how well it shoots at its foe from now on: H9_SHOT_HOLD (it has not brought its gun up yet) and H9_SHOT_PCT, both read by
// soldier.script for a person only
#define GD_AIM_LOST 3.0f // seconds out of sight after which it has to find its aim again
static void Steady(soldier_t &S, CMSMonster *pBody)
{
	// haze, on every map and whatever it fights (its script takes up whoever hurt it by itself): it walks on, and holds its fire until it sees
	// something (H9_SHOT_HAZE). Near the limit fewer of its rounds hit
	float Sight = HazeSight(), Blur = 1;
	if (Sight > 0 || S.Hazy || s_nClouds > 0)
	{
		CBaseEntity *pNow = Fighting(pBody) ? pBody->RetrieveEntity(pBody->GetFirstScriptVar("NPCATK_TARGET")) : NULL;
		float Dist = pNow ? (pNow->pev->origin - pBody->pev->origin).Length() : 0;
		Blur = MSGuard_HazeBlur(Sight, Dist);
		pBody->SetScriptVar("H9_SHOT_HAZE", MSGuard_InHaze(Sight, Dist) || (pNow && Smoked(pBody->pev->origin + Vector(0, 0, 28), EyesOf(pNow))) ? 1 : 0);
		pBody->SetScriptVar("H9_SHOT_BLUR", Blur);
		S.Hazy = Sight > 0 || s_nClouds > 0; // once more when it has cleared
	}
	if (!MSHost_Strategy())
		return;
	float Time = gpGlobals->time;
	edict_t *pFoe = S.Target ? LivePlayer(S.Target) : NULL;
	if (!pFoe)
	{
		S.AimAt = 0;
		return;
	}
	msguardaim_t A = AimSkill();
	bool InSight = S.LastSaw >= Time - 0.01f;
	if (S.AimAt != S.Target || (InSight && Time - S.AimSeen > GD_AIM_LOST))
	{
		if (!InSight)
		{
			pBody->SetScriptVar("H9_SHOT_HOLD", A.ReactMax > 0 ? 1 : 0);
			return; // it knows of a foe that it does not see
		}
		S.AimAt = S.Target;
		S.AimSince = Time;
		S.AimReady = Time + RANDOM_FLOAT(A.ReactMin, A.ReactMax) * Blur;
	}
	if (InSight)
		S.AimSeen = Time;
	int Before = 0;
	if (A.Crowd > 0)
		for (size_t i = 0; i < s_Men.size() + s_Free.size(); i++)
		{
			const soldier_t &O = i < s_Men.size() ? s_Men[i] : s_Free[i - s_Men.size()];
			if (&O == &S)
				break;
			Before += O.AimAt == S.AimAt && Time - O.AimSeen < 2.0f;
		}
	bool Ground = (pFoe->v.flags & FL_ONGROUND) != 0, Low = (pFoe->v.flags & FL_DUCKING) != 0;
	float Speed = pFoe->v.velocity.Length2D();
	bool Air = !Ground || (Low && Speed > 250); // a jump, a dive, a slide
	pBody->SetScriptVar("H9_SHOT_HOLD", Time < S.AimReady ? 1 : 0);
	pBody->SetScriptVar("H9_SHOT_PCT", MSGuard_AimPercent(A, (pFoe->v.origin - pBody->pev->origin).Length(), Speed, Air, Low, Time - S.AimSince, Before));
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
	gdlook_t L;
	L.pBody = pBody;
	int m = 0;
	for (int i = 0; i < n; i++)
		if (CBaseEntity *pFoe = Foe(Ids[i]))
			if ((pFoe->pev->origin - pBody->pev->origin).Length() <= Range * 1.5f)
			{
				msguardfoe_t &F = Foes[m];
				F.Index = Ids[i];
				F.Dist = (pFoe->pev->origin - pBody->pev->origin).Length();
				F.FromPost = (pFoe->pev->origin - S.Home).Length();
				F.Visible = false;
				L.pFoe[m++] = pFoe;
			}
	Aim(S, pBody, PickFoe(S, L, Foes, m, Range, Chase, S.Returning));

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
	// cloaked, he is lost to them: they drop him and stand where they are until he is seen again (cloaksight.cpp)
	if (MSHost_Cloaked(&pHunted->v))
	{
		if (S.Target == S.Hunted || Fighting(pBody))
			Drop(S, pBody, "cloaked");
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
		if (Time < S.Until)
			return;
		if (!Free(S.Home, NULL))
		{
			if (!OfZone(S) || Time < S.NextLook)
				return;
			S.NextLook = Time + GD_LOOK_SEEN;
			Vector At;
			if (!RoomBeside(S.Home, s_Posts[S.Post].At, At))
				return;
			S.Home = At;
			S.NextLook = 0;
		}
		if (!S.Fresh)
		{
			if (Time < S.NextLook)
				return;
			S.NextLook = Time + GD_LOOK_SEEN;
			if (Seen(S.Home))
				return;
			float Near;
			if (OfZone(S) && ZoneWatched(S.Home, Near))
			{
				if (!S.Held) // told once a death: the log counts how often this holds one back
					SERVER_COMMAND(UTIL_VarArgs("st_neutral_held %d %.0f\n", S.Post, Near));
				S.Held = true;
				return;
			}
		}
		if (!Spawn(S, S.Home, S.Yaw))
			S.Until = Time + 60.0f;
		return;
	}
	Arm(S, pBody);
	Hurt(S, pBody);
	if (S.State == GD_LEAVING)
	{
		if (Time >= S.Until)
			Remove(S, !S.Ended);
		else if (Time >= S.NextLook)
		{
			S.NextLook = Time + GD_LOOK_SEEN;
			if (!Seen(pBody->pev->origin))
				Remove(S, !S.Ended);
		}
		return;
	}
	if (!AimNow(S, Time))
		return;
	pBody->SetScriptVar("H9_GUN_DMG", Damage(S));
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
	Steady(S, pBody);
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
	s_AimsLeft = GD_AIMS_FRAME; // STRATEGY: the looks of this frame
	DroppedThink(); // the weapons knocked away
	LearnWars();	// SOLDIERS AT WAR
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
//   disengage  it fights nobody, monsters neither (its script's H9_HOLDFIRE), until engage; it still follows or stays.
//              With arp_h9_factionai_defend 1 it fights back: a foe of its side (arp_h9_guard_foes) who hurt it, or hurt the
//              player who gave this order, in the last GD_STRUCK seconds, is fought as an engaged soldier would; then it
//              holds its fire again
//   engage     it fights again
// And the orders of a commander (Strategy's st_units; docs/STRATEGY.txt, 14.3), each to a point, a standing player's origin:
//   msscript_soldier_order <soldier> move <x> <y> <z> [leash]     it goes there along the net of points (MSLurk_LongPath: the
//              whole map on a Strategy map, else MSLURK_WALK), running while it is far; on its way it takes as its foe only a
//              player who hurt it in the last GD_STRUCK seconds (what its own AI sees, a mutant or a soldier at war, it still
//              fights, and walks on after). There (within FA_ARRIVE) it holds the point, as defend does
//   msscript_soldier_order <soldier> attack <x> <y> <z> [leash]   it goes there and fights every foe it meets on the way (the
//              attack-move; a zone: its middle, and its radius for the leash), then holds the point
//   msscript_soldier_order <soldier> defend <x> <y> <z> [leash]   it goes to the point and holds it: it takes only foes within
//              the leash of the point, gives a fight up farther from it than that, and walks back
//   leash: how far from the point it chases while it holds it, default FA_LEASH (600, Strategy's st_ai_leash). follow, stay and free
//   end such an order; disengage and engage leave it. The order is done when the soldier stands within FA_ARRIVE of its point
//   (the plugin sees that by its origin); a soldier off the net, or with no way, walks straight. A way of more than GD_PATH
//   points is walked a stretch at a time. Board and unload: SEATS, below (item 72).
// A long way is the net's walks to its point, worked out once (a few milliseconds on a net of 16,384 points) and kept for the
// next soldiers sent there (lurkers.cpp: four points kept, one new one worked out in a frame at the most).
static cvar_t s_Alive = {"msscript_soldiers_alive", "", 0};
static cvar_t s_PatrolsAlive = {"msscript_patrols_alive", "", 0}; // PATROLS (above)
static float s_NextFree, s_NextLook, s_NextAlive;

static bool FactionOn()
{
	return MSHost_MapStarted() && s_Ready && (MSHost_Strategy() || CvarNum("arp_h9_factionai", 1) != 0);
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
	pBody->SetScriptVar("H9_GUN_DMG", Damage(S));
	S.Body = pBody;
	S.Health = pBody->pev->health;
	S.State = GD_GUARDING;
	S.Home = At;
	S.NextAim = gpGlobals->time + GD_WAKE + (MSHost_Strategy() ? RANDOM_FLOAT(0, GD_AIM) : 0); // STRATEGY: each looks at its own moment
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
		S.Ordered = FA_ORDER_NONE;
		pBody->SetScriptVar("H9_HOLD", "0");
		pBody->SetScriptVar("NPC_NO_MOVE", "0");
		Roam(pBody, false);
	}
	else if (!stricmp(pszOrder, "stay"))
	{
		S.Leader = 0;
		S.Staying = true;
		S.Ordered = FA_ORDER_NONE;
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
		Roam(pBody, S.Town.empty()); // a patrol soldier goes back to its rounds (PatrolStep)
		S.HasGoal = false;
		S.Ordered = FA_ORDER_NONE;
	}
	else if (!stricmp(pszOrder, "disengage"))
	{
		edict_t *pBy = LivePlayer(Player);
		S.HoldFire = true;
		S.Defending = false;
		S.HoldBy = pBy ? Player : 0;
		S.HoldByHealth = pBy ? pBy->v.health : 0;
		pBody->SetScriptVar("H9_HOLDFIRE", "1");
		Drop(S, pBody, "h9_disengage");
	}
	else if (!stricmp(pszOrder, "engage"))
	{
		S.HoldFire = S.Defending = false;
		S.HoldBy = 0;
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

// PATROLS (above). A way to its spot along the net, where the map has one; else none and it walks straight
bool MSCivilians_SpotIn(const Vector &Min, const Vector &Max, const Vector &From, float Near, float Far, Vector &To); // civilians.cpp

static void PatrolWay(soldier_t &S, CMSMonster *pBody)
{
	S.nPath = S.AtPath = 0;
	if (MSLurk_Points())
	{
		float Way = 1e9f;
		S.nPath = MSLurk_Path(pBody->pev->origin, S.Goal, S.Path, GD_PATH, Way);
	}
}

// Its rounds, while it has no fight, no leader and no order to stay
static void PatrolStep(soldier_t &S, CMSMonster *pBody)
{
	float Time = gpGlobals->time;
	if (!S.RoamOff)
	{
		Roam(pBody, false);
		S.RoamOff = true;
	}
	Vector Here = pBody->pev->origin;
	if (S.HasGoal && (Here - S.Goal).Length() < GD_HOME)
	{
		S.HasGoal = false;
		S.Stucks = 0;
		S.StayUntil = Time + RANDOM_FLOAT(PA_STAY_MIN, PA_STAY_MAX);
		Halt(pBody);
	}
	if (!S.HasGoal)
	{
		if (Time < S.StayUntil || !MSCivilians_SpotIn(S.BoxMin, S.BoxMax, Here, PA_NEAR, PA_FAR, S.Goal))
			return;
		S.HasGoal = true;
		S.GoalSince = Time;
		S.GoalBest = (Here - S.Goal).Length();
		PatrolWay(S, pBody);
	}
	float Far = (Here - S.Goal).Length();
	if (Far < S.GoalBest - 16.0f)
	{
		S.GoalBest = Far;
		S.GoalSince = Time;
	}
	else if (Time - S.GoalSince > PA_STUCK)
	{
		// no headway: another spot; after PA_LOST of them, put at one of its town where nobody sees it
		S.HasGoal = false;
		Vector At;
		if (++S.Stucks >= PA_LOST && !Seen(Here) && MSCivilians_SpotIn(S.BoxMin, S.BoxMax, Here, 0, 1e9f, At) && Free(At, pBody->edict()) && !Seen(At))
		{
			Halt(pBody);
			UTIL_SetOrigin(pBody->pev, At);
			S.Stucks = 0;
		}
		return;
	}
	Vector Next = MSLurk_WayPoint(Here, S.Goal, S.Path, S.nPath, S.AtPath);
	if (S.AtPath >= S.nPath && S.nPath >= GD_PATH) // a long way: the next stretch of it
	{
		PatrolWay(S, pBody);
		Next = MSLurk_WayPoint(Here, S.Goal, S.Path, S.nPath, S.AtPath);
	}
	if (!Walking(pBody) || (pBody->m_MoveDest.Origin - Next).Length() > 1.0f)
		Walk(pBody, Next, false);
}

// SEATS (msscript_mm item 72; docs/STRATEGY.txt 8.10.10). Strategy's st_units seats a faction soldier at the wheel of a vehicle (reTS's
// h9_veh_*, which is told with h9_veh_aidriver and holds the body at its seat):
//   msscript_soldier_order <soldier> board <vehicle> [dies 0|1]   it is hidden, not solid, takes no damage, walks nowhere and fights
//              nobody while it rides; with dies 1 (the default, as st_veh_crew_dies) it dies when the vehicle is wrecked, else it is put
//              out beside the wreck; a vehicle that goes puts it out where it last was
//   msscript_soldier_order <soldier> unload <x> <y> <z> [leash]   out at the point (the nearest free place round it), seen, solid, hurt
//              again and fighting again (unless it was disengaged), and it holds the point (defend, the leash)
// Any other order to a soldier that rides puts it out first, beside its vehicle.
static bool IsVehicle(edict_t *pEnt)
{
	return pEnt && !pEnt->free && pEnt->pvPrivateData && !strncmp(STRING(pEnt->v.classname), "h9_veh_", 7) && strcmp(STRING(pEnt->v.classname), "h9_veh_shell");
}

static void Park(soldier_t &S, CMSMonster *pBody, edict_t *pVeh, bool Dies)
{
	if (!S.Parked)
	{
		S.ParkSolid = pBody->pev->solid;
		S.ParkMove = pBody->pev->movetype;
		S.ParkTake = pBody->pev->takedamage;
	}
	Halt(pBody);
	Roam(pBody, false);
	Drop(S, pBody, "h9_board");
	S.Leader = 0;
	S.Staying = true;
	S.Ordered = FA_ORDER_NONE;
	S.HasGoal = false;
	S.nPath = S.AtPath = 0;
	pBody->SetScriptVar("H9_HOLD", "1");
	pBody->SetScriptVar("NPC_NO_MOVE", "1");
	pBody->SetScriptVar("H9_HOLDFIRE", "1");
	S.Parked = ENTINDEX(pVeh);
	S.ParkDies = Dies;
	pBody->pev->effects |= EF_NODRAW;
	pBody->pev->solid = SOLID_NOT;
	pBody->pev->movetype = MOVETYPE_FLY;
	pBody->pev->takedamage = DAMAGE_NO;
	pBody->pev->velocity = g_vecZero;
	UTIL_SetOrigin(pBody->pev, pVeh->v.origin + Vector(0, 0, GD_MID + 8));
}

// Out of its vehicle at a point (the nearest free place round it), as it was before it boarded
static void Unpark(soldier_t &S, CMSMonster *pBody, const Vector &At)
{
	if (!S.Parked)
		return;
	S.Parked = 0;
	pBody->pev->effects &= ~EF_NODRAW;
	pBody->pev->solid = S.ParkSolid ? S.ParkSolid : SOLID_SLIDEBOX;
	pBody->pev->movetype = S.ParkMove ? S.ParkMove : MOVETYPE_STEP;
	pBody->pev->takedamage = S.ParkTake ? S.ParkTake : DAMAGE_YES;
	pBody->pev->velocity = g_vecZero;
	Vector Spot = At;
	for (int i = 0; i <= 6; i++)
	{
		float Off[2];
		MSGuard_FreeOffset(i, Off);
		Vector Try = At + Vector(Off[0], Off[1], 0);
		if (Free(Try, pBody->edict()))
		{
			Spot = Try;
			break;
		}
	}
	UTIL_SetOrigin(pBody->pev, Spot);
	pBody->SetScriptVar("H9_HOLD", "0");
	pBody->SetScriptVar("NPC_NO_MOVE", "0");
	pBody->SetScriptVar("H9_HOLDFIRE", S.HoldFire ? "1" : "0");
	S.Staying = false;
}

// A soldier that rides, each step: it stays hidden; its vehicle gone, it is out where it was; wrecked, it dies with it or is out
// beside it. True while it still rides.
static bool ParkStep(soldier_t &S, CMSMonster *pBody)
{
	edict_t *pVeh = S.Parked > 0 && S.Parked < gpGlobals->maxEntities ? INDEXENT(S.Parked) : NULL;
	if (!IsVehicle(pVeh))
	{
		Unpark(S, pBody, pBody->pev->origin);
		return false;
	}
	if (pVeh->v.iuser3 != 0) // a wreck
	{
		const bool Dies = S.ParkDies;
		Vector Beside = pVeh->v.origin + Vector(0, 0, GD_MID + 4);
		Beside.x += (pVeh->v.maxs.x + 48) * (RANDOM_LONG(0, 1) ? 1 : -1);
		Unpark(S, pBody, Beside);
		if (Dies && pBody->pev->health > 0)
		{
			entvars_t *pevBy = pVeh->v.enemy && !pVeh->v.enemy->free ? &pVeh->v.enemy->v : &pVeh->v;
			pBody->TakeDamage(&pVeh->v, pevBy, pBody->pev->health + 1000, DMG_BLAST);
		}
		return false;
	}
	pBody->pev->effects |= EF_NODRAW;
	pBody->pev->solid = SOLID_NOT;
	pBody->pev->takedamage = DAMAGE_NO;
	pBody->pev->velocity = g_vecZero;
	return true;
}

// Out beside its vehicle before another order (SEATS, above)
static void UnparkForOrder(soldier_t &S, CMSMonster *pBody)
{
	if (!S.Parked)
		return;
	edict_t *pVeh = S.Parked < gpGlobals->maxEntities ? INDEXENT(S.Parked) : NULL;
	Vector Beside = pBody->pev->origin;
	if (IsVehicle(pVeh))
		Beside = pVeh->v.origin + Vector(0, pVeh->v.maxs.y + 48, GD_MID + 4);
	Unpark(S, pBody, Beside);
}

// ORDERS to a point (above): the order given
static void OrderPoint(soldier_t &S, CMSMonster *pBody, int Kind, const Vector &At, float Leash)
{
	S.Leader = 0;
	S.Staying = false;
	S.HasGoal = false;
	pBody->SetScriptVar("H9_HOLD", "0");
	pBody->SetScriptVar("NPC_NO_MOVE", "0");
	Roam(pBody, false);
	S.Ordered = Kind;
	S.OrderAt = At;
	S.Leash = Leash > 0 ? Leash : FA_LEASH;
	S.Arrived = S.Settled = false;
	S.Unseen = S.FightAt = 0;
	S.RoundEnt = S.RoundShut = 0;
	S.RoundCorner = -1;
	S.RoundNext = S.RoundTill = S.RoundOpen = 0;
	S.nPath = S.AtPath = 0;
	S.NextWay = 0;
	S.GoalSince = gpGlobals->time;
	S.GoalBest = (pBody->pev->origin - At).Length2D();
	if (Kind == FA_ORDER_MOVE && (S.Target || Fighting(pBody)))
		Drop(S, pBody, "h9_order_move"); // it leaves the fight and goes
}

// A long way to its point, a stretch of GD_PATH points of it; none: straight there, and asked again later
static void OrderWay(soldier_t &S, CMSMonster *pBody)
{
	float Way = 0;
	int n = MSLurk_Points() ? MSLurk_LongPath(pBody->pev->origin, S.OrderAt, S.Path, GD_PATH, Way) : 0;
	S.AtPath = 0;
	if (n < 0) // another long way was worked out in this frame: in the next one
	{
		S.nPath = 0;
		S.NextWay = gpGlobals->time + 0.1f;
		return;
	}
	S.nPath = n;
	S.NextWay = gpGlobals->time + (n ? 0.0f : 3.0f);
	while (S.AtPath + 1 < S.nPath && S.AtPath < 2 && MSLurk_Straight(pBody->pev->origin, MSLurk_Point(S.Path[S.AtPath + 1])))
		S.AtPath++;
	// the way may begin far from it, when it stands off the net: that is not off its way
	S.Stray = FA_STRAY;
	if (n)
		S.Stray = max(S.Stray, (MSLurk_Point(S.Path[S.AtPath]) - pBody->pev->origin).Length2D() + 100.0f);
}

// ROUND. Strategy's buildings and parked vehicles stand on the net's ways, and the net knows of none of them: a soldier walked into the wall and stayed
// there. It goes round the box by its corners, as the bots do (rcbot-patch/src/bot_round.h); a corner it does not get to is shut for a while.
static edict_t *RoundThing(CMSMonster *pBody, edict_t *pHit)
{
	if (!pHit || pHit->free || pHit->v.solid == SOLID_NOT || pHit->v.solid == SOLID_TRIGGER)
		return NULL;
	const char *pszName = STRING(pHit->v.classname);
	const bool Veh = IsVehicle(pHit);
	if (!Veh && strcmp(pszName, "st_building") && strcmp(pszName, "turret"))
		return NULL;
	if (Veh && pHit->v.velocity.Length2D() > 40)
		return NULL;
	float Feet = pBody->pev->origin.z - GD_MID;
	return pHit->v.absmax.z - Feet > 20 && pHit->v.absmin.z < pBody->pev->origin.z + GD_MID ? pHit : NULL;
}

static Vector Round(soldier_t &S, CMSMonster *pBody, const Vector &Next)
{
	float Time = gpGlobals->time;
	Vector Here = pBody->pev->origin;
	if (Time >= S.RoundNext || S.RoundNext > Time + 5)
	{
		S.RoundNext = Time + 0.5f;
		Vector Way = Next - Here;
		Way.z = 0;
		float Far = Way.Length();
		if (Far > 1)
		{
			TraceResult tr;
			UTIL_TraceHull(Here, Here + Way * (min(Far, 200.0f) / Far), dont_ignore_monsters, head_hull, pBody->edict(), &tr);
			edict_t *pThing = tr.fStartSolid || tr.flFraction < 1.0f ? RoundThing(pBody, tr.pHit) : NULL;
			if (pThing)
			{
				if (S.RoundEnt != ENTINDEX(pThing))
				{
					S.RoundShut = 0;
					S.RoundCorner = -1;
				}
				S.RoundEnt = ENTINDEX(pThing);
				S.RoundTill = Time + 1.5f;
			}
		}
		if (Time >= S.RoundOpen || S.RoundOpen > Time + 60)
			S.RoundShut = 0;
	}
	edict_t *pThing = S.RoundEnt > 0 && S.RoundEnt < gpGlobals->maxEntities && Time < S.RoundTill && S.RoundTill < Time + 5 ? RoundThing(pBody, INDEXENT(S.RoundEnt)) : NULL;
	if (!pThing)
	{
		S.RoundEnt = 0;
		return Next;
	}
	const around::Box Box = {pThing->v.absmin.x, pThing->v.absmin.y, pThing->v.absmax.x, pThing->v.absmax.y};
	around::P Out = {0, 0};
	int Corner = S.RoundCorner;
	if (!around::next(Box, {Here.x, Here.y}, {Next.x, Next.y}, (unsigned)S.RoundShut, Out, Corner))
	{
		S.RoundCorner = -1;
		return Next;
	}
	S.RoundCorner = Corner;
	return Vector(Out.x, Out.y, Here.z);
}

// A point of its way that lies in a building or a parked vehicle is no point to walk to
static bool Built(CMSMonster *pBody, const Vector &At)
{
	TraceResult tr;
	UTIL_TraceHull(At, At + Vector(0, 0, 1), dont_ignore_monsters, head_hull, pBody->edict(), &tr);
	return (tr.fStartSolid || tr.fAllSolid) && RoundThing(pBody, tr.pHit) != NULL;
}

// JAMS. Soldiers on one road all aim at the same points of the net: they meet there, and a body that another one stands before, or in, does not
// move again by itself. So each keeps a little to its own side of the points, and one that does not get on because of somebody else goes aside:
// put out of a body it stands in (at most 96, out of a building or a vehicle 216, onto free ground it could walk to), else round it for a moment.
#define JAM_LOOK 0.8f
static cvar_t s_AsideCvar = {"st_soldier_aside", "1", FCVAR_SERVER}; // Strategy only; 0: they walk as before
static bool AsideOn() { return MSHost_Strategy() && CVAR_GET_FLOAT(s_AsideCvar.name) != 0; }
static bool Someone(edict_t *pHit) { return pHit && !pHit->free && ENTINDEX(pHit) > 0 && FBitSet(pHit->v.flags, FL_CLIENT | FL_MONSTER); }

// A place beside it where it can stand: From is free of the map between, and there is ground at most 40 under it
static bool Beside(CMSMonster *pBody, float Yaw, float Far, Vector &To)
{
	Vector Here = pBody->pev->origin;
	Vector At = Here + Vector(cos(Yaw), sin(Yaw), 0) * Far + Vector(0, 0, 18);
	TraceResult tr;
	UTIL_TraceLine(Here + Vector(0, 0, 18), At, ignore_monsters, pBody->edict(), &tr);
	if (tr.fStartSolid || tr.flFraction < 1.0f)
		return false;
	UTIL_TraceHull(At, At - Vector(0, 0, 58), dont_ignore_monsters, human_hull, pBody->edict(), &tr);
	if (tr.fStartSolid || tr.fAllSolid || tr.flFraction >= 1.0f || Someone(tr.pHit))
		return false;
	To = tr.vecEndPos + Vector(0, 0, 1);
	return !Wade(To);
}

// Whether it goes aside now (true: its order waits); Next: where it wants to go
static bool Jam(soldier_t &S, CMSMonster *pBody, const Vector &Next)
{
	float Time = gpGlobals->time;
	Vector Here = pBody->pev->origin;
	if (S.Aside > Time + 5 || S.NextJam > Time + 5)
		S.Aside = S.NextJam = 0; // another map's clock
	if (Time < S.Aside)
	{
		if ((S.AsideAt - Here).Length2D() > 20)
		{
			if (!Walking(pBody) || (pBody->m_MoveDest.Origin - S.AsideAt).Length() > 1.0f)
				Walk(pBody, S.AsideAt, false);
			return true;
		}
		S.Aside = 0;
	}
	if (Time < S.NextJam)
		return false;
	bool Moved = (Here - S.JamAt).Length2D() > 12;
	S.NextJam = Time + JAM_LOOK;
	S.JamAt = Here;
	if (Moved)
		return false;
	if (S.RoundEnt && S.RoundCorner >= 0) // it hangs on its way round something: the other way round
	{
		S.RoundShut |= 1 << S.RoundCorner;
		S.RoundOpen = Time + 8;
	}
	Vector Way = Next - Here;
	float Yaw = atan2(Way.y, Way.x);
	const float Side = (ENTINDEX(pBody->edict()) & 1) ? 1.0f : -1.0f;
	static const float s_Turn[7] = {1.57f, 1.05f, 2.1f, -1.57f, -1.05f, -2.1f, 3.14f};
	Vector To;
	if (!Free(Here, pBody->edict()))
	{
		TraceResult tr;
		UTIL_TraceHull(Here, Here + Vector(0, 0, 1), ignore_monsters, human_hull, pBody->edict(), &tr);
		const bool Map = tr.fStartSolid || tr.fAllSolid;
		for (int Far = 36; Far <= (Map ? 96 : 216); Far += 20)
			for (int i = 0; i < 7; i++)
				if (Beside(pBody, Yaw + s_Turn[i] * Side, (float)Far, To))
				{
					ALERT(at_aiconsole, "msscript: soldier %d stood in %s at %.0f %.0f %.0f: put %d aside\n", ENTINDEX(pBody->edict()), Map ? "the map" : "a body", Here.x, Here.y, Here.z, Far);
					UTIL_SetOrigin(pBody->pev, To);
					S.nPath = S.AtPath = 0;
					S.NextWay = 0;
					return false;
				}
		return false;
	}
	TraceResult tr;
	UTIL_TraceHull(Here + Vector(0, 0, 18), Here + Vector(cos(Yaw), sin(Yaw), 0) * 40 + Vector(0, 0, 18), dont_ignore_monsters, human_hull, pBody->edict(), &tr);
	if (!Someone(tr.pHit))
		return false;
	for (int i = 0; i < 7; i++)
		if (Beside(pBody, Yaw + s_Turn[i] * Side, 64, To))
		{
			S.AsideAt = To;
			S.Aside = Time + 1.2f;
			Walk(pBody, To, false);
			return true;
		}
	return false;
}

// Its own side of a point of its way: 28 off it (it stops 16 short, and a point counts as passed within 48), where that is straight from the point and from here
static Vector OwnSide(CMSMonster *pBody, const Vector &Here, const Vector &Next)
{
	int i = ENTINDEX(pBody->edict()) % 5;
	if (!i || (Next - Here).Length2D() < 96)
		return Next;
	float Yaw = i * 1.5708f;
	Vector Own = Next + Vector(cos(Yaw), sin(Yaw), 0) * 28;
	return MSLurk_Straight(Next, Own) && MSLurk_Straight(Here, Own) ? Own : Next;
}

// Its order, while it has no fight: on its way to its point, or back to it
static void OrderStep(soldier_t &S, CMSMonster *pBody)
{
	float Time = gpGlobals->time;
	Vector Here = pBody->pev->origin;
	float Far = (Here - S.OrderAt).Length2D(); // as st_units measures it: across the floor, and on its level
	const bool Level = fabs(Here.z - S.OrderAt.z) <= 128;
	if (!S.Arrived && S.Ordered != FA_ORDER_DEFEND && Far <= FA_ARRIVE && Level)
		S.Arrived = true;
	// at its spot; or near it for a while without getting nearer: somebody stands there
	if (Far > 224 || !Level)
		S.Settled = false;
	else if ((S.Ordered == FA_ORDER_DEFEND || S.Arrived) && Far <= 160 && Time - S.GoalSince > 3)
		S.Settled = true;
	if ((S.Ordered == FA_ORDER_DEFEND || S.Arrived) && Level && (Far <= GD_HOME || S.Settled))
	{
		Halt(pBody);
		S.nPath = S.AtPath = 0;
		S.GoalBest = Far;
		S.GoalSince = Time;
		return;
	}
	if (Far < S.GoalBest - 16.0f)
	{
		S.GoalBest = Far;
		S.GoalSince = Time;
	}
	else if (Time - S.GoalSince > PA_STUCK) // no headway: a new way from here
	{
		S.nPath = S.AtPath = 0;
		S.NextWay = 0;
		S.GoalBest = Far;
		S.GoalSince = Time;
	}
	if (S.nPath && S.AtPath < S.nPath && (MSLurk_Point(S.Path[S.AtPath]) - Here).Length2D() > max(S.Stray, FA_STRAY))
		S.nPath = S.AtPath = 0; // a fight took it off its way
	if ((!S.nPath || (S.AtPath >= S.nPath && S.nPath >= GD_PATH)) && Time >= S.NextWay)
		OrderWay(S, pBody);
	Vector Next = MSLurk_WayPoint(Here, S.OrderAt, S.Path, S.nPath, S.AtPath);
	for (int i = 0; i < 6 && S.AtPath < S.nPath && Built(pBody, Next); i++)
	{
		S.AtPath++;
		Next = MSLurk_WayPoint(Here, S.OrderAt, S.Path, S.nPath, S.AtPath);
	}
	// it would be at this point before its next step (GD_AIM), stop there (Walk's nearness) and stand until then: on to the next one now,
	// when that is straight from here
	if (S.AtPath < S.nPath && (Next - Here).Length2D() < FA_PASS)
	{
		Vector After = S.AtPath + 1 < S.nPath ? MSLurk_Point(S.Path[S.AtPath + 1]) : S.OrderAt;
		if (MSLurk_Straight(Here, After))
		{
			S.AtPath++;
			Next = After;
		}
	}
	bool Own = AsideOn();
	Vector Go = Round(S, pBody, Next);
	if (Own && Jam(S, pBody, Go))
		return;
	if (Go != Next)
	{
		if (!Walking(pBody) || (pBody->m_MoveDest.Origin - Go).Length2D() > 4.0f)
		{
			Walk(pBody, Go, false);
			pBody->m_MoveDest.Proximity = 8.0f; // to the corner itself
		}
		return;
	}
	// told again only when the point is another one: its own side of it is looked for once
	if (!Walking(pBody) || (pBody->m_MoveDest.Origin - Next).Length() > (Own ? 30.0f : 1.0f))
		Walk(pBody, Own && S.AtPath < S.nPath ? OwnSide(pBody, Here, Next) : Next, Far > 400.0f);
}

static void FreeStep(soldier_t &S, CMSMonster *pBody)
{
	if (S.Parked && ParkStep(S, pBody))
		return; // SEATS: it rides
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
	pBody->SetScriptVar("H9_GUN_DMG", Damage(S));
	edict_t *pLeader = S.Leader ? LivePlayer(S.Leader) : NULL;
	if (S.Leader && !pLeader) // its leader died or left: it walks about again
		Order(S, pBody, "free", 0);
	if (pLeader && (S.Target || Fighting(pBody)) && (pBody->pev->origin - pLeader->v.origin).Length() > Chase)
		Drop(S, pBody, "h9_leash"); // no fight farther from him than arp_h9_guard_chase
	// ORDERS: on its way to its point it fights back only; holding it, it fights only within its leash of it
	const bool Moving = S.Ordered == FA_ORDER_MOVE && !S.Arrived;
	const bool Holds = S.Ordered != FA_ORDER_NONE && (S.Ordered == FA_ORDER_DEFEND || S.Arrived) && !pLeader;
	if (Holds && (S.Target || Fighting(pBody)) && (pBody->pev->origin - S.OrderAt).Length() > S.Leash)
		Drop(S, pBody, "h9_leash");
	int Pick = 0;
	// held fire: who hurt the player who gave that order counts as one who hurt it (a player's own hurt: TS's dmg_inflictor)
	const bool Defend = S.HoldFire && CvarNum("arp_h9_factionai_defend", 0) > 0;
	if (Defend && S.HoldBy)
	{
		edict_t *pBy = LivePlayer(S.HoldBy);
		if (!pBy)
			S.HoldBy = 0;
		else
		{
			if (pBy->v.health < S.HoldByHealth - 0.5f && pBy->v.dmg_inflictor)
			{
				edict_t *pWho = pBy->v.dmg_inflictor;
				if (!FBitSet(pWho->v.flags, FL_CLIENT) && pWho->v.owner)
					pWho = pWho->v.owner;
				int idx = ENTINDEX(pWho);
				if (FBitSet(pWho->v.flags, FL_CLIENT) && idx >= 1 && idx <= MAXPLAYERS && idx != S.HoldBy)
					S.StruckAt[idx] = Time;
			}
			S.HoldByHealth = pBy->v.health;
		}
	}
	if (!S.HoldFire || Defend)
	{
		int Ids[GD_FOES], n = MSGuard_Foes(CvarText("arp_h9_guard_foes", ""), S.Side, Ids, GD_FOES);
		msguardfoe_t Foes[GD_FOES];
		gdlook_t L;
		L.pBody = pBody;
		int m = 0;
		for (int i = 0; i < n; i++)
			if (CBaseEntity *pFoe = Foe(Ids[i]))
				if ((pFoe->pev->origin - pBody->pev->origin).Length() <= Range * 1.5f
					&& ((!S.HoldFire && !Moving) || (Ids[i] >= 1 && Ids[i] <= MAXPLAYERS && S.StruckAt[Ids[i]] && Time - S.StruckAt[Ids[i]] < (Moving && !S.HoldFire ? FA_STRUCK : GD_STRUCK))))
				{
					msguardfoe_t &F = Foes[m];
					F.Index = Ids[i];
					F.Dist = (pFoe->pev->origin - pBody->pev->origin).Length();
					F.FromPost = 0;
					F.Visible = false;
					if (pLeader)
						F.FromPost = (pFoe->pev->origin - pLeader->v.origin).Length(); // a follower: within the chase of its leader
					else if (Holds)
						F.FromPost = (pFoe->pev->origin - S.OrderAt).Length(); // holding a point: within its leash of it
					L.pFoe[m++] = pFoe;
				}
		Pick = PickFoe(S, L, Foes, m, Range, pLeader ? Chase : Holds ? S.Leash : 0, pLeader != NULL || Holds);
	}
	// held fire: its script fights only while it defends
	if (S.HoldFire && (Pick != 0) != S.Defending)
	{
		S.Defending = Pick != 0;
		pBody->SetScriptVar("H9_HOLDFIRE", S.Defending ? "0" : "1");
	}
	Aim(S, pBody, Pick);
	bool Busy = S.Target || Fighting(pBody);
	// ORDERS: on its way no fight keeps it for good. What it fights is out of its sight for FA_UNSEEN seconds, or (a move) has not hurt it for a while: on
	if (Busy && S.Ordered != FA_ORDER_NONE && !pLeader && !Holds)
	{
		CBaseEntity *pFoe = S.Target ? MSHost_Entity(S.Target) : Fighting(pBody) ? pBody->RetrieveEntity(pBody->GetFirstScriptVar("NPCATK_TARGET")) : NULL;
		int idx = pFoe ? ENTINDEX(pFoe->edict()) : 0;
		if (!S.FightAt || S.FightAt > Time)
			S.FightAt = S.Unseen = Time;
		if (pFoe && Sees(pBody->pev->origin + Vector(0, 0, 28), EyesOf(pFoe), pBody->edict()))
			S.Unseen = Time;
		const bool Quiet = Moving && Time - S.FightAt > FA_STRUCK && !(idx >= 1 && idx <= MAXPLAYERS && S.StruckAt[idx] && Time - S.StruckAt[idx] < FA_STRUCK);
		if (!pFoe || Time - S.Unseen > FA_UNSEEN || Quiet)
		{
			Drop(S, pBody, "h9_order_on");
			S.FightAt = 0;
			Busy = false;
		}
	}
	else if (!Busy)
		S.FightAt = 0;
	S.State = Busy ? GD_FIGHTING : GD_GUARDING;
	if (pLeader && !Busy)
		FollowStep(S, pBody, pLeader);
	else if (S.Ordered != FA_ORDER_NONE && !pLeader && !Busy)
		OrderStep(S, pBody);
	else if (S.Ordered != FA_ORDER_NONE && !pLeader && Busy)
		S.GoalSince = Time; // a fight is no lack of headway
	else if (!S.Town.empty() && !Busy && !pLeader && !S.Staying)
		PatrolStep(S, pBody);
	else if (!S.Town.empty() && Busy)
		S.HasGoal = false; // after the fight, a way from where it is then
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
	// msscript_patrols_alive: "town:side:count", ";" between
	std::vector<std::string> Towns;
	std::vector<int> PSides, Counts;
	for (size_t i = 0; i < s_Free.size(); i++)
	{
		const soldier_t &S = s_Free[i];
		if (S.Remove || S.Town.empty() || S.State == GD_LEAVING || !BodyOf(s_Free[i]))
			continue;
		size_t k = 0;
		while (k < Towns.size() && (Towns[k] != S.Town || PSides[k] != S.Side))
			k++;
		if (k == Towns.size())
		{
			Towns.push_back(S.Town);
			PSides.push_back(S.Side);
			Counts.push_back(0);
		}
		Counts[k]++;
	}
	std::string Patrols;
	for (size_t k = 0; k < Towns.size(); k++)
		Patrols += std::string(k ? ";" : "") + Towns[k] + ":" + UTIL_VarArgs("%d:%d", PSides[k], Counts[k]);
	if (strcmp(CVAR_GET_STRING(s_PatrolsAlive.name), Patrols.c_str()))
		CVAR_SET_STRING(s_PatrolsAlive.name, Patrols.c_str());
}

static void FactionThink()
{
	float Time = gpGlobals->time;
	if (!s_Ready || Time < s_NextFree)
		return;
	s_NextFree = Time + (MSHost_Strategy() ? GD_AIM / 6 : GD_AIM); // STRATEGY: each soldier at its own moment (AimNow), a few each time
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
			if (MSHost_Strategy() && Time < S.NextAim && S.State != GD_LEAVING)
				continue; // STRATEGY: this ticks every GD_AIM / 6; each soldier's step comes at its own moment, once a GD_AIM as before
			Arm(S, pBody);
			Hurt(S, pBody);
			if (S.State == GD_LEAVING) // a patrol soldier sent off (msscript_patrol_end)
			{
				if (Time >= S.Until)
					Remove(S, false);
				else if (Time >= S.NextLook)
				{
					S.NextLook = Time + GD_LOOK_SEEN;
					if (!Seen(pBody->pev->origin))
						Remove(S, false);
				}
				continue;
			}
			if (AimNow(S, Time))
			{
				FreeStep(S, pBody);
				Steady(S, pBody);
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

// msscript_patrol <town> <side> <x> <y> <z> <x1> <y1> <z1> <x2> <y2> <z2> ["model"]: a patrol soldier of the side and the town at the point (PATROLS)
static void Cmd_Patrol()
{
	if (CMD_ARGC() < 12)
	{
		SERVER_PRINT("msscript_patrol <town> <side> <x> <y> <z> <x1> <y1> <z1> <x2> <y2> <z2> [\"model\"]\n");
		return;
	}
	if (!FactionOn())
	{
		SERVER_PRINT("msscript: no patrol soldiers: faction soldiers are off (arp_h9_factionai), or their script was not loaded as the map started\n");
		return;
	}
	int Side = atoi(CMD_ARGV(2));
	Vector At(atof(CMD_ARGV(3)), atof(CMD_ARGV(4)), atof(CMD_ARGV(5)));
	Vector A(atof(CMD_ARGV(6)), atof(CMD_ARGV(7)), atof(CMD_ARGV(8))), B(atof(CMD_ARGV(9)), atof(CMD_ARGV(10)), atof(CMD_ARGV(11)));
	std::string Model = CMD_ARGC() >= 13 ? CMD_ARGV(12) : "";
	if (!Free(At, NULL))
		return;
	CMSMonster *pBody = MSHost_SpawnMonster(FA_SCRIPT, At - Vector(0, 0, GD_MID), Vector(0, RANDOM_FLOAT(0, 360), 0));
	if (!pBody)
	{
		ALERT(at_console, "msscript: the faction soldiers have no script %s\n", FA_SCRIPT);
		return;
	}
	pBody->SetScriptVar("H9_SIDE", Side);
	Adopt(pBody, Model);
	soldier_t &S = s_Free.back();
	S.Town = CMD_ARGV(1);
	S.BoxMin = Vector(min(A.x, B.x), min(A.y, B.y), min(A.z, B.z));
	S.BoxMax = Vector(max(A.x, B.x), max(A.y, B.y), max(A.z, B.z));
	ALERT(at_console, "msscript: a patrol soldier of side %d for %s at %.0f %.0f %.0f\n", Side, S.Town.c_str(), At.x, At.y, At.z);
}

// msscript_patrol_end <town>: its patrol soldiers walk off and go once nobody sees them
static void Cmd_PatrolEnd()
{
	if (CMD_ARGC() < 2)
		return;
	for (size_t i = 0; i < s_Free.size(); i++)
	{
		soldier_t &S = s_Free[i];
		if (S.Remove || S.State == GD_LEAVING || S.Town != CMD_ARGV(1))
			continue;
		S.Leader = 0;
		S.Staying = false;
		Leave(S, true);
	}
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

// THE CONTEXT MENU OF THE USE KEY ON AN NPC (Apollo RP's ARP_H9Ctx, arp_h9_ctx_npc 1; docs\ARP_INVENTORY.txt, 10). The use key on a living
// NPC of ours that is no foe of players, no free faction soldier (its own script tells Apollo RP, msscript_soldier_used, and ARP_H9Guards
// puts its orders in the same menu) and no salesman's body (ARP_Core opens his shop and asks ARP_H9Ctx itself) is told to Apollo RP,
//   arp_h9_npc_used <npc> <player> <1: the NPC has something of its own on the use key (its script's game_playerused, its menu), else 0>
// and nothing else is done. Apollo RP shows its menu (Talk, Heal, Shove), or answers at once, for a game without the menu:
//   msscript_npc_use <npc> <player>     the use key as it was: the NPC's game_playerused and its own menu. Its menu's Talk answers the same
//   msscript_npc_heal <npc> <health>    its Heal: that much health more, up to its most (msscript keeps its own, m_HP, beside the engine's)
//   msscript_npc_push <npc> <x> <y> <z> its Shove (h9_shovemod): that velocity, lessened by its script's MSC_PUSH_RESIST, off the floor a little
// A bot's use key is as it was.
// It is only done while arp_h9_ctx_live is 1: 0 as every map loads (MSGuards_MapStart), ARP_H9Ctx sets 1 as it starts and 0 when it is paused, so on a map where
// Apollo RP stands down the use key is as it was.
static cvar_t s_CtxLive = {"arp_h9_ctx_live", "0", 0};
static bool s_NpcReplay;
// Whether the use key on this NPC goes to Apollo RP's menu (the rules above). chests.cpp's MSChests_Use, msscript's own way from the use key to an NPC,
// asks it too: it uses an NPC whose script answers the key (game_playerused), and one this takes though it has nothing of its own on the key (a citizen
// on foot, civilians.cpp; a posted guard), so that Apollo RP's menu comes up on it (Heal, Shove). A field doctor's key stays doctor.cpp's
bool MSCtx_NpcTakes(CMSMonster *pMonster, CBaseEntity *pPlayer)
{
	const cvar_t *pOn = CVAR_GET_POINTER("arp_h9_ctx_npc");
	// s_CtxLive too by its name: Metamod registers a copy, so the value in our own cvar_t stays 0
	if (s_NpcReplay || !pOn || pOn->value <= 0 || CVAR_GET_FLOAT(s_CtxLive.name) <= 0 || !pMonster || !pPlayer || !pPlayer->IsPlayer() || FBitSet(pPlayer->pev->flags, FL_FAKECLIENT))
		return false;
	if (!pMonster->IsAlive() || FBitSet(pMonster->pev->effects, EF_NODRAW) || pMonster->IRelationship(pPlayer) < RELATIONSHIP_NO)
		return false;
	if (pMonster->pev->noise1 && !strcmp(STRING(pMonster->pev->noise1), "ms_arp"))
		return false;
	CMSMonster *pBody;
	return !FreeByBody(pMonster->entindex(), pBody);
}
bool MSCtx_NpcUsed(CMSMonster *pMonster, CBaseEntity *pPlayer) // msmonsterserver.cpp, CMSMonster::Used
{
	if (!MSCtx_NpcTakes(pMonster, pPlayer))
		return false;
	bool Talks = pMonster->m_Menu_Autoopen;
	for (int i = 0; i < pMonster->m_Scripts.size() && !Talks; i++)
		Talks = pMonster->m_Scripts[i]->EventByName("game_playerused") != NULL;
	SERVER_COMMAND(UTIL_VarArgs("arp_h9_npc_used %d %d %d\n", pMonster->entindex(), pPlayer->entindex(), Talks ? 1 : 0));
	return true;
}

// msscript_npc_use <npc> <player>: the use key on the NPC as it was before Apollo RP's menu
static void Cmd_NpcUse()
{
	int Me = atoi(CMD_ARGV(1)), Him = atoi(CMD_ARGV(2));
	CBaseEntity *pEnt = Me > gpGlobals->maxClients && Me < gpGlobals->maxEntities && Me < MSHOST_MAX_ENTS ? MSHost_Entity(Me) : NULL;
	edict_t *pEdict = LivePlayer(Him);
	CBaseEntity *pPlayer = pEdict ? CBaseEntity::Instance(pEdict) : NULL;
	if (!pEnt || !pEnt->IsMSMonster() || pEnt->IsPlayer() || !pEnt->IsAlive() || !pPlayer)
		return;
	s_NpcReplay = true;
	((CMSMonster *)pEnt)->Used(pPlayer, pPlayer, USE_TOGGLE, 0);
	s_NpcReplay = false;
}

static CMSMonster *LiveNpc(int Me)
{
	CBaseEntity *pEnt = Me > gpGlobals->maxClients && Me < gpGlobals->maxEntities && Me < MSHOST_MAX_ENTS ? MSHost_Entity(Me) : NULL;
	return pEnt && pEnt->IsMSMonster() && !pEnt->IsPlayer() && pEnt->IsAlive() ? (CMSMonster *)pEnt : NULL;
}

// msscript_npc_heal <npc> <health>
static void Cmd_NpcHeal()
{
	CMSMonster *pNpc = CMD_ARGC() >= 3 ? LiveNpc(atoi(CMD_ARGV(1))) : NULL;
	float More = CMD_ARGC() >= 3 ? atof(CMD_ARGV(2)) : 0;
	if (!pNpc || More <= 0)
		return;
	float Most = max(pNpc->MaxHP(), pNpc->pev->max_health);
	if (Most <= 0)
		return;
	pNpc->m_HP = pNpc->pev->health = min(max(pNpc->m_HP, pNpc->pev->health) + More, max(Most, pNpc->m_HP));
}

// msscript_npc_push <npc> <x> <y> <z>
static void Cmd_NpcPush()
{
	CMSMonster *pNpc = CMD_ARGC() >= 5 ? LiveNpc(atoi(CMD_ARGV(1))) : NULL;
	if (!pNpc)
		return;
	Vector Push(atof(CMD_ARGV(2)), atof(CMD_ARGV(3)), atof(CMD_ARGV(4)));
	float Resist = atof(pNpc->GetFirstScriptVar("MSC_PUSH_RESIST"));
	if (Resist != 0)
		Push = Push * Resist;
	Push.z = max(Push.z, 100.0f);
	ClearBits(pNpc->pev->flags, FL_ONGROUND);
	pNpc->pev->velocity = pNpc->pev->velocity + Push;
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
	const char *pszOrder = CMD_ARGV(2);
	int Kind = !stricmp(pszOrder, "move") ? FA_ORDER_MOVE : !stricmp(pszOrder, "attack") ? FA_ORDER_ATTACK : !stricmp(pszOrder, "defend") ? FA_ORDER_DEFEND : FA_ORDER_NONE;
	if (Kind != FA_ORDER_NONE) // ORDERS to a point
	{
		if (CMD_ARGC() < 6)
		{
			SERVER_PRINT(UTIL_VarArgs("msscript_soldier_order <soldier> %s <x> <y> <z> [leash]\n", pszOrder));
			return;
		}
		Vector At(atof(CMD_ARGV(3)), atof(CMD_ARGV(4)), atof(CMD_ARGV(5)));
		UnparkForOrder(*pS, pBody);
		OrderPoint(*pS, pBody, Kind, At, CMD_ARGC() >= 7 ? atof(CMD_ARGV(6)) : 0);
		return;
	}
	if (!stricmp(pszOrder, "board")) // SEATS (above)
	{
		edict_t *pVeh = Him > gpGlobals->maxClients && Him < gpGlobals->maxEntities ? INDEXENT(Him) : NULL;
		if (!IsVehicle(pVeh) || pVeh->v.iuser3 != 0)
		{
			SERVER_PRINT(UTIL_VarArgs("msscript: #%d is no standing vehicle\n", Him));
			return;
		}
		Park(*pS, pBody, pVeh, CMD_ARGC() >= 5 ? atoi(CMD_ARGV(4)) != 0 : true);
		return;
	}
	if (!stricmp(pszOrder, "unload"))
	{
		if (CMD_ARGC() < 6)
		{
			SERVER_PRINT("msscript_soldier_order <soldier> unload <x> <y> <z> [leash]\n");
			return;
		}
		Vector At(atof(CMD_ARGV(3)), atof(CMD_ARGV(4)), atof(CMD_ARGV(5)));
		Unpark(*pS, pBody, At);
		OrderPoint(*pS, pBody, FA_ORDER_DEFEND, pBody->pev->origin, CMD_ARGC() >= 7 ? atof(CMD_ARGV(6)) : 0);
		return;
	}
	UnparkForOrder(*pS, pBody);
	if (!Order(*pS, pBody, pszOrder, Him))
		SERVER_PRINT("msscript_soldier_order <soldier> <follow|stay|free|disengage|engage> <player>, or <soldier> <move|attack|defend> <x> <y> <z> [leash]\n");
}

// POST MODELS AND POST GUNS: the model and gun words of the post lines of the map's guards.ini (Apollo RP's file, as ARP_FileOpen finds
// it: the map's folder, else configs/arp), precached while the engine takes precaches
static void PrecachePostWords()
{
	int Size = 0;
	byte *pFile = LOAD_FILE_FOR_ME((char *)UTIL_VarArgs(GD_GUARDS_INI, STRING(gpGlobals->mapname)), &Size);
	if (!pFile)
		pFile = LOAD_FILE_FOR_ME((char *)GD_GUARDS_ANY, &Size);
	if (!pFile)
		return;
	std::string Text((const char *)pFile, Size);
	FREE_FILE(pFile);
	for (size_t At = 0; At < Text.size();)
	{
		size_t End = Text.find('\n', At);
		if (End == std::string::npos)
			End = Text.size();
		std::vector<std::string> Words;
		std::string Word;
		bool Quoted = false; // within "...": one word, its spaces in it (a post's name, POST NAMES)
		for (size_t i = At; i <= End; i++)
		{
			char c = i < End ? Text[i] : ' ';
			if (c == '"' && i < End)
				Quoted = !Quoted;
			else if (Quoted && c != '\r' && i < End)
				Word += c;
			else if (c == ' ' || c == '\t' || c == '\r')
			{
				if (!Word.empty())
					Words.push_back(Word);
				Word.clear();
			}
			else
				Word += c;
		}
		At = End + 1;
		if (Words.empty() || stricmp(Words[0].c_str(), "post"))
			continue;
		for (size_t w = 5; w + 1 < Words.size(); w++)
		{
			const std::string &Value = Words[w + 1];
			if (!stricmp(Words[w].c_str(), "model"))
			{
				std::string Model = strstr(Value.c_str(), ".mdl") ? Value : "models/player/" + Value + "/" + Value + ".mdl";
				if (Precached(Model) || !FileThere(Model.c_str()))
					continue;
				PRECACHE_MODEL((char *)STRING(ALLOC_STRING(Model.c_str())));
				s_PostModels.push_back(Model);
			}
			else if (!stricmp(Words[w].c_str(), "gun"))
			{
				int Id = GunWord(Value.c_str());
				const gdweapon_t *pW = WeaponOf(Id);
				if (!pW || !GameHas(Id) || !FileThere(pW->Model) || std::find(s_PostGuns.begin(), s_PostGuns.end(), Id) != s_PostGuns.end())
					continue;
				PRECACHE_MODEL((char *)pW->Model);
				if (*pW->Sound)
					PRECACHE_SOUND((char *)pW->Sound);
				s_PostGuns.push_back(Id);
			}
		}
	}
}

// while the engine takes precaches: the scripts, the sides' models (the values of the map before, or of server.cfg) and the gun
void MSGuards_MapStart()
{
	CVAR_SET_FLOAT("arp_h9_ctx_live", 0); // ARP_H9Ctx sets it again if it runs on this map
	s_Men.clear();
	s_Free.clear();
	s_NextFree = s_NextLook = s_NextAlive = 0;
	CVAR_SET_STRING(s_Alive.name, ""); // none yet on this map
	s_Fallen.clear();
	for (int n = 0; n <= GD_POSTS; n++)
	{
		s_Posts[n].Used = false;
		s_Posts[n].Model.clear();
		s_Posts[n].Gun = 0;
		s_Posts[n].Name.clear();
		s_Posts[n].NameStr = 0; // the map before's strings are gone
	}
	for (int l = 0; l < 3; l++)
		s_Models[l].clear();
	s_Gun.clear();
	s_PostModels.clear();
	s_EngineHas.clear();
	s_PostGuns.clear();
	s_Ready = s_Was = s_Told = false;
	s_NextTick = 0;
	s_Mark = ALLOC_STRING(GD_MARK);
	s_Dropped.clear();
	memset(s_GunFile, 0, sizeof(s_GunFile));
	memset(s_Names, 0, sizeof(s_Names));
	if (g_pfnMSMonsterDied != Died) // pickups.cpp's, set as the map started; lurkers.cpp puts its own before this one later
	{
		s_pfnNextDied = g_pfnMSMonsterDied;
		g_pfnMSMonsterDied = Died;
	}
	g_pfnMSMonsterFooting = Footing; // FOOTING
	CVAR_SET_STRING(s_PatrolsAlive.name, "");
	s_Cvars.clear();
	s_nWars = 0; // SOLDIERS AT WAR: each map learns its own
	s_WarsFrom.clear();
	g_pfnMSMonsterRelation = Relation;
	// a Strategy map has them whatever Apollo RP's switches say (STRATEGY, above); every other map as before
	const bool Strategy = MSHost_Strategy();
	if (!Strategy && CvarNum("arp_h9_guards", 1) == 0 && CvarNum("arp_h9_factionai", 1) == 0)
		return;
	if (!Strategy && !MSHost_RoleplayMapName(STRING(gpGlobals->mapname)) && MSHost_Mode() != MSMODE_ADVENTURE && CvarNum("arp_h9_guards", 0) == 0 &&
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
	LoadLoadouts(); // the sides' weapons, their models and sounds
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
	PrecachePostWords();
	// Strategy's own guns need no line of guards.ini: reTS has their models and sounds in the game already
	for (size_t i = 0; i < ARRAYSIZE(s_Weapons); i++)
	{
		const gdweapon_t &W = s_Weapons[i];
		if (W.Id < 54 || !GameHas(W.Id) || !FileThere(W.Model) || std::find(s_PostGuns.begin(), s_PostGuns.end(), W.Id) != s_PostGuns.end())
			continue;
		PRECACHE_MODEL((char *)W.Model);
		PRECACHE_SOUND((char *)W.Sound);
		s_PostGuns.push_back(W.Id);
	}
}

// A player left: a newcomer in the slot is nobody's attacker
void MSGuards_Left(edict_t *pEntity)
{
	int idx = pEntity ? ENTINDEX(pEntity) : 0;
	if (idx < 1 || idx > MAXPLAYERS)
		return;
	for (size_t i = 0; i < s_Men.size(); i++)
		s_Men[i].HurtAt[idx] = s_Men[i].StruckAt[idx] = 0;
	for (size_t i = 0; i < s_Free.size(); i++)
		s_Free[i].HurtAt[idx] = s_Free[i].StruckAt[idx] = 0;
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
		SERVER_PRINT("msscript_guard_post <n 1-64> <x> <y> <z> <yaw> <side> <model> [count] [gun or -] [\"name\"], or <n> off\n");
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
		SERVER_PRINT("msscript_guard_post <n 1-64> <x> <y> <z> <yaw> <side> <model> [count] [gun or -] [\"name\"], or <n> off\n");
		return;
	}
	Vector At(atof(CMD_ARGV(2)), atof(CMD_ARGV(3)), atof(CMD_ARGV(4)));
	float Yaw = atof(CMD_ARGV(5));
	int Side = atoi(CMD_ARGV(6)), Count = CMD_ARGC() >= 9 ? atoi(CMD_ARGV(8)) : 1;
	std::string Model = CMD_ARGV(7);
	Count = Count < 1 ? 1 : Count > GD_EACH ? GD_EACH : Count;
	// POST GUNS: only one the map precached for its posts
	int Gun = CMD_ARGC() >= 10 ? GunWord(CMD_ARGV(9)) : 0;
	if (Gun && std::find(s_PostGuns.begin(), s_PostGuns.end(), Gun) == s_PostGuns.end())
	{
		ALERT(at_console, "msscript: post %d's gun %s was not precached as the map started (guards.ini): its side's loadout\n", n, CMD_ARGV(9));
		Gun = 0;
	}
	// POST NAMES: its own name for its soldiers, "": their side's (an older ARP_H9Guards sends none)
	std::string Name = CMD_ARGC() >= 11 ? CMD_ARGV(10) : "";
	if (Name.size() > 31)
		Name.resize(31);
	bool Moved = !P.Used || (P.At - At).Length() > 1.0f || fabs(UTIL_AngleDiff(P.Yaw, Yaw)) > 1.0f;
	bool Changed = P.Used && (P.Side != Side || stricmp(P.Model.c_str(), Model.c_str()));
	bool Rearm = P.Used && P.Gun != Gun;
	bool Renamed = P.Used && P.Name != Name;
	P.Used = true;
	P.At = At;
	P.Yaw = Yaw;
	P.Side = Side;
	P.Model = Model;
	P.Count = Count;
	P.Gun = Gun;
	if (P.Name != Name)
	{
		P.Name = Name;
		P.NameStr = 0; // made anew as a soldier is dressed
	}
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
		else if (Renamed && pBody)
			Dress(S, pBody); // its new name, in the same model
		if (Rearm)
		{
			// its post's gun, then its side's loadout, whole again
			S.GunsSet = false;
			if (pBody)
				Arm(S, pBody);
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

// Apollo RP counts the hunters it asked for until each is killed or gone: one never made is told gone at once
static void TellNotMade(int Player, int Side, int Asked, int Made)
{
	for (int i = Made; i < Asked; i++)
		SERVER_COMMAND(UTIL_VarArgs("arp_h9_guard_gone %d %d\n", Side, Player));
}

static void Cmd_Hunt()
{
	int Player = atoi(CMD_ARGV(1)), Side = atoi(CMD_ARGV(2)), Count = atoi(CMD_ARGV(3));
	std::string Model = CMD_ARGV(4);
	int Asked = min(max(Count, 1), 64); // every one asked for is answered, made or not
	if (CMD_ARGC() < 5 || !LivePlayer(Player))
	{
		SERVER_PRINT("msscript_hunt <living player> <side> <count> <model>\n");
		if (CMD_ARGC() >= 5)
			TellNotMade(Player, Side, Asked, 0);
		return;
	}
	if (!On())
	{
		SERVER_PRINT("msscript: no hunters: the soldiers are off (arp_h9_guards), or their script was not loaded as the map started\n");
		TellNotMade(Player, Side, Asked, 0);
		return;
	}
	int Alive = 0;
	for (size_t i = 0; i < s_Men.size(); i++)
		Alive += !s_Men[i].Post && !s_Men[i].Remove;
	Count = min(min(Asked, GD_HUNT_EACH), GD_HUNT_MAX - Alive);
	int Made = Count > 0 ? Place(Player, Side, Count, Model) : 0;
	TellNotMade(Player, Side, Asked, Made);
	ALERT(at_console, "msscript: %d of %d hunters of side %d come for %s\n", Made, Asked, Side, STRING(INDEXENT(Player)->v.netname));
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
// msscript_soldier_fired <soldier> <rounds>: its script fired a burst; out of rounds it puts that weapon away and takes the next
static void Cmd_Fired()
{
	int Me = atoi(CMD_ARGV(1)), Rounds = atoi(CMD_ARGV(2));
	for (size_t i = 0; i < s_Men.size() + s_Free.size(); i++)
	{
		soldier_t &S = i < s_Men.size() ? s_Men[i] : s_Free[i - s_Men.size()];
		CMSMonster *pBody = BodyOf(S);
		if (!pBody || pBody->entindex() != Me)
			continue;
		if (S.Gun < 0 || S.Gun >= S.nGuns || S.Ammo[S.Gun] < 0)
			return;
		S.Ammo[S.Gun] -= max(Rounds, 1);
		if (S.Ammo[S.Gun] > 0)
			return;
		int Id = S.Guns[S.Gun];
		Holster(S);
		ALERT(at_console, "msscript: soldier #%d is out of rounds for TS weapon %d: %s\n", Me, Id, S.Gun >= 0 ? "it takes the next" : "its fists");
		return;
	}
}

// msscript_soldier_round <soldier>: it fires one round of an army gun. The gun in its hand counts it in its last controller, which goes to the
// clients with the entity, and theirs draws the flash at the gun's own muzzle (reTS cl_dll/ev_ts.cpp TS_NpcGunSeen).
static void Cmd_Round()
{
	int Me = atoi(CMD_ARGV(1));
	for (size_t i = 0; i < s_Men.size() + s_Free.size(); i++)
	{
		soldier_t &S = i < s_Men.size() ? s_Men[i] : s_Free[i - s_Men.size()];
		CMSMonster *pBody = BodyOf(S);
		if (!pBody || pBody->entindex() != Me)
			continue;
		if (edict_t *pGun = GunOf(S))
			pGun->v.controller[3]++;
		return;
	}
}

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
		// an adventure map: always a monster's blow, so the adventure's difficulty, armour, class and shield cut it
		bool Plain = MSHost_Mode() != MSMODE_ADVENTURE && CvarNum("arp_h9_guard_damage_mode", 0) == 0;
		int Melee = CMD_ARGC() > 3 ? atoi(CMD_ARGV(3)) : 0; // 1 its fists, 2 its blade
		float Dmg = Melee == 1 ? GD_PUNCH : Damage(S);
		int Type = Melee == 1 ? DMG_CLUB : Melee == 2 ? DMG_SLASH : DMG_BULLET;
		if (MSHost_Strategy())
			Dmg *= AimSkill().Damage; // st_soldier_damage: on people only
		float Before = pVictim->v.health;
		if (Melee == 2 && MSBlade_Stops(MSHost_Entity(Him), pBody, Dmg)) // his blade on the player's
		{
			ALERT(at_console, "msscript: soldier #%d's blade is held off by %s\n", Me, STRING(pVictim->v.netname));
			return;
		}
		if (Plain)
			MSHost_PlayerHurt(pVictim, pBody->pev, pBody->pev, Dmg, Type);
		else
			MSHost_PlayerTakeDamage(pVictim, pBody->pev, pBody->pev, Dmg, Type);
		ALERT(at_console, "msscript: soldier #%d hits %s for %.0f (%s): hp %.0f -> %.0f\n", Me, STRING(pVictim->v.netname), Dmg, Plain ? "a player's shot" : "a monster's blow",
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

bool MSLoot_Instanced(); // pickups.cpp
static void Cmd_Guards()
{
	msguardaim_t A = AimSkill();
	SERVER_PRINT(UTIL_VarArgs("settings as read now: aim skill %d (near %.0f, far %.0f, react %.1f, steady %.1f, crowd %d, damage x%.2f), wars %d, boss loot %s\n", (int)AimNum(0), A.Near, A.Far,
							  A.ReactMin, A.Steady, A.Crowd, A.Damage, WarsOn(), MSLoot_Instanced() ? "each its own" : "anyone's"));
	int nPosts = 0;
	for (int n = 1; n <= GD_POSTS; n++)
		nPosts += s_Posts[n].Used;
	SERVER_PRINT(UTIL_VarArgs("soldiers: %s, %d posts, %d soldiers, gun %s, models %d/%d/%d\n", On() ? "on" : s_Ready ? "off" : "not loaded on this map", nPosts, (int)s_Men.size(),
							  s_Gun.empty() ? "none" : s_Gun.c_str(), (int)s_Models[0].size(), (int)s_Models[1].size(), (int)s_Models[2].size()));
	for (int n = 1; n <= GD_POSTS; n++)
		if (s_Posts[n].Used)
		{
			const post_t &P = s_Posts[n];
			SERVER_PRINT(UTIL_VarArgs("  post %d: %.0f %.0f %.0f facing %.0f, side %d, %d soldiers, %s, gun %d (0: its side's), name %s\n", n, P.At.x, P.At.y, P.At.z, P.Yaw, P.Side,
									  P.Count, P.Model.c_str(), P.Gun, P.Name.empty() ? "its side's" : P.Name.c_str()));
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
		else if (S.Ordered != FA_ORDER_NONE)
			_snprintf(szOrder, sizeof(szOrder) - 1, "%s %.0f %.0f %.0f%s, leash %.0f", S.Ordered == FA_ORDER_MOVE ? "move" : S.Ordered == FA_ORDER_ATTACK ? "attack" : "defend",
					  S.OrderAt.x, S.OrderAt.y, S.OrderAt.z, S.Arrived ? " (there)" : "", S.Leash);
		else
			_snprintf(szOrder, sizeof(szOrder) - 1, "%s%s", S.Staying ? "staying" : S.Town.empty() ? "free" : "patrol of ", S.Staying ? "" : S.Town.c_str());
		szOrder[sizeof(szOrder) - 1] = 0;
		int nListed, nNear, nSeen;
		FoeCounts(S, pBody, nListed, nNear, nSeen);
		SERVER_PRINT(UTIL_VarArgs("  #%d side %d: %s, %s, %s, hp %.0f, at %.0f %.0f %.0f, target %s, foes %d listed %d near %d seen, %s\n", pBody->entindex(), S.Side,
								  S.State == GD_FIGHTING ? "fighting" : S.State == GD_LEAVING ? "walking off" : "not fighting", szOrder, S.HoldFire ? "disengaged" : "engaged", pBody->pev->health,
								  pBody->pev->origin.x, pBody->pev->origin.y, pBody->pev->origin.z,
								  pTarget ? STRING(pTarget->v.netname) : Fighting(pBody) ? "a monster" : "none", nListed, nNear, nSeen, S.Wears.c_str()));
	}
}

// pickups.cpp: a soldier's body drops nothing
bool MSCivilians_Is(CMSMonster *pMonster); // civilians.cpp

// A precached model of the side's list (PickModel), for civilians.cpp's citizens
std::string MSGuards_Model(int Side) { return PickModel(Side, ""); }

// Whether this soldier has the player idx for a foe now: his target, a hunter's man, on Apollo RP's list for his side, or who struck him of late
bool MSGuards_Fights(CMSMonster *pMonster, int idx)
{
	if (idx < 1 || idx > MAXPLAYERS)
		return false;
	for (std::vector<soldier_t> *pList : {&s_Men, &s_Free})
		for (soldier_t &S : *pList)
		{
			if ((CBaseEntity *)S.Body != pMonster)
				continue;
			if (S.Target == idx || S.Hunted == idx || (S.StruckAt[idx] && gpGlobals->time - S.StruckAt[idx] < GD_STRUCK))
				return true;
			int Ids[GD_FOES], n = MSGuard_Foes(CvarText("arp_h9_guard_foes", ""), S.Side, Ids, GD_FOES);
			for (int i = 0; i < n; i++)
				if (Ids[i] == idx)
					return true;
			return false;
		}
	return false;
}

bool MSGuards_IsSoldier(CMSMonster *pMonster)
{
	if (!pMonster)
		return false;
	if (MSCivilians_Is(pMonster)) // a citizen drops nothing either
		return true;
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
	CVAR_REGISTER(&s_PatrolsAlive); // PATROLS
	REG_SVR_COMMAND("msscript_patrol", Cmd_Patrol);
	REG_SVR_COMMAND("msscript_patrol_end", Cmd_PatrolEnd);
	REG_SVR_COMMAND("msscript_soldier", Cmd_Soldier);
	REG_SVR_COMMAND("msscript_soldiers_clear", Cmd_SoldiersClear);
	REG_SVR_COMMAND("msscript_soldier_used", Cmd_SoldierUsed);
	REG_SVR_COMMAND("msscript_soldier_order", Cmd_SoldierOrder);
	REG_SVR_COMMAND("msscript_npc_use", Cmd_NpcUse);
	CVAR_REGISTER(&s_CtxLive);
	REG_SVR_COMMAND("msscript_npc_heal", Cmd_NpcHeal);
	REG_SVR_COMMAND("msscript_npc_push", Cmd_NpcPush);
	for (int l = 0; l < 3; l++)
		CVAR_REGISTER(&s_LoadoutCvar[l]);
	CVAR_REGISTER(&s_Melee);
	REG_SVR_COMMAND("msscript_soldier_fired", Cmd_Fired);
	REG_SVR_COMMAND("msscript_soldier_round", Cmd_Round);
	CVAR_REGISTER(&s_Disarm);
	CVAR_REGISTER(&s_WarsCvar); // SOLDIERS AT WAR
	CVAR_REGISTER(&s_AsideCvar); // JAMS
	for (size_t i = 0; i < sizeof(s_AimCvar) / sizeof(s_AimCvar[0]); i++)
		CVAR_REGISTER(&s_AimCvar[i]);
}
