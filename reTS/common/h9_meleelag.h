// ---- H9: a blow against somebody who is far away ------------------------------------------------------------------------------------------------
// A cut lands 0.15 seconds after it was let go, a punch at once. Whoever has a ping of 150 sees that later than the server has it, and what he does
// against it gets there later still: he had his guard up in time in his own picture, and was struck. So a blow that would hurt a person waits until
// his game has shown him the moment it landed (what h9_unlag.h has every command say). A guard that was up in his picture before that, or a
// cut of his own that was on its way, counts. No engine in here; tested by cl_dll/tests/meleelag_test.cpp. dlls/h9_meleelag.cpp keeps the blows.
#pragma once

#include "h9_unlag.h"

namespace h9meleelag
{
// How long before the moment `landed` (the server's clock) the picture was that he gave this command by: below 0 when he has seen the blow land.
// `said` is the command's own word. False: it says nothing.
inline bool Lead(float said, float landed, float& lead)
{
	const int at = (int)(-said + 0.5f) - 1;
	if (at < 0 || at >= h9unlag::kRound)
		return false;
	int ms = (int)((long long)(landed * 1000.0f + 0.5f) % h9unlag::kRound) - at;
	if (ms > h9unlag::kRound / 2)
		ms -= h9unlag::kRound;
	else if (ms < -h9unlag::kRound / 2)
		ms += h9unlag::kRound;
	lead = ms * 0.001f;
	return true;
}

// The same of a game that does not say it: by the ping, and the tenth of a second a picture is behind at the most, half of it
inline float LeadByPing(float clock, float landed, float ping) { return landed - (clock - ping - 0.05f); }

enum Verdict { WAITS, MAY_STOP, LANDS };

// What becomes of a blow that waits, by a command of his. MAY_STOP: what he does in it counts against the blow. `waited`: seconds since it landed.
inline Verdict Judge(float lead, float waited, float most)
{
	if (waited >= most)
		return LANDS;
	return lead > -0.0015f ? MAY_STOP : LANDS; // (whole milliseconds)
}

// How old his guard was as the blow got to him in his picture: a guard of 0.1 seconds, 0.15 before the blow, was no perfect one
inline float GuardAge(float t, float lead) { return lead > 0 ? t + lead : t; }
}
