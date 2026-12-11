// ---- H9 bank window -------------------------------------------------------------------------------------------------------------
// The bank and the ATM of an Apollo RP server as a window: the wallet, the bank account, an amount and what is done with it. With no engine:
// h9_faction.cpp gives it its panel, the mouse and the keys, tests\test_bank.cpp tests it. It is drawn with the faction window's drawing.
//
// The server (ARP_NPCs, arp_h9_bank_window) sends the message H9BankWin to a game whose userinfo key _h9bank is 1 and takes the commands
// "h9bank ..." back. A command is a wish: the place, the sums and the card are looked at there. The message, its first byte the op:
//   1 STATE  byte flags (BF_*), long wallet, long bank account, then for the ATM Card and the Debit Card: byte how many he has, short its price
//   2 NOTE   byte (1: it was refused), string: what the server has to say
//   3 CLOSE
//
// The player moves the window by its title bar and sizes it at its edges and corners. It has no lists, so it grows as a whole, in steps: the
// fonts of every size stay in memory.
#pragma once

#include "h9_faction_ui.h"

namespace h9fac
{
enum
{
	BF_ATM = 1,     // an ATM, which sells no cards
	BF_CREDITS = 2, // money has the credit sign
	BF_FACTION = 4, // the player's faction has a bank
	BF_ROB = 8,     // this bank can be robbed
	BF_OPEN = 16,   // the window comes up
	BF_STORE = 32   // the player has a storage here
};

const int CARDS = 2;
const int AMOUNT_MAX = 9; // digits
const int QUICK[] = {10, 20, 50, 100, 250, 500, 1000};
const int QUICKS = 7;

struct BankModel
{
	bool open;
	int flags, wallet, account;
	int card[CARDS], price[CARDS];
	char note[NOTE_LEN];
	bool refused;
	float noteAt;
	int bad;

	BankModel() { Clear(); }
	void Clear()
	{
		memset(this, 0, sizeof(*this));
		noteAt = -100.0f;
	}

	enum Event
	{
		EV_NONE,
		EV_STATE,
		EV_OPEN,
		EV_CLOSE
	};

	Event OnMessage(const void* data, int size, float now)
	{
		Reader r(data, size);
		switch (r.Byte())
		{
		case 1:
		{
			BankModel m = *this;
			m.flags = r.Byte();
			m.wallet = r.Long();
			m.account = r.Long();
			for (int i = 0; i < CARDS; i++)
			{
				m.card[i] = r.Byte();
				m.price[i] = r.Short();
			}
			if (r.Bad())
				break;
			const bool up = !open && (m.flags & BF_OPEN) != 0;
			m.open = open || up;
			if (up)
				m.note[0] = 0;
			*this = m;
			return up ? EV_OPEN : EV_STATE;
		}
		case 2:
		{
			char text[NOTE_LEN];
			const bool no = r.Byte() != 0;
			r.String(text, sizeof(text));
			if (r.Bad())
				break;
			// the credit sign has a space after it, as in the window's other sums
			int n = 0;
			for (const char* s = text; *s && n < NOTE_LEN - 2; s++)
			{
				note[n++] = *s;
				const char* d = s + (s[1] == '-' ? 2 : 1);
				if (*s == '\xA2' && *d >= '0' && *d <= '9')
					note[n++] = ' ';
			}
			note[n] = 0;
			refused = no;
			noteAt = now;
			return EV_STATE;
		}
		case 3: open = false; return EV_CLOSE;
		}
		bad++;
		return EV_NONE;
	}
};

// A window that has no lists and grows as a whole, in steps of the size it has at first: the bank window and the rank window (h9_rank_ui.h).
// wide and high are its size in the units of 1280 x 720.
class WholeUi : protected Ui
{
public:
	using Ui::ax;
	using Ui::ay;
	using Ui::cmd;
	using Ui::hit;
	using Ui::hits;
	using Ui::hold;
	using Ui::OffScreen;
	using Ui::place;
	using Ui::placed;
	using Ui::Release;
	using Ui::Reset;
	using Ui::wantClose;
	using Ui::wantMin;
	using Ui::minimizable;
	using Ui::rolled;
	using Ui::Roll;
	using Ui::Tall;

protected:
	static constexpr int STEPS = 12;
	static constexpr float BASE = 560; // place.w is for a window this wide: one whose width changes keeps the size of its letters

	// Where it lies on a screen: never off it
	arpinv::IRect WholeRect(float wide, float high, int sw, int sh) const
	{
		const float s = Size(wide, high, sw, sh), f = place.sw ? Scale(sw, sh) / Scale(place.sw, place.sh) : 1.0f;
		const int w = (int)(wide * s), h = (int)(high * s);
		arpinv::IRect r((sw - w) / 2, (sh - h) / 2, w, h);
		arpinv::ShiftWindow(r, nullptr, 0, sw, sh, place.sw ? (int)(place.dx * f) : ax, place.sw ? (int)(place.dy * f) : ay);
		return r;
	}

	// The nearest step to a size that the screen has the room for
	static float Step(float s, float wide, float high, int sw, int sh)
	{
		const float one = Scale(sw, sh) / STEPS, a = sw / wide, b = sh / high, most = a < b ? a : b;
		const int n = Clamp((int)(s / one + 0.5f), (int)(Least(sw, sh) / one + 0.999f), (int)(most / one + 0.001f));
		return n * one;
	}

	float Size(float wide, float high, int sw, int sh) const
	{
		const float s = Scale(sw, sh);
		return place.w ? Step(place.w / BASE * s / Scale(place.sw, place.sh), wide, high, sw, sh) : s;
	}

	int WholeHoldAt(float wide, float high, int x, int y) const { return m_sw ? HoldIn(WholeRect(wide, high, m_sw, m_sh), x, y) : 0; }

	void WholeMove(float wide, float high, int x, int y)
	{
		mx = x;
		my = y;
		if (hold)
			HoldTo(wide, high, x, y);
	}

	// What is clicked; nullptr: nothing, and an edge or the title bar may be held from now on
	const Hit* WholePress(float wide, float high, int x, int y)
	{
		mx = x;
		my = y;
		for (int i = hits - 1; i >= 0; i--)
			if (In(hit[i], x, y))
				return &hit[i];
		hold = WholeHoldAt(wide, high, x, y);
		m_holdX = x;
		m_holdY = y;
		m_from = WholeRect(wide, high, m_sw, m_sh);
		return nullptr;
	}

	// The window's place and size for this frame, and its background
	void WholeBegin(Canvas& c, float wide, float high)
	{
		m_c = &c;
		hits = 0;
		m_sw = c.Width();
		m_sh = c.Height();
		m_s = c.scale = Size(wide, high, m_sw, m_sh);
		const arpinv::IRect r = WholeRect(wide, high, m_sw, m_sh);
		m_ox = (float)r.x;
		m_oy = (float)r.y;
		m_dw = wide - 1000;
		m_dh = high - 580;
		c.stopY = rolled ? Y(BAR) : 0;
		Ui::Back(hold ? hold : WholeHoldAt(wide, high, mx, my));
	}

private:
	// The held window follows the cursor. The edge or corner across from the held one stays.
	void HoldTo(float wide, float high, int x, int y)
	{
		const int ddx = x - m_holdX, ddy = y - m_holdY;
		arpinv::IRect r = m_from;
		if (hold != HOLD_ALL)
		{
			const float a = (r.w + (hold & HOLD_RIGHT ? ddx : -ddx)) / wide, b = (r.h + (hold & HOLD_LOW ? ddy : -ddy)) / high;
			const bool across = (hold & (HOLD_LEFT | HOLD_RIGHT)) != 0, down = (hold & (HOLD_TOP | HOLD_LOW)) != 0;
			const float s = Step(across && down ? (a > b ? a : b) : across ? a : b, wide, high, m_sw, m_sh);
			const int w = (int)(wide * s), h = (int)(high * s);
			r = arpinv::IRect(hold & HOLD_LEFT ? r.R() - w : r.x, hold & HOLD_TOP ? r.B() - h : r.y, w, h);
		}
		arpinv::ShiftWindow(r, nullptr, 0, m_sw, m_sh, hold == HOLD_ALL ? ddx : 0, hold == HOLD_ALL ? ddy : 0);
		const arpinv::IRect now = WholeRect(wide, high, m_sw, m_sh);
		if (r.x == now.x && r.y == now.y && r.w == now.w)
			return;
		if (hold != HOLD_ALL || place.w)
		{
			place.w = (int)(r.w * (BASE / wide) + 0.5f);
			place.h = r.h;
		}
		place.dx = r.x - (m_sw - r.w) / 2;
		place.dy = r.y - (m_sh - r.h) / 2;
		place.sw = m_sw;
		place.sh = m_sh;
		placed = true;
	}
};

class BankUi : public WholeUi
{
public:
	enum
	{
		B_IN = 1, // arg 1: all of it
		B_OUT,
		B_QUICK,  // arg: its place in QUICK
		B_CARD,   // arg: 0 the ATM Card, 1 the Debit Card
		B_STORE,
		B_FACTION,
		B_ROB,
		B_CLOSE,
		B_MIN, // the window is minimized (h9_minimize.h)
		B_ROLL // it is rolled up to its title bar, or down again
	};

	using Ui::typed; // the amount

	static float High(const BankModel& m)
	{
		const bool atm = (m.flags & BF_ATM) != 0;
		const int more = (m.flags & BF_STORE ? 1 : 0) + (m.flags & BF_FACTION ? 1 : 0) + (!atm && (m.flags & BF_ROB) ? 1 : 0);
		return (atm ? 372.0f : 436.0f) + (more + 1) / 2 * 44.0f;
	}

	void MouseMove(const BankModel& m, int x, int y) { WholeMove(WIDE, High(m), x, y); }

	void Press(const BankModel& m, int x, int y)
	{
		if (const Hit* k = WholePress(WIDE, High(m), x, y))
			Do(k->act, k->arg);
	}

	void Char(int c)
	{
		const int n = (int)strlen(typed);
		if (c < '0' || c > '9' || n >= AMOUNT_MAX || (c == '0' && !n))
			return;
		typed[n] = (char)c;
		typed[n + 1] = 0;
	}

	void Back()
	{
		if (typed[0])
			typed[strlen(typed) - 1] = 0;
	}

	void Draw(Canvas& c, const BankModel& m, float now)
	{
		const float high = High(m);
		const bool atm = (m.flags & BF_ATM) != 0, credits = (m.flags & BF_CREDITS) != 0;
		WholeBegin(c, WIDE, high);
		Text(28, 18, atm ? "ATM" : "BANK", LIT, F21B);
		if (minimizable)
		{
			RollButton(440, B_ROLL);
			Button(472, 18, 28, 28, "_", true, TXT, B_MIN);
		}
		Button(504, 18, 28, 28, "X", true, TXT, B_CLOSE);
		HLine(28, 532, 58, RAIL);
		Sum(28, "WALLET", m.wallet, credits);
		Sum(286, "BANK ACCOUNT", m.account, credits);

		const Col box = {4, 2, 10};
		const int amount = Number(typed);
		char s[48];
		Text(28, 141, "AMOUNT", DET, F11);
		Box(28, 160, 504, 36, box, 230, LIT);
		snprintf(s, sizeof(s), "%s%s", typed, (int)(now * 2) & 1 ? "" : "|");
		Text(40, 168, s, TXT, F16);
		for (int i = 0; i < QUICKS; i++)
		{
			Money(s, sizeof(s), QUICK[i], credits);
			Button(28 + i * 72.8f, 204, 67, 28, s, true, TXT, B_QUICK, i);
		}
		Button(28, 246, 168, 36, "DEPOSIT  >", amount > 0 && amount <= m.wallet, TXT, B_IN);
		Button(202, 246, 72, 36, "ALL", m.wallet > 0, TXT, B_IN, 1);
		Button(286, 246, 168, 36, "<  WITHDRAW", amount > 0 && amount <= m.account, TXT, B_OUT);
		Button(460, 246, 72, 36, "ALL", m.account > 0, TXT, B_OUT, 1);
		if (now - m.noteAt < NOTE_TIME)
			Text(28, 294, m.note, m.refused ? WARN : OK, F12, 504);

		float y = 322;
		if (atm)
			y += 6;
		else
		{
			HLine(28, 532, y, EDGE);
			Card(28, y + 14, "ATM Card", m, 0);
			Card(286, y + 14, "Debit Card", m, 1);
			y += 70;
		}
		// two in a row
		int n = 0;
		auto more = [&](const char* text, Col col, int act) {
			Button(n & 1 ? 286.0f : 28.0f, y + n / 2 * 44.0f, 246, 32, text, true, col, act);
			n++;
		};
		if (m.flags & BF_STORE)
			more("YOUR STORAGE ...", TXT, B_STORE);
		if (m.flags & BF_FACTION)
			more("THE FACTION'S BANK ...", TXT, B_FACTION);
		if (!atm && (m.flags & BF_ROB))
			more("ROB THE BANK", BAD, B_ROB);
		Text(28, high - 34, "TYPE AN AMOUNT OR CLICK ONE     ESC CLOSES", DET, F11);
		EndBar(WIDE);
	}

	arpinv::IRect Rect(const BankModel& m, int sw, int sh) const { return WholeRect(WIDE, High(m), sw, sh); }

private:
	static constexpr float WIDE = 560;

	void Do(int act, int arg)
	{
		switch (act)
		{
		case B_IN:
		case B_OUT: snprintf(cmd, sizeof(cmd), "h9bank %s %s", act == B_IN ? "in" : "out", arg ? "all" : typed); break;
		case B_QUICK: snprintf(typed, sizeof(typed), "%d", QUICK[arg]); break;
		case B_CARD: snprintf(cmd, sizeof(cmd), "h9bank buy %d", arg + 1); break;
		case B_STORE: snprintf(cmd, sizeof(cmd), "h9bank store"); break;
		case B_FACTION: snprintf(cmd, sizeof(cmd), "h9bank faction"); break;
		case B_ROB: snprintf(cmd, sizeof(cmd), "h9bank rob"); break;
		case B_CLOSE: wantClose = true; break;
		case B_MIN: wantMin = true; break;
		case B_ROLL: Roll(!rolled); break;
		}
	}

	void Sum(float x, const char* label, int money, bool credits)
	{
		char s[32];
		Money(s, sizeof(s), money, credits);
		Box(x, 72, 246, 60, NIGHT, 170, RAIL);
		Text(x + 14, 81, label, DET, F11);
		Text(x + 14, 97, s, TXT, F21B, 218);
	}

	void Card(float x, float y, const char* name, const BankModel& m, int i)
	{
		char s[32], b[48];
		Box(x, y, 246, 42, NIGHT, 160, EDGE);
		Text(x + 12, y + 4, name, TXT, F13);
		if (m.card[i])
			snprintf(s, sizeof(s), "you have %d", m.card[i]);
		else
			snprintf(s, sizeof(s), "you have none");
		Text(x + 12, y + 21, s, DET, F11);
		Money(s, sizeof(s), m.price[i], (m.flags & BF_CREDITS) != 0);
		snprintf(b, sizeof(b), "BUY  %s", s);
		Button(x + 136, y + 7, 100, 28, b, m.wallet >= m.price[i], TXT, B_CARD, i);
	}
};
} // namespace h9fac
// ---- end H9 bank window ---------------------------------------------------------------------------------------------------------
