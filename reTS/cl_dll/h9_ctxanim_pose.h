// H9: the poses of the contextual animations (h9_ctxanim.cpp), with no engine: what they do to the bones of a view model
// and of a player model, read from the model's file alone. tests/ctxanim_test.cpp runs it on the game's models.
//
// THE VIEW MODEL. A hand is a bone with four or more chains of three bones under it, the forearm its parent, the left one
// the one further to the left in the first frame of the first sequence. The finger that starts nearest the wrist is the
// thumb, the others run from it to the little finger; the hand's frame is the way to the knuckles, the way from the index
// to the little finger, and (a left hand) their cross, the back of the hand. Each bone's own frame comes from where its
// child stands and from the side carried over from the rest pose, so no bone's name or axes matter. A forearm, hand and
// fingers without one vertex are a machine's: that view model has no arm to raise.
// One number p runs the whole move, 0 to 1 and back: up to kSwap the left arm leaves the weapon with whatever it holds and
// sinks under the picture; from there it comes up as the pose, and what else hangs on that hand (a second gun, a clip) is
// folded away. The weapon and the right hand turn aside meanwhile. At any p the picture is the same on the way up and down.
//
// THE PLAYER MODEL. The neck is the highest bone with three or more children, two of them limbs of three bones or more;
// the arms are its two limbs furthest apart, a short first bone being a clavicle. The wrist is brought to a place given in
// arm lengths from the shoulder, the elbow follows (two bones, the side it bends to given), the back of the hand turns to
// the face, and the hand closes. Everything is mixed by q with the pose the model is in: 0 is exactly that pose.
// A hand with finger bones closes by them. One without (its fingers are part of one stiff mesh) closes by its vertices:
// past the knuckles they follow a curve that rolls into the palm, for the time of the draw (FistBegin, FistEnd). A hand
// longer than 1.3 forearms is no hand but something a machine carries, and a forearm over 40 units long is nobody's (the
// invisible model is a person blown up until no part of him is in view): such a model has no arm to raise.
#pragma once

#include <math.h>
#include <string.h>
#include <vector>

namespace h9ca
{
const int kMaxBones = 128;
const float kDeg = 3.14159265358979f / 180.0f;
const float kSwap = 0.4f;  // p where the arm, out of sight, changes from the weapon's pose to the animation's
const float kAside = 0.6f; // p where the weapon has turned aside

struct Vec
{
	float x, y, z;
};
inline Vec V(float x, float y, float z) { Vec v = {x, y, z}; return v; }
inline Vec V(const float* f) { return V(f[0], f[1], f[2]); }
inline Vec operator+(const Vec& a, const Vec& b) { return V(a.x + b.x, a.y + b.y, a.z + b.z); }
inline Vec operator-(const Vec& a, const Vec& b) { return V(a.x - b.x, a.y - b.y, a.z - b.z); }
inline Vec operator*(const Vec& a, float s) { return V(a.x * s, a.y * s, a.z * s); }
inline float Dot(const Vec& a, const Vec& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec Cross(const Vec& a, const Vec& b) { return V(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
inline float Len(const Vec& a) { return sqrtf(Dot(a, a)); }
inline Vec Unit(const Vec& a)
{
	const float l = Len(a);
	return l > 1e-6f ? a * (1.0f / l) : V(1, 0, 0);
}
inline float Ease(float x)
{
	x = x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x);
	return x * x * (3.0f - 2.0f * x);
}

struct Mat // columns c0, c1, c2 are where the axes go
{
	float m[3][3];
};
inline Mat Cols(const Vec& a, const Vec& b, const Vec& c)
{
	Mat r = {{{a.x, b.x, c.x}, {a.y, b.y, c.y}, {a.z, b.z, c.z}}};
	return r;
}
inline Vec Col(const Mat& a, int i) { return V(a.m[0][i], a.m[1][i], a.m[2][i]); }
inline Vec operator*(const Mat& a, const Vec& v)
{
	return V(a.m[0][0] * v.x + a.m[0][1] * v.y + a.m[0][2] * v.z, a.m[1][0] * v.x + a.m[1][1] * v.y + a.m[1][2] * v.z,
		a.m[2][0] * v.x + a.m[2][1] * v.y + a.m[2][2] * v.z);
}
inline Mat operator*(const Mat& a, const Mat& b)
{
	Mat r;
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < 3; j++)
			r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j];
	return r;
}
inline Mat T(const Mat& a) // the transpose: a rotation's inverse
{
	Mat r;
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < 3; j++)
			r.m[i][j] = a.m[j][i];
	return r;
}
inline Mat Turn(const Vec& axis, float angle)
{
	const Vec k = Unit(axis);
	const float c = cosf(angle), s = sinf(angle), t = 1.0f - c;
	Mat r = {{{c + t * k.x * k.x, t * k.x * k.y - s * k.z, t * k.x * k.z + s * k.y},
		{t * k.y * k.x + s * k.z, c + t * k.y * k.y, t * k.y * k.z - s * k.x},
		{t * k.z * k.x - s * k.y, t * k.z * k.y + s * k.x, c + t * k.z * k.z}}};
	return r;
}
// x along d, y the part of s square to it
inline Mat Frame(const Vec& d0, const Vec& s0)
{
	const Vec d = Unit(d0);
	const Vec s = Unit(s0 - d * Dot(s0, d));
	return Cols(d, s, Cross(d, s));
}
// the shortest turn that brings a onto b
inline Mat Arc(const Vec& a0, const Vec& b0)
{
	const Vec a = Unit(a0), b = Unit(b0), v = Cross(a, b);
	const float s = Len(v);
	if (s < 1e-6f)
	{
		Mat r = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
		return r;
	}
	return Turn(v, atan2f(s, Dot(a, b)));
}
// from rotation a (t 0) to b (t 1) the short way
inline Mat Mix(const Mat& a, const Mat& b, float t)
{
	if (t <= 0.0f)
		return a;
	if (t >= 1.0f)
		return b;
	const Mat q = T(a) * b;
	float c = (q.m[0][0] + q.m[1][1] + q.m[2][2] - 1.0f) * 0.5f;
	c = c < -1.0f ? -1.0f : (c > 1.0f ? 1.0f : c);
	const float angle = acosf(c);
	if (angle < 1e-4f)
		return b;
	const Vec k = V(q.m[2][1] - q.m[1][2], q.m[0][2] - q.m[2][0], q.m[1][0] - q.m[0][1]);
	if (Len(k) < 1e-5f)
		return t < 0.5f ? a : b;
	return a * Turn(k, angle * t);
}

typedef float Bone[3][4];
inline Mat Rot(const Bone& b)
{
	Mat r;
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < 3; j++)
			r.m[i][j] = b[i][j];
	return r;
}
inline Vec Org(const Bone& b) { return V(b[0][3], b[1][3], b[2][3]); }
inline void Set(Bone& b, const Mat& r, const Vec& o)
{
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < 3; j++)
			b[i][j] = r.m[i][j];
	b[0][3] = o.x;
	b[1][3] = o.y;
	b[2][3] = o.z;
}

// ---- what an animation asks for ----------------------------------------------------------------------------------------

struct ViewPose // in the view model's space: x forward, y left, z up, the eye the origin
{
	float wrist[3];    // where the wrist comes to
	float along[3];    // the way the forearm points
	float back[3];     // the way the back of the hand faces
	float bend;        // the hand bent to the palm, degrees
	float curl[3];     // each finger's three joints, degrees; 0 0 0 is a flat hand
	float thumb[3][3]; // the thumb's three parts, each a direction of the hand: to the knuckles, to the little finger, to the back
	float side[3];     // where the arm sinks to with what it holds, out of the picture
	float rise[3];     // where the posed arm comes up from, out of the picture
	float asideMove[3], asidePitch, asideYaw; // the weapon and the right hand meanwhile
};

struct PlayerPose
{
	float wrist[3]; // the wrist from the shoulder, forward, left and up, in arm lengths
	float elbow[3]; // the side the elbow bends to, forward, left and up
	float bend;     // the hand bent to the palm, degrees
	float curl[3];  // each finger's joints, degrees
	float fist;     // a hand without finger bones: the whole roll of its fingers, degrees
	float thumb[3][3];
	float nod, look; // the head down and to the left, degrees
};

// ---- a model's file -----------------------------------------------------------------------------------------------------

struct File
{
	const unsigned char* p;
	int len;
	bool Has(int off, int n) const { return off >= 0 && n >= 0 && off <= len && n <= len - off; }
	int I(int off) const
	{
		int v;
		memcpy(&v, p + off, 4);
		return v;
	}
	float F(int off) const
	{
		float v;
		memcpy(&v, p + off, 4);
		return v;
	}
	Vec V3(int off) const { return V(F(off), F(off + 4), F(off + 8)); }
};

inline Mat Angles(const float* a) // a bone's three angles, in radians
{
	const float sr = sinf(a[0]), cr = cosf(a[0]), sp = sinf(a[1]), cp = cosf(a[1]), sy = sinf(a[2]), cy = cosf(a[2]);
	Mat r = {{{cp * cy, sr * sp * cy - cr * sy, cr * sp * cy + sr * sy}, {cp * sy, sr * sp * sy + cr * cy, cr * sp * sy - sr * cy},
		{-sp, sr * cp, cr * cp}}};
	return r;
}

struct Skeleton
{
	int n;
	int parent[kMaxBones];
	int depth[kMaxBones]; // the bones of the longest chain down from it, itself counted
	int kids[kMaxBones];
	Vec off[kMaxBones];   // from its parent, at rest
	Bone rest[kMaxBones]; // the rest pose, and the first frame of the first sequence of the file itself
	Bone idle[kMaxBones];
	int verts[kMaxBones]; // the vertices on it, over every body

	bool Read(const File& f);
	int Child(int b, int i) const // its i-th child
	{
		for (int k = b + 1; k < n; k++)
			if (parent[k] == b && i-- == 0)
				return k;
		return -1;
	}
	int Deepest(int b) const
	{
		int best = -1;
		for (int k = b + 1; k < n; k++)
			if (parent[k] == b && (best < 0 || depth[k] > depth[best]))
				best = k;
		return best;
	}
	void Mark(int b, unsigned char* sub) const // b and every bone under it
	{
		for (int k = 0; k < n; k++)
			sub[k] = (k == b || (k > b && parent[k] >= 0 && sub[parent[k]] != 0)) ? 1 : 0;
	}
	int ChainOf3(int b) const // b begins a chain of three bones and no more
	{
		if (kids[b] != 1)
			return 0;
		const int c = Child(b, 0);
		return kids[c] == 1 && kids[Child(c, 0)] == 0 ? 1 : 0;
	}
};

// calls f(model) with the offset of each body's model
template <class F>
void EachModel(const File& d, F f)
{
	const int parts = d.I(204), at = d.I(208);
	if (parts < 0 || parts > 64 || !d.Has(at, parts * 76))
		return;
	for (int p = 0; p < parts; p++)
	{
		const int count = d.I(at + p * 76 + 64), models = d.I(at + p * 76 + 72);
		if (count < 0 || count > 256 || !d.Has(models, count * 112))
			continue;
		for (int m = 0; m < count; m++)
		{
			const int o = models + m * 112;
			const int nv = d.I(o + 80), vi = d.I(o + 84), va = d.I(o + 88), nn = d.I(o + 92), ni = d.I(o + 96), na = d.I(o + 100);
			if (nv >= 0 && nn >= 0 && nv < 65536 && nn < 65536 && d.Has(vi, nv) && d.Has(va, nv * 12) && d.Has(ni, nn) && d.Has(na, nn * 12))
				f(o);
		}
	}
}

inline bool Skeleton::Read(const File& f)
{
	if (!f.Has(0, 244))
		return false;
	n = f.I(140);
	const int bones = f.I(144);
	if (n <= 0 || n > kMaxBones || !f.Has(bones, n * 112))
		return false;

	// the first sequence that is in this file
	int anim = -1;
	const int seqs = f.I(164), seqAt = f.I(168);
	if (seqs > 0 && seqs < 4096 && f.Has(seqAt, seqs * 176))
		for (int s = 0; s < seqs && anim < 0; s++)
			if (f.I(seqAt + s * 176 + 156) == 0)
			{
				const int a = f.I(seqAt + s * 176 + 124);
				if (!f.Has(a, n * 12))
					break;
				anim = a;
			}

	memset(kids, 0, sizeof(kids));
	memset(verts, 0, sizeof(verts));
	for (int i = 0; i < n; i++)
	{
		const int o = bones + i * 112;
		const int p = f.I(o + 32);
		parent[i] = (p >= 0 && p < i) ? p : -1;
		depth[i] = 1;
		if (parent[i] >= 0)
			kids[parent[i]]++;
		float v[6], w[6];
		for (int j = 0; j < 6; j++)
		{
			v[j] = w[j] = f.F(o + 64 + j * 4);
			if (anim >= 0)
			{
				unsigned short rel;
				memcpy(&rel, f.p + anim + i * 12 + j * 2, 2);
				const int val = anim + i * 12 + rel; // the first run of values: its count, then the first frame's value
				if (rel != 0 && f.Has(val, 4) && f.p[val + 1] != 0 && f.p[val] != 0)
				{
					short first;
					memcpy(&first, f.p + val + 2, 2);
					w[j] += first * f.F(o + 88 + j * 4);
				}
			}
		}
		off[i] = V(v[0], v[1], v[2]);
		const Mat r = Angles(v + 3), a = Angles(w + 3);
		if (parent[i] < 0)
		{
			Set(rest[i], r, off[i]);
			Set(idle[i], a, V(w));
		}
		else
		{
			const Bone &pr = rest[parent[i]], &pi = idle[parent[i]];
			Set(rest[i], Rot(pr) * r, Rot(pr) * off[i] + Org(pr));
			Set(idle[i], Rot(pi) * a, Rot(pi) * V(w) + Org(pi));
		}
	}
	for (int i = n - 1; i >= 0; i--)
		if (parent[i] >= 0 && depth[parent[i]] < depth[i] + 1)
			depth[parent[i]] = depth[i] + 1;
	EachModel(f, [&](int o) {
		const int nv = f.I(o + 80), vi = f.I(o + 84);
		for (int k = 0; k < nv; k++)
			if (f.p[vi + k] < n)
				verts[f.p[vi + k]]++;
	});
	return true;
}

// ---- the view model's left arm --------------------------------------------------------------------------------------------

struct ViewArm
{
	bool ok;
	int n, hand, fore, thumb[3];
	int fingers, finger[6][3];
	unsigned char sub[kMaxBones]; // the forearm and every bone under it
	Mat handFrame;                // the hand's frame in the hand bone's space
	Mat loc[kMaxBones];           // the same of the forearm and the fingers' bones
	Mat thumbRest[3];             // the thumb's bones from the hand bone, at rest
	Vec off[kMaxBones];

	void Read(const File& f);
	// The model's own bones (its space) in place, at p. True with glow the place over the wrist when the arm shows.
	bool Apply(const ViewPose& pose, float p, Bone* b, Vec& glow) const;
};

inline void ViewArm::Read(const File& f)
{
	ok = false;
	Skeleton s;
	if (!s.Read(f))
		return;
	n = s.n;

	// the hands, and the left of them
	int hands = 0;
	float best = 0.0f;
	for (int i = 0; i < n; i++)
	{
		int chains = 0;
		for (int k = i + 1; k < n; k++)
			if (s.parent[k] == i)
				chains += s.ChainOf3(k);
		if (chains < 4 || s.parent[i] < 0)
			continue;
		const float y = s.idle[s.parent[i]][1][3];
		if (hands++ == 0 || y > best)
		{
			best = y;
			hand = i;
		}
	}
	if (hands < 2)
		return;
	fore = s.parent[hand];
	s.Mark(fore, sub);
	memcpy(off, s.off, sizeof(off));

	int chain[6], count = 0, th = -1;
	for (int k = hand + 1; k < n && count < 6; k++)
		if (s.parent[k] == hand && s.ChainOf3(k))
		{
			if (th < 0 || Len(off[k]) < Len(off[chain[th]]))
				th = count;
			chain[count++] = k;
		}
	fingers = 0;
	const int first = chain[th];
	for (int i = 0; i < count; i++)
		if (i != th)
		{
			int at = fingers++; // in order of how far from the thumb each starts
			for (; at > 0 && Len(off[finger[at - 1][0]] - off[first]) > Len(off[chain[i]] - off[first]); at--)
				finger[at][0] = finger[at - 1][0];
			finger[at][0] = chain[i];
		}
	thumb[0] = first;
	thumb[1] = s.Child(thumb[0], 0);
	thumb[2] = s.Child(thumb[1], 0);
	Vec d = V(0, 0, 0);
	int skin = s.verts[fore] + s.verts[hand];
	for (int i = 0; i < fingers; i++)
	{
		finger[i][1] = s.Child(finger[i][0], 0);
		finger[i][2] = s.Child(finger[i][1], 0);
		d = d + off[finger[i][0]];
		skin += s.verts[finger[i][0]] + s.verts[finger[i][1]] + s.verts[finger[i][2]];
	}
	if (skin == 0)
		return;
	handFrame = Frame(d, off[finger[fingers - 1][0]] - off[finger[0][0]]);
	const Vec sideW = Rot(s.rest[hand]) * Col(handFrame, 1);
	loc[fore] = Frame(off[hand], T(Rot(s.rest[fore])) * sideW);
	for (int i = 0; i < fingers; i++)
		for (int j = 0; j < 3; j++)
		{
			const int x = finger[i][j];
			loc[x] = Frame(j < 2 ? off[finger[i][j + 1]] : Col(loc[finger[i][1]], 0), T(Rot(s.rest[x])) * sideW);
		}
	for (int j = 0; j < 3; j++)
		thumbRest[j] = T(Rot(s.rest[hand])) * Rot(s.rest[thumb[j]]);
	ok = true;
}

inline bool ViewArm::Apply(const ViewPose& pose, float p, Bone* b, Vec& glow) const
{
	if (!ok || p <= 0.0f)
		return false;
	const float g = Ease(p / kAside);
	const Mat aside = Turn(V(0, 0, 1), pose.asideYaw * kDeg * g) * Turn(V(0, 1, 0), pose.asidePitch * kDeg * g);
	const Vec move = V(pose.asideMove) * g;
	for (int i = 0; i < n; i++)
		if (sub[i] == 0)
			Set(b[i], aside * Rot(b[i]), aside * Org(b[i]) + move);

	if (p < kSwap)
	{
		const Vec k = (V(pose.side) - Org(b[hand])) * Ease(p / kSwap);
		for (int i = 0; i < n; i++)
			if (sub[i] != 0)
				Set(b[i], Rot(b[i]), Org(b[i]) + k);
		return false;
	}

	const float up = Ease((p - kSwap) / (1.0f - kSwap));
	const Vec wrist = V(pose.rise) + (V(pose.wrist) - V(pose.rise)) * up;
	const Vec d = Unit(V(pose.along));
	const Vec back = Unit(V(pose.back) - d * Dot(V(pose.back), d));
	const Vec side = Cross(back, d);
	const Mat arm = Cols(d, side, back);
	const Mat palm = Turn(side, pose.bend * kDeg) * arm;
	const Mat zero = {{{0, 0, 0}, {0, 0, 0}, {0, 0, 0}}};

	for (int i = 0; i < n; i++)
		if (sub[i] != 0)
			Set(b[i], zero, wrist);
	const Mat rf = arm * T(loc[fore]), rh = palm * T(handFrame);
	Set(b[fore], rf, wrist - rf * off[hand]);
	Set(b[hand], rh, wrist);
	for (int i = 0; i < fingers; i++)
	{
		float a = 0.0f;
		for (int j = 0; j < 3; j++)
		{
			const int x = finger[i][j], from = j > 0 ? finger[i][j - 1] : hand;
			a += pose.curl[j];
			Set(b[x], Turn(side, a * kDeg) * palm * T(loc[x]), Rot(b[from]) * off[x] + Org(b[from]));
		}
	}
	for (int j = 0; j < 3; j++)
	{
		const int x = thumb[j], from = j > 0 ? thumb[j - 1] : hand;
		const Mat r = rh * thumbRest[j];
		Set(b[x], Arc(r * off[thumb[j < 2 ? j + 1 : 2]], palm * V(pose.thumb[j])) * r, Rot(b[from]) * off[x] + Org(b[from]));
	}
	glow = wrist - d + back * 1.35f;
	return true;
}

// ---- a player model's left arm ----------------------------------------------------------------------------------------------

struct PlayerArm
{
	bool ok;
	int n, neck, head, upper, fore, hand;
	unsigned char subUpper[kMaxBones], subHand[kMaxBones], subHead[kMaxBones];
	unsigned char subFore[kMaxBones]; // the forearm and every bone under it (the shove's arm that holds a weapon, h9_shovepose_calc.h)
	Vec along, back, side; // the hand at rest, in the hand bone's space: to the fingertips, its back, to the little finger
	float handLen;
	Mat foreLoc;           // the forearm's frame (to the wrist, its back) in its own space
	Mat handInFore;        // the hand from the forearm at rest, and the axis it bends to the palm about
	Vec bendAxis;
	bool soft;             // no finger bones: closed by its vertices
	int fingers, fingerLen[6], finger[6][4], thumb, thumbLen, thumbBone[4];
	Mat restFromHand[kMaxBones]; // the fingers' bones
	Vec off[kMaxBones];

	struct Point // a vertex or a normal of a soft hand: where it is in the file, what it is, how far along the hand
	{
		int at;
		bool normal;
		Vec v;
		float x;
	};
	std::vector<Point> points;

	// right: the right arm; anyClavicle: a long first bone is a clavicle too when the fourth is the hand (some English rigs' Bip01 R
	// Clavicle). Both for the held flashlight's arms (h9_flashlightpose_calc.h)
	void Read(const File& f, bool right = false, bool anyClavicle = false);
	// The bones in the world, mixed by q (0 the pose they are in, 1 the animation's). True with glow the place over the wrist.
	bool Apply(const PlayerPose& pose, float q, float yawDegrees, Bone* b, Vec& glow) const;
	// The soft hand's vertices and normals rolled up in the file in memory, and put back. Begin is false, with nothing
	// changed, when the file no longer holds what was read from it.
	bool FistBegin(unsigned char* file, const PlayerPose& pose, float q) const;
	void FistEnd(unsigned char* file) const;
};

const float kKnuckle = 0.36f; // a soft hand's fingers: from this part of its length
const float kTip = 0.97f;     // to this one

inline void PlayerArm::Read(const File& f, bool right, bool anyClavicle)
{
	ok = false;
	points.clear();
	Skeleton s;
	if (!s.Read(f))
		return;
	n = s.n;
	memcpy(off, s.off, sizeof(off));

	neck = -1;
	for (int i = 0; i < n; i++)
	{
		int limbs = 0;
		for (int k = i + 1; k < n; k++)
			limbs += (s.parent[k] == i && s.depth[k] >= 3) ? 1 : 0;
		if (s.kids[i] >= 3 && limbs >= 2 && (neck < 0 || s.rest[i][2][3] > s.rest[neck][2][3]))
			neck = i;
	}
	if (neck < 0)
		return;

	// the two limbs furthest apart, each from its upper arm down
	int limb[8], limbs = 0, a0 = -1, a1 = -1;
	for (int k = neck + 1; k < n && limbs < 8; k++)
		if (s.parent[k] == neck && s.depth[k] >= 3)
			limb[limbs++] = k;
	float far_ = 0.0f;
	for (int i = 0; i < limbs; i++)
		for (int j = i + 1; j < limbs; j++)
		{
			const float d = Len(Org(s.rest[s.Deepest(limb[i])]) - Org(s.rest[s.Deepest(limb[j])]));
			if (d > far_)
			{
				far_ = d;
				a0 = i;
				a1 = j;
			}
		}
	if (a0 < 0 || far_ < 1.0f)
		return;
	float best = 0.0f;
	for (int a = 0; a < 2; a++)
	{
		int c[4], len = 0;
		for (int b = limb[a == 0 ? a0 : a1]; b >= 0 && len < 4; b = s.Deepest(b))
			c[len++] = b;
		const bool clavicle = len >= 4 && Len(Org(s.rest[c[0]]) - Org(s.rest[c[1]])) < 0.6f * Len(Org(s.rest[c[1]]) - Org(s.rest[c[2]]))
			|| (anyClavicle && len >= 4 && s.kids[c[3]] >= 2); // (or the fourth bone is the hand, with its fingers: a long clavicle)
		const int at = clavicle ? 1 : 0;
		const float left = (right ? -1.0f : 1.0f) * (s.idle[c[at]][1][3] - s.idle[neck][1][3]);
		if (a == 0 || left > best)
		{
			best = left;
			upper = c[at];
			fore = c[at + 1];
			hand = c[at + 2];
		}
	}
	head = -1;
	for (int k = neck + 1; k < n; k++)
		if (s.parent[k] == neck && k != limb[a0] && k != limb[a1] && (head < 0 || s.rest[k][2][3] > s.rest[head][2][3]))
			head = k;
	s.Mark(upper, subUpper);
	s.Mark(fore, subFore);
	s.Mark(hand, subHand);
	memset(subHead, 0, sizeof(subHead));
	if (head >= 0)
		s.Mark(head, subHead);

	// the hand's vertices at rest, from the wrist
	const Vec W = Org(s.rest[hand]), E = Org(s.rest[fore]);
	const float foreLen = Len(W - E);
	if (foreLen < 0.5f || foreLen > 40.0f || Len(E - Org(s.rest[upper])) < 0.5f)
		return;
	const Vec d0 = Unit(W - E);
	std::vector<Vec> skin;
	EachModel(f, [&](int o) {
		const int nv = f.I(o + 80), vi = f.I(o + 84), va = f.I(o + 88);
		for (int k = 0; k < nv; k++)
		{
			const int b = f.p[vi + k];
			if (b >= n || subHand[b] == 0)
				continue;
			const Vec v = Rot(s.rest[b]) * f.V3(va + k * 12) + Org(s.rest[b]) - W;
			if (Dot(v, d0) > 0.5f)
				skin.push_back(v);
		}
	});
	if (skin.empty())
		return;
	Vec mean = V(0, 0, 0);
	float reach = 0.0f;
	for (size_t i = 0; i < skin.size(); i++)
	{
		mean = mean + skin[i];
		reach = fmaxf(reach, Dot(skin[i], d0));
	}
	if (reach > 1.3f * foreLen)
		return;

	// the fingers: the chains under the hand
	fingers = 0;
	thumb = -1;
	int chain[7], chains = 0;
	const Mat rh = Rot(s.rest[hand]);
	for (int k = hand + 1; k < n && chains < 7; k++)
		if (s.parent[k] == hand && s.kids[k] > 0)
		{
			if (thumb < 0 || Dot(rh * off[k], d0) < Dot(rh * off[chain[thumb]], d0))
				thumb = chains;
			chain[chains++] = k;
		}
	Vec d = d0, n0;
	soft = chains < 2;
	if (!soft)
	{
		Vec from = V(0, 0, 0);
		for (int i = 0; i < chains; i++)
		{
			int* list = i == thumb ? thumbBone : finger[fingers];
			int len = 0;
			for (int b = chain[i]; b >= 0 && len < 4; b = s.Deepest(b))
			{
				list[len++] = b;
				restFromHand[b] = T(rh) * Rot(s.rest[b]);
			}
			if (i == thumb)
				thumbLen = len;
			else
			{
				from = from + Org(s.rest[chain[i]]);
				fingerLen[fingers++] = len;
			}
		}
		n0 = Unit(Cross(d0, from * (1.0f / fingers) - Org(s.rest[chain[thumb]]))) * (right ? -1.0f : 1.0f); // a right hand is the mirror
	}
	else
	{
		if (skin.size() < 8)
			return;
		// its thin direction, the way that faces outward and forward at rest
		mean = Unit(mean);
		if (Dot(mean, d0) > 0.7f)
			d = mean;
		const Mat fr = Frame(d, fabsf(d.x) < 0.9f ? V(1, 0, 0) : V(0, 1, 0));
		const Vec e1 = Col(fr, 1), e2 = Col(fr, 2);
		float mx = 0, my = 0, xx = 0, yy = 0, xy = 0;
		for (size_t i = 0; i < skin.size(); i++)
		{
			mx += Dot(skin[i], e1);
			my += Dot(skin[i], e2);
		}
		mx /= skin.size();
		my /= skin.size();
		for (size_t i = 0; i < skin.size(); i++)
		{
			const float x = Dot(skin[i], e1) - mx, y = Dot(skin[i], e2) - my;
			xx += x * x;
			yy += y * y;
			xy += x * y;
		}
		const float wide = 0.5f * atan2f(2.0f * xy, xx - yy);
		n0 = e1 * -sinf(wide) + e2 * cosf(wide);
		Vec out = Org(s.rest[upper]) - Org(s.rest[neck]);
		out.z = 0.0f;
		out = Unit(out);
		if (Dot(n0, out + (right ? Cross(V(0, 0, 1), out) : Cross(out, V(0, 0, 1)))) < 0.0f)
			n0 = n0 * -1.0f;
	}
	handLen = 0.0f;
	for (size_t i = 0; i < skin.size(); i++)
		handLen = fmaxf(handLen, Dot(skin[i], d));
	along = T(rh) * d;
	back = T(rh) * n0;
	side = Cross(back, along);

	const Mat rf = Rot(s.rest[fore]);
	foreLoc = Frame(off[hand], T(rf) * n0);
	handInFore = T(rf) * rh;
	bendAxis = T(rh) * Cross(n0, d0);

	if (soft)
		EachModel(f, [&](int o) {
			const int nv = f.I(o + 80), vi = f.I(o + 84), va = f.I(o + 88), nn = f.I(o + 92), ni = f.I(o + 96), na = f.I(o + 100);
			for (int k = 0; k < nv; k++)
				if (f.p[vi + k] == hand)
				{
					Point pt = {va + k * 12, false, f.V3(va + k * 12), 0.0f};
					pt.x = Dot(pt.v, along);
					if (pt.x > handLen * kKnuckle)
						points.push_back(pt);
				}
			// a normal turns with the vertex it is used with
			std::vector<int> of(nn, -1);
			const int meshes = f.I(o + 72), mesh = f.I(o + 76);
			if (meshes < 0 || meshes > 1024 || !f.Has(mesh, meshes * 20))
				return;
			for (int k = 0; k < meshes; k++)
				for (int t = f.I(mesh + k * 20 + 4); f.Has(t, 2);)
				{
					short c;
					memcpy(&c, f.p + t, 2);
					t += 2;
					const int count = c < 0 ? -c : c;
					if (count == 0 || !f.Has(t, count * 8))
						break;
					for (int v = 0; v < count; v++, t += 8)
					{
						short at[2];
						memcpy(at, f.p + t, 4);
						if (at[0] >= 0 && at[0] < nv && at[1] >= 0 && at[1] < nn)
							of[at[1]] = at[0];
					}
				}
			for (int k = 0; k < nn; k++)
				if (f.p[ni + k] == hand && of[k] >= 0 && f.p[vi + of[k]] == hand)
				{
					Point pt = {na + k * 12, true, f.V3(na + k * 12), Dot(f.V3(va + of[k] * 12), along)};
					if (pt.x > handLen * kKnuckle)
						points.push_back(pt);
				}
		});
	ok = true;
}

inline bool PlayerArm::Apply(const PlayerPose& pose, float q, float yawDegrees, Bone* b, Vec& glow) const
{
	if (!ok || q <= 0.0f)
		return false;
	const float yaw = yawDegrees * kDeg;
	const Vec fwd = V(cosf(yaw), sinf(yaw), 0), left = V(-sinf(yaw), cosf(yaw), 0), up = V(0, 0, 1);
	const Mat body = Cols(fwd, left, up);
	const Vec S = Org(b[upper]), E = Org(b[fore]), H = Org(b[hand]);
	const float l1 = Len(E - S), l2 = Len(H - E), arm = l1 + l2;
	if (l1 < 0.1f || l2 < 0.1f)
		return false;

	// the wrist, and the elbow that lets it be there
	const Vec want = S + body * (V(pose.wrist) * arm);
	Vec d = H + (want - H) * q - S;
	float reach = Len(d);
	const float shortest = fabsf(l1 - l2) * 1.02f + 0.01f;
	reach = reach < shortest ? shortest : (reach > arm * 0.995f ? arm * 0.995f : reach);
	d = Unit(d);
	const Vec G = S + d * reach;
	const Vec pole = Unit(body * V(pose.elbow)), hs = Unit(H - S);
	Vec was = (E - S) - hs * Dot(E - S, hs);
	was = Len(was) > 0.2f ? Unit(was) : pole;
	Vec to = was * (1.0f - q) + pole * q;
	to = Unit(to - d * Dot(to, d));
	const float at = (reach * reach + l1 * l1 - l2 * l2) / (2.0f * reach);
	const Vec E2 = S + d * at + to * sqrtf(fmaxf(l1 * l1 - at * at, 0.0f));

	const Mat foreWas = Rot(b[fore]), handWas = Rot(b[hand]);
	const Mat turn = Arc(E - S, E2 - S);
	for (int i = 0; i < n; i++)
		if (subUpper[i] != 0)
			Set(b[i], turn * Rot(b[i]), S + turn * (Org(b[i]) - S));

	// the forearm: to the wrist, its back to the face; the hand from it
	const Vec face = head >= 0 ? Org(b[head]) + fwd * 3.0f + up * 3.0f : S + up * 6.0f;
	const Vec df = G - E2;
	const Mat rf = Mix(Arc(Org(b[hand]) - Org(b[fore]), df) * Rot(b[fore]), Frame(df, face - G) * T(foreLoc), q);
	// what else hangs on the forearm (a twist bone, a helper) goes with it, so no part of the mesh is left behind
	const Mat foreTurn = rf * T(Rot(b[fore]));
	for (int i = 0; i < n; i++)
		if (subFore[i] != 0 && subHand[i] == 0 && i != fore)
			Set(b[i], foreTurn * Rot(b[i]), E2 + foreTurn * (Org(b[i]) - E2));
	Set(b[fore], rf, E2);
	const Mat rh = rf * Mix(T(foreWas) * handWas, handInFore * Turn(bendAxis, pose.bend * kDeg), q);
	const Mat m = rh * T(handWas);
	const Mat undo = m * T(turn);
	const Vec handAt = Org(b[hand]);
	for (int i = 0; i < n; i++)
		if (subHand[i] != 0)
			Set(b[i], undo * Rot(b[i]), G + undo * (Org(b[i]) - handAt));

	if (!soft)
	{
		const Mat palm = rh * Cols(along, side, back);
		const Vec axis = Col(palm, 1);
		// each finger bone stays as far from its parent as the model's own pose has it (an animation may move it off its rest place),
		// and is mixed in its parent's frame, joint by joint: a closed fist's tips are turned more than half round from an open
		// hand's, so mixed in the world they would go the short way, backwards, and turn over on the way
		Vec at[kMaxBones];
		Mat lc[kMaxBones];
		for (int i = 0; i < fingers; i++)
			for (int j = 0; j < fingerLen[i]; j++)
			{
				const int x = finger[i][j], from = j > 0 ? finger[i][j - 1] : hand;
				at[x] = T(Rot(b[from])) * (Org(b[x]) - Org(b[from]));
				lc[x] = T(Rot(b[from])) * Rot(b[x]);
			}
		for (int j = 0; j < thumbLen && j < 3; j++)
		{
			const int x = thumbBone[j], from = j > 0 ? thumbBone[j - 1] : hand;
			at[x] = T(Rot(b[from])) * (Org(b[x]) - Org(b[from]));
			lc[x] = T(Rot(b[from])) * Rot(b[x]);
		}
		for (int i = 0; i < fingers; i++)
		{
			float a = 0.0f;
			Mat parent = rh;
			for (int j = 0; j < fingerLen[i]; j++)
			{
				const int x = finger[i][j], from = j > 0 ? finger[i][j - 1] : hand;
				a += pose.curl[j < 2 ? j : 2];
				const Vec o = Rot(b[from]) * at[x] + Org(b[from]);
				const Mat want = Turn(axis, a * kDeg) * rh * restFromHand[x];
				Set(b[x], Rot(b[from]) * Mix(lc[x], T(parent) * want, q), o);
				parent = want;
			}
		}
		Mat parent = rh;
		for (int j = 0; j < thumbLen && j < 3; j++)
		{
			const int x = thumbBone[j], from = j > 0 ? thumbBone[j - 1] : hand;
			const Mat r = rh * restFromHand[x];
			const Vec o = Rot(b[from]) * at[x] + Org(b[from]);
			const Mat want = Arc(r * off[thumbBone[j + 1 < thumbLen ? j + 1 : j]], palm * V(pose.thumb[j])) * r;
			Set(b[x], Rot(b[from]) * Mix(lc[x], T(parent) * want, q), o);
			parent = want;
		}
	}

	if (head >= 0 && (pose.nod != 0.0f || pose.look != 0.0f))
	{
		const Mat r = Turn(up, pose.look * kDeg * q) * Turn(left, pose.nod * kDeg * q);
		const Vec c = Org(b[head]);
		for (int i = 0; i < n; i++)
			if (subHead[i] != 0)
				Set(b[i], r * Rot(b[i]), c + r * (Org(b[i]) - c));
	}
	const Vec u = Unit(df);
	glow = G - u * (0.12f * l2) + Unit((face - G) - u * Dot(face - G, u)) * (0.16f * l2);
	return true;
}

inline bool PlayerArm::FistBegin(unsigned char* file, const PlayerPose& pose, float q) const
{
	const float roll = pose.fist * kDeg * q;
	if (!ok || !soft || points.empty() || roll < 1e-3f)
		return false;
	for (size_t i = 0; i < points.size(); i++)
		if (memcmp(file + points[i].at, &points[i].v, 12) != 0)
			return false;
	const float from = handLen * kKnuckle, len = handLen * (kTip - kKnuckle), r = len / roll;
	for (size_t i = 0; i < points.size(); i++)
	{
		const Point& pt = points[i];
		const float t = fminf((pt.x - from) / len, 1.0f), a = roll * t, s = sinf(a), c = cosf(a);
		Vec v;
		if (pt.normal)
			v = Turn(side, a) * pt.v;
		else
		{
			const float over = pt.x - from - len * t;                      // past the tip it goes on straight
			const float z = fmaxf(Dot(pt.v, back), -0.8f * r);             // the palm's side does not cross the middle of the roll
			v = along * (from + r * s + over * c + z * s) + side * Dot(pt.v, side) + back * (-r * (1.0f - c) - over * s + z * c);
		}
		memcpy(file + pt.at, &v, 12);
	}
	return true;
}

inline void PlayerArm::FistEnd(unsigned char* file) const
{
	for (size_t i = 0; i < points.size(); i++)
		memcpy(file + points[i].at, &points[i].v, 12);
}
} // namespace h9ca
