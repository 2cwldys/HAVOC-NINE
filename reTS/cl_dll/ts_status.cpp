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
// ts_status.cpp
//
// The Specialists player-status HUD (health / armor / cash). Reads the server's
// TSHealth (byte), TSArmor (byte) and TSCash (short) user messages — the names +
// wire sizes are byte-faithful to the original LinkUserMessages
// (reference/HUD_MESSAGES.md). We draw the values as text in the bottom-left,
// since TS replaces the stock sprite-based health/battery HUD with a custom one.
//

#include "hud.h"
#include "cl_util.h"
#include "parsemsg.h"
#include "ts_weapon_info.h" // Set_ammo_count (the SrvSett id-2 shared call)
#include "ts_hud.h"
#include "demo_api.h"
#include "h9_strategy_hud.h" // H9Strategy_Active: the credits box is the side's in Strategy
#include "triangleapi.h"
#include "player_info.h" // g_PlayerExtraInfo (team name)
#include "vgui_TeamFortressViewport.h" // iTeamColors / iNumberOfTeamColors (team box color)
#include "h9_strategy_hud.h" // H9Strategy_TeamColour

#include <stdio.h>
#include "h9_vgui.h" // H9Look_HideTeamDots
#include "h9_stplates.h"
#include "h9_sthud.h" // H9 Strategy: the clusters in the command look
#include "h9_racehud.h" // H9: H9RaceHud_Driving

extern "C" int CL_IsThirdPerson();
void CAM_ToThirdPerson();

DECLARE_MESSAGE(m_TSStatus, TSHealth)
DECLARE_MESSAGE(m_TSStatus, TSArmor)
DECLARE_MESSAGE(m_TSStatus, TSCash)
DECLARE_MESSAGE(m_TSStatus, TSState)
DECLARE_MESSAGE(m_TSStatus, TSSpace)
DECLARE_MESSAGE(m_TSStatus, TSPAward)
DECLARE_MESSAGE(m_TSStatus, SrvSett)

bool CHudTSStatus::Init()
{
	m_iHealth = 0;
	m_iArmor = 0;
	m_iCash = 0;

	HOOK_MESSAGE(TSHealth);
	HOOK_MESSAGE(TSArmor);
	HOOK_MESSAGE(TSCash);
	HOOK_MESSAGE(TSState); // posture byte (0 stand / 1 duck / 2 stunt-prone) — server-authoritative
	HOOK_MESSAGE(TSSpace); // free carry slots
	HOOK_MESSAGE(TSPAward); // per-player award/status byte (MSG_ALL broadcast)
	HOOK_MESSAGE(SrvSett); // server settings: realbullet/usecash/ammocount/weaponrestriction

	TSHud_RegisterCvars();

	gHUD.AddHudElem(this);

	return true;
}

// Load one sprites/player/<name>.spr and its frame size.
static HSPRITE LoadStatusSprite(const char* name, Rect& rc)
{
	char path[64];
	sprintf(path, "sprites/player/%s.spr", name);
	HSPRITE h = SPR_Load(path);
	rc = {0, 0, 0, 0};
	if (h != 0)
	{
		rc.right = SPR_Width(h, 0);
		rc.bottom = SPR_Height(h, 0);
	}
	return h;
}

bool CHudTSStatus::VidInit()
{
	// TS draws a custom bottom-left status panel instead of the stock HEV health/battery:
	// a posture figure + the health number with a heart + a Kevlar (armor) indicator.
	// Sprite set RE'd from client.dll's load block @0x10049d1f.
	m_hStand = LoadStatusSprite("stand", m_rcStand);
	m_hCrouch = LoadStatusSprite("crouched", m_rcCrouch);
	m_hProne = LoadStatusSprite("prone", m_rcProne);
	m_hHeart = LoadStatusSprite("health", m_rcHeart);
	m_hKevlar = LoadStatusSprite("kevlar", m_rcKevlar);
	return true;
}

// client.dll's status Reset (0x10049e70) clears the health, armour and posture bytes (and the powerup
// and round-timer state, CHudTSPowerUp's and CHudRoundTime's here); the server resends them.
void CHudTSStatus::Reset()
{
	m_iHealth = 0;
	m_iArmor = 0;
	m_iState = 0;
	m_iFlags |= HUD_ACTIVE;
}

bool CHudTSStatus::MsgFunc_TSHealth(const char* pszName, int iSize, void* pbuf)
{
	BEGIN_READ(pbuf, iSize);
	m_iHealth = READ_BYTE();
	g_iTSHealth = m_iHealth; // the ammo HUD draws the health bar stacked above the ammo box
	// The player's health for the dead tests (CL_IsDead, the death camera, the view): the original
	// client keeps it from TSHealth (its handler @0x1004b748 stores the byte that @0x10026860, the
	// "health < 1" test, reads), since the server never sends the stock Health message.
	gHUD.m_Health.m_iHealth = m_iHealth;
	// The death camera (0x1004b75a): a health of 0 while playing turns the camera to third person
	// through the thirdperson toggle, unless it already is.
	if (!gHUD.m_Spectate.IsActive() && m_iHealth == 0 && 0 == CL_IsThirdPerson())
		CAM_ToThirdPerson();
	m_iFlags |= HUD_ACTIVE;
	return true;
}

bool CHudTSStatus::MsgFunc_TSArmor(const char* pszName, int iSize, void* pbuf)
{
	BEGIN_READ(pbuf, iSize);
	m_iArmor = READ_BYTE();
	m_iFlags |= HUD_ACTIVE;
	return true;
}

bool CHudTSStatus::MsgFunc_TSCash(const char* pszName, int iSize, void* pbuf)
{
	BEGIN_READ(pbuf, iSize);
	m_iCash = READ_SHORT();
	m_iFlags |= HUD_ACTIVE;
	return true;
}

bool CHudTSStatus::MsgFunc_TSState(const char* pszName, int iSize, void* pbuf)
{
	BEGIN_READ(pbuf, iSize);
	m_iState = READ_BYTE();
	m_iFlags |= HUD_ACTIVE;
	return true;
}

bool CHudTSStatus::MsgFunc_TSSpace(const char* pszName, int iSize, void* pbuf)
{
	BEGIN_READ(pbuf, iSize);
	m_iSpace = READ_BYTE(); // free carry slots (status +0x28): the free slots box and the dive arc
	m_iFlags |= HUD_ACTIVE;
	return true;
}

// TSPAward (client.dll 0x1004b790): BYTE player index, BYTE award, kept per player (extra info +4)
// for 0 < index < 65. The scoreboard's status column shows it (vgui_ScorePanel.cpp, 0x1005e212).
int g_iTSPlayerAward[MAX_PLAYERS + 1] = {};

bool CHudTSStatus::MsgFunc_TSPAward(const char* pszName, int iSize, void* pbuf)
{
	BEGIN_READ(pbuf, iSize);
	const int idx = READ_BYTE();
	const int val = READ_BYTE();
	if (idx >= 1 && idx <= MAX_PLAYERS)
		g_iTSPlayerAward[idx] = val;
	m_iFlags |= HUD_ACTIVE;
	return true;
}

// SrvSett (client.dll 0x1004b840): BYTE id, SHORT value. Id 0 is realbullet (0x1018d16c: the client
// bullet simulation, ts_bullets.cpp), 1 the cash economy (0x1018d170: the credits box), 2 the ammo
// count mode through the shared Set_ammo_count, 3 the weapon restriction mask (0x1018d174: the buy
// menu's restriction test 0x100365e0), 4 whether the weapons H9 adds are in play, and 5 to 9 the Mech rocket launcher's clip,
// shot rate, reload time, salvo and stagger (the weapon table's row, which the prediction reads: TS_ApplyMechRocketSetting);
// other ids change nothing.
int g_iTSRealBullet = 0;         // id 0 — bullets-are-projectiles mode
int g_iTSUseCash = 0;            // id 1 — the cash economy toggle (bool on the wire)
int g_iTSCustomWeapons = 0;        // id 4 (reTS addition) - the server plays the weapons H9 adds (0 until it says so)
int g_iTSWeaponRestriction = 0;    // id 3 — the allowed-categories mask (0 until the server sends it)

bool CHudTSStatus::MsgFunc_SrvSett(const char* pszName, int iSize, void* pbuf)
{
	BEGIN_READ(pbuf, iSize);
	const int id = READ_BYTE();
	const int val = READ_SHORT();
	switch (id)
	{
	case 0: g_iTSRealBullet = val; break;
	case 1: g_iTSUseCash = val; break;
	case 2: Set_ammo_count(val); break; // the shared max-carry column (both libs, like the original)
	case 3: g_iTSWeaponRestriction = val; break;
	case 4: g_iTSCustomWeapons = val; break; // reTS addition: h9_customweapons
	case TS_SETT_MR_CLIP: case TS_SETT_MR_RATE: case TS_SETT_MR_RELOAD: case TS_SETT_MR_SALVO: case TS_SETT_MR_STAGGER:
		TS_ApplyMechRocketSetting(id, val); // reTS addition: the launcher's numbers (h9_mechrocket_*)
		break;
	default: break; // TS 3.0's client drops the ids above 3 (the jump table at 0x1004b867 covers 0..3)
	}
	m_iFlags |= HUD_ACTIVE;
	return true;
}

// Players HUD_AddEntity let through this frame (client.dll status +0x1444, set at 0x10044863).
static bool s_bSeen[MAX_PLAYERS + 2];

void TSHud_PlayerSeen(int index)
{
	if (index >= 0 && index < MAX_PLAYERS + 2)
		s_bSeen[index] = true;
}

// client.dll 0x1004ab40: each other player HUD_AddEntity let through this frame (the flag is used up
// here) who is on the local player's team gets a 4 x 4 dot in (45, 195, 45) at alpha 0x75, centred 40
// units above his origin (0x1004b470), when on screen. (Its other branch, a flag.spr marker, is keyed on
// an extra-info field client.dll never sets.)
void CHudTSStatus::DrawTeamDots()
{
	cl_entity_t* lp = gEngfuncs.GetLocalPlayer();
	const int local = lp ? lp->index : 0;
	const int maxClients = gEngfuncs.GetMaxClients();
	// H9: a roleplay map's server may ask for no dots (H9Look); the seen flags are used up all the same
	const bool hide = H9Look_HideTeamDots() || H9StPlates_On();
	for (int i = 0; i <= maxClients && i < MAX_PLAYERS + 2; i++)
	{
		if (!s_bSeen[i])
			continue;
		s_bSeen[i] = false;
		if (hide || i == local || !H9Factions_SameTeam(i, local))
			continue;
		cl_entity_t* ent = gEngfuncs.GetEntityByIndex(i);
		if (ent == nullptr || 0 == ent->player)
			continue;
		Vector top = ent->origin;
		top.z += 40.0f;
		float screen[3];
		if (0 != gEngfuncs.pTriAPI->WorldToScreen((float*)&top, screen))
			continue;
		const int x = (int)((1.0f + screen[0]) * ScreenWidth / 2);
		const int y = (int)((1.0f - screen[1]) * ScreenHeight / 2);
		FillRGBA(x - 2, y - 2, 4, 4, 0x2d, 0xc3, 0x2d, 0x75);
	}
}

// client.dll 0x1004c250: dead for the HUD = the last TSHealth is 0, unless a demo is playing or
// being recorded. The status draw (0x10049ea0) shows the status panel, the powerup label and the
// team and objective parts only while not dead and not spectating (0x1004c280).
bool CHudTSStatus::IsDead() const
{
	if (0 != gEngfuncs.pDemoAPI->IsPlayingback() || 0 != gEngfuncs.pDemoAPI->IsRecording())
		return false;
	return m_iHealth == 0;
}

bool TSHud_PlayerPartsHidden()
{
	return gHUD.m_TSStatus.IsDead() || gHUD.m_Spectate.IsActive();
}

bool CHudTSStatus::Draw(float flTime)
{
	if ((m_iFlags & HUD_ACTIVE) == 0)
		return true;

	if (gHUD.m_iHideHUDDisplay & (HIDEHUD_HEALTH | HIDEHUD_ALL))
		return true;

	// H9: a racer at the wheel has the race HUD; the team dots, the aim names and the health panel mean nothing in a car
	// (h9_racehud.cpp). Outside a race this is never true.
	if (H9RaceHud_Driving())
		return true;

	// The status draw (0x10049ea0) runs these only while nohud is 0, not dead and not spectating: the
	// teammate dots when the GameMode byte is not 0, the aim trace with the aimed player's name, then
	// the panel (0x1004a3e0), which returns at once unless cl_realhud is 0. The kung-fu and super-jump
	// figures the panel also draws are CHudTSPowerUp's here (ts_powerup_hud.cpp).
	if (TSHud_NoHud() || TSHud_PlayerPartsHidden())
		return true;
	if (gHUD.m_iTeamplay != 0)
		DrawTeamDots();
	extern void TS_AimNames();
	TS_AimNames();
	if (TSHud_RealHud())
		return true;

	if (H9StHud_Parts())
	{
		int health = m_iHealth;
		const int full = (int)g_flTSOwnHealth, off = (full & 255) - m_iHealth;
		if (full > 255 && off >= -1 && off <= 1) // more than the message's byte holds
			health = full;
		H9StHud_Vitals(health, m_iArmor, m_iState, m_iSpace, m_iCash);
		return true;
	}

	// client.dll 0x1004a3e0, fixed pixels (only y follows the screen height). The boxes use the full HUD
	// colour at alpha 0x0f, their contents half of it, (195, 45, 45) when low.
	int hr, hg, hb;
	TSHud_Color(hr, hg, hb);
	const int halfR = hr / 2, halfG = hg / 2, halfB = hb / 2;
	const int wR = 195, wG = 45, wB = 45;

	const int SW = ScreenWidth;
	const int SH = ScreenHeight;
	const int BOXW = 0x7f;

	// Posture figure (server TSState byte: 0 stand / 1 crouch / 2 prone).
	HSPRITE hFig = m_hStand;
	Rect* rcF = &m_rcStand;
	if (m_iState == 2) { hFig = m_hProne; rcF = &m_rcProne; }
	else if (m_iState == 1) { hFig = m_hCrouch; rcF = &m_rcCrouch; }

	// Health box at (8, SH-48).
	const int hbY = SH - 0x30;
	FillRGBA(8, hbY, BOXW, 0x27, hr, hg, hb, 0x0f);

	// The figure is a health gauge: the missing top part in (195, 45, 45), the rest in half colour.
	{
		const int figH = rcF->bottom - rcF->top;
		const int cap = (m_iHealth < 100) ? m_iHealth : 100;
		const int missing = figH - (cap * figH) / 100;
		const int figX = 8, figY = hbY - 4;
		if (m_iHealth < 100)
		{
			Rect rt = {0, rcF->right, 0, missing};
			SPR_Set(hFig, wR, wG, wB);
			SPR_DrawAdditive(0, figX, figY, &rt);
		}
		Rect rb = {0, rcF->right, missing, figH};
		SPR_Set(hFig, halfR, halfG, halfB);
		SPR_DrawAdditive(0, figX, figY + missing, &rb);
	}

	// Health number at (72, SH-44), three digits wide; heart at (104, SH-48); both red below 50.
	{
		const bool lo = m_iHealth < 50;
		const int nr = lo ? wR : halfR, ng = lo ? wG : halfG, nb = lo ? wB : halfB;
		TSHud_DrawNumber(0x48, hbY + 4, TSHN_DRAWZERO | TSHN_3DIGITS, m_iHealth, nr, ng, nb);
		SPR_Set(m_hHeart, nr, ng, nb);
		SPR_DrawAdditive(0, 0x68, hbY, nullptr);
	}
	// Kevlar at (72, SH-28) while armoured, red below 50.
	if (m_iArmor != 0)
	{
		const bool lo = m_iArmor < 50;
		SPR_Set(m_hKevlar, lo ? wR : halfR, lo ? wG : halfG, lo ? wB : halfB);
		SPR_DrawAdditive(0, 0x48, hbY + 0x14, nullptr);
	}

	// Team box above it, whenever the GameMode byte is not 0: the local player's team name in his team
	// colour, the box in that colour at alpha 0x23.
	if (gHUD.m_iTeamplay != 0)
	{
		cl_entity_t* lp = gEngfuncs.GetLocalPlayer();
		const int idx = lp ? lp->index : 0;
		int tn = g_PlayerExtraInfo[idx].teamnumber;
		if (tn < 0 || tn >= iNumberOfTeamColors)
			tn = 0;
		int tr = iTeamColors[tn][0], tg = iTeamColors[tn][1], tb = iTeamColors[tn][2];
		H9Strategy_TeamColour(tn, tr, tg, tb); // Strategy: the server's, where it gave one
		const int tbY = hbY - 0x14;
		FillRGBA(8, tbY, BOXW, 0x13, tr, tg, tb, 0x23);
		TSHud_DrawString(10, tbY, SW, g_PlayerExtraInfo[idx].teamname, tr, tg, tb);
	}

	// Free slots box at (136, SH-28): the count two digits wide, then "#HUD_Free_Slots"; red at 0.
	// H9: 255 is "no limit" (mp.dll holds the count to a byte; a plugin that lifts the limit sets 999), and then there is no box: there is
	// no count to show. The credits box takes its row.
	int boxY = SH - 0x1c;
	if (m_iSpace < 255)
	{
		FillRGBA(0x88, boxY, BOXW, 0x13, hr, hg, hb, 0x0f);
		const bool lo = m_iSpace == 0;
		const int nr = lo ? wR : halfR, ng = lo ? wG : halfG, nb = lo ? wB : halfB;
		const int xEnd = TSHud_DrawNumber(0x90, boxY + 2, TSHN_DRAWZERO | TSHN_2DIGITS, m_iSpace, nr, ng, nb);
		TSHud_DrawString(xEnd + 8, boxY, SW, CHudTextMessage::BufferedLocaliseTextString("#HUD_FreeSlots"), nr, ng, nb);
	}
	else
		boxY += 0x14; // the credits box goes down into the free row
	// Credits box above it when the GameMode byte is above 1 or the server runs the cash economy
	// (SrvSett id 1): the cash five digits wide, then "#HUD_Credits"; red below 1000.
	// H9: in Strategy nobody has cash of his own; ts_strategy sends the side's credit pool in TSCash, so the box says whose they are.
	if (gHUD.m_iTeamplay > 1 || g_iTSUseCash != 0)
	{
		boxY -= 0x14;
		FillRGBA(0x88, boxY, BOXW, 0x13, hr, hg, hb, 0x0f);
		const bool lo = m_iCash < 1000;
		const int nr = lo ? wR : halfR, ng = lo ? wG : halfG, nb = lo ? wB : halfB;
		const int xEnd = TSHud_DrawNumber(0x88, boxY + 2, TSHN_DRAWZERO | TSHN_5DIGITS, m_iCash, nr, ng, nb);
		TSHud_DrawString(xEnd + 8, boxY, SW, H9Strategy_Active() ? "team credits" : CHudTextMessage::BufferedLocaliseTextString("#HUD_Credits"), nr, ng, nb);
	}

	return true;
}
