/***
*  h9_heli_move.h -- how a Strategy helicopter flies, and how its pilot's client predicts it (docs/STRATEGY.txt 8.11; the M4 spike).
*
*  No engine here. The server (dlls/h9_heli_server.h, a part of h9_vehicle.cpp), the pilot's client (cl_dll/h9_heli_pred.cpp) and the
*  test (dlls/tests/heli_test.cpp) all run this one file, as h9_vehicle_move.h is run for the ground vehicles, and it borrows that
*  file's map (World: a line, the large hull), its command tags and its Track:
*    - Spec: the numbers of a helicopter (lift, tilt, drag, the rotor, the body's probes, what a crash costs);
*    - Body: everything the flight carries from one step to the next (place, velocity, attitude and its rates, the collective,
*      the rotor's speed, whether it stands on its skids);
*    - Input: the pilot's keys and where he looks, as whole numbers, so that his client and the server step the very same thing;
*    - FlyStep: one step: the rotor's spool, the assist (what the keys ask becomes an attitude and a collective), lift along the
*      rotor's axis with ground effect, translational lift, the ceiling and settling with power, drag by the body's own axes,
*      the travel with what it meets, the skids on the ground, the rotor's tips. What it struck comes back as Events; what that
*      costs is DamageOf (the server's to apply: nothing of the damage is predicted);
*    - the wire: the server's word to the pilot (H9HeliSt), 62 bytes;
*    - Predictor: the pilot's client, by the ground vehicles' rule (a tag on every command, the body kept after each, the server's
*      word compared with it, the later commands stepped again when they differ, the difference eased out of what is shown).
*
*  THE CONTROLS (the assist: a helicopter anyone can fly with a mouse and a keyboard):
*    the mouse       looks; the nose turns to where he looks (yaw), at the type's rate
*    W / S           nose down / up: it flies forward / back
*    A / D           banks left / right: it slides sideways
*    jump / duck     up / down, at the type's climb and sink; with neither it keeps its height
*    no key          it brakes itself to a hover (the attitude leans against the drift)
*  Under the assist is a real, if small, flight model: nothing moves it but lift along the rotor's axis, gravity and drag. So it has
*  inertia, loses height in a hard bank, runs out of lift at the ceiling, settles in its own downwash when dropped straight down,
*  floats on the ground cushion and breaks when it is put down too hard.
*
*  THE MESSAGE (registered by the server; read by the pilot's client):
*    H9HeliSt  to the pilot, unreliable, twenty times a second in flight (five at rest):
*                short the tag of the last command of his the server stepped (0: none yet), byte flags (1 on its skids, 2 the
*                engine runs), 3 float the place, 3 float the velocity, 3 float yaw, pitch, roll, 3 float their rates,
*                float the collective, float the rotor, short the ceiling (whole units), byte the load (1/255)
*  THE LOOK rides usercmd_t::impact_position[1] (as the tag rides [0]): the view's yaw as a whole number 1..32767, / 8.
***/
#pragma once

#include "h9_vehicle_move.h"

namespace h9heli
{
using namespace h9veh;

// ---- the numbers of a helicopter ---------------------------------------------------------------------------------------------------

const float G = 800.0f;        // the map's gravity (sv_gravity's default, as the ground vehicles')
const float MAX_SUB = 0.016f;  // a step longer than this is flown in equal parts no longer than it
const int MAX_PROBES = 4;

struct Spec
{
	// lift
	float hoverCollective = 0.6f;  // the collective that holds an empty hover out of the ground cushion: full collective lifts 1 / this
	float collectiveTime = 0.22f;  // seconds the blades take to follow the collective asked (the lag is the height's inertia)
	float loadShare = 0.3f;        // a full load needs this much more collective to hover
	float spoolUp = 4.0f;          // seconds from a stopped rotor to its full speed, and back
	float spoolDown = 7.0f;
	float liftFrom = 0.6f;         // under this share of its speed the rotor lifts nothing; from here to full it lifts 0 to all
	float climb = 420.0f;          // jump: units a second up
	float sink = 360.0f;           // duck: down
	float heightGain = 3.0f;       // how hard the assist holds the vertical speed asked (1 / seconds)
	float flare = 0.35f;           // duck near the ground: the sink asked falls to this share of it at the ground (from the cushion's top)
	float windmill = 450.0f;       // engine out: sinking this fast along its axis turns the rotor at windmillMost of its speed
	float windmillMost = 0.92f;
	float windmillTime = 2.0f;     // seconds the sink takes to spin it up
	float windmillBlades = 0.85f;  // where the blades lie while it windmills, a share of the hover's collective
	float flareSpend = 0.15f;      // engine out, jump: the collective pulled over that spends the rotor's speed, this much a second for
	                               // each hover's worth over (one pull, just before the ground, to cushion the landing)
	// the cushion, the clean air, the ceiling, its own downwash
	float cushionHeight = 300.0f;  // ground effect reaches this high over the ground under it
	float cushionGain = 0.22f;     // and adds this share of lift at the ground
	float cleanFrom = 150.0f;      // translational lift: from this airspeed
	float cleanFull = 450.0f;      // to this one
	float cleanGain = 0.08f;       // it adds up to this share
	float ceilingFade = 1500.0f;   // above the ceiling the lift thins over this height
	float ceilingLoss = 0.6f;      // down to 1 - this share
	float washSink = 450.0f;       // settling with power: sinking faster than this along its own axis
	float washFull = 750.0f;       // (all of the loss by this)
	float washAir = 220.0f;        // with less airspeed than this across it
	float washLoss = 0.4f;         // it loses up to this share of lift
	// attitude
	float tiltForward = 27.0f;     // W: nose down, degrees
	float tiltBack = 20.0f;        // S
	float tiltSide = 26.0f;        // A, D
	float lowTilt = 0.25f;         // at the ground the keys' lean is this share of itself, whole from lowHeight up: it cannot dig
	float lowHeight = 150.0f;      // its nose in, and levels itself as it comes down
	float brakeLean = 0.07f;       // no key on an axis: degrees of lean against each unit a second of drift along it
	float attitude = 4.2f;         // how quickly the attitude follows (a critically damped spring, 1 / seconds)
	float yawFollow = 4.0f;        // the same for the nose after his look
	float yawRate = 115.0f;        // and the most it turns, degrees a second
	float bankInTurn = 0.00042f;   // degrees of bank for each (degree a second of turn x unit a second forward)
	float bankInTurnMax = 14.0f;
	// drag, by the body's own axes: a = -(k1 + k2 |v|) v
	float dragAhead1 = 0.10f, dragAhead2 = 0.00030f;
	float dragSide1 = 0.35f, dragSide2 = 0.00110f;  // the boom and the fin: it weathercocks into its flight
	float dragUp1 = 0.25f, dragUp2 = 0.00060f;      // the disc
	// the ground
	float skidGrip = 700.0f;       // units a second squared the skids scrub off, by the weight on them
	float standSpeed = 12.0f;      // under this, on its skids, it stands
	float settle = 9.0f;           // how quickly it takes the ground's tilt (1 / seconds)
	float floorNormal = 0.7f;      // a surface whose normal's z is at least this is ground
	// the body: boxes of the large hull (64 units cubed) along the fuselage and the rotor's tips, in model space; the origin is
	// under the skids at the middle
	int nProbes = 3;
	V3 probes[MAX_PROBES] = {{0, 0, 32}, {125, 0, 50}, {-150, 0, 72}, {0, 0, 0}};
	float rotorRadius = 230.0f;
	float rotorZ = 136.0f;
	float bounce = 0.25f;          // what a wall gives back of the speed into it
	float wallKeep = 0.85f;        // what it leaves of the speed along it
	float tipKick = 2600.0f;       // units a second squared a tip in the map shoves it away with
	float tipSpool = 0.6f;         // rotor speed a tip in the map costs, a second
	// what a crash costs (DamageOf)
	float landSafe = 300.0f;       // units a second down onto its skids it takes unhurt
	float landScale = 1.4f;        // damage for each unit a second over it
	float landFatal = 800.0f;      // and from here it is destroyed
	float settleHeight = 60.0f;    // and this high over the ground it touched it still comes to rest
	float landingSpeed = 200.0f;   // set down no faster than this over the ground, its nose or boom may touch first
	float uprightCos = 0.82f;      // the skids take it only this upright (35 degrees): else the ground is a wall
	float levelCos = 0.99f;        // the nose's or the boom's box on ground is the body lying on it only this level (8 degrees): a
	                               // belly on a roof's edge stands there; a nose that comes down first has struck
	float hitSafe = 110.0f;        // into a wall
	float hitScale = 2.2f;
	float hitFatal = 720.0f;
	float scrapeSafe = 240.0f;     // sliding on its skids faster than this
	float scrapeScale = 0.8f;      // damage a second for each unit a second over it
	float tipDamage = 420.0f;      // a second with a tip in the map, at full rotor speed
	// the map's fence (Env): the most it flies toward it is this much of the room left, a second, so that it slows and stops at it;
	// past it, it is brought back the same way
	float fenceGain = 0.6f;
	// two fans that tilt (8.11.9): the lift's axis leans ahead of the body by TiltOf, a share of what the body's own nose does, more the faster
	// it flies; its wings carry some of it then. All 0 a helicopter, whose disc is fixed to the body.
	bool fans = false;
	float fanSlow = 0, fanFast = 0; // degrees with the nose down as far as W takes it: from a stand, and at wingFull
	float fanBack = 0;              // with it up as far as S does
	float wingShare = 0;            // of its weight, on the wings at wingFull and over (half of it with duck held: it lets go of them)
	float wingFull = 900.0f;        // this fast along its nose
	float liftLeast = 0.5f;         // the assist never counts on less of the lift going straight up than this
	int type = TYPE_HELI;          // whose row (h9_vehicle_calc.h) its hull is
};

inline Spec GunshipSpec()
{
	Spec s;
	s.type = TYPE_GUNSHIP;
	s.dragAhead1 = 0.09f, s.dragAhead2 = 0.00024f; // sleeker: a tenth quicker
	s.attitude = 4.8f;
	s.yawFollow = 4.6f, s.yawRate = 130.0f;
	s.tiltForward = 28.0f, s.tiltSide = 28.0f;
	return s;
}
// The VTOL gunship (8.11.9): it hovers on its two fans and flies on its wings, level where a helicopter puts its nose down. Quicker than the
// gunship ahead, no better than it to the sides; it strikes with its ducts, not with a disc.
inline Spec VtolSpec()
{
	Spec s;
	s.type = TYPE_VTOL;
	s.hoverCollective = 0.52f;
	s.fans = true;
	s.fanSlow = 20.0f, s.fanFast = 49.0f, s.fanBack = 3.0f;
	s.wingShare = 0.62f, s.wingFull = 850.0f;
	s.liftLeast = 0.25f;
	s.tiltForward = 11.0f, s.tiltBack = 12.0f, s.tiltSide = 30.0f;
	s.brakeLean = 0.05f;
	s.attitude = 4.6f;
	s.yawFollow = 4.4f, s.yawRate = 120.0f;
	s.bankInTurn = 0.00050f, s.bankInTurnMax = 24.0f; // it leans into a turn, as what flies on wings does
	s.climb = 460.0f;
	s.dragAhead1 = 0.08f, s.dragAhead2 = 0.00024f;
	s.cleanGain = 0.0f;
	s.rotorRadius = 150.0f; // a duct's far side
	s.rotorZ = 88.0f;
	s.tipDamage = 260.0f;
	s.tipSpool = 0.25f;
	s.probes[1] = Make(140, 0, 52), s.probes[2] = Make(-150, 0, 80);
	return s;
}
inline const Spec& SpecOf(int type = TYPE_HELI)
{
	static const Spec s, gunship = GunshipSpec(), vtol = VtolSpec();
	return type == TYPE_GUNSHIP ? gunship : (type == TYPE_VTOL ? vtol : s);
}

// How far the fans lean ahead of the body's own upright, degrees (- back): by its nose and its speed along it, so nothing more is sent.
inline float TiltOf(const Spec& s, float pitch, float ahead)
{
	if (!s.fans)
		return 0;
	if (pitch >= 0)
		return -s.fanBack * Clamp(pitch / s.tiltBack, 0, 1);
	const float fast = Clamp(ahead / s.wingFull, 0, 1);
	return (s.fanSlow + (s.fanFast - s.fanSlow) * fast * fast) * Clamp(-pitch / s.tiltForward, 0, 1);
}

// What the map and the load ask of it this step (the server's; told to the pilot's client in the wire).
const float FENCE_NONE = 32767.0f;
struct Env
{
	float ceiling = 4000.0f; // the height (z) above which the lift thins
	float load = 0.0f;       // 0 empty .. 1 full
	// where the players' clip lets it fly: least x, least y, most x, most y; FENCE_NONE there is none
	float fence[4] = {-FENCE_NONE, -FENCE_NONE, FENCE_NONE, FENCE_NONE};
};

// ---- the body ----------------------------------------------------------------------------------------------------------------------

struct Body
{
	V3 origin = {0, 0, 0};                  // under the skids at the middle
	V3 vel = {0, 0, 0};                     // units a second, the world's
	float yaw = 0, pitch = 0, roll = 0;     // yaw 0..360; pitch nose up, roll left side up (the ground vehicles' own)
	float yawRate = 0, pitchRate = 0, rollRate = 0;
	float collective = 0;                   // 0..1, where the blades are
	float rotor = 0;                        // 0..1 of its speed
	bool grounded = true;                   // on its skids
	bool engine = false;                    // a pilot runs it (said back in the wire; the step takes it from the Input)
};

// ---- the pilot's keys ----------------------------------------------------------------------------------------------------------------

const int BTN_DUCK = 1 << 2; // in_buttons.h's IN_DUCK (the files that include this one assert it)

// the view's yaw as the command carries it: 1..LOOK_MAX round the circle, 0 "no look" (the nose stays)
const int LOOK_MAX = 32767;
inline int LookOfYaw(float yaw)
{
	const int q = 1 + (int)(Mod360(yaw) * ((LOOK_MAX - 1) / 360.0f));
	return q < 1 ? 1 : (q > LOOK_MAX ? LOOK_MAX : q);
}
inline float YawOfLook(int look) { return (look - 1) * (360.0f / (LOOK_MAX - 1)); }
inline float LookToCmd(int look) { return look / 8.0f; }
inline int LookOfCmd(float field)
{
	const int look = (int)(field * 8.0f + 0.5f);
	return look >= 1 && look <= LOOK_MAX ? look : 0;
}

struct Input
{
	int ahead = 0;  // 1 W, -1 S
	int left = 0;   // 1 A, -1 D
	int up = 0;     // 1 jump, -1 duck
	int look = 0;   // LookOfYaw, 0 none
	bool engine = false;
};

// What a command asks. `pilot`: somebody flies it; else nothing is asked and the rotor runs down. `engine` false: its engine is out
// (stalled, overheated): the pilot still has his stick, over a rotor that only windmills.
inline Input InputOf(int buttons, int look, bool pilot, bool engine = true)
{
	Input in;
	if (!pilot)
		return in;
	const bool ahead = (buttons & BTN_FORWARD) != 0, back = (buttons & BTN_BACK) != 0;
	const bool left = (buttons & BTN_MOVELEFT) != 0, right = (buttons & BTN_MOVERIGHT) != 0;
	const bool up = (buttons & BTN_JUMP) != 0, down = (buttons & BTN_DUCK) != 0;
	in.ahead = ahead == back ? 0 : (ahead ? 1 : -1);
	in.left = left == right ? 0 : (left ? 1 : -1);
	in.up = up == down ? 0 : (up ? 1 : -1);
	in.look = look >= 1 && look <= LOOK_MAX ? look : 0;
	in.engine = engine;
	return in;
}

// ---- what a step met -----------------------------------------------------------------------------------------------------------------

struct Events
{
	float landed = 0;  // the hardest it came down onto its skids, units a second
	float struck = 0;  // the hardest it went into anything else (a wall, a roof, the ground when not upright)
	float scraped = 0; // seconds x (units a second over scrapeSafe) it slid on its skids
	float tips = 0;    // seconds x rotor speed a tip was in the map
	V3 at = {0, 0, 0}; // where the hardest of them was
	V3 normal = {0, 0, 1};
	int ent = 0;
	bool fenced = false; // the map's fence held it back
	void Add(const Events& e)
	{
		fenced = fenced || e.fenced;
		if (e.landed > landed || e.struck > struck)
			at = e.at, normal = e.normal, ent = e.ent;
		landed = Max(landed, e.landed);
		struck = Max(struck, e.struck);
		scraped += e.scraped;
		tips += e.tips;
	}
};

// What a step's events cost the hull. `fatal`: it is destroyed whatever it had.
inline float DamageOf(const Spec& s, const Events& e, bool& fatal)
{
	fatal = e.landed >= s.landFatal || e.struck >= s.hitFatal;
	float d = 0;
	if (e.landed > s.landSafe)
		d += (e.landed - s.landSafe) * s.landScale;
	if (e.struck > s.hitSafe)
		d += (e.struck - s.hitSafe) * s.hitScale;
	d += e.scraped * s.scrapeScale;
	d += e.tips * s.tipDamage;
	return d;
}

// ---- the flight ----------------------------------------------------------------------------------------------------------------------

// A critically damped spring's exact step: x follows `target` at `omega`, with no overshoot, whatever the step's length.
inline void Follow(float& x, float& v, float target, float omega, float dt)
{
	const float d = x - target, e = expf(-omega * dt), t = (v + omega * d) * dt;
	x = target + (d + t) * e;
	v = (v - omega * t) * e;
}

// one axis of drag over a step, never past zero
inline float Dragged(float v, float k1, float k2, float dt) { return v / (1 + (k1 + k2 * fabsf(v)) * dt); }

// The share of full lift the rotor gives at this speed.
inline float RotorLift(const Spec& s, float rotor) { return Clamp((rotor - s.liftFrom) / (1 - s.liftFrom), 0, 1); }

// What the air adds to and takes from the lift: the ground cushion (`height` over the ground under it; negative: none near), clean
// air at speed, the thin air over the ceiling, its own downwash. 1 is plain.
inline float AirLift(const Spec& s, const Env& env, const Body& b, const V3& up, float height)
{
	float f = 1;
	if (height >= 0 && height < s.cushionHeight)
	{
		const float near = 1 - height / s.cushionHeight;
		f += s.cushionGain * near * near;
	}
	const float along = Dot(b.vel, up);
	const V3 across = Sub(b.vel, Mul(up, along));
	const float air = Len(across);
	f += s.cleanGain * Clamp((air - s.cleanFrom) / (s.cleanFull - s.cleanFrom), 0, 1);
	if (b.origin.z > env.ceiling)
		f *= 1 - s.ceilingLoss * Clamp((b.origin.z - env.ceiling) / s.ceilingFade, 0, 1);
	if (-along > s.washSink && air < s.washAir)
		f *= 1 - s.washLoss * Clamp((-along - s.washSink) / (s.washFull - s.washSink), 0, 1) * (1 - air / s.washAir);
	return f;
}

// How far a point is over the ground under it (the map and its brushes), -1 when there is none within the cushion's reach;
// `normal` is that ground's.
inline float ClearOf(const Spec& s, World& w, const V3& foot, V3& normal)
{
	Trace tr;
	const float lift = 8;
	w.Line(Add(foot, Make(0, 0, lift)), Add(foot, Make(0, 0, -s.cushionHeight)), false, tr);
	normal = Make(0, 0, 1);
	if (tr.startSolid || tr.allSolid)
		return 0;
	if (tr.fraction >= 1)
		return -1;
	normal = tr.normal;
	return Max(0, tr.fraction * (s.cushionHeight + lift) - lift);
}

// The height of the skids over the ground under the middle, -1 when there is none within the cushion's reach; `normal` is that
// ground's. `least`: how far the lowest of the body's boxes still has to come down (the nose's or the boom's may be over a roof
// the middle has beside it): what the assist flies by near the ground, so that no part of it meets anything at full sink.
// A roof under a point: the nearest top of the vehicles, wrecks and buildings in `near` whose footprint the point is over (mp.dll
// change 148: the flare looked at the map alone, and it came down onto a truck at the full sink). -1 none within the cushion.
inline float RoofUnder(const Spec& s, const V3& foot, const Near* near)
{
	float best = -1;
	for (int i = 0; near && i < near->n; i++)
	{
		const Other& o = near->o[i];
		const float roof = o.origin.z + o.height, clear = foot.z - roof;
		if (clear < -4 || clear > s.cushionHeight || !OnFootprint(o, foot.x, foot.y))
			continue;
		if (best < 0 || clear < best)
			best = Max(0, clear);
	}
	return best;
}
inline float Nearer(float a, float b) { return a < 0 ? b : (b < 0 ? a : (a < b ? a : b)); }

inline float HeightOver(const Spec& s, World& w, const Body& b, V3& normal, float& least, const Near* near = nullptr)
{
	float under = ClearOf(s, w, b.origin, normal);
	const float roof = RoofUnder(s, b.origin, near);
	if (roof >= 0 && (under < 0 || roof < under))
	{
		under = roof;
		normal = Make(0, 0, 1);
	}
	least = under;
	const Mat rot = Rotation(b.pitch, b.yaw, b.roll);
	for (int i = 1; i < s.nProbes && i < MAX_PROBES; i++)
	{
		V3 n;
		const V3 foot = Add(Add(b.origin, Apply(rot, s.probes[i])), Make(0, 0, -32)); // the box's underside
		const float clear = Nearer(ClearOf(s, w, foot, n), RoofUnder(s, foot, near));
		if (clear >= 0 && (least < 0 || clear < least))
			least = clear;
	}
	return under;
}

// Where the middle of box `i` is from the origin. The middle's stays upright over the skids however the body leans: turned with it, a lean
// on the ground put it into the ground, a box that starts in something meets nothing, and with that the helicopter fell through the map
// (mp.dll change 189: a pilot who held jump and a direction while the rotor still ran up; and ground tilted otherwise than under its box).
inline V3 ProbeAt(const Spec& s, const Mat& rot, int i) { return i == 0 ? s.probes[0] : Apply(rot, s.probes[i]); }

// Whether ground met by box `which` is ground the body stands on: the middle's (the skids) up to uprightCos off it; the nose's or
// the boom's only when the body lies level on it, or as the skids' when it is being set down slowly (`landing`: on a hillside the nose
// or the boom is what meets the ground first; it then takes the ground's tilt). Else it has struck it.
inline bool Stands(const Spec& s, int which, const V3& up, const V3& n, bool landing)
{
	return n.z >= s.floorNormal && Dot(up, n) >= (which == 0 || landing ? s.uprightCos : s.levelCos);
}

// Whether it is being set down: crouch held, no other key, and slow over the ground.
inline bool Landing(const Spec& s, const Body& b, const Input& in)
{
	return in.up < 0 && in.ahead == 0 && in.left == 0 && Len(Make(b.vel.x, b.vel.y, 0)) < s.landingSpeed;
}

// The travel: the body's boxes swept along the move, up to what they meet and then along it (three times at most). A probe that
// starts in something is left out of that sweep, so that a body turned into a wall can leave it.
inline void Travel(const Spec& s, World& w, Body& b, float dt, Events& ev, bool& floorHit, V3& floorNormal, const Near* near, bool landing)
{
	floorHit = false;
	V3 left = Mul(b.vel, dt);
	const Mat rot = Rotation(b.pitch, b.yaw, b.roll);
	const V3 up = Apply(rot, Make(0, 0, 1));
	// the ground vehicles and wrecks near it, met hull against hull (h9_vehicle_move.h Sweep): the cabin's box at its heading, from
	// the skids to the top of the cabin (the map's traces leave the vehicles out)
	const Type& self = TypeOf(s.type);
	for (int bump = 0; bump < 3; bump++)
	{
		const float length = Len(left);
		if (length < 1e-5f)
			break;
		const V3 way = Mul(left, 1 / length);
		Trace hit;
		int which = -1;
		for (int i = 0; i < s.nProbes && i < MAX_PROBES; i++)
		{
			const V3 from = Add(b.origin, ProbeAt(s, rot, i));
			Trace tr;
			w.Box(from, Add(from, left), tr);
			if (tr.startSolid || tr.allSolid || tr.fraction >= hit.fraction || !(Dot(tr.normal, way) < AGAINST))
				continue;
			hit = tr;
			which = i;
		}
		if (near)
		{
			const Hull cabin = HullAt(b.origin, b.yaw, self.length / 2, self.width / 2, b.origin.z, b.origin.z + self.height * 0.75f);
			for (int i = 0; i < near->n; i++)
			{
				V3 n;
				const float f = Sweep(cabin, left, HullOf(near->o[i]), n, true);
				if (f >= hit.fraction)
					continue;
				hit = Trace();
				hit.fraction = f;
				hit.normal = n;
				hit.ent = near->o[i].ent;
				hit.end = Add(b.origin, Mul(left, f));
				which = n.z > 0.5f ? 0 : 1; // a roof under it is ground for its skids; a side is a wall
			}
		}
		b.origin = Add(b.origin, Mul(left, hit.fraction));
		if (hit.fraction >= 1)
			break;
		const V3 n = hit.normal;
		const float into = -Dot(b.vel, n);
		Events e;
		e.at = hit.end;
		e.normal = n;
		e.ent = hit.ent;
		// a landing is the skids on ground, upright, or the body come down level on its belly; a nose or a boom that meets the
		// ground first is a strike
		const bool floor = Stands(s, which, up, n, landing);
		if (floor)
		{
			// onto its skids: nothing comes back
			e.landed = Max(0, into);
			b.vel = Add(b.vel, Mul(n, into));
			floorHit = true;
			floorNormal = n;
			if (Len(b.vel) < s.standSpeed)
			{
				// it stands: the skids hold it, on the flat and on a slope
				b.vel = Make(0, 0, 0);
				ev.Add(e);
				break;
			}
		}
		else
		{
			e.struck = Max(0, into);
			b.vel = Add(b.vel, Mul(n, into)); // the speed into it is gone
			b.vel = Mul(b.vel, s.wallKeep);
			b.vel = Add(b.vel, Mul(n, Max(0, into) * s.bounce));
		}
		ev.Add(e);
		left = Mul(left, 1 - hit.fraction);
		left = Sub(left, Mul(n, Dot(left, n)));
	}
}

// The rotor's tips against the map: four lines from the hub out to the disc's edge. A tip in the map shoves the body away, slows
// the rotor and is told (the server's damage).
inline void Tips(const Spec& s, World& w, Body& b, float dt, Events& ev)
{
	if (b.rotor < 0.2f)
		return;
	const Mat rot = Rotation(b.pitch, b.yaw, b.roll);
	const V3 hub = Add(b.origin, Apply(rot, Make(0, 0, s.rotorZ)));
	const float r = s.rotorRadius;
	const V3 out[4] = {Make(0, r, 0), Make(0, -r, 0), Make(r, 0, 0), Make(-r, 0, 0)};
	for (int i = 0; i < (s.fans ? 2 : 4); i++) // (two fans: to the sides alone)
	{
		const V3& o = out[i];
		const V3 way = Apply(rot, o);
		Trace tr;
		w.Line(hub, Add(hub, way), false, tr);
		if (tr.startSolid || tr.allSolid || tr.fraction >= 1)
			continue;
		const V3 away = Mul(Norm(way), -1);
		b.vel = Add(b.vel, Mul(away, s.tipKick * b.rotor * dt));
		Events e;
		e.tips = dt * b.rotor;
		ev.Add(e);
		if (ev.landed <= 0 && ev.struck <= 0)
			ev.at = tr.end, ev.normal = tr.normal, ev.ent = tr.ent;
		b.rotor = Max(0, b.rotor - s.tipSpool * dt);
	}
}

// The map's fence: it slows as it comes near, and stands at it.
inline void Fenced(const Spec& s, const Env& env, Body& b, Events& ev)
{
	const float at[2] = {b.origin.x, b.origin.y};
	float* vel[2] = {&b.vel.x, &b.vel.y};
	for (int i = 0; i < 2; i++)
	{
		const float least = (at[i] - env.fence[i]) * -s.fenceGain, most = (env.fence[i + 2] - at[i]) * s.fenceGain;
		if (env.fence[i + 2] < FENCE_NONE && *vel[i] > most)
			*vel[i] = most, ev.fenced = true;
		else if (env.fence[i] > -FENCE_NONE && *vel[i] < least)
			*vel[i] = least, ev.fenced = true;
	}
}

// One part of a step (no longer than MAX_SUB).
inline void FlyPart(const Spec& s, const Env& env, World& w, Body& b, const Input& in, float dt, Events& ev)
{
	b.engine = in.engine;
	// the rotor
	if (in.engine)
		b.rotor = Approach(1, b.rotor, dt / s.spoolUp);
	else
	{
		// engine out: it runs down, but the air it falls through keeps it turning (an autorotation: a hard landing, not a fall)
		const V3 axis = Apply(Rotation(b.pitch, b.yaw, b.roll), Make(0, 0, 1));
		const float turned = b.grounded ? 0 : s.windmillMost * Clamp(-Dot(b.vel, axis) / s.windmill, 0, 1);
		const float held = s.hoverCollective * (1 + s.loadShare * Clamp(env.load, 0, 1));
		const float over = b.collective / held - s.windmillBlades;
		if (over > 0.05f && !b.grounded)
			b.rotor = Approach(0, b.rotor, s.flareSpend * over * dt); // the pull: lift now, paid for in rotor speed
		else if (turned > b.rotor)
			b.rotor = Approach(turned, b.rotor, dt / s.windmillTime);
		else
			b.rotor = Approach(turned, b.rotor, dt / s.spoolDown);
	}
	const float power = RotorLift(s, b.rotor);

	// the vehicles, wrecks and buildings near it (the travel meets them, the flare sees their roofs)
	Near list;
	const Near* near = Gather(TypeOf(s.type), w, b.origin, Len(b.vel) * dt + 64.0f, list);
	V3 ground;
	float least;
	const float height = HeightOver(s, w, b, ground, least, near);
	const float c = cosf(b.yaw * RAD), sn = sinf(b.yaw * RAD);
	const V3 ahead = Make(c, sn, 0), side = Make(-sn, c, 0); // level, along the nose and to its left
	const float vAhead = Dot(b.vel, ahead), vSide = Dot(b.vel, side);

	// the attitude asked: the keys' lean, or with no key on an axis a lean against the drift along it; a bank into a turn at speed
	float wantPitch, wantRoll;
	const float hover = s.hoverCollective * (1 + s.loadShare * Clamp(env.load, 0, 1));
	const bool landing = Landing(s, b, in);
	// on its skids with no climb asked; or just off the ground it touched as it was set down (the touch dropped its blades): it is
	// still coming to rest there, and does not lift off to try again
	const bool resting = in.up <= 0 && (b.grounded || (landing && least >= 0 && least < s.settleHeight && b.collective < hover * 0.3f));
	if (resting)
	{
		// on its skids with no climb asked: the ground's own tilt (it stays down until jump)
		wantPitch = atan2f(-Dot(ground, ahead), Max(ground.z, 0.1f)) / RAD;
		wantRoll = atan2f(-Dot(ground, side), Max(ground.z, 0.1f)) / RAD;
		Follow(b.pitch, b.pitchRate, wantPitch, s.settle, dt);
		Follow(b.roll, b.rollRate, wantRoll, s.settle, dt);
		b.yawRate = 0;
	}
	else
	{
		if (in.ahead > 0)
			wantPitch = -s.tiltForward;
		else if (in.ahead < 0)
			wantPitch = s.tiltBack;
		else
			wantPitch = Clamp(vAhead * s.brakeLean, -s.tiltBack, s.tiltBack);
		if (in.left > 0)
			wantRoll = -s.tiltSide;
		else if (in.left < 0)
			wantRoll = s.tiltSide;
		else
			wantRoll = Clamp(vSide * s.brakeLean, -s.tiltSide, s.tiltSide);
		wantRoll += Clamp(-b.yawRate * vAhead * s.bankInTurn, -s.bankInTurnMax, s.bankInTurnMax);
		wantRoll = Clamp(wantRoll, -s.tiltSide * 1.15f, s.tiltSide * 1.15f);
		// (the height it will have in half a second, as it sinks: the attitude takes that long to follow)
		const float soon = least < 0 ? -1 : Max(0, least + (b.vel.z < 0 ? b.vel.z * 0.5f : 0));
		if (soon >= 0 && soon < s.lowHeight)
		{
			const float share = s.lowTilt + (1 - s.lowTilt) * soon / s.lowHeight;
			wantPitch *= share;
			wantRoll *= share;
		}
		const float hold = s.attitude * (0.35f + 0.65f * power); // a slow rotor answers slowly
		Follow(b.pitch, b.pitchRate, wantPitch, hold, dt);
		Follow(b.roll, b.rollRate, wantRoll, hold, dt);
		// the nose after his look, no faster than yawRate (the spring is led by no more than gives that rate)
		if (in.look && power > 0)
		{
			const float follow = s.yawFollow * (0.35f + 0.65f * power);
			const float lead = s.yawRate * 2 / s.yawFollow; // a spring led by a constant L settles at omega L / 2
			float off = Clamp(AngleDiff(YawOfLook(in.look), b.yaw), -lead, lead);
			float turn = 0; // the nose's own turn from here, toward `off`
			Follow(turn, b.yawRate, off, follow, dt);
			b.yaw = Mod360(b.yaw + turn);
		}
		else
		{
			b.yaw = Mod360(b.yaw + b.yawRate * dt);
			b.yawRate *= expf(-2.0f * dt);
		}
	}

	const Mat rot = Rotation(b.pitch, b.yaw, b.roll);
	const V3 up = Apply(rot, Make(0, 0, 1)), fwd = Apply(rot, Make(1, 0, 0)), lft = Apply(rot, Make(0, 1, 0));
	const float air = AirLift(s, env, b, up, height);
	const float fan = TiltOf(s, b.pitch, Dot(b.vel, fwd)) * RAD;
	const V3 axis = s.fans ? Add(Mul(up, cosf(fan)), Mul(fwd, sinf(fan))) : up; // the way the lift pulls
	// what the wings carry
	const float glide = Clamp(Dot(b.vel, fwd) / s.wingFull, 0, 1);
	const float wing = b.grounded ? 0 : G * s.wingShare * glide * glide * (in.up < 0 ? 0.5f : 1.0f);

	// the collective asked: what holds the vertical speed asked, through the tilt and the air as they are; on its skids with no
	// climb asked the blades lie flat
	float want = 0;
	if (in.engine && !resting)
	{
		float vz = in.up > 0 ? s.climb : (in.up < 0 ? -s.sink : 0);
		if (in.up < 0 && least >= 0 && least < s.cushionHeight)
			vz *= s.flare + (1 - s.flare) * least / s.cushionHeight; // the flare: it comes down gently on its own
		// gravity, the vertical speed asked, and what the drag takes of the height as it flies now (a tilted disc at speed is
		// pressed down by the air it flies into)
		const float da = Dot(b.vel, fwd), ds = Dot(b.vel, lft), du = Dot(b.vel, up);
		const float dragZ = -((s.dragAhead1 + s.dragAhead2 * fabsf(da)) * da * fwd.z + (s.dragSide1 + s.dragSide2 * fabsf(ds)) * ds * lft.z +
			(s.dragUp1 + s.dragUp2 * fabsf(du)) * du * up.z);
		const float need = Clamp(G + (vz - b.vel.z) * s.heightGain - dragZ - wing * up.z, 0.1f * G, 3 * G);
		const float gives = G / hover * Max(axis.z, s.liftLeast) * Max(power, 0.2f) * air; // lift straight up for each 1 of collective
		want = Clamp(need / gives, 0, 1);
	}
	else if (!in.engine && !b.grounded)
		want = in.up > 0 ? 1 : hover * s.windmillBlades; // engine out: the blades lie where the rotor windmills; jump pulls them up
	b.collective += (want - b.collective) * (1 - expf(-dt / s.collectiveTime));

	// lift along the rotor's axis, gravity, drag by the body's axes
	const float lift = G / hover * b.collective * power * air;
	b.vel = Add(b.vel, Mul(axis, lift * dt));
	b.vel = Add(b.vel, Mul(up, wing * dt));
	b.vel.z -= G * dt;
	const float va = Dragged(Dot(b.vel, fwd), s.dragAhead1, s.dragAhead2, dt);
	const float vs = Dragged(Dot(b.vel, lft), s.dragSide1, s.dragSide2, dt);
	const float vu = Dragged(Dot(b.vel, up), s.dragUp1, s.dragUp2, dt);
	b.vel = Add(Add(Mul(fwd, va), Mul(lft, vs)), Mul(up, vu));

	// on its skids: they scrub the slide off by the weight on them, and under standSpeed it stands
	if (b.grounded)
	{
		const float weight = Clamp(1 - lift * axis.z / G, 0, 1);
		V3 flat = Make(b.vel.x, b.vel.y, 0);
		const float slide = Len(flat);
		if (slide > s.scrapeSafe)
			ev.scraped += (slide - s.scrapeSafe) * dt * weight;
		const float after = weight > 0.05f && slide < s.standSpeed ? 0 : Max(0, slide - s.skidGrip * weight * dt);
		flat = slide > 1e-4f ? Mul(flat, after / slide) : Make(0, 0, 0);
		b.vel.x = flat.x;
		b.vel.y = flat.y;
	}

	Fenced(s, env, b, ev);
	bool floorHit = false;
	V3 floorNormal = Make(0, 0, 1);
	Travel(s, w, b, dt, ev, floorHit, floorNormal, near, landing);
	Tips(s, w, b, dt, ev);
	if (floorHit && in.up <= 0)
		b.collective = b.collective < hover * 0.15f ? b.collective : hover * 0.15f; // down: the blades are dropped, so that it stays down
	// standing: a move too short to reach the ground it rests on meets nothing, so near the ground each box is tried a little
	// way down (the middle's first: the skids)
	if (!floorHit && least >= 0 && least < 48 && b.vel.z <= 1)
	{
		const Mat now = Rotation(b.pitch, b.yaw, b.roll);
		const V3 over = Apply(now, Make(0, 0, 1));
		for (int i = 0; i < s.nProbes && i < MAX_PROBES && !floorHit; i++)
		{
			const V3 from = Add(b.origin, ProbeAt(s, now, i));
			Trace tr;
			w.Box(from, Add(from, Make(0, 0, -1.5f)), tr);
			if (tr.startSolid || tr.allSolid || tr.fraction >= 1 || !Stands(s, i, over, tr.normal, landing))
				continue;
			const float into = -Dot(b.vel, tr.normal);
			if (into < s.standSpeed) // (faster than that it is still coming down: the travel's to meet, and to tell)
			{
				floorHit = true;
				if (into > 0)
					b.vel = Add(b.vel, Mul(tr.normal, into));
			}
		}
	}
	// standing on a roof (a vehicle's, a wreck's, a building's): the same, against the hulls it travels among
	if (!floorHit && near && b.vel.z <= 1)
	{
		const float roof = RoofUnder(s, b.origin, near);
		const V3 over = Apply(Rotation(b.pitch, b.yaw, b.roll), Make(0, 0, 1));
		if (roof >= 0 && roof < 1.5f + SKIN && Stands(s, 0, over, Make(0, 0, 1), landing) && -b.vel.z < s.standSpeed)
		{
			floorHit = true;
			if (b.vel.z < 0)
				b.vel.z = 0;
		}
	}
	b.grounded = floorHit;
}

// What of a man (his feet at `feet`, `tall` high) it touches, the server's to ask: 2 the turning rotor, 1 the hull, 0 nothing.
inline int Touches(const Spec& s, const Body& b, const V3& feet, float tall)
{
	const Mat rot = Rotation(b.pitch, b.yaw, b.roll);
	const V3 up = Apply(rot, Make(0, 0, 1)), d = Sub(feet, b.origin);
	if (b.rotor > 0.3f && !s.fans) // (the ducts keep the fans off him)
	{
		const V3 hub = Sub(d, Mul(up, s.rotorZ));
		const float low = Dot(hub, up), high = low + tall * up.z;
		const float in = Clamp(-low / Max(high - low, 1), 0, 1); // where along him the disc is nearest
		const V3 near = Add(hub, Make(0, 0, tall * in));
		const float off = Dot(near, up);
		if (fabsf(off) < 8 && Len(Sub(near, Mul(up, off))) < s.rotorRadius + 12)
			return 2;
	}
	const float x = Dot(d, Apply(rot, Make(1, 0, 0))), y = Dot(d, Apply(rot, Make(0, 1, 0))), z = Dot(d, up);
	return x > -150 && x < 165 && fabsf(y) < 60 && z > -tall && z < 90 ? 1 : 0; // (not one who stands on its roof)
}

// One step: a command's length (or the server's think), flown in equal parts no longer than MAX_SUB.
inline void FlyStep(const Spec& s, const Env& env, World& w, Body& b, const Input& in, float dt, Events& ev)
{
	if (!(dt > 0))
		return;
	int n = (int)ceilf(dt / MAX_SUB - 0.001f);
	n = n < 1 ? 1 : (n > 16 ? 16 : n);
	const float part = dt / n;
	for (int i = 0; i < n; i++)
		FlyPart(s, env, w, b, in, part, ev);
}

// A body put down at a place (a spawn): at rest on whatever is under it within 128 units, else in the air where it was put. A place in
// the ground: the first free one over it, up to 256 units.
inline void Place(const Spec& s, World& w, Body& b, const V3& origin, float yaw)
{
	b = Body();
	b.origin = origin;
	b.yaw = Mod360(yaw);
	Trace tr;
	V3 from = Add(origin, Make(0, 0, 40));
	w.Box(from, Add(from, Make(0, 0, -168)), tr);
	for (int i = 0; i < 16 && (tr.startSolid || tr.allSolid); i++)
	{
		from.z += 16;
		w.Box(from, Add(from, Make(0, 0, -168)), tr);
	}
	b.grounded = !tr.startSolid && tr.fraction < 1;
	if (b.grounded)
		b.origin.z = tr.end.z - 32;
}

// What the HUD and the sounds read: the speed over the ground along the nose, and in all.
inline float SpeedAhead(const Body& b) { return b.vel.x * cosf(b.yaw * RAD) + b.vel.y * sinf(b.yaw * RAD); }

// What the server keeps of a helicopter beside its body (h9_heli_server.h).
struct Held
{
	Body b;
	float ceiling = 4000; // Env's, found at its spawn
	float fence[4] = {-FENCE_NONE, -FENCE_NONE, FENCE_NONE, FENCE_NONE};
	float fenceTold = -100; // the pilot was told he is at it
	float menAt = 0;        // men under it were last looked for
	float hurt = 0;       // damage not yet dealt (a scrape's and a tip's come a little at a time)
	float lastFall = 0;   // a wreck's fall: the server's time it was last stepped
	float nextFx = 0;
	float hitAt = 0;      // the last crash sound
	int rate = -1;        // the rotor sequence's rate last sent, sixteenths
	// h9_heli_fly: keys and a look held for it with nobody aboard (a test's and a demo's hand on the stick)
	bool held = false;
	int heldButtons = 0, heldLook = 0;
	float demoFrom = -1;  // h9_heli_demo: the server's time its flight began (-1: none)
	float demoSaid = -1;  // its last line in the console, seconds into the flight
	float demoYaw = 0;    // the heading it began with
	double stepSeconds = 0; // the flight's own time on the server's clock, and its steps, since the demo began
	int steps = 0;
};

// ---- the wire ----------------------------------------------------------------------------------------------------------------------

enum
{
	WIRE_GROUNDED = 1,
	WIRE_ENGINE = 2 // the engine runs: the pilot's client steps his commands with it, or without
};
const int WIRE_BYTES = 70;

struct Wire
{
	int tag = 0;
	int flags = 0;
	float f[14] = {}; // origin, vel, yaw, pitch, roll, their rates, collective, rotor: as they are (nothing is rounded)
	int ceiling = 0;  // whole units
	int load = 0;     // 0..255
	int fence[4] = {}; // whole units
};

inline Wire Pack(int tag, const Body& b, const Env& env)
{
	Wire w;
	w.tag = tag;
	w.flags = (b.grounded ? WIRE_GROUNDED : 0) | (b.engine ? WIRE_ENGINE : 0);
	const float f[14] = {b.origin.x, b.origin.y, b.origin.z, b.vel.x, b.vel.y, b.vel.z, b.yaw, b.pitch, b.roll,
		b.yawRate, b.pitchRate, b.rollRate, b.collective, b.rotor};
	for (int i = 0; i < 14; i++)
		w.f[i] = f[i];
	w.ceiling = ToShort(env.ceiling);
	w.load = (int)(Clamp(env.load, 0, 1) * 255.0f + 0.5f);
	for (int i = 0; i < 4; i++)
		w.fence[i] = ToShort(env.fence[i]);
	return w;
}

inline void Unpack(const Wire& w, Body& b, Env& env)
{
	b = Body();
	b.origin = Make(w.f[0], w.f[1], w.f[2]);
	b.vel = Make(w.f[3], w.f[4], w.f[5]);
	b.yaw = w.f[6];
	b.pitch = w.f[7];
	b.roll = w.f[8];
	b.yawRate = w.f[9];
	b.pitchRate = w.f[10];
	b.rollRate = w.f[11];
	b.collective = w.f[12];
	b.rotor = w.f[13];
	b.grounded = (w.flags & WIRE_GROUNDED) != 0;
	b.engine = (w.flags & WIRE_ENGINE) != 0;
	env.ceiling = (float)w.ceiling;
	env.load = w.load / 255.0f;
	for (int i = 0; i < 4; i++)
		env.fence[i] = (float)w.fence[i];
}

// The server's Env as the wire carries it (the server steps with this one too, so that both step the same numbers).
inline Env EnvOnWire(const Env& env)
{
	Body b;
	Env out;
	Unpack(Pack(0, Body(), env), b, out);
	return out;
}

// Whether two bodies are the same (what the client had for a command against the server's word). The wire rounds nothing, so the
// two are the same to the bit while they agree; the margins are for a compiler that orders a sum differently.
inline bool Same(const Body& a, const Body& b)
{
	return Len(Sub(a.origin, b.origin)) < 0.05f && Len(Sub(a.vel, b.vel)) < 0.5f && fabsf(AngleDiff(a.yaw, b.yaw)) < 0.02f &&
		fabsf(a.pitch - b.pitch) < 0.02f && fabsf(a.roll - b.roll) < 0.02f && fabsf(a.rotor - b.rotor) < 0.002f &&
		fabsf(a.collective - b.collective) < 0.002f && a.grounded == b.grounded;
}

// ---- the pilot's client ------------------------------------------------------------------------------------------------------------

struct Shown
{
	V3 origin = {0, 0, 0};
	float yaw = 0, pitch = 0, roll = 0, rotor = 0, speed = 0;
};

// h9veh::Predictor's rule for a flying body (see it for the reasoning of each case).
class Predictor
{
public:
	void Reset()
	{
		const int out = m_out;
		*this = Predictor();
		m_out = out;
	}
	int NextTag()
	{
		m_out = TagNext(m_out);
		return m_out;
	}
	void Server(int tag, const Body& b, const Env& env)
	{
		m_pending = true;
		m_pendingTag = tag;
		m_pendingBody = b;
		m_pendingEnv = env;
	}
	bool Reconcile(const Spec& s, World& w)
	{
		if (!m_pending)
			return false;
		m_pending = false;
		m_env = m_pendingEnv;
		m_engine = m_pendingBody.engine; // (a pilot's own commands always ask for it: off is the server's word that it is out)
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
		if (m_acked != 0 && tag != m_acked && (tag == 0 || TagAhead(m_acked, tag) < PRED_RING))
			return false; // a word older than one already taken
		m_acked = tag;
		Cmd* had = Find(tag);
		if (had)
			m_early = false;
		if (had && Same(had->after, server))
			return false;
		if (!had && m_newest == 0 && Same(m_now, server))
			return false;
		const bool early = !had && m_early && m_first != 0 && (tag == 0 || (TagAhead(m_first, tag) >= 1 && TagAhead(m_first, tag) < PRED_RING));
		if (early && Same(m_start, server))
			return false;
		const Body before = m_now;
		Body body = server;
		const bool mine = m_newest != 0 && (early ? TagAhead(m_newest, m_first) < PRED_RING : (tag != 0 && TagAhead(m_newest, tag) < PRED_RING));
		if (!mine)
		{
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
					Events ev;
					for (int i = 0; i < c->n; i++)
						FlyStep(s, m_env, w, body, InputOf(c->buttons, c->look, true, m_engine), c->ms[i] * 0.001f, ev);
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
		m_err.origin = Add(m_err.origin, Sub(before.origin, body.origin));
		m_err.yaw += AngleDiff(before.yaw, body.yaw);
		m_err.pitch += before.pitch - body.pitch;
		m_err.roll += before.roll - body.roll;
		m_err.rotor += before.rotor - body.rotor;
		m_err.speed += SpeedAhead(before) - SpeedAhead(body);
		if (Len(m_err.origin) > PRED_SNAP)
			m_err = Shown();
		m_lastError = Len(Sub(before.origin, body.origin));
		m_corrections++;
		return true;
	}
	void Run(const Spec& s, World& w, int tag, int msec, int buttons, int look)
	{
		Reconcile(s, w);
		if (!m_based || tag < 1 || tag > TAG_MAX || msec <= 0)
			return;
		Cmd& c = m_ring[tag % PRED_RING];
		if (c.tag != tag)
		{
			c = Cmd();
			c.tag = tag;
			c.buttons = buttons;
			c.look = look;
		}
		if (c.n < PRED_PARTS)
			c.ms[c.n++] = (unsigned char)(msec > 255 ? 255 : msec);
		if (m_first == 0)
		{
			m_first = tag;
			m_start = m_now;
		}
		Events ev;
		FlyStep(s, m_env, w, m_now, InputOf(buttons, look, true, m_engine), msec * 0.001f, ev);
		c.after = m_now;
		m_newest = tag;
		m_runs++;
	}
	void Ease(float dt)
	{
		if (!(dt > 0))
			return;
		const float keep = expf(-dt / PRED_EASE);
		m_err.origin = Mul(m_err.origin, keep);
		m_err.yaw *= keep;
		m_err.pitch *= keep;
		m_err.roll *= keep;
		m_err.rotor *= keep;
		m_err.speed *= keep;
	}
	bool Based() const { return m_based; }
	const Body& Now() const { return m_now; }
	const Env& EnvNow() const { return m_env; }
	Shown Show() const
	{
		Shown s;
		s.origin = Add(m_now.origin, m_err.origin);
		s.yaw = Mod360(m_now.yaw + m_err.yaw);
		s.pitch = m_now.pitch + m_err.pitch;
		s.roll = m_now.roll + m_err.roll;
		s.rotor = m_now.rotor + m_err.rotor;
		s.speed = SpeedAhead(m_now) + m_err.speed;
		return s;
	}
	int Corrections() const { return m_corrections; }
	float LastError() const { return m_lastError; } // how far the last correction moved the body, units
	int Runs() const { return m_runs; }
	int Waiting() const { return m_newest && m_acked ? TagAhead(m_newest, m_acked) : 0; }

private:
	struct Cmd
	{
		int tag = 0;
		int n = 0;
		unsigned char ms[PRED_PARTS] = {};
		int buttons = 0, look = 0;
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
	bool m_based = false, m_pending = false, m_early = true, m_engine = true;
	int m_pendingTag = 0;
	Body m_pendingBody, m_now, m_start;
	Env m_pendingEnv, m_env;
	Shown m_err;
	int m_corrections = 0, m_runs = 0;
	float m_lastError = 0;
};

} // namespace h9heli
