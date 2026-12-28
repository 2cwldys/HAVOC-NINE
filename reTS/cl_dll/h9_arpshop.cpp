// ---- H9 ARP shop window: the engine's part ------------------------------------------------------------------------------------------------------
// h9_arpshop.h is the outline. Nothing is decided here: a click becomes a command, and the server's answer is what the window shows.

#include "hud.h"
#include "cl_util.h"
#include "ts_hud.h"
#include "keydefs.h"
#include "vgui_TeamFortressViewport.h"
#include "h9_arpinv.h"
#include "h9_arpshop.h"
#include "h9_arpclinic_v2.h"
#include "h9_cmdui_engine.h"
#include "h9_windows.h"
#include "h9_minimize.h"

#include <stdio.h>
#include <string.h>

void IN_GetMousePos(int* mx, int* my);
extern int mouse_oldbuttonstate; // inputw32.cpp
bool TS_VGUIMenuUp();

namespace
{
using namespace arpshop;

const int MSG_MAX = 192;       // bytes a message of the server may have
const int MSG_RATE = 80;       // messages a second that are read: a long list comes in parts
const int CMD_RATE = 9;        // commands a second that are sent (the server takes ten)
const float BACK_WAIT = 0.6f;  // seconds after the server closed the shop in which an inventory it opens in its place is waited for

Shop s_shop;
Ui s_ui;
Thing s_things[THINGS_MAX];
int s_iThings = 0;
ShopLayout s_L;
ClinicUi s_clinic; // the doctor's implants (h9_arpclinic_v2.h)
ClinicLayout s_C;
cvar_t* s_cvInfo;  // _h9shop: the userinfo key the server reads
cvar_t* s_cvScale; // cl_h9_st_uiscale
bool s_bInited = false;
bool s_bMin = false; // minimized to its tab (h9_minimize.h)
int s_iWin = -1;     // H9Win_Add
float s_flBackAt = 0; // the inventory goes back then

float s_flMsgStart = 0;
int s_iMsgCount = 0;
float s_flCmdStart = 0;
int s_iCmdCount = 0;
int s_iPrevButtons = 0;
int s_iIgnoreButtons = 0;
int s_iDescAsked = 0;
float s_flDescAt = -100;

void UpdateCursor()
{
	if (gViewPort)
		gViewPort->UpdateCursorState();
}

void Send(const char* text)
{
	char cmd[80];
	snprintf(cmd, sizeof(cmd), "%s", text);
	gEngfuncs.pfnServerCmd(cmd);
}

bool Up() { return s_shop.open && !s_bMin; }

// The commands that wait, as many as this second still has room for
void Flush()
{
	const float now = gHUD.m_flTime;
	if (now - s_flCmdStart >= 1.0f || now < s_flCmdStart)
	{
		s_flCmdStart = now;
		s_iCmdCount = 0;
	}
	int sent = 0;
	for (; sent < s_ui.nout && s_iCmdCount < CMD_RATE; sent++, s_iCmdCount++)
		Send(s_ui.out[sent]);
	for (int i = sent; i < s_ui.nout; i++)
		memcpy(s_ui.out[i - sent], s_ui.out[i], sizeof(s_ui.out[0]));
	s_ui.nout -= sent;
}

// The window is gone. back: the inventory the server opened for it goes at once; else it waits a moment, the server may be putting it in the shop's place
void Gone(bool back)
{
	if (s_bMin)
		H9Min_Gone(h9min::SHOP, "");
	s_bMin = false;
	s_shop.open = false;
	s_ui.Reset();
	s_iThings = 0;
	s_iPrevButtons = 0;
	s_iIgnoreButtons = 0;
	if (back)
		H9ArpInv_Lend(false);
	else
		H9ArpInv_LendEnds();
	s_flBackAt = back ? 0 : gHUD.m_flTime + BACK_WAIT;
	UpdateCursor();
}

void Close()
{
	if (!s_shop.open)
		return;
	Send("h9shop close");
	Gone(true);
}

void Things()
{
	s_iThings = BuildThings(H9ArpInv_Model(), s_shop, s_things, THINGS_MAX);
}

void DoLayout()
{
	s_ui.at.canRoll = s_ui.at.canMin = H9Min_On();
	if (!H9Min_On())
		s_ui.at.rolled = false;
	Lay(s_L, s_shop, s_iThings, s_ui.at, ScreenWidth, ScreenHeight, s_cvScale ? s_cvScale->value : 1.0f);
	s_ui.at.gScroll = s_L.firstLine;
	s_ui.at.tScroll = s_L.firstRow;
	if (s_shop.clinic)
	{
		LayClinic(s_C, s_L, H9ArpInv_Model(), s_clinic);
		s_clinic.scroll = s_C.first;
	}
}

// Where the window lies among H9's others: in its own place, where the player has put it, or in the nearest free room
void Place()
{
	DoLayout();
	if (!H9Win_On())
	{
		s_ui.win = false;
		return;
	}
	IRect r = s_L.win;
	if (s_ui.win)
	{
		H9Win_Show(s_iWin, r.w, r.h, r.x, r.y, 1);
		return;
	}
	Where w = s_ui.at;
	w.dx = w.dy = 0;
	static ShopLayout own;
	Lay(own, s_shop, s_iThings, w, ScreenWidth, ScreenHeight, s_cvScale ? s_cvScale->value : 1.0f);
	r = own.win;
	H9Win_Show(s_iWin, r.w, r.h, r.x, r.y);
	const int dx = r.x - own.win.x, dy = r.y - own.win.y;
	if (dx != s_ui.at.dx || dy != s_ui.at.dy)
	{
		s_ui.at.dx = dx;
		s_ui.at.dy = dy;
		DoLayout();
	}
}

void MouseTo(int mx, int my)
{
	const IRect was = s_L.win;
	s_ui.MouseMove(s_shop, s_L, mx, my, gHUD.m_flTime);
	if (!s_ui.win || !H9Win_On())
		return;
	DoLayout();
	if (s_L.win.x != was.x || s_L.win.y != was.y)
		H9Win_Put(s_iWin, s_L.win.x, s_L.win.y, s_L.win.w, s_L.win.h);
}

void Process()
{
	if (s_ui.wantClose)
	{
		s_ui.wantClose = false;
		Close();
		return;
	}
	if (s_ui.wantMin)
	{
		s_ui.wantMin = false;
		H9Min_Minimize(h9min::SHOP, ""); // hides it through MinShow
		return;
	}
	Flush();
}

// ---- the message ----------------------------------------------------------------------------------------------------------------------------

int __MsgFunc_H9Shop(const char* pszName, int iSize, void* pbuf)
{
	const float now = gHUD.m_flTime;
	if (iSize <= 0 || iSize > MSG_MAX || !H9ArpUi_On())
		return 1;
	if (now - s_flMsgStart >= 1.0f || now < s_flMsgStart)
	{
		s_flMsgStart = now;
		s_iMsgCount = 0;
	}
	if (++s_iMsgCount > MSG_RATE)
		return 1;
	switch (s_shop.OnMessage(pbuf, iSize, now))
	{
	case Shop::EV_OPEN:
		if (s_bMin)
			H9Min_GoneKind(h9min::SHOP); // another took its place
		s_bMin = false;
		s_ui.Reset();
		s_flBackAt = 0;
		s_iDescAsked = 0;
		H9ArpInv_Lend(true); // the player's things, their pictures and their descriptions
		H9Min_Opened(h9min::SHOP, "");
		s_iPrevButtons = mouse_oldbuttonstate;
		s_iIgnoreButtons = mouse_oldbuttonstate; // a button that was down when the window came up is not a click on it
		UpdateCursor();
		break;
	case Shop::EV_ANSWER: s_ui.Answered(s_shop, now); break;
	case Shop::EV_CLINIC:
		s_clinic.Reset();
		s_ui.Drop();
		s_ui.busyUntil = -1;
		H9ArpInv_Model().ms.fits = 0; // they come with the next FITS
		s_iDescAsked = 0;
		break;
	case Shop::EV_CLOSE: Gone(false); break;
	default: break;
	}
	return 1;
}

// ---- minimized and rolled up (h9_minimize.h) ---------------------------------------------------------------------------------------------------

void MinShow(const char* id, bool shown)
{
	if (!s_shop.open)
		return;
	if (!shown)
	{
		s_bMin = true;
		s_ui.Drop();
		UpdateCursor();
		return;
	}
	if (!s_bMin)
		return;
	s_bMin = false;
	H9ArpInv_Lend(true);
	H9Min_Opened(h9min::SHOP, "");
	s_iPrevButtons = mouse_oldbuttonstate;
	s_iIgnoreButtons = mouse_oldbuttonstate;
	UpdateCursor();
}
bool MinUp(const char* id) { return Up(); }
const char* MinTitle(const char* id) { return s_shop.who[0] ? s_shop.who : "Shop"; }
bool RollIs(const char* id) { return s_shop.open && s_ui.at.rolled; }
void RollTo(const char* id, bool rolled)
{
	if (s_shop.open)
	{
		s_ui.at.rolled = rolled;
		s_ui.Drop();
	}
}

// ---- the HUD element --------------------------------------------------------------------------------------------------------------------------

void DrawShop(float time)
{
	static arpinv::Ui none; // the inventory's painter lends its pictures alone
	cmdui::Ui& u = H9CmdUi_ArpFrame();
	arpinv::InvPainterNew inv(u, H9ArpInv_Canvas(), H9ArpInv_Model(), none, time);
	if (s_shop.clinic)
	{
		ClinicPainter c(inv, s_shop, s_ui, s_L, s_things, s_iThings, time, s_clinic, s_C);
		c.DrawClinic();
		return;
	}
	ShopPainter p(inv, s_shop, s_ui, s_L, s_things, s_iThings, time);
	p.DrawAll();
}

class CHudH9ArpShop : public CHudBase
{
public:
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool VidInit() override
	{
		// a new map is a new server: no window carries over
		const bool was = s_shop.open;
		if (was)
		{
			s_shop.open = false;
			if (s_bMin)
				H9Min_GoneKind(h9min::SHOP);
		}
		s_bMin = false;
		s_shop.Clear();
		s_ui.Reset();
		s_iThings = 0;
		s_flBackAt = 0;
		if (was)
			UpdateCursor();
		return true;
	}
	void InitHUDData() override { VidInit(); }
	void Think() override
	{
		const float now = gHUD.m_flTime;
		if (!s_shop.open)
		{
			if (s_flBackAt > 0 && (now >= s_flBackAt || now < s_flBackAt - BACK_WAIT - 1))
			{
				s_flBackAt = 0;
				H9ArpInv_Lend(false);
			}
			return;
		}
		// the window is not for the dead, the spectators or an intermission, nor for a player who has just gone back to the old look
		if (TSHud_PlayerPartsHidden() || gHUD.m_iIntermission || !H9ArpUi_On())
		{
			Close();
			return;
		}
		if (s_bMin)
			return;
		// the inventory window has been opened over it (a search, an exchange, cl_h9_inventory): that one stays
		if (!H9ArpInv_Lent())
		{
			Send("h9shop close");
			Gone(false);
			s_flBackAt = 0;
			return;
		}
		Things();
		Place();
		int mx = 0, my = 0;
		IN_GetMousePos(&mx, &my);
		MouseTo(mx, my);
		if (s_shop.clinic)
			s_clinic.Tick(H9ArpInv_Model());
		else
			s_ui.Tick(s_shop, s_things, s_iThings, now);

		// what the chosen thing is, asked for once
		int item = !s_ui.Has(s_shop) ? 0 : (s_ui.mode ? s_ui.item : s_shop.goods[s_ui.row].item);
		if (s_shop.clinic)
			item = s_clinic.cell >= 0 && s_clinic.cell < arpinv::MAX_CELLS ? H9ArpInv_Model().cells[s_clinic.cell].kind : 0;
		if (item > 0)
		{
			arpinv::Model& md = H9ArpInv_Model();
			if (!md.FindKind(item))
				if (const Good* g = s_shop.GoodFor(item))
					md.SetKind(item, 1, g->name);
			const arpinv::Kind* k = md.FindKind(item);
			if (k && !k->haveDesc && (s_iDescAsked != item || now - s_flDescAt > 4.0f))
			{
				char cmd[40];
				snprintf(cmd, sizeof(cmd), "h9inv info %d", item);
				Send(cmd);
				s_iDescAsked = item;
				s_flDescAt = now;
			}
		}
		Process();
	}
	bool Draw(float flTime) override
	{
		if (Up() && s_L.win.w > 0 && !H9Win_Layer(s_iWin, DrawShop, flTime))
			DrawShop(flTime);
		return true;
	}
};
CHudH9ArpShop s_Hud;

// cl_h9_arpshop_state: what the window knows
void CmdState()
{
	gEngfuncs.Con_Printf("ARP shop window: %s%s; _h9shop %s; %d H9Shop message(s) read, %d refused, last op %d\n", s_shop.open ? "OPEN at " : "closed", s_shop.open ? s_shop.who : "",
		s_cvInfo && s_cvInfo->string ? s_cvInfo->string : "?", s_shop.msgs, s_shop.bad, s_shop.lastOp);
	if (s_shop.open)
		gEngfuncs.Con_Printf("  kind %d, %d good(s), %d thing(s) bought here, %d other row(s), tax %d%%, wallet %d; the player's things: %d (inventory %s); last answer: %s\n", s_shop.kind, s_shop.ngoods,
			s_shop.noffers, s_shop.nextras, s_shop.tax, s_shop.wallet, s_iThings, H9ArpInv_Model().open ? "sent" : "not sent", s_shop.answer[0] ? s_shop.answer : "none");
}
} // namespace

void H9ArpShop_Init()
{
	if (s_bInited)
		return;
	s_bInited = true;
	s_cvInfo = CVAR_CREATE("_h9shop", "0", 0);
	s_cvScale = gEngfuncs.pfnGetCvarPointer("cl_h9_st_uiscale");
	gEngfuncs.pfnHookUserMsg("H9Shop", __MsgFunc_H9Shop);
	gEngfuncs.pfnAddCommand("cl_h9_arpshop_state", CmdState);
	const H9MinOwner own = {MinShow, MinUp, MinTitle, RollIs, RollTo};
	H9Min_Register(h9min::SHOP, own);
	s_iWin = H9Win_Add("shop", h9win::WINDOW, h9win::GRIP_OWN);
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}

void H9ArpShop_VidInit()
{
	s_Hud.VidInit();
}

void H9ArpShop_Tell(bool panels)
{
	// 1: this window; 2: and the doctor's implants (CLINIC)
	// the player's own things come with the inventory window's messages: without it the shop stays the text menu
	const char* want = panels && H9ArpUi_On() && H9ArpInv_Wanted() ? "2" : "0";
	if (s_cvInfo && (!s_cvInfo->string || 0 != strcmp(s_cvInfo->string, want)))
		gEngfuncs.Cvar_Set("_h9shop", want);
}

bool H9ArpShop_IsUp()
{
	return Up();
}

bool H9ArpShop_Window(int& x, int& y, int& w, int& h)
{
	if (!Up() || s_L.win.w <= 0)
		return false;
	x = s_L.win.x;
	y = s_L.win.y;
	w = s_L.win.w;
	h = s_L.win.h;
	return true;
}

void H9ArpShop_HandleMouse(int buttons)
{
	if (!Up())
		return;
	buttons = H9Win_Mouse(buttons, false);
	const int changed = buttons ^ s_iPrevButtons;
	const bool pressed = (changed & buttons & ~s_iIgnoreButtons & 1) != 0, released = (changed & ~buttons & 1) != 0;
	s_iPrevButtons = buttons;
	s_iIgnoreButtons &= buttons; // a button let go is no longer ignored
	int mx = 0, my = 0;
	IN_GetMousePos(&mx, &my);
	MouseTo(mx, my);
	if (pressed && s_L.win.w > 0)
	{
		// the head and its buttons are the shop's; under it the implants have their own
		if (s_shop.clinic && !s_ui.at.rolled && s_L.win.Has(mx, my) && my >= s_L.win.y + s_L.S(HEAD))
			s_clinic.Press(s_shop, H9ArpInv_Model(), s_C, s_ui, mx, my, gHUD.m_flTime);
		else
			s_ui.Press(s_shop, s_L, s_things, s_iThings, mx, my, gHUD.m_flTime);
	}
	if (released)
		s_ui.Release(s_shop, s_L, gHUD.m_flTime);
	Process();
}

bool H9ArpShop_KeyInput(bool down, int keynum, const char* binding)
{
	if (!Up())
		return false;
	static const int pad[] = {K_KP_INS, K_KP_END, K_KP_DOWNARROW, K_KP_PGDN, K_KP_LEFTARROW, K_KP_5, K_KP_RIGHTARROW, K_KP_HOME, K_KP_UPARROW, K_KP_PGUP};
	int key = SK_NONE, digit = 0;
	switch (keynum)
	{
	case K_ESCAPE: key = SK_ESC; break;
	case K_ENTER:
	case K_KP_ENTER: key = SK_ENTER; break;
	case K_BACKSPACE: key = SK_BACK; break;
	case K_TAB: key = SK_TAB; break;
	case K_MWHEELUP: key = SK_WHEEL_UP; break;
	case K_MWHEELDOWN: key = SK_WHEEL_DOWN; break;
	}
	if (keynum >= '0' && keynum <= '9')
		key = SK_DIGIT, digit = keynum - '0';
	for (int i = 0; i < 10; i++)
		if (keynum == pad[i])
			key = SK_DIGIT, digit = i;
	// the use key opened the shop: pressed again it closes it, as it closes a search
	if (key == SK_NONE && down && !s_ui.at.rolled && binding && !strcmp(binding, "+use"))
		key = SK_ESC;
	static bool s_bTab = false; // the scoreboard's key went to the window: its release does too, and one it did not take goes to the scoreboard
	if (key == SK_TAB && !down && !s_bTab)
		return false;
	if (key == SK_TAB)
		s_bTab = down && !s_ui.at.rolled;
	if (key == SK_NONE || (s_ui.at.rolled && key != SK_ESC))
		return false; // rolled up, it takes ESC alone; the number keys and the wheel are the game's
	// a key goes to the window on its press; its release goes nowhere
	if (down)
	{
		if (s_shop.clinic && key != SK_ESC && !s_ui.at.rolled)
		{
			if (key == SK_ENTER)
				s_clinic.Order(s_shop, H9ArpInv_Model(), s_ui, gHUD.m_flTime);
			else if (key == SK_WHEEL_UP || key == SK_WHEEL_DOWN)
				s_clinic.scroll = s_C.first + (key == SK_WHEEL_UP ? -1 : 1);
		}
		else
			s_ui.KeyDown(s_shop, s_L, key, digit, gHUD.m_flTime);
		Process();
	}
	return true;
}
// ---- end H9 ARP shop window ----------------------------------------------------------------------------------------------------------------------
