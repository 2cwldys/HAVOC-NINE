// ---- H9 windows: where they lie, the rules alone, with no engine (tested by tests/windows_test.cpp) --------------------------------------
// Every window and panel of H9's is on one Desk. Each says every frame where it would lie and how large it is (Show), and is told where it
// lies:
//   where the player has put it (Book: the cvar cl_h9_windows), or
//   its own place while that is free, or
//   the nearest free room.
// The desk also has the order the windows lie in, the one in focus, the one the mouse holds, and the shape of the light from the wrist.
#pragma once

#include <math.h>
#include <stdio.h>
#include <string.h>

namespace h9win
{
const int KEY_LEN = 28;    // a window's name in the cvar, with its end
const int KEPT_MAX = 24;   // places kept; the one put longest ago goes first
const int TEXT_LEN = 1100; // the cvar's text, with its end
const int WINS_MAX = 64;
const int TAKEN_MAX = WINS_MAX + 16;
const int GAP = 8;         // pixels between a window and the one it makes room for
const int DRAG_START = 4;  // pixels the mouse moves before a press on a panel moves it
const int GRAB_LEAST = 14; // a thinner panel can be taken hold of this high

inline int Min(int a, int b) { return a < b ? a : b; }
inline int Max(int a, int b) { return a > b ? a : b; }
inline int Clamp(int v, int lo, int hi) { return v > hi ? (hi < lo ? lo : hi) : (v < lo ? lo : v); }
inline int Round(float f) { return (int)floorf(f + 0.5f); }

struct Box
{
	int x, y, w, h;
	int R() const { return x + w; }
	int B() const { return y + h; }
	bool Has(int px, int py) const { return px >= x && py >= y && px < x + w && py < y + h; }
	bool operator==(const Box& b) const { return x == b.x && y == b.y && w == b.w && h == b.h; }
};

inline bool Meet(const Box& a, const Box& b) { return a.x < b.R() && b.x < a.R() && a.y < b.B() && b.y < a.B(); }
inline Box Around(const Box& a, const Box& b)
{
	const int x = Min(a.x, b.x), y = Min(a.y, b.y);
	return {x, y, Max(a.R(), b.R()) - x, Max(a.B(), b.B()) - y};
}
inline Box OnScreen(Box b, int sw, int sh)
{
	b.x = Clamp(b.x, 0, sw - b.w);
	b.y = Clamp(b.y, 0, sh - b.h);
	return b;
}
// More than a quarter of it is off the screen
inline bool Off(const Box& b, int sw, int sh)
{
	return b.x < -b.w / 4 || b.y < -b.h / 4 || b.R() > sw + b.w / 4 || b.B() > sh + b.h / 4;
}

// ---- a place the player has put a window in -----------------------------------------------------------------------------------------------

// How far it is from the side of the screen it is nearest to, in ten-thousandths of the screen's width and height: "l" the left side, "r" the
// right one, "c" the middle; "t" the top, "b" the bottom. So it stays by that side on any screen and while it grows and shrinks.
struct Place
{
	char h, v; // 0: none
	int x, y;
};

inline int Part(int v, int of) { return of > 0 ? Round(v * 10000.0f / of) : 0; }
inline int Pixels(int part, int of) { return Round(part * (float)of / 10000.0f); }

inline Place PlaceOf(const Box& b, int sw, int sh)
{
	Place p;
	const int mx = b.x * 2 + b.w, my = b.y * 2 + b.h; // twice its middle
	p.h = mx * 3 < sw * 2 ? 'l' : (mx * 3 > sw * 4 ? 'r' : 'c');
	p.v = my * 3 > sh * 4 ? 'b' : 't';
	p.x = Part(p.h == 'l' ? b.x : p.h == 'r' ? sw - b.R() : b.x - (sw - b.w) / 2, sw);
	p.y = Part(p.v == 't' ? b.y : sh - b.B(), sh);
	return p;
}

// Where a window of this size lies then, whole on the screen; false when the place is off this screen: the window has its own place again
inline bool BoxAt(const Place& p, int w, int h, int sw, int sh, Box& out)
{
	const int x = Pixels(p.x, sw), y = Pixels(p.y, sh);
	const Box b = {p.h == 'l' ? x : p.h == 'r' ? sw - w - x : (sw - w) / 2 + x, p.v == 'b' ? sh - h - y : y, w, h};
	if (!p.h || Off(b, sw, sh))
		return false;
	out = OnScreen(b, sw, sh);
	return true;
}

// The places kept, as the cvar has them: "status=l83t1200 ms.stats=c-40t900". What cannot be read is left out.
struct Book
{
	struct Kept
	{
		char key[KEY_LEN];
		Place p;
	};
	Kept kept[KEPT_MAX];
	int count;

	void Clear() { count = 0; }
	const Place* Find(const char* key) const
	{
		for (int i = 0; i < count; i++)
			if (!strcmp(kept[i].key, key))
				return &kept[i].p;
		return nullptr;
	}
	void Remove(int i)
	{
		memmove(&kept[i], &kept[i + 1], sizeof(Kept) * (count - i - 1));
		count--;
	}
	void Set(const char* key, const Place& p)
	{
		for (int i = 0; i < count; i++)
			if (!strcmp(kept[i].key, key))
			{
				Remove(i);
				break;
			}
		if (count == KEPT_MAX)
			Remove(0);
		snprintf(kept[count].key, KEY_LEN, "%s", key);
		kept[count++].p = p;
	}
	void Read(const char* s)
	{
		Clear();
		while (s && *s)
		{
			char key[KEY_LEN];
			Place p;
			int used = 0;
			if (sscanf(s, " %27[a-z0-9._-]=%c%6d%c%6d%n", key, &p.h, &p.x, &p.v, &p.y, &used) == 5 && used > 0 && (s[used] == ' ' || !s[used]) &&
				(p.h == 'l' || p.h == 'c' || p.h == 'r') && (p.v == 't' || p.v == 'b') && p.x >= -10000 && p.x <= 10000 && p.y >= -10000 && p.y <= 10000)
				Set(key, p);
			while (*s == ' ')
				s++;
			while (*s && *s != ' ')
				s++;
		}
	}
	void Write(char* out, int size) const
	{
		int n = 0;
		out[0] = 0;
		for (int i = 0; i < count; i++)
		{
			const Kept& k = kept[i];
			const int len = snprintf(out + n, size - n, "%s%s=%c%d%c%d", i ? " " : "", k.key, k.p.h, k.p.x, k.p.v, k.p.y);
			if (len < 0 || len >= size - n)
			{
				out[n] = 0;
				return;
			}
			n += len;
		}
	}
};

// ---- free room ----------------------------------------------------------------------------------------------------------------------------

inline bool Free(const Box& b, const Box* taken, int n)
{
	for (int i = 0; i < n; i++)
		if (Meet(b, taken[i]))
			return false;
	return true;
}

// The place nearest to `want` inside `area` that meets nothing taken: beside, over or under one of them, or at a side of the area
inline bool FindRoom(const Box& want, const Box& area, const Box* taken, int n, Box& out)
{
	int xs[TAKEN_MAX * 2 + 3], ys[TAKEN_MAX * 2 + 3], nx = 0, ny = 0;
	const int x1 = area.R() - want.w, y1 = area.B() - want.h;
	auto add = [](int* a, int& count, int v, int lo, int hi) {
		if (v < lo || v > hi)
			return;
		for (int i = 0; i < count; i++)
			if (a[i] == v)
				return;
		a[count++] = v;
	};
	add(xs, nx, want.x, area.x, x1);
	add(xs, nx, area.x, area.x, x1);
	add(xs, nx, x1, area.x, x1);
	add(ys, ny, want.y, area.y, y1);
	add(ys, ny, area.y, area.y, y1);
	add(ys, ny, y1, area.y, y1);
	n = Min(n, TAKEN_MAX);
	for (int i = 0; i < n; i++)
	{
		add(xs, nx, taken[i].R() + GAP, area.x, x1);
		add(xs, nx, taken[i].x - GAP - want.w, area.x, x1);
		add(ys, ny, taken[i].B() + GAP, area.y, y1);
		add(ys, ny, taken[i].y - GAP - want.h, area.y, y1);
	}
	float best = -1.0f;
	for (int i = 0; i < nx; i++)
		for (int j = 0; j < ny; j++)
		{
			const float dx = (float)(xs[i] - want.x), dy = (float)(ys[j] - want.y), d = dx * dx + dy * dy;
			const Box b = {xs[i], ys[j], want.w, want.h};
			if ((best >= 0.0f && d >= best) || !Free(b, taken, n))
				continue;
			best = d;
			out = b;
		}
	return best >= 0.0f;
}

// ---- the desk -----------------------------------------------------------------------------------------------------------------------------

enum Kind
{
	PART,   // a part of TS's own HUD rows (the shield by the health box): moved by hand alone
	HUD,    // a panel that stays: makes room for a window, and for a menu that has no other, and goes back when it can
	MENU,   // a panel that opens on the number keys: makes room for the others, and stays there until it closes
	WINDOW, // a window with the mouse: finds its room when it opens, and then keeps still
	NOTE    // comes and goes: nothing makes room for it; it makes room, and goes back when it can
};

enum Grip
{
	GRIP_OWN = -1, // it handles the mouse itself
	GRIP_ALL = 0   // more: the pixels from its top that it is taken hold of by
};

class Desk
{
public:
	struct Win
	{
		char key[KEY_LEN];
		int kind, grip, group; // the windows of one group are drawn together, and lie beside each other by themselves
		Box want, rest, box;   // its own place; where it goes; where it is drawn
		int seen;              // the frame it was last shown
		float at;              // and when
		bool open, placed, rigid, decide;
		int ox, oy;            // how far the room it found is from its own place
		float ex, ey;          // the same on the way there
		unsigned int none;     // what was taken when there was no room
		int z;
		int corner; // this many pixels at its bottom right corner change its size (a square one); 0: none
	};

	Book book;
	bool on;      // false: every window lies in its own place
	bool changed; // the book has a new place in it
	int focus, drag;
	int size, side; // the window the mouse makes larger or smaller, -1 none, and how wide he wants it
	void (*lifted)(int id) = nullptr; // the window is drawn over all the others from now on

	Desk() { Clear(); }
	void Clear()
	{
		memset(m_win, 0, sizeof(m_win));
		m_count = m_frame = m_extras = m_top = 0;
		m_sw = m_sh = 0;
		m_now = m_dt = 0.0f;
		m_area = {0, 0, 0, 0};
		book.Clear();
		on = true;
		changed = m_moved = false;
		focus = drag = size = -1;
		side = 0;
	}

	// The window of this name; a new name takes the place of one not seen for longest when there are too many
	int Add(const char* key, int kind, int grip = GRIP_ALL, int group = 0)
	{
		int at = -1;
		for (int i = 0; i < m_count; i++)
			if (!strcmp(m_win[i].key, key))
				at = i;
		if (at < 0)
		{
			if (m_count < WINS_MAX)
				at = m_count++;
			else
			{
				at = WINS_MAX - 1;
				for (int i = WINS_MAX / 2; i < WINS_MAX; i++) // the first half are H9's own, the rest a server's
					if (m_win[i].seen < m_win[at].seen)
						at = i;
				if (focus == at)
					focus = -1;
				if (drag == at)
					drag = -1;
				if (size == at)
					size = -1;
			}
			memset(&m_win[at], 0, sizeof(Win));
			snprintf(m_win[at].key, KEY_LEN, "%s", key);
			m_win[at].seen = -10;
			m_win[at].z = ++m_top;
		}
		m_win[at].kind = kind;
		m_win[at].grip = grip;
		m_win[at].group = group;
		return at;
	}

	// Once a frame, before any Show. area: what TS's HUD leaves free; extras: what is taken there by it. mouse: a window has it.
	void Frame(int sw, int sh, const Box& area, const Box* extras, int count, float now, float dt, bool mouse)
	{
		m_frame++;
		if (sw != m_sw || sh != m_sh)
			Again();
		m_sw = sw;
		m_sh = sh;
		m_area = area;
		m_now = now;
		m_dt = dt < 0.0f || dt > 0.2f ? 0.2f : dt;
		m_extras = Min(count, TAKEN_MAX - WINS_MAX - 2);
		for (int i = 0; i < m_extras; i++)
			m_extra[i] = extras[i];
		if ((drag >= 0 && (!mouse || !Shown(drag))) || (size >= 0 && (!mouse || !Shown(size))))
			Release();
		if (focus >= 0 && (!Shown(focus) || (!mouse && m_win[focus].kind != WINDOW)))
			focus = -1;
	}

	// Every window looks for its place afresh: the screen or the book is another
	void Again()
	{
		for (int i = 0; i < m_count; i++)
			m_win[i].decide = true;
	}

	// Drawn in this frame or the last one
	bool Shown(int id) const { return id >= 0 && id < m_count && m_frame - m_win[id].seen <= 1; }
	const Win& Get(int id) const { return m_win[id]; }
	bool Placed(int id) const
	{
		Box b;
		const Place* p = on && id >= 0 ? book.Find(m_win[id].key) : nullptr;
		return drag == id || (p && BoxAt(*p, Max(1, m_win[id].want.w), Max(1, m_win[id].want.h), m_sw, m_sh, b));
	}

	// A window that is drawn in this frame: its own place and size, and where it lies. own: 1 the window keeps its place itself and the player
	// has put it there, 0 it keeps it itself and he has not, -1 it is kept in the book, 2 it lies there because another window of its group does.
	// One that has just come up is in front of the others, and a window with the mouse has the focus then.
	Box Show(int id, const Box& want, int own = -1)
	{
		Win& w = m_win[id];
		const bool fresh = !w.open || m_now - w.at > 0.5f || m_now < w.at;
		const bool resized = want.w != w.want.w || want.h != w.want.h;
		if (fresh)
		{
			w.open = true;
			w.ox = w.oy = 0;
			w.rigid = false;
		}
		const bool decide = fresh || resized || w.decide;
		w.seen = m_frame;
		w.at = m_now;
		w.want = want;
		w.decide = false;
		if (fresh && on && w.kind >= MENU)
			Raise(id);
		if (fresh && w.kind == WINDOW)
			focus = id;
		if (size == id) // its top left corner stays where it was
			return w.rest = w.box = {m_from.x, m_from.y, want.w, want.h};
		if (drag == id && !m_moved)
			return w.box = {w.box.x, w.box.y, want.w, want.h};

		Box b = want;
		const Place* p = own < 0 ? book.Find(w.key) : nullptr;
		w.placed = on && (own == 1 || drag == id || (p && BoxAt(*p, want.w, want.h, m_sw, m_sh, b)));
		if (drag == id)
			b = OnScreen({w.box.x, w.box.y, want.w, want.h}, m_sw, m_sh);
		if (own == 2)
			w.rigid = true;
		if (w.placed || own == 2 || !on)
		{
			w.ox = w.oy = 0;
			w.ex = (float)(b.x - want.x);
			w.ey = (float)(b.y - want.y);
			if (own >= 0 || !on)
				w.ex = w.ey = 0.0f;
			return w.rest = w.box = b;
		}
		if (w.kind != PART && (decide || (w.kind != WINDOW && drag < 0)))
			Decide(id, fresh, decide);
		if (fresh)
		{
			w.ex = (float)w.ox;
			w.ey = (float)w.oy;
		}
		Ease(w.ex, w.ox);
		Ease(w.ey, w.oy);
		w.rest = {want.x + w.ox, want.y + w.oy, want.w, want.h};
		w.box = {want.x + Round(w.ex), want.y + Round(w.ey), want.w, want.h};
		if (w.ex != 0.0f || w.ey != 0.0f)
			w.box = OnScreen(w.box, m_sw, m_sh);
		return w.box;
	}

	void Corner(int id, int pixels) { m_win[id].corner = pixels; }

	// The window is only a part of what was shown for it
	void Is(int id, const Box& b) { m_win[id].box = m_win[id].rest = b; }

	// The window has been moved by its own hand, and is kept in the book
	void Put(int id, const Box& b)
	{
		if (!on)
			return;
		m_win[id].box = m_win[id].rest = b;
		book.Set(m_win[id].key, PlaceOf(b, m_sw, m_sh));
		changed = true;
	}

	// One window goes back to its own place
	void Forget(int id)
	{
		if (drag == id)
			drag = -1;
		if (size == id)
			size = -1;
		for (int i = 0; i < book.count; i++)
			if (!strcmp(book.kept[i].key, m_win[id].key))
			{
				book.Remove(i);
				changed = true;
				break;
			}
		m_win[id].decide = true;
	}

	void ResetPlaces()
	{
		drag = size = -1;
		book.Clear();
		changed = true;
		Again();
	}

	// Two windows lie over each other, and the player has put neither there
	bool Crowded(int a, int b) const { return on && Shown(a) && Shown(b) && !m_win[a].placed && !m_win[b].placed && Meet(m_win[a].rest, m_win[b].rest); }

	// ---- the mouse

	// The window at a point that lies over the others there, -1 for none
	int At(int x, int y) const
	{
		int best = -1;
		for (int i = 0; i < m_count; i++)
		{
			const Win& w = m_win[i];
			Box b = w.box;
			if (w.grip != GRIP_OWN && b.h < GRAB_LEAST)
			{
				b.y -= (GRAB_LEAST - b.h) / 2;
				b.h = GRAB_LEAST;
			}
			if (Shown(i) && b.Has(x, y) && (best < 0 || Over(i, best)))
				best = i;
		}
		return best;
	}
	bool Over(int a, int b) const
	{
		const bool pa = m_win[a].kind == PART, pb = m_win[b].kind == PART; // these are drawn with TS's HUD, under every panel
		return pa != pb ? pb : m_win[a].z > m_win[b].z;
	}

	// To the front, the others of its group just under it
	void Raise(int id)
	{
		for (int i = 0; i < m_count && m_win[id].group; i++)
			if (i != id && m_win[i].group == m_win[id].group && Shown(i))
				Lift(i);
		Lift(id);
	}

	// The left button goes down. The window there comes to the front and has the focus. True when the press is the desk's: the window is held
	// now, or it is one that has no use for a press. `hit` is that window, -1 for none.
	bool Press(int x, int y, int& hit)
	{
		hit = on ? At(x, y) : -1;
		if (hit < 0)
			return false;
		const Win& w = m_win[hit];
		Raise(hit);
		focus = hit;
		if (w.corner > 0 && x >= w.box.R() - w.corner && y >= w.box.B() - w.corner)
		{
			size = hit;
			side = w.box.w;
			m_px = x;
			m_py = y;
			m_from = w.box;
			return true;
		}
		if (w.grip == GRIP_OWN || (w.grip > 0 && y >= w.box.y + w.grip))
			return false;
		drag = hit;
		m_moved = false;
		m_px = x;
		m_py = y;
		m_from = w.box;
		return true;
	}
	void Move(int x, int y)
	{
		if (size >= 0)
		{
			// a square: both ways count, and it stays on the screen
			side = Clamp(m_from.w + (x - m_px + y - m_py) / 2, 1, Min(m_sw - m_from.x, m_sh - m_from.y));
			return;
		}
		if (drag < 0 || (!m_moved && (x - m_px) * (x - m_px) + (y - m_py) * (y - m_py) < DRAG_START * DRAG_START))
			return;
		m_moved = true;
		Win& w = m_win[drag];
		w.box = w.rest = OnScreen({m_from.x + x - m_px, m_from.y + y - m_py, w.want.w, w.want.h}, m_sw, m_sh);
	}
	void Release()
	{
		if (size >= 0)
		{
			const int id = size;
			size = -1;
			if (book.Find(m_win[id].key)) // where he had put it, from the side of the screen it is by now
				Put(id, m_win[id].box);
		}
		if (drag >= 0 && m_moved)
			Put(drag, m_win[drag].box);
		drag = -1;
		m_moved = false;
	}

	// The window the light of the wrist goes to: the one that is moved, the one in focus, else the window in front, else `menu`; -1 for none
	int Lit(int menu) const
	{
		if (drag >= 0)
			return drag;
		if (focus >= 0 && Shown(focus))
			return focus;
		int best = -1;
		for (int i = 0; i < m_count; i++)
			if (m_win[i].kind == WINDOW && Shown(i) && (best < 0 || Over(i, best)))
				best = i;
		return best >= 0 ? best : (Shown(menu) ? menu : -1);
	}

private:
	void Lift(int id)
	{
		m_win[id].z = ++m_top;
		if (lifted)
			lifted(id);
	}
	void Ease(float& e, int to) const
	{
		const float d = to - e;
		e = fabsf(d) < 1.0f ? (float)to : e + d * (m_dt * 12.0f > 1.0f ? 1.0f : m_dt * 12.0f);
	}

	bool MakesRoom(int a, int b) const
	{
		const Win &w = m_win[a], &o = m_win[b];
		if (a == b || !Shown(b) || (w.group && w.group == o.group && !o.placed))
			return false;
		switch (w.kind)
		{
		case HUD: return o.kind == PART || o.kind == WINDOW || (o.kind != NOTE && (o.placed || o.rigid)) || (o.kind == HUD && b < a);
		case MENU: return o.kind == PART || o.kind == HUD || o.kind == WINDOW || (o.kind == MENU && (o.placed || b < a));
		case WINDOW: return o.kind == HUD || o.kind == MENU || o.kind == WINDOW;
		case NOTE: return o.kind != NOTE || o.placed || b < a;
		}
		return false;
	}

	void Decide(int id, bool fresh, bool again)
	{
		Win& w = m_win[id];
		if (w.rigid && !again)
			return;
		w.rigid = false;
		Box taken[TAKEN_MAX];
		int n = 0;
		for (int i = 0; i < m_count; i++)
			if (MakesRoom(id, i))
				taken[n++] = m_win[i].rest;
		const bool free = Free(w.want, taken, n);
		if (free && (fresh || again || w.kind == HUD || w.kind == NOTE || (!w.ox && !w.oy)))
		{
			w.ox = w.oy = 0;
			return;
		}

		// new room is also clear of the crosshair and of TS's own HUD, when its own place is
		const int cw = m_sw * 12 / 100, ch = m_sh * 6 / 100, aw = m_sw * 2 / 100, ah = m_sh * 3 / 100;
		const Box cross[2] = {{m_sw / 2 - cw, m_sh / 2 - ch, cw * 2, ch * 2}, {m_sw / 2 - aw, m_sh / 2 - ah, aw * 2, ah * 2}};
		for (const Box& c : cross)
			if (!Meet(w.want, c))
				taken[n++] = c;
		for (int i = 0; i < m_extras; i++)
			if (!Meet(w.want, m_extra[i]))
				taken[n++] = m_extra[i];
		const Box safe = {m_area.x + GAP, m_area.y, m_area.w - 2 * GAP, m_area.h}, all = {4, 4, m_sw - 8, m_sh - 8};
		const Box area = Around(w.kind == WINDOW ? all : safe, OnScreen(w.want, m_sw, m_sh));
		const Box cur = {w.want.x + w.ox, w.want.y + w.oy, w.want.w, w.want.h};
		if ((w.ox || w.oy) && Free(cur, taken, n) && Around(area, cur) == area)
			return;

		unsigned int sum = 2166136261u;
		auto mix = [&sum](const Box& b) {
			const int v[4] = {b.x, b.y, b.w, b.h};
			for (int k : v)
				sum = (sum ^ (unsigned int)k) * 16777619u;
		};
		mix(w.want);
		mix(area);
		for (int i = 0; i < n; i++)
			mix(taken[i]);
		Box room;
		if (sum != w.none && FindRoom(w.want, area, taken, n, room))
		{
			w.ox = room.x - w.want.x;
			w.oy = room.y - w.want.y;
			return;
		}
		w.none = sum;
		w.ox = w.oy = 0;
		w.rigid = w.kind == MENU || w.kind == WINDOW;
	}

	Win m_win[WINS_MAX];
	int m_count, m_frame, m_top;
	int m_sw, m_sh;
	Box m_area, m_extra[TAKEN_MAX - WINS_MAX];
	int m_extras;
	float m_now, m_dt;
	bool m_moved;
	int m_px, m_py;
	Box m_from;
};

// ---- the light from the wrist -------------------------------------------------------------------------------------------------------------

// What the light shines on: the window itself, wherever it moves; a change to another one takes a moment, from where the light was
struct Follow
{
	int id; // -1: the light is out
	float d[4];
	Box at;

	void Out() { id = -1; }
	Box Step(int to, const Box& b, float dt)
	{
		const int v[4] = {b.x, b.y, b.w, b.h}, was[4] = {at.x, at.y, at.w, at.h};
		const float k = expf(-(dt < 0.0f ? 0.0f : dt) * 9.0f);
		int r[4];
		for (int i = 0; i < 4; i++)
		{
			d[i] = id < 0 ? 0.0f : (id != to ? (float)(was[i] - v[i]) : d[i]) * k;
			if (fabsf(d[i]) < 0.5f)
				d[i] = 0.0f;
			r[i] = v[i] + Round(d[i]);
		}
		id = to;
		return at = {r[0], r[1], r[2], r[3]};
	}
};

// The light from a point to the nearest side of a window: narrow at the point, up to `half` to each side at the window, fainter on the way,
// with a soft side (three widths). It ends at the window's edge. Drawn as thin boxes, fill(x, y, w, h, alpha).
template <class Fill>
inline void Beam(int sx, int sy, const Box& win, int half, float strength, Fill fill)
{
	const int hx = Min(win.w / 2, half), hy = Min(win.h / 2, half);
	const float cx = (float)Clamp(sx, win.x + hx, win.R() - hx), cy = (float)Clamp(sy, win.y + hy, win.B() - hy);
	const float dx = cx - sx, dy = cy - sy;
	// how much of the way to the middle of what is lit lies before the window's edge
	float in = 0.0f;
	if (sx < win.x || sx > win.R())
		in = ((sx < win.x ? win.x : win.R()) - sx) / dx;
	if (sy < win.y || sy > win.B())
		in = fmaxf(in, ((sy < win.y ? win.y : win.B()) - sy) / dy);
	const float full = sqrtf(dx * dx + dy * dy), len = full * in;
	if (len < 12.0f)
		return;
	strength *= len < 40.0f ? (len - 12.0f) / 28.0f : 1.0f;

	// the outline of the point and the lit part of the window, along the longer way (u) and across it (v)
	const bool rows = fabsf(dy) >= fabsf(dx);
	const float px[8] = {sx - 4.0f, sx + 4.0f, sx - 4.0f, sx + 4.0f, cx - hx, cx + hx, cx - hx, cx + hx};
	const float py[8] = {sy - 4.0f, sy - 4.0f, sy + 4.0f, sy + 4.0f, cy - hy, cy - hy, cy + hy, cy + hy};
	const float *pu = rows ? py : px, *pv = rows ? px : py;
	const float su = (float)(rows ? sy : sx), sv = (float)(rows ? sx : sy), du = rows ? dy : dx, dv = rows ? dx : dy;
	const int dir = du < 0.0f ? -1 : 1, reach = (int)(fabsf(du)) + (rows ? hy : hx);
	const int u0 = rows ? win.y : win.x, u1 = rows ? win.B() : win.R(), v0 = rows ? win.x : win.y, v1 = rows ? win.R() : win.B();
	const int step = Max(2, (int)(reach / (48.0f + 96.0f * fabsf(dv / du)))); // thinner the more it leans, so that its sides stay straight
	for (int i = 0; i < reach; i += step)
	{
		int a = rows ? sy : sx, b = a + dir * i;
		a = Min(b, b + dir * step); // this strip, a to b
		b = a + step;
		// a strip ends where the window begins
		if (a < u0 && b > u0)
			b = u0;
		if (a < u1 && b > u1)
			a = u1;
		const float u = (a + b) * 0.5f;
		float lo = 1e9f, hi = -1e9f;
		for (int p = 0; p < 8; p++)
			for (int q = p + 1; q < 8; q++)
			{
				const float ua = pu[p], ub = pu[q];
				if ((ua < u && ub < u) || (ua > u && ub > u) || ua == ub)
					continue;
				const float v = pv[p] + (pv[q] - pv[p]) * (u - ua) / (ub - ua);
				lo = fminf(lo, v);
				hi = fmaxf(hi, v);
			}
		if (lo >= hi)
			continue;
		const bool beside = a >= u0 && b <= u1; // the window is in this strip: the light stops at its side
		const float mid = (lo + hi) * 0.5f, wide = (hi - lo) * 0.5f;
		for (int s = 1; s <= 3; s++)
		{
			const int l = Round(mid - wide * s / 3), r = Round(mid + wide * s / 3);
			int from[2] = {l, 1}, to[2] = {r, 0};
			if (beside)
			{
				to[0] = Min(r, v0);
				from[1] = Max(l, v1);
				to[1] = r;
			}
			for (int k = 0; k < 2; k++)
			{
				if (from[k] >= to[k])
					continue;
				const float m = (from[k] + to[k]) * 0.5f;
				const float t = fminf(1.0f, fmaxf(0.0f, ((u - su) * du + (m - sv) * dv) / (full * len)));
				const int alpha = (int)(strength * (26.0f - 14.0f * t));
				if (alpha <= 0)
					continue;
				if (rows)
					fill(from[k], a, to[k] - from[k], b - a, alpha);
				else
					fill(a, from[k], b - a, to[k] - from[k], alpha);
			}
		}
	}
}
} // namespace h9win
// ---- end H9 windows: the rules ------------------------------------------------------------------------------------------------------------
