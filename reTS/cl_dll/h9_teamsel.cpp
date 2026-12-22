// ---- H9: the team select window, the engine's part (h9_teamsel.h) -----------------------------------------------------------------------------
#include "hud.h"
#include "cl_util.h"
#include "ts_hud.h"
#include "vgui_TeamFortressViewport.h"
#include "player_info.h"
#include "h9_cmdui_engine.h"
#include "h9_sthud.h"
#include "h9_stnote.h"
#include "h9_stnote_calc.h"     // Sides: the commanders, the zones and the balance rule, from the server
#include "h9_strategy_calc.h"
#include "h9_strategy_hud.h"
#include "h9_teamsel.h"
#include "h9_teamsel_v2.h"
#include "h9_vgui.h"

#include <stdio.h>
#include <string.h>

extern bool g_iVisibleMouse; // inputw32.cpp: the cursor is up
void IN_GetMousePos(int* mx, int* my);
bool H9Board_IsBot(int slot); // vgui_ScorePanel.cpp
int H9Board_SideOf(int slot);

namespace
{
using namespace h9teamsel;

Model s_model;
bool s_bWasUp = false;

bool Board() { return gViewPort && gViewPort->IsScoreBoardVisible(); }

// "Join Middle Sea Republic", the menu's own row, for a side whose name the mode has not said yet
void NameFromMenu(int side, char* out, size_t cap)
{
	const H9MenuDef* m = H9Vgui_Menu("tsm.side");
	for (int i = 0; m && i < m->numRows; i++)
		if (m->rows[i].key == side)
		{
			const char* l = m->rows[i].label;
			snprintf(out, cap, "%s", 0 == strncmp(l, "Join ", 5) ? l + 5 : l);
			return;
		}
}

void Fill()
{
	const Pick hover = s_model.hover;
	s_model = Model();
	s_model.hover = hover;
	const h9st::Model& st = H9Strategy_Model();
	const h9note::Sides& sd = H9StNote_Sides();
	char map[64];
	H9StHud_MapName(map, sizeof(map));
	snprintf(s_model.sub, sizeof(s_model.sub), "STRATEGY  /  %s", map);
	for (char* c = s_model.sub; *c; c++)
		*c = *c == '_' ? ' ' : (*c >= 'a' && *c <= 'z' ? *c - 32 : *c);
	snprintf(s_model.foot, sizeof(s_model.foot), "%s", sd.have && sd.running ? "The match is on: you come in with your side's next wave.  .team opens this again."
		: "You can change side until the match starts.  .team opens this again.");
	s_model.gap = sd.have ? sd.gap : -1;
	for (int s = 1; s <= 2; s++)
	{
		Side& d = s_model.side[s];
		if (st.sideName[s][0])
			snprintf(d.name, sizeof(d.name), "%s", st.sideName[s]);
		else
			NameFromMenu(s, d.name, sizeof(d.name));
		snprintf(d.tag, sizeof(d.tag), "%s", st.sideTag[s][0] ? st.sideTag[s] : (s == 1 ? "Side 1" : "Side 2"));
		d.extra = sd.have ? sd.zones[s] : 0;
		d.haveCommander = true;
		if (sd.have && sd.commander[s] == h9note::SIDE_AI)
			snprintf(d.commander, sizeof(d.commander), "AI Commander");
	}
	cl_entity_t* local = gEngfuncs.GetLocalPlayer();
	for (int i = 1; i <= MAX_PLAYERS; i++)
	{
		gEngfuncs.pfnGetPlayerInfo(i, &g_PlayerInfoList[i]);
		const char* name = g_PlayerInfoList[i].name;
		const int s = H9Board_SideOf(i);
		if (!name || !name[0] || (s != 1 && s != 2))
			continue;
		Side& d = s_model.side[s];
		d.players++;
		if (local && local->index == i)
			s_model.own = s;
		if (sd.have && sd.commander[s] == i)
			snprintf(d.commander, sizeof(d.commander), "%s", name);
		if (H9Board_IsBot(i))
			continue;
		d.humans++;
		if (d.numNames < NAMES)
			snprintf(d.names[d.numNames++], NAME_LEN, "%s", name);
	}
}

cmdui::Ui& FittedUi()
{
	cmdui::Ui& ui = H9CmdUi_Frame();
	const float base = ScreenHeight / 1080.0f, user = base > 0 ? ui.Scale() / base : 1.0f;
	const float fit = FitScale(ScreenWidth, ScreenHeight, user);
	if (fit < user)
		ui.Begin(fit, ui.Now());
	return ui;
}

void Do(Pick p)
{
	if (p == PICK_AUTO)
		p = (Pick)AutoSide(s_model, ((int)(gHUD.m_flTime * 10.0f) & 1) != 0);
	if ((p == PICK_ONE || p == PICK_TWO) && FullBy(s_model, p) > 0)
	{
		PlaySound("common/wpn_denyselect.wav", 0.6f);
		return;
	}
	PlaySound("common/wpn_select.wav", 0.6f);
	gHUD.m_Menu.SelectMenuItem(p); // the menu's key: menuselect to the server, and the menu goes
}

class CHudH9TeamSel : public CHudBase
{
public:
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool VidInit() override { return true; }
	void Think() override
	{
		const bool up = H9TeamSel_IsUp();
		if (up != s_bWasUp)
		{
			s_bWasUp = up;
			s_model.hover = PICK_NONE;
			if (gViewPort)
				gViewPort->UpdateCursorState();
			if (up)
				PlaySound("common/wpn_hudon.wav", 0.5f);
		}
		if (up)
			Fill();
	}
	bool Draw(float) override
	{
		if (!H9TeamSel_IsUp() || Board())
			return true;
		if (!s_bWasUp)
			Fill(); // the menu came after this frame's Think
		cmdui::Ui& ui = FittedUi();
		int mx = 0, my = 0;
		IN_GetMousePos(&mx, &my);
		s_model.hover = g_iVisibleMouse ? Build(ui).At((float)mx, (float)my) : PICK_NONE;
		h9teamsel::Painter(ui).Draw(s_model);
		return true;
	}
};
CHudH9TeamSel s_Hud;
} // namespace

void H9TeamSel_Init()
{
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}

bool H9TeamSel_Takes(const char* menuId)
{
	return menuId && 0 == strcmp(menuId, "tsm.side") && H9CmdUi_On() && H9Strategy_OnMap();
}

bool H9TeamSel_IsSideText(const char* text)
{
	return text && strstr(text, "1. Join ") && strstr(text, "2. Join ") && strstr(text, "3. Spectate Match") && H9TeamSel_Takes("tsm.side");
}

bool H9TeamSel_IsUp()
{
	return gHUD.m_Menu.m_fMenuDisplayed && !gHUD.m_iIntermission && H9Vgui_Menu("tsm.side") != nullptr && H9TeamSel_Takes("tsm.side");
}

bool H9TeamSel_Click()
{
	if (!H9TeamSel_IsUp() || Board())
		return false;
	int mx = 0, my = 0;
	IN_GetMousePos(&mx, &my);
	const Pick p = Build(FittedUi()).At((float)mx, (float)my);
	if (p != PICK_NONE)
		Do(p);
	return true;
}

bool H9TeamSel_TakesSlot(int slot)
{
	if (!H9TeamSel_IsUp())
		return false;
	Fill();
	if (slot != PICK_AUTO && !((slot == 1 || slot == 2) && FullBy(s_model, slot) > 0))
		return false;
	Do((Pick)slot);
	return true;
}
// ---- end H9 team select ----------------------------------------------------------------------------------------------------------------------
