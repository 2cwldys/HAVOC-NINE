//
//  Character functions for the Server
//

#include "inc_weapondefs.h"
#include "Stats/Stats.h"
#ifndef MSSCRIPT // msscript: the same headers where the plugin keeps them; no central server, no spells
#include "../MS/Global.h"
#include "MSCentral.h"
#include "logfile.h"
#include "MSCharacter.h"
#include "../MS/Magic.h"
#include "../MS/Script.h"
#else
#include "Global.h"
#include "logfile.h"
#include "MSCharacter.h"
#include "Script.h"
#include "Magic.h"
#include "inventory.h"
#include "character.h"
#endif

#ifndef _WIN32
#include "sys/io.h"
#endif

#ifdef VALVE_DLL
//"wear <id>": a thing of the player's put on from where it is. One that is held is worn as "use" wears it. One in
//a pack is first asked about as if it were held (CanWearItem: it is wearable, the body has the place, the place has
//room; it says why not), so that a refusal moves nothing; then it leaves the pack, joins what the player wears and
//is worn. The client is told as of any other change: the pack says what left it and the item is sent as worn.
#ifndef MSSCRIPT // msscript: items are never made in TS
bool CBasePlayer::WearItemByID(ulong ID)
{
	CGenericItem *pItem = MSUtil_GetItemByID(ID, this);
	if (!pItem || !FBitSet(pItem->MSProperties(), ITEM_WEARABLE) || FBitSet(pItem->MSProperties(), ITEM_SPELL))
		return false;
	if (pItem->IsWorn() || pItem->CurrentAttack)
		return false;

	CGenericItem *pPack = pItem->m_pParentContainer;
	if (!pPack)
		return (pItem->m_pOwner == this) ? pItem->WearItem() : false;

	//A thing in a pack has no owner of its own: it is given one for the asking alone
	pItem->m_pOwner = this;
	pItem->m_pPlayer = this;
	bool fCanWear = pItem->CanWearItem();
	pItem->m_pOwner = NULL;
	pItem->m_pPlayer = NULL;
	if (!fCanWear)
		return false;

	pItem->SetThink(NULL);
	pItem->RemoveFromOwner(); //out of the pack
	if (AddItem(pItem, false, true))
	{
		pItem->CallScriptEvent("removefrompack"); //old
		pItem->CallScriptEvent("game_removefrompack");
		if (pItem->WearItem())
			return true;
	}

	//Not worn after all (it was asked about, so this is not expected): back where it was, or in any pack that takes
	//it, or as a last resort in a hand or on the ground. Nothing is lost
	if (!pItem->PutInPack(pPack) && !PutInAnyPack(pItem, false))
		if (!pItem->GiveTo(this, false, false))
			DropItem(pItem, true, false);
	return false;
}
#endif
#endif

//A calling's gear for a new character (docs/CALLINGS.md), from global.script's table, after its skills
//(SetNewCharSkills, as what can be carried is counted from them): what is worn, what the packs hold, what is
//held, and the spells. A name the game has no item of is passed over.
#ifndef MSSCRIPT // msscript: items are never made in TS
void CBasePlayer::GiveCalling(calling_t &Calling)
{
	//Worn, in the table's order: the packs come before what goes in them
	for (int i = 0; i < Calling.Worn.size(); i++)
	{
		CGenericItem *pItem = NewGenericItem(Calling.Worn[i]);
		if (!pItem)
			continue;
		if (!AddItem(pItem, false, true) || !pItem->WearItem())
			pItem->SUB_Remove();
	}

	//"pack:item:count": into the worn pack of that name, else any pack that takes it. A count of a groupable
	//item (arrows) is one stack, of anything else that many items
	for (int i = 0; i < Calling.Packs.size(); i++)
	{
		msstringlist Parts;
		TokenizeString(Calling.Packs[i], Parts, ":");
		if (Parts.size() < 2)
			continue;
		CGenericItem *pPack = NULL;
		for (int g = 0; g < Gear.size(); g++)
			if (Gear[g]->ItemName == Parts[0] && FBitSet(Gear[g]->MSProperties(), ITEM_CONTAINER))
			{
				pPack = Gear[g];
				break;
			}
		int Count = (Parts.size() >= 3) ? max(1, atoi(Parts[2])) : 1;
		for (int n = 0; n < Count; n++)
		{
			CGenericItem *pItem = NewGenericItem(Parts[1]);
			if (!pItem)
				break;
			if (FBitSet(pItem->MSProperties(), ITEM_GROUPABLE))
			{
				pItem->iQuantity = Count;
				n = Count;
			}
			if (!(pPack && pItem->PutInPack(pPack)) && !PutInAnyPack(pItem, false))
				pItem->SUB_Remove();
		}
	}

	//Held: each in the hand it prefers, as the Commoner's weapon is (a shield on the left). What the hands
	//cannot take (a two-handed weapon beside another) goes in a pack that takes it, a sheath or a holster
	for (int i = 0; i < Calling.Hands.size(); i++)
	{
		CGenericItem *pItem = NewGenericItem(Calling.Hands[i]);
		if (pItem && !AddItem(pItem, true, true) && !PutInAnyPack(pItem, false))
			pItem->SUB_Remove();
	}

	for (int i = 0; i < Calling.Spells.size(); i++)
	{
		CGenericItem *pItem = NewGenericItem(Calling.Spells[i]);
		if (!pItem)
			continue;
		if (FBitSet(pItem->MSProperties(), ITEM_SPELL))
			LearnSpell(pItem->ItemName, false);
		pItem->SUB_Remove();
	}
}
#endif

#ifndef MSSCRIPT // msscript: a TS player's character is made by MSHost_NewCharacter (src/character/character.cpp): no items, body or calling in TS
void CBasePlayer::CreateChar(createchar_t &CharData)
{
	//Create a new character, using the options the user specified.
	//A custom savedata_t struct can be created for the new
	//character and passed to SaveAll, but any items the character
	//starts with need to be added to Gear

	savedata_t Data;
	memset(&Data, 0, sizeof(savedata_t));

	strncpy(Data.Name, CharData.Name, sizeof(Data.Name));
	Data.Name[sizeof(Data.Name) - 1] = 0;
	strncpy(Data.Race, CharData.Race, sizeof(Data.Race)); // MIB FEB2015_21 [RACE_MENU] - Create with given race
	Data.Race[sizeof(Data.Race) - 1] = 0;
	strncpy(Data.MapName, MSGlobals::MapName, sizeof(Data.MapName));
	Data.Gender = CharData.Gender;
	Data.Gold = MSGlobals::DefaultGold;

	//A calling, or the Commoner: the start of before, with the weapon chosen
	calling_t *pCalling = MSGlobals::FindCalling(CharData.Calling);
	if (pCalling && pCalling->Id == CALLING_COMMONER)
		pCalling = NULL;
	if (pCalling)
		Data.Gold = pCalling->Gold;

#ifndef VALVE_DLL
	MSCLGlobals::RemoveAllEntities();
#else
	RemoveAllItems(false, true);
#endif
	//Begin from nothing: a character made before this one, on the same connection, left its skills and
	//spells here, and they went into this one's save (a calling makes that likely, with its skills and spells)
	m_SpellList.clear();
	SetQuest(false, "BODY", ""); //and its body's look for the character screen (set when an armour is worn): a Commoner made after a calling was shown as a head alone
	SetNewCharSkills(pCalling);

	//The body's look kept in the save for the character screen (the quest data BODY) is written by the player's
	//script as the body is dressed (ext_setbodytype, setmodelbody), with the shapes of the gender the script has:
	//that of whoever was played last on this connection, so a woman made on it was a man on her card until she had
	//been played. The one being made is who the script is told of while it is dressed, beginning from a bare body.
	byte OldGender = m_Gender;
	int OldBody = pev->body;
	msstring OldGenderVar = GetFirstScriptVar("PLR_GENDER"), OldRace = m_Race;
	m_Gender = (CharData.Gender == GENDER_FEMALE) ? GENDER_FEMALE : GENDER_MALE;
	strncpy(m_Race, CharData.Race, sizeof(m_Race));
	m_Race[sizeof(m_Race) - 1] = 0;
	SetScriptVar("PLR_GENDER", m_Gender == GENDER_FEMALE ? "female" : "male");
	{
		static msstringlist BodyParams;
		BodyParams.clearitems();
		BodyParams.add("normal");
		BodyParams.add("remove");
		CallScriptEvent("ext_setbodytype", &BodyParams);
	} //playershared.cpp: the client counts a calling's life from the same lines

	if (pCalling)
		GiveCalling(*pCalling);

	//Give free items.  Wear any packs
	for (int i = 0; i < (pCalling ? 0 : MSGlobals::DefaultFreeItems.size()); i++) //a calling's gear is its own
	{
		CGenericItem *pStartingItem = NewGenericItem(MSGlobals::DefaultFreeItems[i]);
		if (!pStartingItem)
			continue;

		if (FBitSet(pStartingItem->MSProperties(), ITEM_WEARABLE))
		{
			//Wear packs
			//m_fClientInitiated = true;				//Dont send a client update
			if (!AddItem(pStartingItem, false, true) || !pStartingItem->WearItem())
				pStartingItem->SUB_Remove();
			//m_fClientInitiated = false;
		}
		else if (FBitSet(pStartingItem->MSProperties(), ITEM_SPELL))
		{
			LearnSpell(pStartingItem->ItemName, true);
			pStartingItem->SUB_Remove();
		}
		else
		{
			//Normal item
			if (!AddItem(pStartingItem, true, true))
				pStartingItem->SUB_Remove();
		}
	}

	//Put the chosen weapon in the player's right hand
	CGenericItem *pStartingItem = pCalling ? NULL : NewGenericItem(CharData.Weapon);

	if (!pStartingItem)
	{
		//No such item: the character starts without one
	}
	else if (FBitSet(pStartingItem->MSProperties(), ITEM_SPELL))
		//It's a spell
	{
		LearnSpell(pStartingItem->ItemName, false);
		pStartingItem->SUB_Remove();
	}
	else
	{
		if (!AddItem(pStartingItem, true, true))
			pStartingItem->SUB_Remove();
	}

	m_CharacterNum = CharData.iChar;
	m_CharacterState = CHARSTATE_LOADED;	 //Temporary, so the save will succeed
	m_Calling = pCalling ? pCalling->Id : msstring(CALLING_COMMONER); //SaveChar keeps it in the quest data
	MSChar_Interface::SaveChar(this, &Data); //Save the new character

	m_CharacterState = CHARSTATE_UNLOADED; //Created a new character... this one is no longer valid
	m_Calling = "";
	SetQuest(false, CALLING_QUEST, ""); //put there by SaveChar for this character alone
	SetQuest(false, "BODY", "");		//and its body's look; the player is again who it was
	m_Gender = OldGender;
	strncpy(m_Race, OldRace.c_str(), sizeof(m_Race));
	m_Race[sizeof(m_Race) - 1] = 0;
	SetScriptVar("PLR_GENDER", OldGenderVar.c_str());
	pev->body = OldBody;

	//Clean up
	RemoveAllItems(false, true);
	m_SpellList.clear(); //loading a character adds its spells to these

#ifdef VALVE_DLL
	//Update player's character list, so the new char is sent down to client
	if (!MSCentral::Enabled())
		PreLoadChars();
#endif
}
#endif

#ifndef MSSCRIPT // msscript: the central server's characters are not in TS
bool DeleteChar(CBasePlayer *pPlayer, int iCharacter)
{
	if (iCharacter < 0 || iCharacter >= MAX_CHARSLOTS)
		return false;
#ifdef VALVE_DLL
	if (MSCentral::Enabled())
	{
		MSCentral::RemoveChar(pPlayer->AuthID(), iCharacter);
		return true;
	}
#endif

	const char *pszCharFileName = GetSaveFileName(iCharacter, pPlayer);
	int ret = remove(pszCharFileName);	  //Delete savefile
	remove(BACKUP_NAME(pszCharFileName)); //Delete backup

	//Update player's char list
	if (iCharacter < (signed)pPlayer->m_CharInfo.size())
		pPlayer->m_CharInfo[iCharacter].Status = CDS_NOTFOUND;

	return (!ret) ? true : false;
}
#endif
void MSChar_Interface::AutoSave(CBasePlayer *pPlayer)
{
	if (gpGlobals->time > pPlayer->m_TimeNextSave)
	{
		SaveChar(pPlayer, NULL);
		pPlayer->m_TimeNextSave = gpGlobals->time + 3.0f;
	}
}

//
//  Read chunks from raw char data
//

static char cTemp[256];
void chardata_t::ReadMaps1(byte DataID, CPlayer_DataBuffer &m_File)
{
	startdbg;
	if (DataID == CHARDATA_MAPSVISITED1)
	{
		//Read Maps Visited
		//Must come DIRECTLY after reading the savedata_t Data
		dbg("Read Stats");
		int Maps = 0;
		m_File.ReadInt(Maps); //[INT]
		m_VisitedMaps.clear();
		for (int m = 0; m < Maps && !m_File.Eof(); m++) // msscript: here and below, no more than the file holds, whatever it says
		{
			m_File.ReadString(cTemp); //[STRING]
			m_VisitedMaps.add(cTemp);
		}
	}
	enddbg;
}
void chardata_t::ReadSkills1(byte DataID, CPlayer_DataBuffer &m_File)
{
	startdbg;
	if (DataID == CHARDATA_SKILLS1)
	{
		//Read skills
		CStat::InitStatList(m_Stats);
		byte Stats = 0;			//[CHUNK - STATS]
		m_File.ReadByte(Stats); //[BYTE]
		// A file written by a build with more skills, or more sub-skills, is read to the end of
		// the list all the same: what this build has no place for is read and dropped. Stopping
		// short left the rest of the list to be taken for the next chunks of the file.
		for (int i = 0; i < Stats; i++)
		{
			CStat *pStat = (i < (signed)m_Stats.size()) ? &m_Stats[i] : NULL;
			byte SubStats = 0;
			m_File.ReadByte(SubStats); //[BYTE]

			for (int r = 0; r < SubStats; r++)
			{
				short Value = 0;
				int Exp = 0;
				m_File.ReadShort(Value); //[SHORT]
				m_File.ReadInt(Exp);	 //[INT]
				if (!pStat || r >= (signed)pStat->m_SubStats.size())
					continue;

				pStat->m_SubStats[r].Value = Value;
				pStat->m_SubStats[r].Exp = Exp;
			}
			// Cloth was made out of Light (2026-10-10): Light gave the caster's things until then, and
			// casters trained it. A save from before has two sub-skills here: Cloth begins where Light is.
			if (i == SKILL_ARMORTRAINING && pStat && SubStats == ARMOR_CLOTH && (signed)pStat->m_SubStats.size() > ARMOR_CLOTH)
				pStat->m_SubStats[ARMOR_CLOTH] = pStat->m_SubStats[ARMOR_LIGHT];
		}

		// MiB JUL2010_02 - Hacky, but if we add more stats and we load a character that doesn't have said stat in the file
		//		we set it to the default new stat value (level 0 in Prof and Balance, 1 in Power)
		int StatsRemaining = m_Stats.size() - Stats;
		for (int i = 0; i < StatsRemaining; i++)
		{
			CStat &Stat = m_Stats[i + Stats];
			if (SkillIsClassic(i + Stats)) //the newer skills begin at nothing, as they do for a new character
				Stat.m_SubStats[Stat.m_SubStats.size() - 1].Value = 1;
		}
	}
	enddbg;
}
void chardata_t::ReadSpells1(byte DataID, CPlayer_DataBuffer &m_File)
{
	startdbg;
	if (DataID == CHARDATA_SPELLS1)
	{
		//Read Magic spells
		dbg("Read Magic spells");

		byte Spells = 0;
		m_File.ReadByte(Spells); //[BYTE]
		for (int s = 0; s < Spells; s++)
		{
			m_File.ReadString(cTemp); //[STRING]
			m_Spells.add(cTemp);
		}
	}
	enddbg;
}
void chardata_t::ReadItems1(byte DataID, CPlayer_DataBuffer &m_File)
{
	startdbg;
	if (DataID == CHARDATA_ITEMS1 || DataID == CHARDATA_ITEMS2)
	{
		//Read Items
		dbg("Read Items");

		byte GearItems = 0;
		m_File.ReadByte(GearItems); //[SHORT]
		for (int i = 0; i < GearItems && !m_File.Eof(); i++)
		{
			genericitem_full_t Item;
			if (!ReadItem1(DataID, m_File, Item)) //[X ITEMS]
				continue;

			m_Items.add(Item);
		}
	}
	enddbg;
}
void chardata_t::ReadStorageItems1(byte DataID, CPlayer_DataBuffer &m_File)
{
	startdbg;
	if (DataID == CHARDATA_STORAGE1)
	{
		//Read storage items
		dbg("Read Storage Items");

		short Storages = 0;
		m_File.ReadShort(Storages); //[SHORT]
		for (int i = 0; i < Storages && !m_File.Eof(); i++)
		{
			storage_t Storage;
			m_File.ReadString(Storage.Name); //[X STRINGS]

			short Items = 0;
			m_File.ReadShort(Items); //[X SHORTS]
			for (int i = 0; i < Items && !m_File.Eof(); i++)
			{
				genericitem_full_t Item;
				if (!ReadItem1(DataID, m_File, Item)) //[Y ITEMS]
					continue;

				Storage.Items.add(Item);
			}

			m_Storages.add(Storage);
		}
	}
	enddbg;
}
void chardata_t::ReadCompanions1(byte DataID, CPlayer_DataBuffer &m_File)
{
	startdbg;
	if (DataID == CHARDATA_COMPANIONS1)
	{
		//Read Companions
		dbg("Read Companions");

		short Companions = 0;
		m_File.ReadShort(Companions); //[SHORT]
		for (int c = 0; c < Companions && !m_File.Eof(); c++)
		{
			companion_t &Companion = m_Companions.add(companion_t());
			m_File.ReadString(cTemp); //[STRING]
			Companion.ScriptName = cTemp;
			Companion.Active = false;

			//Read the saved variables
			short Vars = 0;
			m_File.ReadShort(Vars); //[SHORT]
			for (int var = 0; var < Vars && !m_File.Eof(); var++)
			{
				m_File.ReadString(cTemp); //[STRING]
				Companion.SaveVarName.add(cTemp);
				m_File.ReadString(cTemp); //[STRING]
				Companion.SaveVarValue.add(cTemp);
			}
		}
	}
	enddbg;
}
void chardata_t::ReadHelpTips1(byte DataID, CPlayer_DataBuffer &m_File)
{
	startdbg;
	if (DataID == CHARDATA_HELPTIPS1)
	{
		//Read Help tips
		short HelpTips = 0;
		m_File.ReadShort(HelpTips); //[SHORT]
		m_ViewedHelpTips.clear();
		for (int t = 0; t < HelpTips && !m_File.Eof(); t++)
		{
			m_File.ReadString(cTemp); //[STRING]
			m_ViewedHelpTips.add(cTemp);
		}
	}
	enddbg;
}
void chardata_t::ReadQuests1(byte DataID, CPlayer_DataBuffer &m_File)
{
	startdbg;
	if (DataID == CHARDATA_QUESTS1)
	{
		//Read Quests
		int Quests = 0;
		m_File.ReadInt(Quests); //[INT]
		m_Quests.clear();
		for (int q = 0; q < Quests && !m_File.Eof(); q++)
		{
			quest_t Quest;
			m_File.ReadString(cTemp); //[STRING]
			Quest.Name = cTemp;
			m_File.ReadString(cTemp); //[STRING]
			Quest.Data = cTemp;
			m_Quests.add(Quest);
		}
	}
	enddbg;
}
void chardata_t::ReadQuickSlots1(byte DataID, CPlayer_DataBuffer &m_File)
{
	startdbg;
	if (DataID == CHARDATA_QUICKSLOTS1)
	{
		//Read Quickslots
		byte QuickSlots = 0;
		m_File.ReadByte(QuickSlots); //[BYTE]
		m_QuickSlots.clear();
		for (int q = 0; q < QuickSlots; q++)
		{
			quickslot_t QuickSlot;
			byte Type = 0;
			m_File.ReadByte(Type); //[BYTE]

			if (Type) //Something in this slot
			{
				int OldID = -1;
				m_File.ReadInt(OldID); //[INT]

				QuickSlot.Active = true;
				QuickSlot.Type = (quickslottype_e)(Type - 1); //Slot type is offset by 1
				QuickSlot.ID = OldID;
			}
			else //Nothing in this slot
			{
				QuickSlot.Active = false;
			}

			m_QuickSlots.add(QuickSlot);
		}
	}
	enddbg;
}

bool chardata_t::ReadItem1(byte DataID, CPlayer_DataBuffer &Data, genericitem_full_t &outItem)
{
	clrmem(outItem);

	char cTemp[128];
	Data.ReadString(cTemp, sizeof(cTemp)); //[STRING]
	if (!strlen(cTemp))
		return false;
	outItem.Name = cTemp;

	//It is now possible to read an item from file correctly, but not be able to spawn that item.
	//Be sure that, even if the item can't be created, all of the item's data is read from file properly

	short Properties = 0;
	Data.ReadShort(Properties); //[SHORT]

	outItem.Properties = Properties;

	short Location = 0;
	Data.ReadShort(Location); //[SHORT]
	outItem.Location = Location;

	byte Hand = 0;
	Data.ReadByte(Hand); //[BYTE]
	outItem.Hand = Hand;

	if (DataID == CHARDATA_ITEMS2)
	{
		int LastID = 0;
		Data.ReadInt(LastID); //[INT]
		outItem.ID = LastID;
	}

	if (FBitSet(Properties, ITEM_PERISHABLE) ||
		FBitSet(Properties, ITEM_DRINKABLE))
	{
		short Quality = 0, MaxQuality = 0;
		Data.ReadShort(Quality);	//[SHORT]
		Data.ReadShort(MaxQuality); //[SHORT]

		outItem.Quality = Quality;
		outItem.MaxQuality = MaxQuality;
	}

	if (FBitSet(Properties, ITEM_GROUPABLE))
	{
		short GroupAmt = 0;
		Data.ReadShort(GroupAmt); //[SHORT]

		outItem.Quantity = GroupAmt;
	}

	if (FBitSet(Properties, ITEM_CONTAINER))
	{
		short iItemCount = 0;
		Data.ReadShort(iItemCount); //[SHORT]

		genericitem_full_t PackItem;
		static int s_Depth; // msscript: packs in packs, no deeper than any real one
		struct depth_t
		{
			depth_t() { s_Depth++; }
			~depth_t() { s_Depth--; }
		} Depth;
		for (int i = 0; i < iItemCount && s_Depth <= 8 && !Data.Eof(); i++)
		{
			bool Success = ReadItem1(DataID, Data, PackItem);
			if (!Success)
			{
				MSErrorConsoleText("ReadItem()", "Bad item in container, skipping...");
				continue;
			}
			outItem.ContainerItems.add(PackItem);

			/*if( pItem )
				pPackItem->PutInPack( pItem );
				else
				//If I couldn't spawn this pack, drop the item that's supposed to be inside it
				pPackItem->Drop( 3, (Vector &)g_vecZero, (Vector &)g_vecZero, (Vector &)g_vecZero );*/
		}
	}

	return true;
}

//
// Save Character
// ==============

void WriteItem(CPlayer_DataBuffer &gFile, genericitem_full_t &Item);

//If pData != NULL, then this is a new char
void MSChar_Interface::SaveChar(CBasePlayer *pPlayer, savedata_t *pData)
{
	startdbg;
	dbg("Begin");

	//#ifndef VALVE_DLL
	//	if( MSGlobals::ServerSideChar )
	//		return;
	//#endif

	//Can I save right now?
	if (pPlayer->m_CharacterState == CHARSTATE_UNLOADED /*||	//Can't save if no character is created
		MSGlobals::GameType != GAMETYPE_ADVENTURE*/
		)												//If the gametype isn't adventure, we can't save no matter what.
	{
		return;
	}

	//MiB JUL2010_13 - Don't save in dev mode
	if (MSGlobals::DevModeEnabled)
		return;

	//FEB2015_25 Thothie - don't save if <15 hp (char delete bug workaround)
	if (pPlayer->MaxHP() < 15)
		return;

	//Add this map to the list of maps visited
	if (!HasVisited(MSGlobals::MapName, pPlayer->m_Maps))
		pPlayer->m_Maps.add(MSGlobals::MapName);

	const char *pszFileName;
	//#ifdef VALVE_DLL
	pszFileName = GetSaveFileName(pPlayer->m_CharacterNum, pPlayer);
	//#else
	//	pszFileName = GetSaveFileName( pPlayer->m_CharacterNum );
	//#endif

	//if( fVerbose ) Print( "Saving to file: %s\n", pszFileName );

	CPlayer_DataBuffer gFile(1 << 16);

	//Initialize
	savedata_t Data;
	memset(&Data, 0, sizeof(savedata_t));
	if (pData)
		memcpy(&Data, pData, sizeof(savedata_t));

	//Copy the data
	Data.Version = SAVECHAR_VERSION;
	//strcpy( Data.MapName, (pPlayer->iHP > 0) ? g_MapName : "" );

	if (!pData)
	{
		strncpy(Data.Name, pPlayer->m_DisplayName, sizeof(Data.Name)); // Store actual character name (DisplayName() is servername, and will have a (#) at the end if there are duplicates on the server)
		strncpy(Data.Race, pPlayer->m_Race, sizeof(Data.Race));
#ifndef MSSCRIPT // msscript: no parties in TS (its own teams)
		strncpy(Data.Party, pPlayer->GetPartyName(), sizeof(Data.Party));
		Data.PartyID = pPlayer->GetPartyID();
#endif

		strncpy(Data.MapName, MSGlobals::MapName, sizeof(Data.MapName));

		strncpy(Data.OldTrans, pPlayer->m_OldTransition, 32);
		strncpy(Data.NextMap, pPlayer->m_NextMap, 32);
		strncpy(Data.NewTrans, pPlayer->m_NextTransition, 32);

		Data.IsElite = pPlayer->m_fIsElite;
		Data.Gold = (int)pPlayer->m_Gold - pPlayer->m_GoldShared; // its own: the wallet is Apollo RP's to keep
		Data.MaxHP = pPlayer->m_MaxHP;
		Data.MaxMP = pPlayer->m_MaxMP;
		if (pPlayer->pev->deadflag == DEAD_NO)
		{
			Data.HP = pPlayer->m_HP;
			Data.MP = pPlayer->m_MP;
		}
		else
		{
			//Tried to save while dead.
			//Set Health/Mana to 0 to indicate this
			Data.HP = Data.MP = 0.0;
			//fDead = true;
			//pPlayer->iHP = 1.0;
		}

		//Data.Origin = LastGoodPos;
		//Data.Angles = LastGoodAng;
		//Print( "Save: Data.Origin: %f %f %f\n", Data.Origin.x, Data.Origin.y, Data.Origin.z );
		//Data.SayType = pPlayer->m_SayType;
		Data.Gender = pPlayer->m_Gender;
		Data.PlayerKills = pPlayer->m_PlayersKilled;
		Data.TimeWaitedToForgetKill = pPlayer->m_TimeWaitedToForgetKill;
		//#ifdef VALVE_DLL
		strncpy(Data.SteamID, GETPLAYERAUTHID(pPlayer->edict()), 32);
		//#else
		//	strncpy( Data.SteamID, MSCLGlobals::AuthID, 32 );
		//#endif
	}

	gFile.WriteByte(CHARDATA_HEADER1);
	gFile.Write(&Data, sizeof(savedata_t)); //[VAR] Player Info

	//Save Maps Visited
	//Must come just after writing savedata_t Data
	gFile.WriteByte(CHARDATA_MAPSVISITED1); //[BYTE - CHUNK - MAPS VISITED]
	gFile.WriteInt(pPlayer->m_Maps.size()); //[INT]
	for (int m = 0; m < pPlayer->m_Maps.size(); m++)
		gFile.WriteString(pPlayer->m_Maps[m]); //[STRING]

	//Save skills
	gFile.WriteByte(CHARDATA_SKILLS1); //[BYTE - CHUNK - STATS]
	statlist &StatList = pPlayer->m_Stats;
	gFile.WriteByte(StatList.size()); //[BYTE]
	for (int i = 0; i < StatList.size(); i++)
	{
		CStat &Stat = StatList[i];
		gFile.WriteByte(Stat.m_SubStats.size()); //[BYTE]
		for (int r = 0; r < Stat.m_SubStats.size(); r++)
		{
			CSubStat &SubStat = Stat.m_SubStats[r];
			gFile.WriteShort(SubStat.Value); //[SHORT]
			gFile.WriteInt(SubStat.Exp);	 //[INT]
		}
	}

	//Save magic spells
	dbg("Write spells");

	spellgroup_v &SpellList = pPlayer->m_SpellList;
	gFile.WriteByte(CHARDATA_SPELLS1); //[BYTE - CHUNK - SPELLS]
	gFile.WriteByte(SpellList.size()); //[BYTE]

	for (int s = 0; s < SpellList.size(); s++)
		gFile.WriteString(SpellList[s]); //[X STRINGS]

	//Save Items
	dbg("Write Items");
	gFile.WriteByte(CHARDATA_ITEMS2); //[BYTE - CHUNK - ITEMS]

#ifndef MSSCRIPT // msscript: no items or storage in TS: both are written empty, as for a character with none
	static mslist<CGenericItem *> WriteList;
	WriteList.clearitems();

	for (int i = 0; i < pPlayer->Gear.size(); i++)
		if (pPlayer->Gear[i] != pPlayer->PlayerHands) //Skip player hands
			WriteList.add(pPlayer->Gear[i]);

	gFile.WriteByte(WriteList.size()); //[BYTE]

	for (int i = 0; i < WriteList.size(); i++)
	{
		genericitem_full_t charItem = genericitem_full_t(WriteList[i]);
		WriteItem(gFile, charItem); //[X ITEMS]
	}

	//Save storage items
	gFile.WriteByte(CHARDATA_STORAGE1);			  //[BYTE - CHUNK - STORAGE ITEMS]
	gFile.WriteShort(pPlayer->m_Storages.size()); //[SHORT]

	for (int s = 0; s < pPlayer->m_Storages.size(); s++)
	{
		storage_t &Storage = pPlayer->m_Storages[s];

		gFile.WriteString(Storage.Name);		//[STRING]
		gFile.WriteShort(Storage.Items.size()); //[SHORT]
		for (int i = 0; i < Storage.Items.size(); i++)
			WriteItem(gFile, Storage.Items[i]); //[X ITEMS]
	}
#else
	MSInv_WriteSave(gFile, pPlayer);	//[BYTE] [X ITEMS]: the cells of H9's inventory window, as Classic's items (inventory.cpp)
	gFile.WriteByte(CHARDATA_STORAGE1); //[BYTE - CHUNK - STORAGE ITEMS]
	gFile.WriteShort(0);				//[SHORT] no storage
#endif

	//Save Companions
	gFile.WriteByte(CHARDATA_COMPANIONS1);			//[BYTE - CHUNK - COMPANIONS]
	gFile.WriteShort(pPlayer->m_Companions.size()); //[SHORT]
	static msstringlist SaveVarName, SaveVarValue;
	SaveVarName.clearitems();
	SaveVarValue.clearitems();

	for (int c = 0; c < pPlayer->m_Companions.size(); c++)
	{
		companion_t &Companion = pPlayer->m_Companions[c];
		gFile.WriteString(Companion.ScriptName); //[STRING]

		//Save any variables that start with "companion.save."
		CBaseEntity *pEntity = Companion.Entity.Entity();
		if (!pEntity)
			continue;
		IScripted *pScripted = pEntity->GetScripted();
		if (!pScripted || !pScripted->m_Scripts.size())
			continue;

		pScripted->CallScriptEvent("game_companion_save");

		CScript *Script = pScripted->m_Scripts[0];
		for (int v = 0; v < Script->m_Variables.size(); v++)
			if (Script->m_Variables[v].Name.starts_with("companion.save."))
			{
				SaveVarName.add(Script->m_Variables[v].Name);
				SaveVarValue.add(Script->m_Variables[v].Value);
			}

		gFile.WriteShort(SaveVarName.size()); //[SHORT]
		for (int var = 0; var < SaveVarName.size(); var++)
		{
			gFile.WriteString(SaveVarName[var]);  //[STRING]
			gFile.WriteString(SaveVarValue[var]); //[STRING]
		}
		SaveVarName.clearitems(); //Reset these for the next companion
		SaveVarValue.clearitems();
	}

	//Save Help tips
	gFile.WriteByte(CHARDATA_HELPTIPS1);				//[BYTE - CHUNK - HELPTIPS]
	gFile.WriteShort(pPlayer->m_ViewedHelpTips.size()); //[SHORT]
	for (int t = 0; t < pPlayer->m_ViewedHelpTips.size(); t++)
		gFile.WriteString(pPlayer->m_ViewedHelpTips[t]); //[STRING]

	//The calling goes with the quests, put back each save so that a script clearing the quests cannot lose it
#ifndef MSSCRIPT // msscript: no callings in TS (a TS player is a Commoner)
	if (pPlayer->m_Calling.len() && pPlayer->m_Calling != CALLING_COMMONER)
		pPlayer->SetQuest(true, CALLING_QUEST, pPlayer->m_Calling);
	else if (pPlayer->m_Calling == CALLING_COMMONER)
		pPlayer->SetQuest(false, CALLING_QUEST, ""); //nor can a script give a Commoner one: a calling is what the character was made as
#else
	MSChar_KeepHand(pPlayer);
#endif

	//Save Quests
	gFile.WriteByte(CHARDATA_QUESTS1);		  //[BYTE - CHUNK - QUESTS]
	gFile.WriteInt(pPlayer->m_Quests.size()); //[INT]
	for (int q = 0; q < pPlayer->m_Quests.size(); q++)
	{
		gFile.WriteString(pPlayer->m_Quests[q].Name); //[STRING]
		gFile.WriteString(pPlayer->m_Quests[q].Data); //[STRING]
	}

	//Save Quickslots
	gFile.WriteByte(CHARDATA_QUICKSLOTS1); //[BYTE - CHUNK - QUICKSLOTS]
	gFile.WriteByte(MAX_QUICKSLOTS);	   //[INT]
	for (int q = 0; q < MAX_QUICKSLOTS; q++)
	{
#ifndef MSSCRIPT // msscript: no quick slots in TS: all written empty
		quickslot_t &QuickSlot = pPlayer->m_QuickSlots[q];
		if (QuickSlot.Active)
		{
			gFile.WriteByte(((byte)QuickSlot.Type) + 1); //[BYTE]
			gFile.WriteInt(QuickSlot.ID);				 //[INT]
		}
		else
#endif
			gFile.WriteByte(0); //[BYTE]
	}
	//-------------

	dbg("Encrypt");
	gFile.m_BufferSize = gFile.GetWritePtr();
	gFile.Encrypt(ENCRYPTION_TYPE);

	//#ifdef VALVE_DLL
#ifndef MSSCRIPT // msscript: a TS server keeps its characters as its own files (no central server, no client copies)
	if (MSCentral::Enabled())
	{
		//If Central Server is enabled, save to the Central Server instead of locally
		MSCentral::SaveChar(GETPLAYERAUTHID(pPlayer->edict()), pPlayer->m_CharacterNum, (const char *)gFile.m_Buffer, gFile.GetFileSize(), pData != NULL);
		gFile.Close();
		return;
	}
	else if (!MSGlobals::ServerSideChar)
	{
		charinfo_t &CharInfo = pPlayer->m_CharInfo[pPlayer->m_CharacterNum];
		CharInfo.AssignChar(pPlayer->m_CharacterNum, LOC_CLIENT, (char *)gFile.m_Buffer, gFile.GetFileSize(), pPlayer);
		gFile.Close();
		return;
	}
#endif
	//#endif
	dbg("Write to File");
	gFile.WriteToFile(pszFileName, "wb", true);

	gFile.Close();

	enddbg;
}