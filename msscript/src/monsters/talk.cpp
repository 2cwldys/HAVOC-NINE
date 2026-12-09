// msscript: conversations with NPCs, and deals (talk.h). Ours, host-free
#include "MSDLLHeaders.h"
#include "Script.h"
#include "msworld.h"
#include "stores.h"
#include "Stats/statdefs.h"
#include "Stats/Stats.h"
#include "logfile.h"
#include "mshost.h"
#include "../character/character.h"
#include "../character/classes.h"
#include "../character/inventory.h"
#include "../character/rolls.h"
#include "talk.h"
#include "storybook.h"
#undef vector // the standard one here (talk.h)
#include <time.h>

mstalkhost_t g_MSTalkHost;

#define STORE_PREFIX "h9s_" // in m_Quests: when a chest of the character's own was last filled
#define MAX_HOPS 8			// pages that only lead on to another one

struct talk_t
{
	EHANDLE NPC;
	std::string Character; // whose conversation it is
	std::string Event;	   // the page's, "" for none open
	std::string Next;	   // the page asked for by talk.goto or menu.open, opened once no event runs
	bool End;			   // talk.end
	mstalkpage_t Page;
	std::vector<int> Options;		 // the page's answers, as entries of the NPC's m_MenuOptions
	std::vector<msdealpart_t> Deal; // the talk.take, give, quest and note lines since the last talk.deal
};
static talk_t s_Talk[MAXPLAYERS + 1];
static std::string *s_pLine; // the line of the page that is being put together
static std::string s_Sound;  // and its recorded sound
static int s_Serial;
static bool s_Pending;

static talk_t *TalkOf(CBasePlayer *pPlayer)
{
	int idx = pPlayer ? pPlayer->entindex() : 0;
	return idx >= 1 && idx <= MAXPLAYERS ? &s_Talk[idx] : NULL;
}
static CMSMonster *NPCOf(talk_t &T)
{
	CBaseEntity *pEnt = T.NPC;
	return pEnt && pEnt->IsMSMonster() && !pEnt->IsPlayer() ? (CMSMonster *)pEnt : NULL;
}
static void Forget(talk_t &T)
{
	T.NPC = NULL;
	T.Character = T.Event = T.Next = "";
	T.End = false;
	T.Page = mstalkpage_t();
	T.Options.clear();
	T.Deal.clear();
}
static void Close(CBasePlayer *pPlayer, talk_t &T)
{
	bool Shown = !T.Event.empty();
	Forget(T);
	if (Shown && g_MSTalkHost.Close)
		g_MSTalkHost.Close(pPlayer);
}

// The player is there to talk: alive, with the character the conversation began with, and at the NPC
static bool InReach(CBasePlayer *pPlayer, CMSMonster *pNPC)
{
	if (!pNPC || !pNPC->IsAlive() || FBitSet(pNPC->pev->flags, FL_KILLME) || !pPlayer->pev || pPlayer->pev->deadflag != DEAD_NO || pPlayer->pev->health <= 0 ||
		pPlayer->m_CharacterState != CHARSTATE_LOADED || MSHost_OutOfPlay(pPlayer->pev))
		return false;
	// from the player's middle to the nearest point of the NPC's box
	Vector At = pPlayer->pev->origin + (pPlayer->pev->mins + pPlayer->pev->maxs) * 0.5f, Mins = pNPC->pev->origin + pNPC->pev->mins, Maxs = pNPC->pev->origin + pNPC->pev->maxs, Off;
	for (int a = 0; a < 3; a++)
		Off[a] = At[a] < Mins[a] ? Mins[a] - At[a] : At[a] > Maxs[a] ? At[a] - Maxs[a] : 0;
	return Off.Length() <= MSTALK_REACH;
}

// Runs a page's event: its line, and its answers into the NPC's list for this player
static void Run(CMSMonster *pNPC, CBasePlayer *pPlayer, const char *pszEvent, mslist<menuoption_t> &Options, std::string &Line)
{
	msstringlist Params;
	Params.add(EntToString(pPlayer));
	Options.clearitems();
	Line = s_Sound = "";
	std::string *pWas = s_pLine;
	mslist<menuoption_t> *pWasOptions = pNPC->m_MenuCurrentOptions;
	s_pLine = &Line;
	pNPC->m_MenuCurrentOptions = &Options;
	pNPC->CallScriptEvent(pszEvent, &Params);
	pNPC->m_MenuCurrentOptions = pWasOptions;
	s_pLine = pWas;
}
static bool CanGive(menuoption_t &Option) { return Option.Type != MOT_DISABLED && Option.Type != MOT_GREEN && Option.Type != MOT_DESC; }

void MSTalk_Open(CMSMonster *pNPC, CBasePlayer *pPlayer, const char *pszEvent)
{
	talk_t *pT = TalkOf(pPlayer);
	if (!pT || !pNPC || !pszEvent || !*pszEvent)
		return;
	if (!InReach(pPlayer, pNPC))
	{
		Close(pPlayer, *pT);
		return;
	}
	if (s_pLine) // a page is being put together: the next one waits for it
	{
		pT->Next = pszEvent;
		return;
	}
	talk_t &T = *pT;
	int idx = pPlayer->entindex();
	bool Open = !T.Event.empty();
	T.NPC = pNPC;
	T.Character = MSChar_Id(pPlayer);
	T.End = false;
	std::string Event = pszEvent, Line;
	mslist<menuoption_t> &Options = pNPC->m_MenuOptions[idx];
	int Hops = 0;
	for (; Hops < MAX_HOPS; Hops++)
	{
		T.Next = "";
		Run(pNPC, pPlayer, Event.c_str(), Options, Line);
		T.Deal.clear(); // a page asks and says: what changes hands does so when an answer is given
		if (T.End || T.Next.empty())
			break;
		Event = T.Next;
	}
	T.Next = "";
	if (Hops == MAX_HOPS)
		MSErrorConsoleText("MSTalk_Open", UTIL_VarArgs("Script: %s, %s: pages that lead round in a circle\n", pNPC->m_ScriptName.c_str(), pszEvent));
	if (T.End || Hops == MAX_HOPS || (Line.empty() && !Options.size()))
	{
		T.Event = Open ? T.Event : "";
		Close(pPlayer, T);
		return;
	}
	T.Event = Event;
	T.Page.Name = pNPC->DisplayName();
	T.Page.Line = Line.substr(0, MSTALK_TEXT);
	T.Page.Sound = s_Sound;
	T.Page.Serial = ++s_Serial;
	T.Page.Answers.clear();
	T.Options.clear();
	for (int i = 0; i < Options.size() && (int)T.Options.size() < MSTALK_ANSWERS; i++)
	{
		if (Options[i].Access != MOA_ALL)
			continue;
		mstalkanswer_t Answer;
		Answer.Text = Options[i].Title.c_str();
		Answer.Open = CanGive(Options[i]);
		T.Page.Answers.push_back(Answer);
		T.Options.push_back(i);
	}
	if (g_MSTalkHost.Show)
		g_MSTalkHost.Show(pNPC, pPlayer, T.Page);
}

bool MSTalk_Answer(CBasePlayer *pPlayer, int Serial, int Answer)
{
	talk_t *pT = TalkOf(pPlayer);
	if (!pT || pT->Event.empty() || s_pLine)
		return false;
	talk_t &T = *pT;
	CMSMonster *pNPC = NPCOf(T);
	if (!pNPC || !InReach(pPlayer, pNPC) || T.Character != MSChar_Id(pPlayer))
	{
		Close(pPlayer, T);
		return false;
	}
	if (Serial != T.Page.Serial || Answer < 0 || Answer >= (int)T.Options.size())
		return false;
	mslist<menuoption_t> &Options = pNPC->m_MenuOptions[pPlayer->entindex()];
	int Option = T.Options[Answer];
	if (Option >= Options.size() || !CanGive(Options[Option]))
		return false;

	// The page asked again: what the player has, or has done, may have changed since it was shown
	std::string Event = T.Event, Line;
	mslist<menuoption_t> Now;
	T.Next = "";
	T.End = false;
	Run(pNPC, pPlayer, Event.c_str(), Now, Line);
	T.Deal.clear();
	bool Still = false;
	for (int i = 0; i < Now.size() && !Still && T.Next.empty() && !T.End; i++)
		Still = CanGive(Now[i]) && Now[i].Type == Options[Option].Type && Now[i].Title == Options[Option].Title.c_str() && Now[i].CB_Name == Options[Option].CB_Name.c_str() &&
				Now[i].Data == Options[Option].Data.c_str() && Now[i].ID == Options[Option].ID.c_str();
	T.Next = "";
	T.End = false;
	if (!Still)
	{
		MSTalk_Open(pNPC, pPlayer, "game_menu_getoptions");
		return false;
	}

	int Was = T.Page.Serial;
	pNPC->UseMenuOption(pPlayer, Option);
	T.Deal.clear();
	if (NPCOf(T) != pNPC || T.Page.Serial != Was)
		return true; // the answer's own event opened something else, or the NPC is gone
	if (!T.Next.empty() && !T.End)
	{
		std::string Next = T.Next;
		MSTalk_Open(pNPC, pPlayer, Next.c_str());
	}
	else
		Close(pPlayer, T);
	return true;
}

void MSTalk_Leave(CBasePlayer *pPlayer)
{
	talk_t *pT = TalkOf(pPlayer);
	if (!pT || pT->Event.empty())
		return;
	if (CMSMonster *pNPC = NPCOf(*pT))
		pNPC->UseMenuOption(pPlayer, -1); // Classic's game_menu_cancel
	Close(pPlayer, *pT);
}
void MSTalk_Left(int idx)
{
	if (idx >= 1 && idx <= MAXPLAYERS)
		Forget(s_Talk[idx]);
}
void MSTalk_Reset()
{
	for (int i = 0; i <= MAXPLAYERS; i++)
		Forget(s_Talk[i]);
	s_pLine = NULL;
	s_Pending = false;
}
CMSMonster *MSTalk_With(CBasePlayer *pPlayer)
{
	talk_t *pT = TalkOf(pPlayer);
	return pT && !pT->Event.empty() ? NPCOf(*pT) : NULL;
}
const mstalkpage_t *MSTalk_Page(CBasePlayer *pPlayer)
{
	talk_t *pT = TalkOf(pPlayer);
	return pT && !pT->Event.empty() ? &pT->Page : NULL;
}

mswords_t MSTalk_LogLines(const mstalkpage_t &Page, size_t Most)
{
	mswords_t Rows;
	std::string Text = Page.Line.empty() ? "" : Page.Name + ": " + Page.Line;
	for (size_t i = 0; i < Text.size(); i++)
		if ((unsigned char)Text[i] < ' ' || Text[i] == '%') // a game without the log reads it as chat, where a % begins a format
			Text[i] = ' ';
	while (!Text.empty())
	{
		size_t At = Text.size();
		if (At > Most)
		{
			At = Text.rfind(' ', Most);
			if (At == std::string::npos || !At)
				At = Most;
		}
		Rows.push_back(Text.substr(0, At));
		At = Text.find_first_not_of(' ', At);
		Text = At == std::string::npos ? "" : Text.substr(At);
	}
	return Rows;
}

void MSTalk_Think()
{
	static float s_Next;
	if (s_Next > gpGlobals->time + 1) // a new map's clock
		s_Next = 0;
	bool Reach = gpGlobals->time >= s_Next;
	if (!Reach && !s_Pending)
		return;
	if (Reach)
		s_Next = gpGlobals->time + 0.2f;
	s_Pending = false;
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		talk_t &T = s_Talk[idx];
		if (T.Event.empty() && T.Next.empty())
			continue;
		CBaseEntity *pEnt = MSHost_Entity(idx);
		CBasePlayer *pPlayer = pEnt && pEnt->IsPlayer() ? (CBasePlayer *)pEnt : NULL;
		CMSMonster *pNPC = NPCOf(T);
		if (!pPlayer)
			Forget(T);
		else if (!pNPC || !InReach(pPlayer, pNPC) || (!T.Event.empty() && T.Character != MSChar_Id(pPlayer)))
			Close(pPlayer, T);
		else if (T.End)
			Close(pPlayer, T);
		else if (!T.Next.empty())
		{
			std::string Next = T.Next;
			MSTalk_Open(pNPC, pPlayer, Next.c_str());
		}
	}
}

// ---- the script's commands ---------------------------------------------------------------------

static const char *const s_Commands[] = {"talk.say", "talk.sound", "talk.goto", "talk.end", "talk.take", "talk.give", "talk.quest", "talk.note", "talk.deal", "talk.store", "talk.used"};
bool MSTalk_IsCommand(const char *pszName) { return !strncmp(pszName, "talk.", 5); }
void MSTalk_AddCommands(void (*Add)(const char *pszName))
{
	for (int i = 0; i < (int)(sizeof(s_Commands) / sizeof(s_Commands[0])); i++)
		Add(s_Commands[i]);
}

static std::string CharData(CBasePlayer *pPlayer, const std::string &Name)
{
	for (int i = 0; i < pPlayer->m_Quests.size(); i++)
		if (pPlayer->m_Quests[i].Name == Name.c_str())
			return pPlayer->m_Quests[i].Data.c_str();
	return "";
}
static void SetCharData(CBasePlayer *pPlayer, const std::string &Name, const char *pszData)
{
	for (int i = 0; i < pPlayer->m_Quests.size(); i++)
		if (pPlayer->m_Quests[i].Name == Name.c_str())
		{
			pPlayer->m_Quests[i].Data = pszData;
			return;
		}
	quest_t Entry;
	Entry.Name = Name.c_str();
	Entry.Data = pszData;
	pPlayer->m_Quests.add(Entry);
}

// talk.store: a store of this character's own, shown as a chest. It is filled when it was never filled, or <wait> seconds of
// real time after the last time; the time is in the character's file before the first item can be taken
static bool Store(CMSMonster *pNPC, CBasePlayer *pPlayer, const std::vector<std::string> &Params)
{
	std::string Key = STORE_PREFIX + Params[0], Name = "talk_" + Params[0] + "_" + std::to_string(pPlayer->entindex()) + "_" + MSChar_Id(pPlayer);
	long Now = (long)time(NULL), Filled = atol(CharData(pPlayer, Key).c_str());
	if (!Filled || Now < Filled || Now - Filled >= atol(Params[1].c_str()))
	{
		SetCharData(pPlayer, Key, std::to_string(Now).c_str());
		MSHost_CharacterSave(pPlayer);
		MSStore_Deactivate(Name.c_str());
		msstore_t *pStore = MSStore_Create(Name.c_str());
		std::string Items = Params[3];
		for (size_t At = 0; At < Items.size();)
		{
			size_t End = Items.find(';', At);
			std::string Item = Items.substr(At, End == std::string::npos ? std::string::npos : End - At);
			At = End == std::string::npos ? Items.size() : End + 1;
			size_t Colon = Item.rfind(':');
			int Count = Colon == std::string::npos ? 1 : atoi(Item.c_str() + Colon + 1);
			msstring Why;
			if (!MSStore_AddItem(pStore, Item.substr(0, Colon).c_str(), max(Count, 1), Why) && Why.len())
				MSErrorConsoleText("talk.store", UTIL_VarArgs("Script: %s: %s\n", pNPC->m_ScriptName.c_str(), Why.c_str()));
		}
	}
	msstore_t *pStore = MSStore_Get(Name.c_str());
	bool Any = pStore && pStore->Gold > 0;
	for (int i = 0; pStore && i < pStore->Items.size(); i++)
		Any |= pStore->Items[i].Count > 0;
	if (!Any)
		return false;
	if (!g_MSStoreOffer)
	{
		msstring Line = UTIL_VarArgs("msscript: talk.store %s: credits %d", Params[0].c_str(), pStore->Gold);
		for (int i = 0; i < pStore->Items.size(); i++)
			Line += UTIL_VarArgs(", %s x%d", pStore->Items[i].Kind.c_str(), pStore->Items[i].Count);
		g_engfuncs.pfnServerPrint(Line + "\n");
		return true;
	}
	return g_MSStoreOffer(pStore, pPlayer, pNPC, MSSTORE_INV, "");
}

static bool Part(const std::string &Name, const std::vector<std::string> &Params, msdealpart_t &Out)
{
	const std::string &What = Params[0];
	Out.Count = 1;
	if (Name == "talk.quest")
	{
		Out.What = msdealpart_t::QUEST;
		Out.Do = What;
		Out.Name = Params.size() > 1 ? Params[1] : "";
		return (What == "start" || What == "advance" || What == "finish" || What == "fail") && !Out.Name.empty();
	}
	if (Name == "talk.note")
	{
		Out.What = msdealpart_t::NOTE;
		Out.Count = What == "set";
		Out.Name = Params.size() > 1 ? Params[1] : "";
		return (What == "set" || What == "unset") && !Out.Name.empty();
	}
	bool Take = Name == "talk.take";
	if (What == "credits")
	{
		Out.What = Take ? msdealpart_t::TAKE_CREDITS : msdealpart_t::GIVE_CREDITS;
		Out.Count = Params.size() > 1 ? atoi(Params[1].c_str()) : 0;
		return Out.Count > 0;
	}
	if (Params.size() < 2 || Params[1].empty())
		return false;
	Out.Name = Params[1];
	if (Params.size() > 2)
		Out.Count = atoi(Params[2].c_str());
	if (What == "item")
		Out.What = Take ? msdealpart_t::TAKE_ITEM : msdealpart_t::GIVE_ITEM;
	else if (What == "xp" && !Take)
		Out.What = msdealpart_t::GIVE_XP;
	else
		return false;
	return Out.Count > 0;
}

bool MSTalk_Command(CMSMonster *pNPC, CBasePlayer *pPlayer, const char *pszName, const std::vector<std::string> &Params)
{
	std::string Name = pszName;
	const char *pszScript = pNPC->m_ScriptName.c_str();
	if (Name == "talk.say")
	{
		if (!s_pLine)
			MSErrorConsoleText("talk.say", UTIL_VarArgs("Script: %s: only a page's event says a line\n", pszScript));
		else if (Params.size())
			*s_pLine += (s_pLine->empty() ? "" : " ") + Params[0];
		return true;
	}
	if (Name == "talk.sound")
	{
		if (s_pLine && Params.size())
			s_Sound = Params[0];
		return true;
	}
	talk_t *pT = TalkOf(pPlayer);
	if (!pT)
	{
		MSErrorConsoleText(pszName, UTIL_VarArgs("Script: %s: no such player\n", pszScript));
		return true;
	}
	talk_t &T = *pT;
	if (Name == "talk.end")
	{
		T.End = true;
		s_Pending = true;
		return true;
	}
	if (Name == "talk.goto")
	{
		if (Params.empty())
			return true;
		if (NPCOf(T) != pNPC)
		{
			if (!T.Event.empty())
				return true; // talking with somebody else
			T.NPC = pNPC;
		}
		T.Next = Params[0];
		T.End = false;
		s_Pending = true;
		return true;
	}
	if (Name == "talk.deal")
	{
		std::vector<msdealpart_t> Parts;
		Parts.swap(T.Deal);
		std::string Why;
		if (s_pLine)
			Why = "a page's event makes no deals";
		else if (MSTalk_Deal(pNPC, pPlayer, Parts, Why))
			return true;
		if (!Why.empty() && g_MSTalkHost.Tell)
			g_MSTalkHost.Tell(pPlayer, Why.c_str());
		T.Next = Params.size() ? Params[0] : "";
		s_Pending |= !T.Next.empty();
		return false;
	}
	if (Name == "talk.store")
	{
		if (Params.size() >= 4 && !s_pLine && Store(pNPC, pPlayer, Params))
		{
			T.End = true; // the chest's window is open now
			return true;
		}
		T.Next = Params.size() > 2 ? Params[2] : "";
		return false;
	}
	if (Name == "talk.used")
	{
		if (!s_pLine)
			MSBook_Used(pNPC, pPlayer);
		return true;
	}
	msdealpart_t Out;
	if (!Params.size() || !Part(Name, Params, Out))
		MSErrorConsoleText(pszName, UTIL_VarArgs("Script: %s: what it says is not understood (talk.h)\n", pszScript));
	else if (NPCOf(T) != pNPC && !T.Event.empty())
		return true;
	else
		T.Deal.push_back(Out);
	return true;
}

// Classic's payment of a menu item: "gold:50;some_item:2"
bool MSTalk_Payment(CMSMonster *pNPC, CBasePlayer *pPlayer, const char *pszPayment, bool Silent)
{
	std::vector<msdealpart_t> Parts;
	msstringlist Payments;
	TokenizeString(pszPayment, Payments);
	for (int i = 0; i < Payments.size(); i++)
	{
		std::string Pay = Payments[i].c_str();
		size_t Colon = Pay.rfind(':');
		msdealpart_t Part;
		Part.Name = Pay.substr(0, Colon);
		Part.Count = Colon == std::string::npos ? 1 : max(atoi(Pay.c_str() + Colon + 1), 1);
		Part.What = Part.Name == "gold" ? msdealpart_t::TAKE_CREDITS : msdealpart_t::TAKE_ITEM;
		Parts.push_back(Part);
	}
	std::string Why;
	if (MSTalk_Deal(pNPC, pPlayer, Parts, Why))
		return true;
	if (!Silent && !Why.empty() && g_MSTalkHost.Tell)
		g_MSTalkHost.Tell(pPlayer, Why.c_str());
	return false;
}

// ---- items, credits, skills --------------------------------------------------------------------

static const char *Belongs(const msitemkind_t *pKind) { return const_cast<msitemkind_t *>(pKind)->Belonging.c_str(); }
// An item of Apollo RP's own: "arp:<name>", or an item script that belongs there. "": an item of the adventure's
static std::string ArpName(const char *pszItem)
{
	if (!strnicmp(pszItem, "arp:", 4))
		return pszItem + 4;
	const msitemkind_t *pKind = MSItem_Kind(pszItem);
	return pKind && *Belongs(pKind) ? Belongs(pKind) : "";
}
static int Arp(CBasePlayer *pPlayer, const char *pszWhat, const char *pszName, int Count)
{
	int Got = g_MSTalkHost.Arp ? g_MSTalkHost.Arp(pPlayer, pszWhat, pszName, Count) : 0; // max is a macro: it would ask twice
	return max(Got, 0);
}

std::string MSTalk_ItemName(const char *pszItem)
{
	std::string Name = pszItem;
	if (!strnicmp(pszItem, "arp:", 4))
	{
		Name = pszItem + 4;
		for (size_t i = 0; i < Name.size(); i++)
			if (Name[i] == '_')
				Name[i] = ' ';
	}
	else if (const msitemkind_t *pKind = MSItem_Kind(pszItem))
		Name = const_cast<msitemkind_t *>(pKind)->Name.c_str();
	return Name;
}

int MSTalk_ItemCount(CBasePlayer *pPlayer, const char *pszItem)
{
	std::string Name = ArpName(pszItem);
	if (!Name.empty())
		return Arp(pPlayer, "count", Name.c_str(), 0);
	const msitemkind_t *pKind = MSItem_Kind(pszItem);
	int Count = 0;
	for (int i = 0; pKind && i < pPlayer->m_Inventory.size(); i++)
		if (pPlayer->m_Inventory[i].Count > 0 && pPlayer->m_Inventory[i].Kind == const_cast<msitemkind_t *>(pKind)->Script.c_str() && !MSInv_Equipped(pPlayer, i))
			Count += pPlayer->m_Inventory[i].Count;
	return Count;
}

struct moved_t // what changed hands so far, to be taken back when the rest does not go
{
	std::string Item;
	int Count;
	unsigned Roll, State;
	bool Given;
};
// Takes so many: the plain ones first, then the lowest rolls. How many it was
static int Take(CBasePlayer *pPlayer, const char *pszItem, int Count, std::vector<moved_t> *pMoved)
{
	moved_t Moved = {pszItem, 0, 0, 0, false};
	std::string Name = ArpName(pszItem);
	if (!Name.empty())
	{
		Moved.Count = Arp(pPlayer, "take", Name.c_str(), Count);
		if (pMoved && Moved.Count)
			pMoved->push_back(Moved);
		return Moved.Count;
	}
	const msitemkind_t *pKind = MSItem_Kind(pszItem);
	int Took = 0;
	while (pKind && Took < Count)
	{
		int Best = -1, BestTier = 0;
		for (int i = 0; i < pPlayer->m_Inventory.size(); i++)
		{
			CBasePlayer::invcell_t &Cell = pPlayer->m_Inventory[i];
			if (Cell.Count < 1 || Cell.Kind != const_cast<msitemkind_t *>(pKind)->Script.c_str() || MSInv_Equipped(pPlayer, i))
				continue;
			int Tier = Cell.Roll ? MSRoll_Tier(Cell.Roll) + 1 : 0;
			if (Best < 0 || Tier < BestTier)
				Best = i, BestTier = Tier;
		}
		if (Best < 0)
			break;
		CBasePlayer::invcell_t Was = pPlayer->m_Inventory[Best];
		int Of = min(Was.Count, Count - Took), Before = MSTalk_ItemCount(pPlayer, pszItem);
		MSInv_TakeCell(pPlayer, Best, Of);
		int Gone = Before - MSTalk_ItemCount(pPlayer, pszItem);
		if (Gone < 1)
			break; // it stays where it is
		Took += Gone;
		Moved.Count = Gone;
		Moved.Roll = Was.Roll;
		Moved.State = Was.State;
		if (pMoved)
			pMoved->push_back(Moved);
	}
	return Took;
}
static int Give(CBasePlayer *pPlayer, const char *pszItem, int Count)
{
	std::string Name = ArpName(pszItem);
	return Name.empty() ? MSInv_Give(pPlayer, pszItem, Count) : Arp(pPlayer, "give", Name.c_str(), Count);
}
static void Undo(CBasePlayer *pPlayer, std::vector<moved_t> &Moved)
{
	for (size_t i = Moved.size(); i-- > 0;)
	{
		moved_t &M = Moved[i];
		if (M.Given)
			Take(pPlayer, M.Item.c_str(), M.Count, NULL);
		else if (M.Roll || M.State)
			for (int n = 0; n < M.Count; n++)
				MSInv_GiveRolled(pPlayer, M.Item.c_str(), M.Roll, M.State);
		else
			Give(pPlayer, M.Item.c_str(), M.Count);
	}
	Moved.clear();
}

int MSTalk_SkillByName(CBasePlayer *pPlayer, const char *pszName)
{
	if (stricmp(pszName, "best"))
		return GetSkillStatByName(pszName);
	int Best = -1;
	for (int i = SKILL_FIRSTSKILL; i < SKILL_FIRSTSKILL + SKILL_MAX_STATS; i++)
		if (SkillIsShown(i) && pPlayer->FindStat(i) && (Best < 0 || pPlayer->FindStat(i)->Value() > pPlayer->FindStat(Best)->Value()))
			Best = i;
	return Best;
}

void MSTalk_Save(CBasePlayer *pPlayer)
{
	MSHost_CharacterSave(pPlayer);
	if (g_MSTalkHost.Saved)
		g_MSTalkHost.Saved(pPlayer);
}

bool MSTalk_Deal(CMSMonster *pNPC, CBasePlayer *pPlayer, const std::vector<msdealpart_t> &Parts, std::string &Why)
{
	if (Parts.empty())
		return true;
	if (!pPlayer || pPlayer->m_CharacterState != CHARSTATE_LOADED)
	{
		Why = "You have no character in play.";
		return false;
	}
	// What it needs, counted together: two lines for one item ask for both
	std::vector<msdealpart_t> All, Needs;
	for (size_t i = 0; i < Parts.size(); i++)
	{
		if (Parts[i].What == msdealpart_t::QUEST && !MSBook_Check(pNPC, pPlayer, Parts[i], All, Why))
			return false;
		All.push_back(Parts[i]);
	}
	int Credits = 0;
	bool Remembers = false, Goods = false;
	for (size_t i = 0; i < All.size(); i++)
	{
		msdealpart_t &P = All[i];
		Remembers |= P.What == msdealpart_t::QUEST || P.What == msdealpart_t::NOTE;
		Goods |= P.What != msdealpart_t::QUEST && P.What != msdealpart_t::NOTE;
		if (P.What == msdealpart_t::TAKE_CREDITS)
			Credits += P.Count;
		if (P.What != msdealpart_t::TAKE_ITEM)
			continue;
		size_t n = 0;
		while (n < Needs.size() && stricmp(Needs[n].Name.c_str(), P.Name.c_str()))
			n++;
		if (n == Needs.size())
			Needs.push_back(P);
		else
			Needs[n].Count += P.Count;
	}
	if ((int)pPlayer->m_Gold < Credits)
	{
		Why = UTIL_VarArgs("You need %d credits.", Credits);
		return false;
	}
	for (size_t i = 0; i < Needs.size(); i++)
		if (MSTalk_ItemCount(pPlayer, Needs[i].Name.c_str()) < Needs[i].Count)
		{
			Why = std::string(UTIL_VarArgs("You need %d x ", Needs[i].Count)) + MSTalk_ItemName(Needs[i].Name.c_str()) + ".";
			return false;
		}

	// What the character remembers is written first: a server that stops half way has lost the goods, and not made them twice
	mslist<quest_t> Before = pPlayer->m_Quests;
	for (size_t i = 0; i < All.size(); i++)
		if (All[i].What == msdealpart_t::QUEST || All[i].What == msdealpart_t::NOTE)
			MSBook_Apply(pNPC, pPlayer, All[i]);
	if (Remembers && Goods)
		MSHost_CharacterSave(pPlayer);

	std::vector<moved_t> Moved;
	bool Done = true;
	for (int Pass = 0; Pass < 2 && Done; Pass++) // taken first: it makes room
		for (size_t i = 0; i < All.size() && Done; i++)
		{
			msdealpart_t &P = All[i];
			if (P.What != (Pass ? msdealpart_t::GIVE_ITEM : msdealpart_t::TAKE_ITEM))
				continue;
			if (!Pass)
				Done = Take(pPlayer, P.Name.c_str(), P.Count, &Moved) == P.Count;
			else
			{
				int Got = Give(pPlayer, P.Name.c_str(), P.Count);
				moved_t M = {P.Name, Got, 0, 0, true};
				if (Got > 0)
					Moved.push_back(M);
				Done = Got == P.Count;
			}
			if (!Done)
				Why = Pass ? "You have no room for " + MSTalk_ItemName(P.Name.c_str()) + "." : "You no longer have " + MSTalk_ItemName(P.Name.c_str()) + ".";
		}
	if (!Done)
	{
		Undo(pPlayer, Moved);
		pPlayer->m_Quests = Before;
		MSBook_Discard();
		MSTalk_Save(pPlayer);
		return false;
	}
	for (size_t i = 0; i < All.size(); i++)
	{
		msdealpart_t &P = All[i];
		if (P.What == msdealpart_t::TAKE_CREDITS)
			pPlayer->m_Gold = (int)pPlayer->m_Gold - P.Count;
		else if (P.What == msdealpart_t::GIVE_CREDITS)
			pPlayer->m_Gold = (int)pPlayer->m_Gold + P.Count;
		else if (P.What == msdealpart_t::GIVE_XP)
		{
			// over every part of the skill
			int Skill = MSTalk_SkillByName(pPlayer, P.Name.c_str());
			CStat *pStat = Skill >= 0 ? pPlayer->FindStat(Skill) : NULL;
			int Of = pStat ? pStat->m_SubStats.size() : 0;
			for (int s = 0; s < Of; s++)
				if (int Amount = P.Count / Of + (s < P.Count % Of))
					pPlayer->LearnSkill(Skill, s, Amount);
		}
	}
	MSTalk_Save(pPlayer);
	MSBook_Commit(pPlayer);
	return true;
}

// ---- $talk(<player>,<question>[,<name>]) -------------------------------------------------------

// A name as a script can write it: lower case, everything but letters and digits an underscore
static std::string Plain(const char *psz)
{
	std::string Out;
	for (; *psz; psz++)
		Out += isalnum((unsigned char)*psz) ? (char)tolower((unsigned char)*psz) : '_';
	return Out;
}
// pszMask may end in *
static bool Like(const char *pszName, const char *pszMask)
{
	size_t n = strlen(pszMask);
	return n && pszMask[n - 1] == '*' ? !strnicmp(pszName, pszMask, n - 1) : !stricmp(pszName, pszMask);
}

bool MSTalk_Ask(CMSMonster *pNPC, CBasePlayer *pPlayer, const char *pszWhat, const char *pszName, std::string &Answer)
{
	std::string What = pszWhat;
	int Number = 0;
	if (What == "state")
	{
		static const char *const States[] = {"none", "active", "reward", "done", "failed"};
		Answer = States[MSBook_Record(pPlayer, pszName).State];
		return true;
	}
	if (What == "step")
	{
		msbookquest_t *pQuest = MSBook_Quest(pszName);
		msbookrecord_t Record = MSBook_Record(pPlayer, pszName);
		Answer = pQuest && Record.State == MSBOOK_ACTIVE ? pQuest->Steps[MSBook_StepIndex(*pQuest, Record)].Id : "none";
		return true;
	}
	if (What == "canstart")
		Number = MSBook_CanStart(pPlayer, pszName);
	else if (What == "ready")
		Number = MSBook_Ready(pNPC, pPlayer, pszName);
	else if (What == "times")
		Number = MSBook_Record(pPlayer, pszName).Times;
	else if (What == "note")
		Number = MSBook_Note(pPlayer, pszName);
	else if (What == "item")
		Number = MSTalk_ItemCount(pPlayer, pszName);
	else if (What == "credits")
		Number = pPlayer->m_Gold;
	else if (What == "level")
		Number = pPlayer->SkillAvg();
	else if (What == "skill")
	{
		int Skill = MSTalk_SkillByName(pPlayer, pszName);
		Number = Skill >= 0 && pPlayer->FindStat(Skill) ? pPlayer->FindStat(Skill)->Value() : 0;
	}
	else if (What == "class")
	{
		int Class = MSClass_Of(pPlayer);
		Number = Class != MSCLASS_NONE && !stricmp(g_MSClasses[Class].Id, pszName);
	}
	else if (What == "job" || What == "team" || What == "faction")
		Number = Arp(pPlayer, pszWhat, Plain(pszName).c_str(), 0) > 0;
	else if (What == "map")
		Number = Like(STRING(gpGlobals->mapname), pszName);
	else if (What == "mode")
		Number = !stricmp(MSHost_Mode() == MSMODE_RP ? "roleplay" : MSHost_ModeName(), pszName);
	else
	{
		MSErrorConsoleText("$talk", UTIL_VarArgs("Script: %s: no question %s\n", pNPC ? pNPC->m_ScriptName.c_str() : "", pszWhat));
		Answer = "0";
		return false;
	}
	Answer = std::to_string(Number);
	return true;
}
