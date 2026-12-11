// ---- H9 ARP HUD: where its panels stand, and the OOC panel's fixed frame -----------------------------------------------------
// What h9_arphud.cpp lays out with no engine: the place of a panel in its column (PlaceInColumn), and the OOC panel (the third HUD, ARP_TalkArea's
// "[ARP OOC]" box with arp_ooc 2), which is a frame of a fixed size: a share of the screen's width (cl_h9_arphud_ooc_wide, in percent) and a number of
// text lines (cl_h9_arphud_ooc_lines) under its title row. Each message takes at most cl_h9_arphud_ooc_msglines wrapped lines, cut with "..." beyond;
// the same message again right after it is one line with a count ("Bob: hi (x3)"); the newest messages that fit are shown, the oldest go off the top.
// Nothing of its size depends on the text: the cvars and the screen alone. tests\arphud_layout_test.cpp checks all of it.
#pragma once

#include <string.h>
#include <stdio.h>

namespace h9hud
{
const int OOC_WIDE_DEFAULT = 26, OOC_WIDE_MIN = 15, OOC_WIDE_MAX = 28; // cl_h9_arphud_ooc_wide, percent of the screen's width
const int OOC_LINES_DEFAULT = 6, OOC_LINES_MIN = 2, OOC_LINES_MAX = 12; // cl_h9_arphud_ooc_lines
const int OOC_MSG_DEFAULT = 2, OOC_MSG_MIN = 1, OOC_MSG_MAX = 4;         // cl_h9_arphud_ooc_msglines
const int OOC_MAX_MSGS = 24;  // messages of one HUD that are looked at (H9ARP_MAX_LINES)
const int OOC_ROW_LEN = 192;  // a row's room, with its end (H9ARP_LINE_LEN)
const int SIDE_BAND = 30;     // a panel of a side column ends this far (percent of the width) from the screen's middle side: the middle column's notice
                              // (40% at most, centred) and its other panels (24%) stand between 30% and 70%

inline int ClampInt(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline int OocWidePercent(float cvar) { return cvar <= 0 ? OOC_WIDE_DEFAULT : ClampInt((int)(cvar + 0.5f), OOC_WIDE_MIN, OOC_WIDE_MAX); }
inline int OocLines(float cvar) { return cvar <= 0 ? OOC_LINES_DEFAULT : ClampInt((int)(cvar + 0.5f), OOC_LINES_MIN, OOC_LINES_MAX); }
inline int OocMsgLines(float cvar) { return cvar <= 0 ? OOC_MSG_DEFAULT : ClampInt((int)(cvar + 0.5f), OOC_MSG_MIN, OOC_MSG_MAX); }

// The widest a panel of a side column may be: it ends short of the middle band
inline int SideWideMax(int screenW, int margin) { return screenW * SIDE_BAND / 100 - margin - 4; }

// The OOC frame's width: its share of the screen, never into the middle band
inline int OocWide(int screenW, int margin, int percent)
{
	const int w = screenW * percent / 100, most = SideWideMax(screenW, margin);
	return w < most ? w : most;
}

// Its height: the insets, the title row with the rail under it (titleTall), and the text lines, the lines no more than maxTall holds (at least one)
inline int OocTall(int rowTall, int titleTall, int inT, int inB, int lines, int maxTall, int* linesShown = nullptr)
{
	int n = lines;
	while (n > 1 && inT + inB + titleTall + n * rowTall > maxTall)
		n--;
	if (linesShown)
		*linesShown = n;
	return inT + inB + titleTall + n * rowTall;
}

// The messages as they are shown: the same text again right after itself is one message with its count, " (x3)" after it. in: n texts, the oldest
// first; out: the messages; returns how many
inline int OocCollapse(const char* const* in, int n, char (*out)[OOC_ROW_LEN], int max)
{
	int m = 0, count = 0;
	char last[OOC_ROW_LEN] = "";
	for (int i = 0; i <= n; i++)
	{
		const bool same = i < n && m > 0 && 0 == strcmp(in[i], last);
		if (same)
		{
			count++;
			continue;
		}
		if (m > 0 && count > 1)
		{
			char tail[16];
			snprintf(tail, sizeof(tail), " (x%d)", count);
			const int room = OOC_ROW_LEN - 1 - (int)strlen(tail);
			out[m - 1][room > 0 ? room : 0] = 0;
			strncat(out[m - 1], tail, OOC_ROW_LEN - 1 - strlen(out[m - 1]));
		}
		if (i == n || m >= max)
			break;
		snprintf(out[m], OOC_ROW_LEN, "%s", in[i]);
		snprintf(last, sizeof(last), "%s", in[i]);
		count = 1;
		m++;
	}
	return m;
}

// A message as rows no wider than availW (wide(text): its width in pixels), at most maxRows of them: at the spaces, a word wider than a row cut where
// the row ends; what does not fit in maxRows is left out and the last row ends in "...". Returns the rows.
template <class Wide>
int OocWrap(const char* text, int availW, int maxRows, Wide wide, char (*out)[OOC_ROW_LEN])
{
	int rows = 0;
	char cur[OOC_ROW_LEN];
	int curLen = 0;
	const char* p = text;
	bool cut = false;
	while (*p && !cut)
	{
		while (*p == ' ')
			p++;
		if (!*p)
			break;
		const char* w = p;
		while (*p && *p != ' ')
			p++;
		int wl = (int)(p - w);
		// the word at the end of this row, when it fits
		if (curLen && curLen + 1 + wl < OOC_ROW_LEN)
		{
			char cand[OOC_ROW_LEN];
			memcpy(cand, cur, curLen);
			cand[curLen] = ' ';
			memcpy(cand + curLen + 1, w, wl);
			cand[curLen + 1 + wl] = 0;
			if (wide(cand) <= availW)
			{
				memcpy(cur, cand, curLen + 2 + wl);
				curLen += 1 + wl;
				continue;
			}
		}
		if (curLen)
		{
			if (rows >= maxRows)
			{
				cut = true;
				break;
			}
			memcpy(out[rows++], cur, curLen + 1);
			curLen = 0;
		}
		// the word starts a row, cut where it is wider than one
		while (wl > 0)
		{
			int take = wl < OOC_ROW_LEN - 1 ? wl : OOC_ROW_LEN - 1;
			char piece[OOC_ROW_LEN];
			for (;;)
			{
				memcpy(piece, w, take);
				piece[take] = 0;
				if (take <= 1 || wide(piece) <= availW)
					break;
				take--;
			}
			if (take == wl)
			{
				memcpy(cur, piece, take + 1);
				curLen = take;
				break;
			}
			if (rows >= maxRows)
			{
				cut = true;
				break;
			}
			memcpy(out[rows++], piece, take + 1);
			w += take;
			wl -= take;
		}
	}
	if (curLen && !cut)
	{
		if (rows < maxRows)
			memcpy(out[rows++], cur, curLen + 1);
		else
			cut = true;
	}
	if (cut && rows > 0)
	{
		// the last row ends in "...": letters go from its end until it fits
		char* last = out[rows - 1];
		int len = (int)strlen(last);
		for (;;)
		{
			char cand[OOC_ROW_LEN];
			snprintf(cand, sizeof(cand), "%.*s...", len, last);
			if (len == 0 || wide(cand) <= availW)
			{
				memcpy(last, cand, strlen(cand) + 1);
				break;
			}
			len--;
			while (len > 0 && last[len - 1] == ' ')
				len--;
		}
	}
	return rows;
}

// The first of n messages shown, so that the newest ones fit in lines rows whole (rows[i]: the rows message i takes); n when none fits
inline int OocFirstShown(const int* rows, int n, int lines)
{
	int used = 0, first = n;
	for (int i = n - 1; i >= 0; i--)
	{
		if (used + rows[i] > lines)
			break;
		used += rows[i];
		first = i;
	}
	return first;
}

// The screen as the panels are placed on it: its size, the safe area, the bottom of the stack of notices (the middle column's top row starts under it), and
// the box kept clear round the crosshair (the middle column)
struct Screen
{
	int w, h;
	int sx0, sy0, sx1, sy1;
	int stackBottom;
	int margin;
};

// The column and the row (0 to 2) of the place the server gave a HUD (arp_hudN_x and _y, thousandths, -1 centred)
inline int ColOf(int x) { return (x < 0) ? 1 : (x < 330 ? 0 : (x > 660 ? 2 : 1)); }
inline int RowOf(int y) { return (y < 0) ? 1 : (y < 330 ? 0 : (y > 660 ? 2 : 1)); }

// Where a panel goes, from the place the server gave it (serverY, thousandths): the nearest of three columns and three rows of the safe area. The top row of a
// side column starts clear of what the HUD draws there, the left one also under the weapon bar (barClear), the top row of the middle column beneath the
// stack of notices, the bottom row stands on the safe area's bottom, the middle row is the height the server asked for. A panel stands under those already
// in its column (colBottom, which it moves down), and one in the middle column keeps off the crosshair box. It never covers a panel above it: one that
// does not fit between them and the safe area's bottom is not placed (false) and the column is left as it was.
inline bool PlaceInColumn(const Screen& sc, int col, int row, int serverY, int wide, int tall, int barClear, int colBottom[3], int& x, int& y)
{
	x = (col == 0) ? sc.margin : (col == 2 ? sc.w - wide - sc.margin : (sc.w - wide) / 2);
	if (row == 0)
	{
		y = sc.sy0 > (col == 2 ? 104 : 32) ? sc.sy0 : (col == 2 ? 104 : 32);
		if (col == 1 && y < sc.stackBottom)
			y = sc.stackBottom;
		else if (col == 0 && y < barClear)
			y = barClear;
	}
	else if (row == 2)
		y = (col == 1 && serverY >= 0) ? serverY * sc.h / 1000 : sc.sy1 - tall;
	else
		y = (serverY >= 0) ? serverY * sc.h / 1000 : (sc.sy0 + sc.sy1 - tall) / 2;
	const int floor = colBottom[col] > sc.sy0 ? colBottom[col] : sc.sy0;
	if (y < colBottom[col])
		y = colBottom[col];
	if (y + tall > sc.sy1)
		y = sc.sy1 - tall;
	if (y < floor)
		return false; // it would cover the panel above it, or leave the safe area

	if (col == 1)
	{
		const int cx0 = sc.w / 2 - sc.w * 12 / 100, cx1 = sc.w / 2 + sc.w * 12 / 100;
		const int cy0 = sc.h / 2 - sc.h * 6 / 100, cy1 = sc.h / 2 + sc.h * 6 / 100;
		if (x < cx1 && x + wide > cx0 && y < cy1 && y + tall > cy0)
		{
			if (cy0 - 4 - tall >= floor)
				y = cy0 - 4 - tall;
			else if (cy1 + 4 + tall <= sc.sy1)
				y = cy1 + 4;
		}
	}
	colBottom[col] = y + tall + 6;
	return true;
}
} // namespace h9hud
