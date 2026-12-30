/***
*
*	Copyright (c) 1996-2002, Valve LLC. All rights reserved.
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
// hud.cpp
//
// implementation of CHud class
//

#include "hud.h"
#include "cl_util.h"
#include <string.h>
#include <stdio.h>
#include "parsemsg.h"
#include "ts_attachments.h" // TS_Attachments_Init — the per-player laser/flashlight attach state
#include "ts_hud.h"			// TSHud_RegisterCvars — registers `nohud` (the original's HUD-off cvar)
#include "ts_particles.h"   // TSParticles_Reset — drop stale per-map sprite handles on VidInit
#include "ts_bullets.h"     // TSBullets_Reset
#include "ts_motionblur.h"  // TS_MotionBlur_Init — the TSMBlur ghost-trail hook
#include "h9_vgui.h"        // H9 VGUI: H9Vgui_Init, the server panels
#include "h9_tts.h"         // H9 text to speech: H9Tts_Init
#include "h9_chatbubble.h"  // H9 chat bubbles: H9ChatBubble_Init
#include "h9_buywindow.h"   // H9 buy window: H9BuyWindow_Init, the loadout rework's window
#include "h9_faction.h"     // H9 faction window: H9Faction_Init, the faction a player is in on an Apollo RP server
#include "h9_arpshop.h"     // H9 ARP shop window: H9ArpShop_Init, buying and selling at a salesman
#include "h9_arpinv.h"      // H9 ARP inventory: H9ArpInv_Init, Apollo RP's inventory and exchange windows
#include "h9_travel.h" // H9: a ship flies to another server: H9Travel_Init, H9Travel_VidInit
#include "h9_blade_hud.h"
#include "h9_healfx.h"
#include "h9_ctxanim.h" // H9 contextual animations: H9CtxAnim_Init, H9CtxAnim_VidInit
#include "h9_shielding.h" // H9 combat shielding: H9Shielding_Init, H9Shielding_VidInit
#include "h9_arpctx.h"      // H9 ARP context menu: H9ArpCtx_Init, the menu of the use key on a player
#include "h9_respawn.h"
#include "h9_teamsel.h"     // H9: the team select window
#include "h9_fullmap.h"
#include "h9_vehdes.h"
#include "h9_sttab.h"       // H9 Strategy tablet: H9StTab_Init, the Strategy menu on the menu key
#include "h9_stmix.h"       // H9 Strategy: H9Mix_Init
#include "h9_farfire.h"     // H9 Strategy: H9Far_Init, gunfire from far away
#include "h9_callouts.h"    // H9 Strategy: H9Callouts_Init, the side's voice
#include "h9_aimview.h"     // H9 Strategy: H9Aim_Init, aiming
#include "h9_stimpact.h"    // H9 Strategy: H9Imp_Init, rounds that strike and pass
#include "h9_hitmark.h"     // H9 Strategy: H9Hitmark_Init, the hit marker
#include "h9_stnote.h"      // H9 Strategy notices: H9StNote_Init, the toasts under the radar and their history
#include "h9_strategy_hud.h" // H9Strategy_TeamColour
#include "h9_matchui.h" // H9MatchUi_On: the match modes' new look
#include "h9_cmdui_engine.h" // H9 Strategy UI v2: H9CmdUi_Init, H9CmdUi_Reset, the look of Strategy's screens (client.dll item 250)
#include "ms/ms_charsel.h" // H9 adventure: MSCharSel_Init, Master Sword's character screen
#include "ms/abilityhud.h" // H9 adventure: MSAbilityHud_Init, the ability meters
#include "ms/implanthud.h" // H9 adventure: MSImplantHud_Init, the implant meters and the neural load bar
#include "ms/scancard.h" // H9 adventure: MSScanCard_Init, the Scanner Eye's brackets and card
#include "ms/smartlock.h" // H9 adventure: MSSmartLock_Init, the Smart Link's lock brackets
#include "h9_implantfx.h" // H9 adventure: H9ImplantFx_Init, the Sandevistan's look and sound
#include "h9_teampaint_view.h" // H9 Strategy: H9TeamPaint_Init, H9TeamPaint_VidInit
#include "h9_medpack_fx.h" // H9 Strategy: H9Medpack_VidInit, the medpack's heal effects
#include "h9_rage.h" // H9: H9Rage_Init, Spice's red rage haze (Apollo RP)
#include "ms/objpanel.h" // H9 adventure: MSObjPanel_Init, the objective panel and the key list
#include "ms/bossbar.h" // H9 adventure: MSBossBar_Init, a strike boss's health bar
#include "ms/shieldbar.h" // H9 adventure: MSShieldBar_Init, the player's shield bar
#include "ms/eventlog.h" // H9 adventure: MSEventLog_Init, the event log at the bottom left
#include "h9_freemouse.h"   // H9FreeMouse_Init: h9_mouse
#include "h9_known.h"       // H9Known_Init: who is a stranger in Apollo RP
#include "h9_arpradar.h"    // H9ArpRadar_Init: the radar of Roleplay and Adventure
#include "h9_radiomsg.h"    // H9RadioMsg_Init: what comes over Apollo RP's radio
#include "h9_usehint.h"     // H9UseHint_Init: "Press E to use" beside the crosshair
#include "h9_arphud.h"      // H9 ARP HUD: H9ArpHud_Init, Apollo RP's HUD as panels
#include "h9_keymap.h"      // H9 key layouts: H9Keys_Init, H9Keys_VidInit
#include "h9_rallycar.h"     // H9 rally mode: H9RallyCam_Init, H9RallyCam_VidInit
#include "h9_racehud.h"     // H9 race HUD: H9RaceHud_Init, the race mode's HUD
#include "h9_strategy_hud.h" // H9 Strategy: H9Strategy_Init, the radar and the world markers
#include "h9_stplates.h"
#include "h9_sidemark.h"
#include "h9_commander_view.h" // H9 Strategy: H9Commander_Init, the commander's top-down view
#include "h9_stfx.h"         // H9 Strategy: H9StFx_Init, the Orbital Lance and the map's pings
#include "h9_vehicle_view.h" // H9 Strategy: H9Veh_Init, H9Veh_VidInit, the vehicles' seats and their HUD
#include "h9_teamchat.h"    // H9 Strategy: H9TeamChat_Init, the team chat window
#include "h9_racefx.h"      // H9 race effects: H9RaceFx_Init, H9RaceFx_VidInit
#include "h9_carmenu.h"     // H9 rally car menu: H9CarMenu_Init, H9CarMenu_VidInit
#include "h9_weather.h"     // H9 weather: H9Weather_Init, H9Weather_VidInit
#include "vgui_int.h"
#include "vgui_TeamFortressViewport.h"

#include "demo.h"
#include "demo_api.h"
#include "vgui_ScorePanel.h"

hud_player_info_t g_PlayerInfoList[MAX_PLAYERS_HUD + 1];	// player info from the engine
extra_player_info_t g_PlayerExtraInfo[MAX_PLAYERS_HUD + 1]; // additional player info sent directly to the client dll

class CHLVoiceStatusHelper : public IVoiceStatusHelper
{
public:
	void GetPlayerTextColor(int entindex, int color[3]) override
	{
		color[0] = color[1] = color[2] = 255;

		if (entindex >= 0 && entindex < sizeof(g_PlayerExtraInfo) / sizeof(g_PlayerExtraInfo[0]))
		{
			int iTeam = g_PlayerExtraInfo[entindex].teamnumber;

			if (iTeam < 0)
			{
				iTeam = 0;
			}

			iTeam = iTeam % iNumberOfTeamColors;

			color[0] = iTeamColors[iTeam][0];
			color[1] = iTeamColors[iTeam][1];
			color[2] = iTeamColors[iTeam][2];
			H9Strategy_TeamColour(iTeam, color[0], color[1], color[2]); // Strategy: the server's, where it gave one
		}
	}

	void UpdateCursorState() override
	{
		gViewPort->UpdateCursorState();
	}

	int GetAckIconHeight() override
	{
		return ScreenHeight - gHUD.m_iFontHeight * 3 - 6;
	}

	bool CanShowSpeakerLabels() override
	{
		if (gViewPort && gViewPort->m_pScoreBoard)
			return !gViewPort->m_pScoreBoard->isVisible();
		else
			return false;
	}
};
static CHLVoiceStatusHelper g_VoiceStatusHelper;


extern client_sprite_t* GetSpriteList(client_sprite_t* pList, const char* psz, int iRes, int iCount);

extern cvar_t* sensitivity; // inputw32.cpp; MsgFunc_SetFOV reads its value as client.dll does
cvar_t* cl_lw = NULL;
cvar_t* r_decals = nullptr;

void ShutdownInput();

//DECLARE_MESSAGE(m_Logo, Logo)
int __MsgFunc_Logo(const char* pszName, int iSize, void* pbuf)
{
	return static_cast<int>(gHUD.MsgFunc_Logo(pszName, iSize, pbuf));
}

//DECLARE_MESSAGE(m_Logo, Logo)
int __MsgFunc_ResetHUD(const char* pszName, int iSize, void* pbuf)
{
	return static_cast<int>(gHUD.MsgFunc_ResetHUD(pszName, iSize, pbuf));
}

int __MsgFunc_InitHUD(const char* pszName, int iSize, void* pbuf)
{
	gHUD.MsgFunc_InitHUD(pszName, iSize, pbuf);
	return 1;
}

int __MsgFunc_SetFOV(const char* pszName, int iSize, void* pbuf)
{
	return static_cast<int>(gHUD.MsgFunc_SetFOV(pszName, iSize, pbuf));
}

int __MsgFunc_Concuss(const char* pszName, int iSize, void* pbuf)
{
	return static_cast<int>(gHUD.MsgFunc_Concuss(pszName, iSize, pbuf));
}

int __MsgFunc_TSFade(const char* pszName, int iSize, void* pbuf)
{
	return static_cast<int>(gHUD.MsgFunc_TSFade(pszName, iSize, pbuf));
}

int __MsgFunc_GameMode(const char* pszName, int iSize, void* pbuf)
{
	return static_cast<int>(gHUD.MsgFunc_GameMode(pszName, iSize, pbuf));
}

// TFFree Command Menu
void __CmdFunc_OpenCommandMenu()
{
	if (gViewPort)
	{
		gViewPort->ShowCommandMenu(gViewPort->m_StandardMenu);
	}
}

// TFC "special" command
void __CmdFunc_InputPlayerSpecial()
{
	if (gViewPort)
	{
		gViewPort->InputPlayerSpecial();
	}
}

void __CmdFunc_CloseCommandMenu()
{
	if (gViewPort)
	{
		gViewPort->InputSignalHideCommandMenu();
	}
}

void __CmdFunc_ForceCloseCommandMenu()
{
	if (gViewPort)
	{
		gViewPort->HideCommandMenu();
	}
}

// TFFree Command Menu Message Handlers
int __MsgFunc_ValClass(const char* pszName, int iSize, void* pbuf)
{
	if (gViewPort)
		return static_cast<int>(gViewPort->MsgFunc_ValClass(pszName, iSize, pbuf));
	return 0;
}

int __MsgFunc_TeamNames(const char* pszName, int iSize, void* pbuf)
{
	if (gViewPort)
		return static_cast<int>(gViewPort->MsgFunc_TeamNames(pszName, iSize, pbuf));
	return 0;
}

int __MsgFunc_Feign(const char* pszName, int iSize, void* pbuf)
{
	if (gViewPort)
		return static_cast<int>(gViewPort->MsgFunc_Feign(pszName, iSize, pbuf));
	return 0;
}

int __MsgFunc_Detpack(const char* pszName, int iSize, void* pbuf)
{
	if (gViewPort)
		return static_cast<int>(gViewPort->MsgFunc_Detpack(pszName, iSize, pbuf));
	return 0;
}

int __MsgFunc_VGUIMenu(const char* pszName, int iSize, void* pbuf)
{
	if (gViewPort)
		return static_cast<int>(gViewPort->MsgFunc_VGUIMenu(pszName, iSize, pbuf));
	return 0;
}

int __MsgFunc_MOTD(const char* pszName, int iSize, void* pbuf)
{
	if (gViewPort)
		return static_cast<int>(gViewPort->MsgFunc_MOTD(pszName, iSize, pbuf));
	return 0;
}

int __MsgFunc_BuildSt(const char* pszName, int iSize, void* pbuf)
{
	if (gViewPort)
		return static_cast<int>(gViewPort->MsgFunc_BuildSt(pszName, iSize, pbuf));
	return 0;
}

int __MsgFunc_RandomPC(const char* pszName, int iSize, void* pbuf)
{
	if (gViewPort)
		return static_cast<int>(gViewPort->MsgFunc_RandomPC(pszName, iSize, pbuf));
	return 0;
}

int __MsgFunc_ServerName(const char* pszName, int iSize, void* pbuf)
{
	if (gViewPort)
		return static_cast<int>(gViewPort->MsgFunc_ServerName(pszName, iSize, pbuf));
	return 0;
}

int __MsgFunc_ScoreInfo(const char* pszName, int iSize, void* pbuf)
{
	if (gViewPort)
		return static_cast<int>(gViewPort->MsgFunc_ScoreInfo(pszName, iSize, pbuf));
	return 0;
}

int __MsgFunc_H9Link(const char* pszName, int iSize, void* pbuf); // vgui_ScorePanel.cpp, H9 LINK ICONS
int __MsgFunc_H9Level(const char* pszName, int iSize, void* pbuf); // vgui_ScorePanel.cpp, H9 LEVELS
int __MsgFunc_MSName(const char* pszName, int iSize, void* pbuf); // vgui_ScorePanel.cpp, CHARACTERS' NAMES
int __MsgFunc_H9Board(const char* pszName, int iSize, void* pbuf); // vgui_ScorePanel.cpp, H9 BOARD
int __MsgFunc_H9Fac(const char* pszName, int iSize, void* pbuf); // vgui_ScorePanel.cpp, H9 FACTIONS

int __MsgFunc_H9Assists(const char* pszName, int iSize, void* pbuf)
{
	if (gViewPort)
		return static_cast<int>(gViewPort->MsgFunc_H9Assists(pszName, iSize, pbuf));
	return 0;
}

int __MsgFunc_H9Kills(const char* pszName, int iSize, void* pbuf)
{
	if (gViewPort)
		return static_cast<int>(gViewPort->MsgFunc_H9Kills(pszName, iSize, pbuf));
	return 0;
}

int __MsgFunc_H9Class(const char* pszName, int iSize, void* pbuf)
{
	if (gViewPort)
		return static_cast<int>(gViewPort->MsgFunc_H9Class(pszName, iSize, pbuf));
	return 0;
}

int __MsgFunc_H9Lives(const char* pszName, int iSize, void* pbuf)
{
	if (gViewPort)
		return static_cast<int>(gViewPort->MsgFunc_H9Lives(pszName, iSize, pbuf));
	return 0;
}

int __MsgFunc_H9Pool(const char* pszName, int iSize, void* pbuf)
{
	if (gViewPort)
		return static_cast<int>(gViewPort->MsgFunc_H9Pool(pszName, iSize, pbuf));
	return 0;
}

int __MsgFunc_TeamScore(const char* pszName, int iSize, void* pbuf)
{
	if (gViewPort)
		return static_cast<int>(gViewPort->MsgFunc_TeamScore(pszName, iSize, pbuf));
	return 0;
}

int __MsgFunc_TeamInfo(const char* pszName, int iSize, void* pbuf)
{
	if (gViewPort)
		return static_cast<int>(gViewPort->MsgFunc_TeamInfo(pszName, iSize, pbuf));
	return 0;
}

int __MsgFunc_Spectator(const char* pszName, int iSize, void* pbuf)
{
	// TS (cont.65): the "Spectator" message drives the TS free-look spectate HUD
	// (countdown + "Press fire to play"), not the TFC spectator panel.
	return gHUD.m_Spectate.MsgFunc_Spectator(pszName, iSize, pbuf);
}

int __MsgFunc_AllowSpec(const char* pszName, int iSize, void* pbuf)
{
	if (gViewPort)
		return static_cast<int>(gViewPort->MsgFunc_AllowSpec(pszName, iSize, pbuf));
	return 0;
}

// This is called every time the DLL is loaded
void CHud::Init()
{
	HOOK_MESSAGE(Logo);
	HOOK_MESSAGE(ResetHUD);
	HOOK_MESSAGE(GameMode);
	HOOK_MESSAGE(InitHUD);
	// (ViewMode / SpecFade / ResetFade hooks removed — not in the original client's
	// pfnHookUserMsg set (HL spectator leftovers); the viewport MsgFunc_*Fade methods
	// stay for the spectator code's internal calls.)
	HOOK_MESSAGE(SetFOV);
	HOOK_MESSAGE(Concuss);
	HOOK_MESSAGE(TSFade); // the TS screen fade (slow-time-stretched ScreenFade)
	// (Weapons hook removed — not in the original client's pfnHookUserMsg set; U0 parity.)

	// TFFree CommandMenu
	HOOK_COMMAND("+commandmenu", OpenCommandMenu);
	HOOK_COMMAND("-commandmenu", CloseCommandMenu);
	HOOK_COMMAND("ForceCloseCommandMenu", ForceCloseCommandMenu);
	HOOK_COMMAND("special", InputPlayerSpecial);

	HOOK_MESSAGE(ValClass);
	HOOK_MESSAGE(TeamNames);
	HOOK_MESSAGE(Feign);
	HOOK_MESSAGE(Detpack);
	HOOK_MESSAGE(MOTD);
	HOOK_MESSAGE(BuildSt);
	HOOK_MESSAGE(RandomPC);
	HOOK_MESSAGE(ServerName);
	HOOK_MESSAGE(ScoreInfo);
	HOOK_MESSAGE(H9Assists);
	HOOK_MESSAGE(H9Kills); // H9 KILLS: the real kills while the frags are points, for the scoreboard's K column
	HOOK_MESSAGE(H9Lives); // H9: lives left and the class's lives, for the scoreboard's LIVES column
	HOOK_MESSAGE(H9Class); // H9 CLASS ICONS: a player's class icon, for the scoreboard's class column
	HOOK_MESSAGE(H9Pool); // H9: a side's pool of lives (a mode that keeps one), for the scoreboard's LIVES column
	HOOK_MESSAGE(H9Board); // H9: the scoreboard's name for a list without teams ("Roleplay")
	HOOK_MESSAGE(H9Fac); // H9: who is in which player-made faction, for the scoreboard's blocks and the team colours
	HOOK_MESSAGE(H9Link); // H9: who is a proven havoc9.org account, for the scoreboard's link icons
	HOOK_MESSAGE(MSName); // the character each player plays, on adventure and roleplay maps
	CVAR_CREATE("cl_h9_charnames", "1", FCVAR_ARCHIVE); // the scoreboard: 1 the character's name, 2 the player's behind it, 0 the player's only
	HOOK_MESSAGE(H9Level); // H9: each proven account's havoc9.org level, its badge by its name on the scoreboard
	HOOK_MESSAGE(TeamScore);
	HOOK_MESSAGE(TeamInfo);

	HOOK_MESSAGE(Spectator);
	HOOK_MESSAGE(AllowSpec);

	// VGUI Menus
	HOOK_MESSAGE(VGUIMenu);

	CVAR_CREATE("hud_classautokill", "1", FCVAR_ARCHIVE); // controls whether or not to suicide immediately on TF class switch; client-side only, so not in the userinfo
	CVAR_CREATE("hud_takesshots", "0", FCVAR_ARCHIVE);
	CVAR_CREATE("cl_h9_scoreboard_scroll", "1", FCVAR_ARCHIVE); // H9: a scoreboard column too long for the board scrolls (vgui_ScorePanel.cpp, H9 SCROLL)
	{
		extern void H9Snd_Init();
		H9Snd_Init(); // H9: cl_h9_watersounds, cl_h9_nearmiss, cl_h9_muzzlecrack (h9_watersounds.cpp)
	}
	{
		extern void H9Body_Init();
		H9Body_Init(); // H9: cl_h9_body, cl_h9_body_back, your own legs and lower body in first person (h9_body.cpp)
	}
	{
		extern void H9Gore_Init();
		H9Gore_Init(); // H9: cl_h9_gore, limbs, wounds and blood (h9_gore.cpp)
		extern void H9Corpse_Init(); // StudioModelRenderer.cpp
		H9Corpse_Init(); // H9: a body keeps the look its player had (H9Corpse)
		extern void H9Ragdoll_Init();
		H9Ragdoll_Init(); // H9: cl_h9_ragdoll, dead bodies that fall (h9_ragdoll.cpp)
		extern void H9ViewLog_Init();
		H9ViewLog_Init(); // H9: cl_h9_viewlog, the view model against the camera (h9_viewlog.cpp)
		extern void H9NpcGait_Init();
		H9NpcGait_Init(); // H9: cl_h9_npc_gait, a creature in a TS player model walks holding its weapon (h9_npcgait.cpp)
	}
	{
		extern void H9Gestures_Init();
		H9Gestures_Init(); // H9: cl_h9_gestures, the MG42's arm gestures on players' models (h9_gestures.cpp)
		extern void H9QuickThrow_Init();
		H9QuickThrow_Init(); // H9: cl_h9_quickthrow_view, the key J's grenade throw in the view (h9_quickthrow.cpp)
	}
	H9Travel_Init(); // H9: cl_h9_shiptravel, this game follows the ship it is aboard (h9_travel.cpp)
	H9CtxAnim_Init(); // H9: cl_h9_wrist, the wrist that comes up with an Apollo RP window (h9_ctxanim.cpp)
	H9Shielding_Init(); // H9: cl_h9_shield, the shells of combat shielding and the wearer's bar (h9_shielding.cpp)
	TSSmart_Init(); // H9: the smart guns' curved tracers, the message TSSmart (ts_bullets.cpp)
	{
		extern void H9OwnWeapons_Init();
		H9OwnWeapons_Init(); // H9: cl_h9_ownweapons, your own weapon models over the server's custom hands copies (h9_ownweapons.cpp)
	}
	CVAR_CREATE("cl_h9_linkicons", "1", FCVAR_ARCHIVE); // H9: the scoreboard's link icons (vgui_ScorePanel.cpp)					   // controls whether or not to automatically take screenshots at the end of a round


	m_iLogo = 0;
	m_iFOV = 0;

	CVAR_CREATE("zoom_sensitivity_ratio", "1.2", 0); // flags 0, as client.dll (0x10020364)
	// TS fog cvars — the original registers all six HERE, right after zoom_sensitivity_ratio
	// (client.dll CHud::Init, sites 0x20372–0x203d4); only gl_fog is ARCHIVE, and every read is
	// by-name (pfnGetCvarFloat), so the returned pointers are unused. Semantics: gl_fog 0
	// (default) = fog OFF even on fog maps; 1 = honor the map's ts_fog; 2 = (single-player only)
	// force user fog from gl_fog_red/green/blue/start/end. The consumer is the fog pass
	// TS_ApplyFog (FUN_10056c20, the V_CalcRefdef tail) over the ts_fog parsed from the map's
	// entity lump (cl_dll/ts_emitter.cpp).
	CVAR_CREATE("gl_fog", "0", FCVAR_ARCHIVE);
	// H9 (client.dll item 340): the player's own view distance, in units (0: the server's alone, 1.73 x sv_zmax; else no nearer than
	// 4096, never farther than the server's): the world and the models past it are not drawn and the fog ends there, on a map listed in
	// ts/viewdistance_maps.ini only; elsewhere it is kept and does nothing (h9_viewdist_calc.h, ts_emitter.cpp H9Vd_Listed)
	CVAR_CREATE("cl_h9_viewdist", "0", FCVAR_ARCHIVE);
	gEngfuncs.pfnRegisterVariable("gl_fog_start", "0", 0);
	gEngfuncs.pfnRegisterVariable("gl_fog_end", "2048", 0);
	gEngfuncs.pfnRegisterVariable("gl_fog_red", ".5", 0);
	gEngfuncs.pfnRegisterVariable("gl_fog_green", ".5", 0);
	gEngfuncs.pfnRegisterVariable("gl_fog_blue", ".5", 0);
	default_fov = CVAR_CREATE("default_fov", "80", 0); // TS default FOV is 80 (user-confirmed vs the original); flags 0 as client.dll (0x100203fe)
	m_pCvarStealMouse = CVAR_CREATE("hud_capturemouse", "1", FCVAR_ARCHIVE);
	// TS parity: no `hud_draw` in the original client — its HUD-off switch is the `nohud` cvar
	// (registered in TSHud_RegisterCvars); the draw gates test nohud == 0.
	TSHud_RegisterCvars();
	m_pCvarNoHud = gEngfuncs.pfnGetCvarPointer("nohud");
	cl_lw = gEngfuncs.pfnGetCvarPointer("cl_lw");
	r_decals = gEngfuncs.pfnGetCvarPointer("r_decals");

	m_pSpriteList = NULL;

	// Clear any old HUD list
	if (m_pHudList)
	{
		HUDLIST* pList;
		while (m_pHudList)
		{
			pList = m_pHudList;
			m_pHudList = m_pHudList->pNext;
			free(pList);
		}
		m_pHudList = NULL;
	}

	H9HealFx_Init(); // H9: the message H9Heal (h9_healfx.cpp)
	H9Blade_HudInit(); // H9: the katana's direction, cl_h9_blade_dir, _marker, _enemymarker (h9_blade_hud.cpp) After the list was cleared, or its marker is never drawn

	// In case we get messages before the first update -- time will be valid
	m_flTime = 1.0;

	m_Ammo.Init();
	m_Health.Init();
	m_SayText.Init();
	m_Spectator.Init();
	m_Geiger.Init();
	m_Train.Init();
	m_Battery.Init();
	m_Flash.Init();
	m_Message.Init();
	m_StatusBar.Init();
	m_DeathNotice.Init();
	m_AmmoSecondary.Init();
	m_TextMessage.Init();
	m_StatusIcons.Init();
	m_RoundTime.Init();
	m_TSStatus.Init();
	m_TSAmmo.Init();
	m_TSWeaponBar.Init();
	m_Spectate.Init();
	m_TSBuyMenu.Init();
	m_TSMessage.Init();
	m_TSPowerUp.Init();
	m_TSReticle.Init();
	m_TSDebris.Init();
	m_TSObjectives.Init(); // TSFlag / Objective / ShowObj / TSHVoice (the original's one CHudTS element)
	TS_Attachments_Init(); // hook the ActItems message (per-player laser/flashlight attach state)
	TS_MotionBlur_Init();  // hook the TSMBlur message (slow-motion ghost trails)
	TSParticles_Init();    // hook the TSPSys message (particle-system triggers; subtype 3 = wind)
	GetClientVoiceMgr()->Init(&g_VoiceStatusHelper, (vgui::Panel**)&gViewPort);

	m_Menu.Init();
	H9MatchUi_Init(); // H9: cl_h9_match_ui, the match modes' UI v2 look (h9_matchui.cpp)
	H9CmdUi_Init(); // H9 Strategy UI v2: cl_h9_st_ui, cl_h9_st_uiscale (h9_cmdui_engine.cpp)
	H9Vgui_Init(); // H9: server panels, the H9Vgui message and cl_h9_vgui (h9_vgui.cpp, H9 VGUI)
	H9Tts_Init();  // H9: spoken chat, the H9Tts message, cl_h9_tts and cl_h9_tts_volume (h9_tts.cpp)
	H9FreeMouse_Init(); // H9: h9_mouse, and N in Roleplay and Adventure (h9_freemouse.cpp)
	H9Known_Init(); // H9: the H9Known message, who is a stranger to him in Apollo RP (h9_known.cpp)
	H9ArpRadar_Init(); // H9: the radar of Roleplay and Adventure at the top left, H9Radar, h9_arp_radar* (h9_arpradar.cpp)
	H9RadioMsg_Init(); // H9: the H9Radio message, the plates of Apollo RP's radio at the left (h9_radiomsg.cpp)
	H9UseHint_Init(); // H9: "Press E to use" beside the crosshair, the H9Use message and cl_h9_usehint (h9_usehint.cpp)
	H9ArpHud_Init(); // H9: Apollo RP's HUD as panels, the H9ArpHud message and cl_h9_arphud* (h9_arphud.cpp)
	H9ChatBubble_Init(); // H9: chat over the head of the player aimed at, the H9Say message and cl_h9_chatbubble_* (h9_chatbubble.cpp)
	H9BuyWindow_Init(); // H9: the loadout rework's buy window, the H9Buy message, cl_h9_buyauto and cl_h9_buywindow (h9_buywindow.cpp)
	H9Keys_Init(); // H9: per-gamemode key layouts, cl_h9_keys_* (h9_keymap.cpp)
	H9RallyCam_Init(); // H9: rally mode's cameras, cl_h9_rallycam* and the command h9_rallycam (h9_rallycar.cpp)
	H9RaceFx_Init(); // H9: the race's visual effects, cl_h9_racefx* and cl_h9_raceweather (h9_racefx.cpp)
	H9Weather_Init(); // H9: the weather under the open sky, H9Weather, cl_h9_weather*, cl_h9_breath and the userinfo key _h9wx (h9_weather.cpp)
	H9RaceHud_Init(); // H9: the race mode's HUD, the H9R* messages, cl_h9_racehud and the userinfo key _h9race (h9_racehud.cpp)
	H9StPlates_Init(); // H9: Strategy's name plates and the commander's star, cl_h9_st_plates (h9_stplates.cpp); before the radar, which is drawn over them
	H9SideMark_Init(); // H9: the side mark on Strategy's soldiers, cl_h9_st_sidemark (h9_sidemark.cpp)
	H9Strategy_Init(); // H9: Strategy's radar and world markers, H9StRadar, cl_h9_st_radar*, cl_h9_st_markers and the userinfo key _h9st (h9_strategy_hud.cpp)
	H9Commander_Init(); // H9: Strategy's commander's top-down view, H9StCmd, cl_h9_st_cam_* (h9_commander_view.cpp); after the radar, so that it is drawn over its markers
	H9StFx_Init(); // H9: Strategy's Orbital Lance and the map's pings, H9StLance and H9StPing (h9_stfx.cpp); after the view, its banner over it
	H9Veh_Init(); // H9: Strategy's vehicles, H9Veh and H9VehHud, the seat's view, cl_h9_veh_chase, _hud, _fx (h9_vehicle_view.cpp)
	H9TeamChat_Init(); // H9: Strategy's team chat window, cl_h9_teamchat and cl_h9_teamchat_global (h9_teamchat.cpp)
	H9CarMenu_Init(); // H9: rally mode's car menu and shop, the H9RMoney, H9RParts and H9RCar messages (h9_carmenu.cpp)
	H9ArpInv_Init(); // H9: Apollo RP's inventory and exchange windows, H9Inv and H9Trade, cl_h9_arpinv, cl_h9_inventory (h9_arpinv.cpp)
	H9ArpShop_Init(); // H9: Apollo RP's shop window, H9Shop and _h9shop (h9_arpshop.cpp)
	H9ArpCtx_Init(); // H9: the menu of the use key on a player, H9Ctx, cl_h9_ctxmenu (h9_arpctx.cpp); after the inventory window, so that it is drawn over it
	H9StTab_Init(); // H9 Strategy: the Strategy menu on the menu key, H9StTab, cl_h9_sttab (h9_sttab.cpp); after the context menu, drawn over the commander's view
	H9StNote_Init(); // H9 Strategy: the notices as toasts under the radar, H9StNote, cl_h9_st_notices*, _h9stn, st_notices (h9_stnote.cpp); after the window
	H9Vgui_InitV2(); // H9: the server's menus, notices and panels in the UI v2 look (h9_vgui.cpp, h9_panel_v2.h); under the team select window
	H9Mix_Init(); // H9 Strategy: how loud each sound is against the others, cl_h9_st_mix (h9_stmix.cpp)
	H9Far_Init(); // H9 Strategy: gunfire and explosions from far away, cl_h9_st_farfire (h9_farfire.cpp)
	H9Callouts_Init(); // H9 Strategy: the side's voice on the radio, cl_h9_st_callouts (h9_callouts.cpp)
	H9Imp_Init(); // H9 Strategy: the sounds of rounds that strike and pass, cl_h9_st_impacts (h9_stimpact.cpp)
	H9Aim_Init(); // H9 Strategy: aiming with its guns, cl_h9_st_aim_toggle, cl_h9_st_aim_sens (h9_aimview.cpp)
	H9Hitmark_Init(); // H9 Strategy: the hit marker at the crosshair, cl_h9_st_hitmark, cl_h9_st_hitmark_volume (h9_hitmark.cpp)
	H9Respawn_Init(); // H9: a dead player's respawn screen and the watcher's strip on a Strategy map (h9_respawn.cpp)
	H9FullMap_Init(); // H9 Strategy: the full-screen map, N, h9_st_map (h9_fullmap.cpp)
	H9VehDes_Init(); // H9 Strategy: the vehicle designer's window (h9_vehdes.cpp); over the Strategy window
	H9TeamSel_Init(); // H9: the team select window for the side menu on a Strategy map (h9_teamsel.cpp); over the Strategy window
	H9TeamPaint_Init(); // H9 Strategy: vehicles and buildings in their team's colour (h9_teampaint.cpp)
	H9Faction_Init(); // H9: the faction window, H9FacWin, cl_h9_factionwin and cl_h9_faction (h9_faction.cpp)
	MSCharSel_Init(); // H9 adventure: Master Sword's character screen, MSChar and the userinfo key _mschar (ms/ms_charsel.cpp)
	MSAbilityHud_Init(); // H9 adventure: the ability meters, MSAbil, the userinfo key _msabil and cl_ms_abilitybinds (ms/abilityhud.cpp)
	MSImplantHud_Init(); // H9 adventure: the implant meters and the neural load bar, MSImp and the userinfo key _msimp (ms/implanthud.cpp)
	MSScanCard_Init(); // H9 adventure: the Scanner Eye's brackets and card, MSScan (ms/scancard.cpp)
	MSSmartLock_Init(); // H9 adventure: the Smart Link's lock brackets, MSSmart (ms/smartlock.cpp)
	H9Rage_Init(); // H9: Spice's red rage haze and the withdrawal's flicker, H9Rage, cl_h9_rage and the userinfo key _h9rage (h9_rage.cpp)
	H9ImplantFx_Init(); // H9 adventure: the Sandevistan's tint, pitch, screen trail and afterimages, MSImp FX, MSImpGhost, cl_h9_implantfx (h9_implantfx.cpp)
	H9Medpack_Init(); // H9 Strategy: the medpack's back screen, H9StMed (h9_medpack_fx.cpp)
	MSBossBar_Init(); // H9 adventure: a strike boss's health bar, MSBoss and the userinfo key _msboss (ms/bossbar.cpp)
	MSShieldBar_Init(); // H9 adventure: the player's shield bar by the health, MSShield and the userinfo key _msshield (ms/shieldbar.cpp)
	MSEventLog_Init(); // H9 adventure: the event log at the bottom left, MSLog and the userinfo key _mslog (ms/eventlog.cpp)
	MSObjPanel_Init(); // H9 adventure: the objective panel and popups, MSObj and the userinfo key _msobj; the key list, h9_keys (ms/objpanel.cpp)
	{
		extern void H9Board_Init();
		H9Board_Init(); // H9 UI v2: the scoreboard on a Strategy map (vgui_ScorePanel.cpp, h9_board_v2.h); over every other element
	}
	{
		extern void H9UInfo_Init();
		H9UInfo_Init(); // H9: the one-flag userinfo keys (_h9corpse, _msabil, ...), one by one or packed in _h9f, cl_h9_uinfo_pack (h9_uinfo.cpp); after every module that makes one
	}

	MsgFunc_ResetHUD(0, 0, NULL);

#ifdef STEAM_RICH_PRESENCE
	gEngfuncs.pfnClientCmd("richpresence_gamemode\n"); // reset
	gEngfuncs.pfnClientCmd("richpresence_update\n");
#endif
}

// CHud destructor
// cleans up memory allocated for m_rg* arrays
CHud::~CHud()
{
	delete[] m_rghSprites;
	delete[] m_rgrcRects;
	delete[] m_rgszSpriteNames;

	if (m_pHudList)
	{
		HUDLIST* pList;
		while (m_pHudList)
		{
			pList = m_pHudList;
			m_pHudList = m_pHudList->pNext;
			free(pList);
		}
		m_pHudList = NULL;
	}
}

// GetSpriteIndex()
// searches through the sprite list loaded from hud.txt for a name matching SpriteName
// returns an index into the gHUD.m_rghSprites[] array
// returns 0 if sprite not found
int CHud::GetSpriteIndex(const char* SpriteName)
{
	// look through the loaded sprite name list for SpriteName
	for (int i = 0; i < m_iSpriteCount; i++)
	{
		if (strncmp(SpriteName, m_rgszSpriteNames + (i * MAX_SPRITE_NAME_LENGTH), MAX_SPRITE_NAME_LENGTH) == 0)
			return i;
	}

	return -1; // invalid sprite
}

void CHud::VidInit()
{
	extern void H9BodyLook_Clear(); // StudioModelRenderer.cpp
	H9BodyLook_Clear();
	extern void H9Gore_VidInit(); // h9_gore.cpp
	H9Gore_VidInit();
	H9TeamPaint_VidInit(); // H9 Strategy: the painted textures go with the map
	H9CmdUi_Reset(); // H9 Strategy UI v2: the glyph atlases are baked again for the new level (their textures went with the last)
	extern void H9Ragdoll_VidInit(); // h9_ragdoll.cpp
	H9Ragdoll_VidInit();
	m_scrinfo.iSize = sizeof(m_scrinfo);
	GetScreenInfo(&m_scrinfo);

	// ----------
	// Load Sprites
	// ---------
	//	m_hsprFont = LoadSprite("sprites/%d_font.spr");

	m_hsprLogo = 0;
	m_hsprCursor = 0;

	// 320 or 640 on every call, as client.dll (@0x100206e1); TS's hud.txt has nothing else. HL25's
	// 1280/2560 matched no entry after the first call, so no sprite was reloaded at a map change and
	// the engine gave their handles to other sprites (the death notice's skull became crouched.spr).
	if (ScreenWidth < 640)
		m_iRes = 320;
	else
		m_iRes = 640;

	// Only load this once
	if (!m_pSpriteList)
	{
		// we need to load the hud.txt, and all sprites within
		m_pSpriteList = SPR_GetList("sprites/hud.txt", &m_iSpriteCountAllRes);

		if (m_pSpriteList)
		{
			// count the number of sprites of the appropriate res
			m_iSpriteCount = 0;
			client_sprite_t* p = m_pSpriteList;
			int j;
			for (j = 0; j < m_iSpriteCountAllRes; j++)
			{
				if (p->iRes == m_iRes)
					m_iSpriteCount++;
				p++;
			}

			// allocated memory for sprite handle arrays
			m_rghSprites = new HSPRITE[m_iSpriteCount];
			m_rgrcRects = new Rect[m_iSpriteCount];
			m_rgszSpriteNames = new char[m_iSpriteCount * MAX_SPRITE_NAME_LENGTH];

			p = m_pSpriteList;
			int index = 0;
			for (j = 0; j < m_iSpriteCountAllRes; j++)
			{
				if (p->iRes == m_iRes)
				{
					char sz[256];
					sprintf(sz, "sprites/%s.spr", p->szSprite);
					m_rghSprites[index] = SPR_Load(sz);
					m_rgrcRects[index] = p->rc;
					strncpy(&m_rgszSpriteNames[index * MAX_SPRITE_NAME_LENGTH], p->szName, MAX_SPRITE_NAME_LENGTH);

					index++;
				}

				p++;
			}
		}
	}
	else
	{
		// we have already have loaded the sprite reference from hud.txt, but
		// we need to make sure all the sprites have been loaded (we've gone through a transition, or loaded a save game)
		client_sprite_t* p = m_pSpriteList;
		int index = 0;
		for (int j = 0; j < m_iSpriteCountAllRes; j++)
		{
			if (p->iRes == m_iRes)
			{
				char sz[256];
				sprintf(sz, "sprites/%s.spr", p->szSprite);
				m_rghSprites[index] = SPR_Load(sz);
				index++;
			}

			p++;
		}
	}

	// assumption: number_1, number_2, etc, are all listed and loaded sequentially
	m_HUD_number_0 = GetSpriteIndex("number_0");

	m_iFontHeight = m_rgrcRects[m_HUD_number_0].bottom - m_rgrcRects[m_HUD_number_0].top;

	m_Ammo.VidInit();
	m_Health.VidInit();
	m_Spectator.VidInit();
	m_Geiger.VidInit();
	m_Train.VidInit();
	m_Battery.VidInit();
	m_Flash.VidInit();
	m_Message.VidInit();
	m_StatusBar.VidInit();
	m_DeathNotice.VidInit();
	m_SayText.VidInit();
	m_Menu.VidInit();
	m_AmmoSecondary.VidInit();
	m_TextMessage.VidInit();
	m_StatusIcons.VidInit();
	m_RoundTime.VidInit();
	m_TSStatus.VidInit();
	m_TSAmmo.VidInit();
	m_TSWeaponBar.VidInit();
	m_Spectate.VidInit();
	m_TSBuyMenu.VidInit();
	m_TSMessage.VidInit();
	m_TSPowerUp.VidInit();
	m_TSReticle.VidInit();
	m_TSDebris.VidInit();
	m_TSObjectives.VidInit();
	H9ArpInv_VidInit(); // H9: the inventory window forgets the last map and reads the item pictures; the H9 elements are not members, and this does not walk the list (h9_arpinv.cpp)
	H9ArpShop_VidInit(); // H9: the shop window goes with the last map; the same bridge (h9_arpshop.cpp)
	H9UseHint_VidInit(); // H9: the words beside the crosshair, the strangers, the roleplay radar and radio forget the last map; the same bridge (h9_usehint.cpp)
	{
		extern void H9BuyWindow_VidInit(), H9RaceHud_VidInit(), H9StPlates_VidInit(), H9TeamChat_VidInit(), H9Tts_VidInit();
		H9BuyWindow_VidInit(); // H9: these five forget the last map as well; the same bridge (h9_buywindow.cpp, h9_racehud.cpp, h9_stplates.cpp, h9_teamchat.cpp, h9_tts.cpp)
		H9RaceHud_VidInit();
		H9StPlates_VidInit();
		H9TeamChat_VidInit();
		H9Tts_VidInit();
	}
	H9Travel_VidInit(); // H9: another map, no ship is followed any more (h9_travel.cpp)
	H9HealFx_VidInit(); // H9: the light about a player being healed (h9_healfx.cpp)
	H9Blade_HudVidInit(); // H9: the same bridge (h9_blade_hud.cpp)
	H9CtxAnim_VidInit(); // H9: the contextual animations forget the last map's players; the same bridge (h9_ctxanim.cpp)
	H9Shielding_VidInit(); // H9: nobody has combat shielding on until the server says so; the same bridge (h9_shielding.cpp)
	H9ArpCtx_VidInit(); // H9: the context menu forgets the last map; the same bridge (h9_arpctx.cpp)
	extern void H9Strategy_VidInit(); // h9_strategy_hud.cpp
	H9Strategy_VidInit(); // H9 Strategy: the radar: sprite handles do not live past a map or a new window (h9_strategy_hud.cpp)
	extern void H9StFx_VidInit(); // h9_stfx.cpp
	H9StFx_VidInit(); // H9 Strategy: the lances and lights: sprite handles do not live past a map or a new window (h9_stfx.cpp)
	extern void H9VehDes_VidInit(); // h9_vehdes.cpp
	H9VehDes_VidInit(); // H9 Strategy: the vehicle designer: sprite handles do not live past a map or a new window (h9_vehdes.cpp)
	extern void H9Respawn_VidInit(); // h9_respawn.cpp
	H9Respawn_VidInit(); // H9 Strategy: the respawn screen: sprite handles do not live past a map or a new window (h9_respawn.cpp)
	H9StTab_VidInit(); // H9 Strategy: the Strategy menu goes with the last map; the same bridge (h9_sttab.cpp)
	{
		extern void H9Vd_NewMap();
		H9Vd_NewMap(); // H9: viewdistance_maps.ini is read again for the new map (ts_emitter.cpp, client.dll item 340)
	}
	H9Faction_VidInit(); // H9: the faction window goes with the last map; the same bridge (h9_faction.cpp)
	MSCharSel_VidInit(); // H9 adventure: the character screen goes with the last map; the same bridge (ms/ms_charsel.cpp)
	MSAbilityHud_VidInit(); // H9 adventure: the ability meters go with the last map; the same bridge (ms/abilityhud.cpp)
	MSImplantHud_VidInit(); // H9 adventure: the implant meters go with the last map; the same bridge (ms/implanthud.cpp)
	MSScanCard_VidInit(); // H9 adventure: the scan marks go with the last map (ms/scancard.cpp)
	MSSmartLock_VidInit(); // H9 adventure: the locks go with it (ms/smartlock.cpp)
	H9Rage_VidInit(); // H9: no rage haze carries over to the next map (h9_rage.cpp)
	H9ImplantFx_VidInit(); // H9 adventure: no Sandevistan run or afterimage trail carries over to the next map (h9_implantfx.cpp)
	H9Medpack_VidInit(); // H9 Strategy: no heal beam, flash or number carries over to the next map (h9_medpack_fx.cpp)
	MSBossBar_VidInit(); // H9 adventure: the boss bar goes with the last map; the same bridge (ms/bossbar.cpp)
	MSShieldBar_VidInit(); // H9 adventure: the shield bar goes with the last map; the same bridge (ms/shieldbar.cpp)
	MSEventLog_VidInit(); // H9 adventure: the event log empties with the last map; the same bridge (ms/eventlog.cpp)
	MSObjPanel_VidInit(); // H9 adventure: the objectives go with the last map; the same bridge (ms/objpanel.cpp)
	TSParticles_Reset();     // drop stale per-map sprite handles (impact particle pool)
	TSBullets_Reset();       // no round carries across a map (client.dll clears them on the FX root's first frame, 0x10056de3)
	TS_Attachments_VidInit(); // drop stale per-map laser/flashlight sprite handles
	H9Keys_VidInit();         // H9: the per-gamemode key layouts read again (h9_keymap.cpp)
	H9RallyCam_VidInit();     // H9: rally mode: the car's model looked up again, no car remembered across a map
	H9RaceFx_VidInit();       // H9: no mark, puff or flake carries across a map; sprite handles reloaded
	H9Veh_VidInit();          // H9 Strategy: out of any vehicle's seat; the smoke sprites looked up again
	H9Weather_VidInit();      // H9: the last map's weather is forgotten; the server sends this one's
	H9CarMenu_VidInit();      // H9: the car, money and parts of the last map are forgotten; the showroom's model is asked for again
	GetClientVoiceMgr()->VidInit();
}

bool CHud::MsgFunc_Logo(const char* pszName, int iSize, void* pbuf)
{
	BEGIN_READ(pbuf, iSize);

	// update Train data
	m_iLogo = READ_BYTE();

	return true;
}

float g_lastFOV = 0.0;

/*
============
COM_FileBase
============
*/
// Extracts the base name of a file (no path, no extension, assumes '/' as path separator)
void COM_FileBase(const char* in, char* out)
{
	int len, start, end;

	len = strlen(in);

	// scan backward for '.'
	end = len - 1;
	while (0 != end && in[end] != '.' && in[end] != '/' && in[end] != '\\')
		end--;

	if (in[end] != '.') // no '.', copy to end
		end = len - 1;
	else
		end--; // Found ',', copy to left of '.'


	// Scan backward for '/'
	start = len - 1;
	while (start >= 0 && in[start] != '/' && in[start] != '\\')
		start--;

	if (in[start] != '/' && in[start] != '\\')
		start = 0;
	else
		start++;

	// Length of new sting
	len = end - start + 1;

	// Copy partial string
	strncpy(out, &in[start], len);
	// Terminate it
	out[len] = 0;
}

/*
=================
HUD_IsGame

=================
*/
bool HUD_IsGame(const char* game)
{
	const char* gamedir;
	char gd[1024];

	gamedir = gEngfuncs.pfnGetGameDirectory();
	if (gamedir && '\0' != gamedir[0])
	{
		COM_FileBase(gamedir, gd);
		if (!stricmp(gd, game))
			return true;
	}
	return false;
}

/*
=====================
HUD_GetFOV

Returns last FOV
=====================
*/
float HUD_GetFOV()
{
	if (0 != gEngfuncs.pDemoAPI->IsRecording())
	{
		// Write it
		int i = 0;
		unsigned char buf[100];

		// Active
		*(float*)&buf[i] = g_lastFOV;
		i += sizeof(float);

		Demo_WriteBuffer(TYPE_ZOOM, i, buf);
	}

	if (0 != gEngfuncs.pDemoAPI->IsPlayingback())
	{
		g_lastFOV = g_demozoom;
	}
	return g_lastFOV;
}

bool CHud::MsgFunc_SetFOV(const char* pszName, int iSize, void* pbuf)
{
	BEGIN_READ(pbuf, iSize);

	int newfov = READ_BYTE();

	// client.dll 0x10049570: ignored while cl_lw is on (weapon prediction carries the zoom, and Think
	// eases toward it); else 80 for 0, and the sensitivity scales with newfov x 0.0125 (newfov / 80).
	if (cl_lw && cl_lw->value != 0.0f)
		return true;

	g_lastFOV = newfov;

	if (newfov == 0)
		m_iFOV = 80;
	else
		m_iFOV = newfov;

	if (m_iFOV == 80)
	{
		// reset to saved sensitivity
		m_flMouseSensitivity = 0;
		return true;
	}

	m_flMouseSensitivity = (float)newfov * 0.0125f * sensitivity->value * CVAR_GET_FLOAT("zoom_sensitivity_ratio");
	return true;
}


void CHud::AddHudElem(CHudBase* phudelem)
{
	HUDLIST *pdl, *ptemp;

	//phudelem->Think();

	if (!phudelem)
		return;

	pdl = (HUDLIST*)malloc(sizeof(HUDLIST));
	if (!pdl)
		return;

	memset(pdl, 0, sizeof(HUDLIST));
	pdl->p = phudelem;

	if (!m_pHudList)
	{
		m_pHudList = pdl;
		return;
	}

	ptemp = m_pHudList;

	while (ptemp->pNext)
		ptemp = ptemp->pNext;

	ptemp->pNext = pdl;
}

float CHud::GetSensitivity()
{
	return m_flMouseSensitivity;
}
