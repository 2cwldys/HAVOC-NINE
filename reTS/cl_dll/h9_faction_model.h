// ---- H9 faction window: what the server said ------------------------------------------------------------------------------------
// The player's faction as ARP_H9Factions sends it in the user message H9FacWin, with no engine, so that tests\test_faction.cpp and
// tests\render_faction.cpp use the same code as the game. A snapshot comes in parts (HEAD, RANK, INVITES, MEMBERS) that are kept aside
// until DONE, so the window never shows half of one. The server is untrusted: every count, length and number is held to the limits here.
//
// The message, its first byte the op:
//   1 HEAD     byte flags (HF_*), byte own rank, byte ranks, byte most ranks, byte members here, short members, long bank, long fee,
//              long the most a rank can be paid on a payday (0: none is paid), long the mark of the rank names (sent back with a command about a rank), string title
//   2 RANK     byte place, byte rights, long pay, string name
//   3 MEMBERS  byte first (1: the list begins), byte n, then n times: long who, byte rank (+128: here), string name
//   4 DONE     byte parts (1: HEAD, RANK and INVITES, 2: MEMBERS), byte open (1: the window comes up)
//   5 CLOSE
//   6 INVITES  byte n, then n times: long faction, string title
//   7 PEOPLE   byte first, byte last, byte n, then n times: short user id, string name: who can be invited
//   8 NOTE     string: what the server has to say to the player
#pragma once

#include <stdio.h>
#include <string.h>

namespace h9fac
{
const int MAX_RANKS = 6;
const int MAX_MEMBERS = 128;
const int MAX_INVITES = 4;
const int MAX_PEOPLE = 128;
const int RIGHTS = 5;
const int MAX_PAY = 1000000;
const int NAME_LEN = 33;
const int TITLE_LEN = 29;
const int RANK_LEN = 25;
const int NOTE_LEN = 161;
const int NOTES = 2;             // the lines of the last words
const float NOTE_TIME = 12.0f;   // seconds they stay

enum
{
	HF_CENTRAL = 1, // the books are HAVOC 9's central ones
	HF_CREDITS = 2, // money has the credit sign
	HF_MEMBER = 4,  // the player is in a faction; else HEAD has only the fee
	HF_JOB = 8,     // his job's side comes before his faction
	HF_HIDDEN = 16  // who is not a member does not read the faction on a member's plaque
};

enum
{
	RIGHT_INVITE = 1,
	RIGHT_PEOPLE = 2
};

struct Rank
{
	int rights, pay;
	char name[RANK_LEN];
};
struct Member
{
	int who;
	int rank;
	bool here;
	char name[NAME_LEN];
};
struct Invite
{
	int num;
	char title[TITLE_LEN];
};
struct Person
{
	int userid;
	char name[NAME_LEN];
};

struct Head
{
	int flags, rank, ranks, mostRanks, here, members, bank, fee, mostPay, mark;
	char title[TITLE_LEN];
	Rank rank_[MAX_RANKS];
	Invite invite[MAX_INVITES];
	int invites;
};

// The bytes of a message; past its end every read is 0 and Bad() is true.
class Reader
{
public:
	Reader(const void* p, int n) : m_p((const unsigned char*)p), m_n(n), m_at(0), m_bad(false) {}
	int Byte()
	{
		if (m_at >= m_n)
		{
			m_bad = true;
			return 0;
		}
		return m_p[m_at++];
	}
	int Short()
	{
		const int a = Byte();
		return a | (Byte() << 8);
	}
	int Long()
	{
		unsigned int v = (unsigned int)Short();
		v |= (unsigned int)Short() << 16;
		return (int)v;
	}
	// What cannot be drawn (control characters) is left out.
	void String(char* out, int size)
	{
		int n = 0;
		for (;;)
		{
			if (m_at >= m_n)
			{
				m_bad = true;
				break;
			}
			const unsigned char c = m_p[m_at++];
			if (c == 0)
				break;
			if (c >= 32 && c != 127 && n < size - 1)
				out[n++] = (char)c;
		}
		out[n] = 0;
	}
	bool Bad() const { return m_bad; }

private:
	const unsigned char* m_p;
	int m_n, m_at;
	bool m_bad;
};

struct Model
{
	bool open;
	bool have;        // a snapshot has come
	Head head;
	Member member[MAX_MEMBERS]; // by rank, who is here first, then as they came
	int members;
	Person person[MAX_PEOPLE];
	int people;
	bool havePeople;
	char note[NOTES][NOTE_LEN]; // the newest last
	float noteAt;
	int msgs, bad;

	// the snapshot that is coming in
	Head inHead;
	Member inMember[MAX_MEMBERS];
	int inMembers;
	Person inPerson[MAX_PEOPLE];
	int inPeople;

	Model() { Clear(); }
	void Clear()
	{
		memset(this, 0, sizeof(*this));
		noteAt = -100.0f;
	}

	bool In() const { return have && (head.flags & HF_MEMBER) != 0; }
	bool Leader() const { return In() && head.rank == 0; }
	int OwnRights() const { return !In() ? 0 : (head.rank == 0 ? 31 : (head.rank < head.ranks ? head.rank_[head.rank].rights : 0)); }
	const char* RankName(int r) const { return r >= 0 && r < head.ranks ? head.rank_[r].name : ""; }
	int FindMember(int who) const
	{
		for (int i = 0; i < members; i++)
			if (member[i].who == who)
				return i;
		return -1;
	}

	enum Event
	{
		EV_NONE,
		EV_STATE, // a snapshot is in
		EV_OPEN,  // and the window comes up with it
		EV_CLOSE,
		EV_PEOPLE,
		EV_NOTE
	};

	Event Refuse()
	{
		bad++;
		return EV_NONE;
	}

	Event OnMessage(const void* data, int size, float now)
	{
		Reader r(data, size);
		msgs++;
		switch (r.Byte())
		{
		case 1:
		{
			Head h;
			memset(&h, 0, sizeof(h));
			h.flags = r.Byte();
			h.rank = r.Byte();
			h.ranks = r.Byte();
			h.mostRanks = r.Byte();
			h.here = r.Byte();
			h.members = r.Short();
			h.bank = r.Long();
			h.fee = r.Long();
			h.mostPay = r.Long();
			h.mark = r.Long();
			r.String(h.title, sizeof(h.title));
			if (r.Bad() || h.ranks > MAX_RANKS || h.rank >= MAX_RANKS)
				return Refuse();
			if (h.mostRanks > MAX_RANKS)
				h.mostRanks = MAX_RANKS;
			if (h.mostPay < 0 || h.mostPay > MAX_PAY)
				h.mostPay = h.mostPay < 0 ? 0 : MAX_PAY;
			inHead = h;
			return EV_NONE;
		}
		case 2:
		{
			const int at = r.Byte();
			Rank k;
			k.rights = r.Byte() & 31;
			k.pay = r.Long();
			if (k.pay < 0 || k.pay > MAX_PAY)
				k.pay = k.pay < 0 ? 0 : MAX_PAY;
			r.String(k.name, sizeof(k.name));
			if (r.Bad() || at >= MAX_RANKS)
				return Refuse();
			inHead.rank_[at] = k;
			return EV_NONE;
		}
		case 3:
		{
			if (r.Byte() != 0)
				inMembers = 0;
			const int n = r.Byte();
			for (int i = 0; i < n; i++)
			{
				Member m;
				m.who = r.Long();
				const int b = r.Byte();
				m.rank = b & 127;
				m.here = (b & 128) != 0;
				r.String(m.name, sizeof(m.name));
				if (r.Bad() || m.rank >= MAX_RANKS)
					return Refuse();
				if (inMembers < MAX_MEMBERS)
					inMember[inMembers++] = m;
			}
			return EV_NONE;
		}
		case 4:
		{
			const int parts = r.Byte();
			const bool up = r.Byte() != 0;
			if (r.Bad())
				return Refuse();
			if (parts & 1)
				head = inHead;
			if (parts & 2)
				Sort();
			have = true;
			if (!up || open)
				return EV_STATE;
			open = true;
			return EV_OPEN;
		}
		case 5:
			if (!open)
				return EV_NONE;
			open = false;
			return EV_CLOSE;
		case 6:
		{
			const int n = r.Byte();
			inHead.invites = 0;
			for (int i = 0; i < n; i++)
			{
				Invite v;
				v.num = r.Long();
				r.String(v.title, sizeof(v.title));
				if (r.Bad())
					return Refuse();
				if (inHead.invites < MAX_INVITES)
					inHead.invite[inHead.invites++] = v;
			}
			return EV_NONE;
		}
		case 7:
		{
			if (r.Byte() != 0)
				inPeople = 0;
			const bool last = r.Byte() != 0;
			const int n = r.Byte();
			for (int i = 0; i < n; i++)
			{
				Person p;
				p.userid = r.Short();
				r.String(p.name, sizeof(p.name));
				if (r.Bad())
					return Refuse();
				if (inPeople < MAX_PEOPLE)
					inPerson[inPeople++] = p;
			}
			if (!last)
				return EV_NONE;
			people = inPeople;
			memcpy(person, inPerson, sizeof(person));
			havePeople = true;
			return EV_PEOPLE;
		}
		case 8:
		{
			char text[NOTE_LEN];
			r.String(text, sizeof(text));
			if (r.Bad() || !text[0])
				return Refuse();
			// the line before goes up while it is still shown
			if (now - noteAt < NOTE_TIME && now >= noteAt)
				memcpy(note[0], note[1], sizeof(note[0]));
			else
				note[0][0] = 0;
			memcpy(note[1], text, sizeof(text));
			noteAt = now;
			return EV_NOTE;
		}
		}
		return Refuse();
	}

private:
	void Sort()
	{
		members = 0;
		for (int r = 0; r < MAX_RANKS; r++)
			for (int away = 0; away < 2; away++)
				for (int i = 0; i < inMembers; i++)
					if (inMember[i].rank == r && inMember[i].here == (away == 0))
						member[members++] = inMember[i];
	}
};

// 1234567 as 1,234,567; with the credit sign and a space, or the dollar sign
inline void Money(char* out, int size, int amount, bool credits)
{
	char digits[16], text[24];
	const bool minus = amount < 0;
	snprintf(digits, sizeof(digits), "%u", minus ? 0u - (unsigned int)amount : (unsigned int)amount);
	const int n = (int)strlen(digits);
	int k = 0;
	for (int i = 0; i < n; i++)
	{
		if (i && (n - i) % 3 == 0)
			text[k++] = ',';
		text[k++] = digits[i];
	}
	text[k] = 0;
	snprintf(out, size, "%s%s%s", minus ? "-" : "", credits ? "\xA2 " : "$", text);
}
} // namespace h9fac
