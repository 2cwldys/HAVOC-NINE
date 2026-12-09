/*
h9_handsgen.cpp -- H9: the generated first-person hands, sleeves and kick legs, baked from each player model's own texture,
without the engine

The view model's arms picture (and v_melee's kicking body picture) is filled with the texels of the player model's own texture:
its skin, gloves, sleeve fabric, cuffs, patterns and plating. Each texel of the view picture lies on the view model's surface at
a point; the point of the player model's surface at the same place on the same part (the hand, the forearm, the leg) takes its
place. "The same place" is found in a frame of each model's own, normalised by the size of the part, so a thin forearm and a
thick one, a hand with fingers and a mitten, correspond. Every rule reads a model's shape (the skeleton's tree, the rest pose's
joints and vertices, the triangles' texture coordinates), never a bone's or a texture's name: bone names differ between models
("Bip01 L Hand", "Bip01 SX Mano", "Bone02"), and a view model added to the game is read the same way as the ones there are.

THE PLAYER MODEL (PlayerSurfaceOf)
  The neck is h9_body's: the bone with three or more children, two of them limbs (three bones or more down), standing highest, in
  the top 40% of the model's height. Its limbs are the arms (of three or more the one that reaches highest, the head with bones
  of its own under it, is left out). On an arm's main path (down the child with the deepest subtree) the two longest consecutive
  bones are the upper arm and the forearm and the bone they lead to is the hand. The spine is the neck's single-child ancestors;
  the bone under them is the pelvis and its other children's subtrees are the legs.
  The surface: every texel of a triangle all of whose vertices hang on the hand's bones (the hand and everything under it), or
  on the forearm's (the forearm and what is under it but the hand), or on a leg's, with its position on the model in the rest
  pose and its colour; an additive texture (a glow, or a model drawn invisible) and a masked texture's transparent index give none.

THE VIEW MODEL (ViewPicture, BakeView)
  A hand is a bone with two or more fingers (a single chain of 2 to 4 bones ending in a leaf within 12 units of it) that hangs
  under a bone with one child and not under another hand (a gun held in the hand has bones of the same shape). The hand, with its
  fingers, is the hand; the single-child bone over it is the forearm. The legs are h9_body's vlegs: a bone with two children that
  each run down a single chain of 2 bones or more ending 24 units or more under it and more down than across; the bones of a chain
  within 22% of the drop over its lowest joint are the boot, the rest of the legs the pants, the single-child bones over the legs
  the body (left as it is).
  The arms picture: the texture 90% or more of whose triangles' vertices hang on arms, 3% or more on a forearm, 30% or more on a
  hand. The body picture: 90% or more on the legs and the body over them, 3% or more on a boot bone, 10% or more on the pants.
  A texel of an arm's triangle is hand past the wrist (the hand bone's joint, along the forearm's direction, the distance taken
  across the triangle) and forearm before it; a texel of a body triangle is pants or boots by its nearest vertex's bone; any other
  texel keeps the view picture's colour.

THE FRAMES
  A hand: the origin the wrist, the first axis the hand's direction (the wrist to the middle of the hand's vertices, the forearm's
  when they differ), the third the hand's thin direction (the smallest spread of its vertices across the first), the second the
  rest; the back of the hand faces away from the body on a player model (away from the pelvis, and a half up) and toward the eye
  on a view model (the origin of a view model is the eye). Each axis is normalised by the extent of the hand's vertices along it
  (the 97th percentile across). A forearm: the origin the elbow, the axis the forearm's, normalised by its length, and across it
  the back of the hand's direction and the one square to it, normalised by the forearm's median radius. Legs: the origin the
  hips' joint, the axes the vertical and the way the feet point (from the ankle to the farthest of the lowest vertices, over the
  legs) and across, all normalised by the legs' length. A view model's two hands take the player's hands by side (the side of
  the body's midline each lies, the right being forward over up).
  The player's surface is first averaged in cells (a coarse picture of it), so that the lookup smooths over a patch of the
  surface and not over a few neighbouring texels: a texel takes the Gaussian-weighted mean of the nearest 24 cells in its
  part's frame (the forearm's and the legs' axes are shrunk, so the smoothing reaches 3 and 2 times as far along the part as
  round it: no stretch streaks, folds and cuffs stay). The hand's cells are the texels past the wrist only, the forearm's
  those before it that nothing of the sleeve covers, and across a band at the wrist the two are mixed, so no sleeve colour
  lands on a finger and no step shows at the wrist. The texels the view picture's triangles do not cover take the final
  colour of the nearest covered one, so no rim of another tone touches an island and the filtered edges and mipmaps stay clean.
  The view picture's own shading comes back on the hands and the forearms (Shading): its brightness with the thin dark
  lines taken out (the strap, stitching and cuff band of the default glove: a closing over the region's texels), divided by
  its mean over the region, held between 0.6 and 1.15 and applied at 0.6 of its strength: the fingers' and the arm's definition
  without the glove's structure. The picture is cut to 256 colours by median cut.
*/

#include "h9_handsgen.h"

#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <algorithm>
#include <array>
#include <deque>
#include <map>
#include <unordered_set>

namespace h9hg
{
namespace
{
const int kMaxBones = 256;
const int kMinPoints = 24;
const double kViewBoot = 0.22;
const int kMaxNeighbours = 32;

Tuning g_tuning = {0.1, 24, 0.3, 0.05, 24, 0.15, 3.0, 0.03, 12, 0.06, 2.0, 0.6, 0.6, 1.15, 0.6, 0.35};

enum Region
{
	kNone = 0,
	kSkin = 1,
	kSleeve = 2,
	kPants = 3,
	kBoots = 4,
	kTorso = 5,
	kRegions = 6
};

typedef std::array<double, 3> Vec;

Vec Make(double x, double y, double z)
{
	Vec v = {{x, y, z}};
	return v;
}
Vec operator-(const Vec& a, const Vec& b) { return Make(a[0] - b[0], a[1] - b[1], a[2] - b[2]); }
Vec operator+(const Vec& a, const Vec& b) { return Make(a[0] + b[0], a[1] + b[1], a[2] + b[2]); }
Vec operator*(const Vec& a, double s) { return Make(a[0] * s, a[1] * s, a[2] * s); }
double Dot(const Vec& a, const Vec& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
Vec Cross(const Vec& a, const Vec& b) { return Make(a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]); }
double Length(const Vec& a) { return sqrt(Dot(a, a)); }
Vec Unit(const Vec& a)
{
	const double n = Length(a);
	return n > 1e-9 ? a * (1.0 / n) : a;
}
Vec UnitH(Vec a)
{
	a[2] = 0.0;
	return Unit(a);
}

struct Bytes
{
	const unsigned char* p;
	int len;
	bool Has(int off, int size) const { return p != nullptr && off >= 0 && size >= 0 && off <= len - size; }
	int I32(int off) const
	{
		int v;
		memcpy(&v, p + off, 4);
		return v;
	}
	float F32(int off) const
	{
		float v;
		memcpy(&v, p + off, 4);
		return v;
	}
	short I16(int off) const
	{
		short v;
		memcpy(&v, p + off, 2);
		return v;
	}
};

struct Mat
{
	double m[3][4];
};

struct Vert
{
	int bone;
	int s, t;
	int uid; // the submodel's number and the vertex's: a vertex shared by triangles is one
	Vec pos;
};

struct Tri
{
	Vert v[3];
};

struct Mesh
{
	int slot;
	std::vector<Tri> tris;
};

struct Tex
{
	int width, height, flags, index;
};

struct Mdl
{
	Bytes d, td;
	int numbones;
	std::vector<int> parent;
	std::vector<std::vector<int>> kids;
	std::vector<Mat> world;
	std::vector<Tex> tex;
	std::vector<Mesh> meshes;

	double Z(int b) const { return world[b].m[2][3]; }
	Vec Pos(int b) const { return Make(world[b].m[0][3], world[b].m[1][3], world[b].m[2][3]); }
	double Dist(int a, int b) const { return Length(Pos(a) - Pos(b)); }
	const unsigned char* Pixels(int slot) const { return td.p + tex[slot].index; }
	const unsigned char* Palette(int slot) const { return td.p + tex[slot].index + tex[slot].width * tex[slot].height; }
	bool Load(const Model& m);
};

void AnglesMatrix(const float* angles, const float* pos, Mat& out)
{
	const double a2 = angles[2] * 0.5, a1 = angles[1] * 0.5, a0 = angles[0] * 0.5;
	const double sy = sin(a2), cy = cos(a2), sp = sin(a1), cp = cos(a1), sr = sin(a0), cr = cos(a0);
	const double x = sr * cp * cy - cr * sp * sy;
	const double y = cr * sp * cy + sr * cp * sy;
	const double z = cr * cp * sy - sr * sp * cy;
	const double w = cr * cp * cy + sr * sp * sy;
	out.m[0][0] = 1.0 - 2.0 * y * y - 2.0 * z * z;
	out.m[1][0] = 2.0 * x * y + 2.0 * w * z;
	out.m[2][0] = 2.0 * x * z - 2.0 * w * y;
	out.m[0][1] = 2.0 * x * y - 2.0 * w * z;
	out.m[1][1] = 1.0 - 2.0 * x * x - 2.0 * z * z;
	out.m[2][1] = 2.0 * y * z + 2.0 * w * x;
	out.m[0][2] = 2.0 * x * z + 2.0 * w * y;
	out.m[1][2] = 2.0 * y * z - 2.0 * w * x;
	out.m[2][2] = 1.0 - 2.0 * x * x - 2.0 * y * y;
	out.m[0][3] = pos[0];
	out.m[1][3] = pos[1];
	out.m[2][3] = pos[2];
}

void Concat(const Mat& a, const Mat& b, Mat& out)
{
	for (int r = 0; r < 3; r++)
	{
		for (int c = 0; c < 3; c++)
			out.m[r][c] = a.m[r][0] * b.m[0][c] + a.m[r][1] * b.m[1][c] + a.m[r][2] * b.m[2][c];
		out.m[r][3] = a.m[r][0] * b.m[0][3] + a.m[r][1] * b.m[1][3] + a.m[r][2] * b.m[2][3] + a.m[r][3];
	}
}

bool Mdl::Load(const Model& m)
{
	d.p = m.data;
	d.len = m.len;
	if (!d.Has(0, 244) || memcmp(d.p, "IDST", 4) != 0 || d.I32(4) != 10)
		return false;

	numbones = d.I32(140);
	const int boneindex = d.I32(144);
	if (numbones <= 0 || numbones > kMaxBones || !d.Has(boneindex, numbones * 112))
		return false;
	parent.assign(numbones, -1);
	kids.assign(numbones, std::vector<int>());
	world.resize(numbones);
	for (int i = 0; i < numbones; i++)
	{
		const int o = boneindex + i * 112;
		const int p = d.I32(o + 32);
		float value[6];
		for (int k = 0; k < 6; k++)
			value[k] = d.F32(o + 64 + k * 4);
		Mat local;
		AnglesMatrix(value + 3, value, local);
		if (p >= 0 && p < i)
		{
			parent[i] = p;
			kids[p].push_back(i);
			Concat(world[p], local, world[i]);
		}
		else
			world[i] = local;
	}

	// the textures: the model's own, or its T.mdl's
	int numtextures = d.I32(180), textureindex = d.I32(184);
	int numskinref = d.I32(192), skinindex = d.I32(200);
	td = d;
	if (numtextures == 0 && m.tdata != nullptr)
	{
		td.p = m.tdata;
		td.len = m.tlen;
		if (!td.Has(0, 244) || memcmp(td.p, "IDST", 4) != 0)
			return false;
		numtextures = td.I32(180);
		textureindex = td.I32(184);
		numskinref = td.I32(192);
		skinindex = td.I32(200);
	}
	if (numtextures < 0 || numtextures > 1024 || !td.Has(textureindex, numtextures * 80))
		return false;
	tex.resize(numtextures);
	for (int i = 0; i < numtextures; i++)
	{
		const int o = textureindex + i * 80;
		Tex& t = tex[i];
		t.flags = td.I32(o + 64);
		t.width = td.I32(o + 68);
		t.height = td.I32(o + 72);
		t.index = td.I32(o + 76);
		if (t.width <= 0 || t.height <= 0 || t.width > 4096 || t.height > 4096 || !td.Has(t.index, t.width * t.height + 768))
			t.width = t.height = 0; // unreadable: never chosen, never sampled
	}
	std::vector<int> skinref;
	if (numskinref > 0 && numskinref < 1024 && td.Has(skinindex, numskinref * 2))
		for (int i = 0; i < numskinref; i++)
			skinref.push_back(td.I16(skinindex + i * 2));

	// every submodel of every body part
	const int numbodyparts = d.I32(204), bodypartindex = d.I32(208);
	if (numbodyparts < 0 || numbodyparts > 64 || !d.Has(bodypartindex, numbodyparts * 76))
		return false;
	int submodel = 0;
	for (int bp = 0; bp < numbodyparts; bp++)
	{
		const int nummodels = d.I32(bodypartindex + bp * 76 + 64);
		const int modelindex = d.I32(bodypartindex + bp * 76 + 72);
		if (nummodels < 0 || nummodels > 64 || !d.Has(modelindex, nummodels * 112))
			return false;
		for (int sm = 0; sm < nummodels; sm++, submodel++)
		{
			const int mo = modelindex + sm * 112;
			const int nummesh = d.I32(mo + 72), meshindex = d.I32(mo + 76);
			const int numverts = d.I32(mo + 80), vertinfoindex = d.I32(mo + 84), vertindex = d.I32(mo + 88);
			if (nummesh < 0 || numverts < 0 || !d.Has(meshindex, nummesh * 20) || !d.Has(vertinfoindex, numverts) ||
				!d.Has(vertindex, numverts * 12))
				return false;
			for (int k = 0; k < nummesh; k++)
			{
				const int skin = d.I32(meshindex + k * 20 + 8);
				Mesh mesh;
				mesh.slot = (skin >= 0 && skin < (int)skinref.size()) ? skinref[skin] : skin;
				int t = d.I32(meshindex + k * 20 + 4);
				std::vector<Vert> strip;
				for (;;)
				{
					if (!d.Has(t, 2))
						return false;
					int n = d.I16(t);
					t += 2;
					if (n == 0)
						break;
					const bool fan = n < 0;
					if (n < 0)
						n = -n;
					if (!d.Has(t, n * 8))
						return false;
					strip.resize(n);
					for (int j = 0; j < n; j++, t += 8)
					{
						const int v = d.I16(t);
						Vert& out = strip[j];
						out.s = d.I16(t + 4);
						out.t = d.I16(t + 6);
						if (v >= 0 && v < numverts)
						{
							int b = d.p[vertinfoindex + v];
							if (b >= numbones)
								b = 0;
							out.bone = b;
							out.uid = submodel * 65536 + v;
							const double lv[3] = {d.F32(vertindex + v * 12), d.F32(vertindex + v * 12 + 4), d.F32(vertindex + v * 12 + 8)};
							const Mat& w = world[b];
							for (int r = 0; r < 3; r++)
								out.pos[r] = w.m[r][0] * lv[0] + w.m[r][1] * lv[1] + w.m[r][2] * lv[2] + w.m[r][3];
						}
						else
						{
							out.bone = 0;
							out.uid = -1;
							out.pos = Make(0, 0, 0);
						}
					}
					for (int j = 2; j < n; j++)
					{
						Tri tri;
						if (fan)
						{
							tri.v[0] = strip[0];
							tri.v[1] = strip[j - 1];
							tri.v[2] = strip[j];
						}
						else if (j % 2 == 0)
						{
							tri.v[0] = strip[j - 2];
							tri.v[1] = strip[j - 1];
							tri.v[2] = strip[j];
						}
						else
						{
							tri.v[0] = strip[j - 1];
							tri.v[1] = strip[j - 2];
							tri.v[2] = strip[j];
						}
						mesh.tris.push_back(tri);
					}
				}
				meshes.push_back(mesh);
			}
		}
	}
	return true;
}

// ---- the skeleton's shape ------------------------------------------------------------------------------------------

typedef std::vector<unsigned char> Set; // a set of bones, by number

std::vector<int> Depths(const Mdl& m)
{
	std::vector<int> depth(m.numbones, 1);
	for (int i = m.numbones - 1; i >= 0; i--)
	{
		const int p = m.parent[i];
		if (p >= 0 && depth[p] < depth[i] + 1)
			depth[p] = depth[i] + 1;
	}
	return depth;
}

// the bone and every bone under it
Set Subtree(const Mdl& m, int root)
{
	Set in(m.numbones, 0);
	in[root] = 1;
	for (int i = root + 1; i < m.numbones; i++)
		if (m.parent[i] >= 0 && in[m.parent[i]] != 0)
			in[i] = 1;
	return in;
}

// one arm of a model: the hand (with its fingers) and the forearm's bones
struct ArmSpec
{
	int hand, fore;
	Set handBones, foreBones;
};

// what the view picture's classification needs of a view model's skeleton
struct Rig
{
	std::vector<unsigned char> reg;  // the region of each bone
	std::vector<int> handOf;         // an arm bone's arm, -1 none
	std::vector<ArmSpec> arms;
	int hip;                         // the bone the legs hang from, -1 none
	std::vector<Set> legs;           // each leg's bones

	explicit Rig(int n) : reg(n, kNone), handOf(n, -1), hip(-1) {}
};

int Neck(const Mdl& m, const std::vector<int>& depth)
{
	double lo = m.Z(0), hi = m.Z(0);
	for (int i = 1; i < m.numbones; i++)
	{
		lo = std::min(lo, m.Z(i));
		hi = std::max(hi, m.Z(i));
	}
	int best = -1;
	for (int i = 0; i < m.numbones; i++)
	{
		if (m.kids[i].size() < 3)
			continue;
		int limbs = 0;
		for (int k : m.kids[i])
			if (depth[k] >= 3)
				limbs++;
		if (limbs >= 2 && (best < 0 || m.Z(i) > m.Z(best)))
			best = i;
	}
	if (best < 0 || hi - lo <= 1.0 || m.Z(best) - lo < 0.6 * (hi - lo))
		return -1;
	return best;
}

bool FingerChain(const Mdl& m, int k, int hub)
{
	int n = 1, cur = k;
	while (m.kids[cur].size() == 1)
	{
		cur = m.kids[cur][0];
		if (++n > 4)
			return false;
	}
	return n >= 2 && m.kids[cur].empty() && m.Dist(hub, cur) <= 12.0;
}

void ViewRig(const Mdl& m, Rig& rig)
{
	Set taken(m.numbones, 0);
	for (int h = 0; h < m.numbones; h++)
	{
		const int p = m.parent[h];
		if (p >= 0 && taken[p] != 0)
		{
			taken[h] = 1;
			continue;
		}
		Set skin(m.numbones, 0);
		int fingers = 0;
		for (int k : m.kids[h])
			if (FingerChain(m, k, h))
			{
				fingers++;
				const Set sub = Subtree(m, k);
				for (int b = 0; b < m.numbones; b++)
					skin[b] |= sub[b];
			}
		if (fingers < 2 || p < 0 || m.kids[p].size() != 1)
			continue;
		skin[h] = 1;
		const int arm = (int)rig.arms.size();
		ArmSpec spec;
		spec.hand = h;
		spec.fore = p;
		spec.handBones = skin;
		spec.foreBones.assign(m.numbones, 0);
		spec.foreBones[p] = 1;
		rig.arms.push_back(spec);
		for (int b = 0; b < m.numbones; b++)
			if (skin[b] != 0)
			{
				rig.reg[b] = kSkin;
				rig.handOf[b] = arm;
			}
		for (int a = p; a >= 0 && m.kids[a].size() == 1; a = m.parent[a])
		{
			rig.reg[a] = kSleeve;
			rig.handOf[a] = arm;
		}
		taken[h] = 1;
	}

	for (int f = 0; f < m.numbones; f++)
	{
		if (m.kids[f].size() != 2)
			continue;
		bool legs = true;
		std::vector<int> chains[2];
		for (int c = 0; c < 2; c++)
		{
			int cur = m.kids[f][c];
			chains[c].push_back(cur);
			while (m.kids[cur].size() == 1)
			{
				cur = m.kids[cur][0];
				chains[c].push_back(cur);
			}
			const Vec pf = m.Pos(f), pt = m.Pos(cur);
			const double drop = pf[2] - pt[2];
			const double across2 = (pt[0] - pf[0]) * (pt[0] - pf[0]) + (pt[1] - pf[1]) * (pt[1] - pf[1]);
			if (!m.kids[cur].empty() || chains[c].size() < 2 || drop < 24.0 || drop * drop < across2)
				legs = false;
		}
		if (!legs)
			continue;
		rig.reg[f] = kPants;
		if (rig.hip < 0)
		{
			rig.hip = f;
			rig.legs.clear();
		}
		for (int c = 0; c < 2; c++)
		{
			const double top = m.Z(f);
			double bottom = m.Z(chains[c][0]);
			for (int b : chains[c])
				bottom = std::min(bottom, m.Z(b));
			Set leg(m.numbones, 0);
			for (int b : chains[c])
			{
				rig.reg[b] = (m.Z(b) - bottom < kViewBoot * (top - bottom)) ? kBoots : kPants;
				leg[b] = 1;
			}
			if (rig.hip == f)
				rig.legs.push_back(leg);
		}
		for (int a = m.parent[f]; a >= 0 && m.parent[a] >= 0 && m.kids[a].size() == 1; a = m.parent[a])
			rig.reg[a] = kTorso;
	}
}

// ---- texels ---------------------------------------------------------------------------------------------------------

// Calls fn(x, y, w) for the texel under each vertex (that vertex's weight 1) and every texel whose centre lies in the
// triangle (its barycentric weights).
template <typename Fn>
void TriTexels(int width, int height, const Tri& tri, Fn fn)
{
	for (int k = 0; k < 3; k++)
	{
		double w[3] = {0.0, 0.0, 0.0};
		w[k] = 1.0;
		fn(std::min(std::max(tri.v[k].s, 0), width - 1), std::min(std::max(tri.v[k].t, 0), height - 1), w);
	}
	const double s0 = tri.v[0].s, t0 = tri.v[0].t, s1 = tri.v[1].s, t1 = tri.v[1].t, s2 = tri.v[2].s, t2 = tri.v[2].t;
	const double area = (s1 - s0) * (t2 - t0) - (s2 - s0) * (t1 - t0);
	if (area == 0.0)
		return;
	const int xmin = std::max((int)floor(std::min(s0, std::min(s1, s2))), 0);
	const int xmax = std::min((int)ceil(std::max(s0, std::max(s1, s2))), width - 1);
	const int ymin = std::max((int)floor(std::min(t0, std::min(t1, t2))), 0);
	const int ymax = std::min((int)ceil(std::max(t0, std::max(t1, t2))), height - 1);
	for (int y = ymin; y <= ymax; y++)
	{
		const double py = y + 0.5;
		for (int x = xmin; x <= xmax; x++)
		{
			const double px = x + 0.5;
			double w[3];
			w[0] = ((s1 - px) * (t2 - py) - (s2 - px) * (t1 - py)) / area;
			w[1] = ((s2 - px) * (t0 - py) - (s0 - px) * (t2 - py)) / area;
			w[2] = 1.0 - w[0] - w[1];
			if (w[0] < -1e-6 || w[1] < -1e-6 || w[2] < -1e-6)
				continue;
			fn(x, y, w);
		}
	}
}

int Nearest(const double* w)
{
	if (w[0] >= w[1] && w[0] >= w[2])
		return 0;
	return w[1] >= w[2] ? 1 : 2;
}

Vec Interpolate(const Tri& tri, const double* w)
{
	return tri.v[0].pos * w[0] + tri.v[1].pos * w[1] + tri.v[2].pos * w[2];
}

// ---- the surface of a model, in a frame -----------------------------------------------------------------------------

// Points with a colour each (the frame's normalised coordinates), a k-d tree over them, and the weighted mean of the colours of
// the nearest few of a point.
struct Cloud
{
	std::vector<float> p; // x, y, z of each point
	std::vector<unsigned char> rgb;
	std::vector<int> order;            // the points in tree order: a node is a range, its middle the point it splits at
	std::vector<unsigned char> axisAt; // the axis each node splits along, at the node's middle
	int k;                             // how many of the nearest points a lookup takes
	double sigma;                      // and the width of the Gaussian that weighs them

	Cloud() : k(6), sigma(0.1) {}

	size_t Size() const { return rgb.size() / 3; }
	void Add(const Vec& q, const unsigned char* c)
	{
		p.push_back((float)q[0]);
		p.push_back((float)q[1]);
		p.push_back((float)q[2]);
		rgb.insert(rgb.end(), c, c + 3);
	}

	void Split(int lo, int hi)
	{
		if (hi - lo <= 8)
			return;
		float mn[3], mx[3];
		for (int k = 0; k < 3; k++)
			mn[k] = mx[k] = p[order[lo] * 3 + k];
		for (int i = lo; i < hi; i++)
			for (int k = 0; k < 3; k++)
			{
				mn[k] = std::min(mn[k], p[order[i] * 3 + k]);
				mx[k] = std::max(mx[k], p[order[i] * 3 + k]);
			}
		int axis = 0;
		for (int k = 1; k < 3; k++)
			if (mx[k] - mn[k] > mx[axis] - mn[axis])
				axis = k;
		const int mid = (lo + hi) / 2;
		std::nth_element(order.begin() + lo, order.begin() + mid, order.begin() + hi,
			[this, axis](int a, int b) { return p[a * 3 + axis] < p[b * 3 + axis]; });
		axisAt[mid] = (unsigned char)axis;
		Split(lo, mid);
		Split(mid + 1, hi);
	}
	// the points averaged in cells of `cell` (position and colour): a coarser surface
	void Coarsen(double cell)
	{
		if (cell <= 0.0 || Size() == 0)
			return;
		struct Sum
		{
			double p[3], c[3];
			int n;
		};
		std::map<long long, Sum> sums;
		for (size_t i = 0; i < Size(); i++)
		{
			const int x = (int)floor(p[i * 3] / cell), y = (int)floor(p[i * 3 + 1] / cell), z = (int)floor(p[i * 3 + 2] / cell);
			Sum& s = sums[((long long)(x + 1048576) << 42) | ((long long)(y + 1048576) << 21) | (long long)(z + 1048576)];
			if (s.n == 0)
				memset(&s, 0, sizeof(s));
			for (int k = 0; k < 3; k++)
			{
				s.p[k] += p[i * 3 + k];
				s.c[k] += rgb[i * 3 + k];
			}
			s.n++;
		}
		p.clear();
		rgb.clear();
		for (const auto& e : sums)
		{
			const Sum& s = e.second;
			for (int k = 0; k < 3; k++)
				p.push_back((float)(s.p[k] / s.n));
			for (int k = 0; k < 3; k++)
				rgb.push_back((unsigned char)std::min(std::max(nearbyint(s.c[k] / s.n), 0.0), 255.0));
		}
	}

	void Build()
	{
		order.resize(Size());
		for (size_t i = 0; i < order.size(); i++)
			order[i] = (int)i;
		axisAt.assign(Size(), 0);
		Split(0, (int)Size());
	}

	struct Search
	{
		const double* q;
		std::pair<double, int> best[kMaxNeighbours]; // the nearest so far, farthest first
		int count;
		int limit;
	};
	void Test(Search& s, int i) const
	{
		const double dx = p[i * 3] - s.q[0], dy = p[i * 3 + 1] - s.q[1], dz = p[i * 3 + 2] - s.q[2];
		const double d = dx * dx + dy * dy + dz * dz;
		if (s.count < s.limit)
			s.best[s.count++] = std::make_pair(d, i);
		else if (d < s.best[0].first)
			s.best[0] = std::make_pair(d, i);
		else
			return;
		std::make_heap(s.best, s.best + s.count);
	}
	void Walk(Search& s, int lo, int hi) const
	{
		if (hi - lo <= 8)
		{
			for (int i = lo; i < hi; i++)
				Test(s, order[i]);
			return;
		}
		const int mid = (lo + hi) / 2;
		const int axis = axisAt[mid];
		Test(s, order[mid]);
		const double diff = s.q[axis] - p[order[mid] * 3 + axis];
		if (diff < 0.0)
			Walk(s, lo, mid);
		else
			Walk(s, mid + 1, hi);
		if (s.count < s.limit || diff * diff < s.best[0].first)
		{
			if (diff < 0.0)
				Walk(s, mid + 1, hi);
			else
				Walk(s, lo, mid);
		}
	}

	void Nearest(const Vec& q, unsigned char* out) const
	{
		Search s;
		s.q = q.data();
		s.count = 0;
		s.limit = std::min(std::max(k, 1), kMaxNeighbours);
		Walk(s, 0, (int)Size());
		if (s.count == 0)
		{
			out[0] = out[1] = out[2] = 0;
			return;
		}
		// a Gaussian of the distance, the nearest point always weighing 1
		double nearest = s.best[0].first;
		for (int i = 1; i < s.count; i++)
			nearest = std::min(nearest, s.best[i].first);
		double sum[3] = {0, 0, 0}, wsum = 0;
		for (int i = 0; i < s.count; i++)
		{
			const double w = exp(-(s.best[i].first - nearest) / (2.0 * sigma * sigma));
			for (int c = 0; c < 3; c++)
				sum[c] += w * rgb[s.best[i].second * 3 + c];
			wsum += w;
		}
		for (int c = 0; c < 3; c++)
			out[c] = (unsigned char)std::min(std::max(nearbyint(sum[c] / wsum), 0.0), 255.0);
	}
};

double Percentile(std::vector<double> v, double pct)
{
	if (v.empty())
		return 0.0;
	std::sort(v.begin(), v.end());
	const double at = (v.size() - 1) * pct / 100.0;
	const size_t lo = (size_t)floor(at), hi = std::min(lo + 1, v.size() - 1);
	return v[lo] + (v[hi] - v[lo]) * (at - lo);
}

// each vertex of the triangles of the model once, those on the bones
std::vector<Vec> VerticesOn(const Mdl& m, const Set& bones)
{
	std::vector<Vec> out;
	std::unordered_set<int> seen;
	for (const Mesh& mesh : m.meshes)
		for (const Tri& tri : mesh.tris)
			for (const Vert& v : tri.v)
				if (v.uid >= 0 && bones[v.bone] != 0 && seen.insert(v.uid).second)
					out.push_back(v.pos);
	return out;
}

// A hand and its forearm's frame (see the header comment: THE FRAMES).
struct ArmFrame
{
	bool ok = false;
	Vec W, E, df, dh, n0, n, a, r0, r1, centre;
	double len, Lh, Wd, Td, R;
	std::vector<Vec> H, F;
};

void ArmBegin(const Mdl& m, const ArmSpec& s, ArmFrame& f)
{
	f.ok = false;
	f.W = m.Pos(s.hand);
	f.E = m.Pos(s.fore);
	f.len = Length(f.W - f.E);
	if (f.len < 1e-3)
		return;
	f.df = Unit(f.W - f.E);
	f.H.clear();
	for (const Vec& v : VerticesOn(m, s.handBones))
		if (Dot(v - f.W, f.df) > 0.5)
			f.H.push_back(v);
	f.F = VerticesOn(m, s.foreBones);
	if (f.H.size() < 3 || f.F.empty())
		return;

	Vec mean = Make(0, 0, 0);
	for (const Vec& v : f.H)
		mean = mean + v;
	mean = mean * (1.0 / f.H.size());
	f.dh = Unit(mean - f.W);
	if (Dot(f.dh, f.df) < 0.7)
		f.dh = f.df;
	const Vec e1 = fabs(f.dh[2]) < 0.9 ? Unit(Cross(f.dh, Make(0, 0, 1))) : Unit(Cross(f.dh, Make(1, 0, 0)));
	const Vec e2 = Cross(f.dh, e1);
	double mx = 0, my = 0;
	std::vector<double> xs, ys;
	double top = 0.0;
	for (const Vec& v : f.H)
	{
		xs.push_back(Dot(v - f.W, e1));
		ys.push_back(Dot(v - f.W, e2));
		mx += xs.back();
		my += ys.back();
		top = std::max(top, Dot(v - f.W, f.dh));
	}
	mx /= xs.size();
	my /= ys.size();
	double sxx = 0, syy = 0, sxy = 0;
	for (size_t i = 0; i < xs.size(); i++)
	{
		sxx += (xs[i] - mx) * (xs[i] - mx);
		syy += (ys[i] - my) * (ys[i] - my);
		sxy += (xs[i] - mx) * (ys[i] - my);
	}
	const double theta = 0.5 * atan2(2.0 * sxy, sxx - syy); // the major axis; the minor one is square to it
	f.n0 = Unit(e1 * (-sin(theta)) + e2 * cos(theta));
	f.centre = f.W + f.dh * (top * 0.5);
	f.ok = true;
}

// the back of the hand faces `want`; the rest of the frame follows
void ArmFinish(ArmFrame& f, const Vec& want)
{
	f.n = Dot(f.n0, want) >= 0.0 ? f.n0 : f.n0 * -1.0;
	f.a = Unit(Cross(f.n, f.dh));
	std::vector<double> across, thin;
	f.Lh = 0.0;
	for (const Vec& v : f.H)
	{
		f.Lh = std::max(f.Lh, Dot(v - f.W, f.dh));
		across.push_back(fabs(Dot(v - f.W, f.a)));
		thin.push_back(fabs(Dot(v - f.W, f.n)));
	}
	f.Lh = std::max(f.Lh, 1e-3);
	f.Wd = std::max(Percentile(across, 97.0), 1e-3);
	f.Td = std::max(Percentile(thin, 97.0), 1e-3);
	f.r0 = Unit(f.n - f.df * Dot(f.n, f.df));
	f.r1 = Cross(f.df, f.r0);
	std::vector<double> radius;
	for (const Vec& v : f.F)
	{
		const Vec r = v - f.E;
		radius.push_back(Length(r - f.df * Dot(r, f.df)));
	}
	f.R = std::max(Percentile(radius, 50.0), 1e-3);
}

Vec HandCoords(const ArmFrame& f, const Vec& P)
{
	const Vec r = P - f.W;
	return Make(Dot(r, f.dh) / f.Lh, Dot(r, f.a) / f.Wd, Dot(r, f.n) / f.Td * g_tuning.handThin);
}

Vec ForeCoords(const ArmFrame& f, const Vec& P)
{
	const Vec r = P - f.E;
	return Make(Dot(r, f.df) / f.len / g_tuning.foreAxis, Dot(r, f.r0) / f.R, Dot(r, f.r1) / f.R);
}

// Whether something of the same arm lies over a point of the forearm, straight out from the forearm's axis: the stump of
// skin and the shirt's cuff that a player model carries inside its sleeve are not what is seen of the arm.
bool UnderSleeve(const ArmFrame& f, const std::vector<std::array<Vec, 3>>& over, const Vec& P)
{
	const Vec r = P - f.E;
	const Vec out = r - f.df * Dot(r, f.df);
	const double radius = Length(out);
	if (radius < 1e-6)
		return true;
	const Vec dir = out * (1.0 / radius);
	const double clear = f.R * 0.08; // the texel's own triangle and its neighbours do not cover it
	for (const std::array<Vec, 3>& t : over)
	{
		const Vec e1 = t[1] - t[0], e2 = t[2] - t[0];
		const Vec q = Cross(dir, e2);
		const double det = Dot(e1, q);
		if (fabs(det) < 1e-9)
			continue;
		const Vec s = P - t[0];
		const double u = Dot(s, q) / det;
		if (u < 0.0 || u > 1.0)
			continue;
		const Vec c = Cross(s, e1);
		const double v = Dot(dir, c) / det;
		if (v < 0.0 || u + v > 1.0)
			continue;
		if (Dot(e2, c) / det > clear)
			return true;
	}
	return false;
}

// the legs' frame: the origin the hips' joint, the vertical, the way the feet point and across, normalised by the legs' length
struct LegFrame
{
	bool ok = false;
	Vec O, fwd, right;
	double len;
};

void LegBegin(const Mdl& m, int hip, const std::vector<Set>& legs, LegFrame& f)
{
	f.ok = false;
	if (hip < 0 || legs.empty())
		return;
	f.O = m.Pos(hip);
	Vec toes = Make(0, 0, 0);
	double len = 0.0;
	int counted = 0;
	for (const Set& leg : legs)
	{
		int low = -1;
		for (int b = 0; b < m.numbones; b++)
			if (leg[b] != 0 && (low < 0 || m.Z(b) < m.Z(low)))
				low = b;
		if (low < 0)
			continue;
		const std::vector<Vec> verts = VerticesOn(m, leg);
		if (verts.empty())
			continue;
		double bottom = verts[0][2];
		for (const Vec& v : verts)
			bottom = std::min(bottom, v[2]);
		const double length = f.O[2] - bottom;
		if (length < 4.0)
			continue;
		const Vec ankle = m.Pos(low);
		double far = -1.0;
		Vec reach = Make(0, 0, 0);
		for (const Vec& v : verts)
		{
			if (v[2] >= bottom + 0.15 * length)
				continue;
			const Vec d = Make(v[0] - ankle[0], v[1] - ankle[1], 0.0);
			if (Length(d) > far)
			{
				far = Length(d);
				reach = d;
			}
		}
		toes = toes + UnitH(reach);
		len += length;
		counted++;
	}
	if (counted == 0)
		return;
	f.len = len / counted;
	f.fwd = UnitH(toes);
	if (Length(f.fwd) < 0.5)
		f.fwd = Make(0, 1, 0);
	f.right = Cross(f.fwd, Make(0, 0, 1));
	f.ok = true;
}

Vec LegCoords(const LegFrame& f, const Vec& P)
{
	const Vec r = P - f.O;
	return Make(-r[2] / f.len / g_tuning.legAxis, Dot(r, f.fwd) / f.len, Dot(r, f.right) / f.len);
}

// the arms of a player model: the neck's limbs (the head left out), on each the two longest consecutive bones of its main
// path the upper arm and the forearm, the bone after them the hand; and the bone the spine stands on and the legs under it
bool PlayerBody(const Mdl& m, std::vector<ArmSpec>& arms, int& pelvis, std::vector<Set>& legs)
{
	const std::vector<int> depth = Depths(m);
	const int neck = Neck(m, depth);
	if (neck < 0)
		return false;

	std::vector<int> limbs;
	for (int k : m.kids[neck])
		if (depth[k] >= 3)
			limbs.push_back(k);
	if (limbs.size() > 2)
	{
		// the head when it has bones of its own under it: the limb that reaches highest
		int head = -1;
		double top = 0.0;
		for (int k : limbs)
		{
			const Set sub = Subtree(m, k);
			double reach = m.Z(k);
			for (int b = 0; b < m.numbones; b++)
				if (sub[b] != 0)
					reach = std::max(reach, m.Z(b));
			if (head < 0 || reach > top)
			{
				head = k;
				top = reach;
			}
		}
		limbs.erase(std::find(limbs.begin(), limbs.end(), head));
	}
	for (int a : limbs)
	{
		std::vector<int> path(1, a);
		for (int cur = a; !m.kids[cur].empty();)
		{
			int next = m.kids[cur][0];
			for (int k : m.kids[cur])
				if (depth[k] > depth[next])
					next = k;
			path.push_back(next);
			cur = next;
		}
		if (path.size() < 3)
			continue;
		double best = -1.0;
		int bi = -1;
		for (size_t i = 0; i + 2 < path.size(); i++)
		{
			const double s = m.Dist(path[i], path[i + 1]) + m.Dist(path[i + 1], path[i + 2]);
			if (s > best + 1e-4)
			{
				best = s;
				bi = (int)i;
			}
		}
		ArmSpec spec;
		spec.hand = path[bi + 2];
		spec.fore = path[bi + 1];
		spec.handBones = Subtree(m, spec.hand);
		spec.foreBones = Subtree(m, spec.fore);
		for (int b = 0; b < m.numbones; b++)
			if (spec.handBones[b] != 0)
				spec.foreBones[b] = 0;
		arms.push_back(spec);
	}

	int lowest = neck;
	for (int a = m.parent[neck]; a >= 0 && m.kids[a].size() == 1; a = m.parent[a])
		lowest = a;
	pelvis = m.parent[lowest];
	if (pelvis < 0)
		return false;
	for (int k : m.kids[pelvis])
		if (k != lowest)
			legs.push_back(Subtree(m, k));
	return true;
}

// ---- 256 colours ----------------------------------------------------------------------------------------------------

struct Entry
{
	int c[3];
	long n;
	int box;
};

// Median cut: the box whose colours spread widest along one channel is cut at the weighted median along it, until there
// are 256 boxes or none can be cut; a box's colour is the weighted mean of its colours.
void MedianCut(std::vector<Entry>& entries, unsigned char* palette)
{
	struct Box
	{
		int from, to;
	};
	std::vector<Box> boxes;
	boxes.push_back(Box{0, (int)entries.size()});
	while (boxes.size() < 256)
	{
		int pick = -1, axis = 0, range = 0;
		for (size_t i = 0; i < boxes.size(); i++)
		{
			if (boxes[i].to - boxes[i].from < 2)
				continue;
			for (int k = 0; k < 3; k++)
			{
				int lo = 255, hi = 0;
				for (int e = boxes[i].from; e < boxes[i].to; e++)
				{
					lo = std::min(lo, entries[e].c[k]);
					hi = std::max(hi, entries[e].c[k]);
				}
				if (hi - lo > range)
				{
					range = hi - lo;
					pick = (int)i;
					axis = k;
				}
			}
		}
		if (pick < 0)
			break;
		Box b = boxes[pick];
		std::sort(entries.begin() + b.from, entries.begin() + b.to, [axis](const Entry& p, const Entry& q) {
			for (int k = 0; k < 3; k++)
			{
				const int a = (axis + k) % 3;
				if (p.c[a] != q.c[a])
					return p.c[a] < q.c[a];
			}
			return false;
		});
		long total = 0;
		for (int e = b.from; e < b.to; e++)
			total += entries[e].n;
		long run = 0;
		int cut = b.from + 1;
		for (int e = b.from; e < b.to; e++)
		{
			run += entries[e].n;
			if (2 * run >= total)
			{
				cut = e + 1;
				break;
			}
		}
		cut = std::min(std::max(cut, b.from + 1), b.to - 1);
		boxes[pick].to = cut;
		boxes.push_back(Box{cut, b.to});
	}
	memset(palette, 0, 768);
	for (size_t i = 0; i < boxes.size(); i++)
	{
		double sum[3] = {0, 0, 0};
		long n = 0;
		for (int e = boxes[i].from; e < boxes[i].to; e++)
		{
			entries[e].box = (int)i;
			for (int k = 0; k < 3; k++)
				sum[k] += (double)entries[e].c[k] * entries[e].n;
			n += entries[e].n;
		}
		for (int k = 0; k < 3; k++)
			palette[i * 3 + k] = (unsigned char)(n > 0 ? std::min(std::max(nearbyint(sum[k] / n), 0.0), 255.0) : 0.0);
	}
}

void Quantise(const std::vector<unsigned char>& rgb, int width, int height, Bake& out)
{
	const size_t area = (size_t)width * height;
	std::map<int, long> used;
	for (size_t i = 0; i < area; i++)
		used[(rgb[i * 3] << 16) | (rgb[i * 3 + 1] << 8) | rgb[i * 3 + 2]]++;
	std::vector<Entry> entries;
	for (const auto& u : used)
		entries.push_back(Entry{{(u.first >> 16) & 0xFF, (u.first >> 8) & 0xFF, u.first & 0xFF}, u.second, 0});
	MedianCut(entries, out.palette);
	std::map<int, int> boxOf;
	for (const Entry& e : entries)
		boxOf[(e.c[0] << 16) | (e.c[1] << 8) | e.c[2]] = e.box;
	out.width = width;
	out.height = height;
	out.pixels.resize(area);
	for (size_t i = 0; i < area; i++)
		out.pixels[i] = (unsigned char)boxOf[(rgb[i * 3] << 16) | (rgb[i * 3 + 1] << 8) | rgb[i * 3 + 2]];
}

// The nearest covered texel of every texel (breadth first over the four neighbours, up, left, right, down, from every covered
// texel at once, the first in the picture first): the texel's own where it is covered.
std::vector<int> NearestCovered(const std::vector<unsigned char>& covered, int width, int height)
{
	std::vector<int> src((size_t)width * height, -1);
	std::deque<int> queue;
	for (size_t i = 0; i < src.size(); i++)
		if (covered[i] != 0)
		{
			src[i] = (int)i;
			queue.push_back((int)i);
		}
	static const int dx[4] = {0, -1, 1, 0};
	static const int dy[4] = {-1, 0, 0, 1};
	while (!queue.empty())
	{
		const int i = queue.front();
		queue.pop_front();
		const int x = i % width, y = i / width;
		for (int k = 0; k < 4; k++)
		{
			const int xx = x + dx[k], yy = y + dy[k];
			if (xx >= 0 && xx < width && yy >= 0 && yy < height && src[(size_t)yy * width + xx] < 0)
			{
				src[(size_t)yy * width + xx] = src[i];
				queue.push_back(yy * width + xx);
			}
		}
	}
	for (size_t i = 0; i < src.size(); i++)
		if (src[i] < 0)
			src[i] = (int)i;
	return src;
}

// The view picture's own shading of one region, as a factor of mean 1: its brightness with the thin dark lines of the region (a
// strap, stitching, a cuff band: features narrower than the window) taken out by a closing over the region's texels (a texel more
// than 20% and 1.5 levels under the closed brightness is replaced by the closed brightness averaged over the window), divided by
// its mean over the region, and held between the tuning's limits.
void Shading(const std::vector<double>& L, const std::vector<unsigned char>& mask, int w, int h, int r, std::vector<float>& out)
{
	const size_t area = (size_t)w * h;
	std::vector<double> a(area), b(area);
	// dilation, then erosion, of the region's texels (a square window of radius r, separable)
	for (size_t i = 0; i < area; i++)
		a[i] = mask[i] != 0 ? L[i] : -1.0;
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++)
		{
			double m = -1.0;
			for (int k = std::max(x - r, 0); k <= std::min(x + r, w - 1); k++)
				m = std::max(m, a[(size_t)y * w + k]);
			b[(size_t)y * w + x] = m;
		}
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++)
		{
			double m = -1.0;
			for (int k = std::max(y - r, 0); k <= std::min(y + r, h - 1); k++)
				m = std::max(m, b[(size_t)k * w + x]);
			a[(size_t)y * w + x] = m;
		}
	for (size_t i = 0; i < area; i++)
		a[i] = mask[i] != 0 ? a[i] : 1e9;
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++)
		{
			double m = 1e9;
			for (int k = std::max(x - r, 0); k <= std::min(x + r, w - 1); k++)
				m = std::min(m, a[(size_t)y * w + k]);
			b[(size_t)y * w + x] = m;
		}
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++)
		{
			double m = 1e9;
			for (int k = std::max(y - r, 0); k <= std::min(y + r, h - 1); k++)
				m = std::min(m, b[(size_t)k * w + x]);
			a[(size_t)y * w + x] = m;
		}
	std::vector<double> closed(area);
	for (size_t i = 0; i < area; i++)
		closed[i] = mask[i] != 0 ? a[i] : L[i];

	// the closed brightness averaged over the region's texels in the window (box sums, separable)
	std::vector<double> num(area), den(area), t1(area), t2(area);
	for (size_t i = 0; i < area; i++)
	{
		num[i] = mask[i] != 0 ? closed[i] : 0.0;
		den[i] = mask[i] != 0 ? 1.0 : 0.0;
	}
	for (int pass = 0; pass < 2; pass++)
	{
		std::vector<double>& v = pass == 0 ? num : den;
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++)
			{
				double sum = 0.0;
				for (int k = std::max(x - r, 0); k <= std::min(x + r, w - 1); k++)
					sum += v[(size_t)y * w + k];
				t1[(size_t)y * w + x] = sum;
			}
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++)
			{
				double sum = 0.0;
				for (int k = std::max(y - r, 0); k <= std::min(y + r, h - 1); k++)
					sum += t1[(size_t)k * w + x];
				t2[(size_t)y * w + x] = sum;
			}
		v = t2;
	}
	std::vector<double> clean(area, 0.0);
	double total = 0.0, count = 0.0;
	for (size_t i = 0; i < area; i++)
	{
		if (mask[i] == 0)
			continue;
		const double smooth = den[i] > 0.0 ? num[i] / den[i] : L[i];
		clean[i] = (closed[i] - L[i] > std::max(1.5, 0.2 * closed[i])) ? smooth : L[i];
		total += clean[i];
		count += 1.0;
	}
	out.assign(area, 1.0f);
	if (count < 1.0 || total <= 0.0)
		return;
	const double mean = total / count;
	for (size_t i = 0; i < area; i++)
		if (mask[i] != 0)
		{
			const double f = 1.0 + g_tuning.ao * (clean[i] / mean - 1.0);
			out[i] = (float)std::min(std::max(f, g_tuning.aoLow), g_tuning.aoHigh);
		}
}

// the texture of a view model's arms or body picture: 90% of its vertices on that kind of part (see the header comment)
int FindSlot(const Mdl& m, const Rig& rig, int kind)
{
	const int slots = (int)m.tex.size();
	std::vector<long> use((size_t)slots * kRegions, 0);
	for (const Mesh& mesh : m.meshes)
	{
		if (mesh.slot < 0 || mesh.slot >= slots)
			continue;
		for (const Tri& tri : mesh.tris)
			for (const Vert& v : tri.v)
				use[(size_t)mesh.slot * kRegions + rig.reg[v.bone]]++;
	}
	for (int s = 0; s < slots; s++)
	{
		const long* c = &use[(size_t)s * kRegions];
		long tot = 0;
		for (int r = 0; r < kRegions; r++)
			tot += c[r];
		if (tot == 0 || m.tex[s].width <= 0)
			continue;
		const bool arms = (c[kSkin] + c[kSleeve]) * 10 >= tot * 9 && c[kSleeve] * 100 >= tot * 3 && c[kSkin] * 10 >= tot * 3;
		const bool body = (c[kPants] + c[kBoots] + c[kTorso]) * 10 >= tot * 9 && c[kBoots] * 100 >= tot * 3 && c[kPants] * 10 >= tot;
		if ((kind == kArms && arms) || (kind == kBody && body))
			return s;
	}
	return -1;
}
} // namespace

// ---- the interface --------------------------------------------------------------------------------------------------

Tuning& TuningRef()
{
	return g_tuning;
}

unsigned int Crc32(unsigned int crc, const void* data, size_t len)
{
	static unsigned int table[256];
	static bool made = false;
	if (!made)
	{
		for (unsigned int i = 0; i < 256; i++)
		{
			unsigned int c = i;
			for (int k = 0; k < 8; k++)
				c = (c & 1) != 0 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
			table[i] = c;
		}
		made = true;
	}
	const unsigned char* p = (const unsigned char*)data;
	crc = ~crc;
	for (size_t i = 0; i < len; i++)
		crc = table[(crc ^ p[i]) & 0xFF] ^ (crc >> 8);
	return ~crc;
}

struct PlayerSurface
{
	struct Arm
	{
		ArmFrame frame;
		int side;
		Cloud hand, fore;
	};
	std::vector<Arm> arms;
	LegFrame legFrame;
	Cloud legs;
};

PlayerSurface* PlayerSurfaceOf(const Model& model, const Cancel* cancel)
{
	Mdl m;
	if (!m.Load(model) || (cancel != nullptr && cancel->Is()))
		return nullptr;
	std::vector<ArmSpec> specs;
	int pelvis = -1;
	std::vector<Set> legSets;
	if (!PlayerBody(m, specs, pelvis, legSets))
		return nullptr;

	PlayerSurface* s = new PlayerSurface();
	LegBegin(m, pelvis, legSets, s->legFrame);
	const Vec hips = m.Pos(pelvis);
	const Vec right = s->legFrame.ok ? s->legFrame.right : Cross(Make(0, 1, 0), Make(0, 0, 1));

	// the frames of the arms: the back of the hand faces away from the body, and a half up
	std::vector<int> handOf(m.numbones, -1), foreOf(m.numbones, -1);
	std::vector<unsigned char> legOf(m.numbones, 0);
	for (size_t i = 0; i < specs.size(); i++)
	{
		PlayerSurface::Arm arm;
		ArmBegin(m, specs[i], arm.frame);
		if (!arm.frame.ok)
			continue;
		ArmFinish(arm.frame, UnitH(arm.frame.W - hips) + Make(0, 0, 0.5));
		arm.side = Dot(arm.frame.W - hips, right) > 0.0 ? 1 : -1;
		arm.frame.H.clear();
		arm.frame.F.clear();
		for (int b = 0; b < m.numbones; b++)
		{
			if (specs[i].handBones[b] != 0)
				handOf[b] = (int)s->arms.size();
			if (specs[i].foreBones[b] != 0)
				foreOf[b] = (int)s->arms.size();
		}
		s->arms.push_back(arm);
	}
	for (const Set& leg : legSets)
		for (int b = 0; b < m.numbones; b++)
			if (leg[b] != 0)
				legOf[b] = 1;

	// each forearm's triangles that are drawn solid: what can cover a part of it
	std::vector<std::vector<std::array<Vec, 3>>> sleeves(s->arms.size());
	for (const Mesh& mesh : m.meshes)
	{
		if (mesh.slot < 0 || mesh.slot >= (int)m.tex.size() || m.tex[mesh.slot].width <= 0 || (m.tex[mesh.slot].flags & (0x0020 | 0x0040)) != 0)
			continue;
		for (const Tri& tri : mesh.tris)
		{
			const int a = foreOf[tri.v[0].bone];
			if (a >= 0 && a == foreOf[tri.v[1].bone] && a == foreOf[tri.v[2].bone])
				sleeves[a].push_back({tri.v[0].pos, tri.v[1].pos, tri.v[2].pos});
		}
	}

	// the surface: every texel of the triangles that lie on a hand, a forearm or a leg
	for (const Mesh& mesh : m.meshes)
	{
		if (cancel != nullptr && cancel->Is())
		{
			delete s;
			return nullptr;
		}
		if (mesh.slot < 0 || mesh.slot >= (int)m.tex.size() || m.tex[mesh.slot].width <= 0 || (m.tex[mesh.slot].flags & 0x0020) != 0)
			continue;
		const Tex& tex = m.tex[mesh.slot];
		const unsigned char* px = m.Pixels(mesh.slot);
		const unsigned char* pal = m.Palette(mesh.slot);
		const bool masked = (tex.flags & 0x0040) != 0;
		for (const Tri& tri : mesh.tris)
		{
			const int h0 = handOf[tri.v[0].bone], f0 = foreOf[tri.v[0].bone];
			const bool onHand = h0 >= 0 && h0 == handOf[tri.v[1].bone] && h0 == handOf[tri.v[2].bone];
			const bool onFore = f0 >= 0 && f0 == foreOf[tri.v[1].bone] && f0 == foreOf[tri.v[2].bone];
			const bool onLeg = legOf[tri.v[0].bone] != 0 && legOf[tri.v[1].bone] != 0 && legOf[tri.v[2].bone] != 0;
			if (!onHand && !onFore && !onLeg)
				continue;
			TriTexels(tex.width, tex.height, tri, [&](int x, int y, const double* w) {
				const unsigned char i = px[(size_t)y * tex.width + x];
				if (masked && i == 255)
					return;
				const Vec at = Interpolate(tri, w);
				const unsigned char* c = pal + i * 3;
				// the hand's texels lie past the wrist, the forearm's not past it: a sleeve texel never lands on a finger
				if (onHand && Dot(at - s->arms[h0].frame.W, s->arms[h0].frame.df) > 0.0)
					s->arms[h0].hand.Add(HandCoords(s->arms[h0].frame, at), c);
				if (onFore && Dot(at - s->arms[f0].frame.W, s->arms[f0].frame.df) <= 0.0 && !UnderSleeve(s->arms[f0].frame, sleeves[f0], at))
					s->arms[f0].fore.Add(ForeCoords(s->arms[f0].frame, at), c);
				if (onLeg && s->legFrame.ok)
					s->legs.Add(LegCoords(s->legFrame, at), c);
			});
		}
	}
	bool any = false;
	s->legs.k = g_tuning.legK;
	s->legs.sigma = g_tuning.legSigma;
	s->legs.Coarsen(g_tuning.legCell);
	for (PlayerSurface::Arm& a : s->arms)
	{
		a.hand.k = g_tuning.handK;
		a.hand.sigma = g_tuning.handSigma;
		a.fore.k = g_tuning.foreK;
		a.fore.sigma = g_tuning.foreSigma;
		a.hand.Coarsen(g_tuning.handCell);
		a.fore.Coarsen(g_tuning.foreCell);
		a.hand.Build();
		a.fore.Build();
		any = any || (a.hand.Size() >= (size_t)kMinPoints && a.fore.Size() >= (size_t)kMinPoints);
	}
	s->legs.Build();
	if (!any && s->legs.Size() < (size_t)kMinPoints)
	{
		delete s;
		return nullptr;
	}
	return s;
}

void FreePlayerSurface(PlayerSurface* surface)
{
	delete surface;
}

bool ViewPicture(const Model& model, int kind, Picture& out)
{
	Mdl m;
	if (!m.Load(model))
		return false;
	Rig rig(m.numbones);
	ViewRig(m, rig);
	const int s = FindSlot(m, rig, kind);
	if (s < 0)
		return false;
	out.slot = s;
	out.width = m.tex[s].width;
	out.height = m.tex[s].height;
	out.flags = m.tex[s].flags;
	out.pixels.assign(m.Pixels(s), m.Pixels(s) + (size_t)out.width * out.height);
	memcpy(out.palette, m.Palette(s), 768);
	out.crc = Crc32(Crc32(0, out.pixels.data(), out.pixels.size()), out.palette, 768);
	return true;
}

bool BakeView(const PlayerSurface& player, const Model& model, int kind, Bake& out, const Cancel* cancel)
{
	Mdl m;
	if (!m.Load(model) || (cancel != nullptr && cancel->Is()))
		return false;
	Rig rig(m.numbones);
	ViewRig(m, rig);
	const int slot = FindSlot(m, rig, kind);
	if (slot < 0)
		return false;
	const int w = m.tex[slot].width, h = m.tex[slot].height;
	const size_t area = (size_t)w * h;

	// the view model's frames: the back of its hands faces the eye
	std::vector<ArmFrame> arms(rig.arms.size());
	std::vector<int> side(rig.arms.size(), -1), pair(rig.arms.size(), -1);
	LegFrame legFrame;
	legFrame.ok = false;
	if (kind == kArms)
	{
		Vec mean = Make(0, 0, 0);
		int counted = 0;
		for (size_t i = 0; i < arms.size(); i++)
		{
			ArmBegin(m, rig.arms[i], arms[i]);
			if (arms[i].ok)
			{
				mean = mean + arms[i].W;
				counted++;
			}
		}
		if (counted == 0)
			return false;
		mean = mean * (1.0 / counted);
		Vec forward = UnitH(mean);
		if (Length(forward) < 0.5)
			forward = Make(0, -1, 0);
		const Vec right = Cross(forward, Make(0, 0, 1));
		for (size_t i = 0; i < arms.size(); i++)
		{
			if (!arms[i].ok)
				continue;
			ArmFinish(arms[i], arms[i].centre * -1.0);
			side[i] = Dot(arms[i].W - mean, right) > 0.0 ? 1 : -1;
			for (size_t j = 0; j < player.arms.size() && pair[i] < 0; j++)
				if (player.arms[j].side == side[i] && player.arms[j].hand.Size() >= (size_t)kMinPoints &&
					player.arms[j].fore.Size() >= (size_t)kMinPoints)
					pair[i] = (int)j;
			for (size_t j = 0; j < player.arms.size() && pair[i] < 0; j++)
				if (player.arms[j].hand.Size() >= (size_t)kMinPoints && player.arms[j].fore.Size() >= (size_t)kMinPoints)
					pair[i] = (int)j;
		}
	}
	else
	{
		LegBegin(m, rig.hip, rig.legs, legFrame);
		if (!legFrame.ok || !player.legFrame.ok || player.legs.Size() < (size_t)kMinPoints)
			return false;
	}

	// the texels: where each lies on the view model, and what it is part of
	std::vector<unsigned char> covered(area, 0), region(area, kNone);
	std::vector<int> armOf(area, -1);
	std::vector<float> at(area * 3, 0.0f), pastAt(area, 0.0f);
	for (const Mesh& mesh : m.meshes)
	{
		if (mesh.slot != slot)
			continue;
		if (cancel != nullptr && cancel->Is())
			return false;
		for (const Tri& tri : mesh.tris)
		{
			int arm = -1;
			double past[3] = {0, 0, 0};
			if (kind == kArms)
			{
				const int a0 = rig.handOf[tri.v[0].bone];
				if (a0 >= 0 && a0 == rig.handOf[tri.v[1].bone] && a0 == rig.handOf[tri.v[2].bone] && arms[a0].ok)
				{
					arm = a0;
					for (int k = 0; k < 3; k++)
						past[k] = Dot(tri.v[k].pos - arms[a0].W, arms[a0].df);
				}
			}
			TriTexels(w, h, tri, [&](int x, int y, const double* wt) {
				const size_t i = (size_t)y * w + x;
				const Vec p = Interpolate(tri, wt);
				covered[i] = 1;
				at[i * 3] = (float)p[0];
				at[i * 3 + 1] = (float)p[1];
				at[i * 3 + 2] = (float)p[2];
				armOf[i] = arm;
				pastAt[i] = (float)(wt[0] * past[0] + wt[1] * past[1] + wt[2] * past[2]);
				if (kind == kArms)
					region[i] = arm >= 0 ? (pastAt[i] > 0.0f ? kSkin : kSleeve) : kNone;
				else
				{
					const int r = rig.reg[tri.v[Nearest(wt)].bone];
					region[i] = (r == kPants || r == kBoots) ? (unsigned char)r : (unsigned char)kNone;
				}
			});
		}
	}

	// the colours: the view picture's own, and the player's where the texel is part of a hand, a forearm or a leg
	const unsigned char* px = m.Pixels(slot);
	const unsigned char* pal = m.Palette(slot);
	std::vector<unsigned char> rgb(area * 3);
	bool baked = false;
	for (size_t i = 0; i < area; i++)
	{
		if ((i & 1023) == 0 && cancel != nullptr && cancel->Is())
			return false;
		const unsigned char* own = pal + px[i] * 3;
		rgb[i * 3] = own[0];
		rgb[i * 3 + 1] = own[1];
		rgb[i * 3 + 2] = own[2];
		if (covered[i] == 0 || region[i] == kNone)
			continue;
		const Vec p = Make(at[i * 3], at[i * 3 + 1], at[i * 3 + 2]);
		if (kind == kArms)
		{
			const int j = armOf[i] >= 0 ? pair[armOf[i]] : -1;
			if (j < 0)
				continue;
			unsigned char fromHand[3], fromFore[3];
			const double band = g_tuning.blend;
			const bool nearWrist = fabs(pastAt[i]) < band;
			if (region[i] == kSkin || nearWrist)
				player.arms[j].hand.Nearest(HandCoords(arms[armOf[i]], p), fromHand);
			if (region[i] == kSleeve || nearWrist)
				player.arms[j].fore.Nearest(ForeCoords(arms[armOf[i]], p), fromFore);
			if (nearWrist)
			{
				// a smooth step from the forearm's texels to the hand's across the wrist
				const double t = (pastAt[i] + band) / (2.0 * band);
				const double mix = t * t * (3.0 - 2.0 * t);
				for (int c = 0; c < 3; c++)
					rgb[i * 3 + c] = (unsigned char)std::min(std::max(nearbyint(fromHand[c] * mix + fromFore[c] * (1.0 - mix)), 0.0), 255.0);
			}
			else
				memcpy(&rgb[i * 3], region[i] == kSkin ? fromHand : fromFore, 3);
		}
		else
			player.legs.Nearest(LegCoords(legFrame, p), &rgb[i * 3]);
		baked = true;
	}
	if (!baked)
		return false;

	// the view picture's own shading back on the hands and the forearms: the fingers' definition, the arm's roundness
	if (cancel != nullptr && cancel->Is())
		return false;
	if (kind == kArms && g_tuning.ao > 0.0)
	{
		std::vector<double> L(area);
		for (size_t i = 0; i < area; i++)
		{
			const unsigned char* own = pal + px[i] * 3;
			L[i] = own[0] * 0.299 + own[1] * 0.587 + own[2] * 0.114;
		}
		for (int region_ = kSkin; region_ <= kSleeve; region_++)
		{
			std::vector<unsigned char> mask(area, 0);
			for (size_t i = 0; i < area; i++)
				mask[i] = (covered[i] != 0 && region[i] == region_ && armOf[i] >= 0 && pair[armOf[i]] >= 0) ? 1 : 0;
			std::vector<float> factor;
			Shading(L, mask, w, h, std::max(2, w / 64), factor);
			for (size_t i = 0; i < area; i++)
				if (mask[i] != 0)
					for (int c = 0; c < 3; c++)
						rgb[i * 3 + c] = (unsigned char)std::min(255.0f, std::max(0.0f, floorf(rgb[i * 3 + c] * factor[i] + 0.5f)));
		}
	}

	// no rim: the texels no triangle covers take the final colour of the nearest one that does
	const std::vector<int> src = NearestCovered(covered, w, h);
	std::vector<unsigned char> filled(area * 3);
	for (size_t i = 0; i < area; i++)
		memcpy(&filled[i * 3], &rgb[(size_t)src[i] * 3], 3);
	Quantise(filled, w, h, out);
	return true;
}

void ToRgba(const Picture& pic, const Bake& bake, unsigned char* rgba)
{
	const size_t area = (size_t)pic.width * pic.height;
	const bool masked = (pic.flags & 0x0040) != 0; // STUDIO_NF_MASKED
	for (size_t i = 0; i < area; i++)
	{
		const unsigned char* c = bake.palette + bake.pixels[i] * 3;
		rgba[i * 4] = c[0];
		rgba[i * 4 + 1] = c[1];
		rgba[i * 4 + 2] = c[2];
		rgba[i * 4 + 3] = (masked && pic.pixels[i] == 255) ? 0 : 255;
	}
}

void EncodeBmp(const Bake& bake, std::vector<unsigned char>& out)
{
	const int w = bake.width, h = bake.height;
	const int stride = (w + 3) & ~3;
	const int offset = 14 + 40 + 1024;
	const int size = offset + stride * h;
	out.assign(size, 0);
	unsigned char* p = out.data();
	auto put32 = [](unsigned char* at, int v) { memcpy(at, &v, 4); };
	auto put16 = [](unsigned char* at, short v) { memcpy(at, &v, 2); };
	p[0] = 'B';
	p[1] = 'M';
	put32(p + 2, size);
	put32(p + 10, offset);
	put32(p + 14, 40);
	put32(p + 18, w);
	put32(p + 22, h);
	put16(p + 26, 1);
	put16(p + 28, 8);
	put32(p + 30, 0);
	put32(p + 34, stride * h);
	put32(p + 38, 2835);
	put32(p + 42, 2835);
	put32(p + 46, 256);
	put32(p + 50, 256);
	for (int i = 0; i < 256; i++)
	{
		p[54 + i * 4] = bake.palette[i * 3 + 2];
		p[54 + i * 4 + 1] = bake.palette[i * 3 + 1];
		p[54 + i * 4 + 2] = bake.palette[i * 3];
	}
	for (int y = 0; y < h; y++)
		memcpy(p + offset + (size_t)(h - 1 - y) * stride, bake.pixels.data() + (size_t)y * w, w);
}

bool DecodeBmp(const unsigned char* data, size_t len, int width, int height, Bake& out)
{
	Bytes b{data, (int)std::min(len, (size_t)0x7FFFFFFF)};
	if (!b.Has(0, 54) || data[0] != 'B' || data[1] != 'M' || b.I32(14) < 40)
		return false;
	const int w = b.I32(18), hs = b.I32(22), offset = b.I32(10);
	const int h = hs < 0 ? -hs : hs;
	if (w != width || h != height || b.I16(28) != 8 || b.I32(30) != 0)
		return false;
	int colours = b.I32(46);
	if (colours <= 0 || colours > 256)
		colours = 256;
	const int stride = (w + 3) & ~3;
	const int palAt = 14 + b.I32(14);
	if (!b.Has(palAt, colours * 4) || !b.Has(offset, stride * h))
		return false;
	out.width = width;
	out.height = height;
	memset(out.palette, 0, 768);
	for (int i = 0; i < colours; i++)
	{
		out.palette[i * 3] = data[palAt + i * 4 + 2];
		out.palette[i * 3 + 1] = data[palAt + i * 4 + 1];
		out.palette[i * 3 + 2] = data[palAt + i * 4];
	}
	out.pixels.resize((size_t)w * h);
	for (int y = 0; y < h; y++)
	{
		const int row = hs < 0 ? y : h - 1 - y;
		memcpy(out.pixels.data() + (size_t)y * w, data + offset + (size_t)row * stride, w);
	}
	return true;
}
} // namespace h9hg
