// msscript: chests on an adventure map, as Classic's. A chest is a scripted entity (a monster's script: chests/...) that
// answers the use key with game_playerused (CMSMonster::Used), fills a store and offers it to the player (offerstore
// <store> <player> inv <callback>; stores in src/monsters/stores.cpp). The offer is shown in H9's search window (HAVOC 9's
// docs/ARP_INVENTORY.txt, section 9: H9Search, which Apollo RP opens on a handcuffed player), the player's own inventory
// window beside it (invwindow.cpp), and what is taken moves into the character's cells at once (h9inv s take). The
// store's gold, and the chest's own (Classic's chest gold is the vendor's, the store's "gold" line), is the window's money
// row for a game that says _h9vgui 9 (h9inv s money), and is given at once to one that says 8. A game that draws no search
// window is given all that fits, at once. Buying and selling (a vendor's store) are not on an adventure yet.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "Script.h"
#include "../character/inventory.h"
#include "../character/rolls.h"
#include "stores.h"
#include "eventlog.h" // MSEventLog_Notice: the player's lines in the event log

CBaseEntity *MSHost_Entity(int idx);
void *MSHost_Private(edict_t *pent);
bool MSSheet_Supported(edict_t *pEdict);
bool MSInvWindow_Ensure(CBasePlayer *pPlayer);
void MSInvWindow_Kinds(CBasePlayer *pPlayer, const int *pNumbers, int nNumbers);
void MSInvWindow_Note(CBasePlayer *pPlayer, const char *pszText);
void MSPickups_AnnounceRolled(CBasePlayer *pPlayer, const msitemkind_t *pKind, unsigned Roll);

#define SEARCH_OPEN 1
#define SEARCH_SLOTS 2
#define SEARCH_CLOSE 3
#define SEARCH_NOTE 4
#define SEARCH_MONEY 5
#define SEARCH_PROTOCOL 8		// _h9vgui at least this: the game draws the search window (h9_vgui.inc H9VGUI_SEARCH_PROTOCOL)
#define SEARCH_MONEY_PROTOCOL 9 // and at least this: its money row
#define SEARCH_CELLS_MAX 64
#define SEARCH_SLOTS_MSG 40 // cells in one SLOTS message
#define CHEST_REACH 112		// the use key reaches a chest this far from the eyes, as an item on the ground
#define CHEST_RANGE 150		// the window closes farther than this from it (Apollo RP's arp_h9_search_range)
// CLOSE's reasons, as the search's (section 9)
#define CLOSED_BY_PLAYER 0
#define CLOSED_CHEST_GONE 2
#define CLOSED_PLAYER_GONE 3
#define CLOSED_OUT_OF_RANGE 4
#define CLOSED_PLAYER_DEAD 5

struct chestwindow_t
{
	bool Open;
	bool Drawn; // in the search window; false: given at once, and closed at the next look
	CBasePlayer *pPlayer;
	edict_t *pVendor;
	void *pVendorPrivate; // to tell a freed and reused edict from the chest
	msstring Store, Callback;
	int Cells;
	int Changes, Gold; // what the window was sent
	float NextCheck;
};
static chestwindow_t s_Chest[33];
static int s_Msg;

static bool Offer(msstore_t *pStore, CBasePlayer *pPlayer, CMSMonster *pVendor, int Flags, const char *pszCallback);

static void Reset(chestwindow_t &Win)
{
	Win.Open = Win.Drawn = false;
	Win.pPlayer = NULL;
	Win.pVendor = NULL;
	Win.pVendorPrivate = NULL;
	Win.Store = Win.Callback = "";
	Win.Cells = Win.Changes = Win.Gold = 0;
	Win.NextCheck = 0;
}

void MSChests_MapStart()
{
	s_Msg = REG_USER_MSG("H9Search", -1);
	for (int i = 0; i < 33; i++)
		Reset(s_Chest[i]);
	MSStore_ClearAll();
	g_MSStoreOffer = Offer;
}

// The H9 VGUI protocol the player's game says it speaks (0: none, or the panels are off)
static int Protocol(edict_t *pEdict)
{
	if (s_Msg <= 0 || !MSSheet_Supported(pEdict))
		return 0;
	char *pInfo = g_engfuncs.pfnGetInfoKeyBuffer(pEdict);
	const char *psz = pInfo ? g_engfuncs.pfnInfoKeyValue(pInfo, "_h9vgui") : "";
	return psz ? atoi(psz) : 0;
}

static void Begin(edict_t *pEdict, int Op)
{
	MESSAGE_BEGIN(MSG_ONE, s_Msg, NULL, pEdict);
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
static void Note(CBasePlayer *pPlayer, const char *pszText, int Level = 1)
{
	Begin(pPlayer->edict(), SEARCH_NOTE);
	WRITE_BYTE(Level);
	WRITE_STRING(Clean(pszText, 120));
	MESSAGE_END();
}
static const char *NameOf(const msitemkind_t *pKind) { return const_cast<msitemkind_t *>(pKind)->Name.c_str(); }

// The chest the window shows, while it is still there
static CMSMonster *VendorOf(chestwindow_t &Win)
{
	if (!Win.pVendor || Win.pVendor->free || Win.pVendor->pvPrivateData != Win.pVendorPrivate)
		return NULL;
	CBaseEntity *pEnt = (CBaseEntity *)MSHost_Private(Win.pVendor);
	return (pEnt && pEnt->IsMSMonster()) ? (CMSMonster *)pEnt : NULL;
}
// The chest's own gold (its script's "gold"). A monster whose script never set it holds nothing sensible: m_Gold is one of
// Classic's encrypted values (mem_encrypt.h), and a new entity's zeroed memory reads as a large number. Taken as none
#define CHEST_GOLD_MAX 1000000
static int ChestGold(CMSMonster *pVendor)
{
	int Gold = pVendor ? (int)pVendor->m_Gold : 0;
	return Gold > 0 && Gold <= CHEST_GOLD_MAX ? Gold : 0;
}
static int GoldOf(msstore_t *pStore, CMSMonster *pVendor) { return max(pStore->Gold, 0) + ChestGold(pVendor); }

// Gold out of the store, then out of the chest itself
static int TakeGold(msstore_t *pStore, CMSMonster *pVendor, int Amount)
{
	int Taken = min(Amount, max(pStore->Gold, 0));
	pStore->Gold -= Taken;
	if (Taken < Amount && pVendor)
	{
		int FromChest = min(Amount - Taken, ChestGold(pVendor));
		pVendor->m_Gold = (int)pVendor->m_Gold - FromChest;
		Taken += FromChest;
	}
	if (Taken)
		pStore->Changes++;
	return Taken;
}

// The store's entries as the window's cells: the kinds the inventory window's catalog lacks, then SLOTS
static void SendSlots(CBasePlayer *pPlayer, chestwindow_t &Win, msstore_t *pStore)
{
	int Numbers[SEARCH_CELLS_MAX], Counts[SEARCH_CELLS_MAX];
	for (int i = 0; i < Win.Cells; i++)
	{
		const msitemkind_t *pKind = i < pStore->Items.size() && pStore->Items[i].Count > 0 ? MSItem_Kind(pStore->Items[i].Kind) : NULL;
		Numbers[i] = pKind && pKind->Number < 1024 ? pKind->Number : 0;
		Counts[i] = Numbers[i] ? min(pStore->Items[i].Count, 32767) : 0;
	}
	MSInvWindow_Kinds(pPlayer, Numbers, Win.Cells);
	for (int First = 0; First < Win.Cells; First += SEARCH_SLOTS_MSG)
	{
		int n = min(SEARCH_SLOTS_MSG, Win.Cells - First);
		Begin(pPlayer->edict(), SEARCH_SLOTS);
		WRITE_SHORT(First);
		WRITE_BYTE(n);
		for (int i = First; i < First + n; i++)
		{
			WRITE_SHORT(Numbers[i]);
			WRITE_SHORT(Counts[i]);
		}
		MESSAGE_END();
	}
	Win.Changes = pStore->Changes;
}
static void SendMoney(CBasePlayer *pPlayer, chestwindow_t &Win, msstore_t *pStore, CMSMonster *pVendor)
{
	Win.Gold = GoldOf(pStore, pVendor);
	if (Protocol(pPlayer->edict()) < SEARCH_MONEY_PROTOCOL)
		return;
	Begin(pPlayer->edict(), SEARCH_MONEY);
	WRITE_LONG(Win.Gold);
	MESSAGE_END();
}

// The window is over: the chest's script hears it (<callback>_done, as Classic's CMSMonster::Trade ends a trade), and a
// reason of 0 or more is sent as the window's CLOSE (-1: the client closed it, nothing is sent)
void MSChests_Close(CBasePlayer *pPlayer, int Reason)
{
	int idx = pPlayer ? pPlayer->entindex() : 0;
	if (idx < 1 || idx > 32 || !s_Chest[idx].Open)
		return;
	chestwindow_t &Win = s_Chest[idx];
	CMSMonster *pVendor = VendorOf(Win);
	msstring Callback = Win.Callback;
	if (Reason >= 0 && Win.Drawn && Reason != CLOSED_PLAYER_GONE)
	{
		Begin(pPlayer->edict(), SEARCH_CLOSE);
		WRITE_BYTE(Reason);
		MESSAGE_END();
	}
	Reset(Win);
	if (pVendor && Callback.len())
		pVendor->CallScriptEvent(Callback + "_done");
}

// Items out of a chest into the character's cells: a weapon or armour that rolls (rolls.h) is rolled as it is taken, each
// copy on its own near the player's power level, and said in its tier's colour; anything else as MSInv_Give. How many fit
static int GiveFromChest(CBasePlayer *pPlayer, const msitemkind_t *pKind, const char *pszKind, int Count)
{
	if (!MSRoll_Rollable(pKind))
		return MSInv_Give(pPlayer, pszKind, Count);
	int Got = 0;
	for (; Got < Count; Got++)
	{
		unsigned Roll = MSRoll_New(pKind, MSRoll_Power(pPlayer));
		if (MSInv_GiveRolled(pPlayer, pszKind, Roll) < 0)
			break;
		MSPickups_AnnounceRolled(pPlayer, pKind, Roll);
	}
	return Got;
}

// A game that draws no search window: all that fits, now
static void GiveAll(msstore_t *pStore, CBasePlayer *pPlayer, CMSMonster *pVendor)
{
	msstring Got;
	bool Full = false;
	for (int i = 0; i < pStore->Items.size(); i++)
	{
		msstoreitem_t &Item = pStore->Items[i];
		const msitemkind_t *pKind = Item.Count > 0 ? MSItem_Kind(Item.Kind) : NULL;
		if (!pKind)
			continue;
		int n = GiveFromChest(pPlayer, pKind, Item.Kind, Item.Count);
		Full = Full || n < Item.Count;
		if (!n)
			continue;
		Item.Count -= n;
		pStore->Changes++;
		Got += msstring(Got.len() ? ", " : "") + UTIL_VarArgs("%d %s", n, NameOf(pKind));
	}
	int Gold = TakeGold(pStore, pVendor, GoldOf(pStore, pVendor));
	if (Gold)
	{
		pPlayer->GiveGold(Gold, false);
		Got += msstring(Got.len() ? ", " : "") + UTIL_VarArgs("%d credits", Gold);
	}
	edict_t *pEdict = pPlayer->edict();
	if (Got.len())
	{
		MSEventLog_Notice(pEdict, MSLOG_NORMAL, UTIL_VarArgs("You take %s%s", Got.c_str(), Full ? ". You cannot carry the rest" : ""));
		EMIT_SOUND_DYN2(pEdict, CHAN_ITEM, "items/9mmclip1.wav", 1.0f, ATTN_NORM, 0, PITCH_NORM);
	}
	else
		MSEventLog_Notice(pEdict, MSLOG_UNABLE, Full ? "You cannot carry any more" : "It is empty");
}

// offerstore (stores.h): the store in the player's search window, beside their inventory
static bool Offer(msstore_t *pStore, CBasePlayer *pPlayer, CMSMonster *pVendor, int Flags, const char *pszCallback)
{
	int idx = pPlayer->entindex();
	if (idx < 1 || idx > 32 || !MSHost_Adventure() || pPlayer->m_Inventory.size() < 1 || !pPlayer->IsAlive())
		return false;
	if (!FBitSet(Flags, MSSTORE_INV))
	{
		MSEventLog_Notice(pPlayer->edict(), MSLOG_UNABLE, "Trading comes in a later version");
		return false;
	}
	chestwindow_t &Win = s_Chest[idx];
	if (Win.Open && (Win.pVendor != pVendor->edict() || stricmp(Win.Store, pStore->Name)))
		MSChests_Close(pPlayer, -1); // another chest's window: this one replaces it, as a new search replaces one
	Win.Open = true;
	Win.pPlayer = pPlayer;
	Win.pVendor = pVendor->edict();
	Win.pVendorPrivate = Win.pVendor->pvPrivateData;
	Win.Store = pStore->Name;
	Win.Callback = pszCallback ? pszCallback : "";
	Win.NextCheck = gpGlobals->time + 0.25f;

	int Level = Protocol(pPlayer->edict());
	Win.Drawn = Level >= SEARCH_PROTOCOL && MSInvWindow_Ensure(pPlayer);
	if (!Win.Drawn)
	{
		GiveAll(pStore, pPlayer, pVendor); // and closed at the next look, so the chest hears <callback>_done
		Win.NextCheck = gpGlobals->time;
		return true;
	}
	// A game with no money row: the gold is taken at once
	if (Level < SEARCH_MONEY_PROTOCOL)
	{
		int Gold = TakeGold(pStore, pVendor, GoldOf(pStore, pVendor));
		if (Gold)
		{
			pPlayer->GiveGold(Gold, false);
			MSEventLog_Notice(pPlayer->edict(), MSLOG_NORMAL, UTIL_VarArgs("You pick up %d credits", Gold));
		}
	}
	Win.Cells = max(8, min((pStore->Items.size() + 7) / 8 * 8, SEARCH_CELLS_MAX));
	Begin(pPlayer->edict(), SEARCH_OPEN);
	WRITE_BYTE(0); // flags: within its limit
	WRITE_SHORT(Win.Cells);
	WRITE_STRING(Clean(pVendor->DisplayName(), 32));
	MESSAGE_END();
	SendSlots(pPlayer, Win, pStore);
	SendMoney(pPlayer, Win, pStore, pVendor);
	bool Empty = !GoldOf(pStore, pVendor);
	for (int i = 0; i < pStore->Items.size() && Empty; i++)
		Empty = pStore->Items[i].Count <= 0;
	if (Empty)
		Note(pPlayer, "It is empty.", 0);
	return true;
}

// "h9inv s take <cell> <n>", "h9inv s money <n>", "h9inv s close" (invwindow.cpp passes them on). Every argument is
// checked; a refusal changes nothing and is said in the search window's status row
void MSChests_Command(CBasePlayer *pPlayer)
{
	int idx = pPlayer->entindex();
	if (idx < 1 || idx > 32)
		return;
	chestwindow_t &Win = s_Chest[idx];
	const char *pszOp = CMD_ARGV(2);
	if (!stricmp(pszOp, "close"))
	{
		MSChests_Close(pPlayer, -1);
		return;
	}
	if (!Win.Open || !Win.Drawn)
	{
		MSInvWindow_Note(pPlayer, "You are not searching anything.");
		return;
	}
	CMSMonster *pVendor = VendorOf(Win);
	msstore_t *pStore = MSStore_Get(Win.Store);
	if (!pVendor || !pStore || !pPlayer->IsAlive())
	{
		MSChests_Close(pPlayer, pPlayer->IsAlive() ? CLOSED_CHEST_GONE : CLOSED_PLAYER_DEAD);
		return;
	}
	if ((pVendor->Center() - pPlayer->pev->origin).Length() > CHEST_RANGE)
	{
		MSChests_Close(pPlayer, CLOSED_OUT_OF_RANGE);
		return;
	}
	bool Take = !stricmp(pszOp, "take"), Money = !stricmp(pszOp, "money");
	const char *pszCount = CMD_ARGV(Take ? 4 : 3);
	if ((!Take && !Money) || CMD_ARGC() < (Take ? 5 : 4))
	{
		Note(pPlayer, "That cannot be done.");
		return;
	}
	if (!isdigit((unsigned char)pszCount[0]) || (Take && !isdigit((unsigned char)CMD_ARGV(3)[0])) || atoi(pszCount) < 1)
	{
		Note(pPlayer, "That is not a number.");
		return;
	}
	int Want = atoi(pszCount);
	edict_t *pEdict = pPlayer->edict();
	if (Money)
	{
		int Gold = TakeGold(pStore, pVendor, Want);
		if (!Gold)
		{
			Note(pPlayer, "There are no credits in it.");
			return;
		}
		pPlayer->GiveGold(Gold, false);
		Note(pPlayer, UTIL_VarArgs("You took %d credits.", Gold), 0);
		EMIT_SOUND_DYN2(pEdict, CHAN_ITEM, "items/9mmclip1.wav", 1.0f, ATTN_NORM, 0, PITCH_NORM);
		SendMoney(pPlayer, Win, pStore, pVendor);
		return;
	}
	int Cell = atoi(CMD_ARGV(3));
	msstoreitem_t *pItem = Cell >= 0 && Cell < Win.Cells && Cell < pStore->Items.size() ? &pStore->Items[Cell] : NULL;
	const msitemkind_t *pKind = pItem && pItem->Count > 0 ? MSItem_Kind(pItem->Kind) : NULL;
	if (!pKind)
	{
		Note(pPlayer, "That cell is empty.");
		return;
	}
	if (Want > pItem->Count)
	{
		Note(pPlayer, "There are not that many.");
		return;
	}
	int Got = GiveFromChest(pPlayer, pKind, pItem->Kind, Want);
	if (!Got)
	{
		Note(pPlayer, "Your inventory is full.");
		return;
	}
	pItem->Count -= Got;
	pStore->Changes++;
	if (Got < Want)
		Note(pPlayer, UTIL_VarArgs("You took %d of %d %s. Your inventory is full.", Got, Want, NameOf(pKind)), 0);
	else
		Note(pPlayer, UTIL_VarArgs("You took %d %s.", Got, NameOf(pKind)), 0);
	EMIT_SOUND_DYN2(pEdict, CHAN_ITEM, "items/9mmclip1.wav", 1.0f, ATTN_NORM, 0, PITCH_NORM);
	SendSlots(pPlayer, Win, pStore); // the inventory window follows its own cells (invwindow.cpp's look twice a second)
}

// Four times a second: a window whose player or chest is gone, dead or too far closes; one whose store changed (the
// chest's script added to it) is sent again
void MSChests_Think()
{
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= 32; idx++)
	{
		chestwindow_t &Win = s_Chest[idx];
		if (!Win.Open || gpGlobals->time < Win.NextCheck)
			continue;
		Win.NextCheck = gpGlobals->time + 0.25f;
		CBaseEntity *pNow = MSHost_Entity(idx);
		CBasePlayer *pPlayer = Win.pPlayer;
		if (!pNow || pNow != pPlayer)
		{
			// The player left: nothing is sent, the chest still hears the end
			CMSMonster *pVendor = VendorOf(Win);
			msstring Callback = Win.Callback;
			Reset(Win);
			if (pVendor && Callback.len())
				pVendor->CallScriptEvent(Callback + "_done");
			continue;
		}
		if (!Win.Drawn)
		{
			MSChests_Close(pPlayer, -1);
			continue;
		}
		CMSMonster *pVendor = VendorOf(Win);
		msstore_t *pStore = MSStore_Get(Win.Store);
		if (!pPlayer->IsAlive())
			MSChests_Close(pPlayer, CLOSED_PLAYER_DEAD);
		else if (!pVendor || !pStore || !pVendor->IsAlive())
			MSChests_Close(pPlayer, CLOSED_CHEST_GONE);
		else if ((pVendor->Center() - pPlayer->pev->origin).Length() > CHEST_RANGE)
			MSChests_Close(pPlayer, CLOSED_OUT_OF_RANGE);
		else
		{
			if (pStore->Changes != Win.Changes)
				SendSlots(pPlayer, Win, pStore);
			if (GoldOf(pStore, pVendor) != Win.Gold)
				SendMoney(pPlayer, Win, pStore, pVendor);
		}
	}
}

// The use key on a chest: the nearest scripted entity looked at, within reach and in sight, that answers it
// (game_playerused) is used, as Classic's player uses a monster (CMSMonster::Used). False: nothing to use
bool MSChests_Use(CBasePlayer *pPlayer, const Vector &Eyes)
{
	edict_t *pEdict = pPlayer->edict();
	CMSMonster *pBest = NULL;
	float BestScore = 0;
	for (int i = gpGlobals->maxClients + 1; i < MSHOST_MAX_ENTS && i < gpGlobals->maxEntities; i++)
	{
		CBaseEntity *pEnt = MSHost_Entity(i);
		if (!pEnt || !pEnt->IsMSMonster() || pEnt->IsPlayer() || !pEnt->IsAlive())
			continue;
		CMSMonster *pMonster = (CMSMonster *)pEnt;
		Vector To = pMonster->Center() - Eyes;
		float Dist = To.Length();
		if (Dist > CHEST_REACH)
			continue;
		float Facing = Dist > 1 ? DotProduct(To / Dist, gpGlobals->v_forward) : 1;
		if (Facing < 0.7f)
			continue;
		IScripted *pScripted = pEnt->GetScripted();
		bool Answers = false;
		for (int s = 0; pScripted && s < pScripted->m_Scripts.size() && !Answers; s++)
			Answers = pScripted->m_Scripts[s]->EventByName("game_playerused") != NULL;
		if (!Answers)
			continue;
		TraceResult tr; // not through a wall
		UTIL_TraceLine(Eyes, pMonster->Center(), ignore_monsters, pEdict, &tr);
		if (tr.flFraction < 1 && tr.pHit != pMonster->edict())
			continue;
		float Score = Facing - Dist / 1000;
		if (!pBest || Score > BestScore)
			pBest = pMonster, BestScore = Score;
	}
	if (!pBest)
		return false;
	pBest->Used(pPlayer, pPlayer, USE_TOGGLE, 0);
	return true;
}
