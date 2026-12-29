/*
 * st_aicmdr.inc -- the AI commander's decisions as arithmetic (docs\STRATEGY.txt 3.8): what to build next, what to research, which
 * target is worth an attack and what force it needs, when a group goes, holds or falls back, how the side's AI is shared out, which
 * vehicle suits. st_aicmdr.amxx looks at the match, hands the numbers in and does what comes out.
 *
 * Nothing here touches the game. tools\strategy\st_aicmdr.test.mjs reads THIS FILE, turns it into JavaScript and runs it (node --test):
 * it keeps to st_field.inc's subset: stock functions, integers and bools, one declaration a line, no strings, no ternaries, a division
 * only as "(a) / b" of numbers that are never negative.
 *
 * GPLv3, as the rest of the plugins (LICENSE.md).
 */
#if defined _st_aicmdr_included
	#endinput
#endif
#define _st_aicmdr_included

/* ---- what the AI wants to build (ST_KIND_*'s order of need) -------------------------------------------------------------- */

#define ST_AIW_NONE       0
#define ST_AIW_BARRACKS   1
#define ST_AIW_REFINERY   2
#define ST_AIW_ARMORY     3
#define ST_AIW_TOWER      4
#define ST_AIW_LAB        5
#define ST_AIW_FACTORY    6
#define ST_AIW_DEPOT      7
#define ST_AIW_FORWARD    8     // a barracks toward the front: shorter walks
#define ST_AIW_BARRICADE  9
#define ST_AIW_RADAR      10    // the Radar Mast: once its Research Lab stands (the plugin looks)
#define ST_AIW_SUPPLY     11    // the Supply Depot (st_supply; research Logistics Management)
#define ST_AIW_AATOWER    12    // the Anti-Air Tower: once an enemy aircraft was seen
#define ST_AIW_HELIPAD    13    // the Helipad: once its AI can fly (st_aiplan.inc StAp_Helipad)
#define ST_AIW_ATGUN      14    // the Anti-Tank Gun: once enemy vehicles were met (st_ai_atgun; st_aiplan.inc StAp_AtGuns)
#define ST_AIW_KINDS      14

/* ---- an operation's stages ----------------------------------------------------------------------------------------------- */

#define ST_AIO_NONE       0
#define ST_AIO_GATHER     1     // its members walk to the rally point and wait for each other
#define ST_AIO_SPLIT      2     // the flanking group walks round, the rest wait
#define ST_AIO_GO         3     // everyone attacks
#define ST_AIO_BACK       4     // lost: back to the rally point

#define ST_AIT_ZONE       1     // the kinds of target
#define ST_AIT_BUILDING   2
#define ST_AIT_TRUCK      3
#define ST_AIT_SCOUT      4     // the enemy's base, nothing in it found yet

/// The share a bar of percent takes of n, rounded down.
stock StAi_Pct(n, pct)
{
	if (n <= 0 || pct <= 0)
	{
		return 0;
	}
	return (n * pct) / 100;
}

/// The larger of two.
stock StAi_Max(a, b)
{
	if (a > b)
	{
		return a;
	}
	return b;
}

/// The smaller of two.
stock StAi_Min(a, b)
{
	if (a < b)
	{
		return a;
	}
	return b;
}

/**
 * How much the side wants a building now, 0 not at all; the highest is built (or saved for) next.
 *   have       how many of it stand, frames too      cap    the most it may have (0: no cap)
 *   barracks, refineries, factories   how many of those stand finished
 *   nodes      the free nodes it could put a refinery on now
 *   danger     0 to 100: how hard its base or zones are pressed      vehicles   vehicles it has
 *   minutes    minutes into the match                 pool   its credits
 */
stock StAi_BuildScore(want, have, cap, barracks, refineries, factories, nodes, danger, vehicles, minutes, pool)
{
	if (cap > 0 && have >= cap)
	{
		return 0;
	}
	if (want == ST_AIW_BARRACKS)
	{
		if (have == 0)
		{
			return 1000;    // without one nobody comes back
		}
		if (have == 1 && refineries >= 2)
		{
			return 330;
		}
		return 0;
	}
	if (want == ST_AIW_REFINERY)
	{
		if (nodes <= 0)
		{
			return 0;
		}
		if (have == 0)
		{
			return 900;
		}
		if (have < 3)
		{
			return 640;
		}
		return 420;
	}
	if (want == ST_AIW_FACTORY)
	{
		if (barracks < 1 || refineries < 1)
		{
			return 0;
		}
		if (have == 0)
		{
			return 600;
		}
		if (have == 1 && ((refineries >= 5 && pool > 3000) || (refineries >= 3 && StAi_Rich(pool) > 0)))
		{
			return 200;
		}
		return 0;
	}
	if (want == ST_AIW_LAB)
	{
		if (refineries < 1 || have > 0)
		{
			return 0;
		}
		return 500;
	}
	if (want == ST_AIW_TOWER)
	{
		if (barracks < 1 || (refineries < 1 && danger < 20))
		{
			return 0;    // the income first
		}
		// one early, more as it is pressed or the match goes on
		if (have == 0 && minutes >= 2)
		{
			return 360 + danger;
		}
		if (have < 2 + (danger) / 20 + (minutes) / 5 + StAi_Rich(pool) * 2)
		{
			return 220 + danger * 3;
		}
		return 0;
	}
	if (want == ST_AIW_ARMORY)
	{
		if (barracks < 1)
		{
			return 0;
		}
		if (have == 0)
		{
			return 380;
		}
		return 0;
	}
	if (want == ST_AIW_DEPOT)
	{
		if (factories < 1 || vehicles < 2)
		{
			return 0;
		}
		if (have == 0)
		{
			return 370;
		}
		return 0;
	}
	if (want == ST_AIW_FORWARD)
	{
		if (barracks < 1 || refineries < 2 || have > barracks)
		{
			return 0;                   // one at a time: the next is reached from this one once it stands
		}
		return 350 - have * 4;   // before a second one at home: every man walks from the foremost
	}
	if (want == ST_AIW_BARRICADE)
	{
		if (have >= 8 || refineries < 2 || factories < 1 || pool < 900)
		{
			return 0;
		}
		return 60 + danger;
	}
	if (want == ST_AIW_RADAR)
	{
		if (have > 0 || refineries < 2)
		{
			return 0;
		}
		return 300;
	}
	return 0;
}

/**
 * Whether a barracks behind the others is taken down for one farther forward.
 *   finished   its finished barracks    cap   how many it may have    places   open points farther forward
 */
stock bool:StAi_Leaps(finished, cap, places, danger, pool, cost)
{
	return cap >= 3 && finished >= cap && places > 0 && danger < 40 && pool >= cost + 800;
}

/**
 * Whether the AI pays for a forced respawn wave: enough of its players wait for it to matter, and it matters now.
 *   waiting   its dead who wait      living   its players alive      spare   its credits past the reserve and the price
 *   danger    0 to 100               attacking   its attack is under way
 */
stock bool:StAi_ForceWave(waiting, living, spare, danger, bool:attacking)
{
	if (spare >= 12000 && waiting >= 2 && attacking)
	{
		return true;     // nothing else to spend them on
	}
	if (spare < 0 || waiting < 3 || (waiting < 5 && spare < 8000))
	{
		return false;
	}
	if (spare >= 4000 && waiting * 3 >= living)
	{
		return true;     // credits lie about: a third of the living is worth it
	}
	if (spare >= 8000 && attacking)
	{
		return true;     // so many that they are worth less than the half minute
	}
	if (waiting * 2 < living)
	{
		return false;    // the next free wave is soon enough
	}
	if (danger >= 40)
	{
		return true;
	}
	return attacking && spare >= 600;
}

/**
 * How much a research item is worth now (0: not wanted). item is st_kits.inc's ST_RES_* number.
 *   armour     enemy tanks, APCs and other armour seen lately      infantry   enemy soldiers and players seen lately
 *   factories  its finished factories     losses   vehicles it lost     buildings  enemy buildings it knows of
 *   refineries its income
 */
stock StAi_ResearchScore(item, armour, infantry, factories, losses, buildings, refineries)
{
	if (item == 1)                      // Field Armour
	{
		return 300 + StAi_Min(infantry, 20) * 4;
	}
	if (item == 2)                      // Improved Arms
	{
		return 290 + StAi_Min(infantry, 20) * 4;
	}
	if (item == 3)                      // Anti-Armour Rockets
	{
		return 120 + StAi_Min(armour, 6) * 90;
	}
	if (item == 4)                      // Demolitions
	{
		return 100 + StAi_Min(buildings, 6) * 25;
	}
	if (item == 5)                      // Reinforced Barricades
	{
		return 60;
	}
	if (item == 6)                      // Heavy Chassis: the tanks
	{
		if (factories < 1)
		{
			return 150;
		}
		return 480;
	}
	if (item == 11)                     // Energy Weapons: the way to the Lance
	{
		return 90 + StAi_Min(refineries, 6) * 25;
	}
	if (item == 12)                     // Orbital Lance
	{
		return 120 + StAi_Min(refineries, 6) * 30;
	}
	if (item == 14)                     // Combat Shielding: dear, when the money comes in by itself
	{
		if (refineries < 3)
		{
			return 0;
		}
		return 40 + StAi_Min(refineries, 8) * 5;
	}
	if (item == 13)                     // Heavy Hull
	{
		if (factories < 1)
		{
			return 80;
		}
		return 200 + StAi_Min(losses, 6) * 15;
	}
	return 110 + StAi_Min(refineries, 6) * 10;   // an item this table does not know yet: once the known ones are done
}

/**
 * How good a target is; 0 or less: leave it.
 *   kind     ST_AIT_*      worth   the thing's own value (a zone's nodes, a building's part in the war)
 *   steps    the way from its own ground to it, in the drive net's points (about 384 units each)
 *   foes     enemies it expects there      fails   attacks on it that failed lately
 *   lead     zones it holds more than the enemy (negative: fewer), plus 20 so that it is never negative
 *   aggr     st_ai_aggression, 0 to 100
 */
stock StAi_TargetScore(kind, worth, steps, foes, fails, lead, aggr)
{
	new score = 200 + worth;
	if (kind == ST_AIT_BUILDING || kind == ST_AIT_TRUCK || kind == ST_AIT_SCOUT)
	{
		// the enemy's base: once ahead, or for a commander who likes it
		score = worth + aggr + lead * 12 - 200;
	}
	score -= StAi_Min(steps, 200) * 2;
	score -= StAi_Min(foes, 30) * (12 - (aggr) / 12);
	score -= StAi_Min(fails, 5) * 90;
	return score;
}

/// The force (in men; a vehicle counts several) an attack should have before it goes.
stock StAi_NeedForce(kind, foes, fails, aggr, available)
{
	new need = 5;
	if (kind == ST_AIT_BUILDING)
	{
		need = 10;
	}
	if (kind == ST_AIT_TRUCK || kind == ST_AIT_SCOUT)
	{
		need = 12;
	}
	new against = foes * (170 - StAi_Min(aggr, 100));
	need = StAi_Max(need, (against) / 100 + 2);
	need += StAi_Min(fails, 4) * 3;
	// never more than it can bring: it would wait for ever
	return StAi_Max(StAi_Min(need, StAi_Pct(available, 85)), 3);
}

/// Tenths of a second until a unit is told again: when it could be near the end of a leg this long (a soldier is there at 420 units, and runs 260 a
/// second), at most 4 seconds.
stock StAi_OrderWait(dist)
{
	new left = (dist - 420) * 10;
	return StAi_Max(StAi_Min((left) / 260, 40), 5);
}

/**
 * Whether the crew of an AI's vehicle that stands gets out and goes on foot: nobody sits in one that goes nowhere while the others fight.
 *   still    seconds it stands              most   how long that may be (0: for ever)      foes  enemies its gun could reach
 *   driver   for the one at the wheel       sent   whether it was told to go somewhere     mending   it stands for repairs
 */
stock bool:StAi_CrewOut(still, most, foes, bool:driver, bool:sent, bool:mending)
{
	if (most <= 0 || foes > 0 || mending)
	{
		return false;
	}
	if (driver)
	{
		return sent && still >= most * 2;    // it waits at the wheel for the next attack, but not in one that is stuck
	}
	return still >= most;
}

/// For how long nobody gets in again after the crew left it for the times-th time without its having got on.
stock StAi_CrewStays(times)
{
	return StAi_Min(StAi_Max(times, 1) * 90, 360);
}

/**
 * Whether a man who rides in an AI's vehicle gets out now.
 *   stage     the operation's (his is whether he belongs to it)     away    the vehicle's way to the target      still   seconds it stands
 *   driver    somebody is at its wheel                          mending it goes back for repairs
 */
stock bool:StAi_GetsOut(stage, bool:his, away, still, bool:driver, bool:mending)
{
	if (!driver || mending)
	{
		return true;
	}
	if (!his || stage != ST_AIO_GO)
	{
		return false;    // it rides on: the next attack is a drive away
	}
	if (away <= 1800)
	{
		return true;
	}
	return still >= 12;    // it got no farther: on foot from here
}

/// Whether the gunner gets out to put a track back: off how many are off, foes how many enemies are near. With both off it goes nowhere anyway.
stock bool:StAi_MendsTrack(off, foes)
{
	if (off >= 2)
	{
		return foes < 6;
	}
	return off > 0 && foes <= 0;
}

/// How many more men a vehicle at the base takes along: an APC's free seats, two of them kept for people, nobody for another one.
stock StAi_Riders(bool:apc, taken)
{
	if (!apc)
	{
		return 0;
	}
	return StAi_Max(4 - taken, 0);
}

/**
 * Whether a man or a vehicle that is not in the running operation joins it: while the group gathers, and after it went (those who came
 * back in a respawn wave, a vehicle just built). Not in its last half minute: the way there takes longer.
 *   waited     seconds in this stage     vehicle    it drives, so it is there sooner
 */
stock bool:StAi_Joins(stage, waited, bool:vehicle)
{
	if (stage == ST_AIO_GATHER)
	{
		return true;
	}
	if (stage != ST_AIO_GO)
	{
		return false;
	}
	if (vehicle)
	{
		return waited < 210;
	}
	return waited < 150;
}

/**
 * The force at the rally point as the start of an attack counts it: vehicles alone take no zone, so until twice the patience they count only
 * once half of the men are there too.
 *   near   the force there, vehicles counted for several     there   the men on foot among it     men   the operation's men on foot
 */
stock StAi_NearWithMen(near, there, men, waited, patience)
{
	if (waited >= patience * 2 || men < 2 || there * 2 >= men)
	{
		return near;
	}
	return there;
}

/**
 * Whether everybody goes against the enemy's base now: the credits lie about and nothing is left to spend them on.
 *   rich     StAi_Rich      idle   nothing to build      full   as many vehicles as it may have      zones   those it holds      danger   0 to 100
 */
stock bool:StAi_Storms(rich, bool:idle, bool:full, zones, danger)
{
	return rich >= 2 && idle && full && zones >= 2 && danger < 40;
}

/// Whether a side has the vehicles it will get: as many as it may have, or at least four and none ordered for two minutes (no crew, no design that pays).
stock bool:StAi_Armed(have, most, since)
{
	return have >= most || (have >= 4 && (since >= 120 || since < 0));
}

/// Whether an attack musters at the barracks first: when the rally point (keep steps short of the target) is more than 12 steps on from it.
stock bool:StAi_Musters(steps, keep)
{
	return steps > keep + 12;
}

/// Whether the muster is over: most of the force is there, or it waited long enough (what is still away comes after it).
stock bool:StAi_Mustered(near, have, need, waited, patience)
{
	if (near >= need && near * 10 >= have * 6)
	{
		return true;
	}
	return waited >= StAi_Min(patience, 90);
}

/// How often a unit has hung at this place by now: the same one within 500 units and four minutes.
stock StAi_HangsHere(times, dist, secs)
{
	if (dist < 500 && secs < 240)
	{
		return times + 1;
	}
	return 1;
}

/// Whether a unit that hangs is set on along its way: when neither a nearer goal nor the walk back helped, or it hangs here the third time.
stock bool:StAi_Hops(level, times)
{
	return level >= 3 || times >= 3;
}

/**
 * The next stage of an operation.
 *   have      its force now             near     of it, at the rally point (GATHER) or the flank at its own point (SPLIT)
 *   start     its force as it went      need     what it was to have
 *   waited    seconds in this stage     patience seconds it waits at the rally point
 *   flank     the flanking group's force (0: no flank)        foes  enemies seen at the target
 */
stock StAi_OpNext(stage, have, near, start, need, waited, patience, flank, foes)
{
	if (stage == ST_AIO_GATHER)
	{
		if (have <= 0 && waited > 10)
		{
			return ST_AIO_NONE;
		}
		if (near >= need && near * 10 >= have * 7)
		{
			if (flank > 0)
			{
				return ST_AIO_SPLIT;
			}
			return ST_AIO_GO;
		}
		if (waited >= patience)
		{
			if (near * 10 >= need * 6)
			{
				if (flank > 0)
				{
					return ST_AIO_SPLIT;
				}
				return ST_AIO_GO;
			}
			if (waited >= patience * 2)
			{
				return ST_AIO_NONE;    // it never came together: another plan
			}
		}
		return ST_AIO_GATHER;
	}
	if (stage == ST_AIO_SPLIT)
	{
		if (near * 10 >= flank * 6 || waited >= 45)
		{
			return ST_AIO_GO;
		}
		return ST_AIO_SPLIT;
	}
	if (stage == ST_AIO_GO)
	{
		if (have <= 0)
		{
			return ST_AIO_NONE;
		}
		if (have * 100 < start * 35 && foes >= have)
		{
			return ST_AIO_BACK;    // lost: what is left goes back
		}
		if (waited >= 240)
		{
			return ST_AIO_BACK;    // stuck: a front that does not move
		}
		return ST_AIO_GO;
	}
	if (stage == ST_AIO_BACK)
	{
		if (waited >= 20 || have <= 0)
		{
			return ST_AIO_NONE;
		}
		return ST_AIO_BACK;
	}
	return ST_AIO_NONE;
}

/// How many men of an attack go against a second zone at the same time (0: nobody). Only when the first attack keeps all it needs and some
/// over; an easy commander never does it, a normal one with more to spare than a hard one.
stock StAi_SecondSize(men, need, difficulty)
{
	new over = difficulty >= 3 ? 9 : 14;
	if (difficulty < 2 || men < need + over)
	{
		return 0;
	}
	return StAi_Min((men - need) / 2 + 1, 9);
}

/// Whether an operation ended badly (its target's failures count): it went back, or was gone while it attacked.
stock bool:StAi_OpFailed(was, now)
{
	return now == ST_AIO_BACK || (was == ST_AIO_GO && now == ST_AIO_NONE);
}

/// How many of n free units defend: more when pressed, fewer for an aggressive commander. At least one from four units on.
stock StAi_ReserveSize(n, danger, aggr)
{
	new pct = 15 + (danger * 45) / 100;
	if (aggr < 50)
	{
		pct += (50 - aggr) / 4;
	}
	new r = StAi_Pct(n, pct);
	if (r < 1 && n >= 4)
	{
		return 1;
	}
	return r;
}

/// How many RCBots stay with their own plan (they build, clear and capture by themselves): a third, a sixth when credits lie about (StAi_Rich):
/// then the towers guard the base and the attacks are bigger.
stock StAi_FreeSize(bots, rich)
{
	if (rich > 0)
	{
		return (bots + 5) / 6;
	}
	return (bots + 2) / 3;
}

/// st_ai_aggression for a side with so many credits lying about (StAi_Rich): it goes for the enemy's base sooner and keeps fewer men back.
stock StAi_Push(aggr, rich)
{
	return StAi_Min(aggr + rich * 25, 100);
}

/// The free ground between two things (squares: their middles and half their sizes), as a vehicle needs it to drive between them. Less than 0:
/// they overlap.
stock StAi_Gap(ax, ay, ahalf, bx, by, bhalf)
{
	new dx = ax - bx, dy = ay - by;
	if (dx < 0)
	{
		dx = -dx;
	}
	if (dy < 0)
	{
		dy = -dy;
	}
	return StAi_Max(dx, dy) - ahalf - bhalf;
}

/// Whether something with this half size at (px, py) leaves the way from a to b open for a vehicle (room: from the way's middle to its side).
stock bool:StAi_WayOpen(ax, ay, bx, by, px, py, half, room)
{
	new r = (half + room) / 10;
	return StAi_OffLine(ax, ay, bx, by, px, py) >= r * r;
}

/// How far a point (px, py) is off the straight line from a to b, squared, in the units' tenths (so that it fits a cell); its ends count too.
stock StAi_OffLine(ax, ay, bx, by, px, py)
{
	new dx = (bx - ax) / 10, dy = (by - ay) / 10, qx = (px - ax) / 10, qy = (py - ay) / 10;
	new len = dx * dx + dy * dy, dot = qx * dx + qy * dy;
	if (len > 0 && dot > 0)
	{
		if (dot >= len)
		{
			qx -= dx;
			qy -= dy;
		}
		else
		{
			new part = StAi_Max((len) / 1000, 1), t = (dot) / part;   // thousandths of the way
			qx -= (dx * t) / 1000;
			qy -= (dy * t) / 1000;
		}
	}
	return qx * qx + qy * qy;
}

/// How many builders the side's frames get: two a frame, six at most, never more than a third of the bots (one at least).
stock StAi_BuilderSize(frames, bots)
{
	if (frames <= 0 || bots <= 0)
	{
		return 0;
	}
	new most = StAi_Max((bots + 1) / 3, 1);
	return StAi_Min(StAi_Min(frames * 2, 6), most);
}

/**
 * How a tower's spot is valued: traffic the routes that pass near it (of the enemy's ways to the side's things), links how many ways
 * leave the net's point (few: a narrow place), towers how many stand near already.
 */
stock StAi_ChokeScore(traffic, links, towers)
{
	new open = StAi_Min(links, 8);
	return StAi_Min(traffic, 10) * 20 + (8 - open) * 8 - towers * 45;
}

/**
 * How much a chassis suits (0: no). chassis is st_factory.inc's ST_CH_*; have how many of it the side has or has queued, total all.
 *   armour enemy armour seen lately, foot enemy infantry, crews men free for a vehicle, attack whether an attack is planned, rich StAi_Rich
 */
stock StAi_VehicleScore(chassis, have, total, armour, foot, crews, bool:attack, rich)
{
	if (crews < 2)
	{
		return 0;
	}
	if (chassis == 1)                   // buggy: scouts, early
	{
		if (have >= 2 + (rich > 1 ? 1 : 0))
		{
			return 0;
		}
		return StAi_Max(120 - total * 25, rich > 1 ? 60 : 0);   // credits lie about and the tanks are at their limit: one more of the others
	}
	if (chassis == 2)                   // APC: carries men and spawns them
	{
		if (have >= 2 + (rich > 1 ? 1 : 0))
		{
			return 0;
		}
		return 150 + StAi_Min(foot, 15) * 3 - have * 70;
	}
	if (chassis == 3)                   // light tank
	{
		return 170 + StAi_Min(armour, 5) * 12 - have * 25;
	}
	if (chassis == 4)                   // medium tank
	{
		return 220 + StAi_Min(armour, 5) * 22 - have * 25;
	}
	if (chassis == 5)                   // heavy tank
	{
		return 230 + StAi_Min(armour, 5) * 30 - have * 45;
	}
	if (chassis == 6)                   // artillery: behind an attack
	{
		if (rich > 0 && have < (rich > 1 ? 3 : 2) && total >= 2)
		{
			return 240;                 // credits lie about: two of them, attack or not
		}
		if (have >= 1 || total < 2 || !attack)
		{
			return 0;
		}
		return 240;
	}
	return 0;                           // the walker and the aircraft take a player's hands
}

/// A vehicle's weight in a force: its share of an infantryman's count, by ST_VEH_* type.
stock StAi_VehicleForce(type)
{
	if (type == 1 || type == 8 || type == 10)
	{
		return 5;
	}
	if (type == 2 || type == 4)
	{
		return 2;
	}
	if (type == 5)
	{
		return 3;
	}
	return 1;
}

/// A crewed vehicle's health at which it goes back for repairs, and at which it returns to the fight: whether it is on repair now.
stock bool:StAi_Repair(bool:repairing, pct)
{
	if (repairing)
	{
		return pct < 85;
	}
	return pct < 35;
}

/// Whether the AI approves a vehicle request: the pool keeps the price of a building it needs badly (urgent) beside the reserve.
stock bool:StAi_Approve(pool, cost, reserve, urgent, vehicles, most)
{
	if (most > 0 && vehicles >= most)
	{
		return false;
	}
	return pool >= cost + reserve + urgent;
}

/// Seconds between two thoughts of one kind, by difficulty 1 to 3 (tenths).
stock StAi_ThinkTenths(difficulty)
{
	if (difficulty <= 1)
	{
		return 40;
	}
	if (difficulty == 2)
	{
		return 24;
	}
	return 14;
}

/// The credits a difficulty leaves lying beside the respawn reserve: the easy one is slow to spend.
stock StAi_KeepBack(difficulty)
{
	if (difficulty <= 1)
	{
		return 500;
	}
	if (difficulty == 2)
	{
		return 100;
	}
	return 0;
}

/// How many credits lie about: 0 below 5000, 1 from there, 2 from 9000. More towers, a second factory, artillery, waves then.
stock StAi_Rich(pool)
{
	if (pool >= 9000)
	{
		return 2;
	}
	if (pool >= 5000)
	{
		return 1;
	}
	return 0;
}

/// The most vehicles a difficulty keeps; credits that lie about buy some more.
stock StAi_VehicleMost(difficulty, bots, cap, pool)
{
	new n = 2 + difficulty * 2;
	if (pool > 2500)
	{
		n += StAi_Min((pool) / 2500, 4);
	}
	n = StAi_Min(n, (bots) / 3 + 1);
	if (cap > 0)
	{
		n = StAi_Min(n, cap);
	}
	return n;
}
