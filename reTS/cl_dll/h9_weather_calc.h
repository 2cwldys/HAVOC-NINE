// H9 weather, the client's arithmetic: what the message says, how it blends, the columns round the camera, where each drop is, the fog. No engine in it
// (h9_weather.cpp asks the engine and draws; tests/weather_calc_test.cpp runs this).
#pragma once

#include <initializer_list>
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <vector>

namespace wx
{

struct V3
{
	float x = 0, y = 0, z = 0;
	V3() = default;
	V3(float a, float b, float c) : x(a), y(b), z(c) {}
	V3 operator+(const V3& o) const { return V3(x + o.x, y + o.y, z + o.z); }
	V3 operator-(const V3& o) const { return V3(x - o.x, y - o.y, z - o.z); }
	V3 operator*(float k) const { return V3(x * k, y * k, z * k); }
	float Dot(const V3& o) const { return x * o.x + y * o.y + z * o.z; }
	float Len() const { return sqrtf(Dot(*this)); }
};

inline float Clamp(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
inline float Lerp(float a, float b, float t) { return a + (b - a) * t; }
inline float Smooth(float lo, float hi, float v)
{
	const float t = Clamp((v - lo) / (hi - lo), 0.0f, 1.0f);
	return t * t * (3.0f - 2.0f * t);
}

inline uint32_t Hash(uint32_t a, uint32_t b, uint32_t c)
{
	uint32_t h = a * 73856093u ^ b * 19349663u ^ c * 83492791u;
	h ^= h >> 15;
	h *= 715827883u;
	h ^= h >> 13;
	h *= 1274126177u;
	return h ^ (h >> 16);
}
inline float Rand(uint32_t a, uint32_t b, uint32_t c) { return (float)(Hash(a, b, c) >> 12) / 1048576.0f; }

// ---- the message (h9_weather.sma, send_state) ---------------------------------------------------------------------------------------------------

enum Kind
{
	CLEAR,
	OVERCAST,
	FOG,
	DRIZZLE,
	RAIN,
	STORM,
	SNOWLIGHT,
	SNOW,
	BLIZZARD,
	SANDSTORM,
	KINDS
};

enum Flag
{
	F_MATCH = 1,    // a match mode: the fog is held weak and the snow thin
	F_MAPFALLS = 2, // the map has rain or snow of its own: no second set of drops
	F_MAPSOUND = 4, // ... and the sound of it
	F_THUNDER = 8,
	F_OFF = 16,     // no weather on this map
	F_BREATH = 32,  // breath shows in the cold
	F_ACID = 64,    // the rain is acid rain: green, and it burns (the server's half); an older game shows plain rain
	F_MAPNEAR = 128, // with F_MAPFALLS: the map's rain is only where its emitters are (h9_weather_mapfalls 2); the game draws its own elsewhere
	F_STORMY = 256,  // Strategy (an h9_st_ map, with F_MATCH): a sandstorm is a real one, its fog thick (STORMY_FOG_SPAN) and its sand flying in full;
	                 // the flags past the eighth come in the message's 14th byte (MSG_BYTES_MORE)
};

// The sand is held back (wxsand::MATCH_SAND, MATCH_THIN) in a match, but not in a stormy one.
inline bool SandHeld(int flags) { return (flags & F_MATCH) != 0 && (flags & F_STORMY) == 0; }

// Whether the map's own rain or snow is here, so that the game draws no second set: `flags` the message's, `here` what
// TSEmitter_FallsHere says of the place. With F_MAPNEAR the game yields only where that rain can be seen (client.dll item 414: a map of
// another maker's, too large for BSP 30, had the wet ground and neither its own rain nor the game's).
inline bool MapFallsHere(int flags, bool here)
{
	if ((flags & F_MAPFALLS) == 0)
		return false;
	return (flags & F_MAPNEAR) == 0 || here;
}

// Is enough of the map's own rain in the air round the eye? Its drops there, counted now and then; the mean of about two seconds has to
// come to ENOUGH, and once it did, to fall under half of that, so that it does not go on and off at the edge.
struct OwnFalls
{
	static constexpr float ENOUGH = 40.0f;
	double next = 0;
	float mean = 0;
	bool here = false;
	void Count(float drops) // five times a second
	{
		mean += (drops - mean) * 0.15f;
		here = mean >= (here ? ENOUGH * 0.5f : ENOUGH);
	}
};

const int MSG_BYTES = 13;
// h9_weather.amxx sends a 14th byte, the flags past the eighth (F_STORMY); a message of 13 (an older plugin) has none of them.
const int MSG_BYTES_MORE = 14;

// The colours of the fog (the message's last byte; 0: the sky's own), 0 to 255 by day: 1 to 6 those a map can ask for, 7 sand, 10 acid rain.
// 8 and 9 the message does not carry: Decode gives them to a storm and a blizzard that come with the sky's own colour.
const int TINTS = 11;
const int TINT_SAND = 7, TINT_STORM = 8, TINT_BLIZZARD = 9, TINT_ACID = 10;
const float TINT[TINTS][3] = {{0, 0, 0}, {10, 10, 12}, {205, 208, 212}, {70, 95, 150}, {80, 110, 60}, {130, 45, 35}, {110, 85, 55},
	{214, 152, 70}, {112, 118, 126}, {206, 212, 220}, {104, 150, 52}};
// How much of its colour a storm's and a blizzard's fog take; the rest is the sky's.
const float STORM_TINTED = 0.7f, BLIZZARD_TINTED = 0.85f;

// What the weather is, as amounts that can be between two kinds.
struct State
{
	float rain = 0, snow = 0, sand = 0; // 0 to 1
	float cover = 0, fog = 0; // 0 to 1
	float temp = 15;          // degrees Celsius
	float windX = 0, windY = 0; // units a second
	float thunder = 0;        // 0 to 1
	float tint[3] = {0, 0, 0}, tinted = 0; // the fog's given colour, times how much of it is given
	float acid = 0;           // how much of the rain is acid rain, 0 to 1
};

struct Message
{
	State to;
	int kind = CLEAR;
	float seconds = 0; // until it is so
	int flags = F_OFF;
	uint32_t seed = 0;
	float lyingSnow = 0, lyingWater = 0; // on the ground now, 0 to 1
};

inline Message Decode(const unsigned char* b, int size = MSG_BYTES)
{
	Message m;
	const int kind = b[0] < KINDS ? b[0] : CLEAR;
	const float strength = b[1] / 255.0f;
	m.flags = b[8] | (size >= MSG_BYTES_MORE ? b[13] << 8 : 0);
	m.seed = b[9];
	m.seconds = (float)b[7];
	if (m.flags & F_OFF)
		return m;
	m.kind = kind;
	m.lyingSnow = b[10] / 255.0f;
	m.lyingWater = b[11] / 255.0f;
	if (kind >= DRIZZLE && kind <= STORM)
		m.to.rain = strength;
	else if (kind == SANDSTORM)
		m.to.sand = strength;
	else if (kind >= SNOWLIGHT)
		m.to.snow = strength;
	m.to.cover = b[2] / 255.0f;
	m.to.fog = b[3] / 255.0f;
	m.to.temp = (float)b[4] - 64.0f;
	const float speed = b[5] / 255.0f * 320.0f, a = b[6] / 256.0f * 6.2831853f;
	m.to.windX = cosf(a) * speed;
	m.to.windY = sinf(a) * speed;
	m.to.thunder = (m.flags & F_THUNDER) ? 1.0f : 0.0f;
	if ((m.flags & F_ACID) && kind >= DRIZZLE && kind <= STORM)
		m.to.acid = 1;
	int tint = b[12] > 0 && b[12] < TINTS && b[12] != TINT_STORM && b[12] != TINT_BLIZZARD ? b[12] : 0;
	float tinted = 1;
	if (tint == 0 && kind == STORM)
	{
		tint = TINT_STORM; // a grey, wet fog
		tinted = STORM_TINTED;
	}
	else if (tint == 0 && kind == BLIZZARD)
	{
		tint = TINT_BLIZZARD; // a white-grey one
		tinted = BLIZZARD_TINTED;
	}
	if (tint > 0)
	{
		m.to.tinted = tinted;
		for (int i = 0; i < 3; i++)
			m.to.tint[i] = TINT[tint][i] * tinted; // as State keeps it: times how much of it is given
	}
	return m;
}

// The line in the event log as acid rain begins or ends (the flag turns); null: it does not.
inline const char* AcidNotice(int fromFlags, int toFlags)
{
	const bool was = (fromFlags & F_ACID) != 0, is = (toFlags & F_ACID) != 0;
	if (was == is)
		return nullptr;
	return is ? "Acid rain is falling. Stay under a roof." : "The acid rain is stopping.";
}

// 1 rain, 2 snow, 3 sand, 0 nothing that falls or flies
inline int Family(int kind) { return kind == SANDSTORM ? 3 : kind >= SNOWLIGHT ? 2 : kind >= DRIZZLE ? 1 : 0; }

// What a player reads as one kind turns into another; null: nothing.
inline const char* Notice(int from, int to)
{
	if (from == to)
		return nullptr;
	const int was = Family(from), is = Family(to);
	if (is != 0 && is == was && to < from)
		return from == STORM ? "The storm is weakening." : from == BLIZZARD ? "The blizzard is weakening." : is == 1 ? "The rain is easing." : "The snowfall is easing.";
	switch (to)
	{
	case DRIZZLE: return "A light drizzle sets in.";
	case RAIN: return was == 1 ? "The rain is getting heavier." : "Dark clouds gather. It is about to rain.";
	case STORM: return "A storm is brewing.";
	case SNOWLIGHT: return "The first snowflakes are in the air.";
	case SNOW: return was == 2 ? "The snow is getting thicker." : "The air turns cold. It is about to snow.";
	case BLIZZARD: return "A blizzard is brewing.";
	case SANDSTORM: return "A sandstorm is brewing.";
	default: break;
	}
	if (was != 0)
		return was == 1 ? "The rain is stopping." : was == 2 ? "The snowfall is stopping." : "The sandstorm is passing.";
	return to == FOG ? "Fog is rolling in." : to == OVERCAST ? "Clouds are gathering." : from == FOG ? "The fog is lifting." : "The sky is clearing.";
}

// Whether something begins to fall or fly, or turns into a storm: the screen flashes once.
inline bool Flashes(int from, int to)
{
	return Family(to) != 0 && (Family(to) != Family(from) || (to > from && (to == STORM || to == BLIZZARD)));
}

// The flash, 0 to 1, so many seconds after it began: up in a quarter of a second, gone after two and a half.
inline float FlashAt(float t) { return t < 0 || t > 2.5f ? 0.0f : t < 0.25f ? Smooth(0, 0.25f, t) : 1.0f - Smooth(0.25f, 2.5f, t); }

inline State Blend(const State& a, const State& b, float t)
{
	t = Clamp(t, 0.0f, 1.0f);
	State s;
	s.rain = Lerp(a.rain, b.rain, t);
	s.snow = Lerp(a.snow, b.snow, t);
	s.sand = Lerp(a.sand, b.sand, t);
	s.cover = Lerp(a.cover, b.cover, t);
	s.fog = Lerp(a.fog, b.fog, t);
	s.temp = Lerp(a.temp, b.temp, t);
	s.windX = Lerp(a.windX, b.windX, t);
	s.windY = Lerp(a.windY, b.windY, t);
	s.thunder = Lerp(a.thunder, b.thunder, t);
	s.tinted = Lerp(a.tinted, b.tinted, t);
	for (int i = 0; i < 3; i++)
		s.tint[i] = Lerp(a.tint[i], b.tint[i], t);
	s.acid = Lerp(a.acid, b.acid, t);
	return s;
}

// ---- the columns: what is open to the sky round the camera ----------------------------------------------------------------------------------------
//
// The ground round the camera in cells of 64 units. Each knows the height down to which rain falls in it: up to the sky from the camera's height, down to
// the ground; under a roof, what lies over the roof. A cell holds until its turn comes again; a cell under a brush entity that moves, comes or goes
// (a door, a lift, a ship: Brushes below) is found again before the others.

struct Tracer
{
	virtual ~Tracer() {}
	// From a to b: false, nothing in the way; else where it ends. `sky`: what it ends at is the sky. `inside`: it starts in the solid.
	virtual bool Trace(const V3& a, const V3& b, V3& hit, bool& sky, bool& inside) = 0;
	virtual bool Water(const V3& p) = 0;
};

struct Cell
{
	int cx = 0x7fffffff, cy = 0;
	float floor = 0, top = 0; // rain falls between these
	float when = 0;           // the time it was found
	bool open = false;
	bool water = false;       // the floor is the surface of water
	bool stale = false;       // a brush entity over or under it moved: found again before the others, kept as it was till then
};

class Field
{
public:
	static const int N = 32;          // cells a side (a power of two)
	static constexpr float SIZE = 64.0f;
	// How far a column's traces look up for the sky and down for the floor: the whole height of a big world (+-32768). At 8192 the sky of a
	// tall map was out of reach: Rustwater's is 10,240 over a valley floor near 0, so no column of the valley was open and no drop, flake
	// or grain was ever drawn there (only its haze), whatever the weather (client.dll item 280). A trace's length costs next to nothing.
	static constexpr float REACH = 65536.0f;

	void Clear()
	{
		for (Cell& c : m_cell)
			c = Cell();
		m_top = -1e9f;
		m_turn = 0;
		traces = 0;
		if (m_order[1] == 0)
			MakeOrder();
	}

	const Cell* At(float x, float y) const
	{
		const int cx = (int)floorf(x / SIZE), cy = (int)floorf(y / SIZE);
		const Cell& c = m_cell[Index(cx, cy)];
		return c.cx == cx && c.cy == cy ? &c : nullptr;
	}

	// What stood in this box is gone, or is back: its cells are found anew, before all others.
	void Ask(const V3& lo, const V3& hi)
	{
		const int x0 = (int)floorf(lo.x / SIZE), y0 = (int)floorf(lo.y / SIZE);
		const int nx = (int)floorf(hi.x / SIZE) - x0, ny = (int)floorf(hi.y / SIZE) - y0;
		for (int y = 0; y <= ny && y < N; y++)
			for (int x = 0; x <= nx && x < N; x++)
			{
				Cell& c = m_cell[Index(x0 + x, y0 + y)];
				if (c.cx == x0 + x && c.cy == y0 + y)
					c = Cell();
			}
	}

	// Something in this box moved: its cells are found again before the others, and till then say what they said.
	void Again(const V3& lo, const V3& hi)
	{
		const int x0 = (int)floorf(lo.x / SIZE), y0 = (int)floorf(lo.y / SIZE);
		const int x1 = (int)floorf(hi.x / SIZE), y1 = (int)floorf(hi.y / SIZE);
		for (int y = y0; y <= y1 && y < y0 + N; y++)
			for (int x = x0; x <= x1 && x < x0 + N; x++)
			{
				Cell& c = m_cell[Index(x, y)];
				if (c.cx == x && c.cy == y)
					c.stale = true;
			}
	}

	// Finds at most `cells` cells, the unknown and the stale ones nearest to the eye first, then the known ones in turn.
	void Update(const V3& eye, float now, int cells, Tracer& tr)
	{
		const int ex = (int)floorf(eye.x / SIZE), ey = (int)floorf(eye.y / SIZE);
		for (int i = 0; i < N * N && cells > 0; i++)
		{
			const int cx = ex + Off(m_order[i] & 255), cy = ey + Off(m_order[i] >> 8);
			Cell& c = m_cell[Index(cx, cy)];
			if (c.cx == cx && c.cy == cy && !c.stale)
				continue;
			Find(c, cx, cy, eye, now, tr);
			cells--;
		}
		for (; cells > 0; cells--)
		{
			const int o = m_order[m_turn];
			m_turn = (m_turn + 1) % (N * N);
			const int cx = ex + Off(o & 255), cy = ey + Off(o >> 8);
			Find(m_cell[Index(cx, cy)], cx, cy, eye, now, tr);
		}
	}

	// Rain is in the air here.
	// slack: how far under the cell's floor (found at its middle) the ground may lie here: a foot on a ramp, a stair or beside a crate is lower.
	bool Falls(const V3& p, float slack = 0.0f) const
	{
		const Cell* c = At(p.x, p.y);
		return c != nullptr && c->open && p.z + slack > c->floor && p.z < c->top;
	}

	// The same for a drop that is drawn: a cell is found at its middle, so near its edge the cell beyond the edge has to be open too. Beside a wall the
	// strip of half a cell stays empty, and nothing falls on the wall's other side.
	bool Shows(const V3& p, float slack = 0.0f) const
	{
		if (!Falls(p, slack))
			return false;
		const float fx = p.x / SIZE - floorf(p.x / SIZE) - 0.5f, fy = p.y / SIZE - floorf(p.y / SIZE) - 0.5f;
		const float dx = fabsf(fx) < 0.05f ? 0.0f : fx > 0 ? SIZE : -SIZE, dy = fabsf(fy) < 0.05f ? 0.0f : fy > 0 ? SIZE : -SIZE;
		return (dx == 0 || Beyond(p, dx, 0, slack)) && (dy == 0 || Beyond(p, 0, dy, slack)) && (dx == 0 || dy == 0 || Beyond(p, dx, dy, slack));
	}

	// The same for something tall: at this place the rain is in the air between `lo` and `hi`. False: nowhere, or not known yet.
	bool Span(float x, float y, float& lo, float& hi) const
	{
		const float fx = x / SIZE - floorf(x / SIZE) - 0.5f, fy = y / SIZE - floorf(y / SIZE) - 0.5f;
		const float dx = fx > 0 ? SIZE : -SIZE, dy = fy > 0 ? SIZE : -SIZE;
		const Cell* near4[4] = {At(x, y), At(x + dx, y), At(x, y + dy), At(x + dx, y + dy)};
		lo = -1e9f;
		hi = 1e9f;
		for (const Cell* c : near4)
		{
			if (c == nullptr || !c->open)
				return false;
			lo = fmaxf(lo, c->floor);
			hi = fminf(hi, c->top);
		}
		return lo < hi;
	}

	// The i-th cell from the eye outwards, for a field of as many cells.
	int OrderX(int i) const { return Off(m_order[i] & 255); }
	int OrderY(int i) const { return Off(m_order[i] >> 8); }

	// How the rain is heard where no rain is: the way to the nearest place it falls at, and how far under it the ear is.
	struct Near
	{
		bool any = false;
		float dist = 0;  // along the ground
		float under = 0; // the rain ends so far over the ear; 0: it comes down to it
		V3 at;           // in that column, at the height of the ear or as low as the rain gets
	};
	// The nearest `n` columns that are open, nearest first; returns how many.
	int Nearest(const V3& ear, Near* out, int n) const
	{
		const int ex = (int)floorf(ear.x / SIZE), ey = (int)floorf(ear.y / SIZE);
		int got = 0;
		for (int i = 0; i < N * N && got < n; i++)
		{
			const int cx = ex + Off(m_order[i] & 255), cy = ey + Off(m_order[i] >> 8);
			const Cell& c = m_cell[Index(cx, cy)];
			if (c.cx != cx || c.cy != cy || !c.open || c.top < ear.z)
				continue;
			Near& o = out[got++];
			o.any = true;
			const float dx = (cx + 0.5f) * SIZE - ear.x, dy = (cy + 0.5f) * SIZE - ear.y;
			o.dist = sqrtf(dx * dx + dy * dy);
			o.under = c.floor > ear.z ? c.floor - ear.z : 0.0f;
			o.at = V3((cx + 0.5f) * SIZE, (cy + 0.5f) * SIZE, (c.floor + 8.0f > ear.z ? c.floor + 8.0f : ear.z));
		}
		return got;
	}

	int traces = 0; // all so far

private:
	Cell m_cell[N * N];
	int m_order[N * N] = {};
	int m_turn = 0;
	float m_top = -1e9f; // the height of the last sky found

	bool Beyond(const V3& p, float dx, float dy, float slack = 0.0f) const
	{
		const Cell* c = At(p.x + dx, p.y + dy);
		return c == nullptr || (c->open && p.z + slack > c->floor && p.z < c->top);
	}

	static int Index(int cx, int cy) { return (cy & (N - 1)) * N + (cx & (N - 1)); }
	static int Off(int v) { return v - N / 2; }

	void MakeOrder()
	{
		int n = 0;
		for (int y = 0; y < N; y++)
			for (int x = 0; x < N; x++)
				m_order[n++] = x | (y << 8);
		for (int i = 1; i < N * N; i++) // nearest first
		{
			const int o = m_order[i], d = Dist(o);
			int j = i;
			for (; j > 0 && Dist(m_order[j - 1]) > d; j--)
				m_order[j] = m_order[j - 1];
			m_order[j] = o;
		}
	}
	static int Dist(int o) { return Off(o & 255) * Off(o & 255) + Off(o >> 8) * Off(o >> 8); }

	bool Go(Tracer& tr, const V3& a, const V3& b, V3& hit, bool& sky, bool& inside)
	{
		traces++;
		sky = inside = false;
		return tr.Trace(a, b, hit, sky, inside);
	}

	void Ground(Cell& c, const V3& from, Tracer& tr)
	{
		V3 hit;
		bool sky, inside;
		if (!Go(tr, from, V3(from.x, from.y, from.z - REACH), hit, sky, inside) || inside || sky)
		{
			c.floor = from.z - REACH; // nothing under it but the sky
			return;
		}
		c.floor = hit.z;
		if (!tr.Water(V3(hit.x, hit.y, hit.z + 1.0f)))
			return;
		float lo = hit.z + 1.0f, hi = from.z; // the surface lies between the bottom and where the ray began
		if (tr.Water(V3(hit.x, hit.y, hi)))
			return;
		for (int i = 0; i < 12; i++)
		{
			const float mid = (lo + hi) * 0.5f;
			(tr.Water(V3(hit.x, hit.y, mid)) ? lo : hi) = mid;
		}
		c.floor = hi;
		c.water = true;
	}

	void Find(Cell& c, int cx, int cy, const V3& eye, float now, Tracer& tr)
	{
		c = Cell();
		c.cx = cx;
		c.cy = cy;
		c.when = now;
		Look(c, (cx + 0.5f) * SIZE, (cy + 0.5f) * SIZE, eye, tr);
	}

public:
	// Between which heights the rain falls at this place: `open`, `floor`, `top` and `water` of the cell.
	void Look(Cell& c, float x, float y, const V3& eye, Tracer& tr)
	{
		V3 hit;
		bool sky = false, inside = false, hitAny = false;
		float ceiling = eye.z;
		for (float up : {0.0f, 96.0f}) // from the height of the eye; in a hill or a wall there, from a little higher
		{
			const V3 a(x, y, eye.z + up);
			hitAny = Go(tr, a, V3(x, y, a.z + REACH), hit, sky, inside);
			if (inside)
				continue;
			if (!hitAny)
				return; // no end over it: not a place of this map
			if (sky)
			{
				c.open = true;
				c.top = hit.z;
				m_top = hit.z;
				Ground(c, a, tr);
				return;
			}
			ceiling = hit.z;
			break;
		}
		// A roof, or the solid: what falls on top of it, from the height of the sky as it was last seen.
		if (m_top < ceiling + 16.0f)
			return;
		V3 a(x, y, m_top - 4.0f);
		hitAny = Go(tr, a, V3(x, y, a.z + REACH), hit, sky, inside);
		if (inside)
			return;
		if (!hitAny || !sky || hit.z - a.z < 1.0f)
		{
			// The sky is lower here and this began in it: from its underside, if that is over the roof.
			if (!Go(tr, a, V3(x, y, ceiling), hit, sky, inside) || inside || !sky)
				return;
			a.z = hit.z - 6.0f;
			if (a.z < ceiling + 16.0f || !Go(tr, a, V3(x, y, a.z + REACH), hit, sky, inside) || inside || !sky || hit.z - a.z < 1.0f)
				return;
		}
		c.top = hit.z;
		c.open = true;
		Ground(c, a, tr);
		// Nothing falls below the roof the eye saw: a line from up there that goes through it (a door the engine's list left out, the sky
		// under it) ends on it.
		if (c.floor < ceiling)
		{
			c.floor = ceiling;
			c.water = false;
		}
	}
};

// ---- brush entities: doors, trains, walls, ships ----------------------------------------------------------------------------------------------------
//
// The engine's traces meet the brush entities of its physents list, and that list holds at most 600 less the player slots, in the order of the
// entities' numbers: on a map with more solid brush entities in view than that (the hive has 698 before its bay gates, entities 1851 to 1858) the last
// ones are left out, and the rain fell through a closed roof door. So the weather keeps its own list, traces each line against those of them whose box
// it crosses, and has the columns under one that moves, comes or goes found again: while it moves at most every AGAIN seconds, and once as it stops.

struct Brush
{
	int index = 0; // the entity's number
	V3 lo, hi;     // its box in the world
};

// The line from a to b crosses the box (a little larger: the trace finds what is in it).
inline bool Crosses(const Brush& br, const V3& a, const V3& b)
{
	float t0 = 0, t1 = 1;
	const float A[3] = {a.x, a.y, a.z}, D[3] = {b.x - a.x, b.y - a.y, b.z - a.z};
	const float LO[3] = {br.lo.x - 1, br.lo.y - 1, br.lo.z - 1}, HI[3] = {br.hi.x + 1, br.hi.y + 1, br.hi.z + 1};
	for (int k = 0; k < 3; k++)
	{
		if (fabsf(D[k]) < 1e-6f)
		{
			if (A[k] < LO[k] || A[k] > HI[k])
				return false;
			continue;
		}
		float u = (LO[k] - A[k]) / D[k], v = (HI[k] - A[k]) / D[k];
		if (u > v)
		{
			const float s = u;
			u = v;
			v = s;
		}
		t0 = u > t0 ? u : t0;
		t1 = v < t1 ? v : t1;
		if (t0 > t1)
			return false;
	}
	return true;
}

// What the world gave for a line from a to b (`frac`, 1: nothing in the way; `inside`), made nearer by the brushes of the list it crosses. `model(br, frac,
// inside)` traces one of them. Returns the place in the list of the one it ends at, -1: the world's answer stands.
template <class M>
int NearestBrush(const std::vector<Brush>& list, const V3& a, const V3& b, float& frac, bool& inside, M model)
{
	int which = -1;
	for (size_t i = 0; i < list.size() && !inside; i++)
	{
		if (!Crosses(list[i], a, b))
			continue;
		float f = 1;
		bool in = false;
		model(list[i], f, in);
		if (in)
		{
			inside = true;
			frac = 0;
			return (int)i;
		}
		if (f < frac)
		{
			frac = f;
			which = (int)i;
		}
	}
	return which;
}

class Brushes
{
public:
	static constexpr float AGAIN = 0.3f;  // seconds between the columns under a moving one being found again
	static constexpr float NEAR = 4096.0f; // along the ground from the eye: further ones are left out of the list

	void Clear()
	{
		m_seen.clear();
		m_list.clear();
		m_frame = 0;
	}

	// A frame begins: the brush entities seen in it are given with Note, then Moved.
	void Begin(const V3& eye)
	{
		m_list.clear();
		m_frame++;
		m_eye = eye;
	}

	// One solid brush entity of the frame: its number, its box in the world, where it stands and how it is turned.
	void Note(int index, const V3& lo, const V3& hi, const V3& origin, const V3& angles)
	{
		if (index <= 0 || index > 65535 || lo.x > m_eye.x + NEAR || hi.x < m_eye.x - NEAR || lo.y > m_eye.y + NEAR || hi.y < m_eye.y - NEAR)
			return;
		if ((size_t)index >= m_seen.size())
			m_seen.resize(index + 64);
		Seen& s = m_seen[index];
		s.frame = m_frame;
		s.nowLo = lo;
		s.nowHi = hi;
		s.same = s.known && Near(s.origin, origin) && Near(s.angles, angles);
		s.origin = origin;
		s.angles = angles;
		Brush b;
		b.index = index;
		b.lo = lo;
		b.hi = hi;
		m_list.push_back(b);
	}

	// The boxes whose columns are to be found again, given to `again(lo, hi)`.
	template <class F>
	void Moved(float now, F again)
	{
		for (Seen& s : m_seen)
		{
			if (!s.known && s.frame != m_frame)
				continue;
			if (s.frame != m_frame) // gone
			{
				again(s.askLo, s.askHi);
				s = Seen();
				continue;
			}
			if (!s.known) // come
			{
				s.known = true;
				Ask(s, now, again);
				continue;
			}
			if (!s.same)
			{
				s.moving = true;
				if (now - s.askAt >= AGAIN || now < s.askAt)
					Ask(s, now, again);
			}
			else if (s.moving) // it has stopped
			{
				s.moving = false;
				Ask(s, now, again);
			}
		}
	}

	const std::vector<Brush>& List() const { return m_list; }

private:
	struct Seen
	{
		int frame = -1;
		bool known = false, same = false, moving = false;
		V3 origin, angles, nowLo, nowHi;
		V3 askLo, askHi; // its box when its columns were last found again
		float askAt = -1;
	};
	std::vector<Seen> m_seen; // by the entity's number
	std::vector<Brush> m_list;
	int m_frame = 0;
	V3 m_eye;

	static bool Near(const V3& a, const V3& b) { return fabsf(a.x - b.x) < 0.05f && fabsf(a.y - b.y) < 0.05f && fabsf(a.z - b.z) < 0.05f; }

	// Where it was and where it is now.
	template <class F>
	static void Ask(Seen& s, float now, F again)
	{
		V3 lo = s.nowLo, hi = s.nowHi;
		if (s.askAt >= 0)
		{
			lo = V3(fminf(lo.x, s.askLo.x), fminf(lo.y, s.askLo.y), fminf(lo.z, s.askLo.z));
			hi = V3(fmaxf(hi.x, s.askHi.x), fmaxf(hi.y, s.askHi.y), fmaxf(hi.z, s.askHi.z));
		}
		again(lo, hi);
		s.askLo = s.nowLo;
		s.askHi = s.nowHi;
		s.askAt = now;
	}
};

// Further away than the field reaches: one place in each square of FAR_SIZE, good for a picture of rain FAR_WIDE to each side whichever way it is turned.
const float FAR_SIZE = 192.0f, FAR_WIDE = 80.0f;

class FarField
{
public:
	static const int N = Field::N;

	void Clear()
	{
		for (Cell& c : m_cell)
			c = Cell();
		m_turn = 0;
	}

	// As Field::Again: the squares round this box.
	void Again(const V3& lo, const V3& hi)
	{
		const int x0 = (int)floorf((lo.x - FAR_WIDE) / FAR_SIZE), y0 = (int)floorf((lo.y - FAR_WIDE) / FAR_SIZE);
		const int x1 = (int)floorf((hi.x + FAR_WIDE) / FAR_SIZE), y1 = (int)floorf((hi.y + FAR_WIDE) / FAR_SIZE);
		for (int y = y0; y <= y1 && y < y0 + N; y++)
			for (int x = x0; x <= x1 && x < x0 + N; x++)
			{
				Cell& c = m_cell[Index(x, y)];
				if (c.cx == x && c.cy == y)
					c.stale = true;
			}
	}

	// As Field::Update. A square with a part that has no sky over it is left out.
	void Update(const V3& eye, float now, int cells, Field& field, Tracer& tr)
	{
		const int ex = (int)floorf(eye.x / FAR_SIZE), ey = (int)floorf(eye.y / FAR_SIZE);
		for (int i = 0; i < N * N && cells > 0; i++)
		{
			const int cx = ex + field.OrderX(i), cy = ey + field.OrderY(i);
			const Cell& c = m_cell[Index(cx, cy)];
			if (c.cx == cx && c.cy == cy && !c.stale)
				continue;
			Find(cx, cy, eye, now, field, tr);
			cells--;
		}
		for (; cells > 0; cells--)
		{
			const int i = m_turn;
			m_turn = (m_turn + 1) % (N * N);
			Find(ex + field.OrderX(i), ey + field.OrderY(i), eye, now, field, tr);
		}
	}

	// The i-th square from the eye outwards: its place, and the heights the rain is in the air between. False: none there.
	bool Place(int i, const V3& eye, const Field& field, V3& at, float& lo, float& hi) const
	{
		const int cx = (int)floorf(eye.x / FAR_SIZE) + field.OrderX(i), cy = (int)floorf(eye.y / FAR_SIZE) + field.OrderY(i);
		const Cell& c = m_cell[Index(cx, cy)];
		if (c.cx != cx || c.cy != cy || !c.open)
			return false;
		at = Middle(cx, cy);
		lo = c.floor;
		hi = c.top;
		return true;
	}

private:
	Cell m_cell[N * N];
	int m_turn = 0;

	static int Index(int cx, int cy) { return (cy & (N - 1)) * N + (cx & (N - 1)); }
	static V3 Middle(int cx, int cy) // not in rows
	{
		return V3((cx + 0.5f) * FAR_SIZE + 60.0f * (Rand(0x77u, (uint32_t)cx, (uint32_t)cy) - 0.5f), (cy + 0.5f) * FAR_SIZE + 60.0f * (Rand(0x78u, (uint32_t)cx, (uint32_t)cy) - 0.5f), 0);
	}

	void Find(int cx, int cy, const V3& eye, float now, Field& field, Tracer& tr)
	{
		Cell& c = m_cell[Index(cx, cy)];
		c = Cell();
		c.cx = cx;
		c.cy = cy;
		c.when = now;
		const V3 m = Middle(cx, cy);
		float lo = -1e9f, hi = 1e9f;
		for (int i = 0; i < 5; i++)
		{
			const float d = i == 4 ? 0.0f : FAR_WIDE * 0.8f;
			Cell one;
			field.Look(one, m.x + (i & 1 ? d : -d), m.y + (i & 2 ? d : -d), eye, tr);
			if (!one.open)
				return;
			lo = fmaxf(lo, one.floor);
			hi = fminf(hi, one.top);
		}
		c.open = lo < hi;
		c.floor = lo;
		c.top = hi;
	}
};

// ---- the drops and flakes: from a seed and the time -------------------------------------------------------------------------------------------------
//
// Each has a place in a box round the eye that is laid out again and again through the world: as the eye moves, what leaves on one side comes in on the
// other, and nothing moves with the camera. Each time one has fallen through the box it starts at another place. Nothing is kept from frame to frame.

struct Fall
{
	float half;         // half the box's sides
	float below, above; // how far it goes under and over the eye
	float speed;        // units a second, down
	float spread;       // how much the speed differs between them, 0 to 1
	float sway;         // units to the side and back
};

struct Drop
{
	V3 pos;
	float speed;
	uint32_t rnd;
};

inline float Wrap(float v, float lo, float size)
{
	return v - size * floorf((v - lo) / size);
}

// `t`: seconds of falling so far; `windX`, `windY`: how far the wind has carried the air so far, in units.
inline Drop DropAt(const Fall& f, uint32_t seed, uint32_t i, double t, double windX, double windY, const V3& eye)
{
	Drop d;
	const double height = f.below + f.above, size = 2.0 * f.half;
	d.speed = f.speed * (1.0f + f.spread * (Rand(seed, i, 1) - 0.5f));
	const double z = (double)Rand(seed, i, 2) * height - (double)d.speed * t, lo = (double)eye.z - f.below;
	const double pass = floor((z - lo) / height);
	d.pos.z = (float)(z - pass * height);
	const uint32_t n = (uint32_t)(int64_t)pass;
	d.rnd = Hash(seed, i, n);
	double x = (double)Rand(seed ^ 0x51u, i, n) * size + fmod(windX, size), y = (double)Rand(seed ^ 0xa7u, i, n) * size + fmod(windY, size);
	if (f.sway > 0.0f)
	{
		const double ph = Rand(seed, i, 3) * 6.2831853;
		x += f.sway * sin(t * 1.3 + ph);
		y += f.sway * cos(t * 1.05 + ph);
	}
	d.pos.x = (float)(x - size * floor((x - (eye.x - f.half)) / size));
	d.pos.y = (float)(y - size * floor((y - (eye.y - f.half)) / size));
	return d;
}

// How many are drawn: never more than `most`.
inline int Count(int most, float amount, int level)
{
	if (level <= 0 || !(amount > 0.0f))
		return 0;
	const float n = (float)most * Clamp(amount, 0.0f, 1.0f) * (level == 1 ? 0.3f : 1.0f);
	return n < 1.0f ? 1 : (int)n;
}

// ---- how rain reads -----------------------------------------------------------------------------------------------------------------------------------
//
// Rain is drawn as alpha-blended streaks, so one colour cannot show on every sky: a light grey-blue is lost on a bright one and a dark one on a dark
// one. The streaks take a light tone under a dark horizon and a darker one under a bright one (`lum`, the horizon's light 0 to 255), and acid rain's the
// same in green; that is the whole of the lift for a drizzle and for rain. A storm (RainHeavy: from rain 0.6 to 1) is heavier: more and a little
// longer, thicker streaks, stronger splashes and lens drops, a louder downpour, a darker fog. None of it in a match, where the rain is never denser or
// brighter than it was (RAIN_OLD_MAX). Everything here is what tests/weather_calc_test.cpp runs.
const int RAIN_OLD_MAX = 650;  // the streaks a frame before the storm's extra: a match never draws more
const int RAIN_MAX = 750;      // ... and at the most in a storm out of a match

inline float RainHeavy(float rain) { return Smooth(0.6f, 1.0f, Clamp(rain, 0.0f, 1.0f)); }

inline void RainTone(float lum, float acid, float c[3])
{
	static const float LIGHT[3] = {0.58f, 0.66f, 0.78f}, DARK[3] = {0.30f, 0.37f, 0.47f}, LIGHT_ACID[3] = {0.46f, 0.68f, 0.32f}, DARK_ACID[3] = {0.16f, 0.32f, 0.10f};
	const float k = Smooth(120.0f, 175.0f, lum), g = 0.7f * Clamp(acid, 0.0f, 1.0f);
	for (int i = 0; i < 3; i++)
		c[i] = Lerp(Lerp(LIGHT[i], DARK[i], k), Lerp(LIGHT_ACID[i], DARK_ACID[i], k), g);
}
// What a drop or a flake is seen against: the sky's horizon over the eye, the ground under it. `up`: the height of the way to it over its length;
// sky, ground: how bright each is, 0 to 255 (ground under 0: not known, the sky counts). On a wide open map half the view is ground, and drops
// that took their shade from the sky alone were pale on Rustwater's bright sand (client.dll item 414).
inline float Behind(float sky, float ground, float up)
{
	return ground < 0.0f ? sky : Lerp(ground, sky, Smooth(-0.12f, 0.02f, up));
}
// A flake's brightness before that, 0 to 255: always well apart from it, brighter on what is dark and a soft grey on what is bright. The horizon's own
// half as bright again left them nearly black on New Byzantium's night fog.
inline float FlakeLum(float behind)
{
	const float b = Clamp(behind, 0.0f, 255.0f);
	return Lerp(fmaxf(1.5f * b + 22.0f, b + 80.0f), b - 85.0f, Smooth(130.0f, 165.0f, b));
}
// How much a drop is seen against ground that is bright, 0 to 1: nothing over the horizon.
inline float BrightGround(float behind, float up) { return Smooth(120.0f, 175.0f, behind) * (1.0f - Smooth(-0.12f, 0.02f, up)); }
// How far a streak goes to its tone before the ground: as RainMix over the horizon, more on ground that is bright.
inline float RainMixBehind(float mix, float behind, float up)
{
	return Lerp(mix, fmaxf(mix, 0.95f), BrightGround(behind, up));
}
// A streak there is less see-through and a little wider: a dark line on sand shows less than a pale one on a dark wall.
inline float RainAlphaBehind(float alpha, float behind, float up) { return fminf(0.9f, alpha * (1.0f + 0.7f * BrightGround(behind, up))); }
inline float RainWidthBehind(float behind, float up) { return 1.0f + 0.3f * BrightGround(behind, up); }
// How far the streak's colour goes from the sky's own light to the tone: 0.5 in a drizzle, down to 0.3 for rain at 0.6 (a slight lift, close to the old look),
// back to 0.5 as the storm comes in (RainHeavy); acid rain 0.15 more, to keep its green.
inline float RainMix(float rain, float acid)
{
	const float r = Clamp(rain, 0.0f, 1.0f);
	return Lerp(0.5f, 0.3f, Smooth(0.25f, 0.6f, r)) + 0.2f * RainHeavy(r) + 0.15f * Clamp(acid, 0.0f, 1.0f);
}

// How many of RAIN_MAX are drawn: the old share (0.12 to 1 of RAIN_OLD_MAX) for a drizzle and for rain, and up to all of RAIN_MAX in a storm.
inline float RainShare(float rain, bool match)
{
	const float old = (0.12f + 0.88f * Clamp(rain, 0.0f, 1.0f)) * (float)RAIN_OLD_MAX / (float)RAIN_MAX;
	return match ? old : old * Lerp(1.0f, (float)RAIN_MAX / (float)RAIN_OLD_MAX, RainHeavy(rain));
}
// A streak's alpha before the distance and the edge of the field: 0.42 as it was, a little more in a storm; `bright` is cl_h9_weather_rain's 0.5 to 1.5.
inline float RainAlpha(float rain, bool match, float bright)
{
	return fminf(0.9f, (0.42f + (match ? 0.0f : 0.08f * RainHeavy(rain))) * Clamp(bright, 0.5f, 1.5f));
}
// A streak's length as a share of its fall in a second: as it was, a little longer in a storm. Its half width at `dist` units: as it was, thicker in a storm.
inline float RainLength(float rain, bool match) { return 0.018f + 0.012f * Clamp(rain, 0.0f, 1.0f) + (match ? 0.0f : 0.006f * RainHeavy(rain)); }
inline float RainWidth(float dist, float rain, bool match, float bright)
{
	return (0.35f + dist * 0.0011f) * (1.0f + (match ? 0.0f : 0.2f * RainHeavy(rain))) * (0.8f + 0.2f * Clamp(bright, 0.5f, 1.5f));
}
// How much more the far sheets show in a storm, and the lens takes, and the splashes show; 1 for rain.
inline float RainSheets(float rain, bool match) { return match ? 1.0f : 1.0f + 0.35f * RainHeavy(rain); }
inline float RainLens(float rain) { return 1.0f + 0.5f * RainHeavy(rain); }
inline float RainSplashAlpha(float rain) { return 0.15f * RainHeavy(rain); }
// Splashes of drops that land round the player, a second (SPLASH_BIRTHS at most a frame); a storm's more, and as far back as `RainSplashBack` units behind.
inline float RainSplashRate(float rain, int level) { return rain > 0.02f ? 170.0f * Clamp(rain, 0.0f, 1.0f) * (1.0f + 0.5f * RainHeavy(rain)) * (level == 1 ? 0.3f : 1.0f) : 0.0f; }
inline float RainSplashBack(float rain) { return 140.0f * RainHeavy(rain); }
// The rain's loops: the lighter one's level as it was; the heavy one's gain 0.65, up to 0.9 in a storm.
inline float RainLight(float rain) { return rain > 0 ? 0.15f + 0.5f * Smooth(0, 0.6f, rain) : 0.0f; }
inline float RainHeavyGain(float rain) { return 0.65f + 0.25f * RainHeavy(rain); }
// The fog's colour in rain, nudged to a cool grey-blue and darker in a storm (acid rain keeps its own green: `acid` 1 leaves the nudge out).
inline void RainFog(float rain, float acid, float c[3])
{
	const float k = Clamp(rain, 0.0f, 1.0f) * (1.0f - Clamp(acid, 0.0f, 1.0f)), dark = 1.0f - 0.12f * RainHeavy(rain);
	c[0] *= 1.0f - 0.07f * k;
	c[1] *= 1.0f - 0.01f * k;
	c[2] *= 1.0f + 0.08f * k;
	for (int i = 0; i < 3; i++)
		c[i] = Clamp(c[i] * dark, 0.0f, 255.0f);
}

// ---- the fog ----------------------------------------------------------------------------------------------------------------------------------------
//
// Linear fog: nothing up to `start`, all of it at `end`, and between them so much a unit (its density). Two fogs are put together by density, so that the
// map's own is untouched when the weather has none.

struct FogLine
{
	float color[3] = {0, 0, 0}; // 0 to 255
	float start = 0, end = 0;   // end <= start: none
	bool On() const { return end > start; }
	float At(float dist) const { return On() ? Clamp((dist - start) / (end - start), 0.0f, 1.0f) : 0.0f; }
};

// amount 0 to 1 (the message's fog: 0.8 for fog, about 0.3 for rain, 0.58 a storm, 0.95 a blizzard). Out of a match it is round the player
// himself: FOG_NEAR times the amount of it already at his eye, thickening by the amount every FOG_SPAN units (a linear fog whose start lies
// behind the eye), never faster than all of it over FOG_NEAREST. At its thickest 30 percent at the eye, 45 at 200 units, 84 at 700, all at 910;
// fog 24, 36 and 67 percent, a storm 17, 26 and 48, rain 9, 14 and 25. Nobody close by is hidden: at 100 units at most two fifths. `sand`: how much
// of a sandstorm it is, 0 to 1; out of a match that is a tenth thicker. In a match: none nearer than 200 units, a fifth as thick, sand no thicker.
// stormy (F_STORMY, Strategy): in a match the sandstorm's fog runs from MATCH_FOG_SPAN / amount toward STORMY_FOG_SPAN as the sand comes in, so at
// its height all of it is reached at about 2,000 units (a player is seen at 1,500 to 2,500), whatever the fog amount; other weather is a match's.
const float FOG_NEAR = 0.30f, FOG_SPAN = 1300.0f, FOG_NEAREST = 1200.0f, MATCH_FOG_START = 200.0f, MATCH_FOG_SPAN = 6000.0f, STORMY_FOG_SPAN = 1800.0f;
inline FogLine WeatherFog(float amount, bool match, const float color[3], float sand = 0, bool stormy = false)
{
	FogLine f;
	const float thick = Clamp(amount, 0.0f, 1.0f) * (match ? 1.0f : 1.0f + 0.1f * Clamp(sand, 0.0f, 1.0f));
	if (thick < 0.02f)
		return f;
	if (match)
	{
		f.start = MATCH_FOG_START;
		f.end = f.start + MATCH_FOG_SPAN / thick;
		if (stormy && sand > 0.0f)
			f.end = f.start + Lerp(MATCH_FOG_SPAN / thick, STORMY_FOG_SPAN, Clamp(sand, 0.0f, 1.0f));
	}
	else
	{
		const float slope = fminf(thick / FOG_SPAN, 1.0f / FOG_NEAREST), near = FOG_NEAR * fminf(thick, 1.0f);
		f.start = -near / slope;
		f.end = f.start + 1.0f / slope;
	}
	for (int i = 0; i < 3; i++)
		f.color[i] = color[i];
	return f;
}

// The sky's fog colour `c` (its light: `light`, 0 to 255) with the colour the map gives; darker under a dark sky.
inline void Tint(const State& s, float light, float c[3])
{
	const float day = Clamp(light / 130.0f, 0.2f, 1.0f);
	for (int i = 0; i < 3; i++)
		c[i] = c[i] * (1.0f - s.tinted) + s.tint[i] * day;
}

inline FogLine Both(const FogLine& a, const FogLine& b)
{
	if (!a.On())
		return b;
	if (!b.On())
		return a;
	const float da = 1.0f / (a.end - a.start), db = 1.0f / (b.end - b.start), k = db / (da + db);
	FogLine f;
	f.start = Lerp(a.start, b.start, k);
	f.end = f.start + 1.0f / (da + db);
	for (int i = 0; i < 3; i++)
		f.color[i] = Lerp(a.color[i], b.color[i], k);
	return f;
}

// How much of the weather's fog a map gets by the share of its places that are under the sky: none where it is mostly indoors.
inline float FogShare(float openShare) { return Smooth(0.06f, 0.18f, openShare); }

// How much of the weather's fog is seen from here: all of it out under the sky, a light haze at most under a roof or a closed door (the columns say
// which, doors and ships among them). `exposed` 0 to 1 (h9_weather.cpp: s_exposed). It was 0.4 indoors, and a closed hangar stood in thick fog.
const float FOG_INDOORS = 0.12f;
const float FOG_SECONDS = 1.2f; // the fog comes in or thins out over about so long: a door that opens, a step out
inline float FogOpen(float exposed) { return Lerp(FOG_INDOORS, 1.0f, Clamp(exposed, 0.0f, 1.0f)); }
inline float Toward(float v, float to, float dt, float seconds) { return v + (to - v) * Clamp(dt / seconds, 0.0f, 1.0f); }

// ---- the clouds -------------------------------------------------------------------------------------------------------------------------------------

inline float Noise(float x, float y, uint32_t seed)
{
	const float fx = floorf(x), fy = floorf(y);
	const uint32_t ix = (uint32_t)(int32_t)fx, iy = (uint32_t)(int32_t)fy;
	const float tx = Smooth(0, 1, x - fx), ty = Smooth(0, 1, y - fy);
	return Lerp(Lerp(Rand(ix, iy, seed), Rand(ix + 1, iy, seed), tx), Lerp(Rand(ix, iy + 1, seed), Rand(ix + 1, iy + 1, seed), tx), ty);
}

// How thick the clouds are, 0 to 1, at a place of the cloud sheet: patches with gaps while the cover is thin, closed when it is full.
inline float Cloud(float x, float y, float cover, uint32_t seed)
{
	const float n = 0.62f * Noise(x, y, seed) + 0.38f * Noise(x * 2.3f + 7.0f, y * 2.3f + 3.0f, seed + 1);
	const float edge = 1.0f - 1.25f * Clamp(cover, 0.0f, 1.0f);
	return cover <= 0.01f ? 0.0f : Smooth(edge - 0.08f, edge + 0.32f, n);
}

// ---- thunder ----------------------------------------------------------------------------------------------------------------------------------------

// The flash of the stretch of 24 seconds that `t` is in, the same for everybody: false for none.
inline bool Thunder(uint32_t seed, double t, double& flash, float& delay, float& loud, int& which)
{
	const uint32_t n = (uint32_t)(int64_t)floor(t / 24.0);
	if (Rand(seed ^ 0x77u, n, 1) > 0.6f)
		return false;
	flash = n * 24.0 + 2.0 + 18.0 * Rand(seed ^ 0x77u, n, 2);
	delay = 1.5f + 5.0f * Rand(seed ^ 0x77u, n, 3); // it is far away
	loud = 0.75f - 0.07f * delay;
	which = (int)(Hash(seed, n, 4) % 3u) + 1;
	return true;
}

// ---- the breath ---------------------------------------------------------------------------------------------------------------------------------------

// How well it shows: not at all from 8 degrees up, fully from 1 degree down.
inline float BreathAt(float temp) { return 1.0f - Smooth(1.0f, 8.0f, temp); }

// Seconds between two breaths: slow at rest, quick at a run.
inline float BreathEvery(float speed) { return Lerp(3.6f, 1.7f, Clamp(speed / 260.0f, 0.0f, 1.0f)); }

// ---- a picture's colour ---------------------------------------------------------------------------------------------------------------------------------

// The average of the rows from `from` to `to` (0 the top, 1 the bottom) of a .tga of 24 or 32 bits, plain or packed. False: not such a file.
inline bool TgaBand(const unsigned char* d, size_t size, float from, float to, float rgb[3])
{
	if (size < 18 || (d[2] != 2 && d[2] != 10) || (d[16] != 24 && d[16] != 32))
		return false;
	const int w = d[12] | d[13] << 8, h = d[14] | d[15] << 8, bytes = d[16] / 8;
	size_t at = 18 + (size_t)d[0] + (d[1] ? (size_t)(d[5] | d[6] << 8) * ((d[7] + 7) / 8) : 0);
	const bool topDown = (d[17] & 32) != 0;
	const int first = (int)(from * h), last = (int)(to * h);
	double sum[3] = {0, 0, 0}, n = 0;
	int run = 0;
	bool same = false;
	unsigned char px[4] = {0, 0, 0, 0};
	for (int i = 0; i < w * h; i++)
	{
		if (d[2] == 10 && run == 0)
		{
			if (at >= size)
				return false;
			same = (d[at] & 128) != 0;
			run = (d[at++] & 127) + 1;
			if (same)
			{
				if (at + bytes > size)
					return false;
				memcpy(px, d + at, bytes);
				at += bytes;
			}
		}
		if (d[2] == 2 || !same)
		{
			if (at + bytes > size)
				return false;
			memcpy(px, d + at, bytes);
			at += bytes;
		}
		if (run > 0)
			run--;
		const int row = topDown ? i / w : h - 1 - i / w;
		if (row >= first && row < last)
		{
			for (int k = 0; k < 3; k++)
				sum[k] += px[2 - k];
			n++;
		}
	}
	if (!(n > 0))
		return false;
	for (int k = 0; k < 3; k++)
		rgb[k] = (float)(sum[k] / n);
	return true;
}

} // namespace wx
