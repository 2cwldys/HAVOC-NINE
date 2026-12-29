// ---- H9 Strategy: the radar, the world markers and the team chat, with no engine --------------------------------------------------
// Everything of the Strategy screen (docs\STRATEGY.txt 15.2 to 15.4) that can be worked out without a game: what the server's feed says
// (the message H9StRadar, read into a Model), where a thing of the world stands on the radar (turned with the view or north up, the range,
// clipped to the rim), how long a spotted enemy stays and how it fades, how large and how bright a world marker is at a distance, which
// chat line goes to the team chat window and in what colour its name is drawn, and the key a typed character is. h9_strategy_draw.h draws
// with it; h9_strategy_hud.cpp and h9_teamchat.cpp are the engine's part. tests\strategy_test.cpp checks all of it and draws the previews.
//
// THE FEED: the message H9StRadar, which st_radar.amxx registers (a plugin-registered message, size -1) and sends to a game that says
// _h9st 1 in its userinfo. Byte 0 is the op; coordinates are whole units in a short (the bigworld's +-32767), never WRITE_COORD.
//
//   1 HELLO     byte version (1), byte flags (1 Strategy is on, 2 the radar is allowed, 4 the markers are allowed), byte the player's side
//               (0 none, 1 MSR, 2 Insurgents), byte seconds a spotted enemy is held (st_spot_hold). Clears what was held. Flags 0: the mode is
//               off and everything of this file is inert (the client draws nothing and changes nothing).
//             Version 2 (only where more than two sides play, and only to a game that says _h9st 124) has the same HELLO with side 0-4,
//             and after it, until the next HELLO, these forms (every other op as above, with sides up to 4):
//               3 ZSTATE  byte zone, byte owner | taker << 3 | 64 defended, byte base, byte progress, byte defenders alive
//               5 NSTATE  byte node, byte owner | state << 3
//               6 BUILD   the side and flags byte is side | flags << 3
//               7 UNITS   byte player, byte kind | age << 4, byte side (0 none, 1-4), char dx, char dy, byte yaw
//   2 ZONES     byte n, n x { byte zone (1-32), byte letter, short x, short y, short z, short radius }        the map's zones, on join
//   3 ZSTATE    byte n, n x { byte zone, byte owner | taker << 2 | base << 4 | 64 defended, byte progress (0-100; 255 not known),
//                             byte defenders alive }                                                       on join and on each change
//   4 NODES     byte n, n x { byte node (1-32), short x, short y, short z, byte zone, byte home }           the map's nodes, on join
//   5 NSTATE    byte n, n x { byte node, byte owner | state << 2 }  state 0 standing (or free), 1 a frame being built, 2 cut off
//   6 BUILD     byte n, n x { short handle, byte kind, byte side | flags << 2, short x, short y }   flags: 1 standing (0: gone, drop it),
//               2 a frame, 4 an enemy building this side has seen. On join and on each change; the side's own and the enemy's known ones.
//   7 UNITS     byte parts (1 the first part of a new set, 2 the last), short anchor x, short anchor y, byte n,
//               n x { byte player (1-128; 0 not a player), byte kind | side << 3 | age << 4, char dx / 64, char dy / 64, byte yaw / 1.40625 }
//               the side's own players, vehicles and truck, the enemies it has spotted and, to a game that says _h9st 12, the mutants and
//               the AI soldiers not of its side, round the anchor (the player's place when it was sent), at st_radar_rate. kind: UNIT_*. age: whole seconds since a spotted one was last seen (0-15). A set takes the place
//               of the last one when its last part comes; a lost part leaves the last set up.
//   8 MARKS     byte n, n x { byte id, byte kind (MARK_*), short x, short y, short z }   the commander's marks and the player's own order
//               (a kind this client does not know is read as a move mark)
//   9 NAMES     byte n (2), n x { byte len, name bytes, byte len, tag bytes }  what side 1 and 2 are called (tsm_teamN_name_h9, tsm_teamN_tag_h9);
//               n 3 or 4 where more sides play
//  15 LOOK      byte side (1-4), byte sides in play (2-4), byte flags (1 a colour is given), byte red, byte green, byte blue,
//               byte len, model bytes, byte len, emblem bytes, byte len, picture bytes   how a side looks on the team select window: its
//               soldiers' model (a folder of models/player), its emblem (gfx/vgui/h9_sides/emblem_<name>.tga) and its own soldier picture
//               (gfx/vgui/h9_sides/<name>.tga), "" for none. One a side, after HELLO and NAMES and on a change; only to a game that says
//               _h9st 123.
//
// The client is untrusted with nothing: counts, indexes and sizes are its own limits whatever a message says, and a message that ends early
// is read as far as it goes.
//
// No engine here.
#pragma once

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "h9_cmdui.h" // cmdui::SideCols: the colours a server gives its sides
#include "h9_arphud_layout.h" // the OOC frame and its wrapping, which the team chat window shares (h9hud::OocWrap)

namespace h9st
{
// ---- the feed ---------------------------------------------------------------------------------------------------------------------

const int VERSION = 1;
const int VERSION4 = 2; // the form a server with three or four sides sends to a game that says _h9st 124
enum
{
	OP_HELLO = 1,
	OP_ZONES,
	OP_ZSTATE,
	OP_NODES,
	OP_NSTATE,
	OP_BUILD,
	OP_UNITS,
	OP_MARKS,
	OP_NAMES,
	OP_MAST, // short: how far a Radar Mast sees, units (0 none)
	OP_LOOK = 15,
	OP_COND = 14, // byte n, n x { short handle, byte percent built or of its health, byte state COND_* }: the side's own (11 to 13: h9_supply_calc.h)
};
enum
{
	FLAG_ON = 1,
	FLAG_RADAR = 2,
	FLAG_MARKERS = 4,
	FLAG_QUIETCHAT = 8, // the host wants no ping for chat (st_chat_sound 0)
	FLAG_NOSTAR = 16,   // the host wants no star over the commander (st_cmd_star 0)
};
enum
{
	COND_FRAME = 0,
	COND_DONE,
	COND_RAZING,
	COND_WRECK
};
// Players by their number, 1 to 128.
struct PlayerSet
{
	unsigned b[4];
	bool Add(int p) { return p >= 1 && p <= 128 && ((b[(p - 1) >> 5] |= 1u << ((p - 1) & 31)) != 0); }
	bool Has(int p) const { return p >= 1 && p <= 128 && (b[(p - 1) >> 5] >> ((p - 1) & 31) & 1u) != 0; }
	bool Any() const { return (b[0] | b[1] | b[2] | b[3]) != 0; }
};
const int UNIT_TYPE = 200; // a vehicle's player byte: this and its type (st_api.inc ST_VEH_*); 0 from an older server
enum
{
	UNIT_MATE = 0,  // a player of the side
	UNIT_ENEMY,     // a spotted enemy player
	UNIT_VEHICLE,   // a vehicle (M3)
	UNIT_TRUCK,     // a command truck
	UNIT_COMMANDER, // the side's commander
	UNIT_AI,        // an AI soldier of the side (M5)
	UNIT_MUTANT,    // a mutant one of the side or its Radar Mast sees (sent to a game whose _h9st is 12)
	UNIT_FOEAI,     // an AI soldier of another side, or a zone's own of none (player 255 on the wire, side 0 here); the same
};
// Whether a unit is not of the player's side: seen, held for the host's while and faded out by its age.
inline bool UnitSpotted(int kind)
{
	return kind == UNIT_ENEMY || kind == UNIT_MUTANT || kind == UNIT_FOEAI;
}
enum
{
	MARK_ATTACK = 1, // the commander's attack mark
	MARK_MOVE,       // a move or rally mark
	MARK_DEFEND,     // defend here
	MARK_ORDER,      // the player's own order
	MARK_RALLY,      // the commander's rally point (M2; an older client reads it as a move mark)
	MARK_SQUAD_ATTACK, // his squad leader's order (H9StNote op 23, never in MARKS): the squad's colour
	MARK_SQUAD_DEFEND,
	MARK_SQUAD_MOVE,
};
inline bool MarkOfSquad(int kind) { return kind >= MARK_SQUAD_ATTACK && kind <= MARK_SQUAD_MOVE; }
enum
{
	NODE_STANDING = 0,
	NODE_FRAME,
	NODE_CUTOFF,
};
enum
{
	BLD_STANDING = 1,
	BLD_FRAME = 2,
	BLD_SEEN = 4,
};

const int MAX_ZONES = 32;
const int MAX_NODES = 32;
const int MAX_BUILDINGS = 256;
const int MAX_UNITS = 256;
const int MAX_MARKS = 16;
const int MAX_MSG = 192;           // bytes a message may have
const float UNIT_LIFE = 2.5f;      // seconds a set of units is drawn with no new one (it comes twice a second)
const float UNIT_FADE = 1.0f;      // and the last second of that fades
const float UNIT_STEP = 64.0f;     // units in one step of a unit's dx and dy
const float YAW_STEP = 360.0f / 256.0f;

struct Reader
{
	const unsigned char* p;
	int size, at;
	bool bad;
	Reader(const void* data, int n) : p((const unsigned char*)data), size(n > 0 ? n : 0), at(0), bad(false) {}
	int Byte()
	{
		if (at + 1 > size)
		{
			bad = true;
			return 0;
		}
		return p[at++];
	}
	int Char()
	{
		const int v = Byte();
		return v > 127 ? v - 256 : v;
	}
	int Short()
	{
		if (at + 2 > size)
		{
			bad = true;
			at = size;
			return 0;
		}
		const int v = p[at] | (p[at + 1] << 8);
		at += 2;
		return v > 32767 ? v - 65536 : v;
	}
};

struct Zone
{
	bool have;
	char letter;
	float x, y, z, radius;
	int owner, taker, base; // 0 nobody, 1 or 2
	bool defended;
	int defenders;
	int progress; // 0-100, -1 not known
};

struct Node
{
	bool have;
	float x, y, z;
	int zone, home;
	int owner; // whose refinery stands on it: 0 none
	int state; // NODE_*
};

struct Building
{
	int handle, kind, side, flags;
	float x, y;
	int told;           // OP_COND came for it: percent and state are known
	int percent, state; // COND_*
};

struct Unit
{
	int player, kind, side, age;
	float x, y, yaw;
	int type; // a vehicle's ST_VEH_*, 0 not known
};

struct Mark
{
	int id, kind;
	float x, y, z;
};

// How a side looks (LOOK).
struct SideLook
{
	bool have, colour;
	unsigned char rgb[3];
	char model[32], emblem[24], picture[32]; // file names: letters, digits, _ and - only, else ""
};

const int MAX_SIDES = 4;

struct Model
{
	bool on;       // the server said the mode is Strategy (HELLO flag 1)
	int flags;     // HELLO's
	int side;      // the player's own
	int hold;      // seconds a spotted enemy is held
	bool v4;       // the last HELLO was version 2: the forms with room for four sides
	int keyZone;   // the zone that counts more in a match by tickets (H9StNote SIDES says it), by handle; 0 none
	int mast;      // how far a Radar Mast sees, units; 0 not told
	Zone zones[MAX_ZONES + 1]; // by handle, 1 up
	Node nodes[MAX_NODES + 1];
	Building buildings[MAX_BUILDINGS];
	int nBuildings;
	Unit units[MAX_UNITS];
	int nUnits;
	float unitsAt; // client time the set came
	Unit next[MAX_UNITS]; // the set coming in parts
	int nNext;
	bool building; // a set has begun and not ended
	Mark marks[MAX_MARKS];
	int nMarks;
	char sideName[MAX_SIDES + 1][32]; // what the sides are called (NAMES), "" until told
	char sideTag[MAX_SIDES + 1][8];   // and their short forms
	SideLook look[MAX_SIDES + 1];
	int sides; // how many play: 2 until LOOK says more
	PlayerSet squad; // the others of his squad: put in by who draws it (PutSquad), the feed says nothing of it
	int msgs, bad; // read whole, and refused or cut short
};

inline void Clear(Model& m)
{
	memset(&m, 0, sizeof(m));
	m.hold = 5;
	m.sides = 2;
}

// A side's name as the server's cvars have it (tsm_team1_name_h9...): "Side 1", "Side 2"... until told, "" for no side.
inline const char* SideName(const Model& m, int side)
{
	static const char* const fallback[MAX_SIDES + 1] = {"", "Side 1", "Side 2", "Side 3", "Side 4"};
	return side >= 1 && side <= MAX_SIDES ? (m.sideName[side][0] ? m.sideName[side] : fallback[side]) : "";
}
// and its short tag, the name when there is none
inline const char* SideTag(const Model& m, int side)
{
	return side >= 1 && side <= MAX_SIDES && m.sideTag[side][0] ? m.sideTag[side] : SideName(m, side);
}

inline bool Radar(const Model& m) { return m.on && (m.flags & FLAG_RADAR) != 0; }
inline bool Markers(const Model& m) { return m.on && (m.flags & FLAG_MARKERS) != 0; }

inline Building* FindBuilding(Model& m, int handle)
{
	for (int i = 0; i < m.nBuildings; i++)
		if (m.buildings[i].handle == handle)
			return &m.buildings[i];
	return nullptr;
}

// Reads one H9StRadar message into the model. now: the client's time. False when it was not one this client reads (a later version's
// HELLO, an unknown op) or ended early; what was read before the end is kept.
inline bool Apply(Model& m, const void* data, int size, float now)
{
	if (size <= 0 || size > MAX_MSG)
	{
		m.bad++;
		return false;
	}
	Reader r(data, size);
	const int op = r.Byte();
	if (op != OP_HELLO && !m.on)
	{
		m.bad++;
		return false; // nothing of the feed before the server says the mode is on
	}
	switch (op)
	{
	case OP_HELLO:
	{
		const int version = r.Byte();
		const int flags = r.Byte();
		const int side = r.Byte();
		const int hold = r.Byte();
		if (r.bad || (version != VERSION && version != VERSION4))
		{
			Clear(m); // a version this client does not read: it draws nothing
			m.bad++;
			return false;
		}
		const int msgs = m.msgs, bad = m.bad;
		Clear(m);
		m.msgs = msgs;
		m.bad = bad;
		m.flags = flags & 31;
		m.on = (flags & FLAG_ON) != 0;
		m.v4 = version == VERSION4;
		m.side = side <= (m.v4 ? MAX_SIDES : 2) ? side : 0;
		m.hold = hold > 0 && hold <= 60 ? hold : 5;
		break;
	}
	case OP_ZONES:
	{
		const int n = r.Byte();
		for (int i = 0; i < n && !r.bad; i++)
		{
			const int zone = r.Byte(), letter = r.Byte(), x = r.Short(), y = r.Short(), z = r.Short(), radius = r.Short();
			if (r.bad || zone < 1 || zone > MAX_ZONES)
				continue;
			Zone& Z = m.zones[zone];
			Z.have = true;
			Z.letter = (letter >= 'A' && letter <= 'Z') || (letter >= '0' && letter <= '9') ? (char)letter : '?';
			Z.x = (float)x;
			Z.y = (float)y;
			Z.z = (float)z;
			Z.radius = (float)(radius > 16 ? radius : 16);
		}
		break;
	}
	case OP_ZSTATE:
	{
		const int n = r.Byte();
		for (int i = 0; i < n && !r.bad; i++)
		{
			const int zone = r.Byte(), bits = r.Byte(), baseByte = m.v4 ? r.Byte() : 0, progress = r.Byte(), defenders = r.Byte();
			if (r.bad || zone < 1 || zone > MAX_ZONES)
				continue;
			Zone& Z = m.zones[zone];
			const int most = m.v4 ? MAX_SIDES : 2;
			const int owner = m.v4 ? bits & 7 : bits & 3, taker = m.v4 ? (bits >> 3) & 7 : (bits >> 2) & 3, base = m.v4 ? baseByte : (bits >> 4) & 3;
			Z.owner = owner <= most ? owner : 0;
			Z.taker = taker <= most ? taker : 0;
			Z.base = base <= most ? base : 0;
			Z.defended = (bits & 64) != 0;
			Z.defenders = Z.defended ? defenders : 0;
			Z.progress = progress <= 100 ? progress : -1;
		}
		break;
	}
	case OP_NODES:
	{
		const int n = r.Byte();
		for (int i = 0; i < n && !r.bad; i++)
		{
			const int node = r.Byte(), x = r.Short(), y = r.Short(), z = r.Short(), zone = r.Byte(), home = r.Byte();
			if (r.bad || node < 1 || node > MAX_NODES)
				continue;
			Node& N = m.nodes[node];
			N.have = true;
			N.x = (float)x;
			N.y = (float)y;
			N.z = (float)z;
			N.zone = zone <= MAX_ZONES ? zone : 0;
			N.home = home <= (m.v4 ? MAX_SIDES : 2) ? home : 0;
		}
		break;
	}
	case OP_NSTATE:
	{
		const int n = r.Byte();
		for (int i = 0; i < n && !r.bad; i++)
		{
			const int node = r.Byte(), bits = r.Byte();
			if (r.bad || node < 1 || node > MAX_NODES)
				continue;
			Node& N = m.nodes[node];
			const int owner = m.v4 ? bits & 7 : bits & 3, state = m.v4 ? (bits >> 3) & 3 : (bits >> 2) & 3;
			N.owner = owner <= (m.v4 ? MAX_SIDES : 2) ? owner : 0;
			N.state = state <= NODE_CUTOFF ? state : NODE_STANDING;
		}
		break;
	}
	case OP_BUILD:
	{
		const int n = r.Byte();
		for (int i = 0; i < n && !r.bad; i++)
		{
			const int handle = r.Short(), kind = r.Byte(), bits = r.Byte(), x = r.Short(), y = r.Short();
			if (r.bad)
				break;
			const int flags = m.v4 ? bits >> 3 : bits >> 2, side = m.v4 ? bits & 7 : bits & 3;
			Building* b = FindBuilding(m, handle);
			if (!(flags & BLD_STANDING))
			{
				if (b)
					*b = m.buildings[--m.nBuildings]; // gone: the last takes its place
				continue;
			}
			if (!b)
			{
				if (m.nBuildings >= MAX_BUILDINGS)
					continue;
				b = &m.buildings[m.nBuildings++];
				b->told = b->percent = b->state = 0;
			}
			b->handle = handle;
			b->kind = kind;
			b->side = side <= (m.v4 ? MAX_SIDES : 2) ? side : 0;
			b->flags = flags;
			b->x = (float)x;
			b->y = (float)y;
		}
		break;
	}
	case OP_UNITS:
	{
		const int parts = r.Byte();
		const int ax = r.Short(), ay = r.Short();
		const int n = r.Byte();
		if (r.bad)
			break;
		if (parts & 1)
		{
			m.nNext = 0;
			m.building = true;
		}
		if (!m.building)
		{
			m.bad++;
			return false; // a part of a set whose first part was lost
		}
		for (int i = 0; i < n; i++)
		{
			const int player = r.Byte(), bits = r.Byte(), side = m.v4 ? r.Byte() : ((bits & 8) ? 2 : 1), dx = r.Char(), dy = r.Char(), yaw = r.Byte();
			if (r.bad)
				break;
			if (m.nNext >= MAX_UNITS)
				continue;
			Unit& u = m.next[m.nNext++];
			u.player = player;
			u.kind = bits & 7;
			u.side = side <= MAX_SIDES ? side : 0;
			if (u.kind == UNIT_MUTANT || (u.kind == UNIT_FOEAI && player == 255))
				u.side = 0;
			if (u.kind == UNIT_MUTANT || u.kind == UNIT_FOEAI)
				u.player = 0;
			u.age = (bits >> 4) & 15;
			u.x = ax + dx * UNIT_STEP;
			u.y = ay + dy * UNIT_STEP;
			u.yaw = yaw * YAW_STEP;
			u.type = 0;
			if (u.kind == UNIT_VEHICLE && player > UNIT_TYPE)
				u.type = player - UNIT_TYPE, u.player = 0;
		}
		if ((parts & 2) && !r.bad)
		{
			memcpy(m.units, m.next, sizeof(Unit) * m.nNext);
			m.nUnits = m.nNext;
			m.unitsAt = now;
			m.building = false;
		}
		break;
	}
	case OP_COND:
	{
		const int n = r.Byte();
		for (int i = 0; i < n && !r.bad; i++)
		{
			const int handle = r.Short(), percent = r.Byte(), state = r.Byte();
			Building* b = r.bad ? nullptr : FindBuilding(m, handle);
			if (b)
				b->told = 1, b->percent = percent > 100 ? 100 : percent, b->state = state;
		}
		break;
	}
	case OP_MARKS:
	{
		const int n = r.Byte();
		m.nMarks = 0;
		for (int i = 0; i < n && !r.bad; i++)
		{
			const int id = r.Byte(), kind = r.Byte(), x = r.Short(), y = r.Short(), z = r.Short();
			if (r.bad || m.nMarks >= MAX_MARKS)
				break;
			Mark& k = m.marks[m.nMarks++];
			k.id = id;
			k.kind = kind >= MARK_ATTACK && kind <= MARK_RALLY ? kind : MARK_MOVE;
			k.x = (float)x;
			k.y = (float)y;
			k.z = (float)z;
		}
		break;
	}
	case OP_NAMES:
	{
		const int n = r.Byte();
		for (int s = 1; s <= n && s <= MAX_SIDES && !r.bad; s++)
		{
			char* const out[2] = {m.sideName[s], m.sideTag[s]};
			const int cap[2] = {(int)sizeof(m.sideName[s]), (int)sizeof(m.sideTag[s])};
			for (int f = 0; f < 2 && !r.bad; f++)
			{
				const int len = r.Byte();
				int put = 0;
				for (int i = 0; i < len && !r.bad; i++)
				{
					const int c = r.Byte();
					if (put < cap[f] - 1 && c >= 32 && c < 127)
						out[f][put++] = (char)c; // text only: a control byte is dropped
				}
				out[f][put] = 0;
			}
		}
		break;
	}
	case OP_LOOK:
	{
		const int side = r.Byte(), sides = r.Byte(), flags = r.Byte();
		SideLook k = {};
		for (unsigned char& c : k.rgb)
			c = (unsigned char)r.Byte();
		char* const out[3] = {k.model, k.emblem, k.picture};
		const int cap[3] = {(int)sizeof(k.model), (int)sizeof(k.emblem), (int)sizeof(k.picture)};
		for (int f = 0; f < 3 && !r.bad; f++)
		{
			const int len = r.Byte();
			bool good = len < cap[f];
			for (int i = 0; i < len && !r.bad; i++)
			{
				const int c = r.Byte();
				good = good && ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-');
				if (good)
					out[f][i] = (char)c;
			}
			if (!good)
				memset(out[f], 0, cap[f]); // it names a file: a name that is not a plain one is none
		}
		if (r.bad || side < 1 || side > MAX_SIDES)
			break;
		k.have = true;
		k.colour = (flags & 1) != 0;
		m.look[side] = k;
		m.sides = sides >= 2 && sides <= MAX_SIDES ? sides : 2;
		break;
	}
	case OP_MAST:
	{
		const int reach = r.Short();
		if (!r.bad)
			m.mast = reach > 0 ? reach : 0;
		break;
	}
	default:
		m.bad++;
		return false;
	}
	if (r.bad)
	{
		m.bad++;
		return false;
	}
	m.msgs++;
	return true;
}

// ---- the radar --------------------------------------------------------------------------------------------------------------------

const int RADAR_SIZE_DEFAULT = 22, RADAR_SIZE_MIN = 12, RADAR_SIZE_MAX = 40;         // cl_h9_st_radar_size: its diameter in percent of the screen's height
const int RANGE_DEFAULT = 4000, RANGE_MIN = 1000, RANGE_MAX = 8000; // cl_h9_st_radar_range: units from the middle to the rim
const int ZOOMS[3] = {2000, 4000, 8000};                            // h9_st_radar_zoom steps through these
const int EDGE_MARGIN = 10;  // pixels between the radar and the screen's top and right
const int FEED_GAP = 12;     // pixels between the kill feed's right end and the radar

inline int ClampI(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float ClampF(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline int RoundI(float f) { return (int)floorf(f + 0.5f); }

inline int SizePercent(float cvar) { return cvar <= 0 ? RADAR_SIZE_DEFAULT : ClampI(RoundI(cvar), RADAR_SIZE_MIN, RADAR_SIZE_MAX); }
inline int Range(float cvar) { return cvar <= 0 ? RANGE_DEFAULT : ClampI(RoundI(cvar), RANGE_MIN, RANGE_MAX); }

// The next step of the zoom key from the range now: the next larger of ZOOMS, round to the smallest.
inline int NextZoom(int range)
{
	for (int i = 0; i < 3; i++)
		if (ZOOMS[i] > range)
			return ZOOMS[i];
	return ZOOMS[0];
}

// Where the radar stands: a disc at the top right of the screen.
struct RadarBox
{
	int cx, cy, radius; // pixels
};

inline RadarBox PlaceRadar(int screenW, int screenH, int sizePercent)
{
	RadarBox b;
	const int d = ClampI(screenH * ClampI(sizePercent, RADAR_SIZE_MIN, RADAR_SIZE_MAX) / 100, 80, screenW / 2);
	b.radius = d / 2;
	b.cx = screenW - EDGE_MARGIN - b.radius;
	b.cy = EDGE_MARGIN + b.radius;
	return b;
}

// The x the kill feed's lines end at: left of the radar while it is drawn, else the screen's edge.
inline int FeedRight(int screenW, bool radarShown, const RadarBox& b)
{
	return radarShown ? b.cx - b.radius - FEED_GAP : screenW;
}

// The view the radar is drawn for: the player's place and yaw (degrees, the engine's: 0 along +x, 90 along +y), the range, turned or not.
struct View
{
	float ox, oy, yaw;
	float range;
	bool rotate;
	bool minimap = false; // the commander's minimap (h9_commander_draw.h): the map's middle, not the player, is in the middle
};

// A point of the world on the radar, in pixels; true while it lies within the range. Turned with the view, the way the player looks is up;
// north up, +y is up. Screen y grows downward.
inline bool ToRadar(const View& v, const RadarBox& b, float wx, float wy, float& px, float& py)
{
	const float dx = wx - v.ox, dy = wy - v.oy;
	float right, ahead;
	if (v.rotate)
	{
		const float a = v.yaw * 3.14159265f / 180.0f, c = cosf(a), s = sinf(a);
		ahead = dx * c + dy * s;
		right = dx * s - dy * c;
	}
	else
	{
		ahead = dy;
		right = dx;
	}
	const float k = b.radius / (v.range > 1.0f ? v.range : 1.0f);
	px = b.cx + right * k;
	py = b.cy - ahead * k;
	return dx * dx + dy * dy <= v.range * v.range;
}

// The inverse of ToRadar: the world's point under a pixel of the radar (the overview's texture is laid from it, docs\STRATEGY.txt 15.9).
inline void FromRadar(const View& v, const RadarBox& b, float px, float py, float& wx, float& wy)
{
	const float k = (v.range > 1.0f ? v.range : 1.0f) / (b.radius > 0 ? b.radius : 1);
	const float right = (px - b.cx) * k, ahead = (b.cy - py) * k;
	if (v.rotate)
	{
		const float a = v.yaw * 3.14159265f / 180.0f, c = cosf(a), s = sinf(a);
		wx = v.ox + ahead * c + right * s;
		wy = v.oy + ahead * s - right * c;
	}
	else
	{
		wx = v.ox + right;
		wy = v.oy + ahead;
	}
}

// The overview of a map (gfx/overviews/<map>.spr and .txt, tools\radar_maker): a square of 2 * edge units round (cx, cy), north
// up; (cx, cy) is the world's origin unless the .txt has a centre line (item 230). Its texture coordinates of a world point.
struct Overview
{
	bool have = false;
	float edge = 0.0f;
	float cx = 0.0f, cy = 0.0f;
};
inline void OverviewUV(const Overview& o, float wx, float wy, float& u, float& v)
{
	const float e = o.edge > 1.0f ? o.edge : 1.0f;
	u = (wx - o.cx + e) / (2.0f * e);
	v = (o.cy + e - wy) / (2.0f * e);
}
// "edge <units>" from the .txt beside the sprite; comment lines (//) and anything else are passed over. 0 when there is none.
inline float OverviewEdge(const char* text)
{
	for (const char* p = text; p && *p;)
	{
		while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
			p++;
		if (0 == strncmp(p, "edge", 4) && (p[4] == ' ' || p[4] == '\t'))
		{
			const float e = (float)atof(p + 5);
			return e >= 256.0f && e <= 131072.0f ? e : 0.0f;
		}
		while (*p && *p != '\n')
			p++;
	}
	return 0.0f;
}
// "centre <x> <y>" (or "center") from the same text: the square's middle (item 230). False, and 0 0, when there is none: the world's origin.
inline bool OverviewCentre(const char* text, float& cx, float& cy)
{
	cx = cy = 0.0f;
	for (const char* p = text; p && *p;)
	{
		while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
			p++;
		if ((0 == strncmp(p, "centre", 6) || 0 == strncmp(p, "center", 6)) && (p[6] == ' ' || p[6] == '\t'))
		{
			char* end = nullptr;
			const float x = strtof(p + 7, &end);
			const float y = end ? strtof(end, nullptr) : 0.0f;
			if (x > -131072.0f && x < 131072.0f && y > -131072.0f && y < 131072.0f)
			{
				cx = x;
				cy = y;
				return true;
			}
			return false;
		}
		while (*p && *p != '\n')
			p++;
	}
	return false;
}

// The map's view (the Strategy window's map tab): north up, round the overview's middle out to its edge; without an overview round the
// zones' middle out to the farthest zone, node or building and a margin.
inline View MapView(const Model& m, const Overview& o)
{
	View v;
	v.yaw = 90.0f;
	v.rotate = false;
	v.minimap = true;
	if (o.have)
	{
		v.ox = o.cx;
		v.oy = o.cy;
		v.range = o.edge;
		return v;
	}
	float sx = 0.0f, sy = 0.0f;
	int n = 0;
	for (int i = 1; i <= MAX_ZONES; i++)
		if (m.zones[i].have)
		{
			sx += m.zones[i].x;
			sy += m.zones[i].y;
			n++;
		}
	v.ox = n ? sx / n : 0.0f;
	v.oy = n ? sy / n : 0.0f;
	float far2 = 0.0f;
	auto take = [&](float x, float y) {
		const float dx = x - v.ox, dy = y - v.oy, d = dx * dx + dy * dy;
		if (d > far2)
			far2 = d;
	};
	for (int i = 1; i <= MAX_ZONES; i++)
		if (m.zones[i].have)
			take(m.zones[i].x + m.zones[i].radius, m.zones[i].y);
	for (int i = 1; i <= MAX_NODES; i++)
		if (m.nodes[i].have)
			take(m.nodes[i].x, m.nodes[i].y);
	for (int i = 0; i < m.nBuildings; i++)
		take(m.buildings[i].x, m.buildings[i].y);
	v.range = far2 > 0.0f ? sqrtf(far2) * 1.08f + 1500.0f : 16000.0f;
	return v;
}

// The disc the map is drawn in inside a box of the screen (the Strategy window's map tab): as large as the box's shorter side allows, less a
// margin, in its middle. The drawing (h9_strategy_hud.cpp H9Strategy_DrawMap) and a click on it (MapPoint) use this one.
inline RadarBox MapDisc(int x, int y, int w, int h)
{
	RadarBox b;
	b.radius = (w < h ? w : h) / 2 - 6;
	if (b.radius < 1)
		b.radius = 1;
	b.cx = x + w / 2;
	b.cy = y + h / 2;
	return b;
}

// The world's point under a pixel of a map disc (the overview's transform, north up): false when the pixel is outside the disc. The inverse
// of ToRadar for the map's view (docs\STRATEGY.txt 15.6: a click on the map places a mark or pings there).
inline bool MapPoint(const View& v, const RadarBox& b, float px, float py, float& wx, float& wy)
{
	const float dx = px - b.cx, dy = py - b.cy;
	if (dx * dx + dy * dy > (float)b.radius * b.radius)
		return false;
	FromRadar(v, b, px, py, wx, wy);
	return true;
}

// A point outside the rim brought onto it, `inset` pixels inside (an objective or a mark is shown at the edge, in its direction). True when
// it was moved.
inline bool ClipToRim(const RadarBox& b, float inset, float& px, float& py)
{
	const float dx = px - b.cx, dy = py - b.cy, d = sqrtf(dx * dx + dy * dy), most = b.radius - inset;
	if (d <= most || d <= 0.0f)
		return false;
	px = b.cx + dx * most / d;
	py = b.cy + dy * most / d;
	return true;
}

// The angle (degrees, clockwise from up on the screen) a thing facing `yaw` points at on the radar.
inline float ScreenHeading(const View& v, float yaw)
{
	float a = v.rotate ? v.yaw - yaw : 90.0f - yaw;
	while (a < 0.0f)
		a += 360.0f;
	while (a >= 360.0f)
		a -= 360.0f;
	return a;
}

// Where north is on the rim: the angle clockwise from up.
inline float NorthAngle(const View& v)
{
	return v.rotate ? ScreenHeading(v, 90.0f) : 0.0f;
}

// ---- spotting -----------------------------------------------------------------------------------------------------------------------
// The server holds a spotted enemy for `hold` seconds after the last teammate lost sight of him (st_spot_hold, 5) and sends his age; the
// client draws him full until the last second of the hold and fades him over it. The same rule, server side, is SpotHeld.

// Whether an enemy last seen at `seen` (-1 never) is still held at `now`.
inline bool SpotHeld(float seen, float now, float hold)
{
	return seen >= 0.0f && now >= seen && now - seen <= hold;
}

// The alpha (0-1) of an enemy `age` seconds after he was last seen, held `hold` seconds.
inline float SpotAlpha(float age, float hold)
{
	if (age < 0.0f || age > hold)
		return 0.0f;
	const float fadeFrom = hold - 1.0f > 0.0f ? hold - 1.0f : 0.0f;
	if (age <= fadeFrom)
		return 1.0f;
	return ClampF((hold - age) / (hold - fadeFrom), 0.0f, 1.0f);
}

// The alpha of a whole set of units `since` seconds after it came: full, then gone over UNIT_FADE once it is older than UNIT_LIFE less that.
inline float SetAlpha(float since)
{
	if (since < 0.0f)
		return 1.0f;
	if (since >= UNIT_LIFE)
		return 0.0f;
	return ClampF((UNIT_LIFE - since) / UNIT_FADE, 0.0f, 1.0f);
}

// The alpha a unit is drawn with: its set's, and for a spotted one (UnitSpotted) its age's too (the age grows between sets by the set's own age).
inline float UnitAlpha(const Unit& u, float since, int hold)
{
	float a = SetAlpha(since);
	if (UnitSpotted(u.kind))
		a *= SpotAlpha(u.age + (since > 0.0f ? since : 0.0f), (float)hold);
	return a;
}

// ---- the world markers --------------------------------------------------------------------------------------------------------------
// An icon over each zone and node: its size on the screen held between a least and a most whatever the distance, full to FADE_FROM units
// and gone at FADE_TO (15.2).

const float FADE_FROM = 12000.0f;
const float FADE_TO = 16000.0f;
const float NEAR_DIST = 1500.0f;   // nearer than this an icon has its largest size
const float FAR_DIST = 7000.0f;    // farther, its least
const float ZONE_ICON = 0.050f;    // a zone's icon, its largest and least side in parts of the screen's height
const float ZONE_ICON_MIN = 0.026f;
const float NODE_SHARE = 0.7f;     // a node's icon against a zone's
const float ZONE_LIFT = 200.0f;    // units above the zone's centre the icon stands
const float NODE_LIFT = 96.0f;

inline float MarkerAlpha(float dist)
{
	if (dist <= FADE_FROM)
		return 1.0f;
	if (dist >= FADE_TO)
		return 0.0f;
	return (FADE_TO - dist) / (FADE_TO - FADE_FROM);
}

// An icon's side in pixels at `dist` units: largest near, least far, straight between.
inline int MarkerPixels(float dist, int screenH, bool node)
{
	const float t = ClampF((dist - NEAR_DIST) / (FAR_DIST - NEAR_DIST), 0.0f, 1.0f);
	float side = (ZONE_ICON + (ZONE_ICON_MIN - ZONE_ICON) * t) * screenH;
	if (node)
		side *= NODE_SHARE;
	return ClampI(RoundI(side), 8, screenH / 6);
}

// cl_h9_st_markers: 0 off, 1 the glow and the icons, 2 the icons alone.
inline bool MarkerIcons(float cvar) { return cvar >= 0.5f; }
inline bool MarkerGlow(float cvar) { return cvar >= 0.5f && cvar < 1.5f; }

// The frames of sprites/h9_st_markers.spr (modelling\make-strategy-markers.py)
enum
{
	ICON_ZONE = 0,   // a zone's beacon: a ring with a bracket each side; the letter is drawn over it
	ICON_NODE,       // a free node: a diamond
	ICON_REFINERY,   // a refinery: a tower over the diamond
	ICON_FRAME,      // a refinery being built: scaffolding
	ICON_SKULL,      // neutral defenders hold the zone
	ICON_COUNT
};

// A node's icon: which frame, and whether the red "cut off" ring goes round it.
inline int NodeIcon(const Node& n, bool& cutRing)
{
	cutRing = n.owner != 0 && n.state == NODE_CUTOFF;
	if (n.state == NODE_FRAME)
		return ICON_FRAME;
	return n.owner ? ICON_REFINERY : ICON_NODE;
}

// ---- colours ------------------------------------------------------------------------------------------------------------------------

struct Rgb
{
	int r, g, b;
};
const Rgb NEUTRAL = {170, 170, 176}; // a zone nobody holds, a free node, a spectator's name
const Rgb MSR = {90, 150, 235};      // side 1, the scoreboard's blue
const Rgb INS = {226, 92, 72};       // side 2, the scoreboard's red
const Rgb SIDE3_MAP = {240, 216, 36}; // sides 3 and 4 on the radar and the glows: the command windows' yellow and green
const Rgb SIDE4_MAP = {112, 200, 58};
const Rgb AMBER = {240, 176, 48};    // a zone being taken
const Rgb CUT = {240, 56, 48};       // a refinery cut off
const Rgb MARK = {250, 240, 160};    // the commander's marks
// Each kind of mark in its own colour on the world dots and the commander's view (STRATEGY.txt 14.3's order dots): attack red, move green,
// defend blue, the player's own order the marks' pale yellow, rally white.
const Rgb MARK_RED = {240, 70, 60};
const Rgb MARK_GREEN = {90, 220, 110};
const Rgb MARK_BLUE = {90, 160, 255};
const Rgb MARK_WHITE = {245, 245, 250};
const Rgb SELF = {245, 245, 250};    // the player's own arrow
const Rgb SQUAD = {201, 107, 255};   // his squad: cmdui::PURPLE, no side's and not the goal's

inline Rgb SideColour(int side)
{
	if (cmdui::SideGiven(side))
	{
		const cmdui::Rgb c = cmdui::SideCol(side);
		return {c.r, c.g, c.b};
	}
	return side == 1 ? MSR : (side == 2 ? INS : (side == 3 ? SIDE3_MAP : (side == 4 ? SIDE4_MAP : NEUTRAL)));
}

inline Rgb MarkColour(int kind)
{
	switch (kind)
	{
	case MARK_ATTACK:
		return MARK_RED;
	case MARK_MOVE:
		return MARK_GREEN;
	case MARK_DEFEND:
		return MARK_BLUE;
	case MARK_RALLY:
		return MARK_WHITE;
	case MARK_SQUAD_ATTACK:
	case MARK_SQUAD_DEFEND:
	case MARK_SQUAD_MOVE:
		return SQUAD;
	default:
		return MARK;
	}
}

// ---- his squad (docs\STRATEGY.txt 14.17; st_party.amxx) --------------------------------------------------------------------------------------
// H9StNote op 23: byte n, n x byte player (the others of his squad), byte leader (0 none), byte order (0 none, 1 attack, 2 defend, 3 go
// there), and with an order short x, short y, short z. Sent as it changes and every three seconds; not heard for SQUAD_LIFE it is over.
const int OP_SQUAD = 23, SQUAD_MATES = 8, SQUAD_MARK_ID = 254;
const float SQUAD_LIFE = 8.0f;
struct Squad
{
	PlayerSet mates;
	int leader, order;
	float x, y, z, at;
	Squad() { memset(this, 0, sizeof(*this)); }
	bool Shown(float now) const { return leader != 0 && now >= at && now - at < SQUAD_LIFE; }
};
inline bool ParseSquad(const void* data, int size, Squad& s)
{
	Reader r(data, size);
	Squad q;
	if (r.Byte() != OP_SQUAD)
		return false;
	const int n = r.Byte();
	if (n > SQUAD_MATES)
		return false;
	for (int i = 0; i < n; i++)
	{
		const int p = r.Byte();
		if (!q.mates.Add(p))
			return false;
	}
	q.leader = r.Byte();
	q.order = r.Byte();
	if (q.order)
		q.x = (float)r.Short(), q.y = (float)r.Short(), q.z = (float)r.Short();
	if (r.bad || q.leader > 128 || q.order > 3 || (!q.leader && (n || q.order)))
		return false;
	s = q;
	return true;
}
inline bool OfSquad(const Model& m, const Unit& u) { return !UnitSpotted(u.kind) && m.squad.Has(u.player); }
// Into a copy of the model that is about to be drawn: who is of his squad, and the leader's order as a mark (the last place is kept for it).
inline void PutSquad(Model& m, const Squad& s, float now)
{
	m.squad = PlayerSet();
	if (!s.Shown(now))
		return;
	m.squad = s.mates;
	if (!s.order)
		return;
	if (m.nMarks >= MAX_MARKS)
		m.nMarks = MAX_MARKS - 1;
	Mark& k = m.marks[m.nMarks++];
	k.id = SQUAD_MARK_ID;
	k.kind = s.order == 1 ? MARK_SQUAD_ATTACK : (s.order == 2 ? MARK_SQUAD_DEFEND : MARK_SQUAD_MOVE);
	k.x = s.x, k.y = s.y, k.z = s.z;
}

// ---- the team chat window -------------------------------------------------------------------------------------------------------------
// TS's say text (reTS dlls/client.cpp Host_Say): "\x02(TEAM) <name>: <text>\n" for say_team, "\x02<name>: <text>\n" for say; anything else is
// the server's own line (a plugin's, a notice), which stays in the chat area.

enum
{
	CHAT_OTHER = 0, // not a player's say: the chat area's
	CHAT_TEAM,
	CHAT_ALL,
};

const int CHAT_LEN = 192;

struct ChatLine
{
	int kind;      // CHAT_*
	int team;      // the speaker's, for his name's colour
	int nameLen;   // characters of `text` that are his name (0: no name found)
	char text[CHAT_LEN]; // "<name>: <text>", without the control byte, the "(TEAM) " and the end of line
};

// Reads a SayText line. name: the speaker's name as the scoreboard has it (nullptr or "" when not known); team his team.
inline ChatLine ParseSay(const char* raw, int clientIndex, const char* name, int team)
{
	ChatLine c;
	memset(&c, 0, sizeof(c));
	c.team = team;
	if (!raw)
		return c;
	const bool said = raw[0] == 2 && clientIndex > 0;
	const char* p = raw[0] == 2 ? raw + 1 : raw;
	c.kind = CHAT_OTHER;
	if (said)
	{
		c.kind = CHAT_ALL;
		if (0 == strncmp(p, "(TEAM) ", 7))
		{
			c.kind = CHAT_TEAM;
			p += 7;
		}
	}
	int n = 0;
	for (; p[n] && n < CHAT_LEN - 1; n++)
		c.text[n] = (p[n] == '\n' || p[n] == '\r') ? ' ' : p[n];
	while (n > 0 && c.text[n - 1] == ' ')
		n--;
	c.text[n] = 0;
	if (c.kind != CHAT_OTHER)
	{
		const int nl = name ? (int)strlen(name) : 0;
		if (nl > 0 && 0 == strncmp(c.text, name, nl))
			c.nameLen = nl;
		else
		{
			const char* colon = strstr(c.text, ": ");
			c.nameLen = colon ? (int)(colon - c.text) : 0;
		}
	}
	return c;
}

// Where a line goes. windowUp: the window is shown (Strategy, cl_h9_teamchat); global: cl_h9_teamchat_global.
struct ChatRoute
{
	bool window, chatArea;
};

inline ChatRoute Route(int kind, bool windowUp, bool global)
{
	ChatRoute r = {false, true};
	if (!windowUp || kind == CHAT_OTHER)
		return r;
	if (kind == CHAT_TEAM || global)
	{
		r.window = true;
		r.chatArea = false;
	}
	return r;
}

// The sound of a line a player said, on a Strategy map. want: cl_h9_st_chatsound (0 the game's own chat sound, 1 all chat, 2 team chat only);
// hostQuiet: the server's st_chat_sound 0. last: when the last ping sounded (kept by the caller).
enum
{
	SOUND_GAME = 0, // the game's own (misc/talk.wav), as everywhere else
	SOUND_NONE,
	SOUND_PING,
};
const float CHATPING_GAP = 0.5f;

inline int ChatSound(int kind, bool mine, bool bot, bool muted, int want, bool hostQuiet, float now, float& last)
{
	if (kind == CHAT_OTHER || want <= 0 || hostQuiet)
		return SOUND_GAME;
	if (mine || bot || muted || (want >= 2 && kind != CHAT_TEAM))
		return SOUND_NONE;
	if (now >= last && now - last < CHATPING_GAP)
		return SOUND_NONE;
	last = now;
	return SOUND_PING;
}

// The name's colour of a line: the speaker's team's (grey for a spectator).
inline Rgb NameColour(const ChatLine& c)
{
	return SideColour(c.team);
}

// Whether the window is in use: on a Strategy map the server confirmed (cl_h9_teamchat 1 or 2), and in another team mode with cl_h9_teamchat 2
// only (off as shipped: other modes look as they always have). In use, the chat goes to it and the say_team key types in it.
inline bool WindowWanted(float cvar, bool strategy, bool teamMode)
{
	if (cvar < 0.5f)
		return false;
	return strategy || (teamMode && cvar >= 1.5f);
}

const float WINDOW_SHOW_SECS = 10.0f; // how long the window stays on the screen after a line comes into it (the chat area's own is 5 to 10)

// Whether the window in use is on the screen: while the player types in it, and for WINDOW_SHOW_SECS after a line came into it (sinceLine,
// seconds; below 0, no line yet this map). At all other times it is hidden, as the chat area's lines fade: it is never a box standing open.
inline bool WindowShown(bool wanted, bool typing, float sinceLine)
{
	if (!wanted)
		return false;
	return typing || (sinceLine >= 0.0f && sinceLine < WINDOW_SHOW_SECS);
}

const int TYPE_LEN = 120; // characters one can type in it (Host_Say keeps 126 less the name)

// The character a key types (US layout, shift held or not), 0 for none.
inline int KeyChar(int keynum, bool shift)
{
	if (keynum < 32 || keynum > 126 || keynum == '`' || keynum == '~')
		return 0;
	if (!shift)
		return keynum;
	if (keynum >= 'a' && keynum <= 'z')
		return keynum - 32;
	static const char from[] = "1234567890-=[]\\;',./";
	static const char to[] = "!@#$%^&*()_+{}|:\"<>?";
	for (int i = 0; from[i]; i++)
		if (from[i] == keynum)
			return to[i];
	return keynum;
}

// The text typed, made safe to put in a console command: a double quote becomes a single one, ';' a ','.
inline void SafeSay(const char* in, char* out, int room)
{
	int n = 0;
	for (; in[0] && n < room - 1; in++)
	{
		char c = *in;
		if (c == '"')
			c = '\'';
		else if (c == ';')
			c = ',';
		else if ((unsigned char)c < 32)
			continue;
		out[n++] = c;
	}
	out[n] = 0;
}

// ---- the mode ---------------------------------------------------------------------------------------------------------------------

// A Strategy map's name: h9_st_<name> (with or without "maps/" and ".bsp").
inline bool StrategyMap(const char* level)
{
	if (!level)
		return false;
	if (0 == strncmp(level, "maps/", 5))
		level += 5;
	return 0 == strncmp(level, "h9_st_", 6);
}

// The FAIR HAZE: on a Strategy map the map's ts_fog is drawn whatever the player's gl_fog says, so nobody switches the haze off in a rated
// match (only the hardware renderer draws fog at all). The commander's top-down view draws none (TS_ApplyFog): what he may
// see there is the server's (st_fog_strict).

inline bool MapFogOn(bool mapHasFog, bool hardware, float glFog, bool strategy)
{
	return mapHasFog && hardware && (glFog != 0.0f || strategy);
}

// cl_h9_st_radar: 0 off; 1 on (the default) where the server says the mode is Strategy on an h9_st_ map; 2 also on another map whose server
// sends the feed (st_radar_anymap). Never without the server's HELLO.
inline bool RadarWanted(float cvar, const Model& m, bool strategyMap)
{
	if (cvar < 0.5f || !Radar(m))
		return false;
	return strategyMap || cvar >= 1.5f;
}

inline bool MarkersWanted(float cvar, const Model& m, bool strategyMap)
{
	if (!MarkerIcons(cvar) || !Markers(m))
		return false;
	return strategyMap;
}
// ---- the team chat window's rows ----------------------------------------------------------------------------------------------------
// The window is ARP's OOC frame (h9_arphud_layout.h): the same width, lines and lines a message, the same wrapping, the same "(x3)" for a
// message again right after itself, the newest that fit at the bottom. A row is drawn in three colours: a global line's "[ALL] " tag, the
// speaker's name in his team's colour, and the rest.

const char* const ALL_TAG = "[ALL] ";
const int ALL_TAG_LEN = 6;
const int WINDOW_MSGS = 24; // messages kept

struct ChatMsg
{
	int kind, team, nameLen, count;
	char text[CHAT_LEN];
};

// The messages kept, the oldest first.
struct ChatLog
{
	ChatMsg msgs[WINDOW_MSGS];
	int n;
};

inline void ChatAdd(ChatLog& log, const ChatLine& c)
{
	if (c.kind == CHAT_OTHER || !c.text[0])
		return;
	if (log.n > 0)
	{
		ChatMsg& last = log.msgs[log.n - 1];
		if (last.kind == c.kind && last.team == c.team && 0 == strcmp(last.text, c.text))
		{
			last.count++;
			return;
		}
	}
	if (log.n == WINDOW_MSGS)
	{
		memmove(&log.msgs[0], &log.msgs[1], sizeof(ChatMsg) * (WINDOW_MSGS - 1));
		log.n--;
	}
	ChatMsg& m = log.msgs[log.n++];
	m.kind = c.kind;
	m.team = c.team;
	m.nameLen = c.nameLen;
	m.count = 1;
	memcpy(m.text, c.text, sizeof(m.text));
}

struct ChatRow
{
	char text[h9hud::OOC_ROW_LEN];
	int tagLen;  // characters of the "[ALL] " tag at its start
	int nameLen; // then characters of the name
	int team;
};

// The rows the window shows: each message (the tag and " (xN)" added) wrapped in at most msgLines rows of availW, the newest messages that fit
// whole in `lines` rows. Returns the rows.
template <class Wide>
int ChatRows(const ChatLog& log, int availW, int lines, int msgLines, Wide wide, ChatRow* out, int max)
{
	static char rows[WINDOW_MSGS][h9hud::OOC_MSG_MAX][h9hud::OOC_ROW_LEN];
	int rowsOf[WINDOW_MSGS];
	msgLines = h9hud::ClampInt(msgLines, h9hud::OOC_MSG_MIN, h9hud::OOC_MSG_MAX);
	if (msgLines > lines)
		msgLines = lines;
	for (int k = 0; k < log.n; k++)
	{
		const ChatMsg& m = log.msgs[k];
		char full[h9hud::OOC_ROW_LEN];
		char times[16] = "";
		if (m.count > 1)
			snprintf(times, sizeof(times), " (x%d)", m.count);
		snprintf(full, sizeof(full), "%s%s%s", m.kind == CHAT_ALL ? ALL_TAG : "", m.text, times);
		rowsOf[k] = h9hud::OocWrap(full, availW, msgLines, wide, rows[k]);
	}
	int n = 0;
	for (int k = h9hud::OocFirstShown(rowsOf, log.n, lines); k < log.n; k++)
	{
		const ChatMsg& m = log.msgs[k];
		for (int r = 0; r < rowsOf[k] && n < max; r++)
		{
			ChatRow& row = out[n++];
			memcpy(row.text, rows[k][r], sizeof(row.text));
			row.team = m.team;
			row.tagLen = row.nameLen = 0;
			if (r == 0)
			{
				const int len = (int)strlen(row.text);
				row.tagLen = m.kind == CHAT_ALL ? (ALL_TAG_LEN < len ? ALL_TAG_LEN : len) : 0; // the wrap keeps the one space after "]"
				const int left = len - row.tagLen;
				row.nameLen = m.nameLen < left ? m.nameLen : left;
			}
		}
	}
	return n;
}
// Where the window stands: the left column, its bottom at CHAT_BOTTOM percent of the screen's height (above the chat area and TS's health),
// its top no higher than CHAT_TOP percent (under the weapon select).
const int CHAT_MARGIN = 16, CHAT_BOTTOM = 66, CHAT_TOP = 18;

inline void ChatPlace(int screenW, int screenH, int wide, int tall, int& x, int& y)
{
	(void)screenW;
	(void)wide;
	x = CHAT_MARGIN;
	y = screenH * CHAT_BOTTOM / 100 - tall;
	if (y < screenH * CHAT_TOP / 100)
		y = screenH * CHAT_TOP / 100;
}
} // namespace h9st
