// ---- H9 match modes: the bar at the top, the respawn wave and the objectives' marks in the UI v2 look (cl_h9_match_ui 1) -----------------------
// What ts_matchmode and the mode plugins say, drawn with the command UI's pieces. Nothing here is new to say: the bar's words are the ones of the
// server's "tsm.bar" (ts_matchmode's bar_set) and "tsm.wave", the marks those of include\h9_marks.inc. ReadBar takes the words apart, so that each mode has
// its own figures where they are looked for: rounds won in Team Elimination, Siege and Mech Warrior, zones in Uplink, points and reinforcements in
// Assault, captures in Capture the Flag, the wave in Survival. What it does not know it shows as it came.
//
// WHO GETS IT (KindOf): every map the match mode plays on, h9_tdm_, a race (cl_h9_match_ui); and TS's own modes (deathmatch, a
// deathmatch map with mp_teamplay on, Capture the Briefcase) and the EntMod maps; all of it with h9_customvgui 1 alone. Never Roleplay or an adventure (their windows have cl_h9_arp_ui), and
// Strategy has its own (cl_h9_st_ui).
//
// Pure, as h9_cmdui.h: tests\render_match_v2.cpp draws it over the CPU rasteriser and checks the rule and the reading.
#pragma once

#include "h9_cmdui.h"
#include "h9_cmdui_kit.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace h9match
{
// ---- the rule ----------------------------------------------------------------------------------------------------------------------------------

// A level's own name in lower case: "maps/H9_UP_lift.bsp" -> "h9_up_lift".
inline void MapName(const char* level, char* out, size_t cap)
{
	const char* s = level ? level : "";
	for (const char* p = s; *p; p++)
		if (*p == '/' || *p == '\\')
			s = p + 1;
	size_t n = 0;
	for (; *s && *s != '.' && n + 1 < cap; s++)
		out[n++] = (char)tolower((unsigned char)*s);
	out[n] = 0;
}
inline bool Starts(const char* s, const char* with) { return 0 == strncmp(s, with, strlen(with)); }

// Strategy, Roleplay and the adventures: a look of their own. m: MapName's.
inline bool Other(const char* m) { return Starts(m, "h9_st_") || Starts(m, "rp_") || Starts(m, "tsrp_") || strstr(m, "_rp_") || strstr(m, "_tsrp_") || Starts(m, "adv_"); }

// said: the server's own word on whether the match mode plays on this map (H9Look), -1 while it has not said: a map's name decides then, as it does for the server.
inline bool Look(const char* level, int said)
{
	char m[64];
	MapName(level, m, sizeof(m));
	if (!m[0] || Other(m))
		return false;
	if (Starts(m, "h9_tdm_")) // TS's own team deathmatch, on a map made for it
		return true;
	if (said >= 0)
		return said != 0;
	if (Starts(m, "h9_dm_") || Starts(m, "h9_ctb_"))
		return false;
	return Starts(m, "h9_") || Starts(m, "tsm_");
}

// What kind of map this is for the look. race: the server sends a race's words; entmod: EntMod's tools are on there (its cvar in the server's info).
enum Kind
{
	K_NONE = 0, // one with a look of its own, or no map
	K_MATCH,
	K_RACE,
	K_ENTMOD, // EntMod's tools are on
	K_PLAIN	  // TS's own deathmatch, team deathmatch and Capture the Briefcase
};
inline Kind KindOf(const char* level, int said, bool race, bool entmod)
{
	char m[64];
	MapName(level, m, sizeof(m));
	if (!m[0] || Other(m))
		return K_NONE;
	if (strstr(m, "entmap")) // what EntMod itself goes by (h9_gate.cpp)
		return K_ENTMOD;
	if (race || Starts(m, "rc_") || Starts(m, "h9_rc_"))
		return K_RACE;
	if (Look(level, said))
		return K_MATCH;
	return entmod ? K_ENTMOD : K_PLAIN;
}

// "UPLINK  /  LIFT" for the side window: the mode by the map's name, and the map; the map alone where its name says no mode.
inline void Where(const char* level, char* out, size_t cap)
{
	static const struct
	{
		const char *pre, *mode;
	} k[] = {{"h9_te_", "TEAM ELIMINATION"}, {"h9_siege_", "SIEGE"}, {"h9_up_", "UPLINK"}, {"h9_as_", "ASSAULT"}, {"h9_ctf_", "CAPTURE THE FLAG"},
		{"h9_ws_", "WAVE SURVIVAL"}, {"h9_mw_", "MECH WARRIOR"}, {"h9_tdm_", "TEAM DEATHMATCH"}, {"ts_duel_", "DUEL"}};
	char m[64];
	MapName(level, m, sizeof(m));
	const char *mode = "", *map = m;
	for (const auto& e : k)
		if (Starts(m, e.pre))
			mode = e.mode, map = m + strlen(e.pre);
	snprintf(out, cap, "%s%s%s", mode, mode[0] ? "  /  " : "", map);
	for (char* c = out; *c; c++)
		*c = *c == '_' ? ' ' : (char)toupper((unsigned char)*c);
}
// A side's short name from its long one: "Middle Sea Republic" MSR, "Insurgents" INS.
inline void ShortName(const char* name, char* out, size_t cap)
{
	size_t n = 0;
	if ((name[0] == 't' || name[0] == 'T') && 0 == strncmp(name + 1, "he ", 3) && name[4]) // "the Middle Sea Republic" is MSR, as in the bar
		name += 4;
	const char* sp = strchr(name, ' ');
	const bool words = sp && sp[1];
	for (const char* c = name; *c && n + 1 < cap && n < (words ? 4u : 3u); c++)
		if (!words || (*c != ' ' && (c == name || c[-1] == ' ')))
			out[n++] = (char)toupper((unsigned char)*c);
	out[n] = 0;
}

// ---- the bar's words ---------------------------------------------------------------------------------------------------------------------------

struct Figure
{
	char name[24] = {};
	int v[2] = {0, 0};
};
struct Bar
{
	char head[40] = {};  // the tab on the top edge: "ROUND 2", "MATCH", "WARMUP"
	char say[96] = {};   // "SUDDEN DEATH", "STARTING IN 5", "WAVE 7", "MSR WINS"
	char foot[96] = {};  // "FIRST TO 5", "TYPE .ready"
	int clock = -1;      // the round's
	bool sided = false;  // tag[] and count[] are of this bar
	char tag[2][40] = {};
	char count[2][12] = {}; // the rounds each has won, or "1/2" ready; "" none
	Figure fig[3];
	int figs = 0;
	char other[96] = {}; // a second line that is none of these, as it came
};

inline void CopyTo(char* out, size_t cap, const char* s, size_t n)
{
	if (n > cap - 1)
		n = cap - 1;
	memcpy(out, s, n);
	out[n] = 0;
}
inline void Trim(char* s)
{
	size_t n = strlen(s), a = 0;
	while (n && s[n - 1] == ' ')
		s[--n] = 0;
	while (s[a] == ' ')
		a++;
	memmove(s, s + a, n - a + 1);
}
inline void Join(char* out, size_t cap, const char* s)
{
	const size_t n = strlen(out);
	if (s[0])
		snprintf(out + n, cap - n, "%s%s", n ? "  " : "", s);
}

const int PARTS = 6;
// The parts between " -- ", trimmed; the last takes the rest.
inline int Split(const char* line, char (*part)[96])
{
	int n = 0;
	while (n < PARTS)
	{
		const char* e = n < PARTS - 1 ? strstr(line, " -- ") : nullptr;
		CopyTo(part[n], 96, line, e ? (size_t)(e - line) : strlen(line));
		Trim(part[n]);
		if (part[n][0])
			n++;
		if (!e)
			break;
		line = e + 4;
	}
	return n;
}

// "ZONES 3 - 2", "POINTS 3 - 2  REINFORCEMENTS 40 - 38", "CAPTURES 1 - 0  (FIRST TO 3)": every figure of both sides, and what stands in brackets in
// foot. False, and nothing taken, for any other text.
inline bool ReadFigures(const char* s, Bar& b)
{
	Figure f[3];
	int n = 0;
	char foot[48] = {};
	while (*s)
	{
		while (*s == ' ')
			s++;
		if (!*s)
			break;
		if (*s == '(')
		{
			const char* e = strchr(s, ')');
			if (!n || !e)
				return false;
			CopyTo(foot, sizeof(foot), s + 1, (size_t)(e - s - 1));
			s = e + 1;
			continue;
		}
		const char* name = s;
		while (*s && !isdigit((unsigned char)*s))
			s++;
		if (!*s || s == name || n == 3)
			return false;
		CopyTo(f[n].name, sizeof(f[n].name), name, (size_t)(s - name));
		Trim(f[n].name);
		char* e = nullptr;
		f[n].v[0] = (int)strtol(s, &e, 10);
		if (0 != strncmp(e, " - ", 3) || !isdigit((unsigned char)e[3]))
			return false;
		f[n].v[1] = (int)strtol(e + 3, &e, 10);
		s = e;
		n++;
	}
	if (!n)
		return false;
	for (int i = 0; i < n; i++)
		b.fig[i] = f[i];
	b.figs = n;
	Join(b.foot, sizeof(b.foot), foot);
	return true;
}

inline bool IsCount(const char* s, size_t n)
{
	bool digit = false;
	for (size_t i = 0; i < n; i++)
		if (isdigit((unsigned char)s[i]))
			digit = true;
		else if (s[i] != '/')
			return false;
	return digit;
}
// "MSR 2" or, turned, "1 INS"; a side with no number is its tag alone.
inline bool ReadSide(const char* s, bool turned, char* tag, char* count)
{
	const char* sp = turned ? strchr(s, ' ') : strrchr(s, ' ');
	tag[0] = count[0] = 0;
	if (!sp)
	{
		CopyTo(tag, 40, s, strlen(s));
		return false;
	}
	const char* num = turned ? s : sp + 1;
	const size_t nl = turned ? (size_t)(sp - s) : strlen(sp + 1);
	if (!IsCount(num, nl))
	{
		CopyTo(tag, 40, s, strlen(s));
		return false;
	}
	CopyTo(count, 12, num, nl);
	if (turned)
		CopyTo(tag, 40, sp + 1, strlen(sp + 1));
	else
		CopyTo(tag, 40, s, (size_t)(sp - s));
	Trim(tag);
	return true;
}

// The server's text of the bar, "{t}" and "{s}" still in it, and what its clock says (-1 none).
inline Bar ReadBar(const char* text, int clock)
{
	Bar b;
	char first[192] = {}, second[192] = {};
	const char* nl = text ? strchr(text, '\n') : nullptr;
	CopyTo(first, sizeof(first), text ? text : "", nl ? (size_t)(nl - text) : strlen(text ? text : ""));
	if (nl)
		CopyTo(second, sizeof(second), nl + 1, strlen(nl + 1));
	char part[PARTS][96];

	int n = Split(first, part);
	for (int i = 0; i < n; i++)
	{
		char* p = part[i];
		if (0 == strcmp(p, "{t}"))
		{
			b.clock = clock;
			continue;
		}
		if (char* at = strstr(p, "{s}"))
		{
			char rest[96], num[96];
			snprintf(rest, sizeof(rest), "%s", at + 3);
			*at = 0;
			snprintf(num, sizeof(num), "%.60s%d%.20s", p, clock < 0 ? 0 : clock, rest);
			snprintf(p, 96, "%s", num);
		}
		if (ReadFigures(p, b))
			continue;
		const bool round = Starts(p, "ROUND ") && IsCount(p + 6, strlen(p + 6));
		if (i == 0 && (n > 1 || round || 0 == strcmp(p, "MATCH")) && strlen(p) < sizeof(b.head))
			snprintf(b.head, sizeof(b.head), "%s", p);
		else
			Join(b.say, sizeof(b.say), p);
	}

	n = Split(second, part);
	int at = 0;
	if (n > 0 && Starts(part[0], "TYPE "))
		Join(b.foot, sizeof(b.foot), part[at++]);
	Bar figs = b;
	if (n - at == 1 && ReadFigures(part[at], figs)) // a match that is one round: who won it, over the mode's own line
		b = figs;
	else if (n - at >= 2)
	{
		const bool ready = at > 0; // "TYPE .ready -- MSR 1/2 -- INS 0/2": both the same way round
		const bool one = ReadSide(part[at], false, b.tag[0], b.count[0]), two = ReadSide(part[at + 1], !ready, b.tag[1], b.count[1]);
		if (one == two && strlen(part[at]) < 40 && strlen(part[at + 1]) < 40)
		{
			b.sided = true;
			for (int i = at + 2; i < n; i++)
				Join(b.foot, sizeof(b.foot), part[i]);
		}
		else
			b.tag[0][0] = b.tag[1][0] = b.count[0][0] = b.count[1][0] = 0;
	}
	if (!b.sided && !(figs.figs && b.figs) && n - at > 0)
	{
		snprintf(b.other, sizeof(b.other), "%.95s", second);
		if (at)
			b.foot[0] = 0;
	}
	return b;
}

// The tags of a bar that has none ("MSR WINS" over the points) are the last ones said.
struct Tags
{
	char tag[2][40] = {};
	void Learn(Bar& b)
	{
		if (b.sided)
			memcpy(tag, b.tag, sizeof(tag));
		else if (b.figs && tag[0][0])
			memcpy(b.tag, tag, sizeof(tag)), b.sided = true;
	}
};

// "NEXT WAVE IN 12s -- 2 lives left", "WAVE IN 9s -- REINFORCE READY".
struct Wave
{
	char lead[48] = {}, rest[64] = {};
	int secs = -1;
};
inline bool ReadWave(const char* text, Wave& w)
{
	w = Wave();
	const char* in = text ? strstr(text, " IN ") : nullptr;
	if (!in || !isdigit((unsigned char)in[4]))
		return false;
	CopyTo(w.lead, sizeof(w.lead), text, (size_t)(in - text));
	char* e = nullptr;
	w.secs = (int)strtol(in + 4, &e, 10);
	if (*e != 's')
		return false;
	e++;
	if (0 == strncmp(e, " -- ", 4))
		snprintf(w.rest, sizeof(w.rest), "%s", e + 4);
	return true;
}

// ---- the marks ---------------------------------------------------------------------------------------------------------------------------------

struct Mark
{
	char label[8] = {};
	int owner = 0, state = 0, side = 0, pct = 0; // state: 0 quiet, 1 being taken by side, 2 contested
	bool Wide() const { return label[0] && label[1] && label[2]; }
};
// The sign of a mark that is a thing and not a place: the uplink, a flag, a pad. "" none.
inline const char* MarkIcon(const char* label)
{
	static const struct
	{
		const char *label, *icon;
	} k[] = {{"UPLINK", "radio"}, {"CARRIER", "radio"}, {"FLAG", "zone"}, {"CARRIED", "zone"}, {"DROPPED", "mark"}, {"BASE", "hq"}};
	for (const auto& e : k)
		if (0 == strcmp(label, e.label))
			return e.icon;
	return "";
}

// The sign of a notice, by the slot the plugin shows it in; "" none.
inline const char* NoticeIcon(const char* slot)
{
	static const struct
	{
		const char *slot, *icon;
	} k[] = {{"upl.", "radio"}, {"cf.", "zone"}, {"as.", "attack"}, {"tsm.plant", "blast"}, {"tsm.fuse", "blast"}, {"tsm.siege", "blast"}, {"tsm.alarm", "alert"},
		{"tsm.sudden", "skull"}, {"tsm.objective", "mark"}, {"tsm.spec", "eye"}, {"sur.", "skull"}};
	for (const auto& e : k)
		if (slot && Starts(slot, e.slot))
			return e.icon;
	return "";
}

// ---- drawing -----------------------------------------------------------------------------------------------------------------------------------

struct Painter
{
	cmdui::Ui& ui;
	cmdui::Kit kit;
	float ox = 0; // the player has moved the bar this far to the side
	explicit Painter(cmdui::Ui& u) : ui(u), kit(u) {}
	float Mid() const { return ui.G().Width() / 2.0f + ox; }

	static cmdui::Rgb Accent(int r, int g, int b)
	{
		if (r > 220 && g < 110)
			return cmdui::BAD;
		if (r > 220 && g > 160)
			return cmdui::WARN;
		return g > 180 && r < 120 ? cmdui::GOOD : cmdui::PURPLE;
	}
	float Pulse(float now) const { return 0.5f + 0.5f * sinf(now * 5.0f); }

	// ---- one mark in the row between the sides ----
	static constexpr float PIP_H = 26;
	float PipW(const Mark& m, bool many)
	{
		if (!m.Wide())
			return ui.S(many ? 22.0f : 30.0f);
		return ui.TextW(m.label, cmdui::F_DISPLAY, 11, 1) + ui.S(MarkIcon(m.label)[0] ? 36.0f : 16.0f);
	}
	void Pip(const Mark& m, float x, float y, float w, float now)
	{
		const cmdui::Rgb c = cmdui::SideCol(m.owner);
		const float h = ui.S(PIP_H);
		cmdui::Pt p[8];
		const int k = kit.Shape(p, x, y, w, h, 5, 5);
		if (m.state)
			ui.Glow(p, k, m.state == 2 ? cmdui::WARN : cmdui::SideCol(m.side), (int)(90 + 60 * Pulse(now)), ui.S(6));
		ui.Poly(p, k, m.owner ? c : cmdui::SURFACE, m.owner ? 70 : 220);
		ui.Outline(p, k, ui.Hair(), m.state == 2 ? cmdui::WARN : (m.owner ? c : cmdui::FAINT), 255);
		const cmdui::Rgb ink = m.owner ? cmdui::TEXT : cmdui::MUTED;
		if (m.Wide())
		{
			const char* icon = MarkIcon(m.label);
			if (icon[0])
				ui.Icon(icon, x + ui.S(7), y + ui.S(5), ui.S(16), m.owner ? c : cmdui::MUTED);
			ui.Text(x + ui.S(icon[0] ? 28.0f : 8.0f), y + h / 2, m.label, cmdui::F_DISPLAY, 11, ink, 255, cmdui::AL_LEFT, 1, true, false);
		}
		else
			ui.Text(x + w / 2, y + h / 2, m.label, cmdui::F_DISPLAY, m.label[1] || w < ui.S(26) ? 12.0f : 15.0f, ink, 255, cmdui::AL_CENTRE, 0, true, false);
		if (m.state && m.pct > 0)
		{
			ui.Rect(x, y + h + ui.S(2), w, ui.S(3), cmdui::LINE, 255);
			ui.Rect(x, y + h + ui.S(2), w * (m.pct > 100 ? 100 : m.pct) / 100.0f, ui.S(3), cmdui::SideCol(m.side), 255);
		}
	}

	// The row of them by itself, where the bar has no sides to stand it between. Returns the y under it.
	float Row(const Mark* marks, int num, float y, float now)
	{
		const bool many = num > 16;
		const float gap = ui.S(many ? 3.0f : 5.0f);
		float w = -gap;
		for (int i = 0; i < num; i++)
			w += PipW(marks[i], many) + gap;
		float x = ui.G().Width() / 2.0f - w / 2;
		for (int i = 0; i < num; i++)
		{
			const float pw = PipW(marks[i], many);
			Pip(marks[i], x, y, pw, now);
			x += pw + gap;
		}
		return y + ui.S(ROW_H);
	}
	static constexpr float ROW_H = 26 + 10;

	// ---- the bar ----
	// A strip under the bar: the words that want to be seen. Returns the y under it.
	float Strip(float y, const char* text, const char* icon, cmdui::Rgb c)
	{
		char fit[100];
		ui.Fit(fit, sizeof(fit), text, cmdui::F_DISPLAY, 15, ui.G().Width() * 0.7f, 1.5f);
		const float w = ui.TextW(fit, cmdui::F_DISPLAY, 15, 1.5f) + ui.S(66), h = ui.S(34), x = Mid() - w / 2;
		kit.SlabGlow(x, y, w, h, 8, c, 80, 7);
		kit.Slab(x, y, w, h, 8, cmdui::BG, 226);
		kit.Slab(x, y, w, h, 8, c, 46, &c, 255);
		ui.Icon(icon, x + ui.S(12), y + ui.S(6), ui.S(22), c);
		ui.Text(x + ui.S(42), y + h / 2, fit, cmdui::F_DISPLAY, 15, cmdui::TEXT, 255, cmdui::AL_LEFT, 1.5f, true);
		return y + h + ui.S(8);
	}
	void Tab(float cx, float y, const char* text, cmdui::Rgb c)
	{
		const float w = ui.TextW(text, cmdui::F_DISPLAY, 12, 2) + ui.S(24);
		kit.Slab(cx - w / 2, y - ui.S(10), w, ui.S(18), 5, cmdui::BG, 240, &cmdui::EDGE, 255);
		ui.Text(cx, y - ui.S(1), text, cmdui::F_DISPLAY, 12, c, 255, cmdui::AL_CENTRE, 2, true, false);
	}
	void Back(float x, float y, float w, float h, cmdui::Rgb accent)
	{
		kit.SlabGlow(x, y, w, h, 12, cmdui::PURPLE_DEEP, 60, 9);
		kit.Slab(x, y, w, h, 12, cmdui::BG, 214, &cmdui::EDGE, 230);
		ui.Grad(x + ui.S(12), y + 1, w - ui.S(24), 1, accent, 0, accent, 170, true);
	}

	// What a side's block says: the large number, what it counts where that is not the rounds, and the line under its tag.
	static void SideWords(const Bar& b, int s, char* big, size_t bigCap, const char*& of, char* sub, size_t subCap)
	{
		big[0] = sub[0] = 0, of = "";
		int f = 0;
		if (b.count[s][0])
			snprintf(big, bigCap, "%s", b.count[s]);
		else if (b.figs)
			snprintf(big, bigCap, "%d", b.fig[f].v[s]), of = b.fig[f].name, f++;
		for (; f < b.figs; f++)
		{
			const size_t n = strlen(sub);
			snprintf(sub + n, subCap - n, "%s%d %s", n ? "  /  " : "", b.fig[f].v[s], b.fig[f].name);
		}
	}

	// b: the words; own: the player's side, 0 none; accent: the bar's own colour. Returns the y under all of it; half: how far it reaches from the middle.
	float DrawBar(const Bar& b, const Mark* marks, int numMarks, int own, cmdui::Rgb accent, float now, float yAt, float* half = nullptr)
	{
		const float SW = (float)ui.G().Width(), cx = Mid(), y = yAt;
		char t[128];
		const bool urgent = b.clock >= 0 && b.clock <= 15;
		// words only: one slab with them (a warmup's reason, an idle server)
		if (!b.sided)
		{
			const char* top = b.say[0] ? b.say : b.head;
			char sub[200];
			snprintf(sub, sizeof(sub), "%s%s%s", b.other, b.other[0] && b.foot[0] ? "   " : "", b.foot);
			float w = fmaxf((float)ui.TextW(top, cmdui::F_DISPLAY, 20, 2), (float)ui.TextW(sub, cmdui::F_BODY, 20));
			if (b.clock >= 0)
				w += ui.S(70);
			w = fminf(SW - ui.S(16), fmaxf(ui.S(260), w + ui.S(56)));
			const float h = ui.S(sub[0] || b.clock >= 0 ? 66.0f : 46.0f), x = cx - w / 2;
			Back(x, y, w, h, accent);
			ui.Text(cx, y + ui.S(sub[0] || b.clock >= 0 ? 25.0f : 25.0f), top, cmdui::F_DISPLAY, 20, accent.r == cmdui::PURPLE.r && accent.b == cmdui::PURPLE.b ? cmdui::TEXT : accent, 255,
				cmdui::AL_CENTRE, 2, true, true, w - ui.S(24));
			if (b.clock >= 0)
				snprintf(t, sizeof(t), "%d:%02d%s%s", b.clock / 60, b.clock % 60, sub[0] ? "   " : "", sub);
			else
				snprintf(t, sizeof(t), "%s", sub);
			ui.Text(cx, y + ui.S(50), t, cmdui::F_BODY, 20, cmdui::MUTED, 255, cmdui::AL_CENTRE, 0, true, false, w - ui.S(24));
			if (b.head[0] && b.say[0])
				Tab(cx, y, b.head, cmdui::PURPLE);
			if (half)
				*half = w / 2;
			return y + h + ui.S(10);
		}

		// the middle: the marks over the clock, or the clock alone, or the words
		const bool many = numMarks > 16;
		const float gap = ui.S(many ? 3.0f : 5.0f);
		float pips = 0;
		for (int i = 0; i < numMarks; i++)
			pips += PipW(marks[i], many) + (i ? gap : 0);
		const bool row = numMarks > 0, wordsIn = !row && b.clock < 0 && b.say[0] != 0;
		float midW = fmaxf(pips, ui.S(130));
		char low[128];
		if (row)
		{
			low[0] = 0;
			if (b.clock >= 0)
				snprintf(low, sizeof(low), "%d:%02d%s", b.clock / 60, b.clock % 60, b.foot[0] ? "   " : "");
			snprintf(low + strlen(low), sizeof(low) - strlen(low), "%s", b.foot);
			midW = fmaxf(midW, (float)ui.TextW(low, cmdui::F_MONO, 22));
		}
		else
		{
			snprintf(low, sizeof(low), "%s", b.foot);
			midW = fmaxf(midW, (float)ui.TextW(low, cmdui::F_DISPLAY, 11, 1));
			if (wordsIn)
				midW = fmaxf(midW, (float)ui.TextW(b.say, cmdui::F_DISPLAY, 18, 1.5f));
		}

		// the sides, both as wide as the wider needs
		char big[2][16], sub[2][80];
		const char* of[2];
		float textW = 0, bigW = 0;
		bool anySub = false;
		for (int s = 0; s < 2; s++)
		{
			SideWords(b, s, big[s], sizeof(big[s]), of[s], sub[s], sizeof(sub[s]));
			textW = fmaxf(textW, fmaxf((float)ui.TextW(b.tag[s], cmdui::F_DISPLAY, 22, 1.5f), (float)ui.TextW(sub[s], cmdui::F_BODY, 17)));
			bigW = fmaxf(bigW, fmaxf((float)ui.TextW(big[s], cmdui::F_MONO, 40), (float)ui.TextW(of[s], cmdui::F_DISPLAY, 9, 1)));
			anySub = anySub || sub[s][0];
		}
		const float room = (SW - ui.S(16) - midW - ui.S(40)) / 2 - bigW - ui.S(48);
		textW = fmaxf(ui.S(60), fminf(textW, room));
		const float block = ui.S(22) + textW + (bigW > 0 ? ui.S(18) + bigW : 0), H = ui.S(row ? 72.0f : 58.0f), W = 2 * block + midW + ui.S(40), x = cx - W / 2;
		Back(x, y, W, H, accent);
		for (int s = 0; s < 2; s++)
		{
			const cmdui::Rgb c = cmdui::SideCol(s + 1);
			const bool L = s == 0;
			const int al = L ? cmdui::AL_LEFT : cmdui::AL_RIGHT;
			const float ex = L ? x + ui.S(22) : x + W - ui.S(22);
			if (own == s + 1) // his own side is lit
				ui.Grad(L ? x + ui.S(6) : x + W - block, y + ui.S(3), block - ui.S(6), H - ui.S(6), c, L ? 70 : 8, c, L ? 8 : 70, true);
			ui.Rect(L ? x + 1 : x + W - ui.S(5) - 1, L ? y + ui.S(12) : y + 1, ui.S(5), H - ui.S(13), c, 255);
			char tag[48];
			const float ts = anySub ? 18.0f : 22.0f;
			ui.Fit(tag, sizeof(tag), b.tag[s], cmdui::F_DISPLAY, ts, textW + 1, 1.5f);
			ui.Text(ex, y + H / 2 - (anySub ? ui.S(10) : 0), tag, cmdui::F_DISPLAY, ts, c, 255, al, 1.5f, true);
			if (sub[s][0])
			{
				char fit[84];
				ui.Fit(fit, sizeof(fit), sub[s], cmdui::F_BODY, 17, textW + 1);
				ui.Text(ex, y + H / 2 + ui.S(13), fit, cmdui::F_BODY, 17, cmdui::MUTED, 255, al, 0, true, false);
			}
			if (big[s][0])
			{
				const float nx = L ? x + block - bigW / 2 : x + W - block + bigW / 2;
				ui.Text(nx, y + H / 2 - (of[s][0] ? ui.S(6) : 0), big[s], cmdui::F_MONO, of[s][0] ? 36.0f : 40.0f, cmdui::TEXT, 255, cmdui::AL_CENTRE, 0, true);
				if (of[s][0])
					ui.Text(nx, y + H / 2 + ui.S(18), of[s], cmdui::F_DISPLAY, 9, cmdui::MUTED, 255, cmdui::AL_CENTRE, 1, true, false);
			}
		}
		const cmdui::Rgb tc = urgent ? cmdui::BAD : cmdui::TEXT;
		if (row)
		{
			float px = cx - pips / 2;
			for (int i = 0; i < numMarks; i++)
			{
				const float w = PipW(marks[i], many);
				Pip(marks[i], px, y + ui.S(11), w, now);
				px += w + gap;
			}
			ui.Text(cx, y + H - ui.S(15), low, cmdui::F_MONO, 22, urgent ? cmdui::BAD : cmdui::TEXT, 255, cmdui::AL_CENTRE, 0, true, false);
		}
		else
		{
			const float my = y + (low[0] ? ui.S(27) : H / 2 + ui.S(b.head[0] ? 3.0f : 0.0f));
			if (b.clock >= 0)
			{
				snprintf(t, sizeof(t), "%d:%02d", b.clock / 60, b.clock % 60);
				ui.Text(cx, my, t, cmdui::F_MONO, 32, tc, 255, cmdui::AL_CENTRE, 0, true);
			}
			else if (wordsIn)
				ui.Text(cx, my, b.say, cmdui::F_DISPLAY, 18, accent.r == cmdui::PURPLE.r && accent.b == cmdui::PURPLE.b ? cmdui::TEXT : accent, 255, cmdui::AL_CENTRE, 1.5f, true);
			if (low[0])
				ui.Text(cx, y + ui.S(48), low, cmdui::F_DISPLAY, 11, cmdui::MUTED, 255, cmdui::AL_CENTRE, 1, true, false);
		}
		if (b.head[0])
			Tab(cx, y, b.head, cmdui::PURPLE);
		if (half)
			*half = W / 2;
		float end = y + H + ui.S(10);
		if (b.say[0] && !wordsIn)
			end = Strip(end, b.say, Starts(b.say, "SUDDEN") ? "skull" : "clock", Starts(b.say, "SUDDEN") ? cmdui::BAD : (accent.r == cmdui::PURPLE.r ? cmdui::ORANGE : accent));
		return end;
	}

	// The next wave: its clock, what a player has left, and how much of the wait is over (period: the longest the clock has been, 0 not known).
	float DrawWave(const Wave& w, float y, int period)
	{
		const float cx = Mid();
		char t[16];
		snprintf(t, sizeof(t), "%d:%02d", w.secs / 60, w.secs % 60);
		const float cw = fmaxf(ui.S(300), fmaxf(ui.TextW(w.lead, cmdui::F_DISPLAY, 14, 1.5f) + ui.S(58 + 80), ui.TextW(w.rest, cmdui::F_BODY, 19) + ui.S(58))), ch = ui.S(w.rest[0] ? 62.0f : 38.0f);
		const float x = cx - cw / 2;
		kit.Slab(x, y, cw, ch, 8, cmdui::BG, 224, &cmdui::EDGE, 230);
		ui.Icon("spawn", x + ui.S(12), y + ui.S(8), ui.S(22), cmdui::WARN);
		ui.Text(x + ui.S(44), y + ui.S(19), w.lead, cmdui::F_DISPLAY, 14, cmdui::TEXT, 255, cmdui::AL_LEFT, 1.5f, true, false);
		ui.Text(x + cw - ui.S(14), y + ui.S(19), t, cmdui::F_MONO, 24, cmdui::WARN, 255, cmdui::AL_RIGHT, 0, true, false);
		if (w.rest[0])
			ui.Text(x + ui.S(44), y + ui.S(43), w.rest, cmdui::F_BODY, 19, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true, false);
		if (period > 0)
			kit.SegBar(x + ui.S(8), y + ch - ui.S(5), cw - ui.S(16), fmaxf(1, ui.S(2)), (float)w.secs / period, cmdui::WARN, cmdui::LINE, 6, 2);
		return y + ch + ui.S(8);
	}

	// ---- a mark over the world ----
	// Half its width and half its height with everything round it, so that it stays on the screen.
	float MarkHalfW(const Mark& m, bool inView)
	{
		if (!m.Wide())
			return ui.S(inView ? 24.0f : 19.0f);
		return (ui.TextW(m.label, cmdui::F_DISPLAY, 12, 1) + ui.S(MarkIcon(m.label)[0] ? 42.0f : 20.0f)) / 2 + ui.S(4);
	}
	void WorldMark(const Mark& m, float cx, float cy, bool inView, float now)
	{
		const int a = inView ? 255 : 190;
		const bool fight = m.state == 2;
		const cmdui::Rgb c = fight && Pulse(now) > 0.5f ? cmdui::WARN : cmdui::SideCol(m.owner), taker = cmdui::SideCol(m.side);
		if (!m.Wide())
		{
			const float r = ui.S(inView ? 17.0f : 13.0f);
			cmdui::Pt p[4] = {{cx, cy - r}, {cx + r, cy}, {cx, cy + r}, {cx - r, cy}};
			ui.Glow(p, 4, c, 50 * a / 255, ui.S(6));
			ui.Poly(p, 4, cmdui::VOIDC, 205 * a / 255);
			ui.Outline(p, 4, fmaxf(1.5f, ui.S(2)), c, a);
			ui.Text(cx, cy, m.label, cmdui::F_DISPLAY, m.label[1] ? 10.0f : (inView ? 13.0f : 11.0f), m.owner ? c : cmdui::TEXT, a, cmdui::AL_CENTRE, 0, true, true);
			if (m.state)
			{
				const float rr = r + ui.S(5), w = fmaxf(2, ui.S(3));
				ui.Arc(cx, cy, rr, 0, 360, w, fight ? cmdui::WARN : cmdui::LINE, (fight ? 120 : 200) * a / 255);
				if (m.pct > 0)
					ui.Arc(cx, cy, rr, -90, -90 + 3.6f * (m.pct > 100 ? 100 : m.pct), w, taker, a);
			}
			return;
		}
		const char* icon = MarkIcon(m.label);
		const float w = 2 * (MarkHalfW(m, inView) - ui.S(4)), h = ui.S(26), x = cx - w / 2, y = cy - h / 2;
		kit.SlabGlow(x, y, w, h, 6, c, 46 * a / 255, 6);
		kit.Slab(x, y, w, h, 6, cmdui::VOIDC, 212 * a / 255, &c, a);
		if (icon[0])
			ui.Icon(icon, x + ui.S(8), y + ui.S(4), ui.S(18), c, a);
		ui.Text(x + ui.S(icon[0] ? 32.0f : 10.0f), cy, m.label, cmdui::F_DISPLAY, 12, cmdui::TEXT, a, cmdui::AL_LEFT, 1, true, true);
		if (m.state && m.pct > 0)
			kit.SegBar(x, y + h + ui.S(3), w, fmaxf(3, ui.S(4)), m.pct / 100.0f, taker, cmdui::LINE, 5, 1, a);
	}
};
} // namespace h9match
// ---- end H9 match modes ------------------------------------------------------------------------------------------------------------------------
