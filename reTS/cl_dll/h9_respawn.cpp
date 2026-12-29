// ---- H9 Strategy: the respawn screen in the game (h9_respawn.h) ------------------------------------------------------------------------------
#include "hud.h"
#include "h9_vidinit.h" // H9: a new size of the window is no new map
#include "cl_util.h"
#include "vgui_TeamFortressViewport.h"
#include "vgui_SpectatorPanel.h"
#include "keydefs.h"
#include "player_info.h"
#include "h9_cmdui_engine.h"
#include "h9_commander_view.h" // H9Commander_IsUp
#include "h9_respawn.h"
#include "h9_respawn_v2.h"
#include "h9_sthud.h"
#include "h9_stnote.h"         // H9StNote_Status
#include "h9_strategy_hud.h"
#include "h9_matchui.h" // H9MatchUi_On: the match modes' new look
#include "h9_sttab.h"          // H9StTab_IsUp: the kit window stands over the cards
#include "h9_teamsel.h"
#include "h9_vgui.h"

#include <stdio.h>
#include <string.h>

extern int g_iUser1, g_iUser2;
extern bool g_iVisibleMouse;
void IN_GetMousePos(int* mx, int* my);
bool TS_VGUIMenuUp();

namespace
{
using namespace h9respawn;

Model s_m;
bool s_bAway;    // the cards are put away: he watches
bool s_bPlayed;  // the match ran while he was dead
bool s_bWasUp;
bool s_bSpecMenu; // TS's spectator menu stands in the strip's place
bool s_bWasDead;

bool Dead()
{
	return g_iUser1 != 0 || gHUD.m_Health.m_iHealth <= 0;
}
bool Look()
{
	return ((H9CmdUi_On() && H9Strategy_OnMap()) || H9MatchUi_On()) && !gHUD.m_iIntermission;
}
bool Fresh()
{
	return s_m.info.have && gHUD.m_flTime >= s_m.info.at && gHUD.m_flTime - s_m.info.at < STALE;
}
bool Covered()
{
	return H9StTab_IsUp() || H9TeamSel_IsUp() || H9Commander_IsUp() || (gViewPort && gViewPort->IsScoreBoardVisible());
}

// The strip shows, and TS's menu may take its place
bool CanSpecMenu()
{
	return Look() && Dead() && g_iUser1 != 0 && gViewPort && gViewPort->m_pSpectatorPanel && 0 == gHUD.m_pCvarNoHud->value && !Covered() && (s_bAway || !Fresh());
}
void SetSpecMenu(bool open)
{
	open = open && CanSpecMenu();
	if (open == s_bSpecMenu || !gViewPort || !gViewPort->m_pSpectatorPanel)
		return;
	s_bSpecMenu = open;
	gViewPort->UpdateSpectatorPanel(); // the bar comes, or goes with its buttons
	if (open)
	{
		gViewPort->m_pSpectatorPanel->ShowMenu(true);
		s_bSpecMenu = gViewPort->m_pSpectatorPanel->isVisible();
	}
	gViewPort->UpdateCursorState();
}

// the key a command is on, in capitals; what stands for it when it is on none
void KeyFor(const char* cmd, const char* none, char* out, size_t cap)
{
	const char* k = gEngfuncs.Key_LookupBinding ? gEngfuncs.Key_LookupBinding(cmd) : nullptr;
	snprintf(out, cap, "%s", k && k[0] ? k : none);
	for (char* c = out; *c; c++)
		if (*c >= 'a' && *c <= 'z')
			*c -= 32;
}

bool MatchRuns()
{
	const h9note::Status& st = H9StNote_Status();
	return st.Shown(gHUD.m_flTime) && st.ext && st.clock > 0;
}

void Fill()
{
	const h9note::Status& st = H9StNote_Status();
	const bool have = st.Shown(gHUD.m_flTime);
	s_m.side = have ? st.side : H9Strategy_Model().side;
	s_m.playing = MatchRuns();
	s_bPlayed = s_bPlayed || s_m.playing;
	s_m.wave = have && st.ext ? st.wave : -1;
	s_m.wavePeriod = have ? st.wavePeriod : 0;
	s_m.waiting = have ? st.waiting : 0;
}

const char* CameraName()
{
	switch (g_iUser1)
	{
	case 1: return "chase camera";
	case 2: return "free chase camera";
	case 3: return "free camera";
	case 4:
	case 5: return "first person";
	default: return "";
	}
}

void DrawStrip()
{
	Watch w;
	static char cam[24], next[24], menu[24], extra[80];
	KeyFor("+jump", "SPACE", cam, sizeof(cam));
	const char* note = H9Vgui_NoticeText("tsm.spec");
	// a dead player's attack key goes from one of his side to the next (ts_matchmode, while its notice stands); else observer.cpp's forward key
	KeyFor(note ? "+attack" : "+forward", note ? "MOUSE1" : "W", next, sizeof(next));
	KeyFor("+duck", "CTRL", menu, sizeof(menu));
	w.camKey = cam, w.nextKey = next, w.menuKey = menu;
	w.camera = CameraName();
	if (g_iUser2 >= 1 && g_iUser2 <= MAX_PLAYERS_HUD && g_iUser1 != 3)
	{
		gEngfuncs.pfnGetPlayerInfo(g_iUser2, &g_PlayerInfoList[g_iUser2]);
		const char* n = g_PlayerInfoList[g_iUser2].name;
		w.name = n ? n : "";
		w.side = g_PlayerExtraInfo[g_iUser2].teamnumber;
	}
	// what the server adds for one who joined late: "You come in with ..."
	const char* come = note ? strstr(note, "You come in") : nullptr;
	extra[0] = 0;
	if (come)
	{
		snprintf(extra, sizeof(extra), "%s", come);
		if (char* nl = strpbrk(extra, "\r\n"))
			*nl = 0;
	}
	w.extra = extra;
	w.cards = Fresh() && s_bAway;
	h9respawn::Painter(H9CmdUi_Frame()).DrawWatch(w);
}

void Pick(int card)
{
	if (card < 0 || card > s_m.info.num)
		return;
	const h9respawn::Point* p = card > 0 ? &s_m.info.pt[card - 1] : nullptr;
	if (p && p->state != SP_OPEN)
	{
		PlaySound("common/wpn_denyselect.wav", 0.6f);
		return;
	}
	char cmd[32];
	s_m.info.chosen = p ? p->handle : 0; // the server's next message says so too, or puts it right
	snprintf(cmd, sizeof(cmd), "st_spawn_at %d\n", s_m.info.chosen);
	gEngfuncs.pfnServerCmd(cmd);
	PlaySound("common/wpn_select.wav", 0.6f);
}
void Kit()
{
	gEngfuncs.pfnServerCmd("st_loadout_menu\n");
	PlaySound("common/wpn_select.wav", 0.6f);
}
void Away(bool away)
{
	s_bAway = away;
	PlaySound(away ? "common/wpn_hudoff.wav" : "common/wpn_hudon.wav", 0.5f);
	if (gViewPort)
		gViewPort->UpdateCursorState();
}

class CHudH9Respawn : public CHudBase
{
public:
	bool Init() override
	{
		m_iFlags |= HUD_ACTIVE;
		return true;
	}
	bool VidInit() override
	{
		if (H9VidInit_Resize())
			return true;
		s_m = Model();
		s_bAway = s_bWasDead = s_bSpecMenu = s_bPlayed = false;
		return true;
	}
	void Think() override
	{
		const bool dead = Dead();
		if (!dead)
			s_bPlayed = false;
		if (s_bWasDead && !dead) // he plays again: the next death opens the cards anew
		{
			s_bAway = false;
			s_m.info.have = false;
			s_m.killer[0] = s_m.weapon[0] = 0;
			s_m.suicide = 0;
		}
		s_bWasDead = dead;
		if (s_bSpecMenu && !CanSpecMenu())
			SetSpecMenu(false);
		const bool up = H9Respawn_IsUp();
		if (up != s_bWasUp)
		{
			s_bWasUp = up;
			if (gViewPort)
				gViewPort->UpdateCursorState();
		}
	}
	bool Draw(float) override
	{
		if (!H9Respawn_OwnsWatch() || Covered())
			return true;
		if (H9Respawn_IsUp())
		{
			Fill();
			cmdui::Ui& ui = H9CmdUi_Frame();
			int mx = 0, my = 0;
			IN_GetMousePos(&mx, &my);
			s_m.hover = g_iVisibleMouse ? Build(ui, s_m).At((float)mx, (float)my) : -1;
			h9respawn::Painter(ui).Draw(s_m, (float)H9StHud_ObjectiveBottom());
		}
		else if (g_iUser1 != 0 && !s_bSpecMenu)
			DrawStrip();
		return true;
	}
};
CHudH9Respawn s_Hud;
} // namespace

void H9Respawn_Init()
{
	s_Hud.Init();
	gHUD.AddHudElem(&s_Hud);
}

bool H9Respawn_OwnsWatch()
{
	return Look() && Dead();
}

bool H9Respawn_SpecMenuUp()
{
	return s_bSpecMenu;
}
bool H9Respawn_SpecMenu(bool open)
{
	if (!H9Respawn_OwnsWatch())
		return false;
	SetSpecMenu(open);
	return true;
}
void H9Respawn_Duck()
{
	if (s_bSpecMenu || CanSpecMenu())
		SetSpecMenu(!s_bSpecMenu);
}

bool H9Respawn_Msg(int op, const void* buf, int size)
{
	if (op == OP_SPAWN)
	{
		if (ParseSpawn(buf, size, s_m.info))
			s_m.info.at = gHUD.m_flTime;
		return true;
	}
	if (op == OP_SPAWNS)
	{
		ParseSpawns(buf, size, s_m.info);
		return true;
	}
	return false;
}

void H9Respawn_Killed(int, const char* name, int side, const char* weapon, bool suicide)
{
	snprintf(s_m.killer, sizeof(s_m.killer), "%s", name ? name : "");
	snprintf(s_m.weapon, sizeof(s_m.weapon), "%s", weapon ? weapon : "");
	s_m.killerSide = side;
	s_m.suicide = suicide ? 1 : 0;
}

bool H9Respawn_IsUp()
{
	if (s_bPlayed && !MatchRuns()) // the match he died in is over: there is no place to come back to
		return false;
	return H9Respawn_OwnsWatch() && Fresh() && !s_bAway && !Covered();
}

bool H9Respawn_Click()
{
	if (!H9Respawn_IsUp())
		return false;
	int mx = 0, my = 0;
	IN_GetMousePos(&mx, &my);
	Fill();
	const int at = Build(H9CmdUi_Frame(), s_m).At((float)mx, (float)my);
	if (at == HOVER_KIT)
		Kit();
	else if (at == HOVER_WATCH)
		Away(true);
	else
		Pick(at);
	return true;
}

bool H9Respawn_TakesSlot(int slot)
{
	if (!H9Respawn_OwnsWatch() || !Fresh() || Covered())
		return false;
	if (slot == 10)
	{
		Away(!s_bAway);
		return true;
	}
	if (s_bAway)
		return false;
	Pick(slot - 1);
	return true;
}

bool H9Respawn_KeyInput(bool down, int keynum)
{
	if ((keynum != 'l' && keynum != 'L') || !H9Respawn_IsUp() || TS_VGUIMenuUp())
		return false;
	if (down)
		Kit();
	return true;
}
// ---- end H9 respawn screen --------------------------------------------------------------------------------------------------------------------

// CHud::VidInit calls this (hud.cpp): the H9 elements are not on its list.
void H9Respawn_VidInit()
{
	s_Hud.VidInit();
}
