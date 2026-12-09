// The combat shielding drawn without the game: the client's own geometry (reTS/cl_dll/h9_shielding_calc.h) and its own sprites, added to a picture
// that has a depth for every dot, as the engine adds them (every pass clamped to 255, hidden by what stands before it, hiding nothing itself).
// Built to WebAssembly by build.cmd; preview.mjs runs it.
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "../../reTS/cl_dll/h9_shielding_calc.h"

#define EXPORT extern "C" __attribute__((used))

struct Picture
{
	int w, h;
	std::vector<unsigned char> px;
	std::vector<std::vector<float>> mip; // each half the size of the one before
};

static std::vector<Picture> s_tex[h9sh::TEX_COUNT];
static int s_w, s_h;
static float *s_rgb, *s_depth;
static float s_eye[3], s_right[3], s_up[3], s_fwd[3], s_scale;
static int s_tris, s_verts, s_calls;

struct Dot3
{
	float x, y, w, u, v, c[3];
};

static float Sample(const Picture &p, float u, float v, float lod)
{
	int m = (int)(lod + 0.5f);
	m = m < 0 ? 0 : m >= (int)p.mip.size() ? (int)p.mip.size() - 1 : m;
	const int w = p.w >> m ? p.w >> m : 1, h = p.h >> m ? p.h >> m : 1;
	const float *px = &p.mip[m][0];
	float x = u * w - 0.5f, y = v * h - 0.5f;
	const int x0 = (int)floorf(x), y0 = (int)floorf(y);
	const float fx = x - x0, fy = y - y0;
	const int xa = ((x0 % w) + w) % w, xb = (xa + 1) % w, ya = ((y0 % h) + h) % h, yb = (ya + 1) % h;
	return (px[ya * w + xa] * (1 - fx) + px[ya * w + xb] * fx) * (1 - fy) + (px[yb * w + xa] * (1 - fx) + px[yb * w + xb] * fx) * fy;
}

static void Fill(const Picture &p, const Dot3 &a, const Dot3 &b, const Dot3 &c)
{
	const float area = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y);
	if (fabsf(area) < 1e-6f)
		return;
	const float uva = fabsf((b.u / b.w - a.u / a.w) * (c.v / c.w - a.v / a.w) - (c.u / c.w - a.u / a.w) * (b.v / b.w - a.v / a.w)) * p.w * p.h;
	const float lod = 0.5f * log2f(uva / fabsf(area) + 1e-6f);
	int x0 = (int)floorf(fminf(a.x, fminf(b.x, c.x))), x1 = (int)ceilf(fmaxf(a.x, fmaxf(b.x, c.x)));
	int y0 = (int)floorf(fminf(a.y, fminf(b.y, c.y))), y1 = (int)ceilf(fmaxf(a.y, fmaxf(b.y, c.y)));
	x0 = x0 < 0 ? 0 : x0;
	y0 = y0 < 0 ? 0 : y0;
	x1 = x1 >= s_w ? s_w - 1 : x1;
	y1 = y1 >= s_h ? s_h - 1 : y1;
	const bool flip = area < 0;
	for (int y = y0; y <= y1; y++)
		for (int x = x0; x <= x1; x++)
		{
			const float px = x + 0.5f, py = y + 0.5f;
			float wa = (b.x - px) * (c.y - py) - (c.x - px) * (b.y - py);
			float wb = (c.x - px) * (a.y - py) - (a.x - px) * (c.y - py);
			float wc = area - wa - wb;
			if (flip ? (wa > 0 || wb > 0 || wc > 0) : (wa < 0 || wb < 0 || wc < 0))
				continue;
			// a dot on the line between two triangles belongs to one of them
			if (wa == 0 || wb == 0 || wc == 0)
				if (flip)
					continue;
			wa /= area;
			wb /= area;
			wc /= area;
			const float w = wa * a.w + wb * b.w + wc * c.w;
			if (1 / w >= s_depth[y * s_w + x])
				continue;
			const float t = Sample(p, (wa * a.u + wb * b.u + wc * c.u) / w, (wa * a.v + wb * b.v + wc * c.v) / w, lod);
			float *o = s_rgb + (y * s_w + x) * 3;
			for (int k = 0; k < 3; k++)
			{
				const float add = (wa * a.c[k] + wb * b.c[k] + wc * c.c[k]) / w * t * 255;
				o[k] = o[k] + add > 255 ? 255 : o[k] + add;
			}
		}
}

struct Painter
{
	// cut off nearer than 4 units, as the engine's eye does
	void One(const Picture &p, const h9sh::Vtx &a, const h9sh::Vtx &b, const h9sh::Vtx &c)
	{
		struct V
		{
			float x, y, z, u, v, c[3];
		} in[3], cut[4];
		const h9sh::Vtx *src[3] = {&a, &b, &c};
		for (int i = 0; i < 3; i++)
		{
			const float d[3] = {src[i]->p[0] - s_eye[0], src[i]->p[1] - s_eye[1], src[i]->p[2] - s_eye[2]};
			in[i] = {h9sh::Dot(d, s_right), h9sh::Dot(d, s_up), h9sh::Dot(d, s_fwd), src[i]->u, src[i]->v, {src[i]->c[0], src[i]->c[1], src[i]->c[2]}};
		}
		int n = 0;
		for (int i = 0; i < 3; i++)
		{
			const V &A = in[i], &B = in[(i + 1) % 3];
			if (A.z >= 4)
				cut[n++] = A;
			if ((A.z >= 4) != (B.z >= 4))
			{
				const float k = (4 - A.z) / (B.z - A.z);
				V o;
				for (int f = 0; f < 8; f++)
					((float *)&o)[f] = ((const float *)&A)[f] + (((const float *)&B)[f] - ((const float *)&A)[f]) * k;
				cut[n++] = o;
			}
		}
		Dot3 q[4];
		for (int i = 0; i < n; i++)
		{
			const float w = 1 / cut[i].z;
			q[i] = {s_w * 0.5f + cut[i].x * s_scale * w, s_h * 0.5f - cut[i].y * s_scale * w, w, cut[i].u * w, cut[i].v * w, {cut[i].c[0] * w, cut[i].c[1] * w, cut[i].c[2] * w}};
		}
		for (int i = 1; i + 1 < n; i++)
			Fill(p, q[0], q[i], q[i + 1]);
		s_tris++;
	}
	void Strip(int tex, int frame, const h9sh::Vtx *v, int n)
	{
		s_calls++;
		s_verts += n;
		for (int i = 0; i + 2 < n; i++)
			One(s_tex[tex][frame], v[i], v[i + 1], v[i + 2]);
	}
	void Triangles(int tex, int frame, const h9sh::Vtx *v, int n)
	{
		s_calls++;
		s_verts += n;
		for (int i = 0; i + 2 < n; i += 3)
			One(s_tex[tex][frame], v[i], v[i + 1], v[i + 2]);
	}
};

EXPORT void *Alloc(int n) { return malloc(n); }

EXPORT void Texture(int tex, int w, int h, const unsigned char *px)
{
	Picture p;
	p.w = w;
	p.h = h;
	std::vector<float> m(w * h);
	for (int i = 0; i < w * h; i++)
		m[i] = px[i] / 255.0f;
	p.mip.push_back(m);
	for (int cw = w, ch = h; cw > 1 && ch > 1; cw /= 2, ch /= 2)
	{
		std::vector<float> s((cw / 2) * (ch / 2));
		const std::vector<float> &l = p.mip.back();
		for (int y = 0; y < ch / 2; y++)
			for (int x = 0; x < cw / 2; x++)
				s[y * (cw / 2) + x] = (l[2 * y * cw + 2 * x] + l[2 * y * cw + 2 * x + 1] + l[(2 * y + 1) * cw + 2 * x] + l[(2 * y + 1) * cw + 2 * x + 1]) / 4;
		p.mip.push_back(s);
	}
	s_tex[tex].push_back(p);
}

EXPORT void Target(int w, int h, float *rgb, float *depth, const float *cam)
{
	s_w = w;
	s_h = h;
	s_rgb = rgb;
	s_depth = depth;
	memcpy(s_eye, cam, 12);
	memcpy(s_right, cam + 3, 12);
	memcpy(s_up, cam + 6, 12);
	memcpy(s_fwd, cam + 9, 12);
	s_scale = cam[12];
}

// in: the bones' places (x y z each). out: mid, axis, radius, half
EXPORT void Fit(const float *bones, int n, float *out) { h9sh::Fit(bones, 3, n, out, out + 3, out[6], out[7]); }

// a: a shell as Fit leaves it, then the wearer's eye: his own in first person
EXPORT void Own(float *a) { h9sh::Contain(a, a + 3, a[6], a[7], a + 8, 13); }
// out: front, side
EXPORT void Across(const float *axis, float yaw, float *out) { h9sh::Across(axis, yaw, out, out + 3); }

// a: mid 3, axis 3, front 3, side 3, radius, half, colour, up, left, recharging, broken, time, seed, strength, detail, inside, look 3, hits, then dir 3, age, power each
EXPORT int Draw(const float *a)
{
	h9sh::Shell s;
	memset(&s, 0, sizeof(s));
	memcpy(s.mid, a, 12 * 4);
	s.radius = a[12];
	s.half = a[13];
	s.colour = (int)a[14];
	s.up = a[15];
	s.left = a[16];
	s.recharging = a[17] != 0;
	s.broken = a[18];
	s.time = a[19];
	s.seed = (int)a[20];
	s.strength = a[21];
	s.detail = (int)a[22];
	s.inside = a[23] != 0;
	memcpy(s.look, a + 24, 12);
	s.hits = (int)a[27];
	for (int i = 0; i < s.hits; i++)
		memcpy(&s.hit[i], a + 28 + i * 5, 20);
	s_tris = s_verts = s_calls = 0;
	Painter p;
	h9sh::Draw(s, s_eye, s_right, s_up, p);
	return s_verts;
}
EXPORT int Tris() { return s_tris; }
EXPORT int Calls() { return s_calls; }
