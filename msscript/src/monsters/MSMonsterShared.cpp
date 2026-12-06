/*

	MSMonster.cpp - Extended functionality for Master Sword monsters.

	*included by both dlls*

*/

#include "MSDLLHeaders.h"
#include "Half-life/monsters.h"
#include "animation.h"
#include "soundent.h"

#include "Script.h"

#include "Stats/Stats.h"
#include "Stats/Races.h"
//#include "Store.h"
#include "MSItemDefs.h"
//#include "Monsters/Bodyparts/Bodyparts.h"
#include "Stats/statdefs.h"
#include "Magic.h"
#ifndef MSSCRIPT // msscript: the monster and the stand-ins for items and the player; no HUD
#include "Weapons/Weapons.h"
#include "Syntax/Syntax.h"
#include "Weapons/GenericItem.h"
#include "../client/MasterSword/vgui_HUD.h"
#else
#include "msworld.h"
#include "Syntax.h"
#endif
#include "logfile.h"

void CMSMonster::Deactivate()
{
	//Clean up memory
	DeleteStats();

	if (Body)
	{
		Body->Delete();
		Body = NULL;
	}
	Gear.clear();

	CScriptedEnt::Deactivate();
}

CMSMonster::~CMSMonster()
{
	Deactivate();
}

CMSMonster::CMSMonster()
{
	m_HealRatio = 1.0f; //sethealratio: nothing holds
	m_HealRatioEnd = 0;
#ifdef MSSCRIPT // msscript: a monster whose script never says `gold` carries none (the encrypted value read from
				// untouched memory decodes to millions: a body's or a chest's gold)
	m_Gold = 0;
#endif
}
int CMSMonster::MSProperties() { return MS_NPC; }

bool CMSMonster::IsActing()
{
#ifndef MSSCRIPT // msscript: a monster in TS carries no items (Gear stays empty)
	bool Charging = false;
	for (int i = 0; i < Gear.size(); i++)
		if (Gear[i]->Attack_IsCharging())
		{
			Charging = true;
			break;
		}

	return FBitSet(m_StatusFlags, PLAYER_MOVE_ATTACKING) || Charging;
#else
	return FBitSet(m_StatusFlags, PLAYER_MOVE_ATTACKING) ? true : false;
#endif
}

//MiB JUN2010_19 - Check if the player is holding a shield up
bool CMSMonster::IsShielding()
{
#ifndef MSSCRIPT // msscript: a monster in TS carries no items (Gear stays empty)
	for (int i = 0; i < Gear.size(); i++)
		if (Gear[i]->CurrentAttack && msstring(Gear[i]->m_Name).starts_with("shields_"))
			return true;
	return false;
#else
	return false;
#endif
}

float CMSMonster::WalkSpeed(bool bParseSpeed) { return 1.0; }
float CMSMonster::RunSpeed(bool bParseSpeed) { return 1.0; }

void CMSMonster::CancelAttack()
{
	for (int i = 0; i < MAX_NPC_HANDS; i++)
		if (Hand(i))
			Hand(i)->CancelAttack();

#ifdef VALVE_DLL
	if (m_Activity == ACT_SPECIAL_ATTACK1)
	{
		StopWalking();
	}
#endif
}

CGenericItem *CMSMonster::GetContainer(const char *pNameSubstring)
{
#ifndef MSSCRIPT // msscript: a monster in TS carries no items (Gear stays empty)
	for (int i = 0; i < Gear.size(); i++)
		if (FBitSet(Gear[i]->MSProperties(), ITEM_CONTAINER) && strstr(Gear[i]->ItemName, pNameSubstring))
			return Gear[i];

	return NULL;
#else
	return NULL;
#endif
}
CGenericItem *CMSMonster::GetContainer(ulong ID)
{
#ifndef MSSCRIPT // msscript: a monster in TS carries no items (Gear stays empty)
	for (int i = 0; i < Gear.size(); i++)
		if (FBitSet(Gear[i]->MSProperties(), ITEM_CONTAINER) && Gear[i]->m_iId == ID)
			return Gear[i];

	return NULL;
#else
	return NULL;
#endif
}
CGenericItem *CMSMonster::GetGearItem(ulong ID)
{
#ifndef MSSCRIPT // msscript: a monster in TS carries no items (Gear stays empty)
	return Gear.GetItem(ID);
#else
	return NULL;
#endif
}
CGenericItem *CMSMonster::FindItem(ulong ID, bool CheckHands, bool CheckWorn, bool CheckPacks)
{
#ifndef MSSCRIPT // msscript: a monster in TS carries no items (Gear stays empty)
	for (int i = 0; i < Gear.size(); i++)
	{
		CGenericItem *pPack = Gear[i];

		if ((pPack->m_Location == ITEMPOS_HANDS && CheckHands) ||
			(pPack->m_Location > ITEMPOS_HANDS && CheckWorn))
		{
			if (pPack->m_iId == ID)
				return pPack;
		}

		if (!CheckPacks || !FBitSet(pPack->MSProperties(), ITEM_CONTAINER))
			continue;

		for (int n = 0; n < pPack->Container_ItemCount(); n++)
		{
			CGenericItem *pPackItem = pPack->Container_GetItem(n);
			if (pPackItem->m_iId == ID)
				return pPackItem;
		}
	}

	return NULL;
#else
	return NULL;
#endif
}
//
// GetItem - Finds an item in a hand, worn, or inside a pack.
// -------
bool CMSMonster::GetItem(getitem_t &ItemDesc)
{
#ifndef MSSCRIPT // msscript: a monster in TS carries no items (Gear stays empty)
	ItemDesc.retFound = false;
	ItemDesc.retItem = NULL;
	ItemDesc.retContainer = NULL;

	//Loop twice.  First time, only check the hands.  Second time, check everything else
	for (int t = 0; t < 2; t++)
	{
		bool Loop_CheckHands = (t == 0);

		if ((ItemDesc.IgnoreHands && Loop_CheckHands) || (ItemDesc.IgnoreWornItems && !Loop_CheckHands))
			continue;

		for (int i = 0; i < Gear.size(); i++)
		{
			CGenericItem *pItem = Gear[i];

			if ((Loop_CheckHands && pItem->m_Location != ITEMPOS_HANDS)		 //On hand loop and item is not in hand
				|| (!Loop_CheckHands && pItem->m_Location == ITEMPOS_HANDS)) //On inv loop and item is in hand
				continue;

			if ((ItemDesc.CheckPartialName && pItem->ItemName.m_string.contains(ItemDesc.Name)) || (!ItemDesc.CheckPartialName && pItem->ItemName == ItemDesc.Name))
			{
				ItemDesc.retFound = true;
				ItemDesc.retItem = pItem;
				return true;
			}

			if (ItemDesc.IgnoreInsideContainers || !FBitSet(pItem->MSProperties(), ITEM_CONTAINER))
				continue;

			for (int n = 0; n < pItem->Container_ItemCount(); n++)
			{
				CGenericItem *pItemInPack = pItem->Container_GetItem(n);

				if ((ItemDesc.CheckPartialName && pItem->ItemName.m_string.contains(ItemDesc.Name)) || (!ItemDesc.CheckPartialName && pItemInPack->ItemName == ItemDesc.Name))
				{
					ItemDesc.retFound = true;
					ItemDesc.retItem = pItemInPack;
					ItemDesc.retContainer = pItem;
					return true;
				}
			}
		}
	}

	return NULL;
#else
	return false;
#endif
}

//
// GetItem - Finds an item in a hand or pack.  Won't return a worn item
// -------   If an item is returned and pPack is NULL, its in a hand
CGenericItem *CMSMonster::GetItem(const char *pItemName, CGenericItem **rpPack)
{
#ifndef MSSCRIPT // msscript: a monster in TS carries no items (Gear stays empty)
	if (rpPack)
		*rpPack = NULL;

	//Check hands first
	for (int i = 0; i < MAX_NPC_HANDS; i++)
		if (Hand(i) && strstr(Hand(i)->ItemName, pItemName))
			return Hand(i);

	//Check inside each pack
	for (int i = 0; i < Gear.size(); i++)
	{
		CGenericItem *pPack = Gear[i];

		if (!FBitSet(pPack->MSProperties(), ITEM_CONTAINER))
			continue;

		for (int n = 0; n < pPack->Container_ItemCount(); n++)
		{
			CGenericItem *pProjInPack = pPack->Container_GetItem(n);
			if (!strstr(pProjInPack->ItemName, pItemName))
				continue;

			if (rpPack)
				*rpPack = pPack;
			return pProjInPack;
		}
	}

	return NULL;
#else
	return NULL;
#endif
}

//
// GetItemInInventory - Finds the first weapon in inventory after the specified ID.
// ------------------   If no start item is found, then the first valid item is returned
//						If an item is returned and pPack is NULL, the item is being worn (bows)
//						MiB JUN2010_16 - Added a SearchName property. Defaults to "", uses .starts_with(SearchName) to determine if it should return or not
CGenericItem *CMSMonster::GetItemInInventory(uint StartID, bool WeaponOnly, bool CheckHands, bool CheckWorn, msstring SearchName)
{
#ifndef MSSCRIPT // msscript: a monster in TS carries no items (Gear stays empty)
	static mslist<CGenericItem *> Items;
	Items.clearitems();

	//Check hands first
	if (CheckHands)
		for (int i = 0; i < MAX_NPC_HANDS; i++)
		{
			CGenericItem *pItem = Hand(i);
			if (pItem)
				if (!SearchName.len() || msstring(pItem->m_Name).starts_with(SearchName))
					Items.add(pItem);
		}

	//Check inside each pack
	for (int i = 0; i < Gear.size(); i++)
	{
		CGenericItem *pPack = Gear[i];

		if (pPack->m_Location == ITEMPOS_HANDS && !CheckHands)
			continue;

		if (pPack->m_Location > ITEMPOS_HANDS && !CheckWorn)
			continue;

		if (!SearchName.len() || msstring(pPack->m_Name).starts_with(SearchName))
			Items.add(pPack);

		if (!FBitSet(pPack->MSProperties(), ITEM_CONTAINER))
			continue;

		for (int n = 0; n < pPack->Container_ItemCount(); n++)
		{
			CGenericItem *pItem = pPack->Container_GetItem(n);
			if (!SearchName.len() || msstring(pItem->m_Name).starts_with(SearchName))
				Items.add(pItem);
		}
	}

	//Remove items that aren't weapons
	if (WeaponOnly)
		for (int i = 0; i < Items.size(); i++)
		{
			CGenericItem *pItem = Items[i];

			if (!pItem->m_Attacks.size())
				Items.erase(i--);
		}

	bool UseNextItem = false;
	for (int i = 0; i < Items.size(); i++)
	{
		CGenericItem *pItem = Items[i];

		if (!UseNextItem)
		{								 //Need Braces for logic
			if (pItem->m_iId == StartID) //Found start item, return the next valid item
				UseNextItem = true;
		}
		else
			return pItem; //This is the first item after the start item
	}

	if (Items.size()) //Item with StartID wasn't found, use the first valid item found
		return Items[0];

	return NULL;
#else
	return NULL;
#endif
}
//Find a free hand
//-1 if none
int CMSMonster::NewItemHand(CGenericItem *pItem, bool CheckWeight, bool bVerbose, bool FreeHands, char *pszErrorString)
{
#ifndef MSSCRIPT // msscript: a monster in TS carries no items (Gear stays empty)
	for (int i = 0; i < MAX_NPC_HANDS; i++)
		if (!Hand(i))
			return i;

	return -1;
#else
	return -1;
#endif
}
//Weight check
bool CMSMonster::CanHold(CGenericItem *pItem, bool bVerbose, char *pszErrorString)
{
#ifndef MSSCRIPT // msscript: a monster in TS carries no items (Gear stays empty)
	//No weight check for monsters
	return true;
#else
	return false;
#endif
}

bool CMSMonster::AddItem(CGenericItem *pItem, bool ToHand, bool CheckWeight, int ForceHand)
{
#ifndef MSSCRIPT // msscript: a monster in TS carries no items (Gear stays empty)
	//If ToHand is false, just call AddToOwner.   This is for adding wearables straight to the body, bypassing hands
	if (!pItem)
		return false;

	if (ToHand)
	{
		int iAddHand = (ForceHand >= 0) ? ForceHand : -1;

		if (iAddHand < 0)
		{
			iAddHand = NewItemHand(pItem, !CheckWeight, false);
			if (iAddHand < 0)
				return false;
		}

		pItem->m_Location = ITEMPOS_HANDS;
		pItem->m_Hand = iAddHand;
	}
	else if (!CanHold(pItem))
		return false;

	pItem->AddToOwner(this);
	pItem->CallScriptEvent("game_newowner");

	if (ToHand)
		pItem->CallScriptEvent("game_pickup");

#ifdef VALVE_DLL //Server only, to prevent sync errors
	if (ToHand)
		SwitchHands(pItem->m_Hand, true);
#endif

	return true;
#else
	return false;
#endif
}
bool CMSMonster::RemoveItem(CGenericItem *pItem)
{
#ifndef MSSCRIPT // msscript: a monster in TS carries no items (Gear stays empty)
	if (!pItem)
		return false;

	bool IsActiveItem = (pItem->m_Location == ITEMPOS_HANDS) && (ActiveItem() == pItem);

	//If it was the active hand, call holster
	if (IsActiveItem && pItem->CanHolster())
		pItem->Holster();

	pItem->RemoveFromOwner();

	//Swtich to the other hand or if player, player hands
	if (IsActiveItem)
		SwitchToBestHand(); //Must be called after the item is removed

	return true;
#else
	return false;
#endif
}

CGenericItem *CMSMonster::ActiveItem()
{
	return Hand(m_CurrentHand);
}

//Switchs to a held item as the current item
bool CMSMonster ::SwitchHands(int iHand, bool bVerbose)
{
#ifndef MSSCRIPT // msscript: a monster in TS carries no items (Gear stays empty)
	if (!Hand(iHand) || Hand(iHand)->CanDeploy()) //an empty hand was a call through NULL
		return false;

	if (ActiveItem() && ActiveItem()->CanHolster())
		ActiveItem()->Holster();

	m_CurrentHand = iHand;

	ActiveItem()->Deploy();
	return true;
#else
	return false;
#endif
}
//Switchs to the best hand
bool CMSMonster ::SwitchToBestHand()
{
#ifndef MSSCRIPT // msscript: a monster in TS carries no items (Gear stays empty)
	for (int i = 0; i < MAX_NPC_HANDS; i++)
		if (SwitchHands(i))
			return true;

	return true;
#else
	return false;
#endif
}
CGenericItem *CMSMonster ::Hand(int iHand)
{
#ifndef MSSCRIPT // msscript: a monster in TS carries no items (Gear stays empty)
	if (iHand < 0 || iHand >= MAX_NPC_HANDS)
		return NULL;

	for (int i = 0; i < Gear.size(); i++)
	{
		CGenericItem *pItem = Gear[i];
		if (pItem->m_Location == ITEMPOS_HANDS && pItem->m_Hand == iHand)
			return pItem;
	}

	return NULL;
#else
	return NULL;
#endif
}

//The kind of a worn body armour. Its script's ARMOR_KIND (cloth, leather, plate) says it where it is set:
//what it hides of the body is its type, ARMOR_TYPE, and a leather suit can hide arms and legs as plate does.
//Without it, the type: leather is light and anything else heavy, but Maldora's Robes, which are cloth.
//Helmets are labelled platemail and the cloak leather (crest_cloak_blue): neither is body armour.
int ArmorClassOf(CGenericItem *pItem)
{
#ifndef MSSCRIPT // msscript: no worn armour in TS
	if (!pItem || !pItem->IsWorn() || !msstring(pItem->m_Name).starts_with("armor_") || msstring(pItem->m_Name).starts_with("armor_helm"))
		return -1;
	msstring Kind = pItem->GetFirstScriptVar("ARMOR_KIND");
	if (Kind == "cloth")
		return ARMOR_CLOTH;
	if (Kind == "leather")
		return ARMOR_LIGHT;
	if (Kind == "plate")
		return ARMOR_HEAVY;
	if (!stricmp(pItem->m_Name, "armor_rm"))
		return ARMOR_CLOTH;
	return msstring(pItem->GetFirstScriptVar("ARMOR_TYPE")) == "leather" ? ARMOR_LIGHT : ARMOR_HEAVY;
#else
	return -1;
#endif
}

float CMSMonster::Weight()
{
#ifndef MSSCRIPT // msscript: a monster in TS carries no items (Gear stays empty)
	float Total = Gear.FilledVolume();

	//Armor Training: worn body armour weighs less on whoever is used to wearing it. Up to ARMOR_WEIGHT_RELIEF of its
	//weight at the level cap, by the sub-skill of its kind or the skill's level, the higher (the level is the mean of
	//three sub-skills, and alone it would weigh more on whoever trained one).
#define ARMOR_WEIGHT_RELIEF 0.30f
	if (IsPlayer())
		for (int i = 0; i < Gear.size(); i++)
		{
			int Class = ArmorClassOf(Gear[i]);
			if (Class >= 0)
				Total -= Gear[i]->Weight() * ARMOR_WEIGHT_RELIEF * min(1.0f, max(GetSkillStat(SKILL_ARMORTRAINING, Class), GetSkillStat(SKILL_ARMORTRAINING)) / (float)CHAR_LEVEL_CAP);
		}
	return Total;
#else
	return 0;
#endif
}

void CMSMonster ::DropAllItems()
{
#ifndef MSSCRIPT // msscript: a monster in TS carries no items (Gear stays empty)
	//Drop all items... Called here so it won't crash if I kill myself
	for (int i = Gear.size() - 1; i >= 0; i--) //from the end: Drop takes the item out of the list, so going up skipped every other one
		if (Gear[i]) Gear[i]->Drop();
#else
#endif
}

bool CMSMonster::CreateStats()
{
	startdbg;
	if (m_StatsCreated)
		return true;

	dbg("Create Stats");
	CStat::InitStatList(m_Stats);

	m_PlayerDamage.reserve_once(MAXPLAYERS, MAXPLAYERS);
	memset(&m_PlayerDamage[0], 0, sizeof(m_PlayerDamage[0]) * MAXPLAYERS); // reserve_once leaves it as it was
	//foreach( i, MAXPLAYERS ) m_PlayerDamage[i] = msnew playerdamage_t;

	dbg("Clear player damage memory");
	//foreach( i, MAXPLAYERS ) ZeroMemory( m_PlayerDamage[i], sizeof(playerdamage_t) );

	m_Race[0] = 0;
	m_SayTextRange = SPEECH_LOCAL_RANGE;
	StoreEntity(this, ENT_ME);

	m_StatsCreated = true;

	enddbg("CMSMonster::CreateStats");
	return true;
}
void CMSMonster::DeleteStats()
{
	//Must set these pointers to NULL
	//When the server shutsdown, all players call this twice; the second time nothing should be deallocated
	//if( m_PlayerDamage ) foreach( i, MAXPLAYERS ) { delete (playerdamage_t *) m_PlayerDamage[i]; m_PlayerDamage[i] = NULL;	}

	m_PlayerDamage.clear();
	m_Stats.clear();

#ifdef MEM_ENCRYPT
	m_Gold.UnRegister();
#endif
}

int CMSMonster::GetSkillStat(msstring_ref StatName, int StatProperty)
{

	CStat *pStat = FindStat(StatName);
	if (!pStat || StatProperty >= (signed)pStat->m_SubStats.size())
		return 0;

	return pStat->m_SubStats[StatProperty].Value;
}
int CMSMonster::GetSkillStat(int iStatIdx, int StatProperty)
{
	CStat *pStat = FindStat(iStatIdx);
	if (!pStat || StatProperty >= (signed)pStat->m_SubStats.size())
		return 0;

	return pStat->m_SubStats[StatProperty].Value;
}

int CMSMonster::GetSkillStatCount()
{
	return SKILL_MAX_STATS;
}
CStat *CMSMonster::FindStat(int idx)
{
	if (idx < 0 || idx >= (signed)m_Stats.size())
		return NULL;

	return &m_Stats[idx];
}
CStat *CMSMonster::FindStat(msstring_ref Name)
{
	for (int i = 0; i < m_Stats.size(); i++)
		if (!stricmp(m_Stats[i].m_Name, Name)) //case in-sensitive compare
			return &m_Stats[i];

	return NULL;
}

int CMSMonster::GetStat(int iStatIdx, int iStatType)
{
	CStat *TheStat = NULL;

	//Dont calculate natural stats for monsters, just use the set values
#ifdef MSSCRIPT // msscript: a TS player trains guns, not Archery or Spell Casting (hidden: stats.cpp SkillIsShown): the gun
				// skills take their place, each by what it asks of the body (Heavy and Specials strength and constitution,
				// Sidearms and Primaries dexterity and awareness, Energy's technique wisdom). Melee counts as Classic's
	if (IsPlayer() && iStatType == 0)
	{
		float Side = GetSkillStat(SKILL_SIDEARMS), Prim = GetSkillStat(SKILL_PRIMARIES), Spec = GetSkillStat(SKILL_SPECIALS),
			  Heavy = GetSkillStat(SKILL_HEAVY), Energy = GetSkillStat(SKILL_ENERGY);
		switch (iStatIdx)
		{
		case NATURAL_STR:
			return (GetSkillStat(SKILL_SWORDSMANSHIP) * 1.5 + GetSkillStat(SKILL_MARTIALARTS) + GetSkillStat(SKILL_AXEHANDLING) * 2.0 +
					GetSkillStat(SKILL_BLUNTARMS) * 1.9 + GetSkillStat(SKILL_POLEARMS) * 0.6 + GetSkillStat(SKILL_SMALLARMS) * 0.8 +
					Heavy * 1.5 + Spec * 0.8 + Prim * 0.4) /
				   4;
		case NATURAL_DEX:
			return (GetSkillStat(SKILL_SWORDSMANSHIP) * 0.6 + GetSkillStat(SKILL_MARTIALARTS) + GetSkillStat(SKILL_AXEHANDLING) * 0.6 +
					GetSkillStat(SKILL_BLUNTARMS) * 0.6 + GetSkillStat(SKILL_SMALLARMS) * 1.5 + GetSkillStat(SKILL_POLEARMS) * 2.0 +
					Side * 1.5 + Prim * 1.0 + Energy * 0.6) /
				   6;
		case NATURAL_CON:
			return (GetSkillStat(SKILL_POLEARMS) * 1.0 + Heavy * 1.5 + Spec * 1.0 + Prim * 0.5) / 2;
		case NATURAL_AWR:
			return (GetSkillStat(SKILL_SWORDSMANSHIP) * 0.5 + GetSkillStat(SKILL_MARTIALARTS) * 2.0 + GetSkillStat(SKILL_AXEHANDLING) * 0.5 +
					GetSkillStat(SKILL_BLUNTARMS) * 0.5 + GetSkillStat(SKILL_SMALLARMS) * 1.5 + GetSkillStat(SKILL_POLEARMS) * 2.0 +
					Prim * 1.5 + Side * 1.0 + Spec * 0.5) /
				   7;
		case NATURAL_FIT:
			return (GetSkillStat(SKILL_SWORDSMANSHIP) + GetSkillStat(SKILL_MARTIALARTS) + GetSkillStat(SKILL_AXEHANDLING) * 1.5 +
					GetSkillStat(SKILL_BLUNTARMS) * 1.5 + GetSkillStat(SKILL_SMALLARMS) * 0.7 + GetSkillStat(SKILL_POLEARMS) * 0.7 +
					Heavy * 1.0 + Spec * 0.5 + Prim * 0.3) /
				   5;
		case NATURAL_WIS:
			return 1 + Energy * 1.75;
		}
		return 0;
	}
#else
	if (IsPlayer() && iStatType == 0)
	{
		switch (iStatIdx)
		{
		case NATURAL_STR:
			return (GetSkillStat(SKILL_SWORDSMANSHIP) * 1.5 +
					GetSkillStat(SKILL_MARTIALARTS) +
					GetSkillStat(SKILL_AXEHANDLING) * 2.0 +
					GetSkillStat(SKILL_BLUNTARMS) * 1.9 +
					(GetSkillStat(SKILL_POLEARMS) * 0.6f) +
					(GetSkillStat(SKILL_SMALLARMS) * 0.8) +
					(GetSkillStat(SKILL_ARCHERY) * 0.5)) /
				   4;
		case NATURAL_DEX: //How fast u can move
			return (GetSkillStat(SKILL_SWORDSMANSHIP) * 0.6 +
					GetSkillStat(SKILL_MARTIALARTS) +
					GetSkillStat(SKILL_AXEHANDLING) * 0.6 +
					GetSkillStat(SKILL_BLUNTARMS) * 0.6 +
					(GetSkillStat(SKILL_SMALLARMS) * 1.5) +
					(GetSkillStat(SKILL_POLEARMS) * 2.0f) +
					(GetSkillStat(SKILL_ARCHERY) * 1.5)) /
				   6;
		case NATURAL_CON:
			return (GetSkillStat(SKILL_ARCHERY) * 1.5 +
					/*GetSkillStat(SKILL_PARRY) + */
					(GetSkillStat(SKILL_POLEARMS) * 1.0f) +
					GetSkillStat(SKILL_SPELLCASTING) * 2.0) /
				   2;
		case NATURAL_AWR:
			//Archery & [strike]parry[/strike] MA count the most for awareness
			return (GetSkillStat(SKILL_SWORDSMANSHIP) * 0.5f +
					(GetSkillStat(SKILL_MARTIALARTS) * 2.0f) +
					GetSkillStat(SKILL_AXEHANDLING) * 0.5f +
					GetSkillStat(SKILL_BLUNTARMS) * 0.5f +
					(GetSkillStat(SKILL_SMALLARMS) * 1.5f) +
					(GetSkillStat(SKILL_ARCHERY) * 2.0f) +
					(GetSkillStat(SKILL_POLEARMS) * 2.0f)
					/*(GetSkillStat(SKILL_PARRY) * 2.0f)*/) /
				   7;
		case NATURAL_FIT:
			//Archery & smallarms barely count for fitness
			return (GetSkillStat(SKILL_SWORDSMANSHIP) +
					GetSkillStat(SKILL_MARTIALARTS) +
					(GetSkillStat(SKILL_AXEHANDLING) * 1.5) +
					(GetSkillStat(SKILL_BLUNTARMS) * 1.5) +
					/*GetSkillStat(SKILL_PARRY) + */
					(GetSkillStat(SKILL_SMALLARMS) * 0.7) +
					(GetSkillStat(SKILL_POLEARMS) * 0.7f) +
					(GetSkillStat(SKILL_ARCHERY) * 0.6)) /
				   5;
		case NATURAL_WIS:
			return (1 +										  /*GetSkillStat(SKILL_PARRY) /2 +*/
					GetSkillStat(SKILL_SPELLCASTING) * 1.75); //Thothie - how about SC counts for wisdom more than parry?
		}
		return 0;
	}
#endif

	TheStat = FindStat(iStatIdx);
	return TheStat ? TheStat->Value() : 0;
}

long double GetExpNeeded(int StatValue)
{
	//In its own function for consistency
	long double Value = pow(1.248, StatValue) * (4.0 * StatValue);
	return Value;
}

int CMSMonster ::GiveGold(int iAmount, bool fVerbose)
{
	int GoldAmt = m_Gold;
	int MaxSubtract = -GoldAmt;
	int CappedChangeAmt = max(MaxSubtract, iAmount); //Ensure that I don't add (-gold), causing a negative gold amount
	m_Gold += CappedChangeAmt;
	return m_Gold;
}
