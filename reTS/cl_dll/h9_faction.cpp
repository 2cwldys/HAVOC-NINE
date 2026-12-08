// ---- H9 faction window: the engine's part ----------------------------------------------------------------------------------------
// h9_faction.h is the outline. The window is drawn by one VGUI panel over the whole screen that is deaf to input (CH9Surface), in Verdana
// (Arial with h9_customvgui 0) in the sizes the window needs on this screen; the mouse and the keys come from inputw32.cpp and the viewport as
// they do for the inventory window.

#include "hud.h"
#include "cl_util.h"
#include "ts_hud.h"
#include "keydefs.h"
#include "vgui_TeamFortressViewport.h"
#include "vgui_H9Panel.h"
#include "h9_customvgui.h"
#include "h9_faction.h"
#include "h9_faction_ui.h"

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
cvar_t* s_cvWant;
cvar_t* s_cvPlace;
bool s_bInited = false;
bool s_bShift = false;
int s_iPrevButtons = 0;
int s_iIgnoreButtons = 0;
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
	void Fill(int x, int y, int w, int h, const Col& c, int a) override
	{
		if (w > 0 && h > 0)
			Box(x, y, x + w, y + h, c.r, c.g, c.b, a);
	}
	void Text(int font, int x, int y, const char* s, const Col& c) override { CH9Surface::Text(GetFont(font, scale), x, y, s, c.r, c.g, c.b); }
	int TextW(int font, const char* s) override { return H9TextWide(GetFont(font, scale), s); }
	int Width() override { return ScreenWidth; }
	int Height() override { return ScreenHeight; }

protected:
	void paintBackground() override {}
	void paint() override { s_ui.Draw(*this, s_md, gHUD.m_flTime); }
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

void SendNow(const char* text)
{
	char cmd[128];
	snprintf(cmd, sizeof(cmd), "%s", text);
	gEngfuncs.pfnServerCmd(cmd);
}

void UpdateCursor()
{
	if (gViewPort)
		gViewPort->UpdateCursorState();
}

// Where the player has put the window goes into his settings when he lets go of it
void KeepPlace()
{
	if (!s_ui.placed || s_ui.hold)
		return;
	char text[64];
	s_ui.placed = false;
	s_ui.place.Write(text, sizeof(text));
	gEngfuncs.Cvar_Set("cl_h9_faction_place", text);
}

void Gone()
{
	s_md.open = false;
	s_ui.Release();
	KeepPlace();
	s_ui.Reset();
	s_iPrevButtons = 0;
	s_iIgnoreButtons = 0;
	ShowPanel(false);
	UpdateCursor();
}

void ProcessUi()
{
	if (s_ui.wantClose)
	{
		SendNow("h9fac close");
		Gone();
		return;
	}
	if (!s_ui.cmd[0])
		return;
	const float now = gHUD.m_flTime;
	if (now - s_flCmdStart >= 1.0f || now < s_flCmdStart)
	{
		s_flCmdStart = now;
		s_iCmdCount = 0;
	}
	if (s_iCmdCount++ < CMD_RATE)
		SendNow(s_ui.cmd);
	s_ui.cmd[0] = 0;
}

int __MsgFunc_H9FacWin(const char* pszName, int iSize, void* pbuf)
{
	if (iSize <= 0 || iSize > MSG_MAX || !H9Faction_Wanted())
		return 1;
	const float now = gHUD.m_flTime;
	if (now - s_flMsgStart >= 1.0f || now < s_flMsgStart)
	{
		s_flMsgStart = now;
		s_iMsgCount = 0;
	}
	if (++s_iMsgCount > MSG_RATE)
		return 1;

	switch (s_md.OnMessage(pbuf, iSize, now))
	{
	case Model::EV_OPEN:
		s_ui.Reset();
		s_ui.place.Read(s_cvPlace ? s_cvPlace->string : "");
		s_ui.Follow(s_md);
		s_iPrevButtons = mouse_oldbuttonstate;
		s_iIgnoreButtons = mouse_oldbuttonstate; // a button that was down when the window came up is not a click on it
		ShowPanel(true);
		UpdateCursor();
		break;
	case Model::EV_STATE:
	case Model::EV_PEOPLE:
	case Model::EV_LIST:
		s_ui.Follow(s_md);
		break;
	case Model::EV_CLOSE:
		Gone();
		break;
	default:
		break;
	}
	return 1;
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
		const bool wasOpen = s_md.open;
		s_md.Clear();
		if (wasOpen)
			Gone();
		return true;
	}
	void InitHUDData() override { VidInit(); }
	void Think() override
	{
		if (!s_md.open)
			return;
		// the window is not for the dead, the spectators or an intermission
		if (TSHud_PlayerPartsHidden() || gHUD.m_iIntermission)
		{
			s_ui.wantClose = true;
			ProcessUi();
			return;
		}
		ShowPanel(true);
		int mx = 0, my = 0;
		IN_GetMousePos(&mx, &my);
		s_ui.MouseMove(s_md, mx, my);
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
	gEngfuncs.pfnHookUserMsg("H9FacWin", __MsgFunc_H9FacWin);
	gEngfuncs.pfnAddCommand("cl_h9_faction", CmdToggle);
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}

void H9Faction_VidInit()
{
	s_Hud.VidInit();
}

bool H9Faction_IsUp()
{
	return s_md.open;
}

bool H9Faction_Window(int& x, int& y, int& w, int& h)
{
	if (!s_md.open)
		return false;
	s_ui.Window(ScreenWidth, ScreenHeight, x, y, w, h);
	return true;
}

bool H9Faction_Wanted()
{
	return s_cvWant == nullptr || s_cvWant->value != 0.0f;
}

void H9Faction_HandleMouse(int buttons)
{
	if (!s_md.open)
		return;
	const int changed = buttons ^ s_iPrevButtons;
	const bool pressed = (changed & buttons & ~s_iIgnoreButtons & 1) != 0;
	s_iPrevButtons = buttons;
	s_iIgnoreButtons &= buttons; // a button let go is no longer ignored

	int mx = 0, my = 0;
	IN_GetMousePos(&mx, &my);
	if (!(buttons & 1))
	{
		s_ui.Release();
		KeepPlace();
	}
	if (pressed)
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
