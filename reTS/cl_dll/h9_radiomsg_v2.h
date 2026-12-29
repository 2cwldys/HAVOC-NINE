// ---- H9 what comes over Apollo RP's radio, in the new look -----------------------------------------------------------------------------------
// The lines of the Radio (ARP_H9Radio; docs/ARP_RADIO.txt), each on a plate at the left of the screen: the channel and who speaks in its heading, a
// lock when the channel is encrypted, the words in green. The newest is the lowest; five at most, and each fades out after a time that grows with its
// words. Pure: no engine in it (tests\render_radiomsg_v2.cpp).
#pragma once

#include "h9_arpkit_v2.h"

#include <stdio.h>
#include <string.h>

namespace h9radio
{
const int MOST = 5;
const int WORDS = 160, ROWS = 4;
const float WIDTH = 460;                          // a plate, at the reference
const float FADE_IN = 0.18f, FADE_OUT = 0.8f;
const cmdui::Rgb GREEN = {112, 236, 138};         // the words
const cmdui::Rgb GREEN_DIM = {74, 176, 98};

enum
{
	ENCRYPTED = 1,
	OWN = 2
};

struct Line
{
	int flags = 0;
	float at = 0;
	char channel[8] = "";
	char name[40] = "";
	char words[WORDS] = "";
};

inline float Life(const Line& l) { return 7.0f + 0.05f * (float)strlen(l.words); }

struct Stack
{
	Line l[MOST];
	int n = 0;

	void Clear() { n = 0; }
	void Drop(int i)
	{
		for (; i + 1 < n; i++)
			l[i] = l[i + 1];
		n--;
	}
	void Add(const Line& in)
	{
		if (n == MOST)
			Drop(0);
		l[n++] = in;
	}
	// the ones whose time is over; the client's clock starts again at a map change
	void Tidy(float now)
	{
		for (int i = n - 1; i >= 0; i--)
			if (now - l[i].at >= Life(l[i]) || now < l[i].at - 1.0f)
				Drop(i);
	}
};

inline float Alpha(const Line& l, float now)
{
	const float age = now - l.at, left = Life(l) - age;
	const float in = age / FADE_IN, out = left / FADE_OUT;
	const float a = in < out ? in : out;
	return a < 0 ? 0 : a > 1 ? 1 : a;
}

// What a line takes: its words in rows
struct Laid
{
	int rows = 0;
	char row[ROWS][WORDS];
	float h = 0;
};

inline void Wrap(cmdui::Ui& u, const char* s, float px, float w, Laid& out)
{
	out.rows = 0;
	while (*s && out.rows < ROWS)
	{
		while (*s == ' ')
			s++;
		char* row = out.row[out.rows];
		int n = 0, space = 0;
		while (s[n] && n < WORDS - 1)
		{
			row[n] = s[n];
			row[n + 1] = 0;
			if (u.TextW(row, cmdui::F_BODY_MED, px) > w && n > 0)
				break;
			if (s[n] == ' ')
				space = n;
			n++;
		}
		if (s[n] && space > 0)
			n = space;
		row[n] = 0;
		if (!n)
			break;
		s += n;
		while (*s == ' ')
			s++;
		// the last row there is room for says that more was said
		if (++out.rows == ROWS && *s)
			u.Fit(row, WORDS, (snprintf(out.row[ROWS - 1] + n, WORDS - n, " %s", s), out.row[ROWS - 1]), cmdui::F_BODY_MED, px, w);
	}
}

struct Sizes
{
	float w, pad, head, step, foot, gap, name, words;
};
inline Sizes Measure(cmdui::Ui& u)
{
	arpkit::ArpKit kit(u);
	Sizes z;
	z.name = kit.P(17, 12);
	z.words = kit.P(21, 13);
	const float room = u.G().Width() * 0.42f;
	z.w = floorf(fminf(fmaxf(u.S(WIDTH), 250), room));
	z.pad = u.S(12);
	z.head = floorf(fmaxf(u.S(30), 19));
	z.step = floorf(u.S(z.words) * 1.22f);
	z.foot = u.S(9);
	z.gap = u.S(6);
	return z;
}

inline void LayAll(cmdui::Ui& u, const Stack& s, const Sizes& z, Laid* laid, float& tall)
{
	tall = 0;
	for (int i = 0; i < s.n; i++)
	{
		Wrap(u, s.l[i].words, z.words, z.w - z.pad * 2, laid[i]);
		laid[i].h = z.head + z.step * (float)laid[i].rows + z.foot;
		tall += laid[i].h + (i ? z.gap : 0);
	}
}

// The place of all of them, w and h; the caller moves it (H9Win_Show) and gives Draw the corner
inline void Size(cmdui::Ui& u, const Stack& s, int& w, int& h)
{
	static Laid laid[MOST];
	const Sizes z = Measure(u);
	float tall;
	LayAll(u, s, z, laid, tall);
	w = (int)z.w;
	h = (int)ceilf(tall);
}

inline void Lock(cmdui::Ui& u, float x, float cy, cmdui::Rgb c)
{
	const float w = floorf(fmaxf(8, u.S(11))), h = floorf(fmaxf(6, u.S(8))), t = floorf(fmaxf(1, u.S(2))), bow = floorf(h * 0.8f);
	const float top = floorf(cy - (h + bow) * 0.5f), in = floorf(w * 0.2f);
	x = floorf(x);
	u.Rect(x + in, top, w - in * 2, t, c, 255);
	u.Rect(x + in, top, t, bow, c, 255);
	u.Rect(x + w - in - t, top, t, bow, c, 255);
	u.Rect(x, top + bow, w, h, c, 255);
}

inline void Draw(cmdui::Ui& u, const Stack& s, float now, float x, float y)
{
	using namespace cmdui;
	static Laid laid[MOST];
	arpkit::ArpKit kit(u);
	const Sizes z = Measure(u);
	float tall;
	LayAll(u, s, z, laid, tall);
	for (int i = 0; i < s.n; i++)
	{
		const Line& l = s.l[i];
		const float a = Alpha(l, now), h = laid[i].h;
		const float slide = (now - l.at < FADE_IN) ? (1 - a) * u.S(18) : 0;
		u.Fade(a);
		const float px = floorf(x - slide);
		kit.Plate(px, y, z.w, h, u.Ground(190));
		u.Rect(px, y + u.S(6), fmaxf(2, u.S(3)), h - u.S(12), GREEN, 255);
		const float mid = y + z.head * 0.5f + u.S(2);
		float at = px + z.pad;
		if (l.flags & ENCRYPTED)
		{
			Lock(u, at, mid, GREEN);
			at += fmaxf(8, u.S(12)) + u.S(7);
		}
		at = (float)u.Text(at, mid, l.channel, F_MONO, z.name, GREEN, 255, AL_LEFT, 0, true, true) + u.S(10);
		u.Rect(at, mid - u.S(6), 1, u.S(12), GREEN_DIM, 200);
		at += u.S(10);
		char name[64];
		u.Fit(name, sizeof(name), l.name, F_BODY_BOLD, z.name, px + z.w - z.pad - at);
		u.Text(at, mid, name, F_BODY_BOLD, z.name, (l.flags & OWN) ? MUTED : TEXT, 255, AL_LEFT, 0, true, true);
		float ry = y + z.head + z.step * 0.5f;
		for (int r = 0; r < laid[i].rows; r++, ry += z.step)
			u.Text(px + z.pad, ry, laid[i].row[r], F_BODY_MED, z.words, GREEN, 255, AL_LEFT, 0, true, true);
		y += h + z.gap;
	}
	u.Fade(1);
}
} // namespace h9radio
