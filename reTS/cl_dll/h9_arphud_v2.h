// ---- H9 ARP HUD in the new look (cl_h9_arp_ui 1) -----------------------------------------------------------------------------------------
// h9_arphud.cpp's panels drawn with the command UI's pieces in place of the tsm_panel and tsm_banner art: the same lines in the same order, the
// same "^" and "X", the same limits of size. h9_arphud.cpp still says what is shown, where it stands and for how long; Fit* lays a panel out
// (its size, its rows and its two boxes) and Paint draws it. What a HUD says, ready to lay out (Seg, PlqModel), stands here for both looks.
//
// Pure, as h9_cmdui.h: tests\render_arphud_v2.cpp draws it over the CPU rasteriser and checks that everything stays inside its panel.
#pragma once

#include "h9_arpkit_v2.h"
#include "h9_arphud_layout.h"

namespace h9arphud
{
const int LINE_LEN = 192; // a line's room, with its end
const int MAX_ROWS = 48;  // rows of one panel
const int NEED_WARN = 75; // a need at or above this is in the warning colour, and has a mark on its bar
const int NEED_CRIT = 90; // a second mark: the need is critical

// The kinds of line (HUDK_* of the server's ApolloRP_HUD.inc)
enum
{
	KIND_EXTRA = 0,
	KIND_TITLE,
	KIND_WALLET,
	KIND_BANK,
	KIND_PAYDAY,
	KIND_SALARY,
	KIND_JOB,
	KIND_STATUS,
	KIND_COUNT,             // the kinds of the first HUD, each with a switch of its own
	KIND_NEED = KIND_COUNT, // a need, "<label>: <0 to 100>%": a row with a bar in any HUD but the notice; its switch is cl_h9_arphud_needs
	KIND_ICON,              // an item's picture: "icon:<item>" in the notice, drawn above it and not as a row; its switch is cl_h9_arphud_icon
	KIND_PLQ_HEAD,          // the plaque: its heading, and a line that is a field, the affiliation, the status (open, sealed), a restriction and a hint (cl_h9_arphud_plaque)
	KIND_PLQ_ROW,
	KIND_PLQ_TAG,
	KIND_PLQ_OPEN,
	KIND_PLQ_SEALED,
	KIND_PLQ_WARN,
	KIND_PLQ_HINT,
	KIND_WANTED_MSR,        // the bounty of a faction: the Republic, the Insurrection, a player-made one
	KIND_WANTED_INS,
	KIND_WANTED_FAC,
	KIND_MECH_HEAD,         // the mech the player pilots: its name, and a bar "<label>: <value> / <full>"
	KIND_MECH_BAR,
	KIND_OXY_HEAD,          // the space suit's air on a vacuum map: what he wears, and a bar "<label>: <value> / <full>"
	KIND_OXY_BAR,
	KIND_PLQ_SMALL          // the heading of a smaller plaque: a monster or another NPC of msscript's (its rows are the plaque's kinds)
};
// the numbers of the server's include\ApolloRP_HUD.inc (HUDK_*)
static_assert(KIND_NEED == 8 && KIND_ICON == 9 && KIND_PLQ_HEAD == 10 && KIND_PLQ_HINT == 16 && KIND_WANTED_MSR == 17 && KIND_WANTED_FAC == 19 &&
				  KIND_MECH_HEAD == 20 && KIND_MECH_BAR == 21 && KIND_OXY_HEAD == 22 && KIND_OXY_BAR == 23 && KIND_PLQ_SMALL == 24,
	"the line kinds are the server's numbers");

// ---- what a HUD says, ready to lay out ----------------------------------------------------------------------------
enum
{
	SEG_TEXT = 0,
	SEG_TITLE,
	SEG_GAP,
	SEG_NEED,   // a need: text is its label and value its bar
	SEG_ALERT,  // a warning row
	SEG_WANTED, // a wanted row: text is the faction, a line break and the bounty; value is WantedValue's
	SEG_BAR     // a mech's bar: text is the label, a line break and the numbers ("640 / 800"); value its 0 to 100
};
struct Seg
{
	int style;
	int value;
	char text[LINE_LEN];
};
const int MAX_SEGS = 96;

const int WANTED_STARS = 5;
// A wanted row's value: the stars, whether the faction attacks on sight, and which colour it has
inline int WantedValue(int stars, bool sight, int colour) { return stars | (sight ? 16 : 0) | (colour << 8); }

const int PLAQUE_MAX_FIELDS = 8;
const int PLAQUE_MAX_HINTS = 2;
const int PLAQUE_LABEL_LEN = 24;
// One field of a plaque: a label and a value (both upper case), and the kind that says how it is drawn.
struct PlqField
{
	int kind; // KIND_PLQ_ROW, _TAG, _OPEN, _SEALED or _WARN
	char label[PLAQUE_LABEL_LEN];
	char value[LINE_LEN];
};
struct PlqModel
{
	char head[LINE_LEN];
	int count;
	PlqField fields[PLAQUE_MAX_FIELDS];
	int hints;
	char hint[PLAQUE_MAX_HINTS][LINE_LEN];
	bool small; // its heading is KIND_PLQ_SMALL
};

} // namespace h9arphud

// ---- the new look: a panel laid out ----------------------------------------------------------------------------------
namespace h9arphud2
{
using namespace cmdui;
using namespace h9arphud;

struct Box4
{
	int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};
enum
{
	L_PANEL = 0,
	L_NOTICE,
	L_PLAQUE
};
struct LRow
{
	int style;       // SEG_*
	int value;
	int kind;        // a plaque's field: KIND_PLQ_*; KIND_PLQ_HEAD its heading, KIND_PLQ_HINT a hint
	bool cont;       // a later row of a long text
	bool first;      // of a plaque's field: its label stands here
	float y, h;      // from the panel's top
	float boxH;      // a badge: the height of it, from its first row
	char label[PLAQUE_LABEL_LEN];
	char text[LINE_LEN];
};
struct Look
{
	int kind = L_PANEL;
	int w = 8, h = 8;
	float k = 1;          // the size of everything in it (the weapon select's smaller panel, rows that did not fit)
	int heads = 0;        // rows of the title
	float headH = 0;      // the head's height
	bool rolled = false, boxes = false, chat = false, red = false;
	Box4 roll, close;     // the "^" and the "X", in the panel's own pixels
	float labelW = 0, numW = 0; // the bars' columns; a plaque's labels
	int n = 0;
	LRow row[MAX_ROWS];
};

struct HudKit : arpkit::ArpKit
{
	float k = 1;
	explicit HudKit(Ui& u) : ArpKit(u) {}
	float Z(float v) const { return ui.S(v * k); }
	int W(const char* s, int face, float px, float track = 0) { return ui.TextW(s, face, px * k, track); }

	// the display face has no guillemets: the text face draws them, a space each side
	float TitleW(const char* s, float px) { return Title(0, 0, s, px, TEXT, 0); }
	float Title(float x, float y, const char* s, float px, Rgb c, int a)
	{
		char part[LINE_LEN];
		bool any = false;
		while (*s)
		{
			while (*s == ' ' && !any)
				s++;
			const bool mark = (unsigned char)*s == 0xAB || (unsigned char)*s == 0xBB;
			int n = 0;
			if (mark)
				part[n++] = *s++;
			else
				while (*s && (unsigned char)*s != 0xAB && (unsigned char)*s != 0xBB && n < LINE_LEN - 1)
				{
					part[n++] = *s >= 'a' && *s <= 'z' ? (char)(*s - 'a' + 'A') : *s;
					s++;
				}
			part[n] = 0;
			if (*s || mark)
				while (n > 0 && part[n - 1] == ' ')
					part[--n] = 0;
			char* p = part;
			while (*p == ' ')
				p++;
			if (!*p)
				continue;
			if (any)
				x += Z(7);
			const int face = mark ? F_BODY_BOLD : F_DISPLAY;
			const float q = mark ? px * 1.4f : px, track = mark ? 0.0f : 1.4f;
			if (a > 0)
				ui.Text(x, y - (mark ? ui.S(1) : 0), p, face, q * k, c, a, AL_LEFT, track, true, true);
			x += W(p, face, q, track);
			any = true;
		}
		return x;
	}

	static Rgb Lerp(Rgb a, Rgb b, int num, int den) { return Mix(a, b, (float)num / den); }
	// a need's bar: green when it is met, yellow half way to the warning level, red from the warning level up
	static Rgb NeedCol(int v)
	{
		const int v2 = (v < 0 ? 0 : (v > NEED_WARN ? NEED_WARN : v)) * 2;
		return v2 <= NEED_WARN ? Lerp(GOOD, WARN, v2, NEED_WARN) : Lerp(WARN, BAD, v2 - NEED_WARN, NEED_WARN);
	}
	static Rgb BarCol(int v) { return v > 50 ? GOOD : (v < 25 ? BAD : WARN); }

	void StarAt(float x, float y, float size, Rgb c, bool on)
	{
		static const float kX[10] = {0.5f, 0.6235f, 0.9755f, 0.6997f, 0.7939f, 0.5f, 0.2061f, 0.3003f, 0.0245f, 0.3765f};
		static const float kY[10] = {0.0f, 0.3301f, 0.3455f, 0.5649f, 0.9045f, 0.71f, 0.9045f, 0.5649f, 0.3455f, 0.3301f};
		Pt p[10];
		for (int i = 0; i < 10; i++)
			p[i] = {x + kX[i] * size, y + kY[i] * size};
		if (on)
			ui.Poly(p, 10, c, 255);
		else
			ui.Outline(p, 10, fmaxf(1, ui.S(1.3f)), FAINT, 255);
	}
};

// "Bank: $8600" cut at its ": "; false for a text without a label (or one longer than a label may be)
inline bool CutLabel(const char* text, char* label, const char*& value)
{
	const char* colon = strstr(text, ": ");
	if (!colon || colon - text > 24 || !colon[2])
		return false;
	memcpy(label, text, colon - text + 1);
	label[colon - text + 1] = 0;
	value = colon + 2;
	return true;
}
inline float RowTextW(HudKit& kit, const char* text, bool cont, bool chat)
{
	char label[32];
	const char* value;
	if (!cont && CutLabel(text, label, value))
		return kit.W(label, F_BODY, 20) + kit.Z(7) + kit.W(value, chat ? F_BODY : F_BODY_BOLD, 20);
	return (float)kit.W(text, F_BODY, 20);
}

inline LRow* AddRow(Look& l, int style, const char* text, float h, int value = 0, bool cont = false)
{
	if (l.n >= MAX_ROWS)
		return nullptr;
	LRow& r = l.row[l.n++];
	r.style = style, r.value = value, r.kind = 0, r.cont = cont, r.first = true, r.y = 0, r.h = h, r.boxH = 0;
	r.label[0] = 0;
	snprintf(r.text, sizeof(r.text), "%s", text);
	return &r;
}

// a text as rows no wider than availW, at most maxRows
template <class Wide>
inline int WrapRows(const char* text, float availW, int maxRows, Wide wide, char (*out)[h9hud::OOC_ROW_LEN])
{
	return h9hud::OocWrap(text, (int)availW, maxRows, [&](const char* s) { return (int)(wide(s) + 0.99f); }, out);
}

const float HEAD = 40, HEAD_ROW = 20, ROW = 27, BAR_ROW = 30, WANTED_ROW = 58, GAP_ROW = 12, PAD_X = 14, PAD_Y = 8;

inline void PlaceBoxes(Look& l, HudKit& kit)
{
	const int side = (int)(kit.Z(22) + 0.5f), y = (int)(kit.Z(9) + 0.5f), x1 = l.w - (int)(kit.Z(10) + 0.5f);
	l.close = {x1 - side, y, x1, y + side};
	const int x0 = l.close.x0 - (int)(kit.Z(4) + 0.5f) - side;
	l.roll = {x0, y, x0 + side, y + side};
}

// The rows' places under each other; the panel's height with them
inline float Stack(Look& l, HudKit& kit)
{
	float y = l.headH + kit.Z(PAD_Y);
	for (int i = l.heads; i < l.n; i++)
	{
		l.row[i].y = y;
		y += l.row[i].h;
	}
	return l.n > l.heads ? y + kit.Z(PAD_Y) : l.headH;
}

// A HUD (all but the notice). maxW, maxH: what it may take of the screen; minW: the widest it has been. False when nothing is left to show.
inline bool FitPanel(Ui& ui, const Seg* segs, int count, float maxW, float maxH, int minW, bool shrunk, bool rolled, bool boxes, Look& l)
{
	HudKit kit(ui);
	static const float steps[] = {1, 0.9f, 0.8f, 0.7f, 0.62f};
	static char rows[8][h9hud::OOC_ROW_LEN];
	for (int s = 0; s < 5; s++)
	{
		l = Look();
		l.k = kit.k = (shrunk ? 0.75f : 1.0f) * steps[s];
		if (s && l.k * ui.Scale() * 20 < 10)
			l.k = kit.k = 10 / (ui.Scale() * 20);
		l.boxes = boxes, l.rolled = rolled;
		const float avail = maxW - 2 * kit.Z(PAD_X), boxW = boxes ? kit.Z(64) : 0;
		// the title: the first rows that are one (none when its switch is off: the first row then has the "^" and the "X" at its right)
		int i = 0;
		while (i < count && segs[i].style == SEG_GAP)
			i++;
		for (; i < count && l.heads < 4 && segs[i].style == SEG_TITLE; i++)
		{
			const int n = WrapRows(segs[i].text, avail - boxW, 4 - l.heads, [&](const char* t) { return kit.TitleW(t, 14); }, rows);
			for (int k = 0; k < n; k++, l.heads++)
				AddRow(l, SEG_TITLE, rows[k], 0, segs[i].value);
			l.red = l.red || segs[i].value != 0;
		}
		l.headH = l.heads ? kit.Z(HEAD + (l.heads - 1) * HEAD_ROW) : 0;
		for (; i < count; i++)
		{
			const Seg& g = segs[i];
			if (g.style == SEG_GAP)
			{
				if (l.n > l.heads) // the head has its own line under it
					AddRow(l, SEG_GAP, "", kit.Z(GAP_ROW));
				continue;
			}
			if (g.style == SEG_NEED || g.style == SEG_BAR || g.style == SEG_WANTED)
			{
				char left[LINE_LEN];
				snprintf(left, sizeof(left), "%s", g.text);
				char* nl = strchr(left, '\n');
				if (nl)
					*nl = 0;
				const char* num = nl ? nl + 1 : "";
				if (g.style != SEG_WANTED)
				{
					l.labelW = fmaxf(l.labelW, (float)kit.W(left, F_BODY, 20));
					l.numW = fmaxf(l.numW, (float)kit.W(g.style == SEG_NEED ? "100%" : num, F_MONO, 18));
				}
				AddRow(l, g.style, g.text, kit.Z(g.style == SEG_WANTED ? WANTED_ROW : BAR_ROW), g.value);
				continue;
			}
			const int style = g.style == SEG_TITLE ? SEG_TITLE : g.style;
			const int n = WrapRows(g.text, avail, 8,
				[&](const char* t) { return style == SEG_ALERT ? (float)kit.W(t, F_BODY_BOLD, 20) : (style == SEG_TITLE ? kit.TitleW(t, 13) : RowTextW(kit, t, false, false)); }, rows);
			for (int k = 0; k < n; k++)
				AddRow(l, style, rows[k], kit.Z(ROW), g.value, k > 0);
		}
		while (l.n > l.heads && l.row[l.n - 1].style == SEG_GAP)
			l.n--;
		if (Stack(l, kit) <= maxH)
			break;
	}
	while (l.n > l.heads + 1 && Stack(l, kit) > maxH)
		l.n--;
	while (l.n > l.heads && l.row[l.n - 1].style == SEG_GAP)
		l.n--;
	if (l.n <= 0)
		return false;

	l.labelW = fminf(l.labelW, (maxW - 2 * kit.Z(PAD_X)) * 0.4f);
	float w = kit.Z(320) - 2 * kit.Z(PAD_X);
	for (int i = 0; i < l.n; i++)
	{
		const LRow& r = l.row[i];
		const float box = i == 0 && l.boxes ? kit.Z(64) : 0;
		if (i < l.heads)
			w = fmaxf(w, kit.TitleW(r.text, 14) + box);
		else if (r.style == SEG_NEED || r.style == SEG_BAR)
			w = fmaxf(w, l.labelW + l.numW + kit.Z(24 + 60) + box);
		else if (r.style == SEG_WANTED)
		{
			char left[LINE_LEN];
			snprintf(left, sizeof(left), "%s", r.text);
			char* nl = strchr(left, '\n');
			if (nl)
				*nl = 0;
			w = fmaxf(w, kit.Z(14) + fmaxf((float)kit.W(left, F_BODY_BOLD, 20), kit.Z(WANTED_STARS * 23 + 14) + kit.W(nl ? nl + 1 : "", F_MONO, 19)) + box);
		}
		else if (r.style != SEG_GAP)
			w = fmaxf(w, r.style == SEG_ALERT ? (float)kit.W(r.text, F_BODY_BOLD, 20) : (r.style == SEG_TITLE ? kit.TitleW(r.text, 13) : RowTextW(kit, r.text, r.cont, false)) + box);
	}
	w += 2 * kit.Z(PAD_X);
	// in steps of 8, and no narrower than it has been: a number that changes does not make the panel breathe
	l.w = ((int)ceilf(w) + 7) / 8 * 8;
	if (l.w < minW)
		l.w = minW;
	if (l.w > (int)maxW)
		l.w = (int)maxW;
	const float all = Stack(l, kit);
	l.h = (int)((!l.rolled ? all : (l.heads ? l.headH : l.row[0].h + 2 * kit.Z(PAD_Y))) + 0.5f);
	PlaceBoxes(l, kit);
	return true;
}

// The out-of-character chat: a frame of a fixed size (h9_arphud_layout.h), w wide, `lines` rows under its title, a message in msgLines of them at most
inline bool FitChat(Ui& ui, const Seg* segs, int count, int w, float maxH, int lines, int msgLines, bool shrunk, bool rolled, bool boxes, Look& l)
{
	HudKit kit(ui);
	l = Look();
	l.k = kit.k = shrunk ? 0.75f : 1.0f;
	l.boxes = boxes, l.rolled = rolled, l.chat = true;
	l.w = w;
	const float avail = l.w - 2 * kit.Z(PAD_X);
	const bool titled = count > 0 && segs[0].style == SEG_TITLE;
	static char one[h9hud::OOC_MSG_MAX][h9hud::OOC_ROW_LEN];
	const int t = WrapRows(titled ? segs[0].text : "OOC", avail - (boxes ? kit.Z(64) : 0), 1, [&](const char* s) { return kit.TitleW(s, 14); }, one);
	AddRow(l, SEG_TITLE, t > 0 ? one[0] : "OOC", 0);
	l.heads = 1;
	l.headH = kit.Z(HEAD);

	const char* msgs[h9hud::OOC_MAX_MSGS];
	int n = 0;
	for (int i = titled ? 1 : 0; i < count && n < h9hud::OOC_MAX_MSGS; i++)
		if (segs[i].style != SEG_GAP && segs[i].text[0])
			msgs[n++] = segs[i].text;
	const float row = kit.Z(ROW);
	while (lines > 1 && l.headH + 2 * kit.Z(PAD_Y) + lines * row > maxH)
		lines--;
	static char shown[h9hud::OOC_MAX_MSGS][h9hud::OOC_ROW_LEN];
	static char rows[h9hud::OOC_MAX_MSGS][h9hud::OOC_MSG_MAX][h9hud::OOC_ROW_LEN];
	int rowsOf[h9hud::OOC_MAX_MSGS];
	const int m = h9hud::OocCollapse(msgs, n, shown, h9hud::OOC_MAX_MSGS);
	msgLines = h9hud::ClampInt(msgLines, h9hud::OOC_MSG_MIN, h9hud::OOC_MSG_MAX);
	msgLines = msgLines < lines ? msgLines : lines;
	for (int i = 0; i < m; i++)
		rowsOf[i] = WrapRows(shown[i], avail, msgLines, [&](const char* s) { return RowTextW(kit, s, false, true); }, rows[i]);
	for (int i = h9hud::OocFirstShown(rowsOf, m, lines); i < m; i++)
		for (int r = 0; r < rowsOf[i]; r++)
			AddRow(l, SEG_TEXT, rows[i][r], row, 0, r > 0);
	Stack(l, kit);
	l.h = (int)((rolled ? l.headH : l.headH + 2 * kit.Z(PAD_Y) + lines * row) + 0.5f);
	PlaceBoxes(l, kit);
	return true;
}

// The short notice: its lines centred on a plate, in the words' own number of rows
inline bool FitNote(Ui& ui, const Seg* segs, int count, float maxW, float maxH, Look& l)
{
	HudKit kit(ui);
	static const float steps[] = {1, 0.9f, 0.8f, 0.7f};
	static char rows[8][h9hud::OOC_ROW_LEN];
	float widest = 0;
	for (int s = 0; s < 4; s++)
	{
		l = Look();
		l.kind = L_NOTICE;
		l.k = kit.k = steps[s];
		widest = 0;
		float y = kit.Z(9);
		for (int i = 0; i < count; i++)
		{
			if (segs[i].style == SEG_GAP)
			{
				if (l.n)
					y += kit.Z(12);
				continue;
			}
			const int n = WrapRows(segs[i].text, maxW - 2 * kit.Z(20), 8, [&](const char* t) { return (float)kit.W(t, F_BODY_BOLD, 23); }, rows);
			for (int k = 0; k < n; k++)
				if (LRow* r = AddRow(l, SEG_TEXT, rows[k], kit.Z(27)))
				{
					r->y = y;
					y += r->h;
					widest = fmaxf(widest, (float)kit.W(rows[k], F_BODY_BOLD, 23));
				}
		}
		l.h = (int)(y + kit.Z(9) + 0.5f);
		if (l.h <= maxH)
			break;
	}
	while (l.n > 1 && l.h > maxH)
	{
		l.n--;
		l.h = (int)(l.row[l.n - 1].y + l.row[l.n - 1].h + kit.Z(9) + 0.5f);
	}
	l.w = (int)fminf(maxW, ceilf(widest + 2 * kit.Z(20)));
	return l.n > 0;
}

inline bool IsBadge(int kind) { return kind == KIND_PLQ_TAG || kind == KIND_PLQ_OPEN || kind == KIND_PLQ_SEALED; }

// The plaque of what the player looks at: a plate w wide (a small one is given its smaller width), as tall as its rows
inline bool FitPlaque(Ui& ui, const PlqModel& m, int w, float maxH, Look& l)
{
	HudKit kit(ui);
	static const float steps[] = {1, 0.9f, 0.8f, 0.7f, 0.6f};
	static char rows[4][h9hud::OOC_ROW_LEN];
	for (int s = 0; s < 5; s++)
	{
		l = Look();
		l.kind = L_PLAQUE;
		l.k = kit.k = steps[s] * (m.small ? 0.86f : 1.0f);
		l.w = w;
		const float pad = kit.Z(20), avail = w - 2 * pad;
		float need = 0;
		for (int i = 0; i < m.count; i++)
			need = fmaxf(need, (float)kit.W(m.fields[i].label, F_BODY, 22, 1));
		l.labelW = fminf(need, avail * 0.46f);
		const float vx = need > 0 ? l.labelW + kit.Z(18) : 0;
		int n = WrapRows(m.head, avail, 3, [&](const char* t) { return kit.TitleW(t, 19); }, rows);
		for (int k = 0; k < n; k++)
			if (LRow* r = AddRow(l, SEG_TITLE, rows[k], kit.Z(27)))
				r->kind = KIND_PLQ_HEAD, r->y = kit.Z(10) + k * kit.Z(27);
		l.heads = l.n;
		l.headH = kit.Z(20) + l.n * kit.Z(27);
		float y = l.headH + kit.Z(10);
		for (int i = 0; i < m.count; i++)
		{
			const PlqField& f = m.fields[i];
			const bool badge = IsBadge(f.kind);
			n = WrapRows(f.value, fmaxf(20, avail - vx - (badge ? kit.Z(22) : 0)), 3, [&](const char* t) { return (float)kit.W(t, F_BODY_BOLD, 22); }, rows);
			if (n == 0)
				rows[0][0] = 0, n = 1;
			const float line = kit.Z(25), box = n * line + kit.Z(badge ? 9.0f : 7.0f);
			for (int k = 0; k < n; k++)
			{
				LRow* r = AddRow(l, SEG_TEXT, rows[k], line);
				if (!r)
					break;
				r->kind = f.kind, r->first = k == 0;
				r->y = y + (box - n * line) / 2 + k * line;
				r->boxH = box;
				snprintf(r->label, sizeof(r->label), "%s", k == 0 ? f.label : "");
				r->value = n - k;
			}
			y += box + (badge ? kit.Z(8) : 0);
		}
		if (m.hints)
			y += kit.Z(13);
		for (int i = 0; i < m.hints; i++)
		{
			n = WrapRows(m.hint[i], avail, 2, [&](const char* t) { return (float)kit.W(t, F_BODY, 20); }, rows);
			for (int k = 0; k < n; k++)
				if (LRow* r = AddRow(l, SEG_TEXT, rows[k], kit.Z(26)))
				{
					r->kind = KIND_PLQ_HINT, r->first = i == 0 && k == 0;
					r->y = y;
					y += r->h;
				}
		}
		l.h = (int)(y + kit.Z(10) + 0.5f);
		if (l.h <= maxH && need <= avail * 0.46f)
			break;
	}
	while (l.n > l.heads + 1 && l.h > maxH)
	{
		l.n--;
		l.h = (int)(l.row[l.n - 1].y + l.row[l.n - 1].h + kit.Z(12) + 0.5f);
	}
	return l.n > 0;
}

// ---- drawing ----------------------------------------------------------------------------------------------------------------------
struct HudPainter
{
	Ui& ui;
	HudKit kit;
	explicit HudPainter(Ui& u) : ui(u), kit(u) {}

	bool live = true; // the title row's boxes can be clicked: a cursor is up

	void Paint(const Look& l, int px, int py, bool rollHot, bool closeHot)
	{
		kit.k = l.k;
		if (l.kind == L_NOTICE)
			Note(l, (float)px, (float)py);
		else if (l.kind == L_PLAQUE)
			Plaque(l, (float)px, (float)py);
		else
			Panel(l, (float)px, (float)py, rollHot, closeHot);
	}

	void Note(const Look& l, float x, float y)
	{
		const Rgb c = {223, 213, 245};
		kit.Slab(x, y, (float)l.w, (float)l.h, 8, BG, 222, &EDGE, 230);
		ui.Rect(x + ui.S(8), y, l.w - ui.S(8), fmaxf(2, ui.S(2)), c, 230);
		for (int i = 0; i < l.n; i++)
			ui.Text(x + l.w / 2.0f, y + l.row[i].y + l.row[i].h / 2, l.row[i].text, F_BODY_BOLD, 23 * l.k, c, 255, AL_CENTRE, 0, true, true);
	}

	// a bar row: "Hunger  [#######-----]  42%", "Health  [#######-----]  640 / 800"
	void Bar(const LRow& r, const Look& l, float x0, float x1, float mid)
	{
		char left[LINE_LEN], fit[LINE_LEN], num[24];
		snprintf(left, sizeof(left), "%s", r.text);
		char* nl = strchr(left, '\n');
		if (nl)
			*nl = 0;
		const bool need = r.style == SEG_NEED;
		if (need)
			snprintf(num, sizeof(num), "%d%%", r.value);
		else
			snprintf(num, sizeof(num), "%.20s", nl ? nl + 1 : "");
		const bool bad = need ? r.value >= NEED_WARN : r.value < 25;
		ui.Fit(fit, sizeof(fit), left, F_BODY, 20 * l.k, l.labelW + 1);
		ui.Text(x0, mid, fit, F_BODY, 20 * l.k, MUTED, 255, AL_LEFT, 0, true, true);
		const float bx = x0 + l.labelW + kit.Z(12), bw = x1 - l.numW - kit.Z(12) - bx, bh = kit.Z(12);
		kit.SegBar(bx, floorf(mid - bh / 2), bw, bh, r.value / 100.0f, need ? HudKit::NeedCol(r.value) : HudKit::BarCol(r.value));
		if (need)
			for (int m : {NEED_WARN, NEED_CRIT})
				ui.Rect(floorf(bx + bw * m / 100), floorf(mid - kit.Z(9)), fmaxf(1, ui.S(2)), kit.Z(18), TEXT, 200);
		ui.Text(x1, mid, num, F_MONO, 18 * l.k, bad ? BAD : TEXT, 255, AL_RIGHT, 0, true, true);
	}

	void Wanted(const LRow& r, const Look& l, float x0, float x1, float y)
	{
		static const Rgb cols[3] = {{90, 150, 235}, {226, 92, 72}, {96, 200, 120}}; // the scoreboard's: the Republic, the Insurrection, a player-made faction
		char left[LINE_LEN], fit[LINE_LEN];
		snprintf(left, sizeof(left), "%s", r.text);
		char* nl = strchr(left, '\n');
		if (nl)
			*nl = 0;
		const int c = (r.value >> 8) < 0 ? 0 : ((r.value >> 8) > 2 ? 2 : r.value >> 8);
		ui.Rect(x0, y + kit.Z(5), fmaxf(2, kit.Z(4)), r.h - kit.Z(10), cols[c], 255);
		const float x = x0 + kit.Z(14);
		ui.Fit(fit, sizeof(fit), left, F_BODY_BOLD, 20 * l.k, x1 - x);
		ui.Text(x, y + kit.Z(16), fit, F_BODY_BOLD, 20 * l.k, TEXT, 255, AL_LEFT, 0, true, true);
		for (int i = 0; i < WANTED_STARS; i++)
			kit.StarAt(x + kit.Z(i * 23.0f), y + kit.Z(30), kit.Z(20), (r.value & 16) ? BAD : PURPLE, i < (r.value & 15));
		ui.Text(x1, y + kit.Z(42), nl ? nl + 1 : "", F_MONO, 19 * l.k, MUTED, 255, AL_RIGHT, 0, true, true);
	}

	void Panel(const Look& l, float x, float y, bool rollHot, bool closeHot)
	{
		const float w = (float)l.w, cut = 10 * l.k, x0 = x + kit.Z(PAD_X), xr = x + w - kit.Z(PAD_X);
		const Rgb strip = l.red ? BAD : ORANGE;
		kit.Slab(x, y, w, (float)l.h, cut, BG, 212, &EDGE, 230);
		ui.Rect(x + ui.S(cut), y, w - ui.S(cut), fmaxf(2, ui.S(2)), strip, 230);
		for (int i = 0; i < l.heads; i++)
			kit.Title(x0, y + kit.Z(21 + i * HEAD_ROW), l.row[i].text, 14, l.red ? BAD : TEXT, 255);
		if (l.boxes)
		{
			const float was = ui.Faded();
			if (!live)
				ui.Fade(was * 0.35f); // no cursor is up: they cannot be clicked now
			kit.TitleBtn(x + l.roll.x0, y + l.roll.y0, (float)(l.roll.x1 - l.roll.x0), (float)(l.roll.y1 - l.roll.y0), l.rolled ? HudKit::TB_UNROLL : HudKit::TB_ROLL, rollHot);
			kit.TitleBtn(x + l.close.x0, y + l.close.y0, (float)(l.close.x1 - l.close.x0), (float)(l.close.y1 - l.close.y0), HudKit::TB_CLOSE, closeHot);
			ui.Fade(was);
		}
		if (l.rolled && l.heads)
			return;
		if (l.heads)
			ui.Rect(x + 1, floorf(y + l.headH - 1), w - 2, 1, LINE, 255);
		for (int i = l.heads; i < (l.rolled ? 1 : l.n); i++)
		{
			const LRow& r = l.row[i];
			const float ry = y + r.y, mid = ry + r.h / 2, x1 = i == 0 && l.boxes ? xr - kit.Z(64) : xr;
			if (r.style == SEG_GAP)
				continue;
			if (r.style == SEG_NEED || r.style == SEG_BAR)
				Bar(r, l, x0, x1, mid);
			else if (r.style == SEG_WANTED)
				Wanted(r, l, x0, x1, ry);
			else if (r.style == SEG_ALERT)
				ui.Text(x0, mid, r.text, F_BODY_BOLD, 20 * l.k, BAD, 255, AL_LEFT, 0, true, true);
			else if (r.style == SEG_TITLE)
				kit.Title(x0, mid, r.text, 13, r.value ? BAD : TEXT, 255);
			else
			{
				char label[32];
				const char* value;
				if (!r.cont && CutLabel(r.text, label, value))
				{
					ui.Text(x0, mid, label, F_BODY, 20 * l.k, MUTED, 255, AL_LEFT, 0, true, true);
					ui.Text(x0 + kit.W(label, F_BODY, 20) + kit.Z(7), mid, value, l.chat ? F_BODY : F_BODY_BOLD, 20 * l.k, TEXT, 255, AL_LEFT, 0, true, true);
				}
				else
					ui.Text(x0, mid, r.text, F_BODY, 20 * l.k, TEXT, 255, AL_LEFT, 0, true, true);
			}
		}
	}

	void Plaque(const Look& l, float x, float y)
	{
		const float w = (float)l.w, cut = 14 * l.k, pad = kit.Z(20), x0 = x + pad, x1 = x + w - pad, vx = x0 + (l.labelW > 0 ? l.labelW + kit.Z(18) : 0);
		kit.Slab(x, y, w, (float)l.h, cut, BG, 226, &EDGE, 235);
		ui.Grad(x + ui.S(cut), y + 1, w - ui.S(cut) - 1, l.headH - 1, RAISED, 170, BG, 0);
		ui.Rect(x + ui.S(cut), y, w - ui.S(cut), fmaxf(2, ui.S(2)), ORANGE, 235);
		ui.Rect(x + 1, floorf(y + l.headH), w - 2, 1, LINE, 255);
		ui.Rect(x0, floorf(y + l.headH), kit.Z(28), 1, ORANGE, 220);
		for (int i = 0; i < l.n; i++)
		{
			const LRow& r = l.row[i];
			const float mid = y + r.y + r.h / 2;
			if (r.kind == KIND_PLQ_HEAD)
			{
				kit.Title(x0, mid, r.text, 19, TEXT, 255);
				continue;
			}
			if (r.kind == KIND_PLQ_HINT)
			{
				if (r.first)
					ui.Rect(x0, floorf(y + r.y - kit.Z(7)), x1 - x0, 1, LINE, 255);
				ui.Text(x0, mid, r.text, F_BODY, 20 * l.k, MUTED, 255, AL_LEFT, 0, true, true);
				continue;
			}
			Rgb c = TEXT;
			if (r.kind == KIND_PLQ_TAG)
				c = 0 == strcmp(r.text, "CIVILIAN") || 0 == strcmp(r.text, "PROLETARIAN") ? NEUTRAL : PURPLE;
			else if (r.kind == KIND_PLQ_OPEN)
				c = GOOD;
			else if (r.kind == KIND_PLQ_SEALED)
				c = WARN;
			else if (r.kind == KIND_PLQ_WARN)
				c = BAD;
			if (r.first && r.label[0])
			{
				char fit[PLAQUE_LABEL_LEN + 4];
				ui.Fit(fit, sizeof(fit), r.label, F_BODY, 22 * l.k, l.labelW + 1, 1);
				ui.Text(x0, mid, fit, F_BODY, 22 * l.k, r.kind == KIND_PLQ_WARN ? BAD : MUTED, 255, AL_LEFT, 1, true, true);
			}
			const bool badge = IsBadge(r.kind);
			if (badge && r.first)
			{
				float bw = 0;
				for (int j = i; j < i + r.value && j < l.n; j++)
					bw = fmaxf(bw, (float)kit.W(l.row[j].text, F_BODY_BOLD, 22));
				Pt p[8];
				const float by = y + r.y - (r.boxH - r.value * r.h) / 2;
				const int n = kit.Shape(p, vx, by, fminf(bw + kit.Z(22), x1 - vx), r.boxH, 6, 6);
				ui.Poly(p, n, c, 40);
				ui.Outline(p, n, ui.Hair(), c, 210);
			}
			ui.Text(vx + (badge ? kit.Z(11) : 0), mid, r.text, F_BODY_BOLD, 22 * l.k, c, 255, AL_LEFT, 0, true, true);
		}
	}
};
} // namespace h9arphud2
// ---- end H9 ARP HUD in the new look ------------------------------------------------------------------------------------------------------
