// st_shield.inc -- STRATEGY's combat shielding (st_shield.amxx; docs\STRATEGY.txt 10.3): its numbers, its plain rules and its natives.
//
// tools\strategy\st_shield.test.mjs turns the stocks into JavaScript and runs them, so they keep to st_field.inc's subset: integers and
// bools, no strings, one declaration a line. Points and times are in tenths, so that a slow recharge does not round away.
//
// GPLv3, as the rest of the plugins (LICENSE.md).

#if defined _st_shield_included
	#endinput
#endif
#define _st_shield_included

// the game library's colours (reTS dlls\h9_shielding.cpp)
#define ST_SHC_YELLOW     1
#define ST_SHC_BLUE       3

// why it cannot be switched now (St_ShieldMay)
#define ST_SHM_OK         0
#define ST_SHM_NONE       1   // he has none
#define ST_SHM_DEAD       2
#define ST_SHM_SEAT       3   // in a vehicle: its armour is his
#define ST_SHM_MECH       4   // a Mech has its own armour
#define ST_SHM_BUSY       5   // it is being switched already
#define ST_SHM_OFF        6   // not here: no Strategy match, the cvar, a game library without the fields

// the held item's press, in events/h9_stwork.sc's iparam2 after the medpack's numbers (3 to 7): for the weapon in the wheel, once reTS has it
#define ST_STWORK_SHIELD  8

/// Whether a player may switch his shield on or off now: ST_SHM_OK, or why not.
stock St_ShieldMay(bool:here, bool:alive, bool:has, bool:seat, bool:mech, bool:busy)
{
	if (!here)
	{
		return ST_SHM_OFF;
	}
	if (!alive)
	{
		return ST_SHM_DEAD;
	}
	if (!has)
	{
		return ST_SHM_NONE;
	}
	if (seat)
	{
		return ST_SHM_SEAT;
	}
	if (mech)
	{
		return ST_SHM_MECH;
	}
	if (busy)
	{
		return ST_SHM_BUSY;
	}
	return ST_SHM_OK;
}

// the note to a player's game (H9StNote op 16): its flags
#define ST_SHN_HAS        1
#define ST_SHN_UP         2
#define ST_SHN_BUSY       4   // it is being switched
#define ST_SHN_NOT        8   // it cannot be switched now: a vehicle's seat, the Mech

/// The note's flags: 0 without a shield.
stock St_ShieldFlags(bool:has, bool:up, bool:busy, bool:seat, bool:mech)
{
	if (!has)
	{
		return 0;
	}
	new f = ST_SHN_HAS;
	if (up)
	{
		f |= ST_SHN_UP;
	}
	if (busy)
	{
		f |= ST_SHN_BUSY;
	}
	if (seat || mech)
	{
		f |= ST_SHN_NOT;
	}
	return f;
}

/// What a spawn with it takes from the side's pool: 0 before play and with no price, -1 when the pool is short (he spawns without it).
stock St_ShieldPrice(bool:play, cost, pool)
{
	if (!play || cost <= 0)
	{
		return 0;
	}
	if (pool < cost)
	{
		return -1;
	}
	return cost;
}

/// The points (tenths) after dt tenths of a second switched off: they come back at rate tenths a second once quiet tenths without a hit reach delay.
stock St_ShieldBack(points, most, quiet, delay, rate, dt)
{
	if (points <= 0)
	{
		return 0;   // a broken one does not come back
	}
	if (points >= most)
	{
		return most;
	}
	if (rate <= 0 || quiet < delay)
	{
		return points;
	}
	new more = (rate * dt) / 10;
	if (points + more > most)
	{
		return most;
	}
	return points + more;
}

/// The colour of a side's field.
stock St_ShieldColour(side)
{
	if (side == 2 || side == 4)
	{
		return ST_SHC_YELLOW;
	}
	return ST_SHC_BLUE;
}

/// Whether a bot takes one at this spawn: roll 0 to 99 against the percent.
stock bool:St_ShieldBot(bool:open, percent, roll)
{
	return open && roll < percent;
}

/**
 * st_loadout: the player's kit is on (spawned: at a spawn, which pays for a new one; else a kit changed in place, which keeps the one he
 * has and never gives one). want: the kit has the shield. 1 when he has one now.
 */
native st_shield_arm(id, bool:want, bool:spawned);

/** The points a player's shield has left, 0 without one. on: whether the field is up. */
native st_shield_points(id, &bool:on = false);

/** Switches a player's shield, as his own press does. ST_SHM_OK when it began, or why not. */
native st_shield_toggle(id);

/** Whether the shield is in this game now (st_tech_shield, a Strategy map, a game library with the fields). */
native st_shield_here();
