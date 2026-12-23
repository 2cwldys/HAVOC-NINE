// ---- H9 Strategy: the commander's top-down view, with no engine ----------------------------------------------------------------------
// Everything of the commander's RTS view (docs\STRATEGY.txt 3.1, 15.7) that can be worked out without a game: what the server's feed says
// (the message H9StCmd of st_command.amxx, read into a Model), the camera (where it looks from, panned and zoomed, held over the map), the
// ray under a pixel and where it meets the ground, the screen place of a point of the world, a footprint's corners, which slot a new mark
// takes, and where the parts of the view's HUD stand. h9_commander_draw.h draws with it; h9_commander_view.cpp is the engine's part;
// tests\commander_test.cpp checks all of it and draws the previews.
//
// THE FEED: the message H9StCmd, which st_command.amxx registers (a plugin-registered message, size -1) and sends to the commander alone.
// Byte 0 is the op; coordinates are whole units in a short (the bigworld's +-32767).
//
//   1 VIEW    byte on (1 the view comes up, 0 it goes), byte side (1 MSR, 2 Insurgents), short truck x, short y, short z,
//             byte flags (VIEW_GOD: he takes no damage while in it; VIEW_BUILD: st_build is there, so build, research and raze work)
//   2 STATE   long credits, short income a minute, byte refineries, byte nodes, byte buildings standing, byte frames, byte frames at most,
//             byte zones held, byte zones, short respawn reserve, byte research item (0 none), byte its percent, string its name
//   3 GHOST   byte kind (st_build's ST_KIND_*; 0 no ghost stands), byte verdict (ST_PLACE_*: 0 it may stand), short x, short y, short z,
//             short yaw (degrees), short half length, short half width, short cost, string the kind's name, string the verdict's words
//
// The client is untrusted with nothing: counts and strings are held to its own sizes whatever a message says, and a message that ends early
// is read as far as it goes. It sends the server the camera's middle (st_cmd_cam, what the server sends him is seen from there), the point
// under the cursor (st_cmd_aim, where the ghost stands), and the commands of the buttons and keys (STRATEGY.txt 15.7 lists them). The
// server checks every one of them: the commander only, at his truck, through st_build's own rules.
//
// No engine here.
#pragma once

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "h9_strategy_calc.h" // h9st::Reader, ClampF, RoundI; the radar's Model, which the minimap draws

namespace h9cmd
{
using h9st::ClampF;
using h9st::ClampI;
using h9st::RoundI;

// ---- the feed ---------------------------------------------------------------------------------------------------------------------

const int VERSION = 1; // the feed this client reads: it says so to the server with st_cmd_hello

enum
{
	OP_VIEW = 1,
	OP_STATE,
	OP_GHOST,
};
enum
{
	VIEW_GOD = 1,   // st_cmd_view_god 1: he takes no damage while the view is up (the sheet does not say so: 0 by default)
	VIEW_BUILD = 2, // st_build.amxx is loaded: the build, research and raze buttons work
};

const int MAX_MSG = 192; // bytes a message may have
const int NAME_LEN = 48; // a name's or a verdict's characters, the end included

struct State
{
	bool have;
	int credits, income, refineries, nodes, standing, frames, framesMax, zonesHeld, zones, reserve;
	int resItem, resPct;
	char resName[NAME_LEN];
};

struct Ghost
{
	int kind; // 0: none stands
	int why;  // 0: it may stand there
	float x, y, z, yaw, hx, hy;
	int cost;
	char name[NAME_LEN];
	char reason[NAME_LEN];
};

struct Model
{
	bool up;        // the server has put him in the view
	int side;       // 1 to 4
	float truck[3]; // his truck, where the camera starts
	int flags;      // VIEW_*
	int entered;    // how many times the view came up: the camera starts again at the truck each time
	State st;
	Ghost ghost;
	int msgs, bad;
};

inline void Clear(Model& m) { memset(&m, 0, sizeof(m)); }

// A string of the message (to its end byte, or the message's end) into out, cut to room.
inline void ReadString(h9st::Reader& r, char* out, int room)
{
	int n = 0;
	for (;;)
	{
		if (r.at >= r.size)
		{
			r.bad = true;
			break;
		}
		const int c = r.Byte();
		if (c == 0)
			break;
		if (n < room - 1 && c >= 32 && c < 127)
			out[n++] = (char)c;
	}
	out[n] = 0;
}

// Reads one H9StCmd message. False when it was not one this client reads (an unknown op) or ended early; what was read is kept.
inline bool Apply(Model& m, const void* data, int size)
{
	if (size <= 0 || size > MAX_MSG)
	{
		m.bad++;
		return false;
	}
	h9st::Reader r(data, size);
	switch (r.Byte())
	{
	case OP_VIEW:
	{
		const int on = r.Byte(), side = r.Byte(), x = r.Short(), y = r.Short(), z = r.Short(), flags = r.Byte();
		if (r.bad)
			break;
		if (on && !m.up)
			m.entered++;
		m.up = on != 0;
		m.side = side >= 1 && side <= 4 ? side : 0;
		m.truck[0] = (float)x;
		m.truck[1] = (float)y;
		m.truck[2] = (float)z;
		m.flags = flags & (VIEW_GOD | VIEW_BUILD);
		if (!m.up)
			memset(&m.ghost, 0, sizeof(m.ghost)); // no ghost outside the view
		break;
	}
	case OP_STATE:
	{
		State s;
		memset(&s, 0, sizeof(s));
		const int lo = r.Short() & 0xFFFF, hi = r.Short();
		s.credits = lo | (hi << 16);
		s.income = r.Short();
		s.refineries = r.Byte();
		s.nodes = r.Byte();
		s.standing = r.Byte();
		s.frames = r.Byte();
		s.framesMax = r.Byte();
		s.zonesHeld = r.Byte();
		s.zones = r.Byte();
		s.reserve = r.Short();
		s.resItem = r.Byte();
		s.resPct = ClampI(r.Byte(), 0, 100);
		ReadString(r, s.resName, sizeof(s.resName));
		if (r.bad)
			break;
		s.have = true;
		m.st = s;
		break;
	}
	case OP_GHOST:
	{
		Ghost g;
		memset(&g, 0, sizeof(g));
		g.kind = r.Byte();
		g.why = r.Byte();
		g.x = (float)r.Short();
		g.y = (float)r.Short();
		g.z = (float)r.Short();
		g.yaw = (float)r.Short();
		g.hx = (float)ClampI(r.Short(), 0, 4096);
		g.hy = (float)ClampI(r.Short(), 0, 4096);
		g.cost = r.Short();
		if (g.kind == 0)
		{
			if (!r.bad)
				m.ghost = g;
			break;
		}
		ReadString(r, g.name, sizeof(g.name));
		ReadString(r, g.reason, sizeof(g.reason));
		if (r.bad)
			break;
		m.ghost = g;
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

// ---- the AI as units: st_units.amxx's message H9StUnits ------------------------------------------------------------------------
// To the side's commander (with _h9st 1), every half second and at once after each selection request (st_units.sma has the bytes):
//   1 UNITS   byte parts (1 the first part of a new set, 2 the last), byte group (the group last picked, 0 none), byte n,
//             n x { short unit (entity index), byte kind (1 bot, 2 soldier) | 4 selected | group << 3 (its lowest, 0-9), byte order
//             (ST_ORDER_*), short x, short y }   every unit of his side, at most 22 a message
// A set takes the place of the last one when its last part comes. The view sends: st_sel_box <x1> <y1> <x2> <y2> [mode] (the floor
// rectangle under a box drawn on the screen), st_sel_pick <x> <y> <z> [mode] (a click), st_sel_group / st_group_save <1-9> (the number
// keys, Ctrl to save), st_order <kind> <x> <y> <z> (a right click on the ground; +<kind> with Shift, which queues it), st_sel_clear. mode
// 0 replace, 1 add (Shift), 2 toggle (Ctrl).

const int UNITS_OP = 1;
const int MAX_AI = 256;

enum
{
	AI_BOT = 1,
	AI_SOLDIER = 2,
};

// st_units.inc's ST_ORDER_* the view gives.
enum
{
	ORDER_MOVE = 1,
	ORDER_ATTACKMOVE = 2,
	ORDER_ATTACK = 3,
};

struct AiUnit
{
	int ent, kind, group, order;
	bool selected;
	float x, y;
};

struct Units
{
	AiUnit units[MAX_AI];
	int n;
	AiUnit next[MAX_AI];
	int nNext;
	bool building;
	int group; // the group last picked
	int msgs, bad;
};

inline void Clear(Units& u) { memset(&u, 0, sizeof(u)); }

inline int SelectedCount(const Units& u)
{
	int n = 0;
	for (int i = 0; i < u.n; i++)
		n += u.units[i].selected ? 1 : 0;
	return n;
}

// Reads one H9StUnits message. False when it was not one this client reads or ended early (a set with a lost part keeps the last set).
inline bool ApplyUnits(Units& u, const void* data, int size)
{
	if (size <= 0 || size > MAX_MSG)
	{
		u.bad++;
		return false;
	}
	h9st::Reader r(data, size);
	if (r.Byte() != UNITS_OP)
	{
		u.bad++;
		return false;
	}
	const int parts = r.Byte(), group = r.Byte(), n = r.Byte();
	if (r.bad)
	{
		u.bad++;
		return false;
	}
	if (parts & 1)
	{
		u.nNext = 0;
		u.building = true;
	}
	if (!u.building)
	{
		u.bad++;
		return false; // a part of a set whose first part was lost
	}
	for (int i = 0; i < n; i++)
	{
		const int ent = r.Short(), bits = r.Byte(), order = r.Byte(), x = r.Short(), y = r.Short();
		if (r.bad)
			break;
		if (u.nNext >= MAX_AI)
			continue;
		AiUnit& a = u.next[u.nNext++];
		a.ent = ent;
		a.kind = bits & 3;
		a.selected = (bits & 4) != 0;
		a.group = ClampI(bits >> 3, 0, 9);
		a.order = order;
		a.x = (float)x;
		a.y = (float)y;
	}
	if (r.bad)
	{
		u.building = false;
		u.bad++;
		return false;
	}
	if (parts & 2)
	{
		memcpy(u.units, u.next, sizeof(AiUnit) * u.nNext);
		u.n = u.nNext;
		u.group = ClampI(group, 0, 9);
		u.building = false;
	}
	u.msgs++;
	return true;
}

// A selection request's mode from the keys held: Shift adds, Ctrl toggles, else it replaces.
inline int SelMode(bool shift, bool ctrl) { return ctrl ? 2 : (shift ? 1 : 0); }

const int DRAG_PX = 6; // the cursor moved this far with the button held draws a box, not a click

inline bool IsDrag(int x0, int y0, int x1, int y1) { return abs(x1 - x0) > DRAG_PX || abs(y1 - y0) > DRAG_PX; }

// The floor rectangle under a box drawn on the screen: the box round the ground points of its four corners (st_sel_box takes a
// rectangle of the world; straight down it is the box itself, angled a little more than the trapezoid the screen sees).
inline void GroundRect(const float quad[4][2], float& x0, float& y0, float& x1, float& y1)
{
	x0 = x1 = quad[0][0];
	y0 = y1 = quad[0][1];
	for (int i = 1; i < 4; i++)
	{
		x0 = fminf(x0, quad[i][0]);
		x1 = fmaxf(x1, quad[i][0]);
		y0 = fminf(y0, quad[i][1]);
		y1 = fmaxf(y1, quad[i][1]);
	}
}

// The order a right click on the ground gives the selection: ATTACK on an enemy building there, else ATTACK-MOVE with Ctrl, else MOVE.
inline int OrderFor(bool enemyBuilding, bool ctrl)
{
	if (enemyBuilding)
		return ORDER_ATTACK;
	return ctrl ? ORDER_ATTACKMOVE : ORDER_MOVE;
}

// What goes before a right click's order number (client.dll item 300): "+" with Shift held, so st_units adds the order to the end of each
// unit's queue (STRATEGY.txt 14.3, st_order_queue); nothing without it, and the order replaces the queue.
inline const char* OrderQueue(bool shift) { return shift ? "+" : ""; }

// ---- the camera ---------------------------------------------------------------------------------------------------------------------
// The camera looks at a point of the ground (x, y, z: its middle) from `dist` units back along its view, pitched `pitch` degrees down
// (90 straight down) and turned to `yaw` (the engine's: 0 along +x, 90 along +y). It looks toward the enemy: MSR's view north, the
// Insurgents' south. The middle stays inside the world's box (the worldmodel's mins and maxs), and the eye under its top.

const float DIST_MIN = 800.0f, DIST_MAX = 14000.0f, DIST_DEFAULT = 5000.0f; // cl_h9_st_cam_dist is the default; the wheel moves it
const float ZOOM_STEP = 1.25f;                                              // one notch of the wheel
const float PITCH_MIN = 35.0f, PITCH_MAX = 90.0f, PITCH_DEFAULT = 60.0f;    // cl_h9_st_cam_pitch
const float PAN_RATE = 1.1f;      // the middle moves this many times the distance a second at full speed
const float PAN_FAST = 2.5f;      // with Shift held
const int EDGE_PX = 8;            // the cursor this near the screen's edge pans (cl_h9_st_cam_edge 0 turns it off)
const float BOX_MARGIN = 256.0f;  // the middle stays this far inside the world's box
const float CEILING_GAP = 48.0f;  // and the eye this far under its top
const float GROUND_RATE = 6.0f;   // how fast the middle's height follows the ground under it (a share a second)

struct V3
{
	float x, y, z;
};

inline V3 Add(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 Scale(V3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 Sub(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }

struct Box
{
	float mins[3], maxs[3];
};

struct Camera
{
	float x, y, z; // the point of the ground it looks at
	float dist, pitch, yaw;
};

inline float Pitch(float cvar) { return cvar <= 0.0f ? PITCH_DEFAULT : ClampF(cvar, PITCH_MIN, PITCH_MAX); }
inline float Dist(float cvar) { return cvar <= 0.0f ? DIST_DEFAULT : ClampF(cvar, DIST_MIN, DIST_MAX); }
// For sides 3 and 4: from the truck's place toward the middle of the world.
inline float SideYaw(int side, float truckX = 0.0f, float truckY = 0.0f)
{
	if (side > 2 && (truckX != 0.0f || truckY != 0.0f))
	{
		const float yaw = atan2f(-truckY, -truckX) * 180.0f / 3.14159265f;
		return yaw < 0.0f ? yaw + 360.0f : yaw;
	}
	return side == 2 ? 270.0f : 90.0f;
}

// The camera's axes, as the engine's AngleVectors makes them (pitch down positive, no roll).
inline void Basis(float pitch, float yaw, V3& fwd, V3& right, V3& up)
{
	const float p = pitch * 3.14159265f / 180.0f, y = yaw * 3.14159265f / 180.0f;
	const float sp = sinf(p), cp = cosf(p), sy = sinf(y), cy = cosf(y);
	fwd = {cp * cy, cp * sy, -sp};
	right = {sy, -cy, 0.0f};
	up = {sp * cy, sp * sy, cp};
}

inline V3 Eye(const Camera& c)
{
	V3 f, r, u;
	Basis(c.pitch, c.yaw, f, r, u);
	return Sub(V3{c.x, c.y, c.z}, Scale(f, c.dist));
}

// Holds the camera over the map: its middle inside the box less BOX_MARGIN (the box's middle when it is smaller than that), the distance
// between DIST_MIN and DIST_MAX, and short enough that the eye stays CEILING_GAP under the box's top.
inline void Clamp(Camera& c, const Box& b)
{
	for (int k = 0; k < 2; k++)
	{
		float& v = k == 0 ? c.x : c.y;
		const float lo = b.mins[k] + BOX_MARGIN, hi = b.maxs[k] - BOX_MARGIN;
		v = lo <= hi ? ClampF(v, lo, hi) : (b.mins[k] + b.maxs[k]) * 0.5f;
	}
	c.pitch = ClampF(c.pitch, PITCH_MIN, PITCH_MAX);
	c.dist = ClampF(c.dist, DIST_MIN, DIST_MAX);
	const float rise = sinf(c.pitch * 3.14159265f / 180.0f), room = b.maxs[2] - CEILING_GAP - c.z;
	if (rise > 0.01f && c.dist * rise > room)
		c.dist = room / rise > DIST_MIN ? room / rise : DIST_MIN; // a low ceiling wins over the least distance only as far as DIST_MIN
}

// Moves the middle: right and ahead in -1..1 along the camera's own right and the ground's ahead, for dt seconds.
inline void Pan(Camera& c, float right, float ahead, float dt, bool fast)
{
	const float y = c.yaw * 3.14159265f / 180.0f;
	const float step = c.dist * PAN_RATE * (fast ? PAN_FAST : 1.0f) * dt;
	c.x += (cosf(y) * ahead + sinf(y) * right) * step;
	c.y += (sinf(y) * ahead - cosf(y) * right) * step;
}

// The wheel: notches > 0 in (nearer), < 0 out.
inline void Zoom(Camera& c, int notches)
{
	c.dist *= powf(ZOOM_STEP, (float)-notches);
	c.dist = ClampF(c.dist, DIST_MIN, DIST_MAX);
}

// The screen's edge: the cursor within `edge` pixels of a side pans that way (right +1, ahead +1 at the top).
inline void EdgePan(int mx, int my, int W, int H, int edge, float& right, float& ahead)
{
	right = ahead = 0.0f;
	if (edge <= 0 || W <= 0 || H <= 0)
		return;
	if (mx < edge)
		right = -1.0f;
	else if (mx >= W - edge)
		right = 1.0f;
	if (my < edge)
		ahead = 1.0f;
	else if (my >= H - edge)
		ahead = -1.0f;
}

// The middle's height eased toward the ground under it (dt seconds); a first one (had false) is taken at once.
inline float FollowGround(float z, float ground, float dt, bool had)
{
	if (!had)
		return ground;
	const float k = ClampF(dt * GROUND_RATE, 0.0f, 1.0f);
	return z + (ground - z) * k;
}

// ---- the picture: from a pixel to the world and back ------------------------------------------------------------------------------
// The engine draws a FOV across that is a 4:3 screen's (fov_x of 90), the height's angle kept and the width's widened for a wider screen
// (Xash3D's V_AdjustFov; a narrower one keeps the width's). tx and ty: the tangents of half the angles across and up.

inline void FovTangents(float fov, int W, int H, float& tx, float& ty)
{
	const float t = tanf(ClampF(fov, 10.0f, 170.0f) * 3.14159265f / 360.0f);
	ty = t * 0.75f;
	tx = H > 0 ? ty * W / H : t;
	if (tx < t)
	{
		tx = t;
		ty = W > 0 ? t * H / W : ty;
	}
}

// The tangents from where the engine puts the points one unit ahead and one to the right or up (their places -1..1 across and up): what
// the game measures each frame, so that the pick is the engine's own picture. False when they are not sane.
inline bool TangentsFromScreen(float ndcRight, float ndcUp, float& tx, float& ty)
{
	if (ndcRight < 0.2f || ndcRight > 5.0f || ndcUp < 0.2f || ndcUp > 5.0f)
		return false;
	tx = 1.0f / ndcRight;
	ty = 1.0f / ndcUp;
	return true;
}

// The ray (not of unit length) from the eye through the pixel (mx, my) of a W x H screen.
inline V3 ScreenRay(const Camera& c, float tx, float ty, int W, int H, float mx, float my)
{
	V3 f, r, u;
	Basis(c.pitch, c.yaw, f, r, u);
	const float nx = W > 0 ? 2.0f * mx / W - 1.0f : 0.0f, ny = H > 0 ? 1.0f - 2.0f * my / H : 0.0f;
	return Add(f, Add(Scale(r, nx * tx), Scale(u, ny * ty)));
}

// Where a ray meets the level z; false when it runs level or away.
inline bool RayToZ(V3 from, V3 dir, float z, V3& at)
{
	if (dir.z > -1e-4f && from.z >= z)
		return false;
	if (fabsf(dir.z) < 1e-6f)
		return false;
	const float t = (z - from.z) / dir.z;
	if (t <= 0.0f)
		return false;
	at = Add(from, Scale(dir, t));
	return true;
}

// The screen place (pixels) of a point of the world; false behind the eye.
inline bool Project(const Camera& c, float tx, float ty, int W, int H, V3 p, float& sx, float& sy)
{
	V3 f, r, u;
	Basis(c.pitch, c.yaw, f, r, u);
	const V3 d = Sub(p, Eye(c));
	const float z = Dot(d, f);
	if (z < 1.0f)
		return false;
	sx = (Dot(d, r) / (z * tx) + 1.0f) * 0.5f * W;
	sy = (1.0f - Dot(d, u) / (z * ty)) * 0.5f * H;
	return true;
}

// Where a trace for the ground under the cursor starts: the eye, or where its ray comes down under the box's top when the eye is above it
// (a trace started in the solid outside the map finds nothing). False when the ray never comes under it.
inline bool TraceStart(V3 eye, V3 dir, const Box& b, V3& start)
{
	const float top = b.maxs[2] - 8.0f;
	if (eye.z <= top)
	{
		start = eye;
		return true;
	}
	return RayToZ(eye, dir, top, start);
}

// The trace's far end: `len` along the ray.
inline V3 TraceEnd(V3 from, V3 dir, float len)
{
	const float l = sqrtf(Dot(dir, dir));
	return l > 0.0f ? Add(from, Scale(dir, len / l)) : from;
}

// A footprint's four corners on the ground, as st_build's foot_point turns them: half length hx along its yaw, half width hy across.
inline void Corners(float x, float y, float yaw, float hx, float hy, float out[4][2])
{
	const float a = yaw * 3.14159265f / 180.0f, c = cosf(a), s = sinf(a);
	const float sx[4] = {hx, hx, -hx, -hx}, sy[4] = {hy, -hy, -hy, hy};
	for (int i = 0; i < 4; i++)
	{
		out[i][0] = x + c * sx[i] - s * sy[i];
		out[i][1] = y + s * sx[i] + c * sy[i];
	}
}

// ---- marks ------------------------------------------------------------------------------------------------------------------------------
// A side has MARK_SLOTS marks (st_mark_info's slots 0 to 7). A new mark takes, in this order: the slot of a mark of its kind within
// st_mark_merge of it (nearSlot, found by the caller: it moves there), the first empty slot, else the oldest mark's (order: the count at
// which each was put down; 0 an empty slot). The same rule as include\st_rules.inc's St_MarkSlot, which the server uses.

const int MARK_SLOTS = 8;
const float MARK_LIFT = 64.0f; // units over the ground a mark's dot stands

// A mark's dot's size on the screen (every player's view and the commander's): the same at any distance, as the objective dots.
inline int MarkDotPixels(int screenH) { return ClampI(screenH * 26 / 1000, 14, 40); }

inline int MarkSlot(const int* kinds, const int* order, int n, int kind, int nearSlot)
{
	if (n <= 0 || kind <= 0)
		return -1;
	if (nearSlot >= 0 && nearSlot < n && kinds[nearSlot] == kind)
		return nearSlot;
	for (int i = 0; i < n; i++)
		if (kinds[i] == 0)
			return i;
	int oldest = 0;
	for (int i = 1; i < n; i++)
		if (order[i] < order[oldest])
			oldest = i;
	return oldest;
}

// The mark of a side nearest a point within `within` units across the ground: its index in the radar's marks, -1 none (right click
// takes it away).
inline int NearestMark(const h9st::Model& m, float x, float y, float within)
{
	int best = -1;
	float bestD = within * within;
	for (int i = 0; i < m.nMarks; i++)
	{
		if (m.marks[i].kind == h9st::MARK_ORDER)
			continue; // the player's own order is not the commander's to take away here
		const float dx = m.marks[i].x - x, dy = m.marks[i].y - y, d = dx * dx + dy * dy;
		if (d <= bestD)
		{
			bestD = d;
			best = i;
		}
	}
	return best;
}

// The building of the radar's feed nearest a point within `within` units: its index, -1 none (a click selects it).
inline int NearestBuilding(const h9st::Model& m, float x, float y, float within)
{
	int best = -1;
	float bestD = within * within;
	for (int i = 0; i < m.nBuildings; i++)
	{
		const float dx = m.buildings[i].x - x, dy = m.buildings[i].y - y, d = dx * dx + dy * dy;
		if (d <= bestD)
		{
			bestD = d;
			best = i;
		}
	}
	return best;
}

// The world markers' distance in the commander's view: his camera is far over the field, so the icons of h9_strategy_draw.h are drawn as
// if no farther than FAR_DIST (their least size, never faded) rather than fading out past FADE_FROM as from a player's eye.
inline float ViewMarkerDist(float dist) { return dist < h9st::FAR_DIST ? dist : h9st::FAR_DIST; }

// The core's building kinds (st_api.inc ST_BLD_*), as the radar's BUILD feed gives them.
inline const char* BuildingName(int kind)
{
	static const char* const names[] = {"BUILDING", "BARRACKS", "REFINERY", "ARMORY", "VEHICLE FACTORY", "RESEARCH LAB", "RADAR MAST",
		"SUPPLY DEPOT", "HELIPAD", "MG TOWER", "ROCKET TOWER", "SENTRY TURRET", "TRANSPORTER PAD", "SUPPLY DEPOT", "ANTI-TANK GUN"};
	return kind >= 1 && kind <= 14 ? names[kind] : names[0];
}

inline const char* MarkName(int kind)
{
	switch (kind)
	{
	case h9st::MARK_ATTACK:
		return "ATTACK";
	case h9st::MARK_DEFEND:
		return "DEFEND";
	case h9st::MARK_RALLY:
		return "RALLY";
	case h9st::MARK_ORDER:
		return "ORDER";
	default:
		return "MOVE";
	}
}

// ---- the view's HUD -------------------------------------------------------------------------------------------------------------------
// A strip at the top (credits, income, refineries, buildings and frames, research, the zones), the minimap at the bottom left (the radar's
// drawing, north up, the whole field in it, the camera's patch of ground outlined; a click there moves the camera), a row of buttons along
// the bottom (each with its key), and the info box at the bottom right (what is selected, the ghost and its verdict, the tool in hand).

enum
{
	BTN_BUILD = 0, // B: st_build's build menu
	BTN_RESEARCH,  // R: the research menu
	BTN_RAZE,      // X: then a click on one of the side's buildings
	BTN_ATTACK,    // Q: then a click puts an attack mark
	BTN_DEFEND,    // F
	BTN_MOVE,      // V
	BTN_RALLY,     // C
	BTN_LANCE,     // L: then a click strikes there with the Orbital Lance (docs\STRATEGY.txt 9; greyed until researched and ready)
	BTN_CLEAR,     // Delete: every mark of the side taken away
	BTN_LEAVE,     // E (the use key): out of the view
	BTN_COUNT
};

inline const char* ButtonLabel(int b)
{
	static const char* const labels[BTN_COUNT] = {"BUILD", "RESEARCH", "RAZE", "ATTACK", "DEFEND", "MOVE", "RALLY", "LANCE", "CLEAR", "LEAVE"};
	return b >= 0 && b < BTN_COUNT ? labels[b] : "";
}

inline const char* ButtonKey(int b)
{
	static const char* const keys[BTN_COUNT] = {"B", "R", "X", "Q", "F", "V", "C", "L", "DEL", "E"};
	return b >= 0 && b < BTN_COUNT ? keys[b] : "";
}

// The mark kind of a mark button, 0 for another.
inline int ButtonMark(int b)
{
	switch (b)
	{
	case BTN_ATTACK:
		return h9st::MARK_ATTACK;
	case BTN_DEFEND:
		return h9st::MARK_DEFEND;
	case BTN_MOVE:
		return h9st::MARK_MOVE;
	case BTN_RALLY:
		return h9st::MARK_RALLY;
	default:
		return 0;
	}
}

struct Rect
{
	int x, y, w, h;
	bool In(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

struct Layout
{
	int scale; // the dot font's pixels a dot
	Rect top;
	h9st::RadarBox mini;
	Rect miniBox; // the square round the minimap (clicks inside it near the disc are the minimap's)
	Rect bar;     // the buttons' row
	Rect buttons[BTN_COUNT];
	Rect info;
};

inline Layout Lay(int W, int H)
{
	Layout l;
	memset(&l, 0, sizeof(l));
	l.scale = H >= 1000 ? 3 : (H >= 560 ? 2 : 1);
	const int s = l.scale, pad = 4 * s;
	l.top = {0, 0, W, 7 * s + 2 * pad + 7 * s + pad}; // two lines of text
	const int miniD = ClampI(H * 30 / 100, 120, W / 3);
	l.mini.radius = miniD / 2;
	l.mini.cx = pad + l.mini.radius;
	l.mini.cy = H - pad - l.mini.radius;
	l.miniBox = {l.mini.cx - l.mini.radius, l.mini.cy - l.mini.radius, miniD, miniD};
	const int bh = 7 * s * 2 + 3 * pad;
	const int infoW = ClampI(W * 26 / 100, 160, W / 3);
	l.info = {W - pad - infoW, H - pad - (bh * 2 + pad), infoW, bh * 2 + pad};
	const int left = l.miniBox.x + l.miniBox.w + pad, right = l.info.x - pad, gap = pad / 2 > 1 ? pad / 2 : 1;
	// one row when the longest label fits a button at the HUD's size, else two (five over five)
	const int widest = 8 * 6 * s - s + 8; // "RESEARCH"
	const int one = (right - left - (BTN_COUNT - 1) * gap) / BTN_COUNT;
	const int rows = one >= widest ? 1 : 2, perRow = rows == 1 ? BTN_COUNT : (BTN_COUNT + 1) / 2;
	const int each = (right - left - (perRow - 1) * gap) / perRow;
	l.bar = {left, H - pad - rows * bh - (rows - 1) * gap, right - left, rows * bh + (rows - 1) * gap};
	for (int b = 0; b < BTN_COUNT; b++)
	{
		const int row = b / perRow, col = b % perRow;
		l.buttons[b] = {left + col * (each + gap), l.bar.y + row * (bh + gap), each > 8 ? each : 8, bh};
	}
	return l;
}

inline int ButtonAt(const Layout& l, int mx, int my)
{
	for (int b = 0; b < BTN_COUNT; b++)
		if (l.buttons[b].In(mx, my))
			return b;
	return -1;
}

// Whether a point of the screen is on the view's HUD (a click there is not a click on the map).
inline bool OnHud(const Layout& l, int mx, int my)
{
	if (l.top.In(mx, my) || l.info.In(mx, my) || ButtonAt(l, mx, my) >= 0)
		return true;
	const int dx = mx - l.mini.cx, dy = my - l.mini.cy;
	return dx * dx + dy * dy <= l.mini.radius * l.mini.radius;
}

// ---- the minimap -------------------------------------------------------------------------------------------------------------------
// North up, round the middle of the world's box, its range out to the farthest zone, node, building or truck the feed has (and a margin),
// so the whole field shows whatever the map's size.

inline h9st::View MiniView(const h9st::Model& m, const Box& b, const float* truck)
{
	h9st::View v;
	v.ox = (b.mins[0] + b.maxs[0]) * 0.5f;
	v.oy = (b.mins[1] + b.maxs[1]) * 0.5f;
	v.yaw = 90.0f;
	v.rotate = false;
	v.minimap = true;
	float far2 = 0.0f;
	auto take = [&](float x, float y) {
		const float dx = x - v.ox, dy = y - v.oy, d = dx * dx + dy * dy;
		if (d > far2)
			far2 = d;
	};
	for (int i = 1; i <= h9st::MAX_ZONES; i++)
		if (m.zones[i].have)
			take(m.zones[i].x, m.zones[i].y);
	for (int i = 1; i <= h9st::MAX_NODES; i++)
		if (m.nodes[i].have)
			take(m.nodes[i].x, m.nodes[i].y);
	for (int i = 0; i < m.nBuildings; i++)
		take(m.buildings[i].x, m.buildings[i].y);
	if (truck)
		take(truck[0], truck[1]);
	const float half = 0.5f * fmaxf(b.maxs[0] - b.mins[0], b.maxs[1] - b.mins[1]);
	float range = far2 > 0.0f ? sqrtf(far2) * 1.08f + 1500.0f : half;
	v.range = ClampF(range, 3000.0f, half > 3000.0f ? half * 1.42f : 3000.0f);
	return v;
}

// A point of the minimap back to the world (north up).
inline void MiniToWorld(const h9st::View& v, const h9st::RadarBox& b, float px, float py, float& wx, float& wy)
{
	const float k = v.range / (b.radius > 0 ? b.radius : 1);
	wx = v.ox + (px - b.cx) * k;
	wy = v.oy - (py - b.cy) * k;
}

// The camera's patch of the ground: where the four corners of the screen meet the level z (a corner above the horizon is put far out
// along its own direction). For the minimap's outline.
inline void GroundQuad(const Camera& c, float tx, float ty, int W, int H, float z, float out[4][2])
{
	const float px[4] = {0.0f, (float)W, (float)W, 0.0f}, py[4] = {0.0f, 0.0f, (float)H, (float)H};
	const V3 eye = Eye(c);
	for (int i = 0; i < 4; i++)
	{
		V3 d = ScreenRay(c, tx, ty, W, H, px[i], py[i]), at;
		if (!RayToZ(eye, d, z, at))
		{
			const float l = sqrtf(d.x * d.x + d.y * d.y);
			at = l > 0.0f ? V3{eye.x + d.x / l * 60000.0f, eye.y + d.y / l * 60000.0f, z} : eye;
		}
		out[i][0] = at.x;
		out[i][1] = at.y;
	}
}

// ---- the tool in hand -------------------------------------------------------------------------------------------------------------------

enum
{
	TOOL_NONE = 0,
	TOOL_MARK, // a click puts a mark of markKind
	TOOL_RAZE, // a click asks to raze what stands there
	TOOL_LANCE, // a click fires the Orbital Lance there (st_lance_at); its ring stands under the cursor
};

// What a left click on the map does, in order: the tool in hand, a ghost standing (place it), else select.
enum
{
	CLICK_SELECT = 0,
	CLICK_MARK,
	CLICK_RAZE,
	CLICK_PLACE,
	CLICK_LANCE,
};

inline int LeftClick(int tool, bool ghost)
{
	if (tool == TOOL_MARK)
		return CLICK_MARK;
	if (tool == TOOL_RAZE)
		return CLICK_RAZE;
	if (tool == TOOL_LANCE)
		return CLICK_LANCE;
	return ghost ? CLICK_PLACE : CLICK_SELECT;
}

// What a right click does: drop the tool, else take the ghost away, else order the selected units there, else take away the mark under
// the cursor, else let go of the selection.
enum
{
	RCLICK_DROP_TOOL = 0,
	RCLICK_CANCEL_GHOST,
	RCLICK_ORDER,
	RCLICK_UNMARK,
	RCLICK_DESELECT,
};

inline int RightClick(int tool, bool ghost, bool unitsSelected, bool markNear)
{
	if (tool != TOOL_NONE)
		return RCLICK_DROP_TOOL;
	if (ghost)
		return RCLICK_CANCEL_GHOST;
	if (unitsSelected)
		return RCLICK_ORDER;
	return markNear ? RCLICK_UNMARK : RCLICK_DESELECT;
}

// A whole unit of the world for a command (the server reads shorts).
inline int Unit(float v) { return ClampI(RoundI(v), -32767, 32767); }
} // namespace h9cmd
