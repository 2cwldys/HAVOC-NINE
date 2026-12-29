/*
 * st_seats.inc -- STRATEGY: the rules of a vehicle's seats among people and bots (st_seats.amxx; docs\STRATEGY.txt 8.18). No natives
 * here, so tools\strategy\st_seats.test.mjs runs them as they are. ASCII only, explicit braces, no warnings. GPLv3.
 */
#if defined _st_seats_included
	#endinput
#endif
#define _st_seats_included

#define ST_SEATS_CALL_SECS   25   // a called bot that has not boarded by then gives up
#define ST_SEATS_HOLD_SECS   20   // a bot put out of a seat does not come back for this long
#define ST_SEATS_FIGHT_SECS  45   // passengers who got out of a person's vehicle are left to fight there for so long
#define ST_SEATS_MARK_SECS   15   // how long the arrow stands over a vehicle that wants a crew

/**
 * Whether the AI passengers of a vehicle a person is in get out by themselves: it has stood for two seconds (halves: half seconds) beside a place
 * worth fighting for, or with enemies near. Never in their own base; not again where the person ordered them in, until it has driven on (kept).
 */
stock bool:St_SeatsEmpty(halves, bool:place, foes, bool:home, bool:kept)
{
	return halves >= 4 && !home && !kept && (place || foes > 0);
}

/** Whether a zone is what a vehicle has come to: not its side's own, and it stands in it or a short walk before it. */
stock bool:St_SeatsZone(owner, side, dist, radius)
{
	return owner != side && dist <= radius + 1200;
}

/** Whether a person gives the passengers their orders: the wheel is his, or no person sits in a seat before his (persons: a bit a seat). */
stock bool:St_SeatsBoss(seat, persons)
{
	return seat == 1 || (seat > 1 && (persons & ((1 << (seat - 1)) - 1)) == 0);
}

/** Whether a person may take the seat a bot or soldier holds: the command truck's wheel is the commander's. */
stock bool:St_SeatMayTake(bool:on, bool:truck, seat, bool:commander)
{
	return on && seat >= 1 && !(truck && seat == 1 && !commander);
}

/**
 * The seat a person who just pressed E gets instead of the one he has (now; 0 none yet): the wheel when a bot holds it, else a gun a
 * bot holds when he has none. bots, guns: a bit a seat (bit 0 seat 1). wheel: whether he may drive it. Never a person's seat: those
 * are in neither mask. 0: he stays where he is. A flyer's stick is asked for (wheel false for one): its pilot may be over a roof.
 */
stock St_SeatBetter(seats, now, bots, guns, bool:wheel)
{
	if (now == 1)
	{
		return 0;
	}
	if (wheel && (bots & 1))
	{
		return 1;
	}
	if (now > 0 && (guns & (1 << (now - 1))))
	{
		return 0;
	}
	for (new s = 2; s <= seats; s++)
	{
		if (bots & guns & (1 << (s - 1)))
		{
			return s;
		}
	}
	return 0;
}

/** The seat a full vehicle gives a person up for (the bot in it gets out): its last bot passenger's, else its last bot gunner's, else the wheel. 0 none. */
stock St_SeatGivenUp(seats, bots, guns, bool:wheel)
{
	for (new s = seats; s >= 2; s--)
	{
		if (bots & ~guns & (1 << (s - 1)))
		{
			return s;
		}
	}
	for (new s = seats; s >= 2; s--)
	{
		if (bots & guns & (1 << (s - 1)))
		{
			return s;
		}
	}
	return (wheel && (bots & 1)) ? 1 : 0;
}

/** How many bots a call asks for: the free seats behind the wheel (the driver's stays the caller's or free for him). */
stock St_SeatsWanted(seats, crew)
{
	new n = 0;
	for (new s = 2; s <= seats; s++)
	{
		if (!(crew & (1 << (s - 1))))
		{
			n++;
		}
	}
	return n;
}

/** Whether a bot may be called: alive, of the side, in no vehicle, under no order, not held back, near enough. */
stock bool:St_SeatMayCome(bool:alive, bool:same_side, bool:seated, order, bool:held, dist, radius)
{
	return alive && same_side && !seated && !order && !held && dist <= radius;
}

/** Whether a called bot is let go: boarded and the caller has since left the vehicle, or not boarded and out of time or it drove off. */
stock bool:St_SeatLetGo(bool:boarded, bool:caller_was_in, bool:caller_in, secs, bool:drove_off)
{
	if (caller_was_in && !caller_in)
	{
		return true;
	}
	return !boarded && (secs >= ST_SEATS_CALL_SECS || drove_off);
}
