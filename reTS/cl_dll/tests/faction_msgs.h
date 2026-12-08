// The message H9FacWin as ARP_H9Factions writes it, for test_faction.cpp and render_faction.cpp.
#pragma once

#include "../h9_faction_ui.h"

#include <string>
#include <vector>

struct Msg
{
	std::string b;
	Msg& Byte(int v)
	{
		b += (char)v;
		return *this;
	}
	Msg& Short(int v) { return Byte(v & 255).Byte((v >> 8) & 255); }
	Msg& Long(int v) { return Short(v & 0xFFFF).Short((v >> 16) & 0xFFFF); }
	Msg& Str(const char* s)
	{
		b += s;
		b += '\0';
		return *this;
	}
	h9fac::Model::Event To(h9fac::Model& m, float now = 10.0f) const { return m.OnMessage(b.data(), (int)b.size(), now); }
};

struct Who
{
	const char* name;
	int rank, here;
};
struct RankDef
{
	const char* name;
	int rights;
	int pay = 0;
};

// A whole snapshot. who: 1, 2, 3 ... in the order given
inline void Faction(h9fac::Model& m, const char* title, int flags, int own, const std::vector<RankDef>& ranks, const std::vector<Who>& people, int bank, bool open, int mark = 77, int mostPay = 500)
{
	int here = 0;
	for (const Who& p : people)
		here += p.here;
	Msg().Byte(1).Byte(flags).Byte(own).Byte((int)ranks.size()).Byte(6).Byte(here).Short((int)people.size()).Long(bank).Long(100000).Long(mostPay).Long(mark).Str(title).To(m);
	for (size_t i = 0; i < ranks.size(); i++)
		Msg().Byte(2).Byte((int)i).Byte(ranks[i].rights).Long(ranks[i].pay).Str(ranks[i].name).To(m);
	Msg().Byte(6).Byte(0).To(m);
	for (size_t i = 0; i == 0 || i < people.size(); i += 5)
	{
		const size_t n = people.size() - i < 5 ? people.size() - i : 5;
		Msg k;
		k.Byte(3).Byte(i == 0).Byte((int)n);
		for (size_t j = i; j < i + n; j++)
			k.Long((int)j + 1).Byte(people[j].rank | (people[j].here ? 128 : 0)).Str(people[j].name);
		k.To(m);
	}
	Msg().Byte(4).Byte(3).Byte(open).To(m);
}

// The faction of the drawing
inline void Drawn(h9fac::Model& m, int own, bool open = true, int mostPay = 500)
{
	Faction(m, "The Black Sun Traders", 1 | 2 | 4, own,
		{{"Leader", 31, 200}, {"Captain", 31, 150}, {"Quartermaster", 13, 120}, {"Pilot", 8, 80}, {"Trader", 0, 40}, {"Recruit", 0}},
		{{"Mara Voss", 0, 1}, {"Dex Halloran", 1, 1}, {"Ilya Kross", 2, 1}, {"Juno Pike", 3, 1}, {"Tam Orrin", 3, 0}, {"Sable Wynn", 4, 0}, {"Corvin Ash", 4, 0}, {"Nadia Reyes", 4, 0},
			{"Bo Larkin", 5, 0}, {"Wes Tolliver", 5, 0}, {"Ada Finch", 5, 0}, {"Rook Hale", 5, 0}},
		184500, open, 77, mostPay);
}
