// msscript: Classic's stores (createstore, addstoreitem, offerstore, npcstore.remove: Store.cpp's CStore), ours. A store is a
// named list of item kinds with how many of each, and gold; chests are stores offered with "inv": the player takes what is
// in it. Host-free: the harness and the plugin share it; the plugin shows a store in H9's search window (src/plugin/chests.cpp)
#pragma once

struct msstoreitem_t
{
	msstring Kind; // the item script: gun_ak47
	int Count;	   // 0 once all were taken: the entry stays, so the window's cells keep their places
	unsigned Roll;  // a rolled copy (character/rolls.h), always one and an entry of its own; 0: plain (a weapon or armour that rolls is
					// rolled as it is taken)
	unsigned State; // its wear and attachments (inventory.h MSSTATE_*), 0: as new
	int Owner;		// the only player who may take it: his userid (a boss's piece for him, msscript_boss_loot 1); 0 anyone
};
struct msstore_t
{
	msstring Name;
	mslist<msstoreitem_t> Items;
	int Gold;	 // Classic's gold pouches (addstoreitem <store> gold_pouch_<n> <bags>): n gold a bag
	int Changes; // counted up at each change, for a window showing it
	bool Opened; // offered to a player before
};

// As Classic's offerstore flags (Store.h STORE_BUY, STORE_SELL, STORE_INV)
#define MSSTORE_BUY (1 << 0)
#define MSSTORE_SELL (1 << 1)
#define MSSTORE_INV (1 << 2)

msstore_t *MSStore_Get(const char *pszName);	// NULL when there is none
msstore_t *MSStore_Create(const char *pszName); // the one by that name, made when there is none (its items kept, as Classic's)
// <item> [quantity]: an item script, or gold_pouch_<n>; false with the reason when there is no such item
bool MSStore_AddItem(msstore_t *pStore, const char *pszItem, int Count, msstring &Why);
// A rolled copy (Roll, and State: its wear and attachments), Owner's alone when not 0 (a userid): an entry of its own, never added to
// another. False with the reason when there is no such item
bool MSStore_AddRolled(msstore_t *pStore, const char *pszItem, unsigned Roll, unsigned State, msstring &Why, int Owner = 0);
void MSStore_RemoveItem(msstore_t *pStore, const char *pszItem); // NULL: every item
void MSStore_Deactivate(const char *pszName);					 // gone, as Classic's CStore::Deactivate
void MSStore_ClearAll();										 // the map's end

// offerstore: the host shows the store to the player (the plugin: H9's search window). False when it cannot, and the
// script's <callback>_fail runs. NULL (the harness): the store is printed to the console
class CMSMonster;
typedef bool (*msstoreoffer_f)(msstore_t *pStore, CBasePlayer *pPlayer, CMSMonster *pVendor, int Flags, const char *pszCallback);
extern msstoreoffer_f g_MSStoreOffer;

// A chest of the plugin's own that is no monster (strike.cpp's end chest and supply caches): its store, one for each player, offered
// in the same window (chests.cpp's MSChests_OfferPlain), take-only; the owner hears of each take (Got of the entry Item; Item.Count
// already the rest)
typedef void (*mschesttaken_f)(CBasePlayer *pPlayer, msstore_t *pStore, const msstoreitem_t &Item, int Got);
