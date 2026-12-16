// msscript: one inventory with Apollo RP. Where its plugin ARP_Inventory runs with arp_h9_gear 1 (it says so in the cvar
// arp_h9_gear_on), a character's items are Apollo RP's: they lie in its cells, its database keeps them, and its window shows
// them; its wallet is the character's gold. What is here is a copy to equip from: m_Inventory holds the same counts, and
// m_Gold the same amount. (HAVOC 9's H9ApolloRP, include/ApolloRP_H9Gear.inc, has the other half and lists the commands.)
//
// An item is known by its key, "<script>#<roll in hex>" (gun_m60#8f3a21bc; #0: a plain one), and "-<state in hex>" after it when
// it is worn or has attachments (gun_m60#8f3a21bc-41; inventory.h MSSTATE_*). Every count that is told is the count as it is
// now, so nothing is doubled when one is told twice, and what is given or taken here is asked for there:
//  - Give (inventory.cpp's MSInv_Give, MSInv_GiveRolled) runs arp_h9_gear_give, which calls msscript_gear_set back before it
//    returns: the copy is changed by that alone. Take (MSInv_TakeCell) lowers the cell first, then runs arp_h9_gear_take;
//  - gold: m_GoldShared is the wallet as last told, what m_Gold differs from it was won or paid here and goes to the wallet
//    in the next frame (arp_h9_wallet).
// A character is joined when it is loaded (arp_h9_gear_link). What it had of its own before, from a server or a map without
// Apollo RP, goes into the one inventory then, once: the part of a cell that came from there is its Shared count, kept in
// the save, and only the rest is new.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "../character/inventory.h"
#include "../character/rolls.h"
#include "../character/character.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>
#include "gearshare.h"
#include "salecalc.h"
static_assert(MSSALE_PLAIN_RATING == MSROLL_PLAIN_RATING && MSSALE_WEAR_STEPS == MSSTATE_WEAR_MAX, "salecalc.h names rolls.h's and inventory.h's numbers");

CBaseEntity *MSHost_Entity(int idx);
bool MSEquip_Use(CBasePlayer *pPlayer, int Cell, msstring &Said);
void MSEquip_Leaving(CBasePlayer *pPlayer, int Cell, int Count);
void MSEquip_PutAway(CBasePlayer *pPlayer);
int MSEquip_HandCell(CBasePlayer *pPlayer);
const char *MSEquip_ItemOf(int Weapon);
bool MSEquip_HoldsOwn(CBasePlayer *pPlayer, int Weapon);
int MSEquip_Builtin(int Weapon); // what TS mounts on that weapon by itself
int MSEquip_WornOut(CBasePlayer *pPlayer);
bool MSEquip_Box(CBasePlayer *pPlayer, msstring &Said);
bool MSAbility_ThrowCarried(CBasePlayer *pPlayer, bool Take, msstring &Said); // abilities.cpp
msstring MSEquip_GearWeapons(int idx, CBasePlayer *pPlayer);
void MSInvWindow_LetGo(CBasePlayer *pPlayer);
void MSInvWindow_Opened(CBasePlayer *pPlayer);
void MSInvWindow_Detail(CBasePlayer *pPlayer, int Number, const msitemkind_t *pKind, unsigned Roll);
void MSChests_Close(CBasePlayer *pPlayer, int Reason);

#define GEAR_TRY 0.5f

static cvar_t s_GearCvar = {"msscript_gear", "1", FCVAR_SERVER | FCVAR_UNLOGGED};
static cvar_t s_GotCvar = {"msscript_gear_got", "", FCVAR_SERVER | FCVAR_UNLOGGED};

struct gearstate_t
{
	bool Joining; // between msscript_gear_begin and _end
	bool Bound;	  // cuffed or jailed: no gear in the hands
	msstring Held[MSSLOTS]; // an adventure map: what he had equipped when he was cuffed, as keys
	int Grenades; // Apollo RP's "M61 Grenade" in his inventory
	float NextTry, NextMarks;
	msstring Marks; // as last told
	mslist<msstring> Keys; // the list being told
	mslist<int> Counts;
};
static gearstate_t s_Gear[MAXPLAYERS + 1];

static const char *Str(const msstring &s) { return const_cast<msstring &>(s).c_str(); }

static CBasePlayer *GearPlayer(int idx)
{
	if (idx < 1 || idx > gpGlobals->maxClients || idx > MAXPLAYERS)
		return NULL;
	CBaseEntity *pEnt = MSHost_Entity(idx);
	return (pEnt && pEnt->IsPlayer()) ? (CBasePlayer *)pEnt : NULL;
}

bool MSGear_On() { return CVAR_GET_FLOAT("msscript_gear") != 0 && CVAR_GET_FLOAT("arp_h9_gear_on") != 0; }
bool MSGear_Bound(CBasePlayer *pPlayer)
{
	int idx = pPlayer->entindex();
	return idx >= 1 && idx <= MAXPLAYERS && pPlayer->m_GearLinked && s_Gear[idx].Bound;
}

int MSGear_Grenades(CBasePlayer *pPlayer)
{
	int idx = pPlayer->entindex();
	return idx >= 1 && idx <= MAXPLAYERS && pPlayer->m_GearLinked ? s_Gear[idx].Grenades : 0;
}

// A command of ARP_Inventory's and its answer. The arguments of a command that is being carried out do not outlive it
bool MSCharLink_Ready(CBasePlayer *pPlayer);
int MSGear_Ask(const char *pszCommand)
{
	char szLine[512];
	_snprintf(szLine, sizeof(szLine) - 2, "%s", pszCommand);
	szLine[sizeof(szLine) - 2] = 0;
	strcat(szLine, "\n");
	CVAR_SET_STRING("arp_h9_gear_got", "0");
	SERVER_COMMAND(szLine);
	SERVER_EXECUTE();
	return (int)CVAR_GET_FLOAT("arp_h9_gear_got");
}

msstring MSGear_Key(const char *pszKind, unsigned Roll, unsigned State)
{
	const msitemkind_t *pKind = MSItem_Kind(pszKind);
	if (pKind && Str(pKind->Belonging)[0])
		return pKind->Belonging; // an item of Apollo RP's own
	char sz[96];
	_snprintf(sz, sizeof(sz) - 1, State ? "%s#%x-%x" : "%s#%x", pKind ? Str(pKind->Script) : pszKind, Roll, State & 255);
	sz[sizeof(sz) - 1] = 0;
	return sz;
}
// What a key names
struct gearitem_t
{
	msstring Kind;
	unsigned Roll, State;
	int Count;
};
static msstring KeyOf(gearitem_t &Item) { return MSGear_Key(Item.Kind, Item.Roll, Item.State); }
static bool ReadKey(const char *pszKey, gearitem_t &Item)
{
	char sz[96];
	_snprintf(sz, sizeof(sz) - 1, "%s", pszKey ? pszKey : "");
	sz[sizeof(sz) - 1] = 0;
	char *pHash = strchr(sz, '#');
	if (!pHash || pHash == sz)
		return false;
	*pHash = 0;
	Item.Kind = sz;
	char *pEnd = NULL;
	Item.Roll = (unsigned)strtoul(pHash + 1, &pEnd, 16);
	Item.State = pEnd && *pEnd == '-' ? (unsigned)strtoul(pEnd + 1, NULL, 16) & 255 : 0;
	Item.Count = 0;
	return true;
}

static bool Is(CBasePlayer::invcell_t &Cell, gearitem_t &Item)
{
	return Cell.Count > 0 && Cell.Roll == Item.Roll && Cell.State == Item.State && !stricmp(Cell.Kind.c_str(), Item.Kind.c_str());
}
static int CellOf(CBasePlayer *pPlayer, gearitem_t &Item)
{
	int First = -1;
	for (int i = 0; i < pPlayer->m_Inventory.size(); i++)
		if (Is(pPlayer->m_Inventory[i], Item))
		{
			if (MSInv_Equipped(pPlayer, i))
				return i;
			if (First < 0)
				First = i;
		}
	return First;
}

// The copy's count of an item: what is too much leaves from the last cells, the equipped one last; what is missing goes into
// its stacks, then into empty cells, and new ones when there are none
static void SetCount(CBasePlayer *pPlayer, gearitem_t &Item, int Count)
{
	const msitemkind_t *pKind = MSItem_Kind(Item.Kind);
	int Stack = Item.Roll || Item.State || !pKind ? 1 : max(1, pKind->Stack);
	int Have = 0;
	for (int i = 0; i < pPlayer->m_Inventory.size(); i++)
		if (Is(pPlayer->m_Inventory[i], Item))
			Have += pPlayer->m_Inventory[i].Count;
	for (int Pass = 0; Pass < 2; Pass++)
		for (int i = pPlayer->m_Inventory.size() - 1; i >= 0 && Have > Count; i--)
		{
			if (!Is(pPlayer->m_Inventory[i], Item) || MSInv_Equipped(pPlayer, i) != (Pass == 1))
				continue;
			int n = min(Have - Count, pPlayer->m_Inventory[i].Count);
			if (Pass == 1)
				MSEquip_Leaving(pPlayer, i, n); // the weapon out of the hands
			Have -= n;
			MSInv_LowerCell(pPlayer, i, n);
		}
	for (int Pass = 0; Pass < 3 && Have < Count; Pass++)
	{
		for (int i = 0; i < pPlayer->m_Inventory.size() && Have < Count; i++)
		{
			CBasePlayer::invcell_t &Cell = pPlayer->m_Inventory[i];
			if (Pass == 0 ? !Is(Cell, Item) : Cell.Count > 0)
				continue;
			if (!Cell.Count)
				Cell.Kind = Item.Kind, Cell.Roll = Item.Roll, Cell.State = Item.State, Cell.Shared = 0;
			int n = min(Count - Have, Stack - Cell.Count);
			if (n <= 0)
				continue;
			Cell.Count += n;
			Have += n;
		}
		if (Pass == 1 && Have < Count)
			MSInv_Grow(pPlayer, pPlayer->m_Inventory.size() + (Count - Have + Stack - 1) / Stack);
	}
	if (Have < Count)
		ALERT(at_console, "msscript: %s has more items than can be equipped from (%s)\n", STRING(pPlayer->pev->netname), Item.Kind.c_str());
}

// All of it is Apollo RP's
static void AllShared(CBasePlayer *pPlayer)
{
	for (int i = 0; i < pPlayer->m_Inventory.size(); i++)
		pPlayer->m_Inventory[i].Shared = pPlayer->m_Inventory[i].Count;
}

//
// inventory.cpp's gives and takes, for a joined character
//
static int Give(CBasePlayer *pPlayer, const char *pszKind, unsigned Roll, unsigned State, int Count)
{
	if (!pPlayer->m_GearLinked)
		return -1;
	int Got = MSGear_Ask(UTIL_VarArgs("arp_h9_gear_give %d \"%s\" %d", pPlayer->entindex(), MSGear_Key(pszKind, Roll, State).c_str(), Count));
	return max(0, Got); // max is a macro
}
static void Take(CBasePlayer *pPlayer, const char *pszKind, unsigned Roll, unsigned State, int Count)
{
	if (pPlayer->m_GearLinked)
		MSGear_Ask(UTIL_VarArgs("arp_h9_gear_take %d \"%s\" %d", pPlayer->entindex(), MSGear_Key(pszKind, Roll, State).c_str(), Count));
}

// One copy of a cell's item gets another state (worn, repaired): another key, in the same cell of both inventories
bool MSGear_Turn(CBasePlayer *pPlayer, int Cell, unsigned State)
{
	if (!pPlayer->m_GearLinked || Cell < 0 || Cell >= pPlayer->m_Inventory.size() || pPlayer->m_Inventory[Cell].Count != 1)
		return false;
	unsigned Was = pPlayer->m_Inventory[Cell].State;
	msstring Kind = pPlayer->m_Inventory[Cell].Kind;
	unsigned Roll = pPlayer->m_Inventory[Cell].Roll;
	pPlayer->m_Inventory[Cell].State = State & 255; // first: the counts that are told in between are right then
	msstring Old = MSGear_Key(Kind, Roll, Was), New = MSGear_Key(Kind, Roll, State);
	if (!MSGear_Ask(UTIL_VarArgs("arp_h9_gear_turn %d \"%s\" \"%s\"", pPlayer->entindex(), Old.c_str(), New.c_str())))
	{
		pPlayer->m_Inventory[Cell].State = Was;
		return false;
	}
	s_Gear[pPlayer->entindex()].NextMarks = 0;
	return true;
}

//
// What ARP_Inventory says and asks
//
static void Answer(const char *psz)
{
	char sz[256]; // no quotes: a cvar's value is a word of a command somewhere
	int n = 0;
	for (; psz && *psz && n < (int)sizeof(sz) - 1; psz++)
		sz[n++] = *psz == '"' || *psz == '\n' || *psz == '\r' ? ' ' : *psz;
	sz[n] = 0;
	CVAR_SET_STRING("msscript_gear_got", sz);
}
static CBasePlayer *Named() { return CMD_ARGC() >= 2 ? GearPlayer(atoi(CMD_ARGV(1))) : NULL; }

static void Cmd_Begin()
{
	CBasePlayer *pPlayer = Named();
	if (!pPlayer)
		return;
	gearstate_t &G = s_Gear[pPlayer->entindex()];
	G.Joining = true;
	G.Keys.clearitems();
	G.Counts.clearitems();
}
static void Cmd_Set()
{
	CBasePlayer *pPlayer = Named();
	if (!pPlayer || CMD_ARGC() < 4)
		return;
	gearstate_t &G = s_Gear[pPlayer->entindex()];
	msstring Key = CMD_ARGV(2);
	int Count = atoi(CMD_ARGV(3));
	gearitem_t Item;
	if (Count < 0 || !ReadKey(Key, Item))
		return;
	if (G.Joining)
	{
		G.Keys.add(Key);
		G.Counts.add(Count);
		return;
	}
	if (!pPlayer->m_GearLinked)
		return;
	SetCount(pPlayer, Item, Count);
	AllShared(pPlayer);
	G.NextMarks = 0;
}
// The list is complete: the copy becomes it, and what the character had of its own is added to it
static void Cmd_End()
{
	CBasePlayer *pPlayer = Named();
	if (!pPlayer)
		return;
	int idx = pPlayer->entindex();
	gearstate_t &G = s_Gear[idx];
	if (!G.Joining)
		return;
	G.Joining = false;
	if (pPlayer->m_CharacterState != CHARSTATE_LOADED)
		return;
	// its own part, and what is equipped
	mslist<gearitem_t> Own;
	int Equipped[MSSLOTS + 1];
	gearitem_t Held[MSSLOTS + 1];
	for (int e = 0; e <= MSSLOTS; e++)
	{
		Equipped[e] = e < MSSLOTS ? pPlayer->m_SlotCell[e] : pPlayer->m_WornCell;
		Held[e].Count = 0;
		if (Equipped[e] >= 0 && Equipped[e] < pPlayer->m_Inventory.size() && pPlayer->m_Inventory[Equipped[e]].Count > 0)
		{
			CBasePlayer::invcell_t &Cell = pPlayer->m_Inventory[Equipped[e]];
			Held[e].Kind = Cell.Kind, Held[e].Roll = Cell.Roll, Held[e].State = Cell.State, Held[e].Count = 1;
		}
		else
		{
			// what was equipped when Apollo RP's items left the cells (a map without it, a character loaded before it ran: MSInv_DropShared)
			msstring Away = MSInv_Away(pPlayer, e, Held[e].Roll, Held[e].State);
			if (Away.len())
				Held[e].Kind = Away, Held[e].Count = 1;
		}
	}
	MSInv_AwayClear(pPlayer);
	// The starting kit of a character made a moment ago: what its player has already is not given a second time, or making
	// characters would make weapons
	mslist<msstring> Had;
	for (int k = 0; pPlayer->m_GearFresh && k < G.Keys.size(); k++)
	{
		gearitem_t Item;
		if (G.Counts[k] > 0 && ReadKey(G.Keys[k], Item))
			Had.add(Item.Kind);
	}
	pPlayer->m_GearFresh = false;
	for (int i = 0; i < pPlayer->m_Inventory.size(); i++)
	{
		CBasePlayer::invcell_t &Cell = pPlayer->m_Inventory[i];
		if (Cell.Count <= max(0, Cell.Shared))
			continue;
		gearitem_t One;
		One.Kind = Cell.Kind, One.Roll = Cell.Roll, One.State = Cell.State, One.Count = Cell.Count - max(0, Cell.Shared);
		bool Has = false;
		for (int h = 0; h < Had.size() && !Has; h++)
			Has = !stricmp(Had[h].c_str(), One.Kind.c_str());
		if (!Has)
			Own.add(One);
	}
	// a fresh copy: nothing equipped while it is made, so no weapon leaves the hands
	MSInv_New(pPlayer);
	for (int k = 0; k < G.Keys.size(); k++)
	{
		gearitem_t Item;
		if (ReadKey(G.Keys[k], Item))
			SetCount(pPlayer, Item, G.Counts[k]);
	}
	G.Keys.clearitems();
	G.Counts.clearitems();
	pPlayer->m_GearLinked = true;
	for (int o = 0; o < Own.size(); o++)
	{
		int Got = MSGear_Ask(UTIL_VarArgs("arp_h9_gear_give %d \"%s\" %d 1", idx, KeyOf(Own[o]).c_str(), Own[o].Count));
		ALERT(at_console, "msscript: %s: %d of %d %s into the one inventory\n", STRING(pPlayer->pev->netname), Got, Own[o].Count, Own[o].Kind.c_str());
	}
	for (int e = 0; e <= MSSLOTS; e++)
	{
		int Cell = -1;
		for (int i = 0; Held[e].Count && i < pPlayer->m_Inventory.size() && Cell < 0; i++)
			if (Is(pPlayer->m_Inventory[i], Held[e]) && !MSInv_Equipped(pPlayer, i))
				Cell = i;
		for (int i = 0; Held[e].Count && i < pPlayer->m_Inventory.size() && Cell < 0; i++) // the kit's, which it had already: that one
			if (pPlayer->m_Inventory[i].Count > 0 && !stricmp(pPlayer->m_Inventory[i].Kind.c_str(), Held[e].Kind.c_str()) && !MSInv_Equipped(pPlayer, i))
				Cell = i;
		(e < MSSLOTS ? pPlayer->m_SlotCell[e] : pPlayer->m_WornCell) = Cell;
	}
	AllShared(pPlayer);
	G.Marks = "?";
	G.NextMarks = 0;
	if (Own.size())
	{
		MSGear_Ask(UTIL_VarArgs("arp_h9_gear_save %d", idx));
		MSHost_CharacterSave(pPlayer);
	}
}

// What is equipped changed: Apollo RP saves the character now (with ARP_H9Central, its adventure part goes to the central database with it)
void MSGear_SaveNow(CBasePlayer *pPlayer)
{
	if (pPlayer->m_GearLinked && !s_Gear[pPlayer->entindex()].Joining)
		MSGear_Ask(UTIL_VarArgs("arp_h9_gear_save %d", pPlayer->entindex()));
}

void MSGear_Unlink(CBasePlayer *pPlayer)
{
	if (!pPlayer->m_GearLinked)
		return;
	pPlayer->m_Gold = (int)pPlayer->m_Gold - pPlayer->m_GoldShared;
	pPlayer->m_GoldShared = 0;
	pPlayer->m_GearLinked = false;
	AllShared(pPlayer);
}
static void Cmd_Off()
{
	CBasePlayer *pPlayer = Named();
	if (!pPlayer)
		return;
	s_Gear[pPlayer->entindex()].Joining = false;
	MSGear_Unlink(pPlayer);
}

static void Cmd_Info()
{
	msstring Key = CMD_ARGV(1);
	gearitem_t Item;
	const msitemkind_t *pKind = ReadKey(Key, Item) ? MSItem_Kind(Item.Kind) : NULL;
	if (!pKind || Str(pKind->Belonging)[0])
	{
		Answer("");
		return;
	}
	msstring Name = MSRoll_Name(pKind, Item.Roll), Desc = MSState_Text(pKind, Item.State) + Str(pKind->Desc);
	char sz[256];
	_snprintf(sz, sizeof(sz) - 1, "%d|%d|%.32s|%.32s|%.63s", Item.Roll || Item.State ? 1 : max(1, pKind->Stack), MSRoll_Tier(Item.Roll) + 1, Name.c_str(), Str(pKind->Name), Desc.c_str());
	sz[sizeof(sz) - 1] = 0;
	Answer(sz);
}
// "msscript_gear_make script": whether copies of it have grades: 1, and a condition; 2 (an implant), no condition; 0 neither.
// "msscript_gear_make script tier lift condition mounted": a new copy of that tier (0 Worn to 4 Singular), its rating about lift percent up the tier's
// band, of that condition in percent, with that mounted on it (MSSTATE_ATTACH; a gun's only, and only what that gun takes): its key, "" when there is none.
// ARP_H9Craft's benches make gear with it; nobody is given anything here. The copy is marked as bench-made (rolls.h MSRoll_AtBench)
static void Cmd_Make()
{
	msstring Script = CMD_ARGV(1);
	const msitemkind_t *pKind = MSItem_Kind(Script);
	if (!pKind || Str(pKind->Belonging)[0] || !MSRoll_Rollable(pKind))
	{
		Answer(CMD_ARGC() < 3 ? "0" : "");
		return;
	}
	bool Wears = pKind->Type != MSITEM_IMPLANT;
	if (CMD_ARGC() < 3)
	{
		Answer(Wears ? "1" : "2");
		return;
	}
	int Tier = max(0, min(atoi(CMD_ARGV(2)), MSTIERS - 1)), Lift = max(0, min(atoi(CMD_ARGV(3)), 100));
	int Condition = CMD_ARGC() > 4 ? max(0, min(atoi(CMD_ARGV(4)), 100)) : 100;
	unsigned Mounted = CMD_ARGC() > 5 && pKind->TSWeapon > 0 ? atoi(CMD_ARGV(5)) & MSSTATE_ATTACH : 0;
	const mstier_t &T = g_MSTiers[Tier];
	unsigned Roll = MSRoll_AtBench(MSRoll_New(pKind, T.RatingLo + (T.RatingHi - T.RatingLo) * Lift / 100, Tier));
	unsigned State = Wears ? (unsigned)((100 - Condition) * MSSTATE_WEAR_MAX + 50) / 100 << MSSTATE_WEAR_SHIFT | Mounted : 0;
	Answer(Roll ? MSGear_Key(Script, Roll, State).c_str() : "");
}
static void Cmd_Use()
{
	CBasePlayer *pPlayer = Named();
	msstring Key = CMD_ARGV(2), Said;
	gearitem_t Item;
	int Cell = pPlayer && pPlayer->m_GearLinked && ReadKey(Key, Item) ? CellOf(pPlayer, Item) : -1;
	if (Cell < 0)
	{
		Answer("1 You cannot use that now.");
		return;
	}
	bool Done = MSEquip_Use(pPlayer, Cell, Said);
	s_Gear[pPlayer->entindex()].NextMarks = 0;
	Answer((msstring(Done ? "0 " : "1 ") + Said).c_str());
}
static void Cmd_Detail()
{
	CBasePlayer *pPlayer = Named();
	msstring Key = CMD_ARGV(2);
	int Number = atoi(CMD_ARGV(3));
	gearitem_t Item;
	const msitemkind_t *pKind = ReadKey(Key, Item) ? MSItem_Kind(Item.Kind) : NULL;
	if (pPlayer && pKind && Item.Roll)
		MSInvWindow_Detail(pPlayer, Number, pKind, Item.Roll);
	Answer(pKind ? (MSState_Text(pKind, Item.State) + Str(pKind->Desc)).c_str() : "");
}
static void Cmd_Opened()
{
	if (CBasePlayer *pPlayer = Named())
		MSInvWindow_Opened(pPlayer);
}
static void Cmd_Other()
{
	if (CBasePlayer *pPlayer = Named())
	{
		MSInvWindow_LetGo(pPlayer);
		MSChests_Close(pPlayer, -1);
	}
}
// "msscript_gear_hand P": the gear in the hands goes back into the inventory. 1 and its name, or "0": what is held is no gear
static void Cmd_Hand()
{
	CBasePlayer *pPlayer = Named();
	int Cell = pPlayer && pPlayer->m_GearLinked ? MSEquip_HandCell(pPlayer) : -1;
	if (Cell < 0)
	{
		Answer("0");
		return;
	}
	msstring Said;
	MSEquip_Use(pPlayer, Cell, Said);
	s_Gear[pPlayer->entindex()].NextMarks = 0;
	Answer((msstring("1 ") + Said).c_str());
}
// "msscript_gear_gun P weapon mounted" (ARP_TS): Apollo RP's item of a TS weapon is used. It becomes gear, of the grade Sound and as
// new, and is taken out: "0 text". "1 text": it cannot be, and the item stays what it is. "": there is no gear of it here
static void Cmd_Gun()
{
	CBasePlayer *pPlayer = Named();
	int Weapon = atoi(CMD_ARGV(2)), Attach = atoi(CMD_ARGV(3)) & MSSTATE_ATTACH;
	const char *pszKind = MSEquip_ItemOf(Weapon);
	const msitemkind_t *pKind = pszKind ? MSItem_Kind(pszKind) : NULL;
	// on a roleplay map a blade of Apollo RP's stays TS's own, which can be thrown
	if (!pPlayer || !pPlayer->m_GearLinked || !pKind || (pKind->Blade > 0 && MSHost_Mode() == MSMODE_RP))
	{
		Answer("");
		return;
	}
	if (pPlayer->pev->deadflag != DEAD_NO || pPlayer->pev->health <= 0)
		Answer("1 Not while dead.");
	else if (s_Gear[pPlayer->entindex()].Bound)
		Answer("1 Your hands are not free.");
	else if (MSEquip_HoldsOwn(pPlayer, Weapon))
		Answer((msstring("1 You hold a weapon like the ") + Str(pKind->Name) + " already. Store that one first.").c_str());
	else
	{
		unsigned Roll = MSRoll_New(pKind, MSRoll_Power(pPlayer), MSTIER_SOUND), State = pKind->TSWeapon > 0 ? Attach & ~MSEquip_Builtin(Weapon) : 0;
		msstring Key = MSGear_Key(pszKind, Roll, State), Said;
		gearitem_t Item;
		ReadKey(Key.c_str(), Item);
		// over the limit of cells: the item it was leaves a moment later
		int Got = MSGear_Ask(UTIL_VarArgs("arp_h9_gear_give %d \"%s\" 1 1", pPlayer->entindex(), Key.c_str()));
		int Cell = -1;
		for (int i = 0; Got > 0 && i < pPlayer->m_Inventory.size(); i++)
			if (Is(pPlayer->m_Inventory[i], Item) && !MSInv_Equipped(pPlayer, i))
				Cell = i;
		if (Cell < 0)
		{
			Answer("1 You cannot use that now.");
			return;
		}
		bool Done = MSEquip_Use(pPlayer, Cell, Said);
		if (!Done)
			MSInv_TakeCell(pPlayer, Cell, 1);
		s_Gear[pPlayer->entindex()].NextMarks = 0;
		Answer((msstring(Done ? "0 " : "1 ") + Said).c_str());
	}
}
// A weapon found (equip.cpp) as an item of the inventory: its cell, -1 without room for it
int MSGear_Found(CBasePlayer *pPlayer, const char *pszKind, unsigned Roll, unsigned State)
{
	gearitem_t Item;
	if (!ReadKey(MSGear_Key(pszKind, Roll, State).c_str(), Item) || Give(pPlayer, pszKind, Roll, State, 1) < 1)
		return -1;
	for (int i = pPlayer->m_Inventory.size() - 1; i >= 0; i--)
		if (Is(pPlayer->m_Inventory[i], Item) && !MSInv_Equipped(pPlayer, i))
		{
			s_Gear[pPlayer->entindex()].NextMarks = 0;
			return i;
		}
	return -1;
}
// The drop key: ARP_Inventory drops it as its window does, and says why when it cannot; the weapon leaves the hands with the count
void MSGear_Drop(CBasePlayer *pPlayer, int Cell)
{
	if (!pPlayer->m_GearLinked || Cell < 0 || Cell >= pPlayer->m_Inventory.size() || pPlayer->m_Inventory[Cell].Count < 1)
		return;
	CBasePlayer::invcell_t &c = pPlayer->m_Inventory[Cell];
	MSGear_Ask(UTIL_VarArgs("arp_h9_gear_drop %d \"%s\"", pPlayer->entindex(), MSGear_Key(c.Kind, c.Roll, c.State).c_str()));
	s_Gear[pPlayer->entindex()].NextMarks = 0;
}
// "msscript_gear_box P" (ARP_TS): a box of Apollo RP's ammunition is used on an adventure map: "0 text", or "1 text" and it is kept
static void Cmd_Box()
{
	CBasePlayer *pPlayer = Named();
	msstring Said = "You cannot use that now.";
	bool Done = pPlayer && pPlayer->m_GearLinked && MSHost_Mode() != MSMODE_RP && MSEquip_Box(pPlayer, Said);
	Answer((msstring(Done ? "0 " : "1 ") + Said).c_str());
}
// "msscript_gear_nades P n": so many grenades are in his inventory now
static void Cmd_Nades()
{
	CBasePlayer *pPlayer = Named();
	if (pPlayer && CMD_ARGC() >= 3)
		s_Gear[pPlayer->entindex()].Grenades = max(0, atoi(CMD_ARGV(2)));
}
// "msscript_gear_throw P" (ARP_TS): the grenade is used in the inventory of an adventure map: "0" thrown, "1 text" it is kept
static void Cmd_Throw()
{
	CBasePlayer *pPlayer = Named();
	msstring Said = "You cannot use that now.";
	bool Done = pPlayer && pPlayer->m_GearLinked && MSAbility_ThrowCarried(pPlayer, false, Said);
	Answer(Done ? "0" : (msstring("1 ") + Said).c_str());
}
// "msscript_gear_repair P steps": a Repair Kit is used, on the weapon in hand, or on what is most worn of the rest that is equipped
static void Cmd_Repair()
{
	CBasePlayer *pPlayer = Named();
	int Steps = atoi(CMD_ARGV(2)), Cell = pPlayer && pPlayer->m_GearLinked ? MSEquip_WornOut(pPlayer) : -1;
	if (Cell < 0)
	{
		Answer("1 Nothing you hold or wear needs repair.");
		return;
	}
	unsigned State = MSInv_State(pPlayer, Cell);
	int Wear = (int)MSSTATE_WEAR(State) - max(1, Steps);
	State = (State & MSSTATE_ATTACH) | ((unsigned)max(0, Wear) << MSSTATE_WEAR_SHIFT);
	if (!MSGear_Turn(pPlayer, Cell, State))
	{
		Answer("1 It cannot be repaired now.");
		return;
	}
	msstring Name = MSRoll_Name(MSItem_Kind(pPlayer->m_Inventory[Cell].Kind), pPlayer->m_Inventory[Cell].Roll);
	Answer(UTIL_VarArgs("0 You repair the %s: condition %d%%.", Name.c_str(), MSState_Condition(State)));
}
// "msscript_gear_worth "key"" (ARP_NPCs, a salesman who buys gear): what the item is worth against the plain item it is, by its
// rating and its condition (salecalc.h), in thousandths: "1000" plain and as new; "" no gear of ours. " 1" after it: it was made at a crafting bench
static void Cmd_Worth()
{
	gearitem_t Item;
	const msitemkind_t *pKind = CMD_ARGC() >= 2 && ReadKey(CMD_ARGV(1), Item) ? MSItem_Kind(Item.Kind) : NULL;
	if (!pKind)
	{
		Answer("");
		return;
	}
	const int Rating = Item.Roll ? MSRoll_Rating(pKind, Item.Roll) : MSROLL_PLAIN_RATING;
	Answer(UTIL_VarArgs("%d%s", (int)(MSSale_Worth(Rating, (int)MSSTATE_WEAR(Item.State)) * 1000.0f + 0.5f), MSRoll_BenchMade(Item.Roll) ? " 1" : ""));
}
// "msscript_gear_wear P cell steps": a test
static void Cmd_Wear()
{
	CBasePlayer *pPlayer = Named();
	int Cell = atoi(CMD_ARGV(2)), Wear = max(0, min(atoi(CMD_ARGV(3)), MSSTATE_WEAR_MAX));
	Answer(pPlayer && MSGear_Turn(pPlayer, Cell, (MSInv_State(pPlayer, Cell) & MSSTATE_ATTACH) | ((unsigned)Wear << MSSTATE_WEAR_SHIFT)) ? "1" : "0");
}
// "msscript_gear_guns P": the TS weapons in the arsenal that are items of the inventory, " 13 32 ", or " "
static void Cmd_Guns()
{
	CBasePlayer *pPlayer = Named();
	msstring List = MSEquip_GearWeapons(CMD_ARGC() >= 2 ? atoi(CMD_ARGV(1)) : 0, pPlayer);
	Answer(List.c_str());
}
static msstring CellKey(CBasePlayer *pPlayer, int Cell)
{
	return MSGear_Key(pPlayer->m_Inventory[Cell].Kind, pPlayer->m_Inventory[Cell].Roll, pPlayer->m_Inventory[Cell].State);
}
// "msscript_gear_free P 0|1": cuffed or jailed, 0: what is equipped goes out of the hands, and nothing is equipped
static void Cmd_Free()
{
	CBasePlayer *pPlayer = Named();
	if (!pPlayer || CMD_ARGC() < 3)
		return;
	gearstate_t &G = s_Gear[pPlayer->entindex()];
	bool Was = G.Bound;
	G.Bound = !atoi(CMD_ARGV(2));
	if (!pPlayer->m_GearLinked || G.Bound == Was)
		return;
	G.NextMarks = 0;
	bool Adventure = MSHost_Mode() == MSMODE_ADVENTURE;
	if (G.Bound)
	{
		for (int s = 0; s < MSSLOTS; s++)
		{
			int Cell = pPlayer->m_SlotCell[s];
			G.Held[s] = Adventure && Cell >= 0 && Cell < pPlayer->m_Inventory.size() && pPlayer->m_Inventory[Cell].Count > 0 ? CellKey(pPlayer, Cell) : msstring("");
		}
		MSEquip_PutAway(pPlayer);
		return;
	}
	// let go on an adventure map: what he still has of it is equipped again, the first slot last, which is the one in hand then
	for (int s = MSSLOTS - 1; s >= 0; s--)
	{
		for (int i = 0; Adventure && Str(G.Held[s])[0] && pPlayer->m_SlotCell[s] < 0 && i < pPlayer->m_Inventory.size(); i++)
			if (pPlayer->m_Inventory[i].Count > 0 && !MSInv_Equipped(pPlayer, i) && !strcmp(CellKey(pPlayer, i).c_str(), Str(G.Held[s])))
			{
				msstring Said;
				MSEquip_Use(pPlayer, i, Said);
				break;
			}
		G.Held[s] = "";
	}
}
static void Cmd_Wallet()
{
	CBasePlayer *pPlayer = Named();
	// before the list's end too: the wallet is told between them
	if (!pPlayer || CMD_ARGC() < 3 || (!pPlayer->m_GearLinked && !s_Gear[pPlayer->entindex()].Joining) || pPlayer->m_CharacterState != CHARSTATE_LOADED)
		return;
	int Amount = atoi(CMD_ARGV(2));
	pPlayer->m_Gold = Amount + ((int)pPlayer->m_Gold - pPlayer->m_GoldShared); // what was won here and is not told yet stays
	pPlayer->m_GoldShared = Amount;
}

// "msscript_gear_show P": the copy, for a test
static void Cmd_Show()
{
	CBasePlayer *pPlayer = Named();
	if (!pPlayer)
		return;
	SERVER_PRINT(UTIL_VarArgs("msgear: player %d linked %d gold %d shared %d bound %d cells %d\n", pPlayer->entindex(), pPlayer->m_GearLinked ? 1 : 0, (int)pPlayer->m_Gold,
		pPlayer->m_GoldShared, s_Gear[pPlayer->entindex()].Bound ? 1 : 0, (int)pPlayer->m_Inventory.size()));
	for (int i = 0; i < pPlayer->m_Inventory.size(); i++)
		if (pPlayer->m_Inventory[i].Count > 0)
		{
			msstring Key = MSGear_Key(pPlayer->m_Inventory[i].Kind, pPlayer->m_Inventory[i].Roll, pPlayer->m_Inventory[i].State);
			SERVER_PRINT(UTIL_VarArgs("msgear:  %d %s x%d own %d slot %d worn %d\n", i, Key.c_str(), pPlayer->m_Inventory[i].Count,
				pPlayer->m_Inventory[i].Count - pPlayer->m_Inventory[i].Shared, MSInv_SlotOf(pPlayer, i), pPlayer->m_WornCell == i ? 1 : 0));
		}
}

void MSGear_Register()
{
	CVAR_REGISTER(&s_GearCvar);
	CVAR_REGISTER(&s_GotCvar);
	REG_SVR_COMMAND("msscript_gear_begin", Cmd_Begin);
	REG_SVR_COMMAND("msscript_gear_set", Cmd_Set);
	REG_SVR_COMMAND("msscript_gear_end", Cmd_End);
	REG_SVR_COMMAND("msscript_gear_off", Cmd_Off);
	REG_SVR_COMMAND("msscript_gear_info", Cmd_Info);
	REG_SVR_COMMAND("msscript_gear_make", Cmd_Make);
	REG_SVR_COMMAND("msscript_gear_use", Cmd_Use);
	REG_SVR_COMMAND("msscript_gear_detail", Cmd_Detail);
	REG_SVR_COMMAND("msscript_gear_opened", Cmd_Opened);
	REG_SVR_COMMAND("msscript_gear_other", Cmd_Other);
	REG_SVR_COMMAND("msscript_gear_hand", Cmd_Hand);
	REG_SVR_COMMAND("msscript_gear_free", Cmd_Free);
	REG_SVR_COMMAND("msscript_gear_guns", Cmd_Guns);
	REG_SVR_COMMAND("msscript_gear_gun", Cmd_Gun);
	REG_SVR_COMMAND("msscript_gear_box", Cmd_Box);
	REG_SVR_COMMAND("msscript_gear_nades", Cmd_Nades);
	REG_SVR_COMMAND("msscript_gear_throw", Cmd_Throw);
	REG_SVR_COMMAND("msscript_gear_repair", Cmd_Repair);
	REG_SVR_COMMAND("msscript_gear_wear", Cmd_Wear);
	REG_SVR_COMMAND("msscript_gear_worth", Cmd_Worth);
	REG_SVR_COMMAND("msscript_wallet", Cmd_Wallet);
	REG_SVR_COMMAND("msscript_gear_show", Cmd_Show);
	g_pfnMSGearGive = Give;
	g_pfnMSGearTake = Take;
}

static void Reset(gearstate_t &G)
{
	G.Joining = G.Bound = false;
	G.NextTry = G.NextMarks = 0;
	G.Marks = "?";
	G.Keys.clearitems();
	G.Counts.clearitems();
}
void MSGear_MapStart()
{
	CVAR_SET_FLOAT("arp_h9_gear_on", 0); // ARP_Inventory says it again, on a map it runs on
	g_MSGearOn = false;
	for (int i = 0; i <= MAXPLAYERS; i++)
		Reset(s_Gear[i]);
}
void MSGear_Left(edict_t *pEdict)
{
	int idx = ENTINDEX(pEdict);
	if (idx >= 1 && idx <= MAXPLAYERS)
		Reset(s_Gear[idx]);
}

bool MSProbe_Bots(); // monprobe.cpp: a test, with bots as the players

// What is equipped, for the marks on the window's cells
static void TellMarks(CBasePlayer *pPlayer, gearstate_t &G)
{
	msstring Marks;
	for (int e = 0; e <= MSSLOTS; e++)
	{
		int Cell = e < MSSLOTS ? pPlayer->m_SlotCell[e] : pPlayer->m_WornCell;
		if (Cell < 0 || Cell >= pPlayer->m_Inventory.size() || pPlayer->m_Inventory[Cell].Count < 1)
			continue;
		if (Marks.len())
			Marks += " ";
		Marks += MSGear_Key(pPlayer->m_Inventory[Cell].Kind, pPlayer->m_Inventory[Cell].Roll, pPlayer->m_Inventory[Cell].State);
		Marks += e < MSSLOTS ? ":1" : ":2";
	}
	if (Marks == G.Marks.c_str())
		return;
	G.Marks = Marks;
	MSGear_Ask(UTIL_VarArgs("arp_h9_gear_marks %d \"%s\"", pPlayer->entindex(), Marks.c_str()));
}

// Every frame: a loaded character is joined, gold won or paid here goes to the wallet, the marks follow
void MSGear_Think()
{
	bool On = g_MSGearOn = MSHost_Adventure() && MSGear_On();
	if (!MSHost_Adventure())
		return;
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = GearPlayer(idx);
		if (!pPlayer)
			continue;
		gearstate_t &G = s_Gear[idx];
		if (!On)
		{
			MSGear_Unlink(pPlayer);
			continue;
		}
		if (pPlayer->m_CharacterState != CHARSTATE_LOADED || (FBitSet(pPlayer->pev->flags, FL_FAKECLIENT) && !MSProbe_Bots()))
			continue;
		if (G.NextTry > gpGlobals->time + 5 || G.NextMarks > gpGlobals->time + 5) // a new map's clock
			G.NextTry = G.NextMarks = 0;
		if (!pPlayer->m_GearLinked)
		{
			if (gpGlobals->time < G.NextTry || !MSCharLink_Ready(pPlayer)) // Apollo RP still has another character's items (charlink.cpp)
				continue;
			G.NextTry = gpGlobals->time + GEAR_TRY;
			MSGear_Ask(UTIL_VarArgs("arp_h9_gear_link %d", idx));
			G.Joining = false;
			continue;
		}
		int Own = (int)pPlayer->m_Gold - pPlayer->m_GoldShared;
		if (Own)
		{
			// the answer is msscript_wallet's: taken off first, so that it is not counted twice; what the wallet did not
			// take (it does not go below nothing) is gone
			pPlayer->m_Gold = pPlayer->m_GoldShared;
			MSGear_Ask(UTIL_VarArgs("arp_h9_wallet %d %d", idx, Own));
		}
		if (gpGlobals->time >= G.NextMarks)
		{
			G.NextMarks = gpGlobals->time + 0.25f;
			TellMarks(pPlayer, G);
		}
	}
}
