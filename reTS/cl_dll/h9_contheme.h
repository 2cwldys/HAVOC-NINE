// ---- The chat line's colour follows the panels' (cl_h9_vgui_r, _g, _b) -----------------------------------------------------------------
// The say: line a player types in at the lower left, the chat's words over it and the console are drawn in the engine's con_color. H9's is
// its purple, 190 140 255 (CON_H9), and only the cvar reaches the line the engine draws. So while con_color is H9's own it is moved to the
// player's colour of the panels as every purple of the panels is (h9_theme_math.h: the hue and the saturation, not the lightness, so it
// stays readable). Any other con_color is the player's own and is left alone.
//
// con_color is saved, so a moved one is in config.cfg at the next start. It is H9's own when it is the purple, what this made last, or
// what the colour of the panels makes of the purple now (the two are saved together).
//
// No engine here: tests\test_contheme.cpp builds this file alone; h9_theme.h (ConsoleFrame) applies it.
#pragma once

#include "h9_customvgui_rules.h"
#include "h9_theme_math.h"

#include <stdio.h>
#include <string.h>

namespace h9theme
{
struct ConsoleColour
{
	char made[16] = ""; // the moved purple this set last, or found saved

	// con_color is `have`; r, g, b is the player's colour of the panels, `stock` h9_customvgui 0 (the engine's own colour then).
	// What con_color is to be, or nullptr where it stays. The text is good until the next call.
	const char* Next(const char* have, bool stock, int r, int g, int b)
	{
		using namespace h9customvgui;
		int cr = 190, cg = 140, cb = 255; // CON_H9
		Move(ShiftFor(r, g, b), cr, cg, cb);
		char want[16];
		snprintf(want, sizeof(want), "%d %d %d", ClampInt(cr, 0, 255), ClampInt(cg, 0, 255), ClampInt(cb, 0, 255));

		const bool there = SameColour(have, want);
		if (!there && !SameColour(have, CON_H9) && !(made[0] && SameColour(have, made)))
		{
			made[0] = 0; // the player's own; what was made before is no longer H9's if he names it again
			return nullptr;
		}
		if (stock)
		{
			made[0] = 0;
			return CON_STOCK;
		}
		memcpy(made, want, sizeof(made));
		return there ? nullptr : made;
	}
};
} // namespace h9theme
