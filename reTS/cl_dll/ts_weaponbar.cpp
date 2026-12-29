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
// ts_weaponbar.cpp
//
// The Specialists top weapon-select bar. Reads "WStatus" ({type, owned, clip}) to
// track the held arsenal, and draws the held weapons in five category columns. The
// column for each weapon = its s_weapon_info +0x84 byte (recovered from the .so
// Write_<weapon> functions): 1=melee/grenade, 2=pistols, 3=SMGs, 4=rifles/shotguns/
// heavy, 5=akimbo. Geometry from FUN_1004e030 (slot panel x = slot*0x80 - 0x78, y = 8,
// 0x80 wide, 0x14 tall). See reference/HUD_DRAWCHAIN.md.
//

#include "hud.h"
#include "h9_fieldgear.h"
#include "h9_vidinit.h" // H9: a new size of the window is no new map
#include "cl_util.h"
#include "parsemsg.h"
#include "ts_hud.h"
#include "demo_api.h"
#include "h9_arpradar.h" // H9ArpRadar_BarShift: Roleplay's radar stands in the corner
#include "h9_hands.h" // H9Hands_Carry
#include "h9_sthud.h" // H9 Strategy: the bar in the command look
#include "h9_stnote.h" // H9StNote_Live: a ghost being placed shuts it
#include "h9_buywindow.h" // H9BuyWindow_KeepsMenu
#include "../dlls/ts_weapon_info.h" // get_weapon_info: names, clip sizes, carry caps
#include "ms/weaponslots.h" // H9 adventure: keys 1 to 4 are the character's four slots (MSSlots, _msslots)

#include <stdio.h>

DECLARE_MESSAGE(m_TSWeaponBar, WStatus)
DECLARE_MESSAGE(m_TSWeaponBar, ClipInfo)
DECLARE_MESSAGE(m_TSWeaponBar, Wires)

// Per-tsweapon_t select-bar column (1..5), recovered from each weapon's s_weapon_info
// +0x84 byte. Index = tsweapon_t.
static const int s_weaponColumn[] = {
	/* 0 melee     */ 1, /* 1 glock18   */ 2, /* 2 beretta   */ 2, /* 3 uzi       */ 3,
	/* 4 benellim3 */ 4, /* 5 m4        */ 4, /* 6 mp5sd     */ 3, /* 7 mp5k      */ 3,
	/* 8 beretta_ak*/ 5, /* 9 mk23      */ 2, /*10 mk23_ak   */ 5, /*11 usas12    */ 4,
	/*12 desert    */ 2, /*13 ak47      */ 4, /*14 fnh       */ 2, /*15 aug       */ 4,
	/*16 uzi_ak    */ 5, /*17 skorpion  */ 3, /*18 barrett   */ 4, /*19 pdw       */ 3,
	/*20 spas12    */ 4, /*21 gold      */ 5, /*22 glock22   */ 2, /*23 mac10/ump */ 3,
	/*24 m61       */ 1, /*25 knife     */ 1, /*26 mossberg  */ 4, /*27 m16       */ 4,
	/*28 ruger     */ 2, /*29 flag      */ 1, /*30 fnh_ak    */ 5, /*31 bull      */ 2,
	/*32 m60       */ 4, /*33 sawedoff  */ 4, /*34 katana    */ 1, /*35 sealknife */ 1,
	/*36 contender */ 2, /*37 skorpion_ak*/5, /*38 none      */ 0, /*39 ppsh41    */ 3,
	/*40 laserrifle*/ 4, /*41 mechrocket*/ 4, /*42 mg42      */ 4, /*43 smartpistol*/2,
	/*44 smartsmg  */ 3, /*45 mininglaser*/4, /*46 flashlight*/ 1, /*47 sapperstorch*/1,
	/*48 buildkit  */ 1, /*49 medpack   */ 1, /*50 sentrykit */ 1, /*51 satchel   */ 1,
	/*52 entmover  */ 1, /*53 teleporter*/ 1,
	/*54 halcyon   */ 4,
	/*55 ripsaw    */ 4,
	/*56 kestrel   */ 3,
	/*57 jackal    */ 3,
	/*58 monsoon   */ 4,
	/*59 mauler    */ 4,
	/*60 meridian  */ 4,
	/*61 vulture   */ 4,
	/*62 warden    */ 2,
	/*63 breaker   */ 4,
};

// Per-tsweapon_t select-grid row (0..16), each weapon's s_weapon_info +0x85 byte, read from every
// Write_<weapon> in ts_i386.so (`movb $row,0x85(...)`). client.dll keeps the owned weapons in a 17 x 11
// grid at this+0x164 (cell (row * 11 + column) * 8: the type, -1 when empty; WStatus 0x1004f990 and
// WeaponInfo 0x1004f800 fill it), and the slot keys walk a column of it by row.
static const int s_weaponRow[] = {
	/* 0 melee     */ 6, /* 1 glock18   */ 1, /* 2 beretta   */ 9, /* 3 uzi       */ 1,
	/* 4 benellim3 */ 1, /* 5 m4        */ 2, /* 6 mp5sd     */ 2, /* 7 mp5k      */ 3,
	/* 8 beretta_ak*/ 1, /* 9 mk23      */ 2, /*10 mk23_ak   */ 2, /*11 usas12    */ 11,
	/*12 desert    */ 3, /*13 ak47      */ 3, /*14 fnh       */ 4, /*15 aug       */ 4,
	/*16 uzi_ak    */ 3, /*17 skorpion  */ 4, /*18 barrett   */ 5, /*19 pdw       */ 5,
	/*20 spas12    */ 6, /*21 gold      */ 4, /*22 glock22   */ 5, /*23 mac10/ump */ 6,
	/*24 m61       */ 1, /*25 knife     */ 3, /*26 mossberg  */ 7, /*27 m16       */ 8,
	/*28 ruger     */ 6, /*29 flag      */ 5, /*30 fnh_ak    */ 5, /*31 bull      */ 7,
	/*32 m60       */ 9, /*33 sawedoff  */ 10, /*34 katana    */ 2, /*35 sealknife */ 4,
	/*36 contender */ 8, /*37 skorpion_ak*/6, /*38 none      */ 0, /*39 ppsh41    */ 7,
	/*40 laserrifle*/ 12, /*41 mechrocket*/ 13, /*42 mg42      */ 14, /*43 smartpistol*/10,
	/*44 smartsmg  */ 8, /*45 mininglaser*/15, /*46 flashlight*/ 7, // the melee column's free row
	/*47 sapperstorch*/8, /*48 buildkit  */ 9, // Strategy's tools: the melee column's next free rows
	/*49 medpack   */ 10, /*50 sentrykit */ 11, /*51 satchel   */ 12, // and the medpack, the sentry kit and the satchel, the rows after them
	/*52 entmover  */ 13, // EntMod's entity mover, the row after those
	/*53 teleporter*/ 14, // Strategy's teleporter kit, the next one (16 is the shield's)
	/*54 halcyon   */ 16, // the rifles' last row in TS's 17; the army guns after it need H9ST_BAR_ROWS
	/*55 ripsaw    */ 17,
	/*56 kestrel   */ 9,
	/*57 jackal    */ 10,
	/*58 monsoon   */ 18,
	/*59 mauler    */ 19,
	/*60 meridian  */ 20,
	/*61 vulture   */ 21,
	/*62 warden    */ 11,
	/*63 breaker   */ 22,
};

// Per-tsweapon_t icon sprite base name → sprites/weapons/<name>.spr (the files the
// original loads; recovered from the client.dll string table). "" = no icon.
static const char* const s_spriteName[] = {
	"kungfu", "glock18", "beretta", "uzi", "m3", "m4", "mp5sd", "mp5k", "berettas",
	"mk23", "mk23_akimbo", "usas12", "desert", "ak47", "fnh", "aug", "uzi_akimbo",
	"skorpion", "m82", "pdw", "spas12", "gold", "glock22", "ump", "m61", "knife",
	"mossberg", "m16", "ruger", "", "fnh_akimbo", "bull", "m60", "sawedoff", "katana",
	"sealknife", "contender", "skorpion_akimbo", "", "ppsh41", "laserrifle", "m82", // 41 mechrocket: the Barrett's picture
	"mg42", "smartpistol", "smartsmg", // 43, 44: their own pictures (export-weapons/smartpistol, smartsmg: build/hudsprite.mjs)
	"mininglaser", // 45: its own picture (export-weapons/mininglaser/build/models.mjs, through smartpistol's hudsprite.mjs)
	"flashlight", // 46: its own picture (export-weapons/flashlight, through smartpistol's hudsprite.mjs)
	"sapperstorch", "buildkit", // 47, 48: Strategy's tools, their own pictures (export-weapons/sapperstorch, buildkit)
	"medpack", // 49: Strategy's medpack, its own picture (export-weapons/medpack, through smartpistol's hudsprite.mjs)
	"sentrykit", // 50: Strategy's sentry kit, its own picture (export-weapons/sentrykit, through smartpistol's hudsprite.mjs)
	"satchel", // 51: Strategy's satchel, its own picture once it is drawn (none: its name)
	"entmover", // 52: EntMod's entity mover, its own picture (EntMod4, p_phaser.mdl through smartpistol's hudsprite.mjs)
	"teleporter", // 53: Strategy's teleporter kit, its own picture (export-weapons/teleporter/build/previews.mjs)
	"halcyon", // 54: the HR-7 Halcyon, its own picture (export-weapons/halcyon, through smartpistol's hudsprite.mjs)
	"ripsaw", "kestrel", "jackal", "monsoon", "mauler", "meridian", "vulture", "warden", "breaker", // 55 to 63: the other army guns, likewise
};
// Strategy: his combat shield is the last cell of the tools' column while he has one (h9_sthud.h H9ST_BAR_SHIELD)
static const int SHIELD_COL = 1, SHIELD_ROW = 16;
static const int TSW_COUNT_LOCAL = sizeof(s_weaponColumn) / sizeof(s_weaponColumn[0]);
// A weapon's column and row on the bar: TS's, unless an adventure map's server said which slot holds it (ms/weaponslots.cpp)
static int ColumnOf(int t)
{
	return MSSlots_Column(t, s_weaponColumn[t]);
}
static int RowOf(int t)
{
	return MSSlots_Row(t, s_weaponRow[t]);
}
// every table above is indexed by weapon id: a weapon the tables do not reach has no cell, no picture and no row, and
// does not stay on the weapon bar
static_assert(sizeof(s_weaponColumn) / sizeof(s_weaponColumn[0]) >= TSW_COUNT && sizeof(s_weaponRow) / sizeof(s_weaponRow[0]) >= TSW_COUNT &&
	sizeof(s_spriteName) / sizeof(s_spriteName[0]) >= TSW_COUNT, "the weapon bar's tables must hold every weapon id");


// Per-weapon akimbo variant (weapon_info +0x32), indexed by tsweapon_t; -1 = no akimbo. Used by the
// mouse-scroll cursor to SKIP a single weapon whose akimbo is owned (FUN_1004f500). RE'd from the
// per-weapon init data (reference/MENUS.md): Beretta->AkBerettas, Mini-Uzi->AkUzi, MK23->AkMK23,
// Five-seveN->AkFiveSeven, Skorpion->AkSkorpions.
static const int s_weaponAkimbo[] = {
	-1, -1, 8, 16, -1, -1, -1, -1, -1, 10, -1, -1, -1, -1, 30, -1, -1, 37, -1, -1,
	-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};

// H9Reserve (byte caliber, short rounds): what he carries for each caliber, held or not, from H9's mp.dll on a Strategy map. The bar shows it;
// until one came only the held weapon's reserve is known (WeaponInfo).
static short s_iReserve[TS_NUM_CALIBERS];

static int MsgFunc_H9Reserve(const char* pszName, int iSize, void* pbuf)
{
	BEGIN_READ(pbuf, iSize);
	const int cal = READ_BYTE();
	const int rounds = READ_SHORT();
	if (cal > 0 && cal < TS_NUM_CALIBERS)
		s_iReserve[cal] = (short)rounds;
	return 1;
}

bool CHudTSWeaponBar::Init()
{
	for (int i = 0; i < TSW_COUNT; i++)
		m_iClip[i] = -1;
	for (short& r : s_iReserve)
		r = -1;
	gEngfuncs.pfnHookUserMsg("H9Reserve", MsgFunc_H9Reserve);

	HOOK_MESSAGE(WStatus);
	HOOK_MESSAGE(ClipInfo); // 1 byte: the ACTIVE weapon's clip cell (original client hooks it)
	HOOK_MESSAGE(Wires); // 3 bytes: the nearby-bomb wire ROLE codes (0 = away from any bomb)
	TSHud_RegisterCvars();
	MSSlots_Init();
	gHUD.AddHudElem(this);
	m_iFlags |= HUD_ACTIVE; // always active so Think() runs (FIRE-commit); Draw() self-gates on m_selecting
	return true;
}

// FIRE-commits the highlighted weapon while the select menu is open (the original's hud_fastswitch-0
// model). Mirrors CHudAmmo::Think: read gHUD.m_iKeyBits & IN_ATTACK and CLEAR it so the shot is
// consumed by the selection instead of firing. Times out (cancels) after a short idle.
void CHudTSWeaponBar::Think()
{
	// after a commit, swallow the still-held +attack until released (no stray shot on the new weapon).
	if (m_swallowAttack)
	{
		if ((gHUD.m_iKeyBits & IN_ATTACK) != 0)
			gHUD.m_iKeyBits &= ~IN_ATTACK;
		else
			m_swallowAttack = false;
	}
	// same for +attack2 after a right-click drop (no stray secondary fire once the menu closes).
	if (m_swallowAttack2)
	{
		if ((gHUD.m_iKeyBits & IN_ATTACK2) != 0)
			gHUD.m_iKeyBits &= ~IN_ATTACK2;
		else
			m_swallowAttack2 = false;
	}

	// client.dll's think (0x1004d28b) takes FIRE and the right click only while the player is neither
	// dead for the HUD nor spectating.
	if (!m_selecting || TSHud_PlayerPartsHidden())
		return;

	if ((gHUD.m_iKeyBits & IN_ATTACK) != 0)
	{
		Commit();
		gHUD.m_iKeyBits &= ~IN_ATTACK;
		m_swallowAttack = true;
	}
	else if ((gHUD.m_iKeyBits & IN_ATTACK2) != 0)
	{
		// RIGHT-CLICK during select = DROP the highlighted weapon (original client.dll sends
		// "drop_<type>", mirroring the left-click "weapon_<type>"). Then close the menu and swallow
		// the held +attack2 so it doesn't leak into secondary fire on the weapon we keep.
		if (m_selType >= 0 && m_selType < TSW_COUNT)
		{
			char cmd[32];
			sprintf(cmd, "drop_%d\n", m_selType);
			ServerCmd(cmd);
		}
		m_selecting = false;
		gHUD.m_iKeyBits &= ~IN_ATTACK2;
		m_swallowAttack2 = true;
	}
	// No idle auto-close: the original closes the select only on commit (FIRE) or cancel
	// (key 0 / cancelselect) — there is no timer-based close (FUN_1004f220 / FUN_1004d2cf).
}

extern bool EV_ShooterIsMech(int idx); // ev_ts.cpp

static const int GEAR[3] = {TSW_M61, TSW_KNIFE, TSW_KATANA};

const HSPRITE* CHudTSWeaponBar::Icons()
{
	// one id for two launchers: the server tells whoever has the light one that it holds a single rocket (ts_mechrocket.cpp)
	const cl_entity_t* self = gEngfuncs.GetLocalPlayer();
	const int tube = get_weapon_info(TSW_MECHROCKET)->iClip == 1 ? 1 : H9FieldGear_Tube() && (self == nullptr || !EV_ShooterIsMech(self->index)) ? 2 : 0;
	m_hIcon[TSW_MECHROCKET] = m_hLauncher[m_hLauncher[tube] != 0 ? tube : 0];
	const bool own = H9FieldGear_Here();
	for (int i = 0; i < 3; i++)
		m_hIcon[GEAR[i]] = own && m_hGear[i] != 0 ? m_hGear[i] : m_hGearTS[i];
	return m_hIcon;
}

bool CHudTSWeaponBar::VidInit()
{
	if (!H9VidInit_Resize())
	{
		H9StHud_ShieldGone();
		MSSlots_VidInit(); // a new map: TS's columns until the server sends the slots
		for (short& r : s_iReserve)
			r = -1;
	}
	// Load each weapon's HUD icon (the original loads sprites/weapons/<name>.spr).
	char path[64];
	for (int t = 0; t < TSW_COUNT_LOCAL && t < TSW_COUNT; t++)
	{
		m_hIcon[t] = 0;
		if (!s_spriteName[t][0])
			continue;
		sprintf(path, "sprites/weapons/%s.spr", s_spriteName[t]);
		m_hIcon[t] = SPR_Load(path);
	}
	static const char* const gear[3] = {"frag", "trenchknife", "saber"};
	for (int i = 0; i < 3; i++)
	{
		m_hGearTS[i] = m_hIcon[GEAR[i]];
		sprintf(path, "sprites/weapons/%s.spr", gear[i]);
		m_hGear[i] = SPR_Load(path);
	}
	m_hLauncher[0] = m_hIcon[TSW_MECHROCKET];
	m_hLauncher[1] = SPR_Load("sprites/weapons/lightrocket.spr");
	m_hLauncher[2] = SPR_Load("sprites/weapons/quarrel.spr");
	return true;
}

void CHudTSWeaponBar::Reset()
{
	for (int i = 0; i < TSW_COUNT; i++)
		m_iClip[i] = -1;
	// client.dll Reset (@0x1004cd60-0x1004cdc7): kung fu goes in its own cell, clip 1. The server
	// never sends a WStatus for it (its kung fu slot is not owned).
	m_iClip[0] = 1;
}

bool CHudTSWeaponBar::MsgFunc_WStatus(const char* pszName, int iSize, void* pbuf)
{
	BEGIN_READ(pbuf, iSize);
	const int type = READ_BYTE();
	const int owned = READ_BYTE();
	const int clip = READ_BYTE();
	if (type >= 0 && type < TSW_COUNT)
	{
		m_iClip[type] = owned ? clip : -1;
		H9Hands_Carry(type, owned != 0); // H9: its generated hands are made ahead (h9_hands.cpp)
		if (owned)
			m_iFlags |= HUD_ACTIVE;
	}
	return true;
}

void CHudTSWeaponBar::SetClip(int type, int clip, bool bOwn)
{
	if (type < 0 || type >= TSW_COUNT)
		return;
	if (bOwn || m_iClip[type] >= 0)
		m_iClip[type] = clip;
}

// "Wires" (3 bytes) — the nearby armed bomb's wire ROLE codes (0 cut / 1 defuse / 2 boobytrap /
// 3 intact; all-zero = walked away), weapon bar +0x36fc..0x36fe. While any is set the slot keys 1..3
// cut wires and the wires replace the crosshair (CHudTSReticle::DrawWires, 0x1004d550).
bool CHudTSWeaponBar::MsgFunc_Wires(const char* pszName, int iSize, void* pbuf)
{
	BEGIN_READ(pbuf, iSize);
	m_wires[0] = (unsigned char)READ_BYTE();
	m_wires[1] = (unsigned char)READ_BYTE();
	m_wires[2] = (unsigned char)READ_BYTE();
	m_iFlags |= HUD_ACTIVE;
	return true;
}

// "ClipInfo" (1 byte) — the ACTIVE weapon's clip cell in the select grid. The original client
// hooks it (registration parity); its server registers-but-never-sends it, so this only fires
// against a server that actually uses it. Ours keeps the grid fresh through WStatus.
bool CHudTSWeaponBar::MsgFunc_ClipInfo(const char* pszName, int iSize, void* pbuf)
{
	BEGIN_READ(pbuf, iSize);
	const int clip = READ_BYTE();
	if (g_iTSActiveWeapon >= 0 && g_iTSActiveWeapon < TSW_COUNT)
	{
		m_iClip[g_iTSActiveWeapon] = clip;
		m_iFlags |= HUD_ACTIVE;
	}
	return true;
}

// Next/prev OWNED weapon relative to `from`, in the bar's display order (column-major: column
// 1..5 outer, tsweapon_t ascending within — the same order Draw() lays them out). colOnly>=1
// restricts to that HUD column (slot select); colOnly<0 = any. Returns the type, or -1 if none.
int CHudTSWeaponBar::FindOwned(int from, bool fNext, int colOnly) const
{
	int order[TSW_COUNT + 1];
	int n = 0, cur = -1;
	for (int col = 1; col <= 5; col++)
	{
		if (colOnly >= 1 && col != colOnly)
			continue;
		for (int t = 0; t < TSW_COUNT_LOCAL && t < TSW_COUNT; t++)
		{
			if (m_iClip[t] < 0 || ColumnOf(t) != col)
				continue;
			// Mouse-scroll (colOnly<0) SKIPS kung-fu (type 0) and a single weapon whose akimbo variant
			// is owned — for smooth weapon cycling (FUN_1004f500: the `0 < type` gate + the akimbo-owned
			// skip). Both stay reachable via slot1-5 (colOnly>=1 does NOT skip). reference/WEAPON_SELECT.md.
			if (colOnly < 0)
			{
				if (t == 0)
					continue; // kung-fu — only via slot1
				int ak = (t < (int)(sizeof(s_weaponAkimbo) / sizeof(s_weaponAkimbo[0]))) ? s_weaponAkimbo[t] : -1;
				if (ak >= 0 && ak < TSW_COUNT && m_iClip[ak] >= 0)
					continue; // own the akimbo -> skip the single base
			}
			if (t == from)
				cur = n;
			order[n++] = t;
		}
		if (col == SHIELD_COL && H9StHud_ShieldHave())
		{
			if (from == H9ST_BAR_SHIELD)
				cur = n;
			order[n++] = H9ST_BAR_SHIELD;
		}
	}
	if (n == 0)
		return -1;
	if (cur < 0)
		return order[fNext ? 0 : n - 1]; // cursor not in this set -> first/last
	int next = fNext ? (cur + 1) % n : (cur + n - 1) % n;
	return order[next];
}

// The grid cell (row, column): the owned weapon there, or -1 (client.dll this+0x164).
int CHudTSWeaponBar::CellType(int row, int col) const
{
	if (row < 0 || row >= H9ST_BAR_ROWS || col < 0 || col > 10)
		return -1;
	for (int t = 0; t < TSW_COUNT_LOCAL && t < TSW_COUNT; t++)
	{
		if (m_iClip[t] >= 0 && RowOf(t) == row && ColumnOf(t) == col)
			return t;
	}
	if (row == SHIELD_ROW && col == SHIELD_COL && H9StHud_ShieldHave())
		return H9ST_BAR_SHIELD;
	return -1;
}

// Point the cursor (this+0x740 row, +0x744 column) at weapon t's cell.
void CHudTSWeaponBar::SetCursor(int t)
{
	m_selType = t;
	if (t >= 0 && t < TSW_COUNT_LOCAL)
	{
		m_selRow = RowOf(t);
		m_selCol = ColumnOf(t);
	}
	else if (t == H9ST_BAR_SHIELD)
	{
		m_selRow = SHIELD_ROW;
		m_selCol = SHIELD_COL;
	}
}

// Open the select menu, seeding the cursor from the active weapon (FUN_1004f500 this+0x73c/0x740).
void CHudTSWeaponBar::OpenSelect()
{
	if (!m_selecting)
	{
		m_selecting = true;
		SetCursor(g_iTSActiveWeapon);
	}
	m_selTime = gHUD.m_flTime;
}

// invnext/invprev: open the menu + move the cursor to the next/prev owned weapon (no commit yet —
// the original's hud_fastswitch-0 model; FIRE commits).
void CHudTSWeaponBar::Step(bool fNext)
{
	if (gHUD.m_fPlayerDead)
		return; // no weapon select while dead/spectating (the buy menu owns the screen)
	OpenSelect();
	int t = FindOwned(m_selType, fNext, -1);
	if (t >= 0)
		SetCursor(t);
}

// slot1..slot10 once no text menu took the key (client.dll 0x1004f220; the menu test is in ammo.cpp).
// The buy menu, when up, gets the slot at its current level. Then, alive and not spectating:
// - near a bomb (any Wires byte set), slots 1..3 send "cutwire_<slot - 1>";
// - slot 10 sends "weapon_0" (kung fu) and puts the cursor at (0, 0) unless the select is open, and
//   closes it;
// - slots 1..5 with hud_fastswitch 0 open the select at that column: the same column again moves
//   the cursor down to the next owned row (rows 1..16, wrapping to 1), a new column starts from its
//   first owned row (row 1 when it has none); FIRE then commits (Think);
// - slots 1..5 with hud_fastswitch on send "weapon_<type>" for the column's next owned row after the
//   cursor's (rows 0..16, wrapping), at once, and close the select; the cursor's column stays;
// - slots 6..9 do nothing.
// On an adventure map whose server sends MSSlots, columns 1..4 are the character's primary, special, heavy and melee
// slots (ColumnOf), so the keys pick them; kung fu is the melee key's with no melee weapon.
void CHudTSWeaponBar::SelectSlot(int slot)
{
	if (gHUD.m_TSBuyMenu.IsUp())
	{
		gHUD.m_TSBuyMenu.HandleSlot(slot);
		return;
	}
	if (TSHud_PlayerPartsHidden()) // 0x1004c250 dead for the HUD, 0x1004c280 spectating
		return;

	char cmd[32];
	if (m_wires[0] != 0 || m_wires[1] != 0 || m_wires[2] != 0)
	{
		if (slot > 0 && slot < 4)
		{
			sprintf(cmd, "cutwire_%i", slot - 1);
			ServerCmd(cmd);
		}
		return;
	}

	if (slot == 10)
	{
		if (!m_selecting)
		{
			ServerCmd("weapon_0");
			m_selRow = 0;
			m_selCol = 0;
			m_selType = CellType(0, 0);
		}
		m_selecting = false;
		return;
	}
	if (slot >= 6)
		return;

	if (CVAR_GET_FLOAT("hud_fastswitch") == 0.0f)
	{
		if (!m_selecting)
			m_selecting = true;
		m_selTime = gHUD.m_flTime;
		if (slot == m_selCol)
		{
			bool found = false;
			int row = m_selRow + 1;
			if (row >= H9ST_BAR_ROWS)
				row = 1;
			for (; row < H9ST_BAR_ROWS && !found; row++)
			{
				if (CellType(row, m_selCol) != -1)
				{
					m_selRow = row;
					found = true;
				}
			}
			if (!found)
			{
				m_selRow = 1;
				if (CellType(1, slot) == -1)
				{
					while (m_selRow < H9ST_BAR_ROWS)
					{
						m_selRow++;
						if (CellType(m_selRow, slot) != -1)
							break;
					}
				}
			}
		}
		else
		{
			m_selRow = 0;
			if (CellType(0, slot) == -1)
			{
				bool found = false;
				while (!found && ++m_selRow < H9ST_BAR_ROWS)
					found = CellType(m_selRow, slot) != -1;
				if (!found)
					m_selRow = 1;
			}
		}
		m_selCol = slot;
		m_selType = CellType(m_selRow, m_selCol);
		return;
	}

	int row = m_selRow + 1;
	if (row >= H9ST_BAR_ROWS)
		row = 0;
	m_selRow = row;
	do
	{
		const int at = CellType(row, slot);
		if (at != -1 && at != H9ST_BAR_SHIELD) // at once and with no look: the keys walk the weapons, the wheel reaches the shield
			break;
		if (++row >= H9ST_BAR_ROWS)
			row = 0;
	} while (m_selRow != row);
	m_selRow = row;
	const int t = CellType(row, slot);
	if (t >= 0 && t < TSW_COUNT)
	{
		sprintf(cmd, "weapon_%i", t);
		ServerCmd(cmd);
	}
	m_selType = t;
	m_selecting = false;
}

// FIRE: commit the highlighted weapon to the server via `weapon_<N>` (-> CTSGun holster->deploy
// with the draw anim, server side), then close. Re-selecting the active weapon just closes.
void CHudTSWeaponBar::Commit()
{
	// client.dll's think (0x1004d2b6) sends weapon_<type> for the cursor's cell whenever it holds a
	// weapon, the one already in hand included.
	if (m_selType == H9ST_BAR_SHIELD)
		ServerCmd("st_shield\n");
	else if (m_selType >= 0)
	{
		char cmd[24];
		sprintf(cmd, "weapon_%d\n", m_selType);
		ServerCmd(cmd);
		// (no weapon-switch sound — the original plays none on commit; this was fabricated)
	}
	CloseSelect();
}

void CHudTSWeaponBar::CloseSelect()
{
	m_selecting = false;
}

bool CHudTSWeaponBar::Draw(float flTime)
{
	Icons();
	// client.dll's weapon bar Draw (0x1004d3f0) draws the bar after the laser dot, only while nohud is 0
	// and the player is neither dead for the HUD nor spectating; with the select open (and no demo
	// playing) in full, else passively.
	if (gHUD.m_iHideHUDDisplay & (HIDEHUD_WEAPONS | HIDEHUD_ALL))
		return true;
	if (TSHud_NoHud() || TSHud_PlayerPartsHidden())
	{
		if (H9StHud_Parts()) // Strategy: a death shuts the open bar, so he does not respawn into it
			CloseSelect();
		return true;
	}
	// Alive and playing with the buy menu up anywhere but its change team level, the weapon bar Draw
	// closes it (0x1004d42f). A menu a buy window put up (h9_buywindow.cpp) stays while the window is open, and has the top of the
	// screen: the bar is not drawn over its loadout columns.
	if (gHUD.m_TSBuyMenu.IsUp() && !gHUD.m_TSBuyMenu.AtChangeTeam())
	{
		if (H9BuyWindow_KeepsMenu())
			return true;
		gHUD.m_TSBuyMenu.Close();
	}
	if (H9StHud_Parts())
	{
		// Strategy's bar (previews ui_v2\\19b) while the select is open, else the row of what he carries (cl_showequipment)
		// a ghost stands: a click places it, so the bar and its hints go. A kit in his hands has its ghost out all the time he holds it
		// (st_build): there the bar stays, or he could never pick another weapon, and its click picks (Think takes it) and places nothing
		if (H9StNote_Live(2) && !TS_IsPlacedKit(g_iTSActiveWeapon))
			CloseSelect();
		if (m_selecting && 0 == gEngfuncs.pDemoAPI->IsPlayingback())
			DrawStrategyBar(0);
		else if (const int level = ShowEquipment())
			DrawStrategyBar(level);
		return true;
	}
	DrawBar(!m_selecting || 0 != gEngfuncs.pDemoAPI->IsPlayingback());
	return true;
}

// cl_showequipment while it is 1, 2 or 3, else 0: the shut bar draws nothing
int CHudTSWeaponBar::ShowEquipment() const
{
	static cvar_t* s_showequip = nullptr;
	if (s_showequip == nullptr)
		s_showequip = gEngfuncs.pfnGetCvarPointer("cl_showequipment");
	const int mode = s_showequip != nullptr ? (int)s_showequip->value : 1;
	return mode >= 1 && mode <= 3 ? mode : 0;
}

// The grid's owned weapons column by column in row order, and where the cursor is among them, for Strategy's bar.
// level: 0 the open bar, else the shut one's cl_showequipment.
void CHudTSWeaponBar::DrawStrategyBar(int level)
{
	static H9StBarCell cells[5][H9ST_BAR_ROWS];
	int counts[5] = {}, selRow = -1;
	for (int col = 1; col <= 5; col++)
	{
		for (int row = 0; row < H9ST_BAR_ROWS; row++)
		{
			const int t = CellType(row, col);
			if (t < 0)
				continue;
			if (col == m_selCol && row == m_selRow)
				selRow = counts[col - 1];
			if (t == H9ST_BAR_SHIELD)
			{
				cells[col - 1][counts[col - 1]++] = {t, 0, 0};
				continue;
			}
			const int cal = get_weapon_info((tsweapon_t)t)->iCaliber;
			const int reserve = t == g_iTSActiveWeapon ? gHUD.m_TSAmmo.Reserve() : (cal > 0 && cal < TS_NUM_CALIBERS ? s_iReserve[cal] : -1);
			cells[col - 1][counts[col - 1]++] = {t, m_iClip[t], reserve};
		}
	}
	if (level > 0)
		H9StHud_Carried(cells, counts, g_iTSActiveWeapon, m_hIcon, level);
	else
		H9StHud_Bar(cells, counts, m_selCol - 1, selRow, g_iTSActiveWeapon, m_hIcon);
}

// client.dll 0x1004e030. Passively the bar draws only for cl_showequipment 1, 2 or 3, every colour
// scaled by 0.25, 0.5 or 1. Five 128 wide columns at x = column * 128 - 120. With the select open each
// column has a 128 x 20 header at y 8 (alpha 100 on the cursor's column, 50 elsewhere) and its number
// two digits wide, in the HUD colour scaled by 200/255 on the cursor's column and 100/255 elsewhere.
// Below, from y 28 in steps of 48, the owned weapons in grid row order: the icon in the HUD colour,
// (195, 45, 45) with an empty clip, scaled by 255/255 for the cursor's cell and 100/255 for the rest;
// right of it a 5 wide gauge of the clip against the clip size (the carry cap for the knives and the
// M61), alpha 100 filled and 50 empty, none for kung fu, the katana and the flag. The cursor's cell
// also shows the weapon's name and its count ("%d" for the knives and the M61, "%d/%d" with the clip
// size for the guns) to the right of the column. Passively nothing marks a cursor and kung fu is left
// out.
void CHudTSWeaponBar::DrawBar(bool passive)
{
	float scale = 1.0f;
	if (passive)
	{
		static cvar_t* s_showequip = nullptr;
		if (s_showequip == nullptr)
			s_showequip = gEngfuncs.pfnGetCvarPointer("cl_showequipment");
		switch (s_showequip != nullptr ? (int)s_showequip->value : 1)
		{
		case 1: scale = 0.25f; break;
		case 2: scale = 0.5f; break;
		case 3: scale = 1.0f; break;
		default: return;
		}
	}
	auto scaled = [](int& r, int& g, int& b, int a) { // ScaleColors (0x10021c60): x a x (float)(1/255)
		const double k = (double)a * (double)(1.0f / 255.0f);
		r = (int)(r * k);
		g = (int)(g * k);
		b = (int)(b * k);
	};

	for (int col = 1; col <= 5; col++)
	{
		int r, g, b;
		TSHud_Color(r, g, b);
		const int x = col * 0x80 - 0x78 + H9ArpRadar_BarShift();
		if (!passive)
		{
			const bool hlCol = col == m_selCol;
			FillRGBA(x, 8, 0x80, 0x14, (int)(r * scale), (int)(g * scale), (int)(b * scale), hlCol ? 100 : 50);
			scaled(r, g, b, hlCol ? 200 : 100);
			TSHud_DrawNumber(x, 8, TSHN_2DIGITS, col, (int)(r * scale), (int)(g * scale), (int)(b * scale));
		}

		int y = 0x1c;
		for (int row = 0; row < H9ST_BAR_ROWS; row++)
		{
			const int t = CellType(row, col);
			if (t < 0)
				continue;
			bool hl = false;
			if (passive)
			{
				if (t == 0)
				{
					y += 0x30;
					continue;
				}
			}
			else if (row == m_selRow && col == m_selCol)
			{
				hl = true;
				const s_weapon_info* wi = get_weapon_info((tsweapon_t)t);
				TSHud_Color(r, g, b);
				scaled(r, g, b, 200);
				const int tr = (int)(r * scale), tg = (int)(g * scale), tb = (int)(b * scale);
				TSHud_DrawString(x + 0x80, y, ScreenWidth, wi->pszName, tr, tg, tb);
				char buf[32];
				buf[0] = '\0';
				if (t == 25 || t == 35 || t == 24) // knife, seal knife, M61
					sprintf(buf, "%d", m_iClip[t]);
				else if (t != 34 && t != 0 && t != 29) // not the katana, kung fu, the flag
					sprintf(buf, "%d/%d", m_iClip[t], wi->iClip);
				if (buf[0] != '\0')
					TSHud_DrawString(x + 0x80, y + 0x10, ScreenWidth, buf, tr, tg, tb);
			}

			if (m_iClip[t] <= 0)
			{
				r = 0xc3;
				g = 0x2d;
				b = 0x2d;
			}
			else
				TSHud_Color(r, g, b);
			scaled(r, g, b, hl ? 255 : 100);
			const int ir = (int)(r * scale), ig = (int)(g * scale), ib = (int)(b * scale);
			if (m_hIcon[t] != 0) // the flag has no icon (client.dll sets handle 0, which draws nothing)
			{
				SPR_Set(m_hIcon[t], ir, ig, ib);
				SPR_DrawAdditive(0, x, y, nullptr);
			}

			if (t != 34 && t != 0 && t != 29)
			{
				const s_weapon_info* wi = get_weapon_info((tsweapon_t)t);
				const float have = (float)m_iClip[t];
				const float full = (float)(wi->iStackable != 0 ? wi->iPellets : wi->iClip);
				int h = full != 0.0f ? (int)(have * 44.0f / full) : 0;
				if (h < 0)
					h = 0;
				if (full > 0.0f)
					FillRGBA(x + 0x7b, y - h + 0x2e, 5, h, ir, ig, ib, 100);
				if (have < full)
					FillRGBA(x + 0x7b, y + 2, 5, 0x2c - h, ir, ig, ib, 0x32);
			}
			y += 0x30;
		}
	}
}

// Where the bar's drawing ends, for what stands under it (h9_arphud.cpp): the y just below the lowest cell of the columns that touch
// x0 to x1, 0 when the bar draws nothing now. The tests are those of Draw: nothing with the weapons HUD hidden, with nohud, while dead
// or spectating, or with a buy window's menu up; and passively (the select shut) nothing unless cl_showequipment is 1, 2 or 3. A
// column holds a 0x30 cell from y 0x1c for each cell DrawBar finds in it (CellType), kung fu's included although the passive bar
// leaves its picture out (DrawBar still gives it its place in the stack), so the answer is the same with the select open and shut,
// and what stands under the bar does not jump when it opens. With the select open every column has its header (y 8 to 0x1c) whatever
// it holds, and the cursor's name and count are in the rows of its own column.
int CHudTSWeaponBar::DrawnBottom(int x0, int x1) const
{
	if (gHUD.m_iHideHUDDisplay & (HIDEHUD_WEAPONS | HIDEHUD_ALL))
		return 0;
	if (TSHud_NoHud() || TSHud_PlayerPartsHidden())
		return 0;
	if (gHUD.m_TSBuyMenu.IsUp() && !gHUD.m_TSBuyMenu.AtChangeTeam() && H9BuyWindow_KeepsMenu())
		return 0;
	if (H9StHud_Parts())
		return 0; // Strategy's bar opens at the bottom of the screen
	const bool passive = !m_selecting || 0 != gEngfuncs.pDemoAPI->IsPlayingback();
	if (passive)
	{
		static cvar_t* s_showequip = nullptr;
		if (s_showequip == nullptr)
			s_showequip = gEngfuncs.pfnGetCvarPointer("cl_showequipment");
		const int mode = s_showequip != nullptr ? (int)s_showequip->value : 1;
		if (mode < 1 || mode > 3)
			return 0;
	}

	int bottom = 0;
	for (int col = 1; col <= 5; col++)
	{
		const int x = col * 0x80 - 0x78 + H9ArpRadar_BarShift();
		if (x + 0x80 <= x0 || x >= x1)
			continue;
		if (!passive && bottom < 0x1c)
			bottom = 0x1c;
		int cells = 0;
		for (int row = 0; row < H9ST_BAR_ROWS; row++)
		{
			if (CellType(row, col) >= 0)
				cells++;
		}
		if (cells > 0 && bottom < 0x1c + 0x30 * cells)
			bottom = 0x1c + 0x30 * cells;
	}
	return bottom;
}
