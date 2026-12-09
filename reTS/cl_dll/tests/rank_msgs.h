// The message H9RankWin as ARP_H9Ranks writes it, with the ladders of configs\arp\ranks.ini and the pay of h9_tsrp_hive, for test_ranks.cpp.
#pragma once

#include "faction_msgs.h"
#include "../h9_rank_ui.h"

struct RankDefs
{
	const char* job;
	int need, pay;
};
static const RankDefs RANKS_MSR[] = {{"Cadet", 0, 1200}, {"Enforcer I", 10, 1500}, {"Enforcer II", 25, 1800}, {"Enforcer III", 50, 2100}, {"Ensign", 90, 2400}, {"Sergeant I", 150, 2700}, {"Sergeant II", 230, 3000},
	{"Lieutenant", 350, 3600}, {"M-Cadet", 0, 1200}, {"M-Enforcer I", 10, 1500}, {"M-Enforcer II", 25, 1800}, {"M-Enforcer III", 50, 2100}, {"M-Ensign", 90, 2400}};
static const RankDefs RANKS_INS[] = {{"Recruit", 0, 900}, {"Rebel I", 10, 1200}, {"Rebel II", 25, 1500}, {"Rebel III", 50, 1800}, {"Partisan", 90, 2100}, {"Squad Leader", 150, 2400}, {"Cell Leader", 230, 2700},
	{"Section Leader", 350, 3000}};

inline h9fac::RankModel::Event To(h9fac::RankModel& m, const Msg& k, float now = 10.0f) { return m.OnMessage(k.b.data(), (int)k.b.size(), now); }

// base: the first one's line in the file
inline void RankList(h9fac::RankModel& m, const RankDefs* d, int n, int base, const std::vector<const char*>& names)
{
	int ladder = -1;
	for (int i = 0; i < n; i += 4)
	{
		const int c = n - i < 4 ? n - i : 4;
		Msg k;
		k.Byte(1).Byte(i == 0).Byte(c);
		for (int j = i; j < i + c; j++)
		{
			if (!d[j].need || ladder < 0)
				ladder++;
			k.Byte(base + j).Byte(ladder).Long(d[j].need).Long(d[j].pay).Str(d[j].job);
		}
		To(m, k);
	}
	for (size_t i = 0; i < names.size(); i++)
		To(m, Msg().Byte(2).Byte((int)i).Str(names[i]));
}

inline h9fac::RankModel::Event RankState(h9fac::RankModel& m, int flags, int rep, int own, int strikes, int every, const char* why, const char* side, const char* job)
{
	return To(m, Msg().Byte(3).Byte(flags).Long(rep).Byte(own).Byte(strikes).Byte(every).Str(side).Str(job).Str(why));
}
inline void RankMsr(h9fac::RankModel& m) { RankList(m, RANKS_MSR, 13, 0, {"The Ministry", "Medical Division"}); }
inline void RankIns(h9fac::RankModel& m) { RankList(m, RANKS_INS, 8, 13, {}); }
