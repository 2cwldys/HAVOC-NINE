// H9: the smart guns' bend rule, pure (no engine), shared by the game library (dlls/h9_smartlink.cpp, dlls/ts_bullet.cpp) and the
// client (cl_dll/ev_ts.cpp, cl_dll/ts_bullets.cpp), tested by dlls/tests/smartlink_test.cpp. ASCII only.
//
// A smart gun's shot (TS_IsSmartWeapon) that would miss goes to the live Smart Link lock (rets_api v12 SetSmartLocks) whose middle
// makes the smallest angle with the shot's line, if that angle is at most H9SMART_MAX_DEG. It aims at the middle of the lock's box
// (origin + (mins + maxs) / 2), and is traced again: blocked by anything but the lock, it stays a miss. A bent shot does scale of
// the damage. A slow bullet aimed at a lock turns toward it by at most H9SMART_TURN_DEG_PER_UNIT for each unit it flies, keeping its
// speed (by distance, not time, so that the server's steps and the client's frames curve it alike).
#pragma once

#include <math.h>

#define H9SMART_MAX_LOCKS 3
#define H9SMART_MAX_DEG 60.0f      // a lock further than this from the shot's line is not bent to
#define H9SMART_TURN_DEG_PER_UNIT 0.5f // a slow bullet's homing turn, degrees for each unit it flies
#define H9SMART_DEFAULT_SCALE 0.6f // the owner's 60%, when a lock is set with no scale (0 or less)

namespace h9smart
{
inline float Dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
inline float Len(const float *a) { return sqrtf(Dot(a, a)); }

// the middle of an entity's box: origin + (mins + maxs) / 2 (mins and maxs relative to the origin, as pev's are)
inline void Middle(const float *origin, const float *mins, const float *maxs, float *out)
{
	for (int i = 0; i < 3; i++)
		out[i] = origin[i] + (mins[i] + maxs[i]) * 0.5f;
}

// The lock to bend to: of n middles (alive[i] false skips one), the one whose direction from src makes the smallest angle with dir
// (any length), no further than maxDeg. -1 when none.
inline int Pick(const float *src, const float *dir, const float (*middles)[3], const bool *alive, int n, float maxDeg = H9SMART_MAX_DEG)
{
	const float dl = Len(dir);
	if (!(dl > 0.0f))
		return -1;
	const float minCos = cosf(maxDeg * 0.017453293f);
	int best = -1;
	float bestCos = -2.0f;
	for (int i = 0; i < n; i++)
	{
		if (alive && !alive[i])
			continue;
		const float to[3] = {middles[i][0] - src[0], middles[i][1] - src[1], middles[i][2] - src[2]};
		const float tl = Len(to);
		if (!(tl > 0.0f))
			continue;
		const float c = Dot(to, dir) / (tl * dl);
		if (c >= minCos && c > bestCos)
		{
			bestCos = c;
			best = i;
		}
	}
	return best;
}

// the unit direction from src to the target's middle; false when they are at one place
inline bool Aim(const float *src, const float *middle, float *out)
{
	const float to[3] = {middle[0] - src[0], middle[1] - src[1], middle[2] - src[2]};
	const float l = Len(to);
	if (!(l > 0.0f))
		return false;
	for (int i = 0; i < 3; i++)
		out[i] = to[i] / l;
	return true;
}

// the scale a bent shot's damage takes: the lock's own, H9SMART_DEFAULT_SCALE when it is 0 or less, at most 1
inline float Scale(float scale)
{
	if (!(scale > 0.0f))
		return H9SMART_DEFAULT_SCALE;
	return scale > 1.0f ? 1.0f : scale;
}

// The curved tracer: a quadratic curve from start through a control point on the shot's first line (dir, any length), halfway to
// the hit, to the hit. t 0..1.
inline void Control(const float *start, const float *dir, const float *hit, float *out)
{
	const float d[3] = {hit[0] - start[0], hit[1] - start[1], hit[2] - start[2]};
	const float dl = Len(dir);
	const float half = Len(d) * 0.5f;
	for (int i = 0; i < 3; i++)
		out[i] = start[i] + (dl > 0.0f ? dir[i] / dl * half : d[i] * 0.5f);
}

inline void Curve(const float *start, const float *control, const float *hit, float t, float *out)
{
	const float u = 1.0f - t;
	for (int i = 0; i < 3; i++)
		out[i] = u * u * start[i] + 2.0f * u * t * control[i] + t * t * hit[i];
}

// A homing step: dir (any length) turned toward want (from the bullet to its target, any length) by at most maxRad, keeping dir's
// length. Turned all the way when the angle is smaller. Nothing when either is zero.
inline void Turn(float *dir, const float *want, float maxRad)
{
	const float dl = Len(dir), wl = Len(want);
	if (!(dl > 0.0f) || !(wl > 0.0f) || !(maxRad > 0.0f))
		return;
	float a[3], b[3];
	for (int i = 0; i < 3; i++)
	{
		a[i] = dir[i] / dl;
		b[i] = want[i] / wl;
	}
	float c = Dot(a, b);
	if (c > 1.0f)
		c = 1.0f;
	if (c < -1.0f)
		c = -1.0f;
	const float ang = acosf(c);
	if (ang <= maxRad)
	{
		for (int i = 0; i < 3; i++)
			dir[i] = b[i] * dl;
		return;
	}
	// the part of b square to a: the plane of the turn (opposite: any square direction)
	float p[3] = {b[0] - a[0] * c, b[1] - a[1] * c, b[2] - a[2] * c};
	float pl = Len(p);
	if (!(pl > 1e-6f))
	{
		const float ax[3] = {fabsf(a[0]) < 0.9f ? 1.0f : 0.0f, fabsf(a[0]) < 0.9f ? 0.0f : 1.0f, 0.0f};
		const float k = Dot(ax, a);
		for (int i = 0; i < 3; i++)
			p[i] = ax[i] - a[i] * k;
		pl = Len(p);
	}
	const float cs = cosf(maxRad), sn = sinf(maxRad);
	for (int i = 0; i < 3; i++)
		dir[i] = (a[i] * cs + p[i] / pl * sn) * dl;
}
// The client's retrace (cl_dll/ev_ts.cpp), which may not see the lock as solid: the line from src reached the lock when the trace
// went at least as far as the lock's middle less half its box's diagonal (mins and maxs relative)
inline bool Reached(const float *src, const float *endpos, const float *middle, const float *mins, const float *maxs)
{
	const float e[3] = {endpos[0] - src[0], endpos[1] - src[1], endpos[2] - src[2]};
	const float m[3] = {middle[0] - src[0], middle[1] - src[1], middle[2] - src[2]};
	const float d[3] = {maxs[0] - mins[0], maxs[1] - mins[1], maxs[2] - mins[2]};
	return Len(e) + Len(d) * 0.5f >= Len(m);
}

// the most a slow bullet turns over a step of that many units, in radians
inline float TurnFor(float units)
{
	return units > 0.0f ? units * H9SMART_TURN_DEG_PER_UNIT * 0.017453293f : 0.0f;
}
} // namespace h9smart
