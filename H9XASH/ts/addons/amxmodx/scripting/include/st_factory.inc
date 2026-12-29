/*
 * st_factory.inc -- STRATEGY's vehicles as arithmetic: the designs (chassis, engine, plates, weapons: STRATEGY.txt 8.9), what they
 * weigh, cost, run at and heat up to, the factory's queue and caps (8.1, 8.2), the players' requests and the reservation, refits
 * (8.9.9), the command truck's deploy (8.8) and the seat an AI unit takes (14.3's board).
 *
 * Nothing here touches the game: every answer comes from the numbers handed in, so the rules are tested without a server.
 * tools\strategy\st_factory.test.mjs reads THIS FILE, turns it into JavaScript and runs it (node --test); it keeps to st_field.inc's
 * subset: stock functions, integers and bools, plain arrays as parameters, one declaration a line, no strings, no ternaries, no tags
 * but bool:, a division only as "(a) / b" of numbers that are never negative (rounded down as Pawn does).
 *
 * UNITS. Weight in HALF-TONS (a plate's 0.5 t is 1), heat in TENTHS a second, speed in units a second, a share in percent, an engine's
 * power in percent (Standard 100). The research items are st_kits.inc's ST_RES_* numbers, a side's finished ones a mask (bit item).
 *
 * A DESIGN is ST_DES_CELLS integers: chassis, engine, plates front, side, rear, weapons in slots 1 to 3 (ST_WP_*, 0 an empty slot), the
 * defence part (ST_DEF_*, 0 none), the armour type (ST_ARM_*, 0 plain plates) and the look (0 the stock model; st_vmod's list): the look is no rule's business.
 * The sheet's numbers are first guesses (8.9: all numbers are first guesses); a change here is a change of the rules sheet.
 *
 * GPLv3, as the rest of the plugins (LICENSE.md).
 */
#if defined _st_factory_included
	#endinput
#endif
#define _st_factory_included

/* ---- the parts (8.9.1 to 8.9.4) --------------------------------------------------------------------------------------- */

#define ST_CH_BUGGY        1
#define ST_CH_APC          2
#define ST_CH_LIGHT        3    // the light tank
#define ST_CH_MEDIUM       4    // the medium tank: the stock Tank
#define ST_CH_HEAVY        5    // the heavy tank
#define ST_CH_ARTILLERY    6
#define ST_CH_WALKER       7    // the Mech walker (8.5): no plates, no heat, its own arms
#define ST_CH_TRANSPORT    8    // the transport helicopter (M4)
#define ST_CH_GUNSHIP      9    // M4
#define ST_CH_VTOL         10   // the VTOL gunship (8.11.9): two tilting fans
#define ST_CHASSIS         10

#define ST_EN_ECONOMY      1
#define ST_EN_STANDARD     2
#define ST_EN_PERFORMANCE  3
#define ST_EN_ARMOURED     4
#define ST_EN_FUSION       5
#define ST_ENGINES         5

#define ST_WP_NONE         0
#define ST_WP_MG           1
#define ST_WP_HMG          2    // Heavy MG
#define ST_WP_GL           3    // grenade launcher
#define ST_WP_LCANNON      4    // light cannon
#define ST_WP_CANNON       5
#define ST_WP_MISSILE      6
#define ST_WP_ROCKETS      7    // rocket pod
#define ST_WP_ARTY         8    // artillery gun: the artillery chassis's L slot only
#define ST_WEAPONS         8

#define ST_SLOT_S          1
#define ST_SLOT_M          2
#define ST_SLOT_L          3
#define ST_SLOTS_MAX       3    // the most weapon slots a chassis has (the heavy tank's L, M, S)

// A design's cells.
#define ST_DES_CHASSIS     0
#define ST_DES_ENGINE      1
#define ST_DES_FRONT       2
#define ST_DES_SIDE        3    // on each side: they count twice
#define ST_DES_REAR        4
#define ST_DES_W1          5    // weapons in slots 1, 2, 3: ST_DES_W1 + slot - 1
#define ST_DES_DEFENCE     8    // a defence part, 0 none
#define ST_DES_ARMOUR      9    // the plates' kind, 0 plain
#define ST_DES_LOOK        10   // the model it wears, 0 the stock one: never part of the rules
#define ST_DES_CELLS       11

// The research items this file asks for (st_kits.inc's ST_RES_*, spelled out so this file stands alone).
#define ST_FRES_ROCKETS    3
#define ST_FRES_HEAVY      6    // Heavy Chassis: the light and medium tanks
#define ST_FRES_BALLISTICS 7
#define ST_FRES_WALKER     8
#define ST_FRES_ROTOR      9
#define ST_FRES_GUNSHIP    10
#define ST_FRES_ENERGY     11
#define ST_FRES_HULL       13   // Heavy Hull: the heavy tank
#define ST_FRES_SMOKE      15   // Smoke and Flares
#define ST_FRES_REACTIVE   16
#define ST_FRES_CAGE       17

// The defence parts and the plates' kinds (8.9.11): the numbers reTS's "plating" key takes.
#define ST_DEF_SMOKE       1    // smoke launchers: two charges, back at the depot
#define ST_DEFENCES        1
#define ST_SMOKE_CHARGES   2
#define ST_ARM_PLAIN       0
#define ST_ARM_REACTIVE    1    // a facing takes most of the first rocket
#define ST_ARM_CAGE        2    // light bars: some of every rocket
#define ST_ARMOURS         2

// One plain plate (0.5 t); St_PlateQuarters, St_PlateCost and St_PlateArmour have the other kinds'.
#define ST_PLATE_COST      10
#define ST_PLATE_ARMOUR    150

// The vehicle types reTS has (st_api.inc's ST_VEH_*): the chassis a design is built on.
#define ST_FVEH_TANK       1
#define ST_FVEH_APC        2
#define ST_FVEH_TRUCK      3
#define ST_FVEH_BUGGY      4
#define ST_FVEH_ARTY       5
#define ST_FVEH_HELI       6
#define ST_FVEH_WALKER     7    // st_mech's walker (8.5), no reTS entity
#define ST_FVEH_GUNSHIP    8    // the gunship (8.16)
#define ST_FVEH_SUPPLY     9    // the supply truck (11.5): st_supply's, a driver and a man beside him
#define ST_FVEH_VTOL       10   // the VTOL gunship (8.11.9): a pilot and a gunner
#define ST_WALKER_ARMS     180  // what the walker's arms (the M60E3 and the rocket launcher) add to its chassis (8.9.7: the Walker is 530)

/// The chassis's base cost (8.9.1).
stock St_ChassisCost(c)
{
	if (c == ST_CH_BUGGY)
	{
		return 80;
	}
	if (c == ST_CH_APC)
	{
		return 250;
	}
	if (c == ST_CH_LIGHT || c == ST_CH_ARTILLERY)
	{
		return 300;
	}
	if (c == ST_CH_MEDIUM)
	{
		return 380;
	}
	if (c == ST_CH_HEAVY)
	{
		return 500;
	}
	if (c == ST_CH_WALKER)
	{
		return 350;
	}
	if (c == ST_CH_TRANSPORT)
	{
		return 600;
	}
	if (c == ST_CH_GUNSHIP)
	{
		return 700;
	}
	if (c == ST_CH_VTOL)
	{
		return 950;
	}
	return 0;
}

/// The hull's own health, under the armour (0: the walker keeps the Mech's, 8.5).
stock St_ChassisHull(c)
{
	if (c == ST_CH_BUGGY)
	{
		return 400;
	}
	if (c == ST_CH_APC)
	{
		return 1200;
	}
	if (c == ST_CH_LIGHT)
	{
		return 1500;
	}
	if (c == ST_CH_MEDIUM)
	{
		return 2200;
	}
	if (c == ST_CH_HEAVY)
	{
		return 3000;
	}
	if (c == ST_CH_ARTILLERY)
	{
		return 1000;
	}
	if (c == ST_CH_TRANSPORT)
	{
		return 1400;
	}
	if (c == ST_CH_GUNSHIP)
	{
		return 1600;
	}
	if (c == ST_CH_VTOL)
	{
		return 1300;
	}
	return 0;
}

/// The most the design may weigh, weapons plus plates, in half-tons.
stock St_ChassisMaxWt(c)
{
	if (c == ST_CH_BUGGY)
	{
		return 6;
	}
	if (c == ST_CH_APC || c == ST_CH_LIGHT || c == ST_CH_GUNSHIP || c == ST_CH_VTOL)
	{
		return 20;
	}
	if (c == ST_CH_MEDIUM)
	{
		return 32;
	}
	if (c == ST_CH_HEAVY)
	{
		return 48;
	}
	if (c == ST_CH_ARTILLERY)
	{
		return 24;
	}
	if (c == ST_CH_TRANSPORT)
	{
		return 16;
	}
	return 0;
}

/// The chassis's own top speed, units a second.
stock St_ChassisTop(c)
{
	if (c == ST_CH_BUGGY)
	{
		return 900;
	}
	if (c == ST_CH_APC || c == ST_CH_LIGHT)
	{
		return 600;
	}
	if (c == ST_CH_MEDIUM)
	{
		return 480;
	}
	if (c == ST_CH_HEAVY)
	{
		return 380;
	}
	if (c == ST_CH_ARTILLERY)
	{
		return 400;
	}
	if (c == ST_CH_WALKER)
	{
		return 198;
	}
	if (c == ST_CH_TRANSPORT)
	{
		return 1200;
	}
	if (c == ST_CH_GUNSHIP)
	{
		return 1300;
	}
	if (c == ST_CH_VTOL)
	{
		return 1550;
	}
	return 0;
}

/// The size of a chassis's weapon slot 1 to 3 (ST_SLOT_*), 0 for no such slot. A slot takes its own size or smaller.
stock St_ChassisSlot(c, slot)
{
	if (slot == 1)
	{
		if (c == ST_CH_BUGGY || c == ST_CH_TRANSPORT || c == ST_CH_APC)
		{
			return ST_SLOT_S;
		}
		if (c == ST_CH_LIGHT || c == ST_CH_GUNSHIP || c == ST_CH_VTOL)
		{
			return ST_SLOT_M;
		}
		if (c == ST_CH_MEDIUM || c == ST_CH_HEAVY || c == ST_CH_ARTILLERY)
		{
			return ST_SLOT_L;
		}
		return 0;
	}
	if (slot == 2)
	{
		if (c == ST_CH_APC || c == ST_CH_HEAVY || c == ST_CH_GUNSHIP || c == ST_CH_VTOL)
		{
			return ST_SLOT_M;
		}
		if (c == ST_CH_LIGHT || c == ST_CH_MEDIUM || c == ST_CH_ARTILLERY)
		{
			return ST_SLOT_S;
		}
		return 0;
	}
	if (slot == 3 && c == ST_CH_HEAVY)
	{
		return ST_SLOT_S;
	}
	return 0;
}

/// How many weapon slots a chassis has.
stock St_ChassisSlots(c)
{
	new n = 0;
	for (new s = 1; s <= ST_SLOTS_MAX; s++)
	{
		if (St_ChassisSlot(c, s) > 0)
		{
			n++;
		}
	}
	return n;
}

/// The most plates on any one facing.
stock St_ChassisPlates(c)
{
	if (c == ST_CH_BUGGY || c == ST_CH_TRANSPORT)
	{
		return 2;
	}
	if (c == ST_CH_APC || c == ST_CH_LIGHT)
	{
		return 4;
	}
	if (c == ST_CH_MEDIUM)
	{
		return 6;
	}
	if (c == ST_CH_HEAVY)
	{
		return 8;
	}
	if (c == ST_CH_ARTILLERY || c == ST_CH_GUNSHIP || c == ST_CH_VTOL)
	{
		return 3;
	}
	return 0;
}

/// The heat the chassis takes away a second, in tenths (the engine's share times this: St_DesignHeatOut).
stock St_ChassisHeatOut(c)
{
	if (c == ST_CH_BUGGY)
	{
		return 150;
	}
	if (c == ST_CH_APC || c == ST_CH_LIGHT || c == ST_CH_MEDIUM)
	{
		return 120;
	}
	if (c == ST_CH_HEAVY || c == ST_CH_ARTILLERY)
	{
		return 100;
	}
	if (c == ST_CH_TRANSPORT || c == ST_CH_GUNSHIP || c == ST_CH_VTOL)
	{
		return 140;
	}
	return 0;
}

/// The chassis's build time in seconds (St_DesignBuildSecs adds the slots).
stock St_ChassisBuild(c)
{
	if (c == ST_CH_BUGGY)
	{
		return 12;
	}
	if (c == ST_CH_APC)
	{
		return 25;
	}
	if (c == ST_CH_LIGHT || c == ST_CH_WALKER)
	{
		return 30;
	}
	if (c == ST_CH_MEDIUM)
	{
		return 40;
	}
	if (c == ST_CH_HEAVY)
	{
		return 55;
	}
	if (c == ST_CH_ARTILLERY)
	{
		return 35;
	}
	if (c == ST_CH_TRANSPORT)
	{
		return 50;
	}
	if (c == ST_CH_GUNSHIP)
	{
		return 60;
	}
	if (c == ST_CH_VTOL)
	{
		return 84;
	}
	return 0;
}

/// The research a chassis needs (0 none: a Vehicle Factory is enough).
stock St_ChassisNeeds(c)
{
	if (c == ST_CH_LIGHT || c == ST_CH_MEDIUM)
	{
		return ST_FRES_HEAVY;
	}
	if (c == ST_CH_HEAVY)
	{
		return ST_FRES_HULL;
	}
	if (c == ST_CH_ARTILLERY)
	{
		return ST_FRES_BALLISTICS;
	}
	if (c == ST_CH_WALKER)
	{
		return ST_FRES_WALKER;
	}
	if (c == ST_CH_TRANSPORT)
	{
		return ST_FRES_ROTOR;
	}
	if (c == ST_CH_GUNSHIP)
	{
		return ST_FRES_GUNSHIP;
	}
	if (c == ST_CH_VTOL)
	{
		return ST_FRES_GUNSHIP;
	}
	return 0;
}

/// The vehicle a chassis is built as (ST_FVEH_*): 0 while no vehicle of it exists yet (the helicopters).
stock St_ChassisType(c)
{
	if (c == ST_CH_WALKER)
	{
		return ST_FVEH_WALKER;
	}
	if (c == ST_CH_BUGGY)
	{
		return ST_FVEH_BUGGY;
	}
	if (c == ST_CH_ARTILLERY)
	{
		return ST_FVEH_ARTY;
	}
	if (c == ST_CH_APC)
	{
		return ST_FVEH_APC;
	}
	if (c == ST_CH_LIGHT || c == ST_CH_MEDIUM || c == ST_CH_HEAVY)
	{
		return ST_FVEH_TANK;
	}
	if (c == ST_CH_TRANSPORT)
	{
		return ST_FVEH_HELI;
	}
	if (c == ST_CH_GUNSHIP)
	{
		return ST_FVEH_GUNSHIP;
	}
	if (c == ST_CH_VTOL)
	{
		return ST_FVEH_VTOL;
	}
	return 0;
}

/// A type that flies: ordered, repaired and rearmed at the Helipad alone.
stock bool:St_TypeFlies(type)
{
	return type == ST_FVEH_HELI || type == ST_FVEH_GUNSHIP || type == ST_FVEH_VTOL;
}

/// A chassis's own cap per side (8.9.1); the tanks share St_TankCap in all besides.
stock St_ChassisCap(c)
{
	if (c == ST_CH_BUGGY)
	{
		return 6;
	}
	if (c == ST_CH_LIGHT || c == ST_CH_MEDIUM)
	{
		return 4;
	}
	if (c == ST_CH_APC || c == ST_CH_HEAVY || c == ST_CH_ARTILLERY || c == ST_CH_WALKER)
	{
		return 2;
	}
	if (c == ST_CH_TRANSPORT || c == ST_CH_GUNSHIP || c == ST_CH_VTOL)
	{
		return 1;
	}
	return 0;
}

#define ST_TANK_CAP        4    // light, medium and heavy tanks of a side in all

stock bool:St_ChassisTank(c)
{
	return c == ST_CH_LIGHT || c == ST_CH_MEDIUM || c == ST_CH_HEAVY;
}

/// An engine's cost, in percent of the chassis's base cost (8.9.2).
stock St_EngineCostPct(e)
{
	if (e == ST_EN_STANDARD)
	{
		return 20;
	}
	if (e == ST_EN_PERFORMANCE)
	{
		return 50;
	}
	if (e == ST_EN_ARMOURED)
	{
		return 40;
	}
	if (e == ST_EN_FUSION)
	{
		return 80;
	}
	return 0;
}

/// An engine's power in percent (Standard 100); 0 for no such engine.
stock St_EnginePower(e)
{
	if (e == ST_EN_ECONOMY)
	{
		return 80;
	}
	if (e == ST_EN_STANDARD)
	{
		return 100;
	}
	if (e == ST_EN_PERFORMANCE)
	{
		return 125;
	}
	if (e == ST_EN_ARMOURED)
	{
		return 90;
	}
	if (e == ST_EN_FUSION)
	{
		return 135;
	}
	return 0;
}

/// An engine's heat out, in percent of the chassis's (Performance x0.8, Fusion x1.5).
stock St_EngineHeatPct(e)
{
	if (e == ST_EN_PERFORMANCE)
	{
		return 80;
	}
	if (e == ST_EN_FUSION)
	{
		return 150;
	}
	return 100;
}

/// An engine's rear-hit damage to the hull, percent (Performance x1.2, Armoured x0.7).
stock St_EngineRearPct(e)
{
	if (e == ST_EN_PERFORMANCE)
	{
		return 120;
	}
	if (e == ST_EN_ARMOURED)
	{
		return 70;
	}
	return 100;
}

/// An engine's stall chance, percent.
stock St_EngineStall(e)
{
	if (e == ST_EN_PERFORMANCE)
	{
		return 15;
	}
	if (e == ST_EN_ARMOURED)
	{
		return 0;
	}
	if (e == ST_EN_FUSION)
	{
		return 20;
	}
	return 5;
}

stock St_EngineNeeds(e)
{
	if (e == ST_EN_FUSION)
	{
		return ST_FRES_ENERGY;
	}
	return 0;
}

/// A weapon's size (ST_SLOT_*); 0 for none.
stock St_WeaponSize(w)
{
	if (w == ST_WP_MG || w == ST_WP_GL)
	{
		return ST_SLOT_S;
	}
	if (w == ST_WP_HMG || w == ST_WP_LCANNON || w == ST_WP_MISSILE || w == ST_WP_ROCKETS)
	{
		return ST_SLOT_M;
	}
	if (w == ST_WP_CANNON || w == ST_WP_ARTY)
	{
		return ST_SLOT_L;
	}
	return 0;
}

/// A weapon's weight in half-tons.
stock St_WeaponWeight(w)
{
	if (w == ST_WP_MG)
	{
		return 1;
	}
	if (w == ST_WP_GL)
	{
		return 2;
	}
	if (w == ST_WP_HMG || w == ST_WP_ROCKETS)
	{
		return 3;
	}
	if (w == ST_WP_LCANNON || w == ST_WP_MISSILE)
	{
		return 4;
	}
	if (w == ST_WP_CANNON)
	{
		return 8;
	}
	if (w == ST_WP_ARTY)
	{
		return 10;
	}
	return 0;
}

stock St_WeaponCost(w)
{
	if (w == ST_WP_MG)
	{
		return 30;
	}
	if (w == ST_WP_HMG)
	{
		return 80;
	}
	if (w == ST_WP_GL)
	{
		return 60;
	}
	if (w == ST_WP_LCANNON || w == ST_WP_ROCKETS)
	{
		return 150;
	}
	if (w == ST_WP_CANNON)
	{
		return 250;
	}
	if (w == ST_WP_MISSILE)
	{
		return 200;
	}
	if (w == ST_WP_ARTY)
	{
		return 300;
	}
	return 0;
}

/// The heat a weapon makes a second at full fire, in tenths: its heat a shot times its rate (the MG's 0.4 at 9 a second is 36).
stock St_WeaponHeat(w)
{
	if (w == ST_WP_MG)
	{
		return 36;
	}
	if (w == ST_WP_HMG)
	{
		return 90;
	}
	if (w == ST_WP_GL || w == ST_WP_CANNON)
	{
		return 60;
	}
	if (w == ST_WP_LCANNON || w == ST_WP_MISSILE || w == ST_WP_ROCKETS)
	{
		return 50;
	}
	if (w == ST_WP_ARTY)
	{
		return 33;
	}
	return 0;
}

stock St_WeaponNeeds(w)
{
	if (w == ST_WP_MISSILE)
	{
		return ST_FRES_ROCKETS;
	}
	if (w == ST_WP_ARTY)
	{
		return ST_FRES_BALLISTICS;
	}
	return 0;
}

/// A plate's weight by its kind, in QUARTER-tons: plain 0.5 t, reactive 0.75 t, cage 0.25 t.
stock St_PlateQuarters(k)
{
	if (k == ST_ARM_REACTIVE)
	{
		return 3;
	}
	if (k == ST_ARM_CAGE)
	{
		return 1;
	}
	return 2;
}

stock St_PlateCost(k)
{
	if (k == ST_ARM_REACTIVE)
	{
		return 20;
	}
	if (k == ST_ARM_CAGE)
	{
		return 8;
	}
	return ST_PLATE_COST;
}

/// The armour points of one plate.
stock St_PlateArmour(k)
{
	if (k == ST_ARM_CAGE)
	{
		return 75;
	}
	return ST_PLATE_ARMOUR;
}

stock St_PlateNeeds(k)
{
	if (k == ST_ARM_REACTIVE)
	{
		return ST_FRES_REACTIVE;
	}
	if (k == ST_ARM_CAGE)
	{
		return ST_FRES_CAGE;
	}
	return 0;
}

/// A defence part's weight in half-tons.
stock St_DefenceWeight(p)
{
	if (p == ST_DEF_SMOKE)
	{
		return 1;
	}
	return 0;
}

stock St_DefenceCost(p)
{
	if (p == ST_DEF_SMOKE)
	{
		return 60;
	}
	return 0;
}

stock St_DefenceNeeds(p)
{
	if (p == ST_DEF_SMOKE)
	{
		return ST_FRES_SMOKE;
	}
	return 0;
}

/// Whether a chassis takes defence parts: the helicopters carry their flares already, the walker is as it is.
stock bool:St_ChassisDefence(c)
{
	return c != ST_CH_WALKER && c != ST_CH_TRANSPORT && c != ST_CH_GUNSHIP && c != ST_CH_VTOL;
}

/* ---- a design --------------------------------------------------------------------------------------------------------- */

/// The plates a design carries in all: the sides count twice (8.9.3).
stock St_DesignPlates(const d[])
{
	return d[ST_DES_FRONT] + 2 * d[ST_DES_SIDE] + d[ST_DES_REAR];
}

/// What a design weighs, in half-tons: its weapons, its defence part and its plates, a quarter-ton over counted as a half (the engine is
/// part of the chassis).
stock St_DesignWeight(const d[])
{
	new quarters = St_DesignPlates(d) * St_PlateQuarters(d[ST_DES_ARMOUR]);
	new wt = (quarters + 1) / 2;
	wt += St_DefenceWeight(d[ST_DES_DEFENCE]);
	for (new s = 0; s < ST_SLOTS_MAX; s++)
	{
		wt += St_WeaponWeight(d[ST_DES_W1 + s]);
	}
	return wt;
}

/// What a design costs: the chassis, the engine's share of it, the weapons and the plates (8.9.7: the stock Tank is 826).
stock St_DesignCost(const d[])
{
	if (d[ST_DES_CHASSIS] == ST_CH_WALKER)
	{
		return St_ChassisCost(ST_CH_WALKER) + ST_WALKER_ARMS;
	}
	new base = St_ChassisCost(d[ST_DES_CHASSIS]);
	new pct = St_EngineCostPct(d[ST_DES_ENGINE]);
	new cost = base + (base * pct) / 100;
	for (new s = 0; s < ST_SLOTS_MAX; s++)
	{
		cost += St_WeaponCost(d[ST_DES_W1 + s]);
	}
	return cost + St_DefenceCost(d[ST_DES_DEFENCE]) + St_DesignPlates(d) * St_PlateCost(d[ST_DES_ARMOUR]);
}

/// The speed factor in thousandths: power x (1.25 - 0.5 x load), kept between 0.4 and 1.15 (8.9.2). Load is the weight over the most.
stock St_SpeedFactor(power, weight, maxweight)
{
	new load = 500;
	if (maxweight > 0)
	{
		load = (weight * 1000) / maxweight;
	}
	if (load > 2000)
	{
		load = 2000;
	}
	new half = (load) / 2;
	new k = 1250 - half;
	new f = (power * k) / 100;
	if (f < 400)
	{
		f = 400;
	}
	if (f > 1150)
	{
		f = 1150;
	}
	return f;
}

/// A design's top speed, units a second (a Standard engine at half weight: the chassis's own; fully loaded 0.75 of it).
stock St_DesignTop(const d[])
{
	new c = d[ST_DES_CHASSIS];
	new f = St_SpeedFactor(St_EnginePower(d[ST_DES_ENGINE]), St_DesignWeight(d), St_ChassisMaxWt(c));
	new top = St_ChassisTop(c);
	return (top * f) / 1000;
}

/// The heat a design makes a second at full fire with every weapon, in tenths.
stock St_DesignHeat(const d[])
{
	new h = 0;
	for (new s = 0; s < ST_SLOTS_MAX; s++)
	{
		h += St_WeaponHeat(d[ST_DES_W1 + s]);
	}
	return h;
}

/// The heat a design takes away a second, in tenths: the chassis's times the engine's share.
stock St_DesignHeatOut(const d[])
{
	new out = St_ChassisHeatOut(d[ST_DES_CHASSIS]);
	new pct = St_EngineHeatPct(d[ST_DES_ENGINE]);
	return (out * pct) / 100;
}

/// Seconds of full fire from cold until it overheats at 100 heat (8.9.5); -1 never (its heat out keeps up).
stock St_DesignOverheat(const d[])
{
	new net = St_DesignHeat(d) - St_DesignHeatOut(d);
	if (net <= 0)
	{
		return -1;
	}
	return (1000) / net;
}

/// Seconds to build a design: the chassis's, plus slotsecs (st_veh_build_slot) for each filled weapon slot.
stock St_DesignBuildSecs(const d[], slotsecs)
{
	new t = St_ChassisBuild(d[ST_DES_CHASSIS]);
	for (new s = 0; s < ST_SLOTS_MAX; s++)
	{
		if (d[ST_DES_W1 + s] != ST_WP_NONE)
		{
			t += slotsecs;
		}
	}
	return t;
}

/// The armour on a facing (0 front, 1 side, 2 rear), points.
stock St_DesignArmour(const d[], facing)
{
	new points = St_PlateArmour(d[ST_DES_ARMOUR]);
	if (facing == 0)
	{
		return d[ST_DES_FRONT] * points;
	}
	if (facing == 1)
	{
		return d[ST_DES_SIDE] * points;
	}
	return d[ST_DES_REAR] * points;
}

/// Whether a side's research mask has an item (0: always).
stock bool:St_HasResearch(mask, item)
{
	if (item <= 0)
	{
		return true;
	}
	return ((mask >> item) & 1) == 1;
}

// Why a design may not be saved, requested or built (St_DesignCheck); ST_DCHK_OK when it may.
#define ST_DCHK_OK          0
#define ST_DCHK_CHASSIS     1    // no such chassis, or no vehicle of it yet (the helicopters: later passes)
#define ST_DCHK_ENGINE      2    // no such engine
#define ST_DCHK_PLATES      3    // a facing over the chassis's plates, or below 0
#define ST_DCHK_SLOT        4    // a weapon in a slot the chassis lacks, or too big for it, or the artillery gun off the artillery
#define ST_DCHK_WEAPON      5    // no such weapon
#define ST_DCHK_WEIGHT      6    // heavier than the chassis's max weight
#define ST_DCHK_RESEARCH    7    // a part's research is not finished
#define ST_DCHK_CUSTOM      8    // st_veh_custom 0 and it is not a stock design
#define ST_DCHK_MAP         9    // a saved design of a chassis the map does not offer (st_veh_allow): shown as unavailable, never deleted
#define ST_DCHK_PART        10   // no such defence part or armour type, or not on that chassis
#define ST_DCHK_COUNT       11

/*
 * Every rule of a design (8.9.1 to 8.9.4, 8.9.8), checked again by the server whatever the menu showed: mask is the side's finished
 * research (bit item), custom whether customising is on (st_veh_custom) and isstock whether it is one of the stock designs.
 */
stock St_DesignCheck(const d[], mask, bool:custom, bool:isstock)
{
	new c = d[ST_DES_CHASSIS];
	if (c < 1 || c > ST_CHASSIS || St_ChassisType(c) == 0)
	{
		return ST_DCHK_CHASSIS;
	}
	new e = d[ST_DES_ENGINE];
	if (e < 1 || e > ST_ENGINES)
	{
		return ST_DCHK_ENGINE;
	}
	if (c == ST_CH_WALKER && (e != ST_EN_STANDARD || d[ST_DES_FRONT] || d[ST_DES_SIDE] || d[ST_DES_REAR] || d[ST_DES_W1] || d[ST_DES_W1 + 1] ||
		d[ST_DES_W1 + 2]))
	{
		return ST_DCHK_SLOT; // the walker is the stock Walker alone: its own arms, no plates, no engine to choose (8.9.4)
	}
	if (d[ST_DES_DEFENCE] < 0 || d[ST_DES_DEFENCE] > ST_DEFENCES || d[ST_DES_ARMOUR] < 0 || d[ST_DES_ARMOUR] > ST_ARMOURS)
	{
		return ST_DCHK_PART;
	}
	if ((d[ST_DES_DEFENCE] != 0 && !St_ChassisDefence(c)) || (d[ST_DES_ARMOUR] != 0 && St_ChassisPlates(c) == 0))
	{
		return ST_DCHK_PART;
	}
	new most = St_ChassisPlates(c);
	for (new f = ST_DES_FRONT; f <= ST_DES_REAR; f++)
	{
		if (d[f] < 0 || d[f] > most)
		{
			return ST_DCHK_PLATES;
		}
	}
	for (new s = 1; s <= ST_SLOTS_MAX; s++)
	{
		new w = d[ST_DES_W1 + s - 1];
		if (w == ST_WP_NONE)
		{
			continue;
		}
		if (w < 0 || w > ST_WEAPONS)
		{
			return ST_DCHK_WEAPON;
		}
		new size = St_ChassisSlot(c, s);
		if (size == 0 || St_WeaponSize(w) > size)
		{
			return ST_DCHK_SLOT;
		}
		if (w == ST_WP_ARTY && c != ST_CH_ARTILLERY)
		{
			return ST_DCHK_SLOT;
		}
		if (c == ST_CH_ARTILLERY && s == 1 && w != ST_WP_ARTY)
		{
			return ST_DCHK_SLOT;
		}
	}
	if (St_DesignWeight(d) > St_ChassisMaxWt(c))
	{
		return ST_DCHK_WEIGHT;
	}
	if (!St_HasResearch(mask, St_ChassisNeeds(c)) || !St_HasResearch(mask, St_EngineNeeds(e)))
	{
		return ST_DCHK_RESEARCH;
	}
	for (new s = 0; s < ST_SLOTS_MAX; s++)
	{
		if (!St_HasResearch(mask, St_WeaponNeeds(d[ST_DES_W1 + s])))
		{
			return ST_DCHK_RESEARCH;
		}
	}
	if (!St_HasResearch(mask, St_DefenceNeeds(d[ST_DES_DEFENCE])) || !St_HasResearch(mask, St_PlateNeeds(d[ST_DES_ARMOUR])))
	{
		return ST_DCHK_RESEARCH;
	}
	if (!custom && !isstock)
	{
		return ST_DCHK_CUSTOM;
	}
	return ST_DCHK_OK;
}

/// Whether two designs are the same, their looks apart.
stock bool:St_DesignSame(const a[], const b[])
{
	for (new i = 0; i < ST_DES_LOOK; i++)
	{
		if (a[i] != b[i])
		{
			return false;
		}
	}
	return true;
}

/// The parts a refit changes (8.9.9: each changed engine, weapon or facing): 0 for the same design; the look costs no time.
stock St_DesignChanges(const a[], const b[])
{
	new n = 0;
	for (new i = ST_DES_ENGINE; i < ST_DES_LOOK; i++)
	{
		if (a[i] != b[i])
		{
			n++;
		}
	}
	return n;
}

/// Copies a design.
stock St_DesignCopy(d[], const from[])
{
	for (new i = 0; i < ST_DES_CELLS; i++)
	{
		d[i] = from[i];
	}
}

/// Writes a design from its parts, no defence part, plain plates, the stock look.
stock St_DesignSet(d[], c, e, front, side, rear, w1, w2, w3)
{
	d[ST_DES_CHASSIS] = c;
	d[ST_DES_ENGINE] = e;
	d[ST_DES_FRONT] = front;
	d[ST_DES_SIDE] = side;
	d[ST_DES_REAR] = rear;
	d[ST_DES_W1] = w1;
	d[ST_DES_W1 + 1] = w2;
	d[ST_DES_W1 + 2] = w3;
	d[ST_DES_DEFENCE] = 0;
	d[ST_DES_ARMOUR] = 0;
	d[ST_DES_LOOK] = 0;
}

/* ---- the stock designs (8.9.7) ---------------------------------------------------------------------------------------- */

#define ST_STOCK_BUGGY     1
#define ST_STOCK_APC       2
#define ST_STOCK_LIGHT     3
#define ST_STOCK_TANK      4
#define ST_STOCK_HEAVY     5
#define ST_STOCK_ARTILLERY 6
#define ST_STOCK_TRANSPORT 7
#define ST_STOCK_GUNSHIP   8
#define ST_STOCK_WALKER    9    // the Mech walker (8.5, 8.9.7: 530): its own arms
#define ST_STOCK_VTOL      10
#define ST_STOCKS          10

/// Writes stock design n (ST_STOCK_*) into d; 0 for no such design (d is then empty), else 1.
stock St_StockDesign(n, d[])
{
	St_DesignSet(d, 0, 0, 0, 0, 0, 0, 0, 0);
	if (n == ST_STOCK_BUGGY)
	{
		St_DesignSet(d, ST_CH_BUGGY, ST_EN_STANDARD, 1, 0, 0, ST_WP_MG, 0, 0);
		return 1;
	}
	if (n == ST_STOCK_APC)
	{
		St_DesignSet(d, ST_CH_APC, ST_EN_STANDARD, 3, 2, 1, ST_WP_MG, 0, 0);
		return 1;
	}
	if (n == ST_STOCK_LIGHT)
	{
		St_DesignSet(d, ST_CH_LIGHT, ST_EN_STANDARD, 3, 2, 1, ST_WP_LCANNON, ST_WP_MG, 0);
		return 1;
	}
	if (n == ST_STOCK_TANK)
	{
		St_DesignSet(d, ST_CH_MEDIUM, ST_EN_STANDARD, 4, 2, 1, ST_WP_CANNON, ST_WP_MG, 0);
		return 1;
	}
	if (n == ST_STOCK_HEAVY)
	{
		St_DesignSet(d, ST_CH_HEAVY, ST_EN_STANDARD, 6, 3, 2, ST_WP_CANNON, ST_WP_HMG, ST_WP_MG);
		return 1;
	}
	if (n == ST_STOCK_ARTILLERY)
	{
		St_DesignSet(d, ST_CH_ARTILLERY, ST_EN_STANDARD, 1, 1, 1, ST_WP_ARTY, 0, 0);
		return 1;
	}
	if (n == ST_STOCK_TRANSPORT)
	{
		St_DesignSet(d, ST_CH_TRANSPORT, ST_EN_STANDARD, 1, 1, 1, ST_WP_MG, 0, 0);
		return 1;
	}
	if (n == ST_STOCK_GUNSHIP)
	{
		St_DesignSet(d, ST_CH_GUNSHIP, ST_EN_STANDARD, 2, 1, 1, ST_WP_ROCKETS, ST_WP_HMG, 0);
		return 1;
	}
	if (n == ST_STOCK_VTOL)
	{
		St_DesignSet(d, ST_CH_VTOL, ST_EN_STANDARD, 2, 1, 1, ST_WP_ROCKETS, ST_WP_LCANNON, 0);
		return 1;
	}
	if (n == ST_STOCK_WALKER)
	{
		St_DesignSet(d, ST_CH_WALKER, ST_EN_STANDARD, 0, 0, 0, 0, 0, 0);
		return 1;
	}
	return 0;
}

// THE AI COMMANDER'S FITTINGS (st_ai_designs, 3.8): a stock design with parts chosen for the enemy it has met.
#define ST_FIT_STOCK      0
#define ST_FIT_TANKS      1
#define ST_FIT_AIR        2
#define ST_FIT_MEN        3

/// What a side's next vehicle should be fitted against, from the enemy armour, aircraft and men on foot it has seen lately. have: how many of the
/// chassis it has already; every second one stays as it is, so that a side never has one kind of gun alone. Tanks it answers with every one.
stock St_FitFor(have, armour, air, foot)
{
	if (armour >= 2 || (armour == 1 && foot < 8))
	{
		return ST_FIT_TANKS;
	}
	new odd = have % 2;
	if (air > 0 && (odd == 1 || foot < 8))
	{
		return ST_FIT_AIR;
	}
	if (foot >= 8 && odd == 0)
	{
		return ST_FIT_MEN;
	}
	return ST_FIT_STOCK;
}

/// Puts the parts for ST_FIT_* into a stock design; true when it changed something. The helicopters and the walker stay as they are. The guns:
/// against tanks shells that load fast, against aircraft and men the heavy machine gun, against men on foot also rockets and grenades. The plates:
/// more against tanks; against men, whose rockets are the danger, reactive plates or a cage when the side has researched them.
stock bool:St_FitDesign(d[], fit, mask)
{
	new c = d[ST_DES_CHASSIS];
	if (fit == ST_FIT_STOCK || c < ST_CH_BUGGY || c > ST_CH_ARTILLERY)
	{
		return false;
	}
	new was[ST_DES_CELLS];
	St_DesignCopy(was, d);
	if (c == ST_CH_BUGGY && fit == ST_FIT_MEN)
	{
		d[ST_DES_W1] = ST_WP_GL;
	}
	if (c == ST_CH_APC)
	{
		d[ST_DES_W1 + 1] = (fit == ST_FIT_TANKS) ? ST_WP_LCANNON : ST_WP_HMG;
	}
	if (c == ST_CH_LIGHT && fit == ST_FIT_AIR)
	{
		d[ST_DES_W1] = ST_WP_HMG;
	}
	if (c == ST_CH_LIGHT && fit == ST_FIT_MEN)
	{
		d[ST_DES_W1] = ST_WP_ROCKETS;
	}
	if (c == ST_CH_HEAVY && fit == ST_FIT_TANKS)
	{
		d[ST_DES_W1 + 1] = ST_WP_LCANNON;
	}
	if (c == ST_CH_ARTILLERY && fit != ST_FIT_TANKS)
	{
		d[ST_DES_W1 + 1] = ST_WP_MG;
	}
	new most = St_ChassisPlates(c);
	if (fit == ST_FIT_TANKS && c != ST_CH_BUGGY && c != ST_CH_ARTILLERY)
	{
		d[ST_DES_FRONT] = St_FitLess(d[ST_DES_FRONT] + 2, most);
		d[ST_DES_SIDE] = St_FitLess(d[ST_DES_SIDE] + 1, most);
	}
	if (fit == ST_FIT_MEN && St_HasResearch(mask, ST_FRES_REACTIVE) && c != ST_CH_BUGGY)
	{
		d[ST_DES_ARMOUR] = ST_ARM_REACTIVE;
	}
	else if (fit == ST_FIT_MEN && St_HasResearch(mask, ST_FRES_CAGE))
	{
		d[ST_DES_ARMOUR] = ST_ARM_CAGE;    // half the weight and half the armour of a steel plate: twice as many
		d[ST_DES_FRONT] = St_FitLess(d[ST_DES_FRONT] * 2, most);
		d[ST_DES_SIDE] = St_FitLess(d[ST_DES_SIDE] * 2, most);
		d[ST_DES_REAR] = St_FitLess(d[ST_DES_REAR] * 2, most);
	}
	return !St_DesignSame(was, d);
}

/// Puts smoke launchers into a design of the AI's that has no defence part (st_ai_smoke); true when it did. Not into a buggy: it is away before the
/// smoke is out. What it weighs, costs and needs is looked at by the caller.
stock bool:St_FitSmoke(d[], mask)
{
	new c = d[ST_DES_CHASSIS];
	if (c <= ST_CH_BUGGY || !St_ChassisDefence(c) || d[ST_DES_DEFENCE] != 0 || !St_HasResearch(mask, ST_FRES_SMOKE))
	{
		return false;
	}
	d[ST_DES_DEFENCE] = ST_DEF_SMOKE;
	return true;
}

stock St_FitLess(a, b)
{
	return a < b ? a : b;
}

/// The stock design a design is (ST_STOCK_*), 0 for none.
stock St_StockOf(const d[])
{
	new s[ST_DES_CELLS];
	for (new n = 1; n <= ST_STOCKS; n++)
	{
		St_StockDesign(n, s);
		if (St_DesignSame(d, s))
		{
			return n;
		}
	}
	return 0;
}

/* ---- the factory: caps, the queue (8.1, 8.2) ------------------------------------------------------------------------ */

#define ST_FACTORY_PAD     320  // a factory's pad: this far in front of its middle, along its yaw (where its vehicles roll out)
#define ST_DEPOT_PAD       240  // a Repair and Refit Depot's: this far in front of its middle
#define ST_DECK_LIFT       8    // a Helipad's deck stands this far over its origin, and the machine is made on it
#define ST_PAD_REACH       260  // a vehicle this near a pad's point, across the floor, stands on it (repair, rearm, refit)

// Why the factory will not take an order (St_FactoryWhy); ST_FAC_OK when it will.
#define ST_FAC_OK          0
#define ST_FAC_NOFACTORY   1    // no finished Vehicle Factory of the side
#define ST_FAC_QUEUE       2    // its queue is full (st_veh_queue)
#define ST_FAC_CAP         3    // the chassis's cap, the tanks' in all, or the side's overall cap (st_veh_max) is reached
#define ST_FAC_DESIGN      4    // the design fails St_DesignCheck
#define ST_FAC_CREDITS     5    // the pool cannot pay above the respawn reserve
#define ST_FAC_COMMANDER   6    // only the commander buys (8.2)
#define ST_FAC_SUPPLY      7    // not enough supplies at the factory (st_supply, 11.5): wait for a delivery
#define ST_FAC_NOHELIPAD   8    // a helicopter or gunship, and no finished Helipad of the side
#define ST_FAC_COUNT       9

/// The side's overall cap (8.1): st_veh_max, plus st_veh_scale for every tier of the core's player tiers (the truck does not count).
stock St_VehOverallCap(most, scale, tier)
{
	new t = tier;
	if (t < 0)
	{
		t = 0;
	}
	if (most <= 0)
	{
		return 0;   // st_veh_max 0: no overall cap, whatever st_veh_scale says
	}
	return most + scale * t;
}

/*
 * Whether one more of chassis c may be ordered (8.1, 8.9.1): count its own (standing and in the queues, not wrecks), tanks the light,
 * medium and heavy tanks in all, total every vehicle of the side (the truck left out) against overall (St_VehOverallCap).
 */
stock bool:St_VehCapOk(c, count, tanks, total, overall, own = 0, tankcap = ST_TANK_CAP)
{
	if (overall > 0 && total >= overall)
	{
		return false;
	}
	new cap = (own == 0) ? St_ChassisCap(c) : own;   // own (st_veh_max_<key>): 0 the game's cap, more replaces it, below 0 none
	if (cap > 0 && count >= cap)
	{
		return false;
	}
	if (tankcap > 0 && St_ChassisTank(c) && tanks >= tankcap)
	{
		return false;
	}
	return true;
}

/// Whether a factory's queue (queued orders, the one being built included) takes one more: st_veh_queue (3) waiting besides the one on the line (0: no limit).
stock bool:St_QueueRoom(queued, most)
{
	return most <= 0 || queued < most + 1;
}

/// Seconds left of a build begun at start (milliseconds) that takes secs: 0 once done.
stock St_BuildLeft(now, start, secs)
{
	new end = start + secs * 1000;
	if (now >= end)
	{
		return 0;
	}
	return (end - now + 999) / 1000;
}

/// A build's progress in percent, 0 to 100.
stock St_BuildPct(now, start, secs)
{
	if (secs <= 0 || now >= start + secs * 1000)
	{
		return 100;
	}
	if (now <= start)
	{
		return 0;
	}
	new done = now - start;
	new whole = secs * 1000;
	return (done * 100) / whole;
}

/* ---- requests and the reservation (8.2, 8.9.8) ---------------------------------------------------------------------- */

#define ST_REQ_OK          0
#define ST_REQ_WAITING     1    // he has st_veh_request_max requests waiting already
#define ST_REQ_DESIGN      2    // the design fails St_DesignCheck
#define ST_REQ_NOFACTORY   3
#define ST_REQ_COMMANDER   4    // the commander buys: he orders, he does not request
#define ST_REQ_COUNT       5

/// Whether a player may request a vehicle now: waiting his requests standing, most st_veh_request_max, check the design's St_DesignCheck.
stock St_RequestWhy(bool:commander, bool:factory, waiting, most, check)
{
	if (commander)
	{
		return ST_REQ_COMMANDER;
	}
	if (!factory)
	{
		return ST_REQ_NOFACTORY;
	}
	if (check != ST_DCHK_OK)
	{
		return ST_REQ_DESIGN;
	}
	if (most > 0 && waiting >= most)
	{
		return ST_REQ_WAITING;
	}
	return ST_REQ_OK;
}

// Open buying (st_factory_who 0): why a player who is not the commander may not order a vehicle at the factory now.
#define ST_OPEN_OK         0
#define ST_OPEN_FAR        1    // not within reach of a finished factory of his side (or the side has none)
#define ST_OPEN_MANY       2    // he has st_factory_per_player vehicles ordered or standing already
#define ST_OPEN_SOON       3    // st_factory_cooldown has not passed since his last order

/// gap: units from the nearest finished factory's walls (-1 none); reach: how near he must be (0: anywhere); have: his vehicles ordered or
/// standing; per: the most (0: no limit); waitleft: seconds of cooldown left (0 or less: none).
stock St_OpenBuyWhy(gap, reach, have, per, waitleft)
{
	if (gap < 0 || (reach > 0 && gap > reach))
	{
		return ST_OPEN_FAR;
	}
	if (per > 0 && have >= per)
	{
		return ST_OPEN_MANY;
	}
	if (waitleft > 0)
	{
		return ST_OPEN_SOON;
	}
	return ST_OPEN_OK;
}

/// Whether an open player's purchase must still be asked of the commander: a design that is not in the library (custom) while
/// st_factory_custom_approve is on, a refit while st_factory_refit_approve is on.
stock bool:St_OpenNeedsApproval(bool:custom, bool:refit, custom_approve, refit_approve)
{
	return (custom && custom_approve != 0) || (refit && refit_approve != 0);
}

/* ---- which vehicles a map offers (st_veh_allow, st_veh_allow1, st_veh_allow2) ------------------------------------------------------- */

/// Whether two words are the same: both strings end together and every letter is equal (the first is lower case already).
stock bool:St_VehWordIs(const w[], const k[])
{
	new i = 0;
	while (w[i] && k[i] && w[i] == k[i])
	{
		i++;
	}
	return w[i] == 0 && k[i] == 0;
}

/// The chassis a stock key names (ST_CH_*), 0 for none: buggy apc light tank (medium) heavy artillery (arty) walker (mech) transport (heli)
/// gunship.
stock St_VehKeyChassis(const w[])
{
	if (St_VehWordIs(w, "buggy"))
	{
		return ST_CH_BUGGY;
	}
	if (St_VehWordIs(w, "apc"))
	{
		return ST_CH_APC;
	}
	if (St_VehWordIs(w, "light"))
	{
		return ST_CH_LIGHT;
	}
	if (St_VehWordIs(w, "tank") || St_VehWordIs(w, "medium"))
	{
		return ST_CH_MEDIUM;
	}
	if (St_VehWordIs(w, "heavy"))
	{
		return ST_CH_HEAVY;
	}
	if (St_VehWordIs(w, "artillery") || St_VehWordIs(w, "arty"))
	{
		return ST_CH_ARTILLERY;
	}
	if (St_VehWordIs(w, "walker") || St_VehWordIs(w, "mech"))
	{
		return ST_CH_WALKER;
	}
	if (St_VehWordIs(w, "transport") || St_VehWordIs(w, "heli"))
	{
		return ST_CH_TRANSPORT;
	}
	if (St_VehWordIs(w, "gunship"))
	{
		return ST_CH_GUNSHIP;
	}
	if (St_VehWordIs(w, "vtol"))
	{
		return ST_CH_VTOL;
	}
	return 0;
}

/// Whether an allow list offers a chassis. The list is words of the stock keys separated by spaces, commas or semicolons, in any case;
/// an empty list and the word "all" offer every chassis. A word that is no key offers nothing (and a list of such words offers nothing).
stock bool:St_VehListAllows(const list[], chassis)
{
	new w[16];
	new i = 0, n = 0;
	new bool:seen = false;
	for (;;)
	{
		while (list[i] == ' ' || list[i] == ',' || list[i] == ';' || list[i] == 9)
		{
			i++;
		}
		if (!list[i])
		{
			break;
		}
		n = 0;
		while (list[i] && list[i] != ' ' && list[i] != ',' && list[i] != ';' && list[i] != 9)
		{
			if (n < 15)
			{
				w[n] = (list[i] >= 'A' && list[i] <= 'Z') ? list[i] + 32 : list[i];
				n++;
			}
			i++;
		}
		w[n] = 0;
		if (St_VehWordIs(w, "all"))
		{
			return true;
		}
		seen = true;
		if (St_VehKeyChassis(w) == chassis)
		{
			return true;
		}
	}
	return !seen;
}

// What the commander does with a request.
#define ST_ANSWER_DENY     0
#define ST_ANSWER_APPROVE  1    // built for the requester, reserved for him
#define ST_ANSWER_SAVE     2    // approved, and his design saved to the side's library

/// Whether a request still stands: its player is connected on the side that made it and it is younger than life seconds (0: forever).
stock bool:St_RequestLives(bool:connected, side, nowside, age, life)
{
	if (!connected || side != nowside)
	{
		return false;
	}
	if (life > 0 && age >= life)
	{
		return false;
	}
	return true;
}

/// Whether a player may take a seat of a vehicle reserved for owner until until (milliseconds; owner 0: nobody's): the owner always, anyone else once it lapsed.
stock bool:St_ReserveAllows(owner, id, now, until)
{
	if (owner <= 0 || owner == id)
	{
		return true;
	}
	return now >= until;
}

/* ---- refits (8.9.9) ------------------------------------------------------------------------------------------------- */

/// What a refit costs the pool: the new design's cost minus the old one's; 0 or less costs nothing (St_RefitRefund).
stock St_RefitPrice(newcost, oldcost)
{
	new d = newcost - oldcost;
	if (d < 0)
	{
		return 0;
	}
	return d;
}

/// What a cheaper refit gives back: refundpct (st_refit_refund) of the difference; 0 for a dearer one.
stock St_RefitRefund(newcost, oldcost, refundpct)
{
	new d = oldcost - newcost;
	if (d <= 0 || refundpct <= 0)
	{
		return 0;
	}
	return (d * refundpct) / 100;
}

/// Whether a refit needs the commander's approval: only a dearer one.
stock bool:St_RefitNeedsApproval(newcost, oldcost)
{
	return newcost > oldcost;
}

/// Seconds a refit takes: base (st_refit_time) and part (st_refit_part_time) for each changed engine, weapon or facing.
stock St_RefitSecs(changes, base, part)
{
	new n = changes;
	if (n < 0)
	{
		n = 0;
	}
	return base + part * n;
}

/// Whether a vehicle may be refitted to a design: the same chassis, a different design or look.
stock bool:St_RefitAllowed(const from[], const to[])
{
	if (from[ST_DES_CHASSIS] != to[ST_DES_CHASSIS])
	{
		return false;
	}
	return from[ST_DES_LOOK] != to[ST_DES_LOOK] || !St_DesignSame(from, to);
}

/* ---- the command truck (8.8) ---------------------------------------------------------------------------------------- */

#define ST_TRUCK_DRIVING     0    // undeployed: it can drive; no command seat, no build area, no income
#define ST_TRUCK_DEPLOYING   1    // stopped, st_truck_deploy seconds to the HQ
#define ST_TRUCK_DEPLOYED    2    // the HQ: the command view, the build area, the income; immobile
#define ST_TRUCK_UNDEPLOYING 3    // packing up, st_truck_deploy seconds to driving; immobile, no longer the HQ

// Why the truck will not deploy or undeploy now (St_TruckDeployWhy, St_TruckUndeployWhy).
#define ST_TDEP_OK           0
#define ST_TDEP_COMMANDER    1    // only the commander deploys and undeploys it
#define ST_TDEP_BUSY         2    // it is deploying or undeploying already, or is deployed (undeployed)
#define ST_TDEP_MOVING       3    // it must be stopped
#define ST_TDEP_SLOPE        4    // the ground is steeper than 15 degrees (st_truck_slope)
#define ST_TDEP_ENEMY        5    // within st_truck_enemy_gap of an enemy building
#define ST_TDEP_ENEMYZONE    6    // in a zone the enemy holds
#define ST_TDEP_FAR          7    // he is neither aboard it nor within st_truck_deploy_reach of it
#define ST_TDEP_COUNT        8

#define ST_TRUCK_STOPPED     20   // a truck slower than this, units a second, is stopped

/*
 * Whether the truck may deploy (8.8): asked by the commander, while it drives (tstate), stopped (speed, units a second), on ground
 * whose normal's height is at least least (thousandths: cos 15 = 966), no nearer an enemy building than gap (enemy the nearest's
 * distance, -1 none), and not in a zone the enemy holds.
 */
stock St_TruckDeployWhy(bool:commander, tstate, speed, normal, least, enemy, gap, bool:enemyzone)
{
	if (!commander)
	{
		return ST_TDEP_COMMANDER;
	}
	if (tstate != ST_TRUCK_DRIVING)
	{
		return ST_TDEP_BUSY;
	}
	new s = speed;
	if (s < 0)
	{
		s = -s;
	}
	if (s > ST_TRUCK_STOPPED)
	{
		return ST_TDEP_MOVING;
	}
	if (normal < least)
	{
		return ST_TDEP_SLOPE;
	}
	if (enemy >= 0 && gap > 0 && enemy < gap)
	{
		return ST_TDEP_ENEMY;
	}
	if (enemyzone)
	{
		return ST_TDEP_ENEMYZONE;
	}
	return ST_TDEP_OK;
}

/*
 * Whether he is where the truck is deployed or packed up from (8.8, the owner's rule): aboard it (the driver's seat, or any seat), or
 * standing within reach units of its box (dist, the nearest point of its box from his feet; reach 0 or less: from anywhere).
 */
stock St_TruckReachWhy(bool:aboard, dist, reach)
{
	if (aboard || reach <= 0 || dist <= reach)
	{
		return ST_TDEP_OK;
	}
	return ST_TDEP_FAR;
}

/// Whether the truck may pack up: asked by the commander while it is deployed.
stock St_TruckUndeployWhy(bool:commander, tstate)
{
	if (!commander)
	{
		return ST_TDEP_COMMANDER;
	}
	if (tstate != ST_TRUCK_DEPLOYED)
	{
		return ST_TDEP_BUSY;
	}
	return ST_TDEP_OK;
}

/// The tstate after a tick at now (milliseconds) of one whose change ends at until: deploying becomes deployed, undeploying driving.
stock St_TruckStep(tstate, now, until)
{
	if (now < until)
	{
		return tstate;
	}
	if (tstate == ST_TRUCK_DEPLOYING)
	{
		return ST_TRUCK_DEPLOYED;
	}
	if (tstate == ST_TRUCK_UNDEPLOYING)
	{
		return ST_TRUCK_DRIVING;
	}
	return tstate;
}

/// Whether the truck is the base's HQ in a tstate: the command view, the build area's centre, the income (only deployed).
stock bool:St_TruckHQ(tstate)
{
	return tstate == ST_TRUCK_DEPLOYED;
}

/// Whether the truck may move in a tstate (only driving: deploying, deployed and undeploying hold it).
stock bool:St_TruckMoves(tstate)
{
	return tstate == ST_TRUCK_DRIVING;
}

/// Who may drive the command truck (8.8): its side's commander only; with the chair empty, nobody (-1). The h9_veh_driver key.
stock St_TruckDriver(commander)
{
	if (commander > 0)
	{
		return commander;
	}
	return -1;
}

/* ---- seats for the AI (14.3's board) -------------------------------------------------------------------------------- */

#define ST_ROLE_NONE       0
#define ST_ROLE_DRIVER     1
#define ST_ROLE_GUNNER     2    // lays the turret and fires its guns
#define ST_ROLE_GUN        3    // a gun of his own (the tank's commander and his pintle MG)
#define ST_ROLE_PASSENGER  4    // rides; fires nothing

/// The seats of a vehicle type (ST_FVEH_*): the tank 3, the APC 8, the truck 4, the buggy 3, the artillery 2, what flies 6, the VTOL 2 (reTS's h9_vehicle_calc.h).
stock St_VehSeats(type)
{
	if (type == ST_FVEH_ARTY)
	{
		return 2;
	}
	if (type == ST_FVEH_BUGGY)
	{
		return 3;   // the passenger beside the driver
	}
	if (type == ST_FVEH_WALKER)
	{
		return 1;
	}
	if (type == ST_FVEH_GUNSHIP || type == ST_FVEH_HELI)
	{
		return 6;
	}
	if (type == ST_FVEH_SUPPLY || type == ST_FVEH_VTOL)
	{
		return 2;
	}
	if (type == ST_FVEH_TANK)
	{
		return 3;
	}
	if (type == ST_FVEH_APC)
	{
		return 8;
	}
	if (type == ST_FVEH_TRUCK)
	{
		return 4;
	}
	return 0;
}

/// A seat's role (1 to St_VehSeats): seat 1 drives, seat 2 is the gunner (the helicopter's co-pilot rides), the tank's seat 3 its commander's gun,
/// the helicopter's and the gunship's seats 3 and 4 the door guns, the rest ride.
stock St_VehSeatRole(type, seat)
{
	if (seat < 1 || seat > St_VehSeats(type))
	{
		return ST_ROLE_NONE;
	}
	if (seat == 1)
	{
		return ST_ROLE_DRIVER;
	}
	if (seat == 2 && type != ST_FVEH_SUPPLY && type != ST_FVEH_HELI)
	{
		return ST_ROLE_GUNNER;
	}
	if (type == ST_FVEH_TANK || (St_TypeFlies(type) && seat >= 3 && seat <= 4))   // the two door guns
	{
		return ST_ROLE_GUN;
	}
	return ST_ROLE_PASSENGER;
}

/*
 * The seat an AI unit takes in a vehicle (8.10.7): the passengers' first, then the gunners' (the gunner, then a gun of his own),
 * then the driver's only when driver is true (this pass: never). In what flies and in the buggy the guns come first (8.11.8). occupied: the seats taken, a bit
 * each (bit 0 seat 1); held: seats kept for someone else (the same bits). 0 when none is free.
 */
stock St_AiSeat(type, occupied, held, bool:driver)
{
	new taken = occupied | held;
	new s = 0;
	if (St_TypeFlies(type) || type == ST_FVEH_BUGGY)
	{
		s = St_AiGunSeat(type, taken);
	}
	if (s == 0)
	{
		s = St_AiSeatOf(type, taken, ST_ROLE_PASSENGER);
	}
	if (s == 0)
	{
		s = St_AiSeatOf(type, taken, ST_ROLE_GUNNER);
	}
	if (s == 0)
	{
		s = St_AiSeatOf(type, taken, ST_ROLE_GUN);
	}
	if (s == 0 && driver)
	{
		s = St_AiSeatOf(type, taken, ST_ROLE_DRIVER);
	}
	return s;
}

/// The first free seat with a gun: the gunner's, then a gun of his own; 0 none.
stock St_AiGunSeat(type, taken)
{
	new s = St_AiSeatOf(type, taken, ST_ROLE_GUNNER);
	return s > 0 ? s : St_AiSeatOf(type, taken, ST_ROLE_GUN);
}

/// The first free seat of a role (taken: a bit each), 0 none.
stock St_AiSeatOf(type, taken, role)
{
	new n = St_VehSeats(type);
	for (new s = 1; s <= n; s++)
	{
		if (St_VehSeatRole(type, s) == role && ((taken >> (s - 1)) & 1) == 0)
		{
			return s;
		}
	}
	return 0;
}

/*
 * THE BASE'S OWN VEHICLES (8.2.1). A place in the list (st_start_vehicles, st_start_air) is filled again once its vehicle was destroyed, or has been away
 * from the base, for `wait` seconds; never while the side has `most` of them standing (their owners must lose or leave some first). wait 0: once a match.
 *   had    whether the place had one yet     gone   seconds since it was last at the base (or since the match began, had false)    first  the seconds before
 *   the first one (0 ground vehicles; the aircraft's st_start_air_time)
 */
stock bool:St_FleetDue(bool:had, bool:home, gone, wait, first, standing, most)
{
	if (home || (most > 0 && standing >= most))
	{
		return false;
	}
	if (!had)
	{
		return gone >= first;
	}
	return wait > 0 && gone >= wait;
}

/// Whether an empty vehicle is taken back: nobody aboard, away from the base and no teammate near for `limit` seconds (0 never).
stock bool:St_VehAbandoned(secs, limit)
{
	return limit > 0 && secs >= limit;
}

/// What the pool gets for one that was bought: `pct` per cent of its price.
stock St_RecycleRefund(cost, pct)
{
	if (cost <= 0 || pct <= 0)
	{
		return 0;
	}
	return (cost * pct) / 100;
}

/// How a vehicle stands as it rolls out, turned from the pad's yaw: 0 nose first; 90 or -90, along the pad to the more open side, where a wall is right ahead.
stock St_PadTurn(ahead, left, right)
{
	if (ahead >= 250 || (left <= ahead && right <= ahead))
	{
		return 0;
	}
	return left >= right ? 90 : -90;
}

/**
 * How many of the light vehicles standing empty at the base are kept from bot drivers for people: `keep` while people play on the side, and one more for each
 * three people past the first three, never more than there are; 0 without people.
 */
stock St_KeptForPeople(people, keep, there)
{
	if (people < 1 || keep < 1)
	{
		return 0;
	}
	new n = keep;
	if (people > 3)
	{
		n += (people - 1) / 3;
	}
	return n < there ? n : there;
}
