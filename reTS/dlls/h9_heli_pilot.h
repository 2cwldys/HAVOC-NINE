/***
*  h9_heli_pilot.h -- the AI that flies a Strategy helicopter or gunship (docs/STRATEGY.txt 8.11.8).
*
*  No engine here. The server (dlls/h9_heli_server.h, CH9Vehicle::AirPilotDrive) and the test (dlls/tests/heli_pilot_test.cpp) run this
*  one file. The pilot has a player's controls and nothing else: W, S, A, D, jump, duck and where he looks, and they go through the very
*  step a player's commands take (h9_heli_move.h FlyStep). So he has the machine's inertia, its ceiling and its fence, and he breaks it
*  when he flies it into something.
*
*  WHAT HE IS TOLD (FlyTo): a place, and what to do there:
*    FLY_GO       hover over it
*    FLY_LAND     put it down there: on the very spot (a Helipad), or, given a radius, on the nearest ground in it that is flat, dry,
*                 open above and free of vehicles, buildings and men
*    FLY_CIRCLE   fly round it at a radius; with `attack` he turns in now and then, flies at it with his nose on it (the rocket pods'
*                 run) and breaks off before he is over it
*  WHAT HE LOOKS AT, several times a second: the ground and roofs under the way ahead, in three lanes as wide as the rotor (lines down
*  from over the highest he may fly), so that he climbs before a hill or a tower, slows down when the climb needs longer than the way,
*  and turns aside where it is higher than he can go; what is over the rotor; the other vehicles and aircraft near him (of two that
*  meet, the one with the lower number passes over the other, which waits).
*  STATES: the ground pilot's (h9_vehicle_drive.h): DRIVE on his way (circling too), ARRIVED (hovering there, or landed), HOLD (told to
*  stay: he hovers, or stays on the ground), STUCK (no way on: he hovers), NOWAY (nowhere to land: he hovers).
***/
#pragma once

#include "h9_heli_move.h"
#include "h9_vehicle_drive.h"

namespace h9heli
{

enum
{
	FLY_GO,
	FLY_LAND,
	FLY_CIRCLE
};

// where he is in it
enum
{
	FLYS_GROUND,  // on the skids
	FLYS_CLIMB,   // up from the ground, before he goes anywhere
	FLYS_WAY,     // on the way
	FLYS_SPOT,    // near the goal, looking for ground to land on
	FLYS_OVER,    // to the point over the spot
	FLYS_DOWN,    // coming down on it
	FLYS_ROUND,   // circling
	FLYS_RUN,     // the nose on the target, at it
	FLYS_HOVER
};

const float FLY_LOOK = 0.15f;       // seconds between two looks ahead
const float FLY_CLEAR = 380.0f;     // he flies this far over what is under his way
const float FLY_LEAST = 170.0f;     // and passes nothing nearer than this
const float FLY_OVER_CEILING = 250.0f; // how far into the thin air he goes (h9_heli_move.h: he can hover 1,000 up in it)
const float FLY_ARRIVE = 220.0f;
const float FLY_TAKEOFF = 260.0f;   // straight up this far first
const float FLY_SPOT_FLAT = 34.0f;  // a landing place's ground differs no more than this under him
const float FLY_SPOT_FREE = 300.0f; // and nothing stands this near its middle
const float FLY_STUCK = 25.0f;      // seconds with no headway
const float FLY_RADIUS = 1300.0f;   // the circle, unless told
const float FLY_RUN_RADIUS = 1700.0f, FLY_RUN_TO = 720.0f; // the circle of one that makes runs, unless told; a run breaks off here
const float FLY_RUN_GAP = 9.0f;     // seconds between two
const float FLY_MOST = 1000.0f;     // the speed he asks at the most
const float FLY_CIRCLE_SPEED = 430.0f;

struct FlySense
{
	virtual ~FlySense() {}
	virtual World& Ways() = 0;                                  // the map with its buildings, and the vehicles (World::Others)
	virtual bool Wet(const V3& at) = 0;
	virtual bool Men(const V3& at, float reach) { return false; } // men on foot within `reach` of a place on the ground
};

struct FlyPilot
{
	int state = h9veh::PILOT_OFF, mode = FLY_GO, stage = FLYS_HOVER;
	V3 goal = {0, 0, 0};
	float arrive = FLY_ARRIVE, share = 1, radius = FLY_RADIUS;
	bool attack = false;
	int ent = 0;                 // his machine's own number (the order of way)
	float height = 0;            // he keeps this much over the target when circling, at least
	float clock = 0, left = 0;   // seconds since he was told; the way left, across the ground
	// the last look
	float nextLook = 0;
	float top = -1e9f;           // the highest under his way (ground, roofs) as far as he looks
	float here = -1e9f;          // and under himself
	float vmost = FLY_MOST;      // no faster: he has to climb first
	bool blocked = false;        // higher than he may fly
	bool lid = false;            // something is over the rotor
	bool wait = false;           // another aircraft goes first
	float bend = 0, bendUntil = -1; // he goes this many degrees off his course, round something
	V3 peak = {0, 0, 0};         // the highest that stood up in his way: he stays over it until he has passed it
	bool havePeak = false;
	// headway
	float best = 1e9f, bestAt = 0;
	// the landing
	V3 spot = {0, 0, 0};
	bool haveSpot = false;
	int tries = 0, rounds = 0;   // places looked at; whole looks round without one
	float downFrom = 0;          // when he began to come down
	// the circle
	int turn = 1;                // 1 the target on his left, -1 on his right
	float nextRun = 0, runFrom = 0;
	float flewAt = 0;            // his clock when he last changed the stage
	// his controls
	int buttons = 0;
	float look = 0;              // where he looks, yaw
	int runs = 0, detours = 0;   // for the log
};

inline float Min2(float a, float b) { return a < b ? a : b; }
inline float FlyDist(const V3& a, const V3& b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y)); }

inline void FlyStage(FlyPilot& p, int stage)
{
	if (p.stage != stage)
		p.stage = stage, p.flewAt = p.clock;
}

// Told where to go. `radius`: FLY_LAND: how far from the goal he may put it down (0: there or nowhere); FLY_CIRCLE: the circle's.
inline void FlyTo(FlyPilot& p, int mode, const V3& goal, float arrive, float share, float radius, bool attack, bool grounded)
{
	const bool same = p.state == h9veh::PILOT_DRIVE && p.mode == mode && mode == FLY_CIRCLE && FlyDist(p.goal, goal) < 700; // the target moved a little: he goes on round it
	p.mode = mode;
	p.goal = goal;
	p.arrive = arrive > 60 ? arrive : FLY_ARRIVE;
	p.share = Clamp(share, 0.15f, 1);
	p.radius = mode == FLY_CIRCLE ? Clamp(radius > 0 ? radius : (attack ? FLY_RUN_RADIUS : FLY_RADIUS), 700, 4000) : Clamp(radius, 0, 2500);
	p.attack = attack;
	p.state = h9veh::PILOT_DRIVE;
	if (same)
		return;
	p.clock = 0;
	p.nextLook = 0;
	p.best = 1e9f;
	p.bestAt = 0;
	p.haveSpot = false;
	p.tries = p.rounds = 0;
	p.bend = 0;
	p.bendUntil = -1;
	p.havePeak = false;
	p.nextRun = 4;
	p.flewAt = 0;
	p.stage = grounded ? FLYS_GROUND : FLYS_WAY;
}

inline void FlyStop(FlyPilot& p, int state)
{
	p.state = state;
	p.stage = FLYS_HOVER;
}

// The highest solid thing under a point, looked for from `from` down (then from `lower`, under a low sky). False: it is solid all the
// way: a cliff, or the map's outside.
inline bool FlyTop(World& w, float x, float y, float from, float lower, float& top)
{
	const float starts[2] = {from, lower};
	for (int i = 0; i < 2; i++)
	{
		if (i && lower >= from)
			break;
		Trace tr;
		w.Line(Make(x, y, starts[i]), Make(x, y, starts[i] - 9000), true, tr);
		if (tr.startSolid || tr.allSolid)
			continue;
		top = tr.fraction >= 1 ? starts[i] - 9000 : tr.end.z;
		return true;
	}
	return false;
}

// One thing under or in the way at a point `d` along it: into the highest, and the speed that leaves the time to climb over it. False: it is
// higher than he may fly.
inline bool FlyOver(FlyPilot* p, const Spec& s, const V3& at, float x, float y, bool open, float z, float d, float most, float& top, float& vmost)
{
	if (!open || z + FLY_LEAST > most)
	{
		if (d <= 0)
			return true;
		vmost = Min2(vmost, Max(0, (d - 550) * 0.45f)); // he comes near it only slowly, and stops before it
		return false;
	}
	top = Max(top, z);
	if (p && d > 300 && z > at.z - FLY_CLEAR && (!p->havePeak || z >= p->peak.z))
		p->peak = Make(x, y, z), p->havePeak = true;
	const float need = z + FLY_LEAST - at.z;
	if (need > 0 && d > 0)
		vmost = Min2(vmost, Max(0, d - s.rotorRadius - 60) / (need / 380 + 0.9f));
	return true;
}

// What lies under a course from `at` along `yaw`: the highest of it into `top`, how fast he may go to be over it in time into `vmost`.
// False: some of it is higher than he may fly. Points looked at from above, and between them lines ahead at his height and below his
// skids, so that no tower stands in a gap. What stands up is kept in mind (`p`) until he has passed it.
inline bool FlyCourse(FlyPilot* p, World& w, const Spec& s, const V3& at, float yaw, float reach, float most, float& top, float& vmost)
{
	static const float steps[13] = {-240, -120, 0, 120, 240, 440, 700, 1000, 1400, 1900, 2500, 3200, 4000}; // (behind him too: his tail has to be past it)
	const float c = cosf(yaw * RAD), sn = sinf(yaw * RAD), lane = (s.rotorRadius + 30) / 2;
	bool open = true;
	for (float d : steps)
	{
		if (d > reach && d > 0)
			break;
		for (int side = -2; side <= 2; side += d > 240 ? 2 : 1)
		{
			const float x = at.x + c * d - sn * lane * side, y = at.y + sn * d + c * lane * side;
			float z = 0;
			const bool some = FlyTop(w, x, y, most + 300, at.z + 90, z);
			open = FlyOver(p, s, at, x, y, some, z, d, most, top, vmost) && open;
		}
	}
	for (int side = -2; side <= 2 && reach > 240; side++)
		for (int low = 0; low < 2; low++)
		{
			const V3 from = Make(at.x - sn * lane * side, at.y + c * lane * side, at.z + (low ? -FLY_LEAST : 60.0f));
			Trace tr;
			w.Line(from, Make(from.x + c * reach, from.y + sn * reach, from.z), true, tr);
			if (tr.startSolid || tr.fraction >= 1)
				continue;
			const float d = tr.fraction * reach;
			for (float in = 12; in < 100; in += 60)
			{
				const float x = from.x + c * (d + in), y = from.y + sn * (d + in);
				float z = 0;
				const bool some = FlyTop(w, x, y, most + 300, at.z + 90, z);
				open = FlyOver(p, s, at, x, y, some, z, d, most, top, vmost) && open;
			}
		}
	return open;
}

// Whether he can put it down at a point: flat, dry, open above, nothing near. `ground` takes its height.
inline bool FlySpotOk(FlySense& sense, const Spec& s, const V3& at, float from, bool pad, float& ground)
{
	World& w = sense.Ways();
	if (!FlyTop(w, at.x, at.y, from, from, ground))
		return false;
	if (pad)
		return true;
	const V3 mid = Make(at.x, at.y, ground);
	if (sense.Wet(Make(at.x, at.y, ground + 6)) || sense.Men(mid, 200))
		return false;
	float lo = ground, hi = ground;
	for (int i = 0; i < 8; i++)
	{
		const float a = i * 45.0f * RAD, r = i & 1 ? 200.0f : 130.0f;
		float z;
		if (!FlyTop(w, at.x + cosf(a) * r, at.y + sinf(a) * r, from, from, z))
			return false;
		lo = Min2(lo, z);
		hi = Max(hi, z);
		if (hi - lo > FLY_SPOT_FLAT || (i & 1 && sense.Wet(Make(at.x + cosf(a) * r, at.y + sinf(a) * r, z + 6))))
			return false;
	}
	Trace tr;
	for (int i = 0; i < 16; i++) // nothing small stands between those: the hull's box swept out to its corners, and round it
	{
		const float bz = hi + 36, a = i * 45.0f * RAD, r = i < 12 ? 100.0f : 215.0f;
		static const float cx[5] = {-1, 1, 1, -1, -1}, cy[5] = {-1, -1, 1, 1, -1};
		if (i < 8)
			w.Box(Make(at.x, at.y, bz), Make(at.x + cosf(a) * 215, at.y + sinf(a) * 215, bz), tr);
		else
			w.Box(Make(at.x + cx[i & 3] * r, at.y + cy[i & 3] * r, bz), Make(at.x + cx[(i & 3) + 1] * r, at.y + cy[(i & 3) + 1] * r, bz), tr);
		if (tr.startSolid || tr.fraction < 1)
			return false;
	}
	w.Box(Make(at.x, at.y, ground + 60), Make(at.x, at.y, Max(from, ground + 120)), tr); // open above
	if (tr.startSolid || tr.fraction < 1)
		return false;
	for (int i = 0; i < 8; i++) // the rotor's room
	{
		const float a = i * 45.0f * RAD;
		w.Line(Make(at.x, at.y, ground + s.rotorZ), Make(at.x + cosf(a) * FLY_SPOT_FREE, at.y + sinf(a) * FLY_SPOT_FREE, ground + s.rotorZ), true, tr);
		if (tr.startSolid || tr.fraction < 1)
			return false;
	}
	Other near[h9veh::MAX_OTHERS];
	const int n = w.Others(mid, FLY_SPOT_FREE, near, h9veh::MAX_OTHERS);
	for (int i = 0; i < n; i++)
		if (near[i].ent != 0 && FlyDist(near[i].origin, mid) < FLY_SPOT_FREE + Max(near[i].halfLength, near[i].halfWidth) && near[i].origin.z + near[i].height > ground + 6)
			return false;
	return true;
}

// Whether another vehicle stands on, or hangs over, the pad he wants.
inline bool FlyTaken(FlySense& sense, const V3& at)
{
	Other near[h9veh::MAX_OTHERS];
	const int n = sense.Ways().Others(at, 60, near, h9veh::MAX_OTHERS);
	for (int i = 0; i < n; i++)
		if (near[i].mass < h9veh::WRECK_MASS && FlyDist(near[i].origin, at) < 260 && near[i].origin.z + near[i].height > at.z + 24 && !near[i].wreck && near[i].side)
			return true;
	return false;
}

// A look: the way ahead, over him, the others.
inline void FlyLook(FlyPilot& p, const Spec& s, const Env& env, const Body& b, FlySense& sense, float course, float want)
{
	World& w = sense.Ways();
	const float most = env.ceiling + FLY_OVER_CEILING, speed = sqrtf(b.vel.x * b.vel.x + b.vel.y * b.vel.y);
	p.top = p.here = -1e9f;
	p.vmost = FLY_MOST;
	float v = FLY_MOST;
	const float drift = speed > 60 ? atan2f(b.vel.y, b.vel.x) / RAD : b.yaw;
	FlyCourse(&p, w, s, b.origin, drift, 0, most, p.here, v);
	p.top = p.here;
	const float reach = Min2(Max(900, speed * 1.4f + speed * speed / 380), Max(want, 420)); // as far as he needs to stop
	const float bent = p.clock < p.bendUntil ? p.bend : 0;
	p.blocked = false;
	if (want > 60)
	{
		if (!FlyCourse(&p, w, s, b.origin, course + bent, reach, most, p.top, p.vmost))
		{
			// higher than he may fly: the smallest turn aside that is open, on the side he took before
			const float first = p.bend < 0 ? -1.0f : 1.0f;
			bool found = false;
			for (float off = 25; off <= 150 && !found; off += 25)
				for (int k = 0; k < 2 && !found; k++)
				{
					const float turn = off * (k ? -first : first);
					float t = p.here, m = FLY_MOST;
					if (FlyCourse(nullptr, w, s, b.origin, course + turn, Max(reach, 1000), most, t, m))
						found = true, p.bend = turn, p.bendUntil = p.clock + 2.5f, p.top = t, p.vmost = m, p.detours++;
				}
			p.blocked = !found;
		}
	}
	// along the way he truly drifts, when that is another one
	if (speed > 200)
	{
		if (fabsf(AngleDiff(drift, course + bent)) > 25)
			FlyCourse(&p, w, s, b.origin, drift, speed * 2, most, p.top, p.vmost);
	}
	if (p.havePeak)
	{
		const float c = cosf(drift * RAD), sn = sinf(drift * RAD), dx = p.peak.x - b.origin.x, dy = p.peak.y - b.origin.y;
		const float ahead = dx * c + dy * sn, aside = fabsf(-dx * sn + dy * c);
		if (ahead < -350 || aside > 700 || (speed < 60 && FlyDist(p.peak, b.origin) > 1200))
			p.havePeak = false;
		else if (want > 60)
			p.top = Max(p.top, p.peak.z);
	}
	// over the rotor
	Trace tr;
	w.Line(Add(b.origin, Make(0, 0, s.rotorZ)), Add(b.origin, Make(0, 0, s.rotorZ + 170)), true, tr);
	p.lid = tr.startSolid || tr.fraction < 1;
	// other aircraft: the lower number passes over the higher, which waits for it
	p.wait = false;
	Other near[h9veh::MAX_OTHERS];
	const int n = w.Others(b.origin, 3000, near, h9veh::MAX_OTHERS);
	for (int i = 0; i < n; i++)
	{
		const Other& o = near[i];
		float ground = o.origin.z;
		if (o.wreck || !o.side || o.ent == p.ent)
			continue;
		if (!FlyTop(w, o.origin.x, o.origin.y, o.origin.z + 40, o.origin.z + 40, ground) || o.origin.z - ground < 60)
			continue; // it stands: the ground's own look has it (a building) or he is far over it
		if (fabsf(o.origin.z - b.origin.z) > 420)
			continue;
		if (p.ent < o.ent)
			p.top = Max(p.top, o.origin.z + o.height - FLY_CLEAR + 260);
		else if (FlyDist(o.origin, b.origin) < 1300)
			p.wait = true;
	}
}

// The keys that give a velocity across the ground (world), his nose where it is. The lean he has now tells where the speed will be when a
// new one takes hold.
inline int FlyKeys(const Body& b, float vx, float vy)
{
	const float c = cosf(b.yaw * RAD), sn = sinf(b.yaw * RAD);
	const float wa = vx * c + vy * sn, wl = -vx * sn + vy * c;
	const float soon = 0.45f;
	const float va = b.vel.x * c + b.vel.y * sn - G * tanf(b.pitch * RAD) * soon, vl = -b.vel.x * sn + b.vel.y * c - G * tanf(b.roll * RAD) * soon;
	const float big = Max(fabsf(wa), fabsf(wl));
	const float band = 22 + big * 0.05f;
	int keys = 0;
	if (wa - va > band)
		keys |= BTN_FORWARD;
	else if (va - wa > band && wa < 40) // (from speed no key brakes as hard)
		keys |= wa < -40 || va - wa > 3 * band ? BTN_BACK : 0;
	if (wl - vl > band)
		keys |= BTN_MOVELEFT;
	else if (vl - wl > band)
		keys |= BTN_MOVERIGHT;
	return keys;
}

// The keys that take him to a height and keep him there.
inline int FlyHeightKeys(const FlyPilot& p, const Body& b, float z)
{
	const float soon = b.origin.z + b.vel.z * 0.45f;
	if (soon < z - 25 && !p.lid)
		return BTN_JUMP;
	if (soon > z + 90)
		return BTN_DUCK;
	return 0;
}

// The speed from which he can stop in a distance.
inline float FlyBrake(float d) { return sqrtf(2 * 190.0f * Max(0, d)); }

// One step of his: the keys and the look, into p.buttons and p.look. `rockets`: the pods have some.
inline void FlyPilotStep(FlyPilot& p, const Spec& s, const Env& env, const Body& b, FlySense& sense, bool rockets, float dt)
{
	using namespace h9veh;
	p.clock += dt;
	p.buttons = 0;
	const float most = env.ceiling + FLY_OVER_CEILING;
	if (p.state != PILOT_DRIVE)
	{
		p.left = 0;
		if (b.grounded)
			return; // on the ground, the rotor turns: he waits
		// he keeps his place, over what is under him
		if (p.clock >= p.nextLook)
		{
			p.nextLook = p.clock + FLY_LOOK * 2;
			FlyLook(p, s, env, b, sense, b.yaw, 0);
		}
		p.look = p.look > 0 ? p.look : b.yaw;
		const float low = p.here + FLY_LEAST + 60;
		p.buttons = FlyKeys(b, 0, 0) | (b.origin.z < low ? FlyHeightKeys(p, b, low) : 0);
		return;
	}
	V3 goal = p.goal; // inside the map's fence
	for (int i = 0; i < 2; i++)
	{
		float& v = i ? goal.y : goal.x;
		if (env.fence[i] > -FENCE_NONE)
			v = Max(v, env.fence[i] + 150);
		if (env.fence[i + 2] < FENCE_NONE)
			v = Min2(v, env.fence[i + 2] - 150);
	}
	const float d = FlyDist(b.origin, goal);
	p.left = d;
	// ---- up from the ground
	if (b.grounded)
	{
		if (p.mode == FLY_LAND && p.stage == FLYS_DOWN)
		{
			p.state = PILOT_ARRIVED;
			p.stage = FLYS_GROUND;
			p.left = 0;
			return;
		}
		if (p.mode == FLY_LAND && d < Max(p.radius, 120.0f)) // he stands where he should
		{
			p.state = PILOT_ARRIVED;
			p.left = 0;
			return;
		}
		if (p.stage != FLYS_GROUND && p.stage != FLYS_CLIMB)
			FlyStage(p, FLYS_CLIMB);
		p.look = b.yaw;
		p.runFrom = b.origin.z; // where he took off
		FlyStage(p, FLYS_CLIMB);
		if (p.clock >= p.nextLook)
		{
			p.nextLook = p.clock + FLY_LOOK;
			FlyLook(p, s, env, b, sense, b.yaw, 0);
		}
		p.bestAt = p.clock;
		if (!p.wait && !p.lid)
			p.buttons = BTN_JUMP;
		return;
	}
	if (p.stage == FLYS_GROUND)
		FlyStage(p, FLYS_WAY);
	// ---- where he wants to be going
	float course = h9veh::Bearing(b.origin, goal), way = d, z, speed;
	const float vx = b.vel.x, vy = b.vel.y;
	float wantX = 0, wantY = 0;
	bool faces = false;
	V3 to = goal;
	if (p.stage == FLYS_OVER || p.stage == FLYS_DOWN)
	{
		to = p.spot;
		course = h9veh::Bearing(b.origin, to);
		way = FlyDist(b.origin, to);
	}
	if (p.mode == FLY_CIRCLE && p.stage != FLYS_CLIMB)
	{
		if (p.stage != FLYS_RUN)
		{
			if (d < p.radius + 500)
				FlyStage(p, FLYS_ROUND);
			else if (p.stage != FLYS_WAY)
				FlyStage(p, FLYS_WAY);
		}
		if (p.stage == FLYS_ROUND)
		{
			// round it: along the circle, and in or out to its radius
			const float out = h9veh::Bearing(goal, b.origin), off = Clamp((d - p.radius) / 500, -1, 1);
			course = out + p.turn * (90 + off * 70);
			way = 1500;
			p.left = 0;
			p.best = 1e9f;
			p.bestAt = p.clock;
			if (p.blocked)
				p.turn = -p.turn, p.blocked = false, p.nextLook = 0;
			if (p.attack && rockets && p.clock >= p.nextRun && d > Max(FLY_RUN_TO + 300, p.radius - 250))
			{
				p.runFrom = p.clock;
				p.runs++;
				FlyStage(p, FLYS_RUN);
			}
		}
		if (p.stage == FLYS_RUN)
		{
			course = h9veh::Bearing(b.origin, goal);
			way = d;
			faces = true;
			p.bestAt = p.clock;
			if (!p.attack || !rockets || d < FLY_RUN_TO || p.clock > p.runFrom + 9 || p.blocked)
			{
				p.nextRun = p.clock + FLY_RUN_GAP;
				FlyStage(p, FLYS_ROUND);
			}
		}
	}
	if (p.clock >= p.nextLook)
	{
		p.nextLook = p.clock + FLY_LOOK;
		FlyLook(p, s, env, b, sense, course, way);
	}
	if (p.clock < p.bendUntil && way > 500)
		course += p.bend;
	// ---- the height
	z = Max(p.top, p.here) + FLY_CLEAR + (p.ent % 3) * 100; // (not all at one height)
	if (p.mode == FLY_CIRCLE && p.stage != FLYS_WAY)
		z = Max(z, goal.z + (p.height > 0 ? p.height : 480));
	z = Min2(z, most);
	// ---- the speed
	speed = Min2(FLY_MOST * p.share, p.vmost);
	if (p.stage == FLYS_ROUND)
		speed = Min2(speed, FLY_CIRCLE_SPEED);
	else if (p.stage == FLYS_RUN)
		speed = Min2(speed, 430);
	else
		speed = Min2(speed, FlyBrake(way - (p.mode == FLY_CIRCLE ? p.radius * 0.6f : 0)));
	if (p.wait)
		speed = 0;
	if (p.stage == FLYS_CLIMB)
	{
		if (b.origin.z >= Min2(p.runFrom + FLY_TAKEOFF, most) || p.lid)
			FlyStage(p, FLYS_WAY);
		speed = 0;
		z = Max(z, Min2(p.runFrom + FLY_TAKEOFF + 40, most));
		p.bestAt = p.clock;
	}
	// ---- the end of the way
	const bool level = p.stage == FLYS_WAY || p.stage == FLYS_SPOT || p.stage == FLYS_OVER || p.stage == FLYS_HOVER;
	if (p.mode == FLY_GO && level && d < p.arrive)
	{
		if (sqrtf(vx * vx + vy * vy) < 120)
		{
			p.state = PILOT_ARRIVED;
			p.stage = FLYS_HOVER;
		}
		speed = Min2(speed, FlyBrake(d * 0.5f));
	}
	if (p.mode == FLY_LAND && level)
	{
		if (!p.haveSpot && d < p.radius + 900)
		{
			FlyStage(p, FLYS_SPOT);
			// a place or two a step, from the goal outward
			const float from = Max(b.origin.z, z) + 60;
			for (int k = 0; k < 2 && !p.haveSpot; k++)
			{
				V3 at = goal;
				if (p.radius > 0 && p.tries > 0)
				{
					const int ring = 1 + (int)((sqrtf(1 + 4 * (p.tries - 1) / 3.0f) - 1) / 2); // rings of 6, 12, 18 ...
					const int before = 3 * ring * (ring - 1);
					const float a = (p.tries - 1 - before) * (60.0f / ring) + ring * 17, r = ring * 170.0f;
					if (r > p.radius)
					{
						p.tries = 0;
						if (++p.rounds >= 3)
						{
							p.state = PILOT_NOWAY;
							p.stage = FLYS_HOVER;
							return;
						}
						break;
					}
					at.x += cosf(a * RAD) * r;
					at.y += sinf(a * RAD) * r;
				}
				p.tries++;
				float ground;
				const bool in = at.x > env.fence[0] && at.x < env.fence[2] && at.y > env.fence[1] && at.y < env.fence[3];
				if (in && FlySpotOk(sense, s, at, from, p.radius <= 0, ground))
				{
					p.spot = Make(at.x, at.y, ground);
					p.haveSpot = true;
				}
				else if (p.radius <= 0)
					break;
			}
			if (!p.haveSpot && p.radius <= 0 && p.tries > 40)
			{
				p.state = PILOT_NOWAY;
				p.stage = FLYS_HOVER;
				return;
			}
		}
		if (p.haveSpot && p.stage != FLYS_OVER)
		{
			FlyStage(p, FLYS_OVER);
			p.best = 1e9f;
			to = p.spot;
			course = h9veh::Bearing(b.origin, to);
			way = FlyDist(b.origin, to);
			speed = Min2(FLY_MOST * p.share, FlyBrake(way));
		}
		if (p.haveSpot)
		{
			p.left = way;
			const bool taken = p.radius <= 0 && FlyTaken(sense, p.spot);
			if (taken && way < 900)
			{
				speed = way < 700 ? -120.0f : 0; // the pad is taken: he waits beside it
				p.bestAt = p.clock;
			}
			else if (way < 45 && sqrtf(vx * vx + vy * vy) < 70)
			{
				float ground;
				if (FlySpotOk(sense, s, p.spot, b.origin.z + 40, p.radius <= 0, ground))
				{
					p.spot.z = ground;
					p.downFrom = p.clock;
					FlyStage(p, FLYS_DOWN);
				}
				else
				{
					p.haveSpot = false; // somebody stands there now
					FlyStage(p, FLYS_SPOT);
				}
			}
		}
	}
	if (p.stage == FLYS_DOWN)
	{
		// straight down on it; blown off it, he stops until he is over it again
		const float over = b.origin.z - p.spot.z;
		z = -1e9f;
		speed = Min2(140, way * 0.9f);
		if (way > (over > 220 ? 110.0f : 190.0f) && over > 90)
			z = b.origin.z;
		if (p.clock > p.downFrom + 25 || way > 420)
		{
			p.haveSpot = false; // it does not work here: up, and another place
			p.tries = p.radius > 0 ? p.tries : 0;
			FlyStage(p, FLYS_WAY);
			z = b.origin.z + 200;
		}
		p.bestAt = p.clock;
	}
	// ---- no headway: he gives it up
	if (p.stage != FLYS_CLIMB && p.stage != FLYS_ROUND && p.stage != FLYS_RUN && p.stage != FLYS_DOWN && !p.wait)
	{
		if (way < p.best - 120)
			p.best = way, p.bestAt = p.clock;
		if (p.clock > p.bestAt + FLY_STUCK)
		{
			p.state = PILOT_STUCK;
			p.stage = FLYS_HOVER;
		}
	}
	// ---- the controls
	wantX = cosf(course * RAD) * speed;
	wantY = sinf(course * RAD) * speed;
	if (faces)
		p.look = course;
	else if (p.stage == FLYS_ROUND || (way > 500 && p.stage != FLYS_CLIMB && p.stage != FLYS_DOWN))
		p.look = course;
	else if (!(p.look >= 0))
		p.look = b.yaw;
	p.buttons = FlyKeys(b, wantX, wantY);
	p.buttons |= p.stage == FLYS_DOWN && z < -1e8f ? BTN_DUCK : FlyHeightKeys(p, b, z);
}

} // namespace h9heli
