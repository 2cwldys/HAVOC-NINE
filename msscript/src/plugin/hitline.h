// msscript: the sentence of the player's own hits on one monster over a short window (eventlog.cpp sums them), with no engine:
//   "You hit the Robot Grunt for 6.8 ballistic damage."
//   "You critically hit the Robot Grunt for 12 ballistic damage."
//   "You hit the Robot Grunt 6 times for 41 shock damage."
//   "You hit the Robot Grunt 6 times for 41 ballistic damage, 2 of them critical."
//   "You hit the Robot Grunt twice for 30 ballistic damage, both of them critical."
//   "You hit the Robot Grunt 4 times for 27 ballistic damage, one of them critical, and miss twice."
//   "You hit the Robot Grunt 4 times for 27 ballistic damage and miss twice."
//   "You miss the Robot Grunt 3 times."
// The name comes as the scripts give it ("a Robot Grunt"): its "a" or "an" becomes "the" (the player has been at it); a name
// with no article (a boss's) stays. Word is the damage's word for the player (MSDamageWord), "" for none. Crits: how many
// of the hits were critical (hitmath.h). selftest.h checks every form.
#pragma once

#include <stdio.h>
#include <string.h>

static void MSHitLine_Times(int n, char *Out, int Size)
{
	if (n == 1)
		snprintf(Out, Size, "once");
	else if (n == 2)
		snprintf(Out, Size, "twice");
	else
		snprintf(Out, Size, "%d times", n);
}

static int MSHitLine(const char *pszName, int Hits, int Misses, int Crits, float Damage, const char *pszWord, char *Out, int Size)
{
	if (!Out || Size <= 0)
		return 0;
	Out[0] = 0;
	if (Hits <= 0 && Misses <= 0)
		return 0;
	const char *Name = pszName ? pszName : "";
	char The[80];
	if (!strncmp(Name, "a ", 2))
		snprintf(The, sizeof(The), "the %s", Name + 2);
	else if (!strncmp(Name, "an ", 3))
		snprintf(The, sizeof(The), "the %s", Name + 3);
	else
		snprintf(The, sizeof(The), "%s", Name);
	char Count[24], Missed[24], Amount[24], Critical[40];
	if (Hits <= 0)
	{
		if (Misses == 1)
			return snprintf(Out, Size, "You miss %s.", The);
		MSHitLine_Times(Misses, Missed, sizeof(Missed));
		return snprintf(Out, Size, "You miss %s %s.", The, Missed);
	}
	if (Crits > Hits)
		Crits = Hits;
	Count[0] = 0;
	if (Hits > 1)
	{
		char t[24];
		MSHitLine_Times(Hits, t, sizeof(t));
		snprintf(Count, sizeof(Count), " %s", t);
	}
	if (Damage >= 10)
		snprintf(Amount, sizeof(Amount), "%.0f", Damage);
	else
		snprintf(Amount, sizeof(Amount), "%.1f", Damage);
	const char *Word = pszWord ? pszWord : "";
	// one hit, critical: the verb says it; several: a clause after the damage
	const char *Verb = Hits == 1 && Crits > 0 ? "critically hit" : "hit";
	Critical[0] = 0;
	if (Hits > 1 && Crits > 0)
	{
		if (Crits == Hits)
			snprintf(Critical, sizeof(Critical), ", %s of them critical", Hits == 2 ? "both" : "all");
		else if (Crits == 1)
			snprintf(Critical, sizeof(Critical), ", one of them critical");
		else
			snprintf(Critical, sizeof(Critical), ", %d of them critical", Crits);
	}
	if (Misses > 0)
	{
		MSHitLine_Times(Misses, Missed, sizeof(Missed));
		return snprintf(Out, Size, "You %s %s%s for %s%s%s damage%s%s and miss %s.", Verb, The, Count, Amount, Word[0] ? " " : "", Word, Critical,
			Critical[0] ? "," : "", Missed);
	}
	return snprintf(Out, Size, "You %s %s%s for %s%s%s damage%s.", Verb, The, Count, Amount, Word[0] ? " " : "", Word, Critical);
}
