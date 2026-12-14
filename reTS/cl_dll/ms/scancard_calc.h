// ---- MS scan card: the rules alone, with no engine (tested by scancard_test.cpp) --------------------------------------------------
// The Scanner Eye (an implant, msscript's implants_basic.cpp) marks the enemies in sight. The server's message MSScan lists them
// (their entity numbers, health percent and names); this reads it from its bytes, keeps the list on the client's clock, picks the
// marked one nearest the crosshair for the card, and says where the card and the brackets stand on the screen. scancard.cpp asks the
// engine for the rest (where an entity is on the screen, the drawing).
#pragma once

#include <math.h>
#include <string.h>

namespace msscan
{
const int PROTOCOL = 1;		   // _msimp: the same key the implant meters read (implanthud_calc.h); the server sends MSScan to a game that says it
const int MSG_MAX = 192;	   // a user message's most
const int MAX_TARGETS = 24;
const int NAME_LETTERS = 21;   // the server sends up to 20
const float STALE = 2.0f;	   // seconds with no message after which nothing is drawn (the server sends four times a second)
const float FADE = 1.0f;	   // the last seconds of the effect, the card and brackets fade over
const float PICK_RADIUS = 0.12f; // of the screen's height: how near the crosshair a marked one must be to take the card

enum
{
	OP_SHOW = 1,
	OP_HIDE = 2,
};

struct Target
{
	int index;	// the entity's number
	int health; // percent, 0..100
	char name[NAME_LETTERS];
};

struct State
{
	bool shown;
	float at;	// the client's time the last message came
	float ends; // and when the effect ends
	int count;
	Target t[MAX_TARGETS];
	void Clear() { memset(this, 0, sizeof(*this)); }
};

// The message's bytes into the state at the client's time now. False (and the state untouched) when it is not one this client reads.
// OP_SHOW: short tenths of a second left, byte count, then each: short entity number, byte health percent, string name.
// OP_HIDE: nothing
inline bool Decode(const unsigned char* buf, int size, float now, State& s)
{
	if (!buf || size <= 0 || size > MSG_MAX)
		return false;
	if (buf[0] == OP_HIDE)
	{
		s.Clear();
		return true;
	}
	if (buf[0] != OP_SHOW || size < 4)
		return false;
	const int tenths = buf[1] | (buf[2] << 8);
	const int n = buf[3];
	if (n > MAX_TARGETS)
		return false;
	State out;
	out.Clear();
	int p = 4;
	for (int i = 0; i < n; i++)
	{
		if (p + 4 > size)
			return false;
		Target& t = out.t[i];
		t.index = buf[p] | (buf[p + 1] << 8);
		t.health = buf[p + 2] > 100 ? 100 : buf[p + 2];
		p += 3;
		int len = 0;
		while (p + len < size && buf[p + len])
			len++;
		if (p + len >= size) // no zero ends the name
			return false;
		int k = 0;
		for (int c = 0; c < len && k < NAME_LETTERS - 1; c++)
			t.name[k++] = (buf[p + c] >= 32 && buf[p + c] < 127) ? (char)buf[p + c] : ' ';
		t.name[k] = 0;
		p += len + 1;
	}
	out.count = n;
	out.shown = true;
	out.at = now;
	out.ends = now + tenths / 10.0f;
	s = out;
	return true;
}

// Whether anything is drawn at a moment
inline bool Visible(const State& s, float now)
{
	return s.shown && s.count > 0 && now - s.at < STALE && now < s.ends && now >= s.at - 1.0f;
}

// How strongly the card and the brackets are drawn: 1, and down to 0 over the effect's last FADE seconds
inline float Strength(const State& s, float now)
{
	if (!Visible(s, now))
		return 0;
	const float left = s.ends - now;
	return left >= FADE ? 1.0f : (left <= 0 ? 0.0f : left / FADE);
}

// The marked one for the card: the nearest the crosshair (cx, cy) among those whose screen position is known (ok), within
// PICK_RADIUS of the screen's height. -1: none
inline int Pick(const State& s, const float* sx, const float* sy, const bool* ok, float cx, float cy, int screenH)
{
	int best = -1;
	float bestD = PICK_RADIUS * screenH;
	for (int i = 0; i < s.count; i++)
	{
		if (!ok[i])
			continue;
		const float d = sqrtf((sx[i] - cx) * (sx[i] - cx) + (sy[i] - cy) * (sy[i] - cy));
		if (d <= bestD)
		{
			bestD = d;
			best = i;
		}
	}
	return best;
}

// ---- where things stand ------------------------------------------------------------------------------------------------------------
struct Box
{
	int x, y, w, h;
	int R() const { return x + w; }
	int B() const { return y + h; }
};

// The card beside the crosshair: to its right, a little below the middle line, kept on the screen
inline Box CardBox(int screenW, int screenH, int cardW, int cardH)
{
	Box b;
	b.w = cardW;
	b.h = cardH;
	b.x = screenW / 2 + screenH / 14;
	b.y = screenH / 2 - cardH / 2 + screenH / 20;
	if (b.R() > screenW - 8)
		b.x = screenW - 8 - b.w;
	if (b.x < 8)
		b.x = 8;
	if (b.y < 8)
		b.y = 8;
	if (b.B() > screenH - 8)
		b.y = screenH - 8 - b.h;
	return b;
}

// A bracket around a point on the screen, its side by how near the target is (units from the eye), at least MIN and at most MAX
// pixels, scaled by the screen's height
inline int BracketSize(float dist, int screenH)
{
	const float s = screenH / 480.0f;
	float side = 2400.0f / (dist < 100.0f ? 100.0f : dist); // 24 px at 1000 units
	const float lo = 10.0f * s, hi = 56.0f * s;
	side *= s;
	return (int)(side < lo ? lo : side > hi ? hi : side);
}

// The health bar's filled width in a bar w pixels wide, at a percent
inline int FillWidth(int w, int percent)
{
	if (percent <= 0 || w <= 0)
		return 0;
	if (percent >= 100)
		return w;
	const int f = w * percent / 100;
	return f < 1 ? 1 : f;
}

// The health bar's colour by its percent: green, yellow from 60, red from 30
inline void HealthColour(int percent, int& r, int& g, int& b)
{
	if (percent >= 60)
	{
		r = 96, g = 200, b = 120;
	}
	else if (percent >= 30)
	{
		r = 236, g = 204, b = 84;
	}
	else
	{
		r = 236, g = 96, b = 96;
	}
}
} // namespace msscan
// ---- end MS scan card ----------------------------------------------------------------------------------------------------------------
