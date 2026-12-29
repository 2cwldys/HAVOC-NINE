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
#include "h9_matchhud_v2.h"
#include "h9_matchui.h" // H9MatchUi_On: the match modes' new look
#include "h9_teamsel.h"
#include "h9_teamsel_v2.h"
#include "h9_teamsel_pics.h"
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

bool ReadGameFile(const char* path, std::vector<uint8_t>& out)
{
	int len = 0;
	byte* data = gEngfuncs.COM_LoadFile((char*)path, 5, &len);
	if (!data)
		return false;
	if (len > 0)
		out.assign(data, data + len);
	gEngfuncs.COM_FreeFile(data);
	return len > 0;
}

SidePics s_pics(ReadGameFile);
int s_picGen = -1; // H9CmdUi_Generation the pictures were made in: their textures go with the level

Model s_model;
bool s_bWasUp = false;
bool s_bAsked = false;    // it has been up for a frame at least: s_model.own is of this time
bool s_bMotdCame = false; // this map's first welcome text has come
cvar_t* s_cvMotd;         // cl_h9_st_motd: 1 the server's welcome text at a join, before this window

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
	snprintf(s_model.foot, sizeof(s_model.foot), "%s", sd.have && sd.running ? "The match is on: you come in with your side's next wave.  Say .team to change side."
		: "You can change side until the match starts: say .team.");
	s_model.gap = sd.have ? sd.gap : -1;
	s_model.sides = st.sides;
	const bool match = H9MatchUi_On();
	if (match)
	{
		h9match::Where(gEngfuncs.pfnGetLevelName(), s_model.sub, sizeof(s_model.sub));
		snprintf(s_model.foot, sizeof(s_model.foot), ".team opens this again.");
		s_model.gap = -1; // the server says it when he picks
		s_model.sides = 2;
		if (const H9MenuDef* menu = H9Vgui_Menu("tsm.side"))
			for (int i = 0; i < menu->numRows; i++)
				if (0 == strncmp(menu->rows[i].label, "Join ", 5) && menu->rows[i].key > s_model.sides && menu->rows[i].key <= SIDES)
					s_model.sides = menu->rows[i].key;
	}
	for (int s = 1; s <= s_model.sides; s++)
	{
		Side& d = s_model.side[s];
		if (st.sideName[s][0])
			snprintf(d.name, sizeof(d.name), "%s", st.sideName[s]);
		else
			NameFromMenu(s, d.name, sizeof(d.name));
		if (match)
		{
			snprintf(d.tag, sizeof(d.tag), "%s", H9Vgui_MatchTag(s));
			if (!d.tag[0])
				h9match::ShortName(d.name, d.tag, sizeof(d.tag));
			s_pics.ByTag(d.tag, d.model, sizeof(d.model), d.emblem, sizeof(d.emblem));
			continue;
		}
		if (st.sideTag[s][0])
			snprintf(d.tag, sizeof(d.tag), "%s", st.sideTag[s]);
		else
			snprintf(d.tag, sizeof(d.tag), "Side %d", s);
		snprintf(d.model, sizeof(d.model), "%s", st.look[s].model);
		snprintf(d.emblem, sizeof(d.emblem), "%s", st.look[s].emblem);
		snprintf(d.picture, sizeof(d.picture), "%s", st.look[s].picture);
		if (st.sideTag[s][0]) // a server that does not say how its sides look: by the tag
			s_pics.ByTag(st.sideTag[s], d.model, sizeof(d.model), d.emblem, sizeof(d.emblem));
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
		if (!name || !name[0] || s < 1 || s > s_model.sides)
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

void FreshPics()
{
	if (s_picGen != H9CmdUi_Generation())
		s_picGen = H9CmdUi_Generation(), s_pics.Clear();
}

cmdui::Ui& FittedUi()
{
	FreshPics();
	cmdui::Ui& ui = H9CmdUi_Frame();
	const float base = ScreenHeight / 1080.0f, user = base > 0 ? ui.Scale() / base : 1.0f, now = ui.Now();
	auto fitted = [&](bool tall) {
		const float fit = FitScale(ScreenWidth, ScreenHeight, user, s_model.sides, tall);
		if (fit < user)
			ui.Begin(fit, now);
	};
	fitted(true);
	if (!WantsTall(ui, s_model, &s_pics))
	{
		ui.Begin(user, now);
		fitted(false);
	}
	return ui;
}

h9teamsel::Layout Shown(cmdui::Ui& ui) { return Build(ui, s_model.sides, WantsTall(ui, s_model, &s_pics)); }

void Do(Pick p)
{
	if (p == PICK_AUTO)
		p = (Pick)AutoSide(s_model, (int)(gHUD.m_flTime * 10.0f));
	if (FullBy(s_model, p) > 0)
	{
		PlaySound("common/wpn_denyselect.wav", 0.6f);
		return;
	}
	PlaySound("common/wpn_select.wav", 0.6f);
	gHUD.m_Menu.SelectMenuItem(KeyOf(p, s_model.sides)); // the menu's key: menuselect to the server, and the menu goes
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
			s_bAsked = false;
			if (gViewPort)
				gViewPort->UpdateCursorState();
			if (up)
				PlaySound("common/wpn_hudon.wav", 0.5f);
		}
		if (!up)
			return;
		const int was = s_model.own;
		Fill();
		if (s_bAsked && was == 0 && s_model.own > 0)
			gHUD.m_Menu.SelectMenuItem(PICK_CLOSE); // he came onto a side another way (a command, the server's pick): nothing is left to choose
		s_bAsked = true;
	}
	bool Draw(float) override
	{
		if (!H9TeamSel_IsUp() || Board())
			return true;
		if (!s_bWasUp)
			Fill(); // the menu came after this frame's Think
		cmdui::Ui& ui = FittedUi();
		s_pics.Pump(ui);
		int mx = 0, my = 0;
		IN_GetMousePos(&mx, &my);
		s_model.hover = g_iVisibleMouse ? Shown(ui).At((float)mx, (float)my) : PICK_NONE;
		h9teamsel::Painter(ui, &s_pics).Draw(s_model);
		return true;
	}
};
CHudH9TeamSel s_Hud;
} // namespace

void H9TeamSel_NameFromMenu(int side, char* out, size_t cap)
{
	NameFromMenu(side, out, cap);
}

void H9TeamSel_Init()
{
	s_Hud.Init();
	s_cvMotd = CVAR_CREATE("cl_h9_st_motd", "0", FCVAR_ARCHIVE);
	gHUD.AddHudElem(&s_Hud);
}

bool H9TeamSel_Takes(const char* menuId)
{
	return menuId && 0 == strcmp(menuId, "tsm.side") && ((H9CmdUi_On() && H9Strategy_OnMap()) || H9MatchUi_On());
}

bool H9TeamSel_HasSide()
{
	cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	return me && me->index >= 1 && me->index <= MAX_PLAYERS && H9Board_SideOf(me->index) > 0;
}

bool H9TeamSel_IsSideText(const char* text)
{
	if (!text || !strstr(text, "1. Join ") || !strstr(text, "2. Join ") || !H9TeamSel_Takes("tsm.side"))
		return false;
	return strstr(text, "3. Spectate Match") || (strstr(text, "3. Join ") && strstr(text, "5. Spectate Match")); // two sides, or three or four
}

void H9TeamSel_EmblemName(int side, char* out, size_t cap)
{
	const h9st::Model& st = H9Strategy_Model();
	out[0] = 0;
	if (side < 1 || side > h9st::MAX_SIDES)
		return;
	char model[32] = "-"; // not asked for
	snprintf(out, cap, "%s", st.look[side].emblem);
	if (st.sideTag[side][0])
		s_pics.ByTag(st.sideTag[side], model, sizeof(model), out, cap);
}

int H9TeamSel_EmblemTexture(const char* emblem, int size)
{
	FreshPics();
	return s_pics.EmblemTexture(H9CmdUi_Frame(), emblem, size);
}

bool H9TeamSel_Waits()
{
	return gHUD.m_Menu.m_fMenuDisplayed && !gHUD.m_iIntermission && H9Vgui_Menu("tsm.side") != nullptr && H9TeamSel_Takes("tsm.side");
}

bool H9TeamSel_IsUp()
{
	return H9TeamSel_Waits() && !(gViewPort && gViewPort->WelcomeUp());
}

bool H9TeamSel_Enter()
{
	if (!H9TeamSel_IsUp() || Board())
		return false;
	Fill();
	Do(PICK_AUTO);
	return true;
}

void H9TeamSel_NewMap()
{
	s_bMotdCame = false;
}

bool H9TeamSel_HoldsMotd()
{
	const bool first = !s_bMotdCame;
	s_bMotdCame = true;
	return first && H9TeamSel_Takes("tsm.side") && H9Strategy_OnMap() && !(s_cvMotd && s_cvMotd->value != 0.0f);
}

bool H9TeamSel_Click()
{
	if (!H9TeamSel_IsUp() || Board())
		return false;
	int mx = 0, my = 0;
	IN_GetMousePos(&mx, &my);
	const Pick p = Shown(FittedUi()).At((float)mx, (float)my);
	if (p != PICK_NONE)
		Do(p);
	return true;
}

bool H9TeamSel_TakesSlot(int slot)
{
	if (!H9TeamSel_IsUp())
		return false;
	Fill();
	const Pick p = PickOf(slot, s_model.sides);
	if (p != PICK_AUTO && FullBy(s_model, p) <= 0)
		return false;
	Do(p);
	return true;
}
// ---- end H9 team select ----------------------------------------------------------------------------------------------------------------------
