// ---- MS smart lock: the engine's part ----------------------------------------------------------------------------------------------
// smartlock.h is the outline; the message and the brackets' look are smartlock_calc.h. Here: the hook, where an entity is on the
// screen, and the drawing with FillRGBA and the HUD font, as scancard.cpp does.

#include "hud.h"
#include "../h9_vidinit.h" // H9: a new size of the window is no new map
#include "cl_util.h"
#include "ts_hud.h"
#include "ms_charsel.h"
#include "const.h"
#include "triangleapi.h"
#include "smartlock.h"
#include "smartlock_calc.h"
#include "h9_smartlink_client.h"

#include <stdio.h>
#include <string.h>

namespace
{
using namespace mssmart;

State s_state;
bool s_bInited = false;

float Now()
{
	return gEngfuncs.GetClientTime();
}

// The locks to the fire core
void GiveLocks()
{
	int ents[MAX_LOCKS];
	for (int i = 0; i < s_state.count; i++)
		ents[i] = s_state.lock[i];
	H9Smart_SetClientLocks(s_state.count, ents, s_state.scalePct / 100.0f);
}

int __MsgFunc_MSSmart(const char* pszName, int iSize, void* pbuf)
{
	(void)pszName;
	const int before = s_state.count;
	if (Decode((const unsigned char*)pbuf, iSize, Now(), s_state))
	{
		GiveLocks();
		if (s_state.count > before)
			PlaySound("h9/smartlink/lock.wav", 0.6f); // a lock completed: a short two-tone beep (export-weapons/smartpistol/build/make_lock_beep.py)
	}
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

// Four corners around a point; solid draws them thicker
void Bracket(float cx, float cy, int side, int thick, int r, int g, int b, int a)
{
	const int half = side / 2, arm = side / 3 > 3 ? side / 3 : 3, x0 = (int)cx - half, y0 = (int)cy - half, x1 = (int)cx + half, y1 = (int)cy + half;
	Fill(x0, y0, arm, thick, r, g, b, a);
	Fill(x0, y0, thick, arm, r, g, b, a);
	Fill(x1 - arm, y0, arm, thick, r, g, b, a);
	Fill(x1 - thick + 1, y0, thick, arm, r, g, b, a);
	Fill(x0, y1 - thick + 1, arm, thick, r, g, b, a);
	Fill(x0, y1 - arm + 1, thick, arm, r, g, b, a);
	Fill(x1 - arm, y1 - thick + 1, arm, thick, r, g, b, a);
	Fill(x1 - thick + 1, y1 - arm + 1, thick, arm, r, g, b, a);
}

class CHudMSSmartLock : public CHudBase
{
public:
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool VidInit() override
	{
		if (s_state.shown)
		{
			s_state.Clear(); // a new map: the locks went with the last one
			GiveLocks();
		}
		return true;
	}
	bool Draw(float flTime) override
	{
		(void)flTime;
		const float now = Now();
		if (s_state.shown && now - s_state.at >= STALE)
		{
			s_state.Clear(); // the server went quiet: no lock stands that nobody refreshes
			GiveLocks();
		}
		if (!Visible(s_state, now) || gHUD.m_iIntermission || (gHUD.m_iHideHUDDisplay & HIDEHUD_ALL))
			return true;
		if (TSHud_NoHud() || MSCharSel_IsUp())
			return true;
		const int thick = ScreenHeight >= 900 ? 2 : 1;
		float x, y, dist;
		for (int i = 0; i < s_state.count; i++)
		{
			if (!OnScreen(s_state.lock[i], x, y, dist))
				continue;
			int r, g, b;
			LockColour(r, g, b);
			const int side = BracketSize(dist, ScreenHeight);
			Bracket(x, y, side, thick, r, g, b, LOCKED_ALPHA);
			Fill((int)x - 1, (int)y - 1, 3, 3, r, g, b, LOCKED_ALPHA);
			char num[4];
			snprintf(num, sizeof(num), "%d", i + 1);
			TSHud_DrawString((int)x + side / 2 + 3, (int)y - side / 2, ScreenWidth, num, r, g, b);
		}
		if (s_state.build > 0 && OnScreen(s_state.build, x, y, dist))
		{
			const float p = BuildProgress(s_state, now);
			int r, g, b;
			BuildColour(r, g, b);
			Bracket(x, y, GrowingSide(BracketSize(dist, ScreenHeight), p), thick, r, g, b, BuildAlpha(p));
		}
		return true;
	}
};
CHudMSSmartLock s_Hud;
} // namespace

void MSSmartLock_Init()
{
	if (s_bInited)
		return;
	s_bInited = true;
	gEngfuncs.pfnHookUserMsg("MSSmart", __MsgFunc_MSSmart);
	s_state.Clear();
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}

void MSSmartLock_VidInit()
{
	if (H9VidInit_Resize())
		return;
	s_Hud.VidInit();
}
