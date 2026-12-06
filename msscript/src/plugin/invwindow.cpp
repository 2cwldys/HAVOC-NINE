// msscript: H9's inventory window (the I key, cl_h9_inventory) answered on an adventure map, for the character's own
// items (src/character/inventory.cpp). The window is H9's client's; this is the server's half of its protocol, as
// Apollo RP's ARP_Inventory speaks it on roleplay maps (HAVOC 9's docs/ARP_INVENTORY.txt, section 5): the H9Inv
// message out (OPEN, CATALOG, SLOTS, MONEY, DESC, NOTE), the h9inv command in. What it does so far: the cells,
// moving, combining, splitting and tidying them, an item's description, the gold as the window's money, using an
// item (src/plugin/equip.cpp: wielding, wearing, drinking), dropping it (src/plugin/pickups.cpp), and a chest's
// search window beside it (src/plugin/chests.cpp: h9inv s ...). Giving and exchanging items are not on an adventure
// yet; the window says so.
//
// MSInv, msscript's own message beside H9Inv (H9's client: reTS/cl_dll/h9_arpinv_model.h, OnMs; the layouts are
// HAVOC 9's docs/ARP_INVENTORY.txt, section 5, "MSInv"): what H9's window has no place for, rolled gear's tier, rating,
// stats and perks, the worn and wielded markers, the class, level and power in the title, and the name of the item's
// picture. It goes only to a game that says _msinv 1 or more in its userinfo (H9's client from this addition on): an
// older client, which would be dropped by a message it has not hooked, and Apollo RP's server, which never sends it,
// keep the window exactly as before. H9Inv itself is unchanged.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "../character/inventory.h"
#include "../character/rolls.h"
#include "../character/shield.h"
#include "../character/classes.h"
#include "eventlog.h" // MSEventLog_Notice: the player's lines in the event log

CBaseEntity *MSHost_Entity(int idx);
bool MSSheet_Supported(edict_t *pEdict);
bool MSEquip_Use(CBasePlayer *pPlayer, int Cell, msstring &Said);
bool MSPickups_Drop(CBasePlayer *pPlayer, int Cell, int Count, msstring &Why);
void MSChests_Command(CBasePlayer *pPlayer);
void MSChests_Close(CBasePlayer *pPlayer, int Reason);

#define INV_OPEN 1
#define INV_CATALOG 2
#define INV_SLOTS 3
#define INV_MONEY 4
#define INV_DESC 5
#define INV_NOTE 6
#define INV_CLOSE 7
#define INV_PROTOCOL 6 // _h9vgui at least this: the game draws the window (h9_vgui.inc H9VGUI_INV_PROTOCOL)
#define INV_MSG_MAX 188

// MSInv's ops (the header comment)
#define MSINV_PROTOCOL 1 // _msinv at least this: the client reads MSInv
enum
{
	MSI_TIERS = 1, // byte n; n of { byte r, g, b; string name }: the tiers, Worn first (a kind's tier 1 is the first)
	MSI_HEAD,	   // byte level; short power; byte class (255 none); string class name: the title's words
	MSI_KINDS,	   // byte n; n of { short item; byte tier (0 plain); string picture }: beside each CATALOG
	MSI_MARKS,	   // short first cell; byte count; count of { byte flags (1 wielded, 2 worn) }: after each SLOTS
	MSI_DETAIL,	   // short item; byte tier; short rating; byte n; n of { string stat }: a rolled item's, before its DESC
	MSI_PERK,	   // short item; byte index (0, 1); string name; string what it does: after the DETAIL
};
#define MSI_MARK_WIELDED 1
#define MSI_MARK_WORN 2

struct invwindow_t
{
	bool Open;
	bool Known[1024]; // the item numbers this player's window has been sent since it opened
	short Item[MSINV_CELLS], Count[MSINV_CELLS]; // what the window shows, so a change from elsewhere (a gift) is sent
	int Gold;
	float NextCheck;
	float CmdTime;
	int CmdCount;
	// MSInv's, for a game that reads it: the markers and the title as last sent
	unsigned char Marks[MSINV_CELLS];
	int Level, Power, Class;
};
static invwindow_t s_Window[33];
static int s_Msg, s_MsgExt;

void MSInvWindow_MapStart()
{
	s_Msg = REG_USER_MSG("H9Inv", -1);
	s_MsgExt = REG_USER_MSG("MSInv", -1);
	memset(s_Window, 0, sizeof(s_Window)); // the client closes it at a map change
}
void MSInvWindow_Left(edict_t *pEdict)
{
	int idx = ENTINDEX(pEdict);
	if (idx >= 1 && idx <= 32)
		memset(&s_Window[idx], 0, sizeof(invwindow_t));
}

static CBasePlayer *InvPlayer(int idx)
{
	if (idx < 1 || idx > gpGlobals->maxClients || idx > 32)
		return NULL;
	CBaseEntity *pEnt = MSHost_Entity(idx);
	return (pEnt && pEnt->IsPlayer()) ? (CBasePlayer *)pEnt : NULL;
}

// The window is drawn by a game that says _h9vgui 6 or more (and not with cl_h9_vgui 0)
static bool Draws(edict_t *pEdict)
{
	if (s_Msg <= 0 || !MSSheet_Supported(pEdict))
		return false;
	char *pInfo = g_engfuncs.pfnGetInfoKeyBuffer(pEdict);
	const char *psz = pInfo ? g_engfuncs.pfnInfoKeyValue(pInfo, "_h9vgui") : "";
	return psz && atoi(psz) >= INV_PROTOCOL;
}

// The game draws the window and reads MSInv too: it says _msinv 1 or more (never a bot)
static bool Ext(edict_t *pEdict)
{
	if (s_MsgExt <= 0 || !pEdict || FBitSet(pEdict->v.flags, FL_FAKECLIENT) || !Draws(pEdict))
		return false;
	char *pInfo = g_engfuncs.pfnGetInfoKeyBuffer(pEdict);
	const char *psz = pInfo ? g_engfuncs.pfnInfoKeyValue(pInfo, "_msinv") : "";
	return psz && atoi(psz) >= MSINV_PROTOCOL;
}

static void Begin(edict_t *pEdict, int Op)
{
	MESSAGE_BEGIN(MSG_ONE, s_Msg, NULL, pEdict);
	WRITE_BYTE(Op);
}
static void BeginExt(edict_t *pEdict, int Op)
{
	MESSAGE_BEGIN(MSG_ONE, s_MsgExt, NULL, pEdict);
	WRITE_BYTE(Op);
}
// The protocol's strings: no '%' and no '^'
static msstring Clean(const char *psz, size_t Max)
{
	msstring Out;
	for (size_t n = 0; psz && *psz && n < Max; psz++, n++)
	{
		char c[2] = {(*psz == '%' || *psz == '^') ? ' ' : *psz, 0};
		Out += c;
	}
	return Out;
}

static void Note(edict_t *pEdict, const char *pszText, int Level = 1)
{
	Begin(pEdict, INV_NOTE);
	WRITE_BYTE(Level);
	WRITE_STRING(Clean(pszText, 120));
	MESSAGE_END();
}

// A cell's item as the window lists it: what is wielded or worn as its "(equipped)" entry
// (a rolled copy, rolls.h: its own number for the cell, named by its tier: inventory.cpp's MSInv_ShownNumber)
static int ItemNumber(CBasePlayer *pPlayer, int i)
{
	int Number = MSInv_ShownNumber(pPlayer, i);
	return Number < 1024 ? Number : 0;
}

// ---- MSInv's parts

// The cell a rolled entry's number names (inventory.h: MSINV_ROLLED_FIRST + cell, + MSINV_CELLS when equipped), -1 for
// a plain kind's number or a cell that holds no rolled copy now
static int RolledCell(CBasePlayer *pPlayer, int Number)
{
	if (!pPlayer || Number < MSINV_ROLLED_FIRST || Number >= MSINV_ROLLED_FIRST + 2 * MSINV_CELLS)
		return -1;
	int i = (Number - MSINV_ROLLED_FIRST) % MSINV_CELLS;
	return MSRoll_Tier(MSInv_Roll(pPlayer, i)) >= 0 ? i : -1;
}
// The kind an entry is a copy of ("Fine AK47 (equipped)" is a copy of the AK47): its own name names the picture
static const msitemkind_t *BaseKind(const msitemkind_t *pShown)
{
	const msitemkind_t *pBase = pShown ? MSItem_Kind(const_cast<msitemkind_t *>(pShown)->Script) : NULL;
	return pBase ? pBase : pShown;
}
// What a perk does, as rolls.cpp words it (its table is its own): the description of a roll that has that perk alone,
// on a kind that rolls no stat, is "<tier>, rating <n>. <Name>: <what it does>."
static msstring PerkText(const msitemkind_t *pKind, int Perk)
{
	if (!pKind || Perk <= 0 || Perk >= MSPERKS)
		return "";
	msitemkind_t Bare = *pKind;
	Bare.RollStat[0] = Bare.RollStat[1] = Bare.RollStat[2] = 0;
	msroll_t r;
	memset(&r, 0, sizeof(r));
	r.Tier = MSTIER_WORN;
	r.Version = 1;
	r.Perk[0] = Perk;
	msstring Desc = MSRoll_Desc(&Bare, MSRoll_Pack(r));
	msstring Lead = msstring(MSPerk_Name(Perk)) + ": ";
	const char *psz = strstr(Desc.c_str(), Lead.c_str());
	if (!psz)
		return "";
	std::string Text = psz + strlen(Lead.c_str());
	while (!Text.empty() && (Text[Text.size() - 1] == '.' || Text[Text.size() - 1] == ' '))
		Text.erase(Text.size() - 1);
	return Text.c_str();
}
static unsigned char MarksOf(CBasePlayer *pPlayer, int i)
{
	unsigned char Marks = 0;
	if (i < (int)pPlayer->m_Inventory.size() && pPlayer->m_Inventory[i].Count > 0)
	{
		for (int s = 0; s < MSSLOTS; s++)
			if (pPlayer->m_SlotCell[s] == i)
				Marks |= MSI_MARK_WIELDED;
		if (pPlayer->m_WornCell == i)
			Marks |= MSI_MARK_WORN;
	}
	return Marks;
}

static void SendTiers(edict_t *pEdict)
{
	BeginExt(pEdict, MSI_TIERS);
	WRITE_BYTE(MSTIERS);
	for (int t = 0; t < MSTIERS; t++)
	{
		WRITE_BYTE(g_MSTiers[t].R);
		WRITE_BYTE(g_MSTiers[t].G);
		WRITE_BYTE(g_MSTiers[t].B);
		WRITE_STRING(Clean(g_MSTiers[t].Name, 15));
	}
	MESSAGE_END();
}
static void SendHead(CBasePlayer *pPlayer, invwindow_t &Win)
{
	Win.Level = max(0, min(pPlayer->SkillAvg(), 255));
	Win.Power = max(0, min(MSRoll_Power(pPlayer), 32767));
	Win.Class = MSClass_Of(pPlayer);
	BeginExt(pPlayer->edict(), MSI_HEAD);
	WRITE_BYTE(Win.Level);
	WRITE_SHORT(Win.Power);
	WRITE_BYTE(Win.Class >= 0 && Win.Class < MSCLASSES ? Win.Class : 255);
	WRITE_STRING(Win.Class >= 0 && Win.Class < MSCLASSES ? Clean(g_MSClasses[Win.Class].Name, 32) : msstring(""));
	MESSAGE_END();
}
static void SendMarks(CBasePlayer *pPlayer, invwindow_t &Win, int Cells)
{
	BeginExt(pPlayer->edict(), MSI_MARKS);
	WRITE_SHORT(0);
	WRITE_BYTE(Cells);
	for (int i = 0; i < Cells; i++)
		WRITE_BYTE(Win.Marks[i] = MarksOf(pPlayer, i));
	MESSAGE_END();
}
// A rolled entry's tier, rating, stats and perks, before the DESC that answers h9inv info
static void SendDetail(CBasePlayer *pPlayer, int Number, int Cell)
{
	edict_t *pEdict = pPlayer->edict();
	unsigned Roll = MSInv_Roll(pPlayer, Cell);
	const msitemkind_t *pKind = MSItem_Kind(pPlayer->m_Inventory[Cell].Kind);
	msroll_t r;
	if (!pKind || !MSRoll_Unpack(Roll, r))
		return;
	msstring Stats[3];
	int nStats = 0;
	for (int s = 0; s < 3; s++)
	{
		int Stat = pKind->RollStat[s];
		float v = MSRoll_Stat(pKind, Roll, Stat);
		if (Stat == MSRSTAT_REGEN && MSHost_Mode() == MSMODE_ADVENTURE)
		{
			float Sooner, Faster;
			MSShield_RecoveryParts(v, Sooner, Faster);
			Stats[nStats++] = UTIL_VarArgs("shield back %.1f s sooner, %.0f%% faster", Sooner, Faster);
		}
		else if (Stat == MSRSTAT_REGEN)
			Stats[nStats++] = UTIL_VarArgs("+%.1f health a second, unhurt", v);
		else if (Stat == MSRSTAT_DAMAGE)
			Stats[nStats++] = UTIL_VarArgs("+%.0f%% damage", v * 100);
		else if (Stat == MSRSTAT_PROTECTION)
			Stats[nStats++] = UTIL_VarArgs("+%.0f%% protection", v * 100);
	}
	BeginExt(pEdict, MSI_DETAIL);
	WRITE_SHORT(Number);
	WRITE_BYTE(r.Tier + 1);
	WRITE_SHORT(max(0, min(MSRoll_Rating(pKind, Roll), 32767)));
	WRITE_BYTE(nStats);
	for (int s = 0; s < nStats; s++)
		WRITE_STRING(Clean(Stats[s], 40));
	MESSAGE_END();
	for (int p = 0, Index = 0; p < 2; p++)
	{
		if (r.Perk[p] <= 0 || r.Perk[p] >= MSPERKS)
			continue;
		BeginExt(pEdict, MSI_PERK);
		WRITE_SHORT(Number);
		WRITE_BYTE(Index++);
		WRITE_STRING(Clean(MSPerk_Name(r.Perk[p]), 32));
		WRITE_STRING(Clean(PerkText(pKind, r.Perk[p]), 120));
		MESSAGE_END();
	}
}

// Of the item numbers given, those the window does not know yet: as many CATALOG entries as fit in a message, before
// the SLOTS that need them
static void SendKinds(edict_t *pEdict, invwindow_t &Win, const int *pNumbers, int nNumbers)
{
	int Pending[64], nPending = 0;
	CBasePlayer *pOwner = InvPlayer(ENTINDEX(pEdict)); // a rolled cell's number is the player's own (MSInv_Shown)
	for (int i = 0; i < nNumbers && nPending < 64; i++)
	{
		int Number = pNumbers[i];
		if (Number > 0 && Number < 1024 && !Win.Known[Number] && MSInv_Shown(pOwner, Number))
		{
			Win.Known[Number] = true;
			Pending[nPending++] = Number;
		}
	}
	const bool bExt = Ext(pEdict);
	for (int i = 0; i < nPending;)
	{
		int Bytes = 2, n = 0;
		while (i + n < nPending && Bytes + 6 + (int)MSInv_Shown(pOwner, Pending[i + n])->Name.len() < INV_MSG_MAX)
			Bytes += 6 + MSInv_Shown(pOwner, Pending[i + n++])->Name.len();
		Begin(pEdict, INV_CATALOG);
		WRITE_BYTE(n);
		for (int k = 0; k < n; k++)
		{
			msitemkind_t *pKind = const_cast<msitemkind_t *>(MSInv_Shown(pOwner, Pending[i + k]));
			WRITE_SHORT(pKind->Number);
			WRITE_SHORT(pKind->Stack);
			WRITE_BYTE(0);
			WRITE_STRING(Clean(pKind->Name, 32));
		}
		MESSAGE_END();
		if (bExt)
		{
			// the same entries' tiers and pictures (an entry is 4 bytes and its picture's name, the kind's own name, never
			// longer than the CATALOG entry's 6 and its name: the same n fit)
			BeginExt(pEdict, MSI_KINDS);
			WRITE_BYTE(n);
			for (int k = 0; k < n; k++)
			{
				int Number = Pending[i + k];
				int Cell = RolledCell(pOwner, Number);
				const msitemkind_t *pBase = BaseKind(MSInv_Shown(pOwner, Number));
				WRITE_SHORT(Number);
				WRITE_BYTE(Cell >= 0 ? MSRoll_Tier(MSInv_Roll(pOwner, Cell)) + 1 : 0);
				WRITE_STRING(pBase ? Clean(const_cast<msitemkind_t *>(pBase)->Name, 32) : msstring(""));
			}
			MESSAGE_END();
		}
		i += n;
	}
}

// The kinds the cells use that the window does not know yet, then the cells
static void SendCells(CBasePlayer *pPlayer, invwindow_t &Win)
{
	edict_t *pEdict = pPlayer->edict();
	int Cells = min((int)pPlayer->m_Inventory.size(), MSINV_CELLS);
	int Numbers[MSINV_CELLS];
	for (int i = 0; i < Cells; i++)
		Numbers[i] = ItemNumber(pPlayer, i);
	for (int n = MSINV_ROLLED_FIRST; n < MSINV_ROLLED_FIRST + 2 * MSINV_CELLS && n < 1024; n++)
		Win.Known[n] = false; // a rolled cell's entry is named again each time: another copy may be in that cell now
	SendKinds(pEdict, Win, Numbers, Cells);
	Begin(pEdict, INV_SLOTS); // every cell, 4 bytes each: 32 fit in one message
	WRITE_SHORT(0);
	WRITE_BYTE(Cells);
	for (int i = 0; i < Cells; i++)
	{
		int Number = ItemNumber(pPlayer, i);
		Win.Item[i] = Number;
		Win.Count[i] = Number ? min(pPlayer->m_Inventory[i].Count, 32767) : 0;
		WRITE_SHORT(Win.Item[i]);
		WRITE_SHORT(Win.Count[i]);
	}
	MESSAGE_END();
	if (Ext(pEdict))
		SendMarks(pPlayer, Win, Cells);
}

static void SendMoney(CBasePlayer *pPlayer, invwindow_t &Win)
{
	Win.Gold = max((int)pPlayer->m_Gold, 0);
	Begin(pPlayer->edict(), INV_MONEY);
	WRITE_LONG(Win.Gold);
	WRITE_LONG(0); // no bank on an adventure
	MESSAGE_END();
}

static void Open(CBasePlayer *pPlayer, invwindow_t &Win)
{
	memset(&Win, 0, sizeof(Win));
	Win.Open = true;
	Win.Gold = max((int)pPlayer->m_Gold, 0);
	Begin(pPlayer->edict(), INV_OPEN);
	WRITE_BYTE(4); // flags: within its limit, a limit of cells, the money called credits (H9's own word for it; the window draws its sign)
	WRITE_SHORT(min((int)pPlayer->m_Inventory.size(), MSINV_CELLS));
	WRITE_LONG(Win.Gold);
	WRITE_LONG(0);
	WRITE_STRING(Clean(STRING(pPlayer->pev->netname), 32));
	WRITE_STRING(Clean(pPlayer->GetTitle(), 32)); // where a roleplayer's job goes: the character's title
	MESSAGE_END();
	if (Ext(pPlayer->edict()))
	{
		SendTiers(pPlayer->edict());
		SendHead(pPlayer, Win);
	}
	SendCells(pPlayer, Win);
}

// For the search window (src/plugin/chests.cpp), which sits beside this one: this one opened first when it is not open
// (false: the game draws no window), and the kinds of the other grid sent as this window's CATALOG
bool MSInvWindow_Ensure(CBasePlayer *pPlayer)
{
	int idx = pPlayer->entindex();
	if (idx < 1 || idx > 32 || pPlayer->m_Inventory.size() < 1 || !Draws(pPlayer->edict()))
		return false;
	if (!s_Window[idx].Open)
		Open(pPlayer, s_Window[idx]);
	return true;
}
void MSInvWindow_Kinds(CBasePlayer *pPlayer, const int *pNumbers, int nNumbers)
{
	int idx = pPlayer->entindex();
	if (idx >= 1 && idx <= 32 && s_Window[idx].Open)
		SendKinds(pPlayer->edict(), s_Window[idx], pNumbers, nNumbers);
}
// A note in the inventory window's status row
void MSInvWindow_Note(CBasePlayer *pPlayer, const char *pszText) { Note(pPlayer->edict(), pszText); }

// A game that draws no window: the cells as text, as Apollo RP's text menu lists its items
static void PrintCells(CBasePlayer *pPlayer)
{
	CLIENT_PRINTF(pPlayer->edict(), print_console, UTIL_VarArgs("%s carries %d credits and these items.\n", STRING(pPlayer->pev->netname), (int)pPlayer->m_Gold));
	int Shown = 0;
	for (int i = 0; i < pPlayer->m_Inventory.size(); i++)
	{
		const msitemkind_t *pKind = pPlayer->m_Inventory[i].Count ? MSItem_Kind(pPlayer->m_Inventory[i].Kind) : NULL;
		if (!pKind)
			continue;
		CLIENT_PRINTF(pPlayer->edict(), print_console, UTIL_VarArgs("  %s x%d\n", MSRoll_Name(pKind, pPlayer->m_Inventory[i].Roll).c_str(), pPlayer->m_Inventory[i].Count));
		Shown++;
	}
	MSEventLog_Notice(pPlayer->edict(), MSLOG_NORMAL, Shown ? "Your inventory is listed in the console" : "You carry nothing");
}

// "h9inv <op> <args>" on an adventure map. At most ten a second from a player; every argument is checked, and a
// refusal changes nothing and is said in the window's status row
void MSInvWindow_Command(edict_t *pEdict)
{
	int idx = ENTINDEX(pEdict);
	CBasePlayer *pPlayer = InvPlayer(idx);
	if (!pPlayer || pPlayer->m_Inventory.size() < 1)
		return;
	invwindow_t &Win = s_Window[idx];
	if (gpGlobals->time - Win.CmdTime >= 1.0f || gpGlobals->time < Win.CmdTime)
		Win.CmdTime = gpGlobals->time, Win.CmdCount = 0;
	if (++Win.CmdCount > 10)
		return;

	const char *pszOp = CMD_ARGV(1);
	if (!stricmp(pszOp, "open"))
	{
		if (Draws(pEdict))
			Open(pPlayer, Win);
		else
			PrintCells(pPlayer);
		return;
	}
	if (!Draws(pEdict))
		return;
	if (!stricmp(pszOp, "close"))
	{
		Win.Open = false;
		MSChests_Close(pPlayer, -1); // the search window beside it goes too, silently
		return;
	}
	if (!stricmp(pszOp, "s"))
	{
		MSChests_Command(pPlayer); // a chest's contents in the search window (chests.cpp)
		return;
	}
	if (!Win.Open)
		return;

	msstring Why;
	bool Changed = false;
	if (!stricmp(pszOp, "tidy"))
	{
		MSInv_Tidy(pPlayer);
		Changed = true;
	}
	else if (!stricmp(pszOp, "move") && CMD_ARGC() >= 4)
		Changed = MSInv_Move(pPlayer, atoi(CMD_ARGV(2)), atoi(CMD_ARGV(3)), Why);
	else if (!stricmp(pszOp, "split") && CMD_ARGC() >= 4)
		Changed = MSInv_Split(pPlayer, atoi(CMD_ARGV(2)), atoi(CMD_ARGV(3)), CMD_ARGC() >= 5 ? atoi(CMD_ARGV(4)) : 255, Why);
	else if (!stricmp(pszOp, "info") && CMD_ARGC() >= 3)
	{
		int Number = atoi(CMD_ARGV(2));
		const msitemkind_t *pKind = MSInv_Shown(pPlayer, Number);
		int Cell = RolledCell(pPlayer, Number);
		if (pKind && Cell >= 0 && Ext(pEdict))
		{
			// the roll in its parts (MSInv), and the item's own words as its description
			SendDetail(pPlayer, Number, Cell);
			pKind = BaseKind(pKind);
		}
		Begin(pEdict, INV_DESC);
		WRITE_SHORT(Number);
		WRITE_STRING(pKind ? Clean(const_cast<msitemkind_t *>(pKind)->Desc, 120) : msstring("No description."));
		MESSAGE_END();
		return;
	}
	else if (!stricmp(pszOp, "use") && CMD_ARGC() >= 3)
	{
		Changed = MSEquip_Use(pPlayer, atoi(CMD_ARGV(2)), Why);
		if (Changed && Why.len())
			SendCells(pPlayer, Win), Note(pEdict, Why, 0), Changed = false, Why = "";
	}
	else if (!stricmp(pszOp, "drop") && CMD_ARGC() >= 3)
		Changed = MSPickups_Drop(pPlayer, atoi(CMD_ARGV(2)), CMD_ARGC() >= 4 ? atoi(CMD_ARGV(3)) : 1, Why);
	else if (!stricmp(pszOp, "give") || !stricmp(pszOp, "show") || !stricmp(pszOp, "x"))
		Why = "Not on an adventure yet.";
	else
		Why = "That cannot be done.";

	if (Changed)
		SendCells(pPlayer, Win);
	else if (Why.len())
		Note(pEdict, Why);
}

// Every frame: an open window follows what changed elsewhere (a gift, a monster's gold) twice a second
void MSInvWindow_Think()
{
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= 32; idx++)
	{
		invwindow_t &Win = s_Window[idx];
		if (!Win.Open || gpGlobals->time < Win.NextCheck)
			continue;
		Win.NextCheck = gpGlobals->time + 0.5f;
		CBasePlayer *pPlayer = InvPlayer(idx);
		if (!pPlayer || !Draws(pPlayer->edict()))
		{
			Win.Open = false;
			continue;
		}
		bool Changed = false;
		for (int i = 0; i < pPlayer->m_Inventory.size() && i < MSINV_CELLS && !Changed; i++)
		{
			int Number = ItemNumber(pPlayer, i);
			Changed = Number != Win.Item[i] || (Number ? min(pPlayer->m_Inventory[i].Count, 32767) : 0) != Win.Count[i];
		}
		if (Changed)
			SendCells(pPlayer, Win);
		if (max((int)pPlayer->m_Gold, 0) != Win.Gold)
			SendMoney(pPlayer, Win);
		if (Ext(pPlayer->edict()))
		{
			// what was equipped or taken off elsewhere (the TS weapon menu, a death), and the title's numbers
			int Cells = min((int)pPlayer->m_Inventory.size(), MSINV_CELLS);
			bool Marked = false;
			for (int i = 0; i < Cells && !Changed && !Marked; i++)
				Marked = MarksOf(pPlayer, i) != Win.Marks[i];
			if (Marked)
				SendMarks(pPlayer, Win, Cells);
			if (max(0, min(pPlayer->SkillAvg(), 255)) != Win.Level || max(0, min(MSRoll_Power(pPlayer), 32767)) != Win.Power ||
				MSClass_Of(pPlayer) != Win.Class)
				SendHead(pPlayer, Win);
		}
	}
}
