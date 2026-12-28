// ---- H9 ARP shop window: the message, the layout and the rules --------------------------------------------------------------------------------
// Buying and selling at an Apollo RP salesman in one window (cl_h9_arp_ui 1). The server (ARP_NPCs, arp_h9_shop_window) sends the message H9Shop
// to a game whose userinfo key _h9shop is 1 and takes the commands "h9shop ..."; whatever is asked for there is decided there: the goods, the
// prices, the money, the room, the distance. The form of the message stands at the head of ARP_NPCs.sma's section "the shop window".
// The player's own things are the inventory window's model (h9_arpinv_model.h): h9_arpshop.cpp has the server send it.
// Pure, as the inventory's model: tests\test_arpshop.cpp reads messages with it and clicks.
#pragma once

#include "h9_arpinv_ui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

namespace arpshop
{
using arpinv::IRect;
using arpinv::NAME_LEN;

enum Op
{
	OP_OPEN = 1,
	OP_GOODS,
	OP_OFFERS,
	OP_EXTRAS,
	OP_ANSWER,
	OP_CLOSE,
	OP_QUOTE,
	OP_MONEY,
	OP_CLINIC // byte on, long what one implant costs: the doctor's implant window (h9_arpclinic_v2.h) in the shop's place, or the shop again
};
enum ShopKind
{
	SHOP_PLAIN = 0,
	SHOP_DOCTOR,
	SHOP_GUNS
};
enum RowFlags
{
	RF_LIST = 3,     // of the goods: 0 none, 1 Permitted, 2 Restricted, 3 Licenses
	RF_HIGH = 4,     // the price is high, or low
	RF_LOW = 8,
	RF_LICENSE = 16, // of the goods: the player has not the licence for it
	RF_WORN = 16,    // of the player's things: a worn one
	RF_BENCH = 32    // one that was made at a bench
};
const int EXTRA_ROB = 1; // the row that stands with the tabs; the others have their buttons under the goods

const int GOODS_MAX = 250;
const int OFFERS_MAX = 128;
const int EXTRAS_MAX = 7;
const int THINGS_MAX = 200;
const int BUY_MOST = 100, SELL_MOST = 1000; // in one order
const int ANSWER_LEN = 160;
const float ANSWER_TIME = 7.0f;             // seconds the server's last answer is shown

struct Good
{
	int item, flags;
	int price;  // of one purchase, with the tax
	int pieces; // that one purchase gives
	int weight; // of one purchase, in 10 g
	char name[NAME_LEN];
};
struct OfferRow
{
	int item, have;
	int pay; // for one, after the tax
	int flags;
};
struct Extra
{
	int id, price;
	char label[32];
};
// What so many of something cost, or bring, now
struct Quote
{
	bool valid;
	bool sell;
	int what, n; // the row that is bought, or the item that is sold
	int sum;
	int most;    // how many it can be now
};

struct Shop
{
	bool open;
	int kind;
	bool buys;    // he buys from players
	bool credits; // the money has the credit sign
	int tax;      // per cent, 0 none
	int wallet;
	bool clinic;  // the implants are shown (h9_arpclinic_v2.h)
	int fee;      // what the doctor asks for one
	char who[NAME_LEN];
	int ngoods, noffers, nextras;
	Good goods[GOODS_MAX];
	OfferRow offers[OFFERS_MAX];
	Extra extras[EXTRAS_MAX];
	Quote quote;
	char answer[ANSWER_LEN];
	bool done;       // the answer says it was done
	float answerAt;
	int msgs, bad, lastOp;

	enum Event
	{
		EV_NONE,
		EV_OPEN,
		EV_LISTS,
		EV_ANSWER,
		EV_CLOSE,
		EV_CLINIC
	};

	Shop() { Clear(); }
	void Clear()
	{
		memset(this, 0, sizeof(*this));
		answerAt = -1000;
	}

	const OfferRow* OfferFor(int item) const
	{
		for (int i = 0; i < noffers; i++)
			if (offers[i].item == item)
				return &offers[i];
		return nullptr;
	}
	const Good* GoodFor(int item) const
	{
		for (int i = 0; i < ngoods; i++)
			if (goods[i].item == item)
				return &goods[i];
		return nullptr;
	}
	const Extra* ExtraFor(int id) const
	{
		for (int i = 0; i < nextras; i++)
			if (extras[i].id == id)
				return &extras[i];
		return nullptr;
	}

	// A part of a list has come: how many rows there are now. The rows of the last list stand until the last part is here, so nothing flickers
	static int Rows(int now, int first, int count, int all, int most)
	{
		all = all > most ? most : all;
		const int got = first + count;
		return got >= all ? all : (now < got ? got : now);
	}

	Event OnMessage(const void* buf, int size, float now)
	{
		arpinv::Reader r(buf, size);
		msgs++;
		const int op = r.Byte();
		lastOp = op;
		switch (op)
		{
		case OP_OPEN:
		{
			const int version = r.Byte(), k = r.Byte(), fl = r.Byte(), tx = r.Byte(), w = r.Long();
			char nm[NAME_LEN];
			r.String(nm, sizeof(nm));
			if (!r.ok || version != 1)
				break;
			const int m = msgs, b = bad;
			Clear();
			msgs = m, bad = b, lastOp = op;
			open = true;
			kind = k;
			buys = (fl & 1) != 0;
			credits = (fl & 2) != 0;
			tax = tx > 100 ? 100 : tx;
			wallet = w < 0 ? 0 : w;
			memcpy(who, nm, sizeof(who));
			return EV_OPEN;
		}
		case OP_GOODS:
		{
			const int first = r.Byte(), count = r.Byte(), all = r.Byte();
			for (int i = first; i < first + count && r.ok; i++)
			{
				Good g;
				g.item = r.Short();
				g.flags = r.Byte();
				g.price = r.Long();
				g.pieces = r.Byte();
				g.weight = r.Short();
				r.String(g.name, sizeof(g.name));
				if (!r.ok || i >= GOODS_MAX)
					break;
				g.price = g.price < 0 ? 0 : g.price;
				g.pieces = g.pieces < 1 ? 1 : g.pieces;
				goods[i] = g;
			}
			if (!open)
				return EV_NONE;
			if (!r.ok)
				break;
			ngoods = Rows(ngoods, first, count, all, GOODS_MAX);
			quote.valid = false; // the prices may be others now
			return EV_LISTS;
		}
		case OP_OFFERS:
		{
			const int first = r.Byte(), count = r.Byte(), all = r.Byte();
			for (int i = first; i < first + count && r.ok; i++)
			{
				OfferRow o;
				o.item = r.Short();
				o.have = r.Short();
				o.pay = r.Long();
				o.flags = r.Byte();
				if (!r.ok || i >= OFFERS_MAX)
					break;
				o.pay = o.pay < 0 ? 0 : o.pay;
				offers[i] = o;
			}
			if (!open)
				return EV_NONE;
			if (!r.ok)
				break;
			noffers = Rows(noffers, first, count, all, OFFERS_MAX);
			quote.valid = false;
			return EV_LISTS;
		}
		case OP_EXTRAS:
		{
			const int count = r.Byte();
			Extra e[EXTRAS_MAX];
			int n = 0;
			for (int i = 0; i < count && r.ok; i++)
			{
				Extra x;
				x.id = r.Byte();
				x.price = r.Long();
				r.String(x.label, sizeof(x.label));
				if (r.ok && n < EXTRAS_MAX)
					e[n++] = x;
			}
			if (!open)
				return EV_NONE;
			if (!r.ok)
				break;
			memcpy(extras, e, sizeof(Extra) * n);
			nextras = n;
			return EV_LISTS;
		}
		case OP_ANSWER:
		{
			const bool ok = r.Byte() != 0;
			const int w = r.Long();
			char text[ANSWER_LEN];
			r.String(text, sizeof(text));
			if (!open)
				return EV_NONE;
			if (!r.ok)
				break;
			done = ok;
			wallet = w < 0 ? 0 : w;
			memcpy(answer, text, sizeof(answer));
			answerAt = now;
			quote.valid = false;
			return EV_ANSWER;
		}
		case OP_CLOSE:
		{
			const bool was = open;
			open = false;
			return was ? EV_CLOSE : EV_NONE;
		}
		case OP_QUOTE:
		{
			Quote q;
			q.sell = r.Byte() != 0;
			q.what = r.Short();
			q.n = r.Short();
			q.sum = r.Long();
			q.most = r.Short();
			q.valid = true;
			if (!open)
				return EV_NONE;
			if (!r.ok)
				break;
			q.most = q.most < 0 ? 0 : q.most;
			quote = q;
			return EV_NONE;
		}
		case OP_MONEY:
		{
			const int w = r.Long();
			if (!open)
				return EV_NONE;
			if (!r.ok)
				break;
			wallet = w < 0 ? 0 : w;
			return EV_NONE;
		}
		case OP_CLINIC:
		{
			const bool on = r.Byte() != 0;
			const int f = r.Long();
			if (!open)
				return EV_NONE;
			if (!r.ok)
				break;
			const bool was = clinic;
			clinic = on;
			fee = f < 0 ? 0 : f;
			return was != on ? EV_CLINIC : EV_NONE;
		}
		default: break;
		}
		bad++;
		return EV_NONE;
	}
};

// ---- the player's things: a tile for each kind he carries, all his cells of it together

struct Thing
{
	int item, n;
	int marks, reserved;
	int attach; // what is mounted on each of them alike; 0 where they differ
};

// What is mounted on the n of an item a sale would take (ATTACH_*, all of theirs together). The server takes a gun's plain ones first and the one in the
// hands last (ARP_H9Guns ARP_H9_ItemCount), which is the cells' order (H9Guns_UnitAttach) from its end. A rolled piece of an adventure's gear is an item
// of its own, with its own number: never one tile with another.
inline int AttachSold(const arpinv::Model& md, int item, int n)
{
	int all = 0;
	for (int i = arpinv::MAX_CELLS - 1; i >= 0 && n > 0; i--)
		if (md.cells[i].kind == item && md.cells[i].n > 0)
		{
			all |= md.CellAttach(md.cells[i]);
			n -= md.cells[i].n;
		}
	return all;
}

inline int BuildThings(const arpinv::Model& md, const Shop& s, Thing* out, int most)
{
	int n = 0;
	if (!md.open)
	{
		// the server has not sent the inventory (yet): what he buys of it
		for (int i = 0; i < s.noffers && n < most; i++)
			if (s.offers[i].have > 0)
				out[n++] = {s.offers[i].item, s.offers[i].have, 0, 0, 0};
		return n;
	}
	for (int i = 0; i < arpinv::MAX_CELLS; i++)
	{
		const arpinv::Cell& c = md.cells[i];
		if (c.kind == 0 || c.n < 1)
			continue;
		int at = 0;
		while (at < n && out[at].item != c.kind)
			at++;
		if (at == n)
		{
			if (n >= most)
				continue;
			out[n++] = {c.kind, 0, 0, 0, md.CellAttach(c)};
		}
		out[at].n += c.n;
		out[at].marks |= c.marks;
		out[at].reserved += c.reserved;
		if (out[at].attach != md.CellAttach(c))
			out[at].attach = 0;
	}
	return n;
}

// ---- the layout ----------------------------------------------------------------------------------------------------------------------------

// At the 1080p reference
const float WIN_H = 830, HEAD = 60, READS = 72, CARD_W = 380, TILE_W = 84, TILE_GAP = 5, HEADING_H = 30;
const int GCOLS = 6, TCOLS = 5, CMIN = 3;

inline float WideOf(int g, int t) { return 22 * 2 + g * 89 - 5 + 30 + t * 89 - 5 + 36 + CARD_W; }

// The pixels one unit of the reference has. user: cl_h9_st_uiscale
inline float ScaleFor(int sw, int sh, float user)
{
	const float u = user < 0.75f ? 0.75f : (user > 1.5f ? 1.5f : user);
	float k = sh / 1080.0f * u;
	const float kh = (sh - 8) / (WIN_H + 8), kw = (sw - 8) / WideOf(CMIN, CMIN);
	k = k > kh ? kh : k;
	k = k > kw ? kw : k;
	return k < 0.5f ? 0.5f : k;
}

// One line of the goods: a heading of a gunshop's list, or a row of tiles
struct Line
{
	int list;         // above 0: the heading of that list
	int first, count; // of the goods
	int y, h;         // from the top of the first line
};

struct ShopLayout
{
	float k = 1;
	int sw = 0, sh = 0;
	IRect win, x, min, roll;
	IRect tab[3];  // buy, sell, rob
	IRect goods, things, card;
	IRect gUp, gDn, tUp, tDn;
	IRect extra[EXTRAS_MAX]; // by its place in Shop::extras; the robbery's is empty
	IRect minus, plus, field, slide, few[3], order;
	int gcols = 6, tcols = 5, tileW = 0, tileH = 0, gap = 0;
	Line line[GOODS_MAX + 4];
	int lines = 0, firstLine = 0, shownLines = 0;
	int trows = 0, firstRow = 0, shownRows = 0;

	int S(float v) const { return (int)floorf(v * k + 0.5f); }

	// the tile of a row of the goods; an empty one: it is not to be seen
	IRect GoodRect(int row) const
	{
		for (int i = firstLine; i < firstLine + shownLines; i++)
		{
			const Line& l = line[i];
			if (l.list || row < l.first || row >= l.first + l.count)
				continue;
			return IRect(goods.x + (row - l.first) * (tileW + gap), goods.y + l.y - line[firstLine].y, tileW, tileH);
		}
		return IRect(0, 0, 0, 0);
	}
	IRect ThingRect(int i) const
	{
		const int r = i / tcols - firstRow;
		if (i < 0 || r < 0 || r >= shownRows)
			return IRect(0, 0, 0, 0);
		return IRect(things.x + i % tcols * (tileW + gap), things.y + r * (tileH + gap), tileW, tileH);
	}
	int GoodAt(int mx, int my, int n) const
	{
		if (goods.Has(mx, my))
			for (int i = 0; i < n; i++)
				if (GoodRect(i).Has(mx, my))
					return i;
		return -1;
	}
	int ThingAt(int mx, int my, int n) const
	{
		if (things.Has(mx, my))
			for (int i = firstRow * tcols; i < n && i < (firstRow + shownRows) * tcols; i++)
				if (ThingRect(i).Has(mx, my))
					return i;
		return -1;
	}
};

struct Where
{
	int dx = 0, dy = 0; // from the middle of the screen
	bool rolled = false;
	bool canRoll = false, canMin = false;
	int gScroll = 0, tScroll = 0;
};

inline void Lay(ShopLayout& L, const Shop& s, int nThings, const Where& w, int sw, int sh, float user)
{
	L = ShopLayout();
	L.k = ScaleFor(sw, sh, user);
	L.sw = sw;
	L.sh = sh;
	L.tileW = L.S(TILE_W);
	L.gap = L.S(TILE_GAP) < 2 ? 2 : L.S(TILE_GAP);
	const int pitch = L.tileW + L.gap;
	// as many columns as the screen holds, the goods' first
	int g = GCOLS, t = TCOLS;
	auto wide = [&](int a, int b) { return L.S(22) * 2 + a * pitch - L.gap + L.S(30) + b * pitch - L.gap + L.S(36) + L.S(CARD_W); };
	while (wide(g, t) > sw - 8 && (g > CMIN || t > CMIN))
	{
		if (t > CMIN && t >= g - 1)
			t--;
		else
			g--;
	}
	L.gcols = g;
	L.tcols = t;
	const int W = wide(g, t), H = w.rolled ? L.S(HEAD) + 1 : L.S(WIN_H);
	const int full = L.S(WIN_H);
	int x = (sw - W) / 2 + w.dx, y = (sh - full) / 2 + w.dy;
	// never off the screen
	x = x > sw - W ? sw - W : x;
	x = x < 0 ? 0 : x;
	y = y > sh - H ? sh - H : y;
	y = y < 0 ? 0 : y;
	L.win = IRect(x, y, W, H);
	const int side = L.S(28), by = y + L.S(16);
	L.x = IRect(x + W - L.S(62) - side, by, side, side);
	int bx = L.x.x;
	if (w.canMin)
		L.min = IRect(bx -= L.S(8) + side, by, side, side);
	if (w.canRoll)
		L.roll = IRect(bx -= L.S(8) + side, by, side, side);
	if (w.rolled)
		return;

	// the two tabs and the robbery, at the right of the row of figures
	{
		const int tw = L.S(g >= 5 ? 150.0f : 112.0f), th = L.S(38), step = tw + L.S(6);
		const bool rob = s.ExtraFor(EXTRA_ROB) != nullptr;
		const int n = rob ? 3 : 2, ty = y + L.S(HEAD) + (L.S(READS) - th) / 2;
		for (int i = 0; i < n; i++)
			L.tab[i] = IRect(x + W - L.S(22) - n * step + L.S(6) + i * step, ty, tw, th);
	}

	const int top = y + L.S(HEAD + READS + 18), gy = top + L.S(26), foot = y + H - L.S(46);
	int others = 0;
	for (int i = 0; i < s.nextras; i++)
		others += s.extras[i].id != EXTRA_ROB;
	const int areaH = foot - L.S(12) - gy - (others ? L.S(52) : 0);
	const int rows = 4;
	L.tileH = (areaH - (rows - 1) * L.gap) / rows;
	L.tileH = L.tileH > L.S(141) ? L.S(141) : L.tileH;
	const int gx = x + L.S(22), gw = g * pitch - L.gap, tx = gx + gw + L.S(30), tw = t * pitch - L.gap;
	L.goods = IRect(gx, gy, gw, rows * (L.tileH + L.gap) - L.gap);
	L.things = IRect(tx, gy, tw, L.goods.h);
	L.card = IRect(x + W - L.S(22) - L.S(CARD_W), top, L.S(CARD_W), foot - L.S(12) - top);

	// the goods' lines
	int at = 0, list = 0;
	for (int i = 0; i < s.ngoods && L.lines < (int)(sizeof(L.line) / sizeof(L.line[0])) - 1;)
	{
		const int of = s.goods[i].flags & RF_LIST;
		if (of != list)
		{
			list = of;
			if (of)
			{
				L.line[L.lines++] = {of, i, 0, at, L.S(HEADING_H)};
				at += L.S(HEADING_H);
			}
		}
		int n = 1;
		while (n < g && i + n < s.ngoods && (s.goods[i + n].flags & RF_LIST) == of)
			n++;
		L.line[L.lines++] = {0, i, n, at, L.tileH + L.gap};
		at += L.tileH + L.gap;
		i += n;
	}
	auto shown = [&](int first) {
		int n = 0;
		while (first + n < L.lines && L.line[first + n].y + L.line[first + n].h - L.gap - L.line[first].y <= L.goods.h)
			n++;
		return n;
	};
	int last = 0;
	while (last < L.lines && last + shown(last) < L.lines)
		last++;
	L.firstLine = w.gScroll < 0 ? 0 : (w.gScroll > last ? last : w.gScroll);
	L.shownLines = shown(L.firstLine);
	const int bw = L.S(18), bs = L.S(20);
	if (last > 0)
	{
		L.gUp = IRect(gx + gw + L.S(6), gy, bw, bs);
		L.gDn = IRect(L.gUp.x, L.goods.B() - bs, bw, bs);
	}
	L.trows = (nThings + t - 1) / t;
	const int tlast = L.trows > rows ? L.trows - rows : 0;
	L.firstRow = w.tScroll < 0 ? 0 : (w.tScroll > tlast ? tlast : w.tScroll);
	L.shownRows = rows;
	if (tlast > 0)
	{
		L.tUp = IRect(tx + tw + L.S(6), gy, bw, bs);
		L.tDn = IRect(L.tUp.x, L.things.B() - bs, bw, bs);
	}

	// the rows that are not goods
	if (others)
	{
		const int ew = (tx + tw - gx - (others - 1) * L.S(10)) / others;
		int ex = gx;
		for (int i = 0; i < s.nextras; i++)
			if (s.extras[i].id != EXTRA_ROB)
			{
				L.extra[i] = IRect(ex, L.goods.B() + L.S(12), ew > L.S(300) ? L.S(300) : ew, L.S(40));
				ex += L.extra[i].w + L.S(10);
			}
	}

	// the card: how many, and the order
	const int cx = L.card.x + L.S(18), cw = L.card.w - L.S(36), ay = L.card.y + L.S(288);
	const int sb = L.S(40);
	L.minus = IRect(cx, ay, sb, sb);
	L.plus = IRect(cx + cw - sb, ay, sb, sb);
	L.field = IRect(cx + sb + L.S(8), ay, cw - 2 * sb - L.S(16), sb);
	L.slide = IRect(cx, ay + L.S(47), cw, L.S(22));
	const int fw = (cw - 2 * L.S(6)) / 3;
	for (int i = 0; i < 3; i++)
		L.few[i] = IRect(cx + i * (fw + L.S(6)), ay + L.S(84), fw, L.S(32));
	L.order = IRect(cx, L.card.B() - L.S(68), cw, L.S(52));
}

// ---- the mouse, the keys and the orders ------------------------------------------------------------------------------------------------------

enum Key
{
	SK_NONE,
	SK_ESC,
	SK_ENTER,
	SK_BACK,
	SK_TAB,
	SK_WHEEL_UP,
	SK_WHEEL_DOWN,
	SK_DIGIT
};

struct Ui
{
	Where at;
	int mode = 0;      // 0 buying, 1 selling
	int row = -1;      // of the goods, when buying
	int item = 0;      // that is sold
	int n = 1;
	bool fresh = true; // the next digit starts the number anew
	int mx = 0, my = 0;
	bool wantClose = false, wantMin = false;

	// what is held with the mouse
	bool slide = false;
	bool win = false;
	int holdX = 0, holdY = 0, fromDx = 0, fromDy = 0;
	int pressMode = -1, pressAt = -1, pressX = 0, pressY = 0; // a tile
	bool drag = false;
	float clickAt = -10;
	int clickMode = -1, clickWhat = -1;

	// the orders that wait to be sent, and what was asked
	char out[8][64];
	int nout = 0;
	float busyUntil = -1; // an order is on its way
	float changedAt = -1, askedAt = -10;
	int askedMode = -1, askedWhat = 0, askedN = 0;

	void Reset() { *this = Ui(); }
	void Send(const char* s)
	{
		if (nout < 8)
			snprintf(out[nout++], sizeof(out[0]), "%s", s);
	}

	bool Has(const Shop& s) const { return mode ? item > 0 : row >= 0 && row < s.ngoods; }
	int What() const { return mode ? item : row; }
	int HaveOf(const Shop& s, const Thing* th, int nt) const
	{
		const OfferRow* o = s.OfferFor(item);
		int have = o ? o->have : 0;
		for (int i = 0; i < nt; i++)
			if (th[i].item == item && !o)
				have = th[i].n;
		return have;
	}
	bool QuoteIs(const Shop& s) const { return s.quote.valid && s.quote.sell == (mode == 1) && s.quote.what == What(); }
	// how many it can be now: what the server said, else what the price and the wallet, or the player's things, say
	int Most(const Shop& s) const
	{
		if (!Has(s))
			return 0;
		if (mode)
		{
			const OfferRow* o = s.OfferFor(item);
			const int have = o ? (o->have > SELL_MOST ? SELL_MOST : o->have) : 0;
			return QuoteIs(s) && s.quote.most < have ? s.quote.most : have;
		}
		if (QuoteIs(s))
			return s.quote.most > BUY_MOST ? BUY_MOST : s.quote.most;
		const int p = s.goods[row].price, most = p > 0 ? s.wallet / p : BUY_MOST;
		return most > BUY_MOST ? BUY_MOST : most;
	}
	// what the chosen number costs or brings; -1: the server is being asked
	int Sum(const Shop& s) const
	{
		if (!Has(s))
			return -1;
		if (QuoteIs(s) && s.quote.n == n)
			return s.quote.sum;
		if (n != 1)
			return -1;
		if (!mode)
			return s.goods[row].price;
		const OfferRow* o = s.OfferFor(item);
		return o ? o->pay : -1;
	}
	// the order can be given: the server has the last word, and the reason when it says no
	bool Can(const Shop& s, float now) const
	{
		const int sum = Sum(s);
		if (sum < 0 || now < busyUntil)
			return false;
		if (mode)
		{
			const OfferRow* o = s.OfferFor(item);
			return o && o->have >= n;
		}
		return !(s.goods[row].flags & RF_LICENSE && (s.goods[row].flags & RF_LIST)) && sum <= s.wallet;
	}

	void Amount(const Shop& s, int v, float now)
	{
		const int most = Most(s);
		v = v > most ? most : v;
		v = v < 1 ? 1 : v;
		if (v != n)
			changedAt = now;
		n = v;
	}
	void Choose(const Shop& s, int m, int what, float now)
	{
		if (mode == m && What() == what && (m ? item > 0 : row >= 0))
			return;
		mode = m;
		if (m)
			item = what;
		else
			row = what;
		n = 1;
		fresh = true;
		changedAt = now - 1; // the number's limit is asked for at once
		(void)s;
	}
	void Mode(const Shop& s, int m, float now)
	{
		if (m == mode || (m == 1 && !s.buys))
			return;
		mode = m;
		n = 1;
		fresh = true;
		changedAt = now - 1;
	}
	void Order(const Shop& s, float now)
	{
		if (!Can(s, now))
			return;
		char c[64];
		snprintf(c, sizeof(c), "h9shop %s %d %d %d", mode ? "sell" : "buy", What(), n, Sum(s));
		Send(c);
		busyUntil = now + 1.5f;
	}
	void Answered(const Shop& s, float now)
	{
		busyUntil = -1;
		askedMode = -1;
		if (s.done)
		{
			n = 1;
			fresh = true;
		}
		changedAt = now - 1;
	}

	// Every frame: what is gone is no longer chosen, and the server is asked for the sum once the number rests
	void Tick(const Shop& s, const Thing* th, int nt, float now)
	{
		if (row >= s.ngoods)
			row = -1;
		if (item > 0)
		{
			bool has = false;
			for (int i = 0; i < nt; i++)
				has = has || th[i].item == item;
			if (!has)
				item = 0;
		}
		if (!Has(s) || (mode && !s.OfferFor(item)))
			return;
		const int most = Most(s);
		if (n > 1 && n > most)
			n = most < 1 ? 1 : most;
		if (QuoteIs(s) && s.quote.n == n)
			return;
		const bool same = askedMode == mode && askedWhat == What() && askedN == n;
		if (now - changedAt < 0.1f || now - askedAt < (same ? 1.5f : 0.15f))
			return;
		char c[64];
		snprintf(c, sizeof(c), "h9shop quote %s %d %d", mode ? "sell" : "buy", What(), n);
		Send(c);
		askedAt = now;
		askedMode = mode;
		askedWhat = What();
		askedN = n;
	}

	void SlideTo(const Shop& s, const ShopLayout& L, int x, float now)
	{
		const int most = Most(s);
		if (most <= 1 || L.slide.w <= 0)
			return;
		const float f = (x - L.slide.x) / (float)L.slide.w;
		Amount(s, 1 + (int)floorf((most - 1) * (f < 0 ? 0 : (f > 1 ? 1 : f)) + 0.5f), now);
		fresh = true;
	}

	void MouseMove(const Shop& s, const ShopLayout& L, int x, int y, float now)
	{
		mx = x;
		my = y;
		if (win)
		{
			at.dx = fromDx + x - holdX;
			at.dy = fromDy + y - holdY;
			return;
		}
		if (slide)
			SlideTo(s, L, x, now);
		if (pressAt >= 0 && !drag && (abs(x - pressX) > 6 || abs(y - pressY) > 6))
			drag = true;
	}

	// What a tile under the mouse would do when it is let go: 1 buys, 2 sells, 0 nothing
	int DropDoes(const ShopLayout& L) const
	{
		if (!drag)
			return 0;
		if (pressMode == 0 && L.things.Has(mx, my))
			return 1;
		return pressMode == 1 && L.goods.Has(mx, my) ? 2 : 0;
	}

	void Press(const Shop& s, const ShopLayout& L, const Thing* th, int nt, int x, int y, float now)
	{
		mx = x;
		my = y;
		if (L.x.Has(x, y))
		{
			wantClose = true;
			return;
		}
		if (L.min.w > 0 && L.min.Has(x, y))
		{
			wantMin = true;
			return;
		}
		if (L.roll.w > 0 && L.roll.Has(x, y))
		{
			at.rolled = !at.rolled;
			return;
		}
		if (!L.win.Has(x, y))
			return;
		if (y < L.win.y + L.S(HEAD))
		{
			win = true;
			holdX = x, holdY = y;
			// from where it lies now, which may be another place than the one it was given
			fromDx = L.win.x - (L.sw - L.win.w) / 2;
			fromDy = L.win.y - (L.sh - L.S(WIN_H)) / 2;
			at.dx = fromDx, at.dy = fromDy;
			return;
		}
		if (at.rolled)
			return;
		if (L.tab[0].Has(x, y))
			Mode(s, 0, now);
		else if (L.tab[1].Has(x, y))
			Mode(s, 1, now);
		else if (L.tab[2].w > 0 && L.tab[2].Has(x, y))
			Extras(s, EXTRA_ROB, now);
		for (int i = 0; i < s.nextras; i++)
			if (L.extra[i].w > 0 && L.extra[i].Has(x, y))
				Extras(s, s.extras[i].id, now);
		if (L.gUp.Has(x, y) || L.gDn.Has(x, y))
			at.gScroll = L.firstLine + (L.gUp.Has(x, y) ? -1 : 1);
		if (L.tUp.Has(x, y) || L.tDn.Has(x, y))
			at.tScroll = L.firstRow + (L.tUp.Has(x, y) ? -1 : 1);

		const int g = L.GoodAt(x, y, s.ngoods), t = g < 0 ? L.ThingAt(x, y, nt) : -1;
		if (g >= 0 || t >= 0)
		{
			const int m = g >= 0 ? 0 : 1, what = m ? th[t].item : g;
			if (m && !s.buys)
				return;
			const bool twice = clickMode == m && clickWhat == what && now - clickAt < 0.35f;
			Choose(s, m, what, now);
			if (twice)
			{
				// a double click is for one
				n = 1;
				fresh = true;
				clickAt = -10;
				Order(s, now);
				return;
			}
			clickAt = now;
			clickMode = m;
			clickWhat = what;
			pressMode = m;
			pressAt = g >= 0 ? g : t;
			pressX = x, pressY = y;
			return;
		}

		if (!Has(s))
			return;
		if (L.minus.Has(x, y) || L.plus.Has(x, y))
			Amount(s, n + (L.plus.Has(x, y) ? 1 : -1), now), fresh = true;
		else if (L.slide.Has(x, y) && Most(s) > 1)
		{
			slide = true;
			SlideTo(s, L, x, now);
		}
		else if (L.few[0].Has(x, y))
			Amount(s, 1, now), fresh = true;
		else if (L.few[1].Has(x, y) && Most(s) >= 5)
			Amount(s, 5, now), fresh = true;
		else if (L.few[2].Has(x, y))
			Amount(s, Most(s), now), fresh = true;
		else if (L.order.Has(x, y))
			Order(s, now);
	}

	void Release(const Shop& s, const ShopLayout& L, float now)
	{
		if (DropDoes(L))
			Order(s, now); // the press chose it
		Drop();
	}
	void Drop()
	{
		slide = win = drag = false;
		pressAt = pressMode = -1;
	}

	void Extras(const Shop& s, int id, float now)
	{
		if (now < busyUntil || !s.ExtraFor(id))
			return;
		char c[32];
		snprintf(c, sizeof(c), "h9shop extra %d", id);
		Send(c);
		busyUntil = now + 0.7f;
	}

	// False: the key is the game's
	bool KeyDown(const Shop& s, const ShopLayout& L, int key, int digit, float now)
	{
		if (key == SK_ESC)
		{
			wantClose = true;
			return true;
		}
		if (at.rolled)
			return false;
		switch (key)
		{
		case SK_TAB: Mode(s, 1 - mode, now); return true;
		case SK_ENTER: Order(s, now); return true;
		case SK_WHEEL_UP:
		case SK_WHEEL_DOWN:
		{
			const int d = key == SK_WHEEL_UP ? -1 : 1;
			if (L.card.Has(mx, my))
			{
				if (Has(s))
					Amount(s, n - d, now), fresh = true;
			}
			else if (mx >= L.things.x - L.S(12))
				at.tScroll = L.firstRow + d;
			else
				at.gScroll = L.firstLine + d;
			return true;
		}
		case SK_BACK:
			if (Has(s))
			{
				Amount(s, n / 10, now);
				fresh = n < 10 && n == 1;
			}
			return true;
		case SK_DIGIT:
			if (Has(s))
			{
				const int v = fresh ? digit : n * 10 + digit;
				if (v > 0)
				{
					Amount(s, v, now);
					fresh = false;
				}
			}
			return true;
		}
		return false;
	}
};
} // namespace arpshop
// ---- end H9 ARP shop window, the rules ----------------------------------------------------------------------------------------------------------
