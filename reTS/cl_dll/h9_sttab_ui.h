// ---- H9 Strategy tablet: layout, what a click does, how it is drawn ------------------------------------------------------------------------
// The geometry of the window (a header with the side and the status chips, a strip of tabs, the rows of the tab on show at the left and the
// detail of the row under the mouse at the right, a line for the server's answer and the keys), the rules of the mouse and the keys, and every box
// and word of it over the ARP context menu's canvas (arpctx::CtxCanvas): the engine part gives it FillRGBA and the HUD font (h9_sttab.cpp), a test
// a list of what was drawn (tests\render_sttab.cpp writes the previews). The look is the ARP windows' (the dark panel, the lit rail, the purple band
// the player's theme colour moves) so Strategy and roleplay read as one game. Pure: no engine in it.
//
// Rules a player meets (docs\STRATEGY.txt 15.8): the obvious action is the first row; every action is a tab and a row away (two clicks, or the
// number key alone in the tab on show); a costly or destructive row (F_CONFIRM) asks for a second click and says so; a greyed row says why when it
// is clicked; Tab or the arrows step the tabs, ESC, the menu key or a click outside close it.
#pragma once

#include "h9_sttab_model.h"
#include "h9_arpctx_ui.h"
#include "h9_stfx_calc.h" // the map's mark menu (a click on the map tab's map: docs\STRATEGY.txt 15.6)

namespace sttab
{
using arpctx::CtxCanvas;
using arpctx::IRect;
using arpctx::Col;
using arpctx::MaxInt;
using arpctx::MinInt;
using arpctx::Upper;

static const char kHint[] = "Click or press 1-9   TAB next page   ESC closes";
static const char kMapHintCmdr[] = "Click the map: mark it, strike it or ping it for your side";
static const char kMapHint[] = "Click the map: ping that spot for your side";

inline int (*g_textW)(const char*) = nullptr;
inline int TextW(const char* s)
{
	return g_textW ? g_textW(s) : (int)strlen(s) * 8;
}

struct Metrics
{
	int ch, pad, gap, rowH, badge, headH, chipH, tabH, lineH;
};

inline Metrics MetricsFor(int sh, int charH, float userScale)
{
	const float f = userScale < 0.5f ? 0.5f : (userScale > 2.0f ? 2.0f : userScale);
	const bool big = sh >= 700;
	Metrics m;
	m.ch = charH >= 8 ? charH : 12;
	m.pad = (int)((big ? 12 : 8) * f + 0.5f);
	m.gap = (int)((big ? 10 : 6) * f + 0.5f);
	m.rowH = m.ch + (int)((big ? 12 : 7) * f + 0.5f);
	m.badge = m.ch + 4;
	m.headH = m.ch + (int)((big ? 14 : 8) * f + 0.5f);
	m.chipH = m.ch + (int)((big ? 10 : 6) * f + 0.5f);
	m.tabH = m.ch + (int)((big ? 14 : 8) * f + 0.5f);
	m.lineH = m.ch + (int)((big ? 10 : 6) * f + 0.5f);
	return m;
}

const int BODY_ROWS = 9; // the body is at least this many rows high, so the window does not jump between tabs
const float OPEN_SECONDS = 0.28f; // the scan line that sweeps the window as it opens

// A tab's icon: 7 x 7 cells, '#' lit, keyed by the tab's name (the server's names; a name it does not know has none).
struct TabIcon
{
	const char* name;
	const char* rows[7];
};
static const TabIcon kTabIcons[] = {
	{"map", {"#######", "#..#..#", "#..#..#", "#######", "#..#..#", "#..#..#", "#######"}},
	{"loadout", {".......", "......#", "######.", "#######", ".#.#...", ".#.....", "......."}},
	{"spawn", {"..###..", "..###..", "#######", ".#####.", "..###..", "...#...", "#######"}},
	{"team", {".#...#.", "###.###", ".#...#.", ".......", "###.###", "###.###", "###.###"}},
	{"build", {"#####..", "#####..", "..#....", "..#....", "..#....", "..#....", "..#...."}},
	{"vehicles", {".......", "..###..", "..#####", ".#####.", "#######", "#.#.#.#", ".#####."}},
	{"research", {"..###..", "...#...", "...#...", "..###..", ".#####.", "#######", "#######"}},
	{"units", {"#.....#", ".#...#.", "..#.#..", "...#...", "#.....#", ".#...#.", "..#.#.."}},
	{"raze", {"#.....#", ".#...#.", "..#.#..", "...#...", "..#.#..", ".#...#.", "#.....#"}},
};
inline const TabIcon* IconOf(const char* name)
{
	for (const TabIcon& t : kTabIcons)
	{
		int i = 0;
		while (t.name[i] && name[i] && tolower((unsigned char)name[i]) == t.name[i])
			i++;
		if (!t.name[i] && !name[i])
			return &t;
	}
	return nullptr;
}
inline int IconCell(int ch)
{
	return ch >= 16 ? 2 : 1;
}

struct Layout
{
	Metrics m;
	int sw, sh;
	int nTabs, nRows, nChips;
	IRect panel, head, chipBar, tabBar, list, detail, line;
	bool map;   // the map tab: list is the map's box, the rows stand in the detail column
	IRect mapBox; // the map tab: the box the map is drawn in (inside list)
	IRect act;    // the detail side's button: it does the row picked; empty on the map tab
	IRect tab[TABS_MAX];
	IRect chip[CHIPS_MAX];
	IRect row[ROWS_MAX];

	Layout() : sw(0), sh(0), nTabs(0), nRows(0), nChips(0), map(false) { memset(&m, 0, sizeof(m)); }

	int RowAt(int x, int y) const
	{
		for (int i = 0; i < nRows; i++)
			if (row[i].Has(x, y))
				return i;
		return -1;
	}
	int TabAt(int x, int y) const
	{
		for (int i = 0; i < nTabs; i++)
			if (tab[i].Has(x, y))
				return i;
		return -1;
	}
};

inline Layout BuildLayout(const Model& md, int sw, int sh, int charH, float userScale, const IRect& safe)
{
	Layout L;
	L.sw = sw;
	L.sh = sh;
	L.m = MetricsFor(sh, charH, userScale);
	L.nTabs = md.numTabs;
	L.nRows = md.numRows;
	L.nChips = md.numChips;

	int gaps = 0;
	for (int i = 0; i < md.numRows; i++)
		if (md.rows[i].flags & F_GAP)
			gaps++;
	auto height = [&](const Metrics& k) {
		const int body = MaxInt(md.numRows, BODY_ROWS) * k.rowH + gaps * (k.rowH / 2) + k.pad;
		return k.headH + (md.numChips ? k.chipH + 2 : 0) + k.tabH + body + k.lineH;
	};
	IRect area = safe;
	if (height(L.m) > area.h)
	{
		L.m.rowH = MinInt(L.m.rowH, L.m.ch + 3);
		L.m.headH = MinInt(L.m.headH, L.m.ch + 4);
		L.m.chipH = MinInt(L.m.chipH, L.m.ch + 2);
		L.m.tabH = MinInt(L.m.tabH, L.m.ch + 4);
		L.m.lineH = MinInt(L.m.lineH, L.m.ch + 2);
		L.m.pad = MinInt(L.m.pad, 6);
	}
	if (height(L.m) > area.h)
		area = IRect(0, 2, sw, sh - 4);
	const Metrics& k = L.m;
	const int high = MinInt(height(k), area.h);

	// the width: about three fifths of the screen, never under what the tabs need, never wider than the screen
	const int iconW = 7 * IconCell(k.ch) + k.gap / 2;
	auto tabW = [&](int i) { return TextW(md.tabs[i].name) + 2 * k.pad + (IconOf(md.tabs[i].name) ? iconW : 0); };
	int tabsW = 0;
	for (int i = 0; i < md.numTabs; i++)
		tabsW += tabW(i) + 2;
	int wide = MaxInt(sw * 3 / 5, sh >= 700 ? 640 : 520);
	wide = MaxInt(wide, tabsW + 2 * k.pad + 4);
	wide = MinInt(wide, MinInt(sw - 8, sh >= 700 ? 980 : 760));

	const int x = (sw - wide) / 2;
	int y = area.y + (area.h - high) / 2;
	if (y < area.y)
		y = area.y;

	L.panel = IRect(x, y, wide, high);
	int cy = y;
	L.head = IRect(x, cy, wide, k.headH);
	cy += k.headH;
	if (md.numChips)
	{
		L.chipBar = IRect(x, cy, wide, k.chipH + 2);
		int cx = x + 3 + k.pad;
		for (int i = 0; i < md.numChips; i++)
		{
			const int w = TextW(md.chips[i].label) + k.gap / 2 + TextW(md.chips[i].value) + 2 * (k.pad / 2 + 2);
			L.chip[i] = IRect(cx, cy + 1, w, k.chipH);
			cx += w + k.gap / 2;
		}
		cy += k.chipH + 2;
	}

	// the tabs share the strip: each its name's width, the rest spread over them
	L.tabBar = IRect(x, cy, wide, k.tabH);
	{
		const int inner = wide - 3 - 2 * (k.pad / 2);
		int natural = 0;
		for (int i = 0; i < md.numTabs; i++)
			natural += tabW(i);
		const int extra = md.numTabs > 0 && natural < inner ? (inner - natural) / md.numTabs : 0;
		int tx = x + 3 + k.pad / 2;
		for (int i = 0; i < md.numTabs; i++)
		{
			const int w = tabW(i) + extra;
			L.tab[i] = IRect(tx, cy, MinInt(w, x + wide - tx), k.tabH);
			tx += w;
		}
	}
	cy += k.tabH;

	const int bodyH = high - (cy - y) - k.lineH;
	L.map = md.MapTab();
	const int listW = L.map ? MinInt(wide * 3 / 5, bodyH + 2 * k.pad) : wide * 3 / 5;
	L.list = IRect(x, cy, listW, bodyH);
	if (L.map)
		L.mapBox = IRect(x + 3 + k.pad / 2, cy + k.pad / 2, listW - 3 - k.pad, bodyH - k.pad);
	L.detail = IRect(x + listW, cy, wide - listW, bodyH);
	if (!L.map)
		L.act = IRect(L.detail.x + k.pad / 2, L.detail.B() - k.pad / 2 - k.ch - 6, L.detail.w - k.pad, k.ch + 6);
	int ry = cy + k.pad / 2;
	for (int i = 0; i < md.numRows; i++)
	{
		if (md.rows[i].flags & F_GAP)
			ry += k.rowH / 2;
		L.row[i] = L.map ? IRect(x + listW, ry, wide - listW, k.rowH) : IRect(x, ry, listW, k.rowH);
		ry += k.rowH;
	}
	L.line = IRect(x, y + high - k.lineH, wide, k.lineH);
	return L;
}

// The words of a text in lines no wider than w: up to max lines, each copied to out[i]; returns how many.
template <typename M>
inline int Wrap(const char* text, int w, char out[][TIP_LEN], int max, M measure)
{
	int n = 0;
	const char* p = text;
	while (*p && n < max)
	{
		while (*p == ' ')
			p++;
		char line[TIP_LEN] = {0};
		int len = 0;
		const char* best = p;
		int bestLen = 0;
		const char* q = p;
		while (*q)
		{
			const char* end = q;
			while (*end && *end != ' ')
				end++;
			const int wl = (int)(end - q);
			if (len + (len ? 1 : 0) + wl >= TIP_LEN - 1)
				break;
			char tryl[TIP_LEN];
			memcpy(tryl, line, len);
			int tl = len;
			if (tl)
				tryl[tl++] = ' ';
			memcpy(tryl + tl, q, wl);
			tl += wl;
			tryl[tl] = 0;
			if (measure(tryl) > w)
				break; // a first word too wide is cut below
			memcpy(line, tryl, tl + 1);
			len = tl;
			best = end;
			bestLen = len;
			q = end;
			while (*q == ' ')
				q++;
		}
		if (bestLen == 0)
		{
			// one word wider than the box: cut it
			int c = 0;
			char one[2] = {0, 0};
			int acc = 0;
			while (p[c] && p[c] != ' ' && c < TIP_LEN - 1)
			{
				one[0] = p[c];
				acc += measure(one);
				if (acc > w && c > 0)
					break;
				line[c] = p[c];
				c++;
			}
			line[c] = 0;
			best = p + c;
		}
		snprintf(out[n++], TIP_LEN, "%s", line);
		p = best;
	}
	return n;
}

// What a tab's rows do, for a server that sends no verbs.
inline const char* TabVerb(const char* tab)
{
	static const char* const t[][2] = {{"vehicles", "Order"}, {"build", "Place"}, {"research", "Research"}, {"raze", "Raze"}};
	for (auto& p : t)
	{
		int i = 0;
		while (p[0][i] && tolower((unsigned char)tab[i]) == p[0][i])
			i++;
		if (!p[0][i] && !tab[i])
			return p[1];
	}
	return "";
}

// The words on the row's button: what it does, to what, and what it costs ("ORDER BUGGY  136"); for a greyed row why it cannot be done
// ("NOT ENOUGH CREDITS: 40 SHORT", else the row's own note). The price is the note's first word when it has the credits' sign.
inline void ButtonText(const Model& md, int row, float now, char* out, int len, char* cost, int costLen)
{
	out[0] = 0;
	cost[0] = 0;
	if (row < 0 || row >= md.numRows)
		return;
	const Row& r = md.rows[row];
	auto upper = [&]() {
		for (char* p = out; *p; p++)
			*p = (char)toupper((unsigned char)*p);
	};
	if (!r.On())
	{
		const char* s = strstr(r.note, " credits short");
		if (s && s[14] == 0)
			snprintf(out, len, "Not enough credits: %.*s short", (int)(s - r.note), r.note);
		else
			snprintf(out, len, "%s", r.note[0] ? r.note : "Not available now");
		upper();
		return;
	}
	if (md.IsArmed(row, now))
	{
		snprintf(out, len, "CLICK AGAIN TO CONFIRM");
		return;
	}
	const char* verb = r.verb[0] ? r.verb : (r.flags & (F_MORE | F_RED | F_CONFIRM)) || md.active < 0 || md.active >= md.numTabs ? "" : TabVerb(md.tabs[md.active].name);
	size_t v = 0;
	while (verb[v] && tolower((unsigned char)verb[v]) == tolower((unsigned char)r.label[v]))
		v++;
	const bool said = !verb[0] || !verb[v]; // the label starts with the verb already
	snprintf(out, len, "%s%s%s", said ? "" : verb, said ? "" : " ", r.label);
	upper();
	if ((unsigned char)r.note[0] == 0xA2)
	{
		int i = 0;
		while (i < costLen - 1 && r.note[i + 1] >= '0' && r.note[i + 1] <= '9')
			cost[i] = r.note[i + 1], i++;
		cost[i] = 0;
	}
}

enum KeyId
{
	IK_NONE = 0,
	IK_ESC,
	IK_DIGIT,
	IK_TAB_NEXT,
	IK_TAB_PREV,
	IK_UP,
	IK_DOWN,
	IK_ENTER,
	IK_WHEEL_UP,
	IK_WHEEL_DOWN
};

// the sound a choice makes; the engine part plays it (each action is heard and seen)
enum Sound
{
	SND_NONE = 0,
	SND_CLICK, // a row chosen
	SND_TAB,   // a tab opened
	SND_ARM,   // a row armed: a second click confirms
	SND_DENY,  // a greyed row: the reason is on the line
	SND_CLOSE
};

// The world's point under a pixel of the map tab's box (the engine's: the overview's transform, then the ground there): false when the
// pixel is not on the map. haveZ: the ground's height was found (else the server finds the floor).
typedef bool (*MapPick)(void* user, int bx, int by, int bw, int bh, int mx, int my, float& wx, float& wy, float& wz, bool& haveZ);

const float DOUBLE_SECONDS = 0.45f; // a second click on the row picked within this long does it

struct Ui
{
	int hover;    // the row under the mouse: lit, no more (the row picked is the model's sel); -1 for none
	int hoverTab; // the tab under the mouse
	bool hoverAct; // the mouse is on the detail side's button
	int clickRow;  // the row clicked last and when: a second click soon after does it
	float clickAt;
	char out[4][40];
	int nout;
	bool wantClose;
	Sound sound;
	float flashUntil; // the row just chosen is lit until then
	int flashRow;
	// the map tab's clicks (15.6): the engine part sets the hook and the Lance's state; a commander's click opens the mark menu, anyone
	// else's pings
	MapPick mapPick = nullptr;
	int (*mapPlace)(void* user, int x, int y, int w, int h, int mx, int my) = nullptr; // the supply place under the cursor on the map, 0 none
	void* mapUser = nullptr;
	h9fx::LanceState lance;
	h9fx::MarkMenu menu;
	bool mapHot;          // the mouse is over the map
	bool wantCamera;      // the menu's CAMERA HERE: the engine part moves the commander's camera to camX, camY
	float camX, camY;

	Ui() { Reset(); }

	void Reset()
	{
		hover = hoverTab = -1;
		hoverAct = false;
		clickRow = -1;
		clickAt = -10.0f;
		nout = 0;
		wantClose = false;
		sound = SND_NONE;
		flashUntil = 0.0f;
		flashRow = -1;
		memset(out, 0, sizeof(out));
		memset(&menu, 0, sizeof(menu));
		menu.hover = -1;
		mapHot = false;
		wantCamera = false;
		camX = camY = 0.0f;
	}

	void QueueText(const char* text)
	{
		if (nout >= 4 || !text || !text[0])
			return;
		snprintf(out[nout], sizeof(out[nout]), "%s", text);
		nout++;
	}

	// The menu's size for the window's metrics.
	static int MenuW(const Layout& L) { return MaxInt(TextW("ORBITAL LANCE") + TextW("0:00") + 4 * L.m.pad + 12, 140); }

	// A click on the map tab's map: the commander's mark menu there, anyone else's ping. True when it was on the map.
	bool MapClick(Model& md, const Layout& L, int mx, int my, float now)
	{
		if (!L.map || !L.mapBox.Has(mx, my) || !mapPick)
			return false;
		float wx = 0, wy = 0, wz = 0;
		bool haveZ = false;
		if (!mapPick(mapUser, L.mapBox.x, L.mapBox.y, L.mapBox.w, L.mapBox.h, mx, my, wx, wy, wz, haveZ))
			return false;
		if (md.Commander())
		{
			h9fx::MenuOpen(menu, mx, my, wx, wy, wz, haveZ, true, lance, now, md.TopDown(), L.panel.x, L.panel.y, L.panel.w, L.panel.h, MenuW(L),
				L.m.rowH);
			if (mapPlace)
				h9fx::MenuSupply(menu, mapPlace(mapUser, L.mapBox.x, L.mapBox.y, L.mapBox.w, L.mapBox.h, mx, my), L.panel.y, L.panel.h);
			sound = SND_TAB;
			return true;
		}
		char cmd[40];
		h9fx::MenuPing(wx, wy, wz, haveZ, cmd, sizeof(cmd));
		QueueText(cmd);
		sound = SND_CLICK;
		return true;
	}

	// A click while the mark menu is open: an item is chosen (a greyed one says why), anywhere else closes it. Always taken.
	void MenuClick(Model& md, int mx, int my, float now)
	{
		const int k = h9fx::MenuItemAt(menu, mx, my);
		if (k < 0)
		{
			if (!h9fx::MenuHas(menu, mx, my))
				menu.open = false;
			return;
		}
		const int item = menu.items[k];
		if (!menu.enabled[k])
		{
			char text[STATUS_LEN];
			snprintf(text, sizeof(text), "The Orbital Lance is not ready (%s).", menu.note[k]);
			md.SetStatus(text, 1, now);
			sound = SND_DENY;
			return;
		}
		if (item == h9fx::MM_CAMERA)
		{
			wantCamera = true;
			camX = menu.wx;
			camY = menu.wy;
		}
		else
		{
			char cmd[40];
			h9fx::MenuCommand(menu, item, cmd, sizeof(cmd));
			QueueText(cmd);
		}
		menu.open = false;
		sound = SND_CLICK;
	}

	void Queue(const char* fmt, int a, int b)
	{
		if (nout >= 4)
			return;
		snprintf(out[nout], sizeof(out[nout]), fmt, a, b);
		nout++;
	}

	void MouseMove(const Model& md, const Layout& L, int mx, int my)
	{
		if (!md.open)
		{
			hover = hoverTab = -1;
			hoverAct = false;
			return;
		}
		const int r = L.RowAt(mx, my);
		// with nothing picked yet the detail side previews the row last pointed at
		if (r >= 0 || md.sel >= 0 || !L.panel.Has(mx, my))
			hover = r;
		hoverAct = L.act.w > 0 && L.act.Has(mx, my);
		hoverTab = L.TabAt(mx, my);
		mapHot = L.map && L.mapBox.Has(mx, my);
		if (menu.open)
			menu.hover = h9fx::MenuItemAt(menu, mx, my);
		if (!L.map)
			menu.open = false;
	}

	void OpenTab(Model& md, int t)
	{
		if (t < 0 || t >= md.numTabs || t == md.active)
			return;
		if (!md.tabs[t].On())
		{
			sound = SND_DENY;
			return;
		}
		Queue("sttab tab %d %d", md.serial, t);
		md.armed = -1;
		md.Deselect();
		hover = -1;
		sound = SND_TAB;
	}

	// A row clicked: one that opens a page (or Back, Close, a row beside the map) is done at once; any other is picked, and done by a second
	// click soon after, its button, Enter or its number key once more.
	void Click(Model& md, int idx, float now)
	{
		if (idx < 0 || idx >= md.numRows || (md.rows[idx].flags & F_HEAD))
			return;
		if (md.OneClick(idx))
		{
			Choose(md, idx, now);
			return;
		}
		const bool twice = idx == md.sel && idx == clickRow && now >= clickAt && now - clickAt < DOUBLE_SECONDS;
		if (twice)
		{
			clickRow = -1;
			Choose(md, idx, now);
			return;
		}
		clickRow = idx;
		clickAt = now;
		Pick(md, idx);
	}
	void Pick(Model& md, int idx)
	{
		if (idx != md.sel)
			sound = SND_TAB;
		md.Select(idx);
	}
	// The row picked is done: the button and Enter.
	void Act(Model& md, float now)
	{
		if (md.sel >= 0 && md.sel < md.numRows)
			Choose(md, md.sel, now);
		else
		{
			md.SetStatus("Pick a row first.", 1, now);
			sound = SND_DENY;
		}
	}

	// The row is done, armed for a second click, or says why it cannot be.
	void Choose(Model& md, int idx, float now)
	{
		if (idx < 0 || idx >= md.numRows)
			return;
		const Row& r = md.rows[idx];
		if (r.flags & F_HEAD)
			return;
		if (!r.On())
		{
			char why[STATUS_LEN], cost[12];
			ButtonText(md, idx, now, why, sizeof(why), cost, sizeof(cost));
			for (int i = 1; why[i]; i++)
				why[i] = (char)tolower((unsigned char)why[i]);
			md.SetStatus(why[0] == 'N' && 0 == strncmp(why, "Not enough", 10) ? why : (r.note[0] ? r.note : "That is not available now."), 1, now);
			sound = SND_DENY;
			return;
		}
		if ((r.flags & F_CONFIRM) && !md.IsArmed(idx, now))
		{
			md.armed = idx;
			md.armedUntil = now + CONFIRM_SECONDS;
			char text[STATUS_LEN];
			snprintf(text, sizeof(text), "Click again to confirm: %s", r.label);
			md.SetStatus(text, 1, now);
			sound = SND_ARM;
			return;
		}
		md.armed = -1;
		Queue("sttab pick %d %d", md.serial, idx);
		flashRow = idx;
		flashUntil = now + 0.25f;
		sound = SND_CLICK;
	}

	void Close(Model& md)
	{
		Queue("sttab close %d", md.serial, 0);
		wantClose = true;
		sound = SND_CLOSE;
	}

	bool MouseDown(Model& md, const Layout& L, int button, int mx, int my, float now)
	{
		if (!md.open)
			return false;
		if (button == 1)
		{
			// a right click lets the mark menu or an armed row go, else closes
			if (menu.open)
				menu.open = false;
			else if (md.armed >= 0)
			{
				md.armed = -1;
				md.status[0] = 0;
			}
			else
				Close(md);
			return true;
		}
		if (button != 0)
			return true;
		if (menu.open)
		{
			const bool on = h9fx::MenuHas(menu, mx, my);
			MenuClick(md, mx, my, now);
			if (on)
				return true;
		}
		const int t = L.TabAt(mx, my);
		if (t >= 0)
		{
			OpenTab(md, t);
			return true;
		}
		if (L.act.w > 0 && L.act.Has(mx, my))
		{
			Act(md, now);
			return true;
		}
		const int idx = L.RowAt(mx, my);
		if (idx >= 0)
			Click(md, idx, now);
		else if (MapClick(md, L, mx, my, now))
			return true;
		else if (!L.panel.Has(mx, my))
			Close(md);
		return true;
	}

	// The next row that can be pointed at from the hover in a direction.
	int Step(const Model& md, int from, int dir) const
	{
		for (int k = 1; k <= md.numRows; k++)
		{
			const int i = ((from < 0 ? (dir > 0 ? -1 : 0) : from) + dir * k + md.numRows * 4) % (md.numRows ? md.numRows : 1);
			if (md.numRows && !(md.rows[i].flags & F_HEAD))
				return i;
		}
		return -1;
	}

	bool Key(Model& md, KeyId key, int digit, float now)
	{
		if (!md.open)
			return false;
		if (menu.open && key == IK_ESC)
		{
			menu.open = false;
			return true;
		}
		switch (key)
		{
		case IK_ESC: Close(md); return true;
		case IK_DIGIT:
		{
			const int idx = md.RowOfKey(digit == 0 ? 10 : digit);
			if (idx >= 0 && (idx == md.sel || md.OneClick(idx)))
				Choose(md, idx, now);
			else if (idx >= 0)
				Pick(md, idx);
			return true;
		}
		case IK_TAB_NEXT: OpenTab(md, md.NextTab(1)); return true;
		case IK_TAB_PREV: OpenTab(md, md.NextTab(-1)); return true;
		case IK_UP:
		case IK_WHEEL_UP: Pick(md, Step(md, md.sel, -1)); return true;
		case IK_DOWN:
		case IK_WHEEL_DOWN: Pick(md, Step(md, md.sel, 1)); return true;
		case IK_ENTER: Act(md, now); return true;
		default: return false;
		}
	}
};

const Col GOOD = {120, 214, 140};
const Col AMBER = {236, 190, 84};
const Col BADC = {236, 96, 96};
const Col CHIPBG = {26, 18, 44};

inline const Col& ToneCol(int tone)
{
	switch (tone)
	{
	case TONE_GOOD: return GOOD;
	case TONE_WARN: return AMBER;
	case TONE_BAD: return BADC;
	case TONE_ACCENT: return arpctx::LIT;
	default: return arpctx::TXT;
	}
}

// What draws the map in the map tab's box: the engine part's (the overview and the radar's things, h9_strategy_hud.cpp), a test's own.
typedef void (*MapHook)(void* user, int x, int y, int w, int h);

struct Painter
{
	CtxCanvas& cv;
	const Model& md;
	const Ui& ui;
	Layout L;
	float now;
	MapHook mapHook = nullptr;
	void* mapUser = nullptr;
	int footRoom = 0; // the width the notices' button takes at the right of the bottom line

	Painter(CtxCanvas& c, const Model& m, const Ui& u, float t, const IRect& safe, float userScale) : cv(c), md(m), ui(u), now(t)
	{
		L = BuildLayout(m, c.Width(), c.Height(), c.CharH(), userScale, safe);
	}

	void Txt(int x, int y, const char* s, const Col& c, int maxX) { cv.Text(x, y, maxX, s, c.r, c.g, c.b); }
	void Box(const IRect& r, const Col& c, int a) { cv.Fill(r.x, r.y, r.w, r.h, c.r, c.g, c.b, a); }
	void Frame(const IRect& r, const Col& c, int a)
	{
		cv.Fill(r.x, r.y, r.w, 1, c.r, c.g, c.b, a);
		cv.Fill(r.x, r.B() - 1, r.w, 1, c.r, c.g, c.b, a);
		cv.Fill(r.x, r.y, 1, r.h, c.r, c.g, c.b, a);
		cv.Fill(r.R() - 1, r.y, 1, r.h, c.r, c.g, c.b, a);
	}

	// A bar of progress (0-200) in a box: the track, the fill, and a bright tip.
	void Bar(int x, int y, int w, int h, int progress, const Col& c)
	{
		cv.Fill(x, y, w, h, 40, 30, 64, 220);
		const int fw = w * (progress < 0 ? 0 : (progress > 200 ? 200 : progress)) / 200;
		if (fw > 0)
		{
			cv.Fill(x, y, fw, h, c.r, c.g, c.b, 230);
			cv.Fill(x + fw - 1, y, 1, h, 255, 255, 255, 200);
		}
	}

	// The row the detail pane is about: the one picked; with none picked the one last pointed at, else the first that can be chosen.
	int DetailRow() const
	{
		if (md.sel >= 0 && md.sel < md.numRows)
			return md.sel;
		if (ui.hover >= 0 && ui.hover < md.numRows)
			return ui.hover;
		if (md.armed >= 0 && md.armed < md.numRows)
			return md.armed;
		for (int i = 0; i < md.numRows; i++)
			if (md.rows[i].On())
				return i;
		return md.numRows > 0 ? 0 : -1;
	}

	void DrawAll()
	{
		if (!md.open)
			return;
		using namespace arpctx;
		const Metrics& m = L.m;
		const IRect& p = L.panel;

		// the panel: a dark slab, the rail at the left, a thin frame, corner brackets, the heading band
		Box(p, DARK, 222);
		Frame(p, RAIL, 200);
		Brackets(p, MaxInt(8, m.ch * 2 / 3));
		cv.Fill(p.x, p.y, 3, p.h, LIT.r, LIT.g, LIT.b, 255);
		Box(IRect(L.head.x + 3, L.head.y + 1, L.head.w - 4, L.head.h - 1), HEAD, 230);
		// a scan line across the heading: the tablet's own mark
		cv.Fill(L.head.x + 3, L.head.B() - 2, L.head.w - 4, 1, LIT.r, LIT.g, LIT.b, 120);

		char head[TITLE_LEN], sub[TITLE_LEN];
		Upper(md.title, head, sizeof(head));
		Upper(md.sub, sub, sizeof(sub));
		const int tx = p.x + 3 + m.pad;
		const int ty = L.head.y + (m.headH - m.ch) / 2;
		Txt(tx, ty, head, LIT, p.R() - m.pad);
		Txt(tx + 1, ty, head, LIT, p.R() - m.pad);
		if (sub[0])
		{
			const int sw = cv.TextW(sub);
			Txt(p.R() - m.pad - sw, ty, sub, md.Commander() ? AMBER : DET, p.R() - m.pad + 1);
		}

		// the chips: live numbers, each in its tone
		for (int i = 0; i < L.nChips; i++)
		{
			const IRect& c = L.chip[i];
			if (c.R() > p.R() - m.pad)
				break;
			const Chip& ch = md.chips[i];
			const Col& tone = ToneCol(ch.tone);
			Box(c, CHIPBG, 230);
			cv.Fill(c.x, c.B() - 2, c.w, 2, tone.r, tone.g, tone.b, 200);
			const int cy = c.y + (c.h - m.ch) / 2 - 1;
			const int lx = c.x + m.pad / 2 + 2;
			Txt(lx, cy, ch.label, DET, c.R());
			Txt(lx + cv.TextW(ch.label) + m.gap / 2, cy, ch.value, tone, c.R());
		}

		// the tabs: an icon and the name; the one on show lit, a commander's with an amber top, a dot where something waits
		const int cell = IconCell(m.ch);
		for (int i = 0; i < L.nTabs; i++)
		{
			const IRect& t = L.tab[i];
			const Tab& tb = md.tabs[i];
			const bool act = i == md.active;
			const bool hot = !act && ui.hoverTab == i && tb.On();
			if (act)
				Box(IRect(t.x, t.y, t.w - 2, t.h), BAND, 200);
			else
				Box(IRect(t.x, t.y + 2, t.w - 2, t.h - 2), hot ? RAIL : HEAD, hot ? 150 : 200);
			if (tb.flags & T_CMDR)
				cv.Fill(t.x, t.y, t.w - 2, 2, AMBER.r, AMBER.g, AMBER.b, act ? 255 : 160);
			const Col& tc = !tb.On() ? OFF : (act ? WHITE : (hot ? TXT : DET));
			char nm[TAB_LEN];
			Upper(tb.name, nm, sizeof(nm));
			const int nw = cv.TextW(nm);
			const TabIcon* icon = IconOf(tb.name);
			const int iw = icon ? 7 * cell + m.gap / 2 : 0;
			const int tx0 = t.x + (t.w - 2 - nw - iw) / 2;
			if (icon)
			{
				const int iy = t.y + (t.h - 7 * cell) / 2 + 1;
				const Col& ic = act ? WHITE : ((tb.flags & T_CMDR) ? AMBER : (hot ? TXT : RAIL));
				for (int ry = 0; ry < 7; ry++)
					for (int rx = 0; rx < 7; rx++)
						if (icon->rows[ry][rx] == '#')
							cv.Fill(tx0 + rx * cell, iy + ry * cell, cell, cell, ic.r, ic.g, ic.b, 255);
			}
			Txt(tx0 + iw, t.y + (t.h - m.ch) / 2 + 1, nm, tc, t.R() - 2);
			if (tb.flags & T_ALERT)
				cv.Fill(t.R() - 9, t.y + 5, 4, 4, AMBER.r, AMBER.g, AMBER.b, 255);
		}
		cv.Fill(p.x + 3, L.tabBar.B(), p.w - 4, 1, LIT.r, LIT.g, LIT.b, 160);

		// the map tab: the map's box, drawn by the hook
		if (L.map)
		{
			const IRect& in = L.mapBox;
			Box(in, {6, 4, 12}, 235);
			if (mapHook)
				mapHook(mapUser, in.x, in.y, in.w, in.h);
			Frame(in, RAIL, 170);
			Brackets(in, MaxInt(6, m.ch / 2));
		}

		// the rows
		for (int i = 0; i < md.numRows; i++)
			DrawRow(i);

		// the detail pane (beside the rows; under them on the map tab, the hovered row's help goes on the line instead)
		cv.Fill(L.detail.x, L.detail.y + m.pad / 2, 1, L.detail.h - m.pad, RAIL.r, RAIL.g, RAIL.b, 140);
		if (!L.map)
			DrawDetail();

		// the line under everything: the server's answer or a refusal, else the hovered row's help on the map, else the keys
		cv.Fill(p.x + 3, L.line.y, p.w - 4, 1, RAIL.r, RAIL.g, RAIL.b, 160);
		const int ly = L.line.y + (L.line.h - m.ch) / 2;
		const int lineR = p.R() - m.pad - (footRoom > 0 ? footRoom + m.pad : 0);
		if (md.HasStatus(now))
		{
			const Col& sc = md.statusLevel == 1 ? AMBER : (md.statusLevel == 2 ? GOOD : TXT);
			if (md.statusLevel == 2)
				cv.Fill(p.x + 3, L.line.y + 1, 3, L.line.h - 1, GOOD.r, GOOD.g, GOOD.b, 255);
			else if (md.statusLevel == 1)
				cv.Fill(p.x + 3, L.line.y + 1, 3, L.line.h - 1, AMBER.r, AMBER.g, AMBER.b, 255);
			Txt(p.x + 3 + m.pad, ly, md.status, sc, lineR);
		}
		else if (L.map && ui.mapHot)
			Txt(p.x + 3 + m.pad, ly, md.Commander() ? kMapHintCmdr : kMapHint, DET, lineR);
		else if (L.map && ui.hover >= 0 && ui.hover < md.numRows && md.rows[ui.hover].tip[0])
			Txt(p.x + 3 + m.pad, ly, md.rows[ui.hover].tip, DET, lineR);
		else
			Txt(p.x + 3 + m.pad, ly, kHint, OFF, lineR);

		// the map's mark menu, over everything but the opening's sweep
		if (L.map && ui.menu.open)
			DrawMenu(ui.menu);

		// opening: a bright line sweeps down the window
		const float age = now - md.openedAt;
		if (age >= 0.0f && age < OPEN_SECONDS)
		{
			const int sy = p.y + (int)(p.h * age / OPEN_SECONDS);
			cv.Fill(p.x, sy, p.w, 2, WHITE.r, WHITE.g, WHITE.b, 200);
			cv.Fill(p.x, sy - 6, p.w, 6, LIT.r, LIT.g, LIT.b, 70);
		}
	}

	// The mark menu at a click on the map: a heading, a row an item (its colour's square, its name, its key or state at the right), the
	// hovered row lit, a greyed one dim; a crosshair at the point clicked.
	void DrawMenu(const h9fx::MarkMenu& mm)
	{
		using namespace arpctx;
		const Metrics& m = L.m;
		const int cx = mm.px, cy = mm.py;
		cv.Fill(cx - 7, cy, 15, 1, WHITE.r, WHITE.g, WHITE.b, 230);
		cv.Fill(cx, cy - 7, 1, 15, WHITE.r, WHITE.g, WHITE.b, 230);
		const IRect box(mm.x, mm.y, mm.w, mm.H());
		Box(IRect(box.x + 3, box.y + 3, box.w, box.h), {0, 0, 0}, 120);
		Box(box, DARK, 245);
		Frame(box, RAIL, 230);
		cv.Fill(box.x, box.y, 3, box.h, LIT.r, LIT.g, LIT.b, 255);
		Box(IRect(box.x + 3, box.y + 1, box.w - 4, mm.headH - 1), HEAD, 230);
		Txt(box.x + 3 + m.pad / 2, box.y + (mm.headH - m.ch) / 2, "MARK HERE", LIT, box.R() - 2);
		for (int i = 0; i < mm.n; i++)
		{
			const IRect r(box.x + 3, box.y + mm.headH + i * mm.rowH, box.w - 4, mm.rowH);
			const bool hot = i == mm.hover && mm.enabled[i];
			if (hot)
			{
				cv.Fill(r.x, r.y, r.w, r.h, BAND.r, BAND.g, BAND.b, 170);
				cv.Fill(r.x, r.y, 2, r.h, WHITE.r, WHITE.g, WHITE.b, 230);
			}
			const h9fx::Rgb c = h9fx::MenuColour(mm.items[i]);
			const int sq = MaxInt(4, m.ch / 2);
			cv.Fill(r.x + m.pad / 2, r.y + (r.h - sq) / 2, sq, sq, c.r, c.g, c.b, mm.enabled[i] ? 255 : 90);
			const int ty = r.y + (r.h - m.ch) / 2;
			const bool lance = mm.items[i] == h9fx::MM_LANCE;
			const Col lanceCol = {h9fx::RING_HOT.r, h9fx::RING_HOT.g, h9fx::RING_HOT.b}; // the Lance's red, as everywhere
			const Col lab = !mm.enabled[i] ? (lance ? Col{150, 30, 24} : OFF) : (hot ? WHITE : (lance ? lanceCol : TXT));
			Txt(r.x + m.pad / 2 + sq + m.gap / 2, ty, h9fx::MenuLabel(mm.items[i]), lab, r.R() - 2);
			if (mm.note[i][0])
				Txt(r.R() - m.pad / 2 - cv.TextW(mm.note[i]), ty, mm.note[i], lance ? lanceCol : (mm.enabled[i] ? DET : AMBER), r.R());
		}
	}

	// Corner brackets, the H9 panels' high-tech mark: an L at each corner, a little outside the frame.
	void Brackets(const IRect& r, int len)
	{
		using namespace arpctx;
		const int t = 2;
		const Col& c = LIT;
		cv.Fill(r.x - 1, r.y - 1, len, t, c.r, c.g, c.b, 255);
		cv.Fill(r.x - 1, r.y - 1, t, len, c.r, c.g, c.b, 255);
		cv.Fill(r.R() + 1 - len, r.y - 1, len, t, c.r, c.g, c.b, 255);
		cv.Fill(r.R() - 1, r.y - 1, t, len, c.r, c.g, c.b, 255);
		cv.Fill(r.x - 1, r.B() - 1, len, t, c.r, c.g, c.b, 255);
		cv.Fill(r.x - 1, r.B() + 1 - len, t, len, c.r, c.g, c.b, 255);
		cv.Fill(r.R() + 1 - len, r.B() - 1, len, t, c.r, c.g, c.b, 255);
		cv.Fill(r.R() - 1, r.B() + 1 - len, t, len, c.r, c.g, c.b, 255);
	}

	void DrawRow(int i)
	{
		using namespace arpctx;
		const Metrics& m = L.m;
		const Row& r = md.rows[i];
		const IRect& rr = L.row[i];
		const int ty = rr.y + (rr.h - m.ch) / 2;
		if (r.flags & F_HEAD)
		{
			char h[LABEL_LEN];
			Upper(r.label, h, sizeof(h));
			Txt(rr.x + 3 + m.pad, ty, h, RAIL, rr.R() - m.pad);
			const int hw = cv.TextW(h);
			cv.Fill(rr.x + 3 + m.pad + hw + m.gap, ty + m.ch / 2, MaxInt(0, rr.R() - m.pad - (rr.x + 3 + m.pad + hw + m.gap)), 1, RAIL.r, RAIL.g,
				RAIL.b, 160);
			if (r.note[0])
				Txt(rr.R() - m.pad - cv.TextW(r.note), ty, r.note, DET, rr.R() - m.pad + 1);
			return;
		}
		const bool on = r.On();
		const bool armed = md.IsArmed(i, now);
		const bool hot = ui.hover == i || md.sel == i;
		const bool flash = ui.flashRow == i && now < ui.flashUntil;
		if (armed)
			cv.Fill(rr.x + 3, rr.y, rr.w - 4, rr.h, 150, 40, 40, 190);
		else if (flash)
			cv.Fill(rr.x + 3, rr.y, rr.w - 4, rr.h, 255, 255, 255, 90);
		else if (hot && on)
		{
			cv.Fill(rr.x + 3, rr.y, rr.w - 4, rr.h, BAND.r, BAND.g, BAND.b, 165);
			cv.Fill(rr.x + 3, rr.y, 2, rr.h, WHITE.r, WHITE.g, WHITE.b, 230);
		}
		else if (hot)
			cv.Fill(rr.x + 3, rr.y, rr.w - 4, rr.h, 60, 52, 76, 120);
		if (md.sel == i)
			cv.Fill(rr.x + 3, rr.y, 3, rr.h, AMBER.r, AMBER.g, AMBER.b, 255);

		// the number key
		const int bx = rr.x + 3 + m.pad / 2, by = rr.y + (rr.h - m.badge) / 2;
		cv.Fill(bx, by, m.badge, m.badge, on ? 60 : 36, on ? 40 : 30, on ? 100 : 56, 200);
		if (r.key >= 1)
		{
			char k[3];
			snprintf(k, sizeof(k), "%d", r.key == 10 ? 0 : r.key);
			Txt(bx + (m.badge - cv.TextW(k)) / 2, ty, k, on ? LIT : OFF, bx + m.badge);
		}
		int lx = bx + m.badge + m.gap;
		// the current choice: a bright notch before the label
		if (r.flags & F_SEL)
		{
			cv.Fill(lx, ty + 2, 3, m.ch - 4, GOOD.r, GOOD.g, GOOD.b, 255);
			lx += 3 + m.gap / 2;
		}

		const Col& lab = !on ? OFF : (armed ? WHITE : ((r.flags & F_RED) ? BAD : (hot ? WHITE : TXT)));
		int right = rr.R() - m.pad;
		if (r.flags & F_MORE)
		{
			const int arrowW = ChevronW(m.ch), arrowH = ChevronH(m.ch);
			const Col& ac = on ? LIT : OFF;
			const int ax = right - arrowW, ay = ty + (m.ch - arrowH) / 2;
			for (int k = 0; k < arrowH; k++)
			{
				const int d = k < arrowH - 1 - k ? k : arrowH - 1 - k;
				cv.Fill(ax + d, ay + k, 2, 1, ac.r, ac.g, ac.b, 255);
			}
			right -= arrowW + m.gap;
		}
		const char* note = armed ? "CLICK AGAIN" : r.note;
		if (note[0])
		{
			const int nw = cv.TextW(note);
			int nx = right - nw;
			const int minX = lx + cv.TextW(r.label) + m.gap;
			if (nx < minX)
				nx = minX;
			const Col& nc = armed ? WHITE : (on ? ((r.flags & F_SEL) ? GOOD : DET) : OFFNOTE);
			Txt(nx, ty, note, nc, right + 1);
		}
		Txt(lx, ty, r.label, lab, right);
		// a bar of progress along the row's foot
		if (r.progress >= 0)
			Bar(lx, rr.B() - 4, rr.R() - m.pad - lx, 2, r.progress, r.progress >= 200 ? GOOD : AMBER);
	}

	void DrawDetail()
	{
		using namespace arpctx;
		const Metrics& m = L.m;
		const int i = DetailRow();
		if (i < 0)
			return;
		const Row& r = md.rows[i];
		const IRect& d = L.detail;
		const int x = d.x + m.pad, maxX = d.R() - m.pad;
		int y = d.y + m.pad;
		char lab[LABEL_LEN];
		Upper(r.label, lab, sizeof(lab));
		Txt(x, y, lab, r.On() ? LIT : OFF, maxX);
		Txt(x + 1, y, lab, r.On() ? LIT : OFF, maxX);
		y += m.ch + m.gap / 2;
		if (r.note[0])
		{
			Txt(x, y, r.note, r.On() ? TXT : BAD, maxX);
			y += m.ch + m.gap / 2;
		}
		if (r.progress >= 0)
		{
			char pc[8];
			snprintf(pc, sizeof(pc), "%d%%", r.progress / 2);
			const int pw = cv.TextW("100%") + m.gap;
			Bar(x, y + m.ch / 2 - 3, maxX - x - pw, 6, r.progress, r.progress >= 200 ? GOOD : AMBER);
			Txt(maxX - cv.TextW(pc), y, pc, TXT, maxX + 1);
			y += m.ch + m.gap / 2;
		}
		y += m.gap / 2;
		if (r.tip[0])
		{
			// the help line, wrapped to the pane; the room left above the action line decides how many lines show, and a cut last line ends
			// in "..." (the server keeps every help line short enough for three lines at the narrowest screen: sttab_test checks it)
			char lines[8][TIP_LEN];
			const int n = Wrap(r.tip, maxX - x, lines, 8, [this](const char* s) { return cv.TextW(s); });
			const int room = (d.B() - m.pad - m.ch - m.gap / 2 - y) / (m.ch + 2);
			const int show = n < room ? n : (room > 0 ? room : 0);
			for (int k = 0; k < show; k++)
			{
				if (k == show - 1 && show < n)
				{
					char cut[TIP_LEN];
					int len = (int)strlen(lines[k]);
					while (len > 0 && cv.TextW(lines[k]) + cv.TextW("...") > maxX - x)
						lines[k][--len] = 0;
					snprintf(cut, sizeof(cut), "%s...", lines[k]);
					Txt(x, y, cut, DET, maxX + 1);
				}
				else
					Txt(x, y, lines[k], DET, maxX + 1);
				y += m.ch + 2;
			}
		}
		// the button at the foot of the pane: it does the row picked
		char act[STATUS_LEN], cost[12];
		ButtonText(md, i, now, act, sizeof(act), cost, sizeof(cost));
		if (md.sel != i && r.On() && !(r.flags & F_MORE))
			snprintf(act, sizeof(act), "CLICK A ROW TO PICK IT"), cost[0] = 0;
		else if (cost[0])
		{
			const size_t n = strlen(act);
			snprintf(act + n, sizeof(act) - n, "  %s", cost);
		}
		const bool live = md.sel == i && r.On();
		const Col& ac = !r.On() ? BAD : (!live ? DET : ((r.flags & (F_CONFIRM | F_RED)) ? AMBER : GOOD));
		Box(L.act, live && ui.hoverAct ? BAND : HEAD, 220);
		Frame(L.act, live ? ac : RAIL, live ? 230 : 120);
		Txt(L.act.x + MaxInt(4, (L.act.w - cv.TextW(act)) / 2), L.act.y + (L.act.h - m.ch) / 2, act, ac, L.act.R() - 2);
	}
};
} // namespace sttab
