// HAVOC 9: the combat shielding's shell as triangles: what h9_shielding.cpp draws, and what the preview tool draws (modelling/shielding-preview).
// Arithmetic alone: no engine, no memory of its own. ASCII only.
//
// The shell is a capsule about the body: its middle, its axis (feet to head) and two sides, a radius and half a length. It is light added to the
// picture in up to five passes, each one strip of triangles per row:
//   energy    the plasma picture, strong where the shell is seen from the side, nearly nothing in the middle: the player stays visible
//   cells     the edges of the hexagons, the same way, with a wave that runs up it now and then
//   insides   the cells' insides, faint; lit where a hit lands
//   cracks    once little is left, one of four stages
//   impact    a burst lying on the shell where a hit landed
// A hit turns the whole shell toward red for a moment, and wholly red near where it landed. Broken, the shell is cut into pieces that fly off
// (Break). The colours are multiplied into pictures of black to white.
#ifndef H9_SHIELDING_CALC_H
#define H9_SHIELDING_CALC_H

#include <math.h>

namespace h9sh
{
enum Tex
{
	TEX_HEX,    // frame 0 the edges, 1 the insides
	TEX_PLASMA,
	TEX_CRACK,  // 4 stages
	TEX_SHARD,  // 0, 1 three corners; 2, 3 four
	TEX_IMPACT, // 8 frames
	TEX_GLOW,
	TEX_COUNT
};

enum Colour
{
	YELLOW,
	GREEN,
	BLUE,
	VIOLET, // H9: Voidstone's (ARP_H9Shielding, colour 4 of the server)
	COLOURS
};

const int HITS = 4;             // hits shown on one shell at a time
const float HIT_TIME = 0.55f;   // seconds a hit is seen
const float RAISE_TIME = 0.55f; // seconds it takes to come up
const float LOWER_TIME = 0.35f; // and to go down
const float BREAK_TIME = 1.35f; // seconds the pieces are seen
const float CRACKS_AT = 0.45f;  // cracks show below this share of its points

const float kColour[COLOURS][3] = {{1.00f, 0.74f, 0.10f}, {0.16f, 1.00f, 0.34f}, {0.18f, 0.56f, 1.00f}, {0.66f, 0.24f, 1.00f}};
const float kGain[COLOURS] = {1.00f, 0.95f, 1.40f, 1.45f}; // blue and violet light look weaker to the eye than the others
const float kHot[COLOURS][3] = {{1.00f, 0.96f, 0.70f}, {0.78f, 1.00f, 0.84f}, {0.76f, 0.92f, 1.00f}, {0.92f, 0.80f, 1.00f}}; // where it is brightest
const float kRed[3] = {1.00f, 0.05f, 0.03f};
const float kRedHot[3] = {1.00f, 0.40f, 0.28f};

struct Vtx
{
	float p[3], u, v, c[3];
};

struct Hit
{
	float dir[3]; // from the middle of the shell to where it landed: along front, side and axis, of length 1
	float age;    // seconds
	float power;  // 0 to 1
};

struct Shell
{
	float mid[3], axis[3], front[3], side[3]; // the axis from the feet to the head, all of length 1
	float radius, half;
	int colour;
	float up;        // 0 down, 1 up, between the two on its way
	float left;      // the share of its points it has, 0 to 1
	bool recharging;
	float broken;    // seconds since it broke, below 0 while it is whole
	float time;      // a clock, for what moves
	int seed;
	int hits;
	Hit hit[HITS];
	float strength;  // the whole of it, 1 as it is
	int detail;      // 2 near, 1, 0 far
	bool inside;     // seen by its wearer: only toward the edges of the view, and faint
	float look[3];   // then: the way the eye looks
};

// Out: void Strip(int tex, int frame, const Vtx *v, int n)       a strip of triangles
//      void Triangles(int tex, int frame, const Vtx *v, int n)   three to a triangle

inline float Clamp01(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
inline float Dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
inline float Gauss(float x) { return x > 3.2f || x < -3.2f ? 0.0f : expf(-x * x); }
inline float Smooth(float x) { x = Clamp01(x); return x * x * (3 - 2 * x); }

// a number of 0 to 1 that belongs to n
inline float Rand(int n)
{
	unsigned int x = (unsigned int)n * 1664525u + 1013904223u;
	x ^= x >> 15;
	x *= 2246822519u;
	x ^= x >> 13;
	x *= 3266489917u;
	x ^= x >> 16;
	return (x & 0xFFFFFF) / 16777216.0f;
}

// The shell's surface: turn 0 to 1 about the axis, high -1 (feet) to 1 (head). pos and nrm along front, side and axis
inline void Surface(const Shell &s, float turn, float high, float *pos, float *nrm)
{
	const float PI = 3.14159265f, E = 2.5f; // the exponent: 2 an egg, more is nearer to a can
	const float a = turn * 2 * PI, b = high * PI * 0.5f;
	float cb = cosf(b), sb = sinf(b);
	if (cb < 0.0005f)
		cb = 0.0005f;
	const float r = powf(cb, 2 / E), z = sb < 0 ? -powf(-sb, 2 / E) : powf(sb, 2 / E);
	const float ca = cosf(a), sa = sinf(a);
	pos[0] = ca * r * s.radius;
	pos[1] = sa * r * s.radius;
	pos[2] = z * s.half;
	const float nr = powf(r, E - 1) / s.radius, nz = (z < 0 ? -powf(-z, E - 1) : powf(z, E - 1)) / s.half;
	const float l = 1 / sqrtf(nr * nr + nz * nz);
	nrm[0] = ca * nr * l;
	nrm[1] = sa * nr * l;
	nrm[2] = nz * l;
}

inline void ToWorld(const Shell &s, const float *v, float *out, bool point)
{
	for (int i = 0; i < 3; i++)
		out[i] = s.front[i] * v[0] + s.side[i] * v[1] + s.axis[i] * v[2] + (point ? s.mid[i] : 0);
}

// Where a hit's line leaves the shell (shell space), by its direction from the middle
inline void HitPoint(const Shell &s, const Hit &h, float *pos, float *nrm)
{
	const float flat = sqrtf(h.dir[0] * h.dir[0] + h.dir[1] * h.dir[1]);
	const float turn = atan2f(h.dir[1], h.dir[0]) / (2 * 3.14159265f);
	float lo = -1, hi = 1; // the height at which the surface lies in that direction
	for (int i = 0; i < 14; i++)
	{
		const float m = (lo + hi) * 0.5f;
		Surface(s, turn, m, pos, nrm);
		const float r = sqrtf(pos[0] * pos[0] + pos[1] * pos[1]);
		if (pos[2] * flat < h.dir[2] * r)
			lo = m;
		else
			hi = m;
	}
	Surface(s, turn, (lo + hi) * 0.5f, pos, nrm);
}

// The shell that a skeleton asks for, whatever the model and its pose: upright about one who stands or crouches, along the body of one who dives or
// lies. bones: the place of each, `stride` floats apart
inline void Fit(const float *bones, int stride, int n, float *mid, float *axis, float &radius, float &half)
{
	mid[0] = mid[1] = mid[2] = axis[0] = axis[1] = 0;
	axis[2] = 1;
	radius = 24;
	half = 40;
	if (n < 4)
		return;
	for (int round = 0; round < 3; round++) // the middle, with less say for what reaches far out (a hand, a gun's bone)
	{
		float sum[3] = {0, 0, 0}, all = 0;
		for (int i = 0; i < n; i++)
		{
			const float *b = bones + i * stride;
			const float d[3] = {b[0] - mid[0], b[1] - mid[1], b[2] - mid[2]};
			const float w = round == 0 ? 1.0f : 1 / (12 + sqrtf(Dot(d, d)));
			for (int a = 0; a < 3; a++)
				sum[a] += b[a] * w;
			all += w;
		}
		for (int a = 0; a < 3; a++)
			mid[a] = sum[a] / all;
	}
	float m[6] = {0, 0, 0, 0, 0, 0}; // xx yy zz xy xz yz
	for (int i = 0; i < n; i++)
	{
		const float *b = bones + i * stride;
		const float d[3] = {b[0] - mid[0], b[1] - mid[1], b[2] - mid[2]};
		m[0] += d[0] * d[0];
		m[1] += d[1] * d[1];
		m[2] += d[2] * d[2];
		m[3] += d[0] * d[1];
		m[4] += d[0] * d[2];
		m[5] += d[1] * d[2];
	}
	float v[3] = {0.31f, 0.17f, 1.0f}, longest = 0;
	for (int i = 0; i < 12; i++) // the direction the body is longest in
	{
		const float r[3] = {m[0] * v[0] + m[3] * v[1] + m[4] * v[2], m[3] * v[0] + m[1] * v[1] + m[5] * v[2], m[4] * v[0] + m[5] * v[1] + m[2] * v[2]};
		const float l = sqrtf(Dot(r, r));
		if (l < 0.001f)
			return;
		for (int a = 0; a < 3; a++)
			v[a] = r[a] / l;
		longest = l;
	}
	if (v[2] < 0)
		for (int a = 0; a < 3; a++)
			v[a] = -v[a];
	// it leans with a body that is long and leans (a dive, prone); upright about one who stands, and about one who crouches, who is as wide as high
	const float share = longest / (m[0] + m[1] + m[2]);
	const float lean = Smooth((0.93f - v[2]) / 0.25f) * Smooth((share - 0.60f) / 0.09f);
	axis[0] = v[0] * lean;
	axis[1] = v[1] * lean;
	axis[2] = v[2] * lean + (1 - lean);
	const float l = 1 / sqrtf(Dot(axis, axis));
	float lo = 1e9f, hi = -1e9f, wide = 0, all = 0;
	for (int a = 0; a < 3; a++)
		axis[a] *= l;
	for (int i = 0; i < n; i++)
	{
		const float *b = bones + i * stride;
		const float d[3] = {b[0] - mid[0], b[1] - mid[1], b[2] - mid[2]};
		const float h = Dot(d, axis), r2 = Dot(d, d) - h * h, r = r2 > 0 ? sqrtf(r2) : 0;
		lo = h < lo ? h : lo;
		hi = h > hi ? h : hi;
		const float w = 1 / (6 + r);
		wide += r * w;
		all += w;
	}
	hi += 10 + 3.5f * lean; // the skull over the head's bone
	lo -= 17 - 3.5f * lean; // the sole under the foot's, and the narrow end of the shell in the floor; both ends alike about one who lies
	half = (hi - lo) * 0.5f;
	for (int a = 0; a < 3; a++)
		mid[a] += axis[a] * (hi + lo) * 0.5f;
	radius = wide / all * 1.35f + 18;
	const float least = half * 0.50f, most = half * 0.80f;
	radius = radius < least ? least : radius > most ? most : radius;
	float feet = radius; // legs wide apart: wider, up to a limit
	for (int i = 0; i < n; i++)
	{
		const float *b = bones + i * stride;
		const float d[3] = {b[0] - mid[0], b[1] - mid[1], b[2] - mid[2]};
		const float h = Dot(d, axis), r2 = Dot(d, d) - h * h;
		if (h > -0.4f * half || r2 <= 0)
			continue;
		const float need = (sqrtf(r2) + 6) / powf(Clamp01(1 - powf(-h / half, 2.5f)) + 0.05f, 0.4f);
		feet = need > feet ? need : feet;
	}
	radius = feet > radius + 6 ? radius + 6 : feet;
	if (half < radius)
		half = radius;
}

// v turned about the vertical by yaw degrees
inline void Turn(const float *v, float yaw, float *out)
{
	const float a = yaw * 3.14159265f / 180, c = cosf(a), s = sinf(a), x = v[0], y = v[1];
	out[0] = x * c - y * s;
	out[1] = x * s + y * c;
	out[2] = v[2];
}

// A shell as its wearer carries it: what Fit asks for changes with every step he runs (his height by 8 units, the middle by 10, and it tilts), and
// a shell that did the same would bounce. While his legs walk, run or crouch (walks) it is held as it is, and goes on to the average of what his
// pose asks for only when that is far off (he crouched, he stood up). In a stunt, which moves the whole body, it follows the pose.
// s: the middle from his origin and the axis, both by the way he faces, then the radius and the half height
enum { SH_MID = 0, SH_AXIS = 3, SH_RADIUS = 6, SH_HALF = 7, SH_COUNT = 8 };
struct Steady
{
	bool has, goes; // goes: on its way to the average
	float at;
	float average[SH_COUNT], held[SH_COUNT];
};
inline float Apart(const float *a, const float *b)
{
	float most = 0;
	for (int i = 0; i < SH_COUNT; i++)
	{
		const float d = fabsf(a[i] - b[i]) * (i >= SH_AXIS && i < SH_RADIUS ? 30.0f : 1.0f); // a tilt as the units it moves the shell's end
		most = d > most ? d : most;
	}
	return most;
}
inline void Settle(Steady &t, const float *asked, float now, bool walks)
{
	const float FAR_OFF = 6.0f, THERE = 0.6f, dt = now - t.at;
	t.at = now;
	if (!t.has || dt < 0 || dt > 0.25f) // just seen
	{
		for (int i = 0; i < SH_COUNT; i++)
			t.average[i] = t.held[i] = asked[i];
		t.has = true;
		t.goes = false;
		return;
	}
	if (!walks)
	{
		const float k = 1 - expf(-18.0f * dt);
		for (int i = 0; i < SH_COUNT; i++)
			t.average[i] = t.held[i] += (asked[i] - t.held[i]) * (i < SH_AXIS ? 1 - (1 - k) * (1 - k) * (1 - k) : k);
		t.goes = false;
		return;
	}
	const float ka = 1 - expf(-(2.5f + 22.0f * Smooth((Apart(asked, t.average) - 12.0f) / 10.0f)) * dt);
	for (int i = 0; i < SH_COUNT; i++)
		t.average[i] += (asked[i] - t.average[i]) * ka;
	const float off = Apart(t.average, t.held);
	t.goes = off > FAR_OFF || (t.goes && off > THERE);
	const float kh = t.goes ? 1 - expf(-(6.0f + 14.0f * Smooth((off - 12.0f) / 10.0f)) * dt) : 0;
	for (int i = 0; i < SH_COUNT; i++)
		t.held[i] += (t.average[i] - t.held[i]) * kh;
}

// The shell's two directions across its axis: the way the player faces and his left, turned with the axis as it leans away from upright. The axis
// never points straight down
inline void Across(const float *axis, float yaw, float *front, float *side)
{
	const float y = yaw * 3.14159265f / 180, ahead[3] = {cosf(y), sinf(y), 0}, up = axis[2] < -0.9f ? -0.9f : axis[2];
	const float k = Dot(ahead, axis) / (1 + up);
	front[0] = ahead[0] - k * axis[0];
	front[1] = ahead[1] - k * axis[1];
	front[2] = ahead[2] - k * (1 + axis[2]);
	const float l = 1 / (sqrtf(Dot(front, front)) + 0.0001f);
	for (int i = 0; i < 3; i++)
		front[i] *= l;
	side[0] = axis[1] * front[2] - axis[2] * front[1];
	side[1] = axis[2] * front[0] - axis[0] * front[2];
	side[2] = axis[0] * front[1] - axis[1] * front[0];
}

// The wearer's own shell moved as far as it takes for his eye to be `clear` units within it, so that its surface never comes to the eye. Nothing
// moves while the eye is deep enough, and it moves evenly as the eye nears the surface
inline void Contain(float *mid, const float *axis, float radius, float half, const float *eye, float clear)
{
	const float d[3] = {eye[0] - mid[0], eye[1] - mid[1], eye[2] - mid[2]};
	const float h = fabsf(Dot(d, axis)), r2 = Dot(d, d) - h * h, r = r2 > 0 ? sqrtf(r2) : 0;
	const float R = radius - clear > 4 ? radius - clear : 4, H = half - clear > 4 ? half - clear : 4;
	const float f = powf(powf(r / R, 2.5f) + powf(h / H, 2.5f), 0.4f); // 1 on the surface that lies `clear` within the shell's
	if (f <= 1)
		return;
	for (int a = 0; a < 3; a++)
		mid[a] += d[a] * (1 - 1 / f);
}

// The share of red the whole shell has now
inline float RedAll(const Shell &s)
{
	float red = 0;
	for (int k = 0; k < s.hits; k++)
	{
		const float t = s.hit[k].age / HIT_TIME;
		if (t >= 0 && t < 1)
		{
			const float v = (0.85f + 0.15f * s.hit[k].power) * (1 - t * t);
			red = v > red ? v : red;
		}
	}
	return red;
}

inline void Set(Vtx &v, const float *p, float tu, float tv, const float *c, float k)
{
	v.p[0] = p[0];
	v.p[1] = p[1];
	v.p[2] = p[2];
	v.u = tu;
	v.v = tv;
	for (int i = 0; i < 3; i++)
		v.c[i] = Clamp01(c[i] * k);
}

// The pieces: an uneven net over the shell, its cells whole or cut in two
const int PU = 15, PV = 8;

inline void NetPoint(const Shell &s, int i, int j, float *pos, float *nrm)
{
	const int w = ((i % PU) + PU) % PU;
	const float ju = j == 0 || j == PV ? 0 : (Rand(s.seed + w * 31 + j * 977) - 0.5f) * 0.78f;
	const float jv = j == 0 || j == PV ? 0 : (Rand(s.seed + w * 57 + j * 433 + 9) - 0.5f) * 0.72f;
	Surface(s, (i + ju + (j & 1) * 0.5f) / PU, -0.97f + 1.94f * (j + jv) / PV, pos, nrm);
}

template <class Out>
void Break(const Shell &s, const float *eye, const float *right, const float *up, Out &out)
{
	const float t = s.broken;
	if (t < 0 || t >= BREAK_TIME)
		return;
	float at[3] = {1, 0, 0}, n0[3];
	if (s.hits > 0)
		HitPoint(s, s.hit[0], at, n0);
	else
		Surface(s, 0, 0.2f, at, n0);

	Vtx v[96];
	int have = 0;
	int last = -1;
	for (int frame = 0; frame < 4; frame++)
	{
		for (int j = 0; j < PV; j++)
			for (int i = 0; i < PU; i++)
			{
				const int id = s.seed * 7 + i * 131 + j * 1693;
				const bool cut = Rand(id + 1) < 0.62f;
				for (int half = 0; half < (cut ? 2 : 1); half++)
				{
					if ((cut ? 0 : 2) + (int)(Rand(id + 2 + half) * 1.999f) != frame)
						continue;
					float q[4][3], n[3], mid[3] = {0, 0, 0};
					int corners = cut ? 3 : 4;
					static const int tri[2][3][2] = {{{0, 0}, {1, 0}, {0, 1}}, {{1, 1}, {0, 1}, {1, 0}}};
					static const int quad[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
					for (int k = 0; k < corners; k++)
					{
						const int *c = cut ? tri[half][k] : quad[k];
						NetPoint(s, i + c[0], j + c[1], q[k], n);
						for (int a = 0; a < 3; a++)
							mid[a] += q[k][a] / corners;
					}
					// the normal at its middle: outward
					const float flat = sqrtf(mid[0] * mid[0] + mid[1] * mid[1]) + 0.001f;
					n[0] = mid[0] / s.radius;
					n[1] = mid[1] / s.radius;
					n[2] = mid[2] / s.half * 0.75f;
					const float nl = 1 / (sqrtf(Dot(n, n)) + 0.001f);
					for (int a = 0; a < 3; a++)
						n[a] *= nl;
					(void)flat;
					const float d[3] = {mid[0] - at[0], mid[1] - at[1], mid[2] - at[2]};
					const float far_ = sqrtf(Dot(d, d));
					const float life = t - far_ * 0.0022f - Rand(id + 5) * 0.06f; // the pieces at the blow go first
					const float gone = life > 0 ? life : 0;
					const float fast = 34 + 92 * Rand(id + 6) * Rand(id + 7) + 40 * Gauss(far_ / 26);
					const float way = fast * (1 - expf(-3.4f * gone)) / 3.4f * 1.55f;
					const float drop = 34 * gone * gone * (0.5f + Rand(id + 8));
					const float ends = 0.60f + 0.75f * Rand(id + 9);
					const float fade = Clamp01(1 - gone / ends);
					if (fade <= 0)
						continue;
					// it turns about an axis of its own
					float ax[3] = {Rand(id + 10) - 0.5f, Rand(id + 11) - 0.5f, Rand(id + 12) - 0.5f};
					const float al = 1 / (sqrtf(Dot(ax, ax)) + 0.001f);
					const float angle = gone * (1.8f + 6.5f * Rand(id + 13));
					const float cs = cosf(angle), sn = sinf(angle), size = (0.97f - 0.10f * Clamp01(gone * 8)) * (0.45f + 0.55f * fade);
					for (int a = 0; a < 3; a++)
						ax[a] *= al;
					float w[4][3];
					for (int k = 0; k < corners; k++)
					{
						const float e[3] = {(q[k][0] - mid[0]) * size, (q[k][1] - mid[1]) * size, (q[k][2] - mid[2]) * size};
						const float dt = Dot(ax, e) * (1 - cs);
						const float cr[3] = {ax[1] * e[2] - ax[2] * e[1], ax[2] * e[0] - ax[0] * e[2], ax[0] * e[1] - ax[1] * e[0]};
						float p[3];
						for (int a = 0; a < 3; a++)
							p[a] = mid[a] + e[a] * cs + cr[a] * sn + ax[a] * dt + n[a] * way;
						ToWorld(s, p, w[k], true);
						w[k][2] -= drop;
					}
					// red and hot at first, its own colour after, then nothing; a glint as it turns
					const float red = Smooth((1.35f - t / 0.40f) * (0.80f + 0.2f * Gauss(far_ / 34)));
					const float hot = 0.8f * Clamp01(1 - t / 0.16f);
					float nw[3], see[3], e1[3], e2[3];
					for (int a = 0; a < 3; a++)
					{
						e1[a] = w[1][a] - w[0][a];
						e2[a] = w[2][a] - w[0][a];
						see[a] = eye[a] - w[0][a];
					}
					nw[0] = e1[1] * e2[2] - e1[2] * e2[1];
					nw[1] = e1[2] * e2[0] - e1[0] * e2[2];
					nw[2] = e1[0] * e2[1] - e1[1] * e2[0];
					const float facing = fabsf(Dot(nw, see)) / (sqrtf(Dot(nw, nw) * Dot(see, see)) + 0.001f);
					const float glint = 0.42f + 0.75f * powf(facing, 6) * Rand(id + 14) + 0.50f * (1 - facing);
					float c[3];
					for (int a = 0; a < 3; a++)
					{
						const float cool = kColour[s.colour][a] * (1 - red) + kRed[a] * red;
						const float warm = kHot[s.colour][a] * (1 - red) + kRedHot[a] * red;
						c[a] = cool * (1 - hot) + warm * hot;
					}
					const float k = s.strength * (kGain[s.colour] * (1 - red) + red) * glint * powf(fade, 1.15f) * (gone > 0 ? 1.0f : 0.8f) * (1 + hot * 0.4f);
					static const float tuv[3][2] = {{0, 0}, {1, 0}, {0, 1}};
					static const float quv[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
					static const int qi[6] = {0, 1, 2, 0, 2, 3};
					if (frame != last || have + 6 > 96)
					{
						if (have)
							out.Triangles(TEX_SHARD, last, v, have);
						have = 0;
						last = frame;
					}
					for (int m = 0; m < (cut ? 3 : 6); m++)
					{
						const int b = cut ? m : qi[m];
						Set(v[have++], w[b], cut ? tuv[b][0] : quv[b][0], cut ? tuv[b][1] : quv[b][1], c, k);
					}
				}
			}
	}
	if (have)
		out.Triangles(TEX_SHARD, last, v, have);

	// sparks, drawn out along their way, and the flash
	have = 0;
	static const float side[6][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}};
	const int sparks = s.detail > 0 ? 30 : 12;
	for (int i = 0; i < sparks; i++)
	{
		const int id = s.seed * 3 + i * 271 + 5;
		float pos[3], n[3], w[3], nw[3];
		Surface(s, Rand(id), Rand(id + 1) * 1.5f - 0.75f, pos, n);
		const float ends = 0.35f + 0.65f * Rand(id + 2), fade = Clamp01(1 - t / ends);
		if (fade <= 0)
			continue;
		const float fast = 70 + 150 * Rand(id + 3), way = fast * (1 - expf(-3.0f * t)) / 3.0f;
		for (int a = 0; a < 3; a++)
			pos[a] += n[a] * way;
		ToWorld(s, pos, w, true);
		ToWorld(s, n, nw, false);
		w[2] -= 90 * t * t * 0.5f + 0;
		nw[2] -= 90 * t / (fast * expf(-3.0f * t) + 20) * 0.5f;
		const float sx = Dot(nw, right), sy = Dot(nw, up);
		const float sl = sqrtf(sx * sx + sy * sy) + 0.001f;
		const float ux = sx / sl, uy = sy / sl, length = (1.4f + 5.0f * sl * expf(-2.4f * t)), wide = 0.85f;
		float c[3];
		for (int a = 0; a < 3; a++)
			c[a] = kHot[s.colour][a] * fade + kColour[s.colour][a] * (1 - fade);
		for (int m = 0; m < 6; m++)
		{
			const float l = side[m][0] * length, b = side[m][1] * wide;
			float p[3];
			for (int a = 0; a < 3; a++)
				p[a] = w[a] + right[a] * (ux * l - uy * b) + up[a] * (uy * l + ux * b);
			Set(v[have++], p, side[m][0] * 0.5f + 0.5f, side[m][1] * 0.5f + 0.5f, c, s.strength * fade * 1.3f);
		}
		if (have + 6 > 96)
		{
			out.Triangles(TEX_GLOW, 0, v, have);
			have = 0;
		}
	}
	if (have)
		out.Triangles(TEX_GLOW, 0, v, have);
	const float flash = Clamp01(1 - t / 0.20f);
	if (flash > 0)
	{
		for (int m = 0; m < 6; m++)
		{
			float p[3];
			const float size = s.half * (1.35f + 1.3f * (1 - flash));
			for (int a = 0; a < 3; a++)
				p[a] = s.mid[a] + (right[a] * side[m][0] * 0.80f + up[a] * side[m][1]) * size;
			Set(v[m], p, side[m][0] * 0.5f + 0.5f, side[m][1] * 0.5f + 0.5f, kHot[s.colour], s.strength * flash * flash * 0.62f);
		}
		out.Triangles(TEX_GLOW, 0, v, 6);
	}
}

// The whole shell, or its pieces once it is broken. right and up: the eye's
template <class Out>
void Draw(const Shell &s, const float *eye, const float *right, const float *up, Out &out)
{
	if (s.broken >= 0)
	{
		Break(s, eye, right, up, out);
		return;
	}
	if (s.up <= 0 || s.strength <= 0)
		return;

	const int kAround[3] = {14, 22, 32}, kRows[3] = {7, 11, 16};
	const int detail = s.detail < 0 ? 0 : s.detail > 2 ? 2 : s.detail;
	const int A = kAround[detail], R = kRows[detail];
	struct Point
	{
		float w[3], turn, tall; // the world, the share around, the length along the surface in tiles
		float rim, shown, wave, hit, red;
		bool back;
	};
	Point pt[17][33];
	Vtx v[2 * 33];

	const float redAll = RedAll(s);
	float hp[HITS][3], hn[HITS][3];
	for (int k = 0; k < s.hits; k++)
		HitPoint(s, s.hit[k], hp[k], hn[k]);

	const float tile = 2 * 3.14159265f * s.radius / 4;      // four tiles around
	const float tallTile = tile * 0.8660254f;               // the cells' rows lie closer than they are wide
	const float edge = -1.25f + 2.5f * Smooth(s.up);        // what lies over this height is not there yet
	const float rising = s.up < 1 ? 1.0f : 0.0f;
	const float low = s.left < 0.25f ? 1 - s.left / 0.25f : 0;
	// a shell with little left is uneven in time
	const float shake = low * (0.30f * (sinf(s.time * 31) * sinf(s.time * 17.3f) > 0.35f ? 1.0f : 0.0f) + 0.10f * sinf(s.time * 23));
	const float breath = 1 + 0.06f * sinf(s.time * 1.9f + s.seed) - shake + (s.recharging ? 0.16f + 0.16f * sinf(s.time * 4.2f) : 0);
	const float sweep = s.recharging ? fmodf(s.time * 0.75f, 1.0f) * 3.0f - 1.5f : fmodf(s.time * 0.27f + Rand(s.seed), 1.0f) * 6.0f - 2.0f;

	for (int j = 0; j <= R; j++)
	{
		const float high = -0.985f + 1.97f * j / R;
		for (int i = 0; i <= A; i++)
		{
			Point &p = pt[j][i];
			float pos[3], nrm[3], nw[3];
			Surface(s, (float)i / A, high, pos, nrm);
			ToWorld(s, pos, p.w, true);
			ToWorld(s, nrm, nw, false);
			const float see[3] = {eye[0] - p.w[0], eye[1] - p.w[1], eye[2] - p.w[2]};
			const float f = Dot(nw, see) / (sqrtf(Dot(see, see)) + 0.001f);
			p.back = f < 0 && !s.inside;
			const float g = 1 - fabsf(f);
			float clear = 1;
			p.rim = g * g * (0.35f + 0.65f * g);
			p.turn = (float)i / A;
			const float z = pos[2] / s.half; // -1 to 1
			p.tall = -pos[2] / tallTile;
			const float caps = Clamp01((1 - fabsf(high)) * 5.0f); // the cells run together at the ends: they fade there
			p.shown = Clamp01((edge - z) * 6) * (0.25f + 0.75f * caps);
			if (s.inside)
			{
				p.rim = 0.10f;
				clear = Smooth((0.80f + Dot(s.look, see) / (sqrtf(Dot(see, see)) + 0.001f)) / 0.34f); // 0 up to 37 degrees off the middle, 1 from 63
			}
			p.wave = Gauss((z - sweep) * (s.recharging ? 3.2f : 4.0f)) * (s.recharging ? 1.0f : 0.55f) + rising * 1.8f * Gauss((z - edge) * 6);
			p.hit = 0;
			p.red = redAll;
			for (int k = 0; k < s.hits; k++)
			{
				const float t = s.hit[k].age / HIT_TIME;
				if (t < 0 || t >= 1)
					continue;
				const float d[3] = {pos[0] - hp[k][0], pos[1] - hp[k][1], pos[2] - hp[k][2]};
				const float dist = sqrtf(Dot(d, d)), size = 0.75f + 0.5f * s.hit[k].power;
				const float ring = Gauss((dist - 64 * size * (1 - (1 - t) * (1 - t))) / 8.0f) * (1 - t);
				const float core = Gauss(dist / (17 * size)) * (1 - t) * (1 - t);
				p.hit += ring * 0.85f + core * 1.25f;
				const float near_ = Gauss(dist / (34 * size)) * (1 - t * t);
				p.red = p.red > near_ ? p.red : near_;
			}
			p.red = Smooth(p.red * 1.5f - 0.35f);
			if (p.hit > 1.6f)
				p.hit = 1.6f;
			if (s.inside) // a hit is seen nearer to the middle than the rest
				p.shown *= clear * 0.55f + (clear < 0.6f ? 0.4f * Clamp01(p.hit) * (0.25f + clear) : 0.0f);
		}
	}

	const float flow = s.time;
	const int passes = detail == 0 ? 2 : 3;
	for (int pass = 0; pass < passes; pass++)
		for (int j = 0; j < R; j++)
		{
			float most = 0;
			int n = 0;
			for (int i = 0; i <= A; i++)
				for (int b = 1; b >= 0; b--)
				{
					const Point &p = pt[j + b][i];
					float k, hot = 0, tu, tv;
					if (pass == 0) // energy
					{
						k = 0.045f + 1.05f * p.rim + 0.16f * p.wave + 0.42f * p.hit + redAll * 0.12f;
						hot = p.rim * p.rim * 0.55f;
						tu = p.turn * 3 + flow * 0.035f;
						tv = p.tall * 0.62f + flow * 0.11f;
					}
					else if (pass == 1) // cells
					{
						k = 0.085f + 0.42f * p.rim + 0.42f * p.wave + 0.75f * p.hit + redAll * 0.16f;
						hot = Clamp01(p.wave * 0.35f + p.hit * 0.5f + p.rim * 0.2f);
						tu = p.turn * 4;
						tv = p.tall;
					}
					else // insides
					{
						k = 0.022f + 0.17f * p.rim + 0.20f * p.wave + 0.60f * p.hit + redAll * 0.08f;
						hot = 0;
						tu = p.turn * 4;
						tv = p.tall;
					}
					k *= p.shown * s.strength * (kGain[s.colour] * (1 - p.red) + p.red) * breath * (p.back ? 0.38f : 1.0f);
					most = k > most ? k : most;
					float c[3];
					for (int a = 0; a < 3; a++)
					{
						const float cool = kColour[s.colour][a] * (1 - p.red) + kRed[a] * p.red;
						const float warm = kHot[s.colour][a] * (1 - p.red) + kRedHot[a] * p.red;
						c[a] = cool * (1 - hot) + warm * hot;
					}
					Set(v[n++], p.w, tu, tv, c, k);
				}
			if (most > 0.004f)
				out.Strip(pass == 0 ? TEX_PLASMA : TEX_HEX, pass == 2 ? 1 : 0, v, n);
		}

	// cracks: the stage by what is left, white where they are new
	if (s.left < CRACKS_AT && detail > 0)
	{
		const float worn = 1 - s.left / CRACKS_AT;
		int stage = (int)(worn * 4);
		stage = stage > 3 ? 3 : stage;
		const float part = 0.55f + 0.25f * worn + 0.45f * redAll + shake * 0.5f;
		for (int j = 0; j < R; j++)
		{
			int n = 0;
			for (int i = 0; i <= A; i++)
				for (int b = 1; b >= 0; b--)
				{
					const Point &p = pt[j + b][i];
					const float k = part * p.shown * s.strength * (p.back ? 0.25f : 0.85f) * (0.8f + 0.5f * p.rim + 0.5f * p.hit);
					float c[3];
					for (int a = 0; a < 3; a++)
					{
						const float red = Clamp01(p.red * 1.2f);
						c[a] = kHot[s.colour][a] * (1 - red) + kRedHot[a] * red;
					}
					Set(v[n++], p.w, p.turn * 2 + s.seed * 0.137f, p.tall * 0.577f + s.seed * 0.071f, c, k);
				}
			out.Strip(TEX_CRACK, stage, v, n);
		}
	}

	// the bursts
	for (int h = 0; h < s.hits; h++)
	{
		const float t = s.hit[h].age / (HIT_TIME * 0.62f);
		if (t < 0 || t >= 1 || s.up < 0.5f)
			continue;
		float at[3], n[3];
		ToWorld(s, hp[h], at, true);
		ToWorld(s, hn[h], n, false);
		// two directions that lie on the shell there
		float e1[3] = {n[1] * s.axis[2] - n[2] * s.axis[1], n[2] * s.axis[0] - n[0] * s.axis[2], n[0] * s.axis[1] - n[1] * s.axis[0]};
		float l = sqrtf(Dot(e1, e1));
		for (int a = 0; a < 3; a++)
			e1[a] = l > 0.05f ? e1[a] / l : s.front[a];
		const float e2[3] = {n[1] * e1[2] - n[2] * e1[1], n[2] * e1[0] - n[0] * e1[2], n[0] * e1[1] - n[1] * e1[0]};
		const float size = 17.0f * (0.75f + 0.5f * s.hit[h].power), turn = Rand(s.seed + (int)(s.hit[h].dir[0] * 97) + (int)(s.hit[h].dir[2] * 89)) * 6.28f;
		const float cs = cosf(turn) * size, sn = sinf(turn) * size;
		static const float side[6][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}};
		for (int m = 0; m < 6; m++)
		{
			const float x = side[m][0] * cs - side[m][1] * sn, y = side[m][0] * sn + side[m][1] * cs;
			float p[3];
			for (int a = 0; a < 3; a++)
				p[a] = at[a] + n[a] * 1.2f + e1[a] * x + e2[a] * y;
			float c[3];
			for (int a = 0; a < 3; a++)
				c[a] = kRedHot[a] * (1 - t * 0.7f) + kRed[a] * t * 0.7f;
			Set(v[m], p, side[m][0] * 0.5f + 0.5f, side[m][1] * 0.5f + 0.5f, c, s.strength * (1.1f - 0.4f * t));
		}
		out.Triangles(TEX_IMPACT, (int)(t * 7.999f), v, 6);
	}
}
} // namespace h9sh

#endif // H9_SHIELDING_CALC_H
