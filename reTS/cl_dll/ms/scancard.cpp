// ---- MS scan card: the engine's part -----------------------------------------------------------------------------------------------
// scancard.h is the outline; the message, the choice of the marked one and the places are scancard_calc.h. Here: the hook, where an
// entity is on the screen, and the drawing with FillRGBA and the HUD font, in the purples of the plaque (h9_arphud.cpp).

#include "hud.h"
#include "../h9_vidinit.h" // H9: a new size of the window is no new map
#include "cl_util.h"
#include "ts_hud.h"
#include "ms_charsel.h"
#include "const.h"
#include "triangleapi.h"
#include "scancard.h"
#include "scancard_calc.h"

#include <stdio.h>
#include <string.h>

namespace
{
using namespace msscan;

State s_state;
bool s_bInited = false;

// The plaque's colours (h9_arphud.cpp): the rail's purple, the lit heading purple, the dark panel behind
const int RAIL_R = 133, RAIL_G = 98, RAIL_B = 178;
const int LIT_R = 182, LIT_G = 145, LIT_B = 234;
const int PANEL_ALPHA = 150;
const int SCAN_R = 90, SCAN_G = 220, SCAN_B = 255; // the brackets: the same cyan as the shell on a monster

float Now()
{
	return gEngfuncs.GetClientTime();
}

int __MsgFunc_MSScan(const char* pszName, int iSize, void* pbuf)
{
	(void)pszName;
	Decode((const unsigned char*)pbuf, iSize, Now(), s_state);
	return 1;
}

void Fill(int x, int y, int w, int h, int r, int g, int b, int a)
{
	if (w > 0 && h > 0 && a > 0)
		FillRGBA(x, y, w, h, r, g, b, a);
}

// An entity's middle on the screen, in pixels; false when it is behind the view or unknown
bool OnScreen(int index, float& x, float& y, float& dist)
{
	cl_entity_t* ent = gEngfuncs.GetEntityByIndex(index);
	cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	if (!ent || !me || !ent->model)
		return false;
	Vector mid = ent->origin + (ent->curstate.mins + ent->curstate.maxs) * 0.5f;
	float scr[3];
	if (0 != gEngfuncs.pTriAPI->WorldToScreen((float*)&mid, scr))
		return false;
	x = (1.0f + scr[0]) * 0.5f * (float)ScreenWidth;
	y = (1.0f - scr[1]) * 0.5f * (float)ScreenHeight;
	dist = (mid - me->origin).Length();
	return true;
}

// Four corners around a point
void Bracket(float cx, float cy, int side, int r, int g, int b, int a)
{
	const int half = side / 2, arm = side / 3 > 3 ? side / 3 : 3, x0 = (int)cx - half, y0 = (int)cy - half, x1 = (int)cx + half, y1 = (int)cy + half;
	Fill(x0, y0, arm, 1, r, g, b, a);
	Fill(x0, y0, 1, arm, r, g, b, a);
	Fill(x1 - arm, y0, arm, 1, r, g, b, a);
	Fill(x1, y0, 1, arm, r, g, b, a);
	Fill(x0, y1, arm, 1, r, g, b, a);
	Fill(x0, y1 - arm + 1, 1, arm, r, g, b, a);
	Fill(x1 - arm, y1, arm, 1, r, g, b, a);
	Fill(x1, y1 - arm + 1, 1, arm, r, g, b, a);
}

class CHudMSScan : public CHudBase
{
public:
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool VidInit() override
	{
		s_state.Clear(); // a new map: the marks went with the last one
		return true;
	}
	bool Draw(float flTime) override
	{
		(void)flTime;
		const float now = Now();
		const float k = Strength(s_state, now);
		if (k <= 0 || gHUD.m_iIntermission || (gHUD.m_iHideHUDDisplay & HIDEHUD_ALL))
			return true;
		if (TSHud_NoHud() || MSCharSel_IsUp())
			return true;
		float sx[MAX_TARGETS], sy[MAX_TARGETS], dist[MAX_TARGETS];
		bool ok[MAX_TARGETS];
		for (int i = 0; i < s_state.count; i++)
		{
			ok[i] = OnScreen(s_state.t[i].index, sx[i], sy[i], dist[i]);
			if (ok[i])
				Bracket(sx[i], sy[i], BracketSize(dist[i], ScreenHeight), SCAN_R, SCAN_G, SCAN_B, (int)(220 * k));
		}
		const int at = Pick(s_state, sx, sy, ok, ScreenWidth * 0.5f, ScreenHeight * 0.5f, ScreenHeight);
		if (at < 0)
			return true;
		const Target& t = s_state.t[at];
		const int pad = ScreenHeight / 120 + 3, line = ScreenHeight / 34 + 8;
		int w = TSHud_StringWidth(t.name) + 2 * pad, barW = ScreenWidth / 9;
		if (w < barW + 2 * pad)
			w = barW + 2 * pad;
		const Box card = CardBox(ScreenWidth, ScreenHeight, w, 2 * pad + line + 6);
		Fill(card.x, card.y, card.w, card.h, 12, 8, 24, (int)(PANEL_ALPHA * k));
		Fill(card.x, card.y, 2, card.h, RAIL_R, RAIL_G, RAIL_B, (int)(230 * k)); // the plaque's rail
		TSHud_DrawString(card.x + pad + 2, card.y + pad - 1, card.R() - pad, t.name, (int)(LIT_R * k), (int)(LIT_G * k), (int)(LIT_B * k));
		const int by = card.B() - pad - 3, bw = card.w - 2 * pad - 2;
		int hr, hg, hb;
		HealthColour(t.health, hr, hg, hb);
		Fill(card.x + pad + 2, by, bw, 3, 40, 40, 50, (int)(170 * k));
		Fill(card.x + pad + 2, by, FillWidth(bw, t.health), 3, hr, hg, hb, (int)(230 * k));
		return true;
	}
};
CHudMSScan s_Hud;
} // namespace

void MSScanCard_Init()
{
	if (s_bInited)
		return;
	s_bInited = true;
	gEngfuncs.pfnHookUserMsg("MSScan", __MsgFunc_MSScan);
	s_state.Clear();
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}

void MSScanCard_VidInit()
{
	if (H9VidInit_Resize())
		return;
	s_Hud.VidInit();
}
