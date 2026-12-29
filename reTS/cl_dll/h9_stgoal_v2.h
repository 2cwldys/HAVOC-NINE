// ---- H9 Strategy: the player's next goal and the hints, UI v2 (docs\STRATEGY.txt 15.11) -------------------------------------------------------
// The server (st_guide.amxx) picks one thing for each player to do next and says it on H9StNote to a game whose _h9stn is 4 or more. Here:
// that message, the line under the match bar (the goal, and how far it is), the orange marker on the world (at the edge of the screen while the
// goal is outside the view), and the card with the keys the first times something comes up, with the count of what this player has seen.
// Pure, as h9_cmdui.h: the engine's part is h9_sthud.cpp (line, card) and h9_strategy_hud.cpp (marker). tests\render_stgoal_v2.cpp.
#pragma once

#include "h9_cmdui.h"
#include "h9_cmdui_kit.h"
#include "h9_stnote_calc.h" // Reader, Copy
#include "h9_marker_v2.h"   // Metres

namespace h9goal
{
const int OP_GOAL = 20, OP_HINT = 21;

// what a goal is (st_guide.inc ST_GOAL_*)
enum
{
	G_NONE = 0,
	G_CAPTURE,
	G_CLEAR,
	G_DEFEND,
	G_ATTACK,
	G_GATHER,
	G_HEAL,
	G_REPAIR,
	G_SPAWN,
	G_DESTROY,
	G_BUILD,
	G_KINDS = G_BUILD
};
enum
{
	F_PLACE = 1,  // it has a place on the map
	F_ORDER = 2,  // the commander's word
	F_ATZONE = 4  // the zone's own marker stands there
};

struct Goal
{
	int kind, flags, ent;
	float x, y, z;
	char title[48], line[56];
	float at; // when it came
	Goal() { memset(this, 0, sizeof(*this)); }
	bool Has() const { return kind != G_NONE; }
	bool Place() const { return Has() && (flags & F_PLACE) != 0; }
};

const int HINTS = 30; // ids 1 to 30: a character each in cl_h9_st_hints_seen
struct Hint
{
	int id, most, secs;
	bool now; // it takes another card's place
	char title[48], text[256];
	Hint() { memset(this, 0, sizeof(*this)); }
};

inline int Short(h9note::Reader& r)
{
	const int lo = r.Byte(), hi = r.Byte();
	return (short)(lo | hi << 8);
}
inline bool ParseGoal(const void* buf, int size, Goal& g)
{
	h9note::Reader r(buf, size);
	Goal n;
	if (r.Byte() != OP_GOAL)
		return false;
	n.kind = r.Byte();
	n.flags = r.Byte();
	n.ent = Short(r);
	n.x = (float)Short(r), n.y = (float)Short(r), n.z = (float)Short(r);
	r.Str(n.title, sizeof(n.title));
	r.Str(n.line, sizeof(n.line));
	if (!r.ok || n.kind > G_KINDS || (n.kind != G_NONE && !n.title[0]))
		return false;
	g = n;
	return true;
}
inline bool ParseHint(const void* buf, int size, Hint& h)
{
	h9note::Reader r(buf, size);
	Hint n;
	if (r.Byte() != OP_HINT)
		return false;
	n.id = r.Byte();
	n.most = r.Byte();
	n.secs = r.Byte();
	n.now = r.Byte() != 0;
	r.Str(n.title, sizeof(n.title));
	r.Str(n.text, sizeof(n.text));
	if (!r.ok || n.id < 1 || n.id > HINTS || !n.text[0])
		return false;
	n.secs = n.secs < 3 ? 3 : (n.secs > 20 ? 20 : n.secs);
	h = n;
	return true;
}

/**
 * The keys in a hint's text: "{u}" becomes "[E]", the key this player has for use, and so for the others below; one that is bound to nothing is
 * written as the game's own default. look: h9_stkeys.h's.
 */
inline void Keys(const char* in, char* out, int cap, const char* (*look)(const char* cmd, void* user), void* user)
{
	static const struct { char c; const char *cmd, *key; } k[] = {{'f', "+forward", "W"}, {'b', "+back", "S"}, {'l', "+moveleft", "A"}, {'r', "+moveright", "D"}, {'j', "+jump", "SPACE"},
		{'d', "+duck", "CTRL"}, {'u', "+use", "E"}, {'a', "+attack", "MOUSE1"}, {'A', "+attack2", "MOUSE2"}, {'m', "arp_menu", "M"}, {'c', "+reload", "R"}, {'q', "+alt1", "Q"}, {'s', "+speed", "SHIFT"}, {'g', "st_designate", "F3"}};
	int o = 0;
	while (*in && o < cap - 1)
	{
		const char* key = nullptr;
		if (in[0] == '{' && in[1] && in[2] == '}')
			for (const auto& e : k)
				if (e.c == in[1])
				{
					key = look ? look(e.cmd, user) : nullptr;
					if (!key || !key[0])
						key = e.key;
				}
		if (!key)
		{
			out[o++] = *in++;
			continue;
		}
		in += 3;
		if (o + (int)strlen(key) + 2 >= cap)
			break;
		out[o++] = '[';
		for (; *key; key++)
			out[o++] = *key >= 'a' && *key <= 'z' ? (char)(*key - 32) : *key;
		out[o++] = ']';
	}
	out[o] = 0;
}

// How often this player has seen a hint: cl_h9_st_hints_seen, the hint's place in it a digit.
inline int Seen(const char* store, int id)
{
	if (!store || id < 1 || id > HINTS || (int)strlen(store) < id)
		return 0;
	const char c = store[id - 1];
	return c >= '0' && c <= '9' ? c - '0' : 0;
}
// One more: the new text of the store.
inline void Count(char* out, const char* store, int id)
{
	const int have = store ? (int)strlen(store) : 0;
	for (int i = 0; i < HINTS; i++)
		out[i] = i < have && store[i] >= '0' && store[i] <= '9' ? store[i] : '0';
	out[HINTS] = 0;
	if (id >= 1 && id <= HINTS && out[id - 1] < '9')
		out[id - 1]++;
}

// The commander's business, and who comes into the game, in cl_h9_st_simple's view of a plain soldier: the notice goes to the history without a toast or a sound.
inline bool Quiet(const h9note::Note& n)
{
	if (n.Level() != h9note::LEVEL_INFO || (n.flags & (h9note::F_PERSONAL | h9note::F_GOOD)) != 0)
		return false;
	if (n.kind == h9note::K_INFO && strstr(n.detail, " has joined the game"))
		return true;
	return n.kind == h9note::K_BUILDING || n.kind == h9note::K_NODE || n.kind == h9note::K_CREDITS || n.kind == h9note::K_RESEARCH || n.kind == h9note::K_FACTORY
		|| n.kind == h9note::K_SQUAD || n.kind == h9note::K_COMMAND || n.kind == h9note::K_TRUCK;
}

// The card on the screen, and one behind it.
struct Cards
{
	Hint cur, next;
	float from;
	static constexpr float IN_SECS = 0.25f, OUT_SECS = 0.4f;
	Cards() : from(-1000) {}
	bool Up(float now) const { return cur.id != 0 && now >= from - 0.5f && now - from < cur.secs + OUT_SECS; }
	// true when it goes on the screen now
	bool Push(const Hint& h, float now)
	{
		if (Up(now) && !h.now && cur.id != h.id)
		{
			next = h;
			return false;
		}
		cur = h;
		from = now;
		return true;
	}
	// a hint that waited comes up: its id, 0 none
	int Turn(float now)
	{
		if (Up(now) || !next.id)
			return 0;
		cur = next;
		next = Hint();
		from = now;
		return cur.id;
	}
	float Alpha(float now) const
	{
		const float t = now - from;
		if (t < IN_SECS)
			return t < 0 ? 0 : t / IN_SECS;
		return t > cur.secs ? 1 - (t - cur.secs) / OUT_SECS : 1.0f;
	}
	void End(float now)
	{
		if (cur.id && now - from < cur.secs)
			from = now - cur.secs;
	}
};

inline const char* Icon(int kind)
{
	static const char* const k[G_KINDS + 1] = {"mark", "zone", "attack", "defend", "attack", "move", "medic", "repair", "spawn", "blast", "build"};
	return k[kind >= 0 && kind <= G_KINDS ? kind : 0];
}

/**
 * Where a place outside the view stands at the edge. f, r, u: from the eye to it, forward, right and up; tx, ty: the tangents of half the view.
 * x, y come out as parts of half the screen (-1 left, 1 right; -1 top, 1 bottom). True: inside the view, x and y are its own place.
 */
inline bool OnScreen(float f, float r, float u, float tx, float ty, float& x, float& y)
{
	const float MX = 0.90f, UP = 0.50f, DOWN = 0.45f;
	if (f > 1.0f)
	{
		x = r / (f * tx);
		y = -u / (f * ty);
		if (fabsf(x) <= MX && y >= -0.80f && y <= 0.80f)
			return true;
	}
	else // behind: the side it is nearer by
	{
		x = r < 0 ? -10.0f : 10.0f;
		y = -u / fmaxf(fabsf(r), fmaxf(fabsf(f), 1.0f)) * 10.0f;
	}
	const float k = fmaxf(fabsf(x) / MX, y < 0 ? -y / UP : y / DOWN);
	if (k > 0)
		x /= k, y /= k;
	return false;
}

struct Painter
{
	cmdui::Ui& ui;
	cmdui::Kit kit;
	explicit Painter(cmdui::Ui& u) : ui(u), kit(u) {}

	static void Caps(char* out, size_t cap, const char* s)
	{
		size_t i = 0;
		for (; s[i] && i + 1 < cap; i++)
			out[i] = s[i] >= 'a' && s[i] <= 'z' ? (char)(s[i] - 32) : s[i];
		out[i] = 0;
	}

	// The line: what to do, why or how, how far. dist: units, -1 not said. Returns where the next thing may stand.
	float Strip(const Goal& g, float y, float dist, float now)
	{
		if (!g.Has())
			return y;
		char title[48], m[16];
		Caps(title, sizeof(title), g.title);
		m[0] = 0;
		if (dist >= 0)
			h9st::v2::Metres(m, sizeof(m), dist);
		const float h = ui.S(38), pad = ui.S(12), gap = ui.S(16);
		const float tw = (float)ui.TextW(title, cmdui::F_DISPLAY, 16, 1.5f), lw = g.line[0] ? ui.TextW(g.line, cmdui::F_BODY, 19) + gap : 0.0f;
		const float mw = m[0] ? fmaxf(ui.S(54), (float)ui.TextW(m, cmdui::F_MONO, 19)) + gap : 0.0f;
		const float w = pad + ui.S(34) + tw + lw + mw + pad, x = (ui.G().Width() - w) / 2;
		// a new one draws the eye for a moment
		const float since = now - g.at;
		if (since >= 0 && since < 1.6f)
			kit.SlabGlow(x, y, w, h, 8, cmdui::ORANGE, (int)(120 * (1 - since / 1.6f)), 10);
		kit.Slab(x, y, w, h, 8, cmdui::BG, 230, &cmdui::ORANGE, 235);
		ui.Icon(Icon(g.kind), x + pad, y + h / 2 - ui.S(12), ui.S(24), cmdui::ORANGE);
		float tx = x + pad + ui.S(34);
		ui.Text(tx, y + h / 2, title, cmdui::F_DISPLAY, 16, cmdui::TEXT, 255, cmdui::AL_LEFT, 1.5f, true, false);
		tx += tw + gap;
		if (g.line[0])
			ui.Text(tx, y + h / 2, g.line, cmdui::F_BODY, 19, (g.flags & F_ORDER) != 0 ? cmdui::WARN : cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true, false);
		if (m[0])
			ui.Text(x + w - pad, y + h / 2, m, cmdui::F_MONO, 19, cmdui::ORANGE_HOT, 255, cmdui::AL_RIGHT, 0, true, false);
		return y + h + ui.S(8);
	}

	/**
	 * The marker. cx, cy: its place in pixels; own: the zone's own marker (r its half) stands there and is only pointed out;
	 * edge: it is outside the view and stands at the edge, dx, dy the way to it.
	 */
	void Marker(const Goal& g, float cx, float cy, float dist, bool own, float r, bool edge, float dx, float dy, float now)
	{
		char t[48];
		const float beat = 0.5f + 0.5f * sinf(now * 3.0f);
		if (own && !edge)
		{
			// corners round it and the distance under it, and its word over it
			const float b = r + ui.S(9) + ui.S(3) * beat, l = ui.S(9), w = fmaxf(2, ui.S(2.5f));
			for (int i = 0; i < 4; i++)
			{
				const float sx = i & 1 ? 1.0f : -1.0f, sy = i & 2 ? 1.0f : -1.0f;
				const float bx = fmaxf(b, ui.S(30)), y = cy + sy * b + (i & 2 ? ui.S(18) : 0);
				const cmdui::Pt p[3] = {{cx + sx * (bx - l), y}, {cx + sx * bx, y}, {cx + sx * bx, y - sy * l}};
				ui.Stroke(p, 3, w, cmdui::ORANGE, 255);
			}
			Caps(t, sizeof(t), g.title);
			ui.Text(cx, cy - b - ui.S(14), t, cmdui::F_DISPLAY, 13, cmdui::ORANGE_HOT, 255, cmdui::AL_CENTRE, 1.2f, true, true);
			return;
		}
		r = ui.S(17);
		const cmdui::Pt d[4] = {{cx, cy - r}, {cx + r, cy}, {cx, cy + r}, {cx - r, cy}};
		ui.Glow(d, 4, cmdui::ORANGE, 40 + (int)(50 * beat), ui.S(8));
		ui.Poly(d, 4, cmdui::VOIDC, 215);
		ui.Outline(d, 4, fmaxf(2, ui.S(2.5f)), cmdui::ORANGE, 255);
		ui.Icon(Icon(g.kind), cx - r * 0.55f, cy - r * 0.55f, r * 1.1f, cmdui::ORANGE, 255, 1.8f);
		if (edge)
		{
			const float l = sqrtf(dx * dx + dy * dy);
			if (l > 0)
			{
				dx /= l, dy /= l;
				const float a = r + ui.S(9), b = ui.S(11), c = ui.S(9);
				const cmdui::Pt p[3] = {{cx + dx * (a + b), cy + dy * (a + b)}, {cx + dx * a - dy * c, cy + dy * a + dx * c}, {cx + dx * a + dy * c, cy + dy * a - dx * c}};
				ui.Poly(p, 3, cmdui::ORANGE, 255);
			}
		}
		else
		{
			Caps(t, sizeof(t), g.title);
			ui.Text(cx, cy - r - ui.S(13), t, cmdui::F_DISPLAY, 13, cmdui::ORANGE_HOT, 255, cmdui::AL_CENTRE, 1.2f, true, true);
		}
		if (dist >= 0)
		{
			h9st::v2::Metres(t, sizeof(t), dist);
			ui.Text(cx, cy + r + ui.S(edge ? 24.0f : 15.0f), t, cmdui::F_MONO, 15, cmdui::TEXT, 255, cmdui::AL_CENTRE, 0, true, true);
		}
	}

	// The card's words laid in lines: "[E]" a keycap, a group (between three spaces) kept together where it fits a line.
	float Words(const char* s, float x, float y, float w, bool draw, float* used)
	{
		const float px = 20, cap = 24, lh = ui.S(32), sp = (float)ui.TextW(" ", cmdui::F_BODY, px) + 1, gap = ui.S(20);
		float cx = 0, most = 0;
		int line = 0;
		while (*s)
		{
			const bool group = *s == ' ';
			while (*s == ' ')
				s++;
			if (!*s)
				break;
			// the group to come, up to three spaces
			const char* e = strstr(s, "   ");
			if (!e)
				e = s + strlen(s);
			if (group && cx > 0)
			{
				float gw = 0;
				for (const char* p = s; p < e;)
					gw += Word(p, e, 0, 0, false, px, cap) + sp;
				if (gw - sp <= w && cx + gap + gw - sp > w)
					cx = 0, line++;
				else
					cx += gap;
			}
			while (s < e)
			{
				const char* p = s;
				const float ww = Word(p, e, 0, 0, false, px, cap);
				if (cx > 0 && cx + ww > w)
					cx = 0, line++;
				if (draw)
					Word(s, e, x + cx, y + line * lh + lh / 2, true, px, cap);
				s = p;
				cx += ww;
				most = fmaxf(most, cx);
				cx += sp;
			}
		}
		if (used)
			*used = most;
		return (line + 1) * lh;
	}

	float CardW(const Hint& h, float* tall)
	{
		const float most = fmaxf(ui.S(400), fminf(ui.S(700), ui.G().Width() - ui.S(1040))); // clear of the vehicle's cluster at the lower right
		float used = 0;
		const float t = Words(h.text, 0, 0, most, false, &used);
		if (tall)
			*tall = t + ui.S(h.title[0] ? 50.0f : 22.0f);
		char title[48];
		Caps(title, sizeof(title), h.title);
		return fmaxf(used, ui.TextW(title, cmdui::F_DISPLAY, 14, 1.8f) + ui.S(30)) + ui.S(40);
	}

	// bottom: the card's lower edge
	float CardH(const Hint& h)
	{
		float tall = 0;
		CardW(h, &tall);
		return tall;
	}
	void Card(const Hint& h, float bottom, float alpha)
	{
		float tall = 0;
		const float w = CardW(h, &tall), x = (ui.G().Width() - w) / 2, y = bottom - tall + ui.S(10) * (1 - alpha);
		char title[48];
		Caps(title, sizeof(title), h.title);
		ui.Fade(alpha);
		kit.Slab(x, y, w, tall, 10, cmdui::BG, 232, &cmdui::EDGE, 255);
		ui.Rect(x, y + ui.S(10), fmaxf(2, ui.S(3)), tall - ui.S(10), cmdui::ORANGE, 255);
		float ty = y + ui.S(11);
		if (title[0])
		{
			ui.Icon("info", x + ui.S(18), y + ui.S(12), ui.S(20), cmdui::ORANGE);
			ui.Text(x + ui.S(46), y + ui.S(22), title, cmdui::F_DISPLAY, 14, cmdui::ORANGE_HOT, 255, cmdui::AL_LEFT, 1.8f, true, false);
			ty = y + ui.S(39);
		}
		Words(h.text, x + ui.S(20), ty, w - ui.S(40) + 1, true, nullptr);
		ui.Fade(1.0f);
	}

private:
	// one word or keycap from s (moved past it), its middle at y: its width
	float Word(const char*& s, const char* end, float x, float y, bool draw, float px, float cap)
	{
		char t[64];
		int n = 0;
		const char* close = *s == '[' ? strchr(s, ']') : nullptr;
		if (close && close < end && close - s <= 24 && close > s + 1)
		{
			for (const char* p = s + 1; p < close; p++)
				t[n++] = *p;
			t[n] = 0;
			s = close + 1;
			float w = fmaxf(ui.S(cap), (float)ui.TextW(t, cmdui::F_MONO, 15) + ui.S(12));
			if (draw)
				kit.Keycap(x, y - ui.S(cap) / 2, t, cap, cmdui::ST_NORMAL, 15);
			// a comma or a stop goes with it
			n = 0;
			while (s < end && *s != ' ' && n < 63)
				t[n++] = *s++;
			t[n] = 0;
			if (n && draw)
				ui.Text(x + w + ui.S(2), y, t, cmdui::F_BODY, px, cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true, false);
			if (n)
				w += ui.S(2) + ui.TextW(t, cmdui::F_BODY, px);
			while (s < end && *s == ' ')
				s++;
			return w;
		}
		while (s < end && *s != ' ' && n < 63)
			t[n++] = *s++;
		t[n] = 0;
		while (s < end && *s == ' ')
			s++;
		if (draw)
			ui.Text(x, y, t, cmdui::F_BODY, px, cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true, false);
		return (float)ui.TextW(t, cmdui::F_BODY, px);
	}
};
} // namespace h9goal
// ---- end H9 Strategy goal and hints ------------------------------------------------------------------------------------------------------------
