// ---- H9 VGUI: the colours of a notice's lines ------------------------------------------------------------------------------------------
// A NOTICE or a STATUS may carry a colour for each of its first lines, after every other field of its message: a byte n (0 to
// H9V_NOTICE_LINE_COLOURS), then n times r, g, b. Line i of the text (the lines split at '\n') is drawn in colour i, and the lines past n in
// the notice's own colour; colours past the last line are not used. A message that ends at its text (a server that sends no colours) has
// none; a count above H9V_NOTICE_LINE_COLOURS, or colours cut short, are read as none: the whole notice is in its own colour. A game that
// reads no colours stops at the text and drops the bytes after it, so the colours need no protocol number. A line's colour goes through
// the theme as the notice's own does (h9_theme.h: only H9's purples move), and 0 0 0 is the panels' text colour, as it is for the notice's.
//
// No engine here: tests\test_noticelines.cpp builds this file alone.
#pragma once

#include <string.h>

#define H9V_NOTICE_LINE_COLOURS 8 // lines of a notice that may have a colour of their own

struct H9LineColours
{
	int count; // 0 to H9V_NOTICE_LINE_COLOURS
	unsigned char rgb[H9V_NOTICE_LINE_COLOURS][3];
};

namespace h9noticelines
{
// The colours, read with the message reader's own two functions: readByte() gives the next byte (and fails past the end of the message),
// ok() says that no read has failed. out is left with none unless every byte of them is there.
template <typename ReadByte, typename Ok>
inline void Read(H9LineColours& out, ReadByte readByte, Ok ok)
{
	out.count = 0;
	const int n = readByte();
	if (!ok() || n < 0 || n > H9V_NOTICE_LINE_COLOURS)
		return;
	H9LineColours got;
	got.count = n;
	for (int i = 0; i < n; i++)
	{
		for (int c = 0; c < 3; c++)
			got.rgb[i][c] = (unsigned char)readByte();
	}
	if (!ok())
		return;
	out = got;
}

// The colour line `line` is drawn in: r, g and b come in as the notice's own and are changed to the line's when the notice carries one;
// true then.
inline bool Colour(const H9LineColours& lc, int line, int& r, int& g, int& b)
{
	if (line < 0 || line >= lc.count || line >= H9V_NOTICE_LINE_COLOURS)
		return false;
	r = lc.rgb[line][0];
	g = lc.rgb[line][1];
	b = lc.rgb[line][2];
	return true;
}

// A notice's text as at most maxRows rows of LEN bytes: split at '\n', and a line that does not fit (fits(row) says no) goes on in the next
// row at a space; a word that is wider than a row by itself is cut where the row ends. from[i] is the line of the text that row i belongs
// to, for its colour. rows is how many there are; false when a wrapped text has more than maxRows of them (the rest is left out).
template <int LEN, typename Fits>
inline bool Split(const char* text, char (*out)[LEN], int* from, int maxRows, int& rows, Fits fits)
{
	rows = 0;
	bool wrapped = false;
	const char* p = text;
	for (int line = 0;; line++)
	{
		const char* e = p;
		while (*e && *e != '\n')
			e++;
		bool more = true;
		while (more)
		{
			if (rows >= maxRows)
				return !wrapped;
			char* o = out[rows];
			int n = (int)(e - p) < LEN - 1 ? (int)(e - p) : LEN - 1;
			memcpy(o, p, n);
			o[n] = 0;
			more = false;
			if (n > 1 && !fits(o))
			{
				// as many whole words as fit, else as many characters
				int cut = 0;
				for (int i = n - 1; i > 0 && !cut; i--)
				{
					if (o[i] != ' ' || o[i - 1] == ' ')
						continue;
					const char was = o[i];
					o[i] = 0;
					if (fits(o))
						cut = i;
					else
						o[i] = was;
				}
				if (!cut)
				{
					cut = n - 1;
					for (; cut > 1; cut--)
					{
						o[cut] = 0;
						if (fits(o))
							break;
					}
					o[cut] = 0;
				}
				p += cut;
				while (p < e && *p == ' ')
					p++;
				more = p < e;
				wrapped = wrapped || more;
			}
			from[rows++] = line;
		}
		if (!*e)
			return true;
		p = e + 1;
	}
}
} // namespace h9noticelines
