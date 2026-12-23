// ---- H9 Strategy: the vote strip in the UI v2 look (cl_h9_st_ui 1) ---------------------------------------------------------------------------
// A side's commander vote or mutiny as one strip under the objective cluster (preview ui_v2\02_hud_vehicle_chat_vote): what is voted on, the
// time left, and F1 to F4 for the answers. No window opens and no number key is taken.
//
// ts_strategy.sma sends it once a second to a game whose _h9stn says 2, as an H9StNote message:
//   OP_VOTE   byte 9, byte kind (0 none, 1 standing for it, 2 the vote, 3 the draft, 4 a mutiny), byte flags (1 he may stand, 2 he stands),
//             short seconds left, byte yes, byte no, byte his answer (1 yes, 2 no), string who it is about, byte candidates in all,
//             byte candidates here (0 to 4), then for each: short user id (0 the AI commander), byte votes, byte 1 his choice, string name
// An answer goes back as "st_vote_for <user id>", "st_volunteer" or "st_mutiny_say <1|2>".
//
// Pure, as h9_cmdui.h: tests\render_vehhud_v2.cpp draws it and reads its message back. h9_sthud.cpp is the engine's part.
#pragma once

#include "h9_cmdui.h"
#include "h9_cmdui_kit.h"
#include "h9_stnote_calc.h"

namespace h9vote
{
const int OP_VOTE = 9;
const int KEYS = 4;
const float STALE = 2.5f; // seconds without a message before the strip goes
enum { K_NONE, K_STAND, K_VOTE, K_DRAFT, K_MUTINY };

struct Cand
{
	int userid = 0, votes = 0;
	bool mine = false;
	char name[32] = {};
};
struct Vote
{
	int kind = K_NONE;
	bool mayStand = false, stands = false;
	int left = 0, yes = 0, no = 0, mine = 0, total = 0, num = 0;
	char who[32] = {};
	Cand c[KEYS];
	float at = -100.0f;
	bool Shown(float now) const { return kind != K_NONE && now >= at && now - at < STALE; }
};

inline bool Parse(const void* buf, int size, Vote& io)
{
	if (!buf || size <= 0 || size > h9note::MSG_MAX)
		return false;
	h9note::Reader r(buf, size);
	if (r.Byte() != OP_VOTE)
		return false;
	Vote v;
	v.kind = r.Byte();
	if (!r.ok || v.kind > K_MUTINY)
		return false;
	if (v.kind != K_NONE)
	{
		const int f = r.Byte();
		v.mayStand = (f & 1) != 0, v.stands = (f & 2) != 0;
		v.left = r.Byte();
		v.left |= r.Byte() << 8;
		v.yes = r.Byte(), v.no = r.Byte(), v.mine = r.Byte();
		r.Str(v.who, sizeof(v.who));
		v.total = r.Byte(), v.num = r.Byte();
		if (!r.ok || v.num > KEYS || v.left > 32767)
			return false;
		for (int i = 0; i < v.num; i++)
		{
			v.c[i].userid = r.Byte();
			v.c[i].userid |= r.Byte() << 8;
			v.c[i].votes = r.Byte(), v.c[i].mine = r.Byte() != 0;
			r.Str(v.c[i].name, sizeof(v.c[i].name));
		}
		if (!r.ok)
			return false;
	}
	io = v;
	return true;
}

// What F<i + 1> does; the last key is his own standing while he may.
struct Option
{
	char cmd[32] = {};
	char label[40] = {};
	int votes = -1;
	bool mine = false;
	int tone = 0; // 1 yes, 2 no
	int userid = -1;
};
inline int Options(const Vote& v, Option* o)
{
	int n = 0;
	if (v.kind == K_MUTINY)
	{
		for (int i = 1; i <= 2; i++, n++)
		{
			o[n] = Option();
			snprintf(o[n].cmd, sizeof(o[n].cmd), "st_mutiny_say %d", i);
			snprintf(o[n].label, sizeof(o[n].label), i == 1 ? "YES" : "NO");
			o[n].votes = i == 1 ? v.yes : v.no, o[n].mine = v.mine == i, o[n].tone = i;
		}
		return n;
	}
	const bool stand = v.mayStand && v.kind != K_DRAFT;
	const int room = KEYS - (stand ? 1 : 0);
	for (int i = 0; i < v.num && n < room; i++, n++)
	{
		// the AI commander comes last of those sent: it keeps its place when the last key is for standing
		const Cand& c = n == room - 1 && v.num > room && v.c[v.num - 1].userid == 0 ? v.c[v.num - 1] : v.c[i];
		o[n] = Option();
		snprintf(o[n].cmd, sizeof(o[n].cmd), "st_vote_for %d", c.userid);
		snprintf(o[n].label, sizeof(o[n].label), "%s", c.name);
		o[n].votes = c.votes, o[n].mine = c.mine, o[n].userid = c.userid;
	}
	if (stand)
	{
		o[n] = Option();
		snprintf(o[n].cmd, sizeof(o[n].cmd), "st_volunteer");
		snprintf(o[n].label, sizeof(o[n].label), "stand myself");
		n++;
	}
	return n;
}

struct Painter
{
	cmdui::Ui& ui;
	cmdui::Kit kit;
	explicit Painter(cmdui::Ui& u) : ui(u), kit(u) {}

	// y: its top, in pixels; returns the y under it
	float Draw(const Vote& v, float now, float y)
	{
		const float cx = ui.G().Width() / 2.0f, maxW = ui.G().Width() - ui.S(24);
		char title[80], clock[12], foot[64];
		const int left = (int)fmaxf(0.0f, v.left - (now - v.at));
		snprintf(clock, sizeof(clock), "%d:%02d", left / 60, left % 60);
		if (v.kind == K_MUTINY)
			snprintf(title, sizeof(title), "Vote out Cmdr %s?", v.who);
		else
			snprintf(title, sizeof(title), "%s", v.kind == K_STAND ? "New commander: who stands?" : (v.kind == K_DRAFT ? "Draft a commander" : "Vote for your commander"));
		Option o[KEYS];
		const int n = Options(v, o);
		int listed = 0;
		for (int i = 0; i < n; i++)
			listed += o[i].userid >= 0;
		foot[0] = 0;
		if (v.kind != K_MUTINY && v.kind != K_STAND && v.total > listed)
			snprintf(foot, sizeof(foot), "+ %d more: say .vote", v.total - listed);
		else if (v.kind != K_MUTINY && v.stands)
			snprintf(foot, sizeof(foot), "%s", v.kind == K_STAND ? "you stand: the vote opens when the clock runs out" : "you stand for commander");
		const float key = ui.S(26), pad = ui.S(16), gap = ui.S(18);
		float w[KEYS] = {}, all = 0;
		for (int i = 0; i < n; i++)
		{
			char fit[40];
			ui.Fit(fit, sizeof(fit), o[i].label, cmdui::F_BODY_BOLD, 21, ui.S(180));
			snprintf(o[i].label, sizeof(o[i].label), "%s", fit);
			w[i] = fmaxf(key, ui.TextW("F4", cmdui::F_MONO, 15) + ui.S(12)) + ui.S(8) + ui.TextW(o[i].label, cmdui::F_BODY_BOLD, 21) + (o[i].votes >= 0 ? ui.S(32) : 0) + gap;
			all += w[i];
		}
		const float head = ui.TextW(title, cmdui::F_BODY_BOLD, 22) + ui.S(14) + ui.TextW("0:00", cmdui::F_MONO, 22);
		// one row while it is no wider than the objective cluster, else the answers go under the question
		const bool two = n > 0 && head + ui.S(26) + all + 2 * pad > fminf(ui.S(720), maxW);
		const float inner = n == 0 ? head : (two ? fmaxf(head, all - gap) : head + ui.S(26) + all - gap);
		const float row = ui.S(40), W = fminf(fmaxf(inner, foot[0] ? (float)ui.TextW(foot, cmdui::F_BODY, 18) : 0.0f) + 2 * pad, maxW);
		const float H = row * (two ? 2 : 1) + (foot[0] ? ui.S(22) : 0), x = cx - W / 2;
		kit.SlabGlow(x, y, W, H, 10, cmdui::WARN, 46, 8);
		kit.Slab(x, y, W, H, 10, cmdui::BG, 236, &cmdui::WARN, 255);
		float mid = y + row / 2;
		const float tx = two || n == 0 ? cx - head / 2 : x + pad;
		const float te = (float)ui.Text(tx, mid, title, cmdui::F_BODY_BOLD, 22, cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true);
		ui.Text(te + ui.S(14), mid, clock, cmdui::F_MONO, 22, left <= 5 ? cmdui::BAD : cmdui::WARN, 255, cmdui::AL_LEFT, 0, true);
		float ox = two ? cx - (all - gap) / 2 : x + W - pad - all + gap;
		if (two)
			mid += row;
		for (int i = 0; i < n; i++)
		{
			char k[8];
			snprintf(k, sizeof(k), "F%d", i + 1);
			const cmdui::Rgb c = o[i].tone == 1 ? cmdui::GOOD : (o[i].tone == 2 ? cmdui::BAD : (o[i].mine ? cmdui::ORANGE : cmdui::TEXT));
			const float kw = kit.Keycap(ox, mid - key / 2, k, 26, o[i].mine ? cmdui::ST_HOT : cmdui::ST_NORMAL, 15);
			const float e = (float)ui.Text(ox + kw + ui.S(8), mid, o[i].label, cmdui::F_BODY_BOLD, 21, c, 255, cmdui::AL_LEFT, 0, true);
			if (o[i].votes >= 0)
			{
				snprintf(k, sizeof(k), "%d", o[i].votes);
				ui.Text(e + ui.S(8), mid, k, cmdui::F_MONO, 19, o[i].votes ? cmdui::WARN : cmdui::FAINT, 255, cmdui::AL_LEFT, 0, true);
			}
			ox += w[i];
		}
		if (foot[0])
			ui.Text(cx, y + H - ui.S(13), foot, cmdui::F_BODY, 18, cmdui::MUTED, 255, cmdui::AL_CENTRE, 0, true, false, W - ui.S(16));
		return y + H + ui.S(8);
	}
};
} // namespace h9vote
// ---- end H9 vote strip -----------------------------------------------------------------------------------------------------------------------
