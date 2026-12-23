/*
 * st_forcewave.inc -- the rules of st_forcewave.sma with nothing of the game in them (tools\strategy\st_forcewave.test.mjs runs them).
 */
#if defined _st_forcewave_included
	#endinput
#endif
#define _st_forcewave_included

#define ST_FW_OK         0
#define ST_FW_OFF        1   // st_forcewave 0
#define ST_FW_NOTPLAY    2   // the match is not in play
#define ST_FW_NOTCMDR    3   // not the side's commander
#define ST_FW_NOBARRACKS 4   // a wave needs a standing barracks
#define ST_FW_COOLDOWN   5
#define ST_FW_NOBODY     6   // fewer waiting than st_forcewave_min
#define ST_FW_CREDITS    7   // it would take the pool under st_respawn_reserve

/// Why a wave cannot be called now (ST_FW_OK: it can). The flags are 1 or 0; left: seconds of cooldown still to run.
stock St_ForceWaveWhy(enabled, inplay, commander, barracks, left, waiting, least, pool, price, reserve)
{
	if (enabled == 0)
	{
		return ST_FW_OFF;
	}
	if (inplay == 0)
	{
		return ST_FW_NOTPLAY;
	}
	if (commander == 0)
	{
		return ST_FW_NOTCMDR;
	}
	if (barracks == 0)
	{
		return ST_FW_NOBARRACKS;
	}
	if (left > 0)
	{
		return ST_FW_COOLDOWN;
	}
	new need = least;
	if (need < 1)
	{
		need = 1;
	}
	if (waiting < need)
	{
		return ST_FW_NOBODY;
	}
	new keep = reserve;
	if (keep < 0)
	{
		keep = 0;
	}
	if (price > 0 && pool - price < keep)
	{
		return ST_FW_CREDITS;
	}
	return ST_FW_OK;
}
