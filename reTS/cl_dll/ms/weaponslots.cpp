// ---- MS weapon slots: the engine's part ---------------------------------------------------------------------------------------------
// weaponslots.h is the outline; the message and the columns are weaponslots_calc.h. Here: the hook and the userinfo key.

#include "hud.h"
#include "cl_util.h"
#include "weaponslots.h"
#include "weaponslots_calc.h"
#include "../h9_sheen.h" // MSSlots op 3: what each player holds, for the rarity sheen

#include <stdio.h>

namespace
{
msslots::State s_state;
bool s_bInited = false;

int __MsgFunc_MSSlots(const char* pszName, int iSize, void* pbuf)
{
	(void)pszName;
	if (iSize > 0 && ((const unsigned char*)pbuf)[0] == 3)
		H9Sheen_Message(pbuf, iSize);
	else
		msslots::Decode((const unsigned char*)pbuf, iSize, s_state);
	return 1;
}
} // namespace

void MSSlots_Init()
{
	if (s_bInited)
		return;
	s_bInited = true;
	char want[8];
	snprintf(want, sizeof(want), "%d", msslots::PROTOCOL);
	CVAR_CREATE("_msslots", want, FCVAR_USERINFO); // the protocol of msscript's weapon slots this game reads (MSSlots); 0: the server sends none
	gEngfuncs.pfnHookUserMsg("MSSlots", __MsgFunc_MSSlots);
	s_state.Clear();
	H9Sheen_Init();
}

void MSSlots_VidInit()
{
	s_state.Clear();
	H9Sheen_VidInit();
}

int MSSlots_Column(int t, int tsColumn)
{
	return msslots::Column(s_state, t, tsColumn);
}

int MSSlots_Row(int t, int tsRow)
{
	return msslots::Row(s_state, t, tsRow);
}
