// ---- H9 Strategy notices: the message, the feed, the history and the place on the screen ---------------------------------------------------
// Strategy's notices (docs\STRATEGY.txt 15.10) are toasts: a small panel each, stacked under the radar at the right, with an icon, a short
// title, one line of detail, the colour of the side it is about, and a priority (info, warning, alert) that sets its colour, its sound and how
// long it stays. The server's plugins send them in the user message H9StNote (ts_strategy.amxx's native st_notify, include\st_api.inc) to a
// game whose userinfo says _h9stn 1; any other game gets the old line in its chat or the centre of its screen.
//
// This file is the arithmetic alone, no engine (tests\stnote_test.cpp feeds it messages and clocks; tests\render_stnote.cpp draws the
// previews): the message byte by byte, the feed (a note that matches one on show merges into it and counts, "x3"; too many new ones in a short
// time go into one "more" toast; the lowest one gives way when the stack is full), the history the player can open again (the Strategy
// window's NOTICES, st_notices), the timing (rise, hold, fade, the slide of the stack), and the column the stack stands in: under the radar
// and whatever else the HUD shows at the top right, beside the Strategy window, above the commander's info box, never over the crosshair.
// A server is untrusted here: every byte is checked and every string cut to the client's own limits.
#pragma once

#include <string.h>
#include <stdio.h>

namespace h9note
{
const int PROTOCOL = 1;     // _h9stn: 1 reads H9StNote op NOTE
const int MSG_MAX = 192;    // bytes a message may have
const int TITLE_LEN = 32;   // a title, 31 characters
const int DETAIL_LEN = 112; // a detail line, 111 characters (two rows at most on screen)
const int PLURAL_LEN = 56;  // the merged detail ("# vehicles lost"), 55 characters
const int SHOW_MAX = 6;     // toasts kept at once (cl_h9_st_notices_max says how many show, 1 to 6)
const int HISTORY = 32;     // notices the history keeps

// H9StNote ops
enum
{
	OP_NOTE = 1,     // byte kind, byte flags (level | F_*), byte side, string title, string detail, string plural
	OP_CLEAR = 2,    // nothing: the toasts and the history go (a new match)
	OP_STATUS = 3,   // the side's status panel, once a second: see ParseStatus
	OP_PROGRESS = 4, // a live line with a bar under the crosshair: see ParseProgress
	OP_STATUS_OFF = 5, // nothing: the status panel goes (the match is over, the mode off)
	OP_SIDES = 6      // both sides for one who picks: see ParseSides
};

// priorities: the two low bits of the flags
enum
{
	LEVEL_INFO = 0,
	LEVEL_WARN = 1,
	LEVEL_ALERT = 2
};

// the flags past the level
enum
{
	F_GOOD = 4,     // good news for the player (the enemy's loss, our gain): the title green, the brighter chime
	F_PERSONAL = 8  // the player's own (a refusal, his kit): shorter, never counts toward the side's rate
};

// The kinds: the icon, and part of what makes two notes the same.
enum
{
	K_INFO = 0,
	K_VEHICLE,   // a vehicle lost, killed, rolled out
	K_BUILDING,  // a building finished, lost, razed
	K_ATTACK,    // something of ours is under attack
	K_ZONE,      // a zone being taken, lost, captured
	K_NODE,      // a resource node, a refinery
	K_CREDITS,   // income, refunds, the pool low
	K_RESEARCH,
	K_FACTORY,   // the vehicle factory's queue
	K_SQUAD,
	K_COMMAND,   // the commander: chosen, resigned, the chair
	K_VOTE,      // a vote, a mutiny
	K_LANCE,     // the Orbital Lance
	K_MEDIC,
	K_RESPAWN,   // respawns cut or back, where one respawns
	K_MATCH,     // the match on, won, lost
	K_TRUCK,     // the command truck
	K_DENIED,    // a refusal
	K_KIT,       // the loadout, the armory
	K_REQUEST,   // a vehicle request
	K_DEMOLITION,
	K_MORE,      // the client's own: the notes the rate held back
	K_HEADSHOT,  // the client's own: the kill feed's head mark
	K_COUNT
};

// How long a note shows, in seconds: it comes up, holds, fades.
const float RISE = 0.28f;
const float FADE = 0.6f;
const float FADE_QUICK = 0.22f; // one pushed out of a full stack
inline float HoldFor(int level, int flags)
{
	if (flags & F_PERSONAL)
		return level >= LEVEL_ALERT ? 5.0f : 3.6f;
	return level >= LEVEL_ALERT ? 9.0f : (level == LEVEL_WARN ? 7.0f : 5.0f);
}

// The rate: a new toast takes a token; there are TOKENS, one comes back every REFILL seconds. An alert never waits for one. A note that finds
// none goes into the "more" toast (and the history) instead of a toast of its own.
const float TOKENS = 3.0f;
const float REFILL = 1.25f;
const float SOUND_GAP = 0.35f;   // at least this long between two sounds, but for an alert
const float HISTORY_MERGE = 20.0f; // a note like the history's newest within this long counts there instead of a new line

enum
{
	SND_NONE = 0,
	SND_INFO,
	SND_GOOD,
	SND_WARN,
	SND_ALERT
};

struct Note
{
	int kind;
	int flags; // level | F_*
	int side;  // the side it is about: 0 none, 1, 2
	char title[TITLE_LEN];
	char detail[DETAIL_LEN];
	char plural[PLURAL_LEN];

	int Level() const { return flags & 3; }
};

// cut copy, never past cap - 1 characters
inline void Copy(char* out, int cap, const char* s)
{
	if (cap <= 0)
		return;
	int i = 0;
	for (; s && s[i] && i < cap - 1; i++)
		out[i] = s[i];
	out[i] = 0;
}

// ---- the message -------------------------------------------------------------------------------------------------------------------------

struct Reader
{
	const unsigned char* p;
	int n, i;
	bool ok;
	Reader(const void* buf, int size) : p((const unsigned char*)buf), n(size < 0 ? 0 : size), i(0), ok(buf != nullptr) {}
	int Byte()
	{
		if (!ok || i + 1 > n)
		{
			ok = false;
			return 0;
		}
		return p[i++];
	}
	// up to its NUL, cut to cap - 1; what is not printable is a '?' (the credit sign 0xA2 is kept: the HUD font draws it)
	void Str(char* out, int cap)
	{
		int o = 0;
		bool ended = false;
		while (ok && i < n)
		{
			const unsigned char c = p[i++];
			if (c == 0)
			{
				ended = true;
				break;
			}
			if (o < cap - 1)
				out[o++] = (char)((c < 32 || (c > 126 && c != 0xA2)) ? '?' : c);
		}
		out[o] = 0;
		if (!ended)
			ok = false;
	}
};

// One message: the op, and for a NOTE the note. False for a message cut short, an unknown op, a kind or level out of range, an empty title.
inline bool Parse(const void* buf, int size, int& op, Note& n)
{
	memset(&n, 0, sizeof(n));
	op = 0;
	if (!buf || size <= 0 || size > MSG_MAX)
		return false;
	Reader r(buf, size);
	op = r.Byte();
	if (!r.ok)
		return false;
	if (op == OP_CLEAR)
		return true;
	if (op != OP_NOTE)
		return false;
	n.kind = r.Byte();
	n.flags = r.Byte();
	n.side = r.Byte();
	r.Str(n.title, TITLE_LEN);
	r.Str(n.detail, DETAIL_LEN);
	r.Str(n.plural, PLURAL_LEN);
	if (!r.ok || n.kind < 0 || n.kind >= K_MORE || (n.flags & 3) > LEVEL_ALERT || (n.flags & ~15) || n.side < 0 || n.side > 4 || !n.title[0])
		return false;
	return true;
}

// ---- the feed ------------------------------------------------------------------------------------------------------------------------------

struct Toast
{
	bool used = false;
	Note note = {};
	int count = 0;         // how many notes it stands for
	float born = 0.0f;     // when it first came
	float last = 0.0f;     // when the last note merged in (the hold counts from here)
	float hold = 0.0f;     // seconds it holds after `last`
	float bump = 0.0f;     // when it last counted up: a short flash
	float dyingAt = -1.0f; // >= 0: pushed out, fading quickly from then
	int seq = 0;           // order of arrival: the newest is on top
	float y = -1.0f;       // where it is drawn now, in pixels below the column's top (slides toward its place); < 0 not placed yet
	char shown[DETAIL_LEN] = {}; // the detail as drawn: the plural with its count, or the latest detail

	float Ends() const { return dyingAt >= 0.0f ? dyingAt + FADE_QUICK : last + hold + FADE; }
	bool Alive(float now) const { return used && now < Ends(); }
	bool Fading(float now) const { return dyingAt >= 0.0f || now >= last + hold; }
};

struct Line // a line of the history
{
	Note note = {};
	int count = 0;
	float first = 0.0f, last = 0.0f;
	char shown[DETAIL_LEN] = {};
};

// The detail with the count: the plural's '#' is the count ("# vehicles lost" -> "3 vehicles lost"); with no plural, the latest detail.
inline void Shown(char* out, int cap, const Note& n, int count)
{
	if (count <= 1 || !n.plural[0])
	{
		Copy(out, cap, n.detail);
		return;
	}
	int o = 0;
	for (const char* s = n.plural; *s && o < cap - 1; s++)
	{
		if (*s == '#')
		{
			char num[12];
			snprintf(num, sizeof(num), "%d", count);
			for (const char* d = num; *d && o < cap - 1; d++)
				out[o++] = *d;
		}
		else
			out[o++] = *s;
	}
	out[o] = 0;
}

inline bool SameKey(const Note& a, const Note& b)
{
	return a.kind == b.kind && a.side == b.side && (a.flags & (F_GOOD | F_PERSONAL)) == (b.flags & (F_GOOD | F_PERSONAL)) && 0 == strcmp(a.title, b.title);
}

struct Feed
{
	Toast t[SHOW_MAX];
	int maxShown = 3;   // cl_h9_st_notices_max (3: the owner wants a minimal HUD)
	float tokens = TOKENS;
	float tokensAt = 0.0f;
	float soundAt = -100.0f;
	int seq = 0;
	Line hist[HISTORY];
	int nHist = 0;      // lines kept, newest at hist[0]
	int unseen = 0;     // lines since the history was last opened
	int heldBack = 0;   // notes the rate put into the "more" toast since it last showed
	int received = 0, refused = 0, merged = 0, limited = 0; // for cl_h9_st_notices_state and the tests

	void Clear()
	{
		const int keep = maxShown;
		*this = Feed();
		maxShown = keep;
	}

	int Live(float now) const
	{
		int c = 0;
		for (const Toast& x : t)
			if (x.Alive(now) && x.dyingAt < 0.0f)
				c++;
		return c;
	}

	Toast* Find(const Note& n, float now)
	{
		for (Toast& x : t)
			if (x.Alive(now) && x.dyingAt < 0.0f && !x.Fading(now) && SameKey(x.note, n))
				return &x;
		return nullptr;
	}

	void Refill(float now)
	{
		if (now < tokensAt)
			tokensAt = now; // the clock went back (a new map)
		tokens += (now - tokensAt) / REFILL;
		if (tokens > TOKENS)
			tokens = TOKENS;
		tokensAt = now;
	}

	void AddHistory(const Note& n, float now)
	{
		if (n.kind == K_MORE)
			return;
		if (nHist > 0 && SameKey(hist[0].note, n) && now - hist[0].last <= HISTORY_MERGE && now >= hist[0].last)
		{
			Line& l = hist[0];
			l.count++;
			l.last = now;
			char plural[PLURAL_LEN];
			Copy(plural, sizeof(plural), l.note.plural);
			l.note = n;
			if (!n.plural[0])
				Copy(l.note.plural, sizeof(l.note.plural), plural);
			Shown(l.shown, sizeof(l.shown), l.note, l.count);
			return;
		}
		for (int i = (nHist < HISTORY ? nHist : HISTORY - 1); i > 0; i--)
			hist[i] = hist[i - 1];
		Line& l = hist[0];
		l.note = n;
		l.count = 1;
		l.first = l.last = now;
		Shown(l.shown, sizeof(l.shown), n, 1);
		if (nHist < HISTORY)
			nHist++;
		unseen++;
	}

	// The slot a new toast goes in: a free one, else one that has faded out; -1 when every slot shows a live toast.
	int FreeSlot(float now)
	{
		for (int i = 0; i < SHOW_MAX; i++)
			if (!t[i].Alive(now))
				return i;
		return -1;
	}

	// The toast that gives way to a note of `level`: the lowest priority, then the oldest; nullptr when every one outranks it.
	Toast* Victim(int level, float now)
	{
		Toast* v = nullptr;
		for (Toast& x : t)
		{
			if (!x.Alive(now) || x.dyingAt >= 0.0f)
				continue;
			if (!v || x.note.Level() < v->note.Level() || (x.note.Level() == v->note.Level() && x.last < v->last))
				v = &x;
		}
		return v && v->note.Level() <= level ? v : nullptr;
	}

	void Start(Toast& x, const Note& n, float now)
	{
		x = Toast();
		x.used = true;
		x.note = n;
		x.count = 1;
		x.born = x.last = x.bump = now;
		x.hold = HoldFor(n.Level(), n.flags);
		x.dyingAt = -1.0f;
		x.seq = ++seq;
		x.y = -1.0f;
		Shown(x.shown, sizeof(x.shown), n, 1);
	}

	// The "more" toast: one for every note the rate or a full stack held back.
	void More(const Note& held, float now)
	{
		heldBack++;
		limited++;
		Note m;
		memset(&m, 0, sizeof(m));
		m.kind = K_MORE;
		m.flags = LEVEL_INFO;
		Copy(m.title, sizeof(m.title), "MORE NOTICES");
		snprintf(m.detail, sizeof(m.detail), "+%d more, latest: %s", heldBack, held.title);
		for (Toast& x : t)
		{
			if (x.Alive(now) && x.dyingAt < 0.0f && x.note.kind == K_MORE)
			{
				x.note = m;
				x.count = heldBack;
				x.last = now;
				Copy(x.shown, sizeof(x.shown), m.detail);
				return;
			}
		}
		int at = FreeSlot(now);
		if (at < 0 || Live(now) >= maxShown)
		{
			Toast* v = Victim(LEVEL_INFO, now);
			if (v)
			{
				v->dyingAt = now;
				if (at < 0)
					at = (int)(v - t);
			}
			else if (Live(now) >= maxShown)
				at = -1; // as many alerts as may show: no line about the rest on top of them
		}
		if (at < 0)
			return; // every slot is an alert: the history has it all
		Start(t[at], m, now);
		t[at].count = heldBack;
	}

	// A note arrives. Returns the sound to play (SND_*): none for a merge, a held-back note, or within SOUND_GAP of the last (but an alert).
	int Push(const Note& n, float now)
	{
		received++;
		Refill(now);
		AddHistory(n, now);
		int snd = SND_NONE;
		const int level = n.Level();

		if (Toast* x = Find(n, now))
		{
			// the same thing again: it counts, takes the latest detail, holds from now, and flashes; a higher level raises it
			merged++;
			x->count++;
			x->last = x->bump = now;
			char plural[PLURAL_LEN];
			Copy(plural, sizeof(plural), x->note.plural);
			const int keepLevel = x->note.Level() > level ? x->note.Level() : level;
			x->note = n;
			x->note.flags = (n.flags & ~3) | keepLevel;
			if (!n.plural[0])
				Copy(x->note.plural, sizeof(x->note.plural), plural);
			x->hold = HoldFor(keepLevel, x->note.flags);
			Shown(x->shown, sizeof(x->shown), x->note, x->count);
			if (level > LEVEL_INFO && keepLevel == level && now - soundAt >= SOUND_GAP * 3)
				snd = level >= LEVEL_ALERT ? SND_ALERT : SND_WARN;
		}
		else
		{
			const bool personal = (n.flags & F_PERSONAL) != 0;
			if (level < LEVEL_ALERT && !personal && tokens < 1.0f)
			{
				More(n, now);
				return SND_NONE;
			}
			if (!personal || level >= LEVEL_ALERT)
				tokens = tokens >= 1.0f ? tokens - 1.0f : 0.0f;
			int at = FreeSlot(now);
			if (at < 0 || Live(now) >= maxShown)
			{
				Toast* v = Victim(level, now);
				if (!v)
				{
					More(n, now);
					return SND_NONE;
				}
				v->dyingAt = now;
				if (at < 0)
					at = (int)(v - t);
			}
			Start(t[at], n, now);
			snd = level >= LEVEL_ALERT ? SND_ALERT : (level == LEVEL_WARN ? SND_WARN : ((n.flags & F_GOOD) ? SND_GOOD : SND_INFO));
		}
		if (snd == SND_NONE)
			return SND_NONE;
		if (snd != SND_ALERT && now - soundAt < SOUND_GAP && now >= soundAt)
			return SND_NONE;
		soundAt = now;
		return snd;
	}

	// The toasts to draw, newest first (the order of the stack, top down).
	int Order(float now, int* out) const
	{
		int c = 0;
		for (int i = 0; i < SHOW_MAX; i++)
			if (t[i].Alive(now))
				out[c++] = i;
		for (int a = 1; a < c; a++)
			for (int b = a; b > 0 && t[out[b]].seq > t[out[b - 1]].seq; b--)
			{
				const int k = out[b];
				out[b] = out[b - 1];
				out[b - 1] = k;
			}
		return c;
	}

	// The history was opened: what it shows is seen, and the "more" toast has done its work.
	void Seen(float now)
	{
		unseen = 0;
		heldBack = 0;
		for (Toast& x : t)
			if (x.Alive(now) && x.note.kind == K_MORE && x.dyingAt < 0.0f)
				x.dyingAt = now;
	}
};

// ---- the status panel and the live lines ---------------------------------------------------------------------------------------------------
// The side's status at the left (what ts_strategy printed there as a HUD text: credits, the commander, zones and refineries, tickets, the
// votes, the respawns cut, the hold to total victory), and up to four live lines under the crosshair (a frame built up, a zone being taken,
// where a building would stand, the Orbital Lance's warning), each a text and a bar.

const int NAME_LEN = 32;
const float STATUS_STALE = 3.0f; // a status not said again in this long is not shown

enum
{
	S_YOU_COMMAND = 1,   // the player is the commander
	S_TICKETS = 2,       // the respawns cost tickets: the count is shown
	S_NO_BARRACKS = 4,   // nobody of the side respawns: no barracks
	S_NO_CREDITS = 8,    // nobody of the side respawns: the pool cannot pay
	S_NO_SUPPLIES = 16   // with S_NO_CREDITS: it is the supplies of its barracks that are out (never in the message's flags: the byte after the names)
};

struct Status
{
	bool have = false;
	float at = 0.0f;    // when it came
	int side = 0, flags = 0;
	int pool = 0;
	int zonesUs = 0, zonesThem = 0, zones = 0;
	int nodesUs = 0, nodesThem = 0, nodes = 0;
	int tickets = 0;
	int vote = 0, mutiny = 0;       // seconds left, 0 none
	int holdUs = -1, holdThem = -1; // seconds to total victory, -1 none
	char commander[NAME_LEN] = {};
	// what the HUD clusters add (h9_sthud_v2.h), after the commander's name: a server without them leaves ext false
	bool ext = false;
	int cls = 0;                    // the player's class, 1 to 8
	int income = 0;                 // the side's, credits a minute
	int clock = 0;                  // seconds the match has run
	int wave = -1, wavePeriod = 0;  // seconds to the side's next respawn wave (-1 not known or off), and between two
	int waiting = 0;                // how many of the side wait for it
	char waitNames[48] = {};        // the first of them
	bool Shown(float now) const { return have && now >= at && now - at < STATUS_STALE; }
};

// byte side, byte flags, long pool, byte zones us, them, all, byte nodes us, them, all, short tickets, short vote, short mutiny, short hold
// us, short hold them (-1 none), string commander ("" none); then, from a server that has the HUD clusters: byte class, short income a minute,
// short match clock, byte seconds to the next wave (255 none), byte seconds between two, byte waiting, string the names of the first waiting
inline bool ParseStatus(const void* buf, int size, Status& st)
{
	if (!buf || size <= 0 || size > MSG_MAX)
		return false;
	Reader r(buf, size);
	if (r.Byte() != OP_STATUS)
		return false;
	Status s;
	s.side = r.Byte();
	s.flags = r.Byte();
	s.pool = r.Byte() | (r.Byte() << 8) | (r.Byte() << 16) | (r.Byte() << 24);
	s.zonesUs = r.Byte();
	s.zonesThem = r.Byte();
	s.zones = r.Byte();
	s.nodesUs = r.Byte();
	s.nodesThem = r.Byte();
	s.nodes = r.Byte();
	auto shortS = [&r]() { const int v = r.Byte() | (r.Byte() << 8); return v >= 32768 ? v - 65536 : v; };
	s.tickets = shortS();
	s.vote = shortS();
	s.mutiny = shortS();
	s.holdUs = shortS();
	s.holdThem = shortS();
	r.Str(s.commander, NAME_LEN);
	if (!r.ok || s.side < 1 || s.side > 4 || (s.flags & ~15) || s.zonesUs + s.zonesThem > s.zones || s.nodesUs + s.nodesThem > s.nodes)
		return false;
	if (r.i < r.n)
	{
		s.cls = r.Byte();
		s.income = shortS();
		s.clock = shortS();
		const int w = r.Byte();
		s.wave = w == 255 ? -1 : w;
		s.wavePeriod = r.Byte();
		s.waiting = r.Byte();
		r.Str(s.waitNames, (int)sizeof(s.waitNames));
		if (!r.ok || s.clock < 0)
			return false;
		if (r.i < r.n && r.Byte() == 1) // st_supply: why nobody respawns
			s.flags |= S_NO_SUPPLIES;
		s.ext = true;
	}
	s.have = true;
	st = s;
	return true;
}

// Both sides, for the team select window (h9_teamsel.cpp): said to everyone, whichever side he is on, when it changes and every few seconds.
const int SIDE_AI = 255;
struct Sides
{
	bool have = false;
	int commander[5] = {}; // each side's commander's slot, 0 none, SIDE_AI the server's own
	int zones[5] = {};
	int gap = -1;                 // how many more than the other a side may have (tsm_balance_gap); -1 no such rule
	bool running = false;         // the match is on: a pick is a late join
	int out = 0;                  // the sides that are out of the match, a bit a side (1: side 1); 0 also from a server that does not say
	int holding = 0;              // the side whose total victory runs down, 0 none or not said
	// a match won by tickets (the server's st_win_mode 1)
	bool score = false;
	int tickets[5] = {};          // each side's match tickets left
	int bleeds = 0;               // the sides that lose some for holding fewer zones, a bit a side
	int key = 0;                  // the key zone, by handle: it counts more for the bleeding; 0 none or not said
	int left = -1;                // seconds to the time limit when it was said, -1 none
	float at = 0.0f;              // when that was (the client's clock; H9StNote sets it)
	int Left(float now) const { const int l = left - (int)(now > at ? now - at : 0.0f); return left < 0 ? -1 : (l > 0 ? l : 0); }
};

// byte commander 1, byte commander 2 (255 the AI commander), byte zones 1, byte zones 2, byte gap (255 no rule), byte flags (1 the match is on);
// where more than two play, after them: byte sides (3 or 4), byte commander 3, byte commander 4, byte zones 3, byte zones 4; and then, from a
// server that says it: byte the sides that are out (a bit a side), byte the side whose total victory runs down (0 none). In a match won by tickets
// the byte sides is there for two as well (2, with nothing of the third and fourth), and last come: byte 1, short seconds left (-1 no limit),
// byte the sides that bleed (a bit a side), and a short a side, its tickets; and from a server that has one, byte the key zone (0 none)
inline bool ParseSides(const void* buf, int size, Sides& o)
{
	if (!buf || size <= 0 || size > MSG_MAX)
		return false;
	Reader r(buf, size);
	if (r.Byte() != OP_SIDES)
		return false;
	Sides s;
	s.commander[1] = r.Byte();
	s.commander[2] = r.Byte();
	s.zones[1] = r.Byte();
	s.zones[2] = r.Byte();
	const int gap = r.Byte();
	const int flags = r.Byte();
	auto slot = [](int c) { return c <= 128 || c == SIDE_AI; };
	if (!r.ok || !slot(s.commander[1]) || !slot(s.commander[2]))
		return false;
	const int many = r.i < r.n ? r.Byte() : 0;
	if (many >= 3)
	{
		s.commander[3] = r.Byte();
		s.commander[4] = r.Byte();
		s.zones[3] = r.Byte();
		s.zones[4] = r.Byte();
		if (!r.ok || !slot(s.commander[3]) || !slot(s.commander[4]))
			return false;
		if (r.i + 2 <= r.n)
		{
			s.out = r.Byte() & 15;
			s.holding = r.Byte();
			if (s.holding > 4)
				s.holding = 0;
		}
	}
	if (many >= 2 && many <= 4 && r.i < r.n && r.Byte() == 1)
	{
		auto shortS = [&r]() { const int v = r.Byte() | (r.Byte() << 8); return v >= 32768 ? v - 65536 : v; };
		s.left = shortS();
		s.bleeds = r.Byte() & 15;
		for (int k = 1; k <= many; k++)
			s.tickets[k] = shortS();
		if (!r.ok)
			return false;
		s.score = true;
		if (r.i < r.n)
			s.key = r.Byte();
		if (s.key > 32)
			s.key = 0;
	}
	s.gap = gap == 255 ? -1 : gap;
	s.running = (flags & 1) != 0;
	s.have = true;
	o = s;
	return true;
}

const int LIVE_SLOTS = 4;     // 0 a frame built up, 1 a zone taken, 2 where a building would stand, 3 the Orbital Lance
const int LIVE_ZONE = 1;
const int LIVE_LEN = 72;
struct Live
{
	bool used = false;
	int kind = 0, flags = 0;
	int permille = -1;   // the bar, -1 none
	float start = 0.0f, until = 0.0f;
	char text[LIVE_LEN] = {};
	bool Shown(float now) const { return used && now < until + FADE && now >= start - 1.0f; }
};

// byte slot, byte kind, byte flags (level | F_GOOD), short permille (-1 none), byte hold in tenths of a second, string text
inline bool ParseProgress(const void* buf, int size, int& slot, Live& l)
{
	if (!buf || size <= 0 || size > MSG_MAX)
		return false;
	Reader r(buf, size);
	if (r.Byte() != OP_PROGRESS)
		return false;
	slot = r.Byte();
	Live x;
	x.kind = r.Byte();
	x.flags = r.Byte();
	int v = r.Byte() | (r.Byte() << 8);
	x.permille = v >= 32768 ? v - 65536 : v;
	const int tenths = r.Byte();
	r.Str(x.text, LIVE_LEN);
	if (!r.ok || slot < 0 || slot >= LIVE_SLOTS || x.kind < 0 || x.kind >= K_MORE || (x.flags & ~(3 | F_GOOD)) || (x.flags & 3) > LEVEL_ALERT ||
		x.permille < -1 || x.permille > 1000)
		return false;
	x.used = x.text[0] != 0; // an empty text ends the line
	x.until = tenths / 10.0f;
	l = x;
	return true;
}

// A live line arrives: it keeps its start while it is being said again (it does not come up again each tick).
inline void PutLive(Live* slots, int slot, const Live& l, float now)
{
	Live& d = slots[slot];
	const bool showing = d.used && d.Shown(now) && now <= d.until;
	const float start = showing ? d.start : now;
	d = l;
	d.start = start;
	d.until = now + (l.until > 0.0f ? l.until : 1.0f);
}

// ---- the router: any plugin's lines on a Strategy map ---------------------------------------------------------------------------------------
// On a Strategy map a chat line a plugin prints (not a player's: those are SayText) and a centre line become notices, and a HUD text
// (set_hudmessage) is drawn as an H9 panel where the plugin put it (docs\STRATEGY.txt 15.10b). Strategy's own plugins send notices
// themselves; this is for the shared ones (the match mode's banners, the admin's and the votes' lines).

// A line as a notice: "[TAG] text" gives the kind and the title from the tag; the colour codes of a coloured chat line and the line
// breaks go. centre: it was a centre print (the player's own). False for an empty line.
inline bool RouteLine(const char* text, bool centre, Note& n)
{
	memset(&n, 0, sizeof(n));
	if (!text)
		return false;
	char clean[DETAIL_LEN * 2];
	int o = 0, first = 0; // first: where a centre text's second line begins
	bool space = true;
	for (const char* p = text; *p && o < (int)sizeof(clean) - 1; p++)
	{
		const unsigned char c = (unsigned char)*p;
		if (c == '\n' || c == '\r' || c == ' ' || c == '\t')
		{
			if (!space)
			{
				clean[o++] = ' ';
				space = true;
				if (c == '\n' && !first)
					first = o;
			}
			continue;
		}
		if (c < 32)
			continue; // client_print_color's colour codes
		clean[o++] = (char)c;
		space = false;
	}
	while (o > 0 && clean[o - 1] == ' ')
		o--;
	clean[o] = 0;
	if (!clean[0])
		return false;
	const char* body = clean;
	char tag[TITLE_LEN] = "";
	if (clean[0] == '[')
	{
		const char* e = strchr(clean, ']');
		if (e && e - clean - 1 > 0 && e - clean - 1 < TITLE_LEN)
		{
			memcpy(tag, clean + 1, e - clean - 1);
			tag[e - clean - 1] = 0;
			body = e + 1;
			while (*body == ' ')
				body++;
		}
	}
	if (!body[0])
		body = clean;
	char head[TITLE_LEN] = "";
	if (centre && !tag[0] && first > 1 && first <= 17 && clean[first])
	{
		// "MG Tower\nattack fires, the mouse aims": the first line is its heading
		memcpy(head, clean, first - 1);
		head[first - 1] = 0;
		body = clean + first;
	}
	n.kind = K_INFO;
	n.flags = LEVEL_INFO | (centre ? F_PERSONAL : 0);
	const char* title = head[0] ? head : (centre ? "Notice" : "Server");
	auto is = [&](const char* t) {
		for (int i = 0;; i++)
		{
			const char a = (tag[i] >= 'a' && tag[i] <= 'z') ? (char)(tag[i] - 32) : tag[i];
			if (a != t[i])
				return false;
			if (!a)
				return true;
		}
	};
	if (tag[0])
	{
		if (is("LANCE"))
		{
			n.kind = K_LANCE;
			title = "Orbital Lance";
		}
		else if (is("PING"))
		{
			n.kind = K_ZONE;
			title = "Ping";
		}
		else if (is("ST") || is("STRATEGY"))
			title = "Strategy";
		else if (is("TSM") || is("MATCH") || is("H9") || is("HAVOC"))
		{
			n.kind = K_MATCH;
			title = "Match";
		}
		else if (is("AMXX") || is("AMX") || is("ADMIN"))
			title = "Admin";
		else if (is("VOTE") || is("RTV"))
		{
			n.kind = K_VOTE;
			title = "Vote";
		}
		else
			title = tag;
	}
	Copy(n.title, sizeof(n.title), title);
	Copy(n.detail, sizeof(n.detail), body);
	return true;
}

// A SayText line a player said himself: the game's Host_Say writes "\x02" + ["(TEAM) "] + his name + ": " from his own index. Anything else
// over SayText (client_print_color, a server's say, a plugin's own line under a player's index for its colour) is not chat.
inline bool IsPlayerSay(const char* raw, int clientIndex, const char* name)
{
	if (!raw || raw[0] != 2 || clientIndex < 1 || clientIndex > 128)
		return false;
	const char* p = raw + 1;
	if (0 == strncmp(p, "(TEAM) ", 7))
		p += 7;
	if (name && name[0])
	{
		const size_t n = strlen(name);
		return 0 == strncmp(p, name, n) && p[n] == ':';
	}
	return strstr(p, ": ") != nullptr;
}

inline float Clamp01v(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

const int HUDTEXT_SLOTS = 8;
const int HUDTEXT_LEN = 512;
struct HudText
{
	bool used = false;
	char name[32] = {};
	char text[HUDTEXT_LEN] = {};
	float x = -1.0f, y = -1.0f; // the HUD message's place: -1 the middle, negative from the right or the bottom (as the engine's)
	int r = 255, g = 255, b = 255;
	float start = 0.0f, in = 0.0f, hold = 0.0f, out = 0.0f;
	float End() const { return start + in + hold + out; }
	bool Shown(float now) const { return used && now >= start && now < End(); }
};

// A HUD text into its slot: one of the same name (the plugin's channel) or the same place is replaced, as the engine does; the same text
// again keeps its start (a line said every second does not come up again). An empty text clears its slot.
inline void PutHudText(HudText* slots, const HudText& h, float now)
{
	int at = -1;
	for (int i = 0; i < HUDTEXT_SLOTS && at < 0; i++)
		if (slots[i].Shown(now) && (0 == strcmp(slots[i].name, h.name) || (slots[i].x == h.x && slots[i].y == h.y)))
			at = i;
	float start = now;
	if (at >= 0 && 0 == strcmp(slots[at].text, h.text))
		start = now - slots[at].in < slots[at].start ? slots[at].start : now - slots[at].in;
	for (int i = 0; i < HUDTEXT_SLOTS && at < 0; i++)
		if (!slots[i].Shown(now))
			at = i;
	if (at < 0)
	{
		at = 0;
		for (int i = 1; i < HUDTEXT_SLOTS; i++)
			if (slots[i].End() < slots[at].End())
				at = i;
	}
	slots[at] = h;
	slots[at].used = h.text[0] != 0;
	slots[at].start = start;
}

inline float HudTextAlpha(const HudText& h, float now)
{
	if (!h.Shown(now))
		return 0.0f;
	const float t = now - h.start;
	if (h.in > 0.0f && t < h.in)
		return t / h.in;
	if (t > h.in + h.hold && h.out > 0.0f)
		return 1.0f - Clamp01v((t - h.in - h.hold) / h.out);
	return 1.0f;
}

// Where a HUD text of w x h pixels stands, from the engine's x and y (CHudMessage: -1 the middle; a negative x or y counts from the right
// or the bottom), kept on the screen.
inline void HudTextPlace(const HudText& t, int W, int H, int w, int h, int& x, int& y)
{
	if (t.x == -1.0f)
		x = (W - w) / 2;
	else if (t.x < 0.0f)
		x = (int)((1.0f + t.x) * W) - w;
	else
		x = (int)(t.x * W);
	if (t.y == -1.0f)
		y = (H - h) / 2;
	else if (t.y < 0.0f)
		y = (int)((1.0f + t.y) * H) - h;
	else
		y = (int)(t.y * H);
	x = x < 4 ? 4 : (x + w > W - 4 ? W - 4 - w : x);
	y = y < 4 ? 4 : (y + h > H - 4 ? H - 4 - h : y);
}

// ---- the kill feed in the notices' look (docs\STRATEGY.txt 15.10d) -------------------------------------------------------------------------
// On a Strategy map the kill feed is drawn here, not by TS's DeathNotice: compact rows at the top of the notices' column, under the radar,
// the killer and the victim in their sides' colours, the weapon (or the vehicle, with its icon) between, a head mark for a headshot. A
// burst (the same killer with the same weapon within KILL_MERGE seconds) is one row that counts: "Enforcer 4 [Tank] Insurgent 8 +2".

const int KILL_ROWS = 5;        // rows kept
const int KILL_NAME = 32;
const float KILL_LIFE = 6.0f;   // seconds a row stays after its last kill (hud_deathnotice_time)
const float KILL_MERGE = 4.0f;

enum
{
	KF_HEADSHOT = 1,
	KF_VEHICLE = 2,
	KF_SUICIDE = 4,
	KF_TEAMKILL = 8,
	KF_OBJECT = 16, // the victim is a thing, not a player (a sentry gun)
	KF_MONSTER = 32 // the killer is a monster: its name is the killer's
};

struct Kill
{
	bool used = false;
	char killer[KILL_NAME] = {}, victim[KILL_NAME] = {}, weapon[KILL_NAME] = {};
	int killerSide = 0, victimSide = 0; // 1, 2 or 0 (grey)
	int flags = 0;
	int count = 1;      // kills in the row
	float born = 0.0f, last = 0.0f;
	float life = KILL_LIFE;
	bool Shown(float now) const { return used && now >= born && now < last + life; }
};

// Whether a weapon's name is a vehicle's (the server's flag 4 says so; an older server's names are known here).
inline bool VehicleWeapon(const char* w)
{
	static const char* const names[] = {"Tank Cannon", "Artillery", "Buggy", "APC", "Light Tank", "Tank", "Heavy Tank", "Walker", "Mech Walker",
		"Helicopter", "Command Truck", "Truck"};
	if (!w)
		return false;
	for (const char* n : names)
		if (0 == strcmp(w, n))
			return true;
	return false;
}

struct KillFeed
{
	Kill k[KILL_ROWS];
	int merged = 0;

	void Clear() { *this = KillFeed(); }

	// A death arrives; the newest row is k[0].
	void Add(const char* killer, int killerSide, const char* victim, int victimSide, const char* weapon, int flags, float now, float life)
	{
		if (life < 1.0f)
			life = 1.0f;
		if (life > 30.0f)
			life = 30.0f;
		Kill& top = k[0];
		if (top.used && !(flags & (KF_SUICIDE | KF_TEAMKILL)) && !(top.flags & (KF_SUICIDE | KF_TEAMKILL)) && now >= top.last &&
			now - top.last <= KILL_MERGE && top.Shown(now) && 0 == strcmp(top.killer, killer ? killer : "") &&
			0 == strcmp(top.weapon, weapon ? weapon : ""))
		{
			top.count++;
			top.last = now;
			top.life = life;
			Copy(top.victim, sizeof(top.victim), victim);
			top.victimSide = victimSide;
			top.flags = (top.flags & KF_HEADSHOT) | flags; // a headshot in a burst keeps its mark
			merged++;
			return;
		}
		for (int i = KILL_ROWS - 1; i > 0; i--)
			k[i] = k[i - 1];
		Kill n;
		n.used = true;
		Copy(n.killer, sizeof(n.killer), killer);
		Copy(n.victim, sizeof(n.victim), victim);
		Copy(n.weapon, sizeof(n.weapon), weapon);
		n.killerSide = killerSide;
		n.victimSide = victimSide;
		n.flags = flags | (VehicleWeapon(weapon) ? KF_VEHICLE : 0);
		n.born = n.last = now;
		n.life = life;
		k[0] = n;
	}

	int Shown(float now) const
	{
		int c = 0;
		for (const Kill& x : k)
			c += x.Shown(now);
		return c;
	}
};

inline float KillAlpha(const Kill& x, float now)
{
	if (!x.Shown(now))
		return 0.0f;
	const float up = (now - x.born) / 0.2f, down = (x.last + x.life - now) / 0.5f;
	const float a = up < down ? up : down;
	return a < 0.0f ? 0.0f : (a > 1.0f ? 1.0f : a);
}

// ---- timing ------------------------------------------------------------------------------------------------------------------------------

inline float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

// 0 to 1: how visible a toast is (up over RISE, down over its fade).
inline float Alpha(const Toast& x, float now)
{
	if (!x.used)
		return 0.0f;
	const float up = Clamp01((now - x.born) / RISE);
	float down = 1.0f;
	if (x.dyingAt >= 0.0f)
		down = 1.0f - Clamp01((now - x.dyingAt) / FADE_QUICK);
	else if (now > x.last + x.hold)
		down = 1.0f - Clamp01((now - x.last - x.hold) / FADE);
	return up < down ? up : down;
}

// 0 to 1 eased: how far in from the right a new toast has slid.
inline float SlideIn(const Toast& x, float now)
{
	const float k = Clamp01((now - x.born) / RISE);
	const float j = 1.0f - k;
	return 1.0f - j * j * j;
}

// 0 to 1 of the hold left: the thin bar along the bottom of a toast.
inline float LifeLeft(const Toast& x, float now)
{
	if (x.dyingAt >= 0.0f || x.hold <= 0.0f)
		return 0.0f;
	return 1.0f - Clamp01((now - x.last) / x.hold);
}

// 0 to 1: the flash of a toast that just came or counted up (an alert's lasts longer and pulses).
inline float Flash(const Toast& x, float now)
{
	const float len = x.note.Level() >= LEVEL_ALERT ? 1.4f : 0.5f;
	const float a = now - x.bump;
	if (a < 0.0f || a >= len)
		return 0.0f;
	const float f = 1.0f - a / len;
	if (x.note.Level() >= LEVEL_ALERT)
		return f * ((int)(a / 0.18f) % 2 == 0 ? 1.0f : 0.35f);
	return f;
}

// The drawn y follows its place: quickly, without a jump (dt in seconds; a first frame takes its place at once).
inline float Follow(float y, float target, float dt)
{
	if (y < 0.0f)
		return target;
	const float k = Clamp01(dt * 14.0f);
	const float n = y + (target - y) * k;
	return (n - target) * (n - target) < 0.25f ? target : n;
}

// "12s", "3m", "1h" ago
inline void Age(char* out, int cap, float seconds)
{
	const int s = seconds < 0.0f ? 0 : (int)seconds;
	if (s < 60)
		snprintf(out, cap, "%ds", s);
	else if (s < 3600)
		snprintf(out, cap, "%dm", s / 60);
	else
		snprintf(out, cap, "%dh", s / 3600);
}

// ---- the place on the screen ---------------------------------------------------------------------------------------------------------------

struct Rect
{
	int x, y, w, h;
	int R() const { return x + w; }
	int B() const { return y + h; }
	bool Empty() const { return w <= 0 || h <= 0; }
	bool Has(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

inline Rect MakeRect(int x, int y, int w, int h)
{
	Rect r;
	r.x = x;
	r.y = y;
	r.w = w;
	r.h = h;
	return r;
}

inline int MaxI(int a, int b) { return a > b ? a : b; }
inline int MinI(int a, int b) { return a < b ? a : b; }
inline int ClampI(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

// The sizes, from the screen's height (designed at 1080) and the HUD font's height. The font is the engine's own and never scaled, so the
// text stays crisp: every box is built round it, and the rest (padding, the rail, the icon's pixels) grows with the screen.
struct Metrics
{
	float s;     // the screen's height / 1080
	int ch;      // the font's height
	int pad;     // inside a toast, across
	int vpad;    // inside a toast, above and below
	int gap;     // between toasts
	int rail;    // the side's colour at the left
	int ipx;     // an icon's pixel
	int icon;    // the icon's square
	int line;    // a row of text
	int width;   // a toast's width as designed
	int minW;    // the narrowest it may get
	int margin;  // from the screen's edge (the radar's)
	int bar;     // the life bar
	int v2H = 0, v2HCompact = 0; // the new look's toast heights (h9_stnote_v2.h MetricsV2); 0 for the old look's
	int v2Row = 0;				  // and what each further row of its detail adds
};

const int ICON_DOTS = 11; // the icons are 11 x 11

inline Metrics MetricsFor(int W, int H, int charH, float userScale)
{
	Metrics m;
	if (userScale < 0.5f)
		userScale = 0.5f;
	if (userScale > 2.0f)
		userScale = 2.0f;
	m.s = (H > 0 ? H / 1080.0f : 1.0f) * userScale;
	if (m.s < 0.5f)
		m.s = 0.5f;
	m.ch = charH > 4 ? charH : 12;
	m.pad = MaxI(4, (int)(9.0f * m.s + 0.5f));
	m.vpad = MaxI(3, (int)(6.0f * m.s + 0.5f));
	m.gap = MaxI(3, (int)(6.0f * m.s + 0.5f));
	m.rail = MaxI(2, (int)(4.0f * m.s + 0.5f));
	m.line = m.ch + MaxI(1, (int)(3.0f * m.s + 0.5f));
	// the icon fills the title and the first row of detail: whole pixels, so it stays sharp
	m.ipx = MaxI(1, (m.ch + m.line) / ICON_DOTS);
	m.icon = m.ipx * (ICON_DOTS + 4);
	// 440 at 1080, never under 200, never over 36% of the width (at 800x600 it stays clear of the crosshair's box)
	m.width = MinI(MaxI((int)(440.0f * m.s + 0.5f), 200), MaxI(200, W * 36 / 100));
	m.minW = MinI(m.width, MaxI(200, (int)(250.0f * m.s + 0.5f)));
	m.margin = 10; // the radar's EDGE_MARGIN (h9_strategy_calc.h): the stack lines up with its right side
	m.bar = MaxI(1, (int)(2.0f * m.s + 0.5f));
	return m;
}

// A toast's height: the title, `rows` rows of detail, the pads, the life bar; a collapsed one is a single row.
inline int ToastH(const Metrics& m, int rows, bool compact)
{
	if (m.v2H > 0)
		return compact ? m.v2HCompact : m.v2H + (rows > 1 ? (rows - 1) * m.v2Row : 0);
	if (compact)
		return m.line + m.vpad + m.bar;
	if (rows < 1)
		rows = 1;
	const int text = m.line + rows * m.line;
	const int body = text > m.icon ? text : m.icon;
	return body + 2 * m.vpad + m.bar;
}

// What the screen holds this frame, for the column: the rects to keep clear, the band at the bottom, the top.
const int AVOID_MAX = 24;
struct Scene
{
	int W, H;
	Rect avoid[AVOID_MAX];
	int nAvoid;
	int top;      // the highest the column may start
	int bottom;   // the lowest it may reach
	Scene() : W(0), H(0), nAvoid(0), top(0), bottom(0) {}
	void Avoid(const Rect& r)
	{
		if (!r.Empty() && nAvoid < AVOID_MAX)
			avoid[nAvoid++] = r;
	}
	void Avoid(int x, int y, int w, int h) { Avoid(MakeRect(x, y, w, h)); }
};

// The screen as the HUD lays it out on foot: TS's own HUD at the bottom, the crosshair's box in the middle, the kill feed at the top left of
// the radar (four lines of 20 pixels, death.cpp), the radar's square when it is drawn.
const int FEED_LINES = 5;
const int FEED_LINE = 20;
inline void OnFoot(Scene& sc, int W, int H, const Rect* radar, int feedRight)
{
	sc.W = W;
	sc.H = H;
	sc.top = 10;
	sc.bottom = H - H * 15 / 100; // TS's health, credits and weapon boxes
	// the crosshair: the stack never reaches into its box (the middle fifth across, an eighth down)
	sc.Avoid(W / 2 - W * 12 / 100, H / 2 - H * 6 / 100, W * 24 / 100, H * 12 / 100);
	if (radar)
		sc.Avoid(*radar);
	if (feedRight > 0)
		sc.Avoid(MaxI(0, feedRight - W / 2), 0, MinI(W / 2, feedRight), FEED_LINES * FEED_LINE + 6);
}

// The commander's top-down view (h9_commander_calc.h Lay): its strip along the top, the minimap and the buttons along the bottom, the info
// box at the bottom right; the radar is not drawn there.
inline void TopDown(Scene& sc, int W, int H, const Rect& strip, const Rect& mini, const Rect& bar, const Rect& info)
{
	sc.W = W;
	sc.H = H;
	sc.top = strip.B() + 6;
	sc.bottom = H - 6;
	sc.Avoid(strip);
	sc.Avoid(mini);
	sc.Avoid(bar);
	sc.Avoid(info);
	sc.Avoid(W / 2 - W * 12 / 100, H / 2 - H * 6 / 100, W * 24 / 100, H * 12 / 100);
}

struct Column
{
	bool ok;  // false: no room anywhere (the Strategy window over the whole width): the toasts wait, the history has them
	int x, y, w;
	int bottom;
	int Room() const { return bottom - y; }
};

// The column at the right edge, `w` wide: its top below everything in its way (the radar, a panel at the top right), its bottom above the
// next thing below that.
inline Column Try(const Scene& sc, const Metrics& m, int w, int need)
{
	Column c;
	c.ok = false;
	c.w = w;
	c.x = sc.W - m.margin - w;
	c.y = sc.top;
	c.bottom = sc.bottom;
	const int x1 = c.x + w;
	for (int pass = 0; pass < AVOID_MAX + 1; pass++)
	{
		bool moved = false;
		for (int i = 0; i < sc.nAvoid; i++)
		{
			const Rect& r = sc.avoid[i];
			if (r.R() <= c.x || r.x >= x1)
				continue;
			if (r.B() <= c.y || r.y >= c.y + need)
				continue;
			c.y = r.B() + m.gap;
			moved = true;
		}
		if (!moved)
			break;
	}
	for (int i = 0; i < sc.nAvoid; i++)
	{
		const Rect& r = sc.avoid[i];
		if (r.R() <= c.x || r.x >= x1 || r.y < c.y)
			continue;
		c.bottom = MinI(c.bottom, r.y - m.gap);
	}
	c.ok = c.bottom - c.y >= need;
	return c;
}

// The column: as wide as designed where there is room for one toast; narrower (down to minW) when something stands in the way (the Strategy
// window leaves a strip at its right); none at all when even that has no room.
inline Column Place(const Scene& sc, const Metrics& m)
{
	const int need = ToastH(m, 1, false);
	Column best;
	best.ok = false;
	best.x = best.y = best.w = best.bottom = 0;
	const int steps = 4;
	for (int k = 0; k <= steps; k++)
	{
		const int w = m.width - (m.width - m.minW) * k / steps;
		Column c = Try(sc, m, w, need);
		if (c.ok && (!best.ok || c.Room() >= need * 2 || k == 0))
			return c;
		if (c.ok && !best.ok)
			best = c;
	}
	return best;
}

// Where each toast of the stack goes (newest first): y below the column's top, and whether it is collapsed to one row. `rows[k]` is how many
// rows of detail toast k wants. Those that fit go in full; when the next would not, the rest go in one row each; those past the bottom are not
// shown (their count is returned in hidden).
inline int Stack(const Metrics& m, const Column& c, const int* rows, int n, int* ys, bool* compact, int& hidden)
{
	hidden = 0;
	int y = 0, shown = 0;
	const int room = c.Room();
	for (int k = 0; k < n; k++)
	{
		const int full = ToastH(m, rows[k], false), small = ToastH(m, 1, true);
		// keep a row for the "+N" line when more come after this one
		const int reserve = k + 1 < n ? small : 0;
		if (y + full + reserve <= room || (k == 0 && y + full <= room))
		{
			ys[k] = y;
			compact[k] = false;
			y += full + m.gap;
			shown++;
		}
		else if (y + small <= room)
		{
			ys[k] = y;
			compact[k] = true;
			y += small + m.gap;
			shown++;
		}
		else
		{
			hidden = n - k;
			break;
		}
	}
	return shown;
}
} // namespace h9note
