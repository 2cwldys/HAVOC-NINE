// ---- H9 long text in the new look (cl_h9_arp_ui 1) ----------------------------------------------------------------------------------------
// The window of a long text (vgui_MOTDWindow.cpp: the message of the day, a map's briefing), and text in lines, which the rally menus use too: the
// window's frame and title, its lines within what the scroll panel shows, its button and its scroll bar. Pure, as h9_cmdui.h.
#pragma once

#include "h9_arpkit_v2.h"

namespace longtext
{
using namespace cmdui;

const float TEXT_PX = 21, LINE_H = 28;

// A text in lines w wide from x, y, broken at its own ends of line and at spaces; a word wider than a line is broken between its letters. Returns the
// height of all of it. Lines that are not wholly between clip0 and clip1 are not drawn.
inline float Lines(Ui& ui, float x, float y, float w, const char* text, int face, float px, float lineH, Rgb c, float clip0, float clip1, bool draw = true)
{
	const float y0 = y, lh = ui.S(lineH);
	char cur[256] = "";
	const auto put = [&]()
	{
		if (draw && cur[0] && y >= clip0 - 1 && y + lh <= clip1 + 1)
			ui.Text(x, y + lh / 2, cur, face, px, c, 255, AL_LEFT, 0, true, false);
		y += lh;
		cur[0] = 0;
	};
	for (const char* p = text; *p;)
	{
		if (*p == '\n')
		{
			put();
			p++;
			continue;
		}
		if (*p == '\r')
		{
			p++;
			continue;
		}
		// the next word with the spaces before it: a text's own indents stay
		const char* e = p;
		while (*e == ' ' || *e == '\t')
			e++;
		while (*e && *e != ' ' && *e != '\t' && *e != '\n' && *e != '\r')
			e++;
		int have = (int)strlen(cur), take = (int)(e - p);
		if (have + take < (int)sizeof(cur) - 1)
		{
			memcpy(cur + have, p, take);
			for (int i = have; i < have + take; i++)
				if (cur[i] == '\t')
					cur[i] = ' ';
			cur[have + take] = 0;
			if (ui.TextW(cur, face, px) <= w)
			{
				p = e;
				continue;
			}
			cur[have] = 0;
		}
		if (have)
		{
			put();
			while (*p == ' ' || *p == '\t')
				p++;
			continue;
		}
		// alone on its line and still too wide
		int n = 0;
		while (p + n < e && n < (int)sizeof(cur) - 1)
		{
			cur[n] = p[n] == '\t' ? ' ' : p[n];
			cur[n + 1] = 0;
			if (n > 0 && ui.TextW(cur, face, px) > w)
				break;
			n++;
		}
		cur[n] = 0;
		p += n;
		put();
	}
	if (cur[0])
		put();
	return y - y0;
}

// The window: its frame, the head with the title. Returns the head's height.
inline float HeadH(Ui& ui) { return ui.S(58); }
inline void Frame(Ui& ui, float x, float y, float w, float h, const char* title)
{
	arpkit::ArpKit kit(ui);
	kit.Panel(x, y, w, h, 16);
	const float hh = HeadH(ui), my = y + hh / 2;
	ui.Grad(x + ui.S(18), y + 1, w - ui.S(19), hh - 1, RAISED, ui.Ground(200), BG, 0);
	for (int i = 0; i < 2; i++)
	{
		const float ox = x + ui.S(26.0f + i * 9);
		const Pt v[3] = {{ox, my - ui.S(12)}, {ox + ui.S(9), my}, {ox, my + ui.S(12)}};
		ui.Stroke(v, 3, ui.S(3), ORANGE, 255);
	}
	char caps[96];
	int n = 0;
	for (; title[n] && n < (int)sizeof(caps) - 1; n++)
		caps[n] = title[n] >= 'a' && title[n] <= 'z' ? (char)(title[n] - 32) : title[n];
	caps[n] = 0;
	kit.Word(x + ui.S(62), my, caps, F_DISPLAY, kit.P(23, 12), TEXT, AL_LEFT, 3, w - ui.S(90), true);
	ui.Rect(x + 1, floorf(y + hh), w - 2, 1, LINE, 255);
}
// The window's one button: orange, brighter under the mouse
inline void Button(Ui& ui, float x, float y, float w, float h, const char* s, bool hot)
{
	arpkit::ArpKit kit(ui);
	Pt p[8];
	const int n = kit.Shape(p, x, y, w, h, 8, 8);
	if (hot)
		ui.Glow(p, n, ORANGE, 110, ui.S(9));
	ui.Poly(p, n, ORANGE_HOT, 255, hot ? &ORANGE_HOT : &ORANGE, 255);
	kit.Word(x + w / 2, y + h / 2, s, F_DISPLAY, kit.P(17, 10), ON_ORANGE, AL_CENTRE, 1.6f, w - ui.S(16));
}
// A scroll bar and the piece of it that shows where the text stands
inline void Slider(Ui& ui, float x, float y, float w, float h, float from, float to, bool vertical)
{
	const float t = ui.S(6);
	if (vertical)
	{
		ui.Rect(x + w / 2 - t / 2, y, t, h, LINE, 200);
		ui.Rect(x + w / 2 - t / 2, y + from, t, to - from, PURPLE, 255);
	}
	else
	{
		ui.Rect(x, y + h / 2 - t / 2, w, t, LINE, 200);
		ui.Rect(x + from, y + h / 2 - t / 2, to - from, t, PURPLE, 255);
	}
}
// The arrow at a scroll bar's end: 0 up, 1 down, 2 left, 3 right
inline void Arrow(Ui& ui, float x, float y, float w, float h, int way, bool hot)
{
	const float cx = x + w / 2, cy = y + h / 2, a = fminf(w, h) * 0.3f, b = a * 0.6f;
	Pt v[3];
	switch (way)
	{
	case 0: v[0] = {cx - a, cy + b}, v[1] = {cx, cy - b}, v[2] = {cx + a, cy + b}; break;
	case 1: v[0] = {cx - a, cy - b}, v[1] = {cx, cy + b}, v[2] = {cx + a, cy - b}; break;
	case 2: v[0] = {cx + b, cy - a}, v[1] = {cx - b, cy}, v[2] = {cx + b, cy + a}; break;
	default: v[0] = {cx - b, cy - a}, v[1] = {cx + b, cy}, v[2] = {cx - b, cy + a}; break;
	}
	ui.Stroke(v, 3, fmaxf(1.5f, ui.S(2.5f)), hot ? ORANGE : PURPLE, 255);
}
} // namespace longtext
