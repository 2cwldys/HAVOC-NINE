// st_units.inc -- STRATEGY's AI as units (docs\STRATEGY.txt 14): the order kinds, the unit kinds, and the plain rules of
// st_units.amxx -- the groups, when an order ends, and the selection box -- with no native and no game in them.
//
// st_api.inc includes this file for its ST_UNITS block (the natives and the forward). tools\strategy\st_units.test.mjs turns the
// stocks below into JavaScript and runs them, so they keep to the same subset as st_rules.inc and st_field.inc: integers and
// bools only (coordinates in whole units), no strings, no natives, and a division only in the form "(a) / b".
//
// GPLv3, as the rest of the plugins (LICENSE.md).

#if defined _st_units_included
	#endinput
#endif
#define _st_units_included

/* ---- the orders (STRATEGY.txt 14.3; the numbers are the sheet's rows) ---------------------------------------------------- */

#define ST_ORDER_NONE        0
#define ST_ORDER_MOVE        1   // to a point; fights back only when hit, and keeps going
#define ST_ORDER_ATTACKMOVE  2   // to a point or a zone (its middle, its radius the leash), fighting what it meets
#define ST_ORDER_ATTACK      3   // one target (an enemy building or the truck: target is its entity) until it falls
#define ST_ORDER_CAPTURE     4   // into a zone (target is the zone's handle) until the side holds it
#define ST_ORDER_DEFEND      5   // holds a point; chases at most st_ai_leash from it, and goes back
#define ST_ORDER_HOLD        6   // stays where it is (or at the point); fires at what is in range
#define ST_ORDER_FOLLOW      7   // follows a player of the side (target is his id)
#define ST_ORDER_BOARD       8   // M3: walks to a vehicle of its side (target its entity) and takes a seat (bots; St_AiSeat's)
#define ST_ORDER_UNLOAD      9   // M3: a unit in a vehicle gets out where the vehicle comes within ST_UNLOAD_REACH of the point
#define ST_ORDER_BUILD       10  // M3: an Engineer builds or repairs (target the frame). ST_ORDER_NOT_YET until then
#define ST_ORDER_RELEASE     11  // back to its own play (objectives, roaming); the unit has no order after it
#define ST_ORDER_DRIVE       12  // walks to a vehicle of its side (target its entity) and takes the wheel (a bot or a soldier, 8.10.10)
#define ST_ORDER_KINDS       12

// What st_unit_order and st_group_order answer.
#define ST_ORDER_GIVEN       1
#define ST_ORDER_REFUSED     0   // not a unit of a side, not a known kind, a target that is not there, not in play
#define ST_ORDER_NOT_YET     -1  // build: its contract is fixed; it switches on in a later pass (board and unload are live from M3)

// Why an order ended: st_unit_order_end's reason.
#define ST_END_DONE          1   // the point reached (move, attack-move), the target fallen (attack), the zone held (capture)
#define ST_END_REPLACED      2   // a new order took its place
#define ST_END_RELEASED      3   // Release: the commander, or the plugin (the match is over)
#define ST_END_LAPSED        4   // no progress for st_order_timeout seconds: the unit released itself
#define ST_END_DIED          5   // the unit died, or is gone (a respawned unit has no order)
#define ST_END_LOST          6   // what it followed or boarded is gone (the player died or left)

// The kinds of unit (st_units_list's mask, st_unit_info's answer). Human players are never units.
#define ST_UNIT_BOT          1   // an RCBot of a side
#define ST_UNIT_SOLDIER      2   // an msscript faction soldier of a side (noise1 ms_guard, iuser3 -1, team its side)
#define ST_UNIT_ANY          3

#define ST_GROUPS            9   // the commander's groups, 1 to 9
#define ST_ORDER_REACH       96  // within this of its point across the floor an order to a point is reached (msscript's FA_ARRIVE)
#define ST_ORDER_REACH_Z     128 // and within this up or down (a floor point against a body's middle)
#define ST_ORDER_STEP        64  // coming this much nearer its point is progress (the lapse clock starts again)
#define ST_PICK_RADIUS       96  // a click picks the unit nearest it within this, across the floor
#define ST_BOARD_REACH       128 // a boarding unit this near its vehicle's box, across the floor, climbs in
#define ST_UNLOAD_REACH      300 // a unit's vehicle this near its unload point, across the floor: it gets out

// The dots the side sees for its units' orders (st_radar's MARKS kinds: the client's MARK_*).
#define ST_DOT_NONE          0
#define ST_DOT_ATTACK        1
#define ST_DOT_MOVE          2
#define ST_DOT_DEFEND        3
#define ST_DOT_ORDER         4

// The selection modes of a box or a click (st_sel_box, st_sel_pick).
#define ST_SEL_REPLACE       0   // the hits become the selection
#define ST_SEL_ADD           1   // the hits are added (Shift)
#define ST_SEL_TOGGLE        2   // each hit goes in, or out if it was in (Ctrl+click)

/* ---- the kinds ---------------------------------------------------------------------------------------------------------- */

/** Whether kind is an order (1 to ST_ORDER_KINDS). */
stock bool:St_OrderKnown(kind)
{
	return kind >= ST_ORDER_MOVE && kind <= ST_ORDER_KINDS;
}

/** Whether an order waits for a later pass (build): its contract is fixed, and it answers ST_ORDER_NOT_YET. Board and unload are M3's. */
stock bool:St_OrderLater(kind)
{
	return kind == ST_ORDER_BUILD;
}

/**
 * What an order needs: 1 a point (move, attack-move, defend, unload), 2 a target (attack a building, capture a zone, follow a
 * player, board, build), 0 nothing (hold: where the unit stands; release). Attack-move takes a zone as its target instead of a
 * point (its middle and radius), and hold a point when one is given.
 */
stock St_OrderNeeds(kind)
{
	if (kind == ST_ORDER_MOVE || kind == ST_ORDER_ATTACKMOVE || kind == ST_ORDER_DEFEND || kind == ST_ORDER_UNLOAD)
	{
		return 1;
	}
	if (kind == ST_ORDER_ATTACK || kind == ST_ORDER_CAPTURE || kind == ST_ORDER_FOLLOW || kind == ST_ORDER_BOARD || kind == ST_ORDER_BUILD ||
		kind == ST_ORDER_DRIVE)
	{
		return 2;
	}
	return 0;
}

/** The dot an order shows the side (STRATEGY.txt 14.3: red attack, green move, blue defend); ST_DOT_NONE for none (follow, release). */
stock St_OrderDot(kind)
{
	if (kind == ST_ORDER_ATTACKMOVE || kind == ST_ORDER_ATTACK || kind == ST_ORDER_CAPTURE)
	{
		return ST_DOT_ATTACK;
	}
	if (kind == ST_ORDER_MOVE || kind == ST_ORDER_UNLOAD)
	{
		return ST_DOT_MOVE;
	}
	if (kind == ST_ORDER_DEFEND || kind == ST_ORDER_HOLD)
	{
		return ST_DOT_DEFEND;
	}
	if (kind == ST_ORDER_BOARD || kind == ST_ORDER_BUILD || kind == ST_ORDER_DRIVE)
	{
		return ST_DOT_ORDER;
	}
	return ST_DOT_NONE;
}

/**
 * The order a mark of the commander's gives the selected group (st_mark_placed's kind: 1 attack, 2 move, 3 defend, 4 order).
 * near_enemy_building: an enemy building or truck stands at the mark (then attack is ST_ORDER_ATTACK on it); in_zone_not_ours: the
 * mark lies in a zone the side does not hold (then attack is ST_ORDER_CAPTURE of it). ST_ORDER_NONE for a mark that orders nothing.
 */
stock St_MarkOrder(markkind, bool:near_enemy_building, bool:in_zone_not_ours)
{
	if (markkind == 1)
	{
		if (near_enemy_building)
		{
			return ST_ORDER_ATTACK;
		}
		return in_zone_not_ours ? ST_ORDER_CAPTURE : ST_ORDER_ATTACKMOVE;
	}
	if (markkind == 2)
	{
		return ST_ORDER_MOVE;
	}
	if (markkind == 3)
	{
		return ST_ORDER_DEFEND;
	}
	return ST_ORDER_NONE;
}

/* ---- groups: each unit keeps the groups it is in as bits ------------------------------------------------------------------ */

/** A group's bit (1 to ST_GROUPS); 0 for no such group. */
stock St_GroupBit(group)
{
	if (group < 1 || group > ST_GROUPS)
	{
		return 0;
	}
	return 1 << (group - 1);
}

/** The groups mask with a group put in (on) or taken out; a group that is not one leaves it as it was. */
stock St_GroupSet(mask, group, bool:on)
{
	new bit = St_GroupBit(group);
	if (on)
	{
		return mask | bit;
	}
	return mask & ~bit;
}

/** Whether a groups mask holds a group. */
stock bool:St_GroupHas(mask, group)
{
	new bit = St_GroupBit(group);
	return bit != 0 && (mask & bit) != 0;
}

/** The lowest group a mask holds (1 to ST_GROUPS), 0 for none: what a unit's label shows. */
stock St_GroupFirst(mask)
{
	for (new g = 1; g <= ST_GROUPS; g++)
	{
		if ((mask & (1 << (g - 1))) != 0)
		{
			return g;
		}
	}
	return 0;
}

/* ---- an order's end ------------------------------------------------------------------------------------------------------ */

/** A whole number's size. */
stock St_Abs(n)
{
	return n < 0 ? -n : n;
}

/** Whether a unit at (dx, dy, dz) from its point has reached it: ST_ORDER_REACH across the floor, ST_ORDER_REACH_Z up or down. */
stock bool:St_OrderReached(dx, dy, dz)
{
	return dx * dx + dy * dy <= ST_ORDER_REACH * ST_ORDER_REACH && St_Abs(dz) <= ST_ORDER_REACH_Z;
}

/**
 * Whether an order has ended by itself, and why (STRATEGY.txt 14.5): ST_END_DONE, ST_END_LOST, or 0 while it runs.
 *   reached       the unit is at its point (St_OrderReached)
 *   target_gone   its target is gone: the building fallen or a wreck, the followed player dead or away
 *   zone_owner    capture: who holds the zone now; side the unit's
 * Defend and hold never end by themselves: they hold until a new order, Release or death.
 */
stock St_OrderEnd(kind, bool:reached, bool:target_gone, zone_owner, side)
{
	if (kind == ST_ORDER_UNLOAD)
	{
		return reached ? ST_END_DONE : 0;   // reached: the unit is out of its vehicle (got out at the point, or was out already)
	}
	if (kind == ST_ORDER_MOVE || kind == ST_ORDER_ATTACKMOVE)
	{
		return reached ? ST_END_DONE : 0;
	}
	if (kind == ST_ORDER_ATTACK)
	{
		return target_gone ? ST_END_DONE : 0;
	}
	if (kind == ST_ORDER_CAPTURE)
	{
		if (target_gone)
		{
			return ST_END_LOST;
		}
		return (zone_owner == side && side != 0) ? ST_END_DONE : 0;
	}
	if (kind == ST_ORDER_FOLLOW || kind == ST_ORDER_BOARD || kind == ST_ORDER_DRIVE)
	{
		return target_gone ? ST_END_LOST : 0;
	}
	return 0;
}

/**
 * What a unit does once its order is done: it holds where it is (ST_ORDER_HOLD), as msscript's soldiers hold their point, so that a
 * moved unit stays moved; a captured zone is defended (ST_ORDER_DEFEND at its middle, its radius the leash). ST_ORDER_NONE: it goes
 * back to its own play (nothing is done after a lost follow).
 */
stock St_OrderAfter(kind, reason)
{
	if (reason != ST_END_DONE)
	{
		return ST_ORDER_NONE;
	}
	if (kind == ST_ORDER_CAPTURE)
	{
		return ST_ORDER_DEFEND;
	}
	if (kind == ST_ORDER_MOVE || kind == ST_ORDER_ATTACKMOVE || kind == ST_ORDER_ATTACK || kind == ST_ORDER_UNLOAD || kind == ST_ORDER_DRIVE)
	{
		return ST_ORDER_HOLD;
	}
	return ST_ORDER_NONE;
}

/**
 * The lapse clock (STRATEGY.txt 14.5): an order lapses after timeout seconds without progress. Progress is coming ST_ORDER_STEP
 * nearer its point than the best so far, or standing at it. A holding order (defend or hold at its point, follow, capture inside its
 * zone) never lapses while it holds; timeout 0 never lapses. idle the seconds since the last progress.
 */
stock bool:St_OrderLapsed(kind, bool:holding, idle, timeout)
{
	if (timeout <= 0 || holding || kind == ST_ORDER_FOLLOW || kind == ST_ORDER_HOLD || kind == ST_ORDER_UNLOAD)
	{
		return false;
	}
	return idle >= timeout;
}

/** Whether a distance to the point (whole units) is progress against the best so far (-1: none yet). */
stock bool:St_OrderProgress(best, dist)
{
	return best < 0 || dist <= best - ST_ORDER_STEP;
}

/* ---- selecting -------------------------------------------------------------------------------------------------------- */

/**
 * Whether a place (x, y) lies in the box with corners (x1, y1) and (x2, y2), in either order: the client draws a box on the screen and
 * sends the floor rectangle under it, as the top-down view looks straight down. Its edges count as in it.
 */
stock bool:St_RectHas(x, y, x1, y1, x2, y2)
{
	new lx = x1 < x2 ? x1 : x2;
	new hx = x1 < x2 ? x2 : x1;
	new ly = y1 < y2 ? y1 : y2;
	new hy = y1 < y2 ? y2 : y1;
	return x >= lx && x <= hx && y >= ly && y <= hy;
}

/** Whether a unit (dx, dy across the floor from the click) is a better pick than the best so far (best_d2: its squared distance, -1 none). */
stock bool:St_PickBetter(dx, dy, best_d2)
{
	new d2 = dx * dx + dy * dy;
	if (d2 > ST_PICK_RADIUS * ST_PICK_RADIUS)
	{
		return false;
	}
	return best_d2 < 0 || d2 < best_d2;
}

/** Whether a unit is selected after a box or a click: was it before, did the box or click hit it, and the mode (ST_SEL_*). */
stock bool:St_SelAfter(bool:was, bool:hit, mode)
{
	if (mode == ST_SEL_ADD)
	{
		return was || hit;
	}
	if (mode == ST_SEL_TOGGLE)
	{
		return hit ? !was : was;
	}
	return hit;
}

/** The most a selection may hold: st_select_max, at least 1 and at most the table (cap). */
stock St_SelMax(want, cap)
{
	if (want < 1)
	{
		return 1;
	}
	return want > cap ? cap : want;
}

/* ---- AI drivers (STRATEGY.txt 8.10.10; reTS's pilot, mp.dll change 95) ----------------------------------------------------- */
// A unit at the wheel of a vehicle (a bot in the driver's seat, or a soldier reTS holds there as its AI driver) is its DRIVER: the
// orders below drive the vehicle (h9_veh_pilot <vehicle> go ...) instead of walking the unit. reTS publishes the pilot's state in the
// vehicle's pev vuser4[0]: these numbers.

#define ST_PILOT_OFF         0
#define ST_PILOT_DRIVE       1
#define ST_PILOT_ARRIVED     2
#define ST_PILOT_HOLD        3
#define ST_PILOT_STUCK       4
#define ST_PILOT_NOWAY       5

#define ST_DRIVE_REACH       240  // a driver's vehicle this near its point (or arrived) has reached it
#define ST_DRIVE_STANDOFF    1600 // an attacking tank stops this far from its target (its cannon's work); other vehicles ST_DRIVE_CLOSE
#define ST_DRIVE_CLOSE       700
#define ST_DRIVE_REFOLLOW    400  // a following driver's point moves when its player is this far from it

/** Whether a driver keeps the wheel for an order (its vehicle goes): every order to a point or a target but release, board and build. */
stock bool:St_DriveKeeps(kind)
{
	return kind == ST_ORDER_MOVE || kind == ST_ORDER_ATTACKMOVE || kind == ST_ORDER_ATTACK || kind == ST_ORDER_CAPTURE ||
		kind == ST_ORDER_DEFEND || kind == ST_ORDER_HOLD || kind == ST_ORDER_FOLLOW || kind == ST_ORDER_UNLOAD || kind == ST_ORDER_DRIVE;
}

/**
 * How near its point a driver's vehicle stops (the pilot's arrive): a move ST_DRIVE_REACH less a little, an attack-move or a defend
 * wider, a zone two fifths of its radius in, a follow ST_DRIVE_REFOLLOW, an unload short of ST_UNLOAD_REACH, an attack its standoff
 * (tank: the cannon's, else close). radius a zone's, 0 none.
 */
stock St_DriveArrive(kind, radius, bool:tank)
{
	if (kind == ST_ORDER_ATTACK)
	{
		return tank ? ST_DRIVE_STANDOFF : ST_DRIVE_CLOSE;
	}
	if (kind == ST_ORDER_CAPTURE)
	{
		new r = (radius * 2) / 5;
		return r > 200 ? r : 200;
	}
	if (kind == ST_ORDER_ATTACKMOVE || kind == ST_ORDER_DEFEND)
	{
		return 320;
	}
	if (kind == ST_ORDER_FOLLOW)
	{
		return ST_DRIVE_REFOLLOW;
	}
	if (kind == ST_ORDER_UNLOAD)
	{
		return ST_UNLOAD_REACH - 60;
	}
	return ST_DRIVE_REACH - 40;
}

/**
 * How a driver's order to a point stands by its pilot's state: ST_END_DONE when it arrived (a move, attack-move, unload; a defend and a
 * hold never end by themselves, an attack and a capture end by their target), ST_END_LAPSED when it is stuck or has no way, 0 while it
 * goes.
 */
stock St_DriveEnd(kind, pilot)
{
	if (pilot == ST_PILOT_STUCK || pilot == ST_PILOT_NOWAY)
	{
		return (kind == ST_ORDER_HOLD || kind == ST_ORDER_DEFEND) ? 0 : ST_END_LAPSED;
	}
	if (pilot == ST_PILOT_ARRIVED && (kind == ST_ORDER_MOVE || kind == ST_ORDER_ATTACKMOVE || kind == ST_ORDER_UNLOAD))
	{
		return ST_END_DONE;
	}
	return 0;
}

/** Whether one more AI driver may take a wheel on a side: drivers the side has now, against st_ai_drivers (0: none at all). */
stock bool:St_DriveRoom(drivers, most)
{
	return most > 0 && drivers < most;
}

/** Whether a vehicle's driver's seat takes an AI driver: its seats taken (pev iuser2, the driver's seat 1 its first bit), who may drive
 * (pev iuser4: 0 anyone; the command truck is kept for its commander), and whether it is a wreck (pev iuser3). */
stock bool:St_DriveSeatFree(seats, keeper, wreck)
{
	return (seats & 1) == 0 && keeper == 0 && wreck == 0;
}

/* ---- the order queue (STRATEGY.txt 14.3) ------------------------------------------------------------------------------- */

#define ST_QUEUE_MOST        8    // orders a unit's queue holds at the most, whatever st_order_queue says

// What an order given with Shift (st_order's "+") does with the unit's queue (St_OrderQueueTake).
#define ST_QUEUE_NOW         0    // given at once, the queue emptied: no Shift, st_order_queue 0, or nothing runs that would ever end
#define ST_QUEUE_ADD         1    // it joins the end of the queue
#define ST_QUEUE_LAST        2    // it takes the place of the last queued order, which would never end (defend, hold, follow, release)
#define ST_QUEUE_FULL        3    // st_order_queue orders wait already: refused

/** The queue's room from st_order_queue: 0 (no queue: Shift gives the order at once, as without it) to ST_QUEUE_MOST. */
stock St_OrderQueueRoom(want)
{
	if (want < 0)
	{
		return 0;
	}
	return want > ST_QUEUE_MOST ? ST_QUEUE_MOST : want;
}

/**
 * Whether an order stands for good, so nothing queued behind it would ever run: none, defend, hold, follow (it ends only when its
 * player is lost), release. A done move holds (St_OrderAfter), so a unit that has arrived takes a Shift order at once.
 */
stock bool:St_OrderStands(kind)
{
	return kind == ST_ORDER_NONE || kind == ST_ORDER_DEFEND || kind == ST_ORDER_HOLD || kind == ST_ORDER_FOLLOW || kind == ST_ORDER_RELEASE;
}

/**
 * What an order does with a unit's queue (ST_QUEUE_*): shift whether it was given with Shift, room St_OrderQueueRoom, current the unit's
 * order now, queued how many wait, last the last waiting order's kind (ST_ORDER_NONE when none wait). Without Shift an order
 * replaces the order and the queue.
 */
stock St_OrderQueueTake(bool:shift, room, current, queued, last)
{
	if (!shift || room <= 0)
	{
		return ST_QUEUE_NOW;
	}
	if (queued <= 0)
	{
		return St_OrderStands(current) ? ST_QUEUE_NOW : ST_QUEUE_ADD;
	}
	if (St_OrderStands(last))
	{
		return ST_QUEUE_LAST;
	}
	return queued >= room ? ST_QUEUE_FULL : ST_QUEUE_ADD;
}
