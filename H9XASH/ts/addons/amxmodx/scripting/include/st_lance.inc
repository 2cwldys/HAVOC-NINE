// st_lance.inc -- STRATEGY's Orbital Lance (docs\STRATEGY.txt 9): the natives st_lance.amxx registers, and the rules of a strike as plain
// stocks (who may fire where, the beams' pattern and rhythm, how a beam's damage falls off and whom it reaches), for st_lance.amxx and its
// test.
//
// st_lance.sma gathers what the game says and asks these what follows; they read nothing of the game themselves, so
// tools\strategy\st_lance.test.mjs turns this file into JavaScript and runs every rule without a server. Keep the stocks to what that test
// can turn: integers and bools, whole-number tables, no Float, no strings, no natives.
//
// Where st_lance is not loaded the natives are unbound: guard a call with st_lance_live() and let your native filter pass the names that
// begin with "st_lance_" (never clear a "core missing" flag for them).
//
// GPLv3 (src\LICENSE-GPLV3.txt). ASCII only.

#if defined _st_lance_included
	#endinput
#endif
#define _st_lance_included

// why a strike cannot be fired (St_LanceWhy, st_lance_fire); 0: it can
#define ST_LANCE_OK         0
#define ST_LANCE_OFF        1   // not a Strategy match now, or st_barrage 0
#define ST_LANCE_NOT_PLAY   2   // the match is not in play
#define ST_LANCE_NOT_CMDR   3   // only the side's commander fires it
#define ST_LANCE_LOCKED     4   // Orbital Lance (research item 12) is not researched
#define ST_LANCE_BUSY       5   // the side's strike is under way
#define ST_LANCE_COOLING    6   // the cooldown is not over
#define ST_LANCE_CREDITS    7   // the pool cannot pay it (and keep the respawns' reserve)
#define ST_LANCE_OUTSIDE    8   // the point is off the map (no floor under it)
#define ST_LANCE_OWN_TRUCK  9   // too near the side's own command truck
#define ST_LANCE_UNSEEN     10  // no eyes of the side near it (st_barrage_sight)
#define ST_LANCE_REASONS    10

// what a beam reaches (St_LanceShare)
#define ST_LT_PLAYER        1   // a player (a human or a bot)
#define ST_LT_MONSTER       2   // an msscript soldier, a defender, a mutant
#define ST_LT_VEHICLE       3   // a vehicle (reTS h9_veh_*), the command truck too
#define ST_LT_BUILDING      4   // a building, a frame, a barricade, a turret

// the H9StLance message (st_lance.amxx registers it, size -1; reTS cl_dll\h9_stfx_calc.h reads it) to a game that said
// "st_lance_hello 1"; byte 0 the op, coordinates whole units in a short:
//   1 STRIKE  byte id (1-8), byte side (1, 2), short x, short y, short z, short ring (the danger's radius: radius + blast), byte warn
//             (tenths of a second left of the warning), byte beams, byte spread (tenths: the beams' span)        to everyone, as it starts
//   2 BEAM    byte id, byte n (0 up), short x, short y, short z (where it lands), short top (the sky over it), short blast   as each lands
//   3 END     byte id                                                                                            the strike is over
//   4 STATE   byte flags (1 researched, 2 ready, 4 a strike under way, 8 the commander), short seconds of cooldown left, short cost,
//             short ring                                                                      to the side's players, on each change
#define ST_LANCE_OP_STRIKE  1
#define ST_LANCE_OP_BEAM    2
#define ST_LANCE_OP_END     3
#define ST_LANCE_OP_STATE   4
#define ST_LANCE_F_RESEARCHED 1
#define ST_LANCE_F_READY      2
#define ST_LANCE_F_FIRING     4
#define ST_LANCE_F_COMMANDER  8

/** st_lance runs on this map (its natives are bound). */
stock bool:st_lance_live()
{
	return LibraryExists("st_lance", LibType_Library) != 0;
}

/**
 * The commander fires the Lance at a point (as his menu, his view or .lance do): every rule is checked (St_LanceWhy), the pool pays,
 * the warning starts. He is told why when refused. The floor under the point is used. @return ST_LANCE_OK, or why not.
 */
native st_lance_fire(id, const Float:origin[3]);

/** Whether a side could fire now, without firing (nothing said): ST_LANCE_OK, or why not; left: the cooldown's seconds still to run. */
native st_lance_state(side, &left = 0);

/** The words a reason is told in (ST_LANCE_*), for a menu's note. */
native st_lance_why(reason, out[], len);

/** A side's strike began at a point (the warning is up) or ended (on false). */
forward st_lance_strike(side, const Float:origin[3], bool:on);

/* ---- the rules (tested by tools\strategy\st_lance.test.mjs) ------------------------------------------------------------------------ */

// the unit circle in sixteenths of a turn, in thousandths
stock const St_LanceCos[16] = { 1000, 924, 707, 383, 0, -383, -707, -924, -1000, -924, -707, -383, 0, 383, 707, 924 };
stock const St_LanceSin[16] = { 0, 383, 707, 924, 1000, 924, 707, 383, 0, -383, -707, -924, -1000, -924, -707, -383 };

/**
 * Whether a strike may be fired, in the order a commander is told: the match, the chair, the research, the side's strike and cooldown,
 * the credits, then the point. pool and cost in credits, reserve the respawns' (the pool keeps it, 4.3). cooling: seconds still to run.
 */
stock St_LanceWhy(bool:on, bool:play, bool:commander, bool:researched, bool:busy, cooling, pool, cost, reserve, bool:inmap, bool:owngap,
	bool:seen)
{
	if (!on)
	{
		return ST_LANCE_OFF;
	}
	if (!play)
	{
		return ST_LANCE_NOT_PLAY;
	}
	if (!commander)
	{
		return ST_LANCE_NOT_CMDR;
	}
	if (!researched)
	{
		return ST_LANCE_LOCKED;
	}
	if (busy)
	{
		return ST_LANCE_BUSY;
	}
	if (cooling > 0)
	{
		return ST_LANCE_COOLING;
	}
	if (pool - cost < reserve)
	{
		return ST_LANCE_CREDITS;
	}
	if (!inmap)
	{
		return ST_LANCE_OUTSIDE;
	}
	if (!owngap)
	{
		return ST_LANCE_OWN_TRUCK;
	}
	if (!seen)
	{
		return ST_LANCE_UNSEEN;
	}
	return ST_LANCE_OK;
}

/** How many beams a strike has: the cvar held to 1 to 16. */
stock St_LanceBeams(cvar)
{
	if (cvar < 1)
	{
		return 1;
	}
	if (cvar > 16)
	{
		return 16;
	}
	return cvar;
}

/**
 * Where beam i of n lands, from the mark, in whole units (into dx, dy): the first on the rim (radius), each next nearer the middle, turned
 * seven sixteenths of a turn on from the last so the strike walks across the ring, a tenth of its distance more or less by the seed; the
 * last in the middle. seed: 0 to 15, one a strike, so no two strikes are the same. Never farther than radius.
 */
stock St_LanceSpot(i, n, radius, seed, &dx, &dy)
{
	dx = 0;
	dy = 0;
	if (n <= 1 || i >= n - 1 || i < 0 || radius <= 0)
	{
		return;
	}
	new r = (radius * (n - 1 - i)) / (n - 1);
	new j = ((seed * 31 + i * 17) % 21) - 10;
	r = (r * (100 + j)) / 100;
	if (r > radius)
	{
		r = radius;
	}
	new a = (i * 7 + seed) % 16;
	dx = (r * St_LanceCos[a]) / 1000;
	dy = (r * St_LanceSin[a]) / 1000;
}

/**
 * When beam i of n lands, in milliseconds after the first: evenly over the span (spread, ms), the last a beat later at the span's end, so
 * the middle's beam comes as its own blow.
 */
stock St_LanceBeamAt(i, n, spread)
{
	if (i <= 0 || n <= 1)
	{
		return 0;
	}
	if (i >= n - 1)
	{
		return spread;
	}
	return (i * spread) / n;
}

/** The radius of the ring everyone sees: the beams' spread plus one beam's blast (nothing beyond it is hit). */
stock St_LanceRing(radius, blast)
{
	return radius + blast;
}

/**
 * A beam's damage at a distance from where it landed, in percent: full within a quarter of the blast, falling to a fifth at its edge,
 * nothing beyond it.
 */
stock St_LanceFalloff(dist, blast)
{
	if (blast <= 0 || dist >= blast)
	{
		return 0;
	}
	new core = blast / 4;
	if (dist <= core)
	{
		return 100;
	}
	return 100 - (80 * (dist - core)) / (blast - core);
}

/**
 * The share (percent) of a beam's damage a thing takes: own: it is the firing side's (ownpct: st_barrage_own, 0 to 100); vehicles and
 * buildings take structpct (st_barrage_structures) of it. 0: it is not hit at all.
 */
stock St_LanceShare(target, bool:own, ownpct, structpct)
{
	new share = 100;
	if (target == ST_LT_VEHICLE || target == ST_LT_BUILDING)
	{
		share = (share * structpct) / 100;
	}
	if (own)
	{
		share = (share * ownpct) / 100;
	}
	if (share < 0)
	{
		return 0;
	}
	return share;
}

/** The damage one beam does to a thing: base damage, its falloff at that distance, its share. */
stock St_LanceDamage(damage, dist, blast, target, bool:own, ownpct, structpct)
{
	return (((damage * St_LanceFalloff(dist, blast)) / 100) * St_LanceShare(target, own, ownpct, structpct)) / 100;
}

/**
 * Where a unit fleeing the ring goes (into fx, fy, offsets from the mark): straight out from the mark through where it stands (dx, dy from
 * the mark) to margin past the ring; a unit on the mark itself goes south. Whole units; the length is good to a few percent.
 */
stock St_LanceFlee(dx, dy, ring, margin, &fx, &fy)
{
	if (dx > -256 && dx < 256 && dy > -256 && dy < 256)
	{
		dx *= 64;   // a short way from the mark: in finer steps, so its direction is kept
		dy *= 64;
	}
	new ax = dx < 0 ? -dx : dx;
	new ay = dy < 0 ? -dy : dy;
	// the length without a square root: the larger plus three eighths of the smaller (within 7 percent)
	new len = ax > ay ? ax + (ay * 3) / 8 : ay + (ax * 3) / 8;
	new want = ring + margin;
	if (len <= 0)
	{
		fx = 0;
		fy = -want;
		return;
	}
	fx = (dx * want) / len;
	fy = (dy * want) / len;
}

/** Whether a point dx, dy from the mark lies in the ring (the danger), with a margin. */
stock bool:St_LanceInRing(dx, dy, ring, margin)
{
	new r = ring + margin;
	return dx * dx + dy * dy <= r * r;
}
