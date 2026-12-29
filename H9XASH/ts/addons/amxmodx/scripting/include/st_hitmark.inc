/*
 * st_hitmark.inc -- STRATEGY: what a hit marker says (docs\STRATEGY.txt 10.2c). st_hitmark.amxx measures the damage a person's shot
 * really did and tells his game alone, H9StNote op 17; client.dll's h9_hitmark_calc.h reads the same numbers. Pure rules, tested by
 * tools\strategy\st_hitmark.test.mjs. ASCII only, explicit braces, no warnings. GPLv3.
 */
#if defined _st_hitmark_included
	#endinput
#endif
#define _st_hitmark_included

#define ST_HM_OP      17   // H9StNote's op; one byte follows: bits 0-2 the kind, bit 3 the kill, bits 4-5 how hard

#define ST_HM_NONE    0
#define ST_HM_DULL    1    // the armour shrugged it off, or a shield took it
#define ST_HM_ARMOUR  2    // a vehicle, a walker, a building or a sentry was hurt
#define ST_HM_HIT     3    // a man was hurt
#define ST_HM_HEAD    4    // in the head
#define ST_HM_KILL    8    // the flag: it was his last (destroyed)

/**
 * The marker of one hit: raw the damage as it was fired, taken what it cost, machine a vehicle or a building, head a bullet in the head,
 * dead he fell or it was destroyed. A machine that took less than a quarter of the shot shrugged it off.
 */
stock St_HmKind(Float:raw, Float:taken, bool:machine, bool:head, bool:dead)
{
	if (dead)
	{
		return ST_HM_KILL | (machine ? ST_HM_ARMOUR : (head ? ST_HM_HEAD : ST_HM_HIT));
	}
	if (raw <= 0.0)
	{
		return ST_HM_NONE;
	}
	if (taken < 0.05)
	{
		return ST_HM_DULL;
	}
	if (machine)
	{
		return taken < raw * 0.25 ? ST_HM_DULL : ST_HM_ARMOUR;
	}
	return head ? ST_HM_HEAD : ST_HM_HIT;
}

/** How hard, 0 to 3, by the health it cost. */
stock St_HmForce(Float:taken)
{
	if (taken < 15.0)
	{
		return 0;
	}
	if (taken < 40.0)
	{
		return 1;
	}
	return taken < 90.0 ? 2 : 3;
}

/** Of two hits before a message goes out, the one that is shown: a kill, then the better kind (their numbers are their order). */
stock St_HmBetter(old, now)
{
	return now > old ? now : old;
}

/** The message's byte. */
stock St_HmByte(kind, force)
{
	return (kind & 15) | ((force & 3) << 4);
}

/**
 * Whether what did the damage is something he aims or throws himself, by its class; himself false for what works on its own though he is
 * credited with it: his sentry, his mine, the commander's Lance. They must not tell him where an enemy is.
 */
stock bool:St_HmOwnShot(const cls[])
{
	if (equal(cls, "h9_veh_", 7) || equal(cls, "h9_mechrocket", 13))
	{
		return true;
	}
	return equal(cls, "grenade") || equal(cls, "shrapnel") || equal(cls, "knife") || equal(cls, "Satchel");
}
