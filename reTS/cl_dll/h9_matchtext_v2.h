// ---- H9 match modes: the lines TS writes on the screen in the UI v2 look (cl_h9_match_ui 1) --------------------------------------------------
// The kill feed, the chat, TS's own notices ("The Specialist", a headshot), the name under the crosshair, the power-up, the zoom and Siege's
// objectives: the same words at the same times as TS's plain text, on the command UI's plates and in its faces. What is said, by whom and for how long
// is the callers' (death.cpp, saytext.cpp, ts_message.cpp, ts_reticle.cpp, ts_powerup_hud.cpp, ts_ammo.cpp, ts_objectives.cpp).
//
// Pure, as h9_cmdui.h: tests\render_match_v2.cpp draws it over the CPU rasteriser.
#pragma once

#include "h9_cmdui.h"
#include "h9_cmdui_kit.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

namespace h9match
{
// A line as the engine's own text shows it: without its control characters and its colour marks (^1). The faces hold one byte a character
// (Latin-1), so a character that came as UTF-8's two bytes, the credit sign C2 A2 above all, becomes its one byte.
inline void Clean(char* out, size_t cap, const char* s)
{
	size_t n = 0;
	for (; s && *s && n + 1 < cap; s++)
	{
		if (*s == '^' && s[1] >= '0' && s[1] <= '9')
			s++;
		else if (((unsigned char)*s == 0xC2 || (unsigned char)*s == 0xC3) && ((unsigned char)s[1] & 0xC0) == 0x80)
		{
			const unsigned char c = (unsigned char)((unsigned char)s[1] + ((unsigned char)*s == 0xC3 ? 0x40 : 0));
			s++;
			if (c >= 0xA0)
				out[n++] = (char)c;
		}
		else if ((unsigned char)*s >= ' ')
			out[n++] = *s;
	}
	out[n] = 0;
}

struct KillLine
{
	const char* killer = ""; // "" a suicide, the world
	const char* victim = "";
	const char* weapon = ""; // its name, as TS writes it; "" the skull stands there
	int killerSide = 0, victimSide = 0;
	bool teamKill = false;
	bool mine = false, me = false; // the player himself killed, was killed
};

struct TextPainter
{
	cmdui::Ui& ui;
	cmdui::Kit kit;
	explicit TextPainter(cmdui::Ui& u) : ui(u), kit(u) {}

	static int A(float base, float k) { return (int)(base * (k < 0 ? 0 : (k > 1 ? 1 : k)) + 0.5f); }

	// ---- the kill feed ----
	static constexpr float KILL_H = 34, KILL_STEP = 40;
	// right: the screen's edge it stands against; k: how much of it is left to see. Returns its width.
	float Kill(const KillLine& l, float right, float y, float k)
	{
		char a[96], w[64], v[96];
		Clean(a, sizeof(a), l.killer), Clean(w, sizeof(w), l.weapon), Clean(v, sizeof(v), l.victim);
		const float px = 20, h = ui.S(KILL_H), gap = ui.S(10), pad = ui.S(14), cy = y + h / 2;
		const float aw = a[0] ? ui.TextW(a, cmdui::F_BODY_BOLD, px) + gap : 0, ww = w[0] ? (float)ui.TextW(w, cmdui::F_BODY_MED, px) : ui.S(22);
		const float W = pad * 2 + aw + ww + (v[0] ? gap + ui.TextW(v, cmdui::F_BODY_BOLD, px) : 0);
		float x = right - W;
		const cmdui::Rgb kc = l.killerSide ? cmdui::SideCol(l.killerSide) : cmdui::NEUTRAL, vc = l.victimSide ? cmdui::SideCol(l.victimSide) : cmdui::NEUTRAL;
		const cmdui::Rgb edge = l.me || l.teamKill ? cmdui::BAD : (l.mine ? cmdui::ORANGE : cmdui::EDGE);
		kit.Slab(x, y, W, h, 7, cmdui::BG, A(210, k), &edge, A(l.me || l.mine || l.teamKill ? 255.0f : 200.0f, k));
		x += pad;
		if (a[0])
			x = (float)ui.Text(x, cy, a, cmdui::F_BODY_BOLD, px, kc, A(255, k), cmdui::AL_LEFT, 0, true, false) + gap;
		if (w[0])
			ui.Text(x, cy, w, cmdui::F_BODY_MED, px, cmdui::ORANGE, A(255, k), cmdui::AL_LEFT, 0, true, false);
		else
			ui.Icon("skull", x, cy - ui.S(11), ui.S(22), l.teamKill ? cmdui::GOOD : cmdui::TEXT, A(255, k));
		x += ww + gap;
		ui.Text(x, cy, v, cmdui::F_BODY_BOLD, px, vc, A(255, k), cmdui::AL_LEFT, 0, true, false);
		return W;
	}

	// ---- the chat ----
	static constexpr float CHAT_H = 28, CHAT_PX = 20;
	// The box behind the say: line, which the engine types in: solid as wide as the vitals, then fading, for a long line. tall: the engine's font's height.
	static constexpr float TYPE_PAD = 6, TYPE_IN = 12, TYPE_GAP = 6;
	float TypingH(int tall) { return tall + 2 * ui.S(TYPE_PAD); }
	void TypingBox(float x, float y, float h)
	{
		const float w = ui.S(430), more = ui.S(560), hair = ui.Hair();
		ui.Grad(x, y, w, h, cmdui::BG, 236, cmdui::BG, 236, true);
		ui.Grad(x + w, y, more, h, cmdui::BG, 236, cmdui::BG, 0, true);
		for (int k = 0; k < 2; k++)
		{
			const float ey = k ? y + h - hair : y;
			ui.Grad(x, ey, w, hair, cmdui::PURPLE, 200, cmdui::EDGE, 220, true);
			ui.Grad(x + w, ey, more, hair, cmdui::EDGE, 220, cmdui::EDGE, 0, true);
		}
		ui.Rect(x, y, fmaxf(2, ui.S(3)), h, cmdui::PURPLE, 255);
	}
	int ChatW(const char* s) { return ui.TextW(s, cmdui::F_BODY_BOLD, CHAT_PX); }
	// name: the first part of the line, in the speaker's colour; "" none. more: a line that goes on from the one above has no gap.
	void Chat(float x, float y, const char* name, cmdui::Rgb nc, const char* text, cmdui::Rgb tc)
	{
		char n[128], t[256];
		Clean(n, sizeof(n), name), Clean(t, sizeof(t), text);
		if (!n[0] && !t[0])
			return;
		const float nw = n[0] ? (float)ChatW(n) : 0, w = nw + ChatW(t) + ui.S(24), h = ui.S(CHAT_H - 2), cy = y + h / 2;
		ui.Grad(x, y, w * 0.6f, h, cmdui::BG, 190, cmdui::BG, 170, true);
		ui.Grad(x + w * 0.6f, y, w * 0.4f, h, cmdui::BG, 170, cmdui::BG, 60, true);
		ui.Rect(x, y, fmaxf(2, ui.S(3)), h, n[0] ? nc : cmdui::PURPLE, 230);
		if (n[0])
			ui.Text(x + ui.S(12), cy, n, cmdui::F_BODY_BOLD, CHAT_PX, nc, 255, cmdui::AL_LEFT, 0, true, true);
		ui.Text(x + ui.S(12) + nw, cy, t, cmdui::F_BODY_BOLD, CHAT_PX, tc, 255, cmdui::AL_LEFT, 0, true, true);
	}

	// ---- TS's own notices ----
	static constexpr float NOTE_H = 32, NOTE_STEP = 36;
	// x: its left edge, middle or right one, by align
	void Note(float x, float y, int align, const char* text, cmdui::Rgb c, float k)
	{
		char t[160];
		Clean(t, sizeof(t), text);
		if (!t[0])
			return;
		const float w = ui.TextW(t, cmdui::F_BODY_BOLD, 21) + ui.S(32), h = ui.S(NOTE_H);
		const float x0 = align == cmdui::AL_LEFT ? x : (align == cmdui::AL_RIGHT ? x - w : x - w / 2);
		kit.Slab(x0, y, w, h, 7, cmdui::BG, A(176, k));
		ui.Grad(x0 + ui.S(7), y + h - 1, w / 2 - ui.S(7), fmaxf(1, ui.S(1.5f)), c, 0, c, A(220, k), true);
		ui.Grad(x0 + w / 2, y + h - 1, w / 2 - ui.S(7), fmaxf(1, ui.S(1.5f)), c, A(220, k), c, 0, true);
		ui.Text(x0 + w / 2, y + h / 2, t, cmdui::F_BODY_BOLD, 21, c, A(255, k), cmdui::AL_CENTRE, 0, true, true);
	}

	// ---- the name under the crosshair ----
	// cy: the line's middle
	void AimName(float cx, float cy, const char* name, bool enemy, bool centred)
	{
		char t[160];
		Clean(t, sizeof(t), name);
		if (!t[0])
			return;
		const cmdui::Rgb c = enemy ? cmdui::BAD : cmdui::GOOD;
		const float w = ui.TextW(t, cmdui::F_BODY_BOLD, 20) + ui.S(22), h = ui.S(28), x = centred ? cx - w / 2 : cx;
		kit.Slab(x, cy - h / 2, w, h, 6, cmdui::BG, 170);
		ui.Rect(x, cy - h / 2, fmaxf(2, ui.S(3)), h - ui.S(6), c, 255);
		ui.Text(x + ui.S(12), cy, t, cmdui::F_BODY_BOLD, 20, c, 255, cmdui::AL_LEFT, 0, true, true);
	}

	// ---- top left: the power-up he holds and its seconds, the scope's zoom ----
	void PowerUp(const char* name, int secs)
	{
		char t[64], n[8];
		Clean(t, sizeof(t), name);
		snprintf(n, sizeof(n), "%d", secs);
		const float x = ui.S(28), y = ui.S(18), h = ui.S(36), tw = (float)ui.TextW(t, cmdui::F_DISPLAY, 14, 1), w = ui.S(50) + tw + ui.S(16) + (secs > 0 ? ui.S(40) : 0);
		kit.Slab(x, y, w, h, 7, cmdui::BG, 214, &cmdui::GOOD, 230);
		ui.Icon("clock", x + ui.S(14), y + ui.S(7), ui.S(22), cmdui::GOOD);
		ui.Text(x + ui.S(48), y + h / 2, t, cmdui::F_DISPLAY, 14, cmdui::TEXT, 255, cmdui::AL_LEFT, 1, true, false);
		if (secs > 0)
			ui.Text(x + w - ui.S(14), y + h / 2, n, cmdui::F_MONO, 24, cmdui::GOOD, 255, cmdui::AL_RIGHT, 0, true, false);
	}
	void Zoom(int times)
	{
		char t[16];
		snprintf(t, sizeof(t), "%dx", times);
		const float x = ui.S(28), y = ui.S(62), h = ui.S(32), w = ui.TextW(t, cmdui::F_MONO, 24) + ui.S(52);
		kit.Slab(x, y, w, h, 7, cmdui::BG, 200, &cmdui::EDGE, 220);
		ui.Icon("eye", x + ui.S(12), y + ui.S(6), ui.S(20), cmdui::PURPLE);
		ui.Text(x + w - ui.S(12), y + h / 2, t, cmdui::F_MONO, 24, cmdui::TEXT, 255, cmdui::AL_RIGHT, 0, true, false);
	}
	// the ground under TS's kung fu and super jump figures
	void Figure(float x, float y, float size) { kit.Slab(x, y, size, size, 7, cmdui::BG, 200, &cmdui::EDGE, 220); }

	// ---- TS's equipment menu (ts_buymenu.cpp) ----
	// Its places are TS's own, in the screen's pixels (the mouse finds the rows by them), so the letters are of a fixed size too.
	float Px(float pixels) const { return pixels / ui.Scale(); }
	// TS's colours mean something: red cannot be had, green goes ahead, blue goes back, all else is a plain line
	static cmdui::Rgb BuyTone(int r, int g, int b)
	{
		if (r > g + 60 && r > b + 60)
			return cmdui::BAD;
		if (g > r + 60 && g > b + 60)
			return cmdui::GOOD;
		if (b > r + 60 && b > 180 && r == g)
			return cmdui::PURPLE;
		return cmdui::TEXT;
	}
	void BuyBox(float x, float y, float w, float h)
	{
		ui.Rect(x, y, w, h, cmdui::BG, 214);
		ui.Rect(x, y + h - 1, w, 1, cmdui::EDGE, 200);
	}
	// a line, as wide as "room" at most (0: any width)
	void BuyText(float x, float y, float h, const char* text, cmdui::Rgb c, float room = 0, int align = cmdui::AL_LEFT)
	{
		char t[96];
		Clean(t, sizeof(t), text);
		float px = Px(15);
		const float w = (float)ui.TextW(t, cmdui::F_BODY_BOLD, px);
		if (room > 0 && w > room)
			px *= room / w;
		ui.Text(x, y + h / 2, t, cmdui::F_BODY_BOLD, px, c, 255, align, 0, true, true);
	}
	// a row: its key ("7 Random") on a darker cap in front
	void BuyRow(float x, float y, float w, float h, const char* text, int r, int g, int b)
	{
		const cmdui::Rgb c = BuyTone(r, g, b);
		const bool plain = c.r == cmdui::TEXT.r && c.g == cmdui::TEXT.g;
		BuyBox(x, y, w, h);
		float at = x + 6;
		if (text[0] && text[1] == ' ' && text[2])
		{
			const char key[2] = {text[0], 0};
			ui.Rect(x, y, 18, h - 1, cmdui::RAISED, 230);
			ui.Text(x + 9, y + (h - 1) / 2, key, cmdui::F_MONO, Px(14), plain ? cmdui::PURPLE : c, 255, cmdui::AL_CENTRE, 0, true, false);
			at = x + 23;
			text += 2;
		}
		else
			ui.Rect(x, y, 2, h - 1, plain ? cmdui::PURPLE : c, 255);
		BuyText(at, y, h - 1, text, c, x + w - 3 - at);
	}

	// ---- a flag or briefcase away from its base, at the right edge ----
	// x, y: TS's icon there (32 pixels), which the caller draws on top; carrier: who has it, "" it lies somewhere
	void Taken(float x, float y, int side, const char* carrier, bool mate, bool lit)
	{
		char t[64];
		Clean(t, sizeof(t), carrier);
		const cmdui::Rgb c = cmdui::SideCol(side);
		const float h = 40, w = 40 + (t[0] ? ui.TextW(t, cmdui::F_BODY_BOLD, 20) + ui.S(26) : 0), x1 = x + 36, y0 = y - 4;
		kit.Slab(x1 - w, y0, w, h, 7, cmdui::BG, 214, &c, lit ? 255 : 130);
		if (t[0])
			ui.Text(x - 4 - ui.S(10), y0 + h / 2, t, cmdui::F_BODY_BOLD, 20, mate ? cmdui::GOOD : cmdui::BAD, 255, cmdui::AL_RIGHT, 0, true, false);
	}

	// ---- Siege's objectives over the world ----
	// level: 1 it is on a floor above, -1 below
	void Objective(float x, float y, const char* label, int level)
	{
		char t[96];
		Clean(t, sizeof(t), label);
		const cmdui::Rgb c = cmdui::ORANGE;
		const float r = ui.S(15);
		cmdui::Pt p[4] = {{x, y - r}, {x + r, y}, {x, y + r}, {x - r, y}};
		ui.Glow(p, 4, c, 50, ui.S(6));
		ui.Poly(p, 4, cmdui::VOIDC, 210);
		ui.Outline(p, 4, fmaxf(1.5f, ui.S(2)), c, 255);
		ui.Icon("attack", x - ui.S(8), y - ui.S(8), ui.S(16), c);
		if (level)
		{
			const float d = level > 0 ? -1.0f : 1.0f, ty = y + d * ui.S(30), s = ui.S(8);
			cmdui::Pt a[3] = {{x, ty}, {x + s, ty - d * s}, {x - s, ty - d * s}};
			if (level < 0)
			{
				const cmdui::Pt k = a[1];
				a[1] = a[2], a[2] = k; // the corners go round the same way
			}
			ui.Poly(a, 3, c, 255);
		}
		const float w = ui.TextW(t, cmdui::F_DISPLAY, 12, 1) + ui.S(18), h = ui.S(24);
		kit.Slab(x + ui.S(22), y - h / 2, w, h, 5, cmdui::VOIDC, 200);
		ui.Text(x + ui.S(31), y, t, cmdui::F_DISPLAY, 12, cmdui::TEXT, 255, cmdui::AL_LEFT, 1, true, true);
	}
};
} // namespace h9match
// ---- end H9 match modes' lines ---------------------------------------------------------------------------------------------------------------
