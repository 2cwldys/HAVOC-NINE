// ---- H9 Strategy: the respawn screen and the watcher's strip in the UI v2 look (cl_h9_st_ui 1) --------------------------------------------------
// While the player is dead: who killed him and with what, the clock to his side's next wave and who waits with him, the points he can respawn at
// (1 the one nearest the front, then each barracks, radio and vehicle, a closed one dim with the reason), and his kit (preview
// ui_v2\10_respawn_wave). While he watches with the cards put away, and for a spectator with no side: one strip at the bottom, whom he watches,
// through which camera, and the keys. In place of TS's bottom bar, its "Press DUCK" line and the spectator notice.
//
// st_loadout.sma sends the points once a second to a dead player whose game says _h9stn 2, as two H9StNote messages:
//   OP_SPAWN      byte 7, byte flags (1 nobody of the side respawns now), byte chosen handle (0 automatic), byte class, byte killer's slot,
//                 short metres to him (-1 not known), string where automatic goes, string the kit
//   OP_SPAWNS     byte 8, byte count, then for each: byte handle, byte kind (1 barracks, 2 radio, 3 vehicle, 4 a held zone, 5 one held too
//                 short a time and 6 one that is being taken, these two always SP_CLOSED), byte state (SP_*), byte zone letter,
//                 string the zone's name
// A pick goes back as "st_spawn_at <handle>".
//
// Pure, as h9_cmdui.h: tests\render_respawn_v2.cpp draws it over the CPU rasteriser and tests the parsers. h9_respawn.cpp is the engine's part.
#pragma once

#include "h9_cmdui.h"
#include "h9_cmdui_kit.h"
#include "h9_sthud_v2.h"
#include "h9_stnote_calc.h"

namespace h9respawn
{
const int OP_SPAWN = 7, OP_SPAWNS = 8;
const int MAX_POINTS = 8;    // cards 2 to 9
const float STALE = 3.0f;    // seconds without a message before the cards go
enum { K_ZONE = 4, K_ZONE_FRESH = 5, K_ZONE_TAKEN = 6, K_LEADER = 7, K_SQUAD = 8 };
enum { SP_OPEN = 0, SP_NOT_READY = 1, SP_ENEMY = 2, SP_CLOSED = 3 };

struct Point
{
	int handle = 0, kind = 0, state = 0;
	char letter = 0;
	char zone[24] = {};
};
struct Info
{
	bool have = false;
	float at = 0.0f;
	bool blocked = false;
	bool noSupplies = false; // blocked: the barracks' supplies are out, not the credits
	int chosen = 0, cls = 0, killer = 0, metres = -1;
	char autoWhere[40] = {};
	char kit[96] = {};
	int num = 0;
	Point pt[MAX_POINTS];
};

inline bool ParseSpawn(const void* buf, int size, Info& io)
{
	if (!buf || size <= 0 || size > h9note::MSG_MAX)
		return false;
	h9note::Reader r(buf, size);
	if (r.Byte() != OP_SPAWN)
		return false;
	const int flags = r.Byte(), chosen = r.Byte(), cls = r.Byte(), killer = r.Byte();
	int m = r.Byte();
	m |= r.Byte() << 8;
	char where[40], kit[96];
	r.Str(where, sizeof(where));
	r.Str(kit, sizeof(kit));
	if (!r.ok || cls > h9sthud::CLASS_COUNT)
		return false;
	io.blocked = (flags & 1) != 0;
	io.noSupplies = (flags & 3) == 3;
	io.chosen = chosen, io.cls = cls, io.killer = killer, io.metres = m >= 32768 ? -1 : m;
	memcpy(io.autoWhere, where, sizeof(where));
	memcpy(io.kit, kit, sizeof(kit));
	io.have = true;
	return true;
}
inline bool ParseSpawns(const void* buf, int size, Info& io)
{
	if (!buf || size <= 0 || size > h9note::MSG_MAX)
		return false;
	h9note::Reader r(buf, size);
	if (r.Byte() != OP_SPAWNS)
		return false;
	const int n = r.Byte();
	if (!r.ok || n > MAX_POINTS)
		return false;
	Point p[MAX_POINTS];
	for (int i = 0; i < n; i++)
	{
		p[i].handle = r.Byte(), p[i].kind = r.Byte(), p[i].state = r.Byte();
		const int l = r.Byte();
		p[i].letter = l >= 'A' && l <= 'Z' ? (char)l : 0;
		r.Str(p[i].zone, sizeof(p[i].zone));
		if (!r.ok || p[i].handle < 1 || p[i].state > SP_CLOSED)
			return false;
	}
	io.num = n;
	for (int i = 0; i < n; i++)
		io.pt[i] = p[i];
	return true;
}

inline const char* KindName(int k) { return k == 1 ? "Barracks" : (k == 2 ? "Radio" : (k == 3 ? "Vehicle" : (k >= K_ZONE && k <= K_ZONE_TAKEN ? "Held zone" : k == K_LEADER ? "Squad leader" : k == K_SQUAD ? "Squad" : "Spawn point"))); }
inline const char* KindIcon(int k) { return k == 1 ? "barracks" : (k == 2 ? "radio" : (k == 3 ? "vehicles" : (k >= K_ZONE && k <= K_ZONE_TAKEN ? "zone" : k == K_LEADER || k == K_SQUAD ? "person" : "spawn"))); }

struct Model
{
	Info info;
	int side = 0;
	int wave = -1, wavePeriod = 0, waiting = 0; // from the side's status
	bool playing = false;       // the match runs: else he waits for it to begin
	char killer[48] = {};       // "" nobody known
	int killerSide = 0;
	char weapon[32] = {};
	int suicide = 0;            // 1 his own doing
	int hover = -1;             // the card under the mouse: 0 automatic, 1 .. num; HOVER_KIT, HOVER_WATCH
	const char* watchKey = "0";
	const char* kitKey = "L";
};
enum { HOVER_KIT = 100, HOVER_WATCH = 101 };

struct Watch
{
	const char* name = "";   // "" nobody: free flight
	int side = 0;
	const char* camera = ""; // "First person"
	const char* extra = "";  // "You come in with the next wave"
	const char* camKey = "SPACE";
	const char* nextKey = "MOUSE1";
	const char* menuKey = ""; // TS's spectator menu opens on it
	bool canFollow = true;
	bool cards = false;      // his spawn cards are put away: 0 brings them back
	int wave = -1;
};

struct Box
{
	float x = 0, y = 0, w = 0, h = 0;
	bool In(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};
struct Layout
{
	Box panel, card[MAX_POINTS + 1], kit, change, watch;
	int cards = 0, perRow = 5;
	int At(float x, float y) const
	{
		for (int i = 0; i < cards; i++)
			if (card[i].In(x, y))
				return i;
		return change.In(x, y) ? HOVER_KIT : (watch.In(x, y) ? HOVER_WATCH : -1);
	}
};
inline Layout Build(cmdui::Ui& ui, const Model& m)
{
	Layout L;
	const float W = (float)ui.G().Width(), H = (float)ui.G().Height();
	const float pw = fminf(ui.S(1392), W - ui.S(40)), pad = ui.S(24), gap = ui.S(14);
	L.cards = 1 + m.info.num;
	L.perRow = L.cards <= 5 ? 5 : (L.cards <= 6 ? 3 : (L.cards <= 8 ? 4 : 5));
	const int rows = (L.cards + L.perRow - 1) / L.perRow;
	const float ch = rows > 1 ? ui.S(112) : ui.S(150);
	const float ph = ui.S(52) + rows * (ch + gap) + ui.S(12) + ui.S(64) + ui.S(24);
	L.panel = {(W - pw) / 2, fminf(ui.S(540), H - ph - ui.S(120)), pw, ph};
	const float cw = (pw - 2 * pad - gap * (L.perRow - 1)) / L.perRow, cy = L.panel.y + ui.S(52);
	for (int i = 0; i < L.cards; i++)
		L.card[i] = {L.panel.x + pad + (i % L.perRow) * (cw + gap), cy + (i / L.perRow) * (ch + gap), cw, ch};
	L.kit = {L.panel.x + pad, cy + rows * (ch + gap) + ui.S(12), pw - 2 * pad, ui.S(64)};
	const float bw = ui.S(236), bh = ui.S(46);
	L.change = {L.kit.x + L.kit.w - bw - ui.S(12), L.kit.y + (L.kit.h - bh) / 2, bw, bh};
	L.watch = {L.change.x - ui.S(190), L.change.y, ui.S(178), bh};
	return L;
}

struct Painter
{
	cmdui::Ui& ui;
	cmdui::Kit kit;
	explicit Painter(cmdui::Ui& u) : ui(u), kit(u) {}

	static void Clock(char* out, size_t cap, int s) { snprintf(out, cap, "%d:%02d", s / 60, s % 60); }

	// y: under the objective cluster, in pixels
	void Draw(const Model& m, float y)
	{
		const float W = (float)ui.G().Width(), H = (float)ui.G().Height(), cx = W / 2;
		const Layout L = Build(ui, m);
		ui.Rect(0, 0, W, H, cmdui::VOIDC, 110);
		char t[128];
		const float pw = ui.S(520), px = cx - pw / 2;
		y = fmaxf(y + ui.S(16), ui.S(110));
		// tight screens lay the clock closer to the plate
		const float room = L.panel.y - y;
		const float k = fminf(1.0f, room / ui.S(410));
		if (m.killer[0] || m.suicide)
		{
			kit.Slab(px, y, pw, ui.S(82), 10, cmdui::BG, 224);
			ui.Text(cx, y + ui.S(22), m.suicide ? "YOU DIED" : "KILLED BY", cmdui::F_DISPLAY, 14, cmdui::MUTED, 255, cmdui::AL_CENTRE, 2.4f, true);
			char rest[64];
			rest[0] = 0;
			if (m.weapon[0] && m.info.metres >= 0 && !m.suicide)
				snprintf(rest, sizeof(rest), "%s  -  %d m", m.weapon, m.info.metres);
			else if (m.weapon[0] && !m.suicide)
				snprintf(rest, sizeof(rest), "%s", m.weapon);
			const char* who = m.suicide ? "You killed yourself" : m.killer;
			char fit[64];
			const float rw = rest[0] ? ui.TextW(rest, cmdui::F_MONO, 20) + ui.S(46) : 0;
			ui.Fit(fit, sizeof(fit), who, cmdui::F_BODY_BOLD, 28, pw - rw - ui.S(30));
			const float nw = (float)ui.TextW(fit, cmdui::F_BODY_BOLD, 28);
			const float x0 = cx - (nw + rw) / 2, my = y + ui.S(56);
			ui.Text(x0, my, fit, cmdui::F_BODY_BOLD, 28, m.suicide ? cmdui::TEXT : cmdui::SideCol(m.killerSide), 255, cmdui::AL_LEFT, 0, true);
			if (rest[0])
			{
				ui.Icon("skull", x0 + nw + ui.S(12), my - ui.S(12), ui.S(24), cmdui::TEXT);
				ui.Text(x0 + nw + ui.S(46), my, rest, cmdui::F_MONO, 20, cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true);
			}
		}
		const float base = L.panel.y;
		const bool clock = m.playing && !m.info.blocked && m.wave >= 0;
		const float small = k < 0.75f ? 0.7f : 1.0f;
		ui.Text(cx, base - ui.S(228) * small, m.info.blocked ? "NO REINFORCEMENTS" : (m.playing ? "YOU COME BACK IN" : "WAITING FOR THE MATCH"), cmdui::F_DISPLAY, 21 * small,
			m.info.blocked ? cmdui::BAD : cmdui::TEXT, 255, cmdui::AL_CENTRE, 3, true, true);
		if (clock)
		{
			Clock(t, sizeof(t), m.wave);
			ui.Text(cx, base - ui.S(158) * small, t, cmdui::F_MONO, 92 * small, cmdui::WARN, 255, cmdui::AL_CENTRE, 0, true, true);
			if (m.wavePeriod > 0)
				kit.SegBar(px, base - ui.S(98) * small, pw, ui.S(5), (float)m.wave / m.wavePeriod, cmdui::WARN, cmdui::LINE, 10, 3);
		}
		else if (m.info.blocked)
			ui.Text(cx, base - ui.S(158) * small, m.info.num <= 0 ? "Your side has no barracks: build one" : m.info.noSupplies ? "Your side has no supplies for a respawn" : "Your side has no credits for a respawn", cmdui::F_BODY_BOLD, 30, cmdui::TEXT, 255,
				cmdui::AL_CENTRE, 0, true, true, W - ui.S(40));
		if (m.waiting > 0)
		{
			snprintf(t, sizeof(t), "%d waiting", m.waiting);
			kit.Slab(px, base - ui.S(80) * small, pw, ui.S(36), 8, cmdui::BG, 200);
			ui.Text(cx, base - ui.S(80) * small + ui.S(18), t, cmdui::F_BODY, 21, cmdui::MUTED, 255, cmdui::AL_CENTRE, 0, true);
		}
		kit.Panel(L.panel.x, L.panel.y, L.panel.w, L.panel.h, 16);
		const float in = L.panel.x + ui.S(24), end = L.panel.x + L.panel.w - ui.S(24);
		snprintf(t, sizeof(t), L.cards > 1 ? "click or 1-%d" : "click or 1", L.cards);
		kit.Caption(in, L.panel.y + ui.S(18), "SPAWN AT", end, t);
		for (int i = 0; i < L.cards; i++)
			Card(m, i, L.card[i]);
		// the kit
		kit.Slab(L.kit.x, L.kit.y, L.kit.w, L.kit.h, 8, cmdui::VOIDC, 180, &cmdui::EDGE, 220);
		const float mid = L.kit.y + L.kit.h / 2;
		ui.Icon(h9sthud::ClassIcon(m.info.cls), L.kit.x + ui.S(18), mid - ui.S(14), ui.S(28), cmdui::SideCol(m.side));
		const char* cls = h9sthud::ClassName(m.info.cls);
		const float cl = L.kit.x + ui.S(58);
		const int ce = ui.Text(cl, mid, cls, cmdui::F_DISPLAY, 16, cmdui::TEXT, 255, cmdui::AL_LEFT, 1.8f, true);
		char fit[96];
		ui.Fit(fit, sizeof(fit), m.info.kit, cmdui::F_BODY, 22, L.watch.x - ce - ui.S(36));
		ui.Text(ce + ui.S(22), mid, fit, cmdui::F_BODY, 22, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true);
		kit.Button(L.change.x, L.change.y, L.change.w, L.change.h, "CHANGE KIT", m.hover == HOVER_KIT ? cmdui::ST_HOT : cmdui::ST_NORMAL, m.kitKey, nullptr, 15);
		kit.Button(L.watch.x, L.watch.y, L.watch.w, L.watch.h, "WATCH", m.hover == HOVER_WATCH ? cmdui::ST_HOT : cmdui::ST_NORMAL, m.watchKey, "eye", 15);
	}

	void Card(const Model& m, int i, const Box& b)
	{
		const Point* p = i > 0 ? &m.info.pt[i - 1] : nullptr;
		const bool off = p ? p->state != SP_OPEN : (m.info.blocked && m.info.num == 0);
		const bool sel = p ? m.info.chosen == p->handle : m.info.chosen == 0;
		const bool hot = !off && m.hover == i;
		if (sel && !off)
			kit.SlabGlow(b.x, b.y, b.w, b.h, 12, cmdui::ORANGE, 90, 9);
		kit.Slab(b.x, b.y, b.w, b.h, 12, cmdui::VOIDC, off ? 130 : 200, sel && !off ? &cmdui::ORANGE : (hot ? &cmdui::PURPLE : (off ? &cmdui::LINE : &cmdui::EDGE)), 255);
		if (sel && !off)
		{
			ui.Grad(b.x + ui.S(12), b.y + 1, b.w - ui.S(12) - 1, b.h * 0.7f, cmdui::ORANGE, 80, cmdui::PURPLE_DEEP, 30);
			ui.Rect(b.x + ui.S(12), b.y, b.w - ui.S(12), fmaxf(2, ui.S(3)), cmdui::ORANGE, 255);
		}
		char key[4];
		snprintf(key, sizeof(key), "%d", i + 1);
		kit.Keycap(b.x + ui.S(10), b.y + ui.S(10), key, 26, sel && !off ? cmdui::ST_HOT : (off ? cmdui::ST_OFF : cmdui::ST_NORMAL));
		const float cx = b.x + b.w / 2, k = b.h / ui.S(150);
		const cmdui::Rgb ink = off ? cmdui::FAINT : cmdui::TEXT;
		ui.Icon(p ? KindIcon(p->kind) : "spawn", cx - ui.S(20), b.y + ui.S(26) * k, ui.S(40), sel && !off ? cmdui::ORANGE : ink, 255, 1.6f);
		ui.Text(cx, b.y + ui.S(94) * k, p ? KindName(p->kind) : "Nearest the front", cmdui::F_BODY_BOLD, 25, ink, 255, cmdui::AL_CENTRE, 0, true, true);
		char sub[80], fit[80];
		cmdui::Rgb sc = off ? cmdui::BAD : cmdui::MUTED;
		if (!p)
			snprintf(sub, sizeof(sub), "%s", m.info.autoWhere[0] ? m.info.autoWhere : "picked for you");
		else
		{
			char at[48];
			if (p->zone[0] && p->letter)
				snprintf(at, sizeof(at), off ? "%s" : "%s  -  zone %c", p->zone, p->letter);
			else if (p->letter)
				snprintf(at, sizeof(at), "zone %c", p->letter);
			else
				snprintf(at, sizeof(at), "point %d", p->handle);
			static const char* const why[4] = {"", "not ready", "enemy near", "closed"};
			if (p->kind == K_LEADER || p->kind == K_SQUAD)
				snprintf(sub, sizeof(sub), "%s", p->zone); // his name, or why not
			else if (off)
				snprintf(sub, sizeof(sub), "%s: %s", at, p->kind == K_ZONE_FRESH ? "just taken" : p->kind == K_ZONE_TAKEN ? "being taken" : why[p->state & 3]);
			else
				snprintf(sub, sizeof(sub), "%s", at);
		}
		ui.Fit(fit, sizeof(fit), sub, cmdui::F_BODY, 20, b.w - ui.S(20));
		ui.Text(cx, b.y + ui.S(124) * k, fit, cmdui::F_BODY, 20, sc, 255, cmdui::AL_CENTRE, 0, true);
	}

	// The strip; returns its top.
	float DrawWatch(const Watch& w)
	{
		const float W = (float)ui.G().Width(), H = (float)ui.G().Height(), cx = W / 2;
		const bool free = !w.name[0];
		const float h = ui.S(w.extra[0] ? 92.0f : 64.0f), y = H - ui.S(28) - h;
		const char* head = free ? "FREE CAMERA" : "WATCHING";
		const float hw = (float)ui.TextW(head, cmdui::F_DISPLAY, 13, 2);
		char name[64];
		ui.Fit(name, sizeof(name), w.name, cmdui::F_BODY_BOLD, 27, ui.S(330));
		const float nw = free ? 0 : ui.TextW(name, cmdui::F_BODY_BOLD, 27) + ui.S(18);
		const float cw = w.camera[0] && !free ? ui.TextW(w.camera, cmdui::F_BODY, 20) + ui.S(22) : 0;
		struct Hint { const char* key; const char* what; };
		Hint hint[4];
		int n = 0;
		if (w.canFollow && !free)
			hint[n++] = {w.nextKey, "next player"};
		hint[n++] = {w.camKey, "camera"};
		if (w.cards)
			hint[n++] = {"0", "spawn points"};
		if (w.menuKey[0])
			hint[n++] = {w.menuKey, "menu"};
		float kw = 0;
		for (int i = 0; i < n; i++)
			kw += fmaxf(ui.S(24), ui.TextW(hint[i].key, cmdui::F_MONO, 13) + ui.S(12)) + ui.S(8) + ui.TextW(hint[i].what, cmdui::F_BODY, 20) + ui.S(20);
		const float w0 = ui.S(56) + hw + ui.S(16) + nw + cw + ui.S(24) + kw;
		const float x = cx - w0 / 2, mid = y + ui.S(32);
		kit.SlabGlow(x, y, w0, h, 12, cmdui::PURPLE_DEEP, 50, 9);
		kit.Slab(x, y, w0, h, 12, cmdui::BG, 214, &cmdui::EDGE, 230);
		const cmdui::Rgb col = w.side ? cmdui::SideCol(w.side) : cmdui::PURPLE;
		ui.Rect(x, y + ui.S(12), ui.S(3), h - ui.S(24), col, 255);
		ui.Icon("eye", x + ui.S(18), mid - ui.S(13), ui.S(26), col);
		float tx = x + ui.S(56);
		ui.Text(tx, mid, head, cmdui::F_DISPLAY, 13, cmdui::MUTED, 255, cmdui::AL_LEFT, 2, true);
		tx += hw + ui.S(16);
		if (!free)
		{
			ui.Text(tx, mid, name, cmdui::F_BODY_BOLD, 27, col, 255, cmdui::AL_LEFT, 0, true);
			tx += nw;
			if (cw > 0)
				ui.Text(tx, mid, w.camera, cmdui::F_BODY, 20, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true);
			tx += cw;
		}
		tx += ui.S(24);
		for (int i = 0; i < n; i++)
		{
			tx += kit.Keycap(tx, mid - ui.S(12), hint[i].key, 24, cmdui::ST_NORMAL, 13) + ui.S(8);
			ui.Text(tx, mid, hint[i].what, cmdui::F_BODY, 20, cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true);
			tx += ui.TextW(hint[i].what, cmdui::F_BODY, 20) + ui.S(20);
		}
		if (w.extra[0])
			ui.Text(cx, y + ui.S(70), w.extra, cmdui::F_BODY, 20, cmdui::WARN, 255, cmdui::AL_CENTRE, 0, true, false, w0 - ui.S(24));
		return y;
	}
};
} // namespace h9respawn
