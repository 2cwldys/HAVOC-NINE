// ---- H9 match modes: the UI v2 look, who gets it (h9_matchui.h) -------------------------------------------------------------------------------
#include "hud.h"
#include "cl_util.h"
#include "player_info.h"
#include "vgui_TeamFortressViewport.h"
#include "h9_cmdui_engine.h"
#include "h9_matchhud_v2.h"
#include "h9_matchui.h"

#include <stdio.h>
#include <string.h>

namespace
{
cvar_t* s_cvOn;
char s_level[64];
int s_said = -1; // the server's word on this map, -1 none yet
bool s_look;

// A new map: the word given on the last one is no word on this.
void CheckLevel()
{
	const char* level = gEngfuncs.pfnGetLevelName();
	if (!level)
		level = "";
	if (0 == strncmp(level, s_level, sizeof(s_level) - 1))
		return;
	snprintf(s_level, sizeof(s_level), "%s", level);
	s_said = -1;
	s_look = h9match::Look(s_level, s_said);
}
} // namespace

void H9MatchUi_Init()
{
	s_cvOn = CVAR_CREATE("cl_h9_match_ui", "1", FCVAR_ARCHIVE);
}

bool H9MatchUi_On()
{
	if (s_cvOn == nullptr || s_cvOn->value == 0.0f)
		return false;
	CheckLevel();
	return s_look && H9CmdUi_Can();
}

void H9MatchUi_Heard(bool plays)
{
	CheckLevel();
	s_said = plays ? 1 : 0;
	s_look = h9match::Look(s_level, s_said);
}

int H9MatchUi_Side()
{
	const cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	const int side = me && me->index >= 1 && me->index <= MAX_PLAYERS_HUD ? g_PlayerExtraInfo[me->index].teamnumber : 0;
	return side >= 1 && side <= 4 ? side : 0;
}
// ---- end H9 match modes ------------------------------------------------------------------------------------------------------------------------
