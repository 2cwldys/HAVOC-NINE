// ---- MS implant meters: the rules alone, with no engine (tested by implanthud_test.cpp) ------------------------------------------
// The server's message MSImp read from its bytes (msscript/design/implants.md, section 8), what each implant meter and the neural load
// bar show at a moment, and where they stand: the two meters to the right of the three ability meters (abilityhud_calc.h's Layout), the
// thin load bar above them. implanthud.cpp asks the engine for the rest.
#pragma once

#include "abilityhud_calc.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

namespace msimp
{
const int PROTOCOL = 1; // _msimp: the MSImp (and MSInv's implant column) this client reads
const int MSG_MAX = 192;

const int METERS = 2;	   // active implants with a key
const int NAME_LEN = 24;   // a meter's name, 23 characters
const int LOAD_RED = 75;   // above this the load bar is red
const int SLOTS = 7;	   // body slots: os, optics, arms, legs, nervous, circulatory, skeleton

enum
{
	OP_BAD = 0, // not a message this client reads
	OP_SHOW = 1,
	OP_HIDE = 2,
	OP_FX = 3, // the Sandevistan's look and sound: IM4's (implanthud.h, MSImplantHud_SetFxHandler)
};
enum
{
	FLAG_READY = 1,	  // abilities.cpp's AB_FLAG_*: can be used now
	FLAG_ACTIVE = 2,  // its effect is running
	FLAG_BLOCKED = 4, // nothing can be used now (dead, overloaded, capacity over)
};
enum
{
	LOAD_OVERLOAD = 1, // the load's flags
	LOAD_HIGH = 2,	   // above 75
};
enum
{
	FX_SANDEVISTAN = 1,
};

struct Meter
{
	int slot;		// the body slot it is installed in (0 to 6)
	char name[NAME_LEN];
	int flags;
	float left;	  // seconds until ready, when the message came
	float total;  // seconds of the whole cooldown
	float active; // seconds left of the running effect, when the message came
};

struct State
{
	bool shown;
	int load;			// 0 to 100
	int loadFlags;		// LOAD_*
	float overloadLeft; // seconds of overload left, when the message came
	int n;				// meters, 0 to 2
	Meter m[METERS];
	float at; // the client's time the message came
	void Clear() { memset(this, 0, sizeof(*this)); }
};

// FX: what IM4's effects are told
struct Fx
{
	int effect; // FX_*
	bool on;
	int rate;	   // percent the others run at
	float seconds; // how long it lasts
};

// A little-endian reader that says when it ran past the end
struct Reader
{
	const unsigned char* p;
	int size, pos;
	bool bad;
	int Byte()
	{
		if (pos + 1 > size)
		{
			bad = true;
			return 0;
		}
		return p[pos++];
	}
	int Short()
	{
		if (pos + 2 > size)
		{
			bad = true;
			return 0;
		}
		const int v = (short)(p[pos] | (p[pos + 1] << 8));
		pos += 2;
		return v;
	}
	// A NUL-ended string cut to size - 1 printable ASCII characters (any other byte is a "?"); one that never ends is bad
	void String(char* out, int size)
	{
		int o = 0;
		for (;;)
		{
			if (pos >= this->size)
			{
				bad = true;
				break;
			}
			const unsigned char c = p[pos++];
			if (!c)
				break;
			if (o < size - 1)
				out[o++] = (c >= 32 && c < 127) ? (char)c : '?';
		}
		out[o] = 0;
	}
};

inline float Tenths(int v)
{
	return v < 0 ? 0.0f : v / 10.0f;
}

// The message's bytes, at the client's time now. SHOW and HIDE change the state; FX fills fx (when given) and leaves the state alone.
// Returns the op, or OP_BAD (and nothing changed) for a message this client does not read.
inline int Decode(const unsigned char* buf, int size, float now, State& s, Fx* fx = nullptr)
{
	if (!buf || size <= 0 || size > MSG_MAX)
		return OP_BAD;
	Reader r = {buf, size, 0, false};
	const int op = r.Byte();
	if (op == OP_HIDE)
	{
		s.Clear();
		return OP_HIDE;
	}
	if (op == OP_FX)
	{
		Fx f;
		f.effect = r.Byte();
		f.on = r.Byte() != 0;
		f.rate = r.Byte();
		f.seconds = Tenths(r.Short());
		if (r.bad)
			return OP_BAD;
		if (f.rate > 100)
			f.rate = 100;
		if (fx)
			*fx = f;
		return OP_FX;
	}
	if (op != OP_SHOW)
		return OP_BAD;
	State n;
	n.Clear();
	n.load = r.Byte();
	n.loadFlags = r.Byte();
	n.overloadLeft = Tenths(r.Short());
	n.n = r.Byte();
	if (n.load > 100)
		n.load = 100;
	if (n.n > METERS)
		return OP_BAD;
	for (int i = 0; i < n.n; i++)
	{
		Meter& m = n.m[i];
		m.slot = r.Byte();
		r.String(m.name, sizeof(m.name));
		m.flags = r.Byte();
		m.left = Tenths(r.Short());
		m.total = Tenths(r.Short());
		m.active = Tenths(r.Short());
		if (m.slot >= SLOTS)
			r.bad = true;
	}
	if (r.bad)
		return OP_BAD;
	n.shown = true;
	n.at = now;
	s = n;
	return OP_SHOW;
}

// What a meter shows at a moment
struct View
{
	bool drawn;		  // the server sent this meter
	float fill;		  // 0 to 1
	bool ready;
	bool active;	  // its effect is running
	bool blocked;
	int seconds;	  // whole seconds until ready (0 when ready)
	float activeFrac; // the part of the effect's time left (1 to 0)
};

inline View ViewOf(const State& s, int i, float now)
{
	View v;
	memset(&v, 0, sizeof(v));
	if (!s.shown || i < 0 || i >= s.n)
		return v;
	const Meter& m = s.m[i];
	v.drawn = true;
	float elapsed = now - s.at;
	if (elapsed < 0)
		elapsed = 0;
	v.blocked = (m.flags & FLAG_BLOCKED) != 0;
	float activeLeft = m.active - elapsed;
	if (activeLeft < 0)
		activeLeft = 0;
	v.active = (m.flags & FLAG_ACTIVE) != 0 && activeLeft > 0;
	v.activeFrac = v.active && m.active > 0 ? activeLeft / m.active : 0;
	float left = m.left - elapsed;
	if (left < 0)
		left = 0;
	if (m.total > 0)
	{
		v.ready = !v.blocked && ((m.flags & FLAG_READY) != 0 || left <= 0);
		v.fill = v.ready ? 1.0f : 1.0f - left / m.total;
	}
	else
	{
		// no cooldown: ready as the server says
		v.ready = !v.blocked && (m.flags & FLAG_READY) != 0;
		v.fill = v.ready ? 1.0f : 0.0f;
	}
	v.seconds = v.ready ? 0 : (int)ceilf(left);
	if (v.fill < 0)
		v.fill = 0;
	if (v.fill > 1)
		v.fill = 1;
	return v;
}

// What the load bar shows at a moment
struct LoadView
{
	bool drawn;	   // anything to show: an active implant, some load, or an overload
	float fill;	   // 0 to 1
	bool red;	   // above 75 (or the server says so)
	bool overload; // overloaded now
	int seconds;   // whole seconds of the overload left
};

inline LoadView LoadOf(const State& s, float now)
{
	LoadView v;
	memset(&v, 0, sizeof(v));
	if (!s.shown)
		return v;
	float elapsed = now - s.at;
	if (elapsed < 0)
		elapsed = 0;
	float left = s.overloadLeft - elapsed;
	if (left < 0)
		left = 0;
	v.overload = (s.loadFlags & LOAD_OVERLOAD) != 0 && left > 0;
	v.seconds = v.overload ? (int)ceilf(left) : 0;
	v.fill = s.load / 100.0f;
	if (v.overload)
		v.fill = 1.0f; // full until it ends, whatever the load says
	v.red = v.overload || s.load > LOAD_RED || (s.loadFlags & LOAD_HIGH) != 0;
	v.drawn = s.n > 0 || s.load > 0 || v.overload;
	return v;
}

// The overload flashes four times a second
inline bool FlashOn(float now)
{
	if (now < 0)
		now = -now;
	return ((int)(now * 8.0f)) % 2 == 0;
}

// The console command each meter's key runs
inline const char* Command(int meter)
{
	static const char* const k[METERS] = {"ms_implant use 1", "ms_implant use 2"};
	return meter >= 0 && meter < METERS ? k[meter] : "";
}

// The key each meter is given when the player has none for it (extra mouse buttons; the letters are taken)
inline const char* DefaultKey(int meter)
{
	static const char* const k[METERS] = {"MOUSE4", "MOUSE5"};
	return meter >= 0 && meter < METERS ? k[meter] : "";
}

// The keys to bind, once: as msabil::PlanBinds, for the implant meters
inline int PlanBinds(const char* const* configs, int nConfigs, const bool hasKey[METERS], int out[METERS])
{
	int n = 0;
	for (int i = 0; i < METERS; i++)
	{
		if (hasKey[i])
			continue;
		bool taken = false;
		for (int c = 0; c < nConfigs && !taken; c++)
			taken = msabil::ConfigBindsKey(configs[c], DefaultKey(i));
		if (!taken)
			out[n++] = i;
	}
	return n;
}

// The console line that binds a meter's default key
inline void BindLine(int meter, char* out, int size)
{
	snprintf(out, size, "bind \"%s\" \"%s\"\n", DefaultKey(meter), Command(meter));
}

// ---- where they stand ---------------------------------------------------------------------------------------------------------
using msabil::Box;

const int LOAD_H = 4;	// the load bar's height
const int LOAD_GAP = 3; // between it and the meters under it

struct Places
{
	Box meter[METERS];
	Box load;	   // the thin bar
	Box all;	   // around the meters and the bar
	bool beside;   // on the ability row (else in the row over it)
};

// The two meters at the right end of the ability row, in its size, and the load bar over them. They go on the row itself when there is
// room before TS's ammo column; else in the row just over the ability row, at its right end.
inline Places Layout(int sw, int sh, const msabil::Beside& has = msabil::Beside())
{
	Box b[msabil::METERS];
	msabil::Layout(sw, sh, b, has);
	Places p;
	memset(&p, 0, sizeof(p));
	const int w = b[0].w, h = b[0].h, gap = msabil::GAP;
	// TS's ammo column is at the right on either row the ability meters take
	const int limit = sw - has.right - 8;
	const int x0 = b[msabil::METERS - 1].R() + gap;
	p.beside = x0 + METERS * w + (METERS - 1) * gap <= limit;
	int x = x0, y = b[0].y;
	if (!p.beside)
	{
		// over the ability row's right end: the last meters' places, a row up
		x = b[msabil::METERS - 1].R() - (METERS * w + (METERS - 1) * gap);
		y = b[0].y - h - gap;
	}
	for (int i = 0; i < METERS; i++)
	{
		p.meter[i].x = x + i * (w + gap);
		p.meter[i].y = y;
		p.meter[i].w = w;
		p.meter[i].h = h;
	}
	p.load.x = x;
	p.load.y = y - LOAD_GAP - LOAD_H;
	p.load.w = METERS * w + (METERS - 1) * gap;
	p.load.h = LOAD_H;
	p.all.x = x;
	p.all.y = p.load.y;
	p.all.w = p.load.w;
	p.all.h = y + h - p.load.y;
	return p;
}

// The words of an overload over the bar ("OVERLOAD 3")
inline void OverloadText(int seconds, char* out, int size)
{
	snprintf(out, size, seconds > 0 ? "OVERLOAD %d" : "OVERLOAD", seconds);
}
} // namespace msimp
// ---- end MS implant meters ----------------------------------------------------------------------------------------------------
