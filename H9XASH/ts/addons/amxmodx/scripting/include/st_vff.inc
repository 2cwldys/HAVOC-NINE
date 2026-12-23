/*
 * st_vff.inc -- STRATEGY: vehicle friendly fire (cvar st_vehicle_ff, default 0; docs\STRATEGY.txt 8.13; the owner, 2026-12-21).
 * What counts as a vehicle's fire, whose it is, and what becomes of a hit on its own side. Used by st_vff (players, soldiers,
 * vehicles), st_build (buildings and towers), st_sentry and st_mech. ASCII only, explicit braces, no warnings. GPLv3.
 */
#if defined _st_vff_included
	#endinput
#endif
#define _st_vff_included

#define ST_VFF_SIDES   4   // the sides a match can have (st_side.inc ST_SIDES_MAX)

#define ST_VFF_NONE    0   // not a vehicle's fire
#define ST_VFF_SHELL   1   // a tank's or an artillery piece's shell, a rocket: the hit and its splash
#define ST_VFF_GUN     2   // a vehicle gun's round
#define ST_VFF_WHEELS  3   // run over or rammed

#define ST_VFF_AS_IS    0  // the game's own rules
#define ST_VFF_BLOCK    1  // a friendly hit that does no damage
#define ST_VFF_THROUGH  2  // a friendly hit that must damage

#define ST_VFF_DMG_CRUSH   (1 << 0)
#define ST_VFF_DMG_BULLET  (1 << 1)

/** The kind of vehicle fire a damage is, by its inflictor's class and its bits (a vehicle blowing up is none of them). */
stock St_VffKind(const cls[], bits)
{
	if (equal(cls, "h9_veh_shell") || equal(cls, "h9_veh_artyshell"))
	{
		return ST_VFF_SHELL;
	}
	if (equal(cls, "h9_veh_", 7))
	{
		if (bits & ST_VFF_DMG_CRUSH)
		{
			return ST_VFF_WHEELS;
		}
		if (bits & ST_VFF_DMG_BULLET)
		{
			return ST_VFF_GUN;
		}
	}
	return ST_VFF_NONE;
}

/**
 * What becomes of a hit: `shot` the side the shot was fired for, `victim` the side of what it hits, `own` the firer himself or the
 * vehicle it was fired from (those keep the game's rules).
 */
stock St_Vff(ff, kind, shot, victim, bool:own)
{
	if (kind == ST_VFF_NONE || own || shot < 1 || shot > ST_VFF_SIDES || shot != victim)
	{
		return ST_VFF_AS_IS;
	}
	return ff ? ST_VFF_THROUGH : ST_VFF_BLOCK;
}

/** Whether a damage is the other side's vehicle fire, a man behind it or not. Needs fakemeta. */
stock bool:St_VffFoe(victim_side, inflictor, bits)
{
	if (inflictor <= 0 || !pev_valid(inflictor))
	{
		return false;
	}
	static cls[24];
	pev(inflictor, pev_classname, cls, charsmax(cls));
	new side = pev(inflictor, pev_team);
	return St_VffKind(cls, bits) != ST_VFF_NONE && side >= 1 && side <= ST_VFF_SIDES && side != victim_side;
}

/**
 * St_Vff for a Ham_TakeDamage: the side is the inflictor's (a shell carries the side it was fired for; a gun or wheels their
 * vehicle's). Needs fakemeta.
 */
stock St_VffHit(victim, victim_side, inflictor, attacker, bits)
{
	if (inflictor <= 0 || !pev_valid(inflictor))
	{
		return ST_VFF_AS_IS;
	}
	static cls[24];
	pev(inflictor, pev_classname, cls, charsmax(cls));
	new kind = St_VffKind(cls, bits);
	if (kind == ST_VFF_NONE)
	{
		return ST_VFF_AS_IS;
	}
	new bool:own = victim == attacker || victim == inflictor || (kind == ST_VFF_SHELL && pev(inflictor, pev_owner) == victim);
	return St_Vff(get_cvar_num("st_vehicle_ff"), kind, pev(inflictor, pev_team), victim_side, own);
}
