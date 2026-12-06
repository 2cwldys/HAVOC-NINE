// ---- MS boss bar: the rules alone, with no engine (tested by bossbar_test.cpp) ---------------------------------------------------
// The server's message MSBoss read from its bytes, the bar's trail (the health just lost, held a moment and then slid down), the
// words, and where the bar stands on the screen. bossbar.cpp asks the engine for the rest.
#pragma once

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace msboss
{
const int PROTOCOL = 1; // _msboss: the MSBoss this client reads (msscript's ST_PROTOCOL)
const int MSG_MAX = 128;
const int NAME_LETTERS = 48;
const int WHOLE = 1000;			// the health is sent in thousandths
const float TRAIL_HOLD = 0.6f;	// seconds the lost health shows before it slides
const float TRAIL_SPEED = 600;	// thousandths a second it slides at
const float STALE = 12.0f;		// seconds with no message after which the bar is not drawn (the server resends every 5)

enum
{
	OP_SHOW = 1,
	OP_HIDE = 2,
};

struct State
{
	bool shown;
	int health; // 0..1000
	int phase;	// 0: none
	char name[NAME_LETTERS];
	float at;		 // the client's time the last message came
	float trailFrom; // the trail's top, in thousandths, when it was set
	float trailAt;	 // and when
	void Clear()
	{
		memset(this, 0, sizeof(*this));
	}
};

// The trail's top at a moment: held at trailFrom for TRAIL_HOLD, then sliding down to the health
inline float TrailAt(const State& s, float now)
{
	if (!s.shown)
		return 0;
	float t = s.trailFrom;
	const float since = now - s.trailAt;
	if (since > TRAIL_HOLD)
		t -= (since - TRAIL_HOLD) * TRAIL_SPEED;
	if (t < s.health)
		t = (float)s.health;
	return t;
}

// The protocol's name kept to printable ASCII, cut at NAME_LETTERS - 1
inline void CleanName(const char* in, char* out, int size)
{
	int n = 0;
	for (const char* c = in; c && *c && n < size - 1; c++)
		out[n++] = ((unsigned char)*c >= 32 && (unsigned char)*c < 127) ? *c : ' ';
	out[n] = 0;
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
	if (op != OP_SHOW || size < 1 + 2 + 1 + 1)
		return false;
	int health = (short)(buf[1] | (buf[2] << 8));
	const int phase = buf[3];
	// the name: up to its zero, which must be there
	const char* name = (const char*)buf + 4;
	const int room = size - 4;
	int len = 0;
	while (len < room && name[len])
		len++;
	if (len >= room)
		return false;
	if (health < 0)
		health = 0;
	if (health > WHOLE)
		health = WHOLE;
	char clean[NAME_LETTERS];
	CleanName(name, clean, sizeof(clean));
	const bool same = s.shown && !strcmp(clean, s.name);
	if (same && health < s.health)
	{
		// a hit: the trail starts from where it stands now (a hit on a hit keeps the higher top)
		s.trailFrom = TrailAt(s, now);
		s.trailAt = now;
	}
	else if (!same || health > s.health)
	{
		// a new boss, or health back (a reset, a heal): no trail
		s.trailFrom = (float)health;
		s.trailAt = now;
	}
	s.shown = true;
	s.health = health;
	s.phase = phase;
	strcpy(s.name, clean);
	s.at = now;
	return true;
}

// Whether the bar is drawn at a moment
inline bool Visible(const State& s, float now)
{
	return s.shown && now - s.at < STALE && now >= s.at - 1.0f;
}

// The percent shown: rounded up, so a boss with any health left never reads 0
inline int Percent(int health)
{
	if (health <= 0)
		return 0;
	return (health + 9) / 10;
}

// ---- where the bar stands -------------------------------------------------------------------------------------------------------
struct Box
{
	int x, y, w, h;
	int R() const { return x + w; }
	int B() const { return y + h; }
};

const int BAR_H = 10;
const int BAR_W_MIN = 200;
const int BAR_W_MAX = 512;
const int TOP = 0x34;	 // the name's row: below TS's top row (its round timer and messages)
const int NAME_H = 0x13; // the HUD font's row, as the melee bar's

// The name's row and the bar under it, centred at the top: 40% of the screen's width, within BAR_W_MIN..BAR_W_MAX and the
// screen's own width less 16 on each side
inline void Layout(int sw, int sh, Box& name, Box& bar)
{
	(void)sh;
	int w = (int)(sw * 0.4f);
	if (w > BAR_W_MAX)
		w = BAR_W_MAX;
	if (w < BAR_W_MIN)
		w = BAR_W_MIN;
	if (w > sw - 32)
		w = sw - 32;
	if (w < 0)
		w = 0;
	const int x = sw / 2 - w / 2;
	name.x = x;
	name.y = TOP;
	name.w = w;
	name.h = NAME_H;
	bar.x = x;
	bar.y = TOP + NAME_H + 2;
	bar.w = w;
	bar.h = BAR_H;
}

// The width of a fill of so many thousandths inside a bar (2 pixels of frame on each side)
inline int FillWidth(const Box& bar, float thousandths)
{
	const int inner = bar.w - 4;
	if (inner <= 0 || thousandths <= 0)
		return 0;
	if (thousandths >= WHOLE)
		return inner;
	return (int)(inner * thousandths / WHOLE + 0.5f);
}
} // namespace msboss
// ---- end MS boss bar ----------------------------------------------------------------------------------------------------------
