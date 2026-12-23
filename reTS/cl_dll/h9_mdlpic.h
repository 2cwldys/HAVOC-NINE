// ---- H9: a picture of a studio model, drawn on the CPU from its file ----------------------------------------------------------------------------
// For windows that show a thing the server names (the vehicle designer's chassis and looks): the model's bytes in, an RGBA picture out, so any
// model a host offers has its picture and none is shipped as a separate file. The pose is the bones' own rest; Pose takes the first frame of a
// sequence instead (a soldier aiming), and HeldBy hangs a second model, a rifle, on the first one's bones. Body 0.
//
// The file comes from the server's list, so every index is checked before it is read: a broken model gives no picture, never a crash.
// Pure (no engine, no game): tests\render_vehdes_v2.cpp draws the shipped vehicles with it, tests\render_teamsel_v2.cpp soldiers.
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
	float upper = 0.0f;   // 0: all of it; else a figure: so much of its height from the top down fills the picture's height, its origin in the middle
	float gain = 1.0f;    // times the light
	bool shine = false;   // with its added-light skins (lit eyes, a visor) over what stands behind them, and its chrome ones as the game shines them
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

	bool Draw(int w, int h, const View& view, std::vector<uint8_t>& rgba, Map* map = nullptr, const Model* held = nullptr)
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
		if (view.upper > 0.0f)
		{
			const float tall = sy * view.upper / (1.0f - view.margin); // the margin above the head only
			m.scale = 1.0f / (tall * m.aspect);
			m.mid[0] = 0.0f, m.mid[1] = hi[1] + tall * view.margin - tall / 2;
		}
		if (held && !held->m_d.empty())
			held->Gather(0, tris);
		// twice the size, then averaged: the edges come out smooth
		const int W = w * 2, H = h * 2;
		std::vector<float> depth((size_t)W * H, 1e9f);
		std::vector<uint8_t> big((size_t)W * H * 4, 0);
		const float light[3] = {-to[0] * 0.55f + m.right[0] * -0.35f, -to[1] * 0.55f + m.right[1] * -0.35f, 0.76f};
		for (const Tri& t : tris)
			t.of->Raster(t, m, to, light, view, false, W, H, depth, big);
		for (size_t i = 0; i < tris.size() && view.shine; i++)
			tris[i].of->Raster(tris[i], m, to, light, view, true, W, H, depth, big);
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

	// Stands in the first frame of the first of these sequences the file has: between its two blends (aiming down and up) at `blend`. False when it
	// has none of them (or keeps it in a file of its own): the bones' rest stays.
	bool Pose(const char* const* names, int n, float blend)
	{
		const int seqs = I(m_d, 164), at = I(m_d, 168);
		if (m_d.empty() || seqs < 1 || seqs > 4096 || !Room(m_d, at, seqs * 176))
			return false;
		for (int k = 0; k < n; k++)
			for (int i = 0; i < seqs; i++)
			{
				const int o = at + i * 176;
				if (0 != strncmp((const char*)&m_d[o], names[k], 32) || I(m_d, o + 156) != 0 || I(m_d, o + 56) < 1)
					continue;
				return Bones(I(m_d, o + 124), I(m_d, o + 120) > 1 ? 2 : 1, blend);
			}
		return false;
	}
	// Hangs this model on another's bones: each bone of the same name takes its place there, the rest follow their parents; one with neither goes to
	// the right hand. False when it has no hand to go to.
	bool HeldBy(const Model& body)
	{
		if (m_d.empty() || body.m_bone.empty())
			return false;
		static const char* const hands[] = {"Bip01 DX Mano", "Bip01 R Hand"};
		int hand = -1;
		for (const char* h : hands)
			hand = hand < 0 ? body.BoneNamed(h) : hand;
		const int at = I(m_d, 144);
		for (size_t i = 0; i < m_bone.size(); i++)
		{
			const int o = at + (int)i * 112, parent = I(m_d, o + 32);
			char name[33] = {};
			memcpy(name, &m_d[o], 32);
			const int same = body.BoneNamed(name);
			if (same < 0 && !(parent >= 0 && parent < (int)i) && hand < 0)
				return false;
			float v[6];
			for (int k = 0; k < 6; k++)
				v[k] = F(m_d, o + 64 + k * 4);
			m_bone[i] = same >= 0 ? body.m_bone[same] : (parent >= 0 && parent < (int)i ? Join(m_bone[parent], Local(v, v)) : body.m_bone[hand]);
		}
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
	struct Tri { Vert v[3]; int tex; const Model* of; };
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
	int BoneNamed(const char* name) const
	{
		const int at = I(m_d, 144);
		for (size_t i = 0; i < m_bone.size() && name[0]; i++)
			if (0 == strncmp((const char*)&m_d[at + (int)i * 112], name, 32))
				return (int)i;
		return -1;
	}
	static void Quat(const float a[3], float q[4])
	{
		const float sr = sinf(a[0] / 2), cr = cosf(a[0] / 2), sp = sinf(a[1] / 2), cp = cosf(a[1] / 2), sy = sinf(a[2] / 2), cy = cosf(a[2] / 2);
		q[0] = sr * cp * cy - cr * sp * sy, q[1] = cr * sp * cy + sr * cp * sy, q[2] = cr * cp * sy - sr * sp * cy, q[3] = cr * cp * cy + sr * sp * sy;
	}
	// a bone in its parent from its place and turn (x, y, z, then the three angles), between two of them at t
	static Bone Local(const float a[6], const float b[6], float t = 0.0f)
	{
		float p[4], q[4], dot = 0, len = 0;
		Quat(a + 3, p), Quat(b + 3, q);
		for (int k = 0; k < 4; k++)
			dot += p[k] * q[k];
		for (int k = 0; k < 4; k++)
		{
			p[k] = p[k] * (1.0f - t) + (dot < 0 ? -q[k] : q[k]) * t; // the two are close: the straight way between them will do
			len += p[k] * p[k];
		}
		len = len > 1e-12f ? 1.0f / sqrtf(len) : 0.0f;
		const float x = p[0] * len, y = p[1] * len, z = p[2] * len, w = p[3] * len;
		auto at = [&](int k) { return a[k] + (b[k] - a[k]) * t; };
		return {{{1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w), at(0)}, {2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w), at(1)},
			{2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y), at(2)}}};
	}
	static Bone Join(const Bone& a, const Bone& b)
	{
		Bone c;
		for (int r = 0; r < 3; r++)
			for (int k = 0; k < 4; k++)
				c.m[r][k] = a.m[r][0] * b.m[0][k] + a.m[r][1] * b.m[1][k] + a.m[r][2] * b.m[2][k] + (k == 3 ? a.m[r][3] : 0);
		return c;
	}
	// The first frame's value of one of a bone's six, from its run of (valid, total, values).
	float First(int anim, int k) const
	{
		const int off = Room(m_d, anim + k * 2, 2) ? (uint16_t)S(m_d, anim + k * 2) : 0;
		return off && Room(m_d, anim + off, 4) && m_d[anim + off] > 0 ? (float)S(m_d, anim + off + 2) : 0.0f;
	}
	// The bones, at rest, or in the first frame of the animation at `anim` (one run of a bone, 12 bytes each, a blend).
	bool Bones(int anim = 0, int blends = 1, float blend = 0.0f)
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
			float u[6];
			memcpy(u, v, sizeof(u));
			for (int k = 0; k < 6 && anim > 0; k++)
			{
				const float scale = F(m_d, o + 88 + k * 4);
				u[k] = v[k] + (blends > 1 ? First(anim + (n + i) * 12, k) : First(anim + i * 12, k)) * scale;
				v[k] += First(anim + i * 12, k) * scale;
			}
			const Bone b = Local(v, u, blend);
			m_bone.push_back(parent >= 0 && parent < i ? Join(m_bone[parent], b) : b);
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
						t.tex = tex, t.of = this;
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
	void Raster(const Tri& t, const Map& m, const float to[3], const float light[3], const View& view, bool added, int W, int H, std::vector<float>& depth, std::vector<uint8_t>& big) const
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
		if (((flags & 0x20) != 0) != added) // added light (a glow, a beam) is not part of the thing: only where it is asked for, after the rest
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
				if (d >= depth[o] + (added ? 0.05f : 0.0f) || (added && !big[o * 4 + 3]))
					continue;
				int c[3] = {150, 150, 150};
				if (tw)
				{
					float fs = b0 * t.v[0].s + b1 * t.v[1].s + b2 * t.v[2].s, ft = b0 * t.v[0].t + b1 * t.v[1].t + b2 * t.v[2].t;
					if ((flags & 0x2) && view.shine) // chrome: the skin lies where the surface looks, not where it is
					{
						float n[3];
						for (int k = 0; k < 3; k++)
							n[k] = b0 * t.v[0].n[k] + b1 * t.v[1].n[k] + b2 * t.v[2].n[k];
						const float nl = std::max(0.01f, sqrtf(Dot(n, n)));
						fs = (Dot(n, m.right) / nl + 1.0f) * 0.5f * (tw - 1), ft = (1.0f - Dot(n, m.up) / nl) * 0.5f * (th - 1);
					}
					int s = (int)floorf(fs), q = (int)floorf(ft);
					s = ((s % tw) + tw) % tw, q = ((q % th) + th) % th;
					const int idx = m_t[(size_t)ti + (size_t)q * tw + s];
					if ((flags & 0x40) && idx == 255)
						continue;
					const uint8_t* pal = &m_t[(size_t)ti + (size_t)tw * th + (size_t)idx * 3];
					c[0] = pal[0], c[1] = pal[1], c[2] = pal[2];
				}
				if (added)
				{
					for (int i = 0; i < 3; i++)
						big[o * 4 + i] = (uint8_t)std::min(255, big[o * 4 + i] + c[i]);
					continue;
				}
				float n[3];
				for (int k = 0; k < 3; k++)
					n[k] = b0 * t.v[0].n[k] + b1 * t.v[1].n[k] + b2 * t.v[2].n[k];
				const float nl = sqrtf(Dot(n, n));
				const float lit = nl > 0.01f ? std::max(0.0f, Dot(n, light) / (nl * len)) : 0.5f;
				const float k = ((flags & 0x4) ? 1.1f : 0.62f + 0.85f * lit) * view.gain;
				depth[o] = d;
				for (int i = 0; i < 3; i++)
					big[o * 4 + i] = (uint8_t)std::min(255.0f, c[i] * k + 6.0f);
				big[o * 4 + 3] = 255;
			}
	}
};
} // namespace h9mdlpic
// ---- end H9 model picture ------------------------------------------------------------------------------------------------------------------------
