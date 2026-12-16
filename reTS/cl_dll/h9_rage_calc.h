// ---- H9 Spice rage: the rules alone, with no engine (tested by tests/rage_test.cpp) ----------------------------------------------------
// Apollo RP's drug Spice (ARP_H9Mining, docs/ARP_MINING.txt) reddens the screen of the player who takes it: a red rage haze that builds in
// over a few seconds, holds while the dose lasts, throbbing a little, and fades out when it ends, as the sandstorm's haze comes and goes.
// The withdrawal that an addiction brings is a short red flicker now and then. h9_rage.cpp is the engine's part: the hook and the fill.
//
// The message H9Rage, to the player alone (ARP_H9Mining registers it; the server sends it only to a game whose userinfo says _h9rage 1,
// and a ScreenFade to any other): byte op, byte strength, short tenths.
//   op 1 DOSE   the haze builds in (or, while it shows, holds longer): it holds for tenths / 10 seconds, at strength (alpha 0..255)
//   op 0 END    it fades out from now, over tenths / 10 seconds (FADE when 0)
//   op 2 FIT    a flicker of tenths / 10 seconds, at strength
//   op 3 CLEAR  nothing shows any more, at once (death, a cure, a new character)
#pragma once

#include <math.h>

namespace h9rage
{
const int MSG_SIZE = 4;		  // byte op, byte strength, short tenths
const int OP_END = 0, OP_DOSE = 1, OP_FIT = 2, OP_CLEAR = 3;
const float BUILD = 3.5f;	  // seconds the haze takes to build in
const float FADE = 4.0f;	  // seconds it takes to fade out, when the message gives none
const float LONGEST = 3600.0f; // a dose is never held longer than this, whatever the message says
const float FIT_LONGEST = 3.0f;
const float PULSE = 1.3f;	  // seconds of one throb while it holds
const float THROB = 0.22f;	  // how deep the throb is: the alpha swings between 1 - THROB and 1 of the strength
const float FLICK_HZ = 9.0f;  // a fit flickers this many times a second
const int MOST = 160;		  // the strongest alpha that is ever drawn
const int RED_R = 160, RED_G = 12, RED_B = 6; // the rage's red

inline float Clamp(float v, float lo, float hi)
{
	return v < lo ? lo : v > hi ? hi : v;
}

// 0..1, the smooth step of v over 0..1
inline float Smooth(float v)
{
	v = Clamp(v, 0.0f, 1.0f);
	return v * v * (3.0f - 2.0f * v);
}

struct Msg
{
	int op;
	int strength;
	float seconds;
};

// H9Rage's bytes. False (and m untouched) for a message of another size or an unknown op.
inline bool Decode(const unsigned char* b, int n, Msg& m)
{
	if (b == nullptr || n != MSG_SIZE || b[0] > OP_CLEAR)
		return false;
	Msg r;
	r.op = b[0];
	r.strength = b[1];
	const int tenths = (int)(short)(b[2] | (b[3] << 8));
	r.seconds = tenths < 0 ? 0.0f : tenths * 0.1f;
	m = r;
	return true;
}

struct Rage
{
	float start;   // when the haze began to build; < 0: none
	float until;   // it holds until then, and fades after it
	float fade;	   // seconds the fade takes
	float peak;	   // alpha at full strength
	float fitAt;   // when the last fit began; < 0: none
	float fitLen;
	float fitPeak;
	void Clear()
	{
		start = until = fitAt = -1.0f;
		fade = FADE;
		peak = fitLen = fitPeak = 0.0f;
	}
	Rage() { Clear(); }
};

// 0..1: how far the haze has come in at the time now, from the build in, the hold and the fade out. A clock that went back (a new map) is none.
inline float Level(const Rage& r, float now)
{
	if (r.start < 0.0f || now < r.start)
		return 0.0f;
	const float in = Smooth((now - r.start) / BUILD);
	if (now < r.until)
		return in;
	// out from what it had come to at the end, so a dose ended while it built in does not jump
	const float atEnd = Smooth((r.until - r.start) / BUILD);
	return r.fade <= 0.0f ? 0.0f : atEnd * (1.0f - Smooth((now - r.until) / r.fade));
}

// A dose: the haze builds in from what shows now (nothing, or a fade under way) and holds for seconds
inline void Dose(Rage& r, float now, float seconds, int strength)
{
	seconds = Clamp(seconds, 0.0f, LONGEST);
	const float cur = Level(r, now);
	if (cur <= 0.0f)
		r.start = now;
	else if (now >= r.until)
	{
		// it was fading: build in again from where it stands, the start set back so far that the build in gives what shows now
		float t = 0.0f;
		while (t < BUILD && Smooth(t / BUILD) < cur)
			t += 0.05f;
		r.start = now - t;
	}
	r.until = now + seconds;
	r.fade = FADE;
	r.peak = Clamp((float)strength, 0.0f, (float)MOST);
}

// The end of a dose: it fades out from now (nothing when it has faded already)
inline void End(Rage& r, float now, float fade)
{
	if (r.start < 0.0f || now >= r.until)
		return;
	r.until = now < r.start ? r.start : now;
	r.fade = fade > 0.0f ? Clamp(fade, 0.1f, 30.0f) : FADE;
}

inline void Fit(Rage& r, float now, float seconds, int strength)
{
	r.fitAt = now;
	r.fitLen = Clamp(seconds, 0.1f, FIT_LONGEST);
	r.fitPeak = Clamp((float)strength, 0.0f, (float)MOST);
}

// The message applied at the time now
inline void Apply(Rage& r, const Msg& m, float now)
{
	if (m.op == OP_DOSE)
		Dose(r, now, m.seconds, m.strength);
	else if (m.op == OP_END)
		End(r, now, m.seconds);
	else if (m.op == OP_FIT)
		Fit(r, now, m.seconds, m.strength);
	else
		r.Clear();
}

// The throb of a held haze, 1 - THROB .. 1
inline float Throb(float now)
{
	const float s = sinf(now * 6.2831853f / PULSE);
	return 1.0f - THROB * 0.5f * (1.0f - s);
}

// A fit's alpha at the time now: it flickers on and off, each flash weaker than the last, and is gone after its length
inline float FitAlpha(const Rage& r, float now)
{
	if (r.fitAt < 0.0f || now < r.fitAt)
		return 0.0f;
	const float t = now - r.fitAt;
	if (t >= r.fitLen)
		return 0.0f;
	const float left = 1.0f - t / r.fitLen;
	const float flick = sinf(t * 6.2831853f * FLICK_HZ) > -0.3f ? 1.0f : 0.2f;
	return r.fitPeak * left * flick;
}

// The cvar cl_h9_rage: 0 off, 1 full, held to that
inline float Strength(float cvar)
{
	return Clamp(cvar, 0.0f, 1.0f);
}

// The alpha to fill the screen with, 0..MOST: the haze (throbbing while it holds) or a fit, whichever is stronger, times the cvar
inline int Alpha(const Rage& r, float now, float cvar)
{
	const float haze = Level(r, now) * r.peak * (now < r.until ? Throb(now) : 1.0f);
	const float fit = FitAlpha(r, now);
	const float a = (haze > fit ? haze : fit) * Strength(cvar);
	return (int)(Clamp(a, 0.0f, (float)MOST) + 0.5f);
}

// True while anything of it still shows
inline bool Showing(const Rage& r, float now)
{
	return Level(r, now) > 0.0f || FitAlpha(r, now) > 0.0f;
}
} // namespace h9rage
