// st_party.inc -- STRATEGY's players' squads (docs\STRATEGY.txt 14.17): the plain rules of st_party.amxx -- who fits in a squad, how many
// bots fill it, which squad gets the next one, who leads -- with no native and no game in them. ("squad" in st_squads is the commander's
// bought soldiers; these are the players' own, so the code calls them parties. People read "squad".)
//
// tools\strategy\st_party.test.mjs turns the stocks below into JavaScript and runs them, so they keep to st_units.inc's subset: integers
// and bools only, no strings, no natives, and a division only in the form "(a) / b".
//
// GPLv3, as the rest of the plugins (LICENSE.md).

#if defined _st_party_included
	#endinput
#endif
#define _st_party_included

#define ST_PARTY_MOST   5    // places a squad has at the most
#define ST_PARTIES      8    // squads a side has at the most

// Why a person may not go into a squad (St_PartyWhy); 0: he may.
#define ST_PARTY_OK     0
#define ST_PARTY_OFF    1    // st_party 0, or he is on no side
#define ST_PARTY_NONE   2    // no such squad
#define ST_PARTY_MINE   3    // he is in it already
#define ST_PARTY_FULL   4    // people have all its places

/** A squad's places from st_party_size: 2 to ST_PARTY_MOST. */
stock St_PartySize(want)
{
	if (want < 2)
	{
		return 2;
	}
	return want > ST_PARTY_MOST ? ST_PARTY_MOST : want;
}

/** Whether a person may go into a squad with that many people in it (0: there is no such squad). Bots never keep him out. */
stock St_PartyWhy(bool:on, bool:mine, persons, size)
{
	if (!on)
	{
		return ST_PARTY_OFF;
	}
	if (persons < 1)
	{
		return ST_PARTY_NONE;
	}
	if (mine)
	{
		return ST_PARTY_MINE;
	}
	return persons >= size ? ST_PARTY_FULL : ST_PARTY_OK;
}

/** How many of a side's bots its squads may have in all: pct percent of them, rounded up. */
stock St_PartyBotsMost(bots, pct)
{
	new p = pct < 0 ? 0 : (pct > 100 ? 100 : pct);
	if (bots < 1)
	{
		return 0;
	}
	return (bots * p + 99) / 100;
}

/** Places bots may fill in a squad: what its people leave free. */
stock St_PartyBotRoom(persons, size)
{
	if (persons < 1 || persons >= size)
	{
		return 0;
	}
	return size - persons;
}

/** Whether a squad (its members, people and bots) gets the next bot before the best one so far (best_members -1: none yet): the smaller first. */
stock bool:St_PartyFillFirst(room, bots, members, best_members)
{
	return bots < room && (best_members < 0 || members < best_members);
}

/** Whether somebody leads before the best one so far: the one who came into the squad first (a number that only grows; 0: nobody yet). */
stock bool:St_PartyLeadsBefore(since, best_since)
{
	return since > 0 && (best_since < 1 || since < best_since);
}

/**
 * Whether a squad may take a bot: alive, of the side, in no vehicle, called to none and on no duty, nobody's by a player's order, and under
 * no order while a person commands (his order stands; the AI commander's gives way).
 */
stock bool:St_PartyBotFree(bool:alive, bool:same_side, bool:seated, bool:busy, bool:others, bool:ordered, bool:ai_commands)
{
	return alive && same_side && !seated && !busy && !others && (!ordered || ai_commands);
}

/* ---- coming back at the leader -------------------------------------------------------------------------------------------------- */

#define ST_PARTY_REACH  1200   // a bot this near its leader is with him, or as good as
#define ST_PARTY_STRAY  15.0   // seconds a bot may be farther off without coming nearer before it gives its place up
#define ST_PARTY_BAR    30.0   // and no squad takes it again so long

/** Whether a bot is with its leader or on its way to him: best is the nearest it has been since it last came nearer (-1: not looked yet). */
stock bool:St_PartyComes(dist, best)
{
	return dist <= ST_PARTY_REACH || best < 0 || dist < best - 200;
}

#define ST_PBK_NONE   0    // never now: no squad, nobody else in it, a bot, the switch off
#define ST_PBK_OPEN   1
#define ST_PBK_DOWN   2    // the leader is dead
#define ST_PBK_FIRE   3    // he was hit, or shot at an enemy, a moment ago
#define ST_PBK_FOE    4    // an enemy is near him
#define ST_PBK_ZONE   5    // he stands in a zone that is not wholly his side's
#define ST_PBK_BASE   6    // he is at an enemy's base or barracks
#define ST_PBK_ROOM   7    // his vehicle is full, or he is in the air

#define ST_PBK_QUIET  6      // seconds since he was hit or shot at an enemy
#define ST_PBK_NEAR   1200   // no enemy nearer to him than this
#define ST_PBK_KEEP   4000   // and no enemy base or barracks nearer than this

/**
 * Whether a man comes back beside his leader, what is most pressing first. fire: seconds since the leader was hit or shot at an enemy; foe, base:
 * units to the nearest enemy and to the nearest enemy base or barracks (-1 none); zone: he stands in a zone another side holds, nobody holds or
 * somebody is taking; room: a floor under him, or a free seat beside him.
 */
stock St_PartyBack(bool:alive, fire, foe, bool:zone, base, bool:room)
{
	if (!alive)
	{
		return ST_PBK_DOWN;
	}
	if (base >= 0 && base < ST_PBK_KEEP)
	{
		return ST_PBK_BASE;
	}
	if (zone)
	{
		return ST_PBK_ZONE;
	}
	if (foe >= 0 && foe < ST_PBK_NEAR)
	{
		return ST_PBK_FOE;
	}
	if (fire < ST_PBK_QUIET)
	{
		return ST_PBK_FIRE;
	}
	return room ? ST_PBK_OPEN : ST_PBK_ROOM;
}

/// Whether a living bot (why, far from the order or the front) is taken for its squad's card before the one there is (0 and down: none lives).
stock bool:St_PartyBackBefore(why, far, best, near)
{
	if (best == ST_PBK_NONE || best == ST_PBK_DOWN)
	{
		return true;
	}
	if ((why == ST_PBK_OPEN) != (best == ST_PBK_OPEN))
	{
		return why == ST_PBK_OPEN;
	}
	return far < near;
}

/* ---- the leader's order ---------------------------------------------------------------------------------------------------------- */

#define ST_PARTY_ATTACK 1    // the wire's numbers too (H9StNote op 23, client.dll h9_strategy_calc.h ParseSquad)
#define ST_PARTY_DEFEND 2
#define ST_PARTY_GO     3

/**
 * Whether a leader's order is over and his bots come back to him. secs: since he gave it; there: seconds since the last of them had done it
 * (-1: one is still at it). A defence stands until he says so.
 */
stock bool:St_PartyOrderOver(order, secs, there)
{
	if (order == ST_PARTY_DEFEND)
	{
		return false;
	}
	return order < ST_PARTY_ATTACK || order > ST_PARTY_GO || there >= 12 || secs >= 120;
}

/**
 * Whether a bot that had the leader's order has been sent elsewhere since: it has an order that is nobody's (who 0: a duty's, the AI commander's).
 * Between the end of one order of his and the next it is free for a moment. His order goes before theirs, so it gets it again.
 */
stock bool:St_PartyOrderLost(who, bool:ordered)
{
	return who == 0 && ordered;
}

/* ---- where a bot of a squad stands about its leader --------------------------------------------------------------------------- */

#define ST_PARTY_NEAR   130   // nearer his leader than this he is in the way
#define ST_PARTY_FAR    420   // farther than this he is not with him
#define ST_PARTY_APART  110   // between two of a squad
#define ST_PARTY_FRONT  60    // degrees either side of where the leader looks: his field of fire

/**
 * What a place costs a bot, less is better; -1: nobody stands there. dist: from the leader; off: degrees off where he looks (0 before him, 180
 * behind); apart: to the nearest place another of the squad has; walk: from where the bot is; narrow: a doorway or a gap.
 * In his field of fire or on top of another is no place at all; a narrow one only when there is no other.
 */
stock St_PartySpotCost(dist, off, apart, walk, bool:narrow)
{
	if (dist < ST_PARTY_NEAR || dist > ST_PARTY_FAR || off < ST_PARTY_FRONT || apart < ST_PARTY_APART)
	{
		return -1;
	}
	return walk + (narrow ? 1000 : 0);
}

/** Whether he may stay on the place he has: a little more is allowed than for a new one, so that a leader who looks about sets nobody running. */
stock bool:St_PartySpotKeep(dist, off, apart, bool:narrow)
{
	return dist >= ST_PARTY_NEAR - 30 && dist <= ST_PARTY_FAR + 60 && off >= ST_PARTY_FRONT - 20 && apart >= ST_PARTY_APART - 30 && !narrow;
}

/** Whether a gap is a doorway: a wall on both sides, left and right units away (-1: none near). */
stock bool:St_PartyNarrow(left, right)
{
	return left >= 0 && right >= 0 && left + right < 150;
}

/**
 * Whether a bot under his leader's squad is told to follow now. seated: it sits in a vehicle; lead_rides: the leader does; called: it is on its way
 * to a seat or fights where it got out; his: it has an order of the leader's own that is no follow. On foot he wants them back from a fight.
 */
stock bool:St_PartyFollows(bool:seated, bool:lead_rides, bool:called, bool:his, dist)
{
	if (his || (seated && lead_rides))
	{
		return false;
	}
	if (lead_rides)
	{
		return !called && dist <= 3000;
	}
	return true;
}
