// st_designator.inc -- THE TARGET DESIGNATOR (docs\STRATEGY.txt 10.3, 14.15): the rules of st_designator.amxx as plain stocks, for the plugin and
// its test (tools\strategy\st_designator.test.mjs turns this file into JavaScript). Integers and bools only, no Float, no strings, no natives,
// no tables, a division only in the form "(a) / b".
//
// GPLv3, as the rest of the plugins (LICENSE.md).

#if defined _st_designator_included
	#endinput
#endif
#define _st_designator_included

#define ST_DES_FAR        8000   // a mark is put down no farther away than this
#define ST_DES_BOT_FAR    4000   // a bot's: what it could make out through its sight
#define ST_DES_HOLD       10     // tenths of a second the point is held before the mark stands
#define ST_DES_LIFE       30     // seconds a mark stays
#define ST_DES_FRIENDS    600    // a bot marks nothing, and a bot's gun shells nothing, with its own side this near: the shell's reach and its spread
#define ST_DES_MOVED      400    // what a bot marked went this far from its mark: the mark goes
#define ST_DES_MEN        3      // so many men together are worth a shell
#define ST_DES_MEN_NEAR   350    // together: this near to one of them
#define ST_DES_BOTS_MOST  2      // marks the bots of a side keep at once
#define ST_DES_SLOT_LOW   3      // the slots of the side's marks it uses, from the last down to this: the AI commander's own are 0 to 2

// what a bot marks
#define ST_DES_BUILDING   1
#define ST_DES_VEHICLE    2      // one that stands still
#define ST_DES_GROUP      3

// why a mark goes (St_DesDrop)
#define ST_DD_STAYS       0
#define ST_DD_TIME        1
#define ST_DD_GONE        2      // destroyed, dead, driven off
#define ST_DD_FRIENDS     3      // its own side came near

/// Whether a point can be marked from so far away. sight: how far one can see through the haze now, 0 no limit.
stock bool:St_DesReach(dist, sight, most)
{
	if (dist > most)
	{
		return false;
	}
	return sight <= 0 || dist <= sight;
}

/// How much a bot wants to mark this, -1 not at all. gun: a manned artillery piece of its side reaches it.
stock St_DesWorth(kind, men, dist, bool:gun, bool:friends)
{
	if (!gun || friends)
	{
		return -1;
	}
	new s = -1;
	if (kind == ST_DES_BUILDING)
	{
		s = 300;
	}
	if (kind == ST_DES_VEHICLE)
	{
		s = 400;
	}
	if (kind == ST_DES_GROUP && men >= ST_DES_MEN)
	{
		s = 100 * men;
		if (s > 600)
		{
			s = 600;
		}
	}
	if (s < 0)
	{
		return -1;
	}
	return s - (dist) / 100;
}

/// Whether a mark goes now. A person's goes by its time alone.
stock St_DesDrop(secs, bool:bot, bool:gone, moved, bool:friends)
{
	if (secs >= ST_DES_LIFE)
	{
		return ST_DD_TIME;
	}
	if (!bot)
	{
		return ST_DD_STAYS;
	}
	if (gone || moved > ST_DES_MOVED)
	{
		return ST_DD_GONE;
	}
	return friends ? ST_DD_FRIENDS : ST_DD_STAYS;
}

/// How much a bot at the artillery's gun wants this mark of its side, -1 not at all. order: a designator's mark, else the commander's attack
/// mark. laid: the gun is on it already.
stock St_DesGun(bool:order, dist, least, most, bool:friends, bool:laid)
{
	if (friends || dist < least || dist > most)
	{
		return -1;
	}
	new s = order ? 200 : 100;
	if (laid)
	{
		s += 30;
	}
	return s;
}
