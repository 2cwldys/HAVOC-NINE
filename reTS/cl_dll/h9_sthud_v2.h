// ---- H9 Strategy: the in-fight HUD clusters in the UI v2 look (cl_h9_st_ui 1) ---------------------------------------------------------------
// What the player always sees on a Strategy map, drawn through the command UI (h9_cmdui.h) to the design's numbers (previews
// ui_v2\01_hud_on_foot, 02_hud_vehicle_chat_vote; 1080p reference): the vitals at the bottom left (class, health, armour, the side's credits
// and its income), the weapon at the bottom right (name, clip and reserve, mode, attachments; what he is placing while a ghost stands), and
// the objective cluster at the top (both sides, the zones they hold, each zone with its progress, the match's clock, the next wave and who
// waits for it, and what wants the side). The old look's boxes are ts_status.cpp's, ts_ammo.cpp's and the match bar's (h9_vgui.cpp).
//
// Pure, as h9_cmdui.h: tests\render_sthud_v2.cpp draws it over the CPU rasteriser. h9_sthud.cpp is the engine's part.
// The weapon bar opens at the bottom centre between them on a slot key (19b_weapon_bar).
#pragma once

#include "h9_cmdui.h"
#include "h9_cmdui_kit.h"
#include "h9_stnote_calc.h"
#include "h9_strategy_calc.h"

namespace h9sthud
{
const int CLASS_COUNT = 8;
// Strategy's classes by their number (st_loadout.sma's g_class_name)
inline const char* ClassName(int cls)
{
	static const char* const n[CLASS_COUNT + 1] = {"", "ASSAULT", "COMBAT ENGINEER", "MARKSMAN", "HEAVY", "BREACHER", "MEDIC", "OFFICER", "RECON"};
	return cls >= 1 && cls <= CLASS_COUNT ? n[cls] : "SOLDIER";
}
inline const char* ClassIcon(int cls) { return cls == 2 ? "build" : (cls == 6 ? "medic" : (cls == 7 ? "units" : (cls == 3 ? "attack" : "soldier"))); }

// 11565 -> "11,565"
inline const char* Grouped(int v, char* out, size_t cap)
{
	char d[16];
	const bool neg = v < 0;
	snprintf(d, sizeof(d), "%u", neg ? 0u - (unsigned)v : (unsigned)v);
	const int n = (int)strlen(d);
	size_t o = 0;
	if (neg && o + 1 < cap)
		out[o++] = '-';
	for (int i = 0; i < n && o + 2 < cap; i++)
	{
		if (i > 0 && (n - i) % 3 == 0)
			out[o++] = ',';
		out[o++] = d[i];
	}
	out[o] = 0;
	return out;
}

struct Vitals
{
	const char* seat = ""; // "GUNNER / ARTILLERY" in a vehicle, in place of the class
	int hp = 0, armour = 0;
	int stance = 0; // 0 standing, 1 crouched, 2 prone
	int cls = 0;
	int side = 0;
	const char* tag = "";
	bool haveCredits = false;
	int credits = 0;
	bool haveIncome = false;
	int income = 0;
	const char* team = nullptr;        // a mode without classes: his team's name stands in the class's place; "" none
	const char* creditsName = "TEAM CREDITS";
	int creditsLow = 100;              // red under this
	int slots = -1; // free carry slots; -1 no limit, not shown
};

struct Weapon
{
	const char* name = "";
	bool gun = false; // has a clip and a reserve; else a blade or a tool: the melee bar
	int clip = 0, reserve = 0, clipMax = 0;
	const char* mode = "";
	const char* ammo = "";
	int count = -1;       // a stackable's (knives, grenades); -1 none
	float melee = 100.0f; // -100 to 100
	int attached = 0, active = 0; // silencer 1, laser 2, flashlight 4, scope 8
	const char* placing = nullptr; // the live line of what he is placing, while its ghost stands
	bool placeOk = false;
};

// The weapon bar while a slot key holds it open: five columns on their keys, what he carries stacked over each
struct Bar
{
	static const int COLS = 5, ROWS = 24; // ROWS: H9ST_BAR_ROWS (h9_sthud.h)
	struct Cell
	{
		int type = -1;
		const char* name = "";
		int clip = 0, reserve = -1, full = 0; // reserve -1: not known, the clip alone is shown
		bool gun = false, stack = false;      // a gun's clip and reserve; a stackable's count; neither: a blade or a tool
		bool held = false;
		const char* icon = nullptr; // no weapon but a thing he switches: the kit's icon in the picture's place ...
		const char* say = nullptr;  // ... and its state as text, with the gauge of clip over full
		bool on = false, dim = false;
	};
	Cell cell[COLS][ROWS];
	int n[COLS] = {};
	typedef const char* const Titles[COLS];
	static const Titles& Weapons()
	{
		static const Titles t = {"MELEE / TOOLS", "PISTOLS", "SUBMACHINE", "RIFLES / HEAVY", "AKIMBO"};
		return t;
	}
	static const Titles& Slots() // an adventure's character has these instead
	{
		static const Titles t = {"PRIMARY", "SPECIAL", "HEAVY", "MELEE", "OTHER"};
		return t;
	}
	const char* const* title = Weapons();
	float lift = 0; // pixels at the screen's foot that something else has
	int selCol = -1, selRow = -1; // the cursor: a column and its row in cell[][], -1 none
};
// His combat shield, H9StNote op 16 from st_shield: byte 16, byte flags (1 he has one, 2 it is on, 4 it is being switched, 8 he cannot now),
// short points left, short most. No shield: the bar has no entry for it.
const int OP_SHIELD = 16;
struct Shield
{
	bool have = false, on = false, busy = false, blocked = false;
	int left = 0, most = 0;
};
inline bool ParseShield(const void* buf, int size, Shield& s)
{
	const unsigned char* p = (const unsigned char*)buf;
	if (!p || size < 6 || p[0] != OP_SHIELD)
		return false;
	s.have = (p[1] & 1) != 0, s.on = (p[1] & 2) != 0, s.busy = (p[1] & 4) != 0, s.blocked = (p[1] & 8) != 0;
	s.left = p[2] | p[3] << 8, s.most = p[4] | p[5] << 8;
	if (s.left <= 0 || s.most <= 0)
		s.have = false; // broken
	return true;
}
inline void ShieldCell(const Shield& s, int type, Bar::Cell& c)
{
	c.type = type, c.name = "Combat Shield", c.icon = "defend", c.on = s.on, c.dim = s.blocked;
	c.clip = s.left, c.full = s.most;
	c.say = s.busy ? "..." : (s.on ? "ON" : "OFF");
}
// a weapon's picture (the engine's part draws the sprite): its middle, its width and height
typedef void (*PictureFn)(void* ctx, int type, float cx, float cy, float w, float h, cmdui::Rgb c, int a);

struct HudPainter
{
	cmdui::Ui& ui;
	cmdui::Kit kit;
	explicit HudPainter(cmdui::Ui& u) : ui(u), kit(u) {}

	static cmdui::Rgb HealthCol(int hp) { return hp >= 50 ? cmdui::GOOD : (hp >= 25 ? cmdui::WARN : cmdui::BAD); }

	void Cluster(float x, float y, float w, float h)
	{
		kit.SlabGlow(x, y, w, h, 12, cmdui::PURPLE_DEEP, 50, 9);
		kit.Slab(x, y, w, h, 12, cmdui::BG, 236, &cmdui::EDGE, 230); // near solid: a white gun or snow lies behind it
	}

	void DrawVitals(const Vitals& v)
	{
		const float W = ui.S(430), H = ui.S(104), x = ui.S(28), top = ui.G().Height() - ui.S(28) - H, right = x + W;
		const cmdui::Rgb side = cmdui::SideCol(v.side), hc = HealthCol(v.hp);
		Cluster(x, top, W, H);
		ui.Rect(x + 1, top + ui.S(12), ui.S(4), H - ui.S(13), side, 255);
		ui.Icon(v.team ? (v.team[0] ? "team" : "soldier") : ClassIcon(v.cls), x + ui.S(18), top + ui.S(12), ui.S(22), side);
		const bool team = v.team && !v.seat[0];
		int e = ui.Text(x + ui.S(48), top + ui.S(23), v.seat[0] ? v.seat : (team ? v.team : ClassName(v.cls)), cmdui::F_DISPLAY, 14, team ? side : cmdui::TEXT, 255, cmdui::AL_LEFT, 1.5f, true, true, ui.S(280));
		if (v.stance > 0 && !v.seat[0])
			ui.Text(e + ui.S(12), top + ui.S(23), v.stance == 2 ? "PRONE" : "CROUCHED", cmdui::F_MONO, 14, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true);
		ui.Text(right - ui.S(14), top + ui.S(23), v.tag, cmdui::F_DISPLAY, 13, side, 255, cmdui::AL_RIGHT, 1.5f, true, true, ui.S(110));
		// health: the number and its bar
		char t[32];
		ui.Icon("medic", x + ui.S(18), top + ui.S(48), ui.S(26), hc);
		snprintf(t, sizeof(t), "%d", v.hp);
		ui.Text(x + ui.S(52), top + ui.S(62), t, cmdui::F_MONO, 42, v.hp < 25 ? cmdui::BAD : cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true);
		kit.SegBar(x + ui.S(130), top + ui.S(52), ui.S(150), ui.S(8), v.hp / 100.0f, hc, cmdui::LINE, 8, 2);
		snprintf(t, sizeof(t), "ARMOUR %d", v.armour);
		ui.Text(x + ui.S(130), top + ui.S(80), t, cmdui::F_MONO, 16, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true);
		kit.SegBar(x + ui.S(230), top + ui.S(77), ui.S(50), ui.S(5), v.armour / 100.0f, cmdui::SIDE1, cmdui::LINE, 4, 2);
		// the side's credits
		if (v.haveCredits || v.haveIncome || v.slots >= 0)
			ui.Rect(x + ui.S(296), top + ui.S(44), 1, ui.S(48), cmdui::LINE, 255);
		const float cx = x + ui.S(310);
		if (v.haveCredits)
		{
			char g[24];
			ui.Text(cx, top + ui.S(50), v.creditsName, cmdui::F_DISPLAY, 10, cmdui::MUTED, 255, cmdui::AL_LEFT, 0.8f, true, false);
			snprintf(t, sizeof(t), "\xA2%s", Grouped(v.credits, g, sizeof(g)));
			ui.Text(cx, top + ui.S(72), t, cmdui::F_MONO, 24, v.credits < v.creditsLow ? cmdui::BAD : cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true);
		}
		if (v.haveIncome)
		{
			snprintf(t, sizeof(t), "+%d/min", v.income);
			ui.Text(cx, top + ui.S(92), t, cmdui::F_MONO, 15, v.income > 0 ? cmdui::GOOD : cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true);
		}
		else if (v.slots >= 0)
		{
			snprintf(t, sizeof(t), "%d slots free", v.slots);
			ui.Text(cx, top + ui.S(92), t, cmdui::F_MONO, 14, v.slots == 0 ? cmdui::BAD : cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true);
		}
	}

	void DrawWeapon(const Weapon& g)
	{
		const float W = ui.S(400), H = ui.S(104), right = ui.G().Width() - ui.S(28), x = right - W, top = ui.G().Height() - ui.S(28) - H;
		const float in = x + ui.S(18), rx = right - ui.S(16);
		Cluster(x, top, W, H);
		char name[48];
		int i = 0;
		for (; g.name && g.name[i] && i < (int)sizeof(name) - 1; i++)
			name[i] = (g.name[i] >= 'a' && g.name[i] <= 'z') ? (char)(g.name[i] - 32) : g.name[i];
		name[i] = 0;
		ui.Text(rx, top + ui.S(23), name, cmdui::F_DISPLAY, 15, cmdui::TEXT, 255, cmdui::AL_RIGHT, 1.5f, true, true, ui.S(230));
		if (g.placing && g.placing[0])
		{
			// what he is placing: the name and price of the ghost's line; why it may not stand is said under the crosshair
			char what[64];
			int n = 0;
			for (; g.placing[n] && n < (int)sizeof(what) - 1; n++)
			{
				what[n] = g.placing[n];
				if (what[n] == ')')
				{
					n++;
					break;
				}
			}
			what[n] = 0;
			const cmdui::Rgb c = g.placeOk ? cmdui::ORANGE : cmdui::MUTED;
			ui.Icon("build", in, top + ui.S(16), ui.S(30), c);
			ui.Text(x + ui.S(60), top + ui.S(20), "PLACING", cmdui::F_DISPLAY, 11, cmdui::MUTED, 255, cmdui::AL_LEFT, 2, true, false);
			static const char* const key[3][2] = {{"CLICK", "place"}, {"R", "turn"}, {"E", "put away"}};
			float kx = in;
			for (int k = 0; k < 3; k++)
			{
				kx += kit.Keycap(kx, top + ui.S(66), key[k][0], 22, k == 0 && g.placeOk ? cmdui::ST_HOT : cmdui::ST_NORMAL, 13) + ui.S(7);
				ui.Text(kx, top + ui.S(77), key[k][1], cmdui::F_BODY, 20, cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true);
				kx += ui.TextW(key[k][1], cmdui::F_BODY, 20) + ui.S(18);
			}
			ui.Text(x + ui.S(60), top + ui.S(41), what, cmdui::F_BODY_BOLD, 23, cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true, true, rx - x - ui.S(60));
			return;
		}
		// the attachments, at the left of the name's row: orange while one is switched on
		static const char* const at[4] = {"SIL", "LASER", "LIGHT", "SCOPE"};
		float ax = in;
		for (int k = 0; k < 4; k++)
			if (g.attached & (1 << k))
				ax = ui.Text(ax, top + ui.S(23), at[k], cmdui::F_MONO, 14, (g.active & (1 << k)) ? cmdui::ORANGE : cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true) + ui.S(10);
		char t[32];
		if (g.gun)
		{
			snprintf(t, sizeof(t), "/ %d", g.reserve);
			ui.Text(rx, top + ui.S(66), t, cmdui::F_MONO, 22, g.reserve <= 0 ? cmdui::BAD : cmdui::MUTED, 255, cmdui::AL_RIGHT, 0, true);
			const float rw = (float)ui.TextW(t, cmdui::F_MONO, 22);
			const float frac = g.clipMax > 0 ? (float)g.clip / g.clipMax : (g.clip > 0 ? 1.0f : 0.0f);
			const cmdui::Rgb low = g.clip <= 0 ? cmdui::BAD : (frac <= 0.25f ? cmdui::WARN : cmdui::TEXT);
			snprintf(t, sizeof(t), "%d", g.clip);
			ui.Text(rx - rw - ui.S(10), top + ui.S(62), t, cmdui::F_MONO, 46, low, 255, cmdui::AL_RIGHT, 0, true);
			kit.SegBar(in, top + ui.S(54), ui.S(150), ui.S(10), frac, frac <= 0.25f ? cmdui::WARN : cmdui::ORANGE, cmdui::LINE, 3, 2);
			char m[80];
			snprintf(m, sizeof(m), "%s%s%s", g.mode, g.mode[0] && g.ammo[0] ? "  /  " : "", g.ammo);
			ui.Text(in, top + ui.S(88), m, cmdui::F_MONO, 15, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true, false, W - ui.S(34));
			return;
		}
		if (g.count >= 0)
		{
			snprintf(t, sizeof(t), "%d", g.count);
			ui.Text(rx, top + ui.S(62), t, cmdui::F_MONO, 42, g.count == 0 ? cmdui::BAD : cmdui::TEXT, 255, cmdui::AL_RIGHT, 0, true);
		}
		// a blade, fists or a tool: the strength of his guard
		const float f = g.melee < 0 ? 0.0f : g.melee / 100.0f;
		ui.Text(in, top + ui.S(60), "GUARD", cmdui::F_DISPLAY, 11, cmdui::MUTED, 255, cmdui::AL_LEFT, 2, true, false);
		kit.SegBar(in, top + ui.S(80), W - ui.S(34), ui.S(8), f, f < 0.5f ? cmdui::WARN : cmdui::ORANGE, cmdui::LINE, 6, 2);
	}

	// The bar at the bottom centre (previews ui_v2\19b): the hint strip lowest, the five keys over it, each column's weapons over its key.
	void DrawBar(const Bar& b, PictureFn picture, void* ctx)
	{
		const float SW = (float)ui.G().Width(), SH = (float)ui.G().Height();
		const float cw = ui.S(196), gap = ui.S(8), W = Bar::COLS * cw + (Bar::COLS - 1) * gap, x0 = SW / 2 - W / 2 + ui.S(20);
		// between the vitals and the weapon where the screen is wide enough, else over them
		const bool between = x0 >= ui.S(28 + 430 + 8) && x0 + W <= SW - ui.S(28 + 400 + 4);
		const float bx = between ? x0 : fmaxf(ui.S(4), SW / 2 - W / 2);
		const float foot = SH - (between ? fmaxf(ui.S(28), b.lift) : ui.S(28 + 104 + 8)); // the strip's bottom
		const float head = foot - ui.S(30 + 6);                            // the keys' bottom
		int most = 1;
		for (int c = 0; c < Bar::COLS; c++)
			most = b.n[c] > most ? b.n[c] : most;
		const float step = fminf(ui.S(82), (head - ui.S(32) - SH * 0.12f) / most), ch = step - ui.S(6);
		for (int c = 0; c < Bar::COLS; c++)
		{
			const float x = bx + c * (cw + gap);
			const bool open = c == b.selCol, any = b.n[c] > 0;
			kit.Slab(x, head - ui.S(32), cw, ui.S(32), 6, open ? cmdui::RAISED : cmdui::BG, any || open ? 236 : 130, open ? &cmdui::ORANGE : (any ? &cmdui::EDGE : &cmdui::LINE), 255);
			const char key[2] = {(char)('1' + c), 0};
			kit.Keycap(x + ui.S(6), head - ui.S(27), key, 22, open ? cmdui::ST_HOT : (any ? cmdui::ST_NORMAL : cmdui::ST_OFF), 13);
			ui.Text(x + ui.S(36), head - ui.S(16), b.title[c], cmdui::F_DISPLAY, 11, open ? cmdui::TEXT : (any ? cmdui::MUTED : cmdui::FAINT), 255, cmdui::AL_LEFT, 1, true, false);
			for (int r = 0; r < b.n[c]; r++)
			{
				const Bar::Cell& w = b.cell[c][r];
				const bool sel = open && r == b.selRow;
				const float y = head - ui.S(32) - (b.n[c] - r) * step + ui.S(2);
				if (sel)
					kit.SlabGlow(x, y, cw, ch, 8, cmdui::ORANGE, 110, 9);
				kit.Slab(x, y, cw, ch, 8, sel ? cmdui::RAISED : cmdui::BG, sel ? 240 : 206, sel ? &cmdui::ORANGE : (w.held ? &cmdui::PURPLE : &cmdui::EDGE), 255);
				if (sel)
					ui.Grad(x + 1, y + ui.S(8), cw - 2, ui.S(32), cmdui::ORANGE, 46, cmdui::ORANGE, 0);
				if (w.held)
					ui.Rect(x, y + ui.S(9), fmaxf(2, ui.S(3)), ch - ui.S(18), cmdui::PURPLE, 255);
				const bool counted = w.gun || w.stack || w.icon;
				const float frac = w.full > 0 ? (float)w.clip / w.full : (w.clip > 0 ? 1.0f : 0.0f);
				const bool out = counted && w.clip <= 0;
				const cmdui::Rgb ac = out ? cmdui::BAD : (counted && frac < 0.4f ? cmdui::WARN : cmdui::TEXT);
				if (w.icon)
				{
					const float ph = fminf(ui.S(38), ch - ui.S(34));
					ui.Icon(w.icon, x + cw / 2 - ph / 2, y + ui.S(5), ph, w.dim ? cmdui::FAINT : (sel ? cmdui::WHITE : (w.on ? cmdui::SIDE1 : cmdui::MUTED)));
					ui.Text(x + cw - ui.S(10), y + ui.S(16), w.say, cmdui::F_DISPLAY, 12, w.dim ? cmdui::FAINT : (w.on ? cmdui::GOOD : cmdui::MUTED), 255, cmdui::AL_RIGHT, 1, true, false);
				}
				else if (picture)
				{
					const float ph = fminf(ui.S(44), ch - ui.S(32));
					picture(ctx, w.type, x + cw / 2, y + ui.S(3) + ph / 2, ph * 128.0f / 48.0f, ph, sel ? cmdui::WHITE : (out ? cmdui::BAD : cmdui::Mix(cmdui::TEXT, cmdui::MUTED, 0.4f)), 255);
				}
				char t[32] = "";
				if (w.gun && w.reserve >= 0)
					snprintf(t, sizeof(t), "%d / %d", w.clip, w.reserve);
				else if (counted)
					snprintf(t, sizeof(t), "%d", w.clip); // the shield's points too
				const float ty = y + ch - ui.S(20);
				float tw = 0;
				if (t[0])
				{
					tw = (float)ui.TextW(t, cmdui::F_MONO, 16) + ui.S(8);
					ui.Text(x + cw - ui.S(10), ty, t, cmdui::F_MONO, 16, ac, 255, cmdui::AL_RIGHT, 0, true, false);
				}
				char fit[48];
				ui.Fit(fit, sizeof(fit), w.name, cmdui::F_BODY_BOLD, 19, cw - ui.S(22) - tw);
				ui.Text(x + ui.S(12), ty, fit, cmdui::F_BODY_BOLD, 19, sel ? cmdui::TEXT : cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true, false);
				if (counted)
					kit.SegBar(x + ui.S(12), y + ch - ui.S(7), cw - ui.S(24), fmaxf(2, ui.S(3)), frac, sel ? cmdui::ORANGE : cmdui::MUTED, cmdui::LINE, 6, 2);
			}
		}
		// what the buttons do, as wide as the bar
		kit.Slab(bx, foot - ui.S(30), W, ui.S(30), 6, cmdui::BG, 214, &cmdui::LINE, 255);
		const bool sw = b.selCol >= 0 && b.selRow >= 0 && b.selRow < b.n[b.selCol] && b.cell[b.selCol][b.selRow].icon;
		const char* const hint[4][2] = {{"CLICK", !sw ? "take it" : (b.cell[b.selCol][b.selRow].on ? "switch it off" : "switch it on")}, {"RIGHT CLICK", sw ? "close" : "drop it"}, {"WHEEL", "next"}, {"0", "close"}};
		for (int i = 0; i < 4; i++)
		{
			const float kw = fmaxf(ui.S(20), ui.TextW(hint[i][0], cmdui::F_MONO, 12) + ui.S(12)), tw = (float)ui.TextW(hint[i][1], cmdui::F_BODY, 18);
			const float kx = bx + (i + 0.5f) * W / 4 - (kw + ui.S(7) + tw) / 2;
			kit.Keycap(kx, foot - ui.S(25), hint[i][0], 20, cmdui::ST_NORMAL, 12);
			ui.Text(kx + kw + ui.S(7), foot - ui.S(15), hint[i][1], cmdui::F_BODY, 18, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true, false);
		}
	}

	// What he carries while the bar is shut (TS's passive bar, cl_showequipment 1 faint, 2, 3 full): a row of the weapons' pictures over the
	// weapon's cluster, in the bar's order, each column's key at its first one, a line of the clip under a gun, red with an empty one. Fists
	// are left out as TS does. More than a row holds go on in one over it. Returns its top.
	static const int CARRY_ROW = 7;
	float DrawCarried(const Bar& b, PictureFn picture, void* ctx, int level)
	{
		const float over = ui.G().Height() - ui.S(28 + 104 + 8), W = ui.S(400), x0 = ui.G().Width() - ui.S(28) - W;
		int n = 0;
		for (int c = 0; c < Bar::COLS; c++)
			for (int r = 0; r < b.n[c]; r++)
				n += b.cell[c][r].type != 0;
		if (level < 1 || level > 3 || n == 0)
			return over;
		const float k = level == 1 ? 0.65f : (level == 2 ? 0.82f : 1.0f);
		const int rows = (n + CARRY_ROW - 1) / CARRY_ROW, first = n < CARRY_ROW ? n : CARRY_ROW;
		const float pad = ui.S(8), cw = (W - 2 * pad) / CARRY_ROW, ch = ui.S(38), w = first * cw + 2 * pad, x = x0 + W - w, h = rows * ch + ui.S(8), y = over - h;
		kit.Slab(x, y, w, h, 8, cmdui::BG, (int)(206 * k), &cmdui::EDGE, (int)(200 * k));
		int i = 0;
		for (int c = 0; c < Bar::COLS; c++)
		{
			bool key = true;
			for (int r = 0; r < b.n[c]; r++)
			{
				const Bar::Cell& g = b.cell[c][r];
				if (g.type == 0)
					continue;
				const float cx = x + pad + (i % CARRY_ROW) * cw, cy = y + ui.S(4) + (i / CARRY_ROW) * ch;
				i++;
				const bool counted = g.gun || g.stack || g.icon;
				const float frac = g.full > 0 ? (float)g.clip / g.full : (g.clip > 0 ? 1.0f : 0.0f);
				const cmdui::Rgb col = counted && g.clip <= 0 ? cmdui::BAD : (g.held ? cmdui::WHITE : cmdui::Mix(cmdui::TEXT, cmdui::MUTED, 0.4f));
				if (g.icon)
					ui.Icon(g.icon, cx + cw / 2 - ui.S(12), cy + ui.S(6), ui.S(24), g.dim ? cmdui::FAINT : (g.on ? cmdui::SIDE1 : cmdui::MUTED), (int)(255 * k));
				else if (picture)
					picture(ctx, g.type, cx + cw / 2, cy + ui.S(17), cw - ui.S(4), (cw - ui.S(4)) * 48.0f / 128.0f, col, (int)(255 * k));
				if (key)
				{
					const char t[2] = {(char)('1' + c), 0};
					ui.Text(cx + ui.S(3), cy + ui.S(6), t, cmdui::F_MONO, 12, cmdui::MUTED, (int)(255 * k), cmdui::AL_LEFT, 0, true, false);
					key = false;
				}
				if (counted)
				{
					const float bw = cw - ui.S(12), by = cy + ch - ui.S(6), bh = fmaxf(2, ui.S(2));
					ui.Rect(cx + ui.S(6), by, bw, bh, cmdui::LINE, (int)(255 * k));
					ui.Rect(cx + ui.S(6), by, bw * (frac > 1 ? 1 : frac), bh, frac < 0.4f ? cmdui::WARN : (g.held ? cmdui::ORANGE : cmdui::MUTED), (int)(255 * k));
				}
			}
		}
		return y;
	}

	// What the caller adds to the cluster, and what it hears back.
	struct More
	{
		const h9note::Sides* sides = nullptr; // every side's: who is out, whose total victory runs down
		const h9note::Live* zone = nullptr;   // the zone he stands in: contested, being taken, why nothing moves
		float freeHalf = 0, freeFrom = 0;     // something stands beside the middle (the FORCE WAVE button): how wide it is free to each side, and from where all of it is; 0 nothing
		float width = 0;                      // out: how wide the bar is
	};

	// The zone he stands in, a strip as the warnings are; returns how much further down the next one stands. It comes and goes with its height, so
	// that what stands under it slides.
	float ZoneStrip(const h9st::Model& m, const h9note::Live& l, float now, float y, float freeHalf, float freeFrom)
	{
		float a = h9note::Clamp01((now - l.start) / h9note::RISE);
		if (now > l.until)
			a = fminf(a, 1.0f - h9note::Clamp01((now - l.until) / h9note::FADE));
		if (a <= 0.0f)
			return 0;
		const bool taking = l.permille >= 0;
		const int z = ZoneOf(m, l.text), taker = z ? m.zones[z].taker : 0;
		const cmdui::Rgb c = taking ? (taker ? cmdui::SideCol(taker) : cmdui::ORANGE) : ((l.flags & 3) >= h9note::LEVEL_ALERT ? cmdui::BAD : cmdui::WARN);
		const float cx = ui.G().Width() / 2.0f, pw = taking ? (float)ui.TextW("100%", cmdui::F_MONO, 17) + ui.S(12) : 0; // as wide at 5% as at 100%
		char fit[h9note::LIVE_LEN];
		ui.Fit(fit, sizeof(fit), l.text, cmdui::F_DISPLAY, 15, ui.G().Width() * 0.6f, 1.5f);
		const float w = ui.TextW(fit, cmdui::F_DISPLAY, 15, 1.5f) + ui.S(66) + pw, h = ui.S(34), x = cx - w / 2;
		const float from = freeFrom > y && w / 2 > freeHalf ? freeFrom : y;
		auto A = [a](int full) { return (int)(full * a + 0.5f); };
		kit.SlabGlow(x, from, w, h, 8, c, A(80), 7);
		kit.Slab(x, from, w, h, 8, cmdui::BG, A(226));
		kit.Slab(x, from, w, h, 8, c, A(46), &c, A(255));
		ui.Icon("zone", x + ui.S(12), from + ui.S(6), ui.S(22), c, A(255));
		ui.Text(x + ui.S(42), from + h / 2 - (taking ? ui.S(1.5f) : 0), fit, cmdui::F_DISPLAY, 15, cmdui::TEXT, A(255), cmdui::AL_LEFT, 1.5f, true);
		if (taking)
		{
			char pct[8];
			snprintf(pct, sizeof(pct), "%d%%", l.permille / 10);
			ui.Text(x + w - ui.S(16), from + h / 2 - ui.S(1.5f), pct, cmdui::F_MONO, 17, c, A(255), cmdui::AL_RIGHT, 0, true);
			kit.SegBar(x + ui.S(9), from + h - ui.S(6), w - ui.S(18), fmaxf(2, ui.S(3)), l.permille / 1000.0f, c, cmdui::LINE, 6, 2, A(255));
		}
		return (from - y + h + ui.S(8)) * a * a * (3.0f - 2.0f * a);
	}
	// The zone a live line speaks of ("ZONE A ..."), by handle; 0 none.
	static int ZoneOf(const h9st::Model& m, const char* text)
	{
		if (0 != strncmp(text, "ZONE ", 5) || !text[5] || (text[6] != ' ' && text[6] != ':'))
			return 0;
		for (int i = 1; i <= h9st::MAX_ZONES; i++)
			if (m.zones[i].have && m.zones[i].letter == text[5])
				return i;
		return 0;
	}

	// A side's match tickets: red and beating while it loses some for holding fewer zones, red for good once they are nearly out.
	static cmdui::Rgb TicketCol(const h9note::Sides& sd, int k, float now)
	{
		if (sd.tickets[k] <= 20)
			return cmdui::BAD;
		return (sd.bleeds & (1 << (k - 1))) && sinf(now * 5.0f) > 0 ? cmdui::BAD : cmdui::TEXT;
	}

	// The bar's blocks where three or four sides play: two on the left and the rest on the right, the player's own first and lit, whoever he is.
	// n zones between them. Sets the zones' measures and where the bar begins and how wide it is.
	void SideBlocks(const h9st::Model& m, const h9note::Sides* sd, int n, const int* held, float y, float H, float& pw, float& gap, float& pips, float& x, float& W, float now)
	{
		int order[4], c = 0;
		const int own = m.side >= 1 && m.side <= m.sides ? m.side : 0, LEFT = 2;
		if (own)
			order[c++] = own;
		for (int k = 1; k <= m.sides && k <= 4; k++)
			if (k != own)
				order[c++] = k;
		const float cx = ui.G().Width() / 2.0f, pad = ui.S(14), half = cx - ui.S(262); // to the radar's left edge
		float block = fminf(ui.S(222), (half - pips / 2 - pad) / 2);
		if (block < ui.S(154) && n > 0) // many zones: their boxes give way first, down to 22 a zone
		{
			block = fmaxf(ui.S(130), fminf(ui.S(154), (half - pad - n * ui.S(22) / 2) / 2));
			const float f = fminf(1.0f, fmaxf(0.4f, 2 * (half - pad - 2 * block) / pips));
			pw *= f, gap *= f, pips *= f;
		}
		const bool wide = block >= ui.S(200);
		x = cx - pips / 2 - pad - LEFT * block;
		W = cx + pips / 2 + pad + (c - LEFT) * block - x;
		kit.SlabGlow(x, y, W, H, 12, cmdui::PURPLE_DEEP, 60, 9);
		kit.Slab(x, y, W, H, 12, cmdui::BG, 214, &cmdui::EDGE, 230);
		ui.Grad(x + ui.S(12), y + 1, W - ui.S(24), 1, cmdui::PURPLE, 0, cmdui::PURPLE, 170, true);
		for (int i = 0; i < c; i++)
		{
			const int k = order[i];
			const bool L = i < LEFT, me = k == own, out = sd && (sd->out & (1 << (k - 1))) != 0, end = i == 0 || i == c - 1;
			const cmdui::Rgb col = out ? cmdui::FAINT : cmdui::SideCol(k);
			const float bx = L ? x + i * block : cx + pips / 2 + pad + (i - LEFT) * block, size = wide ? 16.0f : 15.0f;
			const int al = L ? cmdui::AL_LEFT : cmdui::AL_RIGHT, la = L ? cmdui::AL_RIGHT : cmdui::AL_LEFT;
			if (me)
				ui.Grad(bx + ui.S(6), y + ui.S(3), block - ui.S(8), H - ui.S(6), col, 84, col, 14, false);
			ui.Rect(L ? bx + 1 : bx + block - ui.S(5) - 1, y + (!end ? ui.S(8) : (L ? ui.S(12) : 1)), ui.S(5), H - ui.S(end ? 13.0f : 16.0f), col, 255);
			const float tx = L ? bx + ui.S(17) : bx + block - ui.S(17), nx = L ? bx + block - ui.S(12) : bx + ui.S(12);
			const float room = block - ui.S(wide ? 17.0f + 12 + 40 : 17.0f + 4), tagRoom = block - ui.S(wide ? 17.0f + 12 + 40 : 17.0f + 12 + 34);
			char fit[40];
			ui.Fit(fit, sizeof(fit), h9st::SideTag(m, k), cmdui::F_DISPLAY, 18, tagRoom, 1.5f);
			ui.Text(tx, y + ui.S(20), fit, cmdui::F_DISPLAY, 18, col, 255, al, 1.5f, true, true);
			if (out)
			{
				const float tw = (float)ui.TextW(fit, cmdui::F_DISPLAY, 18, 1.5f);
				ui.Rect(L ? tx - ui.S(3) : tx - tw - ui.S(3), y + ui.S(19), tw + ui.S(6), fmaxf(2, ui.S(2)), cmdui::BAD, 230);
			}
			ui.Fit(fit, sizeof(fit), h9st::SideName(m, k), cmdui::F_BODY, size, room);
			ui.Text(tx, y + ui.S(42), fit, cmdui::F_BODY, size, out ? cmdui::FAINT : (me ? cmdui::TEXT : cmdui::MUTED), 255, al, 0, true, false);
			if (out)
				ui.Text(nx, y + (wide ? H / 2 : ui.S(20)), "OUT", cmdui::F_DISPLAY, wide ? 16.0f : 13.0f, cmdui::MUTED, 255, la, 1, true, false);
			else
			{
				char t[12];
				const bool score = sd && sd->score; // by tickets: those, not the zones (their boxes say them)
				snprintf(t, sizeof(t), "%d", score ? sd->tickets[k] : held[k]);
				ui.Text(nx, y + (wide ? H / 2 : ui.S(21)), t, cmdui::F_MONO, score ? (wide ? 24.0f : 18.0f) : (wide ? 40.0f : 27.0f), score ? TicketCol(*sd, k, now) : cmdui::TEXT, 255, la, 0, true);
			}
		}
	}

	// The objective cluster; returns the y under everything it drew. m: the feed (zones, names); s: the side's status, or null (a spectator).
	// more: see More, or null.
	float DrawObjective(const h9st::Model& m, const h9note::Status* s, const char* mapName, bool wave, float now, float yRef = 18, bool strips = true, float* end = nullptr,
		More* more = nullptr)
	{
		const h9note::Sides* sd = more ? more->sides : nullptr;
		const h9note::Live* zone = more && s && strips && more->zone && more->zone->Shown(now) ? more->zone : nullptr;
		int n = 0, held[5] = {0, 0, 0, 0, 0};
		for (int i = 1; i <= h9st::MAX_ZONES; i++)
			if (m.zones[i].have)
			{
				n++;
				if (m.zones[i].owner >= 1 && m.zones[i].owner <= 4)
					held[m.zones[i].owner]++;
			}
		const float cx = ui.G().Width() / 2.0f, y = ui.S(yRef), H = ui.S(58);
		float pw = ui.S(n > 16 ? 22.0f : 30.0f), gap = ui.S(n > 16 ? 3.0f : 5.0f);
		float pips = n > 0 ? n * pw + (n - 1) * gap : 0;
		const bool many = m.sides > 2;
		// a side's block: its tag, its name under it, the zones it holds
		float nameW = 0;
		for (int k = 1; k <= 2; k++)
			nameW = fmaxf(nameW, fmaxf((float)ui.TextW(h9st::SideName(m, k), cmdui::F_BODY, 16), (float)ui.TextW(h9st::SideTag(m, k), cmdui::F_DISPLAY, 18, 1.5f)));
		nameW = fminf(nameW, ui.S(150));
		// a match won by tickets says each side's of them there; the zones it holds are in their boxes between
		const bool score = sd && sd->score;
		float numW = ui.S(44);
		for (int k = 1; k <= 2 && score && !many; k++)
		{
			char d[12];
			snprintf(d, sizeof(d), "%d", sd->tickets[k] > 100 ? sd->tickets[k] : 100); // as wide at 5 as at 100
			numW = fmaxf(numW, ui.TextW(d, cmdui::F_MONO, 40) + ui.S(10));
		}
		const float block = nameW + ui.S(22 + 14) + numW;
		float W = fminf(2 * block + pips + ui.S(28), ui.G().Width() - ui.S(8)), x = cx - W / 2;
		if (many)
			SideBlocks(m, sd, n, held, y, H, pw, gap, pips, x, W, now);
		else
		{
			kit.SlabGlow(x, y, W, H, 12, cmdui::PURPLE_DEEP, 60, 9);
			kit.Slab(x, y, W, H, 12, cmdui::BG, 214, &cmdui::EDGE, 230);
			ui.Grad(x + ui.S(12), y + 1, W - ui.S(24), 1, cmdui::PURPLE, 0, cmdui::PURPLE, 170, true);
		}
		if (more)
			more->width = 2 * fmaxf(cx - x, x + W - cx);
		char t[48];
		for (int k = 1; k <= 2 && !many; k++)
		{
			const cmdui::Rgb c = cmdui::SideCol(k);
			const bool L = k == 1;
			const int al = L ? cmdui::AL_LEFT : cmdui::AL_RIGHT;
			const float ex = L ? x + ui.S(22) : x + W - ui.S(22);
			ui.Rect(L ? x + 1 : x + W - ui.S(5) - 1, L ? y + ui.S(12) : y + 1, ui.S(5), H - ui.S(13), c, 255);
			ui.Text(ex, y + ui.S(20), h9st::SideTag(m, k), cmdui::F_DISPLAY, 18, c, 255, al, 1.5f, true, true, nameW);
			char fit[40];
			ui.Fit(fit, sizeof(fit), h9st::SideName(m, k), cmdui::F_BODY, 16, nameW + 1);
			ui.Text(ex, y + ui.S(42), fit, cmdui::F_BODY, 16, cmdui::MUTED, 255, al, 0, true, false);
			snprintf(t, sizeof(t), "%d", score ? sd->tickets[k] : held[k]);
			ui.Text(L ? x + block : x + W - block, y + H / 2, t, cmdui::F_MONO, 40, score ? TicketCol(*sd, k, now) : cmdui::TEXT, 255, L ? cmdui::AL_RIGHT : cmdui::AL_LEFT, 0, true);
		}
		const int stands = zone && now <= zone->until ? ZoneOf(m, zone->text) : 0; // the zone he stands in, while its strip is up
		float px = cx - pips / 2;
		for (int i = 1; i <= h9st::MAX_ZONES; i++)
		{
			const h9st::Zone& z = m.zones[i];
			if (!z.have)
				continue;
			const cmdui::Rgb c = cmdui::SideCol(z.owner);
			const float zy = y + ui.S(11), ph = ui.S(26);
			cmdui::Pt p[8];
			const int k = kit.Shape(p, px, zy, pw, ph, 5, 5);
			const bool taking = z.taker > 0 && z.taker != z.owner;
			if (taking)
			{
				const int pulse = (int)(90 + 60 * (0.5f + 0.5f * sinf(now * 5.0f)));
				ui.Glow(p, k, cmdui::SideCol(z.taker), pulse, ui.S(6));
			}
			else if (i == stands)
				ui.Glow(p, k, cmdui::WARN, (int)(90 + 60 * (0.5f + 0.5f * sinf(now * 5.0f))), ui.S(6));
			ui.Poly(p, k, z.owner ? c : cmdui::SURFACE, z.owner ? 70 : 220);
			ui.Outline(p, k, ui.Hair(), z.owner ? c : cmdui::FAINT, 255);
			if (sd && score && sd->key == i)
			{
				// the key zone: a gold frame about its box and what it counts
				cmdui::Pt f[8];
				const float g = ui.S(3);
				ui.Outline(f, kit.Shape(f, px - g, zy - g, pw + 2 * g, ph + 2 * g, 7, 7), fmaxf(1.5f, ui.S(2)), cmdui::WARN, 255);
				ui.Text(px + pw / 2, zy + ph * 0.79f, "x2", cmdui::F_MONO, 11, cmdui::WARN, 255, cmdui::AL_CENTRE, 0, true, false);
			}
			const char l[2] = {z.letter ? z.letter : '?', 0};
			ui.Text(px + pw / 2, zy + ph * (sd && score && sd->key == i ? 0.36f : 0.5f), l, cmdui::F_DISPLAY, many && pw < ui.S(26) ? 13.0f : 15.0f, z.owner ? cmdui::TEXT : cmdui::MUTED, 255, cmdui::AL_CENTRE, 0, true, false);
			if (taking)
			{
				ui.Rect(px, zy + ph + ui.S(3), pw, ui.S(3), cmdui::LINE, 255);
				if (z.progress > 0)
					ui.Rect(px, zy + ph + ui.S(3), pw * h9note::ClampI(z.progress, 0, 100) / 100.0f, ui.S(3), cmdui::SideCol(z.taker), 255);
			}
			px += pw + gap;
		}
		// the clock (and the tickets, where a respawn costs one)
		if (s && s->ext)
		{
			const int left = score ? sd->Left(now) : -1; // a match by tickets has an end: what is left of it, not how long it runs
			const int secs = left >= 0 ? left : s->clock + (int)fmaxf(0.0f, now - s->at);
			const char* what = left >= 0 ? " LEFT" : "";
			if (s->flags & h9note::S_TICKETS)
				snprintf(t, sizeof(t), "%s%d:%02d%s   %d %s", score ? "TICKETS   " : "", secs / 60, secs % 60, what, s->tickets, score ? "RESPAWNS" : "TICKETS");
			else
				snprintf(t, sizeof(t), "%s%d:%02d%s", score ? "TICKETS   " : "", secs / 60, secs % 60, what); // what the two numbers beside it are
			ui.Text(cx, y + H - ui.S(score ? 9.0f : 7.0f), t, cmdui::F_MONO, 15, left >= 0 && left <= 60 ? cmdui::BAD : cmdui::MUTED, 255, cmdui::AL_CENTRE, 0, true, false);
		}
		// the mode and the map, a tab on the top edge
		char lbl[64];
		int o = snprintf(lbl, sizeof(lbl), "STRATEGY%s", mapName && mapName[0] ? "  /  " : "");
		for (const char* c = mapName; c && *c && o < (int)sizeof(lbl) - 1; c++)
			lbl[o++] = (*c >= 'a' && *c <= 'z') ? (char)(*c - 32) : (*c == '_' ? ' ' : *c);
		lbl[o] = 0;
		const float lw = ui.TextW(lbl, cmdui::F_DISPLAY, 12, 2) + ui.S(24);
		kit.Slab(cx - lw / 2, y - ui.S(10), lw, ui.S(18), 5, cmdui::BG, 240, &cmdui::EDGE, 255);
		ui.Text(cx, y - ui.S(1), lbl, cmdui::F_DISPLAY, 12, cmdui::PURPLE, 255, cmdui::AL_CENTRE, 2, true, false);
		float yy = y + H + ui.S(10);
		if (end)
			*end = yy; // the wave's strip begins here, and the commander's button beside it
		if (!s || !strips)
			return yy;
		// the next wave, and how many of the side wait for it
		const int left = s->ext && s->wave >= 0 ? s->wave - (int)fmaxf(0.0f, now - s->at) : -1;
		if (wave && left >= 0)
		{
			const bool who = s->waiting > 0; // how many, never who
			const float cw = ui.S(340), ch = ui.S(who ? 64.0f : 38.0f), wx = cx - cw / 2;
			kit.Slab(wx, yy, cw, ch, 8, cmdui::BG, 224, &cmdui::EDGE, 230);
			ui.Icon("spawn", wx + ui.S(12), yy + ui.S(8), ui.S(22), cmdui::WARN);
			ui.Text(wx + ui.S(44), yy + ui.S(19), "NEXT WAVE", cmdui::F_DISPLAY, 14, cmdui::TEXT, 255, cmdui::AL_LEFT, 1.5f, true, false);
			snprintf(t, sizeof(t), "%d:%02d", left / 60, left % 60);
			ui.Text(wx + cw - ui.S(14), yy + ui.S(19), t, cmdui::F_MONO, 24, cmdui::WARN, 255, cmdui::AL_RIGHT, 0, true, false);
			if (who)
			{
				char w[24];
				snprintf(w, sizeof(w), "%d waiting", s->waiting);
				ui.Text(wx + ui.S(44), yy + ui.S(44), w, cmdui::F_BODY, 19, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true, false);
			}
			if (s->wavePeriod > 0)
				kit.SegBar(wx + ui.S(8), yy + ch - ui.S(5), cw - ui.S(16), fmaxf(1, ui.S(2)), (float)left / s->wavePeriod, cmdui::WARN, cmdui::LINE, 6, 2);
			yy += ch + ui.S(8);
		}
		if (zone)
			yy += ZoneStrip(m, *zone, now, yy, more->freeHalf, more->freeFrom);
		// what wants the side: each a strip under the last
		auto strip = [&](const char* text, cmdui::Rgb c) {
			const float aw = ui.TextW(text, cmdui::F_DISPLAY, 15, 1.5f) + ui.S(66), ah = ui.S(34), sx = cx - aw / 2;
			kit.SlabGlow(sx, yy, aw, ah, 8, c, 80, 7);
			kit.Slab(sx, yy, aw, ah, 8, cmdui::BG, 226);
			kit.Slab(sx, yy, aw, ah, 8, c, 46, &c, 255);
			ui.Icon("alert", sx + ui.S(12), yy + ui.S(6), ui.S(22), c);
			ui.Text(sx + ui.S(42), yy + ah / 2, text, cmdui::F_DISPLAY, 15, cmdui::TEXT, 255, cmdui::AL_LEFT, 1.5f, true);
			yy += ah + ui.S(8);
		};
		if (s->holdThem >= 0)
		{
			const bool who = many && sd && sd->holding >= 1 && sd->holding <= m.sides; // of several enemies: which
			const float at = yy;
			snprintf(t, sizeof(t), "%s VICTORY IN %d:%02d", who ? h9st::SideTag(m, sd->holding) : "ENEMY", s->holdThem / 60, s->holdThem % 60);
			strip(t, cmdui::BAD);
			if (who)
				ui.Text(cx - (ui.TextW(t, cmdui::F_DISPLAY, 15, 1.5f) + ui.S(66)) / 2 + ui.S(42), at + ui.S(17), h9st::SideTag(m, sd->holding), cmdui::F_DISPLAY, 15, cmdui::SideCol(sd->holding), 255, cmdui::AL_LEFT, 1.5f, true);
		}
		if (s->holdUs >= 0)
			snprintf(t, sizeof(t), "TOTAL VICTORY IN %d:%02d", s->holdUs / 60, s->holdUs % 60), strip(t, cmdui::GOOD);
		if (s->flags & h9note::S_NO_BARRACKS)
			strip("NO BARRACKS: NOBODY RESPAWNS", cmdui::BAD);
		else if (s->flags & h9note::S_NO_CREDITS)
			strip(s->flags & h9note::S_NO_SUPPLIES ? "NO SUPPLIES: NOBODY RESPAWNS" : "NO CREDITS: NOBODY RESPAWNS", cmdui::BAD);
		if (s->vote > 0)
			snprintf(t, sizeof(t), "COMMANDER VOTE %d:%02d", s->vote / 60, s->vote % 60), strip(t, cmdui::WARN);
		if (s->mutiny > 0)
			snprintf(t, sizeof(t), "MUTINY VOTE %d:%02d", s->mutiny / 60, s->mutiny % 60), strip(t, cmdui::WARN);
		return yy;
	}
};
} // namespace h9sthud
// ---- end H9 Strategy HUD clusters --------------------------------------------------------------------------------------------------------------
