// ---- H9 Spice rage: the engine's part ----------------------------------------------------------------------------------------------
// h9_rage.h is the outline; the message, the build in, the hold, the throb, the fade and the flicker are h9_rage_calc.h. Here: the hook,
// the cvars, the test command, and the fill over the view (FillRGBABlend, as the sandstorm's haze; an engine without it adds the red).

#include "hud.h"
#include "h9_vidinit.h" // H9: a new size of the window is no new map
#include "cl_util.h"
#include "h9_rage.h"
#include "h9_rage_calc.h"

#include <stdlib.h>
#include <string.h>

namespace
{
using namespace h9rage;

Rage s_rage;
cvar_t* s_cvLevel = nullptr;
bool s_bInited = false;

float Now()
{
	return (float)gEngfuncs.GetClientTime();
}

int __MsgFunc_H9Rage(const char* pszName, int iSize, void* pbuf)
{
	(void)pszName;
	Msg m;
	if (Decode((const unsigned char*)pbuf, iSize, m))
		Apply(s_rage, m, Now());
	return 1;
}

// cl_h9_rage_test <seconds>: a dose of that length (20 when none) at the server's usual strength; cl_h9_rage_test fit: a flicker;
// cl_h9_rage_test 0: it fades out now
void CmdTest()
{
	const char* arg = gEngfuncs.Cmd_Argc() > 1 ? gEngfuncs.Cmd_Argv(1) : nullptr;
	const float now = Now();
	if (arg != nullptr && strcmp(arg, "fit") == 0)
	{
		Fit(s_rage, now, 1.2f, 110);
		return;
	}
	const float seconds = arg != nullptr ? (float)atof(arg) : 20.0f;
	if (seconds <= 0.0f)
		End(s_rage, now, 0.0f);
	else
		Dose(s_rage, now, seconds, 70);
}
} // namespace

void H9Rage_Init()
{
	if (s_bInited)
		return;
	s_bInited = true;
	s_rage.Clear();
	s_cvLevel = CVAR_CREATE("cl_h9_rage", "1", FCVAR_ARCHIVE); // how strong Spice's red rage haze and the withdrawal's flicker are for you: 1 full, 0 off, between them fainter
	CVAR_CREATE("_h9rage", "1", 0);			  // the server sends H9Rage only to a game that says it knows it
	gEngfuncs.pfnAddCommand("cl_h9_rage_test", CmdTest);
	gEngfuncs.pfnHookUserMsg("H9Rage", __MsgFunc_H9Rage);
}

void H9Rage_VidInit()
{
	if (H9VidInit_Resize())
		return;
	s_rage.Clear();
}

void H9Rage_DrawScreen()
{
	const float now = Now();
	if (!Showing(s_rage, now))
		return;
	const int a = Alpha(s_rage, now, s_cvLevel != nullptr ? s_cvLevel->value : 1.0f);
	if (a <= 0)
		return;
	if (gEngfuncs.pfnFillRGBABlend != nullptr)
		gEngfuncs.pfnFillRGBABlend(0, 0, ScreenWidth, ScreenHeight, RED_R, RED_G, RED_B, a);
	else
		FillRGBA(0, 0, ScreenWidth, ScreenHeight, RED_R, RED_G, RED_B, a / 2); // additive: half as much
}
