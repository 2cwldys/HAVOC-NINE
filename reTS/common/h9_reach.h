// ---- H9 Strategy: how far a round goes ----------------------------------------------------------------------------------------------------------
// TS gives every round 8192 units and what goes on through a thing 4096: its maps end sooner. A Strategy map is up to 61000 wide and one sees
// across much of it, so a rifle's round used to end in the air before the man in its scope, and nothing told the shooter. By the caliber, which
// the server's trace (TS_combat.cpp) and the client's picture of it (ev_ts.cpp) both know. No engine in here; tested by cl_dll/tests/reach_test.cpp.
// What a hit does that far away is the ammunition's own falloff (get_range_multipler), untouched.
#pragma once

namespace h9reach
{
const float kTable = 8192.0f;   // TS's, for every caliber
const float kThrough = 4096.0f; // TS's, past what was gone through
const float kRifle = 16384.0f;  // 5.56, 7.62 x 39, 7.62 x 51: rifles and machine guns
const float kSniper = 32768.0f; // .50 BMG: 830 m

// `on`: a Strategy map with st_reach. `table`: the ammunition's own (iMaxTravel).
inline float Of(int caliber, float table, bool on)
{
	const float reach = caliber == 8 ? kSniper : (caliber == 4 || caliber == 6 || caliber == 13) ? kRifle : table;
	return on && reach > table ? reach : table;
}

// The leg past what the round went through: as far as the round itself goes, never less than TS's.
inline float Through(int caliber, bool on) { return on ? Of(caliber, kThrough, true) : kThrough; }
}
