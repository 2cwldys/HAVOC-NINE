// st_guide.inc -- WHAT TO DO NEXT (docs\STRATEGY.txt 15.11): the rules of st_guide.amxx as plain stocks, for the plugin and its test.
//
// st_guide.sma gathers what the game says and asks these which goal a player gets and when it changes; they read nothing of the game, so
// tools\strategy\st_guide.test.mjs turns this file into JavaScript and runs every rule without a server. Keep it to what that test can turn:
// integers and bools, no Float, no strings, no natives, no tables, a division only in the form "(a) / b".
//
// GPLv3, as the rest of the plugins (LICENSE.md).

#if defined _st_guide_included
	#endinput
#endif
#define _st_guide_included

// what a goal is: the picture and the word on the screen (reTS cl_dll\h9_stgoal_v2.h has the same numbers)
#define ST_GOAL_NONE     0
#define ST_GOAL_CAPTURE  1    // a zone to take
#define ST_GOAL_CLEAR    2    // a neutral zone whose soldiers still live
#define ST_GOAL_DEFEND   3
#define ST_GOAL_ATTACK   4    // the commander's attack mark, a place to shoot at
#define ST_GOAL_GATHER   5    // his rally or move mark
#define ST_GOAL_HEAL     6
#define ST_GOAL_REPAIR   7
#define ST_GOAL_SPAWN    8    // he is dead: a place to come back at
#define ST_GOAL_DESTROY  9    // an enemy building
#define ST_GOAL_BUILD    10   // a frame, or what the commander should place
#define ST_GOAL_KINDS    10

// why he gets it
#define ST_GS_HERE       1    // he stands in a zone his side is taking: he stays
#define ST_GS_CHAIR      2    // he commands, and his base lacks something
#define ST_GS_ROLE       3    // what his class or his vehicle's state asks for, near him
#define ST_GS_ORDER      4    // a person's mark for the side
#define ST_GS_AI         5    // the AI commander's
#define ST_GS_THREAT     6    // something of his side is being taken or shot at
#define ST_GS_ZONE       7    // the best zone to take
#define ST_GS_LAST       8    // nothing of these: the front, or what the enemy has left

#define ST_GG_ROLE_NEAR  900  // so near a wounded man or a wreck goes before anything but the zone he is taking
#define ST_GG_ROLE_KEEP  2200 // and the one he is at work on stays as near until he is this far from it
#define ST_GG_THREAT_FAR 7000 // farther off it is for others
#define ST_GG_CROWD      700  // each three of his side at a zone make it this much farther: they spread
#define ST_GG_BASE       6000 // an enemy base's zone counts as so much farther: the field first
#define ST_GG_DEFENDED   600  // and one with neutral soldiers in it
#define ST_GG_HOLD       10   // seconds a goal stays unless a much better one comes
#define ST_GG_MUCH       4000 // much better
#define ST_GG_BETTER     1500 // better: from then on
#define ST_GG_AFTER      45   // seconds after which a goal he does not go to gives way sooner
#define ST_GG_NEVER      1000000

/// How far off a goal counts, by why he gets it; the least is his. dist: units to it; more: what the place itself adds (St_GoalZone).
stock St_GoalCost(source, dist, more)
{
	if (source == ST_GS_HERE)
	{
		return -100000;
	}
	if (source == ST_GS_CHAIR)
	{
		return -50000;
	}
	if (source == ST_GS_ROLE)
	{
		return dist <= ST_GG_ROLE_NEAR ? dist - 30000 : dist - 1500;
	}
	if (source == ST_GS_ORDER)
	{
		return (dist) / 2 - 12000 + more;
	}
	if (source == ST_GS_AI)
	{
		return dist - 4500 + more;
	}
	if (source == ST_GS_THREAT)
	{
		return dist > ST_GG_THREAT_FAR ? ST_GG_NEVER : dist - 3500 + more;
	}
	if (source == ST_GS_ZONE)
	{
		return dist + more;
	}
	return 50000 + dist + more;
}

/// The distance a wounded man, a wreck or a frame counts with: his own goal's as near as any while he is about it, so that two of them do not take turns.
stock St_GoalWork(dist, bool:his)
{
	return his && dist <= ST_GG_ROLE_KEEP ? 0 : dist;
}

/// Whether a zone his side holds counts as threatened by the enemies seen at it: a few to begin with, one while it is his goal.
stock bool:St_GoalThreat(foes, bool:his)
{
	return foes >= (his ? 1 : 3);
}

/// What a zone adds to its distance. base: the enemy's base zone; defended: neutral soldiers live in it; mates: others of his side there.
stock St_GoalZone(bool:base, bool:defended, mates)
{
	return (base ? ST_GG_BASE : 0) + (defended ? ST_GG_DEFENDED : 0) + ((mates) / 3) * ST_GG_CROWD;
}

/**
 * Whether a player's goal changes to the best one found now.
 *   valid   his goal still stands (the zone is not taken yet, the man still hurt)
 *   now     what it counts now, best the best other one's
 *   secs    since he got it      nearer  he came nearer to it since then
 */
stock bool:St_GoalChanges(bool:valid, now, best, secs, bool:nearer)
{
	if (!valid)
	{
		return true;
	}
	if (best <= now - 20000)
	{
		return true;   // the zone he stands in, somebody bleeding beside him
	}
	new most = secs < ST_GG_HOLD ? ST_GG_MUCH : (secs > ST_GG_AFTER && !nearer ? (ST_GG_BETTER) / 3 : ST_GG_BETTER);
	return best <= now - most;
}

/// A zone his side can work at now: linked to one it holds (links: bits, held: bits of its zones), or with no links at all.
stock bool:St_GoalLinked(links, held)
{
	return links == 0 || (links & held) != 0;
}

/* ---- the hints ----------------------------------------------------------------------------------------------------------- */

// Each is a card on his screen. His game counts how often it has shown one, over maps (cl_h9_st_hints_seen), and stops at St_HintMost.
// A number stays its hint's: the player's game remembers it by that. New ones go to the end; at most 30.
#define ST_HINT_GOAL     1    // the orange marker
#define ST_HINT_DRIVER   2
#define ST_HINT_GUNNER   3
#define ST_HINT_RIDER    4
#define ST_HINT_PILOT    5
#define ST_HINT_ARTY     6
#define ST_HINT_TRUCK    7    // in the command truck, and not its commander
#define ST_HINT_MEND     8
#define ST_HINT_HEAL     9
#define ST_HINT_ROCKET   10
#define ST_HINT_RING     11
#define ST_HINT_WHEELS   12   // a free vehicle near, the goal far
#define ST_HINT_EMPTY    13   // no rounds left
#define ST_HINT_MENU     14
#define ST_HINT_CHAIR    15   // he commands
#define ST_HINT_FRAME    16
#define ST_HINT_BARRED   17   // enemy buildings keep the zone
#define ST_HINT_WIN      18   // how a match by tickets is won
#define ST_HINT_AIM      19   // his gun aims on attack2
#define ST_HINT_MARK     20   // his class has the target designator
#define ST_HINT_SPRINT   21   // his goal is far (st_move)
#define ST_HINT_PRONE    22   // lying down
#define ST_HINT_KINDS    22

#define ST_HINT_GAP      14   // seconds between two cards
#define ST_HINT_AGAIN    90   // and before the same one comes again
#define ST_HINT_MAP      2    // the most of one kind on a map

/// How often a player ever sees a hint.
stock St_HintMost(hint)
{
	if (hint == ST_HINT_DRIVER || hint == ST_HINT_GUNNER || hint == ST_HINT_EMPTY)
	{
		return 4;
	}
	if (hint == ST_HINT_GOAL || hint == ST_HINT_MENU || hint == ST_HINT_WHEELS || hint == ST_HINT_FRAME || hint == ST_HINT_ARTY || hint == ST_HINT_RIDER || hint == ST_HINT_WIN)
	{
		return 2;
	}
	return 3;
}

/// A seat's hint comes at once, he has just sat down; the others wait their turn.
stock bool:St_HintNow(hint)
{
	return hint >= ST_HINT_DRIVER && hint <= ST_HINT_TRUCK;
}

/// Whether a hint goes out. since: seconds since his last card; same: since this one (-1 never); times: how often on this map.
stock bool:St_HintSends(hint, since, same, times)
{
	if (times >= ST_HINT_MAP || (same >= 0 && same < ST_HINT_AGAIN))
	{
		return false;
	}
	return St_HintNow(hint) || since >= ST_HINT_GAP;
}

/* ---- st_guide.amxx's natives ------------------------------------------------------------------------------------------------ */

/// Whether he has a goal now.
native st_goal_on(id);
/// His goal: its kind (ST_GOAL_*, 0 none), why (ST_GS_*), what it is about (the same key: the same goal), where, and its words.
native st_goal_get(id, &source, &key, Float:at[3], title[], len, line[], len2);
