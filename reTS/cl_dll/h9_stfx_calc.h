// ---- H9 Strategy: the Orbital Lance, the map's pings and its mark menu, with no engine ---------------------------------------------------
// Everything of docs\STRATEGY.txt 9 and 15.6's map clicks that can be worked out without a game: what the server says (st_lance.amxx's
// message H9StLance and st_menu.amxx's H9StPing, read into an Fx), the shapes of a strike over time (the warning's ring, the ring that
// closes on it as the seconds run out, a beam's fall, width and fade, the flash, the shock ring, the embers), whether the player stands in
// a ring, a ping's life, the Lance's cooldown as the game counts it down, and the small mark menu a click on the map opens (its items,
// where it stands, what is under the cursor, the command each sends). h9_stfx_draw.h draws them on the radars; h9_stfx.cpp is the engine's
// part (the world, the warning, the sounds, the hello); tests\stfx_test.cpp checks all of it.
//
// H9StLance (st_lance.amxx, include\st_lance.inc; to a game that said "st_lance_hello 1"), byte 0 the op, coordinates whole units in a short:
//   1 STRIKE  byte id (1-8), byte side, short x, short y, short z, short ring, byte warn (tenths left), byte beams, byte spread (tenths)
//   2 BEAM    byte id, byte n, short x, short y, short z (where it lands), short top (the sky over it), short blast
//   3 END     byte id
//   4 STATE   byte flags (1 researched, 2 ready, 4 a strike under way, 8 the commander), short cooldown seconds left, short cost, short ring
// H9StPing (st_menu.amxx; to a game that said "sttab_hello 2" or more):
//   1 PING    byte the player, byte kind (0 a ping), short x, short y, short z
//
// The server is untrusted: counts, ids and sizes are this file's own limits whatever a message says; a message that ends early is refused.
//
// No engine here.
#pragma once

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "h9_strategy_calc.h" // h9st::Reader, Rgb

namespace h9fx
{
using h9st::Reader;
using h9st::Rgb;

const int MAX_STRIKES = 8;  // strikes held at once (one a side is the rule; the rest is room)
const int MAX_BEAMS = 48;   // beams drawn at once, the oldest given up first
const int MAX_PINGS = 16;
const int MAX_MSG = 64;     // bytes an H9StLance or H9StPing may have

enum
{
	OP_STRIKE = 1,
	OP_BEAM,
	OP_END,
	OP_STATE,
};
enum
{
	F_RESEARCHED = 1,
	F_READY = 2,
	F_FIRING = 4,
	F_COMMANDER = 8,
};
enum
{
	OP_PING = 1,
};

// the shapes' times, in seconds
const float BEAM_FALL = 0.12f;  // a beam's head comes down from the sky
const float BEAM_FULL = 0.37f;  // then it stands at its full width until this age
const float BEAM_LIFE = 0.9f;   // and narrows and fades out by this one
const float FLASH_LIFE = 0.6f;  // the flash where it lands
const float SHOCK_LIFE = 0.5f;  // the shock ring runs out to SHOCK_REACH times the blast
const float SHOCK_REACH = 1.3f;
const float EMBER_LIFE = 3.0f;  // the glow it leaves on the ground
const float END_LINGER = 1.0f;  // a strike's ring is drawn this long after its end, fading
const float PING_LIFE = 6.0f;   // a ping's life
const float CLOSE_FROM = 0.9f;  // the closing ring starts this much of the ring wider than it

struct Strike
{
	bool have;
	int id, side;
	float x, y, z;
	float ring;    // the danger's radius
	float at;      // client time it came
	float fireAt;  // client time the first beam lands
	float warn;    // the warning's whole length as it came
	int beams;
	float spread;  // seconds the beams take
	bool ended;
	float endedAt;
	int landed;    // beams heard
};

struct Beam
{
	bool have;
	int strike, n;
	float x, y, z, top, blast;
	float at;
};

struct Ping
{
	bool have;
	int player, kind;
	float x, y, z;
	float at;
};

struct LanceState
{
	bool have;
	int flags;
	float coolUntil; // client time the cooldown ends
	int cost, ring;
};

struct Fx
{
	Strike strikes[MAX_STRIKES];
	Beam beams[MAX_BEAMS];
	int nextBeam;
	Ping pings[MAX_PINGS];
	LanceState st;
	int msgs, bad;
};

inline void Clear(Fx& f) { memset(&f, 0, sizeof(f)); }

inline float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

inline Strike* FindStrike(Fx& f, int id)
{
	for (int i = 0; i < MAX_STRIKES; i++)
		if (f.strikes[i].have && f.strikes[i].id == id)
			return &f.strikes[i];
	return nullptr;
}

// Reads one H9StLance message. now: the client's time. False when it was refused (an unknown op, out of range, cut short).
inline bool ApplyLance(Fx& f, const void* data, int size, float now)
{
	if (size <= 0 || size > MAX_MSG)
	{
		f.bad++;
		return false;
	}
	Reader r(data, size);
	const int op = r.Byte();
	switch (op)
	{
	case OP_STRIKE:
	{
		const int id = r.Byte(), side = r.Byte();
		const float x = (float)r.Short(), y = (float)r.Short(), z = (float)r.Short(), ring = (float)r.Short();
		const int warn = r.Byte(), beams = r.Byte(), spread = r.Byte();
		if (r.bad || id < 1 || id > 8 || ring <= 0.0f || warn < 1 || beams < 1 || beams > 16)
			break;
		Strike* s = FindStrike(f, id);
		if (!s)
		{
			// a free slot, else the oldest
			int pick = 0;
			for (int i = 0; i < MAX_STRIKES; i++)
			{
				if (!f.strikes[i].have)
				{
					pick = i;
					break;
				}
				if (f.strikes[i].at < f.strikes[pick].at)
					pick = i;
			}
			s = &f.strikes[pick];
		}
		memset(s, 0, sizeof(*s));
		s->have = true;
		s->id = id;
		s->side = side;
		s->x = x;
		s->y = y;
		s->z = z;
		s->ring = ring;
		s->at = now;
		s->warn = warn / 10.0f;
		s->fireAt = now + s->warn;
		s->beams = beams;
		s->spread = spread / 10.0f;
		f.msgs++;
		return true;
	}
	case OP_BEAM:
	{
		const int id = r.Byte(), n = r.Byte();
		const float x = (float)r.Short(), y = (float)r.Short(), z = (float)r.Short(), top = (float)r.Short(), blast = (float)r.Short();
		if (r.bad || id < 1 || id > 8 || blast <= 0.0f)
			break;
		Beam& b = f.beams[f.nextBeam];
		f.nextBeam = (f.nextBeam + 1) % MAX_BEAMS;
		b.have = true;
		b.strike = id;
		b.n = n;
		b.x = x;
		b.y = y;
		b.z = z;
		b.top = top > z + 64.0f ? top : z + 64.0f;
		b.blast = blast;
		b.at = now;
		if (Strike* s = FindStrike(f, id))
		{
			s->landed++;
			if (now < s->fireAt)
				s->fireAt = now; // the server's clock runs the strike: a beam ends the warning wherever the client had it
		}
		f.msgs++;
		return true;
	}
	case OP_END:
	{
		const int id = r.Byte();
		if (r.bad || id < 1 || id > 8)
			break;
		if (Strike* s = FindStrike(f, id))
		{
			if (!s->ended)
			{
				s->ended = true;
				s->endedAt = now;
			}
		}
		f.msgs++;
		return true;
	}
	case OP_STATE:
	{
		const int flags = r.Byte(), left = r.Short(), cost = r.Short(), ring = r.Short();
		if (r.bad || left < 0)
			break;
		f.st.have = true;
		f.st.flags = flags & 15;
		f.st.coolUntil = now + (float)left;
		f.st.cost = cost;
		f.st.ring = ring;
		f.msgs++;
		return true;
	}
	default:
		break;
	}
	f.bad++;
	return false;
}

// Reads one H9StPing message.
inline bool ApplyPing(Fx& f, const void* data, int size, float now)
{
	if (size <= 0 || size > MAX_MSG)
	{
		f.bad++;
		return false;
	}
	Reader r(data, size);
	const int op = r.Byte(), player = r.Byte(), kind = r.Byte();
	const float x = (float)r.Short(), y = (float)r.Short(), z = (float)r.Short();
	if (r.bad || op != OP_PING)
	{
		f.bad++;
		return false;
	}
	// the same player's last ping makes room for this one; else a free slot, else the oldest
	int pick = -1;
	for (int i = 0; i < MAX_PINGS && pick < 0; i++)
		if (f.pings[i].have && f.pings[i].player == player && player != 0)
			pick = i;
	for (int i = 0; i < MAX_PINGS && pick < 0; i++)
		if (!f.pings[i].have)
			pick = i;
	if (pick < 0)
	{
		pick = 0;
		for (int i = 1; i < MAX_PINGS; i++)
			if (f.pings[i].at < f.pings[pick].at)
				pick = i;
	}
	Ping& p = f.pings[pick];
	p.have = true;
	p.player = player;
	p.kind = kind;
	p.x = x;
	p.y = y;
	p.z = z;
	p.at = now;
	f.msgs++;
	return true;
}

// What has run its course goes: a strike END_LINGER after its end (or, never ended, long after its last beam would have landed), a beam
// after its embers, a ping after its life.
inline void Expire(Fx& f, float now)
{
	for (int i = 0; i < MAX_STRIKES; i++)
	{
		Strike& s = f.strikes[i];
		if (!s.have)
			continue;
		const bool lost = now > s.fireAt + s.spread + 30.0f || now < s.at - 1.0f; // an END that never came, a clock gone back
		if ((s.ended && now > s.endedAt + END_LINGER) || lost)
			s.have = false;
	}
	for (int i = 0; i < MAX_BEAMS; i++)
		if (f.beams[i].have && (now > f.beams[i].at + EMBER_LIFE || now < f.beams[i].at - 1.0f))
			f.beams[i].have = false;
	for (int i = 0; i < MAX_PINGS; i++)
		if (f.pings[i].have && (now > f.pings[i].at + PING_LIFE || now < f.pings[i].at - 1.0f))
			f.pings[i].have = false;
}

// ---- the warning ---------------------------------------------------------------------------------------------------------------------

// Seconds left of a strike's warning (0 once the beams come).
inline float WarnLeft(const Strike& s, float now)
{
	const float left = s.fireAt - now;
	return left > 0.0f ? left : 0.0f;
}

inline bool Warning(const Strike& s, float now) { return s.have && !s.ended && s.landed == 0 && now < s.fireAt; }

// How strongly the ring is drawn (0 to 1): it pulses twice a second, four times in the last two, and fades after the end.
inline float RingAlpha(const Strike& s, float now)
{
	if (!s.have)
		return 0.0f;
	if (s.ended)
		return 0.6f * Clamp01(1.0f - (now - s.endedAt) / END_LINGER);
	if (!Warning(s, now))
		return 0.6f;
	const float left = WarnLeft(s, now), rate = left < 2.0f ? 4.0f : 2.0f;
	return 0.65f + 0.35f * fabsf(sinf((now - s.at) * 3.14159265f * rate));
}

// The ring that closes on the danger's edge as the warning runs out: from (1 + CLOSE_FROM) times the ring at its start to the ring itself.
inline float ClosingRadius(const Strike& s, float now)
{
	const float w = s.warn > 0.1f ? s.warn : 0.1f;
	return s.ring * (1.0f + CLOSE_FROM * Clamp01(WarnLeft(s, now) / w));
}

// The angle (degrees) the ring's dashes have turned, and the sweep's angle: a turn every 1.5 s.
inline float DashTurn(const Strike& s, float now) { return fmodf((now - s.at) * 24.0f, 360.0f); }
inline float SweepAngle(const Strike& s, float now) { return fmodf((now - s.at) * 240.0f, 360.0f); }

// Whether a point stands in a strike's danger (the ring and a margin): only while it warns or strikes.
inline bool InRing(const Strike& s, float x, float y, float margin)
{
	if (!s.have || s.ended)
		return false;
	const float dx = x - s.x, dy = y - s.y, r = s.ring + margin;
	return dx * dx + dy * dy <= r * r;
}

// The strike whose warning the player is under now (inside its ring, margin units included): its index, -1 for none; left its seconds.
inline int DangerAt(const Fx& f, float x, float y, float now, float margin, float& left)
{
	int best = -1;
	left = 0.0f;
	for (int i = 0; i < MAX_STRIKES; i++)
	{
		const Strike& s = f.strikes[i];
		if (!Warning(s, now) || !InRing(s, x, y, margin))
			continue;
		const float l = WarnLeft(s, now);
		if (best < 0 || l < left)
		{
			best = i;
			left = l;
		}
	}
	return best;
}

// ---- a beam ---------------------------------------------------------------------------------------------------------------------------

struct BeamShape
{
	float head;  // 0: its head at the sky, 1: on the ground
	float width; // of its full width
	float alpha;
};

inline BeamShape BeamAt(float age)
{
	BeamShape b;
	b.head = Clamp01(age / BEAM_FALL);
	if (age < 0.0f || age >= BEAM_LIFE)
	{
		b.width = 0.0f;
		b.alpha = 0.0f;
		return b;
	}
	const float fade = age < BEAM_FULL ? 1.0f : 1.0f - (age - BEAM_FULL) / (BEAM_LIFE - BEAM_FULL);
	b.width = 0.55f + 0.45f * fade;
	b.alpha = fade;
	return b;
}

inline float FlashAlpha(float age) { return age < BEAM_FALL ? 0.0f : Clamp01(1.0f - (age - BEAM_FALL) / FLASH_LIFE); }
inline float ShockRadius(float age, float blast) { return blast * SHOCK_REACH * Clamp01((age - BEAM_FALL) / SHOCK_LIFE); }
inline float ShockAlpha(float age) { return age < BEAM_FALL ? 0.0f : 0.8f * Clamp01(1.0f - (age - BEAM_FALL) / (SHOCK_LIFE * 1.2f)); }
inline float EmberAlpha(float age) { return age < BEAM_FALL ? 0.0f : 0.5f * Clamp01(1.0f - (age - BEAM_FALL) / (EMBER_LIFE - BEAM_FALL)); }

// The dynamic light of a beam as it lands: its radius (units) and its strength (0 to 1).
inline float LightRadius(float age) { return age < BEAM_FALL ? 0.0f : 640.0f * Clamp01(1.0f - (age - BEAM_FALL) / 0.7f); }

// ---- pings ----------------------------------------------------------------------------------------------------------------------------

// A ping is bright for its first seconds, then fades; it pulses out three times as it comes.
inline float PingAlpha(float age)
{
	if (age < 0.0f || age >= PING_LIFE)
		return 0.0f;
	return age < PING_LIFE - 1.5f ? 1.0f : (PING_LIFE - age) / 1.5f;
}
// The pulse ring's size (0 to 1) and strength, three times in the first 1.5 s.
inline float PingPulse(float age, float& alpha)
{
	if (age < 0.0f || age >= 1.5f)
	{
		alpha = 0.0f;
		return 0.0f;
	}
	const float t = fmodf(age, 0.5f) / 0.5f;
	alpha = 1.0f - t;
	return t;
}

// The Lance is one red everywhere (the owner's word): the ring, the beams, the flash, the light, the radars, the buttons and the banner.
// A bright red for the cores and the lines, a deeper red for the glows; no white-hot or orange anywhere.
const Rgb RING_RED = {255, 32, 24};   // the ring's band, the markers
const Rgb RING_HOT = {255, 84, 70};   // its bright line, the chevrons, the seconds left: the brightest red
const Rgb BEAM_CORE = {255, 72, 58};  // a beam's core, the flash's middle
const Rgb BEAM_MID = {235, 22, 14};   // a beam's middle
const Rgb BEAM_HALO = {170, 4, 2};    // a beam's glow, the embers: the deep red
const Rgb LANCE_LIGHT = {255, 40, 28}; // the dynamic light as a beam lands
const Rgb PING_COL = {120, 230, 255};

// ---- the Lance's state as the game counts it down ------------------------------------------------------------------------------------

inline int CooldownLeft(const LanceState& st, float now)
{
	if (!st.have)
		return 0;
	const float left = st.coolUntil - now;
	return left > 0.0f ? (int)ceilf(left) : 0;
}

inline bool Researched(const LanceState& st) { return st.have && (st.flags & F_RESEARCHED) != 0; }

// Ready as the server last said: researched, nothing under way, the cooldown run out.
inline bool Ready(const LanceState& st, float now)
{
	return Researched(st) && (st.flags & F_READY) != 0 && !(st.flags & F_FIRING) && CooldownLeft(st, now) == 0;
}

// The word for the Lance's state: READY, the cooldown "2:14", FIRING, or "" when not researched.
inline void StateWord(const LanceState& st, float now, char* out, int room)
{
	if (!Researched(st))
	{
		snprintf(out, room, "%s", "");
		return;
	}
	if (st.flags & F_FIRING)
	{
		snprintf(out, room, "FIRING");
		return;
	}
	const int left = CooldownLeft(st, now);
	if (left > 0)
	{
		snprintf(out, room, "%d:%02d", left / 60, left % 60);
		return;
	}
	snprintf(out, room, "%s", (st.flags & F_READY) ? "READY" : "NOT NOW");
}

// ---- the map's mark menu (15.6): a click on the MAP tab's map, the commander's minimap ------------------------------------------------

enum
{
	MM_ATTACK = 0,
	MM_DEFEND,
	MM_MOVE,
	MM_RALLY,
	MM_LANCE,
	MM_CAMERA,
	MM_PING,
	MM_SUPPLY, // a supply truck to the building clicked on (MenuSupply)
	MM_KINDS
};

inline const char* MenuLabel(int item)
{
	static const char* const labels[MM_KINDS] = {"ATTACK", "DEFEND", "MOVE", "RALLY", "ORBITAL LANCE", "CAMERA HERE", "PING", "SEND SUPPLIES"};
	return item >= 0 && item < MM_KINDS ? labels[item] : "";
}

// The mark kind the server reads in st_map_mark (st_rules.inc ST_MARK_*; 9 the Lance); 0 for an item that sends none.
inline int MenuMarkKind(int item)
{
	switch (item)
	{
	case MM_ATTACK: return 1;
	case MM_MOVE: return 2;
	case MM_DEFEND: return 3;
	case MM_RALLY: return 5;
	case MM_LANCE: return 9;
	default: return 0;
	}
}

// The mark's colour on the radar for an item (the Lance red, the ping cyan, the camera white).
inline Rgb MenuColour(int item)
{
	switch (item)
	{
	case MM_ATTACK: return h9st::MARK_RED;
	case MM_DEFEND: return h9st::MARK_BLUE;
	case MM_MOVE: return h9st::MARK_GREEN;
	case MM_RALLY: return h9st::MARK_WHITE;
	case MM_LANCE: return RING_RED;
	case MM_PING: return PING_COL;
	default: return h9st::MARK_WHITE;
	}
}

struct MarkMenu
{
	bool open;
	int px, py;          // where it was clicked (the menu's corner stands there)
	int place;           // the supply place MM_SUPPLY is for
	float wx, wy, wz;    // the world's point
	bool haveZ;          // wz was found (a trace in the world); else the server finds the floor
	int items[MM_KINDS];
	bool enabled[MM_KINDS];
	char note[MM_KINDS][12];
	int n;
	int hover;
	int x, y, w, rowH, headH; // its box: a heading then n rows
	int H() const { return headH + n * rowH; }
};

// Opens the menu at a click (px, py; the world's x, y, z there): the commander's marks, the Lance when researched (greyed with its cooldown
// while it cools), the camera in his top-down view, and a ping; anyone else gets no menu (a click pings). The box stands right and below
// the click, moved in to stay inside the screen's rectangle (sx, sy, sw, sh). rowH and w in pixels.
inline void MenuOpen(MarkMenu& m, int px, int py, float wx, float wy, float wz, bool haveZ, bool commander, const LanceState& st, float now,
	bool topdown, int sx, int sy, int sw, int sh, int w, int rowH)
{
	memset(&m, 0, sizeof(m));
	m.hover = -1;
	if (!commander)
		return;
	m.open = true;
	m.px = px;
	m.py = py;
	m.wx = wx;
	m.wy = wy;
	m.wz = wz;
	m.haveZ = haveZ;
	auto add = [&](int item, bool on, const char* note) {
		m.items[m.n] = item;
		m.enabled[m.n] = on;
		snprintf(m.note[m.n], sizeof(m.note[m.n]), "%s", note ? note : "");
		m.n++;
	};
	add(MM_ATTACK, true, "Q");
	add(MM_DEFEND, true, "F");
	add(MM_MOVE, true, "V");
	add(MM_RALLY, true, "C");
	if (Researched(st))
	{
		char word[12];
		StateWord(st, now, word, sizeof(word));
		const bool ready = Ready(st, now);
		add(MM_LANCE, ready, ready ? "L" : word);
	}
	if (topdown)
		add(MM_CAMERA, true, "");
	add(MM_PING, true, "");
	m.w = w;
	m.rowH = rowH > 8 ? rowH : 8;
	m.headH = m.rowH;
	m.x = px + 6;
	m.y = py + 6;
	if (m.x + m.w > sx + sw)
		m.x = px - 6 - m.w;
	if (m.y + m.H() > sy + sh)
		m.y = py - 6 - m.H();
	if (m.x < sx)
		m.x = sx;
	if (m.y < sy)
		m.y = sy;
}

// The menu opened on a building that stores supplies: a truck to it (st_supply's st_sup_send). The box moves up when the row needs it.
inline void MenuSupply(MarkMenu& m, int place, int sy, int sh)
{
	if (!m.open || place <= 0 || m.n >= MM_KINDS)
		return;
	m.place = place;
	m.items[m.n] = MM_SUPPLY;
	m.enabled[m.n] = true;
	m.note[m.n++][0] = 0;
	if (m.y + m.H() > sy + sh)
		m.y = sy + sh - m.H() > sy ? sy + sh - m.H() : sy;
}

// The row under the cursor: its index in items, -1 for none (the heading, or outside).
inline int MenuItemAt(const MarkMenu& m, int mx, int my)
{
	if (!m.open || mx < m.x || mx >= m.x + m.w || my < m.y + m.headH || my >= m.y + m.H())
		return -1;
	const int k = (my - m.y - m.headH) / m.rowH;
	return k >= 0 && k < m.n ? k : -1;
}

inline bool MenuHas(const MarkMenu& m, int mx, int my) { return m.open && mx >= m.x && mx < m.x + m.w && my >= m.y && my < m.y + m.H(); }

inline int RoundU(float v) { return h9st::ClampI(h9st::RoundI(v), -32767, 32767); }

// The command an item sends (out empty for the camera, which the game moves itself): "st_map_mark <kind> <x> <y> [z]" or
// "st_map_ping <x> <y> [z]"; for anyone's plain click on the map, MenuPing.
inline void MenuCommand(const MarkMenu& m, int item, char* out, int room)
{
	out[0] = 0;
	const int kind = MenuMarkKind(item);
	if (kind)
	{
		if (m.haveZ)
			snprintf(out, room, "st_map_mark %d %d %d %d", kind, RoundU(m.wx), RoundU(m.wy), RoundU(m.wz));
		else
			snprintf(out, room, "st_map_mark %d %d %d", kind, RoundU(m.wx), RoundU(m.wy));
	}
	else if (item == MM_SUPPLY)
		snprintf(out, room, "st_sup_send %d", m.place);
	else if (item == MM_PING)
	{
		if (m.haveZ)
			snprintf(out, room, "st_map_ping %d %d %d", RoundU(m.wx), RoundU(m.wy), RoundU(m.wz));
		else
			snprintf(out, room, "st_map_ping %d %d", RoundU(m.wx), RoundU(m.wy));
	}
}

inline void MenuPing(float wx, float wy, float wz, bool haveZ, char* out, int room)
{
	if (haveZ)
		snprintf(out, room, "st_map_ping %d %d %d", RoundU(wx), RoundU(wy), RoundU(wz));
	else
		snprintf(out, room, "st_map_ping %d %d", RoundU(wx), RoundU(wy));
}
} // namespace h9fx
