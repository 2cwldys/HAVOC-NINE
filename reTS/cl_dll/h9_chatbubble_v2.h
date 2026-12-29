// ---- H9 chat bubbles in the new look (every mode that has it) -------------------------------------------------------------------------------------
// The box over a speaker's head (h9_chatbubble.cpp) with the command UI's pieces: the name, when it is shown, in the speaker's team colour over its
// line, then the words, red for an action, yellow for a shout. Whose words show, where the box stands and for how long is h9_chatbubble.cpp's. Pure, as h9_cmdui.h.
#pragma once

#include "h9_arpkit_v2.h"

namespace bubble2
{
using namespace cmdui;

const int LINE_LEN = 168;  // h9_chatbubble.cpp's
const int LINES_MAX = 5;   // the most cl_h9_chatbubble_lines gives

struct Look
{
	int w = 8, h = 8;
	float k = 1;       // cl_h9_chatbubble_scale's step
	bool box = true;
	int n = 0;
	char name[LINE_LEN] = "";
	char line[LINES_MAX][LINE_LEN];
};
const float NAME_ROW = 31, ROW = 27, PAD_X = 20, PAD_Y = 8;

// Cut from the end until it fits with "...", never inside a character of more than one byte
inline void Cut(Ui& ui, char* text, int face, float px, float w)
{
	char tmp[LINE_LEN + 4];
	int len = (int)strlen(text);
	for (;;)
	{
		snprintf(tmp, sizeof(tmp), "%.*s...", len, text);
		if (len <= 0 || ui.TextW(tmp, face, px) <= w)
			break;
		len--;
		while (len > 0 && (((unsigned char)text[len]) & 0xC0) == 0x80)
			len--;
	}
	snprintf(text, LINE_LEN, "%.*s", LINE_LEN - 1, tmp);
}

// Laid out no wider than maxW, in at most maxLines lines of words
inline void Fit(Ui& ui, const char* name, const char* text, int maxLines, float k, bool box, float maxW, Look& l)
{
	l = Look();
	l.k = k, l.box = box;
	const float room = maxW - 2 * ui.S(PAD_X * k), px = 22 * k;
	maxLines = maxLines < 1 ? 1 : (maxLines > LINES_MAX ? LINES_MAX : maxLines);
	bool more = false;
	for (const char* p = text; *p && !more;)
	{
		while (*p == ' ')
			p++;
		if (!*p)
			break;
		if (l.n == maxLines)
		{
			more = true;
			break;
		}
		char* cur = l.line[l.n];
		cur[0] = 0;
		int have = 0;
		const char* at = p;
		for (;;)
		{
			const char* e = at;
			while (*e == ' ')
				e++;
			while (*e && *e != ' ')
				e++;
			const int take = (int)(e - at);
			if (!take || have + take >= LINE_LEN)
				break;
			memcpy(cur + have, at, take);
			cur[have + take] = 0;
			if (ui.TextW(cur, F_BODY, px) > room)
			{
				cur[have] = 0;
				break;
			}
			have += take, at = e;
		}
		if (!have)
		{
			// a word wider than a line: the longest start of it that fits, whole characters only
			int best = 0;
			for (int i = 1; p[i - 1] && p[i - 1] != ' ' && i < LINE_LEN; i++)
			{
				memcpy(cur, p, i);
				cur[i] = 0;
				if ((((unsigned char)p[i]) & 0xC0) == 0x80)
					continue;
				if (best && ui.TextW(cur, F_BODY, px) > room)
					break;
				best = i;
			}
			have = best > 0 ? best : 1;
			memcpy(cur, p, have);
			cur[have] = 0;
			at = p + have;
		}
		l.n++;
		p = at;
	}
	if (more && l.n)
		Cut(ui, l.line[l.n - 1], F_BODY, px, room);
	float widest = 0;
	for (int i = 0; i < l.n; i++)
		widest = fmaxf(widest, (float)ui.TextW(l.line[i], F_BODY, px));
	if (name && *name)
	{
		snprintf(l.name, sizeof(l.name), "%s", name);
		if (ui.TextW(l.name, F_BODY_BOLD, px) > room)
			Cut(ui, l.name, F_BODY_BOLD, px, room);
		widest = fmaxf(widest, (float)ui.TextW(l.name, F_BODY_BOLD, px));
	}
	l.w = (int)ceilf(widest + 2 * ui.S(PAD_X * k));
	l.h = (int)ceilf(ui.S(k * (2 * PAD_Y + l.n * ROW + (l.name[0] ? NAME_ROW : 0))));
}

enum { TONE_PLAIN, TONE_ACTION, TONE_SHOUT }; // what the words are: said, done (/me, red), shouted (/shout, yellow)
const Rgb SHOUT = {255, 220, 60};

inline void Paint(Ui& ui, const Look& l, float x, float y, Rgb nameCol, int tone)
{
	const float k = l.k, px = 22 * k, mx = x + l.w / 2.0f;
	arpkit::ArpKit kit(ui);
	if (l.box)
		kit.Slab(x, y, (float)l.w, (float)l.h, 9 * k, BG, 222, &EDGE, 230);
	float at = y + ui.S(PAD_Y * k);
	if (l.name[0])
	{
		ui.G().Exact(true); // the team's colour as it is
		ui.Text(mx, at + ui.S(ROW * k) / 2, l.name, F_BODY_BOLD, px, nameCol, 255, AL_CENTRE, 0, true, true);
		ui.G().Exact(false);
		if (l.box)
			ui.Rect(x + ui.S(12 * k), floorf(at + ui.S((ROW + 1) * k)), l.w - ui.S(24 * k), 1, EDGE, 200);
		at += ui.S(NAME_ROW * k);
	}
	for (int i = 0; i < l.n; i++, at += ui.S(ROW * k))
		ui.Text(mx, at + ui.S(ROW * k) / 2, l.line[i], F_BODY, px, tone == TONE_SHOUT ? SHOUT : (tone == TONE_ACTION ? BAD : TEXT), 255, AL_CENTRE, 0, true, true);
}
} // namespace bubble2
