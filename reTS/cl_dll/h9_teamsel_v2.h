// ---- H9: the team select window in the UI v2 look (cl_h9_st_ui 1) --------------------------------------------------------------------------
// "Pick a side" as two cards (previews ui_v2\18b, 18c; 1080p reference): each side's emblem, names, its players, people and zones, its commander
// and who is on it, then auto-assign, spectate and close. It stands for the server's side menu (h9_teamsel.cpp), and knows nothing of a mode: what
// a mode adds (a third figure, a commander, a line under the title) is passed in and left out when it is not there.
//
// Pure, as h9_cmdui.h: tests\render_teamsel_v2.cpp draws it over the CPU rasteriser and checks the rules.
#pragma once

#include "h9_cmdui.h"
#include "h9_cmdui_kit.h"

namespace h9teamsel
{
const int NAMES = 6;    // the names a card has room for, two to a row (four of a side that is full: its line stands there)
const int NAME_LEN = 32;

enum Pick
{
	PICK_NONE = 0,
	PICK_ONE = 1,   // the menu's own keys: 1 and 2 the sides, 3 spectate, 10 close
	PICK_TWO = 2,
	PICK_SPECTATE = 3,
	PICK_AUTO = 4,  // the window's own: the smaller side, sent as that side's key
	PICK_CLOSE = 10
};

struct Side
{
	char tag[24] = {}, name[48] = {};
	int players = 0, humans = 0;
	int extra = -1;                // the third figure (Strategy: zones held); -1 left out
	bool haveCommander = false;    // the mode has commanders
	char commander[NAME_LEN] = {}; // "" none yet
	char names[NAMES][NAME_LEN] = {}; // the first people on it
	int numNames = 0;
};
struct Model
{
	char title[32] = "PICK A SIDE", sub[64] = {}, foot[128] = {};
	char extraName[16] = "ZONES";
	Side side[3];   // 1 and 2
	int own = 0;    // the side the player is on now; he leaves it if he picks the other
	int gap = -1;   // how many more than the other a side may have (tsm_balance_gap); -1: no rule
	Pick hover = PICK_NONE;
};

// How many a side has without the player himself: what the server counts when he picks (ts_matchmode's pick_side).
inline int Others(const Model& m, int s) { return m.side[s].players - (m.own == s ? 1 : 0); }
// By how many a side is over the other when the server would refuse him it; 0 while it takes him.
inline int FullBy(const Model& m, int s)
{
	if (m.gap < 0 || (s != 1 && s != 2))
		return 0;
	const int over = Others(m, s) - Others(m, 3 - s);
	return over + 1 > m.gap ? (over > 0 ? over : 1) : 0;
}
// The side auto-assign takes: the smaller one; of two as large the one with fewer people (the rest are bots), else the coin's.
inline int AutoSide(const Model& m, bool coin)
{
	const int a = Others(m, 1), b = Others(m, 2);
	if (a != b)
		return a < b ? 1 : 2;
	const int ha = m.side[1].humans - (m.own == 1 ? 1 : 0), hb = m.side[2].humans - (m.own == 2 ? 1 : 0);
	if (ha != hb)
		return ha < hb ? 1 : 2;
	return coin ? 2 : 1;
}

struct Box
{
	float x = 0, y = 0, w = 0, h = 0;
	bool In(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};
struct Layout
{
	Box card[3], autoPick, spectate, close;
	Pick At(float x, float y) const
	{
		for (int s = 1; s <= 2; s++)
			if (card[s].In(x, y))
				return (Pick)s;
		return autoPick.In(x, y) ? PICK_AUTO : (spectate.In(x, y) ? PICK_SPECTATE : (close.In(x, y) ? PICK_CLOSE : PICK_NONE));
	}
};
// Everything hangs from the middle of the screen; a narrow or a scaled-up one shrinks it to fit (the Ui is begun again at that scale).
inline float FitScale(int W, int H, float userScale)
{
	const float s = H / 1080.0f * userScale, need = 1120.0f * s, tall = 900.0f * s;
	float k = 1.0f;
	if (need > W)
		k = W / need;
	if (tall * k > H)
		k = H / tall;
	return userScale * k;
}
inline Layout Build(cmdui::Ui& ui)
{
	const float cx = ui.G().Width() / 2.0f, top = ui.G().Height() / 2.0f - ui.S(350);
	Layout L;
	L.card[1] = {cx - ui.S(540), top, ui.S(520), ui.S(640)};
	L.card[2] = {cx + ui.S(20), top, ui.S(520), ui.S(640)};
	const float by = top + ui.S(666), bh = ui.S(56);
	L.autoPick = {cx - ui.S(540), by, ui.S(520), bh};
	L.spectate = {cx + ui.S(20), by, ui.S(250), bh};
	L.close = {cx + ui.S(290), by, ui.S(250), bh};
	return L;
}

struct Painter
{
	cmdui::Ui& ui;
	cmdui::Kit kit;
	explicit Painter(cmdui::Ui& u) : ui(u), kit(u) {}

	static void Upper(char* out, size_t cap, const char* pre, const char* s)
	{
		snprintf(out, cap, "%s%s", pre, s);
		for (char* c = out; *c; c++)
			if (*c >= 'a' && *c <= 'z')
				*c -= 32;
	}

	void Card(const Model& m, int s, const Box& b)
	{
		const Side& d = m.side[s];
		const int full = FullBy(m, s);
		const bool off = full > 0, hot = !off && m.hover == s;
		const cmdui::Rgb col = cmdui::SideCol(s), ink = off ? cmdui::FAINT : col;
		const float x = b.x, y = b.y, w = b.w, in = x + ui.S(28), end = x + w - ui.S(28), mid = x + w / 2;
		if (hot)
			kit.SlabGlow(x, y, w, b.h, 18, col, 130, 12);
		kit.Slab(x, y, w, b.h, 18, cmdui::BG, 236, hot ? &col : &cmdui::EDGE, 255);
		ui.Grad(x + ui.S(18), y + 1, w - ui.S(18) - 1, ui.S(190), col, hot ? 70 : 30, col, 0);
		ui.Rect(x + ui.S(18), y, w - ui.S(18), fmaxf(2, ui.S(4)), col, 255);
		ui.Icon(s == 1 ? "defend" : "attack", mid - ui.S(44), y + ui.S(34), ui.S(88), ink, 255, 1.4f);
		char t[96];
		Upper(t, sizeof(t), "", d.tag);
		ui.Text(mid, y + ui.S(158), t, cmdui::F_DISPLAY, 40, ink, 255, cmdui::AL_CENTRE, 5, true, true, w - ui.S(40));
		ui.Text(mid, y + ui.S(198), d.name, cmdui::F_BODY_BOLD, 26, cmdui::TEXT, 255, cmdui::AL_CENTRE, 0, true, true, w - ui.S(40));
		// the figures
		const int n = d.extra >= 0 ? 3 : 2;
		const float gap = ui.S(8), bw = (end - in - gap * (n - 1)) / n;
		const char* const head[3] = {"PLAYERS", "BOTS", m.extraName};
		const int val[3] = {d.humans, d.players - d.humans, d.extra};
		for (int i = 0; i < n; i++)
		{
			const float bx = in + i * (bw + gap);
			ui.Rect(bx, y + ui.S(232), bw, ui.S(74), cmdui::SURFACE, 220);
			ui.Text(bx + bw / 2, y + ui.S(250), head[i], cmdui::F_DISPLAY, 11, cmdui::MUTED, 255, cmdui::AL_CENTRE, 2, true, false);
			snprintf(t, sizeof(t), "%d", val[i]);
			ui.Text(bx + bw / 2, y + ui.S(282), t, cmdui::F_MONO, 32, cmdui::TEXT, 255, cmdui::AL_CENTRE, 0, true);
		}
		float ly = y + ui.S(332);
		if (d.haveCommander)
		{
			kit.Caption(in, ly, "COMMANDER", end, nullptr, cmdui::MUTED, 11);
			ui.Icon("soldier", in, ly + ui.S(20), ui.S(28), col);
			ui.Text(in + ui.S(40), ly + ui.S(34), d.commander[0] ? d.commander : "None yet: stand for it", cmdui::F_BODY_BOLD, 24, d.commander[0] ? cmdui::TEXT : cmdui::WARN, 255,
				cmdui::AL_LEFT, 0, true, true, end - in - ui.S(40));
			ly += ui.S(76);
		}
		kit.Caption(in, ly, "ON THIS SIDE", end, nullptr, cmdui::MUTED, 11);
		Names(d, in, ly + ui.S(30), (end - in) / 2, off ? 4 : 6);
		if (off)
		{
			kit.Slab(in, y + b.h - ui.S(126), end - in, ui.S(36), 6, cmdui::BAD, 40);
			snprintf(t, sizeof(t), Others(m, s) > Others(m, 3 - s) ? "Full: %d more than the other side" : "Full: the sides must stay even", full);
			ui.Text(mid, y + b.h - ui.S(108), t, cmdui::F_BODY_BOLD, 21, cmdui::BAD, 255, cmdui::AL_CENTRE, 0, true);
		}
		Upper(t, sizeof(t), "JOIN ", d.tag);
		kit.Button(in, y + b.h - ui.S(78), end - in, ui.S(52), t, hot ? cmdui::ST_HOT : (off ? cmdui::ST_OFF : cmdui::ST_NORMAL), s == 1 ? "1" : "2", nullptr, 18);
	}

	// Two to a row. The last place says who is not named: "+ 6 bots" when they are all bots, else "+ 57 more".
	void Names(const Side& d, float x, float y, float colW, int room)
	{
		const int bots = d.players - d.humans;
		int show = d.numNames < room ? d.numNames : room;
		if (d.players > show && show == room)
			show = room - 1;
		const int rest = d.players - show;
		if (d.players <= 0)
		{
			ui.Text(x, y, "Nobody yet", cmdui::F_BODY, 22, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true);
			return;
		}
		for (int i = 0; i < show; i++)
		{
			char fit[NAME_LEN + 4];
			ui.Fit(fit, sizeof(fit), d.names[i], cmdui::F_BODY, 22, colW - ui.S(12));
			ui.Text(x + (i % 2) * colW, y + (i / 2) * ui.S(30), fit, cmdui::F_BODY, 22, cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true);
		}
		if (rest > 0)
		{
			char t[32];
			snprintf(t, sizeof(t), rest == bots ? (rest == 1 ? "+ %d bot" : "+ %d bots") : "+ %d more", rest);
			ui.Text(x + (show % 2) * colW, y + (show / 2) * ui.S(30), t, cmdui::F_BODY, 22, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true);
		}
	}

	void Draw(const Model& m)
	{
		const Layout L = Build(ui);
		const float W = (float)ui.G().Width(), H = (float)ui.G().Height(), top = L.card[1].y;
		ui.Rect(0, 0, W, H, cmdui::VOIDC, 165);
		ui.Text(W / 2, top - ui.S(78), m.title, cmdui::F_DISPLAY, 34, cmdui::TEXT, 255, cmdui::AL_CENTRE, 6, true);
		ui.Text(W / 2, top - ui.S(38), m.sub, cmdui::F_DISPLAY, 14, cmdui::PURPLE, 255, cmdui::AL_CENTRE, 3, true);
		Card(m, 1, L.card[1]);
		Card(m, 2, L.card[2]);
		auto button = [&](const Box& b, const char* label, Pick p, const char* key, const char* icon, float px) {
			kit.Button(b.x, b.y, b.w, b.h, label, m.hover == p ? cmdui::ST_HOT : cmdui::ST_NORMAL, key, icon, px);
		};
		button(L.autoPick, "AUTO-ASSIGN: SMALLER SIDE", PICK_AUTO, "4", "team", 17);
		button(L.spectate, "SPECTATE", PICK_SPECTATE, "3", nullptr, 14);
		button(L.close, "CLOSE", PICK_CLOSE, "0", nullptr, 14);
		ui.Text(W / 2, L.close.y + ui.S(88), m.foot, cmdui::F_BODY, 22, cmdui::MUTED, 255, cmdui::AL_CENTRE, 0, true, true, W - ui.S(40));
	}
};
} // namespace h9teamsel
