// H9 weather: can a player of this map stand under open sky? Answered once a map from the BSP file itself, with no engine (h9_weather.cpp asks,
// tests/weather_sky_test.cpp runs it over every map of a folder).
//
// A walk over the map from every spawn point and teleport destination: on a grid of 32 units, with the player's own clipping hull, over steps and jumps, down any drop, up
// ladders and lifts. The map's brush entities that stand still (func_wall and the like) are in the way; doors, breakables, lifts and whatever moves or
// breaks are not. Each place reached looks straight up: the ray ends in sky, or it does not. No place under sky: the map has no weather at all. The
// share of the places under sky says whether a map is mostly indoors.
#pragma once

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <unordered_set>
#include <vector>

namespace wxsky
{

const int CONT_EMPTY = -1, CONT_SOLID = -2, CONT_SKY = -6;
const int32_t BSP2 = 0x32505342; // "BSP2": the same lumps with 32-bit numbers (the hive)
const float GRID = 32.0f;
const float STAND = 36.0f;     // the player's origin over the floor
const float STEP = 18.0f;
const float JUMP = 63.0f;      // a crouched jump
const float FAR_AWAY = 32768.0f;

// The map formats the engine loads (mod_bmodel.c): 29 (Quake), 30 (Half-Life), 30 with Xash's extra header, BSP2. All have the same 15 lumps in the
// same places, but Blue Shift's 30, where the entities and the planes are the other way round.
inline bool KnownBsp(const unsigned char* d, size_t size, int32_t& version, bool& ext)
{
	int32_t extra = 0;
	if (size < 124)
		return false;
	memcpy(&version, d, 4);
	if (size >= 128)
		memcpy(&extra, d + 124, 4);
	ext = version == 30 && extra == 0x48534158; // "XASH"
	return version == 29 || version == 30 || version == BSP2;
}
inline bool HasEntities(const unsigned char* d, size_t size, int32_t at, int32_t len)
{
	static const char WORD[] = "\"classname\"";
	if (at < 0 || len < 0 || (size_t)at + (size_t)len > size)
		return false;
	return std::search(d + at, d + at + len, WORD, WORD + sizeof(WORD) - 1) != d + at + len;
}
inline bool Swapped(const unsigned char* d, size_t size, int32_t version, bool ext)
{
	int32_t v[4];
	memcpy(v, d + 4, 16);
	return version == 30 && !ext && !HasEntities(d, size, v[0], v[1]) && HasEntities(d, size, v[2], v[3]);
}
// Where the text of the map's entities is, in any of them.
inline bool EntityText(const unsigned char* d, size_t size, int32_t& at, int32_t& len)
{
	int32_t version;
	bool ext;
	if (!KnownBsp(d, size, version, ext))
		return false;
	const size_t lump = Swapped(d, size, version, ext) ? 12 : 4;
	memcpy(&at, d + lump, 4);
	memcpy(&len, d + lump + 4, 4);
	return at >= 0 && len >= 0 && (size_t)at + (size_t)len <= size;
}

struct P3
{
	float x, y, z;
};

struct Result
{
	bool read = false;   // the file was understood; false: nothing is known, the map is taken as open
	int places = 0;      // reached on foot
	int open = 0;        // of them, under sky
	bool cut = false;    // the walk stopped at its limit
	float Share() const { return places > 0 ? (float)open / (float)places : 0.0f; }
	bool AnySky() const { return !read || places == 0 || open > 0 || cut; } // cut with none found: a very large map, not known, so open
};

class Map
{
public:
	bool Load(const unsigned char* data, size_t size)
	{
		m_d = data;
		m_size = size;
		int32_t version;
		bool ext;
		if (!KnownBsp(data, size, version, ext))
			return false;
		m_big = version == BSP2;
		for (int i = 0; i < 15; i++)
		{
			int32_t v[2];
			memcpy(v, data + 4 + i * 8, 8);
			if (v[0] < 0 || v[1] < 0 || (size_t)v[0] + (size_t)v[1] > size)
				return false;
			m_off[i] = v[0];
			m_len[i] = v[1];
		}
		if (Swapped(data, size, version, ext))
		{
			std::swap(m_off[0], m_off[1]);
			std::swap(m_len[0], m_len[1]);
		}
		m_clip32 = m_big || (ext && (m_len[9] % 8 != 0 || m_len[9] / 12 >= 32767)); // as Mod_LoadLump tells it
		m_numPlanes = m_len[1] / 20;
		m_numNodes = m_len[5] / (m_big ? 44 : 24);
		m_numClip = m_len[9] / (m_clip32 ? 12 : 8);
		m_numLeafs = m_len[10] / (m_big ? 44 : 28);
		m_numModels = m_len[14] / 64;
		if (m_numModels < 1 || m_numNodes < 1 || m_numClip < 1)
			return false;
		ReadEntities();
		ReadSkyFaces();
		return true;
	}

	// The whole walk at once (the tests).
	Result Walk(int limit)
	{
		Begin(limit);
		while (!Step(1000000))
			;
		return m_r;
	}

	// The walk in slices: Begin, then Step with so many places a frame until it says true. The file's bytes stay where Load had them until then.
	void Begin(int limit)
	{
		m_limit = limit;
		m_r = Result();
		m_r.read = true;
		m_queue.clear();
		m_seen.clear();
		m_at = 0;
		m_used.assign(m_lifts.size(), 0);
		for (const P3& s : m_spawns) // a spawn may touch the floor, or be the place of the feet
			for (float up : {1.0f, STEP, STAND + 1.0f})
				if (Reach({s.x, s.y, s.z + up}, m_queue, m_seen))
					break;
	}

	const Result& Found() const { return m_r; }

	bool Step(int places)
	{
		Result& r = m_r;
		for (; m_at < m_queue.size(); m_at++)
		{
			if (places-- <= 0)
				return false;
			if (r.places >= m_limit && (r.open > 0 || r.places >= m_limit * 4)) // with no sky yet, the walk goes on
			{
				r.cut = true;
				break;
			}
			const P3 p = m_queue[m_at];
			r.places++;
			if (SeesSky(p))
				r.open++;
			for (int k = 0; k < 4; k++)
			{
				const float dx = k == 0 ? GRID : k == 1 ? -GRID : 0.0f, dy = k == 2 ? GRID : k == 3 ? -GRID : 0.0f;
				const float lift[3] = {1.0f, STEP, JUMP};
				for (float up : lift)
				{
					const P3 a = {p.x, p.y, p.z + up}, b = {p.x + dx, p.y + dy, p.z + up};
					if (up > 1.0f && !Clear(p, a))
						break;
					if (Clear(a, b))
					{
						Reach(b, m_queue, m_seen);
						break;
					}
				}
			}
			// a ladder or a lift touched anywhere is taken to both its ends
			for (size_t i = 0; i < m_lifts.size(); i++)
			{
				const Box& l = m_lifts[i];
				if (m_used[i] || p.x < l.lo.x - 40 || p.x > l.hi.x + 40 || p.y < l.lo.y - 40 || p.y > l.hi.y + 40 || p.z < l.lo.z - 80 || p.z > l.hi.z + 80)
					continue;
				m_used[i] = 1;
				for (float z : {l.lo.z + STAND + 1.0f, l.hi.z + STAND + 1.0f, l.hi.z + l.travel + STAND + 1.0f, l.lo.z - l.travel + STAND + 1.0f})
					for (float x = l.lo.x - 48; x <= l.hi.x + 48; x += GRID)
						for (float y = l.lo.y - 48; y <= l.hi.y + 48; y += GRID)
							Reach({x, y, z}, m_queue, m_seen);
			}
		}
		return true;
	}

	const std::string& Sky() const { return m_sky; }
	int Spawns() const { return (int)m_spawns.size(); }

	// what the point is in, in the world's drawing hull
	int Contents(const P3& p) const { return PointIn(0, 0, p); }

	// The way from a to b (b straight over a) through the world's drawing hull: where it ends.
	bool SeesSky(const P3& p) const
	{
		float t = 1.0f;
		P3 to = {p.x, p.y, FAR_AWAY};
		if (Ray(0, Head(0, 0), p, to, 0.0f, 1.0f, t) == 0)
			return false; // out into nothing: a leak, not a sky
		for (const Box& w : m_walls)
		{
			if (p.x < w.lo.x || p.x > w.hi.x || p.y < w.lo.y || p.y > w.hi.y || w.hi.z < p.z)
				continue;
			float tw = 1.0f;
			if (Ray(0, Head(w.model, 0), p, to, 0.0f, 1.0f, tw) != 0 && tw < t)
				return false;
		}
		const float z = p.z + (to.z - p.z) * t;
		return Contents({p.x, p.y, z - 0.25f}) == CONT_SKY || SkyFaceAt(p.x, p.y, z);
	}

	// A sky face that faces down (or up), over this place and at this height. The outermost sky of a map has the solid right behind its face, with no
	// leaf of sky in between, so the contents alone do not tell.
	bool SkyFaceAt(float x, float y, float z) const
	{
		for (const Face& f : m_skyFaces)
		{
			if (x < f.lo.x || x > f.hi.x || y < f.lo.y || y > f.hi.y || z < f.lo.z - 2.0f || z > f.hi.z + 2.0f)
				continue;
			bool in = false;
			for (size_t i = 0, j = f.v.size() - 1; i < f.v.size(); j = i++)
				if ((f.v[i].y > y) != (f.v[j].y > y) && x < (f.v[j].x - f.v[i].x) * (y - f.v[i].y) / (f.v[j].y - f.v[i].y) + f.v[i].x)
					in = !in;
			if (in)
				return true;
		}
		return false;
	}

private:
	struct Box
	{
		P3 lo, hi;
		int model;
		float travel;
	};

	struct Face
	{
		P3 lo, hi;
		std::vector<P3> v;
	};

	const unsigned char* m_d = nullptr;
	size_t m_size = 0;
	bool m_big = false, m_clip32 = false;
	int32_t m_off[15] = {}, m_len[15] = {};
	int m_numPlanes = 0, m_numNodes = 0, m_numClip = 0, m_numLeafs = 0, m_numModels = 0;
	std::vector<P3> m_spawns;
	std::vector<Box> m_walls, m_lifts;
	std::vector<Face> m_skyFaces;
	Result m_r;
	std::vector<P3> m_queue;
	std::unordered_set<uint64_t> m_seen;
	std::vector<char> m_used;
	size_t m_at = 0;
	int m_limit = 0;
	std::string m_sky;

	template <typename T> T At(int lump, size_t offset) const
	{
		T v;
		memcpy(&v, m_d + m_off[lump] + offset, sizeof(T));
		return v;
	}

	int Head(int model, int hull) const { return At<int32_t>(14, (size_t)model * 64 + 36 + hull * 4); }

	bool Node(int hull, int num, float n[3], float& dist, int child[2]) const
	{
		int plane;
		if (hull == 0)
		{
			if (num >= m_numNodes)
				return false;
			const size_t at = (size_t)num * (m_big ? 44 : 24);
			plane = At<int32_t>(5, at);
			for (int i = 0; i < 2; i++)
			{
				const int c = m_big ? At<int32_t>(5, at + 4 + i * 4) : At<int16_t>(5, at + 4 + i * 2);
				if (c >= 0)
					child[i] = c;
				else // a leaf: what is in it
					child[i] = (-1 - c) < m_numLeafs ? At<int32_t>(10, (size_t)(-1 - c) * (m_big ? 44 : 28)) : CONT_SOLID;
			}
		}
		else
		{
			if (num >= m_numClip)
				return false;
			plane = At<int32_t>(9, (size_t)num * (m_clip32 ? 12 : 8));
			for (int i = 0; i < 2; i++)
			{
				if (m_clip32)
				{
					child[i] = At<int32_t>(9, (size_t)num * 12 + 4 + i * 4);
					continue;
				}
				const int c = At<uint16_t>(9, (size_t)num * 8 + 4 + i * 2); // more than 32767 clipnodes: only the top few numbers are contents
				child[i] = c >= 65520 ? c - 65536 : (m_numClip <= 32767 && c > 32767) ? c - 65536 : c;
			}
		}
		if (plane < 0 || plane >= m_numPlanes)
			return false;
		for (int i = 0; i < 3; i++)
			n[i] = At<float>(1, (size_t)plane * 20 + i * 4);
		dist = At<float>(1, (size_t)plane * 20 + 12);
		return true;
	}

	int PointIn(int model, int hull, const P3& p) const
	{
		int num = Head(model, hull);
		for (int guard = 0; num >= 0 && guard < 4096; guard++)
		{
			float n[3], d;
			int c[2];
			if (!Node(hull, num, n, d, c))
				return CONT_SOLID;
			num = c[n[0] * p.x + n[1] * p.y + n[2] * p.z - d < 0.0f ? 1 : 0];
		}
		return num;
	}

	// 0: nothing solid on the way; 1: something solid at t; 2: it starts in the solid (t 0)
	int Ray(int hull, int num, const P3& a, const P3& b, float ta, float tb, float& t) const
	{
		if (num < 0)
		{
			if (num != CONT_SOLID)
				return 0;
			t = ta;
			return ta <= 0.0f ? 2 : 1;
		}
		float n[3], d;
		int c[2];
		if (!Node(hull, num, n, d, c))
			return 0;
		const float da = n[0] * a.x + n[1] * a.y + n[2] * a.z - d, db = n[0] * b.x + n[1] * b.y + n[2] * b.z - d;
		if (da >= 0.0f && db >= 0.0f)
			return Ray(hull, c[0], a, b, ta, tb, t);
		if (da < 0.0f && db < 0.0f)
			return Ray(hull, c[1], a, b, ta, tb, t);
		const float f = da / (da - db), tm = ta + (tb - ta) * f;
		const P3 m = {a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f, a.z + (b.z - a.z) * f};
		const int side = da < 0.0f ? 1 : 0;
		const int r = Ray(hull, c[side], a, m, ta, tm, t);
		return r != 0 ? r : Ray(hull, c[side ^ 1], m, b, tm, tb, t);
	}

	bool WallIn(const P3& a, const P3& b, float& t) const
	{
		bool hit = false;
		for (const Box& w : m_walls)
		{
			if ((a.x < w.lo.x - 17 && b.x < w.lo.x - 17) || (a.x > w.hi.x + 17 && b.x > w.hi.x + 17) || (a.y < w.lo.y - 17 && b.y < w.lo.y - 17) ||
				(a.y > w.hi.y + 17 && b.y > w.hi.y + 17) || (a.z < w.lo.z - 37 && b.z < w.lo.z - 37) || (a.z > w.hi.z + 37 && b.z > w.hi.z + 37))
				continue;
			float tw = 1.0f;
			if (Ray(1, Head(w.model, 1), a, b, 0.0f, 1.0f, tw) != 0 && tw <= t)
			{
				t = tw;
				hit = true;
			}
		}
		return hit;
	}

	bool Clear(const P3& a, const P3& b) const
	{
		float t = 1.0f;
		return Ray(1, Head(0, 1), a, b, 0.0f, 1.0f, t) == 0 && !WallIn(a, b, t);
	}

	// a player put there falls to the floor; the place is new: into the queue
	bool Reach(P3 p, std::vector<P3>& queue, std::unordered_set<uint64_t>& seen) const
	{
		p.x = floorf(p.x / GRID) * GRID + GRID * 0.5f;
		p.y = floorf(p.y / GRID) * GRID + GRID * 0.5f;
		float t = 1.0f;
		if (PointIn(0, 1, p) == CONT_SOLID)
			return false;
		const P3 down = {p.x, p.y, p.z - 8192.0f};
		if (Ray(1, Head(0, 1), p, down, 0.0f, 1.0f, t) != 1)
			t = 1.0f;
		const bool wall = WallIn(p, down, t);
		if (t >= 1.0f || (wall && t <= 0.0f))
			return false; // no floor, or inside a wall
		p.z = p.z - 8192.0f * t + 0.125f;
		const uint64_t key = ((uint64_t)(uint16_t)(int)floorf(p.x / GRID) << 32) | ((uint64_t)(uint16_t)(int)floorf(p.y / GRID) << 16) | (uint16_t)(int)floorf(p.z / 24.0f);
		if (seen.insert(key).second)
			queue.push_back(p);
		return true;
	}

	bool In(int lump, size_t offset, size_t n) const { return offset + n <= (size_t)m_len[lump]; }

	void ReadSkyFaces()
	{
		std::vector<char> sky;
		const int num = In(2, 0, 4) ? At<int32_t>(2, 0) : 0;
		for (int i = 0; i < num && In(2, 4 + (size_t)i * 4, 4); i++)
		{
			const int at = At<int32_t>(2, 4 + (size_t)i * 4);
			char name[4] = {};
			if (at >= 0 && In(2, at, 16))
				memcpy(name, m_d + m_off[2] + at, 3);
			sky.push_back((name[0] | 32) == 's' && (name[1] | 32) == 'k' && (name[2] | 32) == 'y');
		}
		const size_t faceSize = m_big ? 28 : 20, edgeSize = m_big ? 8 : 4;
		const int first = At<int32_t>(14, 56), count = At<int32_t>(14, 60);
		for (int i = first; i < first + count && i >= 0 && In(7, (size_t)i * faceSize, faceSize); i++)
		{
			const size_t at = (size_t)i * faceSize;
			const int edge = At<int32_t>(7, at + (m_big ? 8 : 4));
			const int edges = m_big ? At<int32_t>(7, at + 12) : At<uint16_t>(7, at + 8);
			const int info = m_big ? At<int32_t>(7, at + 16) : At<uint16_t>(7, at + 10);
			const int plane = m_big ? At<int32_t>(7, at) : At<uint16_t>(7, at);
			if (info < 0 || !In(6, (size_t)info * 40, 40) || plane < 0 || plane >= m_numPlanes || edges < 3 || edge < 0)
				continue;
			const int tex = At<int32_t>(6, (size_t)info * 40 + 32);
			if (tex < 0 || tex >= (int)sky.size() || !sky[tex] || fabsf(At<float>(1, (size_t)plane * 20 + 8)) < 0.05f)
				continue;
			Face f;
			f.lo = {1e9f, 1e9f, 1e9f};
			f.hi = {-1e9f, -1e9f, -1e9f};
			for (int k = 0; k < edges && In(13, (size_t)(edge + k) * 4, 4); k++)
			{
				const int se = At<int32_t>(13, (size_t)(edge + k) * 4);
				const size_t e = (size_t)abs(se) * edgeSize;
				if (!In(12, e, edgeSize))
					break;
				const int vert = m_big ? At<int32_t>(12, e + (se < 0 ? 4 : 0)) : At<uint16_t>(12, e + (se < 0 ? 2 : 0));
				if (vert < 0 || !In(3, (size_t)vert * 12, 12))
					break;
				const P3 v = {At<float>(3, (size_t)vert * 12), At<float>(3, (size_t)vert * 12 + 4), At<float>(3, (size_t)vert * 12 + 8)};
				f.v.push_back(v);
				f.lo = {fminf(f.lo.x, v.x), fminf(f.lo.y, v.y), fminf(f.lo.z, v.z)};
				f.hi = {fmaxf(f.hi.x, v.x), fmaxf(f.hi.y, v.y), fmaxf(f.hi.z, v.z)};
			}
			if (f.v.size() >= 3)
				m_skyFaces.push_back(f);
		}
	}

	static bool Is(const std::string& s, const char* what) { return s == what; }

	void ReadEntities()
	{
		const char* p = (const char*)m_d + m_off[0];
		const char* end = p + m_len[0];
		std::string key, cls, model, origin;
		float height = 0.0f;
		int spawnflags = 0;
		bool first = true, haveKey = false;
		while (p < end && *p)
		{
			if (*p == '"')
			{
				const char* q = ++p;
				while (q < end && *q && *q != '"')
					q++;
				std::string s(p, q);
				p = q < end ? q + 1 : q;
				if (!haveKey)
					key = s;
				else if (key == "classname")
					cls = s;
				else if (key == "model")
					model = s;
				else if (key == "origin")
					origin = s;
				else if (key == "height")
					height = (float)atof(s.c_str());
				else if (key == "spawnflags")
					spawnflags = atoi(s.c_str());
				else if (key == "skyname" && first)
					m_sky = s;
				haveKey = !haveKey;
				continue;
			}
			if (*p == '{')
			{
				cls.clear();
				model.clear();
				origin.clear();
				height = 0.0f;
				spawnflags = 0;
				haveKey = false;
			}
			else if (*p == '}')
			{
				first = false;
				Entity(cls, model, origin, height, spawnflags);
			}
			p++;
		}
	}

	void Entity(const std::string& cls, const std::string& model, const std::string& origin, float height, int spawnflags)
	{
		P3 o = {0, 0, 0};
		if (!origin.empty())
			sscanf(origin.c_str(), "%f %f %f", &o.x, &o.y, &o.z);
		// where players appear: the spawns, and where a teleport puts them (a roleplay map's arrivals leave their room by one)
		if (cls.compare(0, 11, "info_player") == 0 || Is(cls, "info_teleport_destination"))
		{
			m_spawns.push_back(o);
			return;
		}
		if (model.size() < 2 || model[0] != '*')
			return;
		const int num = atoi(model.c_str() + 1);
		if (num < 1 || num >= m_numModels)
			return;
		Box b;
		b.model = num;
		b.travel = 0.0f;
		b.lo = {At<float>(14, (size_t)num * 64), At<float>(14, (size_t)num * 64 + 4), At<float>(14, (size_t)num * 64 + 8)};
		b.hi = {At<float>(14, (size_t)num * 64 + 12), At<float>(14, (size_t)num * 64 + 16), At<float>(14, (size_t)num * 64 + 20)};
		if (Is(cls, "func_ladder"))
			m_lifts.push_back(b);
		else if (Is(cls, "func_plat") || Is(cls, "func_platrot") || ((Is(cls, "func_door") || Is(cls, "func_water")) && height != 0.0f))
		{
			b.travel = height != 0.0f ? fabsf(height) : b.hi.z - b.lo.z;
			m_lifts.push_back(b);
		}
		else if ((Is(cls, "func_wall") || Is(cls, "func_conveyor") || Is(cls, "func_detail") || (Is(cls, "func_wall_toggle") && 0 == (spawnflags & 1))) && o.x == 0 && o.y == 0 && o.z == 0)
			m_walls.push_back(b);
	}
};

} // namespace wxsky
