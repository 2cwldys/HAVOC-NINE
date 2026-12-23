// ---- H9 minimized windows: the tabs at the top in the new look (cl_h9_arp_ui 1) ------------------------------------------------------------
// The same tabs h9_minimize.cpp draws, at the places h9min::TabLayout gives them: one for each minimized window, the oldest first, each as wide as
// its title up to a fifth of the screen, and after them the key that brings the newest back while there is no cursor.
// Pure: no engine in it (tests\render_arpshop_v2.cpp draws it).
#pragma once

#include "h9_minimize_calc.h"
#include "h9_arpkit_v2.h"

namespace h9min
{
inline float TabScale(int sw, int sh)
{
	const float a = sh / 1080.0f, b = sw / 1440.0f, k = a < b ? a : b;
	const float least = sh >= 700 ? 0.78f : 0.62f; // their letters are read at a glance
	return k < least ? least : k;
}

// title[i]: the windows' titles; hint: the words after the tabs, "" for none; mx, my: the cursor, -1 for none. out[] gets the places, for the clicks.
// Returns how many tabs fit.
inline int DrawTabsNew(cmdui::Ui& u, const char* const* title, int n, const char* hint, int mx, int my, Rect* out)
{
	const int sw = u.G().Width();
	u.ScaleTo(TabScale(sw, u.G().Height()));
	arpkit::ArpKit kit(u);
	char t[MAX][TITLE_LEN];
	int want[MAX];
	n = n < MAX ? n : MAX;
	for (int i = 0; i < n; i++)
	{
		CopyText(t[i], TITLE_LEN, title[i]);
		for (char* p = t[i]; *p; p++)
			*p = (char)toupper((unsigned char)*p);
		want[i] = u.TextW(t[i], cmdui::F_DISPLAY, kit.P(14, 9), 1.2f) + u.Si(50);
	}
	const int hintW = hint[0] ? u.TextW(hint, cmdui::F_BODY, kit.P(17)) + u.Si(12) : 0;
	int hidden = 0;
	Rect hr;
	const int fit = TabLayout(sw, 2, u.Si(30), want, n, u.Si(56), sw / 5, u.Si(6), 8, hintW, out, &hidden, &hr);
	for (int i = 0; i < fit; i++)
	{
		const Rect& r = out[i];
		kit.Tab((float)r.x, (float)r.y, (float)r.w, (float)r.h, t[i], mx >= r.x && mx < r.x + r.w && my >= r.y && my < r.y + r.h);
	}
	if (hr.w > 0)
		kit.Word(hr.x + u.S(8), hr.y + hr.h / 2.0f + 1, hint, cmdui::F_BODY, kit.P(17), cmdui::MUTED);
	return fit;
}
} // namespace h9min
