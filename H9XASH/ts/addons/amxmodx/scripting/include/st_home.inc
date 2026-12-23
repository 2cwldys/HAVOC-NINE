// st_home.inc -- STRATEGY: who is sent to his own side's base, and when (ts_strategy's task_foes, twice a second; docs\STRATEGY.txt 2.1).
//
// A player who comes into the game before he has a side is put on an info_player_deathmatch by the game library, and those lie in both
// bases. The match mode gives a side later (a bot waits for the first person to take one) and does not move the player then; at a round
// start it places only those who have a side by that moment. So each player is looked at once for every side he gets, as soon as he is
// alive with it: far from every spot of that side, he is put on a free one of the side's info_player_team spots; near one, he stays.
// Put there he is looked at once more: as play starts the match mode may put him back where he was.
// Before play the same is done after each death there. A respawn in play is the wave's and the spawn screen's business (tsm_armed).
// Whoever comes in as play starts waits for the first wave as a hidden body the match mode may keep in either base: he is not moved then,
// and is looked at when he is in play (ts_strategy passes alive false and before_play true for him).
//
// Whole numbers and bools only: tools\strategy\st_home.test.mjs runs this file as JavaScript.

#if defined _st_home_included
	#endinput
#endif
#define _st_home_included

#define ST_HOME_FAR   1500   // units: farther than this from every spot of his side is not his base
#define ST_HOME_WAIT  0      // nothing to do now
#define ST_HOME_OK    1      // he is where his side is: done until his side changes
#define ST_HOME_SEND  2      // to a spot of his side's base

/// side: his side now (0 none); settled: the side he was last found or put right for; still: he sits in a vehicle (or flies as an
/// admin) and is left alone until he is out; near: units to the nearest spot of his side, -1 when the side has none.
stock St_HomeNeed(side, settled, bool:alive, bool:still, near)
{
	if (side < 1 || side > St_Sides() || side == settled || !alive || still)
	{
		return ST_HOME_WAIT;
	}
	return (near < 0 || near <= ST_HOME_FAR) ? ST_HOME_OK : ST_HOME_SEND;
}

#define ST_STUCK_BACK 300.0  // units: a last free place further off than this is another place, and is not used
#define ST_STUCK_RINGS 6     // the furthest ring a rescue that did not help begins at
#define ST_STUCK_AT   6      // half seconds inside something, without getting anywhere, before he is put beside it

/// Whether a living player is looked at at all: walks: on foot with a solid body; not seated, not in the command view, not held.
stock bool:St_StuckWatch(bool:walks, bool:seated, bool:view, bool:held)
{
	return walks && !seated && !view && !held;
}

/// A player's half seconds stuck: inside: his body overlaps something solid now; moved: he has come more than a step from where it began.
stock St_StuckStep(count, bool:inside, bool:moved)
{
	if (!inside || moved)
	{
		return 0;
	}
	return count + 1;
}

/**
 * How far out the next rescue looks (rings of 56 units; 0: where that player last stood free will do). The same place again within half a
 * minute: that free place was no more than a hair away from what holds the player, so each time it is a step further.
 *   last   the rescue before looked so far     again   it was here, a moment ago
 */
stock St_StuckRing(last, bool:again)
{
	if (!again)
	{
		return 0;
	}
	if (last >= ST_STUCK_RINGS)
	{
		return ST_STUCK_RINGS;
	}
	return last + 1;
}

/// What stays of "settled": nothing without a side, nothing after a death before play (the next body is looked at again).
stock St_HomeKeep(side, settled, bool:alive, bool:before_play)
{
	if (side < 1 || side > St_Sides() || (before_play && !alive))
	{
		return 0;
	}
	return settled;
}
