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
		return "";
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
	pPlayer->m_Gold = max(MSGlobals::DefaultGold, 0); // its starting gold (global.script's reg.newchar.gold)
	pPlayer->m_Maps.clearitems();
	pPlayer->m_Quests.clearitems();
	pPlayer->m_ViewedHelpTips.clearitems();
	pPlayer->m_fIsElite = false;
	pPlayer->m_PlayersKilled = 0;
	MSInv_New(pPlayer); // carrying nothing
}

bool MSChar_SlotsOn() { return g_MSCharSlotsOn; }

bool MSChar_SlotInfo(CBasePlayer *pPlayer, int Slot, mscharslot_t &Info)
{
	Info.Exists = Info.Readable = false;
	Info.Level = 0;
	Info.Class = MSCLASS_NONE;
	Info.Title = "";
	Info.Name = Info.Map = Info.Worn = "";
	Info.Wielded.clearitems();
	if (Slot < 0 || Slot >= MSCHAR_SLOTS || !MSHost_CharacterID(pPlayer).len())
		return false;
	chardata_t Data;
	Info.Readable = ReadSlot(pPlayer, Slot, Data, Info.Exists);
	if (!Info.Readable)
		return Info.Exists;
	Info.Class = MSClass_FromQuests(Data.m_Quests);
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

// A slot's character into the player: what TS has a place for, as Classic's RestoreAllServer takes it. False when the
// slot is empty or cannot be read (the player's character is then as it was)
bool MSChar_LoadSlot(CBasePlayer *pPlayer, int Slot)
{
	msstring ID = MSHost_CharacterID(pPlayer);
	if (!ID.len() || Slot < 0 || Slot >= MSCHAR_SLOTS)
		return false;
	chardata_t Data;
	bool Exists;
	const char *pszFile = GetSaveFileName(Slot, pPlayer);
	if (!ReadSlot(pPlayer, Slot, Data, Exists))
	{
		if (Exists)
			ALERT(at_console, "msscript: %s could not be read\n", pszFile);
		return false;
	}
	Blank(pPlayer);
	if (Data.m_Stats.size() == pPlayer->m_Stats.size())
		pPlayer->m_Stats = Data.m_Stats;
	else
		ALERT(at_console, "msscript: %s's skills are of another game's version (%d, not %d): begun anew\n", pszFile, Data.m_Stats.size(), pPlayer->m_Stats.size());
	pPlayer->m_Maps = Data.m_VisitedMaps;
	pPlayer->m_Quests = Data.m_Quests;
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
	RememberSlot(ID, Slot);
	ALERT(at_console, "msscript: %s's character loaded (%s, %s)\n", STRING(pPlayer->pev->netname), pPlayer->GetTitle(), pszFile);
	return true;
}

// A new character in a slot, saved at once (the caller gives it its class first when it has one: MSClass_Set, then
// MSHost_CharacterSave again)
void MSChar_NewInSlot(CBasePlayer *pPlayer, int Slot, const char *pszName)
{
	Blank(pPlayer);
	pPlayer->m_DisplayName = (pszName && pszName[0]) ? pszName : STRING(pPlayer->pev->netname); // the save's Name, as Classic's
	pPlayer->m_CharacterNum = max(0, min(Slot, MSCHAR_SLOTS - 1));
	pPlayer->m_CharacterState = CHARSTATE_LOADED;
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
	if (!ID.len() || Slot < 0 || Slot >= MSCHAR_SLOTS)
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

// Made or loaded as the player joins, before their scripts begin (they read the skills)
void MSHost_CharacterLoad(CBasePlayer *pPlayer)
{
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
		if (MSChar_LoadSlot(pPlayer, LastSlot(ID)))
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
	static char cDir[MAX_PATH];
	_snprintf(cDir, sizeof(cDir), "%s/msscript", EngineFunc::GetGameDir());
	_mkdir(cDir);
	_snprintf(cDir, sizeof(cDir), "%s/msscript/save", EngineFunc::GetGameDir());
	_mkdir(cDir);
	pPlayer->m_MaxHP = max(pPlayer->m_MaxHP, 100.0f);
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
