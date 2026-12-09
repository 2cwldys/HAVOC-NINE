// H9 gore: what is drawn of a severed limb, of the body it came from, of a burst head and of the pieces, without the engine.
//
// A limb is the victim's own model again with every bone outside the limb folded to a point under the wound: his own mesh, texture and
// colours, for every model there is, and no limb model. Its pose is the model's rest pose with a bend at the elbow or the knee out of
// the seed, so that it is the same on every client. The body is the model as it is drawn anyway with the limb's bones folded. Both ends
// wear a lid, the wound: a picture over the rim (h9_gore_parts.h, BuildLids) and the bone's stump.
// A burst head is cut along its triangles into shells, each with the part of the face or the helmet it had.
// The client draws it (h9_gore_draw.cpp) and cl_dll/tests/gore_pic.cpp makes pictures of it with no game.
#pragma once

#include "h9_gore_fly.h"

#include <vector>

namespace h9gore
{
enum Tex
{
	TEX_WOUND_RED = 0, // in the order of Blood
	TEX_WOUND_GREEN,
	TEX_WOUND_METAL,
	TEX_WOUND_DRY,
	TEX_WOUND_YELLOW,
	TEX_BURST_RED,
	TEX_BURST_GREEN,
	TEX_BURST_METAL,
	TEX_BURST_DRY,
	TEX_BURST_YELLOW,
	TEX_MEAT_RED, // what a piece is made of, and the inside of a shell
	TEX_MEAT_GREEN,
	TEX_MEAT_METAL,
	TEX_MEAT_DRY,
	TEX_MEAT_YELLOW,
	TEX_BONE,
	TEX_OPAQUE_N
};

// What a model gives for one cut, worked out once
struct LimbShape
{
	bool ok;
	int part, level, cutBone;
	Lid lid[2];
	V3 mid;     // the middle of the limb's vertices, in the rest pose
	V3 longWay; // from the joint to its end; none for a head
	float thick;
	int tris;
};

inline void BuildShape(const Bytes& d, const Skel& s, int body, int part, int level, LimbShape& out)
{
	memset(&out, 0, sizeof(out));
	out.part = part;
	out.level = level;
	out.cutBone = CutBone(s, part, part == PART_HEAD ? LEVEL_NEAR : level);
	if (out.cutBone < 0)
		return;
	BuildLids(d, s, body, out.cutBone, out.lid, &out.tris);
	int all = 0, n = 0;
	bool in[256];
	for (int b = 0; b < 256; b++)
		in[b] = b < s.numbones && s.Under(b, out.cutBone);
	V3 lo = Vec(1e9f, 1e9f, 1e9f), hi = Vec(-1e9f, -1e9f, -1e9f);
	EachTriangle(d, body, [&](const V3* at, const int* bone, int, int) {
		all++;
		for (int c = 0; c < 3; c++)
			if (in[bone[c]])
			{
				const V3 p = Apply(s.rest[bone[c]], at[c]);
				lo = Vec(p.x < lo.x ? p.x : lo.x, p.y < lo.y ? p.y : lo.y, p.z < lo.z ? p.z : lo.z);
				hi = Vec(p.x > hi.x ? p.x : hi.x, p.y > hi.y ? p.y : hi.y, p.z > hi.z ? p.z : hi.z);
				n++;
			}
	});
	if (n == 0 || out.tris < 6 || out.tris >= all * 3 / 4 || !out.lid[0].ok || !out.lid[1].ok)
		return;
	out.mid = Mul(Add(lo, hi), 0.5f);
	const V3 joint = Col(s.rest[out.cutBone], 3), way = Sub(out.mid, joint);
	out.longWay = part == PART_HEAD || Len(way) < 0.5f ? Vec(0, 0, 0) : Unit(way);
	// how thick it is across its long way: the mean distance of its vertices from the line
	float sum = 0;
	const V3 line = part == PART_HEAD ? Unit(way) : out.longWay;
	EachTriangle(d, body, [&](const V3* at, const int* bone, int, int) {
		for (int c = 0; c < 3; c++)
			if (in[bone[c]])
			{
				const V3 r = Sub(Apply(s.rest[bone[c]], at[c]), out.mid);
				sum += Len(Sub(r, Mul(line, Dot(r, line))));
			}
	});
	out.thick = sum / n * 1.05f;
	out.ok = true;
}

// Every bone of the model for a limb that lies as at says: the limb's in the rest pose, bent by the seed, the others folded
inline void PoseLimb(const Skel& s, const LimbShape& l, unsigned int seed, const Mat& at, Mat* bones)
{
	Dice dice(seed ^ 0x51c3u);
	const Mat move = {{{1, 0, 0, -l.mid.x}, {0, 1, 0, -l.mid.y}, {0, 0, 1, -l.mid.z}}};
	const Mat all = Concat(at, move);
	const int far1 = l.part != PART_HEAD ? s.cut[l.part][LEVEL_FAR] : -1;
	Mat bend = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}}}, wrist = bend;
	int hand = -1;
	if (far1 >= 0)
	{
		for (int b = far1 + 1; b < s.numbones && hand < 0; b++)
			if (s.parent[b] == far1)
				hand = b;
		const V3 elbow = Col(s.rest[far1], 3), upper = Unit(Sub(elbow, Col(s.rest[s.cut[l.part][LEVEL_NEAR]], 3)));
		// the way the joint bends already in the rest pose, else forward (an arm) or back (a leg)
		V3 lower = hand >= 0 ? Unit(Sub(Col(s.rest[hand], 3), elbow)) : upper;
		V3 axis = Cross(upper, lower);
		axis = Len(axis) > 0.06f ? Unit(axis) : AnyAcross(upper);
		if (far1 != l.cutBone)
			bend = About(axis, dice.Range(0.15f, 1.25f), elbow);
		if (hand >= 0)
			wrist = About(AnyAcross(lower), dice.Range(-0.6f, 0.6f), Col(s.rest[hand], 3));
	}
	for (int b = 0; b < s.numbones; b++)
	{
		if (!s.Under(b, l.cutBone))
			continue;
		Mat m = s.rest[b];
		if (hand >= 0 && s.Under(b, hand))
			m = Concat(wrist, m);
		if (far1 >= 0 && far1 != l.cutBone && s.Under(b, far1))
			m = Concat(bend, m);
		bones[b] = Concat(all, m);
	}
	const V3 fold = Apply(bones[l.cutBone], l.lid[0].fold);
	for (int b = 0; b < s.numbones; b++)
		if (!s.Under(b, l.cutBone))
		{
			memset(&bones[b], 0, sizeof(Mat));
			bones[b].m[0][3] = fold.x, bones[b].m[1][3] = fold.y, bones[b].m[2][3] = fold.z;
		}
}

// The limb's bones of a body that lacks it, folded under its wound. bones as the body is posed
inline V3 FoldBody(const Skel& s, const LimbShape& l, Mat* bones)
{
	const V3 fold = Apply(bones[l.lid[1].centreBone], l.lid[1].fold);
	for (int b = l.cutBone; b < s.numbones; b++)
		if (s.Under(b, l.cutBone))
		{
			memset(&bones[b], 0, sizeof(Mat));
			bones[b].m[0][3] = fold.x, bones[b].m[1][3] = fold.y, bones[b].m[2][3] = fold.z;
		}
	return fold;
}

// A wound as it lies in the world this frame
struct Wound
{
	V3 ring[LID_POINTS], centre, out;
	float radius;
	unsigned char blood;
	bool burst;
	unsigned int seed;
};

// bones: posed and folded; the rim's own bones are on the side that stays
inline void PlaceWound(const Lid& l, const Mat* bones, int blood, bool burst, unsigned int seed, Wound& w)
{
	for (int i = 0; i < LID_POINTS; i++)
		w.ring[i] = Apply(bones[l.bone[i]], l.at[i]);
	w.centre = Apply(bones[l.centreBone], l.centre);
	w.out = Unit(Turn(bones[l.centreBone], l.out));
	w.radius = l.radius * Len(Col(bones[l.centreBone], 0));
	w.blood = (unsigned char)blood;
	w.burst = burst;
	w.seed = seed;
}

struct Corner
{
	V3 at;
	float u, v;
};

// tri(tex, corner[3], normal)
template <typename Tri>
inline void DrawStump(V3 from, V3 to, V3 side, float thick, int tex, Tri tri)
{
	const V3 way = Unit(Sub(to, from)), x = Unit(Sub(side, Mul(way, Dot(side, way)))), y = Cross(way, x);
	const int SIDES = 7;
	for (int i = 0; i < SIDES; i++)
	{
		const float a0 = 6.2831853f * i / SIDES, a1 = 6.2831853f * (i + 1) / SIDES;
		const V3 n0 = Add(Mul(x, cosf(a0)), Mul(y, sinf(a0))), n1 = Add(Mul(x, cosf(a1)), Mul(y, sinf(a1)));
		// its end is broken: every edge of another length
		const float e0 = 0.75f + 0.25f * sinf(a0 * 3.0f + 1.0f), e1 = 0.75f + 0.25f * sinf(a1 * 3.0f + 1.0f);
		const V3 up = Sub(to, from);
		Corner c[4] = {{Add(from, Mul(n0, thick)), (float)i / SIDES, 0}, {Add(from, Mul(n1, thick)), (float)(i + 1) / SIDES, 0},
			{Add(Add(from, Mul(up, e1)), Mul(n1, thick * 0.9f)), (float)(i + 1) / SIDES, 0.6f}, {Add(Add(from, Mul(up, e0)), Mul(n0, thick * 0.9f)), (float)i / SIDES, 0.6f}};
		const Corner a[3] = {c[0], c[1], c[2]}, b[3] = {c[0], c[2], c[3]};
		const V3 n = Unit(Add(n0, n1));
		tri(tex, a, n);
		tri(tex, b, n);
		const Corner top[3] = {{Add(from, Mul(up, 0.62f)), 0.5f, 0.9f}, c[3], c[2]};
		tri(tex, top, way);
	}
}

template <typename Tri>
inline void DrawWound(const Wound& w, Tri tri)
{
	Dice dice(w.seed + 77);
	const int tex = (w.burst ? TEX_BURST_RED : TEX_WOUND_RED) + w.blood;
	V3 ring[LID_POINTS], mid[LID_POINTS];
	float ru[LID_POINTS], rv[LID_POINTS];
	for (int i = 0; i < LID_POINTS; i++)
	{
		const float a = 6.2831853f * i / LID_POINTS;
		ru[i] = cosf(a);
		rv[i] = sinf(a);
		// a little over the rim, so that the skin ends in the wound
		ring[i] = Add(Add(w.ring[i], Mul(Sub(w.ring[i], w.centre), 0.03f)), Mul(w.out, 0.1f));
		const float bulge = w.burst ? dice.Range(-0.35f, 0.1f) : dice.Range(0.02f, 0.14f);
		mid[i] = Add(Add(Mul(ring[i], 0.55f), Mul(w.centre, 0.45f)), Mul(w.out, w.radius * bulge));
	}
	const V3 centre = w.burst ? Sub(w.centre, Mul(w.out, w.radius * 0.45f)) : w.centre;
	for (int i = 0; i < LID_POINTS; i++)
	{
		const int k = (i + 1) % LID_POINTS;
		const Corner o0 = {ring[i], 0.5f + 0.49f * ru[i], 0.5f + 0.49f * rv[i]}, o1 = {ring[k], 0.5f + 0.49f * ru[k], 0.5f + 0.49f * rv[k]};
		const Corner m0 = {mid[i], 0.5f + 0.27f * ru[i], 0.5f + 0.27f * rv[i]}, m1 = {mid[k], 0.5f + 0.27f * ru[k], 0.5f + 0.27f * rv[k]};
		const Corner c = {centre, 0.5f, 0.5f};
		const Corner t0[3] = {o0, o1, m1}, t1[3] = {o0, m1, m0}, t2[3] = {m0, m1, c};
		const V3 slope = Unit(Add(w.out, Mul(Unit(Sub(ring[i], w.centre)), 0.4f)));
		tri(tex, t0, slope);
		tri(tex, t1, slope);
		tri(tex, t2, w.out);
		// a burst neck has flaps of skin that stand out
		if (w.burst && (i % 3) == (int)(w.seed % 3))
		{
			const V3 tip = Add(Add(Mul(Add(ring[i], ring[k]), 0.5f), Mul(w.out, w.radius * dice.Range(0.4f, 0.85f))), Mul(Unit(Sub(ring[i], w.centre)), w.radius * dice.Range(0.0f, 0.35f)));
			const Corner flap[3] = {o0, o1, {tip, 0.5f + 0.1f * ru[i], 0.5f + 0.1f * rv[i]}};
			tri(TEX_MEAT_RED + w.blood, flap, Unit(Sub(ring[i], w.centre)));
		}
	}
	const int bone = w.blood == BLOOD_OIL ? TEX_MEAT_METAL : TEX_BONE;
	const V3 side = Sub(w.ring[0], w.centre);
	if (w.burst)
		DrawStump(centre, Add(centre, Mul(Unit(Add(w.out, Mul(Unit(side), 0.25f))), w.radius * 0.75f)), side, w.radius * 0.2f, bone, tri);
	else
		DrawStump(Sub(w.centre, Mul(w.out, w.radius * 0.05f)), Add(w.centre, Mul(w.out, w.radius * 0.34f)), side, w.radius * 0.21f, bone, tri);
}

// ---- holes -------------------------------------------------------------------------------------------------------------------------

const int HOLE_TRIS = 24;
struct HoleCorner
{
	V3 at, n; // in the bone's space
	short bone;
	float u, v;
};
struct HoleMesh
{
	int tris;
	HoleCorner c[HOLE_TRIS * 3];
};

// A hole or a cut in the skin: the triangles of the posed model round the place of a hit, kept in their bones' space, so that the picture
// moves with the body. size: half its width
inline bool FindHole(const Bytes& d, const Skel& s, int body, const Mat* bones, V3 hit, V3 dir, float size, unsigned int seed, HoleMesh& out)
{
	Dice dice(seed);
	const float angle = dice.Range(0, 6.2831853f);
	const V3 side = AnyAcross(dir), up = Cross(dir, side);
	const V3 u = Add(Mul(side, cosf(angle)), Mul(up, sinf(angle))), v = Cross(dir, u);
	struct Near
	{
		V3 at[3], rest[3], n;
		int bone[3];
		float depth;
	};
	std::vector<Near> found;
	out.tris = 0;
	// the hit box that was struck stands off the mesh: the first skin along the shot is the place
	float first = 1e9f;
	EachTriangle(d, body, [&](const V3* at, const int* bone, int, int) {
		Near n;
		V3 lo = Vec(1e9f, 1e9f, 1e9f), hi = Vec(-1e9f, -1e9f, -1e9f), q[3];
		for (int c = 0; c < 3; c++)
		{
			if (bone[c] >= s.numbones)
				return;
			n.at[c] = Apply(bones[bone[c]], at[c]);
			const V3 r = Sub(n.at[c], hit);
			q[c] = Vec(Dot(r, u), Dot(r, v), Dot(r, dir));
			lo = Vec(q[c].x < lo.x ? q[c].x : lo.x, q[c].y < lo.y ? q[c].y : lo.y, q[c].z < lo.z ? q[c].z : lo.z);
			hi = Vec(q[c].x > hi.x ? q[c].x : hi.x, q[c].y > hi.y ? q[c].y : hi.y, q[c].z > hi.z ? q[c].z : hi.z);
			n.rest[c] = at[c];
			n.bone[c] = bone[c];
		}
		if (lo.x > size || hi.x < -size || lo.y > size || hi.y < -size || lo.z > 14 || hi.z < -14)
			return;
		n.n = Unit(Cross(Sub(n.at[2], n.at[0]), Sub(n.at[1], n.at[0])));
		if (Dot(n.n, dir) > -0.05f) // the far side, or along the shot
			return;
		// how deep the triangle's plane lies at the middle of the hit
		n.depth = Dot(Sub(n.at[0], hit), n.n) / Dot(dir, n.n);
		const auto edge = [&](int i, int k) { return q[i].x * q[k].y - q[k].x * q[i].y; };
		const float a = edge(0, 1), b = edge(1, 2), c = edge(2, 0);
		if (((a >= 0 && b >= 0 && c >= 0) || (a <= 0 && b <= 0 && c <= 0)) && n.depth < first)
			first = n.depth;
		n.depth = n.depth < lo.z ? lo.z : (n.depth > hi.z ? hi.z : n.depth);
		found.push_back(n);
	});
	if (first > 1e8f)
		return false;
	for (const Near& n : found)
	{
		if (out.tris >= HOLE_TRIS || fabsf(n.depth - first) > size * 1.5f)
			continue;
		for (int c = 0; c < 3; c++)
		{
			HoleCorner& h = out.c[out.tris * 3 + c];
			const V3 r = Sub(n.at[c], hit);
			h.at = n.rest[c];
			h.bone = (short)n.bone[c];
			h.n = Turn(Inverse(bones[n.bone[c]]), n.n);
			h.u = 0.5f + 0.5f * Dot(r, u) / size;
			h.v = 0.5f + 0.5f * Dot(r, v) / size;
		}
		out.tris++;
	}
	return out.tris > 0;
}

// Its triangles in the world, a little off the skin, cut where the picture ends: tri(corner[3])
template <typename Tri>
inline void DrawHole(const HoleMesh& m, const Mat* bones, Tri tri)
{
	for (int t = 0; t < m.tris; t++)
	{
		Corner poly[2][9];
		int n = 3, from = 0;
		for (int k = 0; k < 3; k++)
		{
			const HoleCorner& q = m.c[t * 3 + k];
			poly[0][k] = {Add(Apply(bones[q.bone], q.at), Mul(Turn(bones[q.bone], q.n), 0.12f)), q.u, q.v};
		}
		for (int edge = 0; edge < 4 && n >= 3; edge++)
		{
			const auto in = [edge](const Corner& q) { return edge == 0 ? q.u : (edge == 1 ? 1 - q.u : (edge == 2 ? q.v : 1 - q.v)); };
			int o = 0;
			for (int i = 0; i < n; i++)
			{
				const Corner &a = poly[from][i], &b = poly[from][(i + 1) % n];
				const float da = in(a), db = in(b);
				if (da >= 0)
					poly[from ^ 1][o++] = a;
				if ((da >= 0) != (db >= 0))
				{
					const float k = da / (da - db);
					poly[from ^ 1][o++] = {Add(a.at, Mul(Sub(b.at, a.at), k)), a.u + (b.u - a.u) * k, a.v + (b.v - a.v) * k};
				}
			}
			from ^= 1;
			n = o;
		}
		for (int i = 2; i < n; i++)
		{
			const Corner c[3] = {poly[from][0], poly[from][i - 1], poly[from][i]};
			tri(c);
		}
	}
}

// ---- pieces ------------------------------------------------------------------------------------------------------------------------

const int PILE_LUMPS = 26;

// A lump of flesh, bone or metal: an uneven eight-sided body out of its seed, size units across
template <typename Tri>
inline void DrawLump(unsigned int seed, const Mat& at, float size, int tex, Tri tri)
{
	Dice dice(seed * 31 + 5);
	V3 p[6];
	const V3 way[6] = {{1, 0, 0}, {0, 1, 0}, {-1, 0, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
	const float stretch = dice.Range(0.45f, 1.0f);
	for (int i = 0; i < 6; i++)
	{
		const float r = size * 0.5f * dice.Range(0.55f, 1.15f);
		V3 q = Add(Mul(way[i], r), Vec(dice.Range(-0.15f, 0.15f) * size, dice.Range(-0.15f, 0.15f) * size, dice.Range(-0.15f, 0.15f) * size));
		q.z *= stretch;
		p[i] = Apply(at, q);
	}
	const V3 mid = Col(at, 3);
	for (int top = 4; top < 6; top++)
		for (int i = 0; i < 4; i++)
		{
			const int k = (i + 1) & 3;
			const Corner c[3] = {{p[i], i * 0.5f, 0}, {p[k], i * 0.5f + 0.5f, 0}, {p[top], i * 0.5f + 0.25f, 0.6f}};
			V3 n = Cross(Sub(p[k], p[i]), Sub(p[top], p[i]));
			n = Dot(n, Sub(p[i], mid)) < 0 ? Mul(n, -1) : n;
			tri(tex, c, Unit(n));
		}
}

// What is left of a whole body: a heap of lumps on the ground at, whose normal is n; size units to its rim, sunk that deep into the ground
template <typename Tri>
inline void DrawPile(V3 at, V3 n, float size, float sunk, int blood, unsigned int seed, Tri tri)
{
	Dice dice(seed * 17 + 3);
	const V3 x = AnyAcross(n), y = Cross(n, x);
	for (int i = 0; i < PILE_LUMPS; i++)
	{
		const bool core = i < 5, hard = !core && i % 4 == 3;
		const float far1 = core ? dice.Range(0, 0.3f) : sqrtf(dice.Range(0.1f, 1.0f)), turn = dice.Range(0, 6.2831853f);
		const float lump = size * (core ? dice.Range(0.55f, 0.8f) : dice.Range(0.2f, 0.42f)) * (hard ? 0.8f : 1.0f);
		const float up = (core ? 0.16f : 0.22f) * lump + (1.0f - far1) * size * dice.Range(0.05f, 0.3f) - sunk;
		const V3 axis = Unit(Vec(dice.Range(-1, 1), dice.Range(-1, 1), dice.Range(0.1f, 1)));
		Mat m = About(axis, dice.Range(core ? -0.5f : -3.0f, core ? 0.5f : 3.0f), Vec(0, 0, 0));
		const V3 p = Add(at, Add(Mul(n, up), Add(Mul(x, cosf(turn) * far1 * size), Mul(y, sinf(turn) * far1 * size))));
		m.m[0][3] = p.x, m.m[1][3] = p.y, m.m[2][3] = p.z;
		DrawLump(dice.Next(), m, lump, blood == BLOOD_OIL ? TEX_MEAT_METAL : (hard || (blood == BLOOD_NONE && !core) ? TEX_BONE : TEX_MEAT_RED + blood), tri);
	}
}

struct ShellCorner
{
	V3 at;        // from the shell's middle
	short s, t;   // in the texture's pixels, as the model has them
};
struct ShellTri
{
	ShellCorner c[3];
	short mesh;   // the skin reference (mstudiomesh_t)
};
struct Shell
{
	std::vector<ShellTri> tris;
	V3 mid;       // in the rest pose, from the joint
	float thick;
};

const int SHELLS = 7;

// The triangles of a head with their texture's corners, cut into shells by the direction they lie in
inline void BuildShells(const Bytes& d, const Skel& s, int body, int cutBone, unsigned int seed, Shell* shells)
{
	Dice dice(seed ^ 0x8a21u);
	const V3 joint = Col(s.rest[cutBone], 3);
	V3 lo = Vec(1e9f, 1e9f, 1e9f), hi = Vec(-1e9f, -1e9f, -1e9f);
	const auto each = [&](const auto& fn) {
		const int numparts = d.I32(HDR_NUMBODYPARTS), parts = d.I32(HDR_BODYPARTS);
		for (int bp = 0; bp < numparts; bp++)
		{
			const int o = parts + bp * BODYPART_SIZE, nummodels = d.I32(o + BODYPART_NUMMODELS), base = d.I32(o + BODYPART_BASE);
			const int mo = d.I32(o + BODYPART_MODELS) + (base > 0 ? (body / base) % (nummodels > 0 ? nummodels : 1) : 0) * MODEL_SIZE;
			const int nummesh = d.I32(mo + MODEL_NUMMESH), meshes = d.I32(mo + MODEL_MESHES), vb = d.I32(mo + MODEL_VERTBONES), verts = d.I32(mo + MODEL_VERTS), numverts = d.I32(mo + MODEL_NUMVERTS);
			for (int k = 0; k < nummesh; k++)
			{
				int t = d.I32(meshes + k * MESH_SIZE + MESH_TRIS);
				const short skin = (short)d.I32(meshes + k * MESH_SIZE + 8);
				for (int n; d.Has(t, 2) && (n = d.I16(t)) != 0;)
				{
					t += 2;
					const bool fan = n < 0;
					n = fan ? -n : n;
					if (!d.Has(t, n * 8))
						return;
					for (int j = 2; j < n; j++)
					{
						const int idx[3] = {fan ? 0 : (j % 2 == 0 ? j - 2 : j - 1), fan ? j - 1 : (j % 2 == 0 ? j - 1 : j - 2), j};
						ShellTri tri;
						tri.mesh = skin;
						bool in = true;
						for (int c = 0; c < 3 && in; c++)
						{
							const int o2 = t + idx[c] * 8, v = d.I16(o2);
							in = v >= 0 && v < numverts && d.p[vb + v] < s.numbones && s.Under(d.p[vb + v], cutBone);
							if (!in)
								break;
							tri.c[c].at = Sub(Apply(s.rest[d.p[vb + v]], Vec(d.F32(verts + v * 12), d.F32(verts + v * 12 + 4), d.F32(verts + v * 12 + 8))), joint);
							tri.c[c].s = d.I16(o2 + 4);
							tri.c[c].t = d.I16(o2 + 6);
						}
						if (in)
							fn(tri);
					}
					t += n * 8;
				}
			}
		}
	};
	if (d.I32(HDR_NUMBODYPARTS) < 0 || d.I32(HDR_NUMBODYPARTS) > 64)
		return;
	each([&](const ShellTri& t) {
		for (int c = 0; c < 3; c++)
		{
			const V3 p = t.c[c].at;
			lo = Vec(p.x < lo.x ? p.x : lo.x, p.y < lo.y ? p.y : lo.y, p.z < lo.z ? p.z : lo.z);
			hi = Vec(p.x > hi.x ? p.x : hi.x, p.y > hi.y ? p.y : hi.y, p.z > hi.z ? p.z : hi.z);
		}
	});
	const V3 mid = Mul(Add(lo, hi), 0.5f);
	V3 way[SHELLS];
	for (int i = 0; i < SHELLS; i++)
	{
		// spread round the head, a little off by the seed
		const float a = 6.2831853f * i * 0.618034f + dice.Range(-0.4f, 0.4f), z = 1.0f - 2.0f * (i + 0.5f) / SHELLS, r = sqrtf(1.0f - z * z);
		way[i] = Vec(cosf(a) * r, sinf(a) * r, z);
		shells[i].tris.clear();
	}
	each([&](const ShellTri& t) {
		const V3 m = Unit(Sub(Mul(Add(Add(t.c[0].at, t.c[1].at), t.c[2].at), 1.0f / 3), mid));
		int best = 0;
		for (int i = 1; i < SHELLS; i++)
			if (Dot(m, way[i]) > Dot(m, way[best]))
				best = i;
		shells[best].tris.push_back(t);
	});
	for (int i = 0; i < SHELLS; i++)
	{
		Shell& sh = shells[i];
		V3 sum = Vec(0, 0, 0);
		for (const ShellTri& t : sh.tris)
			for (int c = 0; c < 3; c++)
				sum = Add(sum, t.c[c].at);
		sh.mid = sh.tris.empty() ? mid : Mul(sum, 1.0f / (3.0f * sh.tris.size()));
		sh.thick = 0.8f;
		for (ShellTri& t : sh.tris)
			for (int c = 0; c < 3; c++)
				t.c[c].at = Sub(t.c[c].at, sh.mid);
	}
}
} // namespace h9gore
