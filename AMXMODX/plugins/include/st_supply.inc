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

/// How much of a destroyed truck's load lies round its wreck: pct percent of it.
stock St_SupplyDrop(cargo, pct)
{
	if (cargo <= 0 || pct <= 0)
	{
		return 0;
	}
	return (pct >= 100) ? cargo : cargo * pct / 100;
}

/// The crates that is in: one for each 10 supplies or part of them, at most 3.
stock St_SupplyCrateCount(amount)
{
	if (amount <= 0)
	{
		return 0;
	}
	new n = (amount + 9) / 10;
	return (n > 3) ? 3 : n;
}

/// What crate i of n holds of amount: the same in each, what does not divide in the first ones.
stock St_SupplyCrateShare(amount, n, i)
{
	if (n <= 0 || i < 0 || i >= n)
	{
		return 0;
	}
	return amount / n + ((i < amount % n) ? 1 : 0);
}

/// Crates a lorry's whole load is put down in by hand: up to 20 in each, at most 3 and never more than there is room for. 0: nothing, or no room.
stock St_SupplyHandCount(load, room)
{
	if (load <= 0 || room <= 0)
	{
		return 0;
	}
	new n = (load + 19) / 20;
	if (n > 3)
	{
		n = 3;
	}
	return (n > room) ? room : n;
}

/// A depot far from home that wants feeding: under half full and used faster (used in the last 180 s) than it makes (rate a minute).
stock bool:St_SupplyDepotHungry(amount, cap, used, rate)
{
	return amount >= 0 && amount * 2 < cap && used > rate * 3;
}

/// Whether a depot is left out as a place to load at: under half full while home has stock, so a truck never takes back what was just brought.
stock bool:St_SupplyDepotKeeps(amount, cap, home)
{
	return amount * 2 < cap && home > 0;
}

/// Whether a truck that loads or unloads stays where it is: supplies moved for it this second or the one before (moved_at 0: never).
stock bool:St_SupplyStays(second, moved_at)
{
	return moved_at > 0 && second - moved_at <= 1;
}

/// Which of the places within a truck's reach it deals with, the highest first: the one it takes from (a depot with stock while it is
/// empty or filling), else the emptiest one it can put down at. A depot it is filling at or has just filled at gets nothing back.
stock St_SupplyRank(cargo, truck_cap, bool:loading, bool:depot, bool:keeps, amount, cap)
{
	if (depot && !keeps && amount > 0 && cargo < truck_cap && (cargo <= 0 || loading))
	{
		return 200;
	}
	if (cargo <= 0 || cap <= 0 || amount >= cap || (depot && loading))
	{
		return 0;
	}
	return 1 + (cap - amount) * 100 / cap;
}

#define ST_SUP_SPOTS 8     // places round a truck where its AI driver may be put

/// Place n for the driver: degrees from the way the truck faces (both sides, behind, then farther, then ahead at the corners) ...
stock St_SupplySpotTurn(n)
{
	new i = n % ST_SUP_SPOTS;
	if (i >= 6)
	{
		return (i == 6) ? 45 : -45;
	}
	return (i % 3 == 0) ? 90 : ((i % 3 == 1) ? -90 : 180);
}

/// ... and how far from its middle.
stock St_SupplySpotFar(n)
{
	new i = n % ST_SUP_SPOTS;
	if (i >= 6)
	{
		return 240;
	}
	if (i % 3 == 2)
	{
		return (i < 3) ? 200 : 300;
	}
	return (i < 3) ? 140 : 220;
}

/// The crate model's body for what it holds: 0 small (up to 5), 1 medium (up to 10), 2 large.
stock St_SupplyCrateBody(amount)
{
	return (amount <= 5) ? 0 : ((amount <= 10) ? 1 : 2);
}

/// A place's bits in the list: 1 a depot, 2 low (a fifth or less), 4 empty, 8 it makes none (a frame, being razed).
stock St_SupplyBits(bool:depot, amount, cap, bool:idle)
{
	return (depot ? 1 : 0) | ((amount > 0 && amount * 5 <= cap) ? 2 : 0) | ((amount <= 0) ? 4 : 0) | (idle ? 8 : 0);
}
