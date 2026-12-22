// ---- MS boss bar: the engine's part ------------------------------------------------------------------------------------------------
// bossbar.h is the outline; the message, the trail and the place are bossbar_calc.h. Here: the hook, and the drawing with FillRGBA
// and the HUD font in TS's HUD colour (as TS's melee bar, ts_hud.cpp TSHud_MeleeBar, and its boxes), the health in TS's red.

#include "hud.h"
#include "../h9_vidinit.h" // H9: a new size of the window is no new map
#include "cl_util.h"
#include "ts_hud.h"
#include "ms_charsel.h"
#include "bossbar.h"
#include "bossbar_calc.h"
#include "h9_windows.h" // where it lies among H9's windows

#include <stdio.h>
#include <string.h>

namespace
{
using namespace msboss;

State s_state;
cvar_t* s_cvInfo;
bool s_bInited = false;

float Now()
{
	return gEngfuncs.GetClientTime();
}

int __MsgFunc_MSBoss(const char* pszName, int iSize, void* pbuf)
{
	(void)pszName;
	Decode((const unsigned char*)pbuf, iSize, Now(), s_state);
	return 1;
}

void Fill(int x, int y, int w, int h, int r, int g, int b, int a)
{
	if (w > 0 && h > 0)
		FillRGBA(x, y, w, h, r, g, b, a);
}

int s_iWin = -1; // H9Win_Add

class CHudMSBoss : public CHudBase
{
public:
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool VidInit() override
	{
		s_state.Clear(); // a new map: the server shows the bar again when its player is in a boss's arena
		return true;
	}
	bool Draw(float flTime) override
	{
		(void)flTime;
		const float now = Now();
		if (!Visible(s_state, now) || gHUD.m_iIntermission || (gHUD.m_iHideHUDDisplay & HIDEHUD_ALL))
			return true;
		if (TSHud_NoHud() || MSCharSel_IsUp())
			return true;
		int hr, hg, hb;
		TSHud_Color(hr, hg, hb);
		const int wR = 0xc3, wG = 0x2d, wB = 0x2d; // TS's red
		Box name, bar;
		Layout(ScreenWidth, ScreenHeight, name, bar);
		const h9win::Box all = h9win::Around({name.x, name.y, name.w, name.h}, {bar.x, bar.y, bar.w, bar.h});
		int px = all.x, py = all.y;
		H9Win_Show(s_iWin, all.w, all.h, px, py);
		name.x += px - all.x;
		name.y += py - all.y;
		bar.x += px - all.x;
		bar.y += py - all.y;

		// the words: the name at the left, the phase after it, the percent at the right
		char right[16];
		snprintf(right, sizeof(right), "%d%%", Percent(s_state.health));
		const int rw = TSHud_StringWidth(right);
		const int rx = name.R() - rw;
		int x = TSHud_DrawString(name.x, name.y, rx - 8, s_state.name, hr, hg, hb);
		if (s_state.phase > 0)
		{
			char phase[24];
			snprintf(phase, sizeof(phase), "  Phase %d", s_state.phase);
			TSHud_DrawString(x, name.y, rx - 8, phase, hr / 2, hg / 2, hb / 2);
		}
		TSHud_DrawString(rx, name.y, name.R() + 1, right, hr, hg, hb);

		// the frame, as the melee bar's; the trail (the health just lost) in the HUD colour; the health in red
		Fill(bar.x, bar.y, bar.w, bar.h, hr, hg, hb, 0x1e);
		const int tw = FillWidth(bar, TrailAt(s_state, now));
		const int fw = FillWidth(bar, (float)s_state.health);
		Fill(bar.x + 2 + fw, bar.y + 2, tw - fw, bar.h - 4, hr, hg, hb, 0x90);
		Fill(bar.x + 2, bar.y + 2, fw, bar.h - 4, wR, wG, wB, 0xd0);
		return true;
	}
};
CHudMSBoss s_Hud;
} // namespace

void MSBossBar_Init()
{
	if (s_bInited)
		return;
	s_bInited = true;
	char want[8];
	snprintf(want, sizeof(want), "%d", PROTOCOL);
	s_cvInfo = CVAR_CREATE("_msboss", want, 0); // the protocol of msscript's boss bar this game reads (MSBoss); 0: the server sends none
	gEngfuncs.pfnHookUserMsg("MSBoss", __MsgFunc_MSBoss);
	s_state.Clear();
	s_iWin = H9Win_Add("boss", h9win::PART);
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}

void MSBossBar_VidInit()
{
	if (H9VidInit_Resize())
		return;
	s_Hud.VidInit();
}
