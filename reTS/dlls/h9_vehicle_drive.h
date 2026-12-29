/***
*  h9_vehicle_drive.h -- the AI's driving of a Strategy vehicle (docs/STRATEGY.txt 8.10.10): the map's drive net, the way over it, and
*  the pilot that turns a way into the driver's keys.
*
*  No engine here. The server (dlls/h9_vehicle.cpp) and the test (dlls/tests/vehicle_drive_test.cpp) run this one file, so a pilot drives
*  the same in the test's made-up map as on a server, through the very step a human driver's commands take (h9_vehicle_move.h DriveStep):
*  the pilot only presses W, S, A, D and jump, a fiftieth of a second at a time, as a player does.
*    - DriveNet: a map's points and links (maps/<map>_drive.txt, else msscript's net for the map, addons/msscript/mutants/<map>.txt; the
*      same lines: "spot|way <x> <y> <z>" and "link <a> <b>", the points numbered from 1), the nearest point to a place through a grid,
*      and the shortest way between two points (A*, by the length of the links);
*    - Way: the points a pilot follows, from where it stood to the goal, the straight runs of the net's lattice made one;
*    - Sense: what the pilot asks of the map ahead of it (the floor under a point, water there, a line free of the map): the server
*      answers with the engine's traces, the test with its map;
*    - Pilot and PilotStep: the keys for one step. It follows the way by a point some way ahead on it (farther the faster it goes),
*      steers for that point (a tracked hull pivots when it faces far off; a wheeled one sets its wheels for the turn the point needs,
*      and backs round when the point is behind it), keeps a speed the way's next bends, the way's end and the trouble ahead allow,
*      looks ahead a few times a second for a drop, water or a wall in its path and stops short of it or steers round it, backs off
*      and tries again when it stands still while it should move, and asks for a new way when that fails too;
*    - PilotTraffic: the other vehicles and its own side's men in its path (Sense::Vehicles, a list, no trace): it follows one going
*      its way at a spacing, swerves round one standing or slow (by just the offset that clears it), keeps right of one coming at it,
*      yields where there is no room to pass (the vehicle with the lower priority waits short of it, backs off when it comes on), never
*      runs into a friend, and a stall a vehicle caused leaves the drive net as it is (mp.dll change 141).
*
*  THE PILOT'S STATES: OFF (no pilot: the driver's own keys), DRIVE (on its way), ARRIVED (at the goal: it stands, braked), HOLD (told to
*  stand), STUCK (it backed off and asked again and still cannot go: it stands), NOWAY (no way over the net to the goal: it stands).
***/
#pragma once

#include "h9_vehicle_move.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

namespace h9veh
{

enum
{
	PILOT_OFF,
	PILOT_DRIVE,
	PILOT_ARRIVED,
	PILOT_HOLD,
	PILOT_STUCK,
	PILOT_NOWAY
};

const int MAX_WAY = 160;            // points of a way (the net's straight runs are one, so a way across the largest map is far fewer)
const float NET_CELL = 512.0f;      // the grid the nearest point is looked for through
const float PILOT_ARRIVE = 160.0f;  // within this of its goal (across the floor) it is there, unless told otherwise
const float PILOT_SENSE = 0.1f;     // seconds between two looks ahead at speed (twice that while slow)
const float PILOT_STALL = 2.5f;     // seconds with no move of PILOT_MOVED while it should go, before it backs off
const float PILOT_MOVED = 48.0f;    // what counts as a move for the stall's clock
const float PILOT_BACK = 1.4f;      // seconds it backs off for
const int PILOT_BACKS = 4;          // back-offs with no headway before it asks for a new way
const int PILOT_METS = 6;           // buildings met by surprise it asks a new way for, with no headway between
const int PILOT_REPLANS = 2;        // new ways asked for with no headway before it is stuck
const float PILOT_HEADWAY = 160.0f; // what counts as headway: the way left shorter by this
const float PILOT_SPACING = 140.0f; // the gap it keeps behind a vehicle going its way, at a standstill (more with speed)
const float PILOT_CLEAR = 48.0f;    // what it leaves between its side and another's when it swerves round it
const float PILOT_YIELD = 260.0f;   // where it waits short of one it yields to
const float PILOT_ROUND = 88.0f;     // how far off a building's walls its way keeps (half a tank, and some)
const float PILOT_WAIT_FIXED = 1.0f; // and on a building or a wreck
const float PILOT_WAIT = 7.0f;      // seconds it waits on a vehicle that does not move before it backs off and goes round

inline float Dist2D(const V3& a, const V3& b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y)); }
inline float Bearing(const V3& from, const V3& to) { return Mod360(atan2f(to.y - from.y, to.x - from.x) / RAD); }

// Whether a straight line across the floor comes within `grow` of a hull's footprint (a and b are points of the net, or a vehicle's own).
inline bool LineMeets(const Other& o, const V3& a, const V3& b, float grow)
{
	if ((a.z < b.z ? a.z : b.z) - 40.0f > o.origin.z + o.height || (a.z > b.z ? a.z : b.z) < o.origin.z - 64.0f)
		return false; // it runs over it, or on the floor below
	const float c = cosf(o.yaw * RAD), s = sinf(o.yaw * RAD);
	const float ax = (a.x - o.origin.x) * c + (a.y - o.origin.y) * s, ay = -(a.x - o.origin.x) * s + (a.y - o.origin.y) * c;
	const float dx = (b.x - a.x) * c + (b.y - a.y) * s, dy = -(b.x - a.x) * s + (b.y - a.y) * c;
	const float h[2] = {o.halfLength + grow, o.halfWidth + grow}, p[2] = {ax, ay}, d[2] = {dx, dy};
	float enter = 0, leave = 1;
	for (int i = 0; i < 2; i++)
	{
		if (fabsf(d[i]) < 1e-6f)
		{
			if (fabsf(p[i]) > h[i])
				return false;
			continue;
		}
		float t0 = (-h[i] - p[i]) / d[i], t1 = (h[i] - p[i]) / d[i];
		if (t0 > t1)
		{
			const float t = t0;
			t0 = t1;
			t1 = t;
		}
		enter = t0 > enter ? t0 : enter;
		leave = t1 < leave ? t1 : leave;
	}
	return enter <= leave;
}

// ---- the net ---------------------------------------------------------------------------------------------------------------------------

struct DriveNet
{
	std::vector<V3> pts;
	std::vector<int> first, links; // point i's links are links[first[i] .. first[i + 1])
	// the grid: cell c's points are cellPts[cellFirst[c] .. cellFirst[c + 1])
	float x0 = 0, y0 = 0;
	int gw = 0, gh = 0;
	std::vector<int> cellFirst, cellPts;
	// points a pilot found it cannot drive through (a stall's place: a new crater, a wreck, a building), until a time
	mutable std::vector<float> badUntil;
	// the buildings that stand on the net now (SetBlocks): their footprints, and for each link the sides (a bit each) it is closed to
	struct Block
	{
		Other o;
		unsigned sides = ~0u;
		bool soft = false; // a mine that side knows of (mp.dll change 162): gone round while there is another way, else driven over
	};
	mutable std::vector<Block> blocks;
	mutable std::vector<unsigned char> shut, mined;
	// A*'s own, kept between searches
	mutable std::vector<float> g;
	mutable std::vector<int> came, mark, heap;
	mutable int stamp = 0;

	void Clear()
	{
		pts.clear();
		badUntil.clear();
		blocks.clear();
		shut.clear();
		mined.clear();
		first.clear();
		links.clear();
		cellFirst.clear();
		cellPts.clear();
		gw = gh = 0;
	}
	bool Empty() const { return pts.empty(); }
	int Count() const { return (int)pts.size(); }

	// The lines of a net file: "spot|way <x> <y> <z> ..." a point, "link <a> <b>" (from 1) a link both ways; anything else is passed by.
	// False when it holds no point.
	bool Parse(const char* text, int len)
	{
		Clear();
		std::vector<int> la, lb;
		int at = 0;
		while (at < len)
		{
			int end = at;
			while (end < len && text[end] != '\n')
				end++;
			char line[160];
			int n = end - at < (int)sizeof(line) - 1 ? end - at : (int)sizeof(line) - 1;
			memcpy(line, text + at, n);
			line[n] = 0;
			at = end + 1;
			const char* p = line;
			while (*p == ' ' || *p == '\t')
				p++;
			if (!strncmp(p, "spot ", 5) || !strncmp(p, "way ", 4))
			{
				p += p[0] == 's' ? 5 : 4;
				char* q;
				const float x = strtof(p, &q);
				const float y = strtof(q, &q);
				const float z = strtof(q, &q);
				pts.push_back(Make(x, y, z));
			}
			else if (!strncmp(p, "link ", 5))
			{
				char* q;
				const long a = strtol(p + 5, &q, 10);
				const long b = strtol(q, &q, 10);
				la.push_back((int)a - 1);
				lb.push_back((int)b - 1);
			}
		}
		if (pts.empty())
			return false;
		const int np = (int)pts.size();
		std::vector<int> count(np + 1, 0);
		for (size_t i = 0; i < la.size(); i++)
			if (la[i] >= 0 && la[i] < np && lb[i] >= 0 && lb[i] < np && la[i] != lb[i])
			{
				count[la[i]]++;
				count[lb[i]]++;
			}
		first.assign(np + 1, 0);
		for (int i = 0; i < np; i++)
			first[i + 1] = first[i] + count[i];
		links.assign(first[np], 0);
		std::vector<int> fill(first.begin(), first.end() - 1);
		for (size_t i = 0; i < la.size(); i++)
			if (la[i] >= 0 && la[i] < np && lb[i] >= 0 && lb[i] < np && la[i] != lb[i])
			{
				links[fill[la[i]]++] = lb[i];
				links[fill[lb[i]]++] = la[i];
			}
		// the grid
		float x1 = pts[0].x, y1 = pts[0].y;
		x0 = pts[0].x;
		y0 = pts[0].y;
		for (const V3& v : pts)
		{
			x0 = v.x < x0 ? v.x : x0;
			y0 = v.y < y0 ? v.y : y0;
			x1 = v.x > x1 ? v.x : x1;
			y1 = v.y > y1 ? v.y : y1;
		}
		gw = (int)((x1 - x0) / NET_CELL) + 1;
		gh = (int)((y1 - y0) / NET_CELL) + 1;
		std::vector<int> per(gw * gh + 1, 0);
		for (const V3& v : pts)
			per[CellOf(v.x, v.y)]++;
		cellFirst.assign(gw * gh + 1, 0);
		for (int c = 0; c < gw * gh; c++)
			cellFirst[c + 1] = cellFirst[c] + per[c];
		cellPts.assign(np, 0);
		std::vector<int> put(cellFirst.begin(), cellFirst.end() - 1);
		for (int i = 0; i < np; i++)
			cellPts[put[CellOf(pts[i].x, pts[i].y)]++] = i;
		return true;
	}

	int CellOf(float x, float y) const
	{
		int cx = (int)((x - x0) / NET_CELL), cy = (int)((y - y0) / NET_CELL);
		cx = cx < 0 ? 0 : (cx >= gw ? gw - 1 : cx);
		cy = cy < 0 ? 0 : (cy >= gh ? gh - 1 : cy);
		return cy * gw + cx;
	}

	// The point nearest a place across the floor (within `within`, and `up` above or below it), that has a link; -1 none.
	// With a side (its bit) one no building stands before comes first; when there is none, the nearest.
	int Nearest(const V3& at, float within, float up = 512.0f, unsigned side = 0, float grow = 0) const
	{
		if (pts.empty())
			return -1;
		const int reach = (int)(within / NET_CELL) + 1;
		int cx = (int)((at.x - x0) / NET_CELL), cy = (int)((at.y - y0) / NET_CELL);
		int best = -1, open = -1;
		float bestD = within, openD = within;
		for (int y = cy - reach; y <= cy + reach; y++)
			for (int x = cx - reach; x <= cx + reach; x++)
			{
				if (x < 0 || y < 0 || x >= gw || y >= gh)
					continue;
				const int c = y * gw + x;
				for (int k = cellFirst[c]; k < cellFirst[c + 1]; k++)
				{
					const int i = cellPts[k];
					if (first[i + 1] == first[i] || fabsf(pts[i].z - at.z) > up)
						continue;
					const float d = Dist2D(pts[i], at);
					if (d < bestD)
					{
						bestD = d;
						best = i;
					}
					if (side && d < openD && d < 1200.0f && !Crossed(at, pts[i], side, grow))
					{
						openD = d;
						open = i;
					}
				}
			}
		return open >= 0 ? open : best;
	}

	// The points within `radius` of a place are not driven through until `until` (a time of the caller's clock): a pilot stalled there.
	void MarkBad(const V3& at, float radius, float until) const
	{
		if ((int)badUntil.size() != (int)pts.size())
			badUntil.assign(pts.size(), -1.0f);
		for (size_t i = 0; i < pts.size(); i++)
			if (Dist2D(pts[i], at) <= radius && fabsf(pts[i].z - at.z) < 256.0f)
				badUntil[i] = until;
	}
	// The buildings a way goes round from its start, instead of finding each with its nose: every link whose line comes within `grow` of
	// one's footprint is closed to that building's sides. The owner sets them again when one goes up or comes down.
	void SetBlocks(const Block* list, int n, float grow) const
	{
		blocks.assign(list, list + n);
		shut.assign(links.size(), 0);
		mined.assign(links.size(), 0);
		for (const Block& b : blocks)
		{
			const float reach = sqrtf(b.o.halfLength * b.o.halfLength + b.o.halfWidth * b.o.halfWidth) + grow + 600.0f;
			const int x1 = (int)((b.o.origin.x - reach - x0) / NET_CELL), x2 = (int)((b.o.origin.x + reach - x0) / NET_CELL);
			const int y1 = (int)((b.o.origin.y - reach - y0) / NET_CELL), y2 = (int)((b.o.origin.y + reach - y0) / NET_CELL);
			for (int y = y1 < 0 ? 0 : y1; y <= y2 && y < gh; y++)
				for (int x = x1 < 0 ? 0 : x1; x <= x2 && x < gw; x++)
					for (int c = y * gw + x, k = cellFirst[c]; k < cellFirst[c + 1]; k++)
					{
						const int i = cellPts[k];
						for (int l = first[i]; l < first[i + 1]; l++)
							if (LineMeets(b.o, pts[i], pts[links[l]], grow))
								(b.soft ? mined : shut)[l] |= (unsigned char)(b.sides & 0xff);
					}
		}
	}
	bool Shut(int link, unsigned side) const { return side && link < (int)shut.size() && (shut[link] & side); }
	bool Mined(int link, unsigned side) const { return side && link < (int)mined.size() && (mined[link] & side); }
	// Whether a straight line runs into one of the buildings; one it starts or ends beside counts by its bare walls, one it starts in not.
	bool Crossed(const V3& a, const V3& b, unsigned side, float grow) const
	{
		if (!side)
			return false;
		for (const Block& k : blocks)
			if ((k.sides & side) && LineMeets(k.o, a, b, LineMeets(k.o, a, a, grow) || LineMeets(k.o, b, b, grow) ? 0 : grow) && !LineMeets(k.o, a, a, 0))
				return true;
		return false;
	}
	bool Bad(int i, float now) const { return now >= 0 && i < (int)badUntil.size() && badUntil[i] > now; }

	// The shortest way from point a to point b over the links (A*, the straight line its guess): the points into out, a first, b last.
	// Points marked bad at `now` are not driven through (a and b themselves may be). Returns how many; 0 when b cannot be reached.
	// brave: over the mines the side knows of, too.
	int Path(int a, int b, std::vector<int>& out, float now = -1, unsigned side = 0, bool brave = false) const
	{
		out.clear();
		const int np = (int)pts.size();
		if (a < 0 || b < 0 || a >= np || b >= np)
			return 0;
		if ((int)g.size() != np)
		{
			g.assign(np, 0);
			came.assign(np, -1);
			mark.assign(np, 0);
			stamp = 0;
		}
		// each search marks what it touched with its own number: 1 open, 2 closed (stamp * 4 + state), so nothing is cleared
		stamp++;
		if (stamp > 400000000)
		{
			stamp = 1;
			mark.assign(np, 0);
		}
		const int OPEN = stamp * 4 + 1, CLOSED = stamp * 4 + 2;
		heap.clear();
		auto f = [&](int i) { return g[i] + Dist2D(pts[i], pts[b]); };
		auto up = [&](int k) {
			while (k > 0)
			{
				const int parent = (k - 1) / 2;
				if (f(heap[parent]) <= f(heap[k]))
					break;
				const int t = heap[parent];
				heap[parent] = heap[k];
				heap[k] = t;
				k = parent;
			}
		};
		auto down = [&](int k) {
			const int n = (int)heap.size();
			for (;;)
			{
				int s = k;
				const int l = 2 * k + 1, r = l + 1;
				if (l < n && f(heap[l]) < f(heap[s]))
					s = l;
				if (r < n && f(heap[r]) < f(heap[s]))
					s = r;
				if (s == k)
					break;
				const int t = heap[s];
				heap[s] = heap[k];
				heap[k] = t;
				k = s;
			}
		};
		g[a] = 0;
		came[a] = -1;
		mark[a] = OPEN;
		heap.push_back(a);
		while (!heap.empty())
		{
			const int i = heap[0];
			heap[0] = heap.back();
			heap.pop_back();
			if (!heap.empty())
				down(0);
			if (mark[i] == CLOSED)
				continue;
			mark[i] = CLOSED;
			if (i == b)
			{
				for (int k = b; k >= 0; k = came[k])
					out.push_back(k);
				for (size_t l = 0, r = out.size() - 1; l < r; l++, r--)
				{
					const int t = out[l];
					out[l] = out[r];
					out[r] = t;
				}
				return (int)out.size();
			}
			for (int k = first[i]; k < first[i + 1]; k++)
			{
				const int j = links[k];
				if (mark[j] == CLOSED || (j != b && Bad(j, now)) || (j != b && i != a && Shut(k, side)) || (!brave && Mined(k, side)))
					continue;
				// a climb costs a little more than its run (a bank, a ramp): the way keeps to the level where it can
				const float rise = fabsf(pts[j].z - pts[i].z);
				const float cost = g[i] + Dist2D(pts[i], pts[j]) + rise * 0.5f;
				if (mark[j] != OPEN || cost < g[j])
				{
					g[j] = cost;
					came[j] = i;
					mark[j] = OPEN;
					heap.push_back(j); // a point may stand in the heap twice; the closed mark passes the older
					up((int)heap.size() - 1);
				}
			}
		}
		return 0;
	}
};

// ---- the way ---------------------------------------------------------------------------------------------------------------------------

// A way from `from` to `goal` over the net: from where it stands to the net's nearest point, along the net, to the goal. The lattice's
// straight runs are one stretch (a point is left out where the way goes on within 4 degrees of its line). Points into way[] (way[0] is
// `from`); returns how many, 0 when the net has no way there. With no net (or both ends within `straight` of each other), the goal alone.
inline int PlanWay(const DriveNet& net, const V3& from, const V3& goal, V3* way, int max, float straight = 0, float now = -1, unsigned side = 0,
	float grow = 0)
{
	if (max < 2)
		return 0;
	way[0] = from;
	if (net.Empty() || (Dist2D(from, goal) <= straight && !net.Crossed(from, goal, side, grow)))
	{
		way[1] = goal;
		return 2;
	}
	const int a = net.Nearest(from, 2048.0f, 512.0f, side, grow), b = net.Nearest(goal, 2048.0f, 512.0f, side, grow);
	if (a < 0 || b < 0)
		return 0;
	std::vector<int> path;
	// round the buildings and the mines; when there is none, over the mines; when the buildings close every way, over the bare net (it meets them
	// and looks for its own way there)
	if (!net.Path(a, b, path, now, side) && !(side && (net.Path(a, b, path, now, side, true) || net.Path(a, b, path, now))))
		return 0;
	// the net's points, the first passed by when it lies behind (from is already between it and the next), the last when the goal is
	std::vector<V3> pts;
	pts.push_back(from);
	for (size_t i = 0; i < path.size(); i++)
	{
		const V3& p = net.pts[path[i]];
		if (i == 0 && path.size() > 1 && Dist2D(from, net.pts[path[1]]) < Dist2D(p, net.pts[path[1]]) && !net.Crossed(from, net.pts[path[1]], side, grow))
			continue;
		if (i + 1 == path.size() && path.size() > 1 && Dist2D(goal, net.pts[path[i - 1]]) < Dist2D(p, net.pts[path[i - 1]]) &&
			!net.Crossed(net.pts[path[i - 1]], goal, side, grow))
			continue;
		pts.push_back(p);
	}
	pts.push_back(goal);
	// the straight runs made one, then within max (every other point dropped, the ends kept, until it fits)
	std::vector<V3> keep;
	keep.push_back(pts[0]);
	for (size_t i = 1; i + 1 < pts.size(); i++)
	{
		const V3& p = keep.back();
		const float in = Bearing(p, pts[i]), out = Bearing(pts[i], pts[i + 1]);
		if (fabsf(AngleDiff(out, in)) < 4.0f && Dist2D(p, pts[i + 1]) < 4096.0f && fabsf(pts[i].z - (p.z + pts[i + 1].z) * 0.5f) < 48.0f)
			continue;
		keep.push_back(pts[i]);
	}
	keep.push_back(pts.back());
	while ((int)keep.size() > max)
	{
		std::vector<V3> half;
		for (size_t i = 0; i < keep.size(); i++)
			if (i == 0 || i + 1 == keep.size() || i % 2 == 0)
				half.push_back(keep[i]);
		keep.swap(half);
	}
	for (size_t i = 0; i < keep.size(); i++)
		way[i] = keep[i];
	return (int)keep.size();
}

// ---- what the pilot asks of the map -------------------------------------------------------------------------------------------------

struct Sense
{
	virtual ~Sense() {}
	// The floor under (x, y), looked for from z `top` down to `bottom`: its height into z. False: none (a drop past bottom), or `top`
	// is inside something (a rise steeper than it climbs).
	virtual bool Floor(float x, float y, float top, float bottom, float& z) = 0;
	// Water, slime or lava at a point.
	virtual bool Wet(const V3& at) = 0;
	// The share of a line free of the map and of what stands fixed in it (0 to 1).
	virtual float Free(const V3& from, const V3& to) = 0;
	// The other vehicles and wrecks, and its own side's men on foot (man), whose middle is within `reach` of `at`: at most `max`
	// (h9_vehicle_move.h Other; a man is a small box). None by default.
	virtual int Vehicles(const V3& at, float reach, Other* out, int max) { return 0; }
};

// ---- the pilot -------------------------------------------------------------------------------------------------------------------------

struct Pilot
{
	int state = PILOT_OFF;
	V3 way[MAX_WAY];
	int n = 0, at = 1;          // the way's points; the one it heads for (way[at - 1] to way[at] is the stretch it is on)
	V3 goal = {0, 0, 0};
	float arrive = PILOT_ARRIVE;
	float share = 1.0f;         // of its top speed
	float clock = 0;            // its own seconds since it was given the way
	float left = 0;             // the way left, units across the floor
	V3 carrot = {0, 0, 0};      // the point ahead on the way it steers for
	// trouble ahead (the last look): how far past the nose, 1e9 none; which way to steer round it (+1 left, -1 right, 0 either)
	float nextLook = 0, trouble = 1e9f;
	int troubleSide = 0;
	int avoidSide = 0;          // the side it chose to steer round trouble that is the same either side (kept while it lasts)
	float descent = 0;          // the steepest fall of the floor ahead along its middle (rise over run, down positive)
	// standing while it should go; backing off
	float stall = 0, backUntil = -1;
	V3 stallFrom = {0, 0, 0};   // where the stall's clock started
	int backTurn = 0, backs = 0, replans = 0;
	int detours = 0;            // side points it put in its way to get round trouble, since its last headway
	float best = 1e9f;          // the least way left it has had since its last headway mark
	bool wantPlan = false;      // it asks its owner for a new way from where it stands (to the same goal)
	V3 stallAt = {0, 0, 0};     // and where it could not go: the place ahead of its nose when it asked (DriveNet::MarkBad)
	bool kturn = false;         // a wheeled hull backing round to a point behind it
	int buttons = 0;            // the keys of the last step
	// traffic (PilotTraffic, at each look): its owner says who it is
	int ent = 0, side = 0;      // its own entity (the yield's order: the lower goes first) and side
	float traffic = 1e9f;       // the nearest vehicle or friend in its path, how far past the nose (1e9 none)
	float trafficSpeed = 0;     // that one's speed along this one's way (+ going the same way)
	float swerve = 0;           // the offset across (+ left) that clears it, 0 none
	bool oncoming = false;      // it comes the other way
	bool yieldTo = false;       // no room to pass it and it goes first: this one waits short of it, and backs off if it comes on
	bool wedged = false;        // it stands in the way of the last stall: the stall's new way leaves the net as it is
	bool friendAhead = false;   // the nearest is its own side's (never run into)
	bool tight = false;         // something that never moves is near: it keeps close to its way, and cuts no corner
	bool wayClear = true;       // nothing that never moves stands between it and the point it steers for
	float lookShare = 1.0f;     // how much of the look ahead along its way it takes, so that this is so
	float pivot = 0, pivotYaw = 0, easeUntil = -1; // turning on the spot against a wall that lets it no farther: a little on (or back) first
	bool fixedAhead = false;    // the nearest never moves: a building, a set piece, a wreck
	int mets = 0;               // how many such ways it asked for since its last headway
	int fixedEnt = 0, metEnt = 0; // whose it is; the last one it ran into, and asked for a way round (its owner tells the net: PilotMet)
	float behind = 1e9f;        // the nearest vehicle or friend behind its tail (backing stops short of it)
	float waited = 0;           // seconds it has waited on traffic (a long wait turns into a stall's back-off)
	float touching = 0;         // seconds it has stood against a vehicle it means to go round (then it backs off a little)
};

// A pilot told to go: the way (from PlanWay) taken, its clocks started.
inline void PilotGo(Pilot& p, const V3* way, int n, const V3& goal, float arrive, float share)
{
	const int keep = n < MAX_WAY ? n : MAX_WAY;
	for (int i = 0; i < keep; i++)
		p.way[i] = way[i];
	p.n = keep;
	p.at = 1;
	p.goal = goal;
	p.arrive = arrive > 32 ? arrive : PILOT_ARRIVE;
	p.share = Clamp(share, 0.1f, 1.0f);
	p.state = keep >= 2 ? PILOT_DRIVE : PILOT_NOWAY;
	p.clock = 0;
	p.nextLook = 0;
	p.trouble = 1e9f;
	p.troubleSide = 0;
	p.stall = 0;
	p.stallFrom = way[0];
	p.avoidSide = 0;
	p.descent = 0;
	p.backUntil = -1;
	p.backs = 0;
	p.detours = 0;
	p.best = 1e9f;
	p.wantPlan = false;
	p.kturn = false;
	p.traffic = p.behind = 1e9f;
	p.trafficSpeed = p.swerve = p.waited = 0;
	p.oncoming = p.yieldTo = p.friendAhead = p.fixedAhead = p.wedged = p.tight = false;
	p.wayClear = true;
	p.lookShare = 1.0f;
	p.pivot = 0;
	p.easeUntil = -1;
}

// A new way from where it stands to the same goal (after a stall): its tries so far are kept.
inline void PilotReplanned(Pilot& p, const V3* way, int n)
{
	const int replans = p.replans, backs = p.backs;
	const float best = p.best;
	const float backing = p.fixedAhead && p.backUntil > p.clock ? p.backUntil - p.clock : 0; // it backs off to the end first
	const int turn = p.backTurn;
	PilotGo(p, way, n, p.goal, p.arrive, p.share);
	if (backing > 0)
		p.backUntil = backing;
	p.backTurn = turn;
	p.replans = replans;
	p.backs = backs > 0 ? backs - 1 : 0;
	p.best = best;
}

inline void PilotStop(Pilot& p, int state)
{
	p.state = state;
	p.wantPlan = false;
	p.kturn = false;
	p.backUntil = -1;
	if (state == PILOT_HOLD || state == PILOT_OFF)
		p.replans = 0;
}

// Where along a stretch a point lies (0 its start, 1 its end; beyond either end too).
inline float Along(const V3& a, const V3& b, const V3& at)
{
	const float dx = b.x - a.x, dy = b.y - a.y, l2 = dx * dx + dy * dy;
	return l2 > 1e-3f ? ((at.x - a.x) * dx + (at.y - a.y) * dy) / l2 : 1.0f;
}

// The way's stretch it is on brought up to date, the way left and the point `look` ahead along it.
// The point `need` units on along its way from `on`, the place on it where it is.
inline V3 WayPoint(const Pilot& p, const V3& on, float need)
{
	int i = p.at;
	V3 from = on;
	for (;;)
	{
		const float l = Dist2D(from, p.way[i]);
		if (need <= l || i == p.n - 1)
		{
			const float s = l > 1e-3f ? Clamp(need / l, 0, 1) : 1.0f;
			return Add(from, Mul(Sub(p.way[i], from), s));
		}
		need -= l;
		from = p.way[i];
		i++;
	}
}

inline void PilotFollow(Pilot& p, const V3& at, float reach, float look)
{
	while (p.at < p.n - 1)
	{
		const V3& a = p.way[p.at - 1];
		const V3& b = p.way[p.at];
		if (Dist2D(at, b) < reach || Along(a, b, at) >= 1.0f)
			p.at++;
		else
			break;
	}
	const V3& a = p.way[p.at - 1];
	const V3& b = p.way[p.at];
	const float u = Clamp(Along(a, b, at), 0, 1);
	V3 on = Add(a, Mul(Sub(b, a), u));
	float rest = Dist2D(on, b);
	float left = rest;
	for (int i = p.at; i + 1 < p.n; i++)
		left += Dist2D(p.way[i], p.way[i + 1]);
	p.left = left + Dist2D(at, on) * 0.5f;
	p.carrot = WayPoint(p, on, look);
}

// AN ENEMY SENTRY BY ITS WAY (st_ai_crush 1; mp.dll change 163): a tank's pilot drives over it when it stands before the nose and near the way. Where
// it goes through it to (a little past it), or false: too near for the speed it takes, too far, too much of a turn there or back, beyond its goal, or
// on the way already. What only the map or the other side can say (what lies between, mines, guns) its owner asks before PilotOver.
const float OVER_FAR = 700.0f, OVER_ASIDE = 220.0f, OVER_TURN = 30.0f, OVER_BACK = 60.0f;
inline int OverRejoins(const Pilot& p, const V3& at, const V3& through) // the first point of the way that lies past it
{
	int i = p.at;
	while (i < p.n - 1 && (p.way[i].x - through.x) * (through.x - at.x) + (p.way[i].y - through.y) * (through.y - at.y) <= 0)
		i++;
	return i;
}
inline bool PilotMayOver(const Pilot& p, const Type& t, const Body& b, const V3& sentry, V3& through)
{
	const V3 at = b.origin;
	const float d = Dist2D(at, sentry), half = t.length * 0.5f;
	if (p.state != PILOT_DRIVE || p.kturn || p.backUntil > p.clock || p.yieldTo || p.n + 2 > MAX_WAY || b.mo.speed < -CRAWL)
		return false;
	if (d > OVER_FAR || d < half + (b.mo.speed > SENTRY_HEAVY_SPEED * 1.3f ? 32.0f : 200.0f) || fabsf(sentry.z - at.z) > 80.0f)
		return false;
	if (fabsf(AngleDiff(Bearing(at, sentry), b.yaw)) > OVER_TURN || Dist2D(at, p.way[p.n - 1]) < d + half + Max(p.arrive, 64.0f))
		return false;
	float aside = 1e9f; // how far it stands from the way ahead
	V3 from = at;
	float run = 0;
	for (int i = p.at; i < p.n && run < OVER_FAR + half; i++)
	{
		const float u = Clamp(Along(from, p.way[i], sentry), 0, 1);
		aside = fminf(aside, Dist2D(Add(from, Mul(Sub(p.way[i], from), u)), sentry));
		run += Dist2D(from, p.way[i]);
		from = p.way[i];
	}
	if (aside > OVER_ASIDE || aside < t.width * 0.3f)
		return false;
	const V3 dir = Mul(Sub(sentry, at), 1.0f / d);
	through = Add(sentry, Mul(dir, half + 48.0f));
	through.z = sentry.z;
	return fabsf(AngleDiff(Bearing(through, p.way[OverRejoins(p, at, through)]), Bearing(at, through))) <= OVER_BACK;
}
// Its way goes over it: from where it is through there, then on along what is left.
inline void PilotOver(Pilot& p, const Body& b, const V3& through)
{
	const int rest = OverRejoins(p, b.origin, through), n = p.n - rest;
	V3 way[MAX_WAY];
	for (int i = 0; i < n; i++)
		way[i] = p.way[rest + i];
	p.way[0] = b.origin;
	p.way[1] = through;
	for (int i = 0; i < n; i++)
		p.way[2 + i] = way[i];
	p.n = n + 2;
	p.at = 1;
	p.best = 1e9f;
	p.trouble = 1e9f;
	p.nextLook = 0;
}

// The sharpest bend of the way within `ahead` units, and how far off it is.
inline float PilotBend(const Pilot& p, const V3& at, float ahead, float& dist)
{
	float worst = 0;
	dist = 1e9f;
	float run = Dist2D(at, p.way[p.at]);
	for (int i = p.at; i + 1 < p.n && run < ahead; i++)
	{
		const V3& prev = i == p.at ? at : p.way[i - 1];
		const float in = Bearing(prev, p.way[i]), out = Bearing(p.way[i], p.way[i + 1]);
		const float bend = fabsf(AngleDiff(out, in));
		if (bend > worst)
		{
			worst = bend;
			dist = run;
		}
		run += Dist2D(p.way[i], p.way[i + 1]);
	}
	return worst;
}

// The speed a bend allows: full under 15 degrees, a quarter at 115 and past it.
inline float BendSpeed(float top, float bend)
{
	return top * Clamp(1.0f - (bend - 15.0f) / 133.0f, 0.25f, 1.0f);
}

// The speed from which it stops within `room` braking at half its brakes (a little in hand), never under a crawl while there is room.
inline float StopSpeed(const Type& t, float room)
{
	return room <= 0 ? 0 : sqrtf(2.0f * t.brake * 0.5f * room) + CRAWL;
}

// A look ahead: the floor, water and walls in its path at two distances past the nose, across its width. trouble: the nearest of them
// past the nose (1e9 none); troubleSide: +1 the left is clearer, -1 the right, 0 the same.
inline void PilotLook(Pilot& p, const Type& t, const Body& b, Sense& s)
{
	const bool backing = b.mo.speed < -CRAWL || p.kturn || p.backUntil > p.clock;
	const float yaw = backing ? Mod360(b.yaw + 180.0f) : b.yaw;
	const float c = cosf(yaw * RAD), sn = sinf(yaw * RAD);
	const V3 fwd = Make(c, sn, 0), right = Make(sn, -c, 0);
	const V3 nose = Add(b.origin, Mul(fwd, t.length * 0.5f));
	const float speed = fabsf(b.mo.speed);
	const float d[2] = {64.0f, 64.0f + Clamp(speed * 0.75f, 112.0f, 480.0f)};
	const float lat[3] = {-t.width * 0.45f, 0.0f, t.width * 0.45f};
	p.trouble = 1e9f;
	p.descent = 0;
	int bad[3] = {0, 0, 0};
	const float mid = t.height * 0.5f;
	for (int k = 0; k < 2; k++)
		for (int j = 0; j < 3; j++)
		{
			const V3 at = Add(Add(nose, Mul(fwd, d[k])), Mul(right, lat[j]));
			const float run = d[k] + t.length * 0.5f; // from the hull's middle, where the ground is known
			const float rise = Max(t.maxStep * 2.0f, run * 0.6f), drop = Max(t.maxStep * 2.5f, run * 0.6f);
			float z = 0;
			bool wrong = !s.Floor(at.x, at.y, b.origin.z + rise, b.origin.z - drop, z);
			if (!wrong && j == 1)
				p.descent = Max(p.descent, (b.origin.z - z) / run);
			if (!wrong && s.Wet(Make(at.x, at.y, z + 10.0f)))
				wrong = true;
			if (!wrong)
			{
				const V3 from = Add(Add(b.origin, Mul(right, lat[j])), Make(0, 0, mid));
				const V3 to = Make(at.x, at.y, Max(z, b.origin.z) + mid);
				if (s.Free(from, to) < 1.0f)
					wrong = true;
			}
			if (wrong)
			{
				bad[j] += 2 - k; // the near look counts more
				if (j == 1 || k == 0)
					p.trouble = d[k] < p.trouble ? d[k] : p.trouble;
			}
		}
	// right is lat -: bad[0] the right, bad[2] the left
	p.troubleSide = bad[0] == bad[2] ? 0 : (bad[0] > bad[2] ? 1 : -1);
	if (backing)
		p.troubleSide = -p.troubleSide;
}

// Another vehicle's (or a man's) box in this one's frame, from its middle along `yaw`: how far ahead its nearest point is, how far
// ahead its farthest, and its span across (+ left).
inline void InFrame(const Other& o, const V3& at, float yaw, float& xlo, float& xhi, float& ylo, float& yhi)
{
	const float c = cosf(yaw * RAD), sn = sinf(yaw * RAD), oc = cosf(o.yaw * RAD), os = sinf(o.yaw * RAD);
	xlo = ylo = 1e9f;
	xhi = yhi = -1e9f;
	for (int k = 0; k < 4; k++)
	{
		const float lx = (k & 1) ? o.halfLength : -o.halfLength, ly = (k & 2) ? o.halfWidth : -o.halfWidth;
		const float dx = o.origin.x + lx * oc - ly * os - at.x, dy = o.origin.y + lx * os + ly * oc - at.y;
		const float x = dx * c + dy * sn, y = -dx * sn + dy * c;
		xlo = x < xlo ? x : xlo;
		xhi = x > xhi ? x : xhi;
		ylo = y < ylo ? y : ylo;
		yhi = y > yhi ? y : yhi;
	}
}

// The part of a hull past `from` along `yaw` (ahead) or behind -`from` (its tail): as InFrame, false when none of it is there. A wall along
// its side, or at its tail, is not in its path.
inline bool InFramePast(const Other& o, const V3& at, float yaw, float from, bool ahead, float& xlo, float& xhi, float& ylo, float& yhi)
{
	const float c = cosf(yaw * RAD), sn = sinf(yaw * RAD), oc = cosf(o.yaw * RAD), os = sinf(o.yaw * RAD), sign = ahead ? 1.0f : -1.0f;
	float px[4], py[4];
	for (int k = 0; k < 4; k++)
	{
		const float lx = (k == 1 || k == 2) ? o.halfLength : -o.halfLength, ly = k >= 2 ? o.halfWidth : -o.halfWidth;
		const float dx = o.origin.x + lx * oc - ly * os - at.x, dy = o.origin.y + lx * os + ly * oc - at.y;
		px[k] = dx * c + dy * sn;
		py[k] = -dx * sn + dy * c;
	}
	xlo = ylo = 1e9f;
	xhi = yhi = -1e9f;
	auto take = [&](float x, float y) {
		xlo = x < xlo ? x : xlo;
		xhi = x > xhi ? x : xhi;
		ylo = y < ylo ? y : ylo;
		yhi = y > yhi ? y : yhi;
	};
	for (int k = 0; k < 4; k++)
	{
		const int j = (k + 1) & 3;
		const float a = px[k] * sign - from, b = px[j] * sign - from;
		if (a >= 0)
			take(px[k], py[k]);
		if ((a >= 0) != (b >= 0))
			take(sign * from, py[k] + (py[j] - py[k]) * (a / (a - b)));
	}
	return xlo <= xhi;
}

// The traffic (at each look; a list from Sense::Vehicles, no trace but the two lines that ask whether there is room to pass): the
// nearest vehicle, wreck or man of its own side in its path ahead (its width and PILOT_CLEAR each side, from its tail to `look`
// past the nose), and whether to follow it, swerve round it (the offset across that clears it, to the right of one coming at it), or
// yield to it; and the nearest behind it (what a back-off stops short of). The enemy's men are no obstacle: it drives at them.
inline void PilotTraffic(Pilot& p, const Type& t, const Body& b, Sense& s, float look)
{
	p.traffic = p.behind = 1e9f;
	p.trafficSpeed = 0;
	p.swerve = 0;
	p.oncoming = p.yieldTo = p.friendAhead = p.fixedAhead = false;
	Other near[MAX_OTHERS];
	const float hl = t.length * 0.5f, hw = t.width * 0.5f;
	const int n = s.Vehicles(b.origin, look + t.length + 300.0f, near, MAX_OTHERS);
	// what never moves near it: the point it steers for no farther along its way than it can go to in a straight line
	p.tight = false;
	p.wayClear = true;
	p.lookShare = 1.0f;
	const Other* fixed[MAX_OTHERS];
	int nFixed = 0;
	for (int i = 0; i < n && i < MAX_OTHERS; i++)
		if (near[i].wreck && !Climbable(t, b, near[i]) && LineMeets(near[i], b.origin, b.origin, look + hl) &&
			!LineMeets(near[i], p.goal, p.goal, hw + 40.0f)) // what it was sent to is no obstacle: it drives up to it
			fixed[nFixed++] = &near[i];
	if (nFixed > 0 && p.n >= 2)
	{
		const V3 &wa = p.way[p.at - 1], &wb = p.way[p.at];
		const V3 on = Add(wa, Mul(Sub(wb, wa), Clamp(Along(wa, wb, b.origin), 0, 1)));
		// does its way itself run into one (nobody told the net)? Then it swerves round it, as round a parked vehicle
		bool through = false;
		V3 from = on;
		float rest = look + hl;
		for (int k = p.at; k < p.n && rest > 0 && !through; k++)
		{
			const float l = Dist2D(from, p.way[k]);
			const V3 to = l > rest ? Add(from, Mul(Sub(p.way[k], from), rest / l)) : p.way[k];
			for (int i = 0; i < nFixed && !through; i++)
				if ((through = LineMeets(*fixed[i], from, to, hw)) && fixed[i]->ent > 0 && fixed[i]->ent != p.metEnt && p.mets < PILOT_METS)
				{
					// a building nobody told it of, right before it: a way round it at once
					p.metEnt = fixed[i]->ent;
					p.mets++;
					p.wedged = false;
					p.wantPlan = true;
					p.stallAt = fixed[i]->origin;
				}
			rest -= l;
			from = to;
		}
		p.wayClear = !through;
		const float shares[4] = {1.0f, 0.6f, 0.35f, 0.2f};
		for (int k = 0; k < 4 && !through; k++)
		{
			const V3 to = WayPoint(p, on, look * shares[k]);
			p.wayClear = true;
			for (int i = 0; i < nFixed && p.wayClear; i++)
			{
				p.tight = p.tight || LineMeets(*fixed[i], b.origin, b.origin, hl + 80.0f);
				const float grow = LineMeets(*fixed[i], b.origin, b.origin, hw + 12.0f) ? hw * 0.5f : hw + 12.0f; // already beside it
				p.wayClear = !LineMeets(*fixed[i], b.origin, to, grow);
			}
			p.lookShare = shares[k];
			if (p.wayClear)
				break;
		}
	}
	int best = -1;
	float bestLo = 0, bestHi = 0;
	for (int i = 0; i < n && i < MAX_OTHERS; i++)
	{
		const Other& o = near[i];
		if (o.man && (p.side == 0 || o.side != p.side))
			continue;
		if (Climbable(t, b, o))
			continue; // a set piece it drives over
		if (fabsf(o.origin.z - b.origin.z) > Max(t.height, o.height) + 48.0f)
			continue; // on a bridge over it, in a ford under it
		float xlo, xhi, ylo, yhi;
		if (o.wreck)
		{
			// what never moves: the part of it before the nose, and the part behind the tail, each for itself
			if (InFramePast(o, b.origin, b.yaw, hl * 0.8f, false, xlo, xhi, ylo, yhi) && yhi > -hw && ylo < hw && -xhi - hl < p.behind && -xhi - hl <= look * 0.5f)
				p.behind = Max(0, -xhi - hl);
			if (!InFramePast(o, b.origin, b.yaw, hl * 0.8f, true, xlo, xhi, ylo, yhi))
				continue;
		}
		else
			InFrame(o, b.origin, b.yaw, xlo, xhi, ylo, yhi);
		const float clear = o.wreck && p.wayClear ? 6.0f : PILOT_CLEAR; // along a wall it may go close, when its way does
		if (yhi < -(hw + clear) || ylo > hw + clear)
			continue; // beside its path
		if (xhi > -hl && xlo - hl <= look && Max(0, xlo - hl) < p.traffic)
		{
			p.traffic = Max(0, xlo - hl);
			best = i;
			bestLo = ylo;
			bestHi = yhi;
		}
		if (xlo < hl && -xhi - hl < p.behind && -xhi - hl <= look * 0.5f)
			p.behind = Max(0, -xhi - hl);
	}
	if (best < 0)
		return;
	const Other& o = near[best];
	const float along = cosf(AngleDiff(o.yaw, b.yaw) * RAD);
	p.trafficSpeed = o.speed * along;
	p.oncoming = !o.man && along < -0.5f && (o.speed > CRAWL || o.piloted);
	p.friendAhead = p.side != 0 && o.side == p.side;
	p.fixedAhead = o.wreck;
	p.fixedEnt = o.wreck ? o.ent : 0;
	if (p.fixedAhead && p.wayClear)
		return; // only its nose points at it: it turns to its way first
	// going its way about as fast as this one would: it follows (no swerve)
	if (!o.man && p.trafficSpeed > Max(CRAWL * 2.0f, fabsf(b.mo.speed) * 0.5f))
		return;
	// the offset across that clears it: right of one coming at it, else the nearer side (the side it chose, when they are alike)
	const float left = bestHi + PILOT_CLEAR + hw, right = bestLo - PILOT_CLEAR - hw;
	float off = fabsf(left) < fabsf(right) ? left : right;
	if (fabsf(fabsf(left) - fabsf(right)) < 24.0f && p.avoidSide != 0)
		off = p.avoidSide > 0 ? left : right;
	if (p.oncoming)
		off = right;
	// room for it: from its middle out to that side, then on past the other
	const float c = cosf(b.yaw * RAD), sn = sinf(b.yaw * RAD);
	const V3 fwd = Make(c, sn, 0), leftDir = Make(-sn, c, 0);
	const float out = off + (off > 0 ? hw : -hw) * 0.5f;
	const V3 mid = Add(b.origin, Make(0, 0, t.height * 0.5f));
	const V3 aside = Add(mid, Mul(leftDir, out));
	const bool room = fabsf(off) < t.width * 2.5f && s.Free(mid, aside) >= 1.0f &&
		s.Free(aside, Add(aside, Mul(fwd, p.traffic + hl + o.halfLength * 2.0f))) >= 1.0f;
	if (room)
	{
		p.swerve = off;
		return;
	}
	// no room to pass one that will move: the lower entity goes first, the other waits short of it (and backs when it comes on)
	if (!o.man && !o.wreck && (o.piloted || fabsf(o.speed) > CRAWL))
		p.yieldTo = p.oncoming ? (p.ent == 0 || o.ent == 0 || p.ent > o.ent) : false;
}

const int PILOT_DETOURS = 6;      // side points it may put in its way before it gives that up (until headway)
const float PILOT_DETOUR = 520.0f; // how far off to the side a side point lies

// Round trouble with no net to show the way (a pool, a wreck, the end of a wall): a point PILOT_DETOUR off, turned from the way's
// bearing by 45, 75, then 105 degrees, the side it chose first, where the floor is, dry, and the line there and its middle are clear.
// It is put in the way as the next point. False when none is.
inline bool PilotDetour(Pilot& p, const Type& t, const Body& b, Sense& s, int side)
{
	if (p.detours >= PILOT_DETOURS || p.n >= MAX_WAY)
		return false;
	const float bearing = Bearing(b.origin, p.carrot);
	const float turns[3] = {45.0f, 75.0f, 105.0f};
	Other near[MAX_OTHERS];
	const int nNear = s.Vehicles(b.origin, PILOT_DETOUR + t.length, near, MAX_OTHERS);
	const float mid = t.height * 0.5f;
	for (int k = 0; k < 6; k++)
	{
		const float a = (bearing + turns[k / 2] * (k % 2 == 0 ? side : -side)) * RAD;
		bool ok = true;
		V3 spot = b.origin;
		for (int half = 1; half <= 2 && ok; half++)
		{
			const float d = PILOT_DETOUR * half * 0.5f;
			const float x = b.origin.x + cosf(a) * d, y = b.origin.y + sinf(a) * d;
			float z = 0;
			ok = s.Floor(x, y, b.origin.z + Max(t.maxStep * 2.0f, d * 0.6f), b.origin.z - Max(t.maxStep * 2.5f, d * 0.6f), z) &&
				 !s.Wet(Make(x, y, z + 10.0f));
			spot = Make(x, y, z);
		}
		if (ok)
			ok = s.Free(Add(b.origin, Make(0, 0, mid)), Add(spot, Make(0, 0, mid))) >= 1.0f;
		for (int i = 0; i < nNear && ok; i++) // nor through a building, a wreck or a vehicle that stands there
			if (!near[i].man && !Climbable(t, b, near[i]) && !LineMeets(near[i], b.origin, b.origin, t.width * 0.5f))
				ok = !LineMeets(near[i], b.origin, spot, t.width * 0.5f + 16.0f);
		if (!ok)
			continue;
		for (int i = p.n; i > p.at; i--)
			p.way[i] = p.way[i - 1];
		p.way[p.at] = spot;
		p.n++;
		p.detours++;
		return true;
	}
	return false;
}

// One step of the pilot: the driver's keys (BTN_*) for a step of dt, with the body as it stands and its top speed. It looks ahead
// through `s` every PILOT_SENSE (s may be NULL: it sees nothing). Its state moves on as it goes (DRIVE to ARRIVED, STUCK or a new way
// asked for: wantPlan).
inline int PilotStep(Pilot& p, const Type& t, float top, const Body& b, Sense* s, float dt)
{
	p.clock += dt;
	if (p.state != PILOT_DRIVE || p.n < 2)
	{
		p.kturn = false;
		return p.buttons = BTN_JUMP; // it stands, braked
	}
	const V3 at = b.origin;
	const float speed = b.mo.speed, aspeed = fabsf(speed);
	const bool wheeled = t.drive == DRIVE_WHEELED;
	const float look = Clamp(aspeed + 150.0f, 220.0f, 800.0f);
	PilotFollow(p, at, p.tight ? t.length * 0.3f : Max(t.length * 0.75f, Clamp(p.arrive * 0.5f, 64.0f, 256.0f)), look * p.lookShare);
	// there
	// (or as near as it gets behind its own side's standing there before it: a column sent to one place parks behind its head; an
	// enemy's or a wreck in the way is no arrival, seen live: two of a column stopped short behind the other side's parked vehicles)
	if (p.at == p.n - 1 && (Dist2D(at, p.way[p.n - 1]) <= p.arrive || p.left <= p.arrive * 0.5f ||
		(p.traffic < t.length && p.friendAhead && fabsf(p.trafficSpeed) < CRAWL && !p.oncoming && p.left < p.arrive + t.length * 2.0f)))
	{
		PilotStop(p, PILOT_ARRIVED);
		return p.buttons = BTN_JUMP;
	}
	// the look ahead
	if (s && p.clock >= p.nextLook)
	{
		p.nextLook = p.clock + (aspeed > 150.0f ? PILOT_SENSE : PILOT_SENSE * 2.0f);
		PilotLook(p, t, b, *s);
		PilotTraffic(p, t, b, *s, look);
	}
	float err = AngleDiff(Bearing(at, p.carrot), b.yaw);
	// round a vehicle in its path: the bearing that puts it the offset across that clears it by the time it is beside it
	// (the way's pull mostly let go of until it is past: the two would meet half way, on the other's corner)
	if (p.swerve != 0 && p.backUntil <= p.clock)
		err = err * 0.25f + Clamp(atan2f(p.swerve, Max(p.traffic * 0.8f, 80.0f)) / RAD, -60.0f, 60.0f);
	// steering round trouble ahead: toward the clearer side, harder the nearer it is
	if (p.trouble >= look)
		p.avoidSide = 0;
	else if (p.backUntil <= p.clock)
	{
		if (p.avoidSide == 0)
			p.avoidSide = p.troubleSide != 0 ? p.troubleSide : (err >= 0 ? 1 : -1);
		const int side = p.troubleSide != 0 ? p.troubleSide : p.avoidSide;
		err += side * Clamp(50.0f * (1.0f - p.trouble / look) + 20.0f, 20.0f, 60.0f);
	}
	// the speed it wants
	float want = top * p.share;
	const float aerr = fabsf(err);
	if (aerr > 12.0f)
		want *= Clamp(1.1f - aerr / 60.0f, 0.15f, 1.0f);
	float bendAt;
	const float bend = PilotBend(p, at, Max(look * 1.5f, 400.0f), bendAt);
	want = fminf(want, sqrtf(BendSpeed(top, bend) * BendSpeed(top, bend) + 2.0f * t.brake * 0.5f * Max(0, bendAt - t.length * 0.5f)));
	want = fminf(want, StopSpeed(t, p.left - p.arrive * 0.4f));
	if (p.trouble < 1e8f)
		want = fminf(want, StopSpeed(t, p.trouble - 80.0f));
	// traffic: behind one going its way at a spacing (more with speed); short of one it yields to; round one it swerves round, slower
	// the nearer; short of one in its path it cannot pass
	bool held = false;
	if (p.traffic < 1e8f)
	{
		float limit;
		if (p.yieldTo)
			limit = StopSpeed(t, p.traffic - PILOT_YIELD);
		else if (p.swerve != 0)
			limit = top * Clamp(p.traffic / (fabsf(p.swerve) * 8.0f + 1.0f), 0.2f, 1.0f); // the time the shift across takes
		else if (p.trafficSpeed > CRAWL)
			limit = Max(0, p.trafficSpeed + (p.traffic - (PILOT_SPACING + p.trafficSpeed * 0.5f)) * 1.2f);
		else
			limit = StopSpeed(t, p.traffic - 40.0f);
		if (limit < want)
		{
			want = limit;
			held = want < CRAWL;
		}
	}
	// a steep way down ahead (a ramp off a plateau): slower, so that it does not leave the ground at its top
	if (p.descent > 0.12f)
		want = fminf(want, top * Clamp(1.0f - (p.descent - 0.12f) * 2.5f, 0.4f, 1.0f));
	// headway: the way left shorter than it has been
	if (p.left < p.best - PILOT_HEADWAY)
	{
		p.best = p.left;
		p.backs = 0;
		p.replans = 0;
		p.detours = 0;
		p.mets = 0;
	}
	int push = 0, turn = 0;
	bool brake = false;
	// backing off (a stall): back with the wheels turned so the nose swings toward the way, then try again
	if (p.backUntil > p.clock)
	{
		push = -1;
		turn = wheeled ? p.backTurn : -p.backTurn;
		if (p.trouble < 80.0f || p.behind < 40.0f || p.backUntil - p.clock <= dt) // trouble behind as well, or done: it looks ahead again at once
		{
			p.backUntil = p.clock;
			p.trouble = 1e9f;
			p.behind = 1e9f;
			p.nextLook = p.clock;
		}
		return p.buttons = (push < 0 ? BTN_BACK : 0) | (turn > 0 ? BTN_MOVELEFT : (turn < 0 ? BTN_MOVERIGHT : 0));
	}
	// against one it means to go round, standing: a short back-off away from it, then round again (no stall counted)
	p.touching = p.swerve != 0 && p.traffic < 8.0f && aspeed < CRAWL * 2.0f ? p.touching + dt : 0;
	if (p.touching > 0.6f && p.behind > 80.0f)
	{
		p.touching = 0;
		p.backUntil = p.clock + PILOT_BACK * 0.6f;
		p.backTurn = (p.swerve > 0 ? -1 : 1) * (wheeled ? 1 : -1);
		p.stall = 0;
		p.stallFrom = at;
		return p.buttons = BTN_BACK;
	}
	// yielding, and the one it yields to comes on: it backs off straight out of the way, no stall counted
	if (p.yieldTo && p.traffic < PILOT_YIELD * 0.75f && aspeed < CRAWL * 2.0f && p.behind > 80.0f)
	{
		p.backUntil = p.clock + PILOT_BACK;
		p.backTurn = 0; // straight back, in its lane
		p.stall = 0;
		p.stallFrom = at;
		return p.buttons = BTN_BACK;
	}
	// standing while it should go
	// the stall's clock: no move of PILOT_MOVED for PILOT_STALL while it should go (a pivot in place is time enough within it)
	const bool shouldGo = p.left > p.arrive;
	// held by traffic it waits (no stall), up to PILOT_WAIT: then it is a stall, by a vehicle
	// (what never moves is not waited for)
	// (a look that sees no traffic for a moment, as it turns on the spot, does not begin the wait anew: it stood so for minutes)
	p.waited = aspeed >= CRAWL * 2.0f || Dist2D(at, p.stallFrom) > PILOT_MOVED ? 0 : (held ? p.waited + dt : p.waited);
	const float patience = p.fixedAhead ? PILOT_WAIT_FIXED : PILOT_WAIT;
	if (!shouldGo || Dist2D(at, p.stallFrom) > PILOT_MOVED || (held && p.waited < patience))
	{
		p.stall = 0;
		p.stallFrom = at;
	}
	else
		p.stall += dt;
	if (held && p.waited >= patience)
		p.stall = PILOT_STALL;
	if (p.stall >= PILOT_STALL)
	{
		p.stall = 0;
		p.stallFrom = at;
		p.waited = 0;
		p.wedged = p.traffic < t.length && !p.fixedAhead; // a vehicle in the way: the new way leaves the net's points as they are
		p.avoidSide = -p.avoidSide; // the other way round next time
		p.kturn = false;
		// near enough, with trouble in the way of the last of it: there
		if (p.at == p.n - 1 && p.left < p.arrive * 2.5f && (p.trouble < 1e8f || (p.fixedAhead && p.traffic < t.length)))
		{
			PilotStop(p, PILOT_ARRIVED);
			return p.buttons = BTN_JUMP;
		}
		if (p.fixedAhead && p.fixedEnt > 0 && p.fixedEnt != p.metEnt && p.mets < PILOT_METS)
		{
			p.mets++;
			// a building nobody told it of: a way round it at once
			p.metEnt = p.fixedEnt;
			p.replans = 0;
			p.wantPlan = true;
			const float c = cosf(b.yaw * RAD), sn = sinf(b.yaw * RAD);
			p.stallAt = Add(at, Make(c * t.length, sn * t.length, 0));
		}
		else if (++p.backs > PILOT_BACKS)
		{
			p.backs = 0;
			if (++p.replans > PILOT_REPLANS)
			{
				PilotStop(p, PILOT_STUCK);
				return p.buttons = BTN_JUMP;
			}
			p.wantPlan = true;
			const float c = cosf(b.yaw * RAD), sn = sinf(b.yaw * RAD);
			p.stallAt = Add(at, Make(c * t.length, sn * t.length, 0));
		}
		// trouble ahead and no way round it in the way: a side point round it
		if (s && !p.wantPlan && (p.trouble < 1e8f || (p.fixedAhead && p.traffic < t.length)))
			PilotDetour(p, t, b, *s, p.avoidSide != 0 ? p.avoidSide : (err >= 0 ? 1 : -1));
		p.backUntil = p.clock + PILOT_BACK;
		p.backTurn = (err >= 0 ? -1 : 1) * (p.backs % 2 == 0 ? -1 : 1); // the other way round each second time
		p.trouble = 1e9f; // what it saw was ahead: it looks behind at once
		p.nextLook = p.clock;
		return p.buttons = BTN_BACK;
	}
	if (wheeled)
	{
		// a point behind: back round to it (a K-turn) until it is well ahead
		if (!p.kturn && aerr > 115.0f && aspeed < 120.0f)
			p.kturn = true;
		else if (p.kturn && aerr < 55.0f)
			p.kturn = false;
		if (p.kturn)
		{
			const float lock = t.maxSteer;
			const float wantSteer = err >= 0 ? -lock : lock; // backing, the wheels turned away turn the nose toward it
			turn = wantSteer > b.mo.steer + 1.5f ? 1 : (wantSteer < b.mo.steer - 1.5f ? -1 : 0);
			if (speed > CRAWL)
				brake = true;
			else
				push = -1;
		}
		else
		{
			// the wheels set for the turn the point needs: a yaw rate by the error, the steer that gives it at this speed
			const float wheelbase = Max(t.frontDist + t.rearDist, 1.0f);
			const float rate = Clamp(err * 2.2f, -70.0f, 70.0f);
			float wantSteer = atanf(rate * RAD * wheelbase / Max(aspeed, 60.0f)) / RAD;
			if (speed < -CRAWL)
				wantSteer = -wantSteer;
			wantSteer = Clamp(wantSteer, -t.maxSteer, t.maxSteer);
			turn = wantSteer > b.mo.steer + 1.5f ? 1 : (wantSteer < b.mo.steer - 1.5f ? -1 : 0);
			if (aspeed < want - 25.0f || (speed < 0 && want > 0))
				push = speed < -CRAWL ? 0 : 1;
			if (speed < -CRAWL || speed > want + 40.0f)
				brake = true;
		}
	}
	else
	{
		// tracked: pivots in place when it faces far off, else turns as it goes
		if (aerr > 40.0f || (aerr > 6.0f && p.fixedAhead && p.wayClear && p.traffic < t.length * 0.4f))
		{
			turn = err > 0 ? 1 : -1;
			if (aspeed > 80.0f)
				brake = true;
			// its tail or its nose stands against a wall: out of there first, the way that is free
			if (fabsf(AngleDiff(b.yaw, p.pivotYaw)) > 2.0f || aspeed > CRAWL * 3.0f)
			{
				p.pivotYaw = b.yaw;
				p.pivot = 0;
			}
			else if ((p.pivot += dt) > 0.5f)
			{
				p.pivot = 0;
				p.easeUntil = p.clock + 0.9f;
			}
			if (p.easeUntil > p.clock)
			{
				turn = 0;
				brake = false;
				push = p.traffic > 40.0f && p.trouble > 80.0f ? 1 : -1;
			}
		}
		else
		{
			turn = aerr > 3.0f ? (err > 0 ? 1 : -1) : 0;
			if (aspeed < want - 25.0f || (speed < 0 && want > 0))
				push = speed < -CRAWL ? 0 : 1;
			if (speed < -CRAWL || speed > want + 40.0f)
				brake = true;
		}
	}
	if (want < CRAWL && aspeed < CRAWL * 2.0f && !p.kturn && !(t.drive == DRIVE_TRACKED && turn != 0 && push == 0))
		brake = true;
	if (brake)
		push = 0;
	return p.buttons = (brake ? BTN_JUMP : 0) | (push > 0 ? BTN_FORWARD : (push < 0 ? BTN_BACK : 0)) |
					   (turn > 0 ? BTN_MOVELEFT : (turn < 0 ? BTN_MOVERIGHT : 0));
}

// ---- the AI gunner (h9_vehicle_ai.h): a vehicle whose turret nobody lays, with an AI at its wheel, lays and fires it itself ----------

enum
{
	GUN_INFANTRY,
	GUN_VEHICLE,
	GUN_BUILDING
};
const float GUN_LOOK = 0.4f;       // seconds between two looks for a target
const float GUN_SETTLE = 0.5f;     // laid on it this long before the first shot
const float GUN_CANNON_REACH = 6000.0f, GUN_MG_REACH = 3500.0f, GUN_CANNON_NEAR = 350.0f;

// A target's score, lower first: its distance, shortened for what the gun is for (the cannon for vehicles and buildings, an MG for
// infantry), as RCBot's gunners choose (rcbot CHANGE 31, objplan::vehTargetScore).
inline float GunnerScore(float dist, int kind, bool cannon)
{
	if (cannon)
		return kind == GUN_INFANTRY ? dist : dist * 0.5f;
	return kind == GUN_INFANTRY ? dist * 0.6f : dist;
}

// Whether a target at `dist` is within the gun's work: men from no farther than `men` for an MG (0: as far as the rest), for past it a man
// on foot has nothing to answer with and does not see what kills him.
inline bool GunnerReaches(float dist, int kind, bool cannon, float men)
{
	return dist <= (cannon ? GUN_CANNON_REACH : GUN_MG_REACH) && (cannon || kind != GUN_INFANTRY || men <= 0 || dist <= men);
}

// One of its own side near the line from the gun `from` to the target `to`: within `round` of it, before the target. The gunner holds his
// fire, or takes another target. `near`: closer to the gun than this he stands under the barrel, not in the line.
const float GUN_FRIEND_ROUND = 44.0f, GUN_FRIEND_UNDER = 60.0f;
inline bool FriendInLine(const V3& from, const V3& to, const V3& man, float round = GUN_FRIEND_ROUND)
{
	const float x = to.x - from.x, y = to.y - from.y, z = to.z - from.z;
	const float length = sqrtf(x * x + y * y + z * z);
	if (length < 1)
		return false;
	const float mx = man.x - from.x, my = man.y - from.y, mz = man.z - from.z;
	const float along = (mx * x + my * y + mz * z) / length;
	if (along < GUN_FRIEND_UNDER || along > length)
		return false;
	const float dx = mx - x / length * along, dy = my - y / length * along, dz = mz - z / length * along;
	return dx * dx + dy * dy + dz * dz < round * round;
}

// The same for the cannon's shell: a man of its own side within `radius` of where it lands.
inline bool FriendInBlast(const V3& at, const V3& man, float radius)
{
	const float x = man.x - at.x, y = man.y - at.y, z = man.z - at.z;
	return x * x + y * y + z * z < radius * radius;
}

// Whether the AI gunner fires now: laid within its tolerance (the cannon 2.5 degrees, an MG 5) for GUN_SETTLE, and the cannon not at
// something so near that its own splash would reach it.
inline bool GunnerFires(float err, float laidFor, bool cannon, float dist, float blur = 1)
{
	if (cannon && dist < GUN_CANNON_NEAR)
		return false;
	return err <= (cannon ? 2.5f : 5.0f) && laidFor >= GUN_SETTLE * blur;
}

// Haze and weather (the cvar h9_ai_sight, worked out by h9_weather.sma once a second: how far a player can make out a man now, 0 no
// limit): nothing farther is picked or fired at, and from SIGHT_NEAR of it on the gunner is slower and wilder, twice so at the limit.
// The same sums as h9_ai_sight.inc's H9_SightReach and H9_SightBlur, which the plugins, the soldiers and the bots go by.
const float SIGHT_NEAR = 0.6f;
inline bool SightReach(float sight, float dist) { return sight <= 0 || dist <= sight; }
inline float SightBlur(float sight, float dist)
{
	if (sight <= 0)
		return 1;
	return 1 + Clamp((dist - sight * SIGHT_NEAR) / (sight * (1 - SIGHT_NEAR)), 0, 1);
}

const float SIGHT_LARGE = 1.3f; // a vehicle or a building is made out this much farther than a man
inline float SightOf(float sight, bool man) { return sight > 0 && !man ? sight * SIGHT_LARGE : sight; }

// A ground vehicle's own smoke (h9_vehicle.cpp Decoy) is a cloud about this far round its hull: a line through it shows nobody, on either
// side, nor to who stands in it.
const float SMOKE_ROUND = 60.0f;
inline bool SmokeBetween(V3 from, V3 to, V3 middle, float round)
{
	const V3 d = Sub(to, from), m = Sub(middle, from);
	const float len2 = Dot(d, d), u = len2 > 1e-3f ? Clamp(Dot(m, d) / len2, 0, 1) : 0;
	return Len(Sub(m, Mul(d, u))) < round;
}

// The cannon's lift over the straight line to a target `dist` away, for a shell at `speed` under `gravity` (degrees up).
inline float GunnerLift(float dist, float speed, float gravity)
{
	if (speed <= 1 || dist <= 0)
		return 0;
	const float t = dist / speed;
	return atanf(0.5f * gravity * t * t / dist) / RAD;
}

} // namespace h9veh
