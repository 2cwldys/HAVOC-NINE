/*
 * st_antiveh.inc -- STRATEGY: the rules of the anti-vehicle weapons (st_antiveh.amxx; docs\STRATEGY.txt 8.23). No natives in here:
 * tools\strategy\st_antiveh.test.mjs reads it. ASCII only. GPLv3 (src\LICENSE-GPLV3.txt).
 */

#if defined _st_antiveh_included
	#endinput
#endif
#define _st_antiveh_included

#define ST_AV_SATCHEL       1
#define ST_AV_ROCKET        2

// why one cannot be taken at the Armory (0: it can)
#define ST_AV_OK            0
#define ST_AV_OFF           1
#define ST_AV_DEAD          2
#define ST_AV_AWAY          3   // not at an Armory of his side
#define ST_AV_FULL          4
#define ST_AV_HEAVY         5   // the light rocket: he carries another launcher
#define ST_AV_CREDITS       6

/// Why he cannot take one. have: what he carries of it (the rocket: 1 another launcher); most: the carry limit; pool: the side's credits.
stock St_AvTakeWhy(what, bool:on, bool:alive, bool:at_armory, have, most, pool, cost, reserve)
{
	if (!on)
	{
		return ST_AV_OFF;
	}
	if (!alive)
	{
		return ST_AV_DEAD;
	}
	if (!at_armory)
	{
		return ST_AV_AWAY;
	}
	if (have >= most)
	{
		return what == ST_AV_ROCKET ? ST_AV_HEAVY : ST_AV_FULL;
	}
	if (pool < cost + reserve)
	{
		return ST_AV_CREDITS;
	}
	return ST_AV_OK;
}

#define ST_AV_CLASS_HEAVY   4   // st_kits' Heavy rows

/// The class kit's satchels to give: what is left of this life's (st_satchel_kit), to a Combat Engineer only.
stock St_AvKitGive(bool:engineer, left, carry, most)
{
	if (!engineer || left <= 0 || carry >= most)
	{
		return 0;
	}
	return left < most - carry ? left : most - carry;
}

/// Satchels of the kit taken back from one who is no Engineer any more (kept for this life, given again if he is one again).
stock St_AvKitBack(bool:engineer, held, carry)
{
	if (engineer || held <= 0 || carry <= 0)
	{
		return 0;
	}
	return held < carry ? held : carry;
}

/// The Heavy's kit launcher: 0 none, 1 the light one, 2 the four-rocket one (researched). Never both; once a life (given).
stock St_AvKitLauncher(bool:on, kit, bool:heavy, bool:given, bool:research)
{
	if (!on || kit <= 0 || !heavy || given)
	{
		return 0;
	}
	return research ? 2 : 1;
}

/// Whether its owner may set a satchel off: at least a second after it was placed.
stock bool:St_SatchelArmed(Float:placed, Float:now)
{
	return now - placed >= 1.0;
}

/// Seconds between two beeps (and blinks) with `left` seconds to go: once a second, four times as often in the last three.
stock Float:St_SatchelBeep(Float:left)
{
	return left > 3.0 ? 1.0 : 0.25;
}

/// The blast's damage on a man d units off: `most` at the middle, nothing from `radius` on.
stock Float:St_SatchelHurt(Float:d, Float:radius, Float:most)
{
	if (radius <= 0.0 || d >= radius || d < 0.0)
	{
		return d < 0.0 ? most : 0.0;
	}
	return most * (radius - d) / radius;
}
