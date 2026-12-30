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
// ts_commands.cpp
//
// The TS client commands that have no stock home: +alt2/-alt2, buy and togglebrowser
// (client.dll's command list: reference/API_SURFACE.md). The stock ones TS keeps (+alt1, +break,
// +commandmenu, ForceCloseCommandMenu, special, specmode) are registered where the SDK has them.
//

#include "hud.h"
#include "cl_util.h"
#include "kbutton.h"
#include "ts_hud.h"          // TSHud_PlayerPartsHidden
#include "h9_buywindow.h"  // H9BuyWindow_Open / _OpenMenu
#include "h9_matchui.h"    // H9MatchUi_TsMode
#include "h9_strategy_hud.h" // H9Strategy_Active: no TS buy menu in Strategy

// +alt2 (coldcock) is a BUTTON, not a server command: the original client's +alt2 sets the
// IN_CANCEL bit (0x40) in the usercmd, and the SERVER's base ItemPostFrame dispatches
// AlternateAttack off `pev->button & IN_CANCEL` (@0x903d4 — the original server has no
// "+alt2" ClientCommand at all; ours was removed for parity). input.cpp already maps the
// `in_cancel` state to the IN_CANCEL bit in CL_ButtonBits.
// With cl_attackswitch on, +alt2 drives attack2 instead (TS_AttackSwitched, input.cpp).
extern bool in_cancel; // cl_dll/input.cpp
extern kbutton_t in_attack2;
bool TS_AttackSwitched();
void KeyDown(kbutton_t* b);
void KeyUp(kbutton_t* b);
extern bool g_bTSKeyBound; // input.cpp: the + commands press only from a key bound to them
static void IN_Alt2Down()
{
	if (!g_bTSKeyBound)
		return;
	if (TS_AttackSwitched())
		KeyDown(&in_attack2);
	else
		in_cancel = true;
}
static void IN_Alt2Up()
{
	if (TS_AttackSwitched())
		KeyUp(&in_attack2);
	else
		in_cancel = false;
}

// `buy` (bound to `b` in the original) opens/closes the buy/config menu — the REAL HUD-drawn cascade
// (CHudTSBuyMenu), driven by number keys. Only while dead (TS's own modes) or in the spectate-wait (buy) phase, as
// client.dll's (0x1004fda0: 0x1004c250 dead for the HUD, or 0x1004c280 spectating), and inside a buy window the
// server has opened (H9Buy, h9_buywindow.cpp) for a player who is alive and playing, so it can't be
// opened during live play. (The server `buy` handler is a no-op; the menu is client-side, cont.69l.)
static void TS_Buy()
{
	if (gHUD.m_TSBuyMenu.IsUp())
		gHUD.m_TSBuyMenu.Close();
	else if (H9Strategy_OnMap())
		return; // Strategy's weapons come only from the kit (docs\STRATEGY.txt 10.1)
	else if (gHUD.m_Spectate.IsActive() || (gHUD.m_TSStatus.IsDead() && H9MatchUi_TsMode()))
		gHUD.m_TSBuyMenu.Open();
	else if (H9BuyWindow_Open() && !TSHud_PlayerPartsHidden())
		H9BuyWindow_OpenMenu();
}

// togglebrowser: client.dll's (0x1001fec0 -> 0x10063590) shows or hides the SDK 2.3 in-game server
// browser panel, which halflife-updated no longer has; here it does nothing.
static void TS_NoOp() {}

void TSRegisterCommands()
{
	gEngfuncs.pfnAddCommand("+alt2", IN_Alt2Down);
	gEngfuncs.pfnAddCommand("-alt2", IN_Alt2Up);
	gEngfuncs.pfnAddCommand("buy", TS_Buy);
	gEngfuncs.pfnAddCommand("togglebrowser", TS_NoOp);
}
