// ---- H9 Strategy notices in the UI v2 look (cl_h9_st_ui 1) -------------------------------------------------------------------------------
// The same toasts, kill feed, live bars, HUD text panels, history and Strategy window button as h9_stnote_draw.h, drawn through the Strategy
// command UI (h9_cmdui.h's Ui, h9_cmdui_kit.h's Kit, the line icons, Orbitron / Rajdhani / Share Tech Mono) to the design's numbers
// (scratchpad ui_v2 mock hud.py toast() and killfeed(), 1080p reference): a toast 420 wide, 66 tall with its detail (42 without; 88 when
// the detail needs a second row: what it says is not cut in the middle), a 10 px
// chamfer top left and bottom right, a soft wash of its level's colour, a 4 px rail in its side's colour, a 28 px icon, the title in the
// display face, the detail in the body face, a count in mono, a segmented life bar; an alert has a red halo. The level colours: info purple,
// warning amber, alert red, good news green. What shows and where is h9_stnote_calc.h's, the same as for the old look.
//
// Pure, as h9_cmdui.h: tests\render_stnote.cpp draws it over the CPU rasteriser (tests\cmdui_raster.h).
#pragma once

#include "h9_stnote_calc.h"
#include "h9_cmdui.h"
#include "h9_cmdui_kit.h"

namespace h9note
{
// The sizes of the new look, from the Ui's scale: they replace the old look's in the column's arithmetic (Metrics' v2 fields).
inline Metrics MetricsV2(const Metrics& base, const cmdui::Ui& ui, int W)
{
	Metrics m = base;
	m.width = MinI(ui.Si(420), MaxI(200, W * 36 / 100));
	m.minW = MinI(m.width, MaxI(200, ui.Si(300)));
	m.gap = MaxI(3, ui.Si(10));
	m.v2H = ui.Si(66);
	m.v2HCompact = ui.Si(42);
	m.v2Row = ui.Si(22);
	m.margin = MaxI(10, ui.Si(22)); // the design's column: 1898 is its right edge at 1080p
	return m;
}

inline const char* IconName(int kind)
{
	static const char* const n[K_COUNT] = {"info", "vehicles", "build", "alert", "zone", "refinery", "credits", "research", "factory", "soldier", "hq",
		"check", "strike", "medic", "spawn", "zone", "truck", "close", "loadout", "radio", "blast", "chev", "skull"};
	return n[kind >= 0 && kind < K_COUNT ? kind : 0];
}

// a weapon's icon in the kill feed: a vehicle's or a shell's, a blast's, else a rifle
inline const char* WeaponIcon(const char* w, int flags)
{
	if (flags & KF_VEHICLE)
		return "shell";
	if (!w || !w[0])
		return "skull";
	char l[KILL_NAME];
	int i = 0;
	for (; w[i] && i < KILL_NAME - 1; i++)
		l[i] = (w[i] >= 'A' && w[i] <= 'Z') ? (char)(w[i] + 32) : w[i];
	l[i] = 0;
	if (strstr(l, "grenade") || strstr(l, "shrapnel") || strstr(l, "rocket") || strstr(l, "explos") || strstr(l, "charge") || strstr(l, "lance"))
		return "blast";
	if (strstr(l, "world") || strstr(l, "suicide") || strstr(l, "fall"))
		return "skull";
	return "rifle";
}

struct V2
{
	cmdui::Ui& ui;
	cmdui::Kit kit;
	Metrics m;
	explicit V2(cmdui::Ui& u, const Metrics& mt) : ui(u), kit(u), m(mt) {}

	static int A(float a, float k) { return ClampI((int)(a * k + 0.5f), 0, 255); }

	static cmdui::Rgb LevelCol(const Note& n)
	{
		if (n.Level() >= LEVEL_ALERT)
			return cmdui::BAD;
		if (n.Level() == LEVEL_WARN)
			return cmdui::WARN;
		return (n.flags & F_GOOD) ? cmdui::GOOD : cmdui::PURPLE;
	}

	void Upper(const char* s, char* out, int cap)
	{
		int i = 0;
		for (; s[i] && i < cap - 1; i++)
			out[i] = (s[i] >= 'a' && s[i] <= 'z') ? (char)(s[i] - 32) : s[i];
		out[i] = 0;
	}

	// The rows of a toast's detail, two at most; how many.
	int DetailRows(const Toast& t, float w, char (*rows)[128])
	{
		const float room = w - ui.S(14) - ui.S(56);
		char r[ROWS + 1][128] = {};
		const int n = kit.Wrap(t.shown, cmdui::F_BODY_MED, 20, room, r, ROWS + 1);
		if (n > ROWS)
		{
			char rest[260];
			snprintf(rest, sizeof(rest), "%s %s", r[ROWS - 1], r[ROWS]);
			snprintf(r[ROWS - 1], sizeof(r[0]), "%.127s", rest); // longer than two rows: the second ends in "..."
		}
		const int shown = n < 1 ? 1 : (n > ROWS ? ROWS : n);
		for (int i = 0; i < shown; i++)
			ui.Fit(rows[i], sizeof(rows[i]), r[i], cmdui::F_BODY_MED, 20, room);
		return shown;
	}
	static const int ROWS = 2;

	// One toast; compact: the title alone (42 tall).
	void Toast1(const Toast& t, float x, float y, float w, bool compact, float alpha, float slide, float flash, float life)
	{
		if (alpha <= 0.0f)
			return;
		const Note& n = t.note;
		x += (1.0f - slide) * w * 0.35f;
		char rows[ROWS][128] = {};
		const int nRows = compact ? 1 : DetailRows(t, w, rows);
		const float h = (float)ToastH(m, nRows, compact);
		const cmdui::Rgb col = LevelCol(n);
		const bool loud = n.Level() >= LEVEL_WARN;
		if (n.Level() >= LEVEL_ALERT)
			kit.SlabGlow(x, y, w, h, 10, cmdui::BAD, A(110.0f + 100.0f * flash, alpha), 8);
		const cmdui::Rgb edge = loud ? col : cmdui::EDGE;
		kit.Slab(x, y, w, h, 10, cmdui::BG, A(226, alpha), &edge, A(230, alpha));
		ui.Grad(x + 1, y + 1, w / 2, h - 2, col, A((loud ? 40.0f : 18.0f) + 50.0f * flash, alpha), col, 0, true);
		ui.Rect(x + 1, y + ui.S(10), ui.S(4), h - ui.S(11), cmdui::SideCol(n.side), A(255, alpha));
		ui.Icon(IconName(n.kind), x + ui.S(16), y + (h - ui.S(28)) / 2, ui.S(28), col, A(255, alpha));
		char head[TITLE_LEN];
		Upper(n.title, head, sizeof(head));
		const float right = x + w - ui.S(14);
		float countW = 0;
		if (t.count > 1)
		{
			char c[12];
			snprintf(c, sizeof(c), "x%d", t.count);
			countW = (float)ui.TextW(c, cmdui::F_MONO, 18) + ui.S(10);
			ui.Text(right, y + ui.S(19), c, cmdui::F_MONO, 18, cmdui::MUTED, A(255, alpha), cmdui::AL_RIGHT, 0, true);
		}
		const float tx = x + ui.S(56);
		ui.Text(tx, compact ? y + h / 2 : y + ui.S(19), head, cmdui::F_DISPLAY, 15, loud || (n.flags & F_GOOD) ? col : cmdui::TEXT, A(255, alpha),
			cmdui::AL_LEFT, 1.4f, true, true, right - countW - tx);
		if (!compact)
		{
			for (int i = 0; i < nRows; i++)
				ui.Text(tx, y + ui.S(45) + i * m.v2Row, rows[i], cmdui::F_BODY_MED, 20, cmdui::TEXT, A(255, alpha), cmdui::AL_LEFT, 0, true);
		}
		kit.SegBar(x + ui.S(12), y + h - ui.S(4), w - ui.S(24), fmaxf(1, ui.S(2)), life, col, cmdui::LINE, 5, 2, A(255, alpha));
	}

	// The stack in the column, newest on top (the column's arithmetic is h9_stnote_calc.h's Stack with the new look's sizes).
	int Stack(Feed& f, const Column& col, float now, float dt)
	{
		if (!col.ok)
			return 0;
		int order[SHOW_MAX];
		const int n = f.Order(now, order);
		if (n <= 0)
			return 0;
		int rows[SHOW_MAX], ys[SHOW_MAX];
		bool compact[SHOW_MAX];
		for (int k = 0; k < n; k++)
		{
			char text[ROWS][128];
			rows[k] = DetailRows(f.t[order[k]], (float)col.w, text);
		}
		int hidden = 0;
		const int shown = h9note::Stack(m, col, rows, n, ys, compact, hidden);
		int bottom = 0;
		for (int k = 0; k < shown; k++)
		{
			Toast& t = f.t[order[k]];
			t.y = Follow(t.y, (float)ys[k], dt);
			const float y = col.y + t.y;
			Toast1(t, (float)col.x, y, (float)col.w, compact[k], Alpha(t, now), SlideIn(t, now), Flash(t, now), LifeLeft(t, now));
			bottom = (int)y + ToastH(m, rows[k], compact[k]);
		}
		for (int k = shown; k < n; k++)
			f.t[order[k]].y = -1.0f;
		if (hidden > 0)
		{
			char t[48];
			snprintf(t, sizeof(t), "+%d MORE  -  ST_NOTICES", hidden);
			ui.Text((float)(col.x + col.w) - ui.S(14), (float)bottom + ui.S(14), t, cmdui::F_DISPLAY, 11, cmdui::MUTED, 230, cmdui::AL_RIGHT, 1.2f, true);
			bottom += ui.Si(24);
		}
		return bottom;
	}

	// The kill feed's rows (killfeed(): 40 tall, 6 apart), right-aligned to the column. local: the player's own name, for "you killed"
	// (an orange frame) and "killed you" (red). Returns the height used, 0 for none.
	// picture: draws the weapon's own silhouette in a box, false when it has none (alpha 0 only asks); then an icon of its kind stands there.
	typedef bool (*KillPicture)(const char* weapon, float cx, float cy, float w, float h, unsigned char r, unsigned char g, unsigned char b, int a);
	int KillRows(const KillFeed& f, const Column& col, float now, const char* local, KillPicture picture = nullptr)
	{
		if (!col.ok)
			return 0;
		const float H = ui.S(40), gap = ui.S(6), w = (float)col.w, x = (float)col.x, right = x + w;
		float y = (float)col.y;
		int drawn = 0;
		for (const Kill& k : f.k)
		{
			const float a0 = KillAlpha(k, now);
			if (a0 <= 0.0f)
				continue;
			const float life = 1.0f - Clamp01((now - k.last) / k.life);
			const float a = a0 * (0.55f + 0.45f * life);
			const bool me = local && local[0] && 0 == strcmp(k.killer, local) && !(k.flags & KF_SUICIDE);
			const bool dead = local && local[0] && 0 == strcmp(k.victim, local);
			const bool tk = (k.flags & KF_TEAMKILL) != 0;
			const cmdui::Rgb edge = me ? cmdui::ORANGE : ((dead || tk) ? cmdui::BAD : cmdui::EDGE);
			const cmdui::Rgb kc = k.killerSide ? cmdui::SideCol(k.killerSide) : cmdui::NEUTRAL;
			const cmdui::Rgb vc = k.victimSide ? cmdui::SideCol(k.victimSide) : cmdui::NEUTRAL;
			kit.Slab(x, y, w, H, 8, cmdui::BG, A(222.0f * (0.6f + 0.4f * life), a0), &edge, A(230.0f * (0.6f + 0.4f * life), a0));
			if (now - k.last < 0.4f)
				ui.Grad(x + 1, y + 1, w / 2, H - 2, cmdui::PURPLE, A(70.0f * (1.0f - (now - k.last) / 0.4f), a0), cmdui::PURPLE, 0, true);
			ui.Rect(x + 1, y + ui.S(8), ui.S(4), H - ui.S(9), kc, A(255, a));
			// the tag at the right end: KILLED YOU, TEAM KILL, a burst's +N, a headshot's mark
			float tagW = 0;
			const float cy = y + H / 2;
			const char* tag = dead ? ((k.flags & KF_SUICIDE) ? "KILLED YOURSELF" : "KILLED YOU") : (tk ? "TEAM KILL" : nullptr);
			if (tag)
			{
				ui.Text(right - ui.S(14), cy, tag, cmdui::F_DISPLAY, 12, cmdui::BAD, A(255, a), cmdui::AL_RIGHT, 1.4f, true, false);
				tagW = ui.TextW(tag, cmdui::F_DISPLAY, 12, 1.4f) + ui.S(10);
			}
			if (k.count > 1)
			{
				char c[12];
				snprintf(c, sizeof(c), "+%d", k.count - 1);
				ui.Text(right - ui.S(14) - tagW, cy, c, cmdui::F_MONO, 18, cmdui::WARN, A(255, a), cmdui::AL_RIGHT, 0, true, false);
				tagW += ui.TextW(c, cmdui::F_MONO, 18) + ui.S(10);
			}
			if (k.flags & KF_HEADSHOT)
			{
				ui.Icon("attack", right - ui.S(14) - tagW - ui.S(22), y + ui.S(9), ui.S(22), cmdui::WARN, A(255, a));
				tagW += ui.S(30);
			}
			float cx = x + ui.S(16);
			const float maxX = right - ui.S(14) - tagW;
			const bool drawnGun = picture && !(k.flags & KF_VEHICLE) && picture(k.weapon, 0, 0, 0, 0, 0, 0, 0, 0);
			const float gunW = drawnGun ? ui.S(80) : ui.S(24), slotW = gunW + ui.S(20);
			const float nameW = (maxX - cx - slotW - ((k.flags & KF_VEHICLE) ? ui.S(30) : 0)) / 2;
			if (k.flags & KF_VEHICLE)
			{
				ui.Icon("vehicles", cx, y + ui.S(9), ui.S(22), kc, A(255, a));
				cx += ui.S(30);
			}
			char nm[KILL_NAME];
			if (!(k.flags & KF_SUICIDE) && k.killer[0])
			{
				ui.Fit(nm, sizeof(nm), k.killer, cmdui::F_BODY_BOLD, 21, nameW);
				cx = (float)ui.Text(cx, cy, nm, cmdui::F_BODY_BOLD, 21, kc, A(255, a), cmdui::AL_LEFT, 0, true, false);
			}
			if (drawnGun)
				picture(k.weapon, cx + ui.S(10) + gunW / 2, cy, gunW, gunW * 48.0f / 128.0f, cmdui::TEXT.r, cmdui::TEXT.g, cmdui::TEXT.b, A(255, a));
			else
				ui.Icon(WeaponIcon(k.weapon, k.flags), cx + ui.S(10), y + ui.S(8), ui.S(24), cmdui::TEXT, A(255, a));
			ui.Fit(nm, sizeof(nm), k.victim, cmdui::F_BODY_BOLD, 21, nameW);
			ui.Text(cx + slotW, cy, nm, cmdui::F_BODY_BOLD, 21, vc, A(255, a), cmdui::AL_LEFT, 0, true, false);
			kit.SegBar(x + ui.S(12), y + H - ui.S(4), w - ui.S(24), fmaxf(1, ui.S(2)), life, (me || dead || tk) ? edge : cmdui::MUTED, cmdui::LINE, 5, 2,
				A(255, a));
			y += H + gap;
			drawn++;
		}
		return drawn ? (int)(y - col.y) + ui.Si(2) : 0;
	}

	// The live bars under the crosshair (progress_line(): 440 wide on a plate, wider for a longer line, a 22 px icon, the line, the percent, a 4 px bar).
	// without: the slots shown elsewhere, a bit each.
	void LiveLines(const Live* slots, float now, float cx, float y, int without = 0)
	{
		const float least = ui.S(440), most = fmaxf(least, ui.G().Width() * 0.62f);
		for (int i = 0; i < LIVE_SLOTS; i++)
		{
			const Live& l = slots[i];
			if (!l.Shown(now) || (without & (1 << i)) || (i == 2 && (l.flags & F_GOOD)))
				continue; // 2 is what he is placing: while it may stand, the weapon cluster says it (h9_sthud_v2.h)
			float a = Clamp01((now - l.start) / RISE);
			if (now > l.until)
				a = fminf(a, 1.0f - Clamp01((now - l.until) / FADE));
			if (a <= 0.0f)
				continue;
			const int level = l.flags & 3;
			const cmdui::Rgb c = level >= LEVEL_ALERT ? cmdui::BAD : (level == LEVEL_WARN ? cmdui::WARN : ((l.flags & F_GOOD) ? cmdui::GOOD : cmdui::ORANGE));
			char pct[8] = "";
			if (l.permille >= 0)
				snprintf(pct, sizeof(pct), "%d%%", l.permille / 10);
			const float pw = pct[0] ? (float)ui.TextW(pct, cmdui::F_MONO, 20) + ui.S(10) : 0;
			const float w = fminf(most, fmaxf(least, (float)ui.TextW(l.text, cmdui::F_BODY_BOLD, 21) + ui.S(32) + pw)); // a whole sentence, not its first half
			const float x = cx - w / 2;
			kit.Slab(x - ui.S(12), y - ui.S(10), w + ui.S(24), ui.S(44), 6, cmdui::BG, A(196, a));
			ui.Icon(IconName(l.kind), x, y - ui.S(2), ui.S(22), c, A(255, a));
			char t[LIVE_LEN];
			ui.Fit(t, sizeof(t), l.text, cmdui::F_BODY_BOLD, 21, w - ui.S(30) - pw);
			ui.Text(x + ui.S(30), y + ui.S(9), t, cmdui::F_BODY_BOLD, 21, cmdui::TEXT, A(255, a), cmdui::AL_LEFT, 0, true);
			if (pct[0])
				ui.Text(x + w, y + ui.S(9), pct, cmdui::F_MONO, 20, c, A(255, a), cmdui::AL_RIGHT, 0, true);
			if (l.permille >= 0)
				kit.SegBar(x + ui.S(30), y + ui.S(24), w - ui.S(30), ui.S(4), l.permille / 1000.0f, c, cmdui::LINE, 6, 2, A(255, a));
			y += ui.S(50);
		}
	}

	// Another plugin's HUD text, on a plate where the plugin put it.
	void HudTextPanel(const HudText& t, float now)
	{
		const float a = HudTextAlpha(t, now);
		if (a <= 0.0f)
			return;
		char lines[12][HUDTEXT_LEN / 4];
		int n = 0;
		float widest = 0;
		const char* p = t.text;
		while (*p && n < 12)
		{
			const char* e = p;
			while (*e && *e != '\n')
				e++;
			int len = (int)(e - p);
			if (len > (int)sizeof(lines[0]) - 1)
				len = (int)sizeof(lines[0]) - 1;
			memcpy(lines[n], p, len);
			lines[n][len] = 0;
			widest = fmaxf(widest, (float)ui.TextW(lines[n], cmdui::F_BODY_BOLD, 21));
			n++;
			p = *e ? e + 1 : e;
		}
		while (n > 0 && !lines[n - 1][0])
			n--;
		if (n == 0)
			return;
		const float lh = ui.S(26), w = widest + ui.S(36), h = n * lh + ui.S(16);
		int ix, iy;
		HudTextPlace(t, ui.G().Width(), ui.G().Height(), (int)w, (int)h, ix, iy);
		const cmdui::Rgb c = {(uint8_t)t.r, (uint8_t)t.g, (uint8_t)t.b};
		const bool readable = t.r + t.g + t.b > 240;
		kit.Slab((float)ix, (float)iy, w, h, 6, cmdui::BG, A(196, a), &cmdui::EDGE, A(200, a));
		ui.Rect((float)ix + 1, (float)iy + ui.S(6), ui.S(3), h - ui.S(7), readable ? c : cmdui::PURPLE, A(255, a));
		for (int i = 0; i < n; i++)
			ui.Text(t.x == -1.0f ? ix + w / 2 : ix + ui.S(18), iy + ui.S(8) + lh * i + lh / 2, lines[i], cmdui::F_BODY_BOLD, 21, readable ? c : cmdui::TEXT,
				A(255, a), t.x == -1.0f ? cmdui::AL_CENTRE : cmdui::AL_LEFT, 0, true);
	}

	// The history: a panel with its caption, the lines newest first (an icon, the title, how long ago, the detail).
	void History(const Feed& f, const Rect& r, float now, int first, const char* hint, bool panel)
	{
		if (panel)
			kit.Panel((float)r.x, (float)r.y, (float)r.w, (float)r.h, 14, cmdui::PANEL_A, true, true, false);
		const float x0 = r.x + ui.S(16), x1 = r.R() - ui.S(16);
		kit.Caption(x0, r.y + ui.S(16), "NOTICES", x1, nullptr, cmdui::PURPLE, 13);
		char cnt[12];
		snprintf(cnt, sizeof(cnt), "%d", f.nHist);
		ui.Text(x1, r.y + ui.S(16), cnt, cmdui::F_MONO, 16, cmdui::MUTED, 255, cmdui::AL_RIGHT, 0, true);
		const float rowH = ui.S(52), top = r.y + ui.S(34);
		const float limit = r.B() - (hint && hint[0] ? ui.S(30) : ui.S(8));
		float y = top;
		if (f.nHist == 0)
			ui.Text(x0, y + ui.S(14), "No notices yet.", cmdui::F_BODY_MED, 20, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true);
		for (int i = first < 0 ? 0 : first; i < f.nHist && y + rowH <= limit; i++)
		{
			const Line& l = f.hist[i];
			const cmdui::Rgb col = LevelCol(l.note);
			kit.Slab(x0, y, x1 - x0, rowH - ui.S(6), 6, cmdui::SURFACE, 200);
			ui.Rect(x0 + 1, y + ui.S(6), ui.S(3), rowH - ui.S(13), cmdui::SideCol(l.note.side), 255);
			ui.Icon(IconName(l.note.kind), x0 + ui.S(12), y + (rowH - ui.S(6) - ui.S(24)) / 2, ui.S(24), col, 255);
			char head[TITLE_LEN], age[12];
			Upper(l.note.title, head, sizeof(head));
			Age(age, sizeof(age), now - l.last);
			const float tx = x0 + ui.S(48);
			float right = x1 - ui.S(10);
			ui.Text(right, y + ui.S(14), age, cmdui::F_MONO, 15, cmdui::MUTED, 255, cmdui::AL_RIGHT, 0, true);
			right -= ui.TextW(age, cmdui::F_MONO, 15) + ui.S(10);
			if (l.count > 1)
			{
				char c[12];
				snprintf(c, sizeof(c), "x%d", l.count);
				ui.Text(right, y + ui.S(14), c, cmdui::F_MONO, 15, cmdui::WARN, 255, cmdui::AL_RIGHT, 0, true);
				right -= ui.TextW(c, cmdui::F_MONO, 15) + ui.S(10);
			}
			ui.Text(tx, y + ui.S(14), head, cmdui::F_DISPLAY, 12, l.note.Level() >= LEVEL_WARN || (l.note.flags & F_GOOD) ? col : cmdui::TEXT, 255,
				cmdui::AL_LEFT, 1.2f, true, true, right - tx);
			char d[DETAIL_LEN];
			ui.Fit(d, sizeof(d), l.shown, cmdui::F_BODY_MED, 18, x1 - ui.S(10) - tx);
			ui.Text(tx, y + ui.S(33), d, cmdui::F_BODY_MED, 18, cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true);
			y += rowH;
		}
		if (hint && hint[0])
			ui.Text(x0, r.B() - ui.S(16), hint, cmdui::F_BODY_MED, 17, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true);
	}

	// The rows the history shows in a panel of height h.
	int HistoryRows(int h, bool hint) const { return MaxI(0, (int)((h - ui.S(34) - (hint ? ui.S(30) : ui.S(8))) / ui.S(52))); }
	int HistoryHeight(int rows) const { return (int)(ui.S(34) + rows * ui.S(52) + ui.S(30)); }

	// The Strategy window's NOTICES button on its bottom line, and the history over its body while open. Returns the button's rect.
	// The width that button takes from the line's right end, for the text beside it.
	float TabletW(const Feed& f, int lineH) const
	{
		char count[12] = "";
		if (f.unseen > 0)
			snprintf(count, sizeof(count), "%d", f.unseen > 99 ? 99 : f.unseen);
		const float h = fminf((float)lineH - 4, ui.S(26));
		const float cw = count[0] ? (float)ui.TextW(count, cmdui::F_MONO, 15) + ui.S(12) : 0;
		return fmaxf(h, (float)ui.TextW("N", cmdui::F_MONO, 15) + ui.S(12)) + ui.S(8) + (float)ui.TextW("NOTICES", cmdui::F_DISPLAY, 12, 1.2f) + ui.S(24)
			+ (cw > 0 ? cw + ui.S(6) : 0);
	}
	Rect Tablet(const Feed& f, const Rect& body, const Rect& line, bool open, int& first, float now)
	{
		char count[12] = "";
		if (f.unseen > 0)
			snprintf(count, sizeof(count), "%d", f.unseen > 99 ? 99 : f.unseen);
		const float h = fminf((float)line.h - 4, ui.S(26));
		const float labelW = (float)ui.TextW("NOTICES", cmdui::F_DISPLAY, 12, 1.2f);
		const float cw = count[0] ? (float)ui.TextW(count, cmdui::F_MONO, 15) + ui.S(12) : 0;
		const float keyW = fmaxf(h, (float)ui.TextW("N", cmdui::F_MONO, 15) + ui.S(12));
		const float w = keyW + ui.S(8) + labelW + ui.S(12) + (cw > 0 ? cw + ui.S(6) : 0);
		const float x = line.R() - w - ui.S(12), y = line.y + (line.h - h) / 2;
		kit.Keycap(x, y, "N", h / ui.Scale(), open ? cmdui::ST_SEL : cmdui::ST_NORMAL, 15);
		ui.Text(x + keyW + ui.S(8), y + h / 2, "NOTICES", cmdui::F_DISPLAY, 12, open ? cmdui::PURPLE : cmdui::TEXT, 255, cmdui::AL_LEFT, 1.2f, true);
		if (cw > 0)
		{
			const float bx = x + keyW + ui.S(8) + labelW + ui.S(10);
			kit.Slab(bx, y + ui.S(3), cw, h - ui.S(6), 4, cmdui::ORANGE, 255);
			ui.Text(bx + cw / 2, y + h / 2, count, cmdui::F_MONO, 15, cmdui::ON_ORANGE, 255, cmdui::AL_CENTRE, 0, true, false);
		}
		if (open)
		{
			kit.Slab((float)body.x, (float)body.y, (float)body.w, (float)body.h, 0, cmdui::VOIDC, 250);
			const Rect r = MakeRect(body.x + 2, body.y + 2, body.w - 4, body.h - 4);
			first = ClampI(first, 0, MaxI(0, f.nHist - HistoryRows(r.h, true)));
			History(f, r, now, first, "Up, Down or the wheel scroll  -  N or ESC: back to the tab", false);
		}
		return MakeRect((int)x, (int)y, (int)w, (int)h);
	}

	// The status panel's height.
	float StatusH(const Status& s) const
	{
		int alerts = 0;
		alerts += s.vote > 0, alerts += s.mutiny > 0, alerts += (s.flags & (S_NO_BARRACKS | S_NO_CREDITS)) != 0, alerts += s.holdUs >= 0,
			alerts += s.holdThem >= 0;
		const int rows = 4 + ((s.flags & S_TICKETS) ? 1 : 0) + alerts;
		return ui.S(44) + rows * ui.S(30) + ui.S(10);
	}

	// The side's status at the left, on the command slab: the commander, the credits, the zones and refineries as segments, the tickets,
	// and what wants the side. (The design's SITUATION panel, held on TAB, and its objective chips come with the HUD clusters.)
	int StatusPanel(const Status& s, int x, int y, int w)
	{
		const cmdui::Rgb us = cmdui::SideCol(s.side), them = cmdui::SideCol(3 - s.side);
		const float rowH = ui.S(30);
		const float h = StatusH(s);
		kit.Panel((float)x, (float)y, (float)w, h, 14, cmdui::PANEL_A, true, true, false);
		const float x0 = x + ui.S(18), x1 = x + w - ui.S(18);
		float cy = y + ui.S(22);
		kit.Caption(x0, cy, "COMMANDER", x1, nullptr, cmdui::PURPLE, 12);
		char name[NAME_LEN + 8];
		if (!s.commander[0])
			Copy(name, sizeof(name), "(empty)");
		else
			snprintf(name, sizeof(name), "%s%s", s.commander, (s.flags & S_YOU_COMMAND) ? "  (YOU)" : "");
		cy += ui.S(28);
		ui.Text(x0, cy, name, cmdui::F_BODY_BOLD, 21, (s.flags & S_YOU_COMMAND) ? cmdui::ORANGE : (s.commander[0] ? cmdui::TEXT : cmdui::MUTED), 255,
			cmdui::AL_LEFT, 0, true, true, x1 - x0);
		cy += rowH;
		char v[48];
		snprintf(v, sizeof(v), "%d", s.pool);
		ui.Text(x0, cy, "CREDITS", cmdui::F_DISPLAY, 12, cmdui::MUTED, 255, cmdui::AL_LEFT, 1.2f, true);
		ui.Text(x1, cy, v, cmdui::F_MONO, 20, cmdui::GOOD, 255, cmdui::AL_RIGHT, 0, true);
		auto cells = [&](const char* label, int a, int b, int all) {
			cy += rowH;
			char t[24];
			snprintf(t, sizeof(t), "%d - %d", a, b);
			ui.Text(x0, cy - ui.S(5), label, cmdui::F_DISPLAY, 12, cmdui::MUTED, 255, cmdui::AL_LEFT, 1.2f, true);
			ui.Text(x1, cy - ui.S(5), t, cmdui::F_MONO, 17, cmdui::TEXT, 255, cmdui::AL_RIGHT, 0, true);
			const int n = all > 0 ? all : 1;
			const float cw = (x1 - x0) / n;
			for (int k = 0; k < n; k++)
			{
				const cmdui::Rgb c = k < a ? us : (k >= n - b ? them : cmdui::LINE);
				ui.Rect(x0 + k * cw, cy + ui.S(7), cw - fmaxf(1, ui.S(2)), ui.S(4), c, k < a || k >= n - b ? 240 : 200);
			}
		};
		cells("ZONES", s.zonesUs, s.zonesThem, s.zones);
		cells("REFINERIES", s.nodesUs, s.nodesThem, s.nodes);
		if (s.flags & S_TICKETS)
		{
			cy += rowH;
			snprintf(v, sizeof(v), "%d", s.tickets);
			ui.Text(x0, cy, "TICKETS", cmdui::F_DISPLAY, 12, cmdui::MUTED, 255, cmdui::AL_LEFT, 1.2f, true);
			ui.Text(x1, cy, v, cmdui::F_MONO, 20, cmdui::TEXT, 255, cmdui::AL_RIGHT, 0, true);
		}
		auto alert = [&](const char* t, cmdui::Rgb c) {
			cy += rowH;
			ui.Rect(x0 - ui.S(8), cy - ui.S(9), ui.S(3), ui.S(18), c, 255);
			ui.Text(x0, cy, t, cmdui::F_DISPLAY, 12, c, 255, cmdui::AL_LEFT, 1.2f, true, true, x1 - x0);
		};
		if (s.vote > 0)
			snprintf(v, sizeof(v), "COMMANDER VOTE  %ds", s.vote), alert(v, cmdui::WARN);
		if (s.mutiny > 0)
			snprintf(v, sizeof(v), "MUTINY VOTE  %ds", s.mutiny), alert(v, cmdui::BAD);
		if (s.flags & S_NO_BARRACKS)
			alert("NO BARRACKS: NOBODY RESPAWNS", cmdui::BAD);
		else if (s.flags & S_NO_CREDITS)
			alert(s.flags & S_NO_SUPPLIES ? "NO SUPPLIES: NOBODY RESPAWNS" : "NO CREDITS: NOBODY RESPAWNS", cmdui::BAD);
		if (s.holdUs >= 0)
			snprintf(v, sizeof(v), "TOTAL VICTORY IN %d:%02d", s.holdUs / 60, s.holdUs % 60), alert(v, cmdui::GOOD);
		if (s.holdThem >= 0)
			snprintf(v, sizeof(v), "ENEMY VICTORY IN %d:%02d", s.holdThem / 60, s.holdThem % 60), alert(v, cmdui::BAD);
		return (int)h;
	}
};
} // namespace h9note
