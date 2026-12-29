/***
*  h9_vehicle_calc.h -- Strategy's ground vehicles with no engine (docs/STRATEGY.txt 8, 8.9; the server is h9_vehicle.cpp).
*
*  Everything about a vehicle that can be worked out without a game, shared by the server (dlls/h9_vehicle.cpp), the client
*  (cl_dll/h9_vehicle_view.cpp: the seat's eye, the crew's HUD) and the test (dlls/tests/vehicle_test.cpp):
*    - the TYPE TABLE: one row per vehicle (tank, APC, truck): its model, mass, design (8.9: chassis speed, engine power, weight),
*      handling, hull, armour plates by facing, the turret's pivots, rates and limits, its seats (role, eye, body, weapons) and
*      weapons (muzzle, damage, splash, interval, spread, a shell's speed and fall), its sequences, skins, fx points and exits. The
*      numbers of the bones, attachments and fx points are the models' own (export-weapons/strategy/vehicles/<v>/source/rig.json);
*    - the design's top speed (8.9.2), armour by facing (8.9.3) and where a hit lands, the damage it does, repair;
*    - the seats: the nearest free seat, the seat that lays the turret, where a body leaves;
*    - the frames: the model's own rotation (the engine draws a studio model with AngleMatrix of (-pitch, yaw, roll): pitch is
*      nose up, roll lifts the LEFT side), a point on the turret or the gun turned by the controllers, the aim's angles;
*    - the turret's traverse (a rate, the gun's limits), the crush and ram formulas, the skin, the tread phase;
*    - the handling: a tracked hull pivots in place, a wheeled one steers its front wheels (a bicycle about its axles);
*    - the ground under four points (height, pitch, roll) and the fall.
*
*  THE MESSAGES (registered by the server, h9_vehicle.cpp; read by the client):
*    H9Veh     to one player, when he takes a seat, changes seat or leaves:
*                byte seat (255: he is out), short the vehicle's entity, byte type, byte side,
*                short hull max, short armour max front, left, right, rear (the design's, which keys may change)
*    H9VehHud  to each of the crew, when something on it changed and at most H9VEH_HUD_GAP apart:
*                short entity, byte occupied seats (a bit each), short hull, short armour front, left, right, rear,
*                byte the turret weapon's readiness (0..255, 255 ready), byte the second weapon's, byte flags (1 the turret is his,
*                2 overheated, 4 deployed, 8 the engine stalled, 16 heat at the warning), short speed,
*                short aim x, short y, short z (where the gun he lays points: the client marks it)
*
*  No engine here.
***/
#pragma once

#include <math.h>
#include <string.h>

#include "h9_vehicle_models.h"

namespace h9veh
{
const float RAD = 0.017453292f; // a degree, in radians

// THE SIDES: how many fight, 2 unless the server says 3 or 4 (h9_vehicle.cpp SidesLook, from the plugins' st_sides_play). Every question
// about a side is asked here: 0 is nobody and 99 Strategy's neutral defenders, neither is a side.
const int SIDES_MOST = 4;
inline int& SidesRef()
{
	static int n = 2;
	return n;
}
inline void SidesSet(int n) { SidesRef() = n < 2 ? 2 : (n > SIDES_MOST ? SIDES_MOST : n); }
inline bool IsSide(int side) { return side >= 1 && side <= SidesRef(); }
// Whether other is a side that fights side. For two sides: other == 3 - side.
inline bool IsFoe(int side, int other) { return IsSide(side) && IsSide(other) && side != other; }

struct V3
{
	float x, y, z;
};
inline V3 Make(float x, float y, float z)
{
	V3 v;
	v.x = x;
	v.y = y;
	v.z = z;
	return v;
}
inline V3 Add(V3 a, V3 b) { return Make(a.x + b.x, a.y + b.y, a.z + b.z); }
inline V3 Sub(V3 a, V3 b) { return Make(a.x - b.x, a.y - b.y, a.z - b.z); }
inline V3 Mul(V3 a, float s) { return Make(a.x * s, a.y * s, a.z * s); }
inline float Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float Len(V3 a) { return sqrtf(Dot(a, a)); }
inline V3 Norm(V3 a)
{
	const float l = Len(a);
	return l > 1e-6f ? Mul(a, 1.0f / l) : Make(1, 0, 0);
}
inline float Clamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float Max(float a, float b) { return a > b ? a : b; }
inline float Approach(float target, float value, float step)
{
	if (value < target)
		return value + step < target ? value + step : target;
	return value - step > target ? value - step : target;
}
// an angle's difference, wrapped to -180..180
inline float AngleDiff(float to, float from)
{
	float d = fmodf(to - from, 360.0f);
	if (d >= 180.0f)
		d -= 360.0f;
	else if (d < -180.0f)
		d += 360.0f;
	return d;
}
inline float Wrap180(float a) { return AngleDiff(a, 0.0f); }

// ---- the table -------------------------------------------------------------------------------------------------------------------

enum
{
	TYPE_NONE,
	TYPE_TANK,
	TYPE_APC,
	TYPE_TRUCK,
	TYPE_BUGGY, // the light buggy (M3, third pass)
	TYPE_ARTY,  // the self-propelled artillery piece (8.4; M3, third pass)
	TYPE_HELI,  // the helicopter (8.11; M4's flight spike): DRIVE_AIR, flown by h9_heli_move.h
	TYPE_WALKER,  // no row (HasRow): the Mech walker's pilot is a player wearing the Mech (st_mech.amxx; STRATEGY.txt 8.5); st_api.inc's number
	TYPE_GUNSHIP, // the armed helicopter (8.16)
	TYPE_SUPPLY,  // the supply lorry (st_supply.amxx): what it carries shows on its bed
	TYPE_VTOL,    // the VTOL gunship (8.11.9): two tilting fans, a pilot and a gunner
	TYPE_COUNT
};
enum
{
	DRIVE_TRACKED, // pivots in place (the tank)
	DRIVE_WHEELED, // steers its front wheels (controllers 2 and 3)
	DRIVE_AIR      // flies: nothing of Step, DriveStep or the ground points is its own (h9_heli_move.h steps it)
};
enum
{
	ON_HULL,   // a point that moves with the hull alone
	ON_TURRET, // turns with the turret (controller 0)
	ON_GUN     // turns with the turret and pitches with the gun (controller 1)
};
enum
{
	ROLE_DRIVER,
	ROLE_GUNNER,    // lays the turret and fires its guns
	ROLE_COMMANDER, // a gun of his own (the tank's pintle MG)
	ROLE_PASSENGER, // looks round; fires nothing
	ROLE_HQ         // the command truck's command seat (STRATEGY.txt 15.7): the commander in his top-down view, closed, his client's own camera;
	                // taken only by name (h9_veh_board ... seat): never the nearest seat, never a seat key, never an AI's
};
enum
{
	WPN_NONE,
	WPN_CANNON, // a shell on an arc, splash where it lands
	WPN_MG,     // hitscan rounds
	WPN_ARTY    // indirect fire: a shell laid on a mark, not on what the gunner sees (8.4: ArtySolve)
};
enum
{
	FACE_FRONT,
	FACE_LEFT,
	FACE_RIGHT,
	FACE_REAR,
	FACE_COUNT
};
enum
{
	MAX_VEH_SEATS = 8,
	MAX_VEH_WEAPONS = 4,
	MAX_VEH_FX = 13,
	MAX_VEH_EXITS = 6,
	MAX_EXIT_SPOTS = MAX_VEH_EXITS + 7,
	NO_SEQ = -1
};

struct Weapon
{
	const char* name; // the HUD's and the kill feed's
	int kind;         // WPN_
	int on;           // ON_GUN: the turret's own (fired by whoever lays it); ON_TURRET: a seat's gun aimed free within its limits
	V3 muzzle;        // model space, at rest
	float damage;     // a round's or a shell's
	float radius;     // a shell's splash: full damage to a quarter of it, nothing past it (8.4, the Mech rocket's falloff)
	float interval;   // seconds between two shots (a cannon's reload)
	float spread;     // a round's cone, as a tangent
	float speed;      // a shell's, units a second
	float gravity;    // a shell's fall, a share of 800 units a second squared
	int tracerEvery;  // a tracer every this many rounds (0 none)
	int ammo;         // a full load (8.9.4; rounds or shells), refilled at a depot or a factory's pad
	float heat;       // heat a shot (8.9.4, 8.9.5)
	int salvo;        // rounds that leave at one shot (the rocket pod's 4); 1 for the rest
	bool guided;      // flies to where the gun points until it lands (the missile)
	float apart;      // a salvo's two rows: this far to each side of the muzzle (0: a pod's 7)
};

// A tank's big gun, stock or of a design: it loads by h9_veh_tank_reload.
inline bool HeavyCannon(const Weapon& w) { return w.kind == WPN_CANNON && !w.guided && w.salvo <= 1 && w.damage >= 300; }
// How large a gun's flash is (H9VehFire; the client's sizes by the same numbers, cl_dll/h9_vehflash_calc.h): an MG's, the light cannon's and the
// grenade launcher's, a rocket's, the cannon's, the howitzer's.
inline int FireSize(const Weapon& w)
{
	return w.kind == WPN_ARTY ? 4 : (w.kind == WPN_MG ? 0 : (w.guided || w.salvo > 1 ? 2 : (HeavyCannon(w) ? 3 : 1)));
}

struct Seat
{
	const char* name;
	int role;           // ROLE_
	int eyeOn;          // ON_: what the eye turns with
	V3 eye;             // where his view is, model space at rest
	V3 sit;             // where his body is held (model space; on the hull)
	bool turret;        // he lays the turret and fires its guns (ON_GUN weapons)
	int weapon;         // a gun of the seat's own (the type's weapon index; -1 none): on attack
	float pitchMin;     // that gun's elevation, degrees from the turret's level
	float pitchMax;
	bool open;          // an open seat (8.1): a bullet that strikes the rider (OpenSeatHit) hurts him, and blasts reach him
	float yawMax;       // that gun's reach to each side of ahead, degrees; 0 all round
};

struct Fx
{
	int on;      // ON_HULL or ON_TURRET
	V3 at;       // model space at rest
	V3 out;      // the way out of the surface
	bool sparks; // sparks; else smoke
};

struct Type
{
	const char* classname;
	const char* title;
	const char* model;
	const char* wreck;
	int drive;
	float mass; // tons, for crushing and ramming
	// the design (8.9.2): top speed = chassisTop x power x (1.25 - 0.5 x weight / maxWeight), kept within 0.4 and 1.15 of chassisTop
	float chassisTop, power, weight, maxWeight;
	float backShare; // the top speed backwards, a share of forwards
	float accel, brake, coast;
	float turnRate;  // tracked: the pivot's degrees a second at a standstill; wheeled: the steering's degrees a second
	float maxSteer;  // wheeled: the front wheels' greatest angle
	float grip;      // wheeled: the sideways pull its tyres hold, units a second squared; faster than that allows the wheels turn less (0: no limit)
	float frontDist, rearDist, track; // the four ground points: the front and rear axle (or the tracks' ends) and the width between
	float length, width, height;      // the body, for collision; the origin is on the ground at its middle
	float maxStep;                    // the highest rise it climbs
	float hull;                       // the hull's own health (8.9.1), under the armour
	int plates[3];                    // front, each side, rear (8.9.3)
	float plateArmour;                // armour a plate gives its facing
	float bulletScale;                // 8.1: bullets do this share (0.10 armoured, 0.5 light)
	V3 turretPivot, gunPivot;         // model space at rest
	float traverse, elevate;          // degrees a second
	float gunMin, gunMax;             // the gun's elevation limits
	bool driverTurret;                // with the gunner's seat empty the driver lays the turret and fires its guns
	int nSeats;
	Seat seats[MAX_VEH_SEATS];
	int nWeapons;
	Weapon weapons[MAX_VEH_WEAPONS];
	float drivePerFrame; // units the drive sequence covers at framerate 1 (0: none, the drive sequence plays at speed / 150)
	int seqIdle, seqDrive, seqFire, seqRampOpen, seqRampClose, seqDeployed;
	float fireTime;    // seconds the fire sequence takes
	bool treads;       // skins have a tread phase (x 10)
	float treadStep;   // units of track a phase step stands for
	int nFx;
	Fx fx[MAX_VEH_FX];
	int nExits;
	V3 exits[MAX_VEH_EXITS]; // rig.json's own exits (the APC's spawn points behind the ramp), for passengers; model space
	const char* sndIdle;
	const char* sndRev;
	const char* sndMove;
	// the third pass
	bool crewBody;     // the model shows its crew: bodypart 1 the driver, 2 the gunner (pev->body = driver + 2 x gunner; CrewBody)
	int seqLand;       // a hard landing's bounce (NO_SEQ none)
	float landTime;    // seconds it takes
	// a deploy that takes time (the artillery's legs and spade: 8.4): NO_SEQ for an instant one (the APC's pose, the truck)
	int seqDeploy, seqUndeploy;
	float deploySeqTime; // seconds the deploy sequence takes at framerate 1 (the code plays it over the deploy's own time)
	float deployTime;    // the deploy's time when the server sets none (st_arty_deploy)
	bool indirect;       // the gunner lays the gun on a target (his aim or a mark) by ArtySolve, not along his look
	float cabFrom, cabArc, cabMin; // the gun keeps at least cabMin of elevation from cabFrom to cabArc degrees off ahead, to both sides (GunFloor)
	float heatOut;       // heat it sheds a second (8.9.1's chassis; a design's engine changes it: the key "heatout")
	// the fire sequence by the gun's elevation (the artillery's: a recoil the gun house's floor leaves room for, FireSeqFor); NO_SEQ none
	int seqFireMid, seqFireHigh, seqFireTop;
	float fireMidAt, fireHighAt, fireTopAt; // the elevations each starts at
};

inline Weapon Wpn(const char* name, int kind, int on, V3 muzzle, float damage, float radius, float interval, float spread,
	float speed, float gravity, int tracerEvery)
{
	Weapon w;
	w.name = name;
	w.kind = kind;
	w.on = on;
	w.muzzle = muzzle;
	w.damage = damage;
	w.radius = radius;
	w.interval = interval;
	w.spread = spread;
	w.speed = speed;
	w.gravity = gravity;
	w.tracerEvery = tracerEvery;
	// 8.9.4's load and heat by kind: an MG 300 rounds, 0.4 a round; a cannon 30 shells, 18; the artillery gun 20, 20 (a row may change them)
	w.ammo = kind == WPN_MG ? 300 : (kind == WPN_ARTY ? 20 : 30);
	w.heat = kind == WPN_MG ? 0.4f : (kind == WPN_ARTY ? 20.0f : 18.0f);
	w.salvo = 1;
	w.guided = false;
	w.apart = 0;
	return w;
}

inline Seat SeatOf(const char* name, int role, int eyeOn, V3 eye, V3 sit, bool turret = false, int weapon = -1, float pitchMin = 0,
	float pitchMax = 0, bool open = false)
{
	Seat s;
	s.name = name;
	s.role = role;
	s.eyeOn = eyeOn;
	s.eye = eye;
	s.sit = sit;
	s.turret = turret;
	s.weapon = weapon;
	s.pitchMin = pitchMin;
	s.pitchMax = pitchMax;
	s.open = open;
	s.yawMax = 0;
	return s;
}

inline Fx FxOf(int on, V3 at, V3 out, bool sparks)
{
	Fx f;
	f.on = on;
	f.at = at;
	f.out = out;
	f.sparks = sparks;
	return f;
}

inline void Blank(Type& t)
{
	memset(&t, 0, sizeof(t));
	t.seqIdle = t.seqDrive = t.seqFire = t.seqRampOpen = t.seqRampClose = t.seqDeployed = t.seqLand = NO_SEQ;
	t.seqDeploy = t.seqUndeploy = NO_SEQ;
	t.seqFireMid = t.seqFireHigh = t.seqFireTop = NO_SEQ;
	t.cabMin = -90;
	t.plateArmour = 150;
	t.heatOut = 12;
	t.bulletScale = 0.10f;
	t.backShare = 0.4f;
	t.fireTime = 0.8f;
	t.treadStep = 2.33f;
}

// The main battle tank (STRATEGY.txt 8.9.7's stock Tank: the medium chassis, a Standard engine, the cannon and an MG; 4/2/1 plates).
// Its model: export-weapons/strategy/vehicles/tank (README.txt, source/rig.json).
inline Type MakeTank()
{
	Type t;
	Blank(t);
	t.classname = "h9_veh_tank";
	t.title = "Tank";
	t.model = "models/h9/strategy/st_tank.mdl";
	t.wreck = "models/h9/strategy/st_tank_wreck.mdl";
	t.drive = DRIVE_TRACKED;
	t.mass = 40;
	t.chassisTop = 480;
	t.power = 1.0f;
	t.weight = 9.0f;
	t.maxWeight = 16.0f;
	t.backShare = 0.45f;
	t.accel = 230;
	t.brake = 700;
	t.coast = 220;
	t.turnRate = 55;
	t.frontDist = 120;
	t.rearDist = 125;
	t.track = 128;
	t.length = 300;
	t.width = 170;
	t.height = 100;
	t.maxStep = 28;
	t.hull = 2200;
	t.plates[0] = 4;
	t.plates[1] = 2;
	t.plates[2] = 1;
	t.bulletScale = 0.10f;
	t.turretPivot = Make(-20, 0, 62);
	t.gunPivot = Make(28, 0, 81);
	t.traverse = 55;
	t.elevate = 30;
	t.gunMin = -10;
	t.gunMax = 20;
	t.driverTurret = true; // 8.1: the driver fires the main gun when nobody sits in the gunner's seat
	t.nWeapons = 3;
	t.weapons[0] = Wpn("Tank Cannon", WPN_CANNON, ON_GUN, Make(225, 0, 81), 350, 200, 3.0f, 0.0f, 4500, 0.25f, 0);
	t.weapons[1] = Wpn("Coaxial MG", WPN_MG, ON_GUN, Make(110, -16, 78), 33, 0, 1.0f / 9.0f, 0.015f, 0, 0, 3);
#if H9_HATCH_MODELS
	t.weapons[2] = Wpn("Pintle MG", WPN_MG, ON_TURRET, Make(0, 25, 113.4f), 33, 0, 1.0f / 9.0f, 0.025f, 0, 0, 3);
#else
	t.weapons[2] = Wpn("Pintle MG", WPN_MG, ON_TURRET, Make(-11.5f, 29, 107.8f), 33, 0, 1.0f / 9.0f, 0.025f, 0, 0, 3);
#endif
	t.nSeats = 3;
	t.seats[0] = SeatOf("Driver", ROLE_DRIVER, ON_HULL, Make(112, 22, 62), Make(88, 22, 30));
	// at the front of the sight's box, over the roof's front edge (x 33.6, z 95): 3.5 over the roof further back, the roof filled his view from 12 degrees down
	t.seats[1] = SeatOf("Gunner", ROLE_GUNNER, ON_TURRET, Make(24, -24, 106), Make(-22, -24, 48), true);
#if H9_HATCH_MODELS
	t.seats[2] = SeatOf("Commander", ROLE_COMMANDER, ON_TURRET, Make(-58.5f, 25, 123.05f), Make(-37, 25, 48), false, 2, -25, 60, true);
#else
	t.seats[2] = SeatOf("Commander", ROLE_COMMANDER, ON_TURRET, Make(-26, 29, 120), Make(-34, 25, 48), false, 2, -10, 60);
#endif
	t.drivePerFrame = 0;
	t.seqIdle = 0;
	t.seqFire = 1;
	t.seqDrive = 2;
	t.fireTime = 0.8f; // 24 frames at 30 a second
	t.treads = true;
	t.treadStep = 2.33f; // a link is 7.0 units: a third of one a phase
	t.nFx = 13;
	t.fx[0] = FxOf(ON_HULL, Make(-100, 0, 66.5f), Make(0, 0, 1), false);
	t.fx[1] = FxOf(ON_HULL, Make(-100, 30, 66.5f), Make(0, 0, 1), false);
	t.fx[2] = FxOf(ON_HULL, Make(-100, -30, 66.5f), Make(0, 0, 1), false);
	t.fx[3] = FxOf(ON_HULL, Make(-20, 47, 63), Make(0, 1, 0.3f), true);
	t.fx[4] = FxOf(ON_HULL, Make(-20, -47, 63), Make(0, -1, 0.3f), true);
	t.fx[5] = FxOf(ON_HULL, Make(-67, 0, 63), Make(-1, 0, 0.3f), true);
	t.fx[6] = FxOf(ON_HULL, Make(-6, -84, 30), Make(0, -1, 0), true);
	t.fx[7] = FxOf(ON_HULL, Make(40, 84, 30), Make(0, 1, 0), true);
	t.fx[8] = FxOf(ON_HULL, Make(52, 78.5f, 52), Make(0, 1, 0), false);
	t.fx[9] = FxOf(ON_HULL, Make(-60, -78.5f, 52), Make(0, -1, 0), false);
	t.fx[10] = FxOf(ON_HULL, Make(118, 0, 54), Make(0.32f, 0, 0.95f), true);
	t.fx[11] = FxOf(ON_TURRET, Make(-54, 25, 102), Make(0, 0, 1), false);
	t.fx[12] = FxOf(ON_TURRET, Make(-115, 0, 82), Make(-1, 0, 0), true);
	t.nExits = 0;
	t.sndIdle = "h9/vehicles/tank_idle.wav";
	t.sndRev = "h9/vehicles/tank_rev.wav";
	t.sndMove = "h9/vehicles/tank_tracks.wav";
	return t;
}

// The armoured personnel carrier (8.9.7's stock APC: the APC chassis, a Standard engine, an MG for the gunner; 3/2/1 plates; 8 seats).
inline Type MakeApc()
{
	Type t;
	Blank(t);
	t.classname = "h9_veh_apc";
	t.title = "APC";
	t.model = "models/h9/strategy/st_apc.mdl";
	t.wreck = "models/h9/strategy/st_apc_wreck.mdl";
	t.drive = DRIVE_WHEELED;
	t.mass = 15;
	t.chassisTop = 600;
	t.power = 1.0f;
	t.weight = 4.5f;
	t.maxWeight = 10.0f;
	t.backShare = 0.4f;
	t.accel = 320;
	t.brake = 900;
	t.coast = 220;
	t.turnRate = 90;
	t.maxSteer = 30;
	t.frontDist = 102;
	t.rearDist = 100;
	t.track = 131;
	t.length = 300;
	t.width = 150;
	t.height = 108;
	t.maxStep = 22;
	t.hull = 1200;
	t.plates[0] = 3;
	t.plates[1] = 2;
	t.plates[2] = 1;
	t.bulletScale = 0.10f;
	t.turretPivot = Make(12, 0, 82);
#if H9_HATCH_MODELS
	t.gunPivot = Make(18, 0, 107);
#else
	t.gunPivot = Make(18, 0, 104);
#endif
	t.traverse = 90;
	t.elevate = 45;
	t.gunMin = -26; // as low as the gun clears the turret and the hull all round
	t.gunMax = 45;
	t.driverTurret = false;
	t.nWeapons = 1;
#if H9_HATCH_MODELS
	t.weapons[0] = Wpn("APC MG", WPN_MG, ON_GUN, Make(70.5f, 0, 107.5f), 33, 0, 1.0f / 9.0f, 0.02f, 0, 0, 3);
#else
	t.weapons[0] = Wpn("APC MG", WPN_MG, ON_GUN, Make(70.5f, 0, 104.5f), 33, 0, 1.0f / 9.0f, 0.02f, 0, 0, 3);
#endif
	t.nSeats = 8;
	t.seats[0] = SeatOf("Driver", ROLE_DRIVER, ON_HULL, Make(78, 30, 79), Make(64, 30, 40));
#if H9_HATCH_MODELS
	t.seats[1] = SeatOf("Gunner", ROLE_GUNNER, ON_GUN, Make(-1.5f, 0, 117.5f), Make(8, -22, 40), true);
#else
	t.seats[1] = SeatOf("Gunner", ROLE_GUNNER, ON_GUN, Make(27.5f, -8, 105), Make(8, -22, 40), true);
#endif
	t.seats[2] = SeatOf("Passenger 1", ROLE_PASSENGER, ON_HULL, Make(-40, 30, 76), Make(-40, 30, 40));
	t.seats[3] = SeatOf("Passenger 2", ROLE_PASSENGER, ON_HULL, Make(-75, 30, 76), Make(-75, 30, 40));
	t.seats[4] = SeatOf("Passenger 3", ROLE_PASSENGER, ON_HULL, Make(-110, 30, 76), Make(-110, 30, 40));
	t.seats[5] = SeatOf("Passenger 4", ROLE_PASSENGER, ON_HULL, Make(-40, -30, 76), Make(-40, -30, 40));
	t.seats[6] = SeatOf("Passenger 5", ROLE_PASSENGER, ON_HULL, Make(-75, -30, 76), Make(-75, -30, 40));
	t.seats[7] = SeatOf("Passenger 6", ROLE_PASSENGER, ON_HULL, Make(-110, -30, 76), Make(-110, -30, 40));
	t.drivePerFrame = 60; // a wheel's turn (119 units round) in 31 frames at 15 a second, written as rig.json's README gives it
	t.seqIdle = 0;
	t.seqDrive = 1;
	t.seqFire = 2;
	t.seqRampOpen = 3;
	t.seqRampClose = 4;
	t.seqDeployed = 5;
	t.fireTime = 0.2f;
	t.treads = false;
	t.nFx = 12;
	t.fx[0] = FxOf(ON_HULL, Make(54, -38, 82.5f), Make(0, 0, 1), false);
	t.fx[1] = FxOf(ON_HULL, Make(70, -71.152f, 62), Make(0, -1, 0), false);
	t.fx[2] = FxOf(ON_HULL, Make(-60, 67.574f, 70), Make(0, 1, 0.4f), false);
	t.fx[3] = FxOf(ON_HULL, Make(-20, -67.574f, 70), Make(0, -1, 0.4f), false);
	t.fx[4] = FxOf(ON_HULL, Make(-12, -72.691f, 58), Make(0, -1, 0), true);
	t.fx[5] = FxOf(ON_HULL, Make(-90, 72.691f, 58), Make(0, 1, 0), true);
	t.fx[6] = FxOf(ON_HULL, Make(12, 21, 83), Make(0, 1, 0.3f), true);
	t.fx[7] = FxOf(ON_HULL, Make(-82, 22, 84), Make(0, 0, 1), false);
	t.fx[8] = FxOf(ON_HULL, Make(112, 0, 64), Make(0.44f, 0, 0.9f), true);
	t.fx[9] = FxOf(ON_HULL, Make(-152, 0, 60), Make(-1, 0, 0), true);
	t.fx[10] = FxOf(ON_HULL, Make(52, 76, 19), Make(0, 1, 0), false);
	t.fx[11] = FxOf(ON_HULL, Make(-50, -76, 19), Make(0, -1, 0), false);
	t.nExits = 6; // rig.json "spawn": behind the ramp, two rows of three
	t.exits[0] = Make(-205, -34, 2);
	t.exits[1] = Make(-205, 0, 2);
	t.exits[2] = Make(-205, 34, 2);
	t.exits[3] = Make(-245, -34, 2);
	t.exits[4] = Make(-245, 0, 2);
	t.exits[5] = Make(-245, 34, 2);
	t.sndIdle = "h9/vehicles/apc_idle.wav";
	t.sndRev = "h9/vehicles/apc_rev.wav";
	t.sndMove = "h9/vehicles/wheels_gravel.wav";
	return t;
}

// The truck: the command truck of 8.8 (8000 health in 8.1, driver, MG gunner, two passengers), drivable. Not customisable (8.9.1).
inline Type MakeTruck()
{
	Type t;
	Blank(t);
	t.classname = "h9_veh_truck";
	t.title = "Truck";
	t.model = "models/h9/strategy/st_truck.mdl";
	t.wreck = "models/h9/strategy/st_truck_wreck.mdl";
	t.drive = DRIVE_WHEELED;
	t.mass = 10;
	t.chassisTop = 350;
	t.power = 1.0f;
	t.weight = 5.0f;
	t.maxWeight = 10.0f; // half its weight: the chassis's own speed, 350 (8.1)
	t.backShare = 0.4f;
	t.accel = 260;
	t.brake = 800;
	t.coast = 200;
	t.turnRate = 80;
	t.maxSteer = 30; // the model's wheel controllers run -30..30
	t.frontDist = 122;
	t.rearDist = 118;
	t.track = 102;
	t.length = 350;
	t.width = 126;
	t.height = 118;
	t.maxStep = 20;
	t.hull = 7250; // with its plates, 8000 (8.1)
	t.plates[0] = 2;
	t.plates[1] = 1;
	t.plates[2] = 1;
	t.bulletScale = 0.10f;
	t.turretPivot = Make(70, 0, 118);
	t.gunPivot = Make(74, 0, 134);
	t.traverse = 120;
	t.elevate = 60;
	t.gunMin = -30; // over the cab; to the sides and behind the bed is in its way
	t.cabFrom = 55;
	t.cabArc = 181;
	t.cabMin = -20;
	t.gunMax = 50;
	t.driverTurret = false;
	t.nWeapons = 1;
	t.weapons[0] = Wpn("Truck MG", WPN_MG, ON_GUN, Make(120.5f, 0, 134.4f), 33, 0, 1.0f / 9.0f, 0.02f, 0, 0, 3);
	t.nSeats = 5;
	t.seats[0] = SeatOf("Driver", ROLE_DRIVER, ON_HULL, Make(98, 26, 100), Make(70, 26, 60));
#if H9_HATCH_MODELS
	t.seats[1] = SeatOf("Gunner", ROLE_GUNNER, ON_GUN, Make(57, 0, 144.5f), Make(64, 0, 80), true, -1, 0, 0, true);
#else
	t.seats[1] = SeatOf("Gunner", ROLE_GUNNER, ON_GUN, Make(66, 0, 141), Make(64, 0, 80), true, -1, 0, 0, true);
#endif
	t.seats[2] = SeatOf("Passenger 1", ROLE_PASSENGER, ON_HULL, Make(98, -26, 100), Make(70, -26, 60));
	t.seats[3] = SeatOf("Passenger 2", ROLE_PASSENGER, ON_HULL, Make(20, -30, 132), Make(20, -30, 52), false, -1, 0, 0, true); // in the bed: he looks over the cab, not at its rear wall
	t.seats[4] = SeatOf("Command", ROLE_HQ, ON_HULL, Make(98, 0, 102), Make(52, 0, 60)); // in the cab, behind the two front seats: closed
	t.drivePerFrame = 63;
	t.seqIdle = 0;
	t.seqDrive = 1;
	t.seqFire = 2;
	t.fireTime = 0.2f;
	t.treads = false;
	t.nFx = 12;
	t.fx[0] = FxOf(ON_HULL, Make(128, 0, 84), Make(0, 0, 1), false);
	t.fx[1] = FxOf(ON_HULL, Make(162, 0, 58), Make(1, 0, 0), false);
	t.fx[2] = FxOf(ON_HULL, Make(52, 20, 118), Make(0, 0, 1), false);
	t.fx[3] = FxOf(ON_HULL, Make(60, 52, 70), Make(0, 1, 0), true);
	t.fx[4] = FxOf(ON_HULL, Make(60, -52, 70), Make(0, -1, 0), true);
	t.fx[5] = FxOf(ON_HULL, Make(-100, 58, 60), Make(0, 1, 0), true);
	t.fx[6] = FxOf(ON_HULL, Make(-30, -58, 60), Make(0, -1, 0), true);
	t.fx[7] = FxOf(ON_HULL, Make(-60, 0, 80), Make(0, 0, 1), false);
	t.fx[8] = FxOf(ON_HULL, Make(-12, 48, 34), Make(0, 1, 0), false);
	t.fx[9] = FxOf(ON_HULL, Make(-12, -48, 34), Make(0, -1, 0), false);
	t.fx[10] = FxOf(ON_HULL, Make(122, 62, 19), Make(0, 1, 0), false);
	t.fx[11] = FxOf(ON_TURRET, Make(70, 19, 121), Make(0, 1, 0.3f), true);
	t.nExits = 0;
	t.sndIdle = "h9/vehicles/truck_idle.wav";
	t.sndRev = "h9/vehicles/truck_rev.wav";
	t.sndMove = "h9/vehicles/wheels_gravel.wav";
	return t;
}

// The light buggy (8.9.7's stock Buggy: the buggy chassis, a Standard engine, an MG for the gunner; 1/0/0 plates). Fast, light (bullets
// do half: 8.1), all three seats open (the passenger sits beside the driver). Its model: export-weapons/strategy/vehicles/buggy (README.txt, source/rig.json): the crew are bodyparts.
inline Type MakeBuggy()
{
	Type t;
	Blank(t);
	t.classname = "h9_veh_buggy";
	t.title = "Buggy";
	t.model = "models/h9/strategy/st_buggy.mdl";
	t.wreck = "models/h9/strategy/st_buggy_wreck.mdl";
	t.drive = DRIVE_WHEELED;
	t.mass = 3;
	t.chassisTop = 900;
	t.power = 1.0f;
	t.weight = 1.0f;
	t.maxWeight = 3.0f; // a third of its weight: 975 a second
	t.backShare = 0.45f;
	t.accel = 560;
	t.brake = 1200;
	t.coast = 260;
	t.turnRate = 100;
	t.grip = 1300; // at its top 77 degrees a second; without it 147, and a touch of A or D threw it round
	t.maxSteer = 32;
	t.frontDist = 68;
	t.rearDist = 64;
	t.track = 94;
	t.length = 212;
	t.width = 108;
	t.height = 80;
	t.maxStep = 24;
	t.hull = 400;
	t.plates[0] = 1;
	t.plates[1] = 0;
	t.plates[2] = 0;
	t.bulletScale = 0.5f; // 8.1: st_vdmg_bullet_light
	t.turretPivot = Make(-35, 0, 64);
	t.gunPivot = Make(-25, 0, 85);
	t.traverse = 150;
	t.elevate = 75;
	t.gunMin = -24; // between the cage's tubes; over its front corners less
	t.cabFrom = 32;
	t.cabArc = 48;
	t.cabMin = -16;
	t.gunMax = 50;
	t.driverTurret = false;
	t.nWeapons = 1;
	t.weapons[0] = Wpn("Buggy MG", WPN_MG, ON_GUN, Make(8, 0, 85.4f), 33, 0, 1.0f / 9.0f, 0.022f, 0, 0, 3);
	t.nSeats = 3;
#if H9_HATCH_MODELS
	t.seats[0] = SeatOf("Driver", ROLE_DRIVER, ON_HULL, Make(9.5f, 16, 59), Make(5, 16, 24), false, -1, 0, 0, true);
	t.seats[1] = SeatOf("Gunner", ROLE_GUNNER, ON_GUN, Make(-46.5f, 0, 95.7f), Make(-44, 0, 30), true, -1, 0, 0, true);
	t.seats[2] = SeatOf("Passenger", ROLE_PASSENGER, ON_HULL, Make(9.5f, -16, 59), Make(5, -16, 24), false, -1, 0, 0, true);
#else
	t.seats[0] = SeatOf("Driver", ROLE_DRIVER, ON_HULL, Make(8, 16, 62), Make(5, 16, 24), false, -1, 0, 0, true);
	t.seats[1] = SeatOf("Gunner", ROLE_GUNNER, ON_GUN, Make(-34, 0, 96), Make(-44, 0, 30), true, -1, 0, 0, true);
	t.seats[2] = SeatOf("Passenger", ROLE_PASSENGER, ON_HULL, Make(8, -16, 62), Make(5, -16, 24), false, -1, 0, 0, true);
#endif
	t.drivePerFrame = 56.5f; // a wheel's turn (113 units round) in 2 seconds at framerate 1
	t.seqIdle = 0;
	t.seqDrive = 1;
	t.seqFire = 2;
	t.seqLand = 3;
	t.landTime = 0.67f; // 20 frames at 30 a second
	t.fireTime = 0.2f;
	t.treads = false;
	t.nFx = 12;
	t.fx[0] = FxOf(ON_HULL, Make(-71, 0, 60), Make(0, 0, 1), false);
	t.fx[1] = FxOf(ON_HULL, Make(-107, 27.5f, 36), Make(-1, 0, 0.3f), false);
	t.fx[2] = FxOf(ON_HULL, Make(92, 0, 38), Make(1, 0, 0.4f), false);
	t.fx[3] = FxOf(ON_HULL, Make(94, 8, 30), Make(1, 0, 0.5f), true);
	t.fx[4] = FxOf(ON_HULL, Make(18, 33.5f, 38), Make(0, 1, 0), true);
	t.fx[5] = FxOf(ON_HULL, Make(18, -33.5f, 38), Make(0, -1, 0), true);
	t.fx[6] = FxOf(ON_HULL, Make(-30, 37.5f, 34), Make(0, 1, 0.2f), false);
	t.fx[7] = FxOf(ON_HULL, Make(-30, -37.5f, 34), Make(0, -1, 0.2f), false);
	t.fx[8] = FxOf(ON_HULL, Make(68, 55, 18), Make(0, 1, 0), false);
	t.fx[9] = FxOf(ON_HULL, Make(-64, -55, 18), Make(0, -1, 0), false);
	t.fx[10] = FxOf(ON_HULL, Make(10, 0, 34), Make(0, 0, 1), false);
	t.fx[11] = FxOf(ON_TURRET, Make(-35, 18.4f, 65.5f), Make(0, 1, 0.3f), true);
	t.nExits = 0;
	t.sndIdle = "h9/vehicles/buggy_idle.wav";
	t.sndRev = "h9/vehicles/buggy_rev.wav";
	t.sndMove = "h9/vehicles/wheels_gravel.wav";
	t.crewBody = true;
	t.heatOut = 15; // 8.9.1: the buggy sheds 15 a second
	return t;
}

// The self-propelled artillery piece (8.4, 8.9.7's stock Artillery: the artillery chassis, a Standard engine, the artillery gun; 1/1/1
// plates). A 6x6 with a howitzer in an open-backed gun house; it fires only DEPLOYED (its legs and spade down), at a mark, on an arc.
// Its model: export-weapons/strategy/vehicles/arty (README.txt, source/rig.json).
inline Type MakeArty()
{
	Type t;
	Blank(t);
	t.classname = "h9_veh_arty";
	t.title = "Artillery";
	t.model = "models/h9/strategy/st_arty.mdl";
	t.wreck = "models/h9/strategy/st_arty_wreck.mdl";
	t.drive = DRIVE_WHEELED;
	t.mass = 18;
	t.chassisTop = 400;
	t.power = 1.0f;
	t.weight = 7.0f;
	t.maxWeight = 12.0f; // 383 a second
	t.backShare = 0.4f;
	t.accel = 210;
	t.brake = 720;
	t.coast = 200;
	t.turnRate = 70;
	t.maxSteer = 28;
	t.frontDist = 110;
	t.rearDist = 65; // the rear tandem's middle (axles at -40 and -90)
	t.track = 104;
	t.length = 360;
	t.width = 130;
	t.height = 125;
	t.maxStep = 22;
	t.hull = 1000;
	t.plates[0] = 1;
	t.plates[1] = 1;
	t.plates[2] = 1;
	t.bulletScale = 0.10f;
	t.turretPivot = Make(-60, 0, 80);
	t.gunPivot = Make(-30, 0, 110);
	t.traverse = 24; // a heavy gun house
	t.elevate = 12;
	t.gunMin = -5;
	t.gunMax = 70;
	t.cabArc = 26; // the barrel clears the cab, the hatch and the travel lock at +2.5 within 26 degrees of ahead (README.txt)
	t.cabMin = 2.5f;
	t.driverTurret = false;
	t.indirect = true;
	t.nWeapons = 1;
	t.weapons[0] = Wpn("Howitzer", WPN_ARTY, ON_GUN, Make(201, 0, 110), 300, 400, 6.0f, 0, 0, 0.5f, 0);
	t.nSeats = 2;
	t.seats[0] = SeatOf("Driver", ROLE_DRIVER, ON_HULL, Make(128, 24, 114), Make(98, 24, 58));
#if H9_HATCH_MODELS
	t.seats[1] = SeatOf("Gunner", ROLE_GUNNER, ON_TURRET, Make(-54, 25, 150.5f), Make(-54, 24, 92), true);
#else
	t.seats[1] = SeatOf("Gunner", ROLE_GUNNER, ON_TURRET, Make(-50, 24, 131), Make(-54, 24, 92), true);
#endif
	t.drivePerFrame = 66; // a wheel's turn (132 units round) in 2 seconds at framerate 1
	t.seqIdle = 0;
	t.seqDrive = 1;
	t.seqFire = 2;
	t.seqDeploy = 3;
	t.seqUndeploy = 4;
	t.seqDeployed = 5;
	t.fireTime = 1.8f; // 54 frames at 30 a second
	// laid higher the breech has less room over the floor of the gun house: the recoil 36 under 14 degrees, 18 to 22, 6 to 32, 2.5 above
	// (export-weapons/strategy/vehicles/arty/build/arty.mjs; each the room at its band's top)
	t.seqFireMid = 6;
	t.seqFireHigh = 7;
	t.seqFireTop = 8;
	t.fireMidAt = 14;
	t.fireHighAt = 22;
	t.fireTopAt = 32;
	t.deploySeqTime = 2.0f; // 41 frames at 20 a second
	t.deployTime = 6.0f;    // 8.4: st_arty_deploy
	t.treads = false;
	t.nFx = 12;
	t.fx[0] = FxOf(ON_HULL, Make(36, 22, 87), Make(0, 0, 1), false);
	t.fx[1] = FxOf(ON_HULL, Make(-4, -60, 75), Make(-1, -0.4f, 0.3f), false);
	t.fx[2] = FxOf(ON_HULL, Make(80, -20, 100.5f), Make(0, 0, 1), false);
	t.fx[3] = FxOf(ON_HULL, Make(96, 55, 66), Make(0, 1, 0), true);
	t.fx[4] = FxOf(ON_HULL, Make(96, -55, 66), Make(0, -1, 0), true);
	t.fx[5] = FxOf(ON_TURRET, Make(-55, 47.5f, 103), Make(0, 1, 0), true);
	t.fx[6] = FxOf(ON_TURRET, Make(-55, -47.5f, 103), Make(0, -1, 0), true);
	t.fx[7] = FxOf(ON_TURRET, Make(-94, 57, 100), Make(0, 1, 0.3f), false);
	t.fx[8] = FxOf(ON_TURRET, Make(-94, -57, 100), Make(0, -1, 0.3f), true);
	t.fx[9] = FxOf(ON_TURRET, Make(-90, 0, 125.5f), Make(0, 0, 1), false);
	t.fx[10] = FxOf(ON_HULL, Make(110, 62, 20.3f), Make(0, 1, 0), false);
	t.fx[11] = FxOf(ON_HULL, Make(-64, -63, 54), Make(0, -1, 0), true);
	t.nExits = 0;
	t.heatOut = 10; // 8.9.1
	t.sndIdle = "h9/vehicles/arty_idle.wav";
	t.sndRev = "h9/vehicles/arty_rev.wav";
	t.sndMove = "h9/vehicles/wheels_gravel.wav";
	return t;
}

// The helicopter (8.11; M4's flight spike): a stand-in transport, six seats, a door gun each side (the two door gunners' own, fired
// along their look as the tank commander's MG is: no turret). Its flight's numbers are h9_heli_move.h's
// Spec; this row is what the rest of the framework reads (the model, the box bullets meet, the hull, the seats, the fx points).
// seqIdle is the rotor stopped, seqDrive the rotor turning (played by the rotor's speed). Its model:
// export-weapons/strategy/vehicles/heli (README.txt).
inline Type MakeHeli()
{
	Type t;
	Blank(t);
	t.classname = "h9_veh_heli";
	t.title = "Helicopter";
	t.model = "models/h9/strategy/st_heli.mdl";
	t.wreck = "models/h9/strategy/st_heli_wreck.mdl";
	t.drive = DRIVE_AIR;
	t.mass = 4;
	t.chassisTop = 1150; // the HUD's and the sounds' full speed (the flight's own top comes of its tilt and drag)
	t.power = 1.0f;
	t.weight = 1.0f;
	t.maxWeight = 2.0f;
	t.frontDist = 70;
	t.rearDist = 70;
	t.track = 84;
	t.length = 300; // the cabin and half the boom: the box bullets meet (it stays square to the map)
	t.width = 110;
	t.height = 150;
	t.maxStep = 0;
	t.hull = 600;
	t.plates[0] = 1;
	t.plates[1] = 1;
	t.plates[2] = 0;
	t.bulletScale = 0.5f; // 8.1: light
	t.turretPivot = Make(0, 0, 136);
	t.gunPivot = Make(0, 0, 136);
	t.gunMin = -10; // (no turret: the table's own limits, unused)
	t.gunMax = 10;
	t.driverTurret = false;
	t.nWeapons = 2;
	t.nSeats = 6;
#if H9_HATCH_MODELS
	t.weapons[0] = Wpn("Door MG (left)", WPN_MG, ON_HULL, Make(20, 68, 57.4f), 33, 0, 1.0f / 9.0f, 0.03f, 0, 0, 3);
	t.weapons[1] = Wpn("Door MG (right)", WPN_MG, ON_HULL, Make(20, -68, 57.4f), 33, 0, 1.0f / 9.0f, 0.03f, 0, 0, 3);
	t.seats[0] = SeatOf("Pilot", ROLE_DRIVER, ON_HULL, Make(74, 14.5f, 72), Make(68, 14.5f, 43));
	t.seats[1] = SeatOf("Co-pilot", ROLE_PASSENGER, ON_HULL, Make(74, -14.5f, 72), Make(68, -14.5f, 43));
	t.seats[2] = SeatOf("Door gunner", ROLE_COMMANDER, ON_HULL, Make(20, 9.5f, 68.6f), Make(20, 10, 43), false, 0, -45, 20, true);
	t.seats[3] = SeatOf("Door gunner", ROLE_COMMANDER, ON_HULL, Make(20, -9.5f, 68.6f), Make(20, -10, 43), false, 1, -45, 20, true);
	t.seats[4] = SeatOf("Passenger", ROLE_PASSENGER, ON_HULL, Make(-20, 15, 72), Make(-26, 15, 43));
	t.seats[5] = SeatOf("Passenger", ROLE_PASSENGER, ON_HULL, Make(-20, -15, 72), Make(-26, -15, 43));
#else
	t.weapons[0] = Wpn("Door MG (left)", WPN_MG, ON_HULL, Make(20, 46, 72), 33, 0, 1.0f / 9.0f, 0.03f, 0, 0, 3);
	t.weapons[1] = Wpn("Door MG (right)", WPN_MG, ON_HULL, Make(20, -46, 72), 33, 0, 1.0f / 9.0f, 0.03f, 0, 0, 3);
	t.seats[0] = SeatOf("Pilot", ROLE_DRIVER, ON_HULL, Make(96, 20, 82), Make(84, 20, 40));
	t.seats[1] = SeatOf("Co-pilot", ROLE_PASSENGER, ON_HULL, Make(96, -20, 82), Make(84, -20, 40));
	t.seats[2] = SeatOf("Door gunner", ROLE_COMMANDER, ON_HULL, Make(20, 34, 84), Make(14, 30, 40), false, 0, -60, 20);
	t.seats[3] = SeatOf("Door gunner", ROLE_COMMANDER, ON_HULL, Make(20, -34, 84), Make(14, -30, 40), false, 1, -60, 20);
	t.seats[4] = SeatOf("Passenger", ROLE_PASSENGER, ON_HULL, Make(-30, 30, 84), Make(-36, 30, 40));
	t.seats[5] = SeatOf("Passenger", ROLE_PASSENGER, ON_HULL, Make(-30, -30, 84), Make(-36, -30, 40));
#endif
	t.seqIdle = 0;
	t.seqDrive = 1;
	t.treads = false;
	t.nFx = 4; // (its damage is drawn by the clients, cl_dll/h9_helifx.cpp: these are the wreck's)
	t.fx[0] = FxOf(ON_HULL, Make(-12, 9, 118), Make(0, 0, 1), false);   // the engines, under the rotor
	t.fx[1] = FxOf(ON_HULL, Make(-12, -9, 118), Make(0, 0, 1), false);
	t.fx[2] = FxOf(ON_HULL, Make(-150, 0, 88), Make(0, 0, 1), false);   // the boom
	t.fx[3] = FxOf(ON_HULL, Make(-250, 9, 118), Make(0, 1, 0), true);   // the tail rotor
	t.nExits = 0;
	t.sndIdle = "h9/vehicles/heli_rotor.wav"; // the one loop: the rotor, its pitch and loudness by its speed
	t.sndRev = "h9/vehicles/heli_rotor.wav";
	t.sndMove = "h9/vehicles/heli_rotor.wav";
	return t;
}

// The gunship (8.16): the transport's flight, lighter and quicker (h9_heli_move.h's Spec for it); the pilot's rocket pods on the stub wings, laid a
// little off the nose by his look, the gunner's heavy MG under the nose, an MG at each open door, two who only ride.
inline Type MakeGunship()
{
	Type t = MakeHeli();
	t.classname = "h9_veh_gunship";
	t.title = "Gunship";
	t.model = "models/h9/strategy/st_gunship.mdl";
	t.wreck = "models/h9/strategy/st_gunship_wreck.mdl";
	t.mass = 6;
	t.chassisTop = 1250;
	t.hull = 1600;
	t.plates[0] = 2, t.plates[1] = 1, t.plates[2] = 1;
	t.bulletScale = 0.10f;
	t.heatOut = 14;
	t.nWeapons = 4;
	t.weapons[0] = Wpn("Rocket Pods", WPN_CANNON, ON_HULL, Make(40, 0, 58), 150, 200, 8.0f, 0.02f, 2400, 0.08f, 0);
	t.weapons[0].ammo = 24, t.weapons[0].heat = 30, t.weapons[0].salvo = 8, t.weapons[0].apart = 52;
	t.weapons[1] = Wpn("Chin MG", WPN_MG, ON_HULL, Make(160, 0, 20.5f), 60, 0, 1.0f / 6.0f, 0.012f, 0, 0, 2);
	t.weapons[1].ammo = 300, t.weapons[1].heat = 1.5f;
	t.weapons[2] = Wpn("Door MG (left)", WPN_MG, ON_HULL, Make(16, 71.7f, 57.4f), 33, 0, 1.0f / 9.0f, 0.03f, 0, 0, 3);
	t.weapons[3] = Wpn("Door MG (right)", WPN_MG, ON_HULL, Make(16, -71.7f, 57.4f), 33, 0, 1.0f / 9.0f, 0.03f, 0, 0, 3);
	t.seats[0] = SeatOf("Pilot", ROLE_DRIVER, ON_HULL, Make(75, 17, 72), Make(69, 17, 43), false, 0, -25, 12);
	t.seats[0].yawMax = 10;
	t.seats[1] = SeatOf("Gunner", ROLE_COMMANDER, ON_HULL, Make(120, 0, 10), Make(69, -17, 43), false, 1, -50, 5); // his sight, under the gun: from his place in the cockpit the dash hid all that is lower than 15 degrees, and the gun goes to 50
	t.seats[1].yawMax = 90;
	t.seats[2] = SeatOf("Door gunner", ROLE_COMMANDER, ON_HULL, Make(16, 9.5f, 68.3f), Make(16, 10, 43), false, 2, -45, 20, true);
	t.seats[3] = SeatOf("Door gunner", ROLE_COMMANDER, ON_HULL, Make(16, -9.5f, 68.3f), Make(16, -10, 43), false, 3, -45, 20, true);
	t.seats[4] = SeatOf("Passenger", ROLE_PASSENGER, ON_HULL, Make(-43, 15, 72), Make(-49, 15, 43));
	t.seats[5] = SeatOf("Passenger", ROLE_PASSENGER, ON_HULL, Make(-43, -15, 72), Make(-49, -15, 43));
	t.fx[0].at = Make(-20, 15, 119), t.fx[1].at = Make(-20, -15, 119), t.fx[2].at = Make(-150, 0, 97), t.fx[3].at = Make(-250, 9, 118);
	t.sndIdle = t.sndRev = t.sndMove = "h9/vehicles/gunship_rotor.wav"; // deeper
	return t;
}

// The VTOL gunship (8.11.9): a pilot with rocket pods, a gunner ahead of and below him with the cannon under the nose; quicker and thinner than the
// gunship. Its flight is h9_heli_move.h's VtolSpec; the fans' tilt goes to the clients in controllers 0 and 1 (VTOL_TILT_LO, _HI). Its model:
// export-weapons/strategy/vehicles/vtol (README.txt).
const float VTOL_TILT_LO = -20, VTOL_TILT_HI = 90, VTOL_TILT_SHOWN = 1.45f; // (drawn further over than they pull, so that it is seen)
inline Type MakeVtol()
{
	Type t = MakeHeli();
	t.classname = "h9_veh_vtol";
	t.title = "VTOL Gunship";
	t.model = "models/h9/strategy/st_vtol.mdl";
	t.wreck = "models/h9/strategy/st_vtol_wreck.mdl";
	t.mass = 6;
	t.chassisTop = 1550;
	t.length = 320;
	t.width = 150; // the hull, the pods and the wings to the ducts
	t.height = 124;
	t.hull = 1300;
	t.plates[0] = 2, t.plates[1] = 1, t.plates[2] = 1;
	t.bulletScale = 0.10f;
	t.heatOut = 14;
	t.turretPivot = t.gunPivot = Make(0, 0, 88);
	t.nWeapons = 2;
	t.weapons[0] = Wpn("Rocket Pods", WPN_CANNON, ON_HULL, Make(75, 0, 42), 150, 200, 8.0f, 0.02f, 2400, 0.08f, 0);
	t.weapons[0].ammo = 24, t.weapons[0].heat = 30, t.weapons[0].salvo = 8, t.weapons[0].apart = 40;
	t.weapons[1] = Wpn("Nose Cannon", WPN_CANNON, ON_HULL, Make(166, 0, 20.5f), 70, 90, 0.3f, 0.008f, 4500, 0.1f, 0);
	t.weapons[1].ammo = 150, t.weapons[1].heat = 5;
	t.nSeats = 2;
	t.seats[0] = SeatOf("Pilot", ROLE_DRIVER, ON_HULL, Make(49, 0, 87), Make(43, 0, 58), false, 0, -25, 12);
	t.seats[0].yawMax = 10;
	t.seats[1] = SeatOf("Gunner", ROLE_COMMANDER, ON_HULL, Make(126, 0, 10), Make(87, 0, 45), false, 1, -50, 5);
	t.seats[1].yawMax = 90;
	t.fx[0].at = Make(-40, 17, 109), t.fx[1].at = Make(-40, -17, 109), t.fx[2].at = Make(-130, 0, 88), t.fx[3].at = Make(0, 101, 88);
	t.sndIdle = t.sndRev = t.sndMove = "h9/vehicles/vtol_fans.wav";
	return t;
}

// The supply lorry (st_supply.amxx): the truck's chassis, unarmed, a driver and one passenger. The plugin puts what is on its bed in pev
// fuser4 (0 empty to 3 full) and the entity shows it as its body. A game folder without its model shows the truck's.
const int SUPPLY_LOADS = 3;
inline Type MakeSupply()
{
	Type t = MakeTruck();
	t.classname = "h9_veh_supply";
	t.title = "Supply Truck";
	t.model = "models/h9/strategy/st_supply.mdl";
	t.wreck = "models/h9/strategy/st_supply_wreck.mdl";
	t.nWeapons = 0;
	t.mass = 10;
	t.chassisTop = 320; // a loaded lorry: slower off, slower round and thinner than the Truck
	t.accel = 220;
	t.turnRate = 70;
	t.hull = 4000;
	t.frontDist = 126; // the middle of its steered pair of axles near enough, and of the hind pair's
	t.rearDist = 126;
	t.track = 102;
	t.length = 390;
	t.width = 133;
	t.height = 140;
	t.nSeats = 2;
	t.seats[0] = SeatOf("Driver", ROLE_DRIVER, ON_HULL, Make(150, 28, 121), Make(140, 28, 70));
	t.seats[1] = SeatOf("Passenger", ROLE_PASSENGER, ON_HULL, Make(150, -28, 121), Make(140, -28, 70));
	t.drivePerFrame = 77;
	t.seqFire = NO_SEQ;
	t.nFx = 9; // rig.json's
	t.fx[0] = FxOf(ON_HULL, Make(80, -20, 90), Make(0, 0, 1), false);
	t.fx[1] = FxOf(ON_HULL, Make(195, 0, 70), Make(1, 0, 0), false);
	t.fx[2] = FxOf(ON_HULL, Make(150, 61, 78), Make(0, 1, 0), true);
	t.fx[3] = FxOf(ON_HULL, Make(118, -61, 84), Make(0, -1, 0), true);
	t.fx[4] = FxOf(ON_HULL, Make(-84, -62, 26), Make(0, -1, 0), true);
	t.fx[5] = FxOf(ON_HULL, Make(80, 62, 26), Make(0, 1, 0), true);
	t.fx[6] = FxOf(ON_HULL, Make(-70, 62, 76), Make(0, 1, 0), true);
	t.fx[7] = FxOf(ON_HULL, Make(-20, 58, 42), Make(0, 1, 0), false);
	t.fx[8] = FxOf(ON_HULL, Make(-70, 0, 96), Make(0, 0, 1), false);
	return t;
}
inline int SupplyBody(float load) { return load > 0 ? (load < SUPPLY_LOADS ? (int)(load + 0.5f) : SUPPLY_LOADS) : 0; }

// The row of a type (TYPE_TANK ..); type 0 or one out of range is the tank's, so a caller never reads past the table.
inline const Type& TypeOf(int type)
{
	static const Type s_types[TYPE_COUNT] = {MakeTank(), MakeTank(), MakeApc(), MakeTruck(), MakeBuggy(), MakeArty(), MakeHeli(), MakeTank(), MakeGunship(), MakeSupply(), MakeVtol()};
	return s_types[type > TYPE_NONE && type < TYPE_COUNT ? type : TYPE_TANK];
}

inline bool HasRow(int type) { return type > TYPE_NONE && type < TYPE_COUNT && type != TYPE_WALKER; }

// ---- a design's weapons (8.9.4) --------------------------------------------------------------------------------------------------

// The designer's weapons, numbered as st_factory.inc's ST_WP_*.
enum
{
	WP_NONE,
	WP_MG,
	WP_HMG,
	WP_GL,
	WP_LCANNON,
	WP_CANNON,
	WP_MISSILE,
	WP_ROCKETS,
	WP_ARTY,
	WP_COUNT
};
const int MOUNT_SLOTS = 3, MOUNT_OWN = 255; // MOUNT_OWN: the slot is not the design's to fill, the type's own gun stays (a tank's pintle MG)

// Where a design's weapon slot sits on a type: the turret's guns (ON_GUN), or a seat's own.
struct Mount
{
	int on;
	V3 muzzle;
	int seat;                 // the seat that fires it; -1: whoever lays the turret
	float pitchMin, pitchMax; // a seat's own gun's limits
};
inline bool MountOf(int type, int slot, Mount& m)
{
	m = Mount();
	m.seat = -1;
	m.on = ON_GUN;
	const Type& t = TypeOf(type);
	if (type == TYPE_TANK && slot >= 0 && slot < 3)
	{
		m.muzzle = t.weapons[slot].muzzle;
		if (slot == 2)
			m.on = ON_TURRET, m.seat = 2, m.pitchMin = t.seats[2].pitchMin, m.pitchMax = t.seats[2].pitchMax;
		return true;
	}
	if (type == TYPE_APC && slot >= 0 && slot < 2)
	{
		m.muzzle = slot == 0 ? t.weapons[0].muzzle : Make(62, 12, 108); // the second beside the turret's gun
		return true;
	}
	if (type == TYPE_ARTY && slot >= 0 && slot < 2)
	{
		m.muzzle = t.weapons[0].muzzle;
		if (slot == 1) // on the cab's roof, the driver's
			m.on = ON_HULL, m.muzzle = Make(124, 24, 108), m.seat = 0, m.pitchMin = -8, m.pitchMax = 40;
		return true;
	}
	if (type == TYPE_GUNSHIP && slot >= 0 && slot < 3) // the pilot's pods, the gunner's under the nose, the doors' (a pair: MountWeapons)
	{
		m.on = ON_HULL, m.muzzle = t.weapons[slot].muzzle, m.seat = slot;
		m.pitchMin = t.seats[slot].pitchMin, m.pitchMax = t.seats[slot].pitchMax;
		return true;
	}
	if (type == TYPE_VTOL && slot >= 0 && slot < 2) // the pilot's pods, the gunner's under the nose
	{
		m.on = ON_HULL, m.muzzle = t.weapons[slot].muzzle, m.seat = slot;
		m.pitchMin = t.seats[slot].pitchMin, m.pitchMax = t.seats[slot].pitchMax;
		return true;
	}
	if ((type == TYPE_BUGGY || type == TYPE_TRUCK) && slot == 0)
	{
		m.muzzle = t.weapons[0].muzzle;
		return true;
	}
	return false;
}

inline Weapon DesignWeapon(int wp, int on, V3 at)
{
	Weapon w;
	switch (wp)
	{
	case WP_HMG:
		w = Wpn("Heavy MG", WPN_MG, on, at, 60, 0, 1.0f / 6.0f, 0.012f, 0, 0, 2);
		w.ammo = 200, w.heat = 1.5f;
		break;
	case WP_GL:
		w = Wpn("Grenade Launcher", WPN_CANNON, on, at, 110, 250, 1.0f, 0.01f, 1600, 0.9f, 0);
		w.ammo = 30, w.heat = 6;
		break;
	case WP_LCANNON:
		w = Wpn("Light Cannon", WPN_CANNON, on, at, 200, 120, 2.0f, 0, 4500, 0.25f, 0);
		w.ammo = 40, w.heat = 10;
		break;
	case WP_CANNON:
		w = Wpn("Cannon", WPN_CANNON, on, at, 350, 200, 3.0f, 0, 4500, 0.25f, 0);
		break;
	case WP_MISSILE:
		w = Wpn("Missile Launcher", WPN_CANNON, on, at, 400, 160, 5.0f, 0, 1700, 0, 0);
		w.ammo = 10, w.heat = 25, w.guided = true;
		break;
	case WP_ROCKETS:
		w = Wpn("Rocket Pod", WPN_CANNON, on, at, 150, 200, 6.0f, 0.02f, 2400, 0.08f, 0);
		w.ammo = 24, w.heat = 30, w.salvo = 4;
		break;
	case WP_ARTY:
		w = Wpn("Howitzer", WPN_ARTY, on, at, 300, 400, 6.0f, 0, 0, 0.5f, 0);
		break;
	default:
		w = Wpn("MG", WPN_MG, on, at, 33, 0, 1.0f / 9.0f, 0.018f, 0, 0, 3);
		break;
	}
	return w;
}

// A type's row with a design's weapons in its slots, in the slots' order; an empty slot has no gun. False (t is the plain row): the type has
// no slots. The artillery keeps its howitzer at 0, which its laying reads; with that slot empty nobody fires it.
inline bool MountWeapons(Type& t, int type, const int w[MOUNT_SLOTS])
{
	const Type& row = TypeOf(type);
	t = row;
	Mount m;
	if (!MountOf(type, 0, m))
		return false;
	t.nWeapons = 0;
	for (int i = 0; i < t.nSeats; i++)
		t.seats[i].weapon = -1;
	for (int s = 0; s < MOUNT_SLOTS && t.nWeapons < MAX_VEH_WEAPONS; s++)
	{
		if (!MountOf(type, s, m))
			continue;
		const bool own = w[s] == MOUNT_OWN;
		if (!own && (w[s] <= WP_NONE || w[s] >= WP_COUNT))
		{
			if (type == TYPE_ARTY && s == 0)
			{
				t.weapons[t.nWeapons] = row.weapons[0];
				t.weapons[t.nWeapons++].on = ON_HULL;
			}
			continue;
		}
		if (own && s >= row.nWeapons)
			continue;
		t.weapons[t.nWeapons] = own ? row.weapons[s] : DesignWeapon(w[s], m.on, m.muzzle);
		if (m.seat >= 0)
		{
			t.seats[m.seat].weapon = t.nWeapons;
			t.seats[m.seat].pitchMin = m.pitchMin, t.seats[m.seat].pitchMax = m.pitchMax;
		}
		if (type == TYPE_VTOL && s == 1 && w[s] == WP_LCANNON) // it fires quickly under this nose
			t.weapons[t.nWeapons] = row.weapons[1];
		if ((type == TYPE_GUNSHIP || type == TYPE_VTOL) && s == 0 && !own && t.weapons[t.nWeapons].salvo > 1) // a pod under each wing: twice the salvo
			t.weapons[t.nWeapons].salvo = 8, t.weapons[t.nWeapons].interval = 8, t.weapons[t.nWeapons].apart = row.weapons[0].apart;
		t.nWeapons++;
		if (type == TYPE_GUNSHIP && s == 2 && t.nWeapons < MAX_VEH_WEAPONS) // the other door's
		{
			t.weapons[t.nWeapons] = t.weapons[t.nWeapons - 1];
			t.weapons[t.nWeapons].muzzle.y = -m.muzzle.y;
			t.seats[3].weapon = t.nWeapons++;
		}
	}
	return true;
}

// What a design has in its slots, for the bots (rcbot-patch CHANGE 47): 4 bits a slot; 0 all: the type's own guns. 1: empty, WP_* + 1, 15: the
// type's own gun in this slot.
inline int MountsPacked(const int w[MOUNT_SLOTS])
{
	int packed = 0;
	for (int s = 0; s < MOUNT_SLOTS; s++)
		packed |= (w[s] == MOUNT_OWN ? 15 : (w[s] <= WP_NONE || w[s] >= WP_COUNT ? 1 : w[s] + 1)) << (4 * s);
	return packed;
}

// The type a classname names (h9_veh_tank ..), TYPE_NONE for none.
inline int TypeByClassname(const char* name)
{
	if (!name)
		return TYPE_NONE;
	for (int i = TYPE_NONE + 1; i < TYPE_COUNT; i++)
		if (HasRow(i) && strcmp(TypeOf(i).classname, name) == 0)
			return i;
	return TYPE_NONE;
}

// The type a short name names ("tank", "apc", "truck", "buggy"; the classname too), TYPE_NONE for none. Capitals count as small letters.
inline int TypeByName(const char* name)
{
	if (!name || !*name)
		return TYPE_NONE;
	static const char* const names[TYPE_COUNT] = {"", "tank", "apc", "truck", "buggy", "arty", "heli", "-", "gunship", "supply", "vtol"};
	for (int i = TYPE_NONE + 1; i < TYPE_COUNT; i++)
	{
		const char *a = name, *b = names[i];
		while (*a && *b && ((*a | 0x20) == *b))
			a++, b++;
		if (!*a && !*b && HasRow(i))
			return i;
	}
	const char* full = "artillery"; // the artillery's long name too
	const char* a = name;
	while (*a && *full && ((*a | 0x20) == *full))
		a++, full++;
	if (!*a && !*full)
		return TYPE_ARTY;
	return TypeByClassname(name);
}

// ---- the design (8.9.2, 8.9.3) ---------------------------------------------------------------------------------------------------

// Top speed from the chassis's, the engine's power and the load (weight / max weight): x power x (1.25 - 0.5 x load), within 0.4 and
// 1.15 of the chassis's.
inline float DesignTop(float chassisTop, float power, float weight, float maxWeight)
{
	const float load = maxWeight > 0 ? Clamp(weight / maxWeight, 0, 2) : 0.5f;
	return chassisTop * Clamp(power * (1.25f - 0.5f * load), 0.4f, 1.15f);
}
inline float TypeTop(const Type& t) { return DesignTop(t.chassisTop, t.power, t.weight, t.maxWeight); }
// A top speed as H9VehSt carries it (eighths): the server drives at exactly this, so the driver's client, which steps with the top the
// wire gave it, steps the same (a top that was no whole eighth -- the artillery's 383.33, many a factory design's -- had his client
// corrected now and then)
inline float WireTop(float top) { return floorf(top * 8 + 0.5f) / 8; }

// The armour and the hull: the design's maxima and what is left. Sides: left and right each have the side's plates.
struct Health
{
	float hull, hullMax;
	float armour[FACE_COUNT], armourMax[FACE_COUNT];
};

inline void HealthInit(Health& h, float hull, const int plates[3], float plateArmour)
{
	h.hull = h.hullMax = hull > 1 ? hull : 1;
	const float a[FACE_COUNT] = {plates[0] * plateArmour, plates[1] * plateArmour, plates[1] * plateArmour, plates[2] * plateArmour};
	for (int i = 0; i < FACE_COUNT; i++)
		h.armour[i] = h.armourMax[i] = a[i] > 0 ? a[i] : 0;
}

inline float HealthTotal(const Health& h)
{
	return h.hull + h.armour[0] + h.armour[1] + h.armour[2] + h.armour[3];
}
inline float HealthMax(const Health& h)
{
	return h.hullMax + h.armourMax[0] + h.armourMax[1] + h.armourMax[2] + h.armourMax[3];
}
// health as a share of the whole, 0 to 1
inline float HealthShare(const Health& h)
{
	const float m = HealthMax(h);
	return m > 0 ? Clamp(HealthTotal(h) / m, 0, 1) : 0;
}

// The facing a hit lands on (8.9.3). `from` is the way from the vehicle to where the hit came from, in the hull's frame (x ahead, y
// left, z up). Within 45 degrees of the nose the front, within 45 of the tail the rear, the rest the sides. Splash from within 30
// degrees of straight above (artillery, a grenade on the roof) or straight below (a mine) lands on the rear, the thinnest.
inline int HitFacing(V3 from, bool splash)
{
	const float flat = sqrtf(from.x * from.x + from.y * from.y);
	if (splash && atan2f(flat, fabsf(from.z)) < 30 * RAD)
		return FACE_REAR;
	if (flat < 1e-4f)
		return FACE_REAR; // straight above or below: the roof and the belly count as the rear
	const float yaw = atan2f(from.y, from.x) / RAD;
	if (fabsf(yaw) <= 45)
		return FACE_FRONT;
	if (fabsf(yaw) >= 135)
		return FACE_REAR;
	return yaw > 0 ? FACE_LEFT : FACE_RIGHT;
}

// What a hit does, before armour: bullets and blades x bulletScale (8.1), blasts and the rest whole.
inline float ScaledDamage(float damage, bool bullet, float bulletScale)
{
	if (!(damage > 0))
		return 0;
	return bullet ? damage * Clamp(bulletScale, 0, 1) : damage;
}

// A hit on a facing: its armour takes it until it is gone, the hull the rest. Returns what the hull took.
inline float ApplyHit(Health& h, int facing, float damage)
{
	if (!(damage > 0))
		return 0;
	if (facing < 0 || facing >= FACE_COUNT)
		facing = FACE_REAR;
	float left = damage;
	const float soak = h.armour[facing] < left ? h.armour[facing] : left;
	h.armour[facing] -= soak;
	left -= soak;
	const float hull = h.hull < left ? h.hull : left;
	h.hull -= hull;
	return hull;
}

// Repair (8.9.3: the hull first, then the armour, the most worn facing first). Returns what was used.
inline float Repair(Health& h, float amount)
{
	if (!(amount > 0))
		return 0;
	float left = amount;
	const float hull = h.hullMax - h.hull < left ? h.hullMax - h.hull : left;
	h.hull += hull;
	left -= hull;
	while (left > 0.001f)
	{
		int worst = -1;
		float share = 1;
		for (int i = 0; i < FACE_COUNT; i++)
		{
			if (h.armourMax[i] <= 0 || h.armour[i] >= h.armourMax[i])
				continue;
			const float s = h.armour[i] / h.armourMax[i];
			if (worst < 0 || s < share)
				worst = i, share = s;
		}
		if (worst < 0)
			break;
		const float put = h.armourMax[worst] - h.armour[worst] < left ? h.armourMax[worst] - h.armour[worst] : left;
		h.armour[worst] += put;
		left -= put;
	}
	return amount - left;
}

// ---- the armour's kind and the decoys (docs\STRATEGY.txt 8.9.11; the keys "plating" and "decoys") -------------------------------------

// Numbered as st_factory.inc's ST_AR_*. Reactive: each facing takes most of the first rocket that strikes it, its charge bursting outward;
// cage: half a steel plate's points, but bars that spoil every rocket while any of them stand.
enum
{
	PLATE_STEEL,
	PLATE_REACTIVE,
	PLATE_CAGE,
	PLATE_COUNT
};
const float REACTIVE_TAKES = 0.6f, CAGE_TAKES = 0.4f; // of a rocket's or a missile's damage
const float REACTIVE_REACH = 150, REACTIVE_HURT = 60; // the burst: men within that of the plate, at most that damage
struct Plating
{
	int kind;
	bool spent[FACE_COUNT]; // a reactive facing that has burst: plain plates until its armour is whole again
};
inline float PlatePoints(int kind, float steel) { return kind == PLATE_CAGE ? steel * 0.5f : steel; }
// What a rocket or a missile leaves to do to a facing; burst: a reactive charge went off on it.
inline float RocketLeft(Plating& p, const Health& h, int facing, float damage, bool& burst)
{
	burst = false;
	if (facing < 0 || facing >= FACE_COUNT || h.armour[facing] <= 0)
		return damage;
	if (p.kind == PLATE_REACTIVE && !p.spent[facing])
	{
		p.spent[facing] = burst = true;
		return damage * (1 - REACTIVE_TAKES);
	}
	return p.kind == PLATE_CAGE ? damage * (1 - CAGE_TAKES) : damage;
}
// After a repair: a facing whose armour is whole has its charge again.
inline void PlatingMend(Plating& p, const Health& h)
{
	for (int i = 0; i < FACE_COUNT; i++)
		if (h.armourMax[i] > 0 && h.armour[i] >= h.armourMax[i] - 0.5f)
			p.spent[i] = false;
}
// The burst's harm to a man `dist` from the plate.
inline float ReactiveHarm(float dist) { return dist >= REACTIVE_REACH ? 0 : REACTIVE_HURT * (1 - 0.5f * dist / REACTIVE_REACH); }

// An anti-air missile's flight (st_aa.amxx's towers and launchers): its new velocity, turned at most SEEK_TURN a second to where the target will
// be when it gets there. A target a hard turn abeam gets away from it.
const float SEEK_SPEED = 1700, SEEK_TURN = 2.2f, SEEK_FUSE = 90, SEEK_DAMAGE = 800;
inline V3 SeekTurn(V3 vel, V3 to, V3 targetVel, float dt)
{
	const float speed = sqrtf(vel.x * vel.x + vel.y * vel.y + vel.z * vel.z), dist = sqrtf(to.x * to.x + to.y * to.y + to.z * to.z);
	if (speed < 1 || dist < 1)
		return vel;
	const float lead = dist / speed > 2 ? 2 : dist / speed;
	V3 aim = Make(to.x + targetVel.x * lead, to.y + targetVel.y * lead, to.z + targetVel.z * lead);
	const float len = sqrtf(aim.x * aim.x + aim.y * aim.y + aim.z * aim.z);
	if (len < 1)
		return vel;
	const V3 a = Make(vel.x / speed, vel.y / speed, vel.z / speed), b = Make(aim.x / len, aim.y / len, aim.z / len);
	const float angle = acosf(Clamp(a.x * b.x + a.y * b.y + a.z * b.z, -1, 1)), step = SEEK_TURN * dt;
	if (angle < 0.001f || angle > 1.8f) // it flew by: straight on
		return vel;
	// along the great circle from a to b, by the step
	const float k = step >= angle ? 1.0f : step / angle, sn = sinf(angle);
	const float p = sn > 0.01f ? sinf((1 - k) * angle) / sn : 1 - k, q = sn > 0.01f ? sinf(k * angle) / sn : k;
	return Make((a.x * p + b.x * q) * speed, (a.y * p + b.y * q) * speed, (a.z * p + b.z * q) * speed);
}

// Flares against a missile on its way: it goes after them and bursts there. Dropped too late, with the missile this near, they do not draw it off.
// They fall from under the machine, clear of it by the time the missile is there.
const float SEEK_SURE = 450, FLARE_UNDER = 90, FLARE_FALL = 300, FLARE_BURN = 3;
inline bool SeekDecoyed(float dist) { return dist >= SEEK_SURE; }
inline V3 FlareAt(V3 dropped, float age) { return Make(dropped.x, dropped.y, dropped.z - FLARE_UNDER - FLARE_FALL * age); }

// Smoke on a ground vehicle, flares on a helicopter: `most` charges, one back every `refill` seconds (0: at the depot alone).
struct Decoys
{
	int have, most;
	float refill, next;
	float depot; // a depot's shares towards the next charge
};
const float SMOKE_TIME = 6, DECOY_GAP = 1.5f; // seconds the smoke hides it; between two charges
inline void DecoysInit(Decoys& d, int most, float refill)
{
	d.most = d.have = most > 0 ? (most > 9 ? 9 : most) : 0;
	d.refill = refill > 0 ? refill : 0;
	d.next = -1;
	d.depot = 0;
}
// A depot gives `share` of a full load: a charge comes back whole. True when it took any of it.
inline bool DecoyRearm(Decoys& d, float share)
{
	if (d.have >= d.most || !(share > 0))
	{
		d.depot = 0;
		return false;
	}
	d.depot += share * d.most;
	while (d.depot > 0.999f && d.have < d.most)
		d.have++, d.depot -= 1;
	return true;
}
inline bool DecoyUse(Decoys& d, float now)
{
	if (d.have <= 0)
		return false;
	d.have--;
	if (d.refill > 0 && d.next < 0)
		d.next = now + d.refill;
	return true;
}
inline void DecoyTick(Decoys& d, float now)
{
	if (d.next < 0 || now < d.next)
		return;
	if (d.have < d.most)
		d.have++;
	d.next = d.have < d.most ? now + d.refill : -1;
}

// WHEN AN AI AT THE WHEEL USES THEM (st_ai_smoke 1; mp.dll change 160). It goes by what the crew's HUD tells a player: the lock's share, what hit
// the vehicle lately and from where. AiHurt: what it took in the last seconds, as a share of its whole hull.
struct AiHurt
{
	float share, at;
};
const float AI_LOCK_FLARE = 0.8f;                  // a lock this far on: a flare, but only from a full load, so that one stays for the missile
const float AI_HURT_TIME = 3, AI_HURT_SHARE = 0.15f; // hit for this share of its hull (plates counted) within this time: hit hard
const float AI_HULL_LOW = 0.4f, AI_AWAY = 0.3f;    // it drives off: under this share of its hull, or its way leads from where the shot came
const float AI_SMOKE_GAP = 12;                     // seconds between two clouds of an AI's
inline void AiHurtAdd(AiHurt& h, float now, float share)
{
	if (now > h.at + AI_HURT_TIME || now < h.at)
		h.share = 0;
	h.share += share > 0 ? share : 0;
	h.at = now;
}
inline bool AiFlareOnLock(float lock, const Decoys& d) { return lock >= AI_LOCK_FLARE && d.most > 1 && d.have >= d.most; }
// drives: on its way and rolling. away: the cosine between its way and the way out of the fire (1 straight away from it, -1 straight at it).
inline bool AiSmokes(const AiHurt& h, float now, float hull, bool drives, float away)
{
	return drives && now >= h.at && now <= h.at + AI_HURT_TIME && h.share >= AI_HURT_SHARE && (away > AI_AWAY || hull < AI_HULL_LOW);
}

// The damage shown (as the Mech's, ts_mechwarrior.sma mw_wear): 0 whole, 1 under two thirds of the health, 2 under a third.
inline int DamageState(float share)
{
	return share < 1.0f / 3.0f ? 2 : (share < 2.0f / 3.0f ? 1 : 0);
}
// Smoke and sparks at the fx points under a third (mw_wreck, tsm_mech_smoke 33); fire near death, under this share of the hull.
const float FIRE_HULL = 0.2f;

// The skin (export-weapons/strategy/vehicles/README.txt): colour + 3 x damage, burnt out 9; a tracked vehicle + 10 x tread phase.
// colour 0 neutral, 1 MSR, 2 Insurrection (the models are painted for sides 1 and 2; anything else neutral).
inline int SkinOf(int side, int damage, int phase, bool burnt, bool treads)
{
	const int colour = (side == 1 || side == 2) ? side : 0;
	const int d = damage < 0 ? 0 : (damage > 2 ? 2 : damage);
	int skin = burnt ? 9 : colour + 3 * d;
	if (treads)
		skin += 10 * (((phase % 3) + 3) % 3);
	return skin;
}

// The tread phase, stepped by the track's travel: `along` adds up the units moved (either way), and each treadStep of it is a step
// of the phase, at most `maxSteps` in one call (a phase that jumps by more strobes backwards). Returns the phase now (0..2).
inline int TreadAdvance(float& along, int phase, float moved, float step, int maxSteps)
{
	if (!(step > 0))
		return phase;
	along += moved;
	int steps = (int)(along / step);
	along -= steps * step;
	if (steps > maxSteps)
		steps = maxSteps;
	else if (steps < -maxSteps)
		steps = -maxSteps;
	return (((phase + steps) % 3) + 3) % 3;
}

// ---- seats -----------------------------------------------------------------------------------------------------------------------

inline bool SeatTaken(unsigned occupied, int seat) { return seat >= 0 && seat < MAX_VEH_SEATS && (occupied & (1u << seat)) != 0; }

// The free seat nearest a player who climbs in (his place in the hull's frame, model space). Ties go to the lower seat. -1: full.
inline int NearestFreeSeat(const Type& t, unsigned occupied, V3 local)
{
	int best = -1;
	float bestD = 0;
	for (int i = 0; i < t.nSeats; i++)
	{
		if (SeatTaken(occupied, i) || t.seats[i].role == ROLE_HQ)
			continue; // the command seat is taken by name alone (st_command)
		const float dx = local.x - t.seats[i].sit.x, dy = local.y - t.seats[i].sit.y;
		const float d = dx * dx + dy * dy;
		if (best < 0 || d < bestD - 0.01f)
			best = i, bestD = d;
	}
	return best;
}

// The free seat a person who climbs in gets (st_veh_best_seat): the wheel, else a gun (the lowest seat with one), else the nearest seat.
// -1: full.
inline int BestFreeSeat(const Type& t, unsigned occupied, V3 local)
{
	for (int pass = 0; pass < 2; pass++)
		for (int i = 0; i < t.nSeats; i++)
		{
			const Seat& s = t.seats[i];
			if (SeatTaken(occupied, i) || s.role == ROLE_HQ)
				continue;
			if (pass == 0 ? s.role == ROLE_DRIVER : (s.turret || s.weapon >= 0))
				return i;
		}
	return NearestFreeSeat(t, occupied, local);
}

// Whether a vehicle may not be driven by this one (pev iuser4, h9_veh_driver): 0 anyone may, -1 nobody, DRIVER_PEOPLE no bot and no AI, else
// that player alone.
const int DRIVER_NOBODY = -1, DRIVER_PEOPLE = -2;
inline bool DriverBarred(int keeper, int player, bool bot)
{
	if (keeper == 0)
		return false;
	return keeper == DRIVER_PEOPLE ? bot || player <= 0 : (player <= 0 || player != keeper);
}

// Whether a player in seat `from` may move to seat `to` (the number keys 1..8 are seats 0..7): a seat of the type, and free.
inline bool CanSwitch(const Type& t, unsigned occupied, int from, int to)
{
	return to >= 0 && to < t.nSeats && to != from && !SeatTaken(occupied, to) && t.seats[to].role != ROLE_HQ &&
		(from < 0 || from >= t.nSeats || t.seats[from].role != ROLE_HQ);
}

// The seats a player picks by key (1 to this): every seat but the command seat, which is the last of a type that has one.
inline int KeySeats(const Type& t)
{
	int n = t.nSeats;
	while (n > 0 && t.seats[n - 1].role == ROLE_HQ)
		n--;
	return n;
}

// The seat that lays the turret now: the turret seat when it is taken, else the driver where the type lets him (the tank), else -1.
inline int TurretSeat(const Type& t, unsigned occupied)
{
	int driver = -1;
	for (int i = 0; i < t.nSeats; i++)
	{
		if (t.seats[i].turret && SeatTaken(occupied, i))
			return i;
		if (t.seats[i].role == ROLE_DRIVER && driver < 0)
			driver = i;
	}
	return t.driverTurret && SeatTaken(occupied, driver) ? driver : -1;
}

// The seat with the turret's gun, taken or not; -1 none (a helicopter, the supply truck).
inline int GunSeat(const Type& t)
{
	for (int i = 0; i < t.nSeats; i++)
		if (t.seats[i].turret)
			return i;
	return -1;
}

inline int DriverSeat(const Type& t)
{
	for (int i = 0; i < t.nSeats; i++)
		if (t.seats[i].role == ROLE_DRIVER)
			return i;
	return -1;
}

// The fire sequence for the gun's elevation: the type's own, or the one of the highest band it is laid at (the artillery's recoil shortens
// as the gun rises, so the breech never goes through the gun house's floor).
inline int FireSeqFor(const Type& t, float pitch)
{
	if (t.seqFireTop >= 0 && pitch >= t.fireTopAt)
		return t.seqFireTop;
	if (t.seqFireHigh >= 0 && pitch >= t.fireHighAt)
		return t.seqFireHigh;
	if (t.seqFireMid >= 0 && pitch >= t.fireMidAt)
		return t.seqFireMid;
	return t.seqFire;
}

// Whether a type deploys over time (the artillery's legs and spade), rather than at once (the APC's pose, the truck).
inline bool SlowDeploy(const Type& t) { return t.seqDeploy >= 0; }

// The turret's guns (ON_GUN), in order: [0] fires on attack, [1] on attack2. Returns how many (0..2).
inline int TurretWeapons(const Type& t, int out[2])
{
	int n = 0;
	for (int i = 0; i < t.nWeapons && n < 2; i++)
		if (t.weapons[i].on == ON_GUN)
			out[n++] = i;
	return n;
}

// The weapons a seat fires now: the turret's when it lays it, else the seat's own gun. out[0] on attack, out[1] on attack2 (-1 none).
inline void SeatWeapons(const Type& t, unsigned occupied, int seat, int out[2])
{
	out[0] = out[1] = -1;
	if (seat < 0 || seat >= t.nSeats)
		return;
	if (TurretSeat(t, occupied) == seat)
	{
		int w[2] = {-1, -1};
		const int n = TurretWeapons(t, w);
		out[0] = n > 0 ? w[0] : -1;
		out[1] = n > 1 ? w[1] : -1;
		return;
	}
	if (t.seats[seat].role == ROLE_PASSENGER)
		return;
	out[0] = t.seats[seat].weapon;
}

// Where a player who leaves seat `seat` may stand, best first, in the hull's frame on the ground (z 0): rig.json's exits for a passenger
// of a vehicle that has them (the APC's ramp), else beside the seat's own side, the other side, behind, ahead, and on the roof. `gap` is
// the space between the body and him. Returns how many (at most MAX_EXIT_SPOTS).
inline int ExitSpots(const Type& t, int seat, float gap, V3 out[MAX_EXIT_SPOTS])
{
	int n = 0;
	const bool passenger = seat >= 0 && seat < t.nSeats && t.seats[seat].role == ROLE_PASSENGER;
	if (passenger)
		for (int i = 0; i < t.nExits && n < MAX_EXIT_SPOTS; i++)
			out[n++] = Make(t.exits[i].x, t.exits[i].y, 0);
	const float x = seat >= 0 && seat < t.nSeats ? Clamp(t.seats[seat].sit.x, -t.length / 2 + 20, t.length / 2 - 20) : 0;
	const float side = seat >= 0 && seat < t.nSeats && t.seats[seat].sit.y < 0 ? -1.0f : 1.0f;
	const float wide = t.width / 2 + 16 + gap, back = t.length / 2 + 16 + gap;
	const V3 rest[] = {Make(x, side * wide, 0), Make(x, -side * wide, 0), Make(0, side * wide, 0), Make(0, -side * wide, 0),
		Make(-back, 0, 0), Make(back, 0, 0), Make(0, 0, t.height + 1)};
	for (const V3& v : rest)
		if (n < MAX_EXIT_SPOTS)
			out[n++] = v;
	return n;
}

// After the type's own spots: a ring round the hull, farther out each `ring` (0..2), `k` (0..11) going round from the seat's side
// alternately ahead and behind by 30 degrees; in the hull's frame (x ahead, y left), on the ground. Every spot of the first ring is
// outside the hull itself; the third is outside even the box square to the map that holds the turned hull (h9_vehicle.cpp FitBox), at
// any yaw (mp.dll change 145).
inline V3 ExitRingSpot(const Type& t, int seat, int ring, int k)
{
	const float side = seat >= 0 && seat < t.nSeats && t.seats[seat].sit.y < 0 ? -90.0f : 90.0f;
	const float half = sqrtf(t.length * t.length + t.width * t.width) * 0.5f;
	const float a = (side + (k % 2 ? -1 : 1) * ((k + 1) / 2) * 30.0f) * RAD;
	const float d = half + 40.0f + ring * 70.0f;
	return Make(cosf(a) * d, sinf(a) * d, 0);
}

// The model's body number for its crew (a type with crewBody: bodypart 1 the driver, 2 the gunner, one submodel each beside none):
// driver + 2 x gunner, 0 for any other type.
inline int CrewBody(const Type& t, unsigned occupied)
{
	if (!t.crewBody)
		return 0;
	int driver = 0, gunner = 0;
	for (int i = 0; i < t.nSeats; i++)
	{
		if (!SeatTaken(occupied, i))
			continue;
		if (t.seats[i].role == ROLE_DRIVER)
			driver = 1;
		else if (t.seats[i].role == ROLE_GUNNER)
			gunner = 1;
	}
	return driver + 2 * gunner;
}

// Whether a hit at `at` (the hull's frame, model space) strikes the rider of open seat `seat`: within `reach` across of the line from
// his seat (`sit`, his body) up to his eye (`eye`, where his head is; the turret's and the gun's turn applied by the caller), from a
// little under the seat to a little over the eye. The open seats' riders are not solid; a bullet into the vehicle there is his.
inline bool OpenSeatHit(V3 sit, V3 eye, V3 at, float reach)
{
	const V3 axis = Sub(eye, sit);
	const float len2 = Dot(axis, axis);
	if (len2 < 1e-3f)
		return false;
	const float u = Dot(Sub(at, sit), axis) / len2;
	if (u < -0.1f || u > 1.2f)
		return false;
	const V3 near = Add(sit, Mul(axis, Clamp(u, 0, 1)));
	const V3 d = Sub(at, near);
	return d.x * d.x + d.y * d.y <= reach * reach && fabsf(d.z) <= reach + 8;
}

// ---- the rider a bullet can reach ----
// WHAT SHOWS of each open seat's rider, as the clients draw him (cl_dll/h9_vehcrew_calc.h): his body from `low` (the hips) to `high` (the
// top of his head), and what is in the way: the hatch's rim (nothing of him under it can be hit, and the shot must come over it), a
// shield (a gun's, or the open hatch's lid) and, for a man in a door, the side he can be shot from. A hatch gunner is an open seat
// only while h9_veh_hatch_open is on (Hatch, below); the rest are open always (8.1).
struct Exposed
{
	int type, seat;
	bool hatch;      // he stands in the hatch of armour (or in a helicopter's door): h9_veh_hatch_open, and half of a blast
	int on;          // ON_: what his body turns with
	V3 low, high;    // model space at rest
	float rim;       // the hatch's rim (0 none)
	float shieldAt;  // the shield: its middle, degrees to the left of what he turns with; how far to each side; its top
	float shieldHalf, shieldTop;
	float doorAt, doorHalf; // the door: a shot from outside this span of directions meets the hull (half 0: from anywhere)
};
const float RIDER_REACH = 9; // units from the middle of his body a round still strikes
const float RIDER_HEAD = 10; // his head: this much under the top

inline const Exposed* ExposedOf(int type, int seat)
{
	static const Exposed e[] = {
#if H9_HATCH_MODELS
		{TYPE_TANK, 2, true, ON_TURRET, {-57, 25, 99}, {-50, 25, 134}, 102, 180, 36, 113, 0, 0},
		{TYPE_APC, 1, true, ON_TURRET, {0, 0, 93}, {7, 0, 128}, 98, 0, 40, 111, 0, 0},
		{TYPE_ARTY, 1, true, ON_TURRET, {-61, 25, 121}, {-57, 25, 156}, 130.5f, 180, 36, 146, 0, 0},
		{TYPE_HELI, 2, true, ON_HULL, {20, 10, 43}, {20, 18, 79}, 0, 0, 0, 0, 90, 60},
		{TYPE_HELI, 3, true, ON_HULL, {20, -10, 43}, {20, -18, 79}, 0, 0, 0, 0, -90, 60},
		{TYPE_TRUCK, 1, false, ON_TURRET, {59, 0, 120}, {66, 0, 155}, 123.5f, 0, 35, 142, 0, 0},
		{TYPE_BUGGY, 0, false, ON_HULL, {4, 16, 29}, {8, 16, 65}, 0, 0, 0, 0, 0, 0},
		{TYPE_BUGGY, 1, false, ON_TURRET, {-44, 0, 40}, {-37, 0, 104}, 0, 0, 30, 96, 0, 0},
		{TYPE_BUGGY, 2, false, ON_HULL, {4, -16, 29}, {8, -16, 65}, 0, 0, 0, 0, 0, 0},
#else
		{TYPE_TRUCK, 1, false, ON_TURRET, {57, 0, 113}, {56, 0, 147}, 123.5f, 0, 35, 142, 0, 0},
		{TYPE_BUGGY, 0, false, ON_HULL, {1, 16, 28}, {4, 16, 66}, 0, 0, 0, 0, 0, 0},
		{TYPE_BUGGY, 1, false, ON_TURRET, {-44, 0, 40}, {-40, 0, 100}, 0, 0, 30, 96, 0, 0},
		{TYPE_BUGGY, 2, false, ON_HULL, {1, -16, 28}, {4, -16, 66}, 0, 0, 0, 0, 0, 0},
#endif
		{TYPE_TRUCK, 3, false, ON_HULL, {20, -30, 54}, {22, -30, 91}, 0, 0, 0, 0, 0, 0},
		{TYPE_GUNSHIP, 2, false, ON_HULL, {16, 10, 43}, {16, 18, 79}, 0, 0, 0, 0, 90, 55},
		{TYPE_GUNSHIP, 3, false, ON_HULL, {16, -10, 43}, {16, -18, 79}, 0, 0, 0, 0, -90, 55},
	};
	for (const Exposed& x : e)
		if (x.type == type && x.seat == seat)
			return &x;
	return nullptr;
}

// Where to aim at an exposed rider: his chest at rest, model space (turned with the turret as his row says).
inline V3 RiderChest(const Exposed& x)
{
	return Make(x.low.x + (x.high.x - x.low.x) * 0.72f, x.low.y + (x.high.y - x.low.y) * 0.72f, x.low.z + (x.high.z - x.low.z) * 0.72f);
}

// ---- frames ----------------------------------------------------------------------------------------------------------------------

// The model's rotation as the engine draws it (StudioSetUpTransform: AngleMatrix of (-pitch, yaw, roll)): m[row][col], the columns
// the model's x (ahead), y (left) and z (up) in the world. pitch is nose up, roll lifts the left side.
struct Mat
{
	float m[3][3];
};
inline Mat Rotation(float pitch, float yaw, float roll)
{
	const float sy = sinf(yaw * RAD), cy = cosf(yaw * RAD);
	const float sp = sinf(-pitch * RAD), cp = cosf(-pitch * RAD);
	const float sr = sinf(roll * RAD), cr = cosf(roll * RAD);
	Mat r;
	r.m[0][0] = cp * cy;
	r.m[1][0] = cp * sy;
	r.m[2][0] = -sp;
	r.m[0][1] = sr * sp * cy + cr * -sy;
	r.m[1][1] = sr * sp * sy + cr * cy;
	r.m[2][1] = sr * cp;
	r.m[0][2] = cr * sp * cy + -sr * -sy;
	r.m[1][2] = cr * sp * sy + -sr * cy;
	r.m[2][2] = cr * cp;
	return r;
}
inline V3 Apply(const Mat& r, V3 v)
{
	return Make(r.m[0][0] * v.x + r.m[0][1] * v.y + r.m[0][2] * v.z, r.m[1][0] * v.x + r.m[1][1] * v.y + r.m[1][2] * v.z,
		r.m[2][0] * v.x + r.m[2][1] * v.y + r.m[2][2] * v.z);
}
inline V3 ApplyInverse(const Mat& r, V3 v)
{
	return Make(r.m[0][0] * v.x + r.m[1][0] * v.y + r.m[2][0] * v.z, r.m[0][1] * v.x + r.m[1][1] * v.y + r.m[2][1] * v.z,
		r.m[0][2] * v.x + r.m[1][2] * v.y + r.m[2][2] * v.z);
}
// a point of the model (model space) in the world
inline V3 ToWorld(V3 origin, float pitch, float yaw, float roll, V3 local) { return Add(origin, Apply(Rotation(pitch, yaw, roll), local)); }

// A point turned about the turret's pivot by its yaw (+ left).
inline V3 TurnYaw(V3 p, V3 pivot, float yaw)
{
	const float s = sinf(yaw * RAD), c = cosf(yaw * RAD), dx = p.x - pivot.x, dy = p.y - pivot.y;
	return Make(pivot.x + dx * c - dy * s, pivot.y + dx * s + dy * c, p.z);
}
// A point turned about the gun's trunnions by its elevation (+ up: the end ahead of the pivot rises).
inline V3 TurnPitch(V3 p, V3 pivot, float pitch)
{
	const float s = sinf(pitch * RAD), c = cosf(pitch * RAD), dx = p.x - pivot.x, dz = p.z - pivot.z;
	return Make(pivot.x + dx * c - dz * s, p.y, pivot.z + dx * s + dz * c);
}
// A point of the model at rest, where the controllers have it: on the gun pitched then turned, on the turret turned, on the hull as is.
inline V3 Mounted(const Type& t, int on, V3 at, float turretYaw, float gunPitch)
{
	if (on == ON_GUN)
		return TurnYaw(TurnPitch(at, t.gunPivot, gunPitch), t.turretPivot, turretYaw);
	if (on == ON_TURRET)
		return TurnYaw(at, t.turretPivot, turretYaw);
	return at;
}
// The way the gun points in the hull's frame: elevation `pitch` (+ up) over the turret's yaw (+ left).
inline V3 GunDir(float yaw, float pitch)
{
	return Make(cosf(pitch * RAD) * cosf(yaw * RAD), cosf(pitch * RAD) * sinf(yaw * RAD), sinf(pitch * RAD));
}
// The yaw (+ left) and elevation (+ up) of a direction in the hull's frame.
inline void DirAngles(V3 dir, float& yaw, float& pitch)
{
	yaw = atan2f(dir.y, dir.x) / RAD;
	pitch = atan2f(dir.z, sqrtf(dir.x * dir.x + dir.y * dir.y)) / RAD;
}

struct Turret
{
	float yaw = 0;   // degrees, + left of the nose, -180..180
	float pitch = 0; // the gun's elevation, + up
};

// ---- a seat's own gun that turns in the model ----
// WHAT TURNS: a ring with the gun and the man on it (`ring`, about the upright), and the gun in it (`pivot`). At rest the barrel points `face`
// degrees to the left of ahead. Its aim (Turret: yaw + left of that, pitch + up) is its gunner's own: worked out from what he looks at for where
// the hull and the turret stand now, so neither swings it away. The angles go to the clients in the model's controllers, and the man in the
// seat sees his gun by his own sums (cl_dll/h9_vehicle_view.cpp Frame).
struct Swivel
{
	int type, seat;
	int on;                 // ON_HULL or ON_TURRET: what the ring sits on
	int yawAt, pitchAt;     // the controllers (-1: the model has no more of them: pev blending carries it, the clients turn the bones by their names)
	float face;
	V3 ring, pivot;         // model space at rest
	float yawMost;          // to each side; 180 all round
	float yawLo, yawHi;     // the controllers' ends, the pitch as + up
	float pitchLo, pitchHi;
};
const float SWIVEL_RATE = 300; // degrees a second a man swings it
const float SWIVEL_NEAR = 160; // units: nearer than this along his look it points as if the thing stood there

inline const Swivel* SwivelOf(int type, int seat)
{
	static const Swivel s[] = {
#if H9_HATCH_MODELS
		{TYPE_TANK, 2, ON_TURRET, 2, 3, 0, {-54, 25, 100}, {-37.5f, 25, 113}, 180, -180, 180, -25, 60},
		{TYPE_HELI, 2, ON_HULL, 0, 1, 90, {20, 26.5f, 54}, {20, 26.5f, 54}, 52, -65, 65, -50, 30},
		{TYPE_HELI, 3, ON_HULL, 2, 3, -90, {20, -26.5f, 54}, {20, -26.5f, 54}, 52, -65, 65, -50, 30},
#endif
		{TYPE_VTOL, 1, ON_HULL, -1, -1, 0, {126, 0, 27}, {126, 0, 20.5f}, 90, -90, 90, -50, 5},
		{TYPE_GUNSHIP, 1, ON_HULL, -1, -1, 0, {120, 0, 29}, {120, 0, 20.5f}, 90, -90, 90, -50, 5},
		{TYPE_GUNSHIP, 2, ON_HULL, 0, 1, 90, {16, 26.5f, 54}, {16, 26.5f, 54}, 60, -65, 65, -50, 30},
		{TYPE_GUNSHIP, 3, ON_HULL, 2, 3, -90, {16, -26.5f, 54}, {16, -26.5f, 54}, 60, -65, 65, -50, 30},
	};
	for (const Swivel& w : s)
		if (w.type == type && w.seat == seat)
			return &w;
	return nullptr;
}

// A point of the gun (or, with pitch 0, of the man on its ring), given at rest, in the hull's frame.
inline V3 SwivelAt(const Type& t, const Swivel& w, V3 at, const Turret& aim, float turretYaw)
{
	const V3 ahead = TurnYaw(at, w.ring, -w.face), trunnion = TurnYaw(w.pivot, w.ring, -w.face); // the barrel along x
	return Mounted(t, w.on, TurnYaw(TurnPitch(ahead, trunnion, aim.pitch), w.ring, w.face + aim.yaw), turretYaw, 0);
}
inline V3 SwivelDir(const Swivel& w, const Turret& aim, float turretYaw)
{
	return GunDir(w.face + aim.yaw + (w.on == ON_TURRET ? turretYaw : 0), aim.pitch);
}
// Where the gun should point for the way `dir` (the hull's frame): within the seat's limits.
inline Turret SwivelWant(const Swivel& w, const Seat& s, V3 dir, float turretYaw)
{
	Turret a;
	DirAngles(dir, a.yaw, a.pitch);
	a.yaw = Wrap180(a.yaw - w.face - (w.on == ON_TURRET ? turretYaw : 0));
	if (w.yawMost < 180)
		a.yaw = Clamp(a.yaw, -w.yawMost, w.yawMost);
	a.pitch = Clamp(a.pitch, Max(s.pitchMin, w.pitchLo), s.pitchMax < w.pitchHi ? s.pitchMax : w.pitchHi);
	return a;
}
inline void SwivelStep(const Swivel& w, Turret& aim, const Turret& want, float dt)
{
	const float most = SWIVEL_RATE * dt;
	const float d = w.yawMost < 180 ? want.yaw - aim.yaw : AngleDiff(want.yaw, aim.yaw); // (a door gun goes back the way it came)
	aim.yaw = Wrap180(aim.yaw + Clamp(d, -most, most));
	aim.pitch += Clamp(want.pitch - aim.pitch, -most, most);
}
// The aim out of the two controllers' bytes (animation.cpp SetController wrote them).
inline Turret SwivelRead(const Swivel& w, int yawByte, int pitchByte)
{
	Turret a;
	a.yaw = w.yawLo + yawByte / 255.0f * (w.yawHi - w.yawLo);
	a.pitch = w.pitchLo + pitchByte / 255.0f * (w.pitchHi - w.pitchLo);
	return a;
}

// The same in two plain bytes, for a gun with no controllers.
inline void SwivelWrite(const Swivel& w, const Turret& a, unsigned char out[2])
{
	out[0] = (unsigned char)(Clamp((a.yaw - w.yawLo) / (w.yawHi - w.yawLo), 0, 1) * 255.0f + 0.5f);
	out[1] = (unsigned char)(Clamp((a.pitch - w.pitchLo) / (w.pitchHi - w.pitchLo), 0, 1) * 255.0f + 0.5f);
}

// Whether a round going from `from` to `to` (the hull's frame) strikes what shows of a rider: `share` of its way there, `head` his head.
// swivel: the aim of his seat's own gun, which he turns with (none: null)
inline bool RiderHit(const Type& t, const Exposed& x, float turretYaw, V3 from, V3 to, float& share, bool& head, const Turret* swivel = nullptr)
{
	V3 low = x.low, high = x.high;
	if (const Swivel* w = swivel ? SwivelOf(x.type, x.seat) : nullptr)
		low = TurnYaw(low, w->ring, swivel->yaw), high = TurnYaw(high, w->ring, swivel->yaw);
	if (x.rim > low.z)
		low.z = x.rim;
	low = Mounted(t, x.on, low, turretYaw, 0);
	high = Mounted(t, x.on, high, turretYaw, 0);
	// the nearest points of the round's way and of his body's middle line
	const V3 d = Sub(to, from), u = Sub(high, low), w = Sub(from, low);
	const float a = Dot(d, d), b = Dot(d, u), c = Dot(u, u), p = Dot(d, w), q = Dot(u, w), den = a * c - b * b;
	if (a < 1e-3f || c < 1e-3f)
		return false;
	float body = den > 1e-3f * a * c ? Clamp((a * q - b * p) / den, 0, 1) : 0.5f;
	float way = Clamp((b * body - p) / a, 0, 1);
	body = Clamp((b * way + q) / c, 0, 1);
	const V3 at = Add(from, Mul(d, way)), near = Add(low, Mul(u, body)), off = Sub(at, near);
	const float reach = body * sqrtf(c) > sqrtf(c) - RIDER_HEAD ? RIDER_REACH - 2 : RIDER_REACH, away2 = Dot(off, off);
	if (away2 > reach * reach)
		return false;
	const float length = sqrtf(a);
	const V3 dir = Mul(d, 1 / length);
	const float comes = atan2f(-dir.y, -dir.x) / RAD, faces = x.on == ON_HULL ? 0 : turretYaw; // the way it came from
	if (x.shieldHalf > 0 && at.z < x.shieldTop && fabsf(AngleDiff(comes, faces + x.shieldAt)) <= x.shieldHalf)
		return false;
	if (x.doorHalf > 0 && fabsf(AngleDiff(comes, faces + x.doorAt)) > x.doorHalf)
		return false;
	// over the rim and the roof round it: a round from below meets the hull first
	for (float back = 14; x.rim > 0 && back <= 56 && back < way * length; back += 14)
	{
		const V3 before = Sub(at, Mul(dir, back));
		if (fabsf(before.x) < t.length / 2 && fabsf(before.y) < t.width / 2 && before.z < x.rim - (back > 14 ? 5 : 0))
			return false;
	}
	head = at.z > high.z - RIDER_HEAD;
	share = Clamp(way - sqrtf(reach * reach - away2) / length, 0, 1);
	return true;
}
// Where a weapon's barrel begins: straight behind its muzzle, over the pivot it pitches about (a seat's own gun: at its muzzle)
inline V3 Bore(const Type& t, const Weapon& w, float turretYaw, float gunPitch)
{
	V3 at = w.muzzle;
	if (w.on == ON_GUN && at.x > t.gunPivot.x)
		at.x = t.gunPivot.x;
	return Mounted(t, w.on, at, turretYaw, gunPitch);
}
// A seat's eye in the hull's frame, where the controllers have it. A gunner's turns and tips with his gun (ON_GUN), level with the middle of
// its ring sight: what he aims at stands in the ring at every angle.
inline V3 SeatEye(const Type& t, int seat, float turretYaw, float gunPitch)
{
	if (seat < 0 || seat >= t.nSeats)
		return Make(0, 0, t.height);
	return Mounted(t, t.seats[seat].eyeOn, t.seats[seat].eye, turretYaw, gunPitch);
}
// The eye of a man at a gun of his own (SwivelOf): it goes round and tips with the gun, so that he always looks through its ring sight. One
// who only steers a gun outside (no controllers: the gunship's under its nose) sits still.
inline V3 SwivelEye(const Type& t, const Swivel& w, float turretYaw, const Turret& aim)
{
	if (w.yawAt < 0)
		return Mounted(t, w.on, t.seats[w.seat].eye, turretYaw, 0);
	return SwivelAt(t, w, t.seats[w.seat].eye, aim, turretYaw);
}
inline float GunFloor(const Type& t, float yaw);
// The gun as its gunner looks over it. It turns about a pin well under his eye, so to hit what is under his crosshair it tips up, the more the
// nearer that is, and the ring at its rear would tip out of the picture's middle with it. In his own picture it therefore lies along his look,
// by up to SIGHT_GIVE degrees within the gun's limits; his eye is over the gun as it lies there, for the client and for the server.
const float SIGHT_GIVE = 6.0f;
inline Turret SightOf(const Type& t, int seat, const Turret& gun, V3 look)
{
	if (seat < 0 || seat >= t.nSeats || t.seats[seat].eyeOn != ON_GUN || t.indirect)
		return gun;
	Turret a = gun;
	float yaw, pitch;
	DirAngles(look, yaw, pitch);
	a.yaw = Wrap180(gun.yaw + Clamp(AngleDiff(yaw, gun.yaw), -SIGHT_GIVE, SIGHT_GIVE));
	const float hi = t.gunMin < t.gunMax ? t.gunMax : t.gunMin, floor = GunFloor(t, a.yaw);
	a.pitch = Clamp(gun.pitch + Clamp(pitch - gun.pitch, -SIGHT_GIVE, SIGHT_GIVE), floor < gun.pitch ? floor : gun.pitch, Max(hi, gun.pitch));
	return a;
}
inline Turret SightOf(const Type& t, const Swivel& w, const Turret& aim, V3 look, float turretYaw)
{
	if (w.yawAt < 0)
		return aim;
	const Turret to = SwivelWant(w, t.seats[w.seat], look, turretYaw);
	const float d = w.yawMost < 180 ? to.yaw - aim.yaw : AngleDiff(to.yaw, aim.yaw);
	Turret a = aim;
	a.yaw = Wrap180(aim.yaw + Clamp(d, -SIGHT_GIVE, SIGHT_GIVE));
	a.pitch = aim.pitch + Clamp(to.pitch - aim.pitch, -SIGHT_GIVE, SIGHT_GIVE);
	return a;
}
// ---- what a gun is laid on: the point under his crosshair ----
// From the seat the crosshair's line begins at the seat's eye. The camera behind the vehicle looks along a line through a point over the hull's
// middle (ChaseMiddle), or `over` units above that along the picture's up while it has climbed at a wall (h9_vehchase_calc.h). The client says
// with each command which it is (usercmd_t::impact_position[2]: 0 the seat, else AimToCmd), and either side follows the line for itself, from
// where it has the vehicle.
const float CHASE_UP = 40.0f;  // the chase camera's look point over the hull's middle
const float AIM_NEAR = 64.0f;  // units past the gun along the look: what is nearer does not swing the gun
inline V3 ChaseMiddle(const Type& t) { return Make(0, 0, t.height * 0.6f + CHASE_UP); }
inline float AimToCmd(float over) { return 1024.0f + Clamp(over, -500, 500); }
inline bool AimOfCmd(float field, float& over)
{
	over = field - 1024.0f;
	return field >= 500.0f && field <= 1550.0f;
}
// The picture's up for a view of `pitch` (+ down) and `yaw`, no roll.
inline V3 ViewUp(float pitch, float yaw)
{
	const float p = pitch * RAD, y = yaw * RAD;
	return Make(sinf(p) * cosf(y), sinf(p) * sinf(y), cosf(p));
}
// The point on the line from `eye` along `look` that a gun turning about `pivot` is laid on: the first thing met. trace(from, to): where a line
// ends, `from` when it begins inside something. What stands between the camera behind and the gun is not aimed at.
template <class Trace>
V3 AimPoint(V3 eye, V3 look, V3 pivot, bool chase, float nearest, float range, Trace&& trace)
{
	if (chase)
		eye = Add(eye, Mul(look, Max(Dot(Sub(pivot, eye), look), 0)));
	const V3 end = trace(eye, Add(eye, Mul(look, range)));
	const V3 way = Sub(end, eye);
	return Add(eye, Mul(look, Max(sqrtf(Dot(way, way)), chase ? AIM_NEAR : nearest)));
}

// The way a shell leaves a gun of a machine that moves at `own`, so that it goes along `sight` in the world: it keeps the machine's speed, which from
// an aircraft flying across put a round 11 degrees beside the crosshair. As it is where the machine is as fast across as the shell.
inline V3 AlongSight(V3 sight, V3 own, float speed)
{
	const V3 across = Sub(own, Mul(sight, Dot(own, sight)));
	const float left = speed * speed - Dot(across, across);
	return left > 0 ? Mul(Sub(Mul(sight, sqrtf(left)), across), 1 / speed) : sight;
}

// The guns of Strategy's buildings that a man is at (dlls/h9_towerman.cpp, cl_dll/h9_vehicle_view.cpp): the MG Tower's and the Anti-Tank Gun's.
// Their models' numbers: export-weapons/strategy/buildings/mgtower/new/rig.json and .../atgun/rig.json. Lengths are over the building's
// origin, ahead of it along the gun and to the left of that.
struct TowerGun
{
	int kind;          // include/st_field.inc ST_KIND_*, the building's pev iuser1
	const char* model; // its model's name has this
	const char* title;
	float eye[3];      // his eye with the gun level: ahead, left, up
	float pin[2];      // the gun's pin, ahead and up
	bool tilts;        // his eye goes round the pin with the gun (he stands behind its sight); false: it stays: the Anti-Tank Gun's, before its sight's lens and the shield's slit, which would cover the crosshair
	float down, up;    // how far the gun is laid, degrees
	float back, left;  // the middle of what can be hit of him, behind the building's middle and to the left
	float low, high, head, half; // ... from here up to there, the head from here, half as wide
	float clear;       // nobody within this of him as he comes to stand there (he is over the building); 0: he is within its own box
};
const int TOWER_MG = 5, TOWER_AT = 19;
inline const TowerGun* TowerGuns(int& n)
{
	static const TowerGun g[] = {
		{TOWER_MG, "st_tower", "MG Tower", {-12, 0, 105}, {5, 92}, true, -60, 60, 11, 0, 79, 114, 101, 11, 64},
		{TOWER_AT, "st_atgun", "Anti-Tank Gun", {18, 21, 54}, {3, 44}, false, -20, 25, 19, 21, 17, 62, 48, 11, 0},
	};
	n = (int)(sizeof(g) / sizeof(g[0]));
	return g;
}
inline const TowerGun* TowerGunOf(int kind)
{
	int n;
	const TowerGun* g = TowerGuns(n);
	for (int i = 0; i < n; i++)
		if (g[i].kind == kind)
			return &g[i];
	return 0;
}
// By a model's path ("models/h9/strategy/st_atgun.mdl").
inline const TowerGun* TowerGunOfModel(const char* path)
{
	int n;
	const TowerGun* g = TowerGuns(n);
	for (int i = 0; path && i < n; i++)
		if (strstr(path, g[i].model))
			return &g[i];
	return 0;
}

// The eye of the man at such a gun for its pitch (+ up): the MG Tower's in line with its ring sight (at 13, 105), about the gun's pin.
const float TOWER_OVER = 30; // the camera behind him: its line runs this far over his eye, clear of his head (usercmd_t::impact_position[2], as a vehicle's)
const float TOWER_BACK = 85; // ... and it stands this far back on it
const float TOWER_NEAR = 6; // degrees between his look and its gun within which a round goes where he looks (st_build.sma's tower_manned: 8)
inline void TowerEye(const TowerGun& g, float pitch, float& ahead, float& left, float& up)
{
	left = g.eye[1];
	if (!g.tilts)
	{
		ahead = g.eye[0], up = g.eye[2];
		return;
	}
	const float s = sinf(pitch * RAD), c = cosf(pitch * RAD), x = g.eye[0] - g.pin[0], z = g.eye[2] - g.pin[1];
	ahead = g.pin[0] + x * c - z * s;
	up = g.pin[1] + x * s + z * c;
}

// ---- the turret --------------------------------------------------------------------------------------------------------------------

// One step of the turret toward an aim (the hull's frame): the shorter way round at `traverse` degrees a second, the gun at `elevate`
// within its limits. Returns how far it turned this step (the traverse's sound runs while it does).
inline float TurretStep(Turret& tu, float wantYaw, float wantPitch, float traverse, float elevate, float gunMin, float gunMax, float dt)
{
	if (!(dt > 0))
		return 0;
	const float d = AngleDiff(wantYaw, tu.yaw);
	const float most = traverse * dt;
	const float turn = Clamp(d, -most, most);
	tu.yaw = Wrap180(tu.yaw + turn);
	const float lo = gunMin < gunMax ? gunMin : gunMax, hi = gunMin < gunMax ? gunMax : gunMin;
	tu.pitch = Approach(Clamp(wantPitch, lo, hi), Clamp(tu.pitch, lo, hi), elevate * dt);
	return fabsf(turn);
}

// The least elevation the gun may have at a turret yaw: cabMin from cabFrom to cabArc degrees off ahead (the artillery's barrel over its cab, the
// buggy's over the corners of its cage, the truck's over its bed), else the gun's own limit.
inline float GunFloor(const Type& t, float yaw)
{
	const float lo = t.gunMin < t.gunMax ? t.gunMin : t.gunMax, off = fabsf(Wrap180(yaw));
	return t.cabArc > 0 && off >= t.cabFrom && off < t.cabArc ? Max(lo, t.cabMin) : lo;
}

// Whether an aim is past where the gun can go at that yaw, by more than a degree.
inline bool GunPast(const Type& t, float yaw, float wantYaw, float wantPitch)
{
	(void)wantYaw;
	const float hi = t.gunMin < t.gunMax ? t.gunMax : t.gunMin;
	return wantPitch < GunFloor(t, yaw) - 1.0f || wantPitch > hi + 1.0f;
}

// One step of a type's turret (TurretStep with its limits): a gun under the floor of where the turret would turn to (GunFloor) first
// rises, and the turret holds its yaw until the gun is clear.
inline float TurretStepOf(const Type& t, Turret& tu, float wantYaw, float wantPitch, float dt)
{
	if (!(dt > 0))
		return 0;
	if (t.cabArc <= 0)
		return TurretStep(tu, wantYaw, wantPitch, t.traverse, t.elevate, t.gunMin, t.gunMax, dt);
	const float d = AngleDiff(wantYaw, tu.yaw), most = t.traverse * dt;
	const float floor = GunFloor(t, Wrap180(tu.yaw + Clamp(d, -most, most)));
	if (tu.pitch < floor - 0.01f)
	{
		tu.pitch = Approach(floor, tu.pitch, t.elevate * dt); // the gun rises first; the turret holds
		return 0;
	}
	const float hi = t.gunMin < t.gunMax ? t.gunMax : t.gunMin;
	return TurretStep(tu, wantYaw, Max(wantPitch, floor), t.traverse, t.elevate, floor, hi, dt);
}

// ---- the artillery (8.4) -----------------------------------------------------------------------------------------------------------

enum
{
	ARTY_OK,    // in range: fire
	ARTY_NONE,  // no target (his aim meets nothing, or the sky)
	ARTY_NEAR,  // nearer than st_arty_min
	ARTY_FAR,   // farther than st_arty_max
	ARTY_STEEP  // no arc the gun can lay reaches it (far above it)
};
const float ARTY_T_NEAR = 4.0f; // seconds a shell flies at the least range, and at the most (8.4: 3 to 6)
const float ARTY_T_FAR = 6.0f;
const float ARTY_WARN = 1.5f;   // the whistle is heard this long before the impact (8.4)

struct ArtyShot
{
	int why = ARTY_NONE; // ARTY_*
	float range = 0;     // across the ground, from the muzzle
	float time = 0;      // its flight, seconds
	V3 vel = {0, 0, 0};  // the launch velocity (world)
	float yaw = 0;       // the way and the elevation the gun is laid at (world: yaw from +x, elevation from level)
	float pitch = 0;
};

// The arc from `from` (the muzzle) to `to` under gravity g (units a second squared, down): the flight takes ARTY_T_NEAR at the least range
// up to ARTY_T_FAR at the most, so a near target is lobbed high, a far one sent long and flatter; when that arc is steeper than the gun
// can be laid (maxPitch) it is flattened to the gun's highest elevation. Exact: the shell's own flight (its place is worked out from the
// launch, not stepped) lands where this says. The arc depends on minRange and maxRange, so the shot must be solved with the ranges the
// gun was laid with: refuse = false then, and a mark the spread put just past them is still shot (at the ends' flight times).
inline ArtyShot ArtySolve(V3 from, V3 to, float g, float minRange, float maxRange, float maxPitch, bool refuse = true)
{
	ArtyShot s;
	const float dx = to.x - from.x, dy = to.y - from.y, dz = to.z - from.z;
	s.range = sqrtf(dx * dx + dy * dy);
	if (!(g > 0))
		return s;
	if (refuse && s.range < minRange)
	{
		s.why = ARTY_NEAR;
		return s;
	}
	if (refuse && s.range > maxRange)
	{
		s.why = ARTY_FAR;
		return s;
	}
	const float share = maxRange > minRange ? Clamp((s.range - minRange) / (maxRange - minRange), 0, 1) : 0;
	float T = ARTY_T_NEAR + (ARTY_T_FAR - ARTY_T_NEAR) * share;
	float vz = (dz + 0.5f * g * T * T) / T, vh = s.range / T;
	const float steepest = tanf(Clamp(maxPitch, 5, 85) * RAD);
	if (vz > vh * steepest)
	{
		// too steep for the gun: the time for an arc at its highest elevation, T^2 = 2 (range x tan - dz) / g
		const float t2 = 2 * (s.range * steepest - dz) / g;
		if (!(t2 > 0.01f))
		{
			s.why = ARTY_STEEP;
			return s;
		}
		T = sqrtf(t2);
		vz = (dz + 0.5f * g * T * T) / T;
		vh = s.range / T;
	}
	s.time = T;
	s.vel = Make(s.range > 1e-3f ? dx / s.range * vh : 0, s.range > 1e-3f ? dy / s.range * vh : 0, vz);
	s.yaw = atan2f(dy, dx) / RAD;
	s.pitch = atan2f(vz, vh) / RAD;
	s.why = ARTY_OK;
	return s;
}

// Where a shell launched at `from` with `vel` is after t seconds under gravity g.
inline V3 ArtyAt(V3 from, V3 vel, float g, float t) { return Make(from.x + vel.x * t, from.y + vel.y * t, from.z + vel.z * t - 0.5f * g * t * t); }

// A shell's landing spread (8.4's arc is not a rifle): up to `most` units off the mark at the greatest range, in proportion nearer.
// u and v are two numbers in 0..1 (the caller's random draws): an even spread over the disc.
inline V3 ArtySpread(V3 mark, float range, float maxRange, float most, float u, float v)
{
	const float r = (maxRange > 0 ? Clamp(range / maxRange, 0, 1) : 0) * most * sqrtf(Clamp(u, 0, 1));
	const float a = Clamp(v, 0, 1) * 2 * 3.14159265f;
	return Make(mark.x + r * cosf(a), mark.y + r * sinf(a), mark.z);
}

// The deploy's progress (0..1) at `now` for one started at `start` taking `time` seconds.
inline float DeployShare(float now, float start, float time)
{
	return time > 0 ? Clamp((now - start) / time, 0, 1) : 1;
}

// ---- crushing and ramming ----------------------------------------------------------------------------------------------------------

const float CRUSH_MIN = 120.0f;    // up to this speed a vehicle only shoves infantry aside
const float CRUSH_PER_UNIT = 0.5f; // the buggy: the damage of each unit a second over CRUSH_MIN
const float CRUSH_REF_MASS = 3.0f; // ... at its mass in tons; heavier counts by the cube root, so speed counts most
const float CRUSH_HEAVY = 20.0f;   // tons: from this a vehicle does no less than the old rule by mass
const float RAM_MIN = 120.0f;  // a closing speed under this does no ramming damage

// What running over a man on foot does, by the vehicle's speed (units a second) and mass (tons). The buggy (3 t) does 40 at 200 and 115 at
// 350: a man without armour dies. A truck (10 t) does 134 at 300; a tank (40 t) 213, and at least what it did by mass alone. Nothing up to 120.
inline float CrushDamage(float speed, float mass)
{
	speed = fabsf(speed);
	if (speed <= CRUSH_MIN || !(mass > 0))
		return 0;
	const float byWeight = (speed - CRUSH_MIN) * CRUSH_PER_UNIT * powf(mass / CRUSH_REF_MASS, 1.0f / 3.0f);
	const float byMass = (speed - 90.0f) / 100.0f * mass * 2.5f;
	return mass >= CRUSH_HEAVY && byMass > byWeight ? byMass : byWeight;
}
// The share of its speed a vehicle keeps after running a man over: a little is lost, less the heavier it is.
inline float CrushKeep(float mass)
{
	return 1.0f - Clamp(0.24f / (mass > 0 ? mass : 1.0f), 0.004f, 0.08f);
}
// An enemy sentry in a vehicle's way (Strategy, cvar st_sentry_crush; mp.dll change 161, client.dll item 341): from which speed the vehicle
// goes through it, which destroys it, and the share of its speed it keeps then. Tanks and the like go through at little more than a walk; a truck, an
// APC, an artillery piece only at good speed, and it costs them; a lighter vehicle never does (it hurts the sentry and itself).
const float SENTRY_MIDDLE = 8.0f;        // tons: lighter than this is stopped
const float SENTRY_HEAVY_SPEED = 100.0f; // from CRUSH_HEAVY tons on
const float SENTRY_MIDDLE_SPEED = 200.0f;
const float SENTRY_HEAVY_KEEP = 0.95f, SENTRY_MIDDLE_KEEP = 0.65f;
const float SENTRY_MIDDLE_HURT = 0.02f, SENTRY_LIGHT_HURT = 0.08f; // the share of its full hull it costs the vehicle, never below half
inline bool SentryGives(float mass, float speed)
{
	speed = fabsf(speed);
	return mass >= CRUSH_HEAVY ? speed > SENTRY_HEAVY_SPEED : (mass >= SENTRY_MIDDLE && speed > SENTRY_MIDDLE_SPEED);
}
// An enemy sandbag line (cvar st_sandbag_crush; mp.dll change 167): a tank's alone, from the same speed and at the same cost
inline bool SandbagGives(float mass, float speed) { return mass >= CRUSH_HEAVY && fabsf(speed) > SENTRY_HEAVY_SPEED; }
inline float SentryKeep(float mass) { return mass >= CRUSH_HEAVY ? SENTRY_HEAVY_KEEP : SENTRY_MIDDLE_KEEP; }

// What a ram does to a vehicle, by the closing speed and the OTHER's mass: (closing - RAM_MIN) / 100 x otherMass x 6.
inline float RamDamage(float closing, float otherMass)
{
	closing = fabsf(closing);
	if (closing <= RAM_MIN || !(otherMass > 0))
		return 0;
	return (closing - RAM_MIN) / 100.0f * otherMass * 6.0f;
}

// ---- the handling --------------------------------------------------------------------------------------------------------------------

const float CRAWL = 15.0f;        // under this speed it counts as standing still
const float SLOPE_PULL = 0.35f;   // the share of gravity a slope pulls along the hull with (tracks and tyres hold the rest)
const float GRAVITY = 800.0f;
const float HOLD_SLOPE = 25.0f; // degrees: a stopped vehicle does not roll down a gentler slope

// ---- a track shot off (8.22) ----
enum { TRACK_LEFT = 1, TRACK_RIGHT = 2 }; // the ones that are off: pev body of a tracked vehicle, pev vuser2.y from bit 64 on, the wire
const float TRACK_TOP = 0.35f;  // of the top speed on one track
const float TRACK_TURN = 0.55f; // of the turn
const float TRACK_PULL = 16.0f; // degrees a second it turns toward the bare side at that speed

// The track a hit takes a share of: the side it struck, a mine's or a charge's from below the side it lay on, 0 none. from: the way to where it
// came from; at: where it struck (the hull's frame). Only a hit low down, and only where the side's armour is gone.
inline int TrackStruck(const Type& t, const Health& h, V3 from, V3 at, bool bullet)
{
	if (t.drive != DRIVE_TRACKED || bullet || at.z > t.height * 0.5f)
		return 0;
	const float flat = sqrtf(from.x * from.x + from.y * from.y);
	int side = 0;
	if (from.z < 0 && flat < -from.z)
		side = at.y >= 0 ? TRACK_LEFT : TRACK_RIGHT; // from under it
	else
	{
		const int facing = HitFacing(from, false);
		side = facing == FACE_LEFT ? TRACK_LEFT : (facing == FACE_RIGHT ? TRACK_RIGHT : 0);
	}
	return side && h.armour[side == TRACK_LEFT ? FACE_LEFT : FACE_RIGHT] <= 0 ? side : 0;
}

struct Input
{
	int push = 0;  // 1 W, -1 S
	int turn = 0;  // 1 A (left), -1 D (right)
	bool brake = false;
	bool stalled = false; // the engine is out (stalled, overheated): no drive; it rolls on and a wheeled one still steers (Step)
	bool sharp = false;   // the AI at the wheel: a tracked hull's turn starts and ends at once, as its pilot steers by it
	int tracks = 0;       // the tracks shot off (TRACK_LEFT, TRACK_RIGHT)
};

struct Motion
{
	float speed = 0; // along the nose, negative backwards
	float steer = 0; // a wheeled vehicle's front wheels, degrees, + left; a tracked one's turn as it builds up (TRACK_FULL: all of it)
	float yawRate = 0; // degrees a second, last step
};

const float TRACK_FULL = 30.0f;  // Motion::steer of a tracked hull that turns as fast as it can
const float TRACK_BUILD = 0.22f; // seconds the turn takes to build up, and two thirds of that to end: tons do not start and stop at once

// The greatest angle a wheeled vehicle's front wheels take at a speed: less near the top, and no more than its tyres hold.
inline float SteerLock(const Type& t, float speed, float top)
{
	float lock = t.maxSteer * (1 - 0.4f * Clamp(fabsf(speed) / (top > 1 ? top : 1), 0, 1));
	if (t.grip > 0 && fabsf(speed) > 1)
	{
		const float holds = atanf(t.grip * Max(t.frontDist + t.rearDist, 1) / (speed * speed)) / RAD;
		lock = lock < holds ? lock : holds;
	}
	return lock;
}

// One step of the handling. `top` is the design's top speed, `slope` the hull's pitch (nose up), `stalled` holds the engine (no drive).
// Returns the turn of the hull, degrees (+ left). Tracked: A and D turn the hull at turnRate at a standstill (a pivot in place), less
// at speed; wheeled: the front wheels steer toward maxSteer (less at speed) and the hull turns as a bicycle about its axles.
inline float Step(const Type& t, float top, Motion& m, const Input& in, float slope, bool grounded, bool stalled, float dt)
{
	if (!(dt > 0))
		return 0;
	top = top > 1 ? top : 1;
	const int off = t.drive == DRIVE_TRACKED ? in.tracks & (TRACK_LEFT | TRACK_RIGHT) : 0;
	if (off == (TRACK_LEFT | TRACK_RIGHT))
	{
		// on its road wheels: nothing drives it and it digs in
		m.yawRate = 0;
		if (grounded)
			m.speed = Approach(0, m.speed, t.brake * dt);
		return 0;
	}
	if (off)
		top = Max(top * TRACK_TOP, 1);
	const float share = Clamp(fabsf(m.speed) / top, 0, 1);
	if (t.drive == DRIVE_WHEELED)
	{
		const float lock = SteerLock(t, m.speed, top);
		const float want = in.turn == 0 ? 0 : (in.turn > 0 ? lock : -lock);
		m.steer = Approach(want, m.steer, t.turnRate * (want == 0 ? 1.5f : 1.0f) * dt);
	}
	if (grounded)
	{
		const int push = stalled ? 0 : in.push;
		if (in.brake)
			m.speed = Approach(0, m.speed, t.brake * dt);
		else if (push > 0)
		{
			if (m.speed < -CRAWL)
				m.speed = Approach(0, m.speed, t.brake * dt);
			else if (m.speed < top)
			{
				m.speed += t.accel * dt * (1 - 0.5f * Clamp(m.speed / top, 0, 1)); // it pulls less as it nears its top
				if (m.speed > top)
					m.speed = top;
			}
			else
				m.speed = Approach(top, m.speed, t.coast * dt);
		}
		else if (push < 0)
		{
			const float back = top * Clamp(t.backShare, 0.1f, 1);
			if (m.speed > CRAWL)
				m.speed = Approach(0, m.speed, t.brake * dt);
			else
				m.speed = Approach(-back, m.speed, t.accel * dt);
		}
		else // let go: it rolls to a stop, except on a slope too steep for its brakes, where it barely holds back
			m.speed = Approach(0, m.speed, (fabsf(slope) > HOLD_SLOPE ? 0.2f : 1.0f) * t.coast * dt);
		// gravity along a real slope: up slows, down speeds
		if (fabsf(slope) > 3.0f)
			m.speed -= GRAVITY * SLOPE_PULL * sinf(slope * RAD) * dt;
		// let go (or braked) at a crawl it stands, on the flat and on a slope up to HOLD_SLOPE: the tracks and the brakes hold it
		if ((push == 0 || in.brake) && fabsf(m.speed) < CRAWL && fabsf(slope) <= HOLD_SLOPE)
			m.speed = 0;
	}
	float yawRate;
	if (t.drive == DRIVE_TRACKED)
	{
		const float want = grounded && !stalled ? in.turn * TRACK_FULL : 0;
		m.steer = in.sharp ? want : Approach(want, m.steer, (want == 0 || want * m.steer < 0 ? 1.5f : 1.0f) * TRACK_FULL / TRACK_BUILD * dt);
		yawRate = grounded ? m.steer / TRACK_FULL * t.turnRate * (off ? TRACK_TURN : 1) * (1 - 0.45f * share) : 0;
		if (off && grounded) // the track that is left pushes it round to the bare side (backing, the other way)
			yawRate += (off == TRACK_LEFT ? 1 : -1) * TRACK_PULL * Clamp(m.speed / top, -1, 1);
	}
	else
	{
		const float wheelbase = t.frontDist + t.rearDist > 1 ? t.frontDist + t.rearDist : 1;
		yawRate = grounded ? m.speed * tanf(m.steer * RAD) / wheelbase / RAD : 0;
	}
	m.yawRate = yawRate;
	return yawRate * dt;
}

// ---- the ground --------------------------------------------------------------------------------------------------------------------

// The four ground points, in the hull's frame: 0 front left, 1 front right, 2 rear left, 3 rear right.
inline void GroundPoints(const Type& t, float along[4], float across[4])
{
	along[0] = along[1] = t.frontDist;
	along[2] = along[3] = -t.rearDist;
	across[0] = across[2] = t.track / 2; // left is + y
	across[1] = across[3] = -t.track / 2;
}

// The floor under the middle and the hull's pitch (nose up) and roll (left side up) from the ground under the four points; `pitch`
// and `roll` are kept unless all four stand on ground. Returns how many stand on it (0: `z` is left as it was).
inline int Floor(const Type& t, const float ground[4], const bool touching[4], float& z, float& pitch, float& roll)
{
	int n = 0;
	float sum = 0;
	for (int i = 0; i < 4; i++)
		if (touching[i])
			n++, sum += ground[i];
	if (n == 0)
		return 0;
	z = sum / n;
	if (n == 4)
	{
		const float wheelbase = t.frontDist + t.rearDist > 1 ? t.frontDist + t.rearDist : 1;
		const float track = t.track > 1 ? t.track : 1;
		pitch = atan2f((ground[0] + ground[1]) / 2 - (ground[2] + ground[3]) / 2, wheelbase) / RAD;
		roll = atan2f((ground[0] + ground[2]) / 2 - (ground[1] + ground[3]) / 2, track) / RAD;
	}
	return n;
}

// One step of the height: on the floor when it is under the hull (up a rise at once: the bumper rays keep it to maxStep), falling
// under gravity when the floor is below. Returns how hard it landed (units a second down), 0 when it did not land this step.
inline float FallStep(float& z, float& fall, bool hasFloor, float floor, float dt)
{
	if (!(dt > 0))
	{
		if (hasFloor)
			z = floor, fall = 0;
		return 0;
	}
	if (hasFloor && z <= floor + 0.5f)
	{
		z = floor;
		fall = 0;
		return 0;
	}
	fall -= GRAVITY * dt;
	const float next = z + fall * dt;
	if (hasFloor && next <= floor)
	{
		const float hit = -fall;
		z = floor;
		fall = 0;
		return hit;
	}
	z = next;
	return 0;
}

// ---- heat, ammunition, stalls, weapon groups (8.9.2, 8.9.4 to 8.9.6) ------------------------------------------------------------

const float HEAT_MAX = 100.0f;    // at it the vehicle overheats (8.9.5)
const float HEAT_RESTART = 40.0f; // and restarts with this much

struct Heat
{
	float heat = 0;
	bool over = false;  // overheated: no seat fires, it cannot move
	float until = 0;    // till when
};

// A shot's heat (8.9.5). True when it overheated the vehicle just now: for `time` seconds from `now` nothing fires and it cannot move.
inline bool HeatShot(Heat& h, float amount, float now, float time)
{
	if (h.over || !(amount > 0))
		return false;
	h.heat += amount;
	if (h.heat < HEAT_MAX)
		return false;
	h.heat = HEAT_MAX;
	h.over = true;
	h.until = now + (time > 0 ? time : 0);
	return true;
}

// The heat over dt seconds: full throttle adds `throttle` a second, the vehicle sheds `out` a second (8.9.2, 8.9.5). Overheated it waits
// out its time and restarts with HEAT_RESTART; a throttle that brings it to HEAT_MAX overheats it for `time` seconds. Returns 1 when it
// overheated, -1 when it came back, else 0.
inline int HeatTick(Heat& h, float out, float throttle, float now, float dt, float time)
{
	if (h.over)
	{
		if (now < h.until)
			return 0;
		h.over = false;
		h.heat = HEAT_RESTART;
		return -1;
	}
	if (!(dt > 0))
		return 0;
	h.heat = Clamp(h.heat + (throttle - out) * dt, 0, HEAT_MAX);
	if (h.heat >= HEAT_MAX && throttle > 0)
	{
		h.over = true;
		h.until = now + (time > 0 ? time : 0);
		return 1;
	}
	return 0;
}

// Seconds of fire from cold until it overheats, firing `perSecond` heat a second against `out` (8.9.5's sums); -1 never.
inline float SecondsToOverheat(float perSecond, float out) { return perSecond > out ? HEAT_MAX / (perSecond - out) : -1; }

// A rearm (8.9.4): `share` of a full load added, at least a round, never past the full. A full one stays as it is.
inline int Rearm(int have, int full, float share)
{
	if (have >= full || !(share > 0))
		return have < full ? have : full;
	const int add = (int)ceilf(full * Clamp(share, 0, 1));
	const int now = have + (add > 0 ? add : 1);
	return now < full ? now : full;
}

// The chance a hit stalls the engine (8.9.2): one that got through the REAR armour into the hull has the engine's chance; one into the
// hull of a vehicle under a third of its health, the badly damaged one's (`damaged`), whichever facing. 0 when the hull took nothing.
inline float StallChance(int facing, float hullTaken, float hullShare, float engine, float damaged)
{
	if (!(hullTaken > 0))
		return 0;
	float c = facing == FACE_REAR ? engine : 0;
	if (hullShare < 1.0f / 3.0f)
		c = Max(c, damaged);
	return Clamp(c, 0, 1);
}

// The chance one turn of the starter brings a stalled engine back: the base chance, less on a hull that is badly hurt (half of it at
// nothing left, one and a half times at a whole hull), between 0.1 and 0.95.
inline float RestartChance(float base, float hullShare) { return Clamp(base * (0.5f + Clamp(hullShare, 0, 1)), 0.1f, 0.95f); }

// A seat's weapon groups (8.9.6): group 1 is its first weapon, group 2 its second. The mode says what attack fires: 1 group 1 (attack2
// group 2), 2 group 2 (attack2 group 1), 3 both (attack2 group 2). Out: whether each of its two weapons fires now.
enum
{
	GROUP_FIRST = 1,
	GROUP_SECOND = 2,
	GROUP_BOTH = 3
};
inline void GroupFire(int mode, bool attack, bool attack2, bool& fire0, bool& fire1)
{
	if (mode == GROUP_SECOND)
	{
		fire0 = attack2;
		fire1 = attack;
	}
	else if (mode == GROUP_BOTH)
	{
		fire0 = attack;
		fire1 = attack || attack2;
	}
	else
	{
		fire0 = attack;
		fire1 = attack2;
	}
}
// The next mode (F in a seat): 1, 2, both, round; a seat with one weapon has group 1 alone.
inline int NextGroup(int mode, bool two) { return two ? (mode >= GROUP_BOTH || mode < GROUP_FIRST ? GROUP_FIRST : mode + 1) : GROUP_FIRST; }

// ---- the crew's HUD --------------------------------------------------------------------------------------------------------------

enum
{
	VHUD_TURRET = 1,
	VHUD_OVERHEAT = 2,
	VHUD_DEPLOYED = 4,
	VHUD_STALLED = 8,
	VHUD_HEATWARN = 16 // at or over st_veh_heat_warn: the bar flashes, the crew hears the warning (8.9.5)
};
const float VHUD_GAP = 0.2f; // seconds between two H9VehHud messages to one of the crew

// A weapon's readiness for the HUD: 255 ready, else how far its next shot has come (0..254).
inline int Readiness(float now, float next, float interval)
{
	if (next <= now || !(interval > 0))
		return 255;
	const float done = 1 - (next - now) / interval;
	return (int)(Clamp(done, 0, 1) * 254.0f);
}

} // namespace h9veh
