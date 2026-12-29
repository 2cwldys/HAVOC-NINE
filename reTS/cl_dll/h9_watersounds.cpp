/*
h9_watersounds.cpp -- H9: what rounds and blasts sound like when they meet water, and incoming fire

cl_h9_watersounds (1; 0 = TS as before, nothing here plays)
  a round entering water: a small splash where its path crosses the surface (every shot this client sees, the local
	player's and everyone else's: EV_TSBulletHit is called for each surface a round reaches, with the path's start);
  a grenade's blast in water or just above it: a big splash and a muffled boom at the surface (TSP_Explosion);
  under water (the view, which is where the listener is): a round of someone else's that passes within 48 units gives
	a dull, muffled whizz along its path. The engine's own under-water sound (its DSP room when the view is in water)
	is left as it is and applies to these too.
cl_h9_nearmiss (1; 0 = TS's own whizz, at the listener, as before)
  a round of someone else's that passes within 64 units in the air and misses whizzes higher than TS's own, placed
	on its path where it passes closest, so it pans; it takes the place of TS's whizz (TS_FireCore), never both.
cl_h9_muzzlecrack (1; 0 none), cl_h9_muzzlecrack_dist (768)
  a short, sharp crack on the shot of anyone firing toward the local player (his aim within 20 degrees of the
	listener) and closer than cl_h9_muzzlecrack_dist, placed at the shooter, fading to nothing at that distance.
	Its file peaks 8 dB under full scale where the guns' fire sounds peak at full scale, and it plays at most at
	volume 0.5: the gun's own sound always leads. The guns' sounds are not touched.

cl_h9_watertrails (1; 0 none)
  the part of every round's path that lies under water (the local player's and everyone else's) gets the engine's
	bubble trail (R_BubbleTrail, sprites/bubble.spr, as HL's UTIL_BubbleTrail): one bubble every 16 units, at most 24
	a round and 160 a second, rising to the surface; a grenade the client sees moving under water leaves one too.
	The game's server also sends a bubble trail (TE_BUBBLETRAIL, UTIL_BubbleTrail in TS_FireBullets) for a shot whose
	start or end lies in water by its own test: its bubbles cover the whole path, from the gun on.

Rate limits: a shooter's splashes at most every 0.09 s (automatic fire, a shotgun's pellets), all splashes at most
14 a second; the whizzes every 0.1 s; a shooter's crack every 0.06 s (akimbo's two barrels make one).
Sounds: player/pl_slosh1..4 and pl_wade1..4 (Half-Life's, shipped with the game), weapons/whizz1..5 (TS's), and
h9/water/boom_under.wav, h9/water/whizz_under1..3.wav, h9/crack/crack1..3.wav (H9's own, made by
tools/gensounds.py from noise and sines). Each sound played prints a developer line "H9SND <what> ..." (developer 1).
*/

#include "hud.h"
#include "cl_util.h"
#include "const.h"
#include "cl_entity.h"
#include "com_model.h"
#include "r_efx.h"
#include "entity_state.h"
#include "event_api.h"
#include "pm_defs.h"
#include "pmtrace.h"

#include "h9_watersounds.h"
#include "h9_stimpact.h" // H9 Strategy: a round from far off snaps past

#include <string.h>
#include <stdio.h>
#include <math.h>

extern Vector v_origin; // view.cpp: the view origin, where the listener is

static Vector V(const float* p)
{
	return Vector(p[0], p[1], p[2]);
}


static cvar_t* s_cvWater = nullptr;
static cvar_t* s_cvNearMiss = nullptr;
static cvar_t* s_cvCrack = nullptr;
static cvar_t* s_cvCrackDist = nullptr;
static cvar_t* s_cvTrails = nullptr;
static float s_trailWindow = -1.0f; // the second the bubble count is for
static int s_trailBubbles = 0;

static const int kMaxShooters = 129;
static float s_lastSplash[kMaxShooters];
static float s_lastCrack[kMaxShooters];
static float s_splashWindow = -1.0f; // the second the splash count is for
static int s_splashCount = 0;
static float s_lastWhizz = -1.0f;
static float s_lastBoom = -1.0f;

void H9Snd_Init()
{
	s_cvWater = CVAR_CREATE("cl_h9_watersounds", "1", FCVAR_ARCHIVE);        // H9: splashes, the blast in water, the whizz under water (0 off)
	s_cvNearMiss = CVAR_CREATE("cl_h9_nearmiss", "1", FCVAR_ARCHIVE);        // H9: incoming rounds whizz on their path, higher than TS's (0 TS's own)
	s_cvCrack = CVAR_CREATE("cl_h9_muzzlecrack", "1", FCVAR_ARCHIVE);        // H9: the crack of fire aimed at you (0 off)
	s_cvCrackDist = CVAR_CREATE("cl_h9_muzzlecrack_dist", "768", FCVAR_ARCHIVE); // H9: the crack fades to nothing at this distance
	s_cvTrails = CVAR_CREATE("cl_h9_watertrails", "1", FCVAR_ARCHIVE);      // H9: bubbles along the part of a round's path under water (0 off)
	for (int i = 0; i < kMaxShooters; i++)
		s_lastSplash[i] = s_lastCrack[i] = -1.0f;
}

static bool On(cvar_t* cv)
{
	return cv != nullptr && cv->value != 0.0f;
}

static float Now()
{
	return gEngfuncs.GetClientTime();
}

// a time stamp from a map before this one (the client's time starts again) does not hold anything back
static bool Due(float& last, float gap)
{
	const float now = Now();
	if (last >= 0.0f && now >= last && now - last < gap)
		return false;
	last = now;
	return true;
}

static bool IsWater(const float* p)
{
	const int c = gEngfuncs.PM_PointContents((float*)p, nullptr);
	return c == CONTENTS_WATER || c == CONTENTS_SLIME || c == CONTENTS_LAVA;
}

static bool IsWater(const Vector& v)
{
	const float p[3] = {v.x, v.y, v.z};
	return IsWater(p);
}

static int ShooterSlot(int idx)
{
	return (idx >= 0 && idx < kMaxShooters) ? idx : 0;
}

static bool IsLocal(int idx)
{
	cl_entity_t* local = gEngfuncs.GetLocalPlayer();
	return local != nullptr && local->index == idx;
}

static float Dot(const Vector& a, const Vector& b)
{
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

// the point of the segment a-b nearest p
static Vector Nearest(const Vector& a, const Vector& b, const Vector& p, float* t)
{
	const Vector ab = b - a;
	const float len2 = Dot(ab, ab);
	float u = len2 > 0.0f ? Dot(p - a, ab) / len2 : 0.0f;
	if (u < 0.0f) u = 0.0f;
	if (u > 1.0f) u = 1.0f;
	if (t) *t = u;
	return a + ab * u;
}

static void Play(const Vector& at, const char* sample, float vol, float attn, int pitch)
{
	gEngfuncs.pEventAPI->EV_PlaySound(0, (float*)&at, CHAN_STATIC, sample, vol, attn, 0, pitch);
}

// the water's surface above a point in it (searched up to 1024 units)
static float SurfaceAbove(const Vector& p)
{
	Vector q = p;
	for (int i = 0; i < 128; i++)
	{
		q.z += 8.0f;
		if (!IsWater(q))
			return q.z - 4.0f;
	}
	return q.z;
}

// bubbles from a to b (both under water) that rise to the surface and vanish there: the engine's own effect
// (R_BubbleTrail, sprites/bubble.spr, as HL's UTIL_BubbleTrail), one bubble every 16 units, at most 24 a path and
// 160 a second
static void Trail(const Vector& a, const Vector& b, const char* what, int idx)
{
	if (!On(s_cvTrails))
		return;
	const float len = (b - a).Length();
	int count = (int)(len / 16.0f) + 1;
	if (count > 24)
		count = 24;
	const float now = Now();
	if (s_trailWindow < 0.0f || now < s_trailWindow || now - s_trailWindow >= 1.0f)
	{
		s_trailWindow = now;
		s_trailBubbles = 0;
	}
	if (s_trailBubbles + count > 160)
		count = 160 - s_trailBubbles;
	if (count <= 0)
		return;
	const int model = gEngfuncs.pEventAPI->EV_FindModelIndex("sprites/bubble.spr");
	if (model <= 0)
		return;
	s_trailBubbles += count;
	const float top = SurfaceAbove(a.z > b.z ? a : b);
	// the engine lets a bubble rise to the start's height + height: the start is a, so the surface is top - a.z above it
	gEngfuncs.pEfxAPI->R_BubbleTrail((float*)&a, (float*)&b, top - a.z, model, count, 8.0f);
	gEngfuncs.Con_DPrintf("H9SND trail %s %d bubbles length %.0f shooter %d\n", what, count, len, idx);
}

void H9Snd_BulletHit(int idx, const float* src, const float* hit)
{
	if ((!On(s_cvWater) && !On(s_cvTrails)) || src == nullptr || hit == nullptr)
		return;

	const Vector a = V(src), b = V(hit);
	const Vector d = b - a;
	const float len = d.Length();
	if (len < 1.0f)
		return;

	// the hit point itself is on the floor or a wall: a point just short of it says whether the round ends in water
	const Vector dir = d * (1.0f / len);
	const Vector inside = b - dir * 2.0f;
	if (!IsWater(inside))
		return;

	// a round fired under water: all of its path is under water, no splash
	if (IsWater(a))
	{
		Trail(a, inside, "round", idx);
		return;
	}

	// where it crosses the surface: between a point in the air and one in the water
	Vector lo = a, hi = inside;
	for (int i = 0; i < 14; i++)
	{
		const Vector m = (lo + hi) * 0.5f;
		if (IsWater(m))
			hi = m;
		else
			lo = m;
	}

	Trail(hi, inside, "round", idx);
	if (!On(s_cvWater))
		return;

	const int slot = ShooterSlot(idx);
	if (!Due(s_lastSplash[slot], 0.09f))
		return;
	const float now = Now();
	if (s_splashWindow < 0.0f || now < s_splashWindow || now - s_splashWindow >= 1.0f)
	{
		s_splashWindow = now;
		s_splashCount = 0;
	}
	if (++s_splashCount > 14)
		return;

	char sample[32];
	sprintf(sample, "player/pl_slosh%d.wav", gEngfuncs.pfnRandomLong(1, 4));
	Play(hi, sample, gEngfuncs.pfnRandomFloat(0.45f, 0.55f), ATTN_NORM, gEngfuncs.pfnRandomLong(150, 175));
	gEngfuncs.Con_DPrintf("H9SND splash %.0f %.0f %.0f shooter %d\n", hi.x, hi.y, hi.z, idx);
}

bool H9Snd_ShotPath(int idx, const float* srcp, const float* hitp, const float* dirp)
{
	const Vector src = V(srcp), hit = V(hitp), dir = V(dirp);
	if (IsLocal(idx))
		return false; // the player's own rounds never whizz or crack at him

	const bool nearmiss = On(s_cvNearMiss);
	Vector ear = v_origin;

	// the crack: fire aimed within 20 degrees of the listener, from closer than cl_h9_muzzlecrack_dist
	if (On(s_cvCrack))
	{
		const Vector toEar = ear - src;
		const float dist = toEar.Length();
		const float maxDist = (s_cvCrackDist != nullptr && s_cvCrackDist->value > 0.0f) ? s_cvCrackDist->value : 768.0f;
		if (dist > 1.0f && dist < maxDist && Dot(toEar * (1.0f / dist), dir) > 0.9397f) // cos 20 degrees
		{
			const int slot = ShooterSlot(idx);
			if (Due(s_lastCrack[slot], 0.06f))
			{
				const float fade = 1.0f - dist / maxDist;
				char sample[32];
				sprintf(sample, "h9/crack/crack%d.wav", gEngfuncs.pfnRandomLong(1, 3));
				Play(src, sample, 0.5f * fade * fade, ATTN_NORM, gEngfuncs.pfnRandomLong(95, 110));
				gEngfuncs.Con_DPrintf("H9SND crack shooter %d dist %.0f vol %.2f\n", idx, dist, 0.5f * fade * fade);
			}
		}
	}

	float t = 0.0f;
	const Vector pt = Nearest(src, hit, ear, &t);
	const float miss = (pt - ear).Length();

	// under water: the round's path within 48 units of the listener
	if (On(s_cvWater) && IsWater(ear))
	{
		if (miss < 48.0f && t > 0.0f && t < 1.0f && Due(s_lastWhizz, 0.1f))
		{
			char sample[32];
			sprintf(sample, "h9/water/whizz_under%d.wav", gEngfuncs.pfnRandomLong(1, 3));
			Play(pt, sample, 0.7f, ATTN_NORM, gEngfuncs.pfnRandomLong(90, 110));
			gEngfuncs.Con_DPrintf("H9SND whizz_under shooter %d miss %.0f\n", idx, miss);
		}
		return nearmiss; // under water the air's whizz does not play
	}

	if (!nearmiss)
		return false; // TS's own whizz, as before

	if (t > 0.0f && t < 1.0f)
		H9Imp_Snap(pt, miss, (src - ear).Length());

	// in the air: a round that passes within 64 units and goes on past the listener
	if (miss < 64.0f && t > 0.0f && t < 1.0f && (hit - src).Length() > 100.0f && Due(s_lastWhizz, 0.1f))
	{
		char sample[32];
		sprintf(sample, "weapons/whizz%d.wav", gEngfuncs.pfnRandomLong(1, 5));
		const float vol = miss < 16.0f ? 1.0f : 16.0f / miss;
		Play(pt, sample, vol, ATTN_NORM, gEngfuncs.pfnRandomLong(125, 140));
		gEngfuncs.Con_DPrintf("H9SND nearmiss shooter %d miss %.0f\n", idx, miss);
	}
	return true;
}

void H9Snd_Explosion(const float* originp)
{
	const Vector origin = V(originp);
	if (!On(s_cvWater))
		return;

	// the surface: up from a blast in the water, or down from one just above it
	Vector surface;
	bool found = false;
	if (IsWater(origin))
	{
		Vector p = origin;
		for (int i = 0; i < 64 && !found; i++)
		{
			const Vector up = p + Vector(0.0f, 0.0f, 8.0f);
			if (!IsWater(up))
			{
				surface = up;
				found = true;
			}
			p = up;
		}
	}
	else
	{
		for (int i = 1; i <= 12 && !found; i++)
		{
			const Vector down = origin - Vector(0.0f, 0.0f, 8.0f * i);
			if (IsWater(down))
			{
				surface = down + Vector(0.0f, 0.0f, 8.0f);
				found = true;
			}
		}
	}
	if (!found || !Due(s_lastBoom, 0.3f))
		return;

	char sample[32];
	sprintf(sample, "player/pl_wade%d.wav", gEngfuncs.pfnRandomLong(1, 4));
	Play(surface, sample, 1.0f, 0.5f, gEngfuncs.pfnRandomLong(60, 70));
	Play(surface, "h9/water/boom_under.wav", 0.8f, 0.4f, gEngfuncs.pfnRandomLong(95, 105));
	gEngfuncs.Con_DPrintf("H9SND blast_splash %.0f %.0f %.0f in_water %d\n", surface.x, surface.y, surface.z, IsWater(origin) ? 1 : 0);
}

// grenades in water (any entity with a grenade model the client sees): a trail from where it was to where it is,
// every 0.1 s while it moves under water
void H9Snd_Frame()
{
	if (!On(s_cvTrails))
		return;
	static Vector s_last[2048];
	static float s_seen[2048];
	static float s_lastTrail = -1.0f;
	const float now = Now();
	const bool due = s_lastTrail < 0.0f || now < s_lastTrail || now - s_lastTrail >= 0.1f;
	if (!due)
		return;
	s_lastTrail = now;
	cl_entity_t* local = gEngfuncs.GetLocalPlayer();
	if (local == nullptr)
		return;
	const int maxClients = gEngfuncs.GetMaxClients();
	for (int i = maxClients + 1; i < 2048; i++)
	{
		cl_entity_t* e = gEngfuncs.GetEntityByIndex(i);
		if (e == nullptr)
			break;
		if (e->model == nullptr || e->curstate.messagenum != local->curstate.messagenum
			|| strstr(e->model->name, "grenade") == nullptr)
		{
			s_seen[i] = -1.0f;
			continue;
		}
		const Vector at = e->origin;
		if (s_seen[i] >= 0.0f && now - s_seen[i] < 0.5f && IsWater(at) && IsWater(s_last[i]) && (at - s_last[i]).Length() > 2.0f)
			Trail(s_last[i], at, "grenade", i);
		s_last[i] = at;
		s_seen[i] = now;
	}
}
