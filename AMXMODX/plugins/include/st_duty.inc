// st_duty.inc -- "GO TO WHO NEEDS YOU" (docs\STRATEGY.txt 14.14): the rules of st_duty.amxx as plain stocks, for the plugin and its test.
//
// st_duty.sma gathers what the game says and asks these what follows; they read nothing of the game, so tools\strategy\st_duty.test.mjs
// turns this file into JavaScript and runs every rule without a server. Keep it to what that test can turn: integers and bools, no Float,
// no strings, no natives, no tables, a division only in the form "(a) / b".
//
// GPLv3, as the rest of the plugins (LICENSE.md).

#if defined _st_duty_included
	#endinput
#endif
#define _st_duty_included

// the duties
#define ST_DUTY_NONE        0
#define ST_DUTY_HEAL        1   // a Medic goes to somebody wounded and heals him
#define ST_DUTY_MEND        2   // a Combat Engineer goes to a damaged vehicle or building and repairs it
#define ST_DUTY_WAIT        3   // a wounded bot or soldier stands still for the Medic who is almost there
#define ST_DUTY_SCOUT       4   // a Recon goes where nobody of his side has looked for a while, looks, and comes back
#define ST_DUTY_MINE        5   // a Combat Engineer lays an anti-tank mine where the side has seen enemy vehicles drive
#define ST_DUTY_SENTRY      6   // a Combat Engineer stands a sentry at a place of his side, towards where the enemy comes from
#define ST_DUTY_REARM       7   // any bot whose guns are empty goes to an Armory of his side for rounds
#define ST_DUTY_SATCHEL     8   // a Combat Engineer carries his satchel to an enemy vehicle or building, places it and runs from the blast
#define ST_DUTY_PACK        9   // a Combat Engineer packs up a sentry of his that nobody comes near any more
#define ST_DUTY_LIFT        10  // a Combat Engineer lifts an enemy mine his side has seen
#define ST_DUTY_KINDS       10

#define ST_DUTY_SECS        25    // the longest a duty holds a bot
#define ST_DUTY_WAIT_SECS   8     // the longest somebody waits for his Medic
#define ST_DUTY_WAIT_NEAR   350   // the Medic is this near when he is asked to stand still
#define ST_DUTY_GAP         5     // seconds before a bot whose duty is over gets another
#define ST_DUTY_BLOCK       30    // and before it tries one again that it could not reach

#define ST_DUTY_HEAL_FAR    1500  // the farthest a Medic goes for somebody
#define ST_DUTY_HEAL_BELOW  70    // whose health is below this percent
#define ST_DUTY_HEAL_TO     90    // and he stays until it is this much
#define ST_DUTY_HEAL_FOES   3     // enemies seen round the wounded from which nobody is sent: the Medic would die beside him
#define ST_DUTY_MEND_FAR    1200
#define ST_DUTY_MEND_BELOW  75
#define ST_DUTY_MEND_IDLE   95    // an Engineer with nothing better to do (no order, or one to defend or hold) mends whatever is below this
#define ST_DUTY_MEND_IDLE_FAR 2500 // and goes this far for it
#define ST_DUTY_MEND_FOES   2     // enemies seen round it from which nobody works there: one alone does not send him away
#define ST_DUTY_MEND_SECS   120   // the longest he works on one thing once he is there: a truck has 8000 points, he mends 50 a second
#define ST_DUTY_MEND_TO     98
#define ST_DUTY_MEND_CREW   2     // Engineers at one vehicle or building
#define ST_DUTY_HIGH        400   // up or down: a floor away is no help near by

// scouting: a trip is longer than any other duty
#define ST_SCOUT_OLD        90    // seconds nobody of the side has looked at a place before somebody is sent
#define ST_SCOUT_OLDEST     600   // older counts no more than this
#define ST_SCOUT_NEAR       1000  // no trip for a place this near to him
#define ST_SCOUT_FAR        9000
#define ST_SCOUT_VIEW       1200  // from here on, with the place in sight, it is looked at
#define ST_SCOUT_AT         300   // and this near he has looked in any case
#define ST_SCOUT_LOOK       3     // seconds he stands and looks
#define ST_SCOUT_OUT        90    // the longest way out
#define ST_SCOUT_BACK       45    // and back
#define ST_SCOUT_HOME       500   // so near to something of his own side he is back
#define ST_SCOUT_FOES       2     // enemies round him from which he turns back
#define ST_SCOUT_HURT       60    // health in percent below which he turns back
#define ST_SCOUT_MOST       2     // scouts of a side at once
#define ST_SCOUT_CLOAK      2500  // he puts his cloak on this near to the place

// mines and sentries: where the side saw the enemy (st_duty.sma's sightings)
#define ST_LAY_FRESH        420   // seconds a sighting counts
#define ST_LAY_SETTLED      15    // and it is this old before anybody goes there: they are through
#define ST_LAY_FAR          2500  // from the Engineer
#define ST_LAY_OURS         3000  // a mine lies no farther than this from something of his side
#define ST_LAY_MINE_GAP     300   // from another mine
#define ST_LAY_MINES        2     // Engineers of a side at mines at once
#define ST_LIFT_OURS        6000  // an enemy mine lies no farther than this from something of his side
#define ST_LAY_SECS         45    // the longest such a duty holds a bot
#define ST_LAY_WATCH        1500  // enemies seen this near to a place are what its sentry looks for
#define ST_LAY_SENTRY_GAP   700   // another sentry this near: the place has one
#define ST_LAY_SEEN_LEAST   3     // so many sightings near a place are worth a sentry
#define ST_LAY_SECS_MOST    95    // the longest for a sentry far out
#define ST_LAY_FAR_ZONE     4000  // from the Engineer, when he has no order: a zone's sentry, a bridge's
#define ST_LAY_FAR_BRIDGE   7500
#define ST_LAY_BRIDGE_OURS  9000  // a bridge this near to a zone or base of the side, and nearer to it than to any of an enemy's, is the side's to guard

// what a sentry is for (St_SentryWorth)
#define ST_LK_BASE          0
#define ST_LK_ZONE          1
#define ST_LK_BRIDGE        2
#define ST_LK_GUN           3     // an Anti-Tank Gun of the side's: men are what it cannot shoot at

// packing one up
#define ST_PACK_AFTER       120   // seconds it stands at least
#define ST_PACK_QUIET       240   // nobody was seen near it for so long
#define ST_PACK_LEFT        30    // its health in percent: below 25 it cannot be packed up, so it is mended first
#define ST_PACK_BETTER      1000  // St_SentryWorth of another place: from here on the enemy was seen there

// for rounds to an Armory (st_duty_rearm)
#define ST_RG_FULL          0     // St_GunLow: this gun has rounds enough
#define ST_RG_LOW           1
#define ST_RG_EMPTY         2
#define ST_REARM_LOW        20    // percent of the most it had in this life: a gun with so little is nearly empty
#define ST_REARM_FAR        5000  // the farthest Armory anybody walks to
#define ST_REARM_FOES       3     // enemies seen round it from which nobody goes there
#define ST_REARM_SECS       75    // the longest way
#define ST_REARM_WAIT       35    // the longest he stands there for his rounds: an Armory serves the same man once in st_loadout_resupply (30) seconds
#define ST_REARM_GAP        30    // seconds before he goes again, however it ended
#define ST_REARM_EACH       6     // one of so many bots of a side may be out for rounds at once
#define ST_REARM_MOST       6     // and never more than this

// a satchel to the enemy (st_duty_satchel)
#define ST_SAT_FAR          1000  // the farthest he goes with one while he has an order; with none, or one to defend or hold, ST_SAT_FAR_IDLE
#define ST_SAT_FAR_IDLE     2200
#define ST_SAT_FOES         3     // enemies seen round it from which nobody goes there
#define ST_SAT_MOST         2     // Engineers of a side out with one at once, never two to the same thing
#define ST_SAT_HURT         50    // health in percent below which he gives the way up
#define ST_SAT_SECS         35    // the longest way there
#define ST_SAT_WAIT         12    // the longest he stands beside it (his own people are too near, or it cannot be reached)
#define ST_SAT_SAFE         450   // so far from the charge he is safe: its blast reaches 200
#define ST_SAT_RUN          20    // the longest he keeps away: the fuse is 12 seconds

// the parts of a trip
#define ST_SP_OUT           0
#define ST_SP_LOOK          1
#define ST_SP_BACK          2
#define ST_SP_DONE          3   // home

#define ST_DUTY_LAST_WAY    1500  // an attack this near its point is left alone
#define ST_DUTY_SELF_BELOW  35    // a bot hurt more than this is sent nowhere

// why a bot is not taken (St_DutyTake)
#define ST_DT_OK            0
#define ST_DT_PERSON        1   // a player has the say over it
#define ST_DT_VEHICLE       2   // it sits in a vehicle or is on its way to one
#define ST_DT_ATTACK        3   // an attack's last way
#define ST_DT_GUARD         4   // alone on guard
#define ST_DT_FIGHTS        5   // it shoots, or was hit just now
#define ST_DT_HURT          6   // it needs a Medic itself
#define ST_DT_BUSY          7   // a duty holds it, or its last one is only just over
#define ST_DT_LOADED        8   // it has rounds enough

// how a duty ended (St_DutyEnd)
#define ST_DE_GOES_ON       0
#define ST_DE_DONE          1   // healed, repaired
#define ST_DE_GONE          2   // dead, destroyed, driven off
#define ST_DE_EMPTY         3   // no charge left
#define ST_DE_TIME          4   // its time is over
#define ST_DE_DANGER        5   // the enemy is there
#define ST_DE_TAKEN         6   // another order came: a player's, the commander's
#define ST_DE_DIED          7
#define ST_DE_NOWAY         8   // it could not get there
#define ST_DE_KINDS         8

/// How many of a side's units duties may hold at once: share percent of them, never more than a quarter.
stock St_DutyMost(units, share)
{
	new pct = share < 0 ? 0 : (share > 25 ? 25 : share);
	return (units * pct) / 100;
}

/// Whether an order is a way to a vehicle's seat or out of one (board, unload, drive): st_units.inc's numbers.
stock bool:St_DutyRides(order)
{
	return order == 8 || order == 9 || order == 12;
}

/**
 * Whether a duty may take a bot (ST_DT_OK) or why not.
 *   busy, person, seated, fights  what holds it        order    its order (ST_ORDER_*), away how far it is from that order's point
 *   mates                         others of its side near the point of its order: a guard who is alone stays
 *   left                          its own health in percent
 */
stock St_DutyTake(bool:busy, bool:person, bool:seated, bool:fights, order, away, mates, left)
{
	if (busy)
	{
		return ST_DT_BUSY;
	}
	if (person)
	{
		return ST_DT_PERSON;
	}
	if (seated || St_DutyRides(order))
	{
		return ST_DT_VEHICLE;
	}
	if (order >= 2 && order <= 4 && away <= ST_DUTY_LAST_WAY)
	{
		return ST_DT_ATTACK;
	}
	if ((order == 5 || order == 6) && mates <= 0)
	{
		return ST_DT_GUARD;
	}
	if (fights)
	{
		return ST_DT_FIGHTS;
	}
	if (left < ST_DUTY_SELF_BELOW)
	{
		return ST_DT_HURT;
	}
	return ST_DT_OK;
}

/// How little a wounded one is worth the walk (the lowest is gone to first), -1: not at all. left: his health in percent; dist, dz: from the
/// Medic; foes: enemies the side sees round him; person: a player before a bot at the same need.
stock St_DutyHeal(left, dist, dz, foes, bool:person)
{
	new up = dz < 0 ? -dz : dz;
	if (left >= ST_DUTY_HEAL_BELOW || left <= 0 || dist > ST_DUTY_HEAL_FAR || up > ST_DUTY_HIGH || foes >= ST_DUTY_HEAL_FOES)
	{
		return -1;
	}
	return dist + left * 10 + foes * 200 + (person ? 0 : 400);
}

/// The same for a damaged vehicle or building. track: a track is off; crewed: somebody sits in it; at_it: Engineers there or on their way; idle: the
/// Engineer has nothing better to do (St_ScoutFree).
stock St_DutyMend(left, dist, dz, foes, bool:track, bool:crewed, at_it, bool:idle)
{
	new up = dz < 0 ? -dz : dz, below = idle ? ST_DUTY_MEND_IDLE : ST_DUTY_MEND_BELOW, far = idle ? ST_DUTY_MEND_IDLE_FAR : ST_DUTY_MEND_FAR;
	if ((left >= below && !track) || left <= 0 || dist > far || up > ST_DUTY_HIGH || foes >= ST_DUTY_MEND_FOES ||
		at_it >= ST_DUTY_MEND_CREW)
	{
		return -1;
	}
	return dist + left * 6 + (track ? 0 : 200) + (crewed ? 0 : 200) + at_it * 400 + foes * 400;
}

/**
 * Whether a duty goes on (ST_DE_GOES_ON) or how it ended.
 *   there   the one it is for still stands, on its side, and has not gone off
 *   left    its health in percent       track   a track is still off
 *   charges the Medic's                 working he heals, or stands at what he mends, at this moment
 *   foes    enemies seen round it       secs    since the duty began
 */
stock St_DutyEnd(duty, bool:there, left, bool:track, charges, bool:working, foes, secs)
{
	if (!there)
	{
		return ST_DE_GONE;
	}
	if (duty == ST_DUTY_HEAL)
	{
		if (left >= ST_DUTY_HEAL_TO)
		{
			return ST_DE_DONE;
		}
		if (charges <= 0 && !working)
		{
			return ST_DE_EMPTY;
		}
		if (foes >= ST_DUTY_HEAL_FOES && !working)
		{
			return ST_DE_DANGER;
		}
	}
	if (duty == ST_DUTY_MEND)
	{
		if (left >= ST_DUTY_MEND_TO && !track)
		{
			return ST_DE_DONE;
		}
		if (foes >= ST_DUTY_MEND_FOES)
		{
			return ST_DE_DANGER;
		}
		if (working)
		{
			return secs >= ST_DUTY_MEND_SECS ? ST_DE_TIME : ST_DE_GOES_ON;
		}
	}
	return secs >= ST_DUTY_SECS ? ST_DE_TIME : ST_DE_GOES_ON;
}

/// Whether the bot is told its place (again): never yet, or the one it goes to moved (a little counts when it is near), or it stopped short.
/// dist: how far it has to go; moved: the place now from the last one told; since: tenths of a second since it was told.
stock bool:St_DutyTell(bool:told, dist, moved, since, bool:stopped, bool:in_reach)
{
	if (!told)
	{
		return true;
	}
	if (in_reach || since < 10)
	{
		return false;
	}
	if (stopped)
	{
		return true;
	}
	return dist > 400 ? moved > 200 : moved > 60;
}

/// Whether somebody is asked to stand still for his Medic: the Medic is near, no player has the say over him, he does not fight, and he does not
/// stand already.
stock bool:St_DutyWaits(medic_dist, bool:person, bool:fights, bool:stands)
{
	return medic_dist <= ST_DUTY_WAIT_NEAR && !person && !fights && !stands;
}

/// Whether a Recon may go scouting: he has no order, or one to defend or to hold. Nobody is taken out of an attack that is on its way.
stock bool:St_ScoutFree(order)
{
	return order == 0 || order == 5 || order == 6;
}

/// How much a place is worth a scout's trip, -1 not at all (the most is gone to first). age: seconds since anybody of the side looked at it; dist: from
/// the scout; foes: enemies the side sees there; towers: enemy towers it knows of that reach the place; theirs: the enemy's zone, node or base; sent:
/// scouts on their way there.
stock St_ScoutWorth(age, dist, foes, towers, bool:theirs, sent)
{
	if (age < ST_SCOUT_OLD || dist < ST_SCOUT_NEAR || dist > ST_SCOUT_FAR || foes > 0 || towers > 0 || sent > 0)
	{
		return -1;
	}
	new old = age > ST_SCOUT_OLDEST ? ST_SCOUT_OLDEST : age;
	return old * 20 + (theirs ? 2000 : 0) + ST_SCOUT_FAR - dist;
}

/// The part of the trip he is in from now on. secs: in this part so far; dist: to the place, on the way back to what is his side's; view: the place
/// lies in his sight; hit: he lost health since the trip began.
stock St_ScoutStep(part, dist, bool:view, left, bool:hit, foes, secs)
{
	if (part == ST_SP_BACK)
	{
		return dist <= ST_SCOUT_HOME ? ST_SP_DONE : ST_SP_BACK;
	}
	if (left < ST_SCOUT_HURT || hit || foes >= ST_SCOUT_FOES)
	{
		return ST_SP_BACK;
	}
	if (part == ST_SP_OUT)
	{
		if (dist <= ST_SCOUT_AT || (view && dist <= ST_SCOUT_VIEW))
		{
			return ST_SP_LOOK;
		}
		return secs >= ST_SCOUT_OUT ? ST_SP_BACK : ST_SP_OUT;
	}
	return secs >= ST_SCOUT_LOOK ? ST_SP_BACK : ST_SP_LOOK;
}

/// How much a spot where an enemy vehicle was seen is worth a mine, -1 nothing. age: seconds since; seen: how often one was seen there; dist: from the
/// Engineer; ours: from the nearest thing of his side; gap: from the nearest mine; base: it lies in a base; foes: enemies there now.
stock St_MineWorth(age, seen, dist, ours, gap, bool:base, foes)
{
	if (age < ST_LAY_SETTLED || age > ST_LAY_FRESH || dist > ST_LAY_FAR || ours > ST_LAY_OURS || gap < ST_LAY_MINE_GAP || base || foes > 0)
	{
		return -1;
	}
	new times = seen > 5 ? 5 : seen;
	return times * 1500 + ST_LAY_FAR - dist;
}

/// As St_MineWorth, with st_ai_mines: a spot on a road is worth more, one on a bridge of the side's most, for that is where the next one comes too.
/// way: ST_LW_*; idle: he has no order, so he goes farther. A bridge may lie far out.
#define ST_LW_NONE   0
#define ST_LW_ROAD   1
#define ST_LW_BRIDGE 2
/**
 * How much an enemy mine the side knows of is worth an Engineer's walk to lift it; -1: he leaves it.
 *   dist   from him     ours   from the nearest thing of the side     foes   enemies seen near it     guns   enemy towers and sentries known to reach it
 */
stock St_LiftWorth(dist, ours, foes, guns, bool:taken)
{
	if (taken || foes > 0 || guns > 0 || dist > ST_LAY_FAR || ours > ST_LIFT_OURS)
	{
		return -1;
	}
	return ST_LAY_FAR - dist + (ST_LIFT_OURS - ours) / 4;
}

stock St_MineWays(age, seen, dist, ours, gap, bool:base, foes, bool:idle, way)
{
	new far = idle ? ST_LAY_FAR_ZONE : ST_LAY_FAR;
	new reach = way == ST_LW_BRIDGE ? ST_LAY_BRIDGE_OURS : ST_LAY_OURS;
	if (age < ST_LAY_SETTLED || age > ST_LAY_FRESH || dist > far || ours > reach || gap < ST_LAY_MINE_GAP || base || foes > 0)
	{
		return -1;
	}
	new times = seen > 5 ? 5 : seen, more = way == ST_LW_BRIDGE ? 4500 : (way == ST_LW_ROAD ? 2000 : 0);
	return times * 1500 + far - dist + more;
}

/// How many of its st_mine_max mines a side's bots lay: a quarter stays for its people.
stock St_MinesOfBots(most)
{
	new keep = (most + 3) / 4;
	return most - keep;
}

/// How much a place of the side is worth a sentry, -1 nothing. kind: ST_LK_*; seen: enemies seen near it lately; dist: from the Engineer; guns:
/// sentries there; idle: he has no order, so he may go farther; based: the base has a sentry. Where the enemy was seen comes first; then a held
/// zone, a bridge, and one for the base before anybody has come.
stock St_SentryWorth(kind, seen, dist, guns, foes, bool:idle, bool:based)
{
	new far = ST_LAY_FAR;
	if (idle && (kind == ST_LK_ZONE || kind == ST_LK_GUN))
	{
		far = ST_LAY_FAR_ZONE;
	}
	if (idle && kind == ST_LK_BRIDGE)
	{
		far = ST_LAY_FAR_BRIDGE;
	}
	if (dist > far || guns > 0 || foes > 0)
	{
		return -1;
	}
	if (seen >= ST_LAY_SEEN_LEAST)
	{
		new times = seen > 20 ? 20 : seen, worth = 1000 + times * 200 - (dist) / 4;
		return worth < 1000 ? 1000 : worth;
	}
	if (kind == ST_LK_ZONE)
	{
		return 600 - (dist) / 20;
	}
	if (kind == ST_LK_GUN)
	{
		return 560 - (dist) / 20;
	}
	if (kind == ST_LK_BRIDGE)
	{
		return 500 - (dist) / 20;
	}
	return based ? -1 : 300 - (dist) / 20;
}

/// The longest a way to a sentry's place may take, in seconds.
stock St_LaySecs(dist)
{
	new secs = 20 + (dist) / 120;
	if (secs < ST_LAY_SECS)
	{
		return ST_LAY_SECS;
	}
	return secs > ST_LAY_SECS_MOST ? ST_LAY_SECS_MOST : secs;
}

/// Whether an Engineer packs up a sentry of his. secs: it stands; seen: enemies seen near it in the last ST_PACK_QUIET seconds; foes: there now; left:
/// its health in percent; lost: the zone it guards is an enemy's; need: he has no kit for another, or his side's bots have all they may; better: what
/// the best other place is worth (St_SentryWorth).
stock bool:St_SentryPacks(secs, seen, foes, left, bool:lost, bool:need, better)
{
	if (foes > 0 || left < ST_PACK_LEFT || secs < ST_PACK_AFTER)
	{
		return false;
	}
	if (lost)
	{
		return true;
	}
	return seen <= 0 && need && better >= ST_PACK_BETTER;
}

/// Whether a gap between two walls is a doorway or a passage: so narrow that a sentry in it stands in everybody's way.
stock bool:St_LayTight(one, two)
{
	return one < 130 && two < 130 && one + two < 210;
}

/// How one gun stands: rounds in it and to spare, and the most it had since he was armed.
stock St_GunLow(rounds, most)
{
	if (rounds <= 0)
	{
		return ST_RG_EMPTY;
	}
	return rounds * 100 <= most * ST_REARM_LOW ? ST_RG_LOW : ST_RG_FULL;
}

/// How a bot stands: guns he carries, how many of them are low, how many empty, and whether he had a gun since he was armed. One gun with rounds
/// enough is enough. No gun at all counts as empty only for one who had one: a kit of blades alone needs no rounds.
stock St_RoundsLeft(guns, low, empty, bool:had)
{
	if (guns <= 0)
	{
		return had ? ST_RG_EMPTY : ST_RG_FULL;
	}
	if (empty >= guns)
	{
		return ST_RG_EMPTY;
	}
	return low + empty >= guns ? ST_RG_LOW : ST_RG_FULL;
}

/// How many bots of a side may be out for rounds at once: never all of them.
stock St_RearmMost(bots)
{
	new n = (bots) / ST_REARM_EACH;
	return n < 1 ? 1 : (n > ST_REARM_MOST ? ST_REARM_MOST : n);
}

/**
 * Whether a bot may go for rounds (ST_DT_OK) or why not. rounds: St_RoundsLeft; foes: enemies the side sees near him; the rest as St_DutyTake.
 * With nothing left to fire he goes from anywhere but a vehicle or a player's order; nearly empty he stays in a fight, an attack's last way and a
 * lonely guard.
 */
stock St_RearmTake(rounds, bool:busy, bool:person, bool:seated, bool:fights, foes, order, away, mates)
{
	if (rounds == ST_RG_FULL)
	{
		return ST_DT_LOADED;
	}
	if (rounds == ST_RG_EMPTY)
	{
		return St_DutyTake(busy, person, seated, false, order, ST_DUTY_LAST_WAY + 1, 1, 100);
	}
	return St_DutyTake(busy, person, seated, fights || foes > 0, order, away, mates, 100);
}

/**
 * How little an enemy vehicle or building is worth a satchel (the lowest is gone to first), -1 not at all.
 *   dist, dz  from the Engineer       foes    enemies the side sees round it    towers  enemy towers and sentries it knows of that reach it
 *   sent      Engineers on their way  vehicle, crewed (somebody in it), frame (a building not finished)
 *   idle      he has nothing better to do (St_ScoutFree)
 */
stock St_SatchelWorth(dist, dz, foes, towers, sent, bool:vehicle, bool:crewed, bool:frame, bool:idle)
{
	new up = dz < 0 ? -dz : dz;
	if (dist > (idle ? ST_SAT_FAR_IDLE : ST_SAT_FAR) || up > ST_DUTY_HIGH || foes >= ST_SAT_FOES || towers > 0 || sent > 0)
	{
		return -1;
	}
	return dist + foes * 400 + (vehicle ? (crewed ? 0 : 200) : (frame ? 700 : 400));
}

/**
 * Whether the way to it goes on (ST_DE_GOES_ON) or how it ended before a satchel was placed.
 *   there    it still stands, and has not driven off       carried  satchels on him      left  his health in percent
 *   foes     enemies seen round it                         at_it    he stands beside it  secs  in this part (the way, beside it)
 */
stock St_SatchelOut(bool:there, carried, left, foes, bool:at_it, secs)
{
	if (!there)
	{
		return ST_DE_GONE;
	}
	if (carried <= 0)
	{
		return ST_DE_EMPTY;
	}
	if (left < ST_SAT_HURT || foes >= ST_SAT_FOES)
	{
		return ST_DE_DANGER;
	}
	return secs >= (at_it ? ST_SAT_WAIT : ST_SAT_SECS) ? ST_DE_TIME : ST_DE_GOES_ON;
}

/// Whether he keeps away from it (ST_DE_GOES_ON) or is given back. gone: it went off, or was taken off.
stock St_SatchelBack(bool:gone, secs)
{
	if (gone)
	{
		return ST_DE_DONE;
	}
	return secs >= ST_SAT_RUN ? ST_DE_TIME : ST_DE_GOES_ON;
}

/// Whether he sets it off now: he is safe, a second or more after it was placed, and nobody of his side is near it. Else the fuse does it.
stock bool:St_SatchelFires(dist, own, secs)
{
	return dist >= ST_SAT_SAFE && own <= 0 && secs >= 2;
}

/// How far an Armory is worth the walk (the nearest is gone to), -1 not at all.
stock St_RearmWorth(dist, foes)
{
	return (dist > ST_REARM_FAR || foes >= ST_REARM_FOES) ? -1 : dist;
}

/**
 * Whether the way for rounds goes on (ST_DE_GOES_ON) or how it ended.
 *   there   the Armory still stands      full    he has rounds again
 *   foes    enemies seen round it        at_it   he stands at it     secs    in this part (the way, the wait)
 */
stock St_RearmEnd(bool:there, bool:full, foes, bool:at_it, secs)
{
	if (full)
	{
		return ST_DE_DONE;
	}
	if (!there)
	{
		return ST_DE_GONE;
	}
	if (foes >= ST_REARM_FOES)
	{
		return ST_DE_DANGER;
	}
	return secs >= (at_it ? ST_REARM_WAIT : ST_REARM_SECS) ? ST_DE_TIME : ST_DE_GOES_ON;
}
