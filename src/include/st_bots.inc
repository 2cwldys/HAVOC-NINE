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

/// How readily a bot is taken out (the highest goes): on no side first, then the bigger side's, then on foot, then dead.
stock St_BotLeaveScore(side, mine, other, aboard, alive)
{
	new score = 0;
	if (side != 1 && side != 2)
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
