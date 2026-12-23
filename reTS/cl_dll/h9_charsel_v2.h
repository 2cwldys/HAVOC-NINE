// ---- Roleplay's and Adventure's character screen in the new look (cl_h9_arp_ui 1) ---------------------------------------------------------
// The same screen as ms\ms_charsel.cpp draws: the same places, words, buttons, keys and rules (ms_charsel_calc.h's Model, Ui, HitTest). Here is
// only where everything stands (BuildLayout2 fills the same Layout, so the clicks and the figures follow it), the room behind the figures
// (Room: dark, violet, the floor with its lines, a pedestal each, a beam on the one picked) and the words and buttons over them (Front).
// One line is new, asked for by the owner: "Local characters" where the account stands when the server sent none.
// Pure, as h9_cmdui.h: the engine draws Room behind the figures with its own Gfx (ms_charsel.cpp's FarGfx), tests\render_charsel_v2.cpp over a picture.
#pragma once

#include "h9_arpkit_v2.h"
#include "ms/ms_charsel_calc.h"

namespace charselv2
{
using namespace arpkit;
namespace ms = mscharsel;

// The reference's 1920 x 1080 put in the middle of the screen, no wider than a 4:3 one's height allows
struct Geo
{
	float g, ox, oy;
	Geo(int W, int H)
	{
		g = fminf(H / 1080.0f, W / 1440.0f);
		ox = W * 0.5f;
		oy = (H - 1080 * g) * 0.5f;
	}
	int X(float fromMid) const { return (int)floorf(ox + fromMid * g + 0.5f); }
	int Y(float y) const { return (int)floorf(oy + y * g + 0.5f); }
	int L(float v) const { return (int)floorf(v * g + 0.5f); }
};

// What of a card's height is the figure's and what the words'
struct CardForm
{
	float y, h, plate; // the card, and where its words' ground begins, from y
};
inline CardForm FormOf(const ms::Model& md, float cw, float g)
{
	if (md.page == ms::PAGE_SLOTS)
		return {186, 690, cw >= 300 ? 570.0f : 560.0f};
	if (ms::ClassPage(md))
		return {228, 672, g < 0.62f ? 372.0f : 452.0f}; // on a small screen the words need more of it
	return {228, 672, 552};
}

// ms_charsel_calc.h's Layout for the new look: n cards side by side, as many as the server says, few of them wide, eight still beside each other
inline ms::Layout BuildLayout2(const ms::Model& md, int W, int H, bool leave)
{
	ms::Layout L;
	memset(&L, 0, sizeof(L));
	const Geo q(W, H);
	const bool slots = md.page == ms::PAGE_SLOTS;
	int n = ms::Columns(md);
	n = n < 1 ? 1 : (n > ms::SLOTS ? ms::SLOTS : n);
	L.W = W, L.H = H;
	const float gap = n <= 5 ? 28.0f : 12.0f, room = fminf(W / q.g, 1920.0f) - 160 - (n - 1) * gap;
	const float most = slots ? 400.0f : (ms::ClassPage(md) ? 470.0f : 380.0f), cw = fminf(most, room / n);
	const CardForm f = FormOf(md, cw, q.g);
	const float foot = f.y + f.plate - (cw >= 300 ? 46 : 34);
	const float tall = fminf(slots ? (cw >= 300 ? 486.0f : 400.0f) : foot - f.y - 20, cw * 1.95f);
	L.scale = fminf(1.0f, cw / 330.0f);
	L.base = q.Y(foot);
	const float x0 = -(n * cw + (n - 1) * gap) * 0.5f;
	for (int i = 0; i < n; i++)
	{
		const int x = q.X(x0 + i * (cw + gap)), r = q.X(x0 + i * (cw + gap) + cw);
		L.col[i] = {x, q.Y(f.y), r - x, q.L(f.h)};
		L.fig[i] = {x, L.base + q.L(7 * L.scale) - q.L(tall), r - x, q.L(tall)};
	}
	const float by = 930, bh = 62, bg = 18;
	auto row = [&](const float* w, ms::Rect* const* out, int count) {
		float all = -bg;
		for (int i = 0; i < count; i++)
			all += w[i] + bg;
		float x = -all * 0.5f;
		for (int i = 0; i < count; x += w[i] + bg, i++)
			*out[i] = {q.X(x), q.Y(by), q.L(w[i]), q.L(bh)};
	};
	if (slots && leave)
	{
		const float w[4] = {240, 200, 300, 230};
		ms::Rect* const o[4] = {&L.ok, &L.delBtn, &L.leave, &L.back};
		row(w, o, 4);
	}
	else if (slots)
	{
		const float w[3] = {240, 200, 230};
		ms::Rect* const o[3] = {&L.ok, &L.delBtn, &L.back};
		row(w, o, 3);
	}
	else
	{
		const float w[2] = {260, 220};
		ms::Rect* const o[2] = {&L.ok, &L.back};
		row(w, o, 2);
	}
	L.nameBox = {q.X(-310), q.Y(148), q.L(620), q.L(56)};
	const float qh = 214, qy = (1080 - qh) * 0.5f - 20;
	L.confirm = {q.X(-300), q.Y(qy), q.L(600), q.L(qh)};
	L.yes = {q.X(-268), q.Y(qy + qh - 80), q.L(258), q.L(50)};
	L.no = {q.X(10), L.yes.y, L.yes.w, L.yes.h};
	return L;
}

// ---- behind the figures ----------------------------------------------------------------------------------------------------------------------
struct Room
{
	Ui& ui;
	std::vector<Vtx> v;
	explicit Room(Ui& u) : ui(u) {}

	static int A(float f) { return f <= 0 ? 0 : (f >= 1 ? 255 : (int)(f * 255 + 0.5f)); }
	void Corner(float x, float y, Rgb c, int a) { v.push_back({x + 0.03f, y + 0.03f, 0, 0, c.r, c.g, c.b, (uint8_t)a}); }
	void Four(const Pt* p, const Rgb* c, const int* a)
	{
		static const int k[6] = {0, 1, 2, 0, 2, 3};
		for (int i : k)
			Corner(p[i].x, p[i].y, c[i], a[i]);
	}
	void Send(bool add)
	{
		if (!v.empty())
			ui.G().Tris(0, v.data(), (int)v.size(), add);
		v.clear();
	}
	// light over a rectangle, as strong at each corner of its grid as f says there (0 to 1, both ways)
	template <typename F>
	void Field(float x, float y, float w, float h, int nx, int ny, Rgb c, F f)
	{
		const Rgb cc[4] = {c, c, c, c};
		for (int j = 0; j < ny; j++)
			for (int i = 0; i < nx; i++)
			{
				const float u0 = (float)i / nx, u1 = (float)(i + 1) / nx, t0 = (float)j / ny, t1 = (float)(j + 1) / ny;
				const Pt p[4] = {{x + u0 * w, y + t0 * h}, {x + u1 * w, y + t0 * h}, {x + u1 * w, y + t1 * h}, {x + u0 * w, y + t1 * h}};
				const int a[4] = {A(f(u0, t0)), A(f(u1, t0)), A(f(u1, t1)), A(f(u0, t1))};
				if (a[0] | a[1] | a[2] | a[3])
					Four(p, cc, a);
			}
		Send(true);
	}
	// a soft round of light (or of dark), full in its middle, gone at rx, ry
	void Soft(float cx, float cy, float rx, float ry, Rgb c, float most, float power, bool add = true)
	{
		const int seg = 24, rings = 4;
		const Rgb cc[4] = {c, c, c, c};
		for (int j = 0; j < rings; j++)
		{
			const float d0 = (float)j / rings, d1 = (float)(j + 1) / rings;
			const int a0 = A(most * powf(1 - d0, power)), a1 = A(most * powf(1 - d1, power));
			for (int i = 0; i < seg; i++)
			{
				const float t0 = i * 6.2831853f / seg, t1 = (i + 1) * 6.2831853f / seg;
				const Pt p[4] = {{cx + cosf(t0) * rx * d0, cy + sinf(t0) * ry * d0}, {cx + cosf(t0) * rx * d1, cy + sinf(t0) * ry * d1},
					{cx + cosf(t1) * rx * d1, cy + sinf(t1) * ry * d1}, {cx + cosf(t1) * rx * d0, cy + sinf(t1) * ry * d0}};
				const int a[4] = {a0, a1, a1, a0};
				if (j == 0)
					Corner(p[0].x, p[0].y, c, a0), Corner(p[1].x, p[1].y, c, a1), Corner(p[2].x, p[2].y, c, a1);
				else
					Four(p, cc, a);
			}
		}
		Send(add);
	}
	static float Fall(float d, float power) { return d >= 1 ? 0 : powf(1 - (d < 0 ? 0 : d), power); }
	static Rgb Lit(Rgb a, Rgb add, float t)
	{
		auto one = [&](int x, int y) { const float s = x + y * t; return (uint8_t)(s > 255 ? 255 : s); };
		return {one(a.r, add.r), one(a.g, add.g), one(a.b, add.b)};
	}
	int Ring(Pt* p, float cx, float cy, float rx, float ry, int n)
	{
		for (int i = 0; i < n; i++)
			p[i] = {cx + cosf(i * 6.2831853f / n) * rx, cy + sinf(i * 6.2831853f / n) * ry};
		return n;
	}

	void Pedestal(float cx, float base, float k, bool on, bool dead)
	{
		const float rx = 132 * k, ry = 21 * k, deep = 15 * k;
		Soft(cx, base + deep + 4 * k, rx * 1.35f, ry * 2.0f, BLACK, 0.75f, 1.0f, false); // its shadow
		if (on)
			Soft(cx, base + deep, rx * 2.4f, ry * 4.2f, {150, 62, 40}, 1.0f, 1.7f); // and its light on the floor
		// the side: a strip from left to right, lit from the left
		const Rgb side = on ? Rgb{66, 38, 104} : Rgb{38, 25, 60};
		const int n = 24;
		auto shade = [&](float x) {
			const float s = 0.45f + 0.55f * fmaxf(0.0f, 1 - fabsf(x + rx * 0.35f) / (rx * 1.35f));
			return Rgb{(uint8_t)(side.r * s), (uint8_t)(side.g * s), (uint8_t)(side.b * s)};
		};
		const int full[4] = {255, 255, 255, 255};
		for (int i = 0; i < n; i++)
		{
			const float t0 = 3.1415927f * (1 - (float)i / n), t1 = 3.1415927f * (1 - (float)(i + 1) / n), x0 = cosf(t0) * rx, x1 = cosf(t1) * rx;
			const Pt p[4] = {{cx + x0, base}, {cx + x1, base}, {cx + x1, base + deep + sinf(t1) * ry}, {cx + x0, base + deep + sinf(t0) * ry}};
			const Rgb c[4] = {shade(x0), shade(x1), shade(x1), shade(x0)};
			Four(p, c, full);
		}
		Send(false);
		Pt e[64];
		for (int i = 0; i <= n; i++)
			e[i] = {cx + cosf(3.1415927f * i / n) * rx, base + deep + sinf(3.1415927f * i / n) * ry};
		ui.Stroke(e, n + 1, fmaxf(1.2f, 1.8f * k), on ? Rgb{216, 108, 144} : Rgb{82, 55, 130}, 255); // its lower rim
		// the top, brighter to its middle
		const Rgb low = on ? Rgb{58, 36, 92} : Rgb{30, 20, 48}, up = on ? Rgb{90, 60, 100} : Rgb{28, 19, 44}, mid = Lit(low, up, 1), rim = Lit(low, up, 0.12f);
		const int m = 48;
		Ring(e, cx, base, rx, ry, m);
		for (int i = 0; i < m; i++)
			Corner(cx, base, mid, 255), Corner(e[i].x, e[i].y, rim, 255), Corner(e[(i + 1) % m].x, e[(i + 1) % m].y, rim, 255);
		Send(false);
		const Rgb ring = on ? Rgb{255, 96, 34} : (dead ? Rgb{60, 46, 88} : Rgb{140, 96, 206});
		if (on)
			ui.Glow(e, m, {255, 90, 30}, 120, 16 * k);
		ui.Outline(e, m, fmaxf(1.4f, (on ? 3.4f : 2.4f) * k), ring, 255);
		Ring(e, cx, base, rx * 0.74f, ry * 0.74f, m);
		ui.Outline(e, m, fmaxf(1.0f, 1.4f * k), ring, 97);
	}

	// the beam on the one picked, from the card's top down to its pedestal
	void Beam(float cx, float top, float base, float k, float g)
	{
		const float rx = 132 * k, ry = 21 * k;
		const int nx = 12, ny = 10;
		for (int pass = 0; pass < 2; pass++)
		{
			const Rgb c = pass ? Rgb{38, 26, 34} : Rgb{112, 70, 150};
			const Rgb cc[4] = {c, c, c, c};
			auto at = [&](int i, int j, Pt& p, int& a) {
				const float f = (float)j / ny, half = 100 * k + (rx * 1.12f - 100 * k) * f, e = -1 + 2.0f * i / nx, x = e * half;
				float b = 1 - fabsf(e);
				b = b * b * (3 - 2 * b);
				float y = top + (base - top) * f;
				if (j == ny)
					y += ry * sqrtf(fmaxf(0.0f, 1 - (x / rx) * (x / rx))); // it ends on the pedestal's front edge
				p = {cx + x, y};
				a = A((pass ? b * b * b : b) * fminf(1.0f, (y - top) / (90 * g)) * (1 - 0.55f * f));
			};
			for (int j = 0; j < ny; j++)
				for (int i = 0; i < nx; i++)
				{
					Pt p[4];
					int a[4];
					at(i, j, p[0], a[0]), at(i + 1, j, p[1], a[1]), at(i + 1, j + 1, p[2], a[2]), at(i, j + 1, p[3], a[3]);
					Four(p, cc, a);
				}
			Send(true);
		}
	}

	void Draw(const ms::Model& md, const ms::Layout& L, int lit)
	{
		const float W = (float)L.W, H = (float)L.H;
		const Geo q(L.W, L.H);
		const float g = q.g, k = L.scale * g, base = (float)L.base, line = base - 62 * g, hair = fmaxf(1.0f, floorf(g + 0.5f));
		ui.Rect(-W * 0.02f, -H * 0.02f, W * 1.04f, H * 1.04f, {9, 5, 17}, 255); // the first of all: the engine's Gfx draws it solid
		auto off = [](float u) { return fabsf(u - 0.5f) * 2; };
		Field(0, 0, W, H, 16, 12, {33, 14, 50}, [&](float u, float t) { // the room's own light, less of it up the wall
			const float dx = (u - 0.5f) / 0.72f, dy = (t - 0.42f) / 0.80f, wall = fmaxf(0.0f, (line - t * H) / line);
			return Fall(sqrtf(dx * dx + dy * dy), 1.3f) * (1 - 0.35f * wall * wall);
		});
		// the wall's tall panels, hardly there
		for (int i = -9; i < 9; i++)
		{
			const float x = W * 0.5f + (i + 0.5f) * W * 0.072f, d = fabsf(i + 0.5f) * 0.072f / 0.62f;
			Field(floorf(x), 0, hair, line, 1, 6, {26, 13, 38}, [&](float, float t) { const float dy = (t - 0.62f) * line / (H * 0.62f); return 0.8f * Fall(sqrtf(d * d + dy * dy), 0.9f); });
		}
		for (float f : {0.30f, 0.74f})
			Field(0, floorf(line * f), W, hair, 12, 1, {26, 13, 38}, [&](float u, float) { return 0.55f * Fall(off(u) * 0.8f, 0.9f); });
		// the floor, lighter where it meets the wall, its lines running away from the eye
		Field(0, line, W, H - line, 10, 8, {31, 17, 46}, [&](float u, float t) { return powf(fmaxf(0.0f, 1 - t * (H - line) / (H * 0.42f)), 1.4f) * (0.35f + 0.65f * Fall(off(u) * 0.67f, 0.8f)); });
		Field(W * 0.5f - W * 0.56f, line - 15 * g, W * 1.12f, 30 * g, 14, 6, {70, 36, 104}, [&](float u, float t) { const float dx = off(u), dy = off(t); return Fall(sqrtf(dx * dx + dy * dy), 1.6f); });
		const Rgb lc = {40, 22, 60};
		const Rgb lcs[4] = {lc, lc, lc, lc};
		const float half = hair * 0.5f + 0.3f;
		for (int i = -22; i <= 22; i++)
			for (int j = 0; j < 3; j++)
			{
				const float t0 = j / 3.0f, t1 = (j + 1) / 3.0f, a = W * 0.5f + i * W * 0.034f, b = W * 0.5f + i * W * 0.118f;
				const float x0 = a + (b - a) * t0, x1 = a + (b - a) * t1, y0 = line + (H - line) * t0, y1 = line + (H - line) * t1;
				const int a0 = A(fmaxf(0.0f, 1.05f - t0) * Fall(fabsf(x0 - W * 0.5f) / (W * 0.66f), 0.7f)), a1 = A(fmaxf(0.0f, 1.05f - t1) * Fall(fabsf(x1 - W * 0.5f) / (W * 0.66f), 0.7f));
				const Pt p[4] = {{x0 - half, y0}, {x0 + half, y0}, {x1 + half, y1}, {x1 - half, y1}};
				const int al[4] = {a0, a0, a1, a1};
				if (a0 | a1)
					Four(p, lcs, al);
			}
		Send(true);
		for (int j = 1; j < 8; j++)
		{
			const float t = powf(j / 8.0f, 1.9f), y = floorf(line + (H - line) * t);
			Field(0, y, W, hair, 12, 1, lc, [&](float u, float) { return 0.47f * (1.05f - t) * Fall(off(u) * 0.76f, 0.7f); });
		}
		const int n = ms::Columns(md);
		auto dead = [&](int i) { return md.page == ms::PAGE_SLOTS && (md.slots[i].flags & 4) != 0; };
		for (int i = 0; i < n && i < ms::SLOTS; i++) // a little light on the wall behind each figure
			Soft(L.fig[i].x + L.fig[i].w * 0.5f, base - 235 * k, 215 * k, 330 * k, {40, 26, 58}, dead(i) ? 0.4f : 1.0f, 1.2f);
		for (int i = 0; i < n && i < ms::SLOTS; i++)
			Pedestal(L.fig[i].x + L.fig[i].w * 0.5f, base, k, i == lit, dead(i));
		if (lit >= 0 && lit < n)
			Beam(L.fig[lit].x + L.fig[lit].w * 0.5f, (float)L.col[lit].y + 1, base, k, g);
	}
};

// ---- over the figures ------------------------------------------------------------------------------------------------------------------------
struct Front : ArpKit
{
	const ms::Model& md;
	const ms::Ui& st;
	const ms::Layout& L;
	ms::HitResult hit;
	Geo q;
	Front(Ui& u, const ms::Model& m, const ms::Ui& s, const ms::Layout& l, ms::HitResult h) : ArpKit(u), md(m), st(s), L(l), hit(h), q(l.W, l.H) {}

	// words in the middle of a card: set smaller before they are cut
	void Words(float cx, float y, float w, const char* s, int face, float px, Rgb c)
	{
		px = P(px);
		while (ui.S(px) > 11 && ui.TextW(s, face, px) > w)
			px -= 1;
		Word(cx, y, s, face, P(px), c, AL_CENTRE, 0, w, true);
	}
	// lines of about one length: the narrowest width that needs no more of them
	int Even(const char* s, int face, float px, float w, char (*out)[128], int most)
	{
		const int n = Wrap(s, face, px, w, out, most);
		float good = w;
		for (float t = w * 0.96f; n > 1 && n < most && t > w * 0.6f && Wrap(s, face, px, t, out, most) == n; t -= w * 0.04f)
			good = t;
		return Wrap(s, face, px, good, out, most);
	}

	void Shell(const char* title)
	{
		const float W = (float)L.W, H = (float)L.H;
		ui.Grad(0, 0, W, q.L(170) + q.oy, VOIDC, 170, VOIDC, 0);
		ui.Grad(0, H - q.L(220) - q.oy, W, q.L(220) + q.oy, VOIDC, 0, VOIDC, 170);
		const float x = (float)q.L(92), t = (float)q.Y(66);
		for (int i = 0; i < 2; i++)
		{
			const float ox = x + q.L(i * 13.0f);
			const Pt v[3] = {{ox, t - q.L(18)}, {ox + q.L(14), t}, {ox, t + q.L(18)}};
			ui.Stroke(v, 3, ui.S(4), ORANGE, 255);
		}
		const float right = W - q.L(96), tx = (float)q.L(142);
		float e = (float)Word(tx, t, title, F_DISPLAY, P(34), TEXT, AL_LEFT, 4, right - tx - q.L(300), true);
		char buf[96];
		snprintf(buf, sizeof(buf), "Entering %s", md.map);
		e = fmaxf(e, (float)Word(tx, (float)q.Y(102), buf, F_BODY, P(23), MUTED, AL_LEFT, 0, W * 0.5f, true));
		const float room = fmaxf((float)q.L(200), right - e - q.L(30));
		if (md.account[0])
		{
			Word(right, t, md.account, F_BODY_BOLD, P(26), TEXT, AL_RIGHT, 0, room, true);
			Word(right, (float)q.Y(98), "HAVOC 9 Central", F_BODY, P(21), GOOD, AL_RIGHT, 0, room, true);
		}
		else
			Word(right, t, "Local characters", F_BODY, P(21), MUTED, AL_RIGHT, 0, room, true);
	}

	void Slot(int i, float cx, float py, float w, bool big)
	{
		const ms::SlotInfo& s = md.slots[i];
		const float a = big ? 32.0f : 26.0f, b = big ? 25.0f : 21.0f, c = big ? 23.0f : 20.0f, r1 = py + q.L(32), r2 = py + q.L(68), r3 = py + q.L(98);
		if (s.state == 2)
		{
			Words(cx, r1, w, "Unreadable", F_BODY_BOLD, a, BAD);
			Words(cx, r2, w, "This save is damaged", F_BODY, b - 1, MUTED);
			return;
		}
		if (s.state != 1)
		{
			Words(cx, r1, w, ui.TextW("New character", F_BODY_BOLD, P(a - 8)) > w ? "New" : "New character", F_BODY_BOLD, a - 2, hit.what == ms::HIT_COLUMN && hit.index == i ? TEXT : PURPLE);
			Words(cx, r2, w, "Empty slot", F_BODY, b - 1, MUTED);
			return;
		}
		const bool busy = (s.flags & 4) != 0;
		// a name too long for a narrow card is its first word, as the old screen has it
		char name[32];
		snprintf(name, sizeof(name), "%s", s.name);
		if (ui.TextW(name, F_BODY_BOLD, P(a)) > w)
			if (char* sp = strchr(name, ' '))
				*sp = 0;
		Words(cx, r1, w, name, F_BODY_BOLD, a, busy ? MUTED : TEXT);
		Words(cx, r2, w, s.title, F_BODY, b, busy ? MUTED : PURPLE);
		Words(cx, r3, w, s.map, F_BODY, c, busy ? WARN : MUTED);
	}
	// a class's words: set smaller, down to what can be read, before a line is left out
	void Class(int i, float cx, float py, float w, float bottom, bool on)
	{
		const ms::ClassInfo& c = md.classes[i];
		char up[32];
		int n = 0;
		for (; c.name[n] && n < 31; n++)
			up[n] = (char)toupper((unsigned char)c.name[n]);
		up[n] = 0;
		float y = py + q.L(30);
		Word(cx, y, up, F_DISPLAY, P(21), on ? ORANGE : TEXT, AL_CENTRE, 1.6f, w, true);
		y += q.L(32);
		char d[5][128], e[5][128];
		int nd = 0, ne = 0;
		float px = 20, step = 0;
		for (;; px -= 1)
		{
			const float p = P(px, 10.5f);
			nd = Even(c.desc, F_BODY, p, w, d, 5), ne = Even(c.numbers, F_BODY, p, w, e, 5);
			step = ui.S(p * 1.14f);
			if (y + (nd + ne) * step + q.L(6) <= bottom || ui.S(px) <= 10.5f)
			{
				px = p;
				break;
			}
		}
		for (int k = 0; k < nd && y < bottom; k++, y += step)
			ui.Text(cx, y, d[k], F_BODY, px, on ? TEXT : MUTED, 255, AL_CENTRE, 0, true, true);
		y += q.L(6);
		for (int k = 0; k < ne && y < bottom; k++, y += step)
			ui.Text(cx, y, e[k], F_BODY, px, on ? Rgb{150, 200, 235} : MUTED, 255, AL_CENTRE, 0, true, true);
	}

	void Card(int i, bool on)
	{
		const ms::Rect& r = L.col[i];
		const bool slots = md.page == ms::PAGE_SLOTS, over = hit.what == ms::HIT_COLUMN && hit.index == i;
		const float x = (float)r.x, y = (float)r.y, w = (float)r.w, h = (float)r.h, cw = w / q.g;
		const bool big = L.scale * 330 >= 299.5f, empty = slots && md.slots[i].state != 1;
		const CardForm f = FormOf(md, big ? 300.0f : 299.0f, q.g);
		const float py = y + q.L(f.plate), cx = x + w * 0.5f, inner = w - q.L(cw >= 299 ? 40.0f : 16.0f);
		Pt p[8], c[8];
		const int nc = Shape(c, x + 1, py, w - 2, y + h - py - 1, 0, 15);
		ui.Poly(c, nc, BG, ui.Ground(empty && !on ? 150 : 225));
		ui.Rect(x + 1, py, w - 2, 1, on ? ORANGE : LINE, on ? 150 : 255);
		const int n = Shape(p, x, y, w, h, 16, 16);
		if (on)
			ui.Glow(p, n, ORANGE, 90, ui.S(12));
		ui.Outline(p, n, on ? fmaxf(2.0f, ui.S(2)) : ui.Hair(), on ? ORANGE : (over ? PURPLE : EDGE), on || over ? 255 : (empty ? 120 : 190));
		if (slots && md.slots[i].state == 0)
		{
			// the sign that a new one can be made here; the pale figure stands behind it as before
			const float R = ui.S(big ? 46.0f : 34.0f), my = L.fig[i].y + L.fig[i].h * 0.51f, s = R * 0.82f;
			ui.Circle(cx, my, R, VOIDC, 130);
			ui.Arc(cx, my, R, 0, 180, fmaxf(1.2f, ui.S(1.5f)), over ? PURPLE : EDGE, 230);
			ui.Arc(cx, my, R, 180, 360, fmaxf(1.2f, ui.S(1.5f)), over ? PURPLE : EDGE, 230);
			ui.Icon("plus", cx - s / 2, my - s / 2, s, over ? TEXT : MUTED);
		}
		if (slots)
			Slot(i, cx, py, inner, big);
		else if (ms::ClassPage(md))
			Class(i, cx, py, inner, y + h - q.L(8), on);
		else
		{
			const int g = ms::ColumnGender(md, i);
			Word(cx, py + q.L(30), g == 1 ? "FEMALE" : "MALE", F_DISPLAY, P(21), on ? ORANGE : (over ? PURPLE : TEXT), AL_CENTRE, 1.6f, inner, true);
			if (ms::LookPage(md))
				Words(cx, py + q.L(66), inner, ms::LookName(g, ms::ColumnLook(md, i)), F_BODY, 24, on ? PURPLE : MUTED);
		}
		// its number key: pale while the keys go into the name, and where it cannot be picked
		char key[4];
		snprintf(key, sizeof(key), "%d", i + 1);
		const bool dead = !ms::ColumnLive(md, i) || (md.page == ms::PAGE_NEW && st.nameFocus);
		Keycap(x + q.L(20), y + q.L(16), key, big ? 32.0f : 28.0f, dead ? ST_OFF : (on ? ST_HOT : ST_NORMAL), P(big ? 18.0f : 16.0f));
	}

	void Foot(const ms::Rect& r, const char* label, int what, bool can, int kind, const char* key = nullptr, float px = 18)
	{
		const float x = (float)r.x, y = (float)r.y, w = (float)r.w, h = (float)r.h;
		const bool hot = can && hit.what == what;
		if (kind != ST_DANGER || !can)
		{
			Btn(x, y, w, h, label, can, hot, kind == ST_HOT, nullptr, px, key);
			return;
		}
		Button(x, y, w, h, label, ST_DANGER, key, nullptr, P(px, 9));
		if (hot)
		{
			Pt p[8];
			const int n = Shape(p, x, y, w, h, 8, 8);
			ui.Poly(p, n, BAD, 50);
			ui.Outline(p, n, ui.Hair(), BAD, 255);
		}
	}

	void NameBox()
	{
		const ms::Rect& r = L.nameBox;
		const float x = (float)r.x, y = (float)r.y, w = (float)r.w, h = (float)r.h, mid = y + h / 2;
		const bool on = st.nameFocus;
		Pt p[8];
		const int n = Shape(p, x, y, w, h, 10, 10);
		if (on)
			ui.Glow(p, n, PURPLE, 70, ui.S(8));
		ui.Poly(p, n, VOIDC, 240);
		ui.Outline(p, n, on ? fmaxf(1.5f, ui.S(1.5f)) : ui.Hair(), on || hit.what == ms::HIT_NAME ? PURPLE : EDGE, 255);
		Word(x - q.L(18), mid, "Name", F_BODY, P(24), MUTED, AL_RIGHT, 0, 0, true);
		// a name wider than its box shows its end, where the typing is
		const char* s = st.name;
		while (*s && ui.TextW(s, F_BODY_BOLD, 29) > w - q.L(44))
			s++;
		const float e = (float)ui.Text(x + q.L(18), mid, s, F_BODY_BOLD, 29, TEXT, 255, AL_LEFT, 0, true, false);
		if (on)
			ui.Rect(floorf(*s ? e + q.L(4) : x + q.L(18)), y + q.L(13), fmaxf(2, ui.S(2)), h - 2 * q.L(13), ORANGE, 255);
	}

	void Confirm()
	{
		const ms::Rect& r = L.confirm;
		const float x = (float)r.x, y = (float)r.y, w = (float)r.w, h = (float)r.h, cx = x + w / 2;
		ui.Rect(0, 0, (float)L.W, (float)L.H, VOIDC, 150);
		SlabGlow(x, y, w, h, 16, BAD, 60, 12);
		Slab(x, y, w, h, 16, BG, 250, &BAD, 255);
		const float l = ui.S(14), t = fmaxf(2, ui.S(2)), o = ui.S(3);
		ui.Rect(x + w - l, y - o, l + o, t, BAD, 255);
		ui.Rect(x + w + 1, y - o, t, l + o, BAD, 255);
		ui.Rect(x - o, y + h + 1, l + o, t, BAD, 255);
		ui.Rect(x - o, y + h - l, t, l + o, BAD, 255);
		char buf[64];
		const ms::SlotInfo& s = md.slots[st.confirmDel];
		snprintf(buf, sizeof(buf), "Delete %s?", s.state == 1 ? s.name : "this save");
		float px = 24;
		while (px > 14 && ui.TextW(buf, F_DISPLAY, P(px), 1) > w - q.L(48))
			px -= 1;
		Word(cx, y + q.L(52), buf, F_DISPLAY, P(px), TEXT, AL_CENTRE, 1, w - q.L(32));
		Word(cx, y + q.L(92), "This cannot be undone.", F_BODY_MED, P(23), MUTED, AL_CENTRE);
		Foot(L.yes, "DELETE", ms::HIT_YES, true, ST_DANGER, "ENTER", 15);
		Foot(L.no, "KEEP", ms::HIT_NO, true, ST_NORMAL, "ESC", 15);
	}

	void DrawAll(bool note)
	{
		const bool slots = md.page == ms::PAGE_SLOTS, fresh = md.page == ms::PAGE_NEW;
		const int n = ms::Columns(md), lit = ms::Selected(md, st);
		Shell(slots ? "SELECT CHARACTER" : (fresh ? "NEW CHARACTER" : "CHOOSE A CLASS"));
		for (int pass = 0; pass < 2; pass++) // the one picked last: its light lies over its neighbours' frames
			for (int i = 0; i < n && i < ms::SLOTS; i++)
				if ((i == lit) == (pass == 1))
					Card(i, i == lit);
		if (fresh)
			NameBox();
		if (note)
			Word(L.W * 0.5f, (float)q.Y(slots ? 903.0f : 915.0f), md.note, F_BODY_BOLD, P(23), WARN, AL_CENTRE, 0, (float)L.W - q.L(120), true);
		Foot(L.ok, slots ? "PLAY" : (fresh ? "CREATE" : "CHOOSE"), ms::HIT_OK, slots ? ms::CanPlay(md, lit) : lit >= 0, ST_HOT, "ENTER");
		if (slots)
			Foot(L.delBtn, "DELETE", ms::HIT_DELETE, ms::CanDelete(md, lit), ST_DANGER);
		if (L.leave.w > 0)
			Foot(L.leave, "LEAVE THE WORLD", ms::HIT_LEAVE, true, ST_NORMAL);
		Foot(L.back, slots ? "DISCONNECT" : (fresh ? "BACK" : "LATER"), ms::HIT_BACK, true, ST_NORMAL, slots ? nullptr : "ESC");
		if (st.confirmDel >= 0 && st.confirmDel < ms::SLOTS)
			Confirm();
	}
};
} // namespace charselv2
// ---- end Roleplay's and Adventure's character screen, the new look --------------------------------------------------------------------------
