/*
h9_gestures.cpp -- H9: arm gestures drawn on players' models in third person

cl_h9_gestures (1; 0 = the model's own pose only)
  With the red laser MG42 the left arm is moved on top of whatever pose the model is in, the lying pose of the mount
  included:
    a reload (the reload event, the length of the reload): the left hand goes down to the drum on the gun's side and
      back, then up to the cover on top and back;
    the bipod unfolded or folded (its event, MG42_DEPLOY_TIME): the left hand goes forward under the barrel and back.
  Drawn by each client on every player's model it draws: other players, and the shooter himself in third person. The
  first-person body (h9_body.cpp) is left out.

Which bones are the arms is read from the skeleton's shape, as h9_body.cpp does, never from the bones' names: the neck
is H9Body_Skeleton's shoulder, the arms are its two children that run three bones or more down and stand furthest
apart. A short first bone (under 60% of the next) is a clavicle and stays: the upper arm is the bone after it, the
forearm and the hand the two after that. Which of the two arms is the left one is read in each frame's pose, from the
model's own right. The upper arm and everything under it turn about the shoulder joint, and the forearm then opens
about the elbow; the gun (merged on the right hand) does not move.
*/

#include "hud.h"
#include "cl_util.h"
#include "const.h"
#include "com_model.h"
#include "studio.h"
#include "h9_body.h"
#include "h9_gestures.h"

#include <math.h>
#include <string.h>

#define H9G_MAXPLAYERS 129
#define H9G_PI 3.14159265358979f
#define H9G_DEG (H9G_PI / 180.0f)

struct H9GestureState
{
	int kind;
	float start;
	float duration;
};

static H9GestureState s_state[H9G_MAXPLAYERS];
static cvar_t* s_cvGestures;

struct H9GestureArms
{
	const void* hdr;
	int length;
	int numbones;
	bool ok;
	short upper[2], fore[2], hand[2];
	unsigned char upperSub[2][H9BODY_MAXBONES]; // the upper arm and every bone under it
	unsigned char foreSub[2][H9BODY_MAXBONES];  // the forearm and every bone under it
};

static const int kArmCache = 8;
static H9GestureArms s_arms[kArmCache];
static int s_armsNext;

void H9Gestures_Init()
{
	s_cvGestures = CVAR_CREATE("cl_h9_gestures", "1", FCVAR_ARCHIVE); // H9: the MG42's reload and bipod arm moves on players' models in third person (0 off)
	memset(s_state, 0, sizeof(s_state));
}

void H9Gestures_Note(int entindex, int kind, float duration)
{
	if (entindex <= 0 || entindex >= H9G_MAXPLAYERS || duration <= 0.0f)
		return;
	H9GestureState& st = s_state[entindex];
	const float now = gEngfuncs.GetClientTime();
	if (st.kind == kind && now >= st.start && now - st.start < 0.25f)
		return;
	st.kind = kind;
	st.start = now;
	st.duration = duration;
}

bool H9Gestures_On(int entindex)
{
	if (entindex <= 0 || entindex >= H9G_MAXPLAYERS || s_state[entindex].kind == H9GESTURE_NONE || s_cvGestures == nullptr || s_cvGestures->value == 0.0f)
		return false;
	const float t = gEngfuncs.GetClientTime() - s_state[entindex].start;
	return t >= 0.0f && t < s_state[entindex].duration;
}

static float Dist(const float* a, const float* b)
{
	const float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
	return sqrtf(x * x + y * y + z * z);
}

static const float* RestOrg(const H9BodySkeleton* sk, int bone, float* out)
{
	out[0] = sk->restW[bone][0][3];
	out[1] = sk->restW[bone][1][3];
	out[2] = sk->restW[bone][2][3];
	return out;
}

static void BuildArms(const studiohdr_t* hdr, const H9BodySkeleton* sk, H9GestureArms& arms)
{
	const int n = hdr->numbones;
	const mstudiobone_t* pbones = (const mstudiobone_t*)((const byte*)hdr + hdr->boneindex);
	int parent[H9BODY_MAXBONES], depth[H9BODY_MAXBONES];
	int i, j, a;

	memset(&arms, 0, sizeof(arms));
	arms.hdr = hdr;
	arms.length = hdr->length;
	arms.numbones = n;

	for (i = 0; i < n; i++)
	{
		parent[i] = (pbones[i].parent >= 0 && pbones[i].parent < i) ? pbones[i].parent : -1;
		depth[i] = 1;
	}
	for (i = n - 1; i >= 0; i--)
		if (parent[i] >= 0 && depth[parent[i]] < depth[i] + 1)
			depth[parent[i]] = depth[i] + 1;

	// each limb under the neck: its chain, down the child with the most bones under it
	short chain[8][6];
	int chainLen[8];
	int numLimbs = 0;
	for (j = sk->shoulder + 1; j < n && numLimbs < 8; j++)
	{
		if (parent[j] != sk->shoulder || depth[j] < 3)
			continue;
		int len = 0;
		for (int b = j; b >= 0 && len < 6;)
		{
			chain[numLimbs][len++] = (short)b;
			int next = -1;
			for (int k = b + 1; k < n; k++)
				if (parent[k] == b && (next < 0 || depth[k] > depth[next]))
					next = k;
			b = next;
		}
		chainLen[numLimbs++] = len;
	}
	if (numLimbs < 2)
		return;

	// the two arms: the two limbs whose second bones stand furthest apart
	int best0 = -1, best1 = -1;
	float bestDist = 0.0f;
	for (i = 0; i < numLimbs; i++)
		for (j = i + 1; j < numLimbs; j++)
		{
			float pi[3], pj[3];
			const float d = Dist(RestOrg(sk, chain[i][chainLen[i] > 1 ? 1 : 0], pi), RestOrg(sk, chain[j][chainLen[j] > 1 ? 1 : 0], pj));
			if (d > bestDist)
			{
				bestDist = d;
				best0 = i;
				best1 = j;
			}
		}
	if (best0 < 0 || bestDist < 1.0f)
		return;

	const int pick[2] = {best0, best1};
	for (a = 0; a < 2; a++)
	{
		const short* c = chain[pick[a]];
		const int len = chainLen[pick[a]];
		int first = 0;
		if (len >= 4)
		{
			float p0[3], p1[3], p2[3];
			RestOrg(sk, c[0], p0);
			RestOrg(sk, c[1], p1);
			RestOrg(sk, c[2], p2);
			if (Dist(p0, p1) < 0.6f * Dist(p1, p2))
				first = 1;
		}
		if (first + 3 > len)
			return;
		arms.upper[a] = c[first];
		arms.fore[a] = c[first + 1];
		arms.hand[a] = c[first + 2];
		for (i = 0; i < n; i++)
		{
			arms.upperSub[a][i] = (i == arms.upper[a] || (parent[i] >= 0 && arms.upperSub[a][parent[i]])) ? 1 : 0;
			arms.foreSub[a][i] = (i == arms.fore[a] || (parent[i] >= 0 && arms.foreSub[a][parent[i]])) ? 1 : 0;
		}
	}
	arms.ok = true;
}

static const H9GestureArms* Arms(const studiohdr_t* hdr, const H9BodySkeleton* sk)
{
	for (int i = 0; i < kArmCache; i++)
	{
		const H9GestureArms& c = s_arms[i];
		if (c.hdr == hdr && c.length == hdr->length && c.numbones == hdr->numbones)
			return &c;
	}
	H9GestureArms& c = s_arms[s_armsNext];
	s_armsNext = (s_armsNext + 1) % kArmCache;
	BuildArms(hdr, sk, c);
	return &c;
}

// the rotation by angle (radians) about the unit axis k
static void AxisRotation(const float* k, float angle, float r[3][3])
{
	const float c = cosf(angle), s = sinf(angle), t = 1.0f - c;
	r[0][0] = c + t * k[0] * k[0];
	r[0][1] = t * k[0] * k[1] - s * k[2];
	r[0][2] = t * k[0] * k[2] + s * k[1];
	r[1][0] = t * k[1] * k[0] + s * k[2];
	r[1][1] = c + t * k[1] * k[1];
	r[1][2] = t * k[1] * k[2] - s * k[0];
	r[2][0] = t * k[2] * k[0] - s * k[1];
	r[2][1] = t * k[2] * k[1] + s * k[0];
	r[2][2] = c + t * k[2] * k[2];
}

static void Mul33(const float a[3][3], const float b[3][3], float out[3][3])
{
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < 3; j++)
			out[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j];
}

// the marked bones turned by r about the pivot bone's joint, in one transform
static void TurnAbout(int n, const unsigned char* mark, int pivot, const float r[3][3], float (*m)[3][4])
{
	const float p[3] = {m[pivot][0][3], m[pivot][1][3], m[pivot][2][3]};
	for (int i = 0; i < n; i++)
	{
		if (mark[i] == 0)
			continue;
		float rot[3][3], t[3];
		int a, b;
		for (a = 0; a < 3; a++)
		{
			t[a] = m[i][a][3] - p[a];
			for (b = 0; b < 3; b++)
				rot[a][b] = r[a][0] * m[i][0][b] + r[a][1] * m[i][1][b] + r[a][2] * m[i][2][b];
		}
		for (a = 0; a < 3; a++)
		{
			for (b = 0; b < 3; b++)
				m[i][a][b] = rot[a][b];
			m[i][a][3] = p[a] + r[a][0] * t[0] + r[a][1] * t[1] + r[a][2] * t[2];
		}
	}
}

// the forearm opened about the elbow by up to angle (radians), never past 5 degrees short of straight
static void OpenElbow(int n, const H9GestureArms* arms, int a, float angle, float (*m)[3][4])
{
	const int s = arms->upper[a], e = arms->fore[a], w = arms->hand[a];
	const float u[3] = {m[e][0][3] - m[s][0][3], m[e][1][3] - m[s][1][3], m[e][2][3] - m[s][2][3]};
	const float f[3] = {m[w][0][3] - m[e][0][3], m[w][1][3] - m[e][1][3], m[w][2][3] - m[e][2][3]};
	float k[3] = {u[1] * f[2] - u[2] * f[1], u[2] * f[0] - u[0] * f[2], u[0] * f[1] - u[1] * f[0]};
	const float len = sqrtf(k[0] * k[0] + k[1] * k[1] + k[2] * k[2]);
	if (len < 1e-4f)
		return;
	const float bend = atan2f(len, u[0] * f[0] + u[1] * f[1] + u[2] * f[2]);
	const float open = fminf(angle, bend - 5.0f * H9G_DEG);
	if (open <= 0.0f)
		return;
	k[0] /= len;
	k[1] /= len;
	k[2] /= len;
	float r[3][3];
	AxisRotation(k, -open, r);
	TurnAbout(n, arms->foreSub[a], e, r, m);
}

// 0 at both ends, 1 in the middle, level at the ends: x in [0, 1]
static float Bump(float x)
{
	if (x <= 0.0f || x >= 1.0f)
		return 0.0f;
	const float s = sinf(H9G_PI * x);
	return s * s;
}

void H9Gestures_Apply(int entindex, const void* studiohdr, float (*bones)[3][4], float (*light)[3][4], float yaw)
{
	if (entindex <= 0 || entindex >= H9G_MAXPLAYERS)
		return;
	H9GestureState& st = s_state[entindex];
	if (st.kind == H9GESTURE_NONE)
		return;
	const float t = gEngfuncs.GetClientTime() - st.start;
	if (t < 0.0f || t >= st.duration)
	{
		st.kind = H9GESTURE_NONE;
		return;
	}
	if (s_cvGestures == nullptr || s_cvGestures->value == 0.0f)
		return;

	const studiohdr_t* hdr = (const studiohdr_t*)studiohdr;
	const H9BodySkeleton* sk = H9Body_Skeleton(hdr);
	if (sk == nullptr || sk->shoulder < 0)
		return;
	const H9GestureArms* arms = Arms(hdr, sk);
	if (!arms->ok)
		return;

	// the arm's moves in degrees: lift (+ raises a hand held forward, - lowers it), swing (+ out to the left, - in toward
	// the gun) and the elbow opened
	const float x = t / st.duration;
	float lift = 0.0f, swing = 0.0f, open = 0.0f;
	if (st.kind == H9GESTURE_MG42_RELOAD)
	{
		const float drum = Bump(x / 0.45f);
		const float cover = Bump((x - 0.45f) / 0.5f);
		lift = -28.0f * drum + 22.0f * cover;
		swing = 12.0f * drum - 15.0f * cover;
		open = 10.0f * cover;
	}
	else if (st.kind == H9GESTURE_MG42_FOLD)
	{
		const float b = Bump(x);
		lift = -10.0f * b;
		swing = -10.0f * b;
		open = 35.0f * b;
	}
	else
		return;

	const float y = yaw * H9G_DEG;
	const float right[3] = {sinf(y), -cosf(y), 0.0f};
	const float up[3] = {0.0f, 0.0f, 1.0f};

	// the left arm: the one further to the model's left in this frame's pose
	const int sh = sk->shoulder;
	float side[2];
	for (int a = 0; a < 2; a++)
	{
		const int u = arms->upper[a];
		side[a] = (bones[u][0][3] - bones[sh][0][3]) * right[0] + (bones[u][1][3] - bones[sh][1][3]) * right[1] +
			(bones[u][2][3] - bones[sh][2][3]) * right[2];
	}
	const int left = side[0] < side[1] ? 0 : 1;

	float rl[3][3], rs[3][3], r[3][3];
	AxisRotation(right, lift * H9G_DEG, rl);
	AxisRotation(up, swing * H9G_DEG, rs);
	Mul33(rs, rl, r);

	const int n = hdr->numbones;
	TurnAbout(n, arms->upperSub[left], arms->upper[left], r, bones);
	OpenElbow(n, arms, left, open * H9G_DEG, bones);
	if (light != nullptr && light != bones)
	{
		TurnAbout(n, arms->upperSub[left], arms->upper[left], r, light);
		OpenElbow(n, arms, left, open * H9G_DEG, light);
	}
}
