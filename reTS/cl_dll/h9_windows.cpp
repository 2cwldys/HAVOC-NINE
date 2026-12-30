// ---- H9 windows: the engine's part -------------------------------------------------------------------------------------------------
// h9_windows.h is the outline, h9_windows_calc.h the rules.

#include "hud.h"
#include "cl_util.h"
#include "ts_hud.h"
#include "vgui_TeamFortressViewport.h"
#include "vgui_H9Panel.h"
#include "h9_arpinv.h"
#include "h9_arpradar.h" // H9ArpRadar_BarShift
#include "h9_arpshop.h"
#include "h9_ctxanim.h" // H9ArpWindow_IsUp
#include "h9_customvgui.h"
#include "h9_faction.h"
#include "h9_freemouse.h" // H9FreeMouse_On
#include "h9_vgui.h"
#include "h9_minimize.h" // H9Min_Forget
#include "h9_windows.h"

#include <string.h>

void IN_GetMousePos(int* mx, int* my);
extern int mouse_oldbuttonstate; // inputw32.cpp: the mouse buttons as the last IN_MouseEvent saw them
bool TS_VGUIMenuUp();            // vgui_TeamFortressViewport.cpp: a VGUI window that owns the cursor is up

namespace
{
using namespace h9win;

const int PARTS = 8; // the panels of one window

Desk s_desk;
cvar_t* s_cvPlaces;
char s_text[TEXT_LEN]; // cl_h9_windows as it was last read or written
bool s_bInited = false;
int s_iPrev = 0; // the mouse buttons as H9Win_Mouse last saw them
int s_iMine = 0; // the ones that went down on a panel
int s_iMenu = -1;

// ---- the panels ----------------------------------------------------------------------------------------------------------------------

vgui::Panel* s_parts[WINS_MAX][PARTS];
vgui::Panel* s_pParent = nullptr;

class CH9LayerPanel : public CH9Surface
{
public:
	void (*draw)(float time) = nullptr; // what it has to draw in this frame
	float time = 0.0f;

protected:
	void paintBackground() override {}
	void paint() override
	{
		if (draw)
			draw(time);
		draw = nullptr;
	}
};
CH9LayerPanel* s_pLayers[WINS_MAX];

// A new viewport has none of the old one's panels
bool Viewport()
{
	if (s_pParent != gViewPort)
	{
		s_pParent = gViewPort;
		memset(s_parts, 0, sizeof(s_parts));
		memset(s_pLayers, 0, sizeof(s_pLayers));
	}
	return gViewPort != nullptr;
}

// The last child of the viewport is drawn over the others, and one that gets its parent again is the last
void Lifted(int id)
{
	if (!Viewport())
		return;
	for (vgui::Panel* p : s_parts[id])
		if (p)
			p->setParent(gViewPort);
}

// ---- the places ----------------------------------------------------------------------------------------------------------------------

void WritePlaces()
{
	s_desk.changed = false;
	s_desk.book.Write(s_text, sizeof(s_text));
	gEngfuncs.Cvar_Set("cl_h9_windows", s_text);
}

void ReadPlaces()
{
	const char* now = s_cvPlaces && s_cvPlaces->string ? s_cvPlaces->string : "";
	if (s_desk.changed || !strcmp(now, s_text))
		return;
	const bool longer = strlen(now) >= sizeof(s_text); // than any this game writes
	strncpy(s_text, now, sizeof(s_text) - 1);
	s_text[sizeof(s_text) - 1] = 0;
	s_desk.book.Read(s_text);
	s_desk.Again();
	if (longer)
		WritePlaces();
}

// h9_windows_reset
void CmdReset()
{
	s_desk.ResetPlaces();
	WritePlaces();
	H9Faction_ResetPlaces();
	H9Min_Forget(); // and nothing is kept rolled up or minimized
	gEngfuncs.Con_Printf("Every HAVOC 9 window is back in its own place, and nothing is kept rolled up or minimized.\n");
}

// ---- the HUD element: the first of H9's, so every window finds the desk of this frame ---------------------------------------------------

class CHudH9Windows : public CHudBase
{
public:
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool VidInit() override { return true; }
	bool Draw(float flTime) override { return true; }
	void Think() override
	{
		s_desk.on = !h9customvgui::Stock();
		ReadPlaces();

		int x0, y0, x1, y1;
		H9Vgui_SafeArea(x0, y0, x1, y1);
		// what TS's own HUD has at the top: the columns of the weapon bar, and the round time over the kill feed
		Box extra[8];
		int n = 0;
		for (int c = 0; c < 5; c++)
		{
			const int x = 8 + 128 * c + H9ArpRadar_BarShift(), bottom = gHUD.m_TSWeaponBar.DrawnBottom(x, x + 128);
			if (bottom > 0)
				extra[n++] = {x, 0, 128, bottom};
		}
		extra[n++] = {ScreenWidth - 320, 0, 320, 104};

		const bool mouse = H9Win_MouseFree();
		const float now = gHUD.m_flTime;
		s_desk.Frame(ScreenWidth, ScreenHeight, {x0, y0, x1 - x0, y1 - y0}, extra, n, now, now - m_flLast, mouse);
		m_flLast = now;
		if (!mouse)
		{
			s_iPrev = mouse_oldbuttonstate; // a button that is down when a window comes up is not a press in it
			s_iMine = 0;
		}
		if (s_desk.drag >= 0 || s_desk.size >= 0)
		{
			int mx = 0, my = 0;
			IN_GetMousePos(&mx, &my);
			s_desk.Move(mx, my);
		}
		if (s_desk.changed && s_desk.drag < 0 && s_desk.size < 0 && !(mouse && (mouse_oldbuttonstate & 1)))
			WritePlaces();
	}

private:
	float m_flLast = 0.0f;
};
CHudH9Windows s_Hud;

bool Valid(int win)
{
	return win >= 0 && win < WINS_MAX;
}
} // namespace

void H9Win_Init()
{
	if (s_bInited)
		return;
	s_bInited = true;
	s_desk.lifted = Lifted;
	s_cvPlaces = CVAR_CREATE("cl_h9_windows", "", FCVAR_ARCHIVE); // "": every window in its own place
	gEngfuncs.pfnAddCommand("h9_windows_reset", CmdReset);
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}

bool H9Win_On()
{
	return s_desk.on;
}

int H9Win_Add(const char* key, Kind kind, int grip, int group)
{
	const int win = s_desk.Add(key, kind, grip, group);
	if (!strcmp(key, "menu"))
		s_iMenu = win;
	return win;
}

void H9Win_Show(int win, int w, int h, int& x, int& y, int own)
{
	if (!Valid(win))
		return;
	const Box b = s_desk.Show(win, {x, y, w, h}, own);
	x = b.x;
	y = b.y;
}

void H9Win_Is(int win, int x, int y, int w, int h)
{
	if (Valid(win))
		s_desk.Is(win, {x, y, w, h});
}

void H9Win_Panel(int win, vgui::Panel* panel, int part)
{
	if (!Viewport() || !Valid(win) || part < 0 || part >= PARTS || s_parts[win][part] == panel)
		return;
	for (auto& parts : s_parts)
		for (vgui::Panel*& p : parts)
			if (p == panel)
				p = nullptr;
	s_parts[win][part] = panel;
}

bool H9Win_Layer(int win, void (*draw)(float time), float time)
{
	if (!Viewport() || !Valid(win) || !s_desk.on || gViewPort->IsScoreBoardVisible() || TS_VGUIMenuUp())
		return false;
	CH9LayerPanel*& p = s_pLayers[win];
	if (!p)
	{
		p = new CH9LayerPanel();
		p->setParent(gViewPort);
		H9Win_Panel(win, p);
	}
	p->setBounds(0, 0, ScreenWidth, ScreenHeight);
	p->draw = draw;
	p->time = time;
	if (!p->isVisible())
		p->setVisible(true);
	return true;
}

bool H9Win_Size(int win, int corner, int& side)
{
	if (!Valid(win))
		return false;
	s_desk.Corner(win, corner);
	if (s_desk.size != win)
		return false;
	side = s_desk.side;
	return true;
}

bool H9Win_MouseFree()
{
	return (H9ArpWindow_IsUp() || H9FreeMouse_On() || H9Vgui_MenuWantsCursor()) && !TS_VGUIMenuUp();
}

void H9Win_Forget(int win)
{
	if (Valid(win))
		s_desk.Forget(win);
}

bool H9Win_Placed(int win)
{
	return Valid(win) && s_desk.Placed(win);
}

bool H9Win_Held(int win)
{
	return win >= 0 && s_desk.drag == win;
}

bool H9Win_Crowded(int a, int b)
{
	return Valid(a) && Valid(b) && s_desk.Crowded(a, b);
}

bool H9Win_Over(int a, int b)
{
	return Valid(a) && Valid(b) && s_desk.on && s_desk.Shown(a) && s_desk.Shown(b) && s_desk.Over(a, b);
}

void H9Win_Put(int win, int x, int y, int w, int h)
{
	if (Valid(win))
		s_desk.Put(win, {x, y, w, h});
}

int H9Win_Mouse(int buttons, bool keep)
{
	const int pressed = buttons & ~s_iPrev & 3;
	s_iPrev = buttons;
	s_iMine &= buttons;
	if (!s_desk.on)
		return buttons;

	int mx = 0, my = 0;
	IN_GetMousePos(&mx, &my);
	if (pressed && !keep)
	{
		int hit = s_desk.At(mx, my);
		if ((pressed & 1) ? s_desk.Press(mx, my, hit) : (hit >= 0 && s_desk.Get(hit).grip == GRIP_ALL))
			s_iMine |= pressed;
	}
	if ((s_desk.drag >= 0 || s_desk.size >= 0) && !(buttons & 1))
	{
		s_desk.Move(mx, my);
		s_desk.Release();
	}
	return buttons & ~s_iMine;
}

bool H9Win_Lit(int& id, Box& box)
{
	if (s_desk.on)
	{
		id = s_desk.Lit(s_iMenu);
		if (id >= 0)
			box = s_desk.Get(id).box;
		return id >= 0;
	}
	id = H9Faction_Window(box.x, box.y, box.w, box.h) ? 0 : H9ArpShop_Window(box.x, box.y, box.w, box.h) || H9ArpInv_Window(box.x, box.y, box.w, box.h) ? 1 : H9Vgui_MenuWindow(box.x, box.y, box.w, box.h) ? 2 : -1;
	return id >= 0;
}
// ---- end H9 windows --------------------------------------------------------------------------------------------------------------
