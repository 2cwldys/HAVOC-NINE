// ---- H9 ARP inventory and exchange: the new look (cl_h9_arp_ui 1) ---------------------------------------------------------------------------
// The same windows as h9_arpinv_draw.h draws, with the same contents, buttons, keys and orders, in the look of Strategy's screens
// (h9_arpkit_v2.h). The layout fills the same InvLayout, and every rule of the mouse and the keys (h9_arpinv_ui.h) goes by its rectangles:
// BuildLayout asks LayoutNew through g_layoutNew. The painter draws with h9_cmdui.h's Ui and takes the pictures' frames from the InvCanvas.
// Without textures (the web client) the engine part keeps the old look. Pure: tests\render_arpinv_v2.cpp draws with it.
#pragma once

#include "h9_arpinv_draw.h"
#include "h9_arpkit_v2.h"

namespace arpinv
{
const float NEW_FULL_H = 830, NEW_PAIR_H = 796, NEW_BENCH_H = 840; // the windows' heights at the 1080p reference
const float NEW_CARD_W = 362, NEW_BODY_W = 322, NEW_BODY_H = 604, NEW_TRADE_W = 797, NEW_BENCH_W = 610;
const float NEW_NARROW = 1210; // what the narrowest pair is wide: the screen has to hold it

inline float g_newUser = 1.0f; // cl_h9_st_uiscale, set by the engine part

// The pixels one unit of the 1080p reference has: the screen's height and the player's scale, less where a window would not fit
inline float NewScale(int sw, int sh)
{
	const float u = g_newUser < 0.75f ? 0.75f : (g_newUser > 1.5f ? 1.5f : g_newUser);
	float k = sh / 1080.0f * u;
	const float kh = (sh - 8) / (NEW_BENCH_H + 8), kw = (sw - 8) / NEW_NARROW;
	k = k > kh ? kh : k;
	k = k > kw ? kw : k;
	return k < 0.5f ? 0.5f : k;
}

inline bool LayoutNew(InvLayout& L, const Model& md, int sw, int sh, int scroll, int sscroll, const WinOffsets* off, int cscroll)
{
	const float k = NewScale(sw, sh);
	auto S = [k](float v) { return (int)floorf(v * k + 0.5f); };
	L.sw = sw;
	L.sh = sh;
	L.search = md.search.open;
	L.trade = md.trade.open && !L.search;
	L.craft = md.craft.open && !L.search && !L.trade;
	const bool compact = L.Compact();
	L.bodyOn = md.ms.imp.told && !compact;
	InvMetrics& m = L.m;
	m = MetricsFor(1080, 19);
	m.tile = S(84);
	m.tileH = S(compact ? 108.0f : 113.0f);
	m.offerTile = S(84);
	m.offerTileH = S(112);
	m.craftTile = S(84);
	m.craftTileH = S(92);
	m.gap = S(5) < 2 ? 2 : S(5);
	m.pad = S(22);
	m.ch = S(20);
	m.btnH = S(40);
	m.titleH = S(arpkit::HEAD_H) + 1;
	m.infoW = S(NEW_CARD_W);
	m.popLine = S(40);
	m.popTop = S(8);
	m.popEnds = S(14);
	m.popPad = S(56);
	m.popMin = S(210);
	m.split = {S(310), S(150), S(18), S(44), S(40), S(40), S(66), S(52), S(36)};

	// ---- how many columns: as many cells to be seen at once as can be, whole rows before others, and the wider grid
	const int pitch = m.tile + m.gap, rowH = m.tileH + m.gap;
	const int beside = L.trade ? S(NEW_TRADE_W) + S(16) : (L.craft ? S(NEW_BENCH_W) + S(16) : 0);
	const int bodyX = L.bodyOn ? S(NEW_BODY_W + 24) : 0, infoX = compact ? 0 : S(24) + m.infoW;
	const int head = S(146), below = S(36 + 8 + arpkit::FOOT_H); // over the grid; under it the line of words and the foot
	const int visMost = 5;
	auto invW = [&](int c) { return m.pad * 2 + bodyX + c * pitch - m.gap + infoX; };
	auto searchW = [&](int c) { return m.pad * 2 + c * pitch - m.gap; };
	int cols = 4, scols = 4, best = -1;
	for (int c = compact ? 8 : (L.bodyOn ? 8 : 12); c >= 3; c--)
	{
		if (c > 4 && invW(c) + beside > sw - 8)
			continue;
		const int seen = md.slots < c * visMost ? md.slots : c * visMost;
		const int worth = seen * 100 + (md.slots > 0 && md.slots % c == 0 ? 50 : 0) + c;
		if (!L.search)
		{
			if (worth > best && (c >= 4 || best < 0))
				best = worth, cols = c;
			continue;
		}
		for (int s = 6; s >= 4; s--)
		{
			if (invW(c) + S(16) + searchW(s) > sw - 8 && !(c == 3 && s == 4))
				continue;
			const int sRows = L.search && md.search.money >= 0 ? 3 : 4, sSeen = md.search.cells < s * sRows ? md.search.cells : s * sRows;
			const int both = worth + sSeen * 100 + (md.search.cells % s == 0 ? 50 : 0) + s;
			if (both > best)
				best = both, cols = c, scols = s;
		}
	}
	L.cols = cols;
	L.scols = scols;
	const int cells = md.slots < cols ? cols : md.slots;
	L.totalRows = (cells + cols - 1) / cols;
	L.visRows = L.totalRows < visMost ? L.totalRows : visMost;
	const int maxFirst = L.totalRows - L.visRows;
	L.firstRow = scroll < 0 ? 0 : (scroll > maxFirst ? maxFirst : scroll);
	const int gridW = cols * pitch - m.gap, gridH = L.visRows * rowH - m.gap;

	int winH;
	int innerH = gridH + S(4 + 36);
	if (compact)
		winH = S(L.craft ? NEW_BENCH_H : NEW_PAIR_H);
	else
	{
		innerH = innerH < S(510) ? S(510) : innerH;
		// an adventure's rolled things have more to say, and the body's column is as high
		innerH = (L.bodyOn || md.ms.head) && innerH < S(NEW_BODY_H) ? S(NEW_BODY_H) : innerH;
		winH = S(148) + innerH + S(8 + arpkit::FOOT_H);
	}
	const int w0 = invW(cols), otherW = L.trade ? S(NEW_TRADE_W) : (L.craft ? S(NEW_BENCH_W) : (L.search ? searchW(scols) : 0));
	int wx = (sw - w0 - (otherW ? S(16) + otherW : 0)) / 2, wy = (sh - winH) / 2;
	wx = wx < 2 ? 2 : wx;
	wy = wy < 2 ? 2 : wy;
	L.win = IRect(wx, wy, w0, winH);
	const bool rolls = off && off->rollable;
	const int side = S(28);
	auto chrome = [&](const IRect& win, IRect& x, IRect& roll, bool esc) {
		x = IRect(win.R() - S(esc ? 62.0f : 24.0f) - side, win.y + S(16), side, side);
		if (rolls)
			roll = IRect(x.x - S(8) - side, x.y, side, side);
	};
	chrome(L.win, L.xBtn, L.roll[0], true);
	if (md.ms.bags && !compact)
	{
		L.bag[0] = IRect(L.win.x + S(62), L.win.y + S(12), S(150), S(36));
		L.bag[1] = IRect(L.bag[0].R() + S(6), L.bag[0].y, S(150), S(36));
	}
	const int gy = L.win.y + (compact ? head : S(152));
	L.grid = IRect(L.win.x + m.pad + bodyX, gy, gridW, gridH);
	if (L.bodyOn)
	{
		const int bx = L.win.x + m.pad, by = L.win.y + S(148);
		L.body = IRect(bx, by, S(NEW_BODY_W), innerH);
		L.bodyFig = IRect(bx + S(12), by + S(128), S(92), S(276));
		for (int row = 0; row < IMP_SLOTS; row++)
			L.bodySlot[BodyRowSlot(row)] = IRect(bx + S(116), by + S(34.0f + row * 66), S(NEW_BODY_W - 126), S(60));
		L.bodyCap = IRect(bx + S(14), by + S(498), S(NEW_BODY_W - 28), S(20));
		L.bodyNote = IRect(bx + S(14), by + S(526), S(NEW_BODY_W - 28), S(20));
	}
	const int footY = L.win.B() - S(arpkit::FOOT_H);
	if (!compact)
	{
		L.info = IRect(L.grid.R() + S(24), L.win.y + S(148), m.infoW, innerH);
		const int hw = (m.infoW - S(42)) / 2, by = L.info.B() - S(154);
		for (int i = 0; i < ACT_BUTTONS; i++)
			L.act[i] = IRect(L.info.x + S(16) + i % 2 * (hw + S(10)), by + i / 2 * S(48), i == 4 ? 2 * hw + S(10) : hw, S(40));
	}
	L.status = IRect(L.grid.x, compact ? footY - S(34) : L.grid.B() + S(8), gridW, S(28));
	L.hint = IRect(L.win.x, footY, L.win.w, S(arpkit::FOOT_H));
	L.tidy = IRect(L.win.R() - m.pad - S(100), footY + S(8), S(100), S(30));
	if (L.totalRows > L.visRows)
	{
		L.scrollUp = IRect(L.grid.R() + S(3), L.grid.y, S(16), S(28));
		L.scrollDn = IRect(L.grid.R() + S(3), L.grid.B() - S(28), S(16), S(28));
	}

	// ---- the exchange
	const int ox = L.win.R() + S(16);
	if (L.trade)
	{
		L.twin = IRect(ox, wy, S(NEW_TRADE_W), winH);
		chrome(L.twin, L.tx, L.roll[1], false);
		const int half = 4 * m.offerTile + 3 * m.gap, h3 = 3 * m.offerTileH + 2 * m.gap;
		const int xs[2] = {ox + m.pad, L.twin.R() - m.pad - half};
		L.offerMine = IRect(xs[0], wy + S(104), half, h3);
		L.offerTheirs = IRect(xs[1], wy + S(104), half, h3);
		L.myMoney = IRect(xs[0], wy + S(476), half, S(42));
		L.theirMoney = IRect(xs[1], wy + S(476), half, S(42));
		const int qw = (half - 3 * S(7)) / 4;
		for (int i = 0; i < 4; i++)
			L.quick[i] = IRect(xs[0] + i * (qw + S(7)), wy + S(528), qw, S(34));
		L.mySeal = IRect(xs[0], wy + S(578), half, S(38));
		L.theirSeal = IRect(xs[1], wy + S(578), half, S(38));
		const int inner = L.twin.w - 2 * m.pad;
		L.sealBtn = IRect(xs[0], wy + S(636), inner - S(212), S(52));
		L.withdrawBtn = IRect(L.twin.R() - m.pad - S(200), wy + S(636), S(200), S(52));
		L.tstatus = IRect(xs[0], wy + S(716), inner, S(32));
	}

	// ---- the search
	if (L.search)
	{
		L.swin = IRect(ox, wy, otherW, winH);
		chrome(L.swin, L.sx, L.roll[2], false);
		L.smoneyOn = md.search.money >= 0;
		const int under = S(10 + 42 + (L.smoneyOn ? 106 : 0) + 10 + 28 + 8 + arpkit::FOOT_H);
		const int scells = md.search.cells < scols ? scols : md.search.cells;
		L.stotalRows = (scells + scols - 1) / scols;
		int fit = (winH - head - under + m.gap) / rowH;
		fit = fit < 1 ? 1 : fit;
		L.svisRows = L.stotalRows < fit ? L.stotalRows : fit;
		const int sMax = L.stotalRows - L.svisRows;
		L.sfirstRow = sscroll < 0 ? 0 : (sscroll > sMax ? sMax : sscroll);
		const int x0 = ox + m.pad, inner = otherW - 2 * m.pad;
		L.sgrid = IRect(x0, wy + head, scols * pitch - m.gap, L.svisRows * rowH - m.gap);
		if (L.stotalRows > L.svisRows)
		{
			L.sscrollUp = IRect(L.sgrid.R() + S(3), L.sgrid.y, S(16), S(28));
			L.sscrollDn = IRect(L.sgrid.R() + S(3), L.sgrid.B() - S(28), S(16), S(28));
		}
		const int gap = S(10), bw = (inner - 2 * gap) / 3;
		int y = L.sgrid.B() + S(10);
		L.stakeOne = IRect(x0, y, bw, S(42));
		L.stakeAll = IRect(L.stakeOne.R() + gap, y, bw, S(42));
		L.sclose = IRect(L.stakeAll.R() + gap, y, inner - 2 * bw - 2 * gap, S(42));
		if (L.smoneyOn)
		{
			L.smoney = IRect(x0, y + S(58), inner, S(42));
			for (int i = 0; i < 3; i++)
				L.smoneyBtn[i] = IRect(x0 + i * (bw + gap), y + S(110), i == 2 ? L.sclose.w : bw, S(38));
		}
		L.sstatus = IRect(x0, footY - S(34), inner, S(28));
		L.shint = IRect(ox, footY, otherW, S(arpkit::FOOT_H));
	}

	// ---- the bench
	if (L.craft)
	{
		L.cwin = IRect(ox, wy, S(NEW_BENCH_W), winH);
		chrome(L.cwin, L.cx, L.roll[3], false);
		const int x0 = ox + m.pad, inner = L.cwin.w - 2 * m.pad, y0 = wy + S(148);
		L.cgrid = IRect(x0, y0, 3 * pitch - m.gap, 3 * (m.craftTileH + m.gap) - m.gap);
		L.carrow = IRect(x0 + S(278), y0, S(36), S(98));
		L.cout = IRect(x0 + S(324), y0, S(98), S(98));
		L.cinfo = IRect(L.cout.x, y0 + S(108), x0 + inner - L.cout.x, L.cgrid.B() - y0 - S(108));
		L.cbar = IRect(x0, L.cgrid.B() + S(12), inner, S(30));
		const int gap = S(10), bw = (inner - 2 * gap) / 3, by = L.cbar.B() + S(8);
		L.cone = IRect(x0, by, bw, S(38));
		L.call = IRect(L.cone.R() + gap, by, bw, S(38));
		L.cclear = IRect(L.call.R() + gap, by, inner - 2 * bw - 2 * gap, S(38));
		L.chead = IRect(x0, by + S(40), inner, S(28));
		L.cstatus = IRect(x0, footY - S(34), inner, S(28));
		L.chint = IRect(ox, footY, L.cwin.w, S(arpkit::FOOT_H));
		L.crowH = S(26);
		L.cvisRows = (L.cstatus.y - L.chead.B()) / (L.crowH > 0 ? L.crowH : 1);
		L.cvisRows = L.cvisRows < 1 ? 1 : L.cvisRows;
		const int cMax = md.craft.nrecipes > L.cvisRows ? md.craft.nrecipes - L.cvisRows : 0;
		L.cfirstRow = cscroll < 0 ? 0 : (cscroll > cMax ? cMax : cscroll);
		L.clist = IRect(x0, L.chead.B(), inner, L.cvisRows * L.crowH);
		if (cMax > 0)
		{
			L.cscrollUp = IRect(L.clist.R() - S(16), L.clist.y, S(16), S(28));
			L.cscrollDn = IRect(L.clist.R() - S(16), L.clist.B() - S(28), S(16), S(28));
			L.clist.w -= S(24);
		}
	}

	if (off)
	{
		ApplyOffsets(L, *off);
		ApplyRolls(L, *off);
	}

	// the invitation: a banner at the top of the screen
	L.invite = IRect((sw - S(560)) / 2, S(70), S(560), S(148));
	L.accept = IRect(L.invite.x + S(60), L.invite.B() - S(56), S(210), S(40));
	L.decline = IRect(L.invite.R() - S(60 + 210), L.invite.B() - S(56), S(210), S(40));
	return true;
}

using arpkit::ArpKit;
using arpkit::CellLook;
using arpkit::ItemPic;
using arpkit::Read;

struct InvPainterNew
{
	cmdui::Ui& cu;
	ArpKit kit;
	InvPainter old; // the pictures' frames, and the layout (BuildLayout asks LayoutNew)
	const Model& md;
	const Ui& ui;
	const InvLayout& L;
	float now;

	InvPainterNew(cmdui::Ui& u, InvCanvas& c, const Model& m, const Ui& s, float t) : cu(u), kit(u), old(c, m, s, t), md(m), ui(s), L(old.L), now(t) { cu.ScaleTo(NewScale(c.Width(), c.Height())); }

	float S(float v) const { return cu.S(v); }
	bool Free() const { return ui.popup == POP_NONE; }
	bool Over(const IRect& r) const { return Free() && r.Has(ui.mx, ui.my); }
	static cmdui::Rgb RgbOf(const MsTier& t) { return {(uint8_t)t.r, (uint8_t)t.g, (uint8_t)t.b}; }
	// a tier's colour for words: lighter, so that a dark one can be read
	static cmdui::Rgb Lit(const MsTier& t) { return cmdui::Mix(RgbOf(t), cmdui::WHITE, 0.32f); }

	// Words in a tier's colour (which the player's colour for the panels does not move), else in c
	float Tier(const MsTier* t, float x, float y, const char* s, int face, float px, cmdui::Rgb c, float track = 0, float maxW = 0)
	{
		cu.G().Exact(t != nullptr);
		const float e = (float)kit.Word(x, y, s, face, px, t ? Lit(*t) : c, cmdui::AL_LEFT, track, maxW);
		cu.G().Exact(false);
		return e;
	}
	// A line of words in a box, its middle in the box's
	void In(const IRect& r, const char* s, int face, float px, cmdui::Rgb c, int align = cmdui::AL_LEFT, float inset = 0, float track = 0)
	{
		const float x = align == cmdui::AL_CENTRE ? r.x + r.w / 2.0f : (align == cmdui::AL_RIGHT ? r.R() - inset : r.x + inset);
		kit.Word(x, r.y + r.h / 2.0f, s, face, kit.P(px), c, align, track, r.w - (align == cmdui::AL_CENTRE ? 2 : 1) * inset, true);
	}
	void Button(const IRect& r, const char* label, bool on, bool primary = false, float px = 13, const char* icon = nullptr)
	{
		if (r.w > 0)
			kit.Btn((float)r.x, (float)r.y, (float)r.w, (float)r.h, label, on, on && Over(r), primary, icon, px);
	}

	ItemPic Pic(int kindId, const char* name, bool sent, float px)
	{
		ItemPic p;
		const int f = old.PictureFrame(kindId, name, sent);
		if (f >= MS_FRAME0)
		{
			// msscript's sheet has each picture at three sizes, the largest first: the smallest that is not under the room, so that it is not blown up
			int v = 0;
			for (int i = MS_SIZES - 1; i > 0; i--)
				if (old.cv.MsIconSide(f - MS_FRAME0 + i) >= (int)S(px))
				{
					v = i;
					break;
				}
			p.file = "sprites/ms_icons.spr";
			p.frame = f - MS_FRAME0 + v;
		}
		else if (f >= 0)
		{
			p.file = "sprites/h9_arpicons.spr";
			p.frame = f;
		}
		Monogram(name, p.mono);
		return p;
	}

	// One cell. sentName: the name the server sent with the other side's offer.
	void Tile(const IRect& r, int kindId, int n, int reserved, bool selected, bool hot, const char* sentName = nullptr, int marks = 0, int cellAttach = 0, float px = 64, int lines = 2)
	{
		CellLook c;
		c.state = selected ? cmdui::ST_SEL : (hot ? cmdui::ST_HOT : cmdui::ST_NORMAL);
		if (kindId == 0)
		{
			kit.Cell((float)r.x, (float)r.y, (float)r.w, (float)r.h, c);
			return;
		}
		const bool sent = sentName && sentName[0];
		char shown[NAME_LEN], whole[NAME_LEN];
		md.TileName(kindId, marks, shown, sizeof(shown));
		md.ShownName(kindId, marks, whole, sizeof(whole));
		const MsTier* t = sent ? nullptr : md.TierOf(kindId);
		cmdui::Rgb tc = cmdui::EDGE;
		if (t)
		{
			tc = RgbOf(*t);
			c.tier = &tc;
		}
		c.pic = Pic(kindId, sent ? sentName : shown, sent, px);
		c.name = sent ? sentName : shown;
		if (!sent && strcmp(whole, shown) && lines > 0)
		{
			// the whole name, its tier's word too, where the lines hold it
			char ls[4][128];
			const float room = r.w - S(8), np = kit.P(16, 10.5f);
			const int nl = kit.Wrap(whole, cmdui::F_BODY, np, room, ls, lines + 1);
			bool fits = nl <= lines;
			for (int i = 0; i < nl && fits; i++)
				fits = cu.TextW(ls[i], cmdui::F_BODY, np) <= room;
			if (fits)
				c.name = whole;
		}
		c.n = n;
		c.picPx = px;
		c.lines = lines;
		c.dim = reserved > 0;
		if (reserved > 0)
		{
			c.mark = md.craft.open ? "BENCH" : "HELD";
			c.markCol = cmdui::WARN;
		}
		else if (marks)
			c.mark = (marks & MARK_INSTALLED) ? "INSTALLED" : (marks & MARK_WORN) ? "WORN" : "WIELDED";
		c.attach = sent ? 0 : ((cellAttach & CELL_ATTACH_TOLD) ? (cellAttach & ATTACH_MASK) : md.AttachOf(kindId));
		kit.Cell((float)r.x, (float)r.y, (float)r.w, (float)r.h, c);
	}

	// ---- the windows
	// A window's ground and head; returns where what stands after the title can begin. right: where it has to end
	float Window(const IRect& win, const IRect& x, int which, const char* title, bool esc, float& right)
	{
		const bool rolled = ui.win.rolled[which];
		kit.Panel((float)win.x, (float)win.y, (float)win.w, (float)win.h, 16);
		const IRect& roll = L.roll[which];
		right = (roll.w > 0 ? roll.x : x.x) - S(14);
		const float e = kit.Head((float)win.x, (float)win.y, (float)win.w, title, rolled, right);
		kit.TitleBtn((float)x.x, (float)x.y, (float)x.w, (float)x.h, ArpKit::TB_CLOSE, Over(x));
		if (roll.w > 0)
			kit.TitleBtn((float)roll.x, (float)roll.y, (float)roll.w, (float)roll.h, rolled ? ArpKit::TB_UNROLL : ArpKit::TB_ROLL, Over(roll));
		if (esc)
			kit.Word((float)x.R() + S(10), win.y + S(30), "ESC", cmdui::F_MONO, kit.P(17), cmdui::MUTED);
		return e;
	}
	void Reads(const IRect& win, const Read* list, int n)
	{
		kit.Reads(win.x + S(26), win.y + S(arpkit::HEAD_H), win.R() - S(26), list, n);
		cu.Rect(win.x + 1.0f, win.y + S(arpkit::HEAD_H + arpkit::READ_H), win.w - 2.0f, 1, cmdui::LINE, 255);
	}
	// The server's last word in a window's line, else what is chosen
	// (both windows say the server's word, as they always did: whoever looks at one of them alone reads a refusal there)
	void Status(const IRect& r, const char* kind, int n)
	{
		if (now < md.noteUntil && md.note[0])
			In(r, md.note, cmdui::F_BODY_MED, 21, md.noteLevel ? cmdui::WARN : cmdui::TEXT);
		else if (kind)
		{
			char line[96];
			snprintf(line, sizeof(line), "%s x%d", kind, n);
			In(r, line, cmdui::F_BODY_MED, 21, cmdui::TEXT);
		}
	}
	void Bar(const IRect& up, const IRect& dn, int first, int shown, int all)
	{
		if (up.w > 0)
			kit.Scroll((float)up.x, (float)up.w, (float)up.y, (float)dn.B(), (float)up.h, first, shown, all, Over(up), Over(dn));
	}

	void DrawInventory()
	{
		const int used = md.Used();
		const bool full = !md.unlimited && used >= md.slots && md.slots > 0;
		const bool bags = L.bag[0].w > 0;
		float right;
		float x = Window(L.win, L.xBtn, 0, bags ? nullptr : "INVENTORY", true, right);
		for (int b = 0; bags && b < 2; b++)
		{
			const IRect& r = L.bag[b];
			const bool on = b == md.ms.bag;
			cmdui::Pt p[8];
			const int n = kit.Shape(p, (float)r.x, (float)r.y, (float)r.w, (float)r.h, 8, 8);
			if (on)
				cu.Glow(p, n, cmdui::PURPLE, 70, S(8));
			cu.Poly(p, n, on ? cmdui::PURPLE_DEEP : (Over(r) ? cmdui::RAISED : cmdui::SURFACE), 235);
			cu.Outline(p, n, cu.Hair(), on ? cmdui::PURPLE : cmdui::EDGE, 255);
			if (on)
				cu.Rect(r.x + 1.0f, r.B() - S(3), r.w - S(8), S(3), cmdui::ORANGE, 255);
			In(r, md.ms.bagName[b], cmdui::F_DISPLAY, 13, on ? cmdui::TEXT : cmdui::MUTED, cmdui::AL_CENTRE, S(8), 0.8f);
			x = (float)r.R();
		}
		char wal[32], bank[32], cap[16], have[16];
		FormatMoney(wal, sizeof(wal), md.wallet, md.credits);
		FormatMoney(bank, sizeof(bank), md.bank, md.credits);
		CarryKg(have, sizeof(have), md.carry.load);
		CarryKg(cap, sizeof(cap), md.carry.cap);
		// the name and the job; rolled up, what the row of figures says as well
		{
			char who[NAME_LEN], sub[160];
			int i = 0;
			for (; md.name[i] && i < NAME_LEN - 1; i++)
				who[i] = (char)toupper((unsigned char)md.name[i]);
			who[i] = 0;
			x = kit.Chip(x + S(22), (float)L.win.y, who, cmdui::PURPLE, right);
			snprintf(sub, sizeof(sub), "%s", md.job);
			if (ui.win.rolled[0])
			{
				char carry[48] = "";
				if (md.carry.shown)
					snprintf(carry, sizeof(carry), "    %s / %s kg", have, cap);
				if (md.unlimited)
					snprintf(sub, sizeof(sub), "%d%s    %s", used, carry, wal);
				else
					snprintf(sub, sizeof(sub), "%d / %d%s    %s", used, md.slots, carry, wal);
			}
			if (right - x > S(80))
				kit.Word(x + S(18), L.win.y + S(30), sub, cmdui::F_BODY, kit.P(21), cmdui::MUTED, cmdui::AL_LEFT, 0, right - x - S(18), true);
		}
		if (ui.win.rolled[0])
			return;

		Read rd[8];
		int n = 0;
		rd[n].cap = "INVENTORY";
		rd[n].keep = 9;
		if (md.unlimited)
			snprintf(rd[n].val, sizeof(rd[n].val), "%d", used);
		else
			snprintf(rd[n].val, sizeof(rd[n].val), "%d / %d", used, md.slots);
		if (full)
		{
			snprintf(rd[n].sub, sizeof(rd[n].sub), "FULL");
			rd[n].valCol = rd[n].subCol = cmdui::WARN;
		}
		n++;
		if (md.carry.shown)
		{
			const int level = CarryLevel(md.carry);
			rd[n].cap = "CARRY";
			rd[n].keep = 6;
			snprintf(rd[n].val, sizeof(rd[n].val), "%s / %s kg", have, cap);
			rd[n].barCol = level == 2 ? cmdui::BAD : (level ? cmdui::WARN : cmdui::GOOD);
			if (level)
				rd[n].valCol = rd[n].barCol;
			rd[n].bar = md.carry.cap > 0 ? (float)md.carry.load / md.carry.cap : 0;
			if (md.carry.slow > 0 && md.carry.slow < 100)
				rd[n].notch = md.carry.slow / 100.0f;
			n++;
		}
		if (md.ms.head)
		{
			rd[n].cap = "LEVEL";
			rd[n].keep = 4;
			snprintf(rd[n].val, sizeof(rd[n].val), "%d", md.ms.level);
			snprintf(rd[n].sub, sizeof(rd[n].sub), "%.31s", md.ms.className);
			n++;
			rd[n].cap = "POWER";
			rd[n].keep = 3;
			snprintf(rd[n++].val, sizeof(rd[0].val), "%d", md.ms.power);
		}
		rd[n].cap = md.credits ? "CREDITS" : "WALLET";
		rd[n].keep = 8;
		rd[n].valCol = cmdui::WARN;
		snprintf(rd[n++].val, sizeof(rd[0].val), "%s", wal);
		if (!md.ms.head)
		{
			rd[n].cap = "BANK";
			rd[n].keep = 5;
			snprintf(rd[n++].val, sizeof(rd[0].val), "%s", bank);
		}
		Reads(L.win, rd, n);

		// the cells
		const bool dragging = ui.dragging && ui.dragCell >= 0;
		for (int i = L.firstRow * L.cols; i < md.slots && i < (L.firstRow + L.visRows) * L.cols; i++)
		{
			const Cell& c = md.cells[i];
			const bool lifted = dragging && ui.dragCell == i;
			Tile(L.CellRect(i), lifted ? 0 : c.kind, c.n, c.reserved, i == ui.selected && !lifted, i == ui.hover && Free(), nullptr, c.marks, c.attach);
		}
		Bar(L.scrollUp, L.scrollDn, L.firstRow, L.visRows, L.totalRows);
		DrawBody();
		if (!L.Compact())
			DrawCard();

		const bool chosen = L.Compact() && ui.selected >= 0 && md.cells[ui.selected].kind != 0;
		Status(L.status, chosen ? md.KindName(md.cells[ui.selected].kind) : nullptr, chosen ? md.cells[ui.selected].n : 0);
		const char* plain[5] = {"LEFT-CLICK|selects", "RIGHT-CLICK|gives orders", "DOUBLE-CLICK|uses", "SHIFT-DRAG|splits", "ESC|closes"};
		const char* trade[3] = {"DRAG|into your offer", "RIGHT-CLICK|for more", "ESC|withdraws"};
		const char* search[2] = {"DRAG|tiles here to take them", "ESC|ends the search"};
		const char* store[3] = {"DRAG|across to put in", "SHIFT-DRAG|puts one", "ESC|closes"};
		const char* bench[4] = {"DRAG|onto the bench", "SHIFT-DRAG|puts one", "DOUBLE-CLICK|puts all", "ESC|closes"}; // (ESC stands in the head too)
		const float hx = (float)L.hint.x, hy = (float)L.hint.y, hw = (float)L.hint.w, hh = (float)L.hint.h, hr = (float)L.tidy.x;
		if (L.craft)
			kit.Foot(hx, hy, hw, hh, hr, bench, 3);
		else if (L.search)
			kit.Foot(hx, hy, hw, hh, hr, md.search.store ? store : search, md.search.store ? 3 : 2);
		else if (L.trade)
			kit.Foot(hx, hy, hw, hh, hr, trade, 3);
		else
			kit.Foot(hx, hy, hw, hh, hr, plain, 5);
		Button(L.tidy, "TIDY", true, false, 12);
	}

	// The panel of the selected item: its picture and name, how many, what it is held or worn by, a rolled item's parts, its description, the buttons
	void DrawCard()
	{
		const IRect& b = L.info;
		const float x = (float)b.x, y = (float)b.y, w = (float)b.w, h = (float)b.h;
		kit.Cap(x, y + S(9), "SELECTED", x + w);
		kit.Card(x, y + S(24), w, h - S(24));
		const Cell* sel = (ui.selected >= 0 && ui.selected < MAX_CELLS && md.cells[ui.selected].kind != 0) ? &md.cells[ui.selected] : nullptr;
		const float ix = x + S(18), ir = x + w - S(18), bottom = L.act[0].y - S(8);
		if (sel)
		{
			const Kind* k = md.FindKind(sel->kind);
			const MsTier* t = md.TierOf(sel->kind);
			const MsDetail* d = md.Detail(sel->kind);
			char shown[NAME_LEN], line[96];
			md.ShownName(sel->kind, sel->marks, shown, sizeof(shown));
			cmdui::Pt p[8];
			const int pn = kit.Shape(p, x + S(16), y + S(40), S(112), S(112), 12, 12);
			const cmdui::Rgb tc = t ? RgbOf(*t) : cmdui::EDGE;
			cu.G().Exact(t != nullptr);
			cu.Poly(p, pn, tc, 50);
			cu.Outline(p, pn, cu.Hair(), tc, 230);
			cu.G().Exact(false);
			char base[NAME_LEN];
			md.TileName(sel->kind, sel->marks, base, sizeof(base));
			kit.Item(Pic(sel->kind, base, false, 96), x + S(72), y + S(96), 96);

			const float tx = x + S(144);
			char ls[3][128];
			const float np = kit.P(19, 11);
			int nl = kit.Wrap(shown, cmdui::F_DISPLAY, np, ir - tx - S(14), ls, 3);
			for (int i = 0; i < nl; i++)
				Tier(t, tx, y + S(58.0f + i * 26), ls[i], cmdui::F_DISPLAY, np, cmdui::TEXT, 0.6f, ir - tx);
			float yy = y + S(62.0f + nl * 26);
			snprintf(line, sizeof(line), "IN HAND: %d", sel->n);
			const float e = (float)kit.Word(tx, yy, line, cmdui::F_BODY_BOLD, kit.P(20), cmdui::MUTED);
			if (sel->reserved > 0)
				kit.Word(ix, y + S(172), md.craft.open ? "HELD BY THE BENCH" : "HELD BY AN EXCHANGE", cmdui::F_BODY_BOLD, kit.P(20), cmdui::WARN, cmdui::AL_LEFT, 0, ir - ix);
			if (sel->marks)
			{
				const char* m = (sel->marks & MARK_INSTALLED) ? "INSTALLED" : (sel->marks & MARK_WORN) ? "WORN" : "WIELDED";
				const bool under = e + S(12) + cu.TextW(m, cmdui::F_BODY_BOLD, kit.P(20)) > ir;
				kit.Word(under ? tx : e + S(14), under ? yy + S(24) : yy, m, cmdui::F_BODY_BOLD, kit.P(20), cmdui::GOOD);
			}

			yy = y + S(sel->reserved > 0 ? 200.0f : 180.0f);
			const float bp = kit.P(21), step = S(28), small = S(25);
			auto fits = [&](float need) { return yy + need / 2 <= bottom; };
			if (t && fits(step))
			{
				char word[MS_TIER_LEN];
				int i = 0;
				for (; t->name[i] && i < MS_TIER_LEN - 1; i++)
					word[i] = (char)toupper((unsigned char)t->name[i]);
				word[i] = 0;
				float q = (float)kit.Word(ix, yy, "QUALITY:", cmdui::F_BODY, bp, cmdui::MUTED);
				q = Tier(t, q + S(8), yy, word, cmdui::F_BODY_BOLD, bp, cmdui::TEXT);
				if (d)
				{
					snprintf(line, sizeof(line), "RATING %d", d->rating);
					kit.Word(q + S(18), yy, line, cmdui::F_BODY_BOLD, bp, cmdui::MUTED);
				}
				yy += step;
			}
			char names[64];
			if (AttachText(md.CellAttach(*sel), names, sizeof(names)) && fits(step))
			{
				const float q = (float)kit.Word(ix, yy, "ATTACHMENTS:", cmdui::F_BODY, bp, cmdui::MUTED);
				if (q + S(8) + cu.TextW(names, cmdui::F_BODY, bp) <= ir)
					kit.Word(q + S(8), yy, names, cmdui::F_BODY, bp, cmdui::TEXT);
				else
				{
					char al[2][128];
					const int an = kit.Wrap(names, cmdui::F_BODY, bp, ir - ix, al, 2);
					for (int i = 0; i < an && fits(small * 2); i++)
						kit.Word(ix, yy += small, al[i], cmdui::F_BODY, bp, cmdui::TEXT, cmdui::AL_LEFT, 0, ir - ix);
				}
				yy += step;
			}
			if (d && (d->nstats || d->nperks))
			{
				cu.Rect(ix, floorf(yy - S(10)), ir - ix, 1, cmdui::LINE, 200);
				yy += S(8);
				for (int s = 0; s < d->nstats && fits(small); s++, yy += small)
					kit.Word(ix, yy, d->stats[s], cmdui::F_BODY_MED, bp, cmdui::GOOD, cmdui::AL_LEFT, 0, ir - ix);
				yy += S(5);
				for (int q = 0; q < d->nperks && q < MS_PERKS && fits(small * 2); q++)
				{
					kit.Word(ix, yy, d->perkName[q], cmdui::F_BODY_BOLD, bp, cmdui::PURPLE, cmdui::AL_LEFT, 0, ir - ix);
					yy += S(24);
					char pl[3][128];
					const int pc = kit.Wrap(d->perkText[q], cmdui::F_BODY, kit.P(20), ir - ix, pl, 3);
					for (int i = 0; i < pc && fits(small); i++, yy += S(24))
						kit.Word(ix, yy, pl[i], cmdui::F_BODY, kit.P(20), cmdui::MUTED);
					yy += S(6);
				}
			}
			const char* desc = (k && k->haveDesc) ? k->desc : "...";
			char dl[8][128];
			nl = kit.Wrap(desc, cmdui::F_BODY_MED, kit.P(20), ir - ix, dl, 8);
			for (int i = 0; i < nl && fits(small); i++, yy += S(24))
				kit.Word(ix, yy, dl[i], cmdui::F_BODY_MED, kit.P(20), cmdui::TEXT);
		}
		else
		{
			char ls[8][128];
			const int nl = kit.Wrap("Click an item to select it. Drag a tile to another cell to move or combine it, or out of the window to drop it.", cmdui::F_BODY_MED, kit.P(21), ir - ix, ls, 8);
			for (int i = 0; i < nl; i++)
				kit.Word(ix, y + S(54.0f + i * 27), ls[i], cmdui::F_BODY_MED, kit.P(21), cmdui::MUTED);
		}
		const char* labels[ACT_BUTTONS] = {"USE", "DROP ONE", "DROP ALL", "SPLIT ...", "SHOW TO ..."};
		for (int i = 0; i < ACT_BUTTONS; i++)
		{
			bool on = sel != nullptr && sel->reserved < sel->n;
			if (i == 3)
				on = on && sel->n >= 2;
			Button(L.act[i], labels[i], on, i == 0);
		}
	}

	// ---- the body's column (MSInv IMPLANTS)
	void DrawFigure()
	{
		static const InvPainter::Part shape[] = {{460, 130, 540, 160}, {320, 0, 680, 130}, {250, 160, 750, 500}, {60, 170, 220, 520}, {780, 170, 940, 520},
			{270, 500, 730, 560}, {280, 560, 470, 1000}, {530, 560, 720, 1000}};
		const IRect f = InvPainter::FigureBox(L.bodyFig);
		if (f.w < 6)
			return;
		auto part = [&](const InvPainter::Part& p, cmdui::Rgb c, int fill, int line, bool glow) {
			const IRect r = InvPainter::PartRect(f, p);
			cmdui::Pt q[8];
			const float cut = fminf(7, (p.x1 - p.x0) * 92 / 3000.0f);
			const int n = kit.Shape(q, (float)r.x, (float)r.y, (float)r.w, (float)r.h, cut, cut, cut, cut);
			if (glow)
				cu.Glow(q, n, c, 90, S(6));
			cu.Poly(q, n, c, fill);
			cu.Outline(q, n, cu.Hair(), c, line);
		};
		for (const InvPainter::Part& p : shape)
			part(p, cmdui::EDGE, 40, 190, false);
		static const int order[IMP_SLOTS] = {0, 2, 3, 6, 4, 5, 1};
		for (int k : order)
		{
			const bool filled = md.SlotFilled(k), hot = k == ui.hoverSlot;
			if (!filled && !hot)
				continue;
			InvPainter::Part parts[2];
			const int n = InvPainter::SlotParts(k, parts);
			const MsTier* t = filled ? md.TierOf(md.SlotKind(k)) : nullptr;
			const cmdui::Rgb c = filled ? (t ? RgbOf(*t) : cmdui::GOOD) : cmdui::PURPLE;
			for (int i = 0; i < n; i++)
			{
				cu.G().Exact(t != nullptr);
				part(parts[i], c, filled ? (k == 1 || k == 4 || k == 5 ? 190 : 120) : 30, 255, true);
				cu.G().Exact(false);
				if (filled && hot)
					part(parts[i], cmdui::PURPLE, 0, 255, false);
			}
		}
	}

	void DrawBody()
	{
		if (!L.bodyOn || L.body.w <= 0)
			return;
		const MsImplants& imp = md.ms.imp;
		const float x = (float)L.body.x, y = (float)L.body.y, w = (float)L.body.w, h = (float)L.body.h;
		kit.Cap(x, y + S(9), "IMPLANTS", x + w);
		kit.Card(x, y + S(24), w, h - S(24), 12);
		DrawFigure();
		for (int k = 0; k < IMP_SLOTS; k++)
		{
			const IRect& r = L.bodySlot[k];
			if (r.w <= 0)
				continue;
			const bool lifted = ui.dragging && ui.dragSlot == k;
			const int kind = lifted ? 0 : md.SlotKind(k), cell = imp.cell[k];
			const bool hot = k == ui.hoverSlot && Free(), chosen = kind && cell >= 0 && cell == ui.selected;
			const MsTier* t = kind ? md.TierOf(kind) : nullptr;
			cmdui::Pt p[8];
			const int n = kit.Shape(p, (float)r.x, (float)r.y, (float)r.w, (float)r.h, 7, 7);
			cu.Poly(p, n, kind ? (hot ? cmdui::RAISED : cmdui::SURFACE) : cmdui::VOIDC, kind ? 215 : 110);
			cu.G().Exact(t && !hot && !chosen);
			cu.Outline(p, n, chosen ? fmaxf(2, S(2)) : cu.Hair(), chosen ? cmdui::ORANGE : (hot ? cmdui::PURPLE : (t ? RgbOf(*t) : (kind ? cmdui::EDGE : cmdui::LINE))), 235);
			cu.G().Exact(false);
			char name[NAME_LEN] = "";
			if (kind)
			{
				md.TileName(kind, MARK_INSTALLED, name, sizeof(name));
				kit.Item(Pic(kind, name, false, 42), r.x + S(26), r.y + r.h / 2.0f, 42);
			}
			else
			{
				cmdui::Pt q[8];
				const int qn = kit.Shape(q, r.x + S(7), r.y + S(11), S(38), S(38), 6, 6);
				cu.Outline(q, qn, cu.Hair(), cmdui::LINE, 255);
			}
			const float tx = r.x + S(53), room = r.R() - S(6) - tx;
			const float cp = kit.P(10, 8);
			const char* slot = cu.TextW(ImplantSlotName(k), cmdui::F_DISPLAY, cp, 0.6f) <= room ? ImplantSlotName(k) : ImplantSlotShort(k);
			kit.Word(tx, r.y + S(18), slot, cmdui::F_DISPLAY, cp, cmdui::MUTED, cmdui::AL_LEFT, 0.6f);
			Tier(t, tx, r.y + S(40), kind ? name : "EMPTY", cmdui::F_BODY, kit.P(18), kind ? cmdui::TEXT : cmdui::FAINT, 0, room);
		}
		char cap[48];
		snprintf(cap, sizeof(cap), "CAPACITY %d / %d", imp.used, imp.capacity);
		const bool over = imp.used > imp.capacity;
		const float e = (float)kit.Word((float)L.bodyCap.x, L.bodyCap.y + L.bodyCap.h / 2.0f, cap, cmdui::F_BODY_BOLD, kit.P(19), over ? cmdui::WARN : cmdui::TEXT);
		if (L.bodyCap.R() - e > S(50) && imp.capacity > 0)
			kit.SegBar(e + S(14), floorf(L.bodyCap.y + L.bodyCap.h / 2.0f - S(4)), L.bodyCap.R() - e - S(14), S(8), (float)imp.used / imp.capacity, over ? cmdui::WARN : cmdui::PURPLE, cmdui::LINE, 6, 2);
		In(L.bodyNote, imp.doctor ? "DRAG AN IMPLANT HERE" : "A DOCTOR INSTALLS IMPLANTS", cmdui::F_BODY, 18, imp.doctor ? cmdui::GOOD : cmdui::MUTED);
	}

	// A word on a small plate in the middle of a grid that has nothing in it
	void Nothing(const IRect& g, const char* s)
	{
		const float w = cu.TextW(s, cmdui::F_BODY_BOLD, kit.P(18)) + S(32), h = S(34), x = g.x + (g.w - w) / 2, y = g.y + (g.h - h) / 2;
		kit.Slab(x, y, w, h, 7, cmdui::BG, 245, &cmdui::EDGE, 255);
		kit.Word(x + w / 2, y + h / 2, s, cmdui::F_BODY_BOLD, kit.P(18), cmdui::MUTED, cmdui::AL_CENTRE);
	}
	void Money(const IRect& r, const char* what, const char* amount, bool lit, bool edit)
	{
		kit.Field((float)r.x, (float)r.y, (float)r.w, (float)r.h, edit ? cmdui::PURPLE : (lit ? cmdui::EDGE : cmdui::LINE));
		const float mid = r.y + r.h / 2.0f;
		float e = (float)kit.Word(r.x + S(14), mid, what, cmdui::F_DISPLAY, kit.P(12, 9), cmdui::MUTED, cmdui::AL_LEFT, 1.4f);
		e = fmaxf(e + S(16), r.x + S(112));
		e = (float)kit.Word(e, mid, amount, cmdui::F_MONO, 24, lit ? cmdui::WARN : cmdui::MUTED, cmdui::AL_LEFT, 0, r.R() - S(10) - e, true);
		if (edit && fmodf(now, 1.0f) < 0.6f)
			cu.Rect(e + S(3), r.y + r.h * 0.22f, fmaxf(2, S(2)), r.h * 0.56f, cmdui::ORANGE, 255);
	}

	void DrawSearch()
	{
		const Search& s = md.search;
		const int used = md.SearchUsed();
		float right;
		const float x = Window(L.swin, L.sx, 2, s.store ? "STORAGE" : "SEARCHING", false, right);
		if (ui.win.rolled[2])
		{
			kit.Word(x + S(20), L.swin.y + S(30), s.name, cmdui::F_BODY, kit.P(21), cmdui::MUTED, cmdui::AL_LEFT, 0, right - x - S(20), true);
			return;
		}
		Read rd[2];
		rd[0].cap = s.store ? "STORAGE" : "SEARCHING";
		rd[0].keep = 9;
		snprintf(rd[0].val, sizeof(rd[0].val), used == 1 ? "1 ITEM" : "%d ITEMS", used);
		if (s.over)
		{
			snprintf(rd[0].sub, sizeof(rd[0].sub), "OVER CAPACITY");
			rd[0].valCol = rd[0].subCol = cmdui::WARN;
		}
		int n = 1;
		if (s.name[0])
		{
			// the name in what room the count leaves
			rd[1].cap = "NAME";
			const float room = L.swin.w - S(52) - kit.ReadW(rd[0], 0) - S(48);
			cu.Fit(rd[1].val, sizeof(rd[1].val), s.name, cmdui::F_MONO, 28, room);
			n = room > S(60) ? 2 : 1;
		}
		Reads(L.swin, rd, n);

		for (int i = L.sfirstRow * L.scols; i < s.cells && i < (L.sfirstRow + L.svisRows) * L.scols; i++)
		{
			const Cell& c = s.theirs[i];
			const bool lifted = ui.dragging && ui.sDragCell == i;
			Tile(L.SCellRect(i), lifted ? 0 : c.kind, c.n, 0, i == ui.sSelected && !lifted, i == ui.sHover && Free(), nullptr, 0, c.attach);
		}
		if (used == 0 && s.cells > 0)
			Nothing(L.sgrid, s.store ? "EMPTY" : "NO ITEMS HERE");
		Bar(L.sscrollUp, L.sscrollDn, L.sfirstRow, L.svisRows, L.stotalRows);

		const Cell* sel = (ui.sSelected >= 0 && ui.sSelected < MAX_CELLS && s.theirs[ui.sSelected].kind != 0) ? &s.theirs[ui.sSelected] : nullptr;
		Button(L.stakeOne, "TAKE ONE", sel != nullptr);
		Button(L.stakeAll, "TAKE ALL", s.takeall ? used > 0 || (s.body && s.money > 0) : sel != nullptr, true);
		Button(L.sclose, "CLOSE", true);
		if (L.smoneyOn)
		{
			char amount[32];
			FormatMoney(amount, sizeof(amount), s.money, md.credits);
			Money(L.smoney, md.credits ? "CREDITS" : "CASH", amount, s.money > 0, false);
			const char* words[3] = {"TAKE 10", "TAKE 100", "TAKE ALL"};
			for (int i = 0; i < 3; i++)
				Button(L.smoneyBtn[i], words[i], s.money > 0, false, 12);
		}
		Status(L.sstatus, sel ? md.KindName(sel->kind) : nullptr, sel ? sel->n : 0);
		const char* search[2] = {"SHIFT-DRAG|takes one", "DOUBLE-CLICK|takes all"};
		const char* store[2] = {"SHIFT-DRAG|moves one", "DOUBLE-CLICK|takes all"};
		kit.Foot((float)L.shint.x, (float)L.shint.y, (float)L.shint.w, (float)L.shint.h, (float)L.shint.R(), s.store ? store : search, 2);
	}

	void DrawCraft()
	{
		const Craft& c = md.craft;
		char title[NAME_LEN];
		int k = 0;
		for (; c.name[k] && k < NAME_LEN - 1; k++)
			title[k] = (char)toupper((unsigned char)c.name[k]);
		title[k] = 0;
		float hr;
		const float hx = Window(L.cwin, L.cx, 3, title, false, hr);
		const bool working = c.workTo > c.workFrom && now < c.workTo;
		if (ui.win.rolled[3])
		{
			char line[48];
			if (working)
				snprintf(line, sizeof(line), "%d S", (int)(c.workTo - now) + 1);
			else
				snprintf(line, sizeof(line), "LEVEL %d", c.level);
			if (working || c.level >= 0)
				kit.Word(hx + S(20), L.cwin.y + S(30), line, cmdui::F_BODY, kit.P(21), cmdui::MUTED, cmdui::AL_LEFT, 0, hr - hx - S(20), true);
			return;
		}
		if (c.level >= 0)
		{
			Read r;
			r.cap = "CRAFTING";
			snprintf(r.val, sizeof(r.val), "%d", c.level);
			snprintf(r.sub, sizeof(r.sub), "(%d%%)", c.levelPct);
			r.bar = c.levelPct / 100.0f;
			r.barCol = cmdui::PURPLE;
			Reads(L.cwin, &r, 1);
		}
		else
			Reads(L.cwin, nullptr, 0);

		// the tiles
		const int over = L.CraftAt(ui.mx, ui.my);
		for (int i = 0; i < CRAFT_CELLS; i++)
		{
			const bool lifted = ui.dragging && ui.dragCraft == i;
			Tile(L.CraftRect(i), lifted ? 0 : c.grid[i].kind, c.grid[i].n, 0, false, i == over && Free() && !working, nullptr, 0, 0, 48);
		}
		if (md.CraftUsed() == 0)
			Nothing(L.cgrid, "PUT THINGS HERE");

		// the arrow and what they make
		const cmdui::Rgb ac = c.match ? (c.why[0] ? cmdui::WARN : cmdui::GOOD) : cmdui::FAINT;
		{
			const float ax = (float)L.carrow.x, ay = L.carrow.y + L.carrow.h / 2.0f;
			cu.Rect(ax, ay - S(2), S(22), S(4), ac, 255);
			const cmdui::Pt t[3] = {{ax + S(20), ay - S(9)}, {ax + S(34), ay}, {ax + S(20), ay + S(9)}};
			cu.Poly(t, 3, ac, 255);
		}
		{
			const IRect& o = L.cout;
			cmdui::Pt p[8];
			const int n = kit.Shape(p, (float)o.x, (float)o.y, (float)o.w, (float)o.h, 9, 9);
			if (c.match)
			{
				Tile(o, c.outKind, c.outN, 0, false, false, nullptr, 0, 0, 58, 1);
				cu.Glow(p, n, ac, 70, S(7));
				cu.Grad(o.x + 1.0f, o.y + S(9), o.w - 2.0f, S(50), ac, 30, ac, 0);
				cu.Outline(p, n, fmaxf(cu.Hair(), S(1.6f)), ac, 255);
				if (!c.outKind)
					In(o, "EFFECT", cmdui::F_DISPLAY, 13, cmdui::TEXT, cmdui::AL_CENTRE, S(4), 1);
			}
			else
			{
				cu.Poly(p, n, cmdui::VOIDC, 110);
				cu.Outline(p, n, cu.Hair(), cmdui::LINE, 200);
			}
		}
		const float left = (float)L.cinfo.x, right = L.cwin.R() - S(22);
		if (c.match)
		{
			const float bx = L.cout.R() + S(12);
			char ls[3][128], line[48];
			const float np = kit.P(22);
			const int nl = kit.Wrap(c.what, cmdui::F_BODY_BOLD, np, right - bx, ls, 2);
			float y = L.cout.y + S(14);
			for (int i = 0; i < nl; i++, y += S(25))
				kit.Word(bx, y, ls[i], cmdui::F_BODY_BOLD, np, cmdui::TEXT, cmdui::AL_LEFT, 0, right - bx, true);
			snprintf(line, sizeof(line), "ENOUGH FOR %d", c.times);
			kit.Word(bx, y + S(2), line, cmdui::F_BODY, kit.P(18), c.times > 0 ? cmdui::MUTED : cmdui::WARN, cmdui::AL_LEFT, 0, right - bx);

			// what is said of it, a row each
			struct Said
			{
				const char* label;
				char value[48];
				cmdui::Rgb c;
			} said[10];
			int ns = 0;
			auto row = [&](const char* label, const char* value, cmdui::Rgb vc) {
				if (ns >= 10)
					return;
				said[ns].label = label;
				snprintf(said[ns].value, sizeof(said[ns].value), "%s", value);
				said[ns++].c = vc;
			};
			char v[48];
			for (const char* p = c.effect; *p;)
			{
				const char* end = strstr(p, ", ");
				const int len = end ? (int)(end - p) : (int)strlen(p);
				snprintf(v, sizeof(v), "%.*s", len, p);
				if (!strncmp(v, "CONDITION ", 10))
					row("CONDITION", v + 10, cmdui::GOOD);
				else
					row(p == c.effect && !strpbrk(v, "+-") ? "GRADE" : "EFFECT", v, cmdui::GOOD);
				p = end ? end + 2 : p + len;
			}
			snprintf(v, sizeof(v), "%d S", c.secs);
			row("TIME", v, cmdui::TEXT);
			snprintf(v, sizeof(v), "%d%%", c.chance);
			row("SUCCEEDS", v, c.chance >= 100 ? cmdui::GOOD : (c.chance < 50 ? cmdui::BAD : cmdui::TEXT));
			if (c.needLevel > 0)
			{
				snprintf(v, sizeof(v), "LEVEL %d", c.needLevel);
				row("NEEDS", v, c.level >= c.needLevel ? cmdui::TEXT : cmdui::BAD);
			}
			if (c.price > 0)
			{
				FormatMoney(v, sizeof(v), c.price, md.credits);
				row("COSTS", v, md.wallet >= c.price ? cmdui::TEXT : cmdui::BAD);
			}
			// as far apart as the room allows; a value too long for its line is set smaller
			float step = ns > 0 ? L.cinfo.h / (float)ns : 0;
			step = step > S(31) ? S(31) : step;
			const float lp = kit.P(step < S(26) ? 17.0f : 19.0f);
			float yy = L.cinfo.y + step / 2;
			for (int i = 0; i < ns; i++, yy += step)
			{
				const float e = (float)kit.Word(left, yy, said[i].label, cmdui::F_BODY, lp, cmdui::MUTED, cmdui::AL_LEFT, 1);
				float vp = lp;
				while (vp * cu.Scale() > 10 && cu.TextW(said[i].value, cmdui::F_BODY_BOLD, vp) > right - e - S(10))
					vp -= 1;
				kit.Word(right, yy, said[i].value, cmdui::F_BODY_BOLD, vp, said[i].c, cmdui::AL_RIGHT);
				cu.Rect(left, floorf(yy + step / 2 - 1), right - left, 1, cmdui::LINE, 200);
			}
		}
		else
		{
			char ls[4][128];
			const int nl = kit.Wrap(md.CraftUsed() ? "These things make nothing together." : "Pick a recipe below, or try things out on the tiles.", cmdui::F_BODY, kit.P(20), right - left, ls, 4);
			for (int i = 0; i < nl; i++)
				kit.Word(left, L.cinfo.y + S(14.0f + i * 25), ls[i], cmdui::F_BODY, kit.P(20), cmdui::MUTED);
		}

		// the bar of the work
		const bool warn = !working && c.match && c.why[0];
		kit.Field((float)L.cbar.x, (float)L.cbar.y, (float)L.cbar.w, (float)L.cbar.h, warn ? cmdui::WARN : cmdui::LINE);
		if (working)
		{
			float part = (now - c.workFrom) / (c.workTo - c.workFrom);
			part = part < 0 ? 0 : (part > 1 ? 1 : part);
			const float w = floorf((L.cbar.w - 2) * part);
			cmdui::Pt p[8];
			const int n = kit.Shape(p, L.cbar.x + 1.0f, L.cbar.y + 1.0f, fmaxf(w, S(7)), L.cbar.h - 2.0f, 6, 0);
			cu.Poly(p, n, cmdui::GOOD, 105);
			cu.Rect(L.cbar.x + fmaxf(w, S(7)) - 1, L.cbar.y + 1.0f, fmaxf(2, S(2)), L.cbar.h - 2.0f, cmdui::GOOD, 255);
			char line[96];
			if (c.workLeft > 1)
				snprintf(line, sizeof(line), "MAKING %s   %d LEFT   %d S", c.what, c.workLeft, (int)(c.workTo - now) + 1);
			else
				snprintf(line, sizeof(line), "MAKING %s   %d S", c.what, (int)(c.workTo - now) + 1);
			In(L.cbar, line, cmdui::F_BODY_BOLD, 19, cmdui::TEXT, cmdui::AL_CENTRE, S(8));
		}
		else if (warn)
			In(L.cbar, c.why, cmdui::F_BODY_BOLD, 19, cmdui::WARN, cmdui::AL_CENTRE, S(8));

		const bool can = c.match && !c.why[0] && c.times > 0 && !working;
		char all[24];
		snprintf(all, sizeof(all), c.times > 1 ? "CRAFT ALL (%d)" : "CRAFT ALL", c.times);
		Button(L.cone, working ? "STOP" : "CRAFT ONE", can || working, true);
		Button(L.call, all, can && c.times > 1);
		Button(L.cclear, "CLEAR", md.CraftUsed() > 0 && !working);

		// the recipes
		int ready = 0;
		for (int i = 0; i < c.nrecipes; i++)
			ready += c.recipes[i].state == CR_READY;
		char head[48];
		snprintf(head, sizeof(head), "%d OF %d READY", ready, c.nrecipes);
		kit.Cap((float)L.chead.x, L.chead.y + L.chead.h / 2.0f, "RECIPES", right, head);
		const int on = L.RecipeAt(ui.mx, ui.my, c.nrecipes);
		for (int i = L.cfirstRow; i < c.nrecipes && i < L.cfirstRow + L.cvisRows; i++)
		{
			const CraftRecipe& e = c.recipes[i];
			const IRect r = L.RecipeRect(i);
			const float mid = r.y + r.h / 2.0f;
			if (i == ui.cSelected || (i == on && Free()))
			{
				cmdui::Pt p[8];
				const int n = kit.Shape(p, (float)r.x, (float)r.y, (float)r.w, (float)r.h, 5, 5);
				cu.Poly(p, n, cmdui::RAISED, i == ui.cSelected ? 255 : 150);
				if (i == ui.cSelected)
					cu.Rect((float)r.x, r.y + S(4), S(3), r.h - S(8), cmdui::ORANGE, 255);
			}
			const cmdui::Rgb dot = e.state == CR_READY ? cmdui::GOOD : e.state == CR_LEVEL ? cmdui::BAD : cmdui::PURPLE;
			cu.Rect(floorf(r.x + S(12)), floorf(mid - S(4)), fmaxf(4, S(8)), fmaxf(4, S(8)), dot, 255);
			const char* need = e.state == CR_READY ? "READY" : e.need;
			const float np = kit.P(18), ex = r.R() - S(6);
			if (e.state != CR_READY && cu.TextW(need, cmdui::F_BODY_BOLD, np) > r.w * 0.58f)
				need = e.state == CR_LEVEL ? "LEVEL TOO LOW" : "MISSING";
			kit.Word(ex, mid, need, cmdui::F_BODY_BOLD, np, e.state == CR_READY ? cmdui::GOOD : e.state == CR_LEVEL ? cmdui::BAD : cmdui::MUTED, cmdui::AL_RIGHT);
			kit.Word(r.x + S(32), mid, e.name, e.state == CR_READY ? cmdui::F_BODY_BOLD : cmdui::F_BODY, kit.P(20), e.state == CR_READY ? cmdui::TEXT : cmdui::MUTED, cmdui::AL_LEFT, 0,
				ex - cu.TextW(need, cmdui::F_BODY_BOLD, np) - S(14) - r.x - S(32));
		}
		Bar(L.cscrollUp, L.cscrollDn, L.cfirstRow, L.cvisRows, c.nrecipes);
		Status(L.cstatus, nullptr, 0);
		const char* hints[2] = {"CLICK A RECIPE|lays it out", "CLICK A TILE|takes it back"};
		kit.Foot((float)L.chint.x, (float)L.chint.y, (float)L.chint.w, (float)L.chint.h, (float)L.chint.R(), hints, 2);
	}

	void DrawTrade()
	{
		const Trade& t = md.trade;
		float right;
		const float x = Window(L.twin, L.tx, 1, "EXCHANGE OF GOODS", false, right);
		char with[64];
		snprintf(with, sizeof(with), "WITH %s", t.partner);
		for (char* p = with; *p; p++)
			*p = (char)toupper((unsigned char)*p);
		kit.Chip(x + S(22), (float)L.twin.y, with, cmdui::SIDE1, right);
		if (ui.win.rolled[1])
			return;
		const char* what = t.credits ? "CREDITS" : "CASH";
		for (int side = 0; side < 2; side++)
		{
			const IRect& g = side ? L.offerTheirs : L.offerMine;
			const bool sealed = side ? t.theirSealed : t.mySealed;
			kit.Cap((float)g.x, g.y - S(17), side ? "THEIR OFFER" : "YOUR OFFER", (float)g.R());
			cmdui::Pt p[8];
			const int n = kit.Shape(p, g.x - S(8), g.y - S(8), g.w + S(16), g.h + S(16), 10, 10);
			cu.Poly(p, n, cmdui::VOIDC, 130);
			cu.Outline(p, n, cu.Hair(), sealed ? cmdui::GOOD : cmdui::LINE, 255);
			for (int i = 0; i < t.cells && i < OFFER_CELLS; i++)
			{
				const Offer& o = side == 0 ? t.mine[i] : t.theirs[i];
				const bool lifted = side == 0 && ui.dragging && ui.dragOffer == i;
				Tile(L.OfferRect(side, i), lifted ? 0 : o.kind, o.n, 0, false, side == 0 && Free() && i == L.OfferAt(0, ui.mx, ui.my, t.cells), o.name);
			}
			char amount[32];
			const bool edit = side == 0 && ui.editMoney;
			if (edit)
				snprintf(amount, sizeof(amount), "%s", ui.moneyText);
			else
				FormatMoney(amount, sizeof(amount), side ? t.theirMoney : t.myMoney, t.credits);
			Money(side ? L.theirMoney : L.myMoney, what, amount, edit || (side ? t.theirMoney : t.myMoney) > 0, edit);

			const IRect& r = side ? L.theirSeal : L.mySeal;
			char seal[64];
			snprintf(seal, sizeof(seal), "%s: %s", side ? t.partner : "YOU", sealed ? "SEALED" : "NOT SEALED");
			const int q = kit.Shape(p, (float)r.x, (float)r.y, (float)r.w, (float)r.h, 7, 7);
			cu.Poly(p, q, sealed ? cmdui::GOOD : cmdui::VOIDC, sealed ? 34 : 160);
			cu.Outline(p, q, cu.Hair(), sealed ? cmdui::GOOD : cmdui::LINE, 220);
			char fit[64];
			cu.Fit(fit, sizeof(fit), seal, cmdui::F_BODY_BOLD, kit.P(20), r.w - S(50));
			const float w = cu.TextW(fit, cmdui::F_BODY_BOLD, kit.P(20)) + S(28), ix = r.x + (r.w - w) / 2;
			const cmdui::Rgb sc = sealed ? cmdui::GOOD : cmdui::MUTED;
			cu.Icon(sealed ? "lock" : "clock", ix, r.y + r.h / 2.0f - S(10), S(20), sc);
			kit.Word(ix + S(28), r.y + r.h / 2.0f, fit, cmdui::F_BODY_BOLD, kit.P(20), sc);
		}
		// the two arrows between the offers
		{
			const float cx = (L.offerMine.R() + L.offerTheirs.x) / 2.0f, cy = L.offerMine.y + L.offerMine.h / 2.0f, a = S(9), b = S(4), w = fmaxf(1.5f, S(2));
			for (int i = 0; i < 2; i++)
			{
				const float y = cy + (i ? b : -b), d = i ? -1.0f : 1.0f;
				cu.Line(cx - a, y, cx + a, y, w, cmdui::ORANGE, 255);
				const cmdui::Pt h[3] = {{cx + d * (a - S(4)), y - S(4)}, {cx + d * a, y}, {cx + d * (a - S(4)), y + S(4)}};
				cu.Stroke(h, 3, w, cmdui::ORANGE, 255);
			}
		}
		const char* quick[4] = {"+10", "+100", "ALL", "0"};
		for (int i = 0; i < 4; i++)
			Button(L.quick[i], quick[i], true, false, 12);

		const float wait = t.lockUntil - now;
		const bool canSeal = !t.mySealed && wait <= 0.0f;
		char label[48];
		if (t.mySealed)
			snprintf(label, sizeof(label), "SEALED - CLICK TO UNSEAL");
		else if (wait > 0.0f)
			snprintf(label, sizeof(label), "SEAL EXCHANGE (%.1f)", wait);
		else
			snprintf(label, sizeof(label), "SEAL EXCHANGE");
		Button(L.sealBtn, label, canSeal || t.mySealed, canSeal, 15, "lock");
		Button(L.withdrawBtn, "WITHDRAW", true, false, 14);
		In(L.tstatus, "Any change breaks both seals; the seal waits 3 s after a change", cmdui::F_BODY, 20, cmdui::MUTED, cmdui::AL_CENTRE, S(4));
	}

	void DrawPopup()
	{
		if (ui.popup == POP_NONE)
			return;
		const InvMetrics& m = L.m;
		const IRect& p = ui.popupRect;
		kit.Pop((float)p.x, (float)p.y, (float)p.w, (float)p.h);
		auto line = [&](int i) { return IRect(p.x + 4, p.y + m.popTop + i * m.popLine, p.w - 8, m.popLine); };
		if (ui.popup == POP_CONTEXT)
		{
			for (int i = 0; i < ui.popupCount; i++)
			{
				char word[24];
				snprintf(word, sizeof(word), "%s", ItemText(ui.popupItems[i]));
				ArpKit::Sentence(word);
				const IRect r = line(i);
				kit.PopLine((float)r.x, (float)r.y, (float)r.w, (float)r.h, word, i == ui.popupHover);
			}
		}
		else if (ui.popup == POP_PLAYERS)
		{
			if (ui.nearCount == 0)
			{
				const IRect r = line(0);
				kit.PopLine((float)r.x, (float)r.y, (float)r.w, (float)r.h, "No player near", false, cmdui::MUTED);
			}
			for (int i = 0; i < ui.nearCount; i++)
			{
				const IRect r = line(i);
				kit.PopLine((float)r.x, (float)r.y, (float)r.w, (float)r.h, ui.near[i].name, i == ui.popupHover);
			}
			kit.Word(p.x + 4 + S(18), p.B() - S(24), "SHOW TO:", cmdui::F_BODY_BOLD, kit.P(18), cmdui::PURPLE);
		}
		else if (ui.popup == POP_SPLIT)
		{
			char head[64];
			const int kind = ui.popupTheirs ? md.search.theirs[ui.popupCell].kind : md.cells[ui.popupCell].kind;
			snprintf(head, sizeof(head), "%s %s", ui.popupTheirs ? "TAKE" : "SPLIT", md.KindName(kind));
			kit.Word(p.x + S(18), p.y + S(24), head, cmdui::F_BODY_BOLD, kit.P(20), cmdui::TEXT, cmdui::AL_LEFT, 0, p.w - S(30), true);
			const IRect a = ui.SplitMinus(), b = ui.SplitPlus(), ok = ui.SplitOk(), no = ui.SplitCancel();
			kit.Stepper((float)a.x, (float)a.y, (float)(b.R() - a.x), (float)a.h, ui.splitText, true, a.Has(ui.mx, ui.my), b.Has(ui.mx, ui.my), (float)a.w);
			kit.Btn((float)ok.x, (float)ok.y, (float)ok.w, (float)ok.h, "OK", true, ok.Has(ui.mx, ui.my), true);
			kit.Btn((float)no.x, (float)no.y, (float)no.w, (float)no.h, "CANCEL", true, no.Has(ui.mx, ui.my));
		}
	}

	void DrawDrag()
	{
		if (!ui.dragging)
			return;
		const InvMetrics& m = L.m;
		auto aim = [&](const IRect& r, float cut = 8) { kit.Aim((float)r.x, (float)r.y, (float)r.w, (float)r.h, cmdui::GOOD, cut); };
		const IRect at(ui.mx - m.tile / 2, ui.my - m.tileH / 2, m.tile, m.tileH);
		const char* word = nullptr;
		cmdui::Rgb wc = cmdui::GOOD;
		int kind = 0, n = 0, marks = 0, attach = 0;
		IRect tile = at;
		if (ui.dragSlot >= 0 && ui.dragSlot < IMP_SLOTS)
		{
			kind = md.SlotKind(ui.dragSlot);
			n = 1;
			marks = MARK_INSTALLED;
			if (L.grid.Has(ui.mx, ui.my))
			{
				aim(L.grid);
				word = "REMOVE";
			}
		}
		else if (ui.sDragCell >= 0 && ui.sDragCell < MAX_CELLS)
		{
			const Cell& c = md.search.theirs[ui.sDragCell];
			kind = c.kind, n = c.n, attach = c.attach;
			if (L.win.Has(ui.mx, ui.my))
			{
				aim(L.win, 16);
				word = ui.shift ? "TAKE ONE" : "TAKE";
			}
		}
		else if (ui.dragCraft >= 0)
		{
			const Cell& c = md.craft.grid[ui.dragCraft];
			const int to = L.CraftAt(ui.mx, ui.my);
			if (to >= 0 && to != ui.dragCraft)
				aim(L.CraftRect(to));
			kind = c.kind, n = c.n;
			tile = IRect(ui.mx - m.craftTile / 2, ui.my - m.craftTileH / 2, m.craftTile, m.craftTileH);
			if (to < 0)
			{
				word = ui.shift ? "ONE BACK" : "BACK";
				wc = cmdui::WARN;
			}
		}
		else if (ui.dragCell >= 0)
		{
			const Cell& c = md.cells[ui.dragCell];
			kind = c.kind, n = c.n, marks = c.marks, attach = c.attach;
			const int target = L.CellAt(ui.mx, ui.my, md.slots);
			if (L.bodyOn && L.body.Has(ui.mx, ui.my))
			{
				if (md.ms.imp.doctor && md.SlotOfCell(ui.dragCell) < 0)
				{
					aim(IRect(L.body.x, L.body.y + (int)S(24), L.body.w, L.body.h - (int)S(24)), 12);
					word = "INSTALL";
				}
				else if (!md.ms.imp.doctor)
				{
					word = "A DOCTOR INSTALLS IMPLANTS";
					wc = cmdui::WARN;
				}
			}
			else if (target >= 0 && target != ui.dragCell)
				aim(L.CellRect(target));
			else if (L.trade && L.offerMine.Has(ui.mx, ui.my))
				aim(IRect(L.offerMine.x - (int)S(8), L.offerMine.y - (int)S(8), L.offerMine.w + (int)S(16), L.offerMine.h + (int)S(16)), 10);
			else if (L.search && md.search.store && L.swin.Has(ui.mx, ui.my))
			{
				aim(L.swin, 16);
				word = ui.shift ? "PUT ONE" : "PUT IN";
			}
			else if (L.craft && L.cwin.Has(ui.mx, ui.my))
			{
				const int to = L.CraftAt(ui.mx, ui.my);
				aim(to >= 0 ? L.CraftRect(to) : L.cgrid);
			}
			else if (!L.win.Has(ui.mx, ui.my) && !(L.trade && L.twin.Has(ui.mx, ui.my)) && !(L.search && L.swin.Has(ui.mx, ui.my)))
			{
				word = ui.shift ? "DROP ONE" : "DROP";
				wc = cmdui::BAD;
			}
		}
		else if (ui.dragOffer >= 0)
		{
			kind = md.trade.mine[ui.dragOffer].kind;
			n = md.trade.mine[ui.dragOffer].n;
		}
		if (kind == 0)
			return;
		Tile(tile, kind, n, 0, true, false, nullptr, marks, attach, ui.dragCraft >= 0 ? 48.0f : 64.0f);
		if (word)
		{
			// at the tile's right, or at its left where the screen ends
			const float px = kit.P(20), w = cu.TextW(word, cmdui::F_BODY_BOLD, px) + S(20), h = S(28);
			float x = tile.R() + S(8);
			if (x + w > L.sw - 4)
				x = tile.x - S(8) - w;
			kit.Slab(x, ui.my - h / 2, w, h, 6, cmdui::VOIDC, 230, &wc, 220);
			kit.Word(x + w / 2, (float)ui.my, word, cmdui::F_BODY_BOLD, px, wc, cmdui::AL_CENTRE);
		}
	}

	void DrawInvite()
	{
		const Trade& t = md.trade;
		if (!t.invite || t.open || now > t.inviteUntil)
			return;
		const IRect& r = L.invite;
		kit.Panel((float)r.x, (float)r.y, (float)r.w, (float)r.h, 14);
		char head[96], sub[96];
		snprintf(head, sizeof(head), "%s OFFERS YOU AN EXCHANGE", t.inviter);
		for (char* p = head; *p; p++)
			*p = (char)toupper((unsigned char)*p);
		In(IRect(r.x, r.y + (int)S(14), r.w, (int)S(30)), head, cmdui::F_BODY_BOLD, 24, cmdui::TEXT, cmdui::AL_CENTRE, S(20));
		snprintf(sub, sizeof(sub), md.open ? "Click ACCEPT, or press E at them. The offer lapses in %d s" : "Press E at them to accept. The offer lapses in %d s", (int)(t.inviteUntil - now) + 1);
		In(IRect(r.x, r.y + (int)S(48), r.w, (int)S(26)), sub, cmdui::F_BODY, 20, cmdui::MUTED, cmdui::AL_CENTRE, S(16));
		kit.Btn((float)L.accept.x, (float)L.accept.y, (float)L.accept.w, (float)L.accept.h, "ACCEPT", md.open, L.accept.Has(ui.mx, ui.my), true);
		kit.Btn((float)L.decline.x, (float)L.decline.y, (float)L.decline.w, (float)L.decline.h, "DECLINE", md.open, L.decline.Has(ui.mx, ui.my));
	}

	void DrawResult()
	{
		const Trade& t = md.trade;
		if (!t.result || now > t.resultUntil)
			return;
		const cmdui::Rgb c = t.reason == TC_DONE ? cmdui::GOOD : cmdui::BAD;
		char lines[3][128];
		int nl = 0;
		char buf[SUMMARY_LEN];
		snprintf(buf, sizeof(buf), "%s", t.summary);
		for (char* p = buf; p && *p && nl < 3;)
		{
			char* bar = strchr(p, '|');
			if (bar)
				*bar = 0;
			snprintf(lines[nl++], sizeof(lines[0]), "%s", p);
			p = bar ? bar + 1 : nullptr;
		}
		float w = S(620);
		const float px = kit.P(21), hp = kit.P(18, 11);
		for (int i = 0; i < nl; i++)
			w = fmaxf(w, cu.TextW(lines[i], cmdui::F_BODY_MED, px) + S(60));
		w = fmaxf(w, cu.TextW(CloseReasonText(t.reason), cmdui::F_DISPLAY, hp, 2) + S(80));
		w = fminf(w, L.sw - S(24));
		const float h = S(64.0f + (nl ? 14 + nl * 30 : 0)), x = floorf((L.sw - w) / 2), y = floorf((L.sh - h) / 2 - S(20));
		kit.Slab(x, y, w, h, 14, cmdui::VOIDC, 240, &c, 255);
		kit.SlabGlow(x, y, w, h, 14, c, 60, 10);
		kit.Word(x + w / 2, y + S(32), CloseReasonText(t.reason), cmdui::F_DISPLAY, hp, c, cmdui::AL_CENTRE, 2, w - S(30), true);
		if (nl)
			cu.Rect(x + S(24), floorf(y + S(58)), w - S(48), 1, c, 90);
		for (int i = 0; i < nl; i++)
			kit.Word(x + w / 2, y + S(80.0f + i * 30), lines[i], cmdui::F_BODY_MED, px, cmdui::TEXT, cmdui::AL_CENTRE, 0, w - S(30), true);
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
		DrawResult();
	}
};
} // namespace arpinv
// ---- end H9 ARP inventory, the new look ------------------------------------------------------------------------------------------------------
