// ---- H9 ARP inventory and exchange: how it is drawn -------------------------------------------------------------------------------
// Every box and every word of the windows, over a InvCanvas: the engine part gives it FillRGBA and the HUD font (h9_arpinv.cpp), a test gives
// it a list of what was drawn (tests\render_arpinv.cpp, which writes the preview pictures). The panels are the purple of the other H9
// panels: lit 182 145 234, rail 133 98 178, detail 166 154 192.
#pragma once

#include "h9_arpinv_ui.h"

#include <ctype.h>

namespace arpinv
{
struct InvCanvas
{
	virtual ~InvCanvas() {}
	virtual void Fill(int x, int y, int w, int h, int r, int g, int b, int a) = 0;
	virtual void Text(int x, int y, int maxX, const char* s, int r, int g, int b) = 0; // stops before a glyph crosses maxX
	virtual int TextW(const char* s) = 0;
	virtual int CharH() = 0;
	virtual int Width() = 0;
	virtual int Height() = 0;
	virtual int IconFrame(const char* name) { (void)name; return -1; } // the frame of an item's picture, -1 for none
	// an ICON_PX square picture: a frame of H9's sheet, or MS_FRAME0 and more a frame of msscript's (MsIconFrame)
	virtual void Icon(int frame, int x, int y) { (void)frame; (void)x; (void)y; }
	// msscript's own sheet (sprites/ms_icons.spr and .txt), looked in only on a map whose server speaks MSInv and only when H9's has no frame for
	// the name: the frame there, -1 for none
	virtual int MsIconFrame(const char* name) { (void)name; return -1; }
	// the side of a frame of msscript's sheet in pixels, 0 for a frame it has not
	virtual int MsIconSide(int frame) { (void)frame; return 0; }
	// A colour drawn as it is, not moved to the colour the player gives H9's panels: a tier's colour means the tier whatever the panels' colour.
	virtual void FillExact(int x, int y, int w, int h, int r, int g, int b, int a) { Fill(x, y, w, h, r, g, b, a); }
	virtual void TextExact(int x, int y, int maxX, const char* s, int r, int g, int b) { Text(x, y, maxX, s, r, g, b); }
	// An attachment's tiny picture (index 0 silencer, 1 laser sight, 2 flashlight, 3 scope, EQUIP_ICON the check mark of an equipped item: a frame of
	// sprites/h9_attach.spr, ATTACH_PX square) with its top left corner at x, y. False when the sheet, or that frame of it, is not there: the painter draws a
	// square of the picture's colour then.
	virtual bool AttachIcon(int index, int x, int y) { (void)index; (void)x; (void)y; return false; }
};

const int ICON_PX = 32; // the side of a picture of sprites/h9_arpicons.spr (modelling/arpicons/make_arpicons.py)
const int MS_FRAME0 = 4096; // Icon's frames from here are msscript's sheet's (frame - MS_FRAME0)
const int MS_SIZES = 3;     // the sizes of each picture in msscript's sheet, largest first
const int ATTACH_PX = 12;   // the side of a frame of sprites/h9_attach.spr (modelling/arpicons/make_attach_sprite.py)
const int EQUIP_ICON = ATTACH_KINDS; // the frame after the attachments': the check mark of an item that is wielded or worn
const int TILE_ICONS = ATTACH_KINDS + 1; // the most tiny pictures a tile has: the check mark and the four attachments

// Where a tile's tiny pictures go (the check mark of an equipped item first, then the attachments): down its left edge from top (the first row under the corner's
// marker, WIELDED, WORN or HELD), one under another a pixel apart, then a second column beside the first when one does not hold them all. What the tile has no
// room for is left out: the panel of the selected item names every one. Fills xs and ys with up to count top left corners; returns how many fit.
inline int AttachSpots(const IRect& tile, int top, int count, int xs[], int ys[])
{
	const int bottom = tile.B() - 3;
	int n = 0;
	for (int col = 0; col < 2 && n < count; col++)
		for (int y = top; y + ATTACH_PX <= bottom && n < count; y += ATTACH_PX + 1)
		{
			xs[n] = tile.x + 3 + col * (ATTACH_PX + 1);
			ys[n] = y;
			n++;
		}
	return n;
}

// The first row of a tile under its corner's marker: the HELD of an exchange, else the WIELDED or WORN box, else the tile's top margin
inline int MarkBottom(const IRect& tile, int charH, bool held, bool marked)
{
	if (held)
		return tile.y + 4 + charH + 2;
	if (marked)
		return tile.y + 2 + charH + 2 + 2;
	return tile.y + 3;
}

// What a tile leaves for its picture: the tile less a margin of 5, and less the lines of the font for the name when the tile has some (nameLines of them,
// and 4 more under the picture). A picture is drawn when that holds it (a little under its size: it is centred and may touch the margin).
inline IRect PictureArea(const IRect& tile, int charH, int nameLines)
{
	return IRect(tile.x + 5, tile.y + 5, tile.w - 10, tile.h - 10 - (nameLines > 0 ? nameLines * charH + 4 : 0));
}
inline bool PictureFits(const IRect& area)
{
	return area.w >= ICON_PX - 4 && area.h >= ICON_PX - 8;
}

// The width a line of a tile's name may have: the tile less 3 pixels on each side. The lines are centred under the picture.
inline int NameRoom(const IRect& tile)
{
	return tile.w - 6;
}

// The lines of the font a tile can give to the name of its item and still hold the item's picture: three on the 96 pixel tile of a screen 1000 pixels high or
// more, two on the 80 pixel tile (700 and more), none on the 48 pixel tile of a smaller screen or when the font is taller than the tile can spare.
inline int NameLines(const IRect& tile, int charH)
{
	int n = 0;
	while (n < 6 && PictureFits(PictureArea(tile, charH, n + 1)))
		n++;
	return n;
}

// How a tile holds the picture of its item: over the name's lines, alone when the tile is too small for both (the 48 pixel tile of a screen under 700
// pixels high, or a font taller than the tile can spare; the name is then in the panel of the selected item and the status row), or not at all, when even
// the picture alone does not fit: a monogram.
enum
{
	PIC_NONE = 0,
	PIC_ALONE = 1,
	PIC_WITH_NAME = 2
};
inline int PictureLayout(const IRect& tile, int charH, bool showName)
{
	if (showName && NameLines(tile, charH) > 0)
		return PIC_WITH_NAME;
	if (PictureFits(PictureArea(tile, charH, 0)))
		return PIC_ALONE;
	return PIC_NONE;
}

// The two letters of a monogram: the name's first letter and the first of its second word, else its second letter.
inline void Monogram(const char* name, char out[3])
{
	const char* second = strchr(name, ' ');
	out[0] = (char)toupper((unsigned char)name[0]);
	out[1] = (char)(second && second[1] ? toupper((unsigned char)second[1]) : (strlen(name) > 1 ? tolower((unsigned char)name[1]) : 0));
	out[2] = 0;
}

struct Col
{
	int r, g, b;
};
const Col LIT = {182, 145, 234};
const Col RAIL = {133, 98, 178};
const Col DET = {166, 154, 192};
const Col TXT = {235, 230, 245};
const Col OKC = {96, 200, 120};
const Col WARN = {236, 204, 84};
const Col BAD = {236, 96, 96};
const Col DARK = {14, 10, 24};
// each attachment's colour, as its picture has it, and the check mark's: what stands in for the picture where the sheet is missing
const Col ATTACH_COL[ATTACH_KINDS] = {{176, 180, 192}, {236, 72, 72}, {244, 222, 112}, {96, 204, 236}};
const Col EQUIP_COL = {244, 236, 255};

struct InvPainter
{
	InvCanvas& cv;
	const Model& md;
	const Ui& ui;
	InvLayout L;
	float now;

	InvPainter(InvCanvas& c, const Model& m, const Ui& u, float t) : cv(c), md(m), ui(u), L(BuildLayout(m, c.Width(), c.Height(), c.CharH(), u.scroll, u.sScroll, &u.win, u.cScroll)), now(t) {}

	// ---- text
	void Txt(int x, int y, const char* s, const Col& c, int maxX = 0) { cv.Text(x, y, maxX > 0 ? maxX : cv.Width(), s, c.r, c.g, c.b); }
	void TxtBold(int x, int y, const char* s, const Col& c, int maxX = 0)
	{
		Txt(x, y, s, c, maxX);
		Txt(x + 1, y, s, c, maxX > 0 ? maxX + 1 : 0);
	}
	void TxtCentre(const IRect& r, const char* s, const Col& c)
	{
		const int x = r.x + (r.w - cv.TextW(s)) / 2;
		const int y = r.y + (r.h - cv.CharH()) / 2;
		Txt(x < r.x ? r.x : x, y, s, c, r.R());
	}
	void TxtRight(int right, int y, const char* s, const Col& c) { Txt(right - cv.TextW(s), y, s, c, right + 1); }
	// The first of the texts that fits maxW pixels: the last of them when none does.
	const char* FitText(const char* const* options, int n, int maxW)
	{
		for (int i = 0; i < n; i++)
			if (cv.TextW(options[i]) <= maxW)
				return options[i];
		return options[n - 1];
	}

	// Breaks text at spaces into lines no wider than maxW; returns the lines made.
	int Wrap(const char* text, int maxW, char lines[][100], int maxLines)
	{
		int n = 0;
		char cur[100];
		cur[0] = 0;
		const char* p = text;
		while (*p && n < maxLines)
		{
			char word[64];
			int wl = 0;
			while (*p && *p != ' ' && wl < (int)sizeof(word) - 1)
				word[wl++] = *p++;
			word[wl] = 0;
			while (*p == ' ')
				p++;
			char trial[200];
			snprintf(trial, sizeof(trial), "%s%s%s", cur, cur[0] ? " " : "", word);
			if (cur[0] && cv.TextW(trial) > maxW)
			{
				strncpy(lines[n], cur, 99);
				lines[n][99] = 0;
				n++;
				if (n >= maxLines)
					return n;
				strncpy(cur, word, 99);
				cur[99] = 0;
			}
			else
			{
				strncpy(cur, trial, 99);
				cur[99] = 0;
			}
		}
		if (cur[0] && n < maxLines)
		{
			strncpy(lines[n], cur, 99);
			lines[n][99] = 0;
			n++;
		}
		return n;
	}

	// Shortens a line until it and "..." after it fit room pixels, and ends it in the dots.
	void Ellipsize(char* line, int room)
	{
		int len = (int)strlen(line);
		char trial[112];
		for (;;)
		{
			while (len > 0 && line[len - 1] == ' ')
				len--;
			snprintf(trial, sizeof(trial), "%.*s...", len, line);
			if (len == 0 || cv.TextW(trial) <= room)
				break;
			len--;
		}
		strncpy(line, trial, 99);
		line[99] = 0;
	}

	// An item's name for a tile: broken at spaces into at most maxLines lines no wider than room pixels. A line that is still wider (one word) and the last line of
	// a name that needs more lines end in "...": a name is never cut off without a sign. lines holds maxLines + 1 lines.
	int WrapName(const char* name, int room, int maxLines, char lines[][100])
	{
		int n = Wrap(name, room, lines, maxLines + 1);
		const bool more = n > maxLines;
		if (more)
			n = maxLines;
		for (int i = 0; i < n; i++)
			if ((more && i == n - 1) || cv.TextW(lines[i]) > room)
				Ellipsize(lines[i], room);
		return n;
	}

	// ---- boxes
	void FillBox(const IRect& r, const Col& c, int a)
	{
		if (r.w > 0 && r.h > 0)
			cv.Fill(r.x, r.y, r.w, r.h, c.r, c.g, c.b, a);
	}
	void FrameBox(const IRect& r, const Col& c, int a, int t = 1)
	{
		cv.Fill(r.x, r.y, r.w, t, c.r, c.g, c.b, a);
		cv.Fill(r.x, r.B() - t, r.w, t, c.r, c.g, c.b, a);
		cv.Fill(r.x, r.y, t, r.h, c.r, c.g, c.b, a);
		cv.Fill(r.R() - t, r.y, t, r.h, c.r, c.g, c.b, a);
	}
	// the corner brackets of every H9 panel
	void CornerMarks(const IRect& r, const Col& c)
	{
		const int n = 14, t = 2;
		cv.Fill(r.x, r.y, n, t, c.r, c.g, c.b, 255);
		cv.Fill(r.x, r.y, t, n, c.r, c.g, c.b, 255);
		cv.Fill(r.R() - n, r.y, n, t, c.r, c.g, c.b, 255);
		cv.Fill(r.R() - t, r.y, t, n, c.r, c.g, c.b, 255);
		cv.Fill(r.x, r.B() - t, n, t, c.r, c.g, c.b, 255);
		cv.Fill(r.x, r.B() - n, t, n, c.r, c.g, c.b, 255);
		cv.Fill(r.R() - n, r.B() - t, n, t, c.r, c.g, c.b, 255);
		cv.Fill(r.R() - t, r.B() - n, t, n, c.r, c.g, c.b, 255);
	}
	void PanelBox(const IRect& r)
	{
		const Col dark = {16, 12, 28};
		FillBox(r, dark, 228);
		FrameBox(r, RAIL, 160);
		CornerMarks(r, LIT);
	}
	// A triangle in the middle of r, its point up or down: the window fonts have no caret ("^" is a dot near the top or nothing)
	void Arrow(const IRect& r, bool up, const Col& c)
	{
		const int side = (r.w < r.h ? r.w : r.h);
		const int tw = side / 2 > 3 ? side / 2 : 3, th = tw / 2 + 1;
		const int cx = r.x + r.w / 2, top = r.y + (r.h - th) / 2;
		for (int row = 0; row < th; row++)
		{
			const int k = up ? row : th - 1 - row, half = (tw / 2) * (k + 1) / th;
			cv.Fill(cx - half, top + row, half * 2 + 1, 1, c.r, c.g, c.b, 255);
		}
	}

	void PushButton(const IRect& r, const char* label, bool enabled, bool hot)
	{
		const Col dark = {10, 8, 18};
		if (enabled && hot)
			FillBox(r, LIT, 95);
		else if (enabled)
			FillBox(r, RAIL, 45);
		else
			FillBox(r, dark, 200);
		FrameBox(r, enabled ? LIT : RAIL, enabled ? 220 : 90);
		if (!strcmp(label, "^") || !strcmp(label, "v") || !strcmp(label, "V"))
			Arrow(r, label[0] == '^', enabled ? TXT : DET);
		else
			TxtCentre(r, label, enabled ? TXT : DET);
	}

	// ---- items
	// A tile: the item's picture or monogram, its count, its name. reserved is the count a cell's open exchange holds. A name the server sent with the item (the
	// other player's offer: a kind this player's catalog may not hold) is the tile's name, else the catalog's.
	// ---- msscript's additions (MSInv): a tier's colour, drawn as it is
	void FillTier(const IRect& r, const MsTier& t, int a)
	{
		if (r.w > 0 && r.h > 0)
			cv.FillExact(r.x, r.y, r.w, r.h, t.r, t.g, t.b, a);
	}
	void FrameTier(const IRect& r, const MsTier& t, int a, int th)
	{
		cv.FillExact(r.x, r.y, r.w, th, t.r, t.g, t.b, a);
		cv.FillExact(r.x, r.B() - th, r.w, th, t.r, t.g, t.b, a);
		cv.FillExact(r.x, r.y, th, r.h, t.r, t.g, t.b, a);
		cv.FillExact(r.R() - th, r.y, th, r.h, t.r, t.g, t.b, a);
	}
	void TxtTier(int x, int y, const char* s, const MsTier& t, int maxX = 0) { cv.TextExact(x, y, maxX > 0 ? maxX : cv.Width(), s, t.r, t.g, t.b); }

	// The frame of an item's picture: H9's sheet by the tile's name (as it always was), then by the name MSInv gave its picture, then, on a map whose
	// server speaks MSInv, msscript's own sheet by that name (MS_FRAME0 and more). -1: a monogram.
	// On an adventure map (MSInv) msscript's sheet comes first: its pictures are drawn from the models the items lie as in the game, at the larger
	// sizes, and an item may share its name with one of H9's (msscript's Combat Knife is not TS's). H9's sheet is looked in after, and always elsewhere.
	// Only an item that MSInv named a picture for (KINDS) looks in msscript's sheet first: Apollo RP's own items keep H9's pictures where the server sends
	// MSInv for its marks alone (ARP_Inventory with arp_h9_guns_held), and look in msscript's sheet only when H9's has none.
	int PictureFrame(int kindId, const char* name, bool sent)
	{
		const char* pic = sent ? name : md.PictureName(kindId);
		if (md.ms.active && !sent && md.HasMsPicture(kindId))
		{
			const int own = cv.MsIconFrame(pic);
			if (own >= 0)
				return MS_FRAME0 + own;
		}
		int frame = cv.IconFrame(name);
		if (frame < 0 && pic != name && strcmp(pic, name) != 0)
			frame = cv.IconFrame(pic);
		if (frame < 0 && md.ms.active && (sent || !md.HasMsPicture(kindId)))
		{
			const int own = cv.MsIconFrame(pic);
			if (own >= 0)
				return MS_FRAME0 + own;
		}
		return frame;
	}

	// msscript's sheet holds each picture MS_SIZES times, largest first (64, 48 and 32 pixels: msscript/icons/make_icons.mjs), the list naming the first.
	// The picture a tile shows is the largest that fits over one line of the name (the whole name is in the panel of the selected item), or alone when
	// the tile has no line to spare; frame -1: none fits, a monogram.
	struct MsPick
	{
		int frame, side, lines;
	};
	MsPick MsPicture(const IRect& r, int ch, int first, bool showName)
	{
		for (int lines = showName ? 1 : 0; lines >= 0; lines--)
		{
			const IRect a = PictureArea(r, ch, lines);
			for (int v = 0; v < MS_SIZES; v++)
			{
				const int s = cv.MsIconSide(first + v);
				if (s > 0 && a.w >= s - 4 && a.h >= s - 8)
				{
					MsPick p = {first + v, s, lines};
					return p;
				}
			}
		}
		MsPick none = {-1, 0, 0};
		return none;
	}

	// A marker on a tile: what is wielded or worn, in the tile's top left corner (the count is in its top right), never over the picture: the word when
	// the corner has room for it beside the picture, else its letter ("E" equipped, "W" worn; the panel of the selected item says the word).
	void DrawMarks(const IRect& r, int marks, int countW, int picture)
	{
		if (!marks)
			return;
		const char* wielded[2] = {"WIELDED", "E"};
		const char* worn[2] = {"WORN", "W"};
		const char* installed[2] = {"INSTALLED", "I"};
		int room = r.w - 8 - (countW ? countW + 6 : 0);
		if (picture > 0 && room > (r.w - picture) / 2 - 3)
			room = (r.w - picture) / 2 - 3;
		const char* word = (marks & MARK_INSTALLED) ? FitText(installed, 2, room - 4) : (marks & MARK_WORN) ? FitText(worn, 2, room - 4) : FitText(wielded, 2, room - 4);
		const int ch = cv.CharH();
		const int w = cv.TextW(word) + 4;
		const IRect box(r.x + 2, r.y + 2, w, ch + 2);
		FillBox(box, DARK, 230);
		FrameBox(box, OKC, 200);
		Txt(box.x + 2, box.y + 1, word, OKC, box.R());
	}

	// One tiny picture at a spot: a frame of the sheet, or a square of its colour where the sheet (or that frame of it) is missing
	void DrawTiny(int index, const Col& c, int x, int y)
	{
		if (cv.AttachIcon(index, x, y))
			return;
		const IRect box(x + 2, y + 2, ATTACH_PX - 4, ATTACH_PX - 4);
		FillBox(IRect(box.x - 1, box.y - 1, box.w + 2, box.h + 2), DARK, 230);
		cv.FillExact(box.x, box.y, box.w, box.h, c.r, c.g, c.b, 255);
	}

	// The tiny pictures of a tile, at the spots AttachSpots gave: the check mark of an item that is wielded or worn (marks), then what is mounted on a gun, in
	// the order of the bits
	void DrawAttach(int attach, int marks, const int xs[], const int ys[], int spots)
	{
		int s = 0;
		if (marks && s < spots)
		{
			DrawTiny(EQUIP_ICON, EQUIP_COL, xs[s], ys[s]);
			s++;
		}
		for (int i = 0; i < ATTACH_KINDS && s < spots; i++)
		{
			if (!(attach & (1 << i)))
				continue;
			DrawTiny(i, ATTACH_COL[i], xs[s], ys[s]);
			s++;
		}
	}

	void DrawTile(const IRect& r, int kindId, int n, int reserved, bool selected, bool hot, bool showName, const char* sentName = nullptr, int marks = 0, int cellAttach = 0)
	{
		FillBox(r, DARK, 235);
		if (kindId == 0)
		{
			FrameBox(r, RAIL, 60);
			return;
		}
		const Col* pal[8] = {&LIT, &OKC, &WARN, &RAIL, &BAD, &DET, &TXT, &LIT};
		const Col hue = *pal[(kindId * 7 + 3) % 8];
		const bool sent = sentName && sentName[0];
		char shown[NAME_LEN];
		md.TileName(kindId, marks, shown, sizeof(shown));
		const char* name = sent ? sentName : shown;
		const MsTier* tier = sent ? nullptr : md.TierOf(kindId);
		if (tier)
			FillTier(IRect(r.x + 2, r.y + 2, r.w - 4, r.h - 4), *tier, 26); // a breath of the tier's colour behind the picture

		const int ch = cv.CharH();
		int frame = PictureFrame(kindId, name, sent);
		int layout = frame >= 0 ? PictureLayout(r, ch, showName) : PIC_NONE;
		// the name has every line the tile can spare under the picture (NameLines), and one at least when the tile has a monogram: the name is then the only
		// thing that says what the tile holds
		int nameLines = -1;
		int side = ICON_PX;
		if (frame >= MS_FRAME0)
		{
			// msscript's sheet holds each picture at several sizes: the largest the tile holds over one line of the name (MsPicture)
			const MsPick pick = MsPicture(r, ch, frame - MS_FRAME0, showName);
			if (pick.frame < 0)
				layout = PIC_NONE;
			else
			{
				frame = MS_FRAME0 + pick.frame;
				side = pick.side;
				nameLines = pick.lines;
				layout = pick.lines > 0 ? PIC_WITH_NAME : PIC_ALONE;
			}
		}
		const bool nameShown = showName && layout != PIC_ALONE;
		// the check mark of an item that is wielded or worn and what is mounted on a gun: their icons go down the left edge (DrawAttach), and the lines of the
		// name keep to the right of any that reach them
		const int attach = sent ? 0 : ((cellAttach & CELL_ATTACH_TOLD) ? (cellAttach & ATTACH_MASK) : md.AttachOf(kindId));
		int ax[TILE_ICONS], ay[TILE_ICONS], nAttach = marks ? 1 : 0;
		for (int i = 0; i < ATTACH_KINDS; i++)
			nAttach += (attach >> i) & 1;
		nAttach = AttachSpots(r, MarkBottom(r, ch, reserved > 0, marks != 0), nAttach, ax, ay);
		if (nameLines < 0)
		{
			nameLines = 0;
			if (nameShown)
			{
				nameLines = NameLines(r, ch);
				if (nameLines < 1)
					nameLines = 1;
			}
		}
		const IRect icon = PictureArea(r, ch, nameLines);
		if (layout != PIC_NONE)
		{
			cv.Icon(frame, icon.x + (icon.w - side) / 2, icon.y + (icon.h - side) / 2);
		}
		else
		{
			FillBox(icon, hue, 55);
			FrameBox(icon, hue, 150);
			char mono[3];
			Monogram(name, mono);
			TxtCentre(icon, mono, TXT);
			TxtCentre(IRect(icon.x + 1, icon.y, icon.w, icon.h), mono, TXT);
		}
		if (nameShown)
		{
			// the lines are centred under the picture, each in the room NameRoom gives, the block ending 2 pixels above the tile's edge
			const int top = r.B() - 2 - nameLines * ch;
			int inset = 0;
			for (int i = 0; i < nAttach; i++)
				if (ay[i] + ATTACH_PX > top && ax[i] + ATTACH_PX + 2 - r.x > inset)
					inset = ax[i] + ATTACH_PX + 2 - r.x;
			const IRect room(r.x + inset, r.y, r.w - inset, r.h);
			char nl[8][100];
			// the whole name, its tier's word too ("Sound AK-47"), where the tile has the lines for it, so that it reads as in the panel
			char whole[NAME_LEN];
			whole[0] = 0;
			if (!sent)
				md.ShownName(kindId, marks, whole, sizeof(whole));
			const bool all = whole[0] && nameLines <= 6 && WrapName(whole, NameRoom(room), nameLines + 1, nl) <= nameLines;
			const int n = WrapName(all ? whole : name, NameRoom(room), nameLines, nl);
			for (int i = 0; i < n; i++)
			{
				int x = room.x + (room.w - cv.TextW(nl[i])) / 2;
				if (x < room.x + 3)
					x = room.x + 3;
				Txt(x, top + i * ch, nl[i], DET, r.R() - 3);
			}
		}
		int countW = 0;
		if (n > 1)
		{
			char cnt[12];
			snprintf(cnt, sizeof(cnt), "x%d", n);
			const int w = cv.TextW(cnt);
			countW = w;
			FillBox(IRect(r.R() - w - 5, r.y + 2, w + 4, ch + 2), DARK, 230);
			Txt(r.R() - w - 3, r.y + 3, cnt, TXT);
		}
		if (reserved > 0)
		{
			FillBox(r, DARK, 140);
			Txt(r.x + 4, r.y + 4, md.craft.open && cv.TextW("BENCH") < r.w - 34 ? "BENCH" : "HELD", WARN, r.R() - 2);
		}
		else
		{
			DrawMarks(r, marks, countW, layout != PIC_NONE ? side : 0);
		}
		DrawAttach(attach, marks, ax, ay, nAttach);
		if (tier)
		{
			// a rolled item's border is its tier's colour; the selection and the hover stand just outside it, in the gap between the tiles
			FrameTier(r, *tier, 255, 2);
			if (selected)
				FrameBox(IRect(r.x - 2, r.y - 2, r.w + 4, r.h + 4), LIT, 255, 2);
			else if (hot)
				FrameBox(IRect(r.x - 1, r.y - 1, r.w + 2, r.h + 2), LIT, 200);
		}
		else if (selected)
			FrameBox(r, LIT, 255, 2);
		else if (hot)
			FrameBox(r, LIT, 200);
		else
			FrameBox(r, RAIL, 150);
	}

	// ---- the windows
	// The left of the buttons in a window's title bar: its "^" where it has one, else its X. which: WINS
	int ChromeX(int which, const IRect& xBtn) const { return L.roll[which].w > 0 ? L.roll[which].x : xBtn.x; }

	void DrawTitle(const IRect& win, const IRect& xBtn, const char* title, const char* right, int which)
	{
		const InvMetrics& m = L.m;
		TxtBold(win.x + m.pad, win.y + 10, title, LIT);
		if (right && right[0])
			TxtRight(ChromeX(which, xBtn) - 12, win.y + 11, right, DET);
		if (!ui.win.rolled[which])
			cv.Fill(win.x + m.pad, win.y + m.titleH - 4, win.w - m.pad * 2, 1, RAIL.r, RAIL.g, RAIL.b, 200);
		FillBox(xBtn, RAIL, 40);
		FrameBox(xBtn, LIT, 220);
		TxtCentre(xBtn, "X", TXT);
		// the "^" that rolls the window up to this bar, a "V" while it is rolled up
		const IRect& r = L.roll[which];
		if (r.w > 0)
		{
			const bool hot = r.Has(ui.mx, ui.my) && ui.popup == POP_NONE;
			FillBox(r, RAIL, hot ? 110 : 40);
			FrameBox(r, LIT, 220);
			Arrow(r, !ui.win.rolled[which], TXT); // up rolls it up, down rolls it down
		}
	}

	// The panel of the selected item on an adventure (MSInv), for an item that is rolled or equipped: its name in its tier's colour, what is in hand and
	// whether it is wielded or worn, the tier and the rating, the stats, the perks with what each does, and then its own description in what room is left
	// above the buttons. Every line stops at the buttons.
	// The panel's line of what is mounted on a gun at y, above bottom: "ATTACHMENTS: Silencer, Scope", on two lines where one is too narrow for it and
	// the panel has the room, else the names alone ("Silencer, Scope"), as many lines of them as fit. Returns the row under it.
	int DrawAttachLine(int attach, int ix, int y, int roomW, int right, int bottom)
	{
		char names[64], text[96];
		if (!AttachText(attach, names, sizeof(names)))
			return y;
		snprintf(text, sizeof(text), "ATTACHMENTS: %s", names);
		const int ch = cv.CharH();
		char lines[2][100];
		int nl = Wrap(text, roomW, lines, 2);
		if (nl > 1 && y + nl * ch > bottom)
			nl = Wrap(names, roomW, lines, 2);
		for (int i = 0; i < nl && y + ch <= bottom; i++, y += ch)
			Txt(ix, y, lines[i], OKC, right);
		return y + 4;
	}

	void DrawRolledInfo(const Cell& sel, const Kind* k, int ix, int iy)
	{
		const InvMetrics& m = L.m;
		const int ch = m.ch;
		const int right = L.info.R() - 8;
		const int bottom = L.act[0].y - 4;
		const int roomW = L.info.w - m.pad * 2;
		const MsTier* tier = md.TierOf(sel.kind);
		const MsDetail* d = md.Detail(sel.kind);
		int y = iy + ch + 6;
		auto fits = [&](int h) { return y + h <= bottom; };

		char shown[NAME_LEN];
		md.ShownName(sel.kind, sel.marks, shown, sizeof(shown));
		if (fits(ch))
		{
			if (tier)
			{
				TxtTier(ix, y, shown, *tier, right);
				TxtTier(ix + 1, y, shown, *tier, right + 1);
			}
			else
				TxtBold(ix, y, shown, TXT, right);
		}
		y += ch + 4;

		char line[96];
		snprintf(line, sizeof(line), "IN HAND: %d", sel.n);
		if (fits(ch))
		{
			Txt(ix, y, line, DET, right);
			if (sel.marks)
				Txt(ix + cv.TextW(line) + 12, y, (sel.marks & MARK_INSTALLED) ? "INSTALLED" : (sel.marks & MARK_WORN) ? "WORN" : "WIELDED", OKC, right);
		}
		y += ch + 4;
		(void)k;
		y = DrawAttachLine(md.CellAttach(sel), ix, y, roomW, right, bottom);

		if (tier && fits(ch))
		{
			char word[MS_TIER_LEN];
			int i = 0;
			for (; tier->name[i] && i < MS_TIER_LEN - 1; i++)
				word[i] = (char)toupper((unsigned char)tier->name[i]);
			word[i] = 0;
			Txt(ix, y, "QUALITY:", DET, right);
			const int wx = ix + cv.TextW("QUALITY:") + 6;
			TxtTier(wx, y, word, *tier, right);
			TxtTier(wx + 1, y, word, *tier, right + 1);
			if (d)
			{
				snprintf(line, sizeof(line), "RATING %d", d->rating);
				Txt(wx + cv.TextW(word) + 14, y, line, DET, right);
			}
			y += ch + 4;
		}
		if (d)
		{
			for (int s = 0; s < d->nstats && fits(ch); s++, y += ch)
				Txt(ix, y, d->stats[s], OKC, right);
			y += 4;
			for (int p = 0; p < d->nperks && p < MS_PERKS && fits(ch); p++)
			{
				TxtBold(ix, y, d->perkName[p], LIT, right);
				y += ch;
				char lines[2][100];
				const int nl = Wrap(d->perkText[p], roomW, lines, 2);
				for (int i = 0; i < nl && fits(ch); i++, y += ch)
					Txt(ix, y, lines[i], DET, right + 2);
				y += 3;
			}
		}
		const char* desc = (k && k->haveDesc) ? k->desc : "...";
		char lines[6][100];
		const int room = (bottom - y) / ch;
		const int nl = Wrap(desc, roomW, lines, room < 0 ? 0 : (room > 6 ? 6 : room));
		for (int i = 0; i < nl; i++, y += ch)
			Txt(ix, y, lines[i], TXT, L.info.R() - 6);
	}

	// The load in the inventory's title (H9Inv CARRY): which words, whether the bar comes after them, and how wide it all is (0: nothing)
	struct CarryFit
	{
		char text[48];
		int split;   // the characters of text drawn in DET ("Carry "), the rest in the load's colour
		bool bar;
		int w;
	};
	int CarryBarW() const { return L.m.ch * 2 > 24 ? L.m.ch * 2 : 24; }
	// room: the pixels after the count; tellW: the shortest words of the money ("CREDITS c 1,250"), walW: the sum alone. The longest of the forms that leaves the
	// money's words their room, else the sum's, else the longest that fits at all.
	CarryFit FitCarry(int room, int tellW, int walW)
	{
		CarryFit f;
		memset(&f, 0, sizeof(f));
		if (!md.carry.shown)
			return f;
		char have[16], can[16];
		CarryKg(have, sizeof(have), md.carry.load);
		CarryKg(can, sizeof(can), md.carry.cap);
		char longT[48], shortT[48];
		snprintf(longT, sizeof(longT), "Carry %s / %s kg", have, can);
		snprintf(shortT, sizeof(shortT), "%s/%s kg", have, can);
		const int barW = CarryBarW() + 6;
		struct Form
		{
			const char* t;
			int split;
			bool bar;
		};
		const Form forms[4] = {{longT, 6, true}, {shortT, 0, true}, {longT, 6, false}, {shortT, 0, false}};
		const int leave[3] = {tellW + 16, walW + 16, 0};
		for (int l = 0; l < 3; l++)
			for (int i = 0; i < 4; i++)
			{
				if (i == 2)
					continue; // the long words without the bar: the short ones with it say as much
				const int w = cv.TextW(forms[i].t) + (forms[i].bar ? barW : 0);
				if (w + leave[l] <= room)
				{
					strncpy(f.text, forms[i].t, sizeof(f.text) - 1);
					f.split = forms[i].split;
					f.bar = forms[i].bar;
					f.w = w;
					return f;
				}
			}
		return f;
	}
	void DrawCarry(const CarryFit& f, int x, int y)
	{
		if (f.w <= 0)
			return;
		const int level = CarryLevel(md.carry);
		const Col& c = level == 2 ? BAD : (level ? WARN : OKC);
		char head[16];
		const int split = f.split < (int)sizeof(head) ? f.split : (int)sizeof(head) - 1;
		memcpy(head, f.text, split);
		head[split] = 0;
		if (split)
			Txt(x, y, head, DET);
		const int nx = x + (split ? cv.TextW(head) : 0);
		Txt(nx, y, f.text + split, c);
		if (!f.bar)
			return;
		const InvMetrics& m = L.m;
		const int bw = CarryBarW();
		const int bh = m.ch / 3 > 4 ? m.ch / 3 : 4;
		IRect bar = {nx + cv.TextW(f.text + split) + 6, y + (m.ch - bh) / 2, bw, bh};
		FillBox(bar, DARK, 200);
		const int cap = md.carry.cap > 0 ? md.carry.cap : 1;
		const int fill = md.carry.load >= cap ? bw : (int)((long long)bw * md.carry.load / cap);
		IRect done = {bar.x, bar.y, fill, bh};
		FillBox(done, c, 230);
		// the slow point, a notch on the bar
		if (md.carry.slow > 0 && md.carry.slow < 100)
			cv.Fill(bar.x + bw * md.carry.slow / 100, bar.y - 1, 1, bh + 2, TXT.r, TXT.g, TXT.b, 160);
		FrameBox(bar, RAIL, 220);
	}

	void DrawInventory()
	{
		const InvMetrics& m = L.m;
		PanelBox(L.win);

		const int used = md.Used();
		const bool full = !md.unlimited && used >= md.slots && md.slots > 0;
		// the use of the cells, beside the title
		char count[32];
		if (full)
			snprintf(count, sizeof(count), "FULL  %d / %d", used, md.slots);
		else if (md.unlimited)
			snprintf(count, sizeof(count), "%d", used);
		else
			snprintf(count, sizeof(count), "%d / %d", used, md.slots);
		// who he is and what he has, as much as fits to the right of that. The wallet is CREDITS where the money is credits (arp_h9_credits 1), as the HUD says
		// it, and WALLET with the dollar sign as stock Apollo RP has it.
		const char* money = md.credits ? "CREDITS" : "WALLET";
		char r0[160], r1[160], r2[96], r3[64], wal[32], bank[32];
		FormatMoney(wal, sizeof(wal), md.wallet, md.credits);
		FormatMoney(bank, sizeof(bank), md.bank, md.credits);
		snprintf(r0, sizeof(r0), "%s  |  %s  |  %s %s  BANK %s", md.name, md.job, money, wal, bank);
		snprintf(r1, sizeof(r1), "%s  |  %s %s  BANK %s", md.name, money, wal, bank);
		snprintf(r2, sizeof(r2), "%s %s  BANK %s", money, wal, bank);
		snprintf(r3, sizeof(r3), "%s %s", money, wal);
		const char* ropts[4] = {md.job[0] ? r0 : r1, r1, r2, r3};
		// on an adventure (MSInv): the character's class, level and power in the job's place, and the money as the header words it (credits, as msscript's
		// server says) without the bank, which an adventure has not
		// the job (the faction rank and its title, "Officer, Iron Wolves"; the job's name) stays beside the name, as it is in a roleplay window
		char mj[220], m0[160], m1[120], m2[64], m3[48], purse[48];
		const char* mopts[5] = {};
		if (md.ms.head)
		{
			char amount[32];
			FormatMoney(amount, sizeof(amount), md.wallet, md.credits);
			snprintf(purse, sizeof(purse), "%s %s", money, amount);
			const char* digits = purse;
			char head[96];
			if (md.ms.className[0])
				snprintf(head, sizeof(head), "%s, level %d, power %d", md.ms.className, md.ms.level, md.ms.power);
			else
				snprintf(head, sizeof(head), "Level %d, power %d", md.ms.level, md.ms.power);
			snprintf(mj, sizeof(mj), "%s  |  %s  |  %s  |  %s", md.name, md.job, head, digits);
			snprintf(m0, sizeof(m0), "%s  |  %s  |  %s", md.name, head, digits);
			snprintf(m1, sizeof(m1), "%s  |  %s", head, digits);
			snprintf(m2, sizeof(m2), "%s", head);
			snprintf(m3, sizeof(m3), "%s", digits);
			mopts[0] = md.job[0] ? mj : m0;
			mopts[1] = m0;
			mopts[2] = m1;
			mopts[3] = m2;
			mopts[4] = m3;
		}
		const bool bags = L.bag[0].w > 0;
		const char* title = bags ? "" : "INVENTORY";
		const int countX = bags ? L.bag[1].R() + 14 : L.win.x + m.pad + cv.TextW(title) + 14;
		const int titleEnd = countX + cv.TextW(count) + 16;
		// the load (H9Inv CARRY) after the count: "Carry 20.5 / 55 kg" and its bar, "20.5/55 kg" and the bar where that is too long, the words alone, or nothing;
		// it goes before the name and the job, and leaves the wallet its room where it can
		const int room = ChromeX(0, L.xBtn) - 12 - titleEnd;
		const char* const* topts = md.ms.head ? mopts : ropts;
		const int tn = md.ms.head ? 5 : 4;
		CarryFit cf = FitCarry(room, cv.TextW(topts[tn - 1]), cv.TextW(wal));
		// a window narrow beside a bench on a small screen: the sum alone, or nothing, rather than words over the title
		const int roomR = room - (cf.w > 0 ? cf.w + 16 : 0);
		const char* tell = FitText(topts, tn, roomR);
		if (cv.TextW(tell) > roomR)
			tell = cv.TextW(wal) <= roomR ? wal : "";
		DrawTitle(L.win, L.xBtn, title, tell, 0);
		for (int b = 0; bags && b < 2; b++)
		{
			const bool on = b == md.ms.bag;
			FillBox(L.bag[b], RAIL, on ? 110 : 30);
			FrameBox(L.bag[b], on ? LIT : RAIL, on ? 255 : 150);
			TxtCentre(L.bag[b], md.ms.bagName[b], on ? LIT : DET);
		}
		Txt(countX, L.win.y + 11, count, full ? WARN : DET);
		DrawCarry(cf, titleEnd, L.win.y + 11);
		if (ui.win.rolled[0])
			return; // rolled up: the title bar alone

		// the cells
		const bool dragging = ui.dragging && ui.dragCell >= 0;
		for (int i = L.firstRow * L.cols; i < md.slots && i < (L.firstRow + L.visRows) * L.cols; i++)
		{
			const IRect r = L.CellRect(i);
			const Cell& c = md.cells[i];
			const bool lifted = dragging && ui.dragCell == i;
			DrawTile(r, lifted ? 0 : c.kind, c.n, c.reserved, i == ui.selected, i == ui.hover && !lifted, true, nullptr, c.marks, c.attach);
			if (lifted)
				FrameBox(r, LIT, 120);
		}
		if (L.totalRows > L.visRows)
		{
			PushButton(L.scrollUp, "^", L.firstRow > 0, false);
			PushButton(L.scrollDn, "v", L.firstRow + L.visRows < L.totalRows, false);
		}
		DrawBody();

		// the selected item
		if (!L.Compact())
		{
			PanelBox(L.info);
			const Cell* sel = (ui.selected >= 0 && ui.selected < MAX_CELLS && md.cells[ui.selected].kind != 0) ? &md.cells[ui.selected] : nullptr;
			const int ix = L.info.x + m.pad, iy = L.info.y + 8;
			Txt(ix, iy, "SELECTED", LIT);
			const Kind* sk = sel ? md.FindKind(sel->kind) : nullptr;
			if (sel && (sel->marks || (sk && (sk->tier > 0 || sk->haveDetail))))
			{
				DrawRolledInfo(*sel, sk, ix, iy);
			}
			else if (sel)
			{
				const Kind* k = md.FindKind(sel->kind);
				TxtBold(ix, iy + m.ch + 6, md.KindName(sel->kind), TXT, L.info.R() - 8);
				char line[64];
				snprintf(line, sizeof(line), "IN HAND: %d", sel->n);
				Txt(ix, iy + 2 * m.ch + 10, line, DET);
				int descY = iy + 4 * m.ch + 14;
				if (sel->reserved > 0)
				{
					Txt(ix, iy + 3 * m.ch + 12, "HELD BY AN EXCHANGE", WARN, L.info.R() - 8);
					const int under = DrawAttachLine(md.CellAttach(*sel), ix, iy + 4 * m.ch + 12, L.info.w - m.pad * 2, L.info.R() - 8, L.act[0].y - 4);
					descY = under > iy + 4 * m.ch + 12 ? under : descY;
				}
				else
				{
					const int under = DrawAttachLine(md.CellAttach(*sel), ix, iy + 3 * m.ch + 12, L.info.w - m.pad * 2, L.info.R() - 8, L.act[0].y - 4);
					descY = under > descY ? under : descY;
				}
				const char* desc = (k && k->haveDesc) ? k->desc : "...";
				char lines[5][100];
				int room = 5; // a gun's line of attachments takes the room of the description's last lines
				if (md.CellAttach(*sel))
				{
					room = (L.act[0].y - 4 - descY) / m.ch;
					room = room < 0 ? 0 : (room > 5 ? 5 : room);
				}
				const int nl = Wrap(desc, L.info.w - m.pad * 2, lines, room);
				for (int i = 0; i < nl; i++)
					Txt(ix, descY + i * m.ch, lines[i], TXT, L.info.R() - 6);
			}
			else
			{
				char lines[5][100];
				const int nl = Wrap("CLICK AN ITEM TO SELECT IT. DRAG A TILE TO ANOTHER CELL TO MOVE OR COMBINE IT, OR OUT OF THE WINDOW TO DROP IT.", L.info.w - m.pad * 2, lines, 5);
				for (int i = 0; i < nl; i++)
					Txt(ix, iy + (2 + i) * m.ch + 8, lines[i], DET, L.info.R() - 6);
			}
			const char* labels[ACT_BUTTONS] = {"USE", "DROP ONE", "DROP ALL", "SPLIT ...", "SHOW TO ..."};
			const char* shorter[ACT_BUTTONS] = {"USE", "DROP 1", "DROP ALL", "SPLIT", "SHOW TO"};
			for (int i = 0; i < ACT_BUTTONS; i++)
			{
				bool on = sel != nullptr && sel->reserved < sel->n;
				if (i == 3)
					on = on && sel->n >= 2;
				const char* word = cv.TextW(labels[i]) + 10 <= L.act[i].w ? labels[i] : shorter[i];
				PushButton(L.act[i], word, on, on && L.act[i].Has(ui.mx, ui.my) && ui.popup == POP_NONE);
			}
		}
		else if (ui.selected >= 0 && md.cells[ui.selected].kind != 0 && !(now < md.noteUntil && md.note[0]))
		{
			const Cell& c = md.cells[ui.selected];
			char sel[96];
			snprintf(sel, sizeof(sel), "%s x%d", md.KindName(c.kind), c.n);
			Txt(L.status.x, L.status.y + L.status.h - m.ch - 2, sel, TXT);
		}

		// the status row, the hint and the tidy button
		if (now < md.noteUntil && md.note[0])
			Txt(L.status.x, L.status.y + 2, md.note, md.noteLevel ? WARN : TXT, L.status.R());
		PushButton(L.tidy, "TIDY", true, L.tidy.Has(ui.mx, ui.my) && ui.popup == POP_NONE);
		const char* hints[4] = {"LEFT-CLICK SELECTS   RIGHT-CLICK GIVES ORDERS   DOUBLE-CLICK USES   SHIFT-DRAG SPLITS   ESC CLOSES",
			"CLICK SELECTS   RIGHT-CLICK MENU   DOUBLE-CLICK USES   SHIFT-DRAG SPLITS   ESC CLOSES", "RIGHT-CLICK MENU   DOUBLE-CLICK USES   ESC CLOSES",
			"RIGHT-CLICK MENU   ESC CLOSES"};
		const char* thints[3] = {"DRAG A TILE INTO YOUR OFFER   RIGHT-CLICK FOR MORE   ESC WITHDRAWS", "DRAG TILES INTO YOUR OFFER   ESC WITHDRAWS", "ESC WITHDRAWS"};
		const char* shints[3] = {md.search.body ? "DRAG THE BODY'S TILES HERE TO TAKE THEM   ESC ENDS THE SEARCH" : "DRAG HIS TILES HERE TO TAKE THEM   ESC ENDS THE SEARCH",
			md.search.body ? "DRAG TILES HERE   ESC ENDS THE SEARCH" : "DRAG HIS TILES HERE   ESC ENDS THE SEARCH", "ESC ENDS THE SEARCH"};
		const char* sthints[3] = {"DRAG TILES ACROSS TO PUT THEM IN   SHIFT-DRAG PUTS ONE   ESC CLOSES", "DRAG TILES ACROSS TO PUT THEM IN   ESC CLOSES", "ESC CLOSES"};
		const char* chints[3] = {"DRAG TILES ONTO THE BENCH   SHIFT-DRAG PUTS ONE   DOUBLE-CLICK PUTS THE STACK   ESC CLOSES", "DRAG TILES ONTO THE BENCH   ESC CLOSES", "ESC CLOSES"};
		const char* hint = L.craft ? FitText(chints, 3, L.win.w - 2 * m.pad) : L.search ? FitText(md.search.store ? sthints : shints, 3, L.win.w - 2 * m.pad) : (L.trade ? FitText(thints, 3, L.win.w - 2 * m.pad) : FitText(hints, 4, L.win.w - 2 * m.pad));
		Txt(L.hint.x, L.hint.y + 1, hint, DET, L.win.R() - m.pad);
	}

	// ---- the body's column (MSInv IMPLANTS)
	// The outline's parts, in fractions of a figure a third as wide as it is high: x0, y0, x1, y1 in thousandths
	struct Part
	{
		short x0, y0, x1, y1;
	};
	static IRect PartRect(const IRect& f, const Part& p)
	{
		const int x0 = f.x + f.w * p.x0 / 1000, x1 = f.x + f.w * p.x1 / 1000;
		const int y0 = f.y + f.h * p.y0 / 1000, y1 = f.y + f.h * p.y1 / 1000;
		return IRect(x0, y0, x1 - x0 < 2 ? 2 : x1 - x0, y1 - y0 < 2 ? 2 : y1 - y0);
	}
	// The figure in the column's left part, centred, as high as it has room for
	static IRect FigureBox(const IRect& area)
	{
		int h = area.h, w = h / 3;
		if (w > area.w)
		{
			w = area.w;
			h = w * 3;
		}
		return IRect(area.x + (area.w - w) / 2, area.y + (area.h - h) / 2, w, h);
	}
	// The parts that light up for a slot (os the head, optics the eyes, arms, legs, nervous the spine, circulatory the heart, skeleton the hips)
	static int SlotParts(int slot, Part out[2])
	{
		static const Part head = {320, 0, 680, 130}, eyes = {370, 50, 630, 80}, armL = {60, 170, 220, 520}, armR = {780, 170, 940, 520},
						  legL = {280, 560, 470, 1000}, legR = {530, 560, 720, 1000}, spine = {480, 130, 520, 520}, heart = {530, 220, 650, 300},
						  hips = {270, 500, 730, 560};
		switch (slot)
		{
		case 0: out[0] = head; return 1;
		case 1: out[0] = eyes; return 1;
		case 2: out[0] = armL; out[1] = armR; return 2;
		case 3: out[0] = legL; out[1] = legR; return 2;
		case 4: out[0] = spine; return 1;
		case 5: out[0] = heart; return 1;
		case 6: out[0] = hips; return 1;
		default: return 0;
		}
	}

	void DrawFigure()
	{
		static const Part shape[] = {{320, 0, 680, 130}, {460, 130, 540, 160}, {250, 160, 750, 500}, {60, 170, 220, 520}, {780, 170, 940, 520},
									 {270, 500, 730, 560}, {280, 560, 470, 1000}, {530, 560, 720, 1000}};
		const IRect f = FigureBox(L.bodyFig);
		if (f.w < 6)
			return;
		for (const Part& p : shape)
		{
			const IRect r = PartRect(f, p);
			FillBox(r, RAIL, 45);
			FrameBox(r, RAIL, 130);
		}
		// the installed slots in their tier's colour (or green), the one under the cursor lit; the small parts (eyes, spine, heart) last, over the others
		static const int order[IMP_SLOTS] = {0, 2, 3, 6, 4, 5, 1};
		for (int k : order)
		{
			const bool filled = md.SlotFilled(k);
			const bool hot = k == ui.hoverSlot;
			if (!filled && !hot)
				continue;
			Part parts[2];
			const int n = SlotParts(k, parts);
			const MsTier* tier = filled ? md.TierOf(md.SlotKind(k)) : nullptr;
			for (int i = 0; i < n; i++)
			{
				const IRect r = PartRect(f, parts[i]);
				if (filled && tier)
					FillTier(r, *tier, 170);
				else if (filled)
					FillBox(r, OKC, 170);
				if (hot)
					FrameBox(r, LIT, 255);
			}
		}
	}

	void DrawBody()
	{
		if (!L.bodyOn || L.body.w <= 0)
			return;
		const MsImplants& imp = md.ms.imp;
		const int ch = cv.CharH();
		PanelBox(L.body);
		Txt(L.body.x + 8, L.body.y + 5, "IMPLANTS", LIT, L.body.R() - 6);
		DrawFigure();

		const bool liftedSlot = ui.dragging && ui.dragSlot >= 0;
		for (int k = 0; k < IMP_SLOTS; k++)
		{
			const IRect& row = L.bodySlot[k];
			if (row.w <= 0 || row.h <= 0)
				continue;
			const bool lifted = liftedSlot && ui.dragSlot == k;
			const int kind = lifted ? 0 : md.SlotKind(k);
			const bool hot = k == ui.hoverSlot && ui.popup == POP_NONE;
			if (hot)
				FillBox(row, LIT, 30);
			int side = row.h - 2;
			if (side > 40)
				side = 40;
			int tx = row.x + 2;
			if (side >= 16)
			{
				const IRect pic(row.x, row.y + (row.h - side) / 2, side, side);
				const int cell = imp.cell[k];
				DrawTile(pic, kind, 1, 0, kind && cell >= 0 && cell == ui.selected, hot && kind, false);
				tx = pic.R() + 6;
			}
			const int right = row.R() - 2;
			const char* full[2] = {ImplantSlotName(k), ImplantSlotShort(k)};
			const char* slotWord = FitText(full, 2, right - tx);
			char name[NAME_LEN];
			name[0] = 0;
			if (kind)
				md.TileName(kind, MARK_INSTALLED, name, sizeof(name));
			const MsTier* tier = kind ? md.TierOf(kind) : nullptr;
			if (row.h >= 2 * ch + 2)
			{
				const int y = row.y + (row.h - 2 * ch) / 2;
				Txt(tx, y, slotWord, DET, right);
				if (kind && tier)
					TxtTier(tx, y + ch, name, *tier, right);
				else if (kind)
					Txt(tx, y + ch, name, TXT, right);
				else
					Txt(tx, y + ch, "EMPTY", RAIL, right);
			}
			else
			{
				const int y = row.y + (row.h - ch) / 2;
				if (kind && tier)
					TxtTier(tx, y, name, *tier, right);
				else if (kind)
					Txt(tx, y, name, TXT, right);
				else
					Txt(tx, y, slotWord, RAIL, right);
			}
			if (lifted)
				FrameBox(row, LIT, 120);
		}

		// the capacity, and what the column can do now
		char cap[48], capShort[24];
		snprintf(cap, sizeof(cap), "CAPACITY %d / %d", imp.used, imp.capacity);
		snprintf(capShort, sizeof(capShort), "%d / %d", imp.used, imp.capacity);
		const char* caps[2] = {cap, capShort};
		Txt(L.bodyCap.x, L.bodyCap.y + 2, FitText(caps, 2, L.bodyCap.w), imp.used > imp.capacity ? WARN : TXT, L.bodyCap.R());
		if (imp.doctor)
		{
			const char* lines[3] = {"DRAG AN IMPLANT HERE", "DRAG ONE HERE", "INSTALL HERE"};
			Txt(L.bodyNote.x, L.bodyNote.y + 2, FitText(lines, 3, L.bodyNote.w), OKC, L.bodyNote.R());
		}
		else
		{
			const char* lines[3] = {"A DOCTOR INSTALLS IMPLANTS", "A DOCTOR INSTALLS THEM", "SEE A DOCTOR"};
			Txt(L.bodyNote.x, L.bodyNote.y + 2, FitText(lines, 3, L.bodyNote.w), DET, L.bodyNote.R());
		}
	}

	// The search window: the cells of the handcuffed player as he sees them, beside the inventory; a tile is taken by a drag onto the inventory,
	// a double click, a right click or the buttons under his grid.
	void DrawSearch()
	{
		const InvMetrics& m = L.m;
		const Search& s = md.search;
		PanelBox(L.swin);

		// the use of his cells beside the title, and his name to the right of that as far as it fits
		const int used = md.SearchUsed();
		char count[40];
		if (s.over)
			snprintf(count, sizeof(count), "OVER CAPACITY  %d", used);
		else if (used == 1)
			snprintf(count, sizeof(count), "1 ITEM");
		else
			snprintf(count, sizeof(count), "%d ITEMS", used);
		const char* ropts[2] = {s.name, ""};
		const char* title = s.store ? "STORAGE" : "SEARCHING";
		const int titleEnd = L.swin.x + m.pad + cv.TextW(title) + 14 + cv.TextW(count) + 16;
		DrawTitle(L.swin, L.sx, title, FitText(ropts, 2, ChromeX(2, L.sx) - 12 - titleEnd), 2);
		Txt(L.swin.x + m.pad + cv.TextW(title) + 14, L.swin.y + 11, count, s.over ? WARN : DET);
		if (ui.win.rolled[2])
			return; // rolled up: the title bar alone

		// his cells
		const bool dragging = ui.dragging && ui.sDragCell >= 0;
		for (int i = L.sfirstRow * L.scols; i < s.cells && i < (L.sfirstRow + L.svisRows) * L.scols; i++)
		{
			const IRect r = L.SCellRect(i);
			const Cell& c = s.theirs[i];
			const bool lifted = dragging && ui.sDragCell == i;
			DrawTile(r, lifted ? 0 : c.kind, c.n, 0, i == ui.sSelected, i == ui.sHover && !lifted, true, nullptr, 0, c.attach);
			if (lifted)
				FrameBox(r, LIT, 120);
		}
		if (used == 0 && s.cells > 0)
		{
			const char* none = s.store ? "EMPTY" : s.body ? "NO ITEMS HERE" : "NOTHING ON HIM";
			const int w = cv.TextW(none) + 28, h = m.ch + 12;
			const IRect cap(L.sgrid.x + (L.sgrid.w - w) / 2, L.sgrid.y + (L.sgrid.h - h) / 2, w, h);
			FillBox(cap, DARK, 235);
			FrameBox(cap, RAIL, 200);
			TxtCentre(cap, none, DET);
		}
		if (L.stotalRows > L.svisRows)
		{
			PushButton(L.sscrollUp, "^", L.sfirstRow > 0, false);
			PushButton(L.sscrollDn, "v", L.sfirstRow + L.svisRows < L.stotalRows, false);
		}

		// TAKE ONE acts on the tile that is selected, TAKE ALL on all of them (on a server without that, on the selected one)
		const Cell* sel = (ui.sSelected >= 0 && ui.sSelected < MAX_CELLS && s.theirs[ui.sSelected].kind != 0) ? &s.theirs[ui.sSelected] : nullptr;
		const bool free = ui.popup == POP_NONE;
		PushButton(L.stakeOne, "TAKE ONE", sel != nullptr, sel != nullptr && free && L.stakeOne.Has(ui.mx, ui.my));
		const bool all = s.takeall ? used > 0 || (s.body && s.money > 0) : sel != nullptr;
		PushButton(L.stakeAll, "TAKE ALL", all, all && free && L.stakeAll.Has(ui.mx, ui.my));
		PushButton(L.sclose, "CLOSE", true, free && L.sclose.Has(ui.mx, ui.my));

		// his money: what his wallet holds, and the buttons that take some of it
		if (L.smoneyOn)
		{
			char amount[32], line[64];
			FormatMoney(amount, sizeof(amount), s.money, md.credits);
			snprintf(line, sizeof(line), "%s%s  %s", s.body ? "" : "HIS ", md.credits ? "CREDITS" : "CASH", amount);
			const Col dark = {10, 8, 18};
			FillBox(L.smoney, dark, 210);
			FrameBox(L.smoney, RAIL, 160);
			Txt(L.smoney.x + 6, L.smoney.y + 4, line, s.money > 0 ? TXT : DET, L.smoney.R() - 4);
			const bool have = s.money > 0;
			const char* full[3] = {"TAKE 10", "TAKE 100", "TAKE ALL"};
			const char* brief[3] = {"10", "100", "ALL"};
			for (int i = 0; i < 3; i++)
			{
				const char* opts[2] = {full[i], brief[i]};
				PushButton(L.smoneyBtn[i], FitText(opts, 2, L.smoneyBtn[i].w - 8), have, have && free && L.smoneyBtn[i].Has(ui.mx, ui.my));
			}
		}

		// the status row: the last word of the server, else the selected tile
		if (now < md.noteUntil && md.note[0])
		{
			Txt(L.sstatus.x, L.sstatus.y + 2, md.note, md.noteLevel ? WARN : TXT, L.sstatus.R());
		}
		else if (sel)
		{
			char line[96];
			snprintf(line, sizeof(line), "%s x%d", md.KindName(sel->kind), sel->n);
			Txt(L.sstatus.x, L.sstatus.y + 2, line, TXT, L.sstatus.R());
		}
		const char* hints[3] = {"DRAG A TILE TO YOUR INVENTORY   SHIFT-DRAG TAKES ONE   DOUBLE-CLICK TAKES ALL   ESC ENDS THE SEARCH",
			"DRAG A TILE TO YOUR INVENTORY   DOUBLE-CLICK TAKES ALL   ESC ENDS IT", "DOUBLE-CLICK TAKES ALL   ESC ENDS IT"};
		const char* sthints[3] = {"DRAG TILES ACROSS   SHIFT-DRAG MOVES ONE   DOUBLE-CLICK TAKES ALL   ESC CLOSES", "DRAG TILES ACROSS   DOUBLE-CLICK TAKES ALL   ESC CLOSES", "ESC CLOSES"};
		Txt(L.shint.x, L.shint.y + 1, FitText(s.store ? sthints : hints, 3, L.swin.w - 2 * m.pad), DET, L.swin.R() - m.pad);
	}

	// The crafting bench: its nine tiles, the arrow to what they make, what there is to say of it, the bar of the work, the buttons, and the recipes
	// with what is missing for each. A click on a recipe has the server lay its things on the tiles.
	void DrawCraft()
	{
		const InvMetrics& m = L.m;
		const Craft& c = md.craft;
		PanelBox(L.cwin);
		char lvl[48], lvlShort[16], title[NAME_LEN];
		snprintf(lvl, sizeof(lvl), "CRAFTING %d  (%d%%)", c.level, c.levelPct);
		snprintf(lvlShort, sizeof(lvlShort), "LEVEL %d", c.level);
		const char* ropts[3] = {lvl, lvlShort, ""};
		int k = 0;
		for (; c.name[k] && k < NAME_LEN - 1; k++)
			title[k] = (char)toupper((unsigned char)c.name[k]);
		title[k] = 0;
		DrawTitle(L.cwin, L.cx, title, c.level < 0 ? "" : FitText(ropts, 3, ChromeX(3, L.cx) - 12 - (L.cwin.x + m.pad + cv.TextW(title) + 16)), 3);
		if (ui.win.rolled[3])
			return; // rolled up: the title bar alone
		const bool free = ui.popup == POP_NONE;
		const bool working = c.workTo > c.workFrom && now < c.workTo;

		// the tiles
		const int over = L.CraftAt(ui.mx, ui.my);
		for (int i = 0; i < CRAFT_CELLS; i++)
			DrawTile(L.CraftRect(i), c.grid[i].kind, c.grid[i].n, 0, false, i == over && free && !working, true);
		if (md.CraftUsed() == 0)
		{
			const char* none[2] = {"PUT THINGS HERE", "EMPTY"};
			const char* word = FitText(none, 2, L.cgrid.w - 30);
			const int w = cv.TextW(word) + 24, h = m.ch + 12;
			const IRect cap(L.cgrid.x + (L.cgrid.w - w) / 2, L.cgrid.y + (L.cgrid.h - h) / 2, w, h);
			FillBox(cap, DARK, 235);
			FrameBox(cap, RAIL, 200);
			TxtCentre(cap, word, DET);
		}

		// the arrow: lit while the tiles make something
		{
			const Col& ac = c.match ? (c.why[0] ? WARN : OKC) : RAIL;
			const int cy = L.carrow.y + L.carrow.h / 2, x0 = L.carrow.x + 6, x1 = L.carrow.R() - 8, half = L.carrow.w / 5 + 2;
			cv.Fill(x0, cy - 2, x1 - half - x0, 4, ac.r, ac.g, ac.b, c.match ? 255 : 120);
			for (int i = 0; i < half; i++)
				cv.Fill(x1 - half + i, cy - (half - i), 1, 2 * (half - i), ac.r, ac.g, ac.b, c.match ? 255 : 120);
		}

		// what they make
		DrawTile(L.cout, c.match ? c.outKind : 0, c.outN, 0, false, false, true);
		if (c.match && !c.outKind)
			TxtCentre(L.cout, "EFFECT", TXT);
		FrameBox(L.cout, c.match ? (c.why[0] ? WARN : OKC) : RAIL, c.match ? 255 : 120, 2);
		const int bx = L.cout.R() + 10, right = L.cwin.R() - m.pad;
		if (c.match)
		{
			char lines[3][100];
			const int nl = WrapName(c.what, right - bx, 2, lines);
			int y = L.cout.y + 2;
			for (int i = 0; i < nl; i++, y += m.ch)
				TxtBold(bx, y, lines[i], TXT, right);
			char line[64];
			snprintf(line, sizeof(line), c.times == 1 ? "ENOUGH FOR 1" : "ENOUGH FOR %d", c.times);
			if (y + m.ch <= L.cout.B())
				Txt(bx, y + 2, line, c.times > 0 ? DET : WARN, right);
		}
		int y = L.cinfo.y;
		// what is said of it, gathered first: how much stands on a line depends on how many lines there are
		struct Said
		{
			const char* label;
			char value[48];
			Col c;
		} said[10];
		int nsaid = 0;
		auto row = [&](const char* label, const char* value, const Col& vc) {
			if (nsaid >= 10)
				return;
			said[nsaid].label = label;
			snprintf(said[nsaid].value, sizeof(said[nsaid].value), "%s", value);
			said[nsaid++].c = vc;
		};
		if (c.match)
		{
			char v[48];
			// "SOUND 40% / FINE 60%, CONDITION 85%, HEALTH +20": a row for each part, the grade and the condition of crafted gear by their names
			for (const char* p = c.effect; *p;)
			{
				const char* end = strstr(p, ", ");
				const int len = end ? (int)(end - p) : (int)strlen(p);
				snprintf(v, sizeof(v), "%.*s", len, p);
				if (!strncmp(v, "CONDITION ", 10))
					row("CONDITION", v + 10, OKC);
				else
					row(p == c.effect && !strpbrk(v, "+-") ? "GRADE" : "EFFECT", v, OKC);
				p = end ? end + 2 : p + len;
			}
			snprintf(v, sizeof(v), "%d S", c.secs);
			row("TIME", v, TXT);
			snprintf(v, sizeof(v), "%d%%", c.chance);
			row("SUCCEEDS", v, c.chance >= 100 ? OKC : (c.chance < 50 ? BAD : TXT));
			if (c.needLevel > 0)
			{
				snprintf(v, sizeof(v), "LEVEL %d", c.needLevel);
				row("NEEDS", v, c.level >= c.needLevel ? TXT : BAD);
			}
			if (c.price > 0)
			{
				FormatMoney(v, sizeof(v), c.price, md.credits);
				row("COSTS", v, md.wallet >= c.price ? TXT : BAD);
			}
			// a label and its value never meet: a value too long to stand beside its label stands alone, and one too long for the line goes on in the next
			const int wide = right - L.cinfo.x, step = m.ch + 2, room = (L.cinfo.h + 2) / step;
			auto beside = [&](const Said& s) { return cv.TextW(s.label) + 12 + cv.TextW(s.value) <= wide; };
			int lines = 0;
			for (int i = 0; i < nsaid; i++)
				lines += !beside(said[i]) && cv.TextW(said[i].value) > wide ? 2 : 1;
			for (int i = 0; i < nsaid && y + m.ch <= L.cinfo.B(); i++, y += step)
			{
				const Said& s = said[i];
				// too many lines: two of them on one, as "TIME 25 S      SUCCEEDS 90%"
				if (lines > room && i + 1 < nsaid && beside(s) && beside(said[i + 1]))
				{
					const Said& t = said[i + 1];
					const int a = cv.TextW(s.label) + 6, b = cv.TextW(t.value), tl = cv.TextW(t.label);
					if (a + cv.TextW(s.value) + 12 + b <= wide)
					{
						Txt(L.cinfo.x, y, s.label, DET, right);
						Txt(L.cinfo.x + a, y, s.value, s.c, right);
						if (a + cv.TextW(s.value) + 12 + tl + 6 + b <= wide)
							Txt(right - b - 6 - tl, y, t.label, DET, right);
						TxtRight(right, y, t.value, t.c);
						lines--;
						i++;
						continue;
					}
				}
				if (beside(s))
				{
					Txt(L.cinfo.x, y, s.label, DET, right);
					TxtRight(right, y, s.value, s.c);
					continue;
				}
				char parts[2][100];
				const int n = Wrap(s.value, wide, parts, 2);
				for (int k = 0; k < n && y + m.ch <= L.cinfo.B(); k++)
				{
					if (k)
						y += step;
					Txt(L.cinfo.x, y, parts[k], s.c, right);
				}
			}
		}
		else
		{
			char lines[4][100];
			const int nl = Wrap(md.CraftUsed() ? "THESE THINGS MAKE NOTHING TOGETHER." : "PICK A RECIPE BELOW, OR TRY THINGS OUT ON THE TILES.", right - L.cinfo.x, lines, 4);
			for (int i = 0; i < nl && y + m.ch <= L.cinfo.B(); i++, y += m.ch)
				Txt(L.cinfo.x, y, lines[i], DET, right);
		}

		// the bar of the work
		const Col dark = {10, 8, 18};
		FillBox(L.cbar, dark, 210);
		if (working)
		{
			float part = (now - c.workFrom) / (c.workTo - c.workFrom);
			part = part < 0.0f ? 0.0f : part > 1.0f ? 1.0f : part;
			FillBox(IRect(L.cbar.x, L.cbar.y, (int)(L.cbar.w * part), L.cbar.h), OKC, 110);
			char line[96];
			if (c.workLeft > 1)
				snprintf(line, sizeof(line), "MAKING %s   %d LEFT   %d S", c.what, c.workLeft, (int)(c.workTo - now) + 1);
			else
				snprintf(line, sizeof(line), "MAKING %s   %d S", c.what, (int)(c.workTo - now) + 1);
			TxtCentre(L.cbar, line, TXT);
		}
		else if (c.match && c.why[0])
			TxtCentre(L.cbar, c.why, WARN);
		FrameBox(L.cbar, RAIL, 160);

		// the buttons; while the work goes on the first one stops it
		const bool can = c.match && !c.why[0] && c.times > 0 && !working;
		auto button = [&](const IRect& r, const char* const* words, int n, bool on) { PushButton(r, FitText(words, n, r.w - 8), on, on && free && r.Has(ui.mx, ui.my)); };
		const char* one[2] = {"CRAFT ONE", "CRAFT 1"};
		const char* stop[1] = {"STOP"};
		char allw[24];
		snprintf(allw, sizeof(allw), "CRAFT ALL (%d)", c.times);
		const char* all[2] = {c.times > 1 ? allw : "CRAFT ALL", "ALL"};
		const char* clear[1] = {"CLEAR"};
		button(L.cone, working ? stop : one, working ? 1 : 2, can || working);
		button(L.call, all, 2, can && c.times > 1);
		button(L.cclear, clear, 1, md.CraftUsed() > 0 && !working);

		// the recipes: what can be made now first, as the server sorts them
		cv.Fill(L.chead.x, L.chead.y, L.cwin.w - m.pad * 2, 1, RAIL.r, RAIL.g, RAIL.b, 160);
		char head[48];
		int ready = 0;
		for (int i = 0; i < c.nrecipes; i++)
			ready += c.recipes[i].state == CR_READY;
		TxtBold(L.chead.x, L.chead.y + 6, "RECIPES", LIT);
		snprintf(head, sizeof(head), "%d OF %d READY", ready, c.nrecipes);
		TxtRight(right, L.chead.y + 6, head, DET);
		const int on = L.RecipeAt(ui.mx, ui.my, c.nrecipes);
		for (int i = L.cfirstRow; i < c.nrecipes && i < L.cfirstRow + L.cvisRows; i++)
		{
			const CraftRecipe& e = c.recipes[i];
			const IRect r = L.RecipeRect(i);
			if (i == ui.cSelected)
				FillBox(r, LIT, 60);
			else if (i == on && free)
				FillBox(r, LIT, 30);
			const Col& dot = e.state == CR_READY ? OKC : e.state == CR_LEVEL ? BAD : RAIL;
			const int side = m.ch / 2, ry = r.y + (r.h - m.ch) / 2;
			FillBox(IRect(r.x + 4, r.y + (r.h - side) / 2, side, side), dot, 255);
			const int nx = r.x + side + 12;
			const char* words[2] = {e.state == CR_READY ? "READY" : e.need, e.state == CR_LEVEL ? "LEVEL TOO LOW" : "MISSING"};
			const char* need = FitText(words, e.state == CR_READY ? 1 : 2, r.w * 58 / 100);
			Txt(nx, ry, e.name, e.state == CR_READY ? TXT : DET, r.R() - cv.TextW(need) - 14);
			TxtRight(r.R() - 6, ry, need, e.state == CR_READY ? OKC : e.state == CR_LEVEL ? BAD : DET);
		}
		if (c.nrecipes > L.cvisRows)
		{
			PushButton(L.cscrollUp, "^", L.cfirstRow > 0, false);
			PushButton(L.cscrollDn, "v", L.cfirstRow + L.cvisRows < c.nrecipes, false);
		}

		if (now < md.noteUntil && md.note[0])
			Txt(L.cstatus.x, L.cstatus.y + 2, md.note, md.noteLevel ? WARN : TXT, L.cstatus.R());
		const char* hints[3] = {"CLICK A RECIPE TO LAY IT OUT   CLICK A TILE TO TAKE IT BACK", "CLICK A RECIPE TO LAY IT OUT", "CLICK A RECIPE"};
		Txt(L.chint.x, L.chint.y + 1, FitText(hints, 3, L.chint.w), DET, right);
	}

	void DrawTrade()
	{
		const InvMetrics& m = L.m;
		const Trade& t = md.trade;
		PanelBox(L.twin);
		char who[96], with[64];
		snprintf(who, sizeof(who), "%s <-> %s", md.name, t.partner);
		snprintf(with, sizeof(with), "WITH %s", t.partner);
		const char* wopts[3] = {who, with, ""};
		DrawTitle(L.twin, L.tx, "EXCHANGE OF GOODS", FitText(wopts, 3, ChromeX(1, L.tx) - 12 - (L.twin.x + m.pad + cv.TextW("EXCHANGE OF GOODS") + 16)), 1);
		if (ui.win.rolled[1])
			return; // rolled up: the title bar alone

		Txt(L.offerMine.x, L.offerMine.y - m.ch - 4, "YOUR OFFER", DET);
		Txt(L.offerTheirs.x, L.offerTheirs.y - m.ch - 4, "THEIR OFFER", DET);
		TxtCentre(IRect(L.offerMine.R(), L.offerMine.y + L.offerMine.h / 2 - m.ch, L.offerTheirs.x - L.offerMine.R(), m.ch * 2), "< >", LIT);
		for (int side = 0; side < 2; side++)
		{
			for (int i = 0; i < t.cells && i < OFFER_CELLS; i++)
			{
				const Offer& o = side == 0 ? t.mine[i] : t.theirs[i];
				const IRect r = L.OfferRect(side, i);
				const bool hot = side == 0 && i == L.OfferAt(0, ui.mx, ui.my, t.cells);
				DrawTile(r, o.kind, o.n, 0, false, hot, false, o.name);
			}
		}

		// the money
		const char* what = t.credits ? "CREDITS" : "CASH";
		char buf[48], amount[32];
		const Col dark = {10, 8, 18};
		FillBox(L.myMoney, dark, 210);
		FrameBox(L.myMoney, ui.editMoney ? LIT : RAIL, 200);
		if (ui.editMoney)
			snprintf(buf, sizeof(buf), "%s  %s_", what, ui.moneyText);
		else
		{
			FormatMoney(amount, sizeof(amount), t.myMoney, t.credits);
			snprintf(buf, sizeof(buf), "%s  %s", what, amount);
		}
		Txt(L.myMoney.x + 6, L.myMoney.y + 5, buf, TXT, L.myMoney.R() - 4);
		FillBox(L.theirMoney, dark, 210);
		FrameBox(L.theirMoney, RAIL, 120);
		FormatMoney(amount, sizeof(amount), t.theirMoney, t.credits);
		snprintf(buf, sizeof(buf), "%s  %s", what, amount);
		Txt(L.theirMoney.x + 6, L.theirMoney.y + 5, buf, TXT, L.theirMoney.R() - 4);
		const char* qlab[4] = {"+10", "+100", "ALL", "0"};
		for (int i = 0; i < 4; i++)
			PushButton(L.quick[i], qlab[i], true, L.quick[i].Has(ui.mx, ui.my) && ui.popup == POP_NONE);

		// the seals
		char seal[64];
		snprintf(seal, sizeof(seal), "YOU: %s", t.mySealed ? "SEALED" : "NOT SEALED");
		FillBox(L.mySeal, t.mySealed ? OKC : dark, t.mySealed ? 40 : 200);
		FrameBox(L.mySeal, t.mySealed ? OKC : RAIL, 200);
		TxtCentre(L.mySeal, seal, t.mySealed ? OKC : DET);
		snprintf(seal, sizeof(seal), "%s: %s", t.partner, t.theirSealed ? "SEALED" : "NOT SEALED");
		FillBox(L.theirSeal, t.theirSealed ? OKC : dark, t.theirSealed ? 40 : 200);
		FrameBox(L.theirSeal, t.theirSealed ? OKC : RAIL, 200);
		TxtCentre(L.theirSeal, seal, t.theirSealed ? OKC : DET);

		const float wait = t.lockUntil - now;
		const bool canSeal = !t.mySealed && wait <= 0.0f;
		char sealLabel[48];
		if (t.mySealed)
			snprintf(sealLabel, sizeof(sealLabel), "SEALED - CLICK TO UNSEAL");
		else if (wait > 0.0f)
			snprintf(sealLabel, sizeof(sealLabel), "SEAL EXCHANGE (%.1f)", wait);
		else
			snprintf(sealLabel, sizeof(sealLabel), "SEAL EXCHANGE");
		PushButton(L.sealBtn, sealLabel, canSeal || t.mySealed, (canSeal || t.mySealed) && L.sealBtn.Has(ui.mx, ui.my) && ui.popup == POP_NONE);
		PushButton(L.withdrawBtn, "WITHDRAW", true, L.withdrawBtn.Has(ui.mx, ui.my) && ui.popup == POP_NONE);
		const char* notes[3] = {"ANY CHANGE BREAKS BOTH SEALS; THE SEAL WAITS 3 S AFTER A CHANGE", "A CHANGE BREAKS BOTH SEALS (3 S WAIT)", "A CHANGE BREAKS THE SEALS"};
		Txt(L.tstatus.x, L.tstatus.y, FitText(notes, 3, L.twin.w - 2 * m.pad), DET, L.twin.R() - m.pad);
	}

	void DrawPopup()
	{
		if (ui.popup == POP_NONE)
			return;
		const InvMetrics& m = L.m;
		PanelBox(ui.popupRect);
		if (ui.popup == POP_CONTEXT)
		{
			for (int i = 0; i < ui.popupCount; i++)
			{
				const IRect r(ui.popupRect.x + 4, ui.popupRect.y + 6 + i * (m.ch + 8), ui.popupRect.w - 8, m.ch + 8);
				if (i == ui.popupHover)
					FillBox(r, LIT, 90);
				Txt(r.x + 12, r.y + 4, ItemText(ui.popupItems[i]), TXT, r.R() - 4);
			}
		}
		else if (ui.popup == POP_PLAYERS)
		{
			if (ui.nearCount == 0)
				Txt(ui.popupRect.x + 14, ui.popupRect.y + 10, "NO PLAYER NEAR", DET, ui.popupRect.R() - 4);
			for (int i = 0; i < ui.nearCount; i++)
			{
				const IRect r(ui.popupRect.x + 4, ui.popupRect.y + 6 + i * (m.ch + 8), ui.popupRect.w - 8, m.ch + 8);
				if (i == ui.popupHover)
					FillBox(r, LIT, 90);
				Txt(r.x + 12, r.y + 4, ui.near[i].name, TXT, r.R() - 4);
			}
			Txt(ui.popupRect.x + 14, ui.popupRect.B() - m.ch - 6, "SHOW TO:", LIT);
		}
		else if (ui.popup == POP_SPLIT)
		{
			char head[64];
			const int kind = ui.popupTheirs ? md.search.theirs[ui.popupCell].kind : md.cells[ui.popupCell].kind;
			snprintf(head, sizeof(head), "%s %s", ui.popupTheirs ? "TAKE" : "SPLIT", md.KindName(kind));
			TxtBold(ui.popupRect.x + 12, ui.popupRect.y + 10, head, LIT, ui.popupRect.R() - 6);
			PushButton(ui.SplitMinus(), "-", true, false);
			PushButton(ui.SplitPlus(), "+", true, false);
			const Col dark = {10, 8, 18};
			FillBox(ui.SplitField(), dark, 220);
			FrameBox(ui.SplitField(), LIT, 200);
			char v[24];
			snprintf(v, sizeof(v), "%s_", ui.splitText);
			TxtCentre(ui.SplitField(), v, TXT);
			PushButton(ui.SplitOk(), "OK", true, false);
			PushButton(ui.SplitCancel(), "CANCEL", true, false);
		}
	}

	void DrawDrag()
	{
		if (!ui.dragging)
			return;
		const InvMetrics& m = L.m;
		if (ui.dragSlot >= 0 && ui.dragSlot < IMP_SLOTS)
		{
			// an installed implant: the grid takes it out
			const int kind = md.SlotKind(ui.dragSlot);
			if (kind != 0)
				DrawTile(IRect(ui.mx - m.tile / 2, ui.my - m.tile / 2, m.tile, m.tile), kind, 1, 0, true, false, true, nullptr, MARK_INSTALLED);
			if (L.grid.Has(ui.mx, ui.my))
			{
				FrameBox(L.grid, OKC, 255, 2);
				Txt(ui.mx + m.tile / 2 + 8, ui.my - m.ch / 2, "REMOVE", OKC);
			}
			return;
		}
		if (ui.sDragCell >= 0 && ui.sDragCell < MAX_CELLS)
		{
			// a tile of his: my inventory window takes it
			const Cell& c = md.search.theirs[ui.sDragCell];
			if (c.kind != 0)
				DrawTile(IRect(ui.mx - m.tile / 2, ui.my - m.tile / 2, m.tile, m.tile), c.kind, c.n, 0, true, false, true, nullptr, 0, c.attach);
			if (L.win.Has(ui.mx, ui.my))
			{
				FrameBox(L.win, OKC, 255, 2);
				Txt(ui.mx + m.tile / 2 + 8, ui.my - m.ch / 2, ui.shift ? "TAKE ONE" : "TAKE", OKC);
			}
			return;
		}
		if (ui.dragCraft >= 0)
		{
			// a tile of the bench: another tile of it, or back to the cells it is held in
			const Cell& c = md.craft.grid[ui.dragCraft];
			const int to = L.CraftAt(ui.mx, ui.my);
			if (to >= 0 && to != ui.dragCraft)
				FrameBox(L.CraftRect(to), OKC, 255, 2);
			if (c.kind != 0)
				DrawTile(IRect(ui.mx - m.craftTile / 2, ui.my - m.craftTile / 2, m.craftTile, m.craftTile), c.kind, c.n, 0, true, false, true);
			if (to < 0)
				Txt(ui.mx + m.craftTile / 2 + 8, ui.my - m.ch / 2, ui.shift ? "ONE BACK" : "BACK", WARN);
			return;
		}
		// where it would land: a cell, the offer, the world
		if (ui.dragCell >= 0)
		{
			const int target = L.CellAt(ui.mx, ui.my, md.slots);
			if (L.bodyOn && L.body.Has(ui.mx, ui.my))
			{
				// onto the body: installed in install mode, else a word on who installs
				if (md.ms.imp.doctor && md.SlotOfCell(ui.dragCell) < 0)
				{
					FrameBox(L.body, OKC, 255, 2);
					Txt(ui.mx + m.tile / 2 + 8, ui.my - m.ch / 2, "INSTALL", OKC);
				}
				else if (!md.ms.imp.doctor)
					Txt(ui.mx + m.tile / 2 + 8, ui.my - m.ch / 2, "A DOCTOR INSTALLS IMPLANTS", WARN);
			}
			else if (target >= 0 && target != ui.dragCell)
				FrameBox(L.CellRect(target), OKC, 255, 2);
			else if (L.trade && L.offerMine.Has(ui.mx, ui.my))
				FrameBox(L.offerMine, OKC, 255, 2);
			else if (L.search && md.search.store && L.swin.Has(ui.mx, ui.my))
			{
				FrameBox(L.swin, OKC, 255, 2);
				Txt(ui.mx + m.tile / 2 + 8, ui.my - m.ch / 2, ui.shift ? "PUT ONE" : "PUT IN", OKC);
			}
			else if (L.craft && L.cwin.Has(ui.mx, ui.my))
			{
				const int to = L.CraftAt(ui.mx, ui.my);
				FrameBox(to >= 0 ? L.CraftRect(to) : L.cgrid, OKC, 255, 2);
			}
			else if (!L.win.Has(ui.mx, ui.my) && !(L.trade && L.twin.Has(ui.mx, ui.my)) && !(L.search && L.swin.Has(ui.mx, ui.my)))
				Txt(ui.mx + 14, ui.my + 14, ui.shift ? "DROP ONE" : "DROP", BAD);
		}
		const Cell* c = ui.dragCell >= 0 ? &md.cells[ui.dragCell] : nullptr;
		int kind = c ? c->kind : 0, n = c ? c->n : 0;
		if (ui.dragOffer >= 0)
		{
			kind = md.trade.mine[ui.dragOffer].kind;
			n = md.trade.mine[ui.dragOffer].n;
		}
		if (kind != 0)
			DrawTile(IRect(ui.mx - m.tile / 2, ui.my - m.tile / 2, m.tile, m.tile), kind, n, 0, true, false, true, nullptr, (ui.dragOffer < 0 && c) ? c->marks : 0,
					 (ui.dragOffer < 0 && c) ? c->attach : 0);
	}

	void DrawInvite()
	{
		const Trade& t = md.trade;
		if (!t.invite || t.open || now > t.inviteUntil)
			return;
		const InvMetrics& m = L.m;
		PanelBox(L.invite);
		char head[96];
		snprintf(head, sizeof(head), "%s OFFERS YOU AN EXCHANGE", t.inviter);
		for (char* p = head; *p; p++)
			*p = (char)toupper((unsigned char)*p);
		TxtCentre(IRect(L.invite.x, L.invite.y + 6, L.invite.w, m.ch + 8), head, LIT);
		char sub[96];
		snprintf(sub, sizeof(sub), md.open ? "CLICK ACCEPT, OR PRESS E AT HIM. THE OFFER LAPSES IN %d S" : "PRESS E AT HIM TO ACCEPT. THE OFFER LAPSES IN %d S", (int)(t.inviteUntil - now) + 1);
		TxtCentre(IRect(L.invite.x, L.invite.y + 8 + m.ch + 6, L.invite.w, m.ch + 6), sub, DET);
		PushButton(L.accept, "ACCEPT", md.open, md.open && L.accept.Has(ui.mx, ui.my));
		PushButton(L.decline, "DECLINE", md.open, md.open && L.decline.Has(ui.mx, ui.my));
	}

	void DrawResult()
	{
		const Trade& t = md.trade;
		if (!t.result || now > t.resultUntil)
			return;
		const InvMetrics& m = L.m;
		const Col& c = t.reason == TC_DONE ? OKC : BAD;
		char lines[3][100];
		int nl = 0;
		if (t.summary[0])
		{
			char buf[SUMMARY_LEN];
			strncpy(buf, t.summary, sizeof(buf) - 1);
			buf[sizeof(buf) - 1] = 0;
			char* p = buf;
			while (p && *p && nl < 3)
			{
				char* bar = strchr(p, '|');
				if (bar)
					*bar = 0;
				strncpy(lines[nl], p, 99);
				lines[nl][99] = 0;
				nl++;
				p = bar ? bar + 1 : nullptr;
			}
		}
		const int w = 520, h = m.titleH + 12 + nl * (m.ch + 6) + 16;
		const IRect r((cv.Width() - w) / 2, (cv.Height() - h) / 2 - 20, w, h);
		const Col dark = {8, 8, 16};
		FillBox(r, dark, 235);
		FrameBox(r, c, 255, 2);
		TxtCentre(IRect(r.x, r.y + 8, r.w, m.ch + 8), CloseReasonText(t.reason), c);
		for (int i = 0; i < nl; i++)
			TxtCentre(IRect(r.x, r.y + m.titleH + 4 + i * (m.ch + 6), r.w, m.ch + 6), lines[i], TXT);
	}

	// Everything of this frame, in the order it stacks.
	void DrawAll()
	{
		DrawInvite();
		if (md.open)
		{
			if (!ui.invFront)
				DrawInventory();
			if (L.trade)
				DrawTrade();
			else if (L.search)
				DrawSearch();
			else if (L.craft)
				DrawCraft();
			if (ui.invFront)
				DrawInventory();
			DrawPopup();
			DrawDrag();
		}
		DrawResult(); // over everything: the word on an exchange that has just ended
	}
};
} // namespace arpinv
// ---- end H9 ARP inventory drawing -------------------------------------------------------------------------------------------------
