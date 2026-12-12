// msscript: a TS player's Classic character, kept on the server. Ours, around Classic's own reader and writer
// (mscharacter.cpp, sv_character.cpp): a player has MSCHAR_SLOTS characters, in <game>/msscript/save/<id>_<n>.char as
// Classic numbers its slots (the first, _1, is where every character was kept before there were slots), each loaded
// when chosen, saved when the player leaves, when the map ends, every few minutes and before another is chosen. What is
// taken from a file is what TS has a place for: the stats and skills, the maps visited, the quests (the class and look
// among them: classes.cpp) and the help tips seen.
//
// On an adventure map a player joins with no character (CHARSTATE_UNLOADED: a blank one the scripts can read, never
// saved) until one is chosen in the character window (src/plugin/charwindow.cpp); the slot chosen is remembered for the
// server's life, so the next map loads it straight away. Without the window (the harness, MSChar_SlotsOn false) the
// first slot is loaded or made at once, as before slots. Bots are never saved.
#include "inc_weapondefs.h"
#include "Stats/Stats.h"
#include "Stats/statdefs.h"
#include "Global.h"
#include "logfile.h"
#include "MSCharacter.h"
#include "Script.h"
#include "inventory.h"
#include "character.h"
#include "classes.h"
#include <direct.h>
#include <stdio.h>

#define MSHOST_AUTOSAVE_SECONDS 120.0f

bool g_MSCharSlotsOn = false; // the plugin's character window chooses (set as it attaches)
bool g_MSCharCentral = false; // msscript_central (src/plugin/central.cpp)
static mscharcentral_t s_Central[MAXPLAYERS + 1];
mscharcentral_t *MSChar_Central(CBasePlayer *pPlayer)
{
	int idx = pPlayer ? pPlayer->entindex() : 0;
	return idx >= 1 && idx <= MAXPLAYERS && s_Central[idx].On ? &s_Central[idx] : NULL;
}
int MSChar_Slots(CBasePlayer *pPlayer)
{
	mscharcentral_t *pCentral = MSChar_Central(pPlayer);
	return pCentral ? max(1, min(pCentral->Count, MSCHAR_SLOTS_MAX)) : MSCHAR_SLOTS;
}

// The id: H9's client id when the player's game sends one (h9_clientid: MD5 of the install's own id and this
// server's address, docs/CUSTOM_XASH_USERID.txt in HAVOC 9), else the engine's auth id, else, where the engine
// has no real one (a LAN or listen server), Classic's LAN_<name>. Bots are never saved: "".
static msstring FileSafe(const char *psz)
{
	msstring Out;
	for (; psz && *psz; psz++)
		if (isalnum((unsigned char)*psz) || *psz == '_' || *psz == '-')
		{
			char c[2] = {*psz, 0};
			Out += c;
		}
	return Out;
}
msstring MSHost_CharacterID(CBasePlayer *pPlayer)
{
	edict_t *pEdict = pPlayer->edict();
	if (FBitSet(pEdict->v.flags, FL_FAKECLIENT))
		return CVAR_GET_FLOAT("msscript_probe_bots") >= 2 ? msstring("BOT_") + FileSafe(STRING(pEdict->v.netname)) : msstring(""); // a test's bots have characters
	// A listen server: H9's id is of the server's address too, which a game hosting its own map does not keep from one
	// session to the next (a new character each time); Classic's LAN_<name> there
	if (g_engfuncs.pfnIsDedicatedServer && !g_engfuncs.pfnIsDedicatedServer())
		return msstring("LAN_") + FileSafe(STRING(pEdict->v.netname));
	char *pInfo = g_engfuncs.pfnGetInfoKeyBuffer(pEdict);
	msstring ClientID = FileSafe(pInfo ? g_engfuncs.pfnInfoKeyValue(pInfo, "h9_clientid") : "");
	if (ClientID.len() >= 16)
		return msstring("h9_") + ClientID;
	const char *pszAuth = GETPLAYERAUTHID(pEdict);
	msstring Auth = pszAuth ? pszAuth : "";
	if (Auth == "BOT")
		return "";
	if (!Auth.len() || Auth.starts_with("ID_") || Auth.contains("_LAN") || Auth.contains("PENDING") || Auth == "UNKNOWN" || Auth == "HLTV")
		return msstring("LAN_") + FileSafe(STRING(pEdict->v.netname));
	return FileSafe(Auth);
}

// The slot each id last played, for the server's life: a map change loads it again without asking
struct lastslot_t
{
	msstring ID;
	int Slot;
};
static mslist<lastslot_t> s_LastSlot;
static int LastSlot(msstring ID)
{
	for (int i = 0; i < s_LastSlot.size(); i++)
		if (s_LastSlot[i].ID == ID.c_str())
			return s_LastSlot[i].Slot;
	return -1;
}
static void RememberSlot(msstring ID, int Slot)
{
	for (int i = 0; i < s_LastSlot.size(); i++)
		if (s_LastSlot[i].ID == ID.c_str())
		{
			s_LastSlot[i].Slot = Slot;
			return;
		}
	lastslot_t Last;
	Last.ID = ID;
	Last.Slot = Slot;
	s_LastSlot.add(Last);
}

// A slot's file read whole; false when there is none or it cannot be read (Exists then says which)
static bool ReadSlot(CBasePlayer *pPlayer, int Slot, chardata_t &Data, bool &Exists)
{
	Exists = false;
	FILE *f = fopen(GetSaveFileName(Slot, pPlayer), "rb");
	if (!f)
		return false;
	Exists = true;
	fseek(f, 0, SEEK_END);
	long Size = ftell(f);
	fseek(f, 0, SEEK_SET);
	byte *pData = new byte[Size > 0 ? Size : 1];
	bool Read = Size > 0 && fread(pData, 1, Size, f) == (size_t)Size;
	fclose(f);
	Read = Read && MSChar_Interface::ReadCharData(pData, Size, &Data);
	delete[] pData;
	return Read;
}

// A blank character: a new one's skills (a Commoner, as Classic's new character), its gold, nothing carried, no quests
static void Blank(CBasePlayer *pPlayer)
{
	pPlayer->SetNewCharSkills(NULL);
	pPlayer->m_GearLinked = pPlayer->m_GearFresh = false; // another character: joined to Apollo RP's items anew (plugin/gearshare.cpp)
	pPlayer->m_GoldShared = 0;
	pPlayer->m_Gold = g_MSGearOn ? 0 : max(MSGlobals::DefaultGold, 0); // its starting gold (global.script's reg.newchar.gold)
	pPlayer->m_Maps.clearitems();
	pPlayer->m_Quests.clearitems();
	pPlayer->m_ViewedHelpTips.clearitems();
	pPlayer->m_fIsElite = false;
	pPlayer->m_PlayersKilled = 0;
	pPlayer->m_Gender = GENDER_MALE;
	MSInv_New(pPlayer); // carrying nothing
}

bool MSChar_SlotsOn() { return g_MSCharSlotsOn; }

static const char *Id(mslist<quest_t> &Quests)
{
	for (int i = 0; i < Quests.size(); i++)
		if (Quests[i].Name == QUEST_ID)
			return Quests[i].Data.c_str();
	return "";
}
const char *MSChar_Id(CBasePlayer *pPlayer) { return pPlayer->m_CharacterState == CHARSTATE_LOADED ? Id(pPlayer->m_Quests) : ""; }
// A new character, or one saved before ids
static void NewId(CBasePlayer *pPlayer)
{
	static unsigned s_Last;
	unsigned v = ((unsigned)RANDOM_LONG(0, 0xFFFF) << 16 | (unsigned)RANDOM_LONG(0, 0xFFFF)) ^ (unsigned)time(NULL) * 2654435761u ^ ++s_Last;
	char sz[12];
	_snprintf(sz, sizeof(sz), "%08x", v);
	quest_t Quest;
	Quest.Name = QUEST_ID;
	Quest.Data = sz;
	pPlayer->m_Quests.add(Quest);
}

static const char *Hand(mslist<quest_t> &Quests)
{
	for (int i = 0; i < Quests.size(); i++)
		if (Quests[i].Name == QUEST_HAND)
			return Quests[i].Data.c_str();
	return "";
}

void MSChar_KeepHand(CBasePlayer *pPlayer)
{
	if (pPlayer->pev->deadflag != DEAD_NO || pPlayer->pev->health <= 0)
		return;
	const char *pszModel = STRING(pPlayer->pev->weaponmodel);
	if (!pszModel || strnicmp(pszModel, "models/", 7) || strlen(pszModel) > 40 || strpbrk(pszModel, ",\";@ "))
		pszModel = "-";
	for (int i = 0; i < pPlayer->m_Quests.size(); i++)
		if (pPlayer->m_Quests[i].Name == QUEST_HAND)
		{
			pPlayer->m_Quests[i].Data = pszModel;
			return;
		}
	quest_t Quest;
	Quest.Name = QUEST_HAND;
	Quest.Data = pszModel;
	pPlayer->m_Quests.add(Quest);
}

// The player model the character wore in the world (the character screen's figure), as plugin/charwindow.cpp took it
static const char *Look(mslist<quest_t> &Quests)
{
	for (int i = 0; i < Quests.size(); i++)
		if (Quests[i].Name == QUEST_LOOK)
			return Quests[i].Data.c_str();
	return "";
}
const char *MSChar_Look(CBasePlayer *pPlayer) { return pPlayer->m_CharacterState == CHARSTATE_LOADED ? Look(pPlayer->m_Quests) : ""; }

void MSChar_SetLook(CBasePlayer *pPlayer, const char *pszModel)
{
	if (pPlayer->m_CharacterState != CHARSTATE_LOADED || !pszModel)
		return;
	for (int i = 0; i < pPlayer->m_Quests.size(); i++)
		if (pPlayer->m_Quests[i].Name == QUEST_LOOK)
		{
			pPlayer->m_Quests[i].Data = pszModel;
			return;
		}
	quest_t Quest;
	Quest.Name = QUEST_LOOK;
	Quest.Data = pszModel;
	pPlayer->m_Quests.add(Quest);
}

bool MSChar_SlotInfo(CBasePlayer *pPlayer, int Slot, mscharslot_t &Info)
{
	Info.Exists = Info.Readable = false;
	Info.Level = 0;
	Info.Class = MSCLASS_NONE;
	Info.Gender = GENDER_MALE;
	Info.Base = 0;
	Info.Title = "";
	Info.Name = Info.Map = Info.Worn = Info.Hand = Info.Id = Info.Look = "";
	Info.Wielded.clearitems();
	if (mscharcentral_t *pCentral = MSChar_Central(pPlayer)) // as the plugin said: the part itself comes only with the one claimed
	{
		if (Slot < 0 || Slot >= MSCHAR_SLOTS_MAX)
			return false;
		Info = pCentral->Slot[Slot];
		return Info.Exists;
	}
	if (Slot < 0 || Slot >= MSCHAR_SLOTS || !MSHost_CharacterID(pPlayer).len())
		return false;
	chardata_t Data;
	Info.Readable = ReadSlot(pPlayer, Slot, Data, Info.Exists);
	if (!Info.Readable)
		return Info.Exists;
	Info.Class = MSClass_FromQuests(Data.m_Quests);
	Info.Gender = Data.Gender == GENDER_FEMALE ? GENDER_FEMALE : GENDER_MALE;
	Info.Base = MSClass_BaseFromQuests(Data.m_Quests);
	Info.Name = Data.Name[0] ? msstring(Data.Name) : msstring("");
	Info.Map = Data.MapName[0] ? msstring(Data.MapName) : msstring("");
	for (int i = 0; i < Data.m_Items.size(); i++) // the armour worn, the weapons held (inventory.cpp's MSInv_WriteSave)
	{
		genericitem_full_t &Item = Data.m_Items[i];
		if (FBitSet(Item.Location, MSINV_SAVED_WORN) && !Info.Worn.len())
			Info.Worn = Item.Name.c_str();
		if (FBitSet(Item.Location, MSINV_SAVED_WIELDED))
			Info.Wielded.add(msstring(Item.Name.c_str()));
	}
	Info.Hand = Hand(Data.m_Quests);
	Info.Id = Id(Data.m_Quests);
	Info.Look = Look(Data.m_Quests);
	// The level and title as the sheet works them out, from the file's skills for a moment in the player's place
	if (Data.m_Stats.size() == pPlayer->m_Stats.size())
	{
		statlist Keep = pPlayer->m_Stats;
		pPlayer->m_Stats = Data.m_Stats;
		Info.Level = pPlayer->SkillAvg();
		Info.Title = pPlayer->GetTitle();
		pPlayer->m_Stats = Keep;
	}
	return true;
}

// A character file into the player: what TS has a place for, as Classic's RestoreAllServer takes it
static void FromData(CBasePlayer *pPlayer, chardata_t &Data, int Slot, const char *pszFile)
{
	Blank(pPlayer);
	if (Data.m_Stats.size() == pPlayer->m_Stats.size())
		pPlayer->m_Stats = Data.m_Stats;
	else
		ALERT(at_console, "msscript: %s's skills are of another game's version (%d, not %d): begun anew\n", pszFile, Data.m_Stats.size(), pPlayer->m_Stats.size());
	pPlayer->m_Maps = Data.m_VisitedMaps;
	pPlayer->m_Quests = Data.m_Quests;
	pPlayer->m_Gender = Data.Gender == GENDER_FEMALE ? GENDER_FEMALE : GENDER_MALE;
	pPlayer->m_ViewedHelpTips = Data.m_ViewedHelpTips;
	pPlayer->m_Gold = max(Data.Gold, 0); // characters saved before new ones were given their gold kept -1
	pPlayer->m_fIsElite = Data.IsElite ? true : false;
	pPlayer->m_PlayersKilled = Data.PlayerKills;
	if (Data.Name[0]) // the character's own name (a character saved before names keeps the player's)
		pPlayer->m_DisplayName = msstring(Data.Name);
	MSInv_FromSave(pPlayer, Data.m_Items); // the cells of H9's inventory window (inventory.cpp)
	MSSkills_Migrate(pPlayer);			   // old skills into the new ones, once (stats.cpp)
	pPlayer->m_CharacterNum = Slot;
	pPlayer->m_CharacterState = CHARSTATE_LOADED;
	pPlayer->m_TimeNextSave = gpGlobals->time + MSHOST_AUTOSAVE_SECONDS;
}

// A slot's character into the player. False when the slot is empty or cannot be read (the player's character is then as it was)
bool MSChar_LoadSlot(CBasePlayer *pPlayer, int Slot)
{
	msstring ID = MSHost_CharacterID(pPlayer);
	if (!ID.len() || Slot < 0 || Slot >= MSCHAR_SLOTS || MSChar_Central(pPlayer))
		return false;
	chardata_t Data;
	bool Exists;
	msstring File = GetSaveFileName(Slot, pPlayer);
	const char *pszFile = File.c_str();
	if (!ReadSlot(pPlayer, Slot, Data, Exists))
	{
		if (Exists)
			ALERT(at_console, "msscript: %s could not be read\n", pszFile);
		return false;
	}
	FromData(pPlayer, Data, Slot, pszFile);
	RememberSlot(ID, Slot);
	if (!*MSChar_Id(pPlayer))
	{
		NewId(pPlayer);
		MSHost_CharacterSave(pPlayer); // at once: what is kept under the id elsewhere must be found again
	}
	ALERT(at_console, "msscript: %s's character loaded (%s, %s)\n", STRING(pPlayer->pev->netname), pPlayer->GetTitle(), pszFile);
	return true;
}

// A new character in a slot, saved at once (the caller gives it its class first when it has one: MSClass_Set, then
// MSHost_CharacterSave again)
void MSChar_NewInSlot(CBasePlayer *pPlayer, int Slot, const char *pszName, int Gender, int Base)
{
	Blank(pPlayer);
	pPlayer->m_Gender = Gender == GENDER_FEMALE ? GENDER_FEMALE : GENDER_MALE;
	if (Base == 1)
		MSClass_SetBase(pPlayer, Base); // the first look keeps no quest, as a character made before the choice
	pPlayer->m_DisplayName = (pszName && pszName[0]) ? pszName : STRING(pPlayer->pev->netname); // the save's Name, as Classic's
	pPlayer->m_CharacterNum = max(0, min(Slot, MSCHAR_SLOTS - 1));
	pPlayer->m_CharacterState = CHARSTATE_LOADED;
	NewId(pPlayer);
	msstring ID = MSHost_CharacterID(pPlayer);
	if (ID.len())
	{
		RememberSlot(ID, pPlayer->m_CharacterNum);
		MSHost_CharacterSave(pPlayer);
	}
}

// A slot's character deleted, as Classic's DeleteChar (sv_character.cpp): its file and its backup removed. Never the
// character loaded now (it would be written again at its next save); the slot is forgotten as the one played last
bool MSChar_DeleteSlot(CBasePlayer *pPlayer, int Slot)
{
	msstring ID = MSHost_CharacterID(pPlayer);
	if (!ID.len() || Slot < 0 || Slot >= MSCHAR_SLOTS || MSChar_Central(pPlayer))
		return false;
	if (pPlayer->m_CharacterState == CHARSTATE_LOADED && pPlayer->m_CharacterNum == Slot)
		return false;
	msstring File = GetSaveFileName(Slot, pPlayer);
	bool Removed = remove(File.c_str()) == 0;
	remove((File + ".backup").c_str()); // msfileio.h's BACKUP_NAME
	if (LastSlot(ID) == Slot)
		RememberSlot(ID, -1);
	ALERT(at_console, "msscript: %s deleted the character in slot %d (%s)\n", STRING(pPlayer->pev->netname), Slot + 1, Removed ? File.c_str() : "no file");
	return Removed;
}

//
// Central characters (character.h)
//
static void CentralPath(char *pszOut, int Size, int idx, const char *pszEnd)
{
	_snprintf(pszOut, Size, "%s/msscript/central/p%d.%s", EngineFunc::GetGameDir(), idx, pszEnd);
	pszOut[Size - 1] = 0;
}
// GetSaveFileName's: where SaveChar writes a central character, for CentralSave to read
bool MSChar_CentralFile(CBasePlayer *pPlayer, char *pszOut, int Size)
{
	if (!MSChar_Central(pPlayer))
		return false;
	CentralPath(pszOut, Size, pPlayer->entindex(), "char");
	return true;
}
static void CentralForget(int idx)
{
	mscharcentral_t &Central = s_Central[idx];
	Central.On = Central.Keep = false;
	Central.Count = 0;
	Central.Token[0] = Central.Account[0] = 0;
	for (int s = 0; s < MSCHAR_SLOTS_MAX; s++)
	{
		Central.Where[s][0] = 0;
		Central.Slot[s] = mscharslot_t();
		Central.Slot[s].Exists = Central.Slot[s].Readable = false;
	}
}
static const char s_Base64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

// A whole file; NULL when there is none, it is empty, or longer than Max. The caller deletes it
static byte *ReadWhole(const char *pszFile, int Max, int &Size)
{
	Size = 0;
	FILE *f = fopen(pszFile, "rb");
	if (!f)
		return NULL;
	fseek(f, 0, SEEK_END);
	long Len = ftell(f);
	fseek(f, 0, SEEK_SET);
	byte *pData = Len > 0 && Len <= Max ? new byte[Len] : NULL;
	if (pData && fread(pData, 1, Len, f) != (size_t)Len)
	{
		delete[] pData;
		pData = NULL;
	}
	fclose(f);
	Size = pData ? (int)Len : 0;
	return pData;
}

// The player's part for the plugin: msscript/central/p<player>.txt, as character.h has it
static void CentralSave(CBasePlayer *pPlayer, mscharcentral_t &Central)
{
	int idx = pPlayer->entindex();
	char szChar[MAX_PATH], szOut[MAX_PATH];
	CentralPath(szChar, sizeof(szChar), idx, "char");
	CentralPath(szOut, sizeof(szOut), idx, "txt");
	remove(szChar);
	MSChar_Interface::SaveChar(pPlayer, NULL);
	int Size;
	byte *pData = ReadWhole(szChar, 1 << 16, Size);
	remove(szChar);
	remove((msstring(szChar) + ".backup").c_str());
	FILE *f = pData ? fopen(szOut, "wb") : NULL;
	if (f)
	{
		msstring Worn, Held;
		if (pPlayer->m_WornCell >= 0 && pPlayer->m_WornCell < pPlayer->m_Inventory.size() && pPlayer->m_Inventory[pPlayer->m_WornCell].Count > 0)
			Worn = pPlayer->m_Inventory[pPlayer->m_WornCell].Kind;
		if (*Hand(pPlayer->m_Quests))
			Held = msstring("@") + Hand(pPlayer->m_Quests);
		for (int k = 0; k < MSSLOTS; k++)
		{
			int Cell = pPlayer->m_SlotCell[k];
			if (Cell < 0 || Cell >= pPlayer->m_Inventory.size() || pPlayer->m_Inventory[Cell].Count <= 0 || Held.len() + pPlayer->m_Inventory[Cell].Kind.len() > 120)
				continue;
			if (Held.len())
				Held += ",";
			Held += pPlayer->m_Inventory[Cell].Kind.c_str();
		}
		fprintf(f, "%s\n%d %d %d\n%.40s\n%.31s\n%.64s\n%.128s\n", Central.Token, max(0, pPlayer->SkillAvg()), max(0, (int)pPlayer->m_Gold - pPlayer->m_GoldShared), pPlayer->m_Gender == GENDER_FEMALE ? 1 : 0,
				pPlayer->GetTitle(), STRING(gpGlobals->mapname), Worn.c_str(), Held.c_str());
		int Col = 0;
		for (int i = 0; i < Size; i += 3)
		{
			unsigned v = pData[i] << 16 | (i + 1 < Size ? pData[i + 1] << 8 : 0) | (i + 2 < Size ? pData[i + 2] : 0);
			char Four[5] = {s_Base64[v >> 18 & 63], s_Base64[v >> 12 & 63], i + 1 < Size ? s_Base64[v >> 6 & 63] : '=', i + 2 < Size ? s_Base64[v & 63] : '=', 0};
			fputs(Four, f);
			if ((Col += 4) >= 1000)
			{
				fputs("\n", f);
				Col = 0;
			}
		}
		fputs(Col ? "\nend\n" : "end\n", f);
		fprintf(f, "look %.31s\n", Look(pPlayer->m_Quests));
		fprintf(f, "base %d\n", MSClass_BaseOf(pPlayer));
		fclose(f);
	}
	else
		ALERT(at_console, "msscript: %s's central character could not be written (%s)\n", STRING(pPlayer->pev->netname), szOut);
	delete[] pData;
}

mscharcentral_t *MSChar_CentralBegin(CBasePlayer *pPlayer)
{
	int idx = pPlayer->entindex();
	if (idx < 1 || idx > MAXPLAYERS || !MSHost_CharacterID(pPlayer).len())
		return NULL;
	mscharcentral_t &Central = s_Central[idx];
	if (Central.On)
		return &Central; // the slots told again; the character in play stays
	if (pPlayer->m_CharacterState == CHARSTATE_LOADED)
	{
		MSHost_CharacterSave(pPlayer); // one of the server's own
		Blank(pPlayer);
		pPlayer->m_CharacterState = CHARSTATE_UNLOADED;
	}
	CentralForget(idx);
	Central.On = true;
	return &Central;
}

void MSChar_CentralEnd(CBasePlayer *pPlayer)
{
	mscharcentral_t *pCentral = MSChar_Central(pPlayer);
	if (!pCentral)
		return;
	MSHost_CharacterSave(pPlayer);
	Blank(pPlayer);
	pPlayer->m_DisplayName = STRING(pPlayer->pev->netname);
	pPlayer->m_CharacterState = CHARSTATE_UNLOADED;
	CentralForget(pPlayer->entindex());
}

void MSChar_Unload(CBasePlayer *pPlayer)
{
	if (mscharcentral_t *pCentral = MSChar_Central(pPlayer))
	{
		pCentral->Keep = false;
		pCentral->Token[0] = 0;
	}
	else
		RememberSlot(MSHost_CharacterID(pPlayer), -1);
	Blank(pPlayer);
	pPlayer->m_DisplayName = STRING(pPlayer->pev->netname);
	pPlayer->m_CharacterState = CHARSTATE_UNLOADED;
}

int MSChar_CentralLoad(CBasePlayer *pPlayer, int Slot, const char *pszToken, const char *pszName, int Gender, int Gold, int Base)
{
	mscharcentral_t *pCentral = MSChar_Central(pPlayer);
	if (!pCentral || Slot < 0 || Slot >= MSCHAR_SLOTS_MAX)
		return 0;
	char szIn[MAX_PATH], szOut[MAX_PATH], szDir[MAX_PATH];
	_snprintf(szDir, sizeof(szDir), "%s/msscript", EngineFunc::GetGameDir());
	_mkdir(szDir);
	_snprintf(szDir, sizeof(szDir), "%s/msscript/central", EngineFunc::GetGameDir());
	_mkdir(szDir);
	CentralPath(szIn, sizeof(szIn), pPlayer->entindex(), "in");
	CentralPath(szOut, sizeof(szOut), pPlayer->entindex(), "txt");
	int Size;
	byte *pText = ReadWhole(szIn, 1 << 17, Size);
	remove(szIn);
	remove(szOut); // another character's
	byte *pData = pText ? new byte[Size] : NULL;
	int Len = 0;
	unsigned Bits = 0;
	int Have = 0;
	for (int i = 0; i < Size; i++)
	{
		const char *p = pText[i] ? strchr(s_Base64, pText[i]) : NULL;
		if (!p)
			continue; // line ends and the padding
		Bits = Bits << 6 | (unsigned)(p - s_Base64);
		if ((Have += 6) >= 8)
		{
			Have -= 8;
			pData[Len++] = (byte)(Bits >> Have & 255);
		}
	}
	delete[] pText;
	int Got = 2;
	if (Len > 0)
	{
		chardata_t Data;
		if (MSChar_Interface::ReadCharData(pData, Len, &Data))
		{
			FromData(pPlayer, Data, Slot, "a central character");
			pPlayer->m_Gold = min((int)pPlayer->m_Gold, max(Gold, 0)); // never more than the database was told of
			if (!g_MSGearOn)
				MSInv_DropShared(pPlayer); // its items in Apollo RP stay there
			Got = 1;
		}
		else
			Got = 0;
	}
	delete[] pData;
	if (Got != 1)
		Blank(pPlayer);
	pPlayer->m_fIsElite = false;
	pPlayer->m_Gender = Gender == GENDER_FEMALE ? GENDER_FEMALE : GENDER_MALE; // the database's, as the name
	if (Base == 0 || Base == 1)
		MSClass_SetBase(pPlayer, Base); // the database's too, when it has one
	pPlayer->m_DisplayName = pszName && pszName[0] ? pszName : STRING(pPlayer->pev->netname);
	pPlayer->m_CharacterNum = Slot;
	pPlayer->m_CharacterState = CHARSTATE_LOADED;
	pPlayer->m_TimeNextSave = gpGlobals->time + MSHOST_AUTOSAVE_SECONDS;
	_snprintf(pCentral->Token, sizeof(pCentral->Token) - 1, "%s", pszToken ? pszToken : "");
	pCentral->Keep = Got != 0;
	ALERT(at_console, "msscript: %s's central character %s\n", STRING(pPlayer->pev->netname),
		  Got == 1 ? "loaded" : Got == 2 ? "is new to the adventure" : "could not be read: it stays in the database as it is, and nothing of this one is kept");
	return Got;
}

// Made or loaded as the player joins, before their scripts begin (they read the skills)
void MSHost_CharacterLoad(CBasePlayer *pPlayer)
{
	if (pPlayer->entindex() >= 1 && pPlayer->entindex() <= MAXPLAYERS)
		CentralForget(pPlayer->entindex()); // until the plugin says otherwise
	pPlayer->CreateStats(); // Classic's stat list (CMSMonster::CreateStats)
	strncpy(pPlayer->m_Race, RACE_HUMAN, sizeof(pPlayer->m_Race)); // as Classic's CBasePlayer::CreateStats: monsters see a human
	pPlayer->m_CharacterNum = 0;
	pPlayer->m_MaxHP = pPlayer->m_HP = max(pPlayer->pev->max_health, 100.0f); // TS's health (SaveChar keeps no character under 15)
	pPlayer->m_DisplayName = STRING(pPlayer->pev->netname);
	pPlayer->m_TimeNextSave = gpGlobals->time + MSHOST_AUTOSAVE_SECONDS;

	msstring ID = MSHost_Adventure() ? MSHost_CharacterID(pPlayer) : msstring(""); // no adventure on this map: a new character for the scripts, never read nor saved
	if (ID.len() && g_MSCharSlotsOn)
	{
		// The slot played last on this server, else no character until one is chosen
		if (!g_MSCharCentral && MSChar_LoadSlot(pPlayer, LastSlot(ID)))
			return;
		Blank(pPlayer);
		pPlayer->m_CharacterState = CHARSTATE_UNLOADED;
		return;
	}
	if (ID.len() && MSChar_LoadSlot(pPlayer, 0))
		return;
	// No adventure, a bot, or no first character yet: a new one (saved when it has an id: an unreadable file is
	// written over, as before slots)
	Blank(pPlayer);
	pPlayer->m_CharacterState = CHARSTATE_LOADED;
	if (ID.len())
		MSHost_CharacterSave(pPlayer);
}

void MSHost_CharacterSave(CBasePlayer *pPlayer)
{
	if (pPlayer->m_CharacterState != CHARSTATE_LOADED || !MSHost_Adventure() || !MSHost_CharacterID(pPlayer).len())
		return;
	pPlayer->m_MaxHP = max(pPlayer->m_MaxHP, 100.0f);
	if (mscharcentral_t *pCentral = MSChar_Central(pPlayer))
	{
		if (pCentral->Keep)
			CentralSave(pPlayer, *pCentral);
		pPlayer->m_TimeNextSave = gpGlobals->time + MSHOST_AUTOSAVE_SECONDS;
		return;
	}
	if (g_MSCharCentral) // his central characters are not here yet: this server keeps none of its own
	{
		pPlayer->m_TimeNextSave = gpGlobals->time + MSHOST_AUTOSAVE_SECONDS;
		return;
	}
	static char cDir[MAX_PATH];
	_snprintf(cDir, sizeof(cDir), "%s/msscript", EngineFunc::GetGameDir());
	_mkdir(cDir);
	_snprintf(cDir, sizeof(cDir), "%s/msscript/save", EngineFunc::GetGameDir());
	_mkdir(cDir);
	MSChar_Interface::SaveChar(pPlayer, NULL);
	pPlayer->m_TimeNextSave = gpGlobals->time + MSHOST_AUTOSAVE_SECONDS;
}

// Every frame: each loaded character saved once its time comes
void MSHost_CharactersThink()
{
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		CBaseEntity *pEnt = MSHost_Entity(i);
		if (pEnt && pEnt->IsPlayer() && gpGlobals->time >= ((CBasePlayer *)pEnt)->m_TimeNextSave)
			MSHost_CharacterSave((CBasePlayer *)pEnt);
	}
}
