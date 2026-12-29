// H9 (CHANGE 58): the way round a building or a parked vehicle, by the corners of its box.
//
// Strategy's buildings stand where no waypoint knows of them, and a waypoint may even lie under one. A bot walked into the wall of its own side's
// building, was "stuck", and jumped at it again and again (in TS a jump at a wall with the crouch key is a dive or a kick): it looked as if it
// attacked the building. A box in the way is now walked round, and no bot jumps at one it cannot jump over.
// No game and no HL SDK in here: rcbot-patch/test/test_bot_round.cpp.
#ifndef BOT_ROUND_H
#define BOT_ROUND_H

#include <cmath>

namespace around
{
	constexpr float BODY = 16.0f;    // half a man's width: the middle of him gets this near to a wall
	constexpr float WIDE = 30.0f;    // he goes round a corner this far from the box
	constexpr float THERE = 14.0f;   // a corner reached
	constexpr float HOP = 45.0f;     // what is no higher over his feet than this he may jump over (sandbags)

	struct P { float x, y; };

	struct Box
	{
		float x0, y0, x1, y1;
		Box Out(const float d) const { return { x0 - d, y0 - d, x1 + d, y1 + d }; }
		bool Has(const P p) const { return p.x > x0 && p.x < x1 && p.y > y0 && p.y < y1; }
	};

	inline float len(const P a, const P b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y)); }

	// Whether the line from a to b goes through the box (its edge does not count).
	inline bool crosses(const Box& b, const P a, const P c)
	{
		float t0 = 0.0f, t1 = 1.0f;
		const float d[2] = { c.x - a.x, c.y - a.y }, from[2] = { a.x, a.y }, lo[2] = { b.x0, b.y0 }, hi[2] = { b.x1, b.y1 };
		for (int i = 0; i < 2; i++)
		{
			if (std::fabs(d[i]) < 0.001f)
			{
				if (from[i] <= lo[i] || from[i] >= hi[i])
					return false;
				continue;
			}
			float u = (lo[i] - from[i]) / d[i], v = (hi[i] - from[i]) / d[i];
			if (u > v)
			{
				const float w = u;
				u = v, v = w;
			}
			t0 = u > t0 ? u : t0;
			t1 = v < t1 ? v : t1;
			if (t0 >= t1)
				return false;
		}
		return true;
	}

	// Where to walk next to get from `at` to `to` round the box: false when nothing is in the way, or `to` lies in the box itself (he goes to the
	// thing: to build it, to board it). shut: corners that proved shut, a bit each (a wall stands there); all four shut: as if none was.
	inline bool next(const Box& thing, const P at, const P to, unsigned shut, P& out, int& corner)
	{
		const Box wall = thing.Out(BODY - 2.0f), way = thing.Out(WIDE);
		if (thing.Out(BODY).Has(to) || !crosses(wall, at, to))
			return false;
		if ((shut & 15u) == 15u)
			shut = 0;
		const P c[4] = { { way.x0, way.y0 }, { way.x1, way.y0 }, { way.x1, way.y1 }, { way.x0, way.y1 } };
		float best = 1e18f;
		bool found = false;
		// each way round, from each corner he can walk straight to: along the box until the goal is in sight of a corner
		for (int first = 0; first < 4; first++)
		{
			if ((shut >> first) & 1u || crosses(wall, at, c[first]))
				continue;
			for (int turn = 1; turn <= 3; turn += 2)
			{
				float d = len(at, c[first]);
				int k = first;
				bool ok = true;
				for (int n = 0; n < 4 && crosses(wall, c[k], to); n++)
				{
					const int m = (k + turn) & 3;
					if ((shut >> m) & 1u)
					{
						ok = false;
						break;
					}
					d += len(c[k], c[m]);
					k = m;
				}
				if (!ok || crosses(wall, c[k], to))
					continue;
				d += len(c[k], to);
				if (d < best)
				{
					best = d;
					found = true;
					// at that corner already: on to what comes after it
					corner = first;
					out = c[first];
					if (len(at, c[first]) < THERE)
					{
						if (!crosses(wall, c[first], to))
							out = to;
						else
							corner = (first + turn) & 3, out = c[corner];
					}
				}
			}
		}
		return found;
	}

	// How far a point is from the box, 0 inside.
	inline float gap(const Box& b, const P p)
	{
		const float dx = p.x < b.x0 ? b.x0 - p.x : (p.x > b.x1 ? p.x - b.x1 : 0.0f), dy = p.y < b.y0 ? b.y0 - p.y : (p.y > b.y1 ? p.y - b.y1 : 0.0f);
		return std::sqrt(dx * dx + dy * dy);
	}
}

#endif
