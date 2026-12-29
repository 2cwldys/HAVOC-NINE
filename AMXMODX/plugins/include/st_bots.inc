/*
 * st_bots.inc -- the rules of st_bots.sma with nothing of the game in them, so tools\strategy\st_bots.test.mjs can run them.
 */
#if defined _st_bots_included
	#endinput
#endif
#define _st_bots_included

/// Bots wanted: "want" at most, "free" slots kept empty beside the people, never below 0 nor above 64.
stock St_BotTarget(want, slots, free, people)
{
	new keep = free;
	if (keep < 0)
	{
		keep = 0;
	}
	new room = slots - keep - people;
	new target = want;
	if (room < target)
	{
		target = room;
	}
	if (target > 64)
	{
		target = 64;
	}
	if (target < 0)
	{
		target = 0;
	}
	return target;
}

/// One second of a match nobody is there to play: the seconds it has been so, 0 while somebody is (or no match runs, or an AI
/// against AI test does, or after is 0: never). The match is cancelled when this reaches after.
stock St_EmptyStep(waited, running, people, testing, after)
{
	if (running == 0 || people > 0 || testing != 0 || after <= 0)
	{
		return 0;
	}
	return waited + 1;
}

// THE BOTS' CLASSES (st_bot_classes, docs\STRATEGY.txt 10.5), tsm_class1 to 8: Assault, Combat Engineer, Marksman, Heavy, Breacher, Medic,
// Officer, Recon.
#define ST_BC_COUNT 8

/// A class's share of a side's bots in percent; the Assault takes whoever is left, the Officer is left to people.
stock St_BotClassShare(cls)
{
	if (cls == 2)
	{
		return 18;   // Combat Engineers: builders, vehicle crews, repairs
	}
	if (cls == 4 || cls == 5 || cls == 6)
	{
		return 11;   // Heavies, Breachers (demolition charges), Medics
	}
	if (cls == 3 || cls == 8)
	{
		return 5;    // Marksmen, Recon
	}
	return 0;
}

/// How many of a side's bots should play a class. cap: the class's limit (0 none, below 0 not played); people: on the side; held: people
/// who play it. While people are on the side one place of a capped class stays open for them beside those they hold.
stock St_BotClassWant(cls, bots, cap, people, held)
{
	return St_BotClassWantLean(cls, bots, cap, people, held, 0);
}

/// What a class's share grows by, in percent, for what an AI-led side has met lately (st_ai_classes): Heavies, whose launchers hurt tanks and
/// buildings, against armour; Breachers while it attacks a building; Medics and Marksmen against many men on foot. The Assaults are fewer for it.
stock St_BotClassLean(cls, armour, foot, siege)
{
	if (cls == 4)
	{
		new tanks = armour > 4 ? 4 : armour;
		return tanks * 5 + (siege > 0 ? 2 : 0);   // 5: with 24 bots, one more Heavy for each
	}
	if (cls == 5)
	{
		return siege > 0 ? 5 : 0;
	}
	if (cls == 6)
	{
		return foot >= 8 ? 3 : 0;
	}
	if (cls == 3)
	{
		return (foot >= 8 && armour == 0) ? 3 : 0;
	}
	return 0;
}

/// St_BotClassWant with a share grown by lean percent.
stock St_BotClassWantLean(cls, bots, cap, people, held, lean)
{
	new more = (bots < 16 && lean > 11) ? 11 : lean;
	new share = St_BotClassShare(cls) + (bots >= 8 ? more : 0);   // a few bots: the plain mix, or rounding leaves no Assault
	new want = (bots * share + 50) / 100;
	if (cap < 0)
	{
		return 0;
	}
	if (cap > 0)
	{
		new room = cap - held;
		if (people > 0)
		{
			room--;
		}
		if (want > room)
		{
			want = room;
		}
	}
	if (want < 0)
	{
		want = 0;
	}
	return want;
}

/// The k-th class filled (0 first): Engineer, Medic, Heavy, Breacher, Marksman, Recon; 0 past the last.
stock St_BotClassOrder(k)
{
	if (k == 0)
	{
		return 2;
	}
	if (k == 1)
	{
		return 6;
	}
	if (k == 2)
	{
		return 4;
	}
	if (k == 3)
	{
		return 5;
	}
	if (k == 4)
	{
		return 3;
	}
	if (k == 5)
	{
		return 8;
	}
	return 0;
}

/// The class a bot of class cls should play next: its own while the side does not have too many of it, else (or for an Assault, or a bot
/// with none) the first class in the order that is short, else the Assault. have and want: by class, this side's bots (it included).
stock St_BotClassNext(cls, have[], want[])
{
	if (cls >= 2 && cls <= ST_BC_COUNT && have[cls] <= want[cls])
	{
		return cls;
	}
	for (new k = 0; k < 6; k++)
	{
		new c = St_BotClassOrder(k);
		if (c != cls && have[c] < want[c])
		{
			return c;
		}
	}
	return 1;
}

// THE BOTS' KITS (st_bots.sma, bot_kits). What a second's look at a living bot asks for.
#define ST_BK_WAIT 0      // too early: the game or the match mode may still be arming it
#define ST_BK_FINE 1
#define ST_BK_GIVE 2      // armed with its kit where it stands
#define ST_BK_TIDY 3      // the guns that are not its kit's taken off

/// seen: this life's first look is done; armed: the match mode (or this plugin) has armed it this life; since: tenths of a second since that,
/// or since it stood up; cls and as: its class and the one it was armed as; extra and missing: weapons against its kit (st_kit_look).
/// A gun that goes missing later was knocked out of its hands: that is play, not a fault.
stock St_BotKitDo(seen, armed, since, cls, as, extra, missing)
{
	if (seen == 0)
	{
		if (since < 10 || (armed != 0 && since < 30))
		{
			return ST_BK_WAIT;
		}
		if (armed == 0 || missing != 0 || cls != as)
		{
			return ST_BK_GIVE;
		}
	}
	else if (cls != as)
	{
		return ST_BK_GIVE;
	}
	if (extra != 0)
	{
		return ST_BK_TIDY;
	}
	return ST_BK_FINE;
}

/// How readily a bot is taken out (the highest goes): on no side first, then the bigger side's, then on foot, then dead.
stock St_BotLeaveScore(side, mine, other, aboard, alive)
{
	new score = 0;
	if (!St_IsSide(side))
	{
		score = 1000;
	}
	else if (mine >= other)
	{
		score = 100;
	}
	if (aboard == 0)
	{
		score += 10;
	}
	if (alive == 0)
	{
		score += 1;
	}
	return score;
}
