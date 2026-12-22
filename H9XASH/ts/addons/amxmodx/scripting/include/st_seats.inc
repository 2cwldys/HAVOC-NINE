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
#define ST_SEATS_MARK_SECS   15   // how long the arrow stands over a vehicle that wants a crew

/** Whether a person may take the seat a bot or soldier holds: the command truck's wheel is the commander's. */
stock bool:St_SeatMayTake(bool:on, bool:truck, seat, bool:commander)
{
	return on && seat >= 1 && !(truck && seat == 1 && !commander);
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
