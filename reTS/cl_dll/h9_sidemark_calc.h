// ---- H9 Strategy: the side mark on a man's body: where it lies ---------------------------------------------------------------------------------
// The mark is cut out of the model's own triangles, so it fits any uniform and moves with its bones. Each side has its own PLACE on the body as well
// as its colour, so nobody needs to tell the colours apart:
//   side 1   a band round each upper arm
//   side 2   a sash from the left shoulder to the right hip, before and behind
//   side 3   a band round the head
//   side 4   a band round each thigh
//   neutral  a belt round the chest
// Cut once for each model in the pose its bones rest in; each frame only the vertices it needs are put where the bones are. Far off, where a man is
// a few dozen pixels, a plain ring round the same place stands in for it (Ring): a dozen or two triangles in place of hundreds.
// No engine in here (h9_sidemark.cpp has it); tested by cl_dll/tests/sidemark_test.cpp.
#pragma once

#include <math.h>
#include <string.h>
#include <array>
#include <map>
#include <vector>

#include "h9_bonenames.h"

namespace h9mark
{
enum
{
	NONE = 0, // sides are 1 to 4
	NEUTRAL = 5,
	KINDS
};

struct V3
{
	float x, y, z;
};
inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 operator*(V3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 Cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float Length(V3 a) { return sqrtf(Dot(a, a)); }

// What a bone moves. One whose name says nothing (a pack, a holster) belongs to what its parent moves.
enum Part
{
	P_NONE,
	P_TORSO,
	P_HEAD,
	P_ARM_L,
	P_ARM_R,
	P_THIGH_L,
	P_THIGH_R,
	P_UNKNOWN
};
inline Part PartOf(const char* name)
{
	char eng[64];
	if (h9bones::English(name, eng, sizeof(eng)))
		name = eng;
	if (0 != strncmp(name, "Bip01", 5))
		return P_UNKNOWN;
	const char* p = name[5] == ' ' ? name + 6 : name + 5;
	const bool left = 0 == strncmp(p, "L ", 2), right = 0 == strncmp(p, "R ", 2);
	if (left || right)
		p += 2;
	if (0 == strcmp(p, "UpperArm"))
		return left ? P_ARM_L : P_ARM_R;
	if (0 == strcmp(p, "Thigh"))
		return left ? P_THIGH_L : P_THIGH_R;
	if (0 == strcmp(p, "Head"))
		return P_HEAD;
	if (0 == strcmp(p, "Forearm") || 0 == strcmp(p, "Hand") || 0 == strcmp(p, "Calf") || 0 == strcmp(p, "Foot"))
		return P_NONE;
	if (p[0] == 0 || 0 == strncmp(p, "Spine", 5) || 0 == strcmp(p, "Pelvis") || 0 == strcmp(p, "Neck") || 0 == strcmp(p, "Clavicle"))
		return P_TORSO;
	return P_UNKNOWN;
}

struct Bone
{
	Part part;
	int parent; // before it, -1 none
	V3 at;      // where it rests
	V3 x = {1, 0, 0}, y = {0, 1, 0}, z = {0, 0, 1}; // and its axes there
};
struct Vert
{
	int bone;
	V3 local, normal; // in the bone's space
	V3 rest;
};
struct Body
{
	std::vector<Bone> bones;
	std::vector<Vert> verts;
	std::vector<int> tris; // three vertices each
};

struct Corner // a vertex of the mark: a place on one triangle of the model
{
	int v[3]; // into Mark::verts
	float w[3];
};
struct Mark
{
	std::vector<Vert> verts;     // those the mark needs
	std::vector<Corner> corners;
	std::vector<int> tris; // three corners each
	std::vector<unsigned char> edge; // by triangle: the cloth's dark hem
	V3 axis[2] = {}; // across the band, of either piece
	bool Empty() const { return tris.empty(); }
};

// Two triangles that meet in a place share its corner
typedef std::map<std::array<int, 3>, int> Known;

// The layer lo <= axis.p - from <= hi of space, in units of the body
struct Slab
{
	V3 axis;
	float lo, hi;
};

namespace cut
{
struct P
{
	float w[3];
	float h;
};
inline int Clip(const P* in, int n, P* out, float at, bool above)
{
	int m = 0;
	for (int i = 0; i < n; i++)
	{
		const P &a = in[i], &b = in[(i + 1) % n];
		const float da = above ? a.h - at : at - a.h, db = above ? b.h - at : at - b.h;
		if (da >= 0)
			out[m++] = a;
		if ((da > 0 && db < 0) || (da < 0 && db > 0))
		{
			const float t = da / (da - db);
			P& o = out[m++];
			for (int k = 0; k < 3; k++)
				o.w[k] = a.w[k] + (b.w[k] - a.w[k]) * t;
			o.h = at;
		}
	}
	return m;
}
}

// The triangles `may` lets in, as far as they lie in the slab; with a hem, its two borders are triangles of their own.
template <class May> void Cut(const Body& b, const Slab& s, float hem, May may, Mark& out, Known& known)
{
	std::vector<int> where(b.verts.size(), -1);
	const float at[4] = {s.lo, s.lo + hem, s.hi - hem, s.hi};
	for (size_t t = 0; t + 2 < b.tris.size(); t += 3)
	{
		const int* v = &b.tris[t];
		if (!may(b.bones[b.verts[v[0]].bone].part, b.bones[b.verts[v[1]].bone].part, b.bones[b.verts[v[2]].bone].part))
			continue;
		cut::P p[3] = {};
		for (int k = 0; k < 3; k++)
			p[k].w[k] = 1, p[k].h = Dot(s.axis, b.verts[v[k]].rest);
		for (int band = hem > 0 ? 0 : 1; band < (hem > 0 ? 3 : 2); band++)
		{
			const float lo = hem > 0 ? at[band] : s.lo, hi = hem > 0 ? at[band + 1] : s.hi;
			cut::P q[8], r[8];
			const int n = cut::Clip(q, cut::Clip(p, 3, q, lo, true), r, hi, false);
			for (int i = 1; i + 1 < n; i++)
			{
				const cut::P* c[3] = {&r[0], &r[i], &r[i + 1]};
				for (const cut::P* e : c)
				{
					Corner o;
					V3 rest = {0, 0, 0};
					for (int k = 0; k < 3; k++)
						rest = rest + b.verts[v[k]].rest * e->w[k];
					const auto at = known.insert({{(int)floorf(rest.x * 64 + 0.5f), (int)floorf(rest.y * 64 + 0.5f), (int)floorf(rest.z * 64 + 0.5f)}, (int)out.corners.size()});
					out.tris.push_back(at.first->second);
					if (!at.second)
						continue;
					for (int k = 0; k < 3; k++)
					{
						if (where[v[k]] < 0)
							where[v[k]] = (int)out.verts.size(), out.verts.push_back(b.verts[v[k]]);
						o.v[k] = where[v[k]];
						o.w[k] = e->w[k];
					}
					out.corners.push_back(o);
				}
				out.edge.push_back(band != 1);
			}
		}
	}
}

// The first bone of a part, -1 none
inline int First(const Body& b, Part p)
{
	for (size_t i = 0; i < b.bones.size(); i++)
		if (b.bones[i].part == p)
			return (int)i;
	return -1;
}
// Along a limb's bone to the joint after it; false without one
inline bool Along(const Body& b, Part p, V3& from, V3& way, float& length)
{
	const int i = First(b, p);
	if (i < 0)
		return false;
	from = b.bones[i].at;
	length = 0;
	for (const Bone& c : b.bones) // the farthest child: a pouch may hang there too
		if (c.parent == i && Length(c.at - from) > length)
			way = c.at - from, length = Length(way);
	if (length < 2)
		return false;
	way = way * (1 / length);
	return true;
}

inline void Limb(const Body& b, Part part, float lo, float hi, float hem, Mark& out, Known& where)
{
	V3 from, way;
	float len;
	if (!Along(b, part, from, way, len))
		return;
	const float z = Dot(way, from);
	out.axis[part == P_ARM_R || part == P_THIGH_R] = way;
	Cut(b, {way, z + lo * len, z + hi * len}, hem,
		// a sleeve is sewn to the shoulder; between the thighs the trousers are nobody's
		[part](Part x, Part y, Part w) { return part == P_THIGH_L || part == P_THIGH_R ? x == part && y == part && w == part : x == part || y == part || w == part; }, out, where);
}

// One side's mark on a body; empty when the model has not the bones for it.
inline Mark Make(const Body& b, int kind, bool hem)
{
	Mark m;
	Known where;
	const float line = hem ? 0.55f : 0;
	if (kind == 1)
	{
		Limb(b, P_ARM_L, 0.22f, 0.86f, line, m, where);
		Limb(b, P_ARM_R, 0.22f, 0.86f, line, m, where);
	}
	else if (kind == 4)
	{
		Limb(b, P_THIGH_L, 0.42f, 0.74f, line, m, where);
		Limb(b, P_THIGH_R, 0.42f, 0.74f, line, m, where);
	}
	else if (kind == 3)
	{
		// the head's height by its own vertices: what is worn on it counts
		const int neck = First(b, P_HEAD), torso = First(b, P_TORSO);
		if (neck < 0 || torso < 0)
			return m;
		V3 up = b.bones[neck].at - b.bones[torso].at;
		if (Length(up) < 1)
			return m;
		up = up * (1 / Length(up));
		float lo = 1e9f, hi = -1e9f;
		for (const Vert& v : b.verts)
			if (b.bones[v.bone].part == P_HEAD)
				lo = fminf(lo, Dot(up, v.rest)), hi = fmaxf(hi, Dot(up, v.rest));
		if (hi - lo < 2)
			return m;
		m.axis[0] = up;
		Cut(b, {up, lo + 0.58f * (hi - lo), lo + 0.86f * (hi - lo)}, line, [](Part x, Part y, Part z) { return x == P_HEAD && y == P_HEAD && z == P_HEAD; }, m, where);
	}
	else if (kind == 2 || kind == NEUTRAL)
	{
		const int l = First(b, P_ARM_L), r = First(b, P_ARM_R), hl = First(b, P_THIGH_L), hr = First(b, P_THIGH_R);
		if (l < 0 || r < 0 || hl < 0 || hr < 0)
			return m;
		const V3 L = b.bones[l].at, R = b.bones[r].at, hips = (b.bones[hl].at + b.bones[hr].at) * 0.5f, neck = (L + R) * 0.5f;
		V3 side = L - R, up = neck - hips;
		if (Length(side) < 2 || Length(up) < 2)
			return m;
		const float broad = Length(side), tall = Length(up);
		side = side * (1 / broad);
		up = up - side * Dot(up, side);
		up = up * (1 / Length(up));
		V3 axis = up;
		float mid = Dot(up, hips) + tall * 0.62f, half = tall * 0.125f;
		if (kind == 2)
		{
			// over the left shoulder, inside of the arm, down to the right hip
			const V3 top = neck + side * (broad * 0.30f), low = hips - side * (broad * 0.32f) + up * (tall * 0.12f), way = top - low;
			axis = up * Dot(way, side) - side * Dot(way, up);
			axis = axis * (1 / Length(axis));
			mid = Dot(axis, low);
			half = tall * 0.12f;
		}
		m.axis[0] = axis;
		Cut(b, {axis, mid - half, mid + half}, line, [](Part x, Part y, Part z) { return x == P_TORSO && y == P_TORSO && z == P_TORSO; }, m, where);
	}
	return m;
}

// The ring that stands in for a mark far away: round each of its pieces (the two arms are two), through the outermost
// points of its two borders.
const int LIMB_SECTORS = 12, BODY_SECTORS = 16;
template <int SECTORS> void RingOf(const Body& b, const std::vector<Vert>& pts, V3 axis, Mark& out)
{
	if (pts.size() < 3)
		return;
	V3 u = Cross(axis, fabsf(axis.z) < 0.8f ? V3{0, 0, 1} : V3{1, 0, 0});
	u = u * (1 / Length(u));
	const V3 w = Cross(axis, u);
	float low = 1e9f, high = -1e9f, box[4] = {1e9f, -1e9f, 1e9f, -1e9f};
	for (const Vert& v : pts)
	{
		const V3 p = v.rest;
		box[0] = fminf(box[0], Dot(u, p)), box[1] = fmaxf(box[1], Dot(u, p)), box[2] = fminf(box[2], Dot(w, p)), box[3] = fmaxf(box[3], Dot(w, p));
		low = fminf(low, Dot(axis, p)), high = fmaxf(high, Dot(axis, p));
	}
	const V3 mid = u * ((box[0] + box[1]) * 0.5f) + w * ((box[2] + box[3]) * 0.5f);
	const float wide = fmaxf((box[1] - box[0]) * 0.5f, 0.1f), deep = fmaxf((box[3] - box[2]) * 0.5f, 0.1f); // measured in these, a sash is as round as a sleeve
	const float turn = 6.2831853f / SECTORS;
	float far_[2][SECTORS] = {};
	Vert best[2][SECTORS];
	for (int e = 0; e < 2; e++)
		for (int s = 0; s < SECTORS; s++)
			best[e][s] = pts[0];
	for (const Vert& v : pts)
	{
		const V3 d = v.rest - mid;
		const float x = Dot(d, u) / wide, y = Dot(d, w) / deep, h = (Dot(axis, v.rest) - low) / fmaxf(high - low, 0.01f);
		for (int s = 0; s < SECTORS; s++)
		{
			const float along = x * cosf(s * turn) + y * sinf(s * turn), off = -x * sinf(s * turn) + y * cosf(s * turn);
			if (along <= 0 || fabsf(off) > along * 0.55f) // (a little more than its own sector)
				continue;
			for (int e = 0; e < 2; e++)
				if ((e == 0 ? h < 0.02f : h > 0.98f) && along > far_[e][s])
					far_[e][s] = along, best[e][s] = v;
		}
	}
	const int first = (int)out.verts.size();
	for (int e = 0; e < 2; e++)
		for (int s = 0; s < SECTORS; s++)
		{
			int from = s; // where nothing is, its nearest neighbour's point
			for (int i = 1; far_[e][from] <= 0 && i < SECTORS; i++)
				from = (s + (i & 1 ? i / 2 + 1 : SECTORS - i / 2)) % SECTORS;
			const Vert& v = best[e][from];
			const V3 p = v.rest;
			const Bone& k = b.bones[v.bone];
			const V3 d = p - k.at, out_ = u * (cosf(s * turn) / wide) + w * (sinf(s * turn) / deep), way = out_ * (1 / Length(out_));
			const int n = (int)out.verts.size();
			out.verts.push_back({v.bone, {Dot(d, k.x), Dot(d, k.y), Dot(d, k.z)}, {Dot(way, k.x), Dot(way, k.y), Dot(way, k.z)}, p});
			out.corners.push_back({{n, n, n}, {1, 0, 0}});
		}
	for (int s = 0; s < SECTORS; s++)
	{
		const int a = first + s, c = first + (s + 1) % SECTORS, A = a + SECTORS, C = c + SECTORS;
		out.tris.insert(out.tris.end(), {a, A, c, c, A, C}); // the models' own way round: clockwise seen from without
		out.edge.push_back(0), out.edge.push_back(0);
	}
}
// The plain mark's stand-in. `whole`: Make(b, kind, false).
inline Mark Ring(const Body& b, int kind, const Mark& whole)
{
	Mark m;
	if (whole.Empty())
		return m;
	const Part two[2] = {kind == 1 ? P_ARM_L : kind == 4 ? P_THIGH_L : P_NONE, kind == 1 ? P_ARM_R : kind == 4 ? P_THIGH_R : P_NONE};
	for (int i = 0; i < (two[0] == P_NONE ? 1 : 2); i++)
	{
		std::vector<Vert> pts;
		for (const Corner& c : whole.corners)
		{
			Vert v = whole.verts[c.v[0]];
			const Vert &y = whole.verts[c.v[1]], &z = whole.verts[c.v[2]];
			const V3 rest = v.rest * c.w[0] + y.rest * c.w[1] + z.rest * c.w[2];
			if (c.w[1] > c.w[0] && c.w[1] >= c.w[2])
				v = y;
			else if (c.w[2] > c.w[0])
				v = z;
			v.rest = rest;
			if (two[0] == P_NONE || b.bones[v.bone].part == two[i])
				pts.push_back(v);
		}
		if (two[0] == P_NONE)
			RingOf<BODY_SECTORS>(b, pts, whole.axis[i], m);
		else
			RingOf<LIMB_SECTORS>(b, pts, whole.axis[i], m);
	}
	return m;
}

// ---- when ----
// How a man is drawn: only one who is drawn whole wears it. A cloak (texture mode, or the faint body of a scan) hides it with him.
inline bool Whole(int rendermode, int renderamt, int renderfx, int xrayFx)
{
	return rendermode == 0 && !(renderfx == xrayFx && renderamt < 128);
}
// How far off the skin it lies: enough for the depth of a far picture to tell the two apart
inline float Lift(float dist, bool ring) { return (ring ? 0.8f : 0.22f) + (dist > 0 ? dist : 0) * 0.0005f; } // (a ring cuts its corners)
// How much of the side's colour shows: dyed cloth beside the man, clearer the smaller he is
inline float Dye(float dist) { return dist < 200 ? 0.52f : dist > 1000 ? 0.85f : 0.52f + 0.33f * (dist - 200) / 800; }
// The light on a face of it: the body's own (ambient and shade 0 to 255, `toLight` against the light's way)
inline float Lit(float ambient, float shade, float toLight)
{
	const float l = (ambient + shade * (0.5f + 0.5f * toLight)) / 255.0f;
	return l < 0 ? 0 : l > 1 ? 1 : l;
}
} // namespace h9mark
