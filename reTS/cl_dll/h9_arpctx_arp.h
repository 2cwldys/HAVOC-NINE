// ---- H9 ARP context menu in the new look of Roleplay and Adventure (cl_h9_arp_ui 1) ---------------------------------------------------------
// The menu of the use key on a person, an NPC and a door, laid out and drawn with h9_cmdui_kit.h's pieces. The rows, their order, notes and keys
// are the server's, as in the old look (h9_arpctx_ui.h); the layout fills the same arpctx::CtxLayout, so every click and key works as before, and
// it stands where the old one does: just right of the crosshair, left of it where there is no room. Strategy's menus are h9_arpctx_v2.h's.
// Pure: no engine in it (tests\render_arpctx_arp.cpp draws it over a CPU stand-in).
#pragma once

#include "h9_arpctx_ui.h"
#include "h9_cmdui_kit.h"

#include <math.h>

namespace arpctx
{
namespace rp
{
using CUi = cmdui::Ui;

// at the 1080p reference
const float MENU_W = 430, MENU_W_MAX = 640, HEAD_H = 50, HEAD_SUB_H = 74, ROW_H = 46, ROW_H_MIN = 36, FOOT_H = 40, INSET = 10;

// The scale: the screen's height, but never so small that the notes cannot be read, times the player's cl_h9_vgui_scale
inline float MenuScale(int sw, int sh, float user)
{
	float k = sh / 1080.0f;
	const float w = sw / 1600.0f;
	k = k < w ? k : w;
	k = k < 0.62f ? 0.62f : (k > 2.0f ? 2.0f : k);
	return k * (user < 0.5f ? 0.5f : (user > 2.0f ? 2.0f : user));
}

// A row's picture by its label, nullptr for none: a sum of money, a card, Back
inline const char* RowIcon(const char* label)
{
	static const struct
	{
		const char* label;
		const char* icon;
	} rows[] = {{"Trade", "trade"}, {"Heal", "medic"}, {"Search", "eye"}, {"Cuff", "cuffs"}, {"Free", "cuffs"}, {"Tie", "rope"}, {"Untie", "rope"},
		{"Tape mouth", "tape"}, {"Remove tape", "tape"}, {"Fine", "fine"}, {"Give money", "credits"}, {"Show license or card", "card"}, {"Speak", "chat"},
		{"Tag to go with you", "follow"}, {"Untag", "release"}, {"Untag yourself", "release"}, {"Pay your bounty", "credits"}, {"Follow me", "follow"},
		{"Stop following me", "release"}, {"Walk about", "move"}, {"Stay here", "hold"}, {"Hold fire", "defend"}, {"Engage the enemy", "attack"},
		{"Knock", "hand"}, {"Buy", "credits"}, {"Lock", "lock"}, {"Unlock", "lock"}, {"Change the price", "sort"}, {"Take off sale", "close"},
		{"Put up for sale", "credits"}, {"Pay tax", "fine"}, {"Tax owed", "fine"}, {"Lockpick", "repair"}, {"Electric Lockpick", "power"}, {"Seize property", "raze"}};
	for (const auto& r : rows)
		if (!strcmp(r.label, label))
			return r.icon;
	return !strncmp(label, "Remove from ", 12) ? "release" : nullptr;
}

// The colour of the line under the name: a health in green to red, anything else (a name, an owner) in purple
inline cmdui::Rgb SubCol(const char* sub)
{
	int now = 0, full = 0;
	if (sscanf(sub, "Health: %d / %d", &now, &full) != 2 || full <= 0)
		return cmdui::PURPLE;
	const float f = (float)now / full;
	return f > 0.5f ? cmdui::GOOD : (f > 0.25f ? cmdui::WARN : cmdui::BAD);
}

inline bool IsNumber(const char* s)
{
	return (s[0] >= '0' && s[0] <= '9') || (unsigned char)s[0] == 0xA2; // Kit::Row sets such a note in the figures' face
}

inline CtxLayout BuildLayout(const Model& md, CUi& ui, const IRect& safe)
{
	CtxLayout L;
	const int sw = ui.G().Width(), sh = ui.G().Height();
	L.sw = sw, L.sh = sh;
	L.n = md.numRows;
	L.lineOn = true;
	L.subOn = md.sub[0] != 0;

	// the width: the mockup's, or more for a long row or heading, at most what there is beside the crosshair
	char head[TITLE_LEN];
	Upper(md.title, head, sizeof(head));
	float need = ui.S(40) + ui.TextW(head, cmdui::F_DISPLAY, 18, 1.5f);
	need = fmaxf(need, ui.S(40) + ui.TextW(md.sub, cmdui::F_BODY_BOLD, 19));
	need = fmaxf(need, ui.S(40) + ui.TextW(kHint, cmdui::F_BODY, 18));
	for (int i = 0; i < md.numRows; i++)
	{
		const Row& r = md.rows[i];
		float w = ui.S(INSET + 12 + 28 + 14) + (RowIcon(r.label) ? ui.S(34) : 0) + ui.TextW(r.label, cmdui::F_BODY, 23) + ui.S(18 + 14 + INSET);
		if (r.note[0])
			w += ui.S(8) + (IsNumber(r.note) ? ui.TextW(r.note, cmdui::F_MONO, 20) : ui.TextW(r.note, cmdui::F_BODY, 21));
		if (r.flags & F_MORE)
			w += ui.S(28);
		need = fmaxf(need, w);
	}
	const int gapX = MaxInt(24, sw / 40);
	const int W = (int)fminf(fmaxf(ui.S(MENU_W), need), fminf(ui.S(MENU_W_MAX), (float)MaxInt(230, sw / 2 - gapX - 6)));

	// the height: the rows close up when the safe area does not hold them, and then the menu may stand over the whole screen
	float half = 0;
	for (int i = 0; i < md.numRows; i++)
		half += (md.rows[i].flags & F_GAP) ? 1.5f : 1.0f;
	const float headH = L.subOn ? HEAD_SUB_H : HEAD_H;
	float rowH = ROW_H;
	IRect area = safe;
	if (half > 0 && ui.S(headH + FOOT_H + rowH * half) > area.h)
		rowH = fmaxf(ROW_H_MIN, (area.h / ui.Scale() - headH - FOOT_H) / half);
	const int H = (int)ceilf(ui.S(headH + FOOT_H + rowH * half));
	if (H > area.h)
		area = IRect(0, 4, sw, sh - 8);

	int x = sw / 2 + gapX;
	if (x + W > safe.R())
		x = sw / 2 - gapX - W;
	if (x < safe.x)
		x = safe.x;
	int y = sh / 2 - H / 2;
	if (y + H > area.B())
		y = area.B() - H;
	if (y < area.y)
		y = area.y;

	L.panel = IRect(x, y, W, H);
	L.title = IRect(x, y, W, ui.Si(headH));
	float ry = y + ui.S(headH);
	for (int i = 0; i < md.numRows; i++)
	{
		if (md.rows[i].flags & F_GAP)
			ry += ui.S(rowH / 2);
		L.row[i] = IRect(x + ui.Si(INSET), (int)ry, W - 2 * ui.Si(INSET), ui.Si(rowH));
		ry += ui.S(rowH);
	}
	L.line = IRect(x, y + H - ui.Si(FOOT_H), W, ui.Si(FOOT_H));
	L.m.ch = ui.CapH(cmdui::F_BODY, 23) * 3 / 2;
	L.m.pad = ui.Si(20);
	L.m.gap = ui.Si(10);
	L.m.rowH = ui.Si(rowH);
	L.m.badge = ui.Si(28);
	L.m.titleH = ui.Si(headH);
	L.m.lineH = ui.Si(FOOT_H);
	return L;
}

struct Painter
{
	CUi& ui;
	cmdui::Kit k;
	const Model& md;
	const arpctx::Ui& in;
	CtxLayout L;
	float now;

	Painter(CUi& u, const Model& m, const arpctx::Ui& input, float time, const IRect& safe) : ui(u), k(u), md(m), in(input), now(time)
	{
		L = rp::BuildLayout(m, u, safe);
		ShiftLayout(L, input.dx, input.dy);
	}

	void DrawAll()
	{
		using namespace cmdui;
		if (!md.open)
			return;
		const float x = (float)L.panel.x, y = (float)L.panel.y, w = (float)L.panel.w, h = (float)L.panel.h, tx = x + ui.S(20), room = w - ui.S(40);
		Pt s[8];
		const int n = k.Shape(s, x, y, w, h, 14, 14);
		ui.Glow(s, n, PURPLE_DEEP, 70, ui.S(10));
		ui.Poly(s, n, cmdui::BG, ui.Ground(240));
		ui.Outline(s, n, ui.Hair(), EDGE, ui.Frame(255));
		ui.Rect(x + ui.S(14), y, w - ui.S(14), fmaxf(2, ui.S(2)), ORANGE, 255);

		char t[STATUS_LEN + 8], fit[STATUS_LEN + 8];
		Upper(md.title, t, TITLE_LEN);
		ui.Fit(fit, sizeof(fit), t, F_DISPLAY, 18, room, 1.5f);
		ui.Text(tx, y + ui.S(26), fit, F_DISPLAY, 18, TEXT, 255, AL_LEFT, 1.5f, true);
		if (L.subOn)
		{
			ui.Fit(fit, sizeof(fit), md.sub, F_BODY_BOLD, 19, room);
			ui.Text(tx, y + ui.S(54), fit, F_BODY_BOLD, 19, SubCol(md.sub), 255, AL_LEFT, 0, true);
		}

		for (int i = 0; i < md.numRows; i++)
		{
			const Row& r = md.rows[i];
			const IRect& rr = L.row[i];
			char key[4] = " "; // a row past the tenth has an empty cap
			if (r.key >= 1)
				snprintf(key, sizeof(key), "%d", r.key % 10);
			const int st = !r.On() ? ST_OFF : (in.hover == i ? ST_HOT : ((r.flags & F_RED) ? ST_DANGER : ST_NORMAL));
			// where both do not fit, the note is cut before the row's name
			const char* icon = RowIcon(r.label);
			const bool more = (r.flags & F_MORE) != 0, num = IsNumber(r.note);
			const float left = rr.w - ui.S(12 + 28 + 14 + 14 + 18) - (icon ? ui.S(34) : 0) - (more ? ui.S(28) : 0) - ui.TextW(r.label, F_BODY, 23);
			char note[NOTE_LEN + 4] = "";
			if (r.note[0] && left > ui.S(40))
				ui.Fit(note, sizeof(note), r.note, num ? F_MONO : F_BODY, num ? 20.0f : 21.0f, left);
			k.Row((float)rr.x, (float)rr.y, (float)rr.w, (float)rr.h, key, r.label, note, st, icon, more);
		}

		// a refusal the server or a click on a greyed row gave, else what the keys do
		const float mid = L.line.y + L.line.h / 2.0f;
		if (!md.HasStatus(now))
		{
			float px = 18;
			while (px > 14 && ui.TextW(kHint, F_BODY, px) > room)
				px -= 1;
			ui.Fit(fit, sizeof(fit), kHint, F_BODY, px, room);
			ui.Text(tx, mid, fit, F_BODY, px, ui.Scale() < 0.8f ? MUTED : FAINT, 255, AL_LEFT, 0, true);
			return;
		}
		const Rgb c = md.statusLevel ? cmdui::WARN : TEXT;
		if (ui.TextW(md.status, F_BODY_BOLD, 18) <= room)
		{
			ui.Text(tx, mid, md.status, F_BODY_BOLD, 18, c, 255, AL_LEFT, 0, true);
			return;
		}
		char lines[2][128];
		const int nl = k.Wrap(md.status, F_BODY_BOLD, 16, room, lines, 2);
		for (int i = 0; i < nl; i++)
			ui.Text(tx, mid + ui.S((i - (nl - 1) / 2.0f) * 17 - 2), lines[i], F_BODY_BOLD, 16, c, 255, AL_LEFT, 0, true);
	}
};
} // namespace rp
} // namespace arpctx
