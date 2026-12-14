// ---- H9 implant effects: the rules alone, with no engine (tested by tests/implantfx_test.cpp) ---------------------------------------
// The Sandevistan's look and sound on the client (msscript/design/implants.md, sections 4, 5 and 8). h9_implantfx.cpp is the engine's
// part: the hooks, the drawing and the afterimages' temporary entities.
//
// Two messages come in. MSImp op 3 FX, to the user alone (read by ms/implanthud_calc.h, handed over through
// MSImplantHud_SetFxHandler): effect, on, the percent the others run at, the seconds it lasts. It starts or stops the user's run: the
// green tint, the world's sounds pitched down and the trail at the screen's edges. MSImpGhost, to every game that reads MSImp (the
// userinfo key _msimp), the user's included: byte effect, byte entindex, byte on, short tenths it lasts. While it runs that player leaves
// afterimages along his path, a few a second, each fading over GHOST_LIFE seconds; a bot as well as a player, since the server sends it.
#pragma once

#include <math.h>
#include <stdlib.h>
#include <string.h>

namespace h9ifx
{
const int FX_SANDEVISTAN = 1;
const int FX_KERENZIKOV = 2;   // Kerenzikov and the reflex tuner: the same look in amber
const int FX_LAST = 2;		   // the effects this client knows; another is ignored
const int GHOST_MSG_SIZE = 5;  // MSImpGhost: byte effect, byte entindex, byte on, short tenths
const int MAX_ENTS = 129;	   // player entindexes 1..128
const float LONGEST = 60.0f;   // seconds: a run is never longer, whatever the message says
const float EASE_IN = 0.25f;   // seconds the tint and the pitch take to come in
const float EASE_OUT = 0.6f;   // and to go
const float SLOWEST = 0.15f;   // the world's sounds are never pitched lower than this factor
const int TINT_R = 40, TINT_G = 255, TINT_B = 110; // the Sandevistan's green
const int KTINT_R = 255, KTINT_G = 170, KTINT_B = 40; // Kerenzikov's amber
const float TINT_ALPHA = 38.0f;					   // the tint's alpha (0..255) at full strength
const float GHOST_EVERY = 0.12f; // seconds between two afterimages, at the least (about eight a second)
const float GHOST_STILL = 0.3f;	 // while he stands still, one every this many seconds
const float GHOST_MOVE = 6.0f;	 // units he must have moved for an afterimage sooner than that
const float GHOST_LIFE = 0.4f;	 // seconds an afterimage lasts
const float GHOST_AMT = 140.0f;	 // its renderamt when new (additive copy; the shell's thickness, amt / 128 units)
const int TRAIL_LAYERS = 3;

// ---- the messages ----

struct Ghost
{
	int effect;
	int ent;
	bool on;
	float seconds;
};

// MSImpGhost's bytes. False (and g untouched) for a message of another size, an unknown effect or an entindex out of range.
inline bool DecodeGhost(const unsigned char* b, int n, Ghost& g)
{
	if (b == nullptr || n != GHOST_MSG_SIZE)
		return false;
	Ghost r;
	r.effect = b[0];
	r.ent = b[1];
	r.on = b[2] != 0;
	const int tenths = (int)(short)(b[3] | (b[4] << 8));
	r.seconds = tenths < 0 ? 0.0f : tenths * 0.1f;
	if (r.effect < 1 || r.effect > FX_LAST || r.ent < 1 || r.ent >= MAX_ENTS)
		return false;
	if (r.seconds > LONGEST)
		r.seconds = LONGEST;
	g = r;
	return true;
}

// ---- the user's run: the tint, the pitch and the trail ----

struct Run
{
	float start; // client time it began; < 0: none
	float end;	 // client time it ends (or ended)
	int rate;	 // percent the others run at, 1..100
	int effect;	 // FX_*: which implant runs (its colour)

	void Clear()
	{
		start = -1.0f;
		end = -1.0f;
		rate = 100;
		effect = FX_SANDEVISTAN;
	}
};

inline float Clamp(float v, float lo, float hi)
{
	return v < lo ? lo : v > hi ? hi : v;
}

inline float Smooth(float t)
{
	t = Clamp(t, 0.0f, 1.0f);
	return t * t * (3.0f - 2.0f * t);
}

// FX on: a run from now for that long, at that rate. A run already going keeps its start (no second ease in) and takes the new end.
inline void Start(Run& r, float now, float seconds, int rate, int effect = FX_SANDEVISTAN)
{
	if (effect < 1 || effect > FX_LAST)
		effect = FX_SANDEVISTAN;
	seconds = Clamp(seconds, 0.0f, LONGEST);
	if (rate < 1)
		rate = 1;
	if (rate > 100)
		rate = 100;
	const bool going = r.start >= 0.0f && now >= r.start && now < r.end;
	if (!going)
		r.start = now;
	r.end = now + seconds;
	r.rate = rate;
	r.effect = effect;
}

// FX off: it ends now (eases out from here); nothing when it has ended already.
inline void Stop(Run& r, float now)
{
	if (r.start >= 0.0f && now < r.end)
		r.end = now < r.start ? r.start : now;
}

// 0..1: how strong the effects are at the time now. Eases in over EASE_IN from the start and out over EASE_OUT after the end; a
// clock that went back (a new map) reads as no run.
inline float Envelope(const Run& r, float now)
{
	if (r.start < 0.0f || now < r.start)
		return 0.0f;
	const float in = Smooth((now - r.start) / EASE_IN);
	if (now < r.end)
		return in;
	// out from the strength it had at the end, so a run stopped while it came in does not jump
	const float atEnd = Smooth((r.end - r.start) / EASE_IN);
	return atEnd * (1.0f - Smooth((now - r.end) / EASE_OUT));
}

// True while anything of the run still shows or sounds
inline bool Alive(const Run& r, float now)
{
	return r.start >= 0.0f && now >= r.start && now < r.end + EASE_OUT;
}

// The world's slow factor for the user's sounds (1: normal): at full strength the rate, never under SLOWEST.
inline float WorldSlow(float envelope, int rate)
{
	const float target = Clamp(rate * 0.01f, SLOWEST, 1.0f);
	return 1.0f - Clamp(envelope, 0.0f, 1.0f) * (1.0f - target);
}

// Whether a sound made by entity idx is pitched by the world's slow: not the user's own; a player only when both have a team and the
// teams differ (the Sandevistan never slows teammates, and on the adventure's co-op maps every player is one); everything else (the
// world, monsters, what they throw) is.
inline bool Slows(int idx, int local, bool isPlayer, int localTeam, int otherTeam)
{
	if (idx == local && idx > 0)
		return false;
	if (!isPlayer)
		return true;
	return localTeam > 0 && otherTeam > 0 && localTeam != otherTeam;
}

// The factor a sound's pitch is worked out from: TS's own (base, g_flClientSlow) times the world's, when the source is slowed
inline float SoundSlow(float base, float world, bool slows)
{
	if (!slows)
		return base;
	const float s = base * world;
	return s < 0.05f ? 0.05f : s;
}

// The cvar cl_h9_implantfx: 0 off, 1 full; anything else held to that
inline float Level(float cvar)
{
	return Clamp(cvar, 0.0f, 1.0f);
}

// The tint's alpha, 0..255
inline int TintAlpha(float envelope, float level)
{
	return (int)(TINT_ALPHA * Clamp(envelope, 0.0f, 1.0f) * Level(level) + 0.5f);
}

// One copy of the picture over the screen's edges: drawn zoom times larger around the middle, at that alpha at the very edge and
// fading to nothing at inset (a share of the half width and half height) from it.
struct Layer
{
	float zoom;
	float alpha;
	float inset;
};

// The trail at the edges: TRAIL_LAYERS copies, each a little larger and fainter, breathing with the time. Returns how many to draw (0
// when nothing shows).
inline int Trail(float envelope, float level, float now, Layer out[TRAIL_LAYERS])
{
	const float k = Clamp(envelope, 0.0f, 1.0f) * Level(level);
	if (k <= 0.004f)
		return 0;
	for (int i = 0; i < TRAIL_LAYERS; i++)
	{
		const float breath = 1.0f + 0.25f * sinf(now * 6.0f + i * 2.1f);
		out[i].zoom = 1.0f + 0.018f * (i + 1) * breath * k;
		out[i].alpha = 0.32f * k / (float)(i + 1);
		out[i].inset = 0.42f;
	}
	return TRAIL_LAYERS;
}

// Where the screen at (x, y) samples the copy for a layer of that zoom, in 0..1 over the screen: toward the middle by the zoom, so what
// is near the edge is drawn pushed out, as if left behind.
inline void TrailUV(float x, float y, float w, float h, float zoom, float& u, float& v)
{
	const float cx = w * 0.5f, cy = h * 0.5f;
	const float sx = cx + (x - cx) / zoom, sy = cy + (y - cy) / zoom;
	u = Clamp(sx / w, 0.0f, 1.0f);
	v = Clamp(1.0f - sy / h, 0.0f, 1.0f);
}

// ---- the afterimages ----

struct Trailer
{
	float until;	 // client time it stops; < 0: not trailing
	float last;		 // client time of the last afterimage; < 0: none yet
	float at[3];	 // where he was then
	int effect;
};

struct Trailers
{
	Trailer t[MAX_ENTS];
	void Clear()
	{
		for (int i = 0; i < MAX_ENTS; i++)
		{
			t[i].until = -1.0f;
			t[i].last = -1.0f;
			t[i].at[0] = t[i].at[1] = t[i].at[2] = 0.0f;
			t[i].effect = 0;
		}
	}
};

// MSImpGhost: on starts (or lengthens) that player's trail for that long; off stops it
inline void Apply(Trailers& s, const Ghost& g, float now)
{
	Trailer& t = s.t[g.ent];
	if (g.on && g.seconds > 0.0f)
	{
		if (t.until < now)
			t.last = -1.0f;
		t.until = now + g.seconds;
		t.effect = g.effect;
	}
	else
		t.until = -1.0f;
}

inline bool Trailing(const Trailers& s, int ent, float now)
{
	return ent >= 1 && ent < MAX_ENTS && s.t[ent].until >= now;
}

// Whether a new afterimage is due: the first at once; then not sooner than GHOST_EVERY, and only once he has moved GHOST_MOVE units,
// or GHOST_STILL has gone by while he stood. A clock that went back starts again.
inline bool GhostDue(float now, float last, float moved)
{
	if (last < 0.0f || now < last)
		return true;
	const float dt = now - last;
	return dt >= GHOST_EVERY && (moved >= GHOST_MOVE || dt >= GHOST_STILL);
}

// 0..1: how much of an afterimage is left at that age (1 new, 0 gone), fading faster at first
inline float GhostFade(float age)
{
	const float t = 1.0f - Clamp(age / GHOST_LIFE, 0.0f, 1.0f);
	return t * t;
}

// The afterimage's frame frozen at the time now, in curstate.frame's 0..255, from the owner's sequence as the studio renderer would
// estimate it (CStudioModelRenderer::StudioEstimateFrame): his frame, animtime and framerate, the sequence's fps and frame count, and
// whether it loops.
inline float FrozenFrame(float frame, float animtime, float framerate, float fps, int numframes, bool looping, float now)
{
	if (numframes <= 1)
		return 0.0f;
	const float last = (float)(numframes - 1);
	float f = frame * last / 256.0f;
	if (now >= animtime)
		f += (now - animtime) * framerate * fps;
	if (looping)
	{
		f -= (float)(int)(f / last) * last;
		if (f < 0.0f)
			f += last;
	}
	else
		f = Clamp(f, 0.0f, last - 0.001f);
	return Clamp(f * 256.0f / last, 0.0f, 255.996f);
}

// The colour of an effect's afterimage, scaled by what is left of it (additive: darker is fainter)
inline void EffectRGB(int effect, int& r, int& g, int& b)
{
	if (effect == FX_KERENZIKOV)
	{
		r = KTINT_R;
		g = KTINT_G;
		b = KTINT_B;
	}
	else
	{
		r = TINT_R;
		g = TINT_G;
		b = TINT_B;
	}
}

inline void GhostColor(int effect, float fade, int& r, int& g, int& b)
{
	fade = Clamp(fade, 0.0f, 1.0f);
	int cr, cg, cb;
	EffectRGB(effect, cr, cg, cb); // the Sandevistan's green, Kerenzikov's amber
	r = (int)(cr * fade + 0.5f);
	g = (int)(cg * fade + 0.5f);
	b = (int)(cb * fade + 0.5f);
}

// The test command's numbers: seconds 0.1..LONGEST (5 when missing), rate 5..100 (30 when missing)
inline void TestArgs(const char* secs, const char* rate, float& seconds, int& r)
{
	seconds = (secs && secs[0]) ? (float)atof(secs) : 5.0f;
	if (!(seconds >= 0.1f))
		seconds = 0.1f;
	if (seconds > LONGEST)
		seconds = LONGEST;
	r = (rate && rate[0]) ? atoi(rate) : 30;
	if (r < 5)
		r = 5;
	if (r > 100)
		r = 100;
}

} // namespace h9ifx
