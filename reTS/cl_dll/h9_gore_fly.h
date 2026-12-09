// H9 gore: how a severed limb or a piece flies, bounces, comes to rest and lies, without the engine. The server sends where it starts,
// which way the blow went and a seed; the steps are of a fixed length, so every client sees it come to rest in the same place, whatever
// its frame rate. The trace is the caller's (the client's against the world; cl_dll/tests/gore_test.cpp's against planes).
#pragma once

#include "../dlls/h9_gore_rule.h"

namespace h9gore
{
const float FLY_STEP = 1.0f / 60.0f;
const float FLY_GRAVITY = 800.0f;
const float FLY_LONGEST = 8.0f; // seconds in the air or rolling, then it stays where it is

struct Flight
{
	V3 pos, vel;      // the middle of the piece
	Mat rot;          // how it is turned; no move in it
	V3 spinAxis;
	float spin;       // radians a second
	V3 longWay;       // its long axis, in its own space; none (0 0 0) for a round piece
	float thick;      // how high its middle lies over the ground
	float owed;       // time not stepped yet
	float flown;
	bool lying;
	float flatten;    // 1 .. 0 while it tips over onto its side
	V3 tipAxis;
	float tipAngle;
	V3 ground;        // the normal of what it lies on
};

// The way a piece leaves: along the blow, up, and a little to the side. force is the damage of the blow (0..255)
inline void Launch(Flight& f, Dice& dice, V3 from, V3 blow, float force, float yaw, V3 longWay, float thick)
{
	memset(&f, 0, sizeof(f));
	f.pos = from;
	f.longWay = longWay;
	f.thick = thick;
	f.ground = Vec(0, 0, 1);
	const float push = 60.0f + (force > 200.0f ? 200.0f : force) * 1.1f;
	const float angle = dice.Range(-3.14159265f, 3.14159265f), side = dice.Range(20.0f, 75.0f);
	f.vel = Add(Mul(blow, push * dice.Range(0.7f, 1.2f)), Vec(cosf(angle) * side, sinf(angle) * side, dice.Range(110.0f, 230.0f)));
	f.rot = About(Vec(0, 0, 1), yaw, Vec(0, 0, 0));
	f.spinAxis = Unit(Vec(dice.Range(-1, 1), dice.Range(-1, 1), dice.Range(-0.4f, 0.4f)));
	f.spin = dice.Range(4.0f, 13.0f);
}

inline void Straighten(Mat& m)
{
	V3 x = Unit(Col(m, 0)), y = Col(m, 1);
	y = Unit(Sub(y, Mul(x, Dot(x, y))));
	const V3 z = Cross(x, y);
	m.m[0][0] = x.x, m.m[1][0] = x.y, m.m[2][0] = x.z;
	m.m[0][1] = y.x, m.m[1][1] = y.y, m.m[2][1] = y.z;
	m.m[0][2] = z.x, m.m[1][2] = z.y, m.m[2][2] = z.z;
	m.m[0][3] = m.m[1][3] = m.m[2][3] = 0;
}

// trace(from, to, at, normal): true when something is in the way; landed(at, normal, speed): every time it strikes something.
template <typename Trace, typename Landed>
inline void Fly(Flight& f, float seconds, Trace trace, Landed landed)
{
	f.owed += seconds;
	for (int guard = 0; f.owed >= FLY_STEP && guard < 60; guard++)
	{
		f.owed -= FLY_STEP;
		if (f.lying)
		{
			if (f.flatten <= 0.0f)
			{
				f.owed = 0;
				return;
			}
			const float part = f.flatten < FLY_STEP * 6.0f ? f.flatten : FLY_STEP * 6.0f;
			f.flatten -= part;
			f.rot = Concat(About(f.tipAxis, f.tipAngle * part, Vec(0, 0, 0)), f.rot);
			Straighten(f.rot);
			continue;
		}
		f.flown += FLY_STEP;
		f.vel.z -= FLY_GRAVITY * FLY_STEP;
		f.rot = Concat(About(f.spinAxis, f.spin * FLY_STEP, Vec(0, 0, 0)), f.rot);
		Straighten(f.rot);
		V3 to = Add(f.pos, Mul(f.vel, FLY_STEP)), at, n;
		// the piece has a thickness: the trace goes that much further
		const V3 ahead = Mul(Unit(f.vel), f.thick);
		bool still = false;
		if (trace(f.pos, Add(to, ahead), at, n))
		{
			const float into = -Dot(f.vel, n), speed = Len(f.vel);
			to = Add(at, Mul(n, f.thick));
			V3 back, none;
			if (trace(f.pos, to, back, none)) // a corner: it does not go through its other wall
				to = f.pos;
			if (into > 0.0f)
			{
				const V3 along = Add(f.vel, Mul(n, into));
				f.vel = Add(Mul(along, 0.62f), Mul(n, into * 0.3f));
				f.spin *= 0.6f;
				landed(at, n, speed);
			}
			still = n.z > 0.7f && Len(f.vel) < 70.0f;
			f.ground = n;
		}
		f.pos = to;
		if (still || f.flown > FLY_LONGEST)
		{
			f.lying = true;
			f.vel = Vec(0, 0, 0);
			f.flatten = 0.0f;
			if (Dot(f.longWay, f.longWay) > 0.0f)
			{
				const V3 way = Unit(Turn(f.rot, f.longWay)), across = Cross(way, f.ground);
				if (Len(across) > 0.01f)
				{
					// turned about the line across both, until the long axis is at right angles to the ground's normal
					f.tipAxis = Unit(across);
					f.tipAngle = acosf(Dot(way, f.ground) > 1 ? 1 : (Dot(way, f.ground) < -1 ? -1 : Dot(way, f.ground))) - 1.57079633f;
				}
				else
				{
					f.tipAxis = AnyAcross(f.ground);
					f.tipAngle = 1.57079633f;
				}
				f.flatten = 1.0f;
			}
		}
	}
	if (f.owed > 0.25f)
		f.owed = 0.25f;
}
} // namespace h9gore
