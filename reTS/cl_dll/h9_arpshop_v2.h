// ---- H9 ARP shop window: the drawing ------------------------------------------------------------------------------------------------------------
// One window for buying and selling in the look of the inventory (h9_arpkit_v2.h): the figures, BUY, SELL and ROB, the goods, the player's things,
// and the card with how many, what it comes to and the order. h9_arpshop_model.h has the layout and the rules.
// Pure: tests\render_arpshop_v2.cpp draws with it.
#pragma once

#include "h9_arpinv_v2.h"
#include "h9_arpshop_model.h"

namespace arpshop
{
using arpkit::CellLook;
using arpkit::Read;

struct ShopPainter
{
	cmdui::Ui& cu;
	arpkit::ArpKit kit;
	arpinv::InvPainterNew& inv; // the items' pictures
	const arpinv::Model& md;
	const Shop& s;
	const Ui& ui;
	const ShopLayout& L;
	const Thing* th;
	int nt;
	float now;

	ShopPainter(arpinv::InvPainterNew& p, const Shop& shop, const Ui& u, const ShopLayout& lay, const Thing* things, int n, float t)
		: cu(p.cu), kit(p.cu), inv(p), md(p.md), s(shop), ui(u), L(lay), th(things), nt(n), now(t)
	{
		cu.ScaleTo(L.k);
	}

	float S(float v) const { return cu.S(v); }
	bool Over(const IRect& r) const { return !ui.drag && !ui.slide && !ui.win && r.w > 0 && r.Has(ui.mx, ui.my); }
	void Money(char* out, int size, int v) const
	{
		char t[32];
		arpinv::FormatMoney(t, sizeof(t), v, s.credits);
		// "$ 70" as "$70": the tiles are narrow
		snprintf(out, size, "%c%s", t[0], t + 2);
	}
	const char* NameOf(int item) const
	{
		if (const arpinv::Kind* k = md.FindKind(item))
			return k->name;
		const Good* g = s.GoodFor(item);
		return g ? g->name : "Item";
	}
	arpkit::ItemPic Pic(int item, const char* name, float px)
	{
		return inv.Pic(item, name, md.FindKind(item) == nullptr, px);
	}
	void Cap(float x, float y, const char* t, float right, const char* note, bool lit) { kit.Cap(x, y, t, right, note, lit ? cmdui::TEXT : cmdui::MUTED); }

	void Tab(const IRect& r, const char* label, const char* icon, bool on, bool active, bool bad)
	{
		if (r.w <= 0)
			return;
		const float x = (float)r.x, y = (float)r.y, w = (float)r.w, h = (float)r.h, q = S(9);
		const bool hot = active && !on && Over(r);
		const cmdui::Pt p[4] = {{x + q, y}, {x + w, y}, {x + w - q, y + h}, {x, y + h}};
		if (on)
			cu.Glow(p, 4, cmdui::PURPLE, 70, S(8));
		cu.Poly(p, 4, on ? cmdui::PURPLE_DEEP : (hot ? cmdui::RAISED : cmdui::SURFACE), on ? 235 : 220);
		cu.Outline(p, 4, cu.Hair(), on || hot ? (bad ? cmdui::BAD : cmdui::PURPLE) : cmdui::LINE, 255);
		if (on)
			cu.Rect(x + S(2), y + h, w - S(11), fmaxf(2, S(3)), cmdui::ORANGE, 255);
		const float px = kit.P(13, 9), tw = (float)cu.TextW(label, cmdui::F_DISPLAY, px, 0.8f), ic = S(18);
		const float ix = x + (w - tw - ic - S(8)) / 2;
		const cmdui::Rgb c = !active ? cmdui::FAINT : (bad ? cmdui::BAD : (on || hot ? cmdui::TEXT : cmdui::MUTED));
		cu.Icon(icon, ix, y + h / 2 - ic / 2, ic, on ? cmdui::ORANGE : c);
		cu.Text(ix + ic + S(8), y + h / 2, label, cmdui::F_DISPLAY, px, c, 255, cmdui::AL_LEFT, 0.8f, true, false);
	}

	void Head()
	{
		const float x = (float)L.win.x, y = (float)L.win.y, w = (float)L.win.w;
		kit.Panel(x, y, w, (float)L.win.h, 16);
		const float right = (L.roll.w > 0 ? L.roll.x : (L.min.w > 0 ? L.min.x : L.x.x)) - S(14);
		float e = kit.Head(x, y, w, s.clinic ? "IMPLANTS" : (s.kind == SHOP_DOCTOR ? "DOCTOR" : "SHOP"), ui.at.rolled, right);
		char who[NAME_LEN];
		int i = 0;
		for (; s.who[i] && i < NAME_LEN - 1; i++)
			who[i] = (char)toupper((unsigned char)s.who[i]);
		who[i] = 0;
		e = kit.Chip(e + S(20), y, who, cmdui::GOOD, right);
		if (ui.at.rolled)
		{
			char m[32];
			arpinv::FormatMoney(m, sizeof(m), s.wallet, s.credits);
			if (right - e > S(120))
				kit.Word(e + S(18), y + S(30), m, cmdui::F_BODY_MED, kit.P(21), cmdui::MUTED);
		}
		kit.TitleBtn((float)L.x.x, (float)L.x.y, (float)L.x.w, (float)L.x.h, arpkit::ArpKit::TB_CLOSE, Over(L.x));
		if (L.min.w > 0)
			kit.TitleBtn((float)L.min.x, (float)L.min.y, (float)L.min.w, (float)L.min.h, arpkit::ArpKit::TB_MIN, Over(L.min));
		if (L.roll.w > 0)
			kit.TitleBtn((float)L.roll.x, (float)L.roll.y, (float)L.roll.w, (float)L.roll.h, ui.at.rolled ? arpkit::ArpKit::TB_UNROLL : arpkit::ArpKit::TB_ROLL, Over(L.roll));
		kit.Word((float)L.x.R() + S(10), y + S(30), "ESC", cmdui::F_MONO, kit.P(17), cmdui::MUTED);
	}

	void Figures()
	{
		Read r[4];
		int n = 0;
		r[n].cap = s.credits ? "CREDITS" : "CASH";
		arpinv::FormatMoney(r[n].val, sizeof(r[n].val), s.wallet, s.credits);
		r[n].valCol = cmdui::WARN;
		r[n].keep = 9;
		n++;
		if (md.open && md.carry.shown)
		{
			char a[16], b[16];
			arpinv::CarryKg(a, sizeof(a), md.carry.load);
			arpinv::CarryKg(b, sizeof(b), md.carry.cap);
			r[n].cap = "CARRY";
			snprintf(r[n].val, sizeof(r[n].val), "%s / %s kg", a, b);
			const int lv = arpinv::CarryLevel(md.carry);
			r[n].bar = md.carry.cap > 0 ? fminf(1, md.carry.load / (float)md.carry.cap) : 0;
			r[n].notch = md.carry.slow / 100.0f;
			r[n].barCol = lv == 2 ? cmdui::BAD : (lv ? cmdui::WARN : cmdui::GOOD);
			r[n].keep = 5;
			n++;
		}
		if (md.open && md.slots > 0)
		{
			r[n].cap = "SPACE";
			snprintf(r[n].val, sizeof(r[n].val), "%d / %d", md.Used(), md.slots);
			r[n].keep = 4;
			n++;
		}
		if (s.tax > 0)
		{
			r[n].cap = "TAX";
			snprintf(r[n].val, sizeof(r[n].val), "%d%%", s.tax);
			snprintf(r[n].sub, sizeof(r[n].sub), "in the prices");
			r[n].keep = 3;
			n++;
		}
		kit.Reads(L.win.x + S(26), L.win.y + S(HEAD), L.tab[0].x - S(18), r, n);
		cu.Rect(L.win.x + 1.0f, L.win.y + S(HEAD + READS), L.win.w - 2.0f, 1, cmdui::LINE, 255);
		Tab(L.tab[0], "BUY", "shop", ui.mode == 0, true, false);
		Tab(L.tab[1], "SELL", "credits", ui.mode == 1, s.buys, false);
		Tab(L.tab[2], "ROB", "rob", false, true, true);
	}

	void Tile(const IRect& r, CellLook& c)
	{
		c.picPx = 64;
		c.lines = 2;
		kit.Cell((float)r.x, (float)r.y, (float)r.w, (float)r.h, c);
	}

	void Goods()
	{
		char t[32];
		snprintf(t, sizeof(t), "%d", s.ngoods);
		Cap((float)L.goods.x, L.goods.y - S(15), "FOR SALE", (float)L.goods.R(), s.ngoods ? t : nullptr, ui.mode == 0);
		static const char* const lists[4] = {"", "PERMITTED", "RESTRICTED", "LICENSES"};
		int bottom = L.goods.y;
		for (int i = L.firstLine; i < L.firstLine + L.shownLines; i++)
		{
			const Line& l = L.line[i];
			const int y = L.goods.y + l.y - L.line[L.firstLine].y;
			bottom = y + l.h;
			if (l.list)
			{
				Cap((float)L.goods.x, y + l.h / 2.0f - S(2), lists[l.list & 3], (float)L.goods.R(), nullptr, false);
				continue;
			}
			for (int j = 0; j < L.gcols; j++)
			{
				const IRect r(L.goods.x + j * (L.tileW + L.gap), y, L.tileW, L.tileH);
				CellLook c;
				if (j >= l.count)
				{
					Tile(r, c);
					continue;
				}
				const Good& g = s.goods[l.first + j];
				const bool chosen = ui.mode == 0 && ui.row == l.first + j;
				c.name = g.name;
				c.pic = Pic(g.item, g.name, 64);
				c.n = g.pieces;
				c.state = chosen ? cmdui::ST_SEL : (Over(r) ? cmdui::ST_HOT : cmdui::ST_NORMAL);
				const bool lacks = (g.flags & RF_LIST) && (g.flags & RF_LICENSE);
				c.dim = ui.mode == 0 && !chosen && (g.price > s.wallet || lacks);
				Money(t, sizeof(t), g.price);
				c.price = t;
				c.priceCol = ui.mode == 0 && g.price > s.wallet ? cmdui::BAD : cmdui::WARN;
				Tile(r, c);
				Level(r, g.flags);
			}
		}
		// empty tiles to the end, as the inventory has them
		for (; bottom + L.tileH <= L.goods.B() + 1; bottom += L.tileH + L.gap)
			for (int j = 0; j < L.gcols; j++)
			{
				CellLook c;
				Tile(IRect(L.goods.x + j * (L.tileW + L.gap), bottom, L.tileW, L.tileH), c);
			}
		kit.Scroll((float)L.gUp.x, (float)L.gUp.w, (float)L.gUp.y, (float)L.gDn.B(), (float)L.gUp.h, L.firstLine, L.shownLines, L.gUp.w > 0 ? L.lines : 0, Over(L.gUp), Over(L.gDn));
	}
	// a price that is high or low now: a small mark beside it, up in red or down in green
	void Level(const IRect& r, int flags)
	{
		if (!(flags & (RF_HIGH | RF_LOW)))
			return;
		const bool high = (flags & RF_HIGH) != 0;
		const float x = r.R() - S(13), y = r.B() - S(12), q = fmaxf(3, S(4)) * (high ? -1 : 1);
		const cmdui::Pt p[3] = {{x - fabsf(q), y - q * 0.7f}, {x + fabsf(q), y - q * 0.7f}, {x, y + q * 0.8f}};
		cu.Poly(p, 3, high ? cmdui::BAD : cmdui::GOOD, 255);
	}

	void Things()
	{
		char note[24] = "", t[32];
		if (md.open && md.slots > 0)
			snprintf(note, sizeof(note), "%d / %d", md.Used(), md.slots);
		Cap((float)L.things.x, L.things.y - S(15), "YOUR THINGS", (float)L.things.R(), note, ui.mode == 1);
		for (int i = L.firstRow * L.tcols; i < (L.firstRow + L.shownRows) * L.tcols; i++)
		{
			const IRect r = L.ThingRect(i);
			CellLook c;
			if (i >= nt)
			{
				Tile(r, c);
				continue;
			}
			const Thing& h = th[i];
			const OfferRow* o = s.OfferFor(h.item);
			const bool chosen = ui.mode == 1 && ui.item == h.item;
			const char* name = NameOf(h.item);
			char shown[NAME_LEN];
			snprintf(shown, sizeof(shown), "%s", name);
			if (md.FindKind(h.item))
				md.TileName(h.item, h.marks, shown, sizeof(shown));
			c.name = shown;
			c.pic = Pic(h.item, shown, 64);
			c.n = h.n;
			c.attach = h.attach;
			const arpinv::MsTier* tier = md.TierOf(h.item);
			cmdui::Rgb tc = cmdui::EDGE;
			if (tier)
			{
				tc = arpinv::InvPainterNew::RgbOf(*tier);
				c.tier = &tc;
			}
			if (h.marks)
				c.mark = (h.marks & arpinv::MARK_INSTALLED) ? "INSTALLED" : (h.marks & arpinv::MARK_WORN) ? "WORN" : "WIELDED";
			else if (h.reserved > 0)
				c.mark = "HELD", c.markCol = cmdui::WARN;
			c.state = chosen ? cmdui::ST_SEL : (s.buys && Over(r) ? cmdui::ST_HOT : cmdui::ST_NORMAL);
			if (ui.mode == 1)
			{
				c.dim = !o && !chosen;
				if (o)
					Money(t, sizeof(t), o->pay);
				else
					snprintf(t, sizeof(t), "-");
				c.price = t;
				c.priceCol = o ? cmdui::WARN : cmdui::BAD;
			}
			Tile(r, c);
			if (ui.mode == 1 && o)
				Level(r, o->flags & (RF_HIGH | RF_LOW));
		}
		kit.Scroll((float)L.tUp.x, (float)L.tUp.w, (float)L.tUp.y, (float)L.tDn.B(), (float)L.tUp.h, L.firstRow, L.shownRows, L.tUp.w > 0 ? L.trows : 0, Over(L.tUp), Over(L.tDn));
	}

	void ExtraButtons()
	{
		for (int i = 0; i < s.nextras; i++)
		{
			const IRect& r = L.extra[i];
			if (r.w <= 0)
				continue;
			char t[64], m[24];
			if (s.extras[i].price > 0)
			{
				Money(m, sizeof(m), s.extras[i].price);
				snprintf(t, sizeof(t), "%s  %s", s.extras[i].label, m);
			}
			else
				snprintf(t, sizeof(t), "%s", s.extras[i].label);
			for (char* p = t; *p; p++)
				*p = (char)toupper((unsigned char)*p);
			// on a small screen a long one is set in the narrower face: its price must stay
			const bool fits = cu.TextW(t, cmdui::F_DISPLAY, kit.P(11, 9), 1.6f) <= r.w - S(14);
			kit.Btn((float)r.x, (float)r.y, (float)r.w, (float)r.h, fits ? t : "", true, Over(r));
			if (!fits)
			{
				float px = kit.P(18);
				while (px * cu.Scale() > 9 && cu.TextW(t, cmdui::F_BODY_BOLD, px) > r.w - S(12))
					px -= 1;
				cu.Text(r.x + r.w / 2.0f, r.y + r.h / 2.0f, t, cmdui::F_BODY_BOLD, px, cmdui::TEXT, 255, cmdui::AL_CENTRE, 0, true, false);
			}
		}
	}

	// a line of the sums: what, and how much
	void Pair(float x, float right, float y, const char* what, const char* v, cmdui::Rgb c)
	{
		kit.Word(x, y, what, cmdui::F_BODY, kit.P(20), cmdui::MUTED);
		kit.Word(right, y, v, cmdui::F_MONO, kit.P(20), c, cmdui::AL_RIGHT);
		cu.Rect(x, floorf(y + S(14)), right - x, 1, cmdui::LINE, 160);
	}

	void Card()
	{
		const float x = (float)L.card.x, y = (float)L.card.y, w = (float)L.card.w, h = (float)L.card.h;
		const bool sell = ui.mode == 1;
		Cap(x, y + S(9), sell ? "SELL" : "BUY", x + w, nullptr, true);
		kit.Card(x, y + S(24), w, h - S(24));
		const float ix = x + S(18), ir = x + w - S(18);
		char t[96], m[32], ls[8][128];
		if (!ui.Has(s))
		{
			const char* hint = sell ? "Click one of your things to sell it. What has no price is not bought here."
				: (s.ngoods ? (s.buys ? "Click something for sale to buy it, or one of your things to sell it." : "Click something for sale to buy it.") : "Nothing is for sale here.");
			const int nl = kit.Wrap(hint, cmdui::F_BODY_MED, kit.P(21), ir - ix, ls, 6);
			for (int i = 0; i < nl; i++)
				kit.Word(ix, y + S(54.0f + i * 27), ls[i], cmdui::F_BODY_MED, kit.P(21), cmdui::MUTED);
			return;
		}
		const Good* g = sell ? nullptr : &s.goods[ui.row];
		const OfferRow* o = sell ? s.OfferFor(ui.item) : nullptr;
		const int item = sell ? ui.item : g->item;
		const char* name = sell ? NameOf(item) : g->name;
		const arpinv::MsTier* tier = md.TierOf(item);
		int marks = 0, have = 0;
		for (int i = 0; i < nt; i++)
			if (th[i].item == item)
				have = th[i].n, marks = th[i].marks;

		cmdui::Pt p[8];
		const int pn = kit.Shape(p, x + S(16), y + S(40), S(112), S(112), 12, 12);
		const cmdui::Rgb tc = tier ? arpinv::InvPainterNew::RgbOf(*tier) : cmdui::PURPLE;
		cu.G().Exact(tier != nullptr);
		cu.Poly(p, pn, tier ? tc : cmdui::PURPLE_DEEP, 70);
		cu.Outline(p, pn, cu.Hair(), tc, 220);
		cu.G().Exact(false);
		kit.Item(Pic(item, name, 96), x + S(72), y + S(96), 96);
		const float tx = x + S(144), np = kit.P(18, 11);
		int nl = kit.Wrap(name, cmdui::F_DISPLAY, np, ir - tx - S(8), ls, 3);
		for (int i = 0; i < nl; i++)
			inv.Tier(tier, tx, y + S(54.0f + i * 24), ls[i], cmdui::F_DISPLAY, np, cmdui::TEXT, 0.6f, ir - tx);
		float yy = y + S(nl > 2 ? 122.0f : 112.0f);
		if (have)
			snprintf(t, sizeof(t), "You have %d", have);
		else
			snprintf(t, sizeof(t), "You have none");
		const float e = (float)kit.Word(tx, yy, t, cmdui::F_BODY, kit.P(20), cmdui::MUTED);
		if (marks && e + S(80) < ir)
			kit.Word(e + S(12), yy, (marks & arpinv::MARK_INSTALLED) ? "INSTALLED" : (marks & arpinv::MARK_WORN) ? "WORN" : "WIELDED", cmdui::F_BODY_BOLD, kit.P(18), cmdui::GOOD);
		yy += S(28);
		const int fl = sell ? (o ? o->flags : 0) : g->flags;
		if (sell && !o)
			kit.Word(tx, yy, "Not bought here", cmdui::F_BODY_BOLD, kit.P(20), cmdui::WARN, cmdui::AL_LEFT, 0, ir - tx);
		else
		{
			Money(m, sizeof(m), sell ? o->pay : g->price);
			if (!sell && g->pieces > 1)
				snprintf(t, sizeof(t), "%s for %d", m, g->pieces);
			else
				snprintf(t, sizeof(t), "%s each", m);
			const float q = (float)kit.Word(tx, yy, t, cmdui::F_MONO, kit.P(20), cmdui::WARN);
			if (fl & (RF_HIGH | RF_LOW))
				kit.Word(q + S(10), yy, fl & RF_HIGH ? "high" : "low", cmdui::F_BODY_BOLD, kit.P(20), fl & RF_HIGH ? cmdui::BAD : cmdui::GOOD);
		}

		// what it is, as the inventory's card says it
		yy = y + S(178);
		const float limit = (sell && !o ? L.order.y - S(16) : L.minus.y - S(42)), step = S(24);
		if (sell && o && (o->flags & (RF_WORN | RF_BENCH)))
		{
			kit.Word(ix, yy, o->flags & RF_BENCH ? "Bench-made" : "Worn: less than a new one", cmdui::F_BODY_BOLD, kit.P(20), cmdui::MUTED);
			yy += step;
		}
		if (g && (g->flags & RF_LIST) && (g->flags & RF_LICENSE))
		{
			kit.Word(ix, yy, (g->flags & RF_LIST) == 1 ? "You have no Permitted license." : "You have no Restricted license.", cmdui::F_BODY_BOLD, kit.P(20), cmdui::WARN, cmdui::AL_LEFT, 0, ir - ix);
			yy += step;
		}
		// guns of one item may differ in what is mounted on them: what would go with the ones he sells now
		char mounted[96];
		if (sell && o && arpinv::AttachText(AttachSold(md, item, ui.n), mounted, sizeof(mounted)))
		{
			char line[128];
			snprintf(line, sizeof(line), "Goes with it: %s", mounted);
			nl = kit.Wrap(line, cmdui::F_BODY_BOLD, kit.P(20), ir - ix, ls, 2);
			for (int i = 0; i < nl; i++, yy += step)
				kit.Word(ix, yy, ls[i], cmdui::F_BODY_BOLD, kit.P(20), cmdui::WARN);
		}
		const arpinv::Kind* k = md.FindKind(item);
		if (k && k->haveDesc)
		{
			nl = kit.Wrap(k->desc, cmdui::F_BODY_MED, kit.P(20), ir - ix, ls, 8);
			for (int i = 0; i < nl && yy + step / 2 <= limit; i++, yy += step)
				kit.Word(ix, yy, ls[i], cmdui::F_BODY_MED, kit.P(20), cmdui::MUTED);
		}
		if (sell && !o)
			return;

		// how many
		const int most = ui.Most(s), sum = ui.Sum(s);
		kit.Cap(ix, L.minus.y - S(18), "HOW MANY", ir);
		snprintf(t, sizeof(t), "%d", ui.n);
		kit.Stepper((float)L.minus.x, (float)L.minus.y, (float)(L.plus.R() - L.minus.x), (float)L.minus.h, t, true, Over(L.minus), Over(L.plus), (float)L.minus.w);
		if (sell)
			snprintf(t, sizeof(t), "of %d", most);
		else
			snprintf(t, sizeof(t), most > 0 ? "%d at most" : "none now", most);
		kit.Word((float)L.field.R() - S(14), L.field.y + L.field.h / 2.0f, t, cmdui::F_MONO, kit.P(16), cmdui::MUTED, cmdui::AL_RIGHT);
		const float sy = L.slide.y + L.slide.h / 2.0f, f = most > 1 ? (ui.n - 1) / (float)(most - 1) : (most == 1 ? 1.0f : 0.0f);
		cu.Rect((float)L.slide.x, floorf(sy - S(2)), (float)L.slide.w, fmaxf(2, S(4)), cmdui::LINE, 255);
		cu.Rect((float)L.slide.x, floorf(sy - S(2)), L.slide.w * f, fmaxf(2, S(4)), cmdui::ORANGE, 255);
		cu.Circle(L.slide.x + S(8) + (L.slide.w - S(16)) * f, sy, S(ui.slide || Over(L.slide) ? 10.0f : 8.0f), cmdui::ORANGE, 255);
		const char* few[3] = {"1", "5", sell ? "ALL" : "MOST"};
		const bool on[3] = {true, most >= 5, most > 0};
		for (int i = 0; i < 3; i++)
			kit.Btn((float)L.few[i].x, (float)L.few[i].y, (float)L.few[i].w, (float)L.few[i].h, few[i], on[i], Over(L.few[i]), false, nullptr, 12);

		// what it comes to
		yy = L.few[0].B() + S(28);
		if (sum >= 0)
			Money(m, sizeof(m), sum);
		else
			snprintf(m, sizeof(m), "...");
		Pair(ix, ir, yy, sell ? (s.tax > 0 ? "You get, after tax" : "You get") : (s.tax > 0 ? "Price, tax included" : "Price"), m, sell ? cmdui::GOOD : cmdui::TEXT);
		const bool poor = !sell && sum > s.wallet;
		if (sum < 0)
			snprintf(m, sizeof(m), "...");
		else if (poor)
			snprintf(m, sizeof(m), "not enough");
		else
			Money(m, sizeof(m), sell ? s.wallet + sum : s.wallet - sum);
		Pair(ix, ir, yy + S(29), sell ? "Then on you" : "Left on you", m, poor ? cmdui::BAD : (sell ? cmdui::TEXT : cmdui::GOOD));
		snprintf(t, sizeof(t), "%s %d", sell ? "SELL" : "BUY", !sell && g->pieces > 1 ? ui.n * g->pieces : ui.n);
		kit.Btn((float)L.order.x, (float)L.order.y, (float)L.order.w, (float)L.order.h, t, ui.Can(s, now), Over(L.order), true, nullptr, 16, "ENTER");
	}

	void Foot()
	{
		const char* hints[4] = {"CLICK|selects", ui.mode ? "DOUBLE-CLICK|sells one" : "DOUBLE-CLICK|buys one", ui.mode ? "DRAG|to the shop to sell" : "DRAG|to your things to buy", "TAB|buy or sell"};
		Foot(hints, s.buys ? 4 : 3);
	}
	void Foot(const char* const* hints, int nHints)
	{
		const float fy = (float)L.win.B() - S(46);
		float right = (float)L.win.R() - S(6);
		if (s.answer[0] && now - s.answerAt < ANSWER_TIME && now >= s.answerAt)
		{
			// the server's last answer, in as much of the line as it needs
			const cmdui::Rgb c = s.done ? cmdui::GOOD : cmdui::WARN;
			const float px = kit.P(20), most = L.win.w * 0.62f;
			char fit[ANSWER_LEN];
			cu.Fit(fit, sizeof(fit), s.answer, cmdui::F_BODY_BOLD, px, most);
			const float w = (float)cu.TextW(fit, cmdui::F_BODY_BOLD, px), x = L.win.R() - S(28) - w;
			cu.Text(x, fy + S(24), fit, cmdui::F_BODY_BOLD, px, c, 255, cmdui::AL_LEFT, 0, true, true);
			cu.Icon(s.done ? "check" : "alert", x - S(30), fy + S(14), S(20), c);
			right = x - S(40);
		}
		kit.Foot((float)L.win.x, fy, (float)L.win.w, S(46), right, hints, nHints);
	}

	void Drag()
	{
		if (!ui.drag || ui.pressAt < 0)
			return;
		const int does = ui.DropDoes(L);
		if (does)
		{
			const IRect& to = does == 1 ? L.things : L.goods;
			kit.Aim(to.x - S(6), to.y - S(6), to.w + S(12), to.h + S(12), ui.Can(s, now) ? cmdui::GOOD : cmdui::BAD, 10);
		}
		const bool sell = ui.pressMode == 1;
		const int item = sell ? ui.item : (ui.row >= 0 && ui.row < s.ngoods ? s.goods[ui.row].item : 0);
		if (!item)
			return;
		CellLook c;
		c.name = sell ? NameOf(item) : s.goods[ui.row].name;
		c.pic = Pic(item, c.name, 64);
		c.n = ui.n;
		c.state = cmdui::ST_SEL;
		const IRect at(ui.mx - L.tileW / 2, ui.my - L.S(56), L.tileW, L.S(112));
		Tile(at, c);
		if (does)
		{
			char t[24];
			snprintf(t, sizeof(t), "%s %d", sell ? "SELL" : "BUY", ui.n);
			const cmdui::Rgb wc = ui.Can(s, now) ? cmdui::GOOD : cmdui::BAD;
			const float px = kit.P(20), w = cu.TextW(t, cmdui::F_BODY_BOLD, px) + S(20), h = S(28);
			float x = at.R() + S(8);
			if (x + w > L.sw - 4)
				x = at.x - S(8) - w;
			kit.Slab(x, ui.my - h / 2, w, h, 6, cmdui::VOIDC, 230, &wc, 220);
			kit.Word(x + w / 2, (float)ui.my, t, cmdui::F_BODY_BOLD, px, wc, cmdui::AL_CENTRE);
		}
	}

	void DrawAll()
	{
		Head();
		if (ui.at.rolled)
			return;
		Figures();
		Goods();
		Things();
		ExtraButtons();
		Card();
		Foot();
		Drag();
	}
};
} // namespace arpshop
// ---- end H9 ARP shop window, the drawing -----------------------------------------------------------------------------------------------------
