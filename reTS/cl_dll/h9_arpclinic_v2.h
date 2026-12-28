// ---- H9 ARP doctor's implants: the rules and the drawing -----------------------------------------------------------------------------------------
// The shop window's other face at a doctor who installs implants (H9Shop CLINIC): the body's seven slots at the left, the player's implants beside them, and a
// card with the chosen one, what it takes, what it replaces and what the doctor asks. The doctor installs: the window sends "h9shop install" and the
// server (ARP_NPCs, msscript's implants.cpp) looks at everything again and is paid only when it is done. Taking one out costs nothing.
// Which implant fits where, and what it takes, is MSInv FITS (h9_arpinv_model.h). Pure: tests\render_arpshop_v2.cpp draws with it.
#pragma once

#include "h9_arpshop_v2.h"

namespace arpshop
{
struct ClinicLayout
{
	IRect slot[arpinv::IMP_SLOTS];
	IRect tiles, card, order, up, dn, back;
	int cols = 1, rows = 1, first = 0, allRows = 0, tileW = 0, tileH = 0, gap = 0;

	IRect TileRect(int i) const
	{
		const int r = i / cols - first;
		if (i < 0 || r < 0 || r >= rows)
			return IRect(0, 0, 0, 0);
		return IRect(tiles.x + i % cols * (tileW + gap), tiles.y + r * (tileH + gap), tileW, tileH);
	}
};

struct ClinicUi
{
	int slot = -1; // the chosen slot of the body
	int cell = -1; // the chosen implant's cell
	int scroll = 0;

	void Reset() { *this = ClinicUi(); }

	static const arpinv::MsFit* FitOf(const arpinv::Model& md, int cell)
	{
		for (int i = 0; i < md.ms.fits; i++)
			if (md.ms.fit[i].cell == cell)
				return &md.ms.fit[i];
		return nullptr;
	}
	static bool Installed(const arpinv::Model& md, const arpinv::MsFit& f) { return f.slot >= 0 && f.slot < arpinv::IMP_SLOTS && md.ms.imp.cell[f.slot] == f.cell; }
	// The implants that are not installed, those of the chosen slot first
	int List(const arpinv::Model& md, const arpinv::MsFit** out, int most) const
	{
		int n = 0;
		for (int pass = 0; pass < 2; pass++)
			for (int i = 0; i < md.ms.fits && n < most; i++)
			{
				const arpinv::MsFit& f = md.ms.fit[i];
				if (!Installed(md, f) && (slot < 0 || f.slot == slot) == (pass == 0))
					out[n++] = &f;
			}
		return n;
	}
	const arpinv::MsFit* Chosen(const arpinv::Model& md) const { return cell < 0 ? nullptr : FitOf(md, cell); }
	// What would be used of the capacity with the chosen one in its slot, or taken out of it
	static int After(const arpinv::Model& md, const arpinv::MsFit& f)
	{
		int used = md.ms.imp.used;
		if (Installed(md, f))
			return used - f.cost;
		if (const arpinv::MsFit* old = f.slot >= 0 && f.slot < arpinv::IMP_SLOTS ? FitOf(md, md.ms.imp.cell[f.slot]) : nullptr)
			used -= old->cost;
		return used + f.cost;
	}
	// The order can be given; why not, in words. The server has the last word
	bool Can(const Shop& s, const arpinv::Model& md, const Ui& ui, float now, const char** why = nullptr) const
	{
		const char* w = "";
		const arpinv::MsFit* f = Chosen(md);
		bool ok = f && now >= ui.busyUntil;
		if (f && !Installed(md, *f))
		{
			if (After(md, *f) > md.ms.imp.capacity)
				ok = false, w = "You have not enough capacity left for it.";
			else if (s.fee > s.wallet)
				ok = false, w = "You have not enough money on you.";
		}
		if (why)
			*why = w;
		return ok;
	}
	void Order(const Shop& s, const arpinv::Model& md, Ui& ui, float now)
	{
		if (!Can(s, md, ui, now))
			return;
		const arpinv::MsFit* f = Chosen(md);
		char c[64];
		if (Installed(md, *f))
			snprintf(c, sizeof(c), "h9shop remove %d %d", f->slot, f->cell);
		else
			snprintf(c, sizeof(c), "h9shop install %d %d %d %d", f->cell, f->slot, f->cost, s.fee);
		ui.Send(c);
		ui.busyUntil = now + 1.5f;
	}
	void Tick(const arpinv::Model& md)
	{
		if (cell >= 0 && !FitOf(md, cell))
			cell = -1;
	}
	void Press(const Shop& s, const arpinv::Model& md, const ClinicLayout& C, Ui& ui, int x, int y, float now)
	{
		if (C.back.Has(x, y))
		{
			ui.Send("h9shop goods");
			return;
		}
		for (int k = 0; k < arpinv::IMP_SLOTS; k++)
			if (C.slot[k].w > 0 && C.slot[k].Has(x, y))
			{
				slot = slot == k && cell == md.ms.imp.cell[k] ? -1 : k;
				cell = slot < 0 ? -1 : md.ms.imp.cell[k];
				scroll = 0;
				return;
			}
		if (C.up.w > 0 && (C.up.Has(x, y) || C.dn.Has(x, y)))
			scroll = C.first + (C.up.Has(x, y) ? -1 : 1);
		const arpinv::MsFit* list[arpinv::IMP_FITS];
		const int n = List(md, list, arpinv::IMP_FITS);
		for (int i = 0; i < n; i++)
			if (C.TileRect(i).w > 0 && C.TileRect(i).Has(x, y))
			{
				cell = list[i]->cell;
				slot = list[i]->slot;
				scroll = 0;
				return;
			}
		if (C.order.Has(x, y))
			Order(s, md, ui, now);
	}
};

// In the shop window's own frame: its head, its figures and its foot stay
inline void LayClinic(ClinicLayout& C, const ShopLayout& L, const arpinv::Model& md, const ClinicUi& cl)
{
	C = ClinicLayout();
	if (L.goods.w <= 0)
		return; // rolled up
	const int x = L.win.x + L.S(22), top = L.card.y, bottom = L.card.B(), room = L.card.x - L.S(36) - x;
	int sw = (room - L.S(30)) / 2;
	sw = sw > L.S(400) ? L.S(400) : sw;
	const int y = top + L.S(26), gap = L.S(6), h = (bottom - y - gap * (arpinv::IMP_SLOTS - 1)) / arpinv::IMP_SLOTS;
	for (int k = 0; k < arpinv::IMP_SLOTS; k++)
		C.slot[k] = IRect(x, y + k * (h + gap), sw, h);
	C.tileW = L.tileW;
	C.gap = L.gap;
	C.tileH = L.tileH;
	const int tx = x + sw + L.S(30), tw = room - sw - L.S(30) - L.S(24);
	C.cols = (tw + C.gap) / (C.tileW + C.gap);
	C.cols = C.cols < 1 ? 1 : C.cols;
	C.rows = (bottom - y + C.gap) / (C.tileH + C.gap);
	C.rows = C.rows < 1 ? 1 : C.rows;
	C.tiles = IRect(tx, y, C.cols * (C.tileW + C.gap) - C.gap, C.rows * (C.tileH + C.gap) - C.gap);
	const arpinv::MsFit* list[arpinv::IMP_FITS];
	const int n = cl.List(md, list, arpinv::IMP_FITS);
	C.allRows = (n + C.cols - 1) / C.cols;
	const int last = C.allRows > C.rows ? C.allRows - C.rows : 0;
	C.first = cl.scroll < 0 ? 0 : (cl.scroll > last ? last : cl.scroll);
	if (last > 0)
	{
		C.up = IRect(C.tiles.R() + L.S(6), y, L.S(18), L.S(20));
		C.dn = IRect(C.up.x, C.tiles.B() - L.S(20), L.S(18), L.S(20));
	}
	C.card = L.card;
	C.order = L.order;
	const int bw = L.S(190);
	C.back = IRect(L.win.R() - L.S(22) - bw, L.tab[0].y, bw, L.tab[0].h);
}

struct ClinicPainter : ShopPainter
{
	const ClinicUi& cl;
	const ClinicLayout& C;

	ClinicPainter(arpinv::InvPainterNew& p, const Shop& shop, const Ui& u, const ShopLayout& lay, const Thing* things, int n, float t, const ClinicUi& c, const ClinicLayout& cs)
		: ShopPainter(p, shop, u, lay, things, n, t), cl(c), C(cs)
	{
	}

	void Numbers()
	{
		const arpinv::MsImplants& imp = md.ms.imp;
		Read r[3];
		r[0].cap = s.credits ? "CREDITS" : "CASH";
		arpinv::FormatMoney(r[0].val, sizeof(r[0].val), s.wallet, s.credits);
		r[0].valCol = cmdui::WARN;
		r[0].keep = 9;
		r[1].cap = "CAPACITY";
		snprintf(r[1].val, sizeof(r[1].val), "%d / %d", imp.used, imp.capacity);
		r[1].bar = imp.capacity > 0 ? fminf(1, imp.used / (float)imp.capacity) : 0;
		r[1].barCol = imp.used > imp.capacity ? cmdui::BAD : cmdui::PURPLE;
		r[1].keep = 8;
		r[2].cap = "THE DOCTOR ASKS";
		if (s.fee > 0)
			arpinv::FormatMoney(r[2].val, sizeof(r[2].val), s.fee, s.credits);
		else
			snprintf(r[2].val, sizeof(r[2].val), "nothing");
		snprintf(r[2].sub, sizeof(r[2].sub), s.fee > 0 ? "an implant" : "");
		r[2].keep = 7;
		kit.Reads(L.win.x + S(26), L.win.y + S(HEAD), C.back.x - S(18), r, 3);
		cu.Rect(L.win.x + 1.0f, L.win.y + S(HEAD + READS), L.win.w - 2.0f, 1, cmdui::LINE, 255);
		kit.Btn((float)C.back.x, (float)C.back.y, (float)C.back.w, (float)C.back.h, "BACK TO SHOP", true, Over(C.back));
	}

	void Slots()
	{
		Cap((float)C.slot[0].x, C.slot[0].y - S(15), "YOUR BODY", (float)C.slot[0].R(), nullptr, true);
		for (int k = 0; k < arpinv::IMP_SLOTS; k++)
		{
			const IRect& r = C.slot[k];
			const int kind = md.SlotKind(k);
			const bool hot = Over(r), chosen = cl.slot == k;
			const arpinv::MsTier* t = kind ? md.TierOf(kind) : nullptr;
			cmdui::Pt p[8];
			const int n = kit.Shape(p, (float)r.x, (float)r.y, (float)r.w, (float)r.h, 8, 8);
			cu.Poly(p, n, hot || chosen ? cmdui::RAISED : (kind ? cmdui::SURFACE : cmdui::VOIDC), kind || hot || chosen ? 225 : 120);
			cu.G().Exact(t && !hot && !chosen);
			cu.Outline(p, n, chosen ? fmaxf(2, S(2)) : cu.Hair(), chosen ? cmdui::ORANGE : (hot ? cmdui::PURPLE : (t ? arpinv::InvPainterNew::RgbOf(*t) : (kind ? cmdui::EDGE : cmdui::LINE))), 235);
			cu.G().Exact(false);
			const float px = fminf(54, r.h / cu.Scale() - 14), cy = r.y + r.h / 2.0f, tx = r.x + S(px + 26);
			char name[NAME_LEN] = "";
			if (kind)
			{
				md.TileName(kind, arpinv::MARK_INSTALLED, name, sizeof(name));
				kit.Item(Pic(kind, name, px), r.x + S(px / 2 + 12), cy, px);
			}
			else
				cu.Icon("implant", r.x + S(12 + px * 0.2f), cy - S(px * 0.3f), S(px * 0.6f), cmdui::LINE);
			float right = r.R() - S(12);
			if (const arpinv::MsFit* f = kind ? ClinicUi::FitOf(md, md.ms.imp.cell[k]) : nullptr)
			{
				char c[8];
				snprintf(c, sizeof(c), "%d", f->cost);
				kit.Word(right, cy, c, cmdui::F_MONO, kit.P(22), cmdui::PURPLE, cmdui::AL_RIGHT);
				right -= S(30);
			}
			kit.Word(tx, cy - S(13), arpinv::ImplantSlotName(k), cmdui::F_DISPLAY, kit.P(12, 9), chosen ? cmdui::ORANGE : cmdui::MUTED, cmdui::AL_LEFT, 0.6f, right - tx);
			inv.Tier(t, tx, cy + S(12), kind ? name : "EMPTY", cmdui::F_BODY_MED, kit.P(20), kind ? cmdui::TEXT : cmdui::FAINT, 0, right - tx);
		}
	}

	void Mine()
	{
		const arpinv::MsFit* list[arpinv::IMP_FITS];
		const int n = cl.List(md, list, arpinv::IMP_FITS);
		char t[24];
		snprintf(t, sizeof(t), "%d", n);
		Cap((float)C.tiles.x, C.tiles.y - S(15), "YOUR IMPLANTS", (float)C.tiles.R(), n ? t : nullptr, true);
		for (int i = C.first * C.cols; i < (C.first + C.rows) * C.cols; i++)
		{
			const IRect r = C.TileRect(i);
			CellLook c;
			if (i >= n)
			{
				Tile(r, c);
				continue;
			}
			const arpinv::MsFit& f = *list[i];
			const int item = f.cell < arpinv::MAX_CELLS ? md.cells[f.cell].kind : 0;
			char name[NAME_LEN], takes[24];
			md.TileName(item, 1, name, sizeof(name));
			c.name = name;
			c.pic = Pic(item, name, 64);
			cmdui::Rgb tc = cmdui::EDGE;
			if (const arpinv::MsTier* tier = md.TierOf(item))
				tc = arpinv::InvPainterNew::RgbOf(*tier), c.tier = &tc;
			c.state = cl.cell == f.cell ? cmdui::ST_SEL : (Over(r) ? cmdui::ST_HOT : cmdui::ST_NORMAL);
			c.dim = cl.slot >= 0 && f.slot != cl.slot;
			snprintf(takes, sizeof(takes), "%s", arpinv::ImplantSlotShort(f.slot));
			c.price = takes;
			c.priceCol = ClinicUi::After(md, f) > md.ms.imp.capacity ? cmdui::BAD : cmdui::PURPLE;
			Tile(r, c);
		}
		kit.Scroll((float)C.up.x, (float)C.up.w, (float)C.up.y, (float)C.dn.B(), (float)C.up.h, C.first, C.rows, C.up.w > 0 ? C.allRows : 0, Over(C.up), Over(C.dn));
	}

	void Offer()
	{
		const float x = (float)C.card.x, y = (float)C.card.y, w = (float)C.card.w, h = (float)C.card.h, ix = x + S(18), ir = x + w - S(18), step = S(24);
		const arpinv::MsFit* f = cl.Chosen(md);
		const bool in = f && ClinicUi::Installed(md, *f);
		Cap(x, y + S(9), !f ? "THE DOCTOR" : (in ? "TAKE IT OUT" : "INSTALL"), x + w, nullptr, true);
		kit.Card(x, y + S(24), w, h - S(24));
		char t[96], m[32], ls[10][128];
		if (!f)
		{
			char hint[200];
			int carried = 0;
			for (int i = 0; i < md.ms.fits; i++)
				carried += !ClinicUi::Installed(md, md.ms.fit[i]) && (cl.slot < 0 || md.ms.fit[i].slot == cl.slot);
			if (cl.slot >= 0 && !carried)
				snprintf(hint, sizeof(hint), "Nothing is installed there, and you carry no implant that fits it.");
			else if (cl.slot >= 0)
				snprintf(hint, sizeof(hint), "Nothing is installed there. Choose one of your implants for it: those that fit come first.");
			else
				snprintf(hint, sizeof(hint), "Choose a place on your body, or one of your implants. The doctor installs it, and is paid when it is done.");
			const int nl = kit.Wrap(hint, cmdui::F_BODY_MED, kit.P(21), ir - ix, ls, 8);
			for (int i = 0; i < nl; i++)
				kit.Word(ix, y + S(54.0f + i * 27), ls[i], cmdui::F_BODY_MED, kit.P(21), cmdui::MUTED);
			return;
		}
		const int item = f->cell < arpinv::MAX_CELLS ? md.cells[f->cell].kind : 0;
		const arpinv::MsTier* tier = md.TierOf(item);
		char name[NAME_LEN];
		md.ShownName(item, 1, name, sizeof(name));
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
		kit.Word(tx, y + S(132), arpinv::ImplantSlotName(f->slot), cmdui::F_BODY_BOLD, kit.P(20), in ? cmdui::GOOD : cmdui::ORANGE, cmdui::AL_LEFT, 0, ir - tx);

		// what it does, down to the sums
		const float sums = C.order.y - S(in ? 58.0f : 116.0f);
		float yy = y + S(180);
		const char* why = "";
		cl.Can(s, md, ui, now, &why);
		const float limit = sums - S(why[0] ? 44.0f : 20.0f);
		const arpinv::Kind* k = md.FindKind(item);
		if (k && k->haveDesc)
		{
			nl = kit.Wrap(k->desc, cmdui::F_BODY_MED, kit.P(20), ir - ix, ls, 10);
			for (int i = 0; i < nl && yy + step / 2 <= limit; i++, yy += step)
				kit.Word(ix, yy, ls[i], cmdui::F_BODY_MED, kit.P(20), cmdui::MUTED);
		}
		if (why[0])
			kit.Word(ix, sums - S(28), why, cmdui::F_BODY_BOLD, kit.P(20), cmdui::BAD, cmdui::AL_LEFT, 0, ir - ix);

		const int after = ClinicUi::After(md, *f);
		snprintf(t, sizeof(t), "%d > %d of %d", md.ms.imp.used, after, md.ms.imp.capacity);
		Pair(ix, ir, sums, "Capacity used", t, after > md.ms.imp.capacity ? cmdui::BAD : cmdui::TEXT);
		if (!in)
		{
			const int old = md.SlotKind(f->slot);
			char oldName[NAME_LEN] = "nothing";
			if (old)
				md.TileName(old, 1, oldName, sizeof(oldName));
			cu.Fit(t, sizeof(t), oldName, cmdui::F_MONO, kit.P(20), (ir - ix) * 0.6f);
			Pair(ix, ir, sums + S(29), "Comes out", t, old ? cmdui::WARN : cmdui::MUTED);
			Money(m, sizeof(m), s.fee);
			Pair(ix, ir, sums + S(58), "The doctor asks", s.fee > 0 ? m : "nothing", s.fee > s.wallet ? cmdui::BAD : cmdui::WARN);
		}
		if (in)
			snprintf(t, sizeof(t), "TAKE IT OUT");
		else if (s.fee > 0)
			snprintf(t, sizeof(t), "INSTALL  %s", m);
		else
			snprintf(t, sizeof(t), "INSTALL");
		kit.Btn((float)C.order.x, (float)C.order.y, (float)C.order.w, (float)C.order.h, t, cl.Can(s, md, ui, now), Over(C.order), !in, nullptr, 16, "ENTER");
	}

	void DrawClinic()
	{
		Head();
		if (ui.at.rolled)
			return;
		Numbers();
		Slots();
		Mine();
		Offer();
		static const char* const hints[] = {"CLICK|chooses", "ENTER|installs", "ESC|closes"};
		Foot(hints, 3);
	}
};
} // namespace arpshop
// ---- end H9 ARP doctor's implants ----------------------------------------------------------------------------------------------------------------
