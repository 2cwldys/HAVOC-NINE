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
