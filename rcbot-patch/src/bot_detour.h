// H9 (CHANGE 63): round what was built in the way, on Strategy's maps. The rule alone, no engine in here: test\test_bot_detour.cpp.
//
// The waypoints and the drive net were made for the empty map. A building that goes up between two waypoints, or before the place a bot walks to,
// stands in every walk through there: the bot ran against its wall until its order lapsed. The bot knows the boxes of what stands about (the same
// list that shuts off the waypoints under them, CHANGE 42), and where its straight way meets one it walks the shortest way round by their corners.
#ifndef BOT_DETOUR_H
#define BOT_DETOUR_H

#include <algorithm>
#include <cmath>

namespace detour
{
	constexpr float HALF = 17.0f;            // a man's half width and a unit: nearer than this to a box he touches it
	constexpr float WIDE = 30.0f;            // he walks round a corner this far from it
	constexpr float STEP = 18.0f;            // what is no higher over his feet he steps on
	constexpr float TALL = 72.0f;
	constexpr float LOOK = 1000.0f;          // boxes farther than this from him are not asked, nor is the way beyond
	constexpr int BOXES_MOST = 24;           // so many about one bot
	constexpr float EVERY = 0.25f;           // a way found is kept so long
	constexpr float AT = HALF + 8.0f;        // one who does not get on this near a box is held by it (CHANGE 64)
	constexpr float JUMPED = 45.0f;          // no higher over his feet: a jump takes him over it
	constexpr int SHUT_MOST = 4;             // corners he could not get past: so many, so long
	constexpr float SHUT_FOR = 8.0f;

	struct Box
	{
		float lo[3] = {}, hi[3] = {};
	};

	struct Spot
	{
		float x = 0.0f, y = 0.0f;
	};

	// Whether a box is in the way of a man whose feet are at this height.
	inline bool stands(const Box& b, const float feet)
	{
		return b.hi[2] > feet + STEP && b.lo[2] < feet + TALL;
	}

	inline bool within(const Box& b, const Spot& p, const float by)
	{
		return p.x > b.lo[0] - by && p.x < b.hi[0] + by && p.y > b.lo[1] - by && p.y < b.hi[1] + by;
	}

	// The part of the way from a to c (0..1) at which it enters a box made wider by `by`; 2: it does not.
	inline float meets(const Box& b, const Spot& a, const Spot& c, const float by)
	{
		const float d[2] = { c.x - a.x, c.y - a.y }, o[2] = { a.x, a.y };
		float in = 0.0f, out = 1.0f;

		for (int k = 0; k < 2; k++)
		{
			const float lo = b.lo[k] - by, hi = b.hi[k] + by;

			if (std::fabs(d[k]) < 0.001f)
			{
				if (o[k] <= lo || o[k] >= hi)
					return 2.0f;
				continue;
			}

			float t0 = (lo - o[k]) / d[k], t1 = (hi - o[k]) / d[k];

			if (t0 > t1)
				std::swap(t0, t1);
			in = std::max(in, t0);
			out = std::min(out, t1);
			if (in >= out)
				return 2.0f;
		}

		return in;
	}

	inline float apart(const Spot& a, const Spot& c)
	{
		return std::sqrt((a.x - c.x) * (a.x - c.x) + (a.y - c.y) * (a.y - c.y));
	}

	// Whether a man walks straight from a to c. One who stands against a box (within HALF of it) may walk off it.
	inline bool open(const Box* b, const int n, const Spot& a, const Spot& c)
	{
		for (int i = 0; i < n; i++)
		{
			float by = HALF;

			if (within(b[i], a, HALF))
				by = -1.0f;                  // he touches it already: only its inside is shut
			if (meets(b[i], a, c, by) <= 1.0f)
				return false;
		}

		return true;
	}

	// The place beside a box's corner (0..3) he walks round it by.
	inline Spot corner(const Box& b, const int k)
	{
		Spot p;

		p.x = (k == 0 || k == 3) ? b.lo[0] - WIDE : b.hi[0] + WIDE;
		p.y = k < 2 ? b.lo[1] - WIDE : b.hi[1] + WIDE;
		return p;
	}

	// The first place to walk to from `from` so that he comes to `to` round the boxes: `to` itself where nothing is between, else a corner. false: they
	// leave no way (then `out` is `to`). shut: corners the ground forbids, by number (box * 4 + corner), nShut of them; iCorner: the one taken, -1 none.
	inline bool way(const Box* b, int n, const Spot& from, Spot to, const int* shut, const int nShut, Spot& out, int& iCorner)
	{
		out = to;
		iCorner = -1;
		n = std::min(n, BOXES_MOST);

		// a goal in a box (the building he is to attack, the vehicle he is to board): the near side of it is the goal
		for (int i = 0; i < n; i++)
		{
			if (!within(b[i], to, HALF) || within(b[i], from, HALF + 2.0f))
				continue;

			const float t = meets(b[i], from, to, HALF + 1.0f);

			if (t <= 1.0f)
			{
				to.x = from.x + (to.x - from.x) * t;
				to.y = from.y + (to.y - from.y) * t;
			}
		}

		if (open(b, n, from, to))
			return true;

		constexpr int NODES = BOXES_MOST * 4 + 2;
		Spot p[NODES];
		float cost[NODES];
		int before[NODES];
		bool done[NODES], off[NODES];
		const int goal = n * 4, start = goal + 1, all = goal + 2;

		for (int i = 0; i < n; i++)
		{
			for (int k = 0; k < 4; k++)
			{
				const int q = i * 4 + k;

				p[q] = corner(b[i], k);
				off[q] = false;
				for (int j = 0; j < n && !off[q]; j++)
					off[q] = within(b[j], p[q], HALF);
				for (int j = 0; j < nShut && !off[q]; j++)
					off[q] = shut[j] == q;
			}
		}

		p[goal] = to;
		p[start] = from;
		off[goal] = off[start] = false;

		for (int q = 0; q < all; q++)
		{
			cost[q] = 1.0e9f;
			before[q] = -1;
			done[q] = false;
		}

		cost[start] = 0.0f;

		for (;;)
		{
			int at = -1;

			for (int q = 0; q < all; q++)
			{
				if (!done[q] && !off[q] && cost[q] < 1.0e9f && (at < 0 || cost[q] + apart(p[q], to) < cost[at] + apart(p[at], to)))
					at = q;
			}

			if (at < 0)
				return false;
			if (at == goal)
				break;

			done[at] = true;

			for (int q = 0; q < all; q++)
			{
				if (done[q] || off[q])
					continue;

				const float c = cost[at] + apart(p[at], p[q]);

				if (c < cost[q] && open(b, n, p[at], p[q]))
				{
					cost[q] = c;
					before[q] = at;
				}
			}
		}

		int q = goal;

		while (before[q] != start && before[q] >= 0)
			q = before[q];

		out = p[q];
		iCorner = q < goal ? q : -1;
		return true;
	}

	struct State
	{
		float until = 0.0f;                  // the way below is good so long
		bool round = false;                  // it walks to `to`, not straight
		float to[2] = {}, aim[2] = {};       // the corner, and the goal it was worked out for
		float slowSince = 0.0f, sideTo = 0.0f;   // held up by one of its own: since when, and until when it walks past him
		Spot no[SHUT_MOST];                  // corners it could not get past, and until when they count (CHANGE 64)
		float noTo[SHUT_MOST] = {};
	};

	inline bool isShut(const State& s, const Spot& p, const float now)
	{
		for (int i = 0; i < SHUT_MOST; i++)
		{
			if (s.noTo[i] > now && s.noTo[i] <= now + SHUT_FOR && apart(s.no[i], p) < 4.0f)
				return true;
		}

		return false;
	}

	// Shuts a corner, in the place of the one that is over first, and has the way looked for anew.
	inline void shut(State& s, const Spot& p, const float now)
	{
		int k = 0;

		for (int i = 1; i < SHUT_MOST; i++)
			k = s.noTo[i] < s.noTo[k] ? i : k;

		s.no[k] = p;
		s.noTo[k] = now + SHUT_FOR;
		s.until = 0.0f;
	}

	// Whether a path to the waypoint nearest a mark brings him on: it is at the mark (within 400 units), or nearer it than he is. wpt, he: how
	// far each is from the mark.
	inline bool pathHelps(const float wpt, const float he)
	{
		return wpt <= 400.0f || wpt + 100.0f < he;
	}

	// Two men who walk into each other: each goes past on his own right for a moment, so they do not dance.
	constexpr float HELD = 0.35f, PAST = 0.6f, PAST_BY = 55.0f;
}

#endif
