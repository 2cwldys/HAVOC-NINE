// H9 -- what share of a hit's damage the legs take (player.cpp, CBasePlayer::TraceAttack; docs/STRATEGY.txt 10.2l). TS halves every hit on
// them, a blast's too: its trace goes from the ground to the man's middle and lands on a leg or beside it by chance, so one and the same
// frag did 110 or 55. On a Strategy map a blast's share is st_blast_legs. No engine in here: tests/leghit_test.cpp.
#pragma once

namespace h9leg
{
const float TS_SHARE = 0.5f;	 // TS's, for everything that hits a leg
const int BLAST = 1 << 6;		 // DMG_BLAST
const int ROUND = 0x8000002;	 // DMG_BULLET and TS's own bullet bit

// bits: the hit's damage type; strategy: the map is a Strategy map; blastLegs: st_blast_legs, held to 0 to 1
inline float Share(int bits, bool strategy, float blastLegs)
{
	if (!strategy || (bits & BLAST) == 0 || (bits & ROUND) != 0)
		return TS_SHARE;
	return blastLegs < 0.0f ? 0.0f : blastLegs > 1.0f ? 1.0f : blastLegs;
}
} // namespace h9leg
