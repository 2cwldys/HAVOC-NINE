// ---- H9 ARP inventory and exchange: the engine's part ----------------------------------------------------------------------------
// h9_arpinv.h is the outline; the model and the rules of the clicks are h9_arpinv_model.h and h9_arpinv_ui.h, the drawing h9_arpinv_draw.h.
// Here: the two messages, the canvas that draws with FillRGBA and the HUD font (so the web client compiles this file as it is), the
// cursor, the mouse, the keys and the commands.
//
// An item's tile shows its picture: a 32 x 32 frame of sprites/h9_arpicons.spr named in sprites/h9_arpicons.txt (one line a picture: the
// item's name, a bar, the frame number; modelling/arpicons/make_arpicons.py makes both; h9_arpinv_icons.h reads the list). An item with no
// picture there is a monogram in a colour of its name. The list and the sheet are read in this element's VidInit, which CHud::VidInit calls by
// name (H9ArpInv_VidInit): the elements that register through AddHudElem are not members of CHud, and its VidInit does not walk the list.

#include "hud.h"
#include "h9_known.h"
#include "cl_util.h"
#include "ts_hud.h"
#include "cl_entity.h"
#include "keydefs.h"
#include "vgui_TeamFortressViewport.h"
#include "player_info.h"
#include "h9_arpinv.h"
#include "h9_arpinv_draw.h"
#include "h9_arpinv_v2.h" // the new look (cl_h9_arp_ui)
#include "h9_cmdui_engine.h"
#include "h9_arpinv_icons.h"
#include "h9_windows.h" // where the windows lie among H9's others
#include "h9_minimize.h" // the strip of minimized windows under the window, and the "^" that rolls a window up
#include "h9_theme.h" // the colour the player gives H9's panels in place of the purple

#include <stdio.h>
#include <string.h>

void IN_GetMousePos(int* mx, int* my);
extern int mouse_oldbuttonstate; // inputw32.cpp: the mouse buttons as the last IN_MouseEvent saw them
bool TS_VGUIMenuUp();            // vgui_TeamFortressViewport.cpp: a VGUI window that owns the cursor is up

namespace
{
using namespace arpinv;

const int MSG_MAX = 192;         // bytes a message of the server may have
const int MSG_RATE = 64;         // messages a second that are read
const int CMD_RATE = 10;         // commands a second that are sent
const float NEAR_RANGE = 170.0f; // units: who the SHOW TO list names

Model s_md;
Ui s_ui;
cvar_t* s_cvWant;
cvar_t* s_cvLook; // cl_h9_arp_ui
cvar_t* s_cvScale; // cl_h9_st_uiscale (h9_cmdui_engine.cpp)
bool s_bInited = false;
bool s_bLent = false; // the shop window has the model (H9ArpInv_Lend): this window is not shown

bool s_bLentEnds = false; // the server has closed the shop: an inventory it opens now stands in the shop's place (the doctor's implants)

// The inventory window is on the screen
bool Shown() { return s_md.open && !s_bLent; }

float s_flMsgStart = 0.0f;
int s_iMsgCount = 0;
float s_flCmdStart = 0.0f;
int s_iCmdCount = 0;
int s_iPrevButtons = 0;
int s_iIgnoreButtons = 0;
int s_iDescAsked = 0;
float s_flDescAt = -100.0f;

// the pictures of items, where there are any
const char* const ICONS_SHEET = "sprites/h9_arpicons.spr";
const char* const ICONS_LIST = "sprites/h9_arpicons.txt";
HSPRITE s_hIcons = 0;    // the sheet; 0 when it, or the list that names its frames, could not be had
IconList s_icons;        // the names of the frames
int s_iIconsBytes = -1;  // the size of the list's file, -1 when it could not be read
int s_iIconFrames = 0;   // the frames the engine says the sheet has
int s_iIconsRead = 0;    // times the list and the sheet have been asked for since the game started: a map's start, a restart of the video

// msscript's own sheet, for the items of an adventure map (msscript/icons in the repository makes it): the same form as H9's, looked in only when the
// server speaks MSInv and H9's sheet has no frame for the name. H9's sheet is never changed for it.
const char* const MS_ICONS_SHEET = "sprites/ms_icons.spr";
const char* const MS_ICONS_LIST = "sprites/ms_icons.txt";
HSPRITE s_hMsIcons = 0;
IconList s_msIcons;
int s_iMsIconFrames = 0;

// What is mounted on a gun (the CATALOG entry's flags) and whether an item is wielded or worn (MSInv MARKS): five ATTACH_PX frames, silencer, laser sight,
// flashlight, scope and the check mark of an equipped item, drawn down a tile's left edge (modelling/arpicons/make_attach_sprite.py makes the sheet). Without
// the sheet, or a frame of it (an older sheet of four), the tile has a square of each one's colour.
const char* const ATTACH_SHEET = "sprites/h9_attach.spr";
HSPRITE s_hAttach = 0;
int s_iAttachFrames = 0;
cvar_t* s_cvMsInfo; // _msinv: the userinfo key that says this client reads MSInv (MS_PROTOCOL)

// Reads one list and its sheet. A name whose frame is not one of the sheet's is not kept (its tile is a monogram), and a list with no sheet gives no
// picture at all. Returns the size of the list's file, -1 when it could not be read.
int LoadSheet(const char* list, const char* sheet, HSPRITE& h, IconList& names, int& frames)
{
	h = 0;
	frames = 0;
	names.Clear();
	int len = 0;
	byte* data = gEngfuncs.COM_LoadFile((char*)list, 5, &len);
	if (!data)
		return -1;
	h = SPR_Load(sheet);
	frames = h ? SPR_Frames(h) : 0;
	names.Parse((const char*)data, frames > 0 ? frames : -1);
	gEngfuncs.COM_FreeFile(data);
	return len;
}

void LoadIcons()
{
	s_iIconsRead++;
	s_iIconsBytes = LoadSheet(ICONS_LIST, ICONS_SHEET, s_hIcons, s_icons, s_iIconFrames);
	LoadSheet(MS_ICONS_LIST, MS_ICONS_SHEET, s_hMsIcons, s_msIcons, s_iMsIconFrames);
	s_hAttach = SPR_Load(ATTACH_SHEET);
	s_iAttachFrames = s_hAttach ? SPR_Frames(s_hAttach) : 0;
}

// ---- the canvas: this client's own drawing -------------------------------------------------------------------------------------

struct EngineCanvas : InvCanvas
{
	// Every colour is taken in the colour the player has given H9's panels (h9_theme.h: a purple moves, a red, green or yellow does not).
	// The engine's pfnFillRGBA adds the colour to the picture (additive), so a dark box darkens nothing and the world shows through the
	// window; pfnFillRGBABlend blends by the alpha, which is what the boxes of the window are drawn for. An engine without it keeps the old call.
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
	int IconFrame(const char* name) override { return s_hIcons == 0 ? -1 : s_icons.Find(name); }
	int MsIconFrame(const char* name) override { return s_hMsIcons == 0 ? -1 : s_msIcons.Find(name); }
	int MsIconSide(int frame) override { return (s_hMsIcons == 0 || frame < 0 || frame >= s_iMsIconFrames) ? 0 : SPR_Width(s_hMsIcons, frame); }
	void Icon(int frame, int x, int y) override
	{
		if (frame >= MS_FRAME0)
		{
			SPR_Set(s_hMsIcons, 255, 255, 255);
			SPR_DrawHoles(frame - MS_FRAME0, x, y, nullptr);
			return;
		}
		SPR_Set(s_hIcons, 255, 255, 255);
		SPR_DrawHoles(frame, x, y, nullptr); // index 255 is transparent
	}
	bool AttachIcon(int index, int x, int y) override
	{
		if (s_hAttach == 0 || index < 0 || index >= s_iAttachFrames)
			return false;
		SPR_Set(s_hAttach, 255, 255, 255);
		SPR_DrawHoles(index, x, y, nullptr); // index 255 is transparent
		return true;
	}
	// a tier's colour is the tier's whatever colour the player gives the panels
	void FillExact(int x, int y, int w, int h, int r, int g, int b, int a) override
	{
		if (gEngfuncs.pfnFillRGBABlend)
			gEngfuncs.pfnFillRGBABlend(x, y, w, h, r, g, b, a);
		else
			FillRGBA(x, y, w, h, r, g, b, a);
	}
	void TextExact(int x, int y, int maxX, const char* s, int r, int g, int b) override { TSHud_DrawString(x, y, maxX, s, r, g, b); }
};
EngineCanvas s_Canvas;

// The painter of the new look at the scale its windows have
cmdui::Ui& NewUi()
{
	cmdui::Ui& u = H9CmdUi_ArpFrame();
	u.ScaleTo(NewScale(ScreenWidth, ScreenHeight));
	return u;
}

int MeasureHook(const char* s)
{
	if (H9ArpUi_On())
		return NewUi().TextW(s, cmdui::F_BODY, 22);
	return s_Canvas.TextW(s);
}

// BuildLayout asks this first: the new look's layout while it is on
bool LayoutHook(InvLayout& L, const Model& md, int sw, int sh, int scroll, int sscroll, const WinOffsets* off, int cscroll)
{
	if (!H9ArpUi_On())
		return false;
	g_newUser = s_cvScale ? s_cvScale->value : 1.0f;
	return LayoutNew(L, md, sw, sh, scroll, sscroll, off, cscroll);
}

InvLayout CurrentLayout()
{
	return BuildLayout(s_md, ScreenWidth, ScreenHeight, s_Canvas.CharH(), s_ui.scroll, s_ui.sScroll, &s_ui.win, s_ui.cScroll);
}

// ---- the place among H9's other windows ----------------------------------------------------------------------------------------------

int s_iWins[WINS] = {-1, -1, -1, -1}; // H9Win_Add: the inventory, the exchange, the search, the crafting bench

const IRect& WindowOf(const InvLayout& L, int which)
{
	return which == 0 ? L.win : (which == 1 ? L.twin : (which == 3 ? L.cwin : L.swin));
}

// The window beside the inventory window, 0 for none
int Beside(const InvLayout& L)
{
	return L.Beside();
}

// Once a frame while the window is open: where it and the one beside it lie. While the player has put neither anywhere they look for room as one.
void PlaceWindows()
{
	if (!H9Win_On())
		return;
	if (s_ui.winDrag >= 0)
	{
		const InvLayout L = CurrentLayout();
		for (int i = 0; i < WINS; i++)
		{
			IRect r = WindowOf(L, i);
			if (i == 0 || i == Beside(L))
				H9Win_Show(s_iWins[i], r.w, r.h, r.x, r.y, 1);
		}
		return;
	}
	InvLayout L = BuildLayout(s_md, ScreenWidth, ScreenHeight, s_Canvas.CharH(), s_ui.scroll, s_ui.sScroll, nullptr, s_ui.cScroll);
	ApplyRolls(L, s_ui.win); // a window rolled up takes the room of its title bar alone
	const int other = Beside(L);
	const IRect own[2] = {L.win, WindowOf(L, other)};
	IRect at[2] = {own[0], own[1]};
	if (other && !H9Win_Placed(s_iWins[0]) && !H9Win_Placed(s_iWins[other]))
	{
		const int x0 = own[0].x < own[1].x ? own[0].x : own[1].x, y0 = own[0].y < own[1].y ? own[0].y : own[1].y;
		const int x1 = own[0].R() > own[1].R() ? own[0].R() : own[1].R(), y1 = own[0].B() > own[1].B() ? own[0].B() : own[1].B();
		int x = x0, y = y0;
		H9Win_Show(s_iWins[0], x1 - x0, y1 - y0, x, y);
		for (IRect& r : at)
			ShiftRect(r, x - x0, y - y0);
		H9Win_Is(s_iWins[0], at[0].x, at[0].y, at[0].w, at[0].h);
		H9Win_Show(s_iWins[other], at[1].w, at[1].h, at[1].x, at[1].y, 2);
	}
	else
	{
		H9Win_Show(s_iWins[0], at[0].w, at[0].h, at[0].x, at[0].y);
		if (other)
			H9Win_Show(s_iWins[other], at[1].w, at[1].h, at[1].x, at[1].y);
	}
	s_ui.win.dx[0] = at[0].x - own[0].x;
	s_ui.win.dy[0] = at[0].y - own[0].y;
	if (other)
	{
		s_ui.win.dx[other] = at[1].x - own[1].x;
		s_ui.win.dy[other] = at[1].y - own[1].y;
	}
	s_ui.invFront = other && H9Win_Over(s_iWins[0], s_iWins[other]);
}

// The mouse is here. A window it holds by the title bar goes with it, and its place is kept; the one beside it keeps its own.
void MouseTo(int mx, int my)
{
	const InvLayout L = CurrentLayout();
	const int held = s_ui.winDrag;
	s_ui.MouseMove(s_md, held >= 0 ? L : LayoutAt(L, s_ui.invFront, mx, my), mx, my);
	if (held < 0 || !H9Win_On())
		return;
	const InvLayout N = CurrentLayout();
	const IRect &a = WindowOf(L, held), &b = WindowOf(N, held);
	if (a.x == b.x && a.y == b.y)
		return;
	for (int i = 0; i < WINS; i++)
		if (i == 0 || i == Beside(N))
		{
			const IRect& r = WindowOf(N, i);
			H9Win_Put(s_iWins[i], r.x, r.y, r.w, r.h);
		}
}

// ---- commands ---------------------------------------------------------------------------------------------------------------------

void SendNow(const char* text)
{
	char cmd[128];
	snprintf(cmd, sizeof(cmd), "%s", text);
	gEngfuncs.pfnServerCmd(cmd);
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
		SendNow(s_ui.out[sent].text);
		s_iCmdCount++;
		sent++;
	}
	// what the second's budget could not carry waits for the next frame
	for (int i = sent; i < s_ui.nout; i++)
		s_ui.out[i - sent] = s_ui.out[i];
	s_ui.nout -= sent;
}

// ---- open and close ---------------------------------------------------------------------------------------------------------------

void UpdateCursor()
{
	if (gViewPort)
		gViewPort->UpdateCursorState();
}

void CloseWindow(bool tell)
{
	if (s_md.open && tell)
		SendNow("h9inv close"); // the server ends a search that was open with it
	s_md.open = false;
	s_bLent = false;
	s_md.ClearSearch();
	s_md.ClearCraft();
	s_ui.Reset();
	s_ui.win.Forget(false, false, false);
	s_iPrevButtons = 0;
	s_iIgnoreButtons = 0;
	UpdateCursor();
}

void ProcessUi()
{
	if (s_ui.wantClose)
	{
		s_ui.wantClose = false;
		if (s_md.trade.open)
			SendNow("h9inv x cancel");
		CloseWindow(true);
		return;
	}
	if (s_ui.wantSearchClose)
	{
		// the player ended the search (its command is in the queue): the window goes at once, and the server's answer finds nothing open
		s_ui.wantSearchClose = false;
		s_md.ClearSearch();
		s_ui.EndSearch();
	}
	if (s_ui.wantCraftClose)
	{
		s_md.ClearCraft();
		s_ui.EndCraft();
	}
	FlushCommands();
}

// ---- the messages -----------------------------------------------------------------------------------------------------------------

bool MessageAllowed(int size)
{
	if (size <= 0 || size > MSG_MAX)
		return false;
	const float now = gHUD.m_flTime;
	if (now - s_flMsgStart >= 1.0f || now < s_flMsgStart)
	{
		s_flMsgStart = now;
		s_iMsgCount = 0;
	}
	return ++s_iMsgCount <= MSG_RATE;
}

// The shop window gives the inventory back, and it is wanted: the window comes up as if it had just been opened
void Reveal()
{
	s_bLent = false;
	s_ui.Reset();
	s_ui.win.Forget(false, false, false);
	if (!s_md.open)
		return;
	H9Min_Opened(h9min::INVENTORY, "");
	s_iPrevButtons = mouse_oldbuttonstate;
	s_iIgnoreButtons = mouse_oldbuttonstate;
	UpdateCursor();
}

int __MsgFunc_H9Inv(const char* pszName, int iSize, void* pbuf)
{
	if (!MessageAllowed(iSize) || !H9ArpInv_Wanted())
		return 1;
	const bool wasOpen = s_md.open;
	const bool opened = s_md.OnInv(pbuf, iSize, gHUD.m_flTime);
	if (opened && s_bLent)
	{
		if (s_bLentEnds)
			Reveal();
	}
	else if (opened && !wasOpen)
	{
		s_ui.Reset();
		s_ui.win.Forget(false, false, false);
		H9Min_Opened(h9min::INVENTORY, "");
		s_iPrevButtons = mouse_oldbuttonstate;
		s_iIgnoreButtons = mouse_oldbuttonstate; // a button that was down when the window came up is not a click on it
		UpdateCursor();
	}
	else if (wasOpen && !s_md.open)
	{
		s_ui.Reset();
		s_ui.win.Forget(false, false, false);
		UpdateCursor();
	}
	return 1;
}

// MSInv: msscript's server on an adventure map, to a game that says _msinv (h9_arpinv_model.h, OnMs)
int __MsgFunc_MSInv(const char* pszName, int iSize, void* pbuf)
{
	if (!MessageAllowed(iSize) || !H9ArpInv_Wanted())
		return 1;
	const int bag = s_md.ms.bag;
	s_md.OnMs(pbuf, iSize, gHUD.m_flTime);
	if (s_md.ms.bag != bag)
		s_ui.Reset(); // the other bag: what was selected or held is not in it
	return 1;
}

int __MsgFunc_H9Trade(const char* pszName, int iSize, void* pbuf)
{
	if (!MessageAllowed(iSize) || !H9ArpInv_Wanted())
		return 1;
	const bool opened = s_md.OnTrade(pbuf, iSize, gHUD.m_flTime);
	if (opened && s_md.trade.open && !s_md.open)
		SendNow("h9inv open"); // the exchange needs the inventory to drag from: the snapshot opens the window
	return 1;
}

int __MsgFunc_H9Search(const char* pszName, int iSize, void* pbuf)
{
	if (!MessageAllowed(iSize) || !H9ArpInv_Wanted())
		return 1;
	const bool opened = s_md.OnSearch(pbuf, iSize, gHUD.m_flTime);
	if (opened)
	{
		// a search of another player, or the snapshot sent again: his cells are new, so what the window held of the last ones goes
		s_ui.EndSearch();
		if (!s_md.open)
			SendNow("h9inv open"); // the search stands beside the inventory: the snapshot opens the window
	}
	else if (!s_md.search.open)
	{
		s_ui.EndSearch(); // a CLOSE
	}
	return 1;
}

int __MsgFunc_H9Craft(const char* pszName, int iSize, void* pbuf)
{
	if (!MessageAllowed(iSize) || !H9ArpInv_Wanted())
		return 1;
	const bool was = s_md.craft.open;
	if (s_md.OnCraft(pbuf, iSize, gHUD.m_flTime) || (was && !s_md.craft.open))
		s_ui.EndCraft();
	return 1;
}

// ---- who is near ------------------------------------------------------------------------------------------------------------------

int NearPlayers(Near* out, int max)
{
	cl_entity_t* lp = gEngfuncs.GetLocalPlayer();
	if (!lp)
		return 0;
	int n = 0;
	const int maxClients = gEngfuncs.GetMaxClients();
	for (int i = 1; i <= maxClients && n < max; i++)
	{
		if (i == lp->index)
			continue;
		cl_entity_t* e = gEngfuncs.GetEntityByIndex(i);
		if (!e || !e->player || !g_PlayerInfoList[i].name || !g_PlayerInfoList[i].name[0])
			continue;
		if (e->curstate.messagenum < lp->curstate.messagenum) // not in this frame's view: out of range or sight
			continue;
		const Vector d = e->origin - lp->origin;
		if (d.Length() > NEAR_RANGE)
			continue;
		out[n].index = i;
		strncpy(out[n].name, H9Known_Name(i, g_PlayerInfoList[i].name), NAME_LEN - 1);
		out[n].name[NAME_LEN - 1] = 0;
		n++;
	}
	return n;
}

// ---- the test window --------------------------------------------------------------------------------------------------------------

// cl_h9_arpinv_test draws, for a few seconds and by the very painter the window is drawn with, a window of tiles of a handful of items and one of an item
// that has no picture: what the pictures look like in this engine, with no server and no item needed.
struct TestWindow
{
	Model md;
	Ui ui;
	float until;
};
TestWindow* s_pTest = nullptr;

void EndTest()
{
	delete s_pTest;
	s_pTest = nullptr;
}

// ---- the strip of minimized windows (h9_minimize.h): under the inventory window while one is minimized, a button each ---------------

h9min::Rect s_Strip[h9min::MAX];
int s_iStrip = 0; // how many of the strip's buttons fit: the first ones of the minimized, oldest first

// Where the strip's buttons lie, from where the window lies this frame: under it, or over it where the screen ends
void StripLay(const InvLayout& L)
{
	s_iStrip = 0;
	const int n = H9Min_Count() < h9min::MAX ? H9Min_Count() : h9min::MAX;
	if (!n || L.win.w <= 0)
		return;
	const InvMetrics& m = L.m;
	const bool look = H9ArpUi_On();
	const int h = look ? m.btnH * 3 / 4 : m.btnH, gap = m.gap > 2 ? m.gap : 4;
	int y = L.win.y + L.win.h + gap;
	if (y + h > s_Canvas.Height())
		y = L.win.y - gap - h;
	int want[h9min::MAX], hidden = 0;
	for (int i = 0; i < n; i++)
		want[i] = look ? NewUi().TextW(H9Min_Title(i), cmdui::F_DISPLAY, 14, 1.2f) + m.pad * 5 / 2 : s_Canvas.TextW(H9Min_Title(i)) + m.pad * 2;
	s_iStrip = h9min::StripLayout(L.win.x, y, L.win.w, h, want, n, m.btnH * 3, L.win.w / 2, gap, s_Strip, &hidden);
}

void StripDraw(InvPainter& p)
{
	int mx = 0, my = 0;
	IN_GetMousePos(&mx, &my);
	for (int i = 0; i < s_iStrip; i++)
	{
		const h9min::Rect& r = s_Strip[i];
		const IRect box(r.x, r.y, r.w, r.h);
		const bool hot = mx >= r.x && mx < r.x + r.w && my >= r.y && my < r.y + r.h;
		// the title, cut to the button with ".." when it is longer
		char title[h9min::TITLE_LEN + 2];
		snprintf(title, sizeof(title), "%s", H9Min_Title(i));
		const int room = r.w - p.L.m.pad * 2;
		for (int len = (int)strlen(title); len > 2 && s_Canvas.TextW(title) > room; len--)
		{
			title[len - 2] = '.';
			title[len - 1] = '.';
			title[len] = 0;
		}
		p.FillBox(box, RAIL, hot ? 120 : 60);
		p.FrameBox(box, LIT, hot ? 255 : 200);
		p.TxtCentre(box, title, TXT);
	}
}

void StripDrawNew(InvPainterNew& p)
{
	int mx = 0, my = 0;
	IN_GetMousePos(&mx, &my);
	for (int i = 0; i < s_iStrip; i++)
	{
		const h9min::Rect& r = s_Strip[i];
		p.kit.Tab((float)r.x, (float)r.y, (float)r.w, (float)r.h, H9Min_Title(i), mx >= r.x && mx < r.x + r.w && my >= r.y && my < r.y + r.h);
	}
}

// A press on one of the strip's buttons restores that window. True when the press was the strip's
bool StripPress(int mx, int my)
{
	for (int i = 0; i < s_iStrip; i++)
	{
		const h9min::Rect& r = s_Strip[i];
		if (mx >= r.x && mx < r.x + r.w && my >= r.y && my < r.y + r.h)
		{
			H9Min_Restore(i);
			s_iStrip = 0; // laid out again in the next frame
			return true;
		}
	}
	return false;
}

// ---- the HUD element --------------------------------------------------------------------------------------------------------------

void DrawWindows(float time)
{
	if (H9ArpUi_On())
	{
		InvPainterNew n(NewUi(), s_Canvas, s_md, s_ui, time);
		n.DrawAll();
		s_iStrip = 0;
		if (s_md.open)
		{
			StripLay(n.L);
			StripDrawNew(n);
		}
		return;
	}
	InvPainter p(s_Canvas, s_md, s_ui, time);
	p.DrawAll();
	s_iStrip = 0;
	if (s_md.open)
	{
		StripLay(p.L);
		StripDraw(p);
	}
}

class CHudH9ArpInv : public CHudBase
{
public:
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE; // always: the element has the invitation and the result to draw as well
		return true;
	}
	bool VidInit() override
	{
		// a new map is a new server: no window carries over, and the catalog is forgotten (the server sends it again on open)
		const bool wasOpen = s_md.open;
		EndTest();
		s_md.Clear();
		s_ui.Reset();
		s_ui.win.Forget(false, false, false);
		s_iPrevButtons = 0;
		s_iIgnoreButtons = 0;
		s_iDescAsked = 0;
		LoadIcons();
		if (wasOpen)
			UpdateCursor();
		return true;
	}
	void InitHUDData() override
	{
		const bool wasOpen = s_md.open;
		s_md.Clear();
		s_ui.Reset();
		s_ui.win.Forget(false, false, false);
		if (wasOpen)
			UpdateCursor();
	}
	void Think() override
	{
		const float now = gHUD.m_flTime;
		// the "^" with cl_h9_minimize; without it nothing is rolled up, and a window that has gone forgets it was
		s_ui.win.rollable = H9Min_On();
		if (!H9Min_On())
			s_ui.win.Forget(false, false, false);
		// lent to the shop window, and something needs the window itself: a search, an exchange, the bench
		if (s_bLent && s_md.open && (s_md.trade.open || s_md.search.open || s_md.craft.open))
			Reveal();
		s_ui.win.Forget(s_md.open, s_md.trade.open && !s_md.search.open, s_md.search.open, s_md.craft.open);
		if (Shown())
		{
			// the window is not for the dead, the spectators or an intermission
			if (TSHud_PlayerPartsHidden() || gHUD.m_iIntermission)
			{
				CloseWindow(true);
				return;
			}
			int mx = 0, my = 0;
			IN_GetMousePos(&mx, &my);
			MouseTo(mx, my);
			PlaceWindows();
			// the description of the selected item, asked for once
			if (s_ui.selected >= 0 && s_ui.selected < MAX_CELLS && s_md.cells[s_ui.selected].kind != 0)
			{
				const Kind* k = s_md.FindKind(s_md.cells[s_ui.selected].kind);
				if (k && !k->haveDesc && (s_iDescAsked != k->id || now - s_flDescAt > 4.0f))
				{
					char cmd[40];
					snprintf(cmd, sizeof(cmd), "h9inv info %d", k->id);
					SendNow(cmd);
					s_iDescAsked = k->id;
					s_flDescAt = now;
				}
			}
			ProcessUi();
		}
		// an invitation or a result that has run its time is gone
		if (s_md.trade.invite && !s_md.trade.open && now > s_md.trade.inviteUntil)
			s_md.trade.invite = false;
		if (s_md.trade.result && now > s_md.trade.resultUntil)
			s_md.trade.result = false;
	}
	bool Draw(float flTime) override
	{
		if (s_bLent && s_md.open)
		{
			// the invitation and the result of an exchange alone
			s_md.open = false;
			DrawWindows(flTime);
			s_md.open = true;
		}
		else if (!s_md.open || !H9Win_Layer(s_iWins[0], DrawWindows, flTime))
			DrawWindows(flTime);
		if (s_pTest)
		{
			if (flTime >= s_pTest->until || Shown())
			{
				EndTest();
			}
			else if (H9ArpUi_On())
			{
				InvPainterNew t(NewUi(), s_Canvas, s_pTest->md, s_pTest->ui, flTime);
				t.DrawAll();
			}
			else
			{
				InvPainter t(s_Canvas, s_pTest->md, s_pTest->ui, flTime);
				t.DrawAll();
			}
		}
		return true;
	}
};
CHudH9ArpInv s_Hud;

// ---- rolled up (h9_minimize.h): h9_rollup rolls the inventory window and the one beside it together --------------------------------

bool RollUp(const char* id)
{
	return Shown();
}

bool RollIs(const char* id)
{
	return Shown() && s_ui.win.rolled[0];
}

void RollTo(const char* id, bool rolled)
{
	if (!Shown())
		return;
	s_ui.Roll(0, rolled);
	s_ui.Roll(1, rolled && s_md.trade.open && !s_md.search.open);
	s_ui.Roll(2, rolled && s_md.search.open);
	s_ui.Roll(3, rolled && s_md.craft.open && !s_md.search.open && !s_md.trade.open);
}

const char* RollTitle(const char* id)
{
	return "Inventory";
}

// ---- the commands -----------------------------------------------------------------------------------------------------------------

void CmdToggle()
{
	if (!H9ArpInv_Wanted())
	{
		gEngfuncs.Con_Printf("cl_h9_arpinv is 0: Apollo RP's inventory stays the text menu (say /inventory)\n");
		return;
	}
	if (s_bLent && s_md.open)
		Reveal(); // the shop window sees that it is no longer lent, and closes
	else if (s_md.open)
		CloseWindow(true);
	else
		SendNow("h9inv open");
}

void CmdAccept()
{
	SendNow("h9inv x accept");
}

void CmdDecline()
{
	SendNow("h9inv x decline");
}

bool SameNoCase(const char* a, const char* b)
{
	for (; *a && *b; a++, b++)
	{
		if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
			return false;
	}
	return *a == *b;
}

// What the window knows of the pictures: whether the list and the sheet were had, the room a tile gives a picture, which of the items the server has named
// have one, the first tiles of the window, and, for a name the command was given, how that name comes out.
void PrintPictures(const char* asked)
{
	if (s_iIconsRead == 0)
		gEngfuncs.Con_Printf("  pictures: not read yet: the list and the sheet are read when a map starts (the HUD's VidInit), and that has not run\n");
	else if (s_iIconsBytes < 0)
		gEngfuncs.Con_Printf("  pictures: NONE: %s could not be read, so every tile is a monogram (read %d time(s))\n", ICONS_LIST, s_iIconsRead);
	else if (s_hIcons == 0)
		gEngfuncs.Con_Printf("  pictures: NONE: %s (%d bytes) was read but the sheet %s could not be loaded, so every tile is a monogram (read %d time(s))\n", ICONS_LIST,
			s_iIconsBytes, ICONS_SHEET, s_iIconsRead);
	else
		gEngfuncs.Con_Printf("  pictures: %s is sprite %d with %d frame(s) of %d x %d; %s (%d bytes) names %d item(s), %d refused; read %d time(s)\n", ICONS_SHEET, (int)s_hIcons,
			s_iIconFrames, SPR_Width(s_hIcons, 0), SPR_Height(s_hIcons, 0), ICONS_LIST, s_iIconsBytes, s_icons.count, s_icons.refused, s_iIconsRead);
	if (s_hAttach == 0)
		gEngfuncs.Con_Printf("  attachments: %s could not be loaded: a gun's tile has a square of each one's colour\n", ATTACH_SHEET);
	else
		gEngfuncs.Con_Printf("  attachments: %s is sprite %d with %d frame(s) of %d x %d\n", ATTACH_SHEET, (int)s_hAttach, s_iAttachFrames, SPR_Width(s_hAttach, 0), SPR_Height(s_hAttach, 0));

	const int ch = s_Canvas.CharH();
	const InvMetrics m = MetricsFor(ScreenHeight, ch);
	const IRect tile(0, 0, m.tile, m.tile);
	const int lines = NameLines(tile, ch);
	const IRect beside = PictureArea(tile, ch, lines);
	const int layout = PictureLayout(tile, ch, true);
	gEngfuncs.Con_Printf("  a tile is %d px on this %d x %d screen and the HUD font %d px high: %d x %d is left for a picture over %d line(s) of the name and %d x %d without them (it needs %d x %d): %s\n",
		m.tile, ScreenWidth, ScreenHeight, ch, beside.w, beside.h, lines, PictureArea(tile, ch, 0).w, PictureArea(tile, ch, 0).h, ICON_PX - 4, ICON_PX - 8,
		layout == PIC_WITH_NAME ? "the picture stands over the name" : (layout == PIC_ALONE ? "the picture stands alone, the name is left out" : "no room: a monogram"));

	char list[200];
	list[0] = 0;
	int named = 0, without = 0;
	for (int i = 0; i < MAX_KINDS; i++)
	{
		const Kind& k = s_md.kinds[i];
		if (!k.used)
			continue;
		named++;
		if (s_Canvas.IconFrame(k.name) >= 0)
			continue;
		without++;
		if (strlen(list) + strlen(k.name) + 3 < sizeof(list))
		{
			if (list[0])
				strcat(list, ", ");
			strcat(list, k.name);
		}
	}
	if (named)
		gEngfuncs.Con_Printf("  the server has named %d item(s) on this map: %d with a picture, %d without%s%s\n", named, named - without, without, without ? ": " : "", list);

	char tiles[200];
	tiles[0] = 0;
	int shown = 0;
	for (int i = 0; i < s_md.slots && i < MAX_CELLS && shown < 5; i++)
	{
		if (s_md.cells[i].kind == 0)
			continue;
		const char* nm = s_md.KindName(s_md.cells[i].kind);
		const int f = s_Canvas.IconFrame(nm);
		const size_t used = strlen(tiles);
		if (used + 48 >= sizeof(tiles))
			break;
		if (f >= 0)
			snprintf(tiles + used, sizeof(tiles) - used, "%s%s -> frame %d", shown ? ", " : "", nm, f);
		else
			snprintf(tiles + used, sizeof(tiles) - used, "%s%s -> none", shown ? ", " : "", nm);
		shown++;
	}
	if (shown)
		gEngfuncs.Con_Printf("  the first tiles: %s\n", tiles);

	if (asked[0])
	{
		const int frame = s_Canvas.IconFrame(asked);
		if (frame >= 0)
		{
			gEngfuncs.Con_Printf("  \"%s\": frame %d of %d, so its tile shows that picture\n", asked, frame, s_iIconFrames);
		}
		else
		{
			char mono[3];
			Monogram(asked, mono);
			const char* spelled = nullptr;
			for (int i = 0; i < s_icons.count; i++)
			{
				if (SameNoCase(s_icons.entries[i].name, asked))
					spelled = s_icons.entries[i].name;
			}
			if (s_hIcons == 0)
				gEngfuncs.Con_Printf("  \"%s\": no picture, because none are loaded; its tile is the monogram \"%s\"\n", asked, mono);
			else if (spelled)
				gEngfuncs.Con_Printf("  \"%s\": no picture, the list spells it \"%s\" and compares names exactly; its tile is the monogram \"%s\"\n", asked, spelled, mono);
			else
				gEngfuncs.Con_Printf("  \"%s\": no picture, the list has no such name; its tile is the monogram \"%s\"\n", asked, mono);
		}
	}
}

// cl_h9_arpinv_state [item name]
void CmdState()
{
	gEngfuncs.Con_Printf("ARP inventory: %s; cl_h9_arpinv %d; %d H9Inv, %d H9Trade and %d H9Search message(s) read, %d refused\n", s_md.open ? "OPEN" : "closed",
		s_cvWant ? (int)s_cvWant->value : 1, s_md.msgsInv, s_md.msgsTrade, s_md.msgsSearch, s_md.msgsBad);
	char asked[NAME_LEN];
	asked[0] = 0;
	for (int i = 1; i < gEngfuncs.Cmd_Argc(); i++)
	{
		const size_t used = strlen(asked);
		if (used + 2 >= sizeof(asked))
			break;
		snprintf(asked + used, sizeof(asked) - used, "%s%s", used ? " " : "", gEngfuncs.Cmd_Argv(i));
	}
	PrintPictures(asked);
	// msscript's addition (MSInv), on an adventure map
	gEngfuncs.Con_Printf("  MSInv: _msinv %s; %d message(s) read%s, last op %d; %d tier(s); msscript's sheet %s: %d frame(s), %d name(s)\n",
		(s_cvMsInfo && s_cvMsInfo->string) ? s_cvMsInfo->string : "?", s_md.msgsMs, s_md.ms.active ? " (msscript's server)" : "", s_md.lastOpMs, s_md.ms.tiers,
		s_hMsIcons ? "loaded" : "NOT loaded", s_iMsIconFrames, s_msIcons.count);
	// the load in the title (H9Inv CARRY, ARP_H9Carry)
	if (s_md.carry.shown)
	{
		char have[16], can[16];
		CarryKg(have, sizeof(have), s_md.carry.load);
		CarryKg(can, sizeof(can), s_md.carry.cap);
		gEngfuncs.Con_Printf("  carry: %s / %s kg, slower from %d%%: %s\n", have, can, s_md.carry.slow, CarryLevel(s_md.carry) == 2 ? "red" : CarryLevel(s_md.carry) ? "yellow" : "green");
	}
	else
		gEngfuncs.Con_Printf("  carry: no line (the server sent none: carry weight off, an older server, or _msinv under 4)\n");
	if (s_md.ms.head)
		gEngfuncs.Con_Printf("  the character: %s, level %d, power %d\n", s_md.ms.className[0] ? s_md.ms.className : "(no class)", s_md.ms.level, s_md.ms.power);
	if (asked[0] && s_hMsIcons)
	{
		const int f = s_msIcons.Find(asked);
		gEngfuncs.Con_Printf("  \"%s\" in msscript's sheet: %s%d\n", asked, f >= 0 ? "frame " : "none ", f);
	}
	if (s_md.msgsInv == 0)
		gEngfuncs.Con_Printf("  no H9Inv message has been read on this map (the server has no inventory window: arp_h9_inv_window or arp_h9_vgui is 0, or this is not a roleplay map)\n");
	else
		gEngfuncs.Con_Printf("  cells %d, used %d, wallet %d, bank %d, credits %d; last H9Inv op %d, last H9Trade op %d\n", s_md.slots, s_md.Used(), s_md.wallet, s_md.bank,
			s_md.credits ? 1 : 0, s_md.lastOpInv, s_md.lastOpTrade);
	gEngfuncs.Con_Printf("  exchange: %s%s\n", s_md.trade.open ? "OPEN with " : "none", s_md.trade.open ? s_md.trade.partner : "");
	gEngfuncs.Con_Printf("  search: %s%s", s_md.search.open ? "OPEN on " : "none", s_md.search.open ? s_md.search.name : "");
	if (s_md.search.open)
		gEngfuncs.Con_Printf(" (%d cells, %d with something%s)", s_md.search.cells, s_md.SearchUsed(), s_md.search.over ? ", over capacity" : "");
	gEngfuncs.Con_Printf("; last H9Search op %d\n", s_md.lastOpSearch);
	gEngfuncs.Con_Printf("  crafting bench: %s; %d H9Craft message(s), last op %d; %d recipe(s), %d tile(s) used, makes \"%s\" x%d (%s) %s\n", s_md.craft.open ? "OPEN" : "none", s_md.msgsCraft,
		s_md.lastOpCraft, s_md.craft.nrecipes, s_md.CraftUsed(), s_md.craft.match ? s_md.craft.what : "", s_md.craft.times, s_md.craft.effect, s_md.craft.why);
}

// cl_h9_arpinv_test [seconds]: see TestWindow
void CmdTest()
{
	if (s_md.open)
	{
		gEngfuncs.Con_Printf("cl_h9_arpinv_test: close the inventory window first\n");
		return;
	}
	float seconds = 12.0f;
	if (gEngfuncs.Cmd_Argc() > 1)
		seconds = (float)atof(gEngfuncs.Cmd_Argv(1));
	seconds = seconds < 2.0f ? 2.0f : (seconds > 60.0f ? 60.0f : seconds);
	EndTest();
	s_pTest = new TestWindow;
	Model& md = s_pTest->md;
	md.open = true;
	md.credits = true;
	md.slots = 16;
	md.wallet = 1250;
	md.bank = 3130;
	snprintf(md.name, sizeof(md.name), "ICON TEST");
	snprintf(md.job, sizeof(md.job), "cl_h9_arpinv_test");
	static const char* const names[16] = {"Flashlight", "Soda", "Pizza", "Colt M4A1", "Cuffs", "Rope", "First Aid Kit", "Zippo Lighter", "9mm Parabellum Ammo", "Laser Rifle",
		"PPSh-41", "Door C2", "Lockpick", "Beer", "ATM Card", "No Such Item"};
	for (int i = 0; i < 16; i++)
	{
		md.SetKind(i + 1, 20, names[i]);
		md.cells[i].kind = i + 1;
		md.cells[i].n = (i % 3 == 1) ? i + 1 : 1;
	}
	s_pTest->until = gHUD.m_flTime + seconds;
	gEngfuncs.Con_Printf("cl_h9_arpinv_test: a window of 16 tiles for %.0f seconds; the last is an item with no picture and shows its monogram (cl_h9_arpinv_state says what is loaded)\n",
		seconds);
}
} // namespace

// ---- the hooks --------------------------------------------------------------------------------------------------------------------

void H9ArpInv_Init()
{
	if (s_bInited)
		return;
	s_bInited = true;
	s_cvWant = CVAR_CREATE("cl_h9_arpinv", "1", FCVAR_ARCHIVE);
	s_cvLook = CVAR_CREATE("cl_h9_arp_ui", "1", FCVAR_ARCHIVE);
	s_cvScale = gEngfuncs.pfnGetCvarPointer("cl_h9_st_uiscale");
	char ms[8];
	snprintf(ms, sizeof(ms), "%d", MS_PROTOCOL);
	s_cvMsInfo = CVAR_CREATE("_msinv", ms, FCVAR_USERINFO); // msscript's server sends MSInv only to a game that says this
	if (s_cvMsInfo && (!s_cvMsInfo->string || strcmp(s_cvMsInfo->string, ms)))
		gEngfuncs.Cvar_Set("_msinv", ms); // what this build reads, whatever an older one left (4: and H9Inv CARRY)
	g_textW = MeasureHook;
	g_layoutNew = LayoutHook;
	g_nearPlayers = NearPlayers;
	gEngfuncs.pfnHookUserMsg("H9Inv", __MsgFunc_H9Inv);
	gEngfuncs.pfnHookUserMsg("MSInv", __MsgFunc_MSInv);
	gEngfuncs.pfnHookUserMsg("H9Trade", __MsgFunc_H9Trade);
	gEngfuncs.pfnHookUserMsg("H9Search", __MsgFunc_H9Search);
	gEngfuncs.pfnHookUserMsg("H9Craft", __MsgFunc_H9Craft);
	gEngfuncs.pfnAddCommand("cl_h9_inventory", CmdToggle);
	gEngfuncs.pfnAddCommand("cl_h9_trade_accept", CmdAccept);
	gEngfuncs.pfnAddCommand("cl_h9_trade_decline", CmdDecline);
	gEngfuncs.pfnAddCommand("cl_h9_arpinv_state", CmdState);
	gEngfuncs.pfnAddCommand("cl_h9_arpinv_test", CmdTest);
	s_iWins[0] = H9Win_Add("inv", h9win::WINDOW, h9win::GRIP_OWN, 1);
	s_iWins[1] = H9Win_Add("trade", h9win::WINDOW, h9win::GRIP_OWN, 1);
	s_iWins[2] = H9Win_Add("search", h9win::WINDOW, h9win::GRIP_OWN, 1);
	s_iWins[3] = H9Win_Add("craft", h9win::WINDOW, h9win::GRIP_OWN, 1);
	const H9MinOwner inv = {nullptr, RollUp, RollTitle, RollIs, RollTo}; // rolled up, never minimized
	H9Min_Register(h9min::INVENTORY, inv);
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}

void H9ArpInv_VidInit()
{
	s_Hud.VidInit();
}

bool H9ArpInv_IsUp()
{
	return Shown();
}

bool H9ArpInv_Window(int& x, int& y, int& w, int& h)
{
	if (!Shown())
		return false;
	const InvLayout L = CurrentLayout();
	x = L.win.x;
	y = L.win.y;
	w = L.win.w;
	h = L.win.h;
	return true;
}

void H9ArpInv_Lend(bool on)
{
	if (on)
	{
		s_bLent = true;
		s_bLentEnds = false;
		s_ui.Reset();
		if (!s_md.open)
			SendNow("h9inv open");
		UpdateCursor();
		return;
	}
	if (s_bLent)
		CloseWindow(true);
	s_bLent = false;
}

void H9ArpInv_LendEnds()
{
	s_bLentEnds = true;
}

bool H9ArpInv_Lent()
{
	return s_bLent;
}

arpinv::Model& H9ArpInv_Model()
{
	return s_md;
}

arpinv::InvCanvas& H9ArpInv_Canvas()
{
	return s_Canvas;
}

void H9ArpInv_SyncMouse(int buttons)
{
	s_iPrevButtons = buttons;
	s_iIgnoreButtons = buttons;
}

bool H9ArpUi_On()
{
	return s_cvLook != nullptr && s_cvLook->value != 0.0f && H9CmdUi_Can();
}

bool H9ArpInv_Wanted()
{
	return s_cvWant == nullptr || s_cvWant->value != 0.0f;
}

bool H9ArpInv_Over(int win)
{
	return H9Win_Over(s_iWins[0], win);
}

bool H9ArpInv_Keeps()
{
	if (!Shown() || s_ui.popup != POP_NONE)
		return Shown();
	int mx = 0, my = 0;
	IN_GetMousePos(&mx, &my);
	return s_md.trade.invite && !s_md.trade.open && CurrentLayout().invite.Has(mx, my);
}

void H9ArpInv_HandleMouse(int buttons)
{
	if (Shown())
		H9ArpInv_Buttons(H9Win_Mouse(buttons, H9ArpInv_Keeps()));
}

void H9ArpInv_Buttons(int buttons)
{
	if (!Shown())
		return;
	const int changed = buttons ^ s_iPrevButtons;
	const int pressed = changed & buttons;
	const int released = changed & ~buttons;
	s_iPrevButtons = buttons;
	const int ignored = s_iIgnoreButtons;
	s_iIgnoreButtons &= buttons; // a button let go is no longer ignored

	int mx = 0, my = 0;
	IN_GetMousePos(&mx, &my);
	const float now = gHUD.m_flTime;
	MouseTo(mx, my);
	const InvLayout all = CurrentLayout();
	s_ui.invFront = all.Compact() && H9Win_Over(s_iWins[0], s_iWins[Beside(all)]); // the press may have brought the other one to the front
	const InvLayout L = LayoutAt(all, s_ui.invFront, mx, my);
	if ((pressed & 1) && !(ignored & 1) && StripPress(mx, my))
		return; // the strip of minimized windows took the press
	for (int b = 0; b < 2; b++)
	{
		const int bit = 1 << b;
		if ((pressed & bit) && !(ignored & bit))
			s_ui.MouseDown(s_md, L, b, mx, my, now);
		if ((released & bit) && !(ignored & bit))
			s_ui.MouseUp(s_md, L, b, mx, my, now);
	}
	ProcessUi();
}

bool H9ArpInv_KeyInput(bool down, int keynum, const char* binding)
{
	if (keynum == K_SHIFT)
	{
		s_ui.shift = down;
		return false; // the game sees shift as well
	}
	if (!Shown())
		return false;

	// rolled up with the window beside it, it takes ESC alone, which closes it; the number keys and the wheel are the game's
	const int beside = s_md.search.open ? 2 : s_md.trade.open ? 1 : s_md.craft.open ? 3 : 0;
	const bool besideRolled = beside == 0 || s_ui.win.rolled[beside];
	if (s_ui.win.rolled[0] && besideRolled && s_ui.popup == POP_NONE && keynum != K_ESCAPE)
		return false;

	// the use key opened the body, the container, the search or the bench: pressed again it closes the window
	if (down && (s_md.search.open || s_md.craft.open) && !s_ui.editMoney && s_ui.popup == POP_NONE && binding && !strcmp(binding, "+use"))
	{
		s_ui.wantClose = true;
		ProcessUi();
		return true;
	}

	KeyId key = IK_NONE;
	int digit = 0;
	if (keynum == K_ESCAPE)
		key = IK_ESC;
	else if (keynum == K_ENTER || keynum == K_KP_ENTER)
		key = IK_ENTER;
	else if (keynum == K_BACKSPACE)
		key = IK_BACK;
	else if (keynum == K_MWHEELUP)
		key = IK_WHEEL_UP;
	else if (keynum == K_MWHEELDOWN)
		key = IK_WHEEL_DOWN;
	else if (keynum >= '0' && keynum <= '9')
	{
		key = IK_DIGIT;
		digit = keynum - '0';
	}
	if (key == IK_NONE)
		return false;

	// a key goes to the window on its press; the release of a key the window took goes nowhere
	if (!down)
		return (key == IK_ESC || key == IK_ENTER || key == IK_BACK || key == IK_WHEEL_UP || key == IK_WHEEL_DOWN ||
			(key == IK_DIGIT && (s_ui.popup == POP_SPLIT || s_ui.editMoney)));
	const InvLayout L = LayoutAt(CurrentLayout(), s_ui.invFront, s_ui.mx, s_ui.my);
	const bool taken = s_ui.Key(s_md, L, key, digit);
	ProcessUi();
	return taken;
}
// ---- end H9 ARP inventory ---------------------------------------------------------------------------------------------------------
