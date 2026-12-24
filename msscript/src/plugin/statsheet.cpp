// msscript: Classic's character sheet (its P key, client/MasterSword/vgui_Stats.cpp) as an H9 VGUI panel.
//
// H9's client draws panels a server builds (HAVOC 9's docs/H9_VGUI.txt, its include h9_vgui.inc): one user message,
// H9Vgui, that any plugin registers by name and the engine gives the same id. This file speaks it from C++ as the
// include's stocks do from Pawn, so no AMX Mod X plugin stands between. What Classic's panel shows: the name, race
// and title, gold and player kills, the natural stats, the skills, and one skill's sub-skills with their experience
// (Classic picks it with PGUP/PGDN; the server cannot read those keys, so the first nine skills are buttons on the
// number keys, and 0 goes on to the next skill, the only way to the ones past nine; the client gives the keys to the
// newest panel that has one, the weapons' again once it closes). Passive, as the client keeps every panel: no
// cursor. ESC closes it (the client tells us), and so does ts_stats again (bind p ts_stats).
// The skills are those a TS player trains (SkillIsShown): the guns, then melee with Martial Arts; Classic's others
// stay in the character, unseen.
// A game that draws no H9 VGUI gets the text sheet (ShowStats, plugin.cpp).
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "Stats/Stats.h"
#include "Stats/statdefs.h"
#include "h9vgui.h" // the protocol (h9_vgui.inc)
#include "h9_uinfo.h" // _h9look
#include "../character/classes.h"
#include "../character/rolls.h"

CBaseEntity *MSHost_Entity(int idx);
long double GetExpNeeded(int StatValue);
bool MSCharWin_Answer(CBasePlayer *pPlayer, int Ctl, const char *pszValue);

#define SHEET_ID "ms.stats"
#define CHARWIN_ID "ms.char" // the character window's (charwindow.cpp): its answers come here too
#define SHEET_W 288 // virtual units (1/480 of the screen's height): 45% of a 4:3 screen's width, the most a passive panel may take
#define SHEET_H 268

// The skills shown, in the sheet's order: the guns (the first SHEET_GUNS), then melee, each a weapon skill of three parts
// (STATPROP_TOTAL), so the details need no more lines than that; last Crafting, which has one
static const int s_SheetOrder[] = {SKILL_SIDEARMS, SKILL_PRIMARIES, SKILL_SPECIALS, SKILL_HEAVY, SKILL_ENERGY,
	SKILL_MARTIALARTS, SKILL_SWORDSMANSHIP, SKILL_SMALLARMS, SKILL_BLUNTARMS, SKILL_AXEHANDLING, SKILL_POLEARMS, SKILL_CRAFTING};
#define SHEET_SKILLS (int)(sizeof(s_SheetOrder) / sizeof(s_SheetOrder[0]))
#define SHEET_GUNS 5
#define SHEET_KEYED 9 // keys 1-9; the 0 key (10) is the next skill's
#define SHEET_SUBS STATPROP_TOTAL

// The controls, by number
enum
{
	C_TITLE = 1,
	C_LEVEL,
	C_GOLD,
	C_KILLS,
	C_NATHEAD,
	C_NAT,						   // NATURAL_MAX_STATS of them
	C_GUNHEAD = C_NAT + 6,
	C_MELEEHEAD,
	C_SKILL,					   // one button a shown skill, the first nine on keys 1-9
	C_NEXT = C_SKILL + SHEET_SKILLS, // key 0: the next skill
	C_DETAILHEAD,
	C_SUB,						   // the chosen skill's sub-skills: a line each
	C_SUBBAR = C_SUB + SHEET_SUBS, // and a bar each
	C_HINT = C_SUBBAR + SHEET_SUBS, // the bottom line: how to change character
	C_LAST = C_HINT,
};

struct sheet_t
{
	bool Open;
	int Skill; // the chosen one, an index into s_Skills
	float NextRefresh;
	char Text[H9V_MAX_CTRLS + 1][128]; // what the client has, so a refresh sends only what changed
	int Value[H9V_MAX_CTRLS + 1];
	int Visible[H9V_MAX_CTRLS + 1];
	int Colour[H9V_MAX_CTRLS + 1];
	float CmdTime;
	int CmdCount;
};
static sheet_t s_Sheet[MAXPLAYERS + 1];
static int s_Msg = 0;
static int s_Skills[SHEET_SKILLS]; // the shown skills, in the sheet's order (statdefs.h numbers less SKILL_FIRSTSKILL)
static int s_SkillCount = 0;

static const int SELECTED_COLOUR = (255 << 24) | (255 << 16) | (220 << 8) | 150; // a, r, g, b: Classic's selected text, gold

// At each map's start, while the engine takes registrations: the same id as every AMX Mod X plugin's H9Vgui
void MSSheet_MapStart()
{
	s_Msg = REG_USER_MSG("H9Vgui", -1);
	memset(s_Sheet, 0, sizeof(s_Sheet)); // the client closes every server panel at a map change
	s_SkillCount = 0;
	for (int i = 0; i < SHEET_SKILLS; i++)
		if (SkillIsListed(s_SheetOrder[i]))
			s_Skills[s_SkillCount++] = s_SheetOrder[i] - SKILL_FIRSTSKILL;
}

static CBasePlayer *SheetPlayer(int idx)
{
	if (idx < 1 || idx > gpGlobals->maxClients || idx > MAXPLAYERS)
		return NULL;
	CBaseEntity *pEnt = MSHost_Entity(idx);
	return (pEnt && pEnt->IsPlayer()) ? (CBasePlayer *)pEnt : NULL;
}

// Whether this player's game draws H9 VGUI, as h9vgui_supported(): _h9vgui in the userinfo, not a bot, h9_vgui not 0
bool MSProbe_Bots(); // monprobe.cpp: a test, where a bot that says _h9vgui is sent the windows
bool MSSheet_Supported(edict_t *pEdict)
{
	if (s_Msg <= 0 || !pEdict || (FBitSet(pEdict->v.flags, FL_FAKECLIENT) && !MSProbe_Bots()))
		return false;
	cvar_t *pSwitch = CVAR_GET_POINTER("h9_vgui"); // registered by the first AMX Mod X plugin that speaks it
	if (pSwitch && !pSwitch->value)
		return false;
	char *pInfo = g_engfuncs.pfnGetInfoKeyBuffer(pEdict);
	const char *pszProtocol = pInfo ? g_engfuncs.pfnInfoKeyValue(pInfo, "_h9vgui") : "";
	return pszProtocol && atoi(pszProtocol) >= 1;
}

bool MSNote_Quiet(edict_t *pEdict)
{
	if (!MSSheet_Supported(pEdict))
		return false;
	const char *pszLook = H9UInfo_Get(g_engfuncs.pfnGetInfoKeyBuffer(pEdict), "_h9look");
	return pszLook && atoi(pszLook) == 1;
}

void MSVgui_Begin(edict_t *pEdict, int Op, const char *pszId)
{
	MESSAGE_BEGIN(MSG_ONE, s_Msg, NULL, pEdict);
	WRITE_BYTE(Op);
	WRITE_STRING(pszId);
}
bool MSVgui_NoticeBar(edict_t *pEdict, const char *pszSlot, const char *pszText, int Permille, float Hold, int y, int Colour)
{
	if (!MSSheet_Supported(pEdict))
		return false;
	MSVgui_Begin(pEdict, 20, pszSlot); // H9V_OP_NOTICE
	WRITE_BYTE(3);					   // H9V_NOTICE_BAR
	WRITE_BYTE(y >= 380 ? 4 : 1);	   // H9V_C, H9V_T
	WRITE_SHORT(y);
	WRITE_BYTE((Colour >> 16) & 255);
	WRITE_BYTE((Colour >> 8) & 255);
	WRITE_BYTE(Colour & 255);
	WRITE_BYTE(max(0, min((int)(Hold * 10), 250)));
	WRITE_BYTE(2); // tenths of a second it fades
	WRITE_SHORT(max(0, min(Permille, 1000)));
	WRITE_STRING(pszText);
	MESSAGE_END();
	return true;
}
bool MSVgui_Notice(edict_t *pEdict, const char *pszSlot, int Style, const char *pszText, float Hold, float Fade, int Colour, int y)
{
	if (!MSSheet_Supported(pEdict))
		return false;
	char Cut[160];
	strncpy(Cut, pszText ? pszText : "", sizeof(Cut) - 1);
	Cut[sizeof(Cut) - 1] = 0;
	MSVgui_Begin(pEdict, 20, pszSlot); // H9V_OP_NOTICE
	WRITE_BYTE(Style);
	WRITE_BYTE(y >= 380 ? 4 : 1); // H9V_C, H9V_T
	WRITE_SHORT(y);
	WRITE_BYTE((Colour >> 16) & 255);
	WRITE_BYTE((Colour >> 8) & 255);
	WRITE_BYTE(Colour & 255);
	WRITE_BYTE(max(0, min((int)(Hold * 10), 250)));
	WRITE_BYTE(max(0, min((int)(Fade * 10), 250)));
	WRITE_SHORT(-1);
	WRITE_STRING(Cut);
	MESSAGE_END();
	return true;
}
bool MSNote_Banner(edict_t *pEdict, const char *pszSlot, const char *pszText, int Colour, float Hold, int y)
{
	if (!pszText || !MSSheet_Supported(pEdict))
		return false;
	char Line[160];
	int n = 0;
	for (const char *p = pszText; *p && n < (int)sizeof(Line) - 4; p++)
	{
		if (*p == '\n' || *p == '\r')
		{
			if (!p[1] || (p[1] == '\n' && !p[2]))
				break; // a line break at the end is no dash
			if (n && Line[n - 1] != ' ')
			{
				Line[n++] = ' ';
				Line[n++] = '-';
				Line[n++] = ' ';
			}
			continue;
		}
		Line[n++] = *p;
	}
	Line[n] = 0;
	return MSVgui_Notice(pEdict, pszSlot, 1, Line, Hold, 0.5f, Colour, y); // H9V_NOTICE_BANNER
}
void MSNote_Center(edict_t *pEdict, const char *pszText)
{
	if (!MSNote_Banner(pEdict, "ms.say", pszText, 0xEBEBEB, 3.0f, 300))
		CLIENT_PRINTF(pEdict, print_center, pszText);
}
static void Begin(edict_t *pEdict, int Op, const char *pszId) { MSVgui_Begin(pEdict, Op, pszId); }

static void Ctrl(edict_t *pEdict, int Ctl, int Type, int x, int y, int w, int h, int Font, int Align, int Key, const char *pszText, bool Hidden, int Colour)
{
	MSVgui_Ctrl(pEdict, SHEET_ID, Ctl, Type, x, y, w, h, Font, Align, Key, pszText, Hidden, Colour);
}
void MSVgui_Ctrl(edict_t *pEdict, const char *pszId, int Ctl, int Type, int x, int y, int w, int h, int Font, int Align, int Key, const char *pszText, bool Hidden, int Colour)
{
	Begin(pEdict, H9V_OP_CTRL, pszId);
	WRITE_BYTE(Ctl);
	WRITE_BYTE(Type);
	WRITE_BYTE(H9V_TL);
	WRITE_SHORT(x);
	WRITE_SHORT(y);
	WRITE_SHORT(w);
	WRITE_SHORT(h);
	WRITE_BYTE(Font);
	WRITE_BYTE(Align);
	WRITE_BYTE((Colour >> 16) & 255);
	WRITE_BYTE((Colour >> 8) & 255);
	WRITE_BYTE(Colour & 255);
	WRITE_BYTE((Colour >> 24) & 255); // 0: the scheme's colour
	WRITE_BYTE(Hidden ? 1 : 0);
	WRITE_BYTE(Key);
	WRITE_STRING(pszText);
	MESSAGE_END();
}

// What each control should say now
struct sheetview_t
{
	char Text[H9V_MAX_CTRLS + 1][128];
	int Value[H9V_MAX_CTRLS + 1];
	int Visible[H9V_MAX_CTRLS + 1];
	int Colour[H9V_MAX_CTRLS + 1];
};
static void View(CBasePlayer *pPlayer, sheet_t &Sheet, sheetview_t &v)
{
	memset(&v, 0, sizeof(v));
	for (int c = 1; c <= C_LAST; c++)
		v.Visible[c] = 1;
	_snprintf(v.Text[C_TITLE], 127, "%s, %s %s", STRING(pPlayer->pev->netname), pPlayer->m_Race, pPlayer->GetTitle());
	int Class = MSClass_Of(pPlayer);
	_snprintf(v.Text[C_LEVEL], 127, "Level %d%s%s, Power %d", pPlayer->SkillAvg(), Class >= 0 ? " " : "", Class >= 0 ? g_MSClasses[Class].Name : "", MSRoll_Power(pPlayer)); // power: the gear carried (rolls.cpp)
	strcpy(v.Text[C_HINT], "Type ts_character to choose or make a character");
	_snprintf(v.Text[C_GOLD], 127, "Credits: %d", (int)pPlayer->m_Gold);
	_snprintf(v.Text[C_KILLS], 127, "Player Kills: %d", (int)pPlayer->m_PlayersKilled);
	strcpy(v.Text[C_NATHEAD], "Stats");
	for (int i = 0; i < NATURAL_MAX_STATS && i < 6; i++)
		_snprintf(v.Text[C_NAT + i], 127, "%s: %d", NatStatList[i].Name, pPlayer->GetNatStat(i));
	strcpy(v.Text[C_GUNHEAD], "Guns");
	strcpy(v.Text[C_MELEEHEAD], "Melee");
	strcpy(v.Text[C_NEXT], "Next skill");
	for (int i = 0; i < SHEET_SKILLS; i++)
	{
		if (i >= s_SkillCount)
		{
			v.Visible[C_SKILL + i] = 0;
			continue;
		}
		_snprintf(v.Text[C_SKILL + i], 127, "%s: %d", SkillStatList[s_Skills[i]].Name, pPlayer->GetSkillStat(SKILL_FIRSTSKILL + s_Skills[i]));
		v.Colour[C_SKILL + i] = i == Sheet.Skill ? SELECTED_COLOUR : 0;
	}

	// The chosen skill's sub-skills, as Classic's info box: value, percent, experience left
	int Skill = SKILL_FIRSTSKILL + s_Skills[max(0, min(Sheet.Skill, s_SkillCount - 1))];
	CStat *pStat = pPlayer->FindStat(Skill);
	strncpy(v.Text[C_DETAILHEAD], GetSkillName(Skill), 127);
	for (int r = 0; r < SHEET_SUBS; r++)
	{
		if (!pStat || r >= pStat->m_SubStats.size())
		{
			v.Visible[C_SUB + r] = v.Visible[C_SUBBAR + r] = 0;
			continue;
		}
		CSubStat &Sub = pStat->m_SubStats[r];
		double Needed = (double)GetExpNeeded(Sub.Value);
		double Fraction = (Sub.Value > 0 && Needed > 0) ? Sub.Exp / Needed : 0;
		Fraction = max(0.0, min(1.0, Fraction));
		_snprintf(v.Text[C_SUB + r], 127, "%s: %d  (%.1f%%, %d left)", GetSubSkillName(Skill, r), (int)Sub.Value, Fraction * 100, (int)ceil(max(0.0, Needed - Sub.Exp)));
		v.Value[C_SUBBAR + r] = (int)(Fraction * 1000);
	}
}

static void Build(CBasePlayer *pPlayer, sheet_t &Sheet)
{
	edict_t *pEdict = pPlayer->edict();
	sheetview_t v;
	View(pPlayer, Sheet, v);

	Begin(pEdict, H9V_OP_PANEL, SHEET_ID);
	WRITE_BYTE(2); // passive, and kept over a death (H9V_KEEP): the client would close it untold, and P would then take two presses
	WRITE_BYTE(MSHost_Mode() == MSMODE_RP ? 6 : H9V_L); // a roleplay map: the bottom left (H9V_BL), clear of Apollo RP's panel at the top left
	WRITE_SHORT(0);
	WRITE_SHORT(0);
	WRITE_SHORT(SHEET_W);
	WRITE_SHORT(SHEET_H);
	WRITE_STRING("#panel");
	WRITE_BYTE(0);
	MESSAGE_END();

	// Two columns, then the chosen skill under both (a row 11 units)
	const int LeftW = 118, RightX = 124, RightW = 134, FullW = 258;
	Ctrl(pEdict, C_TITLE, H9V_LABEL, 0, 0, FullW, 14, H9V_FONT_TITLE, 0, 0, v.Text[C_TITLE], false, 0);
	Ctrl(pEdict, C_LEVEL, H9V_LABEL, 0, 17, LeftW, 11, H9V_FONT_TEXT, 0, 0, v.Text[C_LEVEL], false, 0);
	Ctrl(pEdict, C_GOLD, H9V_LABEL, 0, 28, LeftW, 11, H9V_FONT_TEXT, 0, 0, v.Text[C_GOLD], false, 0);
	Ctrl(pEdict, C_KILLS, H9V_LABEL, 0, 39, LeftW, 11, H9V_FONT_TEXT, 0, 0, v.Text[C_KILLS], false, 0);
	Ctrl(pEdict, C_NATHEAD, H9V_LABEL, 0, 55, LeftW, 11, H9V_FONT_TITLE, 0, 0, v.Text[C_NATHEAD], false, 0);
	for (int i = 0; i < 6; i++)
		Ctrl(pEdict, C_NAT + i, H9V_LABEL, 0, 67 + i * 11, LeftW, 11, H9V_FONT_TEXT, 0, 0, v.Text[C_NAT + i], false, 0);
	// The guns' heading, five rows, the melee heading under them, its rows; the next-skill button level with the last
	Ctrl(pEdict, C_GUNHEAD, H9V_LABEL, RightX, 17, RightW, 11, H9V_FONT_TITLE, 0, 0, v.Text[C_GUNHEAD], false, 0);
	Ctrl(pEdict, C_MELEEHEAD, H9V_LABEL, RightX, 29 + SHEET_GUNS * 12 + 2, RightW, 11, H9V_FONT_TITLE, 0, 0, v.Text[C_MELEEHEAD], false, 0);
	int y = 29;
	for (int i = 0; i < SHEET_SKILLS; i++, y += 12)
	{
		if (i == SHEET_GUNS)
			y += 14; // the melee heading
		else if (i == SHEET_SKILLS - 1)
			y += 5; // Crafting stands apart
		Ctrl(pEdict, C_SKILL + i, H9V_BUTTON, RightX, y, RightW, 11, H9V_FONT_TEXT, 0, i < SHEET_KEYED ? i + 1 : 0, v.Text[C_SKILL + i], !v.Visible[C_SKILL + i], v.Colour[C_SKILL + i]);
	}
	Ctrl(pEdict, C_NEXT, H9V_BUTTON, 0, y - 12, LeftW, 11, H9V_FONT_TEXT, 0, 10, v.Text[C_NEXT], false, 0);
	y += 4;
	Ctrl(pEdict, C_DETAILHEAD, H9V_LABEL, 0, y, FullW, 12, H9V_FONT_TITLE, 0, 0, v.Text[C_DETAILHEAD], false, 0);
	for (int r = 0; r < SHEET_SUBS; r++)
	{
		Ctrl(pEdict, C_SUB + r, H9V_LABEL, 0, y + 13 + r * 11, 150, 11, H9V_FONT_DETAIL, 0, 0, v.Text[C_SUB + r], !v.Visible[C_SUB + r], 0);
		Ctrl(pEdict, C_SUBBAR + r, H9V_PROGRESS, 154, y + 15 + r * 11, 104, 7, H9V_FONT_TEXT, 0, 0, "", !v.Visible[C_SUBBAR + r], 0);
	}
	Ctrl(pEdict, C_HINT, H9V_LABEL, 0, y + 13 + SHEET_SUBS * 11 + 3, FullW, 11, H9V_FONT_DETAIL, 0, 0, v.Text[C_HINT], false, 0);
	for (int r = 0; r < SHEET_SUBS; r++)
	{
		Begin(pEdict, H9V_OP_SET, SHEET_ID);
		WRITE_BYTE(C_SUBBAR + r);
		WRITE_BYTE(H9V_SET_VALUE);
		WRITE_SHORT(v.Value[C_SUBBAR + r]);
		MESSAGE_END();
	}
	Begin(pEdict, H9V_OP_COMMIT, SHEET_ID);
	MESSAGE_END();

	memcpy(Sheet.Text, v.Text, sizeof(v.Text));
	memcpy(Sheet.Value, v.Value, sizeof(v.Value));
	memcpy(Sheet.Visible, v.Visible, sizeof(v.Visible));
	memcpy(Sheet.Colour, v.Colour, sizeof(v.Colour));
	Sheet.Open = true;
	Sheet.NextRefresh = gpGlobals->time + 1.0f;
}

// Only what changed since the client was last told
static void Refresh(CBasePlayer *pPlayer, sheet_t &Sheet)
{
	edict_t *pEdict = pPlayer->edict();
	sheetview_t v;
	View(pPlayer, Sheet, v);
	for (int c = 1; c <= C_LAST; c++)
	{
		if (strcmp(v.Text[c], Sheet.Text[c]))
		{
			Begin(pEdict, H9V_OP_SET, SHEET_ID);
			WRITE_BYTE(c);
			WRITE_BYTE(H9V_SET_TEXT);
			WRITE_STRING(v.Text[c]);
			MESSAGE_END();
		}
		if (v.Visible[c] != Sheet.Visible[c])
		{
			Begin(pEdict, H9V_OP_SET, SHEET_ID);
			WRITE_BYTE(c);
			WRITE_BYTE(H9V_SET_VISIBLE);
			WRITE_BYTE(v.Visible[c]);
			MESSAGE_END();
		}
		if (v.Value[c] != Sheet.Value[c])
		{
			Begin(pEdict, H9V_OP_SET, SHEET_ID);
			WRITE_BYTE(c);
			WRITE_BYTE(H9V_SET_VALUE);
			WRITE_SHORT(v.Value[c]);
			MESSAGE_END();
		}
		if (v.Colour[c] != Sheet.Colour[c])
		{
			Begin(pEdict, H9V_OP_SET, SHEET_ID);
			WRITE_BYTE(c);
			WRITE_BYTE(H9V_SET_COLOUR);
			WRITE_BYTE((v.Colour[c] >> 16) & 255);
			WRITE_BYTE((v.Colour[c] >> 8) & 255);
			WRITE_BYTE(v.Colour[c] & 255);
			WRITE_BYTE((v.Colour[c] >> 24) & 255);
			MESSAGE_END();
		}
	}
	memcpy(Sheet.Text, v.Text, sizeof(v.Text));
	memcpy(Sheet.Value, v.Value, sizeof(v.Value));
	memcpy(Sheet.Visible, v.Visible, sizeof(v.Visible));
	memcpy(Sheet.Colour, v.Colour, sizeof(v.Colour));
	Sheet.NextRefresh = gpGlobals->time + 1.0f;
}

// ms_stats, /stats: opens the sheet, or closes it when it is open. False: the player's game draws no H9 VGUI
bool MSSheet_Toggle(CBasePlayer *pPlayer)
{
	int idx = pPlayer->entindex();
	if (idx < 1 || idx > MAXPLAYERS || !MSSheet_Supported(pPlayer->edict()))
		return false;
	sheet_t &Sheet = s_Sheet[idx];
	if (Sheet.Open)
	{
		Begin(pPlayer->edict(), H9V_OP_CLOSE, SHEET_ID);
		MESSAGE_END();
		Sheet.Open = false;
	}
	else
		Build(pPlayer, Sheet);
	return true;
}

// The sheet closed by the server (the character window opens where it stands)
void MSSheet_Close(CBasePlayer *pPlayer)
{
	int idx = pPlayer->entindex();
	if (idx < 1 || idx > MAXPLAYERS || !s_Sheet[idx].Open)
		return;
	Begin(pPlayer->edict(), H9V_OP_CLOSE, SHEET_ID);
	MESSAGE_END();
	s_Sheet[idx].Open = false;
}

// "h9vgui <id> <control> <value>": the client's answer. True when it was ours (an ms.* id). Anyone can type one at
// any time, so it is checked against the sheet's own state, and a player's past ten a second are dropped
bool MSSheet_Command(edict_t *pEdict)
{
	if (stricmp(CMD_ARGV(0), "h9vgui") || strnicmp(CMD_ARGV(1), "ms.", 3))
		return false;
	int idx = ENTINDEX(pEdict);
	CBasePlayer *pPlayer = SheetPlayer(idx);
	if (!pPlayer)
		return true;
	sheet_t &Sheet = s_Sheet[idx];
	if (gpGlobals->time - Sheet.CmdTime >= 1.0f || gpGlobals->time < Sheet.CmdTime)
		Sheet.CmdTime = gpGlobals->time, Sheet.CmdCount = 0;
	if (++Sheet.CmdCount > 10)
		return true;
	if (!stricmp(CMD_ARGV(1), CHARWIN_ID))
	{
		MSCharWin_Answer(pPlayer, atoi(CMD_ARGV(2)), CMD_ARGV(3)); // it checks its own state
		return true;
	}
	if (stricmp(CMD_ARGV(1), SHEET_ID) || !Sheet.Open)
		return true;
	int Ctl = atoi(CMD_ARGV(2));
	if (Ctl == 0 && !stricmp(CMD_ARGV(3), "close"))
		Sheet.Open = false; // ESC: the client has closed it already
	else if (Ctl >= C_SKILL && Ctl < C_SKILL + s_SkillCount)
	{
		Sheet.Skill = Ctl - C_SKILL;
		Refresh(pPlayer, Sheet);
	}
	else if (Ctl == C_NEXT && s_SkillCount > 0)
	{
		Sheet.Skill = (Sheet.Skill + 1) % s_SkillCount;
		Refresh(pPlayer, Sheet);
	}
	return true;
}

// Every frame: an open sheet follows the character (experience as it comes) once a second
void MSSheet_Think()
{
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		sheet_t &Sheet = s_Sheet[idx];
		if (!Sheet.Open || gpGlobals->time < Sheet.NextRefresh)
			continue;
		CBasePlayer *pPlayer = SheetPlayer(idx);
		if (!pPlayer || !MSSheet_Supported(pPlayer->edict()))
		{
			Sheet.Open = false;
			continue;
		}
		Refresh(pPlayer, Sheet);
	}
}

void MSSheet_Left(edict_t *pEdict)
{
	int idx = ENTINDEX(pEdict);
	if (idx >= 1 && idx <= MAXPLAYERS)
		memset(&s_Sheet[idx], 0, sizeof(sheet_t));
}
