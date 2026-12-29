// ---- H9 Strategy: the crew's HUD in the UI v2 look (cl_h9_st_ui 1) ----------------------------------------------------------------------------
// In a vehicle's seat, in place of the weapon cluster at the bottom right (preview ui_v2\02_hud_vehicle_chat_vote): the vehicle and what it is
// doing, its plates round a hull seen from above, the hull, each gun with its rounds, its reload and the button that fires it, the heat, the seats
// and the keys. Beside the crosshair the artillery's range, or why it cannot fire.
//
// Pure, as h9_cmdui.h: tests\render_vehhud_v2.cpp draws it. h9_vehicle_view.cpp fills it.
#pragma once

#include "h9_cmdui.h"
#include "h9_cmdui_kit.h"

namespace h9vehhud
{
enum { FRONT = 0, LEFT, RIGHT, REAR, FACES };
const float HURT_TIME = 1.3f; // seconds the mark of a hit stays
enum { SEAT_FREE = 0, SEAT_TAKEN, SEAT_MINE };
struct Gun
{
	const char* name = "";
	int ammo = -1;      // -1: endless
	float ready = 1.0f; // 1: it can fire
	float left = 0;     // seconds until then, for a gun slow enough to say it (0: not said)
	const char* key = ""; // the button: "M1", "M2", "M1+M2"
};
struct Veh
{
	const char* title = "";
	const char* state = "";
	int stateKind = 0;      // 0 plain, 1 good, 2 warning, 3 bad
	float stateShare = -1;  // how far a deploy is along, -1 none
	bool have = false;      // the server has said how it stands
	int hull = 0, hullMax = 1;
	int plate[FACES] = {}, plateMax[FACES] = {};
	Gun gun[2];
	int guns = 0;
	int heat = 0;
	bool heatWarn = false, overheat = false;
	int tracks = 0;           // 1 the left track is off, 2 the right (8.22)
	int seat[8] = {};
	bool armed[8] = {}; // a gun is fired from it
	int seats = 0;
	const char* who[8] = {}; // who sits there with him, and as what (none: not told)
	const char* job[8] = {};
	bool fire = false;        // it burns: little of the hull is left
	int threat = 0;           // 1: something is locking on to it, 2: a missile is on its way
	float threatShare = -1;   // the lock's progress, -1 none
	int flares = -1, flaresMax = 0; // charges left; -1: it has none
	const char* decoyName = "FLARES"; // "SMOKE" on the ground
	struct Hint { char key[12]; const char* what; } hint[5];
	int hints = 0;
};
struct Range // the artillery's, beside the crosshair
{
	const char* title = ""; // "ON TARGET", "OUT OF RANGE"
	char line[64] = {};
	char target[64] = {};
	int kind = 0;           // 1 good, 2 loading, 3 bad
};

inline cmdui::Rgb ShareCol(float f) { return f >= 0.6f ? cmdui::GOOD : (f >= 0.3f ? cmdui::WARN : cmdui::BAD); }

struct Painter
{
	cmdui::Ui& ui;
	cmdui::Kit kit;
	explicit Painter(cmdui::Ui& u) : ui(u), kit(u) {}

	static void Upper(char* out, size_t cap, const char* s)
	{
		snprintf(out, cap, "%s", s);
		for (char* c = out; *c; c++)
			if (*c >= 'a' && *c <= 'z')
				*c -= 32;
	}

	// returns the cluster's top
	float Draw(const Veh& v, bool flash)
	{
		const float W = ui.S(470), gunH = ui.S(38);
		const float H = ui.S(164) + (v.guns > 1 ? gunH : 0) + ui.S(66);
		const float x = ui.G().Width() - ui.S(28) - W, y = ui.G().Height() - ui.S(28) - H, right = x + W;
		kit.SlabGlow(x, y, W, H, 12, cmdui::PURPLE_DEEP, 50, 9);
		kit.Slab(x, y, W, H, 12, cmdui::BG, 236, &cmdui::EDGE, 220);
		char t[96];
		const cmdui::Rgb sc[4] = {cmdui::MUTED, cmdui::GOOD, cmdui::WARN, cmdui::BAD};
		float sw = 0;
		if (v.state[0])
		{
			Upper(t, sizeof(t), v.state);
			sw = ui.TextW(t, cmdui::F_DISPLAY, 13, 1.5f) + ui.S(14);
			ui.Text(right - ui.S(16), y + ui.S(22), t, cmdui::F_DISPLAY, 13, sc[v.stateKind & 3], 255, cmdui::AL_RIGHT, 1.5f, true);
			if (v.stateShare >= 0)
				kit.SegBar(right - ui.S(16) - (sw - ui.S(14)), y + ui.S(34), sw - ui.S(14), ui.S(3), v.stateShare, sc[v.stateKind & 3], cmdui::LINE, 4, 1);
		}
		Upper(t, sizeof(t), v.title);
		ui.Text(x + ui.S(18), y + ui.S(22), t, cmdui::F_DISPLAY, 15, cmdui::TEXT, 255, cmdui::AL_LEFT, 1.5f, true, true, W - sw - ui.S(36));
		if (!v.have)
			return y;
		float head = y;
		if (v.threat)
		{
			const float th = ui.S(44);
			const cmdui::Rgb c = v.threat > 1 ? cmdui::BAD : cmdui::WARN;
			head = y - ui.S(10) - th;
			kit.Slab(x, head, W, th, 10, cmdui::BG, 236, &c, 255);
			if (v.threat == 1 || !flash)
				kit.Slab(x, head, W, th, 10, c, v.threat > 1 ? 90 : 40);
			ui.Icon("alert", x + ui.S(16), head + ui.S(10), ui.S(24), c);
			ui.Text(x + ui.S(50), head + th / 2, v.threat > 1 ? "MISSILE" : "BEING LOCKED", cmdui::F_DISPLAY, 17, cmdui::TEXT, 255, cmdui::AL_LEFT, 2, true);
			if (v.threat == 1 && v.threatShare >= 0)
				kit.SegBar(right - ui.S(136), head + th / 2 - ui.S(4), ui.S(120), ui.S(8), v.threatShare, c, cmdui::LINE, 6, 2);
		}
		if (v.fire)
		{
			const float th = ui.S(44);
			head -= ui.S(10) + th;
			kit.Slab(x, head, W, th, 10, cmdui::BG, 236, &cmdui::BAD, 255);
			if (!flash)
				kit.Slab(x, head, W, th, 10, cmdui::BAD, 90);
			ui.Icon("alert", x + ui.S(16), head + ui.S(10), ui.S(24), cmdui::BAD);
			ui.Text(x + ui.S(50), head + th / 2, "ON FIRE", cmdui::F_DISPLAY, 17, cmdui::TEXT, 255, cmdui::AL_LEFT, 2, true);
			ui.Text(right - ui.S(16), head + th / 2, "pull back or get out", cmdui::F_BODY, 20, cmdui::TEXT, 255, cmdui::AL_RIGHT, 0, true);
		}
		int riders = 0;
		for (int i = 0; i < v.seats && i < 8; i++)
			riders += v.who[i] != nullptr;
		if (riders > 0) // who sits with him
		{
			const float rh = ui.S(25), ch = riders * rh + ui.S(12);
			head -= ui.S(10) + ch;
			kit.Slab(x, head, W, ch, 10, cmdui::BG, 200);
			float ry = head + ui.S(6) + rh / 2;
			for (int i = 0; i < v.seats && i < 8; i++)
			{
				if (!v.who[i])
					continue;
				snprintf(t, sizeof(t), "%d", i + 1);
				ui.Text(x + ui.S(20), ry, t, cmdui::F_MONO, 15, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true);
				ui.Text(x + ui.S(44), ry, v.job[i] ? v.job[i] : "", cmdui::F_BODY, 19, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true, true, ui.S(130));
				ui.Text(x + ui.S(180), ry, v.who[i], cmdui::F_BODY_BOLD, 19, cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true, true, W - ui.S(196));
				ry += rh;
			}
		}
		// the plates round the hull, its nose up
		const float hx = x + ui.S(70), hy = y + ui.S(100), hw = ui.S(46), hh = ui.S(70);
		cmdui::Pt p[8];
		const int n = kit.Shape(p, hx - hw / 2, hy - hh / 2, hw, hh, 8, 4, 8, 4);
		ui.Poly(p, n, ShareCol((float)v.hull / v.hullMax), 34);
		ui.Outline(p, n, ui.Hair(), cmdui::MUTED, 220);
		ui.Rect(hx - fmaxf(1, ui.S(1)), hy - hh / 2 - ui.S(10), fmaxf(2, ui.S(2)), ui.S(24), cmdui::MUTED, 220);
		const float px[FACES] = {hx, hx - hw / 2 - ui.S(7), hx + hw / 2 + ui.S(7), hx};
		const float py[FACES] = {hy - hh / 2 - ui.S(20), hy, hy, hy + hh / 2 + ui.S(14)};
		const int al[FACES] = {cmdui::AL_CENTRE, cmdui::AL_RIGHT, cmdui::AL_LEFT, cmdui::AL_CENTRE};
		const float th = fmaxf(2, ui.S(3));
		const float bar[FACES][4] = {{hx - hw / 2 + ui.S(8), hy - hh / 2 - th / 2, hw - ui.S(16), th}, {hx - hw / 2 - th / 2, hy - hh / 2 + ui.S(9), th, hh - ui.S(16)},
			{hx + hw / 2 - th / 2, hy - hh / 2 + ui.S(9), th, hh - ui.S(16)}, {hx - hw / 2 + ui.S(5), hy + hh / 2 - th / 2, hw - ui.S(10), th}};
		for (int i = 0; i < FACES; i++)
		{
			const float f = v.plateMax[i] > 0 ? (float)v.plate[i] / v.plateMax[i] : 0.0f;
			const cmdui::Rgb c = v.plateMax[i] > 0 ? ShareCol(f) : cmdui::FAINT;
			ui.Rect(bar[i][0], bar[i][1], bar[i][2], bar[i][3], c, 255);
			snprintf(t, sizeof(t), "%d", v.plate[i]);
			ui.Text(px[i], py[i], t, cmdui::F_MONO, 15, c, 255, al[i], 0, true);
		}
		for (int i = 0; i < 2; i++) // a track shot off: broken lengths of it where it ran
			if (v.tracks & (1 << i))
				for (int k = 0; k < 4 && !flash; k++)
					ui.Rect(hx + (i ? hw / 2 - ui.S(9) : -hw / 2 + ui.S(4)), hy - hh / 2 + ui.S(9) + k * ui.S(14), ui.S(5), ui.S(9), cmdui::BAD, 255);
		// the hull and the heat
		const float cx = x + ui.S(150), end = right - ui.S(18);
		const float hf = (float)v.hull / (v.hullMax > 0 ? v.hullMax : 1);
		ui.Text(cx, y + ui.S(50), "HULL", cmdui::F_DISPLAY, 11, cmdui::MUTED, 255, cmdui::AL_LEFT, 2, true, false);
		snprintf(t, sizeof(t), "%d", v.hull);
		ui.Text(cx, y + ui.S(76), t, cmdui::F_MONO, 30, hf < 0.3f ? cmdui::BAD : cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true);
		kit.SegBar(cx + ui.S(84), y + ui.S(71), ui.S(96), ui.S(9), hf, ShareCol(hf), cmdui::LINE, 7, 2);
		const cmdui::Rgb hc = v.overheat ? cmdui::BAD : (v.heatWarn || v.heat > 60 ? cmdui::WARN : cmdui::ORANGE);
		const float qx = x + ui.S(350);
		ui.Text(qx, y + ui.S(50), v.overheat ? "OVERHEATED" : "HEAT", cmdui::F_DISPLAY, 11, v.overheat ? cmdui::BAD : cmdui::MUTED, 255, cmdui::AL_LEFT, v.overheat ? 1.0f : 2.0f, true, false);
		if (!((v.heatWarn || v.overheat) && flash))
			kit.SegBar(qx, y + ui.S(71), end - qx, ui.S(9), v.heat / 100.0f, hc, cmdui::LINE, 5, 2);
		// the guns
		float gy = y + ui.S(116);
		if (v.guns == 0)
			ui.Text(cx, gy, "No gun at this seat", cmdui::F_BODY, 20, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true);
		for (int i = 0; i < v.guns && i < 2; i++, gy += gunH)
		{
			const Gun& g = v.gun[i];
			const bool empty = g.ammo == 0, ready = g.ready >= 1.0f && !empty;
			float tx = cx + kit.Keycap(cx, gy - ui.S(11), g.key, 22, cmdui::ST_NORMAL, 13) + ui.S(10);
			const bool loading = g.left > 0.05f && !empty && !ready;
			if (loading)
				snprintf(t, sizeof(t), "%.1f s", g.left);
			else if (g.ammo >= 0)
				snprintf(t, sizeof(t), "%d", g.ammo);
			else
				t[0] = 0;
			const float aw = t[0] ? ui.TextW(t, cmdui::F_MONO, 26) + ui.S(12) : 0;
			ui.Text(end, gy, t, cmdui::F_MONO, 26, empty ? cmdui::BAD : (loading ? cmdui::WARN : cmdui::TEXT), 255, cmdui::AL_RIGHT, 0, true);
			ui.Text(tx, gy - ui.S(2), g.name, cmdui::F_BODY_BOLD, 21, empty ? cmdui::BAD : cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true, true, end - aw - tx);
			ui.Rect(tx, gy + ui.S(12), end - aw - tx, fmaxf(2, ui.S(2)), cmdui::LINE, 255);
			ui.Rect(tx, gy + ui.S(12), (end - aw - tx) * (g.ready > 1 ? 1 : g.ready), fmaxf(2, ui.S(2)), empty ? cmdui::BAD : (ready ? cmdui::GOOD : cmdui::WARN), 255);
		}
		// the seats
		const float sy = y + H - ui.S(60);
		ui.Text(x + ui.S(18), sy, "SEATS", cmdui::F_DISPLAY, 11, cmdui::MUTED, 255, cmdui::AL_LEFT, 2, true, false);
		float sx = x + ui.S(78);
		for (int i = 0; i < v.seats && i < 8; i++)
		{
			char k[4];
			snprintf(k, sizeof(k), "%d", i + 1);
			const float kw = kit.Keycap(sx, sy - ui.S(11), k, 22, v.seat[i] == SEAT_MINE ? cmdui::ST_HOT : (v.seat[i] == SEAT_TAKEN ? cmdui::ST_OFF : cmdui::ST_NORMAL), 13);
			if (v.armed[i])
				ui.Rect(sx + ui.S(4), sy + ui.S(13), kw - ui.S(8), fmaxf(2, ui.S(2)), cmdui::ORANGE, 255); // a gun is there
			sx += kw + ui.S(5);
		}
		if (v.flares >= 0)
		{
			float fx = right - ui.S(18);
			for (int i = v.flaresMax - 1; i >= 0; i--, fx -= ui.S(15))
				ui.Circle(fx - ui.S(5), sy, ui.S(5), i < v.flares ? cmdui::ORANGE : cmdui::LINE, 255);
			ui.Text(fx - ui.S(2), sy, v.decoyName, cmdui::F_DISPLAY, 11, v.flares ? cmdui::MUTED : cmdui::BAD, 255, cmdui::AL_RIGHT, 2, true, false);
		}
		ui.Rect(x + ui.S(18), y + H - ui.S(42), W - ui.S(36), 1, cmdui::LINE, 255);
		// the keys
		float kx = x + ui.S(18);
		const float ky = y + H - ui.S(21);
		for (int i = 0; i < v.hints; i++)
		{
			const float need = ui.TextW(v.hint[i].key, cmdui::F_MONO, 13) + ui.S(18) + ui.TextW(v.hint[i].what, cmdui::F_BODY, 19);
			if (kx + need > right - ui.S(8))
				break;
			kx += kit.Keycap(kx, ky - ui.S(10), v.hint[i].key, 20, cmdui::ST_NORMAL, 13) + ui.S(6);
			ui.Text(kx, ky, v.hint[i].what, cmdui::F_BODY, 19, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true);
			kx += ui.TextW(v.hint[i].what, cmdui::F_BODY, 19) + ui.S(14);
		}
		return head;
	}

	// Where a hit came from: a red arc round the middle of the screen, `off` degrees to the left of where he looks, `left` of its time to go.
	void Hurt(float off, float left)
	{
		const float cx = ui.G().Width() / 2.0f, cy = ui.G().Height() / 2.0f, r0 = ui.S(118), r1 = ui.S(134);
		const int al = (int)(230 * fminf(1.0f, left * 1.6f));
		const float D = 0.01745329f, wide = 24;
		for (int i = 0; i < 6; i++)
		{
			const float a = (off - wide + i * (wide / 3)) * D, b = (off - wide + (i + 1) * (wide / 3)) * D;
			const float in0 = 1.0f - fabsf((float)i - 3.0f) / 8.0f, in1 = 1.0f - fabsf((float)i - 2.0f) / 8.0f; // it narrows to its ends
			const float o0 = r0 + (r1 - r0) * in0, o1 = r0 + (r1 - r0) * in1;
			cmdui::Pt p[4] = {{cx - sinf(a) * r0, cy - cosf(a) * r0}, {cx - sinf(b) * r0, cy - cosf(b) * r0}, {cx - sinf(b) * o1, cy - cosf(b) * o1}, {cx - sinf(a) * o0, cy - cosf(a) * o0}};
			ui.Poly(p, 4, cmdui::BAD, al);
		}
	}

	// The sight: the ring and its cross, and where the gun points (gx, gy) while it is still turning.
	void Sight(bool gun, float gx, float gy, bool on, bool limit = false)
	{
		const float cx = ui.G().Width() / 2.0f, cy = ui.G().Height() / 2.0f, t = fmaxf(1, ui.S(1.5f)), a = ui.S(7), b = ui.S(20);
		for (int k = 0; k < 2; k++) // a dark edge first, for bright sand and snow
		{
			const float o = k ? 0.0f : fmaxf(1, ui.S(1));
			const cmdui::Rgb c = k ? cmdui::TEXT : cmdui::BG;
			const int al = k ? 230 : 170;
			ui.Rect(cx - b - o, cy - t / 2 - o, b - a + 2 * o, t + 2 * o, c, al);
			ui.Rect(cx + a - o, cy - t / 2 - o, b - a + 2 * o, t + 2 * o, c, al);
			ui.Rect(cx - t / 2 - o, cy - b - o, t + 2 * o, b - a + 2 * o, c, al);
			ui.Rect(cx - t / 2 - o, cy + a - o, t + 2 * o, b - a + 2 * o, c, al);
		}
		if (!gun)
			return;
		// where the rounds go: green on the crosshair, orange while the gun follows, red with a line to it when it can go no further that way
		const cmdui::Rgb g = limit ? cmdui::BAD : (on ? cmdui::GOOD : cmdui::ORANGE);
		const float r = ui.S(11), l = ui.S(6), th = fmaxf(2, ui.S(2));
		for (int i = 0; i < 4; i++) // four corners
		{
			const float sx = (i & 1) ? 1.0f : -1.0f, sy = (i & 2) ? 1.0f : -1.0f;
			ui.Rect(sx > 0 ? gx + r - l : gx - r, sy > 0 ? gy + r - th : gy - r, l, th, g, 240);
			ui.Rect(sx > 0 ? gx + r - th : gx - r, sy > 0 ? gy + r - l : gy - r, th, l, g, 240);
		}
		const float dx = gx - cx, dy = gy - cy, far_ = sqrtf(dx * dx + dy * dy), from = b + ui.S(6), to = far_ - r - ui.S(4);
		if (!limit || to <= from)
			return;
		const float dot = fmaxf(2, ui.S(3)), step = ui.S(11);
		for (float d = from; d <= to; d += step)
			ui.Rect(cx + dx * d / far_ - dot / 2, cy + dy * d / far_ - dot / 2, dot, dot, g, 220);
		ui.Text(gx, gy + r + ui.S(16), "GUN AT ITS LIMIT", cmdui::F_DISPLAY, 12, g, 255, cmdui::AL_CENTRE, 1.4f, true);
	}

	void DrawRange(const Range& r)
	{
		const cmdui::Rgb c = r.kind == 1 ? cmdui::GOOD : (r.kind == 2 ? cmdui::WARN : cmdui::BAD);
		const float x = ui.G().Width() / 2.0f + ui.S(76), y = ui.G().Height() / 2.0f - ui.S(52), h = ui.S(r.target[0] ? 78.0f : 52.0f);
		float w = fmaxf((float)ui.TextW(r.title, cmdui::F_DISPLAY, 13, 1.8f), (float)ui.TextW(r.line, cmdui::F_MONO, 18));
		if (r.target[0])
			w = fmaxf(w, (float)ui.TextW(r.target, cmdui::F_BODY, 19));
		w += ui.S(26);
		kit.Slab(x, y, w, h, 7, cmdui::BG, 214, &c, 235);
		ui.Text(x + ui.S(12), y + ui.S(16), r.title, cmdui::F_DISPLAY, 13, c, 255, cmdui::AL_LEFT, 1.8f, true);
		ui.Text(x + ui.S(12), y + ui.S(37), r.line, cmdui::F_MONO, 18, cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true);
		if (r.target[0])
			ui.Text(x + ui.S(12), y + ui.S(62), r.target, cmdui::F_BODY, 19, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true);
	}
};
} // namespace h9vehhud
