// ---- H9 Strategy tablet: the engine's part --------------------------------------------------------------------------------------------------
// h9_sttab.h is the outline; the model and the rules of the clicks are h9_sttab_model.h and h9_sttab_ui.h. Here: the message, the canvas (the
// engine's blended fill and the HUD font, in the player's theme colour, as the ARP context menu draws), the cursor, the mouse, the keys, the
// sounds of each action, the hello that tells the server this game has the window, and the commands.

#include "hud.h"
#include "h9_vidinit.h" // H9: a new size of the window is no new map
#include "cl_util.h"
#include "ts_hud.h"
#include "keydefs.h"
#include "vgui_TeamFortressViewport.h"
#include "h9_sttab.h"
#include "h9_sttab_ui.h"
#include "h9_sttab_v2.h"      // the window in Strategy's UI v2 look (client.dll item 251)
#include "h9_cmdui_engine.h"   // H9CmdUi_On, H9CmdUi_Frame
#include "h9_vgui.h"          // H9Vgui_SafeArea
#include "h9_theme.h"         // the player's colour for H9's panels
#include "h9_strategy_hud.h"  // H9Strategy_Active: the server's HELLO on an h9_st_ map; H9Strategy_MapPick: a click on the map
#include "h9_stfx.h"          // the side's Orbital Lance for the map's mark menu
#include "h9_commander_view.h" // the mark menu's CAMERA HERE
#include "h9_fullmap.h"        // the Map tab's map in the new look, and its EXPAND
#include "h9_stnote.h"         // the Strategy notices: their NOTICES button and history in the window

#include <stdio.h>
#include <string.h>

void IN_GetMousePos(int* mx, int* my);
extern int mouse_oldbuttonstate;

namespace
{
using namespace sttab;

const int MSG_RATE = 64;              // messages a second read
const int CMD_RATE = 10;              // commands a second sent
const float MAX_QUIET_SECONDS = 6.0f; // the server refreshes an open window twice a second; one it stopped answering is taken down
const float HELLO_AGAIN = 10.0f;      // the hello is said again once, this long after the first (a plugin loaded late)

Model s_md;
Ui s_ui;
cvar_t* s_cvWant;
cvar_t* s_cvInfo; // _h9sttab: the userinfo key that tells the server, from the connect on, that this game draws the window
bool s_bInited = false;
float s_flMsgStart = 0.0f, s_flCmdStart = 0.0f;
int s_iMsgCount = 0, s_iCmdCount = 0;
int s_iPrevButtons = 0, s_iIgnoreButtons = 0;
float s_flLastMsg = 0.0f;
bool s_bWasActive = false;
int s_iHellos = 0;
float s_flHelloAt = 0.0f;

float UserScale()
{
	float f = CVAR_GET_FLOAT("cl_h9_vgui_scale");
	if (f <= 0.0f)
		f = 1.0f;
	return f < 0.5f ? 0.5f : (f > 2.0f ? 2.0f : f);
}

bool Wanted()
{
	return s_cvWant == nullptr || s_cvWant->value != 0.0f;
}

// _h9sttab is the window's protocol while cl_h9_sttab is on, 0 off. The server reads it before any menu (st_menu has_window): the hello
// comes only once Strategy's HELLO has, so a menu shown before it went out as the old text menu, and the window came as well later
// (the owner: "duplicate old vgui and the new vgui, so you have to go through the same menus twice").
void SyncInfo()
{
	if (!s_cvInfo)
		return;
	char want[8];
	snprintf(want, sizeof(want), "%d", Wanted() ? PROTOCOL : 0);
	if (!s_cvInfo->string || 0 != strcmp(s_cvInfo->string, want))
		gEngfuncs.Cvar_Set("_h9sttab", want);
}

struct EngineCanvas : arpctx::CtxCanvas
{
	void Fill(int x, int y, int w, int h, int r, int g, int b, int a) override
	{
		h9theme::Tint(r, g, b);
		if (gEngfuncs.pfnFillRGBABlend)
			gEngfuncs.pfnFillRGBABlend(x, y, w, h, r, g, b, a);
		else
			FillRGBA(x, y, w, h, r, g, b, a);
	}
	void Text(int x, int y, int maxX, const char* s, int r, int g, int b) override
	{
		h9theme::Tint(r, g, b);
		TSHud_DrawString(x, y, maxX, s, r, g, b);
	}
	int TextW(const char* s) override { return TSHud_StringWidth(s); }
	int CharH() override { return gHUD.m_scrinfo.iCharHeight > 0 ? gHUD.m_scrinfo.iCharHeight : 12; }
	int Width() override { return ScreenWidth; }
	int Height() override { return ScreenHeight; }
};
EngineCanvas s_Canvas;

int MeasureHook(const char* s)
{
	if (H9CmdUi_On())
		return H9CmdUi_Frame().TextW(s, cmdui::F_BODY_BOLD, 21); // the new look's rows (the map's mark menu is sized by it)
	return s_Canvas.TextW(s);
}

arpctx::IRect SafeRect()
{
	int x0 = 0, y0 = 0, x1 = ScreenWidth, y1 = ScreenHeight;
	H9Vgui_SafeArea(x0, y0, x1, y1);
	return arpctx::IRect(x0, y0, x1 - x0, y1 - y0);
}

sttab::Layout CurrentLayout()
{
	if (H9CmdUi_On())
		return sttab::v2::BuildLayout(s_md, H9CmdUi_Frame(), SafeRect());
	return BuildLayout(s_md, ScreenWidth, ScreenHeight, s_Canvas.CharH(), UserScale(), SafeRect());
}

void SendNow(const char* text)
{
	char cmd[64];
	snprintf(cmd, sizeof(cmd), "%s", text);
	gEngfuncs.pfnServerCmd(cmd);
}

// Each action is heard: the sounds are the game's own menu sounds.
void PlayFeedback()
{
	switch (s_ui.sound)
	{
	case SND_CLICK: PlaySound("common/wpn_select.wav", 0.6f); break;
	case SND_TAB: PlaySound("common/wpn_moveselect.wav", 0.5f); break;
	case SND_ARM: PlaySound("buttons/blip1.wav", 0.6f); break;
	case SND_DENY: PlaySound("common/wpn_denyselect.wav", 0.6f); break;
	default: break;
	}
	s_ui.sound = SND_NONE;
}

void FlushCommands()
{
	const float now = gHUD.m_flTime;
	if (now - s_flCmdStart >= 1.0f || now < s_flCmdStart)
	{
		s_flCmdStart = now;
		s_iCmdCount = 0;
	}
	int sent = 0;
	while (sent < s_ui.nout && s_iCmdCount < CMD_RATE)
	{
		SendNow(s_ui.out[sent]);
		s_iCmdCount++;
		sent++;
	}
	for (int i = sent; i < s_ui.nout; i++)
		memcpy(s_ui.out[i - sent], s_ui.out[i], sizeof(s_ui.out[i]));
	s_ui.nout -= sent;
}

void UpdateCursor()
{
	if (gViewPort)
		gViewPort->UpdateCursorState();
}

void CloseWindow(bool tell)
{
	if (s_md.open && tell)
	{
		char cmd[32];
		snprintf(cmd, sizeof(cmd), "sttab close %d", s_md.serial);
		SendNow(cmd);
	}
	s_md.Clear();
	s_ui.Reset();
	s_iPrevButtons = 0;
	s_iIgnoreButtons = 0;
	UpdateCursor();
}

void OpenedNow()
{
	s_ui.Reset();
	s_iPrevButtons = mouse_oldbuttonstate;
	s_iIgnoreButtons = mouse_oldbuttonstate; // a button held as the window came up is no click on it
	PlaySound("common/wpn_hudon.wav", 0.5f);
	UpdateCursor();
}

// A click on the map tab's map: the world's point under it (h9_strategy_hud.cpp).
bool MapPickHook(void*, int bx, int by, int bw, int bh, int mx, int my, float& wx, float& wy, float& wz, bool& haveZ)
{
	if (H9CmdUi_On())
	{
		if (!H9FullMap_TabPick(bx, by, bw, bh, mx, my, wx, wy))
			return false;
		haveZ = H9Strategy_Ground(wx, wy, wz);
		return true;
	}
	return H9Strategy_MapPick(bx, by, bw, bh, mx, my, wx, wy, wz, haveZ);
}

void ProcessUi()
{
	if (s_ui.wantCamera)
	{
		s_ui.wantCamera = false;
		H9Commander_CameraTo(s_ui.camX, s_ui.camY);
	}
	PlayFeedback();
	FlushCommands();
	if (s_ui.wantClose)
		CloseWindow(false);
}

int __MsgFunc_H9StTab(const char* pszName, int iSize, void* pbuf)
{
	if (iSize <= 0 || iSize > MSG_MAX || !Wanted())
		return 1;
	const float now = gHUD.m_flTime;
	if (now - s_flMsgStart >= 1.0f || now < s_flMsgStart)
	{
		s_flMsgStart = now;
		s_iMsgCount = 0;
	}
	if (++s_iMsgCount > MSG_RATE)
		return 1;
	const bool wasOpen = s_md.open;
	const int wasActive = s_md.active;
	const int noteLevel = s_md.statusLevel;
	const float noteUntil = s_md.statusUntil;
	s_md.OnMessage(pbuf, iSize, now);
	s_flLastMsg = now;
	if (s_md.open && !wasOpen)
		OpenedNow();
	else if (s_md.open && s_md.active != wasActive)
		s_ui.hover = -1;
	else if (wasOpen && !s_md.open)
		CloseWindow(false);
	// the server's answer is heard: done or refused
	if (s_md.open && s_md.statusUntil != noteUntil && s_md.statusUntil > now)
		PlaySound(s_md.statusLevel == 1 ? "common/wpn_denyselect.wav" : "buttons/blip2.wav", 0.5f);
	(void)noteLevel;
	return 1;
}

// The map tab's box: Strategy's map (the overview under the radar's drawing, h9_strategy_hud.cpp).
void DrawMapBox(void*, int x, int y, int w, int h)
{
	if (H9CmdUi_On())
		H9FullMap_DrawTab(x, y, w, h);
	else
		H9Strategy_DrawMap(x, y, w, h);
}

void DrawWindow(float time)
{
	sttab::Layout L;
	if (H9CmdUi_On())
	{
		sttab::v2::Painter p(H9CmdUi_Frame(), s_md, s_ui, time, SafeRect());
		p.mapHook = DrawMapBox;
		p.footRoom = (float)H9StNote_TabletRoom(p.L.line.h);
		p.DrawAll();
		L = p.L;
	}
	else
	{
		Painter p(s_Canvas, s_md, s_ui, time, SafeRect(), UserScale());
		p.mapHook = DrawMapBox;
		p.footRoom = H9StNote_TabletRoom(p.L.line.h);
		p.DrawAll();
		L = p.L;
	}
	// the notices' button on the bottom line, and their history over the body while it is open (h9_stnote.cpp)
	const arpctx::IRect& a = L.list;
	const arpctx::IRect& b = L.detail;
	const int bx = a.x < b.x ? a.x : b.x, by = a.y < b.y ? a.y : b.y;
	const int br = a.R() > b.R() ? a.R() : b.R(), bb = a.B() > b.B() ? a.B() : b.B();
	H9StNote_InTablet(L.panel.x, L.panel.y, L.panel.w, L.panel.h, bx, by, br - bx, bb - by, L.line.x, L.line.y, L.line.w, L.line.h);
}

class CHudH9StTab : public CHudBase
{
public:
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool VidInit() override
	{
		const bool wasOpen = s_md.open;
		s_md.Clear();
		s_ui.Reset();
		s_bWasActive = false;
		s_iHellos = 0;
		if (wasOpen)
			UpdateCursor();
		return true;
	}
	void InitHUDData() override
	{
		const bool wasOpen = s_md.open;
		s_md.Clear();
		s_ui.Reset();
		if (wasOpen)
			UpdateCursor();
	}
	void Think() override
	{
		const float now = gHUD.m_flTime;
		SyncInfo();
		// the hello: once Strategy's HELLO has come on an h9_st_ map, and once more a little later
		const bool active = H9Strategy_Active();
		if (active && Wanted())
		{
			if (!s_bWasActive || (s_iHellos == 1 && now > s_flHelloAt + HELLO_AGAIN))
			{
				char cmd[32];
				snprintf(cmd, sizeof(cmd), "sttab_hello %d", PROTOCOL);
				SendNow(cmd);
				s_iHellos++;
				s_flHelloAt = now;
			}
		}
		s_bWasActive = active && Wanted();
		if (!s_md.open)
			return;
		if (!active || !Wanted() || gHUD.m_iIntermission || now - s_flLastMsg > MAX_QUIET_SECONDS || now < s_flLastMsg)
		{
			CloseWindow(true);
			return;
		}
		int mx = 0, my = 0;
		IN_GetMousePos(&mx, &my);
		s_ui.lance = H9StFx_Get().st;
		s_ui.MouseMove(s_md, CurrentLayout(), mx, my);
		ProcessUi();
	}
	bool Draw(float flTime) override
	{
		if (s_md.open)
			DrawWindow(flTime);
		return true;
	}
};
CHudH9StTab s_Hud;

void CmdState()
{
	gEngfuncs.Con_Printf("Strategy tablet: %s; cl_h9_sttab %d; %d message(s) refused; hello said %d time(s)\n", s_md.open ? "OPEN" : "closed", Wanted() ? 1 : 0,
		s_md.msgsBad, s_iHellos);
	if (!s_md.open)
		return;
	gEngfuncs.Con_Printf("  serial %d, flags %d, tab %d of %d, \"%s\" (%s), %d row(s), %d chip(s)\n", s_md.serial, s_md.flags, s_md.active, s_md.numTabs, s_md.title,
		s_md.sub, s_md.numRows, s_md.numChips);
	for (int i = 0; i < s_md.numTabs; i++)
		gEngfuncs.Con_Printf("  tab %d flags %d %s\n", i, s_md.tabs[i].flags, s_md.tabs[i].name);
	for (int i = 0; i < s_md.numRows; i++)
		gEngfuncs.Con_Printf("  %2d key %2d flags %3d %4d %-28s %s\n", i, s_md.rows[i].key, s_md.rows[i].flags, s_md.rows[i].progress, s_md.rows[i].label, s_md.rows[i].note);
}
} // namespace

void H9StTab_Init()
{
	if (s_bInited)
		return;
	s_bInited = true;
	s_cvWant = CVAR_CREATE("cl_h9_sttab", "1", FCVAR_ARCHIVE); // H9 Strategy: the menu key opens the Strategy window (0: the server's text menu)
	s_cvInfo = CVAR_CREATE("_h9sttab", "2", 0);   // the window's protocol (PROTOCOL), in the userinfo from the connect on
	SyncInfo();
	sttab::g_textW = MeasureHook;
	s_ui.mapPick = MapPickHook;
	s_ui.mapPlace = [](void*, int x, int y, int w, int h, int mx, int my) { return H9CmdUi_On() ? H9FullMap_TabPlace(x, y, w, h, mx, my) : 0; };
	gEngfuncs.pfnHookUserMsg("H9StTab", __MsgFunc_H9StTab);
	gEngfuncs.pfnAddCommand("cl_h9_sttab_state", CmdState);
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}

void H9StTab_VidInit()
{
	if (H9VidInit_Resize())
		return;
	s_Hud.VidInit();
}

bool H9StTab_IsUp()
{
	return s_md.open;
}

void H9StTab_Close()
{
	if (s_md.open)
		CloseWindow(true);
}

bool H9StTab_MenuUp()
{
	return s_md.open && s_ui.menu.open;
}

bool H9StTab_Box(int& x, int& y, int& w, int& h)
{
	if (!s_md.open)
		return false;
	const arpctx::IRect p = CurrentLayout().panel;
	x = p.x, y = p.y, w = p.w, h = p.h;
	return true;
}

void H9StTab_HandleMouse(int buttons)
{
	if (!s_md.open)
		return;
	const int changed = buttons ^ s_iPrevButtons;
	const int pressed = changed & buttons;
	s_iPrevButtons = buttons;
	const int ignored = s_iIgnoreButtons;
	s_iIgnoreButtons &= buttons;
	int mx = 0, my = 0;
	IN_GetMousePos(&mx, &my);
	const sttab::Layout L = CurrentLayout();
	s_ui.lance = H9StFx_Get().st;
	s_ui.MouseMove(s_md, L, mx, my);
	const arpctx::IRect& mb = L.mapBox;
	if ((pressed & 1) && !(ignored & 1) && L.map && !s_ui.menu.open && H9CmdUi_On() && H9FullMap_TabExpand(mb.x, mb.y, mb.w, mb.h, mx, my))
	{
		CloseWindow(true);
		H9FullMap_Open();
		return;
	}
	for (int b = 0; b < 2; b++)
	{
		const int bit = 1 << b;
		if ((pressed & bit) && !(ignored & bit) && !(b == 0 && H9StNote_TabClick(mx, my)))
			s_ui.MouseDown(s_md, L, b, mx, my, gHUD.m_flTime);
	}
	ProcessUi();
}

bool H9StTab_KeyInput(bool down, int keynum, const char* binding)
{
	if (!s_md.open)
		return false;
	if (H9StNote_TabKey(down, keynum)) // N: the notices' history; while it is open its keys
		return true;
	KeyId key = IK_NONE;
	int digit = 0;
	if (keynum == K_ESCAPE)
		key = IK_ESC;
	else if (keynum >= '0' && keynum <= '9')
	{
		key = IK_DIGIT;
		digit = keynum - '0';
	}
	else if (keynum == K_TAB || keynum == K_RIGHTARROW)
		key = IK_TAB_NEXT;
	else if (keynum == K_LEFTARROW)
		key = IK_TAB_PREV;
	else if (keynum == K_UPARROW)
		key = IK_UP;
	else if (keynum == K_DOWNARROW)
		key = IK_DOWN;
	else if (keynum == K_MWHEELUP)
		key = IK_WHEEL_UP;
	else if (keynum == K_MWHEELDOWN)
		key = IK_WHEEL_DOWN;
	else if (keynum == K_ENTER || keynum == K_KP_ENTER)
		key = IK_ENTER;
	else if (binding && (0 == strcmp(binding, "arp_menu") || 0 == strcmp(binding, "st_menu")))
		key = IK_ESC; // the menu key closes the window it opened
	if (key == IK_NONE)
		return false;
	if (!down)
		return true;
	const bool taken = s_ui.Key(s_md, key, digit, gHUD.m_flTime);
	ProcessUi();
	return taken;
}
// ---- end H9 Strategy tablet ---------------------------------------------------------------------------------------------------------------
