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

/* ---- the Anti-Tank Gun (st_build.sma) ---- */

/// What it takes first, by st_vehicle_info's type (ST_VEH_*): 2 armour (tank, APC, artillery, walker), 1 truck, buggy and supply truck, 0 none
/// of its business (what flies is the Anti-Air Tower's).
stock St_AtRank(type)
{
	switch (type)
	{
		case 1, 2, 5, 7: return 2;
		case 3, 4, 9: return 1;
	}
	return 0;
}

/// Where it is laid to strike a thing at `at` that goes at `vel`: ahead of it by the shell's flight, and over it by what the shell falls on
/// the way (speed: units a second; fall: units a second, each second).
stock St_AtLay(const Float:from[3], const Float:at[3], const Float:vel[3], Float:speed, Float:fall, Float:aim[3])
{
	aim[0] = at[0];
	aim[1] = at[1];
	aim[2] = at[2];
	for (new pass = 0; pass < 2; pass++)
	{
		new Float:dx = aim[0] - from[0], Float:dy = aim[1] - from[1], Float:dz = aim[2] - from[2];
		new Float:t = floatsqroot(dx * dx + dy * dy + dz * dz) / speed;
		aim[0] = at[0] + vel[0] * t;
		aim[1] = at[1] + vel[1] * t;
		aim[2] = at[2] + vel[2] * t + 0.5 * fall * t * t;
	}
}
