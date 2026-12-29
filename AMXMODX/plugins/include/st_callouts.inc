/*
 * st_callouts.inc -- STRATEGY: the side's voice on the radio (docs\STRATEGY.txt 15.12). The events, how often each may be said, how long
 * one may wait for its turn, and st_callouts.amxx's native. Tested by tools\strategy\st_callouts.test.mjs; client.dll's h9_callouts.cpp
 * has the same numbers and tools\strategy\radio_lines.py makes the lines. ASCII only, explicit braces, no warnings. GPLv3.
 */
#if defined _st_callouts_included
	#endinput
#endif
#define _st_callouts_included

#define ST_CO_OP       19   // H9StNote's op: byte voice (1 or 2), byte event, byte letter (1 = A; 0 none)

// The events, the more important first: of those that wait, the smallest number is said next.
#define ST_CO_VICTORY  1
#define ST_CO_DEFEAT   2
#define ST_CO_EDGE     3    // our base is nearly lost (its truck gone, or its last barracks)
#define ST_CO_BASE     4    // our base is under attack
#define ST_CO_LOST     5    // a zone was ours and is not (with its letter)
#define ST_CO_LOW      6    // our tickets run out
#define ST_CO_ARMOUR   7    // an enemy's armour the side sees, near him
#define ST_CO_TAKEN    8    // a zone is ours (with its letter)
#define ST_CO_FOELOW   9    // an enemy's tickets run out
#define ST_CO_EVENTS   9

/** Seconds before the same person hears the same event again. */
stock St_CoGap(event)
{
	switch (event)
	{
		case ST_CO_LOST, ST_CO_TAKEN: { return 5; }
		case ST_CO_BASE: { return 60; }
		case ST_CO_ARMOUR: { return 90; }
		case ST_CO_EDGE: { return 150; }
		case ST_CO_LOW, ST_CO_FOELOW: { return 600; }
	}
	return 30;
}

/** Seconds an event is still news while another is being said. */
stock St_CoKeep(event)
{
	switch (event)
	{
		case ST_CO_ARMOUR: { return 4; }
		case ST_CO_LOST, ST_CO_TAKEN, ST_CO_BASE: { return 9; }
	}
	return 25;
}

/** Tenths of a second the radio is his after an event, the pause after the words with it. */
stock St_CoLength(event)
{
	switch (event)
	{
		case ST_CO_LOST, ST_CO_TAKEN: { return 35; }
	}
	return 55;
}

/** Whether a side's tickets are low: a fifth of what it began with, 5 of them at the least. */
stock bool:St_CoLow(now, start)
{
	return start > 0 && now * 5 <= start && start >= 5;
}

/** The voice of a side: 1 and 3 the man's, 2 and 4 the woman's. */
stock St_CoVoice(side)
{
	return 2 - (side & 1);
}

/**
 * Says an event (ST_CO_*) on the radio of `to`: a player's id, ST_TO_SIDE(side) or ST_TO_ALL, in his own side's voice. letter: a zone's, 'A'
 * to 'Z', 0 none. An event that is said too often is left out by itself (St_CoGap), so call it whenever it is so. Returns how many will hear
 * it. st_callouts.amxx has it: give the calling plugin a native filter, as for the core's.
 */
native st_callout(to, event, letter = 0);
