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
