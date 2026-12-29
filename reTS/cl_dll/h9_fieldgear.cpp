// H9 Strategy: its own frag, sword and knife (weapons 24, 34, 25) under their own names and with their own pictures. h9_fieldgear.h is the
// outline. Which look the map has is the server's to say (h9_fieldgear, dlls/h9_sentrykit.cpp): it precached either our models or TS's.

#include "hud.h"
#include "cl_util.h"
#include "event_api.h"
#include "ts_weapon_info.h"
#include "h9_fieldgear.h"
#include "h9_strategy_hud.h" // H9Strategy_OnMap

#include <string.h>

bool H9FieldGear_Here()
{
	static float s_next;
	static bool s_here;
	const float now = gEngfuncs.GetClientTime();
	if (now >= s_next || s_next - now > 2)
	{
		s_next = now + 1; // the list of models is read once a second, not for every weapon drawn
		s_here = H9Strategy_OnMap() && gEngfuncs.pEventAPI->EV_FindModelIndex("models/h9/w_frag.mdl") > 0;
	}
	return s_here;
}

const char* H9FieldGear_Name(int weapon)
{
	if ((weapon != TSW_M61 && weapon != TSW_KATANA && weapon != TSW_KNIFE) || !H9FieldGear_Here())
		return nullptr;
	return weapon == TSW_M61 ? "Frag Grenade" : weapon == TSW_KATANA ? "Field Saber" : "Trench Knife";
}

int H9FieldGear_ByKill(const char* name)
{
	if (!name || !name[0])
		return -1;
	if (0 == strncmp(name, "Throwing ", 9))
		name += 9;
	size_t n = strlen(name);
	if (n > 6 && 0 == strcmp(name + n - 6, " Stock")) // a blow with it
		n -= 6;
	for (int t = 1; t < TSW_COUNT; t++)
	{
		const char* own = H9FieldGear_Name(t);
		const char* w = own ? own : get_weapon_info((tsweapon_t)t)->pszName;
		if (w && strlen(w) == n && 0 == strncmp(w, name, n))
			return t;
	}
	return -1;
}
