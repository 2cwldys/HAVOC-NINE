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
// ts_weaponbar.h
//
// The Specialists top weapon-select bar (reference Image #1). Reads the server's
// "WStatus" message ({type, owned, clip}) to track which arsenal weapons the player
// holds, and draws them in five columns by category. Geometry + column/row mapping
// recovered from FUN_1004e030 + each weapon's s_weapon_info +0x84 (column) / +0x85
// (row) bytes — see reference/HUD_DRAWCHAIN.md.
//

#pragma once

#include "../dlls/ts_weapon_info.h" // TSW_COUNT: the bar holds one cell per weapon of the roster

class CHudTSWeaponBar : public CHudBase
{
public:
	const HSPRITE* Icons();          // the weapons' pictures by id, as this map has them
	bool Init() override;
	bool VidInit() override;
	bool Draw(float flTime) override;
	void DrawBar(bool passive); // client.dll 0x1004e030
	void DrawStrategyBar(int level);
	int ShowEquipment() const;     // H9 Strategy: the same select in the command look (h9_sthud_v2.h)
	void Think() override; // FIRE-commits the highlighted weapon while the select menu is open
	void Reset() override;
	bool MsgFunc_WStatus(const char* pszName, int iSize, void* pbuf);
	bool MsgFunc_ClipInfo(const char* pszName, int iSize, void* pbuf); // 1 byte: active weapon's clip cell
	bool MsgFunc_Wires(const char* pszName, int iSize, void* pbuf); // 3 bytes: nearby-bomb wire roles

	unsigned char m_wires[3] = {}; // +0x36fc-0x36fe — the wire ROLE codes (0 = no bomb nearby)

	// The weapon-select menu (the original's hud_fastswitch-0 model — reference/WEAPON_SELECT.md):
	// the bar is HIDDEN until the player presses invnext/invprev or slot1-5, which OPEN it and move
	// a highlight cursor through the owned arsenal; pressing FIRE commits the highlighted weapon
	// (`weapon_<N>` -> server holster->deploy). It times out / cancels if no key is pressed.
	void Step(bool fNext);     // invnext/invprev: open + move the cursor to the next/prev owned weapon
	void SelectSlot(int slot);  // slot1..slot10 after the menu test (client.dll 0x1004f220)
	void Commit();              // FIRE: send `weapon_<N>` for the cursor, close the menu
	void CloseSelect();
	bool IsSelecting() const { return m_selecting; }
	// Where the bar's drawing ends: the y just below the lowest cell of the columns that touch x0 to x1 (all five by default), 0 when the
	// bar draws nothing now. What stands under the bar uses it (h9_arphud.cpp). It is the bottom of the bar as it is drawn with the select
	// open, whether it is open or shut, so what stands under the bar does not move when the select opens.
	int DrawnBottom(int x0 = 0, int x1 = 0x7fffffff) const;
	// A cell's clip, kept by the client between WStatus messages (the WeaponInfo handler and the
	// predicted gun, client.dll @0x1004f8b0 and @0x100581c0). bOwn also marks the weapon held.
	void SetClip(int type, int clip, bool bOwn);

private:
	void OpenSelect();          // seed the cursor from the active weapon, mark selecting
	int CellType(int row, int col) const; // the owned weapon in grid cell (row, col), or -1
	void SetCursor(int t);      // cursor (row, col) to weapon t's cell
	int FindOwned(int from, bool fNext, int colOnly) const; // next/prev owned in display order (colOnly<0 = any)

	int m_iClip[TSW_COUNT];          // loaded rounds if owned, else -1
	HSPRITE m_hIcon[TSW_COUNT];      // sprites/weapons/<name>.spr handle (0 if none)
	HSPRITE m_hGear[3];              // the frag, the knife and the sword as Strategy has them (h9_fieldgear.h); TS's own in m_hGearTS
	HSPRITE m_hGearTS[3];
	HSPRITE m_hLauncher[3];          // the rocket launcher's cell: the big one's picture, Strategy's light one's, Strategy's own

	bool m_selecting = false;        // the select menu is open (this+0x73c)
	int m_selType = -1;              // highlighted tsweapon_t (the cursor's cell, -1 when empty), or H9ST_BAR_SHIELD
	int m_selRow = 0;                // cursor row (this+0x740)
	int m_selCol = 0;                // cursor column (this+0x744)
	float m_selTime = 0;             // last input time (for the auto-close timeout)
	bool m_swallowAttack = false;    // after a FIRE-commit, ignore +attack until released (no stray shot)
	bool m_swallowAttack2 = false;   // after a right-click DROP, ignore +attack2 until released (no stray 2nd fire)
};
