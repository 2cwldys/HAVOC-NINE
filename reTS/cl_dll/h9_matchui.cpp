// ---- H9 match modes: the UI v2 look, who gets it (h9_matchui.h) -------------------------------------------------------------------------------
#include "hud.h"
#include "cl_util.h"
#include "player_info.h"
#include "vgui_TeamFortressViewport.h"
#include "h9_cmdui_engine.h"
#include "h9_customvgui.h" // NewLook
#include "h9_matchhud_v2.h"
#include "h9_matchui.h"
#include "h9_entmod_v2.h"
#include "h9_racehud.h" // H9RaceHud_Here
#include "h9_sthud.h"	// H9StHud_UnderBoard
#include "h9_strategy_hud.h" // H9Strategy_OnMap
#include "ms/objpanel.h"	// MSObjPanel_CharacterMap

#include <stdio.h>
#include <string.h>

namespace
{
cvar_t *s_cvOn, *s_cvOld;
char s_level[64];
int s_said = -1; // the server's word on this map, -1 none yet
h9match::Kind s_kind = h9match::K_NONE;
bool s_race, s_entmod;		 // what s_kind was worked out with
float s_flAsked = -1000;	 // when the server's info was last looked at
h9entmod::Card s_card;		 // the entity EntMod last spoke of

void Decide() { s_kind = h9match::KindOf(s_level, s_said, s_race, s_entmod); }

// A new map: the word given on the last one is no word on this. A race and EntMod's tools are known only once the server has said so.
void CheckLevel()
{
	const char* level = gEngfuncs.pfnGetLevelName();
	if (!level)
		level = "";
	const bool another = 0 != strncmp(level, s_level, sizeof(s_level) - 1);
	if (another)
	{
		snprintf(s_level, sizeof(s_level), "%s", level);
		s_said = -1;
		s_flAsked = -1000;
		s_card = h9entmod::Card();
	}
	const float now = gEngfuncs.GetClientTime();
	const bool race = H9RaceHud_Here();
	bool entmod = s_entmod;
	if (now < s_flAsked || now - s_flAsked > 1.0f)
	{
		s_flAsked = now;
		const char* v = gEngfuncs.ServerInfo_ValueForKey("entmod");
		entmod = v && v[0] == '1';
	}
	if (!another && race == s_race && entmod == s_entmod)
		return;
	s_race = race, s_entmod = entmod;
	Decide();
}

class CHudH9EntCard : public CHudBase
{
public:
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool VidInit() override { return true; }
	bool Draw(float flTime) override
	{
		if (!H9MatchUi_EntMod() || !s_card.Shown(flTime) || H9StHud_UnderBoard())
			return true;
		cmdui::Ui& ui = H9CmdUi_Frame();
		h9entmod::Draw(ui, s_card, ui.S(28), ui.S(110), flTime); // under the power-up and the zoom
		return true;
	}
};
CHudH9EntCard s_cardHud;
} // namespace

void H9MatchUi_Init()
{
	s_cvOn = CVAR_CREATE("cl_h9_match_ui", "1", FCVAR_ARCHIVE);
	s_cvOld = CVAR_CREATE("cl_h9_entmod_ui", "", 0); // the EntMod maps' own switch for a day (1.75), h9_customvgui now: a 0 saved then becomes h9_customvgui 2, once
	s_cardHud.Init();
	gHUD.AddHudElem(&s_cardHud);
}

bool H9MatchUi_On()
{
	CheckLevel();
	if (s_kind == h9match::K_NONE)
		return false;
	if (s_cvOld != nullptr && s_cvOld->string[0] != 0)
	{
		if (s_cvOld->value == 0.0f && h9customvgui::NewLook())
			gEngfuncs.Cvar_Set("h9_customvgui", "2");
		gEngfuncs.Cvar_Set("cl_h9_entmod_ui", "");
	}
	if (s_kind == h9match::K_PLAIN && (H9Strategy_OnMap() || MSObjPanel_CharacterMap())) // by the server's word, whatever the map's name
		return false;
	if (!h9customvgui::NewLook())
		return false;
	const bool ownSwitch = s_kind != h9match::K_ENTMOD && s_kind != h9match::K_PLAIN; // the match modes and the races have one of their own too
	return (!ownSwitch || (s_cvOn != nullptr && s_cvOn->value != 0.0f)) && H9CmdUi_Can();
}

bool H9MatchUi_TsMode()
{
	CheckLevel();
	return s_kind == h9match::K_PLAIN && !H9Strategy_OnMap() && !MSObjPanel_CharacterMap();
}

bool H9MatchUi_EntMod() { return H9MatchUi_On() && s_kind == h9match::K_ENTMOD; }

bool H9MatchUi_Open() { return H9MatchUi_On() && s_kind != h9match::K_MATCH; }

bool H9MatchUi_EntLine(const char* text) { return H9MatchUi_EntMod() && h9entmod::Read(s_card, text, gEngfuncs.GetClientTime()); }

void H9MatchUi_Heard(bool plays)
{
	CheckLevel();
	s_said = plays ? 1 : 0;
	Decide();
}

int H9MatchUi_Side()
{
	const cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	const int side = me && me->index >= 1 && me->index <= MAX_PLAYERS_HUD ? g_PlayerExtraInfo[me->index].teamnumber : 0;
	return side >= 1 && side <= 4 ? side : 0;
}
// ---- end H9 match modes ------------------------------------------------------------------------------------------------------------------------
