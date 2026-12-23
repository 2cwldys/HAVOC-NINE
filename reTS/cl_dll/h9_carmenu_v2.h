// ---- H9 rally menus in the new look -------------------------------------------------------------------------------------------------------
// The main menu, the car menu and Customise of rally (vgui_H9RallyMenu.cpp) drawn with the command UI's pieces, on the places of h9_carmenu_calc.h:
// the same words, buttons, keys and bars. Pure, as h9_cmdui.h: tests\render_carmenu_v2.cpp draws the three screens over the CPU rasteriser.
#pragma once

#include "h9_longtext_v2.h" // a text in lines
#include "h9_carmenu_calc.h"

namespace carmenu2
{
using namespace cmdui;
using carmenu::Box;

struct Rc
{
	float x, y, w, h;
};
enum
{
	B_NORMAL,
	B_HOT,  // under the mouse
	B_SEL   // the make or the class of parts whose choices show
};

struct Painter
{
	Ui& ui;
	arpkit::ArpKit kit;
	explicit Painter(Ui& u) : ui(u), kit(u) {}

	// the menus' 640 x 480 units in pixels
	float PX(float v) const { return v * ui.G().Width() / 640.0f; }
	float PY(float v) const { return v * ui.G().Height() / 480.0f; }
	Rc In(const Box& b, float ox = 0, float oy = 0) const { return {floorf(PX(b.x + ox)), floorf(PY(b.y + oy)), floorf(PX(b.w)), floorf(PY(b.h))}; }

	// Today's buttons of a kind of part reach under the parts' own, those under the part's window, and Spectate into the car's window. The places that take
	// the mouse stay; what is drawn ends where the next begins.
	static Box ClassDrawn(int i) { Box b = carmenu::CustClassButton(i); b.w = carmenu::kCustPartsPanel.x - b.x - 3; return b; }
	static Box PartDrawn(Box b) { b.w = carmenu::kCustInfoWindow.x - carmenu::kCustPartsPanel.x - 3; return b; }
	static Box CarWindowDrawn() { Box b = carmenu::kCarModelWindow; b.y += 8, b.h -= 8; return b; }

	// All of the screen but the window the car turns in (w 0: none), and that window's frame
	void Ground(const Box& hole)
	{
		const float W = (float)ui.G().Width(), H = (float)ui.G().Height();
		const Rgb c = VOIDC;
		if (hole.w <= 0)
			ui.Rect(0, 0, W, H, c, 255);
		else
		{
			const Rc r = In(hole);
			ui.Rect(0, 0, r.x, H, c, 255);
			ui.Rect(r.x + r.w, 0, W - r.x - r.w, H, c, 255);
			ui.Rect(r.x, 0, r.w, r.y, c, 255);
			ui.Rect(r.x, r.y + r.h, r.w, H - r.y - r.h, c, 255);
			ui.Rect(r.x, r.y, r.w, 1, EDGE, 255);
			ui.Rect(r.x, r.y + r.h - 1, r.w, 1, EDGE, 255);
			ui.Rect(r.x, r.y, 1, r.h, EDGE, 255);
			ui.Rect(r.x + r.w - 1, r.y, 1, r.h, EDGE, 255);
			const float a = ui.S(26), t = fmaxf(2, ui.S(3));
			for (int i = 0; i < 4; i++)
			{
				const float cx = i & 1 ? r.x + r.w : r.x, cy = i & 2 ? r.y + r.h : r.y;
				ui.Rect(i & 1 ? cx - a : cx, i & 2 ? cy - t : cy, a, t, ORANGE, 255);
				ui.Rect(i & 1 ? cx - t : cx, i & 2 ? cy - a : cy, t, a, ORANGE, 255);
			}
		}
	}
	static const char* Caps(char* out, int size, const char* s)
	{
		int n = 0;
		for (; *s && n < size - 1; s++)
			out[n++] = *s >= 'a' && *s <= 'z' ? (char)(*s - 32) : *s;
		out[n] = 0;
		return out;
	}
	void Title(const Box& at, const char* text)
	{
		char s[96];
		Caps(s, sizeof(s), text);
		const float x = PX(at.x), h = PY(46), y = PY(at.y) + ui.S(18);
		ui.Grad(0, 0, (float)ui.G().Width(), h, RAISED, 200, VOIDC, 0);
		ui.Rect(0, floorf(h), (float)ui.G().Width(), 1, LINE, 255);
		ui.Rect(x, floorf(h), ui.S(56), fmaxf(1, ui.S(2)), ORANGE, 255);
		for (int i = 0; i < 2; i++)
		{
			const float ox = x + ui.S(i * 10.0f);
			const Pt v[3] = {{ox, y - ui.S(13)}, {ox + ui.S(10), y}, {ox, y + ui.S(13)}};
			ui.Stroke(v, 3, ui.S(3), ORANGE, 255);
		}
		kit.Word(x + ui.S(38), y, s, F_DISPLAY, 28, TEXT, AL_LEFT, 3, ui.G().Width() - x - ui.S(60), true);
	}
	// a word over a column, from the place of its label
	void Head(const Box& at, const char* s, float ox = 0, float oy = 0)
	{
		const float x = PX(at.x + ox), y = PY(at.y + oy) + ui.S(20);
		ui.Text(x, y, s, F_DISPLAY, kit.P(18, 10), PURPLE, 255, AL_LEFT, 2, true, false);
		ui.Rect(x, floorf(y + ui.S(18)), ui.S(28), fmaxf(1, ui.S(2)), ORANGE, 255);
	}
	void Money(int money)
	{
		char sz[64];
		carmenu::MoneyText(money, sz, sizeof(sz));
		ui.Text(PX(carmenu::kMoneyLabel.x), PY(carmenu::kMoneyLabel.y) + ui.S(24), sz, F_MONO, Px(23, sz, F_MONO, PX(604 - carmenu::kMoneyLabel.x) - ui.S(12)), GOOD, 255, AL_LEFT, 0, true, false);
	}
	void Button(const Rc& r, const char* text, int state, const char* key = nullptr)
	{
		char s[64];
		Caps(s, sizeof(s), text);
		Pt p[8];
		const int n = kit.Shape(p, r.x, r.y, r.w, r.h, 8, 8);
		const bool hot = state == B_HOT, sel = state == B_SEL;
		if (hot)
		{
			ui.Glow(p, n, ORANGE, 80, ui.S(8));
			ui.Poly(p, n, ORANGE_HOT, 255, &ORANGE, 255);
		}
		else
		{
			ui.Poly(p, n, sel ? PURPLE_DEEP : RAISED, sel ? 200 : 230);
			ui.Outline(p, n, ui.Hair(), sel ? PURPLE : EDGE, 255);
		}
		const float mid = r.y + r.h / 2;
		float x = r.x + ui.S(16);
		if (key)
		{
			const float k = fminf(24, r.h / ui.Scale() - 8);
			if (hot)
				ui.Text(x + ui.S(k) / 2, mid, key, F_MONO, 17, ON_ORANGE, 255, AL_CENTRE, 0, true, false);
			else
				kit.Keycap(x, floorf(mid - ui.S(k) / 2), key, k);
			x += ui.S(k) + ui.S(12);
		}
		const float room = r.x + r.w - ui.S(8) - x;
		float px = 17;
		while (px * ui.Scale() > 9 && ui.TextW(s, F_DISPLAY, px, 1.4f) > room)
			px -= 0.5f;
		int face = F_DISPLAY;
		float track = 1.4f;
		if (ui.TextW(s, face, px, track) > room)
		{
			// the narrower face, smaller down to 8 pixels, then as it is written instead of in capitals
			face = F_BODY_BOLD, track = 0, px = kit.P(18, 10);
			while (px * ui.Scale() > 8 && ui.TextW(s, face, px) > room)
				px -= 0.5f;
			if (ui.TextW(s, face, px) > room)
				snprintf(s, sizeof(s), "%s", text);
		}
		char fit[64];
		ui.Fit(fit, sizeof(fit), s, face, px, room, track);
		ui.Text(x, mid, fit, face, px, hot ? ON_ORANGE : TEXT, 255, AL_LEFT, track, true, false);
	}
	void Window(const Rc& r)
	{
		kit.Panel(r.x, r.y, r.w, r.h, 14, 250, true, false);
	}
	// what a car has in green, and what the parts add to it
	void VBar(const Rc& r, int stat, int total)
	{
		const float sg = ui.S(7), gp = fmaxf(1, ui.S(3));
		const int n = (int)((r.h + gp) / (sg + gp));
		for (int i = 0; i < n; i++)
		{
			const float at = (i + 0.5f) * 100 / n, y = r.y + r.h - (i + 1) * (sg + gp) + gp;
			ui.Rect(r.x, y, r.w, sg, at <= stat ? GOOD : (at <= total ? ORANGE : LINE), at <= total ? 255 : 170);
		}
	}
	float Px(float px, const char* s, int face, float room)
	{
		while (px * ui.Scale() > 9 && ui.TextW(s, face, px) > room)
			px -= 0.5f;
		return px;
	}

	// ---- the three screens' own parts
	void MapInfo(const char* text)
	{
		const Rc r = In(carmenu::kMapInfo);
		const float end = r.y + r.h;
		longtext::Lines(ui, r.x, r.y, (float)ui.G().Width() - r.x - ui.S(10), text, F_BODY, kit.P(20, 10), 26, MUTED, r.y, end);
	}
	void Inventory(const int stat[3], const int total[3])
	{
		const Box& w = carmenu::kPartsWindow;
		Window(In(w));
		Head(carmenu::kPartsTitle, "INVENTORY", w.x, w.y);
		static const char* const names[3] = {"Accel", "Handling", "TopSpeed"};
		for (int i = 0; i < 3; i++)
		{
			const Rc b = In(carmenu::PartsBar(i), w.x, w.y);
			VBar(b, stat[i], total[i]);
			ui.Text(b.x + b.w / 2, PY(w.y + carmenu::PartsInfoY()) + ui.S(14), names[i], F_BODY, kit.P(20, 9), MUTED, 255, AL_CENTRE, 0, true, false);
		}
	}
	void Statistics(const int stat[3])
	{
		const Box& w = carmenu::kCarStatWindow;
		Window(In(w));
		Head(carmenu::kCarStatTitle, "STATISTICS", w.x, w.y);
		static const char* const names[3] = {"Acceleration:", "Handling:", "TopSpeed:"};
		for (int i = 0; i < 3; i++)
		{
			const float y = carmenu::kCarStatRow0 + carmenu::kCarStatPitch * i;
			const Rc b = In(Box{carmenu::kCarStatBarX, y, carmenu::kCarStatBarW, carmenu::kCarStatBarH}, w.x, w.y);
			ui.Text(PX(w.x + carmenu::kCarStatLabelX), b.y + b.h / 2, names[i], F_BODY, kit.P(21, 10), MUTED, 255, AL_LEFT, 0, true, false);
			kit.SegBar(b.x, floorf(b.y + b.h * 0.2f), b.w, floorf(b.h * 0.6f), stat[i] / 100.0f, GOOD, LINE, 7, 3);
		}
	}
	void PartInfo(const char* name, const char* effect, const char* cost)
	{
		const Box& w = carmenu::kCustInfoWindow;
		const Rc r = In(w), t = In(carmenu::CustInfoText(), w.x, w.y);
		Window(r);
		Head(carmenu::kCustInfoTitle, "PART INFO", w.x, w.y);
		ui.Text(t.x, t.y + ui.S(16), name, F_BODY_BOLD, kit.P(25, 11), TEXT, 255, AL_LEFT, 0, true, false);
		// from their labels' place, or as far left of it as their length needs
		const float ex = PX(w.x + carmenu::kCustEffect.x), right = r.x + r.w - ui.S(18);
		const float ew = (float)ui.TextW(effect, F_BODY, kit.P(21, 10));
		ui.Text(ex + ew > right ? right - ew : ex, PY(w.y + carmenu::kCustEffect.y) + ui.S(14), effect, F_BODY, kit.P(21, 10), GOOD, 255, AL_LEFT, 0, true, false);
		ui.Text(ex, PY(w.y + carmenu::kCustCost.y) + ui.S(14), cost, F_MONO, kit.P(21, 10), WARN, 255, AL_LEFT, 0, true, false);
	}
	void Hint(const char* s)
	{
		const Box& w = carmenu::kCarModelWindow;
		ui.Text(PX(w.x + carmenu::kCarModelHint.x), PY(w.y + carmenu::kCarModelHint.y) + ui.S(14), s, F_BODY, kit.P(20, 10), MUTED, 255, AL_LEFT, 0, true, true);
	}
};
} // namespace carmenu2
