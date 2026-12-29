/*
 * st_field.inc -- STRATEGY's rules of the field, as arithmetic: taking a zone (st_zones.sma), placing, building up, repairing,
 * damaging and razing buildings and barricades (st_build.sma).
 *
 * From docs\STRATEGY.txt sections 3.3, 3.4, 5.2, 5.3, 6.2 and 12.2. Nothing here touches the game: every answer comes from the
 * numbers handed in, so the rules are tested without a server. tools\strategy\st_field.test.mjs reads THIS FILE, turns it into
 * JavaScript and runs it (node --test); write only what it can turn, as in st_rules.inc: stock functions, integers and bools,
 * plain arrays as parameters, one declaration a line, no strings, no ternaries, no tags but bool:. A division is written
 * "(a) / b" with a parenthesised left side, only of numbers that are never negative, and the test rounds it down as Pawn does.
 * A share (st_raze_refund 0.5) comes in as a percent (50), a slope as the floor normal's height in thousandths (cos 30 = 866),
 * distances as whole units (-1: there is none).
 *
 * The numbers are cvars (configs\ts_strategy.cfg), placeholders until the owner approves the rules sheet.
 */
#if defined _st_field_included
	#endinput
#endif
#define _st_field_included

/* ---- taking a zone (12.2): Assault's capture, in whole numbers ------------------------------------------------------------ */

// A zone's progress runs from -full (side 2 holds it in full) through 0 (neutral) to +full (side 1 holds it in full), full being
// St_CapFull(st_zone_time): one capturer's work over that many seconds, the work being percent of one capturer's speed times
// milliseconds. A zone the other side holds is worn to 0 (it goes neutral) before it can be taken, so that takes twice as long.

// What a tick did to a zone (St_CapEvent).
#define ST_CAP_NONE     0
#define ST_CAP_LOST     1    // the holder's hold reached 0: the zone is neutral
#define ST_CAP_TAKEN    2    // the mover's end was reached: the zone is the mover's

/// Who moves a zone this tick from the capturers of side 1 (a) and side 2 (b) inside it: 1 or 2, 0 nobody, -1 both (contested: nothing moves).
stock St_CapMover(a, b)
{
	if (a > 0 && b > 0)
	{
		return -1;
	}
	if (a > 0)
	{
		return 1;
	}
	if (b > 0)
	{
		return 2;
	}
	return 0;
}

/// A side's capture speed in percent of one capturer's: 100 for one, speedup (st_zone_speedup as a percent) more for each further one up to maxcap (st_zone_maxcap). 0 for none.
stock St_CapRate(cappers, maxcap, speedup)
{
	if (cappers <= 0)
	{
		return 0;
	}
	new most = maxcap;
	if (most < 1)
	{
		most = 1;
	}
	new n = cappers;
	if (n > most)
	{
		n = most;
	}
	new extra = speedup;
	if (extra < 0)
	{
		extra = 0;
	}
	return 100 + extra * (n - 1);
}

/// Which of the four ticks (1 to 4) a zone being taken sounds with, by how far it has come (0 to 100).
stock St_CapTick(percent)
{
	new step = (percent) / 25;
	return step > 3 ? 4 : step + 1;
}

/// A zone's full hold: one capturer's work over seconds (st_zone_time, at least 1): percent times milliseconds.
stock St_CapFull(seconds)
{
	new s = seconds;
	if (s < 1)
	{
		s = 1;
	}
	return s * 100 * 1000;
}

/// The progress after one tick of ms milliseconds at rate (St_CapRate) for the mover (1 toward +full, 2 toward -full), never past either end.
stock St_CapStep(prog, mover, rate, ms, full)
{
	new p = prog;
	if (mover == 1)
	{
		p = prog + rate * ms;
	}
	if (mover == 2)
	{
		p = prog - rate * ms;
	}
	if (p > full)
	{
		p = full;
	}
	if (p < -full)
	{
		p = -full;
	}
	return p;
}

/// What a tick made of a zone held by owner (0, 1 or 2) and moved by mover to progress prog: ST_CAP_LOST, ST_CAP_TAKEN or ST_CAP_NONE.
stock St_CapEvent(owner, mover, prog, full)
{
	if (mover != 1 && mover != 2)
	{
		return ST_CAP_NONE;
	}
	if (owner != 0 && owner != mover)
	{
		if (owner == 1 && prog <= 0)
		{
			return ST_CAP_LOST;
		}
		if (owner == 2 && prog >= 0)
		{
			return ST_CAP_LOST;
		}
		return ST_CAP_NONE;
	}
	if (owner == 0)
	{
		if (mover == 1 && prog >= full)
		{
			return ST_CAP_TAKEN;
		}
		if (mover == 2 && prog <= -full)
		{
			return ST_CAP_TAKEN;
		}
	}
	return ST_CAP_NONE;
}

/// The progress of a zone that just changed hands to side (0 neutral): +full for side 1, -full for side 2, 0 for none.
stock St_CapHeld(side, full)
{
	if (side == 1)
	{
		return full;
	}
	if (side == 2)
	{
		return -full;
	}
	return 0;
}

/// Whether the mover's side holds the zone in full already: nothing left to take.
stock bool:St_CapDone(owner, mover, prog, full)
{
	if (owner != mover)
	{
		return false;
	}
	if (mover == 1)
	{
		return prog >= full;
	}
	return prog <= -full;
}

// Why a side in a zone does not move it (St_CapBlock).
#define ST_CAPB_OK        0
#define ST_CAPB_LINK      1   // the side holds no zone linked to it (st_zone_links 1)
#define ST_CAPB_DEFENDED  2   // neutral, and its defenders still live inside it
#define ST_CAPB_BUILDINGS 3   // enemy buildings still stand inside it (st_zone_buildings)

/*
 * Whether the mover may move a zone, and if not why (ST_CAPB_*). barring: the enemy's buildings that keep it from doing so
 * (St_CapBarring); they do so in its own worn zone too. Else its own zone it always may: it wins its hold back. Another's or a neutral
 * zone: along a link (linked: it holds a zone linked to this one; ignored with links false) and not a neutral one whose defenders live
 * inside it (defenders).
 */
stock St_CapBlock(owner, mover, bool:links, bool:linked, defenders, barring)
{
	if (owner != mover)
	{
		if (owner == 0 && defenders > 0)
		{
			return ST_CAPB_DEFENDED;
		}
		if (links && !linked)
		{
			return ST_CAPB_LINK;
		}
	}
	return (barring > 0) ? ST_CAPB_BUILDINGS : ST_CAPB_OK;
}

/// How many of the enemy buildings standing in a zone keep the mover from moving it. mode (st_zone_buildings) 1 and 2: all of them; 0:
/// only those in a base zone of the enemy's (base: whose base it is, 0 a field zone).
stock St_CapBarring(mode, owner, mover, base, standing)
{
	if (mode > 0)
	{
		return standing;
	}
	return (base != 0 && base != mover && owner != mover) ? standing : 0;
}

/// A zone's progress as a percent of a full hold, 0 to 100, for the bars (prog's size; the sign is whose).
stock St_CapPercent(prog, full)
{
	new p = prog;
	if (p < 0)
	{
		p = -p;
	}
	if (full <= 0)
	{
		return 0;
	}
	if (p >= full)
	{
		return 100;
	}
	return (p * 100) / full;
}

/* ---- building up and repairing (5.2) ------------------------------------------------------------------------------------- */

/*
 * SETTLED (the owner): EVERY player builds and repairs, with the build tool each player carries (or, until the tool is a held
 * weapon, by holding E on it); an engineer works faster. A builder's speed in percent of an ordinary one's (100): toolrate when
 * the tool says (above 0), else engpct (st_build_eng_rate) for an engineer and 100 for anyone else.
 */
stock St_WorkerRate(bool:engineer, engpct, toolrate)
{
	if (toolrate > 0)
	{
		return toolrate;
	}
	if (engineer && engpct > 0)
	{
		return engpct;
	}
	return 100;
}

/// Whether a builder of speed rate counts among the best most (st_build_workers) on a frame whose slowest counted one, of count so far, works at slowest.
stock bool:St_WorkerCounts(rate, count, most, slowest)
{
	if (most <= 0 || count < most)
	{
		return true;
	}
	return rate > slowest;
}

/*
 * A frame's build speed in percent of one ordinary builder's: sum, the speeds of the builders on it (at most st_build_workers of
 * them, the fastest: St_WorkerCounts), with workers of them; with nobody on it, auto (st_build_auto as a percent, 0 none).
 */
stock St_BuildRate(sum, workers, autopct)
{
	if (workers > 0 && sum > 0)
	{
		return sum;
	}
	if (autopct > 0)
	{
		return autopct;
	}
	return 0;
}

/// A frame's whole work: one engineer over seconds (its build time, at least 1): percent times milliseconds.
stock St_BuildFull(seconds)
{
	return St_CapFull(seconds);
}

/// The health a repair gives back in a second: rate (st_repair_rate, an ordinary builder's) times sum (the builders' speeds in percent, as for building); nothing while paused (st_repair_pause after a hit).
stock St_RepairPerSecond(sum, rate, bool:paused)
{
	if (paused || sum <= 0 || rate <= 0)
	{
		return 0;
	}
	return (rate * sum) / 100;
}

/// A frame's health share at a build progress of work out of full, in percent: it starts at start (10) and rises with the work to 100.
stock St_FrameHealthPct(work, full, start)
{
	if (full <= 0 || work >= full)
	{
		return 100;
	}
	new w = work;
	if (w < 0)
	{
		w = 0;
	}
	new gain = (100 - start) * w;
	return start + (gain) / full;
}

/* ---- damage (5.3, 6.1) --------------------------------------------------------------------------------------------------- */

// Half-Life's damage bits that tell what hit a building.
#define ST_DMG_BULLET    2      // DMG_BULLET
#define ST_DMG_SLASH     4      // DMG_SLASH (blades)
#define ST_DMG_BURN      8      // DMG_BURN
#define ST_DMG_BLAST     64     // DMG_BLAST (grenades, rockets, shells)
#define ST_DMG_CLUB      128    // DMG_CLUB (fists, kicks, thrown blades)

// What hit it (St_DmgKind).
#define ST_HIT_BULLET    0
#define ST_HIT_BLAST     1
#define ST_HIT_MELEE     2
#define ST_HIT_OTHER     3

/// What a hit with these damage bits is: an explosion before all, then a blade or a fist, then a bullet; anything else (a plugin's own damage) other.
stock St_DmgKind(bits)
{
	if (bits & ST_DMG_BLAST)
	{
		return ST_HIT_BLAST;
	}
	if (bits & (ST_DMG_SLASH | ST_DMG_CLUB))
	{
		return ST_HIT_MELEE;
	}
	if (bits & ST_DMG_BULLET)
	{
		return ST_HIT_BULLET;
	}
	return ST_HIT_OTHER;
}

/*
 * The share of a hit a building takes, in hundredths of a percent (10000 is all of it): bullets bullet (st_bdmg_bullet as a
 * percent), blades and fists nothing, explosions and the rest all; times frame (st_bdmg_frame as a percent) on a frame; a
 * piece that takes everything in full (razor wire: full true) takes every kind of hit whole. Its own side's hits are not
 * asked here: they do nothing.
 */
stock St_DmgShare(kind, bulletpct, bool:isframe, framepct, bool:full)
{
	new pct = 100;
	if (!full)
	{
		if (kind == ST_HIT_MELEE)
		{
			pct = 0;
		}
		if (kind == ST_HIT_BULLET)
		{
			pct = bulletpct;
		}
	}
	if (pct < 0)
	{
		pct = 0;
	}
	new mul = 100;
	if (isframe && framepct > 0)
	{
		mul = framepct;
	}
	return pct * mul;
}

/// A building's damage stage from its health: 0 above 75%, 1 above 50%, 2 above 25%, 3 at a quarter or less (sparks).
stock St_DamageStage(hp, maxhp)
{
	if (maxhp <= 0 || hp * 100 > maxhp * 75)
	{
		return 0;
	}
	if (hp * 100 > maxhp * 50)
	{
		return 1;
	}
	if (hp * 100 > maxhp * 25)
	{
		return 2;
	}
	return 3;
}

/// The skin a stage shows (the models' 0 intact, 1 damaged, 2 wrecked): stage 0 intact, 1 and 2 damaged, 3 wrecked.
stock St_StageSkin(stage)
{
	if (stage <= 0)
	{
		return 0;
	}
	if (stage >= 3)
	{
		return 2;
	}
	return 1;
}

/* ---- razing (3.4) and the bounty (4.3) ------------------------------------------------------------------------------------- */

/// pct percent of value, rounded down (a value and a share that are never negative).
stock St_Share(value, pct)
{
	if (value <= 0 || pct <= 0)
	{
		return 0;
	}
	return (value * pct) / 100;
}

/*
 * The credits razing gives back: a barricade refund (st_raze_refund) at once; an unbuilt frame framepct (st_raze_refund_frame);
 * a finished building refund, but nothing under hurt (st_raze_hurt) of its health. cost is what it cost.
 */
stock St_RazeRefund(cost, bool:barricade, bool:finished, hp, maxhp, refund, framepct, hurt)
{
	if (barricade)
	{
		return St_Share(cost, refund);
	}
	if (!finished)
	{
		return St_Share(cost, framepct);
	}
	if (maxhp > 0 && hp * 100 < maxhp * hurt)
	{
		return 0;
	}
	return St_Share(cost, refund);
}

/* ---- placing (3.3, 4.2, 6.2, 12.3) ---------------------------------------------------------------------------------------- */

// Why a placement is refused (0: it may stand there). The plugin asks the checks in this order and tells the first refusal.
#define ST_PLACE_OK         0
#define ST_PLACE_NOROOM     1    // a wall, a body or another building is in the way
#define ST_PLACE_NOFLOOR    2    // no floor under it, or water
#define ST_PLACE_SLOPE      3    // the ground is steeper than st_build_slope
#define ST_PLACE_UNEVEN     4    // its corners stand at heights too far apart
#define ST_PLACE_PASSAGE    5    // it would shut a passage (buildings only; barricades are made to)
#define ST_PLACE_SPAWN      6    // too near a spawn point
#define ST_PLACE_NODE       7    // too near a resource node
#define ST_PLACE_FIXTURE    8    // beside a door, a ladder, a button or a teleporter
#define ST_PLACE_REACH      9    // outside the side's build area (barricades: and the reach of its held zones)
#define ST_PLACE_ENEMY      10   // too near an enemy building or frame
#define ST_PLACE_ENEMYZONE  11   // inside a zone the enemy holds
#define ST_PLACE_NOBUILD    12   // inside a func_st_nobuild volume
#define ST_PLACE_WRECK      13   // on a wreck
#define ST_PLACE_FRAMES     14   // st_frames_max unbuilt frames already
#define ST_PLACE_CAP        15   // the kind's cap (or st_barricade_max) is reached
#define ST_PLACE_NEEDS      16   // a building it needs is not finished
#define ST_PLACE_CREDITS    17   // the pool cannot pay above the respawn reserve
#define ST_PLACE_NONODE     18   // a refinery: no free node there
#define ST_PLACE_DEFENDED   19   // a refinery: the node's zone is neutral and its defenders live
#define ST_PLACE_TAKING     20   // a refinery: the node's neutral zone is being taken
#define ST_PLACE_COOLDOWN   21   // st_place_cooldown
#define ST_PLACE_NOTRUCK    22   // no deployed truck: no powers (3.5)
#define ST_PLACE_FAR        23   // M1: the commander is not within st_cmd_menu_reach of his deployed truck
#define ST_PLACE_COUNT      24

/*
 * The ground under a placement: room (no wall, body or building in its way), floor (floor under every corner, no water), its
 * steepest normal's height (thousandths: 1000 level; least, st_build_slope's cosine, 866 for 30 degrees), how far its corners'
 * heights are apart (spread, at most most_spread) and, for a building, whether it would shut a passage.
 */
stock St_PlaceGround(bool:room, bool:floor, normal, least, spread, most_spread, bool:passage)
{
	if (!floor)
	{
		return ST_PLACE_NOFLOOR;
	}
	if (normal < least)
	{
		return ST_PLACE_SLOPE;
	}
	if (spread > most_spread)
	{
		return ST_PLACE_UNEVEN;
	}
	if (!room)
	{
		return ST_PLACE_NOROOM;
	}
	if (passage)
	{
		return ST_PLACE_PASSAGE;
	}
	return ST_PLACE_OK;
}

/// Whether a distance (-1: nothing there) keeps the gap: further than gap (0 or less: no rule).
stock bool:St_Clear(dist, gap)
{
	if (dist < 0 || gap <= 0)
	{
		return true;
	}
	return dist > gap;
}

/*
 * What stands near the place: the nearest spawn point, resource node (a refinery is asked with node -1: it stands on one) and
 * enemy building or frame (barricades do not count), each a distance or -1, with their gaps; and whether a door, a ladder, a
 * button or a teleporter is beside it.
 */
stock St_PlaceNear(spawn, spawngap, node, nodegap, enemy, enemygap, bool:fixture)
{
	if (!St_Clear(spawn, spawngap))
	{
		return ST_PLACE_SPAWN;
	}
	if (!St_Clear(node, nodegap))
	{
		return ST_PLACE_NODE;
	}
	if (fixture)
	{
		return ST_PLACE_FIXTURE;
	}
	if (!St_Clear(enemy, enemygap))
	{
		return ST_PLACE_ENEMY;
	}
	return ST_PLACE_OK;
}

/*
 * Whether the place is in the side's reach (3.3, 6.2): within truckr (st_build_radius_truck, or the base's radius) of its
 * deployed truck (truck: the distance, -1 none) or within barr (st_build_radius_barracks) of a finished barracks (bar: the
 * nearest one's distance, -1 none); a barricade also within zoner (st_barricade_reach) of the centre of a zone the side holds
 * (zone: the nearest's distance, -1 none). A refinery is not asked: it goes on any node its rules allow.
 */
stock bool:St_InReach(truck, truckr, bar, barr, bool:barricade, zone, zoner)
{
	if (truck >= 0 && truck <= truckr)
	{
		return true;
	}
	if (bar >= 0 && bar <= barr)
	{
		return true;
	}
	if (barricade && zone >= 0 && zone <= zoner)
	{
		return true;
	}
	return false;
}

/*
 * Whether a side may put a barracks in a zone, however far from its base (st_barracks_zones 1): it holds the zone and nobody else is taking it. Without it a
 * barracks stands within 2500 of another, so on a map of 53,000 units' walk everybody who fell came back at his base and walked for minutes.
 */
stock bool:St_ForwardZone(side, owner, taker)
{
	return owner == side && (taker == 0 || taker == side);
}

/*
 * A refinery on a node (4.2, 12.3): node the free node there (0: none), and of its zone (zone 0: it lies in none) the holder
 * (owner 0, 1 or 2), the side taking it (taker, 0 nobody) and the defenders alive in it. The zone must be the side's, or
 * neutral with its defenders dead and nobody taking it.
 */
stock St_PlaceRefinery(node, side, zone, owner, taker, defenders)
{
	if (node <= 0)
	{
		return ST_PLACE_NONODE;
	}
	if (zone <= 0 || owner == side)
	{
		return ST_PLACE_OK;
	}
	if (owner != 0)
	{
		return ST_PLACE_ENEMYZONE;
	}
	if (defenders > 0)
	{
		return ST_PLACE_DEFENDED;
	}
	if (taker != 0)
	{
		return ST_PLACE_TAKING;
	}
	return ST_PLACE_OK;
}

/*
 * The side's limits: unbuilt building frames (frames, at most framesmax: barricades do not count), the kind's own standing,
 * frames included (count, at most cap; 0 none), barricades standing (bars, at most barsmax) for a barricade, and whether what
 * it needs stands finished (needs).
 */
stock St_PlaceLimits(bool:barricade, frames, framesmax, count, cap, bars, barsmax, bool:needs)
{
	if (!barricade && framesmax > 0 && frames >= framesmax)
	{
		return ST_PLACE_FRAMES;
	}
	if (cap > 0 && count >= cap)
	{
		return ST_PLACE_CAP;
	}
	if (barricade && barsmax > 0 && bars >= barsmax)
	{
		return ST_PLACE_CAP;
	}
	if (!needs)
	{
		return ST_PLACE_NEEDS;
	}
	return ST_PLACE_OK;
}

/* ---- research (7) ---------------------------------------------------------------------------------------------------------- */

/// The credits a cancelled research item gives back (3.2): all of it (st_research_refund) before it made progress, partial (st_research_refund_partial) after.
stock St_ResearchRefund(cost, work, full, allpct, partpct)
{
	if (work <= 0)
	{
		return St_Share(cost, allpct);
	}
	if (work >= full)
	{
		return 0;
	}
	return St_Share(cost, partpct);
}

/// A yaw (whole degrees) snapped to the nearest step (6.2: 15), 0 to 359.
stock St_SnapYaw(yaw, step)
{
	new y = yaw % 360;
	if (y < 0)
	{
		y += 360;
	}
	if (step <= 1)
	{
		return y;
	}
	new half = (step) / 2;
	new snapped = ((y + half) / step) * step;
	return snapped % 360;
}

/* ---- the buildings' entities (st_build), as st_zones, the bots and the client read them ----------------------------------- */

// Every building, frame and barricade of st_build is an entity of the classname "st_building" (an MG Tower's and an Anti-Tank Gun's is "turret", as the
// match mode's sentry is, so the patched rcbot already takes the other side's for an enemy: rcbot-patch CHANGE 7); the command truck
// is reTS's h9_veh_truck from M3's second pass (st_truck_ent; ST_KIND_TRUCK is kept for an st_building truck where no vehicle can be),
// stamped: team its side (1 or 2), iuser1 its kind (ST_KIND_*), iuser2 its state (ST_BSTATE_*), fuser1 its build progress (0 to 1),
// health and max_health. docs\BOT_OBJECTIVES.txt has the whole contract.
#define ST_KIND_TRUCK      1
#define ST_KIND_BARRACKS   2
#define ST_KIND_REFINERY   3
#define ST_KIND_ARMORY     4
#define ST_KIND_TOWER      5    // the MG Tower
#define ST_KIND_SANDBAGS   6    // the barricades from here on
#define ST_KIND_BARRIER    7
#define ST_KIND_HEDGEHOG   8
#define ST_KIND_SCRAPWALL  9    // the last barricade
#define ST_KIND_LAB        10   // the Research Lab
#define ST_KIND_SENTRY     11   // the match mode's sentry turret (.turret), placed through ts_matchmode: not an st_building entity
#define ST_KIND_PAD        12   // the match mode's transporter pad (.transporter), likewise
#define ST_KIND_FACTORY    13   // the Vehicle Factory (M3: st_factory builds the vehicles on its pad)
#define ST_KIND_DEPOT      14   // the Repair and Refit Depot (M3: repairs and refits the vehicles parked on it)
#define ST_KIND_RADAR      15   // the Radar Mast (its side's radar sees round it: st_radar)
#define ST_KIND_HELIPAD    16   // the Helipad (st_tech_heli; helicopters are built and rearmed there)
#define ST_KIND_AATOWER    17   // the Anti-Air Tower (research Anti-Air): missiles at enemy helicopters
#define ST_KIND_SUPPLYDEPOT 18  // the Supply Depot (st_supply: the store of its base; research Logistics Management); 20 is kept
#define ST_KIND_ATGUN      19   // the Anti-Tank Gun (st_atgun): shells at enemy ground vehicles, a man beside its breech; a "turret" as the MG Tower
#define ST_KINDS           19

#define ST_BSTATE_FRAME    0    // placed, not yet built up: it does no work
#define ST_BSTATE_DONE     1    // finished
#define ST_BSTATE_RAZING   2    // finished or not, being razed by its commander
#define ST_BSTATE_WRECK    3    // destroyed: its wreck, until it goes

/// Whether a kind is a barricade (6.1): not a building of the win, no frame of st_frames_max, its own cap.
stock bool:St_KindBarricade(kind)
{
	return kind >= ST_KIND_SANDBAGS && kind <= ST_KIND_SCRAPWALL;
}

/// Whether a building of a kind keeps its enemies from moving the zone it stands in (St_CapBarring): finished ones, the deployed truck, sentries, and with mode 1 barricades. Never a frame,
/// a wreck or a transporter pad.
stock bool:St_CapCounts(mode, kind, bstate)
{
	if (bstate != ST_BSTATE_DONE && bstate != ST_BSTATE_RAZING)
	{
		return false;
	}
	if (kind < ST_KIND_TRUCK || kind > ST_KINDS || kind == ST_KIND_PAD)
	{
		return false;
	}
	return mode == 1 || !St_KindBarricade(kind);
}
