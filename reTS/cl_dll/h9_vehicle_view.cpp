// ---- H9 Strategy: the client's half of the ground vehicles ---------------------------------------------------------------------------
// h9_vehicle_view.h is the outline. The server (dlls/h9_vehicle.cpp) sends H9Veh when this player takes a seat, changes seat or leaves,
// and H9VehHud to the crew while something on it changes; dlls/h9_vehicle_calc.h (shared, tested by dlls/tests/vehicle_test.cpp) has the
// type table, the seat's eye and the frames. The view comes from the vehicle's entity as the engine draws it this frame, with the
// player's own view angles: the mouse turns the view at once, and the turret follows on the server at its traverse rate.
// WHERE A VEHICLE IS DRAWN (PoseOf, docs/STRATEGY.txt 8.10.3): the local driver's own where his client predicts it (h9_vehicle_pred.cpp:
// his keys move it at once); anyone else's a little behind its packets, between two of them, so that it moves evenly (a vehicle moves
// when its driver's commands reach the server, not at an even beat, and the engine draws such an entity where the last packet had it).
// The view, the model, the exhaust and the dust all use that one pose. The turret, for the seat that lays it, turns on his screen at
// once by the server's own rule (h9_vehicle_move.h TurretFollow) and is drawn from that, finer than a controller's byte
// (H9Veh_Controller, from the studio renderer); so are the driver's steered wheels.

#include "hud.h"
#include "h9_vidinit.h" // H9: a new size of the window is no new map
#include "cl_util.h"
#include "const.h"
#include "entity_state.h"
#include "cl_entity.h"
#include "com_model.h"
#include "triangleapi.h"
#include "event_api.h"
#include "r_efx.h"
#include "pm_defs.h"
#include "pm_shared.h" // OBS_IN_EYE
#include "ref_params.h"
#include "usercmd.h"
#include "keydefs.h"
#include "parsemsg.h"
#include "h9_vehicle_calc.h"
#include "h9_vehicle_move.h"
#include "h9_vehicle_view.h"
#include "h9_vehicle_pred.h"
#include "h9_cmdui_engine.h"
#include "h9_sthud.h"      // H9StHud_On: Strategy's look
#include "h9_vehhud_v2.h"
#include "h9_parachute_view.h"
#include "h9_vehcrew.h" // the people in the seats (cl_h9_veh_crew)
#include "h9_stplates.h"
#include "h9_vehdust.h" // the dust and spray behind the wheels (cl_h9_veh_dust)
#include "h9_helifx.h"   // a helicopter's smoke, fire and voices (cl_h9_veh_fx, cl_h9_heli_sounds)
#include "h9_vehflash.h" // the fire at the muzzles of their guns (cl_h9_veh_flash)
#include "h9_vehchase_calc.h" // where the camera behind a vehicle stands
#include "h9_vehlook_calc.h" // how the view goes with the vehicle
#include "h9_vehdes.h" // H9VehDes_LookType: whose model a look is
#include "h9_commander_view.h" // H9Commander_Hurt: the command seat's red edge when the truck is hit
#include "h9_racefx_calc.h" // the rally cars' mark segments, their ring and their fade (racefx::PlaceSegment), used for the tracks and tyres
#include "h9_heli_pred.h" // the helicopter's camera cvar (client.dll item 220)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern "C" int CL_IsThirdPerson(); // in_camera.cpp
static int TowerSeat(); // at an MG Tower's gun, below
static bool s_bTowerBehind; // ... and he looks from the camera behind it (R; each gun he takes begins with its sight)
static bool TowerThere(float* at);

namespace
{
using namespace h9veh;

const float CHASE_MAN = 42.0f;       // a man in a hatch stands so far out of the hull
const float CHASE_BACK = 1.6f;       // and its distance, in hull lengths
const int FX_MAX = 48;               // vehicles in view at once that get exhaust and dust
const float EXHAUST_GAP = 0.22f;     // seconds between two puffs of one exhaust

cvar_t* s_cvChase;
cvar_t* s_cvChaseDrive;
cvar_t* s_cvFollow;
cvar_t* s_cvSens;
cvar_t* s_cvHud;
cvar_t* s_cvFx;
cvar_t* s_cvLerp;
cvar_t* s_cvDebug;
bool s_bInited;

struct Seated
{
	int seat = -1; // -1: in no seat
	int ent = 0;
	int type = 0;
	int side = 0;
	float hullMax = 1;
	float armourMax[FACE_COUNT] = {};
	// H9VehHud
	unsigned occupied = 0;
	float hull = 0;
	float armour[FACE_COUNT] = {};
	int ready[2] = {0, 0};
	float reload[2] = {0, 0}; // seconds between two shots of each
	int flags = 0;
	int speed = 0;
	float aim[3] = {0, 0, 0};
	// the artillery's (8.4): its deploy (255 none of that kind) and how far along (255 done), the gunner's target (255 his aim) and its
	// mark's kind, the marks there are, the range, why it cannot fire, the flight in tenths, the splash's radius
	int dep = 255, depShare = 255, target = 255, targetKind = 0, marks = 0, range = 0, why = 0, flight = 0, splash = 0;
	// heat, ammunition, weapon groups (8.9.4 to 8.9.6): his two weapons' rounds (-1 none, 32767 endless), the heat, his group mode
	int ammo[2] = {-1, -1}, heat = 0, group = 1;
	bool twoGroups = false;
	int decoys = 255, decoysMost = 0;    // smoke (a helicopter: flares) left and carried, 255 none
	int hurt = 0, hurtYaw = 0;           // the last hit on it: its number (0 none yet) and where it came from, 256ths of the circle, the world's
	float hurtAt = -100;                 // when it was told
	int threat = 0, threatShare = 0;     // 1 a lock is coming on, 2 a missile is on its way; the lock's share, 255 done
	float nextWarn = 0; // the heat warning's next tone
	float nextThreat = 0; // an anti-air lock's next beep
	float lastTotal = 0; // the truck's hull and armour at the last H9VehHud (the command seat's red edge)
	bool hasHud = false;
};
Seated s_s;
Type s_own;          // his vehicle's type with its design's weapons in their slots (MountWeapons), as the server has it
bool s_bOwn = false;
const Type& HisType() { return s_bOwn ? s_own : TypeOf(s_s.type); }

// He sits in the command truck's command seat (ROLE_HQ, STRATEGY.txt 15.7): the commander's own top-down view is his camera, keys and
// screen, so nothing of a seat's is done here for him (no seat's eye, HUD, seat keys or held movement); only the truck's damage is told
// to the view, as its red edge.
bool InHq()
{
	return s_s.seat >= 0 && s_s.type > TYPE_NONE && s_s.type < TYPE_COUNT && TypeOf(s_s.type).seats[s_s.seat].role == ROLE_HQ;
}
int s_iSmoke;
bool s_bSprites;

struct FxState
{
	int ent;
	float nextExhaust;
	bool hasPipe;        // where its model has the exhausts (H9Veh_NoteDrawn), in the vehicle's own space
	V3 pipe[2];
	H9VehWheel wheel[2]; // the dust behind the rear left and right (h9_vehdust.h)
	bool backwards;      // it reverses
	float lastSeen;
	Track track; // its places as the packets brought them
	racefx::WheelTrail trail[2]; // its marks in the making: the left and right rear wheels, or the tracks' rear ends
	int segs[2];                  // segments laid by each (a track's links alternate dark and light)
};
FxState s_fx[FX_MAX];

// ---- the track and tyre marks (cl_h9_veh_marks): dark ribbons on the ground behind every vehicle in view, faded over
// cl_h9_veh_marks_life seconds, all the vehicles' together in one ring (the oldest goes first): no server cost, one trace a segment
const int MARKS_MAX = 2400;            // segments in all
const float MARKS_FADE = 6.0f;         // the last seconds of a mark, in which it goes
const float MARKS_DRAWDIST = 4500.0f;
racefx::Ring<racefx::Seg, MARKS_MAX> s_vmarks;
cvar_t* s_cvMarks;
cvar_t* s_cvMarksLife;
HSPRITE s_hMark = 0;          // sprites/ombra.spr: a soft black blob, its middle row a ribbon with soft sides
struct model_s* s_pMark = nullptr;
float s_flMarkRetry = 0;

// The ground under a point for a mark: within 14 units below it and not a wall (in the air, over a ledge: no mark).
struct MarkGround : racefx::Ground
{
	bool Down(const racefx::V3& from, racefx::V3& hit, racefx::V3& normal) override
	{
		float a[3] = {from.x, from.y, from.z + 24}, b[3] = {from.x, from.y, from.z - 40};
		pmtrace_t tr;
		gEngfuncs.pEventAPI->EV_SetTraceHull(2);
		gEngfuncs.pEventAPI->EV_PlayerTrace(a, b, PM_WORLD_ONLY, -1, &tr);
		if (tr.fraction >= 1.0f || tr.allsolid || tr.startsolid || from.z - tr.endpos[2] > 14 || tr.plane.normal[2] < 0.5f)
			return false;
		hit = racefx::V3(tr.endpos[0], tr.endpos[1], tr.endpos[2]);
		normal = racefx::V3(tr.plane.normal[0], tr.plane.normal[1], tr.plane.normal[2]);
		return true;
	}
};

// the turret as the seat that lays it sees it, and what the studio renderer draws in place of the entity's controllers this frame
Turret s_tuShown;
Turret s_tuSeen;           // the turret somebody else lays, eased
int s_iSeenEnt = 0;        // the vehicle that is of (0: none)
Turret s_swShown;          // the gun of his own seat that turns, as it stands
Turret s_tuSight, s_swSight; // either as it lies in his own picture: its ring round his crosshair (SightOf)
int s_iSwEnt = 0, s_iSwSeat = 0;
int s_iTuEnt = 0;          // the vehicle s_tuShown is of (0: none yet)
float s_flTuTime = -1;     // the frame it was last stepped in
bool s_bLaying = false;    // he lays the turret now
float s_aimShown[3] = {0, 0, 0};
bool s_bAimShown = false;  // he has a gun that turns: s_aimShown is where it points
bool s_bAtLimit = false;   // what he looks at is past where that gun can go
float s_flOver = 0;        // the camera behind the vehicle: how far its line runs over ChaseMiddle
bool s_bCtl[4] = {false, false, false, false};
float s_flCtl[4] = {0, 0, 0, 0};
float s_flCtlTime = -1;
float s_flShownSpeed = 0;
float s_flViewYaw = 0;     // where he looks this frame
bool s_bPredicted = false; // his own vehicle is drawn where his client predicts it

float Value(cvar_t* cv, float fallback) { return cv ? cv->value : fallback; }

h9chase::State s_chase;
h9look::State s_look;

// He sits at the wheel or rides: his camera is cl_h9_veh_chase_drive (behind the vehicle unless he changed it), a gun's is cl_h9_veh_chase.
bool Rides(const Type& t)
{
	const int role = s_s.seat >= 0 && s_s.seat < t.nSeats ? t.seats[s_s.seat].role : ROLE_PASSENGER;
	return role == ROLE_DRIVER || role == ROLE_PASSENGER;
}

// The camera as he set it for the seat he is in (a helicopter: cl_h9_heli_chase).
bool ChaseSet(const Type& t)
{
	return t.drive == DRIVE_AIR ? H9HeliPred_Chase() : (Rides(t) ? Value(s_cvChaseDrive, 1) : Value(s_cvChase, 0)) != 0;
}

// Whether the own view is from behind the vehicle now: as he set it, and there is room.
bool ChaseOn(const Type& t)
{
	return ChaseSet(t) && !(s_chase.vehicle == s_s.ent && s_chase.seat);
}

void Out()
{
	s_s = Seated();
	s_look = h9look::State();
	s_iTuEnt = s_iSeenEnt = s_iSwEnt = 0;
	s_bLaying = s_bPredicted = false;
	for (bool& on : s_bCtl)
		on = false;
	H9VehPred_Seat(0, 0, false);
}

int MsgVeh(const char* pszName, int iSize, void* pbuf)
{
	BEGIN_READ(pbuf, iSize);
	const int seat = READ_BYTE();
	const int ent = READ_SHORT();
	const int type = READ_BYTE();
	const int side = READ_BYTE();
	const float hullMax = (float)READ_SHORT();
	float armour[FACE_COUNT];
	for (float& a : armour)
		a = (float)READ_SHORT();
	int mounts[MOUNT_SLOTS];
	bool design = false;
	for (int& w : mounts)
	{
		w = READ_BYTE();
		design = design || w != MOUNT_OWN;
	}
	if (seat == 255 || type <= TYPE_NONE || type >= TYPE_COUNT || seat >= TypeOf(type).nSeats)
	{
		Out();
		return 1;
	}
	const bool same = s_s.seat >= 0 && s_s.ent == ent;
	s_s.seat = seat;
	s_s.ent = ent;
	s_s.type = type;
	s_bOwn = design && MountWeapons(s_own, type, mounts);
	s_s.side = side;
	s_s.hullMax = hullMax > 0 ? hullMax : 1;
	for (int i = 0; i < FACE_COUNT; i++)
		s_s.armourMax[i] = armour[i] > 0 ? armour[i] : 0;
	if (!same)
	{
		s_s.hasHud = false;
		s_iTuEnt = s_iSeenEnt = s_iSwEnt = 0;
		s_look = h9look::State();
	}
	H9VehPred_Seat(ent, type, seat == DriverSeat(TypeOf(type))); // the driver's client predicts his vehicle (h9_vehicle_pred.cpp)
	return 1;
}

int MsgHud(const char* pszName, int iSize, void* pbuf)
{
	BEGIN_READ(pbuf, iSize);
	const int ent = READ_SHORT();
	if (s_s.seat < 0 || ent != s_s.ent)
		return 1;
	s_s.occupied = (unsigned)READ_BYTE();
	s_s.hull = (float)READ_SHORT();
	for (float& a : s_s.armour)
		a = (float)READ_SHORT();
	s_s.ready[0] = READ_BYTE();
	s_s.ready[1] = READ_BYTE();
	s_s.flags = READ_BYTE();
	s_s.speed = READ_SHORT();
	for (float& a : s_s.aim)
		a = (float)READ_SHORT();
	s_s.dep = READ_BYTE();
	s_s.depShare = READ_BYTE();
	s_s.target = READ_BYTE();
	s_s.targetKind = READ_BYTE();
	s_s.marks = READ_BYTE();
	s_s.range = READ_SHORT();
	s_s.why = READ_BYTE();
	s_s.flight = READ_BYTE();
	s_s.splash = READ_SHORT();
	s_s.ammo[0] = READ_SHORT();
	s_s.ammo[1] = READ_SHORT();
	s_s.heat = READ_BYTE();
	const int group = READ_BYTE();
	s_s.group = group & 0x0f;
	s_s.twoGroups = (group & 0x10) != 0;
	const bool more = iSize >= 45; // a server from before the decoys ends here
	s_s.decoys = more ? READ_BYTE() : 255;
	s_s.decoysMost = more ? READ_BYTE() : 0;
	s_s.threat = more ? READ_BYTE() : 0;
	s_s.threatShare = more ? READ_BYTE() : 0;
	for (float& r : s_s.reload)
		r = iSize >= 47 ? READ_BYTE() / 10.0f : 0.0f; // (a server from before this ends at 45)
	const int hurt = iSize >= 49 ? READ_BYTE() : 0, hurtYaw = iSize >= 49 ? READ_BYTE() : 0;
	if (hurt != s_s.hurt)
	{
		if (s_s.hasHud && hurt) // (the first word of a vehicle tells of a hit from before he sat in it)
			s_s.hurtAt = gEngfuncs.GetClientTime();
		s_s.hurt = hurt, s_s.hurtYaw = hurtYaw;
	}
	// in the command seat: a hit on the truck is a hit on him, the view's red edge (his body itself takes none in a closed seat)
	const float total = s_s.hull + s_s.armour[0] + s_s.armour[1] + s_s.armour[2] + s_s.armour[3];
	if (InHq() && s_s.hasHud && total < s_s.lastTotal - 0.5f)
		H9Commander_Hurt();
	s_s.lastTotal = total;
	s_s.hasHud = true;
	return 1;
}

void CmdCamera()
{
	if (TowerSeat())
	{
		s_bTowerBehind = !s_bTowerBehind;
		return;
	}
	if (s_s.seat >= 0 && H9HeliPred_IsAir(s_s.type))
	{
		H9HeliPred_ToggleChase(); // a helicopter keeps its own choice (cl_h9_heli_chase: from behind unless turned off)
		return;
	}
	if (s_s.seat < 0 || !s_cvChase || !s_cvChaseDrive)
		return;
	cvar_t* cv = Rides(HisType()) ? s_cvChaseDrive : s_cvChase;
	gEngfuncs.Cvar_SetValue(const_cast<char*>(cv == s_cvChase ? "cl_h9_veh_chase" : "cl_h9_veh_chase_drive"), cv->value != 0 ? 0.0f : 1.0f);
}

// The vehicle's entity when the engine has it this frame.
cl_entity_t* VehicleEntity()
{
	if (s_s.seat < 0 || s_s.ent <= 0)
		return nullptr;
	cl_entity_t* e = gEngfuncs.GetEntityByIndex(s_s.ent);
	cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	if (!e || !e->model || !me || e->curstate.messagenum != me->curstate.messagenum)
		return nullptr;
	return e;
}

// The turret's yaw and the gun's elevation from the entity's controllers (the server's SetBoneController: 0 is -180..180; 1 runs the
// gun's limits, low to high, whichever way the model writes them).
void TurretOf(const cl_entity_t* e, const Type& t, float& yaw, float& pitch)
{
	yaw = e->curstate.controller[0] / 255.0f * 360.0f - 180.0f;
	pitch = t.gunMin + e->curstate.controller[1] / 255.0f * (t.gunMax - t.gunMin);
}

// The aim of a seat's own gun that turns, as the vehicle's entity has it; his own, where he is the one in the seat, as he sees it.
Turret SwivelOn(const cl_entity_t* e, const Swivel& w)
{
	if (s_s.seat == w.seat && s_s.ent == e->index && s_iSwEnt == e->index && s_iSwSeat == w.seat)
		return ChaseOn(HisType()) ? s_swShown : s_swSight;
	return w.yawAt >= 0 ? SwivelRead(w, e->curstate.controller[w.yawAt], e->curstate.controller[w.pitchAt]) : SwivelRead(w, e->curstate.blending[0], e->curstate.blending[1]);
}

// Where a seat's eye is in the hull's frame: at a gun of his own the man goes round with it.
V3 EyeOf(const cl_entity_t* e, const Type& t, int type, int seat, float turretYaw, float gunPitch)
{
	if (const Swivel* w = SwivelOf(type, seat))
		return SwivelEye(t, *w, turretYaw, SwivelOn(e, *w));
	return SeatEye(t, seat, turretYaw, gunPitch);
}

// A vehicle's slot of s_fx (its exhaust's and dust's times, its track), the longest unseen one's when it has none yet.
FxState* SlotOf(int ent, float now)
{
	FxState* fx = nullptr;
	FxState* oldest = &s_fx[0];
	for (FxState& f : s_fx)
	{
		if (f.ent == ent)
			fx = &f;
		if (f.lastSeen < oldest->lastSeen)
			oldest = &f;
	}
	if (!fx)
	{
		fx = oldest;
		fx->ent = ent;
		fx->nextExhaust = now;
		fx->hasPipe = false;
		fx->wheel[0] = fx->wheel[1] = H9VehWheel();
		fx->backwards = false;
		fx->track.Reset();
		fx->trail[0].Break();
		fx->trail[1].Break();
		fx->segs[0] = fx->segs[1] = 0;
	}
	fx->lastSeen = now;
	return fx;
}

// Where a vehicle is drawn this frame (angles: pitch, yaw, roll, as the entity's). The local driver's own: where his client predicts
// it. Anyone else's: where it was a little while ago (the engine's own interpolation time, ex_interp, kept between 0.03 and 0.1 s),
// between the two packets round that time. `predicted` says which.
void PoseOf(cl_entity_t* e, V3& origin, float angles[3], bool* predicted = nullptr, float* steer = nullptr, float* speed = nullptr)
{
	float o[3];
	if (predicted)
		*predicted = false;
	origin = Make(e->curstate.origin[0], e->curstate.origin[1], e->curstate.origin[2]);
	const float now = gEngfuncs.GetClientTime();
	FxState* fx = SlotOf(e->index, now);
	if (e->curstate.msg_time != fx->track.Newest())
	{
		// a new packet: the entity's state is the server's again (what was drawn last frame is not in it)
		const float a[3] = {e->curstate.angles[0], e->curstate.angles[1], e->curstate.angles[2]};
		fx->track.Put(e->curstate.msg_time, origin, a);
	}
	if (s_s.seat >= 0 && e->index == s_s.ent && H9VehPred_Pose(e->index, o, angles, steer, speed))
	{
		origin = Make(o[0], o[1], o[2]);
		if (predicted)
			*predicted = true;
		return;
	}
	if (Value(s_cvLerp, 1) != 0)
	{
		const float late = Clamp(gEngfuncs.pfnGetCvarFloat("ex_interp"), 0.03f, 0.1f);
		if (fx->track.Read(now - late, origin, angles))
			return;
	}
	const Track::At& newest = fx->track.at[fx->track.head];
	origin = newest.origin;
	for (int i = 0; i < 3; i++)
		angles[i] = newest.angles[i];
}

// A line through everything solid but his own vehicle, as the server's aim trace: where it ends.
V3 TraceThings(const V3& from, const V3& to)
{
	float a[3] = {from.x, from.y, from.z}, b[3] = {to.x, to.y, to.z};
	cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	gEngfuncs.pEventAPI->EV_SetUpPlayerPrediction(0, 1);
	gEngfuncs.pEventAPI->EV_PushPMStates();
	gEngfuncs.pEventAPI->EV_SetSolidPlayers(me ? me->index - 1 : -1);
	gEngfuncs.pEventAPI->EV_SetTraceHull(2);
	int ignore = -1;
	for (int i = 1; i < 1024; i++)
	{
		physent_t* pe = gEngfuncs.pEventAPI->EV_GetPhysent(i);
		if (!pe)
			break;
		if (pe->info == s_s.ent)
		{
			ignore = i;
			break;
		}
	}
	pmtrace_t tr;
	gEngfuncs.pEventAPI->EV_PlayerTrace(a, b, PM_NORMAL, ignore, &tr);
	gEngfuncs.pEventAPI->EV_PopPMStates();
	return tr.startsolid || tr.allsolid ? from : Make(tr.endpos[0], tr.endpos[1], tr.endpos[2]);
}

// The point under his crosshair (h9_vehicle.cpp AimedAt), and where a gun that points `way` from `muzzle` hits: the mark in his sight.
V3 LookOf(const float* viewangles)
{
	const float p = viewangles[0] * RAD, y = viewangles[1] * RAD;
	return Make(cosf(p) * cosf(y), cosf(p) * sinf(y), -sinf(p));
}
V3 AimedAt(const Type& t, const V3& origin, const float angles[3], const V3& seatEye, const V3& pivot, const float* viewangles, float nearest)
{
	const bool chase = ChaseOn(t);
	const V3 look = LookOf(viewangles);
	V3 eye = seatEye;
	if (chase)
		eye = Add(ToWorld(origin, angles[0], angles[1], angles[2], ChaseMiddle(t)), Mul(ViewUp(viewangles[0], viewangles[1]), s_flOver));
	return AimPoint(eye, look, pivot, chase, nearest, 8192.0f, TraceThings);
}
void MarkAt(const V3& muzzle, const V3& way)
{
	const V3 at = TraceThings(muzzle, Add(muzzle, Mul(way, 8192.0f)));
	s_aimShown[0] = at.x, s_aimShown[1] = at.y, s_aimShown[2] = at.z;
	s_bAimShown = true;
}

// Once a frame, at a gun of his own that turns: the gun as he sees it, on what he looks at (h9_vehicle.cpp CH9Vehicle::AimSeats).
void SwivelFrame(cl_entity_t* e, const Type& t, const V3& origin, const float angles[3], float turretYaw, const float* viewangles, float dt)
{
	const Swivel* w = SwivelOf(s_s.type, s_s.seat);
	if (!w)
	{
		s_iSwEnt = 0;
		return;
	}
	if (s_iSwEnt != s_s.ent || s_iSwSeat != s_s.seat)
	{
		s_iSwEnt = 0; // (so that SwivelOn reads the entity)
		s_swShown = s_swSight = SwivelOn(e, *w);
		s_iSwEnt = s_s.ent, s_iSwSeat = s_s.seat;
	}
	const Mat rot = Rotation(angles[0], angles[1], angles[2]);
	const V3 way = ApplyInverse(rot, LookOf(viewangles));
	const V3 eye = Add(origin, Apply(rot, SwivelEye(t, *w, turretYaw, SightOf(t, *w, s_swShown, way, turretYaw))));
	const V3 pivot = Add(origin, Apply(rot, SwivelAt(t, *w, w->pivot, s_swShown, turretYaw)));
	const V3 dir = ApplyInverse(rot, Sub(AimedAt(t, origin, angles, eye, pivot, viewangles, SWIVEL_NEAR), pivot));
	const Turret want = SwivelWant(*w, t.seats[s_s.seat], dir, turretYaw);
	SwivelStep(*w, s_swShown, want, dt);
	s_swSight = SightOf(t, *w, s_swShown, way, turretYaw);
	{
		float yaw, pitch;
		DirAngles(dir, yaw, pitch);
		s_bAtLimit = fabsf(pitch - want.pitch) > 1.0f || fabsf(AngleDiff(yaw, w->face + want.yaw + (w->on == ON_TURRET ? turretYaw : 0))) > 1.0f;
	}
	if (t.seats[s_s.seat].weapon >= 0)
		MarkAt(Add(origin, Apply(rot, SwivelAt(t, *w, t.weapons[t.seats[s_s.seat].weapon].muzzle, s_swShown, turretYaw))), Apply(rot, SwivelDir(*w, s_swShown, turretYaw)));
	if (w->yawAt >= 0)
	{
		s_bCtl[w->yawAt] = s_bCtl[w->pitchAt] = true;
		const Turret& drawn = ChaseOn(t) ? s_swShown : s_swSight;
		s_flCtl[w->yawAt] = drawn.yaw;
		s_flCtl[w->pitchAt] = drawn.pitch;
	}
}

// Once a frame, in a seat: the pose his vehicle is drawn at, the turret as he sees it when he lays it (stepped toward where he looks,
// as the server steps its own), where its gun points, and what the studio renderer draws for the controllers.
void Frame(cl_entity_t* e, const float* viewangles, float frametime)
{
	const float now = gEngfuncs.GetClientTime();
	if (now == s_flTuTime)
		return; // a second pass of the same frame
	s_flTuTime = now;
	const Type& t = HisType();
	V3 origin;
	float angles[3], steer = 0, speed = 0;
	bool predicted = false;
	PoseOf(e, origin, angles, &predicted, &steer, &speed);
	s_bPredicted = predicted;
	s_bAimShown = s_bAtLimit = false;
	s_flShownSpeed = speed;
	for (bool& on : s_bCtl)
		on = false;
	s_flCtlTime = now;
	if (predicted && t.drive == DRIVE_WHEELED)
	{
		s_bCtl[2] = s_bCtl[3] = true;
		s_flCtl[2] = s_flCtl[3] = steer;
	}
	Turret server;
	TurretOf(e, t, server.yaw, server.pitch);
	s_bLaying = TurretSeat(t, s_s.occupied | (1u << s_s.seat)) == s_s.seat && !t.indirect; // the artillery's gun is laid on its arc by the server
	if (!s_bLaying)
	{
		s_iTuEnt = 0;
		// somebody else lays it: eased between the entity's steps, so that neither his view nor a gun on the turret shakes
		const float k = 1 - expf(-14.0f * Clamp(frametime, 0, 0.1f));
		if (s_iSeenEnt != s_s.ent)
			s_tuSeen = server;
		else
			s_tuSeen.yaw = Wrap180(s_tuSeen.yaw + AngleDiff(server.yaw, s_tuSeen.yaw) * k), s_tuSeen.pitch += (server.pitch - s_tuSeen.pitch) * k;
		s_iSeenEnt = s_s.ent;
		if (t.drive != DRIVE_AIR)
		{
			s_bCtl[0] = s_bCtl[1] = true;
			s_flCtl[0] = s_tuSeen.yaw;
			s_flCtl[1] = s_tuSeen.pitch;
		}
		SwivelFrame(e, t, origin, angles, s_tuSeen.yaw, viewangles, Clamp(frametime, 0, 0.1f));
		return;
	}
	s_iSeenEnt = s_iSwEnt = 0;
	if (s_iTuEnt != s_s.ent)
	{
		s_iTuEnt = s_s.ent;
		s_tuShown = server;
	}
	// the point he looks at, from his seat's eye (h9_vehicle.cpp CH9Vehicle::Aim)
	const Mat rot = Rotation(angles[0], angles[1], angles[2]);
	const V3 way = ApplyInverse(rot, LookOf(viewangles));
	s_tuSight = SightOf(t, s_s.seat, s_tuShown, way);
	const V3 eye = Add(origin, Apply(rot, SeatEye(t, s_s.seat, s_tuSight.yaw, s_tuSight.pitch)));
	const V3 pivot = Add(origin, Apply(rot, TurnYaw(t.gunPivot, t.turretPivot, s_tuShown.yaw)));
	const V3 look = AimedAt(t, origin, angles, eye, pivot, viewangles, 0);
	float wantYaw, wantPitch;
	DirAngles(ApplyInverse(rot, Sub(look, pivot)), wantYaw, wantPitch);
	TurretFollow(t, s_tuShown, server, wantYaw, wantPitch, Clamp(frametime, 0, 0.1f));
	s_bAtLimit = GunPast(t, s_tuShown.yaw, wantYaw, wantPitch);
	s_bCtl[0] = s_bCtl[1] = true;
	s_tuSight = SightOf(t, s_s.seat, s_tuShown, way);
	const Turret& drawn = ChaseOn(t) ? s_tuShown : s_tuSight;
	s_flCtl[0] = drawn.yaw;
	s_flCtl[1] = drawn.pitch;
	// where the gun points now (the HUD's mark)
	int w[2];
	if (TurretWeapons(t, w) > 0)
	{
		const V3 muzzle = Add(origin, Apply(rot, Mounted(t, ON_GUN, t.weapons[w[0]].muzzle, s_tuShown.yaw, s_tuShown.pitch)));
		MarkAt(muzzle, Apply(rot, GunDir(s_tuShown.yaw, s_tuShown.pitch)));
	}
}

// A vehicle's marks this frame (it is drawn at origin, angles): behind its two rear wheels, or its tracks' rear ends, a segment each
// time that point has gone `spacing` over the ground (a tank's link, 7: the links dark and light in turn), so a vehicle standing still
// leaves nothing and one pivoting scrubs its tracks round.
void LayMarks(FxState* fx, const Type& t, const V3& origin, const float angles[3], int bare)
{
	if (Value(s_cvMarks, 1) == 0)
		return;
	const float now = gEngfuncs.GetClientTime();
	const float life = Clamp(Value(s_cvMarksLife, 30), 2, 300);
	const bool tracked = t.drive == DRIVE_TRACKED;
	const float half = tracked ? 16.0f : (t.mass < 5 ? 6.5f : 8.5f); // a track's width, a tyre's (the buggy's narrower)
	float along[4], across[4];
	GroundPoints(t, along, across);
	MarkGround g;
	for (int k = 0; k < 2; k++)
	{
		const int i = 2 + k; // the rear left, the rear right
		if (bare & (1 << k))
			continue; // its track is off
		const V3 p = ToWorld(origin, angles[0], angles[1], angles[2], Make(along[i] + (tracked ? 14.0f : 0.0f), across[i], 0));
		racefx::MarkLook look;
		memset(&look, 0, sizeof(look));
		look.alpha = tracked ? ((fx->segs[k] & 1) ? 0.30f : 0.62f) : 0.42f;
		look.widthScale = 1;
		look.r = 52;
		look.g = 44;
		look.b = 34;
		racefx::Seg seg;
		if (racefx::PlaceSegment(fx->trail[k], racefx::V3(p.x, p.y, p.z), g, tracked ? 7.0f : 12.0f, half, 0.6f, now, life, look, seg))
		{
			s_vmarks.Push() = seg;
			fx->segs[k]++;
		}
	}
}

void LoadSprites()
{
	if (s_bSprites)
		return;
	s_bSprites = true;
	// index alpha sprites only: a puff is drawn blended (kRenderTransAlpha), and an additive sprite's black background is opaque so
	// (TS's black_smoke1.spr was a black square round every exhaust puff). mp.dll precaches st_smoke.spr (tools\strategy\smoke_sprite.py).
	s_iSmoke = gEngfuncs.pEventAPI->EV_FindModelIndex("sprites/h9/st_smoke.spr");
	if (!s_iSmoke)
		s_iSmoke = gEngfuncs.pEventAPI->EV_FindModelIndex("sprites/steam1.spr");
}

// A puff of a white index-alpha sprite, blended, in the colour given (the sprite's alpha is its shape, the colour its tint).
void Puff(const V3& at, int sprite, float scale, float alpha, float life, float rise, int r, int g, int b)
{
	if (!sprite)
		return;
	float pos[3] = {at.x, at.y, at.z};
	const float dir[3] = {gEngfuncs.pfnRandomFloat(-8, 8), gEngfuncs.pfnRandomFloat(-8, 8), rise};
	TEMPENTITY* t = gEngfuncs.pEfxAPI->R_TempSprite(pos, dir, scale, sprite, kRenderTransAlpha, kRenderFxNone, alpha, life, FTENT_FADEOUT);
	if (t)
	{
		t->entity.curstate.rendercolor.r = (unsigned char)r;
		t->entity.curstate.rendercolor.g = (unsigned char)g;
		t->entity.curstate.rendercolor.b = (unsigned char)b;
		t->entity.curstate.framerate = 10;
		t->entity.angles[2] = gEngfuncs.pfnRandomFloat(0.0f, 360.0f);
	}
}

// ---- the crew's HUD ---------------------------------------------------------------------------------------------------------------

void Bar(int x, int y, int w, int h, float share, int r, int g, int b)
{
	share = Clamp(share, 0, 1);
	FillRGBA(x, y, w, h, 0, 0, 0, 120);
	if (share > 0)
		FillRGBA(x + 1, y + 1, (int)((w - 2) * share), h - 2, r, g, b, 200);
}

void FacingColour(float share, int& r, int& g, int& b)
{
	r = share < 0.5f ? 255 : (int)(255 * (1 - share) * 2);
	g = share > 0.5f ? 220 : (int)(220 * share * 2);
	b = 40;
}

} // namespace

class CHudH9Vehicle : public CHudBase
{
public:
	// Strategy's look (h9_vehhud_v2.h): the sight and the cluster at the bottom right; the vitals stay as they are
	void DrawV2(cl_entity_t* e, const Type& t, const Seat& me, const int* w, bool armed)
	{
		cmdui::Ui& ui = H9CmdUi_Frame();
		h9vehhud::Painter p(ui);
		const float now = gEngfuncs.GetClientTime();
		const bool flash = (int)(now * 4) % 2 == 0;
		if (armed)
		{
			float scr[3], gx = 0, gy = 0;
			const bool gun = (s_bAimShown || ((s_s.flags & VHUD_TURRET) && s_s.hasHud)) && 0 == gEngfuncs.pTriAPI->WorldToScreen(s_bAimShown ? s_aimShown : s_s.aim, scr);
			if (gun)
				gx = (1.0f + scr[0]) * ScreenWidth / 2, gy = (1.0f - scr[1]) * ScreenHeight / 2;
			p.Sight(gun, gx, gy, gun && fabsf(gx - ScreenWidth / 2.0f) < 6 && fabsf(gy - ScreenHeight / 2.0f) < 6, s_bAimShown && s_bAtLimit);
		}
		static h9vehhud::Veh v;
		v = h9vehhud::Veh();
		char state[48];
		v.title = t.title;
		v.have = s_s.hasHud;
		v.hull = (int)s_s.hull, v.hullMax = s_s.hullMax > 0 ? (int)s_s.hullMax : 1;
		static const int face[FACE_COUNT] = {h9vehhud::FRONT, h9vehhud::LEFT, h9vehhud::RIGHT, h9vehhud::REAR};
		for (int i = 0; i < FACE_COUNT; i++)
			v.plate[face[i]] = (int)s_s.armour[i], v.plateMax[face[i]] = (int)s_s.armourMax[i];
		for (int k = 0; k < 2; k++)
		{
			if (w[k] < 0)
				continue;
			bool on0, on1;
			GroupFire(s_s.group, true, false, on0, on1);
			const bool onAttack = k == 0 ? on0 : on1;
			h9vehhud::Gun& g = v.gun[v.guns++];
			g.name = t.weapons[w[k]].name;
			g.ammo = s_s.ammo[k] >= 0 && s_s.ammo[k] < 32767 ? s_s.ammo[k] : -1;
			g.ready = s_s.ready[k] / 255.0f;
			g.left = s_s.reload[k] >= 1.5f ? (1.0f - g.ready) * s_s.reload[k] : 0.0f;
			g.key = s_s.twoGroups ? (onAttack ? "M1" : "M2") : (k == 0 ? "M1" : "M2");
		}
		v.heat = s_s.heat;
		v.tracks = t.drive == DRIVE_TRACKED ? e->curstate.body & 3 : 0;
		v.heatWarn = (s_s.flags & VHUD_HEATWARN) != 0, v.overheat = (s_s.flags & VHUD_OVERHEAT) != 0;
		if ((v.heatWarn || v.overheat) && s_s.hasHud && now >= s_s.nextWarn)
		{
			s_s.nextWarn = now + (v.overheat ? 0.7f : 1.2f);
			gEngfuncs.pfnPlaySoundByName("h9/vehicles/heat_warn.wav", v.overheat ? 0.55f : 0.4f);
		}
		// an anti-air lock beeps, faster as it closes; a missile on its way beeps without a break
		if (s_s.threat && s_s.hasHud && now >= s_s.nextThreat)
		{
			s_s.nextThreat = now + (s_s.threat > 1 ? 0.13f : 0.5f - 0.25f * s_s.threatShare / 255.0f);
			gEngfuncs.pfnPlaySoundByName(s_s.threat > 1 ? "buttons/blip2.wav" : "buttons/blip1.wav", s_s.threat > 1 ? 0.8f : 0.5f);
		}
		// what it is doing: a stalled engine first, then the artillery's legs, then its speed
		const int dep = s_s.dep < 4 ? s_s.dep : 0;
		const bool legs = SlowDeploy(t) && s_s.dep != 255;
		state[0] = 0;
		if (s_s.flags & VHUD_STALLED)
			snprintf(state, sizeof(state), "%s", me.role == ROLE_DRIVER ? "Engine stalled: restarting" : "Engine stalled"), v.stateKind = 3;
		else if (v.tracks)
			snprintf(state, sizeof(state), "%s", v.tracks == 3 ? "Both tracks off" : (v.tracks == 1 ? "Left track off" : "Right track off")), v.stateKind = 3;
		else if (legs && dep > 0)
		{
			static const char* const states[4] = {"", "Deploying", "Deployed", "Packing up"};
			snprintf(state, sizeof(state), "%s", states[dep]);
			v.stateKind = dep == 2 ? 1 : 2;
			v.stateShare = dep == 2 ? -1.0f : s_s.depShare / 255.0f;
		}
		else if (s_s.flags & VHUD_DEPLOYED)
			snprintf(state, sizeof(state), "Deployed"), v.stateKind = 1;
		else
			snprintf(state, sizeof(state), "%d km/h", (int)(abs(s_bPredicted ? (int)s_flShownSpeed : s_s.speed) * 0.09144f + 0.5f)); // 39.37 units a metre
		v.state = state;
		if (s_s.decoysMost > 0 && s_s.decoys <= s_s.decoysMost)
			v.flares = s_s.decoys, v.flaresMax = s_s.decoysMost, v.decoyName = t.drive == DRIVE_AIR ? "FLARES" : "SMOKE";
		v.fire = s_s.hasHud && s_s.hull > 0 && s_s.hull < s_s.hullMax * FIRE_HULL;
		v.threat = s_s.threat, v.threatShare = s_s.threat == 1 ? s_s.threatShare / 255.0f : -1.0f;
		v.seats = KeySeats(t) < 8 ? KeySeats(t) : 8;
		for (int i = 0; i < v.seats; i++)
			v.armed[i] = t.seats[i].turret || t.seats[i].weapon >= 0;
		for (int i = 0; i < v.seats; i++)
			v.seat[i] = i == s_s.seat ? h9vehhud::SEAT_MINE : (SeatTaken(s_s.occupied, i) ? h9vehhud::SEAT_TAKEN : h9vehhud::SEAT_FREE);
		// who sits with him
		static char names[8][32];
		for (int i = 0; i < v.seats; i++)
		{
			if (v.seat[i] != h9vehhud::SEAT_TAKEN)
				continue;
			const int who = H9VehCrew_Rider(s_s.ent, i);
			hud_player_info_t info;
			memset(&info, 0, sizeof(info));
			if (who > 0)
				gEngfuncs.pfnGetPlayerInfo(who, &info);
			snprintf(names[i], sizeof(names[i]), "%s", info.name && info.name[0] ? info.name : (who < 0 ? "Soldier" : ""));
			if (names[i][0])
				v.who[i] = names[i], v.job[i] = t.seats[i].name;
		}
		// where a hit came from, a second long
		const float since = now - s_s.hurtAt;
		if (since >= 0 && since < h9vehhud::HURT_TIME)
			p.Hurt(s_s.hurtYaw * (360.0f / 256.0f) - s_flViewYaw, 1.0f - since / h9vehhud::HURT_TIME);
		auto hint = [&](const char* key, const char* what) {
			if (v.hints >= 5)
				return;
			snprintf(v.hint[v.hints].key, sizeof(v.hint[0].key), "%s", key);
			v.hint[v.hints++].what = what;
		};
		if (SlowDeploy(t) && me.role != ROLE_PASSENGER)
			hint("Q", dep == 2 ? "pack up" : "deploy");
		if (t.indirect && w[0] >= 0 && s_s.dep == 2)
			hint("M2", s_s.marks ? "next mark" : "no marks");
		if (s_s.twoGroups)
			hint("F", s_s.group == GROUP_BOTH ? "both guns" : "one gun");
		if (v.flares >= 0 && me.role != ROLE_PASSENGER)
			hint("G", t.drive == DRIVE_AIR ? "flares" : "smoke");
		for (int i = 1, said = 0; i < KeySeats(t) && !said; i++)
			if (t.seats[i].role == ROLE_PASSENGER)
				hint("T", "men out/in"), said = 1;
		hint("R", "camera");
		hint("E", "out");
		p.Draw(v, flash);
		// the artillery's arc: the range and the flight, or why it cannot fire
		if (t.indirect && w[0] >= 0 && s_s.hasHud && s_s.dep == 2)
		{
			static const char* const kinds[6] = {"mark", "attack mark", "move mark", "defend mark", "order mark", "rally mark"};
			static const char* const whys[5] = {"NO TARGET", "NO TARGET", "TOO CLOSE", "OUT OF RANGE", "NO ARC REACHES IT"};
			h9vehhud::Range r;
			const bool ok = s_s.why == ARTY_OK, ready = s_s.ready[0] >= 255;
			r.kind = ok ? (ready ? 1 : 2) : 3;
			r.title = ok ? (ready ? "READY" : "LOADING") : whys[s_s.why >= 1 && s_s.why <= 4 ? s_s.why : 1];
			if (ok)
				snprintf(r.line, sizeof(r.line), "%d m   %.1f s", (int)(s_s.range / 39.37f), s_s.flight / 10.0f);
			else
				snprintf(r.line, sizeof(r.line), "%d m", (int)(s_s.range / 39.37f));
			if (s_s.target == 255)
				snprintf(r.target, sizeof(r.target), "Target: your aim");
			else
				snprintf(r.target, sizeof(r.target), "Target: %s %d", kinds[s_s.targetKind >= 1 && s_s.targetKind <= 5 ? s_s.targetKind : 0], s_s.target + 1);
			p.DrawRange(r);
		}
	}

	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool VidInit() override { return true; }
	bool Draw(float flTime) override
	{
		if (s_s.seat < 0 && g_iUser1 == 0)
			if (TowerSeat()) // at an MG Tower's gun: the same sight
			{
				float at[3], scr[3];
				const bool there = TowerThere(at), gun = !there && 0 == gEngfuncs.pTriAPI->WorldToScreen(at, scr);
				h9vehhud::Painter p(H9CmdUi_Frame());
				p.Sight(there || gun, gun ? (1.0f + scr[0]) * ScreenWidth / 2 : ScreenWidth / 2.0f, gun ? (1.0f - scr[1]) * ScreenHeight / 2 : ScreenHeight / 2.0f, there);
			}
		if (s_s.seat < 0 || Value(s_cvHud, 1) == 0 || InHq())
			return true;
		cl_entity_t* e = VehicleEntity();
		if (!e)
			return true;
		const Type& t = HisType();
		const Seat& me = t.seats[s_s.seat];
		const int W = ScreenWidth, H = ScreenHeight;
		const int line = gHUD.m_iFontHeight > 0 ? gHUD.m_iFontHeight : 14;
		int w[2];
		SeatWeapons(t, s_s.occupied | (1u << s_s.seat), s_s.seat, w);
		const bool armed = w[0] >= 0 || w[1] >= 0;

		const bool v2 = H9StHud_On();
		if (v2)
			DrawV2(e, t, me, w, armed);

		// the crosshair, and where the turret's gun points while he lays it
		if (armed && !v2)
		{
			const int cx = W / 2, cy = H / 2;
			FillRGBA(cx - 9, cy, 6, 1, 230, 230, 230, 220);
			FillRGBA(cx + 4, cy, 6, 1, 230, 230, 230, 220);
			FillRGBA(cx, cy - 9, 1, 6, 230, 230, 230, 220);
			FillRGBA(cx, cy + 4, 1, 6, 230, 230, 230, 220);
			if (s_bLaying || ((s_s.flags & VHUD_TURRET) && s_s.hasHud))
			{
				// where the gun points: as he sees the turret (stepped on his screen), else the server's last word
				float scr[3];
				if (0 == gEngfuncs.pTriAPI->WorldToScreen(s_bAimShown ? s_aimShown : s_s.aim, scr))
				{
					const int gx = (int)((1.0f + scr[0]) * W / 2), gy = (int)((1.0f - scr[1]) * H / 2);
					const bool on = abs(gx - cx) < 6 && abs(gy - cy) < 6;
					const int r = on ? 90 : 255, g = on ? 255 : 170, b = on ? 90 : 40;
					FillRGBA(gx - 7, gy - 7, 14, 2, r, g, b, 220);
					FillRGBA(gx - 7, gy + 5, 14, 2, r, g, b, 220);
					FillRGBA(gx - 7, gy - 5, 2, 10, r, g, b, 220);
					FillRGBA(gx + 5, gy - 5, 2, 10, r, g, b, 220);
				}
			}
		}

		if (t.indirect && s_s.hasHud && s_s.dep == 2 && (s_s.aim[0] != 0 || s_s.aim[1] != 0 || s_s.aim[2] != 0))
		{
			const bool ok = s_s.why == ARTY_OK;
			const int r = ok ? (s_s.ready[0] >= 255 ? 90 : 255) : 255, g = ok ? 255 : 80, b = ok ? 90 : 60;
			float scr[3], pt[3];
			for (int k = 0; k < 24; k++)
			{
				const float a = k * (2 * 3.14159265f / 24);
				pt[0] = s_s.aim[0] + cosf(a) * s_s.splash;
				pt[1] = s_s.aim[1] + sinf(a) * s_s.splash;
				pt[2] = s_s.aim[2] + 4;
				if (0 == gEngfuncs.pTriAPI->WorldToScreen(pt, scr))
					FillRGBA((int)((1.0f + scr[0]) * W / 2) - 1, (int)((1.0f - scr[1]) * H / 2) - 1, 3, 3, r, g, b, 200);
			}
			if (0 == gEngfuncs.pTriAPI->WorldToScreen(s_s.aim, scr))
			{
				const int gx = (int)((1.0f + scr[0]) * W / 2), gy = (int)((1.0f - scr[1]) * H / 2);
				FillRGBA(gx - 10, gy, 21, 2, r, g, b, 230);
				FillRGBA(gx, gy - 10, 2, 21, r, g, b, 230);
			}
		}

		if (v2)
			return true;

		// the panel: bottom left, over where TS's health would be
		const int pw = 300, x = 24;
		int y = H - 24 - line * (6 + t.nSeats / 2 + 1 + (SlowDeploy(t) ? 1 : 0) + (t.indirect ? 2 : 0) + ((s_s.flags & VHUD_STALLED) ? 1 : 0));
		FillRGBA(x - 8, y - 6, pw + 16, H - y - 12, 0, 0, 0, 90);
		char text[160];
		snprintf(text, sizeof(text), "%s - %s", t.title, me.name);
		gHUD.DrawHudString(x, y, x + pw, text, 255, 230, 160);
		y += line + 2;
		if (s_s.hasHud)
		{
			const float hullShare = s_s.hull / (s_s.hullMax > 0 ? s_s.hullMax : 1);
			int r, g, b;
			FacingColour(hullShare, r, g, b);
			snprintf(text, sizeof(text), "Hull %d / %d", (int)s_s.hull, (int)s_s.hullMax);
			gHUD.DrawHudString(x, y, x + pw, text, 230, 230, 230);
			Bar(x + 150, y + 2, 140, line - 4, hullShare, r, g, b);
			y += line + 2;
			// the armour, a facing each
			static const char* const names[FACE_COUNT] = {"F", "L", "R", "Rear"};
			int ax = x;
			for (int i = 0; i < FACE_COUNT; i++)
			{
				const float share = s_s.armourMax[i] > 0 ? s_s.armour[i] / s_s.armourMax[i] : 0;
				FacingColour(share, r, g, b);
				snprintf(text, sizeof(text), "%s %d", names[i], (int)s_s.armour[i]);
				gHUD.DrawHudString(ax, y, ax + 74, text, r, g, b);
				ax += 74;
			}
			y += line + 2;
			// the guns
			for (int k = 0; k < 2; k++)
			{
				if (w[k] < 0)
					continue;
				const bool ready = s_s.ready[k] >= 255;
				const bool empty = s_s.ammo[k] == 0;
				// which button fires it, by his group mode (8.9.6: F changes it)
				bool on0, on1;
				GroupFire(s_s.group, true, false, on0, on1);
				const bool onAttack = k == 0 ? on0 : on1;
				const char* key = s_s.twoGroups ? (onAttack ? (s_s.group == GROUP_BOTH ? "[attack: both]" : "[attack]") : "[attack2]") : (k == 0 ? "[attack]" : "[attack2]");
				if (s_s.ammo[k] >= 0 && s_s.ammo[k] < 32767)
					snprintf(text, sizeof(text), "%s %s  %d", key, t.weapons[w[k]].name, s_s.ammo[k]);
				else
					snprintf(text, sizeof(text), "%s %s", key, t.weapons[w[k]].name);
				gHUD.DrawHudString(x, y, x + pw, text, empty ? 255 : (ready ? 160 : 255), empty ? 80 : (ready ? 255 : 170), empty ? 60 : (ready ? 160 : 60));
				Bar(x + 220, y + 2, 70, line - 4, s_s.ready[k] / 255.0f, ready ? 120 : 255, ready ? 230 : 170, 60);
				y += line + 2;
			}
			// the heat (8.9.5): a bar, flashing at the warning, the overheat and a stalled engine said plainly
			{
				const float now = gEngfuncs.GetClientTime();
				const bool warn = (s_s.flags & VHUD_HEATWARN) != 0, over = (s_s.flags & VHUD_OVERHEAT) != 0, flash = (int)(now * 4) % 2 == 0;
				const int hr = s_s.heat > 60 ? 255 : 120 + s_s.heat * 2, hg = s_s.heat > 60 ? 255 - (s_s.heat - 60) * 5 : 210;
				snprintf(text, sizeof(text), over ? "OVERHEATED" : "Heat %d", s_s.heat);
				gHUD.DrawHudString(x, y, x + pw, text, over || warn ? 255 : 200, over ? 70 : (warn ? 150 : 200), over || warn ? 60 : 200);
				if (!(warn && !over && flash))
					Bar(x + 150, y + 2, 140, line - 4, s_s.heat / 100.0f, hr, hg < 0 ? 0 : hg, 50);
				y += line + 2;
				if (s_s.flags & VHUD_STALLED)
				{
					gHUD.DrawHudString(x, y, x + pw, me.role == ROLE_DRIVER ? "ENGINE STALLED - restarting" : "ENGINE STALLED", 255, flash ? 90 : 160, 60);
					y += line + 2;
				}
				// the warning tone for the crew while it runs hot, faster when it has overheated
				if ((warn || over) && now >= s_s.nextWarn)
				{
					s_s.nextWarn = now + (over ? 0.7f : 1.2f);
					gEngfuncs.pfnPlaySoundByName("h9/vehicles/heat_warn.wav", over ? 0.55f : 0.4f);
				}
			}
			if (SlowDeploy(t) && s_s.dep != 255)
			{
				// the artillery's legs: travel, going down (how far), deployed, packing up
				static const char* const states[4] = {"Travelling (Q: deploy)", "Deploying", "Deployed", "Packing up"};
				const int dep = s_s.dep < 4 ? s_s.dep : 0;
				const bool moving = dep == 1 || dep == 3;
				gHUD.DrawHudString(x, y, x + pw, states[dep], dep == 2 ? 140 : 255, dep == 2 ? 255 : 210, dep == 2 ? 140 : 90);
				if (moving)
					Bar(x + 150, y + 2, 140, line - 4, s_s.depShare / 255.0f, 255, 210, 90);
				y += line + 2;
			}
			if (t.indirect && w[0] >= 0 && s_s.dep == 2)
			{
				// the gunner's target and the arc to it (8.4): his aim or a mark; the range and the flight, or why it cannot fire
				static const char* const kinds[6] = {"", "attack mark", "move mark", "defend mark", "order mark", "rally mark"};
				if (s_s.target == 255)
					snprintf(text, sizeof(text), "Target: your aim   [attack2] %s", s_s.marks ? "next mark" : "no marks");
				else
					snprintf(text, sizeof(text), "Target: %s (slot %d)   [attack2] next", kinds[s_s.targetKind >= 1 && s_s.targetKind <= 5 ? s_s.targetKind : 0],
						s_s.target + 1);
				gHUD.DrawHudString(x, y, x + pw + 120, text, 230, 230, 230);
				y += line + 2;
				static const char* const whys[5] = {"", "No target", "Too close", "Out of range", "No arc reaches it"};
				if (s_s.why == ARTY_OK)
					snprintf(text, sizeof(text), "Range %d   flight %.1f s   %s", s_s.range, s_s.flight / 10.0f, s_s.ready[0] >= 255 ? "READY" : "loading");
				else
					snprintf(text, sizeof(text), "%s (range %d)", whys[s_s.why >= 1 && s_s.why <= 4 ? s_s.why : 1], s_s.range);
				gHUD.DrawHudString(x, y, x + pw + 120, text, s_s.why == ARTY_OK ? 160 : 255, s_s.why == ARTY_OK ? 255 : 120, s_s.why == ARTY_OK ? 160 : 90);
				y += line + 2;
			}
			if (me.role == ROLE_DRIVER)
			{
				snprintf(text, sizeof(text), "Speed %d%s", abs(s_bPredicted ? (int)s_flShownSpeed : s_s.speed), (s_s.flags & VHUD_DEPLOYED) ? "  (deployed)" : "");
				gHUD.DrawHudString(x, y, x + pw, text, 200, 200, 200);
				y += line + 2;
			}
		}
		// the seats: 1..8, his own marked, the taken ones dim
		int sx = x;
		for (int i = 0; i < KeySeats(t); i++) // the command seat is no seat to change to
		{
			const bool mine = i == s_s.seat, taken = !mine && SeatTaken(s_s.occupied, i);
			snprintf(text, sizeof(text), "%d %s", i + 1, t.seats[i].role == ROLE_PASSENGER ? "Pass." : t.seats[i].name);
			if (sx + 74 > x + pw)
			{
				sx = x;
				y += line + 1;
			}
			gHUD.DrawHudString(sx, y, sx + 74, text, mine ? 255 : (taken ? 110 : 200), mine ? 230 : (taken ? 110 : 200), mine ? 120 : (taken ? 110 : 200));
			sx += 74;
		}
		y += line + 2;
		snprintf(text, sizeof(text), "1-8 seat   use: out   R: camera%s%s", SlowDeploy(t) && me.role != ROLE_PASSENGER ? "   Q: deploy" : "",
			s_s.twoGroups ? "   F: weapon group" : "");
		gHUD.DrawHudString(x, y, x + pw + 120, text, 150, 150, 150);
		int waiting, corrections;
		float error;
		if (Value(s_cvDebug, 0) != 0 && H9VehPred_Debug(&waiting, &corrections, &error))
		{
			snprintf(text, sizeof(text), "predict: %s, %d commands ahead of the server, %d corrections, %.1f units easing",
				s_bPredicted ? "on" : "waiting", waiting, corrections, error);
			gHUD.DrawHudString(x, y - line * (8 + t.nSeats / 2), x + 700, text, 120, 255, 120);
		}
		return true;
	}
};

namespace
{
CHudH9Vehicle s_Hud;
}

// ---- watching somebody in a vehicle (H9VehSpec, dlls/h9_vehicle.cpp H9Veh_Spectate) ----
static struct
{
	int ent, type, seat;
	struct
	{
		float time, yaw, pitch;
	} aim[4]; // the newest first
	int n;
	float eye[3], angles[3], at; // the last camera, for the frames the vehicle is not in a packet
} s_spec;

static int MsgSpec(const char*, int size, void* buf)
{
	BEGIN_READ(buf, size);
	const int ent = READ_SHORT(), b = READ_BYTE(), yaw = READ_SHORT(), pitch = READ_SHORT();
	if (ent != s_spec.ent || b != (s_spec.type | s_spec.seat << 4))
		s_spec.n = 0, s_spec.at = -100.0f;
	s_spec.ent = ent, s_spec.type = b & 15, s_spec.seat = b >> 4;
	for (int i = 3; i > 0; i--)
		s_spec.aim[i] = s_spec.aim[i - 1];
	s_spec.aim[0].time = gEngfuncs.GetClientTime(), s_spec.aim[0].yaw = yaw / 90.0f, s_spec.aim[0].pitch = pitch / 90.0f;
	if (s_spec.n < 4)
		s_spec.n++;
	return 1;
}

void H9Veh_Init()
{
	if (s_bInited)
		return;
	s_bInited = true;
	s_cvChase = CVAR_CREATE("cl_h9_veh_chase", "0", FCVAR_ARCHIVE); // Strategy's vehicles, whoever has a gun: 0 the view from the seat's eye, 1 from behind the vehicle
	s_cvChaseDrive = CVAR_CREATE("cl_h9_veh_chase_drive", "1", FCVAR_ARCHIVE); // Strategy's vehicles, the driver and the passengers: 1 from behind the vehicle, 0 the seat's eye
	s_cvFollow = CVAR_CREATE("cl_h9_veh_follow", "1", FCVAR_ARCHIVE); // Strategy's vehicles: 1 the driver's and the passengers' view turns with the vehicle, 0 it stays where it looked
	s_cvSens = CVAR_CREATE("cl_h9_veh_sens", "1", FCVAR_ARCHIVE); // Strategy's vehicles: the mouse's speed at a gun, times this (0.2 to 3)
	s_cvHud = CVAR_CREATE("cl_h9_veh_hud", "1", FCVAR_ARCHIVE);     // Strategy's vehicles: 1 the crew's HUD (hull, armour, guns, seats), 0 none
	s_cvFx = CVAR_CREATE("cl_h9_veh_fx", "1", FCVAR_ARCHIVE);       // Strategy's vehicles: 1 exhaust and dust from every vehicle in view, 0 none
	H9VehDust_Init(); // cl_h9_veh_dust
	s_cvLerp = CVAR_CREATE("cl_h9_veh_lerp", "1", FCVAR_ARCHIVE);   // Strategy's vehicles: 1 another's vehicle is drawn between its packets (even), 0 where the last one had it
	s_cvDebug = CVAR_CREATE("cl_h9_veh_debug", "0", 0);             // Strategy's vehicles: 1 a line on the driver's HUD about his vehicle's prediction
	s_cvMarks = CVAR_CREATE("cl_h9_veh_marks", "1", FCVAR_ARCHIVE); // Strategy's vehicles: 1 track and tyre marks on the ground behind them, 0 none
	s_cvMarksLife = CVAR_CREATE("cl_h9_veh_marks_life", "30", FCVAR_ARCHIVE); // Strategy's vehicles: seconds a track or tyre mark lasts (2 to 300)
	H9VehPred_Init();
	H9VehCrew_Init(); // cl_h9_veh_crew
	H9Para_ViewInit(); // the parachute
	H9VehFlash_Init(); // cl_h9_veh_flash
	H9HeliFx_Init();   // cl_h9_heli_sounds
	gEngfuncs.pfnHookUserMsg("H9Veh", MsgVeh);
	gEngfuncs.pfnHookUserMsg("H9VehHud", MsgHud);
	gEngfuncs.pfnHookUserMsg("H9VehSpec", MsgSpec);
	gEngfuncs.pfnAddCommand("h9_veh_camera", CmdCamera);
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}

void H9Veh_VidInit()
{
	if (!H9VidInit_Resize()) // a new size of the window: he keeps his seat, and every crew is still known
	{
		Out();
		memset(&s_spec, 0, sizeof(s_spec));
		H9VehCrew_VidInit();
	}
	H9Para_ViewVidInit();
	H9VehFlash_VidInit();
	H9HeliFx_VidInit();
	s_bSprites = false;
	memset(s_fx, 0, sizeof(s_fx));
	s_vmarks.Clear(); // a new map: no marks, the sprite looked up again
	s_hMark = 0;
	s_pMark = nullptr;
	s_flMarkRetry = 0;
}

// The track and tyre marks (cl_h9_veh_marks): each segment a quad on the ground, dark through the soft blob sprite's middle row (a ribbon
// with soft sides), whole for most of its life and faded over its last MARKS_FADE seconds, lifted a little more the farther it is.
void H9Veh_DrawMarks()
{
	if (!s_bInited || s_vmarks.count == 0 || Value(s_cvMarks, 1) == 0)
		return;
	const float now = gEngfuncs.GetClientTime();
	if (!s_pMark)
	{
		if (now < s_flMarkRetry)
			return;
		if (!s_hMark)
			s_hMark = SPR_Load("sprites/ombra.spr");
		s_pMark = s_hMark ? (struct model_s*)gEngfuncs.GetSpritePointer(s_hMark) : nullptr;
		if (!s_pMark)
		{
			s_flMarkRetry = now + 5.0f;
			return;
		}
	}
	triangleapi_t* tri = gEngfuncs.pTriAPI;
	if (!tri->SpriteTexture(s_pMark, 0))
		return;
	cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	const racefx::V3 eye = me ? racefx::V3(me->origin[0], me->origin[1], me->origin[2]) : racefx::V3();
	tri->RenderMode(kRenderTransTexture); // alpha-blended: a dark mark
	tri->CullFace(TRI_NONE);
	tri->Begin(TRI_QUADS);
	for (int i = 0; i < s_vmarks.count; i++)
	{
		const racefx::Seg& sg = s_vmarks.At(i);
		const float a = sg.alpha * racefx::FadeFactor(now - sg.born, sg.life, MARKS_FADE);
		if (a < 0.01f)
			continue;
		const racefx::V3 mid = (sg.c[0] + sg.c[2]) * 0.5f, d = mid - eye;
		const float d2 = d.Dot(d);
		if (d2 > MARKS_DRAWDIST * MARKS_DRAWDIST)
			continue;
		const racefx::V3 lift = sg.n * (0.0006f * sqrtf(d2)); // the depth buffer tells it from the ground less well far off
		tri->Color4f(sg.r / 255.0f, sg.g / 255.0f, sg.b / 255.0f, a);
		const float u[4] = {0, 0, 1, 1};
		for (int c = 0; c < 4; c++)
		{
			const racefx::V3 v = sg.c[c] + lift;
			tri->TexCoord2f(u[c], 0.5f);
			tri->Vertex3f(v.x, v.y, v.z);
		}
	}
	tri->End();
	tri->RenderMode(kRenderNormal);
}

bool H9Veh_SeatTitle(char* out, int cap)
{
	if (!H9Veh_InSeat() || s_s.type <= TYPE_NONE || s_s.type >= TYPE_COUNT)
		return false;
	const Type& t = HisType();
	snprintf(out, cap, "%s / %s", t.seats[s_s.seat].name, t.title);
	return true;
}

// ---- an MG Tower's gun or an Anti-Tank Gun's (dlls/h9_towerman.cpp) with him at it: it turns with his mouse on his own screen, and he looks
// through the tower's ring sight, or from the lens of the gun's sight, before its shield
static struct
{
	int ent;
	float yaw, pitch, at; // where he points it (world yaw, + up), when it was worked out
	V3 eye;               // where his crosshair's line begins: at the ring sight, or over the man when he looks from behind
	float over;           // how far over
} s_tower;

// He is at a tower's gun now (its entity, 0 none).
static int TowerSeat()
{
	return s_tower.ent > 0 && fabsf(gEngfuncs.GetClientTime() - s_tower.at) < 0.25f ? s_tower.ent : 0;
}

// The camera at a tower's gun is the gun's own, whatever the player's was (bare hands: from behind): 0 the sight, 1 from behind; -1 he is at none.
int H9Veh_TowerView()
{
	const cl_entity_t* me = s_bInited ? gEngfuncs.GetLocalPlayer() : nullptr;
	return me && g_iUser1 == 0 && H9VehCrew_AtTower(me->index) != 0 ? (s_bTowerBehind ? 1 : 0) : -1;
}

static void TowerCamera(struct ref_params_s* pparams)
{
	s_tower.ent = 0;
	const cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	const int ent = me ? H9VehCrew_AtTower(me->index) : 0;
	const cl_entity_t* e = ent > 0 ? gEngfuncs.GetEntityByIndex(ent) : nullptr;
	const TowerGun* gun = e && e->model ? TowerGunOfModel(e->model->name) : nullptr;
	if (!gun || g_iUser1 != 0)
	{
		if (fabsf(gEngfuncs.GetClientTime() - s_tower.at) > 1.0f)
			s_bTowerBehind = false;
		return;
	}
	s_tower.ent = ent;
	s_tower.at = gEngfuncs.GetClientTime();
	s_tower.yaw = pparams->cl_viewangles[1];
	s_tower.pitch = Clamp(-pparams->cl_viewangles[0], gun->down, gun->up);
	float ahead, left, up;
	TowerEye(*gun, s_tower.pitch, ahead, left, up);
	const float r = s_tower.yaw * RAD;
	s_tower.eye = Make(e->origin[0] + cosf(r) * ahead - sinf(r) * left, e->origin[1] + sinf(r) * ahead + cosf(r) * left, e->origin[2] + up);
	V3 from = s_tower.eye;
	s_tower.over = 0;
	if (s_bTowerBehind)
	{
		// raised over his head and back along the look, short of a ceiling and a wall
		auto free = [](const V3& a, const V3& way, float far_) {
			pmtrace_t tr;
			float p[3] = {a.x, a.y, a.z}, q[3] = {a.x + way.x * far_, a.y + way.y * far_, a.z + way.z * far_};
			gEngfuncs.pEventAPI->EV_SetTraceHull(2);
			gEngfuncs.pEventAPI->EV_PlayerTrace(p, q, PM_WORLD_ONLY, -1, &tr);
			return tr.startsolid ? 0.0f : Max(tr.fraction * far_ - (tr.fraction < 1 ? 4.0f : 0.0f), 0);
		};
		const V3 over = ViewUp(pparams->cl_viewangles[0], pparams->cl_viewangles[1]);
		s_tower.over = free(s_tower.eye, over, TOWER_OVER);
		s_tower.eye = Add(s_tower.eye, Mul(over, s_tower.over));
		const V3 back = Mul(LookOf(pparams->cl_viewangles), -1);
		from = Add(s_tower.eye, Mul(back, free(s_tower.eye, back, TOWER_BACK + (gun->eye[0] > 0 ? gun->eye[0] + 13.5f : 0))));
	}
	pparams->vieworg[0] = from.x, pparams->vieworg[1] = from.y, pparams->vieworg[2] = from.z;
	for (int i = 0; i < 3; i++)
		pparams->viewangles[i] = pparams->cl_viewangles[i];
	gEngfuncs.V_ApplyShake(pparams->vieworg, pparams->viewangles, 1.0f);
}

// Whether the server's gun is where he points it (it turns at a speed of its own, in steps of a degree and a half); if not, a point on its line.
static bool TowerThere(float* at)
{
	const cl_entity_t* e = gEngfuncs.GetEntityByIndex(s_tower.ent);
	if (!e)
		return true;
	const float yaw = e->curstate.angles[1] + e->curstate.controller[0] * 360.0f / 255.0f, pitch = e->curstate.controller[1] * 120.0f / 255.0f - 60.0f;
	const float c = cosf(pitch * RAD) * 4000;
	at[0] = s_tower.eye.x + cosf(yaw * RAD) * c, at[1] = s_tower.eye.y + sinf(yaw * RAD) * c, at[2] = s_tower.eye.z + sinf(pitch * RAD) * 4000;
	return fabsf(AngleDiff(yaw, s_tower.yaw)) < TOWER_NEAR && fabsf(pitch - s_tower.pitch) < TOWER_NEAR;
}

bool H9Veh_InSeat()
{
	return s_bInited && s_s.seat >= 0 && !InHq();
}

int H9Veh_SeatNow()
{
	return H9Veh_InSeat() ? s_s.ent * 32 + s_s.seat : -1;
}

// Behind a vehicle along the view `look`, out of walls and out of the vehicle (h9_vehchase_calc.h); false: no room, look from the seat.
static bool ChaseEye(const Type& t, int ent, const V3& origin, const float angles[3], const float* look, V3& eye)
{
	const V3 local = ChaseMiddle(t);
	const V3 centre = ToWorld(origin, angles[0], angles[1], angles[2], local);
	const Mat turn = Rotation(angles[0], angles[1], angles[2]);
	const h9chase::Box box = {{t.length * 0.5f, t.width * 0.5f}, 0, t.height + (t.drive == DRIVE_AIR ? 0.0f : CHASE_MAN)};
	const float c[3] = {local.x, local.y, fminf(local.z, box.high)};
	// the buildings and wrecks round it, which are no part of the map: their boxes
	float solid[24][2][3];
	int solids = 0;
	const float reach = t.length * CHASE_BACK + 40.0f;
	gEngfuncs.pEventAPI->EV_SetUpPlayerPrediction(0, 1);
	gEngfuncs.pEventAPI->EV_PushPMStates();
	gEngfuncs.pEventAPI->EV_SetSolidPlayers(-1);
	for (int i = 1; i < 1024 && solids < 24; i++)
	{
		const physent_t* pe = gEngfuncs.pEventAPI->EV_GetPhysent(i);
		if (!pe)
			break;
		if (pe->info == ent || pe->solid == SOLID_NOT || 0 != strncmp(pe->name, "models/h9/strategy/st_", 22))
			continue;
		bool vehicle = false;
		for (int k = TYPE_NONE + 1; k < TYPE_COUNT && !vehicle; k++)
			vehicle = HasRow(k) && 0 == strcmp(pe->name, TypeOf(k).model);
		if (vehicle) // one that drives by would make the camera jump
			continue;
		bool in = true, far_ = false;
		const float at[3] = {centre.x, centre.y, centre.z};
		for (int k = 0; k < 3; k++)
		{
			solid[solids][0][k] = pe->origin[k] + pe->mins[k] - 8.0f;
			solid[solids][1][k] = pe->origin[k] + pe->maxs[k] + 8.0f;
			in = in && at[k] > solid[solids][0][k] && at[k] < solid[solids][1][k];
			far_ = far_ || at[k] < solid[solids][0][k] - reach || at[k] > solid[solids][1][k] + reach;
		}
		if (!in && !far_)
			solids++;
	}
	gEngfuncs.pEventAPI->EV_PopPMStates();
	gEngfuncs.pEventAPI->EV_SetTraceHull(2);
	float way[3], at;
	if (!h9chase::Step(
			s_chase, ent, gEngfuncs.GetClientTime(), look[0], look[1], t.length * CHASE_BACK,
			[&](const float* w, float far_) {
				pmtrace_t tr;
				float a[3] = {centre.x, centre.y, centre.z}, b[3] = {centre.x + w[0] * far_, centre.y + w[1] * far_, centre.z + w[2] * far_};
				gEngfuncs.pEventAPI->EV_PlayerTrace(a, b, PM_WORLD_ONLY, -1, &tr);
				float free = tr.startsolid ? 0.0f : tr.fraction * far_;
				for (int i = 0; i < solids; i++)
					free = h9chase::RayBox(a, w, solid[i][0], solid[i][1], free);
				return free;
			},
			[&](const float* w) {
				const V3 d = ApplyInverse(turn, Make(w[0], w[1], w[2]));
				const float l[3] = {d.x, d.y, d.z};
				return h9chase::Exit(box, c, l);
			},
			way, at))
		return false;
	eye = Make(centre.x + way[0] * at, centre.y + way[1] * at, centre.z + way[2] * at);
	return true;
}

float H9Veh_MouseScale()
{
	if (!H9Veh_InSeat() || s_s.type <= TYPE_NONE || s_s.type >= TYPE_COUNT)
		return 1.0f;
	int w[2];
	SeatWeapons(HisType(), s_s.occupied | (1u << s_s.seat), s_s.seat, w);
	return (w[0] >= 0 || w[1] >= 0) && HisType().drive != DRIVE_AIR ? Clamp(Value(s_cvSens, 1), 0.2f, 3.0f) : 1.0f;
}

// Which line his crosshair is on, for the server's gun: goes with every command of his (AimToCmd).
void H9Veh_AimToCmd(struct usercmd_s* cmd)
{
	if (cmd && H9Veh_InSeat() && s_s.type > TYPE_NONE && s_s.type < TYPE_COUNT)
		cmd->impact_position[2] = ChaseOn(HisType()) ? AimToCmd(s_flOver) : 0.0f;
	else if (cmd && TowerSeat() && s_bTowerBehind)
		cmd->impact_position[2] = AimToCmd(s_tower.over);
}

// Where the watched man looks, a little while ago, so that it lies between two messages.
static void SpecAim(float now, float out[3])
{
	const float when = now - 0.1f;
	int i = 0;
	while (i < s_spec.n - 1 && s_spec.aim[i].time > when)
		i++;
	const int j = i > 0 ? i - 1 : 0; // aim[i] before it, aim[j] after it
	const float span = s_spec.aim[j].time - s_spec.aim[i].time;
	const float k = span > 0.001f ? Clamp((when - s_spec.aim[i].time) / span, 0, 1) : 0;
	float turn = s_spec.aim[j].yaw - s_spec.aim[i].yaw;
	turn -= 360.0f * floorf((turn + 180.0f) / 360.0f);
	out[0] = s_spec.aim[i].pitch + (s_spec.aim[j].pitch - s_spec.aim[i].pitch) * k;
	out[1] = s_spec.aim[i].yaw + turn * k;
	out[2] = 0;
}

bool H9Veh_SpectatorCamera(struct ref_params_s* pparams)
{
	if (s_spec.ent <= 0 || s_spec.n == 0 || s_spec.type <= TYPE_NONE || s_spec.type >= TYPE_COUNT)
		return false;
	const Type& t = TypeOf(s_spec.type);
	const float now = gEngfuncs.GetClientTime();
	cl_entity_t* e = gEngfuncs.GetEntityByIndex(s_spec.ent);
	cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	if (!e || !e->model || !me || e->curstate.messagenum != me->curstate.messagenum || s_spec.seat >= t.nSeats)
	{
		if (now - s_spec.at > 1.0f || now < s_spec.at)
			return false;
		for (int i = 0; i < 3; i++) // not in this packet: the camera waits where it was
			pparams->vieworg[i] = s_spec.eye[i], pparams->viewangles[i] = s_spec.angles[i];
		return true;
	}
	V3 origin, eye;
	float angles[3], look[3];
	PoseOf(e, origin, angles);
	bool seat = g_iUser1 == OBS_IN_EYE;
	if (!seat)
	{
		for (int i = 0; i < 3; i++)
			look[i] = pparams->cl_viewangles[i];
		if (g_iUser1 == OBS_CHASE_LOCKED)
			look[0] = 12, look[1] = angles[1], look[2] = 0;
		seat = !ChaseEye(t, s_spec.ent, origin, angles, look, eye);
		if (!seat && s_chase.lift > 0)
			look[0] = fminf(look[0] + s_chase.lift * 0.7f, 80.0f); // the vehicle stays in the picture
	}
	if (seat)
	{
		float yaw, pitch;
		TurretOf(e, t, yaw, pitch);
		SpecAim(now, look);
		eye = ToWorld(origin, angles[0], angles[1], angles[2], EyeOf(e, t, s_spec.type, s_spec.seat, yaw, pitch));
	}
	s_spec.eye[0] = eye.x, s_spec.eye[1] = eye.y, s_spec.eye[2] = eye.z, s_spec.at = now;
	for (int i = 0; i < 3; i++)
		s_spec.angles[i] = pparams->viewangles[i] = look[i], pparams->vieworg[i] = s_spec.eye[i];
	if (Value(s_cvDebug, 0) >= 2) // a test's: the camera's and the vehicle's step this frame
	{
		static V3 lastEye, lastAt;
		static float last;
		const float dt = now - last;
		if (dt > 0 && dt < 0.5f)
			gEngfuncs.Con_Printf("h9 spec: ent %d mode %d dt %.4f camera %.2f vehicle %.2f yaw %.2f\n", s_spec.ent, g_iUser1, dt, Len(Make(eye.x - lastEye.x, eye.y - lastEye.y, eye.z - lastEye.z)),
				Len(Make(origin.x - lastAt.x, origin.y - lastAt.y, origin.z - lastAt.z)), look[1]);
		if (dt != 0)
			lastEye = eye, lastAt = origin, last = now;
	}
	return true;
}

void H9Veh_ApplyCamera(struct ref_params_s* pparams)
{
	if (!H9Veh_InSeat())
	{
		TowerCamera(pparams);
		return;
	}
	cl_entity_t* e = VehicleEntity();
	if (!e)
		return;
	const Type& t = HisType();
	if (t.drive != DRIVE_AIR) // his view goes with the hull (a helicopter's nose goes with his view), unless he lays a gun by it
	{
		V3 at;
		float hull[3], speed = 0;
		bool predicted = false;
		PoseOf(e, at, hull, &predicted, nullptr, &speed);
		const bool rides = Rides(t) && TurretSeat(t, s_s.occupied | (1u << s_s.seat)) != s_s.seat;
		if (Value(s_cvFollow, 1) == 0)
			s_look = h9look::State();
		else if (h9look::Step(s_look, s_s.ent, s_s.seat, rides, t.seats[s_s.seat].role == ROLE_DRIVER, ChaseSet(t), hull[1], hull[0], predicted ? speed : (float)s_s.speed,
				Clamp(pparams->frametime, 0, 0.1f), pparams->cl_viewangles))
			gEngfuncs.SetViewAngles(pparams->cl_viewangles);
	}
	s_flViewYaw = pparams->cl_viewangles[1];
	Frame(e, pparams->cl_viewangles, pparams->frametime);
	float yaw, pitch;
	TurretOf(e, t, yaw, pitch);
	if (s_bLaying) // the turret he lays, as he sees it
		yaw = s_tuSight.yaw, pitch = s_tuSight.pitch;
	else if (s_iSeenEnt == s_s.ent)
		yaw = s_tuSeen.yaw, pitch = s_tuSeen.pitch;
	// the vehicle where it is drawn: his own predicted, another's between its packets
	V3 origin;
	float angles[3];
	PoseOf(e, origin, angles);
	V3 eye;
	const bool chase = ChaseSet(t);
	s_flOver = 0;
	if (chase && ChaseEye(t, s_s.ent, origin, angles, pparams->cl_viewangles, eye)) // behind the vehicle along his own view
		s_flOver = Dot(Sub(eye, ToWorld(origin, angles[0], angles[1], angles[2], ChaseMiddle(t))), ViewUp(pparams->cl_viewangles[0], pparams->cl_viewangles[1]));
	else // from the seat, or no room behind
		eye = ToWorld(origin, angles[0], angles[1], angles[2], EyeOf(e, t, s_s.type, s_s.seat, yaw, pitch));
	pparams->vieworg[0] = eye.x;
	pparams->vieworg[1] = eye.y;
	pparams->vieworg[2] = eye.z;
	for (int i = 0; i < 3; i++)
		pparams->viewangles[i] = pparams->cl_viewangles[i];
	if (Value(s_cvDebug, 0) >= 3) // a test's: what his crosshair is on and what the gun is on, five times a second
	{
		static float next;
		const float now = gEngfuncs.GetClientTime();
		if (now >= next || next > now + 1)
		{
			next = now + 0.2f;
			const float p = pparams->cl_viewangles[0] * RAD, y = pparams->cl_viewangles[1] * RAD;
			const V3 at = TraceThings(eye, Add(eye, Make(cosf(p) * cosf(y) * 8192, cosf(p) * sinf(y) * 8192, -sinf(p) * 8192)));
			gEngfuncs.Con_Printf("h9 aim: seat %d chase %d eye %.1f %.1f %.1f cross %.1f %.1f %.1f gun %d %.1f %.1f %.1f limit %d view %.2f %.2f\n", s_s.seat, ChaseOn(t) ? 1 : 0, eye.x, eye.y, eye.z, at.x, at.y, at.z, s_bAimShown ? 1 : 0,
				s_aimShown[0], s_aimShown[1], s_aimShown[2], s_bAtLimit ? 1 : 0, pparams->cl_viewangles[0], pparams->cl_viewangles[1]);
		}
	}
	gEngfuncs.V_ApplyShake(pparams->vieworg, pparams->viewangles, 1.0f); // the cannon's and the blasts' shake
}

bool H9Veh_TakesSlot(int slot)
{
	if (!H9Veh_InSeat())
		return false;
	if (slot >= 1 && slot <= MAX_VEH_SEATS)
	{
		char cmd[32];
		snprintf(cmd, sizeof(cmd), "h9_veh_seat %d", slot);
		ServerCmd(cmd);
	}
	return true; // no weapon bar in a vehicle
}

bool H9Veh_KeyInput(bool down, int keynum, const char* binding)
{
	if (s_bInited && !H9Veh_InSeat() && binding && 0 == strcmp(binding, "+reload") && TowerSeat() && !gEngfuncs.Con_IsVisible())
	{
		if (down)
			CmdCamera();
		return true;
	}
	if (!H9Veh_InSeat() || gEngfuncs.Con_IsVisible() || !binding)
		return false;
	if (0 == strcmp(binding, "firemode"))
	{
		// F: his seat's weapon groups (8.9.6): attack fires the first, the second, both (h9_vehicle.cpp SetGroup)
		if (down)
			ServerCmd("h9_veh_act group");
		return true;
	}
	if (0 == strcmp(binding, "+alt1") || 0 == strcmp(binding, "-alt1"))
	{
		// Q (and the middle mouse): the artillery's deploy, for its driver or gunner (h9_vehicle.cpp VehicleAct)
		const Type& t = HisType();
		if (down && binding[0] == '+' && SlowDeploy(t) && t.seats[s_s.seat].role != ROLE_PASSENGER)
			ServerCmd("h9_veh_act deploy");
		return true;
	}
	if (0 == strcmp(binding, "useitems") && s_s.decoysMost > 0)
	{
		// G: smoke round a ground vehicle that carries it, a helicopter's flares (h9_vehicle.cpp Decoy)
		if (down)
			ServerCmd("h9_veh_act decoy");
		return true;
	}
	if (0 == strcmp(binding, "drop"))
	{
		// T (throwing the gun away does nothing in a seat): the AI passengers out, or in again (st_seats.amxx)
		if (down)
			ServerCmd("st_passengers");
		return true;
	}
	if (0 == strcmp(binding, "+reload"))
	{
		if (down)
			CmdCamera();
		return true;
	}
	return false;
}

void H9Veh_NoteEntity(struct cl_entity_s* ent, const char* modelname)
{
	if (!ent || !modelname || ent->index <= 0)
		return;
	bool missing = false;
	int type = H9VehDes_LookType(modelname, &missing); // a look of the designer's, a host's own model
	if (type <= TYPE_NONE || type >= TYPE_COUNT)
		type = TYPE_NONE;
	else if (missing)
	{
		// this game has not got the file: the type's stock model
		if (struct model_s* stock = gEngfuncs.CL_LoadModel(TypeOf(type).model, nullptr))
			ent->model = stock;
	}
	if (type == TYPE_NONE && 0 != strncmp(modelname, "models/h9/strategy/st_", 22))
		return;
	for (int i = TYPE_NONE + 1; type == TYPE_NONE && i < TYPE_COUNT; i++)
		if (0 == strcmp(modelname, TypeOf(i).model))
			type = i;
	if (type == TYPE_NONE)
	{
		H9VehCrew_NoteVehicle(ent, false); // an MG Tower: the man at its gun
		return; // a building, a wreck: no engine
	}
	H9StPlates_NoteVehicle(ent);
	// where it is drawn: his own vehicle where he predicts it, another's between its packets (the studio renderer reads the
	// entity's origin and its state's angles)
	V3 origin;
	float angles[3], predictedSpeed = 0;
	bool predicted = false;
	PoseOf(ent, origin, angles, &predicted, nullptr, &predictedSpeed);
	for (int i = 0; i < 3; i++)
	{
		ent->origin[i] = i == 0 ? origin.x : (i == 1 ? origin.y : origin.z);
		ent->angles[i] = ent->curstate.angles[i] = angles[i];
	}
	const int bare = TypeOf(type).drive == DRIVE_TRACKED ? ent->curstate.body & 3 : 0; // its tracks shot off: it sits lower on that side
	if (bare)
	{
		ent->origin[2] -= bare == 3 ? 3.5f : 1.75f;
		ent->angles[2] += bare == 3 ? 0.0f : (bare == 1 ? -1.6f : 1.6f);
		ent->curstate.angles[2] = ent->angles[2];
	}
	H9VehCrew_NoteVehicle(ent, TypeOf(type).crewBody);
	{
		const float now = gEngfuncs.GetClientTime();
		LayMarks(SlotOf(ent->index, now), TypeOf(type), origin, angles, bare); // the tracks' and tyres' marks (cl_h9_veh_marks)
	}
	if (TypeOf(type).drive == DRIVE_AIR) // its exhaust, its damage, its voices
	{
		const float at[3] = {origin.x, origin.y, origin.z};
		H9HeliFx_Note(ent, type, at, angles, s_s.seat >= 0 && s_s.ent == ent->index, TypeOf(type).sndIdle);
		return;
	}
	if (Value(s_cvFx, 1) == 0)
		return;
	LoadSprites();
	const float now = gEngfuncs.GetClientTime();
	FxState* fx = SlotOf(ent->index, now);
	// the speed: his own vehicle's as predicted, else from the last two places the server sent
	float speed = fabsf(predictedSpeed);
	const Track& track = fx->track;
	if (!predicted && track.n > 1)
	{
		const Track::At& a = track.at[track.head];
		const Track::At& b = track.at[(track.head + TRACK_KEEP - 1) % TRACK_KEEP];
		if (a.time - b.time > 0.0001)
			speed = Len(Make(a.origin.x - b.origin.x, a.origin.y - b.origin.y, 0)) / (float)(a.time - b.time);
	}
	// which way it goes over the ground
	if (predicted)
		fx->backwards = predictedSpeed < 0;
	else if (track.n > 1)
	{
		const Track::At& a = track.at[track.head];
		const Track::At& b = track.at[(track.head + TRACK_KEEP - 1) % TRACK_KEEP];
		const float yaw = ent->angles[1] * 0.01745329f;
		fx->backwards = (a.origin.x - b.origin.x) * cosf(yaw) + (a.origin.y - b.origin.y) * sinf(yaw) < 0;
	}
	const bool running = ent->curstate.framerate != 0 || speed > 5; // an empty vehicle's engine is off (its idle stands still)
	const Type& t = TypeOf(type);
	if (running && now >= fx->nextExhaust)
	{
		fx->nextExhaust = now + EXHAUST_GAP * (speed > 200 ? 0.6f : 1.0f);
		// the exhausts are attachments 1 (and 2 on the tank), where the model was last drawn with them; else the rear deck. Not the
		// entity's own here: the engine sets them to its origin each frame before this (cl_frame.c), so the smoke came from under the hull
		for (int a = 0; a < (type == TYPE_TANK ? 2 : 1); a++)
		{
			const bool known = fx->hasPipe && Len(fx->pipe[a]) > 1 && Len(fx->pipe[a]) < t.length;
			const V3 p = ToWorld(origin, ent->angles[0], ent->angles[1], ent->angles[2], known ? fx->pipe[a] : Make(-t.length / 2, 0, t.height * 0.6f));
			Puff(p, s_iSmoke, gEngfuncs.pfnRandomFloat(0.25f, 0.4f), 0.35f, 1.2f, 35, 64, 62, 58); // a dark exhaust grey
		}
	}
	// the dust and the spray (h9_vehdust.h): behind both rear wheels or both tracks; a helicopter has no wheels on the ground
	if (t.drive != DRIVE_AIR)
	{
		float turn = 0;
		if (track.n > 1)
		{
			const Track::At& a = track.at[track.head];
			const Track::At& b = track.at[(track.head + TRACK_KEEP - 1) % TRACK_KEEP];
			if (a.time - b.time > 0.0001)
				turn = AngleDiff(a.angles[1], b.angles[1]) / (float)(a.time - b.time);
		}
		float along[4], across[4];
		GroundPoints(t, along, across);
		const float yaw = ent->angles[1] * 0.01745329f, sign = fx->backwards ? 1.0f : -1.0f;
		const float back[3] = {cosf(yaw) * sign, sinf(yaw) * sign, 0};
		for (int k = 0; k < 2; k++)
		{
			const int i = fx->backwards ? k : 2 + k; // reversing, the front ones are the last over the ground
			if (bare & (1 << k))
				continue;
			const V3 p = ToWorld(origin, ent->angles[0], ent->angles[1], ent->angles[2], Make(along[i], across[i], 0));
			const float at[3] = {p.x, p.y, p.z};
			H9VehDust_Wheel(fx->wheel[k], at, back, speed, turn, t.drive == DRIVE_TRACKED, (float)t.mass, s_s.seat >= 0 && s_s.ent == ent->index);
		}
	}
}

void H9Veh_NoteDrawn(const struct cl_entity_s* ent, int attachments)
{
	if (!ent || ent->index <= 0)
		return;
	for (FxState& f : s_fx)
	{
		if (f.ent != ent->index)
			continue;
		const Mat rot = Rotation(ent->angles[0], ent->angles[1], ent->angles[2]);
		for (int i = 0; i < 2; i++)
		{
			const Vector& at = ent->attachment[i + 1];
			f.pipe[i] = i + 1 < attachments ? ApplyInverse(rot, Make(at[0] - ent->origin[0], at[1] - ent->origin[1], at[2] - ent->origin[2])) : Make(0, 0, 0);
		}
		f.hasPipe = attachments > 1;
		return;
	}
}

// The type of a vehicle in view, by its model (a design's look too).
static int TypeSeen(int vehicle)
{
	const cl_entity_t* e = gEngfuncs.GetEntityByIndex(vehicle);
	if (!e || !e->model)
		return TYPE_NONE;
	bool missing = false;
	const int look = H9VehDes_LookType(e->model->name, &missing);
	if (look > TYPE_NONE && look < TYPE_COUNT)
		return look;
	for (int i = TYPE_NONE + 1; i < TYPE_COUNT; i++)
		if (0 == strcmp(e->model->name, TypeOf(i).model))
			return i;
	return TYPE_NONE;
}

bool H9Veh_GunAt(int vehicle, int on, const float at[3], float yaw, float pitch, float pos[3], float dir[3])
{
	const cl_entity_t* e = gEngfuncs.GetEntityByIndex(vehicle);
	const cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	const int type = TypeSeen(vehicle);
	if (type == TYPE_NONE || !me || e->curstate.messagenum != me->curstate.messagenum)
		return false;
	const Type& t = s_s.seat >= 0 && s_s.ent == vehicle ? HisType() : TypeOf(type);
	float turn, lift;
	TurretOf(e, t, turn, lift);
	H9Veh_Controller(e, 0, &turn); // his own, as he lays it
	H9Veh_Controller(e, 1, &lift);
	const Mat rot = Rotation(e->angles[0], e->angles[1], e->angles[2]);
	V3 p = Make(at[0], at[1], at[2]), d;
	if (const Swivel* w = on >= 8 ? SwivelOf(type, on - 8) : nullptr) // a seat's own gun, where it is drawn
	{
		const Turret aim = SwivelOn(e, *w);
		p = SwivelAt(t, *w, p, aim, turn), d = SwivelDir(*w, aim, turn);
	}
	else
		p = Mounted(t, on, p, turn, lift), d = on == ON_GUN ? GunDir(turn, lift) : GunDir(yaw, pitch);
	p = Add(Make(e->origin[0], e->origin[1], e->origin[2]), Apply(rot, p));
	d = Apply(rot, d);
	pos[0] = p.x, pos[1] = p.y, pos[2] = p.z;
	dir[0] = d.x, dir[1] = d.y, dir[2] = d.z;
	return true;
}

const char* H9Veh_TitleOf(int vehicle)
{
	const int t = TypeSeen(vehicle);
	if (t == TYPE_TRUCK)
		return "Command Truck"; // over it and under the crosshair; the supply truck is a type of its own
	return t == TYPE_NONE ? nullptr : TypeOf(t).title;
}

const char* H9Veh_SeatNameOf(int vehicle, int seat)
{
	static char name[32];
	const int t = TypeSeen(vehicle);
	name[0] = 0;
	if (t == TYPE_NONE || seat < 0 || seat >= TypeOf(t).nSeats)
		return name;
	snprintf(name, sizeof(name), "%s", TypeOf(t).seats[seat].name);
	for (char* c = name; *c; c++)
		*c = (char)tolower((unsigned char)*c);
	return name;
}

int H9Veh_SeatOf(int vehicle)
{
	return s_bInited && s_s.seat >= 0 && s_s.ent == vehicle ? s_s.seat : -1;
}

bool H9Veh_LooksFrom(int vehicle, int seat)
{
	return H9Veh_InSeat() && s_s.ent == vehicle && s_s.seat == seat && !ChaseOn(HisType());
}

bool H9Veh_ChinGun(const struct cl_entity_s* ent, const char* modelname, float between, float* yaw, float* pitch)
{
	const Swivel* w = nullptr;
	for (int type : {TYPE_GUNSHIP, TYPE_VTOL})
		if (ent && modelname && 0 == strcmp(modelname, TypeOf(type).model))
			w = SwivelOf(type, 1);
	if (!w)
		return false;
	Turret a = SwivelOn(ent, *w);
	if (s_s.ent != ent->index || s_s.seat != w->seat) // (his own is worked out every frame)
	{
		const Turret b = SwivelRead(*w, ent->latched.prevblending[0], ent->latched.prevblending[1]);
		between = Clamp(between, 0, 1);
		a.yaw = b.yaw + (a.yaw - b.yaw) * between, a.pitch = b.pitch + (a.pitch - b.pitch) * between;
	}
	*yaw = a.yaw, *pitch = a.pitch;
	return true;
}

bool H9Veh_Controller(const struct cl_entity_s* ent, int index, float* degrees)
{
	if (ent && degrees && index >= 0 && index < 2 && s_s.seat < 0 && s_tower.ent > 0 && ent->index == s_tower.ent && fabsf(gEngfuncs.GetClientTime() - s_tower.at) < 0.25f)
	{
		const float turn = s_tower.yaw - ent->angles[1];
		*degrees = index == 1 ? s_tower.pitch : turn - 360.0f * floorf(turn / 360.0f);
		return true;
	}
	if (!ent || !degrees || index < 0 || index > 3 || s_s.seat < 0 || ent->index != s_s.ent || !s_bCtl[index])
		return false;
	if (fabsf(gEngfuncs.GetClientTime() - s_flCtlTime) > 0.25f)
		return false; // not worked out lately (the view is elsewhere): the entity's own
	*degrees = s_flCtl[index];
	return true;
}
