// ---- MS event log: the rules alone, with no engine (tested by eventlog_test.cpp) --------------------------------------------------
// The server's message MSLog read from its bytes, the lines kept (cut to the panel's width at their spaces), which of them show at a
// moment and how faded, their colours by kind, and where the panel stands: bottom left, above TS's health box and the shield bar,
// in TS's own strips (the HUD colour added at alpha 0x0f, the newest at 0x23, text in two thirds of the colour, as the weapon box).
// eventlog.cpp asks the engine for the rest.
#pragma once

#include <string.h>

namespace mslog
{
const int PROTOCOL = 1;	  // _mslog: the MSLog this client reads (msscript's LOG_PROTOCOL)
const int MSG_MAX = 192;  // a user message's most bytes
const int TEXT_MAX = 160; // the most characters of a line kept
const int KEEP = 6;		  // the lines drawn at once at the most
const int HISTORY = 100;  // the lines kept, to look back at with PgUp (the oldest goes)
const float SCROLL_IDLE = 20.0f; // seconds after the last PgUp or PgDn, then the log is as it was
const float LIFE = 9.0f;  // seconds a line stays
const float FADE = 1.5f;  // the last seconds of it, fading out

// TS's boxes (ts_status.cpp, ts_ammo.cpp): strips 0x13 tall every 0x14, the text 2 pixels in
const int STRIP_H = 0x13;
const int STEP = 0x14;
const int LEFT = 8;
const int TEXT_X = 2;
const int MIN_W = 0x80;		 // as wide as TS's boxes at the least
const int MAX_W = 620;		 // and this at the most
const int HEALTH_Y = 0x30;	 // TS's health box, from the bottom
const int TEAM_H = 0x14;	 // the team box TS draws above it when the game mode byte is not 0
const int SHIELD_ROOM = 16;	 // the shield bar above those (shieldbar_calc.h: a gap of 4, 8 tall) and a gap of 4
const int ALPHA_LINE = 0x0f; // a line's strip
const int ALPHA_NEW = 0x23;	 // the newest line's, and an objective's (TS's name row)

enum
{
	OP_LINE = 1,  // byte kind, string text
	OP_CLEAR = 2, // nothing: the log empties (a new map)
};
enum
{
	KIND_NORMAL = 0,
	KIND_UNABLE = 1,	// something the player could not do
	KIND_ATTACK = 2,	// the player's own blows and shots
	KIND_ATTACKED = 3,	// blows on the player
	KIND_GOOD = 4,		// something good (a level, a heal)
	KIND_BLUE = 5,		// something of note (a script's title)
	KIND_OBJECTIVE = 6, // the strike's words: objectives, waves, bosses
	KINDS
};

typedef int (*TextWidthFn)(const char* text);

struct Line
{
	char text[TEXT_MAX + 1];
	int kind;
	float at;
};

struct Log
{
	Line lines[HISTORY]; // the oldest first
	int count;
	bool scrolled; // PgUp: the player looks back; the lines shown end back lines before the newest, none fading
	int back;
	float scrolledAt; // the last PgUp or PgDn
	void Clear()
	{
		memset(this, 0, sizeof(*this));
	}
	void Push(const char* text, int kind, float at)
	{
		if (count == HISTORY)
		{
			memmove(&lines[0], &lines[1], sizeof(Line) * (HISTORY - 1));
			count--;
		}
		Line& l = lines[count++];
		strncpy(l.text, text, TEXT_MAX);
		l.text[TEXT_MAX] = 0;
		l.kind = kind;
		l.at = at;
		if (scrolled && back > 0) // looking back: the same lines stay in view
			back = back + 1 > count - 1 ? count - 1 : back + 1;
	}
};

// The text a line may hold: ASCII the HUD font draws (a tab a space, any other control character or a byte past 126 dropped, but
// for the credits' sign: 0xA2, in a chat line after UTF-8's 0xC2), the spaces at its ends gone. A line break ends it; Add cuts the text there first
inline void Clean(const char* in, int len, char* out, int size)
{
	int n = 0;
	for (int i = 0; i < len && in[i] && n < size - 1; i++)
	{
		unsigned char c = (unsigned char)in[i];
		if (c == '\t')
			c = ' ';
		if (c < 32 || (c > 126 && c != 0xA2))
			continue;
		if (c == ' ' && (n == 0 || out[n - 1] == ' '))
			continue;
		out[n++] = (char)c;
	}
	while (n > 0 && out[n - 1] == ' ')
		n--;
	out[n] = 0;
}

// The widest text a line holds on a screen this wide
inline int TextRoom(int sw)
{
	int w = sw * 2 / 5;
	if (w > MAX_W)
		w = MAX_W;
	if (w < MIN_W)
		w = MIN_W;
	return w - 2 * TEXT_X;
}

// A text into the log: each of its lines (at its line breaks) cut at its spaces to the room, a piece after the first indented by
// two spaces. No width function: one line a piece, as long as it comes
inline int Add(Log& log, const char* text, int kind, float now, int room, TextWidthFn textW)
{
	if (!text)
		return 0;
	if (kind < 0 || kind >= KINDS)
		kind = KIND_NORMAL;
	int added = 0;
	const char* p = text;
	while (*p)
	{
		const char* end = strchr(p, '\n');
		const int len = end ? (int)(end - p) : (int)strlen(p);
		char clean[TEXT_MAX + 1];
		Clean(p, len, clean, sizeof(clean));
		const char* q = clean;
		bool first = true;
		while (*q)
		{
			char piece[TEXT_MAX + 1];
			const int indent = first ? 0 : 2;
			memset(piece, ' ', indent);
			int take = (int)strlen(q);
			if (textW)
			{
				// the most characters that fit, then back to the last space among them
				int fit = 0, lastSpace = -1;
				while (q[fit] && indent + fit < TEXT_MAX)
				{
					memcpy(piece + indent, q, fit + 1);
					piece[indent + fit + 1] = 0;
					if (fit > 0 && textW(piece) > room)
						break;
					if (q[fit] == ' ')
						lastSpace = fit;
					fit++;
				}
				take = fit;
				if (q[fit] && lastSpace > 0)
					take = lastSpace;
				if (take <= 0)
					take = 1;
			}
			if (indent + take > TEXT_MAX)
				take = TEXT_MAX - indent;
			memcpy(piece + indent, q, take);
			piece[indent + take] = 0;
			log.Push(piece, kind, now);
			added++;
			first = false;
			q += take;
			while (*q == ' ')
				q++;
		}
		if (!end)
			break;
		p = end + 1;
	}
	return added;
}

// The message's bytes into the log, at the client's time now. False (and the log untouched) when it is not one this client reads
inline bool Decode(const unsigned char* buf, int size, float now, Log& log, int room, TextWidthFn textW)
{
	if (!buf || size <= 0 || size > MSG_MAX)
		return false;
	const int op = buf[0];
	if (op == OP_CLEAR)
	{
		log.Clear();
		return true;
	}
	if (op != OP_LINE || size < 3)
		return false;
	const int kind = buf[1];
	if (kind >= KINDS)
		return false;
	const char* text = (const char*)buf + 2;
	const int room2 = size - 2;
	if (memchr(text, 0, room2) == nullptr)
		return false; // the string must end inside the message
	Add(log, text, kind, now, room, textW);
	return true;
}

// How strong a line shows at a moment: 1 while fresh, down to 0 over the last FADE of its LIFE, 0 after (or before it came: a
// clock set back)
inline float Strength(const Line& l, float now)
{
	const float age = now - l.at;
	if (age < -1.0f || age >= LIFE)
		return 0;
	if (age <= LIFE - FADE)
		return 1;
	return (LIFE - age) / FADE;
}

// The first line still showing (the lines after it show too: they came later); count when none
inline int FirstShown(const Log& log, float now)
{
	int i = 0;
	while (i < log.count && Strength(log.lines[i], now) <= 0)
		i++;
	return i;
}

// The lines drawn: from first, n of them; scrolled: looked back at with PgUp (all at full strength, a line under them says so)
struct Shown
{
	int first, n;
	bool scrolled;
};

inline Shown Showing(Log& log, float now)
{
	if (log.scrolled && (now - log.scrolledAt > SCROLL_IDLE || now < log.scrolledAt - 1.0f || log.count == 0))
	{
		log.scrolled = false;
		log.back = 0;
	}
	Shown s;
	s.scrolled = log.scrolled;
	if (log.scrolled)
	{
		const int last = log.count - log.back;
		s.first = last - KEEP > 0 ? last - KEEP : 0;
		s.n = last - s.first;
		return s;
	}
	s.first = FirstShown(log, now);
	if (log.count - s.first > KEEP)
		s.first = log.count - KEEP;
	s.n = log.count - s.first;
	return s;
}

// PgUp (older is true) and PgDn: a page of KEEP - 1 lines. The first PgUp shows the newest lines again if fewer than KEEP still show;
// PgDn at the newest ends the looking back. False when there is nothing to show
inline bool Scroll(Log& log, bool older, float now)
{
	if (log.count == 0)
		return false;
	const int page = KEEP - 1, most = log.count > KEEP ? log.count - KEEP : 0;
	if (older)
	{
		if (!log.scrolled)
		{
			log.scrolled = true;
			log.back = log.count - FirstShown(log, now) >= KEEP ? page : 0;
		}
		else
			log.back += page;
		log.back = log.back > most ? most : log.back;
	}
	else if (log.scrolled)
	{
		if (log.back == 0)
			log.scrolled = false;
		log.back = log.back > page ? log.back - page : 0;
	}
	log.scrolledAt = now;
	return true;
}

struct Box
{
	int x, y, w, h;
};

// The panel for n lines whose widest text is widest: its strips' common box (the top strip's y, n strips tall). The bottom strip
// stands just above the shield bar's room over the health box (and the team box, when TS draws it)
inline Box Panel(int sw, int sh, bool teamBox, int n, int widest)
{
	Box b;
	const int bottom = sh - HEALTH_Y - (teamBox ? TEAM_H : 0) - SHIELD_ROOM;
	int w = widest + 2 * TEXT_X + 2;
	if (w < MIN_W)
		w = MIN_W;
	const int most = TextRoom(sw) + 2 * TEXT_X + 2;
	if (w > most)
		w = most;
	b.x = LEFT;
	b.w = w;
	b.h = n > 0 ? n * STEP - 1 : 0;
	b.y = bottom - b.h;
	return b;
}

// The strip of the i-th of n lines (0 the top one) inside a panel
inline Box Strip(const Box& panel, int i)
{
	Box s = {panel.x, panel.y + i * STEP, panel.w, STRIP_H};
	return s;
}

struct Colour
{
	int r, g, b;
};

// A kind's text colour from the HUD colour (h): two thirds of it as TS writes its boxes; the player's blows and the strike's words
// in all of it; blows taken in TS's warning red; the good in TS's team-dot green; what could not be done in half of it
inline Colour KindColour(int kind, int hr, int hg, int hb)
{
	switch (kind)
	{
	case KIND_ATTACK:
	case KIND_OBJECTIVE:
		return {hr, hg, hb};
	case KIND_ATTACKED:
		return {195, 45, 45};
	case KIND_GOOD:
		return {0x2d, 0xc3, 0x2d};
	case KIND_BLUE:
		return {90, 150, 255};
	case KIND_UNABLE:
		return {hr / 2, hg / 2, hb / 2};
	default:
		return {hr * 2 / 3, hg * 2 / 3, hb * 2 / 3};
	}
}

// Faded by a strength (the HUD adds its colours: a darker colour is a fainter one)
inline Colour Faded(const Colour& c, float s)
{
	if (s >= 1)
		return c;
	if (s < 0)
		s = 0;
	return {(int)(c.r * s), (int)(c.g * s), (int)(c.b * s)};
}

// A strip's alpha: TS's 0x23 for the newest line and an objective, 0x0f for the rest; faded with the line
inline int StripAlpha(int kind, bool newest, float s)
{
	const int a = (newest || kind == KIND_OBJECTIVE) ? ALPHA_NEW : ALPHA_LINE;
	return s >= 1 ? a : (int)(a * (s < 0 ? 0 : s));
}
} // namespace mslog
// ---- end MS event log: the rules alone ---------------------------------------------------------------------------------------------
