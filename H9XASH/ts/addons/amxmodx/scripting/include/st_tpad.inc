/*
 * st_tpad.inc -- STRATEGY: how many teleporter kits a player may have (st_tpad.amxx; docs\STRATEGY.txt 5.1b). No natives in here:
 * tools\strategy\st_tpad.test.mjs reads it. Why one cannot be taken at an Armory is st_antiveh.inc's St_AvTakeWhy. ASCII only.
 * GPLv3 (src\LICENSE-GPLV3.txt).
 */

#if defined _st_tpad_included
	#endinput
#endif
#define _st_tpad_included

#define ST_TP_MOST          2   // a pair: the pads link two by two

/// The limit for one player, carried and standing together (st_tpad_carry).
stock St_TpMost(carry)
{
	if (carry < 0)
	{
		return 0;
	}
	return carry > ST_TP_MOST ? ST_TP_MOST : carry;
}

/// How many more he may have: a destroyed pad is in neither count, so its place is free again.
stock St_TpRoom(kits, standing, most)
{
	return kits + standing >= most ? 0 : most - kits - standing;
}

/// Kits a spawn or an Armory gives by itself: a Combat Engineer's, up to the limit.
stock St_TpGive(bool:engineer, kits, standing, most)
{
	return engineer ? St_TpRoom(kits, standing, most) : 0;
}

/// Kits that go back when he is no Engineer any more: the free ones still in his hands, never those he took at an Armory.
stock St_TpBack(bool:engineer, free, kits)
{
	if (engineer || free <= 0 || kits <= 0)
	{
		return 0;
	}
	return free < kits ? free : kits;
}
