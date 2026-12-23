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
#define ST_HOS_NEUTRAL 5   // a zone's soldier of no side (past the four sides)
#define ST_HOS_MUTANT  6   // a mutant: any monster that fights players and is no soldier

/// Whether such a one is an enemy of `side`: everything that is something and not the side's own.
stock bool:St_Hostile(code, side)
{
	return code != 0 && code != side;
}

/*
 * What st_radar keeps and packs, with room for four sides. The bytes it sends stay those of two sides
 * (tools\strategy\st_radar_wire.test.mjs holds them against the old formulas).
 */

/// The side of a building's state (flags | side << 8 | kind << 16).
stock St_BuildSide(bst)
{
	return (bst >> 8) & 7;
}

/// A zone's state as st_radar keeps it: owner, taker and base 0..4, whether it has defenders, progress and defenders 0..255.
stock St_ZonePack(owner, taker, base, defended, prog, def)
{
	return owner | (taker << 3) | (base << 6) | (defended << 9) | (prog << 10) | (def << 18);
}

/// Its first byte in the form two sides are sent in: owner | taker << 2 | base << 4 | 64 defended.
stock St_ZoneByte(s)
{
	return (s & 3) | (((s >> 3) & 3) << 2) | (((s >> 6) & 3) << 4) | (((s >> 9) & 1) << 6);
}

stock St_ZoneProg(s)
{
	return (s >> 10) & 255;
}

stock St_ZoneDef(s)
{
	return (s >> 18) & 255;
}

/// Version 2 (more than two sides): a zone's second and third byte, owner | taker << 3 | 64 defended, and the base.
stock St_ZoneBits4(s)
{
	return (s & 63) | (((s >> 9) & 1) << 6);
}

stock St_ZoneBase(s)
{
	return (s >> 6) & 7;
}

/// A node as kept is owner | state << 3; the byte sent: the same with four sides, owner | state << 2 with two.
stock St_NodeByte(s, v4)
{
	return v4 ? s : ((s & 3) | ((s >> 3) << 2));
}

/// A building's side and flags byte.
stock St_BuildByte(side, flags, v4)
{
	return side | (flags << (v4 ? 3 : 2));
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
