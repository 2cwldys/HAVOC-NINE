// ---- H9: the team select window in the UI v2 look (cl_h9_st_ui 1) --------------------------------------------------------------------------
// "Pick a side" as two to four cards, one a side in play (1080p reference): its soldier and emblem, its tag and name, its players, people and
// zones, its commander and who is on it, then auto-assign, spectate and close. Every word, colour and picture of a side comes from the server
// (its tag, name, colour, model and emblem: h9_teamsel_pics.h); a side with no picture has the big sign there, and with none at all the cards are
// the low ones they were (previews ui_v2\18b, 18c). It stands for the server's side menu (h9_teamsel.cpp), and knows nothing of a mode: what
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
const int SIDES = 4;    // the most a server can play

enum Pick
{
	PICK_NONE = 0,
	PICK_ONE = 1, // the sides: the menu's own keys
	PICK_TWO = 2,
	PICK_THREE = 3,
	PICK_FOUR = 4,
	PICK_SPECTATE = 5,
	PICK_AUTO = 6, // the window's own: the smaller side, sent as that side's key
	PICK_CLOSE = 10
};
// The number keys: 1 to the last side, then 3 spectate and 4 auto-assign with two sides, 5 and 6 with more, 10 (the 0) close.
inline int KeyOf(Pick p, int sides)
{
	return p == PICK_SPECTATE ? (sides > 2 ? 5 : 3) : (p == PICK_AUTO ? (sides > 2 ? 6 : 4) : (int)p);
}
inline Pick PickOf(int key, int sides)
{
	if (key >= 1 && key <= sides)
		return (Pick)key;
	return key == KeyOf(PICK_SPECTATE, sides) ? PICK_SPECTATE : (key == KeyOf(PICK_AUTO, sides) ? PICK_AUTO : (key == PICK_CLOSE ? PICK_CLOSE : PICK_NONE));
}

struct Side
{
	char tag[24] = {}, name[48] = {};
	int players = 0, humans = 0;
	int extra = -1;                // the third figure (Strategy: zones held); -1 left out
	bool haveCommander = false;    // the mode has commanders
	char commander[NAME_LEN] = {}; // "" none yet
	char names[NAMES][NAME_LEN] = {}; // the first people on it
	int numNames = 0;
	char model[32] = {}, emblem[24] = {}, picture[32] = {}; // its soldiers' model, its emblem and its own soldier picture, by name; "" none
};
struct Model
{
	char title[32] = "PICK A SIDE", sub[64] = {}, foot[128] = {};
	char extraName[16] = "ZONES";
	int sides = 2;  // how many play
	Side side[SIDES + 1]; // 1 up
	int own = 0;    // the side the player is on now; he leaves it if he picks the other
	int gap = -1;   // how many more than the other a side may have (tsm_balance_gap); -1: no rule
	Pick hover = PICK_NONE;
};

// How many a side has without the player himself: what the server counts when he picks (ts_matchmode's pick_side).
inline int Others(const Model& m, int s) { return m.side[s].players - (m.own == s ? 1 : 0); }
// The smallest of the others.
inline int Smallest(const Model& m, int but)
{
	int least = -1;
	for (int s = 1; s <= m.sides; s++)
		if (s != but && (least < 0 || Others(m, s) < least))
			least = Others(m, s);
	return least < 0 ? 0 : least;
}
// By how many a side is over the other (of more than two: the smallest) when the server would refuse him it; 0 while it takes him.
inline int FullBy(const Model& m, int s)
{
	if (m.gap < 0 || s < 1 || s > m.sides)
		return 0;
	const int over = Others(m, s) - Smallest(m, s);
	return over + 1 > m.gap ? (over > 0 ? over : 1) : 0;
}
// The side auto-assign takes: the smallest; of some as large the one with the fewest people (the rest are bots), else the coin's.
inline int AutoSide(const Model& m, int coin)
{
	int tied[SIDES] = {1}, n = 0;
	for (int s = 1; s <= m.sides && s <= SIDES; s++)
	{
		auto humans = [&](int k) { return m.side[k].humans - (m.own == k ? 1 : 0); };
		const int d = n ? Others(m, s) - Others(m, tied[0]) : 0, e = n ? humans(s) - humans(tied[0]) : 0;
		if (d < 0 || (d == 0 && e < 0))
			n = 0;
		else if (d > 0 || e > 0)
			continue;
		tied[n++] = s;
	}
	return tied[n > 1 ? (coin < 0 ? 0 : coin) % n : 0];
}

// What shows a side's soldier and emblem (h9_teamsel_pics.h); a picture that is not made yet is PENDING.
enum State { NONE, PENDING, READY };
struct Pictures
{
	virtual ~Pictures() {}
	virtual State Soldier(const Side& d, int side, float w, float h) = 0;
	virtual State Emblem(const Side& d, float size) = 0;
	virtual void DrawSoldier(cmdui::Ui& ui, const Side& d, int side, float x, float y, float w, float h, cmdui::Rgb c, int a) = 0;
	virtual void DrawEmblem(cmdui::Ui& ui, const Side& d, float x, float y, float size, cmdui::Rgb c, int a) = 0;
};
const float SOLDIER_H = 258.0f, SOLDIER_W = 238.0f; // the soldier's picture
inline float EmblemSize(const cmdui::Ui& ui, float cardW) { return ui.S(cardW < ui.S(380) ? 94.0f : 128.0f); }

struct Box
{
	float x = 0, y = 0, w = 0, h = 0;
	bool In(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};
struct Layout
{
	Box card[SIDES + 1], autoPick, spectate, close;
	int sides = 2;
	bool tall = false;
	Pick At(float x, float y) const
	{
		for (int s = 1; s <= sides; s++)
			if (card[s].In(x, y))
				return (Pick)s;
		return autoPick.In(x, y) ? PICK_AUTO : (spectate.In(x, y) ? PICK_SPECTATE : (close.In(x, y) ? PICK_CLOSE : PICK_NONE));
	}
};
// The tall cards (with a soldier) want this many reference pixels of height; under that much screen the low ones are drawn.
const float TALL_H = 1000.0f;
inline bool TallFits(int H) { return H >= 540; }
// Everything hangs from the middle of the screen; a narrow or a scaled-up one shrinks it to fit (the Ui is begun again at that scale).
inline float FitScale(int W, int H, float userScale, int sides = 2, bool tall = false)
{
	const float s = H / 1080.0f * userScale, need = (sides > 2 ? 48.0f + sides * 318.0f : (tall ? 760.0f : 1120.0f)) * s, high = (tall ? TALL_H : 900.0f) * s;
	float k = 1.0f;
	if (need > W)
		k = W / need;
	if (high * k > H)
		k = H / high;
	return userScale * k;
}
inline Layout Build(cmdui::Ui& ui, int sides = 2, bool tall = false)
{
	const float W = (float)ui.G().Width(), H = (float)ui.G().Height(), cx = W / 2.0f;
	Layout L;
	L.sides = sides < 2 ? 2 : (sides > SIDES ? SIDES : sides), L.tall = tall;
	const int n = L.sides;
	const float gap = ui.S(n == 2 ? 40.0f : (n == 3 ? 28.0f : 18.0f)), w = fminf(ui.S(n == 2 ? 520.0f : 440.0f), (W - ui.S(40) - (n - 1) * gap) / n);
	const float h = ui.S(tall ? 788.0f : 640.0f), all = n * w + (n - 1) * gap, x = cx - all / 2, top = tall ? H / 2 - ui.S(TALL_H / 2 - 94) : H / 2 - ui.S(350);
	for (int s = 1; s <= n; s++)
		L.card[s] = {x + (s - 1) * (w + gap), top, w, h};
	const float by = top + h + ui.S(tall ? 22.0f : 26.0f), bh = ui.S(56), half = (all - ui.S(40)) / 2, bw = (half - ui.S(20)) / 2;
	L.autoPick = {x, by, half, bh};
	L.spectate = {x + half + ui.S(40), by, bw, bh};
	L.close = {x + half + ui.S(60) + bw, by, bw, bh};
	return L;
}
// The tall cards are for a server whose sides have pictures; one that is still being made counts, so the cards do not jump when it comes.
inline bool WantsTall(cmdui::Ui& ui, const Model& m, Pictures* pics)
{
	if (!pics || ui.PlainMode() || !TallFits(ui.G().Height()))
		return false;
	const Layout L = Build(ui, m.sides, true);
	bool any = false;
	for (int s = 1; s <= L.sides; s++)
	{
		const State a = pics->Soldier(m.side[s], s, ui.S(SOLDIER_W), ui.S(SOLDIER_H)), b = pics->Emblem(m.side[s], EmblemSize(ui, L.card[s].w));
		any = any || a != NONE || b != NONE;
	}
	return any;
}

struct Painter
{
	cmdui::Ui& ui;
	cmdui::Kit kit;
	Pictures* pics;
	explicit Painter(cmdui::Ui& u, Pictures* p = nullptr) : ui(u), kit(u), pics(p) {}

	static void Upper(char* out, size_t cap, const char* pre, const char* s)
	{
		snprintf(out, cap, "%s%s", pre, s);
		for (char* c = out; *c; c++)
			if (*c >= 'a' && *c <= 'z')
				*c -= 32;
	}

	// A text of a server's own length: a little smaller before it is cut.
	void Long(float mid, float y, const char* t, int face, float px, float least, cmdui::Rgb c, float track, float w)
	{
		while (px > least && ui.TextW(t, face, px, track) > w)
			px -= px >= 36 ? 8.0f : 3.0f; // in steps: each size is a set of letters of its own
		ui.Text(mid, y, t, face, px, c, 255, cmdui::AL_CENTRE, track, true, true, w);
	}
	// A soft light behind the soldier in the side's colour.
	void Light(float cx, float cy, float rx, float ry, cmdui::Rgb c, int a)
	{
		if (ui.PlainMode())
			return;
		static const float at[4] = {0.0f, 0.35f, 0.68f, 1.0f}, of[4] = {1.0f, 0.7f, 0.22f, 0.0f};
		const int N = 28;
		std::vector<cmdui::Vtx> v;
		auto put = [&](int ring, int k) {
			const float t = k * 6.2831853f / N;
			v.push_back({cx + cosf(t) * rx * at[ring], cy + sinf(t) * ry * at[ring], 0, 0, c.r, c.g, c.b, (uint8_t)(a * of[ring])});
		};
		for (int r = 0; r < 3; r++)
			for (int k = 0; k < N; k++)
			{
				put(r, k), put(r + 1, k), put(r + 1, k + 1);
				if (r)
					put(r, k), put(r + 1, k + 1), put(r, k + 1);
			}
		ui.G().Tris(0, v.data(), (int)v.size(), false);
	}
	static const char* Sign(int s)
	{
		static const char* const k[SIDES + 1] = {"", "defend", "attack", "power", "eye"};
		return s >= 1 && s <= SIDES ? k[s] : "";
	}
	// The head of a tall card: the emblem at the left, the soldier at the right. With no soldier the emblem stands in the middle, with no emblem
	// the side's sign is large.
	void Head(const Side& d, int s, const Box& b, float in, float end, cmdui::Rgb col, cmdui::Rgb ink, bool off)
	{
		const float sw = ui.S(SOLDIER_W), sh = ui.S(SOLDIER_H), es = EmblemSize(ui, b.w), sx = end - sw * 0.82f, sy = b.y + ui.S(18);
		const State so = pics->Soldier(d, s, sw, sh), em = pics->Emblem(d, es);
		if (so != NONE)
			Light(sx + sw * 0.5f, sy + sh * 0.5f, sw * 0.52f, sh * 0.52f, col, off ? 26 : 74);
		pics->DrawSoldier(ui, d, s, sx, sy, sw, sh, off ? cmdui::Rgb{120, 110, 128} : cmdui::WHITE, 255);
		const float left = so != NONE ? fmaxf(in - ui.S(4), in + (sx + sw * 0.16f - in - es) * 0.5f) : b.x + (b.w - es) / 2;
		if (em == NONE)
			ui.Icon(Sign(s), left + es * 0.06f, b.y + ui.S(88) + es * 0.06f, es * 0.88f, ink, 255, 1.4f);
		else
		{
			pics->DrawEmblem(ui, d, left, b.y + ui.S(88), es, ink, 255);
			ui.Icon(Sign(s), in, b.y + ui.S(24), ui.S(40), ink, 255, 1.4f);
		}
		ui.Rect(in, b.y + ui.S(276), end - in, 1, col, off ? 60 : 120);
	}

	void Card(const Model& m, int s, const Box& b, bool tall)
	{
		const Side& d = m.side[s];
		const int full = FullBy(m, s);
		const bool off = full > 0, hot = !off && m.hover == s, slim = b.w < ui.S(380);
		const cmdui::Rgb col = cmdui::SideCol(s), ink = off ? cmdui::FAINT : col;
		const float x = b.x, w = b.w, in = x + ui.S(slim ? 20.0f : 28.0f), end = x + w - ui.S(slim ? 20.0f : 28.0f), mid = x + w / 2;
		if (hot)
			kit.SlabGlow(x, b.y, w, b.h, 18, col, 130, 12);
		kit.Slab(x, b.y, w, b.h, 18, cmdui::BG, 236, hot ? &col : &cmdui::EDGE, 255);
		if (tall)
			ui.Grad(x + ui.S(18), b.y + 1, w - ui.S(18) - 1, ui.S(276), col, hot ? 92 : 52, col, 0);
		else
			ui.Grad(x + ui.S(18), b.y + 1, w - ui.S(18) - 1, ui.S(190), col, hot ? 70 : 30, col, 0);
		ui.Rect(x + ui.S(18), b.y, w - ui.S(18), fmaxf(2, ui.S(4)), col, 255);
		if (tall)
			Head(d, s, b, in, end, col, ink, off);
		else
			ui.Icon(Sign(s), mid - ui.S(44), b.y + ui.S(34), ui.S(88), ink, 255, 1.4f);
		const float y = b.y + (tall ? ui.S(152) : 0.0f), low = b.y + b.h; // from here down the low and the tall card are the same
		char t[96];
		Upper(t, sizeof(t), "", d.tag);
		Long(mid, y + ui.S(158), t, cmdui::F_DISPLAY, 40, 24, ink, 5, w - ui.S(40));
		Long(mid, y + ui.S(198), d.name, cmdui::F_BODY_BOLD, 26, 20, cmdui::TEXT, 0, w - ui.S(slim ? 24.0f : 40.0f));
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
			kit.Slab(in, low - ui.S(126), end - in, ui.S(36), 6, cmdui::BAD, 40);
			snprintf(t, sizeof(t), Others(m, s) <= Smallest(m, s) ? "Full: the sides must stay even" : (m.sides == 2 ? "Full: %d more than the other side" :
				(slim ? "Full: %d over the smallest side" : "Full: %d more than the smallest side")), full);
			Long(mid, low - ui.S(108), t, cmdui::F_BODY_BOLD, 21, 16, cmdui::BAD, 0, end - in - ui.S(8));
		}
		Upper(t, sizeof(t), "JOIN ", d.tag);
		const char key[2] = {(char)('0' + s), 0};
		kit.Button(in, low - ui.S(78), end - in, ui.S(52), t, hot ? cmdui::ST_HOT : (off ? cmdui::ST_OFF : cmdui::ST_NORMAL), key, nullptr, 18);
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
		const Layout L = Build(ui, m.sides, WantsTall(ui, m, pics));
		const float W = (float)ui.G().Width(), H = (float)ui.G().Height(), top = L.card[1].y;
		ui.Rect(0, 0, W, H, cmdui::VOIDC, 165);
		ui.Text(W / 2, top - ui.S(L.tall ? 74.0f : 78.0f), m.title, cmdui::F_DISPLAY, 34, cmdui::TEXT, 255, cmdui::AL_CENTRE, 6, true);
		ui.Text(W / 2, top - ui.S(L.tall ? 34.0f : 38.0f), m.sub, cmdui::F_DISPLAY, 14, cmdui::PURPLE, 255, cmdui::AL_CENTRE, 3, true);
		for (int s = 1; s <= L.sides; s++)
			Card(m, s, L.card[s], L.tall);
		auto button = [&](const Box& b, const char* label, Pick p, const char* icon, float px) {
			const char key[2] = {(char)('0' + KeyOf(p, L.sides) % 10), 0};
			const bool first = p == PICK_AUTO && m.hover == PICK_NONE; // Enter's: lit while the mouse is on nothing
			kit.Button(b.x, b.y, b.w, b.h, label, m.hover == p || first ? cmdui::ST_HOT : cmdui::ST_NORMAL, p == PICK_AUTO ? "ENTER" : key, icon, px);
		};
		button(L.autoPick, "PICK FOR ME", PICK_AUTO, "team", 17);
		button(L.spectate, "SPECTATE", PICK_SPECTATE, nullptr, 14);
		button(L.close, "CLOSE", PICK_CLOSE, nullptr, 14);
		ui.Text(W / 2, L.close.y + ui.S(L.tall ? 80.0f : 88.0f), m.foot, cmdui::F_BODY, 22, cmdui::MUTED, 255, cmdui::AL_CENTRE, 0, true, true, W - ui.S(40));
	}
};
} // namespace h9teamsel
