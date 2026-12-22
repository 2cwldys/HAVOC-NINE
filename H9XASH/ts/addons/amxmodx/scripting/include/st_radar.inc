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

// What an AI soldier or monster is to the radar: its side, or one of these.
#define ST_HOS_NEUTRAL 3   // a zone's soldier of no side
#define ST_HOS_MUTANT  4   // a mutant: any monster that fights players and is no soldier

/// Whether such a one is an enemy of `side`: everything that is something and not the side's own.
stock bool:St_Hostile(code, side)
{
	return code != 0 && code != side;
}

/// Whether the mast's sweep takes it, by the two switches (st_radar_mast_mutants, st_radar_mast_soldiers).
stock bool:St_MastTakes(code, mutants, soldiers)
{
	if (code == ST_HOS_MUTANT)
	{
		return mutants != 0;
	}
	return code != 0 && soldiers != 0;
}

/// How many of `count` the spotting looks at in one of its ten turns a second, for a round in `rate` seconds: never more than `most`.
stock St_SpotShare(count, Float:rate, most)
{
	if (count <= 0 || rate <= 0.0)
	{
		return 0;
	}
	new per = floatround(float(count) * 0.1 / rate, floatround_ceil);
	return per < 1 ? 1 : (per > most ? most : per);
}
