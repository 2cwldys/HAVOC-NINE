// ---- H9 EntMod maps in the UI v2 look (cl_h9_entmod_ui 1): what EntMod says of the entity looked at ----------------------------------------------
// EntMod has no menus: its tools are typed or bound commands, and it answers with lines. Two of them print about an entity in the corner of the screen:
//   entmod_lookingat   Looking at 'func_wall' '0' / MODEL:'*12'('5') '14' FLAGS: 0 DEADFLAG: 0 / X: '1' Y: '2' Z: '3' / Movetype: 7 Solid: 4 / Mins: ... / Maxs: ...
//   entmod_keys        Classname: func_wall, then for every key  Key: k \n Value: v
// (EntMod4\src\EntMod4\admintools.cpp). Here the same lines are one card: the class, then a row each. Read takes a line apart; a line it does not know is
// left to the engine's own corner, as it was. The console has them all, whatever the card shows.
//
// Pure, as h9_cmdui.h: tests\render_match_v2.cpp checks the reading and draws it.
#pragma once

#include "h9_cmdui.h"
#include "h9_cmdui_kit.h"

#include <stdio.h>
#include <string.h>

namespace h9entmod
{
constexpr float HOLD = 10.0f, FADE = 0.4f; // seconds the card stays after its last line
constexpr const char* CHAT_PREFIX = "[Ent Mod] "; // before every chat line of EntMod's

struct Card
{
	enum
	{
		ROWS = 14
	};
	struct Row
	{
		char cap[32];
		char value[112];
	};
	char title[96] = {};
	Row row[ROWS];
	int rows = 0, more = 0; // more: rows there was no room for
	float at = -1000;       // when the last line came

	bool Shown(float now) const { return title[0] && now >= at - 0.5f && now - at < HOLD; }
	void Open(const char* t, size_t n, float now)
	{
		if (n > sizeof(title) - 1)
			n = sizeof(title) - 1;
		memcpy(title, t, n);
		title[n] = 0;
		rows = more = 0, at = now;
	}
	void Add(const char* cap, const char* value, float now)
	{
		at = now;
		if (rows == ROWS)
		{
			more++;
			return;
		}
		snprintf(row[rows].cap, sizeof(row[rows].cap), "%s", cap);
		snprintf(row[rows].value, sizeof(row[rows].value), "%s", value);
		rows++;
	}
};

inline bool Starts(const char* s, const char* with) { return 0 == strncmp(s, with, strlen(with)); }
// a copy without the line's end
inline void Bare(char* out, size_t cap, const char* s)
{
	snprintf(out, cap, "%s", s);
	for (size_t n = strlen(out); n && (out[n - 1] == '\n' || out[n - 1] == '\r' || out[n - 1] == ' ');)
		out[--n] = 0;
}

// One of EntMod's lines about an entity: into the card. False for any other text, and for a row with no card open.
inline bool Read(Card& c, const char* text, float now)
{
	char s[256], a[112], b[112];
	Bare(s, sizeof(s), text ? text : "");
	if (Starts(s, "Looking at '"))
	{
		const char *name = s + 12, *end = strchr(name, '\'');
		if (!end)
			return false;
		c.Open(name, (size_t)(end - name), now);
		if (sscanf(end, "' '%100[^']'", a) == 1)
			c.Add("HEALTH", a, now);
		return true;
	}
	if (Starts(s, "Classname: "))
	{
		c.Open(s + 11, strlen(s + 11), now);
		return true;
	}
	if (!c.Shown(now)) // only what follows one of those two
		return false;
	if (Starts(s, "MODEL:'"))
	{
		char *name = s + 7, *end = strstr(name, "'("), *flags = strstr(s, " FLAGS: ");
		if (!end)
			return false;
		*end = 0;
		c.Add("MODEL", name[0] ? name : "-", now);
		int number = 0, f = 0, dead = 0;
		if (sscanf(end + 1, "('%*[^']') '%d'", &number) == 1)
		{
			snprintf(a, sizeof(a), "%d", number);
			c.Add("MODEL INDEX", a, now);
		}
		if (flags && sscanf(flags, " FLAGS: %d DEADFLAG: %d", &f, &dead) == 2)
		{
			snprintf(a, sizeof(a), "%d", f), c.Add("FLAGS", a, now);
			snprintf(a, sizeof(a), "%d", dead), c.Add("DEADFLAG", a, now);
		}
		return true;
	}
	int x, y, z;
	if (sscanf(s, "X: '%d' Y: '%d' Z: '%d'", &x, &y, &z) == 3)
	{
		snprintf(a, sizeof(a), "%d  %d  %d", x, y, z);
		c.Add("X  Y  Z", a, now);
		return true;
	}
	if (sscanf(s, "Movetype: %d Solid: %d", &x, &y) == 2)
	{
		snprintf(a, sizeof(a), "%d", x), c.Add("MOVETYPE", a, now);
		snprintf(a, sizeof(a), "%d", y), c.Add("SOLID", a, now);
		return true;
	}
	float v[3];
	for (int i = 0; i < 2; i++)
		if (sscanf(s, i ? "Maxs: %f %f %f" : "Mins: %f %f %f", &v[0], &v[1], &v[2]) == 3)
		{
			snprintf(a, sizeof(a), "%g  %g  %g", v[0], v[1], v[2]);
			c.Add(i ? "MAXS" : "MINS", a, now);
			return true;
		}
	if (Starts(s, "Key: "))
	{
		char* value = strstr(s, "\nValue:") /* Bare took the space of an empty one */;
		if (!value)
			return false;
		*value++ = 0;
		Bare(a, sizeof(a), s + 5);
		value += 6; // "Value:"
		Bare(b, sizeof(b), *value == ' ' ? value + 1 : value);
		c.Add(a, b[0] ? b : "-", now);
		return true;
	}
	return false;
}

// The card's top left at x, y. Returns the y under it.
inline float Draw(cmdui::Ui& ui, const Card& c, float x, float y, float now)
{
	cmdui::Kit kit(ui);
	const float left = HOLD - (now - c.at), rowH = ui.S(28), pad = ui.S(16), most = ui.G().Width() * 0.42f;
	float capW = 0, valW = 0;
	for (int i = 0; i < c.rows; i++)
	{
		capW = fmaxf(capW, (float)ui.TextW(c.row[i].cap, cmdui::F_BODY_BOLD, 19));
		valW = fmaxf(valW, (float)ui.TextW(c.row[i].value, cmdui::F_MONO, 19));
	}
	capW = fminf(capW, ui.S(190));
	const float w = fminf(most, fmaxf(ui.S(330), fmaxf(ui.TextW(c.title, cmdui::F_BODY_BOLD, 25) + ui.S(48), capW + valW + ui.S(24)) + 2 * pad));
	const float h = ui.S(58) + c.rows * rowH + (c.more ? rowH : 0) + ui.S(10);
	ui.Fade(left < FADE ? left / FADE : 1);
	kit.SlabGlow(x, y, w, h, 12, cmdui::PURPLE_DEEP, 50, 8);
	kit.Slab(x, y, w, h, 12, cmdui::BG, 222, &cmdui::EDGE, 230);
	ui.Icon("mark", x + pad, y + ui.S(14), ui.S(24), cmdui::ORANGE);
	char fit[128];
	ui.Fit(fit, sizeof(fit), c.title, cmdui::F_BODY_BOLD, 25, w - 2 * pad - ui.S(34));
	ui.Text(x + pad + ui.S(34), y + ui.S(27), fit, cmdui::F_BODY_BOLD, 25, cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true);
	ui.Rect(x + 1, y + ui.S(50), w - 2, 1, cmdui::LINE, 255);
	ui.Rect(x + 1, y + ui.S(50), ui.S(18), 1, cmdui::ORANGE, 220);
	float ry = y + ui.S(56);
	for (int i = 0; i < c.rows; i++, ry += rowH)
	{
		if (i & 1)
			ui.Rect(x + ui.S(6), ry, w - ui.S(12), rowH, cmdui::SURFACE, ui.Ground(170));
		ui.Fit(fit, sizeof(fit), c.row[i].cap, cmdui::F_BODY_BOLD, 19, capW + 1);
		ui.Text(x + pad, ry + rowH / 2, fit, cmdui::F_BODY_BOLD, 19, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true, false);
		ui.Fit(fit, sizeof(fit), c.row[i].value, cmdui::F_MONO, 19, w - 2 * pad - capW - ui.S(20));
		ui.Text(x + w - pad, ry + rowH / 2, fit, cmdui::F_MONO, 19, cmdui::TEXT, 255, cmdui::AL_RIGHT, 0, true, false);
	}
	if (c.more)
	{
		snprintf(fit, sizeof(fit), "%d more in the console", c.more);
		ui.Text(x + pad, ry + rowH / 2, fit, cmdui::F_BODY, 18, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true, false);
	}
	ui.Fade(1);
	return y + h;
}
} // namespace h9entmod
// ---- end H9 EntMod maps ------------------------------------------------------------------------------------------------------------------------
