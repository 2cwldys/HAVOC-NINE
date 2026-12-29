/***
*
*	Copyright (c) 1999, Valve LLC. All rights reserved.
*	
*	This product contains software technology licensed from Id 
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc. 
*	All Rights Reserved.
*
*   Use, distribution, and modification of this source code and/or resulting
*   object code is restricted to non-commercial enhancements to products from
*   Valve LLC.  All other use, distribution, or modification is prohibited
*   without written permission from Valve LLC.
*
****/
//
// death notice
//
#include "hud.h"
#include "cl_util.h"
#include "parsemsg.h"
#include "ts_hud.h"

#include <string.h>
#include <stdio.h>

#include "vgui_TeamFortressViewport.h"
#include "h9_blade_hud.h"
#include "h9_matchui.h" // H9MatchUi_On: the match modes' new look
#include "h9_cmdui_engine.h"
#include "h9_matchtext_v2.h"
#include "h9_strategy_hud.h" // H9Strategy_FeedRight: left of Strategy's radar while it is drawn
#include "h9_respawn.h" // H9Respawn_Killed: who killed him, on his respawn screen
#include "h9_stnote.h"       // H9 Strategy: the notices draw the kill feed on a Strategy map
#include "h9_stnote_calc.h"  // KF_*

DECLARE_MESSAGE(m_DeathNotice, DeathMsg);

struct DeathNoticeItem
{
	char szKiller[MAX_PLAYER_NAME_LENGTH * 2];
	char szVictim[MAX_PLAYER_NAME_LENGTH * 2];
	int iId; // the index number of the associated sprite
	bool iSuicide;
	bool iTeamKill;
	bool iNonPlayerKill;
	float flDisplayTime;
	float* KillerColor;
	float* VictimColor;
	int iKiller, iVictim, iKillerSide, iVictimSide; // H9: for the match modes' new look
	char szWeapon[32]; // the weapon's name, drawn as text in place of a sprite (client.dll item +0x9c)
};

#define MAX_DEATHNOTICES 4
static int DEATHNOTICE_DISPLAY_TIME = 6;

// The notices stack from y 20, 20 apart, text and sprite on the same line (client.dll @0x1001b020).
#define DEATHNOTICE_TOP 20

DeathNoticeItem rgDeathNoticeList[MAX_DEATHNOTICES + 1];

float g_ColorBlue[3] = {0.6, 0.8, 1.0};
float g_ColorRed[3] = {1.0, 0.25, 0.25};
float g_ColorGreen[3] = {0.6, 1.0, 0.6};
float g_ColorYellow[3] = {1.0, 0.7, 0.0};
float g_ColorGrey[3] = {0.8, 0.8, 0.8};

float* GetClientColor(int clientIndex)
{
	// Strategy, a side the server gave a colour (kept here: a notice holds the pointer)
	static float s_side[5][3];
	const int tn = g_PlayerExtraInfo[clientIndex].teamnumber;
	int r, g, b;
	if (tn >= 1 && tn <= 4 && H9MatchUi_On())
	{
		const cmdui::Rgb c = cmdui::SideCol(tn);
		s_side[tn][0] = c.r / 255.0f, s_side[tn][1] = c.g / 255.0f, s_side[tn][2] = c.b / 255.0f;
		return s_side[tn];
	}
	if (tn >= 1 && tn <= 4 && H9Strategy_TeamColour(tn, r, g, b))
	{
		s_side[tn][0] = r / 255.0f, s_side[tn][1] = g / 255.0f, s_side[tn][2] = b / 255.0f;
		return s_side[tn];
	}
	switch (g_PlayerExtraInfo[clientIndex].teamnumber)
	{
	case 1:
		return g_ColorBlue;
	case 2:
		return g_ColorRed;
	case 3:
		return g_ColorYellow;
	case 4:
		return g_ColorGreen;
	case 0:
		return g_ColorYellow;

	default:
		return g_ColorGrey;
	}

	return NULL;
}

bool CHudDeathNotice::Init()
{
	gHUD.AddHudElem(this);

	HOOK_MESSAGE(DeathMsg);

	CVAR_CREATE("hud_deathnotice_time", "6", 0); // flags 0, as client.dll (0x1001afc7)

	return true;
}


void CHudDeathNotice::InitHUDData()
{
	memset(rgDeathNoticeList, 0, sizeof(rgDeathNoticeList));
}


bool CHudDeathNotice::VidInit()
{
	m_HUD_d_skull = gHUD.GetSpriteIndex("d_skull");

	return true;
}

// As client.dll @0x1001b020: a notice names its weapon in text (orange) when it has one, and only a
// notice with none (a suicide, a team kill, a weapon-less death) draws the skull, white, or green for
// a team kill.
bool CHudDeathNotice::Draw(float flTime)
{
	int x, y, r, g, b;

	// client.dll 0x1001b020: nothing while nohud is set
	if (TSHud_NoHud())
		return true;
	// H9 Strategy: the notices draw the kill feed there (h9_stnote.cpp)
	if (H9StNote_KillFeed())
		return true;

	for (int i = 0; i < MAX_DEATHNOTICES; i++)
	{
		if (rgDeathNoticeList[i].iId == 0)
			break; // we've gone through them all

		if (rgDeathNoticeList[i].flDisplayTime < flTime)
		{ // display time has expired
			// remove the current item from the list
			memmove(&rgDeathNoticeList[i], &rgDeathNoticeList[i + 1], sizeof(DeathNoticeItem) * (MAX_DEATHNOTICES - i));
			i--; // continue on the next item;  stop the counter getting incremented
			continue;
		}

		rgDeathNoticeList[i].flDisplayTime = V_min(rgDeathNoticeList[i].flDisplayTime, gHUD.m_flTime + DEATHNOTICE_DISPLAY_TIME);

		// Only draw if the viewport will let me
		if (gViewPort && gViewPort->AllowedToPrintText())
		{
			// H9: the match modes' new look (h9_matchtext_v2.h), under the match bar where the screen is too narrow for both
			if (H9MatchUi_On())
			{
				const DeathNoticeItem& d = rgDeathNoticeList[i];
				const cl_entity_t* me = gEngfuncs.GetLocalPlayer();
				cmdui::Ui& ui = H9CmdUi_Frame();
				h9match::KillLine l;
				l.killer = d.iSuicide ? "" : d.szKiller, l.victim = d.iNonPlayerKill ? "" : d.szVictim, l.weapon = d.szWeapon;
				l.killerSide = d.iKillerSide, l.victimSide = d.iVictimSide, l.teamKill = d.iTeamKill;
				l.me = me && d.iVictim == me->index, l.mine = me && d.iKiller == me->index && !l.me;
				float top = ui.S(18);
				if (gEngfuncs.pfnGetCvarFloat("cl_showfps") != 0.0f) // the counter stands in this corner
					top = fmaxf(top, 32.0f);
				int bx, by, bw, bh;
				if (H9Vgui_MatchBar(bx, by, bw, bh) && bx + bw > ScreenWidth - ui.S(28 + 460))
					top = fmaxf(top, (float)(by + bh) + ui.S(4));
				const float left = d.flDisplayTime - flTime;
				h9match::TextPainter(ui).Kill(l, ScreenWidth - ui.S(28), top + i * ui.S(h9match::TextPainter::KILL_STEP), left < 0.4f ? left / 0.4f : 1.0f);
				continue;
			}

			// Draw the death notice
			y = DEATHNOTICE_TOP * (i + 1);

			const bool weaponText = '\0' != rgDeathNoticeList[i].szWeapon[0];
			int id = (rgDeathNoticeList[i].iId == -1) ? m_HUD_d_skull : rgDeathNoticeList[i].iId;
			// H9: the screen's right edge, or left of Strategy's radar while it is drawn (h9_strategy_hud.cpp); the edge in every other mode
			const int right = H9Strategy_FeedRight();
			if (!weaponText)
				x = right - ConsoleStringLen(rgDeathNoticeList[i].szVictim) - (gHUD.GetSpriteRect(id).right - gHUD.GetSpriteRect(id).left) - 5;
			else
				x = right - ConsoleStringLen(rgDeathNoticeList[i].szVictim) - ConsoleStringLen(rgDeathNoticeList[i].szWeapon) - 10;

			if (!rgDeathNoticeList[i].iSuicide)
			{
				x -= (5 + ConsoleStringLen(rgDeathNoticeList[i].szKiller));

				// Draw killers name
				if (rgDeathNoticeList[i].KillerColor)
					gEngfuncs.pfnDrawSetTextColor(rgDeathNoticeList[i].KillerColor[0], rgDeathNoticeList[i].KillerColor[1], rgDeathNoticeList[i].KillerColor[2]);
				x = 5 + DrawConsoleString(x, y, rgDeathNoticeList[i].szKiller);
			}

			if (!weaponText)
			{
				r = 255;
				g = 255;
				b = 255;
				if (rgDeathNoticeList[i].iTeamKill)
				{
					r = 10;
					g = 240;
					b = 10; // display it in sickly green
				}

				// Draw death weapon
				SPR_Set(gHUD.GetSprite(id), r, g, b);
				SPR_DrawAdditive(0, x, y, &gHUD.GetSpriteRect(id));

				x += (gHUD.GetSpriteRect(id).right - gHUD.GetSpriteRect(id).left);
			}
			else
			{
				// the weapon's name, orange
				gEngfuncs.pfnDrawSetTextColor(1.0f, 0.5f, 0.2f);
				x = 5 + DrawConsoleString(x, y, rgDeathNoticeList[i].szWeapon);
			}

			// Draw victims name (if it was a player that was killed)
			if (!rgDeathNoticeList[i].iNonPlayerKill)
			{
				if (rgDeathNoticeList[i].VictimColor)
					gEngfuncs.pfnDrawSetTextColor(rgDeathNoticeList[i].VictimColor[0], rgDeathNoticeList[i].VictimColor[1], rgDeathNoticeList[i].VictimColor[2]);
				x = DrawConsoleString(x, y, rgDeathNoticeList[i].szVictim);
			}
		}
	}

	return true;
}

// This message handler may be better off elsewhere
bool CHudDeathNotice::MsgFunc_DeathMsg(const char* pszName, int iSize, void* pbuf)
{
	m_iFlags |= HUD_ACTIVE;

	BEGIN_READ(pbuf, iSize);

	int killer = READ_BYTE();
	int victim = READ_BYTE();

	char killedwith[32];
	strcpy(killedwith, "d_");
	strncat(killedwith, READ_STRING(), sizeof(killedwith) - 3);
	// H9: a byte of flags after the name (mp.dll change 130): 1 the name is a monster's, the killer's; 2 a headshot; 4 a vehicle's kill
	int deathFlags = READ_BYTE();
	if (deathFlags < 0)
		deathFlags = 0; // none sent
	const bool monster = (deathFlags & 1) != 0 && killer == 0;

	if (gViewPort)
		gViewPort->DeathMsg(killer, victim);
	const cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	if (me != nullptr && killer != me->index && victim != me->index && H9Blade_Dueling())
		return true; // H9: in a duel there is nobody else (src/ts_duel.sma)

	gHUD.m_Spectator.DeathMessage(victim);
	int i;
	for (i = 0; i < MAX_DEATHNOTICES; i++)
	{
		if (rgDeathNoticeList[i].iId == 0)
			break;
	}
	if (i == MAX_DEATHNOTICES)
	{ // move the rest of the list forward to make room for this item
		memmove(rgDeathNoticeList, rgDeathNoticeList + 1, sizeof(DeathNoticeItem) * MAX_DEATHNOTICES);
		i = MAX_DEATHNOTICES - 1;
	}

	if (gViewPort)
		gViewPort->GetAllPlayersInfo();

	// Get the Killer's name
	const char* killer_name = g_PlayerInfoList[killer].name;
	if (!killer_name)
	{
		killer_name = "";
		rgDeathNoticeList[i].szKiller[0] = 0;
	}
	else
	{
		rgDeathNoticeList[i].KillerColor = GetClientColor(killer);
		strncpy(rgDeathNoticeList[i].szKiller, killer_name, MAX_PLAYER_NAME_LENGTH);
		rgDeathNoticeList[i].szKiller[MAX_PLAYER_NAME_LENGTH - 1] = 0;
	}

	// Get the Victim's name
	const char* victim_name = NULL;
	// If victim is -1, the killer killed a specific, non-player object (like a sentrygun)
	if (((char)victim) != -1)
		victim_name = g_PlayerInfoList[victim].name;
	if (!victim_name)
	{
		victim_name = "";
		rgDeathNoticeList[i].szVictim[0] = 0;
	}
	else
	{
		rgDeathNoticeList[i].VictimColor = GetClientColor(victim);
		strncpy(rgDeathNoticeList[i].szVictim, victim_name, MAX_PLAYER_NAME_LENGTH);
		rgDeathNoticeList[i].szVictim[MAX_PLAYER_NAME_LENGTH - 1] = 0;
	}

	// Is it a non-player object kill?
	if (((char)victim) == -1)
	{
		rgDeathNoticeList[i].iNonPlayerKill = true;

		// Store the object's name in the Victim slot (skip the d_ bit)
		strcpy(rgDeathNoticeList[i].szVictim, killedwith + 2);
	}
	else
	{
		if (monster)
		{
			strncpy(rgDeathNoticeList[i].szKiller, killedwith + 2, sizeof(rgDeathNoticeList[i].szKiller) - 1);
			rgDeathNoticeList[i].szKiller[sizeof(rgDeathNoticeList[i].szKiller) - 1] = 0;
			rgDeathNoticeList[i].KillerColor = g_ColorGrey;
			killedwith[2] = 0; // no weapon: the skull stands between the two names
		}
		else if (killer == victim || killer == 0)
			rgDeathNoticeList[i].iSuicide = true;

		if (0 == strcmp(killedwith, "d_teammate"))
			rgDeathNoticeList[i].iTeamKill = true;
	}

	// No sprite lookup (client.dll @0x1001b581): every notice takes the skull, which Draw uses only
	// when there is no weapon name to write. The name is the message's string, when it has one.
	rgDeathNoticeList[i].iId = -1;
	rgDeathNoticeList[i].szWeapon[0] = 0;
	if (strlen(killedwith) > 2)
		strcpy(rgDeathNoticeList[i].szWeapon, killedwith + 2);

	// H9 Strategy: the notices draw the kill feed in their column (h9_stnote.cpp, docs\STRATEGY.txt 15.10d)
	{
		const int kt = (killer >= 1 && killer <= MAX_PLAYERS_HUD) ? g_PlayerExtraInfo[killer].teamnumber : 0;
		const int vt = (((char)victim) != -1 && victim >= 1 && victim <= MAX_PLAYERS_HUD) ? g_PlayerExtraInfo[victim].teamnumber : 0;
		rgDeathNoticeList[i].iKiller = killer, rgDeathNoticeList[i].iVictim = victim;
		rgDeathNoticeList[i].iKillerSide = !monster && kt >= 1 && kt <= 4 ? kt : 0, rgDeathNoticeList[i].iVictimSide = vt >= 1 && vt <= 4 ? vt : 0;
		int kf = 0;
		if (deathFlags & 2)
			kf |= h9note::KF_HEADSHOT;
		if (deathFlags & 4)
			kf |= h9note::KF_VEHICLE;
		if (rgDeathNoticeList[i].iSuicide)
			kf |= h9note::KF_SUICIDE;
		if (rgDeathNoticeList[i].iTeamKill)
			kf |= h9note::KF_TEAMKILL;
		if (rgDeathNoticeList[i].iNonPlayerKill)
			kf |= h9note::KF_OBJECT;
		if (monster)
			kf |= h9note::KF_MONSTER;
		cl_entity_t* me = gEngfuncs.GetLocalPlayer();
		if (me && victim == me->index)
			H9Respawn_Killed(killer, rgDeathNoticeList[i].szKiller, monster ? 0 : kt, monster && !rgDeathNoticeList[i].szWeapon[0] ? "AI soldier" : rgDeathNoticeList[i].szWeapon, rgDeathNoticeList[i].iSuicide);
		H9StNote_Kill(rgDeathNoticeList[i].szKiller, monster ? 0 : kt, rgDeathNoticeList[i].szVictim, vt,
			rgDeathNoticeList[i].iTeamKill ? "team kill" : rgDeathNoticeList[i].szWeapon, kf);
	}

	DEATHNOTICE_DISPLAY_TIME = CVAR_GET_FLOAT("hud_deathnotice_time");
	rgDeathNoticeList[i].flDisplayTime = gHUD.m_flTime + DEATHNOTICE_DISPLAY_TIME;

	if (rgDeathNoticeList[i].iNonPlayerKill)
	{
		ConsolePrint(rgDeathNoticeList[i].szKiller);
		ConsolePrint(" killed a ");
		ConsolePrint(rgDeathNoticeList[i].szVictim);
		ConsolePrint("\n");
		rgDeathNoticeList[i].szWeapon[0] = 0;
	}
	else
	{
		// record the death notice in the console; a suicide and a team kill keep no weapon name, so
		// they draw the skull (client.dll @0x1001b615-0x1001b6c9)
		if (rgDeathNoticeList[i].iSuicide)
		{
			ConsolePrint(rgDeathNoticeList[i].szVictim);

			if (0 == strcmp(killedwith, "d_world"))
			{
				ConsolePrint(" died");
			}
			else
			{
				ConsolePrint(" killed self");
			}
			rgDeathNoticeList[i].szWeapon[0] = 0;
		}
		else if (rgDeathNoticeList[i].iTeamKill)
		{
			ConsolePrint(rgDeathNoticeList[i].szKiller);
			ConsolePrint(" killed his teammate ");
			ConsolePrint(rgDeathNoticeList[i].szVictim);
			rgDeathNoticeList[i].szWeapon[0] = 0;
		}
		else
		{
			ConsolePrint(rgDeathNoticeList[i].szKiller);
			ConsolePrint(" killed ");
			ConsolePrint(rgDeathNoticeList[i].szVictim);
		}

		if (!monster && '\0' != *killedwith && (*killedwith > 13) && 0 != strcmp(killedwith, "d_world") && !rgDeathNoticeList[i].iTeamKill)
		{
			ConsolePrint(" with ");

			// replace the code names with the 'real' names
			if (0 == strcmp(killedwith + 2, "egon"))
				strcpy(killedwith, "d_gluon gun");
			if (0 == strcmp(killedwith + 2, "gauss"))
				strcpy(killedwith, "d_tau cannon");

			ConsolePrint(killedwith + 2); // skip over the "d_" part
		}

		ConsolePrint("\n");
	}

	return true;
}
