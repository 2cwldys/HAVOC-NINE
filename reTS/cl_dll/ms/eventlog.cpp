// ---- MS event log: the engine's part ------------------------------------------------------------------------------------------------
// eventlog.h is the outline; the message, the lines, their fading and colours, and the panel's place are eventlog_calc.h. Here: the
// hook, the userinfo key, and the drawing with FillRGBA and the HUD font (TSHud_DrawString) as TS draws its weapon box.

#include "hud.h"
#include "../h9_vidinit.h" // H9: a new size of the window is no new map
#include "cl_util.h"
#include "ts_hud.h"
#include "ms_charsel.h"
#include "vgui_TeamFortressViewport.h"
#include "eventlog.h"
#include "eventlog_calc.h"
#include "h9_windows.h" // where it lies among H9's windows
#include "keydefs.h"		// K_PGUP, K_PGDN

#include <stdio.h>
#include <string.h>
#include "../h9_sthud.h" // H9StHud_StoryEdges, H9StHud_OverVitals, H9StHud_ChatFloor
#include "../h9_strategy_hud.h" // H9Strategy_OnMap
#include "../h9_stnote.h" // H9StNote_KilledAI

namespace
{
using namespace mslog;

Log s_log;
bool s_bInited = false;
cvar_t* s_pArpFeed = nullptr;
cvar_t* s_pKeys = nullptr; // cl_h9_log_keys: PgUp and PgDn look back through the log
cvar_t* s_pStHits = nullptr; // cl_h9_st_hitlines: the lines of blows on a Strategy map
const char HINT[] = "PgUp: older  PgDn: newer";
int s_top = 0; // the panel's top as last drawn; 0 before any draw (then the screen's height is said)
float s_topAt = -1000;

float Now()
{
	return gEngfuncs.GetClientTime();
}

int Width(const char* text)
{
	return TSHud_StringWidth(text);
}

int __MsgFunc_MSLog(const char* pszName, int iSize, void* pbuf)
{
	(void)pszName;
	const unsigned char* buf = (const unsigned char*)pbuf;
	// a Strategy map: the hit marker and the red edge say each hit, and a line for every round is only in the way
	if (iSize > 2 && buf[0] == OP_LINE && (buf[1] == KIND_ATTACK || buf[1] == KIND_ATTACKED) && s_pStHits && s_pStHits->value == 0 && H9Strategy_OnMap())
		return 1;
	// there a soldier of the AI's he killed is a row of the kill feed, as a player is
	static const char SLAIN[] = "You've slain ";
	if (iSize > 2 && buf[0] == OP_LINE && 0 == strncmp((const char*)buf + 2, SLAIN, sizeof(SLAIN) - 1) && memchr(buf, 0, iSize) != nullptr &&
		H9StNote_KilledAI((const char*)buf + 2 + sizeof(SLAIN) - 1))
		return 1;
	if (Decode(buf, iSize, Now(), s_log, TextRoom(ScreenWidth), Width) && iSize > 2 && buf[0] == OP_LINE)
	{
		char line[MSG_MAX + 16];
		snprintf(line, sizeof(line), "%s\n", (const char*)buf + 2);
		ConsolePrint(line); // the console keeps them, as it keeps the chat
	}
	return 1;
}

int s_iWin = -1; // H9Win_Add

class CHudMSEventLog : public CHudBase
{
public:
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool VidInit() override
	{
		s_log.Clear();
		s_top = 0;
		return true;
	}
	bool Draw(float flTime) override
	{
		(void)flTime;
		s_top = 0;
		const float now = Now();
		const mslog::Shown shown = mslog::Showing(s_log, now);
		const int first = shown.first, n = shown.n;
		if (n <= 0 || gHUD.m_iIntermission || (gHUD.m_iHideHUDDisplay & HIDEHUD_ALL) || MSCharSel_IsUp())
			return true;
		if (gViewPort && !gViewPort->AllowedToPrintText())
			return true;
		int widest = shown.scrolled ? Width(HINT) : 0;
		for (int i = first; i < first + n; i++)
		{
			const int w = Width(s_log.lines[i].text);
			if (w > widest)
				widest = w;
		}
		int hr, hg, hb;
		TSHud_Color(hr, hg, hb);
		const int strips = n + (shown.scrolled ? 1 : 0);
		mslog::Box panel = mslog::Panel(ScreenWidth, ScreenHeight, gHUD.m_iTeamplay != 0, strips, widest);
		int left, right, top;
		if (H9StHud_StoryEdges(left, right, top)) // over the new look's vitals, as over TS's box
		{
			int w = panel.w;
			H9StHud_OverVitals(panel.x, top, w, 0);
			panel.y = top + 4 - mslog::SHIELD_ROOM - panel.h;
		}
		else if (H9Strategy_OnMap() && H9StHud_ChatFloor(left, top)) // clear of the health and class panel
		{
			panel.x = left;
			panel.y = top - 8 - panel.h;
		}
		H9Win_Show(s_iWin, panel.w, panel.h, panel.x, panel.y);
		for (int i = 0; i < n; i++)
		{
			const Line& l = s_log.lines[first + i];
			const float s = shown.scrolled ? 1.0f : Strength(l, now);
			const mslog::Box b = mslog::Strip(panel, i);
			const int a = StripAlpha(l.kind, !shown.scrolled && i == n - 1, s);
			if (a > 0)
				FillRGBA(b.x, b.y, b.w, b.h, hr, hg, hb, a);
			const mslog::Colour c = mslog::Faded(mslog::KindColour(l.kind, hr, hg, hb), s);
			if (c.r > 0 || c.g > 0 || c.b > 0)
				TSHud_DrawString(b.x + TEXT_X, b.y, b.x + b.w - 1, l.text, c.r, c.g, c.b);
		}
		if (shown.scrolled) // the line under them: how to go on
		{
			const mslog::Box b = mslog::Strip(panel, n);
			FillRGBA(b.x, b.y, b.w, b.h, hr, hg, hb, mslog::ALPHA_NEW);
			const mslog::Colour c = mslog::KindColour(mslog::KIND_UNABLE, hr, hg, hb);
			TSHud_DrawString(b.x + TEXT_X, b.y, b.x + b.w - 1, HINT, c.r, c.g, c.b);
		}
		s_top = H9Win_Placed(s_iWin) ? 0 : panel.y; // moved by the player, it is nothing the chat stands over
		s_topAt = now;
		return true;
	}
};
CHudMSEventLog s_Hud;
} // namespace

void MSEventLog_Init()
{
	if (s_bInited)
		return;
	s_bInited = true;
	char want[8];
	snprintf(want, sizeof(want), "%d", PROTOCOL);
	CVAR_CREATE("_mslog", want, 0); // the protocol of msscript's event log this game reads (MSLog); 0: the server sends none
	s_pArpFeed = CVAR_CREATE("cl_h9_arpfeed", "1", FCVAR_ARCHIVE); // Apollo RP's lines to the player in the event log; 0: in the chat
	s_pKeys = CVAR_CREATE("cl_h9_log_keys", "1", FCVAR_ARCHIVE);	 // PgUp and PgDn look back through the event log; 0: they keep their binds
	s_pStHits = CVAR_CREATE("cl_h9_st_hitlines", "0", FCVAR_ARCHIVE); // 1: "You hit the ... for 21 damage" on a Strategy map as well
	gEngfuncs.pfnHookUserMsg("MSLog", __MsgFunc_MSLog);
	s_log.Clear();
	s_iWin = H9Win_Add("log", h9win::PART);
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}

void MSEventLog_VidInit()
{
	if (H9VidInit_Resize())
		return;
	s_Hud.VidInit();
}

bool MSEventLog_ArpLine(const char* text)
{
	static const char mark[] = "[ARP]";
	if (!s_bInited || !s_pArpFeed || s_pArpFeed->value == 0 || !text || strncmp(text, mark, sizeof(mark) - 1) != 0)
		return false;
	ConsolePrint(text); // whole, as the chat does
	Add(s_log, text + sizeof(mark) - 1, KIND_NORMAL, Now(), TextRoom(ScreenWidth), Width);
	return true;
}

void MSEventLog_Line(const char* text)
{
	if (s_bInited && text)
		Add(s_log, text, KIND_BLUE, Now(), TextRoom(ScreenWidth), Width);
}

bool MSEventLog_Key(int down, int keynum)
{
	if (!s_bInited || !s_pKeys || s_pKeys->value == 0 || (keynum != K_PGUP && keynum != K_PGDN))
		return false;
	if (gHUD.m_iIntermission || (gHUD.m_iHideHUDDisplay & HIDEHUD_ALL) || MSCharSel_IsUp())
		return false;
	if (down)
		mslog::Scroll(s_log, keynum == K_PGUP, Now());
	return true; // the key's bind (+lookup, +lookdown) is not run, its release neither
}

int MSEventLog_Top()
{
	// drawn in this frame or the last (the chat may be drawn before the log in a frame)
	if (s_top > 0 && Now() - s_topAt < 0.25f)
		return s_top;
	return ScreenHeight;
}
