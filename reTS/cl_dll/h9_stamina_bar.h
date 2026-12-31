// H9: the stamina of the katana and the knives as a liquid in an upright tube (h9_duel_stamina): the glass is purple, what is left is orange. It shows
// the value of the bar at the bottom right (KFuPower). Pure: h9_cmdui.h's painter, no engine (tests/render_stamina.cpp draws it to a picture).
#pragma once

#include "h9_cmdui.h"

namespace h9stamina
{
const int COLS = 9; // the surface's points, from the left wall to the right one

struct Liquid
{
	float level = -1.0f; // 0..1 as it is drawn, below 0: not filled yet
	float h[COLS] = {}, v[COLS] = {}; // each point over the level, in widths of the tube, and how fast it rises
	float time = 0.0f, over = 0.0f;

	void Clear() { *this = Liquid(); }

	// value: -100..100. push: what throws it to a side, -1 left to 1 right. bump: a jolt from below, 0..1
	void Step(float dt, float value, float push, float bump)
	{
		const float to = value <= 0.01f ? 0.0f : (value >= 100.0f ? 1.0f : value * 0.01f);
		if (dt < 0.0f || dt > 0.5f || level < 0.0f)
		{
			Clear();
			level = to;
			return;
		}
		time += dt;
		const float was = level;
		level = fabsf(to - level) < 0.002f ? to : level + (to - level) * (1.0f - expf(-dt * 14.0f));
		// what leaves or comes in stirs it, at one wall
		const float stir = (was - level) * 9.0f;
		for (int i = 0; i < COLS; i++)
			v[i] += (stir * (i < COLS / 2 ? 1.0f : -1.0f) + bump * 2.2f * ((i & 1) != 0 ? 1.0f : -1.0f)) * (0.5f + 0.5f * fabsf(Side(i)));
		push = push < -1.0f ? -1.0f : (push > 1.0f ? 1.0f : push);
		const float each = 1.0f / 240.0f;
		for (over += dt; over >= each; over -= each)
			Tick(each, push);
	}

	// the surface over the level at x, 0 the left wall and 1 the right one: what was stirred, and a ripple that never quite rests
	float At(float x, float phase = 0.0f) const
	{
		const float p = (x < 0 ? 0 : (x > 1 ? 1 : x)) * (COLS - 1);
		const int i = p >= COLS - 1 ? COLS - 2 : (int)p;
		const float f = p - i, s = f * f * (3 - 2 * f);
		return h[i] + (h[i + 1] - h[i]) * s + 0.055f * sinf(x * 5.2f + time * 2.6f + phase) + 0.03f * sinf(x * 9.0f - time * 3.7f + phase * 1.7f);
	}

private:
	static float Side(int i) { return 2.0f * i / (COLS - 1) - 1.0f; }

	void Tick(float dt, float push)
	{
		float a[COLS], mean = 0.0f;
		for (int i = 0; i < COLS; i++)
		{
			const float l = h[i > 0 ? i - 1 : i], r = h[i < COLS - 1 ? i + 1 : i];
			a[i] = -70.0f * h[i] + 420.0f * (l + r - 2.0f * h[i]) - 2.6f * v[i] + 26.0f * push * Side(i);
		}
		for (int i = 0; i < COLS; i++)
		{
			v[i] += a[i] * dt;
			h[i] += v[i] * dt;
			mean += h[i] / COLS;
		}
		for (float& y : h) // as much of it as before
		{
			y -= mean;
			y = y < -0.6f ? -0.6f : (y > 0.6f ? 0.6f : y);
		}
	}
};

// The tube w by h with its top left at x, y. spent: nothing is left (the bar at the bottom right is red then)
inline void Draw(cmdui::Ui& ui, const Liquid& q, float x, float y, float w, float h, bool spent)
{
	using cmdui::Pt;
	using cmdui::Rgb;
	auto S = [&](float v) { return v * w / 24.0f; }; // rim, glow and surface grow with the tube
	const Rgb glass = spent ? cmdui::BAD : Rgb{116, 44, 190}, deep = spent ? Rgb{120, 20, 40} : cmdui::PURPLE_DEEP, light = {255, 196, 140};
	const float beat = spent ? 0.65f + 0.35f * sinf(q.time * 9.0f) : 1.0f;

	// the outline: a capsule
	static constexpr int ARC = 13;
	Pt tube[ARC * 2], hole[ARC * 2];
	auto capsule = [&](float in) {
		const float r = w * 0.5f - in, cx = x + w * 0.5f;
		for (int i = 0; i < ARC; i++)
		{
			const float t = 3.14159265f * i / (ARC - 1);
			tube[i] = {cx - r * cosf(t), y + w * 0.5f - r * sinf(t)};
			tube[ARC + i] = {cx + r * cosf(t), y + h - w * 0.5f + r * sinf(t)};
		}
	};
	auto rings = [&](const float* edge, const int* much, Rgb c) { // three bands around the capsule: how far in each edge is, and how much of the colour is there
		cmdui::Vtx ring[ARC * 2 * 6];
		for (int e = 0; e < 3; e++)
		{
			capsule(edge[e + 1]);
			memcpy(hole, tube, sizeof(hole));
			capsule(edge[e]);
			int n = 0;
			auto put = [&](Pt p, int a) { ring[n++] = {p.x, p.y, 0, 0, c.r, c.g, c.b, (uint8_t)a}; };
			for (int i = 0; i < ARC * 2; i++)
			{
				const int j = (i + 1) % (ARC * 2);
				put(tube[i], much[e]), put(tube[j], much[e]), put(hole[j], much[e + 1]);
				put(tube[i], much[e]), put(hole[j], much[e + 1]), put(hole[i], much[e + 1]);
			}
			ui.G().Tris(0, ring, n, false);
		}
	};
	const float in = fmaxf(2.0f, S(3.5f)); // up to under the rim
	if (ui.PlainMode())
		ui.Rect(x, y, w, h, deep, 110);
	else
	{
		const float glow = S(9), out[4] = {-glow, -glow * 0.6f, -glow * 0.25f, 0.5f};
		const int g = (int)(130 * beat * ui.Faded()), shine[4] = {0, g / 5, g * 3 / 5, g};
		rings(out, shine, deep);
		capsule(0);
		const Rgb low = cmdui::Mix(cmdui::BG, deep, 0.55f);
		ui.Poly(tube, ARC * 2, cmdui::BG, 185, &low, 205);
	}

	// the liquid: strips from its surface down to the round bottom
	const float x0 = x + in, iw = w - in * 2, r = iw * 0.5f, y0 = y + in, y1 = y + h - in, cx = x0 + r;
	const float base = y1 - (y1 - y0) * q.level;
	const float calm = q.level >= 0.995f ? 0.35f : 1.0f; // no room over it to rise
	const int N = 14;
	auto column = [&](float i) { return cx - r * cosf(3.14159265f * i / N); }; // closer together at the walls, where the glass is round
	auto round = [&](float px) { const float d = px - cx, s = r * r - d * d; return r - (s > 0 ? sqrtf(s) : 0.0f); };
	auto top = [&](float px, float phase) {
		const float s = base - q.At((px - x0) / iw, phase) * iw * calm, cap = round(px);
		return fminf(fmaxf(s, y0 + cap), y1 - cap);
	};
	auto shade = [&](float py) {
		const float t = (py - y0) / (y1 - y0);
		return t < 0.5f ? cmdui::Mix(cmdui::ORANGE_HOT, cmdui::ORANGE, t * 2) : cmdui::Mix(cmdui::ORANGE, cmdui::ORANGE_DIM, (t - 0.5f) * 1.6f);
	};
	if (q.level > 0.0f)
		for (int layer = 0; layer < 2; layer++) // the far side of the surface first
		{
			const float phase = layer == 0 ? 2.4f : 0.0f;
			cmdui::Vtx v[N * 6];
			int n = 0;
			auto put = [&](float px, float py, Rgb c, int a) { v[n++] = {px, py, 0, 0, c.r, c.g, c.b, (uint8_t)(a * ui.Faded())}; };
			for (int i = 0; i < N; i++)
			{
				const float a = column(i), b = column(i + 1);
				const float ta = top(a, phase), tb = top(b, phase), ba = y1 - round(a), bb = y1 - round(b);
				if (ui.PlainMode())
				{
					if (layer == 1)
						ui.Rect(a, (ta + tb) * 0.5f, b - a, (ba + bb - ta - tb) * 0.5f, cmdui::ORANGE, 215);
					continue;
				}
				const int alpha = layer == 0 ? 120 : 238;
				const Rgb ca = layer == 0 ? cmdui::ORANGE_DIM : shade(ta), cb = layer == 0 ? cmdui::ORANGE_DIM : shade(tb);
				const Rgb da = layer == 0 ? cmdui::ORANGE_DIM : shade(ba), db = layer == 0 ? cmdui::ORANGE_DIM : shade(bb);
				put(a, ta, ca, alpha), put(b, tb, cb, alpha), put(b, bb, db, alpha);
				put(a, ta, ca, alpha), put(b, bb, db, alpha), put(a, ba, da, alpha);
			}
			if (n > 0)
				ui.G().Tris(0, v, n, false);
		}

	if (ui.PlainMode())
		return;
	if (q.level > 0.0f)
	{
		// bubbles, each on its own way up
		for (int i = 0; i < 4; i++)
		{
			float t = q.time * (0.23f + 0.07f * i) + i * 0.37f;
			t -= floorf(t);
			const float px = cx + r * 0.55f * sinf(i * 2.1f + q.time * (0.9f + 0.2f * i)), py = y1 - r * 0.5f - (y1 - y0) * t, size = iw * (0.07f + 0.025f * (i % 3));
			if (py > top(px, 0) + size * 2)
				ui.Circle(px, py, size, light, (int)(120 * (1 - t * 0.5f)));
		}
		Pt line[N + 1];
		int n = 0;
		for (int i = 0; i <= N; i++)
		{
			const float px = column(i), py = top(px, 0);
			if (py < y1 - round(px) - 0.5f && py > y0 + round(px) + 0.5f)
				line[n++] = {px, py};
		}
		ui.Stroke(line, n, fmaxf(1.2f, ui.S(1.6f)), light, 230);
	}
	// the glass over it: a gleam at the left, and the rim
	ui.Grad(x0 + iw * 0.14f, y + w * 0.6f, iw * 0.16f, h - w * 1.2f, cmdui::WHITE, 62, cmdui::WHITE, 14);
	const float rim = fmaxf(2.0f, S(3.5f));
	const float edge[4] = {-0.5f, 0.5f, rim, rim + 1.0f}; // how far in, and as much of it there
	const int full = (int)(235 * beat * ui.Faded()), much[4] = {0, full, full, 0};
	rings(edge, much, glass);
}
} // namespace h9stamina
