// ---- MS shield bar: the engine's part ----------------------------------------------------------------------------------------------
// shieldbar.h is the outline; the message, the recharge's clock, the flashes and the place are shieldbar_calc.h. Here: the hook, and
// the drawing with FillRGBA beside TS's own health box (ts_status.cpp), hidden whenever that box is. The feedback cues too: the
// sounds (a crackle at a hit, a hum as it comes back, a click when full) played by the engine to this player alone, and the screen's
// edges (a blue-white flash at the break, a slow dark red pulse while the shield is empty and the health low).

#include "hud.h"
#include "../h9_vidinit.h" // H9: a new size of the window is no new map
#include "cl_util.h"
#include "ts_hud.h"
#include "ms_charsel.h"
#include "shieldbar.h"
#include "shieldbar_calc.h"
#include "h9_windows.h" // where it lies among H9's windows

#include <stdio.h>
#include <string.h>
#include "../h9_sthud.h" // H9StHud_StoryEdges, H9StHud_OverVitals

namespace
{
using namespace msshield;

State s_state;
Cues s_cues;
cvar_t* s_cvInfo;
bool s_bInited = false;

float Now()
{
	return gEngfuncs.GetClientTime();
}

int __MsgFunc_MSShield(const char* pszName, int iSize, void* pbuf)
{
	(void)pszName;
	Decode((const unsigned char*)pbuf, iSize, Now(), s_state);
	return 1;
}

void Fill(int x, int y, int w, int h, const Colour& c)
{
	if (w > 0 && h > 0 && c.a > 0)
		FillRGBA(x, y, w, h, c.r, c.g, c.b, c.a);
}

// The edge frame at a strength: bands from the edge inwards, fainter each. Blended when asked and the engine can (the dark red
// would only lighten the picture where the colour is added); else added, as the bar is
void Edges(const Colour& c, float strength, bool blend)
{
	for (int i = 0; i < EDGE_BANDS; i++)
	{
		const int a = EdgeAlpha(c.a, strength, i);
		Box b[4];
		if (a <= 0 || !EdgeBand(ScreenWidth, ScreenHeight, i, b))
			break;
		for (const Box& r : b)
		{
			if (blend && gEngfuncs.pfnFillRGBABlend)
				gEngfuncs.pfnFillRGBABlend(r.x, r.y, r.w, r.h, c.r, c.g, c.b, a);
			else
				FillRGBA(r.x, r.y, r.w, r.h, blend ? c.r + 80 : c.r, c.g, c.b, a); // added: a red bright enough to show
		}
	}
}

int s_iWin = -1; // H9Win_Add

class CHudMSShield : public CHudBase
{
public:
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool VidInit() override
	{
		s_state.Clear(); // a new map: the server shows the bar again once the player lives there
		s_cues.Clear();
		return true;
	}
	// Every frame, drawn or not: the cues' sounds, to this player alone (the engine's local play)
	void Think() override
	{
		const int cues = StepCues(s_state, s_cues, Now());
		if (cues & CUE_CRACKLE)
			PlaySound(SND_HIT[gEngfuncs.pfnRandomLong(0, CRACKLES - 1)], CUE_VOLUME);
		if (cues & CUE_HUM)
			PlaySound(SND_RECHARGE, CUE_VOLUME);
		if (cues & CUE_FULL)
			PlaySound(SND_FULL, CUE_VOLUME);
	}
	bool Draw(float flTime) override
	{
		(void)flTime;
		const float now = Now();
		if (!Visible(s_state, now) || gHUD.m_iIntermission || (gHUD.m_iHideHUDDisplay & (HIDEHUD_HEALTH | HIDEHUD_ALL)))
			return true;
		// where TS draws no health box, no shield either
		if (TSHud_NoHud() || TSHud_PlayerPartsHidden() || TSHud_RealHud() || MSCharSel_IsUp())
			return true;
		// the screen's edges first, under the bar: the low-health warning, then the break's flash
		const float low = LowHealth(s_state, g_iTSHealth, now);
		if (low > 0)
			Edges(EDGE_LOW, low, true);
		const float flash = EdgeFlash(s_state, now);
		if (flash > 0)
			Edges(EDGE_BREAK, flash, false);
		int hr, hg, hb;
		TSHud_Color(hr, hg, hb);
		Box bar;
		Layout(ScreenWidth, ScreenHeight, gHUD.m_iTeamplay != 0, bar);
		H9StHud_OverVitals(bar.x, bar.y, bar.w, bar.h);
		H9Win_Show(s_iWin, bar.w, bar.h, bar.x, bar.y);
		Fill(bar.x, bar.y, bar.w, bar.h, FrameColour(s_state, now, hr, hg, hb));
		Fill(bar.x + 1, bar.y + 1, FillWidth(bar, ValueAt(s_state, now), s_state.max), bar.h - 2, FillColour(s_state, now));
		return true;
	}
};
CHudMSShield s_Hud;
} // namespace

void MSShieldBar_Init()
{
	if (s_bInited)
		return;
	s_bInited = true;
	char want[8];
	snprintf(want, sizeof(want), "%d", PROTOCOL);
	s_cvInfo = CVAR_CREATE("_msshield", want, 0); // the protocol of msscript's shield bar this game reads (MSShield); 0: the server sends none
	gEngfuncs.pfnHookUserMsg("MSShield", __MsgFunc_MSShield);
	s_state.Clear();
	s_cues.Clear();
	s_iWin = H9Win_Add("shield", h9win::PART);
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}

void MSShieldBar_VidInit()
{
	if (H9VidInit_Resize())
		return;
	s_Hud.VidInit();
}

bool MSShieldBar_Shown()
{
	return Visible(s_state, Now());
}
