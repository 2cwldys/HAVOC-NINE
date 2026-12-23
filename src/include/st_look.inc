/*
 * st_look.inc -- how a side looks on the join team cards (H9StRadar LOOK, st_radar.sma): the rules with nothing of the game in them
 * (tools\strategy\st_look.test.mjs runs them).
 */
#if defined _st_look_included
	#endinput
#endif
#define _st_look_included

/// A name that may go to the client as a file's: letters, digits, _ and -, 1 to most of them. So no path and no "..".
stock bool:St_PlainName(const s[], most)
{
	new n = 0;
	for (; s[n]; n++)
	{
		new c = s[n];
		if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
		{
			return false;
		}
	}
	return n > 0 && n <= most;
}

/// Whether a game reads LOOK: _h9st "12" and a third digit of 3 or more.
stock bool:St_ReadsLook(const info[])
{
	return info[0] == '1' && info[1] == '2' && info[2] >= '3';
}

/// Whether a game reads version 2 of the feed (three or four sides): _h9st "12" and a third digit of 4 or more.
stock bool:St_ReadsV2(const info[])
{
	return St_ReadsLook(info) && info[2] >= '4';
}
