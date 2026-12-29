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
