// st_medic.inc -- the rules of a medpack heal (docs\STRATEGY.txt 10.3) as plain stocks, for st_medic.amxx and its test.
//
// st_medic.sma gathers what the game says (who is alive, on which side, how far, how hurt) and asks these what follows; they read
// nothing of the game themselves, so tools\strategy\st_medic.test.mjs turns this file into JavaScript and runs every rule without a
// server. Keep it to what that test can turn: integers and bools, no Float, no strings, no natives, no tables.

#if defined _st_medic_included
	#endinput
#endif
#define _st_medic_included

// why a heal cannot start (St_MedWhy), or why a channel broke off (St_MedBreak); 0: it can, it goes on
#define ST_MED_OK           0
#define ST_MED_OFF          1   // not a Strategy match now (no map, the lobby's not begun, the end)
#define ST_MED_NOT_MEDIC    2   // the healer is not a Medic
#define ST_MED_DEAD         3   // the healer is dead
#define ST_MED_SEATED       4   // the healer is in a vehicle seat
#define ST_MED_BUSY         5   // the healer is channelling already
#define ST_MED_COOLING      6   // his cooldown is not over
#define ST_MED_EMPTY        7   // no charges left
#define ST_MED_NOBODY       8   // nobody (alive) to heal
#define ST_MED_ENEMY        9   // the patient is not on his side
#define ST_MED_FAR          10  // the patient is out of reach to start
#define ST_MED_PSEATED      11  // the patient is in a vehicle seat
#define ST_MED_MECH         12  // the patient is a Mech
#define ST_MED_FULL         13  // the patient is at his class's health
#define ST_MED_TAKEN        14  // another medic is healing him
#define ST_MED_GONE         15  // (a break) the medic or the patient died or left
#define ST_MED_LEASH        16  // (a break) they are too far apart
#define ST_MED_HIT          17  // (a break) the medic took a hard hit

/**
 * Whether a heal may start, in the order a player is told: the match, the healer, then the patient. self: the patient is the
 * healer (his own heal, the medpack's right button). dist and range in whole units (centre to centre); hp and maxhp the patient's.
 */
stock St_MedWhy(bool:on, bool:medic, bool:alive, bool:seated, bool:busy, bool:cooling, charges, bool:palive, bool:self,
	bool:sameside, dist, range, bool:pseated, bool:mech, hp, maxhp, bool:taken)
{
	if (!on)
	{
		return ST_MED_OFF;
	}
	if (!medic)
	{
		return ST_MED_NOT_MEDIC;
	}
	if (!alive)
	{
		return ST_MED_DEAD;
	}
	if (seated)
	{
		return ST_MED_SEATED;
	}
	if (busy)
	{
		return ST_MED_BUSY;
	}
	if (cooling)
	{
		return ST_MED_COOLING;
	}
	if (charges <= 0)
	{
		return ST_MED_EMPTY;
	}
	if (!palive)
	{
		return ST_MED_NOBODY;
	}
	if (!self)
	{
		if (!sameside)
		{
			return ST_MED_ENEMY;
		}
		if (dist > range)
		{
			return ST_MED_FAR;
		}
		if (pseated)
		{
			return ST_MED_PSEATED;
		}
	}
	if (mech)
	{
		return ST_MED_MECH;
	}
	if (hp >= St_MedTop(maxhp))
	{
		return ST_MED_FULL;
	}
	if (taken)
	{
		return ST_MED_TAKEN;
	}
	return ST_MED_OK;
}

/** A class's health as a heal's ceiling: tsm_class_hp, or 100 when the class says none. */
stock St_MedTop(maxhp)
{
	return maxhp > 0 ? maxhp : 100;
}

/**
 * The health a heal that lands gives: heal for a teammate, selfpct percent of it for the healer himself, never past the
 * patient's class health; 0 when he is full already (the heal then costs nothing).
 */
stock St_MedAmount(cur, maxhp, heal, selfpct, bool:self)
{
	new amount = heal > 0 ? heal : 0;
	if (self)
	{
		new pct = selfpct < 0 ? 0 : (selfpct > 100 ? 100 : selfpct);
		amount = (amount * pct) / 100;
	}
	new room = St_MedTop(maxhp) - cur;
	if (room <= 0)
	{
		return 0;
	}
	return amount < room ? amount : room;
}

/**
 * Whether a channel goes on this tenth of a second (ST_MED_OK) or why it broke off. drop: the health the medic lost since the last
 * tenth; hard: st_medpack_break (0: no hit breaks it). For his own heal, dist is 0 and sameside true.
 */
stock St_MedBreak(bool:on, bool:malive, bool:palive, bool:sameside, bool:seated, dist, leash, drop, hard)
{
	if (!on)
	{
		return ST_MED_OFF;
	}
	if (!malive || !palive)
	{
		return ST_MED_GONE;
	}
	if (!sameside)
	{
		return ST_MED_ENEMY;
	}
	if (seated)
	{
		return ST_MED_SEATED;
	}
	if (dist > leash)
	{
		return ST_MED_LEASH;
	}
	if (hard > 0 && drop >= hard)
	{
		return ST_MED_HIT;
	}
	return ST_MED_OK;
}

/** A player's health in percent of his class's (0 to 100 and over, whole). */
stock St_MedLeft(hp, maxhp)
{
	return (hp * 100) / St_MedTop(maxhp);
}

/**
 * A bot Medic's choice among teammates within reach: whether a candidate left percent hurt is a better pick than the best so far
 * (best 0: none yet, bestleft its percent). Only one below pct is a pick at all; the most hurt wins, the first found on a tie.
 */
stock bool:St_MedBotBetter(left, pct, best, bestleft)
{
	if (left >= pct)
	{
		return false;
	}
	return best == 0 || left < bestleft;
}

/** Charges after a heal lands (one used, never below 0) or after a refill (the full count). */
stock St_MedChargesAfter(charges, bool:refill, most)
{
	if (refill)
	{
		return most > 0 ? most : 0;
	}
	return charges > 0 ? charges - 1 : 0;
}
