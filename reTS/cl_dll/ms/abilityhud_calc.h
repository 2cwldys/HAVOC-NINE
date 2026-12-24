// ---- MS ability meters: the rules alone, with no engine (tested by abilityhud_test.cpp) ------------------------------------------
// The server's message MSAbil read from its bytes, what each meter shows at a moment, where the three meters stand on the screen,
// the labels, and the default binds: which keys a player's configs leave free. abilityhud.cpp asks the engine for the rest.
#pragma once

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace msabil
{
const int PROTOCOL = 2; // _msabil: the MSAbil this client reads (msscript's AB_PROTOCOL; 2: the carried grenades)
const int MSG_MAX = 192;

enum
{
	M_GRENADE,
	M_CLASS,
	M_SUPER,
	METERS
};
const int CLASSES = 3; // Heavy, Recon, Engineer (msscript's MSCLASS_*)
const int NO_CLASS = 255; // a character without one: the grenade alone

enum
{
	OP_SHOW = 1,
	OP_HIDE = 2,
};
enum
{
	FLAG_READY = 1,	  // can be used now
	FLAG_ACTIVE = 2,  // its effect is running
	FLAG_BLOCKED = 4, // the player can use nothing now (dead)
	FLAG_COUNTED = 8, // the grenade: charge is how many are carried
};

struct Meter
{
	int flags;
	float left;	  // seconds until ready, when the message came
	float total;  // seconds of the whole cooldown (0: the super, charged instead)
	int charge;	  // 0 to 100, the super's
	float active; // seconds left of the running effect, when the message came
};

struct State
{
	bool shown;
	int cls;
	Meter m[METERS];
	float at; // the client's time the message came
	void Clear()
	{
		memset(this, 0, sizeof(*this));
	}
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
};

// The message's bytes into the state, at the client's time now. False (and the state untouched) when it is not one this
// client reads
inline bool Decode(const unsigned char* buf, int size, float now, State& s)
{
	if (!buf || size <= 0 || size > MSG_MAX)
		return false;
	Reader r = {buf, size, 0, false};
	const int op = r.Byte();
	if (op == OP_HIDE)
	{
		s.Clear();
		return true;
	}
	if (op != OP_SHOW)
		return false;
	State n;
	n.Clear();
	n.cls = r.Byte();
	for (int i = 0; i < METERS; i++)
	{
		Meter& m = n.m[i];
		m.flags = r.Byte();
		m.left = r.Short() / 10.0f;
		m.total = r.Short() / 10.0f;
		m.charge = r.Byte();
		m.active = r.Short() / 10.0f;
		if (m.left < 0)
			m.left = 0;
		if (m.total < 0)
			m.total = 0;
		if (m.active < 0)
			m.active = 0;
		if (m.charge > 100)
			m.charge = 100;
	}
	if (r.bad || (n.cls >= CLASSES && n.cls != NO_CLASS))
		return false;
	n.shown = true;
	n.at = now;
	s = n;
	return true;
}

// What a meter shows at a moment
struct View
{
	float fill;		  // 0 to 1
	bool ready;
	bool active;	  // its effect is running
	bool blocked;	  // dead
	int seconds;	  // whole seconds until ready (0 when ready or charged instead)
	int percent;	  // the super's charge
	int count;		  // the grenades carried, -1: they are not counted
	float activeLeft; // seconds left of the effect
	float activeFrac; // and that part of what was left when the message came (1 to 0)
};

inline View ViewOf(const State& s, int i, float now)
{
	View v;
	memset(&v, 0, sizeof(v));
	v.count = -1;
	if (!s.shown || i < 0 || i >= METERS)
		return v;
	const Meter& m = s.m[i];
	float elapsed = now - s.at;
	if (elapsed < 0)
		elapsed = 0;
	v.blocked = (m.flags & FLAG_BLOCKED) != 0;
	v.activeLeft = m.active - elapsed;
	if (v.activeLeft < 0)
		v.activeLeft = 0;
	v.active = (m.flags & FLAG_ACTIVE) != 0 && v.activeLeft > 0;
	v.activeFrac = v.active && m.active > 0 ? v.activeLeft / m.active : 0;
	if (m.total > 0)
	{
		float left = m.left - elapsed;
		if (left < 0)
			left = 0;
		if (m.flags & FLAG_COUNTED)
			v.count = m.charge;
		v.ready = ((m.flags & FLAG_READY) != 0 || left <= 0) && v.count != 0;
		v.fill = v.ready ? 1.0f : v.count == 0 ? 0.0f : 1.0f - left / m.total;
		v.seconds = v.ready ? 0 : (int)ceilf(left);
	}
	else
	{
		v.percent = m.charge;
		v.ready = (m.flags & FLAG_READY) != 0;
		v.fill = v.ready ? 1.0f : m.charge / 100.0f;
	}
	if (v.fill < 0)
		v.fill = 0;
	if (v.fill > 1)
		v.fill = 1;
	return v;
}

// The names on the meters
inline const char* Name(int cls, int meter)
{
	static const char* const kClass[CLASSES] = {"Barrier", "Burst", "Station"};
	static const char* const kSuper[CLASSES] = {"Shockwave", "Precise shot", "Pulse"};
	if (meter == M_GRENADE)
		return "Grenade";
	if (cls < 0 || cls >= CLASSES)
		return "";
	return meter == M_CLASS ? kClass[cls] : kSuper[cls];
}

// The console command each meter's key runs, and the key it is given when the player has none for it
inline const char* Command(int meter)
{
	static const char* const k[METERS] = {"ms_ability grenade", "ms_ability class", "ms_ability super"};
	return meter >= 0 && meter < METERS ? k[meter] : "";
}
inline const char* DefaultKey(int meter)
{
	// free in TS's and H9's stock config.cfg and in H9's key layouts but rally's (which only holds while driving)
	static const char* const k[METERS] = {"j", "l", "n"};
	return meter >= 0 && meter < METERS ? k[meter] : "";
}

// A key's name as a meter shows it: upper case, at most 7 characters ("" for none)
inline void KeyLabel(const char* name, char* out, int size)
{
	if (size <= 0)
		return;
	out[0] = 0;
	if (!name || !name[0] || !strcmp(name, "<NOT BOUND>"))
		return;
	int n = 0;
	for (const char* c = name; *c && n < size - 1 && n < 7; c++)
		out[n++] = (char)toupper((unsigned char)*c);
	out[n] = 0;
}

// ---- where the meters stand ---------------------------------------------------------------------------------------------------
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

const int BAR_H = 0x13;	 // as TS's melee bar and its boxes
const int BAR_W_MAX = 0x80;
const int BAR_W_MIN = 64;
const int GAP = 6;
const int LEFT_END = 0x88 + 0x7f; // TS's left column ends here (the free slots and credits boxes)
const int RIGHT_W = 0x88;		  // TS's ammo column starts this far from the right edge

// What stands at the two sides: TS's columns, or the new look's wider ones (h9_sthud.h)
struct Beside
{
	int left = LEFT_END; // the left one's right edge
	int right = RIGHT_W; // where the right one starts, from the right edge
	int tall = 0x58 - BAR_H - 9; // how high they are
};

// Three meters in a row at the bottom middle, on TS's lowest row (ScreenHeight - 28) between its left column and its
// ammo column; on a screen too narrow for that, the row above the left column's boxes (ScreenHeight - 88)
inline void Layout(int sw, int sh, Box out[METERS], const Beside& has = Beside())
{
	const int room = sw - 2 * (has.left + 8) - 2 * GAP;
	int w = room / 3;
	if (w > BAR_W_MAX)
		w = BAR_W_MAX;
	const bool fits = w >= BAR_W_MIN;
	if (w < BAR_W_MIN)
		w = BAR_W_MIN;
	const int total = 3 * w + 2 * GAP;
	const int x0 = sw / 2 - total / 2;
	const int y = fits ? sh - 0x1c : sh - has.tall - BAR_H - 9;
	for (int i = 0; i < METERS; i++)
	{
		out[i].x = x0 + i * (w + GAP);
		out[i].y = y;
		out[i].w = w;
		out[i].h = BAR_H;
	}
}

// The meters that are drawn: all of them, or the grenade alone, in the middle one's place
inline bool Drawn(int cls, int meter) { return cls != NO_CLASS || meter == M_GRENADE; }
inline int Place(int cls, int meter) { return cls != NO_CLASS ? meter : 1; }

// ---- the default binds ----------------------------------------------------------------------------------------------------------
inline bool SameNoCase(const char* a, const char* b)
{
	for (; *a && *b; a++, b++)
		if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
			return false;
	return *a == *b;
}

// Whether a config's text leaves a key bound, read as the engine would run it: "bind <key> <command>" binds (quoted or not,
// any case), "unbind <key>" lets go, "unbindall" lets go of all; "//" starts a comment, ";" ends a command
inline bool ConfigBindsKey(const char* text, const char* key)
{
	if (!text || !key || !key[0])
		return false;
	bool bound = false;
	const char* p = text;
	while (*p)
	{
		// one command: up to the line's end or a ; outside quotes
		char words[3][64];
		int count = 0;
		bool quoted = false;
		int k = 0;
		bool inWord = false;
		bool comment = false;
		for (;; p++)
		{
			const char ch = *p;
			const bool endCmd = ch == 0 || ch == '\n' || ch == '\r' || (!quoted && ch == ';');
			if (!quoted && !comment && ch == '/' && p[1] == '/')
				comment = true;
			if (endCmd || (!quoted && !comment && (ch == ' ' || ch == '\t')) || (quoted && ch == '"'))
			{
				if (inWord && count < 3)
				{
					words[count][k] = 0;
					count++;
				}
				inWord = false;
				k = 0;
				if (quoted && ch == '"')
				{
					quoted = false;
					continue;
				}
				if (endCmd)
				{
					if (ch)
						p++;
					break;
				}
				continue;
			}
			if (comment)
				continue;
			if (ch == '"' && !inWord)
			{
				quoted = true;
				inWord = true;
				continue;
			}
			inWord = true;
			if (count < 3 && k < 63)
				words[count][k++] = ch;
		}
		if (count >= 1 && SameNoCase(words[0], "unbindall"))
			bound = false;
		else if (count >= 2 && SameNoCase(words[1], key))
		{
			if (count >= 3 && SameNoCase(words[0], "bind"))
				bound = words[2][0] != 0;
			else if (SameNoCase(words[0], "unbind"))
				bound = false;
		}
	}
	return bound;
}

// The keys to bind, once: a meter's default key when no key runs its command yet (hasKey, from the engine's binding lookup) and
// none of the configs (config.cfg, then userconfig.cfg and autoexec.cfg, in the order the engine runs them) leaves that key bound.
// Writes the meters to bind into out and returns how many
inline int PlanBinds(const char* const* configs, int nConfigs, const bool hasKey[METERS], int out[METERS])
{
	int n = 0;
	for (int i = 0; i < METERS; i++)
	{
		if (hasKey[i])
			continue;
		bool taken = false;
		for (int c = 0; c < nConfigs && !taken; c++)
			taken = ConfigBindsKey(configs[c], DefaultKey(i));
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
} // namespace msabil
// ---- end MS ability meters ----------------------------------------------------------------------------------------------------
