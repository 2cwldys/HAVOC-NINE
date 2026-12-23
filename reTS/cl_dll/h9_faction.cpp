// ---- H9 faction window: the engine's part ----------------------------------------------------------------------------------------
// h9_faction.h is the outline. The window is drawn by one VGUI panel over the whole screen that is deaf to input (CH9Surface), in Verdana
// (Arial with h9_customvgui 0) in the sizes the window needs on this screen; the mouse and the keys come from inputw32.cpp and the viewport as
// they do for the inventory window.

#include "hud.h"
#include "h9_vidinit.h" // H9: a new size of the window is no new map
#include "cl_util.h"
#include "ts_hud.h"
#include "keydefs.h"
#include "vgui_TeamFortressViewport.h"
#include "vgui_H9Panel.h"
#include "h9_customvgui.h"
#include "h9_faction.h"
#include "h9_faction_ui.h"
#include "h9_bank_ui.h"
#include "h9_rank_ui.h"
#include "h9_facwin_v2.h" // the same three windows in the new look (H9ArpUi_On)
#include "h9_cmdui_engine.h" // H9CmdUi_ArpFrame
#include "h9_arpinv.h"
#include "h9_windows.h" // where the window lies among H9's others, and which of them is in front
#include "h9_minimize.h" // its "_": the window is hidden, and a tab at the top of the screen brings it back; its "^" rolls it up

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void IN_GetMousePos(int* mx, int* my);
extern int mouse_oldbuttonstate; // inputw32.cpp: the mouse buttons as the last IN_MouseEvent saw them

namespace
{
using namespace h9fac;

const int MSG_MAX = 192;  // bytes a message of the server may have
const int MSG_RATE = 160; // messages a second that are read: a hundred members, and who can be invited
const int CMD_RATE = 7;   // commands a second that are sent (the server takes eight)

Model s_md;
Ui s_ui;
BankModel s_bank;
BankUi s_bankUi;
RankModel s_rank;
RankUi s_rankUi;
cvar_t* s_cvWant;
cvar_t* s_cvPlace;
cvar_t* s_cvBank;
cvar_t* s_cvBankPlace;
cvar_t* s_cvBankInfo; // _h9bank: the userinfo key the server reads, 1 or 0
cvar_t* s_cvRank;
cvar_t* s_cvRankPlace;
cvar_t* s_cvRankInfo; // _h9rank: 2, the message this game reads, or empty, which takes no room in the userinfo
bool s_bInited = false;
bool s_bShift = false;
int s_iPrevButtons = 0;
int s_iIgnoreButtons = 0;
int s_iWin = -1, s_iBankWin = -1, s_iRankWin = -1; // H9Win_Add
bool s_bMin = false; // the open window is minimized (h9_minimize.h): hidden, and still open on the server
float s_flMsgStart = 0.0f;
int s_iMsgCount = 0;
float s_flCmdStart = 0.0f;
int s_iCmdCount = 0;

// ---- the fonts --------------------------------------------------------------------------------------------------------------------

// A font is made when it is first needed at a size, and kept: VGUI frees none. There is room for every step the window has when it is made smaller; with
// all of it taken, the nearest one there is.
struct FontSlot
{
	int tall;
	bool bold, stock;
	vgui::Font* font;
};
FontSlot s_fonts[FONTS * 16];
int s_numFonts = 0;

vgui::Font* GetFont(int which, float s)
{
	const bool stock = h9customvgui::Stock(), bold = FONT_DEF[which].bold;
	float em = FONT_DEF[which].size * s;
	if (em < 9.0f)
		em = 9.0f;
	const int tall = (int)(em * 1.215f + 0.5f); // the height of a line of letters of that size
	int best = 0, off = 100000;
	for (int i = 0; i < s_numFonts; i++)
	{
		const int d = abs(s_fonts[i].tall - tall) + (s_fonts[i].bold != bold ? 1000 : 0) + (s_fonts[i].stock != stock ? 1000 : 0);
		if (!d)
			return s_fonts[i].font;
		if (d < off)
		{
			off = d;
			best = i;
		}
	}
	if (s_numFonts >= (int)(sizeof(s_fonts) / sizeof(s_fonts[0])))
		return s_fonts[best].font;
	FontSlot& f = s_fonts[s_numFonts++];
	f.tall = tall;
	f.bold = bold;
	f.stock = stock;
	f.font = new vgui::Font(stock ? h9customvgui::StockFace("Arial") : "Verdana", tall, 0, 0.0f, bold ? 700 : 400, false, false, false, false);
	return f.font;
}

// ---- the panel --------------------------------------------------------------------------------------------------------------------

class CH9FactionPanel : public CH9Surface, public h9fac::Canvas
{
public:
	// a window rolled up (stopY) is drawn down to the end of its title bar
	void Fill(int x, int y, int w, int h, const Col& c, int a) override
	{
		if (stopY > 0 && y + h > stopY)
			h = stopY - y;
		if (w > 0 && h > 0)
			Box(x, y, x + w, y + h, c.r, c.g, c.b, a);
	}
	void Text(int font, int x, int y, const char* s, const Col& c) override
	{
		if (stopY <= 0 || y < stopY)
			CH9Surface::Text(GetFont(font, scale), x, y, s, c.r, c.g, c.b);
	}
	int TextW(int font, const char* s) override { return H9TextWide(GetFont(font, scale), s); }
	int Width() override { return ScreenWidth; }
	int Height() override { return ScreenHeight; }

protected:
	void paintBackground() override {}
	void paint() override
	{
		if (H9ArpUi_On())
		{
			CanvasV2 look(H9CmdUi_ArpFrame());
			PaintOn(look);
		}
		else
			PaintOn(*this);
	}

private:
	static void PaintOn(h9fac::Canvas& c)
	{
		if (s_bank.open)
			s_bankUi.Draw(c, s_bank, gHUD.m_flTime);
		else if (s_rank.open)
			s_rankUi.Draw(c, s_rank, gHUD.m_flTime);
		else
			s_ui.Draw(c, s_md, gHUD.m_flTime);
	}
};

CH9FactionPanel* s_pPanel = nullptr;
vgui::Panel* s_pParent = nullptr;

void ShowPanel(bool show)
{
	if (show && gViewPort && (!s_pPanel || s_pParent != gViewPort))
	{
		s_pParent = gViewPort;
		s_pPanel = new CH9FactionPanel();
		s_pPanel->setParent(gViewPort);
	}
	if (!s_pPanel)
		return;
	if (show)
		s_pPanel->setBounds(0, 0, ScreenWidth, ScreenHeight);
	if (s_pPanel->isVisible() != show)
		s_pPanel->setVisible(show);
}

// ---- open, close, commands --------------------------------------------------------------------------------------------------------

bool BankWanted()
{
	return s_cvBank == nullptr || s_cvBank->value != 0.0f;
}

bool RanksWanted()
{
	return (s_cvRank == nullptr || s_cvRank->value != 0.0f) && !h9customvgui::Stock();
}

void SendNow(const char* text)
{
	char cmd[128];
	snprintf(cmd, sizeof(cmd), "%s", text);
	gEngfuncs.pfnServerCmd(cmd);
}

// One of the windows is open on the server, minimized or not
bool AnyOpen()
{
	return s_md.open || s_bank.open || s_rank.open;
}

// The kind of the open window, for the strip of minimized windows
int OpenKind()
{
	return s_bank.open ? h9min::BANK : s_rank.open ? h9min::RANK : h9min::FACTION;
}

// The open window is rolled up to its title bar (h9_minimize.h)
bool OpenRolled()
{
	return s_bank.open ? s_bankUi.rolled : s_rank.open ? s_rankUi.rolled : s_md.open && s_ui.rolled;
}

void UpdateCursor()
{
	if (gViewPort)
		gViewPort->UpdateCursorState();
}

// Where the player has put the window goes into his settings when he lets go of it
template <class T>
void KeepPlace(T& ui, const char* cvar)
{
	if (!ui.placed || ui.hold)
		return;
	char text[64];
	ui.placed = false;
	ui.place.Write(text, sizeof(text));
	gEngfuncs.Cvar_Set(cvar, text);
}

void KeepPlaces()
{
	KeepPlace(s_ui, "cl_h9_faction_place");
	KeepPlace(s_bankUi, "cl_h9_bank_place");
	KeepPlace(s_rankUi, "cl_h9_rank_place");
}

void ReleaseAll()
{
	s_ui.Release();
	s_bankUi.Release();
	s_rankUi.Release();
	KeepPlaces();
}

// Where the open window lies among the others. One the player has put nowhere, or where this screen is not, finds its room itself.
template <class T>
void Lay(T& ui, int win)
{
	int x, y, w, h;
	ui.ax = ui.ay = 0;
	H9Faction_Window(x, y, w, h);
	if (H9Win_On() && !ui.hold && ui.OffScreen(w, h, ScreenWidth, ScreenHeight))
	{
		ui.place.Clear();
		H9Faction_Window(x, y, w, h);
	}
	const int ox = x, oy = y;
	H9Win_Panel(win, s_pPanel);
	H9Win_Show(win, w, h, x, y, ui.place.sw ? 1 : 0);
	ui.ax = x - ox;
	ui.ay = y - oy;
}

// The inventory window is open too, and in front of this one: the mouse and the keys are its
bool InventoryFirst()
{
	return H9ArpInv_IsUp() && H9ArpInv_Over(s_bank.open ? s_iBankWin : s_rank.open ? s_iRankWin : s_iWin);
}

// None of the windows is open any more
void Gone()
{
	if (s_bMin)
		H9Min_Gone(OpenKind(), "");
	s_bMin = false;
	s_md.open = s_bank.open = s_rank.open = false;
	ReleaseAll();
	s_ui.Reset();
	s_bankUi.Reset();
	s_rankUi.Reset();
	s_iPrevButtons = 0;
	s_iIgnoreButtons = 0;
	ShowPanel(false);
	UpdateCursor();
}

// One window is open at a time: the others close for the one that comes up
void CloseOthers(const bool& stays)
{
	struct
	{
		bool& open;
		const char* cmd;
	} const all[] = {{s_md.open, "h9fac close"}, {s_bank.open, "h9bank close"}, {s_rank.open, "h9rank close"}};
	ReleaseAll();
	for (const auto& k : all)
		if (k.open && &k.open != &stays)
		{
			SendNow(k.cmd);
			k.open = false;
		}
}

// A window comes up. The one that was minimized is gone from the strip: the server shows it again, or another took its place
void Up()
{
	if (s_bMin)
		H9Min_GoneKind(h9min::FACTION), H9Min_GoneKind(h9min::BANK), H9Min_GoneKind(h9min::RANK);
	s_bMin = false;
	H9Min_Opened(OpenKind(), "");
	s_iPrevButtons = mouse_oldbuttonstate;
	s_iIgnoreButtons = mouse_oldbuttonstate; // a button that was down when the window came up is not a click on it
	ShowPanel(true);
	UpdateCursor();
}

void ProcessUi()
{
	if (s_bank.open ? s_bankUi.wantClose : s_rank.open ? s_rankUi.wantClose : s_ui.wantClose)
	{
		SendNow(s_bank.open ? "h9bank close" : s_rank.open ? "h9rank close" : "h9fac close");
		Gone();
		return;
	}
	bool& min = s_bank.open ? s_bankUi.wantMin : s_rank.open ? s_rankUi.wantMin : s_ui.wantMin;
	if (min)
	{
		min = false;
		H9Min_Minimize(OpenKind(), ""); // hides it through MinShow
		return;
	}
	char* cmd = s_bank.open ? s_bankUi.cmd : s_rank.open ? s_rankUi.cmd : s_ui.cmd;
	if (!cmd[0])
		return;
	const float now = gHUD.m_flTime;
	if (now - s_flCmdStart >= 1.0f || now < s_flCmdStart)
	{
		s_flCmdStart = now;
		s_iCmdCount = 0;
	}
	if (s_iCmdCount++ < CMD_RATE)
		SendNow(cmd);
	cmd[0] = 0;
}

// Whether a message of the server is read
bool Takes(int iSize)
{
	if (iSize <= 0 || iSize > MSG_MAX)
		return false;
	const float now = gHUD.m_flTime;
	if (now - s_flMsgStart >= 1.0f || now < s_flMsgStart)
	{
		s_flMsgStart = now;
		s_iMsgCount = 0;
	}
	return ++s_iMsgCount <= MSG_RATE;
}

int __MsgFunc_H9BankWin(const char* pszName, int iSize, void* pbuf)
{
	if (!BankWanted() || !Takes(iSize))
		return 1;
	switch (s_bank.OnMessage(pbuf, iSize, gHUD.m_flTime))
	{
	case BankModel::EV_OPEN:
		CloseOthers(s_bank.open);
		s_bankUi.Reset();
		s_bankUi.place.Read(s_cvBankPlace ? s_cvBankPlace->string : "");
		Up();
		break;
	case BankModel::EV_CLOSE:
		if (!AnyOpen())
			Gone();
		break;
	default:
		break;
	}
	return 1;
}

int __MsgFunc_H9RankWin(const char* pszName, int iSize, void* pbuf)
{
	if (!RanksWanted() || !Takes(iSize))
		return 1;
	switch (s_rank.OnMessage(pbuf, iSize, gHUD.m_flTime))
	{
	case RankModel::EV_OPEN:
		CloseOthers(s_rank.open);
		s_rankUi.Reset();
		s_rankUi.place.Read(s_cvRankPlace ? s_cvRankPlace->string : "");
		s_rankUi.Open(s_rank);
		Up();
		break;
	case RankModel::EV_CLOSE:
		if (!AnyOpen())
			Gone();
		break;
	default:
		break;
	}
	return 1;
}

int __MsgFunc_H9FacWin(const char* pszName, int iSize, void* pbuf)
{
	if (!H9Faction_Wanted() || !Takes(iSize))
		return 1;
	switch (s_md.OnMessage(pbuf, iSize, gHUD.m_flTime))
	{
	case Model::EV_OPEN:
		CloseOthers(s_md.open);
		s_ui.Reset();
		s_ui.place.Read(s_cvPlace ? s_cvPlace->string : "");
		s_ui.Follow(s_md);
		Up();
		break;
	case Model::EV_STATE:
	case Model::EV_PEOPLE:
	case Model::EV_LIST:
		s_ui.Follow(s_md);
		break;
	case Model::EV_CLOSE:
		if (!AnyOpen())
			Gone();
		break;
	default:
		break;
	}
	return 1;
}

// ---- minimized (h9_minimize.h): the window is hidden and stays open on the server; its tab at the top of the screen shows it again ----

void MinShow(const char* id, bool shown)
{
	if (!AnyOpen())
		return;
	if (!shown)
	{
		s_bMin = true;
		ReleaseAll();
		ShowPanel(false);
		UpdateCursor();
		return;
	}
	if (!s_bMin)
		return;
	s_bMin = false;
	Up();
}

bool MinUp(const char* id)
{
	return H9Faction_IsUp();
}

const char* MinTitle(const char* id)
{
	if (s_bank.open)
		return (s_bank.flags & BF_ATM) ? "ATM" : "Bank";
	return s_rank.open ? "Ranks" : "Faction";
}

// ---- rolled up (h9_minimize.h): the open window is its title bar alone, where it stands, and still works ------------------------------

bool RollIs(const char* id)
{
	return AnyOpen() && OpenRolled();
}

void RollTo(const char* id, bool rolled)
{
	if (s_bank.open)
		s_bankUi.Roll(rolled);
	else if (s_rank.open)
		s_rankUi.Roll(rolled);
	else if (s_md.open)
		s_ui.Roll(rolled);
}

// ---- the HUD element: no picture of its own, the panel has it ---------------------------------------------------------------------

class CHudH9Faction : public CHudBase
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
		const bool wasOpen = AnyOpen();
		s_md.Clear();
		s_bank.Clear();
		s_rank.Clear();
		if (wasOpen)
			Gone();
		return true;
	}
	void InitHUDData() override { VidInit(); }
	void Think() override
	{
		s_ui.minimizable = s_bankUi.minimizable = s_rankUi.minimizable = H9Min_On();
		if (!H9Min_On() && (s_ui.rolled || s_bankUi.rolled || s_rankUi.rolled))
		{
			s_ui.Roll(false);
			s_bankUi.Roll(false);
			s_rankUi.Roll(false);
		}
		if (!H9Faction_IsUp())
			return;
		// the window is not for the dead, the spectators or an intermission
		if (TSHud_PlayerPartsHidden() || gHUD.m_iIntermission || (s_bank.open && !BankWanted()) || (s_rank.open && !RanksWanted()))
		{
			s_ui.wantClose = s_bankUi.wantClose = s_rankUi.wantClose = true;
			ProcessUi();
			return;
		}
		ShowPanel(true);
		int mx = 0, my = 0;
		IN_GetMousePos(&mx, &my);
		if (s_bank.open)
		{
			s_bankUi.MouseMove(s_bank, mx, my);
			Lay(s_bankUi, s_iBankWin);
		}
		else if (s_rank.open)
		{
			s_rankUi.MouseMove(s_rank, mx, my);
			Lay(s_rankUi, s_iRankWin);
		}
		else
		{
			s_ui.MouseMove(s_md, mx, my);
			Lay(s_ui, s_iWin);
		}
	}
	bool Draw(float flTime) override { return true; }
};
CHudH9Faction s_Hud;

// cl_h9_faction: opens the window, or closes it
void CmdToggle()
{
	if (s_md.open)
	{
		s_ui.wantClose = true;
		ProcessUi();
	}
	else if (H9Faction_Wanted())
		SendNow("h9fac open");
	else
		gEngfuncs.Con_Printf("cl_h9_factionwin is 0: your faction stays the text menu (say /faction)\n");
}
} // namespace

void H9Faction_Init()
{
	if (s_bInited)
		return;
	s_bInited = true;
	s_cvWant = CVAR_CREATE("cl_h9_factionwin", "1", FCVAR_ARCHIVE);
	s_cvPlace = CVAR_CREATE("cl_h9_faction_place", "", FCVAR_ARCHIVE); // "": in the middle, as large as at first
	s_cvBank = CVAR_CREATE("cl_h9_bankwin", "1", FCVAR_ARCHIVE);
	s_cvBankPlace = CVAR_CREATE("cl_h9_bank_place", "", FCVAR_ARCHIVE);
	s_cvBankInfo = CVAR_CREATE("_h9bank", "0", 0);
	s_cvRank = CVAR_CREATE("cl_h9_rankwin", "1", FCVAR_ARCHIVE);
	s_cvRankPlace = CVAR_CREATE("cl_h9_rank_place", "", FCVAR_ARCHIVE);
	s_cvRankInfo = CVAR_CREATE("_h9rank", "", 0);
	gEngfuncs.pfnHookUserMsg("H9BankWin", __MsgFunc_H9BankWin);
	gEngfuncs.pfnHookUserMsg("H9FacWin", __MsgFunc_H9FacWin);
	gEngfuncs.pfnHookUserMsg("H9RankWin", __MsgFunc_H9RankWin);
	gEngfuncs.pfnAddCommand("cl_h9_faction", CmdToggle);
	const H9MinOwner fac = {MinShow, MinUp, MinTitle, RollIs, RollTo};
	H9Min_Register(h9min::FACTION, fac);
	H9Min_Register(h9min::BANK, fac);
	H9Min_Register(h9min::RANK, fac);
	s_iWin = H9Win_Add("faction", h9win::WINDOW, h9win::GRIP_OWN);
	s_iBankWin = H9Win_Add("bank", h9win::WINDOW, h9win::GRIP_OWN);
	s_iRankWin = H9Win_Add("ranks", h9win::WINDOW, h9win::GRIP_OWN);
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}

void H9Faction_VidInit()
{
	if (H9VidInit_Resize())
		return;
	s_Hud.VidInit();
}

void H9Faction_ResetPlaces()
{
	s_ui.Release();
	s_bankUi.Release();
	s_rankUi.Release();
	s_ui.place.Clear();
	s_bankUi.place.Clear();
	s_rankUi.place.Clear();
	s_ui.placed = s_bankUi.placed = s_rankUi.placed = false;
	gEngfuncs.Cvar_Set("cl_h9_faction_place", "");
	gEngfuncs.Cvar_Set("cl_h9_bank_place", "");
	gEngfuncs.Cvar_Set("cl_h9_rank_place", "");
}

bool H9Faction_IsUp()
{
	return AnyOpen() && !s_bMin;
}

void H9Bank_Tell(bool panels)
{
	const char* want = panels && BankWanted() ? "1" : "0";
	if (s_cvBankInfo && (!s_cvBankInfo->string || 0 != strcmp(s_cvBankInfo->string, want)))
		gEngfuncs.Cvar_Set("_h9bank", want);
	want = panels && RanksWanted() ? "2" : "";
	if (s_cvRankInfo && (!s_cvRankInfo->string || 0 != strcmp(s_cvRankInfo->string, want)))
		gEngfuncs.Cvar_Set("_h9rank", want);
}

bool H9Faction_Window(int& x, int& y, int& w, int& h)
{
	if (s_bank.open || s_rank.open)
	{
		const arpinv::IRect r = s_bank.open ? s_bankUi.Rect(s_bank, ScreenWidth, ScreenHeight) : s_rankUi.Rect(s_rank, ScreenWidth, ScreenHeight);
		x = r.x;
		y = r.y;
		w = r.w;
		h = s_bank.open ? s_bankUi.Tall(r.h) : s_rankUi.Tall(r.h); // rolled up: the title bar alone
		return true;
	}
	if (!s_md.open)
		return false;
	s_ui.Window(ScreenWidth, ScreenHeight, x, y, w, h);
	h = s_ui.Tall(h);
	return true;
}

bool H9Faction_Wanted()
{
	return s_cvWant == nullptr || s_cvWant->value != 0.0f;
}

void H9Faction_HandleMouse(int buttons)
{
	if (!H9Faction_IsUp())
		return;
	buttons = H9Win_Mouse(buttons, InventoryFirst() && H9ArpInv_Keeps());
	if (InventoryFirst())
	{
		s_iPrevButtons = buttons;
		ReleaseAll();
		H9ArpInv_Buttons(buttons);
		return;
	}
	if (H9ArpInv_IsUp())
		H9ArpInv_SyncMouse(buttons);
	const int changed = buttons ^ s_iPrevButtons;
	const bool pressed = (changed & buttons & ~s_iIgnoreButtons & 1) != 0;
	s_iPrevButtons = buttons;
	s_iIgnoreButtons &= buttons; // a button let go is no longer ignored

	int mx = 0, my = 0;
	IN_GetMousePos(&mx, &my);
	if (!(buttons & 1))
		ReleaseAll();
	if (pressed && s_bank.open)
		s_bankUi.Press(s_bank, mx, my);
	else if (pressed && s_rank.open)
		s_rankUi.Press(s_rank, mx, my);
	else if (pressed)
		s_ui.Press(s_md, mx, my);
	ProcessUi();
}

bool H9Faction_KeyInput(bool down, int keynum)
{
	if (keynum == K_SHIFT)
	{
		s_bShift = down;
		return false; // the game sees shift as well
	}
	if (H9Faction_IsUp() && InventoryFirst())
		return false;
	if (H9Faction_IsUp() && OpenRolled())
	{
		// rolled up, it takes ESC alone, which closes it; the number keys and the wheel are the game's
		if (keynum != K_ESCAPE)
			return false;
		if (down)
		{
			(s_bank.open ? s_bankUi.wantClose : s_rank.open ? s_rankUi.wantClose : s_ui.wantClose) = true;
			ProcessUi();
		}
		return true;
	}
	if (s_bank.open)
	{
		// ESC, and the amount that is typed, on the number pad too
		static const int pad[] = {K_KP_INS, K_KP_END, K_KP_DOWNARROW, K_KP_PGDN, K_KP_LEFTARROW, K_KP_5, K_KP_RIGHTARROW, K_KP_HOME, K_KP_UPARROW, K_KP_PGUP};
		int digit = keynum >= '0' && keynum <= '9' ? keynum : 0;
		for (int i = 0; i < 10; i++)
			if (keynum == pad[i])
				digit = '0' + i;
		if (!digit && keynum != K_ESCAPE && keynum != K_BACKSPACE)
			return false;
		if (down)
		{
			if (digit)
				s_bankUi.Char(digit);
			else if (keynum == K_BACKSPACE)
				s_bankUi.Back();
			else
				s_bankUi.wantClose = true;
			ProcessUi();
		}
		return true;
	}
	if (s_rank.open)
	{
		if (keynum != K_ESCAPE)
			return false;
		if (down)
		{
			s_rankUi.wantClose = true;
			ProcessUi();
		}
		return true;
	}
	if (!s_md.open)
		return false;

	int key = FK_NONE, wheel = 0;
	switch (keynum)
	{
	case K_ESCAPE: key = FK_ESC; break;
	case K_ENTER:
	case K_KP_ENTER: key = s_ui.popup ? FK_ENTER : FK_NONE; break;
	case K_BACKSPACE: key = s_ui.Typing() ? FK_BACK : FK_NONE; break;
	case K_UPARROW: key = FK_UP; break;
	case K_DOWNARROW: key = FK_DOWN; break;
	case K_PGUP: key = FK_PGUP; break;
	case K_PGDN: key = FK_PGDN; break;
	case K_MWHEELUP: wheel = -2; break;
	case K_MWHEELDOWN: wheel = 2; break;
	}
	if (key != FK_NONE || wheel)
	{
		// a key goes to the window on its press; its release goes nowhere
		if (down)
		{
			if (wheel)
				s_ui.Wheel(s_md, wheel);
			else
				s_ui.KeyDown(s_md, key);
			ProcessUi();
		}
		return true;
	}

	// while a name is typed every key with a sign is the name's, but the console's
	if (!s_ui.Typing() || keynum < 32 || keynum > 126 || keynum == '`' || keynum == '~')
		return false;
	if (down)
	{
		int c = keynum;
		if (s_bShift)
			c = c >= 'a' && c <= 'z' ? c - 32 : c == '7' ? '&' : c == '-' || c == '\'' || c == ' ' ? c : 0;
		s_ui.Char(c);
	}
	return true;
}
// ---- end H9 faction window --------------------------------------------------------------------------------------------------------
