/***
*  h9_vehicle_move.h -- how a Strategy vehicle moves through a map, and how its driver's client predicts it (docs/STRATEGY.txt 8.10.3).
*
*  No engine here. The server (dlls/h9_vehicle.cpp), the driver's client (cl_dll/h9_vehicle_pred.cpp) and the test
*  (dlls/tests/vehicle_move_test.cpp) all run this one file, so a step is the same step on each of them:
*    - Body: everything the movement carries from one step to the next (place, heading, tilt, speed, steering, fall, the ground
*      last felt under each of the four points);
*    - World: what a step asks of the map (a line, the large hull), answered by the engine's traces on the server, by pmove's on
*      the client and by a made-up map in the test; the server's answers also push men aside, crush and ram (nothing of that is
*      predicted: it stays the server's);
*    - DriveStep: one step: the handling (h9_vehicle_calc.h Step), a turn refused when it would swing a corner into something,
*      the travel along the nose with a slide along a wall met at a slant, the ground under the four points, the fall;
*    - the wire: the server's word to the driver (H9VehSt), 45 bytes;
*    - Predictor: the driver's client. Every command he sends carries a tag; the server steps his vehicle once per command, by
*      the command's own length, and tells him the body it had after the command with a given tag. The client steps the same
*      commands at once, keeps what it got after each, and when the server's word differs from what it had for that tag it takes
*      the server's body and steps the later commands again. What it shows is eased over a tenth of a second, never snapped
*      (but for a teleport);
*    - Track: for everyone else, a vehicle's places as they arrived, read back a little late so that it moves evenly;
*    - TurretFollow: the turret as its layer sees it: laid at once on his screen by the server's own rule, kept near the server's.
*
*  THE MESSAGE (registered by the server, h9_vehicle.cpp; read by the driver's client):
*    H9VehSt   to the driver, unreliable, at most once a think while it moves (five times a second at rest):
*                short the tag of the last command of his the server stepped (0: none yet), byte flags (1 on the ground,
*                2 deployed, 4 the engine out: stalled or overheated), float x, y, z, float yaw, float speed, short pitch, roll, the pitch and roll it eases to, steer
*                (hundredths of a degree), short fall (quarters), 4 short the ground under each point (eighths, from z),
*                short top speed (eighths)
*  THE TAG rides usercmd_t::impact_position[0] (delta.lst sends it as 16 bits of eighths; nothing else uses it): tag / 8.
***/
#pragma once

#include "h9_vehicle_calc.h"

namespace h9veh
{

// ---- the driver's keys -------------------------------------------------------------------------------------------------------------

// in_buttons.h's bits (the engine's files that include this one assert that they are the same)
const int BTN_JUMP = 1 << 1, BTN_FORWARD = 1 << 3, BTN_BACK = 1 << 4, BTN_MOVELEFT = 1 << 9, BTN_MOVERIGHT = 1 << 10;

// What the buttons ask: W/S drive, A/D steer, jump brakes. With nobody at the wheel it brakes; deployed it stands.
inline Input InputOf(int buttons, bool driver, bool deployed, bool stalled = false, int tracks = 0)
{
	Input in;
	const bool ahead = (buttons & BTN_FORWARD) != 0, back = (buttons & BTN_BACK) != 0;
	const bool left = (buttons & BTN_MOVELEFT) != 0, right = (buttons & BTN_MOVERIGHT) != 0;
	in.push = ahead == back ? 0 : (ahead ? 1 : -1);
	in.turn = left == right ? 0 : (left ? 1 : -1);
	in.brake = (buttons & BTN_JUMP) != 0 || !driver;
	if (deployed)
	{
		in = Input();
		in.brake = true;
	}
	in.stalled = stalled; // the engine out: no drive (it rolls on, a wheeled one steers)
	in.tracks = tracks;   // a tank's that were shot off (8.22)
	return in;
}

// The same for the AI at the wheel (h9_vehicle_ai.h).
inline Input PilotInputOf(int buttons, bool deployed = false, int tracks = 0)
{
	Input in = InputOf(buttons, true, deployed, false, tracks);
	in.sharp = true;
	return in;
}

// ---- the body and the map ----------------------------------------------------------------------------------------------------------

struct Body
{
	V3 origin = {0, 0, 0};                 // on the ground at the hull's middle
	float yaw = 0, pitch = 0, roll = 0;    // yaw 0..360; pitch nose up, roll left side up, both eased
	float toPitch = 0, toRoll = 0;         // what the tilt eases to (the ground's own, kept while a point hangs)
	Motion mo;                             // speed, steering, the last step's turn rate
	float fall = 0;                        // units a second, negative down
	float ground[4] = {0, 0, 0, 0};        // the ground last felt under each point (where its next trace starts from)
	bool grounded = true;
};

struct Trace
{
	float fraction = 1;
	bool startSolid = false, allSolid = false;
	V3 end = {0, 0, 0}, normal = {0, 0, 0};
	int ent = 0; // whose it is to know (the server's entity, pmove's physent)
};

// Another vehicle near it (a wreck too): its hull as it truly stands, an oriented box. The engine keeps every vehicle as a box square
// to the map that holds the turned body (FitBox), as much as a third larger than the hull at a slant; vehicles met each other's
// such boxes, stopped short of nothing visible, could not turn beside each other, and a ray that started inside one saw nothing of
// it, so that they sank in and locked (mp.dll change 140). So the map's traces (World::Line, Box) leave the vehicles out, and the
// step meets them here, box against box (Sweep, Depth), the same on the server and on the driver's client.
const int MAX_OTHERS = 16;
const float WRECK_MASS = 1e6f; // a wreck moves for nobody: all of a push or a parting is the other's
struct Other
{
	V3 origin = {0, 0, 0};     // its middle, on the ground (a helicopter's: under its skids)
	float yaw = 0;
	float halfLength = 0, halfWidth = 0, height = 0;
	float mass = 1;            // tons (a wreck's WRECK_MASS)
	float speed = 0;           // along its heading, units a second, + ahead (0: a wreck, a helicopter)
	int ent = 0;               // whose it is (the server's entity, pmove's physent's index)
	int side = 0;              // its team, 0 none
	bool wreck = false;
	bool piloted = false;      // the AI at its wheel drives it (the server's word; the client never needs it)
	bool bags = false;         // an enemy sandbag line a tank runs over (World::Sentries)
	bool man = false;          // a man on foot (the AI pilot's traffic alone: no step meets one as a hull)
};

// What a step asks of the map. The vehicle itself and its crew are never hit.
struct World
{
	virtual ~World() {}
	// A line. `things`: all that is solid counts (props, men), but no vehicle; else the map and its brushes alone (the ground).
	virtual void Line(const V3& from, const V3& to, bool things, Trace& tr) = 0;
	// The large hull (a 64 unit cube about its middle), all that is solid but the vehicles.
	virtual void Box(const V3& from, const V3& to, Trace& tr) = 0;
	// The other vehicles and wrecks whose hull may come within `reach` of `at` across the floor (their middle within reach and their
	// own half diagonal), at most `max`, nearest first or in any order the caller keeps the same on both ends.
	virtual int Others(const V3& at, float reach, Other* out, int max) { return 0; }
	// It pressed `o` along `by` (its share of a push, units): the server moves that vehicle so far, as its own step would.
	virtual void Push(const Other& o, const V3& by) {}
	// Whether what a corner's swing met is a man on foot, who is swept aside and stops nothing (the server sweeps him).
	virtual bool Man(const Trace& tr, const Body& b) { return false; }
	// The enemy sentries near (as Others; none while st_sentry_crush is 0) and the enemy sandbag lines (`bags`; none while st_sandbag_crush is 0;
	// those are among the Others too): SentryRun goes through them or not. PassSentry: until the step's
	// end (PassedAll) Line and Box do not meet this one. RunOver: the hull has gone into it at `speed` (the server destroys it). SentryStays:
	// the client only learns of its end a ping later, so one the hull is in already is gone to it.
	virtual int Sentries(const V3& at, float reach, Other* out, int max) { return 0; }
	virtual void PassSentry(const Other& o) {}
	virtual void PassedAll() {}
	virtual void RunOver(const Other& o, float speed) {}
	virtual bool SentryStays() { return true; }
	// Before the travel and after it: the server takes the men in its path out of the way (pushed, crushed), then puts them back.
	virtual void Clear(const Body& b, float dt) {}
	virtual void Cleared() {}
	// It struck something with `normal` against it, before it lost any speed: the server rams a vehicle, breaks a breakable.
	virtual void Struck(const Trace& tr, const V3& normal, Body& b) {}
	// It lost `lost` units a second against what it struck; it landed `hit` units a second hard: the server's sounds.
	virtual void Bumped(const Trace& tr, float lost) {}
	virtual void Landed(float hit) {}
};

inline float Mod360(float a)
{
	a = fmodf(a, 360.0f);
	return a < 0 ? a + 360.0f : a;
}

// What is kept of the speed over a step of `dt` when `keep` is what a fiftieth of a second keeps (a step is as long as its command:
// a driver at 250 frames a second must not lose against a wall five times what one at 50 does).
const float STEP_REF = 0.02f;
inline float Scrub(float keep, float dt)
{
	keep = Clamp(keep, 0, 1);
	return keep <= 0 ? 0 : powf(keep, dt / STEP_REF);
}

// A surface stops a move that goes into it at all, however slightly (its normal against the way). The first pass took only those
// met at more than six degrees, and a hull that grazed a wall flatter than that sank into it.
const float AGAINST = -0.001f;

// A surface this upright (its normal's z at least this: 41 degrees or less; a brush edge's 45-degree bevel stays a wall) is ground,
// the four points' to climb (Settle), never a wall the rays stop at. They stopped at every ramp: a ray at a climb's height ahead of the nose meets the ramp's rise within a step or
// two, and the hull stood at its foot (mp.dll change 143). And the rays and the flanks' lines lean with the hull (its pitch and roll),
// so that up a ramp they stay that high over its ground and do not run into it.
const float FLOOR_Z = 0.75f;

// A point of the hull, `x` ahead of its middle, `y` to its left, `z` up, as it leans (pitch nose up, roll left side up).
inline V3 Lean(const V3& origin, float yaw, float pitch, float roll, float x, float y, float z)
{
	const float c = cosf(yaw * RAD), s = sinf(yaw * RAD);
	const float up = z + x * sinf(pitch * RAD) + y * sinf(roll * RAD);
	return Make(origin.x + x * c - y * s, origin.y + x * s + y * c, origin.z + up);
}

// ---- hull against hull --------------------------------------------------------------------------------------------------------------

const float SKIN = 1.0f;       // a moving hull stops this far from another
const float UNSTICK = 160.0f;  // units a second two hulls found in each other part at (each its share, by mass)
const float SLIP = 40.0f;      // two hulls met corner to corner with less than this of them across each other glance off sideways

// An oriented box: its middle across the floor, its heading's cosine and sine, its half length and width, the heights it spans.
struct Hull
{
	float x = 0, y = 0, c = 1, s = 0, hl = 0, hw = 0, z0 = 0, z1 = 0;
};
inline Hull HullAt(const V3& origin, float yaw, float hl, float hw, float z0, float z1)
{
	Hull h;
	h.x = origin.x;
	h.y = origin.y;
	h.c = cosf(yaw * RAD);
	h.s = sinf(yaw * RAD);
	h.hl = hl;
	h.hw = hw;
	h.z0 = z0;
	h.z1 = z1;
	return h;
}
// a vehicle's own: from a little over the ground (a kerb under another's belly is no contact) to its top
inline Hull HullOf(const Type& t, const V3& origin, float yaw) { return HullAt(origin, yaw, t.length / 2, t.width / 2, origin.z + 2, origin.z + t.height); }
inline Hull HullOf(const Other& o) { return HullAt(o.origin, o.yaw, o.halfLength, o.halfWidth, o.origin.z, o.origin.z + o.height); }

// Half the hull's extent along a direction across the floor.
inline float Reach(const Hull& h, float nx, float ny) { return h.hl * fabsf(h.c * nx + h.s * ny) + h.hw * fabsf(h.s * nx - h.c * ny); }

// The four directions that may part two boxes across the floor: each box's heading and its side.
inline void Axes(const Hull& a, const Hull& b, float ax[4][2])
{
	ax[0][0] = a.c, ax[0][1] = a.s;
	ax[1][0] = a.s, ax[1][1] = -a.c;
	ax[2][0] = b.c, ax[2][1] = b.s;
	ax[3][0] = b.s, ax[3][1] = -b.c;
}

// How deep `a` is in `b` (0: they are apart, by `grow` more than touching), and the way out of it for `a` (b's face or a's, across
// the floor; with `up`, over or under it too, when that is the shortest way out).
inline float Depth(const Hull& a, const Hull& b, V3& out, float grow = 0, bool up = false)
{
	out = Make(0, 0, 0);
	const float zo = (a.z1 < b.z1 ? a.z1 : b.z1) - (a.z0 > b.z0 ? a.z0 : b.z0);
	if (zo <= 0)
		return 0;
	float ax[4][2];
	Axes(a, b, ax);
	const float dx = b.x - a.x, dy = b.y - a.y;
	float best = 1e30f;
	for (int k = 0; k < 4; k++)
	{
		const float nx = ax[k][0], ny = ax[k][1];
		const float d = dx * nx + dy * ny;
		const float o = Reach(a, nx, ny) + Reach(b, nx, ny) + grow - fabsf(d);
		if (o <= 0)
			return 0;
		if (o < best)
		{
			best = o;
			out = d > 0 ? Make(-nx, -ny, 0) : Make(nx, ny, 0);
		}
	}
	if (up && zo < best)
	{
		best = zo;
		out = a.z0 + a.z1 >= b.z0 + b.z1 ? Make(0, 0, 1) : Make(0, 0, -1);
	}
	return best;
}

// The share of `move` that `a` makes before it comes within SKIN of `b` (1: it never does on this move), and the face it meets
// (b's or its own, toward a). One already within SKIN of it is stopped at once (0) only by a move that goes further in: out of it
// and along it, it goes free. With `up` the move climbs and sinks too, and a box may be met on its roof or its underside.
inline float Sweep(const Hull& a, const V3& move, const Hull& b, V3& normal, bool up = false)
{
	normal = Make(0, 0, 0);
	float ax[4][2];
	Axes(a, b, ax);
	const float dx = b.x - a.x, dy = b.y - a.y;
	float enter = -1e30f, leave = 1e30f;
	V3 face = Make(0, 0, 0);
	for (int k = 0; k < 5; k++)
	{
		float s, r, v;
		V3 n;
		if (k < 4)
		{
			const float nx = ax[k][0], ny = ax[k][1];
			s = dx * nx + dy * ny;
			r = Reach(a, nx, ny) + Reach(b, nx, ny) + SKIN;
			v = move.x * nx + move.y * ny;
			n = s > 0 ? Make(-nx, -ny, 0) : Make(nx, ny, 0);
		}
		else
		{
			// the heights: across the floor alone they must overlap already (a hull on a bridge passes one in the ford under it)
			s = (b.z0 + b.z1) * 0.5f - (a.z0 + a.z1) * 0.5f;
			r = (a.z1 - a.z0) * 0.5f + (b.z1 - b.z0) * 0.5f + (up ? SKIN : 0.0f);
			v = up ? move.z : 0.0f;
			n = s > 0 ? Make(0, 0, -1) : Make(0, 0, 1);
		}
		if (fabsf(v) < 1e-6f)
		{
			if (fabsf(s) >= r)
				return 1; // apart along it, and the move does not change that
			continue;
		}
		float t0 = (s - r) / v, t1 = (s + r) / v;
		if (t0 > t1)
		{
			const float tt = t0;
			t0 = t1;
			t1 = tt;
		}
		if (t0 > enter)
		{
			enter = t0;
			face = n;
		}
		if (t1 < leave)
			leave = t1;
	}
	if (enter > leave || enter >= 1 || leave <= 0)
		return 1;
	if (enter >= 0)
	{
		normal = face;
		return enter;
	}
	// within SKIN of it already: any move that leaves the two apart goes (along it, out of it); one that would put it in is stopped
	// against the face it would go in by (else the face it is least inside of)
	Hull moved = a;
	moved.x += move.x;
	moved.y += move.y;
	if (up)
		moved.z0 += move.z, moved.z1 += move.z;
	V3 in, out;
	if (Depth(moved, b, in, 0, up) <= 0)
		return 1;
	Depth(a, b, out, SKIN, up);
	normal = Dot(move, in) < 0 ? in : out;
	if (Dot(move, normal) >= 0)
	{
		normal = Make(0, 0, 0);
		return 1;
	}
	return 0;
}

// ---- the map's set pieces: wrecks, girders, slabs, tank traps (mp.dll change 144, client.dll item 262) -------------------------------
// A map's static props (st_build's st_prop: a model, not solid, not shot; the map's CLIP box blocks men, not the vehicles' rays, which
// are point traces) and the tank trap (a hedgehog: men walk through it, vehicles do not) are met by the step as wrecks: oriented boxes
// by their model's size (export-map's plan.mjs PROPS and BARRICADES: length, width, height), at their yaw, a wreck on its side lifted
// by half its width as the map stands it. The owner: "Some vehicles are driving through the mapped destroyed tanks".
struct PropSize
{
	const char* model;
	float len, wid, h;
	bool wreck; // a burnt vehicle: on its side it stands lifted
};
inline const PropSize* PropOf(const char* model)
{
	static const PropSize s_props[] = {
		{"models/h9/strategy/st_tank_wreck.mdl", 392, 184, 112, true}, {"models/h9/strategy/st_apc_wreck.mdl", 297, 152, 108, true},
		{"models/h9/strategy/st_truck_wreck.mdl", 352, 126, 137, true}, {"models/h9/strategy/st_arty_wreck.mdl", 387, 134, 130, true},
		{"models/h9/strategy/st_buggy_wreck.mdl", 213, 108, 95, true}, {"models/h9/strategy/st_orecar.mdl", 96, 104, 60, false},
		{"models/h9/strategy/st_pipe.mdl", 256, 77, 77, false}, {"models/h9/strategy/st_pipe_broken.mdl", 211, 122, 77, false},
		{"models/h9/strategy/st_girder.mdl", 388, 28, 46, false}, {"models/h9/strategy/st_girder_twisted.mdl", 388, 51, 51, false},
		{"models/h9/strategy/st_slab_a.mdl", 256, 128, 24, false}, {"models/h9/strategy/st_slab_b.mdl", 256, 128, 24, false},
		{"models/h9/strategy/st_towershell.mdl", 46, 165, 256, false}, {"models/h9/strategy/st_stackcrown.mdl", 196, 73, 194, false},
		{"models/h9/strategy/st_hedgehog.mdl", 48, 43, 39, false},
	};
	if (!model)
		return nullptr;
	for (const PropSize& p : s_props)
	{
		const char *a = p.model, *b = model;
		while (*a && *a == *b)
			a++, b++;
		if (!*a && !*b)
			return &p;
	}
	return nullptr;
}
// The prop's hull as the step meets it (false: no prop of the table). angles: pitch, yaw, roll, as the entity's.
inline bool PropOther(const char* model, const V3& origin, const float angles[3], int ent, Other& o)
{
	const PropSize* p = PropOf(model);
	if (!p)
		return false;
	const float r = angles[2] * RAD, sr = fabsf(sinf(r)), cr = fabsf(cosf(r));
	const float lift = p->wreck && fabsf(angles[2]) > 45 ? p->wid / 2 * sr : 0;
	o = Other();
	o.origin = Make(origin.x, origin.y, origin.z - lift - 8); // from a little under the ground, as the map's clip box
	o.yaw = angles[1];
	o.halfLength = p->len / 2;
	o.halfWidth = (p->wid * cr + p->h * sr) / 2;
	o.height = p->wid * sr + p->h * cr + 8;
	o.mass = WRECK_MASS;
	o.ent = ent;
	o.wreck = true;
	return true;
}

// A Strategy building, frame or barricade (st_build: an st_building or the MG Tower's turret) as a hull: its footprint along its own
// yaw (`foot`: half its length, half its width, its height, st_build's pev vuser1, sent to the clients in the entity's startpos by
// client.cpp AddToFullPack), standing on the floor at `origin`. Its box square to the map (mins and maxs, what men meet) is the
// footprint turned, fatter at a slant: the vehicles met that and sank into it as into each other's (mp.dll change 148).
inline bool BuildingOther(const V3& origin, const float angles[3], const float foot[3], int ent, Other& o)
{
	if (!(foot[0] > 0 && foot[1] > 0 && foot[2] > 0))
		return false;
	o = Other();
	o.origin = Make(origin.x, origin.y, origin.z - 2);
	o.yaw = angles[1];
	o.halfLength = foot[0];
	o.halfWidth = foot[1];
	o.height = foot[2] + 2;
	o.mass = WRECK_MASS;
	o.ent = ent;
	o.wreck = true;
	return true;
}

// A sentry as a hull: its box, square to the map, on the ground at `origin`.
inline void SentryOther(const V3& origin, const V3& mins, const V3& maxs, int ent, Other& o)
{
	o = Other();
	o.origin = Make(origin.x + (mins.x + maxs.x) * 0.5f, origin.y + (mins.y + maxs.y) * 0.5f, origin.z + mins.z);
	o.halfLength = (maxs.x - mins.x) * 0.5f;
	o.halfWidth = (maxs.y - mins.y) * 0.5f;
	o.height = maxs.z - mins.z;
	o.mass = WRECK_MASS;
	o.ent = ent;
	o.wreck = true;
}
// The mark on an entity's startpos by which the server tells a vehicle's crew that it may be run over (a building's footprint is above 0)
const float SENTRY_MARK = -1.0f;
// An enemy sandbag line has a footprint in its startpos: the height below 0 is the mark there (mp.dll change 167). A client of before then takes
// it for no footprint and meets its box, as it does an unknown thing's.
inline bool FootprintMarked(const float foot[3]) { return foot[0] > 0 && foot[1] > 0 && foot[2] < 0; }

// A set piece low enough to drive over (no higher over the ground the hull stands on than it climbs): it is ground to the four points
// (Settle), not a wall. A tank was stopped by a slab 24 high, which its tracks take as a kerb (mp.dll change 148).
inline bool Climbable(const Type& t, const Body& b, const Other& o)
{
	return o.wreck && o.mass >= WRECK_MASS && o.origin.z + o.height <= b.origin.z + t.maxStep + 1;
}
// Whether a point across the floor lies on a hull's footprint.
inline bool OnFootprint(const Other& o, float x, float y)
{
	const float c = cosf(o.yaw * RAD), s = sinf(o.yaw * RAD), dx = x - o.origin.x, dy = y - o.origin.y;
	return fabsf(dx * c + dy * s) <= o.halfLength && fabsf(-dx * s + dy * c) <= o.halfWidth;
}

// The other vehicles near a body for one step (World::Others), kept through the step.
struct Near
{
	Other o[MAX_OTHERS];
	int n = 0;
};
inline const Near* Gather(const Type& t, World& w, const V3& at, float move, Near& near)
{
	const float reach = sqrtf(t.length * t.length + t.width * t.width) * 0.5f + move + 48.0f;
	near.n = w.Others(at, reach, near.o, MAX_OTHERS);
	near.n = near.n < 0 ? 0 : (near.n > MAX_OTHERS ? MAX_OTHERS : near.n);
	return near.n > 0 ? &near : nullptr;
}

// The share of a hull's loss against another that is its own, by their masses (all of it against a wreck).
inline float OtherShare(const Type& t, const Other& o) { return o.wreck ? 1.0f : o.mass / (t.mass + o.mass); }

// Whether the hull, at `from` with its heading, meets another vehicle on `move` before what `hit` already has: then `hit` is that one
// (its face's normal, its ent) and `which` its place in `near`.
inline bool MeetOthers(const Type& t, const Body& b, const V3& from, const V3& move, const Near* near, Trace& hit, int& which)
{
	if (!near)
		return false;
	const Hull a = HullOf(t, from, b.yaw);
	bool met = false;
	for (int i = 0; i < near->n; i++)
	{
		if (Climbable(t, b, near->o[i]))
			continue; // driven over
		V3 n;
		const float f = Sweep(a, move, HullOf(near->o[i]), n);
		if (f >= 1 || f >= hit.fraction)
			continue;
		hit = Trace();
		hit.fraction = f;
		hit.normal = n;
		hit.ent = near->o[i].ent;
		hit.end = Add(from, Mul(move, f));
		which = i;
		met = true;
	}
	return met;
}

// Whether a flank of the hull, standing at `origin` with heading `yaw`, has something of the map in it: a line down the side
// (`side` 1 right, -1 left) at the body's middle height, at nine tenths of the width (a wall scraped along is not in it) and 8 units
// short of each end. The map and its brushes only: a man beside it is no wall.
inline bool FlankHit(const Type& t, World& w, const V3& origin, float yaw, int side, float pitch = 0, float roll = 0)
{
	const float y = -t.width / 2 * 0.9f * side; // side 1 is the right
	Trace tr;
	w.Line(Lean(origin, yaw, pitch, roll, t.length / 2 - 8, y, t.height / 2), Lean(origin, yaw, pitch, roll, 8 - t.length / 2, y, t.height / 2), false, tr);
	return tr.startSolid || tr.allSolid || (tr.fraction < 1 && tr.normal.z < FLOOR_Z);
}

// Whether the hull, standing at `from`, would hit something on `move`: the large hull through its middle, rays from the leading
// corners and the nose's middle at a climb's height and at the body's middle, and the flank's when it goes partly sideways. All of
// them at the hull's real heading: nothing here is a box square to the map. The rays look LEAD units past the move, so that it stops
// that far short of a wall. `hit.fraction` is the share of the move that is free before the nearest of them.
const float LEAD = 4.0f;
inline bool Blocked(const Type& t, World& w, const Body& b, const V3& from, const V3& move, Trace& hit)
{
	hit = Trace();
	const float length = Len(move);
	if (length < 0.001f)
		return false;
	const V3 way = Norm(move);
	const float c = cosf(b.yaw * RAD), s = sinf(b.yaw * RAD);
	const V3 forward = Make(c, s, 0), right = Make(s, -c, 0);
	const float ahead = Dot(move, forward) >= 0 ? 1.0f : -1.0f;
	const V3 lead = Mul(way, LEAD);
	Trace tr;
	const V3 lift = Make(0, 0, 32 + t.maxStep + 12);
	w.Box(Add(from, lift), Add(Add(from, lift), move), tr);
	if (!tr.startSolid && tr.fraction < hit.fraction && Dot(tr.normal, way) < AGAINST && tr.normal.z < FLOOR_Z)
		hit = tr;
	// a ray's hit, as the share of the move that is free before it
	const auto ray = [&](const V3& start) {
		Trace r;
		w.Line(start, Add(Add(start, move), lead), true, r);
		if (r.startSolid || r.allSolid || r.fraction >= 1 || !(Dot(r.normal, way) < AGAINST) || r.normal.z >= FLOOR_Z)
			return;
		r.fraction = Clamp((r.fraction * (length + LEAD) - LEAD) / length, 0, 1);
		if (r.fraction < hit.fraction)
			hit = r;
	};
	const float halfLength = t.length / 2, halfWidth = t.width / 2;
	const float heights[2] = {t.maxStep + 2, t.height / 2};
	for (int level = 0; level < 2; level++)
		for (int side = -1; side <= 1; side++)
			ray(Lean(from, b.yaw, b.pitch, b.roll, halfLength * ahead, -halfWidth * side * 0.95f, heights[level]));
	const float sideways = Dot(way, right);
	if (fabsf(sideways) > 0.2f)
	{
		const float flank = sideways > 0 ? 1.0f : -1.0f;
		const float along[2] = {0, -halfLength * ahead * 0.95f};
		for (int place = 0; place < 2; place++)
			for (int level = 0; level < 2; level++)
				ray(Lean(from, b.yaw, b.pitch, b.roll, along[place], -halfWidth * flank, heights[level]));
	}
	// the flanks: a wall's end or a pillar that the nose has passed and the side would now take in. It stops the move dead, as a
	// side hooked on a corner does, unless the side had it already (then it must be let out).
	if (hit.fraction > 0)
	{
		const V3 to = Add(from, Mul(move, hit.fraction));
		for (int side = -1; side <= 1; side += 2)
		{
			if (FlankHit(t, w, from, b.yaw, side, b.pitch, b.roll) || !FlankHit(t, w, to, b.yaw, side, b.pitch, b.roll))
				continue;
			hit = Trace();
			hit.fraction = 0;
			hit.end = from;
			hit.normal = Mul(way, -1);
		}
	}
	return hit.fraction < 1;
}

// Whether turning to `newYaw` would swing a corner into something: each corner's path, at a climb's height and the body's middle.
// The corners are the very points Blocked's rays leave from (the whole length, 0.95 of the width): a turn never carries one of them
// into a wall, so a ray never starts inside one. (The first pass swung corners at 0.95 of the length, and a hull turning against a
// wall put its nose's corner in, whose ray then saw nothing: it walked in.)
inline bool TurnBlocked(const Type& t, World& w, const Body& b, float newYaw, const Near* near = nullptr)
{
	// another vehicle: the turn may not put the hull deeper into it than it is (a turn out of it is let be, or two would lock)
	if (near)
	{
		const Hull was = HullOf(t, b.origin, b.yaw), now = HullOf(t, b.origin, newYaw);
		for (int i = 0; i < near->n; i++)
		{
			if (Climbable(t, b, near->o[i]))
				continue;
			const Hull o = HullOf(near->o[i]);
			V3 out;
			if (Depth(now, o, out) > Depth(was, o, out) + 0.01f)
				return true;
		}
	}
	const float hl = t.length / 2, hw = t.width / 2 * 0.95f;
	const float corners[4][2] = {{hl, hw}, {hl, -hw}, {-hl, hw}, {-hl, -hw}};
	const float heights[2] = {t.maxStep + 2, t.height / 2};
	for (int k = 0; k < 4; k++)
	{
		for (int h = 0; h < 2; h++)
		{
			const V3 from = Lean(b.origin, b.yaw, b.pitch, b.roll, corners[k][0], corners[k][1], heights[h]);
			const V3 to = Lean(b.origin, newYaw, b.pitch, b.roll, corners[k][0], corners[k][1], heights[h]);
			const V3 path = Sub(to, from);
			if (Len(path) < 1e-5f)
				continue;
			Trace tr;
			w.Line(from, Add(to, Mul(Norm(path), 2)), true, tr);
			if (tr.startSolid || tr.allSolid || tr.fraction >= 1.0f || tr.normal.z >= FLOOR_Z)
				continue;
			if (w.Man(tr, b))
				continue; // a man by a corner is swept aside, not a wall
			return true;
		}
	}
	// nor may it swing a flank over a wall's end
	for (int side = -1; side <= 1; side += 2)
		if (!FlankHit(t, w, b.origin, b.yaw, side, b.pitch, b.roll) && FlankHit(t, w, b.origin, newYaw, side, b.pitch, b.roll))
			return true;
	return false;
}

// Hulls found in each other (a shove, a spawn, the other's own turn, a correction from the server) part: this one moves out of each
// by its share of the depth (by mass: all of it from a wreck), at most UNSTICK a second, never into the map.
inline void Unstick(const Type& t, World& w, Body& b, float dt, const Near* near)
{
	if (!near)
		return;
	const Hull a = HullOf(t, b.origin, b.yaw);
	V3 push = Make(0, 0, 0);
	for (int i = 0; i < near->n; i++)
	{
		if (Climbable(t, b, near->o[i]))
			continue;
		V3 out;
		const float d = Depth(a, HullOf(near->o[i]), out);
		if (d > 0)
			push = Add(push, Mul(out, d * OtherShare(t, near->o[i])));
	}
	const float length = Len(push), most = UNSTICK * dt;
	if (length < 0.001f)
		return;
	if (length > most)
		push = Mul(push, most / length);
	Trace hit;
	if (Blocked(t, w, b, b.origin, push, hit))
		push = Mul(push, hit.fraction);
	b.origin = Add(b.origin, push);
}

// One step's travel along the nose: up to what it meets, then along it (a wall met at a slant is slid along, and at a graze costs
// next to no speed). Another vehicle met is the same but for its mass: it takes its share of the loss head on, and the rest of the
// move into it, by this one's share, presses it on (World::Push: the server moves it). True when it hit something.
inline bool Travel(const Type& t, World& w, Body& b, float dt, const Near* near = nullptr)
{
	Unstick(t, w, b, dt, near);
	const V3 forward = Make(cosf(b.yaw * RAD), sinf(b.yaw * RAD), 0);
	const V3 move = Mul(forward, b.mo.speed * dt);
	Trace hit;
	int which = -1;
	bool blocked = Blocked(t, w, b, b.origin, move, hit);
	if (Len(move) > 0.001f && MeetOthers(t, b, b.origin, move, near, hit, which))
		blocked = true;
	if (!blocked)
	{
		b.origin = Add(b.origin, move);
		return false;
	}
	V3 normal = Make(hit.normal.x, hit.normal.y, 0);
	normal = Len(normal) < 0.01f ? Mul(Norm(move), -1) : Norm(normal);
	w.Struck(hit, normal, b);
	const float before = fabsf(b.mo.speed);
	const float headOn = fabsf(Dot(Norm(move), normal));
	const float mass = which >= 0 ? OtherShare(t, near->o[which]) : 1.0f;
	float share = mass;
	// up to it, then what is left of the move along it
	b.origin = Add(b.origin, Mul(move, hit.fraction));
	V3 slide = Mul(move, 1 - hit.fraction);
	const float into = -Dot(slide, normal);
	slide = Sub(slide, Mul(normal, Dot(slide, normal)));
	// another vehicle met corner to corner, the two across each other by less than SLIP: it glances off, sideways away from it, by as
	// much of the move as that takes (two passing a hand's width too close slide by; they do not stop nose to nose)
	if (which >= 0)
	{
		const Hull a = HullOf(t, b.origin, b.yaw), o = HullOf(near->o[which]);
		const float lx = -normal.y, ly = normal.x; // across the face met
		const float d = (o.x - a.x) * lx + (o.y - a.y) * ly;
		const float across = Reach(a, lx, ly) + Reach(o, lx, ly) - fabsf(d);
		const float left = Len(Mul(move, 1 - hit.fraction));
		if (across > 0 && across < SLIP && left > 0.001f)
		{
			const float away = d > 0 ? -1.0f : 1.0f;
			slide = Make(lx * away * fminf(left, across + SKIN), ly * away * fminf(left, across + SKIN), 0);
			share *= (across / SLIP) * (across / SLIP); // a glance costs little
		}
	}
	b.mo.speed *= Scrub(1 - headOn * headOn * share, dt); // all of it into the wall head on, next to nothing at a graze
	Trace again;
	int other = -1;
	if (Len(slide) > 0.01f && !Blocked(t, w, b, b.origin, slide, again) && !MeetOthers(t, b, b.origin, slide, near, again, other))
		b.origin = Add(b.origin, slide);
	if (which >= 0 && !near->o[which].wreck && into > 0 && mass < 1)
		w.Push(near->o[which], Mul(normal, -into * (1 - mass)));
	w.Bumped(hit, before - fabsf(b.mo.speed));
	return true;
}

// A body pressed along `by` by another vehicle (`pusher`, left out: it is behind the push): up to what it meets, the map or a third
// vehicle, with no slide; its heading and speed are its own.
inline void Nudge(const Type& t, World& w, Body& b, const V3& by, int pusher)
{
	if (!(Len(by) > 0.001f))
		return;
	Near list;
	Gather(t, w, b.origin, Len(by), list);
	int n = 0;
	for (int i = 0; i < list.n; i++)
		if (list.o[i].ent != pusher)
			list.o[n++] = list.o[i];
	list.n = n;
	Trace hit;
	int which = -1;
	Blocked(t, w, b, b.origin, by, hit);
	MeetOthers(t, b, b.origin, by, n ? &list : nullptr, hit, which);
	b.origin = Add(b.origin, Mul(by, hit.fraction));
}

// Four traces down set the height, the pitch and the roll; with none on ground it falls. Returns how hard it landed (0: it did not).
inline float Settle(const Type& t, World& w, Body& b, float dt, const Near* near = nullptr)
{
	float along[4], across[4];
	GroundPoints(t, along, across);
	const float c = cosf(b.yaw * RAD), s = sinf(b.yaw * RAD);
	float ground[4];
	bool touching[4];
	for (int i = 0; i < 4; i++)
	{
		const float x = b.origin.x + along[i] * c - across[i] * s, y = b.origin.y + along[i] * s + across[i] * c;
		const float from = (b.ground[i] > b.origin.z ? b.ground[i] : b.origin.z) + t.maxStep + 2;
		Trace tr;
		w.Line(Make(x, y, from), Make(x, y, from - t.maxStep - 2 - 72), false, tr);
		touching[i] = tr.fraction < 1 && !tr.startSolid && !tr.allSolid;
		ground[i] = touching[i] ? tr.end.z : b.origin.z;
		// a set piece it drives over is ground under a point on it
		for (int k = 0; near && k < near->n; k++)
		{
			const Other& o = near->o[k];
			const float top = o.origin.z + o.height;
			if (Climbable(t, b, o) && top <= from && (!touching[i] || top > ground[i]) && OnFootprint(o, x, y))
			{
				touching[i] = true;
				ground[i] = top;
			}
		}
	}
	float floor = b.origin.z;
	const int n = Floor(t, ground, touching, floor, b.toPitch, b.toRoll);
	float z = b.origin.z;
	const float landed = FallStep(z, b.fall, n > 0, floor, dt);
	b.grounded = n > 0 && z <= floor + 1;
	if (landed > 350)
	{
		b.mo.speed *= 0.8f;
		w.Landed(landed);
	}
	const float ease = dt > 0 ? Clamp(dt * 8, 0, 1) : 1;
	if (n == 0) // in the air it levels, slowly
		b.toPitch = b.toRoll = 0;
	b.pitch += (b.toPitch - b.pitch) * ease * (n == 0 ? 0.3f : 1.0f);
	b.roll += (b.toRoll - b.roll) * ease * (n == 0 ? 0.3f : 1.0f);
	for (int i = 0; i < 4; i++)
		b.ground[i] = touching[i] ? ground[i] : z;
	b.origin.z = z;
	return landed;
}

// A body put down at a place (a spawn): the ground under it, the tilt at once.
inline void Place(const Type& t, World& w, Body& b, const V3& origin, float yaw)
{
	b = Body();
	b.origin = origin;
	b.yaw = Mod360(yaw);
	for (float& g : b.ground)
		g = origin.z;
	Settle(t, w, b, 0);
}

// Enemy sentries run over (h9_vehicle_calc.h SentryGives): one near the hull is let through by the step's traces while the vehicle is fast
// enough for it; the step whose travel takes the hull into it destroys it and costs the speed, once. Both ends come to the same from the
// same body, so the driver is not pulled back: a sentry the hull was in at a step's start costs nothing more.
struct SentryRun
{
	Other o[8];
	bool in[8];
	int n = 0;
	// near: the Others of the step; a sandbag line gone through is taken out of them
	void Begin(const Type& t, World& w, const Body& b, float dt, Near& others)
	{
		const float move = fabsf(b.mo.speed) * dt;
		Other near[8];
		const int found = w.Sentries(b.origin, sqrtf(t.length * t.length + t.width * t.width) * 0.5f + move + 48.0f, near, 8);
		const Hull a = HullOf(t, b.origin, b.yaw);
		for (int i = 0; i < found && i < 8; i++)
		{
			V3 out;
			const bool gives = near[i].bags ? SandbagGives(t.mass, b.mo.speed) : SentryGives(t.mass, b.mo.speed);
			const bool inside = Depth(a, HullOf(near[i]), out) > 0 && (!near[i].bags || t.mass >= CRUSH_HEAVY);
			if (!(gives || (inside && !w.SentryStays())) || Depth(a, HullOf(near[i]), out, move + LEAD + 8) <= 0)
				continue;
			w.PassSentry(near[i]);
			for (int k = 0; near[i].bags && k < others.n; k++)
				if (others.o[k].ent == near[i].ent)
				{
					for (int m = k + 1; m < others.n; m++)
						others.o[m - 1] = others.o[m];
					others.n--;
					break;
				}
			o[n] = near[i];
			in[n++] = inside;
		}
	}
	void End(const Type& t, World& w, Body& b, float speed)
	{
		if (!n)
			return;
		const Hull a = HullOf(t, b.origin, b.yaw);
		for (int i = 0; i < n; i++)
		{
			V3 out;
			if (Depth(a, HullOf(o[i]), out) <= 0)
				continue;
			w.RunOver(o[i], speed);
			if (!in[i])
				b.mo.speed *= SentryKeep(t.mass);
		}
		w.PassedAll();
	}
};

// One step: the handling, the turn, the travel, the ground. `top` is the design's top speed.
inline void DriveStep(const Type& t, World& w, Body& b, const Input& in, float top, float dt)
{
	if (!(dt > 0))
		return;
	const float turn = Step(t, top, b.mo, in, b.pitch, b.grounded, in.stalled, dt);
	Near list;
	const Near* near = Gather(t, w, b.origin, fabsf(b.mo.speed) * dt, list);
	SentryRun run;
	run.Begin(t, w, b, dt, list);
	const float speed = b.mo.speed;
	if (fabsf(turn) > 0.0001f)
	{
		const float newYaw = Mod360(b.yaw + turn);
		if (!TurnBlocked(t, w, b, newYaw, near))
			b.yaw = newYaw;
		else if (t.drive == DRIVE_WHEELED)
			b.mo.speed *= Scrub(0.5f, dt);
	}
	w.Clear(b, dt);
	Travel(t, w, b, dt, near);
	w.Cleared();
	run.End(t, w, b, speed);
	Settle(t, w, b, dt, near);
}

// ---- the wire ----------------------------------------------------------------------------------------------------------------------

enum
{
	WIRE_GROUNDED = 1,
	WIRE_DEPLOYED = 2,
	WIRE_STALLED = 4, // the engine is out (stalled or overheated, 8.9.2, 8.9.5): no drive
	WIRE_TRACKS = 8   // and 16: TRACK_LEFT and TRACK_RIGHT, shot off (8.22)
};

struct Wire
{
	int tag = 0;
	int flags = 0;
	float x = 0, y = 0, z = 0, yaw = 0, speed = 0;
	int pitch = 0, roll = 0, toPitch = 0, toRoll = 0, steer = 0; // hundredths of a degree
	int fall = 0;                                                // quarters of a unit a second
	int ground[4] = {0, 0, 0, 0};                                // eighths of a unit, from z
	int top = 0;                                                 // eighths of a unit a second
};

inline int ToShort(float v)
{
	v = v < 0 ? v - 0.5f : v + 0.5f;
	return v < -32767 ? -32767 : (v > 32767 ? 32767 : (int)v);
}

inline Wire Pack(int tag, const Body& b, float top, bool deployed, bool stalled = false, int tracks = 0)
{
	Wire w;
	w.tag = tag;
	w.flags = (b.grounded ? WIRE_GROUNDED : 0) | (deployed ? WIRE_DEPLOYED : 0) | (stalled ? WIRE_STALLED : 0) | ((tracks & 3) * WIRE_TRACKS);
	w.x = b.origin.x;
	w.y = b.origin.y;
	w.z = b.origin.z;
	w.yaw = b.yaw;
	w.speed = b.mo.speed;
	w.pitch = ToShort(b.pitch * 100);
	w.roll = ToShort(b.roll * 100);
	w.toPitch = ToShort(b.toPitch * 100);
	w.toRoll = ToShort(b.toRoll * 100);
	w.steer = ToShort(b.mo.steer * 100);
	w.fall = ToShort(b.fall * 4);
	for (int i = 0; i < 4; i++)
		w.ground[i] = ToShort((b.ground[i] - b.origin.z) * 8);
	w.top = ToShort(top * 8);
	return w;
}

inline void Unpack(const Wire& w, Body& b, float& top, bool& deployed, bool* stalled = nullptr, int* tracks = nullptr)
{
	if (tracks)
		*tracks = (w.flags / WIRE_TRACKS) & 3;
	if (stalled)
		*stalled = (w.flags & WIRE_STALLED) != 0;
	b = Body();
	b.origin = Make(w.x, w.y, w.z);
	b.yaw = Mod360(w.yaw);
	b.mo.speed = w.speed;
	b.pitch = w.pitch / 100.0f;
	b.roll = w.roll / 100.0f;
	b.toPitch = w.toPitch / 100.0f;
	b.toRoll = w.toRoll / 100.0f;
	b.mo.steer = w.steer / 100.0f;
	b.fall = w.fall / 4.0f;
	for (int i = 0; i < 4; i++)
		b.ground[i] = w.z + w.ground[i] / 8.0f;
	b.grounded = (w.flags & WIRE_GROUNDED) != 0;
	top = w.top / 8.0f;
	deployed = (w.flags & WIRE_DEPLOYED) != 0;
}

// Whether two bodies are the same as far as the wire can tell (what the client had for a command against the server's word).
inline bool Same(const Body& a, const Body& b)
{
	return Len(Sub(a.origin, b.origin)) < 0.1f && fabsf(AngleDiff(a.yaw, b.yaw)) < 0.03f && fabsf(a.mo.speed - b.mo.speed) < 1.0f &&
		fabsf(a.mo.steer - b.mo.steer) < 0.05f && fabsf(a.pitch - b.pitch) < 0.05f && fabsf(a.roll - b.roll) < 0.05f &&
		fabsf(a.fall - b.fall) < 1.0f && a.grounded == b.grounded;
}

// ---- the tag ---------------------------------------------------------------------------------------------------------------------

const int TAG_MAX = 32767; // 1..TAG_MAX, round and round; 0 is "no tag"
inline int TagNext(int tag) { return tag >= TAG_MAX || tag < 1 ? 1 : tag + 1; }
// how many commands `newer` is after `older` (0..TAG_MAX-1)
inline int TagAhead(int newer, int older)
{
	const int d = newer - older;
	return d < 0 ? d + TAG_MAX : d;
}
inline float TagToCmd(int tag) { return tag / 8.0f; }
inline int TagOfCmd(float field)
{
	const int tag = (int)(field * 8.0f + 0.5f);
	return tag >= 1 && tag <= TAG_MAX ? tag : 0;
}

// ---- the driver's client ---------------------------------------------------------------------------------------------------------

const int PRED_RING = 256;       // commands kept (more than any wait for the server's word)
const int PRED_PARTS = 8;        // the engine runs a command longer than 50 ms in halves: at most eight
const float PRED_EASE = 0.1f;    // seconds a correction is eased over
const float PRED_SNAP = 256.0f;  // a correction farther than this is a teleport: shown at once

struct Shown
{
	V3 origin = {0, 0, 0};
	float yaw = 0, pitch = 0, roll = 0, steer = 0, speed = 0;
};

class Predictor
{
public:
	void Reset()
	{
		const int out = m_out;
		*this = Predictor();
		m_out = out; // the tags go on: a command still on its way from the seat before is never taken for a new one
	}
	// the tag of the command being made
	int NextTag()
	{
		m_out = TagNext(m_out);
		return m_out;
	}
	// the server's word: the body it had after the command `tag` (0: before any of this seat's)
	void Server(int tag, const Body& b, float top, bool deployed, bool stalled = false, int tracks = 0)
	{
		m_pendingTracks = tracks;
		m_pendingStalled = stalled;
		m_pending = true;
		m_pendingTag = tag;
		m_pendingBody = b;
		m_pendingTop = top;
		m_pendingDeployed = deployed;
	}
	// Takes the server's last word in. True when what it had for that command was not the server's, and it stepped again from there.
	bool Reconcile(const Type& t, World& w)
	{
		if (!m_pending)
			return false;
		m_pending = false;
		m_top = m_pendingTop;
		m_deployed = m_pendingDeployed;
		m_stalled = m_pendingStalled;
		m_tracks = m_pendingTracks;
		const int tag = m_pendingTag;
		const Body& server = m_pendingBody;
		if (!m_based)
		{
			m_based = true;
			m_acked = tag;
			m_now = server;
			m_err = Shown();
			return false;
		}
		// a word older than one already taken (the packets changed places on the way)
		if (m_acked != 0 && tag != m_acked && (tag == 0 || TagAhead(m_acked, tag) < PRED_RING))
			return false;
		m_acked = tag;
		Cmd* had = Find(tag);
		if (had)
			m_early = false; // the server has reached this seat's commands: no word is from before them any more
		if (had && Same(had->after, server))
			return false;
		if (!had && m_newest == 0 && Same(m_now, server))
			return false;
		// a word from before the first command stepped here (none of this seat's on the server yet, or one made before the server's
		// first word came): its body against the one that first command started from
		const bool early = !had && m_early && m_first != 0 && (tag == 0 || (TagAhead(m_first, tag) >= 1 && TagAhead(m_first, tag) < PRED_RING));
		if (early && Same(m_start, server))
			return false;
		const Body before = m_now;
		Body body = server;
		const bool mine = m_newest != 0 && (early ? TagAhead(m_newest, m_first) < PRED_RING : (tag != 0 && TagAhead(m_newest, tag) < PRED_RING));
		if (!mine)
		{
			// nothing of mine follows it (a tag from before this seat, or the wait outran the ring): the server's body as it is
			for (Cmd& c : m_ring)
				c = Cmd();
			m_newest = m_first = 0;
			m_early = true;
		}
		else if (early || tag != m_newest)
		{
			int at = early ? m_first : TagNext(tag);
			for (int guard = 0; guard < PRED_RING; guard++)
			{
				Cmd* c = Find(at);
				if (c)
				{
					for (int i = 0; i < c->n; i++)
						DriveStep(t, w, body, InputOf(c->buttons, true, m_deployed, m_stalled, m_tracks), m_top, c->ms[i] * 0.001f);
					c->after = body;
				}
				if (at == m_newest)
					break;
				at = TagNext(at);
			}
		}
		else if (had)
			had->after = body;
		m_now = body;
		// what is shown stays where it was and eases to the new body
		m_err.origin = Add(m_err.origin, Sub(before.origin, body.origin));
		m_err.yaw += AngleDiff(before.yaw, body.yaw);
		m_err.pitch += before.pitch - body.pitch;
		m_err.roll += before.roll - body.roll;
		m_err.steer += before.mo.steer - body.mo.steer;
		m_err.speed += before.mo.speed - body.mo.speed;
		if (Len(m_err.origin) > PRED_SNAP)
			m_err = Shown();
		m_corrections++;
		return true;
	}
	// A command's first run (each half of a long one): the vehicle moves at once. Nothing before the server's first word.
	void Run(const Type& t, World& w, int tag, int msec, int buttons)
	{
		Reconcile(t, w);
		if (!m_based || tag < 1 || tag > TAG_MAX || msec <= 0)
			return;
		Cmd& c = m_ring[tag % PRED_RING];
		if (c.tag != tag)
		{
			c = Cmd();
			c.tag = tag;
			c.buttons = buttons;
		}
		if (c.n < PRED_PARTS)
			c.ms[c.n++] = (unsigned char)(msec > 255 ? 255 : msec);
		if (m_first == 0)
		{
			m_first = tag;
			m_start = m_now;
		}
		DriveStep(t, w, m_now, InputOf(buttons, true, m_deployed, m_stalled, m_tracks), m_top, msec * 0.001f);
		c.after = m_now;
		m_newest = tag;
		m_runs++;
	}
	// a frame went by: the correction eases out
	void Ease(float dt)
	{
		if (!(dt > 0))
			return;
		const float keep = expf(-dt / PRED_EASE);
		m_err.origin = Mul(m_err.origin, keep);
		m_err.yaw *= keep;
		m_err.pitch *= keep;
		m_err.roll *= keep;
		m_err.steer *= keep;
		m_err.speed *= keep;
	}
	bool Based() const { return m_based; }
	const Body& Now() const { return m_now; }
	// what the driver sees: the body it has, with what is left of the last corrections
	Shown Show() const
	{
		Shown s;
		s.origin = Add(m_now.origin, m_err.origin);
		s.yaw = Mod360(m_now.yaw + m_err.yaw);
		s.pitch = m_now.pitch + m_err.pitch;
		s.roll = m_now.roll + m_err.roll;
		s.steer = m_now.mo.steer + m_err.steer;
		s.speed = m_now.mo.speed + m_err.speed;
		return s;
	}
	float Top() const { return m_top; }
	bool Deployed() const { return m_deployed; }
	int Corrections() const { return m_corrections; }
	int Runs() const { return m_runs; }
	int Waiting() const { return m_newest && m_acked ? TagAhead(m_newest, m_acked) : 0; } // commands the server has not answered

private:
	struct Cmd
	{
		int tag = 0;
		int n = 0;
		unsigned char ms[PRED_PARTS] = {};
		int buttons = 0;
		Body after;
	};
	Cmd* Find(int tag)
	{
		if (tag < 1 || tag > TAG_MAX)
			return nullptr;
		Cmd& c = m_ring[tag % PRED_RING];
		return c.tag == tag && c.n > 0 ? &c : nullptr;
	}
	Cmd m_ring[PRED_RING];
	int m_out = 0, m_first = 0, m_newest = 0, m_acked = 0;
	bool m_based = false, m_pending = false, m_early = true;
	int m_pendingTag = 0;
	Body m_pendingBody, m_now, m_start;
	float m_pendingTop = 400, m_top = 400;
	bool m_pendingDeployed = false, m_deployed = false;
	bool m_pendingStalled = false, m_stalled = false; // the engine out (the wire's WIRE_STALLED)
	int m_pendingTracks = 0, m_tracks = 0; // shot off (WIRE_TRACKS)
	Shown m_err;
	int m_corrections = 0, m_runs = 0;
};

// ---- everyone else's view of a vehicle -------------------------------------------------------------------------------------------

// A vehicle moves when its driver's commands arrive, not at an even beat, and the engine draws such an entity where the last
// packet had it. Track keeps the last places with the time each came and gives the place a little earlier, between two of them.
const int TRACK_KEEP = 32; // a tenth of a second of them and more at any rate a host sends his own game (8 were 0.08 s at 100 a second)
const float TRACK_JUMP = 400.0f; // farther than this between two packets is a teleport: nothing is drawn in between

struct Track
{
	struct At
	{
		double time = 0;
		V3 origin = {0, 0, 0};
		float angles[3] = {0, 0, 0};
	};
	At at[TRACK_KEEP];
	int n = 0, head = 0; // head: the newest

	void Reset() { n = 0, head = 0; }
	double Newest() const { return n ? at[head].time : -1.0; }
	void Put(double time, const V3& origin, const float angles[3])
	{
		if (n && time == at[head].time)
			return;
		if (n && (time < at[head].time || Len(Sub(origin, at[head].origin)) > TRACK_JUMP))
			Reset();
		head = n ? (head + 1) % TRACK_KEEP : 0;
		at[head].time = time;
		at[head].origin = origin;
		for (int i = 0; i < 3; i++)
			at[head].angles[i] = angles[i];
		if (n < TRACK_KEEP)
			n++;
	}
	// The place at `time`: between the two packets round it, the oldest before them all, the newest after them all. False: none.
	bool Read(double time, V3& origin, float angles[3]) const
	{
		if (!n)
			return false;
		const At* newer = &at[head];
		const At* older = newer;
		for (int i = 1; i < n && time < newer->time; i++)
		{
			older = &at[(head - i + TRACK_KEEP * 2) % TRACK_KEEP];
			if (time >= older->time)
				break;
			newer = older;
		}
		float f = 1;
		if (older != newer && newer->time > older->time)
			f = Clamp((float)((time - older->time) / (newer->time - older->time)), 0, 1);
		else if (time < newer->time)
			f = 1, older = newer;
		origin = Add(older->origin, Mul(Sub(newer->origin, older->origin), f));
		for (int i = 0; i < 3; i++)
			angles[i] = older->angles[i] + AngleDiff(newer->angles[i], older->angles[i]) * f;
		return true;
	}
};

// ---- the turret on its layer's screen ----------------------------------------------------------------------------------------------

// The server turns the turret toward where its layer looks, at the type's rates; it hears where he looks a ping late and he sees its
// answer later still. On his own screen the same rule runs at once, from what he sees: `shown` steps toward the aim, and is kept
// within what the server's turret could be behind by (three tenths of a second of turning and a little), so the two never part.
inline void TurretFollow(const Type& t, Turret& shown, const Turret& server, float wantYaw, float wantPitch, float dt)
{
	TurretStepOf(t, shown, wantYaw, wantPitch, dt);
	const float slackYaw = t.traverse * 0.3f + 3, slackPitch = t.elevate * 0.3f + 2;
	const float dy = AngleDiff(shown.yaw, server.yaw);
	if (fabsf(dy) > slackYaw)
		shown.yaw = Wrap180(server.yaw + (dy > 0 ? slackYaw : -slackYaw));
	const float dp = shown.pitch - server.pitch;
	if (fabsf(dp) > slackPitch)
		shown.pitch = server.pitch + (dp > 0 ? slackPitch : -slackPitch);
}

} // namespace h9veh
