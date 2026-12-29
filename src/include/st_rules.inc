/*
 * st_rules.inc -- STRATEGY's plain rules, as arithmetic (ts_strategy.sma)
 *
 * The commander vote's count, the mutiny vote, the per-second win check, the time limit's winner, the pools' sums and the
 * respawn rules, from docs\STRATEGY.txt (sections 2.2, 3.6, 4, 11 and 13). Nothing here touches the game: every answer comes
 * from the numbers handed in, so the rules are tested without a server. tools\strategy\st_rules.test.mjs reads THIS FILE,
 * turns it into JavaScript and runs it (node --test); write only what it can turn: stock functions, integers and bools,
 * plain arrays as parameters, one declaration a line, no strings, no ternaries, no division (compare products instead), no
 * tags but bool: on a parameter, a function or a declaration. A share (st_mutiny_ratio 0.5) comes in as a percent (50).
 *
 * The numbers are cvars (configs\ts_strategy.cfg), placeholders until the owner approves the rules sheet.
 */
#if defined _st_rules_included
	#endinput
#endif
#define _st_rules_included

// The goals (docs\STRATEGY.txt 13.1), as bits. The owner's rule: a side wins when it meets EVERY goal switched on at once
// (st_win_nodes, st_win_truck, st_win_zones, st_win_buildings), for st_win_hold seconds; a goal switched off is skipped.
#define ST_WIN_NODES      1    // every resource node has a finished refinery of the side (held st_win_hold seconds)
#define ST_WIN_TRUCK      2    // the other side's command truck is destroyed
#define ST_WIN_ZONES      4    // the side holds every zone (held st_win_hold seconds)
#define ST_WIN_BUILDINGS  8    // every building the other side put up is destroyed (or it never built and st_win_build_grace is over)
#define ST_WIN_GOALS      15   // the four goals
#define ST_WIN_WIPE       16   // NOT a goal but a win of its own (st_win_wipe, the tickets mode only): the other side has no tickets and nobody alive
#define ST_WIN_ALLBITS    31
#define ST_WIN_TIME       32   // not a condition: the reason given when st_timelimit (st_match_time in the tickets rules) decided the match
#define ST_WIN_SCORE      64   // the tickets rules (st_win_mode 1): the other side's match tickets ran out
#define ST_WIN_BASE       128  // the tickets rules: the other side's base is destroyed (St_BaseLost)

// The rules a match is won by (st_win_mode, read as the countdown starts).
#define ST_RULES_TOTAL    0    // total victory: every goal switched on, held together (13.1)
#define ST_RULES_SCORE    1    // match tickets, the enemy's base, a time limit (13.0)

// What a respawn costs (st_respawn_mode).
#define ST_RESPAWN_CREDITS 0   // st_respawn_cost credits from the side's pool; an empty pool respawns nobody (the default)
#define ST_RESPAWN_TICKETS 1   // the class's tickets (st_class_cost) from the side's ticket pool (ts_matchmode's TSM_MODE_LIFE_POOL)
#define ST_RESPAWN_FREE    2   // nothing

// The kinds of spawn point (st_spawn_add in st_api.inc).
#define ST_SPAWN_BARRACKS 1    // a standing, finished barracks: a side respawns only while it has one
#define ST_SPAWN_RADIO    2    // a respawn radio (the Officer's forward spawn): usable only while a barracks stands
#define ST_SPAWN_APC      3    // an APC (M3): usable only while a barracks stands
#define ST_SPAWN_ZONE     4    // a zone the side holds (st_zone_spawns_people): its handle is ST_SPAWN_ZONES + the zone's; usable while it is quiet
#define ST_SPAWN_LEADER   200  // a spawn choice, no point of the table: beside his squad's leader, or a bot of his squad (st_party's st_party_back)
#define ST_SPAWN_ZONES    100  // past every handle of st_spawn_add's (ST_MAX_SPAWNS), and with 32 zones still a byte

// Why a mutiny may not start (St_MutinyMayStart).
#define ST_MUTINY_OK      0
#define ST_MUTINY_GRACE   1    // the commander's term is younger than st_mutiny_grace
#define ST_MUTINY_SIDE    2    // the side's last mutiny failed less than st_mutiny_cooldown ago
#define ST_MUTINY_PLAYER  3    // this player started one less than st_mutiny_player_cooldown ago
#define ST_MUTINY_FEW     4    // fewer than st_mutiny_min_humans humans on the side, the commander included
#define ST_MUTINY_OFF     5    // st_mutiny 0

/// Whether votes out of voters pass pct percent: MORE than pct percent, so 50 is a strict majority. No voters is never a majority.
stock bool:St_Majority(votes, voters, pct)
{
	if (voters <= 0 || pct <= 0)
	{
		return false;
	}
	return votes * 100 > voters * pct;
}

/// Whether a candidate comes first in a tie: a volunteer before one who is not, the earlier volunteer first, then the earlier in line.
stock bool:St_Before(vol_a, line_a, vol_b, line_b)
{
	if (vol_a > 0 && vol_b <= 0)
	{
		return true;
	}
	if (vol_b > 0 && vol_a <= 0)
	{
		return false;
	}
	if (vol_a > 0 && vol_a != vol_b)
	{
		return vol_a < vol_b;
	}
	return line_a < line_b;
}

/*
 * The commander vote of one side (2.2), over its n candidates (index 0 to n - 1): its volunteers, or in the draft every human
 * of the side. votes[i] how many voted for i, volunteer[i] the order in which i volunteered (1 the first; 0 did not), line[i]
 * his place in line (lower is earlier; all different). voters is how many of the side may vote (its humans).
 *
 * Before the time is up (final false): a candidate with MORE than pct percent of the voters wins at once (pct 0: never early);
 * else -1, still open. Once the time is up (final true): the most votes, at least one, a tie going to the earlier volunteer
 * and then the earlier in line; with no vote cast, the earliest volunteer; with no volunteer either, -1 (in the vote: go to
 * the draft; in the draft: the chair stays empty).
 */
stock St_VotePick(const votes[], const volunteer[], const line[], n, voters, pct, bool:final)
{
	for (new i = 0; i < n; i++)
	{
		if (St_Majority(votes[i], voters, pct))
		{
			return i;
		}
	}
	if (!final || n <= 0)
	{
		return -1;
	}
	new best = -1;
	for (new i = 0; i < n; i++)
	{
		if (votes[i] <= 0)
		{
			continue;
		}
		if (best < 0 || votes[i] > votes[best] || (votes[i] == votes[best] && St_Before(volunteer[i], line[i], volunteer[best], line[best])))
		{
			best = i;
		}
	}
	if (best >= 0)
	{
		return best;
	}
	for (new i = 0; i < n; i++)
	{
		if (volunteer[i] > 0 && (best < 0 || volunteer[i] < volunteer[best]))
		{
			best = i;
		}
	}
	return best;
}

/*
 * Whether a player may start a mutiny (3.6): ST_MUTINY_OK, or why not. on is st_mutiny; term the seconds the commander has
 * served, grace st_mutiny_grace; side_left and player_left the seconds still to wait on the side's and the player's cooldowns
 * (0 or less: none); humans the side's humans, the commander included, min_humans st_mutiny_min_humans.
 */
stock St_MutinyMayStart(bool:on, term, grace, side_left, player_left, humans, min_humans)
{
	if (!on)
	{
		return ST_MUTINY_OFF;
	}
	if (humans < min_humans)
	{
		return ST_MUTINY_FEW;
	}
	if (term < grace)
	{
		return ST_MUTINY_GRACE;
	}
	if (side_left > 0)
	{
		return ST_MUTINY_SIDE;
	}
	if (player_left > 0)
	{
		return ST_MUTINY_PLAYER;
	}
	return ST_MUTINY_OK;
}

/*
 * A mutiny vote (3.6): 1 passed (the Yes votes are MORE than pct percent of voters, the side's humans without the commander),
 * -1 failed (the time is up, or so many said No that the rest could no longer pass it), 0 still open. A human who does not
 * vote counts against it.
 */
stock St_MutinyResult(yes, no, voters, pct, bool:final)
{
	if (St_Majority(yes, voters, pct))
	{
		return 1;
	}
	if (final || !St_Majority(voters - no, voters, pct))
	{
		return -1;
	}
	return 0;
}

/// Whether a building of the core's table counts for the BUILDINGS goal (13.1): not the sentries (ST_BLD_SENTRY, 11) and pads (ST_BLD_PAD, 12).
stock bool:St_WinKind(kind)
{
	return kind != 11 && kind != 12;
}

/*
 * The goals (and the wipe) a side meets against the other this second (13.1), as ST_WIN_* bits, out of the ones switched on
 * (flags). Each needs something to be there to count.
 *
 *   nodes_held     nodes with a finished refinery of this side that is paying (its zone held: 4.2); nodes_total all the
 *                  map's nodes (0: never met)
 *   truck_placed   the other side's truck was put on the map this match; truck_alive it still stands
 *   zones_held     zones this side holds; zones_total all of them (0: never met)
 *   bld_placed     buildings and frames the other side has put up this match; bld_alive how many still stand
 *   foe_tickets    the other side's tickets, foe_alive how many of its players are alive (the wipe: the tickets mode only)
 */
stock St_WinMask(flags, nodes_held, nodes_total, bool:truck_placed, bool:truck_alive, zones_held, zones_total, bld_placed, bld_alive, foe_tickets, foe_alive)
{
	new mask = 0;
	if ((flags & ST_WIN_NODES) && nodes_total > 0 && nodes_held >= nodes_total)
	{
		mask |= ST_WIN_NODES;
	}
	if ((flags & ST_WIN_TRUCK) && truck_placed && !truck_alive)
	{
		mask |= ST_WIN_TRUCK;
	}
	if ((flags & ST_WIN_ZONES) && zones_total > 0 && zones_held >= zones_total)
	{
		mask |= ST_WIN_ZONES;
	}
	if ((flags & ST_WIN_BUILDINGS) && bld_placed > 0 && bld_alive <= 0)
	{
		mask |= ST_WIN_BUILDINGS;
	}
	if ((flags & ST_WIN_WIPE) && foe_tickets <= 0 && foe_alive <= 0)
	{
		mask |= ST_WIN_WIPE;
	}
	return mask;
}

/// Whether a side meets EVERY goal switched on (flags & ST_WIN_GOALS) this second. No goal switched on: never.
stock bool:St_GoalsMet(mask, flags)
{
	new goals = flags & ST_WIN_GOALS;
	return goals != 0 && (mask & goals) == goals;
}

/// How many of the goals switched on a side meets: the time limit's first tie-break (13.2).
stock St_GoalsCount(mask, flags)
{
	new n = 0;
	new both = mask & flags & ST_WIN_GOALS;
	for (new bit = 1; bit <= ST_WIN_BUILDINGS; bit *= 2)
	{
		if (both & bit)
		{
			n++;
		}
	}
	return n;
}

/// A run of seconds every goal has been met after this second: one more while met, back to 0 when any slips.
stock St_HoldStep(held, bool:met)
{
	if (met)
	{
		return held + 1;
	}
	return 0;
}

/*
 * What wins for a side now (0: nothing): the goals switched on, once all of them have been met together for hold seconds
 * (st_win_hold; held from St_HoldStep; 0 or 1: the first second); and the wipe on its own, when switched on and met.
 */
stock St_Wins(mask, flags, held, hold)
{
	new wins = 0;
	if (St_GoalsMet(mask, flags) && held > 0 && held >= hold)
	{
		wins = flags & ST_WIN_GOALS;
	}
	if ((flags & ST_WIN_WIPE) && (mask & ST_WIN_WIPE))
	{
		wins |= ST_WIN_WIPE;
	}
	return wins;
}

/// Who has won this second from each side's St_Wins: 1 or 2, 0 nobody yet, -1 both at once (a draw).
stock St_WinDecide(wins1, wins2)
{
	if (wins1 && wins2)
	{
		return -1;
	}
	if (wins1)
	{
		return 1;
	}
	if (wins2)
	{
		return 2;
	}
	return 0;
}

/// At st_timelimit (13.2): more goals met, then more zones, then more paying refineries, then more value standing; 0 a draw.
stock St_TimeWinner(goals1, goals2, zones1, zones2, ref1, ref2, value1, value2)
{
	if (goals1 != goals2)
	{
		return St_Larger(goals1, goals2);
	}
	if (zones1 != zones2)
	{
		return St_Larger(zones1, zones2);
	}
	if (ref1 != ref2)
	{
		return St_Larger(ref1, ref2);
	}
	if (value1 != value2)
	{
		return St_Larger(value1, value2);
	}
	return 0;
}

stock St_Larger(a, b)
{
	if (a > b)
	{
		return 1;
	}
	return 2;
}

/// Whether a side's refinery pays (4.2): its node's zone (zone_owner; 0 neutral) is the side's or neutral, and no enemy is taking it (zone_taker, 0 nobody).
stock bool:St_RefineryPays(side, zone_owner, zone_taker)
{
	if (zone_owner != 0 && zone_owner != side)
	{
		return false;
	}
	return zone_taker == 0 || zone_taker == side;
}

/// A pool after adding amount (a negative one takes away): never below 0, never above most (0 or less: no ceiling).
stock St_PoolAfter(pool, amount, most)
{
	new now = pool + amount;
	if (now < 0)
	{
		now = 0;
	}
	if (most > 0 && now > most)
	{
		now = most;
	}
	return now;
}

/*
 * Whether the commander's purchase of amount may be taken from the credit pool: a positive amount, asked by the side's
 * commander, that leaves at least reserve (st_respawn_reserve) in the pool: those last credits are the respawns' (4.3).
 */
stock bool:St_CanSpend(pool, amount, bool:by_commander, reserve)
{
	new keep = reserve;
	if (keep < 0)
	{
		keep = 0;
	}
	return by_commander && amount > 0 && pool - amount >= keep;
}

/// A respawn's price in credits (11.4): st_respawn_cost times the class's weight (st_class_cost) in the credits mode; else 0.
stock St_RespawnPrice(mode, cost, weight)
{
	if (mode != ST_RESPAWN_CREDITS || cost <= 0 || weight <= 0)
	{
		return 0;
	}
	return cost * weight;
}

/// A side's tickets at the countdown (4.4): st_tickets_base plus st_tickets_perplayer for each player, at most cap (0: none).
stock St_TicketsStart(base, perplayer, players, cap)
{
	return St_PoolAfter(0, base + perplayer * players, cap);
}

/// Whether a side may respawn at all (11.0): while it has a ready barracks, or (base true: st_base_respawn 1) before the match is in play.
stock bool:St_CanRespawn(barracks_ready, bool:base)
{
	return base || barracks_ready > 0;
}

/// Whether a spawn point may take a respawning player now: it is ready, and it is a barracks or its side has a ready barracks.
stock bool:St_SpawnUsable(kind, bool:ready, barracks_ready)
{
	if (!ready)
	{
		return false;
	}
	if (kind == ST_SPAWN_BARRACKS)
	{
		return true;
	}
	return barracks_ready > 0;
}

#define ST_ZSP_HELD   20       // seconds a zone is held before anybody comes back at it
#define ST_ZSP_FOE    2000     // no enemy nearer to it than this

/// Whether men of a side may come back at a zone (st_zone_spawns): its own, not a base's, held for a while, nobody taking it and no enemy near it. A zone
/// that is fought over is not refilled at its flag: those who come back walk to it from the one behind.
stock bool:St_ZoneSpawn(bool:own, bool:base, held, bool:taken, foe_dist)
{
	return St_ZoneSpawnWhy(own, base, held, taken, foe_dist) == ST_ZSW_OPEN;
}

#define ST_ZSW_OPEN   0        // men come back there now
#define ST_ZSW_NOT    1        // never: another's, or a base
#define ST_ZSW_TAKEN  2        // somebody is taking it
#define ST_ZSW_FOE    3        // an enemy is near
#define ST_ZSW_FRESH  4        // held too short a time

/// Why men do not come back at a zone, for the cards and the Spawn tab: ST_ZSW_*. What is most pressing comes first.
stock St_ZoneSpawnWhy(bool:own, bool:base, held, bool:taken, foe_dist)
{
	if (!own || base)
	{
		return ST_ZSW_NOT;
	}
	if (taken)
	{
		return ST_ZSW_TAKEN;
	}
	if (foe_dist >= 0 && foe_dist < ST_ZSP_FOE)
	{
		return ST_ZSW_FOE;
	}
	return held < ST_ZSP_HELD ? ST_ZSW_FRESH : ST_ZSW_OPEN;
}

/*
 * Whether a side's respawns run (its waves on): it has a usable barracks (barracks_ok: St_CanRespawn) and, in the credits mode,
 * its pool pays for the cheapest respawn (price: St_RespawnPrice of weight 1; 0: free). The tickets mode leaves the empty
 * pool to ts_matchmode.
 */
stock bool:St_RespawnOpen(mode, bool:barracks_ok, pool, price)
{
	if (!barracks_ok)
	{
		return false;
	}
	if (mode == ST_RESPAWN_CREDITS && price > 0)
	{
		return pool >= price;
	}
	return true;
}

/// A zone's bit in a mask of zones (handles 1 to 32).
stock St_ZoneBit(zone)
{
	return 1 << (zone - 1);
}

/// Whether a side may take a zone (12.2, st_zone_links 1): it holds a zone linked to it. links and held are St_ZoneBit masks.
stock bool:St_CanTake(links, held)
{
	return (links & held) != 0;
}

/// Whether a side may take a zone now: along the links (St_CanTake), and not a neutral zone (owner 0) while any of its defenders lives.
stock bool:St_ZoneTakeable(links, held, owner, defenders)
{
	if (owner == 0 && defenders > 0)
	{
		return false;
	}
	return St_CanTake(links, held);
}

/// A node's state for the radar (st_node_state): 0 free or a finished refinery that pays, 1 a refinery frame being built (frame: its
/// side; owner 0), 2 a finished refinery cut off (pays false: its zone held or being taken by the enemy, 4.2).
stock St_NodeState(owner, frame, bool:pays)
{
	if (owner > 0)
	{
		if (pays)
		{
			return 0;
		}
		return 2;
	}
	if (frame > 0)
	{
		return 1;
	}
	return 0;
}

/* ---- the commander's marks (3.2, 15.5): st_mark_info's kinds, and the slot a new mark takes --------------------------------- */

#define ST_MARK_NONE      0
#define ST_MARK_ATTACK    1    // attack here (red)
#define ST_MARK_MOVE      2    // move here (green)
#define ST_MARK_DEFEND    3    // defend here (blue)
#define ST_MARK_ORDER     4    // a player's own order (st_units' order dot), not the commander's
#define ST_MARK_RALLY     5    // the side's rally point (white): where the front is for the default spawn (11.3)
#define ST_MARK_KINDS     5
#define ST_MARK_SLOTS     8    // marks a side has at once (st_mark_info's slots 0 to 7)

/// The slot a new mark of a kind takes among n slots, kinds[] each slot's kind (0 empty) and order[] the count at which each was put down:
/// nearslot (a mark of the same kind within st_mark_merge of the new one, which the caller found; -1 none) when it holds that kind, so
/// the mark moves; else the first empty slot; else the oldest. -1 for no slot or no kind. h9_commander_calc.h's MarkSlot is the same rule.
stock St_MarkSlot(const kinds[], const order[], n, kind, nearslot)
{
	if (n <= 0 || kind <= 0)
	{
		return -1;
	}
	if (nearslot >= 0 && nearslot < n)
	{
		if (kinds[nearslot] == kind)
		{
			return nearslot;
		}
	}
	for (new i = 0; i < n; i++)
	{
		if (kinds[i] == 0)
		{
			return i;
		}
	}
	new oldest = 0;
	for (new i = 1; i < n; i++)
	{
		if (order[i] < order[oldest])
		{
			oldest = i;
		}
	}
	return oldest;
}

/* ---- the lobby and the end (2.1, 2.5) ------------------------------------------------------------------------------------------ */

// What the lobby waits for (St_LobbyWait), for its line on the warmup bar.
#define ST_LOBBY_GO       0    // nothing: the match begins
#define ST_LOBBY_TIME     1    // st_lobby_time still runs
#define ST_LOBBY_HUMAN    2    // no human on either side: a server of bots alone waits (amx_st_start starts a bot test)
#define ST_LOBBY_SIDE1    3    // side 1 has fewer than st_lobby_min_side players
#define ST_LOBBY_SIDE2    4    // side 2 has fewer than st_lobby_min_side players

/// Whether a side may start a match (2.1): at least min players on it, its bots counting as the side's fill (tsm_bots), and never
/// fewer than one, so that no match starts with an empty side.
stock bool:St_LobbySideOk(humans, bots, min)
{
	new need = min;
	if (need < 1)
	{
		need = 1;
	}
	return humans + bots >= need;
}

/// What the lobby still waits for (ST_LOBBY_*): left the seconds of st_lobby_time to go, each side's humans and bots, min
/// st_lobby_min_side. The time first; once it is up, a human on a side, then each side's players.
stock St_LobbyWait(left, humans1, bots1, humans2, bots2, min)
{
	if (left > 0)
	{
		return ST_LOBBY_TIME;
	}
	if (humans1 + humans2 < 1)
	{
		return ST_LOBBY_HUMAN;
	}
	if (!St_LobbySideOk(humans1, bots1, min))
	{
		return ST_LOBBY_SIDE1;
	}
	if (!St_LobbySideOk(humans2, bots2, min))
	{
		return ST_LOBBY_SIDE2;
	}
	return ST_LOBBY_GO;
}

/// The seconds the lobby still lasts: st_lobby_time's, and st_lobby_soon's (0: never cut) at most once nobody is left who has not picked a side.
/// people: humans on a side; undecided: humans on none, or still coming in.
stock St_LobbyLeft(left, soon, people, undecided)
{
	if (soon > 0 && people > 0 && undecided == 0 && left > soon)
	{
		return soon;
	}
	return left;
}

/// The seconds a decided match is held before it goes back to ts_matchmode (st_end_time, 2.5): 0 to ST_END_MOST.
#define ST_END_MOST       120
stock St_EndHold(seconds)
{
	if (seconds < 0)
	{
		return 0;
	}
	if (seconds > ST_END_MOST)
	{
		return ST_END_MOST;
	}
	return seconds;
}

/* ---- the tickets rules (13.0, st_win_mode 1): match tickets that only go down, the base, the time limit ------------------------------ */

/*
 * Match tickets are a score of their own, not the respawns' tickets of st_respawn_mode (which refineries and zones add to): they
 * begin equal, a death takes st_match_death of them, and a side that holds fewer zones than the side with most bleeds
 * st_match_bleed a minute for each zone it is behind. A side is OUT when it has none left, or when its base is destroyed.
 */

/// Both sides' tickets at the countdown: st_match_tickets, and st_match_tickets_perplayer for each player of the fuller side. At least 1.
stock St_ScoreStart(base, perplayer, players)
{
	new n = base + perplayer * players;
	if (n < 1)
	{
		return 1;
	}
	return n;
}

/// Tickets a minute a side bleeds: rate for each zone it holds fewer than the side with the most. Not before `after` seconds of play.
stock St_BleedRate(secs, after, mine, most, rate)
{
	if (secs < after || rate <= 0 || mine >= most)
	{
		return 0;
	}
	return (most - mine) * rate;
}

/// Whole tickets in a bleeding debt, which grows by the rate a minute (St_BleedRate) each second: 60 of it are one ticket.
stock St_BleedDue(debt)
{
	new n = 0;
	new left = debt;
	while (left >= 60)
	{
		left -= 60;
		n++;
	}
	return n;
}

/// Whether a side's base is destroyed: its command truck is gone, so nothing can be built, and it has no finished barracks, so nobody comes back.
stock bool:St_BaseLost(bool:truck_placed, bool:truck_alive, barracks)
{
	return truck_placed && !truck_alive && barracks <= 0;
}

/// How near its base is to that: 0 not near, 1 the truck is gone and only barracks keep it alive, 2 the truck stands and no barracks does. A side that
/// has not built its first barracks yet (had) is not near anything: the match has only begun.
stock St_BaseEdge(bool:truck_placed, bool:truck_alive, barracks, bool:had)
{
	if (!truck_placed || (truck_alive && barracks > 0))
	{
		return 0;
	}
	if (!truck_alive)
	{
		return 1;
	}
	if (had)
	{
		return 2;
	}
	return 0;
}

/// Who has won when sides fall out (out[side], sides 1 to n): the one side left, 0 while two or more are left, -1 when none is (settled by St_ScoreBetter).
stock St_LastIn(const out[], n)
{
	new left = 0;
	new who = -1;
	for (new s = 1; s <= n; s++)
	{
		if (!out[s])
		{
			left++;
			who = s;
		}
	}
	if (left > 1)
	{
		return 0;
	}
	return who;
}

/// At the time limit, or when all fell out in one second: more tickets, then more zones, then more value in buildings standing: 1 or 2, 0 even.
stock St_ScoreBetter(tickets1, tickets2, zones1, zones2, value1, value2)
{
	if (tickets1 != tickets2)
	{
		return St_Larger(tickets1, tickets2);
	}
	if (zones1 != zones2)
	{
		return St_Larger(zones1, zones2);
	}
	if (value1 != value2)
	{
		return St_Larger(value1, value2);
	}
	return 0;
}

/// The lowest of the marks 100, 50 and 20 a side's tickets came down to between two looks; 0 none. Not a mark that more than two thirds of the start are.
stock St_LowMark(was, now, start)
{
	new mark = 0;
	if (was > 100 && now <= 100 && start >= 150)
	{
		mark = 100;
	}
	if (was > 50 && now <= 50 && start >= 75)
	{
		mark = 50;
	}
	if (was > 20 && now <= 20 && start >= 30)
	{
		mark = 20;
	}
	return mark;
}

/// The minutes left the clock just came down to: 10, 5 or 1, 0 none (was and now are seconds left). None in the match's first minute (total: its seconds).
stock St_TimeMark(was, now, total)
{
	new mark = 0;
	if (total > 660 && was > 600 && now <= 600)
	{
		mark = 10;
	}
	if (total > 360 && was > 300 && now <= 300)
	{
		mark = 5;
	}
	if (total > 120 && was > 60 && now <= 60)
	{
		mark = 1;
	}
	return mark;
}

/// Who leads on tickets: a new leader only once he is `by` ahead, so that two sides level with each other do not change it every death. 0 nobody yet.
stock St_ScoreLeader(leader, tickets1, tickets2, by)
{
	if (tickets1 >= tickets2 + by)
	{
		return 1;
	}
	if (tickets2 >= tickets1 + by)
	{
		return 2;
	}
	return leader;
}

/// What a side's zones count for the bleeding: the key zone (st_key_zone) counts for `weight` of them, so that two sides with as many zones each still
/// have one that loses tickets. With no key zone, or a weight below 2, one is one.
stock St_ZoneWeight(zones, bool:key, weight)
{
	if (key && weight > 1)
	{
		return zones + weight - 1;
	}
	return zones;
}

/// What the others are measured against in the bleeding: the most any side's zones count for, and one more when the key zone's holder has that most
/// together with somebody else. So 4 zones to 3 with the key one, level at 4 to 4, still has one side that loses tickets.
stock St_KeyTips(most, holder, leaders)
{
	if (holder == most && leaders > 1)
	{
		return most + 1;
	}
	return most;
}

/// A player's place in the match's summary: a zone taken with him in it is worth two kills.
stock St_SummaryPoints(kills, taken)
{
	return kills + taken * 2;
}
