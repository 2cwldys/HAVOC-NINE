// ---- H9 rank window -------------------------------------------------------------------------------------------------------------
// The ranks that a recruiter of the Republic or the Insurrection offers, as a window: the player's rank and reputation, a bar to the next
// rank, and every ladder of that side from its lowest rank to its highest. With no engine: h9_faction.cpp gives it its panel, the mouse and
// the keys, tests\test_ranks.cpp tests it. It is drawn, moved and sized as the bank window.
//
// The server (ARP_H9Ranks, arp_h9_ranks_window) sends the message H9RankWin to a game whose userinfo key _h9rank is 2 and takes the commands
// "h9rank take <line>" and "h9rank close" back. "take" is a wish: the place, the membership and the reputation are looked at there. The
// message, its first byte the op:
//   1 LINES   byte (1: the first of a new list), byte how many, then each: byte its line, byte its ladder, long the reputation it needs,
//             long its pay an hour, string the job. Lowest rank first, ladder after ladder
//   2 LADDER  byte the ladder, string its name
//   3 STATE   byte flags (RF_*), long reputation, byte the line that is his rank (255: none is), byte innocents killed, byte how many cost a
//             rank (0: none do), string the side, string his job, string why the side does not take him in (empty: it does, or he is a member)
//   4 NOTE    byte (1: it was refused), string: what the server has to say
//   5 CLOSE
#pragma once

#include "h9_bank_ui.h"

namespace h9fac
{
enum
{
	RF_CREDITS = 1, // money has the credit sign
	RF_MEMBER = 2,  // he serves this side
	RF_OPEN = 4     // the window comes up
};

const int RANK_LINES = 64;
const int RANK_NAME = 33;
const int RANK_NONE = 255;

struct RankLine
{
	int line, ladder, need, pay;
	char job[RANK_NAME];
};

struct RankModel
{
	bool open;
	int lines;
	RankLine list[RANK_LINES];
	char ladder[RANK_LINES][RANK_NAME];
	int flags, rep, own, strikes, every;
	char side[40], job[RANK_NAME], why[128];
	char note[NOTE_LEN];
	bool refused;
	float noteAt;
	int bad;

	RankModel() { Clear(); }
	void Clear()
	{
		memset(this, 0, sizeof(*this));
		own = RANK_NONE;
		noteAt = -100.0f;
	}

	enum Event
	{
		EV_NONE,
		EV_STATE,
		EV_OPEN,
		EV_CLOSE
	};

	// The place of his rank in the list, -1: none
	int Own() const
	{
		for (int i = 0; i < lines && own != RANK_NONE; i++)
			if (list[i].line == own)
				return i;
		return -1;
	}
	// The next rank of his ladder, -1: none
	int Next() const
	{
		const int i = Own();
		return i >= 0 && i + 1 < lines && list[i + 1].ladder == list[i].ladder ? i + 1 : -1;
	}
	bool Member() const { return (flags & RF_MEMBER) != 0; }
	bool Reached(int i) const { return Member() && rep >= list[i].need; }
	bool CanTake(int i) const { return Reached(i) && own != RANK_NONE && list[i].line != own; }

	Event OnMessage(const void* data, int size, float now)
	{
		Reader r(data, size);
		switch (r.Byte())
		{
		case 1:
		{
			const bool first = r.Byte() != 0;
			const int n = r.Byte(), from = first ? 0 : lines;
			if (from + n > RANK_LINES)
				break;
			RankLine in[RANK_LINES];
			bool good = true;
			for (int i = 0; i < n && !r.Bad(); i++)
			{
				in[i].line = r.Byte();
				in[i].ladder = r.Byte();
				in[i].need = r.Long();
				in[i].pay = r.Long();
				r.String(in[i].job, RANK_NAME);
				good = good && in[i].line < RANK_LINES && in[i].ladder < RANK_LINES;
			}
			if (r.Bad() || !good)
				break;
			if (first)
				memset(ladder, 0, sizeof(ladder));
			memcpy(list + from, in, n * sizeof(in[0]));
			lines = from + n;
			return EV_STATE;
		}
		case 2:
		{
			char name[RANK_NAME];
			const int at = r.Byte();
			r.String(name, sizeof(name));
			if (r.Bad() || at >= RANK_LINES)
				break;
			snprintf(ladder[at], RANK_NAME, "%s", name);
			return EV_STATE;
		}
		case 3:
		{
			char title[sizeof(side)], post[sizeof(job)], reason[sizeof(why)];
			const int f = r.Byte(), reputation = r.Long(), line = r.Byte(), killed = r.Byte(), cost = r.Byte();
			r.String(title, sizeof(title));
			r.String(post, sizeof(post));
			r.String(reason, sizeof(reason));
			if (r.Bad())
				break;
			const bool up = !open && (f & RF_OPEN) != 0;
			flags = f;
			rep = reputation < 0 ? 0 : reputation;
			own = line;
			strikes = killed;
			every = cost;
			snprintf(side, sizeof(side), "%s", title);
			snprintf(job, sizeof(job), "%s", post);
			snprintf(why, sizeof(why), "%s", reason);
			if (up)
				note[0] = 0;
			open = open || up;
			return up ? EV_OPEN : EV_STATE;
		}
		case 4:
		{
			char text[NOTE_LEN];
			const bool no = r.Byte() != 0;
			r.String(text, sizeof(text));
			if (r.Bad())
				break;
			snprintf(note, sizeof(note), "%s", text);
			refused = no;
			noteAt = now;
			return EV_STATE;
		}
		case 5: open = false; return EV_CLOSE;
		}
		bad++;
		return EV_NONE;
	}
};

class RankUi : public WholeUi
{
public:
	enum
	{
		R_TAKE = 1, // arg: the line
		R_PAGE,     // arg: the page
		R_CLOSE,
		R_MIN, // the window is minimized (h9_minimize.h)
		R_ROLL // it is rolled up to its title bar, or down again
	};
	static constexpr int ROWS = 8; // ranks in a column: a longer ladder goes on in the next one
	static constexpr int SEEN = 2; // columns in the window: more are on further pages

	int page;

	RankUi() : page(0) {}

	struct Column
	{
		int from, n;
	};
	static int Columns(const RankModel& m, Column* out)
	{
		int k = 0;
		for (int i = 0; i < m.lines; i++)
		{
			if (!i || m.list[i].ladder != m.list[i - 1].ladder || out[k - 1].n == ROWS)
				out[k++] = {i, 0};
			out[k - 1].n++;
		}
		return k;
	}

	static float Wide(const RankModel& m)
	{
		Column c[RANK_LINES];
		return Columns(m, c) > 1 ? 900.0f : 560.0f;
	}
	static float High(const RankModel& m)
	{
		Column c[RANK_LINES];
		int most = 1;
		for (int i = Columns(m, c) - 1; i >= 0; i--)
			most = c[i].n > most ? c[i].n : most;
		char s[160];
		return TOP + most * ROW + (Risk(m, s, sizeof(s)) ? STRIP : 0) + LOW;
	}

	// The page that has the player's rank
	void Open(const RankModel& m)
	{
		Column c[RANK_LINES];
		const int at = m.Own();
		page = 0;
		for (int i = Columns(m, c) - 1; i >= 0; i--)
			if (at >= c[i].from && at < c[i].from + c[i].n)
				page = i / SEEN;
	}

	void MouseMove(const RankModel& m, int x, int y) { WholeMove(Wide(m), High(m), x, y); }

	void Press(const RankModel& m, int x, int y)
	{
		const Hit* k = WholePress(Wide(m), High(m), x, y);
		if (!k)
			return;
		switch (k->act)
		{
		case R_TAKE: snprintf(cmd, sizeof(cmd), "h9rank take %d", k->arg); break;
		case R_PAGE: page = k->arg; break;
		case R_CLOSE: wantClose = true; break;
		case R_MIN: wantMin = true; break;
		case R_ROLL: Roll(!rolled); break;
		}
	}

	arpinv::IRect Rect(const RankModel& m, int sw, int sh) const { return WholeRect(Wide(m), High(m), sw, sh); }

	void Draw(Canvas& c, const RankModel& m, float now)
	{
		const float wide = Wide(m), high = High(m), right = wide - 28;
		char s[160];
		WholeBegin(c, wide, high);
		Upper(s, sizeof(s), m.side);
		const float shift = minimizable ? 64 : 0; // the "^" and the "_" stand left of the X
		Title(s, right - 148 - shift);
		if (c.look)
			c.look->Chip(X(right - 40 - shift), Y(32), "RANKS");
		else
			Right(right - 40 - shift, 25, "RANKS", DET, F12B);
		if (minimizable)
		{
			RollButton(right - 92, R_ROLL);
			Button(right - 60, 18, 28, 28, "_", true, TXT, R_MIN);
		}
		Button(right - 28, 18, 28, 28, "X", true, TXT, R_CLOSE);
		HLine(28, right, 58, RAIL);

		const float half = (right - 40) / 2;
		snprintf(s, sizeof(s), "%d", m.rep);
		Label(28, half, "YOUR RANK", m.Member() ? m.job : "Not a member", m.Member() ? TXT : DET);
		Label(40 + half, half, "YOUR REPUTATION", s, TXT);
		if (Reason(m, s, sizeof(s)))
			Strip(132, right, s, WARN, 42);
		else
			Progress(m, right);

		Column col[RANK_LINES];
		const int all = Columns(m, col), pages = (all + SEEN - 1) / SEEN;
		page = Clamp(page, 0, pages > 0 ? pages - 1 : 0);
		for (int i = 0; i < SEEN && page * SEEN + i < all; i++)
			Ladder(m, col[page * SEEN + i], 28 + i * 434.0f, all > 1 ? 410.0f : right - 28);

		if (Risk(m, s, sizeof(s)))
			Strip(high - LOW - STRIP + 2, right, s, m.every - m.strikes <= 1 ? BAD : WARN);
		if (now - m.noteAt < NOTE_TIME)
			Text(28, high - 56, m.note, m.refused ? WARN : OK, F12, right - 28);
		Foot(high - 32, high - 42, right, "TAKE A RANK THAT YOUR REPUTATION HAS REACHED     ESC CLOSES", right - 28 - (pages > 1 ? 130 : 0));
		if (pages > 1)
		{
			snprintf(s, sizeof(s), "%d / %d", page + 1, pages);
			Button(right - 118, high - 38, 28, 24, "<", page > 0, TXT, R_PAGE, page - 1);
			Mid(right - 59, high - 34, s, DET, F12);
			Button(right - 28, high - 38, 28, 24, ">", page + 1 < pages, TXT, R_PAGE, page + 1);
		}
		EndBar(wide);
	}

	// Why he can take none: in the place of the bar
	static bool Reason(const RankModel& m, char* out, int size)
	{
		if (!m.Member())
			snprintf(out, size, "%s", m.why[0] ? m.why : "The ranks are for members. Join first.");
		else if (m.own == RANK_NONE)
			snprintf(out, size, "Your rank was given to you by your superiors. Only they can change it.");
		else
			return false;
		return true;
	}

	// What the innocents he killed put at risk: his rank, or with the lowest one of a ladder his place
	static bool Risk(const RankModel& m, char* out, int size)
	{
		const int left = m.every - m.strikes, at = m.Own();
		if (!m.Member() || m.every < 1 || m.strikes < 1)
			return false;
		const char* what = at >= 0 && !m.list[at].need ? "place: you are dismissed then" : "rank";
		if (left > 1)
			snprintf(out, size, "Innocents killed: %d of %d. %d more cost your %s.", m.strikes, m.every, left, what);
		else
			snprintf(out, size, "Innocents killed: %d of %d. One more costs your %s.", m.strikes, m.every, what);
		return true;
	}

private:
	static constexpr float TOP = 206, ROW = 36, STRIP = 34, LOW = 64;

	static void Upper(char* out, int size, const char* s)
	{
		int i = 0;
		for (; s[i] && i < size - 1; i++)
			out[i] = s[i] >= 'a' && s[i] <= 'z' ? (char)(s[i] - 32) : s[i];
		out[i] = 0;
	}

	void Label(float x, float w, const char* label, const char* text, const Col& c)
	{
		Box(x, 70, w, 56, NIGHT, 170, RAIL);
		Text(x + 14, 77, label, DET, F11);
		Text(x + 14, 92, text, c, F21B, w - 28);
	}

	// The bar to the next rank of his ladder
	void Progress(const RankModel& m, float right)
	{
		char s[96];
		const int next = m.Next();
		if (!m_c->look)
			Box(28, 154, right - 28, 12, NIGHT, 200, RAIL);
		if (next < 0)
		{
			Text(28, 133, "You have the highest rank of this ladder", OK, F12);
			Full(right, 1, OK);
			return;
		}
		const RankLine& k = m.list[next];
		const bool there = m.rep >= k.need;
		if (there)
			snprintf(s, sizeof(s), "%s is open to you", k.job);
		else
			snprintf(s, sizeof(s), "Next rank: %s, %d more reputation", k.job, k.need - m.rep);
		Text(28, 133, s, there ? OK : TXT, F12, right - 148);
		snprintf(s, sizeof(s), "%d / %d", m.rep, k.need);
		Right(right, 133, s, there ? OK : TXT, F12B);
		if (m.rep > 0 || there)
			Full(right, there ? 1.0f : (float)m.rep / k.need, there ? OK : LIT);
		else if (m_c->look)
			Full(right, 0, LIT);
	}

	void Full(float right, float part, const Col& c)
	{
		if (m_c->look)
			m_c->look->Progress(X(28), Y(155), X(right) - X(28), Y(165) - Y(155), part, c);
		else
			Fill(30, 156, (right - 32) * part, 8, c, 220);
	}

	void Ladder(const RankModel& m, const Column& col, float x, float w)
	{
		char s[64];
		const int ladder = m.list[col.from].ladder;
		const bool more = col.from > 0 && m.list[col.from - 1].ladder == ladder; // it began in the column before
		const float act = x + w - 92, need = act - 14, pay = need - 88;
		Upper(s, sizeof(s), m.ladder[ladder][0] ? m.ladder[ladder] : "Ranks");
		Text(x, 182, s, LIT, F13B, pay - 76 - x);
		Right(pay, 184, "PAY / HOUR", DET, F11);
		Right(need, 184, "REPUTATION", DET, F11);
		for (int i = 0; i < col.n; i++)
		{
			const int at = col.from + i;
			const RankLine& k = m.list[at];
			const float y = TOP + i * ROW;
			const bool own = k.line == m.own, take = m.CanTake(at), got = own || m.Reached(at);
			const Col& text = own || take ? TXT : OFFTEXT;
			Box(x + 26, y, w - 26, 32, own ? HOT : NIGHT, 150, own ? LIT : EDGE);
			if (i || more)
				Fill(x + 8, i ? y + 20 - ROW : y, 2, i ? ROW - 8 : 12, got ? LIT : OFFLINE, 255);
			Dot(x + 5, y + 12, own ? OK : got ? LIT : OFFLINE);
			Text(x + 38, y + 7, k.job, text, own ? F14B : F14, pay - 66 - (x + 38));
			Money(s, sizeof(s), k.pay, (m.flags & RF_CREDITS) != 0);
			Right(pay, y + 8, s, text, F13);
			snprintf(s, sizeof(s), "%d", k.need);
			Right(need, y + 8, s, text, F13);
			if (own)
				Mid(act + 44, y + 9, "YOUR RANK", OK, F12B);
			else
				Button(act, y + 4, 88, 24, "TAKE", take, OK, R_TAKE, k.line);
		}
	}

	// high 42: room for a text of two lines
	void Strip(float y, float right, const char* s, const Col& c, float high = 28)
	{
		Box(28, y, right - 28, high, NIGHT, 190, c);
		if (high > 28 && m_c->TextW(F12, s) > (int)((right - 52) * m_s))
			Wrapped(40, y + 5, s, c, F12, right - 52, 16);
		else
		{
			const float in = m_c->look ? 18.0f : 0.0f; // the new look's sign before the words
			if (m_c->look)
				m_c->look->Warning(X(40), Y(y + high / 2), c);
			Text(40 + in, y + high / 2 - 8, s, c, F12, right - 52 - in);
		}
	}
};
} // namespace h9fac
// ---- end H9 rank window ---------------------------------------------------------------------------------------------------------
