// msscript: chests on an adventure map, as Classic's. A chest is a scripted entity (a monster's script: chests/...) that
// answers the use key with game_playerused (CMSMonster::Used), fills a store and offers it to the player (offerstore
// <store> <player> inv <callback>; stores in src/monsters/stores.cpp). The offer is shown in H9's search window (HAVOC 9's
// docs/ARP_INVENTORY.txt, section 9: H9Search, which Apollo RP opens on a handcuffed player), the player's own inventory
// window beside it (invwindow.cpp), and what is taken moves into the character's cells at once (h9inv s take). The
// store's gold, and the chest's own (Classic's chest gold is the vendor's, the store's "gold" line), is the window's money
// row for a game that says _h9vgui 9 (h9inv s money), and is given at once to one that says 8. A game that draws no search
// window is given all that fits, at once. Buying and selling (a vendor's store) are not on an adventure yet.
// The bodies of dead monsters and NPCs are searched in the same window (the end of this file), and so are the plugin's own
// chests that are no monster (strike.cpp's end chest and supply caches: MSChests_OfferPlain, a store for each player).
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "Script.h"
#include "../character/inventory.h"
#include "../character/rolls.h"
#include "stores.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>
#include "eventlog.h" // MSEventLog_Notice: the player's lines in the event log
#include "studio.h"
#include "gearshare.h"
bool MSNote_Banner(edict_t *pEdict, const char *pszSlot, const char *pszText, int Colour, float Hold, int y); // statsheet.cpp

CBaseEntity *MSHost_Entity(int idx);
void *MSHost_Private(edict_t *pent);
bool MSSheet_Supported(edict_t *pEdict);
bool MSInvWindow_Ensure(CBasePlayer *pPlayer);
void MSInvWindow_Kinds(CBasePlayer *pPlayer, const int *pNumbers, int nNumbers);
void MSInvWindow_Note(CBasePlayer *pPlayer, const char *pszText);
void MSPickups_AnnounceRolled(CBasePlayer *pPlayer, const msitemkind_t *pKind, unsigned Roll);
void MSPickups_ChestFood(msstore_t *pStore);
bool MSPickups_PlaceRolled(const char *pszKind, unsigned Roll, unsigned State, const Vector &Origin, int Owner); // pickups.cpp
bool MSLoot_MayTake(int Owner, CBasePlayer *pPlayer); // pickups.cpp: a boss's piece that is another player's (msscript_boss_loot 1) is not his

#define SEARCH_OPEN 1
#define SEARCH_SLOTS 2
#define SEARCH_CLOSE 3
#define SEARCH_NOTE 4
#define SEARCH_MONEY 5
#define SEARCH_PROTOCOL 8		// _h9vgui at least this: the game draws the search window (h9_vgui.inc H9VGUI_SEARCH_PROTOCOL)
#define SEARCH_MONEY_PROTOCOL 9 // and at least this: its money row
#define SEARCH_ROW 6
#define SEARCH_CELLS_MAX 60
#define SEARCH_SLOTS_MSG 40 // cells in one SLOTS message
#define CHEST_REACH 112		// the use key reaches a chest this far from the eyes, as an item on the ground
#define CHEST_RANGE 150		// the window closes farther than this from it (Apollo RP's arp_h9_search_range)
#define VENDOR_RANGE 220	// one who serves alive (a salesman behind his counter): this far across the floor
#define VENDOR_RISE 120		// and this far up or down
// CLOSE's reasons, as the search's (section 9)
#define CLOSED_BY_PLAYER 0
#define CLOSED_CHEST_GONE 2
#define CLOSED_PLAYER_GONE 3
#define CLOSED_OUT_OF_RANGE 4
#define CLOSED_PLAYER_DEAD 5
#define CLOSED_BODY_GONE 7
#define SEARCH_FLAG_BODY 2 // OPEN's flags: what is searched is a body
#define SEARCH_FLAG_ALL 8	// and "h9inv s all" is known: the window shows Take all
#define SEARCH_FLAG_MOVE 16 // and "h9inv s move" is known: a tile is dragged to another cell of the window

struct chestwindow_t
{
	bool Open;
	bool Drawn; // in the search window; false: given at once, and closed at the next look
	bool Waiting; // for Apollo RP's inventory window, beside which it is shown
	float WaitUntil;
	bool Body;	// a dead monster's body; false: a chest
	bool Plain; // a chest of the plugin's own that is no monster (MSChests_OfferPlain): pVendor is its edict
	msstring Title;			 // and the window's title
	mschesttaken_f pfnTaken; // and who is told of each take
	CBasePlayer *pPlayer;
	edict_t *pVendor;
	void *pVendorPrivate; // to tell a freed and reused edict from the chest
	msstring Store, Callback;
	int Cells;
	int Changes, Gold; // what the window was sent
	float NextCheck;
};
static chestwindow_t s_Chest[MAXPLAYERS + 1];
static float s_UseClosedAt[MAXPLAYERS + 1]; // when the use key last closed the window (MSChests_UseClosedNow)
static int s_Msg;

static bool Offer(msstore_t *pStore, CBasePlayer *pPlayer, CMSMonster *pVendor, int Flags, const char *pszCallback);
static Vector PlaceOf(CMSMonster *pVendor);
static bool InRange(CMSMonster *pVendor, CBasePlayer *pPlayer);
static bool WinInRange(chestwindow_t &Win, CMSMonster *pVendor, CBasePlayer *pPlayer);
static void Carry(CMSMonster *pMonster, const char *pszItem, int Count);
static void BodiesReset();
extern void (*g_pfnMSGiveItem)(CMSMonster *pMonster, const char *pszItem, int Count); // npcscript.cpp: giveitem

static void Reset(chestwindow_t &Win)
{
	Win.Open = Win.Drawn = Win.Body = Win.Waiting = Win.Plain = false;
	Win.Title = "";
	Win.pfnTaken = NULL;
	Win.WaitUntil = 0;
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
	for (int i = 0; i <= MAXPLAYERS; i++)
		Reset(s_Chest[i]), s_UseClosedAt[i] = -1;
	MSStore_ClearAll();
	BodiesReset();
	g_MSStoreOffer = Offer;
	g_pfnMSGiveItem = Carry;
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
	if (Win.Plain || !Win.pVendor || Win.pVendor->free || Win.pVendor->pvPrivateData != Win.pVendorPrivate)
		return NULL;
	CBaseEntity *pEnt = (CBaseEntity *)MSHost_Private(Win.pVendor);
	return (pEnt && pEnt->IsMSMonster()) ? (CMSMonster *)pEnt : NULL;
}
// Whether what the window shows is still there: a plain chest's edict, still its own; a chest that stands, or a body that is still
// one (a body that got up again is no body)
static bool StillThere(chestwindow_t &Win, CMSMonster *pVendor)
{
	if (Win.Plain)
		return Win.pVendor && !Win.pVendor->free && Win.pVendor->pvPrivateData == Win.pVendorPrivate && !(Win.pVendor->v.flags & FL_KILLME);
	return pVendor && pVendor->IsAlive() != Win.Body;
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
		// another player's piece (msscript_boss_loot 1) is an empty cell to him
		const bool Mine = i < pStore->Items.size() && MSLoot_MayTake(pStore->Items[i].Owner, pPlayer);
		const msitemkind_t *pKind = Mine && pStore->Items[i].Count > 0 ? MSItem_Kind(pStore->Items[i].Kind) : NULL;
		// in Apollo RP's window an item has Apollo RP's number, which it tells the window itself (a rolled copy's key has its roll and
		// state, so the window shows its grade, perks and condition)
		if (pKind && pPlayer->m_GearLinked)
			Numbers[i] = MSGear_Ask(UTIL_VarArgs("arp_h9_gear_kind %d \"%s\"", pPlayer->entindex(),
				MSGear_Key(const_cast<msitemkind_t *>(pKind)->Script, pStore->Items[i].Roll, pStore->Items[i].State).c_str()));
		else
			Numbers[i] = pKind && pKind->Number < 1024 ? pKind->Number : 0;
		Counts[i] = Numbers[i] ? min(pStore->Items[i].Count, 32767) : 0;
	}
	if (!pPlayer->m_GearLinked)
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
	if (idx < 1 || idx > MAXPLAYERS || !s_Chest[idx].Open)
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

// Items out of a chest into the character's cells: a rolled copy (the store entry's Roll and State) as it is, said in its tier's
// colour; a weapon or armour that rolls (rolls.h) is rolled as it is taken, each copy on its own near the player's power level;
// anything else as MSInv_Give. How many fit
static int GiveFromChest(CBasePlayer *pPlayer, const msitemkind_t *pKind, const char *pszKind, int Count, unsigned Roll = 0, unsigned State = 0)
{
	if (Roll || State)
	{
		if (Count < 1 || MSInv_GiveRolled(pPlayer, pszKind, Roll, State) < 0)
			return 0;
		if (Roll)
			MSPickups_AnnounceRolled(pPlayer, pKind, Roll);
		return 1;
	}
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
static void GiveAll(msstore_t *pStore, CBasePlayer *pPlayer, CMSMonster *pVendor, mschesttaken_f pfnTaken)
{
	msstring Got;
	bool Full = false;
	for (int i = 0; i < pStore->Items.size(); i++)
	{
		msstoreitem_t &Item = pStore->Items[i];
		const msitemkind_t *pKind = Item.Count > 0 && MSLoot_MayTake(Item.Owner, pPlayer) ? MSItem_Kind(Item.Kind) : NULL;
		if (!pKind)
			continue;
		int n = GiveFromChest(pPlayer, pKind, Item.Kind, Item.Count, Item.Roll, Item.State);
		Full = Full || n < Item.Count;
		if (!n)
			continue;
		Item.Count -= n;
		pStore->Changes++;
		if (pfnTaken)
			pfnTaken(pPlayer, pStore, Item, n);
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

// The search window, and what is in it
static void Show(CBasePlayer *pPlayer, chestwindow_t &Win, msstore_t *pStore, CMSMonster *pVendor);

// "Body of a Shambler"
static msstring BodyName(CMSMonster *pMonster) { return msstring("Body of ") + pMonster->DisplayName(); }

// The store in the player's search window, beside their inventory: a scripted chest's or a body's (pVendor), or a plain chest's
// (pPlain, its title and who hears of each take)
static bool OfferAt(msstore_t *pStore, CBasePlayer *pPlayer, CMSMonster *pVendor, edict_t *pPlain, const char *pszTitle, mschesttaken_f pfnTaken,
					int Flags, const char *pszCallback)
{
	int idx = pPlayer->entindex();
	if (idx < 1 || idx > MAXPLAYERS || !MSHost_Adventure() || pPlayer->m_Inventory.size() < 1 || !pPlayer->IsAlive())
		return false;
	if (!FBitSet(Flags, MSSTORE_INV))
	{
		MSEventLog_Notice(pPlayer->edict(), MSLOG_UNABLE, "Trading comes in a later version");
		return false;
	}
	if (!pStore->Opened && pVendor && pVendor->IsAlive()) // a chest, whatever its script: a body had its food when it died (a plain
		MSPickups_ChestFood(pStore);					  // chest's store is filled by its owner)
	pStore->Opened = true;
	chestwindow_t &Win = s_Chest[idx];
	edict_t *pShown = pVendor ? pVendor->edict() : pPlain;
	if (Win.Open && (Win.pVendor != pShown || stricmp(Win.Store, pStore->Name)))
		MSChests_Close(pPlayer, -1); // another chest's window: this one replaces it, as a new search replaces one
	Win.Open = true;
	Win.pPlayer = pPlayer;
	Win.pVendor = pShown;
	Win.pVendorPrivate = Win.pVendor->pvPrivateData;
	Win.Store = pStore->Name;
	Win.Callback = pszCallback ? pszCallback : "";
	Win.Body = pVendor && !pVendor->IsAlive();
	Win.Plain = !pVendor;
	Win.Title = pszTitle ? pszTitle : "";
	Win.pfnTaken = pfnTaken;
	Win.NextCheck = gpGlobals->time + 0.25f;

	int Level = Protocol(pPlayer->edict());
	if (pPlayer->m_GearLinked && Level >= SEARCH_PROTOCOL && MSGear_Ask(UTIL_VarArgs("arp_h9_gear_window %d", idx)) > 0)
	{
		// its window is told its cells a moment later, and empties everything then: shown after that
		Win.Drawn = Win.Waiting = true;
		Win.WaitUntil = gpGlobals->time + 2;
		Win.NextCheck = gpGlobals->time;
		return true;
	}
	Win.Waiting = false;
	Win.Drawn = !pPlayer->m_GearLinked && Level >= SEARCH_PROTOCOL && MSInvWindow_Ensure(pPlayer);
	if (!Win.Drawn)
	{
		GiveAll(pStore, pPlayer, pVendor, pfnTaken); // and closed at the next look, so the chest hears <callback>_done
		Win.NextCheck = gpGlobals->time;
		return true;
	}
	Show(pPlayer, Win, pStore, pVendor);
	return true;
}

// offerstore (stores.h)
static bool Offer(msstore_t *pStore, CBasePlayer *pPlayer, CMSMonster *pVendor, int Flags, const char *pszCallback)
{
	return pVendor && OfferAt(pStore, pPlayer, pVendor, NULL, NULL, NULL, Flags, pszCallback);
}

// A plain chest (stores.h): take-only, as a scripted chest's
bool MSChests_OfferPlain(msstore_t *pStore, CBasePlayer *pPlayer, edict_t *pChest, const char *pszTitle, mschesttaken_f pfnTaken)
{
	return pStore && pPlayer && pChest && !pChest->free && OfferAt(pStore, pPlayer, NULL, pChest, pszTitle, pfnTaken, MSSTORE_INV, "");
}

static void Show(CBasePlayer *pPlayer, chestwindow_t &Win, msstore_t *pStore, CMSMonster *pVendor)
{
	// A game with no money row: the gold is taken at once
	if (Protocol(pPlayer->edict()) < SEARCH_MONEY_PROTOCOL)
	{
		int Gold = TakeGold(pStore, pVendor, GoldOf(pStore, pVendor));
		if (Gold)
		{
			pPlayer->GiveGold(Gold, false);
			MSEventLog_Notice(pPlayer->edict(), MSLOG_NORMAL, UTIL_VarArgs("You pick up %d credits", Gold));
		}
	}
	// whole rows of SEARCH_ROW, two at least, as Apollo RP shows a dead player's
	Win.Cells = (max(pStore->Items.size(), 2 * SEARCH_ROW) + SEARCH_ROW - 1) / SEARCH_ROW * SEARCH_ROW;
	Win.Cells = min(Win.Cells, SEARCH_CELLS_MAX);
	Begin(pPlayer->edict(), SEARCH_OPEN);
	WRITE_BYTE((Win.Body ? SEARCH_FLAG_BODY : 0) | SEARCH_FLAG_ALL | SEARCH_FLAG_MOVE); // flags: within its limit, Take all and moves known
	WRITE_SHORT(Win.Cells);
	WRITE_STRING(Clean(Win.Plain ? Win.Title.c_str() : Win.Body ? BodyName(pVendor).c_str() : pVendor->DisplayName(), 32));
	MESSAGE_END();
	SendSlots(pPlayer, Win, pStore);
	SendMoney(pPlayer, Win, pStore, pVendor);
	bool Empty = !GoldOf(pStore, pVendor);
	for (int i = 0; i < pStore->Items.size() && Empty; i++)
		Empty = pStore->Items[i].Count <= 0;
	if (Empty)
		Note(pPlayer, "It is empty.", 0);
}

// "h9inv s take <cell> <n>", "h9inv s money <n>", "h9inv s all", "h9inv s move <from> <to>", "h9inv s close" (invwindow.cpp passes them on). Every
// argument is checked; a refusal changes nothing and is said in the search window's status row
void MSChests_Command(CBasePlayer *pPlayer)
{
	int idx = pPlayer->entindex();
	if (idx < 1 || idx > MAXPLAYERS)
		return;
	chestwindow_t &Win = s_Chest[idx];
	const char *pszOp = CMD_ARGV(2);
	if (!stricmp(pszOp, "close"))
	{
		MSChests_Close(pPlayer, -1);
		return;
	}
	if (!Win.Open || !Win.Drawn || Win.Waiting)
	{
		MSInvWindow_Note(pPlayer, "You are not searching anything.");
		return;
	}
	CMSMonster *pVendor = VendorOf(Win);
	msstore_t *pStore = MSStore_Get(Win.Store);
	if (!pStore || !pPlayer->IsAlive() || !StillThere(Win, pVendor))
	{
		MSChests_Close(pPlayer, !pPlayer->IsAlive() ? CLOSED_PLAYER_DEAD : Win.Body ? CLOSED_BODY_GONE : CLOSED_CHEST_GONE);
		return;
	}
	if (!WinInRange(Win, pVendor, pPlayer))
	{
		MSChests_Close(pPlayer, CLOSED_OUT_OF_RANGE);
		return;
	}
	edict_t *pEdict = pPlayer->edict();
	// Take all: every piece this player may take that fits (another player's boss loot stays), and the credits
	if (!stricmp(pszOp, "all"))
	{
		int Took = 0, Kept = 0;
		for (int i = 0; i < Win.Cells && i < (int)pStore->Items.size(); i++)
		{
			msstoreitem_t &Item = pStore->Items[i];
			const msitemkind_t *pKind = Item.Count > 0 ? MSItem_Kind(Item.Kind) : NULL;
			if (!pKind)
				continue;
			if (!MSLoot_MayTake(Item.Owner, pPlayer))
				continue;
			int Got = GiveFromChest(pPlayer, pKind, Item.Kind, Item.Count, Item.Roll, Item.State);
			if (Got < Item.Count)
				Kept++;
			if (Got > 0)
			{
				Item.Count -= Got;
				Took += Got;
				pStore->Changes++;
				if (Win.pfnTaken)
					Win.pfnTaken(pPlayer, pStore, Item, Got);
			}
		}
		int Gold = TakeGold(pStore, pVendor, 0x7fffffff);
		if (Gold)
			pPlayer->GiveGold(Gold, false);
		if (!Took && !Gold)
		{
			Note(pPlayer, Kept ? "Your inventory is full." : "There is nothing here you may take.");
			return;
		}
		msstring Said = Took ? msstring(UTIL_VarArgs("You took %d item%s", Took, Took == 1 ? "" : "s")) : msstring("You took");
		if (Gold)
			Said += UTIL_VarArgs("%s%d credits", Took ? " and " : " ", Gold);
		Said += Kept ? ". The rest does not fit." : ".";
		Note(pPlayer, Said.c_str(), 0);
		EMIT_SOUND_DYN2(pEdict, CHAN_ITEM, "items/9mmclip1.wav", 1.0f, ATTN_NORM, 0, PITCH_NORM);
		SendSlots(pPlayer, Win, pStore);
		if (Gold)
			SendMoney(pPlayer, Win, pStore, pVendor);
		return;
	}
	// A stack dragged to another cell of a body or a chest: onto an empty cell it goes there, onto the same plain kind it joins it, onto
	// anything else the two trade places. Another player's boss piece stays where it is, and nothing goes onto it.
	if (!stricmp(pszOp, "move"))
	{
		const char *pszFrom = CMD_ARGV(3), *pszTo = CMD_ARGV(4);
		if (CMD_ARGC() < 5 || !isdigit((unsigned char)pszFrom[0]) || !isdigit((unsigned char)pszTo[0]))
		{
			Note(pPlayer, "That cannot be done.");
			return;
		}
		const int From = atoi(pszFrom), To = atoi(pszTo);
		if (From == To || From >= Win.Cells || To >= Win.Cells || From >= (int)pStore->Items.size() || pStore->Items[From].Count <= 0)
		{
			Note(pPlayer, "That cell is empty.");
			return;
		}
		if (!MSLoot_MayTake(pStore->Items[From].Owner, pPlayer) ||
			(To < (int)pStore->Items.size() && pStore->Items[To].Count > 0 && !MSLoot_MayTake(pStore->Items[To].Owner, pPlayer)))
		{
			Note(pPlayer, "That is another player's.");
			return;
		}
		while ((int)pStore->Items.size() <= To)
			pStore->Items.add_blank(); // an empty cell: Count 0
		msstoreitem_t &f = pStore->Items[From], &t = pStore->Items[To];
		if (t.Count > 0 && t.Kind == f.Kind.c_str() && !t.Roll && !f.Roll && t.State == f.State && t.Owner == f.Owner)
		{
			t.Count += f.Count;
			f.Count = 0;
		}
		else
		{
			const msstoreitem_t Was = t;
			t = f;
			f = Was;
		}
		pStore->Changes++;
		SendSlots(pPlayer, Win, pStore);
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
	if (pKind && !MSLoot_MayTake(pItem->Owner, pPlayer))
	{
		Note(pPlayer, "That is another player's.");
		return;
	}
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
	int Got = GiveFromChest(pPlayer, pKind, pItem->Kind, Want, pItem->Roll, pItem->State);
	if (!Got)
	{
		Note(pPlayer, "Your inventory is full.");
		return;
	}
	pItem->Count -= Got;
	pStore->Changes++;
	if (Win.pfnTaken)
		Win.pfnTaken(pPlayer, pStore, *pItem, Got);
	if (Got < Want)
		Note(pPlayer, UTIL_VarArgs("You took %d of %d %s. Your inventory is full.", Got, Want, NameOf(pKind)), 0);
	else
		Note(pPlayer, UTIL_VarArgs("You took %d %s.", Got, NameOf(pKind)), 0);
	EMIT_SOUND_DYN2(pEdict, CHAN_ITEM, "items/9mmclip1.wav", 1.0f, ATTN_NORM, 0, PITCH_NORM);
	SendSlots(pPlayer, Win, pStore); // the inventory window follows its own cells (invwindow.cpp's look twice a second)
}

// Four times a second: a window whose player or chest is gone, dead or too far closes; one whose store changed (the
// chest's script added to it) is sent again
static void BodiesThink();
void MSChests_Think()
{
	BodiesThink();
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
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
		if (Win.Waiting)
		{
			Win.NextCheck = gpGlobals->time;
			int Ready = StillThere(Win, pVendor) && pStore && pPlayer->IsAlive() && pPlayer->m_GearLinked ? MSGear_Ask(UTIL_VarArgs("arp_h9_gear_window %d", idx)) : 0;
			if (Ready == 1 && gpGlobals->time < Win.WaitUntil)
				continue;
			Win.Waiting = false;
			if (Ready == 2)
				Show(pPlayer, Win, pStore, pVendor);
			else
			{
				if (StillThere(Win, pVendor) && pStore && pPlayer->IsAlive())
					GiveAll(pStore, pPlayer, pVendor, Win.pfnTaken);
				MSChests_Close(pPlayer, -1);
			}
			continue;
		}
		if (!pPlayer->IsAlive())
			MSChests_Close(pPlayer, CLOSED_PLAYER_DEAD);
		else if (!pStore || !StillThere(Win, pVendor))
			MSChests_Close(pPlayer, Win.Body ? CLOSED_BODY_GONE : CLOSED_CHEST_GONE);
		else if (!WinInRange(Win, pVendor, pPlayer))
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

// A chest or a body is being searched
bool MSChests_Open(CBasePlayer *pPlayer)
{
	int idx = pPlayer->entindex();
	return idx >= 1 && idx <= MAXPLAYERS && s_Chest[idx].Open && s_Chest[idx].Drawn;
}

// The use key while the search window is up closes it (an H9 client closes it by itself and does not send the key)
bool MSChests_UseCloses(CBasePlayer *pPlayer)
{
	int idx = pPlayer->entindex();
	if (idx < 1 || idx > MAXPLAYERS || !s_Chest[idx].Open || !s_Chest[idx].Drawn)
		return false;
	MSChests_Close(pPlayer, CLOSED_BY_PLAYER);
	s_UseClosedAt[idx] = gpGlobals->time;
	return true;
}

// The use key closed this player's window in this frame (strike.cpp's chests then do not open it again)
bool MSChests_UseClosedNow(CBasePlayer *pPlayer)
{
	int idx = pPlayer ? pPlayer->entindex() : 0;
	return idx >= 1 && idx <= MAXPLAYERS && s_UseClosedAt[idx] == gpGlobals->time;
}

// The use key on a chest: the nearest scripted entity looked at, within reach and in sight, that answers it
// (game_playerused) is used, as Classic's player uses a monster (CMSMonster::Used). So is an NPC that Apollo RP's menu takes
// (guards.cpp, MSCtx_NpcTakes) though nothing of its own answers the key: a citizen on foot or a posted guard, whose menu has Heal
// and Shove; never a field doctor, whose key is doctor.cpp's. False: nothing to use
bool MSCtx_NpcTakes(CMSMonster *pMonster, CBaseEntity *pPlayer); // guards.cpp
bool MSDoctor_Is(CBaseEntity *pEnt);							  // doctor.cpp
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
		if (!Answers && (MSDoctor_Is(pMonster) || !MSCtx_NpcTakes(pMonster, pPlayer)))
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

//
// The bodies of dead monsters and NPCs
//
// What a monster carries lies in its body when it dies: the credits its script gave it (gold), the items its script gave it
// (giveitem), and the health item a kill leaves (pickups.cpp). The use key on the body shows it in the search window, as
// Apollo RP shows a dead player's; several players can have the same body open. Ammo and a boss's rolled gear still fall
// beside it (ammo.cpp, pickups.cpp). A body that holds something lasts msscript_bodytime seconds, an empty one as long as
// Classic's; at most BODIES_KEPT are kept, then the oldest goes. Items on a body that goes before its time (its script
// removed it) are left on the ground.
// While a body holds something, Apollo RP's transporter light stays over it, turning and glowing, as over a dead player's things
// (arp_h9_deathloot_glow above 0 and arp_h9_beamfx; ARP_H9Beam's arp_h9_beam_mark): it goes out when the body is looted empty or goes.
//
#define BODIES_MAX 128
#define BODIES_KEPT 32
#define BODY_REACH 128		// from the eyes to the body
#define BODY_EMPTY_TIME 20.0f // as CMSMonster::DieThink
#define BODY_SAY 2.5f		// a body looked at is named again this often
#define BODY_POINTS 16		// bones of the corpse that are looked for
#define BODY_SPREAD 256.0f	// a bone farther from the monster's origin than this is not believed

bool MSPickups_Place(const char *pszKind, int Count, const Vector &Origin);

struct body_t
{
	edict_t *pEdict; // NULL: free
	void *pPrivate;
	float Died;	 // 0: alive, carrying what its script gave it
	bool Rolled; // the kill's health item was decided: a monster that gets up and dies again brings no second one
	bool Going;	 // it fades: nothing of it is left on the ground
	bool Marked; // Apollo RP's transporter light is over it (BodyMark), at MarkAt
	Vector MarkAt;
	Vector Origin;
	// where the corpse lies: a death animation throws it some way from the origin
	Vector Points[BODY_POINTS], Middle;
	int nPoints;
	Vector PointsOrigin; // what the points were read for
	float PointsFrame, PointsYaw;
};
static body_t s_Bodies[BODIES_MAX];
static float s_NextBodies;
static int s_LookedAt[MAXPLAYERS + 1];
static float s_NextLook[MAXPLAYERS + 1];
static cvar_t s_BodyTime = {"msscript_bodytime", "150", FCVAR_SERVER};
// 1: a dead body's box is fitted over where its bones lie (a death animation throws it from its origin), so shots and gore reach it where
// it is seen; 0: the box stays where it died
static cvar_t s_BodyHitbox = {"msscript_body_hitbox", "1", FCVAR_SERVER};

bool MSProbe_Bots(); // monprobe.cpp: a test, with bots as the players
static void Cmd_Body();
void MSBodies_Register() // plugin.cpp
{
	CVAR_REGISTER(&s_BodyTime);
	CVAR_REGISTER(&s_BodyHitbox);
	REG_SVR_COMMAND("msscript_body", Cmd_Body);
}

static void BodiesReset()
{
	for (int i = 0; i < BODIES_MAX; i++)
		s_Bodies[i].pEdict = NULL, s_Bodies[i].Marked = false;
	s_NextBodies = 0;
	for (int i = 0; i <= MAXPLAYERS; i++)
		s_LookedAt[i] = 0, s_NextLook[i] = 0;
}

static msstring StoreName(edict_t *pEdict) { return msstring(UTIL_VarArgs("body %d", ENTINDEX(pEdict))); }
static bool Same(body_t &B) { return B.pEdict && !B.pEdict->free && B.pEdict->pvPrivateData == B.pPrivate && !(B.pEdict->v.flags & FL_KILLME); }
static CMSMonster *MonsterOf(body_t &B)
{
	CBaseEntity *pEnt = Same(B) ? (CBaseEntity *)MSHost_Private(B.pEdict) : NULL;
	return pEnt && pEnt->IsMSMonster() && !pEnt->IsPlayer() ? (CMSMonster *)pEnt : NULL;
}

// The places of the corpse's bones, read again only when it has moved
static void FindCorpse(body_t &B, CMSMonster *pMonster)
{
	entvars_t *pev = pMonster->pev;
	if (B.nPoints && B.PointsOrigin == pev->origin && B.PointsFrame == pev->frame && B.PointsYaw == pev->angles.y)
		return;
	B.PointsOrigin = pev->origin;
	B.PointsFrame = pev->frame;
	B.PointsYaw = pev->angles.y;
	B.nPoints = 0;
	B.Middle = Vector(0, 0, 0);
	studiohdr_t *pHeader = (studiohdr_t *)GET_MODEL_PTR(pMonster->edict());
	int Bones = pHeader ? pHeader->numbones : 0;
	for (int i = 0; i < BODY_POINTS && i < Bones; i++)
	{
		Vector At, Angles;
		GET_BONE_POSITION(pMonster->edict(), Bones > BODY_POINTS ? i * Bones / BODY_POINTS : i, At, Angles);
		if ((At - pev->origin).Length() > BODY_SPREAD)
			continue;
		B.Points[B.nPoints++] = At;
		B.Middle = B.Middle + At;
	}
	if (!B.nPoints)
		B.Points[B.nPoints++] = B.Middle = pMonster->Center();
	else
		B.Middle = B.Middle / (float)B.nPoints;
}
// msscript_body_hitbox: a solid dead body's box over where its bones lie, low, with a margin: what a shot traces against is where it is seen
static void FitBody(body_t &B, CMSMonster *pMonster)
{
	const cvar_t *pOn = CVAR_GET_POINTER(s_BodyHitbox.name);
	entvars_t *pev = pMonster->pev;
	if (!(pOn ? pOn->value : s_BodyHitbox.value) || pev->solid == SOLID_NOT || pev->solid == SOLID_TRIGGER)
		return;
	FindCorpse(B, pMonster);
	if (B.nPoints < 2)
		return;
	Vector Lo = B.Points[0], Hi = B.Points[0];
	for (int i = 1; i < B.nPoints; i++)
		for (int k = 0; k < 3; k++)
		{
			Lo[k] = min(Lo[k], B.Points[i][k]);
			Hi[k] = max(Hi[k], B.Points[i][k]);
		}
	Vector Mins = Lo - pev->origin - Vector(12, 12, 4), Maxs = Hi - pev->origin + Vector(12, 12, 8);
	// as far as a body can be thrown, and never taller than it was alive
	for (int k = 0; k < 2; k++)
	{
		Mins[k] = max(Mins[k], -256.0f);
		Maxs[k] = min(Maxs[k], 256.0f);
	}
	Mins.z = max(Mins.z, -16.0f);
	Maxs.z = min(max(Maxs.z, Mins.z + 8.0f), 64.0f);
	if ((pev->mins - Mins).Length() < 2.0f && (pev->maxs - Maxs).Length() < 2.0f)
		return;
	UTIL_SetSize(pev, Mins, Maxs);
}

static body_t *BodyOf(CMSMonster *pMonster, bool Make);
// What the window's distance is measured to: the middle of a corpse, or the chest
// Whether the window stays open: a body on the ground within CHEST_RANGE; one who serves alive across his counter, the floor's
// distance up to VENDOR_RANGE and the height up to VENDOR_RISE (the counter's depth and his raised place put him past CHEST_RANGE)
static bool InRange(CMSMonster *pVendor, CBasePlayer *pPlayer)
{
	const Vector d = PlaceOf(pVendor) - pPlayer->pev->origin;
	if (pVendor->IsAlive())
		return d.Length2D() <= VENDOR_RANGE && fabs(d.z) <= VENDOR_RISE;
	return d.Length() <= CHEST_RANGE;
}
// The same for any window: a plain chest within CHEST_RANGE (its middle, a chest's height above where it stands)
static bool WinInRange(chestwindow_t &Win, CMSMonster *pVendor, CBasePlayer *pPlayer)
{
	if (Win.Plain)
		return (Win.pVendor->v.origin + Vector(0, 0, 12) - pPlayer->pev->origin).Length() <= CHEST_RANGE;
	return InRange(pVendor, pPlayer);
}

static Vector PlaceOf(CMSMonster *pVendor)
{
	body_t *pBody = pVendor->IsAlive() ? NULL : BodyOf(pVendor, false);
	if (!pBody)
		return pVendor->Center();
	FindCorpse(*pBody, pVendor);
	return pBody->Middle;
}

static bool HoldsItems(edict_t *pEdict)
{
	msstore_t *pStore = MSStore_Get(StoreName(pEdict));
	for (int i = 0; pStore && i < pStore->Items.size(); i++)
		if (pStore->Items[i].Count > 0)
			return true;
	return false;
}
static bool HoldsAny(body_t &B, CMSMonster *pMonster)
{
	msstore_t *pStore = MSStore_Get(StoreName(B.pEdict));
	return ChestGold(pMonster) > 0 || (pStore && pStore->Gold > 0) || HoldsItems(B.pEdict);
}

// The transporter's light over a body that holds something (On), told to Apollo RP again when the body has moved; off as it is
// emptied or goes. Nothing without ARP_H9Beam's switches
static void BodyMark(body_t &B, bool On)
{
	if (!B.pEdict)
		return;
	const cvar_t *pGlow = CVAR_GET_POINTER("arp_h9_deathloot_glow"), *pFx = CVAR_GET_POINTER("arp_h9_beamfx");
	if (On && pGlow && pGlow->value > 0 && pFx && pFx->value > 0)
	{
		Vector At = B.Middle + Vector(0, 0, 10);
		if (B.Marked && (At - B.MarkAt).Length() < 8.0f)
			return;
		B.Marked = true;
		B.MarkAt = At;
		SERVER_COMMAND(UTIL_VarArgs("arp_h9_beam_mark %d %.0f %.0f %.0f\n", ENTINDEX(B.pEdict), At.x, At.y, At.z));
		return;
	}
	if (B.Marked)
		SERVER_COMMAND(UTIL_VarArgs("arp_h9_beam_mark %d 0\n", ENTINDEX(B.pEdict)));
	B.Marked = false;
}

// The body is gone, or its edict is another entity's now. What lay on one that went before its time is left on the ground
static void Forget(body_t &B)
{
	BodyMark(B, false);
	msstring Name = StoreName(B.pEdict);
	msstore_t *pStore = MSStore_Get(Name);
	if (pStore && B.Died > 0 && !B.Going)
		for (int i = 0; i < pStore->Items.size(); i++)
			if (pStore->Items[i].Count > 0 && (pStore->Items[i].Roll || pStore->Items[i].State))
				MSPickups_PlaceRolled(pStore->Items[i].Kind, pStore->Items[i].Roll, pStore->Items[i].State, B.Origin + Vector(0, 0, 16), pStore->Items[i].Owner);
			else if (pStore->Items[i].Count > 0)
				MSPickups_Place(pStore->Items[i].Kind, pStore->Items[i].Count, B.Origin + Vector(0, 0, 16));
	MSStore_Deactivate(Name);
	B.pEdict = NULL;
}

static body_t *BodyOf(CMSMonster *pMonster, bool Make)
{
	edict_t *pEdict = pMonster->edict();
	body_t *pFree = NULL;
	for (int i = 0; i < BODIES_MAX; i++)
	{
		body_t &B = s_Bodies[i];
		if (B.pEdict == pEdict)
		{
			if (Same(B))
				return &B;
			Forget(B);
		}
		if (!B.pEdict && !pFree)
			pFree = &B;
	}
	if (!Make || !pFree)
		return NULL;
	pFree->pEdict = pEdict;
	pFree->pPrivate = pEdict->pvPrivateData;
	pFree->Died = 0;
	pFree->Rolled = pFree->Going = pFree->Marked = false;
	pFree->Origin = pMonster->pev->origin;
	pFree->nPoints = 0;
	return pFree;
}

// giveitem: the monster carries it
static void Carry(CMSMonster *pMonster, const char *pszItem, int Count)
{
	if (!MSHost_Adventure() || !pMonster || Count < 1 || !BodyOf(pMonster, true))
		return;
	msstring Why;
	if (!MSStore_AddItem(MSStore_Create(StoreName(pMonster->edict())), pszItem, Count, Why))
		ALERT(at_aiconsole, "msscript: %s is given %s: %s\n", pMonster->DisplayName(), pszItem, Why.c_str());
}

// A monster dies (pickups.cpp's MonsterDied, whoever killed it). True the first time, when its kill's items are decided
bool MSBodies_Died(CMSMonster *pMonster)
{
	body_t *pBody = pMonster && !pMonster->IsPlayer() ? BodyOf(pMonster, true) : NULL;
	if (!pBody)
		return true;
	bool First = !pBody->Rolled;
	pBody->Died = max(gpGlobals->time, 0.1f);
	pBody->Rolled = true;
	pBody->Going = false;
	pBody->Origin = pMonster->pev->origin;
	return First;
}

// A kill's item, into the body. False when it cannot lie there
bool MSBodies_Add(CMSMonster *pMonster, const char *pszItem, int Count)
{
	msstring Why;
	return BodyOf(pMonster, false) && MSStore_AddItem(MSStore_Create(StoreName(pMonster->edict())), pszItem, Count, Why);
}

// A kill's rolled piece of gear, into the body as it is (its roll and state; a cell of its own in the search window), Owner's alone
// when not 0 (a userid: a boss's piece, msscript_boss_loot 1). False when it cannot lie there
bool MSBodies_AddRolled(CMSMonster *pMonster, const char *pszItem, unsigned Roll, unsigned State, int Owner)
{
	msstring Why;
	return BodyOf(pMonster, false) && MSStore_AddRolled(MSStore_Create(StoreName(pMonster->edict())), pszItem, Roll, State, Why, Owner);
}

// The body this player looks at, within reach and in sight, that they may search; one that holds something first
static body_t *LookedAt(CBasePlayer *pPlayer, const Vector &Eyes, const Vector &Forward, bool Empty)
{
	body_t *pBest = NULL;
	float BestScore = 0;
	for (int i = 0; i < BODIES_MAX; i++)
	{
		body_t &B = s_Bodies[i];
		CMSMonster *pMonster = B.pEdict && B.Died > 0 ? MonsterOf(B) : NULL;
		if (!pMonster || pMonster->IsAlive() || FBitSet(pMonster->pev->effects, EF_NODRAW))
			continue;
		// the part of the corpse nearest to the middle of the view
		FindCorpse(B, pMonster);
		Vector At = B.Middle;
		float Dist = 0, Facing = -1;
		for (int p = 0; p < B.nPoints; p++)
		{
			Vector To = B.Points[p] - Eyes;
			float Far = To.Length();
			float Toward = Far > 1 ? DotProduct(To / Far, Forward) : 1;
			if (Far <= BODY_REACH && Toward > Facing)
				At = B.Points[p], Dist = Far, Facing = Toward;
		}
		if (Facing < 0.7f || !pMonster->IsLootable(pPlayer))
			continue;
		bool Any = HoldsAny(B, pMonster);
		if (!Any && !Empty)
			continue;
		TraceResult tr; // not through a wall
		UTIL_TraceLine(Eyes, At + Vector(0, 0, 4), ignore_monsters, pPlayer->edict(), &tr);
		if (tr.flFraction < 0.9f && tr.pHit != pMonster->edict())
			continue;
		float Score = Facing - Dist / 1000 + (Any ? 10 : 0);
		if (!pBest || Score > BestScore)
			pBest = &B, BestScore = Score;
	}
	return pBest;
}

// The use key on a body (pickups.cpp, after the items on the ground and the chests)
void MSBodies_Use(CBasePlayer *pPlayer, const Vector &Eyes)
{
	body_t *pBody = LookedAt(pPlayer, Eyes, gpGlobals->v_forward, true);
	CMSMonster *pMonster = pBody ? MonsterOf(*pBody) : NULL;
	if (!pMonster)
		return;
	if (!HoldsAny(*pBody, pMonster))
	{
		MSEventLog_Notice(pPlayer->edict(), MSLOG_UNABLE, "There is nothing on the body");
		return;
	}
	Offer(MSStore_Create(StoreName(pBody->pEdict)), pPlayer, pMonster, MSSTORE_INV, "");
}

// Four times a second: bodies that hold something are kept, the others go; a player who looks at one is told
static void BodiesThink()
{
	if (gpGlobals->time < s_NextBodies)
		return;
	s_NextBodies = gpGlobals->time + 0.25f;

	int Takers = 0;
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBaseEntity *pEnt = MSHost_Entity(idx);
		CBasePlayer *pPlayer = pEnt && pEnt->IsPlayer() ? (CBasePlayer *)pEnt : NULL;
		if (!pPlayer || pPlayer->m_CharacterState != CHARSTATE_LOADED || (FBitSet(pPlayer->pev->flags, FL_FAKECLIENT) && !MSProbe_Bots()))
			continue;
		Takers++;
		if (!pPlayer->IsAlive() || s_Chest[idx].Open)
			continue;
		UTIL_MakeVectors(pPlayer->pev->v_angle);
		body_t *pBody = LookedAt(pPlayer, pPlayer->pev->origin + pPlayer->pev->view_ofs, gpGlobals->v_forward, false);
		int Now = pBody ? ENTINDEX(pBody->pEdict) : 0;
		if (Now && (Now != s_LookedAt[idx] || gpGlobals->time >= s_NextLook[idx]))
		{
			s_NextLook[idx] = gpGlobals->time + BODY_SAY;
			const char *pszLook = UTIL_VarArgs("%s\nPress use (default e) to search\n", Clean(BodyName(MonsterOf(*pBody)).c_str(), 64).c_str());
			if (!MSNote_Banner(pPlayer->edict(), "ms.body", pszLook, 0xE6E6E6, BODY_SAY + 0.4f, 620))
				CLIENT_PRINTF(pPlayer->edict(), print_center, pszLook);
		}
		s_LookedAt[idx] = Now;
	}

	float Time = max(s_BodyTime.value, BODY_EMPTY_TIME);
	if (cvar_t *pTime = CVAR_GET_POINTER(s_BodyTime.name)) // the engine's own copy is the one it changes
		Time = max(pTime->value, BODY_EMPTY_TIME);
	int Kept = 0;
	body_t *pOldest = NULL;
	for (int i = 0; i < BODIES_MAX; i++)
	{
		body_t &B = s_Bodies[i];
		if (!B.pEdict)
			continue;
		CMSMonster *pMonster = MonsterOf(B);
		if (!pMonster)
		{
			Forget(B);
			continue;
		}
		if (pMonster->IsAlive())
		{
			B.Died = 0; // it got up again, with what is left on it
			BodyMark(B, false);
			continue;
		}
		B.Origin = pMonster->pev->origin;
		if (B.Died <= 0 || B.Going || pMonster->pev->deadflag != DEAD_DEAD)
		{
			BodyMark(B, false);
			continue;
		}
		FitBody(B, pMonster);
		if (pMonster->m_pfnThink != static_cast<void (CBaseEntity::*)(void)>(&CBaseEntity::SUB_StartFadeOut))
		{
			B.Going = true; // it fades
			BodyMark(B, false);
			continue;
		}
		bool Keep = Takers && HoldsAny(B, pMonster);
		pMonster->pev->nextthink = max(B.Died + (Keep ? Time : BODY_EMPTY_TIME), gpGlobals->time + 0.1f);
		if (Keep)
			FindCorpse(B, pMonster);
		BodyMark(B, Keep);
		if (!Keep)
			continue;
		Kept++;
		if (!pOldest || B.Died < pOldest->Died)
			pOldest = &B;
	}
	if (Kept > BODIES_KEPT && pOldest)
	{
		pOldest->pEdict->v.nextthink = gpGlobals->time + 0.1f;
		pOldest->Going = true;
		BodyMark(*pOldest, false);
	}
}

// msscript_body: the bodies, what lies on each and for how long. With msscript_probe_bots 1, a test with bots as the players:
//   msscript_body <player index> window <_h9vgui protocol> | give <entity> <item> <count> | kill <entity> |
//   use | take <cell> <count> | money <count> | close
static void Cmd_Body()
{
	if (CMD_ARGC() >= 3 && MSProbe_Bots())
	{
		int idx = atoi(CMD_ARGV(1));
		CBaseEntity *pEnt = idx >= 1 && idx <= gpGlobals->maxClients && idx <= MAXPLAYERS ? MSHost_Entity(idx) : NULL;
		CBasePlayer *pPlayer = pEnt && pEnt->IsPlayer() ? (CBasePlayer *)pEnt : NULL;
		if (!pPlayer)
		{
			SERVER_PRINT("msscript_body: no such player\n");
			return;
		}
		const char *pszOp = CMD_ARGV(2);
		int Target = CMD_ARGC() >= 4 ? atoi(CMD_ARGV(3)) : 0;
		CBaseEntity *pTarget = Target > gpGlobals->maxClients && Target < MSHOST_MAX_ENTS && Target < gpGlobals->maxEntities ? MSHost_Entity(Target) : NULL;
		CMSMonster *pMonster = pTarget && pTarget->IsMSMonster() && !pTarget->IsPlayer() ? (CMSMonster *)pTarget : NULL;
		if (!stricmp(pszOp, "window"))
			g_engfuncs.pfnSetClientKeyValue(idx, g_engfuncs.pfnGetInfoKeyBuffer(pPlayer->edict()), (char *)"_h9vgui", (char *)CMD_ARGV(3));
		else if (!stricmp(pszOp, "give") && pMonster)
			Carry(pMonster, CMD_ARGV(4), atoi(CMD_ARGV(5)));
		else if (!stricmp(pszOp, "kill") && pMonster)
			pMonster->Killed(pPlayer->pev, GIB_NEVER);
		else if (!stricmp(pszOp, "use"))
		{
			Vector Eyes = pPlayer->pev->origin + pPlayer->pev->view_ofs;
			CMSMonster *pNear = NULL;
			for (int i = 0; i < BODIES_MAX; i++)
			{
				CMSMonster *pBody = s_Bodies[i].pEdict && s_Bodies[i].Died > 0 ? MonsterOf(s_Bodies[i]) : NULL;
				if (pBody && (!pNear || (PlaceOf(pBody) - Eyes).Length() < (PlaceOf(pNear) - Eyes).Length()))
					pNear = pBody;
			}
			if (pNear)
			{
				gpGlobals->v_forward = (PlaceOf(pNear) - Eyes).Normalize();
				MSBodies_Use(pPlayer, Eyes);
			}
		}
		else if (!stricmp(pszOp, "take") || !stricmp(pszOp, "money") || !stricmp(pszOp, "close"))
			MSChests_Command(pPlayer);
		msstring Line = UTIL_VarArgs("msbody: player %d %s, credits %d, window %s:", idx, pPlayer->IsAlive() ? "alive" : "dead", (int)pPlayer->m_Gold,
									 !s_Chest[idx].Open ? "no" : s_Chest[idx].Drawn ? "yes" : "given");
		for (int c = 0; c < pPlayer->m_Inventory.size(); c++)
			if (pPlayer->m_Inventory[c].Count > 0 && Line.len() < 400)
			{
				Line += " ";
				Line += pPlayer->m_Inventory[c].Kind;
				Line += UTIL_VarArgs("=%d", pPlayer->m_Inventory[c].Count);
			}
		Line += "\n";
		SERVER_PRINT(Line.c_str());
	}
	int n = 0;
	for (int i = 0; i < BODIES_MAX; i++)
	{
		body_t &B = s_Bodies[i];
		CMSMonster *pMonster = B.pEdict ? MonsterOf(B) : NULL;
		if (!pMonster)
			continue;
		msstring Line = UTIL_VarArgs("msbody: #%d %s %s, dead %.0f s, goes in %.0f s, at %.0f %.0f %.0f, credits %d:", ENTINDEX(B.pEdict), pMonster->DisplayName(),
									 pMonster->IsAlive() ? "alive" : B.Going ? "fading" : "body", B.Died > 0 ? gpGlobals->time - B.Died : 0.0f,
									 pMonster->IsAlive() ? 0.0f : pMonster->pev->nextthink - gpGlobals->time, pMonster->pev->origin.x, pMonster->pev->origin.y, pMonster->pev->origin.z,
									 ChestGold(pMonster));
		msstore_t *pStore = MSStore_Get(StoreName(B.pEdict));
		for (int s = 0; pStore && s < pStore->Items.size() && Line.len() < 400; s++)
		{
			Line += UTIL_VarArgs(" %d:", s);
			Line += pStore->Items[s].Kind;
			Line += UTIL_VarArgs("=%d", pStore->Items[s].Count);
		}
		Line += "\n";
		SERVER_PRINT(Line.c_str());
		n++;
	}
	SERVER_PRINT(UTIL_VarArgs("msbody: %d bodies and carriers\n", n));
}
