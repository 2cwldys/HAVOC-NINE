// ---- H9 Strategy: the full-screen map in the game (h9_fullmap.h) -----------------------------------------------------------------------------------
#include "hud.h"
#include "cl_util.h"
#include "cl_entity.h"
#include "keydefs.h"
#include "ts_hud.h"
#include "vgui_TeamFortressViewport.h"
#include "h9_cmdui_engine.h"
#include "h9_commander_view.h" // H9Commander_IsUp, H9Commander_CameraTo
#include "h9_fullmap.h"
#include "h9_fullmap_v2.h"
#include "h9_respawn.h"
#include "h9_stfx.h"           // the Orbital Lance and the pings
#include "h9_sthud.h"          // H9StHud_MapName
#include "h9_stnote.h"
#include "h9_stnote_calc.h"    // Status
#include "h9_strategy_hud.h"
#include "h9_sttab.h"
#include "h9_teamsel.h"
#include "h9_vehdes.h"
#include "player_info.h"       // the names in the tooltips

#include <stdio.h>
#include <string.h>

void IN_GetMousePos(int* mx, int* my);
extern int g_iVisibleMouse;

bool TS_VGUIMenuUp(); // vgui_TeamFortressViewport.cpp: a VGUI window that owns the cursor is up
namespace
{
using namespace h9map;

const float DRAG_PIXELS = 5.0f; // a press moved further than this drags; less is a click

bool s_bUp, s_bWasUp;
char s_level[64];
Names s_names;
View s_view;
bool s_bView; // s_view is set for this map
Square s_square;
h9fx::MarkMenu s_menu;
h9sup::Model s_sup;
int s_iPrevButtons;
bool s_bPressed, s_bDragged;
int s_pressX, s_pressY, s_lastX, s_lastY;

bool Overlay(void*, float x, float y, float w, float h, float u0, float v0, float u1, float v1)
{
	return H9Strategy_OverviewQuad(x, y, w, h, u0, v0, u1, v1);
}

View TheWhole() { return Whole(H9Strategy_Model(), H9Strategy_Overview()); }

const char* NameOf(int slot)
{
	static hud_player_info_t info;
	memset(&info, 0, sizeof(info));
	if (slot >= 1 && slot <= gEngfuncs.GetMaxClients())
		gEngfuncs.pfnGetPlayerInfo(slot, &info);
	return info.name ? info.name : "";
}

// What both maps show; live is the caller's copy with the engine's places for the teammates it has.
void SetScene(Scene& sc, h9st::Model& live)
{
	live = H9Strategy_Model();
	H9Strategy_Live(live);
	sc.m = &live;
	sc.fx = &H9StFx_Get();
	sc.names = &s_names;
	sc.ov = H9Strategy_Overview();
	sc.whole = TheWhole();
	sc.now = gEngfuncs.GetClientTime();
	sc.backdrop = Overlay;
	sc.sup = &s_sup;
	sc.playerName = NameOf;
	int mx = 0, my = 0;
	IN_GetMousePos(&mx, &my);
	sc.mx = (float)mx, sc.my = (float)my;
	if (cl_entity_t* local = gEngfuncs.GetLocalPlayer())
	{
		float a[3];
		gEngfuncs.GetViewAngles(a);
		sc.me = true;
		sc.self = local->index;
		sc.x = local->origin[0], sc.y = local->origin[1], sc.yaw = a[1];
	}
}

const h9note::Status* Status()
{
	const h9note::Status& s = H9StNote_Status();
	return s.Shown(gHUD.m_flTime) ? &s : nullptr;
}

bool AmCommander()
{
	if (H9Commander_IsUp())
		return true;
	const h9note::Status* s = Status();
	cl_entity_t* local = gEngfuncs.GetLocalPlayer();
	if (!s || !s->commander[0] || !local)
		return false;
	hud_player_info_t info;
	memset(&info, 0, sizeof(info));
	gEngfuncs.pfnGetPlayerInfo(local->index, &info);
	return info.name && 0 == strncmp(info.name, s->commander, sizeof(s->commander) - 1);
}

void Shut()
{
	s_bUp = false;
	s_menu.open = false;
	s_bPressed = false;
}

void Send(const char* cmd)
{
	if (cmd[0])
		gEngfuncs.pfnServerCmd(const_cast<char*>(cmd));
}

// The rows of the menu, chosen by a click or by their number.
void Choose(int k)
{
	if (k < 0 || k >= s_menu.n)
		return;
	if (!s_menu.enabled[k])
	{
		PlaySound("common/wpn_denyselect.wav", 0.5f);
		return;
	}
	if (s_menu.items[k] == h9fx::MM_CAMERA)
	{
		H9Commander_CameraTo(s_menu.wx, s_menu.wy);
		Shut();
	}
	else
	{
		char cmd[48];
		h9fx::MenuCommand(s_menu, s_menu.items[k], cmd, sizeof(cmd));
		Send(cmd);
	}
	s_menu.open = false;
	PlaySound("common/wpn_select.wav", 0.6f);
}

void Click(int mx, int my)
{
	if (s_menu.open)
	{
		const int k = h9fx::MenuItemAt(s_menu, mx, my);
		if (k >= 0)
			Choose(k);
		else if (!h9fx::MenuHas(s_menu, mx, my))
			s_menu.open = false;
		return;
	}
	if (!s_square.Has((float)mx, (float)my))
	{
		// a row of the supplies' list: the commander sends a truck there
		const int place = AmCommander() ? Painter::ListPlace(H9CmdUi_Frame(), s_sup, (float)mx, (float)my) : 0;
		if (place > 0)
		{
			char cmd[32];
			snprintf(cmd, sizeof(cmd), "st_sup_send %d", place);
			Send(cmd);
			PlaySound("common/wpn_select.wav", 0.6f);
		}
		return;
	}
	float wx, wy, wz = 0;
	ToWorld(s_view, s_square, (float)mx, (float)my, wx, wy);
	const bool haveZ = H9Strategy_Ground(wx, wy, wz);
	if (AmCommander())
	{
		cmdui::Ui& ui = H9CmdUi_Frame();
		h9fx::MenuOpen(s_menu, mx, my, wx, wy, wz, haveZ, true, H9StFx_Get().st, gHUD.m_flTime, H9Commander_IsUp(), (int)s_square.x, (int)s_square.y,
			(int)s_square.s, (int)s_square.s, ui.Si(272), ui.Si(44));
		h9fx::MenuSupply(s_menu, Painter::PlaceAt(H9Strategy_Model(), s_sup, s_view, s_square, (float)mx, (float)my, ui.S(18)), (int)s_square.y, (int)s_square.s);
		PlaySound("common/wpn_moveselect.wav", 0.5f);
		return;
	}
	char cmd[48];
	h9fx::MenuPing(wx, wy, wz, haveZ, cmd, sizeof(cmd));
	Send(cmd);
	PlaySound("common/wpn_select.wav", 0.6f);
}

// Something else has the screen or the mouse.
bool Covered()
{
	return H9TeamSel_IsUp() || H9Respawn_IsUp() || H9VehDes_IsUp() || H9StTab_IsUp() || TS_VGUIMenuUp() || gHUD.m_TSBuyMenu.IsUp();
}

// The Map tab's square: its box's own, or the largest in the middle of it.
Square TabSquare(int x, int y, int w, int h)
{
	Square q;
	q.s = (float)(w < h ? w : h);
	q.x = x + floorf((w - q.s) / 2), q.y = y + floorf((h - q.s) / 2);
	return q;
}

void CheckLevel()
{
	const char* level = gEngfuncs.pfnGetLevelName();
	if (0 == strncmp(level ? level : "", s_level, sizeof(s_level) - 1))
		return;
	snprintf(s_level, sizeof(s_level), "%s", level ? level : "");
	s_names = Names();
	s_sup = h9sup::Model();
	s_bView = false;
	Shut();
}

class CHudH9FullMap : public CHudBase
{
public:
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	void InitHUDData() override { Shut(); }
	void Think() override
	{
		CheckLevel();
		if (s_bUp && (gHUD.m_iIntermission || !H9CmdUi_On() || !H9Strategy_Active() || Covered()))
			Shut();
		if (s_bUp && s_bPressed)
		{
			int mx = 0, my = 0;
			IN_GetMousePos(&mx, &my);
			if (!s_bDragged && fabsf((float)(mx - s_pressX)) + fabsf((float)(my - s_pressY)) > DRAG_PIXELS)
				s_bDragged = true;
			if (s_bDragged)
				Drag(s_view, TheWhole(), s_square, (float)(mx - s_lastX), (float)(my - s_lastY));
			s_lastX = mx, s_lastY = my;
		}
		if (s_bUp == s_bWasUp)
			return;
		s_bWasUp = s_bUp;
		if (gViewPort)
			gViewPort->UpdateCursorState();
		PlaySound(s_bUp ? "common/wpn_hudon.wav" : "common/wpn_hudoff.wav", 0.5f);
	}
	bool Draw(float) override
	{
		if (!s_bUp || (gViewPort && gViewPort->IsScoreBoardVisible()))
			return true;
		static h9st::Model live;
		Scene sc;
		SetScene(sc, live);
		if (!s_bView)
			s_view = sc.whole, s_bView = true;
		Keep(s_view, sc.whole);
		h9map::Side sd;
		H9StHud_MapName(sd.map, sizeof(sd.map));
		if (const h9note::Status* s = Status())
		{
			sd.credits = s->pool;
			if (s->ext)
			{
				sd.wave = s->wave;
				sd.clock = s->clock;
			}
		}
		if (gHUD.m_Health.m_iHealth > 0)
			sd.hp = gHUD.m_Health.m_iHealth, sd.armour = gHUD.m_TSStatus.Armor();
		sd.commander = AmCommander();
		cmdui::Ui& ui = H9CmdUi_Frame();
		s_square = Place(ui).map;
		Painter p(ui);
		p.Screen(sc, s_view, sd);
		if (s_menu.open)
		{
			int mx = 0, my = 0;
			IN_GetMousePos(&mx, &my);
			s_menu.hover = h9fx::MenuItemAt(s_menu, mx, my);
			p.Menu(s_menu, sc.whole);
		}
		else if (!(s_bPressed && s_bDragged))
			p.Show(p.Find(sc, false));
		return true;
	}
};
CHudH9FullMap s_Hud;

void CmdMap()
{
	if (s_bUp)
		Shut();
	else
		H9FullMap_Open();
}
} // namespace

void H9FullMap_Init()
{
	gEngfuncs.pfnAddCommand("h9_st_map", CmdMap);
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}

bool H9FullMap_IsUp()
{
	return s_bUp;
}

void H9FullMap_Open()
{
	CheckLevel();
	if (s_bUp || !H9CmdUi_On() || !H9Strategy_Active() || gHUD.m_iIntermission || Covered())
		return;
	s_bView = false; // the whole map each time
	s_square = Place(H9CmdUi_Frame()).map;
	s_iPrevButtons = 3; // a button held as it opens is no click on it
	s_bPressed = false;
	s_menu.open = false;
	s_bUp = true;
}

bool H9FullMap_Msg(int op, const void* buf, int size)
{
	if (op != OP_ZNAMES)
		return false;
	CheckLevel();
	ParseNames(buf, size, s_names);
	return true;
}

void H9FullMap_HandleMouse(int buttons)
{
	const int pressed = buttons & ~s_iPrevButtons, let = s_iPrevButtons & ~buttons;
	s_iPrevButtons = buttons;
	int mx = 0, my = 0;
	IN_GetMousePos(&mx, &my);
	if (pressed & 1)
	{
		if (s_menu.open)
		{
			Click(mx, my);
			return;
		}
		s_bPressed = s_square.Has((float)mx, (float)my);
		if (!s_bPressed)
			Click(mx, my);
		s_bDragged = false;
		s_pressX = s_lastX = mx, s_pressY = s_lastY = my;
	}
	if ((pressed & 2) && s_menu.open)
		s_menu.open = false;
	if ((let & 1) && s_bPressed)
	{
		s_bPressed = false;
		if (!s_bDragged)
			Click(s_pressX, s_pressY);
	}
}

bool H9FullMap_KeyInput(bool down, int keynum, const char* binding)
{
	const bool n = (keynum == 'n' || keynum == 'N') && (!binding || !binding[0]);
	if (gEngfuncs.Con_IsVisible())
		return false;
	if (!s_bUp)
	{
		if (!n || !down || !H9CmdUi_On() || !H9Strategy_Active())
			return false;
		H9FullMap_Open();
		return s_bUp;
	}
	if (!n && keynum != K_ESCAPE && keynum != K_HOME && keynum != K_MWHEELUP && keynum != K_MWHEELDOWN && !(s_menu.open && keynum >= '1' && keynum <= '9'))
		return false;
	if (!down)
		return true;
	const View whole = TheWhole();
	switch (keynum)
	{
	case K_ESCAPE:
		if (s_menu.open)
			s_menu.open = false;
		else
			Shut();
		break;
	case K_HOME:
		if (cl_entity_t* local = gEngfuncs.GetLocalPlayer())
			Toggle(s_view, whole, local->origin[0], local->origin[1]);
		s_menu.open = false;
		break;
	case K_MWHEELUP:
	case K_MWHEELDOWN:
	{
		int mx = 0, my = 0;
		IN_GetMousePos(&mx, &my);
		s_menu.open = false;
		if (s_square.Has((float)mx, (float)my))
			Wheel(s_view, whole, s_square, (float)mx, (float)my, keynum == K_MWHEELUP ? 1 : -1);
		break;
	}
	default:
		if (n)
			Shut();
		else
			Choose(keynum - '1');
		break;
	}
	return true;
}

void H9FullMap_DrawTab(int x, int y, int w, int h)
{
	static h9st::Model live;
	Scene sc;
	SetScene(sc, live);
	cmdui::Ui& ui = H9CmdUi_Frame();
	const Square q = TabSquare(x, y, w, h);
	Painter p(ui);
	p.Map(sc, q, sc.whole, true);
	const bool expand = H9FullMap_TabExpand(x, y, w, h, (int)sc.mx, (int)sc.my);
	p.Expand(q, expand);
	if (!expand && !H9StTab_MenuUp())
		p.Show(p.Find(sc, true));
}

bool H9FullMap_TabPick(int x, int y, int w, int h, int mx, int my, float& wx, float& wy)
{
	const Square q = TabSquare(x, y, w, h);
	if (!q.Has((float)mx, (float)my))
		return false;
	ToWorld(TheWhole(), q, (float)mx, (float)my, wx, wy);
	return true;
}

int H9FullMap_TabPlace(int x, int y, int w, int h, int mx, int my)
{
	return Painter::PlaceAt(H9Strategy_Model(), s_sup, TheWhole(), TabSquare(x, y, w, h), (float)mx, (float)my, H9CmdUi_Frame().S(16));
}

bool H9FullMap_SupplyMsg(const void* buf, int size)
{
	CheckLevel();
	return h9sup::Apply(s_sup, buf, size);
}

bool H9FullMap_TabExpand(int x, int y, int w, int h, int mx, int my)
{
	float bx, by, bw, bh;
	Painter::ExpandBox(H9CmdUi_Frame(), TabSquare(x, y, w, h), bx, by, bw, bh);
	return mx >= bx && mx < bx + bw && my >= by && my < by + bh;
}
// ---- end H9 full-screen map ----------------------------------------------------------------------------------------------------------------------
