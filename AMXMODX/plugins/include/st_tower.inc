/*
 * st_tower.inc -- the MG Tower's aiming rules with nothing of the game in them (STRATEGY.txt 6.3; tools\strategy\st_tower.test.mjs
 * runs them). Angles are degrees, times seconds.
 */
#if defined _st_tower_included
	#endinput
#endif
#define _st_tower_included

#define ST_TW_ON       4.0    // the head this near its target is on it
#define ST_TW_GRACE    0.5    // a target out of sight this long at the most keeps the aim that was running
#define ST_TW_PITCH    60.0   // the head's pitch, up and down

/// The head's angle cur moved towards want by step at the most, the short way round.
stock Float:St_TowerTurn(Float:cur, Float:want, Float:step)
{
	new Float:d = want - cur;
	while (d > 180.0)
	{
		d -= 360.0;
	}
	while (d < -180.0)
	{
		d += 360.0;
	}
	if (d > step)
	{
		d = step;
	}
	if (d < -step)
	{
		d = -step;
	}
	new Float:n = cur + d;
	while (n >= 360.0)
	{
		n -= 360.0;
	}
	while (n < 0.0)
	{
		n += 360.0;
	}
	return n;
}

/// How far two angles are apart, 0 to 180.
stock Float:St_TowerOff(Float:a, Float:b)
{
	new Float:d = a - b;
	while (d > 180.0)
	{
		d -= 360.0;
	}
	while (d < -180.0)
	{
		d += 360.0;
	}
	return (d < 0.0) ? -d : d;
}

/// Whether the tower may fire: it picked the target picked seconds ago, and its head is this far off.
stock bool:St_TowerReady(Float:picked, Float:aim_time, Float:off_yaw, Float:off_pitch)
{
	return picked >= aim_time && off_yaw <= ST_TW_ON && off_pitch <= ST_TW_ON;
}
