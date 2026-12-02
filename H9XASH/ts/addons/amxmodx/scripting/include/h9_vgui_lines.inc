/*
 * h9_vgui_lines.inc -- an H9 VGUI notice whose lines carry colours of their own, built on h9_vgui.inc (docs\H9_VGUI.txt, 4b: NOTICE).
 *
 * Only a plugin that sends such a notice includes it (Apollo RP's ARP_SiegeAlarm, the siege's banner). It is a file of its own so that
 * h9_vgui.inc, which every panel plugin compiles against, stays as it is.
 */

#if defined _h9_vgui_lines_included
	#endinput
#endif
#define _h9_vgui_lines_included

#include <h9_vgui>

#define H9VGUI_LINE_COLOURS 8   // lines of a NOTICE or a STATUS that may carry a colour of their own (h9vgui_notice_lines, h9vgui_status_lines)

/// A status (h9vgui_status: it stays in its slot until another replaces it or an empty text clears it) whose lines have colours of their
/// own, as h9vgui_notice_lines gives them: a byte n after the status's fields, then n times r, g, b. For one player of protocol 2 or later;
/// false for any other, who is sent nothing.
stock bool:h9vgui_status_lines(id, const slot[], style, const text[], r, g, b, const line_rgb[][3], n, clock = -1)
{
	if (h9vgui_protocol(id) < H9VGUI_STATUS_PROTOCOL)
	{
		return false;
	}
	new lines = clamp(n, 0, H9VGUI_LINE_COLOURS);
	new room = H9VGUI_MSG_MAX - (1 + strlen(slot) + 1 + 1 + 3 + 2) - 1 - (1 + 3 * lines);
	new cut[192];
	copy(cut, min(charsmax(cut), max(1, room)), text);
	h9vgui_begin(id, H9V_OP_STATUS);
	write_string(slot);
	write_byte(style);
	write_byte(r);
	write_byte(g);
	write_byte(b);
	write_short(clamp(clock, -1, 32767));
	write_string(cut);
	write_byte(lines);
	for (new l = 0; l < lines; l++)
	{
		write_byte(clamp(line_rgb[l][0], 0, 255));
		write_byte(clamp(line_rgb[l][1], 0, 255));
		write_byte(clamp(line_rgb[l][2], 0, 255));
	}
	message_end();
	return true;
}

/// A notice whose lines have colours of their own, in one box: line i of the text (the lines split at ^n) in line_rgb[i], the lines past n
/// in r g b; n is 0 to H9VGUI_LINE_COLOURS. The colours follow the notice's other fields in the message: a byte n, then n times r, g, b. A game
/// that does not read them stops at the text and draws every line in r g b. To any other player, the hudmessage of h9vgui_notice in r g b.
stock h9vgui_notice_lines(id, const slot[], style, const text[], Float:hold, Float:fade, r, g, b, const line_rgb[][3], n, Float:x = -1.0, Float:y = -1.0, channel = -1)
{
	new first = id, last = id;
	if (id == 0)
	{
		first = 1;
		last = min(get_maxplayers(), MAX_PLAYERS);
	}
	new lines = clamp(n, 0, H9VGUI_LINE_COLOURS);
	// The text, cut to what one message can carry beside the rest of the notice and its colours.
	new room = H9VGUI_MSG_MAX - (1 + strlen(slot) + 1 + 12) - 1 - (1 + 3 * lines);
	new cut[192];
	copy(cut, min(charsmax(cut), max(1, room)), text);
	for (new i = first; i <= last; i++)
	{
		if (!is_user_connected(i) || is_user_bot(i))
		{
			continue;
		}
		if (h9vgui_supported(i))
		{
			h9vgui_begin(i, H9V_OP_NOTICE);
			write_string(slot);
			write_byte(style);
			write_byte(y >= 0.38 ? H9V_C : H9V_T);
			write_short(y >= 0.0 ? floatround(y * 1000.0) : -1);
			write_byte(r);
			write_byte(g);
			write_byte(b);
			write_byte(clamp(floatround(hold * 10.0), 0, 250));
			write_byte(clamp(floatround(fade * 10.0), 0, 250));
			write_short(-1);
			write_string(cut);
			write_byte(lines);
			for (new l = 0; l < lines; l++)
			{
				write_byte(clamp(line_rgb[l][0], 0, 255));
				write_byte(clamp(line_rgb[l][1], 0, 255));
				write_byte(clamp(line_rgb[l][2], 0, 255));
			}
			message_end();
		}
		else
		{
			set_hudmessage(r, g, b, x, y, 0, 0.0, hold, 0.0, fade, channel);
			show_hudmessage(i, "%s", text);
		}
	}
}
