// ---- H9 Strategy: the markers over the world in the UI v2 look (cl_h9_st_ui 1) -----------------------------------------------------------------
// The zones, the nodes and the commander's marks as diamonds with the distance under them (preview ui_v2\01_hud_on_foot): the holder's colour,
// a zone's letter, a ring that fills while it is being taken, its neutral defenders' count. And the bar of a thing in progress under the crosshair
// (a heal). Where they stand and how they fade is h9_strategy_hud.cpp's, as for the old look.
// Pure, as h9_cmdui.h.
#pragma once

#include "h9_cmdui.h"
#include "h9_cmdui_kit.h"
#include "h9_strategy_calc.h"
#include "h9_strategy_draw.h" // NodeIcon

namespace h9st
{
namespace v2
{
inline cmdui::Rgb MarkCol(int kind)
{
	return MarkOfSquad(kind) ? cmdui::PURPLE : kind == MARK_ATTACK ? cmdui::BAD : (kind == MARK_MOVE ? cmdui::GOOD : (kind == MARK_DEFEND ? cmdui::SIDE1 : (kind == MARK_ORDER ? cmdui::ORANGE : cmdui::TEXT)));
}
inline const char* MarkIcon(int kind)
{
	return kind == MARK_ATTACK || kind == MARK_SQUAD_ATTACK ? "attack" : (kind == MARK_MOVE || kind == MARK_SQUAD_MOVE ? "move" : (kind == MARK_DEFEND || kind == MARK_SQUAD_DEFEND ? "defend" : (kind == MARK_ORDER ? "mark" : "radio")));
}
// The squad's sign over a man, a mark or a dot: a chevron; r: half its width.
inline void Chevron(cmdui::Ui& ui, float cx, float cy, float r, int a)
{
	const float w = fmaxf(2.0f, r * 0.34f);
	for (int pass = 0; pass < 2; pass++)
	{
		const cmdui::Rgb c = pass ? cmdui::PURPLE : cmdui::BG;
		const cmdui::Pt p[3] = {{cx - r, cy + r * 0.45f}, {cx, cy - r * 0.45f}, {cx + r, cy + r * 0.45f}};
		ui.Stroke(p, 3, pass ? w : w + fmaxf(2.0f, ui.S(2.5f)), c, a);
	}
}
// 39.37 units a metre
inline void Metres(char* out, size_t cap, float units)
{
	const int m = (int)(units / 39.37f + 0.5f);
	if (m >= 1000)
		snprintf(out, cap, "%d.%d km", m / 1000, m % 1000 / 100);
	else
		snprintf(out, cap, "%d m", m);
}

struct MarkerPainter
{
	cmdui::Ui& ui;
	cmdui::Kit kit;
	explicit MarkerPainter(cmdui::Ui& u) : ui(u), kit(u) {}

	void Diamond(float cx, float cy, float r, cmdui::Rgb edge, int a, float w)
	{
		cmdui::Pt p[4] = {{cx, cy - r}, {cx + r, cy}, {cx, cy + r}, {cx - r, cy}};
		ui.Glow(p, 4, edge, 50 * a / 255, ui.S(6));
		ui.Poly(p, 4, cmdui::VOIDC, 205 * a / 255);
		ui.Outline(p, 4, w, edge, a);
	}

	// side: the marker's size as the old look has it, in pixels; dist: units from the player, -1 not said
	void Zone(const h9st::Zone& z, float cx, float cy, float side, float alpha, float now, float dist)
	{
		const int a = (int)(255 * alpha);
		if (a <= 0)
			return;
		const float r = fmaxf(ui.S(13), side * 0.42f), letter = fmaxf(9, r / ui.Scale() * 0.72f);
		const cmdui::Rgb c = cmdui::SideCol(z.owner);
		Diamond(cx, cy, r, c, a, fmaxf(1.5f, ui.S(2)));
		char t[24] = {z.letter, 0};
		// the letter in steps of three: every size is an atlas of its own
		ui.Text(cx, cy, t, cmdui::F_DISPLAY, floorf(letter / 3 + 0.5f) * 3, z.owner ? c : cmdui::TEXT, a, cmdui::AL_CENTRE, 0, true, true);
		if (z.taker != 0 && z.taker != z.owner)
		{
			const float w = fmaxf(2, ui.S(3)), rr = r + ui.S(6);
			ui.Arc(cx, cy, rr, 0, 360, w, cmdui::LINE, 200 * a / 255);
			if (z.progress > 0)
				ui.Arc(cx, cy, rr, -90, -90 + 3.6f * (z.progress > 100 ? 100 : z.progress), w, cmdui::WARN, a);
			else if (z.progress < 0)
			{
				const float s = fmodf(now * 180.0f, 360.0f);
				for (int i = 0; i < 4; i++)
					ui.Arc(cx, cy, rr, s + i * 90, s + i * 90 + 45, w, cmdui::WARN, a);
			}
		}
		if (z.defended)
		{
			ui.Icon("skull", cx + r + ui.S(4), cy - r - ui.S(4), ui.S(20), cmdui::NEUTRAL, a);
			snprintf(t, sizeof(t), "%d", z.defenders > 99 ? 99 : z.defenders);
			ui.Text(cx + r + ui.S(26), cy - r + ui.S(6), t, cmdui::F_MONO, 16, cmdui::WARN, a, cmdui::AL_LEFT, 0, true);
		}
		if (dist >= 0)
		{
			Metres(t, sizeof(t), dist);
			ui.Text(cx, cy + r + ui.S(17), t, cmdui::F_MONO, 15, cmdui::TEXT, a, cmdui::AL_CENTRE, 0, true);
		}
	}

	void Node(const h9st::Node& n, float cx, float cy, float side, float alpha, float now)
	{
		const int a = (int)(255 * alpha);
		if (a <= 0)
			return;
		bool cut = false;
		NodeIcon(n, cut);
		const float r = fmaxf(ui.S(9), side * 0.42f);
		const cmdui::Rgb c = cmdui::SideCol(n.owner);
		Diamond(cx, cy, r, c, a, fmaxf(1.0f, ui.S(1.5f)));
		ui.Icon(n.owner ? "refinery" : "credits", cx - r * 0.55f, cy - r * 0.55f, r * 1.1f, c, a, 1.6f);
		if (cut)
			ui.Arc(cx, cy, r + ui.S(5), 0, 360, fmaxf(2, ui.S(2.5f)), cmdui::BAD, ((int)(now * 2.0f)) % 2 == 0 ? a : a / 2);
	}

	void Mark(int kind, float cx, float cy, float side, float dist)
	{
		const float r = fmaxf(ui.S(15), side * 0.5f);
		const cmdui::Rgb c = MarkCol(kind);
		Diamond(cx, cy, r, c, 255, fmaxf(1.5f, ui.S(2)));
		ui.Icon(MarkIcon(kind), cx - r * 0.55f, cy - r * 0.55f, r * 1.1f, c, 255, 1.8f);
		if (MarkOfSquad(kind))
			Chevron(ui, cx, cy - r - ui.S(9), ui.S(9), 255);
		if (dist >= 0)
		{
			char t[16];
			Metres(t, sizeof(t), dist);
			ui.Text(cx, cy + r + ui.S(16), t, cmdui::F_MONO, 15, c, 255, cmdui::AL_CENTRE, 0, true);
		}
	}
};

// A thing in progress, under the crosshair: its icon, its words and a bar.
inline void Progress(cmdui::Ui& ui, const char* icon, const char* text, float share, cmdui::Rgb c)
{
	cmdui::Kit kit(ui);
	const float w = fmaxf(ui.S(260), ui.TextW(text, cmdui::F_DISPLAY, 13, 1.5f) + ui.S(66)), h = ui.S(46);
	const float x = (ui.G().Width() - w) / 2, y = ui.G().Height() / 2.0f + ui.S(64);
	kit.Slab(x, y, w, h, 8, cmdui::BG, 214, &c, 220);
	ui.Icon(icon, x + ui.S(12), y + ui.S(8), ui.S(22), c);
	ui.Text(x + ui.S(42), y + ui.S(19), text, cmdui::F_DISPLAY, 13, cmdui::TEXT, 255, cmdui::AL_LEFT, 1.5f, true);
	kit.SegBar(x + ui.S(12), y + h - ui.S(12), w - ui.S(24), ui.S(5), share, c, cmdui::LINE, 7, 2);
}
} // namespace v2
} // namespace h9st
