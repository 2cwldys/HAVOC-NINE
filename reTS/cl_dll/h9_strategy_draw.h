// ---- H9 Strategy: the radar and the world markers, drawn -------------------------------------------------------------------------------
// The radar at the top right and the icons over the zones and nodes (docs\STRATEGY.txt 15.2, 15.3), over a Canvas that fills rectangles and
// draws a frame of sprites/h9_st_markers.spr: the game gives it pfnFillRGBABlend and a textured square (h9_strategy_hud.cpp), the test a
// picture in memory with the sprite read from its file (tests\strategy_test.cpp), so the previews are what the game draws. Round shapes are
// rows of rectangles; letters are the race HUD's 5 by 7 dot font (h9_racehud_draw.h). The colours are H9's panels' (lit, rail, the dark
// back), which the game moves to the player's colour (h9_theme.h), and the sides' (h9_strategy_calc.h), which stay.
//
// No engine here.
#pragma once

#include "h9_strategy_calc.h"
#include "h9_racehud_draw.h" // racehud::Glyph, TextW: the dot font

namespace h9st
{
const Rgb MUTANT = {190, 230, 60}; // a mutant's mark, on every map
struct Canvas
{
	virtual ~Canvas() {}
	virtual void Fill(int x, int y, int w, int h, int r, int g, int b, int a) = 0; // blended by a
	// a frame of h9_st_markers.spr (ICON_*), `side` pixels square round (cx, cy), added in the colour at alpha a
	virtual void Icon(int frame, int cx, int cy, int side, int r, int g, int b, int a) = 0;
	// the map's overview laid under the radar's disc b for view v (15.9): true when it was drawn (a map with no overview draws nothing)
	virtual bool Backdrop(const RadarBox& b, const View& v) { (void)b; (void)v; return false; }
	// a filled triangle as it is, three corners x, y: false when this canvas only has rectangles (the shape is then drawn by rows of pixels)
	virtual bool Tri(const float* xy, int r, int g, int b, int a) { (void)xy; (void)r; (void)g; (void)b; (void)a; return false; }
	virtual int Width() = 0;
	virtual int Height() = 0;
};

// H9's panel colours as the game has them now (moved to the player's colour); the shipped purples by default.
struct Look
{
	Rgb lit = {182, 145, 234};
	Rgb rail = {133, 98, 178};
	Rgb det = {166, 154, 192};
	Rgb dark = {14, 10, 24};
	Rgb text = {235, 230, 245};
	bool framed = false; // UI v2 (h9_strategy_hud.cpp): the octagon frame, its north and its range are drawn around the radar, not by it
};

const int BACK_ALPHA = 170;    // the radar's dark disc
const int ICON_BACK_ALPHA = 120; // the dark plate behind a world icon, so it reads over a bright sky
const int BACKDROP_DIM = 70;     // the dark laid over the overview, so the radar's marks read on it

struct Painter
{
	Canvas& cv;
	Look look;
	int W, H;
	// rows drawn inside this disc only (clip > 0)
	int clipX = 0, clipY = 0, clipR = 0;
	int rects = 0;

	Painter(Canvas& c, const Look& l) : cv(c), look(l), W(c.Width()), H(c.Height()) {}

	void Fill(int x, int y, int w, int h, const Rgb& c, int a)
	{
		if (w <= 0 || h <= 0 || a <= 0)
			return;
		cv.Fill(x, y, w, h, c.r, c.g, c.b, a > 255 ? 255 : a);
		rects++;
	}

	// One row of pixels from x0 to x1 (inclusive), cut to the clip disc.
	void Span(int y, int x0, int x1, const Rgb& c, int a)
	{
		if (x1 < x0)
			return;
		if (clipR > 0)
		{
			const int dy = y - clipY;
			if (dy < -clipR || dy > clipR)
				return;
			const int half = (int)sqrtf((float)(clipR * clipR - dy * dy));
			if (x0 < clipX - half)
				x0 = clipX - half;
			if (x1 > clipX + half)
				x1 = clipX + half;
			if (x1 < x0)
				return;
		}
		Fill(x0, y, x1 - x0 + 1, 1, c, a);
	}

	// All of a circle is inside the clip disc: it needs no cutting.
	bool Inside(float cx, float cy, float r) const
	{
		const float dx = cx - clipX, dy = cy - clipY, room = clipR - r;
		return clipR <= 0 || (room >= 0.0f && dx * dx + dy * dy <= room * room);
	}

	// The cosine of k 64ths of a turn (the sine: 48 further on).
	static float Turn(int k)
	{
		static float t[64];
		static bool have = false;
		if (!have)
		{
			for (int i = 0; i < 64; i++)
				t[i] = cosf(i * 6.2831853f / 64);
			have = true;
		}
		return t[k & 63];
	}

	// A ring (ri 0: a disc) in triangles, where the canvas has them: hundreds of rows a frame cost more than the rest of the screen.
	bool Round(float cx, float cy, float ri, float r, const Rgb& c, int a)
	{
		if (a <= 0 || !Inside(cx, cy, r))
			return false;
		const int al = a > 255 ? 255 : a, n = r > 40.0f ? 64 : (r > 8.0f ? 32 : 16);
		float px = cx + r, py = cy, qx = cx + ri, qy = cy;
		for (int i = 1; i <= n; i++)
		{
			const float co = Turn(i * (64 / n)), si = Turn(i * (64 / n) + 48);
			const float nx = cx + co * r, ny = cy + si * r, mx = cx + co * ri, my = cy + si * ri;
			const float one[6] = {qx, qy, px, py, nx, ny}, two[6] = {qx, qy, nx, ny, mx, my};
			if (!cv.Tri(one, c.r, c.g, c.b, al))
				return false; // at the first one: nothing was drawn
			if (ri > 0.0f)
				cv.Tri(two, c.r, c.g, c.b, al);
			px = nx, py = ny, qx = mx, qy = my;
		}
		rects++;
		return true;
	}

	void Disc(float cx, float cy, float r, const Rgb& c, int a)
	{
		if (Round(cx, cy, 0.0f, r, c, a))
			return;
		const int y0 = (int)floorf(cy - r), y1 = (int)ceilf(cy + r);
		for (int y = y0; y <= y1; y++)
		{
			const float dy = y + 0.5f - cy;
			if (dy * dy > r * r)
				continue;
			const float half = sqrtf(r * r - dy * dy);
			Span(y, RoundI(cx - half), RoundI(cx + half) - 1, c, a);
		}
	}

	// A ring from r - thick to r.
	void Ring(float cx, float cy, float r, float thick, const Rgb& c, int a)
	{
		const float ri = r - thick > 0.0f ? r - thick : 0.0f;
		if (Round(cx, cy, ri, r, c, a))
			return;
		const int y0 = (int)floorf(cy - r), y1 = (int)ceilf(cy + r);
		for (int y = y0; y <= y1; y++)
		{
			const float dy = y + 0.5f - cy;
			if (dy * dy > r * r)
				continue;
			const float ho = sqrtf(r * r - dy * dy);
			if (dy * dy >= ri * ri)
			{
				Span(y, RoundI(cx - ho), RoundI(cx + ho) - 1, c, a);
				continue;
			}
			const float hi = sqrtf(ri * ri - dy * dy);
			Span(y, RoundI(cx - ho), RoundI(cx - hi) - 1, c, a);
			Span(y, RoundI(cx + hi), RoundI(cx + ho) - 1, c, a);
		}
	}

	// A filled triangle, by rows.
	void Tri(float ax, float ay, float bx, float by, float qx, float qy, const Rgb& c, int a)
	{
		if (a <= 0)
			return;
		const float xy[6] = {ax, ay, bx, by, qx, qy};
		if (Inside(ax, ay, 0.0f) && Inside(bx, by, 0.0f) && Inside(qx, qy, 0.0f) && cv.Tri(xy, c.r, c.g, c.b, a > 255 ? 255 : a))
		{
			rects++;
			return;
		}
		const float xs[3] = {ax, bx, qx}, ys[3] = {ay, by, qy};
		const int y0 = (int)floorf(fminf(ay, fminf(by, qy))), y1 = (int)ceilf(fmaxf(ay, fmaxf(by, qy)));
		for (int y = y0; y <= y1; y++)
		{
			const float yc = y + 0.5f;
			float lo = 1e9f, hi = -1e9f;
			for (int i = 0; i < 3; i++)
			{
				const int j = (i + 1) % 3;
				const float ya = ys[i], yb = ys[j];
				if ((yc < ya) == (yc < yb))
					continue;
				const float x = xs[i] + (yc - ya) / (yb - ya) * (xs[j] - xs[i]);
				lo = fminf(lo, x);
				hi = fmaxf(hi, x);
			}
			if (hi >= lo)
				Span(y, RoundI(lo), RoundI(hi) - 1 >= RoundI(lo) ? RoundI(hi) - 1 : RoundI(lo), c, a);
		}
	}

	// An arrow pointing `angle` degrees clockwise from up, `len` pixels long, with a notch at its back.
	void Arrow(float cx, float cy, float len, float angle, const Rgb& c, int a)
	{
		const float rad = angle * 3.14159265f / 180.0f, fx = sinf(rad), fy = -cosf(rad), rx = -fy, ry = fx;
		const float tipX = cx + fx * len * 0.6f, tipY = cy + fy * len * 0.6f;
		const float backL = len * 0.4f, wing = len * 0.42f;
		const float lx = cx - fx * backL + rx * wing, ly = cy - fy * backL + ry * wing;
		const float qx = cx - fx * backL - rx * wing, qy = cy - fy * backL - ry * wing;
		const float nx = cx - fx * len * 0.12f, ny = cy - fy * len * 0.12f;
		Tri(tipX, tipY, lx, ly, nx, ny, c, a);
		Tri(tipX, tipY, nx, ny, qx, qy, c, a);
	}

	// Two teeth pointing down, 2r wide: a mutant.
	void Fang(float cx, float cy, float r, const Rgb& c, int a)
	{
		Tri(cx - r, cy - r * 0.8f, cx + r * 0.15f, cy - r * 0.8f, cx - r * 0.45f, cy + r, c, a);
		Tri(cx - r * 0.15f, cy - r * 0.8f, cx + r, cy - r * 0.8f, cx + r * 0.45f, cy + r, c, a);
	}

	void Diamond(float cx, float cy, float r, const Rgb& c, int a)
	{
		Tri(cx, cy - r, cx + r, cy, cx, cy + r, c, a);
		Tri(cx, cy - r, cx, cy + r, cx - r, cy, c, a);
	}

	void Square(float cx, float cy, float half, const Rgb& c, int a)
	{
		const int x0 = RoundI(cx - half), x1 = RoundI(cx + half) - 1;
		if (Inside(cx, cy, half * 1.5f + 1.0f))
		{
			Fill(x0, RoundI(cy - half), x1 - x0 + 1, RoundI(cy + half) - RoundI(cy - half), c, a);
			return;
		}
		for (int y = RoundI(cy - half); y < RoundI(cy + half); y++)
			Span(y, x0, x1, c, a);
	}

	void Outline(float cx, float cy, float half, float t, const Rgb& c, int a)
	{
		const int x0 = RoundI(cx - half), x1 = RoundI(cx + half) - 1, ti = t < 1 ? 1 : (int)t;
		for (int y = RoundI(cy - half); y < RoundI(cy + half); y++)
		{
			if (y < RoundI(cy - half) + ti || y >= RoundI(cy + half) - ti)
				Span(y, x0, x1, c, a);
			else
			{
				Span(y, x0, x0 + ti - 1, c, a);
				Span(y, x1 - ti + 1, x1, c, a);
			}
		}
	}

	// A word in the dot font, `scale` pixels a dot, its middle at (cx, cy), with a dark edge.
	void Text(int cx, int cy, const char* s, int scale, const Rgb& c, int a, bool edge = true)
	{
		const int w = racehud::TextW(s, scale), x0 = cx - w / 2, y0 = cy - 7 * scale / 2;
		for (int pass = edge ? 0 : 1; pass < 2; pass++)
		{
			const int o = pass == 0 ? (scale + 1) / 2 : 0;
			int x = x0;
			for (const char* p = s; *p; p++)
			{
				const unsigned char* g = racehud::Glyph(*p);
				for (int row = 0; row < 7; row++)
					for (int col = 0; col < 5; col++)
						if (g[row] & (0x10 >> col))
						{
							int run = 1; // the dots side by side in one rectangle
							while (col + run < 5 && (g[row] & (0x10 >> (col + run))))
								run++;
							const int px = x + col * scale - o, py = y0 + row * scale - o;
							if (pass == 0)
								Fill(px, py, run * scale + 2 * o, scale + 2 * o, look.dark, a * 3 / 4);
							else
								Fill(px, py, run * scale, scale, c, a);
							col += run;
						}
				x += 6 * scale;
			}
		}
	}

	// ---- the radar ----------------------------------------------------------------------------------------------------------------------

	// The whole radar for the player at view v, the model's things at client time now (the units' set came at m.unitsAt). blink: 0 or 1,
	// the half-second beat a zone being taken flashes on.
	void Radar(const Model& m, const View& v, const RadarBox& b, float now)
	{
		const int ps = b.radius >= 150 ? 3 : (b.radius >= 80 ? 2 : 1);
		const bool blink = ((int)(now * 2.0f)) % 2 == 0;

		// the dark disc, the rings at half and the whole range, the cross; the rim in the rail's purple with a dark edge outside it
		clipR = 0;
		if (!look.framed)
			Ring((float)b.cx, (float)b.cy, (float)b.radius + ps + 1, (float)ps + 1, look.dark, 200);
		Disc((float)b.cx, (float)b.cy, (float)b.radius, look.dark, BACK_ALPHA);
		if (cv.Backdrop(b, v))
			Disc((float)b.cx, (float)b.cy, (float)b.radius, look.dark, BACKDROP_DIM);
		clipX = b.cx;
		clipY = b.cy;
		clipR = b.radius;
		Ring((float)b.cx, (float)b.cy, b.radius * 0.5f, 1.0f, look.rail, 70);
		Span(b.cy, b.cx - b.radius, b.cx + b.radius, look.rail, 45);
		Fill(b.cx, b.cy - b.radius, 1, 2 * b.radius + 1, look.rail, 45);

		// the zones: a ring at their size in the holder's colour (amber, flashing, while one is being taken), the letter in the middle
		for (int i = 1; i <= MAX_ZONES; i++)
		{
			const Zone& z = m.zones[i];
			if (!z.have)
				continue;
			float px, py;
			const bool inside = ToRadar(v, b, z.x, z.y, px, py);
			const float rr = z.radius * b.radius / v.range;
			const Rgb col = SideColour(z.owner);
			const bool taking = z.taker != 0 && z.taker != z.owner;
			if (rr >= 3.0f)
				Ring(px, py, rr, (float)ps, taking && blink ? AMBER : col, 190);
			char letter[2] = {z.letter, 0};
			float lx = px, ly = py;
			if (!inside)
			{
				// an objective outside the range stands at the rim, in its direction, smaller
				ClipToRim(b, 5.0f * ps, lx, ly);
				Text(RoundI(lx), RoundI(ly), letter, ps > 1 ? ps - 1 : 1, taking ? AMBER : col, 230);
			}
			else
				Text(RoundI(lx), RoundI(ly), letter, ps, taking ? AMBER : col, 255);
			if (i == m.keyZone && inside)
				for (int e = 0; e < 2; e++) // the key zone: a second ring about its letter
					Ring(lx, ly, (float)(6 + 2 * e) * ps, 1.0f, e ? look.dark : Rgb{255, 255, 255}, 230);
			if (z.defended && inside)
			{
				char count[4];
				snprintf(count, sizeof(count), "%d", z.defenders > 9 ? 9 : z.defenders);
				Text(RoundI(lx) + 5 * ps, RoundI(ly) - 4 * ps, count, ps > 1 ? ps - 1 : 1, CUT, 230);
			}
		}

		// the nodes: a diamond, grey when free, the refinery's side's colour, hollow while a frame, a red ring when cut off
		for (int i = 1; i <= MAX_NODES; i++)
		{
			const Node& n = m.nodes[i];
			if (!n.have)
				continue;
			float px, py;
			if (!ToRadar(v, b, n.x, n.y, px, py))
				continue;
			const float r = 2.5f * ps;
			Diamond(px, py, r + 1, look.dark, 200);
			Diamond(px, py, r, SideColour(n.owner), 255);
			if (n.state == NODE_FRAME)
				Diamond(px, py, r * 0.45f, look.dark, 230);
			else if (n.state == NODE_CUTOFF && n.owner)
				Ring(px, py, r + 2.5f * ps, (float)ps, CUT, blink ? 255 : 150);
		}

		// the buildings: squares, hollow while a frame; an enemy one with a dark middle
		for (int i = 0; i < m.nBuildings; i++)
		{
			const Building& bd = m.buildings[i];
			float px, py;
			if (!ToRadar(v, b, bd.x, bd.y, px, py))
				continue;
			const float half = 2.0f * ps;
			Square(px, py, half + 1, look.dark, 200);
			if (bd.flags & BLD_FRAME)
				Outline(px, py, half, (float)ps > 1 ? ps - 1 : 1, SideColour(bd.side), 230);
			else
			{
				Square(px, py, half, SideColour(bd.side), 240);
				if (bd.side != m.side)
					Square(px, py, half * 0.4f, look.dark, 230);
			}
		}

		// the units of the last set: teammates as arrows, the commander's with a white heart, spotted enemies as discs fading out, vehicles
		// and the truck as larger squares
		const float since = now - m.unitsAt;
		for (int i = 0; i < m.nUnits; i++)
		{
			const Unit& u = m.units[i];
			const float alpha = UnitAlpha(u, since, m.hold);
			if (alpha <= 0.0f)
				continue;
			const int a = (int)(255 * alpha);
			float px, py;
			if (!ToRadar(v, b, u.x, u.y, px, py))
				continue;
			const Rgb col = SideColour(u.side);
			switch (u.kind)
			{
			case UNIT_ENEMY:
				Disc(px, py, 2.0f * ps + 1, look.dark, a * 3 / 4);
				Disc(px, py, 2.0f * ps, col, a);
				break;
			case UNIT_VEHICLE:
				Square(px, py, 3.0f * ps + 1, look.dark, a * 3 / 4);
				Square(px, py, 3.0f * ps, col, a);
				Arrow(px, py, 4.0f * ps, ScreenHeading(v, u.yaw), look.dark, a);
				break;
			case UNIT_TRUCK:
				Square(px, py, 4.0f * ps + 1, look.dark, a * 3 / 4);
				Square(px, py, 4.0f * ps, col, a);
				Square(px, py, 1.5f * ps, look.text, a);
				break;
			case UNIT_AI:
				Disc(px, py, 1.5f * ps, col, a * 3 / 4);
				break;
			case UNIT_FOEAI:
				Disc(px, py, 1.5f * ps + 1, look.dark, a * 3 / 4);
				Disc(px, py, 1.5f * ps, col, a);
				break;
			case UNIT_MUTANT:
				Fang(px, py, 3.0f * ps + 1.5f, look.dark, a * 3 / 4);
				Fang(px, py, 3.0f * ps, MUTANT, a);
				break;
			default:
				Arrow(px, py, 6.0f * ps + 2, ScreenHeading(v, u.yaw), look.dark, a * 3 / 4);
				Arrow(px, py, 6.0f * ps, ScreenHeading(v, u.yaw), col, a);
				if (u.kind == UNIT_COMMANDER)
					Disc(px, py, 1.0f * ps, SELF, a);
				break;
			}
			if (OfSquad(m, u))
				Chevron(px, py - 8.0f * ps, 4.0f * ps, (float)ps + 1, SQUAD, a);
		}

		// the commander's marks and the player's order: at the rim when outside the range
		for (int i = 0; i < m.nMarks; i++)
		{
			const Mark& k = m.marks[i];
			float px, py;
			if (!ToRadar(v, b, k.x, k.y, px, py))
				ClipToRim(b, 4.0f * ps, px, py);
			const float s = 3.0f * ps;
			switch (k.kind)
			{
			case MARK_ATTACK:
				for (int t = -1; t <= 1; t += 2)
					Tri(px - s, py - s * t, px - s + ps * 1.5f, py - s * t, px + s, py + s * t, MARK, 255),
						Tri(px - s, py - s * t, px + s - ps * 1.5f, py + s * t, px + s, py + s * t, MARK, 255);
				break;
			case MARK_DEFEND:
				Outline(px, py, s, (float)ps, MARK, 255);
				break;
			case MARK_SQUAD_ATTACK:
			case MARK_SQUAD_DEFEND:
			case MARK_SQUAD_MOVE:
				Chevron(px, py - 2.0f * ps, 5.0f * ps, (float)ps + 1, SQUAD, 255);
				Chevron(px, py + 2.0f * ps, 5.0f * ps, (float)ps + 1, SQUAD, 255);
				break;
			case MARK_ORDER:
				Diamond(px, py, s + ps, MARK, 255);
				Diamond(px, py, s - ps, look.dark, 255);
				break;
			case MARK_RALLY:
				// a flag: its pole and its pennant
				Fill(RoundI(px - s), RoundI(py - s), ps, RoundI(2 * s), MARK, 255);
				Tri(px - s + ps, py - s, px + s, py - s * 0.5f, px - s + ps, py, MARK, 255);
				break;
			default:
				Ring(px, py, s, (float)ps, MARK, 255);
				break;
			}
		}

		// the player in the middle (not on the commander's minimap, whose middle is the map's); north on the rim
		clipR = 0;
		if (!v.minimap)
		{
			const float selfAngle = v.rotate ? 0.0f : ScreenHeading(v, v.yaw);
			Arrow((float)b.cx, (float)b.cy, 7.0f * ps + 2, selfAngle, look.dark, 220);
			Arrow((float)b.cx, (float)b.cy, 7.0f * ps, selfAngle, SELF, 255);
		}
		if (look.framed)
			return;
		const float na = NorthAngle(v) * 3.14159265f / 180.0f;
		const float nr = b.radius - 5.0f * ps;
		Text(RoundI(b.cx + sinf(na) * nr), RoundI(b.cy - cosf(na) * nr), "N", ps, look.lit, 255);

		// the rim, and the range under it
		Ring((float)b.cx, (float)b.cy, (float)b.radius, (float)ps + 1, look.rail, 235);
		if (v.minimap)
			return;
		char range[16];
		snprintf(range, sizeof(range), "%d", (int)v.range);
		Text(b.cx, b.cy + b.radius + 6 * ps, range, ps > 1 ? ps - 1 : 1, look.det, 220);
	}

	// A line `t` pixels thick from (x0, y0) to (x1, y1), as squares along it (cut to the clip disc).
	void Line(float x0, float y0, float x1, float y1, float t, const Rgb& c, int a)
	{
		const float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy);
		const int steps = len < 1.0f ? 1 : (int)ceilf(len);
		const float h = t * 0.5f;
		int lastX = 1 << 30, lastY = 1 << 30;
		for (int i = 0; i <= steps && i <= 4096; i++)
		{
			const int x = RoundI(x0 + dx * i / steps - h), y = RoundI(y0 + dy * i / steps - h);
			if (x == lastX && y == lastY)
				continue;
			lastX = x;
			lastY = y;
			const int ti = t < 1.0f ? 1 : RoundI(t);
			for (int r = 0; r < ti; r++)
				Span(y + r, x, x + ti - 1, c, a);
		}
	}

	// The squad's sign: a chevron, half as high as it is wide; r: half its width.
	void Chevron(float cx, float cy, float r, float t, const Rgb& c, int a)
	{
		Line(cx - r, cy + r * 0.5f, cx, cy - r * 0.5f, t + 2, look.dark, a * 3 / 4);
		Line(cx, cy - r * 0.5f, cx + r, cy + r * 0.5f, t + 2, look.dark, a * 3 / 4);
		Line(cx - r, cy + r * 0.5f, cx, cy - r * 0.5f, t, c, a);
		Line(cx, cy - r * 0.5f, cx + r, cy + r * 0.5f, t, c, a);
	}

	// ---- the marks on the world (STRATEGY.txt 15.5): a dot in the mark's colour with its shape in it, and the distance under it ---------------

	// A mark's dot at (cx, cy), `side` pixels across; dist: units away (-1: none written). Through walls, as the objective dots are.
	void MarkDot(int kind, int cx, int cy, int side, int dist, float alpha)
	{
		if (alpha <= 0.0f)
			return;
		const int a = (int)(255 * alpha);
		const Rgb col = MarkColour(kind);
		const float r = side * 0.5f;
		clipR = 0;
		Disc((float)cx, (float)cy, r + 2, look.dark, ICON_BACK_ALPHA * a / 255);
		Ring((float)cx, (float)cy, r, r * 0.28f > 2 ? r * 0.28f : 2, col, a);
		const float s = r * 0.45f;
		switch (kind)
		{
		case MARK_SQUAD_ATTACK:
		case MARK_ATTACK: // a cross
			Line(cx - s, cy - s, cx + s, cy + s, r * 0.22f, col, a);
			Line(cx - s, cy + s, cx + s, cy - s, r * 0.22f, col, a);
			break;
		case MARK_SQUAD_DEFEND:
		case MARK_DEFEND: // a shield: a square
			Square((float)cx, (float)cy, s, col, a);
			break;
		case MARK_RALLY: // a flag
			Fill(RoundI(cx - s), RoundI(cy - s), side >= 24 ? 2 : 1, RoundI(2 * s), col, a);
			Tri(cx - s + 1, cy - s, cx + s, cy - s * 0.4f, cx - s + 1, cy + s * 0.2f, col, a);
			break;
		case MARK_ORDER: // a diamond
			Diamond((float)cx, (float)cy, s, col, a);
			break;
		default: // move: an arrow up
			Arrow((float)cx, (float)cy, s * 2.2f, 0.0f, col, a);
			break;
		}
		if (dist >= 0)
		{
			char text[16];
			if (dist >= 1000)
				snprintf(text, sizeof(text), "%d.%dK", dist / 1000, dist % 1000 / 100);
			else
				snprintf(text, sizeof(text), "%d", dist);
			const int scale = side >= 30 ? 2 : 1;
			Text(cx, cy + RoundI(r) + 4 + 4 * scale, text, scale, col, a);
		}
	}

	// ---- the world markers --------------------------------------------------------------------------------------------------------------

	// A capture zone's icon at (cx, cy), `side` pixels: the beacon in the holder's colour with the letter in it; while it is being taken a
	// ring of 24 cells round it fills amber with the progress (turning dashes when the server does not say how far); while neutral defenders
	// hold it, a skull and their count beside it.
	void ZoneMarker(const Zone& z, int cx, int cy, int side, float alpha, float now)
	{
		if (alpha <= 0.0f)
			return;
		const int a = (int)(255 * alpha);
		const Rgb col = SideColour(z.owner);
		clipR = 0;
		Disc((float)cx, (float)cy, side * 0.42f, look.dark, ICON_BACK_ALPHA * a / 255);
		cv.Icon(ICON_ZONE, cx, cy, side, col.r, col.g, col.b, a);
		const int scale = side >= 42 ? 3 : (side >= 26 ? 2 : 1);
		char letter[2] = {z.letter, 0};
		Text(cx, cy, letter, scale, col, a);

		const bool taking = z.taker != 0 && z.taker != z.owner;
		if (taking)
		{
			const int cells = 24;
			const float r0 = side * 0.56f, r1 = side * 0.64f;
			const int lit = z.progress >= 0 ? (z.progress * cells + 50) / 100 : -1;
			const int turn = (int)(now * 12.0f) % cells;
			for (int k = 0; k < cells; k++)
			{
				const float ang = (k + 0.5f) / cells * 2.0f * 3.14159265f;
				const float mx = cx + sinf(ang) * (r0 + r1) * 0.5f, my = cy - cosf(ang) * (r0 + r1) * 0.5f;
				bool on;
				if (lit >= 0)
					on = k < lit;
				else
					on = ((k - turn + cells) % cells) % 6 < 3;
				const float half = (r1 - r0) * 0.5f + 0.5f;
				Square(mx, my, half + 1, look.dark, a / 2);
				Square(mx, my, half, on ? AMBER : look.rail, on ? a : a / 2);
			}
		}
		if (z.defended)
		{
			const int sk = side * 2 / 5;
			const int sx = cx + side / 2 + sk / 2, sy = cy - side / 3;
			Disc((float)sx, (float)sy, sk * 0.45f, look.dark, ICON_BACK_ALPHA * a / 255);
			cv.Icon(ICON_SKULL, sx, sy, sk, NEUTRAL.r, NEUTRAL.g, NEUTRAL.b, a);
			char count[4];
			snprintf(count, sizeof(count), "%d", z.defenders > 99 ? 99 : z.defenders);
			const int cs = scale > 1 ? scale - 1 : 1;
			Text(sx + sk / 2 + racehud::TextW(count, cs) / 2 + 2, sy, count, cs, CUT, a);
		}
	}

	// A node's icon: a free node's grey crystal, a refinery in its side's colour (with a red ring round it when cut off), a frame's scaffold.
	void NodeMarker(const Node& n, int cx, int cy, int side, float alpha, float now)
	{
		if (alpha <= 0.0f)
			return;
		const int a = (int)(255 * alpha);
		bool cut = false;
		const int frame = NodeIcon(n, cut);
		const Rgb col = SideColour(n.owner);
		clipR = 0;
		Disc((float)cx, (float)cy, side * 0.42f, look.dark, ICON_BACK_ALPHA * a / 255);
		cv.Icon(frame, cx, cy, side, col.r, col.g, col.b, a);
		if (cut)
		{
			const bool blink = ((int)(now * 2.0f)) % 2 == 0;
			Ring((float)cx, (float)cy, side * 0.6f, side >= 30 ? 3.0f : 2.0f, CUT, blink ? a : a / 2);
		}
	}
};
} // namespace h9st
