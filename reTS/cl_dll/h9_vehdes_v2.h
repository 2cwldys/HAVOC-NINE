// ---- H9 vehicle designer: the window, its arithmetic and its messages, with no engine (docs\STRATEGY.txt 8.9.8, 15.13) ----------------------------
// The server (st_factory.amxx) sends what a design is made of as data (OP_PART: chassis, engines, weapons, defence parts, armour types, looks),
// the design it opens with (OP_STATE) and the side's library (OP_LIB); this draws it and works out a changed design at once with the rules of
// include\st_factory.inc. The server checks every design again when it is ordered, asked for, saved or fitted.
//
// h9_vehdes.cpp is the engine's part. Pure: tests\render_vehdes_v2.cpp draws it and checks the rules.
#pragma once

#include "h9_cmdui.h"
#include "h9_cmdui_kit.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace h9vehdes
{
// the message H9StNote's first byte (h9_stnote_calc.h has 1 to 6, 7 and 8 are the respawn screen's, 9 the vote's)
enum
{
	OP_PART = 10,  // byte group, byte index, byte flags (P_*), then the group's numbers and strings: ParsePart
	OP_STATE = 11, // the design to show and what he may do: ParseState
	OP_LIB = 12,   // byte index (0 first: the list starts again), byte flags (1 a saved one, 2 the last), CELLS bytes, string name
	OP_SAID = 13   // byte good, string: the server's answer to a button; byte 2: the window closes
};
enum
{
	G_CHASSIS,
	G_ENGINE,
	G_WEAPON,
	G_DEFENCE,
	G_ARMOUR,
	G_LOOK,
	G_COUNT
};
enum
{
	P_LOCKED = 1, // its research is not finished (need names it)
	P_FIRST = 2   // the list starts again: everything before it is dropped
};
// a design's cells, as include\st_factory.inc's ST_DES_*
enum
{
	D_CHASSIS,
	D_ENGINE,
	D_FRONT,
	D_SIDE,
	D_REAR,
	D_W1,
	D_W2,
	D_W3,
	D_DEFENCE,
	D_ARMOUR,
	D_LOOK,
	CELLS
};
enum
{
	S_COMMANDER = 1, // he sits in the chair: he saves and deletes
	S_ORDERS = 2,    // a library design is ordered, not asked for
	S_CUSTOM = 4,    // and a design of his own too
	S_REFIT = 8,     // opened at a vehicle: `was` is the design it has, and the window fits another to it
	S_STOCKONLY = 16 // st_veh_custom 0
};
const int SLOTS = 3, MAX_CHASSIS = 12, MAX_PARTS = 17, MAX_LOOKS = 24, MAX_LIB = 32, NAME = 24, PATH = 96;
const int LOOK_NOTE = 255; // a G_LOOK part that names a model's type alone

struct Chassis
{
	bool have = false, locked = false;
	char name[NAME] = {}, need[NAME] = {}, model[PATH] = {};
	int cost = 0, scale = 1000; // scale: the map's price multiplier, thousandths
	int hull = 0, maxWt = 0, top = 0, slot[SLOTS] = {}, plates = 0, heatOut = 0, secs = 0, type = 0, only = 0;
	uint8_t stock[CELLS] = {}; // the design it starts with
};
struct Part
{
	bool have = false, locked = false;
	char name[NAME] = {}, need[NAME] = {};
	int cost = 0, weight = 0, heat = 0, size = 0;     // a weapon, a defence part (half-tons); an armour type: one plate's cost, QUARTER-tons and points
	int costPct = 0, power = 0, heatPct = 100;        // an engine
	uint16_t on = 0xFFFF;                             // the chassis it fits, a bit each
};
struct Look
{
	int index = 0, type = 0; // its number in a design's cell; the vehicle type it is offered for
	char name[NAME] = {}, model[PATH] = {};
};
struct LibRow
{
	uint8_t d[CELLS] = {};
	bool saved = false;
	char name[NAME] = {};
};

struct Data
{
	Chassis chassis[MAX_CHASSIS];
	Part engine[MAX_PARTS], weapon[MAX_PARTS], defence[MAX_PARTS], armour[MAX_PARTS];
	Look look[MAX_LOOKS];
	int numLooks = 0;
	LibRow lib[MAX_LIB];
	int numLib = 0;
	int flags = 0, slotSecs = 3, side = 0, credits = 0;
	uint8_t was[CELLS] = {}; // a refit: what the vehicle is now
	const Part* PartsOf(int group) const { return group == G_ENGINE ? engine : (group == G_WEAPON ? weapon : (group == G_DEFENCE ? defence : armour)); }
	int Offered(int group, int chassis) const
	{
		int n = 0;
		for (int i = 0; i < MAX_PARTS; i++)
			n += PartsOf(group)[i].have && ((PartsOf(group)[i].on >> chassis) & 1) ? 1 : 0;
		return n;
	}
};

// ---- the messages ------------------------------------------------------------------------------------------------------------------------------
struct Reader
{
	const uint8_t* p;
	int n, at = 0;
	bool bad = false;
	Reader(const void* b, int size) : p((const uint8_t*)b), n(size) {}
	int Byte()
	{
		if (at >= n)
		{
			bad = true;
			return 0;
		}
		return p[at++];
	}
	int Short()
	{
		const int a = Byte(), b = Byte();
		return (int16_t)(a | (b << 8));
	}
	void Str(char* out, int cap)
	{
		int k = 0;
		for (;;)
		{
			const int c = Byte();
			if (bad || !c)
				break;
			if (k < cap - 1 && c >= ' ')
				out[k++] = (char)c;
		}
		out[k] = 0;
	}
};

inline bool ParsePart(Data& d, const void* buf, int size)
{
	Reader r(buf, size);
	if (r.Byte() != OP_PART)
		return false;
	const int group = r.Byte(), i = r.Byte(), flags = r.Byte();
	if (flags & P_FIRST)
	{
		const Data old = d;
		d = Data();
		d.flags = old.flags, d.slotSecs = old.slotSecs, d.side = old.side, d.credits = old.credits;
		memcpy(d.was, old.was, sizeof(d.was));
		memcpy(d.lib, old.lib, sizeof(d.lib));
		d.numLib = old.numLib;
	}
	if (group == G_CHASSIS)
	{
		if (i < 1 || i >= MAX_CHASSIS)
			return false;
		Chassis c;
		c.locked = (flags & P_LOCKED) != 0;
		c.type = r.Byte();
		c.cost = r.Short(), c.scale = r.Short(), c.hull = r.Short(), c.maxWt = r.Byte(), c.top = r.Short();
		for (int& s : c.slot)
			s = r.Byte();
		c.plates = r.Byte(), c.heatOut = r.Short(), c.secs = r.Byte(), c.only = r.Byte();
		for (uint8_t& v : c.stock)
			v = (uint8_t)r.Byte();
		r.Str(c.name, NAME), r.Str(c.need, NAME), r.Str(c.model, PATH);
		if (r.bad)
			return false;
		c.have = true;
		d.chassis[i] = c;
		return true;
	}
	if (group == G_LOOK)
	{
		Look l;
		l.index = i;
		l.type = r.Byte();
		r.Str(l.name, NAME), r.Str(l.model, PATH);
		if (i == LOOK_NOTE)
			return !r.bad; // whose model it is (H9VehDes_LookType), offered nowhere
		if (r.bad || d.numLooks >= MAX_LOOKS)
			return false;
		d.look[d.numLooks++] = l;
		return true;
	}
	if (group < G_ENGINE || group > G_ARMOUR || i < 0 || i >= MAX_PARTS)
		return false;
	Part q;
	q.locked = (flags & P_LOCKED) != 0;
	if (group == G_ENGINE)
		q.costPct = r.Byte(), q.power = r.Byte(), q.heatPct = r.Byte();
	else
	{
		q.size = r.Byte(), q.cost = r.Short(), q.weight = r.Byte(), q.heat = r.Short();
		q.on = (uint16_t)r.Short();
	}
	r.Str(q.name, NAME), r.Str(q.need, NAME);
	if (r.bad)
		return false;
	q.have = true;
	const_cast<Part*>(d.PartsOf(group))[i] = q;
	return true;
}

// OP_STATE: byte open (1 the window opens on this design, 0 the figures alone), byte flags S_*, byte side, short credits (tens), byte slot
// seconds, CELLS bytes the design, then with S_REFIT CELLS bytes the vehicle's own.
inline bool ParseState(Data& d, const void* buf, int size, bool& open, uint8_t design[CELLS])
{
	Reader r(buf, size);
	if (r.Byte() != OP_STATE)
		return false;
	open = r.Byte() != 0;
	d.flags = r.Byte(), d.side = r.Byte(), d.credits = r.Short() * 10, d.slotSecs = r.Byte();
	for (int i = 0; i < CELLS; i++)
		design[i] = (uint8_t)r.Byte();
	if (d.flags & S_REFIT)
		for (uint8_t& v : d.was)
			v = (uint8_t)r.Byte();
	return !r.bad;
}

inline bool ParseLib(Data& d, const void* buf, int size)
{
	Reader r(buf, size);
	if (r.Byte() != OP_LIB)
		return false;
	const int i = r.Byte(), flags = r.Byte();
	LibRow l;
	l.saved = (flags & 1) != 0;
	for (uint8_t& v : l.d)
		v = (uint8_t)r.Byte();
	r.Str(l.name, NAME);
	if (r.bad || i < 0 || i >= MAX_LIB || i > d.numLib)
		return false;
	d.lib[i] = l;
	d.numLib = i + 1;
	return true;
}

// ---- the arithmetic (include\st_factory.inc's St_Design*, on the numbers that came) ---------------------------------------------------------------
struct Sum
{
	int cost = 0, secs = 0, weight = 0, maxWt = 0, top = 0, hull = 0, armour[3] = {}, heat = 0, heatOut = 0, over = -1;
};
inline const Chassis* ChassisOf(const Data& t, const uint8_t* d)
{
	const int c = d[D_CHASSIS];
	return c >= 1 && c < MAX_CHASSIS && t.chassis[c].have ? &t.chassis[c] : nullptr;
}
inline const Part& PartOf(const Data& t, int group, int i)
{
	static const Part none;
	return i >= 0 && i < MAX_PARTS && t.PartsOf(group)[i].have ? t.PartsOf(group)[i] : none;
}
// What a defence part or an armour type does, for the foot line ("" plain).
inline const char* PartSays(int group, int i)
{
	static const char* const armour[] = {"", "60% off the first rocket on a face, and its burst hurts men beside it", "40% off every rocket, half the armour"};
	if (group == G_ARMOUR && i >= 0 && i < 3)
		return armour[i];
	return group == G_DEFENCE && i == 1 ? "smoke breaks missile aim, two charges a trip to the depot" : "";
}
inline int Plates(const uint8_t* d) { return d[D_FRONT] + 2 * d[D_SIDE] + d[D_REAR]; }
inline Sum Work(const Data& t, const uint8_t* d)
{
	Sum s;
	const Chassis* c = ChassisOf(t, d);
	if (!c)
		return s;
	const Part &e = PartOf(t, G_ENGINE, d[D_ENGINE]), &df = PartOf(t, G_DEFENCE, d[D_DEFENCE]), &ar = PartOf(t, G_ARMOUR, d[D_ARMOUR]);
	const int plates = Plates(d);
	s.cost = c->cost + c->cost * e.costPct / 100 + plates * ar.cost + df.cost;
	s.weight = (plates * ar.weight + 1) / 2 + df.weight;
	s.heat = df.heat;
	s.secs = c->secs;
	for (int i = 0; i < SLOTS; i++)
	{
		const int w = d[D_W1 + i];
		const Part& p = PartOf(t, G_WEAPON, w);
		s.cost += p.cost, s.weight += p.weight, s.heat += p.heat;
		s.secs += w ? t.slotSecs : 0;
	}
	if (c->scale != 1000)
	{
		s.cost = (int)floorf(s.cost * (c->scale / 1000.0f) + 0.5f);
		s.cost = s.cost < 1 ? 1 : s.cost;
	}
	s.maxWt = c->maxWt, s.hull = c->hull;
	int load = c->maxWt > 0 ? s.weight * 1000 / c->maxWt : 500;
	load = load > 2000 ? 2000 : load;
	int f = e.power * (1250 - load / 2) / 100;
	f = f < 400 ? 400 : (f > 1150 ? 1150 : f);
	s.top = c->top * f / 1000;
	for (int i = 0; i < 3; i++)
		s.armour[i] = d[D_FRONT + i] * ar.heat;
	s.heatOut = c->heatOut * e.heatPct / 100;
	if (s.heat > s.heatOut)
		s.over = 1000 / (s.heat - s.heatOut);
	return s;
}
// Whether a weapon goes in a slot (St_DesignCheck's rules; research apart).
inline bool Fits(const Data& t, const uint8_t* d, int slot, int weapon)
{
	const Chassis* c = ChassisOf(t, d);
	if (!c || slot < 0 || slot >= SLOTS || c->slot[slot] == 0)
		return false;
	if (weapon == 0)
		return true;
	if (slot == 0 && c->only && weapon != c->only)
		return false; // the artillery's first slot takes its own gun alone
	const Part& p = PartOf(t, G_WEAPON, weapon);
	return p.have && p.size <= c->slot[slot] && ((p.on >> d[D_CHASSIS]) & 1);
}

enum Verdict
{
	V_OK,
	V_CHASSIS,
	V_HEAVY,
	V_RESEARCH,
	V_PART,
	V_STOCK
};
inline bool SameDesign(const uint8_t* a, const uint8_t* b) { return 0 == memcmp(a, b, D_LOOK); } // its look apart
// The library's row that is this design in this look: the saved ones first.
inline const LibRow* Exact(const Data& t, const uint8_t* d)
{
	for (int i = t.numLib - 1; i >= 0; i--)
		if (0 == memcmp(t.lib[i].d, d, CELLS))
			return &t.lib[i];
	return nullptr;
}
inline const LibRow* InLibrary(const Data& t, const uint8_t* d)
{
	if (const LibRow* l = Exact(t, d))
		return l;
	for (int i = 0; i < t.numLib; i++)
		if (SameDesign(t.lib[i].d, d))
			return &t.lib[i];
	return nullptr;
}
// What stands in the way, in plain words: the head line and what to do about it.
inline Verdict Judge(const Data& t, const uint8_t* d, char* head, size_t headCap, char* tip, size_t tipCap)
{
	const Chassis* c = ChassisOf(t, d);
	head[0] = tip[0] = 0;
	if (!c)
	{
		snprintf(head, headCap, "Pick a chassis");
		return V_CHASSIS;
	}
	const Sum s = Work(t, d);
	for (int i = 0; i < SLOTS; i++)
		if (d[D_W1 + i] && !Fits(t, d, i, d[D_W1 + i]))
		{
			snprintf(head, headCap, "A weapon does not fit");
			snprintf(tip, tipCap, "Pick another for slot %d", i + 1);
			return V_PART;
		}
	if (s.weight > s.maxWt)
	{
		snprintf(head, headCap, "Too heavy by %.1f t", (s.weight - s.maxWt) / 2.0f);
		snprintf(tip, tipCap, "%s", Plates(d) ? "Take off a plate or fit a lighter weapon" : "Fit a lighter weapon");
		return V_HEAVY;
	}
	const char* need = c->locked ? c->need : nullptr;
	const Part* parts[6] = {&PartOf(t, G_ENGINE, d[D_ENGINE]), &PartOf(t, G_WEAPON, d[D_W1]), &PartOf(t, G_WEAPON, d[D_W2]), &PartOf(t, G_WEAPON, d[D_W3]),
		&PartOf(t, G_DEFENCE, d[D_DEFENCE]), &PartOf(t, G_ARMOUR, d[D_ARMOUR])};
	for (const Part* p : parts)
		if (!need && p->locked)
			need = p->need;
	if (need)
	{
		snprintf(head, headCap, "Needs %s", need[0] ? need : "research");
		snprintf(tip, tipCap, "%s", (t.flags & S_COMMANDER) ? "Research it in the Lab. You may save it now" : "The commander researches it in the Lab");
		return V_RESEARCH;
	}
	if ((t.flags & S_STOCKONLY) && !InLibrary(t, d))
	{
		snprintf(head, headCap, "Stock designs only");
		snprintf(tip, tipCap, "This server builds the library's designs");
		return V_STOCK;
	}
	snprintf(head, headCap, "It can be built");
	return V_OK;
}

// ---- what the window holds -------------------------------------------------------------------------------------------------------------------------
enum HitKind
{
	HIT_NONE,
	HIT_CHASSIS,
	HIT_SLOT,  // 0 to 2 a weapon's, 3 the armour type, 4 the defence part
	HIT_MINUS, // a facing's
	HIT_PLUS,
	HIT_ENGINE,
	HIT_PART,
	HIT_LOOK,
	HIT_ORDER,
	HIT_SAVE,
	HIT_LOAD,
	HIT_REFIT,
	HIT_DELETE,
	HIT_CLOSE,
	HIT_LIB,
	HIT_WINDOW // the window itself: the click goes nowhere else
};
struct Hit
{
	int kind = HIT_NONE, index = 0;
	bool operator==(const Hit& o) const { return kind == o.kind && index == o.index; }
};
enum Mode
{
	M_DESIGN,
	M_LOAD, // the library in the right column
	M_NAME  // the name of a design to save
};
const int SLOT_ARMOUR = 3, SLOT_DEFENCE = 4;

struct Model
{
	Data t;
	uint8_t d[CELLS] = {};
	int slot = 0;
	int facing = 0;
	Mode mode = M_DESIGN;
	char name[NAME] = {};
	Hit hover;
	bool deleteAsked = false;
	char said[128] = {};
	bool saidGood = false;
	char sideName[32] = {};
};

// The parts a slot may take, best first (largest, dearest), "Empty" last. Returns how many.
inline int SlotParts(const Model& m, int slot, int out[MAX_PARTS])
{
	int n = 0;
	const int group = slot == SLOT_ARMOUR ? G_ARMOUR : (slot == SLOT_DEFENCE ? G_DEFENCE : G_WEAPON);
	for (int i = 0; i < MAX_PARTS; i++)
	{
		const Part& p = m.t.PartsOf(group)[i];
		if (!p.have || !((p.on >> m.d[D_CHASSIS]) & 1) || (group == G_WEAPON && i && !Fits(m.t, m.d, slot, i)))
			continue;
		out[n++] = i;
	}
	auto before = [&](int a, int b) {
		const Part &x = m.t.PartsOf(group)[a], &y = m.t.PartsOf(group)[b];
		if (group != G_WEAPON)
			return a < b;
		if (!a || !b)
			return a != 0;
		return x.size != y.size ? x.size > y.size : (x.cost != y.cost ? x.cost > y.cost : a < b);
	};
	for (int a = 1; a < n; a++)
		for (int b = a; b > 0 && before(out[b], out[b - 1]); b--)
		{
			const int v = out[b];
			out[b] = out[b - 1], out[b - 1] = v;
		}
	return n;
}
inline int CellOfSlot(int slot) { return slot == SLOT_ARMOUR ? (int)D_ARMOUR : (slot == SLOT_DEFENCE ? (int)D_DEFENCE : (int)D_W1 + slot); }
inline bool SlotThere(const Model& m, int slot)
{
	const Chassis* c = ChassisOf(m.t, m.d);
	if (!c)
		return false;
	if (slot < SLOTS)
		return c->slot[slot] != 0;
	return m.t.Offered(slot == SLOT_ARMOUR ? G_ARMOUR : G_DEFENCE, m.d[D_CHASSIS]) > 1;
}
inline void NextSlot(Model& m)
{
	for (int k = 1; k <= 5; k++)
		if (SlotThere(m, (m.slot + k) % 5))
		{
			m.slot = (m.slot + k) % 5;
			return;
		}
}
inline void PutDesign(Model& m, const uint8_t* d)
{
	memcpy(m.d, d, CELLS);
	m.deleteAsked = false;
	if (!SlotThere(m, m.slot))
		m.slot = 0;
}

// A click or a key's meaning: true when the design or the window's own state changed; false for what the engine's part does (order, save, close).
inline bool Act(Model& m, const Hit& h)
{
	const Chassis* c = ChassisOf(m.t, m.d);
	if (h.kind != HIT_DELETE)
		m.deleteAsked = false;
	switch (h.kind)
	{
	case HIT_CHASSIS:
		if (h.index < 1 || h.index >= MAX_CHASSIS || !m.t.chassis[h.index].have || h.index == m.d[D_CHASSIS] || (m.t.flags & S_REFIT))
			return false;
		PutDesign(m, m.t.chassis[h.index].stock);
		m.said[0] = 0;
		return true;
	case HIT_SLOT:
		if (!SlotThere(m, h.index))
			return false;
		m.slot = h.index;
		return true;
	case HIT_MINUS:
	case HIT_PLUS:
	{
		if (!c || h.index < 0 || h.index > 2)
			return false;
		m.facing = h.index;
		uint8_t& v = m.d[D_FRONT + h.index];
		if (h.kind == HIT_MINUS ? v == 0 : v >= c->plates)
			return false;
		v = (uint8_t)(h.kind == HIT_MINUS ? v - 1 : v + 1);
		return true;
	}
	case HIT_ENGINE:
		if (!PartOf(m.t, G_ENGINE, h.index).have || m.d[D_ENGINE] == h.index)
			return false;
		m.d[D_ENGINE] = (uint8_t)h.index;
		return true;
	case HIT_PART:
	{
		int list[MAX_PARTS];
		const int n = SlotParts(m, m.slot, list);
		for (int i = 0; i < n; i++)
			if (list[i] == h.index)
			{
				m.d[CellOfSlot(m.slot)] = (uint8_t)h.index;
				return true;
			}
		return false;
	}
	case HIT_LOOK:
		m.d[D_LOOK] = (uint8_t)h.index;
		return true;
	case HIT_LOAD:
		m.mode = m.mode == M_LOAD ? M_DESIGN : M_LOAD;
		return true;
	case HIT_LIB:
		if (h.index < 0 || h.index >= m.t.numLib || !ChassisOf(m.t, m.t.lib[h.index].d))
			return false;
		if ((m.t.flags & S_REFIT) && m.t.lib[h.index].d[D_CHASSIS] != m.t.was[D_CHASSIS])
			return false;
		PutDesign(m, m.t.lib[h.index].d);
		m.mode = M_DESIGN;
		return true;
	}
	return false;
}

// ---- pictures, the engine's (or the test's) part ----------------------------------------------------------------------------------------------------
enum PicView
{
	PIC_SMALL, // three-quarter, for the lists
	PIC_SIDE   // from its left side, the nose to the left
};
struct Pictures
{
	virtual ~Pictures() {}
	// The picture of a model fitted into the box, centred; false while there is none (yet).
	virtual bool Draw(cmdui::Ui& ui, const char* model, PicView view, float x, float y, float w, float h, bool dim, bool bottom) = 0;
	// Where a weapon slot's muzzle (0 to 2) of this vehicle type shows in the PIC_SIDE picture in that box.
	virtual bool Anchor(int type, int slot, const char* model, float x, float y, float w, float h, float& ax, float& ay) = 0;
	// The seats of a vehicle type (at most 8), and which of them fire a gun (bit 0 the first).
	virtual int Seats(int type, unsigned& armed) = 0;
};

struct Box
{
	float x = 0, y = 0, w = 0, h = 0;
	Hit hit;
};

// ---- the painter: it draws and notes what each box answers to ------------------------------------------------------------------------------------
struct Painter
{
	cmdui::Ui& ui;
	cmdui::Kit kit;
	Pictures& pics;
	Box box[128];
	int numBox = 0;
	Painter(cmdui::Ui& u, Pictures& p) : ui(u), kit(u), pics(p) {}

	Hit At(float x, float y) const
	{
		for (int i = numBox - 1; i >= 0; i--)
			if (x >= box[i].x && x < box[i].x + box[i].w && y >= box[i].y && y < box[i].y + box[i].h)
				return box[i].hit;
		return Hit();
	}
	void Note(float x, float y, float w, float h, int kind, int index = 0)
	{
		if (numBox >= (int)(sizeof(box) / sizeof(box[0])))
			return;
		Box& b = box[numBox++];
		b.x = x, b.y = y, b.w = w, b.h = h;
		b.hit.kind = kind, b.hit.index = index;
	}
	static bool Is(const Model& m, int kind, int index = 0) { return m.hover.kind == kind && m.hover.index == index; }
	static const char* Size(int s) { return s == 1 ? "S" : (s == 2 ? "M" : (s == 3 ? "L" : "")); }
	static void Upper(char* s)
	{
		for (; *s; s++)
			if (*s >= 'a' && *s <= 'z')
				*s -= 32;
	}

	void Button(const Model& m, float x, float y, float w, const char* label, bool on, int hit, const char* key, int kind = cmdui::ST_NORMAL, float h = 46, float px = 13)
	{
		if (on)
			Note(x, y, w, ui.S(h), hit);
		const int st = !on ? cmdui::ST_OFF : (kind == cmdui::ST_DANGER ? kind : (kind == cmdui::ST_HOT || Is(m, hit) ? (int)cmdui::ST_HOT : kind));
		kit.Button(x, y, w, ui.S(h), label, st, key, nullptr, px);
	}

	// what the design would be with the part under the mouse
	static bool Hovered(const Model& m, uint8_t out[CELLS])
	{
		Model t = m;
		if (m.hover.kind != HIT_PART && m.hover.kind != HIT_ENGINE && m.hover.kind != HIT_PLUS && m.hover.kind != HIT_MINUS)
			return false;
		if (!Act(t, m.hover) || 0 == memcmp(t.d, m.d, CELLS))
			return false;
		memcpy(out, t.d, CELLS);
		return true;
	}

	void Head(const Model& m, float x, float y, float W, float H)
	{
		const float mid = y + ui.S(30);
		ui.Grad(x + ui.S(18), y + 1, W - ui.S(19), ui.S(59), cmdui::RAISED, 200, cmdui::BG, 0);
		for (int i = 0; i < 2; i++)
		{
			const cmdui::Pt p[3] = {{x + ui.S(24 + i * 9), y + ui.S(18)}, {x + ui.S(33 + i * 9), mid}, {x + ui.S(24 + i * 9), y + ui.S(42)}};
			ui.Stroke(p, 3, ui.S(3), cmdui::ORANGE, 255);
		}
		float ex = (float)ui.Text(x + ui.S(62), mid, (m.t.flags & S_REFIT) ? "REFIT" : "VEHICLE DESIGNER", cmdui::F_DISPLAY, 24, cmdui::TEXT, 255, cmdui::AL_LEFT, 3, true);
		const cmdui::Rgb col = cmdui::SideCol(m.t.side);
		if (m.sideName[0])
		{
			char up[32];
			snprintf(up, sizeof(up), "%s", m.sideName);
			Upper(up);
			const float cw = ui.TextW(up, cmdui::F_BODY_BOLD, 21) + ui.S(30);
			kit.Slab(ex + ui.S(22), y + ui.S(15), cw, ui.S(30), 6, col, 40, &col, 200);
			ui.Rect(ex + ui.S(23), y + ui.S(21), ui.S(3), ui.S(23), col, 255);
			ui.Text(ex + ui.S(38), mid, up, cmdui::F_BODY_BOLD, 21, cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true);
		}
		float rx = x + W - ui.S(24);
		const bool hot = Is(m, HIT_CLOSE);
		ui.Text(rx, mid, "ESC", cmdui::F_MONO, 17, hot ? cmdui::ORANGE : cmdui::MUTED, 255, cmdui::AL_RIGHT, 0, true);
		ui.Icon("close", rx - ui.S(60), y + ui.S(19), ui.S(22), hot ? cmdui::ORANGE : cmdui::MUTED);
		Note(rx - ui.S(66), y + ui.S(12), ui.S(72), ui.S(36), HIT_CLOSE);
		rx -= ui.S(80);
		const bool cmdr = (m.t.flags & S_COMMANDER) != 0;
		const char* role = cmdr ? "COMMANDER" : "SOLDIER";
		const cmdui::Rgb rc = cmdr ? cmdui::ORANGE : col;
		const float rw = ui.TextW(role, cmdui::F_DISPLAY, 14, 2) + ui.S(30);
		kit.Slab(rx - rw, y + ui.S(15), rw, ui.S(30), 6, rc, 36, &rc, 255);
		ui.Text(rx - rw / 2, mid, role, cmdui::F_DISPLAY, 14, rc, 255, cmdui::AL_CENTRE, 2, true);
		rx -= rw + ui.S(24);
		char t[32];
		snprintf(t, sizeof(t), "\xA2%d", m.t.credits);
		ui.Text(rx, mid, t, cmdui::F_MONO, 24, cmdui::TEXT, 255, cmdui::AL_RIGHT, 0, true);
		ui.Text(rx - ui.TextW(t, cmdui::F_MONO, 24) - ui.S(12), mid, "CREDITS", cmdui::F_DISPLAY, 12, cmdui::MUTED, 255, cmdui::AL_RIGHT, 2, true, false);
		ui.Rect(x + 1, y + ui.S(60), W - 2, 1, cmdui::LINE, 255);
		(void)H;
	}

	void Left(const Model& m, float x, float top, float bot)
	{
		const float w = ui.S(262);
		kit.Caption(x, top, "CHASSIS", x + w);
		int n = 0;
		for (const Chassis& c : m.t.chassis)
			n += c.have ? 1 : 0;
		const float rh = fminf(floorf((bot - top - ui.S(34)) / (n > 8 ? n : 8)), ui.S(84)), h = rh - ui.S(7);
		float y = top + ui.S(24);
		for (int i = 1; i < MAX_CHASSIS; i++)
		{
			const Chassis& c = m.t.chassis[i];
			if (!c.have)
				continue;
			const bool on = m.d[D_CHASSIS] == i, kept = (m.t.flags & S_REFIT) && !on, off = c.locked || kept, hot = !on && !kept && Is(m, HIT_CHASSIS, i);
			if (on)
				kit.SlabGlow(x, y, w, h, 8, cmdui::PURPLE, 70, 7);
			kit.Slab(x, y, w, h, 8, on ? cmdui::PURPLE_DEEP : (hot ? cmdui::RAISED : cmdui::SURFACE), on ? 110 : (hot ? 240 : (off ? 90 : 170)),
				on ? &cmdui::PURPLE : (hot ? &cmdui::ORANGE_DIM : &cmdui::LINE), 255);
			if (on)
				ui.Rect(x, y + ui.S(8), ui.S(3), h - ui.S(8), cmdui::ORANGE, 255);
			pics.Draw(ui, c.model, PIC_SMALL, x + ui.S(10), y + ui.S(4), ui.S(96), h - ui.S(8), off, false);
			const float my = y + h / 2;
			ui.Text(x + ui.S(116), my - ui.S(11), c.name, cmdui::F_BODY_BOLD, 21, off ? cmdui::FAINT : cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true, true, w - ui.S(122));
			if (c.locked)
			{
				ui.Icon("lock", x + ui.S(114), my + ui.S(3), ui.S(16), cmdui::BAD);
				ui.Text(x + ui.S(134), my + ui.S(12), c.need[0] ? c.need : "research", cmdui::F_BODY, 16, cmdui::BAD, 255, cmdui::AL_LEFT, 0, true, true, w - ui.S(140));
			}
			else
			{
				char t[24];
				snprintf(t, sizeof(t), "\xA2%d", (int)(c.cost * (c.scale / 1000.0f) + 0.5f));
				ui.Text(x + ui.S(116), my + ui.S(12), t, cmdui::F_MONO, 17, on ? cmdui::ORANGE : cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true);
				snprintf(t, sizeof(t), "%s%s%s%s%s", Size(c.slot[0]), c.slot[1] ? " " : "", Size(c.slot[1]), c.slot[2] ? " " : "", Size(c.slot[2]));
				ui.Text(x + w - ui.S(12), my + ui.S(12), t, cmdui::F_MONO, 16, cmdui::MUTED, 255, cmdui::AL_RIGHT, 0, true);
			}
			if (!kept)
				Note(x, y, w, h, HIT_CHASSIS, i);
			y += rh;
		}
	}

	void Tag(const Model& m, int slot, const char* mark, const char* text, float bx, float by, float tw)
	{
		const bool on = m.slot == slot, hot = Is(m, HIT_SLOT, slot);
		const cmdui::Rgb col = on ? cmdui::ORANGE : cmdui::PURPLE;
		if (on)
			kit.SlabGlow(bx, by, tw, ui.S(38), 8, cmdui::ORANGE, 70, 7);
		kit.Slab(bx, by, tw, ui.S(38), 8, cmdui::RAISED, hot ? 255 : 245, &col, 255);
		kit.Keycap(bx + ui.S(8), by + ui.S(6), mark, 26, on ? cmdui::ST_HOT : cmdui::ST_NORMAL, 15);
		ui.Text(bx + ui.S(46), by + ui.S(19), text, cmdui::F_BODY_BOLD, 21, hot && !on ? cmdui::ORANGE_HOT : cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true);
		Note(bx, by, tw, ui.S(38), HIT_SLOT, slot);
	}

	void Middle(const Model& m, float x, float top, float w, float bot)
	{
		const Chassis* c = ChassisOf(m.t, m.d);
		const float ph = ui.S(300);
		ui.Rect(x, top, w, ph, cmdui::VOIDC, 120);
		for (float g = ui.S(24); g < w; g += ui.S(24))
			ui.Rect(floorf(x + g), top, 1, ph, cmdui::PURPLE, 10);
		for (float g = ui.S(24); g < ph; g += ui.S(24))
			ui.Rect(x, floorf(top + g), w, 1, cmdui::PURPLE, 10);
		if (!c)
			return;
		const char* model = c->model;
		for (int i = 0; i < m.t.numLooks; i++)
			if (m.t.look[i].type == c->type && m.t.look[i].index == m.d[D_LOOK])
				model = m.t.look[i].model;
		const float px = x + (w - ui.S(560)) / 2, py = top + ph - ui.S(256 + 12), pw = ui.S(560), pH = ui.S(256);
		ui.Rect(x + ui.S(12), top + ph - ui.S(15), w - ui.S(24), 1, cmdui::EDGE, 160);
		const bool drawn = pics.Draw(ui, model, PIC_SIDE, px, py, pw, pH, false, true);
		for (int i = 0; i < SLOTS; i++)
		{
			if (!c->slot[i])
				continue;
			const char* name = m.d[D_W1 + i] ? PartOf(m.t, G_WEAPON, m.d[D_W1 + i]).name : "Empty";
			const float tw = ui.TextW(name, cmdui::F_BODY_BOLD, 21) + ui.S(62), by = top + ui.S(14);
			const float bx = i == 0 ? x + ui.S(14) : (i == 1 ? x + w - ui.S(14) - tw : x + (w - tw) / 2);
			const cmdui::Rgb col = m.slot == i ? cmdui::ORANGE : cmdui::PURPLE;
			float ax, ay;
			if (drawn && pics.Anchor(c->type, i, model, px, py, pw, pH, ax, ay))
			{
				const float drop = by + ui.S(i == 0 ? 60 : (i == 1 ? 52 : 46)), tx = bx + ui.S(20);
				const cmdui::Pt p[4] = {{ax, ay}, {ax, drop}, {tx, drop}, {tx, by + ui.S(38)}};
				ui.Stroke(p, 4, ui.S(1.5f), col, 230);
				ui.Circle(ax, ay, ui.S(5), col, 255);
				ui.Arc(ax, ay, ui.S(10), 0, 360, ui.S(1.5f), col, 200);
			}
			Tag(m, i, Size(c->slot[i]), name, bx, by, tw);
		}
		// the armour's type and the defence part, when the server offers a choice: at the picture's lower corners
		for (int s = SLOT_ARMOUR; s <= SLOT_DEFENCE; s++)
			if (SlotThere(m, s))
			{
				const char* name = PartOf(m.t, s == SLOT_ARMOUR ? G_ARMOUR : G_DEFENCE, m.d[CellOfSlot(s)]).name;
				const float tw = ui.TextW(name, cmdui::F_BODY_BOLD, 21) + ui.S(62);
				Tag(m, s, s == SLOT_ARMOUR ? "A" : "D", name, s == SLOT_ARMOUR ? x + ui.S(14) : x + w - ui.S(14) - tw, top + ph - ui.S(54), tw);
			}
		// the plates of each facing
		const float bw = (w - ui.S(40)) / 3, by = top + ph + ui.S(10);
		static const char* const face[3] = {"Front plates", "Side plates, each", "Rear plates"};
		for (int i = 0; i < 3; i++)
		{
			const float bx = x + ui.S(10) + i * (bw + ui.S(10));
			const int v = m.d[D_FRONT + i], most = c->plates;
			kit.Slab(bx, by, bw, ui.S(58), 8, cmdui::SURFACE, 190, i == m.facing ? &cmdui::EDGE : &cmdui::LINE, 255);
			ui.Text(bx + ui.S(12), by + ui.S(16), face[i], cmdui::F_BODY, 18, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true);
			char t[24];
			snprintf(t, sizeof(t), "%d of %d", v, most);
			ui.Text(bx + ui.S(12), by + ui.S(40), t, cmdui::F_MONO, 20, cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true);
			for (int j = 0; j < most; j++)
				ui.Rect(bx + ui.S(82.0f + j * 9), by + ui.S(33), ui.S(6), ui.S(14), j < v ? cmdui::SIDE1 : cmdui::LINE, 255);
			for (int k = 0; k < 2; k++)
			{
				const float kx = bx + bw - ui.S(k ? 34 : 66);
				const bool off = k ? v >= most : v <= 0;
				kit.Keycap(kx, by + ui.S(16), k ? "+" : "-", 26, off ? cmdui::ST_OFF : (Is(m, k ? HIT_PLUS : HIT_MINUS, i) ? cmdui::ST_HOT : cmdui::ST_NORMAL));
				Note(kx, by + ui.S(12), ui.S(30), ui.S(34), k ? HIT_PLUS : HIT_MINUS, i);
			}
		}
		// the engine
		const float ey = top + ph + ui.S(82);
		kit.Caption(x, ey, "ENGINE", x + w);
		int engines = 0;
		for (const Part& p : m.t.engine)
			engines += p.have ? 1 : 0;
		if (engines)
		{
			const float ew = (w - ui.S(8) * (engines - 1)) / engines;
			float bx = x;
			for (int i = 0; i < MAX_PARTS; i++)
			{
				const Part& p = m.t.engine[i];
				if (!p.have)
					continue;
				const bool on = m.d[D_ENGINE] == i, hot = !on && Is(m, HIT_ENGINE, i);
				kit.Slab(bx, ey + ui.S(20), ew, ui.S(44), 7, on ? cmdui::PURPLE_DEEP : (hot ? cmdui::RAISED : cmdui::SURFACE), on ? 120 : (hot ? 240 : (p.locked ? 90 : 180)),
					on ? &cmdui::PURPLE : (hot ? &cmdui::ORANGE : &cmdui::LINE), 255);
				ui.Text(bx + ew / 2, ey + ui.S(34), p.name, on ? cmdui::F_BODY_BOLD : cmdui::F_BODY, 18, p.locked ? cmdui::FAINT : cmdui::TEXT, 255, cmdui::AL_CENTRE, 0, true, true, ew - ui.S(8));
				char t[32];
				snprintf(t, sizeof(t), "%d%%", p.power);
				if (p.locked)
					ui.Text(bx + ew / 2, ey + ui.S(53), p.need[0] ? p.need : "locked", cmdui::F_BODY, 15, cmdui::BAD, 255, cmdui::AL_CENTRE, 0, true, true, ew - ui.S(8));
				else
					ui.Text(bx + ew / 2, ey + ui.S(52), t, cmdui::F_MONO, 14, on ? cmdui::ORANGE : cmdui::MUTED, 255, cmdui::AL_CENTRE, 0, true);
				Note(bx, ey + ui.S(20), ew, ui.S(44), HIT_ENGINE, i);
				bx += ew + ui.S(8);
			}
		}
		// the parts of the slot that is picked
		const float sy = ey + ui.S(80);
		char cap[48];
		if (m.slot < SLOTS)
			snprintf(cap, sizeof(cap), "SLOT %d: SIZE %s", m.slot + 1, Size(c->slot[m.slot]));
		else
			snprintf(cap, sizeof(cap), "%s", m.slot == SLOT_ARMOUR ? "ARMOUR TYPE" : "DEFENCE");
		kit.Caption(x, sy, cap, x + w, m.slot == SLOT_ARMOUR ? "weight / cost, each plate" : "weight / heat / cost", cmdui::ORANGE);
		int list[MAX_PARTS];
		const int n = SlotParts(m, m.slot, list), now = m.d[CellOfSlot(m.slot)];
		const float cw = (w - ui.S(10)) / 2;
		const int rows = (n + 1) / 2;
		const float rh = rows > 4 ? ui.S(144) / rows : ui.S(36);
		for (int i = 0; i < n; i++)
		{
			const int group = m.slot == SLOT_ARMOUR ? G_ARMOUR : (m.slot == SLOT_DEFENCE ? G_DEFENCE : G_WEAPON);
			const Part& p = m.t.PartsOf(group)[list[i]];
			const float bx = x + (i % 2) * (cw + ui.S(10)), yy = sy + ui.S(20) + (i / 2) * rh, h = rh - ui.S(4), mid = yy + h / 2;
			const bool on = list[i] == now, hot = !on && Is(m, HIT_PART, list[i]);
			kit.Slab(bx, yy, cw, h, 6, on ? cmdui::PURPLE_DEEP : (hot ? cmdui::RAISED : cmdui::SURFACE), on ? 120 : (hot ? 240 : (p.locked ? 90 : 170)),
				on ? &cmdui::PURPLE : (hot ? &cmdui::ORANGE : &cmdui::LINE), 255);
			ui.Text(bx + ui.S(12), mid, p.name, on || hot ? cmdui::F_BODY_BOLD : cmdui::F_BODY, 19, p.locked ? cmdui::FAINT : cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true, true, cw - ui.S(180));
			char t[48];
			if (p.locked)
			{
				snprintf(t, sizeof(t), "needs %s", p.need[0] ? p.need : "research");
				ui.Text(bx + cw - ui.S(10), mid, t, cmdui::F_BODY, 16, cmdui::BAD, 255, cmdui::AL_RIGHT, 0, true);
			}
			else if (list[i] || group != G_WEAPON)
			{
				if (group == G_ARMOUR)
					snprintf(t, sizeof(t), "%.2gt  \xA2%d", p.weight / 4.0f, p.cost);
				else if (list[i])
					snprintf(t, sizeof(t), "%.1ft  %.1f  \xA2%d", p.weight / 2.0f, p.heat / 10.0f, p.cost);
				else
					t[0] = 0;
				ui.Text(bx + cw - ui.S(10), mid, t, cmdui::F_MONO, 16, hot ? cmdui::ORANGE : cmdui::MUTED, 255, cmdui::AL_RIGHT, 0, true);
			}
			if (on)
				ui.Icon("check", bx + cw - ui.S(178), mid - ui.S(9), ui.S(18), cmdui::GOOD);
			Note(bx, yy, cw, h, HIT_PART, list[i]);
		}
		// the look
		const float ly = sy + ui.S(28) + rows * rh, lh = fminf(bot - ly - ui.S(30), ui.S(118));
		const Look* looks[MAX_LOOKS];
		int nl = 0;
		for (int i = 0; i < m.t.numLooks; i++)
			if (m.t.look[i].type == c->type)
				looks[nl++] = &m.t.look[i];
		if (lh < ui.S(30))
			return;
		snprintf(cap, sizeof(cap), nl == 1 ? "%d for this chassis" : "%d for this chassis", nl);
		kit.Caption(x, ly, "LOOK", x + w, cap);
		const int across = nl > 3 ? (nl > 5 ? 5 : nl) : 3;
		const float lw = (w - ui.S(8) * (across - 1)) / across;
		for (int i = 0; i < nl && i < across; i++)
		{
			const Look& l = *looks[i];
			const float bx = x + i * (lw + ui.S(8));
			const bool on = l.index == m.d[D_LOOK], hot = !on && Is(m, HIT_LOOK, l.index);
			const float iw = fminf(ui.S(108), lw * 0.45f);
			kit.Slab(bx, ly + ui.S(20), lw, lh, 8, on ? cmdui::PURPLE_DEEP : (hot ? cmdui::RAISED : cmdui::SURFACE), on ? 110 : (hot ? 240 : 170),
				on ? &cmdui::PURPLE : (hot ? &cmdui::ORANGE_DIM : &cmdui::LINE), 255);
			pics.Draw(ui, l.model, PIC_SIDE, bx + ui.S(8), ly + ui.S(25), iw, lh - ui.S(10), false, false);
			ui.Text(bx + iw + ui.S(16), ly + ui.S(20) + lh / 2, l.name, on ? cmdui::F_BODY_BOLD : cmdui::F_BODY, 19, on ? cmdui::TEXT : cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true, true,
				lw - iw - ui.S(22));
			Note(bx, ly + ui.S(20), lw, lh, HIT_LOOK, l.index);
		}
	}

	// one line of the right column: the name, the value, what the hovered part would change, a bar
	float Stat(float x, float y, float w, const char* name, const char* val, float frac = -1, cmdui::Rgb col = cmdui::GOOD, const char* delta = nullptr, bool good = true, float mark = -1)
	{
		ui.Text(x, y + ui.S(9), name, cmdui::F_BODY, 20, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true);
		float rx = x + w;
		if (delta && delta[0])
		{
			ui.Text(rx, y + ui.S(10), delta, cmdui::F_MONO, 17, good ? cmdui::GOOD : cmdui::BAD, 255, cmdui::AL_RIGHT, 0, true);
			rx -= ui.TextW(delta, cmdui::F_MONO, 17) + ui.S(10);
		}
		ui.Text(rx, y + ui.S(9), val, cmdui::F_MONO, 20, cmdui::TEXT, 255, cmdui::AL_RIGHT, 0, true);
		if (frac < 0)
			return y + ui.S(30);
		kit.SegBar(x, y + ui.S(24), w, ui.S(7), frac, col, cmdui::LINE, 6, 2);
		if (mark >= 0)
			ui.Rect(x + w * fminf(1, mark) - ui.S(1), y + ui.S(20), ui.S(3), ui.S(15), cmdui::ORANGE, 255);
		return y + ui.S(43);
	}

	void Library(const Model& m, float x, float top, float w, float bot)
	{
		kit.Caption(x, top, "LIBRARY", x + w, "click one to load it");
		const float room = bot - top - ui.S(80), rh = fminf(ui.S(34), room / (m.t.numLib > 0 ? m.t.numLib : 1));
		for (int i = 0; i < m.t.numLib; i++)
		{
			const LibRow& l = m.t.lib[i];
			const float y = top + ui.S(24) + i * rh, h = rh - ui.S(3);
			const bool shown = ChassisOf(m.t, l.d) != nullptr && (!(m.t.flags & S_REFIT) || l.d[D_CHASSIS] == m.t.was[D_CHASSIS]);
			const bool on = SameDesign(l.d, m.d), hot = shown && Is(m, HIT_LIB, i);
			kit.Slab(x, y, w, h, 5, on ? cmdui::PURPLE_DEEP : (hot ? cmdui::RAISED : cmdui::SURFACE), on ? 120 : (hot ? 240 : (shown ? 170 : 90)), on ? &cmdui::PURPLE : (hot ? &cmdui::ORANGE : &cmdui::LINE), 255);
			char head[64], tip[80];
			const Verdict v = Judge(m.t, l.d, head, sizeof(head), tip, sizeof(tip));
			ui.Text(x + ui.S(10), y + h / 2, l.name, l.saved ? cmdui::F_BODY_BOLD : cmdui::F_BODY, 19, shown ? cmdui::TEXT : cmdui::FAINT, 255, cmdui::AL_LEFT, 0, true, true, w * 0.55f);
			if (shown && v == V_OK)
			{
				snprintf(tip, sizeof(tip), "\xA2%d", Work(m.t, l.d).cost);
				ui.Text(x + w - ui.S(10), y + h / 2, tip, cmdui::F_MONO, 17, hot ? cmdui::ORANGE : cmdui::MUTED, 255, cmdui::AL_RIGHT, 0, true);
			}
			else
				ui.Text(x + w - ui.S(10), y + h / 2, !ChassisOf(m.t, l.d) ? "not on this map" : (shown ? head : "another chassis"), cmdui::F_BODY, 16, shown ? cmdui::BAD : cmdui::FAINT, 255, cmdui::AL_RIGHT, 0, true);
			if (shown)
				Note(x, y, w, rh, HIT_LIB, i);
		}
		Button(m, x, bot - ui.S(56), w, "BACK", true, HIT_LOAD, "L");
	}

	void Right(const Model& m, float x, float top, float w, float bot)
	{
		const LibRow *lib = InLibrary(m.t, m.d), *kept = Exact(m.t, m.d);
		const Chassis* c = ChassisOf(m.t, m.d);
		if (!c)
			return;
		const bool cmdr = (m.t.flags & S_COMMANDER) != 0, refit = (m.t.flags & S_REFIT) != 0;
		kit.Caption(x, top, "THIS DESIGN", x + w, kept ? "library" : (cmdr ? "not saved" : "yours, not saved"));
		char t[96], tip[96];
		snprintf(t, sizeof(t), lib ? "%s" : "Custom %s", lib ? lib->name : c->name);
		// the seats at the right of the name, a rule under those with a gun
		unsigned armed = 0;
		const int seats = pics.Seats(c->type, armed);
		float sx = x + w;
		for (int i = seats - 1; i >= 0; i--)
		{
			const char k[2] = {(char)('1' + i), 0};
			sx -= ui.S(19);
			kit.Slab(sx, top + ui.S(32), ui.S(17), ui.S(20), 4, cmdui::SURFACE, 230, &cmdui::LINE, 255);
			ui.Text(sx + ui.S(8.5f), top + ui.S(42), k, cmdui::F_MONO, 13, cmdui::MUTED, 255, cmdui::AL_CENTRE, 0, true);
			if (armed >> i & 1)
				ui.Rect(sx + ui.S(3), top + ui.S(54), ui.S(11), fmaxf(2, ui.S(2)), cmdui::ORANGE, 255);
		}
		if (seats)
			ui.Icon("seat", sx - ui.S(24), top + ui.S(33), ui.S(18), cmdui::MUTED), sx -= ui.S(30);
		const float room = sx - x - ui.S(6);
		int px = 28;
		while (px > 20 && ui.TextW(t, cmdui::F_BODY_BOLD, (float)px) > room)
			px--;
		ui.Text(x, top + ui.S(42), t, cmdui::F_BODY_BOLD, px, cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true, true, room);
		const Verdict v = Judge(m.t, m.d, t, sizeof(t), tip, sizeof(tip));
		const bool ok = v == V_OK;
		const cmdui::Rgb vc = ok ? cmdui::GOOD : (v == V_RESEARCH ? cmdui::WARN : cmdui::BAD);
		const float vy = top + ui.S(66), vh = ui.S(ok ? 52 : 80);
		kit.Slab(x, vy, w, vh, 8, vc, 30, &vc, 200);
		ui.Rect(x, vy + ui.S(8), ui.S(3), vh - ui.S(8), vc, 255);
		ui.Icon(ok ? "check" : (v == V_RESEARCH ? "lock" : "alert"), x + ui.S(14), vy + ui.S(14), ui.S(24), vc);
		ui.Text(x + ui.S(48), vy + ui.S(ok ? 26 : 24), t, cmdui::F_BODY_BOLD, 22, vc, 255, cmdui::AL_LEFT, 0, true, true, w - ui.S(54));
		if (!ok)
			ui.Text(x + ui.S(48), vy + ui.S(54), tip, cmdui::F_BODY, 18, cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true, true, w - ui.S(52));
		// the figures, with what the part under the mouse would change
		const Sum s = Work(m.t, m.d);
		uint8_t alt[CELLS];
		const bool has = Hovered(m, alt);
		const Sum a = has ? Work(m.t, alt) : s;
		char d[24];
		auto delta = [&](int from, int to, float div) -> const char* {
			d[0] = 0;
			if (from != to)
				snprintf(d, sizeof(d), div > 1 ? "%+.1f" : "%+.0f", (to - from) / div);
			return d;
		};
		float y = vy + vh + ui.S(18);
		snprintf(t, sizeof(t), "\xA2%d", s.cost);
		y = Stat(x, y, w, "Cost", t, -1, cmdui::GOOD, delta(s.cost, a.cost, 1), a.cost <= s.cost);
		snprintf(t, sizeof(t), "%d s", s.secs);
		y = Stat(x, y, w, "Build time", t, -1, cmdui::GOOD, delta(s.secs, a.secs, 1), a.secs <= s.secs);
		snprintf(t, sizeof(t), "%.1f of %.1f t", s.weight / 2.0f, s.maxWt / 2.0f);
		const float wf = s.maxWt ? (float)s.weight / s.maxWt : 0;
		y = Stat(x, y, w, "Weight", t, wf, wf > 1 ? cmdui::BAD : (wf < 0.85f ? cmdui::GOOD : cmdui::WARN), delta(s.weight, a.weight, 2), a.weight <= s.weight, has && s.maxWt ? (float)a.weight / s.maxWt : -1);
		snprintf(t, sizeof(t), "%d", s.top);
		const float topAll = s.top > 1000 || a.top > 1000 ? 1500.0f : 1000.0f;
		y = Stat(x, y, w, "Top speed", t, s.top / topAll, cmdui::PURPLE, delta(s.top, a.top, 1), a.top >= s.top, has ? a.top / topAll : -1);
		snprintf(t, sizeof(t), "%d", s.hull);
		y = Stat(x, y, w, "Hull", t, s.hull / 3000.0f, cmdui::SIDE1);
		ui.Text(x, y + ui.S(9), "Armour", cmdui::F_BODY, 20, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true);
		y += ui.S(24);
		static const char* const face[3] = {"FRONT", "SIDES", "REAR"};
		for (int i = 0; i < 3; i++)
		{
			const float bx = x + i * (w / 3);
			ui.Rect(bx, y, w / 3 - ui.S(6), ui.S(46), cmdui::SURFACE, 220);
			ui.Text(bx + ui.S(10), y + ui.S(13), face[i], cmdui::F_DISPLAY, 10, cmdui::MUTED, 255, cmdui::AL_LEFT, 1.5f, true, false);
			snprintf(t, sizeof(t), "%d", s.armour[i]);
			const int go = a.armour[i] - s.armour[i];
			ui.Text(bx + ui.S(10), y + ui.S(32), t, cmdui::F_MONO, 20, go > 0 ? cmdui::GOOD : (go < 0 || !s.armour[i] ? cmdui::BAD : cmdui::TEXT), 255, cmdui::AL_LEFT, 0, true);
		}
		y += ui.S(58);
		snprintf(t, sizeof(t), "%.1f / %.1f", s.heat / 10.0f, s.heatOut / 10.0f);
		y = Stat(x, y, w, "Heat in / out", t, s.heat > 0 ? s.heat / fmaxf((float)s.heatOut, (float)s.heat) : 0, s.over < 0 ? cmdui::GOOD : cmdui::WARN, delta(s.heat, a.heat, 10), a.heat <= s.heat);
		if (s.over < 0)
			snprintf(t, sizeof(t), "Never overheats");
		else
			snprintf(t, sizeof(t), "Overheats after %d s of full fire", s.over);
		ui.Text(x, y, t, cmdui::F_BODY, 18, s.over < 0 ? cmdui::GOOD : cmdui::WARN, 255, cmdui::AL_LEFT, 0, true);

		// the buttons
		const float half = (w - ui.S(10)) / 2, by = bot - ui.S(156);
		if (m.mode == M_NAME)
		{
			kit.Slab(x, by - ui.S(8), w, ui.S(158), 8, cmdui::VOIDC, 245, &cmdui::ORANGE, 255);
			ui.Text(x + ui.S(14), by + ui.S(12), "NAME THE DESIGN", cmdui::F_DISPLAY, 12, cmdui::MUTED, 255, cmdui::AL_LEFT, 2, true, false);
			kit.Slab(x + ui.S(12), by + ui.S(28), w - ui.S(24), ui.S(42), 6, cmdui::SURFACE, 255, &cmdui::EDGE, 255);
			const float ex = (float)ui.Text(x + ui.S(24), by + ui.S(49), m.name, cmdui::F_BODY_BOLD, 23, cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true);
			if (fmodf(ui.Now(), 1.0f) < 0.55f)
				ui.Rect((m.name[0] ? ex : x + ui.S(24)) + ui.S(2), by + ui.S(37), ui.S(2), ui.S(24), cmdui::ORANGE, 255);
			Button(m, x + ui.S(12), by + ui.S(86), half - ui.S(12), "SAVE", m.name[0] != 0, HIT_SAVE, "ENTER", cmdui::ST_NORMAL, 42);
			Button(m, x + half + ui.S(10), by + ui.S(86), half - ui.S(12), "BACK", true, HIT_CLOSE, "ESC", cmdui::ST_NORMAL, 42);
			return;
		}
		const bool orders = cmdr || ((m.t.flags & S_ORDERS) && (lib || (m.t.flags & S_CUSTOM)));
		if (refit)
		{
			const int diff = s.cost - Work(m.t, m.t.was).cost;
			const bool same = 0 == memcmp(m.d, m.t.was, CELLS);
			if (diff > 0)
				snprintf(t, sizeof(t), "REFIT  \xA2%d", diff);
			else
				snprintf(t, sizeof(t), same ? "AS IT IS NOW" : "REFIT  FREE");
			Button(m, x, by, w, t, ok && !same, HIT_REFIT, "ENTER", cmdui::ST_HOT, 46, 15);
		}
		else
		{
			snprintf(t, sizeof(t), "%s  \xA2%d", orders ? "ORDER" : "REQUEST", s.cost);
			Button(m, x, by, w, t, ok, HIT_ORDER, "ENTER", cmdui::ST_HOT, 46, 15);
		}
		Button(m, x, by + ui.S(54), half, "LOAD", m.t.numLib > 0, HIT_LOAD, "L", cmdui::ST_NORMAL, 44);
		if (!refit)
			Button(m, x + half + ui.S(10), by + ui.S(54), half, "REFIT", ok, HIT_REFIT, "F", cmdui::ST_NORMAL, 44);
		if (cmdr)
		{
			Button(m, x, by + ui.S(106), half, "SAVE", !kept && (ok || v == V_RESEARCH), HIT_SAVE, "S", cmdui::ST_NORMAL, 44);
			Button(m, x + half + ui.S(10), by + ui.S(106), half, m.deleteAsked ? "SURE?" : "DELETE", kept && kept->saved, HIT_DELETE, "X", cmdui::ST_DANGER, 44);
		}
	}

	void Foot(const Model& m, float x, float y, float W)
	{
		ui.Rect(x + 1, y, W - 2, 1, cmdui::LINE, 255);
		static const char* const keys[4][2] = {{"CLICK", "pick a part"}, {"+ -", "plates"}, {"TAB", "next slot"}, {"ESC", "back to Vehicles"}};
		float kx = x + ui.S(28);
		for (int i = 0; i < 4; i++)
		{
			kx += kit.Keycap(kx, y + ui.S(11), keys[i][0], 26, cmdui::ST_NORMAL, 15) + ui.S(8);
			kx = ui.Text(kx, y + ui.S(24), i == 3 && (m.t.flags & S_REFIT) ? "close" : keys[i][1], cmdui::F_BODY, 20, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true) + ui.S(24);
		}
		char t[128] = "";
		cmdui::Rgb col = cmdui::ORANGE;
		uint8_t alt[CELLS];
		if (Hovered(m, alt) && (m.hover.kind == HIT_PART || m.hover.kind == HIT_ENGINE))
		{
			const Sum a = Work(m.t, m.d), b = Work(m.t, alt);
			const int group = m.hover.kind == HIT_ENGINE ? G_ENGINE : (m.slot == SLOT_ARMOUR ? G_ARMOUR : (m.slot == SLOT_DEFENCE ? G_DEFENCE : G_WEAPON));
			const Part& p = m.t.PartsOf(group)[m.hover.index];
			char what[128] = "";
			snprintf(what, sizeof(what), "%s", PartSays(group, m.hover.index));
			auto add = [&](const char* s) {
				const size_t n = strlen(what);
				snprintf(what + n, sizeof(what) - n, "%s%s", n ? ", " : "", s);
			};
			if (a.weight != b.weight)
				add(b.weight < a.weight ? "lighter" : "heavier");
			if (a.top != b.top)
				add(b.top > a.top ? "faster" : "slower");
			if (a.cost != b.cost)
				add(b.cost < a.cost ? "cheaper" : "dearer");
			if (what[0])
				snprintf(t, sizeof(t), "%s: %s", p.name, what);
		}
		else if (m.said[0])
		{
			snprintf(t, sizeof(t), "%s", m.said);
			col = m.saidGood ? cmdui::GOOD : cmdui::BAD;
		}
		ui.Text(x + W - ui.S(28), y + ui.S(24), t, cmdui::F_BODY_BOLD, 20, col, 255, cmdui::AL_RIGHT, 0, true, true, fmaxf(ui.S(100), x + W - ui.S(40) - kx));
	}

	void Draw(const Model& m)
	{
		numBox = 0;
		const float SW = (float)ui.G().Width(), SH = (float)ui.G().Height(), W = ui.S(1472), H = ui.S(826);
		const float x = floorf((SW - W) / 2), y = floorf(fminf((SH - H) / 2 + ui.S(20), SH - H - ui.S(8)));
		ui.Rect(0, 0, SW, SH, cmdui::VOIDC, cmdui::DIM_A);
		kit.Panel(x, y, W, H, 18);
		Note(x, y, W, H, HIT_WINDOW);
		Head(m, x, y, W, H);
		const float top = y + ui.S(74), bot = y + H - ui.S(48);
		Left(m, x + ui.S(20), top, bot);
		const float rw = ui.S(334), rx = x + W - ui.S(20) - rw, mx = x + ui.S(20 + 262 + 22);
		Middle(m, mx, top, rx - ui.S(22) - mx, bot);
		if (m.mode == M_LOAD)
			Library(m, rx, top, rw, bot);
		else
			Right(m, rx, top, rw, bot);
		Foot(m, x, bot, W);
	}
};

// The scale at which the window (1472 x 826 at 1080 lines) fits the screen.
inline float FitScale(int W, int H, float userScale)
{
	const float s = H / 1080.0f * userScale;
	float k = 1.0f;
	if (1500.0f * s > W)
		k = W / (1500.0f * s);
	if (846.0f * s * k > H)
		k = H / (846.0f * s);
	return userScale * k;
}
} // namespace h9vehdes
