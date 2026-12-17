// H9 gore: a studio model's head, arms and legs found by the shape of its skeleton, and the cut through it, without the engine.
// The server asks it which part a hit landed on (h9_gore.cpp), the client draws the limbs and the bodies with it
// (cl_dll/h9_gore*.cpp), and cl_dll/tests/gore_test.cpp runs it on the model files as they are on disk.
//
// No rule reads a bone's name (they differ between models: "Bip01 L Hand", "Bip01 SX Mano", "Bone02"); they are h9_body's and
// h9_handsgen's:
//   a limb      three bones or more down, the two longest bones in a row together a sixth of the model's height (a finger is not).
//   the neck    the bone with two or more limbs among its children that stands highest in the rest pose, in the upper half of the
//               model's height. The two limbs most alike in length are the arms, the other child that reaches highest is the head.
//               More than three limbs on one bone are a spider's legs, not arms.
//   an arm      the bones down the child with the deepest subtree: the two longest bones in a row are the upper arm and the forearm.
//   the pelvis  the nearest bone above the neck, or beside the spine, with two limbs that hang down and do not carry the neck: the two longest alike are the
//               legs (a coat's tails hang there too), and the two longest bones in a row down a leg are the thigh and the calf.
//               A creature with no such pelvis whose "arms" stand on the ground has two legs and no arms, and its "head" is its trunk.
//   the rest pose is the first sequence's first frame in a model whose bones keep all of it in the sequences.
//   left        the larger y in the first sequence's first frame (a model animates facing x, y its left); the rest pose of a model is
//               turned from it and cannot tell.
// A model with no such neck (a spider, a bat, a turret) has no parts; one with arms and no legs has what it has.
//
// A cut is at a joint: the bone it takes off and everything under it is the limb. The triangles that hang on both sides of it are
// the seam; their vertices on one side are that side's rim, and the wound is a lid over the rim (BuildLid).
#pragma once

#include <math.h>
#include <string.h>

namespace h9gore
{
const int MAXBONES = 128;

// The ragdolls' blacklist: every creature whose skeleton the ragdoll can be built on lies as a ragdoll when it dies, but those whose
// model is on this list (the owner, 12-11). The list is the game folder's ragdoll_blacklist.txt, a model's file name a line (without
// its folder or ".mdl"; any case), what follows ';' a comment. The server reads it at every map start (h9_gore.cpp, H9Gore_MapStart),
// every game at every map it joins (h9_ragdoll.cpp, H9Ragdoll_VidInit), so both take shots on a body as the body is drawn. Without the
// file the names in BLACKLIST_BUILT_IN hold
const int BLACKLIST_MOST = 256;
static const char* const BLACKLIST_BUILT_IN[] = {"boss_mech", "boss_tubequeen", "cyclopus", "insanecancer", "garg", "firereaver", "firereaver2",
	"k_childre", "k_childre_black", "skeleton"};

struct Blacklist
{
	char name[BLACKLIST_MOST][32];
	int n;
	bool set;
};

inline Blacklist& TheBlacklist()
{
	static Blacklist s_list;
	return s_list;
}

// a model's file name, lower case, without folder and extension
inline void ModelName(const char* path, char* name, int size)
{
	const char* base = path;
	for (const char* p = path; *p != 0; p++)
		if (*p == '/' || *p == '\\')
			base = p + 1;
	int n = 0;
	for (; base[n] != 0 && base[n] != '.' && n < size - 1; n++)
		name[n] = (char)(base[n] >= 'A' && base[n] <= 'Z' ? base[n] + 32 : base[n]);
	name[n] = 0;
}

// The list from the file's text (nullptr: no file, the names built in)
inline void SetBlacklist(const char* text, int length)
{
	Blacklist& l = TheBlacklist();
	l.n = 0;
	l.set = true;
	if (text == nullptr)
	{
		for (const char* x : BLACKLIST_BUILT_IN)
			ModelName(x, l.name[l.n++], 32);
		return;
	}
	for (int i = 0; i < length && l.n < BLACKLIST_MOST;)
	{
		int end = i;
		while (end < length && text[end] != '\n' && text[end] != '\r')
			end++;
		int a = i, b = end;
		for (int k = i; k < end; k++)
			if (text[k] == ';')
			{
				b = k;
				break;
			}
		while (a < b && (text[a] == ' ' || text[a] == '\t'))
			a++;
		while (b > a && (text[b - 1] == ' ' || text[b - 1] == '\t'))
			b--;
		if (b > a && b - a < 64)
		{
			char line[64];
			memcpy(line, text + a, b - a);
			line[b - a] = 0;
			ModelName(line, l.name[l.n], 32);
			if (l.name[l.n][0] != 0)
				l.n++;
		}
		i = end + 1;
	}
}

// Whether a creature of this model lies as a ragdoll no matter its skeleton. path: the model's path, as the engine has it
inline bool NoRagdoll(const char* path)
{
	if (path == nullptr)
		return true;
	if (!TheBlacklist().set)
		SetBlacklist(nullptr, 0);
	char name[32];
	ModelName(path, name, sizeof(name));
	const Blacklist& l = TheBlacklist();
	for (int i = 0; i < l.n; i++)
		if (strcmp(name, l.name[i]) == 0)
			return true;
	return false;
}

enum Part
{
	PART_HEAD = 0,
	PART_ARML,
	PART_ARMR,
	PART_LEGL,
	PART_LEGR,
	PART_N
};

// where a part comes off: 1 the far joint (the elbow, the knee), 2 the near one (the shoulder, the hip).
// A head comes off at the neck only; its level says how.
enum Level
{
	LEVEL_NONE = 0,
	LEVEL_FAR = 1,
	LEVEL_NEAR = 2,
	HEAD_BURST = 1, // a head's two: burst into pieces, or cut off whole
	HEAD_CUT = 2
};

struct V3
{
	float x, y, z;
};
inline V3 Vec(float x, float y, float z)
{
	V3 v = {x, y, z};
	return v;
}
inline V3 Add(V3 a, V3 b) { return Vec(a.x + b.x, a.y + b.y, a.z + b.z); }
inline V3 Sub(V3 a, V3 b) { return Vec(a.x - b.x, a.y - b.y, a.z - b.z); }
inline V3 Mul(V3 a, float s) { return Vec(a.x * s, a.y * s, a.z * s); }
inline float Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 Cross(V3 a, V3 b) { return Vec(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
inline float Len(V3 a) { return sqrtf(Dot(a, a)); }
inline V3 Unit(V3 a)
{
	const float n = Len(a);
	return n > 1e-6f ? Mul(a, 1.0f / n) : Vec(0, 0, 1);
}

struct Mat
{
	float m[3][4];
};
inline V3 Col(const Mat& a, int c) { return Vec(a.m[0][c], a.m[1][c], a.m[2][c]); }
inline V3 Apply(const Mat& a, V3 v)
{
	return Vec(a.m[0][0] * v.x + a.m[0][1] * v.y + a.m[0][2] * v.z + a.m[0][3], a.m[1][0] * v.x + a.m[1][1] * v.y + a.m[1][2] * v.z + a.m[1][3],
		a.m[2][0] * v.x + a.m[2][1] * v.y + a.m[2][2] * v.z + a.m[2][3]);
}
inline V3 Turn(const Mat& a, V3 v)
{
	return Vec(a.m[0][0] * v.x + a.m[0][1] * v.y + a.m[0][2] * v.z, a.m[1][0] * v.x + a.m[1][1] * v.y + a.m[1][2] * v.z,
		a.m[2][0] * v.x + a.m[2][1] * v.y + a.m[2][2] * v.z);
}
inline Mat Concat(const Mat& a, const Mat& b)
{
	Mat o;
	for (int r = 0; r < 3; r++)
	{
		for (int c = 0; c < 4; c++)
			o.m[r][c] = a.m[r][0] * b.m[0][c] + a.m[r][1] * b.m[1][c] + a.m[r][2] * b.m[2][c];
		o.m[r][3] += a.m[r][3];
	}
	return o;
}
// of a turn and a move (no scale)
inline Mat Inverse(const Mat& a)
{
	Mat o;
	for (int r = 0; r < 3; r++)
		for (int c = 0; c < 3; c++)
			o.m[r][c] = a.m[c][r];
	const V3 t = Col(a, 3);
	for (int r = 0; r < 3; r++)
		o.m[r][3] = -(o.m[r][0] * t.x + o.m[r][1] * t.y + o.m[r][2] * t.z);
	return o;
}
// the turn by angle (radians) about a unit axis through the point at
inline Mat About(V3 axis, float angle, V3 at)
{
	const float c = cosf(angle), s = sinf(angle), t = 1.0f - c;
	const V3 a = axis;
	Mat o = {{{t * a.x * a.x + c, t * a.x * a.y - s * a.z, t * a.x * a.z + s * a.y, 0}, {t * a.x * a.y + s * a.z, t * a.y * a.y + c, t * a.y * a.z - s * a.x, 0},
		{t * a.x * a.z - s * a.y, t * a.y * a.z + s * a.x, t * a.z * a.z + c, 0}}};
	const V3 p = Turn(o, at);
	o.m[0][3] = at.x - p.x;
	o.m[1][3] = at.y - p.y;
	o.m[2][3] = at.z - p.z;
	return o;
}
inline V3 AnyAcross(V3 axis)
{
	return Unit(Cross(axis, fabsf(axis.z) < 0.8f ? Vec(0, 0, 1) : Vec(1, 0, 0)));
}

// A model's bytes as the file and the engine have them, read with the bounds checked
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

// the sizes and places of studio.h's structures (IDST version 10)
enum
{
	HDR_SIZE = 244, HDR_LENGTH = 72, HDR_NUMBONES = 140, HDR_BONES = 144, HDR_NUMHITBOXES = 156, HDR_HITBOXES = 160, HDR_NUMSEQ = 164, HDR_SEQS = 168,
	HDR_NUMBODYPARTS = 204, HDR_BODYPARTS = 208,
	BONE_SIZE = 112, BONE_PARENT = 32, BONE_VALUE = 64, BONE_SCALE = 88,
	HITBOX_SIZE = 32, SEQ_SIZE = 176, SEQ_FPS = 32, SEQ_FLAGS = 36, SEQ_NUMFRAMES = 56, SEQ_MOTIONTYPE = 68, SEQ_MOTIONBONE = 72, SEQ_ANIMINDEX = 124, SEQ_SEQGROUP = 156,
	BODYPART_SIZE = 76, BODYPART_NUMMODELS = 64, BODYPART_BASE = 68, BODYPART_MODELS = 72,
	MODEL_SIZE = 112, MODEL_NUMMESH = 72, MODEL_MESHES = 76, MODEL_NUMVERTS = 80, MODEL_VERTBONES = 84, MODEL_VERTS = 88, MESH_SIZE = 20, MESH_TRIS = 4
};

struct Skel
{
	int numbones;
	short parent[MAXBONES];
	Mat rest[MAXBONES];            // the rest pose, in the model's own space
	short cut[PART_N][3];          // the bone a part comes off with, by Level; -1 none
	unsigned char part[MAXBONES];  // the part a bone belongs to, plus one; 0 the trunk
	bool noFar[PART_N];            // the far joint is none to cut at (DropBare)
	float height;
	int neck, pelvis;
	bool Has(int p) const { return cut[p][LEVEL_NEAR] >= 0; }
	bool HasAny() const
	{
		for (int p = 0; p < PART_N; p++)
			if (Has(p))
				return true;
		return false;
	}
	// whether bone is the bone root or hangs under it
	bool Under(int bone, int root) const
	{
		while (bone > root)
			bone = parent[bone];
		return bone == root;
	}
};

inline Mat FromAngles(const float* pos, const float* ang)
{
	const float sy = sinf(ang[2] * 0.5f), cy = cosf(ang[2] * 0.5f), sp = sinf(ang[1] * 0.5f), cp = cosf(ang[1] * 0.5f), sr = sinf(ang[0] * 0.5f),
				cr = cosf(ang[0] * 0.5f);
	const float x = sr * cp * cy - cr * sp * sy, y = cr * sp * cy + sr * cp * sy, z = cr * cp * sy - sr * sp * cy, w = cr * cp * cy + sr * sp * sy;
	Mat o = {{{1 - 2 * y * y - 2 * z * z, 2 * x * y - 2 * w * z, 2 * x * z + 2 * w * y, pos[0]}, {2 * x * y + 2 * w * z, 1 - 2 * x * x - 2 * z * z, 2 * y * z - 2 * w * x, pos[1]},
		{2 * x * z - 2 * w * y, 2 * y * z + 2 * w * x, 1 - 2 * x * x - 2 * y * y, pos[2]}}};
	return o;
}

// every bone of the first sequence's first frame; false when the sequence lies in a file of its own
inline bool Stance(const Bytes& d, const Skel& s, Mat* out)
{
	if (d.I32(HDR_NUMSEQ) <= 0 || !d.Has(d.I32(HDR_SEQS), SEQ_SIZE))
		return false;
	const int seq = d.I32(HDR_SEQS);
	const int anim = d.I32(seq + SEQ_ANIMINDEX), bones = d.I32(HDR_BONES);
	if (d.I32(seq + SEQ_SEQGROUP) != 0 || !d.Has(anim, s.numbones * 12))
		return false;
	const int motion = d.I32(seq + SEQ_MOTIONBONE), type = d.I32(seq + SEQ_MOTIONTYPE);
	for (int i = 0; i < s.numbones; i++)
	{
		float v[6];
		for (int j = 0; j < 6; j++)
		{
			v[j] = d.F32(bones + i * BONE_SIZE + BONE_VALUE + j * 4);
			const int off = (unsigned short)d.I16(anim + i * 12 + j * 2);
			// the first run of the first frame: a count byte and the first value
			if (off != 0 && d.Has(anim + i * 12 + off, 4) && d.p[anim + i * 12 + off + 1] != 0)
				v[j] += d.I16(anim + i * 12 + off + 2) * d.F32(bones + i * BONE_SIZE + BONE_SCALE + j * 4);
			if (i == motion && j < 3 && (type & (1 << j)) != 0)
				v[j] = 0;
		}
		const Mat local = FromAngles(v, v + 3);
		out[i] = s.parent[i] >= 0 ? Concat(out[s.parent[i]], local) : local;
	}
	return true;
}

// The two longest bones in a row down from the bone top along the deepest child: their first bones, near and far
inline bool TwoLongest(const Skel& s, const int* depth, int top, int& nearBone, int& farBone, float* reach = nullptr)
{
	int path[MAXBONES], n = 0;
	for (int at = top; at >= 0 && n < MAXBONES;)
	{
		path[n++] = at;
		int next = -1;
		for (int k = at + 1; k < s.numbones; k++)
			if (s.parent[k] == at && (next < 0 || depth[k] > depth[next]))
				next = k;
		at = next;
	}
	if (n < 3)
		return false;
	int best = -1;
	float bestLen = 0, sum = 0;
	for (int i = 0; i + 2 < n; i++)
	{
		const float a = Len(Sub(Col(s.rest[path[i + 1]], 3), Col(s.rest[path[i]], 3))), b = Len(Sub(Col(s.rest[path[i + 2]], 3), Col(s.rest[path[i + 1]], 3)));
		// a limb has two long bones: the smaller of them counts twice
		const float score = a + b + (a < b ? a : b);
		if (score > bestLen)
		{
			bestLen = score;
			sum = a + b;
			best = i;
		}
	}
	if (best < 0 || bestLen < 1.0f)
		return false;
	if (reach != nullptr)
		*reach = sum;
	nearBone = path[best];
	farBone = path[best + 1];
	return true;
}

// false when the bytes are no model; a model with no parts is a Skel with every cut -1
inline bool BuildSkel(const unsigned char* data, int len, Skel& s)
{
	const Bytes d = {data, len};
	memset(&s, 0, sizeof(s));
	for (int p = 0; p < PART_N; p++)
		s.cut[p][0] = s.cut[p][1] = s.cut[p][2] = -1;
	s.neck = s.pelvis = -1;
	if (!d.Has(0, HDR_SIZE) || memcmp(data, "IDST", 4) != 0)
		return false;
	const int n = d.I32(HDR_NUMBONES), bones = d.I32(HDR_BONES);
	if (n <= 0 || n > MAXBONES || !d.Has(bones, n * BONE_SIZE))
		return false;
	s.numbones = n;
	int kids[MAXBONES], depth[MAXBONES];
	float lo = 1e9f, hi = -1e9f;
	for (int i = 0; i < n; i++)
	{
		const int p = d.I32(bones + i * BONE_SIZE + BONE_PARENT);
		s.parent[i] = (short)((p >= 0 && p < i) ? p : -1);
	}
	Mat stance[MAXBONES];
	const bool haveStance = Stance(d, s, stance);
	for (int i = 0; i < n; i++)
	{
		const int o = bones + i * BONE_SIZE;
		float v[6];
		for (int k = 0; k < 6; k++)
			v[k] = d.F32(o + BONE_VALUE + k * 4);
		const Mat local = FromAngles(v, v + 3);
		s.rest[i] = s.parent[i] >= 0 ? Concat(s.rest[s.parent[i]], local) : local;
		kids[i] = 0;
		depth[i] = 1;
		if (s.parent[i] >= 0)
			kids[s.parent[i]]++;
		lo = s.rest[i].m[2][3] < lo ? s.rest[i].m[2][3] : lo;
		hi = s.rest[i].m[2][3] > hi ? s.rest[i].m[2][3] : hi;
	}
	if (hi - lo <= 1.0f && haveStance)
	{
		lo = 1e9f, hi = -1e9f;
		for (int i = 0; i < n; i++)
		{
			s.rest[i] = stance[i];
			lo = s.rest[i].m[2][3] < lo ? s.rest[i].m[2][3] : lo;
			hi = s.rest[i].m[2][3] > hi ? s.rest[i].m[2][3] : hi;
		}
	}
	float top[MAXBONES], low[MAXBONES]; // how high and how low a bone's subtree reaches
	for (int i = 0; i < n; i++)
		top[i] = low[i] = s.rest[i].m[2][3];
	for (int i = n - 1; i >= 0; i--)
	{
		const int p = s.parent[i];
		if (p < 0)
			continue;
		depth[p] = depth[p] < depth[i] + 1 ? depth[i] + 1 : depth[p];
		top[p] = top[i] > top[p] ? top[i] : top[p];
		low[p] = low[i] < low[p] ? low[i] : low[p];
	}
	s.height = hi - lo;
	if (s.height <= 1.0f)
		return true;

	struct
	{
		bool is;
		int a, b;
		float reach;
	} limb[MAXBONES];
	for (int i = 0; i < n; i++)
	{
		limb[i].reach = 0;
		limb[i].is = depth[i] >= 3 && TwoLongest(s, depth, i, limb[i].a, limb[i].b, &limb[i].reach) && limb[i].reach > s.height / 6.0f;
	}
	int neck = -1;
	for (int i = 0; i < n; i++)
	{
		int limbs = 0;
		for (int k = i + 1; k < n; k++)
			if (s.parent[k] == i && limb[k].is)
				limbs++;
		if (limbs >= 2 && limbs <= 3 && (neck < 0 || s.rest[i].m[2][3] > s.rest[neck].m[2][3]))
			neck = i;
	}
	if (neck < 0 || s.rest[neck].m[2][3] - lo < 0.5f * s.height)
		return true;
	s.neck = neck;

	// the two limbs on a bone that are longest and most alike; of the legs only those that hang down and do not carry the neck
	int pair[2][2] = {{-1, -1}, {-1, -1}}; // the arms, the legs
	const auto twoAlike = [&](int at, bool legs, int* out) {
		float best = -1e9f;
		for (int i = at + 1; i < n; i++)
			for (int k = i + 1; k < n; k++)
			{
				if (s.parent[i] != at || s.parent[k] != at || !limb[i].is || !limb[k].is)
					continue;
				if (legs && (s.Under(neck, i) || s.Under(neck, k) || s.rest[at].m[2][3] - (low[i] > low[k] ? low[i] : low[k]) < 0.25f * s.height))
					continue;
				const float score = limb[i].reach + limb[k].reach - 4.0f * fabsf(limb[i].reach - limb[k].reach);
				if (score > best)
				{
					best = score;
					out[0] = i;
					out[1] = k;
				}
			}
		return out[0] >= 0;
	};
	twoAlike(neck, false, pair[0]);

	// the head: of the neck's other children the one that reaches highest
	int head = -1;
	for (int k = neck + 1; k < n; k++)
		if (s.parent[k] == neck && k != pair[0][0] && k != pair[0][1] && (head < 0 || top[k] > top[head]))
			head = k;
	if (head >= 0 && top[head] > s.rest[neck].m[2][3] - 0.05f * s.height)
		s.cut[PART_HEAD][LEVEL_NEAR] = (short)head;

	for (int hips = s.parent[neck]; hips >= 0 && pair[1][0] < 0; hips = s.parent[hips])
	{
		if (twoAlike(hips, true, pair[1]))
			s.pelvis = hips;
		for (int k = hips + 1; k < n && pair[1][0] < 0; k++) // the pelvis beside the spine, not under it
			if (s.parent[k] == hips && !s.Under(neck, k) && twoAlike(k, true, pair[1]))
				s.pelvis = k;
	}
	if (pair[1][0] < 0 && low[pair[0][0]] < lo + 0.1f * s.height && low[pair[0][1]] < lo + 0.1f * s.height)
	{
		pair[1][0] = pair[0][0];
		pair[1][1] = pair[0][1];
		pair[0][0] = -1;
		s.cut[PART_HEAD][LEVEL_NEAR] = -1;
		s.pelvis = neck;
	}

	for (int kind = 0; kind < 2; kind++)
	{
		if (pair[kind][0] < 0)
			continue;
		const Mat* w = haveStance ? stance : s.rest;
		bool firstLeft = w[limb[pair[kind][0]].a].m[1][3] >= w[limb[pair[kind][1]].a].m[1][3];
		// where the model's hit boxes name a side (4 the left arm, 5 the right, 6 and 7 the legs) it is theirs: the game's hits go by them
		const int boxes = d.I32(HDR_HITBOXES), nb = d.I32(HDR_NUMHITBOXES);
		int says = 0;
		for (int i = 0; i < nb && nb < 512 && d.Has(boxes, nb * HITBOX_SIZE); i++)
		{
			const int bone = d.I32(boxes + i * HITBOX_SIZE), side = d.I32(boxes + i * HITBOX_SIZE + 4) - (kind == 0 ? 4 : 6);
			for (int k = 0; k < 2 && bone >= 0 && bone < n && (side == 0 || side == 1); k++)
				if (s.Under(bone, limb[pair[kind][k]].a))
					says += side == k ? 1 : -1;
		}
		firstLeft = says != 0 ? says > 0 : firstLeft;
		for (int i = 0; i < 2; i++)
		{
			const int p = (kind == 0 ? PART_ARML : PART_LEGL) + ((i == 0) == firstLeft ? 0 : 1);
			s.cut[p][LEVEL_NEAR] = (short)limb[pair[kind][i]].a;
			s.cut[p][LEVEL_FAR] = (short)limb[pair[kind][i]].b;
		}
	}
	for (int i = 0; i < n; i++)
		for (int p = 0; p < PART_N; p++)
			if (s.cut[p][LEVEL_NEAR] >= 0 && s.Under(i, s.cut[p][LEVEL_NEAR]))
				s.part[i] = (unsigned char)(p + 1);
	return true;
}

// The bone a part comes off with: the far joint's, or the near one where there is no far one. -1 none
inline int CutBone(const Skel& s, int part, int level)
{
	if (level == LEVEL_NONE)
		return -1;
	const int b = s.cut[part][level];
	return b >= 0 && !(level == LEVEL_FAR && s.noFar[part]) ? b : s.cut[part][LEVEL_NEAR];
}

// ---- which parts are gone: the word that goes over the network ---------------------------------------------------------------------
//
// entity_state_t's iuser4, which delta.lst sends whole and the server leaves 0. The bits the clients of 1.70 and before read there:
// 1 2 4 8 (how far a thing is seen, entity.cpp), 0x130c30 and 0x400000 (a player's stunts: view.cpp, ts_attachments.cpp). None of
// them is used, and a word with any of them set is not gore's: it is a player's stunts (the local player's own, which come with his
// clientdata) or somebody else's. Four bits are a check of the rest, so a word of all ones is none either.
//   6..9    the check
//   12..13  the blood (Blood), and 18 its third bit
//   14      hurt badly: he drips
//   15      died bleeding: a pool under the body
//   19      the trunk has burst too: a pile. Only with every arm and leg off
//   21      the head burst (else it was cut)
//   23      the head is off
//   24..31  the left and right arm, the left and right leg: two bits each, a Level
enum Blood
{
	BLOOD_RED = 0,
	BLOOD_GREEN = 1,
	BLOOD_OIL = 2,    // a machine: sparks and oil
	BLOOD_NONE = 3,   // dry: chips and dust
	BLOOD_YELLOW = 4,
	BLOOD_N
};

const unsigned int WORD_READ_BEFORE = 1u | 2u | 4u | 8u | 0x130c30u | 0x400000u;
const unsigned int WORD_CHECK = 0x3c0u;
const unsigned int WORD_DATA = 0xffacf000u;

struct State
{
	unsigned char level[PART_N];
	unsigned char blood;
	bool drips;
	bool bled;
	bool pile;
	bool Whole() const { return (level[0] | level[1] | level[2] | level[3] | level[4]) == 0; }
};

inline unsigned int WordCheck(unsigned int data)
{
	unsigned int x = data & WORD_DATA, c = 5;
	for (; x != 0; x >>= 4)
		c ^= x & 15;
	return c << 6;
}

inline int PackState(const State& st)
{
	unsigned int w = ((unsigned int)(st.blood & 3) << 12) | ((unsigned int)(st.blood >> 2 & 1) << 18) | (st.drips ? 1u << 14 : 0) | (st.bled ? 1u << 15 : 0) | (st.level[PART_HEAD] != 0 ? 1u << 23 : 0) |
					 (st.level[PART_HEAD] == HEAD_BURST ? 1u << 21 : 0) | (st.pile ? 1u << 19 : 0);
	for (int p = PART_ARML; p < PART_N; p++)
		w |= (unsigned int)(st.level[p] & 3) << (24 + 2 * (p - PART_ARML));
	if (w == 0)
		return 0; // somebody whole with red blood costs nothing on the network
	return (int)(w | WordCheck(w));
}

// false, and st somebody whole, when the word is not one of PackState's
inline bool UnpackState(int word, State& st)
{
	const unsigned int w = (unsigned int)word;
	memset(&st, 0, sizeof(st));
	if (w == 0 || (w & ~(WORD_DATA | WORD_CHECK)) != 0 || (w & WORD_CHECK) != WordCheck(w))
		return false;
	if ((w >> 21 & 5) == 1)
		return false; // a burst head that is on
	if ((w >> 12 & 3) + (w >> 18 & 1) * 4 >= BLOOD_N)
		return false;
	st.level[PART_HEAD] = (unsigned char)((w >> 23 & 1) == 0 ? 0 : ((w >> 21 & 1) != 0 ? HEAD_BURST : HEAD_CUT));
	for (int p = PART_ARML; p < PART_N; p++)
	{
		st.level[p] = (unsigned char)(w >> (24 + 2 * (p - PART_ARML)) & 3);
		if (st.level[p] == 3)
		{
			memset(&st, 0, sizeof(st));
			return false;
		}
	}
	st.blood = (unsigned char)((w >> 12 & 3) + (w >> 18 & 1) * 4);
	st.drips = (w >> 14 & 1) != 0;
	st.bled = (w >> 15 & 1) != 0;
	st.pile = (w >> 19 & 1) != 0;
	for (int p = 0; p < PART_N && st.pile; p++)
		if (st.level[p] == 0)
		{
			memset(&st, 0, sizeof(st));
			return false;
		}
	return true;
}

// The word of the client's own player. The engine overwrites the iuser4 of his entity state with his client data's (TS's stunt bits,
// HUD_TxferLocalOverrides) before anything else reads it, and keeps the state so as the start of the next one: what the server sent is
// in it only in a packet that changed it, and in every other the stunt bits written into an earlier one. Seen is told the state's iuser4
// before it is overwritten (sent), what it is overwritten with (stunts) and his client data's health. A word that unpacks came from the
// server (stunt bits never unpack: the two have no bit in common), and so did a 0 that is not what was written the last time; anything
// else is stunt bits again, and the word stays as it was. A 0 that is what was written may be either (he came back to life, or was
// healed out of the server's drips, while his stunt bits were 0): while he lives only a living player's word is kept (drips at most),
// never what his body lacked, and not even drips once his health went up (they stayed on for good after a heal). True: healed
struct OwnWord
{
	int ent = 0;         // his entity
	int word = 0;        // what his body lacks, as the server sent it
	int wrote = 0;       // the stunt bits written the last time
	float health = 0.0f; // his health the last time
	bool Seen(int number, int sent, int stunts, float hp)
	{
		if (number != ent)
			*this = OwnWord(), ent = number, health = hp;
		State st;
		const bool fresh = UnpackState(sent, st) || (sent == 0 && sent != wrote);
		if (fresh)
			word = sent;
		wrote = stunts;
		const bool alive = hp > 0.0f, healed = alive && hp > health + 0.5f;
		health = hp;
		if (alive && UnpackState(word, st) && (!st.Whole() || st.bled || st.pile || (healed && !fresh)))
			word = 0;
		return healed;
	}
};

// ---- the cut through the mesh ------------------------------------------------------------------------------------------------------

const int LID_POINTS = 16;

// The wound over one side of a cut. Every point hangs on a bone of its own, as the mesh does, so the lid moves with the rim.
struct Lid
{
	bool ok;
	V3 at[LID_POINTS];          // round the rim, in the bone's space
	short bone[LID_POINTS];
	V3 centre;                  // in the cut's bone's space (the limb's lid) or its parent's (the body's)
	short centreBone;
	V3 out;                     // the way the wound faces, in centreBone's space
	float radius;               // the mean distance of the rim from the centre
	V3 fold;                    // where the bones of the other side are folded to: under the lid, in centreBone's space
};

// The submodel each body part shows for an entity's body number, and its triangles
template <typename Fn>
inline void EachTriangle(const Bytes& d, int body, Fn fn)
{
	const int numparts = d.I32(HDR_NUMBODYPARTS), parts = d.I32(HDR_BODYPARTS);
	if (numparts < 0 || numparts > 64 || !d.Has(parts, numparts * BODYPART_SIZE))
		return;
	for (int bp = 0; bp < numparts; bp++)
	{
		const int o = parts + bp * BODYPART_SIZE;
		const int nummodels = d.I32(o + BODYPART_NUMMODELS), base = d.I32(o + BODYPART_BASE), models = d.I32(o + BODYPART_MODELS);
		if (nummodels <= 0 || nummodels > 64 || !d.Has(models, nummodels * MODEL_SIZE))
			continue;
		const int mo = models + (base > 0 ? (body / base) % nummodels : 0) * MODEL_SIZE;
		const int nummesh = d.I32(mo + MODEL_NUMMESH), meshes = d.I32(mo + MODEL_MESHES), numverts = d.I32(mo + MODEL_NUMVERTS), vb = d.I32(mo + MODEL_VERTBONES),
				  verts = d.I32(mo + MODEL_VERTS);
		if (nummesh < 0 || numverts < 0 || !d.Has(meshes, nummesh * MESH_SIZE) || !d.Has(vb, numverts) || !d.Has(verts, numverts * 12))
			continue;
		for (int k = 0; k < nummesh; k++)
		{
			int t = d.I32(meshes + k * MESH_SIZE + MESH_TRIS);
			while (d.Has(t, 2))
			{
				int n = d.I16(t);
				t += 2;
				if (n == 0)
					break;
				const bool fan = n < 0;
				n = n < 0 ? -n : n;
				if (!d.Has(t, n * 8))
					break;
				for (int j = 2; j < n; j++)
				{
					const int a = fan ? 0 : (j % 2 == 0 ? j - 2 : j - 1), b = fan ? j - 1 : (j % 2 == 0 ? j - 1 : j - 2);
					const int v[3] = {d.I16(t + a * 8), d.I16(t + b * 8), d.I16(t + j * 8)};
					if (v[0] < 0 || v[1] < 0 || v[2] < 0 || v[0] >= numverts || v[1] >= numverts || v[2] >= numverts)
						continue;
					V3 at[3];
					int bone[3];
					for (int c = 0; c < 3; c++)
					{
						at[c] = Vec(d.F32(verts + v[c] * 12), d.F32(verts + v[c] * 12 + 4), d.F32(verts + v[c] * 12 + 8));
						bone[c] = d.p[vb + v[c]];
					}
					fn(at, bone, mo, k);
				}
				t += n * 8;
			}
		}
	}
}

// Both sides' lids of a cut. side 0: the limb's, side 1: the body's. How many triangles the limb has is in limbTris.
inline void BuildLids(const Bytes& d, const Skel& s, int body, int cutBone, Lid lid[2], int* limbTris = nullptr)
{
	lid[0].ok = lid[1].ok = false;
	const V3 joint = Col(s.rest[cutBone], 3);
	const int up = s.parent[cutBone];
	int tris = 0;
	bool in[256]; // by bone: the limb's
	for (int b = 0; b < 256; b++)
		in[b] = b < s.numbones && s.Under(b, cutBone);

	// the limb's direction: from the joint to the middle of its vertices
	V3 mid = Vec(0, 0, 0);
	int nmid = 0;
	EachTriangle(d, body, [&](const V3* at, const int* bone, int, int) {
		int n = 0;
		for (int c = 0; c < 3; c++)
			if (in[bone[c]])
			{
				n++;
				mid = Add(mid, Apply(s.rest[bone[c]], at[c]));
				nmid++;
			}
		if (n == 3)
			tris++;
	});
	if (limbTris != nullptr)
		*limbTris = tris;
	if (nmid == 0 || up < 0)
		return;
	const V3 axis = Unit(Sub(Mul(mid, 1.0f / nmid), joint)), u = AnyAcross(axis), v = Cross(axis, u);

	for (int side = 0; side < 2; side++)
	{
		Lid& l = lid[side];
		V3 ring[LID_POINTS];
		float best[LID_POINTS];
		V3 centre = Vec(0, 0, 0);
		int found = 0;
		// first the seam's vertices on this side; a model built of separate shells has no seam: then this side's vertices near the joint
		for (int pass = 0; pass < 2 && found < 3; pass++)
		{
			const float nearBy = 0.09f * s.height;
			const auto mine = [&](const V3* at, const int* bone, int c, V3& p) {
				const bool limb = in[bone[c]];
				if (limb != (side == 0) || bone[c] >= s.numbones)
					return false;
				p = Apply(s.rest[bone[c]], at[c]);
				if (pass == 0)
				{
					bool other = false;
					for (int k = 0; k < 3; k++)
						other |= in[bone[k]] != limb;
					return other;
				}
				return fabsf(Dot(Sub(p, joint), axis)) < nearBy * 0.5f && Len(Sub(p, joint)) < nearBy * 1.6f;
			};
			centre = Vec(0, 0, 0);
			found = 0;
			EachTriangle(d, body, [&](const V3* at, const int* bone, int, int) {
				V3 p;
				for (int c = 0; c < 3; c++)
					if (mine(at, bone, c, p))
					{
						centre = Add(centre, p);
						found++;
					}
			});
			if (found < 3)
				continue;
			centre = Mul(centre, 1.0f / found);
			for (int i = 0; i < LID_POINTS; i++)
				best[i] = -1.0f;
			EachTriangle(d, body, [&](const V3* at, const int* bone, int, int) {
				V3 p;
				for (int c = 0; c < 3; c++)
				{
					if (!mine(at, bone, c, p))
						continue;
					const V3 r = Sub(p, centre);
					const float a = Dot(r, u), b = Dot(r, v), dist = sqrtf(a * a + b * b);
					int sector = (int)floorf((atan2f(b, a) + 3.14159265f) / 6.2831853f * LID_POINTS);
					sector = sector < 0 ? 0 : (sector >= LID_POINTS ? LID_POINTS - 1 : sector);
					if (dist > best[sector])
					{
						best[sector] = dist;
						ring[sector] = p;
						l.bone[sector] = (short)bone[c];
						l.at[sector] = at[c];
					}
				}
			});
		}
		if (found < 3)
			continue;
		// a sector without a vertex: between its neighbours round the rim
		int have = 0;
		for (int i = 0; i < LID_POINTS; i++)
			have += best[i] >= 0.0f ? 1 : 0;
		if (have < 3)
			continue;
		float sum = 0;
		bool filled[LID_POINTS];
		for (int i = 0; i < LID_POINTS; i++)
			filled[i] = best[i] >= 0.0f;
		for (int i = 0; i < LID_POINTS; i++)
		{
			if (!filled[i])
			{
				int a = i, b = i, da = 0, db = 0;
				while (!filled[a])
					a = (a + LID_POINTS - 1) % LID_POINTS, da++;
				while (!filled[b])
					b = (b + 1) % LID_POINTS, db++;
				const float t = (float)da / (float)(da + db);
				ring[i] = Add(Mul(ring[a], 1.0f - t), Mul(ring[b], t));
				l.bone[i] = t < 0.5f ? l.bone[a] : l.bone[b];
				l.at[i] = Apply(Inverse(s.rest[l.bone[i]]), ring[i]);
			}
			sum += Len(Sub(ring[i], centre));
		}
		l.radius = sum / LID_POINTS;
		const V3 out = side == 0 ? Mul(axis, -1.0f) : axis;
		l.centreBone = (short)(side == 0 ? cutBone : up);
		const Mat inv = Inverse(s.rest[l.centreBone]);
		l.centre = Apply(inv, Add(centre, Mul(out, l.radius * 0.12f)));
		l.out = Turn(inv, out);
		l.fold = Apply(inv, Add(centre, Mul(out, l.radius * -0.35f)));
		l.ok = l.radius > 0.05f;
	}

	// a side with no rim of its own (its shell ends elsewhere) wears the other side's, hung on its own bone
	for (int side = 0; side < 2; side++)
	{
		Lid& l = lid[side];
		const Lid& o = lid[1 - side];
		if (l.ok || !o.ok)
			continue;
		const V3 out = side == 0 ? Mul(axis, -1.0f) : axis, centre = Apply(s.rest[o.centreBone], o.centre);
		l.centreBone = (short)(side == 0 ? cutBone : up);
		const Mat inv = Inverse(s.rest[l.centreBone]);
		for (int i = 0; i < LID_POINTS; i++)
		{
			l.bone[i] = l.centreBone;
			l.at[i] = Apply(inv, Apply(s.rest[o.bone[i]], o.at[i]));
		}
		l.radius = o.radius;
		l.centre = Apply(inv, Add(centre, Mul(out, l.radius * 0.24f)));
		l.out = Turn(inv, out);
		l.fold = Apply(inv, Add(centre, Mul(out, l.radius * -0.23f)));
		l.ok = true;
	}
}

// Parts that the model has bones for but next to no mesh cannot come off: the server and the client leave out the same ones
inline void DropBare(const Bytes& d, Skel& s)
{
	unsigned int in[256]; // by bone: a bit for each cut it is under
	for (int b = 0; b < 256; b++)
	{
		in[b] = 0;
		for (int p = 0; p < PART_N && b < s.numbones; p++)
			for (int level = LEVEL_FAR; level <= LEVEL_NEAR; level++)
				if (s.cut[p][level] >= 0 && s.Under(b, s.cut[p][level]))
					in[b] |= 1u << (p * 2 + level - 1);
	}
	int all = 0, tris[PART_N * 2] = {};
	EachTriangle(d, 0, [&](const V3*, const int* bone, int, int) {
		all++;
		const unsigned int both = in[bone[0]] & in[bone[1]] & in[bone[2]];
		for (int k = 0; k < PART_N * 2 && both != 0; k++)
			tris[k] += both >> k & 1;
	});
	const auto usable = [&](int p, int level) { return s.cut[p][level] >= 0 && tris[p * 2 + level - 1] >= 6 && tris[p * 2 + level - 1] < all * 3 / 4; };
	for (int p = 0; p < PART_N; p++)
	{
		s.noFar[p] = !usable(p, LEVEL_FAR);
		if (s.cut[p][LEVEL_NEAR] < 0 || usable(p, LEVEL_NEAR))
			continue;
		s.cut[p][LEVEL_NEAR] = s.cut[p][LEVEL_FAR] = -1;
		for (int i = 0; i < s.numbones; i++)
			s.part[i] = s.part[i] == p + 1 ? 0 : s.part[i];
	}
}
} // namespace h9gore
