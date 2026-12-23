// st_squads.inc -- STRATEGY's squads from the Barracks (docs\STRATEGY.txt 14.7): the plain rules of st_squads.amxx -- whether a squad may
// be ordered, how long it trains, what a cancel gives back, the groups it joins -- with no native and no game in them.
//
// tools\strategy\st_squads.test.mjs turns the stocks below into JavaScript and runs them, so they keep to st_units.inc's subset: integers
// and bools only, no strings, no natives, and a division only in the form "(a) / b".
//
// GPLv3, as the rest of the plugins (LICENSE.md).

#if defined _st_squads_included
	#endinput
#endif
#define _st_squads_included

#define ST_SQUAD_MOST        6    // soldiers a squad has at the most (msscript_soldier makes six at a time)
#define ST_SQUAD_QUEUE_MOST  8    // squads a side's queue holds at the most, whatever st_squad_queue says
#define ST_SQUAD_BARRACKS    3    // finished barracks that speed the training up, at the most (one more each, up to three at once)

// Why a squad may not be ordered (St_SquadWhy); 0: it may.
#define ST_SQUAD_OK          0
#define ST_SQUAD_OFF         1    // st_squads 0, or not in play
#define ST_SQUAD_NOT_CMDR    2    // only the side's commander orders squads
#define ST_SQUAD_NO_BARRACKS 3    // the side has no finished Barracks
#define ST_SQUAD_CAP         4    // the side's squad soldiers, alive and queued, would pass st_squad_max
#define ST_SQUAD_QUEUE_FULL  5    // st_squad_queue squads wait already
#define ST_SQUAD_CREDITS     6    // the pool cannot pay it and keep the respawn reserve

/** A squad's size from st_squad_size: 1 to ST_SQUAD_MOST. */
stock St_SquadSize(want)
{
	if (want < 1)
	{
		return 1;
	}
	return want > ST_SQUAD_MOST ? ST_SQUAD_MOST : want;
}

/** The queue's room from st_squad_queue: 1 to ST_SQUAD_QUEUE_MOST. */
stock St_SquadQueueMost(want)
{
	if (want < 1)
	{
		return 1;
	}
	return want > ST_SQUAD_QUEUE_MOST ? ST_SQUAD_QUEUE_MOST : want;
}

/**
 * Whether a squad may be ordered now, and why not (ST_SQUAD_*). alive: the side's squad soldiers standing; queued: squads waiting or
 * training; size: a squad's (St_SquadSize); most: st_squad_max (soldiers; 0 no squads at all); queue_most: St_SquadQueueMost; pool: the
 * side's credits; cost: a squad's; reserve: what the pool must keep (st_respawn_reserve).
 */
stock St_SquadWhy(bool:on, bool:commander, barracks, alive, queued, size, most, queue_most, pool, cost, reserve)
{
	if (!on)
	{
		return ST_SQUAD_OFF;
	}
	if (!commander)
	{
		return ST_SQUAD_NOT_CMDR;
	}
	if (barracks <= 0)
	{
		return ST_SQUAD_NO_BARRACKS;
	}
	if (most <= 0 || alive + (queued + 1) * size > most)
	{
		return ST_SQUAD_CAP;
	}
	if (queued >= queue_most)
	{
		return ST_SQUAD_QUEUE_FULL;
	}
	if (cost > 0 && pool - cost < reserve)
	{
		return ST_SQUAD_CREDITS;
	}
	return ST_SQUAD_OK;
}

/** Tenths of a second a squad trains: st_squad_time, shortened by the side's finished barracks (each one more, up to ST_SQUAD_BARRACKS). */
stock St_SquadTrainTenths(seconds, barracks)
{
	new b = barracks < 1 ? 1 : (barracks > ST_SQUAD_BARRACKS ? ST_SQUAD_BARRACKS : barracks);
	new t = seconds < 1 ? 10 : seconds * 10;
	return (t) / b;
}

/** How far the training is, 0 to 100, after done tenths of total. */
stock St_SquadPercent(done, total)
{
	if (total <= 0 || done >= total)
	{
		return 100;
	}
	if (done <= 0)
	{
		return 0;
	}
	return (done * 100) / total;
}

/** What a cancelled squad gives back: all of it while it waits, refund_pct of it once it trains. */
stock St_SquadRefund(cost, bool:training, refund_pct)
{
	if (!training)
	{
		return cost;
	}
	new pct = refund_pct < 0 ? 0 : (refund_pct > 100 ? 100 : refund_pct);
	return (cost * pct) / 100;
}

/** The group new squads join after g (0 none, then 1 to 9, then none again): the window's row turns it. */
stock St_SquadNextGroup(g)
{
	if (g < 0 || g >= 9)
	{
		return 0;
	}
	return g + 1;
}

/* ---- the side's soldiers at the countdown (st_ms_soldiers, docs\STRATEGY.txt 16) ---------------------------------------------- */

#define ST_START_SOLDIERS_MOST 16   // st_ms_soldiers at the most, per side

/** The msscript soldiers a side gets at the countdown from st_ms_soldiers: 0 to ST_START_SOLDIERS_MOST. */
stock St_StartSoldiers(want)
{
	if (want < 0)
	{
		return 0;
	}
	return want > ST_START_SOLDIERS_MOST ? ST_START_SOLDIERS_MOST : want;
}

/** How many of the soldiers still to come one msscript_soldier call makes: all that are left, ST_SQUAD_MOST at the most. */
stock St_StartBatch(left)
{
	if (left < 0)
	{
		return 0;
	}
	return left > ST_SQUAD_MOST ? ST_SQUAD_MOST : left;
}
