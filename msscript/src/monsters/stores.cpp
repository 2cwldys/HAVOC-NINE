// msscript: Classic's stores, as Store.cpp keeps them (CStore::m_gStores: by name, an item added again adds to its count).
// Ours, host-free (see stores.h). Only what a chest needs is kept of an entry: its kind and how many, and a rolled copy's roll
// and state (an entry of its own); prices, sell ratios and bundles are a vendor's, later
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "../character/inventory.h"
#include "stores.h"

msstoreoffer_f g_MSStoreOffer = NULL;
static mslist<msstore_t *> s_Stores;

msstore_t *MSStore_Get(const char *pszName)
{
	for (int i = 0; i < s_Stores.size(); i++)
		if (!stricmp(s_Stores[i]->Name, pszName))
			return s_Stores[i];
	return NULL;
}

msstore_t *MSStore_Create(const char *pszName)
{
	msstore_t *pStore = MSStore_Get(pszName);
	if (pStore)
		return pStore;
	pStore = new msstore_t;
	pStore->Name = pszName;
	pStore->Gold = 0;
	pStore->Changes = 0;
	pStore->Opened = false;
	s_Stores.add(pStore);
	return pStore;
}

bool MSStore_AddItem(msstore_t *pStore, const char *pszItem, int Count, msstring &Why)
{
	if (!pStore || !pszItem || Count < 1)
		return false;
	// Classic's gold in a chest: its add_gold puts gold_pouch_<n> bags in the store (base_treasurechest.script); here the
	// gold itself, taken from the window's money row
	if (!strnicmp(pszItem, "gold_pouch_", 11) && atoi(pszItem + 11) > 0)
	{
		pStore->Gold += atoi(pszItem + 11) * Count;
		pStore->Changes++;
		return true;
	}
	const msitemkind_t *pKind = MSItem_Kind(pszItem);
	if (!pKind)
	{
		Why = msstring("non-existant item ") + pszItem;
		return false;
	}
	// what belongs to Apollo RP's inventory lies nowhere where Apollo RP is not (no error: a chest's script need not ask)
	if (const_cast<msitemkind_t *>(pKind)->Belonging.len() && (!g_pfnMSGiveBelonging || g_pfnMSGiveBelonging(NULL, "", 0) < 0))
		return true;
	pStore->Changes++;
	for (int i = 0; i < pStore->Items.size(); i++)
		if (!pStore->Items[i].Roll && !pStore->Items[i].State && !pStore->Items[i].Owner && !stricmp(pStore->Items[i].Kind, const_cast<msitemkind_t *>(pKind)->Script.c_str()))
		{
			pStore->Items[i].Count += Count;
			return true;
		}
	msstoreitem_t Item;
	Item.Kind = const_cast<msitemkind_t *>(pKind)->Script;
	Item.Count = Count;
	Item.Roll = Item.State = 0;
	Item.Owner = 0;
	pStore->Items.add(Item);
	return true;
}

bool MSStore_AddRolled(msstore_t *pStore, const char *pszItem, unsigned Roll, unsigned State, msstring &Why, int Owner)
{
	if (!Roll && !State && !Owner)
		return MSStore_AddItem(pStore, pszItem, 1, Why);
	if (!pStore || !pszItem)
		return false;
	const msitemkind_t *pKind = MSItem_Kind(pszItem);
	if (!pKind)
	{
		Why = msstring("non-existant item ") + pszItem;
		return false;
	}
	pStore->Changes++;
	msstoreitem_t Item;
	Item.Kind = const_cast<msitemkind_t *>(pKind)->Script;
	Item.Count = 1;
	Item.Roll = Roll;
	Item.State = State;
	Item.Owner = Owner;
	pStore->Items.add(Item);
	return true;
}

void MSStore_RemoveItem(msstore_t *pStore, const char *pszItem)
{
	if (!pStore)
		return;
	pStore->Changes++;
	if (!pszItem)
	{
		pStore->Items.clearitems();
		pStore->Gold = 0;
		return;
	}
	for (int i = 0; i < pStore->Items.size(); i++)
		if (!stricmp(pStore->Items[i].Kind, pszItem))
		{
			pStore->Items.erase(i);
			break;
		}
}

void MSStore_Deactivate(const char *pszName)
{
	for (int i = 0; i < s_Stores.size(); i++)
		if (!stricmp(s_Stores[i]->Name, pszName))
		{
			delete s_Stores[i];
			s_Stores.erase(i);
			return;
		}
}

void MSStore_ClearAll()
{
	for (int i = 0; i < s_Stores.size(); i++)
		delete s_Stores[i];
	s_Stores.clearitems();
}
