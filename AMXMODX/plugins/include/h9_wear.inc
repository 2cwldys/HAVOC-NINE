/*
 * h9_wear.inc -- H9: a damaged machine shows it. A sentry turret and a transporter pad smoke from under two thirds of their health and
 * smoke thickly, spark and crackle under a third (ts_matchmode's in every mode, st_sentry's in Strategy), and a hit strikes sparks.
 *
 *   h9wear_precache()                      in plugin_precache
 *   h9wear_tick(ent, share, top, next)     as often as the plugin likes: share is its health over the full one, top how far over its
 *                                          origin the smoke rises, next the thing's own clock (a Float kept beside it)
 *   h9wear_hit(ent, top, next)             a hit that wounded it, next a second clock: sparks at most ten times a second
 *
 * Half-Life's own sprite and sounds. ASCII only. GPLv3 (src\LICENSE-GPLV3.txt).
 */

#if defined _h9_wear_included
	#endinput
#endif
#define _h9_wear_included

#include <amxmodx>
#include <fakemeta>

#define H9WEAR_SMOKE   0.66       // the share of its health under which it smokes
#define H9WEAR_SPARKS  0.33       // and under which it sparks as well

new const __h9wear_snd[][] = { "buttons/spark1.wav", "buttons/spark4.wav", "buttons/spark5.wav", "buttons/spark6.wav" };
new __h9wear_spr;

stock h9wear_precache()
{
	__h9wear_spr = precache_model("sprites/steam1.spr");
	for (new i = 0; i < sizeof __h9wear_snd; i++)
	{
		precache_sound(__h9wear_snd[i]);
	}
}

stock __h9wear_sparks(const Float:at[3])
{
	message_begin_f(MSG_PVS, SVC_TEMPENTITY, at);
	write_byte(TE_SPARKS);
	write_coord_f(at[0]);
	write_coord_f(at[1]);
	write_coord_f(at[2]);
	message_end();
}

stock h9wear_hit(ent, Float:top, &Float:next)
{
	new Float:now = get_gametime();
	// a map change turns the clock back: a time far ahead is an old one
	if (now < next && next < now + 5.0)
	{
		return;
	}
	next = now + 0.1;
	new Float:at[3];
	pev(ent, pev_origin, at);
	at[0] += random_float(-10.0, 10.0);
	at[1] += random_float(-10.0, 10.0);
	at[2] += random_float(top * 0.3, top);
	__h9wear_sparks(at);
}

stock h9wear_tick(ent, Float:share, Float:top, &Float:next)
{
	new Float:now = get_gametime();
	if (share >= H9WEAR_SMOKE || !__h9wear_spr || (now < next && next < now + 5.0))
	{
		return;
	}
	new bool:bad = share < H9WEAR_SPARKS;
	next = now + (bad ? random_float(0.5, 0.9) : random_float(1.0, 1.5));
	new Float:at[3];
	pev(ent, pev_origin, at);
	at[2] += top;
	message_begin_f(MSG_PVS, SVC_TEMPENTITY, at);
	write_byte(TE_SMOKE);
	write_coord_f(at[0] + random_float(-6.0, 6.0));
	write_coord_f(at[1] + random_float(-6.0, 6.0));
	write_coord_f(at[2]);
	write_short(__h9wear_spr);
	write_byte(bad ? 14 : 8);   // its size, in tenths
	write_byte(12);
	message_end();
	if (bad && random_num(0, 1))
	{
		at[0] += random_float(-10.0, 10.0);
		at[1] += random_float(-10.0, 10.0);
		at[2] -= random_float(0.0, top * 0.5);
		__h9wear_sparks(at);
		emit_sound(ent, CHAN_ITEM, __h9wear_snd[random(sizeof __h9wear_snd)], 0.6, ATTN_NORM, 0, random_num(92, 108));
	}
}
