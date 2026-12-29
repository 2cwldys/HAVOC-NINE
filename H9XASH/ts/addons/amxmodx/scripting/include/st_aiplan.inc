/*
 * st_aiplan.inc -- STRATEGY: the AI commander's plan (st_aicmdr.sma): the phase of the match, what is built next and why, what is researched, the
 * jobs that are filled before anybody goes to fight, and what lies in the way of spending. Arithmetic only (tools\strategy\st_aiplan.test.mjs
 * runs these rules as they stand here). docs\STRATEGY.txt 8.21.
 *
 * GPLv3 (src\LICENSE-GPLV3.txt).
 */
#if defined _st_aiplan_included
	#endinput
#endif
#define _st_aiplan_included

#define ST_AIDLE  3000        // above this its credits must turn into something

#define ST_PH_NONE     0
#define ST_PH_OPENING  1   // barracks, two refineries, armory, lab; the nearest zones
#define ST_PH_ECONOMY  2   // refineries, Logistics Management, a Supply Depot, the factory, a tower at each way in, the radar mast
#define ST_PH_ARMY     3   // vehicles, research against what the enemy shows, the attacks
#define ST_PH_FINISH   4   // the Lance and everybody

/**
 * The phase now. It goes back when what a phase stands on is lost.
 *   was        the phase until now         minutes   into the match
 *   barracks, refineries, labs, factories, depots   its finished ones (depots: Supply Depots)
 *   supplies   whether the match has them (st_supply)        ours, theirs   zones held         credits   its pool
 */
stock StAp_Phase(was, minutes, barracks, refineries, labs, factories, depots, bool:supplies, ours, theirs, credits)
{
	if (barracks < 1 || refineries < 1)
	{
		return ST_PH_OPENING;
	}
	if ((labs < 1 || refineries < 2) && minutes < 8)
	{
		return ST_PH_OPENING;
	}
	if (factories < 1 || labs < 1 || (supplies && depots < 1) || (refineries < 3 && minutes < 12))
	{
		return ST_PH_ECONOMY;
	}
	if (was == ST_PH_FINISH && ours >= theirs)
	{
		return ST_PH_FINISH;      // it goes on until the enemy holds more
	}
	if (minutes >= 10 && ours >= theirs + 2)
	{
		return ST_PH_FINISH;
	}
	if (minutes >= 18 && ours >= theirs && credits >= 8000)
	{
		return ST_PH_FINISH;
	}
	if (minutes >= 35 && ours >= theirs)
	{
		return ST_PH_FINISH;
	}
	return ST_PH_ARMY;
}

/* ---- what is built next --------------------------------------------------------------------------------------------------------------------- */

#define ST_APW_BARRACKS   1    // the numbers of st_aicmdr.inc's ST_AIW_*, and the Supply Depot
#define ST_APW_REFINERY   2
#define ST_APW_ARMORY     3
#define ST_APW_TOWER      4
#define ST_APW_LAB        5
#define ST_APW_FACTORY    6
#define ST_APW_DEPOT      7
#define ST_APW_FORWARD    8
#define ST_APW_BARRICADE  9
#define ST_APW_RADAR      10
#define ST_APW_SUPPLY     11
#define ST_APW_AATOWER    12
#define ST_APW_HELIPAD    13

/**
 * How much the side wants a building now, 0 not at all; the highest is built (or saved for) next.
 *   have, cap    how many stand (frames too), how many it may have (0: no cap)       phase   ST_PH_*
 *   barracks, refineries, factories   its finished ones       nodes   free nodes it can build a refinery on now
 *   danger       0 to 100       vehicles   it has      credits   its pool
 *   logistics    Logistics Management is done (and supplies are on)      store   its home stock, per cent of what it holds
 *   bare         outlying barracks and factories with no Supply Depot in reach        held   a zone it holds is farther forward than its foremost barracks
 */
stock StAp_Build(want, have, cap, phase, barracks, refineries, factories, nodes, danger, vehicles, credits, bool:logistics, store, bare, bool:held)
{
	if (cap > 0 && have >= cap)
	{
		return 0;
	}
	new rich = StAp_Min((credits) / 3000, 6);
	switch (want)
	{
		case ST_APW_BARRACKS:
		{
			if (have < 1)
			{
				return 1000;       // without one nobody comes back
			}
			return (have < 2 && phase >= ST_PH_ARMY) ? 330 : 0;
		}
		case ST_APW_REFINERY:
		{
			if (nodes < 1)
			{
				return 0;
			}
			if (have < 1)
			{
				return 950;
			}
			if (have < 2)
			{
				return 740;
			}
			return have < 5 ? 700 : 480;
		}
		case ST_APW_ARMORY:
		{
			return (have < 1 && barracks > 0) ? 780 : 0;
		}
		case ST_APW_LAB:
		{
			return (have < 1 && refineries > 0) ? 760 : 0;
		}
		case ST_APW_SUPPLY:
		{
			if (!logistics || barracks < 1)
			{
				return 0;
			}
			if (have < 1)
			{
				return store < 60 ? 940 : 860;     // nothing else makes a supply
			}
			return bare > 0 ? 640 : 0;
		}
		case ST_APW_FACTORY:
		{
			if (barracks < 1 || refineries < 2)
			{
				return 0;
			}
			if (have < 1)
			{
				return 720;
			}
			return (have < 2 && rich > 0 && phase >= ST_PH_ARMY) ? 430 : 0;
		}
		case ST_APW_TOWER:
		{
			if (refineries < 1 && danger < 20)
			{
				return 0;          // the income first
			}
			if (have < 2)
			{
				return phase >= ST_PH_ECONOMY ? 560 + danger * 3 : danger * 6;
			}
			return have < 3 + (danger) / 20 + rich ? 380 + danger * 3 : 0;
		}
		case ST_APW_RADAR:
		{
			return (have < 1 && phase >= ST_PH_ECONOMY && refineries > 1) ? 520 : 0;
		}
		case ST_APW_FORWARD:
		{
			if (phase < ST_PH_ECONOMY || refineries < 2 || have > barracks || !held)
			{
				return 0;          // one at a time, and only where a zone of its own covers it
			}
			if (have < 2 && danger < 40)
			{
				return 730;        // the first one, before the factory: until it stands everybody walks the whole map to every fight
			}
			new most = phase == ST_PH_ECONOMY ? 2 : (phase == ST_PH_ARMY ? 3 : 4);
			return have < most ? 500 - have * 10 : 0;
		}
		case ST_APW_DEPOT:
		{
			return (have < 1 && factories > 0 && vehicles > 1) ? 600 : 0;
		}
		case ST_APW_BARRICADE:
		{
			return (have < 2 + rich * 2 && phase >= ST_PH_ARMY && credits > 1500) ? 120 + danger : 0;
		}
	}
	return 0;
}

/* ---- research ------------------------------------------------------------------------------------------------------------------------------- */

/**
 * How much a research item (st_kits.inc ST_RES_*) is worth now; the highest is next, 0 never.
 *   armour, infantry   what it saw of the enemy lately       bars   enemy buildings that stand in its way (or that it knows of)
 *   losses   vehicles it lost lately     flyers   enemy helicopters seen
 */
stock StAp_Research(item, phase, bool:supplies, factories, armour, infantry, bars, losses, flyers, refineries, credits)
{
	new rich = StAp_Min((credits) / 3000, 6);
	if (item >= 8 && item <= 10)
	{
		return 20 + rich;          // walkers, helicopters: people's to use
	}
	switch (item)
	{
		case 20: return supplies ? 1000 : 0;                                       // Logistics Management: without it no supply is ever made again
		case 1:  return 500 + StAp_Min(infantry, 20) * 6;                          // Field Armour
		case 2:  return 260 + StAp_Min(infantry, 20) * 4;                          // Improved Arms: three guns only (Engineer, Marksman, Medic)
		case 3:  return armour > 0 ? 520 + StAp_Min(armour, 6) * 60 : 70;          // Anti-Armour Rockets: against armour only
		case 4:  return (phase >= ST_PH_ARMY ? 420 : 200) + StAp_Min(bars, 8) * 25;   // Demolitions
		case 5:  return 60;                                                        // Reinforced Barricades
		case 6:  return factories > 0 ? 560 : 120;                                 // Heavy Chassis: the tanks
		case 7:  return 300;                                                       // Ballistics
		case 11: return (phase == ST_PH_FINISH || rich > 1) ? 640 : 380 + StAp_Min(refineries, 6) * 15;   // Energy Weapons: the Heavies' red laser MG42, the way to the Lance
		case 12: return (phase == ST_PH_FINISH || rich > 1) ? 700 : 260;           // Orbital Lance
		case 13: return factories > 0 ? 250 + StAp_Min(losses, 6) * 40 : 60;       // Heavy Hull
		case 14: return refineries > 2 ? 240 : 0;                                  // Combat Shielding
		case 15: return 50;                                                        // Smoke and Flares
		case 16: return factories > 0 ? 150 + StAp_Min(losses, 6) * 30 : 40;       // Reactive Armour
		case 17: return factories > 0 ? 140 + StAp_Min(losses, 6) * 30 : 40;       // Cage Armour
		case 18: return 45;                                                        // Mines
		case 19: return flyers > 0 ? 540 : 30;                                     // Anti-Air
	}
	return 40;
}

/* ---- the jobs ------------------------------------------------------------------------------------------------------------------------------- */

/// The share of its men on foot that goes to fight in an attack, per cent, by phase; less when its own ground is in danger.
stock StAp_AttackShare(phase, danger)
{
	new share = 80;
	if (phase <= ST_PH_OPENING)
	{
		share = 30;
	}
	else if (phase == ST_PH_ECONOMY)
	{
		share = 40;
	}
	else if (phase == ST_PH_ARMY)
	{
		share = 60;
	}
	return danger >= 40 ? (share) / 2 : share;
}

/// How many men may stand on posts (guards, zone holders, escorts), of men on foot who do not build: what the attack and the home guard leave.
stock StAp_PostRoom(men, share, reserve)
{
	new take = men * share;
	return StAp_Max(men - (take) / 100 - reserve, 0);
}

#define ST_AJ_GUARD   1   // an outlying barracks, Supply Depot or factory
#define ST_AJ_ZONE    2   // a held zone
#define ST_AJ_ESCORT  3   // a supply truck on its way
#define ST_AJ_HELP    4   // a zone being taken, a building being hit: the nearest go back there
#define ST_AJ_PLANT   5   // a refinery far from home (st_ai_posts)
#define ST_AJ_MATES   6   // one of its own people with more enemies about him than friends (st_ai_help)

/**
 * How many men a post wants.
 *   foes     enemies seen near it lately       lost    how often something was lost there lately (a truck, a building)
 *   front    it is among the two nearest the enemy      phase
 */
stock StAp_PostWant(kind, phase, foes, lost, bool:front)
{
	if (kind == ST_AJ_ESCORT)
	{
		return lost > 0 ? 2 : 0;
	}
	if (kind == ST_AJ_HELP)
	{
		return StAp_Min(StAp_Max(foes, 1) + 2, 8);
	}
	if (kind == ST_AJ_MATES)
	{
		return StAp_Min(foes + 1, 5);  // foes: how many more they are than those with him
	}
	if (kind == ST_AJ_GUARD)
	{
		return StAp_Min(2 + lost + (foes) / 3, 5);
	}
	if (kind == ST_AJ_PLANT)
	{
		return StAp_Min(1 + lost + (foes) / 3, 4);
	}
	if (phase == ST_PH_FINISH && !front)
	{
		return foes > 0 ? 1 : 0;       // everybody goes: only what is looked at stays held
	}
	return front ? StAp_Min(2 + (foes) / 3, 4) : 1;
}

/// How urgent a post is: the higher is filled first.
stock StAp_PostRank(kind, foes, lost, bool:front)
{
	new rank = kind == ST_AJ_ESCORT ? 700 : (kind == ST_AJ_GUARD ? 500 : 300);
	if (kind == ST_AJ_HELP)
	{
		rank = 1200;
	}
	if (kind == ST_AJ_MATES)
	{
		rank = 900;                    // before every guard, after a place that is being lost
	}
	if (kind == ST_AJ_PLANT)
	{
		rank = 380;                    // before a quiet zone behind, after a barracks
	}
	return rank + StAp_Min(foes, 10) * 20 + StAp_Min(lost, 3) * 60 + (front ? 90 : 0);
}

/// How good a spot is to stand guard on, -1 not at all. low: something low stands before it, towards the enemy; sides: walls beside it (0 to 2); free:
/// how far he sees over it; off: how far it lies off the way the enemy comes, in degrees.
stock StAp_GuardSpot(bool:low, sides, free, off)
{
	if (free < 400)
	{
		return -1;                     // he would look at a wall
	}
	new view = StAp_Min(free, 1000);
	return (view) / 10 + (low ? 150 : 0) + sides * 45 - (off) / 3 + 40;
}

/// Whether nothing is built any more at a place where the side lost it so often within the last quarter of an hour.
stock bool:StAp_PlaceLost(times)
{
	return times >= 2;
}

/// Whether a place is no good now: lost there twice, or once and nobody of its own (guards, men on foot near it) holds it yet.
stock bool:StAp_PlaceBad(times, guards)
{
	return times >= 2 || (times == 1 && guards < 2);
}

/**
 * How good a place in or by the base is for a building (the best of a few good ones is taken).
 *   back    steps of the drive net it lies farther from the enemy's base than the command truck, less than 0: nearer
 *   walk    units to the truck (or to what a depot serves)      road   units from its edge to the nearest way out, -1 not known
 *   cover   its own buildings within 1500      lost   lost there lately
 * The production behind, near the truck and off the road; a depot by the road; the mast in front; the anti-air tower among what it covers.
 */
stock StAp_SiteScore(want, back, walk, road, cover, lost)
{
	new b = StAp_Min(back, 8), far = StAp_Min(walk, 6000);
	new s = 500 - (far) / 20 - lost * 120;
	if (b < -8)
	{
		b = -8;
	}
	switch (want)
	{
		case ST_APW_BARRACKS:
		{
			return s + b * 12 + (road >= 0 && road < 900 ? 30 : 0);       // its men walk out, so not too far back
		}
		case ST_APW_ARMORY:
		{
			return s + b * 20;
		}
		case ST_APW_LAB:
		{
			return s + b * 28;                                           // nobody has to get there: the safest place
		}
		case ST_APW_FACTORY:
		{
			return s + b * 16 + (road < 0 ? -200 : (road < 900 ? 90 : 0)); // its vehicles have to reach the road
		}
		case ST_APW_DEPOT:
		{
			return s + b * 6 + (road < 0 ? -200 : (road < 700 ? 140 : 0)); // damaged vehicles come back to it
		}
		case ST_APW_SUPPLY:
		{
			return s + b * 10 + (road < 0 ? -200 : (road < 700 ? 140 : 0)); // trucks load and unload there
		}
		case ST_APW_RADAR:
		{
			return s - b * 18;
		}
		case ST_APW_AATOWER:
		{
			return s + StAp_Min(cover, 8) * 45;
		}
		case ST_APW_HELIPAD:
		{
			return s + b * 14 - StAp_Min(cover, 8) * 15 - (road >= 0 && road < 300 ? 60 : 0);   // behind, with room round it to come in, and not on the road
		}
	}
	return s;
}

/**
 * How good a way in is for a tower: traffic the ways of the enemy that pass it, links how open it is, close towers within 700 (it needs no second one),
 * near towers from 700 to 1700 (each covers the other), assets its refineries, depots and barracks within 1400, lost lately there.
 */
stock StAp_TowerSpot(traffic, links, close, near, assets, lost)
{
	new open = StAp_Min(links, 8);
	return 300 + StAp_Min(traffic, 10) * 18 + (8 - open) * 8 - close * 90 + StAp_Min(near, 2) * 25 + StAp_Min(assets, 4) * 22 - lost * 60;
}

/**
 * Whether the lab may spend what is saved for a building: it has stood idle for a while and the building is not one the side dies without.
 *   idle   seconds without a topic       wanted   the score of the building saved for       left   credits left after topic and reserve
 */
stock bool:StAp_LabFirst(idle, wanted, left)
{
	return left >= 0 && ((idle >= 40 && wanted < 680) || (idle >= 120 && wanted < 940));
}

/// Whether the lab takes a cheaper topic instead of saving for the best one: idle for a minute, and the other is nearly as useful.
stock bool:StAp_LabInstead(idle, best, other)
{
	return idle >= 60 && other >= 100 && other * 10 >= best * 5;
}

/**
 * How many supply trucks a side keeps: one for home, one for each place it has to feed far from home, one more after two losses. A standing number:
 * a lost one is replaced whatever else goes on. most: st_supply_truck_max.
 */
stock StAp_Trucks(far, lost, most)
{
	new n = 1 + StAp_Min(far, 3);
	if (lost >= 2)
	{
		n++;
	}
	return StAp_Min(n, most);
}

/// The danger (0 to 100, st_supply_danger) at a place: the enemies seen by it, and the truck lost on the way there since seconds ago (-1 none).
stock StAp_TruckDanger(foes, since)
{
	new d = foes * 20;
	if (since >= 0 && since < 150)
	{
		d += 40;
	}
	return d > 100 ? 100 : d;
}

/**
 * Whether a gathered attack goes in, once it has the men it needs or its patience is over: nearly half of those sent are together. In the first
 * trial 29 men were sent, 5 were needed, and it went in with 6 against 13. After twice the patience it goes with those it has.
 *   near   the force at the rally point       have   the whole force       waited, patience   seconds
 */
stock bool:StAp_Together(near, have, waited, patience)
{
	return near * 100 >= have * 45 || waited >= patience * 2;
}

/**
 * Whether one of an attack that goes in waits a moment for the others: he is far ahead of them, not at the target yet, and sees nobody.
 *   mine    his steps to the target       pack   the steps within which six of ten of the attack are       foes   enemies near him
 *   waited  seconds he has waited in this attack already
 */
stock bool:StAp_CloseUp(mine, pack, foes, waited, most = 25)
{
	return mine >= 6 && pack - mine >= 4 && foes <= 0 && waited < most;
}

/// How many more enemies than friends are about one of its people, when he needs help: two seen at least. 0: he does not. own counts him too.
stock StAp_NeedsHelp(foes, own)
{
	return (foes >= 2 && foes > own) ? foes - own : 0;
}

/// The same for a person of the side: one enemy is enough when he is alone, and two come more than for an AI's man. own counts him too.
stock StAp_PersonNeeds(foes, own)
{
	return (foes >= 1 && foes + 1 > own - 1) ? StAp_Min(foes - own + 3, 5) : 0;
}

/// Whether one of the reserve waits at home (st_ai_tempo): half of it while the base is in danger, else one of four, the others where the fight is.
stock bool:StAp_ReserveHome(i, danger, bool:tempo)
{
	return (tempo && danger <= 0) ? i % 4 == 1 : i % 2 == 1;
}

/// What a zone is worth on top as a target (st_ai_tempo): where the enemy is met, where a person of ours fights, and most where our vanguard stands
/// already: the enemies seen there would send the attack to empty ground. The first attack that failed (fails) on one where the enemy is weighs little: its
/// men come back near by, and the next wave goes in again.
stock StAp_TempoWorth(bool:theirs, bool:person, bool:vanguard, fails)
{
	return (theirs ? 45 : 0) + (person ? 40 : 0) + (vanguard ? 90 : 0) + (theirs && fails > 0 ? 70 : 0);
}

/// The vanguard (st_ai_tempo): how many of an attack on a neutral zone nobody fights for go ahead to the zone that opens when it falls, the one
/// between the bases. The attack keeps what it needs, six at the least; fewer than four stay with it.
stock StAp_Vanguard(men, need, foes)
{
	if (foes >= 3)
	{
		return 0;
	}
	new over = StAp_Min(men - StAp_Max(need + 1, 6), 14);
	return over < 4 ? 0 : over;
}

/// Whether an attack goes in at once, without gathering (st_ai_tempo): on a neutral zone where at most two enemies were seen (foes: without its neutral
/// defenders), or when four or more of its men stand at the target already, a vanguard as a rule, and no more enemies than they are.
stock bool:StAp_GoesStraight(there, foes, bool:free)
{
	return (free && foes < 3) || (there >= 4 && foes <= there);
}

/// How many bots of a side may sit in its ground vehicles as drivers and gunners (st_ai_tempo): one of five, two at the least. The others fight on
/// foot: a vehicle takes its soldiers as drivers then, or waits.
stock bool:StAp_SeatRoom(bots, seated)
{
	return seated < StAp_Max((bots) / 5, 2);
}

#define ST_VEH_LEAVES  12   // seconds a vehicle at the base waits for its gunner and riders once somebody is at its wheel: then it goes with whoever is in

/// Whether a vehicle at the base goes now, whoever is still on his way to it. stood: seconds since its driver got in. The waits for a gunner and for
/// riders each start again with every man sent, so they need an end of their own.
stock bool:StAp_VehGoes(bool:base, stood)
{
	return base && stood >= ST_VEH_LEAVES;
}

/// Whether one who only rides gets out now (st_ai_tempo): a transport stops before the fight and is no place to fight from. away: the vehicle's way to
/// the target; foes: enemies near the vehicle.
stock bool:StAp_RiderOut(away, foes)
{
	return away <= 2800 || foes > 0;
}

/// Whether an APC stops where it is (st_ai_tempo): it brings men to a fight for a zone and stays out of it, for its gun would do all the killing there.
stock bool:StAp_CarrierStops(away)
{
	return away <= 2800;
}

#define ST_TEMPO_WAIT  10   // and with st_ai_tempo they wait so long at the most, those who close up too: they come back near the fight

/// Whether those who come late to an attack that has gone in follow it now: three together, or the first of them has waited 25 seconds.
stock bool:StAp_LateGo(late, waited, most = 25)
{
	return late >= 3 || (late > 0 && waited >= most);
}

/* ---- the scout (st_ai_scout) --------------------------------------------------------------------------------------------------------------------- */

#define ST_SO_ON      0   // on his way
#define ST_SO_SEEN    1   // he (or somebody else) had the place in sight: he comes back
#define ST_SO_BACK    2   // hit, or two enemies near him: he turns back
#define ST_SO_LATE    3   // he does not get there
#define ST_SO_GONE    4   // dead, or somebody else has him now
#define ST_SCOUT_AGE  120 // seconds nobody has seen a place before the commander sends somebody

/// Whether a side sends a scout: it has people enough, nobody storms its base, and not everybody is on the last attack.
stock bool:StAp_ScoutWanted(units, danger, bool:storming)
{
	return units >= 6 && danger < 50 && !storming;
}

/// How his trip stands. secs: since he set out; unseen: seconds since anybody of his side saw the place; foes: enemies about him his side sees; lost:
/// health he lost on the way, per cent; rolls: he drives.
stock StAp_ScoutStep(secs, unseen, foes, lost, bool:rolls)
{
	if (unseen < 3)
	{
		return ST_SO_SEEN;
	}
	if (lost >= (rolls ? 20 : 25) || foes >= 2)
	{
		return ST_SO_BACK;
	}
	return secs >= (rolls ? 120 : 150) ? ST_SO_LATE : ST_SO_ON;
}

/// Seconds until the next one goes: soon after a look that worked, later when the enemy caught him.
stock StAp_ScoutPause(how)
{
	if (how == ST_SO_SEEN)
	{
		return 30;
	}
	return how == ST_SO_LATE ? 60 : 100;
}

/* ---- judging the match ---------------------------------------------------------------------------------------------------------------------- */

#define ST_AIS_NONE     0
#define ST_AIS_BUILD    1   // it grows: jobs and buildings first, small attacks
#define ST_AIS_EXPAND   2   // ground is to be had: the zones
#define ST_AIS_DEFEND   3   // it is being hit hard: the nearest men back, attacks wait a little
#define ST_AIS_ATTACK   4   // it is the stronger one, or can afford it
#define ST_AIS_RECOVER  5   // it lost much: men, a barracks, squads, waves, then again

/**
 * What it does now, from what it sees. Looked at every few seconds; the last two before the others.
 *   phase   barracks   ST_PH_* and its finished barracks       danger   0 to 100       alive    of its men, per cent
 *   own, foes          its force and the most it saw of the enemy's together in the last minutes (men; a vehicle counts several)
 *   free, ours, theirs zones       lostb   buildings it lost in the last three minutes       credits   its pool
 */
stock StAp_Stance(phase, barracks, danger, alive, own, foes, free, ours, theirs, lostb, credits)
{
	if (barracks < 1 || lostb >= 2 || (alive < 35 && credits < ST_AIDLE * 3))
	{
		return ST_AIS_RECOVER;
	}
	if (danger >= 56)
	{
		return ST_AIS_DEFEND;
	}
	if (phase == ST_PH_FINISH)
	{
		return ST_AIS_ATTACK;
	}
	if (free > 0 && phase <= ST_PH_ARMY)
	{
		return ST_AIS_EXPAND;
	}
	if (phase == ST_PH_ARMY && (own * 10 >= foes * 11 || credits >= ST_AIDLE * 2))
	{
		return ST_AIS_ATTACK;
	}
	if (ours <= theirs && phase >= ST_PH_ECONOMY && own * 10 >= foes * 9)
	{
		return ST_AIS_EXPAND;
	}
	return ST_AIS_BUILD;
}

/// Its attack share (StAp_AttackShare) by what it does now.
stock StAp_StanceShare(share, stance)
{
	if (stance == ST_AIS_ATTACK)
	{
		return StAp_Min(share + 15, 85);
	}
	if (stance == ST_AIS_EXPAND)
	{
		return StAp_Max(share, 60);
	}
	if (stance == ST_AIS_DEFEND || stance == ST_AIS_RECOVER)
	{
		return StAp_Min(share, 40);
	}
	return share;
}

/// Whether no attack begins now: only so long (hold: seconds since the wait began), for a side that waits never wins.
stock bool:StAp_Waits(stance, hold)
{
	return (stance == ST_AIS_RECOVER && hold < 120) || (stance == ST_AIS_DEFEND && hold < 75);
}

/// What an attack's chances take off its target's score: own the force it could send, foes what stands there. Nothing when it is half as strong again.
stock StAp_OddsCost(own, foes)
{
	if (foes <= 0)
	{
		return 0;
	}
	new odds = (own * 100) / foes;
	if (odds >= 150)
	{
		return 0;
	}
	return StAp_Min((150 - odds) * 3, 360);
}

/// The force an attack wants on top of StAi_NeedForce: one that failed goes with a quarter more than then; the enemy's base without a vehicle, though there
/// is a factory, takes six men more. available: never more than nine tenths of it.
stock StAp_NeedMore(need, fails, before, bool:base, bool:vehicles, factories, available)
{
	new n = need;
	if (fails > 0)
	{
		n = StAp_Max(n, (before * 5) / 4);
	}
	if (base && !vehicles && factories > 0)
	{
		n += 6;
	}
	new most = available * 9;
	return StAp_Max(StAp_Min(n, (most) / 10), 3);
}

/// Whether a target that beat it is left alone for now: it has no quarter more than what failed, or it failed there three times lately.
stock bool:StAp_NotAgain(fails, before, available)
{
	return fails >= 3 || (fails > 0 && available * 4 < before * 5);
}

/**
 * Whether a running attack is called off.
 *   came   men that got to the target so far     there   of them there now     foes   enemies it sees there
 *   quiet  seconds since anything was won there (damage to a building, a building less, the zone turning)      secs   it runs
 *   behind its men on their way there (st_ai_tempo): those who come back near the fight carry it on
 */
stock bool:StAp_CallOff(came, there, foes, quiet, secs, behind = 0)
{
	if (secs < 40)
	{
		return false;
	}
	if (came >= 5 && there * 4 < came && foes > there + behind && quiet >= 20)
	{
		return true;              // three of four are gone and more of them stand there than of us
	}
	if (quiet >= 60 && there > 0 && foes >= there * 2)
	{
		return true;
	}
	return quiet >= 100;          // nothing moves there
}

/* ---- the final push (3.8): everything that can move, wave after wave, until the last building and the truck are gone --------------------------- */

/**
 * Whether it begins now. Both sides may, at the same time.
 *   minutes   of play      barracks   its finished ones      danger   0 to 100
 *   own, foes          its force and the most it saw of the enemy's together lately (men; a vehicle counts several)
 *   ours, theirs       zones       left   the enemy's buildings that stand, his truck one of them (the HUD tells both sides)
 * Ahead it begins early; the longer the match, the less it asks for: a side that waits for ever ends nothing.
 */
stock bool:StAp_Pushes(minutes, barracks, danger, own, foes, ours, theirs, left)
{
	if (barracks < 1 || danger >= 70 || minutes < 12 || own < 6)
	{
		return false;
	}
	if (left <= 4 && own * 10 >= foes * 7)
	{
		return true;               // hardly anything of his stands
	}
	if (minutes >= 15 && ours >= theirs + 2 && own >= foes)
	{
		return true;
	}
	if (minutes >= 25 && ours >= theirs && own * 10 >= foes * 9)
	{
		return true;
	}
	return minutes >= 40 && own * 10 >= foes * 7;
}

/// Whether it stops for a while: no barracks to come back from, its base about to fall, or so many waves in a row that brought nothing down (dry).
stock bool:StAp_PushEnds(barracks, danger, own, foes, dry)
{
	return barracks < 1 || dry >= 4 || (danger >= 80 && own < foes);
}

/// Whether the next wave goes: most of the side is back on its feet (alive: per cent of the men), or it waited long enough.
stock bool:StAp_PushReady(alive, secs)
{
	return alive >= 60 || secs >= 45 || secs < 0;
}

/// The force a wave wants: what the target asks for, but never more than seven tenths of what there is, so that it goes.
stock StAp_PushNeed(need, available)
{
	new most = available * 7;
	return StAp_Max(StAp_Min(need, (most) / 10), 3);
}

/**
 * Whether a wave goes on though StAi_OpNext or StAp_CallOff would end it.
 *   quiet   seconds since anything was won there      there   men of it at the target      foes   enemies it sees there      came   got there so far
 */
stock bool:StAp_PushStays(quiet, there, foes, came)
{
	if (quiet < 45)
	{
		return there > 0 || came < 3;      // it does damage, or it is only arriving
	}
	return quiet < 150 && there >= 3 && foes < there * 2;
}

/// Whether credits buy a respawn wave in the push: every one that lets a third of the living come back at once, when the pool can pay (spare).
stock bool:StAp_PushWave(waiting, living, spare)
{
	return spare >= 0 && waiting >= 3 && waiting * 3 >= living;
}

/// What a building is worth as the push's target on top of the rest: what brings his men back first; near what just fell before far away (dist, chained).
stock StAp_PushWorth(bool:barracks, bool:chained, dist)
{
	new s = barracks ? 80 : 0;
	if (chained)
	{
		s += StAp_Max(160 - (dist) / 50, 0);
	}
	return s;
}

/* ---- where its dead bots come back (3.8, st_ai_spawns) ------------------------------------------------------------------------------------- */

#define ST_ASP_FRONT    0     // the open spawn point nearest the front, st_loadout's for everybody
#define ST_ASP_HELP     1     // the one nearest a place of its own that is under attack
#define ST_ASP_ATTACK   2     // nearest the target of the attack under way
#define ST_ASP_BUILD    3     // an Engineer: nearest a frame that waits for builders

/// How good a spawn point is for a place, -1 not at all. dist: to the place; foes: enemies seen at the spawn point; left: its supplies, -1 no limit.
stock StAp_SpawnWorth(dist, foes, left)
{
	if (foes >= 3 || left == 0)
	{
		return -1;      // they would be shot as they appear
	}
	new s = 40000 - StAp_Min(dist, 36000) - foes * 1500;
	return left > 0 && left < 3 ? (s) / 2 : s;
}

/// What a dead bot comes back for. n: a number of his own, to share them out; foes: enemies at the place under attack; attacking: its attack is under
/// way; frames: a frame waits.
stock StAp_SpawnFor(n, bool:engineer, foes, bool:attacking, bool:frames)
{
	if (engineer && frames && foes < 3)
	{
		return ST_ASP_BUILD;
	}
	if (foes >= 2 && (n % 3 || foes >= 6))
	{
		return ST_ASP_HELP;
	}
	return attacking ? ST_ASP_ATTACK : ST_ASP_FRONT;
}

#define ST_AZ_GAIN   1500     // a zone must be so much nearer than the spawn point

/// Whether a dead bot comes back at a held zone and not at his spawn point (st_zone_spawns). n: a number of his own; zone, point: how far each is from
/// where he is needed, -1 none; idle: vehicles at the base that wait for a crew: one of four comes back there for them.
stock bool:StAp_ZoneBack(n, zone, point, idle)
{
	if (zone < 0 || (idle > 0 && n % 4 == 0))
	{
		return false;
	}
	return point < 0 || zone + ST_AZ_GAIN <= point;
}

/// A respawn wave to save a place: more enemies there than its own people, enough who wait, credits for it and a spawn point near enough to matter.
stock bool:StAp_RescueWave(waiting, own, foes, spare, dist)
{
	return spare >= 0 && waiting >= 3 && foes >= 3 && foes > own && dist >= 0 && dist <= 5000;
}

/* ---- the artillery's fire plan (3.8, st_ai_shells) ---------------------------------------------------------------------------------------- */

#define ST_SH_BUILDING  1
#define ST_SH_TOWER     2     // an MG Tower, an Anti-Air Tower: what holds an attack up
#define ST_SH_BARRACKS  3     // a barracks, a refinery
#define ST_SH_GROUP     4     // men together, or a vehicle

/// What a place is worth to the side's artillery, -1 nothing. ours: anybody or anything of its own there; ahead: by the target of the attack that
/// gathers or goes in; foes: the enemies seen there (a vehicle counts several); laid: it is being shelled already.
stock StAp_ShellWorth(kind, bool:reached, bool:ours, bool:ahead, foes, bool:laid)
{
	if (!reached || ours || (kind == ST_SH_GROUP && foes < 3))
	{
		return -1;
	}
	new s = 200;
	if (kind == ST_SH_TOWER)
	{
		s = 320;
	}
	if (kind == ST_SH_BARRACKS)
	{
		s = 260;
	}
	if (kind == ST_SH_GROUP)
	{
		s = 150;
	}
	return s + StAp_Min(foes, 8) * 30 + (ahead ? 150 : 0) + (laid ? 60 : 0);
}

/// Whether an artillery piece stays where it stands: the target is in its range with some to spare, and no enemy is on it.
stock bool:StAp_ArtyStays(dist, least, most, foes)
{
	return foes < 2 && dist >= least + 300 && dist <= most - 500;
}

/* ---- walls where the attacks came from (3.8, st_ai_walls) ----------------------------------------------------------------------------- */

/// How many pieces a place that was attacked so often gets.
stock StAp_WallsWanted(attacks)
{
	return attacks < 1 ? 0 : StAp_Min(2 + attacks * 2, 8);
}

/// Whether it puts a piece there now: not while they are there, not for a place long quiet, and only with credits to spare.
///   since   seconds since they were last seen there       standing   its barricades on the whole map
stock bool:StAp_WallNow(attacks, put, since, foes, standing, credits)
{
	return put < StAp_WallsWanted(attacks) && since >= 15 && since < 900 && foes <= 0 && standing < 30 && credits >= 700;
}

/// Which piece is the i-th of a place (0 on): against armour tank traps and barriers first, against men sandbags first; the scrap wall needs its
/// research (walls). As st_field.inc's ST_KIND_*: 6 sandbags, 7 barrier, 8 tank trap, 9 scrap wall.
stock StAp_WallKind(i, bool:armour, bool:walls)
{
	new k = (i) % 4;
	if (armour)
	{
		return k == 0 || k == 2 ? 8 : (k == 1 ? 7 : (walls ? 9 : 6));
	}
	return k == 0 || k == 2 ? 6 : (k == 1 && walls ? 9 : 7);
}

/// How far beside the middle the i-th piece stands: 0, then left and right by turns, so that a man passes between them.
stock StAp_WallSide(i, gap)
{
	new n = (i + 1) / 2;
	return i % 2 ? n * gap : -n * gap;
}

/* ---- the mutants on the way (3.8, st_ai_march) -------------------------------------------------------------------------------------- */

#define ST_NEST_KNOWN   6     // this much seen of them at a place: a nest, the ways go round it
#define ST_NEST_SECS    480   // forgotten after so long without one seen
#define ST_NEST_DETOUR  12    // and round it means so many of the net's steps more at the most; where that is not enough the way goes through

/// Whether a man on the long way to the rally point waits a moment for those behind him: alone the mutants get him.
///   steps    his way to the rally point       mates   men of the attack near him       behind   those a little behind him       waited   seconds so far
stock bool:StAp_MarchWaits(steps, mates, behind, foes, waited)
{
	return steps >= 8 && mates < 3 && behind >= 1 && mates + behind >= 2 && foes <= 0 && waited < 25;
}

/// Whether he turns on a mutant his side sees near him or near one of those he walks with, instead of walking on.
stock bool:StAp_MarchFights(dist, steps, foes, spent)
{
	return dist < 1100 && steps >= 5 && foes <= 0 && spent < 40;
}

/// Whether a place where mutants were seen is a nest to go round now.
stock bool:StAp_NestKnown(seen, since)
{
	return seen >= ST_NEST_KNOWN && since >= 0 && since < ST_NEST_SECS;
}

/* ---- the second front (3.8): credits that lie about go to war in two places -------------------------------------------------------------------- */

/// How many men of an attack open a second front (0: nobody). The base stands, credits lie about, nobody storms it, and the attack keeps what it needs.
stock StAp_SecondFront(men, need, phase, credits, vehicles, danger)
{
	if (phase < ST_PH_ARMY || credits < ST_AIDLE || danger >= 40 || vehicles < 3 || men < need + 4 || men < 10)
	{
		return 0;
	}
	return StAp_Min((men - need) / 2 + 2, 12);
}

/// And how many of its vehicles go with them: never more than a third.
stock StAp_SecondCars(vehicles)
{
	return StAp_Min((vehicles) / 3, 3);
}

/// What an enemy building away from his base is worth to the second front (0: not its business): the income first, then where his men come back.
stock StAp_RaidWorth(kind, foes, steps)
{
	if (foes > 6)
	{
		return 0;
	}
	new s = 0;
	if (kind == 2)
	{
		s = 200;                   // a refinery
	}
	if (kind == 1)
	{
		s = 170;                   // a barracks
	}
	if (s < 1)
	{
		return 0;
	}
	return StAp_Max(s - foes * 15 - StAp_Min(steps, 60) * 2, 1);
}

/* ---- vehicles that stand with their crew inside (3.8) ----------------------------------------------------------------------------------------- */

/**
 * What becomes of a vehicle its driver was told to drive somewhere: 0 it drives on, 1 to a place beside its way first, then on, 2 the crew goes on foot.
 *   gaveup   its pilot stands (stuck, no way)      idle   seconds since it last got nearer      level   how often it was sent aside since then
 */
stock StAp_VehJam(bool:gaveup, idle, level)
{
	if (!gaveup && idle < 45)
	{
		return 0;
	}
	return level >= 2 ? 2 : 1;
}

/// Whether a factory's pad has the room a vehicle needs to drive off it: how far it is open ahead and to its better side, from the pad's middle.
stock bool:StAp_PadRoom(ahead, side)
{
	return ahead >= 330 && side >= 450;
}

/**
 * The last resort for a vehicle that holds its crew at the base: 0 nothing, 1 it is set down on a free place of the base, 2 its crew gets out for good.
 *   stood     seconds it has not got away from one place there, somebody at its wheel      sent    whether it is told to go somewhere
 *   personal  a person is in it, near it or gave its driver an order: never touched        foes    enemies its gun could reach
 *   mending   it waits for its repairs                                                     moves   how often it was set down elsewhere already
 */
stock StAp_BaseHold(stood, bool:sent, bool:personal, foes, bool:mending, moves)
{
	if (personal || foes > 0 || stood < 60 || (mending && stood < 240))
	{
		return 0;
	}
	if (!sent)
	{
		return stood >= 180 ? 2 : 0;    // it may wait there for the next attack, not for minutes
	}
	return moves < 2 ? 1 : 2;
}

/// Whether a damaged vehicle goes back: only where a finished depot mends it, and not for ever (secs: since it turned back; again: since it last gave that up, -1 never).
stock bool:StAp_VehMends(bool:wants, depots, secs, again)
{
	return wants && depots > 0 && secs < 220 && (again < 0 || again >= 120);
}

/// Whether a crewed vehicle without a job makes room: it stands at a factory or a depot (beside), or among the buildings of its base, for some seconds.
stock bool:StAp_VehParks(bool:beside, bool:home, still)
{
	return still >= (beside ? 6 : 20) && (beside || home);
}

/// How many Anti-Tank Guns it wants. met: how often an enemy ground vehicle was seen in the last minutes, by places (one that drives past is seen in
/// four or five); armour: tanks and carriers seen lately; most: as many as it may have. One buggy that drove by once is no reason.
stock StAp_AtGuns(met, armour, most)
{
	new n = 0;
	if (met >= 8 || armour > 0)
	{
		n = 1 + (met) / 16 + (armour) / 3;
	}
	return n > most ? most : n;
}

/// How much it wants the next one: after the first refineries and the economy's start, before the factory when tanks come while it has none.
stock StAp_AtGunWant(have, want, phase, armour, danger, refineries)
{
	if (have >= want || refineries < 1)
	{
		return 0;
	}
	if (have < 1)
	{
		return armour > 0 && phase >= ST_PH_ECONOMY ? 735 : 540 + danger;
	}
	return 400 + danger * 2;
}

/// The worth of a spot by a way in for an Anti-Tank Gun. traffic: the side's things whose way in passes there; cars: how often enemy vehicles were seen
/// before it and in its reach; guns: other Anti-Tank Guns near; towers: MG Towers near, which keep men off it; assets: buildings near; lost: lost there.
stock StAp_AtGunSpot(traffic, cars, guns, towers, assets, lost)
{
	return 300 + StAp_Min(traffic, 10) * 12 + StAp_Min(cars, 8) * 30 - guns * 150 + StAp_Min(towers, 1) * 45 + StAp_Min(assets, 4) * 15 - lost * 60;
}

/// How many Anti-Air Towers it wants: one once an enemy aircraft was seen, more for more of them.
stock StAp_AaTowers(flyers)
{
	return flyers > 0 ? StAp_Min(1 + (flyers) / 2, 3) : 0;
}

/* ---- the aircraft its own AI flies (8.11.8) --------------------------------------------------------------------------------------------------- */

/**
 * How much Rotor Flight (armament false) or Gunship Armament (true) is worth, when the side's AI can fly.
 *   phase   ST_PH_*      factories   finished      vehicles   ground vehicles it has      flown   helicopters it has or had
 *   towers  enemy Anti-Air Towers it knows      danger   0 to 100
 * After the economy and the first vehicle, before a second row of the ordinary topics; less for every tower that waits for it.
 */
stock StAp_FlightResearch(bool:armament, phase, factories, vehicles, flown, towers, danger)
{
	if (phase < ST_PH_ECONOMY || factories < 1 || danger >= 60)
	{
		return 20;
	}
	if (armament)
	{
		return flown < 1 ? 25 : StAp_Max(530 - towers * 70, 25);
	}
	return vehicles < 1 ? 30 : StAp_Max(545 - towers * 60, 30);
}

/// How much Smoke and Flares is worth when its crews use the smoke (st_ai_smoke): once tanks roll out, more for every vehicle it lost lately.
stock StAp_SmokeResearch(phase, factories, vehicles, losses)
{
	if (phase < ST_PH_ARMY || factories < 1 || vehicles < 1)
	{
		return 50;
	}
	return 170 + StAp_Min(losses, 6) * 40;
}

/// How much Mines is worth when its Engineer bots lay them (st_ai_mines): against vehicles it has met alone.
#define ST_WALKER_FORCE 3          // what a walker counts for in an attack's force, a man 1

/// How much the Walker Program is worth: once there is a factory, the base's phase is over and two vehicles stand; before that hardly anything.
stock StAp_WalkerResearch(phase, factories, vehicles, credits)
{
	if (phase < ST_PH_ARMY || factories < 1 || vehicles < 2)
	{
		return 25;
	}
	return 330 + StAp_Min((credits) / 1000, 10) * 12;
}

/// How much a walker is worth among the vehicles it could order: after the first two others, one, a second only with much in the pool.
stock StAp_WalkerScore(have, others, men, lost, bool:attack, credits)
{
	if (have >= (credits > 9000 ? 2 : 1) || others < 2 || men < 6)
	{
		return 0;
	}
	if (lost > 2 && credits < 4000)
	{
		return 0;                  // it only loses them
	}
	return StAp_Max(225 + (attack ? 20 : 0) - lost * 20, 0);
}

/**
 * Whether a walker goes back to a pad, or stays there: hurt under 40 per cent (only a depot mends) or its arms nearly empty; until 90 and 80.
 *   ammo   what is left of its rounds and rockets, per cent     secs   how long it is on that already     again   how long ago the last time ended, -1 never
 */
stock bool:StAp_WalkerBack(bool:back, pct, ammo, depots, pads, secs, again)
{
	if (pads < 1)
	{
		return false;
	}
	if (back)
	{
		return secs < 240 && (ammo < 80 || (depots > 0 && pct < 90));
	}
	if (again >= 0 && again < 120)
	{
		return false;
	}
	return ammo < 30 || (depots > 0 && pct < 40);
}

stock StAp_MinesResearch(phase, armour)
{
	if (phase < ST_PH_ECONOMY || armour < 1)
	{
		return 45;
	}
	return 210 + StAp_Min(armour, 5) * 40;
}

/// How much the Helipad is wanted: Rotor Flight is done (offered), the side has a ground vehicle, and nobody storms its base.
stock StAp_Helipad(have, bool:offered, vehicles, danger, towers)
{
	if (have > 0 || !offered || vehicles < 1 || danger >= 60)
	{
		return 0;
	}
	return StAp_Max(650 - towers * 50, 200);
}

/**
 * How much a helicopter (gunship false: the transport) is worth now, on StAi_VehicleScore's scale; 0 not at all.
 *   have     of its kind, standing or ordered       ground   ground vehicles it has       men   free for it
 *   lost     aircraft lost lately       since   seconds since the last one was lost (-1 none was)
 *   armour   enemy armour seen       towers   enemy Anti-Air Towers known       attack   an attack is planned       credits   its pool
 * One transport, one gunship (a second one when it is rich). A lost one is not bought again at once: longer each time, and never while
 * three towers wait for the next.
 */
stock StAp_Flyer(bool:gunship, have, ground, men, lost, since, armour, towers, bool:attack, credits)
{
	new most = (gunship && credits > 7000) ? 2 : 1;
	if (have >= most || ground < 1 || towers >= 3 || men < (gunship ? 4 : 6))
	{
		return 0;
	}
	if (lost > 0 && since >= 0 && since < StAp_Min(60 + lost * 60, 360))
	{
		return 0;
	}
	if (lost > 3 && credits < 5000)
	{
		return 0;                  // it only feeds the enemy's gunners
	}
	new s = gunship ? 215 + StAp_Min(armour, 5) * 20 : 190;
	return StAp_Max(s + (attack ? 25 : 0) - towers * 45 - lost * 15, 0);
}

// What an aircraft the AI commander flies is about (8.11.8)
#define ST_AIR_READY   0      // on the ground at its base: its crew gets in
#define ST_AIR_DROP    1      // the transport takes its group to a place short of the attack and puts it out there
#define ST_AIR_FIGHT   2      // the gunship circles what it attacks
#define ST_AIR_BACK    3      // back to the Helipad

/// How many men an aircraft wants behind its pilot: its guns, and the transport a group of three while an attack is on (riders).
stock StAp_AirCrew(bool:gunship, bool:riders)
{
	if (gunship)
	{
		return 3;
	}
	return riders ? 5 : 2;
}

/**
 * Whether it leaves the ground: it has somewhere to go, no Anti-Air Tower it knows stands by the way, its hull is whole enough, and its men are in.
 * men: those behind the pilot; secs: how long he has waited for them. The transport takes no empty cabin: two at the guns and one who rides, or anybody after
 * 45 seconds; the gunship leaves with an empty gun after 30.
 */
stock bool:StAp_AirGoes(bool:gunship, bool:target, bool:clear, hull, men, secs)
{
	if (!target || !clear || hull < 60)
	{
		return false;
	}
	if (gunship)
	{
		return men >= 3 || secs >= 30;
	}
	return men >= 5 || (men >= 3 && secs >= 20) || (men >= 1 && secs >= 45);
}

/// Whether it is not sent off yet because a person of the side stands beside it, as if to climb in; near: for how many seconds (below 0: nobody).
/// One who only stands there does not keep it.
stock bool:StAp_AirHolds(near)
{
	return near >= 0 && near < 6;
}

/// Whether it still stands where it landed, so that a person aboard can get out: down: the seconds since it landed.
stock bool:StAp_AirLetsOut(people, down)
{
	return people > 0 && down < 10;
}

/// Whether an aircraft that only waits makes room on the Helipad: the next one is built there, and a hurt one is mended there.
stock bool:StAp_AirParks(bool:onpad, hull, secs)
{
	return onpad && hull >= 95 && secs >= 25;
}

/* ---- the credits ---------------------------------------------------------------------------------------------------------------------------- */

/// The vehicles it may have: more as the credits pile up, never past the server's cap (most); base what its difficulty allows.
stock StAp_Vehicles(base, most, credits)
{
	return StAp_Min(base + StAp_Max((credits) / 1500 - 1, 0), most);
}

/// Whether it pays for a forced respawn wave out of idle credits: somebody waits, and the rest of the ladder has its share.
stock bool:StAp_IdleWave(waiting, spare, bool:attacking)
{
	if (waiting < 2)
	{
		return false;
	}
	return spare >= ST_AIDLE + 3000 || (attacking && waiting > 2 && spare >= ST_AIDLE);
}

stock StAp_Min(a, b)
{
	return a < b ? a : b;
}

stock StAp_Max(a, b)
{
	return a > b ? a : b;
}

/* ---- three and four sides: which enemy it makes war on (3.8, st_ai_foes) --------------------------------------------------------------------- */

#define ST_AF_HOLD     240    // seconds it keeps an enemy before it turns to a better one
#define ST_AF_GAIN     30     // points a new one must be better by
#define ST_AF_NEAR     8      // steps from its own ground: another enemy's building so near is a target too

/// How good an enemy is to make war on. way, least: the net's steps to his base and to the nearest enemy's; zones: those he holds, most: those the
/// strongest enemy holds; found: whether buildings of his are known; truck: whether his command truck stands; turn: how many sides after its own in
/// the order 1, 2, 3, 4, 1 he comes, less one, so that sides equally far from each other do not all go for the same one.
stock StAp_FoeScore(way, least, zones, most, bool:found, bool:truck, turn)
{
	new l = StAp_Max(least, 1), gap = StAp_Max(way - least, 0);
	new far = (gap * 100) / l;
	new s = 300 - StAp_Min(far, 200) - turn * 12;
	s += StAp_Min(StAp_Max(most - zones, 0), 5) * 8;
	if (found)
	{
		s += 10;
	}
	if (!truck)
	{
		s += 25;
	}
	return s;
}

/// Whether it turns to a better enemy: never while an attack is planned or runs, only after a while with the old one, and only for a clear gain.
/// lives: whether the old one still fights; held: seconds he has been the enemy.
stock bool:StAp_FoeTurns(old, best, oldscore, bestscore, bool:lives, bool:busy, held)
{
	if (!best || best == old || busy)
	{
		return false;
	}
	if (!old || !lives)
	{
		return true;
	}
	return held >= ST_AF_HOLD && bestscore >= oldscore + ST_AF_GAIN;
}

/// The refineries its plan counts with. The factory waits for the second one; with three or four sides a side may never win the ground for it: with
/// credits lying idle, no free node and some minutes gone it builds on as if it stood.
stock StAp_PlanRefineries(refineries, nodes, credits, minutes)
{
	return (refineries == 1 && nodes < 1 && credits >= 2500 && minutes >= 3) ? 2 : refineries;
}

/// What a zone is worth by whose it is: the enemy's it makes war on, another enemy's, one of a side that is out (as a free one).
stock StAp_ZoneOf(bool:foe, bool:lives)
{
	if (!lives)
	{
		return 30;
	}
	return foe ? 70 : 45;
}

/* ---- packs (st_ai_pack): the men of an attack walk in fives, and it keeps men enough ----------------------------------------------------------------- */

#define ST_PACK_MEN     5     // men a pack
#define ST_PACK_REACH   8     // steps along the way: who is farther behind than that is not waited for, and does not come into the same pack
#define ST_PACK_FORCE   8     // the force an attack wants at least, when the side has it

/// Whether the next man (sorted by the way he has to go) still comes into a pack: inPack men in it already, gap steps between its first man and him.
stock bool:StAp_PackTakes(inPack, gap)
{
	return inPack < ST_PACK_MEN && gap <= ST_PACK_REACH;
}

/// Whether a man on the way to the rally point waits for the hindmost of his pack. Only who is well ahead of him waits, so the last man never does and
/// the pack closes up: when everybody waited for whoever came behind, 17 of 25 stood still along the way.
///   steps   his way to the rally point       gap   steps the hindmost of the pack is behind him       waited   seconds so far
stock bool:StAp_PackWaits(steps, gap, foes, waited)
{
	return steps >= 4 && gap >= 3 && foes <= 0 && waited < 12;
}

/// Whether a man is on the leg of his way he would be given now: he walks (an attack move) to a place near its end. Whoever stands or defends near it is
/// not, however near it is.
stock bool:StAp_LegGoes(bool:walks, dist)
{
	return walks && dist <= 250;
}

/// The force an attack goes with: ST_PACK_FORCE, or six of ten where the side has no more to send.
stock StAp_PackNeed(need, force)
{
	return StAp_Max(need, StAp_Min(ST_PACK_FORCE, (force * 6) / 10));
}

/// Whether a gathered attack goes in though most of the others are still on their way: it has the whole force it wants, and its patience is over. A side
/// that waited for nearly half of everybody stood at its rally point for three minutes.
stock bool:StAp_PackGoes(near, need, waited, patience)
{
	return near >= need && waited >= patience;
}

/// How many men a second group may have: the attack keeps ST_PACK_FORCE men and what it needs, and fewer than four go nowhere.
stock StAp_PackSecond(size, men, need)
{
	new left = StAp_Min(size, men - StAp_Max(need, ST_PACK_FORCE));
	return left < 4 ? 0 : left;
}

/// How many build at the same time: a fifth of the side's people. A third of them left three men for an attack.
stock StAp_PackBuilders(want, units)
{
	return StAp_Min(want, StAp_Max((units) / 5, 2));
}

/// Whether the crew gives up a vehicle that will not last: hardly any health (pct), an enemy in reach of it, and nothing that mends it near enough
/// (mends: it is on its way to a pad; far: the way there). They fight on foot instead of burning with it.
stock bool:StAp_PackBails(pct, foes, bool:mends, far)
{
	return pct <= 15 && foes > 0 && (!mends || far > 5000);
}

/* ---- the tickets rules (13.0, st_win_mode 1): zones stop the bleeding, the truck and the barracks are the base -------------------------------- */

/// What a zone is worth more for the tickets' sake: behind, every zone slows its own bleeding; level, one more makes the enemy bleed; one taken from
/// him (his) counts twice. Ahead: nothing more, what it has is enough.
stock StAp_ScoreZone(ours, theirs, bool:his)
{
	if (ours > theirs)
	{
		return 0;
	}
	return 50 + StAp_Min(theirs - ours, 4) * 25 + (his ? 40 : 0);
}

/// What a target in his base is worth more: his truck and his barracks are what he lives by, the last of them above everything; the rest wins nothing.
///   truck, barracks   what the target is       stands   his truck stands       left   his finished barracks
stock StAp_ScoreBase(bool:truck, bool:barracks, bool:stands, left)
{
	if (!truck && !barracks)
	{
		return -60;
	}
	if ((truck && left < 1) || (barracks && !stands && left <= 1))
	{
		return 400;                // it falls and the match is won
	}
	if (barracks && !stands)
	{
		return 200;
	}
	return truck ? 60 : 40;
}

/// How much more enemies count (StAp threat, men) at a thing of its own that is all that keeps its base alive.
stock StAp_ScoreGuard(foes, bool:last)
{
	return (foes > 0 && last) ? 5 : 0;
}

/// Its stance under these rules: with fewer zones than he has it goes for zones, whatever else it would do, unless it defends or recovers, or one more
/// blow at his base wins the match (near).
stock StAp_ScoreStance(stance, ours, theirs, bool:near)
{
	if (stance == ST_AIS_BUILD || stance == ST_AIS_ATTACK || stance == ST_AIS_EXPAND)
	{
		if (near)
		{
			return ST_AIS_ATTACK;
		}
		return ours < theirs ? ST_AIS_EXPAND : stance;
	}
	return stance;
}

/**
 * Whether everybody goes for his base now, besides StAp_Pushes: his truck or his last barracks is gone, so that the rest is near; or the tickets are being
 * lost for good and the base is the only way left to win.
 *   minutes  of play      barracks   its finished ones      danger   0 to 100      own, foes   the forces (StAp_Pushes)
 *   near     one of the two is gone       mine, his   match tickets       start   what both began with       left   seconds, -1 no limit
 */
stock bool:StAp_ScorePushes(minutes, barracks, danger, own, foes, bool:near, mine, his, start, left)
{
	if (barracks < 1 || danger >= 70 || own < 6)
	{
		return false;
	}
	if (near)
	{
		return own * 10 >= foes * 7;
	}
	if (minutes < 10 || mine >= his)
	{
		return false;
	}
	if (his - mine > (start) / 4 && mine * 3 < start)
	{
		return true;               // a quarter behind with a third left
	}
	return left >= 0 && left < 360 && his - mine > (start) / 10;
}

/// What the key zone is worth on top (it counts double for the bleeding): it alone can turn the bleeding round, whoever has more zones.
stock StAp_KeyZone(bool:his)
{
	return his ? 160 : 120;
}

/// The men at the gathering point without whom a retake (st_ai_retake) does not leave at all: fewer would walk into the zone one by one.
#define ST_RETAKE_MEN 5

/// How many steps short of the key zone a retake gathers: a little before the side's own nearest place, `best` steps from it, never nearer than any attack.
stock StAp_RetakeKeep(best)
{
	return (best - 3 > 8) ? best - 3 : 8;
}

/**
 * Whether the side goes for his base with everybody now, long before the final push: a base is two to four minutes' walk away, so an attack on it that
 * begins only when the match is nearly over comes too late.
 *   army       it has an army (its phase)        since    seconds since the last such attack ended, -1 none yet      barracks  its finished ones
 *   danger     0 to 100                          own, foes   the forces (StAp_Pushes)                                ours, theirs   zones, the key one counted
 *   mine, his  match tickets                     start    what both began with                                       left     seconds, -1 no limit
 * Ahead (more zones, or as many and no fewer tickets), or when he has a third of his tickets left; never with too little time to get there.
 */
stock bool:StAp_Assaults(bool:army, since, barracks, danger, own, foes, ours, theirs, mine, his, start, left)
{
	if (!army || barracks < 1 || danger >= 50 || own < 10 || own * 10 < foes * 7)
	{
		return false;
	}
	if ((since >= 0 && since < 240) || (left >= 0 && left < 240))
	{
		return false;
	}
	if (his * 3 <= start || ours > theirs)
	{
		return true;
	}
	return ours == theirs && mine >= his;
}

/// What a target of such an attack is worth on top: only his truck and his barracks (his base), the nearer to its middle the better; everything else
/// of his wins nothing. dist: from the middle of his base.
stock StAp_AssaultWorth(bool:truck, bool:barracks, dist)
{
	if (!truck && !barracks)
	{
		return -700;
	}
	return (truck ? 120 : 60) - StAp_Min((dist) / 100, 200);
}

/// Whether an assault that has been going in for `waited` seconds goes on although nobody (or hardly anybody) came yet: it walks for minutes, and
/// what stops any other attack after four of them is not meant for it. Not when two of three are gone.
stock bool:StAp_AssaultWalks(came, have, start, waited)
{
	return came < 3 && have >= 3 && have * 100 >= start * 35 && waited < 420;
}
