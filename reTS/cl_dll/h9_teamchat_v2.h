// ---- H9 Strategy chat in the UI v2 look ----------------------------------------------------------------------------------------------------
// Strategy's chat HUD for global (ALL) and team chat, drawn in the command UI's own look (h9_cmdui*.h; the approved mockups
// export-weapons\strategy\previews\ui_v2\14_chat_reading and 15_chat_typing). Two modes:
//   reading: the newest lines at the bottom left, above the vitals, each on its own dark plate; older ones dimmer, every line fading out
//            READ_FULL to READ_LIFE seconds after it came. A line: the time stamp, the ALL or TEAM chip, a CMDR badge for the side's
//            commander, a DEAD badge, the name in its side's colour, the words.
//   typing:  the console: the ALL | TEAM switch (TAB), the side's name and how many are online, the scrollback (PGUP / PGDN, HISTORY lines
//            kept) with "N older" and a scrollbar, the input with an orange focus glow, the channel chip, the caret and the count, and the
//            keys under it.
// h9_teamchat.cpp feeds it the players' say and say_team lines (the notices are popups, h9_stnote.cpp) and the keys; cl_h9_st_ui 0 or a map
// that is not Strategy keeps the old window. Pure: no engine in it (tests\render_teamchat_v2.cpp draws the previews with it).
#pragma once

#include "h9_cmdui_kit.h"
#include "h9_strategy_calc.h" // h9st::CHAT_TEAM, CHAT_ALL, ChatLine

#include <ctype.h>

namespace h9chat
{
// the look's names (h9st has an Rgb of its own: never "using namespace" both)
using cmdui::Rgb;
using cmdui::Pt;
using cmdui::Kit;
using cmdui::Mix;
using cmdui::SideCol;
using cmdui::VOIDC;
using cmdui::BG;
using cmdui::SURFACE;
using cmdui::RAISED;
using cmdui::LINE;
using cmdui::EDGE;
using cmdui::PURPLE;
using cmdui::PURPLE_DEEP;
using cmdui::ORANGE;
using cmdui::ORANGE_HOT;
using cmdui::ON_ORANGE;
using cmdui::TEXT;
using cmdui::MUTED;
using cmdui::FAINT;
using cmdui::NEUTRAL;
using cmdui::F_DISPLAY;
using cmdui::F_BODY_MED;
using cmdui::F_BODY;
using cmdui::F_BODY_BOLD;
using cmdui::F_MONO;
using cmdui::AL_LEFT;
using cmdui::AL_CENTRE;
using cmdui::AL_RIGHT;
using CUi = cmdui::Ui;

const int HISTORY = 64;       // lines kept for the scrollback
const int TYPE_MAX = 127;     // characters one can type (the engine's own say line; Host_Say cuts at 126 less "(TEAM) name: ")
const int READ_LINES = 4;     // lines shown while reading
const float READ_FULL = 7.0f; // seconds a line stays whole while reading
const float READ_LIFE = 10.0f; // and gone by then (h9st::WINDOW_SHOW_SECS)
const int NAME_LEN = 40, MSG_LEN = h9st::CHAT_LEN;
const int WRAP_ROWS = 4;      // rows one message wraps into at most

// ---- the lines ---------------------------------------------------------------------------------------------------------------------------
struct Line
{
	int chan;       // h9st::CHAT_TEAM or CHAT_ALL
	int side;       // the speaker's (the scoreboard's team): his name's colour
	bool cmdr;      // his side's commander
	bool dead;      // dead when he spoke
	int count;      // the same line again right after itself: "(x3)"
	float at;       // the client's time it came (the fade)
	float clock;    // the map's clock then, seconds (the stamp)
	char name[NAME_LEN];
	char msg[MSG_LEN];
};

// The lines kept, the oldest first.
struct History
{
	Line l[HISTORY];
	int n = 0;

	void Clear() { n = 0; }
	void Add(const Line& in)
	{
		if (n > 0)
		{
			Line& last = l[n - 1];
			if (last.chan == in.chan && last.side == in.side && !strcmp(last.name, in.name) && !strcmp(last.msg, in.msg))
			{
				last.count++;
				last.at = in.at;
				last.clock = in.clock;
				last.dead = in.dead;
				return;
			}
		}
		if (n == HISTORY)
		{
			memmove(&l[0], &l[1], sizeof(Line) * (HISTORY - 1));
			n--;
		}
		l[n] = in;
		l[n].count = 1;
		n++;
	}
};

// A player's say or say_team line (h9st::ParseSay's) as a Line; false for anything else.
inline bool FromSay(const h9st::ChatLine& c, bool cmdr, bool dead, float at, float clock, Line& out, int sides = 2)
{
	if (c.kind != h9st::CHAT_TEAM && c.kind != h9st::CHAT_ALL)
		return false;
	memset(&out, 0, sizeof(out));
	out.chan = c.kind;
	out.side = c.team >= 1 && c.team <= sides ? c.team : 0;
	out.cmdr = cmdr;
	out.dead = dead;
	out.count = 1;
	out.at = at;
	out.clock = clock;
	int nl = c.nameLen < NAME_LEN - 1 ? c.nameLen : NAME_LEN - 1;
	snprintf(out.name, sizeof(out.name), "%.*s", nl, c.text);
	const char* m = c.text + c.nameLen;
	if (c.nameLen > 0 && m[0] == ':')
		m++;
	while (*m == ' ')
		m++;
	snprintf(out.msg, sizeof(out.msg), "%s", m);
	return out.msg[0] != 0 || out.name[0] != 0;
}

// The stamp: the map's clock as m:ss (mm:ss past ten minutes, the minutes running on past an hour).
inline void Stamp(float secs, char* out, int room)
{
	int s = secs > 0.0f ? (int)secs : 0;
	snprintf(out, room, "%d:%02d", s / 60, s % 60);
}

// The scrollback can go back as far as the oldest line.
inline int ClampScroll(int scroll, const History& h)
{
	const int most = h.n > 0 ? h.n - 1 : 0;
	return scroll < 0 ? 0 : (scroll > most ? most : scroll);
}

// What the console shows besides the lines.
struct Console
{
	int chan = h9st::CHAT_TEAM; // the channel typed in
	int scroll = 0;             // lines back from the newest
	const char* typed = "";
	int side = 0;               // the player's
	const char* sideName = "";  // the server's name of it (h9st::SideName)
	int online = 0;             // players on the channel: the side's for TEAM, everyone's for ALL
};

// A box on the screen (for other panels to keep clear of), have false when nothing is drawn.
struct Box
{
	float x = 0, y = 0, w = 0, h = 0;
	bool have = false;
};

// ---- the painter -------------------------------------------------------------------------------------------------------------------------
// Reference sizes (1080p) from the mockup (scratchpad ui_v2\mock\s_chat.py).
const float READ_X = 40;        // the lines' left edge (the plate is 10 more to the left)
const float READ_BOTTOM = 157;  // the newest plate's foot above the screen's foot: the vitals keep the 132 under it free
const float READ_MAXW = 700;    // a plate at most
const float PLATE_H = 34, PLATE_GAP = 6, WRAP_STEP = 26;
const float CON_X = 28, CON_W = 720, CON_H = 430, CON_BOTTOM = 188; // the console: its foot 188 above the screen's (its keys under it)
const float ROW_STEP = 38, ROW_WRAP = 28;
const float MSG_PX = 22, STAMP_PX = 15, CHIP_PX = 11, CHIP_TRACK = 1.2f;

class Painter
{
public:
	explicit Painter(CUi& u) : ui(u), kit(u) {}

	// reading: the newest READ_LINES lines still alive at `now`
	Box Reading(const History& h, float now)
	{
		Box box;
		const float x = ui.S(READ_X);
		float bottom = ui.G().Height() - ui.S(READ_BOTTOM);
		static const float rankFade[READ_LINES] = {1.0f, 0.85f, 0.62f, 0.38f};
		float x1 = 0, y0 = bottom;
		int rank = 0;
		for (int k = h.n - 1; k >= 0 && rank < READ_LINES; k--, rank++)
		{
			const Line& ln = h.l[k];
			const float age = now - ln.at;
			if (age >= READ_LIFE || age < -1.0f)
				break; // older ones are older still
			float life = age <= READ_FULL ? 1.0f : 1.0f - (age - READ_FULL) / (READ_LIFE - READ_FULL);
			life *= rankFade[rank];
			const int a = (int)(255 * life + 0.5f);
			if (a <= 4)
				continue;
			// measured first, for the plate
			const Measure m = Lay(ln, x, ui.S(READ_MAXW) - ui.S(24), true, ui.S(WRAP_STEP));
			const float ph = ui.S(PLATE_H) + (m.rows - 1) * ui.S(WRAP_STEP);
			const float py = bottom - ph;
			const float pw = fminf(m.right - x + ui.S(24), ui.S(READ_MAXW));
			kit.Slab(x - ui.S(10), py, pw, ph, 6, BG, (int)(205 * life));
			DrawLine(ln, x, py + ui.S(PLATE_H) / 2, a, m);
			x1 = fmaxf(x1, x - ui.S(10) + pw);
			y0 = py;
			bottom = py - ui.S(PLATE_GAP);
		}
		if (x1 > 0)
		{
			box.x = x - ui.S(10), box.y = y0, box.w = x1 - box.x, box.h = ui.G().Height() - ui.S(READ_BOTTOM) - y0;
			box.have = true;
		}
		return box;
	}

	// typing: the console
	Box Typing(const History& h, const Console& c)
	{
		Box box;
		const float x = ui.S(CON_X), w = ui.S(CON_W), ch = ui.S(CON_H);
		const float y = ui.G().Height() - ui.S(CON_BOTTOM) - ch;
		const bool team = c.chan == h9st::CHAT_TEAM;
		const Rgb sideC = SideCol(c.side);
		const Rgb chanC = team ? sideC : NEUTRAL;
		Pt p[8];
		const int n = kit.Shape(p, x, y, w, ch, 14, 14);
		ui.Glow(p, n, team ? sideC : PURPLE_DEEP, 70, ui.S(10));
		kit.Panel(x, y, w, ch, 14);

		// the header: the channel switch, TAB, the side and who is online
		const float sx = x + ui.S(18), sy = y + ui.S(16), mid = sy + ui.S(17);
		const char* const labels[2] = {"ALL", "TEAM"};
		for (int i = 0; i < 2; i++)
		{
			const bool on = (i == 1) == team;
			const Rgb col = i == 1 ? sideC : NEUTRAL;
			const float bw = ui.S(110), bx = sx + i * (bw + ui.S(4));
			Pt b[8];
			const int bn = kit.Shape(b, bx, sy, bw, ui.S(34), 6, 6);
			if (on)
			{
				ui.Poly(b, bn, col, 70);
				ui.Outline(b, bn, ui.Hair(), col, 255);
				ui.Rect(bx + ui.S(6), sy + ui.S(31), bw - ui.S(12), fmaxf(2, ui.S(3)), col, 255);
			}
			else
			{
				ui.Poly(b, bn, SURFACE, ui.Ground(200));
				ui.Outline(b, bn, ui.Hair(), LINE, 255);
			}
			ui.Text(bx + bw / 2, mid, labels[i], F_DISPLAY, 14, on ? TEXT : MUTED, 255, AL_CENTRE, 2.0f, true, false);
		}
		ui.Text(sx + ui.S(234), mid, "TAB", F_MONO, 15, MUTED, 255, AL_LEFT, 0, true, false);
		const float swEnd = (float)ui.Text(sx + ui.S(270), mid, "switches", F_BODY, 18, FAINT, 255, AL_LEFT, 0, true, false);
		{
			char who[96], up[64], fit[96];
			int i = 0;
			const char* src = team ? (c.sideName ? c.sideName : "") : "ALL PLAYERS";
			for (; src[i] && i < (int)sizeof(up) - 1; i++)
				up[i] = (char)toupper((unsigned char)src[i]);
			up[i] = 0;
			if (up[0])
				snprintf(who, sizeof(who), "%s  \xB7  %d online", up, c.online);
			else
				snprintf(who, sizeof(who), "%d online", c.online);
			ui.Fit(fit, sizeof(fit), who, F_BODY_BOLD, 19, x + w - ui.S(20) - swEnd - ui.S(16));
			ui.Text(x + w - ui.S(20), mid, fit, F_BODY_BOLD, 19, team ? sideC : TEXT, 255, AL_RIGHT, 0, true, false);
		}
		ui.Rect(x + ui.S(12), y + ui.S(62), w - ui.S(24), 1, LINE, 255);

		// the scrollback: the newest lines that fit, `scroll` lines back, filled from the foot of the area
		const float iy = y + ch - ui.S(62);       // the input's top
		const float areaTop = y + ui.S(89), areaBot = iy - ui.S(10);
		const int scroll = ClampScroll(c.scroll, h);
		float foot = areaBot - (scroll > 0 ? ui.S(22) : 0);
		const float lx = x + ui.S(22), maxRight = x + w - ui.S(30);
		int first = h.n - scroll, shown = 0;
		struct Placed
		{
			int k;
			float top;
			Measure m;
		};
		Placed placed[16];
		for (int k = h.n - 1 - scroll; k >= 0 && shown < 16; k--)
		{
			const Measure m = Lay(h.l[k], lx, maxRight - lx, true, ui.S(ROW_WRAP));
			const float tall = ui.S(ROW_STEP) + (m.rows - 1) * ui.S(ROW_WRAP);
			if (foot - tall < areaTop && shown > 0)
				break;
			foot -= tall;
			placed[shown++] = {k, foot, m};
			first = k;
		}
		for (int i = 0; i < shown; i++)
			DrawLine(h.l[placed[i].k], lx, placed[i].top + ui.S(ROW_STEP) / 2, 255, placed[i].m);
		const int older = first;
		char note[48];
		if (older > 0)
		{
			snprintf(note, sizeof(note), "%d older  \xB7  PGUP", older);
			ui.Text(x + w / 2, y + ui.S(78), note, F_BODY, 17, FAINT, 255, AL_CENTRE, 0, true, false);
		}
		if (scroll > 0)
		{
			snprintf(note, sizeof(note), "%d newer  \xB7  PGDN", scroll);
			ui.Text(x + w / 2, areaBot - ui.S(10), note, F_BODY, 17, ORANGE_HOT, 255, AL_CENTRE, 0, true, false);
		}
		if (h.n == 0)
			ui.Text(x + w / 2, (areaTop + areaBot) / 2, "No messages yet", F_BODY, 19, FAINT, 255, AL_CENTRE, 0, true, false);

		// the scrollbar: the share shown, where it stands
		{
			const float tx = x + w - ui.S(14), tt = y + ui.S(92), th = areaBot - tt;
			ui.Rect(tx, tt, fmaxf(2, ui.S(3)), th, LINE, 255);
			if (h.n > 0)
			{
				float th1 = th * shown / h.n;
				th1 = fmaxf(th1, ui.S(24));
				float top = tt + th * older / h.n;
				if (top + th1 > tt + th)
					top = tt + th - th1;
				ui.Rect(tx, top, fmaxf(2, ui.S(3)), th1, PURPLE, 255);
			}
		}

		// the input: the focus glow, the channel chip, the chevron, the words (their end when too long), the caret, the count
		{
			Pt ip[8];
			const float ix = x + ui.S(14), iw = w - ui.S(28), ih = ui.S(46);
			const int in = kit.Shape(ip, ix, iy, iw, ih, 8, 8);
			ui.Glow(ip, in, ORANGE, 80, ui.S(6));
			ui.Poly(ip, in, VOIDC, 240);
			ui.Outline(ip, in, ui.Hair(), ORANGE, 255);
			const float imid = iy + ih / 2;
			const float cw = ChanChip(x + ui.S(26), imid, c.chan, chanC, 255);
			ui.Icon("chev", x + ui.S(26) + cw + ui.S(2), imid - ui.S(11), ui.S(22), chanC);
			char count[24];
			const int len = c.typed ? (int)strlen(c.typed) : 0;
			snprintf(count, sizeof(count), "%d / %d", len, TYPE_MAX);
			const float cntW = (float)ui.TextW(count, F_MONO, 15);
			ui.Text(x + w - ui.S(30), imid, count, F_MONO, 15, len >= TYPE_MAX ? ORANGE_HOT : MUTED, 255, AL_RIGHT, 0, true, false);
			const float tx = x + ui.S(26) + cw + ui.S(28);
			const float room = x + w - ui.S(30) - cntW - ui.S(16) - tx - ui.S(6);
			const char* from = c.typed ? c.typed : "";
			while (*from && ui.TextW(from, F_BODY_MED, 23) > room)
				from++;
			float e = tx;
			if (*from)
				e = (float)ui.Text(tx, imid, from, F_BODY_MED, 23, TEXT, 255, AL_LEFT, 0, true, false);
			else
				ui.Text(tx, imid, team ? "Message your side" : "Message everyone", F_BODY_MED, 23, FAINT, 255, AL_LEFT, 0, true, false);
			const float blink = fmodf(ui.Now(), 1.0f);
			if (blink < 0.62f)
				ui.Rect(floorf(e + ui.S(3)), iy + ui.S(11), fmaxf(2, ui.S(2)), ui.S(24), ORANGE, 255);
		}

		// the keys under it
		float kx = x + ui.S(4);
		const float ky = y + ch + ui.S(12);
		static const char* const keys[4][2] = {{"ENTER", "send"}, {"ESC", "close"}, {"TAB", "channel"}, {"PGUP", "scroll"}};
		for (const auto& k : keys)
		{
			const float kw = kit.Keycap(kx, ky, k[0], 24, cmdui::ST_NORMAL, 13);
			kx = ui.Text(kx + kw + ui.S(6), ky + ui.S(12), k[1], F_BODY, 18, TEXT, 255, AL_LEFT, 0, true, true) + ui.S(18);
		}

		box.x = x - ui.S(4), box.y = y - ui.S(4), box.w = w + ui.S(8), box.h = ky + ui.S(24) - box.y;
		box.have = true;
		return box;
	}

private:
	CUi& ui;
	Kit kit;

	// a line laid out: where its parts go, the message in rows
	struct Measure
	{
		float stampW, chipW, cmdrW, deadW, nameEnd, msgX, indent, right;
		int rows;
		float step;
		char row[WRAP_ROWS][128];
	};

	float ChipW(const char* s, float pad) { return ui.TextW(s, F_DISPLAY, CHIP_PX, CHIP_TRACK) + ui.S(pad); }

	// the ALL or TEAM chip, centred on cy; its width
	float ChanChip(float x, float cy, int chan, Rgb col, int a)
	{
		const char* s = chan == h9st::CHAT_TEAM ? "TEAM" : "ALL";
		const float w = ChipW(s, 16), hh = ui.S(24);
		kit.Slab(x, cy - hh / 2, w, hh, 4, col, (chan == h9st::CHAT_TEAM ? 50 : 26) * a / 255, &col, 200 * a / 255);
		ui.Text(x + w / 2, cy, s, F_DISPLAY, CHIP_PX, TEXT, a, AL_CENTRE, CHIP_TRACK, true, false);
		return w;
	}
	float Badge(float x, float cy, const char* s, Rgb fill, int fillA, Rgb col, int a)
	{
		const float w = ChipW(s, 12), hh = ui.S(22);
		kit.Slab(x, cy - hh / 2, w, hh, 3, fill, fillA * a / 255);
		ui.Text(x + w / 2, cy, s, F_DISPLAY, CHIP_PX, col, a, AL_CENTRE, CHIP_TRACK, true, false);
		return w;
	}

	// the words of a message in rows: the first from msgX, the rest from indent, none past right
	int WrapMsg(const char* s, float firstW, float restW, char (*out)[128])
	{
		int n = 0;
		const char* p = s;
		while (*p && n < WRAP_ROWS)
		{
			const float avail = n == 0 ? firstW : restW;
			if ((int)strlen(p) < 127 && ui.TextW(p, F_BODY_MED, MSG_PX) <= avail)
			{
				snprintf(out[n++], 128, "%s", p); // the rest fits
				return n;
			}
			// the most whole words that fit; a word wider than a row is cut where it must be
			int take = 0, lastSpace = -1;
			char trial[128];
			const int len = (int)strlen(p);
			for (int i = 1; i <= len && i < 127; i++)
			{
				if (p[i - 1] == ' ')
					lastSpace = i - 1;
				snprintf(trial, sizeof(trial), "%.*s", i, p);
				if (ui.TextW(trial, F_BODY_MED, MSG_PX) > avail)
					break;
				take = i;
			}
			if (take < len && take < 127)
			{
				if (lastSpace > 0 && lastSpace <= take)
					take = lastSpace;
				else if (take == 0)
					take = n == 0 && firstW < restW ? 0 : 1;
			}
			if (n == WRAP_ROWS - 1 && take < len)
			{
				// the last row: what fits, then "..."
				char cut[128];
				ui.Fit(cut, sizeof(cut), p, F_BODY_MED, MSG_PX, avail);
				snprintf(out[n++], 128, "%s", cut);
				return n;
			}
			snprintf(out[n++], 128, "%.*s", take, p);
			p += take;
			while (*p == ' ')
				p++;
		}
		return n > 0 ? n : (snprintf(out[0], 128, "%s", ""), 1);
	}

	Measure Lay(const Line& ln, float x, float maxW, bool stamp, float step)
	{
		Measure m;
		memset(&m, 0, sizeof(m));
		m.step = step;
		char st[16];
		Stamp(ln.clock, st, sizeof(st));
		float cx = x;
		if (stamp)
		{
			m.stampW = (float)ui.TextW(st, F_MONO, STAMP_PX);
			cx += m.stampW + ui.S(10);
		}
		m.indent = cx;
		m.chipW = ChipW(ln.chan == h9st::CHAT_TEAM ? "TEAM" : "ALL", 16);
		cx += m.chipW + ui.S(10);
		if (ln.cmdr)
			m.cmdrW = ChipW("CMDR", 12), cx += m.cmdrW + ui.S(6);
		if (ln.dead)
			m.deadW = ChipW("DEAD", 12), cx += m.deadW + ui.S(6);
		if (ln.name[0])
		{
			char nm[NAME_LEN + 2];
			snprintf(nm, sizeof(nm), "%s:", ln.name);
			cx += ui.TextW(nm, F_BODY_BOLD, MSG_PX) + ui.S(8);
		}
		m.nameEnd = cx;
		m.msgX = cx;
		char msg[MSG_LEN + 16];
		if (ln.count > 1)
			snprintf(msg, sizeof(msg), "%s (x%d)", ln.msg, ln.count);
		else
			snprintf(msg, sizeof(msg), "%s", ln.msg);
		const float right = x + maxW;
		m.rows = WrapMsg(msg, right - m.msgX, right - m.indent, m.row);
		m.right = m.msgX + ui.TextW(m.row[0], F_BODY_MED, MSG_PX);
		for (int r = 1; r < m.rows; r++)
			m.right = fmaxf(m.right, m.indent + ui.TextW(m.row[r], F_BODY_MED, MSG_PX));
		return m;
	}

	void DrawLine(const Line& ln, float x, float cy, int a, const Measure& m)
	{
		char st[16];
		Stamp(ln.clock, st, sizeof(st));
		float cx = x;
		if (m.stampW > 0)
		{
			ui.Text(cx, cy, st, F_MONO, STAMP_PX, MUTED, a, AL_LEFT, 0, true, false);
			cx += m.stampW + ui.S(10);
		}
		const Rgb sc = SideCol(ln.side);
		cx += ChanChip(cx, cy, ln.chan, ln.chan == h9st::CHAT_TEAM ? sc : NEUTRAL, a) + ui.S(10);
		if (ln.cmdr)
			cx += Badge(cx, cy, "CMDR", ORANGE, 230, ON_ORANGE, a) + ui.S(6);
		if (ln.dead)
			cx += Badge(cx, cy, "DEAD", FAINT, 160, TEXT, a) + ui.S(6);
		if (ln.name[0])
		{
			char nm[NAME_LEN + 2];
			snprintf(nm, sizeof(nm), "%s:", ln.name);
			ui.Text(cx, cy, nm, F_BODY_BOLD, MSG_PX, sc, a, AL_LEFT, 0, true, false);
		}
		for (int r = 0; r < m.rows; r++)
			ui.Text(r == 0 ? m.msgX : m.indent, cy + r * m.step, m.row[r], F_BODY_MED, MSG_PX, TEXT, a, AL_LEFT, 0, true, false);
	}
};
} // namespace h9chat
