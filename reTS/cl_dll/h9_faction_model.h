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
//   9 LIST     byte first, byte last, short factions there are, byte n, then n times: long faction, byte own (1: the player's), short members, byte members here,
//              string title, string the leader's name: all factions that players made, as many as the server sends
//  10 SIDES    byte the player's own (its team, 0: his job is of none), string the name of that job, byte n, then n times: byte team, short members (65535: not known),
//              byte here (255: not known), string title, string who leads it: the sides that are always there
#pragma once

#include <stdio.h>
#include <string.h>

namespace h9fac
{
const int MAX_RANKS = 6;
const int MAX_MEMBERS = 128;
const int MAX_INVITES = 4;
const int MAX_PEOPLE = 128;
const int MAX_LIST = 256;        // factions in the list of all
const int MAX_SIDES = 4;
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

struct Listed
{
	int num;
	int members, here; // members -1: not known yet
	bool own;
	int invite;        // 1 and up: the place of its invitation in Head::invite, plus 1
	char title[TITLE_LEN];
	char leader[NAME_LEN];
};

struct Side
{
	int team;
	int members, here; // -1: not known
	char title[TITLE_LEN];
	char leader[NAME_LEN];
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
	Listed row[MAX_LIST + MAX_INVITES + 1]; // all factions as they are shown: his own, who invites him, then by who is here, by size and by name
	int rows;
	int factions;     // that there are: more than rows when the server sends not all
	bool haveList;
	Side side[MAX_SIDES]; // the sides that are always there: a job puts a player on one
	int sides;
	int ownSide;          // the team of the player's, 0 for none
	char job[NAME_LEN];   // and his job there
	char note[NOTES][NOTE_LEN]; // the newest last
	float noteAt;
	int msgs, bad;

	// the snapshot that is coming in
	Head inHead;
	Member inMember[MAX_MEMBERS];
	int inMembers;
	Person inPerson[MAX_PEOPLE];
	int inPeople;
	Listed all[MAX_LIST], inAll[MAX_LIST];
	int alls, inAlls;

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
		EV_LIST,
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
			Order();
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
		case 9:
		{
			if (r.Byte() != 0)
				inAlls = 0;
			const bool last = r.Byte() != 0;
			const int there = r.Short(), n = r.Byte();
			for (int i = 0; i < n; i++)
			{
				Listed k;
				memset(&k, 0, sizeof(k));
				k.num = r.Long();
				k.own = r.Byte() != 0;
				k.members = r.Short();
				k.here = r.Byte();
				r.String(k.title, sizeof(k.title));
				r.String(k.leader, sizeof(k.leader));
				if (r.Bad())
					return Refuse();
				if (inAlls < MAX_LIST)
					inAll[inAlls++] = k;
			}
			if (r.Bad())
				return Refuse();
			if (!last)
				return EV_NONE;
			memcpy(all, inAll, sizeof(all));
			alls = inAlls;
			factions = there < alls ? alls : there;
			haveList = true;
			Order();
			return EV_LIST;
		}
		case 10:
		{
			Side in[MAX_SIDES];
			char name[NAME_LEN];
			const int own = r.Byte();
			r.String(name, sizeof(name));
			const int n = r.Byte();
			if (r.Bad() || n > MAX_SIDES)
				return Refuse();
			memset(in, 0, sizeof(in));
			for (int i = 0; i < n; i++)
			{
				in[i].team = r.Byte();
				in[i].members = r.Short();
				in[i].here = r.Byte();
				r.String(in[i].title, sizeof(in[i].title));
				r.String(in[i].leader, sizeof(in[i].leader));
				if (in[i].members == 65535)
					in[i].members = -1;
				if (in[i].here == 255)
					in[i].here = -1;
			}
			if (r.Bad())
				return Refuse();
			memcpy(side, in, sizeof(side));
			memcpy(job, name, sizeof(job));
			sides = n;
			ownSide = own;
			return EV_LIST;
		}
		}
		return Refuse();
	}

private:
	static char Low(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
	static bool Before(const Listed& a, const Listed& b)
	{
		if (a.own != b.own)
			return a.own;
		if (!a.invite != !b.invite)
			return a.invite != 0;
		if (a.invite)
			return a.invite < b.invite;
		if (a.here != b.here)
			return a.here > b.here;
		if (a.members != b.members)
			return a.members > b.members;
		const char *x = a.title, *y = b.title;
		while (*x && Low(*x) == Low(*y))
			x++, y++;
		return Low(*x) < Low(*y);
	}

	// The rows of the list. The player's own faction is as new as the snapshot, and an invitation has its row even when the list is older
	void Order()
	{
		bool own = false, asked[MAX_INVITES] = {};
		rows = 0;
		for (int i = 0; i < alls; i++)
		{
			Listed k = all[i];
			if (k.own && !In())
				k.own = false;
			if (k.own && !own)
				own = true;
			else
				k.own = false;
			for (int v = 0; !In() && v < head.invites; v++)
				if (head.invite[v].num == k.num && !asked[v])
				{
					asked[v] = true;
					k.invite = v + 1;
					break;
				}
			Put(k);
		}
		if (In() && !own)
		{
			Listed k;
			memset(&k, 0, sizeof(k));
			k.own = true;
			Put(k);
		}
		for (int v = 0; !In() && v < head.invites; v++)
			if (!asked[v])
			{
				Listed k;
				memset(&k, 0, sizeof(k));
				k.num = head.invite[v].num;
				k.members = -1;
				k.invite = v + 1;
				snprintf(k.title, sizeof(k.title), "%s", head.invite[v].title);
				Put(k);
			}
		if (factions < rows)
			factions = rows;
	}

	void Put(Listed& k)
	{
		if (k.own)
		{
			k.members = head.members;
			k.here = head.here;
			snprintf(k.title, sizeof(k.title), "%s", head.title);
			if (members && member[0].rank == 0)
				snprintf(k.leader, sizeof(k.leader), "%s", member[0].name);
		}
		int at = rows++;
		for (; at > 0 && Before(k, row[at - 1]); at--)
			row[at] = row[at - 1];
		row[at] = k;
	}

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
