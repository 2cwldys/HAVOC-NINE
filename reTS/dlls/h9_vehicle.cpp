/***
*  h9_vehicle.cpp -- Strategy's ground vehicles: h9_veh_tank, h9_veh_apc, h9_veh_truck (docs/STRATEGY.txt 8; M3).
*
*  One class, CH9Vehicle, for every type; the type's row of h9_vehicle_calc.h (no engine, shared with the client and the test)
*  says everything a type is: model, mass, design speed, handling, hull and armour plates by facing, turret pivots and limits,
*  seats and weapons, sequences, skins, fx points. It is h9_car's way of being driven (h9_car.cpp, which stays as it was): a point
*  entity with a studio model, entered with +use and held through CBasePlayer::m_pTank, so nothing in player.cpp changes; but with
*  several seats, a turret, weapons, damage, a wreck and no camera entity (the client draws each seat's view itself,
*  cl_dll/h9_vehicle_view.cpp, from the H9Veh message).
*
*  SEATS. +use on it takes the free seat nearest where he stands (driver, gunner, commander, passengers: the type's). The number
*  keys 1..8 (the client sends h9_veh_seat N) move him to a free seat; +use again gets him out at the seat's side, else round the
*  hull (rig.json's exits for the APC's passengers: behind the ramp). While seated he is hidden, not solid, takes no damage, his
*  weapons are put away and he rides at his seat (h9_car's rules). The enemy cannot enter a side's vehicle unless the "steal" key
*  is 1. A seated player's view comes from his seat's eye with his own mouse look (the client).
*
*  DRIVING. The driver's W/S drive, A/D steer (a tank pivots in place; wheels steer with the front axle, controllers 2 and 3), jump
*  brakes. Four traces down set the height, the pitch and the roll; a hull trace and bumper rays stop it at walls (it slides
*  along one met at a slant); a turn that would swing a corner into a wall does not happen. That movement is h9_vehicle_move.h's
*  (no engine), and a driven vehicle is stepped once for each of its driver's commands, by the command's length: his client steps the
*  same commands at once on his own screen and is told the server's result (H9VehSt), so driving has no delay (STRATEGY.txt 8.10.3).
*  With nobody at the wheel the think steps it (it brakes). Infantry in its path is pushed aside, and
*  at speed run over (h9veh::CrushDamage, by speed and mass); another vehicle it hits takes ramming damage (h9veh::RamDamage) and a
*  push; a breakable takes the crush. Friendly fire follows mp_friendlyfire, as the players' own.
*
*  THE TURRET. Its gunner (or, in the tank, the driver while the gunner's seat is empty) lays it: the point he looks at (a trace from
*  his seat's eye along his view) is where the gun turns to, at the type's traverse and elevation rates and within the gun's limits
*  (controllers 0 and 1). The turret's guns fire where the gun points: attack the first (the tank's cannon), attack2 the second (its
*  coaxial MG). A commander's own gun (the tank's pintle MG) fires along his view, within its elevation. Passengers fire nothing.
*  The cannon: a shell on an arc (its own flight, CH9VehShell), TSExplosion where it lands (the Mech rocket's falloff: whole to a
*  quarter of the radius), a reload, the fire sequence, a flash, smoke and the shake for the crew and those near. MGs: hitscan
*  rounds with a spread, tracers, decals.
*
*  DAMAGE. A hit lands on the facing it came from (h9veh::HitFacing: a bullet's way, else the inflictor's place; splash from above
*  on the rear); that facing's armour takes it, then the hull. Bullets and blades do the type's bulletScale (0.10). Skins show the
*  damage (under two thirds, under a third of the whole); under a third the fx points smoke and spark, under a fifth of the hull it
*  burns. At hull 0: the explosion (200 within 300), the crew put out and killed (key "crewdies" 0: only put out), the wreck model
*  for "wrecktime" seconds (60), then gone. Repair: the server command h9_veh_repair (the plugins' Sapper's Torch).
*
*  FOR THE PLUGINS (they meet this code only through entities, keys, pev fields and server commands; never code):
*    spawn          create_entity("h9_veh_tank" | "h9_veh_apc" | "h9_veh_truck"), its origin and angles, then the keys and spawn:
*                   side 1|2 (0 neutral: anyone enters, the neutral paint), steal 0|1, crewdies 1|0, wrecktime 60, and the design's
*                   hooks for the factory (8.9): hull, plates "F S R", power, weight, maxweight, design (a name kept for the plugin)
*    pev fields     team the side; iuser1 the type (1 tank, 2 APC, 3 truck); iuser2 the seats taken, a bit each; iuser3 1 once a wreck;
*                   health the hull and armour left, max_health their whole, armorvalue the armour left; fuser2 the speed, fuser3
*                   the top speed; enemy the last player who hurt it (its killer, once a wreck); euser1..4 the players in seats 1..4;
*                   movedir a gunner who can be shot (his chest in the world; 0 0 0 nobody): what a bot with a rifle aims at;
*                   playerclass the AI soldier at the turret's gun (his entity; h9_veh_aigunner <vehicle> <entity|0>), 0 none
*    commands       h9_veh_board <player> <vehicle> [seat 1..8], h9_veh_leave <player>, h9_veh_repair <vehicle> <amount>,
*                   h9_veh_remove <vehicle>, h9_veh_deploy <vehicle> <0|1>, h9_veh_list, h9_veh_driver <vehicle> <player|0|-1>
*  Strategy's second M3 pass (st_build's command truck, st_factory's designs): the key "top" (the design's chassis top speed, when the
*  design is on another chassis than the type's own: a light or heavy tank on h9_veh_tank); h9_veh_deploy holds any type still (the
*  command truck has no deployed sequence); h9_veh_driver keeps the driver's seat for one player (the commander: pev iuser4 holds it,
*  0 anyone, -1 nobody), and nobody else is seated there by +use, a seat key or h9_veh_board.
*  The models, sprites and sounds are precached only on a Strategy map (h9_st_, as the Sapper's Torch) or when the map itself places
*  one; a vehicle spawned anywhere else removes itself. Every sound is used only when its file is on disk (sound/h9/vehicles/).
***/
#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "ts_weapon_info.h" // TS_StrategyToolsHere
#include "monsters.h"
#include "weapons.h"
#include "player.h"
#include "gamerules.h"
#include "game.h"     // friendlyfire
#include "decals.h"
#include "ts_utils.h" // TSExplosion
#include "ts_gamerules.h" // TSGameRules: the sides' models
#include "ts_weapons.h"   // TSHeldType, TSDrawAgain
#include "h9_gore.h"  // H9Gore_Burst
#include "h9_vehicle.h"
#include "h9_towerman.h"
#include "pm_shared.h" // OBS_IN_EYE
#include "h9_vehicle_calc.h"
#include "h9_vehicle_move.h" // the movement, shared with the driver's client, which predicts it
#include "h9_vehicle_drive.h" // the AI's driving: the drive net, the way, the pilot (h9_vehicle_ai.h; mp.dll change 95)
#include "h9_heli_pilot.h" // the AI who flies one (8.11.8); its half of CH9Vehicle is h9_heli_ai.h, at this file's end
#include "h9_heli_move.h" // the helicopter's flight (DRIVE_AIR; mp.dll change 115); its half of CH9Vehicle is h9_heli_server.h, at this file's end
#include "usercmd.h"
#include "in_buttons.h"
#include "h9_farspot.h" // H9: places past 4096 units

#include <math.h>
#include <stdio.h>
#include <string.h>
#define H9UINFO_SERVER
#include "h9_uinfo.h" // the one-flag userinfo keys, packed in _h9f or not

using namespace h9veh;

#define H9VEH_EXIT_GAP 20.0f      // between the hull and a player who gets out
#define H9VEH_RIDE_THINK 0.02f    // the think while crewed or moving
#define H9VEH_IDLE_THINK 0.1f     // at rest, empty
#define H9VEH_SND_GAP 0.15f       // the least seconds between two changes of one loop's pitch or volume
#define H9VEH_FX_GAP 0.6f         // between two puffs of the damage's smoke and sparks
#define H9VEH_FIRE_GAP 0.35f      // between two flames near death
#define H9VEH_OVERKILL 0.25f      // a last hit this share of the whole hull past what was left leaves no body of the crew whole
#define H9VEH_WRECK_SMOKE 25.0f   // seconds a wreck smokes
#define H9VEH_CRUSH_GAP 0.4f      // the least seconds between two crush hits on one man
#define H9VEH_RAM_GAP 0.5f        // and two rams
#define H9VEH_FELT 2.0f           // a hit doing this much shows its crew where it came from
#define H9VEH_HIT_SOUND 40.0f     // a hit doing this much plays the clang
#define H9VEH_AIM_RANGE 8192.0f
#define H9VEH_EXPLODE_DAMAGE 200.0f // 8.1: at 0 health a vehicle explodes, 200 within 300
#define H9VEH_EXPLODE_RADIUS 300.0f

static cvar_t h9_veh_shell_gib = {"h9_veh_shell_gib", "1", FCVAR_SERVER}; // whom a shell kills bursts: struck by it always, near it mostly; 0: as any blast
static cvar_t h9_veh_hatch_open = {"h9_veh_hatch_open", "1", FCVAR_SERVER}; // the gunners in the hatches of armour and in the helicopter's doors can be shot; 0: not
static cvar_t h9_veh_crew_bodies = {"h9_veh_crew_bodies", "1", FCVAR_SERVER}; // a destroyed vehicle's crew are bodies beside it, some in pieces; 0: all in pieces
static cvar_t h9_veh_seat_notice = {"h9_veh_seat_notice", "1", FCVAR_SERVER}; // a seat's name and keys as a line at every boarding: 1 to everybody, 2 not to a game that shows them as a hint (_h9stn 4), 0 never
static cvar_t h9_veh_tank_reload = {"h9_veh_tank_reload", "5.5", FCVAR_SERVER}; // seconds a tank's cannon takes to load the next shell (1 to 30)
static cvar_t st_tank_blast = {"st_tank_blast", "1", FCVAR_SERVER}; // how strongly a big gun's shot lifts the ground under it (GroundBlast); 0: not
bool H9VehShellGib() { return h9_veh_shell_gib.value != 0; }
int g_iH9VehMsg = 0, g_iH9VehHudMsg = 0, g_iH9BlastMsg = 0, g_iH9VehCrewMsg = 0;
static int s_iSpecMsg = 0; // H9VehSpec: whoever watches a man in a vehicle follows the vehicle (H9Veh_Spectate)
static int s_iFireMsg = 0; // H9VehFire: a gun has fired, for the flash every client draws at its muzzle (cl_dll/h9_vehflash.cpp)
int g_iH9VehStMsg = 0; // H9VehSt: the driver's vehicle as the server has it, for his client's prediction (h9_vehicle_move.h)
static bool s_bServerActive = false; // entities have spawned: nothing more may be precached
// the helicopter's (h9_heli_server.h, at this file's end)
static void H9Heli_Messages();
static void H9Heli_Init();
static void H9Heli_CmdStart(int index, const struct usercmd_s* cmd);

void H9Vehicle_Messages()
{
	g_iH9VehMsg = REG_USER_MSG("H9Veh", -1);
	g_iH9VehHudMsg = REG_USER_MSG("H9VehHud", -1);
	g_iH9VehStMsg = REG_USER_MSG("H9VehSt", -1);
	g_iH9BlastMsg = REG_USER_MSG("H9Blast", -1);
	g_iH9VehCrewMsg = REG_USER_MSG("H9VehCrew", -1);
	s_iFireMsg = REG_USER_MSG("H9VehFire", 13);
	s_iSpecMsg = REG_USER_MSG("H9VehSpec", 7);
	H9Heli_Messages(); // H9HeliSt (h9_heli_server.h)
}
void H9Vehicle_ServerActivate() { s_bServerActive = true; }

// ---- assets ----------------------------------------------------------------------------------------------------------------------

static bool H9VehOnDisk(const char* name)
{
	int length = 0;
	byte* file = LOAD_FILE_FOR_ME((char*)name, &length);
	if (!file)
		return false;
	FREE_FILE(file);
	return true;
}

enum
{
	SND_CANNON,
	SND_RELOAD,
	SND_MG,
	SND_RAMP,
	SND_IMPACT,
	SND_TURRET,
	SND_EXPLODE,
	SND_HIT,
	SND_ARTY_FIRE,
	SND_ARTY_WHISTLE,
	SND_ARTY_IMPACT,
	SND_ARTY_DEPLOY,
	SND_ARTY_RELOAD,
	SND_CRANK,
	SND_CATCH,
	SND_OVERHEAT,
	SND_HEAT_WARN, // the client plays it to the crew (8.9.5); precached here
	SND_COUNT
};
static const char* const s_sndNames[SND_COUNT] = {"h9/vehicles/cannon_fire.wav", "h9/vehicles/cannon_reload.wav",
	"h9/vehicles/mg_vehicle.wav", "h9/vehicles/ramp_motor.wav", "h9/vehicles/shell_impact.wav", "h9/vehicles/turret_traverse.wav",
	"h9/vehicles/vehicle_explode.wav", "h9/vehicles/vehicle_hit.wav", "h9/vehicles/arty_fire.wav", "h9/vehicles/arty_whistle.wav",
	"h9/vehicles/arty_impact.wav", "h9/vehicles/arty_deploy.wav", "h9/vehicles/arty_reload.wav", "h9/vehicles/engine_crank.wav",
	"h9/vehicles/engine_catch.wav", "h9/vehicles/overheat.wav", "h9/vehicles/heat_warn.wav"};

static struct
{
	char map[64];
	bool model[TYPE_COUNT], wreck[TYPE_COUNT];
	bool supplyStand; // the supply lorry's own model is missing: it wears the truck's
	int crates;       // the pieces of what it carried, 0 none
	bool snd[SND_COUNT];
	bool idle[TYPE_COUNT], rev[TYPE_COUNT], move[TYPE_COUNT];
	int smoke, fire, boom, beam, flash, steam, trackPiece;
	const char* shell;
} s_a;

// The level is over: the next one precaches them again, also when it is the same map (a restart).
void H9Vehicle_ServerDeactivate()
{
	s_bServerActive = false;
	s_a.map[0] = 0;
}

static const char* SoundIf(bool on, const char* name) { return on ? name : NULL; }

// Everything a vehicle needs, once a map: on a Strategy map from PrecacheAllTSWeapons, else when the map places one.
// The side's default player model (mp_teammodels, the first of its list): what an AI at the wheel or the gun looks like. Any number of sides.
static int s_iSideModel[TS_MAX_TEAMS + 1];
static char s_szSideModel[TS_MAX_TEAMS + 1][160];
int H9Vehicle_SideModel(int side) { return side >= 1 && side <= TS_MAX_TEAMS ? s_iSideModel[side] : 0; }
const char* H9Vehicle_SideModelName(int side) { return H9Vehicle_SideModel(side) ? s_szSideModel[side] : ""; }
static void PrecacheSideModels()
{
	for (int side = 1; side <= TS_MAX_TEAMS; side++)
	{
		s_iSideModel[side] = 0;
		const char* name = TSGameRules ? TSGameRules->m_teamModels[side - 1][0] : "";
		char path[160];
		snprintf(path, sizeof(path), "models/player/%s/%s.mdl", name, name);
		if (*name && H9VehOnDisk(path))
		{
			s_iSideModel[side] = PRECACHE_MODEL((char*)STRING(ALLOC_STRING(path)));
			snprintf(s_szSideModel[side], sizeof(s_szSideModel[side]), "%s", path);
		}
	}
}

void H9Vehicle_Precache()
{
	const char* map = STRING(gpGlobals->mapname);
	if (strcmp(s_a.map, map ? map : "") == 0)
		return;
	memset(&s_a, 0, sizeof(s_a));
	snprintf(s_a.map, sizeof(s_a.map), "%s", map ? map : "");
	PrecacheSideModels();
	H9TowerMan_Precache();
	for (int i = TYPE_NONE + 1; i < TYPE_COUNT; i++)
	{
		if (!HasRow(i))
			continue;
		const Type& t = TypeOf(i);
		if ((s_a.model[i] = H9VehOnDisk(t.model)))
			PRECACHE_MODEL((char*)t.model);
		if ((s_a.wreck[i] = H9VehOnDisk(t.wreck)))
			PRECACHE_MODEL((char*)t.wreck);
		char path[128];
		snprintf(path, sizeof(path), "sound/%s", t.sndIdle);
		if ((s_a.idle[i] = H9VehOnDisk(path)))
			PRECACHE_SOUND((char*)t.sndIdle);
		snprintf(path, sizeof(path), "sound/%s", t.sndRev);
		if ((s_a.rev[i] = H9VehOnDisk(path)))
			PRECACHE_SOUND((char*)t.sndRev);
		snprintf(path, sizeof(path), "sound/%s", t.sndMove);
		if ((s_a.move[i] = H9VehOnDisk(path)))
			PRECACHE_SOUND((char*)t.sndMove);
	}
	if (!s_a.model[TYPE_SUPPLY] && s_a.model[TYPE_TRUCK])
	{
		s_a.supplyStand = s_a.model[TYPE_SUPPLY] = true;
		s_a.wreck[TYPE_SUPPLY] = s_a.wreck[TYPE_TRUCK];
	}
	s_a.crates = H9VehOnDisk("models/woodgibs.mdl") ? PRECACHE_MODEL("models/woodgibs.mdl") : 0;
	for (int i = 0; i < SND_COUNT; i++)
	{
		char path[128];
		snprintf(path, sizeof(path), "sound/%s", s_sndNames[i]);
		if ((s_a.snd[i] = H9VehOnDisk(path)))
			PRECACHE_SOUND((char*)s_sndNames[i]);
	}
	for (const char* name : {"heli_turbine", "heli_rough", "heli_start", "heli_stop", "heli_alarm"}) // the clients play them (cl_dll/h9_helifx.cpp)
	{
		char path[128];
		snprintf(path, sizeof(path), "sound/h9/vehicles/%s.wav", name);
		if (H9VehOnDisk(path))
			PRECACHE_SOUND((char*)STRING(ALLOC_STRING(path + 6)));
	}
	// TE_SMOKE draws its sprite blended (kRenderTransAlpha) in a dark grey, so the sprite must carry its own alpha (index alpha, as
	// tools\strategy\smoke_sprite.py makes st_smoke.spr and as HL's steam1.spr is). TS's black_smoke1.spr is additive: blended, its
	// black background was opaque, a black square round every puff (the first in-game Strategy pictures, 2026-12-19).
	s_a.smoke = PRECACHE_MODEL((char*)(H9VehOnDisk("sprites/h9/st_smoke.spr") ? "sprites/h9/st_smoke.spr" : "sprites/steam1.spr"));
	s_a.fire = PRECACHE_MODEL((char*)(H9VehOnDisk("sprites/afire.spr") ? "sprites/afire.spr" : "sprites/fire.spr"));
	s_a.boom = PRECACHE_MODEL((char*)"sprites/zerogxplode.spr");
	s_a.steam = H9VehOnDisk("sprites/steam1.spr") ? PRECACHE_MODEL((char*)"sprites/steam1.spr") : s_a.smoke; // an overheated engine's
	PRECACHE_SOUND((char*)"weapons/357_cock1.wav"); // an empty gun's click
	PRECACHE_SOUND((char*)"weapons/rocketfire1.wav"); // the missile launcher's and the rocket pod's
	s_a.beam = PRECACHE_MODEL((char*)"sprites/laserbeam.spr");
	s_a.flash = PRECACHE_MODEL((char*)(H9VehOnDisk("sprites/muzzleflash2.spr") ? "sprites/muzzleflash2.spr" : "sprites/muzzle1.spr"));
	s_a.shell = H9VehOnDisk("models/h9/mechrocket.mdl") ? "models/h9/mechrocket.mdl" : "models/shrapnel.mdl";
	PRECACHE_MODEL((char*)s_a.shell);
	if (H9VehOnDisk("models/h9/strategy/st_track_piece.mdl"))
		s_a.trackPiece = PRECACHE_MODEL((char*)"models/h9/strategy/st_track_piece.mdl"); // a track shot off (8.22)
}

static bool AssetsHere()
{
	const char* map = STRING(gpGlobals->mapname);
	return s_a.map[0] && strcmp(s_a.map, map ? map : "") == 0;
}

static void Emit(edict_t* ent, int channel, int snd, float vol, float attn, int pitch)
{
	if (snd >= 0 && snd < SND_COUNT && s_a.snd[snd])
		EMIT_SOUND_DYN(ent, channel, s_sndNames[snd], vol, attn, 0, pitch);
}

static Vector V(V3 v) { return Vector(v.x, v.y, v.z); }

// A cvar of the plugins' (st_vehicles registers st_arty_* and st_veh_*: reTS and the GPL plugins meet only through cvars, keys and
// commands), by name; `fallback` while no plugin has registered it (a map with no Strategy plugins, a test).
static float StCvar(const char* name, float fallback)
{
	cvar_t* cv = CVAR_GET_POINTER(name);
	return cv ? cv->value : fallback;
}

// How many sides fight, looked at once a second: 2, but where the plugins say 3 or 4 for this map (st_sides_play; no such cvar: 2).
static void SidesLook()
{
	static float s_next = 0;
	if (gpGlobals->time < s_next && s_next <= gpGlobals->time + 1.5f)
		return;
	s_next = gpGlobals->time + 1.0f;
	SidesSet((int)StCvar("st_sides_play", 2));
}

enum
{
	DEP_TRAVEL, // legs up: it drives
	DEP_DOWN,   // the legs going down
	DEP_SET,    // deployed: it fires
	DEP_UP      // packing up
};
enum
{
	DEPLOY_DONE,   // as asked (or already so)
	DEPLOY_MOVING, // it must stop first
	DEPLOY_BUSY    // halfway (it turned back) or nothing to do
};

// A weapon's time between two shots: the artillery's is st_arty_rate (8.4), the rest their row's.
static float IntervalOf(const Weapon& w)
{
	if (w.kind == WPN_ARTY)
		return Clamp(StCvar("st_arty_rate", w.interval), 1, 120);
	return HeavyCannon(w) ? Clamp(h9_veh_tank_reload.value, 1, 30) : w.interval;
}

// The artillery's deploy time (8.4): st_arty_deploy, else its type's.
static float DeployTimeOf(const Type& t) { return Clamp(StCvar("st_arty_deploy", t.deployTime), 0.5f, 60); }
static V3 W(const Vector& v) { return Make(v.x, v.y, v.z); }

static struct
{
	int tag, msec, buttons;
	bool chase; float over; // the camera his crosshair is of, when it is the one behind the vehicle (AimOfCmd)
} s_cmd[256]; // each player's command as it starts (H9Vehicle_CmdStart)

// ---- the shell -------------------------------------------------------------------------------------------------------------------

// A cannon's shell: it moves itself (noclip, no speed cap), falls by its gravity, and goes off on the first thing a trace along its
// step meets, or after 8 seconds. The blast is TSExplosion's (h9veh: whole to a quarter of the radius, nothing past it).
class CH9VehShell : public CBaseEntity
{
public:
	void Spawn() override
	{
		pev->classname = MAKE_STRING("h9_veh_shell");
		pev->movetype = MOVETYPE_NOCLIP;
		pev->solid = SOLID_NOT;
		pev->takedamage = DAMAGE_NO;
		SET_MODEL(edict(), s_a.shell);
		UTIL_SetSize(pev, g_vecZero, g_vecZero);
		SetThink(&CH9VehShell::Fly);
		pev->nextthink = gpGlobals->time + 0.02f;
		m_flDie = gpGlobals->time + 8.0f;
		m_vecLast = pev->origin;
		m_flLast = gpGlobals->time;
	}
	int ObjectCaps() override { return FCAP_DONT_SAVE; }
	void EXPORT Fly();
	void Detonate(const Vector& at, const Vector& normal, CBaseEntity* pDirect);
	void Bore(const Vector& pivot);

	EHANDLE m_hVehicle; // the vehicle that fired it: its traces pass through it
	EHANDLE m_hAttacker;
	float m_flDamage = 0, m_flRadius = 0, m_flGravity = 0;
	float m_flSplash = -1; // the blast's damage where it is not the shell's own (the Anti-Tank Gun's: little to men near it), -1: the same
	bool m_bGuided = false; // a missile: it turns to where the gun that fired it points
	bool m_bRocket = false; // a missile or a rocket pod's: reactive and cage armour work on it
	EHANDLE m_hSeek;        // an anti-air missile: the helicopter it is after (H9VehSeek)
	SeekFlare m_flare;      //   ... or the flares that drew it off
	float m_flDie = 0;
	Vector m_vecLast;
	float m_flLast = 0;
	// the artillery's shell (8.4): its place worked out from the launch (ArtyAt), so it lands where ArtySolve said; above the sky it
	// flies on unseen and untraced until it is back under it; the whistle near the mark ARTY_WARN before it lands
	void Arc(const Vector& from, const Vector& vel, float flight, const Vector& mark);
	void EXPORT ArcFly();
	bool m_bArc = false, m_bHigh = false, m_bWarned = false;
	Vector m_vecFrom, m_vecVel, m_vecMark;
	float m_flLaunch = 0, m_flFlight = 0;
};
LINK_ENTITY_TO_CLASS(h9_veh_shell, CH9VehShell);
LINK_ENTITY_TO_CLASS(h9_veh_artyshell, CH9VehShell);

// Somebody (or a wall) between the gun's pivot and its muzzle is met first: the shell's first trace starts at the pivot then
void CH9VehShell::Bore(const Vector& pivot)
{
	CBaseEntity* pVehicle = m_hVehicle;
	TraceResult tr;
	UTIL_TraceLine(pivot, pev->origin, dont_ignore_monsters, pVehicle ? pVehicle->edict() : edict(), &tr);
	if (tr.flFraction < 1.0f && !tr.fStartSolid)
		m_vecLast = pivot;
}

void CH9VehShell::Arc(const Vector& from, const Vector& vel, float flight, const Vector& mark)
{
	m_bArc = true;
	pev->classname = MAKE_STRING("h9_veh_artyshell"); // the kill feed's "Artillery"
	m_vecFrom = m_vecLast = from;
	m_vecVel = vel;
	m_vecMark = mark;
	m_flLaunch = gpGlobals->time;
	m_flFlight = flight;
	m_flDie = gpGlobals->time + flight + 4.0f;
	pev->velocity = vel;
	SetThink(&CH9VehShell::ArcFly);
	pev->nextthink = gpGlobals->time + 0.02f;
}

void CH9VehShell::ArcFly()
{
	const float g = GRAVITY * m_flGravity;
	const float t = gpGlobals->time - m_flLaunch;
	const Vector at = V(ArtyAt(W(m_vecFrom), W(m_vecVel), g, t));
	const Vector vel(m_vecVel.x, m_vecVel.y, m_vecVel.z - g * t);
	if (!m_bWarned && t >= m_flFlight - ARTY_WARN)
	{
		m_bWarned = true; // the whistle where it will land, heard by those near it (8.4)
		if (s_a.snd[SND_ARTY_WHISTLE])
		{
			Vector spot = m_vecMark + Vector(0, 0, 64);
			EMIT_AMBIENT_SOUND(edict(), spot, s_sndNames[SND_ARTY_WHISTLE], 1.0f, ATTN_NORM * 0.45f, 0, 96 + RANDOM_LONG(0, 8));
		}
	}
	if (m_bHigh)
	{
		const int contents = UTIL_PointContents(at);
		if (vel.z < 0 && contents != CONTENTS_SKY && contents != CONTENTS_SOLID)
		{
			m_bHigh = false; // back under the sky: seen and traced again
			pev->effects &= ~EF_NODRAW;
			m_vecLast = at;
		}
	}
	else
	{
		TraceResult tr;
		CBaseEntity* pVehicle = m_hVehicle;
		UTIL_TraceLine(m_vecLast, at, dont_ignore_monsters, pVehicle ? pVehicle->edict() : edict(), &tr);
		if (tr.flFraction < 1.0f || tr.fStartSolid)
		{
			if (UTIL_PointContents(tr.vecEndPos + (at - m_vecLast).Normalize() * 4) == CONTENTS_SKY && vel.z > 0)
			{
				m_bHigh = true; // into the sky on its way up: on, unseen, until it comes back down
				pev->effects |= EF_NODRAW;
			}
			else
			{
				CBaseEntity* pHit = tr.pHit && tr.pHit != ENT(0) ? CBaseEntity::Instance(tr.pHit) : NULL;
				Detonate(tr.vecEndPos, tr.vecPlaneNormal, pHit);
				return;
			}
		}
	}
	if (gpGlobals->time >= m_flDie)
	{
		if (m_bHigh)
			UTIL_Remove(this); // it never came down (a roofed map): gone
		else
			Detonate(at, Vector(0, 0, 1), NULL);
		return;
	}
	UTIL_SetOrigin(pev, at);
	pev->velocity = vel; // the client moves it between thinks
	pev->angles = UTIL_VecToAngles(vel);
	m_vecLast = at;
	pev->nextthink = gpGlobals->time + 0.02f;
}

static bool GunPoint(CBaseEntity* pVehicle, Vector& at); // below CH9Vehicle
static bool SmokedNear(CBaseEntity* pFrom); // the gun points at a vehicle in its own smoke
static const float MISSILE_TURN = 1.6f;                  // radians a second a guided missile turns

void CH9VehShell::Fly()
{
	const float dt = Clamp(gpGlobals->time - m_flLast, 0, 0.1f);
	m_flLast = gpGlobals->time;
	TraceResult tr;
	CBaseEntity* pVehicle = m_hVehicle;
	UTIL_TraceLine(m_vecLast, pev->origin, dont_ignore_monsters, pVehicle ? pVehicle->edict() : edict(), &tr);
	if (tr.flFraction < 1.0f || tr.fStartSolid)
	{
		if (UTIL_PointContents(tr.vecEndPos + (pev->origin - m_vecLast).Normalize() * 4) == CONTENTS_SKY)
		{
			UTIL_Remove(this); // the sky: gone, with no blast
			return;
		}
		CBaseEntity* pHit = tr.pHit && tr.pHit != ENT(0) ? CBaseEntity::Instance(tr.pHit) : NULL;
		Detonate(tr.vecEndPos, tr.vecPlaneNormal, pHit);
		return;
	}
	if (gpGlobals->time >= m_flDie)
	{
		Detonate(pev->origin, Vector(0, 0, 1), NULL);
		return;
	}
	pev->velocity.z -= GRAVITY * m_flGravity * dt;
	Vector aim;
	if (m_bGuided && SmokedNear(m_hVehicle))
		m_bGuided = false; // smoke went up round what it was led to: straight on from here
	if (m_bGuided && GunPoint(m_hVehicle, aim) && (aim - pev->origin).Length() > 96)
	{
		const float speed = pev->velocity.Length();
		const Vector now = pev->velocity.Normalize(), to = (aim - pev->origin).Normalize();
		const float angle = acosf(Clamp(DotProduct(now, to), -1, 1));
		if (angle > 0.001f && angle < 1.6f) // past it already: straight on
			pev->velocity = (now + (to - now) * Clamp(MISSILE_TURN * dt / angle, 0, 1)).Normalize() * speed;
	}
	if (m_hSeek != 0 || m_flare.since > 0)
	{
		bool near_ = false;
		Vector vel = pev->velocity;
		CBaseEntity* pTarget = m_hSeek;
		if (H9VehSeek(m_hSeek, m_flare, pev->origin, vel, dt, near_) && near_)
		{
			Detonate(pev->origin, Vector(0, 0, 1), pTarget);
			return;
		}
		pev->velocity = vel;
	}
	pev->angles = UTIL_VecToAngles(pev->velocity);
	m_vecLast = pev->origin;
	pev->nextthink = gpGlobals->time + 0.02f;
}

void CH9VehShell::Detonate(const Vector& at, const Vector& normal, CBaseEntity* pDirect)
{
	SetThink(NULL);
	Vector blast = at + normal * 8;
	MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, blast);
	WRITE_BYTE(TE_EXPLOSION);
	WRITE_COORD(blast.x);
	WRITE_COORD(blast.y);
	WRITE_COORD(blast.z);
	WRITE_SHORT(s_a.boom);
	WRITE_BYTE((int)Clamp(m_flRadius * (m_bArc ? 0.28f : 0.25f), 10, m_bArc ? 140 : 80)); // tenths
	WRITE_BYTE(m_bArc ? 11 : TS_StrategyToolsHere() ? 24 : 15); // the artillery's hangs; Strategy: the others are over in half a second (docs/STRATEGY.txt 10.2k)
	WRITE_BYTE(TE_EXPLFLAG_NOSOUND);
	MESSAGE_END();
	if (m_bArc)
	{
		// the artillery's: a second burst over the first, a column of smoke and earth, the ground shaking for those near
		MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, blast);
		WRITE_BYTE(TE_EXPLOSION);
		WRITE_COORD(blast.x + RANDOM_FLOAT(-30, 30));
		WRITE_COORD(blast.y + RANDOM_FLOAT(-30, 30));
		WRITE_COORD(blast.z + 60);
		WRITE_SHORT(s_a.boom);
		WRITE_BYTE((int)Clamp(m_flRadius * 0.18f, 10, 100));
		WRITE_BYTE(14);
		WRITE_BYTE(TE_EXPLFLAG_NOSOUND | TE_EXPLFLAG_NODLIGHTS);
		MESSAGE_END();
		for (int k = 0; k < 3; k++)
		{
			MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, blast);
			WRITE_BYTE(TE_SMOKE);
			WRITE_COORD(blast.x + RANDOM_FLOAT(-60, 60));
			WRITE_COORD(blast.y + RANDOM_FLOAT(-60, 60));
			WRITE_COORD(blast.z + 20 + k * 50);
			WRITE_SHORT(s_a.smoke);
			WRITE_BYTE((int)Clamp(m_flRadius * 0.15f, 30, 90));
			WRITE_BYTE(6 + k * 2);
			MESSAGE_END();
		}
		UTIL_ScreenShake(blast, 12.0f, 120.0f, 1.2f, m_flRadius * 3.0f);
		Emit(edict(), CHAN_AUTO, SND_ARTY_IMPACT, 1.0f, ATTN_NORM * 0.25f, 92 + RANDOM_LONG(0, 12));
	}
	else
		Emit(edict(), CHAN_AUTO, SND_IMPACT, 1.0f, ATTN_NORM * 0.5f, 95 + RANDOM_LONG(0, 10));
	TraceResult tr;
	UTIL_TraceLine(blast, at - normal * 16, ignore_monsters, edict(), &tr);
	if (tr.flFraction < 1.0f)
		UTIL_DecalTrace(&tr, DECAL_SCORCH1 + RANDOM_LONG(0, 1));
	CBaseEntity* pAttacker = m_hAttacker;
	entvars_t* pevAttacker = pAttacker ? pAttacker->pev : pev;
	// A direct hit does the whole damage to what it struck (a vehicle's middle is far from its side: the splash alone would do half),
	// and the splash then spares it.
	float spared = DAMAGE_NO;
	if (H9VehShellGib())
		H9Gore_Burst(blast, m_flRadius * 0.25f, m_bRocket || m_flSplash >= 0 ? 0.0f : 0.75f, pDirect); // a rocket: only whom it struck
	if (pDirect && pDirect->pev->takedamage != DAMAGE_NO)
	{
		pev->origin = blast; // the facing is worked out from where the shell is
		pDirect->TakeDamage(pev, pevAttacker, m_flDamage, DMG_BLAST | DMG_NEVERGIB);
		spared = pDirect->pev->takedamage;
		pDirect->pev->takedamage = DAMAGE_NO;
	}
	else
		pDirect = NULL;
	TSExplosion(blast, pev, pevAttacker, m_flSplash >= 0 ? m_flSplash : m_flDamage, DMG_BLAST | DMG_NEVERGIB, m_flRadius * 0.25f, m_flRadius);
	if (pDirect && pDirect->pev->takedamage == DAMAGE_NO && pDirect->IsAlive())
		pDirect->pev->takedamage = spared;
	UTIL_Remove(this);
}

// ---- the camera's absence: the vehicle ----------------------------------------------------------------------------------------------

class CH9Vehicle : public CBaseAnimating
{
public:
	void Spawn() override;
	void Precache() override;
	bool KeyValue(KeyValueData* pkvd) override;
	int ObjectCaps() override { return (CBaseAnimating::ObjectCaps() & ~FCAP_ACROSS_TRANSITION) | FCAP_IMPULSE_USE; }
	int Classify() override { return CLASS_MACHINE; }
	int BloodColor() override { return DONT_BLEED; }
	void Use(CBaseEntity* pActivator, CBaseEntity* pCaller, USE_TYPE useType, float value) override;
	bool OnControls(entvars_t* pevTest) override;
	void TraceAttack(entvars_t* pevAttacker, float flDamage, Vector vecDir, TraceResult* ptr, int bitsDamageType) override;
	bool TakeDamage(entvars_t* pevInflictor, entvars_t* pevAttacker, float flDamage, int bitsDamageType) override;
	void OnFreeEntPrivateData() override;
	bool ShouldCollide(CBaseEntity* pOther) override;
	void EXPORT VehThink();

	// for the commands and the client's seat key
	bool Board(CBasePlayer* pPlayer, int seat);
	void Leave(CBasePlayer* pPlayer, bool dead);
	bool SwitchSeat(CBasePlayer* pPlayer, int seat);
	int SeatOfPlayer(CBasePlayer* pPlayer);
	float RepairBy(float amount);
	void RemoveNow();
	int Deploy(bool on); // DEPLOY_*: what came of it (the artillery's takes time, and only stopped)
	bool PersonDrives() { return gpGlobals->time < m_flDroveAt + 4 && Crew(DriverSeat(T())) != NULL; } // so a bot at the gun does not lower the legs
	void SetMarks(int n, const int* slot, const int* kind, const Vector* at);
	bool NextTarget(int slot); // the artillery gunner's target: -2 the next, -1 his own aim, else a mark's slot
	int DeployState() const { return m_iDeploy; }
	// heat, ammunition, stalls, weapon groups (8.9.2, 8.9.4 to 8.9.6)
	bool EngineOut() const { return m_bStalled || m_heat.over; } // no drive: stalled or overheated
	Input HeldInput(int buttons, bool driver) const { return InputOf(buttons, driver, m_bDeployed, EngineOut(), m_iTracks); }
	void TrackSet(int side, bool off); // TRACK_LEFT, TRACK_RIGHT (8.22)
	bool TrackHurt(int side, float amount);
	int RearmBy(float share);           // each weapon's ammunition by that share of a full load; how many weapons took any
	bool Restart(bool asked);           // a turn of the starter of a stalled engine
	bool SetGroup(CBasePlayer* pPlayer, int mode); // his seat's weapon groups: 1, 2, 3 both, 0 the next
	unsigned Barred(CBasePlayer* pPlayer);
	void SetDriver(int who);
	void Shove(const Vector& impulse);
	void Pressed(const V3& by, int pusher); // another vehicle's push (h9_vehicle_move.h World::Push): moved so far, up to what it meets
	bool OtherOf(Other& o) const;           // its hull as another vehicle's step meets it
	// the helicopter (DRIVE_AIR): its flight is h9_heli_move.h's, these are h9_heli_server.h's (docs/STRATEGY.txt 8.11)
	bool IsAir() const { return T().drive == DRIVE_AIR; }
	void AirSpawn();
	void AirStep(int player, float dt, const h9heli::Input* ai = NULL);
	void AirSendState();
	void AirFence();
	void AirMen();
	void AirAnimate(float dt);
	void AirSounds();
	bool AirWreckFall();
	void AirHold();
	h9heli::Env AirEnv();
	void AirHeld(bool on, int buttons, float look, bool demo);
	void AirDemo();
	void AirSay(const char* what, float t, const char* tail);
	h9heli::Held m_air;
	// its AI crew (h9_heli_ai.h)
	void AirPilotGoTo(int mode, const Vector& goal, float arrive, float share, float more, bool attack);
	void AirPilotDrive(float dt);
	void AirPilotStatus();
	void AirFlares();
	bool AiMayDecoy(); // the charges are the AI's to use: st_ai_smoke, and no person at the wheel or a gun
	void AiSmoke();
	void PilotMines();
	void PilotCrush(); // a tank's pilot drives over an enemy sentry by its way (st_ai_crush)
	float AirHeight();
	CBaseEntity* AirMan(int seat); // an AI soldier at a seat's own gun
	bool SetAirMan(CBaseEntity* pEntity, int seat);
	void AirGuns(float dt);
	void AirPods();
	template <class F> CBaseEntity* AirTarget(const Vector& eye, float reach, float round, const F& takes);
	// the AI at the wheel (h9_vehicle_ai.h)
	CBaseEntity* AiDriver();
	bool AiAtWheel();
	CBaseEntity* AiMan(); // an AI soldier at the turret's gun
	bool SetAiMan(CBaseEntity* pEntity);
	unsigned SeatsTaken();
	CBaseEntity* RiderAt(int seat);
	bool PilotOn();
	bool SetAiDriver(CBaseEntity* pEntity);
	void PilotGoTo(const Vector& goal, float arrive, float share);
	void PilotSet(int state);
	void PilotStatus();
	bool IsWreck() const { return m_bWreck; }
	void HurtFrom(const Vector& from, float damage);
	void Clang(); // the metal sound of a hit, a wreck's too
	bool SeatOpen(int seat) const; // its rider can be hurt (8.1)
	int StruckRider(const Vector& start, const Vector& end, float& share, bool& head); // the seat whose rider the round's way strikes first, -1 none
	bool RiderFrom(int seat, const Vector& eye, const edict_t* pIgnore, Vector& at);
	CBasePlayer* CrewAt(int seat) { return Crew(seat); }
	int Kind() const { return m_iType; }
	bool Smoked() const; // in its own smoke (its flares): nothing locks on or lays on it
	bool Decoy(CBasePlayer* pPlayer);
	void Threaten(bool missile, float share); // for its crew's HUD: something locks on to it (share 0..1), a missile is after it; held 0.4 s
	const Type& T() const { return m_bMounts ? m_own : TypeOf(m_iType); }
	Vector AimPoint() const { return m_vecAim; } // where the turret's gun points (a guided missile flies to it)
	float Speed() const { return m_mo.speed; }
	Vector Velocity() const;

private:
	CBasePlayer* Crew(int seat);
	unsigned Occupied();
	Mat Rot() const { return Rotation(m_flPitch, m_flYaw, m_flRoll); }
	Vector World(V3 local) const { return V(ToWorld(W(pev->origin), m_flPitch, m_flYaw, m_flRoll, local)); }
	Vector WorldDir(V3 dir) const { return V(Apply(Rot(), dir)); }
	V3 LocalDir(const Vector& dir) const { return ApplyInverse(Rot(), W(dir)); }
	void SendSeat(CBasePlayer* pPlayer, int seat);
	void SendHud(int seat, bool force);
	void SendCrew();
	void PlaceCrew();
	void Drive(float dt);
	void Settle(float dt);
	// the movement is h9_vehicle_move.h's, which the driver's client runs too (it predicts his vehicle): see "movement" below
	friend struct CH9VehWorld;
	Body GetBody() const;
	void SetBody(const Body& b);
	void HoldBody(const Body& b);
	void StepBody(const Input& in, float dt);
	void AfterStep(float dt);
	void DriverNow();
	void DriverCmd(CBasePlayer* pDriver);
	void PackByKeys(CBasePlayer* pDriver, int buttons, float dt);
	void SendState();
	void FitBox();
	void CrushPrep(float dt);
	void CrushDone();
	void RunOverSentry(int ent, float speed);
	void SentryHurt(float share); // what a sentry driven into costs its hull
	bool FriendlyMan(CBaseEntity* p); // one of its own side whom mp_friendlyfire 0 spares
	void Ram(CH9Vehicle* pOther, const Vector& normal);
	void Aim(float dt);
	void AimArty(float dt);
	void AimSeats(float dt);
	Vector AimedAt(CBasePlayer* p, const Vector& seatEye, const Vector& pivot, float nearest, int monsters, bool* hit = NULL);
	const Swivel* SwivelOfGun(const Weapon& w) const;
	void DeployTick();
	void Say(CBasePlayer* pPlayer, const char* text);
	void FireArty(int weapon, CBasePlayer* pShooter);
	void SendFire(const Weapon& w, const Vector& muzzle, const Vector& dir);
	bool Spend(int weapon, CBasePlayer* pShooter);
	void HeatAndEngine(float dt);
	void Overheated();
	void Weapons();
	void Fire(int seat, int weapon, CBasePlayer* pShooter);
	void FireCannon(const Weapon& w, const Vector& muzzle, const Vector& pivot, const Vector& dir, CBasePlayer* pShooter);
	void FireMg(const Weapon& w, const Vector& muzzle, const Vector& dir, CBasePlayer* pShooter, int weapon);
	void Animate(float dt);
	void Sounds();
	void StopSounds();
	void Effects();
	void UpdateFields();
	void ReactiveBurst(int facing);
	void DecoyThink();
	void Destroy(entvars_t* pevKiller);
	void WreckThink();
	void PlayerFree(CBasePlayer* pPlayer);
	bool ExitSpot(int seat, Vector& spot, CBasePlayer* pPlayer = NULL);
	bool StandAt(Vector& stand, edict_t* pIgnore);
	void FreeMen(); // men on foot its box now holds (it turned, it moved onto them): put beside it

	int m_iType = TYPE_NONE;
	Type m_own = {};         // the type with its design's weapons in its slots (the key "mounts"), when m_bMounts
	bool m_bMounts = false;
	int m_iMounts[MOUNT_SLOTS] = {MOUNT_OWN, MOUNT_OWN, MOUNT_OWN};
	Health m_h;
	int m_iTracks = 0;               // the tracks shot off (8.22)
	float m_flTrackHurt[2] = {0, 0}; // what each has taken
	Plating m_plating = {};
	int m_iPlatingKey = PLATE_STEEL, m_iDecoysKey = 0;
	Decoys m_decoys = {0, 0, 0, -1, 0};
	float m_flOver = 0; // how far the last hit went past what was left
	float m_flSmokeUntil = -1, m_flNextDecoy = 0, m_flNextSmoke = 0;
	AiHurt m_aiHurt = {0, -100};       // what it took lately, and toward where that came from: an AI driver's smoke
	Vector m_vecHurtFrom = g_vecZero;
	int m_iHurt = 0, m_iHurtYaw = 0; // the last hit's number (1 to 255, round) and where it came from, 256ths of the circle
	float m_flAiSmokeAt = 0;
	float m_flCrushLook = 0; // when its pilot looks for a sentry to drive over next
	unsigned m_uMineSum = 0;           // the mines known as it last looked at its way (PilotMines)
	float m_flLockUntil = -1, m_flLockShare = 0, m_flMissileUntil = -1;
	float m_flTop = 400;
	Turret m_tu;
	Turret m_sw[MAX_VEH_SEATS]; // each seat's own gun that turns (SwivelOf); it keeps its last aim when its man leaves
	Motion m_mo;
	float m_flYaw = 0, m_flPitch = 0, m_flRoll = 0;
	float m_flTargetPitch = 0, m_flTargetRoll = 0;
	float m_flZ = 0, m_flFall = 0;
	float m_flGround[4] = {0, 0, 0, 0};
	bool m_bGrounded = true;
	float m_flLastThink = 0;
	// the driver's commands (each steps the vehicle by its own length) and the server's word to his client
	EHANDLE m_hCmdDriver;       // the driver the three below are about
	float m_flCmdBudget = 0;    // seconds of his commands it will still step: it fills with the server's own time
	int m_iCmdTag = 0;          // the tag of the last command of his it stepped (0 none yet)
	int m_iSentTag = -1;        // the tag H9VehSt last went with
	float m_flSentAt = 0;
	int m_nCmds = 0;            // his commands since the last think
	float m_flSilent = 0;       // seconds of thinks with none
	float m_flAskedOff = 0;     // seconds the driver has held W or S with its legs down (PackByKeys)
	float m_flDroveAt = -100;   // when a person at its wheel last held W or S
	float m_flNextBreak = 0;    // the next crush of what it struck
	float m_flLost = 0, m_flLostAt = 0; // the speed lost against a wall lately, for its sound
	// keys
	int m_iSide = 0;
	bool m_bSteal = false;
	bool m_bCrewDies = true;
	float m_flWreckTime = 60;
	float m_flHullKey = 0, m_flPowerKey = 0, m_flWeightKey = 0, m_flMaxWeightKey = 0;
	float m_flTopKey = 0; // the design's chassis top speed (st_factory: a light or heavy tank on the tank type)
	int m_iPlatesKey[3] = {-1, -1, -1};
	string_t m_iszDesign = 0;
	// crew
	EHANDLE m_hCrew[MAX_VEH_SEATS];
	int m_iHeld[MAX_VEH_SEATS] = {}; // the weapon each held as he got in: in his hands again as he gets out
	int m_iLastButtons[MAX_VEH_SEATS] = {};
	bool m_bUsePressed[MAX_VEH_SEATS] = {};
	int m_iCrewSent[MAX_VEH_SEATS] = {}; // what H9VehCrew last said of each seat, and when it says it again
	float m_flCrewSent = 0;
	float m_flEntered[MAX_VEH_SEATS] = {};
	float m_flNextHud[MAX_VEH_SEATS] = {};
	int m_iHudSum[MAX_VEH_SEATS] = {};
	// weapons
	float m_flNextFire[MAX_VEH_WEAPONS] = {};
	float m_flReloadAt[MAX_VEH_WEAPONS] = {};
	int m_iRounds[MAX_VEH_WEAPONS] = {};
	Vector m_vecAim = g_vecZero; // where the turret's gun points (the HUD's mark)
	// the artillery (8.4): its deploy, the side's marks it may fire at (h9_veh_marks), the gunner's target and the arc to it
	int m_iDeploy = 0;               // DEP_*
	float m_flDeployAt = 0, m_flDeployTime = 0;
	int m_nMarks = 0;
	int m_iMarkSlot[8] = {}, m_iMarkKind[8] = {};
	Vector m_vecMarks[8];
	int m_iTarget = -1;              // -1 the gunner's own aim, else a mark's slot
	Vector m_vecTarget = g_vecZero;
	ArtyShot m_shot;
	bool m_bLaid = false;            // the gun is laid on the arc (fire)
	int m_iArtyButtons = 0;          // the gunner's buttons last think (attack2 picks the next target)
	// heat, ammunition, stalls, weapon groups (8.9.2, 8.9.4 to 8.9.6)
	Heat m_heat;
	int m_iAmmo[MAX_VEH_WEAPONS] = {};
	bool m_bStalled = false;
	float m_flStallUntil = 0;        // no restart before this (st_veh_stall_time)
	float m_flNextCrank = 0;
	float m_flNextSteam = 0;
	int m_iGroup[MAX_VEH_SEATS] = {}; // each seat's mode (GROUP_*; 0 is the first)
	float m_flHeatOutKey = 0;        // the design's heat out a second (st_factory: its chassis and engine), 0 the type's
	float m_flStallKey = -1;         // its engine's stall chance in percent, -1 the Standard's 5
	float m_flThrottleKey = 0;       // its engine's throttle heat factor (2 for a Performance engine), 0 one
	float m_flNextSay = 0;
	// damage
	Vector m_vecHitFrom = g_vecZero;
	float m_flHitTime = -1;
	float m_flNextSparks = 0, m_flNextClang = 0;
	EHANDLE m_hLastAttacker;
	bool m_bWreck = false;
	float m_flWreckEnd = 0, m_flWreckSmoke = 0;
	float m_flNextFx = 0, m_flNextFlame = 0;
	// crushing and ramming
	struct Pushed
	{
		EHANDLE ent;
		int solid;
	} m_pushed[16];
	int m_nPushed = 0;
	int m_iCrushEnt[8] = {};
	float m_flCrushKeep = 1; // the speed kept after the men run over in this step
	float m_flCrushAt[8] = {};
	float m_flNextRam = 0;
	// animation
	bool m_bDeployed = false;
	float m_flFireSeqEnd = 0;
	float m_flLandSeqEnd = 0; // a hard landing's bounce (the buggy's)
	int m_iFireSeq = -1;      // the fire sequence playing (the artillery's by the gun's elevation; -1 the type's own)
	float m_flRampEnd = 0;
	float m_flTreadAlong = 0;
	int m_iPhase = 0;
	float m_flNextPhase = 0;
	// sounds
	int m_iEngine = 0; // 0 off, 1 idle, 2 rev
	int m_iEnginePitch = 0, m_iMovePitch = 0;
	float m_flMoveVol = 0;
	bool m_bMoveLoop = false, m_bTurretLoop = false;
	float m_flNextSound = 0;
	float m_flTurnedFor = 0;
	// the AI at the wheel (h9_vehicle_ai.h)
	void PilotDrive(float dt);
	void PilotPlan(const V3& goal, float arrive, float share, bool again);
	void PilotDebug();
	bool AiGunner();
	void AiGunScan();
	float PilotGunAim(float dt);
	bool PilotArtyMark();
	bool ArtyMarkSafe(const Vector& at);
	float m_flArtyLook = 0; // when the AI gunner looks his marks over next
	void PilotGunFire();
	EHANDLE m_hAiTarget;        // the AI gunner's target (h9_vehicle_ai.h)
	float m_flAiScanAt = 0, m_flAiErr = 180, m_flAiLaid = 0, m_flAiDist = 0, m_flAiBlur = 1;
	float m_flWild = 1; // the spread of the shot being fired, times this (an AI gunner at the edge of what the haze lets him see)
	Pilot m_pilot;
	// an AI pilot who flies, and the soldiers at its guns (h9_heli_ai.h)
	h9heli::FlyPilot m_fly;
	EHANDLE m_hAirMen[MAX_VEH_SEATS];
	struct AirGun
	{
		EHANDLE target;
		float scanAt = 0, laid = 0;
	} m_airGun[MAX_VEH_SEATS];
	float m_flAirWarned = 0, m_flAirPodAt = 0, m_flAirHeight = 0, m_flAirHeightAt = 0;
	Vector m_vecAirPod = Vector(1, 0, 0); // the way the pods' rockets leave, fired by a soldier
	void ManFalls(CBaseEntity* pMan, int seat);
	EHANDLE m_hAiMan;           // the AI soldier at the turret's gun (h9_veh_aigunner)
	EHANDLE m_hAiDriver;        // an AI driver that is no player (Strategy's msscript soldier)
	float m_flPilotDebugAt = 0;
};
LINK_ENTITY_TO_CLASS(h9_veh_tank, CH9Vehicle);
LINK_ENTITY_TO_CLASS(h9_veh_apc, CH9Vehicle);
LINK_ENTITY_TO_CLASS(h9_veh_truck, CH9Vehicle);
LINK_ENTITY_TO_CLASS(h9_veh_buggy, CH9Vehicle);
LINK_ENTITY_TO_CLASS(h9_veh_arty, CH9Vehicle);
LINK_ENTITY_TO_CLASS(h9_veh_heli, CH9Vehicle);
LINK_ENTITY_TO_CLASS(h9_veh_gunship, CH9Vehicle);
LINK_ENTITY_TO_CLASS(h9_veh_vtol, CH9Vehicle);
LINK_ENTITY_TO_CLASS(h9_veh_supply, CH9Vehicle);

static CH9Vehicle* VehicleOf(CBaseEntity* pEntity)
{
	if (!pEntity || TypeByClassname(STRING(pEntity->pev->classname)) == TYPE_NONE)
		return NULL;
	return static_cast<CH9Vehicle*>(pEntity);
}

// ---- the vehicles on the map, for hull against hull (h9_vehicle_move.h Others; mp.dll change 140) ------------------------------------
// Every vehicle and wreck, as it spawned (a handle each: a removed one drops out). A step's own traces leave them out (s_pTracing,
// ShouldCollide), so the engine's boxes square to the map stop nothing of another vehicle's; the step meets their true hulls instead.
#define H9VEH_LIST 128
static EHANDLE s_vehList[H9VEH_LIST];
static int s_nVehList = 0;
static CBaseEntity* s_pTracing = NULL; // the vehicle whose step's trace runs now: no other vehicle is in it

static void ListVehicle(CBaseEntity* pVehicle)
{
	int n = 0;
	for (int i = 0; i < s_nVehList; i++)
	{
		CBaseEntity* p = s_vehList[i];
		if (p && p != pVehicle)
			s_vehList[n++] = p;
	}
	if (n < H9VEH_LIST)
		s_vehList[n++] = pVehicle;
	for (int i = n; i < s_nVehList; i++)
		s_vehList[i] = NULL;
	s_nVehList = n;
}

static int OthersOfVehicles(const CBaseEntity* self, const V3& at, float reach, Other* out, int max);

// A Strategy building, frame or barricade the vehicles meet by its footprint (st_build's pev vuser1), not by its box square to the
// map: solid, standing (no wreck), an st_building or the MG Tower's turret.
bool H9Veh_Footprinted(const edict_t* e)
{
	if (!e || e->free || e->v.solid == SOLID_NOT || !(e->v.vuser1.x > 0 && e->v.vuser1.y > 0 && e->v.vuser1.z > 0))
		return false;
	const char* cls = STRING(e->v.classname);
	return (!strcmp(cls, "st_building") && e->v.iuser2 != 3) || !strcmp(cls, "turret");
}

// The engine's filter (ts_worldgun.cpp ShouldCollide) for what a trace touches: a vehicle's or the helicopter's step's own traces pass
// through a footprinted building (the step meets its footprint, Others); everything else meets its box as ever.
static int s_passed[8]; // the enemy sentries this step goes through (CH9VehWorld::PassSentry)
static int s_nPassed = 0;
bool H9Veh_StepPasses(edict_t* pentTouched, edict_t* pentOther)
{
	if (!s_pTracing || !pentOther || pentOther != s_pTracing->edict())
		return false;
	for (int i = 0; i < s_nPassed; i++)
		if (pentTouched == INDEXENT(s_passed[i]))
			return true;
	return H9Veh_Footprinted(pentTouched);
}

// A standing sentry of Strategy's (st_sentry.sma: classname "turret", iuser1 its kind, 11) that `side`'s vehicles run over: the other side's,
// while st_sentry_crush is 1 (the plugin registers it, so it is 0 in every other mode; mp.dll change 161).
#define H9VEH_KIND_SENTRY 11
// A standing sandbag line of the other side's (st_build's st_building of kind 6), which tanks run over while st_sandbag_crush is 1 (the plugin
// registers it; mp.dll change 167). A map's own piece that is nobody's stays a wall.
#define H9VEH_KIND_SANDBAGS 6
static bool RunsOverBags(int side, const edict_t* e)
{
	return side > 0 && e && !e->free && e->v.iuser1 == H9VEH_KIND_SANDBAGS && e->v.takedamage != DAMAGE_NO && e->v.team > 0 && e->v.team != side &&
		H9Veh_Footprinted(e) && !strcmp(STRING(e->v.classname), "st_building") && StCvar("st_sandbag_crush", 0) != 0;
}
static bool RunsOver(int side, const edict_t* e)
{
	if (RunsOverBags(side, e))
		return true;
	return side > 0 && e && !e->free && e->v.iuser1 == H9VEH_KIND_SENTRY && e->v.solid != SOLID_NOT && e->v.takedamage != DAMAGE_NO && e->v.team > 0 &&
		e->v.team != side && !strcmp(STRING(e->v.classname), "turret") && StCvar("st_sentry_crush", 0) != 0;
}
#define H9VEH_SENTRIES 64
static int s_sentries[H9VEH_SENTRIES]; // every standing sentry's index, found with the set pieces below; asked again (RunsOver) at each use
static int s_nSentries = 0;
// the guns of buildings that hurt a tank: the MG Tower while st_tower_armour is 1, the Anti-Tank Gun (st_field.inc ST_KIND_*, their pev iuser1)
#define H9VEH_KIND_TOWER 5
#define H9VEH_KIND_ATGUN 19
#define H9VEH_GUNS 32
static int s_guns[H9VEH_GUNS];
static int s_nGuns = 0;

// The map's set pieces as hulls (h9_vehicle_move.h PropOther; mp.dll change 144): every st_prop of the table and every standing tank
// trap (st_building of kind 8, not a wreck); and every solid building, frame and barricade with its footprint (BuildingOther, st_build's
// pev vuser1; mp.dll change 148). Found four times a second over all the edicts (a building goes up or comes down in that time).
#define H9VEH_STATICS 512
static Other s_statics[H9VEH_STATICS];
static int s_staticSide[H9VEH_STATICS]; // a Strategy building's team (0: nobody's), -1: the map's own set piece
static int s_nStatics = 0;
static float s_staticsAt = -1;
// The mines an AI's vehicles go round (st_mines.sma: classname "st_mine", iuser4 'MINE'; mp.dll change 162): those iuser1 names a side for, a bit
// each (1 << side), because one of its people saw it. Its own side's never go off under it. s_mineSum changes when a side gets to know of one.
#define H9VEH_MINE 0x4D494E45
#define H9VEH_MINES 64
struct KnownMine { Other o; unsigned sides; };
static KnownMine s_mines[H9VEH_MINES];
static int s_nMines = 0;
static unsigned s_mineSum = 0;
static void ListStatics()
{
	if (s_staticsAt >= 0 && gpGlobals->time >= s_staticsAt && gpGlobals->time < s_staticsAt + 0.25f)
		return;
	s_staticsAt = gpGlobals->time;
	s_nStatics = 0;
	s_nSentries = 0;
	s_nGuns = 0;
	s_nMines = 0;
	s_mineSum = 0;
	SidesLook();
	for (int i = gpGlobals->maxClients + 1; i < gpGlobals->maxEntities && s_nStatics < H9VEH_STATICS; i++)
	{
		edict_t* e = INDEXENT(i);
		if (!e || e->free || !e->pvPrivateData || (e->v.flags & FL_KILLME) || !e->v.model)
			continue;
		const char* cls = STRING(e->v.classname);
		if (e->v.iuser4 == H9VEH_MINE)
		{
			if (e->v.iuser1 && s_nMines < H9VEH_MINES && !strcmp(cls, "st_mine"))
			{
				KnownMine& m = s_mines[s_nMines++];
				m.o = Other();
				m.o.origin = W(e->v.origin);
				m.o.halfLength = m.o.halfWidth = 14;
				m.o.height = 60; // (never driven over as a kerb is)
				m.o.ent = i;
				m.sides = (unsigned)e->v.iuser1;
				s_mineSum = s_mineSum * 16777619u ^ ((unsigned)i * 8191u + (unsigned)(int)e->v.origin.x * 131u + (unsigned)(int)e->v.origin.y * 7u + m.sides);
			}
			continue;
		}
		if (s_nSentries < H9VEH_SENTRIES && ((e->v.iuser1 == H9VEH_KIND_SENTRY && !strcmp(cls, "turret")) || (e->v.iuser1 == H9VEH_KIND_SANDBAGS && !strcmp(cls, "st_building"))))
			s_sentries[s_nSentries++] = i;
		if ((e->v.iuser1 == H9VEH_KIND_TOWER || e->v.iuser1 == H9VEH_KIND_ATGUN) && s_nGuns < H9VEH_GUNS && !strcmp(cls, "turret"))
			s_guns[s_nGuns++] = i;
		const bool prop = !strcmp(cls, "st_prop"), trap = !strcmp(cls, "st_building") && e->v.iuser1 == 8 && e->v.iuser2 != 3;
		s_staticSide[s_nStatics] = prop ? -1 : e->v.team;
		if ((prop || trap) && PropOther(STRING(e->v.model), W(e->v.origin), e->v.angles, i, s_statics[s_nStatics]))
			s_nStatics++;
		else if (H9Veh_Footprinted(e) && BuildingOther(W(e->v.origin), e->v.angles, e->v.vuser1, i, s_statics[s_nStatics]))
			s_nStatics++;
	}
}

// The buildings on the drive net (h9_vehicle_ai.h PilotPlan): a pilot's way goes round those of its own side and nobody's from the start;
// the other side's it finds by meeting them, as it cannot know them. Set again only when what stands has changed.
struct MetBuilding { int ent; unsigned sides; V3 at; };
static MetBuilding s_met[64]; // the other side's buildings an AI's vehicle ran into: its side knows them from then on
static int s_nMet = 0;
static void PilotMet(int ent, int side)
{
	for (int i = 0; i < s_nStatics; i++)
	{
		if (s_statics[i].ent != ent || !IsSide(side))
			continue;
		for (int k = 0; k < s_nMet; k++)
			if (s_met[k].ent == ent && Dist2D(s_met[k].at, s_statics[i].origin) < 1.0f)
			{
				s_met[k].sides |= 1u << side;
				return;
			}
		MetBuilding& m = s_met[s_nMet < 64 ? s_nMet++ : ent & 63];
		m.ent = ent;
		m.sides = 1u << side;
		m.at = s_statics[i].origin;
		return;
	}
}
static unsigned MetBy(const Other& o)
{
	for (int k = 0; k < s_nMet; k++)
		if (s_met[k].ent == o.ent && Dist2D(s_met[k].at, o.origin) < 1.0f)
			return s_met[k].sides;
	return 0;
}
static void BuildingsOnNet(const DriveNet& net)
{
	static unsigned s_sig = 0;
	static const DriveNet* s_net = NULL;
	ListStatics();
	unsigned sig = (unsigned)net.Count() * 31u + 17u;
	for (int i = 0; i < s_nStatics; i++)
		if (s_staticSide[i] >= 0)
			sig = sig * 16777619u ^ ((unsigned)s_statics[i].ent * 8191u + (unsigned)(int)s_statics[i].origin.x * 131u + (unsigned)(int)s_statics[i].origin.y * 7u + (unsigned)(int)s_statics[i].yaw + MetBy(s_statics[i]) * 524287u);
	sig = sig * 16777619u ^ s_mineSum;
	if (sig == s_sig && s_net == &net && (net.shut.size() == net.links.size()))
		return;
	s_sig = sig;
	s_net = &net;
	std::vector<DriveNet::Block> list;
	for (int i = 0; i < s_nStatics; i++)
	{
		if (s_staticSide[i] < 0 || s_statics[i].height < 34.0f)
			continue; // the map's own pieces are in its net already; a pad is driven over
		DriveNet::Block b;
		b.o = s_statics[i];
		b.sides = IsSide(s_staticSide[i]) ? (1u << s_staticSide[i]) | MetBy(s_statics[i]) : ~0u;
		list.push_back(b);
	}
	for (int i = 0; i < s_nMines; i++)
	{
		DriveNet::Block b;
		b.o = s_mines[i].o;
		b.sides = s_mines[i].sides;
		b.soft = true;
		list.push_back(b);
	}
	net.SetBlocks(list.empty() ? NULL : &list[0], (int)list.size(), PILOT_ROUND);
}

// The vehicles whose hulls may come within `reach` of `at`, but `self`'s, nearest first (h9_vehicle_move.h World::Others); then the
// map's set pieces near it while there is room.
static int OthersNear(const CBaseEntity* self, const V3& at, float reach, Other* out, int max)
{
	const int vehicles = OthersOfVehicles(self, at, reach, out, max);
	ListStatics();
	int n = vehicles;
	for (int i = 0; i < s_nStatics && n < max && n < MAX_OTHERS; i++)
	{
		const Other& o = s_statics[i];
		const float d = sqrtf((o.origin.x - at.x) * (o.origin.x - at.x) + (o.origin.y - at.y) * (o.origin.y - at.y));
		if (d <= reach + sqrtf(o.halfLength * o.halfLength + o.halfWidth * o.halfWidth) && fabsf(o.origin.z - at.z) <= 512.0f)
			out[n++] = o;
	}
	return n;
}

static int OthersOfVehicles(const CBaseEntity* self, const V3& at, float reach, Other* out, int max)
{
	int n = 0;
	float dist[MAX_OTHERS];
	if (max > MAX_OTHERS)
		max = MAX_OTHERS;
	for (int i = 0; i < s_nVehList; i++)
	{
		CH9Vehicle* p = VehicleOf(s_vehList[i]);
		Other o;
		if (!p || p == self || !p->OtherOf(o))
			continue;
		const float d = sqrtf((o.origin.x - at.x) * (o.origin.x - at.x) + (o.origin.y - at.y) * (o.origin.y - at.y));
		if (d > reach + sqrtf(o.halfLength * o.halfLength + o.halfWidth * o.halfWidth) || fabsf(o.origin.z - at.z) > 512.0f)
			continue;
		// nearest first; past max the farthest drops out
		int k;
		if (n < max)
			k = n++;
		else if (d < dist[max - 1])
			k = max - 1;
		else
			continue;
		while (k > 0 && dist[k - 1] > d)
		{
			out[k] = out[k - 1];
			dist[k] = dist[k - 1];
			k--;
		}
		out[k] = o;
		dist[k] = d;
	}
	return n;
}

// The AI pilot's traffic (h9_vehicle_drive.h Sense::Vehicles; mp.dll change 141): the vehicles as OthersNear has them, and the living
// men on foot of `self`'s side near it (players and msscript soldiers) as boxes 40 across.
static int TrafficNear(CBaseEntity* self, const V3& at, float reach, Other* out, int max)
{
	// the vehicles, then the nearest of what stands (in a base more stands within its reach than there is room for), four places left for men
	int n = OthersOfVehicles(self, at, reach, out, max);
	ListStatics();
	float far = -1;
	for (int last = -1; n < max - 4 && n < MAX_OTHERS;)
	{
		int best = -1;
		float bd = 0;
		for (int i = 0; i < s_nStatics; i++)
		{
			const Other& o = s_statics[i];
			const float d = Dist2D(o.origin, at) - sqrtf(o.halfLength * o.halfLength + o.halfWidth * o.halfWidth);
			if (d > reach || fabsf(o.origin.z - at.z) > 512.0f || (last >= 0 && (d < far || (d == far && i <= last))))
				continue;
			if (best < 0 || d < bd)
			{
				best = i;
				bd = d;
			}
		}
		if (best < 0)
			break;
		out[n++] = s_statics[best];
		last = best;
		far = bd;
	}
	const int side = self ? (int)self->pev->team : 0;
	if (!IsSide(side))
		return n;
	CBaseEntity* e = NULL;
	while (n < max && (e = UTIL_FindEntityInSphere(e, Vector(at.x, at.y, at.z), reach)) != NULL)
	{
		if (e == self || !e->IsAlive() || (int)e->pev->team != side || e->pev->solid == SOLID_NOT || (e->pev->effects & EF_NODRAW))
			continue;
		if (!e->IsPlayer() && !(e->pev->flags & FL_MONSTER))
			continue;
		Other o;
		o.origin = W(e->pev->origin + Vector(0, 0, e->pev->mins.z));
		o.halfLength = o.halfWidth = 20;
		o.height = 72;
		o.mass = 0.1f;
		o.ent = e->entindex();
		o.side = side;
		o.man = true;
		out[n++] = o;
	}
	return n;
}

bool CH9Vehicle::KeyValue(KeyValueData* pkvd)
{
	const char* key = pkvd->szKeyName;
	const char* value = pkvd->szValue;
	if (FStrEq(key, "side"))
		m_iSide = atoi(value);
	else if (FStrEq(key, "steal"))
		m_bSteal = atoi(value) != 0;
	else if (FStrEq(key, "crewdies"))
		m_bCrewDies = atoi(value) != 0;
	else if (FStrEq(key, "wrecktime"))
		m_flWreckTime = atof(value);
	else if (FStrEq(key, "hull"))
		m_flHullKey = atof(value);
	else if (FStrEq(key, "power"))
		m_flPowerKey = atof(value);
	else if (FStrEq(key, "weight"))
		m_flWeightKey = atof(value);
	else if (FStrEq(key, "maxweight"))
		m_flMaxWeightKey = atof(value);
	else if (FStrEq(key, "top"))
		m_flTopKey = atof(value);
	else if (FStrEq(key, "plates"))
	{
		int f = -1, s = -1, r = -1;
		if (sscanf(value, "%d %d %d", &f, &s, &r) == 3)
		{
			m_iPlatesKey[0] = f;
			m_iPlatesKey[1] = s;
			m_iPlatesKey[2] = r;
		}
	}
	else if (FStrEq(key, "mounts")) // the design's weapon in each slot (WP_*; -1: the type's own gun)
	{
		int w[MOUNT_SLOTS] = {-1, -1, -1};
		if (sscanf(value, "%d %d %d", &w[0], &w[1], &w[2]) == 3)
		{
			m_bMounts = true;
			for (int i = 0; i < MOUNT_SLOTS; i++)
				m_iMounts[i] = w[i] < 0 || w[i] >= WP_COUNT ? MOUNT_OWN : w[i];
		}
	}
	else if (FStrEq(key, "plating")) // the armour's kind (PLATE_*)
		m_iPlatingKey = atoi(value) > PLATE_STEEL && atoi(value) < PLATE_COUNT ? atoi(value) : PLATE_STEEL;
	else if (FStrEq(key, "decoys")) // charges of smoke (a helicopter: flares)
		m_iDecoysKey = atoi(value);
	else if (FStrEq(key, "heatout"))
		m_flHeatOutKey = atof(value);
	else if (FStrEq(key, "stall"))
		m_flStallKey = atof(value);
	else if (FStrEq(key, "throttle"))
		m_flThrottleKey = atof(value);
	else if (FStrEq(key, "design"))
		m_iszDesign = ALLOC_STRING(value);
	else
		return CBaseAnimating::KeyValue(pkvd);
	return true;
}

void CH9Vehicle::Precache()
{
	if (!AssetsHere() && !s_bServerActive)
		H9Vehicle_Precache();
}

void CH9Vehicle::Spawn()
{
	m_iType = TypeByClassname(STRING(pev->classname));
	Precache();
	if (m_iType == TYPE_NONE || !AssetsHere() || !s_a.model[m_iType])
	{
		ALERT(at_error, "%s at %.0f %.0f %.0f: %s; removed\n", STRING(pev->classname), pev->origin.x, pev->origin.y, pev->origin.z,
			!AssetsHere() ? "vehicles are precached only on a Strategy map (h9_st_) or one that places them" : "its model is not on disk");
		UTIL_Remove(this);
		return;
	}
	m_bMounts = m_bMounts && MountWeapons(m_own, m_iType, m_iMounts);
	pev->weapons = m_bMounts ? MountsPacked(m_iMounts) : 0; // for the bots' gunners
	const Type& t = T();
	SET_MODEL(edict(), m_iType == TYPE_SUPPLY && s_a.supplyStand ? TypeOf(TYPE_TRUCK).model : t.model);
	pev->movetype = MOVETYPE_NONE; // it moves itself, in its think
	pev->solid = SOLID_BBOX;
	ListVehicle(this);
	pev->takedamage = DAMAGE_YES;
	SidesLook();
	pev->team = IsSide(m_iSide) ? m_iSide : 0;
	pev->sequence = t.seqIdle >= 0 ? t.seqIdle : 0;
	pev->frame = 0;
	pev->framerate = 1;
	ResetSequenceInfo();
	// the design: the type's stock, with the keys of a factory's design over it (8.9)
	int plates[3] = {t.plates[0], t.plates[1], t.plates[2]};
	for (int i = 0; i < 3; i++)
		if (m_iPlatesKey[i] >= 0)
			plates[i] = m_iPlatesKey[i] > 12 ? 12 : m_iPlatesKey[i];
	HealthInit(m_h, m_flHullKey > 0 ? m_flHullKey : t.hull, plates, PlatePoints(m_iPlatingKey, t.plateArmour));
	m_plating = {};
	m_plating.kind = m_iPlatingKey;
	if (IsAir()) // every helicopter has flares, and they come back in flight; the part gives a ground vehicle smoke
		DecoysInit(m_decoys, m_iDecoysKey > 0 ? m_iDecoysKey : (int)StCvar("st_heli_flares", 2), StCvar("st_heli_flare_time", 20));
	else
		DecoysInit(m_decoys, m_iDecoysKey, 0);
	for (int i = 0; i < MAX_VEH_WEAPONS; i++)
		m_iAmmo[i] = i < t.nWeapons ? t.weapons[i].ammo : 0; // a full load (8.9.4)
	m_flTop = WireTop(DesignTop(m_flTopKey > 0 ? m_flTopKey : t.chassisTop, m_flPowerKey > 0 ? m_flPowerKey : t.power,
		m_flWeightKey > 0 ? m_flWeightKey : t.weight, m_flMaxWeightKey > 0 ? m_flMaxWeightKey : t.maxWeight)); // the wire's eighths
	m_flWreckTime = Clamp(m_flWreckTime, 1, 3600);
	m_flYaw = pev->angles.y;
	m_flPitch = m_flRoll = 0;
	m_flZ = pev->origin.z;
	for (float& g : m_flGround)
		g = pev->origin.z;
	FitBox();
	if (IsAir())
		AirSpawn(); // a helicopter: on what is under it, else in the air where it was put (h9_heli_server.h)
	else
		Settle(0);
	for (int i = 0; i < 4; i++)
		SetBoneController(i, 0);
	pev->skin = SkinOf(pev->team, 0, 0, false, t.treads);
	UpdateFields();
	m_flLastThink = gpGlobals->time;
	SetThink(&CH9Vehicle::VehThink);
	pev->nextthink = gpGlobals->time + 0.1f;
}

Vector CH9Vehicle::Velocity() const
{
	const float s = sinf(m_flYaw * RAD), c = cosf(m_flYaw * RAD);
	return Vector(c, s, 0) * m_mo.speed;
}

CBasePlayer* CH9Vehicle::Crew(int seat)
{
	if (seat < 0 || seat >= MAX_VEH_SEATS)
		return NULL;
	CBaseEntity* pEntity = m_hCrew[seat];
	return pEntity && pEntity->IsPlayer() ? static_cast<CBasePlayer*>(pEntity) : NULL;
}

unsigned CH9Vehicle::Occupied()
{
	unsigned bits = 0;
	for (int i = 0; i < MAX_VEH_SEATS; i++)
		if (Crew(i))
			bits |= 1u << i;
	if (m_hAiDriver && DriverSeat(T()) >= 0 && AiDriver())
		bits |= 1u << DriverSeat(T()); // an AI driver's seat (h9_vehicle_ai.h)
	if (m_hAiMan && AiMan())
		bits |= 1u << GunSeat(T()); // the soldier's at the gun
	for (int i = 0; i < MAX_VEH_SEATS && IsAir(); i++)
		if (m_hAirMen[i] && AirMan(i))
			bits |= 1u << i;
	return bits;
}

int CH9Vehicle::SeatOfPlayer(CBasePlayer* pPlayer)
{
	for (int i = 0; i < MAX_VEH_SEATS; i++)
		if (pPlayer && Crew(i) == pPlayer)
			return i;
	return -1;
}

bool CH9Vehicle::OnControls(entvars_t* pevTest)
{
	for (int i = 0; i < MAX_VEH_SEATS; i++)
	{
		CBasePlayer* p = Crew(i);
		if (p && p->pev == pevTest)
			return true;
	}
	return false;
}

void CH9Vehicle::Use(CBaseEntity* pActivator, CBaseEntity* pCaller, USE_TYPE useType, float value)
{
	if (!pActivator || !pActivator->IsPlayer())
		return;
	CBasePlayer* pPlayer = static_cast<CBasePlayer*>(pActivator);
	const int seat = SeatOfPlayer(pPlayer);
	if (useType == USE_OFF) // +use (the stock path), death, respawn, a disconnect: the player code clears m_pTank after this
	{
		if (seat >= 0)
			Leave(pPlayer, !pPlayer->IsAlive());
		return;
	}
	// The per-frame "still at the controls" call (the client's clock, h9_car.cpp's note): it keeps a +use press for the think.
	if (useType == USE_SET && value == 2)
	{
		if (seat >= 0)
		{
			const int buttons = pPlayer->pev->button;
			if ((buttons & IN_USE) && !(m_iLastButtons[seat] & IN_USE))
				m_bUsePressed[seat] = true;
			m_iLastButtons[seat] = buttons;
			if (seat == DriverSeat(T()))
				DriverCmd(pPlayer); // this command of the driver's steps the vehicle (h9_vehicle_move.h)
		}
		return;
	}
	if (seat >= 0 || m_bWreck || !pPlayer->IsAlive() || pPlayer->m_pTank != NULL)
		return;
	if (m_iSide && pPlayer->pev->team != m_iSide && !m_bSteal)
	{
		ClientPrint(pPlayer->pev, HUD_PRINTCENTER, "That is the enemy's vehicle");
		return;
	}
	const V3 local = ApplyInverse(Rot(), W(pPlayer->pev->origin - pev->origin));
	const bool best = (pPlayer->pev->flags & FL_FAKECLIENT) == 0 && StCvar("st_veh_best_seat", 1) != 0; // a person: the wheel, a gun, a place (st_seats goes on: a bot's)
	auto pick = [&](unsigned taken) { return best ? BestFreeSeat(T(), taken, local) : NearestFreeSeat(T(), taken, local); };
	int free = pick(Occupied() | Barred(pPlayer));
	if (free < 0)
		free = pick(SeatsTaken() | Barred(pPlayer)); // the soldier at the gun makes room
	if (free < 0)
	{
		ClientPrint(pPlayer->pev, HUD_PRINTCENTER, NearestFreeSeat(T(), Occupied(), local) >= 0 ? "Only the commander drives it" : "Every seat is taken");
		return;
	}
	Board(pPlayer, free);
}

// Whether his seat's line goes to him. 2 (st_guide.amxx sets it where its hints are on): not to a game that shows them.
static bool SeatNotice(CBasePlayer* pPlayer)
{
	if (h9_veh_seat_notice.value != 2)
		return h9_veh_seat_notice.value != 0;
	const char* draws = H9UInfo_Get(g_engfuncs.pfnGetInfoKeyBuffer(pPlayer->edict()), "_h9stn");
	return !draws || draws[0] < '4' || draws[0] > '9';
}

bool CH9Vehicle::Board(CBasePlayer* pPlayer, int seat)
{
	if (!pPlayer || !pPlayer->IsAlive() || m_bWreck || seat < 0 || seat >= T().nSeats || (SeatsTaken() & (1u << seat)) || pPlayer->m_pTank != NULL)
		return false;
	if (Barred(pPlayer) & (1u << seat))
		return false;
	m_hCrew[seat] = pPlayer;
	pPlayer->m_pTank = this;
	m_iHeld[seat] = TSHeldType(pPlayer);
	if (pPlayer->m_pActiveItem)
		pPlayer->m_pActiveItem->Holster();
	pPlayer->pev->weaponmodel = 0;
	pPlayer->pev->viewmodel = 0;
	pPlayer->m_iHideHUD |= HIDEHUD_WEAPONS;
	// as h9_car: not FL_FROZEN (Xash zeroes a frozen player's buttons, and the vehicle reads them); held at his seat every think
	pPlayer->pev->effects |= EF_NODRAW;
	pPlayer->pev->solid = SOLID_NOT;
	pPlayer->pev->movetype = MOVETYPE_NOCLIP;
	pPlayer->pev->velocity = g_vecZero;
	pPlayer->pev->takedamage = SeatOpen(seat) ? DAMAGE_AIM : DAMAGE_NO; // an open seat's rider can be hurt (8.1)
	pPlayer->pev->owner = edict(); // its traces pass through him
	m_iLastButtons[seat] = pPlayer->pev->button;
	m_bUsePressed[seat] = false;
	m_flEntered[seat] = gpGlobals->time;
	m_iHudSum[seat] = -1;
	if (seat == DriverSeat(T())) // a bot at the wheel stands held until the pilot is told where; a human's own keys drive (h9_vehicle_ai.h)
		PilotStop(m_pilot, (pPlayer->pev->flags & FL_FAKECLIENT) ? PILOT_HOLD : PILOT_OFF);
	PlaceCrew();
	SendSeat(pPlayer, seat);
	const Seat& s = T().seats[seat];
	char line[160];
	const int keys = KeySeats(T());
	if (s.role == ROLE_HQ)
		line[0] = 0; // the command seat: the command view says what it says (st_command)
	else if (s.role == ROLE_DRIVER)
		snprintf(line, sizeof(line), "%s: %s\nW/S drive, A/D steer, jump brakes, 1-%d change seat, use gets out", T().title, s.name, keys);
	else if (s.role == ROLE_PASSENGER)
		snprintf(line, sizeof(line), "%s: %s\n1-%d change seat, use gets out", T().title, s.name, keys);
	else
		snprintf(line, sizeof(line), "%s: %s\nattack fires, the mouse aims, 1-%d change seat, use gets out", T().title, s.name, keys);
	if (line[0] && SeatNotice(pPlayer))
		ClientPrint(pPlayer->pev, HUD_PRINTCENTER, line);
	if (s.role == ROLE_PASSENGER && T().seqRampOpen >= 0 && fabsf(m_mo.speed) < CRAWL)
		m_flRampEnd = gpGlobals->time + 2.0f;
	UpdateFields();
	pev->nextthink = gpGlobals->time;
	return true;
}

// Beside his seat, the other side, behind, ahead, on the roof (rig.json's exits first for a passenger): the first place a standing
// player fits, on the floor there.
// A spot a man can stand at: from a step over `stand` down to the floor within 72, his hull clear of everything there, this vehicle's
// box too (it was left out, and a man put out at a slant stood inside its box square to the map, stuck: mp.dll change 145); and a clear
// line to it from the hull's middle, so that nobody leaves through a wall. `stand` becomes the standing origin found.
bool CH9Vehicle::StandAt(Vector& stand, edict_t* pIgnore)
{
	TraceResult tr;
	const Vector top = stand + Vector(0, 0, 18);
	UTIL_TraceHull(top, top - Vector(0, 0, 18 + 72), dont_ignore_monsters, human_hull, pIgnore, &tr);
	if (tr.fStartSolid || tr.fAllSolid || tr.flFraction >= 1.0f)
		return false;
	const Vector at = tr.vecEndPos;
	UTIL_TraceHull(at, at, dont_ignore_monsters, human_hull, pIgnore, &tr);
	if (tr.fStartSolid || tr.fAllSolid)
		return false;
	UTIL_TraceLine(pev->origin + Vector(0, 0, T().height * 0.5f), at, ignore_monsters, edict(), &tr);
	if (tr.flFraction < 1.0f)
		return false;
	stand = at;
	return true;
}

// Where a man getting out of `seat` stands: the type's spots for it (the APC's ramp, his side, the other side, behind, ahead), then a
// ring round the hull farther out, then its roof. Every one is tried as StandAt says (clear of this vehicle's box as well).
bool CH9Vehicle::ExitSpot(int seat, Vector& spot, CBasePlayer* pPlayer)
{
	edict_t* pIgnore = pPlayer ? pPlayer->edict() : NULL;
	V3 spots[MAX_EXIT_SPOTS];
	const int n = ExitSpots(T(), seat, H9VEH_EXIT_GAP, spots);
	const float c = cosf(m_flYaw * RAD), s = sinf(m_flYaw * RAD);
	for (int i = 0; i < n; i++)
	{
		if (spots[i].z > 1)
			continue; // the roof: last
		Vector stand = pev->origin + Vector(spots[i].x * c - spots[i].y * s, spots[i].x * s + spots[i].y * c, 37);
		if (StandAt(stand, pIgnore))
		{
			spot = stand;
			return true;
		}
	}
	// a ring round it, farther each time, starting at his side (h9_vehicle_calc.h ExitRingSpot)
	for (int ring = 0; ring < 3; ring++)
		for (int k = 0; k < 12; k++)
		{
			const V3 r = ExitRingSpot(T(), seat, ring, k);
			Vector stand = pev->origin + Vector(r.x * c - r.y * s, r.x * s + r.y * c, 37);
			if (StandAt(stand, pIgnore))
			{
				spot = stand;
				return true;
			}
		}
	// its roof
	Vector roof = pev->origin + Vector(0, 0, T().height + 38);
	TraceResult tr;
	UTIL_TraceHull(roof, roof, dont_ignore_monsters, human_hull, pIgnore, &tr);
	if (!tr.fStartSolid && !tr.fAllSolid)
	{
		spot = roof;
		return true;
	}
	return false;
}

// Men on foot its box (square to the map, the one men meet) now holds, after a step that turned or moved it onto them: each is put
// where he can stand nearest beside it (else he stood stuck in it until he died or it moved off; mp.dll change 145).
void CH9Vehicle::FreeMen()
{
	CBaseEntity* e = NULL;
	const float reach = sqrtf(T().length * T().length + T().width * T().width) * 0.5f + 48.0f;
	while ((e = UTIL_FindEntityInSphere(e, pev->origin, reach)) != NULL)
	{
		if (!e->IsPlayer() || !e->IsAlive() || e->pev->solid != SOLID_SLIDEBOX || e->pev->movetype != MOVETYPE_WALK)
			continue;
		if (e->pev->absmin.x >= pev->absmax.x || e->pev->absmax.x <= pev->absmin.x || e->pev->absmin.y >= pev->absmax.y ||
			e->pev->absmax.y <= pev->absmin.y || e->pev->absmin.z >= pev->absmax.z || e->pev->absmax.z <= pev->absmin.z)
			continue;
		TraceResult tr;
		UTIL_TraceHull(e->pev->origin, e->pev->origin, dont_ignore_monsters, (e->pev->flags & FL_DUCKING) ? head_hull : human_hull, e->edict(), &tr);
		if (!tr.fStartSolid || tr.pHit != edict())
			continue; // not stuck, or stuck in something else
		// out along the way from its middle to him, as little as frees him
		Vector away = e->pev->origin - pev->origin;
		away.z = 0;
		away = away.Length() > 1 ? away.Normalize() : Vector(cosf(m_flYaw * RAD + 1.57f), sinf(m_flYaw * RAD + 1.57f), 0);
		for (float d = 8; d <= reach + 40; d += 8)
		{
			const Vector to = e->pev->origin + away * d;
			UTIL_TraceHull(to, to, dont_ignore_monsters, human_hull, e->edict(), &tr);
			if (tr.fStartSolid || tr.fAllSolid)
				continue;
			UTIL_SetOrigin(e->pev, to);
			break;
		}
	}
}

// What makes him a player again, with no trace and no message (also used as the vehicle is freed).
void CH9Vehicle::PlayerFree(CBasePlayer* pPlayer)
{
	pPlayer->pev->effects &= ~EF_NODRAW;
	if (pPlayer->pev->owner == edict())
		pPlayer->pev->owner = NULL;
	pPlayer->pev->solid = SOLID_SLIDEBOX;
	pPlayer->pev->movetype = MOVETYPE_WALK;
	pPlayer->pev->velocity = g_vecZero;
	pPlayer->m_iHideHUD &= ~HIDEHUD_WEAPONS;
	if (pPlayer->m_pTank == this)
		pPlayer->m_pTank = NULL;
}

void CH9Vehicle::Leave(CBasePlayer* pPlayer, bool dead)
{
	const int seat = SeatOfPlayer(pPlayer);
	if (seat < 0)
		return;
	Vector spot;
	if (!ExitSpot(seat, spot, pPlayer))
		spot = pev->origin + Vector(0, 0, T().height + 38); // on the roof, the last resort
	m_hCrew[seat] = NULL;
	PlayerFree(pPlayer);
	pPlayer->EnableControl(true);
	UTIL_SetOrigin(pPlayer->pev, spot);
	if (!dead && pPlayer->IsAlive())
	{
		pPlayer->pev->takedamage = DAMAGE_AIM;
		pPlayer->pev->angles = Vector(0, pPlayer->pev->v_angle.y, 0);
		pPlayer->pev->fixangle = 1;
		TSDrawAgain(pPlayer, m_iHeld[seat]);
		pPlayer->EquipWeapon();
	}
	else if (h9_veh_crew_bodies.value != 0 && !m_bWreck)
	{
		// shot out of his seat: his body falls beside the vehicle from as high as he sat, clear of it
		TraceResult tr;
		UTIL_TraceHull(spot, spot + Vector(0, 0, T().height * 0.6f), dont_ignore_monsters, human_hull, pPlayer->edict(), &tr);
		if (!tr.fStartSolid && !tr.fAllSolid)
			UTIL_SetOrigin(pPlayer->pev, tr.vecEndPos);
		Vector out = spot - pev->origin;
		out.z = 0;
		pPlayer->pev->velocity = out.Normalize() * RANDOM_FLOAT(60, 110) + Velocity() * 0.5f;
	}
	SendSeat(pPlayer, -1);
	if (T().seats[seat].role == ROLE_PASSENGER && T().seqRampOpen >= 0 && fabsf(m_mo.speed) < CRAWL)
		m_flRampEnd = gpGlobals->time + 2.0f;
	if (!Occupied())
		StopSounds();
	UpdateFields();
}

bool CH9Vehicle::SwitchSeat(CBasePlayer* pPlayer, int seat)
{
	const int from = SeatOfPlayer(pPlayer);
	if (from < 0 || !CanSwitch(T(), SeatsTaken() | Barred(pPlayer), from, seat))
		return false;
	m_hCrew[seat] = pPlayer;
	m_hCrew[from] = NULL;
	m_iHeld[seat] = m_iHeld[from];
	pPlayer->pev->takedamage = SeatOpen(seat) ? DAMAGE_AIM : DAMAGE_NO;
	m_iLastButtons[seat] = pPlayer->pev->button;
	m_bUsePressed[seat] = false;
	m_flEntered[seat] = gpGlobals->time;
	m_iHudSum[seat] = -1;
	SendSeat(pPlayer, seat);
	UpdateFields();
	return true;
}

void CH9Vehicle::SendSeat(CBasePlayer* pPlayer, int seat)
{
	if (!g_iH9VehMsg || !pPlayer || (pPlayer->pev->flags & FL_FAKECLIENT))
		return;
	MESSAGE_BEGIN(MSG_ONE, g_iH9VehMsg, NULL, pPlayer->edict());
	WRITE_BYTE(seat < 0 ? 255 : seat);
	WRITE_SHORT(entindex());
	WRITE_BYTE(m_iType);
	WRITE_BYTE(pev->team);
	WRITE_SHORT((int)Clamp(m_h.hullMax, 0, 32767));
	for (int i = 0; i < FACE_COUNT; i++)
		WRITE_SHORT((int)Clamp(m_h.armourMax[i], 0, 32767));
	for (int w : m_iMounts)
		WRITE_BYTE(m_bMounts ? w : MOUNT_OWN); // the client's HUD names and lays the same guns
	MESSAGE_END();
}

void CH9Vehicle::SendHud(int seat, bool force)
{
	CBasePlayer* pPlayer = Crew(seat);
	if (!g_iH9VehHudMsg || !pPlayer || (pPlayer->pev->flags & FL_FAKECLIENT))
		return;
	const float now = gpGlobals->time;
	if (!force && now < m_flNextHud[seat])
		return;
	const unsigned occupied = Occupied();
	int w[2];
	SeatWeapons(T(), occupied, seat, w);
	const int ready0 = w[0] >= 0 ? Readiness(now, m_flNextFire[w[0]], IntervalOf(T().weapons[w[0]])) : 0;
	const int ready1 = w[1] >= 0 ? Readiness(now, m_flNextFire[w[1]], IntervalOf(T().weapons[w[1]])) : 0;
	// the artillery's (8.4): its deploy and how far along, the gunner's target (255 his aim, else a mark's slot) and its kind, the
	// marks there are, the range to it, why it cannot fire (ARTY_*), the flight in tenths, the splash's radius
	const bool slow = SlowDeploy(T());
	const int dep = slow ? m_iDeploy : 255;
	const int depShare = slow && (m_iDeploy == DEP_DOWN || m_iDeploy == DEP_UP) ? (int)(DeployShare(now, m_flDeployAt, m_flDeployTime) * 255) : 255;
	int targetKind = 0;
	for (int i = 0; i < m_nMarks; i++)
		if (m_iMarkSlot[i] == m_iTarget)
			targetKind = m_iMarkKind[i];
	const int target = m_iTarget < 0 ? 255 : m_iTarget, range = (int)Clamp(m_shot.range, 0, 32767);
	const int flight = (int)Clamp(m_shot.time * 10, 0, 255), splash = (int)Clamp(StCvar("st_arty_radius", T().weapons[0].radius), 0, 32767);
	const bool turret = TurretSeat(T(), occupied) == seat;
	const bool warn = StCvar("st_veh_heat", 1) != 0 && m_heat.heat >= StCvar("st_veh_heat_warn", 80);
	const int flags = (turret ? VHUD_TURRET : 0) | (m_bDeployed ? VHUD_DEPLOYED : 0) | (m_heat.over ? VHUD_OVERHEAT : 0) | (m_bStalled ? VHUD_STALLED : 0) |
		(warn ? VHUD_HEATWARN : 0);
	// heat, ammunition, weapon groups (8.9.4 to 8.9.6): the rounds left in his two weapons (-1 none, 32767 endless with st_veh_ammo 0),
	// the heat (0..100), his seat's group mode and whether it has two
	const bool ammoOn = StCvar("st_veh_ammo", 1) != 0;
	const int ammo0 = w[0] >= 0 ? (ammoOn ? m_iAmmo[w[0]] : 32767) : -1, ammo1 = w[1] >= 0 ? (ammoOn ? m_iAmmo[w[1]] : 32767) : -1;
	const int heat = (int)Clamp(m_heat.heat, 0, 100), group = m_iGroup[seat] >= GROUP_FIRST ? m_iGroup[seat] : GROUP_FIRST;
	const int hull = (int)ceilf(m_h.hull), a0 = (int)ceilf(m_h.armour[0]), a1 = (int)ceilf(m_h.armour[1]);
	const int a2 = (int)ceilf(m_h.armour[2]), a3 = (int)ceilf(m_h.armour[3]), speed = (int)m_mo.speed;
	const int ax = turret ? (int)m_vecAim.x : 0, ay = turret ? (int)m_vecAim.y : 0, az = turret ? (int)m_vecAim.z : 0;
	const int threat = now < m_flMissileUntil ? 2 : (now < m_flLockUntil ? 1 : 0), threatShare = threat == 1 ? (int)(m_flLockShare * 255) : 0;
	// a change worth a message: health, seats, readiness in steps, the flags, the speed in steps of 10, the aim in steps of 8
	const int sum = (int)occupied * 7 + hull * 31 + a0 * 37 + a1 * 41 + a2 * 43 + a3 * 47 + (ready0 / 16) * 53 + (ready1 / 16) * 59 + flags * 61 +
		(speed / 10) * 67 + (ax / 8) * 71 + (ay / 8) * 73 + (az / 8) * 79 + dep * 83 + (depShare / 16) * 89 + target * 97 + m_nMarks * 101 +
		(range / 50) * 103 + m_shot.why * 107 + targetKind * 109 + m_decoys.have * 139 + threat * 149 + (threatShare / 16) * 151 + ammo0 * 113 + ammo1 * 127 + heat * 131 + group * 137 + m_iHurt * 157;
	if (!force && sum == m_iHudSum[seat])
		return;
	m_iHudSum[seat] = sum;
	m_flNextHud[seat] = now + VHUD_GAP;
	MESSAGE_BEGIN(MSG_ONE_UNRELIABLE, g_iH9VehHudMsg, NULL, pPlayer->edict());
	WRITE_SHORT(entindex());
	WRITE_BYTE((int)occupied);
	WRITE_SHORT(hull);
	WRITE_SHORT(a0);
	WRITE_SHORT(a1);
	WRITE_SHORT(a2);
	WRITE_SHORT(a3);
	WRITE_BYTE(ready0);
	WRITE_BYTE(ready1);
	WRITE_BYTE(flags);
	WRITE_SHORT(speed);
	WRITE_SHORT(ax);
	WRITE_SHORT(ay);
	WRITE_SHORT(az);
	WRITE_BYTE(dep);
	WRITE_BYTE(depShare);
	WRITE_BYTE(target);
	WRITE_BYTE(targetKind);
	WRITE_BYTE(m_nMarks);
	WRITE_SHORT(range);
	WRITE_BYTE(m_shot.why);
	WRITE_BYTE(flight);
	WRITE_SHORT(splash);
	WRITE_SHORT(ammo0);
	WRITE_SHORT(ammo1);
	WRITE_BYTE(heat);
	WRITE_BYTE(group | (w[0] >= 0 && w[1] >= 0 ? 0x10 : 0));
	WRITE_BYTE(m_decoys.most > 0 ? m_decoys.have : 255); // smoke or flares left, 255 none carried; how many it carries
	WRITE_BYTE(m_decoys.most);
	WRITE_BYTE(threat); // what threatens it: 1 a lock, 2 a missile; the lock's share
	WRITE_BYTE(threatShare);
	for (int k = 0; k < 2; k++) // his guns' reload, tenths of a second
		WRITE_BYTE(w[k] >= 0 ? (int)Clamp(IntervalOf(T().weapons[w[k]]) * 10 + 0.5f, 0, 255) : 0);
	WRITE_BYTE(m_iHurt);
	WRITE_BYTE(m_iHurtYaw);
	MESSAGE_END();
}

void CH9Vehicle::PlaceCrew()
{
	CBaseEntity* pAi = AiDriver();
	if (pAi && DriverSeat(T()) >= 0) // the AI driver rides at the driver's seat (h9_vehicle_ai.h)
	{
		pAi->pev->velocity = g_vecZero;
		UTIL_SetOrigin(pAi->pev, World(T().seats[DriverSeat(T())].sit));
	}
	if (CBaseEntity* pMan = AiMan()) // and the soldier at his gun
	{
		pMan->pev->velocity = g_vecZero;
		UTIL_SetOrigin(pMan->pev, World(T().seats[GunSeat(T())].sit));
	}
	for (int i = 0; i < MAX_VEH_SEATS && IsAir(); i++)
		if (CBaseEntity* pGunner = AirMan(i))
		{
			pGunner->pev->velocity = g_vecZero;
			UTIL_SetOrigin(pGunner->pev, World(T().seats[i].sit));
		}
	for (int i = 0; i < MAX_VEH_SEATS; i++)
	{
		CBasePlayer* p = Crew(i);
		if (!p)
			continue;
		p->pev->weaponmodel = 0;
		p->pev->viewmodel = 0;
		p->pev->velocity = g_vecZero;
		p->pev->solid = SOLID_NOT;
		p->pev->owner = edict();
		p->pev->effects |= EF_NODRAW;
		UTIL_SetOrigin(p->pev, World(T().seats[i].sit)); // he rides at his seat: the sounds and the PVS follow
	}
}

// Who sits where, to the clients near it (cl_dll/h9_vehcrew.cpp draws them): when it changes, and twice a second while anyone is aboard.
// A byte of the seats taken, a byte of those the vehicle's own AI holds; then for each seat a player's number, or 0 and the model of an AI,
// and the skin and the body. An AI looks like its side's default soldier (PrecacheSideModels).
void CH9Vehicle::SendCrew()
{
	int now[MAX_VEH_SEATS] = {};
	int mask = 0;
	CBaseEntity* pAi = AiDriver() ? AiDriver() : AiMan();
	for (int i = 0; i < MAX_VEH_SEATS && !pAi && IsAir(); i++)
		pAi = AirMan(i);
	const unsigned crew = m_bWreck ? 0 : Occupied();
	const int side = pev->team >= 1 && pev->team <= TS_MAX_TEAMS ? s_iSideModel[pev->team] : 0;
	const int ai = side ? -(1 + side) : (pAi ? -(1 + pAi->pev->modelindex + (pAi->pev->skin & 255) * 65536) : 0);
	auto look = [](CBasePlayer* p) { return p->entindex() | (p->pev->skin & 255) << 8 | (p->pev->body & 255) << 16; };
	for (int i = 0; i < MAX_VEH_SEATS && i < 8; i++)
	{
		if (!(crew & (1u << i)))
			continue;
		CBasePlayer* p = Crew(i);
		now[i] = p ? look(p) : (pAi ? ai : 0);
		if (now[i])
			mask |= 1 << i;
	}
	// the vehicle's own AI lays the gun (h9_vehicle_ai.h): the empty gunner's seat shows a man of its side
	int lent = 0;
	for (int i = 0; i < T().nSeats && i < 8 && !lent && AiGunner(); i++)
	{
		if (T().seats[i].role != ROLE_GUNNER || now[i])
			continue;
		now[i] = ai;
		if (now[i])
			mask |= 1 << i, lent = 1 << i;
	}
	const bool changed = memcmp(now, m_iCrewSent, sizeof(now)) != 0;
	if (!g_iH9VehCrewMsg || (!changed && (!mask || gpGlobals->time < m_flCrewSent)))
		return;
	memcpy(m_iCrewSent, now, sizeof(now));
	m_flCrewSent = gpGlobals->time + 0.5f;
	MESSAGE_BEGIN(MSG_PVS, g_iH9VehCrewMsg, pev->origin + Vector(0, 0, T().height * 0.5f));
	WRITE_SHORT(entindex());
	WRITE_BYTE(mask);
	WRITE_BYTE(lent);
	for (int i = 0; i < MAX_VEH_SEATS && i < 8; i++)
	{
		if (!(mask & (1 << i)))
			continue;
		if (now[i] > 0)
		{
			WRITE_BYTE(now[i] & 255);
			WRITE_BYTE(now[i] >> 8 & 255);
			WRITE_BYTE(now[i] >> 16 & 255);
		}
		else
		{
			WRITE_BYTE(0);
			WRITE_SHORT((-now[i] - 1) & 65535);
			WRITE_BYTE((-now[i] - 1) >> 16);
			WRITE_BYTE(0);
		}
	}
	MESSAGE_END();
}

// Whether a seat's rider can be hurt (8.1): an open seat's; a hatch's or a helicopter door's gunner while h9_veh_hatch_open is on.
bool CH9Vehicle::SeatOpen(int seat) const
{
	if (seat < 0 || seat >= T().nSeats)
		return false;
	const Exposed* x = ExposedOf(m_iType, seat);
	return x && x->hatch ? h9_veh_hatch_open.value != 0 : T().seats[seat].open;
}

int CH9Vehicle::StruckRider(const Vector& start, const Vector& end, float& share, bool& head)
{
	if (m_bWreck)
		return -1;
	const V3 from = ApplyInverse(Rot(), W(start - pev->origin)), to = ApplyInverse(Rot(), W(end - pev->origin));
	int best = -1;
	share = 2;
	for (int i = 0; i < T().nSeats && i < MAX_VEH_SEATS; i++)
	{
		CBaseEntity* p = SeatOpen(i) ? RiderAt(i) : NULL;
		const Exposed* x = p && p->IsAlive() ? ExposedOf(m_iType, i) : NULL;
		float s = 0;
		bool h = false;
		if (x && RiderHit(T(), *x, m_tu.yaw, from, to, s, h, &m_sw[i]) && s < share)
		{
			best = i;
			share = s;
			head = h;
			p->pev->takedamage = DAMAGE_AIM; // (h9_veh_hatch_open turned on with him in it)
		}
	}
	return best;
}

void CH9Vehicle::OnFreeEntPrivateData()
{
	// removed without h9_veh_remove (an admin's remove_entity, a map's end): nobody stays hidden and held
	for (int i = 0; i < MAX_VEH_SEATS; i++)
	{
		CBasePlayer* p = Crew(i);
		if (p)
		{
			m_hCrew[i] = NULL;
			PlayerFree(p);
			if (p->IsAlive())
				p->pev->takedamage = DAMAGE_AIM;
		}
	}
}

void CH9Vehicle::RemoveNow()
{
	for (int i = 0; i < MAX_VEH_SEATS; i++)
	{
		CBasePlayer* p = Crew(i);
		if (p)
			Leave(p, !p->IsAlive());
	}
	StopSounds();
	SetThink(NULL);
	UTIL_Remove(this);
}

int CH9Vehicle::Deploy(bool on)
{
	if (SlowDeploy(T()))
	{
		const float now = gpGlobals->time;
		if (on)
		{
			if (m_iDeploy == DEP_SET || m_iDeploy == DEP_DOWN)
				return DEPLOY_DONE;
			if (m_iDeploy == DEP_TRAVEL && (fabsf(m_mo.speed) > CRAWL || !m_bGrounded))
				return DEPLOY_MOVING; // 8.4: stopped, then the deploy
			const float time = DeployTimeOf(T());
			// packing up halfway turns back from where the legs are
			const float done = m_iDeploy == DEP_UP ? 1 - DeployShare(now, m_flDeployAt, m_flDeployTime) : 0;
			m_iDeploy = DEP_DOWN;
			m_flDeployTime = time;
			m_flDeployAt = now - done * time;
			m_bDeployed = true;
			m_mo.speed = 0;
		}
		else
		{
			if (m_iDeploy == DEP_TRAVEL || m_iDeploy == DEP_UP)
				return DEPLOY_DONE;
			const float time = DeployTimeOf(T());
			const float done = m_iDeploy == DEP_DOWN ? 1 - DeployShare(now, m_flDeployAt, m_flDeployTime) : 0;
			m_iDeploy = DEP_UP;
			m_flDeployTime = time;
			m_flDeployAt = now - done * time;
			m_bLaid = false;
		}
		Emit(edict(), CHAN_VOICE, SND_ARTY_DEPLOY, 0.9f, ATTN_NORM, on ? PITCH_NORM : 92);
		pev->nextthink = gpGlobals->time;
		return DEPLOY_DONE;
	}
	// any type holds still while deployed (the command truck, 8.8); the pose is the type's deployed sequence where it has one (the APC)
	m_bDeployed = on;
	if (m_bDeployed)
		m_mo.speed = 0;
	return DEPLOY_DONE;
}

// The artillery's legs: down, then set; up, then it drives (the think, before it steps).
void CH9Vehicle::DeployTick()
{
	if (!SlowDeploy(T()) || (m_iDeploy != DEP_DOWN && m_iDeploy != DEP_UP))
		return;
	if (DeployShare(gpGlobals->time, m_flDeployAt, m_flDeployTime) < 1)
		return;
	m_iDeploy = m_iDeploy == DEP_DOWN ? DEP_SET : DEP_TRAVEL;
	m_bDeployed = m_iDeploy == DEP_SET;
}

// h9_veh_marks: the side's marks the artillery may fire at (st_vehicles hands them over as they change: the commander's attack marks
// and the players' order marks, 8.4). The gunner's target stays on its mark while the mark is there, else goes back to his own aim.
void CH9Vehicle::SetMarks(int n, const int* slot, const int* kind, const Vector* at)
{
	m_nMarks = n < 0 ? 0 : (n > 8 ? 8 : n);
	bool kept = m_iTarget < 0;
	for (int i = 0; i < m_nMarks; i++)
	{
		m_iMarkSlot[i] = slot[i];
		m_iMarkKind[i] = kind[i];
		m_vecMarks[i] = at[i];
		kept = kept || slot[i] == m_iTarget;
	}
	if (!kept)
		m_iTarget = -1;
}

// The artillery gunner's target: -2 the next (his aim, then each mark in turn), -1 his own aim, else the mark in that slot.
bool CH9Vehicle::NextTarget(int slot)
{
	if (slot == -1 || (slot >= 0 && slot < 8))
	{
		for (int i = 0; i < m_nMarks && slot >= 0; i++)
			if (m_iMarkSlot[i] == slot)
			{
				m_iTarget = slot;
				return true;
			}
		if (slot >= 0)
			return false;
		m_iTarget = -1;
		return true;
	}
	int at = -1; // where the current target is in the list
	for (int i = 0; i < m_nMarks; i++)
		if (m_iMarkSlot[i] == m_iTarget)
			at = i;
	m_iTarget = at + 1 < m_nMarks ? m_iMarkSlot[at + 1] : -1;
	return true;
}

void CH9Vehicle::Say(CBasePlayer* pPlayer, const char* text)
{
	if (!pPlayer || gpGlobals->time < m_flNextSay)
		return;
	m_flNextSay = gpGlobals->time + 1.5f;
	ClientPrint(pPlayer->pev, HUD_PRINTCENTER, text);
}

// The seats a player may not take (a bit each): the driver's while h9_veh_driver keeps it for someone else (pev iuser4: 0 anyone, -1
// nobody, -2 people only (a base's vehicle kept for them), N player N only; Strategy's command truck, which only the commander drives).
unsigned CH9Vehicle::Barred(CBasePlayer* pPlayer)
{
	if (!DriverBarred(pev->iuser4, pPlayer ? pPlayer->entindex() : 0, pPlayer && (pPlayer->pev->flags & FL_FAKECLIENT) != 0))
		return 0;
	const int driver = DriverSeat(T());
	return driver >= 0 ? 1u << driver : 0;
}

// h9_veh_driver: who may drive from now (0 anyone, -1 nobody, -2 people, N player N); a driver who may not any more is put out.
void CH9Vehicle::SetDriver(int who)
{
	pev->iuser4 = who < DRIVER_PEOPLE ? DRIVER_NOBODY : who;
	const int driver = DriverSeat(T());
	CBasePlayer* p = driver >= 0 ? Crew(driver) : NULL;
	if (p && (Barred(p) & (1u << driver)))
	{
		p->m_pTank = NULL;
		Leave(p, !p->IsAlive());
	}
}

float CH9Vehicle::RepairBy(float amount)
{
	if (m_bWreck)
		return 0;
	const float used = Repair(m_h, amount);
	PlatingMend(m_plating, m_h);
	if (HealthShare(m_h) >= 1) // a depot has made it whole: its tracks too
		TrackSet(TRACK_LEFT, false), TrackSet(TRACK_RIGHT, false);
	UpdateFields();
	return used;
}

// A track off or back on.
void CH9Vehicle::TrackSet(int side, bool off)
{
	const int bit = side & (TRACK_LEFT | TRACK_RIGHT);
	m_flTrackHurt[bit == TRACK_RIGHT ? 1 : 0] = 0;
	if (T().drive != DRIVE_TRACKED || m_bWreck || ((m_iTracks & bit) != 0) == off)
		return;
	m_iTracks = off ? m_iTracks | bit : m_iTracks & ~bit;
	m_iSentTag = -1; // its driver's client hears of it at once
	if (off)
	{
		const float out = bit == TRACK_LEFT ? 1.0f : -1.0f;
		const Vector at = World(Make(-20, out * (T().track * 0.5f + 22), 24));
		if (s_a.trackPiece) // a length of it is left on the ground
		{
			const Vector away = WorldDir(Make(0, out * 90, 120));
			MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, at);
			WRITE_BYTE(TE_MODEL);
			WRITE_COORD(at.x);
			WRITE_COORD(at.y);
			WRITE_COORD(at.z);
			WRITE_COORD(away.x);
			WRITE_COORD(away.y);
			WRITE_COORD(away.z);
			WRITE_ANGLE(m_flYaw);
			WRITE_SHORT(s_a.trackPiece);
			WRITE_BYTE(0);
			WRITE_BYTE(250); // 25 s
			MESSAGE_END();
		}
		UTIL_Sparks(at);
		Emit(edict(), CHAN_BODY, SND_HIT, 1.0f, ATTN_NORM * 0.7f, 62);
	}
	UpdateFields();
}

// A track takes damage; it comes off at st_veh_track_hp. True when it did.
bool CH9Vehicle::TrackHurt(int side, float amount)
{
	if (T().drive != DRIVE_TRACKED || (m_iTracks & side) || !(amount > 0))
		return false;
	float& hurt = m_flTrackHurt[side == TRACK_RIGHT ? 1 : 0];
	hurt += amount;
	if (hurt < Max(StCvar("st_veh_track_hp", 150), 1))
		return false;
	TrackSet(side, true);
	return true;
}

void CH9Vehicle::Shove(const Vector& impulse)
{
	const float c = cosf(m_flYaw * RAD), s = sinf(m_flYaw * RAD);
	m_mo.speed += (impulse.x * c + impulse.y * s) * 0.5f;
	pev->nextthink = gpGlobals->time;
}

// The engine's filter (ts_worldgun.cpp ShouldCollide, asked of what a trace touches): another vehicle's step's own traces pass
// through this one, which that step meets hull against hull (h9_vehicle_move.h). Everything else meets its box as ever.
bool CH9Vehicle::ShouldCollide(CBaseEntity* pOther)
{
	return !(s_pTracing && pOther == s_pTracing);
}

// Its hull as another vehicle's step meets it: true while it is on the map (a wreck too, until it is gone).
bool CH9Vehicle::OtherOf(Other& o) const
{
	if (pev->solid == SOLID_NOT || (pev->flags & FL_KILLME) || m_iType == TYPE_NONE)
		return false;
	const Type& t = T();
	o = Other();
	o.origin = W(pev->origin);
	o.yaw = m_flYaw;
	o.halfLength = t.length / 2;
	o.halfWidth = t.width / 2;
	o.height = t.height;
	o.wreck = m_bWreck;
	o.mass = m_bWreck ? WRECK_MASS : t.mass;
	o.speed = m_bWreck || IsAir() ? 0.0f : m_mo.speed;
	o.ent = ENTINDEX(ENT(pev));
	o.side = (int)pev->team;
	o.piloted = m_pilot.state == PILOT_DRIVE;
	return true;
}

// ---- damage ------------------------------------------------------------------------------------------------------------------------

static CH9Vehicle* RiddenBy(CBaseEntity* pEntity)
{
	CBasePlayer* p = pEntity && pEntity->IsPlayer() ? static_cast<CBasePlayer*>(pEntity) : NULL;
	CBaseEntity* pTank = p ? static_cast<CBaseEntity*>(p->m_pTank) : NULL;
	for (int i = 0; pTank && i < s_nVehList; i++)
		if (static_cast<CBaseEntity*>(s_vehList[i]) == pTank)
		{
			CH9Vehicle* v = static_cast<CH9Vehicle*>(pTank);
			return v->SeatOfPlayer(p) >= 0 ? v : NULL;
		}
	return NULL;
}

bool H9Veh_Rides(CBaseEntity* pEntity) { return RiddenBy(pEntity) != NULL; }

int H9Veh_Kind(CBaseEntity* pEntity)
{
	for (int i = 0; pEntity && i < s_nVehList; i++)
	{
		if (static_cast<CBaseEntity*>(s_vehList[i]) == pEntity)
			return static_cast<CH9Vehicle*>(pEntity)->Kind() == TYPE_TANK ? 2 : 1;
	}
	return 0;
}

// Whoever watches a man in a vehicle follows the vehicle: the man himself is hidden, so his place is not sent. H9VehSpec: the vehicle (0: his
// target sits in none), its type and the seat, and the way the target looks, twenty times a second.
void H9Veh_Spectate(CBasePlayer* pPlayer)
{
	struct Told
	{
		int veh, seat;
		float next;
	};
	static Told s_told[129];
	const int me = pPlayer->entindex();
	if (me < 1 || me > 128 || !s_iSpecMsg || (pPlayer->pev->flags & FL_FAKECLIENT) != 0)
		return;
	Told& t = s_told[me];
	const int mode = pPlayer->pev->iuser1;
	CBaseEntity* pTarget = mode == OBS_CHASE_LOCKED || mode == OBS_CHASE_FREE || mode == OBS_IN_EYE ? UTIL_PlayerByIndex(pPlayer->pev->iuser2) : NULL;
	CH9Vehicle* v = pTarget && pPlayer->pev->iuser2 > 0 ? RiddenBy(pTarget) : NULL;
	const int ent = v ? v->entindex() : 0, seat = v ? v->SeatOfPlayer(static_cast<CBasePlayer*>(pTarget)) : 0;
	const float now = gpGlobals->time;
	const bool news = ent != t.veh || seat != t.seat || t.next > now + 1.0f; // (a new map's clock)
	if (v)
	{
		// what is near the vehicle is sent to him: his own place goes with it
		UTIL_SetOrigin(pPlayer->pev, v->pev->origin + Vector(0, 0, TypeOf(v->Kind()).height));
		pPlayer->pev->velocity = g_vecZero;
	}
	if (!news && (!v || now < t.next))
		return;
	t.veh = ent, t.seat = seat, t.next = now + 0.05f;
	float yaw = v ? pTarget->pev->v_angle.y : 0, pitch = v ? pTarget->pev->v_angle.x : 0;
	yaw -= 360.0f * floorf((yaw + 180.0f) / 360.0f), pitch -= 360.0f * floorf((pitch + 180.0f) / 360.0f);
	MESSAGE_BEGIN(news ? MSG_ONE : MSG_ONE_UNRELIABLE, s_iSpecMsg, NULL, pPlayer->pev);
	WRITE_SHORT(ent);
	WRITE_BYTE(v ? v->Kind() | seat << 4 : 0);
	WRITE_SHORT((int)(yaw * 90.0f));
	WRITE_SHORT((int)(pitch * 90.0f));
	MESSAGE_END();
}

bool H9Veh_RiderTrace(const Vector& start, const Vector& end, const edict_t* pIgnore, TraceResult* tr)
{
	bool struck = false;
	const float length = (end - start).Length();
	for (int i = 0; i < s_nVehList && length > 1; i++)
	{
		CBaseEntity* pEntity = s_vehList[i];
		if (!pEntity || pEntity->edict() == pIgnore)
			continue;
		CH9Vehicle* v = static_cast<CH9Vehicle*>(pEntity);
		// far from the round's way: nothing of it can be on it
		const Vector dir = (end - start) * (1.0f / length), to = v->pev->origin + Vector(0, 0, 60) - start;
		const float along = DotProduct(to, dir);
		if (along < -300 || along > length + 300 || (to - dir * along).Length() > 300)
			continue;
		float share = 0;
		bool head = false;
		const int seat = v->StruckRider(start, end, share, head);
		CBaseEntity* p = seat >= 0 ? v->RiderAt(seat) : NULL;
		if (p && !p->IsPlayer() && friendlyfire.value == 0 && pIgnore && pIgnore->v.team == v->pev->team)
			p = NULL; // a soldier at the gun takes nothing from his own side then: the round is the vehicle's
		if (!p || p->edict() == pIgnore || (pIgnore && RiddenBy(CBaseEntity::Instance(const_cast<edict_t*>(pIgnore))) == v))
			continue;
		if (share >= tr->flFraction && tr->pHit != v->edict())
			continue; // something else is before him
		tr->flFraction = share;
		tr->vecEndPos = start + (end - start) * share;
		tr->vecPlaneNormal = dir * -1.0f;
		tr->pHit = p->edict();
		tr->iHitgroup = head ? HITGROUP_HEAD : HITGROUP_CHEST;
		tr->fStartSolid = tr->fAllSolid = 0;
		struck = true;
	}
	return struck;
}

// Where to aim from eye at this seat's rider so that a bullet strikes him and not the steel: his chest, else (behind a shield, a rim) his head.
bool CH9Vehicle::RiderFrom(int seat, const Vector& eye, const edict_t* pIgnore, Vector& at)
{
	CBaseEntity* p = SeatOpen(seat) && !m_bWreck ? RiderAt(seat) : NULL;
	const Exposed* x = p && p->IsAlive() ? ExposedOf(m_iType, seat) : NULL;
	if (!x)
		return false;
	for (const float up : {0.72f, 0.94f})
	{
		V3 m = Make(x->low.x + (x->high.x - x->low.x) * up, x->low.y + (x->high.y - x->low.y) * up, x->low.z + (x->high.z - x->low.z) * up);
		if (const Swivel* w = SwivelOf(m_iType, seat))
			m = TurnYaw(m, w->ring, m_sw[seat].yaw);
		at = World(Mounted(T(), x->on, m, m_tu.yaw, 0));
		float share = 0;
		bool head = false;
		if (StruckRider(eye, eye + (at - eye) * 1.05f, share, head) != seat)
			continue;
		TraceResult tr;
		UTIL_TraceLine(eye, at, dont_ignore_monsters, const_cast<edict_t*>(pIgnore), &tr);
		if (tr.flFraction >= 1.0f || tr.pHit == edict() || tr.flFraction >= share)
			return true;
	}
	return false;
}

// For the bots (rcbot, CHANGE 61): who of a vehicle's people, or at a tower's gun, can be hit from pEye, and where. The one at a gun first, then the
// driver, then a passenger. His seat + 1, a tower's man 1; 0 nobody.
extern "C" DLLEXPORT int H9_ExposedAt(const edict_t* pEnt, const float* pEye, const edict_t* pSelf, float* pAt)
{
	if (!pEnt || pEnt->free || !pEye || !pAt)
		return 0;
	const Vector eye(pEye[0], pEye[1], pEye[2]);
	Vector at;
	int found = 0, best = -1;
	if (CBaseEntity* pMan = H9TowerMan_Of(pEnt))
	{
		at = pMan->Center();
		TraceResult tr;
		UTIL_TraceLine(eye, at, dont_ignore_monsters, const_cast<edict_t*>(pSelf), &tr);
		found = tr.flFraction >= 1.0f || tr.pHit == pMan->edict() ? 1 : 0;
	}
	for (int i = 0; i < s_nVehList && !found; i++)
	{
		CBaseEntity* pEntity = s_vehList[i];
		if (!pEntity || pEntity->edict() != pEnt)
			continue;
		CH9Vehicle* v = static_cast<CH9Vehicle*>(pEntity);
		const Type& t = TypeOf(v->Kind());
		int seatOf = 0;
		for (int seat = 0; seat < t.nSeats && seat < MAX_VEH_SEATS; seat++)
		{
			const int role = t.seats[seat].role, rank = role == ROLE_GUNNER || role == ROLE_COMMANDER ? 2 : (role == ROLE_DRIVER ? 1 : 0);
			Vector where;
			if (rank > best && v->RiderFrom(seat, eye, pSelf, where))
			{
				best = rank;
				at = where;
				seatOf = seat + 1;
			}
		}
		found = seatOf;
		break;
	}
	if (found)
		pAt[0] = at.x, pAt[1] = at.y, pAt[2] = at.z;
	return found;
}

float H9Veh_BlastShare(CBaseEntity* pEntity, const TraceResult& tr)
{
	CH9Vehicle* v = RiddenBy(pEntity);
	if (!v)
		return 1;
	const int seat = v->SeatOfPlayer(static_cast<CBasePlayer*>(pEntity));
	if (!v->SeatOpen(seat) || (tr.flFraction < 1.0f && tr.pHit != v->edict() && tr.pHit != pEntity->edict()))
		return 0; // closed in, or something but his vehicle is between
	const Exposed* x = ExposedOf(v->Kind(), seat);
	return x && x->hatch ? 0.5f : 1.0f;
}

// A bullet, a blade or a blow on the hull: the Mechs' metal sounds (ARP_H9Mech's five, their pitch and volume). A small gap, so a machine
// gun does not fill every channel; CHAN_AUTO, so it cuts off neither the engine nor the gun nor the horn. TS_util.cpp precaches them.
void CH9Vehicle::Clang()
{
	if (gpGlobals->time < m_flNextClang)
		return;
	m_flNextClang = gpGlobals->time + 0.09f;
	EMIT_SOUND_DYN(edict(), CHAN_AUTO, UTIL_VarArgs("debris/metal%d.wav", RANDOM_LONG(1, 5)), 1.0f, ATTN_NORM, 0, RANDOM_LONG(90, 110));
}

// a blade or a blow never reaches a wreck's TraceAttack (it is not alive): the melee code calls this for what it struck
void H9Veh_WreckClang(CBaseEntity* pEntity)
{
	for (int i = 0; i < s_nVehList; i++)
		if (static_cast<CBaseEntity*>(s_vehList[i]) == pEntity)
		{
			CH9Vehicle* v = static_cast<CH9Vehicle*>(pEntity);
			if (v->IsWreck())
				v->Clang();
			return;
		}
}

void CH9Vehicle::TraceAttack(entvars_t* pevAttacker, float flDamage, Vector vecDir, TraceResult* ptr, int bitsDamageType)
{
	const bool hit = (bitsDamageType & (DMG_BULLET | DMG_SLASH | DMG_CLUB)) != 0;
	if (m_bWreck)
	{
		if (hit)
			Clang();
		return;
	}
	if ((bitsDamageType & (DMG_BULLET | DMG_SLASH | DMG_CLUB)) && ptr)
	{
		// an open seat (8.1): a round that strikes its rider is his, and the vehicle takes nothing of it. (The game's own guns ask before
		// they strike, H9Veh_RiderTrace; this is for whoever traced for himself: a knife, an msscript soldier)
		const Vector dir = vecDir.Normalize();
		const float on = (bitsDamageType & DMG_BULLET) ? 200.0f : 24.0f;
		float share = 0;
		bool head = false;
		const int seat = StruckRider(ptr->vecEndPos - dir * 100, ptr->vecEndPos + dir * on, share, head);
		CBaseEntity* pRider = seat >= 0 ? RiderAt(seat) : NULL;
		if (pRider && !pRider->IsPlayer() && friendlyfire.value == 0 && pevAttacker && pevAttacker->team == pev->team)
			pRider = NULL; // (as in H9Veh_RiderTrace)
		if (pRider)
		{
			TraceResult tr = *ptr;
			tr.vecEndPos = ptr->vecEndPos - dir * 100 + dir * ((100 + on) * share);
			tr.iHitgroup = head ? HITGROUP_HEAD : HITGROUP_CHEST;
			tr.pHit = pRider->edict();
			pRider->TraceAttack(pevAttacker, flDamage, vecDir, &tr, bitsDamageType);
			return;
		}
	}
	m_vecHitFrom = -vecDir; // toward where it came from
	m_flHitTime = gpGlobals->time;
	if (hit)
		Clang();
	if (hit && gpGlobals->time >= m_flNextSparks)
	{
		m_flNextSparks = gpGlobals->time + 0.08f;
		UTIL_Sparks(ptr->vecEndPos - vecDir * 2);
	}
	CBaseAnimating::TraceAttack(pevAttacker, flDamage, vecDir, ptr, bitsDamageType);
}

// mp.dll change 97: the side a hit is blamed on, for friendly fire: the attacker's team -- a player, an msscript soldier (a monster),
// a vehicle, its shell (which carries its vehicle's side: an AI gunner's shot has no player behind it), a building or a building's gun
// -- else the inflictor's; 0 for nobody's
static int H9VehBlameSide(entvars_t* pevAttacker, entvars_t* pevInflictor)
{
	entvars_t* const by[2] = {pevAttacker, pevInflictor};
	for (entvars_t* p : by)
	{
		if (!p || p->team <= 0)
			continue;
		const char* cls = STRING(p->classname);
		if ((p->flags & (FL_CLIENT | FL_MONSTER)) || !strncmp(cls, "h9_veh_", 7) || !strcmp(cls, "st_building") || !strcmp(cls, "turret"))
			return (int)p->team;
	}
	return 0;
}

// A rocket or a missile: this file's shells marked so, the rocket launcher's (ts_mechrocket.cpp), a tower's.
static bool RocketPev(entvars_t* pevInflictor)
{
	if (!pevInflictor)
		return false;
	const char* cls = STRING(pevInflictor->classname);
	if (!strncmp(cls, "h9_mechrocket", 13))
		return true;
	CBaseEntity* p = strcmp(cls, "h9_veh_shell") ? NULL : CBaseEntity::Instance(pevInflictor);
	return p && static_cast<CH9VehShell*>(p)->m_bRocket;
}

// A reactive plate goes off outward: a small blast on that facing, and whoever stands near it is hurt, its own side too.
void CH9Vehicle::ReactiveBurst(int facing)
{
	static const float yaw[FACE_COUNT] = {0, 90, -90, 180}; // FACE_FRONT, LEFT, RIGHT, REAR
	const Type& t = T();
	const float reach = (facing == FACE_LEFT || facing == FACE_RIGHT) ? t.width * 0.5f : t.length * 0.5f;
	const Vector at = World(Make(cosf(yaw[facing] * RAD) * reach, sinf(yaw[facing] * RAD) * reach, t.height * 0.5f));
	MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, at);
	WRITE_BYTE(TE_EXPLOSION);
	WRITE_COORD(at.x);
	WRITE_COORD(at.y);
	WRITE_COORD(at.z);
	WRITE_SHORT(s_a.boom);
	WRITE_BYTE(8);
	WRITE_BYTE(20);
	WRITE_BYTE(TE_EXPLFLAG_NOSOUND);
	MESSAGE_END();
	Emit(edict(), CHAN_BODY, SND_IMPACT, 0.8f, ATTN_NORM, 125);
	CBaseEntity* e = NULL;
	while ((e = UTIL_FindEntityInSphere(e, at, REACTIVE_REACH)) != NULL)
	{
		if (!(e->pev->flags & (FL_CLIENT | FL_MONSTER)) || e->pev->takedamage == DAMAGE_NO || !e->IsAlive() || e->pev->owner == edict())
			continue;
		const Vector mid = (e->pev->absmin + e->pev->absmax) * 0.5f;
		TraceResult tr;
		UTIL_TraceLine(at, mid, ignore_monsters, edict(), &tr);
		const float harm = ReactiveHarm((mid - at).Length());
		if (tr.flFraction >= 1.0f && harm > 0)
			e->TakeDamage(VARS(ENT(0)), VARS(ENT(0)), harm, DMG_BLAST | DMG_NEVERGIB); // nobody's shot: no friendly fire rule spares him
	}
}

bool CH9Vehicle::Smoked() const { return gpGlobals->time < m_flSmokeUntil; }

// "h9_veh_act decoy" (G, his useitems key; a bot's command): smoke round it for SMOKE_TIME (a helicopter: flares). False: it has none left.
bool CH9Vehicle::Decoy(CBasePlayer* pPlayer)
{
	if (m_bWreck || m_decoys.most <= 0 || gpGlobals->time < m_flNextDecoy)
		return false;
	if (!DecoyUse(m_decoys, gpGlobals->time))
	{
		if (pPlayer)
			ClientPrint(pPlayer->pev, HUD_PRINTCENTER, IsAir() ? "No flares left" : "No smoke left: rearm at the depot");
		return false;
	}
	m_flNextDecoy = gpGlobals->time + DECOY_GAP;
	m_flSmokeUntil = gpGlobals->time + SMOKE_TIME;
	m_flNextSmoke = 0;
	Emit(edict(), CHAN_ITEM, SND_HIT, 0.7f, ATTN_NORM, 140);
	UpdateFields();
	return true;
}

void CH9Vehicle::Threaten(bool missile, float share)
{
	if (missile)
		m_flMissileUntil = gpGlobals->time + 0.4f;
	else
	{
		m_flLockUntil = gpGlobals->time + 0.4f;
		m_flLockShare = Clamp(share, 0, 1);
	}
}

// An anti-air missile's turn: its velocity led to where the vehicle will be, or to the flares it dropped in time (SeekDecoyed). False, and no target
// any more: the vehicle is gone or a wreck, or the flares are burnt out, so the missile flies straight on. close_: near enough to go off.
bool H9VehSeek(EHANDLE& target, SeekFlare& flare, const Vector& at, Vector& vel, float dt, bool& close_)
{
	CH9Vehicle* v = VehicleOf(target);
	close_ = false;
	const Vector mid = v ? v->pev->origin + Vector(0, 0, v->T().height * 0.5f) : at;
	if (v && !v->IsWreck() && v->Smoked() && SeekDecoyed((mid - at).Length()))
	{
		flare.at = v->pev->origin;
		flare.since = gpGlobals->time;
		v = NULL;
	}
	if (!v || v->IsWreck())
	{
		target = NULL;
		const float age = gpGlobals->time - flare.since;
		if (flare.since <= 0 || age > FLARE_BURN)
		{
			flare.since = 0;
			return false;
		}
		const Vector burns = V(FlareAt(W(flare.at), age));
		close_ = (burns - at).Length() < SEEK_FUSE + vel.Length() * dt * 0.5f;
		if (!close_)
			vel = V(SeekTurn(W(vel), W(burns - at), Make(0, 0, -FLARE_FALL), dt));
		return true;
	}
	v->Threaten(true, 1);
	const float speed = vel.Length();
	if ((mid - at).Length() < SEEK_FUSE + speed * dt * 0.5f)
	{
		close_ = true;
		return true;
	}
	vel = V(SeekTurn(W(vel), W(mid - at), W(v->Velocity()), dt));
	return true;
}

// Its smoke while it lasts: big puffs round the hull; a helicopter drops bright flares under it.
void CH9Vehicle::DecoyThink()
{
	DecoyTick(m_decoys, gpGlobals->time);
	if (!Smoked() || gpGlobals->time < m_flNextSmoke)
		return;
	m_flNextSmoke = gpGlobals->time + (IsAir() ? 0.15f : 0.25f);
	const Type& t = T();
	const int n = IsAir() ? 2 : 3;
	for (int i = 0; i < n; i++)
	{
		const float a = RANDOM_FLOAT(0, 360) * RAD;
		const Vector at = IsAir() ? pev->origin + Vector(RANDOM_FLOAT(-60, 60), RANDOM_FLOAT(-60, 60), -40 - RANDOM_FLOAT(0, 90)) :
			World(Make(cosf(a) * (t.length * 0.5f + 40), sinf(a) * (t.width * 0.5f + 40), RANDOM_FLOAT(20, 90)));
		MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, at);
		WRITE_BYTE(IsAir() ? TE_SPRITE : TE_SMOKE);
		WRITE_COORD(at.x);
		WRITE_COORD(at.y);
		WRITE_COORD(at.z);
		WRITE_SHORT(IsAir() ? s_a.flash : s_a.steam);
		WRITE_BYTE(IsAir() ? 6 : RANDOM_LONG(45, 70));
		WRITE_BYTE(IsAir() ? 230 : 8);
		MESSAGE_END();
	}
}

bool CH9Vehicle::TakeDamage(entvars_t* pevInflictor, entvars_t* pevAttacker, float flDamage, int bitsDamageType)
{
	if (m_bWreck || pev->takedamage == DAMAGE_NO || !(flDamage > 0))
		return false;
	if (bitsDamageType & (DMG_BULLET | DMG_SLASH | DMG_CLUB)) // a sentry's or a tower's rounds come here straight, a gun's came by TraceAttack
		Clang();
	CBaseEntity* pAttacker = pevAttacker ? CBaseEntity::Instance(pevAttacker) : NULL;
	// friendly fire as the server has it for players: a hit of the vehicle's own side does nothing while mp_friendlyfire is 0, whoever
	// or whatever of the side it came from -- a player, an msscript soldier, another vehicle, an AI gunner's shell (mp.dll change 97)
	if (friendlyfire.value == 0 && pev->team > 0 && H9VehBlameSide(pevAttacker, pevInflictor) == pev->team)
		return false;
	// where it came from: a bullet's own way this frame, else the inflictor's place, else the attacker's
	Vector from;
	if (m_flHitTime == gpGlobals->time && m_vecHitFrom.Length() > 0.01f)
		from = m_vecHitFrom;
	else
	{
		const Vector centre = pev->origin + Vector(0, 0, T().height * 0.5f);
		entvars_t* src = pevInflictor && pevInflictor != pev ? pevInflictor : pevAttacker;
		from = src ? src->origin - centre : Vector(0, 0, 1);
	}
	m_flHitTime = -1;
	const bool bullet = (bitsDamageType & (DMG_BULLET | DMG_SLASH | DMG_CLUB)) != 0;
	const bool splash = (bitsDamageType & DMG_BLAST) != 0;
	const int facing = HitFacing(LocalDir(from), splash);
	float damage = ScaledDamage(flDamage, bullet, T().bulletScale);
	if (m_plating.kind != PLATE_STEEL && RocketPev(pevInflictor))
	{
		bool burst = false;
		damage = RocketLeft(m_plating, m_h, facing, damage, burst);
		if (burst)
			ReactiveBurst(facing);
	}
	if (!bullet && StCvar("st_veh_tracks", 1) != 0) // 8.22: the track of a side with no armour left
	{
		entvars_t* what = pevInflictor && pevInflictor != pev && !(pevInflictor->flags & (FL_CLIENT | FL_MONSTER)) ? pevInflictor : NULL;
		const V3 at = what ? LocalDir(what->origin - pev->origin) : Make(0, 0, T().height);
		if (const int side = TrackStruck(T(), m_h, LocalDir(from), at, bullet))
			TrackHurt(side, damage * Clamp(StCvar("st_veh_track_share", 0.5f), 0, 5));
	}
	m_flOver = damage - m_h.armour[facing] - m_h.hull;
	const float hullTaken = ApplyHit(m_h, facing, damage);
	AiHurtAdd(m_aiHurt, gpGlobals->time, damage / (m_h.hullMax > 0 ? m_h.hullMax : 1));
	m_vecHurtFrom = from;
	HurtFrom(from, damage);
	if (!m_bStalled && StCvar("st_veh_stall", 1) != 0)
	{
		const float engine = (m_flStallKey >= 0 ? m_flStallKey : 5) / 100.0f, damaged = StCvar("st_veh_stall_damaged", 15) / 100.0f;
		if (RANDOM_FLOAT(0, 1) < StallChance(facing, hullTaken, m_h.hull / (m_h.hullMax > 0 ? m_h.hullMax : 1), engine, damaged))
		{
			m_bStalled = true; // 8.9.2: the engine dies; it rolls on, it still fires
			m_flStallUntil = gpGlobals->time + Clamp(StCvar("st_veh_stall_time", 3), 0, 60);
			m_flNextCrank = m_flStallUntil;
			Emit(edict(), CHAN_BODY, SND_HIT, 1.0f, ATTN_NORM, 55 + RANDOM_LONG(0, 10)); // the engine's clunk as it dies
			for (int i = 0; i < MAX_VEH_SEATS; i++)
				if (Crew(i))
					ClientPrint(Crew(i)->pev, HUD_PRINTCENTER, "ENGINE STALLED");
		}
	}
	if (pAttacker && pAttacker->IsPlayer())
	{
		m_hLastAttacker = pAttacker;
		pev->enemy = pAttacker->edict();
	}
	if (damage >= H9VEH_HIT_SOUND)
		Emit(edict(), CHAN_BODY, SND_HIT, Clamp(0.5f + damage / 400.0f, 0.5f, 1.0f), ATTN_NORM, 90 + RANDOM_LONG(0, 20));
	UpdateFields();
	if (m_h.hull <= 0)
		Destroy(pAttacker ? pAttacker->pev : pevAttacker);
	return true;
}

// A hit on the hull, for its crew's HUD: where it came from (their own bodies take none in a closed seat, so nothing told them). A hit from
// straight above or below tells no side.
void CH9Vehicle::HurtFrom(const Vector& from, float damage)
{
	if (damage < H9VEH_FELT || (fabsf(from.x) < 1 && fabsf(from.y) < 1))
		return;
	m_iHurt = m_iHurt % 255 + 1;
	m_iHurtYaw = (int)floorf(atan2f(from.y, from.x) / RAD * (256.0f / 360.0f) + 0.5f) & 255;
}

void CH9Vehicle::Destroy(entvars_t* pevKiller)
{
	if (m_bWreck)
		return;
	m_bWreck = true;
	m_hAiDriver = NULL; // the plugins see the wreck and see to its AI driver (h9_vehicle_ai.h)
	m_hAiMan = NULL;    // and to the soldier at the gun
	for (EHANDLE& h : m_hAirMen)
		h = NULL;
	PilotStop(m_pilot, PILOT_OFF);
	const float overkill = m_flOver;
	m_h.hull = 0;
	StopSounds();
	const Vector centre = pev->origin + Vector(0, 0, T().height * 0.5f);
	// the crew: put out, and killed (8.1: everyone aboard dies) unless the "crewdies" key is 0. Their bodies are thrown out beside the wreck,
	// one in four in pieces; all of them after a hit far past what it had left (h9_veh_crew_bodies 0: all, always)
	entvars_t* pevBlame = pevKiller ? pevKiller : pev;
	const bool bodies = h9_veh_crew_bodies.value != 0 && overkill < H9VEH_OVERKILL * m_h.hullMax;
	for (int i = 0; i < MAX_VEH_SEATS; i++)
	{
		CBasePlayer* p = Crew(i);
		if (!p)
			continue;
		Leave(p, !m_bCrewDies);
		if (m_bCrewDies && p->IsAlive())
		{
			const int how = DMG_BLAST | (bodies && RANDOM_LONG(0, 3) != 0 ? DMG_NEVERGIB : DMG_ALWAYSGIB);
			Vector out = p->pev->origin - centre;
			out.z = 0;
			p->pev->takedamage = DAMAGE_AIM;
			p->TakeDamage(pev, pevBlame, 1000.0f, how);
			if (p->IsAlive()) // a teammate's kill with friendly fire off: the blast kills him all the same, blamed on the vehicle
				p->TakeDamage(pev, pev, 1000.0f, how);
			if (!p->IsAlive() && (how & DMG_NEVERGIB))
				p->pev->velocity = out.Normalize() * RANDOM_FLOAT(140, 260) + Vector(0, 0, RANDOM_FLOAT(180, 300));
		}
	}
	// the explosion
	MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, centre);
	WRITE_BYTE(TE_EXPLOSION);
	WRITE_COORD(centre.x);
	WRITE_COORD(centre.y);
	WRITE_COORD(centre.z);
	WRITE_SHORT(s_a.boom);
	WRITE_BYTE(60);
	WRITE_BYTE(12);
	WRITE_BYTE(TE_EXPLFLAG_NOSOUND);
	MESSAGE_END();
	Emit(edict(), CHAN_BODY, SND_EXPLODE, 1.0f, ATTN_NORM * 0.4f, PITCH_NORM);
	if (m_iType == TYPE_SUPPLY && s_a.crates && SupplyBody(pev->fuser4) > 0) // what it carried flies off its bed
	{
		const Vector bed = World(Make(-80, 0, 100));
		MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, bed);
		WRITE_BYTE(TE_BREAKMODEL);
		WRITE_COORD(bed.x);
		WRITE_COORD(bed.y);
		WRITE_COORD(bed.z);
		WRITE_COORD(120);
		WRITE_COORD(70);
		WRITE_COORD(50);
		WRITE_COORD(0);
		WRITE_COORD(0);
		WRITE_COORD(260);
		WRITE_BYTE(25);
		WRITE_SHORT(s_a.crates);
		WRITE_BYTE(8 * SupplyBody(pev->fuser4));
		WRITE_BYTE(60);
		WRITE_BYTE(0x08); // wood
		MESSAGE_END();
	}
	Vector blast = centre;
	pev->takedamage = DAMAGE_NO;
	TSExplosion(blast, pev, pevBlame, H9VEH_EXPLODE_DAMAGE, DMG_BLAST | DMG_NEVERGIB, H9VEH_EXPLODE_RADIUS * 0.25f, H9VEH_EXPLODE_RADIUS);
	// the wreck: its own model, burnt (skin 0), else the vehicle's model in its burnt skin
	if (s_a.wreck[m_iType])
	{
		SET_MODEL(edict(), m_iType == TYPE_SUPPLY && s_a.supplyStand ? TypeOf(TYPE_TRUCK).wreck : T().wreck);
		pev->skin = 0;
	}
	else
		pev->skin = SkinOf(pev->team, 2, m_iPhase, true, T().treads);
	pev->sequence = 0;
	pev->frame = 0;
	pev->framerate = 0;
	ResetSequenceInfo();
	m_mo = Motion();
	FitBox();
	if (pevKiller)
		pev->enemy = ENT(pevKiller);
	m_flWreckEnd = gpGlobals->time + m_flWreckTime;
	m_flWreckSmoke = gpGlobals->time + H9VEH_WRECK_SMOKE;
	UpdateFields();
	pev->nextthink = gpGlobals->time + 0.5f;
}

void CH9Vehicle::WreckThink()
{
	if (gpGlobals->time >= m_flWreckEnd)
	{
		SetThink(NULL);
		UTIL_Remove(this);
		return;
	}
	if (IsAir() && AirWreckFall())
		return; // a helicopter's wreck still in the air falls first (h9_heli_server.h)
	if (gpGlobals->time < m_flWreckSmoke && T().nFx > 0)
	{
		const Fx& f = T().fx[RANDOM_LONG(0, T().nFx - 1)];
		const Vector at = World(f.at);
		MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, at);
		WRITE_BYTE(TE_SMOKE);
		WRITE_COORD(at.x);
		WRITE_COORD(at.y);
		WRITE_COORD(at.z);
		WRITE_SHORT(s_a.smoke);
		WRITE_BYTE(RANDOM_LONG(25, 40));
		WRITE_BYTE(8);
		MESSAGE_END();
	}
	pev->nextthink = gpGlobals->time + 1.0f;
}

void CH9Vehicle::UpdateFields()
{
	pev->iuser1 = m_iType;
	pev->iuser2 = (int)Occupied();
	pev->iuser3 = m_bWreck ? 1 : 0;
	pev->health = m_bWreck ? 0 : HealthTotal(m_h);
	pev->max_health = HealthMax(m_h);
	pev->armorvalue = m_h.armour[0] + m_h.armour[1] + m_h.armour[2] + m_h.armour[3];
	pev->fuser2 = m_mo.speed;
	pev->fuser3 = m_flTop;
	if (IsAir())
		pev->fuser4 = AirHeight(); // for the plugins and the bots: 0 it stands, else its height
	edict_t** slots[4] = {&pev->euser1, &pev->euser2, &pev->euser3, &pev->euser4};
	for (int i = 0; i < 4; i++)
	{
		CBasePlayer* p = Crew(i);
		*slots[i] = p ? p->edict() : NULL;
	}
	pev->deadflag = m_bWreck ? DEAD_DEAD : DEAD_NO;
	pev->movedir = g_vecZero;
	for (int i = 0; i < T().nSeats && i < MAX_VEH_SEATS && !m_bWreck; i++)
	{
		CBaseEntity* p = SeatOpen(i) ? RiderAt(i) : NULL;
		const Exposed* x = p && p->IsAlive() ? ExposedOf(m_iType, i) : NULL;
		if (x)
		{
			V3 at = RiderChest(*x);
			if (const Swivel* w = SwivelOf(m_iType, i))
				at = TurnYaw(at, w->ring, m_sw[i].yaw);
			pev->movedir = World(Mounted(T(), x->on, at, m_tu.yaw, 0));
			break;
		}
	}
	// the AI at the wheel (h9_vehicle_ai.h): the pilot's state, the AI driver, the way left; its goal
	CBaseEntity* pAi = AiDriver();
	pev->vuser4 = Vector((float)m_pilot.state, pAi ? (float)pAi->entindex() : 0.0f, m_pilot.state == PILOT_DRIVE ? m_pilot.left : 0.0f);
	pev->vuser3 = V(m_pilot.goal);
	CBaseEntity* pMan = AiMan();
	pev->playerclass = pMan ? pMan->entindex() : 0;
	pev->body = m_bWreck ? 0 : CrewBody(T(), Occupied()); // the buggy's crew figures (its seats are open)
	if (m_iType == TYPE_SUPPLY && !m_bWreck && !s_a.supplyStand)
		pev->body = SupplyBody(pev->fuser4); // what is on its bed, from the plugin (st_supply.amxx)
	if (T().drive == DRIVE_TRACKED && !m_bWreck)
		pev->body = m_iTracks; // its bands off (the tank's bodyparts track_l, track_r); the clients read it for the marks, the dust, the HUD
	if (IsAir() && !m_bWreck)
		pev->body = m_h.hull < m_h.hullMax * FIRE_HULL ? 1 : 0; // it burns: for the clients (cl_dll/h9_helifx.cpp); the models have one body
	// the state the plugins and the menus read (8.10.11): vuser2.y bits 4 deploying, 8 deployed, 16 packing up; vuser2.z the
	// artillery's marks (its gunner's choice)
	const int dep = m_iDeploy == DEP_DOWN ? 4 : (m_iDeploy == DEP_SET || (m_bDeployed && !SlowDeploy(T())) ? 8 : (m_iDeploy == DEP_UP ? 16 : 0));
	// vuser2.y bits 1 the engine stalled, 2 overheated; fuser1 the heat; vuser1 the ammunition of weapons 0..2, vuser2.x of weapon 3
	pev->vuser2.y = (float)(dep | (m_bStalled ? 1 : 0) | (m_heat.over ? 2 : 0) | (Smoked() ? 32 : 0) | (m_iTracks & 3) * 64); // 32: in its own smoke, no tower aims at it; 64, 128 the left, the right track off (8.22)
	pev->vuser2.z = (float)m_nMarks;
	pev->fuser1 = m_heat.heat;
	// pev impulse for the menus (st_vehicles): bits 0..15 each seat's weapon-group mode (2 bits a seat, 1 to 3), 16..19 the artillery
	// gunner's target (0 his own aim, else its mark's slot + 1), 20..27 the seats that have two guns (so two groups)
	int packed = 0;
	const unsigned crew = Occupied();
	for (int s = 0; s < T().nSeats && s < MAX_VEH_SEATS; s++)
	{
		packed |= ((m_iGroup[s] >= GROUP_FIRST ? m_iGroup[s] : GROUP_FIRST) & 3) << (2 * s);
		int w[2];
		SeatWeapons(T(), crew | (1u << s), s, w);
		if (w[0] >= 0 && w[1] >= 0)
			packed |= 1 << (20 + s);
	}
	packed |= ((m_iTarget < 0 ? 0 : m_iTarget + 1) & 15) << 16;
	pev->impulse = packed;
	pev->vuser1 = Vector((float)m_iAmmo[0], (float)m_iAmmo[1], (float)m_iAmmo[2]);
	pev->vuser2.x = (float)m_iAmmo[3];
}

// ---- movement ----------------------------------------------------------------------------------------------------------------------

// The box the engine keeps square to the world: the one that holds the turned body.
void CH9Vehicle::FitBox()
{
	const float c = fabsf(cosf(m_flYaw * RAD)), s = fabsf(sinf(m_flYaw * RAD));
	const float hx = c * T().length / 2 + s * T().width / 2;
	const float hy = s * T().length / 2 + c * T().width / 2;
	UTIL_SetSize(pev, Vector(-hx, -hy, 0), Vector(hx, hy, T().height));
}

// The movement itself is h9_vehicle_move.h's (no engine: DriveStep, Blocked, TurnBlocked, Travel, Settle), because the driver's
// client runs the same step to move his vehicle on his screen at once (cl_dll/h9_vehicle_pred.cpp). What it asks of the map is
// answered here with the engine's traces, and here alone are the things no client predicts: men swept aside, crushed, ramming.
struct CH9VehWorld : World
{
	CH9Vehicle* v;
	explicit CH9VehWorld(CH9Vehicle* vehicle) : v(vehicle) {}
	static void Take(const TraceResult& in, Trace& tr)
	{
		tr.fraction = in.flFraction;
		tr.startSolid = in.fStartSolid != 0;
		tr.allSolid = in.fAllSolid != 0;
		tr.end = W(in.vecEndPos);
		tr.normal = W(in.vecPlaneNormal);
		tr.ent = in.pHit ? ENTINDEX(in.pHit) : 0;
	}
	static CBaseEntity* Hit(const Trace& tr)
	{
		edict_t* ent = tr.ent > 0 && tr.ent < gpGlobals->maxEntities ? INDEXENT(tr.ent) : NULL;
		return ent && !ent->free && ent->pvPrivateData ? CBaseEntity::Instance(ent) : NULL;
	}
	void Line(const V3& from, const V3& to, bool things, Trace& tr) override
	{
		TraceResult in;
		s_pTracing = v; // no vehicle in it: they are met hull against hull (Others)
		UTIL_TraceLine(V(from), V(to), things ? dont_ignore_monsters : ignore_monsters, v->edict(), &in);
		s_pTracing = NULL;
		Take(in, tr);
	}
	void Box(const V3& from, const V3& to, Trace& tr) override
	{
		TraceResult in;
		s_pTracing = v;
		UTIL_TraceHull(V(from), V(to), dont_ignore_monsters, large_hull, v->edict(), &in);
		s_pTracing = NULL;
		Take(in, tr);
	}
	int Others(const V3& at, float reach, Other* out, int max) override { return OthersNear(v, at, reach, out, max); }
	void Push(const Other& o, const V3& by) override
	{
		Trace who;
		who.ent = o.ent;
		CH9Vehicle* p = VehicleOf(Hit(who));
		if (p && p != v)
			p->Pressed(by, v->entindex());
	}
	// enemy sentries, run over (h9_vehicle_move.h SentryRun)
	int Sentries(const V3& at, float reach, Other* out, int max) override
	{
		if (v->pev->team <= 0)
			return 0;
		ListStatics();
		int n = 0;
		for (int i = 0; i < s_nSentries && n < max; i++)
		{
			const edict_t* e = INDEXENT(s_sentries[i]);
			if (!e || Dist2D(W(e->v.origin), at) > reach + 160 || fabsf(e->v.origin.z - at.z) > 256 || !RunsOver(v->pev->team, e))
				continue;
			if (e->v.iuser1 == H9VEH_KIND_SANDBAGS)
			{
				if (v->T().mass >= CRUSH_HEAVY && BuildingOther(W(e->v.origin), e->v.angles, e->v.vuser1, s_sentries[i], out[n]))
					out[n++].bags = true;
				continue;
			}
			if (Dist2D(W(e->v.origin), at) > reach + 32)
				continue;
			SentryOther(W(e->v.origin), W(e->v.mins), W(e->v.maxs), s_sentries[i], out[n++]);
		}
		return n;
	}
	void PassSentry(const Other& o) override
	{
		if (s_nPassed < 8)
			s_passed[s_nPassed++] = o.ent;
	}
	void PassedAll() override { s_nPassed = 0; }
	void RunOver(const Other& o, float speed) override { v->RunOverSentry(o.ent, speed); }
	// a man by a corner is swept aside, not a wall
	bool Man(const Trace& tr, const Body& b) override
	{
		CBaseEntity* pHit = Hit(tr);
		if (!pHit || !pHit->IsAlive() || !(pHit->IsPlayer() || (pHit->pev->flags & FL_MONSTER)))
			return false;
		Vector away = pHit->pev->origin - V(b.origin);
		away.z = 0;
		away = away.Length() > 1 ? away.Normalize() : Vector(1, 0, 0);
		if (pHit->IsPlayer())
		{
			pHit->pev->velocity = away * 220 + Vector(0, 0, 60);
			pHit->pev->flags &= ~FL_ONGROUND;
		}
		return true;
	}
	void Clear(const Body& b, float dt) override
	{
		v->HoldBody(b);
		v->CrushPrep(dt);
	}
	void Cleared() override { v->CrushDone(); }
	// what it struck: another vehicle is rammed, a breakable or a prop takes the crush
	void Struck(const Trace& tr, const V3& normal, Body& b) override
	{
		v->HoldBody(b);
		CBaseEntity* pHit = Hit(tr);
		CH9Vehicle* pOther = VehicleOf(pHit);
		if (pOther)
			v->Ram(pOther, V(normal));
		else if (pHit && pHit->pev->takedamage != DAMAGE_NO && !pHit->IsPlayer() && !((pHit->pev->flags & FL_MONSTER) && v->FriendlyMan(pHit)) &&
			pHit->edict() != ENT(0) && fabsf(b.mo.speed) > 200 &&
			gpGlobals->time >= v->m_flNextBreak)
		{
			v->m_flNextBreak = gpGlobals->time + 0.02f; // as often as the think stepped it, however short the driver's commands are
			CBasePlayer* pDriver = v->Crew(DriverSeat(v->T()));
			if (v->T().mass < SENTRY_MIDDLE && RunsOver(v->pev->team, pHit->edict()))
				v->SentryHurt(SENTRY_LIGHT_HURT); // a buggy into an enemy sentry: both take it (asked before the hit: it may be the sentry's last)
			pHit->TakeDamage(v->pev, pDriver ? pDriver->pev : v->pev, CrushDamage(b.mo.speed, v->T().mass), DMG_CRUSH);
		}
		if (v->IsWreck()) // the ram was its end
			b.mo = Motion();
	}
	void Bumped(const Trace& tr, float lost) override
	{
		// the speed lost against it within a tenth of a second (a short command loses a little at a time)
		if (gpGlobals->time > v->m_flLostAt + 0.1f || gpGlobals->time < v->m_flLostAt)
			v->m_flLost = 0;
		v->m_flLostAt = gpGlobals->time;
		v->m_flLost += lost;
		if (v->m_flLost > 200 && !VehicleOf(Hit(tr)))
		{
			Emit(v->edict(), CHAN_BODY, SND_HIT, Clamp(0.4f + v->m_flLost / 900.0f, 0.4f, 1.0f), ATTN_NORM, 85 + RANDOM_LONG(0, 20));
			v->m_flLost = -1e6f; // once a bump
		}
	}
	void Landed(float hit) override
	{
		if (hit > 280 && v->T().seqLand >= 0 && gpGlobals->time >= v->m_flLandSeqEnd)
			v->m_flLandSeqEnd = gpGlobals->time + v->T().landTime; // the springs take it (the buggy's bounce)
		Emit(v->edict(), CHAN_BODY, SND_HIT, Clamp(0.4f + hit / 1500.0f, 0.4f, 1.0f), ATTN_NORM, 70 + RANDOM_LONG(0, 10));
	}
};

static_assert(BTN_JUMP == IN_JUMP && BTN_FORWARD == IN_FORWARD && BTN_BACK == IN_BACK && BTN_MOVELEFT == IN_MOVELEFT && BTN_MOVERIGHT == IN_MOVERIGHT,
	"h9_vehicle_move.h's buttons are the engine's");

// The body the movement steps: this vehicle's place, heading, tilt, speed, steering, fall and the ground under its four points.
Body CH9Vehicle::GetBody() const
{
	Body b;
	b.origin = W(pev->origin);
	b.yaw = m_flYaw;
	b.pitch = m_flPitch;
	b.roll = m_flRoll;
	b.toPitch = m_flTargetPitch;
	b.toRoll = m_flTargetRoll;
	b.mo = m_mo;
	b.fall = m_flFall;
	for (int i = 0; i < 4; i++)
		b.ground[i] = m_flGround[i];
	b.grounded = m_bGrounded;
	return b;
}

// A step's result taken as the vehicle's own, and the entity put there.
void CH9Vehicle::SetBody(const Body& b)
{
	m_flYaw = b.yaw;
	m_flPitch = b.pitch;
	m_flRoll = b.roll;
	m_flTargetPitch = b.toPitch;
	m_flTargetRoll = b.toRoll;
	m_mo = b.mo;
	m_flFall = b.fall;
	for (int i = 0; i < 4; i++)
		m_flGround[i] = b.ground[i];
	m_bGrounded = b.grounded;
	m_flZ = b.origin.z;
	UTIL_SetOrigin(pev, V(b.origin));
	pev->angles = Vector(m_flPitch, m_flYaw, m_flRoll);
}

// In the middle of a step: where the body is now, for the crush and the ram, which read the vehicle's own fields.
void CH9Vehicle::HoldBody(const Body& b)
{
	m_flYaw = b.yaw;
	m_mo = b.mo;
	pev->origin = V(b.origin);
}

// One step of the movement. A step that ended it (a ram) leaves the wreck where it was.
void CH9Vehicle::StepBody(const Input& in, float dt)
{
	if (IsAir())
	{
		AirStep(0, dt); // a helicopter with no command of a pilot's to step it by: the think's step (h9_heli_server.h)
		return;
	}
	Body b = GetBody();
	CH9VehWorld world(this);
	const Vector was = pev->origin;
	m_flCrushKeep = 1;
	DriveStep(T(), world, b, in, m_flTop, dt);
	b.mo.speed *= m_flCrushKeep; // running men over costs a little speed
	m_flCrushKeep = 1;
	if (m_bWreck)
	{
		pev->origin = was;
		return;
	}
	SetBody(b);
}

// A man of this vehicle's own side, a player or an msscript soldier (a monster with his side in pev->team), while mp_friendlyfire is 0.
bool CH9Vehicle::FriendlyMan(CBaseEntity* p)
{
	return friendlyfire.value == 0 && pev->team && p->pev->team == pev->team;
}

// Before the move: men on foot in the leading part of its path are pushed off it and, at speed, run over; for this move they are
// not solid, so that they do not stop it. CrushDone gives them their solid back.
void CH9Vehicle::CrushPrep(float dt)
{
	m_nPushed = 0;
	const float speed = fabsf(m_mo.speed);
	if (speed < 1)
		return;
	const Type& t = T();
	const float c = cosf(m_flYaw * RAD), s = sinf(m_flYaw * RAD);
	const Vector forward(c, s, 0), left(-s, c, 0);
	const float dir = m_mo.speed >= 0 ? 1.0f : -1.0f;
	const float reach = t.length / 2 + speed * dt + 40;
	CBasePlayer* pDriver = Crew(DriverSeat(t));
	entvars_t* pevBy = pDriver ? pDriver->pev : pev;
	CBaseEntity* pEntity = NULL;
	while ((pEntity = UTIL_FindEntityInSphere(pEntity, pev->origin, reach + t.width)) != NULL && m_nPushed < 16)
	{
		if (pEntity == this || pEntity->pev->solid == SOLID_NOT || !pEntity->IsAlive())
			continue;
		if (!pEntity->IsPlayer() && !(pEntity->pev->flags & FL_MONSTER))
			continue;
		const Vector d = pEntity->pev->origin - pev->origin;
		const float x = DotProduct(d, forward) * dir, y = DotProduct(d, left);
		if (x < 0 || x > reach || fabsf(y) > t.width / 2 + 20 || d.z < -40 || d.z > t.height - 4) // not one riding on its roof
			continue;
		const float away = y >= 0 ? 1.0f : -1.0f;
		const float damage = FriendlyMan(pEntity) ? 0 : CrushDamage(speed, t.mass);
		// once per H9VEH_CRUSH_GAP a man
		int slot = -1, oldest = 0;
		for (int i = 0; i < 8; i++)
		{
			if (m_iCrushEnt[i] == pEntity->entindex())
				slot = i;
			if (m_flCrushAt[i] < m_flCrushAt[oldest])
				oldest = i;
		}
		if (damage > 0 && (slot < 0 || gpGlobals->time >= m_flCrushAt[slot] + H9VEH_CRUSH_GAP))
		{
			slot = slot < 0 ? oldest : slot;
			m_iCrushEnt[slot] = pEntity->entindex();
			m_flCrushAt[slot] = gpGlobals->time;
			// blood and a thud; the body is left whole, to be thrown
			SpawnBlood(pEntity->pev->origin, pEntity->BloodColor(), damage);
			Emit(pEntity->edict(), CHAN_BODY, SND_HIT, Clamp(0.5f + speed / 800.0f, 0.5f, 1.0f), ATTN_NORM, 65 + RANDOM_LONG(0, 10));
			pEntity->TakeDamage(pev, pevBy, damage, DMG_CRUSH | DMG_NEVERGIB);
			m_flCrushKeep *= CrushKeep(t.mass);
			// many hard hits dent it a little, never past half its hull
			if (speed >= 250 && m_h.hull - 1 > m_h.hullMax * 0.5f)
				m_h.hull -= 1;
			if (pEntity->IsPlayer()) // flung with the hit, the dead too
			{
				Vector fling = forward * (m_mo.speed * 1.15f + 80 * dir) + left * (away * 180.0f);
				fling.z = 160.0f + speed * 0.35f;
				pEntity->pev->velocity = fling;
				pEntity->pev->flags &= ~FL_ONGROUND;
			}
		}
		else if (pEntity->IsPlayer() && pEntity->IsAlive())
		{
			Vector push = forward * (m_mo.speed + 60 * dir) + left * (away * 180.0f);
			push.z = 60.0f;
			pEntity->pev->velocity = push;
			pEntity->pev->flags &= ~FL_ONGROUND;
		}
		m_pushed[m_nPushed].ent = pEntity;
		m_pushed[m_nPushed].solid = pEntity->pev->solid;
		m_nPushed++;
		pEntity->pev->solid = SOLID_NOT;
	}
}

void CH9Vehicle::CrushDone()
{
	for (int i = 0; i < m_nPushed; i++)
	{
		CBaseEntity* p = m_pushed[i].ent;
		if (p && p->pev->solid == SOLID_NOT && p->IsAlive())
		{
			p->pev->solid = m_pushed[i].solid;
			UTIL_SetOrigin(p->pev, p->pev->origin); // relinked with its solid back
		}
	}
	m_nPushed = 0;
}

void CH9Vehicle::SentryHurt(float share)
{
	const float least = m_h.hullMax * 0.5f, left = m_h.hull - m_h.hullMax * share;
	if (m_h.hull > least)
		m_h.hull = left > least ? left : least;
}

// The hull has gone into an enemy sentry fast enough (h9_vehicle_move.h SentryRun): it is destroyed, by the driver's hand (st_sentry.sma's
// fw_damage takes it down, the explosion and its notes with it); metal, sparks, and a light mark on a vehicle that is no tank.
void CH9Vehicle::RunOverSentry(int ent, float speed)
{
	edict_t* e = INDEXENT(ent);
	CBaseEntity* p = RunsOver(pev->team, e) && e->pvPrivateData ? CBaseEntity::Instance(e) : NULL;
	if (!p)
		return;
	CBasePlayer* pDriver = Crew(DriverSeat(T()));
	const Vector at = p->pev->origin + Vector(0, 0, 28);
	const bool bags = e->v.iuser1 == H9VEH_KIND_SANDBAGS;
	p->TakeDamage(pev, pDriver ? pDriver->pev : pev, 100000.0f, DMG_CRUSH);
	if (bags)
	{
		s_staticsAt = -1; // st_build has taken it down (its own explosion and notes): no hull of it is met any more
		return;
	}
	if (p->pev->solid != SOLID_NOT)
		return; // something spared it
	for (int i = 0; i < 3; i++)
		UTIL_Sparks(at + Vector(RANDOM_FLOAT(-14, 14), RANDOM_FLOAT(-14, 14), RANDOM_FLOAT(-20, 16)));
	Emit(edict(), CHAN_BODY, SND_HIT, 1.0f, ATTN_NORM, 72 + RANDOM_LONG(0, 12));
	if (T().mass < CRUSH_HEAVY)
		SentryHurt(SENTRY_MIDDLE_HURT);
}

void CH9Vehicle::Ram(CH9Vehicle* pOther, const Vector& normal)
{
	if (gpGlobals->time < m_flNextRam || pOther->IsWreck())
		return;
	const Vector mine = Velocity(), theirs = pOther->Velocity();
	const float closing = DotProduct(mine - theirs, -normal);
	if (closing <= RAM_MIN)
		return;
	m_flNextRam = gpGlobals->time + H9VEH_RAM_GAP;
	CBasePlayer* pMine = Crew(DriverSeat(T()));
	CBasePlayer* pTheirs = pOther->Crew(DriverSeat(pOther->T()));
	const float toThem = RamDamage(closing, T().mass), toMe = RamDamage(closing, pOther->T().mass);
	pOther->TakeDamage(pev, pMine ? pMine->pev : pev, toThem, DMG_CRUSH);
	TakeDamage(pOther->pev, pTheirs ? pTheirs->pev : pOther->pev, toMe, DMG_CRUSH);
	pOther->Shove(-normal * (closing * T().mass / (T().mass + pOther->T().mass)));
	Emit(edict(), CHAN_BODY, SND_HIT, 1.0f, ATTN_NORM, 80 + RANDOM_LONG(0, 15));
}

// Another vehicle's push (World::Push): moved along `by` up to what it meets (the map, a third vehicle), heading and speed kept.
// The driver's client hears of it in the next H9VehSt and eases to it, as from a shove.
void CH9Vehicle::Pressed(const V3& by, int pusher)
{
	if (m_bWreck || IsAir() || m_bDeployed || !(Len(by) > 0.01f))
		return;
	Body b = GetBody();
	CH9VehWorld world(this);
	Nudge(T(), world, b, by, pusher);
	UTIL_SetOrigin(pev, V(b.origin));
	FitBox();
	pev->nextthink = gpGlobals->time;
}

// The ground under it where it stands (a spawn, a wreck): four traces down set the height, the pitch and the roll.
void CH9Vehicle::Settle(float dt)
{
	Body b = GetBody();
	CH9VehWorld world(this);
	h9veh::Settle(T(), world, b, dt);
	SetBody(b);
}

// After a step: the box that holds the turned body, the tread phase, the steered wheels.
void CH9Vehicle::AfterStep(float dt)
{
	const Type& t = T();
	FitBox();
	if (m_mo.speed != 0 || m_mo.yawRate != 0)
		FreeMen(); // a man its box now holds is put beside it
	// the tread phase: the faster track's travel (a pivot turns both)
	if (t.treads)
	{
		const float pivot = fabsf(m_mo.yawRate) * RAD * t.track / 2;
		const float travel = (fabsf(m_mo.speed) > pivot ? m_mo.speed : (m_mo.yawRate >= 0 ? pivot : -pivot)) * dt;
		if (gpGlobals->time >= m_flNextPhase || fabsf(travel) < 0.001f)
		{
			const int was = m_iPhase;
			m_iPhase = TreadAdvance(m_flTreadAlong, m_iPhase, travel, t.treadStep, 1);
			if (m_iPhase != was)
				m_flNextPhase = gpGlobals->time + 0.05f; // at most 20 steps a second, so it never strobes backwards
		}
		else
			m_flTreadAlong += travel;
	}
	if (t.drive == DRIVE_WHEELED)
	{
		SetBoneController(2, m_mo.steer);
		SetBoneController(3, m_mo.steer);
	}
}

// THE DRIVER'S COMMANDS. A driven vehicle is stepped once for each of its driver's commands, by the command's own length
// (DriverCmd, from his PlayerPostThink through Use), not by the think: his client steps the same commands at once on his screen
// and the two stay one (docs/STRATEGY.txt 8.10.3). The think steps it only with nobody at the wheel, or while the driver's commands
// do not come (a stalled connection: it brakes).
#define H9VEH_CMD_BUDGET 0.5f // seconds of the driver's commands kept in hand: a burst after a stall is stepped, a sped-up clock is not
#define H9VEH_CMD_FILL 1.05f  // the budget fills a little faster than the server's time, for a client's clock that runs a little fast
#define H9VEH_CMD_SILENT 0.5f // with none of his commands for this long the think steps it (and brakes)
#define H9VEH_STATE_REST 0.2f // seconds between two H9VehSt while it stands


// CmdStart: the command a player's frame is about to run (its tag is the driver's client's, h9_vehicle_move.h).
void H9Vehicle_CmdStart(const edict_t* player, const struct usercmd_s* cmd)
{
	const int index = ENTINDEX((edict_t*)player);
	if (index < 1 || index >= 256 || !cmd)
		return;
	s_cmd[index].tag = TagOfCmd(cmd->impact_position[0]);
	s_cmd[index].msec = cmd->msec;
	s_cmd[index].buttons = cmd->buttons;
	s_cmd[index].chase = AimOfCmd(cmd->impact_position[2], s_cmd[index].over);
	H9Heli_CmdStart(index, cmd); // a pilot's look (h9_heli_server.h)
}

// Whether his command says that he looks from the camera behind, and how far over his eye its line runs (the MG Tower's, h9_towerman.cpp).
bool H9Vehicle_CmdBehind(int index, float& over)
{
	over = index > 0 && index < 256 && s_cmd[index].chase ? s_cmd[index].over : 0;
	return index > 0 && index < 256 && s_cmd[index].chase;
}

// Who drives now: a new driver starts with no command stepped and a little budget.
void CH9Vehicle::DriverNow()
{
	CBasePlayer* pDriver = Crew(DriverSeat(T()));
	CBaseEntity* pWas = m_hCmdDriver;
	if (pWas == pDriver)
		return;
	m_hCmdDriver = pDriver;
	m_iCmdTag = 0;
	m_iSentTag = -1;
	m_flCmdBudget = H9VEH_CMD_BUDGET * 0.5f;
	m_nCmds = 0;
	m_flSilent = 0;
	m_flAskedOff = 0;
}

// A person who holds W or S at the wheel of a deployed artillery piece means to drive it (a bot had put its legs down, or he does not know
// the key): it packs up. Not from under another person at its gun. st_arty_drive_pack 0: only by its key.
#define H9VEH_ASK_OFF 0.7f // seconds held
void CH9Vehicle::PackByKeys(CBasePlayer* pDriver, int buttons, float dt)
{
	const bool person = (pDriver->pev->flags & FL_FAKECLIENT) == 0;
	if (person && (buttons & (IN_FORWARD | IN_BACK)) != 0)
		m_flDroveAt = gpGlobals->time;
	if (!SlowDeploy(T()) || (m_iDeploy != DEP_SET && m_iDeploy != DEP_DOWN) || !person ||
		(buttons & (IN_FORWARD | IN_BACK)) == 0 || StCvar("st_arty_drive_pack", 1) == 0)
	{
		m_flAskedOff = 0;
		return;
	}
	m_flAskedOff += dt;
	if (m_flAskedOff < H9VEH_ASK_OFF)
		return;
	m_flAskedOff = 0;
	CBasePlayer* pGunner = TurretSeat(T(), Occupied()) >= 0 ? Crew(TurretSeat(T(), Occupied())) : NULL;
	if (pGunner && pGunner != pDriver && !(pGunner->pev->flags & FL_FAKECLIENT))
		return;
	Deploy(false);
}

// One command of the driver's: the vehicle steps by it.
void CH9Vehicle::DriverCmd(CBasePlayer* pDriver)
{
	const int index = pDriver->entindex();
	if (m_bWreck || index < 1 || index >= 256)
		return;
	if ((pDriver->pev->flags & FL_FAKECLIENT) && PilotOn())
		return; // the pilot drives: a bot's own commands step nothing (h9_vehicle_ai.h)
	DriverNow();
	m_nCmds++;
	float dt = s_cmd[index].msec * 0.001f;
	if (dt > m_flCmdBudget)
		dt = m_flCmdBudget; // more commands than time has passed: the rest are not stepped
	m_flCmdBudget -= dt;
	if (dt > 0)
	{
		PackByKeys(pDriver, s_cmd[index].buttons, dt);
		if (IsAir())
			AirStep(index, dt); // a helicopter flies by its pilot's command: his keys and his look (h9_heli_server.h)
		else
			StepBody(HeldInput(s_cmd[index].buttons, true), dt);
		if (m_bWreck)
			return;
		AfterStep(dt);
	}
	if (s_cmd[index].tag)
		m_iCmdTag = s_cmd[index].tag;
}

// The think's part of the driving. With a driver whose commands come it only fills his budget; else it steps the vehicle itself.
void CH9Vehicle::Drive(float dt)
{
	if (PilotOn())
	{
		PilotDrive(dt); // the AI at the wheel (h9_vehicle_ai.h)
		return;
	}
	DriverNow();
	CBasePlayer* pDriver = Crew(DriverSeat(T()));
	if (pDriver)
	{
		m_flCmdBudget = V_min(m_flCmdBudget + dt * H9VEH_CMD_FILL, H9VEH_CMD_BUDGET);
		m_flSilent = m_nCmds > 0 ? 0 : m_flSilent + dt;
		m_nCmds = 0;
		if (m_flSilent < H9VEH_CMD_SILENT)
			return;
	}
	StepBody(HeldInput(0, false), dt);
	if (m_bWreck)
		return;
	AfterStep(dt);
}

// H9VehSt: the driver's vehicle as it is after the last command of his that was stepped, for his client's prediction: every think
// while it moves, five times a second while it stands. Nothing to a bot.
void CH9Vehicle::SendState()
{
	if (IsAir())
	{
		AirSendState(); // a helicopter's own word to its pilot, H9HeliSt (h9_heli_server.h)
		return;
	}
	CBasePlayer* pDriver = Crew(DriverSeat(T()));
	if (!g_iH9VehStMsg || !pDriver || m_bWreck || (pDriver->pev->flags & FL_FAKECLIENT))
		return;
	const float now = gpGlobals->time;
	const bool moving = m_mo.speed != 0 || m_mo.yawRate != 0 || !m_bGrounded || fabsf(m_mo.steer) > 0.01f;
	if (m_iSentTag == m_iCmdTag && now < m_flSentAt + H9VEH_STATE_REST)
		return;
	if (!moving && m_iSentTag >= 0 && now < m_flSentAt + H9VEH_STATE_REST)
		return;
	m_iSentTag = m_iCmdTag;
	m_flSentAt = now;
	const Wire w = Pack(m_iCmdTag, GetBody(), m_flTop, m_bDeployed, EngineOut(), m_iTracks); // the engine out: his client holds it too
	const float floats[5] = {w.x, w.y, w.z, w.yaw, w.speed};
	MESSAGE_BEGIN(MSG_ONE_UNRELIABLE, g_iH9VehStMsg, NULL, pDriver->edict());
	WRITE_SHORT(w.tag);
	WRITE_BYTE(w.flags);
	for (float f : floats)
	{
		int bits;
		memcpy(&bits, &f, sizeof(bits));
		WRITE_LONG(bits);
	}
	WRITE_SHORT(w.pitch);
	WRITE_SHORT(w.roll);
	WRITE_SHORT(w.toPitch);
	WRITE_SHORT(w.toRoll);
	WRITE_SHORT(w.steer);
	WRITE_SHORT(w.fall);
	for (int g : w.ground)
		WRITE_SHORT(g);
	WRITE_SHORT(w.top);
	MESSAGE_END();
}

// ---- the turret and the guns -------------------------------------------------------------------------------------------------------

// The point under a crew man's crosshair (AimPoint): from his seat's eye, or along his camera's line when he looks from behind the vehicle.
Vector CH9Vehicle::AimedAt(CBasePlayer* p, const Vector& seatEye, const Vector& pivot, float nearest, int monsters, bool* hit)
{
	const int index = p->entindex();
	const bool chase = index > 0 && index < 256 && s_cmd[index].chase;
	UTIL_MakeVectors(p->pev->v_angle);
	const V3 look = W(gpGlobals->v_forward);
	Vector eye = seatEye;
	if (chase)
		eye = World(ChaseMiddle(T())) + V(Mul(ViewUp(p->pev->v_angle.x, p->pev->v_angle.y), s_cmd[index].over));
	if (hit)
		*hit = false;
	return V(h9veh::AimPoint(W(eye), look, W(pivot), chase, nearest, H9VEH_AIM_RANGE, [&](V3 from, V3 to) {
		TraceResult tr;
		UTIL_TraceLine(V(from), V(to), monsters ? dont_ignore_monsters : ignore_monsters, edict(), &tr);
		if (hit)
			*hit = !tr.fStartSolid && tr.flFraction < 1.0f && UTIL_PointContents(tr.vecEndPos + gpGlobals->v_forward * 2) != CONTENTS_SKY;
		return tr.fStartSolid ? from : W(tr.vecEndPos);
	}));
}

// The artillery's gun (8.4): deployed, laid by its gunner on his target (his own aim, or a mark of the side's) along the arc ArtySolve
// gives; not deployed, held in its travel lock. m_vecAim is where the shells will land (the HUD's mark).
void CH9Vehicle::AimArty(float dt)
{
	const Type& t = T();
	const int seat = TurretSeat(t, Occupied());
	CBasePlayer* p = Crew(seat);
	const Weapon& w = t.weapons[0];
	float wantYaw = 0, wantPitch = Max(0, t.cabMin);
	m_shot = ArtyShot();
	m_bLaid = false;
	if ((p || AiGunner()) && m_iDeploy == DEP_SET)
	{
		bool have = false;
		for (int i = 0; i < m_nMarks && m_iTarget >= 0; i++)
			if (m_iMarkSlot[i] == m_iTarget)
			{
				m_vecTarget = m_vecMarks[i];
				have = true;
			}
		if (!p)
			have = PilotArtyMark(); // the AI gunner: a mark in range with nobody of the side near it (h9_vehicle_ai.h)
		if (!have && p)
		{
			// his own aim: the point he looks at, within his sight (not the sky)
			m_iTarget = -1;
			const Vector at = AimedAt(p, World(SeatEye(t, seat, m_tu.yaw, m_tu.pitch)), World(TurnYaw(t.gunPivot, t.turretPivot, m_tu.yaw)), 0, 0, &have);
			if (have)
				m_vecTarget = at;
			else
				DirAngles(LocalDir(gpGlobals->v_forward), wantYaw, wantPitch), wantPitch = m_tu.pitch;
		}
		if (have)
		{
			const Vector muzzle = World(Mounted(t, ON_GUN, w.muzzle, m_tu.yaw, m_tu.pitch));
			m_shot = ArtySolve(W(muzzle), W(m_vecTarget), GRAVITY * w.gravity, StCvar("st_arty_min", 2000), StCvar("st_arty_max", 10000), t.gunMax);
			if (m_shot.why == ARTY_OK)
				DirAngles(LocalDir(V(m_shot.vel)), wantYaw, wantPitch);
			else
			{
				const Vector pivot = World(TurnYaw(t.gunPivot, t.turretPivot, m_tu.yaw));
				float pitchUnused;
				DirAngles(LocalDir(m_vecTarget - pivot), wantYaw, pitchUnused);
				wantPitch = m_tu.pitch;
			}
		}
		m_vecAim = have ? m_vecTarget : g_vecZero;
	}
	else
		m_vecAim = g_vecZero;
	const float turned = TurretStepOf(t, m_tu, wantYaw, wantPitch, dt);
	m_flTurnedFor = turned > 0.05f ? m_flTurnedFor + dt : 0;
	SetBoneController(0, m_tu.yaw);
	SetBoneController(1, m_tu.pitch);
	m_bLaid = m_shot.why == ARTY_OK && fabsf(AngleDiff(wantYaw, m_tu.yaw)) < 0.75f && fabsf(wantPitch - m_tu.pitch) < 0.75f;
}

void CH9Vehicle::Aim(float dt)
{
	const Type& t = T();
	if (t.indirect)
	{
		AimArty(dt);
		return;
	}
	const int seat = TurretSeat(t, Occupied());
	CBasePlayer* p = Crew(seat);
	float turned = 0;
	if (p)
	{
		const Vector pivot = World(TurnYaw(t.gunPivot, t.turretPivot, m_tu.yaw));
		UTIL_MakeVectors(p->pev->v_angle);
		const Turret sight = SightOf(t, seat, m_tu, LocalDir(gpGlobals->v_forward));
		const Vector at = AimedAt(p, World(SeatEye(t, seat, sight.yaw, sight.pitch)), pivot, 0, 1);
		float wantYaw, wantPitch;
		DirAngles(LocalDir(at - pivot), wantYaw, wantPitch);
		turned = TurretStepOf(t, m_tu, wantYaw, wantPitch, dt);
	}
	else
		turned = PilotGunAim(dt); // nobody lays it: the AI gunner does, with an AI at the wheel (h9_vehicle_ai.h)
	m_flTurnedFor = turned > 0.05f ? m_flTurnedFor + dt : 0;
	if (!IsAir()) // (a helicopter has no turret: those two are a door gun's)
	{
		SetBoneController(0, m_tu.yaw);
		SetBoneController(1, m_tu.pitch);
	}
	// where the gun points now (the HUD's mark)
	int w[2];
	if (p && TurretWeapons(t, w) > 0)
	{
		const Vector muzzle = World(Mounted(t, ON_GUN, t.weapons[w[0]].muzzle, m_tu.yaw, m_tu.pitch));
		TraceResult tr;
		UTIL_TraceLine(muzzle, muzzle + WorldDir(GunDir(m_tu.yaw, m_tu.pitch)) * H9VEH_AIM_RANGE, dont_ignore_monsters, edict(), &tr);
		m_vecAim = tr.vecEndPos;
	}
}

// The seats' own guns that turn: each on what its gunner looks at, whatever the hull and the turret do meanwhile.
void CH9Vehicle::AimSeats(float dt)
{
	if (IsAir())
		AirGuns(dt); // the AI soldiers' (h9_heli_ai.h)
	const Type& t = T();
	for (int i = 0; i < t.nSeats && i < MAX_VEH_SEATS; i++)
	{
		const Swivel* w = SwivelOf(m_iType, i);
		if (!w)
			continue;
		if (CBasePlayer* p = Crew(i))
		{
			const Vector pivot = World(SwivelAt(t, *w, w->pivot, m_sw[i], m_tu.yaw));
			UTIL_MakeVectors(p->pev->v_angle);
			const Turret sight = SightOf(t, *w, m_sw[i], LocalDir(gpGlobals->v_forward), m_tu.yaw);
			const Vector at = AimedAt(p, World(SwivelEye(t, *w, m_tu.yaw, sight)), pivot, SWIVEL_NEAR, 1);
			SwivelStep(*w, m_sw[i], SwivelWant(*w, t.seats[i], LocalDir(at - pivot), m_tu.yaw), dt);
		}
		if (w->yawAt >= 0)
		{
			SetBoneController(w->yawAt, m_sw[i].yaw);
			SetBoneController(w->pitchAt, m_sw[i].pitch);
		}
		else
			SwivelWrite(*w, m_sw[i], pev->blending);
	}
}

// The seat's gun a weapon is, when it turns in the model.
const Swivel* CH9Vehicle::SwivelOfGun(const Weapon& w) const
{
	const Type& t = T();
	for (int i = 0; i < t.nSeats && i < MAX_VEH_SEATS && w.on != ON_GUN; i++)
		if (t.seats[i].weapon >= 0 && &t.weapons[t.seats[i].weapon] == &w)
			return SwivelOf(m_iType, i);
	return NULL;
}

void CH9Vehicle::Weapons()
{
	const unsigned occupied = Occupied();
	for (int seat = 0; seat < T().nSeats; seat++)
	{
		CBasePlayer* p = Crew(seat);
		if (!p || gpGlobals->time < m_flEntered[seat] + 0.3f)
			continue;
		int w[2];
		SeatWeapons(T(), occupied, seat, w);
		if (T().indirect && seat == TurretSeat(T(), occupied))
		{
			// the artillery's gunner: attack2 the next target (his aim, then each of the side's marks), attack fires
			const int pressed = p->pev->button & ~m_iArtyButtons;
			m_iArtyButtons = p->pev->button;
			if (pressed & IN_ATTACK2)
			{
				NextTarget(-2);
				pev->nextthink = gpGlobals->time;
			}
			if ((p->pev->button & IN_ATTACK) && w[0] >= 0)
				FireArty(w[0], p);
			continue;
		}
		// the seat's weapon groups (8.9.6): what attack and attack2 fire, by the mode F picks
		bool fire0, fire1;
		GroupFire(m_iGroup[seat], (p->pev->button & IN_ATTACK) != 0, (p->pev->button & IN_ATTACK2) != 0, fire0, fire1);
		if (fire0 && w[0] >= 0)
			Fire(seat, w[0], p);
		if (fire1 && w[1] >= 0)
			Fire(seat, w[1], p);
	}
	PilotGunFire(); // the AI gunner's shots (h9_vehicle_ai.h)
	for (int i = 0; i < T().nWeapons; i++)
	{
		if (m_flReloadAt[i] > 0 && gpGlobals->time >= m_flReloadAt[i])
		{
			m_flReloadAt[i] = 0;
			Emit(edict(), CHAN_ITEM, T().weapons[i].kind == WPN_ARTY ? SND_ARTY_RELOAD : SND_RELOAD, 0.8f, ATTN_NORM, PITCH_NORM);
		}
	}
}

// A shot's round and its heat (8.9.4, 8.9.5): none overheated, none with no ammunition (st_veh_ammo, st_veh_heat). True: it fires.
bool CH9Vehicle::Spend(int weapon, CBasePlayer* pShooter)
{
	const Weapon& w = T().weapons[weapon];
	if (m_heat.over)
	{
		Say(pShooter, "OVERHEATED: wait for it to cool");
		return false;
	}
	if (StCvar("st_veh_ammo", 1) != 0)
	{
		if (m_iAmmo[weapon] <= 0)
		{
			m_flNextFire[weapon] = gpGlobals->time + 0.6f;
			EMIT_SOUND_DYN(edict(), CHAN_WEAPON, "weapons/357_cock1.wav", 0.6f, ATTN_NORM, 0, 120); // the dry click
			Say(pShooter, "Out of ammunition: rearm at a Repair Depot or the factory's pad");
			return false;
		}
		m_iAmmo[weapon] = m_iAmmo[weapon] > w.salvo ? m_iAmmo[weapon] - w.salvo : 0;
	}
	if (StCvar("st_veh_heat", 1) != 0 && HeatShot(m_heat, w.heat, gpGlobals->time, Clamp(StCvar("st_veh_overheat_time", 4), 0.5f, 60)))
		Overheated();
	return true;
}

// It overheated (8.9.5): the steam and the cut-out, and the crew told.
void CH9Vehicle::Overheated()
{
	Emit(edict(), CHAN_VOICE, SND_OVERHEAT, 1.0f, ATTN_NORM, PITCH_NORM);
	m_flNextSteam = 0;
	for (int i = 0; i < MAX_VEH_SEATS; i++)
		if (Crew(i))
			ClientPrint(Crew(i)->pev, HUD_PRINTCENTER, "OVERHEATED");
}

// A turn of the starter of a stalled engine: RestartChance of st_veh_restart, less on a damaged hull. The think turns it every 1.2 s
// once st_veh_stall_time is over; h9_veh_act restart turns it at once (no sooner than that). True when it caught.
bool CH9Vehicle::Restart(bool asked)
{
	const float now = gpGlobals->time;
	if (!m_bStalled || now < m_flStallUntil || (now < m_flNextCrank && !asked) || m_bWreck)
		return false;
	m_flNextCrank = now + 1.2f;
	const float share = m_h.hull / (m_h.hullMax > 0 ? m_h.hullMax : 1);
	if (RANDOM_FLOAT(0, 1) < RestartChance(Clamp(StCvar("st_veh_restart", 50), 0, 100) / 100.0f, share))
	{
		m_bStalled = false;
		Emit(edict(), CHAN_VOICE, SND_CATCH, 0.9f, ATTN_NORM, PITCH_NORM);
		return true;
	}
	Emit(edict(), CHAN_VOICE, SND_CRANK, 0.9f, ATTN_NORM, 95 + RANDOM_LONG(0, 10));
	return false;
}

// Once a think: the heat (full throttle adds st_veh_throttle_heat a second, the vehicle sheds its heat out; 8.9.5), the overheat's
// end, the stalled engine's restarts, the steam while it is overheated.
void CH9Vehicle::HeatAndEngine(float dt)
{
	const float now = gpGlobals->time;
	if (StCvar("st_veh_heat", 1) == 0)
		m_heat = Heat();
	else
	{
		CBasePlayer* pDriver = Crew(DriverSeat(T()));
		const bool throttle = pDriver && !EngineOut() && m_bGrounded && (pDriver->pev->button & (IN_FORWARD | IN_BACK)) != 0;
		const float perSecond = throttle ? Max(0, StCvar("st_veh_throttle_heat", 2)) * (m_flThrottleKey > 0 ? m_flThrottleKey : 1) : 0;
		const int was = HeatTick(m_heat, m_flHeatOutKey > 0 ? m_flHeatOutKey : T().heatOut, perSecond, now, dt, Clamp(StCvar("st_veh_overheat_time", 4), 0.5f, 60));
		if (was > 0)
			Overheated();
		else if (was < 0)
			Emit(edict(), CHAN_VOICE, SND_CATCH, 0.8f, ATTN_NORM, 105); // it comes back
	}
	if (StCvar("st_veh_stall", 1) == 0)
		m_bStalled = false;
	if (m_bStalled && Occupied())
		Restart(false);
	if (m_heat.over && now >= m_flNextSteam && T().nFx > 0)
	{
		m_flNextSteam = now + 0.35f;
		const Fx& f = T().fx[0]; // the engine's
		const Vector at = World(Mounted(T(), f.on, f.at, m_tu.yaw, m_tu.pitch));
		MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, at);
		WRITE_BYTE(TE_SMOKE);
		WRITE_COORD(at.x + RANDOM_FLOAT(-8, 8));
		WRITE_COORD(at.y + RANDOM_FLOAT(-8, 8));
		WRITE_COORD(at.z);
		WRITE_SHORT(s_a.steam);
		WRITE_BYTE(RANDOM_LONG(14, 22));
		WRITE_BYTE(20);
		MESSAGE_END();
	}
}

// Each weapon's ammunition by that share of a full load (8.9.4: a depot, a factory's pad); how many weapons took any.
int CH9Vehicle::RearmBy(float share)
{
	int took = 0;
	for (int i = 0; i < T().nWeapons; i++)
	{
		const int was = m_iAmmo[i];
		m_iAmmo[i] = Rearm(was, T().weapons[i].ammo, share);
		took += m_iAmmo[i] > was;
	}
	took += DecoyRearm(m_decoys, share);
	return took;
}

// His seat's weapon groups (8.9.6): 1 attack fires the first, 2 the second, 3 both (0: the next). Only a seat with two weapons has more
// than the first.
bool CH9Vehicle::SetGroup(CBasePlayer* pPlayer, int mode)
{
	const int seat = SeatOfPlayer(pPlayer);
	if (seat < 0)
		return false;
	int w[2];
	SeatWeapons(T(), Occupied(), seat, w);
	const bool two = w[0] >= 0 && w[1] >= 0;
	if (!two)
	{
		ClientPrint(pPlayer->pev, HUD_PRINTCENTER, "One weapon group here");
		return false;
	}
	m_iGroup[seat] = mode >= GROUP_FIRST && mode <= GROUP_BOTH ? mode : NextGroup(m_iGroup[seat], two);
	static const char* const names[4] = {"", "Attack fires: %s", "Attack fires: %s", "Attack fires: both"};
	char line[96];
	snprintf(line, sizeof(line), names[m_iGroup[seat]], T().weapons[m_iGroup[seat] == GROUP_SECOND ? w[1] : w[0]].name);
	ClientPrint(pPlayer->pev, HUD_PRINTCENTER, line);
	m_iHudSum[seat] = -1;
	return true;
}

// The artillery's shot (8.4): only deployed, on a target in range, the gun laid on its arc and loaded (st_arty_rate). The shell lands
// within st_arty_spread of the mark (at the greatest range; nearer, less), st_arty_damage within st_arty_radius.
// The ground under a big gun's muzzle lifts what lies on it, drawn by each game that sees it (client.dll h9_weather_blast.inl). st_tank_blast is
// how strong, 0 off; share: this gun's.
static void GroundBlast(edict_t* pVehicle, const Vector& muzzle, const Vector& dir, float share)
{
	const float k = Clamp(st_tank_blast.value, 0, 2.5f) * share;
	if (k <= 0 || !g_iH9BlastMsg)
		return;
	const Vector from = muzzle + Vector(dir.x, dir.y, 0) * 24;
	TraceResult tr;
	UTIL_TraceLine(from, from - Vector(0, 0, 170), ignore_monsters, pVehicle, &tr);
	if (tr.fStartSolid || tr.flFraction >= 1.0f)
		return; // the ground is too far under it
	const float yaw = UTIL_VecToYaw(dir);
	MESSAGE_BEGIN(MSG_PVS, g_iH9BlastMsg, tr.vecEndPos + Vector(0, 0, 8));
	WRITE_COORD(tr.vecEndPos.x);
	WRITE_COORD(tr.vecEndPos.y);
	WRITE_COORD(tr.vecEndPos.z);
	WRITE_BYTE((int)(yaw * 256.0f / 360.0f) & 255);
	WRITE_BYTE((int)Clamp(k * (1.0f - 0.4f * tr.flFraction) * 100.0f, 1, 250));
	H9FarSpot_Write(tr.vecEndPos);
	MESSAGE_END();
}

void CH9Vehicle::FireArty(int weapon, CBasePlayer* pShooter)
{
	const Type& t = T();
	const Weapon& w = t.weapons[weapon];
	const float now = gpGlobals->time;
	if (m_bWreck)
		return;
	if (m_iDeploy != DEP_SET)
	{
		Say(pShooter, m_iDeploy == DEP_DOWN ? "Deploying..." : "Deploy first (Q), stopped");
		return;
	}
	if (m_shot.why != ARTY_OK)
	{
		char line[96];
		if (m_shot.why == ARTY_NEAR)
			snprintf(line, sizeof(line), "Too close: the least range is %.0f", StCvar("st_arty_min", 2000));
		else if (m_shot.why == ARTY_FAR)
			snprintf(line, sizeof(line), "Out of range: the most is %.0f", StCvar("st_arty_max", 10000));
		else if (m_shot.why == ARTY_STEEP)
			snprintf(line, sizeof(line), "No arc reaches it");
		else
			snprintf(line, sizeof(line), "No target: aim at the ground, or attack2 for a mark");
		Say(pShooter, line);
		return;
	}
	if (now < m_flNextFire[weapon])
		return;
	if (!m_bLaid)
	{
		Say(pShooter, "Laying the gun...");
		return;
	}
	if (!Spend(weapon, pShooter))
		return;
	const float rate = Clamp(StCvar("st_arty_rate", w.interval), 1, 120);
	m_flNextFire[weapon] = now + rate;
	const float maxRange = StCvar("st_arty_max", 10000), g = GRAVITY * w.gravity;
	const Vector muzzle = World(Mounted(t, ON_GUN, w.muzzle, m_tu.yaw, m_tu.pitch));
	const Vector dir = WorldDir(GunDir(m_tu.yaw, m_tu.pitch));
	V3 mark = ArtySpread(W(m_vecTarget), m_shot.range, maxRange, Max(0, StCvar("st_arty_spread", 150)), RANDOM_FLOAT(0, 1), RANDOM_FLOAT(0, 1));
	// the same ranges as AimArty laid the gun with: other ranges are another arc, and the shell left degrees above the barrel
	ArtyShot shot = ArtySolve(W(muzzle), mark, g, StCvar("st_arty_min", 2000), maxRange, t.gunMax, false);
	if (shot.why != ARTY_OK)
	{
		shot = m_shot;
		mark = W(m_vecTarget);
	}
	CH9VehShell* pShell = GetClassPtr((CH9VehShell*)NULL);
	if (pShell)
	{
		pShell->pev->origin = muzzle;
		pShell->pev->angles = UTIL_VecToAngles(V(shot.vel));
		pShell->Spawn();
		pShell->pev->owner = edict();
		pShell->pev->team = pev->team; // its side, for friendly fire (mp.dll change 97)
		pShell->m_hVehicle = this;
		pShell->m_hAttacker = pShooter;
		pShell->m_flDamage = Max(0, StCvar("st_arty_damage", w.damage));
		pShell->m_flRadius = Clamp(StCvar("st_arty_radius", w.radius), 16, 2000);
		pShell->m_flGravity = w.gravity;
		pShell->Arc(muzzle, V(shot.vel), shot.time, V(mark));
		pShell->Bore(World(Bore(t, w, m_tu.yaw, m_tu.pitch)));
		MESSAGE_BEGIN(MSG_BROADCAST, SVC_TEMPENTITY);
		WRITE_BYTE(TE_BEAMFOLLOW); // a pale trail of smoke behind it
		WRITE_SHORT(pShell->entindex());
		WRITE_SHORT(s_a.beam);
		WRITE_BYTE(12);
		WRITE_BYTE(4);
		WRITE_BYTE(210);
		WRITE_BYTE(200);
		WRITE_BYTE(185);
		WRITE_BYTE(110);
		MESSAGE_END();
	}
	SendFire(w, muzzle, dir);
	// the dust the shock raises round it
	for (int k = 0; k < 2; k++)
	{
		const Vector puff = pev->origin + Vector(RANDOM_FLOAT(-1, 1), RANDOM_FLOAT(-1, 1), 0).Normalize() * RANDOM_FLOAT(140, 220);
		MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, puff);
		WRITE_BYTE(TE_SMOKE);
		WRITE_COORD(puff.x);
		WRITE_COORD(puff.y);
		WRITE_COORD(puff.z + 6);
		WRITE_SHORT(s_a.smoke);
		WRITE_BYTE(35);
		WRITE_BYTE(6);
		MESSAGE_END();
	}
	GroundBlast(edict(), muzzle, dir, 1.4f);
	Emit(edict(), CHAN_WEAPON, SND_ARTY_FIRE, 1.0f, ATTN_NORM * 0.2f, 96 + RANDOM_LONG(0, 6));
	UTIL_ScreenShake(muzzle, 10.0f, 100.0f, 0.9f, 900.0f);
	if (t.seqFire >= 0)
	{
		m_iFireSeq = FireSeqFor(t, m_tu.pitch); // the recoil the gun house leaves room for at this elevation
		pev->sequence = m_iFireSeq;
		pev->frame = 0;
		pev->framerate = 1;
		ResetSequenceInfo();
		m_flFireSeqEnd = now + t.fireTime;
	}
	m_flReloadAt[weapon] = now + (rate > 2.0f ? rate - 1.7f : 0.3f);
	m_bLaid = false;
}

void CH9Vehicle::Fire(int seat, int weapon, CBasePlayer* pShooter)
{
	const Type& t = T();
	const Weapon& w = t.weapons[weapon];
	if (gpGlobals->time < m_flNextFire[weapon] || m_bWreck)
		return;
	if (!Spend(weapon, pShooter))
		return;
	m_flNextFire[weapon] = gpGlobals->time + IntervalOf(w);
	Vector muzzle, dir;
	if (w.on == ON_GUN)
	{
		muzzle = World(Mounted(t, ON_GUN, w.muzzle, m_tu.yaw, m_tu.pitch));
		dir = WorldDir(GunDir(m_tu.yaw, m_tu.pitch));
	}
	else if (const Swivel* sw = SwivelOfGun(w))
	{
		muzzle = World(SwivelAt(t, *sw, w.muzzle, m_sw[seat], m_tu.yaw));
		dir = WorldDir(SwivelDir(*sw, m_sw[seat], m_tu.yaw));
	}
	else
	{
		// a seat's own gun that does not turn in the model: along his view, held to its elevation from the hull's level
		muzzle = World(Mounted(t, w.on, w.muzzle, m_tu.yaw, m_tu.pitch));
		Vector look = m_vecAirPod; // (an AI pilot's rockets: h9_heli_ai.h)
		if (pShooter)
		{
			UTIL_MakeVectors(pShooter->pev->v_angle);
			look = gpGlobals->v_forward;
		}
		float yaw, pitch;
		DirAngles(LocalDir(look), yaw, pitch);
		const Seat& s = t.seats[seat];
		pitch = Clamp(pitch, s.pitchMin, s.pitchMax);
		if (s.yawMax > 0)
			yaw = Clamp(Wrap180(yaw), -s.yawMax, s.yawMax);
		dir = WorldDir(GunDir(yaw, pitch));
	}
	if (w.kind == WPN_CANNON)
	{
		const Swivel* sw = SwivelOfGun(w);
		FireCannon(w, muzzle, World(sw ? SwivelAt(t, *sw, sw->pivot, m_sw[seat], m_tu.yaw) : Bore(t, w, m_tu.yaw, m_tu.pitch)), dir, pShooter);
	}
	else
		FireMg(w, muzzle, dir, pShooter, weapon);
}

static bool SmokedNear(CBaseEntity* pFrom)
{
	Vector at;
	if (!GunPoint(pFrom, at))
		return false;
	for (int i = 0; i < s_nVehList; i++)
	{
		CH9Vehicle* v = static_cast<CH9Vehicle*>((CBaseEntity*)s_vehList[i]);
		if (v && v != pFrom && v->Smoked() && (v->pev->origin - at).Length() < 320)
			return true;
	}
	return false;
}

static bool GunPoint(CBaseEntity* pVehicle, Vector& at)
{
	if (!pVehicle || strncmp(STRING(pVehicle->pev->classname), "h9_veh_", 7) != 0)
		return false;
	CH9Vehicle* v = static_cast<CH9Vehicle*>(pVehicle);
	if (v->IsWreck())
		return false;
	at = v->AimPoint();
	return at != g_vecZero;
}

// A gun has fired: every client that sees it draws the flash and the smoke at its barrel's end as the barrel is drawn there
// (cl_dll/h9_vehflash.cpp). The muzzle at rest in the model's space; what it is on (ON_, or 8 and the seat whose own gun turns: Swivel);
// a gun that does not turn in the model also sends its way in the hull's frame.
void CH9Vehicle::SendFire(const Weapon& w, const Vector& muzzle, const Vector& dir)
{
	if (!s_iFireMsg)
		return;
	float yaw = 0, pitch = 0;
	if (w.on != ON_GUN)
		DirAngles(LocalDir(dir), yaw, pitch);
	MESSAGE_BEGIN(MSG_PVS, s_iFireMsg, muzzle);
	WRITE_SHORT(entindex());
	const Swivel* sw = SwivelOfGun(w);
	WRITE_BYTE(FireSize(w) | ((sw ? 8 + sw->seat : w.on) << 4));
	WRITE_COORD(w.muzzle.x);
	WRITE_COORD(w.muzzle.y);
	WRITE_COORD(w.muzzle.z);
	WRITE_SHORT((int)(Wrap180(yaw) * 90));
	WRITE_SHORT((int)(pitch * 90));
	MESSAGE_END();
}

void CH9Vehicle::FireCannon(const Weapon& w, const Vector& muzzle, const Vector& pivot, const Vector& dir, CBasePlayer* pShooter)
{
	const bool rocket = w.guided || w.salvo > 1, light = !rocket && w.damage < 300; // light: the light cannon and the grenade launcher
	const Vector right = CrossProduct(dir, Vector(0, 0, 1)).Normalize();
	const float row = w.apart > 0 ? w.apart : 7, step = w.salvo > 4 ? 0.05f : 0.09f;
	// a gun that turns on its own (an aircraft's, under the nose): its shells go where its sight is, however the machine flies
	const Vector leave = SwivelOfGun(w) ? V(AlongSight(W(dir), W(Velocity()), w.speed)) : dir;
	for (int k = 0; k < w.salvo; k++)
	{
		CH9VehShell* pShell = GetClassPtr((CH9VehShell*)NULL);
		if (!pShell)
			break;
		// a salvo leaves two abreast, one pair over the other, a little apart in speed and aim: it lands as a string of blasts
		Vector from = muzzle, way = leave;
		if (w.salvo > 1)
			from = from + right * ((k & 1) ? row : -row) + Vector(0, 0, (k & 2) ? -5 : 5);
		const float spread = w.spread * m_flWild + (m_flWild - 1) * 0.008f; // (a gun that shoots true has something to grow by)
		if (spread > 0)
			way = (way + right * RANDOM_FLOAT(-spread, spread) + Vector(0, 0, RANDOM_FLOAT(-spread, spread))).Normalize();
		pShell->pev->origin = from;
		pShell->pev->angles = UTIL_VecToAngles(way);
		pShell->Spawn();
		pShell->pev->velocity = way * (w.speed * (1 + step * k)) + Velocity();
		pShell->m_bGuided = w.guided;
		pShell->m_bRocket = w.guided || w.salvo > 1;
		pShell->pev->owner = edict();
		pShell->pev->team = pev->team; // its side, for friendly fire (mp.dll change 97)
		pShell->m_hVehicle = this;
		pShell->pev->iuser2 = T().drive == DRIVE_AIR ? m_iType : 0; // the kill is named after the aircraft (H9Vehicle_KillName)
		pShell->m_hAttacker = pShooter;
		pShell->m_flDamage = w.damage;
		pShell->m_flRadius = w.radius;
		pShell->m_flGravity = w.gravity;
		pShell->Bore(pivot + (from - muzzle));
		// the tracer: a bright trail behind it
		MESSAGE_BEGIN(MSG_BROADCAST, SVC_TEMPENTITY);
		WRITE_BYTE(TE_BEAMFOLLOW);
		WRITE_SHORT(pShell->entindex());
		WRITE_SHORT(s_a.beam);
		WRITE_BYTE(rocket ? 9 : 4); // life, tenths
		WRITE_BYTE(rocket ? 5 : 3); // width
		WRITE_BYTE(rocket ? 205 : 255);
		WRITE_BYTE(rocket ? 200 : 210);
		WRITE_BYTE(rocket ? 195 : 140);
		WRITE_BYTE(rocket ? 150 : 200);
		MESSAGE_END();
	}
	SendFire(w, muzzle, dir);
	if (rocket)
		EMIT_SOUND_DYN(edict(), CHAN_WEAPON, "weapons/rocketfire1.wav", 1.0f, ATTN_NORM * 0.5f, 0, 95 + RANDOM_LONG(0, 8));
	else
		Emit(edict(), CHAN_WEAPON, SND_CANNON, light ? 0.8f : 1.0f, ATTN_NORM * (light ? 0.6f : 0.35f), (w.speed < 2000 ? 165 : (light ? 122 : 95)) + RANDOM_LONG(0, 8));
	// the crew's and the near players' screens shake; the hull rocks in the fire sequence (a cannon's own: the tank's)
	if (!rocket && w.speed > 2000)
	{
		UTIL_ScreenShake(muzzle, light ? 4.0f : 8.0f, 120.0f, 0.6f, 700.0f);
		GroundBlast(edict(), muzzle, dir, light ? 0.5f : 1.0f);
	}
	if (T().seqFire >= 0 && TypeOf(m_iType).weapons[0].kind == WPN_CANNON && !rocket && w.speed > 2000 && &w == &T().weapons[0])
	{
		pev->sequence = T().seqFire;
		pev->frame = 0;
		pev->framerate = 1;
		ResetSequenceInfo();
		m_flFireSeqEnd = gpGlobals->time + T().fireTime;
	}
	const int index = (int)(&w - &T().weapons[0]);
	if (index >= 0 && index < MAX_VEH_WEAPONS)
		m_flReloadAt[index] = gpGlobals->time + (IntervalOf(w) > 1.5f ? IntervalOf(w) - 1.2f : 0.3f);
}

void CH9Vehicle::FireMg(const Weapon& w, const Vector& muzzle, const Vector& dirIn, CBasePlayer* pShooter, int weapon)
{
	Vector dir = dirIn;
	Vector right = CrossProduct(dir, Vector(0, 0, 1));
	if (right.Length() < 0.01f)
		right = Vector(1, 0, 0);
	right = right.Normalize();
	const Vector up = CrossProduct(right, dir).Normalize();
	const float spread = w.spread * m_flWild;
	dir = (dir + right * RANDOM_FLOAT(-spread, spread) + up * RANDOM_FLOAT(-spread, spread)).Normalize();
	TraceResult tr;
	UTIL_TraceLine(muzzle, muzzle + dir * H9VEH_AIM_RANGE, dont_ignore_monsters, edict(), &tr);
	H9Veh_RiderTrace(muzzle, muzzle + dir * H9VEH_AIM_RANGE, edict(), &tr);
	CBaseEntity* pHit = tr.pHit ? CBaseEntity::Instance(tr.pHit) : NULL;
	entvars_t* pevBy = pShooter ? pShooter->pev : pev;
	if (pHit && tr.flFraction < 1.0f)
	{
		// at a man its round does a share of what it does to a machine: at 1 he was dead in 0.7 s from 1200 units, half a hand gun's time from nearer
		const bool man = pHit->IsPlayer() || (pHit->pev->flags & FL_MONSTER) != 0;
		ClearMultiDamage();
		pHit->TraceAttack(pevBy, man ? w.damage * V_max(0.0f, StCvar("st_veh_mg_men", 0.45f)) : w.damage, dir, &tr, DMG_BULLET | DMG_NEVERGIB);
		ApplyMultiDamage(pev, pevBy);
		if (pHit->IsBSPModel() || pHit->edict() == ENT(0))
			UTIL_GunshotDecalTrace(&tr, DECAL_GUNSHOT1 + RANDOM_LONG(0, 4));
	}
	m_iRounds[weapon]++;
	if (w.tracerEvery > 0 && m_iRounds[weapon] % w.tracerEvery == 0)
	{
		MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, muzzle);
		WRITE_BYTE(TE_TRACER);
		WRITE_COORD(muzzle.x);
		WRITE_COORD(muzzle.y);
		WRITE_COORD(muzzle.z);
		WRITE_COORD(tr.vecEndPos.x);
		WRITE_COORD(tr.vecEndPos.y);
		WRITE_COORD(tr.vecEndPos.z);
		MESSAGE_END();
	}
	if (m_iRounds[weapon] % 2 == 0)
		SendFire(w, muzzle, dir);
	Emit(edict(), w.on == ON_GUN ? CHAN_WEAPON : CHAN_AUTO, SND_MG, 0.85f, ATTN_NORM, 94 + RANDOM_LONG(0, 12));
	// the MG's own fire sequence (the APC's and the truck's) while it stands
	if (T().seqFire >= 0 && TypeOf(m_iType).weapons[0].kind == WPN_MG && fabsf(m_mo.speed) < CRAWL)
	{
		if (pev->sequence != T().seqFire)
		{
			pev->sequence = T().seqFire;
			pev->frame = 0;
			pev->framerate = 1;
			ResetSequenceInfo();
		}
		m_flFireSeqEnd = gpGlobals->time + T().fireTime;
	}
}

// ---- animation, sounds, effects ----------------------------------------------------------------------------------------------------

void CH9Vehicle::Animate(float dt)
{
	if (IsAir())
	{
		AirAnimate(dt); // a helicopter's rotor (h9_heli_server.h)
		return;
	}
	const Type& t = T();
	const float now = gpGlobals->time;
	int want = t.seqIdle;
	float rate = 1;
	const bool moving = fabsf(m_mo.speed) > CRAWL || fabsf(m_mo.yawRate) > 2;
	const int fireSeq = m_iFireSeq >= 0 ? m_iFireSeq : t.seqFire; // the artillery's by the elevation it fired at
	if (now < m_flFireSeqEnd && t.seqFire >= 0)
		want = fireSeq;
	else if (now < m_flLandSeqEnd && t.seqLand >= 0)
		want = t.seqLand;
	else if (SlowDeploy(t) && (m_iDeploy == DEP_DOWN || m_iDeploy == DEP_UP))
	{
		want = m_iDeploy == DEP_DOWN ? t.seqDeploy : t.seqUndeploy; // the legs over the deploy's time
		rate = m_flDeployTime > 0 ? Clamp(t.deploySeqTime / m_flDeployTime, 0.05f, 4) : 1;
	}
	else if (m_bDeployed && t.seqDeployed >= 0)
		want = t.seqDeployed;
	else if (now < m_flRampEnd && !moving && t.seqRampOpen >= 0)
		want = now < m_flRampEnd - 1.0f ? t.seqRampOpen : t.seqRampClose;
	else if (moving && t.seqDrive >= 0)
	{
		want = t.seqDrive;
		rate = t.drivePerFrame > 0 ? m_mo.speed / t.drivePerFrame : Clamp(fabsf(m_mo.speed) / 150.0f, 0.4f, 2.0f);
	}
	if (want < 0)
		want = 0;
	if (!Occupied() && want == t.seqIdle)
		rate = 0; // the engine is off: the idle's shiver stops
	// The client plays a sequence on by itself from its animtime and framerate: the frame is sent again only when the sequence or
	// the rate changes (by a twentieth), not every think, so a vehicle at a steady speed costs no bandwidth for its animation.
	if (pev->sequence != want)
	{
		pev->sequence = want;
		pev->frame = 0;
		pev->framerate = (want == fireSeq && now < m_flFireSeqEnd) || want == t.seqLand ? 1 : rate;
		ResetSequenceInfo();
		if (want == t.seqRampOpen || (want == t.seqRampClose && t.seqRampClose >= 0))
			Emit(edict(), CHAN_AUTO, SND_RAMP, 0.7f, ATTN_NORM, PITCH_NORM);
	}
	else if ((want != fireSeq || now >= m_flFireSeqEnd) && want != t.seqLand && fabsf(rate - pev->framerate) > 0.05f * Max(fabsf(rate), 0.2f))
	{
		StudioFrameAdvance(0); // the frame it reached at the old rate, then the new rate from now
		if (pev->frame < 0) // StudioFrameAdvance wraps a loop only forwards
			pev->frame += 256 * (1 + (int)(-pev->frame / 256));
		pev->framerate = rate;
	}
	pev->skin = SkinOf(pev->team, DamageState(HealthShare(m_h)), m_iPhase, false, t.treads);
}

void CH9Vehicle::StopSounds()
{
	const Type& t = T();
	if (s_a.idle[m_iType])
		STOP_SOUND(edict(), CHAN_STATIC, t.sndIdle);
	if (s_a.rev[m_iType])
		STOP_SOUND(edict(), CHAN_STATIC, t.sndRev);
	if (s_a.move[m_iType])
		STOP_SOUND(edict(), CHAN_ITEM, t.sndMove);
	if (s_a.snd[SND_TURRET])
		STOP_SOUND(edict(), CHAN_STREAM, s_sndNames[SND_TURRET]);
	m_iEngine = 0;
	m_bMoveLoop = m_bTurretLoop = false;
	m_iEnginePitch = m_iMovePitch = 0;
	m_flMoveVol = 0;
}

// The loops: the engine (idle, or rev while it drives, its pitch by the speed), the tracks or tyres by the speed, the turret's
// traverse while it turns. A change of pitch or volume goes at most once per H9VEH_SND_GAP, and only for a real step.
void CH9Vehicle::Sounds()
{
	if (IsAir())
	{
		AirSounds(); // a helicopter's rotor loop runs with the rotor, crewed or not (h9_heli_server.h)
		return;
	}
	const Type& t = T();
	const float now = gpGlobals->time;
	if (!Occupied())
	{
		if (m_iEngine || m_bMoveLoop || m_bTurretLoop)
			StopSounds();
		return;
	}
	const float share = Clamp(fabsf(m_mo.speed) / (m_flTop > 1 ? m_flTop : 1), 0, 1);
	CBasePlayer* pDriver = Crew(DriverSeat(t));
	const bool throttle = pDriver && (pDriver->pev->button & (IN_FORWARD | IN_BACK | IN_MOVELEFT | IN_MOVERIGHT)) != 0;
	const int engine = EngineOut() ? 0 : ((throttle || share > 0.15f) && s_a.rev[m_iType] ? 2 : (s_a.idle[m_iType] ? 1 : 0)); // out: silent
	const int pitch = 85 + (int)(45 * share);
	if (engine != m_iEngine)
	{
		if (m_iEngine == 1)
			STOP_SOUND(edict(), CHAN_STATIC, t.sndIdle);
		else if (m_iEngine == 2)
			STOP_SOUND(edict(), CHAN_STATIC, t.sndRev);
		if (engine)
			EMIT_SOUND_DYN(edict(), CHAN_STATIC, engine == 2 ? t.sndRev : t.sndIdle, 0.8f, ATTN_NORM, 0, engine == 2 ? pitch : PITCH_NORM);
		m_iEngine = engine;
		m_iEnginePitch = pitch;
	}
	else if (engine == 2 && abs(pitch - m_iEnginePitch) >= 3 && now >= m_flNextSound)
	{
		EMIT_SOUND_DYN(edict(), CHAN_STATIC, t.sndRev, 0.8f, ATTN_NORM, SND_CHANGE_PITCH, pitch);
		m_iEnginePitch = pitch;
		m_flNextSound = now + H9VEH_SND_GAP;
	}
	// the tracks or the tyres
	const bool rolling = fabsf(m_mo.speed) > 30 || (t.drive == DRIVE_TRACKED && fabsf(m_mo.yawRate) > 5);
	if (s_a.move[m_iType])
	{
		const float vol = Clamp(0.3f + 0.6f * share, 0.3f, 0.9f);
		const int mp = 80 + (int)(40 * share);
		if (rolling && !m_bMoveLoop)
		{
			EMIT_SOUND_DYN(edict(), CHAN_ITEM, t.sndMove, vol, ATTN_NORM, 0, mp);
			m_bMoveLoop = true;
			m_flMoveVol = vol;
			m_iMovePitch = mp;
		}
		else if (!rolling && m_bMoveLoop)
		{
			STOP_SOUND(edict(), CHAN_ITEM, t.sndMove);
			m_bMoveLoop = false;
		}
		else if (m_bMoveLoop && now >= m_flNextSound && (abs(mp - m_iMovePitch) >= 4 || fabsf(vol - m_flMoveVol) >= 0.08f))
		{
			EMIT_SOUND_DYN(edict(), CHAN_ITEM, t.sndMove, vol, ATTN_NORM, SND_CHANGE_PITCH | SND_CHANGE_VOL, mp);
			m_flMoveVol = vol;
			m_iMovePitch = mp;
			m_flNextSound = now + H9VEH_SND_GAP;
		}
	}
	// the turret's traverse
	if (s_a.snd[SND_TURRET])
	{
		const bool turning = m_flTurnedFor > 0.1f;
		if (turning && !m_bTurretLoop)
		{
			EMIT_SOUND_DYN(edict(), CHAN_STREAM, s_sndNames[SND_TURRET], 0.5f, ATTN_IDLE, 0, PITCH_NORM);
			m_bTurretLoop = true;
		}
		else if (!turning && m_bTurretLoop)
		{
			STOP_SOUND(edict(), CHAN_STREAM, s_sndNames[SND_TURRET]);
			m_bTurretLoop = false;
		}
	}
}

// Damage shown at the fx points: a thin smoke under two thirds of the health, thick smoke and sparks under a third, flames under a fifth of the
// hull.
void CH9Vehicle::Effects()
{
	const Type& t = T();
	const float now = gpGlobals->time;
	if (t.nFx <= 0 || IsAir()) // (a helicopter's: cl_dll/h9_helifx.cpp)
		return;
	const int state = DamageState(HealthShare(m_h));
	if (state > 0 && now >= m_flNextFx)
	{
		m_flNextFx = now + H9VEH_FX_GAP * RANDOM_FLOAT(0.7f, 1.3f);
		const Fx& f = t.fx[state == 1 ? 0 : RANDOM_LONG(0, t.nFx - 1)]; // the first stage: the engine alone
		const Vector at = World(Mounted(t, f.on, f.at, m_tu.yaw, m_tu.pitch));
		if (f.sparks)
		{
			MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, at);
			WRITE_BYTE(TE_SPARKS);
			WRITE_COORD(at.x);
			WRITE_COORD(at.y);
			WRITE_COORD(at.z);
			MESSAGE_END();
		}
		else
		{
			MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, at);
			WRITE_BYTE(TE_SMOKE);
			WRITE_COORD(at.x);
			WRITE_COORD(at.y);
			WRITE_COORD(at.z);
			WRITE_SHORT(s_a.smoke);
			WRITE_BYTE(state == 1 ? RANDOM_LONG(8, 12) : RANDOM_LONG(12, 20)); // the thin one is still seen from a thousand units off
			WRITE_BYTE(state == 1 ? 15 : 12);
			MESSAGE_END();
		}
	}
	if (m_h.hull < m_h.hullMax * FIRE_HULL && now >= m_flNextFlame)
	{
		m_flNextFlame = now + H9VEH_FIRE_GAP;
		const Fx& f = t.fx[0]; // the engine deck's
		const Vector at = World(Mounted(t, f.on, f.at, m_tu.yaw, m_tu.pitch)) + Vector(RANDOM_FLOAT(-12, 12), RANDOM_FLOAT(-12, 12), 8);
		MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, at);
		WRITE_BYTE(TE_SPRITE);
		WRITE_COORD(at.x);
		WRITE_COORD(at.y);
		WRITE_COORD(at.z);
		WRITE_SHORT(s_a.fire);
		WRITE_BYTE(RANDOM_LONG(6, 9));
		WRITE_BYTE(200);
		MESSAGE_END();
	}
}

// ---- the think -------------------------------------------------------------------------------------------------------------------

void CH9Vehicle::VehThink()
{
	float dt = gpGlobals->time - m_flLastThink; // the server's clock only
	m_flLastThink = gpGlobals->time;
	dt = Clamp(dt, 0, 0.1f);
	if (m_bWreck)
	{
		WreckThink();
		return;
	}
	// the crew: gone, dead or taken out by someone else; +use gets one out
	for (int i = 0; i < MAX_VEH_SEATS; i++)
	{
		CBaseEntity* pEntity = m_hCrew[i];
		if (!pEntity)
		{
			m_hCrew[i] = NULL; // a player who disconnected
			continue;
		}
		CBasePlayer* p = static_cast<CBasePlayer*>(pEntity);
		if (!p->IsAlive() || p->m_pTank != this)
		{
			m_hCrew[i] = NULL;
			if (p->pev->owner == edict() || (p->pev->effects & EF_NODRAW))
			{
				PlayerFree(p);
				SendSeat(p, -1);
			}
			continue;
		}
		if (m_bUsePressed[i])
		{
			m_bUsePressed[i] = false;
			if (gpGlobals->time > m_flEntered[i] + 0.3f)
			{
				p->m_pTank = NULL;
				Leave(p, false);
			}
		}
	}
	DecoyThink();
	if (dt > 0)
	{
		DeployTick();
		HeatAndEngine(dt);
		Drive(dt);
		SendState();
		Aim(dt);
		AimSeats(dt);
		Weapons();
		Animate(dt);
		Sounds();
		Effects();
	}
	PlaceCrew();
	SendCrew();
	UpdateFields();
	for (int i = 0; i < MAX_VEH_SEATS; i++)
		SendHud(i, false);
	const bool crewed = Occupied() != 0;
	const bool resting = !crewed && m_mo.speed == 0 && m_bGrounded;
	pev->nextthink = gpGlobals->time + (resting ? H9VEH_IDLE_THINK : H9VEH_RIDE_THINK);
}

// ---- the client's seat key, the plugins' commands ------------------------------------------------------------------------------------

static CH9Vehicle* VehicleOfPlayer(CBasePlayer* pPlayer)
{
	if (!pPlayer || pPlayer->m_pTank == NULL)
		return NULL;
	return VehicleOf(pPlayer->m_pTank);
}

// Whether the vehicle `host` sits in may run this sentry over: its client is told by the entity's startpos (client.cpp AddToFullPack), so
// that the driver's prediction goes through it as the server's step does (cl_dll/h9_vehicle_pred.cpp).
bool H9Veh_RunsOver(const edict_t* host, const edict_t* e)
{
	if (!e || (e->v.iuser1 != H9VEH_KIND_SENTRY && e->v.iuser1 != H9VEH_KIND_SANDBAGS) || !host || !host->pvPrivateData || !(host->v.flags & FL_CLIENT))
		return false;
	CH9Vehicle* p = VehicleOfPlayer((CBasePlayer*)CBaseEntity::Instance(const_cast<edict_t*>(host)));
	return p && !p->IsAir() && (e->v.iuser1 == H9VEH_KIND_SENTRY || p->T().mass >= CRUSH_HEAVY) && RunsOver(p->pev->team, e);
}

// A vehicle action of a seated player's (8.10.11): "deploy" (toggle; on, off), "target" (the artillery gunner's: next, aim, or a mark's
// slot 0..7), "group" (his seat's weapon groups: 1, 2, 3 both, alone the next), "restart" (the driver: a turn of a stalled engine's
// starter). From his keys (the client's h9_veh_act) or a plugin's menu (the server's h9_veh_act <player> ...). False: none of his.
static bool VehicleAct(CBasePlayer* pPlayer, const char* action, const char* arg)
{
	CH9Vehicle* pVehicle = VehicleOfPlayer(pPlayer);
	if (!pVehicle || !action || pVehicle->IsWreck())
		return false;
	const Type& t = pVehicle->T();
	const int seat = pVehicle->SeatOfPlayer(pPlayer);
	if (FStrEq(action, "deploy"))
	{
		if (!SlowDeploy(t) || seat < 0 || t.seats[seat].role == ROLE_PASSENGER)
			return false;
		const int state = pVehicle->DeployState();
		const bool on = arg && *arg ? atoi(arg) != 0 : (state == DEP_TRAVEL || state == DEP_UP);
		if (on && (pPlayer->pev->flags & FL_FAKECLIENT) && StCvar("st_arty_drive_pack", 1) != 0 && pVehicle->PersonDrives())
			return false; // a bot gunner waits until the person who drives has stood for a while
		const int why = pVehicle->Deploy(on);
		if (why == DEPLOY_MOVING)
			ClientPrint(pPlayer->pev, HUD_PRINTCENTER, "Stop first: it deploys only standing still");
		return why == DEPLOY_DONE;
	}
	if (FStrEq(action, "group"))
		return pVehicle->SetGroup(pPlayer, arg && *arg ? atoi(arg) : 0);
	if (FStrEq(action, "restart"))
	{
		if (!pVehicle->EngineOut() || seat != DriverSeat(t))
			return false;
		return pVehicle->Restart(true);
	}
	if (FStrEq(action, "target"))
	{
		if (!t.indirect || seat != TurretSeat(t, (unsigned)pVehicle->pev->iuser2))
			return false;
		if (!arg || !*arg || FStrEq(arg, "next"))
			return pVehicle->NextTarget(-2);
		return pVehicle->NextTarget(FStrEq(arg, "aim") ? -1 : atoi(arg));
	}
	if (FStrEq(action, "decoy"))
		return seat >= 0 && t.seats[seat].role != ROLE_PASSENGER && pVehicle->Decoy(pPlayer);
	return false;
}

// "h9_veh_seat N" (the number keys 1..8 in a vehicle, cl_dll/h9_vehicle_view.cpp): to seat N when it is free. "h9_veh_act <action> [arg]"
// (his keys in a vehicle: Q deploys, ...): VehicleAct.
bool H9Vehicle_ClientCommand(edict_t* pEntity)
{
	const char* cmd = CMD_ARGV(0);
	if (FStrEq(cmd, "h9_veh_act"))
	{
		CBasePlayer* pPlayer = static_cast<CBasePlayer*>(CBaseEntity::Instance(pEntity));
		if (pPlayer && CMD_ARGC() > 1)
			VehicleAct(pPlayer, CMD_ARGV(1), CMD_ARGC() > 2 ? CMD_ARGV(2) : "");
		return true;
	}
	if (!FStrEq(cmd, "h9_veh_seat"))
		return false;
	CBasePlayer* pPlayer = static_cast<CBasePlayer*>(CBaseEntity::Instance(pEntity));
	CH9Vehicle* pVehicle = VehicleOfPlayer(pPlayer);
	if (pVehicle && CMD_ARGC() > 1)
	{
		const int seat = atoi(CMD_ARGV(1)) - 1;
		if (!pVehicle->SwitchSeat(pPlayer, seat) && seat != pVehicle->SeatOfPlayer(pPlayer))
			ClientPrint(pPlayer->pev, HUD_PRINTCENTER, seat >= 0 && seat < pVehicle->T().nSeats ? "That seat is taken" : "No such seat");
	}
	return true;
}

// The use key looks 64 units round the player (player.cpp PlayerUse); the vehicle's E menu (st_menu) opens at st_menu_range from his eye. Between
// the two a tap of E did nothing: the vehicle he looks at within that reach is boarded too.
CBaseEntity* H9Vehicle_AimedAt(CBasePlayer* pPlayer)
{
	if (!pPlayer || s_nVehList <= 0)
		return NULL;
	const cvar_t* cv = CVAR_GET_POINTER("st_menu_range");
	const float reach = cv ? cv->value : 0.0f;
	if (reach <= 0)
		return NULL;
	const Vector eye = pPlayer->pev->origin + pPlayer->pev->view_ofs;
	UTIL_MakeVectors(pPlayer->pev->v_angle);
	TraceResult tr;
	UTIL_TraceLine(eye, eye + gpGlobals->v_forward * (reach < 256 ? reach : 256), dont_ignore_monsters, pPlayer->edict(), &tr);
	if (tr.flFraction >= 1.0f || FNullEnt(tr.pHit))
		return NULL;
	CBaseEntity* hit = CBaseEntity::Instance(tr.pHit);
	for (int i = 0; i < s_nVehList; i++)
	{
		if (hit && (CBaseEntity*)s_vehList[i] == hit)
			return hit;
	}
	return NULL;
}

// The kill feed's name for a vehicle's inflictor (its shell, the vehicle itself), NULL for anything else (multiplay_gamerules.cpp).
const char* H9Vehicle_KillName(const char* classname, const entvars_t* pevInflictor)
{
	if (!classname)
		return NULL;
	if (pevInflictor && pevInflictor->iuser1 == TOWER_AT && strcmp(classname, "h9_veh_shell") == 0)
		return TowerGunOf(TOWER_AT)->title; // CmdShot marked it
	if (strcmp(classname, "h9_veh_artyshell") == 0)
		return "Artillery";
	if (strcmp(classname, "h9_veh_shell") == 0)
		return pevInflictor && pevInflictor->iuser2 > TYPE_NONE && pevInflictor->iuser2 < TYPE_COUNT ? TypeOf(pevInflictor->iuser2).title : "Tank Cannon";
	const int type = TypeByClassname(classname);
	return type != TYPE_NONE ? TypeOf(type).title : NULL;
}

static CBasePlayer* ArgPlayer(int n)
{
	if (CMD_ARGC() <= n)
		return NULL;
	const int index = atoi(CMD_ARGV(n));
	CBaseEntity* p = index >= 1 && index <= gpGlobals->maxClients ? UTIL_PlayerByIndex(index) : NULL;
	return p && p->IsPlayer() ? static_cast<CBasePlayer*>(p) : NULL;
}

// h9_veh_soldier <side 1 to 4> <a folder of models/player, or a model's path>: who is shown as that side's soldier at a gun or in a seat (Strategy: st_build
// tells sides 3 and 4, whom mp_teammodels does not know). It has to be precached; "" or one that is not: side 3 has side 1's, side 4 side 2's.
static void CmdSoldier()
{
	const int side = CMD_ARGC() > 1 ? atoi(CMD_ARGV(1)) : 0;
	if (side < 1 || side > 4)
		return;
	const char* name = CMD_ARGC() > 2 ? CMD_ARGV(2) : "";
	char path[160];
	if (strstr(name, ".mdl"))
		snprintf(path, sizeof(path), "%s", name);
	else
		snprintf(path, sizeof(path), "models/player/%s/%s.mdl", name, name);
	const int index = *name && H9VehOnDisk(path) ? MODEL_INDEX(path) : 0;
	if (index > 0)
	{
		s_iSideModel[side] = index;
		snprintf(s_szSideModel[side], sizeof(s_szSideModel[side]), "%s", path);
	}
	else if (side > 2)
	{
		s_iSideModel[side] = s_iSideModel[side - 2];
		snprintf(s_szSideModel[side], sizeof(s_szSideModel[side]), "%s", s_szSideModel[side - 2]);
	}
}

static CH9Vehicle* ArgVehicle(int n)
{
	if (CMD_ARGC() <= n)
		return NULL;
	const int index = atoi(CMD_ARGV(n));
	if (index <= gpGlobals->maxClients || index >= gpGlobals->maxEntities)
		return NULL;
	edict_t* ent = INDEXENT(index);
	if (!ent || ent->free || !ent->pvPrivateData)
		return NULL;
	return VehicleOf(CBaseEntity::Instance(ent));
}

// h9_veh_board <player> <vehicle> [seat 1..8]: a plugin seats a player (a bot, a test); no seat: the nearest free one.
static void CmdBoard()
{
	CBasePlayer* p = ArgPlayer(1);
	CH9Vehicle* v = ArgVehicle(2);
	if (!p || !v)
	{
		g_engfuncs.pfnServerPrint("h9_veh_board <player> <vehicle entity> [seat 1-8]\n");
		return;
	}
	if (v->IsWreck() || !p->IsAlive() || p->m_pTank != NULL)
		return;
	int seat = CMD_ARGC() > 3 ? atoi(CMD_ARGV(3)) - 1 : -1;
	if (seat < 0)
	{
		unsigned occupied = (unsigned)v->pev->iuser2 | v->Barred(p);
		const V3 d = Make(p->pev->origin.x - v->pev->origin.x, p->pev->origin.y - v->pev->origin.y, 0);
		const float c = cosf(v->pev->angles.y * RAD), s = sinf(v->pev->angles.y * RAD);
		seat = NearestFreeSeat(v->T(), occupied, Make(d.x * c + d.y * s, -d.x * s + d.y * c, 0));
		if (seat < 0)
			seat = NearestFreeSeat(v->T(), v->SeatsTaken() | v->Barred(p), Make(d.x * c + d.y * s, -d.x * s + d.y * c, 0));
	}
	v->Board(p, seat);
}

static void CmdLeave()
{
	CBasePlayer* p = ArgPlayer(1);
	CH9Vehicle* v = VehicleOfPlayer(p);
	if (v)
	{
		p->m_pTank = NULL;
		v->Leave(p, !p->IsAlive());
	}
}

static void CmdRepair()
{
	CH9Vehicle* v = ArgVehicle(1);
	if (v && CMD_ARGC() > 2)
		v->RepairBy((float)atof(CMD_ARGV(2)));
}

// h9_veh_track <vehicle> <0 left|1 right> <0 on|1 off> (8.22): the plugins' repair, tests
static void CmdTrack()
{
	CH9Vehicle* v = ArgVehicle(1);
	if (v && CMD_ARGC() > 3)
		v->TrackSet(atoi(CMD_ARGV(2)) ? TRACK_RIGHT : TRACK_LEFT, atoi(CMD_ARGV(3)) != 0);
}

static void CmdRemove()
{
	CH9Vehicle* v = ArgVehicle(1);
	if (v)
		v->RemoveNow();
}

// h9_veh_act <player> <action> [arg]: a vehicle action for a seated player (the menus: st_api.inc st_vehicle_act); VehicleAct.
static void CmdAct()
{
	CBasePlayer* p = ArgPlayer(1);
	if (!p || CMD_ARGC() < 3)
	{
		g_engfuncs.pfnServerPrint("h9_veh_act <player> <deploy|target|group|restart> [arg]\n");
		return;
	}
	VehicleAct(p, CMD_ARGV(2), CMD_ARGC() > 3 ? CMD_ARGV(3) : "");
}

// h9_veh_marks <vehicle> <n> [<slot> <kind> <x> <y> <z>] x n: the marks of its side the artillery may fire at (st_vehicles, as they
// change: the commander's attack marks, the players' order marks; 8.4). n 0 clears them.
static void CmdMarks()
{
	CH9Vehicle* v = ArgVehicle(1);
	if (!v || CMD_ARGC() < 3)
		return;
	int n = atoi(CMD_ARGV(2));
	n = n < 0 ? 0 : (n > 8 ? 8 : n);
	int slot[8], kind[8];
	Vector at[8];
	int got = 0;
	for (int i = 0; i < n && 3 + i * 5 + 4 < CMD_ARGC(); i++)
	{
		const int a = 3 + i * 5;
		slot[got] = atoi(CMD_ARGV(a));
		kind[got] = atoi(CMD_ARGV(a + 1));
		at[got] = Vector((float)atof(CMD_ARGV(a + 2)), (float)atof(CMD_ARGV(a + 3)), (float)atof(CMD_ARGV(a + 4)));
		got++;
	}
	v->SetMarks(got, slot, kind, at);
}

// h9_veh_rearm <vehicle> <share 0..1>: each weapon's ammunition by that share of a full load (st_factory: a depot's pad, the factory's).
static void CmdRearm()
{
	CH9Vehicle* v = ArgVehicle(1);
	if (v && CMD_ARGC() > 2)
		v->RearmBy((float)atof(CMD_ARGV(2)));
}

// h9_veh_lock <vehicle> <share 0..1>: something locks on to it (a tower, a launcher): its crew's warning, held 0.4 s.
static void CmdLock()
{
	CH9Vehicle* v = ArgVehicle(1);
	if (v && CMD_ARGC() > 2)
		v->Threaten(false, (float)atof(CMD_ARGV(2)));
}

// h9_veh_missile <vehicle> <x> <y> <z> <the entity that fires> [player it is credited to]: an anti-air missile from there after the vehicle
// (st_aa_damage; its side is the firing entity's pev team). It leaves a little upward of its target.
static void CmdMissile()
{
	CH9Vehicle* v = ArgVehicle(1);
	const int from = CMD_ARGC() > 5 ? atoi(CMD_ARGV(5)) : 0;
	if (!v || v->IsWreck() || from <= 0 || from >= gpGlobals->maxEntities)
		return;
	edict_t* pentFrom = INDEXENT(from);
	if (FNullEnt(pentFrom))
		return;
	const Vector at((float)atof(CMD_ARGV(2)), (float)atof(CMD_ARGV(3)), (float)atof(CMD_ARGV(4)));
	CH9VehShell* pShell = GetClassPtr((CH9VehShell*)NULL);
	if (!pShell)
		return;
	const Vector way = ((v->pev->origin + Vector(0, 0, v->T().height * 0.5f) - at).Normalize() + Vector(0, 0, 0.3f)).Normalize();
	pShell->pev->origin = at;
	pShell->pev->angles = UTIL_VecToAngles(way);
	pShell->Spawn();
	pShell->pev->velocity = way * SEEK_SPEED;
	pShell->m_hSeek = v;
	pShell->pev->owner = pentFrom;
	pShell->pev->team = pentFrom->v.team;
	pShell->m_hVehicle = CBaseEntity::Instance(pentFrom);
	CBasePlayer* pBy = ArgPlayer(6);
	pShell->m_hAttacker = pBy ? static_cast<CBaseEntity*>(pBy) : CBaseEntity::Instance(pentFrom);
	pShell->m_flDamage = Clamp(StCvar("st_aa_damage", SEEK_DAMAGE), 0, 10000);
	pShell->m_flRadius = 160;
	MESSAGE_BEGIN(MSG_BROADCAST, SVC_TEMPENTITY);
	WRITE_BYTE(TE_BEAMFOLLOW);
	WRITE_SHORT(pShell->entindex());
	WRITE_SHORT(s_a.beam);
	WRITE_BYTE(14); // life, tenths
	WRITE_BYTE(6);  // width
	WRITE_BYTE(215);
	WRITE_BYTE(215);
	WRITE_BYTE(215);
	WRITE_BYTE(170);
	MESSAGE_END();
	EMIT_SOUND_DYN(pentFrom, CHAN_WEAPON, "weapons/rocketfire1.wav", 1.0f, ATTN_NORM * 0.4f, 0, 88 + RANDOM_LONG(0, 6));
}

// h9_veh_shot <the entity that fires> <x> <y> <z> <dir x> <y> <z> <damage> <radius> <the blast's damage> [player it is credited to]: a tank's
// shell from there along that way, for a building's gun: st_build.sma's Anti-Tank Gun. What it strikes takes the damage, what is near it
// the blast's. Its side is the firing entity's pev team, and its iuser1 that one's (the building's kind).
static const float SHOT_SPEED = 4500, SHOT_GRAVITY = 0.25f; // as the tank's cannon; st_build.sma's SB_AT_SPEED and SB_AT_FALL lay the gun by them
static void CmdShot()
{
	const int from = CMD_ARGC() > 10 ? atoi(CMD_ARGV(1)) : 0;
	if (from <= gpGlobals->maxClients || from >= gpGlobals->maxEntities)
		return;
	edict_t* pentFrom = INDEXENT(from);
	if (FNullEnt(pentFrom))
		return;
	float v[9];
	for (int i = 0; i < 9; i++)
		v[i] = (float)atof(CMD_ARGV(2 + i));
	const Vector at(v[0], v[1], v[2]), way = Vector(v[3], v[4], v[5]).Normalize();
	CH9VehShell* pShell = way.Length() > 0.5f ? GetClassPtr((CH9VehShell*)NULL) : NULL;
	if (!pShell)
		return;
	pShell->pev->origin = at;
	pShell->pev->angles = UTIL_VecToAngles(way);
	pShell->Spawn();
	pShell->pev->velocity = way * SHOT_SPEED;
	pShell->pev->owner = pentFrom;
	pShell->pev->team = pentFrom->v.team;
	pShell->pev->iuser1 = pentFrom->v.iuser1;
	pShell->m_hVehicle = CBaseEntity::Instance(pentFrom);
	CBasePlayer* pBy = ArgPlayer(11);
	pShell->m_hAttacker = pBy ? static_cast<CBaseEntity*>(pBy) : CBaseEntity::Instance(pentFrom);
	pShell->m_flDamage = Clamp(v[6], 0, 10000);
	pShell->m_flRadius = Clamp(v[7], 0, 1000);
	pShell->m_flSplash = Clamp(v[8], 0, 10000);
	pShell->m_flGravity = SHOT_GRAVITY;
	pShell->Bore(at - way * 110); // the barrel's end is through a wall: the wall is met
	// as the tank's (FireCannon): st_vfx finds it by its class and this life
	MESSAGE_BEGIN(MSG_BROADCAST, SVC_TEMPENTITY);
	WRITE_BYTE(TE_BEAMFOLLOW);
	WRITE_SHORT(pShell->entindex());
	WRITE_SHORT(s_a.beam);
	WRITE_BYTE(4); // life, tenths
	WRITE_BYTE(3); // width
	WRITE_BYTE(255);
	WRITE_BYTE(210);
	WRITE_BYTE(140);
	WRITE_BYTE(200);
	MESSAGE_END();
	Emit(pentFrom, CHAN_WEAPON, SND_CANNON, 1.0f, ATTN_NORM * 0.35f, 108 + RANDOM_LONG(0, 6));
	UTIL_ScreenShake(at, 5.0f, 120.0f, 0.5f, 500.0f);
	GroundBlast(pentFrom, at, way, 0.7f);
}

// h9_rocket_seek <player> <vehicle|0>: his rocket launcher has a lock on it: the next rocket he fires within half a second goes after it, and no other
// until the lock was let go (0) and made again.
static struct
{
	EHANDLE target;
	float until;
	bool spent; // a rocket has gone with it
} s_seek[MAX_PLAYERS + 2];
static void CmdSeek()
{
	CBasePlayer* p = ArgPlayer(1);
	if (!p)
		return;
	CH9Vehicle* v = ArgVehicle(2);
	auto& s = s_seek[p->entindex()];
	if (!v)
		s.spent = false;
	else if (s.spent && gpGlobals->time <= s.until && s.until <= gpGlobals->time + 1)
		v = NULL;
	else
		s.spent = false;
	s.target = v;
	s.until = gpGlobals->time + 0.5f;
}
CBaseEntity* H9VehSeekOf(CBaseEntity* pPlayer)
{
	const int i = pPlayer ? pPlayer->entindex() : 0;
	if (i < 1 || i > MAX_PLAYERS || gpGlobals->time > s_seek[i].until || s_seek[i].until > gpGlobals->time + 1)
		return NULL;
	CBaseEntity* v = s_seek[i].target;
	s_seek[i].target = NULL;
	if (v)
	{
		s_seek[i].spent = true;
		SERVER_COMMAND(UTIL_VarArgs("h9_rocket_spent %d\n", i)); // st_aa.amxx: he locks again from here
	}
	return v;
}
float H9VehSeekDamage() { return Clamp(StCvar("st_aa_damage", SEEK_DAMAGE), 0, 10000); }

static void CmdDeploy()
{
	CH9Vehicle* v = ArgVehicle(1);
	if (v && CMD_ARGC() > 2)
		v->Deploy(atoi(CMD_ARGV(2)) != 0);
}

// h9_veh_driver <vehicle> <player|0|-1>: only that player drives it (0 anyone, -1 nobody): Strategy's command truck and its commander.
static void CmdDriver()
{
	CH9Vehicle* v = ArgVehicle(1);
	if (v && CMD_ARGC() > 2)
		v->SetDriver(atoi(CMD_ARGV(2)));
}

static void CmdList()
{
	int n = 0;
	for (int i = TYPE_NONE + 1; i < TYPE_COUNT; i++)
	{
		if (!HasRow(i))
			continue;
		CBaseEntity* pEntity = NULL;
		while ((pEntity = UTIL_FindEntityByClassname(pEntity, TypeOf(i).classname)) != NULL)
		{
			n++;
			g_engfuncs.pfnServerPrint(UTIL_VarArgs("  #%d %s side %d at %.0f %.0f %.0f health %.0f/%.0f seats %x%s\n", pEntity->entindex(),
				TypeOf(i).title, (int)pEntity->pev->team, pEntity->pev->origin.x, pEntity->pev->origin.y, pEntity->pev->origin.z,
				pEntity->pev->health, pEntity->pev->max_health, pEntity->pev->iuser2, pEntity->pev->iuser3 ? " (wreck)" : ""));
		}
	}
	g_engfuncs.pfnServerPrint(UTIL_VarArgs("%d vehicle(s)\n", n));
}

#include "h9_vehicle_ai.h" // the AI at the wheel: its members and commands (mp.dll change 95)

void H9Vehicle_Init()
{
	H9Vehicle_AiInit();
	CVAR_REGISTER(&h9_veh_shell_gib);
	CVAR_REGISTER(&h9_veh_hatch_open);
	CVAR_REGISTER(&h9_veh_crew_bodies);
	CVAR_REGISTER(&h9_veh_tank_reload);
	CVAR_REGISTER(&h9_veh_seat_notice);
	CVAR_REGISTER(&st_tank_blast);
	H9Heli_Init(); // h9_heli_ceiling (h9_heli_server.h)
	g_engfuncs.pfnAddServerCommand("h9_veh_board", CmdBoard);
	g_engfuncs.pfnAddServerCommand("h9_veh_leave", CmdLeave);
	g_engfuncs.pfnAddServerCommand("h9_veh_repair", CmdRepair);
	g_engfuncs.pfnAddServerCommand("h9_veh_remove", CmdRemove);
	g_engfuncs.pfnAddServerCommand("h9_veh_track", CmdTrack);
	g_engfuncs.pfnAddServerCommand("h9_veh_deploy", CmdDeploy);
	g_engfuncs.pfnAddServerCommand("h9_veh_list", CmdList);
	g_engfuncs.pfnAddServerCommand("h9_veh_driver", CmdDriver);
	g_engfuncs.pfnAddServerCommand("h9_veh_act", CmdAct);
	g_engfuncs.pfnAddServerCommand("h9_veh_marks", CmdMarks);
	g_engfuncs.pfnAddServerCommand("h9_veh_rearm", CmdRearm);
	g_engfuncs.pfnAddServerCommand("h9_veh_lock", CmdLock);
	g_engfuncs.pfnAddServerCommand("h9_veh_missile", CmdMissile);
	g_engfuncs.pfnAddServerCommand("h9_veh_shot", CmdShot);
	g_engfuncs.pfnAddServerCommand("h9_veh_soldier", CmdSoldier);
	g_engfuncs.pfnAddServerCommand("h9_rocket_seek", CmdSeek);
}

// ---- the helicopter ----------------------------------------------------------------------------------------------------------------
#include "h9_heli_server.h" // CH9Vehicle's Air* members (it needs the whole class, so it comes last)
#include "h9_heli_ai.h"     // its AI pilot and AI gunners (8.11.8)
