/*
 * st_kits.inc -- STRATEGY's kits (st_loadout.sma): the eight classes' slots and their options, research gating, the class caps
 * and the spawn screen's default pick, as plain data and arithmetic.
 *
 * docs\STRATEGY.txt section 10 (classes and kits), 7 (research) and 11.3 (choosing where to respawn) are the rules. Nothing here
 * touches the game: every answer comes from the numbers handed in, so the rules are tested without a server.
 * tools\strategy\st_kits.test.mjs reads THIS FILE, turns it into JavaScript and runs it (node --test). Write only what it can turn:
 * #define NAME <integer>, one "stock const St_Kit[] = { ... };" table of integers, stock functions over integers and bools, plain
 * arrays as parameters, one declaration a line, no strings, no ternaries, no division, no tags but bool: on a parameter, a
 * function or a declaration.
 *
 * THE TABLE. One row an option, ST_KIT_W integers a row:
 *   class (1-8, tsm_classN order), slot (ST_SLOT_*), the research item that unlocks it (ST_RES_*, 0 always open),
 *   weapon (a TS weapon id, 0 none), the insurgents' weapon in its place (0: the same), its clips,
 *   a second weapon given with it (0 none) and its clips, the gadget (ST_GADGET_*), the amount (armour points for an armour
 *   row; how many for a gadget).
 * A class's options for a slot are its rows for that slot in table order; the FIRST is the default, always open and a gun H9 made; at
 * most two of TS's guns follow it. A row taken out or moved needs a new letter of the saved kits (St_KitFromV2, st_loadout). Clips are
 * spare clips, as a tsm_classN line has them; for the frag grenade (24) the figure is the extra grenades: 24:0 one, 24:1 two.
 * The Mech (tsm_class9) is not a class in Strategy (8.5): it has no rows.
 */
#if defined _st_kits_included
	#endinput
#endif
#define _st_kits_included

// The slots of a kit.
#define ST_SLOT_PRIMARY   1
#define ST_SLOT_SECONDARY 2
#define ST_SLOT_GADGET    3
#define ST_SLOT_ARMOUR    4
#define ST_SLOT_COUNT     4

// The classes that have kits (tsm_class1 to tsm_class8), and the most options one slot has.
#define ST_KIT_CLASSES    8
#define ST_KIT_MAXOPT     8

// The gadgets (STRATEGY.txt 10.2, 10.3). A gadget that is no weapon is done by the plugin that owns it, which reads the
// player's with st_kit_gadget (st_api.inc): the designator and the radio by their plugins, the demolition charges by st_build.
#define ST_GADGET_NONE       0
#define ST_GADGET_FRAG       1   // M61 frags (weapon 24), given with the kit
#define ST_GADGET_TURRET     2   // the Engineer's sentry turret (.turret, ts_matchmode): kept as a class gadget (Q3)
#define ST_GADGET_AMMO       3   // the Engineer's ammo pack: amount more spare clips for teammates, and no turret
#define ST_GADGET_DESIGNATOR 4   // the target designator (Marksman, Recon)
#define ST_GADGET_DEMO       5   // demolition charges (Breacher), amount of them
#define ST_GADGET_HEAL       6   // the Medic's heal with E (his perk)
#define ST_GADGET_RADIO      7   // the Officer's respawn radio
#define ST_GADGET_SHIELD     8   // combat shielding, every class (st_shield.amxx)

// The research items (STRATEGY.txt 7), the numbers st_research_done takes. A side's finished research is a mask, bit (1 << item).
#define ST_RES_FIELD_ARMOUR  1
#define ST_RES_IMPROVED_ARMS 2
#define ST_RES_ROCKETS       3
#define ST_RES_DEMOLITIONS   4
#define ST_RES_BARRICADES    5
#define ST_RES_HEAVY_CHASSIS 6
#define ST_RES_BALLISTICS    7
#define ST_RES_WALKER        8
#define ST_RES_ROTOR         9
#define ST_RES_GUNSHIP       10
#define ST_RES_ENERGY        11
#define ST_RES_LANCE         12
#define ST_RES_HEAVY_HULL    13
#define ST_RES_SHIELD        14
#define ST_RES_SMOKE         15   // Smoke and Flares: the designer's smoke launchers (8.9.11)
#define ST_RES_REACTIVE      16   // Reactive Armour
#define ST_RES_CAGE          17   // Cage Armour
#define ST_RES_MINES         18   // Mines (st_mines)
#define ST_RES_ANTIAIR       19   // Anti-Air
#define ST_RES_LOGISTICS     20   // Logistics Management: the Supply Depot (st_supply)
#define ST_RES_COUNT         20

// The columns of a row.
#define ST_KF_CLASS   0
#define ST_KF_SLOT    1
#define ST_KF_NEED    2
#define ST_KF_WPN     3
#define ST_KF_WPN_INS 4
#define ST_KF_CLIPS   5
#define ST_KF_WPN2    6
#define ST_KF_CLIPS2  7
#define ST_KF_GADGET  8
#define ST_KF_AMOUNT  9
#define ST_KIT_W      10
#define ST_KIT_ROWS   69

// STRATEGY.txt 10.2, row by row. Weapon ids: docs\WEAPON_DAMAGES.txt.
stock const St_Kit[] = {
	// 1 ASSAULT
	1, 1, 0,  54, 55, 3, 0, 0, 0, 0,     // HR-7 Halcyon x3 (the insurgents' KV-7 Ripsaw x3), H9's own (10.2a; the TS gun it stands on where they are not in play)
	1, 1, 0,  13, 5, 3,  0, 0, 0, 0,     // the other side's rifle: AK47 x3 (the insurgents' M4A1 x3)
	1, 1, 11, 40, 0, 3,  0, 0, 0, 0,     // Laser Rifle x3, Energy Weapons
	1, 2, 0,  62, 0, 2,  0, 0, 0, 0,     // S-9 Warden x2, H9's own, every class's sidearm
	1, 2, 0,  14, 0, 2,  0, 0, 0, 0,     // Five-seveN x2
	1, 2, 0,  12, 0, 2,  0, 0, 0, 0,     // Desert Eagle x2
	1, 3, 0,  24, 0, 0,  0, 0, 1, 1,     // 1 frag
	1, 3, 4,  24, 0, 1,  0, 0, 1, 2,     // 2 frags, Demolitions
	1, 3, 14, 0, 0, 0,   0, 0, 8, 1,     // combat shielding, Combat Shielding
	1, 4, 0,  0, 0, 0,   0, 0, 0, 0,     // no armour
	1, 4, 1,  0, 0, 0,   0, 0, 0, 50,    // Kevlar 50, Field Armour
	// 2 COMBAT ENGINEER
	2, 1, 0,  56, 57, 3, 0, 0, 0, 0,     // HR-3 Kestrel x3 (the insurgents' KV-3 Jackal x3)
	2, 1, 0,  7, 0, 3,   0, 0, 0, 0,     // MP5K x3
	2, 1, 2,  4, 0, 3,   0, 0, 0, 0,     // Benelli M3 x3, Improved Arms
	2, 2, 0,  62, 0, 2,  0, 0, 0, 0,     // S-9 Warden x2
	2, 3, 0,  0, 0, 0,   0, 0, 2, 1,     // the sentry turret (.turret)
	2, 3, 0,  0, 0, 0,   0, 0, 3, 3,     // the ammo pack: 3 more spare clips for teammates
	2, 3, 14, 0, 0, 0,   0, 0, 8, 1,     // combat shielding, Combat Shielding
	2, 4, 0,  0, 0, 0,   0, 0, 0, 0,
	2, 4, 1,  0, 0, 0,   0, 0, 0, 50,
	// 3 MARKSMAN
	3, 1, 0,  60, 61, 2, 0, 0, 0, 0,     // HR-11 Meridian x2 (the insurgents' KV-50 Vulture x2)
	3, 1, 2,  15, 0, 3,  0, 0, 0, 0,     // STEYR-AUG x3, Improved Arms
	3, 2, 0,  62, 0, 2,  0, 0, 0, 0,     // S-9 Warden x2
	3, 2, 0,  12, 0, 2,  0, 0, 0, 0,     // Desert Eagle x2
	3, 3, 0,  0, 0, 0,   0, 0, 4, 1,     // the target designator
	3, 3, 14, 0, 0, 0,   0, 0, 8, 1,     // combat shielding, Combat Shielding
	3, 4, 0,  0, 0, 0,   0, 0, 0, 0,
	3, 4, 1,  0, 0, 0,   0, 0, 0, 50,
	// 4 HEAVY
	4, 1, 0,  58, 59, 2, 0, 0, 0, 0,     // HR-9 Monsoon x2 (the insurgents' KV-12 Mauler x2)
	4, 1, 11, 42, 0, 2,  0, 0, 0, 0,     // Red Laser MG42 x2, Energy Weapons
	4, 1, 3,  41, 0, 4,  0, 0, 0, 0,     // the rocket launcher, 4 spare rockets, Anti-Armour Rockets
	4, 2, 0,  62, 0, 2,  0, 0, 0, 0,     // S-9 Warden x2
	4, 3, 0,  24, 0, 0,  0, 0, 1, 1,     // 1 frag
	4, 3, 4,  24, 0, 1,  0, 0, 1, 2,     // 2 frags, Demolitions
	4, 3, 14, 0, 0, 0,   0, 0, 8, 1,     // combat shielding, Combat Shielding
	4, 4, 0,  0, 0, 0,   0, 0, 0, 50,    // armour 50, the class's own
	4, 4, 1,  0, 0, 0,   0, 0, 0, 100,   // heavy armour 100, Field Armour
	// 5 BREACHER
	5, 1, 0,  63, 0, 4,  0, 0, 0, 0,     // S-12 Breaker x4
	5, 1, 0,  20, 0, 4,  0, 0, 0, 0,     // SPAS-12 x4
	5, 1, 0,  11, 0, 3,  0, 0, 0, 0,     // USAS-12 x3
	5, 2, 0,  62, 0, 2,  0, 0, 0, 0,     // S-9 Warden x2
	5, 2, 0,  33, 0, 2,  0, 0, 0, 0,     // Sawed-off x2
	5, 3, 0,  0, 0, 0,   0, 0, 5, 1,     // 1 demolition charge
	5, 3, 4,  0, 0, 0,   0, 0, 5, 3,     // 3 demolition charges, Demolitions
	5, 3, 14, 0, 0, 0,   0, 0, 8, 1,     // combat shielding, Combat Shielding
	5, 4, 0,  0, 0, 0,   0, 0, 0, 0,
	5, 4, 1,  0, 0, 0,   0, 0, 0, 50,
	// 6 MEDIC
	6, 1, 0,  56, 57, 3, 0, 0, 0, 0,     // HR-3 Kestrel x3 (the insurgents' KV-3 Jackal x3)
	6, 1, 2,  19, 0, 3,  0, 0, 0, 0,     // MP7-PDW x3, Improved Arms
	6, 2, 0,  62, 0, 2,  0, 0, 0, 0,     // S-9 Warden x2
	6, 2, 0,  25, 0, 0,  0, 0, 0, 0,     // Combat Knife
	6, 3, 0,  0, 0, 0,   0, 0, 6, 1,     // heal with E
	6, 3, 14, 0, 0, 0,   0, 0, 8, 1,     // combat shielding, Combat Shielding
	6, 4, 0,  0, 0, 0,   0, 0, 0, 0,
	6, 4, 1,  0, 0, 0,   0, 0, 0, 50,
	// 7 OFFICER
	7, 1, 0,  40, 0, 3,  0, 0, 0, 0,     // Laser Rifle x3
	7, 1, 0,  6, 0, 3,   0, 0, 0, 0,     // MP5SD x3
	7, 2, 0,  62, 0, 3,  34, 0, 0, 0,    // S-9 Warden x3 and the Katana
	7, 3, 0,  0, 0, 0,   0, 0, 7, 1,     // the respawn radio
	7, 3, 14, 0, 0, 0,   0, 0, 8, 1,     // combat shielding, Combat Shielding
	7, 4, 0,  0, 0, 0,   0, 0, 0, 0,
	7, 4, 1,  0, 0, 0,   0, 0, 0, 50,
	// 8 RECON (no Kevlar: the cloak is his armour)
	8, 1, 0,  56, 57, 2, 0, 0, 0, 0,     // HR-3 Kestrel x2 (the insurgents' KV-3 Jackal x2)
	8, 1, 0,  6, 0, 3,   0, 0, 0, 0,     // MP5SD x3, the silent one
	8, 1, 11, 40, 0, 3,  0, 0, 0, 0,     // Laser Rifle x3, Energy Weapons
	8, 2, 0,  62, 0, 2,  34, 0, 0, 0,    // S-9 Warden x2 and the Katana
	8, 3, 0,  0, 0, 0,   0, 0, 4, 1,     // the target designator
	8, 3, 14, 0, 0, 0,   0, 0, 8, 1,     // combat shielding, Combat Shielding
	8, 4, 0,  0, 0, 0,   0, 0, 0, 0
};

/// One number of the table: row (0 to ST_KIT_ROWS - 1), column ST_KF_*.
stock St_KitField(row, field)
{
	return St_Kit[row * ST_KIT_W + field];
}

/// Whether a class has kits here: tsm_class1 to tsm_class8. The Mech (9) and any class past it keep their class lines.
stock bool:St_KitClass(cls)
{
	return cls >= 1 && cls <= ST_KIT_CLASSES;
}

/// How many options a class has for a slot.
stock St_KitCount(cls, slot)
{
	new n = 0;
	for (new row = 0; row < ST_KIT_ROWS; row++)
	{
		if (St_KitField(row, ST_KF_CLASS) == cls && St_KitField(row, ST_KF_SLOT) == slot)
		{
			n++;
		}
	}
	return n;
}

/// The table row of a class's option opt (0 the default) for a slot; -1 for none.
stock St_KitRow(cls, slot, opt)
{
	new n = 0;
	for (new row = 0; row < ST_KIT_ROWS; row++)
	{
		if (St_KitField(row, ST_KF_CLASS) == cls && St_KitField(row, ST_KF_SLOT) == slot)
		{
			if (n == opt)
			{
				return row;
			}
			n++;
		}
	}
	return -1;
}

/// The option of a class's gadget slot that carries a gadget; 0 (the default) when it has none.
stock St_KitGadgetOpt(cls, gadget)
{
	new n = St_KitCount(cls, ST_SLOT_GADGET);
	for (new opt = 1; opt < n; opt++)
	{
		if (St_KitField(St_KitRow(cls, ST_SLOT_GADGET, opt), ST_KF_GADGET) == gadget)
		{
			return opt;
		}
	}
	return 0;
}

/// A research item's bit in a side's mask; 0 for no item.
stock St_ResearchBit(item)
{
	if (item < 1 || item > 30)
	{
		return 0;
	}
	return 1 << item;
}

/// Whether a side whose finished research is mask has item (0: nothing needed, always).
stock bool:St_ResearchHas(mask, item)
{
	if (item <= 0)
	{
		return true;
	}
	return (mask & St_ResearchBit(item)) != 0;
}

/// Whether a row is open to a side whose finished research is mask. No row (-1) is never open.
stock bool:St_KitOpen(row, mask)
{
	if (row < 0 || row >= ST_KIT_ROWS)
	{
		return false;
	}
	return St_ResearchHas(mask, St_KitField(row, ST_KF_NEED));
}

/*
 * The option a player holds for a slot: the one he wants (a saved index, a pick from the window) while the class has it and the
 * side's research opens it; else the default, 0. A saved kit whose research is gone (a new match) falls back the same way, and the
 * pick comes back by itself once the side researches it again: the plugin keeps the wanted index and asks this at each arm.
 */
stock St_KitPick(cls, slot, want, mask)
{
	if (want > 0 && want < St_KitCount(cls, slot) && St_KitOpen(St_KitRow(cls, slot, want), mask))
	{
		return want;
	}
	return 0;
}

/*
 * A saved option of a "v1" kit as this table counts it (the same weapon). The Assault's primaries gained the other side's rifle as
 * option 1; the Heavy's M60 became option 0 and his MG42 option 1.
 */
stock St_KitFromV1(cls, slot, opt)
{
	if (slot == ST_SLOT_PRIMARY)
	{
		if (cls == 1 && opt >= 1)
		{
			return opt + 1;
		}
		if (cls == 4)
		{
			if (opt == 0)
			{
				return 1;
			}
			if (opt == 1)
			{
				return 0;
			}
		}
	}
	return opt;
}

/*
 * A saved option of a "v2" kit as this table counts it: the same weapon, and the default (H9's own gun) for a TS gun that is no longer
 * in the list: the Assault's M16A4, STEYR-AUG and five of his pistols, the Breacher's Mossberg, the Medic's Mini-Uzi. The Medic's one
 * sidearm was the knife, now his second: he has the Warden until he picks. A "v1" kit goes through St_KitFromV1 first.
 */
stock St_KitFromV2(cls, slot, opt)
{
	if (cls == 1 && slot == ST_SLOT_PRIMARY)
	{
		if (opt == 4)
		{
			return 2;
		}
		if (opt == 2 || opt == 3)
		{
			return 0;
		}
	}
	if (cls == 1 && slot == ST_SLOT_SECONDARY)
	{
		if (opt == 2)
		{
			return 1;
		}
		if (opt == 5)
		{
			return 2;
		}
		return 0;
	}
	if (cls == 5 && slot == ST_SLOT_PRIMARY)
	{
		if (opt == 2)
		{
			return 0;
		}
		if (opt == 3)
		{
			return 2;
		}
	}
	if (cls == 6 && slot == ST_SLOT_PRIMARY && opt == 2)
	{
		return 0;
	}
	return opt;
}

/// Whether a row's gun is one H9 made (40 and up: the laser rifle, the red laser MG42, the army guns) that a bot can use: never the rocket
/// launcher (41), which rcbot fires only as a Mech.
stock bool:St_KitOwnGun(row)
{
	return St_KitField(row, ST_KF_WPN) >= 40 && St_KitField(row, ST_KF_WPN) != 41;
}

/*
 * A bot's primary or secondary: the slot's first, its side's own gun; one bot in ST_KIT_BOT_OTHER (by seed, his id, so the same bot
 * keeps the same gun) takes the class's other H9 gun once it is researched. The TS guns in the lists are for people.
 */
#define ST_KIT_BOT_OTHER 8
stock St_KitBotPick(cls, slot, seed, mask)
{
	if (seed <= 0)
	{
		return 0;
	}
	new k = seed;
	while (k >= ST_KIT_BOT_OTHER)
	{
		k -= ST_KIT_BOT_OTHER;
	}
	if (k != 0)
	{
		return 0;
	}
	new n = St_KitCount(cls, slot);
	for (new opt = 1; opt < n; opt++)
	{
		new row = St_KitRow(cls, slot, opt);
		if (St_KitOpen(row, mask) && St_KitOwnGun(row))
		{
			return opt;
		}
	}
	return 0;
}

/// The best open option of a slot (the last open one in table order): the bots' armour.
stock St_KitBest(cls, slot, mask)
{
	new best = 0;
	new n = St_KitCount(cls, slot);
	for (new opt = 1; opt < n; opt++)
	{
		if (St_KitOpen(St_KitRow(cls, slot, opt), mask))
		{
			best = opt;
		}
	}
	return best;
}

/// The weapon a row gives a player of a side: the insurgents' own where the row names one, for side 2 and for side 4 (which wears
/// side 2's kit, as side 3 wears side 1's).
stock St_KitWeapon(row, side)
{
	if (row < 0)
	{
		return 0;
	}
	if ((side == 2 || side == 4) && St_KitField(row, ST_KF_WPN_INS) > 0)
	{
		return St_KitField(row, ST_KF_WPN_INS);
	}
	return St_KitField(row, ST_KF_WPN);
}

/*
 * Whether a player may take a class on his side (10.5): limit is its cap (0 none, -1 not played), taken how many of the side
 * play it or have asked for it, he not counted; one who already plays it may keep it.
 */
stock bool:St_ClassOpen(limit, taken, bool:mine)
{
	if (limit < 0)
	{
		return false;
	}
	if (mine || limit == 0)
	{
		return true;
	}
	return taken < limit;
}

/// The Officer's cap (10.5): one for every per players on the side, at least one, at most most. per 0 or less: the list's own cap (-1).
stock St_OfficerLimit(players, per, most)
{
	if (per <= 0)
	{
		return -1;
	}
	new n = 0;
	while ((n + 1) * per <= players && n < most)
	{
		n++;
	}
	if (n < 1)
	{
		n = 1;
	}
	return n;
}

/*
 * Whether a changed kit goes on at once (10.1): only on a living player, at an Armory of his side, in the lobby (before the
 * match is in play), or within window milliseconds of his spawn (since: milliseconds since it, -1 unknown). Else at his next spawn.
 */
stock bool:St_KitApplyNow(bool:alive, bool:armory, bool:lobby, since, window)
{
	if (!alive)
	{
		return false;
	}
	if (armory || lobby)
	{
		return true;
	}
	return since >= 0 && since <= window;
}

#define ST_APPLY_LATER 0   // saved: it goes on at the next spawn (a note, never a refusal)
#define ST_APPLY_KIT   1   // the kit he carries is given again now
#define ST_APPLY_CLASS 2   // the class he picked goes on now, in place (never a kill or a respawn)

/*
 * What the Apply action (and an Armory) does for a player: picking a class or a kit is saved wherever he stands, alive or dead, and
 * the ARMORY is how it goes on at once. pending: he has picked a class he does not play yet; kitnow: St_KitApplyNow says a changed kit
 * goes on now. The dead have it at their next spawn; a picked class goes on only at an Armory (ST_APPLY_CLASS), else at the next
 * spawn; a kit of the class he plays goes on when St_KitApplyNow says so.
 */
stock St_ApplyKind(bool:alive, bool:armory, bool:pending, bool:kitnow)
{
	if (!alive)
	{
		return ST_APPLY_LATER;
	}
	if (pending)
	{
		return armory ? ST_APPLY_CLASS : ST_APPLY_LATER;
	}
	return kitnow ? ST_APPLY_KIT : ST_APPLY_LATER;
}

/// Of n spawn points, the usable one with the smallest dist (dist -1: unknown, taken last); -1 when none is usable.
stock St_NearestSpawn(n, const usable[], const dist[])
{
	new best = -1;
	for (new i = 0; i < n; i++)
	{
		if (!usable[i] || dist[i] < 0)
		{
			continue;
		}
		if (best < 0 || dist[i] < dist[best])
		{
			best = i;
		}
	}
	if (best >= 0)
	{
		return best;
	}
	for (new i = 0; i < n; i++)
	{
		if (usable[i])
		{
			return i;
		}
	}
	return -1;
}

/*
 * The spawn screen's default (11.3): the player's last pick (last, an index of the n points; -1 none) while it is usable, else
 * the usable point nearest the front (front[i]: its distance to the zone the commander marked, or to the nearest zone the side
 * does not hold; -1 when there is none). -1 when no point is usable: no barracks, respawn blocked.
 */
stock St_SpawnDefault(n, const usable[], const front[], last)
{
	if (last >= 0 && last < n && usable[last])
	{
		return last;
	}
	return St_NearestSpawn(n, usable, front);
}
