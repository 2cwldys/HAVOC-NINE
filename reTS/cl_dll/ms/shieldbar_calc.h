// ---- MS shield bar: the rules alone, with no engine (tested by shieldbar_test.cpp) ------------------------------------------------
// The server's message MSShield read from its bytes, the shield's points at a moment (the recharge run on the client's clock from
// the rate sent), the flashes (the break, a hit, the recharge's pulse) and their colours, and where the bar stands on the screen.
// shieldbar.cpp asks the engine for the rest.
#pragma once

#include <math.h>
#include <string.h>

namespace msshield
{
const int PROTOCOL = 1; // _msshield: the MSShield this client reads (msscript's SH_PROTOCOL)
const int MSG_MAX = 32;
const int MSG_SHOW_SIZE = 1 + 2 + 2 + 1 + 2 + 2;
const int MSG_SHOW_SIZE_HEALTH = MSG_SHOW_SIZE + 1; // a server from the feedback cues on adds a byte: the class's most health
const float STALE = 12.0f;		 // seconds with no message after which the bar is not drawn (the server resends every 5)
const float BREAK_FLASH = 0.7f;	 // seconds the break's red flash takes to fade
const float HIT_FLASH = 0.25f;	 // seconds a hit's brightening takes to fade
const float PULSE_PERIOD = 0.6f; // seconds of one pulse while it comes back
const float HIT_MIN = 2.0f;		 // points lost below the client's own count that make a hit

enum
{
	OP_SHOW = 1, // short points, short most, byte flags, short points a second it comes back at, short tenths until it starts
	OP_HIDE = 2,
};
enum
{
	FLAG_BROKEN = 1,	 // emptied by a blow and not yet coming back
	FLAG_RECHARGING = 2, // coming back now
};

struct State
{
	bool shown;
	int points, max, flags, rate;
	float wait;	   // seconds after `at` until it starts to come back (0: now, when it is not full)
	float at;	   // the client's time the last message came
	float breakAt; // the last break, 0: none
	float hitAt;   // the last hit, 0: none
	int maxHealth; // the player's most health (the class's: the Heavy's 150), 0: the server did not say
	void Clear()
	{
		memset(this, 0, sizeof(*this));
	}
};

inline int Short(const unsigned char* p)
{
	return (short)(p[0] | (p[1] << 8));
}

// The points at a moment: the last ones sent, plus what came back since the recharge started, never past the most
inline float ValueAt(const State& s, float now)
{
	if (!s.shown)
		return 0;
	float v = (float)s.points;
	if (s.points < s.max && s.rate > 0)
	{
		const float start = s.at + s.wait;
		if (now > start)
			v += s.rate * (now - start);
	}
	if (v > s.max)
		v = (float)s.max;
	return v;
}

// Coming back at a moment (the server's flag, or its wait run out on the client's clock)
inline bool Recharging(const State& s, float now)
{
	return s.shown && s.points < s.max && s.rate > 0 && now >= s.at + s.wait && ValueAt(s, now) < s.max;
}

// Broken at a moment: empty and not yet coming back
inline bool Broken(const State& s, float now)
{
	return s.shown && ValueAt(s, now) <= 0 && !Recharging(s, now);
}

// The message's bytes into the state, at the client's time now. False (and the state untouched) when it is not one this
// client reads
inline bool Decode(const unsigned char* buf, int size, float now, State& s)
{
	if (!buf || size <= 0 || size > MSG_MAX)
		return false;
	const int op = buf[0];
	if (op == OP_HIDE)
	{
		s.Clear();
		return true;
	}
	if (op != OP_SHOW || size < MSG_SHOW_SIZE)
		return false;
	int points = Short(buf + 1), max = Short(buf + 3);
	const int flags = buf[5];
	int rate = Short(buf + 6), wait = Short(buf + 8);
	if (max < 1)
		max = 1;
	if (points < 0)
		points = 0;
	if (points > max)
		points = max;
	if (rate < 0)
		rate = 0;
	if (wait < 0)
		wait = 0;
	const float before = ValueAt(s, now);
	const bool wasBroken = s.shown && (s.flags & FLAG_BROKEN);
	if (s.shown && points + HIT_MIN < before)
		s.hitAt = now; // it lost points: a hit (the client's own recharge may run a little ahead of the server's: not a hit)
	if ((flags & FLAG_BROKEN) && !wasBroken && (!s.shown || before > 0))
		s.breakAt = now; // a break: once, as it happens
	s.shown = true;
	s.points = points;
	s.max = max;
	s.flags = flags;
	s.rate = rate;
	s.wait = wait / 10.0f;
	s.at = now;
	if (size >= MSG_SHOW_SIZE_HEALTH)
		s.maxHealth = buf[MSG_SHOW_SIZE];
	return true;
}

// Whether the bar is drawn at a moment
inline bool Visible(const State& s, float now)
{
	return s.shown && now - s.at < STALE && now >= s.at - 1.0f;
}

// 1 at the moment of the break, down to 0 over BREAK_FLASH
inline float BreakFlash(const State& s, float now)
{
	if (s.breakAt <= 0 || now < s.breakAt || now - s.breakAt >= BREAK_FLASH)
		return 0;
	return 1 - (now - s.breakAt) / BREAK_FLASH;
}

// 1 at the moment of a hit, down to 0 over HIT_FLASH
inline float HitFlash(const State& s, float now)
{
	if (s.hitAt <= 0 || now < s.hitAt || now - s.hitAt >= HIT_FLASH)
		return 0;
	return 1 - (now - s.hitAt) / HIT_FLASH;
}

// 0..1 while it comes back (a slow throb), 0 otherwise
inline float Pulse(const State& s, float now)
{
	if (!Recharging(s, now))
		return 0;
	return 0.5f + 0.5f * sinf((now - s.at - s.wait) * 6.2831853f / PULSE_PERIOD);
}

// ---- colours ----------------------------------------------------------------------------------------------------------------------
struct Colour
{
	int r, g, b, a;
};
const Colour SHIELD = {80, 170, 255, 0xc0}; // the fill
const Colour BROKEN_RED = {195, 45, 45, 0}; // TS's red

inline int Mix(int a, int b, float t)
{
	if (t <= 0)
		return a;
	if (t >= 1)
		return b;
	return (int)(a + (b - a) * t + 0.5f);
}

// The frame: the HUD colour faint; red while broken, brighter at the break's moment
inline Colour FrameColour(const State& s, float now, int hr, int hg, int hb)
{
	const float flash = BreakFlash(s, now);
	const bool broken = Broken(s, now);
	const float red = broken ? 1.0f : flash;
	Colour c;
	c.r = Mix(hr, BROKEN_RED.r, red);
	c.g = Mix(hg, BROKEN_RED.g, red);
	c.b = Mix(hb, BROKEN_RED.b, red);
	c.a = 0x1e + (broken ? 0x30 : 0) + (int)(0x90 * flash);
	return c;
}

// The fill: the shield blue, towards white at a hit, throbbing while it comes back
inline Colour FillColour(const State& s, float now)
{
	const float hit = HitFlash(s, now);
	const float pulse = Pulse(s, now);
	Colour c;
	c.r = Mix(SHIELD.r, 255, hit);
	c.g = Mix(SHIELD.g, 255, hit);
	c.b = Mix(SHIELD.b, 255, hit);
	c.a = Recharging(s, now) ? 0x80 + (int)(0x7f * pulse) : SHIELD.a;
	if (hit > 0 && c.a < 0xf0)
		c.a = 0xf0;
	return c;
}

// ---- where the bar stands ---------------------------------------------------------------------------------------------------------
struct Box
{
	int x, y, w, h;
	int R() const { return x + w; }
	int B() const { return y + h; }
};
inline bool Overlap(const Box& a, const Box& b)
{
	return a.x < b.R() && b.x < a.R() && a.y < b.B() && b.y < a.B();
}

const int BAR_H = 8;
const int GAP = 4;
const int LEFT = 8;		  // TS's health box: (8, ScreenHeight - 0x30), 0x7f wide and 0x27 tall (ts_status.cpp)
const int WIDTH = 0x7f;
const int HEALTH_Y = 0x30; // from the bottom
const int HEALTH_H = 0x27;
const int TEAM_H = 0x14;	// the team box TS draws above the health box when the game mode byte is not 0

// TS's health box, and its team box (h 0 when there is none), at a screen height
inline void TSBoxes(int sh, bool teamBox, Box& health, Box& team)
{
	health.x = LEFT;
	health.y = sh - HEALTH_Y;
	health.w = WIDTH;
	health.h = HEALTH_H;
	team.x = LEFT;
	team.y = health.y - TEAM_H;
	team.w = WIDTH;
	team.h = teamBox ? 0x13 : 0;
}

// The bar: as wide as TS's health box, just above it (and above the team box when TS draws one)
inline void Layout(int sw, int sh, bool teamBox, Box& bar)
{
	(void)sw;
	const int top = sh - HEALTH_Y - (teamBox ? TEAM_H : 0);
	bar.x = LEFT;
	bar.y = top - GAP - BAR_H;
	bar.w = WIDTH;
	bar.h = BAR_H;
}

// The width of the fill for a value inside a bar (1 pixel of frame on each side); any shield left shows at least a pixel
inline int FillWidth(const Box& bar, float value, int max)
{
	const int inner = bar.w - 2;
	if (inner <= 0 || value <= 0 || max <= 0)
		return 0;
	if (value >= max)
		return inner;
	int w = (int)(inner * value / max + 0.5f);
	return w < 1 ? 1 : w;
}

// ---- the cues: sounds to the shielded player alone --------------------------------------------------------------------------------
// A crackle at a hit (at most one every CRACKLE_GAP, so automatic fire does not stack them), a hum as the recharge starts, a click as
// it is full again. Worked out from the state alone, every frame: no message beyond MSShield's.
const float CRACKLE_GAP = 0.25f; // at most 4 a second
const int CRACKLES = 3;			 // shield_hit1..3, one picked at random
const char* const SND_HIT[CRACKLES] = {"msscript/shield_hit1.wav", "msscript/shield_hit2.wav", "msscript/shield_hit3.wav"};
const char* const SND_RECHARGE = "msscript/shield_recharge.wav";
const char* const SND_FULL = "msscript/shield_full.wav";
const float CUE_VOLUME = 1.0f; // the files' own levels are set well under TS's gunfire (msscript/sounds/make_sounds.mjs)

enum
{
	CUE_CRACKLE = 1,
	CUE_HUM = 2,
	CUE_FULL = 4,
};

struct Cues
{
	bool primed;		// the state was shown at the last step (a first message after none starts nothing)
	bool wasRecharging; // at the last step
	bool wasBelow;		// below the most at the last step
	float seenHitAt;	// the state's last hit already answered (or dropped by the gap)
	float crackleAt;	// the last crackle played, 0: none
	void Clear()
	{
		memset(this, 0, sizeof(*this));
	}
};

// The cues due at a moment (CUE_ bits), the tracker brought up to date
inline int StepCues(const State& s, Cues& c, float now)
{
	if (c.crackleAt > now) // the clock went back (a new map)
		c.crackleAt = 0;
	if (!s.shown)
	{
		c.Clear();
		return 0;
	}
	int cues = 0;
	if (s.hitAt > 0 && s.hitAt != c.seenHitAt)
	{
		c.seenHitAt = s.hitAt;
		if (c.primed && (c.crackleAt <= 0 || now - c.crackleAt >= CRACKLE_GAP))
		{
			cues |= CUE_CRACKLE;
			c.crackleAt = now;
		}
	}
	const bool recharging = Recharging(s, now);
	const bool below = ValueAt(s, now) < s.max;
	if (c.primed && recharging && !c.wasRecharging)
		cues |= CUE_HUM;
	if (c.primed && c.wasBelow && !below)
		cues |= CUE_FULL;
	c.primed = true;
	c.wasRecharging = recharging;
	c.wasBelow = below;
	return cues;
}

// ---- the screen's edges: the break's flash and the low-health warning ---------------------------------------------------------------
// Never the whole screen (TS's flashbang is a full white screen): a frame of bands along the four edges, strongest at the edge.
const float EDGE_FLASH = 0.3f;		  // seconds the break's blue-white edge takes to fade
const float LOW_HEALTH_PART = 0.3f;	  // the warning shows under this part of the most health, while the shield is empty
const float LOW_HEALTH_PERIOD = 1.6f; // seconds of one slow pulse
const int EDGE_BANDS = 6;			  // bands from the edge inwards, each fainter
const Colour EDGE_BREAK = {190, 225, 255, 0x78}; // the break's flash at its strongest (added to the picture)
const Colour EDGE_LOW = {110, 0, 0, 0x60};		 // the warning at the top of its pulse (blended)

// 1 at the break, falling fast (squared) to 0 over EDGE_FLASH
inline float EdgeFlash(const State& s, float now)
{
	if (s.breakAt <= 0 || now < s.breakAt || now - s.breakAt >= EDGE_FLASH)
		return 0;
	const float x = 1 - (now - s.breakAt) / EDGE_FLASH;
	return x * x;
}

// The most health the warning is measured against (the server's byte; 100 from a server that sends none)
inline int MaxHealth(const State& s)
{
	return s.maxHealth > 0 ? s.maxHealth : 100;
}

// 0 when there is no warning; else its strength at a moment, slowly between 0.3 and 1
inline float LowHealth(const State& s, int health, float now)
{
	if (!s.shown || health <= 0 || ValueAt(s, now) > 0)
		return 0;
	if (health >= LOW_HEALTH_PART * MaxHealth(s))
		return 0;
	const float p = 0.5f - 0.5f * cosf(now * 6.2831853f / LOW_HEALTH_PERIOD);
	return 0.3f + 0.7f * p;
}

// The edge frame's bands: band i (0 at the edge) as four rectangles that do not overlap, out[4]; false when nothing is drawn
inline int EdgeThickness(int sw, int sh)
{
	const int side = sw < sh ? sw : sh;
	int t = side / (EDGE_BANDS * 18); // the frame about a 1/18 of the shorter side
	return t < 1 ? 1 : t;
}
inline bool EdgeBand(int sw, int sh, int i, Box out[4])
{
	const int t = EdgeThickness(sw, sh), d = i * t;
	if (i < 0 || i >= EDGE_BANDS || sw - 2 * d <= 0 || sh - 2 * d - 2 * t <= 0)
		return false;
	out[0] = {d, d, sw - 2 * d, t};				// top
	out[1] = {d, sh - d - t, sw - 2 * d, t};		// bottom
	out[2] = {d, d + t, t, sh - 2 * d - 2 * t};		// left
	out[3] = {sw - d - t, d + t, t, sh - 2 * d - 2 * t}; // right
	return true;
}
// A band's alpha for a strength and a peak: strongest at the edge, none past the last band
inline int EdgeAlpha(int peak, float strength, int i)
{
	if (strength <= 0 || i < 0 || i >= EDGE_BANDS)
		return 0;
	const float fall = 1.0f - (float)i / EDGE_BANDS;
	int a = (int)(peak * strength * fall * fall + 0.5f);
	return a > 255 ? 255 : a;
}
} // namespace msshield
// ---- end MS shield bar --------------------------------------------------------------------------------------------------------------
