/*
 * st_farfire.inc -- STRATEGY: a sentry's and a tower's fire from far away (docs\STRATEGY.txt 10.2d). Their shots are sounds of the server, silent
 * past 1250 units, and no event of the client's; so a person far off is told of them, H9StNote op 18, and his game plays the dull layer of
 * h9_farfire.h itself. One message stands for the shots of ST_FF_SECS seconds. ASCII only, explicit braces, no warnings. GPLv3.
 */
#if defined _st_farfire_included
	#endinput
#endif
#define _st_farfire_included
#include <h9_uinfo>

#define ST_FF_OP       18      // H9StNote's op: short entity, three shorts (whole units), byte shots, byte shots a second
#define ST_FF_SECS     0.5     // seconds one message covers
#define ST_FF_NEAR     500.0   // nearer the gun's own sound is all there is (h9_farfire_calc.h: 0.4 of 1250)
#define ST_FF_FAR      6000.0  // the layer's end

/** The shots of one message, at this many a second. */
stock St_FfShots(Float:rate)
{
	return clamp(floatround(rate * ST_FF_SECS), 1, 16);
}

/**
 * Called with each shot that is heard near: ent the gun, from where, rate its shots a second; next is the gun's own clock. Lost messages do no
 * harm: the next one comes in half a second.
 */
stock St_FarFire(ent, const Float:from[3], Float:rate, &Float:next)
{
	new Float:now = get_gametime();
	if (now < next && next < now + 2.0)
	{
		return;
	}
	next = now + ST_FF_SECS;
	static msg, most;
	if (!msg)
	{
		msg = engfunc(EngFunc_RegUserMsg, "H9StNote", -1);
		most = get_maxplayers();
	}
	new Float:at[3], Float:d, info[8];
	for (new id = 1; id <= most; id++)
	{
		if (!is_user_connected(id) || is_user_bot(id))
		{
			continue;
		}
		pev(id, pev_origin, at);
		d = get_distance_f(at, from);
		if (d < ST_FF_NEAR || d > ST_FF_FAR)
		{
			continue;
		}
		h9_uinfo_get(id, "_h9stn", info, charsmax(info));
		if (!info[0])
		{
			continue;   // a game that does not know the message
		}
		engfunc(EngFunc_MessageBegin, MSG_ONE_UNRELIABLE, msg, Float:{0.0, 0.0, 0.0}, id);
		write_byte(ST_FF_OP);
		write_short(ent);
		write_short(floatround(from[0]));
		write_short(floatround(from[1]));
		write_short(floatround(from[2]));
		write_byte(St_FfShots(rate));
		write_byte(clamp(floatround(rate), 1, 30));
		message_end();
	}
}
