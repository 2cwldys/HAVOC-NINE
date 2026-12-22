/*
 * st_radar.inc -- the Radar Mast's rule with nothing of the game in it (tools\strategy\st_radar_mast.test.mjs runs it).
 */
#if defined _st_radar_included
	#endinput
#endif
#define _st_radar_included

/// Whether a point dx, dy from a mast is inside its ring of radius r (0 or less: nothing is).
stock bool:St_InMast(Float:dx, Float:dy, Float:r)
{
	return r > 0.0 && dx * dx + dy * dy <= r * r;
}
