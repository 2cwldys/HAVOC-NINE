// ---- H9: a picture of a studio model, drawn on the CPU from its file ----------------------------------------------------------------------------
// For windows that show a thing the server names (the vehicle designer's chassis and looks): the model's bytes in, an RGBA picture out, so any
// model a host offers has its picture and none is shipped as a separate file. The pose is the bones' own rest, or the first frame's; body 0.
//
// The file comes from the server's list, so every index is checked before it is read: a broken model gives no picture, never a crash.
// Pure (no engine, no game): tests\render_vehdes_v2.cpp draws the shipped vehicles with it.
#pragma once

#include <math.h>
#include <stdint.h>
#include <string.h>
#include <algorithm>
#include <vector>

namespace h9mdlpic
{
struct View
{
	float yaw = 0.0f;   // degrees the camera stands round the model: 0 the model's nose to the left, seen from its left side
	float pitch = 0.0f; // degrees it looks down
	int skin = 0;
	float margin = 0.04f; // of the picture, on each side
};

// A model point in the picture, 0 to 1; what Draw used.
struct Map
{
	float right[3] = {}, up[3] = {}, mid[2] = {};
	float scale = 0.0f; // picture widths a unit
	float aspect = 1.0f; // width / height
	void Point(const float p[3], float& u, float& v) const
	{
		const float x = p[0] * right[0] + p[1] * right[1] + p[2] * right[2] - mid[0], y = p[0] * up[0] + p[1] * up[1] + p[2] * up[2] - mid[1];
		u = 0.5f + x * scale, v = 0.5f - y * scale * aspect;
	}
};

class Model
{
public:
	// The model's file, and its texture file (<name>t.mdl) when the model keeps its textures apart.
	bool Load(const uint8_t* data, size_t size, const uint8_t* tex = nullptr, size_t texSize = 0)
	{
		m_d.clear(), m_t.clear();
		if (!Good(data, size))
			return false;
		m_d.assign(data, data + size);
		if (I(m_d, 180) > 0 || !Good(tex, texSize))
			m_t = m_d;
		else
			m_t.assign(tex, tex + texSize);
		return Bones();
	}
	bool NeedsTextureFile() const { return !m_d.empty() && I(m_d, 180) == 0; }

	bool Draw(int w, int h, const View& view, std::vector<uint8_t>& rgba, Map* map = nullptr)
	{
		if (m_d.empty() || w < 8 || h < 8 || w > 1024 || h > 1024)
			return false;
		std::vector<Tri> tris;
		if (!Gather(view.skin, tris) || tris.empty())
			return false;
		const float a = view.yaw * 0.0174533f, b = view.pitch * 0.0174533f;
		// yaw 0: the camera on the model's left (+y), looking along -y; the nose (+x) points to the picture's left
		const float to[3] = {-sinf(a) * cosf(b), -cosf(a) * cosf(b), -sinf(b)};
		Map m;
		m.right[0] = -cosf(a), m.right[1] = sinf(a), m.right[2] = 0;
		m.up[0] = m.right[1] * to[2] - m.right[2] * to[1], m.up[1] = m.right[2] * to[0] - m.right[0] * to[2], m.up[2] = m.right[0] * to[1] - m.right[1] * to[0];
		if (m.up[2] < 0)
			for (float& u : m.up)
				u = -u;
		float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f};
		for (const Tri& t : tris)
			for (const Vert& v : t.v)
			{
				const float x = Dot(v.p, m.right), y = Dot(v.p, m.up);
				lo[0] = std::min(lo[0], x), hi[0] = std::max(hi[0], x), lo[1] = std::min(lo[1], y), hi[1] = std::max(hi[1], y);
			}
		const float sx = hi[0] - lo[0], sy = hi[1] - lo[1];
		if (!(sx > 0.01f) || !(sy > 0.01f) || sx > 1e6f || sy > 1e6f)
			return false;
		m.aspect = (float)w / h;
		m.scale = (1.0f - 2.0f * view.margin) / std::max(sx, sy * m.aspect);
		m.mid[0] = (lo[0] + hi[0]) / 2, m.mid[1] = (lo[1] + hi[1]) / 2;
		// twice the size, then averaged: the edges come out smooth
		const int W = w * 2, H = h * 2;
		std::vector<float> depth((size_t)W * H, 1e9f);
		std::vector<uint8_t> big((size_t)W * H * 4, 0);
		const float light[3] = {-to[0] * 0.55f + m.right[0] * -0.35f, -to[1] * 0.55f + m.right[1] * -0.35f, 0.76f};
		for (const Tri& t : tris)
			Raster(t, m, to, light, W, H, depth, big);
		rgba.assign((size_t)w * h * 4, 0);
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++)
			{
				int sum[4] = {};
				for (int k = 0; k < 4; k++)
				{
					const uint8_t* s = &big[((size_t)(y * 2 + (k >> 1)) * W + x * 2 + (k & 1)) * 4];
					if (s[3])
						sum[0] += s[0], sum[1] += s[1], sum[2] += s[2], sum[3]++;
				}
				uint8_t* o = &rgba[((size_t)y * w + x) * 4];
				if (sum[3])
					o[0] = (uint8_t)(sum[0] / sum[3]), o[1] = (uint8_t)(sum[1] / sum[3]), o[2] = (uint8_t)(sum[2] / sum[3]), o[3] = (uint8_t)(sum[3] * 255 / 4);
			}
		if (map)
			*map = m;
		return true;
	}

	int Skins() const { return m_t.empty() ? 0 : I(m_t, 196); }
	// A point fixed to a bone (an attachment), in the model's space; false past the last.
	bool Attachment(int i, float out[3]) const
	{
		if (m_d.empty() || i < 0 || i >= I(m_d, 212))
			return false;
		const int at = I(m_d, 216) + i * 88, bone = I(m_d, at + 36);
		if (!Room(m_d, at, 88) || bone < 0 || bone >= (int)m_bone.size())
			return false;
		const float p[3] = {F(m_d, at + 40), F(m_d, at + 44), F(m_d, at + 48)};
		Apply(m_bone[bone], p, out);
		return true;
	}

private:
	struct Vert { float p[3]; float s, t; float n[3]; };
	struct Tri { Vert v[3]; int tex; };
	struct Bone { float m[3][4]; };
	std::vector<uint8_t> m_d, m_t;
	std::vector<Bone> m_bone;

	static int I(const std::vector<uint8_t>& d, int at)
	{
		int v = 0;
		if (Room(d, at, 4))
			memcpy(&v, &d[at], 4);
		return v;
	}
	static float F(const std::vector<uint8_t>& d, int at)
	{
		float v = 0;
		if (Room(d, at, 4))
			memcpy(&v, &d[at], 4);
		return v == v && fabsf(v) < 1e7f ? v : 0.0f;
	}
	static int S(const std::vector<uint8_t>& d, int at)
	{
		int16_t v = 0;
		if (Room(d, at, 2))
			memcpy(&v, &d[at], 2);
		return v;
	}
	static bool Room(const std::vector<uint8_t>& d, int at, int n) { return at >= 0 && n >= 0 && (size_t)at + (size_t)n <= d.size(); }
	static bool Good(const uint8_t* d, size_t n)
	{
		int ver = 0;
		if (!d || n < 244 || n > 64u * 1024 * 1024 || 0 != memcmp(d, "IDST", 4))
			return false;
		memcpy(&ver, d + 4, 4);
		return ver == 10;
	}
	static float Dot(const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
	static void Apply(const Bone& b, const float p[3], float out[3])
	{
		for (int r = 0; r < 3; r++)
			out[r] = Dot(b.m[r], p) + b.m[r][3];
	}
	bool Bones()
	{
		const int n = I(m_d, 140), at = I(m_d, 144);
		m_bone.clear();
		if (n < 1 || n > 512 || !Room(m_d, at, n * 112))
			return m_d.clear(), false;
		for (int i = 0; i < n; i++)
		{
			const int o = at + i * 112, parent = I(m_d, o + 32);
			float v[6];
			for (int k = 0; k < 6; k++)
				v[k] = F(m_d, o + 64 + k * 4);
			const float sr = sinf(v[3]), cr = cosf(v[3]), sp = sinf(v[4]), cp = cosf(v[4]), sy = sinf(v[5]), cy = cosf(v[5]);
			Bone b = {{{cp * cy, sr * sp * cy - cr * sy, cr * sp * cy + sr * sy, v[0]}, {cp * sy, sr * sp * sy + cr * cy, cr * sp * sy - sr * cy, v[1]}, {-sp, sr * cp, cr * cp, v[2]}}};
			if (parent >= 0 && parent < i)
			{
				const Bone& a = m_bone[parent];
				Bone c;
				for (int r = 0; r < 3; r++)
					for (int k = 0; k < 4; k++)
						c.m[r][k] = a.m[r][0] * b.m[0][k] + a.m[r][1] * b.m[1][k] + a.m[r][2] * b.m[2][k] + (k == 3 ? a.m[r][3] : 0);
				b = c;
			}
			m_bone.push_back(b);
		}
		return true;
	}
	bool Gather(int skin, std::vector<Tri>& out) const
	{
		const int parts = I(m_d, 204), pat = I(m_d, 208);
		if (parts < 1 || parts > 64 || !Room(m_d, pat, parts * 76))
			return false;
		const int refs = I(m_t, 192), fams = I(m_t, 196), sat = I(m_t, 200);
		if (skin < 0 || skin >= fams)
			skin = 0;
		for (int p = 0; p < parts; p++)
		{
			const int mo = I(m_d, pat + p * 76 + 72); // body 0: the part's first model
			if (I(m_d, pat + p * 76 + 64) < 1 || !Room(m_d, mo, 112))
				continue;
			const int nv = I(m_d, mo + 80), vb = I(m_d, mo + 84), vi = I(m_d, mo + 88), nn = I(m_d, mo + 92), nb = I(m_d, mo + 96), ni = I(m_d, mo + 100);
			if (nv < 1 || nv > 65536 || nn < 0 || nn > 65536 || !Room(m_d, vb, nv) || !Room(m_d, vi, nv * 12) || !Room(m_d, nb, nn) || !Room(m_d, ni, nn * 12))
				continue;
			std::vector<float> pos((size_t)nv * 3), nor((size_t)nn * 3);
			for (int i = 0; i < nv; i++)
			{
				const float q[3] = {F(m_d, vi + i * 12), F(m_d, vi + i * 12 + 4), F(m_d, vi + i * 12 + 8)};
				const int b = m_d[vb + i];
				if (b < (int)m_bone.size())
					Apply(m_bone[b], q, &pos[(size_t)i * 3]);
			}
			for (int i = 0; i < nn; i++)
			{
				const float q[3] = {F(m_d, ni + i * 12), F(m_d, ni + i * 12 + 4), F(m_d, ni + i * 12 + 8)};
				const int b = m_d[nb + i];
				if (b < (int)m_bone.size())
					for (int r = 0; r < 3; r++)
						nor[(size_t)i * 3 + r] = Dot(m_bone[b].m[r], q);
			}
			const int meshes = I(m_d, mo + 72), mat = I(m_d, mo + 76);
			if (meshes < 1 || meshes > 1024 || !Room(m_d, mat, meshes * 20))
				continue;
			for (int k = 0; k < meshes; k++)
			{
				int at = I(m_d, mat + k * 20 + 4);
				const int ref = I(m_d, mat + k * 20 + 8);
				int tex = -1;
				if (ref >= 0 && ref < refs)
					tex = S(m_t, sat + (skin * refs + ref) * 2);
				while (Room(m_d, at, 2) && out.size() < 200000)
				{
					int n = S(m_d, at);
					at += 2;
					if (n == 0)
						break;
					const bool fan = n < 0;
					n = abs(n);
					if (!Room(m_d, at, n * 8))
						break;
					Vert v[3];
					for (int i = 0; i < n; i++, at += 8)
					{
						Vert c = {};
						const int a = S(m_d, at), b = S(m_d, at + 2);
						if (a >= 0 && a < nv)
							memcpy(c.p, &pos[(size_t)a * 3], 12);
						if (b >= 0 && b < nn)
							memcpy(c.n, &nor[(size_t)b * 3], 12);
						c.s = (float)S(m_d, at + 4), c.t = (float)S(m_d, at + 6);
						if (i < 2)
						{
							v[i] = c;
							continue;
						}
						v[2] = c;
						Tri t;
						t.tex = tex;
						t.v[0] = v[0], t.v[1] = v[1], t.v[2] = v[2];
						out.push_back(t);
						if (fan)
							v[1] = v[2];
						else if (i & 1)
							v[1] = v[2]; // a strip: every other triangle turns the other way; both faces are drawn, so only the edge matters
						else
							v[0] = v[2];
					}
				}
			}
		}
		return true;
	}
	void Raster(const Tri& t, const Map& m, const float to[3], const float light[3], int W, int H, std::vector<float>& depth, std::vector<uint8_t>& big) const
	{
		float x[3], y[3], z[3];
		for (int i = 0; i < 3; i++)
		{
			float u, v;
			m.Point(t.v[i].p, u, v);
			x[i] = u * W, y[i] = v * H, z[i] = Dot(t.v[i].p, to);
		}
		const float area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
		if (fabsf(area) < 1e-4f)
			return;
		int tw = 0, th = 0, ti = 0, flags = 0;
		if (t.tex >= 0 && t.tex < I(m_t, 180))
		{
			const int at = I(m_t, 184) + t.tex * 80;
			flags = I(m_t, at + 64), tw = I(m_t, at + 68), th = I(m_t, at + 72), ti = I(m_t, at + 76);
			if (tw < 1 || th < 1 || tw > 4096 || th > 4096 || !Room(m_t, ti, tw * th + 768))
				tw = 0;
		}
		if (flags & 0x20) // added light (a glow, a beam): not part of the thing
			return;
		const int x0 = std::max(0, (int)floorf(std::min({x[0], x[1], x[2]}))), x1 = std::min(W - 1, (int)ceilf(std::max({x[0], x[1], x[2]})));
		const int y0 = std::max(0, (int)floorf(std::min({y[0], y[1], y[2]}))), y1 = std::min(H - 1, (int)ceilf(std::max({y[0], y[1], y[2]})));
		const float len = sqrtf(Dot(light, light));
		for (int py = y0; py <= y1; py++)
			for (int px = x0; px <= x1; px++)
			{
				const float cx = px + 0.5f, cy = py + 0.5f;
				const float b1 = ((cx - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (cy - y[0])) / area;
				const float b2 = ((x[1] - x[0]) * (cy - y[0]) - (cx - x[0]) * (y[1] - y[0])) / area;
				const float b0 = 1.0f - b1 - b2;
				if (b0 < -1e-4f || b1 < -1e-4f || b2 < -1e-4f)
					continue;
				const float d = b0 * z[0] + b1 * z[1] + b2 * z[2];
				const size_t o = (size_t)py * W + px;
				if (d >= depth[o])
					continue;
				int c[3] = {150, 150, 150};
				if (tw)
				{
					int s = (int)floorf(b0 * t.v[0].s + b1 * t.v[1].s + b2 * t.v[2].s), q = (int)floorf(b0 * t.v[0].t + b1 * t.v[1].t + b2 * t.v[2].t);
					s = ((s % tw) + tw) % tw, q = ((q % th) + th) % th;
					const int idx = m_t[(size_t)ti + (size_t)q * tw + s];
					if ((flags & 0x40) && idx == 255)
						continue;
					const uint8_t* pal = &m_t[(size_t)ti + (size_t)tw * th + (size_t)idx * 3];
					c[0] = pal[0], c[1] = pal[1], c[2] = pal[2];
				}
				float n[3];
				for (int k = 0; k < 3; k++)
					n[k] = b0 * t.v[0].n[k] + b1 * t.v[1].n[k] + b2 * t.v[2].n[k];
				const float nl = sqrtf(Dot(n, n));
				const float lit = nl > 0.01f ? std::max(0.0f, Dot(n, light) / (nl * len)) : 0.5f;
				const float k = (flags & 0x4) ? 1.1f : 0.62f + 0.85f * lit;
				depth[o] = d;
				for (int i = 0; i < 3; i++)
					big[o * 4 + i] = (uint8_t)std::min(255.0f, c[i] * k + 6.0f);
				big[o * 4 + 3] = 255;
			}
	}
};
} // namespace h9mdlpic
// ---- end H9 model picture ------------------------------------------------------------------------------------------------------------------------
