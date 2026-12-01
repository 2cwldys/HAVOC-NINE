/*
h9_handsgen.cpp -- H9: the generated first-person hands, sleeves, pants and boots, without the engine

Every rule here reads a model's shape (its skeleton's tree, the rest pose's joints and vertices, the triangles' texture
coordinates), never a bone's or a texture's name: bone names differ between models ("Bip01 L Hand", "Bip01 SX Mano",
"Bone02"), and a view model added to the game is read the same way as the ones there are.

THE PLAYER MODEL (PlayerColoursOf)
  The neck is h9_body's: the bone with three or more children, two of them limbs (three bones or more down), standing
  highest, in the top 40% of the model's height. Its limbs are the arms (of three or more the one that reaches highest,
  the head with bones of its own under it, is left out). On an arm's main path (down the child with the deepest subtree)
  the two longest consecutive bones are the upper arm and the forearm and the bone they lead to is the hand: the wrist is
  the hand's joint, the arm's direction the elbow's joint to it. The spine is the neck's single-child ancestors; the bone
  under them is the pelvis and its other children's subtrees are the legs.
  Sampled texels (each triangle's texels, a value taken across the triangle from its three vertices in the rest pose;
  every vertex of the triangle on the same arm or leg; a triangle that faces along the limb, its normal within 45
  degrees of the arm's direction or of up, is the end of a fist, a sleeve's opening or a sole and is left out):
    skin    more than 0.5 units past the wrist
    sleeve  more than 1.5 units before the wrist, on the upper arm or the forearm
    boots   under 12% of the leg's length (the hips' joint over its lowest vertex) over its lowest vertex
    pants   between 30% and 90% of it
  An additive texture's texels (a glow, or a model drawn invisible) are not sampled. Each region's colours: their mean,
  their mean brightness and its spread, and the dominant tone: the cell of a grid of 16 levels a channel that holds the
  most texels with its 26 neighbours, the mean of the texels there.

THE VIEW MODEL (ViewPicture)
  A hand is a bone with two or more fingers (a single chain of 2 to 4 bones ending in a leaf within 12 units of it) that
  hangs under a bone with one child and not under another hand (a gun held in the hand has bones of the same shape).
  The hand and its fingers are skin, its single-child ancestors the arm, the nearest the elbow. The legs are h9_body's
  vlegs: a bone with two children that each run down a single chain of 2 bones or more ending 24 units or more under it
  and more down than across; the bones of a chain within 22% of the drop over its lowest joint are the boot, the rest of
  the legs the pants, the single-child bones over the legs the body (left as it is).
  The arms picture: the texture 90% or more of whose triangles' vertices hang on arms, 3% or more on a sleeve bone, 30%
  or more on a hand. The body picture: 90% or more on the legs and the body over them, 3% or more on a boot bone, 10% or
  more on the pants. A texel on an arm's triangle is skin past the wrist and sleeve before it (the distance taken across
  the triangle); any other labelled texel takes the region of its nearest vertex's bone. The labels then grow two texels
  into the texels no triangle covers, so the filtered edge of an island takes the new colour as well.

THE COLOURS (MakeLayers)
  Each region of the view picture is recoloured from the player's same region. A texel keeps its brightness against its
  region's in the view picture (z = (l - mean) / spread): the new brightness is the player's mean plus z times the
  player's spread, held between 0.5 and 1.5 times the view picture's and under 0.45 times the player's mean plus 6, so
  the view picture's shading and detail stay and the player's pattern noise does not come in. The colour is the player's
  base colour (two thirds the dominant tone, one third the mean) scaled to that brightness; a channel over 255 gives its
  excess to the others. The two recoloured copies are cut to one palette of 256 colours by median cut.
*/

#include "h9_handsgen.h"

#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <algorithm>
#include <map>

namespace h9hg
{
namespace
{
const int kMaxBones = 256;
const int kMinSamples = 24;

const double kHandPast = 0.5;
const double kSleeveBefore = 1.5;
const double kBootTop = 0.12;
const double kPantsLow = 0.30;
const double kPantsHigh = 0.90;
const double kViewBoot = 0.22;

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
	double pos[3];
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
	void Pos(int b, double* out) const
	{
		out[0] = world[b].m[0][3];
		out[1] = world[b].m[1][3];
		out[2] = world[b].m[2][3];
	}
	double Dist(int a, int b) const
	{
		double pa[3], pb[3];
		Pos(a, pa);
		Pos(b, pb);
		return sqrt((pa[0] - pb[0]) * (pa[0] - pb[0]) + (pa[1] - pb[1]) * (pa[1] - pb[1]) + (pa[2] - pb[2]) * (pa[2] - pb[2]));
	}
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
	for (int bp = 0; bp < numbodyparts; bp++)
	{
		const int nummodels = d.I32(bodypartindex + bp * 76 + 64);
		const int modelindex = d.I32(bodypartindex + bp * 76 + 72);
		if (nummodels < 0 || nummodels > 64 || !d.Has(modelindex, nummodels * 112))
			return false;
		for (int sm = 0; sm < nummodels; sm++)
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
							double lv[3] = {d.F32(vertindex + v * 12), d.F32(vertindex + v * 12 + 4), d.F32(vertindex + v * 12 + 8)};
							const Mat& w = world[b];
							for (int r = 0; r < 3; r++)
								out.pos[r] = w.m[r][0] * lv[0] + w.m[r][1] * lv[1] + w.m[r][2] * lv[2] + w.m[r][3];
						}
						else
						{
							out.bone = 0;
							out.pos[0] = out.pos[1] = out.pos[2] = 0.0;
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
std::vector<unsigned char> Subtree(const Mdl& m, int root)
{
	std::vector<unsigned char> in(m.numbones, 0);
	in[root] = 1;
	for (int i = root + 1; i < m.numbones; i++)
		if (m.parent[i] >= 0 && in[m.parent[i]] != 0)
			in[i] = 1;
	return in;
}

struct Rig
{
	std::vector<unsigned char> reg;
	std::vector<int> handOf; // an arm bone's hand, -1 none
	std::vector<int> legOf;  // a leg bone's leg, -1 none
	struct Hand
	{
		double wrist[3];
		double dir[3];
	};
	std::vector<Hand> hands;
	struct Leg
	{
		double top;
		double bottom;
		bool found;
	};
	std::vector<Leg> legs;

	explicit Rig(int n) : reg(n, kNone), handOf(n, -1), legOf(n, -1) {}

	void AddHand(const Mdl& m, int hand, int elbow, const std::vector<unsigned char>& sleeve, const std::vector<unsigned char>& skin)
	{
		Hand h;
		double e[3];
		m.Pos(hand, h.wrist);
		m.Pos(elbow, e);
		const double dx = h.wrist[0] - e[0], dy = h.wrist[1] - e[1], dz = h.wrist[2] - e[2];
		const double len = sqrt(dx * dx + dy * dy + dz * dz);
		if (len < 1e-3)
			return;
		h.dir[0] = dx / len;
		h.dir[1] = dy / len;
		h.dir[2] = dz / len;
		hands.push_back(h);
		const int k = (int)hands.size() - 1;
		for (int b = 0; b < m.numbones; b++)
		{
			if (sleeve[b] != 0)
			{
				reg[b] = kSleeve;
				handOf[b] = k;
			}
			if (skin[b] != 0)
			{
				reg[b] = kSkin;
				handOf[b] = k;
			}
		}
	}

	double PastWrist(const Vert& v) const
	{
		const Hand& h = hands[handOf[v.bone]];
		return (v.pos[0] - h.wrist[0]) * h.dir[0] + (v.pos[1] - h.wrist[1]) * h.dir[1] + (v.pos[2] - h.wrist[2]) * h.dir[2];
	}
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

void PlayerRig(const Mdl& m, Rig& rig)
{
	const std::vector<int> depth = Depths(m);
	const int neck = Neck(m, depth);
	if (neck < 0)
		return;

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
			const std::vector<unsigned char> sub = Subtree(m, k);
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
		const int hand = path[bi + 2];
		const std::vector<unsigned char> skin = Subtree(m, hand);
		std::vector<unsigned char> sleeve = Subtree(m, path[bi]);
		for (int b = 0; b < m.numbones; b++)
			if (skin[b] != 0)
				sleeve[b] = 0;
		rig.AddHand(m, hand, path[bi + 1], sleeve, skin);
	}

	int lowest = neck;
	for (int a = m.parent[neck]; a >= 0 && m.kids[a].size() == 1; a = m.parent[a])
		lowest = a;
	const int pelvis = m.parent[lowest];
	if (pelvis < 0)
		return;
	for (int k : m.kids[pelvis])
	{
		if (k == lowest)
			continue;
		const std::vector<unsigned char> leg = Subtree(m, k);
		Rig::Leg l;
		l.top = m.Z(pelvis);
		l.bottom = 0.0;
		l.found = false;
		rig.legs.push_back(l);
		for (int b = 0; b < m.numbones; b++)
			if (leg[b] != 0)
			{
				rig.reg[b] = kPants;
				rig.legOf[b] = (int)rig.legs.size() - 1;
			}
	}
	// a leg's bottom: its lowest vertex
	for (const Mesh& mesh : m.meshes)
		for (const Tri& tri : mesh.tris)
			for (const Vert& v : tri.v)
			{
				const int k = rig.legOf[v.bone];
				if (k >= 0 && (!rig.legs[k].found || v.pos[2] < rig.legs[k].bottom))
				{
					rig.legs[k].bottom = v.pos[2];
					rig.legs[k].found = true;
				}
			}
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
	std::vector<unsigned char> taken(m.numbones, 0);
	for (int h = 0; h < m.numbones; h++)
	{
		const int p = m.parent[h];
		if (p >= 0 && taken[p] != 0)
		{
			taken[h] = 1;
			continue;
		}
		std::vector<unsigned char> skin(m.numbones, 0);
		int fingers = 0;
		for (int k : m.kids[h])
			if (FingerChain(m, k, h))
			{
				fingers++;
				const std::vector<unsigned char> sub = Subtree(m, k);
				for (int b = 0; b < m.numbones; b++)
					skin[b] |= sub[b];
			}
		if (fingers < 2 || p < 0 || m.kids[p].size() != 1)
			continue;
		skin[h] = 1;
		std::vector<unsigned char> sleeve(m.numbones, 0);
		for (int a = p; a >= 0 && m.kids[a].size() == 1; a = m.parent[a])
			sleeve[a] = 1;
		rig.AddHand(m, h, p, sleeve, skin);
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
			double pf[3], pt[3];
			m.Pos(f, pf);
			m.Pos(cur, pt);
			const double drop = pf[2] - pt[2];
			const double across2 = (pt[0] - pf[0]) * (pt[0] - pf[0]) + (pt[1] - pf[1]) * (pt[1] - pf[1]);
			if (!m.kids[cur].empty() || chains[c].size() < 2 || drop < 24.0 || drop * drop < across2)
				legs = false;
		}
		if (!legs)
			continue;
		rig.reg[f] = kPants;
		for (int c = 0; c < 2; c++)
		{
			const double top = m.Z(f);
			double bottom = m.Z(chains[c][0]);
			for (int b : chains[c])
				bottom = std::min(bottom, m.Z(b));
			for (int b : chains[c])
				rig.reg[b] = (m.Z(b) - bottom < kViewBoot * (top - bottom)) ? kBoots : kPants;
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

// a triangle facing along the limb: its normal within 45 degrees of the axis
bool EndOn(const Tri& tri, const double* axis)
{
	const double* a = tri.v[0].pos;
	const double* b = tri.v[1].pos;
	const double* c = tri.v[2].pos;
	const double u[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
	const double v[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
	const double n[3] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
	const double k = sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
	if (k < 1e-6)
		return true;
	return fabs((n[0] * axis[0] + n[1] * axis[1] + n[2] * axis[2]) / k) > 0.7071;
}

void PlayerSamples(const Mdl& m, int slot, const Rig& rig, std::vector<unsigned char>& lab)
{
	const int w = m.tex[slot].width, h = m.tex[slot].height;
	lab.assign((size_t)w * h, kNone);
	static const double up[3] = {0.0, 0.0, 1.0};
	for (const Mesh& mesh : m.meshes)
	{
		if (mesh.slot != slot)
			continue;
		for (const Tri& tri : mesh.tris)
		{
			const int h0 = rig.handOf[tri.v[0].bone], l0 = rig.legOf[tri.v[0].bone];
			if (h0 >= 0 && h0 == rig.handOf[tri.v[1].bone] && h0 == rig.handOf[tri.v[2].bone])
			{
				if (EndOn(tri, rig.hands[h0].dir))
					continue;
				const double past[3] = {rig.PastWrist(tri.v[0]), rig.PastWrist(tri.v[1]), rig.PastWrist(tri.v[2])};
				TriTexels(w, h, tri, [&](int x, int y, const double* wt) {
					const double d = wt[0] * past[0] + wt[1] * past[1] + wt[2] * past[2];
					if (d > kHandPast)
						lab[(size_t)y * w + x] = kSkin;
					else if (d < -kSleeveBefore && rig.reg[tri.v[Nearest(wt)].bone] == kSleeve)
						lab[(size_t)y * w + x] = kSleeve;
				});
			}
			else if (l0 >= 0 && l0 == rig.legOf[tri.v[1].bone] && l0 == rig.legOf[tri.v[2].bone])
			{
				const Rig::Leg& leg = rig.legs[l0];
				if (!leg.found || leg.top - leg.bottom < 4.0 || EndOn(tri, up))
					continue;
				const double length = leg.top - leg.bottom;
				TriTexels(w, h, tri, [&](int x, int y, const double* wt) {
					const double f = (wt[0] * tri.v[0].pos[2] + wt[1] * tri.v[1].pos[2] + wt[2] * tri.v[2].pos[2] - leg.bottom) / length;
					if (f < kBootTop)
						lab[(size_t)y * w + x] = kBoots;
					else if (f > kPantsLow && f < kPantsHigh)
						lab[(size_t)y * w + x] = kPants;
				});
			}
		}
	}
}

void ViewLabels(const Mdl& m, int slot, const Rig& rig, std::vector<unsigned char>& lab)
{
	const int w = m.tex[slot].width, h = m.tex[slot].height;
	lab.assign((size_t)w * h, kNone);
	for (const Mesh& mesh : m.meshes)
	{
		if (mesh.slot != slot)
			continue;
		for (const Tri& tri : mesh.tris)
		{
			const int h0 = rig.handOf[tri.v[0].bone];
			if (h0 >= 0 && h0 == rig.handOf[tri.v[1].bone] && h0 == rig.handOf[tri.v[2].bone])
			{
				const double past[3] = {rig.PastWrist(tri.v[0]), rig.PastWrist(tri.v[1]), rig.PastWrist(tri.v[2])};
				TriTexels(w, h, tri, [&](int x, int y, const double* wt) {
					lab[(size_t)y * w + x] = (wt[0] * past[0] + wt[1] * past[1] + wt[2] * past[2] > 0.0) ? kSkin : kSleeve;
				});
			}
			else
			{
				TriTexels(w, h, tri, [&](int x, int y, const double* wt) {
					const int r = rig.reg[tri.v[Nearest(wt)].bone];
					if (r != kNone && r != kTorso)
						lab[(size_t)y * w + x] = (unsigned char)r;
				});
			}
		}
	}
}

// unlabelled texels next to a labelled one (up, left, right, down: the first) take its label, `times` times over
void Grow(std::vector<unsigned char>& lab, int w, int h, int times)
{
	static const int dx[4] = {0, -1, 1, 0};
	static const int dy[4] = {-1, 0, 0, 1};
	for (int pass = 0; pass < times; pass++)
	{
		std::vector<unsigned char> out = lab;
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++)
			{
				if (lab[(size_t)y * w + x] != kNone)
					continue;
				for (int k = 0; k < 4; k++)
				{
					const int xx = x + dx[k], yy = y + dy[k];
					if (xx >= 0 && xx < w && yy >= 0 && yy < h && lab[(size_t)yy * w + xx] != kNone)
					{
						out[(size_t)y * w + x] = lab[(size_t)yy * w + xx];
						break;
					}
				}
			}
		lab.swap(out);
	}
}

// ---- colours --------------------------------------------------------------------------------------------------------

double Luma(double r, double g, double b)
{
	return r * 0.299 + g * 0.587 + b * 0.114;
}

// cols: r, g, b triples
void StatsOf(const std::vector<unsigned char>& cols, Stats& s)
{
	memset(&s, 0, sizeof(s));
	const size_t n = cols.size() / 3;
	s.n = (int)n;
	if (n == 0)
		return;
	double sum[3] = {0, 0, 0}, sl = 0.0, sl2 = 0.0;
	static int hist[16][16][16];
	memset(hist, 0, sizeof(hist));
	for (size_t i = 0; i < n; i++)
	{
		const unsigned char* c = &cols[i * 3];
		sum[0] += c[0];
		sum[1] += c[1];
		sum[2] += c[2];
		const double l = Luma(c[0], c[1], c[2]);
		sl += l;
		hist[c[0] >> 4][c[1] >> 4][c[2] >> 4]++;
	}
	const double luma = sl / n;
	for (size_t i = 0; i < n; i++)
	{
		const unsigned char* c = &cols[i * 3];
		const double l = Luma(c[0], c[1], c[2]) - luma;
		sl2 += l * l;
	}
	for (int k = 0; k < 3; k++)
		s.mean[k] = (float)(sum[k] / n);
	s.luma = (float)luma;
	s.spread = (float)sqrt(sl2 / n);

	long best = -1;
	int br = 0, bg = 0, bb = 0;
	for (int r = 0; r < 16; r++)
		for (int g = 0; g < 16; g++)
			for (int b = 0; b < 16; b++)
			{
				long around = 0;
				for (int i = r - 1; i <= r + 1; i++)
					for (int j = g - 1; j <= g + 1; j++)
						for (int k = b - 1; k <= b + 1; k++)
							if (i >= 0 && i < 16 && j >= 0 && j < 16 && k >= 0 && k < 16)
								around += hist[i][j][k];
				if (around > best)
				{
					best = around;
					br = r;
					bg = g;
					bb = b;
				}
			}
	double tone[3] = {0, 0, 0};
	long count = 0;
	for (size_t i = 0; i < n; i++)
	{
		const unsigned char* c = &cols[i * 3];
		if (abs((c[0] >> 4) - br) <= 1 && abs((c[1] >> 4) - bg) <= 1 && abs((c[2] >> 4) - bb) <= 1)
		{
			tone[0] += c[0];
			tone[1] += c[1];
			tone[2] += c[2];
			count++;
		}
	}
	for (int k = 0; k < 3; k++)
		s.tone[k] = (float)(tone[k] / count);
}

// one colour of a view picture's region in the player's colours
void Transfer(const unsigned char* src, double srcLuma, double srcSpread, const Stats& dst, unsigned char* out)
{
	const double lt = dst.luma, st = dst.spread;
	const double ss = std::max(srcSpread, 1.0);
	double s = std::min(std::max(st, 0.5 * ss), 1.5 * ss);
	s = std::min(s, 0.45 * lt + 6.0);
	double base[3];
	for (int k = 0; k < 3; k++)
		base[k] = dst.tone[k] * (2.0 / 3.0) + dst.mean[k] * (1.0 / 3.0);
	const double lb = std::max(Luma(base[0], base[1], base[2]), 1.0);
	const double z = (Luma(src[0], src[1], src[2]) - srcLuma) / ss;
	const double nl = std::min(std::max(lt + z * s, 0.0), 255.0);
	double c[3];
	double top = 0.0;
	for (int k = 0; k < 3; k++)
	{
		c[k] = base[k] * (nl / lb);
		top = std::max(top, c[k]);
	}
	const double over = std::max(top - 255.0, 0.0);
	for (int k = 0; k < 3; k++)
	{
		if (c[k] < 255.0)
			c[k] += over;
		const double v = std::min(std::max(nearbyint(c[k]), 0.0), 255.0);
		out[k] = (unsigned char)v;
	}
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

void LayerRegions(int kind, int* regions)
{
	regions[0] = kind == kArms ? kSkin : kPants;
	regions[1] = kind == kArms ? kSleeve : kBoots;
}
} // namespace

// ---- the interface --------------------------------------------------------------------------------------------------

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

bool PlayerColoursOf(const Model& model, PlayerColours& out)
{
	memset(&out, 0, sizeof(out));
	Mdl m;
	if (!m.Load(model))
		return false;
	Rig rig(m.numbones);
	PlayerRig(m, rig);
	if (rig.hands.empty() && rig.legs.empty())
		return false;

	std::vector<unsigned char> cols[kRegions];
	std::vector<unsigned char> lab;
	for (int slot = 0; slot < (int)m.tex.size(); slot++)
	{
		// an additive texture (STUDIO_NF_ADDITIVE) adds light and shows no colour of its own: a glow, or a model drawn
		// invisible
		if (m.tex[slot].width <= 0 || (m.tex[slot].flags & 0x0020) != 0)
			continue;
		PlayerSamples(m, slot, rig, lab);
		const unsigned char* px = m.Pixels(slot);
		const unsigned char* pal = m.Palette(slot);
		const bool masked = (m.tex[slot].flags & 0x0040) != 0; // STUDIO_NF_MASKED
		for (size_t i = 0; i < lab.size(); i++)
		{
			if (lab[i] == kNone || (masked && px[i] == 255))
				continue;
			const unsigned char* c = pal + px[i] * 3;
			cols[lab[i]].insert(cols[lab[i]].end(), c, c + 3);
		}
	}
	for (int r = kSkin; r <= kBoots; r++)
		StatsOf(cols[r], out.region[r]);
	return true;
}

bool ViewPicture(const Model& model, int kind, Picture& out)
{
	Mdl m;
	if (!m.Load(model))
		return false;
	Rig rig(m.numbones);
	ViewRig(m, rig);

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
		if ((kind == kArms && !arms) || (kind == kBody && !body))
			continue;

		out.slot = s;
		out.width = m.tex[s].width;
		out.height = m.tex[s].height;
		out.flags = m.tex[s].flags;
		out.pixels.assign(m.Pixels(s), m.Pixels(s) + (size_t)out.width * out.height);
		memcpy(out.palette, m.Palette(s), 768);
		ViewLabels(m, s, rig, out.labels);
		Grow(out.labels, out.width, out.height, 2);
		out.crc = Crc32(Crc32(0, out.pixels.data(), out.pixels.size()), out.palette, 768);
		return true;
	}
	return false;
}

void MakeLayers(const Picture& pic, int kind, const PlayerColours& pc, Layers& out)
{
	int regions[2];
	LayerRegions(kind, regions);
	const size_t area = (size_t)pic.width * pic.height;

	// each layer's colour for each palette index, and how many texels have that index
	unsigned char colour[2][256][3];
	long count[256];
	memset(count, 0, sizeof(count));
	for (size_t i = 0; i < area; i++)
		count[pic.pixels[i]]++;
	for (int layer = 0; layer < 2; layer++)
	{
		const int r = regions[layer];
		std::vector<unsigned char> src;
		for (size_t i = 0; i < area; i++)
			if (pic.labels[i] == r)
				src.insert(src.end(), pic.palette + pic.pixels[i] * 3, pic.palette + pic.pixels[i] * 3 + 3);
		Stats ss;
		StatsOf(src, ss);
		const bool recolour = ss.n > 0 && pc.region[r].n >= kMinSamples;
		for (int i = 0; i < 256; i++)
		{
			if (recolour)
				Transfer(pic.palette + i * 3, ss.luma, ss.spread, pc.region[r], colour[layer][i]);
			else
				memcpy(colour[layer][i], pic.palette + i * 3, 3);
		}
	}

	// the colours used, each once with the texels that have it
	std::map<int, long> used;
	for (int layer = 0; layer < 2; layer++)
		for (int i = 0; i < 256; i++)
			if (count[i] > 0)
				used[(colour[layer][i][0] << 16) | (colour[layer][i][1] << 8) | colour[layer][i][2]] += count[i];
	std::vector<Entry> entries;
	for (const auto& u : used)
		entries.push_back(Entry{{(u.first >> 16) & 0xFF, (u.first >> 8) & 0xFF, u.first & 0xFF}, u.second, 0});
	MedianCut(entries, out.palette);
	std::map<int, int> boxOf;
	for (const Entry& e : entries)
		boxOf[(e.c[0] << 16) | (e.c[1] << 8) | e.c[2]] = e.box;

	unsigned char index[2][256];
	for (int layer = 0; layer < 2; layer++)
		for (int i = 0; i < 256; i++)
		{
			const auto it = boxOf.find((colour[layer][i][0] << 16) | (colour[layer][i][1] << 8) | colour[layer][i][2]);
			index[layer][i] = (unsigned char)(it != boxOf.end() ? it->second : 0);
		}

	out.width = pic.width;
	out.height = pic.height;
	out.pixels.resize(area * 2);
	for (int layer = 0; layer < 2; layer++)
		for (size_t i = 0; i < area; i++)
			out.pixels[layer * area + i] = index[layer][pic.pixels[i]];
}

void Compose(const Picture& pic, int kind, const Layers& layers, unsigned char* rgba)
{
	int regions[2];
	LayerRegions(kind, regions);
	const size_t area = (size_t)pic.width * pic.height;
	const bool masked = (pic.flags & 0x0040) != 0; // STUDIO_NF_MASKED
	for (size_t i = 0; i < area; i++)
	{
		const unsigned char* c = pic.palette + pic.pixels[i] * 3;
		if (pic.labels[i] == regions[0])
			c = layers.palette + layers.pixels[i] * 3;
		else if (pic.labels[i] == regions[1])
			c = layers.palette + layers.pixels[area + i] * 3;
		rgba[i * 4] = c[0];
		rgba[i * 4 + 1] = c[1];
		rgba[i * 4 + 2] = c[2];
		rgba[i * 4 + 3] = (masked && pic.pixels[i] == 255) ? 0 : 255;
	}
}

void EncodeBmp(const Layers& layers, std::vector<unsigned char>& out)
{
	const int w = layers.width, h = layers.height * 2;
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
		p[54 + i * 4] = layers.palette[i * 3 + 2];
		p[54 + i * 4 + 1] = layers.palette[i * 3 + 1];
		p[54 + i * 4 + 2] = layers.palette[i * 3];
	}
	for (int y = 0; y < h; y++)
		memcpy(p + offset + (size_t)(h - 1 - y) * stride, layers.pixels.data() + (size_t)y * w, w);
}

bool DecodeBmp(const unsigned char* data, size_t len, int width, int height, Layers& out)
{
	Bytes b{data, (int)std::min(len, (size_t)0x7FFFFFFF)};
	if (!b.Has(0, 54) || data[0] != 'B' || data[1] != 'M' || b.I32(14) < 40)
		return false;
	const int w = b.I32(18), hs = b.I32(22), offset = b.I32(10);
	const int h = hs < 0 ? -hs : hs;
	if (w != width || h != height * 2 || b.I16(28) != 8 || b.I32(30) != 0)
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
