// ---- H9 faction, bank and rank windows: the new look (cl_h9_arp_ui) ---------------------------------------------------------------------------
// The canvas those three windows (h9_faction_ui.h, h9_bank_ui.h, h9_rank_ui.h) are drawn on in the new look, over h9_arpkit_v2.h. The windows
// themselves are the same code in both looks: the same places, words, buttons, keys and commands. Here is only how a box, a button and a text of
// theirs look: which of the new faces a text has, and which of the new colours stands for one of the old. Pure, as h9_cmdui.h.
#pragma once

#include "h9_faction_ui.h"
#include "h9_arpkit_v2.h"

namespace h9fac
{
struct CanvasV2 : Canvas, NewLook
{
	explicit CanvasV2(cmdui::Ui& u) : ui(u), kit(u) { look = this; }

	int Width() override { return ui.G().Width(); }
	int Height() override { return ui.G().Height(); }

	void Fill(int x, int y, int w, int h, const Col& c, int a) override
	{
		Scale();
		if (Under(y) || w <= 0 || h <= 0)
			return;
		if (!c.r && !c.g && !c.b) // the window behind a question
		{
			cmdui::Pt p[8];
			const int n = kit.Shape(p, (float)x, (float)y, (float)w, (float)h, 16, 16);
			ui.Poly(p, n, cmdui::VOIDC, a + 30);
			return;
		}
		ui.Rect((float)x, (float)y, (float)w, (float)h, Map(c), a);
	}
	void Text(int font, int x, int y, const char* s, const Col& c) override
	{
		Scale();
		if (Under(y))
			return;
		char t[NOTE_LEN * 2 + 8];
		Clean(t, sizeof(t), s);
		// the "|" of a text that is typed is a line of its own
		const size_t n = strlen(t);
		const bool typed = font == F16, caret = typed && n && t[n - 1] == '|';
		if (caret)
			t[n - 1] = 0;
		int face;
		float px, track;
		Style(font, t, face, px, track);
		const cmdui::Rgb col = face == cmdui::F_DISPLAY && Is(c, LIT) && font != F13B ? cmdui::TEXT : Map(c);
		const float mid = y + FONT_DEF[font].size * 0.61f * scale;
		const int e = ui.Text((float)x, mid, t, face, px, col, 255, cmdui::AL_LEFT, track, true, false);
		if (caret)
			ui.Rect((float)(e + ui.Si(3)), mid - ui.S(12), fmaxf(2, ui.S(2)), ui.S(24), cmdui::ORANGE, 255);
	}
	int TextW(int font, const char* s) override
	{
		Scale();
		char t[NOTE_LEN * 2 + 8];
		Clean(t, sizeof(t), s);
		int face;
		float px, track;
		Style(font, t, face, px, track);
		return ui.TextW(t, face, px, track);
	}

	// ---- NewLook
	void Frame(int x, int y, int w, int h, int bar, int lit) override
	{
		Scale();
		if (stopY > 0)
			h = stopY - y;
		const float fx = (float)x, fy = (float)y, fw = (float)w, fh = (float)h, b = (float)bar;
		kit.Panel(fx, fy, fw, fh, 16);
		ui.Grad(fx + ui.S(18), fy + 1, fw - ui.S(19), fminf(b, fh) - 1, cmdui::RAISED, ui.Ground(200), cmdui::BG, 0);
		const float my = fy + 32 * scale;
		for (int i = 0; i < 2; i++)
		{
			const float ox = fx + ui.S(26.0f + i * 9);
			const cmdui::Pt v[3] = {{ox, my - ui.S(12)}, {ox + ui.S(9), my}, {ox, my + ui.S(12)}};
			ui.Stroke(v, 3, ui.S(3), cmdui::ORANGE, 255);
		}
		if (stopY <= 0)
			ui.Rect(fx + 1, fy + b, fw - 2, 1, cmdui::LINE, 255);
		// the edges that size the window
		const float t = fmaxf(2, ui.S(2));
		if (lit & HOLD_LEFT)
			ui.Rect(fx, fy + ui.S(16), t, fh - ui.S(16), cmdui::PURPLE, 255);
		if (lit & HOLD_RIGHT)
			ui.Rect(fx + fw - t, fy, t, fh - ui.S(16), cmdui::PURPLE, 255);
		if (lit & HOLD_TOP)
			ui.Rect(fx + ui.S(16), fy, fw - ui.S(16), t, cmdui::PURPLE, 255);
		if (lit & HOLD_LOW)
			ui.Rect(fx, fy + fh - t, fw - ui.S(16), t, cmdui::PURPLE, 255);
	}
	void Title(int x, int yMid, int most, const char* s) override
	{
		const float in = ui.S(20);
		float px = 24;
		while (px > 17 && ui.TextW(s, cmdui::F_DISPLAY, T(px), 3) > most - in)
			px -= 1;
		kit.Word(x + in, (float)yMid, s, cmdui::F_DISPLAY, T(px), cmdui::TEXT, cmdui::AL_LEFT, 3, most - in, true);
	}
	void Chip(int right, int yMid, const char* s) override
	{
		const float px = T(13), w = ui.TextW(s, cmdui::F_DISPLAY, px, 1.6f) + ui.S(26), h = ui.S(30);
		cmdui::Pt p[8];
		const int n = kit.Shape(p, right - w, yMid - h / 2, w, h, 6, 6);
		ui.Poly(p, n, cmdui::ORANGE, 40);
		ui.Outline(p, n, ui.Hair(), cmdui::ORANGE, 200);
		ui.Text(right - w / 2, (float)yMid, s, cmdui::F_DISPLAY, px, cmdui::ORANGE, 255, cmdui::AL_CENTRE, 1.6f, true, false);
	}
	void TitleButton(int x, int y, int w, int h, char kind, bool hot) override
	{
		kit.TitleBtn((float)x, (float)y, (float)w, (float)h, kind == 'X' ? arpkit::ArpKit::TB_CLOSE : kind == '_' ? arpkit::ArpKit::TB_MIN : kind == 'V' ? arpkit::ArpKit::TB_UNROLL : arpkit::ArpKit::TB_ROLL, hot);
	}
	void Box(int x, int y, int w, int h, const Col& fill, int a, const Col& line) override
	{
		if (Under(y))
			return;
		const float fx = (float)x, fy = (float)y, fw = (float)w, fh = (float)h;
		if (fill.r == 26 && a >= 250) // what stands over the window
		{
			kit.Panel(fx, fy, fw, fh, 14, 252);
			return;
		}
		cmdui::Pt p[8];
		const float cut = h > ui.S(110) ? 12.0f : 7.0f;
		const int n = kit.Shape(p, fx, fy, fw, fh, cut, cut);
		if (fill.r == 4) // what is typed stands in it
		{
			ui.Poly(p, n, cmdui::VOIDC, 235);
			ui.Outline(p, n, fmaxf(ui.Hair(), ui.S(1.5f)), cmdui::ORANGE, 255);
			return;
		}
		if (Is(fill, HOT))
		{
			const bool on = a >= 120; // chosen; else under the mouse
			ui.Poly(p, n, on ? cmdui::PURPLE_DEEP : cmdui::RAISED, on ? 120 + (a > 170 ? 30 : 0) : 235);
			if (on)
				ui.Grad(fx + ui.S(cut), fy + 1, fw * 0.6f, fh - 2, cmdui::PURPLE, 46, cmdui::PURPLE, 0, true);
			ui.Outline(p, n, ui.Hair(), on ? cmdui::PURPLE : cmdui::EDGE, 255);
			return;
		}
		if (Is(fill, NIGHT))
		{
			const bool says = Is(line, WARN) || Is(line, BAD);
			ui.Poly(p, n, says ? Map(line) : h > ui.S(110) ? cmdui::VOIDC : cmdui::SURFACE, says ? 30 : ui.Ground(170));
			ui.Outline(p, n, ui.Hair(), says ? Map(line) : Is(line, RAIL) ? cmdui::EDGE : Is(line, LIT) ? cmdui::PURPLE : cmdui::LINE, says ? 200 : ui.Frame(255));
			return;
		}
		// a side's own colour
		ui.G().Exact(true);
		ui.Poly(p, n, Raw(fill), a * 7 / 10);
		ui.Outline(p, n, ui.Hair(), Raw(line), 200);
		ui.G().Exact(false);
	}
	void Button(int x, int y, int w, int h, const char* s, bool on, bool hot, const Col& c) override
	{
		if (Under(y))
			return;
		char t[80];
		Clean(t, sizeof(t), s);
		const float fx = (float)x, fy = (float)y, fw = (float)w, fh = (float)h, mx = fx + fw / 2, my = fy + fh / 2;
		const bool bad = Is(c, BAD), good = Is(c, OK), money = (unsigned char)t[0] == 0xA2 || t[0] == '$' || (t[0] >= '0' && t[0] <= '9') || !strncmp(t, "BUY ", 4), cross = !strcmp(t, "X");
		const int kind = !on ? cmdui::ST_OFF : bad ? cmdui::ST_DANGER : hot ? cmdui::ST_HOT : cmdui::ST_NORMAL;
		cmdui::Pt p[8];
		const float cut = h < ui.S(38) ? 6.0f : 8.0f;
		const int n = kit.Shape(p, fx, fy, fw, fh, cut, cut);
		cmdui::Rgb col = kind == cmdui::ST_OFF ? cmdui::FAINT : bad ? cmdui::BAD : hot ? cmdui::ON_ORANGE : good ? cmdui::GOOD : cmdui::TEXT;
		if (kind == cmdui::ST_HOT)
		{
			ui.Glow(p, n, cmdui::ORANGE, 80, ui.S(8));
			ui.Poly(p, n, cmdui::ORANGE_HOT, 255, &cmdui::ORANGE, 255);
		}
		else if (kind == cmdui::ST_DANGER)
		{
			ui.Poly(p, n, cmdui::BAD, hot ? 110 : 46);
			ui.Outline(p, n, ui.Hair(), cmdui::BAD, hot ? 255 : 200);
			if (hot)
				col = cmdui::TEXT;
		}
		else
		{
			ui.Poly(p, n, on ? cmdui::RAISED : cmdui::SURFACE, 220);
			ui.Outline(p, n, ui.Hair(), on ? cmdui::EDGE : cmdui::LINE, 255);
		}
		if (cross)
		{
			const float q = fh * 0.17f;
			ui.Line(mx - q, my - q, mx + q, my + q, fmaxf(1.5f, ui.S(2)), col, 255);
			ui.Line(mx + q, my - q, mx - q, my + q, fmaxf(1.5f, ui.S(2)), col, 255);
			return;
		}
		// words too long for it are set smaller before they are cut
		int face = money ? cmdui::F_MONO : cmdui::F_DISPLAY;
		float track = money ? 0.0f : 1.4f, px = money ? 20.0f : 14.0f;
		while (px > 9 && ui.TextW(t, face, T(px), track) > fw - ui.S(12))
			px -= 0.5f;
		if (!money && ui.TextW(t, face, T(px), track) > fw - ui.S(12)) // and then in the narrow face
			for (face = cmdui::F_BODY_BOLD, track = 0, px = 17; px > 9 && ui.TextW(t, face, T(px), track) > fw - ui.S(6);)
				px -= 0.5f;
		char fit[80];
		ui.Fit(fit, sizeof(fit), t, face, T(px), fw - ui.S(6), track);
		ui.Text(mx, my, fit, face, T(px), col, 255, cmdui::AL_CENTRE, track, true, false);
	}
	void Tab(int x, int y, int w, int h, const char* s, bool on, bool hot) override
	{
		if (Under(y))
			return;
		const float fx = (float)x, fy = (float)y, fw = (float)w, fh = (float)h, d = ui.S(9);
		const cmdui::Pt p[4] = {{fx + d, fy}, {fx + fw, fy}, {fx + fw - d, fy + fh}, {fx, fy + fh}};
		const cmdui::Rgb low = cmdui::PURPLE_DEEP;
		if (on)
			ui.Poly(p, 4, cmdui::Mix(cmdui::PURPLE_DEEP, cmdui::PURPLE, 0.25f), 210, &low, 210);
		else
			ui.Poly(p, 4, hot ? cmdui::RAISED : cmdui::SURFACE, hot ? 235 : 170);
		ui.Outline(p, 4, ui.Hair(), on ? cmdui::PURPLE : hot ? cmdui::EDGE : cmdui::LINE, 255);
		if (on)
			ui.Rect(fx, fy + fh - fmaxf(2, ui.S(3)), fw - d, fmaxf(2, ui.S(3)), cmdui::ORANGE, 255);
		ui.Text(fx + fw / 2, fy + fh / 2, s, cmdui::F_DISPLAY, T(14), on || hot ? cmdui::TEXT : cmdui::MUTED, 255, cmdui::AL_CENTRE, 1.4f, true, false);
	}
	void Tick(int x, int y, int side, bool on, bool live) override
	{
		if (Under(y))
			return;
		const float fx = (float)x, fy = (float)y, q = (float)side;
		cmdui::Pt p[8];
		const int n = kit.Shape(p, fx, fy, q, q, 5, 5);
		ui.Poly(p, n, on && live ? cmdui::GOOD : cmdui::VOIDC, on && live ? 60 : 210);
		ui.Outline(p, n, ui.Hair(), on && live ? cmdui::GOOD : live ? cmdui::EDGE : cmdui::LINE, 255);
		if (!on)
			return;
		const cmdui::Pt v[3] = {{fx + q * 0.25f, fy + q * 0.52f}, {fx + q * 0.43f, fy + q * 0.70f}, {fx + q * 0.76f, fy + q * 0.30f}};
		ui.Stroke(v, 3, fmaxf(1.5f, ui.S(2.4f)), live ? cmdui::GOOD : cmdui::MUTED, 255);
	}
	void Dot(int x, int y, int d, const Col& c) override
	{
		if (!Under(y))
			ui.Circle(x + d / 2.0f, y + d / 2.0f, d * 0.46f, Map(c), 255);
	}
	void Bar(int x, int y, int w, int h, int ty, int th) override
	{
		if (Under(y))
			return;
		ui.Rect((float)x, (float)y, (float)w, (float)h, cmdui::VOIDC, 200);
		ui.Rect((float)x, (float)ty, (float)w, (float)th, h == th ? cmdui::EDGE : cmdui::PURPLE, h == th ? 120 : 255);
	}
	void Rule(int x0, int x1, int y, const Col& c) override
	{
		// the one under the title is the frame's
		if (Under(y + (int)(8 * scale)) || (Is(c, RAIL) && x1 - x0 > 480 * scale))
			return;
		ui.Rect((float)x0, (float)y, (float)(x1 - x0), 1, cmdui::LINE, 255);
		ui.Rect((float)x0, (float)y, fminf(ui.S(28), (float)(x1 - x0)), 1, cmdui::ORANGE, 220);
	}
	void Progress(int x, int y, int w, int h, float part, const Col& c) override
	{
		if (!Under(y))
			kit.SegBar((float)x, (float)y, (float)w, (float)h, part, Map(c), cmdui::LINE, 8, 3);
	}
	void Warning(int x, int yMid, const Col& c) override
	{
		if (!Under(yMid))
			ui.Icon("alert", (float)x, yMid - ui.S(10), ui.S(20), Map(c));
	}
	// Words and, after five spaces, "ESC CLOSES": in the new look a sentence and the key
	void Foot(int x, int right, int line, int yMid, const char* s, int most) override
	{
		if (Under(line))
			return;
		ui.Rect((float)x, (float)line, (float)(right - x), 1, cmdui::LINE, 255);
		const char* esc = strstr(s, "ESC CLOSES");
		char t[96];
		int n = 0;
		for (const char* q = s; *q && q != esc && n < (int)sizeof(t) - 1; q++)
			t[n++] = n && *q >= 'A' && *q <= 'Z' ? (char)(*q + 32) : *q;
		while (n && t[n - 1] == ' ')
			n--;
		t[n] = 0;
		const float px = T(20), kp = T(15), keyW = esc ? fmaxf(ui.S(24), ui.TextW("ESC", cmdui::F_MONO, kp) + ui.S(12)) + ui.S(8) + ui.TextW("closes", cmdui::F_BODY, px) : 0;
		float cx = (float)x;
		if (n)
			cx = kit.Word(cx, (float)yMid, t, cmdui::F_BODY, px, cmdui::MUTED, cmdui::AL_LEFT, 0, most - keyW - ui.S(24)) + ui.S(24);
		if (esc)
		{
			const float kw = kit.Keycap(cx, yMid - ui.S(12), "ESC", 24, cmdui::ST_NORMAL, kp);
			ui.Text(cx + kw + ui.S(8), (float)yMid, "closes", cmdui::F_BODY, px, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true, false);
		}
	}

private:
	cmdui::Ui& ui;
	arpkit::ArpKit kit;
	float m_ref = 1; // the window's own scale at 1080p's sizes, which the painter's (never under a half) may be larger than

	// The windows are measured in the units of 1280 x 720, the painter in those of 1920 x 1080
	void Scale()
	{
		const float s = scale / 1.5f;
		if (m_ref == s && ui.Scale() == (s < 0.5f ? 0.5f : s))
			return;
		m_ref = s;
		ui.ScaleTo(s);
	}
	// A size of text at the reference: never too small to read
	float T(float px) const { return (px * m_ref < 9.5f ? 9.5f : px * m_ref) / ui.Scale(); }
	// under the title bar of a window that is rolled up
	bool Under(int y) const { return stopY > 0 && y >= stopY; }

	static bool Is(const Col& a, const Col& b) { return a.r == b.r && a.g == b.g && a.b == b.b; }
	static cmdui::Rgb Raw(const Col& c) { return {(uint8_t)c.r, (uint8_t)c.g, (uint8_t)c.b}; }
	static cmdui::Rgb Map(const Col& c)
	{
		static const struct
		{
			Col from;
			cmdui::Rgb to;
		} all[] = {{TXT, cmdui::TEXT}, {DET, cmdui::MUTED}, {LIT, cmdui::PURPLE}, {OK, cmdui::GOOD}, {WARN, cmdui::WARN}, {BAD, cmdui::BAD}, {RAIL, cmdui::EDGE}, {EDGE, cmdui::LINE}, {OFFLINE, cmdui::LINE},
			{OFFTEXT, cmdui::FAINT}, {{90, 82, 104}, cmdui::FAINT}, {{120, 110, 140}, cmdui::FAINT}, {NIGHT, cmdui::SURFACE}, {HOT, cmdui::PURPLE_DEEP}};
		for (const auto& k : all)
			if (Is(k.from, c))
				return k.to;
		return Raw(c);
	}
	// The credit sign stands close to its number here
	static void Clean(char* out, int size, const char* s)
	{
		int n = 0;
		for (; *s && n < size - 1; s++)
		{
			out[n++] = *s;
			if ((unsigned char)*s == 0xA2 && s[1] == ' ')
				s++;
		}
		out[n] = 0;
	}
	// Which face and size a text has: numbers alone in the one for numbers, words in capitals in the one for titles, everything else in the plain one
	void Style(int font, const char* s, int& face, float& px, float& track) const
	{
		static const float body[FONTS] = {18, 20, 20, 21, 21, 23, 23, 24, 24, 25, 30, 31};
		int low = 0, high = 0, digits = 0, other = 0;
		for (const char* q = s; *q; q++)
		{
			const unsigned char c = (unsigned char)*q;
			if (c >= '0' && c <= '9')
				digits++;
			else if (c >= 'a' && c <= 'z')
				low++;
			else if (c >= 'A' && c <= 'Z')
				high++;
			else if (c > 127 && c != 0xA2)
				other++;
		}
		track = 0;
		px = body[font];
		face = FONT_DEF[font].bold ? cmdui::F_BODY_BOLD : cmdui::F_BODY;
		if (font == F16 || (digits && !low && !high && !other))
			face = cmdui::F_MONO, px -= 1;
		else if (!low && !other && high > 1 && (font <= F12B || font == F13B || font == F14B))
			face = cmdui::F_DISPLAY, px = font == F14B ? 16.0f : font == F13B ? 14.0f : 12.5f, track = 1.6f;
		if (face == cmdui::F_DISPLAY && (px < 13 ? m_ref < 0.85f : m_ref < 0.6f)) // on a small screen the wide letters of a list's heads would run into one another
			face = cmdui::F_BODY_BOLD, px = 16, track = 0.4f;
		px = T(px);
	}
};
} // namespace h9fac
