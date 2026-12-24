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
int s_iHeldWeapon = 0;    // MSSlots op 4: the TS weapon the item in the hands is held as (0: none), and the item's name
char s_szHeldName[48] = "";

// op 4: byte 4, byte the TS weapon, then the name, ended by a zero
void ReadHeld(const unsigned char* p, int size)
{
	s_iHeldWeapon = size >= 2 ? p[1] : 0;
	int n = 0;
	for (int i = 2; i < size && p[i] && n < (int)sizeof(s_szHeldName) - 1; i++)
		s_szHeldName[n++] = (p[i] >= 32 && p[i] < 127) ? (char)p[i] : '?';
	s_szHeldName[n] = 0;
	if (!n)
		s_iHeldWeapon = 0;
}

int __MsgFunc_MSSlots(const char* pszName, int iSize, void* pbuf)
{
	(void)pszName;
	if (iSize > 0 && ((const unsigned char*)pbuf)[0] == 3)
		H9Sheen_Message(pbuf, iSize);
	else if (iSize > 0 && ((const unsigned char*)pbuf)[0] == 4)
		ReadHeld((const unsigned char*)pbuf, iSize);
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
	CVAR_CREATE("_msslots", want, 0); // the protocol of msscript's weapon slots this game reads (MSSlots); 0: the server sends none
	gEngfuncs.pfnHookUserMsg("MSSlots", __MsgFunc_MSSlots);
	s_state.Clear();
	H9Sheen_Init();
}

void MSSlots_VidInit()
{
	s_state.Clear();
	s_iHeldWeapon = 0;
	s_szHeldName[0] = 0;
	H9Sheen_VidInit();
}

bool MSSlots_On()
{
	return s_state.on;
}

int MSSlots_Column(int t, int tsColumn)
{
	return msslots::Column(s_state, t, tsColumn);
}

const char* MSSlots_HeldName(int t)
{
	return t > 0 && t == s_iHeldWeapon && s_szHeldName[0] ? s_szHeldName : nullptr;
}

int MSSlots_Row(int t, int tsRow)
{
	return msslots::Row(s_state, t, tsRow);
}
