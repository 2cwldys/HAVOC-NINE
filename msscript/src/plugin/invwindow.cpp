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
//
// One inventory: where Apollo RP keeps the characters' items (gearshare.cpp), on adventure and roleplay maps alike, the
// window is ARP_Inventory's and shows everything; what MSInv adds to it, the tiers, the title and a rolled item's detail, is
// sent from here when it asks. The window of this file is then never opened.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "../character/inventory.h"
#include "../character/rolls.h"
#include "../character/shield.h"
#include "../character/classes.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>
#include "eventlog.h" // MSEventLog_Notice: the player's lines in the event log
#include "gearshare.h"

CBaseEntity *MSHost_Entity(int idx);
bool MSSheet_Supported(edict_t *pEdict);
bool MSEquip_Use(CBasePlayer *pPlayer, int Cell, msstring &Said);
bool MSPickups_Drop(CBasePlayer *pPlayer, int Cell, int Count, msstring &Why);
void MSChests_Command(CBasePlayer *pPlayer);
void MSChests_Close(CBasePlayer *pPlayer, int Reason);
bool MSChests_Open(CBasePlayer *pPlayer);
// implants.cpp: the body's slots (MSI_IMPLANTS), the doctor's install mode, installing from the window
bool MSImplant_Layout(CBasePlayer *pPlayer, int Cells[7], int &Capacity, int &Used);
bool MSImplant_ClientReads(edict_t *pEdict);
bool MSImplant_Clinic(CBasePlayer *pPlayer);
bool MSImplant_Fit(CBasePlayer *pPlayer, int Cell, int &Slot, int &Cost);
void MSImplant_Doctor(CBasePlayer *pPlayer, bool On);
bool MSImplant_Install(CBasePlayer *pPlayer, int Cell, msstring &Why);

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
	MSI_IMPLANTS,  // byte doctor (1: install mode); byte capacity; byte used; 7 of { short cell (-1 empty); short item (0 empty) }:
				   // after each MARKS and when one of these changes, to a game that also says _msimp 1 (implants.md section 8)
	MSI_FITS = 9,  // byte n; n of { short cell; byte slot; byte cost }: his implants, installed or not, after IMPLANTS while a doctor's
				   // implant window is open (ARP_NPCs; 8 is ARP_Inventory's ATTACH)
};
#define MSI_MARK_WIELDED 1
#define MSI_MARK_WORN 2
#define MSI_MARK_INSTALLED 4 // an installed implant (inventory.h MSSTATE_INSTALLED), to a game that says _msimp 1
#define MSI_FITS_MAX 40		 // in one message: 4 bytes each
#define MSI_IMPLANT_SLOTS 7	 // implants.h MSIMP_SLOTS

struct invwindow_t
{
	bool Open;
	bool Theirs; // ARP_Inventory's window is open in its place: only the title is kept current here
	bool Known[1024]; // the item numbers this player's window has been sent since it opened
	short Item[MSINV_CELLS], Count[MSINV_CELLS]; // what the window shows, so a change from elsewhere (a gift) is sent
	unsigned char State[MSINV_CELLS];			 // and each cell's state (worn, what is mounted on a gun)
	int Gold;
	float NextCheck;
	float CmdTime;
	int CmdCount;
	// MSInv's, for a game that reads it: the markers and the title as last sent
	unsigned char Marks[MSINV_CELLS];
	int Level, Power, Class;
	int ImpSig; // MSI_IMPLANTS as last sent (0: not yet)
};
static invwindow_t s_Window[MAXPLAYERS + 1];
static int s_Msg, s_MsgExt;

// Apollo RP runs on this map: always on a roleplay map, on an adventure map when ARP_Core says so
static bool ApolloRP() { return CVAR_GET_FLOAT("arp_h9_adventure_on") != 0 || MSHost_RoleplayMapName(STRING(gpGlobals->mapname)); }
// g_pfnMSGiveBelonging (inventory.h): ARP_Inventory's arp_h9_additem puts them into the player's items and answers in a cvar
static int GiveBelonging(CBasePlayer *pPlayer, const char *pszItem, int Count)
{
	if (!ApolloRP())
		return -1;
	if (!pPlayer || Count < 1)
		return 0;
	CVAR_SET_STRING("arp_h9_additem_got", "0");
	SERVER_COMMAND(UTIL_VarArgs("arp_h9_additem %d %d \"%s\"\n", pPlayer->entindex(), Count, pszItem));
	SERVER_EXECUTE();
	return max(0, min((int)CVAR_GET_FLOAT("arp_h9_additem_got"), Count));
}
void MSInvWindow_Register() // plugin.cpp
{
	g_pfnMSGiveBelonging = GiveBelonging;
}

void MSInvWindow_MapStart()
{
	s_Msg = REG_USER_MSG("H9Inv", -1);
	s_MsgExt = REG_USER_MSG("MSInv", -1);
	memset(s_Window, 0, sizeof(s_Window)); // the client closes it at a map change
}
void MSInvWindow_Left(edict_t *pEdict)
{
	int idx = ENTINDEX(pEdict);
	if (idx < 1 || idx > MAXPLAYERS)
		return;
	memset(&s_Window[idx], 0, sizeof(invwindow_t));
}

static CBasePlayer *InvPlayer(int idx)
{
	if (idx < 1 || idx > gpGlobals->maxClients || idx > MAXPLAYERS)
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
static bool Ext(edict_t *pEdict, int Protocol = MSINV_PROTOCOL)
{
	if (s_MsgExt <= 0 || !pEdict || FBitSet(pEdict->v.flags, FL_FAKECLIENT) || !Draws(pEdict))
		return false;
	char *pInfo = g_engfuncs.pfnGetInfoKeyBuffer(pEdict);
	const char *psz = pInfo ? g_engfuncs.pfnInfoKeyValue(pInfo, "_msinv") : "";
	return psz && atoi(psz) >= Protocol;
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
// The cell an entry's number shows: a rolled copy's own, else the first cell that shows that number; -1: none
static int ShownCell(CBasePlayer *pPlayer, int Number)
{
	int Cell = RolledCell(pPlayer, Number);
	for (int i = 0; Cell < 0 && pPlayer && Number > 0 && i < (int)pPlayer->m_Inventory.size() && i < MSINV_CELLS; i++)
		if (ItemNumber(pPlayer, i) == Number)
			Cell = i;
	return Cell;
}
// The CATALOG entry's byte (HAVOC 9's docs/ARP_INVENTORY.txt, section 5): bits 0 to 3 what is mounted on a gun, silencer 1, laser sight 2,
// flashlight 4, scope 8 (inventory.h MSSTATE_ATTACH), for a rolled copy, whose entry is its own; a plain kind's entry, which its copies
// share, has 0. Bits 4 to 7 are 0
static int EntryFlags(CBasePlayer *pPlayer, int Number)
{
	int Cell = RolledCell(pPlayer, Number);
	const msitemkind_t *pKind = Cell >= 0 ? MSItem_Kind(pPlayer->m_Inventory[Cell].Kind) : NULL;
	return pKind && pKind->TSWeapon > 0 ? (int)(MSInv_State(pPlayer, Cell) & MSSTATE_ATTACH) : 0;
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
		if (MSInv_Installed(pPlayer, i) && MSImplant_ClientReads(pPlayer->edict()))
			Marks |= MSI_MARK_INSTALLED;
	}
	return Marks;
}
// MSI_IMPLANTS: the doctor's mode, the capacity and the slots, each its installed cell and the window's item for it. The item is
// our window's number; while Apollo RP's window is open in its place, 0 with the cell given (its numbers are its own: the client
// finds the cell's item in its own SLOTS)
static bool IsImplant(CBasePlayer *pPlayer, int Cell)
{
	const msitemkind_t *pKind = Cell >= 0 && Cell < (int)pPlayer->m_Inventory.size() && pPlayer->m_Inventory[Cell].Count > 0 ? MSItem_Kind(pPlayer->m_Inventory[Cell].Kind) : NULL;
	return pKind && pKind->Type == MSITEM_IMPLANT;
}
static int ImplantsSig(CBasePlayer *pPlayer, invwindow_t &Win, int Cells[MSI_IMPLANT_SLOTS], int Items[MSI_IMPLANT_SLOTS], int &Doctor, int &Cap, int &Used)
{
	Doctor = MSImplant_Layout(pPlayer, Cells, Cap, Used) ? 1 : 0;
	int Sig = 1 + Doctor * 3 + Cap * 17 + Used * 257;
	for (int s = 0; s < MSI_IMPLANT_SLOTS; s++)
	{
		Items[s] = Cells[s] >= 0 && Win.Open && Cells[s] < MSINV_CELLS ? ItemNumber(pPlayer, Cells[s]) : 0;
		Sig = Sig * 31 + (Cells[s] + 2) * 7 + Items[s];
	}
	return Sig ? Sig : 1;
}
static void SendImplants(CBasePlayer *pPlayer, invwindow_t &Win)
{
	if (!MSImplant_ClientReads(pPlayer->edict()))
		return;
	int Cells[MSI_IMPLANT_SLOTS], Items[MSI_IMPLANT_SLOTS], Doctor, Cap, Used;
	Win.ImpSig = ImplantsSig(pPlayer, Win, Cells, Items, Doctor, Cap, Used);
	BeginExt(pPlayer->edict(), MSI_IMPLANTS);
	WRITE_BYTE(Doctor);
	WRITE_BYTE(max(0, min(Cap, 255)));
	WRITE_BYTE(max(0, min(Used, 255)));
	for (int s = 0; s < MSI_IMPLANT_SLOTS; s++)
	{
		WRITE_SHORT(Cells[s]);
		WRITE_SHORT(Items[s]);
	}
	MESSAGE_END();
	if (!MSImplant_Clinic(pPlayer))
		return;
	int n = 0, Slot, Cost, Fit[MSI_FITS_MAX][3];
	for (int i = 0; i < (int)pPlayer->m_Inventory.size() && i < MSINV_CELLS && n < MSI_FITS_MAX; i++)
		if (MSImplant_Fit(pPlayer, i, Slot, Cost))
			Fit[n][0] = i, Fit[n][1] = Slot, Fit[n][2] = max(0, min(Cost, 255)), n++;
	BeginExt(pPlayer->edict(), MSI_FITS);
	WRITE_BYTE(n);
	for (int i = 0; i < n; i++)
	{
		WRITE_SHORT(Fit[i][0]);
		WRITE_BYTE(Fit[i][1]);
		WRITE_BYTE(Fit[i][2]);
	}
	MESSAGE_END();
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
static void SendDetail(CBasePlayer *pPlayer, int Number, const msitemkind_t *pKind, unsigned Roll)
{
	edict_t *pEdict = pPlayer->edict();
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
		else if (Stat == MSRSTAT_DURATION)
			Stats[nStats++] = UTIL_VarArgs("lasts %.0f%% longer", v * 100);
		else if (Stat == MSRSTAT_LOAD)
			Stats[nStats++] = UTIL_VarArgs("%.0f%% less neural load", v * 100);
		else if (Stat == MSRSTAT_SHIELD)
			Stats[nStats++] = UTIL_VarArgs("+%.0f%% shield", v * 100);
		else if (Stat == MSRSTAT_LOCK)
			Stats[nStats++] = UTIL_VarArgs("locks build %.0f%% quicker", v * 200);
		else if (Stat == MSRSTAT_BEND)
			Stats[nStats++] = UTIL_VarArgs("bent shots keep %.0f%% more damage", v * 150);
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
			WRITE_BYTE(EntryFlags(pOwner, Pending[i + k]));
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
		Win.State[i] = (unsigned char)MSInv_State(pPlayer, i);
		WRITE_SHORT(Win.Item[i]);
		WRITE_SHORT(Win.Count[i]);
	}
	MESSAGE_END();
	if (Ext(pEdict))
	{
		SendMarks(pPlayer, Win, Cells);
		SendImplants(pPlayer, Win);
	}
}

static void SendMoney(CBasePlayer *pPlayer, invwindow_t &Win)
{
	Win.Gold = max((int)pPlayer->m_Gold, 0);
	Begin(pPlayer->edict(), INV_MONEY);
	WRITE_LONG(Win.Gold);
	WRITE_LONG(0); // no bank on an adventure
	MESSAGE_END();
}

// For gearshare.cpp. ARP_Inventory's window opened, or was told everything anew: the tiers and the title
void MSInvWindow_Opened(CBasePlayer *pPlayer)
{
	int idx = pPlayer->entindex();
	if (idx < 1 || idx > MAXPLAYERS || !Ext(pPlayer->edict()))
		return;
	s_Window[idx].Open = false;
	s_Window[idx].Theirs = true;
	SendTiers(pPlayer->edict());
	SendHead(pPlayer, s_Window[idx]);
	SendImplants(pPlayer, s_Window[idx]);
}
// implants.cpp: something MSI_IMPLANTS says changed (installed, removed, the doctor's mode): sent now to an open window, ours or
// Apollo RP's
void MSInvWindow_Implants(CBasePlayer *pPlayer)
{
	int idx = pPlayer->entindex();
	if (idx >= 1 && idx <= MAXPLAYERS && (s_Window[idx].Open || s_Window[idx].Theirs) && Ext(pPlayer->edict()))
	{
		if (s_Window[idx].Open)
			SendCells(pPlayer, s_Window[idx]); // the cells' marks too; MSI_IMPLANTS follows them
		else
			SendImplants(pPlayer, s_Window[idx]);
	}
}
// Its window takes the place of ours
void MSInvWindow_LetGo(CBasePlayer *pPlayer)
{
	int idx = pPlayer->entindex();
	if (idx >= 1 && idx <= MAXPLAYERS)
		s_Window[idx].Open = false;
}
// An item of it is asked for: a rolled copy's parts, before its description
void MSInvWindow_Detail(CBasePlayer *pPlayer, int Number, const msitemkind_t *pKind, unsigned Roll)
{
	if (Ext(pPlayer->edict()))
		SendDetail(pPlayer, Number, pKind, Roll);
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
	if (idx < 1 || idx > MAXPLAYERS || pPlayer->m_Inventory.size() < 1 || !Draws(pPlayer->edict()))
		return false;
	if (!s_Window[idx].Open)
		Open(pPlayer, s_Window[idx]);
	return true;
}
void MSInvWindow_Kinds(CBasePlayer *pPlayer, const int *pNumbers, int nNumbers)
{
	int idx = pPlayer->entindex();
	if (idx >= 1 && idx <= MAXPLAYERS && s_Window[idx].Open)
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
// refusal changes nothing and is said in the window's status row. False: the command is Apollo RP's, whose window it is:
// always while it keeps the characters' items, but for the chest or body of ours that is searched beside it; else the one
// that opened last, and the inventory key opens ours on an adventure map and Apollo RP's on a roleplay map
static void Command(edict_t *pEdict, CBasePlayer *pPlayer, invwindow_t &Win);
bool MSInvWindow_Command(edict_t *pEdict)
{
	int idx = ENTINDEX(pEdict);
	CBasePlayer *pPlayer = InvPlayer(idx);
	bool Roleplay = MSHost_RoleplayMapName(STRING(gpGlobals->mapname));
	if (!pPlayer || pPlayer->m_Inventory.size() < 1)
		return !ApolloRP();
	invwindow_t &Win = s_Window[idx];
	msstring Op = CMD_ARGV(1); // what is called below may run commands of its own
	if (ApolloRP())
	{
		bool Opens = !stricmp(Op.c_str(), "open"), Closes = !stricmp(Op.c_str(), "close");
		if (!stricmp(Op.c_str(), "s") && MSChests_Open(pPlayer))
		{
			Command(pEdict, pPlayer, Win);
			return true;
		}
		if (!stricmp(Op.c_str(), "x"))
			return false;
		if (MSGear_On() || (Opens ? Roleplay : !Win.Open))
		{
			if (Opens || Closes)
				MSChests_Close(pPlayer, -1);
			if (Closes)
				Win.Theirs = false, MSImplant_Doctor(pPlayer, false); // the doctor's mode ends with the window
			Win.Open = false;
			return false;
		}
	}
	Command(pEdict, pPlayer, Win);
	return true;
}
static void Command(edict_t *pEdict, CBasePlayer *pPlayer, invwindow_t &Win)
{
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
		MSImplant_Doctor(pPlayer, false); // the doctor's mode ends with the window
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
			SendDetail(pPlayer, Number, MSItem_Kind(pPlayer->m_Inventory[Cell].Kind), MSInv_Roll(pPlayer, Cell));
			pKind = BaseKind(pKind);
		}
		// a copy's condition and what is mounted on it before its words ("Condition 80%. With silencer, scope. ")
		int Shown = ShownCell(pPlayer, Number);
		msstring State = pKind && Shown >= 0 ? MSState_Text(MSItem_Kind(pPlayer->m_Inventory[Shown].Kind), MSInv_State(pPlayer, Shown)) : msstring("");
		Begin(pEdict, INV_DESC);
		WRITE_SHORT(Number);
		WRITE_STRING(pKind ? Clean(State + const_cast<msitemkind_t *>(pKind)->Desc.c_str(), 120) : msstring("No description."));
		MESSAGE_END();
		return;
	}
	else if (!stricmp(pszOp, "use") && CMD_ARGC() >= 3 && MSInv_Installed(pPlayer, atoi(CMD_ARGV(2))))
		Why = "It is installed. A doctor can remove it.";
	else if (!stricmp(pszOp, "use") && CMD_ARGC() >= 3 && IsImplant(pPlayer, atoi(CMD_ARGV(2))))
		Changed = MSImplant_Install(pPlayer, atoi(CMD_ARGV(2)), Why); // an implant's use is its install (implants.cpp)
	else if (!stricmp(pszOp, "use") && CMD_ARGC() >= 3)
	{
		Changed = MSEquip_Use(pPlayer, atoi(CMD_ARGV(2)), Why);
		if (Changed && Why.len())
			SendCells(pPlayer, Win), Note(pEdict, Why, 0), Changed = false, Why = "";
	}
	else if (!stricmp(pszOp, "drop") && CMD_ARGC() >= 3 && MSInv_Installed(pPlayer, atoi(CMD_ARGV(2))))
		Why = "It is installed. A doctor can remove it first.";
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
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		invwindow_t &Win = s_Window[idx];
		if ((!Win.Open && !Win.Theirs) || gpGlobals->time < Win.NextCheck)
			continue;
		Win.NextCheck = gpGlobals->time + 0.5f;
		CBasePlayer *pPlayer = InvPlayer(idx);
		if (!Win.Open)
		{
			if (!pPlayer || !Ext(pPlayer->edict()))
				Win.Theirs = false;
			else if (max(0, min(pPlayer->SkillAvg(), 255)) != Win.Level || max(0, min(MSRoll_Power(pPlayer), 32767)) != Win.Power || MSClass_Of(pPlayer) != Win.Class)
				SendHead(pPlayer, Win);
			continue;
		}
		if (!pPlayer || !Draws(pPlayer->edict()))
		{
			Win.Open = false;
			continue;
		}
		bool Changed = false;
		for (int i = 0; i < pPlayer->m_Inventory.size() && i < MSINV_CELLS && !Changed; i++)
		{
			int Number = ItemNumber(pPlayer, i);
			Changed = Number != Win.Item[i] || (Number ? min(pPlayer->m_Inventory[i].Count, 32767) : 0) != Win.Count[i] ||
				(unsigned char)MSInv_State(pPlayer, i) != Win.State[i]; // a gun's attachments, a wear step: a rolled copy's entry is named anew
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
			int ICells[MSI_IMPLANT_SLOTS], IItems[MSI_IMPLANT_SLOTS], Doctor, Cap, Used;
			if (Marked || ImplantsSig(pPlayer, Win, ICells, IItems, Doctor, Cap, Used) != Win.ImpSig)
				SendImplants(pPlayer, Win); // after the MARKS, and when the slots, capacity or doctor changed
			if (max(0, min(pPlayer->SkillAvg(), 255)) != Win.Level || max(0, min(MSRoll_Power(pPlayer), 32767)) != Win.Power ||
				MSClass_Of(pPlayer) != Win.Class)
				SendHead(pPlayer, Win);
		}
	}
}
