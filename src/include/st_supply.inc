/*
 * st_supply.inc -- the supply system's rules with nothing of the game in them (STRATEGY.txt 11.5; tools\strategy\st_supply.test.mjs
 * runs them). Stocks are whole supplies; what is not yet a whole one is carried as hundredths.
 */
#if defined _st_supply_included
	#endinput
#endif
#define _st_supply_included

#define ST_SUP_PART 100    // hundredths of a supply

/// The hundredths the home base makes in ms milliseconds: per_min a minute, plus zone_pct percent of that for each zone held.
stock St_SupplyMade(ms, per_min, zones, zone_pct)
{
	if (ms <= 0 || per_min <= 0)
	{
		return 0;
	}
	new base = per_min * ms / 600;
	return base + base * zones * zone_pct / 100;
}

/// The home stock's cap: the base one and each finished Supply Depot inside the home base on top (a home depot keeps none of its own).
stock St_SupplyHomeCap(cap, depots, depot_cap)
{
	return cap + ((depots > 0) ? depots * depot_cap : 0);
}

/// Of a draw of n at a building with a depot holding depot: how much comes out of the depot (the rest out of the building's own).
stock St_SupplyFromDepot(n, depot)
{
	new a = (depot > 0) ? depot : 0;
	return (n < a) ? n : a;
}

/// What moves from a stock of from into one of to that holds cap: at the most most.
stock St_SupplyMove(from, to, cap, most)
{
	new n = most;
	if (n > from)
	{
		n = from;
	}
	if (n > cap - to)
	{
		n = cap - to;
	}
	if (n < 0)
	{
		n = 0;
	}
	return n;
}

/// How much an outlying barracks' claim on the next delivery is worth: how empty it is (0..100 percent) less a point for each
/// thousand units from home. -1: it is full, or has at least as much coming as it lacks.
stock St_SupplyClaim(stock_now, coming, cap, dist)
{
	new lacks = cap - stock_now - coming;
	if (lacks <= 0 || cap <= 0)
	{
		return -1;
	}
	new score = lacks * 100 / cap - dist / 1000;
	return (score < 0) ? 0 : score;
}

/// A truck's load as its model shows it: 0 empty, 1 up to a third, 2 up to two thirds, 3 more.
stock St_SupplyLoad(cargo, cap)
{
	if (cargo <= 0 || cap <= 0)
	{
		return 0;
	}
	if (cargo * 3 <= cap)
	{
		return 1;
	}
	if (cargo * 3 <= cap * 2)
	{
		return 2;
	}
	return 3;
}

/// A place's claim with what else the planner knows: used (spent there lately, up to 30 points more), danger (0..100: half of it
/// less, at 100 nobody is sent). -1: no truck there.
stock St_SupplyScore(claim, used, danger)
{
	if (claim < 0 || danger >= 100)
	{
		return -1;
	}
	new score = claim + ((used > 30) ? 30 : used) - danger / 2;
	return (score < 0) ? 0 : score;
}
