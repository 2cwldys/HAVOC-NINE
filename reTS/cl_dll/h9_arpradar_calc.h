// ---- H9 radar of Roleplay and Adventure: the rules, with no engine (tests/arpradar_test.cpp) ----------------------------------------------
// The feed of the server's ARP_H9Radar, the levels of a map whose places lie over one another (gfx/overviews/<map>.lvl, tools\radar_maker), which
// of them the player is on, and where the radar and the weapon bar stand. docs\ARP_RADAR.txt.
#pragma once

#include <math.h>
#include <string.h>
#include <vector>

namespace h9arpr
{
// ---- the feed: H9Radar ----------------------------------------------------------------------------------------------------------------------
//   byte flags (1 the first part, 2 the last), byte how many, and for each: byte kind, byte the player's slot (0 no player), short x / 4, short y / 4,
//   short z / 4, byte the way he looks (0 to 255 for 0 to 360 degrees)
enum Kind
{
	KIND_SQUAD,    // of his squad
	KIND_MATE,     // of his faction
	KIND_SOLDIER,  // a soldier of his side
	KIND_KNOWN,    // somebody he has greeted
	KIND_STRANGER,
	KIND_ENEMY,
	KIND_FOE,      // a soldier of another side
	KIND_MONSTER,
	KINDS
};
const int BLIPS_MAX = 64;
const float FEED_LIFE = 3.0f;  // seconds without a word from the server: no radar
const float FLOOR_APART = 112.0f; // this much higher or lower is another floor

struct Blip
{
	int kind, player;
	float x, y, z, yaw;
};

struct Feed
{
	Blip blips[BLIPS_MAX], next[BLIPS_MAX];
	int n = 0, nNext = -1; // nNext -1: no first part has come
	float at = -100.0f;    // when the last whole one came

	void Clear() { *this = Feed(); }
	bool Live(float now) const { return at <= now + 0.5f && now - at < FEED_LIFE; }

	// One message. False when it cannot be read: nothing of it counts then.
	bool Apply(const unsigned char* p, int size, float now)
	{
		if (size < 2)
			return false;
		const int flags = p[0], count = p[1];
		if (size < 2 + count * 9)
		{
			nNext = -1;
			return false;
		}
		if (flags & 1)
			nNext = 0;
		if (nNext < 0)
			return false; // the first part was lost
		auto num = [](const unsigned char* q) { return (float)(short)(q[0] | (q[1] << 8)) * 4.0f; };
		for (int i = 0; i < count; i++)
		{
			const unsigned char* q = p + 2 + i * 9;
			if (q[0] >= KINDS || nNext >= BLIPS_MAX)
				continue;
			next[nNext++] = {q[0], q[1], num(q + 2), num(q + 4), num(q + 6), q[8] * 360.0f / 256.0f};
		}
		if (flags & 2)
		{
			memcpy(blips, next, sizeof(Blip) * nNext);
			n = nNext;
			nNext = -1;
			at = now;
		}
		return true;
	}
};

// ---- the levels: <map>.lvl (tools\radar_maker\core\levels.py encode) --------------------------------------------------------------------------
const int LEVELS_MAX = 32; // the tool's MOST
const int GRID_MAX = 512;

struct Levels
{
	int count = 0, grid = 0;           // 0: the map has one picture
	std::vector<unsigned char> data;
	std::vector<int> row;              // where each cell begins in data

	void Clear()
	{
		count = grid = 0;
		data.clear();
		row.clear();
	}
	bool Load(const unsigned char* p, int size)
	{
		Clear();
		if (size < 12 || memcmp(p, "H9LV", 4) != 0)
			return false;
		auto word = [&](int o) { return p[o] | (p[o + 1] << 8); };
		const int ver = word(4), n = word(6), g = word(8);
		if (ver != 1 || n < 1 || n > LEVELS_MAX || g < 1 || g > GRID_MAX)
			return false;
		int o = 12 + 4 * n;
		std::vector<int> at((size_t)g * g);
		for (int c = 0; c < g * g; c++)
		{
			if (o >= size || o + 1 + 3 * p[o] > size)
				return false;
			at[c] = o;
			o += 1 + 3 * p[o];
		}
		if (o != size)
			return false;
		count = n;
		grid = g;
		data.assign(p, p + size);
		row.swap(at);
		return true;
	}
	// The level under feet at height z, at the picture's u and v (0 to 1 from its top left corner): the highest floor not over the feet (a step of 40
	// allowed), else the lowest; -1 where nobody can stand. The tool does the same (levels.py pick).
	int At(float u, float v, float z) const
	{
		const int i = (int)floorf(u * grid), j = (int)floorf(v * grid);
		if (!count || i < 0 || j < 0 || i >= grid || j >= grid)
			return -1;
		const unsigned char* q = &data[row[j * grid + i]];
		int best = -1, low = -1;
		float bestZ = 0, lowZ = 0;
		for (int k = 0; k < q[0]; k++)
		{
			const float h = (float)(short)(q[1 + k * 3] | (q[2 + k * 3] << 8)) * 4.0f;
			const int l = q[3 + k * 3];
			if (l >= count)
				continue;
			if (h <= z + 40.0f && (best < 0 || h > bestZ))
				best = l, bestZ = h;
			if (low < 0 || h < lowZ)
				low = l, lowZ = h;
		}
		return best >= 0 ? best : low;
	}
};

// Which level's picture is shown: a level counts once the player has been on it for HOLD, so a stair does not flicker, and the pictures fade over.
struct Shown
{
	static constexpr float HOLD = 0.35f, FADE = 0.35f;
	int level = -1, was = -1; // -1: the map's one picture
	int wish = -1;
	float since = 0, turned = -10.0f;
	bool started = false;

	void Clear() { *this = Shown(); }
	void See(int at, float now)
	{
		if (at < 0)
		{
			wish = level; // in the air over nothing, in a wall: as it was
			return;
		}
		if (!started)
		{
			started = true;
			level = was = wish = at;
			return;
		}
		if (at != wish)
			wish = at, since = now;
		if (now < since)
			since = now;
		if (wish != level && now - since >= HOLD)
			was = level, level = wish, turned = now;
	}
	// How much of `level` lies over `was`, 0 to 1
	float Mix(float now) const
	{
		const float t = (now - turned) / FADE;
		return t < 0 || t >= 1 ? 1.0f : t;
	}
};

// ---- where it stands ------------------------------------------------------------------------------------------------------------------------
const int PERCENT_DEFAULT = 20, PERCENT_MIN = 12, PERCENT_MAX = 40, PERCENT_STEP = 2; // h9_arp_radar_size, percent of the screen's height at 1080 lines
const int RANGE_DEFAULT = 1500, RANGE_MIN = 300, RANGE_MAX = 8000;     // h9_arp_radar_range, units from the middle to the rim
const int MARGIN = 10, GAP = 10;

inline int Between(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float SizeOf(float cvar)
{
	return cvar <= 0 ? (float)PERCENT_DEFAULT : (cvar < PERCENT_MIN ? (float)PERCENT_MIN : (cvar > PERCENT_MAX ? (float)PERCENT_MAX : cvar));
}
inline int RangeOf(float cvar) { return cvar <= 0 ? RANGE_DEFAULT : Between((int)(cvar + 0.5f), RANGE_MIN, RANGE_MAX); }
// What the percent is of. A small screen has less room beside the radar, so it takes a smaller share there: all of it from 1080 lines up, three
// quarters at 480. One narrower than 16:9 counts as lower, half way to the 16:9 screen of its width.
const int SIDE_MIN = 72;
inline float Reach(int screenW, int screenH)
{
	const float wide = screenW * 9.0f / 16.0f, h = wide < screenH ? (wide + screenH) * 0.5f : (float)screenH;
	const float k = 0.75f + 0.25f * (h - 480.0f) / 600.0f;
	return h * (k < 0.75f ? 0.75f : (k > 1.0f ? 1.0f : k));
}
inline int Side(int screenW, int screenH, float cvar)
{
	const int d = (int)(Reach(screenW, screenH) * SizeOf(cvar) / 100.0f + 0.5f);
	return d < SIDE_MIN ? SIDE_MIN : d;
}
// The cvar for a radar of this many pixels: the mouse draws it larger and smaller
inline float SizeFor(int screenW, int screenH, int side)
{
	const float reach = Reach(screenW, screenH);
	return SizeOf(reach > 0 && side > 0 ? side * 100.0f / reach : (float)PERCENT_DEFAULT);
}
// h9_arp_radar_scale: a step up (1) or down (-1), 0 the size it comes with
inline float SizeStep(float cvar, int dir) { return dir ? SizeOf(floorf(SizeOf(cvar) + 0.5f) + dir * PERCENT_STEP) : (float)PERCENT_DEFAULT; }
// The corner at the bottom right that the mouse takes hold of to change the size
inline int Corner(int side) { return side / 5 < 16 ? 16 : side / 5; }
// The weapon bar's five columns of 128 pixels go to the right of the radar, as far as the screen holds them
inline int BarShift(int screenW, int side)
{
	const int most = screenW - (8 + 5 * 128) - 4, want = MARGIN + side + GAP - 8;
	return want < most ? want : (most > 0 ? most : 0);
}
// Where what stands under it at the left may begin, for a panel from x0 to x1; 0: it is clear of the radar
inline int Under(int x0, int x1, int x, int y, int side)
{
	return x0 < x + side && x1 > x && y < 120 ? y + side + GAP : 0;
}

// Another floor: 1 over the player, -1 under him, 0 his own
inline int Floor(float dz) { return dz > FLOOR_APART ? 1 : (dz < -FLOOR_APART ? -1 : 0); }
} // namespace h9arpr
