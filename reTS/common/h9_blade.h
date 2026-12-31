// H9: the katana's directional fight (h9_blade 1), as the game library and the client's prediction both run it. No engine in here: every
// rule is a plain function of what is given to it, tested by cl_dll/tests/blade_test.cpp. docs/COMMANDS.txt has the cvars.
//
//   a cut     attack held raises the blade on the side it will come from (PHASE_CHARGE), letting go strikes (PHASE_STRIKE), and it lands
//             "strike" seconds later. Let go within "quick" seconds it is a quick cut, the weapon's own damage; held longer it grows to
//             "charge" times that at "full" seconds.
//   a guard   attack2 or reload held (PHASE_GUARD). It stops a cut that comes from the side it faces, from in front.
//   a feint   the guard key while the blade is raised: no cut, the guard goes up.
//   a throw   +alt1 while the guard is up.
//   a knife   (Small: the combat and the seal knife) has the guard and the throw, in one hand. Its attack is TS's own: held, it stabs on and
//             on. On its guard a katana's cut is not stopped, only weaker (H9Blade_PastKnife).
//   a clash   a cut that lands on somebody whose own cut is on its way: the blades meet and nobody is hurt.
//
// A DIRECTION is where the blade comes from as its owner sees it. Two people who face each other see it mirrored: what comes from my left
// comes at him from his right (Mirror). After a cut was stopped the same direction is refused for the next one (Allowed).
//
// THE WAY IT TRAVELS. To the server: usercmd_t::impact_index, WISH_* (the direction asked for just now). To the player's own game: the
// physinfo key h9bl (Numbers) and four slots of weapon_data TS has no use for (Pack, Unpack). To the others: his pose, a number in his
// playerclass (h9_ctxanim_kinds.h).
#pragma once

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define H9BLADE_KEY "h9bl"
#define H9BLADE_REST_KEY "h9rest" // physinfo, "1": see Numbers::rests; "0" he fights; "2" he is alone and swings at the air; src/ts_duel.sma sets it
#define H9BLADE_FOE_KEY "h9foe"   // physinfo: the one player he fights, 0 or none for nobody, for a bot whoever is nearest; src/ts_duel.sma sets it

// events/katana.sc's iparam1 while the directions are on: TS's swing id (15 to 17), the direction << 5, one of these << 8
enum
{
	H9BLADE_EV_RAISE = 1,
	H9BLADE_EV_GUARD,
	H9BLADE_EV_CUT,
	H9BLADE_EV_LAND,
	H9BLADE_EV_JOLT,   // the server's: a blow met his guard
	H9BLADE_EV_STOPPED // and his cut was stopped, or met another
};

namespace h9blade
{
enum Dir
{
	DIR_NONE = 0,
	DIR_LEFT,   // from the left
	DIR_RIGHT,
	DIR_OVER,
	DIR_THRUST,
	DIR_COUNT
};

enum Phase
{
	PHASE_IDLE = 0,
	PHASE_CHARGE,
	PHASE_STRIKE,
	PHASE_GUARD,
	PHASE_COUNT
};

enum Event
{
	EVENT_NONE = 0,
	EVENT_RAISE,   // the blade goes up for a cut
	EVENT_RELEASE, // the cut starts
	EVENT_LAND,    // and is there: who does it hit
	EVENT_GUARD,
	EVENT_FEINT,   // a raised cut became a guard
	EVENT_LOWER,   // the guard goes down
	EVENT_TURN,    // the guard faces another side
	EVENT_THROW
};

inline bool Small(int weapon) { return weapon == 25 || weapon == 35; } // TSW_KNIFE, TSW_SEALKNIFE
inline bool Fights(int weapon) { return weapon == 34 || Small(weapon); } // and TSW_KATANA: what this rule is for

const int WISH_DIR = 7;  // the direction, 0 for none asked
const int WISH_KEYS = 8; // the player picks by his movement keys (cl_h9_blade_dir 1)
const int WISH_AUTO = 16; // his game picks the guard's side for him (cl_h9_blade_block 3): it blocks at h9_blade_cost_auto times the price

const float SETTLE = 0.15f; // how long after the blade went up a flick still turns the cut

const float FADE = 1.0f;   // seconds in which a cut held too long goes from a full charge to none (Numbers::tires)

struct Numbers // what the client's prediction needs of the server's cvars
{
	float strike, quick, full;
	bool marks = true;  // the players' games may show the directions (h9_duel_indicators)
	bool bound = false; // what he holds stays with him (an Adventure item's stand-in): no throw
	bool either = false; // a guard stops a cut from the opposite side too: up for down, left for right (GuardStops)
	float tires = 0.0f;  // held longer than this a raised cut loses its charge again, over FADE seconds, and costs stamina; 0 never
	float walk = 1.0f, run = 1.0f; // times the stamina comes back while he walks or stands, and while he runs (Refill)
	bool rests = false; // his katana does not strike and does not guard: the Duel mode, while he is in no duel (H9BLADE_REST_KEY)
};

struct State
{
	int phase, dir;
	bool chosen;  // the direction was asked for, not made up
	bool charged; // this cut was held
	int charge;   // 0..100, how far
	int refused;  // the direction that was stopped last, DIR_NONE for none
	int side;     // the last cut's, to go from left to right by itself
	float t;      // seconds in the phase
};

inline State Fresh()
{
	State s = {PHASE_IDLE, DIR_NONE, false, false, 0, DIR_NONE, DIR_LEFT, 0.0f};
	return s;
}

struct Input
{
	bool attack, guard; // held
	bool toss;          // +alt1 pressed now
	bool canCut, canGuard;
	int wish;           // usercmd_t::impact_index
	float dt;           // seconds, in the player's own slowed time
};

inline bool IsDir(int d) { return d > DIR_NONE && d < DIR_COUNT; }

inline int Mirror(int d) { return d == DIR_LEFT ? (int)DIR_RIGHT : d == DIR_RIGHT ? (int)DIR_LEFT : d; }

inline int Opposite(int d) { return d == DIR_LEFT ? (int)DIR_RIGHT : d == DIR_RIGHT ? (int)DIR_LEFT : d == DIR_OVER ? (int)DIR_THRUST : d == DIR_THRUST ? (int)DIR_OVER : d; }

// The direction a cut gets when "d" was stopped last time
inline int Allowed(int d, int refused)
{
	return d == refused ? Opposite(d) : d;
}

inline int WishDir(int wish)
{
	const int d = wish & WISH_DIR;
	return IsDir(d) ? d : (int)DIR_NONE;
}

inline void Aim(State& s, int wish)
{
	const int d = WishDir(wish);
	s.chosen = d != DIR_NONE || (wish & WISH_KEYS) != 0;
	s.dir = Allowed(d != DIR_NONE ? d : (s.side == DIR_LEFT ? (int)DIR_RIGHT : (int)DIR_LEFT), s.refused);
}

inline void Go(State& s, int phase)
{
	s.phase = phase;
	s.t = 0.0f;
}

// He holds a raised cut longer than his arms like it
inline bool Tires(const State& s, const Numbers& n) { return s.phase == PHASE_CHARGE && n.tires > 0.0f && s.t > n.tires; }

// How far a cut held for t seconds is charged, 0..1: nothing until it is no quick one, up to full, for a while as hard as it gets, and down again
inline float ChargeAt(float t, const Numbers& n)
{
	if (t < n.quick)
		return 0.0f;
	if (n.tires > 0.0f && t > n.tires)
		return t >= n.tires + FADE ? 0.0f : 1.0f - (t - n.tires) / FADE;
	return n.full <= n.quick || t >= n.full ? 1.0f : (t - n.quick) / (n.full - n.quick);
}

// One command of one player who holds the blade
inline int Step(State& s, const Input& in, const Numbers& n)
{
	s.t += in.dt;
	switch (s.phase)
	{
	case PHASE_CHARGE:
		if (in.guard && in.canGuard)
		{
			Go(s, PHASE_GUARD);
			if (WishDir(in.wish) != DIR_NONE)
				s.dir = WishDir(in.wish);
			return EVENT_FEINT;
		}
		if (s.t <= SETTLE && WishDir(in.wish) != DIR_NONE)
			Aim(s, in.wish);
		if (in.attack)
			return EVENT_NONE;
		s.charge = (int)(ChargeAt(s.t, n) * 100.0f);
		s.charged = s.t >= n.quick && (n.tires <= 0.0f || s.t < n.tires + FADE); // held until nothing was left of it: a quick one
		Go(s, PHASE_STRIKE);
		return EVENT_RELEASE;
	case PHASE_STRIKE:
		if (s.t + 0.0005f < n.strike) // the sum of many small times comes out a hair short
			return EVENT_NONE;
		Go(s, PHASE_IDLE);
		s.side = s.dir;
		s.refused = DIR_NONE;
		return EVENT_LAND;
	case PHASE_GUARD:
		if (!in.guard || !in.canGuard)
		{
			Go(s, PHASE_IDLE);
			return EVENT_LOWER;
		}
		if (in.toss)
		{
			Go(s, PHASE_IDLE);
			return EVENT_THROW;
		}
		if (WishDir(in.wish) != DIR_NONE && WishDir(in.wish) != s.dir)
		{
			s.dir = WishDir(in.wish); // its time goes on: turning a guard is no new, well-timed one
			return EVENT_TURN;
		}
		return EVENT_NONE;
	}
	if (in.guard && in.canGuard)
	{
		Go(s, PHASE_GUARD);
		s.dir = WishDir(in.wish) != DIR_NONE ? WishDir(in.wish) : (IsDir(s.dir) ? s.dir : (int)DIR_RIGHT);
		return EVENT_GUARD;
	}
	if (in.attack && !in.guard && in.canCut)
	{
		Go(s, PHASE_CHARGE);
		s.charged = false;
		s.charge = 0;
		Aim(s, in.wish);
		return EVENT_RAISE;
	}
	return EVENT_NONE;
}

// How many times the weapon's own damage a cut does: least for a quick one, and from there evenly up to most at a full charge
inline float DamageScale(const State& s, float least, float most)
{
	return s.charged && most > least ? least + (most - least) * s.charge * 0.01f : least;
}

// Whether he who looks along yaw (degrees) has (dx, dy) from him within arc degrees, half of it to each side
inline bool InFront(float yaw, float dx, float dy, float arc)
{
	const float len = sqrtf(dx * dx + dy * dy), a = yaw * 0.017453293f;
	if (len < 0.01f || arc >= 360.0f)
		return true;
	return (cosf(a) * dx + sinf(a) * dy) / len >= cosf(arc * 0.5f * 0.017453293f) - 0.0001f;
}

// "either" (h9_blade_mirror 1): the opposite side does as well, so left and right are one, and so are above and below
inline bool GuardStops(int guard, int cut, bool either = false)
{
	return IsDir(guard) && (guard == Mirror(cut) || (either && guard == Opposite(Mirror(cut))));
}

// The sweep behind him, which comes round from one side to the other: a guard on either side stops it
inline bool SweepStops(int guard) { return guard == DIR_LEFT || guard == DIR_RIGHT; }

// Two cuts that meet: how long each is out of it, by how hard they were (0 for a quick one, else its charge)
inline void ClashTimes(int mine, int his, float& me, float& him)
{
	const int d = mine - his;
	me = d > 25 ? 0.35f : (d < -25 ? 0.75f : 0.5f);
	him = d > 25 ? 0.75f : (d < -25 ? 0.35f : 0.5f);
}

// The way a cut goes through the air: point i of ARC, yaw and pitch in degrees off the aim (yaw to the left, pitch down, as the engine
// counts them), in the order the edge gets there
const int ARC = 9;
inline void ArcPoint(int dir, int i, float& yaw, float& pitch)
{
	const float f = (float)i / (ARC - 1); // 0..1
	yaw = pitch = 0.0f;
	if (dir == DIR_LEFT)
		yaw = 32.0f - 64.0f * f, pitch = 6.0f + 10.0f * f; // under the eye: the arm and the chest of who is aimed at
	else if (dir == DIR_RIGHT)
		yaw = -32.0f + 64.0f * f, pitch = 6.0f + 10.0f * f;
	else if (dir == DIR_OVER)
		pitch = -40.0f + 60.0f * f;
}

// ---- the four slots of weapon_data: iuser1 to iuser3 (10 bits with a sign), fuser2 ----

inline void Pack(const State& s, int& a, int& b, int& c, float& f)
{
	a = s.phase | s.dir << 3 | (s.chosen ? 64 : 0) | (s.charged ? 128 : 0);
	b = s.charge;
	c = s.refused | s.side << 3;
	f = s.t < 60.0f ? s.t : 60.0f;
}

inline State Unpack(int a, int b, int c, float f)
{
	State s = Fresh();
	if (a < 0 || (a & 7) >= PHASE_COUNT || (a >> 3 & 7) >= DIR_COUNT)
		return s;
	s.phase = a & 7;
	s.dir = a >> 3 & 7;
	s.chosen = (a & 64) != 0;
	s.charged = (a & 128) != 0;
	s.charge = b < 0 ? 0 : (b > 100 ? 100 : b);
	s.refused = c > 0 && (c & 7) < DIR_COUNT ? c & 7 : 0;
	s.side = c > 0 && (c >> 3 & 7) < DIR_COUNT ? c >> 3 & 7 : (int)DIR_LEFT;
	s.t = f > 0.0f ? f : 0.0f;
	return s;
}

// ---- how fast the stamina comes back: a run is more than RUN_SHARE of his full speed (the walk key makes it 0.3, a crouch 0.33), a jump too ----

const float RUN_SHARE = 0.6f;

inline bool Running(float speed, float maxspeed)
{
	return speed > (maxspeed > 1.0f ? maxspeed : 270.0f) * RUN_SHARE;
}

// He backs up: he moves, and more backwards than to a side. ahead: his speed the way he looks
inline bool Backing(float ahead, float speed) { return speed > 20.0f && ahead < -0.5f * speed; }

const float BACK_MORE = 0.5f; // times the usual, on top, for whoever backs up. Only where a walk and a run differ at all (h9_blade_walk)

inline float Refill(const Numbers& n, float speed, float maxspeed, float ahead = 0.0f)
{
	const float all = Running(speed, maxspeed) ? n.run : n.walk;
	return n.walk != n.run && Backing(ahead, speed) ? all + BACK_MORE : all;
}

// ---- the physinfo key: milliseconds, "strike,quick,full" and whether directions are shown; no key: the blade is TS's own ----

inline void WriteKey(char* out, int size, const Numbers& n)
{
	snprintf(out, size, "%d,%d,%d,%d,%d", (int)(n.strike * 1000 + 0.5f), (int)(n.quick * 1000 + 0.5f), (int)(n.full * 1000 + 0.5f), n.marks ? 1 : 0, n.bound ? 1 : 0);
	const int used = (int)strlen(out);
	const int walk = (int)(n.walk * 100 + 0.5f), run = (int)(n.run * 100 + 0.5f);
	if (n.tires > 0.0f)
		snprintf(out + used, size - used, ",%d,%d,%d,%d", walk, run, n.either ? 1 : 0, (int)(n.tires * 100 + 0.5f));
	else if (n.walk != 1.0f || n.run != 1.0f || n.either)
		snprintf(out + used, size - used, n.either ? ",%d,%d,1" : ",%d,%d", walk, run);
}

inline bool ReadKey(const char* text, Numbers& n)
{
	int a = 0, b = 0, c = 0, marks = 1, bound = 0, walk = 100, run = 100, either = 0, tires = 0;
	if (text == nullptr || text[0] == 0 || sscanf(text, "%d,%d,%d,%d,%d,%d,%d,%d,%d", &a, &b, &c, &marks, &bound, &walk, &run, &either, &tires) < 3 || a < 0 || b < 0 || c < 0)
		return false;
	n.strike = a * 0.001f;
	n.quick = b * 0.001f;
	n.full = c * 0.001f;
	n.marks = marks != 0;
	n.bound = bound != 0;
	n.walk = walk * 0.01f;
	n.run = run * 0.01f;
	n.either = either != 0;
	n.tires = tires > 0 ? tires * 0.01f : 0.0f;
	return true;
}

// ---- the direction a player asks for, on his own game ----

const float FLICK_DEGREES = 2.5f; // how far the view must have turned lately
const float FLICK_TURN = 3.0f;    // and to turn a guard that is up: following somebody must not do it
const float FLICK_FADE = 0.12f;   // seconds in which a turn is forgotten
const float FLICK_BACK = 0.8f;    // and in which the way back from a flick is
const float FLICK_KEEP = 0.25f;   // and how long the direction it gave is asked for

struct Flick
{
	float x, y; // degrees, to the left and up
	int dir;
	float left;
	float backX, backY; // what a flick turned the view by: bringing the aim back is no flick the other way
};

// Takes the way back out of a move
inline float FlickBack(float& back, float move)
{
	if (back * move >= 0.0f)
		return move;
	const float m = fabsf(move) < fabsf(back) ? move : -back;
	back += m;
	return move - m;
}

inline int FlickStep(Flick& f, float toLeft, float up, float dt, float need = FLICK_DEGREES, bool guards = false)
{
	const float fades = expf(-dt / FLICK_BACK);
	f.backX *= fades;
	f.backY *= fades;
	if (guards)
	{
		toLeft = FlickBack(f.backX, toLeft);
		up = FlickBack(f.backY, up);
	}
	const float keep = expf(-dt / FLICK_FADE);
	f.x = f.x * keep + toLeft;
	f.y = f.y * keep + up;
	f.left -= dt;
	const float ax = fabsf(f.x), ay = fabsf(f.y);
	if (ax >= need || ay >= need)
	{
		f.dir = ax >= ay ? (f.x > 0 ? DIR_LEFT : DIR_RIGHT) : (f.y > 0 ? DIR_OVER : DIR_THRUST);
		f.left = FLICK_KEEP;
		if (fabsf(f.x) > fabsf(f.backX))
			f.backX = f.x;
		if (fabsf(f.y) > fabsf(f.backY))
			f.backY = f.y;
	}
	else if (f.left <= 0.0f)
		f.dir = DIR_NONE;
	return f.dir;
}

inline int KeysDir(bool left, bool right, bool forward, bool back)
{
	if (left != right)
		return left ? DIR_LEFT : DIR_RIGHT;
	if (forward != back)
		return forward ? DIR_OVER : DIR_THRUST; // as the mouse: up the cut from above, down the thrust
	return DIR_NONE;
}
}
